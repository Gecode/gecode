/*
 *  Main authors:
 *     The Gecode team
 *
 *  Copyright:
 *     The Gecode team, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment.
 *
 *  Permission is hereby granted, free of charge, to any person obtaining
 *  a copy of this software and associated documentation files (the
 *  "Software"), to deal in the Software without restriction, including
 *  without limitation the rights to use, copy, modify, merge, publish,
 *  distribute, sublicense, and/or sell copies of the Software, and to
 *  permit persons to whom the Software is furnished to do so, subject to
 *  the following conditions:
 *
 *  The above copyright notice and this permission notice shall be
 *  included in all copies or substantial portions of the Software.
 *
 *  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 *  EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 *  MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 *  NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
 *  LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
 *  OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
 *  WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */
#include <gecode/model.hh>
#include <gecode/model/passes-internal.hpp>
#include <gecode/model/model-internal.hpp>
#include <gecode/model/record-families.hpp>
#include <gecode/model/print.hh>

#include <algorithm>
#include <atomic>
#include <cassert>
#include <limits>
#include <memory>

namespace Gecode {
    namespace {
        using ModelDetail::Access;
        using ModelDetail::find_binding;
        using ModelDetail::PassSettings;

        /// Reject an empty \a callback passed to the public \a operation.
        void
        validate_callable(const ModelRewritePass& callback, const char* operation) {
            if (!callback)
                throw ModelInvalidArgument(std::string(operation) + ": empty callable");
        }

        /// Reject a zero \a limit passed to the public \a operation.
        void
        validate_limit(unsigned long long limit, const char* operation) {
            if (limit == 0)
                throw ModelInvalidArgument(std::string(operation) + ": limit must be at least 1");
        }

        /// Apply \a edit to a private copy of the pass settings of \a options.
        void
        edit_settings(ModelCompileOptions& options, const std::function<void(PassSettings&)>& edit) {
            auto settings = Access::passes(options) ? std::make_shared<PassSettings>(*Access::passes(options))
                                                    : std::make_shared<PassSettings>();
            edit(*settings);
            Access::passes(options) = std::move(settings);
        }

        /**
         * Return the name of the \a kind operations that a pass may not erase,
         * replace or emit, or nullptr when it may. Branchers, custom actors
         * and branching objects keep their order and declarations; a packing
         * assignment lowers to an assign brancher, and open-list operations
         * read positions that exist only at runtime.
         */
        const char*
        uneditable_name(ModelDetail::OperationKind kind) noexcept {
            using Kind = ModelDetail::OperationKind;
            switch (kind) {
            case Kind::IntBranch:
                return "integer branching";
            case Kind::BoolBranch:
                return "Boolean branching";
            case Kind::PackingAssign:
                return "packing assignment";
            case Kind::OpenIntList:
                return "open integer list";
            case Kind::CustomPropagator:
                return "custom propagator";
            case Kind::CustomBrancher:
                return "custom brancher";
            case Kind::BranchObject:
                return "branching object";
            case Kind::Trace:
                return "trace";
#ifdef GECODE_HAS_SET_VARS
            case Kind::SetBranch:
                return "set branching";
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            case Kind::FloatBranch:
                return "float branching";
#endif
            default:
                return nullptr;
            }
        }

        std::atomic<std::uint64_t> next_invocation{1};
        std::uint64_t
        invocation_id() noexcept {
            return next_invocation.fetch_add(1, std::memory_order_relaxed);
        }
    } // namespace

    ModelPassPlacement
    ModelPassPlacement::before(const std::string& key) {
        return {key, true};
    }

    ModelPassPlacement
    ModelPassPlacement::after(const std::string& key) {
        return {key, false};
    }

    void
    model_add_pass(ModelCompileOptions& options, const std::string& key, ModelPassPlacement placement,
                   ModelRewritePass callback) {
        validate_callable(callback, "model_add_pass");
        if (key.empty())
            throw ModelInvalidArgument("model_add_pass: empty key");
        const auto count = ModelDetail::builtin_pass_count();
        if (ModelDetail::builtin_pass_slot(key) != count || find_binding(options, key))
            throw ModelInvalidArgument("model_add_pass: duplicate key '" + key + "'");
        const auto slot = ModelDetail::builtin_pass_slot(Access::anchor(placement));
        if (slot == count)
            throw ModelInvalidArgument("model_add_pass: unknown built-in anchor '" + Access::anchor(placement) + "'");
        if (!Access::before(placement) && slot + 1 == count)
            throw ModelInvalidArgument("model_add_pass: no editing slot after lowering-preparation");
        edit_settings(options, [&](PassSettings& settings) {
            settings.bindings.push_back({key, slot, Access::before(placement), false, false, std::move(callback)});
        });
    }

    void
    model_replace_pass(ModelCompileOptions& options, const std::string& key, ModelRewritePass callback) {
        validate_callable(callback, "model_replace_pass");
        const auto count = ModelDetail::builtin_pass_count();
        const auto slot = ModelDetail::builtin_pass_slot(key);
        const auto* const existing = find_binding(options, key);
        if (key.empty() || (slot == count && !existing))
            throw ModelInvalidArgument("model_replace_pass: missing target '" + key + "'");
        if (existing && existing->replaced)
            throw ModelInvalidArgument("model_replace_pass: target already replaced '" + key + "'");
        edit_settings(options, [&](PassSettings& settings) {
            if (!existing) {
                settings.bindings.push_back({key, slot, true, true, true, std::move(callback)});
                return;
            }
            for (auto& binding : settings.bindings)
                if (binding.key == key) {
                    binding.callback = std::move(callback);
                    binding.replaced = true;
                    break;
                }
        });
    }

