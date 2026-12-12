/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2004,2006
 *     Christian Schulte, 2004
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

namespace Gecode::Set::Element {

    template <class View, class View0, class View1>
    forceinline
    ElementUnion<View, View0, View1>::ElementUnion(Home home, IdxViewArray& iv0, View0 y0, View1 y1)
        : Propagator(home), iv(iv0), x0(y0), x1(y1) {
        home.notice(*this, AP_DISPOSE);
        x0.subscribe(home, *this, PC_SET_ANY);
        x1.subscribe(home, *this, PC_SET_ANY);
        iv.subscribe(home, *this, PC_SET_ANY);
    }

    template <class View, class View0, class View1>
    forceinline
    ElementUnion<View, View0, View1>::ElementUnion(Space& home, ElementUnion& p)
        : Propagator(home, p) {
        x0.update(home, p.x0);
        x1.update(home, p.x1);
        iv.update(home, p.iv);
    }

    template <class View, class View0, class View1>
    PropCost
    ElementUnion<View, View0, View1>::cost(const Space&, const ModEventDelta&) const {
        return PropCost::linear(PropCost::HI, iv.size() + 2);
    }

    template <class View, class View0, class View1>
    void
    ElementUnion<View, View0, View1>::reschedule(Space& home) {
        x0.reschedule(home, *this, PC_SET_ANY);
        x1.reschedule(home, *this, PC_SET_ANY);
        iv.reschedule(home, *this, PC_SET_ANY);
    }

    template <class View, class View0, class View1>
    forceinline size_t
    ElementUnion<View, View0, View1>::dispose(Space& home) {
        home.ignore(*this, AP_DISPOSE);
        if (!home.failed()) {
            x0.cancel(home, *this, PC_SET_ANY);
            x1.cancel(home, *this, PC_SET_ANY);
            iv.cancel(home, *this, PC_SET_ANY);
        }
        (void)Propagator::dispose(home);
        return sizeof(*this);
    }

    template <class View, class View0, class View1>
    ExecStatus
    ElementUnion<View, View0, View1>::post(Home home, IdxViewArray& xs, View0 x0, View1 x1) {
        int n = xs.size();

        // x0 \subseteq {1,...,n}
        Iter::Ranges::Singleton s(0, n - 1);
        GECODE_ME_CHECK(x0.intersect_i(home, s));
        if (n == 0) {
            // Nothing can be selected, and the empty union is empty
            GECODE_ME_CHECK(x1.card_max(home, 0));
            return ES_OK;
        }
        (void)new (home) ElementUnion<View, View0, View1>(home, xs, x0, x1);
        return ES_OK;
    }

    template <class View, class View0, class View1>
    Actor*
    ElementUnion<View, View0, View1>::copy(Space& home) {
        return new (home) ElementUnion<View, View0, View1>(home, *this);
    }

