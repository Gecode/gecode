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

#include <gecode/float.hh>

namespace Gecode {

    // An empty value array allocates nothing (heap allocations must be positive)
    FloatSolutionValues::Storage::Storage(int n0)
        : n(n0), filled(false), v(n0 > 0 ? heap.alloc<std::atomic<FloatNum>>(n0) : nullptr) {
        for (int i = 0; i < n; i++)
            v[i].store(0.0, std::memory_order_relaxed);
    }

    FloatSolutionValues::Storage::~Storage() {
        heap.free<std::atomic<FloatNum>>(v, n);
    }

    FloatSolutionValues::FloatSolutionValues(int n) : SharedHandle(new Storage(n)) {}

    void
    FloatSolutionValues::update(const FloatVarArgs& x) {
        Storage& o = object();
        if (x.size() != o.n)
            throw Float::ArgumentSizeMismatch("FloatSolutionValues::update");
        Support::Lock lock(o.m);
        for (int i = 0; i < o.n; i++)
            o.v[i].store(x[i].med(), std::memory_order_relaxed);
        o.filled.store(true, std::memory_order_release);
    }

} // namespace Gecode

// STATISTICS: float-branch
