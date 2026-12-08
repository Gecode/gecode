/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2006
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment.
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
 */

#include <gecode/model/driver.hh>

#include <algorithm>
#include <memory>
#include <vector>

using namespace Gecode;

namespace {
    enum { BRANCH_NAIVE, BRANCH_SPECIFIC };

    class QueenArmiesOptions : public ModelSizeOptions {
    public:
        QueenArmiesOptions() : ModelSizeOptions("QueenArmies") {
            size(6);
            branching(BRANCH_SPECIFIC);
            branching(BRANCH_NAIVE, "naive");
            branching(BRANCH_SPECIFIC, "specific");
            solutions(0);
        }
    };

    int
    pos(int i, int j, int n) {
        return i * n + j;
    }

    /// The squares attacked by a queen at each position
    std::shared_ptr<const std::vector<IntSet>>
    attacks(int n) {
        auto result = std::make_shared<std::vector<IntSet>>(static_cast<std::size_t>(n * n));
        std::vector<int> attacked(static_cast<std::size_t>(std::max(n * n, 25)));
        int attacked_count = 0;
        for (int i = n; i--;)
            for (int j = n; j--;) {
                const int direction[][2] = {{0, 1}, {1, 1}, {1, 0}, {0, -1}, {-1, -1}, {-1, 0}, {1, -1}, {-1, 1}};
                attacked[attacked_count++] = pos(i, j, n);
                for (int k = 8; k--;)
                    for (int l = 0; l < n && 0 <= i + l * direction[k][0] && i + l * direction[k][0] < n &&
                                    0 <= j + l * direction[k][1] && j + l * direction[k][1] < n;
                         l++)
                        attacked[attacked_count++] = pos(i + l * direction[k][0], j + l * direction[k][1], n);
                (*result)[pos(i, j, n)] = IntSet(attacked.data(), attacked_count);
                attacked_count = 0;
            }
        return result;
    }

    /// Places white queens so that they maximise the amount of un-attacked
    /// squares that become attacked
    class QueenBranch : public Brancher {
    private:
        mutable int start;
        BoolVarArray white;
        BoolVarArray black;
        std::shared_ptr<const std::vector<IntSet>> attack;

        class Choice : public Gecode::Choice {
        public:
            int position;
            bool value;
            Choice(const Brancher& brancher, int position0, bool value0)
                : Gecode::Choice(brancher, 2), position(position0), value(value0) {}
            void
            archive(Archive& archive) const override {
                Gecode::Choice::archive(archive);
                archive << position << value;
            }
        };

        QueenBranch(Home home, const BoolVarArgs& white0, const BoolVarArgs& black0,
                    std::shared_ptr<const std::vector<IntSet>> attack0)
            : Brancher(home), start(0), white(home, white0), black(home, black0), attack(std::move(attack0)) {
            home.notice(*this, AP_DISPOSE);
        }
        QueenBranch(Space& home, QueenBranch& brancher)
            : Brancher(home, brancher), start(brancher.start), attack(brancher.attack) {
            white.update(home, brancher.white);
            black.update(home, brancher.black);
        }

    public:
        bool
        status(const Space&) const override {
            for (int i = start; i < white.size(); i++)
                if (!white[i].assigned()) {
                    start = i;
                    return true;
                }
            return false;
        }
        Gecode::Choice*
        choice(Space&) override {
            int maximum = -1, position = -1;
            for (int i = start; i < white.size(); i++) {
                if (white[i].assigned())
                    continue;
                int size = 0;
                for (IntSetValues attacked((*attack)[i]); attacked(); ++attacked)
                    if (!black[attacked.val()].assigned())
                        size++;
                if (size > maximum) {
                    maximum = size;
                    position = i;
                }
            }
            assert(position != -1);
            return new Choice(*this, position, true);
        }
        Choice*
        choice(const Space&, Archive& archive) override {
            int position, value;
            archive >> position >> value;
            return new Choice(*this, position, value != 0);
        }
        ExecStatus
        commit(Space& home, const Gecode::Choice& choice0, unsigned int alternative) override {
            const Choice& choice = down_cast<const Choice&>(choice0);
            const bool value = alternative == 0 ? choice.value : !choice.value;
            return me_failed(Int::BoolView(white[choice.position]).eq(home, value)) ? ES_FAILED : ES_OK;
        }
        void
        print(const Space&, const Gecode::Choice& choice0, unsigned int alternative,
              std::ostream& stream) const override {
            const Choice& choice = down_cast<const Choice&>(choice0);
            const bool value = alternative == 0 ? choice.value : !choice.value;
            stream << "w[" << choice.position << "] = " << value;
        }
        Actor*
        copy(Space& home) override {
            return new (home) QueenBranch(home, *this);
        }
        static void
        post(Home home, const BoolVarArgs& white, const BoolVarArgs& black,
             std::shared_ptr<const std::vector<IntSet>> attack) {
            (void)new (home) QueenBranch(home, white, black, std::move(attack));
        }
        size_t
        dispose(Space& home) override {
            home.ignore(*this, AP_DISPOSE);
            this->~QueenBranch();
            return sizeof(*this);
        }
    };
} // namespace

