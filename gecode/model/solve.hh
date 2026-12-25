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
#ifndef GECODE_MODEL_SOLVE_HH
#define GECODE_MODEL_SOLVE_HH

#include <gecode/model/runtime.hh>
#include <gecode/search.hh>

#include <cstddef>
#include <iterator>
#include <memory>
#include <optional>
#include <vector>

// Solving a compiled model in one call, without the driver.
namespace Gecode {

    /// \addtogroup TaskModelModelRuntime
    /// @{

    /// Whether a search found a solution.
    enum class ModelSolutionStatus : unsigned char { Found, None };

    /**
     * \brief How a search call ended
     *
     * \a end is Exhausted when the posted search has no further (better)
     * solution, Limit when a stop object ended the search, and NotEnded
     * otherwise.
     */
    struct ModelSearchStatus {
        /// Whether a solution was found
        ModelSolutionStatus solution;
        /// Why the search ended
        Search::EndReason end;
    };

    /**
     * \brief The values of one solution, read by handle
     *
     * Owns its solved space, so it stays valid after the search, the
     * CompiledModel and the Model are gone; copies share that space. The
     * readers throw ModelInvalidHandle for a handle that is invalid, of
     * another model or not retained, and ModelInvalidState for a variable
     * that the solution leaves unassigned. Aux handles are not readable.
     */
    class GECODE_MODEL_EXPORT ModelSolution {
        friend struct ModelDetail::Access;
        std::shared_ptr<const ModelSpace> _space;
        explicit ModelSolution(std::shared_ptr<const ModelSpace> space) noexcept;

    public:
        /// \name Values by handle
        //@{
        /// Return the value of \a x
        int value(IntRef x) const;
        bool value(BoolRef x) const;
#ifdef GECODE_HAS_SET_VARS
        IntSet value(SetRef x) const;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        FloatVal value(FloatRef x) const;
#endif
        //@}
        /**
         * \brief Return the values of \a x in order
         *
         * \a x may be an array, a matrix row, column or slice, or a braced
         * list of handles; the other families follow the same rule.
         */
        std::vector<int> values(const Model::IntRefArgs& x) const;
        /// Return the values of \a x in order, each 0 or 1
        std::vector<unsigned char> values(const Model::BoolRefArgs& x) const;
#ifdef GECODE_HAS_SET_VARS
        /// Return the values of \a x in order
        std::vector<IntSet> values(const Model::SetRefArgs& x) const;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        /// Return the values of \a x in order
        std::vector<FloatVal> values(const Model::FloatRefArgs& x) const;
#endif
        /**
         * \name Objective values
         *
         * As the ModelSpace accessors of the same names, each throws
         * ModelInvalidState for another kind of objective, no objective or a
         * custom objective.
         */
        //@{
        /// Return the value of a scalar integer objective
        int objective_value() const;
        /// Return the values of a lexicographic objective, in declaration order
        std::vector<int> lex_objective_values() const;
#ifdef GECODE_HAS_FLOAT_VARS
        /// Return the value of a float objective
        FloatVal float_objective_value() const;
#endif
        //@}
        /// Return the solved space, for var(), object() and
        /// CompiledModel::render(); it lives as long as this solution or a copy
        const ModelSpace& space() const noexcept;
    };

    /// The status and, when found, the solution of a search call.
    class GECODE_MODEL_EXPORT ModelSolveResult {
        friend struct ModelDetail::Access;
        std::optional<ModelSolution> _solution;
        Search::EndReason _end;
        Search::Statistics _statistics;
        ModelSolveResult(std::optional<ModelSolution> solution, Search::EndReason end,
                         const Search::Statistics& statistics) noexcept;

    public:
        /// Return whether a solution was found and why the search ended
        ModelSearchStatus status() const noexcept;
        /// Return the solution, sharing its space with the result; throws
        /// ModelInvalidState when none was found
        ModelSolution solution() const;
        /// Return the statistics of the engine when the search ended
        Search::Statistics statistics() const noexcept;
    };

