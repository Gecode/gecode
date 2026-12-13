/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2012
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

#include <gecode/int/branch.hh>

namespace Gecode::Int::Branch { namespace {

    /// Whether \a vals tries all values (unsupported with last-conflict)
    bool
    all_values(const IntValBranch& vals) {
        return (vals.select() == IntValBranch::SEL_VALUES_MIN) || (vals.select() == IntValBranch::SEL_VALUES_MAX);
    }

}} // namespace Gecode::Int::Branch

namespace Gecode {

    void
    branch(Home home, const IntVarArgs& x, IntVarBranch vars, const IntValBranch& vals, IntBranchFilter bf,
           IntVarValPrint vvp) {
        using namespace Int;
        if (home.failed())
            return;
        if ((vars.last_conflict() > 0) && Branch::all_values(vals))
            throw UnsupportedLastConflict("Int::branch");
        vars.expand(home, x);
        ViewArray<IntView> xv(home, x);
        BranchSelectors<IntView, 1, int> s(home);
        s.vs[0] = Branch::view_selection(home, vars);
        switch (vals.select()) {
        case IntValBranch::SEL_VALUES_MIN:
            Branch::post_view_values_brancher<1, true>(home, xv, s.vs, std::move(bf), std::move(vvp));
            break;
        case IntValBranch::SEL_VALUES_MAX:
            Branch::post_view_values_brancher<1, false>(home, xv, s.vs, std::move(bf), std::move(vvp));
            break;
        default:
            s.vsc = Branch::value_selection_commit(home, vals);
            post_binary_brancher<IntView, 1, int>(home, xv, s.vs, s.vsc, vars.last_conflict(), std::move(bf),
                                                  std::move(vvp));
            break;
        }
        s.release();
    }

    void
    branch(Home home, const IntVarArgs& x, TieBreak<IntVarBranch> vars, const IntValBranch& vals, IntBranchFilter bf,
           IntVarValPrint vvp) {
        using namespace Int;
        if (home.failed())
            return;
        check_last_conflict_tie_break(vars, "Int::branch");
        if ((vars.a.last_conflict() > 0) && Branch::all_values(vals))
            throw UnsupportedLastConflict("Int::branch");
        vars.a.expand(home, x);
        if ((vars.a.select() == IntVarBranch::SEL_NONE) || (vars.a.select() == IntVarBranch::SEL_RND))
            vars.b = INT_VAR_NONE();
        vars.b.expand(home, x);
        if ((vars.b.select() == IntVarBranch::SEL_NONE) || (vars.b.select() == IntVarBranch::SEL_RND))
            vars.c = INT_VAR_NONE();
        vars.c.expand(home, x);
        if ((vars.c.select() == IntVarBranch::SEL_NONE) || (vars.c.select() == IntVarBranch::SEL_RND))
            vars.d = INT_VAR_NONE();
        vars.d.expand(home, x);
        if (vars.b.select() == IntVarBranch::SEL_NONE) {
            branch(home, x, std::move(vars.a), vals, std::move(bf), std::move(vvp));
        } else {
            ViewArray<IntView> xv(home, x);
            if (vars.c.select() == IntVarBranch::SEL_NONE) {
                BranchSelectors<IntView, 2, int> s(home);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                switch (vals.select()) {
                case IntValBranch::SEL_VALUES_MIN:
                    Branch::post_view_values_brancher<2, true>(home, xv, s.vs, std::move(bf), std::move(vvp));
                    break;
                case IntValBranch::SEL_VALUES_MAX:
                    Branch::post_view_values_brancher<2, false>(home, xv, s.vs, std::move(bf), std::move(vvp));
                    break;
                default:
                    s.vsc = Branch::value_selection_commit(home, vals);
                    post_binary_brancher<IntView, 2, int>(home, xv, s.vs, s.vsc, vars.a.last_conflict(), std::move(bf),
                                                          std::move(vvp));
                }
                s.release();
            } else if (vars.d.select() == IntVarBranch::SEL_NONE) {
                BranchSelectors<IntView, 3, int> s(home);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                switch (vals.select()) {
                case IntValBranch::SEL_VALUES_MIN:
                    Branch::post_view_values_brancher<3, true>(home, xv, s.vs, std::move(bf), std::move(vvp));
                    break;
                case IntValBranch::SEL_VALUES_MAX:
                    Branch::post_view_values_brancher<3, false>(home, xv, s.vs, std::move(bf), std::move(vvp));
                    break;
                default:
                    s.vsc = Branch::value_selection_commit(home, vals);
                    post_binary_brancher<IntView, 3, int>(home, xv, s.vs, s.vsc, vars.a.last_conflict(), std::move(bf),
                                                          std::move(vvp));
                }
                s.release();
            } else {
                BranchSelectors<IntView, 4, int> s(home);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                s.vs[3] = Branch::view_selection(home, vars.d);
                switch (vals.select()) {
                case IntValBranch::SEL_VALUES_MIN:
                    Branch::post_view_values_brancher<4, true>(home, xv, s.vs, std::move(bf), std::move(vvp));
                    break;
                case IntValBranch::SEL_VALUES_MAX:
                    Branch::post_view_values_brancher<4, false>(home, xv, s.vs, std::move(bf), std::move(vvp));
                    break;
                default:
                    s.vsc = Branch::value_selection_commit(home, vals);
                    post_binary_brancher<IntView, 4, int>(home, xv, s.vs, s.vsc, vars.a.last_conflict(), std::move(bf),
                                                          std::move(vvp));
                }
                s.release();
            }
        }
    }

