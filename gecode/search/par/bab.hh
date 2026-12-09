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

#ifndef GECODE_SEARCH_PAR_BAB_HH
#define GECODE_SEARCH_PAR_BAB_HH

#include <gecode/search/par/engine.hh>
#include <exception>

namespace Gecode::Search::Par {

    /// %Parallel branch-and-bound engine
    template <class Tracer>
    class BAB : public Engine<Tracer> {
    protected:
        using Engine<Tracer>::idle;
        using Engine<Tracer>::busy;
        using Engine<Tracer>::stop;
        using Engine<Tracer>::block;
        using Engine<Tracer>::cmd;
        using Engine<Tracer>::e_search;
        using Engine<Tracer>::e_reset_ack_start;
        using Engine<Tracer>::e_reset_ack_stop;
        using Engine<Tracer>::n_busy;
        using Engine<Tracer>::m_search;
        using Engine<Tracer>::m_wait_reset;
        using Engine<Tracer>::opt;
        using Engine<Tracer>::release;
        using Engine<Tracer>::signal;
        using Engine<Tracer>::solutions;
        using Engine<Tracer>::terminate;
        using Engine<Tracer>::workers;
        using Engine<Tracer>::C_WAIT;
        using Engine<Tracer>::C_RESET;
        using Engine<Tracer>::C_TERMINATE;
        using Engine<Tracer>::C_WORK;
        /// %Parallel branch-and-bound search worker
        class Worker : public Engine<Tracer>::Worker {
        protected:
            using Engine<Tracer>::Worker::_engine;
            using Engine<Tracer>::Worker::m;
            using Engine<Tracer>::Worker::path;
            using Engine<Tracer>::Worker::cur;
            using Engine<Tracer>::Worker::d;
            using Engine<Tracer>::Worker::idle;
            using Engine<Tracer>::Worker::unchecked;
            using Engine<Tracer>::Worker::stopped_run;
            using Engine<Tracer>::Worker::unchecked_edge;
            using Engine<Tracer>::Worker::unchecked_nid;
            using Engine<Tracer>::Worker::check_solution;
            using Engine<Tracer>::Worker::node;
            using Engine<Tracer>::Worker::fail;
            using Engine<Tracer>::Worker::start;
            using Engine<Tracer>::Worker::tracer;
            using Engine<Tracer>::Worker::stop;
            /// Number of entries not yet constrained to be better
            int mark;
            /// Best solution found so far
            Space* best;
            /// Fixed worker index
            unsigned int index;

        public:
            /// Initialize for space \a s with engine \a e
            Worker(Space* s, BAB& e, unsigned int index);
            /// Provide access to engine
            BAB& engine() const;
            /// Start execution of worker
            void run() override;
            /// Accept better solution \a b
            void better(Space* b);
            /// Check the solved cur during call \a run of next() and release m
            void check_solved(unsigned long long int run);
            /// Try to find some work
            bool find();
            /// Reset engine to restart at space \a s
            void reset(Space* s, unsigned int ngdl);
            /// Whether this worker currently owns local search
            bool owns_work() const;
            /// Destructor
            ~Worker() override;
        };
        /// Array of worker references
        Worker** _worker;
        /// Best solution so far
        Space* best;
        /// Failure raised while accepting a solution in a worker thread
        std::exception_ptr failure;

    public:
        /// Provide access to worker \a i
        Worker* worker(unsigned int i) const;

        /// \name Search control
        //@{
        /// Report solution \a s
        void solution(Space* s);
        //@}

        /// \name Engine interface
        //@{
        /// Initialize for space \a s with options \a o
        BAB(Space* s, const Options& o);
        /// Return next solution
        Space* next() override;
        /// Return statistics
        Statistics statistics() const override;
        /// Reset engine to restart at space \a s
        void reset(Space* s) override;
        /// Constrain future solutions to be better than \a b
        void constrain(const Space& b) override;
        /// Constrain
        /// Return no-goods
        NoGoods& nogoods() override;
        /// Destructor
        ~BAB() override;
        //@}
    };

} // namespace Gecode::Search::Par

#include <gecode/search/par/bab.hpp>

#endif

// STATISTICS: search-par
