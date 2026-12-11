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

#ifndef GECODE_TEST_MODEL_SUPPORT_HH
#define GECODE_TEST_MODEL_SUPPORT_HH

/*
 * Private support shared by the Model tests and the Model benchmark: named
 * checks, small search fixtures, and the one sanctioned inspection of
 * compiled internal state.
 */

#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/print.hh>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/records/automaton.hh>
#include <gecode/model/records/distance.hh>
#include <gecode/model/records/element.hh>
#include <gecode/model/records/flow.hh>
#include <gecode/model/records/linear.hh>
#include <gecode/model/records/table.hh>
#include <gecode/model/passes-internal.hpp>
#include <gecode/model/model-internal.hpp>
#include <gecode/model/runtime-internal.hpp>
#include <gecode/model/legalize-emitter.hpp>

// test/flatzinc/model.cpp defines this before including support.hh to reach
// the FlatZinc branch-plugin internals.
#ifdef GECODE_TEST_MODEL_SUPPORT_FLATZINC
#include <gecode/flatzinc/plugin-internal.hh>
#endif

#include "test/test.hh"

#include <cstdint>
#include <iterator>
#include <memory>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace Test::ModelSupport {

    using namespace Gecode;
    using namespace Gecode::ModelDetail;

    /// Read and rebuild compiled internal state for tests
    struct Inspector {
        static const CompiledStore&
        store(const CompiledModel& model) {
            return *Access::store(model);
        }
        /// Return the address of the store record that accessor \a record reads
        template <class Record>
        static const void*
        record_address(const Record& record) noexcept {
            return Access::record(record);
        }
        // Model has no public edit counter; tests read the identity and
        // revision to show that a rejected call leaves the model untouched.
        /// Return the origin identity of \a model, zero once consumed or empty
        static std::uint32_t
        identity(const Gecode::Model& model) noexcept {
            return Access::store(model) ? Access::store(model)->origin : 0;
        }
        /// Return the edit revision of \a model, zero once consumed or empty
        static std::uint64_t
        revision(const Gecode::Model& model) noexcept {
            return Access::store(model) ? Access::store(model)->revision : 0;
        }
        /// Return the number of open lists of \a model
        static std::size_t
        open_list_count(const Gecode::Model& model) noexcept {
            const Store* s = Access::store(model).get();
            return s && s->open_lists ? s->open_lists->declarations.size() : 0;
        }
        /// Return the compile store behind \a context
        static const Store&
        pass_store(const ModelPassContext& context) {
            return *Access::state(context)->owned;
        }
        /// Return the ancestry size of the compile store behind \a context
        static std::size_t
        pass_ancestry(const ModelPassContext& context) {
            return Access::state(context)->owned->ancestry.size();
        }
        /// Return the token of the first entry operation of \a kind in
        /// \a context, which needs no public view.
        static ModelPassOperation
        entry_operation(const ModelPassContext& context, OperationKind kind) {
            (void)context.int_domains();
            const auto& state = *Access::state(context);
            for (std::size_t i = 0; i < state.entry_count; i++)
                if (state.owned->operations[i].kind == kind)
                    return Access::make<ModelPassOperation>(state.invocation, i);
            throw std::logic_error("operation kind is not in the pass entry stream");
        }
        /// Return the integer variables that \a space keeps
        static const IntVarArray&
        retained_ints(const ModelSpace& space) {
            return family_variables<IntFamily>(space);
        }
        /// Return the Boolean variables that \a space keeps
        static const BoolVarArray&
        retained_bools(const ModelSpace& space) {
            return family_variables<BoolFamily>(space);
        }
#ifdef GECODE_HAS_FLOAT_VARS
        /// Return the float variables that \a space keeps
        static const FloatVarArray&
        retained_floats(const ModelSpace& space) {
            return family_variables<FloatFamily>(space);
        }
#endif
#ifdef GECODE_HAS_SET_VARS
        /// Return the set variables that \a space keeps
        static const SetVarArray&
        retained_sets(const ModelSpace& space) {
            return family_variables<SetFamily>(space);
        }
#endif
        struct ImplicationRow {
            std::uint32_t antecedent, consequent;
            BoolConnectiveOpcode opcode;
            unsigned char ipl, generated;
            bool
            operator==(const ImplicationRow& other) const noexcept {
                return antecedent == other.antecedent && consequent == other.consequent && opcode == other.opcode &&
                       ipl == other.ipl && generated == other.generated;
            }
        };
        static std::vector<ImplicationRow>
        implication_rows(const CompiledModel& model) {
            if (!Access::store(model))
                return {};
            return implication_rows(*Access::store(model));
        }
        static std::vector<ImplicationRow>
        implication_rows(const Records& store) {
            std::vector<ImplicationRow> rows;
            if (!store.core)
                return rows;
            for (const auto& operation : store.operations) {
                if (operation.kind != OperationKind::BoolConnective)
                    continue;
                const auto& record = store.core->connectives[operation.index];
                const BoolConnectiveOpcode opcode = record.opcode;
                if ((opcode != BoolConnectiveOpcode::LeftImp && opcode != BoolConnectiveOpcode::RightImp) ||
                    record.terminals != 4U || record.result != 1U)
                    continue;
                rows.push_back({opcode == BoolConnectiveOpcode::LeftImp ? record.right : record.left,
                                opcode == BoolConnectiveOpcode::LeftImp ? record.left : record.right, opcode,
                                record.ipl, operation.flags});
            }
            return rows;
        }
        /**
         * Return the implication rows right after the built-in
         * `implication-chain` pass compiles \a model at O0.
         *
         * Before the pass runs, the first connective gets graph-generated marker
         * \a first_marker and later ones \a later_marker. The pipeline clears
         * these markers after `auto-table`, so they are observed inside the pass.
         */
        static std::vector<ImplicationRow>
        marked_implication_rows(const Gecode::Model& model, unsigned char first_marker, unsigned char later_marker) {
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Direct;
            options.enable_passes = {"implication-chain"};
            std::vector<ImplicationRow> rows;
            model_replace_pass(options, "implication-chain", [&](ModelPassContext& context) {
                Store& store = *Access::state(context)->owned;
                bool first = true;
                for (auto& operation : store.operations)
                    if (operation.kind == OperationKind::BoolConnective) {
                        operation.flags = first ? first_marker : later_marker;
                        first = false;
                    }
                context.run_builtin();
                rows = implication_rows(store);
            });
            (void)model.compile(options);
            return rows;
        }
    };

    /// Return \a holds, logging \a description to olog when it does not hold
    inline bool
    check(bool holds, const char* description) {
        if (!holds)
            olog << "Model check failed: " << description << '\n';
        return holds;
    }

    /**
     * Record views of a compiled model.
     *
     * The record API reads records only during a pass callback. Tests also
     * check what compilation leaves in the artifact, so each nested struct
     * reads the compiled store with the member names and exceptions of one
     * family class.
     */
    struct Compiled {
        /// Return the accessor view of all records of \a pool, empty without one
        template <class Record, class Stored>
        static ModelRecordView<Record>
        records(const Pool<Stored>* pool) noexcept {
            if (!pool)
                return {};
            return Access::make<ModelRecordView<Record>>(static_cast<const void*>(pool->data()), pool->size(),
                                                         sizeof(Stored));
        }
        /// Return record \a index of \a pool
        template <class Stored>
        static const Stored&
        record(const Pool<Stored>* pool, std::size_t index) {
            if (!pool || index >= pool->size())
                throw ModelOutOfRange("Compiled: record index out of range");
            return (*pool)[index];
        }
        /// Return \a count entries of \a values from \a first
        template <class T>
        static std::span<const T>
        payload(const Pool<T>& values, std::size_t first, std::size_t count) {
            if (first > values.size() || count > values.size() - first)
                throw ModelOutOfRange("Compiled: payload range out of bounds");
            return {count ? values.data() + first : nullptr, count};
        }
        /// Return the store of \a model, null for an empty artifact
        static const CompiledStore*
        store(const CompiledModel& model) noexcept {
            return Access::store(model).get();
        }

        struct IntArithmetic {
            static ModelRecordView<ModelIntArithmeticRecord>
            records(const CompiledModel& model) {
                const CompiledStore* s = store(model);
                return Compiled::records<ModelIntArithmeticRecord>(s && s->core ? &s->core->int_arithmetic : nullptr);
            }
        };

        struct IntFactor {
            static ModelRecordView<ModelIntFactorRecord>
            records(const CompiledModel& model) {
                const CompiledStore* s = store(model);
                return Compiled::records<ModelIntFactorRecord>(s && s->core ? &s->core->int_factors : nullptr);
            }
            static std::span<const std::uint32_t>
            factors(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = record(s && s->core ? &s->core->int_factors : nullptr, index);
                return payload(s->core->int_factor_variables, r.first, r.count);
            }
        };

        struct Extrema {
            static ModelRecordView<ModelExtremaRecord>
            records(const CompiledModel& model) {
                const CompiledStore* s = store(model);
                return Compiled::records<ModelExtremaRecord>(s && s->globals ? &s->globals->extrema.records : nullptr);
            }
            static std::span<const std::uint32_t>
            variables(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = record(s && s->globals ? &s->globals->extrema.records : nullptr, index);
                return payload(s->globals->extrema.variables, r.first, r.count);
            }
            static std::span<const std::uint32_t>
            presences(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = record(s && s->globals ? &s->globals->extrema.records : nullptr, index);
                if (!(r.flags & ExtremaFlag::optional))
                    return {};
                return payload(s->globals->extrema.presences, r.first, r.count);
            }
        };

        struct Automaton {
            static ModelRecordView<ModelAutomatonRecord>
            records(const CompiledModel& model) {
                const CompiledStore* s = store(model);
                return Compiled::records<ModelAutomatonRecord>(s && s->automata ? &s->automata->records : nullptr);
            }
            static std::span<const std::uint32_t>
            variables(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = record(s && s->automata ? &s->automata->records : nullptr, index);
                return payload(s->automata->variables, r.variable_first, r.variable_count);
            }
            static std::span<const DFA::Transition>
            transitions(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = record(s && s->automata ? &s->automata->records : nullptr, index);
                return payload(s->automata->transitions, r.transition_first, r.transition_count);
            }
            static ModelRecordView<ModelCostRegularRecord>
            cost_records(const CompiledModel& model) {
                const CompiledStore* s = store(model);
                return Compiled::records<ModelCostRegularRecord>(s && s->automata ? &s->automata->cost_regular_records
                                                                                  : nullptr);
            }
            static std::span<const int>
            costs(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = record(s && s->automata ? &s->automata->cost_regular_records : nullptr, index);
                return payload(s->automata->regular_costs, r.cost_first,
                               static_cast<std::size_t>(r.states) * r.symbols);
            }
            static std::span<const int>
            cost_transitions(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = record(s && s->automata ? &s->automata->cost_regular_records : nullptr, index);
                return payload(s->automata->regular_transitions, r.transition_first,
                               static_cast<std::size_t>(r.states) * r.symbols);
            }
        };

        struct Element {
            static ModelRecordView<ModelElementRecord>
            records(const CompiledModel& model) {
                const CompiledStore* s = store(model);
                return Compiled::records<ModelElementRecord>(s && s->lookups ? &s->lookups->elements : nullptr);
            }
            static ModelRecordView<ModelElement2DRecord>
            records2d(const CompiledModel& model) {
                const CompiledStore* s = store(model);
                return Compiled::records<ModelElement2DRecord>(s && s->lookups ? &s->lookups->elements2d : nullptr);
            }
            static std::span<const int>
            constants(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                return constant_payload(s, record(s && s->lookups ? &s->lookups->elements : nullptr, index));
            }
            static std::span<const int>
            constants2d(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                return constant_payload(s, record(s && s->lookups ? &s->lookups->elements2d : nullptr, index));
            }
            static std::span<const std::uint32_t>
            variables(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                return variable_payload(s, record(s && s->lookups ? &s->lookups->elements : nullptr, index));
            }
            static std::span<const std::uint32_t>
            variables2d(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                return variable_payload(s, record(s && s->lookups ? &s->lookups->elements2d : nullptr, index));
            }

        private:
            template <class Stored>
            static std::span<const int>
            constant_payload(const CompiledStore* s, const Stored& r) {
                if (r.payload_kind != ModelElementPayloadKind::ConstantInt &&
                    r.payload_kind != ModelElementPayloadKind::ConstantBool)
                    throw ModelInvalidArgument("Compiled::Element: variable payload");
                return payload(s->lookups->element_constants, r.payload_first, r.payload_count);
            }
            template <class Stored>
            static std::span<const std::uint32_t>
            variable_payload(const CompiledStore* s, const Stored& r) {
                if (r.payload_kind != ModelElementPayloadKind::IntVariables &&
                    r.payload_kind != ModelElementPayloadKind::BoolVariables)
                    throw ModelInvalidArgument("Compiled::Element: constant payload");
                return payload(s->lookups->variables, r.payload_first, r.payload_count);
            }
        };

        struct Table {
            /// Return the stored opcode of \a record, which the record API omits
            static TableOpcode
            opcode(const ModelTableRecord& record) noexcept {
                return static_cast<const TableRecord*>(Access::record(record))->opcode;
            }
            static ModelRecordView<ModelTableRecord>
            records(const CompiledModel& model) {
                const CompiledStore* s = store(model);
                return Compiled::records<ModelTableRecord>(s && s->lookups ? &s->lookups->tables : nullptr);
            }
            static std::span<const std::uint32_t>
            variables(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = record(s && s->lookups ? &s->lookups->tables : nullptr, index);
                return payload(s->lookups->variables, r.variable_first, r.variable_count);
            }
            static std::span<const std::uint32_t>
            presences(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = record(s && s->lookups ? &s->lookups->tables : nullptr, index);
                if (!(r.flags & TableFlag::optional))
                    return {};
                return payload(s->lookups->table_presences, r.presence_first, r.variable_count);
            }
            static std::span<const int>
            tuples(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = record(s && s->lookups ? &s->lookups->tables : nullptr, index);
                return payload(s->lookups->tuples, r.tuple_first, r.tuple_count);
            }
        };

        struct Flow {
            static ModelRecordView<ModelFlowRecord>
            records(const CompiledModel& model) {
                const CompiledStore* s = store(model);
                return Compiled::records<ModelFlowRecord>(s && s->graphs ? &s->graphs->flows.records : nullptr);
            }
            static std::span<const int>
            from(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = flow(s, index);
                return payload(s->graphs->flows.from, r.arc_first, r.arc_count);
            }
            static std::span<const int>
            to(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = flow(s, index);
                return payload(s->graphs->flows.to, r.arc_first, r.arc_count);
            }
            static std::span<const std::uint32_t>
            variables(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = flow(s, index);
                return payload(s->graphs->flows.variables, r.arc_first, r.arc_count);
            }
            static std::span<const int>
            balances(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = flow(s, index);
                return payload(s->graphs->flows.balances, r.balance_first, r.balance_count);
            }
            static std::span<const int>
            weights(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = flow(s, index);
                if (!(r.flags & FlowFlag::cost))
                    return {};
                return payload(s->graphs->flows.weights, r.weight_first, r.arc_count);
            }
            static std::uint32_t
            cost(const CompiledModel& model, std::size_t index) {
                const auto& r = flow(store(model), index);
                if (!(r.flags & FlowFlag::cost))
                    throw ModelInvalidState("Compiled::Flow: record has no cost");
                return r.cost;
            }

        private:
            static const FlowRecord&
            flow(const CompiledStore* s, std::size_t index) {
                return record(s && s->graphs ? &s->graphs->flows.records : nullptr, index);
            }
        };

        struct Distance {
            static ModelRecordView<ModelDistanceRecord>
            records(const CompiledModel& model) {
                const CompiledStore* s = store(model);
                return Compiled::records<ModelDistanceRecord>(s && s->globals ? &s->globals->distances.records
                                                                              : nullptr);
            }
            static std::span<const std::uint32_t>
            variables(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = distance(s, index);
                return payload(s->globals->distances.variables, r.first, r.count);
            }
            static std::span<const int>
            requirements(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = distance(s, index);
                if (!(r.flags & DistanceFlag::requirements))
                    return {};
                return payload(s->globals->distances.requirements, r.requirement_first,
                               static_cast<std::size_t>(r.count) * r.count);
            }
            static const IntDistance&
            distance(const CompiledModel& model, std::size_t index) {
                const CompiledStore* s = store(model);
                const auto& r = distance(s, index);
                if (r.opcode != ModelDistanceOpcode::MinimumDistance)
                    throw ModelOutOfRange("Compiled::Distance: record has no metric");
                return record(&s->globals->distances.metrics, r.metric);
            }

        private:
            static const DistanceRecord&
            distance(const CompiledStore* s, std::size_t index) {
                return record(s && s->globals ? &s->globals->distances.records : nullptr, index);
            }
        };
    };

    /// Return the number of solutions of \a model found by depth-first search
    inline unsigned int
    solution_count(const Gecode::CompiledModel& model) {
        const std::unique_ptr<Gecode::ModelSpace> root = model.root();
        Gecode::DFS<Gecode::ModelSpace> search(root.get());
        unsigned int count = 0;
        while (std::unique_ptr<Gecode::ModelSpace> solution{search.next()})
            ++count;
        return count;
    }

    /// One solution: the values of the projected integers, then Booleans
    using Solution = std::vector<int>;

    /// Return the handles of \a x, in order
    inline std::vector<Gecode::IntRef>
    handles(const Gecode::Model::IntRefArray& x) {
        return {x.begin(), x.end()};
    }

    /// Return the handles of \a x, in order
    inline std::vector<Gecode::BoolRef>
    handles(const Gecode::Model::BoolRefArray& x) {
        return {x.begin(), x.end()};
    }

    /// Return the indexes 0 to \a n - 1
    inline std::vector<std::uint32_t>
    first_indexes(std::size_t n) {
        std::vector<std::uint32_t> indexes(n);
        for (std::size_t i = 0; i < n; i++)
            indexes[i] = static_cast<std::uint32_t>(i);
        return indexes;
    }

    /// Return a plan that branches on every compiled integer and Boolean of \a compiled
    inline Gecode::ModelBranchPlan
    complete_branch_plan(const Gecode::CompiledModel& compiled) {
        using Gecode::ModelVariableGroupSource;
        using Gecode::ModelVariableType;
        std::vector<Gecode::ModelVariableGroup> groups;
        if (compiled.int_var_count() > 0)
            groups.emplace_back("ints", ModelVariableType::Integer, ModelVariableGroupSource::Explicit,
                                first_indexes(compiled.int_var_count()));
        if (compiled.bool_var_count() > 0)
            groups.emplace_back("bools", ModelVariableType::Boolean, ModelVariableGroupSource::Explicit,
                                first_indexes(compiled.bool_var_count()));
        return Gecode::ModelBranchPlan(std::move(groups), INT_VAR_NONE(), INT_VAL_MIN(), BOOL_VAR_NONE(),
                                       BOOL_VAL_MIN());
    }

    /**
     * Return the sorted, distinct values that \a read returns for the
     * solutions of \a compiled. The search branches on every compiled integer
     * and Boolean instead of the recorded branchings, so the variables that
     * \a read reads need no branching of their own.
     */
    template <class Read>
    std::vector<Solution>
    read_solutions(const Gecode::CompiledModel& compiled, const Read& read) {
        std::vector<Solution> solutions;
        const std::unique_ptr<Gecode::ModelSpace> root = compiled.root(complete_branch_plan(compiled));
        Gecode::DFS<Gecode::ModelSpace> search(root.get());
        while (std::unique_ptr<Gecode::ModelSpace> solution{search.next()})
            solutions.push_back(read(*solution));
        std::ranges::sort(solutions);
        solutions.erase(std::ranges::unique(solutions).begin(), solutions.end());
        return solutions;
    }

    /// Return the solutions of \a compiled projected on \a integers and then \a booleans, as read_solutions()
    inline std::vector<Solution>
    solution_set(const Gecode::CompiledModel& compiled, const std::vector<Gecode::IntRef>& integers,
                 const std::vector<Gecode::BoolRef>& booleans) {
        return read_solutions(compiled, [&](const Gecode::ModelSpace& solution) {
            Solution values;
            values.reserve(integers.size() + booleans.size());
            for (auto x : integers)
                values.push_back(solution.var(x).val());
            for (auto b : booleans)
                values.push_back(solution.var(b).val());
            return values;
        });
    }

    /**
     * Return the solutions of \a compiled projected on the integers and
     * Booleans of its declared and branching variable groups, in group order,
     * as read_solutions(). Compiles of one model list the same groups, so
     * their sets compare without handles.
     */
    inline std::vector<Solution>
    solution_set(const Gecode::CompiledModel& compiled) {
        const auto groups = compiled.variable_groups();
        return read_solutions(compiled, [&](const Gecode::ModelSpace& solution) {
            Solution values;
            for (const auto& group : groups)
                if (group.type == Gecode::ModelVariableType::Integer)
                    std::ranges::copy(solution.int_values(group), std::back_inserter(values));
                else if (group.type == Gecode::ModelVariableType::Boolean)
                    std::ranges::copy(solution.bool_values(group), std::back_inserter(values));
            return values;
        });
    }

    /**
     * Return whether \a model has the same solutions, projected as by
     * solution_set(), when compiled with \a options as with \a reference.
     * Logs both solution counts when the sets differ.
     */
    inline bool
    keeps_solutions(const Gecode::Model& model, const Gecode::ModelCompileOptions& options,
                    const Gecode::ModelCompileOptions& reference, const std::vector<Gecode::IntRef>& integers,
                    const std::vector<Gecode::BoolRef>& booleans = {}) {
        const auto expected = solution_set(model.compile(reference), integers, booleans);
        const auto actual = solution_set(model.compile(options), integers, booleans);
        if (actual == expected)
            return true;
        if (opt.log)
            olog << "Model solution sets differ: " << actual.size() << " solutions instead of " << expected.size()
                 << '\n';
        return false;
    }

    /**
     * Return whether \a action, which draws the same origins on every run,
     * draws none. Concurrent tests only add draws, so one run that sees no
     * draw proves it; \a action reruns until one does or attempts run out.
     */
    template <class Action>
    bool
    draws_no_origin(const Action& action) {
        for (int attempt = 0; attempt < 1000; ++attempt) {
            const std::uint32_t before = Inspector::identity(Gecode::Model());
            action();
            if (Inspector::identity(Gecode::Model()) == before + 1)
                return true;
        }
        return false;
    }

    /**
     * Return whether \a action draws no origin when it runs on a fresh result
     * of \a prepare, whose own draws do not count. Reruns as draws_no_origin.
     */
    template <class Prepare, class Action>
    bool
    draws_no_origin(const Prepare& prepare, const Action& action) {
        for (int attempt = 0; attempt < 1000; ++attempt) {
            auto prepared = prepare();
            const std::uint32_t before = Inspector::identity(Gecode::Model());
            action(prepared);
            if (Inspector::identity(Gecode::Model()) == before + 1)
                return true;
        }
        return false;
    }

    /**
     * Compile \a model with \a options and an extra pass at \a placement that
     * calls \a observe, which reads the records through the public views.
     * The extra pass shows up in pass_names(), so compare pass names on a
     * compile without it.
     */
    inline Gecode::CompiledModel
    compile_observed(
        const Gecode::Model& model, Gecode::ModelCompileOptions options, Gecode::ModelRewritePass observe,
        Gecode::ModelPassPlacement placement = Gecode::ModelPassPlacement::before("lowering-preparation")) {
        Gecode::model_add_pass(options, "test/observe", std::move(placement), std::move(observe));
        return model.compile(options);
    }

    /// One integer linear of a pass context with its terms.
    struct IntLinearRow {
        Gecode::ModelPassOperation operation;
        Gecode::ModelRecordView<Gecode::ModelIntTerm> terms;
        Gecode::IntRelType relation;
        int right;
        Gecode::IntPropLevel ipl;
    };

    /// Return the integer linears of \a context in operation order.
    inline std::vector<IntLinearRow>
    int_linears(const Gecode::ModelPassContext& context) {
        std::vector<IntLinearRow> rows;
        for (const auto& r : Gecode::ModelIntLinear::records(context))
            rows.push_back({r.operation, Gecode::ModelIntLinear::terms(context, r.index), r.record.relation(),
                            r.record.right(), r.record.ipl()});
        return rows;
    }

    /// Return the propagation levels of the integer linears that a compile of
    /// \a model with \a options has before lowering preparation
    inline std::vector<Gecode::IntPropLevel>
    linear_levels(const Gecode::Model& model, const Gecode::ModelCompileOptions& options) {
        std::vector<Gecode::IntPropLevel> levels;
        (void)compile_observed(model, options, [&](Gecode::ModelPassContext& context) {
            for (const auto& linear : Gecode::ModelIntLinear::records(context))
                levels.push_back(linear.record.ipl());
        });
        return levels;
    }

    /**
     * Return the lines of section \a heading of print(\a model), without
     * their indentation. The print format is for reading, not a stable
     * interface; use this only where no typed view shows the property.
     */
    inline std::vector<std::string>
    printed_section(const Gecode::CompiledModel& model, std::string_view heading) {
        std::ostringstream text;
        Gecode::print(text, model);
        std::istringstream in(text.str());
        std::vector<std::string> section;
        bool inside = false;
        for (std::string line; std::getline(in, line);) {
            if (!line.starts_with("  ")) {
                inside = line.size() == heading.size() + 1 && line.starts_with(heading) && line.back() == ':';
                continue;
            }
            if (inside)
                section.push_back(line.substr(2));
        }
        return section;
    }

    // Helpers shared by several Model test files

    /// Whether \a model legalizes to the same store at O2 with and without
    /// cse, and both compilations agree with O1 on status and solutions.
    inline bool
    legalizes_independently_of_cse(const Gecode::Model& model) {
        struct Legalized {
            std::size_t integers, booleans;
        };
        std::vector<Legalized> legalized;
        std::vector<CompiledModel> artifacts;
        for (bool cse : {true, false}) {
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Advanced;
            if (!cse)
                options.disable_passes = {"cse"};
            model_add_pass(options, "test/legalized", ModelPassPlacement::after("compact-cumulative-legalization"),
                           [&](ModelPassContext& context) {
                               legalized.push_back({context.int_domains().size(), context.bool_domains().size()});
                           });
            artifacts.push_back(model.compile(options));
        }
        const CompiledModel basic = model.compile(ModelCompileLevel::Basic);
        const SpaceStatus status = basic.root()->status();
        const auto solutions = solution_set(basic);
        if (legalized.size() != 2 || legalized[0].integers != legalized[1].integers ||
            legalized[0].booleans != legalized[1].booleans || status == SS_FAILED)
            return false;
        for (const auto& artifact : artifacts)
            if (artifact.root()->status() != status || solution_set(artifact) != solutions)
                return false;
        return true;
    }

    /// Return the number of solutions of \a root, which this call owns
    template <class SpaceType>
    inline unsigned int
    solutions(SpaceType* root) {
        const std::unique_ptr<SpaceType> owned(root);
        DFS<SpaceType> search(owned.get());
        unsigned int count = 0;
        while (std::unique_ptr<SpaceType> solution{search.next()})
            ++count;
        return count;
    }

    struct BranchSignal {
        int position;
        int value;
        std::string alternative;
    };

    inline BranchSignal
    branch_signal(Space& space) {
        if (space.status() != SS_BRANCH)
            return {-1, 0, {}};
        const Choice* choice = space.choice();
        const auto& selected = static_cast<const PosValChoice<int>&>(*choice);
        std::ostringstream alternative;
        space.print(*choice, 0, alternative);
        BranchSignal signal{selected.pos().pos, selected.val(), alternative.str()};
        delete choice;
        return signal;
    }

    inline bool
    same_signal(const BranchSignal& x, const BranchSignal& y) {
        return x.position == y.position && x.value == y.value && x.alternative == y.alternative;
    }

    inline constexpr ModelCompileLevel order_levels[] = {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                         ModelCompileLevel::Advanced, ModelCompileLevel::Full};

    /// Whether \a post throws \a E and leaves the revision of \a model unchanged
    template <class E, class Post>
    bool
    rejects(const Gecode::Model& model, const Post& post) {
        const std::uint64_t revision = Inspector::revision(model);
        try {
            post();
        } catch (const E&) {
            return Inspector::revision(model) == revision;
        }
        return false;
    }
} // namespace Test::ModelSupport

/// Return the compile diagnostics recorded for \a model
inline const Gecode::ModelDetail::CompileDiagnostics&
diagnostics(const Gecode::CompiledModel& model) {
    return Gecode::ModelDetail::Access::store(model)->artifact.diagnostics;
}

#endif

// STATISTICS: test-model
