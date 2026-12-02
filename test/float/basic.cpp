/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *     Vincent Barichard <Vincent.Barichard@univ-angers.fr>
 *
 *  Copyright:
 *     Christian Schulte, 2005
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

#include "test/float.hh"

#include <gecode/minimodel.hh>

#include <cmath>
#include <memory>

/// %Tests for basic setup
namespace Test::Float::Basic {

    /**
     * \defgroup TaskTestFloatBasic Basic setup
     * \ingroup TaskTestFloat
     */
    //@{

    /// %Test whether testing infrastructure for float variables works
    class Basic : public Test {
    public:
        /// Initialize test
        Basic(Gecode::FloatNum n, Gecode::FloatNum s) : Test("Basic", 3, -n, n, s, COMPLETE_ASSIGNMENT, false) {}
        /// Initialize test
        Basic(const Gecode::FloatVal& v, Gecode::FloatNum s) : Test("Basic", 3, v, s, COMPLETE_ASSIGNMENT, false) {}
        /// Check whether \a x is a solution
        MaybeType
        solution(const Assignment&) const override {
            return MT_TRUE;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space&, Gecode::FloatVarArray&) override {}
        /// Post reified constraint on \a x for \a r
        void
        post(Gecode::Space&, Gecode::FloatVarArray&, Gecode::Reify) override {
            // Reification for no constraint is not interesting
            GECODE_NEVER;
        }
    };

    namespace {
        Basic b1(3, 1.5);
        Basic b2(Gecode::FloatVal(-2, 10), 1.5);
    } // namespace

    /// Test interval medians at the numerical limits and special values
    class Median : public Base {
    private:
        /// Test median inclusion and splitting of non-tight intervals
        static bool
        valid(const Gecode::FloatVal& x) {
            const Gecode::FloatNum m = x.med();
            return (m >= x.min()) && (m <= x.max()) && (x.tight() || ((m > x.min()) && (m < x.max())));
        }

    public:
        /// Create and register test
        Median() : Base("Float::Basic::Median") {}
        /// Perform test
        bool
        run() override {
            using namespace Gecode;
            const FloatNum m = Gecode::Float::Limits::max;
            const FloatNum i = std::numeric_limits<FloatNum>::infinity();
            const FloatNum d = std::numeric_limits<FloatNum>::denorm_min();
            const FloatVal negative(-m, -m / 2.0);
            const FloatVal positive(m / 2.0, m);
            const FloatVal mixed(-m, m);
            // The subtraction-based formula rounds this median one ULP upward.
            const FloatVal closest(3.07187504409887e-53, 7.805365587017815e-45);
            return valid(negative) && valid(positive) && valid(mixed) && (closest.med() == 3.902682808868283e-45) &&
                   (FloatVal(-i, -1.0).med() == -i) && (FloatVal(1.0, i).med() == i) &&
                   (FloatVal(-i, i).med() == 0.0) && (FloatVal(-i, -i).med() == -i) && (FloatVal(i, i).med() == i) &&
                   !std::signbit(FloatVal(-0.0, 0.0).med()) && (FloatVal(0.0, 2.0 * d).med() == d) &&
                   (FloatVal(-2.0 * d, 0.0).med() == -d);
        }
    };

    namespace {
        Median median;
    }

    /// Space minimizing or maximizing a single float variable
    template <class Optimize>
    class OptimizeSpace : public Optimize {
    public:
        /// The cost variable
        Gecode::FloatVar x;
        /// Create space with cost variable in [0,1] and step \a step
        OptimizeSpace(Gecode::FloatNum step = 0.0) : Optimize(step), x(*this, 0.0, 1.0) {}
        /// Constructor for cloning \a s
        OptimizeSpace(OptimizeSpace& s) : Optimize(s) {
            x.update(*this, s.x);
        }
        /// Copy during cloning
        Gecode::Space*
        copy() override {
            return new OptimizeSpace(*this);
        }
        /// Return cost
        Gecode::FloatVar
        cost() const override {
            return x;
        }
    };

