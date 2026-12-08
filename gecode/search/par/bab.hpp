/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Contributing authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2009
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
 *
 */

namespace Gecode::Search::Par {

    /*
     * Engine: basic access routines
     */
    template <class Tracer>
    forceinline BAB<Tracer>&
    BAB<Tracer>::Worker::engine() const {
        return static_cast<BAB&>(_engine);
    }
    template <class Tracer>
    forceinline BAB<Tracer>::Worker*
    BAB<Tracer>::worker(unsigned int i) const {
        return down_cast<Worker*>(this->_worker[i]);
    }

    template <class Tracer>
    forceinline void
    BAB<Tracer>::Worker::reset(Space* s, unsigned int ngdl) {
        tracer.round();
        delete cur;
        delete best;
        best = nullptr;
        path.reset((s == nullptr) ? 0 : ngdl);
        d = 0;
        mark = 0;
        idle = false;
        unchecked = false;
        // Reset the statistics first, so that a failed root is counted
        Search::Worker::reset();
        if (s == nullptr) {
            cur = nullptr;
        } else if (s->status(*this) == SS_FAILED) {
            fail++;
            delete s;
            cur = nullptr;
        } else {
            cur = s;
        }
    }

    template <class Tracer>
    forceinline bool
    BAB<Tracer>::Worker::owns_work() const {
        return (cur != nullptr) || !path.empty();
    }

    /*
     * Engine: initialization
     */
    template <class Tracer>
    forceinline
    BAB<Tracer>::Worker::Worker(Space* s, BAB& e, unsigned int index0)
        : Engine<Tracer>::Worker(s, e), mark(0), best(nullptr), index(index0) {}

    template <class Tracer>
    forceinline
    BAB<Tracer>::BAB(Space* s, const Options& o)
        : Engine<Tracer>(o), best(nullptr), failure(nullptr) {
        WrapTraceRecorder::engine(o.tracer, SearchTracer::EngineType::DFS, workers());
        // The first worker gets the entire search tree
        this->_worker[0] = new Worker(s, *this, 0U);
        // All other workers start with no work
        for (unsigned int i = 1U; i < workers(); i++)
            this->_worker[i] = new Worker(nullptr, *this, i);
        this->scheduler_enable(worker(0)->owns_work());
        // Block all workers
        block();
        // Create and start threads
        this->launch();
    }

    /*
     * Engine: search control
     */
    template <class Tracer>
    forceinline void
    BAB<Tracer>::Worker::better(Space* b) {
        // Clone first, so that best stays valid and m unlocked if cloning throws
        Space* c = b->clone();
        m.acquire();
        delete best;
        best = c;
        mark = path.entries();
        if (cur != nullptr)
            cur->constrain(*best);
        m.release();
    }
    template <class Tracer>
    forceinline void
    BAB<Tracer>::solution(Space* s) {
        Support::Lock lock(m_search);
        if (failure != nullptr) {
            delete s;
            return;
        }
        try {
            if ((best != nullptr) && !Search::better(*s, *best, "BAB::solution")) {
                delete s;
                return;
            }
        } catch (...) {
            delete s;
            while (!solutions.empty())
                delete solutions.pop();
            failure = std::current_exception();
            // A null entry is private to BAB and only wakes Engine::next.  That
            // call blocks the workers before BAB::next rethrows the failure.
            bool bs = signal();
            solutions.push(nullptr);
            if (bs)
                e_search.signal();
            return;
        }
        // Clone first, so that best stays valid if cloning throws
        Space* c = s->clone();
        delete best;
        best = c;
        // Announce better solutions
        for (unsigned int i = 0U; i < workers(); i++)
            worker(i)->better(best);
        bool bs = signal();
        solutions.push(s);
        if (bs)
            e_search.signal();
    }

    /*
     * Worker: checking solutions
     */
    template <class Tracer>
    forceinline void
    BAB<Tracer>::Worker::check_solved(unsigned long long int run) {
        // better() may have constrained cur after a stopped check
        SolutionCheck sc =
            (cur->status(*this) == SS_FAILED) ? SolutionCheck::Reject : check_solution(*cur, engine().opt());
        if (sc == SolutionCheck::Stopped) {
            // Keep cur for the next call of next(), like a stopped worker
            stopped_run = run;
            m.release();
            engine().stop(run);
            return;
        }
        unchecked = false;
        if (tracer) {
            const auto nt =
                (sc == SolutionCheck::Accept) ? SearchTracer::NodeType::SOLVED : SearchTracer::NodeType::FAILED;
            SearchTracer::NodeInfo ni(nt, tracer.wid(), unchecked_nid, *cur);
            tracer.node(unchecked_edge, ni);
        }
        if (sc == SolutionCheck::Accept) {
            Space* s = cur->clone();
            delete cur;
            cur = nullptr;
            path.next();
            m.release();
            engine().solution(s);
            return;
        }
        // A stolen alternative leaves the path empty and is not reported
        if (path.entries() > 0)
            path.top().choice()->alternative_failed(path.top().true_alternative());
        fail++;
        delete cur;
        cur = nullptr;
        path.next();
        m.release();
    }

