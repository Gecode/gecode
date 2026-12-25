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

namespace Gecode::Int::Branch {

    template <class View>
    forceinline
    ValSelMin<View>::ValSelMin(Space& home, const ValBranch<Var>& vb)
        : ValSel<View, int>(home, vb) {}
    template <class View>
    forceinline
    ValSelMin<View>::ValSelMin(Space& home, ValSelMin& vs)
        : ValSel<View, int>(home, vs) {}
    template <class View>
    forceinline int
    ValSelMin<View>::val(const Space&, View x, int) {
        return x.min();
    }

    template <class View>
    forceinline
    ValSelMax<View>::ValSelMax(Space& home, const ValBranch<Var>& vb)
        : ValSel<View, int>(home, vb) {}
    template <class View>
    forceinline
    ValSelMax<View>::ValSelMax(Space& home, ValSelMax& vs)
        : ValSel<View, int>(home, vs) {}
    template <class View>
    forceinline int
    ValSelMax<View>::val(const Space&, View x, int) {
        return x.max();
    }

    template <class View>
    forceinline
    ValSelMed<View>::ValSelMed(Space& home, const ValBranch<Var>& vb)
        : ValSel<View, int>(home, vb) {}
    template <class View>
    forceinline
    ValSelMed<View>::ValSelMed(Space& home, ValSelMed& vs)
        : ValSel<View, int>(home, vs) {}
    template <class View>
    forceinline int
    ValSelMed<View>::val(const Space&, View x, int) {
        return x.med();
    }

    template <class View>
    forceinline
    ValSelAvg<View>::ValSelAvg(Space& home, const ValBranch<Var>& vb)
        : ValSel<View, int>(home, vb) {}
    template <class View>
    forceinline
    ValSelAvg<View>::ValSelAvg(Space& home, ValSelAvg& vs)
        : ValSel<View, int>(home, vs) {}
    template <class View>
    forceinline int
    ValSelAvg<View>::val(const Space&, View x, int) {
        return (x.width() == 2U) ? x.min() : static_cast<int>((static_cast<long long int>(x.min()) + x.max()) / 2);
    }

    template <class View, class Random>
    forceinline
    ValSelRnd<View, Random>::ValSelRnd(Space& home, const ValBranch<Var>& vb)
        : ValSel<View, int>(home, vb), r(vb.rnd()) {}
    template <class View, class Random>
    forceinline
    ValSelRnd<View, Random>::ValSelRnd(Space& home, ValSelRnd& vs)
        : ValSel<View, int>(home, vs), r(vs.r) {}
    template <class View, class Random>
    forceinline int
    ValSelRnd<View, Random>::val(const Space&, View x, int) {
        Random t = r;
        unsigned int p = t(x.size());
        for (ViewRanges<View> i(x); i(); ++i) {
            if (i.width() > p)
                return i.min() + static_cast<int>(p);
            p -= i.width();
        }
        GECODE_NEVER;
        return 0;
    }
    template <class View, class Random>
    forceinline bool
    ValSelRnd<View, Random>::notice() const {
        return !std::is_trivially_destructible_v<Random>;
    }
    template <class View, class Random>
    forceinline void
    ValSelRnd<View, Random>::dispose(Space&) {
        r.~Random();
    }

    forceinline
    ValSelRangeMin::ValSelRangeMin(Space& home, const ValBranch<IntVar>& vb)
        : ValSel<IntView, int>(home, vb) {}
    forceinline
    ValSelRangeMin::ValSelRangeMin(Space& home, ValSelRangeMin& vs)
        : ValSel<IntView, int>(home, vs) {}
    forceinline int
    ValSelRangeMin::val(const Space&, IntView x, int) {
        if (x.range()) {
            return (x.width() == 2) ? x.min() : (x.min() + (x.max() - x.min()) / 2);
        }
        ViewRanges<View> r(x);
        return r.max();
    }

    forceinline
    ValSelRangeMax::ValSelRangeMax(Space& home, const ValBranch<IntVar>& vb)
        : ValSel<IntView, int>(home, vb) {}
    forceinline
    ValSelRangeMax::ValSelRangeMax(Space& home, ValSelRangeMax& vs)
        : ValSel<IntView, int>(home, vs) {}
    forceinline int
    ValSelRangeMax::val(const Space&, IntView x, int) {
        if (x.range()) {
            return (x.width() == 2) ? x.max() : (x.max() - (x.max() - x.min()) / 2);
        }
        int min;
        ViewRanges<IntView> r(x);
        do {
            min = r.min();
            ++r;
        } while (r());
        return min;
    }

    /// Return the solution values of the integer value branching \a vb
    forceinline const IntSolutionValues&
    solution_values_of(const ValBranch<IntVar>& vb) {
        return static_cast<const IntValBranch&>(vb).solution_values();
    }
    /// Return the solution values of the Boolean value branching \a vb
    forceinline const IntSolutionValues&
    solution_values_of(const ValBranch<BoolVar>& vb) {
        return static_cast<const BoolValBranch&>(vb).solution_values();
    }

    template <class View, class Fallback>
    forceinline
    ValSelSolution<View, Fallback>::ValSelSolution(Space& home, const ValBranch<Var>& vb)
        : ValSel<View, int>(home, vb), sv(solution_values_of(vb)), fb(home, vb) {}
    template <class View, class Fallback>
    forceinline
    ValSelSolution<View, Fallback>::ValSelSolution(Space& home, ValSelSolution& vs)
        : ValSel<View, int>(home, vs), sv(vs.sv), fb(home, vs.fb) {}
    template <class View, class Fallback>
    forceinline int
    ValSelSolution<View, Fallback>::val(const Space& home, View x, int i) {
        if (!sv.empty() && (i < sv.size())) {
            // Read the stored value once, as another thread may update it
            int n = sv[i];
            if (x.in(n))
                return n;
        }
        return fb.val(home, x, i);
    }
    template <class View, class Fallback>
    forceinline bool
    ValSelSolution<View, Fallback>::notice() const {
        return true;
    }
    template <class View, class Fallback>
    forceinline void
    ValSelSolution<View, Fallback>::dispose(Space& home) {
        sv.~IntSolutionValues();
        fb.dispose(home);
    }

} // namespace Gecode::Int::Branch

// STATISTICS: int-branch
