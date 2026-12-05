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

#include <gecode/float/branch.hh>

namespace Gecode {

    void
    branch(Home home, const FloatVarArgs& x, FloatVarBranch vars, const FloatValBranch& vals, FloatBranchFilter bf,
           FloatVarValPrint vvp) {
        using namespace Float;
        if (home.failed())
            return;
        vars.expand(home, x);
        ViewArray<FloatView> xv(home, x);
        ViewSel<FloatView>* vs[1] = {Branch::view_selection(home, vars)};
        post_binary_brancher<FloatView, 1, FloatNumBranch>(home, xv, vs, Branch::value_selection_commit(home, vals),
                                                           vars.last_conflict(), std::move(bf), std::move(vvp));
    }

    void
    branch(Home home, const FloatVarArgs& x, TieBreak<FloatVarBranch> vars, const FloatValBranch& vals,
           FloatBranchFilter bf, FloatVarValPrint vvp) {
        using namespace Float;
        if (home.failed())
            return;
        check_last_conflict_tie_break(vars, "Float::branch");
        vars.a.expand(home, x);
        if ((vars.a.select() == FloatVarBranch::SEL_NONE) || (vars.a.select() == FloatVarBranch::SEL_RND))
            vars.b = FLOAT_VAR_NONE();
        vars.b.expand(home, x);
        if ((vars.b.select() == FloatVarBranch::SEL_NONE) || (vars.b.select() == FloatVarBranch::SEL_RND))
            vars.c = FLOAT_VAR_NONE();
        vars.c.expand(home, x);
        if ((vars.c.select() == FloatVarBranch::SEL_NONE) || (vars.c.select() == FloatVarBranch::SEL_RND))
            vars.d = FLOAT_VAR_NONE();
        vars.d.expand(home, x);
        if (vars.b.select() == FloatVarBranch::SEL_NONE) {
            branch(home, x, std::move(vars.a), vals, std::move(bf), std::move(vvp));
        } else {
            ViewArray<FloatView> xv(home, x);
            ValSelCommitBase<FloatView, FloatNumBranch>* vsc = Branch::value_selection_commit(home, vals);
            if (vars.c.select() == FloatVarBranch::SEL_NONE) {
                ViewSel<FloatView>* vs[2] = {Branch::view_selection(home, vars.a),
                                             Branch::view_selection(home, vars.b)};
                post_binary_brancher<FloatView, 2, FloatNumBranch>(home, xv, vs, vsc, vars.a.last_conflict(),
                                                                   std::move(bf), std::move(vvp));
            } else if (vars.d.select() == FloatVarBranch::SEL_NONE) {
                ViewSel<FloatView>* vs[3] = {Branch::view_selection(home, vars.a), Branch::view_selection(home, vars.b),
                                             Branch::view_selection(home, vars.c)};
                post_binary_brancher<FloatView, 3, FloatNumBranch>(home, xv, vs, vsc, vars.a.last_conflict(),
                                                                   std::move(bf), std::move(vvp));
            } else {
                ViewSel<FloatView>* vs[4] = {Branch::view_selection(home, vars.a), Branch::view_selection(home, vars.b),
                                             Branch::view_selection(home, vars.c),
                                             Branch::view_selection(home, vars.d)};
                post_binary_brancher<FloatView, 4, FloatNumBranch>(home, xv, vs, vsc, vars.a.last_conflict(),
                                                                   std::move(bf), std::move(vvp));
            }
        }
    }

    void
    branch(Home home, FloatVar x, const FloatValBranch& vals, FloatVarValPrint vvp) {
        FloatVarArgs xv(1);
        xv[0] = x;
        branch(home, xv, FLOAT_VAR_NONE(), vals, nullptr, std::move(vvp));
    }

    void
    assign(Home home, const FloatVarArgs& x, FloatVarBranch vars, const FloatAssign& vals, FloatBranchFilter bf,
           FloatVarValPrint vvp) {
        using namespace Float;
        if (home.failed())
            return;
        if (vars.last_conflict() > 0)
            throw UnsupportedLastConflict("Float::assign");
        vars.expand(home, x);
        ViewArray<FloatView> xv(home, x);
        ViewSel<FloatView>* vs[1] = {Branch::view_selection(home, vars)};
        post_view_value_brancher<FloatView, 1, FloatNumBranch, 1>(
            home, xv, vs, Branch::value_selection_commit(home, vals), std::move(bf), std::move(vvp));
    }

    void
    assign(Home home, const FloatVarArgs& x, TieBreak<FloatVarBranch> vars, const FloatAssign& vals,
           FloatBranchFilter bf, FloatVarValPrint vvp) {
        using namespace Float;
        if (home.failed())
            return;
        if (vars.a.last_conflict() > 0)
            throw UnsupportedLastConflict("Float::assign");
        check_last_conflict_tie_break(vars, "Float::assign");
        vars.a.expand(home, x);
        if ((vars.a.select() == FloatVarBranch::SEL_NONE) || (vars.a.select() == FloatVarBranch::SEL_RND))
            vars.b = FLOAT_VAR_NONE();
        vars.b.expand(home, x);
        if ((vars.b.select() == FloatVarBranch::SEL_NONE) || (vars.b.select() == FloatVarBranch::SEL_RND))
            vars.c = FLOAT_VAR_NONE();
        vars.c.expand(home, x);
        if ((vars.c.select() == FloatVarBranch::SEL_NONE) || (vars.c.select() == FloatVarBranch::SEL_RND))
            vars.d = FLOAT_VAR_NONE();
        vars.d.expand(home, x);
        if (vars.b.select() == FloatVarBranch::SEL_NONE) {
            assign(home, x, std::move(vars.a), vals, std::move(bf), std::move(vvp));
        } else {
            ViewArray<FloatView> xv(home, x);
            ValSelCommitBase<FloatView, FloatNumBranch>* vsc = Branch::value_selection_commit(home, vals);
            if (vars.c.select() == FloatVarBranch::SEL_NONE) {
                ViewSel<FloatView>* vs[2] = {Branch::view_selection(home, vars.a),
                                             Branch::view_selection(home, vars.b)};
                post_view_value_brancher<FloatView, 2, FloatNumBranch, 1>(home, xv, vs, vsc, std::move(bf),
                                                                          std::move(vvp));
            } else if (vars.d.select() == FloatVarBranch::SEL_NONE) {
                ViewSel<FloatView>* vs[3] = {Branch::view_selection(home, vars.a), Branch::view_selection(home, vars.b),
                                             Branch::view_selection(home, vars.c)};
                post_view_value_brancher<FloatView, 3, FloatNumBranch, 1>(home, xv, vs, vsc, std::move(bf),
                                                                          std::move(vvp));
            } else {
                ViewSel<FloatView>* vs[4] = {Branch::view_selection(home, vars.a), Branch::view_selection(home, vars.b),
                                             Branch::view_selection(home, vars.c),
                                             Branch::view_selection(home, vars.d)};
                post_view_value_brancher<FloatView, 4, FloatNumBranch, 1>(home, xv, vs, vsc, std::move(bf),
                                                                          std::move(vvp));
            }
        }
    }

    void
    assign(Home home, FloatVar x, const FloatAssign& vals, FloatVarValPrint vvp) {
        FloatVarArgs xv(1);
        xv[0] = x;
        assign(home, xv, FLOAT_VAR_NONE(), vals, nullptr, std::move(vvp));
    }

} // namespace Gecode

// STATISTICS: float-post
