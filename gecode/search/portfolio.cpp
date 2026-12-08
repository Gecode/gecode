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

#include <gecode/search/portfolio.hh>

#ifdef GECODE_HAS_THREADS

#include <algorithm>
#include <atomic>
#include <cmath>
#include <exception>
#include <limits>

namespace Gecode::Search {

    InvalidPortfolio::InvalidPortfolio(const char* l) : Exception(l, "Invalid portfolio asset or use") {}

    PortfolioAsset::Publication
    PortfolioAsset::Publication::candidate(Space* s) noexcept {
        Publication p;
        p.k = Kind::Candidate;
        p.s.reset(s);
        return p;
    }

    PortfolioAsset::Publication
    PortfolioAsset::Publication::exhausted() noexcept {
        Publication p;
        p.k = Kind::Exhausted;
        return p;
    }

    PortfolioAsset::Publication
    PortfolioAsset::Publication::stopped() noexcept {
        Publication p;
        p.k = Kind::Stopped;
        return p;
    }

    PortfolioAsset::Publication::Kind
    PortfolioAsset::Publication::kind() const noexcept {
        return k;
    }

    Space*
    PortfolioAsset::Publication::release() noexcept {
        return s.release();
    }

    void
    PortfolioAsset::adopt(const Space&) {}

    void
    PortfolioAsset::hold() noexcept {}

    void
    PortfolioAsset::release() noexcept {}

    PortfolioAsset::~PortfolioAsset() = default;

    namespace {

        using Publication = PortfolioAsset::Publication;

        /// Raise \a a to at least \a v
        template <class T>
        void
        raise_max(std::atomic<T>& a, T v) {
            T c = a.load(std::memory_order_relaxed);
            while ((c < v) && !a.compare_exchange_weak(c, v, std::memory_order_relaxed)) {
            }
        }

        /// Largest statistics reported by an asset, field by field
        class Peak {
        private:
            std::atomic<unsigned long long int> propagate{0U};
            std::atomic<unsigned long long int> fail{0U};
            std::atomic<unsigned long long int> node{0U};
            std::atomic<unsigned long int> depth{0U};
            std::atomic<unsigned long int> restart{0U};
            std::atomic<unsigned long int> nogood{0U};

        public:
            /// Raise each field to at least the one of \a s
            void
            raise(const Statistics& s) {
                raise_max(propagate, s.propagate);
                raise_max(fail, s.fail);
                raise_max(node, s.node);
                raise_max(depth, s.depth);
                raise_max(restart, s.restart);
                raise_max(nogood, s.nogood);
            }
            /// Return the statistics
            Statistics
            load() const {
                Statistics s;
                s.propagate = propagate.load(std::memory_order_relaxed);
                s.fail = fail.load(std::memory_order_relaxed);
                s.node = node.load(std::memory_order_relaxed);
                s.depth = depth.load(std::memory_order_relaxed);
                s.restart = restart.load(std::memory_order_relaxed);
                s.nogood = nogood.load(std::memory_order_relaxed);
                return s;
            }
        };

        /// Asset running an ordinary search engine
        class EngineAsset : public PortfolioAsset {
        private:
            /// Stop object of the engine
            class EngineStop : public Stop {
            private:
                /// The asset
                EngineAsset& asset;

            public:
                /// Initialize for \a a
                explicit EngineStop(EngineAsset& a) : asset(a) {}
                /// Whether the engine must stop
                bool
                stop(const Statistics& s, const Options& o) override {
                    return asset.check(s, o);
                }
            };
            /// The portfolio's stop object for this asset
            Stop* portfolio_stop;
            /// The builder's stop object, which parks this asset only
            Stop* limit;
            /// Whether the engine adopts other assets' solutions
            bool adopts;
            /// Whether a stop object fired during the current call of next()
            std::atomic<bool> fired;
            /// Whether an adopted solution waits for the engine
            std::atomic<bool> pending;
            /// Protects \a adopted
            Support::Mutex m;
            /// The newest adopted solution
            std::unique_ptr<Space> adopted;
            /// The engine's stop object
            EngineStop engine_stop;
            /// The engine
            std::unique_ptr<Engine> engine;

