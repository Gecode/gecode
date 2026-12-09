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

#ifndef GECODE_SEARCH_PAR_ENGINE_HH
#define GECODE_SEARCH_PAR_ENGINE_HH

#include <gecode/search.hh>
#include <gecode/search/support.hh>
#include <gecode/search/worker.hh>
#include <gecode/search/worker-control.hh>
#include <gecode/search/par/path.hh>
#include <atomic>

namespace Gecode::Search::Par {

    /// %Parallel depth-first search engine
    template <class Tracer>
    class Engine : public Search::Engine, public Support::Terminator {
    protected:
        /// %Parallel depth-first search worker
        class Worker : public Search::Worker, public Support::Runnable {
        public:
            /// Search tracer
            Tracer tracer;

        protected:
            /// Reference to engine
            Engine& _engine;
            /// Mutex for access to worker
            Support::Mutex m;
            /// Current path ins search tree
            Path<Tracer> path;
            /// Current space being explored
            Space* cur;
            /// Distance until next clone
            unsigned int d;
            /// Whether the worker is idle
            bool idle;
            /// Whether cur is solved and awaits its solution check
            bool unchecked;
            /// Tracer edge of cur while it awaits its solution check
            SearchTracer::EdgeInfo unchecked_edge;
            /// Tracer node id of cur while it awaits its solution check
            unsigned int unchecked_nid;
            /// Run (call of next()) in which the solution check of cur was stopped
            unsigned long long int stopped_run;

        public:
            /// Initialize for space \a s with engine \a e
            Worker(Space* s, Engine& e);
            /// Hand over some work (nullptr if no work available)
            Space* steal(unsigned long int& d, Tracer& myt, Tracer& ot);
            /// Return statistics
            Statistics statistics();
            /// Provide access to engine
            Engine& engine() const;
            /// Return no-goods
            NoGoods& nogoods();
            /// Destructor
            ~Worker() override;
            /// Terminator (engine)
            Support::Terminator* terminator() const override;
        };
        /// Workers, created by the subclass and started by launch()
        Worker** _worker;
        /// Search options
        Options _opt;
        /**
         * \brief Logical worker state used by adjustable parallel admission
         *
         * Construction and reset count every worker in n_busy. A pending worker
         * must receive a lease and report idle even if it starts without a tree.
         */
        enum class SchedulerLogical {
            /// Owns local search or has not yet reported its exhaustion
            OWNER,
            /// Has not yet reported its initial idle state
            PENDING,
            /// Has reported idle and owns no local search
            IDLE
        };
        /// Per-worker adjustable parallel admission state
        struct SchedulerWorker {
            /// Permission to execute exploration actions
            bool lease;
            /// Waiting or due to wait for admission
            bool parked;
            SchedulerLogical logical;
        };
        /// Whether adjustable parallel admission is enabled
        bool scheduler_enabled;
        /// Unchanged-capacity admission fast path
        const std::atomic<bool>* scheduler_fast_admit;
        /**
         * \brief Mutex for adjustable parallel admission
         *
         * Protects scheduler_worker, scheduler_requested, scheduler_leases, and
         * scheduler_cursor. Initial setup runs before worker threads start;
         * scheduler_enabled and scheduler_fast_admit remain fixed after setup.
         */
        Support::Mutex scheduler_mutex;
        /// Per-worker adjustable parallel admission state
        SchedulerWorker* scheduler_worker;
        /// Current requested lease count
        unsigned int scheduler_requested;
        /// Current lease count
        unsigned int scheduler_leases;
        /// Round-robin cursor for lease handoff
        unsigned int scheduler_cursor;
        /// Last request generation reconciled by the scheduler
        std::atomic<unsigned long long int> scheduler_generation;
        /// Select a no-lease worker by logical state (scheduler_mutex held)
        unsigned int scheduler_select(SchedulerLogical logical, unsigned int exclude) const;
        /// Grant leases up to the current request (scheduler_mutex held)
        bool scheduler_grow();

    public:
        /// Provide access to search options
        const Options& opt() const;
        /// Return number of workers
        unsigned int workers() const;
        /// Enable adjustable parallel admission
        void scheduler_enable(bool root_owner);
        /// Reset adjustable parallel state while all workers are blocked
        void scheduler_reset(bool root_owner);
        /// Admit worker \a worker for one exploration action
        bool scheduler_admit(unsigned int worker);
        /// Whether the external worker request currently pauses the engine
        bool scheduler_paused() const;
        /// Record that worker \a worker owns search
        void scheduler_owner(unsigned int worker);
        /// Record that worker \a worker is idle
        void scheduler_idle(unsigned int worker);
        /// Hand worker \a worker's lease to a parked logical worker
        void scheduler_handoff(unsigned int worker, bool work_remains);

