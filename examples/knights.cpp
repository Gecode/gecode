/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2008
 *     Christian Schulte, 2001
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

#include <gecode/model/driver.hh>

#include <vector>

using namespace Gecode;

/** \brief Custom brancher for knight's tours using Warnsdorff's rule
 *
 * This class implements Warnsdorff's rule for finding knight's
 * tours. The next position is chosen by taking the jump that
 * minimizes the number of alternatives in the next step.
 *
 * \relates Knights
 */
class Warnsdorff : public Brancher {
protected:
    /// Views of the brancher
    ViewArray<Int::IntView> x;
    /// Next variable to branch on
    mutable int start;
    /// %Choice
    class Choice : public Gecode::Choice {
    public:
        /// Position of variable
        int pos;
        /// Value of variable
        int val;
        /** Initialize choice for brancher \a b, position \a pos0,
         *  and value \a val0.
         */
        Choice(const Brancher& b, int pos0, int val0) : Gecode::Choice(b, 2), pos(pos0), val(val0) {}
        /// Archive into \a e
        void
        archive(Archive& e) const override {
            Gecode::Choice::archive(e);
            e << pos << val;
        }
    };

    /// Construct brancher
    Warnsdorff(Home home, ViewArray<Int::IntView>& xv) : Brancher(home), x(xv), start(0) {}
    /// Copy constructor
    Warnsdorff(Space& home, Warnsdorff& b) : Brancher(home, b), start(b.start) {
        x.update(home, b.x);
    }

public:
    /// Check status of brancher, return true if alternatives left
    bool
    status(const Space&) const override {
        // A path to follow can be at most x.size() long
        for (int n = x.size(); n--;) {
            if (!x[start].assigned())
                return true;
            // Follow path of assigned variables
            start = x[start].val();
        }
        return false;
    }
    /// Return choice
    Gecode::Choice*
    choice(Space&) override {
        Int::ViewValues<Int::IntView> iv(x[start]);
        int n = iv.val();
        unsigned int min = x[n].size();
        ++iv;
        // Choose the value with the fewest neighbors
        while (iv()) {
            if (x[iv.val()].size() < min) {
                n = iv.val();
                min = x[n].size();
            }
            ++iv;
        }
        return new Choice(*this, start, n);
    }
    /// Return choice
    Choice*
    choice(const Space&, Archive& e) override {
        int pos, val;
        e >> pos >> val;
        return new Choice(*this, pos, val);
    }
    /// Perform commit for choice \a _c and alternative \a a
    ExecStatus
    commit(Space& home, const Gecode::Choice& _c, unsigned int a) override {
        const Choice& c = down_cast<const Choice&>(_c);
        if (a == 0)
            return me_failed(x[c.pos].eq(home, c.val)) ? ES_FAILED : ES_OK;
        return me_failed(x[c.pos].nq(home, c.val)) ? ES_FAILED : ES_OK;
    }
    /// Print explanation
    void
    print(const Space&, const Gecode::Choice& _c, unsigned int a, std::ostream& o) const override {
        const Choice& c = down_cast<const Choice&>(_c);
        o << "x[" << c.pos << "] " << ((a == 0) ? "=" : "!=") << " " << c.val;
    }
    /// Copy brancher
    Actor*
    copy(Space& home) override {
        return new (home) Warnsdorff(home, *this);
    }
    /// Post brancher
    static void
    post(Home home, const IntVarArgs& x) {
        ViewArray<Int::IntView> xv(home, x);
        (void)new (home) Warnsdorff(home, xv);
    }
    /// Delete brancher and return its size
    size_t
    dispose(Space&) override {
        return sizeof(*this);
    }
};

namespace {
    enum { PROP_REIFIED, PROP_CIRCUIT };
    enum { BRANCH_NAIVE, BRANCH_WARNSDORFF };

    int
    field(int n, int x, int y) {
        return x + y * n;
    }

