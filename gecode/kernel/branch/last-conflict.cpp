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

#include <gecode/kernel.hh>

namespace Gecode {

    ConflictSet::Storage::~Storage() {
        heap.free<std::atomic<int>>(pos, k);
    }

    ConflictSet::ConflictSet(int k) : SharedHandle(new Storage(k)) {}

    void
    ConflictSet::add(int p) const noexcept {
        Storage& s = object();
        Support::Lock lock(s.m);
        // Find p, the first empty entry, or else the least recent entry
        int i = 0;
        while (i < s.k - 1) {
            const int q = s.pos[i].load(std::memory_order_relaxed);
            if ((q == p) || (q < 0))
                break;
            i++;
        }
        // Move the entries before i back by one and put p first
        for (; i > 0; i--)
            s.pos[i].store(s.pos[i - 1].load(std::memory_order_relaxed), std::memory_order_relaxed);
        s.pos[0].store(p, std::memory_order_relaxed);
    }

} // namespace Gecode

// STATISTICS: kernel-branch
