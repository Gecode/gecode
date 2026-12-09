/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2009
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
     * Basic access routines
     */
    template <class Tracer>
    forceinline DFS<Tracer>&
    DFS<Tracer>::Worker::engine() const {
        return static_cast<DFS<Tracer>&>(_engine);
    }
    template <class Tracer>
    forceinline DFS<Tracer>::Worker*
    DFS<Tracer>::worker(unsigned int i) const {
        return _worker[i];
    }

    /*
     * Engine: initialization
     */
    template <class Tracer>
    forceinline
    DFS<Tracer>::Worker::Worker(Space* s, DFS& e, unsigned int index0)
        : Engine<Tracer>::Worker(s, e), index(index0) {}
    template <class Tracer>
    forceinline
    DFS<Tracer>::DFS(Space* s, const Options& o)
        : Engine<Tracer>(o) {
        WrapTraceRecorder::engine(o.tracer, SearchTracer::EngineType::DFS, workers());
        // Create workers
        _worker = static_cast<Worker**>(heap.ralloc(workers() * sizeof(Worker*)));
        // The first worker gets the entire search tree
        _worker[0] = new Worker(s, *this, 0U);
        // All other workers start with no work
        for (unsigned int i = 1; i < workers(); i++)
            _worker[i] = new Worker(nullptr, *this, i);
        this->scheduler_enable(_worker[0]->owns_work());
        // Block all workers
        block();
        // Create and start threads
        for (unsigned int i = 0U; i < workers(); i++)
            Support::Thread::run(_worker[i]);
    }

    /*
     * Reset
     */
    template <class Tracer>
    forceinline void
    DFS<Tracer>::Worker::reset(Space* s, unsigned int ngdl) {
        delete cur;
        tracer.round();
        path.reset((s != nullptr) ? ngdl : 0);
        d = 0;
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
    DFS<Tracer>::Worker::owns_work() const {
        return (cur != nullptr) || !path.empty();
    }

    /*
     * Engine: search control
     */
    template <class Tracer>
    forceinline void
    DFS<Tracer>::solution(Space* s) {
        m_search.acquire();
        bool bs = signal();
        solutions.push(s);
        if (bs)
            e_search.signal();
        m_search.release();
    }

    /*
     * Worker: checking solutions
     */
    template <class Tracer>
    forceinline void
    DFS<Tracer>::Worker::check_solved(unsigned long long int run) {
        SolutionCheck sc = check_solution(*cur, engine().opt());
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
    DFS<Tracer>::Worker::find() {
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
    DFS<Tracer>::statistics() const {
        Statistics s;
        for (unsigned int i = 0U; i < workers(); i++)
            s += worker(i)->statistics();
        return s;
    }

    /*
     * Engine: search control
     */
    template <class Tracer>
    void
    DFS<Tracer>::Worker::run() {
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
                        cur = path.recompute(d, engine().opt().a_d, *this, tracer);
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
    DFS<Tracer>::reset(Space* s) {
        // Grab wait lock for reset
        m_wait_reset.acquire();
        // Release workers for reset
        release(C_RESET);
        // Wait for reset cycle started
        e_reset_ack_start.wait();
        // All workers are marked as busy again
        n_busy = workers();
        this->end = EndReason::NotEnded;
        for (unsigned int i = 1U; i < workers(); i++)
            worker(i)->reset(nullptr, 0);
        worker(0U)->reset(s, opt().nogoods_limit);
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
    DFS<Tracer>::nogoods() {
        NoGoods* ng;
        // Grab wait lock for reset
        m_wait_reset.acquire();
        // Release workers for reset
        release(C_RESET);
        // Wait for reset cycle started
        e_reset_ack_start.wait();
        ng = &worker(0)->nogoods();
        // Block workers again to ensure invariant
        block();
        // Release reset lock
        m_wait_reset.release();
        // Wait for reset cycle stopped
        e_reset_ack_stop.wait();
        return *ng;
    }

    /*
     * Termination and deletion
     */
    template <class Tracer>
    DFS<Tracer>::~DFS() {
        terminate();
        heap.rfree(_worker);
    }

} // namespace Gecode::Search::Par

// STATISTICS: search-par
