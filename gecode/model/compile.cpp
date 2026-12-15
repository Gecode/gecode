/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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

#include <cassert>
#include <functional>
#include <limits>
#include <memory>
#include <utility>

namespace Gecode {
    namespace ModelDetail {

        namespace {

            void
            apply_basic_result(ModelDetail::HandleMap& handles, ModelCompileReport& report,
                               ModelDetail::BasicStageResult result) {
                ModelDetail::compose_pass_map(handles, std::move(result.mapping));
                report.aliases += result.report.aliases;
                report.dead_variables += result.report.dead_variables;
                report.common_operations += result.report.common_operations;
            }

            using Retention = ModelDetail::ValuePtr<ModelDetail::BitPool>;

            /// Whether \a retained keeps every one of the \a count \a members.
            /// Absent retention keeps every variable of its family.
            bool
            retains_all(const Retention& retained, const std::uint32_t* members, std::size_t count) {
                if (!retained)
                    return true;
                for (std::size_t i = 0; i < count; i++)
                    if (members[i] >= retained->size() || !(*retained)[members[i]])
                        return false;
                return true;
            }

            /// Mark each of \a branches readable when \a retained keeps all its
            /// \a members.
            template <class Branches>
            void
            mark_branches(Branches& branches, const ModelDetail::Pool<std::uint32_t>& members,
                          const Retention& retained) {
                for (auto& branch : branches)
                    branch.readable = retains_all(retained, branch.count == 0 ? nullptr : members.data() + branch.first,
                                                  branch.count);
            }

            /// Mark each group of \a s readable when all its members are retained.
            /// Must run before aliasing merges members.
            void
            mark_group_readability(ModelDetail::Store& s) {
                if (s.variable_metadata)
                    for (auto& group : s.variable_metadata->groups) {
                        const Retention* retained = nullptr;
                        ModelDetail::visit_family(group.type, [&retained, &s]<class F>(std::type_identity<F>) {
                            retained = &F::retained(s);
                        });
                        group.readable =
                            retained && retains_all(*retained, group.variables.data(), group.variables.size());
                    }
                mark_branches(s.int_branches, s.int_branch_variables, s.int_retained);
                mark_branches(s.bool_branches, s.bool_branch_variables, s.bool_retained);
#ifdef GECODE_HAS_FLOAT_VARS
                if (s.floats)
                    mark_branches(s.floats->branches, s.floats->branch_variables, s.float_retained);
#endif
#ifdef GECODE_HAS_SET_VARS
                if (s.sets)
                    mark_branches(s.sets->branches, s.sets->branch_variables, s.set_retained);
#endif
            }

            /// Reads the compile-entry readability marks of compiled groups, which
            /// must arrive in the order CompiledModel::variable_groups lists them:
            /// explicit groups first, then the branch groups of each family.
            class GroupReadability {
            public:
                explicit GroupReadability(const ModelDetail::Records& s) : _store(s) {}
                /// Whether \a group, the next listed group, is readable.
                bool
                next(const ModelVariableGroup& group) {
                    if (group.source == ModelVariableGroupSource::Explicit)
                        return _store.variable_metadata->groups[_explicit++].readable;
                    switch (group.type) {
                    case ModelVariableType::Integer:
                        return _store.int_branches[_int++].readable;
                    case ModelVariableType::Boolean:
                        return _store.bool_branches[_bool++].readable;
#ifdef GECODE_HAS_FLOAT_VARS
                    case ModelVariableType::Float:
                        return _store.floats->branches[_float++].readable;
#endif
#ifdef GECODE_HAS_SET_VARS
                    case ModelVariableType::Set:
                        return _store.sets->branches[_set++].readable;
#endif
                    default:
                        return false;
                    }
                }

            private:
                const ModelDetail::Records& _store;
                std::size_t _explicit = 0, _int = 0, _bool = 0;
#ifdef GECODE_HAS_FLOAT_VARS
                std::size_t _float = 0;
#endif
#ifdef GECODE_HAS_SET_VARS
                std::size_t _set = 0;
#endif
            };

