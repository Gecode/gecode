/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2006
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

#include <gecode/int/branch.hh>
#include <gecode/search.hh>

#include <algorithm>
#include <initializer_list>
#include <memory>
#include <vector>

namespace Test::Branch {

    /// Space for testing filtered random tie selection
    class FilteredRndTiesSpace : public Gecode::Space {
    public:
        /// Variables to branch on
        Gecode::IntVarArray x;

        /// Initialize space
        FilteredRndTiesSpace(const Gecode::Rnd& r) : x(*this, 4, 0, 1) {
            Gecode::IntVarArgs xa(x);
            Gecode::ViewArray<Gecode::Int::IntView> xv(*this, xa);
            Gecode::ViewSel<Gecode::Int::IntView>* vs[2] = {
                Gecode::Int::Branch::view_selection(*this, Gecode::INT_VAR_RND(r)),
                Gecode::Int::Branch::view_selection(*this, Gecode::INT_VAR_SIZE_MIN())};
            // Post directly so the random selector remains first in the tie chain.
            Gecode::post_view_value_brancher<Gecode::Int::IntView, 2, int, 2>(
                *this, xv, vs, Gecode::Int::Branch::value_selection_commit(*this, Gecode::INT_VAL_MIN()),
                [](const Gecode::Space&, Gecode::IntVar, int i) { return (i == 0) || (i == 2); }, nullptr);
        }

        /// Constructor for cloning
        FilteredRndTiesSpace(FilteredRndTiesSpace& s) : Gecode::Space(s) {
            x.update(*this, s.x);
        }

        /// Copy space during cloning
        Gecode::Space*
        copy() override {
            return new FilteredRndTiesSpace(*this);
        }
    };

    /// Test filtered random tie selection with accepted and rejected views
    class FilteredRndTies : public Base {
    public:
        /// Create and register test
        FilteredRndTies() : Base("Int::Branch::FilteredRndTies") {}

        /// Run test
        bool
        run() override {
            bool selected[2] = {false, false};

            for (unsigned int seed = 1; seed <= 16; seed++) {
                FilteredRndTiesSpace* probe = new FilteredRndTiesSpace(Gecode::Rnd(seed));
                if (probe->status() != Gecode::SS_BRANCH) {
                    delete probe;
                    return false;
                }
                const Gecode::Choice* c = probe->choice();
                const Gecode::PosChoice& pc = static_cast<const Gecode::PosChoice&>(*c);
                const int p = pc.pos().pos;
                delete c;
                delete probe;
                if ((p != 0) && (p != 2))
                    return false;
                selected[p == 2] = true;

                FilteredRndTiesSpace* root = new FilteredRndTiesSpace(Gecode::Rnd(seed));
                Gecode::Search::Options o;
                o.c_d = 2;
                o.a_d = 1;
                Gecode::DFS<FilteredRndTiesSpace> e(root, o);
                delete root;

                int n = 0;
                while (Gecode::Space* s = e.next()) {
                    FilteredRndTiesSpace* solution = static_cast<FilteredRndTiesSpace*>(s);
                    if (solution->x[1].assigned() || solution->x[3].assigned()) {
                        delete solution;
                        return false;
                    }
                    delete solution;
                    n++;
                }
                if (n != 4)
                    return false;
            }

            return selected[0] && selected[1];
        }
    };

    FilteredRndTies filtered_rnd_ties;

#ifdef GECODE_HAS_CBS
    /// Independent permutations leave one CBS cache entry after another expires
    class CBSSpace : public Gecode::Space {
    public:
        Gecode::IntVarArray x;
        CBSSpace(bool local) : x(*this, 8, 0, 3) {
            if (local) {
                NoGPI suppress(*this);
                post();
            } else {
                post();
            }
            Gecode::cbs_branch(*this, x);
        }
        void
        post() {
            using namespace Gecode;
            distinct(*this, IntVarArgs() << x[0] << x[1] << x[2] << x[3], IPL_VAL);
            distinct(*this, IntVarArgs() << x[4] << x[5] << x[6] << x[7], IPL_VAL);
        }
        CBSSpace(CBSSpace& s) : Space(s) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new CBSSpace(*this);
        }
    };

    /// Cache removal must preserve choices from surviving propagators
    class CBS : public Base {
    public:
        CBS() : Base("Int::Branch::CBS", TestTags::check()) {}
        bool
        run() override {
            using namespace Gecode;
            for (bool local : {false, true}) {
                CBSSpace root(local);
                Search::Options o;
                o.c_d = 2;
                o.a_d = 1;
                DFS<CBSSpace> engine(&root, o);
                int n = 0;
                while (std::unique_ptr<CBSSpace> s{engine.next()}) {
                    for (auto& var : s->x)
                        if (!var.assigned())
                            return false;
                    n++;
                }
                if (n != 24 * 24)
                    return false;
            }
            return true;
        }
    };

    CBS cbs;
