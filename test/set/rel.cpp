/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2005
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

#include <gecode/minimodel.hh>

#include "test/set.hh"

using namespace Gecode;

/// %Tests for relation constraints
namespace Test::Set::Rel {

    /**
     * \defgroup TaskTestSetRel Relation constraints
     * \ingroup TaskTestSet
     */
    //@{

    static IntSet ds_33(-3, 3);
    static IntSet ds_03(0, 3);

    /// %Test for binary set relation constraint
    class RelBin : public SetTest {
    private:
        Gecode::SetRelType srt;
        bool shared;

    public:
        /// Create and register test
        RelBin(Gecode::SetRelType srt0, bool shared0)
            : SetTest((srt0 == Gecode::SRT_COMPLEMENT) && !shared0 ? TestTags::standard() : TestTags::sweep(),
                      "Rel::Bin::" + str(srt0) + "::S" + (shared0 ? "1" : "0"), shared0 ? 1 : 2, ds_33, true),
              srt(srt0), shared(shared0) {}
        int
        min_sym_diff(const SetAssignment& x) const {
            int x1 = shared ? x[0] : x[1];
            using Diff = Iter::Ranges::Diff<CountableSetRanges, CountableSetRanges>;
            CountableSetRanges xr00(x.lub, x[0]);
            CountableSetRanges xr10(x.lub, x1);
            Diff a(xr00, xr10);
            CountableSetRanges xr01(x.lub, x[0]);
            CountableSetRanges xr11(x.lub, x1);
            Diff b(xr11, xr01);
            Iter::Ranges::Union<Diff, Diff> u(a, b);
            return u() ? u.min() : Gecode::Set::Limits::max + 1;
        }
        bool
        in(int i, CountableSetRanges& c, bool eq = false) const {
            if (eq && i == Gecode::Set::Limits::max + 1)
                return true;
            Iter::Ranges::Singleton s(i, i);
            return Iter::Ranges::subset(s, c);
        }
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            int x1 = shared ? x[0] : x[1];
            CountableSetRanges xr0(x.lub, x[0]);
            CountableSetRanges xr1(x.lub, x1);
            switch (srt) {
            case SRT_EQ:
                return Iter::Ranges::equal(xr0, xr1);
            case SRT_NQ:
                return !Iter::Ranges::equal(xr0, xr1);

            case SRT_LQ:
                return (!xr0()) || in(min_sym_diff(x), xr1, true);
            case SRT_LT:
                return xr0() ? in(min_sym_diff(x), xr1) : xr1();
            case SRT_GQ:
                return (!xr1()) || in(min_sym_diff(x), xr0, true);
            case SRT_GR:
                return xr1() ? in(min_sym_diff(x), xr0) : xr0();

            case SRT_SUB:
                return Iter::Ranges::subset(xr0, xr1);
            case SRT_SUP:
                return Iter::Ranges::subset(xr1, xr0);
            case SRT_DISJOINT: {
                Iter::Ranges::Inter<CountableSetRanges, CountableSetRanges> inter(xr0, xr1);
                return !inter();
            }
            case SRT_COMPLEMENT: {
                Gecode::Set::RangesCompl<CountableSetRanges> rc(xr0);
                return Iter::Ranges::equal(rc, xr1);
            }
            default:
                GECODE_NEVER;
            }
            GECODE_NEVER;
            return false;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            if (!shared)
                Gecode::rel(home, x[0], srt, x[1]);
            else
                Gecode::rel(home, x[0], srt, x[0]);
        }
        /// Post reified constraint on \a x for \a b
        void
        post(Space& home, SetVarArray& x, IntVarArray&, Reify r) override {
            if (!shared)
                Gecode::rel(home, x[0], srt, x[1], r);
            else
                Gecode::rel(home, x[0], srt, x[0], r);
        }
    };

    /// %Test for if-then-else-constraint
    class ITE : public SetTest {
    public:
        /// Construct and register test
        ITE() : SetTest("ITE", 3, ds_03, false, 1) {}
        /// Check whether \a x is a solution
        bool
        solution(const SetAssignment& x) const override {
            if ((x.int_value() < 0) || (x.int_value() > 1))
                return false;
            if (x.int_value() == 1) {
                CountableSetRanges xr0(x.lub, x[0]);
                CountableSetRanges xr2(x.lub, x[2]);
                return Iter::Ranges::equal(xr0, xr2);
            }
            CountableSetRanges xr1(x.lub, x[1]);
            CountableSetRanges xr2(x.lub, x[2]);
            return Iter::Ranges::equal(xr1, xr2);
        }
        /// Post constraint on \a x and \a y
        void
        post(Space& home, SetVarArray& x, IntVarArray& y) override {
            Gecode::ite(home, Gecode::channel(home, y[0]), x[0], x[1], x[2]);
        }
    };

    /// %Test for the order of a union that is stored in an unrestricted variable
    class UnionOrder : public SetTest {
    public:
        /// Create and register test
        UnionOrder() : SetTest("Rel::UnionOrder", 3, IntSet(0, 2)) {}
        /// Test whether \a v is in set \a i of \a x
        static bool
        in(int v, const SetAssignment& x, int i) {
            Iter::Ranges::Singleton s(v, v);
            CountableSetRanges xr(x.lub, x[i]);
            return Iter::Ranges::subset(s, xr);
        }
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            for (int v = 0; v <= 2; v++) {
                if ((in(v, x, 0) || in(v, x, 1)) != in(v, x, 2))
                    return in(v, x, 2);
            }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            SetVar z(home, IntSet::empty, Gecode::Set::Limits::min, Gecode::Set::Limits::max);
            Gecode::rel(home, z, SRT_LQ, x[2]);
            Gecode::rel(home, x[0], SOT_UNION, x[1], SRT_EQ, z);
        }
    };

    RelBin _relbin_eq(Gecode::SRT_EQ, false);
    RelBin _relbin_lq(Gecode::SRT_LQ, false);
    RelBin _relbin_lt(Gecode::SRT_LT, false);
    RelBin _relbin_gq(Gecode::SRT_GQ, false);
    RelBin _relbin_gr(Gecode::SRT_GR, false);
    RelBin _relbin_nq(Gecode::SRT_NQ, false);
    RelBin _relbin_sub(Gecode::SRT_SUB, false);
    RelBin _relbin_sup(Gecode::SRT_SUP, false);
    RelBin _relbin_disj(Gecode::SRT_DISJOINT, false);
    RelBin _relbin_cmpl(Gecode::SRT_COMPLEMENT, false);
    RelBin _relbin_shared_eq(Gecode::SRT_EQ, true);
    RelBin _relbin_shared_lq(Gecode::SRT_LQ, true);
    RelBin _relbin_shared_lt(Gecode::SRT_LT, true);
    RelBin _relbin_shared_gq(Gecode::SRT_GQ, true);
    RelBin _relbin_shared_gr(Gecode::SRT_GR, true);
    RelBin _relbin_shared_nq(Gecode::SRT_NQ, true);
    RelBin _relbin_shared_sub(Gecode::SRT_SUB, true);
    RelBin _relbin_shared_sup(Gecode::SRT_SUP, true);
    RelBin _relbin_shared_disj(Gecode::SRT_DISJOINT, true);
    RelBin _relbin_shared_cmpl(Gecode::SRT_COMPLEMENT, true);

    ITE _ite;
    UnionOrder _union_order;
    //@}

} // namespace Test::Set::Rel
// STATISTICS: test-set