    template <class View, class View0, class View1>
    ExecStatus
    ElementUnion<View, View0, View1>::propagate(Space& home, const ModEventDelta&) {
        Region r;
        int n = iv.size();

        bool loop_var;
        do {
            loop_var = false;

            // Cache the upper bound iterator, as we have to
            // modify the upper bound while iterating
            LubRanges<View0> x0ub(x0);
            Iter::Ranges::Cache x0ubc(r, x0ub);
            Iter::Ranges::ToValues<Iter::Ranges::Cache> vx0ub(x0ubc);

            GlbRanges<View0> x0lb(x0);
            Iter::Ranges::Cache x0lbc(r, x0lb);
            Iter::Ranges::ToValues<Iter::Ranges::Cache> vx0(x0lbc);

            // In the first iteration, compute in before[i] the union
            // of all the upper bounds of the x_i. At the same time,
            // exclude inconsistent x_i from x0 and remove them from
            // the list, cancel their dependencies.

            GLBndSet sofar_before(home);
            LUBndSet selected_inter(home, IntSet(Limits::min, Limits::max));
            GLBndSet* before = static_cast<GLBndSet*>(r.ralloc(sizeof(GLBndSet) * n));

            int j = 0;
            int i = 0;

            unsigned int max_card = 0;
            unsigned int min_card = Limits::card;

            while (vx0ub()) {

                // Remove vars at indices not in the upper bound
                if (iv[i].idx < vx0ub.val()) {
                    iv[i].view.cancel(home, *this, PC_SET_ANY);
                    ++i;
                    continue;
                }
                assert(iv[i].idx == vx0ub.val());
                iv[j] = iv[i];

                View candidate = iv[j].view;
                int candidate_ind = iv[j].idx;

                // inter = glb(candidate) & complement(lub(x1))
                GlbRanges<View> candlb(candidate);
                LubRanges<View1> x1ub(x1);
                Iter::Ranges::Diff<GlbRanges<View>, LubRanges<View1>> diff(candlb, x1ub);

                bool select_single_inconsistent = false;
                if (x0.card_max() <= 1) {
                    GlbRanges<View1> x1lb(x1);
                    LubRanges<View> candub(candidate);
                    Iter::Ranges::Diff<GlbRanges<View1>, LubRanges<View>> diff2(x1lb, candub);
                    select_single_inconsistent = diff2() || candidate.card_max() < x1.card_min();
                }

                // exclude inconsistent x_i
                // an x_i is inconsistent if
                //  * at most one x_i can be selected and there are
                //    elements in x_0 that can't be in x_i
                //    (selectSingleInconsistent)
                //  * its min cardinality is greater than maxCard of x1
                //  * inter is not empty (there are elements in x_i
                //    that can't be in x_0)
                if (select_single_inconsistent || candidate.card_min() > x1.card_max() || diff()) {
                    ModEvent me = (x0.exclude(home, candidate_ind));
                    loop_var |= me_modified(me);
                    if (me_failed(me))
                        return failed_compacting(iv, j, i, n);

                    iv[j].view.cancel(home, *this, PC_SET_ANY);
                    ++i;
                    ++vx0ub;
                    continue;
                } else {
                    // if x_i is consistent, check whether we know
                    // that its index is in x0
                    if (vx0() && vx0.val() == candidate_ind) {
                        // x1 >= candidate, candidate <= x1
                        GlbRanges<View> candlb(candidate);
                        ModEvent me = x1.include_i(home, candlb);
                        loop_var |= me_modified(me);
                        if (me_failed(me))
                            return failed_compacting(iv, j, i, n);

                        LubRanges<View1> x1ub(x1);
                        me = candidate.intersect_i(home, x1ub);
                        loop_var |= me_modified(me);
                        if (me_failed(me))
                            return failed_compacting(iv, j, i, n);
                        ++vx0;
                    }
                    new (&before[j]) GLBndSet(home);
                    before[j].update(home, sofar_before);
                    LubRanges<View> cub(candidate);
                    sofar_before.include_i(home, cub);
                    GlbRanges<View> clb(candidate);
                    selected_inter.intersect_i(home, clb);
                    max_card = std::max(max_card, candidate.card_max());
                    min_card = std::min(min_card, candidate.card_min());
                }

                ++vx0ub;
                ++i;
                ++j;
            }

            // cancel the variables with index greater than
            // max of lub(x0)
            for (int k = i; k < n; k++) {
                iv[k].view.cancel(home, *this, PC_SET_ANY);
            }
            n = j;
            iv.size(n);

            if (x0.card_max() == 0) {
                // Selector is empty, hence the result must be empty
                {
                    GECODE_ME_CHECK(x1.card_max(home, 0));
                }
                for (int i = n; i--;)
                    before[i].dispose(home);
                return home.ES_SUBSUMED(*this);
            }

            if (x0.card_min() > 0) {
                // Selector is not empty, hence the intersection of the
                // possibly selected lower bounds is contained in x1
                BndSetRanges si(selected_inter);
                ModEvent me = x1.include_i(home, si);
                loop_var |= me_modified(me);
                GECODE_ME_CHECK(me);
                me = x1.card_min(home, min_card);
                loop_var |= me_modified(me);
                GECODE_ME_CHECK(me);
            }
            selected_inter.dispose(home);

            if (x0.card_max() <= 1) {
                ModEvent me = x1.card_max(home, max_card);
                loop_var |= me_modified(me);
                GECODE_ME_CHECK(me);
            }

            {
                // x1 <= sofarBefore
                BndSetRanges sf_b(sofar_before);
                ModEvent me = x1.intersect_i(home, sf_b);
                loop_var |= me_modified(me);
                GECODE_ME_CHECK(me);
            }

            sofar_before.dispose(home);

            GLBndSet sofar_after(home);

            // In the second iteration, this time backwards, compute
            // sofarAfter as the union of all lub(x_j) with j>i
            for (int i = n; i--;) {
                // TODO: check for size of universe here?
                // if (sofarAfter.size() == 0) break;

                // extra = inter(before[i], sofarAfter) - lub(x1)
                BndSetRanges b(before[i]);
                BndSetRanges s(sofar_after);
                GlbRanges<View1> x1lb(x1);
                Iter::Ranges::Union<BndSetRanges, BndSetRanges> inter(b, s);
                Iter::Ranges::Diff<GlbRanges<View1>, Iter::Ranges::Union<BndSetRanges, BndSetRanges>> diff(x1lb, inter);
                if (diff()) {
                    // Cache before changing x0, which may be the same view as x1
                    Iter::Ranges::Cache extra(r, diff);
                    ModEvent me = (x0.include(home, iv[i].idx));
                    loop_var |= me_modified(me);
                    GECODE_ME_CHECK(me);

                    // candidate != extra
                    me = iv[i].view.include_i(home, extra);
                    loop_var |= me_modified(me);
                    GECODE_ME_CHECK(me);
                }

                LubRanges<View> iviub(iv[i].view);
                sofar_after.include_i(home, iviub);
                before[i].dispose(home);
            }
            sofar_after.dispose(home);

        } while (loop_var);

        // Test whether we determined x0 without determining x1
        if (x0.assigned() && !x1.assigned()) {
            int ubsize = static_cast<int>(x0.lub_size());
            if (ubsize > 2) {
                assert(ubsize == n);
                ViewArray<View> is(home, ubsize);
                for (int i = n; i--;)
                    is[i] = iv[i].view;
                GECODE_REWRITE(*this, (RelOp::UnionN<View, View1>::post(home(*this), is, x1)));
            } else if (ubsize == 2) {
                assert(n == 2);
                View a = iv[0].view;
                View b = iv[1].view;
                GECODE_REWRITE(*this, (RelOp::Union<View, View, View1>::post(home(*this), a, b, x1)));
            } else if (ubsize == 1) {
                assert(n == 1);
                GECODE_REWRITE(*this, (Rel::Eq<View1, View>::post(home(*this), x1, iv[0].view)));
            } else {
                GECODE_ME_CHECK(x1.card_max(home, 0));
                return home.ES_SUBSUMED(*this);
            }
        }

        for (int i = iv.size(); i--;)
            if (!iv[i].view.assigned())
                return ES_FIX;
        if (!x1.assigned() || !x0.assigned())
            return ES_FIX;
        return home.ES_SUBSUMED(*this);
    }

} // namespace Gecode::Set::Element

// STATISTICS: set-prop