    void
    branch(Home home, IntVar x, const IntValBranch& vals, IntVarValPrint vvp) {
        IntVarArgs xv(1);
        xv[0] = x;
        branch(home, xv, INT_VAR_NONE(), vals, nullptr, std::move(vvp));
    }

    void
    assign(Home home, const IntVarArgs& x, IntVarBranch vars, const IntAssign& vals, IntBranchFilter bf,
           IntVarValPrint vvp) {
        using namespace Int;
        if (home.failed())
            return;
        if (vars.last_conflict() > 0)
            throw UnsupportedLastConflict("Int::assign");
        vars.expand(home, x);
        ViewArray<IntView> xv(home, x);
        BranchSelectors<IntView, 1, int> s(home);
        s.vs[0] = Branch::view_selection(home, vars);
        s.vsc = Branch::value_selection_commit(home, vals);
        post_view_value_brancher<IntView, 1, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
        s.release();
    }

    void
    assign(Home home, const IntVarArgs& x, TieBreak<IntVarBranch> vars, const IntAssign& vals, IntBranchFilter bf,
           IntVarValPrint vvp) {
        using namespace Int;
        if (home.failed())
            return;
        if (vars.a.last_conflict() > 0)
            throw UnsupportedLastConflict("Int::assign");
        check_last_conflict_tie_break(vars, "Int::assign");
        vars.a.expand(home, x);
        if ((vars.a.select() == IntVarBranch::SEL_NONE) || (vars.a.select() == IntVarBranch::SEL_RND))
            vars.b = INT_VAR_NONE();
        vars.b.expand(home, x);
        if ((vars.b.select() == IntVarBranch::SEL_NONE) || (vars.b.select() == IntVarBranch::SEL_RND))
            vars.c = INT_VAR_NONE();
        vars.c.expand(home, x);
        if ((vars.c.select() == IntVarBranch::SEL_NONE) || (vars.c.select() == IntVarBranch::SEL_RND))
            vars.d = INT_VAR_NONE();
        vars.d.expand(home, x);
        if (vars.b.select() == IntVarBranch::SEL_NONE) {
            assign(home, x, std::move(vars.a), vals, std::move(bf), std::move(vvp));
        } else {
            ViewArray<IntView> xv(home, x);
            if (vars.c.select() == IntVarBranch::SEL_NONE) {
                BranchSelectors<IntView, 2, int> s(home);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vsc = Branch::value_selection_commit(home, vals);
                post_view_value_brancher<IntView, 2, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
                s.release();
            } else if (vars.d.select() == IntVarBranch::SEL_NONE) {
                BranchSelectors<IntView, 3, int> s(home);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                s.vsc = Branch::value_selection_commit(home, vals);
                post_view_value_brancher<IntView, 3, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
                s.release();
            } else {
                BranchSelectors<IntView, 4, int> s(home);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                s.vs[3] = Branch::view_selection(home, vars.d);
                s.vsc = Branch::value_selection_commit(home, vals);
                post_view_value_brancher<IntView, 4, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
                s.release();
            }
        }
    }

