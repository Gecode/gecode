/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2015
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

#include <gecode/search/seq/dead.hh>

namespace Gecode::Search::Seq {

    /// A dead engine (failed root, or a meta engine that has finished)
    template <class Tracer>
    class GECODE_SEARCH_EXPORT Dead : public Engine {
    protected:
        /// Search tracer
        Tracer tracer;
        /// Statistics
        Statistics stat;
        /// Why next() returns no solution
        EndReason reason;
        /// Why the last call to next() returned no solution
        EndReason end;

    public:
        /// Initialize, next() returns no solution for reason \a r
        Dead(const Options& o, const Statistics& stat0, EndReason r);
        /// Return next solution (nullptr, if none exists or search has been stopped)
        Space* next() override;
        /// Accept the bound \a b, as no solution remains to be restricted
        void constrain(const Space& b) override;
        /// Return statistics
        Statistics statistics() const override;
        /// Return why the last call to next() returned no solution
        EndReason end_reason() const override;
        /// Delete
        ~Dead() override;
    };

    template <class Tracer>
    Dead<Tracer>::Dead(const Options& o, const Statistics& stat0, EndReason r)
        : tracer(o.tracer), stat(stat0), reason(r), end(EndReason::NotEnded) {
        tracer.engine(SearchTracer::EngineType::OTHER, 1U);
        tracer.worker();
    }

    template <class Tracer>
    Space*
    Dead<Tracer>::next() {
        end = reason;
        return nullptr;
    }

    template <class Tracer>
    void
    Dead<Tracer>::constrain(const Space& b) {
        (void)b;
    }

    template <class Tracer>
    EndReason
    Dead<Tracer>::end_reason() const {
        return end;
    }

    template <class Tracer>
    Statistics
    Dead<Tracer>::statistics() const {
        return stat;
    }

    template <class Tracer>
    Dead<Tracer>::~Dead() {
        tracer.done();
    }

    Engine*
    dead(const Options& o, const Statistics& stat, EndReason r) {
        if (o.tracer)
            return new Dead<TraceRecorder>(o, stat, r);
        return new Dead<NoTraceRecorder>(o, stat, r);
    }

} // namespace Gecode::Search::Seq

// STATISTICS: search-seq
