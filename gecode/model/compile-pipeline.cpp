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
#include <gecode/model/compile-internal.hpp>

#include <algorithm>
#include <iterator>
#include <limits>
#include <span>

namespace Gecode {
    namespace ModelDetail {

        namespace {

            void
            append_graph_auxiliaries(ModelDetail::Store& s, std::size_t int_first, std::size_t bool_first) {
                if (!s.custom)
                    return;
                const bool has_graph_auxiliaries = std::any_of(
                    s.custom->callbacks.begin(), s.custom->callbacks.end(),
                    [](const std::shared_ptr<const ModelDetail::CustomCallback>& callback) {
                        return dynamic_cast<const ModelDetail::GraphAuxiliaryCallback*>(callback.get()) != nullptr;
                    });
                if (!has_graph_auxiliaries)
                    return;
                // Compilation must not alter callbacks shared with an authored model.
                if (s.custom.use_count() != 1)
                    s.custom = std::make_shared<ModelDetail::CustomStore>(*s.custom);
                auto& custom = *s.custom;
                for (std::size_t i = 0; i < custom.callbacks.size(); i++) {
                    auto callback =
                        std::dynamic_pointer_cast<const ModelDetail::GraphAuxiliaryCallback>(custom.callbacks[i]);
                    if (!callback)
                        continue;
                    auto& record = custom.records[i];
                    ModelDetail::Pool<std::uint32_t> integers(custom.int_dependencies.begin() + record.int_first,
                                                              custom.int_dependencies.begin() + record.int_first +
                                                                  record.int_count);
                    ModelDetail::Pool<std::uint32_t> booleans(custom.bool_dependencies.begin() + record.bool_first,
                                                              custom.bool_dependencies.begin() + record.bool_first +
                                                                  record.bool_count);
                    for (std::size_t j = int_first; j < s.int_domains.size(); j++)
                        integers.push_back(static_cast<std::uint32_t>(j));
                    for (std::size_t j = bool_first; j < s.bool_domains.size(); j++)
                        booleans.push_back(static_cast<std::uint32_t>(j));
                    if (integers.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
                        booleans.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
                        integers.size() > std::numeric_limits<std::uint32_t>::max() - custom.int_dependencies.size() ||
                        booleans.size() > std::numeric_limits<std::uint32_t>::max() - custom.bool_dependencies.size())
                        throw ModelLimitExceeded("Model::compile: graph auxiliary completion is too wide");
                    auto expanded = std::make_shared<ModelDetail::GraphAuxiliaryCallback>(
                        callback->name, callback->callback, integers.size(), booleans.size());
                    const std::uint32_t integer_start = static_cast<std::uint32_t>(custom.int_dependencies.size());
                    const std::uint32_t boolean_start = static_cast<std::uint32_t>(custom.bool_dependencies.size());
                    custom.int_dependencies.append(integers.begin(), integers.end());
                    custom.bool_dependencies.append(booleans.begin(), booleans.end());
                    record.int_first = integer_start;
                    record.bool_first = boolean_start;
                    record.int_count = static_cast<std::uint32_t>(integers.size());
                    record.bool_count = static_cast<std::uint32_t>(booleans.size());
                    custom.callbacks[i] = std::move(expanded);
                }
            }

            // Need predicates: whether operation op of s still needs a legalization
            // pass. Each first tests op.kind, so at most one pass owns an operation.

