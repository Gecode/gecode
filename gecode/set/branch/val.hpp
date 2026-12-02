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
    SetValBranch::SetValBranch(Select s0)
        : s(s0) {}

    forceinline
    SetValBranch::SetValBranch(Select s0, const Rnd& r)
        : ValBranch<SetVar>(r), s(s0) {}

    forceinline
    SetValBranch::SetValBranch(SetBranchVal v, SetBranchCommit c)
        : ValBranch<SetVar>(std::move(v), std::move(c)), s(SEL_VAL_COMMIT) {}

    inline SetValBranch::SetValBranch(const SetSolutionValues& v, const SetValBranch& fallback)
        : ValBranch<SetVar>(fallback), sv(v) {
        if (!sv)
            throw UninitializedSolutionValues("Set::SET_VAL_SOLUTION");
        switch (fallback.select()) {
        case SEL_MIN_INC:
            s = SEL_SOLUTION_MIN_INC;
            break;
        case SEL_MIN_EXC:
            s = SEL_SOLUTION_MIN_EXC;
            break;
        case SEL_MED_INC:
            s = SEL_SOLUTION_MED_INC;
            break;
        case SEL_MED_EXC:
            s = SEL_SOLUTION_MED_EXC;
            break;
        case SEL_MAX_INC:
            s = SEL_SOLUTION_MAX_INC;
            break;
        case SEL_MAX_EXC:
            s = SEL_SOLUTION_MAX_EXC;
            break;
        case SEL_RND_INC:
            s = SEL_SOLUTION_RND_INC;
            break;
        case SEL_RND_EXC:
            s = SEL_SOLUTION_RND_EXC;
            break;
        default:
            throw UnsupportedFallback("Set::SET_VAL_SOLUTION");
        }
    }

    forceinline SetValBranch::Select
    SetValBranch::select() const {
        return s;
    }

    forceinline const SetSolutionValues&
    SetValBranch::solution_values() const {
        return sv;
    }

    inline SetValBranch
    SET_VAL_MIN_INC() {
        return SetValBranch(SetValBranch::SEL_MIN_INC);
    }

    inline SetValBranch
    SET_VAL_MIN_EXC() {
        return SetValBranch(SetValBranch::SEL_MIN_EXC);
    }

    inline SetValBranch
    SET_VAL_MED_INC() {
        return SetValBranch(SetValBranch::SEL_MED_INC);
    }

    inline SetValBranch
    SET_VAL_MED_EXC() {
        return SetValBranch(SetValBranch::SEL_MED_EXC);
    }

    inline SetValBranch
    SET_VAL_MAX_INC() {
        return SetValBranch(SetValBranch::SEL_MAX_INC);
    }

    inline SetValBranch
    SET_VAL_MAX_EXC() {
        return SetValBranch(SetValBranch::SEL_MAX_EXC);
    }

    inline SetValBranch
    SET_VAL_RND_INC(const Rnd& r) {
        return SetValBranch(SetValBranch::SEL_RND_INC, r);
    }

    inline SetValBranch
    SET_VAL_RND_EXC(const Rnd& r) {
        return SetValBranch(SetValBranch::SEL_RND_EXC, r);
    }

    inline SetValBranch
    SET_VAL(SetBranchVal v, SetBranchCommit c) {
        return SetValBranch(std::move(v), std::move(c));
    }

    inline SetValBranch
    SET_VAL_SOLUTION(const SetSolutionValues& v, const SetValBranch& fallback) {
        return SetValBranch(v, fallback);
    }

} // namespace Gecode

// STATISTICS: set-branch
