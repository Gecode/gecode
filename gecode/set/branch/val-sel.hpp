/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Contributing authors:
 *     Gabor Szokoli <szokoli@gecode.dev>
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2012
 *     Gabor Szokoli, 2004
 *     Guido Tack, 2004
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

namespace Gecode::Set::Branch {

    forceinline
    ValSelMin::ValSelMin(Space& home, const ValBranch<Var>& vb)
        : ValSel<SetView, int>(home, vb) {}
    forceinline
    ValSelMin::ValSelMin(Space& home, ValSelMin& vs)
        : ValSel<SetView, int>(home, vs) {}
    forceinline int
    ValSelMin::val(const Space&, SetView x, int) {
        UnknownRanges<SetView> u(x);
        return u.min();
    }

    forceinline
    ValSelMax::ValSelMax(Space& home, const ValBranch<Var>& vb)
        : ValSel<SetView, int>(home, vb) {}
    forceinline
    ValSelMax::ValSelMax(Space& home, ValSelMax& vs)
        : ValSel<SetView, int>(home, vs) {}
    forceinline int
    ValSelMax::val(const Space&, SetView x, int) {
        int max = 0;
        for (UnknownRanges<SetView> u(x); u(); ++u)
            max = u.max();
        return max;
    }

    forceinline
    ValSelMed::ValSelMed(Space& home, const ValBranch<Var>& vb)
        : ValSel<SetView, int>(home, vb) {}
    forceinline
    ValSelMed::ValSelMed(Space& home, ValSelMed& vs)
        : ValSel<SetView, int>(home, vs) {}
    forceinline int
    ValSelMed::val(const Space&, SetView x, int) {
        UnknownRanges<SetView> u1(x);
        unsigned int i = Iter::Ranges::size(u1) / 2;
        UnknownRanges<SetView> u2(x);
        int med = (u2.min() + u2.max()) / 2;
        ++u2;
        if (!u2()) {
            return med;
        }
        UnknownRanges<SetView> u3(x);
        while (i >= u3.width()) {
            i -= u3.width();
            ++u3;
        }
        return u3.min() + static_cast<int>(i);
    }

    forceinline
    ValSelRnd::ValSelRnd(Space& home, const ValBranch<Var>& vb)
        : ValSel<SetView, int>(home, vb), r(vb.rnd()) {}
    forceinline
    ValSelRnd::ValSelRnd(Space& home, ValSelRnd& vs)
        : ValSel<SetView, int>(home, vs), r(vs.r) {}
    forceinline int
    ValSelRnd::val(const Space&, SetView x, int) {
        UnknownRanges<SetView> u(x);
        Rnd t = r;
        unsigned int p = t(Iter::Ranges::size(u));
        for (UnknownRanges<SetView> i(x); i(); ++i) {
            if (i.width() > p)
                return i.min() + static_cast<int>(p);
            p -= i.width();
        }
        GECODE_NEVER;
        return 0;
    }
    forceinline bool
    ValSelRnd::notice() const {
        return false;
    }
    forceinline void
    ValSelRnd::dispose(Space&) {
        r.~Rnd();
    }

    // Elements are within Set::Limits, so 2n + 1 does not overflow
    forceinline int
    solution_include(int n) {
        return 2 * n;
    }
    forceinline int
    solution_exclude(int n) {
        return (2 * n) + 1;
    }
    forceinline int
    solution_element(int v) {
        return v >> 1;
    }
    forceinline bool
    solution_includes_first(int v) {
        return (v & 1) == 0;
    }

    forceinline bool
    solution_guided(const SetValBranch& vals) {
        switch (vals.select()) {
        case SetValBranch::SEL_SOLUTION_MIN_INC:
        case SetValBranch::SEL_SOLUTION_MIN_EXC:
        case SetValBranch::SEL_SOLUTION_MED_INC:
        case SetValBranch::SEL_SOLUTION_MED_EXC:
        case SetValBranch::SEL_SOLUTION_MAX_INC:
        case SetValBranch::SEL_SOLUTION_MAX_EXC:
        case SetValBranch::SEL_SOLUTION_RND_INC:
        case SetValBranch::SEL_SOLUTION_RND_EXC:
            return true;
        default:
            return false;
        }
    }

    template <class FallbackSel, Fallback first>
    forceinline
    ValSelSolution<FallbackSel, first>::ValSelSolution(Space& home, const ValBranch<Var>& vb)
        : ValSel<SetView, int>(home, vb), sv(static_cast<const SetValBranch&>(vb).solution_values()), fb(home, vb) {}
    template <class FallbackSel, Fallback first>
    forceinline
    ValSelSolution<FallbackSel, first>::ValSelSolution(Space& home, ValSelSolution& vs)
        : ValSel<SetView, int>(home, vs), sv(vs.sv), fb(home, vs.fb) {}
    template <class FallbackSel, Fallback first>
    forceinline int
    ValSelSolution<FallbackSel, first>::val(const Space& home, SetView x, int i) {
        if (!sv.empty() && (i < sv.size())) {
            // Copy the stored set once, as another thread may update it
            IntSet s = sv[i];
            UnknownRanges<SetView> u(x);
            IntSetRanges r(s);
            Iter::Ranges::Inter<UnknownRanges<SetView>, IntSetRanges> in(u, r);
            if (in())
                return solution_include(in.min());
            UnknownRanges<SetView> v(x);
            return solution_exclude(v.min());
        }
        const int n = fb.val(home, x, i);
        return (first == Fallback::Include) ? solution_include(n) : solution_exclude(n);
    }
    template <class FallbackSel, Fallback first>
    forceinline bool
    ValSelSolution<FallbackSel, first>::notice() const {
        return true;
    }
    template <class FallbackSel, Fallback first>
    forceinline void
    ValSelSolution<FallbackSel, first>::dispose(Space& home) {
        sv.~SetSolutionValues();
        fb.dispose(home);
    }

} // namespace Gecode::Set::Branch

// STATISTICS: set-branch