            bool
            needs_graph_legalization(const Store&, const Operation& op) {
                switch (op.kind) {
                case OperationKind::Reachability:
                case OperationKind::Tree:
                case OperationKind::WeightedTree:
                case OperationKind::Path:
                case OperationKind::Steiner:
                    return true;
                default:
                    return false;
                }
            }
            bool
            needs_static_symmetry_legalization(const Store&, const Operation& op) {
                return op.kind == OperationKind::Symmetry;
            }
            bool
            needs_sort_by_legalization(const Store& s, const Operation& op) {
                return op.kind == OperationKind::Order &&
                       s.globals->orders.records[op.index].opcode == ModelDetail::OrderOpcode::SortBy;
            }
            bool
            needs_alternative_span_legalization(const Store&, const Operation& op) {
                return op.kind == OperationKind::SpanScheduling;
            }
            bool
            needs_flexible_unary_legalization(const Store& s, const Operation& op) {
                return op.kind == OperationKind::CumulativeScheduling &&
                       ModelDetail::is_derived_end_unary(s.scheduling->cumulative_records[op.index]);
            }
            bool
            needs_optional_cumulatives_legalization(const Store& s, const Operation& op) {
                return op.kind == OperationKind::CumulativeScheduling &&
                       s.scheduling->cumulative_records[op.index].kind ==
                           ModelDetail::CumulativeSchedulingKind::OptionalCumulatives;
            }
            bool
            needs_packing_legalization(const Store& s, const Operation& op) {
                if (op.kind != OperationKind::Packing)
                    return false;
                const auto kind = s.scheduling->packing.records[op.index].kind;
                return kind == ModelDetail::PackingKind::Knapsack ||
                       kind == ModelDetail::PackingKind::OptionalBinPackingLoad ||
                       kind == ModelDetail::PackingKind::RectangleNonstrict;
            }
            bool
            needs_array_update_legalization(const Store&, const Operation& op) {
                return op.kind == OperationKind::ArrayUpdate;
            }
#ifdef GECODE_HAS_FLOAT_VARS
            bool
            needs_float_piecewise_legalization(const Store&, const Operation& op) {
                return op.kind == OperationKind::FloatPiecewise || op.kind == OperationKind::FloatConditional;
            }
            bool
            needs_float_neural_legalization(const Store&, const Operation& op) {
                return op.kind == OperationKind::FloatNeural;
            }
#else
            // Without float variables no operation needs the float legalizers.
            constexpr std::nullptr_t needs_float_piecewise_legalization = nullptr;
            constexpr std::nullptr_t needs_float_neural_legalization = nullptr;
#endif
            bool
            needs_expression_legalization(const Store&, const Operation& op) {
                switch (op.kind) {
                case OperationKind::IntExpression:
                case OperationKind::BoolExpression:
#ifdef GECODE_HAS_FLOAT_VARS
                case OperationKind::FloatExpression:
#endif
#ifdef GECODE_HAS_SET_VARS
                case OperationKind::SetExpression:
#endif
                    return true;
                default:
                    return false;
                }
            }
            bool
            needs_reification_legalization(const Store& s, const Operation& op) {
                return op.kind == OperationKind::Reified && s.core->reifications[op.index].literal != 0;
            }
            bool
            needs_boolean_legalization(const Store& s, const Operation& op) {
                return op.kind == OperationKind::RawBoolClause ||
                       (op.kind == OperationKind::BoolConnective &&
                        ModelDetail::bool_connective_needs_rewrite(s.core->connectives[op.index]));
            }
            bool
            needs_bool2int_to_channel(const Store&, const Operation& op) {
                return op.kind == OperationKind::Bool2Int;
            }
            bool
            needs_integer_arithmetic_legalization(const Store& s, const Operation& op) {
                if (op.kind != OperationKind::IntArithmetic)
                    return false;
                const auto opcode = s.core->int_arithmetic[op.index].opcode;
                return opcode == ModelIntArithmeticOpcode::IntPlus || opcode == ModelIntArithmeticOpcode::IntMinus ||
                       opcode == ModelIntArithmeticOpcode::IntNegate;
            }
            bool
            needs_int_global_legalization(const Store& s, const Operation& op) {
                return op.kind == OperationKind::IntGlobal &&
                       ModelDetail::int_global_needs_rewrite(s.globals->int_globals.records[op.index]);
            }
#ifdef GECODE_HAS_SET_VARS
            bool
            needs_set_global_legalization(const Store&, const Operation& op) {
                return op.kind == OperationKind::SetGlobal;
            }
#else
            // Without set variables no operation needs the set-global legalizer.
            constexpr std::nullptr_t needs_set_global_legalization = nullptr;
#endif
            bool
            needs_count_global_legalization(const Store& s, const Operation& op) {
                if (op.kind != OperationKind::CountGlobal)
                    return false;
                // Native count would close an open GccBounds row.
                const auto& r = s.globals->count_globals.records[op.index];
                return (r.flags & (ModelDetail::CountGlobalFlag::reified | ModelDetail::CountGlobalFlag::optional)) ||
                       (r.kind == ModelDetail::CountGlobalKind::GccBounds &&
                        !(r.flags & ModelDetail::CountGlobalFlag::closed));
            }
            /// Count-matches rows whose offsets the native propagator cannot hold.
            bool
            needs_count_matches_legalization(const Store& s, const Operation& op) {
                if (op.kind != OperationKind::CountGlobal)
                    return false;
                const auto& r = s.globals->count_globals.records[op.index];
                return r.kind == ModelDetail::CountGlobalKind::CountMatches &&
                       ModelDetail::count_matches_needs_rewrite(s, r);
            }
            bool
            needs_network_flow_legalization(const Store&, const Operation& op) {
                return op.kind == OperationKind::NetworkFlow;
            }
            bool
            needs_regular_to_dfa(const Store&, const Operation& op) {
                return op.kind == OperationKind::Regular || op.kind == OperationKind::RegularNfa ||
                       op.kind == OperationKind::RawCostRegular;
            }
            bool
            needs_compact_cumulative_legalization(const Store& s, const Operation& op) {
                return op.kind == OperationKind::CumulativeScheduling &&
                       ModelDetail::needs_compact_cumulative(*s.scheduling, s.scheduling->cumulative_records[op.index],
                                                             s.int_domains);
            }