            /// Record the readback entry of a compiled \a group in \a handles.
            void
            record_group_readback(ModelDetail::HandleMap& handles, const ModelVariableGroup& group, bool readable) {
                const std::size_t family = ModelDetail::family_index(group.type);
                if (family == ModelDetail::family_count)
                    return;
                // Cache the description, not its readback owner: the owner is this map.
                handles.groups[family].push_back(
                    {ModelVariableGroup(group.name, group.type, group.source, group.variables), readable});
            }

        } // namespace

        void
        PipelineRun::capture_own_origin() {
            const auto own = ModelDetail::own_origin_range(*owned);
            if (own_origin_captured) {
                handles.origins.back() = own;
            } else if (ModelDetail::has_handles(own)) {
                handles.origins.reserve(handles.origins.size() + 1);
                handles.origins.push_back(own);
                own_origin_captured = true;
            }
        }

        void
        PipelineRun::execute_basic(ModelDetail::BasicStageOptions stages) {
            ModelDetail::align_pass_retention(*owned);
            using Optimizer = ModelDetail::ModelOptimizer;
            if (stages.normalization && !callbacks_invoked) {
                // Without an earlier callback no remapping precedes the span, so the
                // fused basic() compacts its map directly.
                Optimizer::basic(*owned, handles, report, &artifact.bool2int_views, stages.aliasing, stages.liveness,
                                 stages.cse);
            } else {
                apply_basic_result(handles, report,
                                   Optimizer::basic_stage(*owned, stages, &artifact.bool2int_views, &handles));
            }
            payload_cleanup_pending = false;
        }

        void
        PipelineRun::finish_legalization() {
            // Graph provenance serves only auto-table; release it before optimization.
            if (graph_provenance)
                for (auto& operation : owned->operations)
                    ModelDetail::clear_graph_generated(operation);
            // Legalizers add own-origin auxiliaries that readback must accept. A
            // callback remapping has no entries for them, so after one the range
            // keeps its entry extent.
            if (!handles.local)
                capture_own_origin();
        }

        // This owner executes both selected built-ins and run_builtin delegation.
        // Family algorithms stay with their legalizer and optimizer implementations.
        void
        PipelineRun::run_builtin(BuiltinPass pass) {
            const PassDefinition& definition = builtin_passes[pass];
            // A legalizer runs only for operations that need it. Expression
            // legalization also lowers a pending objective.
            if (definition.needs && pass != PassExpressionLegalization &&
                std::ranges::none_of(owned->operations,
                                     [&](const Operation& operation) { return definition.needs(*owned, operation); }))
                return;
            // Built-ins keep retention aligned; replacement builders may not.
            if (callbacks_invoked)
                ModelDetail::align_pass_retention(*owned);
            if (definition.stage != PassStage::Basic)
                flush_basic();
            else if (!pending_basic.first)
                pending_basic.first = definition.name;
            definition.run(*this);
        }

        void
        PipelineRun::flush_basic() {
            if (!pending_basic.first)
                return;
            const BasicSpan span = pending_basic;
            pending_basic = BasicSpan();
            if (!span.stages.normalization)
                validate_normalized(*owned, span.first);
            execute_basic(span.stages);
        }

        void
        PipelineRun::settle() {
            // Auto-table leaves consumed family records until reconstruction. A
            // callback must see only surviving typed records, without running any
            // replaced normalization or CSE implementation.
            if (pending_basic.first)
                flush_basic();
            else if (payload_cleanup_pending)
                execute_basic({});
        }

