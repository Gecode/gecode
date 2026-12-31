/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2005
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

#include "test/int.hh"

#include <gecode/minimodel.hh>

/// %Tests for linear constraints
namespace Test::Int::Linear {

    /// Check whether \a a has only one coefficients
    static bool
    one(const Gecode::IntArgs& a) {
        for (int i = a.size(); i--;)
            if (a[i] != 1)
                return false;
        return true;
    }

    /**
     * \defgroup TaskTestIntLinear Linear constraints
     * \ingroup TaskTestInt
     */
    //@{
    /// %Test linear relation over integer variables
    class IntInt : public Test {
    protected:
        /// Coefficients
        Gecode::IntArgs a;
        /// Integer relation type to propagate
        Gecode::IntRelType irt;
        /// Result
        int c;

    public:
        /// Create and register test
        IntInt(TestTags tags, const std::string& s, const Gecode::IntSet& d, const Gecode::IntArgs& a0,
               Gecode::IntRelType irt0, int c0, Gecode::IntPropLevel ipl = Gecode::IPL_BND)
            : Test(tags,
                   "Linear::Int::Int::" + str(irt0) + "::" + str(ipl) + "::" + s + "::" + str(c0) +
                       "::" + str(a0.size()),
                   a0.size(), d, ipl != Gecode::IPL_DOM, ipl),
              a(a0), irt(irt0), c(c0) {
            test_fixpoint = false;
        }
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            long long int e = 0;
            for (int i = 0; i < x.size(); i++)
                e += static_cast<long long int>(a[i]) * x[i];
            return cmp(e, irt, static_cast<long long int>(c));
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            if (one(a))
                Gecode::linear(home, x, irt, c, ipl);
            else
                Gecode::linear(home, a, x, irt, c, ipl);
        }
        /// Post reified constraint on \a x for \a r
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x, Gecode::Reify r) override {
            if (one(a))
                Gecode::linear(home, x, irt, c, r, ipl);
            else
                Gecode::linear(home, a, x, irt, c, r, ipl);
        }
    };

    /// %Test linear relation over integer variables
    class IntVar : public Test {
    protected:
        /// Coefficients
        Gecode::IntArgs a;
        /// Integer relation type to propagate
        Gecode::IntRelType irt;

    public:
        /// Create and register test
        IntVar(const std::string& s, const Gecode::IntSet& d, const Gecode::IntArgs& a0, Gecode::IntRelType irt0,
               Gecode::IntPropLevel ipl = Gecode::IPL_BND)
            : Test(TestTags::sweep(),
                   "Linear::Int::Var::" + str(irt0) + "::" + str(ipl) + "::" + s + "::" + str(a0.size()), a0.size() + 1,
                   d, ipl != Gecode::IPL_DOM, ipl),
              a(a0), irt(irt0) {
            test_fixpoint = false;
        }
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            double e = 0.0;
            for (int i = 0; i < a.size(); i++)
                e += a[i] * x[i];
            return cmp(e, irt, static_cast<double>(x[a.size()]));
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            int n = a.size();
            Gecode::IntVarArgs y(n);
            for (int i = n; i--;)
                y[i] = x[i];
            if (one(a))
                Gecode::linear(home, y, irt, x[n], ipl);
            else
                Gecode::linear(home, a, y, irt, x[n], ipl);
        }
        /// Post reified constraint on \a x for \a r
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x, Gecode::Reify r) override {
            int n = a.size();
            Gecode::IntVarArgs y(n);
            for (int i = n; i--;)
                y[i] = x[i];
            if (one(a))
                Gecode::linear(home, y, irt, x[n], r, ipl);
            else
                Gecode::linear(home, a, y, irt, x[n], r, ipl);
        }
    };

    /// %Test linear relation over Boolean variables equal to constant
    class BoolInt : public Test {
    protected:
        /// Coefficients
        Gecode::IntArgs a;
        /// Integer relation type to propagate
        Gecode::IntRelType irt;
        /// Righthand-side constant
        int c;

    public:
        /// Create and register test
        BoolInt(const std::string& s, const Gecode::IntArgs& a0, Gecode::IntRelType irt0, int c0)
            : Test(irt0 == Gecode::IRT_LQ ? TestTags::check() : TestTags(TestTags::sweep()),
                   "Linear::Bool::Int::" + str(irt0) + "::" + s + "::" + str(a0.size()) + "::" + str(c0), a0.size(), 0,
                   1, true, Gecode::IPL_DEF),
              a(a0), irt(irt0), c(c0) {
            test_fixpoint = false;
        }
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            double e = 0.0;
            for (int i = 0; i < x.size(); i++)
                e += a[i] * x[i];
            return cmp(e, irt, static_cast<double>(c));
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            Gecode::BoolVarArgs y(x.size());
            for (int i = x.size(); i--;)
                y[i] = Gecode::channel(home, x[i]);
            if (one(a))
                Gecode::linear(home, y, irt, c, Gecode::IPL_DEF);
            else
                Gecode::linear(home, a, y, irt, c, Gecode::IPL_DEF);
        }
        /// Post reified constraint on \a x for \a r
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x, Gecode::Reify r) override {
            Gecode::BoolVarArgs y(x.size());
            for (int i = x.size(); i--;)
                y[i] = Gecode::channel(home, x[i]);
            if (one(a))
                Gecode::linear(home, y, irt, c, r, Gecode::IPL_DEF);
            else
                Gecode::linear(home, a, y, irt, c, r, Gecode::IPL_DEF);
        }
    };

    /// %Test linear relation over Boolean variables equal to integer variable
    class BoolVar : public Test {
    protected:
        /// Coefficients
        Gecode::IntArgs a;
        /// Integer relation type to propagate
        Gecode::IntRelType irt;

    public:
        /// Create and register test
        BoolVar(const std::string& s, int min, int max, const Gecode::IntArgs& a0, Gecode::IntRelType irt0)
            : BoolVar(TestTags::sweep(), s, min, max, a0, irt0) {}
        /// Create and register test with tags \a tags
        BoolVar(TestTags tags, const std::string& s, int min, int max, const Gecode::IntArgs& a0,
                Gecode::IntRelType irt0)
            : Test(tags, "Linear::Bool::Var::" + str(irt0) + "::" + s, a0.size() + 1, min, max, true), a(a0),
              irt(irt0) {
            test_fixpoint = false;
        }
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int n = x.size() - 1;
            for (int i = 0; i < n; i++)
                if ((x[i] < 0) || (x[i] > 1))
                    return false;
            double e = 0.0;
            for (int i = 0; i < n; i++)
                e += a[i] * x[i];
            return cmp(e, irt, static_cast<double>(x[n]));
        }
        /// %Test whether \a x is to be ignored
        bool
        ignore(const Assignment& x) const override {
            for (int i = x.size() - 1; i--;)
                if ((x[i] < 0) || (x[i] > 1))
                    return true;
            return false;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            int n = x.size() - 1;
            Gecode::BoolVarArgs y(n);
            for (int i = n; i--;)
                y[i] = Gecode::channel(home, x[i]);
            if (one(a))
                Gecode::linear(home, y, irt, x[n]);
            else
                Gecode::linear(home, a, y, irt, x[n]);
        }
        /// Post reified constraint on \a x for \a r
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x, Gecode::Reify r) override {
            int n = x.size() - 1;
            Gecode::BoolVarArgs y(n);
            for (int i = n; i--;)
                y[i] = Gecode::channel(home, x[i]);
            if (one(a))
                Gecode::linear(home, y, irt, x[n], r);
            else
                Gecode::linear(home, a, y, irt, x[n], r);
        }
    };

    /// Space with a Boolean variable for sums without terms
    class EmptyFixture : public Gecode::Space {
    public:
        /// Reification variable
        Gecode::BoolVar b;
        /// Create fixture
        EmptyFixture() : b(*this, 0, 1) {}
        /// Constructor for cloning \a fixture
        EmptyFixture(EmptyFixture& fixture) : Gecode::Space(fixture) {
            b.update(*this, fixture.b);
        }
        /// Copy during cloning
        Gecode::Space*
        copy() override {
            return new EmptyFixture(*this);
        }
        /// Test whether the space is solved with \a b equal to \a val
        bool
        is_solved_with_b(int val) {
            return (status() == Gecode::SS_SOLVED) && b.assigned() && (b.val() == val);
        }
    };

    /**
     * \brief %Test linear constraints over no variables with a constant
     *
     * The relation has no variables for the constraint fixture to
     * enumerate, so the test checks the posting outcome directly.
     */
    class Empty : public Base {
    public:
        /// Create and register test
        Empty() : Base("Int::Linear::Empty") {}
        /// Perform test
        bool
        run() override {
            using namespace Gecode;
            IntVarArgs x;
            BoolVarArgs bx;
            IntArgs a;
            EmptyFixture eq, nq, bool_lq, reified, imp, rimp;
            linear(eq, x, IRT_EQ, 0, IPL_DOM);
            linear(nq, a, x, IRT_NQ, 0);
            linear(bool_lq, a, bx, IRT_LQ, -1);
            linear(reified, x, IRT_EQ, 1, Reify(reified.b));
            linear(imp, a, bx, IRT_GQ, 1, Reify(imp.b, RM_IMP));
            linear(rimp, bx, IRT_LQ, 0, Reify(rimp.b, RM_RIMP));
            return (eq.status() == SS_SOLVED) && (nq.status() == SS_FAILED) && (bool_lq.status() == SS_FAILED) &&
                   reified.is_solved_with_b(0) && imp.is_solved_with_b(0) && rimp.is_solved_with_b(1);
        }
    };
    Empty empty;

    /**
     * \brief %Test sums that fit into 32 bits although some of their parts do not
     *
     * Each variable has its own two values, whereas the constraint fixture
     * uses the same domain for all variables.
     */
    class IntParts : public Base {
    protected:
        /// Whether the constraint accepts exactly the solutions among all assignments
        static bool
        is_correct(const Gecode::IntArgs& a, const Gecode::IntArgs& min, const Gecode::IntArgs& max,
                   Gecode::IntRelType irt, int c, bool reify) {
            using namespace Gecode;
            const int n = a.size();
            // The bits select the values, the control value, and the order of assignment
            for (int bits = 0; bits < (1 << (n + 2)); bits++) {
                const int b = (bits >> n) & 1;
                const bool reverse = ((bits >> (n + 1)) & 1) != 0;
                EmptyFixture home;
                IntVarArgs x(n);
                IntArgs v(n);
                long long int sum = 0;
                for (int i = 0; i < n; i++) {
                    x[i] = Gecode::IntVar(home, IntSet(IntArgs({min[i], max[i]})));
                    v[i] = ((bits >> i) & 1) != 0 ? max[i] : min[i];
                    sum += static_cast<long long int>(a[i]) * v[i];
                }
                if (reify)
                    linear(home, a, x, irt, c, Reify(home.b));
                else
                    linear(home, a, x, irt, c);
                for (int i = 0; (i < n) && (home.status() != SS_FAILED); i++) {
                    const int j = reverse ? n - 1 - i : i;
                    rel(home, x[j], IRT_EQ, v[j]);
                }
                if (home.status() != SS_FAILED)
                    rel(home, home.b, IRT_EQ, b);
                const bool holds = ::Test::Int::Test::cmp(sum, irt, static_cast<long long int>(c));
                if ((home.status() != SS_FAILED) != (reify ? holds == (b == 1) : holds))
                    return false;
            }
            return true;
        }

    public:
        /// Create and register test
        IntParts() : Base("Int::Linear::Int::Parts") {}
        /// Perform test
        bool
        run() override {
            using namespace Gecode;
            // The first term can be 2200000000
            const IntArgs min_term({700000000, -700000000});
            const IntArgs max_term({1100000000, -400000000});
            // The sum of the first two terms can be -2300000000
            const IntArgs min_sum({-900000000, -1400000000, -1950000000});
            const IntArgs max_sum({-800000000, -1050000000, -1900000000});
            for (IntRelTypes irts; irts(); ++irts)
                for (bool reify : {false, true})
                    if (!is_correct(IntArgs({2, 1}), min_term, max_term, irts.irt(), 1000000000, reify) ||
                        !is_correct(IntArgs({-2, -1}), min_term, max_term, irts.irt(), -1000000000, reify) ||
                        !is_correct(IntArgs({1, 1, -1}), min_sum, max_sum, irts.irt(), -350000000, reify))
                        return false;
            return true;
        }
    };
    IntParts int_parts;

    /**
     * \brief %Test which linear constraints are refused as out of limits
     *
     * With m = Int::Limits::max = 2^31 - 2, coefficients that add up to
     * 2m + 8 for variables with maximum m give the largest sum
     * m(2m + 8) = 2^63 - 8. Hence, right-hand sides close to 8 decide whether
     * the constraint fits into 64 bits.
     */
    class IntLimits : public Base {
    protected:
        /// Largest integer value
        static constexpr int m = Gecode::Int::Limits::max;
        /// Whether posting for variables with domain \a min .. \a max is refused
        static bool
        is_refused(const Gecode::IntArgs& a, int min, int max, Gecode::IntRelType irt, int c, bool reify) {
            EmptyFixture home;
            Gecode::IntVarArgs x(home, a.size(), min, max);
            try {
                if (reify)
                    Gecode::linear(home, a, x, irt, c, Gecode::Reify(home.b));
                else
                    Gecode::linear(home, a, x, irt, c);
            } catch (const Gecode::Int::OutOfLimits&) {
                return true;
            }
            return false;
        }
        /// Whether posting a sum of terms with an integer variable as result is refused
        static bool
        is_refused_var(const Gecode::IntArgs& a) {
            EmptyFixture home;
            Gecode::IntVarArgs x(home, a.size(), 0, m);
            Gecode::IntVar y(home, 0, 10);
            try {
                Gecode::linear(home, a, x, Gecode::IRT_EQ, y);
            } catch (const Gecode::Int::OutOfLimits&) {
                return true;
            }
            return false;
        }

    public:
        /// Create and register test
        IntLimits() : Base("Int::Linear::Int::Limits") {}
        /// Perform test
        bool
        run() override {
            using namespace Gecode;
            const IntArgs pos({m, m - 1, 9});
            const IntArgs neg({-m, -(m - 1), -9});
            const IntArgs pos_large({m, m - 1, 10});
            const IntArgs neg_large({-m, -(m - 1), -10});
            for (bool reify : {false, true}) {
                for (IntRelType irt : {IRT_EQ, IRT_NQ, IRT_LQ}) {
                    if (is_refused(pos, 0, m, irt, -7, reify) || !is_refused(pos, 0, m, irt, -8, reify) ||
                        is_refused(neg, 0, m, irt, 6, reify) || !is_refused(neg, 0, m, irt, 8, reify))
                        return false;
                }
                for (IntRelTypes irts; irts(); ++irts) {
                    // Terms with a single sign
                    if (is_refused(pos, -m, -1, irts.irt(), 0, reify) || is_refused(neg, -m, -1, irts.irt(), 0, reify))
                        return false;
                    // The sum without the right-hand side is too large
                    if (!is_refused(pos_large, 0, m, irts.irt(), 0, reify) ||
                        !is_refused(neg_large, 0, m, irts.irt(), 0, reify))
                        return false;
                }
            }
            return is_refused_var(IntArgs({m, m, m}));
        }
    };
    IntLimits int_limits;

    /**
     * \brief %Test linear constraints over Boolean variables close to the limits
     *
     * The result variable must not contain 0 and 1, whereas the constraint
     * fixture uses the same domain for all variables.
     */
    class BoolLimits : public Base {
    public:
        /// Create and register test
        BoolLimits() : Base("Int::Linear::Bool::Limits") {}
        /// Perform test
        bool
        run() override {
            using namespace Gecode;
            // The sum of the coefficients is 2^31 + 2
            EmptyFixture scale;
            BoolVarArgs x(scale, 2, 0, 1);
            Gecode::IntVar y(scale, 10, 20);
            linear(scale, IntArgs({1073741825, 1073741825}), x, IRT_LQ, y);
            rel(scale, x, IRT_EQ, 1);
            if (scale.status() != SS_FAILED)
                return false;
            // Three unit terms remain, and the sum can reach 2^31
            EmptyFixture unit;
            BoolVarArgs z(unit, 3, 0, 1);
            z << Gecode::BoolVar(unit, 1, 1);
            Gecode::IntVar u(unit, 2147483600, 2147483646);
            linear(unit, IntArgs({1, 1, 1, 2147483645}), z, IRT_EQ, u);
            if ((unit.status() == SS_FAILED) || (u.min() != 2147483645) || (u.max() != 2147483646))
                return false;
            rel(unit, z[0], IRT_EQ, 1);
            return (unit.status() != SS_FAILED) && (u.min() == 2147483646) && z[1].zero() && z[2].zero();
        }
    };
    BoolLimits bool_limits;

    /// Help class to create and register tests
    class Create {
    public:
        /// Perform creation and registration
        Create() {
            using namespace Gecode;
            {
                IntSet d1(-2, 2);
                const int dv2[] = {-4, -1, 0, 1, 4};
                IntSet d2(dv2, 5);

                const int dv3[] = {0, 1500000000};
                IntSet d3(dv3, 2);

                IntArgs a1({0});

                for (IntRelTypes irts; irts(); ++irts) {
                    TestTags tags = irts.irt() == Gecode::IRT_EQ ? TestTags::standard() : TestTags::sweep();
                    (void)new IntInt(tags, "11", d1, a1, irts.irt(), 0);
                    (void)new IntVar("11", d1, a1, irts.irt());
                    (void)new IntInt(TestTags::sweep(), "21", d2, a1, irts.irt(), 0);
                    (void)new IntVar("21", d2, a1, irts.irt());
                    (void)new IntInt(TestTags::sweep(), "31", d3, a1, irts.irt(), 150000000);
                }
                (void)new IntInt(TestTags::sweep(), "11", d1, a1, IRT_EQ, 0, IPL_DOM);
                (void)new IntVar("11", d1, a1, IRT_EQ, IPL_DOM);
                (void)new IntInt(TestTags::sweep(), "21", d2, a1, IRT_EQ, 0, IPL_DOM);
                (void)new IntVar("21", d2, a1, IRT_EQ, IPL_DOM);

                const int av2[5] = {1, 1, 1, 1, 1};
                const int av3[5] = {1, -1, -1, 1, -1};
                const int av4[5] = {2, 3, 5, 7, 11};
                const int av5[5] = {-2, 3, -5, 7, -11};

                for (int i = 1; i <= 5; i++) {
                    IntArgs a2(i, av2);
                    IntArgs a3(i, av3);
                    IntArgs a4(i, av4);
                    IntArgs a5(i, av5);
                    for (IntRelTypes irts; irts(); ++irts) {
                        (void)new IntInt(TestTags::sweep(), "12", d1, a2, irts.irt(), 0);
                        (void)new IntInt(TestTags::sweep(), "13", d1, a3, irts.irt(), 0);
                        (void)new IntInt(TestTags::sweep(), "14", d1, a4, irts.irt(), 0);
                        (void)new IntInt(TestTags::sweep(), "15", d1, a5, irts.irt(), 0);
                        (void)new IntInt(TestTags::sweep(), "22", d2, a2, irts.irt(), 0);
                        (void)new IntInt(TestTags::sweep(), "23", d2, a3, irts.irt(), 0);
                        (void)new IntInt(TestTags::sweep(), "24", d2, a4, irts.irt(), 0);
                        (void)new IntInt(TestTags::sweep(), "25", d2, a5, irts.irt(), 0);
                        (void)new IntInt(TestTags::sweep(), "32", d3, a2, irts.irt(), 1500000000);
                        if (i < 5) {
                            (void)new IntVar("12", d1, a2, irts.irt());
                            (void)new IntVar("13", d1, a3, irts.irt());
                            (void)new IntVar("14", d1, a4, irts.irt());
                            (void)new IntVar("15", d1, a5, irts.irt());
                            (void)new IntVar("22", d2, a2, irts.irt());
                            (void)new IntVar("23", d2, a3, irts.irt());
                            (void)new IntVar("24", d2, a4, irts.irt());
                            (void)new IntVar("25", d2, a5, irts.irt());
                        }
                    }
                    (void)new IntInt(TestTags::sweep(), "12", d1, a2, IRT_EQ, 0, IPL_DOM);
                    (void)new IntInt(TestTags::sweep(), "13", d1, a3, IRT_EQ, 0, IPL_DOM);
                    (void)new IntInt(TestTags::sweep(), "14", d1, a4, IRT_EQ, 0, IPL_DOM);
                    (void)new IntInt(TestTags::sweep(), "15", d1, a5, IRT_EQ, 0, IPL_DOM);
                    (void)new IntInt(TestTags::sweep(), "22", d2, a2, IRT_EQ, 0, IPL_DOM);
                    (void)new IntInt(TestTags::sweep(), "23", d2, a3, IRT_EQ, 0, IPL_DOM);
                    (void)new IntInt(TestTags::sweep(), "24", d2, a4, IRT_EQ, 0, IPL_DOM);
                    (void)new IntInt(TestTags::sweep(), "25", d2, a5, IRT_EQ, 0, IPL_DOM);
                    if (i < 4) {
                        (void)new IntVar("12", d1, a2, IRT_EQ, IPL_DOM);
                        (void)new IntVar("13", d1, a3, IRT_EQ, IPL_DOM);
                        (void)new IntVar("14", d1, a4, IRT_EQ, IPL_DOM);
                        (void)new IntVar("15", d1, a5, IRT_EQ, IPL_DOM);
                    }
                }
            }
            {
                // Sums reach -(2^63 - 8) and 2^63 - 8
                const int m = Gecode::Int::Limits::max;
                IntSet d_llong(IntArgs({-m, -5, 0, m}));
                IntArgs a_llong({m, -(m - 1), 9});
                for (IntRelTypes irts; irts(); ++irts)
                    (void)new IntInt(TestTags::standard(), "LongLong", d_llong, a_llong, irts.irt(), -5);
                (void)new IntInt(TestTags::standard(), "LongLong", d_llong, a_llong, IRT_EQ, -5, IPL_DOM);
            }
            {
                const int av1[10] = {1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
                const int av2[10] = {-1, -1, -1, -1, -1, -1, -1, -1, -1, -1};

                for (int i = 1; i <= 10; i += 3) {
                    IntArgs a1(i, av1);
                    IntArgs a2(i, av2);
                    for (int c = 0; c <= 6; c++)
                        for (IntRelTypes irts; irts(); ++irts) {
                            (void)new BoolInt("1", a1, irts.irt(), c);
                            (void)new BoolInt("2", a2, irts.irt(), -c);
                        }
                }

                IntArgs a3({1, 2, 3, 4, 5});
                IntArgs a4({-1, -2, -3, -4, -5});
                IntArgs a5({-1, -2, 1, 2, 4});

                for (IntRelTypes irts; irts(); ++irts) {
                    for (int c = 0; c <= 16; c++) {
                        (void)new BoolInt("3", a3, irts.irt(), c);
                        (void)new BoolInt("4", a4, irts.irt(), -c);
                        (void)new BoolInt("5", a5, irts.irt(), c);
                        (void)new BoolInt("6", a5, irts.irt(), -c);
                    }
                }

                for (int i = 1; i <= 5; i += 2) {
                    IntArgs a1(i, av1);
                    IntArgs a2(i, av2);
                    for (IntRelTypes irts; irts(); ++irts) {
                        (void)new BoolVar("1::" + Test::str(i), 0, 5, a1, irts.irt());
                        (void)new BoolVar("2::" + Test::str(i), -5, 0, a2, irts.irt());
                    }
                }

                IntArgs a6({1, 2, 3, 4});
                IntArgs a7({-1, -2, -3, -4});
                IntArgs a8({-1, -2, 1, 2});
                IntArgs a9({-1, -2, 1, 2, -3, 3});

                for (IntRelTypes irts; irts(); ++irts) {
                    (void)new BoolVar(TestTags::standard(), "Empty", -2, 2, IntArgs(), irts.irt());
                    (void)new BoolVar("6", 0, 10, a6, irts.irt());
                    (void)new BoolVar("7", -10, 0, a7, irts.irt());
                    (void)new BoolVar("8", -3, 3, a8, irts.irt());
                    (void)new BoolVar("9", -3, 3, a9, irts.irt());
                }
            }
        }
    };

    Create c;
    //@}

} // namespace Test::Int::Linear

// STATISTICS: test-int