            /// Whether \a s has deferred expressions or a pending expression objective.
            bool
            has_expressions(const Store& s) {
                return ModelDetail::has_expression_records(s) ||
                       s.objective.kind == ModelDetail::ObjectiveKind::Pending;
            }

            /// Lower the deferred expressions of \a owned and a pending expression
            /// objective to typed records. On failure \a owned keeps its store.
            void
            legalize_expressions(std::unique_ptr<Store>& owned) {
                ModelDetail::align_pass_retention(*owned);
                compilation_check();
                if (!has_expressions(*owned))
                    return;
                // The legalizer records through a Model that adopts the store.
                Model expressions = Access::make<Model>(std::move(owned));
                try {
                    ModelDetail::ExpressionLegalizer::legalize(expressions);
                } catch (...) {
                    owned = std::move(Access::store(expressions));
                    throw;
                }
                owned = std::move(Access::store(expressions));
            }

            void
            run_graph_legalization(PipelineRun& run) {
                const Store& s = *run.owned;
                if (!s.graphs || !s.graphs->has_graph_records())
                    return;
                const auto integers = s.int_domains.size(), booleans = s.bool_domains.size();
                ModelDetail::ModelLegalizer::graphs(run.owned);
                append_graph_auxiliaries(*run.owned, integers, booleans);
                run.graph_provenance = true;
            }

            void
            run_auto_table(PipelineRun& run) {
                auto& diagnostics = run.artifact.diagnostics;
                const auto before = diagnostics.auto_tables;
                ModelDetail::ModelOptimizer::auto_table(run.owned, diagnostics,
                                                        ModelDetail::auto_table_settings(run.options), &run.handles);
                run.payload_cleanup_pending = diagnostics.auto_tables != before;
            }

            // Shorthands for the registry below.
            constexpr auto legalization = PassStage::Legalization;
            constexpr auto basic = PassStage::Basic;
            constexpr auto optimization = PassStage::Optimization;
            constexpr auto preparation = PassStage::Preparation;
            constexpr auto mandatory = PassRole::Mandatory;
            constexpr auto conditional = PassRole::Conditional;
            constexpr auto optional = PassRole::Optional;
            using Level = ModelCompileLevel;

        } // namespace