#endif

    /// Whether a choice reports its first alternative as failed
    enum class Report {
        None,  ///< Report nothing
        Failed ///< Report the first alternative as failed
    };

    /// Space for testing last-conflict variable selection
    class LastConflictSpace : public Gecode::Space {
    public:
        /// Variables to branch on
        Gecode::IntVarArray x;

        /// Initialize space with conflict-set size 2 over INT_VAR_NONE
        LastConflictSpace() : x(*this, 4, 0, 1) {
            Gecode::branch(*this, x, Gecode::INT_VAR_LAST_CONFLICT(2, Gecode::INT_VAR_NONE()), Gecode::INT_VAL_MIN());
        }

        /// Constructor for cloning
        LastConflictSpace(LastConflictSpace& s) : Gecode::Space(s) {
            x.update(*this, s.x);
        }

        /// Copy space during cloning
        Gecode::Space*
        copy() override {
            return new LastConflictSpace(*this);
        }

        /// Return the position of choice \a c
        static int
        position(const Gecode::Choice& c) {
            return static_cast<const Gecode::PosValChoice<int>&>(c).pos().pos;
        }

        /// Return the choice of a clone with the variables at \a fixed assigned
        const Gecode::Choice*
        choice_with(std::initializer_list<int> fixed) const {
            std::unique_ptr<LastConflictSpace> c(clone());
            for (int i : fixed)
                Gecode::rel(*c, c->x[i], Gecode::IRT_EQ, 0);
            (void)c->status();
            return c->choice();
        }

        /// Return position chosen with \a fixed assigned, reporting as \a r
        int
        choose(std::initializer_list<int> fixed, Report r = Report::None) const {
            std::unique_ptr<const Gecode::Choice> c(choice_with(fixed));
            if (r == Report::Failed)
                c->alternative_failed(0U);
            return position(*c);
        }
    };

    /// Test selection and errors of last-conflict variable selection
    class LastConflictSelect : public Base {
    public:
        /// Create and register test
        LastConflictSelect() : Base("Int::Branch::LastConflict::Select", TestTags::check()) {}

        /// Run test
        bool
        run() override {
            using namespace Gecode;
            const Report failed = Report::Failed;
            LastConflictSpace s;
            (void)s.status();
            // Choices without a reported failure must not enter the set
            bool ok = (s.choose({}) == 0) &&
                      // Set: 2, then 3 2
                      (s.choose({0, 1}, failed) == 2) && (s.choose({0, 1, 2}, failed) == 3) && (s.choose({}) == 3) &&
                      (s.choose({3}) == 2) &&
                      // Set: 0 3, so 2 is evicted
                      (s.choose({2, 3}, failed) == 0) && (s.choose({}) == 0) && (s.choose({0}) == 3) &&
                      (s.choose({0, 3}) == 1) &&
                      // Set: 3 0
                      (s.choose({0}, failed) == 3) && (s.choose({}) == 3);
            if (!ok)
                return false;

            // A choice restored from an archive keeps its position
            std::unique_ptr<const Choice> original(s.choice_with({}));
            Archive a;
            original->archive(a);
            // Set: 0 3
            if (s.choose({3}, failed) != 0)
                return false;
            std::unique_ptr<const Choice> restored(s.choice(a));
            if ((LastConflictSpace::position(*restored) != 3) || (s.choose({}) != 0))
                return false;

            try {
                (void)INT_VAR_LAST_CONFLICT(0, INT_VAR_NONE());
                return false;
            } catch (IllegalConflictSetSize&) {
                // Expected
            }
            try {
                (void)BOOL_VAR_LAST_CONFLICT(0, BOOL_VAR_NONE());
                return false;
            } catch (IllegalConflictSetSize&) {
                // Expected
            }
            const IntVarBranch lc = INT_VAR_LAST_CONFLICT(1, INT_VAR_NONE());
            LastConflictSpace t;
            try {
                branch(t, t.x, lc, INT_VALUES_MIN());
                return false;
            } catch (UnsupportedLastConflict&) {
                // Expected
            }
            try {
                branch(t, t.x, tiebreak(INT_VAR_SIZE_MIN(), lc), INT_VAL_MIN());
                return false;
            } catch (UnsupportedLastConflict&) {
                // Expected
            }
            try {
                assign(t, t.x, lc, INT_ASSIGN_MIN());
                return false;
            } catch (UnsupportedLastConflict&) {
                // Expected
            }
            try {
                Symmetries syms;
                syms << variable_symmetry(t.x);
                branch(t, t.x, lc, INT_VAL_MIN(), syms);
                return false;
            } catch (UnsupportedLastConflict&) {
                // Expected
            }
            try {
                OpenIntVarList o(t, IntSet(0, 1), 2);
                branch(t, o, lc, INT_VAL_MIN());
                return false;
            } catch (UnsupportedLastConflict&) {
                // Expected
            }
            return true;
        }
    };

    LastConflictSelect last_conflict_select;

    /// Queens problem branching with a given variable selection
    class LastConflictQueens : public Gecode::Space {
    public:
        /// Queen positions
        Gecode::IntVarArray q;

        /// Initialize \a n queens branching with variable selection \a vars
        LastConflictQueens(int n, const Gecode::IntVarBranch& vars) : q(*this, n, 0, n - 1) {
            using namespace Gecode;
            distinct(*this, q);
            distinct(*this, IntArgs::create(n, 0, 1), q);
            distinct(*this, IntArgs::create(n, 0, -1), q);
            branch(*this, q, vars, INT_VAL_MIN());
        }

        /// Constructor for cloning
        LastConflictQueens(LastConflictQueens& s) : Gecode::Space(s) {
            q.update(*this, s.q);
        }

        /// Copy space during cloning
        Gecode::Space*
        copy() override {
            return new LastConflictQueens(*this);
        }
    };

    /// Solutions and statistics of a queens search
    class LastConflictRun {
    public:
        /// Solutions in the order found
        std::vector<std::vector<int>> solutions;
        /// Statistics of the engine
        Gecode::Search::Statistics statistics;

        /// Run engine \a E with options \a o on \a n queens branching with \a vars
        template <template <class> class E>
        static LastConflictRun
        search(int n, const Gecode::IntVarBranch& vars, const Gecode::Search::Options& o) {
            LastConflictRun r;
            auto root = std::make_unique<LastConflictQueens>(n, vars);
            E<LastConflictQueens> e(root.get(), o);
            while (LastConflictQueens* s = e.next()) {
                std::vector<int> v;
                v.reserve(n);
                for (int i = 0; i < n; i++)
                    v.push_back(s->q[i].val());
                r.solutions.push_back(std::move(v));
                delete s;
            }
            r.statistics = e.statistics();
            return r;
        }

        /// Whether \a r explored the same tree and found the same solutions
        bool
        same(const LastConflictRun& r) const {
            return (solutions == r.solutions) && (statistics.node == r.statistics.node) &&
                   (statistics.fail == r.statistics.fail);
        }
    };

    /// Test complete search with last-conflict selection
    class LastConflictSearch : public Base {
    public:
        /// Create and register test
        LastConflictSearch() : Base("Int::Branch::LastConflict::Search") {}

        /// Return search options with distances \a c_d, \a a_d, and \a threads threads
        static Gecode::Search::Options
        options(unsigned int c_d, unsigned int a_d, double threads = 1.0) {
            Gecode::Search::Options o;
            o.c_d = c_d;
            o.a_d = a_d;
            o.threads = threads;
            return o;
        }

        /// Run test
        bool
        run() override {
            using namespace Gecode;
            const int n = 8;
            const IntVarBranch lc = INT_VAR_LAST_CONFLICT(3, INT_VAR_SIZE_MIN());
            const unsigned int distances[][2] = {{1, 1}, {2, 1}, {3, 2}, {8, 2}, {8, 8}};

            // DFS reports every failure in order, so recomputation does not change the search
            const LastConflictRun dfs = LastConflictRun::search<DFS>(n, lc, options(1, 1));
            if ((dfs.solutions.size() != 92) || (dfs.statistics.fail == 0))
                return false;
            for (const auto& d : distances)
                if (!dfs.same(LastConflictRun::search<DFS>(n, lc, options(d[0], d[1]))))
                    return false;
            // Last-conflict selection changes the search
            if (dfs.same(LastConflictRun::search<DFS>(n, INT_VAR_SIZE_MIN(), options(1, 1))))
                return false;

            // LDS reports no failures, so it searches as the wrapped selection does
            if (!LastConflictRun::search<LDS>(n, lc, Search::Options())
                     .same(LastConflictRun::search<LDS>(n, INT_VAR_SIZE_MIN(), Search::Options())))
                return false;

#ifdef GECODE_HAS_THREADS
            // Parallel search finds all solutions
            std::vector<std::vector<int>> all = dfs.solutions;
            std::ranges::sort(all);
            for (const auto& d : distances) {
                LastConflictRun par = LastConflictRun::search<DFS>(n, lc, options(d[0], d[1], 4.0));
                std::ranges::sort(par.solutions);
                if (par.solutions != all)
                    return false;
            }
#endif
            return true;
        }
    };

    LastConflictSearch last_conflict_search;

    /// %Test brancher with distinct propagator
    class Int : public IntTest {
    public:
        /// Create and register test
        Int(const std::string& s, const Gecode::IntSet& d, int n) : IntTest(s, n, d) {}
        /// Post propagators on variables \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            Gecode::distinct(home, x);
        }
    };

    Gecode::IntSet d_dense(-2, 2);
    const int v_sparse[5] = {-100, -10, 0, 10, 100};
    Gecode::IntSet d_sparse(v_sparse, 5);

    Gecode::IntSet d_large(-2, 10);

    Int d_3("Dense::3", d_dense, 3);
    Int d_5("Dense::5", d_dense, 5);
    Int s_3("Sparse::3", d_sparse, 3);
    Int s_5("Sparse::5", d_sparse, 5);
    Int l_2("Large::2", d_large, 2);
    Int l_3("Large::3", d_large, 3);

} // namespace Test::Branch

// STATISTICS: test-branch
