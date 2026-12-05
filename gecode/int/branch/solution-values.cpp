/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment:
 *     http://www.gecode.dev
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
 *
 */

#include <gecode/int.hh>

namespace Gecode {

    // An empty value array allocates nothing (heap allocations must be positive)
    IntSolutionValues::Storage::Storage(int n0)
        : n(n0), filled(false), v(n0 > 0 ? heap.alloc<std::atomic<int>>(n0) : nullptr) {
        for (int i = 0; i < n; i++)
            v[i].store(0, std::memory_order_relaxed);
    }

    template <class VarArgs>
    void
    IntSolutionValues::Storage::update(const VarArgs& x, const char* l) {
        if (x.size() != n)
            throw Int::ArgumentSizeMismatch(l);
        for (int i = 0; i < n; i++)
            if (!x[i].assigned())
                throw Int::ValOfUnassignedVar(l);
        Support::Lock lock(m);
        for (int i = 0; i < n; i++)
            v[i].store(x[i].val(), std::memory_order_relaxed);
        filled.store(true, std::memory_order_release);
    }

    IntSolutionValues::Storage::~Storage() {
        heap.free<std::atomic<int>>(v, n);
    }

    IntSolutionValues::IntSolutionValues(int n) : SharedHandle(new Storage(n)) {}

    void
    IntSolutionValues::update(const IntVarArgs& x) {
        object().update(x, "IntSolutionValues::update");
    }

    void
    IntSolutionValues::update(const BoolVarArgs& x) {
        object().update(x, "IntSolutionValues::update");
    }

} // namespace Gecode

// STATISTICS: int-branch
