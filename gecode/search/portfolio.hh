/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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
 */

#ifndef GECODE_SEARCH_PORTFOLIO_HH
#define GECODE_SEARCH_PORTFOLIO_HH

#include <gecode/search.hh>

#include <functional>
#include <memory>

#ifdef GECODE_HAS_THREADS

namespace Gecode::Search {

    /**
     * \brief %Exception: Invalid portfolio asset or use of a portfolio
     * \ingroup FuncThrowSearch
     */
    class GECODE_SEARCH_EXPORT InvalidPortfolio : public Exception {
    public:
        /// Initialize with location \a l
        InvalidPortfolio(const char* l);
    };

    /**
     * \brief What a portfolio searches for
     * \ingroup TaskModelSearch
     */
    enum class PortfolioIntent : unsigned char {
        /// Return every solution found by any asset
        Satisfaction,
        /// Return strictly improving solutions, compared with Space::compare()
        Optimization,
    };

    /**
     * \brief Search running inside a portfolio
     *
     * The portfolio calls next() one call at a time on a pooled thread, and
     * may call adopt() and hold() from other threads while next() runs. Its
     * candidates are solutions of the same problem as those of the other
     * assets. As exhaustion ends the whole portfolio, an asset publishes
     * Publication::Kind::Exhausted only if it searched the whole problem and
     * published every solution (in optimization, every solution better than
     * the ones it adopted or published). An asset searching only part of the
     * problem publishes Publication::Kind::Ended instead.
     *
     * To pause, the portfolio calls hold() and makes the stop object of the
     * asset's options fire until it calls release(), before it calls next()
     * again. The current call of next() must then return
     * Publication::Kind::Stopped soon, as when a limit of the asset's own
     * fires. The portfolio calls next() again to continue the search.
     *
     * \ingroup TaskModelSearch
     */
    class GECODE_SEARCH_EXPORT PortfolioAsset {
    public:
        /**
         * \brief Result of one call of next()
         *
         * Move-only; a candidate is owned by the publication until released.
         */
        class GECODE_SEARCH_EXPORT Publication {
        public:
            /// Kind of a publication
            enum class Kind : unsigned char {
                /// A solution
                Candidate,
                /// The asset searched its whole space, which proves the outcome
                Exhausted,
                /// The asset was stopped and can continue
                Stopped,
                /// The asset ended for good without proof
                Ended,
            };
            /// Publication that the asset ended for good without proof
            Publication() noexcept = default;
            /// Publication of solution \a s (takes ownership)
            static Publication candidate(Space* s) noexcept;
            /// Publication that the asset searched its whole space
            static Publication exhausted() noexcept;
            /// Publication that the asset was stopped
            static Publication stopped() noexcept;
            /// Return the kind
            Kind kind() const noexcept;
            /// Release the candidate (nullptr for other kinds)
            Space* release() noexcept;

        private:
            /// The kind
            Kind k = Kind::Ended;
            /// The candidate
            std::unique_ptr<Space> s;
        };
        /// Search for the next publication
        virtual Publication next() = 0;
        /**
         * \brief Take note of a better solution \a s found by another asset
         *
         * Called in optimization only, while next() may run. \a s is valid
         * only during the call. The default ignores it.
         */
        virtual void adopt(const Space& s);
        /// Return statistics (after next() returns, maybe while hold() or adopt() runs)
        virtual Statistics statistics() const = 0;
        /**
         * \brief Make the current call of next() return soon, until release()
         *
         * The default does nothing, which suffices for an asset that checks
         * the stop object of its options.
         */
        virtual void hold() noexcept;
        /// End the hold, while next() does not run (the default does nothing)
        virtual void release() noexcept;
        /// Destructor
        virtual ~PortfolioAsset();
    };

    /**
     * \brief Create an asset searching with options \a o
     *
     * \a o carries the asset's stop object, its worker capacity in
     * Options::threads, and its WorkerControl. An engine built with \a o
     * attaches the control during construction, so the portfolio can move
     * workers to it.
     */
    using PortfolioAssetFactory = std::function<std::unique_ptr<PortfolioAsset>(const Options& o)>;

    /**
     * \brief Options for a portfolio
     * \ingroup TaskModelSearch
     */
    class PortfolioOptions {
    public:
        /// What the portfolio searches for
        PortfolioIntent intent = PortfolioIntent::Satisfaction;
        /// Worker budget, interpreted as Options::threads
        double threads = 1.0;
        /**
         * \brief Stop object for the whole portfolio
         *
         * It receives the sum over the assets of the largest statistics each
         * asset reported, field by field, except that the depth is the
         * maximum over the assets. As in Gecode's parallel engines,
         * each worker of a parallel asset reports its own statistics. It is
         * called concurrently by all assets.
         */
        Stop* stop = nullptr;
    };

    /**
     * \brief Statistics of a portfolio
     * \ingroup TaskModelSearch
     */
    class PortfolioStatistics {
    public:
        /// Search statistics summed over all assets
        Statistics search;
        /// Number of solutions returned by Portfolio::next()
        unsigned long long int solutions = 0;
    };

