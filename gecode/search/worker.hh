/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2004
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

#ifndef GECODE_SEARCH_WORKER_HH
#define GECODE_SEARCH_WORKER_HH

#include <algorithm>
#include <gecode/search.hh>

namespace Gecode::Search {

    /**
     * \brief %Search worker statistics
     */
    class Worker : public Statistics {
    protected:
        /// Whether engine has been stopped
        bool _stopped;
        /// The current node was counted before an interrupted preparation.
        bool preparing;
        /// Trace identity retained while preparing that node.
        unsigned int preparation_nid;
        /// Depth of root node (for work stealing)
        unsigned long int root_depth;

    public:
        /// Initialize
        Worker();
        /// Reset stop information
        void start();
        /// Check whether engine must be stopped
        bool stop(const Options& o);
        /// Check stop and wait for admission of a sequential worker
        bool stop_seq(Options& o);
        /// Advance a brancher before mutating the search path.
        bool prepare(Space& s, const Options& o);
        /// Check whether engine has been stopped
        bool stopped() const;
        /// Return why next() returned no solution: Limit if stopped, otherwise Exhausted
        EndReason end_reason() const;
        /// Reset statistics with root depth \a d
        void reset(unsigned long int d = 0);
        /// Record stack depth \a d
        void stack_depth(unsigned long int d);
        /// Return steal depth
        unsigned long int steal_depth(unsigned long int d) const;
    };

    forceinline
    Worker::Worker()
        : _stopped(false), preparing(false), preparation_nid(0), root_depth(0) {}

    forceinline void
    Worker::start() {
        _stopped = false;
    }

    forceinline bool
    Worker::stop(const Options& o) {
        if (o.stop == nullptr)
            return false;
        _stopped |= o.stop->stop(*this, o);
        return _stopped;
    }

    forceinline bool
    Worker::stop_seq(Options& o) {
        // A paused portfolio asset must still observe the round's stop signal.
        while (!stop(o)) {
            if (!o.worker_control.engaged() || (WorkerControlAccess::requested(o.worker_control) != 0U))
                return false;
            WorkerControlAccess::wait(o.worker_control, 0U);
        }
        return true;
    }

    forceinline bool
    Worker::stopped() const {
        return _stopped;
    }

    forceinline bool
    Worker::prepare(Space& s, const Options& o) {
        preparing = !s.prepare(*this, o);
        _stopped |= preparing;
        return !preparing;
    }

    forceinline EndReason
    Worker::end_reason() const {
        return _stopped ? EndReason::Limit : EndReason::Exhausted;
    }

    forceinline void
    Worker::reset(unsigned long int d) {
        preparing = false;
        Statistics::reset();
        root_depth = d;
        depth = std::max(depth, d);
    }

    forceinline void
    Worker::stack_depth(unsigned long int d) {
        depth = std::max(depth, root_depth + d);
    }

    forceinline unsigned long int
    Worker::steal_depth(unsigned long int d) const {
        return root_depth + d;
    }

} // namespace Gecode::Search

#endif

// STATISTICS: search-other