    void
    model_set_distinct_clique_min_size(ModelCompileOptions& options, unsigned int size) {
        if (size < 2)
            throw ModelInvalidArgument("model_set_distinct_clique_min_size: size must be at least 2");
        edit_settings(options, [&](PassSettings& settings) { settings.distinct_clique.min_size = size; });
    }

    void
    model_set_auto_table_candidate_limit(ModelCompileOptions& options, unsigned int candidates) {
        validate_limit(candidates, "model_set_auto_table_candidate_limit");
        edit_settings(options, [&](PassSettings& settings) { settings.auto_table.candidates = candidates; });
    }

    void
    model_set_auto_table_node_limit(ModelCompileOptions& options, unsigned long long nodes) {
        validate_limit(nodes, "model_set_auto_table_node_limit");
        edit_settings(options, [&](PassSettings& settings) { settings.auto_table.nodes = nodes; });
    }

    void
    model_set_distinct_clique_probe_factor(ModelCompileOptions& options, unsigned int probes) {
        validate_limit(probes, "model_set_distinct_clique_probe_factor");
        edit_settings(options, [&](PassSettings& settings) { settings.distinct_clique.probes_per_edge = probes; });
    }

    void
    model_set_lifted_cumulative_cover_check_limit(ModelCompileOptions& options, unsigned int checks) {
        validate_limit(checks, "model_set_lifted_cumulative_cover_check_limit");
        edit_settings(options, [&](PassSettings& settings) { settings.lifted_cumulative.cover_checks = checks; });
    }

    void
    model_set_lifted_cumulative_proof_limit(ModelCompileOptions& options, unsigned int proofs) {
        validate_limit(proofs, "model_set_lifted_cumulative_proof_limit");
        edit_settings(options, [&](PassSettings& settings) { settings.lifted_cumulative.proofs = proofs; });
    }

    void
    model_set_lifted_cumulative_proof_state_limit(ModelCompileOptions& options, unsigned int states) {
        validate_limit(states, "model_set_lifted_cumulative_proof_state_limit");
        edit_settings(options, [&](PassSettings& settings) { settings.lifted_cumulative.proof_states = states; });
    }

    void
    model_dump_pass(ModelCompileOptions& options, const std::string& key, std::ostream& out) {
        if (key.empty())
            throw ModelInvalidArgument("model_dump_pass: empty key");
        edit_settings(options, [&](PassSettings& settings) {
            settings.dump_key = key;
            settings.dump_out = &out;
        });
    }

    ModelDetail::PassState::PassState(std::unique_ptr<Store>& owned0, HandleMap& handles0,
                                      Pool<Bool2IntView>& bool2int_views0, const std::string& key0,
                                      std::function<void()> builtin0)
        : owned(owned0), handles(handles0), bool2int_views(bool2int_views0), key(key0), invocation(invocation_id()),
          builtin(std::move(builtin0)) {}

    std::string
    ModelDetail::PassState::located(const std::string& reason) const {
        return "Model::compile: pass '" + key + "': " + reason;
    }
    [[noreturn]] void
    ModelDetail::PassState::reject(const std::string& reason) const {
        throw ModelInvalidArgument(located(reason));
    }
    [[noreturn]] void
    ModelDetail::PassState::reject_index(const std::string& reason) const {
        throw ModelOutOfRange(located(reason));
    }
    [[noreturn]] void
    ModelDetail::PassState::reject_state(const std::string& reason) const {
        throw ModelInvalidState(located(reason));
    }

    std::string
    ModelDetail::compile_detail(const std::string& message) {
        static const std::string location = "Model::compile: ";
        return message.starts_with(location) ? message.substr(location.size()) : message;
    }

    namespace ModelDetail { namespace {

        /// Return the bucket of \a kind in the grouping by public view.
        std::size_t
        view_bucket(OperationKind kind) {
            return static_cast<std::size_t>(pass_view(kind));
        }

        /**
         * Group the entry operations of \a state by public view with a
         * counting sort, which keeps stream order within each view, and sort
         * the record indexes of each view together with their stream
         * positions.
         */
        void
        group_by_view(PassState& state) {
            const Pool<Operation>& operations = state.owned->operations;
            Pool<std::uint32_t>& first = state.view_first;
            first.assign(pass_view_count + 1, 0);
            for (const Operation& operation : operations)
                ++first[view_bucket(operation.kind) + 1];
            for (std::size_t view = 0; view < pass_view_count; ++view)
                first[view + 1] += first[view];
            Pool<std::uint32_t> next(first.begin(), first.end() - 1);
            state.view_ordinals.resize(operations.size());
            // Each key holds a record index above the stream position of its
            // operation, so sorting the keys sorts the records of a view.
            Pool<std::uint64_t> keys(operations.size());
            for (std::size_t i = 0; i < operations.size(); ++i) {
                const std::uint32_t position = next[view_bucket(operations[i].kind)]++;
                state.view_ordinals[position] = static_cast<std::uint32_t>(i);
                keys[position] = std::uint64_t{operations[i].index} << 32 | i;
            }
            for (std::size_t view = 0; view < pass_view_count; ++view)
                std::sort(keys.begin() + first[view], keys.begin() + first[view + 1]);
            state.view_records.resize(operations.size());
            state.view_record_ordinals.resize(operations.size());
            for (std::size_t i = 0; i < operations.size(); ++i) {
                state.view_records[i] = static_cast<std::uint32_t>(keys[i] >> 32);
                state.view_record_ordinals[i] = static_cast<std::uint32_t>(keys[i]);
            }
        }

    }} // namespace ModelDetail

