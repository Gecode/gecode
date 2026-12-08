/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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

/*
 * Solving without the driver: solve(), solve_best() and solutions() against
 * direct engine use, their completion status, and ModelSolution readback.
 */

#include <gecode/model.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <iterator>
#include <limits>
#include <memory>
#include <optional>
#include <ranges>
#include <string>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;

    static_assert(std::ranges::input_range<ModelSolutions>);

    using Values = std::vector<int>;

    /// Whether \a status has \a solution and \a end.
    bool
    has_status(const ModelSearchStatus& status, ModelSolutionStatus solution, Search::EndReason end) {
        return status.solution == solution && status.end == end;
    }

    /// Whether \a f throws \a Exception with a message containing \a expected.
    template <class Exception, class F>
    bool
    throws(F f, const char* expected) {
        try {
            f();
        } catch (const Exception& error) {
            if (std::string(error.what()).contains(expected))
                return true;
            olog << "unexpected message: " << error.what() << '\n';
            return false;
        }
        return false;
    }

    /// Post the permutations of 0..2, branched in order on the minimum value.
    IntRefArray
    post_permutation(Gecode::Model& model) {
        IntRefArray x = model.int_vars(3, 0, 2);
        distinct(model, x);
        branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
        return x;
    }

    /// Post a permutation that minimizes a weighted sum; the first solution is not optimal.
    IntRefArray
    post_weighted(Gecode::Model& model) {
        IntRefArray x = post_permutation(model);
        minimize(model, x[0] + 2 * x[1] + 3 * x[2]);
        return x;
    }

    /// Return the values of \a x in each DFS solution of \a compiled.
    std::vector<Values>
    dfs_values(const CompiledModel& compiled, const IntRefArray& x) {
        std::unique_ptr<ModelSpace> root = compiled.root();
        DFS<ModelSpace> search(root.get());
        std::vector<Values> solutions;
        while (std::unique_ptr<ModelSpace> solution{search.next()})
            solutions.push_back(solution->values(x));
        return solutions;
    }

    /// Return the last BAB solution of \a compiled.
    std::unique_ptr<ModelSpace>
    bab_best(const CompiledModel& compiled) {
        std::unique_ptr<ModelSpace> root = compiled.root();
        BAB<ModelSpace> search(root.get());
        std::unique_ptr<ModelSpace> best;
        while (std::unique_ptr<ModelSpace> solution{search.next()})
            best = std::move(solution);
        return best;
    }

    /// Whether the node and failure counts of \a range equal those of \a direct.
    bool
    same_effort(const ModelSolutions& range, const DFS<ModelSpace>& direct) {
        const Search::Statistics ours = range.statistics(), theirs = direct.statistics();
        return ours.node == theirs.node && ours.fail == theirs.fail;
    }

    /// A stop object that stops every search before it starts.
    class AlwaysStop : public Search::Stop {
    public:
        bool
        stop(const Search::Statistics&, const Search::Options&) override {
            return true;
        }
    };

    /// solve() returns the first solution of direct DFS.
    class First : public Test::Base {
    public:
        First() : Test::Base("Model::Runtime::Solve::First") {}
        bool
        run() override {
            Gecode::Model model;
            const IntRefArray x = post_permutation(model);
            const CompiledModel compiled = model.compile();
            const ModelSolveResult result = solve(compiled);
            return check(has_status(result.status(), ModelSolutionStatus::Found, Search::EndReason::NotEnded),
                         "solve() reports a found, open search") &&
                   check(result.solution().values(x) == dfs_values(compiled, x).front(),
                         "solve() returns the first DFS solution");
        }
    } first;

    /// Post a permutation of 0..4 with a sum relation that search must fail on.
    IntRefArray
    post_failing(Gecode::Model& model) {
        IntRefArray x = model.int_vars(5, 0, 4);
        distinct(model, x);
        rel(model, x[0] + x[1] == x[3] + x[4] + 3);
        branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
        return x;
    }

    /// solve() and solve_best() report the effort of the direct engine run.
    class Statistics : public Test::Base {
    public:
        Statistics() : Test::Base("Model::Runtime::Solve::Statistics") {}
        bool
        run() override {
            Gecode::Model satisfy;
            (void)post_failing(satisfy);
            const CompiledModel first = satisfy.compile();
            const Search::Statistics solved = solve(first).statistics();
            std::unique_ptr<ModelSpace> dfs_root = first.root();
            DFS<ModelSpace> dfs(dfs_root.get());
            (void)std::unique_ptr<ModelSpace>(dfs.next());

            Gecode::Model optimize;
            const IntRefArray x = post_failing(optimize);
            minimize(optimize, x[0] + 2 * x[2]);
            const CompiledModel best = optimize.compile();
            const Search::Statistics optimized = solve_best(best).statistics();
            std::unique_ptr<ModelSpace> bab_root = best.root();
            BAB<ModelSpace> bab(bab_root.get());
            while (std::unique_ptr<ModelSpace> solution{bab.next()}) {
            }
            return check(solved.fail > 0 && solved.node == dfs.statistics().node &&
                             solved.fail == dfs.statistics().fail,
                         "solve() reports the DFS node and failure counts") &&
                   check(optimized.fail > 0 && optimized.node == bab.statistics().node &&
                             optimized.fail == bab.statistics().fail,
                         "solve_best() reports the BAB node and failure counts");
        }
    } statistics;

    /// solve_best() returns the last BAB incumbent for every objective kind.
    class Best : public Test::Base {
    public:
        Best() : Test::Base("Model::Runtime::Solve::Best") {}

        static bool
        scalar() {
            Gecode::Model model;
            post_weighted(model);
            const CompiledModel compiled = model.compile();
            const ModelSolveResult result = solve_best(compiled);
            return check(has_status(result.status(), ModelSolutionStatus::Found, Search::EndReason::Exhausted),
                         "scalar solve_best() proves optimality") &&
                   check(result.solution().objective_value() == bab_best(compiled)->objective_value(),
                         "scalar solve_best() matches the last BAB solution");
        }

        static bool
        lexicographic() {
            Gecode::Model model;
            const IntRefArray x = post_permutation(model);
            minimize(model, {x[2], x[1]});
            const CompiledModel compiled = model.compile();
            const ModelSolveResult result = solve_best(compiled);
            return check(has_status(result.status(), ModelSolutionStatus::Found, Search::EndReason::Exhausted),
                         "lexicographic solve_best() proves optimality") &&
                   check(result.solution().lex_objective_values() == bab_best(compiled)->lex_objective_values(),
                         "lexicographic solve_best() matches the last BAB solution");
        }

#ifdef GECODE_HAS_FLOAT_VARS
        static bool
        floating() {
            Gecode::Model model;
            const IntRef x = model.int_var(1, 3);
            const FloatRef f = model.float_var(0.0, 10.0);
            channel(model, x, f);
            branch(model, x, INT_VAL_MAX());
            minimize(model, f);
            const CompiledModel compiled = model.compile();
            const ModelSolveResult result = solve_best(compiled);
            return check(has_status(result.status(), ModelSolutionStatus::Found, Search::EndReason::Exhausted),
                         "float solve_best() proves optimality") &&
                   check(result.solution().float_objective_value() == bab_best(compiled)->float_objective_value(),
                         "float solve_best() matches the last BAB solution");
        }
#endif

        static bool
        custom() {
            Gecode::Model model;
            const IntRef x = model.int_var(0, 6);
            branch(model, x, INT_VAL_MAX());
            custom_objective(
                model, {{x}},
                [](ModelObjectivePruneContext& candidate, const ModelObjectiveReadContext& incumbent) {
                    rel(candidate.home(), candidate.int_var(0), IRT_LT, incumbent.int_var(0).val());
                },
                [](const ModelObjectiveReadContext& candidate, const ModelObjectiveReadContext& incumbent) {
                    const int left = candidate.int_var(0).val(), right = incumbent.int_var(0).val();
                    if (left < right)
                        return SpaceComparison::Better;
                    return left == right ? SpaceComparison::Equivalent : SpaceComparison::Worse;
                });
            const CompiledModel compiled = model.compile();
            const ModelSolveResult result = solve_best(compiled);
            const ModelSolution& best = result.solution();
            return check(has_status(result.status(), ModelSolutionStatus::Found, Search::EndReason::Exhausted),
                         "custom solve_best() proves optimality") &&
                   check(best.value(x) == bab_best(compiled)->var(x).val(),
                         "custom solve_best() matches the last BAB solution") &&
                   check(throws<ModelInvalidState>([&] { (void)best.objective_value(); },
                                                   "ModelSolution::objective_value"),
                         "a custom objective has no value");
        }

        static bool
        without_objective() {
            Gecode::Model model;
            const IntRefArray x = post_permutation(model);
            const CompiledModel compiled = model.compile();
            const ModelSolveResult result = solve_best(compiled);
            return check(has_status(result.status(), ModelSolutionStatus::Found, Search::EndReason::NotEnded),
                         "solve_best() without an objective stops at the first solution") &&
                   check(result.solution().values(x) == dfs_values(compiled, x).front(),
                         "solve_best() without an objective returns the first solution");
        }

        static bool
        threaded() {
#ifdef GECODE_HAS_THREADS
            Gecode::Model model;
            post_weighted(model);
            const CompiledModel compiled = model.compile();
            Search::Options options;
            options.threads = 2;
            const ModelSolveResult result = solve_best(compiled, options);
            return check(has_status(result.status(), ModelSolutionStatus::Found, Search::EndReason::Exhausted),
                         "parallel solve_best() proves optimality") &&
                   check(result.solution().objective_value() == solve_best(compiled).solution().objective_value(),
                         "parallel solve_best() reaches the sequential optimum");
#else
            return true;
#endif
        }

        bool
        run() override {
#ifdef GECODE_HAS_FLOAT_VARS
            if (!floating())
                return false;
#endif
            return scalar() && lexicographic() && custom() && without_objective() && threaded();
        }
    } best;

