/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2011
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

namespace Gecode::Set::Rel {

    template <class View0, class View1, bool strict>
    forceinline
    Lq<View0, View1, strict>::Lq(Home home, View0 x, View1 y)
        : MixBinaryPropagator<View0, PC_SET_ANY, View1, PC_SET_ANY>(home, x, y) {}

    template <class View0, class View1, bool strict>
    forceinline
    Lq<View0, View1, strict>::Lq(Space& home, Lq& p)
        : MixBinaryPropagator<View0, PC_SET_ANY, View1, PC_SET_ANY>(home, p) {}

    template <class View0, class View1, bool strict>
    ExecStatus
    Lq<View0, View1, strict>::post(Home home, View0 x, View1 y) {
        if (strict)
            GECODE_ME_CHECK(y.card_min(home, 1));
        if (same(x, y))
            return strict ? ES_FAILED : ES_OK;
        (void)new (home) Lq(home, x, y);
        return ES_OK;
    }

    template <class View0, class View1, bool strict>
    Actor*
    Lq<View0, View1, strict>::copy(Space& home) {
        return new (home) Lq(home, *this);
    }

    template <class View0, class View1, bool strict>
    ExecStatus
    Lq<View0, View1, strict>::propagate(Space& home, const ModEventDelta&) {
        if ((!strict) && x1.card_max() == 0) {
            GECODE_ME_CHECK(x0.card_max(home, 0));
        }

        if (x0.card_max() == 0) {
            return home.ES_SUBSUMED(*this);
        }

        if (x0.glb_min() < x1.lub_min())
            return ES_FAILED;
        if (x1.glb_min() < x0.lub_min())
            return home.ES_SUBSUMED(*this);

        // The order is decided by the first value on which the sets differ, and x0
        // is smaller if x1 contains that value. Hence compare the least choice for
        // x0 (its greatest lower bound) to the largest choice for x1 (its least
        // upper bound).

        // First value on which the two choices differ
        int first = Limits::max + 1;
        // Whether the sets must differ at first, as the values after it violate the order
        bool must_differ = false;
        {
            GlbRanges<View0> x0l(x0);
            LubRanges<View1> x1u(x1);
            Iter::Ranges::Diff<GlbRanges<View0>, LubRanges<View1>> only_x0(x0l, x1u);
            GlbRanges<View0> x0l_(x0);
            LubRanges<View1> x1u_(x1);
            Iter::Ranges::Diff<LubRanges<View1>, GlbRanges<View0>> only_x1(x1u_, x0l_);
            if (only_x0() && (!only_x1() || (only_x0.min() < only_x1.min())))
                return ES_FAILED;
            if (only_x1()) {
                first = only_x1.min();
                if (only_x1.width() == 1) {
                    ++only_x1;
                    must_differ = only_x0() ? (!only_x1() || (only_x0.min() < only_x1.min())) : (strict && !only_x1());
                }
            } else if (strict) {
                return ES_FAILED;
            }
        }

        // Before first, the sets are equal
        {
            Region r;
            Iter::Ranges::Singleton before(Limits::min, first - 1);
            LubRanges<View1> x1u(x1);
            Iter::Ranges::Diff<Iter::Ranges::Singleton, LubRanges<View1>> not_x1(before, x1u);
            Iter::Ranges::Cache excluded(r, not_x1);
            GECODE_ME_CHECK(x0.exclude_i(home, excluded));
        }
        {
            Region r;
            Iter::Ranges::Singleton before(Limits::min, first - 1);
            GlbRanges<View0> x0l(x0);
            Iter::Ranges::Inter<Iter::Ranges::Singleton, GlbRanges<View0>> in_x0(before, x0l);
            Iter::Ranges::Cache included(r, in_x0);
            GECODE_ME_CHECK(x1.include_i(home, included));
        }
        if (first > Limits::max)
            return home.ES_SUBSUMED(*this);

        if (must_differ) {
            GECODE_ME_CHECK(x0.exclude(home, first));
            GECODE_ME_CHECK(x1.include(home, first));
        }

        return (x0.not_contains(first) && x1.contains(first)) ? home.ES_SUBSUMED(*this) : ES_NOFIX;
    }

} // namespace Gecode::Set::Rel

// STATISTICS: set-prop