    void
    ModelDetail::PassState::inspect() {
        if (building)
            reject_state("pass context cannot be used inside a replacement builder");
        if (inspected)
            return;
        entry_count = owned->operations.size();
        group_by_view(*this);
        inspected = true;
    }

    std::size_t
    ModelDetail::PassState::entry_position(ModelPassOperation token) const {
        if (Access::invocation(token) != invocation || Access::ordinal(token) >= entry_count)
            reject("foreign operation token");
        return Access::ordinal(token);
    }

    const ModelDetail::Store&
    ModelDetail::pass_store(const ModelPassContext& context) {
        PassState& state = *Access::state(context);
        state.inspect();
        return *state.owned;
    }

    std::size_t
    ModelDetail::pass_view_size(const ModelPassContext& context, PassView view) {
        PassState& state = *Access::state(context);
        state.inspect();
        const auto bucket = static_cast<std::size_t>(view);
        return state.view_first[bucket + 1] - state.view_first[bucket];
    }

    ModelPassOperation
    ModelDetail::entry_operation(const ModelPassContext& context, PassView view, std::size_t record) {
        PassState& state = *Access::state(context);
        state.inspect();
        const auto bucket = static_cast<std::size_t>(view);
        const std::uint32_t* first = state.view_records.begin() + state.view_first[bucket];
        const std::uint32_t* last = state.view_records.begin() + state.view_first[bucket + 1];
        const std::uint32_t* found = record > std::numeric_limits<std::uint32_t>::max()
                                         ? last
                                         : std::lower_bound(first, last, static_cast<std::uint32_t>(record));
        if (found == last || *found != record)
            state.reject("record is not in the callback entry stream");
        const std::size_t ordinal =
            state.view_record_ordinals[static_cast<std::size_t>(found - state.view_records.begin())];
        return Access::make<ModelPassOperation>(state.invocation, ordinal);
    }

    void
    ModelDetail::require_entry_record(const ModelPassContext& context, PassView view, std::size_t record) {
        (void)entry_operation(context, view, record);
    }

    namespace ModelDetail { namespace {

        /// Return the record of \a s that the accessors of \a view read for
        /// record \a index.
        const void*
        view_record(const Store& s, PassView view, std::uint32_t index) {
            switch (view) {
            case PassView::IntLinear:
                return &s.linears[index];
            case PassView::Table:
                return &s.lookups->tables[index];
            case PassView::Element:
                return &s.lookups->elements[index];
            case PassView::Element2D:
                return &s.lookups->elements2d[index];
            case PassView::IntArithmetic:
                return &s.core->int_arithmetic[index];
            case PassView::IntFactor:
                return &s.core->int_factors[index];
            case PassView::Extrema:
                return &s.globals->extrema.records[index];
            case PassView::Distance:
                return &s.globals->distances.records[index];
            case PassView::Automaton:
                return &s.automata->records[index];
            case PassView::CostRegular:
                return &s.automata->cost_regular_records[index];
            case PassView::Flow:
                return &s.graphs->flows.records[index];
            case PassView::Distinct:
                return &s.distincts[index];
            case PassView::ReifiedLinear:
                return &s.core->reifications[index];
            case PassView::BoolLinear:
                return &s.core->bool_linears[index];
            case PassView::BoolRelation:
                return &s.core->bool_relations[index];
            case PassView::BoolConnective:
                return &s.core->connectives[index];
            case PassView::BoolAggregate:
                return &s.core->aggregates[index];
            case PassView::Clause:
                return &s.clauses[index];
            case PassView::RawClause:
                return &s.core->raw_clauses[index];
            case PassView::Channel:
                return &s.core->bool_ints[index];
            case PassView::ArrayChannel:
                return &s.core->array_channels[index];
            case PassView::Ite:
                return &s.core->ites[index];
            case PassView::IntGlobal:
                return &s.globals->int_globals.records[index];
            case PassView::CountGlobal:
                return &s.globals->count_globals.records[index];
            case PassView::Order:
                return &s.globals->orders.records[index];
            case PassView::Symmetry:
                return &s.globals->symmetries.records[index];
            case PassView::ArrayUpdate:
                return &s.globals->array_updates.records[index];
            case PassView::IntExpression:
                return &s.core->int_expressions[index];
            case PassView::BoolExpression:
                return &s.core->bool_expressions[index];
            case PassView::Regular:
            case PassView::RegularNfa:
                return &s.automata->regular_records[index];
            case PassView::Reachability:
                return &s.graphs->reachability[index];
            case PassView::Tree:
                return &s.graphs->trees[index];
            case PassView::WeightedTree:
                return &s.graphs->weighted_trees[index];
            case PassView::GraphPath:
                return &s.graphs->paths[index];
            case PassView::Steiner:
                return &s.graphs->steiners[index];
            case PassView::Unary:
                return &s.scheduling->unary_records[index];
            case PassView::Cumulative:
                return &s.scheduling->cumulative_records[index];
            case PassView::Span:
                return &s.scheduling->span_records[index];
            case PassView::Packing:
                return &s.scheduling->packing.records[index];
            case PassView::PackingAssign:
                return &s.scheduling->packing.assignments[index];
            case PassView::OpenIntList:
                return &s.open_lists->records[index];
            case PassView::IntBranch:
                return &s.int_branches[index];
            case PassView::BoolBranch:
                return &s.bool_branches[index];
            case PassView::CustomPropagator:
            case PassView::CustomBrancher:
                return &s.custom->records[index];
            case PassView::BranchObject:
                return &s.custom->branch_objects[index];
            case PassView::Trace:
                return &s.custom->traces[index];
#ifdef GECODE_HAS_FLOAT_VARS
            case PassView::FloatBranch:
                return &s.floats->branches[index];
            case PassView::FloatRelation:
                return &s.floats->relations[index];
            case PassView::FloatLinear:
                return &s.floats->linears[index];
            case PassView::FloatArithmetic:
                return &s.floats->arithmetic[index];
            case PassView::FloatArray:
                return &s.floats->arrays[index];
            case PassView::FloatOrder:
                return &s.floats->orders[index];
            case PassView::FloatPiecewise:
                return &s.floats->piecewise_records[index];
            case PassView::FloatConditional:
                return &s.floats->conditional_records[index];
            case PassView::FloatNeural:
                return &s.floats->neural_records[index];
            case PassView::FloatChannel:
                return &s.floats->int_float_channels[index];
            case PassView::FloatExpression:
                return &s.floats->expressions[index];
#endif
#ifdef GECODE_HAS_SET_VARS
            case PassView::SetBranch:
                return &s.sets->branches[index];
            case PassView::SetConstraint:
                return &s.sets->records[index];
            case PassView::SetGlobal:
                return &s.sets->globals.records[index];
            case PassView::SetArray:
                return &s.sets->array_records[index];
            case PassView::SetChannel:
                return &s.sets->channel_records[index];
            case PassView::SetExpression:
                return &s.sets->expressions[index];
#endif
            case PassView::End:
                break;
            }
            GECODE_NEVER;
            return nullptr;
        }

    }} // namespace ModelDetail

