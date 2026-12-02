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
    FloatValBranch::FloatValBranch(Select s0)
        : s(s0) {}

    forceinline
    FloatValBranch::FloatValBranch(const Rnd& r)
        : ValBranch<FloatVar>(r), s(SEL_SPLIT_RND) {}

    forceinline
    FloatValBranch::FloatValBranch(FloatBranchVal v, FloatBranchCommit c)
        : ValBranch<FloatVar>(std::move(v), std::move(c)), s(SEL_VAL_COMMIT) {}

    inline FloatValBranch::FloatValBranch(const FloatSolutionValues& v, const FloatValBranch& fallback)
        : ValBranch<FloatVar>(fallback), sv(v) {
        if (!sv)
            throw UninitializedSolutionValues("Float::FLOAT_VAL_SOLUTION");
        switch (fallback.select()) {
        case SEL_SPLIT_MIN:
            s = SEL_SOLUTION_SPLIT_MIN;
            break;
        case SEL_SPLIT_MAX:
            s = SEL_SOLUTION_SPLIT_MAX;
            break;
        case SEL_SPLIT_RND:
            s = SEL_SOLUTION_SPLIT_RND;
            break;
        default:
            throw UnsupportedFallback("Float::FLOAT_VAL_SOLUTION");
        }
    }

    forceinline FloatValBranch::Select
    FloatValBranch::select() const {
        return s;
    }

    forceinline const FloatSolutionValues&
    FloatValBranch::solution_values() const {
        return sv;
    }

    inline FloatValBranch
    FLOAT_VAL_SPLIT_MIN() {
        return FloatValBranch(FloatValBranch::SEL_SPLIT_MIN);
    }

    inline FloatValBranch
    FLOAT_VAL_SPLIT_MAX() {
        return FloatValBranch(FloatValBranch::SEL_SPLIT_MAX);
    }

    inline FloatValBranch
    FLOAT_VAL_SPLIT_RND(const Rnd& r) {
        return FloatValBranch(r);
    }

    inline FloatValBranch
    FLOAT_VAL(FloatBranchVal v, FloatBranchCommit c) {
        return FloatValBranch(std::move(v), std::move(c));
    }

    inline FloatValBranch
    FLOAT_VAL_SOLUTION(const FloatSolutionValues& v, const FloatValBranch& fallback) {
        return FloatValBranch(v, fallback);
    }

} // namespace Gecode

// STATISTICS: float-branch
