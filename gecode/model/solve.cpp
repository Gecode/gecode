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
#include <gecode/model/solve.hh>
#include <gecode/model/access.hpp>
#include <gecode/model/runtime-internal.hpp>

#include <utility>

namespace Gecode {

    using ModelDetail::Access;

    namespace {
        /// Return the engine for \a compiled: BAB with an objective, else DFS.
        std::unique_ptr<Search::Base<ModelSpace>>
        make_engine(const CompiledModel& compiled, const Search::Options& options) {
            const std::unique_ptr<ModelSpace> root = compiled.root();
            // The engine clones the root, so the root stays owned here even if
            // the engine constructor throws.
            Search::Options cloning = options;
            cloning.clone = true;
            if (compiled.has_objective())
                return std::make_unique<BAB<ModelSpace>>(root.get(), cloning);
            return std::make_unique<DFS<ModelSpace>>(root.get(), cloning);
        }

        /// Return the next solution of \a engine, or none. Throws
        /// ModelInvalidState for a solution with an unassigned objective.
        std::optional<ModelSolution>
        next_solution(Search::Base<ModelSpace>& engine) {
            std::shared_ptr<const ModelSpace> space(engine.next());
            if (!space)
                return std::nullopt;
            ModelDetail::require_assigned_objective(*space, "Model search");
            return Access::make<ModelSolution>(std::move(space));
        }
    } // namespace

    ModelSolution::ModelSolution(std::shared_ptr<const ModelSpace> space) noexcept : _space(std::move(space)) {}

    const ModelSpace&
    ModelSolution::space() const noexcept {
        return *_space;
    }

    ModelSolveResult::ModelSolveResult(std::optional<ModelSolution> solution, Search::EndReason end,
                                       const Search::Statistics& statistics) noexcept
        : _solution(std::move(solution)), _end(end), _statistics(statistics) {}

    ModelSearchStatus
    ModelSolveResult::status() const noexcept {
        return {_solution ? ModelSolutionStatus::Found : ModelSolutionStatus::None, _end};
    }

    ModelSolution
    ModelSolveResult::solution() const {
        if (!_solution)
            throw ModelInvalidState("ModelSolveResult::solution: no solution was found");
        return *_solution;
    }

    Search::Statistics
    ModelSolveResult::statistics() const noexcept {
        return _statistics;
    }

    ModelSolutions::ModelSolutions(std::unique_ptr<Search::Base<ModelSpace>> engine) noexcept
        : _engine(std::move(engine)) {}

    void
    ModelSolutions::fetch_pending() {
        if (_cursor != Cursor::Pending)
            return;
        _current = next_solution(*_engine);
        if (!_current) {
            _cursor = Cursor::Ended;
            return;
        }
        _cursor = Cursor::Current;
        _found = ModelSolutionStatus::Found;
    }

    const ModelSolution&
    ModelSolutions::current() {
        fetch_pending();
        if (!_current)
            throw ModelInvalidState("ModelSolutions: no current solution");
        return *_current;
    }

    bool
    ModelSolutions::ended() {
        fetch_pending();
        return _cursor == Cursor::Ended;
    }

    void
    ModelSolutions::advance() {
        fetch_pending();
        if (_cursor == Cursor::Current)
            _cursor = Cursor::Pending;
    }

    ModelSearchStatus
    ModelSolutions::status() const {
        return {_found, _engine->end_reason()};
    }

    Search::Statistics
    ModelSolutions::statistics() const {
        return _engine->statistics();
    }

    ModelSolveResult
    solve(const CompiledModel& compiled, const Search::Options& options) {
        const std::unique_ptr<Search::Base<ModelSpace>> engine = make_engine(compiled, options);
        std::optional<ModelSolution> solution = next_solution(*engine);
        return Access::make<ModelSolveResult>(std::move(solution), engine->end_reason(), engine->statistics());
    }

    ModelSolveResult
    solve_best(const CompiledModel& compiled, const Search::Options& options) {
        const std::unique_ptr<Search::Base<ModelSpace>> engine = make_engine(compiled, options);
        std::optional<ModelSolution> best = next_solution(*engine);
        if (compiled.has_objective() && best)
            while (std::optional<ModelSolution> better = next_solution(*engine))
                best = std::move(better);
        return Access::make<ModelSolveResult>(std::move(best), engine->end_reason(), engine->statistics());
    }

    ModelSolutions
    solutions(const CompiledModel& compiled, const Search::Options& options) {
        return Access::make<ModelSolutions>(make_engine(compiled, options));
    }

} // namespace Gecode

// STATISTICS: model-any