            /// Whether the engine must stop: also to adopt a solution
            bool
            check(const Statistics& s, const Options& o) {
                if (fired.load(std::memory_order_acquire))
                    return true;
                if (portfolio_stop->stop(s, o) || ((limit != nullptr) && limit->stop(s, o))) {
                    fired.store(true, std::memory_order_release);
                    return true;
                }
                return pending.load(std::memory_order_acquire);
            }
            /// Constrain the engine with the newest adopted solution
            void
            constrain_adopted() {
                std::unique_ptr<Space> s;
                {
                    Support::Lock l(m);
                    s = std::move(adopted);
                    pending.store(false, std::memory_order_release);
                }
                if (s)
                    engine->constrain(*s);
            }

        public:
            /// Build the engine of \a b on a clone of \a root with portfolio options \a o
            EngineAsset(Space& root, Builder& b, const Options& o, bool adopts0)
                : portfolio_stop(o.stop), limit(b.options().stop), adopts(adopts0), fired(false), pending(false),
                  engine_stop(*this) {
                Options& bo = b.options();
                bo.stop = &engine_stop;
                bo.threads = o.threads;
                bo.worker_control = o.worker_control;
                bo.clone = true;
                engine.reset(b(&root));
                if (!engine)
                    throw InvalidPortfolio("Portfolio::next");
            }
            Publication
            next() override {
                // A worker may fire after the previous call returned; the stop objects fire again if still due
                fired.store(false, std::memory_order_release);
                for (;;) {
                    constrain_adopted();
                    // The engine resumes after a stop that ended in EndReason::Limit
                    if (Space* s = engine->next())
                        return Publication::candidate(s);
                    const EndReason r = engine->end_reason();
                    if (r == EndReason::Exhausted)
                        return Publication::exhausted();
                    if (r != EndReason::Limit)
                        return Publication();
                    // Continue only if paused to adopt a solution
                    if (fired.load(std::memory_order_acquire) || !pending.load(std::memory_order_acquire))
                        return Publication::stopped();
                }
            }
            void
            adopt(const Space& s) override {
                if (!adopts)
                    return;
                std::unique_ptr<Space> c(s.clone());
                Support::Lock l(m);
                adopted = std::move(c);
                pending.store(true, std::memory_order_release);
            }
            Statistics
            statistics() const override {
                return engine->statistics();
            }
        };

    } // namespace

    class Portfolio::Run {
    public:
        /// Stop object of one asset
        class AssetStop : public Stop {
        private:
            /// The run
            Run& run;
            /// The asset's index
            unsigned int index;

        public:
            /// Initialize for asset \a i of \a r
            AssetStop(Run& r, unsigned int i) : run(r), index(i) {}
            /// Whether the asset must stop
            bool
            stop(const Statistics& s, const Options& o) override {
                return run.must_stop(index, s, o);
            }
        };
        /// Signals that a runner may be submitted again (initially signalled)
        class Completion : public Support::Terminator {
        private:
            /// The event
            Support::Event done;

        public:
            /// Initialize as completed
            Completion() {
                done.signal();
            }
            /// Signal completion
            void
            terminated() override {
                done.signal();
            }
            /// Wait for completion and consume the signal
            void
            wait() {
                done.wait();
            }
        };
        /// One asset, run by a pooled thread for each call of PortfolioAsset::next()
        class Runner : public Support::Runnable {
        public:
            /// The run
            Run& owner;
            /// Index in the plan
            unsigned int index;
            /// Stop object passed to the asset
            AssetStop stop;
            /// Worker control passed to the asset
            WorkerControl control;
            /// Share of the worker budget
            double share;
            /// \name What creates the asset when the run starts
            //@{
            /// The factory (empty for an engine)
            PortfolioAssetFactory factory;
            /// The root of the engine
            std::unique_ptr<Space> root;
            /// The builder of the engine
            std::unique_ptr<Builder> builder;
            /// Whether the engine adopts other assets' solutions
            bool adopts = false;
            //@}
            /// The asset
            std::unique_ptr<PortfolioAsset> asset;
            /// Completion of the last submission
            Completion completion;
            /// Largest number of workers the asset can take
            unsigned int capacity = 1U;
            /// Whether the asset is parked (coordinator only)
            bool parked = false;
            /// \name Guarded by Run::m
            //@{
            /// Number of requested workers
            unsigned int workers = 1U;
            /// Whether a call of PortfolioAsset::next() runs or is about to
            bool busy = false;
            /// Whether a publication waits for the coordinator
            bool posted = false;
            /// Whether the asset ended for good without proof
            bool finished = false;
            /// The waiting publication
            Publication publication;
            /// Exception thrown by the asset
            std::exception_ptr error;
            /// Statistics from the last publication
            Statistics statistics;
            /// Number of returned solutions
            unsigned long long int solutions = 0;
            //@}
            /// Largest statistics reported by the asset
            Peak peak;
            /// Initialize as asset \a i of \a r with \a share
            Runner(Run& r, unsigned int i, double share0)
                : Support::Runnable(false), owner(r), index(i), stop(r, i), control(1U), share(share0) {}
            /// Return the completion
            Support::Terminator*
            terminator() const override {
                return const_cast<Completion*>(&completion);
            }
            /// Call PortfolioAsset::next() once
            void
            run() override {
                owner.work(*this);
            }
        };
        /// Phases of a run
        enum class Phase : unsigned char { Adding, Running, Paused, Ended };

