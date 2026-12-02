/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *     Vincent Barichard <Vincent.Barichard@univ-angers.fr>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2006
 *     Vincent Barichard, 2012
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

#ifdef GECODE_HAS_FLOAT_VARS

namespace Test::Branch {

    /// %Test brancher with distinct propagator
    class Float : public FloatTest {
    public:
        /// Create and register test
        Float(const std::string& s, const Gecode::FloatVal& d, int n, int nb_sols) : FloatTest(s, n, d, nb_sols) {}
        /// Post propagators on variables \a x
        void
        post(Gecode::Space& home, Gecode::FloatVarArray& x) override {
            for (int i = 0; i < x.size() - 1; i++)
                Gecode::rel(home, x[i], Gecode::FRT_LQ, x[i + 1]);
        }
    };

    namespace {
        Gecode::FloatVal d_dense(-2, 2);
        Gecode::FloatVal d_large(-2, 10);

        Float d_3("Dense::3", d_dense, 3, 10);
        Float d_5("Dense::5", d_dense, 5, 10);
        Float l_2("Large::2", d_large, 2, 10);
        Float l_3("Large::3", d_large, 3, 10);
    } // namespace

    /// Space with two unconstrained float variables over [-2, 2]
    class FloatSolutionSpace : public Gecode::Space {
    public:
        /// Variables
        Gecode::FloatVarArray x;
        /// Initialize
        FloatSolutionSpace() : x(*this, 2, -2.0, 2.0) {}
        /// Constructor for cloning \a s
        FloatSolutionSpace(FloatSolutionSpace& s) : Gecode::Space(s) {
            x.update(*this, s.x);
        }
        /// Copy space during cloning
        Gecode::Space*
        copy() override {
            return new FloatSolutionSpace(*this);
        }
    };

    /// Test that solution-guided selection finds the stored values first
    class FloatSolutionValue : public Base {
    public:
        /// Create and register test
        FloatSolutionValue() : Base("Float::Branch::Solution::Value") {}
        /// Run test
        bool
        run() override {
            using namespace Gecode;
            FloatSolutionSpace stored;
            rel(stored, stored.x[0], FRT_EQ, 1.5);
            rel(stored, stored.x[1], FRT_EQ, -1.0);
            (void)stored.status();
            FloatSolutionValues sv(2);
            sv.update(stored.x);

            // The fallback alone would split towards -2 first
            auto* root = new FloatSolutionSpace();
            branch(*root, root->x, FLOAT_VAR_NONE(), FLOAT_VAL_SOLUTION(sv, FLOAT_VAL_SPLIT_MIN()));
            DFS<FloatSolutionSpace> e(root);
            delete root;
            FloatSolutionSpace* s = e.next();
            const bool ok = (s != nullptr) && (s->x[0].min() <= 1.5) && (1.5 <= s->x[0].max()) &&
                            (s->x[1].min() <= -1.0) && (-1.0 <= s->x[1].max());
            delete s;
            return ok;
        }
    };

    FloatSolutionValue float_solution_value;

} // namespace Test::Branch

#endif

// STATISTICS: test-branch