    /*
     * Worker: finding and stealing working
     */
    template <class Tracer>
    forceinline bool
    BAB<Tracer>::Worker::find() {
        // Try to find new work (even if there is none)
        for (unsigned int i = 0U; i < engine().workers(); i++) {
            unsigned long int r_d = 0UL;
            typename Engine<Tracer>::Worker* wi = engine().worker(i);
            if (Space* s = wi->steal(r_d, wi->tracer, tracer)) {
                // Reset this guy
                m.acquire();
                idle = false;
                // Not idle but also does not have the root of the tree
                path.ngdl(0);
                d = 0;
                cur = s;
                mark = 0;
                if (best != nullptr)
                    cur->constrain(*best);
                Statistics t = *this;
                Search::Worker::reset(r_d);
                (*this) += t;
                m.release();
                engine().scheduler_owner(index);
                return true;
            }
        }
        return false;
    }

    /*
     * Statistics
     */
    template <class Tracer>
    Statistics
    BAB<Tracer>::statistics() const {
        Statistics s;
        for (unsigned int i = 0U; i < workers(); i++)
            s += worker(i)->statistics();
        return s;
    }

    template <class Tracer>
    void
    BAB<Tracer>::constrain(const Space& b) {
        Support::Lock lock(m_search);
        // Report a worker failure before comparing, so that the original
        // exception is not replaced by one from the comparison below.
        if (failure != nullptr)
            std::rethrow_exception(failure);
        // Solutions are queued from worst to best. Even a bound weaker than
        // best can exclude the oldest pending solutions.
        while (!solutions.empty() && !Search::better(*solutions.front(), b, "BAB::constrain"))
            delete solutions.pop();
        if ((best != nullptr) && !Search::better(b, *best, "BAB::constrain"))
            return;
        // Clone first, so that best stays valid if cloning throws
        Space* c = b.clone();
        delete best;
        best = c;
        // Announce better solutions
        for (unsigned int i = 0U; i < workers(); i++)
            worker(i)->better(best);
    }

    template <class Tracer>
    Space*
    BAB<Tracer>::next() {
        std::exception_ptr f;
        {
            Support::Lock lock(m_search);
            f = failure;
        }
        if (f != nullptr)
            std::rethrow_exception(f);
        Space* s = Engine<Tracer>::next();
        {
            Support::Lock lock(m_search);
            f = failure;
        }
        if (f != nullptr) {
            // Engine::next can consume the failure marker through its initial
            // nonempty-queue path.  Unlike its event-wait path, that path does not
            // block workers, so finish the normal lifecycle before reporting.
            if (cmd() != C_WAIT)
                block();
            delete s;
            std::rethrow_exception(f);
        }
        return s;
    }

