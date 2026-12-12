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
#ifndef GECODE_MODEL_COMPILE_INTERNAL_HPP
#define GECODE_MODEL_COMPILE_INTERNAL_HPP

#include <gecode/model/passes-internal.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>

// Declarations that the compilation sources share: the built-in pass
// registry (compile-pipeline.cpp), record validation
// (compile-validation.cpp) and the pipeline run (compile.cpp).

namespace Gecode::ModelDetail {

    /// Pipeline slot of each built-in pass, in execution order. The pass mask
    /// bit of a slot is builtin_pass_bit(slot).
    enum BuiltinPass : std::size_t {
        PassGraphLegalization,
        PassStaticSymmetryLegalization,
        PassSortByLegalization,
        PassAlternativeSpanLegalization,
        PassFlexibleUnaryLegalization,
        PassOptionalCumulativesLegalization,
        PassPackingLegalization,
        PassArrayUpdateLegalization,
        PassFloatPiecewiseLegalization,
        PassFloatNeuralLegalization,
        PassExpressionLegalization,
        PassReificationLegalization,
        PassBooleanLegalization,
        PassImplicationChain,
        PassBool2IntToChannel,
        PassIntegerArithmeticLegalization,
        PassIntGlobalLegalization,
        PassSetGlobalLegalization,
        PassCountGlobalLegalization,
        PassCountMatchesLegalization,
        PassNetworkFlowLegalization,
        PassRegularToDfa,
        PassAutoTable,
        PassCompactCumulativeLegalization,
        PassNormalization,
        PassAliasing,
        PassLiveness,
        PassCse,
        PassDistinctClique,
        PassLiftedCumulative,
        PassLoweringPreparation,
        BuiltinPassCount
    };

    /// Compilation stage of a built-in pass. Stages run in this order.
    enum class PassStage {
        /// Rewrites high-level records into the Basic record vocabulary.
        Legalization,
        /// Normalization, aliasing, liveness and CSE; adjacent ones run fused.
        Basic,
        /// Rewrites legalized records without changing that vocabulary.
        Optimization,
        /// Prepares the optimized store for lowering.
        Preparation
    };

    /// Whether a built-in pass may be disabled.
    enum class PassRole {
        /// Always runs.
        Mandatory,
        /// May be disabled while no retained operation needs it.
        Conditional,
        /// Selected by its preset or by name.
        Optional
    };

    /// State that the built-in runs and local passes of one compilation share.
    struct PipelineRun {
        /// Basic stages selected since the last flush.
        struct BasicSpan {
            /// Name of the span's first pass; null when no span is pending.
            const char* first = nullptr;
            ModelDetail::BasicStageOptions stages;
        };

        std::unique_ptr<ModelDetail::Store>& owned;
        ModelDetail::HandleMap& handles;
        ModelCompileReport& report;
        /// What the run derives for the artifact beside the records.
        ModelDetail::ArtifactState& artifact;
        const ModelCompileOptions& options;
        /// Pass mask of the selected built-ins.
        const std::uint64_t selected;
        /// Whether a local pass or replacement has run.
        bool callbacks_invoked = false;
        /// Whether graph legalization marked the operations it generated.
        bool graph_provenance = false;
        /// Whether auto-table left consumed records for a Basic cleanup.
        bool payload_cleanup_pending = false;
        /// Whether lowering-preparation has run, even when it built no payloads.
        bool payloads_prepared = false;
        /// Whether handles.origins ends with the store's own origin range.
        bool own_origin_captured = false;
        BasicSpan pending_basic;

        PipelineRun(std::unique_ptr<ModelDetail::Store>& owned0, ModelDetail::HandleMap& handles0,
                    ModelCompileReport& report0, ModelDetail::ArtifactState& artifact0,
                    const ModelCompileOptions& options0, std::uint64_t selected0)
            : owned(owned0), handles(handles0), report(report0), artifact(artifact0), options(options0),
              selected(selected0) {}

        /// Capture the store's own origin range, or extend it to current sizes.
        void capture_own_origin();
        /// Run the Basic \a stages now and clear pending payload cleanup.
        void execute_basic(ModelDetail::BasicStageOptions stages);
        /// Close the legalization stage before its first later slot.
        void finish_legalization();
        /// Run built-in \a pass. A Basic pass joins the pending span.
        void run_builtin(BuiltinPass pass);
        /// Run the pending Basic span, if any.
        void flush_basic();
        /// Complete deferred built-in work so a callback sees settled records.
        void settle();
        /// Invoke \a binding at \a pass and check the store as legalized and
        /// prepared through slot \a through.
        void run_local(const ModelDetail::PassBinding& binding, BuiltinPass pass, std::size_t through);
        /**
         * Run \a step, the pipeline step at \a slot that runs \a binding
         * (null for the built-in), between the dumps of \a point when
         * \a point surrounds it. Without a dump this costs one comparison.
         */
        template <class Step>
        void
        run_step(const ModelDetail::DumpPoint& point, std::size_t slot, const ModelDetail::PassBinding* binding,
                 Step step) {
            if (!point.matches(slot, binding)) {
                step();
                return;
            }
            write_dump(point, ModelDetail::DumpPhase::Before);
            step();
            write_dump(point, ModelDetail::DumpPhase::After);
        }
        /// Settle deferred built-in work and write the \a phase dump of
        /// \a point.
        void write_dump(const ModelDetail::DumpPoint& point, ModelDetail::DumpPhase phase);
    };

    using PassNeed = bool (*)(const Store&, const Operation&);

    struct PassDefinition {
        const char* name;
        PassStage stage;
        PassRole role;
        /// First preset that selects the pass; presets nest.
        ModelCompileLevel preset;
        /// Pass mask of the passes this pass requires.
        std::uint64_t requirements;
        /// Whether an operation still needs this pass; null when it owns none.
        PassNeed needs;
        /// What a retained operation that needs this pass is called in the
        /// diagnostic for disabling it; null unless the pass is conditional.
        const char* retained;
        void (*run)(PipelineRun&);
    };

    /// The built-in pass registry, indexed by slot.
    extern const PassDefinition builtin_passes[];

    /// One past the last slot of \a stage.
    std::size_t stage_end(PassStage stage);
    /// Return the slot of the pass that \a op still needs, or
    /// BuiltinPassCount when it needs none.
    std::size_t owning_slot(const Store& s, const Operation& op);
    /// Reject disabled \a pass while a retained operation of \a s needs it.
    void validate_disabled(const Store& s, const PassDefinition& pass);
    /// Return the names of the passes of \a pipeline that run, in order.
    Pool<std::string> enabled_pass_names(const PassPipeline& pipeline);

    /// Whether [first, first + count) lies within a sequence of \a size elements.
    constexpr bool
    valid_span(std::uint64_t first, std::uint64_t count, std::size_t size) noexcept {
        return first <= size && count <= size - first;
    }

    /// Check that the linear rows of \a s are normalized after pass \a key.
    void validate_normalized(const Store& s, const std::string& key);
    /// Check that local pass \a key left \a s ready for the slots after
    /// \a checked_through, or for lowering when \a final. Edits through the
    /// pass context are validated where they are made.
    void validate_pass_readiness(const Store& s, const ExtensionalPayloads* payloads, const std::string& key,
                                 bool final, std::size_t checked_through = 0);
#ifndef NDEBUG
    /// Return whether every record of \a s is structurally sound.
    bool has_sound_records(const Store& s);
    /// Return whether the output callbacks of \a s are sound. They name
    /// authored identities, which passes do not renumber, so this holds only
    /// before the first pass.
    bool has_sound_output(const Store& s);
#endif

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
