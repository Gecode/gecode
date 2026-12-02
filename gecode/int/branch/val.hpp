/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2012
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

namespace Gecode {

    forceinline
    IntValBranch::IntValBranch(Select s0)
        : s(s0) {}

    forceinline
    IntValBranch::IntValBranch(const Rnd& r)
        : ValBranch<IntVar>(r), s(SEL_RND) {}

    forceinline
    IntValBranch::IntValBranch(IntBranchVal v, IntBranchCommit c)
        : ValBranch<IntVar>(std::move(v), std::move(c)), s(SEL_VAL_COMMIT) {}

    inline IntValBranch::IntValBranch(const IntSolutionValues& v, const IntValBranch& fallback)
        : ValBranch<IntVar>(fallback), sv(v) {
        if (!sv)
            throw UninitializedSolutionValues("Int::INT_VAL_SOLUTION");
        switch (fallback.select()) {
        case SEL_MIN:
            s = SEL_SOLUTION_MIN;
            break;
        case SEL_MED:
            s = SEL_SOLUTION_MED;
            break;
        case SEL_MAX:
            s = SEL_SOLUTION_MAX;
            break;
        case SEL_RND:
            s = SEL_SOLUTION_RND;
            break;
        default:
            throw UnsupportedFallback("Int::INT_VAL_SOLUTION");
        }
    }

    forceinline IntValBranch::Select
    IntValBranch::select() const {
        return s;
    }

    forceinline const IntSolutionValues&
    IntValBranch::solution_values() const {
        return sv;
    }

    inline IntValBranch
    INT_VAL_MIN() {
        return IntValBranch(IntValBranch::SEL_MIN);
    }

    inline IntValBranch
    INT_VAL_MED() {
        return IntValBranch(IntValBranch::SEL_MED);
    }

    inline IntValBranch
    INT_VAL_MAX() {
        return IntValBranch(IntValBranch::SEL_MAX);
    }

    inline IntValBranch
    INT_VAL_RND(const Rnd& r) {
        return IntValBranch(r);
    }

    inline IntValBranch
    INT_VAL_SPLIT_MIN() {
        return IntValBranch(IntValBranch::SEL_SPLIT_MIN);
    }

    inline IntValBranch
    INT_VAL_SPLIT_MAX() {
        return IntValBranch(IntValBranch::SEL_SPLIT_MAX);
    }

    inline IntValBranch
    INT_VAL_RANGE_MIN() {
        return IntValBranch(IntValBranch::SEL_RANGE_MIN);
    }

    inline IntValBranch
    INT_VAL_RANGE_MAX() {
        return IntValBranch(IntValBranch::SEL_RANGE_MAX);
    }

    inline IntValBranch
    INT_VAL(IntBranchVal v, IntBranchCommit c) {
        return IntValBranch(std::move(v), std::move(c));
    }

    inline IntValBranch
    INT_VALUES_MIN() {
        return IntValBranch(IntValBranch::SEL_VALUES_MIN);
    }

    inline IntValBranch
    INT_VALUES_MAX() {
        return IntValBranch(IntValBranch::SEL_VALUES_MAX);
    }

    inline IntValBranch
    INT_VAL_SOLUTION(const IntSolutionValues& v, const IntValBranch& fallback) {
        return IntValBranch(v, fallback);
    }

    forceinline
    BoolValBranch::BoolValBranch(Select s0)
        : s(s0) {}

    forceinline
    BoolValBranch::BoolValBranch(const Rnd& r)
        : ValBranch<BoolVar>(r), s(SEL_RND) {}

    forceinline
    BoolValBranch::BoolValBranch(BoolBranchVal v, BoolBranchCommit c)
        : ValBranch<BoolVar>(std::move(v), std::move(c)), s(SEL_VAL_COMMIT) {}

    inline BoolValBranch::BoolValBranch(const IntSolutionValues& v, const BoolValBranch& fallback)
        : ValBranch<BoolVar>(fallback), sv(v) {
        if (!sv)
            throw UninitializedSolutionValues("Int::BOOL_VAL_SOLUTION");
        switch (fallback.select()) {
        case SEL_MIN:
            s = SEL_SOLUTION_MIN;
            break;
        case SEL_MAX:
            s = SEL_SOLUTION_MAX;
            break;
        case SEL_RND:
            s = SEL_SOLUTION_RND;
            break;
        default:
            throw UnsupportedFallback("Int::BOOL_VAL_SOLUTION");
        }
    }

    forceinline BoolValBranch::Select
    BoolValBranch::select() const {
        return s;
    }

    forceinline const IntSolutionValues&
    BoolValBranch::solution_values() const {
        return sv;
    }

    inline BoolValBranch
    BOOL_VAL_MIN() {
        return BoolValBranch(BoolValBranch::SEL_MIN);
    }

    inline BoolValBranch
    BOOL_VAL_MAX() {
        return BoolValBranch(BoolValBranch::SEL_MAX);
    }

    inline BoolValBranch
    BOOL_VAL_RND(const Rnd& r) {
        return BoolValBranch(r);
    }

    inline BoolValBranch
    BOOL_VAL(BoolBranchVal v, BoolBranchCommit c) {
        return BoolValBranch(std::move(v), std::move(c));
    }

    inline BoolValBranch
    BOOL_VAL_SOLUTION(const IntSolutionValues& v, const BoolValBranch& fallback) {
        return BoolValBranch(v, fallback);
    }

} // namespace Gecode

// STATISTICS: int-branch
