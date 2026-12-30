/*
 *  Main authors:
 *     Patrick Pekczynski <pekczynski@ps.uni-sb.de>
 *
 *  Contributing authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Patrick Pekczynski, 2005
 *     Christian Schulte, 2007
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

/// %Tests for counting constraints (global cardinality)
namespace Test::Int::GCC {

    /**
     * \defgroup TaskTestIntGCC Counting constraints (global cardinality)
     * \ingroup TaskTestInt
     */
    //@{
    /// %Test for integer cardinality with min and max for all variables
    class IntAllMinMax : public Test {
    public:
        /// Create and register test
        IntAllMinMax(Gecode::IntPropLevel ipl)
            : Test(TestTags::sweep(), "GCC::Int::All::MinMax::" + str(ipl), 4, -1, 3, false, ipl) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int n[5];
            for (int i = 5; i--;)
                n[i] = 0;
            for (int i = x.size(); i--;)
                n[x[i] + 1]++;
            if (n[2] > 0)
                return false;
            for (int i = 5; i--;)
                if (n[i] > 2)
                    return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            IntArgs values(5);
            IntSet fixed(0, 2);
            IntSetArgs cards(5);
            for (int i = 0; i < 5; i++) {
                values[i] = i - 1;
                cards[i] = fixed;
            }
            cards[2] = IntSet(0, 0);
            count(home, x, cards, values, ipl);
        }
    };

    /// %Test for integer cardinality with min and max for all variables
    class IntAllMinMaxDef : public Test {
    public:
        /// Create and register test
        IntAllMinMaxDef(Gecode::IntPropLevel ipl)
            : Test(TestTags::sweep(), "GCC::Int::All::MinMaxDef::" + str(ipl), 4, 0, 3, false, ipl) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int n[4];
            for (int i = 4; i--;)
                n[i] = 0;
            for (int i = x.size(); i--;)
                n[x[i]]++;
            if (n[2] > 0)
                return false;
            for (int i = 4; i--;)
                if (n[i] > 2)
                    return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            IntSet fixed(0, 2);
            IntSetArgs cards(4);
            for (int i = 0; i < 4; i++) {
                cards[i] = fixed;
            }
            cards[2] = IntSet(0, 0);
            count(home, x, cards, ipl);
        }
    };

    /// %Test for integer cardinality with max cardinality for all variables
    class IntAllMax : public Test {
    public:
        /// Create and register test
        IntAllMax(Gecode::IntPropLevel ipl)
            : Test(ipl == Gecode::IPL_BND ? TestTags::standard() : TestTags::sweep(), "GCC::Int::All::Max::" + str(ipl),
                   4, 1, 2, false, ipl) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int n[2];
            for (int i = 2; i--;)
                n[i] = 0;
            for (int i = x.size(); i--;)
                n[x[i] - 1]++;
            return (n[0] == 2) && (n[1] == 2);
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            Gecode::IntArgs values({1, 2});
            Gecode::count(home, x, Gecode::IntSet(2, 2), values, ipl);
        }
    };

    /// %Test for integer cardinality with values at the integer limits
    class IntLimits : public Test {
    public:
        /// Create and register test for the values \a min to \a min + 2
        IntLimits(const std::string& s, int min, Gecode::IntPropLevel ipl)
            : Test("GCC::Int::Limits::" + s + "::" + str(ipl), 4, min, min + 2, false, ipl) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int n[3] = {0, 0, 0};
            for (int i = x.size(); i--;)
                n[x[i] - dom.min()]++;
            for (int c : n)
                if ((c < 1) || (c > 2))
                    return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            count(home, x, IntSet(1, 2), IntArgs({dom.min(), dom.min() + 1, dom.min() + 2}), ipl);
        }
    };

    /// %Test for integer cardinality for some variables
    template <bool hole>
    class IntSome : public Test {
    public:
        /// Create and register test
        IntSome(Gecode::IntPropLevel ipl)
            : Test(TestTags::sweep(), std::string("GCC::Int::Some::") + (hole ? "::Hole" : "::Full") + str(ipl), 4, 1,
                   4, false, ipl) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int n[4];
            for (int i = 4; i--;)
                n[i] = 0;
            for (int i = x.size(); i--;)
                n[x[i] - 1]++;
            return (n[0] >= 2) && (n[1] >= 2) && (n[2] <= 0) && (n[3] <= 0);
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            IntArgs values({1, 2});
            Gecode::IntSet fixed;
            if (!hole) {
                fixed = IntSet(0, 2);
            } else {
                int ish[] = {0, 2};
                fixed = IntSet(ish, 2);
            }
            Gecode::IntSetArgs cards(2);
            cards[0] = fixed;
            cards[1] = fixed;
            count(home, x, cards, values, ipl);
        }
    };

    /// %Test for integer cardinality with exactly one occurrence of a value
    class IntExactOne : public Test {
    public:
        /// Create and register test
        IntExactOne(Gecode::IntPropLevel ipl) : Test("GCC::Int::ExactOne::" + str(ipl), 3, 0, 1, false, ipl) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int zeros = 0;
            for (int i = x.size(); i--;)
                if (x[i] == 0)
                    zeros++;
            return zeros == 1;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            count(home, x, IntSetArgs({IntSet(1, 1), IntSet(0, 3)}), IntArgs({0, 1}), ipl);
        }
    };

    /// %Test for variable cardinality for all cardinality values
    class VarAll : public Test {
    protected:
        /// Number of non-cardinality variables
        static const int n = 4;

    public:
        /// Create and register test
        VarAll(Gecode::IntPropLevel ipl) : Test(TestTags::sweep(), "GCC::Var::All::" + str(ipl), 7, 0, 2, false, ipl) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            // Number of cardinality variables
            int m = x.size() - n;
            for (int i = 0; i < n; i++)
                if ((x[i] < 0) || (x[i] > 2))
                    return false;
            int* card = new int[m];
            for (int i = 0; i < m; i++) {
                card[i] = 0;
                if ((x[n + i] < 0) || (x[n + i] > 2)) {
                    delete[] card;
                    return false;
                }
            }
            for (int i = 0; i < n; i++)
                card[x[i]]++;
            for (int i = 0; i < m; i++)
                if (card[i] != x[n + i]) {
                    delete[] card;
                    return false;
                }
            delete[] card;
            return true;
        }
        /// Post constraint on \a xy
        void
        post(Gecode::Space& home, Gecode::IntVarArray& xy) override {
            using namespace Gecode;
            // Number of cardinality variables
            int m = xy.size() - n;

            IntVarArgs x(n), y(m);
            for (int i = 0; i < n; i++)
                x[i] = xy[i];
            for (int i = 0; i < m; i++)
                y[i] = xy[n + i];
            count(home, x, y, ipl);
        }
    };

    /// %Test for variable cardinality for some cardinality values
    class VarSome : public Test {
    protected:
        /// Number of non-cardinality variables
        int n;
        /// Arity beyond which to use randomized tests
        static const int random_arity = 7;

    public:
        /// Create and register test
        VarSome(const std::string& s, int n0, int min, int max, Gecode::IntPropLevel ipl)
            : Test(TestTags::sweep(), "GCC::Var::Some::" + s + "::" + str(ipl), n0 + (max - min) + 1, min, max, false,
                   ipl),
              n(n0) {
            consistency_test_level = CTL_NONE;
            if (arity > random_arity)
                test_search = false;
        }
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            // Number of cardinality variables
            int m = x.size() - n;
            int* card = new int[m];
            for (int i = 0; i < m; i++) {
                card[i] = 0;
                if ((x[n + i] < 0) || (x[n + i] > n)) {
                    delete[] card;
                    return false;
                }
            }
            for (int i = 0; i < n; i++)
                card[x[i] - dom.min()]++;
            for (int i = 0; i < m; i++)
                if (card[i] != x[n + i]) {
                    delete[] card;
                    return false;
                }
            delete[] card;
            return true;
        }
        /// Create and register initial assignment
        Assignment*
        assignment() const override {
            if (arity > random_arity)
                return new RandomAssignment(arity, dom, 4000, _rand);
            return new CpltAssignment(arity, dom);
        }
        /// Post constraint on \a xy
        void
        post(Gecode::Space& home, Gecode::IntVarArray& xy) override {
            using namespace Gecode;
            // Number of cardinality variables
            int m = xy.size() - n;
            IntVarArgs x(n), y(m);
            for (int i = 0; i < n; i++)
                x[i] = xy[i];
            for (int i = 0; i < m; i++)
                y[i] = xy[n + i];
            IntArgs values(m);
            for (int i = m; i--;)
                values[i] = i + dom.min();
            count(home, x, y, values, ipl);
        }
    };

    /// Values counted by the cardinality variables
    enum class CountedValues {
        Implicit, ///< The values 0, 1, ...
        Repeated, ///< The value 1 for every cardinality variable
    };

    /// %Test count over no variables, where every cardinality variable is zero
    class EmptyCard : public Test {
    protected:
        /// Values to count
        CountedValues values;

    public:
        /// Create and register test
        EmptyCard(CountedValues values0, Gecode::IntPropLevel ipl)
            : Test(std::string("GCC::Empty::Card::") + (values0 == CountedValues::Repeated ? "Repeated::" : "") +
                       str(ipl),
                   2, -1, 1, false, ipl),
              values(values0) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            return (x[0] == 0) && (x[1] == 0);
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            IntVarArgs none;
            if (values == CountedValues::Repeated)
                count(home, none, x, IntArgs({1, 1}), ipl);
            else
                count(home, none, x, ipl);
        }
    };

    /// The count overloads that take cardinalities but no values
    enum class NoValues {
        Var,       ///< Cardinality variables for values 0, 1, ...
        VarValues, ///< Cardinality variables for explicit values
        Set,       ///< Cardinality sets for values 0, 1, ...
        SetValues, ///< Cardinality sets for explicit values
        SetConst,  ///< One cardinality set for explicit values
    };

    /// %Test count without values, where no variable can take a value
    class EmptyValues : public Test {
    protected:
        /// Overload to post
        NoValues overload;

    public:
        /// Create and register test
        EmptyValues(const std::string& s, NoValues overload0)
            : Test("GCC::Empty::Values::" + s, 1, 0, 2), overload(overload0) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment&) const override {
            return false;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            IntVarArgs c;
            IntSetArgs cs;
            IntArgs v;
            switch (overload) {
            case NoValues::Var:
                count(home, x, c);
                break;
            case NoValues::VarValues:
                count(home, x, c, v);
                break;
            case NoValues::Set:
                count(home, x, cs);
                break;
            case NoValues::SetValues:
                count(home, x, cs, v);
                break;
            case NoValues::SetConst:
                count(home, x, IntSet(0, 1), v);
                break;
            }
        }
    };

    /// %Test the count overloads that have no variables at all
    class Empty : public Base {
    private:
        /// Space without variables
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
        Empty() : Base("Int::GCC::Empty") {}
        bool
        run() override {
            using namespace Gecode;
            IntVarArgs x;
            IntVarArgs c;
            IntSetArgs cs;
            IntArgs v;
            Fixture var, var_v, var_val, var_bnd, var_dom, set, set_v, set_c;
            count(var, x, c);
            count(var_v, x, c, v);
            count(var_val, x, c, v, IPL_VAL);
            count(var_bnd, x, c, v, IPL_BND);
            count(var_dom, x, c, v, IPL_DOM);
            count(set, x, cs);
            count(set_v, x, cs, v);
            count(set_c, x, IntSet(0, 1), v);
            bool empty_solved = (var.status() == SS_SOLVED) && (var_v.status() == SS_SOLVED) &&
                                (var_val.status() == SS_SOLVED) && (var_bnd.status() == SS_SOLVED) &&
                                (var_dom.status() == SS_SOLVED) && (set.status() == SS_SOLVED) &&
                                (set_v.status() == SS_SOLVED) && (set_c.status() == SS_SOLVED);

            // Without variables, every value occurs zero times
            Fixture card_zero, card_one, card_hole;
            count(card_zero, x, IntSetArgs({IntSet({0, 2})}), IntArgs({1}));
            count(card_one, x, IntSetArgs({IntSet(1, 2)}), IntArgs({1}));
            count(card_hole, x, IntSet({1, 3}), IntArgs({1}));
            bool card_counted = (card_zero.status() == SS_SOLVED) && (card_one.status() == SS_FAILED) &&
                                (card_hole.status() == SS_FAILED);
            return empty_solved && card_counted;
        }
    };

    Empty empty;

    EmptyValues empty_values_var("Var", NoValues::Var);
    EmptyValues empty_values_var_values("VarValues", NoValues::VarValues);
    EmptyValues empty_values_set("Set", NoValues::Set);
    EmptyValues empty_values_set_values("SetValues", NoValues::SetValues);
    EmptyValues empty_values_set_const("SetConst", NoValues::SetConst);

    /// Help class to create and register tests
    class Create {
    public:
        /// Perform creation and registration
        Create() {
            for (IntPropLevels ipls; ipls(); ++ipls) {
                (void)new IntAllMinMax(ipls.ipl());
                (void)new IntAllMinMaxDef(ipls.ipl());
                (void)new IntAllMax(ipls.ipl());
                (void)new IntLimits("Min", Gecode::Int::Limits::min, ipls.ipl());
                (void)new IntLimits("Max", Gecode::Int::Limits::max - 2, ipls.ipl());
                (void)new IntSome<false>(ipls.ipl());
                (void)new IntSome<true>(ipls.ipl());
                (void)new IntExactOne(ipls.ipl());
                (void)new VarAll(ipls.ipl());
                (void)new VarSome("Small", 2, -1, 3, ipls.ipl());
                (void)new VarSome("Large", 3, -1, 4, ipls.ipl());
                (void)new EmptyCard(CountedValues::Implicit, ipls.ipl());
                (void)new EmptyCard(CountedValues::Repeated, ipls.ipl());
            }
        }
    };

    Create c;
    //@}

} // namespace Test::Int::GCC

// STATISTICS: test-int