        // Optional rewrites that must see records before Basic remapping belong
        // to Legalization.
        constexpr PassDefinition
            builtin_passes[] = {{"graph-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_graph_legalization, nullptr, run_graph_legalization},
                                {"static-symmetry-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_static_symmetry_legalization, nullptr,
                                 [](PipelineRun& run) { legalize_static_symmetry(*run.owned); }},
                                {"sort-by-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_sort_by_legalization, nullptr,
                                 [](PipelineRun& run) { legalize_sort_by(*run.owned); }},
                                {"alternative-span-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_alternative_span_legalization, nullptr,
                                 [](PipelineRun& run) { legalize_span_scheduling(*run.owned); }},
                                {"flexible-unary-legalization", legalization, conditional, Level::Direct, 0,
                                 needs_flexible_unary_legalization, "flexible unary operation",
                                 [](PipelineRun& run) { legalize_flexible_unary(*run.owned); }},
                                {"optional-cumulatives-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_optional_cumulatives_legalization, nullptr,
                                 [](PipelineRun& run) { legalize_optional_cumulatives(*run.owned); }},
                                {"packing-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_packing_legalization, nullptr,
                                 [](PipelineRun& run) { legalize_packing(*run.owned); }},
                                {"array-update-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_array_update_legalization, nullptr,
                                 [](PipelineRun& run) { legalize_array_updates(*run.owned); }},
                                {"float-piecewise-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_float_piecewise_legalization, nullptr,
                                 []([[maybe_unused]] PipelineRun& run) {
#ifdef GECODE_HAS_FLOAT_VARS
                                     legalize_float_piecewise(*run.owned);
#endif
                                 }},
                                {"float-neural-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_float_neural_legalization, nullptr,
                                 []([[maybe_unused]] PipelineRun& run) {
#ifdef GECODE_HAS_FLOAT_VARS
                                     legalize_float_neural(*run.owned);
#endif
                                 }},
                                {"expression-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_expression_legalization, nullptr,
                                 [](PipelineRun& run) { legalize_expressions(run.owned); }},
                                {"reification-legalization", legalization, conditional, Level::Direct, 0,
                                 needs_reification_legalization, "literal reification",
                                 [](PipelineRun& run) { legalize_reification(*run.owned); }},
                                {"boolean-legalization", legalization, conditional, Level::Direct, 0,
                                 needs_boolean_legalization, "raw Boolean operation",
                                 [](PipelineRun& run) { legalize_boolean(*run.owned); }},
                                {"implication-chain", legalization, optional, Level::Advanced,
                                 builtin_pass_bit(PassBooleanLegalization), nullptr, nullptr,
                                 [](PipelineRun& run) {
                                     ModelDetail::ModelOptimizer::implication_chain(*run.owned, &run.handles);
                                 }},
                                {"bool2int-to-channel", legalization, conditional, Level::Direct, 0,
                                 needs_bool2int_to_channel, "bool2int operation",
                                 [](PipelineRun& run) { legalize_bool2int(*run.owned, run.artifact.bool2int_views); }},
                                {"integer-arithmetic-legalization", legalization, conditional, Level::Direct, 0,
                                 needs_integer_arithmetic_legalization, "integer arithmetic operation",
                                 [](PipelineRun& run) { legalize_integer_arithmetic(*run.owned); }},
                                {"integer-global-legalization", legalization, conditional, Level::Direct, 0,
                                 needs_int_global_legalization, "integer global",
                                 [](PipelineRun& run) { legalize_int_globals(*run.owned); }},
                                {"set-global-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_set_global_legalization, nullptr,
                                 []([[maybe_unused]] PipelineRun& run) {
#ifdef GECODE_HAS_SET_VARS
                                     legalize_set_globals(*run.owned);
#endif
                                 }},
                                {"count-global-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_count_global_legalization, nullptr,
                                 [](PipelineRun& run) { legalize_count_globals(*run.owned); }},
                                {"count-matches-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_count_matches_legalization, nullptr,
                                 [](PipelineRun& run) { legalize_count_matches(*run.owned); }},
                                {"network-flow-legalization", legalization, mandatory, Level::Direct, 0,
                                 needs_network_flow_legalization, nullptr,
                                 [](PipelineRun& run) { legalize_network_flows(*run.owned); }},
                                {"regular-to-dfa", legalization, conditional, Level::Direct, 0, needs_regular_to_dfa,
                                 "regular operation", [](PipelineRun& run) { regular_to_dfa(*run.owned); }},
                                {"auto-table", legalization, optional, Level::Full, 0, nullptr, nullptr,
                                 run_auto_table},
                                {"compact-cumulative-legalization", legalization, conditional, Level::Direct, 0,
                                 needs_compact_cumulative_legalization, "cumulative operation",
                                 [](PipelineRun& run) { legalize_compact_cumulative(*run.owned); }},
                                // Basic runs only join the pending span; flush_basic executes it.
                                {"normalization", basic, optional, Level::Basic, 0, nullptr, nullptr,
                                 [](PipelineRun& run) { run.pending_basic.stages.normalization = true; }},
                                {"aliasing", basic, optional, Level::Basic, builtin_pass_bit(PassNormalization),
                                 nullptr, nullptr, [](PipelineRun& run) { run.pending_basic.stages.aliasing = true; }},
                                {"liveness", basic, optional, Level::Basic, builtin_pass_bit(PassNormalization),
                                 nullptr, nullptr, [](PipelineRun& run) { run.pending_basic.stages.liveness = true; }},
                                {"cse", basic, optional, Level::Advanced, builtin_pass_bit(PassNormalization), nullptr,
                                 nullptr, [](PipelineRun& run) { run.pending_basic.stages.cse = true; }},
                                {"distinct-clique", optimization, optional, Level::Full, 0, nullptr, nullptr,
                                 [](PipelineRun& run) {
                                     ModelDetail::ModelOptimizer::distinct_clique(
                                         *run.owned, run.artifact.diagnostics,
                                         ModelDetail::distinct_clique_settings(run.options));
                                 }},
                                {"lifted-cumulative", optimization, optional, Level::Full, 0, nullptr, nullptr,
                                 [](PipelineRun& run) {
                                     ModelDetail::ModelOptimizer::lifted_cumulative(
                                         *run.owned, run.artifact.diagnostics,
                                         ModelDetail::lifted_cumulative_settings(run.options));
                                 }},
                                {"lowering-preparation", preparation, mandatory, Level::Direct, 0, nullptr, nullptr,
                                 [](PipelineRun& run) {
                                     run.artifact.payloads =
                                         ModelDetail::ModelOptimizer::lowering_preparation(*run.owned);
                                     run.payloads_prepared = true;
                                 }}};

        namespace {

            /// Whether builtin_passes has one row per slot, its stages are in
            /// order, and conditional rows name what they retain. The function
            /// fields are not tested: GCC's UBSan cannot fold a null test of a
            /// function pointer.
            constexpr bool
            consistent_builtin_passes() {
                const std::size_t count = sizeof(builtin_passes) / sizeof(*builtin_passes);
                if (count != BuiltinPassCount ||
                    count > static_cast<std::size_t>(std::numeric_limits<std::uint64_t>::digits))
                    return false;
                for (std::size_t i = 0; i < count; ++i) {
                    const PassDefinition& pass = builtin_passes[i];
                    if ((i && pass.stage < builtin_passes[i - 1].stage) ||
                        (pass.role != optional && pass.preset != Level::Direct) ||
                        ((pass.role == conditional) != (pass.retained != nullptr)))
                        return false;
                }
                return true;
            }
            static_assert(consistent_builtin_passes(), "built-in pass registry is inconsistent");

        } // namespace

        std::size_t
        stage_end(PassStage stage) {
            std::size_t end = 0;
            while (end < BuiltinPassCount && builtin_passes[end].stage <= stage)
                ++end;
            return end;
        }

        std::size_t
        owning_slot(const Store& s, const Operation& op) {
            for (std::size_t slot = 0; slot < BuiltinPassCount; ++slot)
                if (builtin_passes[slot].needs && builtin_passes[slot].needs(s, op))
                    return slot;
            return BuiltinPassCount;
        }

        // Built-in records are trusted, so no structural scan precedes this.
        void
        validate_disabled(const Store& s, const PassDefinition& pass) {
            if (!pass.needs)
                return;
            for (const Operation& operation : s.operations)
                if (pass.needs(s, operation))
                    throw ModelInvalidArgument(std::string("Model::compile: retained ") + pass.retained +
                                               " requires pass '" + pass.name + "'");
        }

        namespace {

            std::uint64_t
            pass_bit(const std::string& name) {
                if (name.empty())
                    throw ModelInvalidArgument("Model::compile: empty pass name");
                const std::size_t slot = builtin_pass_slot(name);
                if (slot == BuiltinPassCount)
                    throw ModelInvalidArgument("Model::compile: unknown built-in pass '" + name + "'");
                return builtin_pass_bit(slot);
            }

            std::uint64_t
            preset_mask(ModelCompileLevel level) {
                if (level > ModelCompileLevel::Full)
                    throw ModelInvalidArgument("Model::compile: unsupported compilation level");
                std::uint64_t mask = 0;
                for (std::size_t slot = 0; slot < BuiltinPassCount; ++slot)
                    if (builtin_passes[slot].preset <= level)
                        mask |= builtin_pass_bit(slot);
                return mask;
            }

            /// Return the pass bits of the built-in passes \a names.
            std::uint64_t
            builtin_bits(std::span<const std::string> names) {
                std::uint64_t bits = 0;
                for (const std::string& name : names)
                    bits |= pass_bit(name);
                return bits;
            }

            /// Return the mask of the built-in passes that \a level selects
            /// together with the \a enabled and without the \a disabled ones.
            std::uint64_t
            pipeline_mask(ModelCompileLevel level, std::uint64_t enabled, std::uint64_t disabled) {
                for (std::size_t slot = 0; slot < BuiltinPassCount; ++slot) {
                    const PassDefinition& pass = builtin_passes[slot];
                    if (enabled & disabled & builtin_pass_bit(slot))
                        throw ModelInvalidArgument(std::string("Model::compile: pass '") + pass.name +
                                                   "' is both enabled and disabled");
                }
                for (std::size_t slot = 0; slot < BuiltinPassCount; ++slot)
                    if (builtin_passes[slot].role == mandatory && (disabled & builtin_pass_bit(slot)))
                        throw ModelInvalidArgument(std::string("Model::compile: mandatory pass '") +
                                                   builtin_passes[slot].name + "' cannot be disabled");
                std::uint64_t mask = (preset_mask(level) | enabled) & ~disabled;
                std::uint64_t previous;
                do {
                    previous = mask;
                    for (std::size_t slot = 0; slot < BuiltinPassCount; ++slot) {
                        if (!(mask & builtin_pass_bit(slot)))
                            continue;
                        const std::uint64_t missing = builtin_passes[slot].requirements & ~mask;
                        for (std::size_t required = 0; required < BuiltinPassCount; ++required)
                            if (missing & disabled & builtin_pass_bit(required))
                                throw ModelInvalidArgument(std::string("Model::compile: pass '") +
                                                           builtin_passes[slot].name + "' requires disabled pass '" +
                                                           builtin_passes[required].name + "'");
                        mask |= missing;
                    }
                } while (mask != previous);
                return mask;
            }

            /// Return the point of the first step of \a pipeline, in execution
            /// order, that runs the pass \a key, writing to \a out.
            DumpPoint
            find_dump_point(const PassPipeline& pipeline, const std::string& key, std::ostream& out) {
                DumpPoint point;
                point.key = &key;
                point.out = &out;
                for (std::size_t slot = 0; slot < pipeline.entries.size(); ++slot) {
                    const PipelineSlot& step = pipeline.entries[slot];
                    point.slot = slot;
                    for (const PassBinding* binding : step.before)
                        if (binding->key == key) {
                            point.binding = binding;
                            return point;
                        }
                    if (step.replacement && step.replacement->key == key) {
                        point.binding = step.replacement;
                        return point;
                    }
                    if (step.enabled && key == builtin_passes[slot].name)
                        return point;
                    for (const PassBinding* binding : step.after)
                        if (binding->key == key) {
                            point.binding = binding;
                            return point;
                        }
                }
                throw ModelInvalidArgument("Model::compile: dump pass '" + key + "' is not in the pipeline");
            }

            /// The built-in pass bits and the local passes that one pass list
            /// of the options names.
            struct PassSelection {
                std::uint64_t builtins = 0;
                /// Names of local passes, pointing into the options.
                Pool<const std::string*> locals;
            };

            /// Return the selection of \a names, which may name the built-in
            /// passes and the local passes of \a options.
            PassSelection
            select_passes(const ModelCompileOptions& options, std::span<const std::string> names) {
                PassSelection selection;
                for (const std::string& name : names)
                    if (builtin_pass_slot(name) != builtin_pass_count())
                        selection.builtins |= pass_bit(name);
                    else if (find_binding(options, name))
                        selection.locals.push_back(&name);
                    else
                        throw ModelInvalidArgument("Model::compile: unknown pass '" + name + "'");
                return selection;
            }

            /// Return whether \a selection names the local pass \a key.
            bool
            selects_local(const PassSelection& selection, const std::string& key) {
                for (const std::string* name : selection.locals)
                    if (*name == key)
                        return true;
                return false;
            }

            /// Place the dump that \a options request, if any, in \a pipeline.
            void
            place_dump(const ModelCompileOptions& options, PassPipeline& pipeline) {
                const PassSettings* settings = Access::passes(options).get();
                if (settings && !settings->dump_key.empty())
                    pipeline.dump = find_dump_point(pipeline, settings->dump_key, *settings->dump_out);
            }

        } // namespace

        Pool<std::string>
        enabled_pass_names(const ModelDetail::PassPipeline& pipeline) {
            Pool<std::string> names;
            for (std::size_t slot = 0; slot < pipeline.entries.size(); ++slot) {
                const auto& step = pipeline.entries[slot];
                for (const auto* binding : step.before)
                    names.push_back(binding->key);
                if (step.replacement)
                    names.push_back(step.replacement->key);
                else if (step.enabled)
                    names.emplace_back(builtin_passes[slot].name);
                for (const auto* binding : step.after)
                    names.push_back(binding->key);
            }
            return names;
        }

    } // namespace ModelDetail

