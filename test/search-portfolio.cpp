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

#include <gecode/minimodel.hh>
#include <gecode/search/portfolio.hh>

#include "test/test.hh"

#ifdef GECODE_HAS_THREADS

#include <atomic>
#include <cfloat>
#include <chrono>
#include <cmath>
#include <condition_variable>
#include <limits>
#include <memory>
#include <mutex>
#include <set>
#include <thread>
#include <utility>
#include <vector>

namespace Test::SearchPortfolio {

    using namespace Gecode;
    using Search::Portfolio;
    using Search::PortfolioIntent;
    using Search::PortfolioOptions;
    using Publication = Search::PortfolioAsset::Publication;

    /// N-queens, with four solutions for n = 6 and none for n = 3
    class Queens : public Space {
    public:
        IntVarArray q;
        explicit Queens(int n) : q(*this, n, 0, n - 1) {
            distinct(*this, q);
            distinct(*this, IntArgs::create(n, 0, 1), q);
            distinct(*this, IntArgs::create(n, 0, -1), q);
            branch(*this, q, INT_VAR_NONE(), INT_VAL_MIN());
        }
        Queens(Queens& s) : Space(s) {
            q.update(*this, s.q);
        }
        Space*
        copy() override {
            return new Queens(*this);
        }
        /// Return the assignment, checking that it is a solution
        std::vector<int>
        solution() const {
            std::vector<int> v;
            v.reserve(q.size());
            for (const IntVar& x : q)
                v.push_back(x.val());
            for (int i = 0; i < q.size(); i++)
                for (int j = i + 1; j < q.size(); j++)
                    if ((v[i] == v[j]) || (v[i] + i == v[j] + j) || (v[i] - i == v[j] - j))
                        return {};
            return v;
        }
    };

    /// Minimize the sum of four distinct values in 0..5, with optimum 6
    class SmallSum : public IntMinimizeSpace {
    public:
        IntVarArray x;
        IntVar total;
        SmallSum() : x(*this, 4, 0, 5), total(*this, 0, 20) {
            distinct(*this, x);
            linear(*this, x, IRT_EQ, total);
            branch(*this, x, INT_VAR_NONE(), INT_VAL_MAX());
        }
        SmallSum(SmallSum& s) : IntMinimizeSpace(s) {
            x.update(*this, s.x);
            total.update(*this, s.total);
        }
        Space*
        copy() override {
            return new SmallSum(*this);
        }
        IntVar
        cost() const override {
            return total;
        }
    };

    /**
     * \brief Minimize whether n+1 pigeons need n+1 rather than n holes
     *
     * The first solution, with cost 1, is found without failure. Proving it
     * optimal refutes the pigeonhole problem, which value propagation cannot
     * do in reasonable time for n = 12. An optional counter tracks live spaces.
     */
    class Pigeons : public IntMinimizeSpace {
    public:
        IntVarArray p;
        IntVar extra;
        std::atomic<int>* live;
        explicit Pigeons(std::atomic<int>* live0 = nullptr, int n = 12)
            : p(*this, n + 1, 0, n), extra(*this, 0, 1), live(live0) {
            distinct(*this, p);
            for (int i = 0; i <= n; i++)
                linear(*this, IntArgs({1, -1}), IntVarArgs({p[i], extra}), IRT_LQ, n - 1);
            branch(*this, extra, INT_VAL_MAX());
            branch(*this, p, INT_VAR_NONE(), INT_VAL_MIN());
            if (live != nullptr)
                ++*live;
        }
        Pigeons(Pigeons& s) : IntMinimizeSpace(s), live(s.live) {
            p.update(*this, s.p);
            extra.update(*this, s.extra);
            if (live != nullptr)
                ++*live;
        }
        ~Pigeons() override {
            if (live != nullptr)
                --*live;
        }
        Pigeons(const Pigeons&) = delete;
        Pigeons& operator=(const Pigeons&) = delete;
        Space*
        copy() override {
            return new Pigeons(*this);
        }
        IntVar
        cost() const override {
            return extra;
        }
    };

    /// Return the cost of a solution of an IntMinimizeSpace
    static int
    cost_of(const Space* s) {
        return static_cast<const IntMinimizeSpace*>(s)->cost().val();
    }

    /// Call next() until the run ends; return the costs of the solutions
    static std::vector<int>
    costs(Portfolio& p) {
        std::vector<int> c;
        while (Space* s = p.next()) {
            c.push_back(cost_of(s));
            delete s;
        }
        return c;
    }