#ifdef GECODE_HAS_FLOAT_VARS
    /// A float objective's declared step lets solve_best() finish within the step.
    class FloatStep : public Test::Base {
    public:
        FloatStep() : Test::Base("Model::Runtime::Solve::FloatStep") {}

        /// Maximize y in [0,1], splitting low, so that each step is small.
        static Gecode::Model
        model(FloatRef& y, FloatNum step) {
            Gecode::Model result;
            y = result.float_var(0.0, 1.0);
            branch(result, std::vector<FloatRef>{y}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
            maximize(result, y, step);
            return result;
        }

        static bool
        finishes() {
            constexpr FloatNum step = 0.01;
            FloatRef y;
            // A copy of the model keeps the declared step.
            const Gecode::Model copy = model(y, step);
            const CompiledModel compiled = Gecode::Model(copy).compile();
            // Without the step, BAB crawls through denormals and hits this limit.
            Search::NodeStop stop(100000);
            Search::Options options;
            options.stop = &stop;
            const ModelSolveResult result = solve_best(compiled, options);
            return check(has_status(result.status(), ModelSolutionStatus::Found, Search::EndReason::Exhausted),
                         "solve_best() with a float step finishes") &&
                   check(result.solution().float_objective_value().max() >= 1.0 - step,
                         "solve_best() with a float step is within the step of the optimum");
        }

        static bool
        rejects_invalid() {
            for (FloatNum invalid :
                 {-1.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
                FloatRef y;
                if (!throws<ModelInvalidArgument>([&] { (void)model(y, invalid); }, "float optimization step"))
                    return false;
            }
            return true;
        }

        bool
        run() override {
            return finishes() && check(rejects_invalid(), "a negative or nonfinite float step throws");
        }
    } float_step;
#endif

    /// solutions() yields the direct engine's solutions, one search at a time.
    class Enumeration : public Test::Base {
    public:
        Enumeration() : Test::Base("Model::Runtime::Solve::Enumeration") {}

        static bool
        sequence() {
            Gecode::Model model;
            const IntRefArray x = post_permutation(model);
            const CompiledModel compiled = model.compile();
            std::vector<Values> yielded;
            ModelSolutions range = solutions(compiled);
            for (const ModelSolution& solution : range)
                yielded.push_back(solution.values(x));
            return check(yielded == dfs_values(compiled, x), "solutions() yields the DFS solutions in order") &&
                   check(has_status(range.status(), ModelSolutionStatus::Found, Search::EndReason::Exhausted),
                         "a finished enumeration is found and exhausted");
        }

        static bool
        improving() {
            Gecode::Model model;
            post_weighted(model);
            const CompiledModel compiled = model.compile();
            std::vector<int> objectives;
            ModelSolutions range = solutions(compiled);
            for (const ModelSolution& solution : range)
                objectives.push_back(solution.objective_value());
            bool improves = objectives.size() > 1;
            for (std::size_t i = 1; i < objectives.size(); i++)
                improves = improves && objectives[i] < objectives[i - 1];
            return check(improves, "solutions() with an objective yields strictly better incumbents") &&
                   check(objectives.back() == solve_best(compiled).solution().objective_value(),
                         "the last incumbent is the best solution") &&
                   check(has_status(range.status(), ModelSolutionStatus::Found, Search::EndReason::Exhausted),
                         "an optimizing enumeration ends exhausted");
        }

        static bool
        lazy() {
            Gecode::Model model;
            const IntRefArray x = post_permutation(model);
            const CompiledModel compiled = model.compile();
            std::unique_ptr<ModelSpace> root = compiled.root();
            DFS<ModelSpace> direct(root.get());
            ModelSolutions range = solutions(compiled);
            ModelSolutions::iterator it = range.begin();
            if (!check(same_effort(range, direct), "begin() does not search"))
                return false;
            for (int k = 1; k <= 2; k++) {
                ++it;
                delete direct.next();
                if (!check(same_effort(range, direct), "each increment searches only the solution it skips"))
                    return false;
            }
            const std::unique_ptr<ModelSpace> third{direct.next()};
            const Values value = (*it).values(x);
            if (!check(same_effort(range, direct) && value == third->values(x),
                       "dereferencing searches the current solution once"))
                return false;
            ModelSolutions taken = solutions(compiled);
            std::unique_ptr<ModelSpace> again = compiled.root();
            DFS<ModelSpace> counted(again.get());
            int count = 0;
            for (const ModelSolution& solution : taken | std::views::take(2)) {
                (void)solution;
                delete counted.next();
                count++;
            }
            return check(count == 2 && same_effort(taken, counted), "views::take(2) does not search a third solution");
        }

        bool
        run() override {
            return sequence() && improving() && lazy();
        }
    } enumeration;

    /// A stop object ends each call with a Limit status.
    class Stopped : public Test::Base {
    public:
        Stopped() : Test::Base("Model::Runtime::Solve::Stopped") {}

        /// Stops once the search has expanded \a limit nodes.
        class StopAfter : public Search::Stop {
            unsigned long int _limit;

        public:
            explicit StopAfter(unsigned long int limit) : _limit(limit) {}
            bool
            stop(const Search::Statistics& statistics, const Search::Options&) override {
                return statistics.node >= _limit;
            }
        };

        static bool
        before_start() {
            Gecode::Model model;
            post_weighted(model);
            const CompiledModel compiled = model.compile();
            AlwaysStop stop;
            Search::Options options;
            options.stop = &stop;
            ModelSolutions range = solutions(compiled, options);
            const bool none = range.begin() == range.end();
            constexpr ModelSolutionStatus missing = ModelSolutionStatus::None;
            constexpr Search::EndReason limit = Search::EndReason::Limit;
            return check(has_status(solve(compiled, options).status(), missing, limit), "solve() stops with none") &&
                   check(has_status(solve_best(compiled, options).status(), missing, limit),
                         "solve_best() stops with none") &&
                   check(none && has_status(range.status(), missing, limit), "solutions() stops with none");
        }

        static bool
        after_first() {
            Gecode::Model model;
            post_weighted(model);
            const CompiledModel compiled = model.compile();
            ModelSolutions unlimited = solutions(compiled);
            const int first_objective = (*unlimited.begin()).objective_value();
            StopAfter stop(unlimited.statistics().node);
            Search::Options options;
            options.stop = &stop;
            const ModelSolveResult result = solve_best(compiled, options);
            if (!check(has_status(result.status(), ModelSolutionStatus::Found, Search::EndReason::Limit),
                       "solve_best() stopped after an incumbent is found and stopped") ||
                !check(result.solution().objective_value() == first_objective &&
                           first_objective > solve_best(compiled).solution().objective_value(),
                       "a stopped solve_best() returns the first, worse incumbent"))
                return false;
            ModelSolutions range = solutions(compiled, options);
            int count = 0;
            for (const ModelSolution& solution : range) {
                (void)solution;
                count++;
            }
            return check(count == 1 && has_status(range.status(), ModelSolutionStatus::Found, Search::EndReason::Limit),
                         "a stopped enumeration yields one solution, then found and stopped");
        }

        bool
        run() override {
            return before_start() && after_first();
        }
    } stopped;

    /// An infeasible model ends each call with none and exhausted.
    class Infeasible : public Test::Base {
    public:
        Infeasible() : Test::Base("Model::Runtime::Solve::Infeasible") {}

        static bool
        exhausted(const CompiledModel& compiled, const char* description) {
            constexpr ModelSolutionStatus missing = ModelSolutionStatus::None;
            constexpr Search::EndReason exhausted = Search::EndReason::Exhausted;
            const ModelSolveResult first = solve(compiled);
            ModelSolutions range = solutions(compiled);
            const bool none = range.begin() == range.end();
            return check(has_status(first.status(), missing, exhausted) &&
                             has_status(solve_best(compiled).status(), missing, exhausted) && none &&
                             has_status(range.status(), missing, exhausted) &&
                             throws<ModelInvalidState>([&] { (void)first.solution(); }, "ModelSolveResult::solution"),
                         description);
        }

        bool
        run() override {
            Gecode::Model satisfaction;
            const IntRefArray x = satisfaction.int_vars(3, 0, 1);
            distinct(satisfaction, x);
            branch(satisfaction, x, INT_VAR_NONE(), INT_VAL_MIN());
            Gecode::Model optimization = satisfaction;
            minimize(optimization, x[0] + x[1]);
            return exhausted(satisfaction.compile(), "an infeasible satisfaction model has no solution") &&
                   exhausted(optimization.compile(), "an infeasible optimization model has no solution");
        }
    } infeasible;

    /// ModelSolution reads every family and outlives everything it came from.
    class Readback : public Test::Base {
    public:
        Readback() : Test::Base("Model::Runtime::Solve::Readback") {}

        /// The handles of the readback model.
        struct Handles {
            IntRefArray ints;
            BoolRefArray flags;
            IntRef unbranched;
#ifdef GECODE_HAS_SET_VARS
            SetRefArray sets;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            FloatRefArray reals;
#endif
        };

        /// Return the first solution of a model whose variables \a h fixes,
        /// once the model, the compiled model and the range are gone.
        static ModelSolution
        detached_solution(Handles& h) {
            Gecode::Model model;
            h.ints = model.int_vars(2, 0, 9);
            h.flags = model.bool_vars(2);
            for (std::size_t i = 0; i < 2; i++) {
                rel(model, h.ints[i] == static_cast<int>(i) + 1);
                rel(model, h.flags[i], IRT_EQ, static_cast<int>(i));
            }
            h.unbranched = model.int_var(0, 5);
#ifdef GECODE_HAS_SET_VARS
            h.sets = model.set_vars(2, IntSet::empty, IntSet(1, 2));
            for (std::size_t i = 0; i < 2; i++)
                rel(model, h.sets[i] == IntSet(1, static_cast<int>(i) + 1));
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            h.reals = model.float_vars(2, 0.0, 2.0);
            for (std::size_t i = 0; i < 2; i++)
                rel(model, h.reals[i] == static_cast<double>(i));
#endif
            const CompiledModel compiled = model.compile();
            ModelSolutions range = solutions(compiled);
            return *range.begin();
        }

        bool
        run() override {
            Handles h;
            std::optional<ModelSolution> original(detached_solution(h));
            const ModelSolution solution = *original;
            original.reset();
            using Bools = std::vector<unsigned char>;
            if (!check(solution.value(h.ints[1]) == 2 && solution.values(h.ints) == Values({1, 2}) &&
                           solution.value(h.flags[1]) && solution.values(h.flags) == Bools({0, 1}),
                       "integer and Boolean readback"))
                return false;
#ifdef GECODE_HAS_SET_VARS
            if (!check(solution.value(h.sets[1]).size() == 2U && solution.values(h.sets).back().max() == 2,
                       "set readback"))
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            if (!check(solution.value(h.reals[1]) == FloatVal(1.0) && solution.values(h.reals).back() == FloatVal(1.0),
                       "float readback"))
                return false;
#endif
            Gecode::Model other;
            const IntRef stranger = other.int_var(0, 1);
            return check(throws<ModelInvalidHandle>([&] { (void)solution.value(stranger); }, "ModelSolution::value") &&
                             throws<ModelInvalidHandle>([&] { (void)solution.values({stranger}); },
                                                        "ModelSolution::values"),
                         "a handle of another model is rejected") &&
                   check(throws<ModelInvalidState>([&] { (void)solution.value(h.unbranched); }, "is not assigned"),
                         "an unassigned variable is rejected");
        }
    } readback;

}} // namespace Test::Model

// STATISTICS: test-model