    std::size_t
    ModelDetail::builtin_pass_count() noexcept {
        return sizeof(builtin_passes) / sizeof(*builtin_passes);
    }
    std::size_t
    ModelDetail::builtin_pass_slot(const std::string& key) noexcept {
        for (std::size_t i = 0; i < builtin_pass_count(); ++i)
            if (key == builtin_passes[i].name)
                return i;
        return builtin_pass_count();
    }

    ModelDetail::PassPipeline
    ModelDetail::resolve_pass_pipeline(const ModelCompileOptions& options) {
        const auto count = builtin_pass_count();
        PassPipeline result{0, Pool<PipelineSlot>(count)};
        const bool bound = has_pass_bindings(options);
        PassSelection enabled, disabled;
        if (bound) {
            enabled = select_passes(options, options.enable_passes);
            disabled = select_passes(options, options.disable_passes);
            for (const std::string* key : enabled.locals)
                if (selects_local(disabled, *key))
                    throw ModelInvalidArgument("Model::compile: pass '" + *key + "' is both enabled and disabled");
        } else {
            enabled.builtins = builtin_bits(options.enable_passes);
            disabled.builtins = builtin_bits(options.disable_passes);
        }
        result.mask = pipeline_mask(options.level, enabled.builtins, disabled.builtins);
        for (std::size_t slot = 0; slot < count; ++slot)
            result.entries[slot].enabled = (result.mask & builtin_pass_bit(slot)) != 0;
        if (!bound) {
            place_dump(options, result);
            return result;
        }
        for (const auto& binding : Access::passes(options)->bindings) {
            auto& entry = result.entries[binding.slot];
            if (binding.builtin) {
                // A disabled replacement never runs; its slot keeps the built-in check.
                if (entry.enabled)
                    entry.replacement = &binding;
            } else if (!selects_local(disabled, binding.key)) {
                (binding.before ? entry.before : entry.after).push_back(&binding);
            }
        }
        place_dump(options, result);
        return result;
    }

    std::vector<std::string>
    model_compile_pipeline(const ModelCompileOptions& options) {
        auto names = ModelDetail::enabled_pass_names(ModelDetail::resolve_pass_pipeline(options));
        return std::vector<std::string>(std::make_move_iterator(names.begin()), std::make_move_iterator(names.end()));
    }

    std::vector<std::string>
    CompiledModel::pass_names() const {
        if (_store && _store->artifact.pass_metadata) {
            const auto& names = _store->artifact.pass_metadata->names;
            return std::vector<std::string>(names.begin(), names.end());
        }
        std::vector<std::string> result;
        for (std::size_t slot = 0; slot < ModelDetail::BuiltinPassCount; ++slot)
            if (_pass_mask & ModelDetail::builtin_pass_bit(slot))
                result.emplace_back(ModelDetail::builtin_passes[slot].name);
        return result;
    }

} // namespace Gecode

// STATISTICS: model-any