    /// Whether \a c is strictly decreasing and ends with \a optimum
    static bool
    improves_to(const std::vector<int>& c, int optimum) {
        for (std::size_t i = 1; i < c.size(); i++)
            if (c[i] >= c[i - 1])
                return false;
        return !c.empty() && (c.back() == optimum);
    }

    /// Whether calling \a f throws an exception of type \a E
    template <class E, class F>
    static bool
    raises(F f) {
        try {
            f();
        } catch (const E&) {
            return true;
        } catch (...) {
            return false;
        }
        return false;
    }

    /// Thread that joins when it goes out of scope, even when next() throws
    class JoiningThread {
    private:
        std::thread thread;

    public:
        JoiningThread() = default;
        template <class F>
        explicit JoiningThread(F f) : thread(std::move(f)) {}
        JoiningThread(const JoiningThread&) = delete;
        JoiningThread& operator=(const JoiningThread&) = delete;
        ~JoiningThread() {
            join();
        }
        /// Run \a f in the thread, which must not be running
        template <class F>
        void
        start(F f) {
            thread = std::thread(std::move(f));
        }
        void
        join() {
            if (thread.joinable())
                thread.join();
        }
    };

    /// Asset that waits until stopped or until \a done holds
    class WaitingAsset : public Search::PortfolioAsset {
    protected:
        /// Protects the state of derived classes
        std::mutex m;
        /// Signals changes
        std::condition_variable cv;
        /// Whether the asset holds
        bool halted = false;
        /// Counter of live assets (possibly nullptr)
        std::shared_ptr<std::atomic<int>> live;
        /// Nodes reported by statistics()
        std::atomic<unsigned long long int> nodes{0U};
        /// Whether to stop waiting (called with \a m locked)
        virtual bool
        done() {
            return false;
        }

    public:
        explicit WaitingAsset(std::shared_ptr<std::atomic<int>> live0 = nullptr) : live(std::move(live0)) {
            if (live)
                ++*live;
        }
        ~WaitingAsset() override {
            if (live)
                --*live;
        }
        WaitingAsset(const WaitingAsset&) = delete;
        WaitingAsset& operator=(const WaitingAsset&) = delete;
        Publication
        next() override {
            std::unique_lock l(m);
            cv.wait(l, [this] { return halted || done(); });
            if (done())
                return Publication();
            return Publication::stopped();
        }
        Search::Statistics
        statistics() const override {
            Search::Statistics s;
            s.node = nodes.load();
            return s;
        }
        void
        hold() noexcept override {
            {
                std::scoped_lock l(m);
                halted = true;
            }
            cv.notify_all();
        }
        void
        release() noexcept override {
            std::scoped_lock l(m);
            halted = false;
        }
    };

    /// Satisfaction returns every solution, then exhaustion proves there are no others
    class Satisfaction : public Test::Base {
    public:
        Satisfaction() : Base("Search::Portfolio::Satisfaction") {}
        bool
        run() override {
            PortfolioOptions o;
            o.threads = 2.0;
            Portfolio p(o);
            p.add(std::make_unique<Queens>(6), dfs<Queens>());
            p.add(std::make_unique<Queens>(6), dfs<Queens>());
            std::set<std::vector<int>> found;
            unsigned long long int returned = 0;
            while (Space* s = p.next()) {
                std::vector<int> v = static_cast<Queens*>(s)->solution();
                delete s;
                if (v.empty())
                    return false;
                found.insert(v);
                returned++;
            }
            return (found.size() == 4U) && (p.end_reason() == Search::EndReason::Exhausted) &&
                   (p.statistics().solutions == returned) &&
                   (p.statistics(0).solutions + p.statistics(1).solutions == returned) && (p.next() == nullptr);
        }
    };

    /// Optimization returns strictly improving solutions and proves the last one optimal
    class Optimization : public Test::Base {
    public:
        Optimization() : Base("Search::Portfolio::Optimization") {}
        bool
        run() override {
            PortfolioOptions o;
            o.intent = PortfolioIntent::Optimization;
            o.threads = 2.0;
            Portfolio p(o);
            p.add(std::make_unique<SmallSum>(), bab<SmallSum>());
            p.add(std::make_unique<SmallSum>(), bab<SmallSum>());
            std::vector<int> c = costs(p);
            return improves_to(c, 6) && (p.end_reason() == Search::EndReason::Exhausted) &&
                   (cost_of(p.current_solution()) == 6) && (p.statistics().solutions == c.size());
        }
    };

