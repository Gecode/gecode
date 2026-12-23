/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Contributing authors:
 *     Gabor Szokoli <szokoli@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2004, 2005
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

#include <gecode/set/rel.hh>
#include <gecode/set/rel-op.hh>
#include <gecode/set/int.hh>

namespace Gecode::Set {

    template <class View0, class View1>
    static forceinline void
    rel_post(Home home, View0 x0, SetRelType r, View1 x1) {
        using namespace Set::Rel;
        using namespace Set::RelOp;
        GECODE_POST;
        switch (r) {
        case SRT_EQ:
            GECODE_ES_FAIL((Eq<View0, View1>::post(home, x0, x1)));
            break;
        case SRT_NQ:
            GECODE_ES_FAIL((Distinct<View0, View1>::post(home, x0, x1)));
            break;
        case SRT_SUB:
            GECODE_ES_FAIL((Subset<View0, View1>::post(home, x0, x1)));
            break;
        case SRT_SUP:
            GECODE_ES_FAIL((Subset<View1, View0>::post(home, x1, x0)));
            break;
        case SRT_DISJOINT: {
            EmptyView emptyset;
            GECODE_ES_FAIL((SuperOfInter<View0, View1, EmptyView>::post(home, x0, x1, emptyset)));
        } break;
        case SRT_COMPLEMENT: {
            ComplementView<View0> cx0(x0);
            GECODE_ES_FAIL((Eq<ComplementView<View0>, View1>::post(home, cx0, x1)));
        } break;
        case SRT_LQ:
            GECODE_ES_FAIL((Lq<View0, View1, false>::post(home, x0, x1)));
            break;
        case SRT_LT:
            GECODE_ES_FAIL((Lq<View0, View1, true>::post(home, x0, x1)));
            break;
        case SRT_GQ:
            GECODE_ES_FAIL((Lq<View1, View0, false>::post(home, x1, x0)));
            break;
        case SRT_GR:
            GECODE_ES_FAIL((Lq<View1, View0, true>::post(home, x1, x0)));
            break;
        default:
            throw UnknownRelation("Set::rel");
        }
    }

    template <class View0, class View1, ReifyMode rm>
    static forceinline void
    rel_re(Home home, View0 x, SetRelType r, View1 y, BoolVar b) {
        using namespace Set::Rel;
        using namespace Set::RelOp;
        GECODE_POST;
        switch (r) {
        case SRT_EQ:
            GECODE_ES_FAIL((ReEq<View0, View1, Gecode::Int::BoolView, rm>::post(home, x, y, b)));
            break;
        case SRT_NQ: {
            Gecode::Int::NegBoolView notb(b);
            switch (rm) {
            case RM_EQV:
                GECODE_ES_FAIL((ReEq<View0, View1, Gecode::Int::NegBoolView, RM_EQV>::post(home, x, y, notb)));
                break;
            case RM_IMP:
                GECODE_ES_FAIL((ReEq<View0, View1, Gecode::Int::NegBoolView, RM_RIMP>::post(home, x, y, notb)));
                break;
            case RM_RIMP:
                GECODE_ES_FAIL((ReEq<View0, View1, Gecode::Int::NegBoolView, RM_IMP>::post(home, x, y, notb)));
                break;
            default:
                throw Gecode::Int::UnknownReifyMode("Set::rel");
            }
        } break;
        case SRT_SUB:
            GECODE_ES_FAIL((ReSubset<View0, View1, Gecode::Int::BoolView, rm>::post(home, x, y, b)));
            break;
        case SRT_SUP:
            GECODE_ES_FAIL((ReSubset<View1, View0, Gecode::Int::BoolView, rm>::post(home, y, x, b)));
            break;
        case SRT_DISJOINT: {
            // x||y <=> b is equivalent to
            // ( y <= complement(x) ) <=> b

            ComplementView<View0> xc(x);
            GECODE_ES_FAIL((ReSubset<View1, ComplementView<View0>, Gecode::Int::BoolView, rm>::post(home, y, xc, b)));
        } break;
        case SRT_COMPLEMENT: {
            ComplementView<View0> xc(x);
            GECODE_ES_FAIL((ReEq<ComplementView<View0>, View1, Gecode::Int::BoolView, rm>::post(home, xc, y, b)));
        } break;
        case SRT_LQ:
            GECODE_ES_FAIL((ReLq<View0, View1, rm, false>::post(home, x, y, b)));
            break;
        case SRT_LT:
            GECODE_ES_FAIL((ReLq<View0, View1, rm, true>::post(home, x, y, b)));
            break;
        case SRT_GQ:
            GECODE_ES_FAIL((ReLq<View1, View0, rm, false>::post(home, y, x, b)));
            break;
        case SRT_GR:
            GECODE_ES_FAIL((ReLq<View1, View0, rm, true>::post(home, y, x, b)));
            break;
        default:
            throw UnknownRelation("Set::rel");
        }
    }

} // namespace Gecode::Set

namespace Gecode {

    void
    rel(Home home, SetVar x, SetRelType r, SetVar y) {
        using namespace Set;
        rel_post<SetView, SetView>(home, x, r, y);
    }

    void
    rel(Home home, SetVar s, SetRelType r, IntVar x) {
        using namespace Set;
        Gecode::Int::IntView xv(x);
        SingletonView x_singleton(xv);
        rel_post<SetView, SingletonView>(home, s, r, xv);
    }

    namespace {
        /// Return the relation \a r with its sides exchanged
        SetRelType
        swap(SetRelType r) {
            switch (r) {
            case SRT_SUB:
                return SRT_SUP;
            case SRT_SUP:
                return SRT_SUB;
            case SRT_LQ:
                return SRT_GQ;
            case SRT_LT:
                return SRT_GR;
            case SRT_GQ:
                return SRT_LQ;
            case SRT_GR:
                return SRT_LT;
            default:
                return r;
            }
        }
    } // namespace

    void
    rel(Home home, IntVar x, SetRelType r, SetVar s) {
        rel(home, s, swap(r), x);
    }

    void
    rel(Home home, SetVar x, SetRelType rt, SetVar y, Reify r) {
        using namespace Set;
        switch (r.mode()) {
        case RM_EQV:
            rel_re<SetView, SetView, RM_EQV>(home, x, rt, y, r.var());
            break;
        case RM_IMP:
            rel_re<SetView, SetView, RM_IMP>(home, x, rt, y, r.var());
            break;
        case RM_RIMP:
            rel_re<SetView, SetView, RM_RIMP>(home, x, rt, y, r.var());
            break;
        default:
            throw Gecode::Int::UnknownReifyMode("Set::rel");
        }
    }

    void
    rel(Home home, SetVar s, SetRelType rt, IntVar x, Reify r) {
        using namespace Set;
        Gecode::Int::IntView xv(x);
        SingletonView x_singleton(xv);
        switch (r.mode()) {
        case RM_EQV:
            rel_re<SetView, SingletonView, RM_EQV>(home, s, rt, x_singleton, r.var());
            break;
        case RM_IMP:
            rel_re<SetView, SingletonView, RM_IMP>(home, s, rt, x_singleton, r.var());
            break;
        case RM_RIMP:
            rel_re<SetView, SingletonView, RM_RIMP>(home, s, rt, x_singleton, r.var());
            break;
        default:
            throw Gecode::Int::UnknownReifyMode("Set::rel");
        }
    }

    void
    rel(Home home, IntVar x, SetRelType rt, SetVar s, Reify r) {
        rel(home, s, swap(rt), x, r);
    }

} // namespace Gecode

// STATISTICS: set-post