        void
        PipelineRun::run_local(const ModelDetail::PassBinding& binding, BuiltinPass pass, std::size_t through) {
            settle();
            std::function<void()> delegate;
            if (binding.builtin)
                delegate = [this, pass]() {
                    run_builtin(pass);
                    settle();
                };
            ModelDetail::PassState state(owned, handles, artifact.bool2int_views, binding.key, std::move(delegate));
            callbacks_invoked = true;
            ModelDetail::invoke_pass(state, binding.callback);
            // Only a replacement of lowering-preparation that ran it has prepared
            // here. Its edits renumber the records and may add the first payload.
            if (payloads_prepared && ModelDetail::has_pass_edits(state))
                artifact.payloads = ModelDetail::ModelOptimizer::lowering_preparation(*owned);
            validate_pass_readiness(*owned, artifact.payloads.get(), binding.key, false, through);
            if ((selected & builtin_pass_bit(PassNormalization)) && through > PassNormalization)
                validate_normalized(*owned, binding.key);
        }

        void
        PipelineRun::write_dump(const ModelDetail::DumpPoint& point, ModelDetail::DumpPhase phase) {
            // Settling splits a pending Basic span exactly as a local pass at the
            // dump point would, so the dump shows the records that such a pass
            // would see. Printing makes no edits and invokes no callback.
            settle();
            ModelDetail::print_pass_dump(*point.out, *owned, artifact.bool2int_views, phase, *point.key);
        }

        namespace {

            /// Keep the \a views that a channel of \a r still states. A view
            /// whose channel was consumed or erased would substitute the
            /// Boolean for an integer that is no longer equal to it.
            void
            keep_channelled_views(const ModelDetail::Records& r, ModelDetail::Pool<ModelDetail::Bool2IntView>& views) {
                if (views.empty())
                    return;
                ModelDetail::Pool<unsigned char> supported(views.size(), 0);
                for (const auto& operation : r.operations) {
                    if (operation.kind != ModelDetail::OperationKind::Channel)
                        continue;
                    const auto& record = r.core->bool_ints[operation.index];
                    if ((record.operands & 3U) != 0)
                        continue;
                    const auto* const view =
                        std::ranges::lower_bound(views, record.integer, {}, &ModelDetail::Bool2IntView::integer);
                    if (view != views.end() && view->integer == record.integer && view->boolean == record.boolean)
                        supported[static_cast<std::size_t>(view - views.begin())] = 1;
                }
                std::size_t kept = 0;
                for (std::size_t i = 0; i < views.size(); i++)
                    if (supported[i])
                        views[kept++] = views[i];
                views.truncate(kept);
            }

            /// Return the records of \a owned sealed with \a artifact. The
            /// construction identity of \a owned is not kept.
            std::shared_ptr<const ModelDetail::CompiledStore>
            seal(std::unique_ptr<ModelDetail::Store> owned, ModelDetail::ArtifactState artifact) {
                ModelDetail::Records& records = *owned;
                keep_channelled_views(records, artifact.bool2int_views);
                ModelDetail::release_unused_modules(records);
                return std::make_shared<const ModelDetail::CompiledStore>(std::move(records), std::move(artifact));
            }