    ModelPassContext::ViewEntry
    ModelPassContext::view_entry(unsigned char view, std::size_t position) const {
        ModelDetail::PassState& state = *_state;
        state.inspect();
        const std::size_t first = state.view_first[view];
        if (position >= state.view_first[view + 1] - first)
            state.reject_index("record position out of range");
        const std::uint32_t ordinal = state.view_ordinals[first + position];
        const ModelDetail::Operation& operation = state.owned->operations[ordinal];
        return {ModelDetail::view_record(*state.owned, static_cast<ModelDetail::PassView>(view), operation.index),
                operation.index, Access::make<ModelPassOperation>(state.invocation, std::size_t{ordinal})};
    }

    namespace ModelDetail { namespace {

        /// Store sizes before one replacement builder runs; its additions follow.
        struct StagingMark {
            std::size_t operations;
            /// The variable count of each family.
            FamilyArray<std::size_t> variables;
        };
        StagingMark
        staging_mark(const Store& s) noexcept {
            return {s.operations.size(), variable_counts(s)};
        }

        /// Return whether variables \a first to \a end of a family include a
        /// retained one; absent \a retained flags mean every variable is retained.
        bool
        retains_any(const ValuePtr<BitPool>& retained, std::size_t first, std::size_t end) {
            if (first == end)
                return false;
            if (!retained)
                return true;
            for (std::size_t i = first; i < end; ++i)
                if ((*retained)[i])
                    return true;
            return false;
        }

        /// Return whether \a staged retains a variable it added after \a before.
        bool
        retains_additions(const Store& staged, const StagingMark& before) {
            bool retains = false;
            for_each_family([&]<class F>(std::type_identity<F>) {
                retains =
                    retains || retains_any(F::retained(staged), before.variables[family_index<F>()], F::count(staged));
            });
            return retains;
        }

        /// Return whether \a staged keeps the \a entry retention flags.
        bool
        keeps_retention(const ValuePtr<BitPool>& entry, const ValuePtr<BitPool>& staged) {
            if (!entry)
                return true;
            for (std::size_t i = 0; i < entry->size(); ++i)
                if ((*entry)[i] != (*staged)[i])
                    return false;
            return true;
        }

        /// Return whether \a staged keeps the \a entry retention flags of
        /// every family.
        bool
        keeps_retention(const Store& entry, const Store& staged) {
            bool keeps = true;
            for_each_family([&]<class F>(std::type_identity<F>) {
                keeps = keeps && keeps_retention(F::retained(entry), F::retained(staged));
            });
            return keeps;
        }

        /// Return the shared FlatZinc random state of \a store, if any.
        const Rnd*
        shared_random(const Store& store) {
            if (!store.branch_states)
                return nullptr;
            const std::optional<Rnd>& random = store.branch_states->shared_random;
            return random ? &*random : nullptr;
        }

