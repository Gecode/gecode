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
#ifndef GECODE_MODEL_LEGALIZE_INTERNAL_HPP
#define GECODE_MODEL_LEGALIZE_INTERNAL_HPP

#include <gecode/model.hh>
#include <gecode/model/store.hpp>
#include <gecode/model/model-internal.hpp>

#include <cassert>
#include <cstddef>
#include <cstdint>

// Helpers that more than one legalization source uses. The legalizers
// themselves are declared in model-internal.hpp and defined by domain in
// legalize-expr.cpp, legalize-bool.cpp, legalize-int.cpp,
// legalize-set.cpp, legalize-float.cpp, legalize-scheduling.cpp and
// legalize-graph.cpp; legalize.cpp defines the shared functions.

namespace Gecode::ModelDetail {

    /**
     * Append a variable with \a domain to \a domains as an auxiliary that
     * legalization creates, and return its index. Auxiliaries are never
     * retained, so absent \a retained flags, which retain every variable,
     * are first created for the variables already in \a domains.
     *
     * Every variable a legalizer adds goes through this function: a legalizer
     * that stages \a domains stages \a retained with them and installs both.
     */
    template <class Domain>
    std::uint32_t
    append_auxiliary(Pool<Domain>& domains, ValuePtr<BitPool>& retained, const Domain& domain) {
        const auto index = static_cast<std::uint32_t>(domains.size());
        if (!retained)
            retained.reset(new BitPool(domains.size(), true));
        assert(retained->size() == domains.size());
        retained->push_back(false);
        domains.push_back(domain);
        return index;
    }

    /**
     * Reserve room in \a domains and \a retained for \a n auxiliaries, so
     * that appending them with append_auxiliary does not allocate.
     */
    template <class Domain>
    void
    reserve_auxiliaries(Pool<Domain>& domains, ValuePtr<BitPool>& retained, std::size_t n) {
        if (n == 0)
            return;
        if (!retained)
            retained.reset(new BitPool(domains.size(), true));
        domains.reserve(domains.size() + n);
        prepare(*retained, n);
    }

    /// Return the relation that holds exactly when \a relation does not.
    IntRelType complement(IntRelType relation);
#ifdef GECODE_HAS_FLOAT_VARS
    /// Return the relation that holds exactly when \a relation does not.
    FloatRelType complement(FloatRelType relation);
#endif

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
