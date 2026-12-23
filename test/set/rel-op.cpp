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

#include <utility>

#include "test/set.hh"

using namespace Gecode;

/// %Tests for relation/operation constraints
namespace Test::Set::RelOp {

    /**
     * \defgroup TaskTestSetRelOp Relation/operation constraints
     * \ingroup TaskTestSet
     */
    //@{

    static IntSet ds_22(-2, 2);
    static IntSet ds_12(-1, 2);

    /// %Test for ternary relation constraint
    class Rel : public SetTest {
    private:
        Gecode::SetOpType sot;
        Gecode::SetRelType srt;
        int share;

        template <class I, class J>
        bool
        sol(I& i, J& j) const {
            switch (srt) {
            case SRT_EQ:
                return Iter::Ranges::equal(i, j);
            case SRT_NQ:
                return !Iter::Ranges::equal(i, j);
            case SRT_SUB:
                return Iter::Ranges::subset(i, j);
            case SRT_SUP:
                return Iter::Ranges::subset(j, i);
            case SRT_DISJOINT: {
                Gecode::Iter::Ranges::Inter<I, J> inter(i, j);
                return !inter();
            }
            case SRT_COMPLEMENT: {
                Gecode::Set::RangesCompl<J> jc(j);
                return Iter::Ranges::equal(i, jc);
            }
            default:
                GECODE_NEVER;
            }
            return false;
        }