    /// An improvement found by one asset is adopted by the others
    class Adopt : public Test::Base {
    protected:
        /// Asset recording the costs of adopted solutions
        class Recorder : public WaitingAsset {
        public:
            std::shared_ptr<std::vector<int>> adopted;
            explicit Recorder(std::shared_ptr<std::vector<int>> a) : adopted(std::move(a)) {}
            void
            adopt(const Space& s) override {
                {
                    std::scoped_lock l(m);
                    adopted->push_back(cost_of(&s));
                }
                cv.notify_all();
            }

        protected:
            bool
            done() override {
                return !adopted->empty();
            }
        };

    public:
        Adopt() : Base("Search::Portfolio::Adopt") {}
        bool
        run() override {
            PortfolioOptions o;
            o.intent = PortfolioIntent::Optimization;
            Portfolio p(o);
            auto adopted = std::make_shared<std::vector<int>>();
            p.add(std::make_unique<SmallSum>(), bab<SmallSum>());
            p.add([adopted](const Search::Options&) { return std::make_unique<Recorder>(adopted); });
            std::vector<int> c = costs(p);
            // The run has ended and its threads are joined
            return improves_to(c, 6) && !adopted->empty() && (adopted->front() == c.front()) &&
                   (p.last_solution_source() == 0U) && (p.end_reason() == Search::EndReason::Exhausted);
        }
    };

    /// A root without solutions ends exhausted without a solution
    class Unsatisfiable : public Test::Base {
    public:
        Unsatisfiable() : Base("Search::Portfolio::Unsatisfiable") {}
        bool
        run() override {
            Portfolio p;
            p.add(std::make_unique<Queens>(3), dfs<Queens>());
            p.add(std::make_unique<Queens>(3), dfs<Queens>());
            return (p.next() == nullptr) && (p.end_reason() == Search::EndReason::Exhausted) &&
                   (p.current_solution() == nullptr) && (p.statistics().solutions == 0U);
        }
    };

    /// stop() and the time and failure limits end the run and keep the best solution
    class Limits : public Test::Base {
    protected:
        /// How the run is stopped
        enum class How : unsigned char { Call, Time, Failures };
        /// Stop object deferring to a limit installed after the first solution
        class Deferred : public Search::Stop {
        public:
            /// The limit (possibly nullptr)
            std::atomic<Search::Stop*> limit{nullptr};
            bool
            stop(const Search::Statistics& s, const Search::Options& o) override {
                Search::Stop* l = limit.load();
                return (l != nullptr) && l->stop(s, o);
            }
        };
        /// Find the first solution, then stop the proof as described by \a how
        static bool
        stops(How how) {
            Deferred deferred;
            // Declared before the portfolio, so that it outlives the assets
            std::unique_ptr<Search::Stop> limit;
            // A budget of one gives each asset a sequential engine, which
            // finds the first solution without failure
            PortfolioOptions o;
            o.intent = PortfolioIntent::Optimization;
            o.stop = &deferred;
            Portfolio p(o);
            p.add(std::make_unique<Pigeons>(), bab<Pigeons>());
            p.add(std::make_unique<Pigeons>(), bab<Pigeons>());
            std::unique_ptr<Space> first(p.next());
            if (!first || (cost_of(first.get()) != 1))
                return false;
            if (how == How::Time)
                limit.reset(Search::Stop::time(50));
            else if (how == How::Failures)
                limit.reset(Search::Stop::fail(500));
            deferred.limit.store(limit.get());
            JoiningThread stopper;
            if (how == How::Call)
                stopper.start([&p] {
                    std::this_thread::sleep_for(std::chrono::milliseconds(20));
                    p.stop();
                });
            Space* second = p.next();
            stopper.join();
            if (second != nullptr) {
                delete second;
                return false;
            }
            return (p.end_reason() == Search::EndReason::Limit) && (p.current_solution() != nullptr) &&
                   (cost_of(p.current_solution()) == 1) && (p.statistics().solutions == 1U) &&
                   ((how != How::Failures) || (p.statistics().search.fail >= 500U));
        }

    public:
        Limits() : Base("Search::Portfolio::Limits") {}
        bool
        run() override {
            return stops(How::Call) && stops(How::Time) && stops(How::Failures);
        }
    };