        /// Return whether \a a and \a b share the same FlatZinc random state.
        bool
        same_shared_random(const Store& a, const Store& b) {
            const Rnd* random_a = shared_random(a);
            const Rnd* random_b = shared_random(b);
            if (random_a == nullptr || random_b == nullptr)
                return random_a == random_b;
            return random_a->state() == random_b->state();
        }

        /// Return whether \a staged has the output, objective, search, and
        /// variable-group declarations of \a entry.
        bool
        keeps_declarations(const Store& entry, const Store& staged) {
            auto groups = [](const Store& s) { return s.variable_metadata ? s.variable_metadata->groups.size() : 0; };
            return staged.output == entry.output && staged.objective == entry.objective &&
                   staged.restart_relaxation == entry.restart_relaxation && groups(staged) == groups(entry) &&
                   same_shared_random(staged, entry);
        }

        /// Reject what one builder added to \a staged after \a before, other
        /// than constraints and auxiliaries.
        void
        validate_builder_additions(const PassState& state, const Store& staged, const StagingMark& before) {
            if (retains_additions(staged, before))
                state.reject("a replacement builder cannot create retained variables");
            for (std::size_t i = before.operations; i < staged.operations.size(); ++i)
                if (const char* name = uneditable_name(staged.operations[i].kind))
                    state.reject(std::string("a replacement builder cannot post ") + name + " operations");
            if (!keeps_declarations(*state.owned, staged))
                state.reject("a replacement builder cannot change output, objective, "
                             "variable-group, or search declarations");
        }

        /// Return the staging model of \a state, creating it on first use as a
        /// copy of the entry store that allocates under the local origin.
        Model&
        staging_model(PassState& state) {
            if (state.staging)
                return *state.staging;
            std::unique_ptr<Store> copy = std::make_unique<Store>(*state.owned);
            copy->origin = state.local_origin();
            copy->origin_first = {};
            state.staging.emplace(Access::make<Model>(std::move(copy)));
            return *state.staging;
        }

        /// Marks \a state as building for the lifetime of the scope.
        class BuilderScope {
            bool& _building;

        public:
            explicit BuilderScope(PassState& state) : _building(state.building) {
                _building = true;
            }
            ~BuilderScope() {
                _building = false;
            }
            BuilderScope(const BuilderScope&) = delete;
            BuilderScope& operator=(const BuilderScope&) = delete;
        };

        /// Run \a emit on the staging model of \a state and return the
        /// replacement edit of its emitted operations.
        PassEdit
        stage_replacement(PassState& state, const std::function<void(Model&)>& emit) {
            compilation_check();
            Model& builder = staging_model(state);
            const Store* const staged = Access::store(builder).get();
            const StagingMark before = staging_mark(*staged);
            {
                BuilderScope scope(state);
                emit(builder);
            }
            // Compare first: a moved-out store may already be destroyed.
            if (Access::store(builder).get() != staged)
                state.reject("a replacement builder cannot move or replace its model");
            validate_builder_additions(state, *staged, before);
            return {PassEdit::Kind::Replace, before.operations, staged->operations.size()};
        }

        /// Move \a staging, the staging model of \a state, into the compile
        /// store, keeping the store object that the compiler references.
        void
        install_staging(PassState& state, Model& staging) {
            Store& entry = *state.owned;
            Store& staged = *Access::store(staging);
            if (!keeps_retention(entry, staged))
                state.reject("a replacement builder cannot change existing retention");
            staged.origin = entry.origin;
            staged.origin_first = entry.origin_first;
            entry = std::move(staged);
            state.staging.reset();
        }

    }} // namespace ModelDetail

    void
    ModelDetail::invoke_pass(PassState& state, const ModelRewritePass& callback) {
        align_pass_retention(*state.owned);
        compilation_check();
        ModelPassContext context = Access::make<ModelPassContext>(state);
        callback(context);
        if (state.builder_failure)
            std::rethrow_exception(state.builder_failure);
        if (state.staging)
            install_staging(state, *state.staging);
        try {
            commit_pass_edits(state);
        } catch (const ModelInvalidState& error) {
            state.reject_state("structural edit failure: " + compile_detail(error.what()));
        }
    }

    std::uint32_t
    ModelDetail::PassState::local_origin() {
        if (!drawn_origin)
            drawn_origin = fresh_origin();
        return *drawn_origin;
    }

    void
    ModelDetail::PassState::require_local(ModelVariableType type, std::uint32_t index) const {
        if (building)
            reject_state("pass context cannot be used inside a replacement builder");
        if (family_index(type) == family_count)
            reject("unsupported variable family");
        if (index >= variable_count(*owned, type))
            reject_index("local variable index out of range");
    }

    std::uint64_t
    ModelDetail::PassState::local_id(ModelVariableType type, std::uint32_t index) {
        require_local(type, index);
        return make_handle(local_origin(), index);
    }

    std::uint32_t
    ModelDetail::PassState::resolve(ModelVariableType type, std::uint64_t id) const {
        if (!issued(handles.origins, type, id))
            reject("foreign or unresolved variable identity");
        const auto index = handle_index(id);
        auto mapped = index;
        if (handles.local)
            mapped = handles.local->lowered(type, index);
        if (mapped == std::numeric_limits<std::uint32_t>::max())
            reject("removed variable identity");
        require_local(type, mapped);
        return mapped;
    }

