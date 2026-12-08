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

namespace Gecode::Search {

    /**
     * \defgroup FuncThrowSearch %Search exceptions
     * \ingroup FuncThrow
     */
    //@{
    /// %Exception: Uninitialized cutoff for restart-based search
    class GECODE_SEARCH_EXPORT UninitializedCutoff : public Exception {
    public:
        /// Initialize with location \a l
        UninitializedCutoff(const char* l);
    };
    /// %Exception: No assets requested for portfolio-based search
    class GECODE_SEARCH_EXPORT NoAssets : public Exception {
    public:
        /// Initialize with location \a l
        NoAssets(const char* l);
    };
    /// %Exception: Mixed non-best and best solution search requested
    class GECODE_SEARCH_EXPORT MixedBest : public Exception {
    public:
        /// Initialize with location \a l
        MixedBest(const char* l);
    };
    /// %Exception: Portfolio spoke without brancher although the hub had branchers
    class GECODE_SEARCH_EXPORT SpokeNoBrancher : public Exception {
    public:
        /// Initialize with location \a l
        SpokeNoBrancher(const char* l);
    };
    /// %Exception: Best solution search is not supported
    class GECODE_SEARCH_EXPORT NoBest : public Exception {
    public:
        /// Initialize with location \a l
        NoBest(const char* l);
    };
    /// %Exception: Invalid requested number of search workers
    class GECODE_SEARCH_EXPORT InvalidWorkerRequest : public Exception {
    public:
        /// Initialize with location \a l
        InvalidWorkerRequest(const char* l);
    };
    /// %Exception: Request through an empty worker control
    class GECODE_SEARCH_EXPORT UninitializedWorkerControl : public Exception {
    public:
        /// Initialize with location \a l
        UninitializedWorkerControl(const char* l);
    };
    /// %Exception: Worker control is already bound or used in an unsupported engine
    class GECODE_SEARCH_EXPORT WorkerControlInUse : public Exception {
    public:
        /// Initialize with location \a l
        WorkerControlInUse(const char* l);
    };
    /// %Exception: Incomparable objectives are unsupported by best search
    class GECODE_SEARCH_EXPORT Incomparable : public Exception {
    public:
        /// Initialize with location \a l
        Incomparable(const char* l);
    };
    /// %Exception: Builder applied to a space of a type it cannot search
    class GECODE_SEARCH_EXPORT WrongSpaceType : public Exception {
    public:
        /// Initialize with location \a l
        WrongSpaceType(const char* l);
    };
#ifdef GECODE_HAS_EXPERIMENTAL
    /// %Exception: Missing guidance for heuristic search
    class GECODE_SEARCH_EXPORT UninitializedGuidance : public Exception {
    public:
        /// Initialize with location \a l
        UninitializedGuidance(const char* l);
    };
    /// %Exception: Search engine does not support tracing
    class GECODE_SEARCH_EXPORT UnsupportedTracer : public Exception {
    public:
        /// Initialize with location \a l
        UnsupportedTracer(const char* l);
    };
#endif

    //@}
} // namespace Gecode::Search

// STATISTICS: search-other