        /// The options
        PortfolioOptions opt;
        /// The current phase (coordinator only)
        Phase phase = Phase::Adding;
        /// Why the last next() returned nullptr (coordinator only)
        EndReason end = EndReason::NotEnded;
        /// Protects the runners' guarded members, \a n and \a solutions
        mutable Support::Mutex m;
        /// Signals the coordinator about publications and stop requests
        Support::Event wake;
        /// The runners in plan order
        Support::DynamicArray<Runner*, Heap> runners;
        /// Number of runners (fixed once the run starts)
        unsigned int n = 0U;
        /// Whether stop() was called (consumed by a pause)
        std::atomic<bool> halt;
        /// Whether the stop object fired (consumed by a pause)
        std::atomic<bool> fired;
        /// Whether all assets must hold while paused or ended
        std::atomic<bool> holding;
        /// The current solution (coordinator only)
        std::unique_ptr<Space> current;
        /// Index of the asset that found the current solution
        unsigned int source = 0U;
        /// Number of returned solutions
        unsigned long long int solutions = 0;
        /// Index of the last runner taken from
        unsigned int last = 0U;

        /// Initialize with options \a o
        explicit Run(const PortfolioOptions& o) : opt(o), runners(heap), halt(false), fired(false), holding(false) {}
        /// Delete the runners once their threads are done with them
        ~Run() {
            for (unsigned int i = 0U; i < n; i++) {
                runner(i).completion.wait();
                delete &runner(i);
            }
        }
        Run(const Run&) = delete;
        Run& operator=(const Run&) = delete;

