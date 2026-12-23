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
#include <gecode/minimodel.hh>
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

    /// Space for posting branchings with an invalid function
    class InvalidFunctionSpace : public Gecode::Space {
    public:
        /// Integer variables to branch on
        Gecode::IntVarArray x;
        /// Boolean variables to branch on
        Gecode::BoolVarArray b;
        /// Initialize space
        InvalidFunctionSpace() : x(*this, 2, 0, 3), b(*this, 2, 0, 1) {}
        /// Constructor for cloning
        InvalidFunctionSpace(InvalidFunctionSpace& s) : Gecode::Space(s) {
            x.update(*this, s.x);
            b.update(*this, s.b);
        }
        /// Copy space during cloning
        Gecode::Space*
        copy() override {
            return new InvalidFunctionSpace(*this);
        }
    };

    /// Test that a branching rejected for an invalid function keeps no selector
    class InvalidFunction : public Base {
    public:
        /// Create and register test
        InvalidFunction() : Base("Int::Branch::InvalidFunction") {}

        /// Run test
        bool
        run() override {
            using namespace Gecode;
            // Counts the references held by the selectors of rejected branchings
            std::shared_ptr<int> marker = std::make_shared<int>(0);
            {
                InvalidFunctionSpace s;
                try {
                    // The view selector exists when the value selection throws
                    branch(s, s.x, INT_VAR_MERIT_MIN([marker](const Space&, IntVar, int) {
                               return static_cast<double>(*marker);
                           }),
                           INT_VAL(nullptr));
                    return false;
                } catch (const Gecode::InvalidFunction&) {
                    // Expected
                }
                try {
                    // The value selection and the first view selector exist when the second throws
                    branch(s, s.b,
                           tiebreak(BOOL_VAR_MERIT_MIN(
                                        [marker](const Space&, BoolVar, int) { return static_cast<double>(*marker); }),
                                    BOOL_VAR_MERIT_MAX(nullptr)),
                           BOOL_VAL([marker](const Space&, BoolVar, int) { return *marker; }));
                    return false;
                } catch (const Gecode::InvalidFunction&) {
                    // Expected
                }
            }
            return marker.use_count() == 1;
        }
    };

    InvalidFunction invalid_function;

    /// Test that splitting a domain at the integer limits halves it
    class SplitLimits : public Base {
    public:
        /// Create and register test
        SplitLimits() : Base("Int::Branch::SplitLimits") {}

        /// Run test
        bool
        run() override {
            using namespace Gecode;
            InvalidFunctionSpace s;
            IntVar y(s, Int::Limits::max - 3, Int::Limits::max);
            branch(s, y, INT_VAL_SPLIT_MIN());
            if (s.status() != SS_BRANCH)
                return false;
            std::unique_ptr<const Choice> c(s.choice());
            s.commit(*c, 0);
            return (s.status() != SS_FAILED) && (y.max() == Int::Limits::max - 2);
        }
    };

    SplitLimits split_limits;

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

    /// Space for testing solution-guided value selection
    class SolutionSpace : public Gecode::IntMinimizeSpace {
    public:
        /// Variables to branch on
        Gecode::IntVarArray x;
        /// Sum of the variables
        Gecode::IntVar c;
        /// Solution values updated on RBS solutions
        Gecode::IntSolutionValues sv;

        /// Initialize space branching with value selection \a vals
        SolutionSpace(const Gecode::IntValBranch& vals)
            : x(*this, 3, 0, 4), c(*this, 0, 12), sv(vals.solution_values()) {
            Gecode::distinct(*this, x);
            Gecode::linear(*this, x, Gecode::IRT_EQ, c);
            Gecode::branch(*this, x, Gecode::INT_VAR_NONE(), vals);
        }

        /// Constructor for cloning
        SolutionSpace(SolutionSpace& s) : Gecode::IntMinimizeSpace(s), sv(s.sv) {
            x.update(*this, s.x);
            c.update(*this, s.c);
        }

        /// Copy space during cloning
        Gecode::Space*
        copy() override {
            return new SolutionSpace(*this);
        }

        /// Return cost
        Gecode::IntVar
        cost() const override {
            return c;
        }

        /// Store each new solution in RBS
        void
        hub(Gecode::HubContext& hc) override {
            if (sv && (hc.engine() == Gecode::MetaEngine::Restart) && (hc.event() == Gecode::MetaEvent::Solution))
                sv.update(down_cast<const SolutionSpace&>(*hc.last()).x);
            Gecode::IntMinimizeSpace::hub(hc);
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
    static SolutionSpace*
    first_solution(const Gecode::IntValBranch& vals) {
        SolutionSpace* s = new SolutionSpace(vals);
        Gecode::DFS<SolutionSpace> e(s);
        delete s;
        return e.next();
    }

    /// Return solution values storing the first solution found with \a vals
    static Gecode::IntSolutionValues
    solution_values(const Gecode::IntValBranch& vals) {
        Gecode::IntSolutionValues sv(3);
        SolutionSpace* s = first_solution(vals);
        sv.update(s->x);
        delete s;
        return sv;
    }

    /// Return supported fallback number \a i
    static Gecode::IntValBranch
    fallback(int i) {
        switch (i) {
        case 0:
            return Gecode::INT_VAL_MIN();
        case 1:
            return Gecode::INT_VAL_MED();
        case 2:
            return Gecode::INT_VAL_MAX();
        default:
            return Gecode::INT_VAL_RND(Gecode::Rnd(7U));
        }
    }

    /// Number of supported fallbacks
    const int n_fallbacks = 4;

    /// Test choosing stored values and falling back
    class SolutionValue : public Base {
    public:
        /// Create and register test
        SolutionValue() : Base("Int::Branch::Solution::Value") {}

        /// Whether \a guided and \a plain choose the same first value
        static bool
        same(const Gecode::IntValBranch& guided, const Gecode::IntValBranch& plain, bool exclude_stored) {
            SolutionSpace g(guided), p(plain);
            if (exclude_stored) {
                Gecode::rel(g, g.x[0], Gecode::IRT_NQ, 4);
                Gecode::rel(p, p.x[0], Gecode::IRT_NQ, 4);
            }
            return g.first() == p.first();
        }

        /// Run test
        bool
        run() override {
            using namespace Gecode;
            // Stores 4, 3, 2
            IntSolutionValues sv = solution_values(INT_VAL_MAX());
            SolutionSpace* s = first_solution(INT_VAL_SOLUTION(sv, INT_VAL_MIN()));
            bool guided = (s->x[0].val() == 4) && (s->x[1].val() == 3) && (s->x[2].val() == 2);
            delete s;
            if (!guided)
                return false;

            IntSolutionValues empty(3);
            for (int i = 0; i < n_fallbacks; i++) {
                if (!same(INT_VAL_SOLUTION(empty, fallback(i)), fallback(i), false) ||
                    !same(INT_VAL_SOLUTION(sv, fallback(i)), fallback(i), true))
                    return false;
            }
            return true;
        }
    };

    SolutionValue solution_value;

    /// Value function for testing rejected fallbacks
    static int
    min_value(const Gecode::Space&, Gecode::IntVar x, int) {
        return x.min();
    }

    /// Test errors of solution values and solution-guided value selection
    class SolutionErrors : public Base {
    public:
        /// Create and register test
        SolutionErrors() : Base("Int::Branch::Solution::Errors") {}

        /// Run test
        bool
        run() override {
            using namespace Gecode;
            IntSolutionValues sv = solution_values(INT_VAL_MAX());
            IntValBranch unsupported[] = {INT_VAL_SPLIT_MIN(), INT_VAL_RANGE_MAX(), INT_VAL(&min_value),
                                          INT_VALUES_MIN()};
            for (const IntValBranch& f : unsupported) {
                try {
                    (void)INT_VAL_SOLUTION(sv, f);
                    return false;
                } catch (UnsupportedFallback&) {
                    // Expected
                }
            }
            try {
                (void)INT_VAL_SOLUTION(IntSolutionValues(), INT_VAL_MIN());
                return false;
            } catch (UninitializedSolutionValues&) {
                // Expected
            }

            SolutionSpace s(INT_VAL_MIN());
            Gecode::rel(s, s.x[0], IRT_EQ, 1);
            (void)s.status();
            try {
                sv.update(s.x);
                return false;
            } catch (Int::ValOfUnassignedVar&) {
                // Expected
            }
            try {
                IntSolutionValues(2).update(s.x);
                return false;
            } catch (Int::ArgumentSizeMismatch&) {
                // Expected
            }
            // A rejected update leaves the stored values unchanged
            return sv[0] == 4;
        }
    };

    SolutionErrors solution_errors;

    /// Test that choices keep their value after the handle is updated
    class SolutionArchive : public Base {
    public:
        /// Create and register test
        SolutionArchive() : Base("Int::Branch::Solution::Archive") {}

        /// Run test
        bool
        run() override {
            using namespace Gecode;
            IntSolutionValues sv = solution_values(INT_VAL_MAX());
            SolutionSpace* s = new SolutionSpace(INT_VAL_SOLUTION(sv, INT_VAL_MIN()));
            (void)s->status();
            const Choice* original = s->choice();
            Archive a;
            original->archive(a);
            // Now stores 0, 1, 2
            SolutionSpace* t = first_solution(INT_VAL_MIN());
            sv.update(t->x);
            delete t;
            const Choice* restored = s->choice(a);

            SolutionSpace* o = s->clone();
            SolutionSpace* r = s->clone();
            SolutionSpace* n = s->clone();
            o->commit(*original, 0);
            r->commit(*restored, 0);
            (void)o->status();
            (void)r->status();
            bool ok = (o->x[0].val() == 4) && (r->x[0].val() == 4) && (n->first() == 0);
            delete original;
            delete restored;
            delete o;
            delete r;
            delete n;
            delete s;
            return ok;
        }
    };

    SolutionArchive solution_archive;

    /// Test recomputation and threads while the handle is updated during search
    class SolutionRecompute : public Base {
    public:
        /// Create and register test
        SolutionRecompute() : Base("Int::Branch::Solution::Recompute") {}

        /// Run test
        bool
        run() override {
            using namespace Gecode;
            for (double threads : {1.0, 4.0}) {
                IntSolutionValues sv = solution_values(INT_VAL_MAX());
                std::unique_ptr<SolutionSpace> root(new SolutionSpace(INT_VAL_SOLUTION(sv, INT_VAL_MIN())));
                Search::Options o;
                o.c_d = 3;
                o.a_d = 1;
                o.threads = threads;
                DFS<SolutionSpace> e(root.get(), o);

                bool seen[125] = {};
                int n = 0;
                while (SolutionSpace* s = e.next()) {
                    int k = 25 * s->x[0].val() + 5 * s->x[1].val() + s->x[2].val();
                    bool duplicate = seen[k];
                    seen[k] = true;
                    sv.update(s->x);
                    delete s;
                    if (duplicate)
                        return false;
                    n++;
                }
                if (n != 60)
                    return false;
            }
            return true;
        }
    };

    SolutionRecompute solution_recompute;

    /// Test updating the handle between restarts with no-goods
    class SolutionRestart : public Base {
    public:
        /// Create and register test
        SolutionRestart() : Base("Int::Branch::Solution::Restart") {}

        /// Run test
        bool
        run() override {
            using namespace Gecode;
            IntSolutionValues sv(3);
            SolutionSpace* root = new SolutionSpace(INT_VAL_SOLUTION(sv, INT_VAL_MAX()));
            Search::Options o;
            o.cutoff = Search::Cutoff::constant(1);
            o.nogoods_limit = 64U;
            RBS<SolutionSpace, BAB> e(root, o);
            delete root;

            SolutionSpace* best = nullptr;
            while (SolutionSpace* s = e.next()) {
                delete best;
                best = s;
            }
            // sv retains the best solution from the last solution event
            bool ok = (best != nullptr) && (best->c.val() == 3) && !sv.empty() && (e.statistics().restart > 0);
            for (int i = 0; ok && (i < 3); i++)
                ok = (sv[i] == best->x[i].val());
            delete best;
            return ok;
        }
    };

    SolutionRestart solution_restart;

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
