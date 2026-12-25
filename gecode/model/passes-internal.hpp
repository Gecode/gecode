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
#ifndef GECODE_MODEL_PASSES_INTERNAL_HPP
#define GECODE_MODEL_PASSES_INTERNAL_HPP

#include <gecode/model/passes.hh>
#include <gecode/model/access.hpp>
// Defines the inline callback byte counts that store.hpp declares.
#include <gecode/model/model-internal.hpp>
#include <gecode/model/identity.hpp>
#include <iosfwd>
#include <limits>

namespace Gecode::ModelDetail {

    /// Pass configuration carried privately by ModelCompileOptions.
    struct PassSettings {
        /// Settings of the distinct-clique pass.
        DistinctCliqueSettings distinct_clique;
        /// Key of the pass to dump around; empty when no dump is requested.
        std::string dump_key;
        /// Stream that receives the dump; set exactly when dump_key is not empty.
        std::ostream* dump_out = nullptr;
    };
    /// Return the distinct-clique settings selected by \a options.
    inline DistinctCliqueSettings
    distinct_clique_settings(const ModelCompileOptions& options) noexcept {
        return Access::passes(options) ? Access::passes(options)->distinct_clique : DistinctCliqueSettings();
    }

    /// The canonical definitions remain owned by compile-pipeline.cpp.
    std::size_t builtin_pass_count() noexcept;
    std::size_t builtin_pass_slot(const std::string&) noexcept;
    /// Return the pass mask bit of built-in \a slot; bit order is slot order.
    constexpr std::uint64_t
    builtin_pass_bit(std::size_t slot) noexcept {
        return std::uint64_t{1} << slot;
    }

    /// The built-in pass to dump around; slot none matches nothing.
    struct DumpPoint {
        /// Slot value that matches no pipeline step.
        static constexpr std::size_t none = std::numeric_limits<std::size_t>::max();
        std::size_t slot = none;
        /// Key of the dumped pass, owned by the pass settings.
        const std::string* key = nullptr;
        std::ostream* out = nullptr;
        /// Return whether the step at \a slot0 is dumped.
        bool
        matches(std::size_t slot0) const noexcept {
            return slot == slot0;
        }
    };
    struct PassPipeline {
        /// Pass mask of the selected built-in passes.
        std::uint64_t mask = 0;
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

    void compose_pass_map(HandleMap&, std::unique_ptr<HandleMap::LocalMap>);
    void align_pass_retention(Store&);
    /// Return the pass-local index of authored local \a index of \a type.
    std::uint32_t pass_local_index(const HandleMap*, ModelVariableType, std::uint32_t index);
} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