    /// A run paused by a stop resumes and still proves the optimum
    class Resume : public Test::Base {
    protected:
        /// Stop with stop() between calls of next(), then resume
        static bool
        between_calls() {
            PortfolioOptions o;
            o.intent = PortfolioIntent::Optimization;
            Portfolio p(o);
            p.add(std::make_unique<SmallSum>(), bab<SmallSum>());
            p.add(std::make_unique<SmallSum>(), bab<SmallSum>());
            std::vector<int> c;
            Space* first = p.next();
            if (first == nullptr)
                return false;
            c.push_back(cost_of(first));
            delete first;
            p.stop();
            if ((p.next() != nullptr) || (p.end_reason() != Search::EndReason::Limit))
                return false;
            for (int i : costs(p))
                c.push_back(i);
            return improves_to(c, 6) && (p.end_reason() == Search::EndReason::Exhausted) &&
                   (cost_of(p.current_solution()) == 6);
        }
        /// Stop with a failure limit, raise it after each pause, then resume
        static bool
        raised_limit() {
            Search::FailStop limit(100);
            PortfolioOptions o;
            o.intent = PortfolioIntent::Optimization;
            // A budget above the number of assets makes the engines parallel
            o.threads = 4.0;
            o.stop = &limit;
            Portfolio p(o);
            // Proving that cost 1 is optimal takes hundreds of failures
            p.add(std::make_unique<Pigeons>(nullptr, 6), bab<Pigeons>());
            int pauses = 0;
            for (int round = 0; round < 10000; round++) {
                const unsigned long long int fail = p.statistics().search.fail;
                while (Space* s = p.next())
                    delete s;
                if (p.end_reason() != Search::EndReason::Limit)
                    break;
                // Each call after a raised limit resumes the asset
                if ((pauses > 0) && (p.statistics().search.fail == fail))
                    return false;
                pauses++;
                // Parallel workers can overshoot the limit
                limit.limit(p.statistics().search.fail + 100U);
            }
            return (pauses > 0) && (p.end_reason() == Search::EndReason::Exhausted) &&
                   (p.current_solution() != nullptr) && (cost_of(p.current_solution()) == 1) &&
                   (p.statistics().solutions == 1U);
        }
        /// Park assets with builder limits until all are parked, then resume
        static bool
        builder_limits() {
            Search::FailStop small(20);
            Search::FailStop large(200);
            Search::Options so;
            so.stop = &small;
            Search::Options lo;
            lo.stop = &large;
            PortfolioOptions o;
            o.intent = PortfolioIntent::Optimization;
            Portfolio p(o);
            p.add(std::make_unique<Pigeons>(nullptr, 6), bab<Pigeons>(so));
            p.add(std::make_unique<Pigeons>(nullptr, 6), bab<Pigeons>(lo));
            while (Space* s = p.next())
                delete s;
            // The second asset continued after the first was parked with its worker
            if ((p.end_reason() != Search::EndReason::Limit) ||
                (p.statistics(0).search.fail >= p.statistics(1).search.fail) || p.statistics(0).finished ||
                (p.statistics(0).workers != 1U))
                return false;
            for (int round = 0; (round < 10000) && (p.end_reason() == Search::EndReason::Limit); round++) {
                small.limit(small.limit() + 100U);
                large.limit(large.limit() + 100U);
                while (Space* s = p.next())
                    delete s;
            }
            return (p.end_reason() == Search::EndReason::Exhausted) && (cost_of(p.current_solution()) == 1);
        }

    public:
        Resume() : Base("Search::Portfolio::Resume") {}
        bool
        run() override {
            return between_calls() && raised_limit() && builder_limits();
        }
    };

    /// The workers of an asset that ends move to the remaining assets
    class Workers : public Test::Base {
    protected:
        /// Asset that ends at once, holding two of the four workers
        class Quitter : public WaitingAsset {
        public:
            std::unique_ptr<Queens> root;
            std::unique_ptr<DFS<Queens>> engine;
            explicit Quitter(const Search::Options& o) : root(std::make_unique<Queens>(6)) {
                // With equal capacities, each asset starts with two workers
                engine = std::make_unique<DFS<Queens>>(root.get(), o);
            }