    void
    assign(Home home, IntVar x, const IntAssign& ia, IntVarValPrint vvp) {
        IntVarArgs xv(1);
        xv[0] = x;
        assign(home, xv, INT_VAR_NONE(), ia, nullptr, std::move(vvp));
    }

    void
    branch(Home home, const BoolVarArgs& x, BoolVarBranch vars, const BoolValBranch& vals, BoolBranchFilter bf,
           BoolVarValPrint vvp) {
        using namespace Int;
        if (home.failed())
            return;
        vars.expand(home, x);
        ViewArray<BoolView> xv(home, x);
        BranchSelectors<BoolView, 1, int> s(home);
        s.vs[0] = Branch::view_selection(home, vars);
        s.vsc = Branch::value_selection_commit(home, vals);
        post_binary_brancher<BoolView, 1, int>(home, xv, s.vs, s.vsc, vars.last_conflict(), std::move(bf),
                                               std::move(vvp));
        s.release();
    }

    void
    branch(Home home, const BoolVarArgs& x, TieBreak<BoolVarBranch> vars, const BoolValBranch& vals,
           BoolBranchFilter bf, BoolVarValPrint vvp) {
        using namespace Int;
        if (home.failed())
            return;
        check_last_conflict_tie_break(vars, "Int::branch");
        vars.a.expand(home, x);
        if ((vars.a.select() == BoolVarBranch::SEL_NONE) || (vars.a.select() == BoolVarBranch::SEL_RND))
            vars.b = BOOL_VAR_NONE();
        vars.b.expand(home, x);
        if ((vars.b.select() == BoolVarBranch::SEL_NONE) || (vars.b.select() == BoolVarBranch::SEL_RND))
            vars.c = BOOL_VAR_NONE();
        vars.c.expand(home, x);
        if ((vars.c.select() == BoolVarBranch::SEL_NONE) || (vars.c.select() == BoolVarBranch::SEL_RND))
            vars.d = BOOL_VAR_NONE();
        vars.d.expand(home, x);
        if (vars.b.select() == BoolVarBranch::SEL_NONE) {
            branch(home, x, std::move(vars.a), vals, std::move(bf), std::move(vvp));
        } else {
            ViewArray<BoolView> xv(home, x);
            if (vars.c.select() == BoolVarBranch::SEL_NONE) {
                BranchSelectors<BoolView, 2, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                post_binary_brancher<BoolView, 2, int>(home, xv, s.vs, s.vsc, vars.a.last_conflict(), std::move(bf),
                                                       std::move(vvp));
                s.release();
            } else if (vars.d.select() == BoolVarBranch::SEL_NONE) {
                BranchSelectors<BoolView, 3, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                post_binary_brancher<BoolView, 3, int>(home, xv, s.vs, s.vsc, vars.a.last_conflict(), std::move(bf),
                                                       std::move(vvp));
                s.release();
            } else {
                BranchSelectors<BoolView, 4, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                s.vs[3] = Branch::view_selection(home, vars.d);
                post_binary_brancher<BoolView, 4, int>(home, xv, s.vs, s.vsc, vars.a.last_conflict(), std::move(bf),
                                                       std::move(vvp));
                s.release();
            }
        }
    }

    void
    branch(Home home, BoolVar x, const BoolValBranch& vals, BoolVarValPrint vvp) {
        BoolVarArgs xv(1);
        xv[0] = x;
        branch(home, xv, BOOL_VAR_NONE(), vals, nullptr, std::move(vvp));
    }

    void
    assign(Home home, const BoolVarArgs& x, BoolVarBranch vars, const BoolAssign& vals, BoolBranchFilter bf,
           BoolVarValPrint vvp) {
        using namespace Int;
        if (home.failed())
            return;
        if (vars.last_conflict() > 0)
            throw UnsupportedLastConflict("Int::assign");
        vars.expand(home, x);
        ViewArray<BoolView> xv(home, x);
        BranchSelectors<BoolView, 1, int> s(home);
        s.vs[0] = Branch::view_selection(home, vars);
        s.vsc = Branch::value_selection_commit(home, vals);
        post_view_value_brancher<BoolView, 1, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
        s.release();
    }

