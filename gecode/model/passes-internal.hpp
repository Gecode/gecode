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
#ifndef GECODE_MODEL_PASSES_INTERNAL_HPP
#define GECODE_MODEL_PASSES_INTERNAL_HPP

#include <gecode/model/passes.hh>
#include <gecode/model/access.hpp>
// Defines the inline callback byte counts that store.hpp declares.
#include <gecode/model/model-internal.hpp>
#include <gecode/model/identity.hpp>
#include <exception>
#include <iosfwd>
#include <limits>
#include <optional>

namespace Gecode::ModelDetail {

    enum class PassView : unsigned char;

    struct PassBinding {
        std::string key;
        std::size_t slot;
        bool before;
        bool builtin;
        bool replaced;
        ModelRewritePass callback;
    };
    /// Pass configuration carried privately by ModelCompileOptions.
    struct PassSettings {
        /// Registered local passes and replaced built-in passes.
        Pool<PassBinding> bindings;
        /// Settings of the built-in optional passes.
        AutoTableSettings auto_table;
        DistinctCliqueSettings distinct_clique;
        LiftedCumulativeSettings lifted_cumulative;
        /// Key of the pass to dump around; empty when no dump is requested.
        std::string dump_key;
        /// Stream that receives the dump; set exactly when dump_key is not empty.
        std::ostream* dump_out = nullptr;
    };
    /// Return whether \a options registers or replaces any pass.
    inline bool
    has_pass_bindings(const ModelCompileOptions& options) noexcept {
        return Access::passes(options) && !Access::passes(options)->bindings.empty();
    }
    /// Return the local pass or replacement that \a options bind to \a key,
    /// or null when there is none.
    inline const PassBinding*
    find_binding(const ModelCompileOptions& options, const std::string& key) {
        if (!Access::passes(options))
            return nullptr;
        for (const auto& binding : Access::passes(options)->bindings)
            if (binding.key == key)
                return &binding;
        return nullptr;
    }
    /// Return the auto-table settings selected by \a options.
    inline AutoTableSettings
    auto_table_settings(const ModelCompileOptions& options) noexcept {
        return Access::passes(options) ? Access::passes(options)->auto_table : AutoTableSettings();
    }
    /// Return the distinct-clique settings selected by \a options.
    inline DistinctCliqueSettings
    distinct_clique_settings(const ModelCompileOptions& options) noexcept {
        return Access::passes(options) ? Access::passes(options)->distinct_clique : DistinctCliqueSettings();
    }
    /// Return the lifted-cumulative settings selected by \a options.
    inline LiftedCumulativeSettings
    lifted_cumulative_settings(const ModelCompileOptions& options) noexcept {
        return Access::passes(options) ? Access::passes(options)->lifted_cumulative : LiftedCumulativeSettings();
    }

    /// The canonical definitions remain owned by compile-pipeline.cpp.
    std::size_t builtin_pass_count() noexcept;
    std::size_t builtin_pass_slot(const std::string&) noexcept;
    /// Return the pass mask bit of built-in \a slot; bit order is slot order.
    constexpr std::uint64_t
    builtin_pass_bit(std::size_t slot) noexcept {
        return std::uint64_t{1} << slot;
    }

    /// One built-in slot of a pipeline with the local passes anchored at it.
    struct PipelineSlot {
        /// Enabled local passes before and after the slot, in registration order.
        Pool<const PassBinding*> before, after;
        /// Replacement to invoke for the slot; null runs the built-in.
        const PassBinding* replacement = nullptr;
        /// Whether the slot runs. A disabled built-in only checks its records.
        bool enabled = false;
    };
    /// The pipeline step to dump around: a built-in slot and the binding run
    /// there (null for the built-in); slot none matches nothing.
    struct DumpPoint {
        /// Slot value that matches no pipeline step.
        static constexpr std::size_t none = std::numeric_limits<std::size_t>::max();
        std::size_t slot = none;
        /// Local pass or replacement of the step; null for the built-in.
        const PassBinding* binding = nullptr;
        /// Key of the dumped pass, owned by the pass settings.
        const std::string* key = nullptr;
        std::ostream* out = nullptr;
        /// Return whether the step at \a slot0 running \a binding0 is dumped.
        bool
        matches(std::size_t slot0, const PassBinding* binding0) const noexcept {
            return slot == slot0 && binding == binding0;
        }
    };
    struct PassPipeline {
        std::uint64_t mask;
        /// One entry per built-in slot, indexed by slot.
        Pool<PipelineSlot> entries;
        /// The step to dump around, if the options request a dump.
        DumpPoint dump;
    };
    /**
     * Resolve the pipeline that \a options select, including the dump point.
     * \exception ModelInvalidArgument for an unknown or contradictory pass
     * name, or a dump key that names no step of the pipeline.
     */
    PassPipeline resolve_pass_pipeline(const ModelCompileOptions&);

    /// Whether a pass dump shows the records before or after the pass.
    enum class DumpPhase : unsigned char { Before, After };
    /**
     * Write the records \a r of a compilation in progress to \a out, headed
     * by \a phase and the pass \a key, with the Boolean views \a views.
     * Defined beside print(); the format is the unstable printing format.
     */
    void print_pass_dump(std::ostream& out, const Records& r, const Pool<Bool2IntView>& views, DumpPhase phase,
                         const std::string& key);

