/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *     Vincent Barichard <Vincent.Barichard@univ-angers.fr>
 *
 *  Copyright:
 *     Christian Schulte, 2012
 *     Vincent Barichard, 2012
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

    forceinline Archive&
    operator<<(Archive& e, FloatNumBranch nl) {
        return e << nl.n << nl.l;
    }

    forceinline Archive&
    operator>>(Archive& e, FloatNumBranch& nl) {
        return e >> nl.n >> nl.l;
    }

} // namespace Gecode

namespace Gecode::Float::Branch {

    forceinline
    ValSelLq::ValSelLq(Space& home, const ValBranch<Var>& vb)
        : ValSel<FloatView, FloatNumBranch>(home, vb) {}
    forceinline
    ValSelLq::ValSelLq(Space& home, ValSelLq& vs)
        : ValSel<FloatView, FloatNumBranch>(home, vs) {}
    forceinline FloatNumBranch
    ValSelLq::val(const Space&, FloatView x, int) {
        FloatNumBranch nl;
        nl.n = x.med();
        nl.l = true;
        return nl;
    }

    forceinline
    ValSelGq::ValSelGq(Space& home, const ValBranch<Var>& vb)
        : ValSel<FloatView, FloatNumBranch>(home, vb) {}
    forceinline
    ValSelGq::ValSelGq(Space& home, ValSelGq& vs)
        : ValSel<FloatView, FloatNumBranch>(home, vs) {}
    forceinline FloatNumBranch
    ValSelGq::val(const Space&, FloatView x, int) {
        FloatNumBranch nl;
        nl.n = x.med();
        nl.l = false;
        return nl;
    }

    forceinline
    ValSelRnd::ValSelRnd(Space& home, const ValBranch<Var>& vb)
        : ValSel<FloatView, FloatNumBranch>(home, vb), r(vb.rnd()) {}
    forceinline
    ValSelRnd::ValSelRnd(Space& home, ValSelRnd& vs)
        : ValSel<FloatView, FloatNumBranch>(home, vs), r(vs.r) {}
    forceinline FloatNumBranch
    ValSelRnd::val(const Space&, FloatView x, int) {
        FloatNumBranch nl;
        Rnd t = r;
        nl.n = x.med();
        nl.l = (t(2U) == 0U);
        return nl;
    }
    forceinline bool
    ValSelRnd::notice() const {
        return false;
    }
    forceinline void
    ValSelRnd::dispose(Space&) {
        r.~Rnd();
    }

    template <class Fallback>
    forceinline
    ValSelSolution<Fallback>::ValSelSolution(Space& home, const ValBranch<Var>& vb)
        : ValSel<FloatView, FloatNumBranch>(home, vb), sv(static_cast<const FloatValBranch&>(vb).solution_values()),
          fb(home, vb) {}
    template <class Fallback>
    forceinline
    ValSelSolution<Fallback>::ValSelSolution(Space& home, ValSelSolution& vs)
        : ValSel<FloatView, FloatNumBranch>(home, vs), sv(vs.sv), fb(home, vs.fb) {}
    template <class Fallback>
    forceinline FloatNumBranch
    ValSelSolution<Fallback>::val(const Space& home, FloatView x, int i) {
        if (!sv.empty() && (i < sv.size())) {
            // Read the stored value once, as another thread may update it
            FloatNum v = sv[i];
            if ((x.min() <= v) && (v <= x.max())) {
                FloatNumBranch nl;
                nl.n = x.med();
                nl.l = (v <= nl.n);
                return nl;
            }
        }
        return fb.val(home, x, i);
    }
    template <class Fallback>
    forceinline bool
    ValSelSolution<Fallback>::notice() const {
        return true;
    }
    template <class Fallback>
    forceinline void
    ValSelSolution<Fallback>::dispose(Space& home) {
        sv.~FloatSolutionValues();
        fb.dispose(home);
    }

} // namespace Gecode::Float::Branch

// STATISTICS: float-branch
