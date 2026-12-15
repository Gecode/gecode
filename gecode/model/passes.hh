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
#ifndef GECODE_MODEL_PASSES_HH
#define GECODE_MODEL_PASSES_HH

#include <gecode/model/core.hh>

#include <iosfwd>
#include <string>

namespace Gecode {

    /// \addtogroup TaskModelModelPasses
    /// @{

    /**
     * Write the model to \a out in the print() format just before and after
     * pass \a key. A dump splits the fused Basic passes at \a key, so
     * numbering may differ from an undumped compilation; solutions do not.
     * \a out must outlive every compilation with these options.
     * \exception ModelInvalidArgument if \a key is empty or names no step of
     * the selected pipeline (thrown when compiling).
     */
    GECODE_MODEL_EXPORT void model_dump_pass(ModelCompileOptions& options, const std::string& key, std::ostream& out);

    /**
     * Set the minimum clique arity that the built-in `distinct-clique` pass
     * replaces by one `distinct` (default 3). The setting only affects
     * compilations that select the pass.
     * \exception ModelInvalidArgument if \a size is less than 2.
     */
    GECODE_MODEL_EXPORT void model_set_distinct_clique_min_size(ModelCompileOptions&, unsigned int size);
    /// @}
} // namespace Gecode

#endif

// STATISTICS: model-any