        protected:
            bool
            done() override {
                return true;
            }
        };
        /// Asset waiting until its engine is granted its capacity
        class Watcher : public WaitingAsset {
        public:
            Search::WorkerControl control;
            std::unique_ptr<Queens> root;
            std::unique_ptr<DFS<Queens>> engine;
            std::shared_ptr<std::atomic<unsigned int>> granted;
            Watcher(const Search::Options& o, std::shared_ptr<std::atomic<unsigned int>> g)
                : control(o.worker_control), root(std::make_unique<Queens>(6)), granted(std::move(g)) {
                // Building the engine attaches the control with capacity 3: the
                // budget less one worker for the other asset
                engine = std::make_unique<DFS<Queens>>(root.get(), o);
            }
            Publication
            next() override {
                const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
                while ((control.requested() < 3U) && (std::chrono::steady_clock::now() < deadline)) {
                    {
                        std::scoped_lock l(m);
                        if (halted)
                            break;
                    }
                    std::this_thread::sleep_for(std::chrono::milliseconds(1));
                }
                granted->store(control.requested());
                return Publication();
            }
        };

    public:
        Workers() : Base("Search::Portfolio::Workers") {}
        bool
        run() override {
            PortfolioOptions o;
            o.threads = 4.0;
            Portfolio p(o);
            auto granted = std::make_shared<std::atomic<unsigned int>>(0U);
            p.add([](const Search::Options& a) { return std::make_unique<Quitter>(a); });
            p.add([granted](const Search::Options& a) { return std::make_unique<Watcher>(a, granted); });
            return (p.next() == nullptr) && (p.end_reason() == Search::EndReason::Incomplete) &&
                   (granted->load() == 3U) && p.statistics(0).finished && p.statistics(1).finished &&
                   (p.statistics(1).workers == 0U);
        }
    };

    /// The budget beyond one worker per asset is split by share
    class Shares : public Test::Base {
    protected:
        /// Asset reporting the workers granted at its first call
        class Reporter : public WaitingAsset {
        public:
            Search::WorkerControl control;
            std::unique_ptr<Queens> root;
            std::unique_ptr<DFS<Queens>> engine;
            std::shared_ptr<std::atomic<unsigned int>> granted;
            Reporter(const Search::Options& o, std::shared_ptr<std::atomic<unsigned int>> g)
                : control(o.worker_control), root(std::make_unique<Queens>(6)), granted(std::move(g)) {
                engine = std::make_unique<DFS<Queens>>(root.get(), o);
            }
            Publication
            next() override {
                granted->store(control.requested());
                return WaitingAsset::next();
            }
        };
        /// Stop \a p once both assets reported, or after a deadline
        static void
        stop_when_reported(Portfolio& p, const std::atomic<unsigned int>& small,
                           const std::atomic<unsigned int>& large) {
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while (((small.load() == 0U) || (large.load() == 0U)) && (std::chrono::steady_clock::now() < deadline))
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            p.stop();
        }

        /// Whether a budget of \a threads gives \a small_workers and \a large_workers by share
        static bool
        splits(double threads, double small_share, double large_share, unsigned int small_workers,
               unsigned int large_workers) {
            PortfolioOptions o;
            o.threads = threads;
            auto small = std::make_shared<std::atomic<unsigned int>>(0U);
            auto large = std::make_shared<std::atomic<unsigned int>>(0U);
            {
                Portfolio p(o);
                p.add([small](const Search::Options& a) { return std::make_unique<Reporter>(a, small); }, small_share);
                p.add([large](const Search::Options& a) { return std::make_unique<Reporter>(a, large); }, large_share);
                JoiningThread stopper([&p, small, large] { stop_when_reported(p, *small, *large); });
                Space* s = p.next();
                stopper.join();
                if ((s != nullptr) || (p.end_reason() != Search::EndReason::Limit))
                    return false;
            }
            return (small->load() == small_workers) && (large->load() == large_workers);
        }

    public:
        Shares() : Base("Search::Portfolio::Shares") {}
        bool
        run() override {
            // Products of workers and these shares overflow
            return splits(6.0, 1.0, 2.0, 2U, 4U) && splits(5.0, 0.9 * DBL_MAX, DBL_MAX, 2U, 3U);
        }
    };