    /**
     * \brief Statistics of one asset in a portfolio
     * \ingroup TaskModelSearch
     */
    class PortfolioAssetStatistics {
    public:
        /// Search statistics from the asset's last publication
        Statistics search;
        /// Number of its solutions returned by Portfolio::next()
        unsigned long long int solutions = 0;
        /// Number of workers currently requested for it (zero once finished)
        unsigned int workers = 0;
        /// Whether it ended for good without proof
        bool finished = false;
    };

    /**
     * \brief Cooperative portfolio of search assets
     *
     * Needs thread support (GECODE_HAS_THREADS). Assets are added with add(),
     * created at the first call of next(), and then run concurrently on
     * pooled threads over one worker budget (PortfolioOptions::threads).
     * Each asset starts with one worker, so a portfolio uses at least as many
     * workers as it has assets. Each further worker of the budget, and each
     * worker of an asset that ends for good, goes to the asset with the
     * fewest workers per share that can take one (the earlier asset on
     * ties). An asset takes at most budget - (assets - 1) workers, the worker
     * capacity in its options; engines park the workers beyond the requested
     * ones as idle threads.
     *
     * In satisfaction, every solution found by any asset is returned, so a
     * solution can be returned more than once. In optimization, a solution is
     * returned only if Space::compare() finds it better than the current
     * solution, and it is then passed to the other assets with
     * PortfolioAsset::adopt(). Search::Incomparable is thrown for
     * incomparable solutions. Unlike Search::Base<T>, next() returns an
     * untyped Space*.
     *
     * When stop() is called or the stop object fires, next() pauses all
     * assets and returns nullptr with EndReason::Limit. An asset stopped by a
     * limit of its own is parked and keeps its workers; when every asset that
     * has not ended is parked, next() also returns nullptr with
     * EndReason::Limit. Calling next() again resumes the paused and parked
     * assets with the same workers and current solution, so stop objects
     * must be reset first. The run ends for good when an asset publishes
     * PortfolioAsset::Publication::Kind::Exhausted (EndReason::Exhausted), or
     * when every asset ended for good (EndReason::Incomplete). Exhaustion of
     * an asset proves the outcome, and candidates still pending from other
     * assets may be discarded. If an asset throws, next() stops all assets
     * and rethrows, and the run ends with EndReason::Incomplete.
     *
     * \ingroup TaskModelSearch
     */
    class GECODE_SEARCH_EXPORT Portfolio {
    private:
        class Run;
        /// The run state
        std::unique_ptr<Run> run;

    public:
        /**
         * \brief Initialize with options \a o
         *
         * Throws InvalidPortfolio for a non-finite PortfolioOptions::threads.
         */
        explicit Portfolio(const PortfolioOptions& o = PortfolioOptions());
        /**
         * \brief Add the asset created by \a factory with worker \a share
         *
         * \a factory is called when the run starts, at the first call of
         * next() with assets, which throws InvalidPortfolio when it returns no
         * asset. Throws InvalidPortfolio once the run has started, for an
         * empty \a factory, or for a share that is not positive. A call of
         * next() that throws NoAssets does not start the run.
         */
        void add(const PortfolioAssetFactory& factory, double share = 1.0);
        /**
         * \brief Add an asset running the engine of \a builder on a clone of \a root
         *
         * The engine is built at the first call of next() with the builder's
         * options, except that the portfolio supplies the worker capacity, the
         * WorkerControl and the stop object; the builder's stop object parks
         * only this asset. In optimization, a best-solution engine adopts the
         * other assets' solutions through Engine::constrain(). As exhaustion of
         * the engine ends the run, it must search the whole problem. The
         * portfolio deletes \a builder.
         *
         * Throws InvalidPortfolio as add(const PortfolioAssetFactory&,double)
         * does and for a null \a root or \a builder, MixedBest for a
         * best-solution builder in satisfaction, and WorkerControlInUse for a
         * builder that rejects a WorkerControl: one with an engaged
         * WorkerControl, or one with Options::assets above one, as PBS.
         */
        void add(std::unique_ptr<Space> root, Builder* builder, double share = 1.0);
        /// Return the next solution, or nullptr when paused or ended (throws NoAssets without assets)
        Space* next();
        /// Make the current or next call of next() pause the run; safe to call from any thread
        void stop();
        /// Return the last solution returned by next(), or nullptr
        const Space* current_solution() const noexcept;
        /// Return the index of the asset that found current_solution(), if that is not nullptr
        unsigned int last_solution_source() const noexcept;
        /// Return the number of assets
        unsigned int assets() const noexcept;
        /// Return statistics; safe to call from any thread
        PortfolioStatistics statistics() const;
        /// Return statistics of asset \a i, in the order of add(); safe to call from any thread
        PortfolioAssetStatistics statistics(unsigned int i) const;
        /// Return why the last call of next() returned nullptr
        EndReason end_reason() const noexcept;
        /// Stop all assets and wait for their threads
        ~Portfolio();
        /// Disallow copy constructor
        Portfolio(const Portfolio&) = delete;
        /// Disallow assignment operator
        Portfolio& operator=(const Portfolio&) = delete;
    };

} // namespace Gecode::Search

#endif

#endif

// STATISTICS: search-other