    Model::IntExpr
    ModelPassContext::int_expr(std::uint32_t index) const {
        _state->inspect();
        return Model::IntExpr(Access::make<IntRef>(_state->local_id(ModelVariableType::Integer, index)));
    }
    Model::IntExpr
    ModelPassContext::int_expr(IntRef variable) const {
        return int_expr(_state->resolve(ModelVariableType::Integer, variable.id()));
    }
    Model::IntExpr
    ModelPassContext::int_expr(IntAux variable) const {
        return int_expr(_state->resolve(ModelVariableType::Integer, variable.id()));
    }
    Model::BoolExpr
    ModelPassContext::bool_expr(std::uint32_t index) const {
        _state->inspect();
        return Model::BoolExpr(Access::make<BoolRef>(_state->local_id(ModelVariableType::Boolean, index)));
    }
    Model::BoolExpr
    ModelPassContext::bool_expr(BoolRef variable) const {
        return bool_expr(_state->resolve(ModelVariableType::Boolean, variable.id()));
    }
    Model::BoolExpr
    ModelPassContext::bool_expr(BoolAux variable) const {
        return bool_expr(_state->resolve(ModelVariableType::Boolean, variable.id()));
    }
#ifdef GECODE_HAS_SET_VARS
    Model::SetExpr
    ModelPassContext::set_expr(std::uint32_t index) const {
        _state->inspect();
        return Model::SetExpr(Access::make<SetRef>(_state->local_id(ModelVariableType::Set, index)));
    }
    Model::SetExpr
    ModelPassContext::set_expr(SetRef variable) const {
        return set_expr(_state->resolve(ModelVariableType::Set, variable.id()));
    }
    Model::SetExpr
    ModelPassContext::set_expr(SetAux variable) const {
        return set_expr(_state->resolve(ModelVariableType::Set, variable.id()));
    }
    void
    ModelPassContext::remove_set_aux(std::uint32_t index) {
        _state->inspect();
        _state->require_local(ModelVariableType::Set, index);
        _state->remove[ModelDetail::family_index<ModelDetail::SetFamily>()].push_back(index);
    }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    Model::FloatExpr
    ModelPassContext::float_expr(std::uint32_t index) const {
        _state->inspect();
        return Model::FloatExpr(Access::make<FloatRef>(_state->local_id(ModelVariableType::Float, index)));
    }
    Model::FloatExpr
    ModelPassContext::float_expr(FloatRef variable) const {
        return float_expr(_state->resolve(ModelVariableType::Float, variable.id()));
    }
    Model::FloatExpr
    ModelPassContext::float_expr(FloatAux variable) const {
        return float_expr(_state->resolve(ModelVariableType::Float, variable.id()));
    }
    void
    ModelPassContext::remove_float_aux(std::uint32_t index) {
        _state->inspect();
        _state->require_local(ModelVariableType::Float, index);
        _state->remove[ModelDetail::family_index<ModelDetail::FloatFamily>()].push_back(index);
    }
#endif

    void
    ModelPassContext::erase(ModelPassOperation token) {
        _state->inspect();
        const std::size_t position = _state->entry_position(token);
        if (const char* name = uneditable_name(_state->owned->operations[position].kind))
            _state->reject(std::string(name) + " operations cannot be edited");
        if (_state->edits.empty())
            _state->edits.resize(_state->entry_count);
        ModelDetail::PassEdit& edit = _state->edits[position];
        if (edit.kind != ModelDetail::PassEdit::Kind::Keep)
            _state->reject_state("operation already has an edit request");
        edit.kind = ModelDetail::PassEdit::Kind::Erase;
    }
    void
    ModelPassContext::replace(ModelPassOperation token, const std::function<void(Model&)>& builder) {
        if (!builder)
            _state->reject("empty replacement builder");
        erase(token);
        try {
            _state->edits[Access::ordinal(token)] = ModelDetail::stage_replacement(*_state, builder);
        } catch (...) {
            // The compilation aborts; a failed builder may leave the staging model
            // partial or without a store, so later requests start a fresh one.
            _state->builder_failure = std::current_exception();
            _state->staging.reset();
            throw;
        }
    }
    void
    ModelPassContext::alias_int(std::uint32_t keep, std::uint32_t other) {
        _state->inspect();
        _state->require_local(ModelVariableType::Integer, keep);
        _state->require_local(ModelVariableType::Integer, other);
        if (keep == other)
            _state->reject("alias identities must differ");
        _state->aliases.push_back({keep, other});
    }
    void
    ModelPassContext::remove_int_aux(std::uint32_t index) {
        _state->inspect();
        _state->require_local(ModelVariableType::Integer, index);
        _state->remove[ModelDetail::family_index<ModelDetail::IntFamily>()].push_back(index);
    }
    void
    ModelPassContext::remove_bool_aux(std::uint32_t index) {
        _state->inspect();
        _state->require_local(ModelVariableType::Boolean, index);
        _state->remove[ModelDetail::family_index<ModelDetail::BoolFamily>()].push_back(index);
    }