            /// Compile the model that \a owned holds through \a pipeline, which
            /// was resolved from \a options before the model was taken.
            CompiledModel
            compile_owned(std::unique_ptr<ModelDetail::Store> owned, const ModelCompileOptions& options,
                          const ModelDetail::PassPipeline& pipeline) {
                (void)ModelDetail::construction_store(owned, "Model::compile");
                mark_group_readability(*owned);
                ModelCompileReport report;
                report.input_int_vars = static_cast<std::uint32_t>(owned->int_domains.size());
                report.input_bool_vars = static_cast<std::uint32_t>(owned->bool_domains.size());
                report.input_operations = static_cast<std::uint32_t>(owned->operations.size());
                // The model may keep issuing handles after an lvalue compile, so
                // variables that compilation adds take the compilation origin.
                ModelDetail::rebase_origin(*owned, ModelDetail::compilation_origin);
                // Callbacks resolve frozen authored identities, so origins are captured
                // at entry. Replacement-builder identities are rewritten when their
                // edits commit and never join them.
                auto handles = std::make_shared<ModelDetail::HandleMap>();
                handles->origins = owned->ancestry;
                ModelDetail::ArtifactState artifact;
                PipelineRun run(owned, *handles, report, artifact, options, pipeline.mask);
                run.capture_own_origin();
                const ModelDetail::DumpPoint& dump = pipeline.dump;
                for (std::size_t slot = 0; slot < pipeline.entries.size(); ++slot) {
                    const auto pass = static_cast<BuiltinPass>(slot);
                    const auto& step = pipeline.entries[slot];
                    if (slot == stage_end(PassStage::Legalization))
                        run.finish_legalization();
                    for (const auto* binding : step.before)
                        run.run_step(dump, slot, binding, [&]() { run.run_local(*binding, pass, slot); });
                    if (step.replacement)
                        run.run_step(dump, slot, step.replacement,
                                     [&]() { run.run_local(*step.replacement, pass, slot + 1); });
                    else if (step.enabled)
                        run.run_step(dump, slot, nullptr, [&]() { run.run_builtin(pass); });
                    for (const auto* binding : step.after)
                        run.run_step(dump, slot, binding, [&]() { run.run_local(*binding, pass, slot + 1); });
                }
                run.flush_basic();

                // Built-in steps are trusted; user edits are checked. Registration
                // places no local pass after lowering-preparation, the last slot.
                ModelDetail::align_pass_retention(*owned);
                if (run.callbacks_invoked) {
                    const auto* last = pipeline.entries.back().replacement;
                    const std::string key = last ? last->key : builtin_passes[PassLoweringPreparation].name;
                    validate_pass_readiness(*owned, artifact.payloads.get(), key, true);
                }
                if (ModelDetail::has_pass_bindings(options)) {
                    artifact.pass_metadata.reset(new ModelDetail::PassMetadata);
                    artifact.pass_metadata->names = enabled_pass_names(pipeline);
                    // An exact capacity keeps the retained metadata small.
                    artifact.pass_metadata->names.shrink_to_fit();
                }
                if (handles->origins.empty() && (!handles->local || handles->local->indexes.empty()))
                    handles.reset();
                report.lowered_int_vars = static_cast<std::uint32_t>(owned->int_domains.size());
                report.lowered_bool_vars = static_cast<std::uint32_t>(owned->bool_domains.size());
                report.lowered_operations = static_cast<std::uint32_t>(owned->operations.size());
                // Completeness, readback mappings and native limits are compiler-owned.
                // Replacing lowering-preparation cannot suppress this sealing boundary.
                if (owned->int_domains.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) ||
                    owned->bool_domains.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                    throw ModelLimitExceeded("Model::compile: too many live variables for Gecode VarArray");
                const auto sealed = seal(std::move(owned), std::move(artifact));
                // Without a descriptor the listed groups carry no readback owner;
                // the handle map caches them and the descriptor then owns the map.
                CompiledModel compiled =
                    Access::make<CompiledModel>(sealed, nullptr, options.level, pipeline.mask, report);
                GroupReadability readability(*sealed);
                for (const ModelVariableGroup& group : compiled.variable_groups()) {
                    if (!handles)
                        handles = std::make_shared<ModelDetail::HandleMap>();
                    record_group_readback(*handles, group, readability.next(group));
                }
                Access::runtime(compiled) = ModelDetail::make_runtime_descriptor(*sealed, std::move(handles));
                return compiled;
            }

        } // namespace

    } // namespace ModelDetail

    CompiledModel
    Model::compile(const ModelCompileOptions& options) const& {
        const ModelDetail::PassPipeline pipeline = ModelDetail::resolve_pass_pipeline(options);
        // The compile copy is never visible as a model, so it keeps the
        // identity of this model instead of drawing a fresh one.
        const ModelDetail::Store& source = ModelDetail::construction_store(_store, "Model::compile");
        return ModelDetail::compile_owned(std::make_unique<ModelDetail::Store>(source), options, pipeline);
    }

    CompiledModel
    Model::compile(const ModelCompileOptions& options) && {
        const ModelDetail::PassPipeline pipeline = ModelDetail::resolve_pass_pipeline(options);
        return ModelDetail::compile_owned(std::move(_store), options, pipeline);
    }

} // namespace Gecode

// STATISTICS: model-any
