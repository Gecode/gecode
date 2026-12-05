/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2008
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

#ifdef GECODE_HAS_SET_VARS

namespace Test::Branch {

    /// %Test brancher
    class Set : public SetTest {
    public:
        /// Create and register test
        Set(TestTags tags, const std::string& s, const Gecode::IntSet& d, int n) : SetTest(tags, s, n, d) {}
        /// Post propagators on variables \a x
        void
        post(Gecode::Space& home, Gecode::SetVarArray& x) override {
            Gecode::SetVarArgs xx(x.size() - 1);
            for (int i = x.size() - 1; i--;)
                xx[i] = x[i];
            Gecode::rel(home, Gecode::SOT_DISJOINT_UNION, xx, x[x.size() - 1]);
        }
    };

    namespace {
        Gecode::IntSet d_dense(-2, 3);
        const int v_sparse[6] = {-100, -10, 0, 10, 100, 1000};
        Gecode::IntSet d_sparse(v_sparse, 6);

        Set d_3(TestTags::standard(), "Dense::3", d_dense, 3);
        Set s_3(TestTags::sweep(), "Sparse::3", d_sparse, 3);
    } // namespace

    /// Space with two unconstrained set variables over 0..3
    class SetSolutionSpace : public Gecode::Space {
    public:
        /// Variables
        Gecode::SetVarArray x;
        /// Initialize
        SetSolutionSpace() : x(*this, 2, Gecode::IntSet::empty, 0, 3) {}
        /// Constructor for cloning \a s
        SetSolutionSpace(SetSolutionSpace& s) : Gecode::Space(s) {
            x.update(*this, s.x);
        }
        /// Copy space during cloning
        Gecode::Space*
        copy() override {
            return new SetSolutionSpace(*this);
        }
    };

    /// Test that solution-guided selection finds the stored sets first
    class SetSolutionValue : public Base {
    public:
        /// Create and register test
        SetSolutionValue() : Base("Set::Branch::Solution::Value") {}
        /// Run test
        bool
        run() override {
            using namespace Gecode;
            SetSolutionSpace stored;
            dom(stored, stored.x[0], SRT_EQ, IntSet({1, 3}));
            dom(stored, stored.x[1], SRT_EQ, IntSet::empty);
            (void)stored.status();
            SetSolutionValues sv(2);
            sv.update(stored.x);

            // The fallback alone would include every element first
            auto* root = new SetSolutionSpace();
            branch(*root, root->x, SET_VAR_NONE(), SET_VAL_SOLUTION(sv, SET_VAL_MIN_INC()));
            DFS<SetSolutionSpace> e(root);
            delete root;
            SetSolutionSpace* s = e.next();
            const bool ok = (s != nullptr) && s->x[0].assigned() && s->x[1].assigned() && (s->x[0].glb_size() == 2) &&
                            s->x[0].contains(1) && s->x[0].contains(3) && (s->x[1].glb_size() == 0);
            delete s;
            return ok;
        }
    };

    SetSolutionValue set_solution_value;

} // namespace Test::Branch

#endif

// STATISTICS: test-branch