    /**
     * \brief An exception thrown by an asset reaches next(), and every asset and space is freed
     *
     * This includes an exception thrown in answer to a stop request, which
     * also prevails over exhaustion proved by another asset.
     */
    class Exception : public Test::Base {
    protected:
        /// Exception thrown by the asset
        class Failure : public std::exception {};
        /// Asset throwing from next()
        class Thrower : public WaitingAsset {
        public:
            using WaitingAsset::WaitingAsset;
            Publication
            next() override {
                throw Failure();
            }
        };
        /// Asset throwing once stopped
        class StoppedThrower : public WaitingAsset {
        public:
            Publication
            next() override {
                std::unique_lock l(m);
                cv.wait(l, [this] { return halted; });
                throw Failure();
            }
        };
        /// Asset proving exhaustion at once
        class Prover : public WaitingAsset {
        public:
            Publication
            next() override {
                return Publication::exhausted();
            }
        };
        /// What makes the portfolio stop the throwing asset
        enum class Trigger { Proof, Stop };
        /// Whether the exception of an asset stopped by \a t reaches next()
        static bool
        on_stop(Trigger t) {
            Portfolio p;
            if (t == Trigger::Proof)
                p.add([](const Search::Options&) { return std::make_unique<Prover>(); });
            p.add([](const Search::Options&) { return std::make_unique<StoppedThrower>(); });
            if (t == Trigger::Stop)
                p.stop();
            return raises<Failure>([&p] { delete p.next(); }) && (p.end_reason() == Search::EndReason::Incomplete);
        }

    public:
        Exception() : Base("Search::Portfolio::Exception") {}
        bool
        run() override {
            auto live = std::make_shared<std::atomic<int>>(0);
            std::atomic<int> spaces(0);
            bool ok;
            {
                PortfolioOptions o;
                o.intent = PortfolioIntent::Optimization;
                Portfolio p(o);
                p.add(std::make_unique<Pigeons>(&spaces), bab<Pigeons>());
                p.add([live](const Search::Options&) { return std::make_unique<WaitingAsset>(live); });
                p.add([live](const Search::Options&) { return std::make_unique<Thrower>(live); });
                // The first solution can be returned before the failure is taken
                bool caught = false;
                for (int i = 0; (i < 2) && !caught; i++)
                    try {
                        delete p.next();
                    } catch (const Failure&) {
                        caught = true;
                    }
                ok = caught && (p.next() == nullptr) && (p.end_reason() == Search::EndReason::Incomplete) &&
                     (live->load() == 2);
            }
            return ok && (live->load() == 0) && (spaces.load() == 0) && on_stop(Trigger::Proof) &&
                   on_stop(Trigger::Stop);
        }
    };

    /// A stop request reaching an asset after its call returned does not park it on resume
    class LateStop : public Test::Base {
    protected:
        /// Asset stopping by its own limit in its first call, which returns before hold() takes effect
        class Delayed : public WaitingAsset {
        public:
            /// Whether hold() was called
            bool requested = false;
            /// Number of calls of next() that returned
            unsigned int returned = 0U;
            Publication
            next() override {
                std::unique_lock l(m);
                if (halted)
                    return Publication::stopped();
                if (returned == 0U) {
                    // Return only once the portfolio has started to stop this call
                    cv.wait(l, [this] { return requested; });
                    returned++;
                    cv.notify_all();
                    return Publication::stopped();
                }
                returned++;
                nodes++;
                Space* s = new Queens(1);
                (void)s->status();
                return Publication::candidate(s);
            }
            void
            hold() noexcept override {
                std::unique_lock l(m);
                requested = true;
                cv.notify_all();
                // Take effect only after the first call returned
                cv.wait(l, [this] { return returned > 0U; });
                halted = true;
            }
        };

    public:
        LateStop() : Base("Search::Portfolio::LateStop") {}
        bool
        run() override {
            Portfolio p;
            p.add([](const Search::Options&) { return std::make_unique<Delayed>(); });
            p.stop();
            if ((p.next() != nullptr) || (p.end_reason() != Search::EndReason::Limit))
                return false;
            std::unique_ptr<Space> s(p.next());
            return s != nullptr;
        }
    };