        /// Return runner \a i (never resizes \a runners)
        Runner&
        runner(unsigned int i) const {
            return *runners[i];
        }
        /// Whether a pause was requested
        bool
        requested() const {
            return halt.load(std::memory_order_acquire) || fired.load(std::memory_order_acquire);
        }
        /// Whether asset \a i with statistics \a s and options \a o must stop
        bool
        must_stop(unsigned int i, const Statistics& s, const Options& o) {
            if (holding.load(std::memory_order_acquire) || requested())
                return true;
            if (opt.stop == nullptr)
                return false;
            runner(i).peak.raise(s);
            Statistics total;
            for (unsigned int j = 0U; j < n; j++)
                total += runner(j).peak.load();
            if (!opt.stop->stop(total, o))
                return false;
            fired.store(true, std::memory_order_release);
            return true;
        }
        /// Return the worker budget
        unsigned int
        budget() const {
            Options o;
            o.threads = opt.threads;
            // Clamp first, as converting an out-of-range value is undefined
            const double max = static_cast<double>(std::numeric_limits<unsigned int>::max());
            return static_cast<unsigned int>(std::clamp(o.expand().threads, 1.0, max));
        }
        /// Return a runner with \a share for the next asset
        std::unique_ptr<Runner>
        prepare(double share) {
            if ((phase != Phase::Adding) || !std::isfinite(share) || (share <= 0.0))
                throw InvalidPortfolio("Portfolio::add");
            return std::make_unique<Runner>(*this, n, share);
        }
        /// Add runner \a r
        void
        insert(std::unique_ptr<Runner> r) {
            Support::Lock l(m);
            Runner*& slot = runners[n];
            slot = r.release();
            n++;
        }
        /// Create the asset of \a r
        void
        create(Runner& r) {
            Options o;
            // Every other asset keeps at least one worker
            const unsigned int b = budget();
            o.threads = (b > n) ? (b - (n - 1U)) : 1U;
            o.stop = &r.stop;
            o.worker_control = r.control;
            if (r.factory)
                r.asset = r.factory(o);
            else
                r.asset = std::make_unique<EngineAsset>(*r.root, *r.builder, o, r.adopts);
            if (!r.asset)
                throw InvalidPortfolio("Portfolio::next");
            r.factory = nullptr;
            r.root.reset();
            r.builder.reset();
        }
        /// Request \a free more workers, preferring the fewest workers per share
        void
        distribute(unsigned int free) {
            Support::Lock l(m);
            for (; free > 0U; free--) {
                Runner* best = nullptr;
                for (unsigned int i = 0U; i < n; i++) {
                    Runner* r = &runner(i);
                    // Ratios rather than cross-products, which overflow for huge shares
                    if (!r->finished && (r->workers < r->capacity) &&
                        ((best == nullptr) || (r->workers / r->share < best->workers / best->share)))
                        best = r;
                }
                if (best == nullptr)
                    break;
                best->workers++;
            }
            for (unsigned int i = 0U; i < n; i++) {
                Runner* r = &runner(i);
                if (!r->finished && (r->control.requested() != r->workers))
                    r->control.request(r->workers);
            }
        }
        /// Run one call of PortfolioAsset::next() of \a r on a pooled thread
        void
        submit(Runner& r) {
            r.completion.wait();
            {
                Support::Lock l(m);
                r.busy = true;
            }
            try {
                Support::Thread::run(&r);
            } catch (...) {
                {
                    Support::Lock l(m);
                    r.busy = false;
                }
                r.completion.terminated();
                throw;
            }
        }
        /// Create and start all assets
        void
        start() {
            phase = Phase::Running;
            for (unsigned int i = 0U; i < n; i++) {
                create(runner(i));
                runner(i).capacity = std::max(1U, runner(i).control.capacity());
            }
            const unsigned int b = budget();
            distribute((b > n) ? (b - n) : 0U);
            for (unsigned int i = 0U; i < n; i++)
                submit(runner(i));
        }
        /// Resume the paused and parked assets with the same worker allocation
        void
        resume() {
            phase = Phase::Running;
            end = EndReason::NotEnded;
            // No call of PortfolioAsset::next() runs, so the assets can be released
            for (unsigned int i = 0U; i < n; i++)
                if (!runner(i).finished)
                    runner(i).asset->release();
            holding.store(false, std::memory_order_release);
            for (unsigned int i = 0U; i < n; i++) {
                Runner& r = runner(i);
                r.parked = false;
                bool idle;
                {
                    Support::Lock l(m);
                    idle = !r.finished && !r.busy && !r.posted;
                }
                if (idle)
                    submit(r);
            }
        }
        /// Call PortfolioAsset::next() of \a r and post the result
        void
        work(Runner& r) {
            Publication p;
            std::exception_ptr e;
            Statistics s;
            try {
                p = r.asset->next();
                s = r.asset->statistics();
            } catch (...) {
                e = std::current_exception();
            }
            if (!e)
                r.peak.raise(s);
            {
                Support::Lock l(m);
                r.publication = std::move(p);
                r.error = e;
                if (!e)
                    r.statistics = s;
                r.posted = true;
                r.busy = false;
            }
            wake.signal();
        }
        /// Wait for a publication and take it into \a p and \a e, or return nullptr when a pause is requested
        Runner*
        take(Publication& p, std::exception_ptr& e) {
            for (;;) {
                {
                    Support::Lock l(m);
                    if (requested())
                        return nullptr;
                    // Take from the runners in turn, so none is starved
                    for (unsigned int k = 1U; k <= n; k++) {
                        const unsigned int i = (last + k) % n;
                        Runner* r = &runner(i);
                        if (r->posted) {
                            last = i;
                            p = std::move(r->publication);
                            e = r->error;
                            r->posted = false;
                            return r;
                        }
                    }
                }
                wake.wait();
            }
        }
        /// Accept candidate \a c of \a r, or return nullptr if it is no improvement
        Space*
        accept(Runner& r, std::unique_ptr<Space> c) {
            if (!c || (c->status() != SS_SOLVED))
                throw InvalidPortfolio("Portfolio::next");
            bool better = true;
            if ((opt.intent == PortfolioIntent::Optimization) && current) {
                const SpaceComparison sc = c->compare(*current);
                if (sc == SpaceComparison::Incomparable)
                    throw Incomparable("Portfolio::next");
                better = (sc == SpaceComparison::Better);
            }
            if (!better) {
                submit(r);
                return nullptr;
            }
            std::unique_ptr<Space> copy(c->clone());
            if (opt.intent == PortfolioIntent::Optimization)
                for (unsigned int i = 0U; i < n; i++)
                    if ((&runner(i) != &r) && !runner(i).finished)
                        runner(i).asset->adopt(*copy);
            submit(r);
            // Nothing below throws, so only returned solutions are recorded
            current = std::move(copy);
            source = r.index;
            Support::Lock l(m);
            r.solutions++;
            solutions++;
            return c.release();
        }
        /// Retire \a r and move its workers
        void
        retire(Runner& r) {
            unsigned int freed;
            {
                Support::Lock l(m);
                r.finished = true;
                freed = r.workers;
                r.workers = 0U;
            }
            distribute(freed);
        }
        /// Whether an asset has not ended
        bool
        alive() const {
            for (unsigned int i = 0U; i < n; i++)
                if (!runner(i).finished)
                    return true;
            return false;
        }
        /// Whether an asset has neither ended nor been parked
        bool
        active() const {
            for (unsigned int i = 0U; i < n; i++)
                if (!runner(i).finished && !runner(i).parked)
                    return true;
            return false;
        }
        /**
         * \brief Make all assets hold, and wait until no call of PortfolioAsset::next() runs
         *
         * Every asset that is not finished is resubmitted on resume, so a
         * waiting Publication::Kind::Stopped is dropped, whatever caused it.
         */
        void
        quiesce() {
            holding.store(true, std::memory_order_release);
            for (unsigned int i = 0U; i < n; i++) {
                Runner& r = runner(i);
                bool busy;
                {
                    Support::Lock l(m);
                    busy = r.busy;
                }
                // PortfolioAsset::hold() runs user code, so call it without holding m
                if (busy)
                    r.asset->hold();
            }
            for (;;) {
                bool busy = false;
                {
                    Support::Lock l(m);
                    for (unsigned int i = 0U; i < n; i++)
                        busy = busy || runner(i).busy;
                }
                if (!busy)
                    break;
                wake.wait();
            }
            {
                Support::Lock l(m);
                for (unsigned int i = 0U; i < n; i++) {
                    Runner& r = runner(i);
                    if (r.posted && !r.error && (r.publication.kind() == Publication::Kind::Stopped))
                        r.posted = false;
                }
            }
            // Consume the requests that caused this pause
            halt.store(false, std::memory_order_release);
            fired.store(false, std::memory_order_release);
        }
        /// Take an exception posted by an asset, or return nullptr (after quiesce())
        std::exception_ptr
        take_error() {
            Support::Lock l(m);
            for (unsigned int i = 0U; i < n; i++) {
                Runner& r = runner(i);
                if (r.posted && r.error) {
                    r.posted = false;
                    return r.error;
                }
            }
            return nullptr;
        }
        /// Pause the run
        void
        pause() {
            quiesce();
            // An asset may have thrown in answer to stop()
            if (std::exception_ptr e = take_error())
                std::rethrow_exception(e);
            phase = Phase::Paused;
            end = EndReason::Limit;
        }
        /// End the run with \a reason
        void
        finish(EndReason reason) {
            if (phase == Phase::Ended)
                return;
            quiesce();
            phase = Phase::Ended;
            end = reason;
            // Destroy without holding m, as a space destructor may call statistics()
            for (unsigned int i = 0U; i < n; i++) {
                Publication discarded;
                {
                    Support::Lock l(m);
                    discarded = std::move(runner(i).publication);
                    runner(i).posted = false;
                }
            }
        }
    };

