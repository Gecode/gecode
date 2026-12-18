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

#include <gecode/model/core.hh>
#include <gecode/model/access.hpp>
// Defines the inline callback byte counts that store.hpp declares.
#include <gecode/model/model-internal.hpp>
#include <gecode/model/identity.hpp>

namespace Gecode::ModelDetail {

    /// The canonical definitions remain owned by compile-pipeline.cpp.
    std::size_t builtin_pass_count() noexcept;
    std::size_t builtin_pass_slot(const std::string&) noexcept;
    /// Return the pass mask bit of built-in \a slot; bit order is slot order.
    constexpr std::uint64_t
    builtin_pass_bit(std::size_t slot) noexcept {
        return std::uint64_t{1} << slot;
    }

    struct PassPipeline {
        /// Pass mask of the selected built-in passes.
        std::uint64_t mask = 0;
    };
    /**
     * Resolve the pipeline that \a options select.
     * \exception ModelInvalidArgument for an unknown or contradictory pass
     * name.
     */
    PassPipeline resolve_pass_pipeline(const ModelCompileOptions&);

    void compose_pass_map(HandleMap&, std::unique_ptr<HandleMap::LocalMap>);
    void align_pass_retention(Store&);
    /// Return the pass-local index of authored local \a index of \a type.
    std::uint32_t pass_local_index(const HandleMap*, ModelVariableType, std::uint32_t index);
} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