    void
    ModelDetail::compose_pass_map(HandleMap& handles, std::unique_ptr<HandleMap::LocalMap> step) {
        const auto absent = HandleMap::LocalMap::absent;
        assert(step->total_count() == step->indexes.size());
        if (handles.local) {
            HandleMap::LocalMap& map = *handles.local;
            std::size_t old_first = 0, step_first = 0;
            for (std::size_t family = 0; family < family_count; ++family) {
                for (std::size_t i = 0; i < map.counts[family]; ++i) {
                    auto& index = map.indexes[old_first + i];
                    index =
                        index != absent && index < step->counts[family] ? step->indexes[step_first + index] : absent;
                }
                old_first += map.counts[family];
                step_first += step->counts[family];
            }
            return;
        }
        bool identity = true;
        std::size_t first = 0;
        for (std::uint32_t count : step->counts) {
            for (std::size_t i = 0; i < count; ++i)
                identity &= step->indexes[first + i] == i;
            first += count;
        }
        if (!identity)
            handles.local = std::move(step);
    }

    std::uint32_t
    ModelDetail::pass_local_index(const HandleMap* handles, ModelVariableType type, std::uint32_t index) {
        if (!handles || !handles->local)
            return index;
        const std::uint32_t mapped = handles->local->lowered(type, index);
        if (mapped == HandleMap::LocalMap::absent)
            throw ModelInvalidState("Model::compile: removed consumer identity");
        return mapped;
    }

    void
    ModelDetail::align_pass_retention(Store& s) {
        for_each_family([&s]<class F>(std::type_identity<F>) {
            if (auto& retained = F::retained(s))
                retained->resize(F::count(s), false);
        });
    }

    std::span<const ModelIntDomain>
    ModelPassContext::int_domains() const {
        const auto& s = ModelDetail::pass_store(*this);
        return {s.int_domains.data(), s.int_domains.size()};
    }
    std::span<const ModelBoolDomain>
    ModelPassContext::bool_domains() const {
        const auto& s = ModelDetail::pass_store(*this);
        return {s.bool_domains.data(), s.bool_domains.size()};
    }
    namespace ModelDetail { namespace {

        /// Return the table record of the operation at stream \a position of
        /// \a s when it restricts its variable to its ranges unconditionally,
        /// and null otherwise.
        const TableRecord*
        unconditional_domain(const Store& s, std::uint32_t position) {
            const TableRecord& r = s.lookups->tables[s.operations[position].index];
            if (r.kind != ModelTableKind::IntegerDomain || (r.flags & TableFlag::optional))
                return nullptr;
            const bool holds = r.opcode == ModelDetail::TableOpcode::IntIn ||
                               ((r.flags & TableFlag::true_control) && static_cast<ReifyMode>(r.mode) != RM_RIMP);
            return holds ? &r : nullptr;
        }

        /**
         * Index the unconditional domain records of \a state by variable. The
         * index is installed only once complete, so a failed allocation leaves
         * it empty.
         */
        void
        index_domain_records(PassState& state) {
            const Store& s = *state.owned;
            const auto table = static_cast<std::size_t>(PassView::Table);
            const std::uint32_t* first = state.view_ordinals.begin() + state.view_first[table];
            const std::uint32_t* last = state.view_ordinals.begin() + state.view_first[table + 1];
            Pool<std::uint32_t> domain_first(s.int_domains.size() + 1, 0);
            for (const std::uint32_t* p = first; p != last; ++p)
                if (const TableRecord* r = unconditional_domain(s, *p))
                    ++domain_first[s.lookups->variables[r->variable_first] + 1];
            for (std::size_t x = 0; x < s.int_domains.size(); ++x)
                domain_first[x + 1] += domain_first[x];
            Pool<std::uint32_t> next(domain_first.begin(), domain_first.end() - 1);
            Pool<std::uint32_t> domain_tables(domain_first.back());
            for (const std::uint32_t* p = first; p != last; ++p)
                if (const TableRecord* r = unconditional_domain(s, *p))
                    domain_tables[next[s.lookups->variables[r->variable_first]]++] = s.operations[*p].index;
            state.domain_tables = std::move(domain_tables);
            state.domain_first = std::move(domain_first);
        }

        /// Range iterator over the (min,max) pairs of a domain record.
        class DomainRecordRanges {
            const int* _pair;
            const int* _end;

        public:
            DomainRecordRanges(const Pool<int>& tuples, const TableRecord& r)
                : _pair(tuples.data() + r.tuple_first), _end(_pair + r.tuple_count) {}
            bool
            operator()() const {
                return _pair < _end;
            }
            void
            operator++() {
                _pair += 2;
            }
            int
            min() const {
                return _pair[0];
            }
            int
            max() const {
                return _pair[1];
            }
        };

        /// Return \a domain restricted to the ranges of \a allowed.
        IntSet
        intersect(const IntSet& domain, DomainRecordRanges allowed) {
            IntSetRanges current(domain);
            Iter::Ranges::Inter<IntSetRanges, DomainRecordRanges> both(current, allowed);
            return IntSet(both);
        }

    }} // namespace ModelDetail

    IntSet
    ModelPassContext::int_domain(std::uint32_t local_index) const {
        _state->inspect();
        _state->require_local(ModelVariableType::Integer, local_index);
        if (_state->domain_first.empty())
            ModelDetail::index_domain_records(*_state);
        const ModelDetail::Store& s = *_state->owned;
        const auto& bounds = s.int_domains[local_index];
        IntSet domain(bounds.min, bounds.max);
        for (std::uint32_t i = _state->domain_first[local_index]; i < _state->domain_first[local_index + 1]; ++i) {
            const auto& record = s.lookups->tables[_state->domain_tables[i]];
            domain = ModelDetail::intersect(domain, ModelDetail::DomainRecordRanges(s.lookups->tuples, record));
        }
        return domain;
    }