    /// An asset whose own limit fires again after a resume is parked again
    class LocalLimit : public Test::Base {
    protected:
        /// Asset stopped by a one-shot limit, otherwise publishing solutions
        class Limited : public WaitingAsset {
        public:
            std::shared_ptr<std::atomic<bool>> armed;
            explicit Limited(std::shared_ptr<std::atomic<bool>> a) : armed(std::move(a)) {}
            Publication
            next() override {
                if (armed->exchange(false))
                    return Publication::stopped();
                Space* s = new Queens(1);
                (void)s->status();
                return Publication::candidate(s);
            }
        };
        /// Asset publishing two solutions, then stopping once by its own limit
        class Late : public WaitingAsset {
        public:
            Publication
            next() override {
                if (++nodes == 3U)
                    return Publication::stopped();
                Space* s = new Queens(1);
                (void)s->status();
                return Publication::candidate(s);
            }
        };
        /// Asset whose first call ends by a pause, then stopped once by a one-shot limit
        class Interrupted : public WaitingAsset {
        public:
            std::shared_ptr<std::atomic<bool>> armed;
            /// Whether next() was called before
            bool called = false;
            explicit Interrupted(std::shared_ptr<std::atomic<bool>> a) : armed(std::move(a)) {}
            Publication
            next() override {
                if (!std::exchange(called, true))
                    return WaitingAsset::next();
                // No work, so that the statistics cannot tell this stop from a late pause
                if (armed->exchange(false))
                    return Publication::stopped();
                Space* s = new Queens(1);
                (void)s->status();
                return Publication::candidate(s);
            }
        };
        /// Whether a limit firing without work after a pause stops the portfolio
        static bool
        without_work() {
            auto armed = std::make_shared<std::atomic<bool>>(false);
            Portfolio p;
            p.add([armed](const Search::Options&) { return std::make_unique<Interrupted>(armed); });
            p.stop();
            if ((p.next() != nullptr) || (p.end_reason() != Search::EndReason::Limit))
                return false;
            armed->store(true);
            if ((p.next() != nullptr) || (p.end_reason() != Search::EndReason::Limit))
                return false;
            std::unique_ptr<Space> s(p.next());
            return s != nullptr;
        }
        /// Whether a limit firing again after a resume stops the portfolio again
        static bool
        rearmed() {
            auto armed = std::make_shared<std::atomic<bool>>(true);
            Portfolio p;
            p.add([armed](const Search::Options&) { return std::make_unique<Limited>(armed); });
            for (int round = 0; round < 2; round++) {
                Space* s = p.next();
                if (s != nullptr) {
                    delete s;
                    return false;
                }
                if ((p.end_reason() != Search::EndReason::Limit) || armed->load())
                    return false;
                armed->store(true);
            }
            return true;
        }
        /// Whether a limit after a pause with a queued solution stops the portfolio
        static bool
        after_pause() {
            Portfolio p;
            p.add([](const Search::Options&) { return std::make_unique<Late>(); });
            delete p.next();
            // Pause while the second solution is queued
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while ((p.statistics(0).search.node < 2U) && (std::chrono::steady_clock::now() < deadline))
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            p.stop();
            if (p.next() != nullptr)
                return false;
            Space* s = p.next();
            if (s == nullptr)
                return false;
            delete s;
            s = p.next();
            delete s;
            return (s == nullptr) && (p.end_reason() == Search::EndReason::Limit) &&
                   (p.statistics(0).search.node == 3U);
        }

    public:
        LocalLimit() : Base("Search::Portfolio::LocalLimit") {}
        bool
        run() override {
            return rearmed() && after_pause() && without_work();
        }
    };

    /// A discarded candidate may call statistics() from its destructor
    class DiscardStatistics : public Test::Base {
    protected:
        /// Solution calling statistics() of a portfolio when deleted (clones do not)
        class Reporting : public Queens {
        public:
            Portfolio* portfolio;
            explicit Reporting(Portfolio* p) : Queens(1), portfolio(p) {}
            Reporting(Reporting& s) : Queens(s), portfolio(nullptr) {}
            Reporting(const Reporting&) = delete;
            Reporting& operator=(const Reporting&) = delete;
            Space*
            copy() override {
                return new Reporting(*this);
            }
            ~Reporting() override {
                if (portfolio != nullptr)
                    (void)portfolio->statistics();
            }
        };
        /// Asset publishing a plain solution, then a reporting one
        class Publisher : public WaitingAsset {
        public:
            Portfolio* portfolio;
            explicit Publisher(Portfolio* p) : portfolio(p) {}
            Publication
            next() override {
                Space* s = (++nodes == 1U) ? new Queens(1) : new Reporting(portfolio);
                (void)s->status();
                return Publication::candidate(s);
            }
        };

    public:
        DiscardStatistics() : Base("Search::Portfolio::DiscardStatistics") {}
        bool
        run() override {
            Portfolio p;
            p.add([&p](const Search::Options&) { return std::make_unique<Publisher>(&p); });
            delete p.next();
            // Wait until the second solution is posted, then discard it
            const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds(10);
            while ((p.statistics(0).search.node < 2U) && (std::chrono::steady_clock::now() < deadline))
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            return p.statistics(0).search.node == 2U;
        }
    };

