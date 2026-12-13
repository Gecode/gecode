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

#include <gecode/set/branch.hh>

namespace Gecode {

    namespace {

        /// Return \a vvp for \a vals, decoding solution-guided values first
        SetVarValPrint
        value_print(const SetValBranch& vals, SetVarValPrint vvp) {
            using namespace Set::Branch;
            if (!solution_guided(vals) || !vvp)
                return vvp;
            return [vvp = std::move(vvp)](const Space& home, const Brancher& b, unsigned int a, SetVar x, int i,
                                          const int& n, std::ostream& o) {
                const bool include = ((a == 0) == solution_includes_first(n));
                vvp(home, b, include ? 0U : 1U, x, i, solution_element(n), o);
            };
        }

    } // namespace

    void
    branch(Home home, const SetVarArgs& x, SetVarBranch vars, const SetValBranch& vals, SetBranchFilter bf,
           SetVarValPrint vvp) {
        using namespace Set;
        if (home.failed())
            return;
        vars.expand(home, x);
        ViewArray<SetView> xv(home, x);
        BranchSelectors<SetView, 1, int> s(home);
        s.vs[0] = Branch::view_selection(home, vars);
        s.vsc = Branch::value_selection_commit(home, vals);
        post_binary_brancher<SetView, 1, int>(home, xv, s.vs, s.vsc, vars.last_conflict(), std::move(bf),
                                              value_print(vals, std::move(vvp)));
        s.release();
    }

    void
    branch(Home home, const SetVarArgs& x, TieBreak<SetVarBranch> vars, const SetValBranch& vals, SetBranchFilter bf,
           SetVarValPrint vvp) {
        using namespace Set;
        if (home.failed())
            return;
        check_last_conflict_tie_break(vars, "Set::branch");
        vars.a.expand(home, x);
        if ((vars.a.select() == SetVarBranch::SEL_NONE) || (vars.a.select() == SetVarBranch::SEL_RND))
            vars.b = SET_VAR_NONE();
        vars.b.expand(home, x);
        if ((vars.b.select() == SetVarBranch::SEL_NONE) || (vars.b.select() == SetVarBranch::SEL_RND))
            vars.c = SET_VAR_NONE();
        vars.c.expand(home, x);
        if ((vars.c.select() == SetVarBranch::SEL_NONE) || (vars.c.select() == SetVarBranch::SEL_RND))
            vars.d = SET_VAR_NONE();
        vars.d.expand(home, x);
        if (vars.b.select() == SetVarBranch::SEL_NONE) {
            branch(home, x, std::move(vars.a), vals, std::move(bf), std::move(vvp));
        } else {
            ViewArray<SetView> xv(home, x);
            if (vars.c.select() == SetVarBranch::SEL_NONE) {
                BranchSelectors<SetView, 2, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                post_binary_brancher<SetView, 2, int>(home, xv, s.vs, s.vsc, vars.a.last_conflict(), std::move(bf),
                                                      value_print(vals, std::move(vvp)));
                s.release();
            } else if (vars.d.select() == SetVarBranch::SEL_NONE) {
                BranchSelectors<SetView, 3, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                post_binary_brancher<SetView, 3, int>(home, xv, s.vs, s.vsc, vars.a.last_conflict(), std::move(bf),
                                                      value_print(vals, std::move(vvp)));
                s.release();
            } else {
                BranchSelectors<SetView, 4, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                s.vs[3] = Branch::view_selection(home, vars.d);
                post_binary_brancher<SetView, 4, int>(home, xv, s.vs, s.vsc, vars.a.last_conflict(), std::move(bf),
                                                      value_print(vals, std::move(vvp)));
                s.release();
            }
        }
    }

    void
    branch(Home home, SetVar x, const SetValBranch& vals, SetVarValPrint vvp) {
        SetVarArgs xv(1);
        xv[0] = x;
        branch(home, xv, SET_VAR_NONE(), vals, nullptr, std::move(vvp));
    }

    void
    assign(Home home, const SetVarArgs& x, SetVarBranch vars, const SetAssign& vals, SetBranchFilter bf,
           SetVarValPrint vvp) {
        using namespace Set;
        if (home.failed())
            return;
        if (vars.last_conflict() > 0)
            throw UnsupportedLastConflict("Set::assign");
        vars.expand(home, x);
        ViewArray<SetView> xv(home, x);
        BranchSelectors<SetView, 1, int> s(home);
        s.vs[0] = Branch::view_selection(home, vars);
        s.vsc = Branch::value_selection_commit(home, vals);
        post_view_value_brancher<SetView, 1, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
        s.release();
    }

    void
    assign(Home home, const SetVarArgs& x, TieBreak<SetVarBranch> vars, const SetAssign& vals, SetBranchFilter bf,
           SetVarValPrint vvp) {
        using namespace Set;
        if (home.failed())
            return;
        if (vars.a.last_conflict() > 0)
            throw UnsupportedLastConflict("Set::assign");
        check_last_conflict_tie_break(vars, "Set::assign");
        vars.a.expand(home, x);
        if ((vars.a.select() == SetVarBranch::SEL_NONE) || (vars.a.select() == SetVarBranch::SEL_RND))
            vars.b = SET_VAR_NONE();
        vars.b.expand(home, x);
        if ((vars.b.select() == SetVarBranch::SEL_NONE) || (vars.b.select() == SetVarBranch::SEL_RND))
            vars.c = SET_VAR_NONE();
        vars.c.expand(home, x);
        if ((vars.c.select() == SetVarBranch::SEL_NONE) || (vars.c.select() == SetVarBranch::SEL_RND))
            vars.d = SET_VAR_NONE();
        vars.d.expand(home, x);
        if (vars.b.select() == SetVarBranch::SEL_NONE) {
            assign(home, x, std::move(vars.a), vals, std::move(bf), std::move(vvp));
        } else {
            ViewArray<SetView> xv(home, x);
            if (vars.c.select() == SetVarBranch::SEL_NONE) {
                BranchSelectors<SetView, 2, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                post_view_value_brancher<SetView, 2, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
                s.release();
            } else if (vars.d.select() == SetVarBranch::SEL_NONE) {
                BranchSelectors<SetView, 3, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                post_view_value_brancher<SetView, 3, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
                s.release();
            } else {
                BranchSelectors<SetView, 4, int> s(home);
                s.vsc = Branch::value_selection_commit(home, vals);
                s.vs[0] = Branch::view_selection(home, vars.a);
                s.vs[1] = Branch::view_selection(home, vars.b);
                s.vs[2] = Branch::view_selection(home, vars.c);
                s.vs[3] = Branch::view_selection(home, vars.d);
                post_view_value_brancher<SetView, 4, int, 1>(home, xv, s.vs, s.vsc, std::move(bf), std::move(vvp));
                s.release();
            }
        }
    }

    void
    assign(Home home, SetVar x, const SetAssign& vars, SetVarValPrint vvp) {
        SetVarArgs xv(1);
        xv[0] = x;
        assign(home, xv, SET_VAR_NONE(), vars, nullptr, std::move(vvp));
    }

} // namespace Gecode

// STATISTICS: set-post
