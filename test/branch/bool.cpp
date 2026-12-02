/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2008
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

#include "test/branch.hh"

#include <gecode/search.hh>
#include <utility>

namespace Test::Branch {

    /// %Test brancher with distinct propagator
    class Bool : public BoolTest {
    public:
        /// Create and register test
        Bool(const std::string& s, int n) : BoolTest(s, n) {}
        /// Post propagators on variables \a x
        void
        post(Gecode::Space& home, Gecode::BoolVarArray& x) override {
            Gecode::rel(home, Gecode::BOT_OR, x, 1);
        }
    };

    Bool b_3("3", 3);
    Bool b_5("5", 5);
    Bool b_7("7", 7);

    /// Space for testing solution-guided Boolean value selection
    class BoolSolutionSpace : public Gecode::Space {
    public:
        /// Variables to branch on
        Gecode::BoolVarArray x;

        /// Initialize space branching with value selection \a vals
        BoolSolutionSpace(const Gecode::BoolValBranch& vals) : x(*this, 3, 0, 1) {
            Gecode::rel(*this, Gecode::BOT_OR, x, 1);
            Gecode::branch(*this, x, Gecode::BOOL_VAR_NONE(), vals);
        }

        /// Constructor for cloning
        BoolSolutionSpace(BoolSolutionSpace& s) : Gecode::Space(s) {
            x.update(*this, s.x);
        }

        /// Copy space during cloning
        Gecode::Space*
        copy() override {
            return new BoolSolutionSpace(*this);
        }

        /// Return the value of the first alternative of the next choice
        int
        first() {
            (void)status();
            const Gecode::Choice* ch = choice();
            int n = static_cast<const Gecode::PosValChoice<int>&>(*ch).val();
            delete ch;
            return n;
        }
    };

    /// Return the first solution found with value selection \a vals
    static BoolSolutionSpace*
    first_solution(const Gecode::BoolValBranch& vals) {
        BoolSolutionSpace* s = new BoolSolutionSpace(vals);
        Gecode::DFS<BoolSolutionSpace> e(s);
        delete s;
        return e.next();
    }

    /// Return supported Boolean fallback number \a i
    static Gecode::BoolValBranch
    bool_fallback(int i) {
        switch (i) {
        case 0:
            return Gecode::BOOL_VAL_MIN();
        case 1:
            return Gecode::BOOL_VAL_MAX();
        default:
            return Gecode::BOOL_VAL_RND(Gecode::Rnd(7U));
        }
    }

    /// Value function for testing rejected fallbacks
    static int
    bool_min_value(const Gecode::Space&, Gecode::BoolVar x, int) {
        return x.min();
    }

    /// Test choosing stored Boolean values, falling back, and errors
    class BoolSolution : public Base {
    public:
        /// Create and register test
        BoolSolution() : Base("Bool::Branch::Solution") {}

        /// Run test
        bool
        run() override {
            using namespace Gecode;
            // Stores 0, 0, 1
            IntSolutionValues sv(3);
            BoolSolutionSpace* s = first_solution(BOOL_VAL_MIN());
            sv.update(s->x);
            delete s;
            s = first_solution(BOOL_VAL_SOLUTION(sv, BOOL_VAL_MAX()));
            bool guided = (s->x[0].val() == 0) && (s->x[1].val() == 0) && (s->x[2].val() == 1);
            delete s;
            if (!guided)
                return false;

            IntSolutionValues empty(3);
            for (int i = 0; i < 3; i++) {
                BoolSolutionSpace g(BOOL_VAL_SOLUTION(empty, bool_fallback(i)));
                BoolSolutionSpace p(bool_fallback(i));
                if (g.first() != p.first())
                    return false;
            }

            try {
                (void)BOOL_VAL_SOLUTION(sv, BOOL_VAL(&bool_min_value));
                return false;
            } catch (UnsupportedFallback&) {
                // Expected
            }
            return true;
        }
    };

    BoolSolution bool_solution;

} // namespace Test::Branch

// STATISTICS: test-branch
