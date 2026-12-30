/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2009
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

/// %Tests for unary scheduling constraints

namespace Test::Int::Unary {

    /**
     * \defgroup TaskTestIntUnary Unary scheduling constraints
     * \ingroup TaskTestInt
     */
    //@{
    /// %Test for unary constraint
    class ManFixPUnary : public Test {
    protected:
        /// The processing times
        Gecode::IntArgs p;
        /// Get a reasonable maximal start time
        static int
        st(const Gecode::IntArgs& p) {
            int t = 0;
            for (int i = p.size(); i--;)
                t += p[i];
            return t;
        }

    public:
        /// Create and register test
        ManFixPUnary(TestTags tags, const Gecode::IntArgs& p0, int o, Gecode::IntPropLevel ipl0)
            : Test(tags, "Unary::Man::Fix::" + str(o) + "::" + str(p0) + "::" + str(ipl0), p0.size(), o, o + st(p0),
                   false, ipl0),
              p(p0) {
            test_search = false;
            consistency_test_level = CTL_NONE;
        }
        /// Create and register initial assignment
        Assignment*
        assignment() const override {
            return new RandomAssignment(arity, dom, 500, _rand);
        }
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            for (int i = 0; i < x.size(); i++)
                for (int j = i + 1; j < x.size(); j++)
                    if ((x[i] + p[i] > x[j]) && (x[j] + p[j] > x[i]))
                        return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            Gecode::unary(home, x, p, ipl);
        }
    };

    /// %Test for unary constraint with optional tasks
    class OptFixPUnary : public Test {
    protected:
        /// The processing times
        Gecode::IntArgs p;
        /// Threshold for taking a task as optional
        int l;
        /// Get a reasonable maximal start time
        static int
        st(const Gecode::IntArgs& p) {
            int t = 0;
            for (int i = p.size(); i--;)
                t += p[i];
            return t;
        }

    public:
        /// Create and register test
        OptFixPUnary(TestTags tags, const Gecode::IntArgs& p0, int o, Gecode::IntPropLevel ipl0)
            : Test(tags, "Unary::Opt::Fix::" + str(o) + "::" + str(p0) + "::" + str(ipl0), 2 * p0.size(), o, o + st(p0),
                   false, ipl0),
              p(p0), l(o + st(p) / 2) {
            test_search = false;
            consistency_test_level = CTL_NONE;
        }
        /// Create and register initial assignment
        Assignment*
        assignment() const override {
            return new RandomAssignment(arity, dom, 500, _rand);
        }
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int n = x.size() / 2;
            for (int i = 0; i < n; i++)
                if (x[n + i] > l)
                    for (int j = i + 1; j < n; j++)
                        if (x[n + j] > l)
                            if ((x[i] + p[i] > x[j]) && (x[j] + p[j] > x[i]))
                                return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            int n = x.size() / 2;
            Gecode::IntVarArgs s(n);
            Gecode::BoolVarArgs m(n);
            for (int i = 0; i < n; i++) {
                s[i] = x[i];
                m[i] = Gecode::expr(home, (x[n + i] > l));
            }
            Gecode::unary(home, s, p, m, ipl);
        }
    };

    /// %Test for unary constraint
    class ManFlexUnary : public Test {
    protected:
        /// Minimum processing time
        int _min_p;
        /// Maximum processing time
        int _max_p;
        /// Offset for start times
        int off;

    public:
        /// Create and register test
        ManFlexUnary(TestTags tags, int n, int min_p, int max_p, int o, Gecode::IntPropLevel ipl0)
            : Test(tags,
                   "Unary::Man::Flex::" + str(o) + "::" + str(n) + "::" + str(min_p) + "::" + str(max_p) +
                       "::" + str(ipl0),
                   2 * n, 0, n * max_p, false, ipl0),
              _min_p(min_p), _max_p(max_p), off(o) {
            test_search = false;
            test_fixpoint = false;
            consistency_test_level = CTL_NONE;
        }
        /// Create and register initial assignment
        Assignment*
        assignment() const override {
            return new RandomMixAssignment(arity / 2, dom, arity / 2, Gecode::IntSet(_min_p, _max_p), 500, _rand);
        }
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int n = x.size() / 2;
            for (int i = 0; i < n; i++)
                for (int j = i + 1; j < n; j++)
                    if ((x[i] + x[n + i] > x[j]) && (x[j] + x[n + j] > x[i]))
                        return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            Gecode::IntVarArgs s(x.size() / 2);
            Gecode::IntVarArgs px(x.slice(x.size() / 2));
            Gecode::IntVarArgs e(home, x.size() / 2, Gecode::Int::Limits::min, Gecode::Int::Limits::max);
            for (int i = s.size(); i--;) {
                s[i] = expr(home, off + x[i]);
                rel(home, s[i] + px[i] == e[i]);
                rel(home, _min_p <= px[i]);
                rel(home, _max_p >= px[i]);
            }
            Gecode::unary(home, s, px, e, ipl);
        }
    };

    /// %Test for unary constraint with optional tasks
    class OptFlexUnary : public Test {
    protected:
        /// Minimum processing time
        int _min_p;
        /// Maximum processing time
        int _max_p;
        /// Offset for start times
        int off;
        /// Threshold for taking a task as optional
        int l;
        /// Get a reasonable maximal start time
        static int
        st(const Gecode::IntArgs& p) {
            int t = 0;
            for (int i = p.size(); i--;)
                t += p[i];
            return t;
        }

    public:
        /// Create and register test
        OptFlexUnary(TestTags tags, int n, int min_p, int max_p, int o, Gecode::IntPropLevel ipl0)
            : Test(tags,
                   "Unary::Opt::Flex::" + str(o) + "::" + str(n) + "::" + str(min_p) + "::" + str(max_p) +
                       "::" + str(ipl0),
                   3 * n, 0, n * max_p, false, ipl0),
              _min_p(min_p), _max_p(max_p), off(o), l(n * max_p / 2) {
            test_search = false;
            test_fixpoint = false;
            consistency_test_level = CTL_NONE;
        }
        /// Create and register initial assignment
        Assignment*
        assignment() const override {
            return new RandomMixAssignment(2 * (arity / 3), dom, arity / 3, Gecode::IntSet(_min_p, _max_p), 500, _rand);
        }
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int n = x.size() / 3;
            for (int i = 0; i < n; i++)
                if (x[n + i] > l)
                    for (int j = i + 1; j < n; j++)
                        if (x[n + j] > l)
                            if ((x[i] + x[2 * n + i] > x[j]) && (x[j] + x[2 * n + j] > x[i]))
                                return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            int n = x.size() / 3;

            Gecode::IntVarArgs s(n);
            Gecode::IntVarArgs px(n);
            Gecode::IntVarArgs e(home, n, Gecode::Int::Limits::min, Gecode::Int::Limits::max);
            for (int i = n; i--;) {
                s[i] = expr(home, off + x[i]);
                px[i] = x[2 * n + i];
                rel(home, s[i] + px[i] == e[i]);
                rel(home, _min_p <= px[i]);
                rel(home, _max_p >= px[i]);
            }
            Gecode::BoolVarArgs m(n);
            for (int i = 0; i < n; i++)
                m[i] = Gecode::expr(home, (x[n + i] > l));
            Gecode::unary(home, s, px, e, m, ipl);
        }
    };

    /// Space with three tasks whose total duration exceeds the integer limits
    class LongTasks : public Gecode::Space {
    public:
        /// Start times
        Gecode::IntVarArray s;
        /// Post unary on three tasks of length 10^9 that must end by 2*10^9
        explicit LongTasks(Gecode::IntPropLevel ipl) : s(*this, 3, 0, 1000000000) {
            Gecode::unary(*this, s, Gecode::IntArgs({1000000000, 1000000000, 1000000000}), ipl);
        }
        /// Constructor for cloning \a home
        LongTasks(LongTasks& home) : Gecode::Space(home) {
            s.update(*this, home.s);
        }
        /// Copy during cloning
        Gecode::Space*
        copy() override {
            return new LongTasks(*this);
        }
    };

    /// %Test that overload detection sums durations without overflow
    class LongTaskOverload : public Base {
    public:
        /// Create and register test
        LongTaskOverload() : Base("Int::Unary::LongTaskOverload") {}
        /// Run test
        bool
        run() override {
            for (Gecode::IntPropLevel ipl : {Gecode::IPL_BASIC, Gecode::IPL_ADVANCED}) {
                LongTasks home(ipl);
                if (home.status() != Gecode::SS_FAILED)
                    return false;
            }
            return true;
        }
    };

    LongTaskOverload long_task_overload;

    /// Space with a mandatory task and an optional task that must overlap it
    class OverlappingTasks : public Gecode::Space {
    public:
        /// Whether the optional task runs
        Gecode::BoolVar m;
        /// Start the mandatory task at \a start, and post the optional task first if \a optional_first
        OverlappingTasks(int start, bool optional_first) : m(*this, 0, 1) {
            using namespace Gecode;
            // The optional task runs from 1 to 4 for both start times
            const IntVar s(*this, 0, 1);
            const IntVar t(*this, start, start);
            const BoolVar one(*this, 1, 1);
            if (optional_first)
                unary(*this, IntVarArgs({s, t}), IntArgs({4, 1}), BoolVarArgs({m, one}), IPL_BASIC);
            else
                unary(*this, IntVarArgs({t, s}), IntArgs({1, 4}), BoolVarArgs({one, m}), IPL_BASIC);
        }
        /// Constructor for cloning \a home
        OverlappingTasks(OverlappingTasks& home) : Gecode::Space(home) {
            m.update(*this, home.m);
        }
        /// Copy during cloning
        Gecode::Space*
        copy() override {
            return new OverlappingTasks(*this);
        }
    };

    /// %Test that an optional task is excluded if its required part overlaps that of a mandatory task
    class OptionalOverlap : public Base {
    public:
        /// Create and register test
        OptionalOverlap() : Base("Int::Unary::OptionalOverlap") {}
        /// Run test
        bool
        run() override {
            for (int start : {1, 2, 3})
                for (bool optional_first : {false, true}) {
                    OverlappingTasks home(start, optional_first);
                    if ((home.status() == Gecode::SS_FAILED) || !home.m.zero())
                        return false;
                }
            return true;
        }
    };

    OptionalOverlap optional_overlap;

    /**
     * \brief Space with a task that cannot be last and an optional task
     *
     * Mandatory tasks a, b and c have durations 3, 4 and 5 and start times in
     * [3,15], [8,15] and [7,15]; optional task d has duration 3 and start time
     * in [3,15]. As b and c cannot both end before 16, a must precede one of
     * them and start by 12. Tasks a and d have equal latest completion times
     * and are posted in either order.
     */
    class TiedTasks : public Gecode::Space {
    public:
        /// Start times of a, b, c and d
        Gecode::IntVarArray s;
        /// Post the tasks with d before a if \a d_first
        explicit TiedTasks(bool d_first) : s(*this, 4, 0, 15) {
            using namespace Gecode;
            rel(*this, s[0], IRT_GQ, 3);
            rel(*this, s[1], IRT_GQ, 8);
            rel(*this, s[2], IRT_GQ, 7);
            rel(*this, s[3], IRT_GQ, 3);
            BoolVar d(*this, 0, 1);
            BoolVar one(*this, 1, 1);
            if (d_first)
                unary(*this, IntVarArgs({s[3], s[0], s[1], s[2]}), IntArgs({3, 3, 4, 5}),
                      BoolVarArgs({d, one, one, one}), IPL_ADVANCED);
            else
                unary(*this, IntVarArgs({s[0], s[3], s[1], s[2]}), IntArgs({3, 3, 4, 5}),
                      BoolVarArgs({one, d, one, one}), IPL_ADVANCED);
        }
        /// Constructor for cloning \a home
        TiedTasks(TiedTasks& home) : Gecode::Space(home) {
            s.update(*this, home.s);
        }
        /// Copy during cloning
        Gecode::Space*
        copy() override {
            return new TiedTasks(*this);
        }
    };

    /// %Test that not-last pruning does not depend on the order of tied tasks
    class TiedNotLast : public Base {
    public:
        /// Create and register test
        TiedNotLast() : Base("Int::Unary::TiedNotLast") {}
        /// Run test
        bool
        run() override {
            for (bool d_first : {false, true}) {
                TiedTasks home(d_first);
                if ((home.status() == Gecode::SS_FAILED) || (home.s[0].max() != 12))
                    return false;
            }
            return true;
        }
    };

    TiedNotLast tied_not_last;

    /// Space with a task fixed at [2,4) and a unit task with start in [0,5]
    class RequiredPartStart : public Gecode::Space {
    public:
        /// Start times
        Gecode::IntVarArray s;
        /// Post unary under basic propagation
        RequiredPartStart() : s(*this, 2, 0, 5) {
            Gecode::rel(*this, s[0], Gecode::IRT_EQ, 2);
            Gecode::unary(*this, s, Gecode::IntArgs({2, 1}), Gecode::IPL_BASIC);
        }
        /// Constructor for cloning \a home
        RequiredPartStart(RequiredPartStart& home) : Gecode::Space(home) {
            s.update(*this, home.s);
        }
        /// Copy during cloning
        Gecode::Space*
        copy() override {
            return new RequiredPartStart(*this);
        }
    };

    /// %Test that timetabling prunes a task where a required part starts
    class TimetablingRequiredPartStart : public Base {
    public:
        /// Create and register test
        TimetablingRequiredPartStart() : Base("Int::Unary::TimetablingRequiredPartStart") {}
        /// Run test
        bool
        run() override {
            RequiredPartStart home;
            return (home.status() != Gecode::SS_FAILED) && !home.s[1].in(2) && !home.s[1].in(3);
        }
    };

    TimetablingRequiredPartStart timetabling_required_part_start;

    /// Fixed-end tasks must accept exactly the non-overlapping schedules,
    /// including a task starting where a fixed-end task ends
    class ManFixEUnary : public Test {
    public:
        /// Create and register test
        ManFixEUnary(Gecode::IntPropLevel ipl0)
            : Test(std::string("Unary::Man::FixE::") + str(ipl0), 3, Gecode::IntSet({0, 9, 10, 19, 20, 29}), false,
                   ipl0) {
            test_fixpoint = false;
            consistency_test_level = CTL_NONE;
        }
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            for (int i = 0; i < 3; i++)
                if (x[i] >= 10 * (i + 1))
                    return false;
            for (int i = 0; i < 3; i++)
                for (int j = i + 1; j < 3; j++)
                    if ((x[i] < 10 * (j + 1)) && (x[j] < 10 * (i + 1)))
                        return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            Gecode::IntArgs ends({10, 20, 30});
            Gecode::TaskTypeArgs types(3);
            for (int i = 0; i < 3; i++) {
                Gecode::dom(home, x[i], 0, ends[i] - 1);
                types[i] = Gecode::TT_FIXED_END;
            }
            Gecode::unary(home, types, x, ends, ipl);
        }
    };

    ManFixEUnary man_fix_e_unary_basic(Gecode::IPL_BASIC);
    ManFixEUnary man_fix_e_unary_advanced(Gecode::IPL_ADVANCED);

    /// Help class to create and register tests
    class Create {
    public:
        /// Perform creation and registration
        Create() {
            using namespace Gecode;
            IntArgs p1({2, 2, 2, 2});
            IntArgs p10({2, 2, 0, 2, 2});
            IntArgs p2({4, 3, 3, 5});
            IntArgs p20({4, 0, 3, 3, 0, 5});
            IntArgs p3({4, 2, 9, 3, 7, 5});
            IntArgs p30({4, 0, 2, 9, 3, 7, 5, 0});

            for (IntPropBasicAdvanced ipba; ipba(); ++ipba) {
                TestTags representative = ipba.ipl() == Gecode::IPL_ADVANCED ? TestTags::standard() : TestTags::sweep();
                (void)new ManFixPUnary(TestTags::sweep(), p1, 0, ipba.ipl());
                (void)new ManFixPUnary(TestTags::sweep(), p1, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p1, 0, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p1, Gecode::Int::Limits::min, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 4, 0, 2, 0, ipba.ipl());
                (void)new ManFlexUnary(representative, 4, 0, 2, Gecode::Int::Limits::min, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 4, 1, 3, 0, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 4, 1, 3, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 4, 0, 2, 0, ipba.ipl());
                (void)new OptFlexUnary(representative, 4, 0, 2, Gecode::Int::Limits::min, ipba.ipl());

                (void)new ManFixPUnary(TestTags::sweep(), p10, 0, ipba.ipl());
                (void)new ManFixPUnary(representative, p10, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p10, 0, ipba.ipl());
                (void)new OptFixPUnary(representative, p10, Gecode::Int::Limits::min, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 5, 0, 2, 0, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 5, 0, 2, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 5, 0, 2, 0, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 5, 0, 2, Gecode::Int::Limits::min, ipba.ipl());

                (void)new ManFixPUnary(TestTags::sweep(), p2, 0, ipba.ipl());
                (void)new ManFixPUnary(TestTags::sweep(), p2, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p2, 0, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p2, Gecode::Int::Limits::min, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 4, 3, 5, 0, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 4, 3, 5, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 4, 3, 5, 0, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 4, 3, 5, Gecode::Int::Limits::min, ipba.ipl());

                (void)new ManFixPUnary(TestTags::sweep(), p20, 0, ipba.ipl());
                (void)new ManFixPUnary(TestTags::sweep(), p20, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p20, 0, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p20, Gecode::Int::Limits::min, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 6, 0, 5, 0, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 6, 0, 5, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 6, 0, 5, 0, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 6, 0, 5, Gecode::Int::Limits::min, ipba.ipl());

                (void)new ManFixPUnary(TestTags::sweep(), p3, 0, ipba.ipl());
                (void)new ManFixPUnary(TestTags::sweep(), p3, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p3, 0, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p3, Gecode::Int::Limits::min, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 6, 2, 7, 0, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 6, 2, 7, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 6, 2, 7, 0, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 6, 2, 7, Gecode::Int::Limits::min, ipba.ipl());

                (void)new ManFixPUnary(TestTags::sweep(), p30, 0, ipba.ipl());
                (void)new ManFixPUnary(TestTags::sweep(), p30, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p30, 0, ipba.ipl());
                (void)new OptFixPUnary(TestTags::sweep(), p30, Gecode::Int::Limits::min, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 8, 0, 9, 0, ipba.ipl());
                (void)new ManFlexUnary(TestTags::sweep(), 8, 0, 9, Gecode::Int::Limits::min, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 8, 0, 9, 0, ipba.ipl());
                (void)new OptFlexUnary(TestTags::sweep(), 8, 0, 9, Gecode::Int::Limits::min, ipba.ipl());
            }
        }
    };

    Create c;
    //@}

} // namespace Test::Int::Unary

// STATISTICS: test-int