    /// Test that the MiniModel float cuts prune the incumbent value
    class OptimizeCut : public Base {
    private:
        /// Return whether constraining by an incumbent with cost 0.5 leaves
        /// an unassigned cost and store its remaining domain in \a d
        template <class Optimize>
        static bool
        cut(Gecode::FloatVal& d) {
            using namespace Gecode;
            OptimizeSpace<Optimize> root;
            std::unique_ptr<OptimizeSpace<Optimize>> best(static_cast<OptimizeSpace<Optimize>*>(root.clone()));
            rel(*best, best->x, FRT_EQ, 0.5);
            if (best->status() == SS_FAILED)
                return false;
            std::unique_ptr<OptimizeSpace<Optimize>> s(static_cast<OptimizeSpace<Optimize>*>(root.clone()));
            s->constrain(*best);
            if ((s->status() == SS_FAILED) || s->x.assigned())
                return false;
            d = s->x.domain();
            return true;
        }
        /// Return whether a space with step \a step whose cost is \a candidate
        /// survives constraining by an incumbent with cost \a incumbent
        template <class Optimize>
        static bool
        admits(Gecode::FloatNum step, const Gecode::FloatVal& incumbent, const Gecode::FloatVal& candidate) {
            using namespace Gecode;
            OptimizeSpace<Optimize> best(step);
            dom(best, best.x, incumbent.min(), incumbent.max());
            if ((best.status() == SS_FAILED) || !best.x.assigned())
                return false;
            OptimizeSpace<Optimize> s(step);
            dom(s, s.x, candidate.min(), candidate.max());
            if (s.status() == SS_FAILED)
                return false;
            s.constrain(best);
            return s.status() != SS_FAILED;
        }

    public:
        /// Create and register test
        OptimizeCut() : Base("Float::Basic::OptimizeCut") {}
        /// Perform test
        bool
        run() override {
            using namespace Gecode;
            FloatVal min, max;
            if (!cut<FloatMinimizeSpace>(min) || !cut<FloatMaximizeSpace>(max) || (min.max() >= 0.5) ||
                (max.min() <= 0.5))
                return false;
            // An assigned cost one ulp wide that ranks equal to the incumbent
            // is no improvement.
            const FloatVal half_ulp(0.5, std::nextafter(0.5, 1.0));
            if (admits<FloatMinimizeSpace>(0.0, half_ulp, half_ulp) ||
                admits<FloatMaximizeSpace>(0.0, half_ulp, half_ulp))
                return false;
            // Neither 1 - 0.1 nor 0.5 + 0.1 is a float. The float nearest to
            // each on the improving side improves by more than the step and
            // must be admitted; its neighbour towards the incumbent improves
            // by less and must be excluded.
            const FloatVal below = FloatVal(1.0) - 0.1;
            const FloatVal above = FloatVal(0.5) + 0.1;
            return (below.min() < below.max()) && (above.min() < above.max()) &&
                   admits<FloatMinimizeSpace>(0.1, 1.0, below.min()) &&
                   !admits<FloatMinimizeSpace>(0.1, 1.0, below.max()) &&
                   admits<FloatMaximizeSpace>(0.1, 0.5, above.max()) &&
                   !admits<FloatMaximizeSpace>(0.1, 0.5, above.min());
        }
    };

    /// Test comparing float views
    class ViewCompare : public Base {
    private:
        /// Space for the variables behind the views
        class Fixture : public Gecode::Space {
        public:
            Fixture() = default;
            // NOLINTNEXTLINE(modernize-use-equals-default)
            Fixture(Fixture& fixture) : Gecode::Space(fixture) {}
            Gecode::Space*
            copy() override {
                return new Fixture(*this);
            }
        };

    public:
        /// Create and register test
        ViewCompare() : Base("Float::Basic::View::Compare") {}
        /// Perform test
        bool
        run() override {
            using namespace Gecode;
            using namespace Gecode::Float;
            Fixture home;
            FloatView x(FloatVar(home, 0.0, 1.0));
            FloatView y(FloatVar(home, 0.0, 1.0));
            MinusView mx(x);
            return compares_equal(mx, MinusView(x)) && compares_unequal(mx, MinusView(y)) &&
                   compares_equal(OffsetView(x, 1.0), OffsetView(x, 1.0)) &&
                   compares_unequal(OffsetView(x, 1.0), OffsetView(x, 2.0)) &&
                   compares_unequal(OffsetView(x, 1.0), OffsetView(y, 1.0)) &&
                   compares_equal(ScaleView(2.0, x), ScaleView(2.0, x)) &&
                   compares_unequal(ScaleView(2.0, x), ScaleView(3.0, x)) &&
                   compares_unequal(ScaleView(2.0, x), ScaleView(2.0, y)) && compares_unequal(x, mx);
        }
    };

    namespace {
        OptimizeCut optimize_cut;
        ViewCompare view_compare;
    } // namespace
    //@}

} // namespace Test::Float::Basic
// namespace Test::Float

// STATISTICS: test-float