    /*
     * Actual work
     */
    template <class Tracer>
    void
    BAB<Tracer>::Worker::run() {
        /*
         * The engine maintains the following invariant:
         *  - If the current space (cur) is not nullptr, the path always points
         *    to exactly that space.
         *  - If the current space (cur) is nullptr, the path always points
         *    to the next space (if there is any).
         *
         * This invariant is needed so that no-goods can be extracted properly
         * when the engine is stopped or has found a solution.
         *
         * An additional invariant maintained by the engine is:
         *   For all nodes stored at a depth less than mark, there
         *   is no guarantee of betterness. For those above the mark,
         *   betterness is guaranteed.
         *
         */
        // Perform initial delay, if not first worker
        if (this != engine().worker(0))
            Support::Thread::sleep(Config::initial_delay);
        // Okay, we are in business, start working
        while (true) {
            switch (engine().cmd()) {
            case C_WAIT:
                // Wait
                engine().wait();
                break;
            case C_TERMINATE:
                // Acknowledge termination request
                engine().ack_terminate();
                // Wait until termination can proceed
                engine().wait_terminate();
                // Thread will be terminated by returning from run
                return;
            case C_RESET:
                // Acknowledge reset request
                engine().ack_reset_start();
                // Wait until reset has been performed
                engine().wait_reset();
                // Acknowledge that reset cycle is over
                engine().ack_reset_stop();
                break;
            case C_WORK:
                // Perform exploration work
                {
                    const unsigned long long int run = engine().run();
                    if (engine().scheduler_paused()) {
                        start();
                        if (stop(engine().opt())) {
                            engine().stop(run);
                            break;
                        }
                    }
                    if (!engine().scheduler_admit(index))
                        break;
                    m.acquire();
                    if (idle) {
                        m.release();
                        // Try to find new work
                        if (!find()) {
                            engine().scheduler_handoff(index, engine().work_remains());
                        }
                    } else if (cur != nullptr) {
                        start();
                        // Retry a stopped check only in a later call of next()
                        if (stop(engine().opt()) || (unchecked && (stopped_run == run))) {
                            // Report stop
                            m.release();
                            engine().stop(run);
                        } else if (unchecked) {
                            check_solved(run);
                        } else {
                            node++;
                            SearchTracer::EdgeInfo ei;
                            if (tracer) {
                                if (path.entries() > 0) {
                                    typename Path<Tracer>::Edge& top = path.top();
                                    ei.init(tracer.wid(), top.nid(), top.true_alternative(), *cur, *top.choice());
                                } else if (*tracer.ei()) {
                                    ei = *tracer.ei();
                                    tracer.invalidate();
                                }
                            }
                            unsigned int nid = tracer.nid();
                            switch (cur->status(*this)) {
                            case SS_FAILED:
                                if (tracer) {
                                    SearchTracer::NodeInfo ni(SearchTracer::NodeType::FAILED, tracer.wid(), nid, *cur);
                                    tracer.node(ei, ni);
                                }
                                // A stolen alternative leaves the path empty and is not reported
                                if (path.entries() > 0)
                                    path.top().choice()->alternative_failed(path.top().true_alternative());
                                fail++;
                                delete cur;
                                cur = nullptr;
                                path.next();
                                m.release();
                                break;
                            case SS_SOLVED: {
                                // The solution check decides the node type for the tracer
                                unchecked_edge = ei;
                                unchecked_nid = nid;
                                // Deletes all pending branchers
                                (void)cur->choice();
                                unchecked = true;
                                check_solved(run);
                            } break;
                            case SS_BRANCH: {
                                Space* c;
                                if ((d == 0) || (d >= engine().opt().c_d)) {
                                    c = cur->clone();
                                    d = 1;
                                } else {
                                    c = nullptr;
                                    d++;
                                }
                                const Choice* ch = path.push(*this, cur, c, nid);
                                if (tracer) {
                                    SearchTracer::NodeInfo ni(SearchTracer::NodeType::BRANCH, tracer.wid(), nid, *cur,
                                                              ch);
                                    tracer.node(ei, ni);
                                }
                                cur->commit(*ch, 0);
                                m.release();
                            } break;
                            default:
                                GECODE_NEVER;
                            }
                        }
                    } else if (!path.empty()) {
                        cur = path.recompute(d, engine().opt().a_d, *this, best, mark, tracer);
                        if (cur == nullptr)
                            path.next();
                        m.release();
                    } else {
                        idle = true;
                        path.ngdl(0);
                        m.release();
                        // Report that worker is idle
                        engine().idle();
                        engine().scheduler_idle(index);
                        engine().scheduler_handoff(index, engine().work_remains());
                    }
                }
                break;
            default:
                GECODE_NEVER;
            }
        }
    }

    /*
     * Perform reset
     *
     */
    template <class Tracer>
    void
    BAB<Tracer>::reset(Space* s) {
        // Grab wait lock for reset
        m_wait_reset.acquire();
        // Release workers for reset
        release(C_RESET);
        // Wait for reset cycle started
        e_reset_ack_start.wait();
        // All workers are marked as busy again
        {
            Support::Lock lock(m_search);
            while (!solutions.empty())
                delete solutions.pop();
            failure = nullptr;
            delete best;
            best = nullptr;
            n_busy = workers();
            this->end = EndReason::NotEnded;
        }
        for (unsigned int i = 1U; i < workers(); i++)
            worker(i)->reset(nullptr, 0);
        worker(0)->reset(s, opt().nogoods_limit);
        // Block workers again to ensure invariant
        block();
        // Release reset lock
        m_wait_reset.release();
        // Wait for reset cycle stopped
        e_reset_ack_stop.wait();
        this->scheduler_reset(worker(0U)->owns_work());
    }

    /*
     * Create no-goods
     *
     */
    template <class Tracer>
    NoGoods&
    BAB<Tracer>::nogoods() {
        NoGoods* ng;
        // Grab wait lock for reset
        m_wait_reset.acquire();
        // Release workers for reset
        release(C_RESET);
        // Wait for reset cycle started
        e_reset_ack_start.wait();
        // A better solution still in the queue has already constrained the
        // workers. No-goods from their paths are not valid under the weaker
        // solution returned by next(), so report none.
        ng = solutions.empty() ? &worker(0)->nogoods() : &NoGoods::eng;
        // Block workers again to ensure invariant
        block();
        // Release reset lock
        m_wait_reset.release();
        // Wait for reset cycle stopped
        e_reset_ack_stop.wait();
        // A worker can fail after next() returns. Report that failure before
        // a restart engine invokes its hub callback and resets this engine.
        Support::Lock lock(m_search);
        if (failure != nullptr)
            std::rethrow_exception(failure);
        return *ng;
    }

    /*
     * Termination and deletion
     */
    template <class Tracer>
    BAB<Tracer>::Worker::~Worker() {
        delete best;
    }

    template <class Tracer>
    BAB<Tracer>::~BAB() {
        terminate();
        delete best;
    }

} // namespace Gecode::Search::Par

// STATISTICS: search-par