    Portfolio::Portfolio(const PortfolioOptions& o) : run(std::make_unique<Run>(o)) {
        if (!std::isfinite(o.threads))
            throw InvalidPortfolio("Portfolio::Portfolio");
    }

    void
    Portfolio::add(const PortfolioAssetFactory& factory, double share) {
        if (!factory)
            throw InvalidPortfolio("Portfolio::add");
        std::unique_ptr<Run::Runner> r = run->prepare(share);
        r->factory = factory;
        run->insert(std::move(r));
    }

    void
    Portfolio::add(std::unique_ptr<Space> root, Builder* builder, double share) {
        std::unique_ptr<Builder> b(builder);
        if (!root || !b)
            throw InvalidPortfolio("Portfolio::add");
        if ((run->opt.intent == PortfolioIntent::Satisfaction) && b->best())
            throw MixedBest("Portfolio::add");
        // PBS with several assets rejects a WorkerControl
        if (b->options().worker_control.engaged() || (b->options().assets > 1U))
            throw WorkerControlInUse("Portfolio::add");
        std::unique_ptr<Run::Runner> r = run->prepare(share);
        r->adopts = (run->opt.intent == PortfolioIntent::Optimization) && b->best();
        r->root = std::move(root);
        r->builder = std::move(b);
        run->insert(std::move(r));
    }

