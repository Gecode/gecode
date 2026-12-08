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

/// %Tests for domain constraints
namespace Test::Set::Dom {

    /**
     * \defgroup TaskTestSetDom Domain constraints
     * \ingroup TaskTestSet
     */
    //@{

    /// Set tells that fail on the domain of a TellSpace
    enum class Tell { Intersect, Include, Exclude, ExcludeCard, IntersectRanges, IncludeRanges, ExcludeRanges };

    /// Space with a set variable between {1} and {0,...,4}
    class TellSpace : public Gecode::Space {
    public:
        Gecode::SetVar x;
        TellSpace(unsigned int card_min) : x(*this, IntSet(1, 1), IntSet(0, 4), card_min, 3) {}
        TellSpace(TellSpace& s) : Space(s) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new TellSpace(*this);
        }
    };

    /// Propagator performing one failing set tell
    class TellProbe : public Gecode::Propagator {
    protected:
        Gecode::Set::SetView x;
        Tell tell;

        TellProbe(Home home, Gecode::Set::SetView x0, Tell tell0) : Propagator(home), x(x0), tell(tell0) {
            x.subscribe(home, *this, Gecode::Set::PC_SET_ANY);
        }
        TellProbe(Space& home, TellProbe& p) : Propagator(home, p), tell(p.tell) {
            x.update(home, p.x);
        }

    public:
        static void
        post(Home home, SetVar x, Tell tell) {
            (void)new (home) TellProbe(home, Gecode::Set::SetView(x), tell);
        }
        Actor*
        copy(Space& home) override {
            return new (home) TellProbe(home, *this);
        }
        PropCost
        cost(const Space&, const ModEventDelta&) const override {
            return PropCost::unary(PropCost::LO);
        }
        void
        reschedule(Space& home) override {
            x.reschedule(home, *this, Gecode::Set::PC_SET_ANY);
        }
        ExecStatus
        propagate(Space& home, const ModEventDelta&) override {
            Iter::Ranges::Array::Range intersect_ranges[] = {{0, 0}, {2, 4}};
            Iter::Ranges::Array::Range include_ranges[] = {{0, 0}, {3, 4}};
            Iter::Ranges::Array::Range exclude_ranges[] = {{0, 0}, {2, 4}};
            Iter::Ranges::Array ir(intersect_ranges, 2);
            Iter::Ranges::Array nr(include_ranges, 2);
            Iter::Ranges::Array er(exclude_ranges, 2);
            switch (tell) {
            case Tell::Intersect:
                GECODE_ME_CHECK(x.intersect(home, 1));
                break;
            case Tell::Include:
                GECODE_ME_CHECK(x.include(home, 2, 4));
                break;
            case Tell::Exclude:
                GECODE_ME_CHECK(x.exclude(home, 1));
                break;
            case Tell::ExcludeCard:
                GECODE_ME_CHECK(x.exclude(home, 2, 4));
                break;
            case Tell::IntersectRanges:
                GECODE_ME_CHECK(x.intersect_i(home, ir));
                break;
            case Tell::IncludeRanges:
                GECODE_ME_CHECK(x.include_i(home, nr));
                break;
            case Tell::ExcludeRanges:
                GECODE_ME_CHECK(x.exclude_i(home, er));
                break;
            }
            return home.ES_SUBSUMED(*this);
        }
        size_t
        dispose(Space& home) override {
            x.cancel(home, *this, Gecode::Set::PC_SET_ANY);
            (void)Propagator::dispose(home);
            return sizeof(*this);
        }
    };

    /// Test that failed set tells under non-failing execution keep the domain
    class NonFailingTells : public Test::Base {
    private:
        static bool
        unchanged(TellSpace& s, unsigned int card_min) {
            return (s.status() != SS_FAILED) && (s.x.glb_size() == 1) && s.x.contains(1) && (s.x.lub_size() == 5) &&
                   (s.x.lub_min() == 0) && (s.x.lub_max() == 4) && (s.x.card_min() == card_min) &&
                   (s.x.card_max() == 3);
        }
        static bool
        keeps_domain(Tell tell) {
            unsigned int card_min = (tell == Tell::ExcludeCard) ? 3 : 2;
            TellSpace s(card_min);
            TellProbe::post(non_failing(s), s.x, tell);
            return unchanged(s, card_min);
        }

    public:
        NonFailingTells() : Test::Base("Set::Dom::NonFailingTells") {}
        bool
        run() override {
            for (Tell tell : {Tell::Intersect, Tell::Include, Tell::Exclude, Tell::ExcludeCard, Tell::IntersectRanges,
                              Tell::IncludeRanges, Tell::ExcludeRanges})
                if (!keeps_domain(tell))
                    return false;
            TellSpace s(2);
            dom(non_failing(s), s.x, SRT_SUB, 1);
            return unchanged(s, 2);
        }
    };

    static const int d1r[4][2] = {{-4, -3}, {-1, -1}, {1, 1}, {3, 5}};
    static IntSet d1(d1r, 4);

    static const int d1cr[5][2] = {
        {Gecode::Set::Limits::min, -5}, {-2, -2}, {0, 0}, {2, 2}, {6, Gecode::Set::Limits::max}};
    static IntSet d1c(d1cr, 5);

    static IntSet ds_33(-3, 3);

    static const int d2r[2][2] = {{Gecode::Set::Limits::min, -4}, {4, Gecode::Set::Limits::max}};
    static IntSet ds_33c(d2r, 2);

    namespace {
        int
        min_sym_diff(const SetAssignment& x, int i, const IntSet& is) {
            using DiffA = Iter::Ranges::Diff<CountableSetRanges, IntSetRanges>;
            CountableSetRanges xr00(x.lub, x[i]);
            IntSetRanges xr10(is);
            DiffA a(xr00, xr10);
            using DiffB = Iter::Ranges::Diff<IntSetRanges, CountableSetRanges>;
            CountableSetRanges xr01(x.lub, x[i]);
            IntSetRanges xr11(is);
            DiffB b(xr11, xr01);
            Iter::Ranges::Union<DiffA, DiffB> u(a, b);
            return u() ? u.min() : Gecode::Set::Limits::max + 1;
        }
        template <class I>
        bool
        in(int i, I& c, bool eq = false) {
            if (eq && i == Gecode::Set::Limits::max + 1)
                return true;
            Iter::Ranges::Singleton s(i, i);
            return Iter::Ranges::subset(s, c);
        }
    } // namespace

    /// %Test for equality with a range
    class DomRange : public SetTest {
    private:
        Gecode::SetRelType srt;
        IntSet is;

    public:
        /// Create and register test
        DomRange(SetRelType srt0, int n)
            : SetTest(TestTags::sweep(), "Dom::Range::" + str(srt0) + "::" + str(n), n, ds_33, (n == 1)), srt(srt0),
              is(srt == Gecode::SRT_COMPLEMENT ? ds_33c : ds_33) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            for (int i = x.size(); i--;) {
                CountableSetRanges xr(x.lub, x[i]);
                IntSetRanges dr(is);
                switch (srt) {
                case SRT_EQ:
                    if (!Iter::Ranges::equal(xr, dr))
                        return false;
                    break;
                case SRT_LQ:
                    if (!((!xr()) || in(min_sym_diff(x, i, is), dr, true)))
                        return false;
                    break;
                case SRT_LT:
                    if (!(xr() ? in(min_sym_diff(x, i, is), dr) : dr()))
                        return false;
                    break;
                case SRT_GQ:
                    if (!((!dr()) || in(min_sym_diff(x, i, is), xr, true)))
                        return false;
                    break;
                case SRT_GR:
                    if (!(dr() ? in(min_sym_diff(x, i, is), xr) : xr()))
                        return false;
                    break;
                case SRT_NQ:
                    if (Iter::Ranges::equal(xr, dr))
                        return false;
                    break;
                case SRT_SUB:
                    if (!Iter::Ranges::subset(xr, dr))
                        return false;
                    break;
                case SRT_SUP:
                    if (!Iter::Ranges::subset(dr, xr))
                        return false;
                    break;
                case SRT_DISJOINT: {
                    Gecode::Iter::Ranges::Inter<CountableSetRanges, IntSetRanges> inter(xr, dr);
                    if (inter())
                        return false;
                } break;
                case SRT_COMPLEMENT: {
                    Gecode::Set::RangesCompl<IntSetRanges> drc(dr);
                    if (!Iter::Ranges::equal(xr, drc))
                        return false;
                } break;
                default:
                    GECODE_NEVER;
                }
            }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            if (x.size() == 1)
                Gecode::dom(home, x[0], srt, is);
            else
                Gecode::dom(home, x, srt, is);
        }
        /// Post reified constraint on \a x for \a b
        void
        post(Space& home, SetVarArray& x, IntVarArray&, Reify r) override {
            assert(x.size() == 1);
            if (_rand(2) != 0) {
                Gecode::dom(home, x[0], srt, is, r);
            } else {
                switch (r.mode()) {
                case Gecode::RM_EQV:
                    Gecode::rel(home, Gecode::dom(x[0], srt, is) == r.var());
                    break;
                case Gecode::RM_IMP:
                    Gecode::rel(home, Gecode::dom(x[0], srt, is) << r.var());
                    break;
                case Gecode::RM_RIMP:
                    Gecode::rel(home, Gecode::dom(x[0], srt, is) >> r.var());
                    break;
                default:
                    GECODE_NEVER;
                }
            }
        }
    };

    /// %Test for equality with an integer range
    class DomIntRange : public SetTest {
    private:
        Gecode::SetRelType srt;

    public:
        /// Create and register test
        DomIntRange(Gecode::SetRelType srt0, int n)
            : SetTest(TestTags::sweep(), "Dom::IntRange::" + str(srt0) + "::" + str(n), 1, ds_33, n == 1), srt(srt0) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            for (int i = x.size(); i--;) {
                CountableSetRanges xr(x.lub, x[i]);
                IntSet is(-3, -1);
                IntSetRanges dr(is);
                switch (srt) {
                case SRT_EQ:
                    if (!Iter::Ranges::equal(xr, dr))
                        return false;
                    break;
                case SRT_LQ:
                    if (!((!xr()) || in(min_sym_diff(x, i, is), dr, true)))
                        return false;
                    break;
                case SRT_LT:
                    if (!(xr() ? in(min_sym_diff(x, i, is), dr) : dr()))
                        return false;
                    break;
                case SRT_GQ:
                    if (!((!dr()) || in(min_sym_diff(x, i, is), xr, true)))
                        return false;
                    break;
                case SRT_GR:
                    if (!(dr() ? in(min_sym_diff(x, i, is), xr) : xr()))
                        return false;
                    break;
                case SRT_NQ:
                    if (!(!Iter::Ranges::equal(xr, dr)))
                        return false;
                    break;
                case SRT_SUB:
                    if (!(Iter::Ranges::subset(xr, dr)))
                        return false;
                    break;
                case SRT_SUP:
                    if (!(Iter::Ranges::subset(dr, xr)))
                        return false;
                    break;
                case SRT_DISJOINT: {
                    Gecode::Iter::Ranges::Inter<CountableSetRanges, IntSetRanges> inter(xr, dr);
                    if (inter())
                        return false;
                } break;
                case SRT_COMPLEMENT: {
                    Gecode::Set::RangesCompl<IntSetRanges> drc(dr);
                    if (!Iter::Ranges::equal(xr, drc))
                        return false;
                } break;
                default:
                    GECODE_NEVER;
                }
            }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            if (x.size() == 1)
                Gecode::dom(home, x[0], srt, -3, -1);
            else
                Gecode::dom(home, x, srt, -3, -1);
        }
        /// Post reified constraint on \a x for \a b
        void
        post(Space& home, SetVarArray& x, IntVarArray&, Reify r) override {
            assert(x.size() == 1);
            if (_rand(2) != 0) {
                Gecode::dom(home, x[0], srt, -3, -1, r);
            } else {
                switch (r.mode()) {
                case Gecode::RM_EQV:
                    Gecode::rel(home, Gecode::dom(x[0], srt, -3, -1) == r.var());
                    break;
                case Gecode::RM_IMP:
                    Gecode::rel(home, Gecode::dom(x[0], srt, -3, -1) << r.var());
                    break;
                case Gecode::RM_RIMP:
                    Gecode::rel(home, Gecode::dom(x[0], srt, -3, -1) >> r.var());
                    break;
                default:
                    GECODE_NEVER;
                }
            }
        }
    };

    /// %Test for equality with an integer
    class DomInt : public SetTest {
    private:
        Gecode::SetRelType srt;

    public:
        /// Create and register test
        DomInt(Gecode::SetRelType srt0, int n)
            : SetTest(TestTags::sweep(), "Dom::Int::" + str(srt0) + "::" + str(n), n, ds_33, n == 1), srt(srt0) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            IntSet is(-3, -3);
            for (int i = x.size(); i--;) {
                CountableSetRanges xr(x.lub, x[i]);
                IntSetRanges dr(is);
                switch (srt) {
                case SRT_EQ:
                    if (!Iter::Ranges::equal(xr, dr))
                        return false;
                    break;
                case SRT_LQ:
                    if (!((!xr()) || in(min_sym_diff(x, i, is), dr, true)))
                        return false;
                    break;
                case SRT_LT:
                    if (!(xr() ? in(min_sym_diff(x, i, is), dr) : dr()))
                        return false;
                    break;
                case SRT_GQ:
                    if (!((!dr()) || in(min_sym_diff(x, i, is), xr, true)))
                        return false;
                    break;
                case SRT_GR:
                    if (!(dr() ? in(min_sym_diff(x, i, is), xr) : xr()))
                        return false;
                    break;
                case SRT_NQ:
                    if (Iter::Ranges::equal(xr, dr))
                        return false;
                    break;
                case SRT_SUB:
                    if (!(Iter::Ranges::subset(xr, dr)))
                        return false;
                    break;
                case SRT_SUP:
                    if (!(Iter::Ranges::subset(dr, xr)))
                        return false;
                    break;
                case SRT_DISJOINT: {
                    Gecode::Iter::Ranges::Inter<CountableSetRanges, IntSetRanges> inter(xr, dr);

                    if (inter())
                        return false;
                    break;
                }
                case SRT_COMPLEMENT: {
                    Gecode::Set::RangesCompl<IntSetRanges> drc(dr);

                    if (!Iter::Ranges::equal(xr, drc))
                        return false;
                    break;
                }
                default:
                    GECODE_NEVER;
                }
            }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            if (x.size() == 1)
                Gecode::dom(home, x[0], srt, -3);
            else
                Gecode::dom(home, x, srt, -3);
        }
        /// Post reified constraint on \a x for \a b
        void
        post(Space& home, SetVarArray& x, IntVarArray&, Reify r) override {
            assert(x.size() == 1);
            if (_rand(2) != 0) {
                Gecode::dom(home, x[0], srt, -3, r);
            } else {
                switch (r.mode()) {
                case Gecode::RM_EQV:
                    Gecode::rel(home, Gecode::dom(x[0], srt, -3) == r.var());
                    break;
                case Gecode::RM_IMP:
                    Gecode::rel(home, Gecode::dom(x[0], srt, -3) << r.var());
                    break;
                case Gecode::RM_RIMP:
                    Gecode::rel(home, Gecode::dom(x[0], srt, -3) >> r.var());
                    break;
                default:
                    GECODE_NEVER;
                }
            }
        }
    };

    /// %Test for equality with a domain
    class DomDom : public SetTest {
    private:
        Gecode::SetRelType srt;
        Gecode::IntSet is;

    public:
        /// Create and register test
        DomDom(Gecode::SetRelType srt0, int n)
            : SetTest(srt0 == Gecode::SRT_GR ? TestTags::check() : TestTags(TestTags::sweep()),
                      "Dom::Dom::" + str(srt0) + "::" + str(n), n, d1, (n == 1)),
              srt(srt0), is(srt == Gecode::SRT_COMPLEMENT ? d1c : d1) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            for (int i = x.size(); i--;) {
                CountableSetRanges xr(x.lub, x[i]);
                IntSetRanges dr(is);
                switch (srt) {
                case SRT_EQ:
                    if (!Iter::Ranges::equal(xr, dr))
                        return false;
                    break;
                case SRT_LQ:
                    if (!((!xr()) || in(min_sym_diff(x, i, is), dr, true)))
                        return false;
                    break;
                case SRT_LT:
                    if (!(xr() ? in(min_sym_diff(x, i, is), dr) : dr()))
                        return false;
                    break;
                case SRT_GQ:
                    if (!((!dr()) || in(min_sym_diff(x, i, is), xr, true)))
                        return false;
                    break;
                case SRT_GR:
                    if (!(dr() ? in(min_sym_diff(x, i, is), xr) : xr()))
                        return false;
                    break;
                case SRT_NQ:
                    if (Iter::Ranges::equal(xr, dr))
                        return false;
                    break;
                case SRT_SUB:
                    if (!Iter::Ranges::subset(xr, dr))
                        return false;
                    break;
                case SRT_SUP:
                    if (!Iter::Ranges::subset(dr, xr))
                        return false;
                    break;
                case SRT_DISJOINT: {
                    Gecode::Iter::Ranges::Inter<CountableSetRanges, IntSetRanges> inter(xr, dr);
                    if (inter())
                        return false;
                } break;
                case SRT_COMPLEMENT: {
                    Gecode::Set::RangesCompl<IntSetRanges> drc(dr);
                    if (!Iter::Ranges::equal(xr, drc))
                        return false;
                } break;
                default:
                    GECODE_NEVER;
                }
            }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            if (x.size() == 1)
                Gecode::dom(home, x[0], srt, is);
            else
                Gecode::dom(home, x, srt, is);
        }
        /// Post reified constraint on \a x for \a b
        void
        post(Space& home, SetVarArray& x, IntVarArray&, Reify r) override {
            assert(x.size() == 1);
            Gecode::dom(home, x[0], srt, is, r);
        }
    };

    /// %Test for cardinality range
    class CardRange : public SetTest {
    public:
        /// Create and register test
        CardRange(int n) : SetTest(TestTags::sweep(), "Dom::CardRange::" + str(n), n, d1, false) {}
        /// %Test whether \a x is solution
        bool
        solution(const SetAssignment& x) const override {
            for (int i = x.size(); i--;) {
                CountableSetRanges xr(x.lub, x[i]);
                unsigned int card = Iter::Ranges::size(xr);
                if ((card < 2) || (card > 3))
                    return false;
            }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Space& home, SetVarArray& x, IntVarArray&) override {
            if (x.size() == 1)
                Gecode::cardinality(home, x[0], 2, 3);
            else
                Gecode::cardinality(home, x, 2, 3);
        }
    };

    DomRange _domrange_eq1(SRT_EQ, 1);
    DomRange _domrange_lq1(SRT_LQ, 1);
    DomRange _domrange_lt1(SRT_LT, 1);
    DomRange _domrange_gq1(SRT_GQ, 1);
    DomRange _domrange_gr1(SRT_GR, 1);
    DomRange _domrange_nq1(SRT_NQ, 1);
    DomRange _domrange_sub1(SRT_SUB, 1);
    DomRange _domrange_sup1(SRT_SUP, 1);
    DomRange _domrange_disj1(SRT_DISJOINT, 1);
    DomRange _domrange_cmpl1(SRT_COMPLEMENT, 1);
    DomRange _domrange_eq2(SRT_EQ, 2);
    DomRange _domrange_lq2(SRT_LQ, 2);
    DomRange _domrange_lt2(SRT_LT, 2);
    DomRange _domrange_gq2(SRT_GQ, 2);
    DomRange _domrange_gr2(SRT_GR, 2);
    DomRange _domrange_nq2(SRT_NQ, 2);
    DomRange _domrange_sub2(SRT_SUB, 2);
    DomRange _domrange_sup2(SRT_SUP, 2);
    DomRange _domrange_disj2(SRT_DISJOINT, 2);
    DomRange _domrange_cmpl2(SRT_COMPLEMENT, 2);

    DomIntRange _domintrange_eq1(SRT_EQ, 1);
    DomIntRange _domintrange_lq1(SRT_LQ, 1);
    DomIntRange _domintrange_lt1(SRT_LT, 1);
    DomIntRange _domintrange_gq1(SRT_GQ, 1);
    DomIntRange _domintrange_gr1(SRT_GR, 1);
    DomIntRange _domintrange_nq1(SRT_NQ, 1);
    DomIntRange _domintrange_sub1(SRT_SUB, 1);
    DomIntRange _domintrange_sup1(SRT_SUP, 1);
    DomIntRange _domintrange_disj1(SRT_DISJOINT, 1);
    DomIntRange _domintrange_cmpl1(SRT_COMPLEMENT, 1);
    DomIntRange _domintrange_eq2(SRT_EQ, 2);
    DomIntRange _domintrange_lq2(SRT_LQ, 2);
    DomIntRange _domintrange_lt2(SRT_LT, 2);
    DomIntRange _domintrange_gq2(SRT_GQ, 2);
    DomIntRange _domintrange_gr2(SRT_GR, 2);
    DomIntRange _domintrange_nq2(SRT_NQ, 2);
    DomIntRange _domintrange_sub2(SRT_SUB, 2);
    DomIntRange _domintrange_sup2(SRT_SUP, 2);
    DomIntRange _domintrange_disj2(SRT_DISJOINT, 2);
    DomIntRange _domintrange_cmpl2(SRT_COMPLEMENT, 2);

    DomInt _domint_eq1(SRT_EQ, 1);
    DomInt _domint_lq1(SRT_LQ, 1);
    DomInt _domint_lt1(SRT_LT, 1);
    DomInt _domint_gq1(SRT_GQ, 1);
    DomInt _domint_gr1(SRT_GR, 1);
    DomInt _domint_nq1(SRT_NQ, 1);
    DomInt _domint_sub1(SRT_SUB, 1);
    DomInt _domint_sup1(SRT_SUP, 1);
    DomInt _domint_disj1(SRT_DISJOINT, 1);
    DomInt _domint_cmpl1(SRT_COMPLEMENT, 1);
    DomInt _domint_eq2(SRT_EQ, 2);
    DomInt _domint_lq2(SRT_LQ, 2);
    DomInt _domint_lt2(SRT_LT, 2);
    DomInt _domint_gq2(SRT_GQ, 2);
    DomInt _domint_gr2(SRT_GR, 2);
    DomInt _domint_nq2(SRT_NQ, 2);
    DomInt _domint_sub2(SRT_SUB, 2);
    DomInt _domint_sup2(SRT_SUP, 2);
    DomInt _domint_disj2(SRT_DISJOINT, 2);
    DomInt _domint_cmpl2(SRT_COMPLEMENT, 2);

    DomDom _domdom_eq1(SRT_EQ, 1);
    DomDom _domdom_lq1(SRT_LQ, 1);
    DomDom _domdom_lt1(SRT_LT, 1);
    DomDom _domdom_gq1(SRT_GQ, 1);
    DomDom _domdom_gr1(SRT_GR, 1);
    DomDom _domdom_nq1(SRT_NQ, 1);
    DomDom _domdom_sub1(SRT_SUB, 1);
    DomDom _domdom_sup1(SRT_SUP, 1);
    DomDom _domdom_disj1(SRT_DISJOINT, 1);
    DomDom _domdom_cmpl1(SRT_COMPLEMENT, 1);
    DomDom _domdom_eq2(SRT_EQ, 2);
    DomDom _domdom_lq2(SRT_LQ, 2);
    DomDom _domdom_lt2(SRT_LT, 2);
    DomDom _domdom_gq2(SRT_GQ, 2);
    DomDom _domdom_gr2(SRT_GR, 2);
    DomDom _domdom_nq2(SRT_NQ, 2);
    DomDom _domdom_sub2(SRT_SUB, 2);
    DomDom _domdom_sup2(SRT_SUP, 2);
    DomDom _domdom_disj2(SRT_DISJOINT, 2);
    DomDom _domdom_cmpl2(SRT_COMPLEMENT, 2);

    CardRange _cr1(1);
    CardRange _cr2(2);
    NonFailingTells non_failing_tells;

} // namespace Test::Set::Dom
// STATISTICS: test-set