    /// Misuse throws the documented exceptions
    class Misuse : public Test::Base {
    protected:
        /// Asset publishing a space that is not a solution
        class Unsolved : public WaitingAsset {
        public:
            Publication
            next() override {
                return Publication::candidate(new Queens(6));
            }
        };
        /// Return a factory creating no asset
        static Search::PortfolioAssetFactory
        no_asset() {
            return [](const Search::Options&) { return std::unique_ptr<Search::PortfolioAsset>(); };
        }
        /// Return a factory creating a WaitingAsset
        static Search::PortfolioAssetFactory
        waiting() {
            return [](const Search::Options&) { return std::make_unique<WaitingAsset>(); };
        }

    public:
        Misuse() : Base("Search::Portfolio::Misuse") {}
        bool
        run() override {
            Portfolio p;
            if (!raises<Search::NoAssets>([&p] { (void)p.next(); }) ||
                !raises<Search::InvalidPortfolio>([&p] { p.add(Search::PortfolioAssetFactory()); }) ||
                !raises<Search::InvalidPortfolio>([&p] { p.add(waiting(), 0.0); }) ||
                !raises<Search::InvalidPortfolio>([&p] { p.add(waiting(), std::nan("")); }) ||
                !raises<Search::InvalidPortfolio>([&p] { p.add(nullptr, dfs<Queens>()); }) ||
                !raises<Search::InvalidPortfolio>([&p] { p.add(std::make_unique<Queens>(6), nullptr); }) ||
                !raises<Search::MixedBest>([&p] { p.add(std::make_unique<SmallSum>(), bab<SmallSum>()); }) ||
                !raises<Search::InvalidPortfolio>([&p] { (void)p.statistics(0); }) ||
                !raises<Search::InvalidPortfolio>([] {
                    PortfolioOptions o;
                    o.threads = std::numeric_limits<double>::infinity();
                    Portfolio q(o);
                }))
                return false;
            Search::Options controlled;
            controlled.worker_control = Search::WorkerControl(1U);
            Search::Options several;
            several.assets = 2U;
            if (!raises<Search::WorkerControlInUse>(
                    [&p, &controlled] { p.add(std::make_unique<Queens>(6), dfs<Queens>(controlled)); }) ||
                !raises<Search::WorkerControlInUse>(
                    [&p, &several] { p.add(std::make_unique<Queens>(6), pbs<Queens, DFS>(several)); }))
                return false;
            if (p.assets() != 0U)
                return false;
            // Factories are called when the run starts
            Portfolio q;
            q.add(no_asset());
            if (!raises<Search::InvalidPortfolio>([&q] { (void)q.next(); }) || (q.next() != nullptr) ||
                (q.end_reason() != Search::EndReason::Incomplete))
                return false;
            p.add([](const Search::Options&) { return std::make_unique<Unsolved>(); });
            return raises<Search::InvalidPortfolio>([&p] { (void)p.next(); }) &&
                   raises<Search::InvalidPortfolio>([&p] { p.add(waiting()); }) && (p.next() == nullptr);
        }
    };

    /// Engine assets solve to proved optimality with DFS, BAB and RBS builders
    class Recipes : public Test::Base {
    public:
        Recipes() : Base("Search::Portfolio::Recipes", TestTags::check()) {}
        bool
        run() override {
            PortfolioOptions o;
            o.intent = PortfolioIntent::Optimization;
            o.threads = 3.0;
            Portfolio p(o);
            Search::Options restart;
            // The RBS engine takes ownership of the cutoff
            restart.cutoff = Search::Cutoff::constant(5);
            p.add(std::make_unique<SmallSum>(), dfs<SmallSum>());
            p.add(std::make_unique<SmallSum>(), bab<SmallSum>());
            p.add(std::make_unique<SmallSum>(), rbs<SmallSum, BAB>(restart));
            std::vector<int> c = costs(p);
            return improves_to(c, 6) && (p.end_reason() == Search::EndReason::Exhausted) && (p.assets() == 3U);
        }
    };

    Satisfaction satisfaction;
    Optimization optimization;
    Adopt adopt;
    Unsatisfiable unsatisfiable;
    Limits limits;
    Resume resume;
    Workers workers;
    Shares shares;
    Exception exception;
    LateStop late_stop;
    LocalLimit local_limit;
    DiscardStatistics discard_statistics;
    Misuse misuse;
    Recipes recipes;

} // namespace Test::SearchPortfolio

#endif

// STATISTICS: test-search
