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

#include <gecode/set.hh>

namespace Gecode {

    // An empty set array allocates nothing (heap allocations must be positive)
    SetSolutionValues::Storage::Storage(int n0) : n(n0), filled(false), s(n0 > 0 ? heap.alloc<IntSet>(n0) : nullptr) {}

    SetSolutionValues::Storage::~Storage() {
        heap.free<IntSet>(s, n);
    }

    SetSolutionValues::SetSolutionValues(int n) : SharedHandle(new Storage(n)) {}

    void
    SetSolutionValues::update(const SetVarArgs& x) {
        Storage& o = object();
        if (x.size() != o.n)
            throw Set::ArgumentSizeMismatch("SetSolutionValues::update");
        // Build the sets first, so a failed allocation changes nothing
        Region r;
        IntSet* t = r.alloc<IntSet>(o.n);
        try {
            for (int i = 0; i < o.n; i++) {
                SetVarGlbRanges g(x[i]);
                t[i] = IntSet(g);
            }
        } catch (...) {
            r.free<IntSet>(t, o.n);
            throw;
        }
        {
            Support::Lock lock(o.m);
            for (int i = 0; i < o.n; i++)
                o.s[i] = t[i];
            o.filled.store(true, std::memory_order_release);
        }
        r.free<IntSet>(t, o.n);
    }

    IntSet
    SetSolutionValues::operator[](int i) const {
        Storage& o = object();
        assert((i >= 0) && (i < o.n));
        Support::Lock lock(o.m);
        return o.s[i];
    }

} // namespace Gecode

// STATISTICS: set-branch