    Space*
    Portfolio::next() {
        Run& r = *run;
        if (r.phase == Run::Phase::Ended)
            return nullptr;
        if ((r.phase == Run::Phase::Adding) && (r.n == 0U))
            throw NoAssets("Portfolio::next");
        try {
            if (r.phase == Run::Phase::Adding)
                r.start();
            else if (r.phase == Run::Phase::Paused)
                r.resume();
            for (;;) {
                Publication p;
                std::exception_ptr e;
                Run::Runner* q = r.take(p, e);
                if (q == nullptr) {
                    r.pause();
                    return nullptr;
                }
                if (e)
                    std::rethrow_exception(e);
                switch (p.kind()) {
                case Publication::Kind::Candidate:
                    if (Space* s = r.accept(*q, std::unique_ptr<Space>(p.release())))
                        return s;
                    continue;
                case Publication::Kind::Exhausted:
                    // An exception from another asset still prevails
                    r.quiesce();
                    if (std::exception_ptr f = r.take_error())
                        std::rethrow_exception(f);
                    r.finish(EndReason::Exhausted);
                    return nullptr;
                case Publication::Kind::Stopped:
                    q->parked = true;
                    break;
                case Publication::Kind::Ended:
                    r.retire(*q);
                    break;
                }
                if (!r.active()) {
                    if (r.alive())
                        r.pause();
                    else
                        r.finish(EndReason::Incomplete);
                    return nullptr;
                }
            }
        } catch (...) {
            r.finish(EndReason::Incomplete);
            throw;
        }
    }

    void
    Portfolio::stop() {
        run->halt.store(true, std::memory_order_release);
        run->wake.signal();
    }

    const Space*
    Portfolio::current_solution() const noexcept {
        return run->current.get();
    }

    unsigned int
    Portfolio::last_solution_source() const noexcept {
        return run->source;
    }

    unsigned int
    Portfolio::assets() const noexcept {
        Support::Lock l(run->m);
        return run->n;
    }

    PortfolioStatistics
    Portfolio::statistics() const {
        Support::Lock l(run->m);
        PortfolioStatistics s;
        for (unsigned int i = 0U; i < run->n; i++)
            s.search += run->runner(i).statistics;
        s.solutions = run->solutions;
        return s;
    }

    PortfolioAssetStatistics
    Portfolio::statistics(unsigned int i) const {
        Support::Lock l(run->m);
        if (i >= run->n)
            throw InvalidPortfolio("Portfolio::statistics");
        const Run::Runner& r = run->runner(i);
        PortfolioAssetStatistics s;
        s.search = r.statistics;
        s.solutions = r.solutions;
        s.workers = r.workers;
        s.finished = r.finished;
        return s;
    }

    EndReason
    Portfolio::end_reason() const noexcept {
        return run->end;
    }

    Portfolio::~Portfolio() {
        run->finish(EndReason::Incomplete);
    }

} // namespace Gecode::Search

#endif

// STATISTICS: search-other