    namespace ModelDetail { namespace {

        using OperandVisit = std::function<void(ModelVariableType, std::uint32_t)>;

        /// Return whether the operands of a \a kind operation are its declared
        /// dependencies in the custom store.
        bool
        declares_dependencies(OperationKind kind) noexcept {
            return kind == OperationKind::CustomPropagator || kind == OperationKind::CustomBrancher ||
                   kind == OperationKind::BranchObject || kind == OperationKind::Trace;
        }

        /// Call \a visit with the pass-local index of each of the \a count
        /// authored \a type indexes of \a dependencies from \a first.
        void
        visit_dependency_span(const HandleMap& handles, ModelVariableType type, const Pool<std::uint32_t>& dependencies,
                              std::uint32_t first, std::uint32_t count, const OperandVisit& visit) {
            for (std::uint32_t i = 0; i < count; ++i)
                visit(type, pass_local_index(&handles, type, dependencies[first + i]));
        }

        /// Return the family of the variables of a \a kind trace, which is
        /// not General.
        ModelVariableType
        traced_type(TraceKind kind) noexcept {
            switch (kind) {
            case TraceKind::Integer:
                return ModelVariableType::Integer;
            case TraceKind::Boolean:
                return ModelVariableType::Boolean;
#ifdef GECODE_HAS_FLOAT_VARS
            case TraceKind::Float:
                return ModelVariableType::Float;
#endif
#ifdef GECODE_HAS_SET_VARS
            case TraceKind::Set:
                return ModelVariableType::Set;
#endif
            case TraceKind::General:
                break;
            }
            GECODE_NEVER;
            return ModelVariableType::Integer;
        }

        /**
         * Call \a visit with the declared dependencies of custom actor,
         * branching object or trace \a operation of \a state. The custom
         * store keeps authored local indexes, so the handle map of the entry
         * store translates them to the index space of the other views.
         */
        void
        visit_dependencies(const PassState& state, Operation operation, const OperandVisit& visit) {
            const CustomStore& custom = *state.owned->custom;
            if (operation.kind == OperationKind::BranchObject) {
                const BranchObjectRecord& r = custom.branch_objects[operation.index];
                if (is_bool_branch_object(r.kind))
                    visit_dependency_span(state.handles, ModelVariableType::Boolean, custom.bool_dependencies, r.first,
                                          r.count, visit);
                else
                    visit_dependency_span(state.handles, ModelVariableType::Integer, custom.int_dependencies, r.first,
                                          r.count, visit);
                return;
            }
            if (operation.kind == OperationKind::Trace) {
                const TraceRecord& r = custom.traces[operation.index];
                if (const Pool<std::uint32_t>* traced = trace_dependencies(custom, r.kind))
                    visit_dependency_span(state.handles, traced_type(r.kind), *traced, r.first, r.count, visit);
                return;
            }
            const CustomRecord& r = custom.records[operation.index];
            visit_dependency_span(state.handles, ModelVariableType::Integer, custom.int_dependencies, r.int_first,
                                  r.int_count, visit);
            visit_dependency_span(state.handles, ModelVariableType::Boolean, custom.bool_dependencies, r.bool_first,
                                  r.bool_count, visit);
#ifdef GECODE_HAS_FLOAT_VARS
            visit_dependency_span(state.handles, ModelVariableType::Float, custom.float_dependencies, r.float_first,
                                  r.float_count, visit);
#endif
#ifdef GECODE_HAS_SET_VARS
            visit_dependency_span(state.handles, ModelVariableType::Set, custom.set_dependencies, r.set_first,
                                  r.set_count, visit);
#endif
        }

    }} // namespace ModelDetail

    void
    ModelPassContext::for_each_operand(ModelPassOperation operation,
                                       const std::function<void(ModelVariableType, std::uint32_t)>& visit) const {
        _state->inspect();
        const ModelDetail::Operation entry_operation = _state->owned->operations[_state->entry_position(operation)];
        if (ModelDetail::declares_dependencies(entry_operation.kind)) {
            ModelDetail::visit_dependencies(*_state, entry_operation, visit);
            return;
        }
        if (ModelDetail::operand_scope(entry_operation.kind) == ModelDetail::OperandScope::Opaque)
            _state->reject("operation has opaque operands");
        ModelDetail::for_each_operand(
            *_state->owned, entry_operation, [&visit](std::uint32_t x) { visit(ModelVariableType::Integer, x); },
            [&visit](std::uint32_t x) { visit(ModelVariableType::Boolean, x); },
            [&visit](std::uint32_t x) { visit(ModelVariableType::Set, x); },
            [&visit](std::uint32_t x) { visit(ModelVariableType::Float, x); });
    }
    void
    ModelPassContext::run_builtin() {
        if (!_state->builtin)
            _state->reject_state("run_builtin requires a built-in replacement");
        if (_state->delegated || _state->inspected)
            _state->reject_state("run_builtin is allowed once, before inspection or edits");
        _state->delegated = true;
        try {
            _state->builtin();
        } catch (...) {
            _state->builder_failure = std::current_exception();
            throw;
        }
    }
} // namespace Gecode

// STATISTICS: model-any
