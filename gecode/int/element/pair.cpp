/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2009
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

#include <gecode/int/element.hh>

namespace Gecode::Int::Element {

    namespace {

        /// Restrict \a x0, \a x1, and \a x2 to the solutions of \a x0 + \a w * \a x1 = \a x2
        template <class View>
        ExecStatus
        prune_pair(Space& home, View x0, View x1, View x2, int w) {
            Region r;
            // The values of x2 with support, and their remainders and quotients
            int* v = r.alloc<int>(x2.size());
            int n = 0;
            Support::BitSet<Region> m(r, static_cast<unsigned int>(w)),
                d(r, static_cast<unsigned int>(x2.max() / w) + 1U);
            for (ViewValues<View> i(x2); i(); ++i) {
                const int i1 = i.val() / w;
                const int i0 = i.val() - w * i1;
                if (x0.in(i0) && x1.in(i1)) {
                    m.set(static_cast<unsigned int>(i0));
                    d.set(static_cast<unsigned int>(i1));
                    v[n++] = i.val();
                }
            }
            Iter::Values::Array iv(v, n);
            GECODE_ME_CHECK(x2.narrow_v(home, iv, false));
            Iter::Values::BitSet<Support::BitSet<Region>> im(m, x0.min(), x0.max());
            GECODE_ME_CHECK(x0.inter_v(home, im, false));
            Iter::Values::BitSet<Support::BitSet<Region>> id(d, x1.min(), x1.max());
            GECODE_ME_CHECK(x1.inter_v(home, id, false));
            return shared(x0, x1) ? ES_NOFIX : ES_FIX;
        }

    } // namespace

    Actor*
    Pair::copy(Space& home) {
        return new (home) Pair(home, *this);
    }

    ExecStatus
    Pair::propagate(Space& home, const ModEventDelta&) {
        const ExecStatus es = prune_pair(home, x0, x1, x2, w);
        GECODE_ES_CHECK(es);
        if (x2.assigned())
            return home.ES_SUBSUMED(*this);
        if (x1.assigned()) {
            OffsetView x0x1w(x0, x1.val() * w);
            GECODE_REWRITE(*this, (Rel::EqDom<OffsetView, IntView>::post(home(*this), x0x1w, x2)));
        }
        return es;
    }

    Actor*
    PairWithOffsets::copy(Space& home) {
        return new (home) PairWithOffsets(home, *this);
    }

    ExecStatus
    PairWithOffsets::propagate(Space& home, const ModEventDelta&) {
        const ExecStatus es = prune_pair(home, x0, x1, x2, w);
        GECODE_ES_CHECK(es);
        if (x2.assigned())
            return home.ES_SUBSUMED(*this);
        if (x1.assigned()) {
            OffsetView x0x1w(x0.base(), x0.offset() + x1.val() * w);
            GECODE_REWRITE(*this, (Rel::EqDom<OffsetView, OffsetView>::post(home(*this), x0x1w, x2)));
        }
        return es;
    }

} // namespace Gecode::Int::Element

// STATISTICS: int-prop