    public:
        /// Create and register test
        Rel(Gecode::SetOpType sot0, Gecode::SetRelType srt0, int share0 = 0)
            : SetTest(TestTags::sweep(), "RelOp::" + str(sot0) + "::" + str(srt0) + "::S" + str(share0),
                      share0 == 0 ? 3 : 2, ds_22, false),
              sot(sot0), srt(srt0), share(share0) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            int a = 0, b = 0, c = 0;
            switch (share) {
            case 0:
                a = x[0];
                b = x[1];
                c = x[2];
                break;
            case 1:
                a = x[0];
                b = x[0];
                c = x[0];
                break;
            case 2:
                a = x[0];
                b = x[0];
                c = x[1];
                break;
            case 3:
                a = x[0];
                b = x[1];
                c = x[0];
                break;
            case 4:
                a = x[0];
                b = x[1];
                c = x[1];
                break;
            }
            CountableSetRanges xr0(x.lub, a);
            CountableSetRanges xr1(x.lub, b);
            CountableSetRanges xr2(x.lub, c);
            switch (sot) {
            case SOT_UNION: {
                Iter::Ranges::Union<CountableSetRanges, CountableSetRanges> u(xr0, xr1);
                return sol(u, xr2);
            } break;
            case SOT_DISJOINT_UNION: {
                Iter::Ranges::Inter<CountableSetRanges, CountableSetRanges> inter(xr0, xr1);
                if (inter())
                    return false;
                Iter::Ranges::Union<CountableSetRanges, CountableSetRanges> u(xr0, xr1);
                return sol(u, xr2);
            } break;
            case SOT_INTERSECTION: {
                Iter::Ranges::Inter<CountableSetRanges, CountableSetRanges> u(xr0, xr1);
                return sol(u, xr2);
            } break;
            case SOT_MINUS: {
                Iter::Ranges::Diff<CountableSetRanges, CountableSetRanges> u(xr0, xr1);
                return sol(u, xr2);
            } break;
            default:
                GECODE_NEVER;
            }
            GECODE_NEVER;
            return false;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            SetVar a, b, c;
            switch (share) {
            case 0:
                a = x[0];
                b = x[1];
                c = x[2];
                break;
            case 1:
                a = x[0];
                b = x[0];
                c = x[0];
                break;
            case 2:
                a = x[0];
                b = x[0];
                c = x[1];
                break;
            case 3:
                a = x[0];
                b = x[1];
                c = x[0];
                break;
            case 4:
                a = x[0];
                b = x[1];
                c = x[1];
                break;
            }
            Gecode::rel(home, a, sot, b, srt, c);
        }
    };

    /// Help class to create and register tests
    class Create {
    public:
        /// Perform creation and registration
        Create() {
            using namespace Gecode;
            for (SetRelTypes srts; srts(); ++srts) {
                for (SetOpTypes sots; sots(); ++sots) {
                    for (int i = 0; i <= 4; i++) {
                        (void)new Rel(sots.sot(), srts.srt(), i);
                    }
                }
            }
        }
    };

    Create c;

    static IntSet ds_02(0, 2);

    /// Return whether \a a is less than or equal to \a b in the set order
    static bool
    set_lq(const IntSet& a, const IntSet& b) {
        IntSetRanges ar(a), br(b);
        Iter::Ranges::Diff<IntSetRanges, IntSetRanges> a_minus_b(ar, br);
        IntSetRanges ar2(a), br2(b);
        Iter::Ranges::Diff<IntSetRanges, IntSetRanges> b_minus_a(br2, ar2);
        Iter::Ranges::Union<Iter::Ranges::Diff<IntSetRanges, IntSetRanges>,
                            Iter::Ranges::Diff<IntSetRanges, IntSetRanges>>
            sym_diff(a_minus_b, b_minus_a);
        // The empty set is least, and the smallest differing value decides
        return (a.size() == 0) || !sym_diff() || b.in(sym_diff.min());
    }

    /// %Test for order relation between a set operation and a set
    class RelOrder : public SetTest {
    private:
        Gecode::SetOpType sot;
        Gecode::SetRelType srt;

    public:
        /// Create and register test
        RelOrder(Gecode::SetOpType sot0, Gecode::SetRelType srt0)
            : SetTest("RelOp::Order::" + str(sot0) + "::" + str(srt0), 3, ds_02, false), sot(sot0), srt(srt0) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            CountableSetRanges xr0(x.lub, x[0]);
            CountableSetRanges xr1(x.lub, x[1]);
            IntSet r;
            switch (sot) {
            case SOT_DISJOINT_UNION: {
                Iter::Ranges::Inter<CountableSetRanges, CountableSetRanges> inter(xr0, xr1);
                if (inter())
                    return false;
                CountableSetRanges yr0(x.lub, x[0]);
                CountableSetRanges yr1(x.lub, x[1]);
                Iter::Ranges::Union<CountableSetRanges, CountableSetRanges> u(yr0, yr1);
                r = IntSet(u);
            } break;
            case SOT_UNION: {
                Iter::Ranges::Union<CountableSetRanges, CountableSetRanges> u(xr0, xr1);
                r = IntSet(u);
            } break;
            case SOT_INTERSECTION: {
                Iter::Ranges::Inter<CountableSetRanges, CountableSetRanges> i(xr0, xr1);
                r = IntSet(i);
            } break;
            case SOT_MINUS: {
                Iter::Ranges::Diff<CountableSetRanges, CountableSetRanges> d(xr0, xr1);
                r = IntSet(d);
            } break;
            default:
                GECODE_NEVER;
            }
            CountableSetRanges zr(x.lub, x[2]);
            IntSet z(zr);
            switch (srt) {
            case SRT_LQ:
                return set_lq(r, z);
            case SRT_LT:
                return set_lq(r, z) && !set_lq(z, r);
            case SRT_GQ:
                return set_lq(z, r);
            case SRT_GR:
                return set_lq(z, r) && !set_lq(r, z);
            default:
                GECODE_NEVER;
            }
            return false;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            Gecode::rel(home, x[0], sot, x[1], srt, x[2]);
        }
    };

    /// Help class to create and register order relation tests
    class CreateOrder {
    public:
        /// Perform creation and registration
        CreateOrder() {
            using namespace Gecode;
            for (SetOpTypes sots; sots(); ++sots)
                for (SetRelType srt : {SRT_LQ, SRT_LT, SRT_GQ, SRT_GR})
                    (void)new RelOrder(sots.sot(), srt);
        }
    };

    CreateOrder co;

    /// %Test for n-ary partition constraint
    class RelN : public SetTest {
    private:
        Gecode::SetOpType sot;
        int n;
        int shared;
        bool with_const;
        IntSet is;

    public:
        /// Create and register test
        RelN(Gecode::SetOpType sot0, int n0, int shared0, bool with_const0)
            : SetTest(TestTags::sweep(),
                      "RelOp::N::" + str(sot0) + "::" + str(n0) + "::S" + str(shared0) + "::C" +
                          str(with_const0 ? 1 : 0),
                      shared0 == 0 ? n0 + 1 : (shared0 <= 2 ? 3 : 2), ds_12, false),
              sot(sot0), n(n0), shared(shared0), with_const(with_const0), is(0, 1) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            int real_n = shared == 0 ? n : 3;

            CountableSetRanges* isrs = new CountableSetRanges[real_n];

            switch (shared) {
            case 0:
                for (int i = real_n; i--;)
                    isrs[i].init(x.lub, x[i]);
                break;
            case 1:
                isrs[0].init(x.lub, x[0]);
                isrs[1].init(x.lub, x[0]);
                isrs[2].init(x.lub, x[1]);
                break;
            case 2:
                isrs[0].init(x.lub, x[0]);
                isrs[1].init(x.lub, x[1]);
                isrs[2].init(x.lub, x[2]);
                break;
            case 3:
                isrs[0].init(x.lub, x[0]);
                isrs[1].init(x.lub, x[1]);
                isrs[2].init(x.lub, x[0]);
                break;
            default:
                GECODE_NEVER;
            }

            int result = shared == 0 ? x.size() - 1 : (shared <= 2 ? 2 : 0);
            CountableSetRanges xnr(x.lub, x[result]);

            switch (sot) {
            case SOT_DISJOINT_UNION: {
                if (shared == 1 && (isrs[0]() || isrs[1]())) {
                    delete[] isrs;
                    return false;
                }
                if (shared == 3 && (isrs[0]() || isrs[2]())) {
                    delete[] isrs;
                    return false;
                }
                unsigned int card_sum = 0;
                if (shared == 1 || shared == 3) {
                    CountableSetRanges x1r(x.lub, x[1]);
                    card_sum = Iter::Ranges::size(x1r);
                } else {
                    for (int i = 0; i < real_n; i++) {
                        CountableSetRanges xir(x.lub, x[i]);
                        card_sum += Iter::Ranges::size(xir);
                    }
                }
                if (with_const)
                    card_sum += 2;
                CountableSetRanges xnr2(x.lub, x[result]);
                if (card_sum != Iter::Ranges::size(xnr2)) {
                    delete[] isrs;
                    return false;
                }
            }
                // fall through to union case
            case SOT_UNION: {
                bool eq;
                if (with_const) {
                    Region r;
                    Iter::Ranges::NaryUnion u(r, isrs, real_n);
                    IntSetRanges isr(is);
                    Iter::Ranges::Union<IntSetRanges, Iter::Ranges::NaryUnion> uu(isr, u);
                    eq = Iter::Ranges::equal(uu, xnr);
                } else {
                    Region r;
                    Iter::Ranges::NaryUnion u(r, isrs, real_n);
                    eq = Iter::Ranges::equal(u, xnr);
                }
                delete[] isrs;
                return eq;
            }
            case SOT_INTERSECTION: {
                if (with_const) {
                    bool eq;
                    {
                        Region r;
                        Iter::Ranges::NaryInter u(r, isrs, real_n);
                        IntSetRanges isr(is);
                        Iter::Ranges::Inter<IntSetRanges, Iter::Ranges::NaryInter> uu(isr, u);
                        eq = (real_n == 0 ? Iter::Ranges::equal(isr, xnr) : Iter::Ranges::equal(uu, xnr));
                        delete[] isrs;
                    }
                    return eq;
                }
                if (real_n == 0) {
                    bool ret = Iter::Ranges::size(xnr) == Gecode::Set::Limits::card;
                    delete[] isrs;
                    return ret;
                }
                bool eq;
                {
                    Region r;
                    Iter::Ranges::NaryInter u(r, isrs, real_n);
                    eq = Iter::Ranges::equal(u, xnr);
                }
                delete[] isrs;
                return eq;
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
            int size = shared == 0 ? x.size() - 1 : 3;
            SetVarArgs xs(size);
            SetVar xn;
            switch (shared) {
            case 0:
                for (int i = x.size() - 1; i--;)
                    xs[i] = x[i];
                xn = x[x.size() - 1];
                break;
            case 1:
                xs[0] = x[0];
                xs[1] = x[0];
                xs[2] = x[1];
                xn = x[2];
                break;
            case 2:
                xs[0] = x[0];
                xs[1] = x[1];
                xs[2] = x[2];
                xn = x[2];
                break;
            case 3:
                xs[0] = x[0];
                xs[1] = x[1];
                xs[2] = x[0];
                xn = x[0];
                break;
            default:
                GECODE_NEVER;
                break;
            }
            if (!with_const)
                Gecode::rel(home, sot, xs, xn);
            else
                Gecode::rel(home, sot, xs, is, xn);
        }
    };

    /// Help class to create and register tests
    class CreateN {
    public:
        /// Perform creation and registration
        CreateN() {
            for (int wc = 0; wc <= 1; wc++) {
                for (int i = 0; i <= 3; i++) {
                    (void)new RelN(Gecode::SOT_UNION, i, 0, wc);
                    (void)new RelN(Gecode::SOT_DISJOINT_UNION, i, 0, wc);
                    (void)new RelN(Gecode::SOT_INTERSECTION, i, 0, wc);

                    if (i > 0) {
                        (void)new RelN(Gecode::SOT_UNION, 0, i, wc);
                        (void)new RelN(Gecode::SOT_DISJOINT_UNION, 0, i, wc);
                        (void)new RelN(Gecode::SOT_INTERSECTION, 0, i, wc);
                    }
                }
            }
        }
    };

    CreateN cn;

    /// %Test disjointness when the sum of the set cardinalities overflows
    class RelNUnbounded : public SetTest {
    public:
        /// Create and register test
        RelNUnbounded() : SetTest("RelOp::N::DUnion::Unbounded", 1, IntSet(0, 1)) {
            // The other sets stay unassigned
            test_subsumption = false;
        }
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment&) const override {
            return true;
        }
        /// Post constraint on \a x and otherwise unconstrained sets
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            SetVarArgs y(home, 5, IntSet::empty, Gecode::Set::Limits::min, Gecode::Set::Limits::max);
            y[0] = x[0];
            // Any of the other sets can hold the one value the union needs
            SetVar z(home, IntSet::empty, Gecode::Set::Limits::min, Gecode::Set::Limits::max, 1);
            Gecode::rel(home, SOT_DISJOINT_UNION, y, z);
        }
    };
    RelNUnbounded _reln_unbounded;

    /// %Test for n-ary partition constraint
    class RelIntN : public SetTest {
    private:
        Gecode::SetOpType sot;
        int n;
        bool with_const;
        IntSet is;

    public:
        /// Create and register test
        RelIntN(Gecode::SetOpType sot0, int n0, bool with_const0)
            : SetTest(TestTags::sweep(),
                      "RelOp::IntN::" + str(sot0) + "::" + str(n0) + "::C" + str(with_const0 ? 1 : 0), 1, ds_12, false,
                      n0),
              sot(sot0), n(n0), with_const(with_const0), is(0, 1) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            assert(n >= 0);
            int* isrs = new int[n];
            for (int i = 0; i < n; i++)
                isrs[i] = x.ints()[i];

            IntSet iss(isrs, n);
            CountableSetRanges xnr(x.lub, x[0]);

            switch (sot) {
            case SOT_DISJOINT_UNION: {
                IntSetRanges issr(iss);
                unsigned int card_sum = Iter::Ranges::size(issr);
                if (std::cmp_not_equal(card_sum, n)) {
                    delete[] isrs;
                    return false;
                }
                if (with_const) {
                    IntSetRanges isr(is);
                    card_sum += Iter::Ranges::size(isr);
                }
                CountableSetRanges xnr2(x.lub, x[0]);
                if (card_sum != Iter::Ranges::size(xnr2)) {
                    delete[] isrs;
                    return false;
                }
            }
                // fall through to union case
            case SOT_UNION: {
                if (with_const) {
                    IntSetRanges issr(iss);
                    IntSetRanges isr(is);
                    Iter::Ranges::Union<IntSetRanges, IntSetRanges> uu(isr, issr);
                    delete[] isrs;
                    return Iter::Ranges::equal(uu, xnr);
                }
                IntSetRanges issr(iss);
                delete[] isrs;
                return Iter::Ranges::equal(issr, xnr);
            }
            case SOT_INTERSECTION: {
                bool all_equal = true;
                for (int i = 1; i < n; i++) {
                    if (isrs[i] != isrs[0]) {
                        all_equal = false;
                        break;
                    }
                }
                if (with_const) {
                    if (all_equal) {
                        if (n == 0) {
                            IntSetRanges isr(is);
                            delete[] isrs;
                            return Iter::Ranges::equal(isr, xnr);
                        }
                        Iter::Ranges::Singleton s(isrs[0], isrs[0]);
                        IntSetRanges isr(is);
                        Iter::Ranges::Inter<IntSetRanges, Iter::Ranges::Singleton> uu(isr, s);
                        delete[] isrs;
                        return Iter::Ranges::equal(uu, xnr);
                    }
                    delete[] isrs;
                    return Iter::Ranges::size(xnr) == 0;
                }
                if (all_equal) {
                    if (n == 0) {
                        delete[] isrs;
                        return Iter::Ranges::size(xnr) == Gecode::Set::Limits::card;
                    }
                    Iter::Ranges::Singleton s(isrs[0], isrs[0]);
                    delete[] isrs;
                    return Iter::Ranges::equal(s, xnr);
                }
                delete[] isrs;
                return Iter::Ranges::size(xnr) == 0;
            }
            default:
                GECODE_NEVER;
            }
            GECODE_NEVER;
            return false;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray& y) override {
            if (!with_const)
                Gecode::rel(home, sot, y, x[0]);
            else
                Gecode::rel(home, sot, y, is, x[0]);
        }
    };

    /// Help class to create and register tests
    class CreateIntN {
    public:
        /// Perform creation and registration
        CreateIntN() {
            for (int wc = 0; wc <= 1; wc++) {
                for (int i = 0; i <= 3; i++) {
                    (void)new RelIntN(Gecode::SOT_UNION, i, wc);
                    (void)new RelIntN(Gecode::SOT_DISJOINT_UNION, i, wc);
                    (void)new RelIntN(Gecode::SOT_INTERSECTION, i, wc);
                }
            }
        }
    };

    CreateIntN intcn;

    //@}

} // namespace Test::Set::RelOp
// STATISTICS: test-set