    /// The edit of one entry operation: kept, erased, or replaced by the
    /// staged operations [first,end).
    struct PassEdit {
        enum class Kind : unsigned char { Keep, Erase, Replace };
        Kind kind = Kind::Keep;
        std::size_t first = 0, end = 0;
    };
    /// A request to alias integer \a other to \a keep.
    struct PassAlias {
        std::uint32_t keep, other;
    };
    /**
     * Bookkeeping of one pass invocation.
     *
     * \a owned is the compile store; it stays unchanged until the callback
     * returns, so context views remain valid for the whole callback. All
     * replacement builders of the invocation post into \a staging, a private
     * copy of the entry store created by the first replacement, which
     * invoke_pass moves into \a owned before the edits are committed. The
     * commit remaps the compilation's \a bool2int_views with the variables.
     *
     * Handles that the invocation issues, from the context or from the
     * staging model, carry its local origin. The origin is drawn on first
     * use, so an invocation that issues none draws none, and a handle is
     * rejected everywhere outside the invocation that issued it.
     */
    struct PassState {
        std::unique_ptr<Store>& owned;
        HandleMap& handles;
        Pool<Bool2IntView>& bool2int_views;
        const std::string& key;
        const std::uint64_t invocation;
        std::function<void()> builtin;
        bool inspected = false;
        bool delegated = false;
        std::size_t entry_count = 0;
        /**
         * The entry operations grouped by public pass view: those of view v
         * are at [view_first[v],view_first[v+1]) of view_ordinals, as stream
         * positions in stream order, and of view_records, as their record
         * indexes sorted ascending. view_record_ordinals holds the stream
         * position of each entry of view_records.
         */
        Pool<std::uint32_t> view_first, view_ordinals, view_records, view_record_ordinals;
        /**
         * The unconditional integer domain records over each integer: those
         * of variable x are the table record indexes at
         * [domain_first[x],domain_first[x+1]) of domain_tables. Built by the
         * first int_domain call; empty before.
         */
        Pool<std::uint32_t> domain_first, domain_tables;
        /// The edit of each entry operation by stream position; empty until
        /// the first edit request.
        Pool<PassEdit> edits;
        Pool<PassAlias> aliases;
        /// The auxiliaries of each family that the pass removes.
        FamilyArray<Pool<std::uint32_t>> remove;
        std::exception_ptr builder_failure;
        /// Model that every replacement builder of this invocation posts into.
        std::optional<Model> staging;
        /// Whether a replacement builder is running.
        bool building = false;
        /// The local origin, absent until the first handle needs it.
        std::optional<std::uint32_t> drawn_origin;

        PassState(std::unique_ptr<Store>&, HandleMap&, Pool<Bool2IntView>&, const std::string&, std::function<void()>);
        void inspect();
        /// Return the stream position of \a token, rejecting a foreign token.
        std::size_t entry_position(ModelPassOperation token) const;
        std::uint32_t resolve(ModelVariableType, std::uint64_t) const;
        /// Return the origin of the handles of this invocation, drawing it on
        /// first use.
        std::uint32_t local_origin();
        /// Reject \a index unless it is the local index of a variable of
        /// \a type, and reject any use inside a replacement builder.
        void require_local(ModelVariableType type, std::uint32_t index) const;
        /// Return the handle of the variable of \a type at local \a index.
        std::uint64_t local_id(ModelVariableType type, std::uint32_t index);
        /// Return \a reason located at this pass of Model::compile.
        std::string located(const std::string& reason) const;
        /// Throw ModelInvalidArgument for an input that the pass passed.
        [[noreturn]] void reject(const std::string& reason) const;
        /// Throw ModelOutOfRange for an index that the pass passed.
        [[noreturn]] void reject_index(const std::string& reason) const;
        /// Throw ModelInvalidState for a call that the pass state does not
        /// allow, or for edits that leave the store unready.
        [[noreturn]] void reject_state(const std::string& reason) const;
    };

    /// Return \a message without a leading `Model::compile: ` location, so
    /// that a check reported from inside a pass is located only once.
    std::string compile_detail(const std::string& message);

    /// Return the inspected store of the pass invocation behind \a context.
    const Store& pass_store(const ModelPassContext& context);
    /// Return the number of entry operations that public \a view yields.
    std::size_t pass_view_size(const ModelPassContext& context, PassView view);
    /// Reject \a record unless an entry operation of \a view uses it.
    void require_entry_record(const ModelPassContext& context, PassView view, std::size_t record);
    /// Return the token of the entry operation of \a view that uses
    /// \a record, rejecting a record that no entry operation uses.
    ModelPassOperation entry_operation(const ModelPassContext& context, PassView view, std::size_t record);
    /// Run \a callback on \a state and commit its structural edits.
    void invoke_pass(PassState& state, const ModelRewritePass& callback);
    void compose_pass_map(HandleMap&, std::unique_ptr<HandleMap::LocalMap>);
    void align_pass_retention(Store&);
    /// Return the pass-local index of authored local \a index of \a type.
    std::uint32_t pass_local_index(const HandleMap*, ModelVariableType, std::uint32_t index);
    /// Whether the pass behind \a state requested a structural edit.
    bool has_pass_edits(const PassState& state) noexcept;
    void commit_pass_edits(PassState&);
} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