    /**
     * \brief Single-pass lazy range over the solutions of one search
     *
     * Searches only when an iterator is dereferenced or compared with end().
     * The stop object and tracer of its options must outlive the range, and
     * yielded solutions outlive it. Moving it invalidates its iterators.
     * After an exception from the search, it may only be destroyed.
     */
    class GECODE_MODEL_EXPORT ModelSolutions {
        friend struct ModelDetail::Access;
        /// Where the range stands relative to its engine
        enum class Cursor : unsigned char {
            Pending, ///< The next solution is requested but not searched yet
            Current, ///< The current solution is searched
            Ended    ///< The engine returned no further solution
        };
        std::unique_ptr<Search::Base<ModelSpace>> _engine;
        std::optional<ModelSolution> _current;
        Cursor _cursor = Cursor::Pending;
        ModelSolutionStatus _found = ModelSolutionStatus::None;
        explicit ModelSolutions(std::unique_ptr<Search::Base<ModelSpace>> engine) noexcept;
        /// Search the requested solution, if any
        void fetch_pending();
        /// Return the current solution; throws ModelInvalidState at the end
        const ModelSolution& current();
        /// Test whether the engine has no further solution
        bool ended();
        /// Request the next solution
        void advance();

    public:
        /// Input iterator over the solutions of a ModelSolutions range
        class iterator {
            friend class ModelSolutions;
            ModelSolutions* _range;
            explicit iterator(ModelSolutions& range) noexcept : _range(&range) {}
            /// Test whether the search has ended, searching if needed
            bool
            at_end() const {
                return _range->ended();
            }

        public:
            /// The iterator category
            using iterator_concept = std::input_iterator_tag;
            /// The element type
            using value_type = ModelSolution;
            /// The difference type
            using difference_type = std::ptrdiff_t;
            /// Construct an iterator that refers to no range
            iterator() noexcept : _range(nullptr) {}
            /// Return the current solution, searching it if needed. The
            /// reference is valid until the range advances; copy the solution
            /// to keep it.
            const ModelSolution&
            operator*() const {
                return _range->current();
            }
            /// Request the next solution
            iterator&
            operator++() {
                _range->advance();
                return *this;
            }
            /// Request the next solution
            void
            operator++(int) {
                _range->advance();
            }
            /// Test whether the search has ended, searching if needed
            friend bool
            operator==(const iterator& i, std::default_sentinel_t) {
                return i.at_end();
            }
        };
        /// Move constructor
        ModelSolutions(ModelSolutions&&) noexcept = default;
        /// Move assignment
        ModelSolutions& operator=(ModelSolutions&&) noexcept = default;
        /// Destructor
        ~ModelSolutions() = default;
        /// Return an iterator at the current position; does not search
        iterator
        begin() noexcept {
            return iterator(*this);
        }
        /// Return the end sentinel
        std::default_sentinel_t
        end() const noexcept {
            return std::default_sentinel;
        }
        /// Return whether a solution has been found and why the search ended
        ModelSearchStatus status() const;
        /// Return the statistics of the engine
        Search::Statistics statistics() const;
    };

    /**
     * \brief Return the first solution of \a compiled, or none
     *
     * Searches with DFS, or with BAB when the model declares an objective;
     * \a options pass to the engine unchanged except that the root is always
     * cloned. Throws ModelInvalidState for an empty artifact and for a
     * solution that leaves an integer, lexicographic or float objective
     * unassigned. With more than one thread, such a solution terminates the
     * program instead.
     */
    [[nodiscard]] GECODE_MODEL_EXPORT ModelSolveResult solve(const CompiledModel& compiled,
                                                             const Search::Options& options = Search::Options::def);
    /**
     * \brief Return the best solution of \a compiled, or none
     *
     * With an objective, returns the last BAB incumbent. Exhausted proves
     * optimality under the declared improvement rule when the branchings
     * try every value. A positive float step can skip smaller improvements.
     * Without an objective every solution is best, so this returns the first.
     * Engine, options and errors are as for solve().
     */
    [[nodiscard]] GECODE_MODEL_EXPORT ModelSolveResult
    solve_best(const CompiledModel& compiled, const Search::Options& options = Search::Options::def);
    /**
     * \brief Return a lazy range over the solutions of \a compiled
     *
     * With an objective each solution is better than the one before.
     * Engine, options and errors are as for solve().
     */
    [[nodiscard]] GECODE_MODEL_EXPORT ModelSolutions solutions(const CompiledModel& compiled,
                                                               const Search::Options& options = Search::Options::def);

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