/**
 * \file
 * \brief %Example: Peaceable co-existing armies of queens
 *
 * The goal of this problem is to place as many white and black queens
 * on a chess-board without any two queens of different color
 * attacking each other. The number of  black queens should
 * be greater than or equal to the number of white queens.
 *
 * This model is based on the one presented in "Models and Symmetry
 * Breaking for 'Peaceable Armies of Queens'", by Barbara M. Smith, Karen
 * E. Petrie, and Ian P. Gent.
 *
 * The smart version uses a custom brancher implementing a heuristic
 * from the above paper, that helps speeding up the proof of
 * optimality.
 *
 * \ingroup Example
 */
static Model
queen_armies(const QueenArmiesOptions& opt) {
    const int n = opt.size(), count = n * n;
    const auto attack = attacks(n);
    Model model;
    auto unattacked = model.set_aux(IntSet::empty, IntSet(0, count));
    auto white = model.bool_vars(count);
    auto black = model.bool_vars(count);
    auto queens = model.int_var(0, count);

    for (int i = count; i--;) {
        const BoolRef white_at = white[i];
        const BoolRef black_at = black[i];
        const IntSet attacked = (*attack)[i];
        // A white queen allows no black queens on the squares it attacks
        rel(model, unattacked || attacked, eqv(white_at));
        clause(model, BOT_OR, {}, {white_at, black_at}, 1);
        // Every un-attacked square has a black queen
        rel(model, Model::SetExpr(IntSet(i, i)) <= unattacked, eqv(black_at));
    }

    linear(model, white, IRT_EQ, queens);
    linear(model, black, IRT_GQ, queens);
    auto unknowns = expr(model, cardinality(unattacked));
    rel(model, queens <= unknowns);
    linear(model, black, IRT_EQ, unknowns);

    if (opt.branching() == BRANCH_NAIVE) {
        branch(model, white, BOOL_VAR_NONE(), BOOL_VAL_MAX());
        branch(model, black, BOOL_VAR_NONE(), BOOL_VAL_MAX());
    } else {
        branch(model, "queen-armies specific branch", {{}, Model::BoolExprArgs(white) << black},
               ModelBrancherCallback([white, black, attack](ModelBrancherContext& context) {
                   QueenBranch::post(context.home(), context.var(white), context.var(black), attack);
               }));
        assign(model, black, BOOL_VAR_NONE(), BOOL_ASSIGN_MAX());
    }

    maximize(model, queens);
    output_callback(model, "queen-armies", {{queens}, Model::BoolExprArgs(white) << black},
                    [white, black, queens, n](ModelOutputContext& context) {
                        context.stream() << '\t';
                        for (int i = 0; i < n * n; i++) {
                            const BoolVar w = context.var(white[i]);
                            const BoolVar b = context.var(black[i]);
                            if (w.assigned() && w.val())
                                context.stream() << "W";
                            else if (b.assigned() && b.val())
                                context.stream() << "B";
                            else if (!w.assigned() && !b.assigned())
                                context.stream() << " ";
                            else
                                context.stream() << ".";
                            if ((i + 1) % n == 0)
                                context.stream() << '\n' << (i != n * n - 1 ? "\t" : "");
                        }
                        context.stream() << "Number of white queens: " << context.var(queens) << '\n' << '\n';
                    });
    return model;
}

int
main(int argc, char* argv[]) {
    QueenArmiesOptions opt;
    opt.parse(argc, argv);

    Model model = queen_armies(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
