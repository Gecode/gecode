/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2002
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

namespace Gecode::Kernel {

    Support::Mutex&
    SharedMemory::m() {
        static Support::Mutex _m;
        return _m;
    }

    forceinline bool
    MemoryManager::alloc_slack(size_t sz) {
        MemoryChunk** p = &slack;
        for (unsigned int i = MemoryConfig::n_reuse_tries; (i > 0U) && (*p != nullptr); i--) {
            MemoryChunk* m = *p;
            const size_t s = m->size & ~(GECODE_MEMORY_ALIGNMENT - 1);
            if ((s >= sz) && (s >= MemoryConfig::reuse_min)) {
                *p = m->next;
                start = ptr_cast<char*>(m);
                lsz = s;
                return true;
            }
            p = &m->next;
        }
        return false;
    }

    void
    MemoryManager::alloc_refill(SharedMemory& sm, size_t sz) {
        char* unused = start;
        const size_t unused_sz = lsz;
        if (!alloc_slack(sz))
            alloc_fill(sm, sz, false);
        // Try to reuse the not used memory, now that allocation has succeeded
        reuse(unused, unused_sz);
    }

} // namespace Gecode::Kernel

// STATISTICS: kernel-memory