    IntSet
    neighbors(int n, int i) {
        static const int moves[8][2] = {{-2, -1}, {-2, 1}, {-1, -2}, {-1, 2}, {1, -2}, {1, 2}, {2, -1}, {2, 1}};
        int nbs[8];
        int count = 0;
        const int x = i % n, y = i / n;
        for (const auto& move : moves) {
            const int nx = x + move[0], ny = y + move[1];
            if ((nx >= 0) && (nx < n) && (ny >= 0) && (ny < n))
                nbs[count++] = field(n, nx, ny);
        }
        return IntSet(nbs, count);
    }

    /**
     * \file
     * \brief %Example: n-Knight's tour
     *
     * Fill an n times n chess board with knight's moves such that
     * the knight does a full tour (last move reaches first move
     * again). The reified formulation is due to Gert Smolka; the other
     * model uses circuit.
     *
     * \ingroup Example
     */
    Model
    knights_model(const ModelSizeOptions& opt) {
        const int n = opt.size(), nn = n * n;
        Model model;
        auto succ = model.int_vars(nn, 0, nn - 1);

        if (opt.propagation() == PROP_REIFIED) {
            auto jump = model.int_vars(nn, 0, nn - 1);
            auto pred = model.int_vars(nn, 0, nn - 1);

            rel(model, jump[field(n, 0, 0)] == 0);
            rel(model, jump[field(n, 1, 2)] == 1);
            distinct(model, jump, opt.ipl());
            channel(model, succ, pred, opt.ipl());

            for (int f = 0; f < nn; f++) {
                const IntSet ds = neighbors(n, f);
                for (IntSetValues i(ds); i(); ++i) {
                    auto next = model.bool_var();
                    auto wrap = model.bool_var();
                    auto edge = model.bool_var();
                    rel(model, jump[i.val()] - jump[f] == 1, eqv(next));
                    rel(model, jump[i.val()] - jump[f] == 1 - nn, eqv(wrap));
                    rel(model, next, BOT_XOR, wrap, edge);
                    rel(model, succ[f] == i.val(), eqv(edge));
                }
                dom(model, pred[f], ds);
                dom(model, succ[f], ds);
                rel(model, succ[f] != pred[f]);
            }
        } else {
            rel(model, succ[0] == field(n, 1, 2));
            circuit(model, succ, opt.ipl());
            for (int f = 0; f < nn; f++)
                dom(model, succ[f], neighbors(n, f));
        }

        if (opt.branching() == BRANCH_NAIVE) {
            branch(model, succ, INT_VAR_NONE(), INT_VAL_MIN());
        } else {
            branch(model, "warnsdorff", {succ},
                   [](ModelBrancherContext& context) { Warnsdorff::post(context.home(), context.int_vars()); });
        }

        output_callback(model, "knights", {succ}, [succ, n](ModelOutputContext& context) {
            std::vector<int> jump(static_cast<std::size_t>(n * n));
            int j = 0;
            for (int i = 0; i < n * n; i++) {
                jump[j] = i;
                j = context.var(succ[j]).min();
            }
            context.stream() << "\t";
            for (int i = 0; i < n; i++) {
                for (int j0 = 0; j0 < n; j0++) {
                    context.stream().width(3);
                    context.stream() << jump[field(n, i, j0)] << " ";
                }
                context.stream() << '\n' << "\t";
            }
            context.stream() << '\n';
        });
        return model;
    }
} // namespace

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("Knights");
    opt.iterations(100);
    opt.size(8);
    opt.propagation(PROP_CIRCUIT);
    opt.propagation(PROP_REIFIED, "reified");
    opt.propagation(PROP_CIRCUIT, "circuit");
    opt.branching(BRANCH_NAIVE);
    opt.branching(BRANCH_NAIVE, "naive");
    opt.branching(BRANCH_WARNSDORFF, "warnsdorff");
    opt.parse(argc, argv);
    Model model = knights_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