    void
    assign(Home home, const BoolVarArgs& x, TieBreak<BoolVarBranch> vars, const BoolAssign& vals, BoolBranchFilter bf,
           BoolVarValPrint vvp) {
        using namespace Int;
        if (home.failed())
            return;
        if (vars.a.last_conflict() > 0)
            throw UnsupportedLastConflict("Int::assign");
        check_last_conflict_tie_break(vars, "Int::assign");
        vars.a.expand(home, x);
        if ((vars.a.select() == BoolVarBranch::SEL_NONE) || (vars.a.select() == BoolVarBranch::SEL_RND))
            vars.b = BOOL_VAR_NONE();
        vars.b.expand(home, x);
        if ((vars.b.select() == BoolVarBranch::SEL_NONE) || (vars.b.select() == BoolVarBranch::SEL_RND))
            vars.c = BOOL_VAR_NONE();
        vars.c.expand(home, x);
        if ((vars.c.select() == BoolVarBranch::SEL_NONE) || (vars.c.select() == BoolVarBranch::SEL_RND))
            vars.d = BOOL_VAR_NONE();
        vars.d.expand(home, x);
        if (vars.b.select() == BoolVarBranch::SEL_NONE) {
            assign(home, x, std::move(vars.a), vals, std::move(bf), std::move(vvp));
        } else {
            ViewArray<BoolView> xv(home, x);
            if (vars.c.select() == BoolVarBranch::SEL_NONE) {
                BranchSelectors<BoolView, 2, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                post_view_value_brancher<BoolView, 2, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
                s.release();
            } else if (vars.d.select() == BoolVarBranch::SEL_NONE) {
                BranchSelectors<BoolView, 3, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                post_view_value_brancher<BoolView, 3, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
                s.release();
            } else {
                BranchSelectors<BoolView, 4, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                s.vs[3] = Branch::view_selection(home, vars.d);
                post_view_value_brancher<BoolView, 4, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
                s.release();
            }
        }
    }

    void
    assign(Home home, BoolVar x, const BoolAssign& ba, BoolVarValPrint vvp) {
        BoolVarArgs xv(1);
        xv[0] = x;
        assign(home, xv, BOOL_VAR_NONE(), ba, nullptr, std::move(vvp));
    }

    void
    branch(Home home, OpenIntVarList list) {
        branch(home, list, INT_VAR_NONE(), INT_VAL_MIN());
    }

    void
    branch(Home home, OpenBoolVarList list) {
        branch(home, list, BOOL_VAR_NONE(), BOOL_VAL_MIN());
    }

    void
    branch(Home home, OpenIntVarList list, IntVarBranch vars, const IntValBranch& vals, IntBranchFilter bf,
           IntVarValPrint vvp) {
        branch(home, list, TieBreak<IntVarBranch>(std::move(vars)), vals, std::move(bf), std::move(vvp));
    }

    void
    branch(Home home, OpenIntVarList list, const TieBreak<IntVarBranch>& vars, const IntValBranch& vals,
           IntBranchFilter bf, IntVarValPrint vvp) {
        GECODE_POST;
        Int::Branch::post_open_brancher<Int::IntView>(home, OpenViewList<Int::IntView>(list), vars, vals, std::move(bf),
                                                      std::move(vvp));
    }

    void
    branch(Home home, OpenBoolVarList list, BoolVarBranch vars, const BoolValBranch& vals, BoolBranchFilter bf,
           BoolVarValPrint vvp) {
        branch(home, list, TieBreak<BoolVarBranch>(std::move(vars)), vals, std::move(bf), std::move(vvp));
    }

    void
    branch(Home home, OpenBoolVarList list, const TieBreak<BoolVarBranch>& vars, const BoolValBranch& vals,
           BoolBranchFilter bf, BoolVarValPrint vvp) {
        GECODE_POST;
        Int::Branch::post_open_brancher<Int::BoolView>(home, OpenViewList<Int::BoolView>(list), vars, vals,
                                                       std::move(bf), std::move(vvp));
    }

#ifdef GECODE_HAS_CBS

    void
    cbs_branch(Home home, const IntVarArgs& x) {
        using namespace Int;
        if (home.failed())
            return;
        ViewArray<IntView> y(home, x);
        Branch::CBSBrancher<IntView>::post(home, y);
    }

    void
    cbs_branch(Home home, const BoolVarArgs& x) {
        using namespace Int;
        if (home.failed())
            return;
        ViewArray<BoolView> y(home, x);
        Branch::CBSBrancher<BoolView>::post(home, y);
    }

#endif

} // namespace Gecode

// STATISTICS: int-post