        /// \name Commands from engine to workers and wait management
        //@{
        /// Commands from engine to workers
        enum class Cmd {
            C_WORK,     ///< Perform work
            C_WAIT,     ///< Run into wait lock
            C_RESET,    ///< Perform reset operation
            C_TERMINATE ///< Terminate
        };
        /// Perform work
        static constexpr Cmd C_WORK = Cmd::C_WORK;
        /// Run into wait lock
        static constexpr Cmd C_WAIT = Cmd::C_WAIT;
        /// Perform reset operation
        static constexpr Cmd C_RESET = Cmd::C_RESET;
        /// Terminate
        static constexpr Cmd C_TERMINATE = Cmd::C_TERMINATE;

    protected:
        /// The current command
        std::atomic<Cmd> _cmd;
        /// Mutex for forcing workers to wait
        Support::Mutex _m_wait;

    public:
        /// Return current command
        Cmd cmd() const;
        /// Block all workers
        void block();
        /// Release all workers
        void release(Cmd c);
        /// Ensure that worker waits
        void wait();
        //@}

        /// \name Termination control
        //@{
    protected:
        /// Mutex for access to termination information
        Support::Mutex _m_term;
        /// Number of workers that have not yet acknowledged termination
        unsigned int _n_term_not_ack;
        /// Event for termination acknowledgment
        Support::Event _e_term_ack;
        /// Mutex for waiting for termination
        Support::Mutex _m_wait_terminate;
        /// Number of not yet terminated workers
        unsigned int _n_not_terminated;
        /// Event for termination (all threads have terminated)
        Support::Event _e_terminate;

    public:
        /// For worker to acknowledge termination command
        void ack_terminate();
        /// For worker to register termination
        void terminated() override;
        /// For worker to wait until termination is legal
        void wait_terminate();
        /// For engine to perform thread termination
        void terminate();
        /// Start the workers; if one fails to start, stop the others and delete the rest
        void launch();
        //@}

        /// \name Reset control
        //@{
    protected:
        /// Mutex for access to reset information
        Support::Mutex _m_reset;
        /// Number of workers that have not yet acknowledged reset
        unsigned int _n_reset_not_ack;
        /// Event for reset acknowledgment started
        Support::Event e_reset_ack_start;
        /// Event for reset acknowledgment stopped
        Support::Event e_reset_ack_stop;
        /// Mutex for waiting for reset
        Support::Mutex m_wait_reset;

    public:
        /// For worker to acknowledge start of reset cycle
        void ack_reset_start();
        /// For worker to acknowledge stop of reset cycle
        void ack_reset_stop();
        /// For worker to wait for all workers to reset
        void wait_reset();
        //@}

        /// \name Search control
        //@{
    protected:
        /// Mutex for search
        Support::Mutex m_search;
        /// Event for search (solution found, no more solutions, search stopped)
        Support::Event e_search;
        /// Queue of solutions
        Support::DynamicQueue<Space*, Heap> solutions;
        /**
         * \brief Number of busy workers
         *
         * A worker that steals work counts itself while it holds the path lock
         * of the victim, which is busy. So the count never reaches zero while a
         * stolen subtree is still uncounted, and it stays zero once it is.
         */
        std::atomic<unsigned int> n_busy;
        /// Whether a worker had been stopped
        std::atomic<bool> has_stopped;
        /// Why the last call to next() returned no solution
        EndReason end;
        /// Number of calls to next() that have started search
        std::atomic<unsigned long long int> n_runs;
        /// Whether search state changed such that signal is needed
        bool signal() const;

    public:
        /// Report that worker is idle
        void idle();
        /// Report that worker is busy
        void busy();
        /// Return the current call of next()
        unsigned long long int run() const;
        /// Report that a worker was stopped during call \a r of next()
        void stop(unsigned long long int r);
        /// Whether logical search work remains
        bool work_remains();
        //@}

        /// \name Engine interface
        //@{
        /// Initialize with options \a o
        Engine(const Options& o);
        /// Return next solution (nullptr, if none exists or search has been stopped)
        Space* next() override;
        /// Return why the last call to next() returned no solution
        EndReason end_reason() const override;
        //@}

        /// Destructor
        ~Engine() override;
    };

} // namespace Gecode::Search::Par

#include <gecode/search/par/engine.hpp>

#endif

// STATISTICS: search-par
