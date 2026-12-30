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

#include <memory>
#include <vector>

/// Tests for cumulative scheduling constraints
namespace Test::Int::Cumulative {

    /**
     * \defgroup TaskTestIntCumulative Cumulative scheduling constraints
     * \ingroup TaskTestInt
     */
    //@{
    /// Test for cumulative constraint with mandatory tasks
    class ManFixPCumulative : public Test {
    protected:
        /// Capacity of resource
        int c;
        /// The processing times
        Gecode::IntArgs p;
        /// The resource usage
        Gecode::IntArgs u;
        /// Get a reasonable maximal start time
        static int
        st(int c, const Gecode::IntArgs& p, const Gecode::IntArgs& u) {
            double e = 0;
            for (int i = p.size(); i--;)
                e += static_cast<double>(p[i]) * u[i];
            return e / std::max(1, std::abs(c));
        }
        /// Offset
        int o;

    public:
        /// Create and register test
        ManFixPCumulative(int c0, const Gecode::IntArgs& p0, const Gecode::IntArgs& u0, int o0,
                          Gecode::IntPropLevel ipl0)
            : Test(((u0.size() == 1) && (u0[0] == 0)) || ((o0 == 0) && (c0 == 4)) ? TestTags::check()
                                                                                  : TestTags(TestTags::sweep()),
                   "Cumulative::Man::Fix::" + str(o0) + "::" + str(c0) + "::" + str(p0) + "::" + str(u0) +
                       "::" + str(ipl0),
                   (c0 >= 0) ? p0.size() : p0.size() + 1, 0, st(c0, p0, u0), false, ipl0),
              c(c0), p(p0), u(u0), o(o0) {
            test_search = false;
            test_fixpoint = false;
            consistency_test_level = CTL_NONE;
        }
        /// Create and register initial assignment
        Assignment*
        assignment() const override {
            return new RandomAssignment(arity, dom, 500, _rand);
        }
        /// Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int cmax = (c >= 0) ? c : x[x.size() - 1];
            int n = (c >= 0) ? x.size() : x.size() - 1;

            if (c < 0 && x[n] > -c)
                return false;

            // Compute maximal time
            int t = 0;
            for (int i = 0; i < n; i++)
                t = std::max(t, x[i] + std::max(1, p[i]));
            // Compute resource usage (including at start times)
            std::vector<int> used(t, 0);
            for (int i = 0; i < n; i++)
                for (int t = 0; t < p[i]; t++)
                    used[x[i] + t] += u[i];
            // Check resource usage
            for (int i = 0; i < t; i++)
                if (used[i] > cmax) {
                    return false;
                }
            // Compute resource usage (only internal)
            for (int i = 0; i < t; i++)
                used[i] = 0;
            for (int i = 0; i < n; i++) {
                for (int t = 1; t < p[i]; t++) {
                    used[x[i] + t] += u[i];
                }
            }
            // Check resource usage at start times
            for (int i = 0; i < n; i++)
                if (used[x[i]] + u[i] > cmax) {
                    return false;
                }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            int n = (c >= 0) ? x.size() : x.size() - 1;
            Gecode::IntVarArgs xx;
            if (o == 0) {
                xx = x.slice(0, 1, n);
            } else {
                xx = Gecode::IntVarArgs(n);
                for (int i = n; i--;)
                    xx[i] = Gecode::expr(home, x[i] + o, Gecode::IPL_DOM);
            }
            if (c >= 0) {
                Gecode::cumulative(home, c, xx, p, u, ipl);
            } else {
                Gecode::rel(home, x[n] <= -c);
                Gecode::cumulative(home, x[n], xx, p, u, ipl);
            }
        }
    };

    /// Test for cumulative constraint with optional tasks
    class OptFixPCumulative : public Test {
    protected:
        /// Capacity of resource
        int c;
        /// The processing times
        Gecode::IntArgs p;
        /// The resource usage
        Gecode::IntArgs u;
        /// Limit for optional tasks
        int l;
        /// Offset
        int o;
        /// Get a reasonable maximal start time
        static int
        st(int c, const Gecode::IntArgs& p, const Gecode::IntArgs& u) {
            double e = 0;
            for (int i = p.size(); i--;)
                e += static_cast<double>(p[i]) * u[i];
            return e / std::max(1, std::abs(c));
        }

    public:
        /// Create and register test
        OptFixPCumulative(int c0, const Gecode::IntArgs& p0, const Gecode::IntArgs& u0, int o0,
                          Gecode::IntPropLevel ipl0)
            : Test((u0.size() == 1) && (u0[0] == 0)                 ? TestTags::check()
                   : (o0 == Gecode::Int::Limits::min) && (c0 == -1) ? TestTags(TestTags::standard())
                                                                    : TestTags(TestTags::sweep()),
                   "Cumulative::Opt::Fix::" + str(o0) + "::" + str(c0) + "::" + str(p0) + "::" + str(u0) +
                       "::" + str(ipl0),
                   (c0 >= 0) ? 2 * p0.size() : 2 * p0.size() + 1, 0, st(c0, p0, u0), false, ipl0),
              c(c0), p(p0), u(u0), l(st(c, p, u) / 2), o(o0) {
            test_search = false;
            test_fixpoint = false;
            consistency_test_level = CTL_NONE;
        }
        /// Create and register initial assignment
        Assignment*
        assignment() const override {
            return new RandomAssignment(arity, dom, 500, _rand);
        }
        /// Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int nn = (c >= 0) ? x.size() : x.size() - 1;
            int cmax = (c >= 0) ? c : x[nn];

            if (c < 0 && x[nn] > -c)
                return false;

            int n = nn / 2;
            // Compute maximal time
            int t = 0;
            for (int i = 0; i < n; i++)
                t = std::max(t, x[i] + std::max(1, p[i]));
            // Compute resource usage (including at start times)
            std::vector<int> used(t, 0);
            for (int i = 0; i < n; i++)
                if (x[n + i] > l)
                    for (int t = 0; t < p[i]; t++)
                        used[x[i] + t] += u[i];
            // Check resource usage
            for (int i = 0; i < t; i++) {
                if (used[i] > cmax) {
                    return false;
                }
            }
            // Compute resource usage (only internal)
            for (int i = 0; i < t; i++)
                used[i] = 0;
            for (int i = 0; i < n; i++)
                if (x[n + i] > l) {
                    for (int t = 1; t < p[i]; t++)
                        used[x[i] + t] += u[i];
                }
            // Check resource usage at start times
            for (int i = 0; i < n; i++)
                if (x[n + i] > l)
                    if (used[x[i]] + u[i] > cmax) {
                        return false;
                    }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            int nn = (c >= 0) ? x.size() : x.size() - 1;
            int n = nn / 2;
            Gecode::IntVarArgs s(n);
            Gecode::BoolVarArgs m(n);

            for (int i = 0; i < n; i++) {
                s[i] = (c >= 0) ? x[i] : Gecode::expr(home, x[i] + o, Gecode::IPL_DOM);
                m[i] = Gecode::expr(home, x[n + i] > l);
            }

            if (c >= 0) {
                Gecode::cumulative(home, c, s, p, u, m, ipl);
            } else {
                Gecode::rel(home, x[nn] <= -c);
                Gecode::cumulative(home, x[nn], s, p, u, m, ipl);
            }
        }
    };

    /// Test for cumulative constraint with flexible mandatory tasks
    class ManFlexCumulative : public Test {
    protected:
        /// Capacity of resource
        int c;
        /// Minimum processing time
        int _min_p;
        /// Maximum processing time
        int _max_p;
        /// The resource usage
        Gecode::IntArgs u;
        /// Get a reasonable maximal start time
        static int
        st(int c, int max_p, const Gecode::IntArgs& u) {
            double e = 0;
            for (int i = u.size(); i--;)
                e += static_cast<double>(max_p) * u[i];
            return e / std::max(1, std::abs(c));
        }
        /// Offset
        int o;

    public:
        /// Create and register test
        ManFlexCumulative(int c0, int min_p, int max_p, const Gecode::IntArgs& u0, int o0, Gecode::IntPropLevel ipl0)
            : Test((u0.size() == 1) && (u0[0] == 0) ? TestTags::check() : TestTags::sweep(),
                   "Cumulative::Man::Flex::" + str(o0) + "::" + str(c0) + "::" + str(min_p) + "::" + str(max_p) +
                       "::" + str(u0) + "::" + str(ipl0),
                   (c0 >= 0) ? 2 * u0.size() : 2 * u0.size() + 1, 0, std::max(max_p, st(c0, max_p, u0)), false, ipl0),
              c(c0), _min_p(min_p), _max_p(max_p), u(u0), o(o0) {
            test_search = false;
            test_fixpoint = false;
            consistency_test_level = CTL_NONE;
        }
        /// Create and register initial assignment
        Assignment*
        assignment() const override {
            return new RandomMixAssignment((c >= 0) ? arity / 2 : arity / 2 + 1, dom, arity / 2,
                                           Gecode::IntSet(_min_p, _max_p), 500, _rand);
        }
        /// Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int nn = (c >= 0) ? x.size() : x.size() - 1;
            int n = nn / 2;
            int cmax = (c >= 0) ? c : x[n];
            int pstart = (c >= 0) ? n : n + 1;

            if (c < 0 && cmax > -c)
                return false;

            // Compute maximal time
            int t = 0;
            for (int i = 0; i < n; i++) {
                t = std::max(t, x[i] + std::max(1, x[pstart + i]));
            }
            // Compute resource usage (including at start times)
            std::vector<int> used(t, 0);
            for (int i = 0; i < n; i++)
                for (int t = 0; t < x[pstart + i]; t++)
                    used[x[i] + t] += u[i];
            // Check resource usage
            for (int i = 0; i < t; i++)
                if (used[i] > cmax) {
                    return false;
                }
            // Compute resource usage (only internal)
            for (int i = 0; i < t; i++)
                used[i] = 0;
            for (int i = 0; i < n; i++) {
                for (int t = 1; t < x[pstart + i]; t++)
                    used[x[i] + t] += u[i];
            }
            // Check resource usage at start times
            for (int i = 0; i < n; i++)
                if (used[x[i]] + u[i] > cmax) {
                    return false;
                }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            int nn = (c >= 0) ? x.size() : x.size() - 1;
            int n = nn / 2;
            int pstart = (c >= 0) ? n : n + 1;
            Gecode::IntVarArgs s(n);
            Gecode::IntVarArgs px(x.slice(pstart, 1, n));
            Gecode::IntVarArgs e(home, n, Gecode::Int::Limits::min, Gecode::Int::Limits::max);
            for (int i = s.size(); i--;) {
                s[i] = expr(home, o + x[i], Gecode::IPL_DOM);
                rel(home, s[i] + px[i] == e[i]);
                rel(home, _min_p <= px[i]);
                rel(home, _max_p >= px[i]);
            }
            if (c >= 0) {
                Gecode::cumulative(home, c, s, px, e, u, ipl);
            } else {
                rel(home, x[n] <= -c);
                Gecode::cumulative(home, x[n], s, px, e, u, ipl);
            }
        }
    };

    /// Test for cumulative constraint with optional flexible tasks
    class OptFlexCumulative : public Test {
    protected:
        /// Capacity of resource
        int c;
        /// Minimum processing time
        int _min_p;
        /// Maximum processing time
        int _max_p;
        /// The resource usage
        Gecode::IntArgs u;
        /// Limit for optional tasks
        int l;
        /// Offset
        int o;
        /// Get a reasonable maximal start time
        static int
        st(int c, int max_p, const Gecode::IntArgs& u) {
            double e = 0;
            for (int i = u.size(); i--;)
                e += static_cast<double>(max_p) * u[i];
            return e / std::max(1, std::abs(c));
        }

    public:
        /// Create and register test
        OptFlexCumulative(int c0, int min_p, int max_p, const Gecode::IntArgs& u0, int o0, Gecode::IntPropLevel ipl0)
            : Test((u0.size() == 1) && (u0[0] == 0) ? TestTags::check()
                   : (o0 == Gecode::Int::Limits::min) && (c0 == 4) && (min_p == 0) && (max_p == 2)
                       ? TestTags(TestTags::standard())
                       : TestTags(TestTags::sweep()),
                   "Cumulative::Opt::Flex::" + str(o0) + "::" + str(c0) + "::" + str(min_p) + "::" + str(max_p) +
                       "::" + str(u0) + "::" + str(ipl0),
                   (c0 >= 0) ? 3 * u0.size() : 3 * u0.size() + 1, 0, std::max(max_p, st(c0, max_p, u0)), false, ipl0),
              c(c0), _min_p(min_p), _max_p(max_p), u(u0), l(std::max(max_p, st(c0, max_p, u0)) / 2), o(o0) {
            test_search = false;
            test_fixpoint = false;
            consistency_test_level = CTL_NONE;
        }
        /// Create and register initial assignment
        Assignment*
        assignment() const override {
            return new RandomMixAssignment((c >= 0) ? 2 * (arity / 3) : 2 * (arity / 3) + 1, dom, arity / 3,
                                           Gecode::IntSet(_min_p, _max_p), 500, _rand);
        }
        /// Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int nn = (c >= 0) ? x.size() : x.size() - 1;
            int n = nn / 3;
            int cmax = (c >= 0) ? c : x[2 * n];
            int pstart = (c >= 0) ? 2 * n : 2 * n + 1;

            if (c < 0 && cmax > -c)
                return false;

            // Compute maximal time
            int t = 0;
            for (int i = 0; i < n; i++)
                t = std::max(t, x[i] + std::max(1, x[pstart + i]));
            // Compute resource usage (including at start times)
            std::vector<int> used(t, 0);
            for (int i = 0; i < n; i++)
                if (x[n + i] > l)
                    for (int t = 0; t < x[pstart + i]; t++)
                        used[x[i] + t] += u[i];
            // Check resource usage
            for (int i = 0; i < t; i++)
                if (used[i] > cmax) {
                    return false;
                }
            // Compute resource usage (only internal)
            for (int i = 0; i < t; i++)
                used[i] = 0;
            for (int i = 0; i < n; i++)
                if (x[n + i] > l)
                    for (int t = 1; t < x[pstart + i]; t++)
                        used[x[i] + t] += u[i];
            // Check resource usage at start times
            for (int i = 0; i < n; i++)
                if (x[n + i] > l && used[x[i]] + u[i] > cmax) {
                    return false;
                }
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            int nn = (c >= 0) ? x.size() : x.size() - 1;
            int n = nn / 3;
            int pstart = (c >= 0) ? 2 * n : 2 * n + 1;

            Gecode::IntVarArgs s(n);
            Gecode::IntVarArgs px(n);
            Gecode::IntVarArgs e(home, n, Gecode::Int::Limits::min, Gecode::Int::Limits::max);
            for (int i = n; i--;) {
                s[i] = expr(home, o + x[i]);
                px[i] = x[pstart + i];
                rel(home, s[i] + px[i] == e[i]);
                rel(home, _min_p <= px[i]);
                rel(home, _max_p >= px[i]);
            }
            Gecode::BoolVarArgs m(n);
            for (int i = 0; i < n; i++)
                m[i] = Gecode::expr(home, (x[n + i] > l));
            if (c >= 0) {
                Gecode::cumulative(home, c, s, px, e, u, m, ipl);
            } else {
                Gecode::rel(home, x[2 * n] <= -c);
                Gecode::cumulative(home, x[2 * n], s, px, e, u, m, ipl);
            }
        }
    };

    /// Fixed-end tasks must accept exactly the capacity-feasible schedules,
    /// including a task starting where a fixed-end task ends
    class ManFixECumulative : public Test {
    public:
        ManFixECumulative(Gecode::IntPropLevel ipl0)
            : Test(std::string("Cumulative::Man::FixE::") + str(ipl0), 4,
                   Gecode::IntSet({0, 9, 10, 19, 20, 29, 30, 39}), false, ipl0) {
            test_fixpoint = false;
            consistency_test_level = CTL_NONE;
        }
        bool
        solution(const Assignment& x) const override {
            for (int i = 0; i < 4; i++)
                if (x[i] >= 10 * (i + 1))
                    return false;
            for (int t = 0; t < 40; t++) {
                int used = 0;
                for (int i = 0; i < 4; i++)
                    if ((x[i] <= t) && (t < 10 * (i + 1)))
                        used += 2;
                if (used > 4)
                    return false;
            }
            return true;
        }
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            Gecode::IntArgs ends({10, 20, 30, 40});
            Gecode::TaskTypeArgs types(4);
            for (int i = 0; i < 4; i++) {
                Gecode::dom(home, x[i], 0, ends[i] - 1);
                types[i] = Gecode::TT_FIXED_END;
            }
            Gecode::cumulative(home, 4, types, x, ends, Gecode::IntArgs({2, 2, 2, 2}), ipl);
        }
    };
    ManFixECumulative man_fix_e_cumulative_basic(Gecode::IPL_BASIC);
    ManFixECumulative man_fix_e_cumulative_advanced(Gecode::IPL_ADVANCED);

    /// A single task with usage at most half the capacity always fits
    class SingleTaskCumulative : public Test {
    private:
        /// Whether to post with task types
        bool typed;

    public:
        /// Create and register test
        SingleTaskCumulative(bool typed0)
            : Test(std::string("Cumulative::SingleTask::") + (typed0 ? "Typed" : "Untyped"), 1, 0, 2, false),
              typed(typed0) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment&) const override {
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            if (typed)
                Gecode::cumulative(home, 2, Gecode::TaskTypeArgs({Gecode::TT_FIXED_PROCESSING}), x,
                                   Gecode::IntArgs({2}), Gecode::IntArgs({1}), ipl);
            else
                Gecode::cumulative(home, 2, x, Gecode::IntArgs({2}), Gecode::IntArgs({1}), ipl);
        }
    };
    SingleTaskCumulative single_task_cumulative(false);
    SingleTaskCumulative single_task_cumulative_typed(true);

    /**
     * \brief Check overload detection before search, including capacity
     * wakeups
     *
     * Timetabling at basic propagation detects the overload, as it prunes
     * tasks at the times where required parts start. Advanced propagation
     * runs no timetabling; the knapsack-augmented check detects it.
     */
    class KnapsackAugmentedOverload : public Test::Base {
    private:
        class Fixture : public Gecode::Space {
        public:
            Gecode::IntVarArray starts;
            Fixture(Gecode::IntPropLevel level) : starts(*this, 5, 0, 6) {
                starts[0] = Gecode::IntVar(*this, 1, 4);
                starts[1] = Gecode::IntVar(*this, 0, 6);
                starts[2] = Gecode::IntVar(*this, 2, 6);
                starts[3] = Gecode::IntVar(*this, 0, 0);
                starts[4] = Gecode::IntVar(*this, 0, 1);
                Gecode::cumulative(*this, 3, starts, Gecode::IntArgs({3, 1, 1, 2, 4}), Gecode::IntArgs({3, 3, 1, 2, 1}),
                                   level);
            }
            Fixture(Fixture& fixture) : Gecode::Space(fixture) {
                starts.update(*this, fixture.starts);
            }
            Gecode::Space*
            copy() override {
                return new Fixture(*this);
            }
        };

        class VariableCapacityFixture : public Gecode::Space {
        public:
            Gecode::IntVarArray starts;
            Gecode::IntVar capacity;
            VariableCapacityFixture() : starts(*this, 5, 0, 6), capacity(*this, 3, 4) {
                starts[0] = Gecode::IntVar(*this, 1, 4);
                starts[1] = Gecode::IntVar(*this, 0, 6);
                starts[2] = Gecode::IntVar(*this, 2, 6);
                starts[3] = Gecode::IntVar(*this, 0, 0);
                starts[4] = Gecode::IntVar(*this, 0, 1);
                Gecode::cumulative(*this, capacity, starts, Gecode::IntArgs({3, 1, 1, 2, 4}),
                                   Gecode::IntArgs({3, 3, 1, 2, 1}), Gecode::IPL_ADVANCED);
            }
            VariableCapacityFixture(VariableCapacityFixture& fixture) : Gecode::Space(fixture) {
                starts.update(*this, fixture.starts);
                capacity.update(*this, fixture.capacity);
            }
            Gecode::Space*
            copy() override {
                return new VariableCapacityFixture(*this);
            }
        };

        static bool
        variable_capacity_rechecks() {
            VariableCapacityFixture root;
            if (root.status() == Gecode::SS_FAILED)
                return false;
            std::unique_ptr<VariableCapacityFixture> clone(root.clone());
            Gecode::rel(*clone, clone->capacity, Gecode::IRT_EQ, 3);
            return clone->status() == Gecode::SS_FAILED;
        }

        static bool
        optional_subset() {
            class OptionalSubsetFixture : public Gecode::Space {
            public:
                OptionalSubsetFixture(Gecode::IntPropLevel level) {
                    const int n = 69;
                    Gecode::IntVarArgs starts(n);
                    Gecode::BoolVarArgs mandatory(n);
                    Gecode::IntArgs processing(n);
                    Gecode::IntArgs demand(n);
                    for (int i = 0; i < n; i++) {
                        starts[i] = Gecode::IntVar(*this, 2 * i, 2 * i);
                        mandatory[i] = Gecode::BoolVar(*this, i < 5 ? 1 : 0, 1);
                        processing[i] = 1;
                        demand[i] = 2 + (i & 1);
                    }
                    const int earliest[] = {1, 0, 2, 0, 0};
                    const int latest[] = {4, 6, 6, 0, 1};
                    const int durations[] = {3, 1, 1, 2, 4};
                    const int demands[] = {3, 3, 1, 2, 1};
                    for (int i = 0; i < 5; i++) {
                        starts[i] = Gecode::IntVar(*this, earliest[i], latest[i]);
                        processing[i] = durations[i];
                        demand[i] = demands[i];
                    }
                    Gecode::cumulative(*this, 3, starts, processing, demand, mandatory, level);
                }
                // NOLINTNEXTLINE(modernize-use-equals-default)
                OptionalSubsetFixture(OptionalSubsetFixture& fixture) : Gecode::Space(fixture) {}
                Gecode::Space*
                copy() override {
                    return new OptionalSubsetFixture(*this);
                }
            };

            OptionalSubsetFixture basic(Gecode::IPL_BASIC);
            OptionalSubsetFixture advanced(Gecode::IPL_ADVANCED);
            return (basic.status() == Gecode::SS_FAILED) && (advanced.status() == Gecode::SS_FAILED);
        }

    public:
        KnapsackAugmentedOverload() : Test::Base("Cumulative::KnapsackAugmentedOverload") {}

        bool
        run() override {
            Fixture basic(Gecode::IPL_BASIC);
            Fixture advanced(Gecode::IPL_ADVANCED);
            return (basic.status() == Gecode::SS_FAILED) && (advanced.status() == Gecode::SS_FAILED) &&
                   variable_capacity_rechecks() && optional_subset();
        }
    };

    KnapsackAugmentedOverload knapsack_augmented_overload;

    /// Space with a mandatory task and an optional task that overlap but do not fit together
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
            const IntArgs u({2, 2});
            if (optional_first)
                cumulative(*this, 3, IntVarArgs({s, t}), IntArgs({4, 1}), u, BoolVarArgs({m, one}), IPL_BASIC);
            else
                cumulative(*this, 3, IntVarArgs({t, s}), IntArgs({1, 4}), u, BoolVarArgs({one, m}), IPL_BASIC);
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

    /// %Test that an optional task is excluded if its required part does not fit
    class OptionalOverlap : public Base {
    public:
        /// Create and register test
        OptionalOverlap() : Base("Int::Cumulative::OptionalOverlap") {}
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

    /// Help class to create and register tests
    class Create {
    public:
        /// Perform creation and registration
        Create() {
            using namespace Gecode;
            IntArgs p1({1, 1, 1, 1});
            IntArgs p2({2, 2, 2, 2});
            IntArgs p3({4, 3, 3, 5});
            IntArgs p4({4, 0, 3, 5});
            IntArgs p5({1, 1, 1});

            IntArgs u1({1, 1, 1, 1});
            IntArgs u2({2, 2, 2, 2});
            IntArgs u3({2, 3, 4, 5});
            IntArgs u4({2, 3, 0, 5});
            IntArgs u5({1, 3, 2});

            for (IntPropBasicAdvanced ipba; ipba(); ++ipba) {
                // Tasks with no resource usage leave an empty task array.
                for (int c : {4, -1}) {
                    (void)new ManFixPCumulative(c, IntArgs{1}, IntArgs{0}, 0, ipba.ipl());
                    (void)new OptFixPCumulative(c, IntArgs{1}, IntArgs{0}, 0, ipba.ipl());
                    (void)new ManFlexCumulative(c, 0, 2, IntArgs{0}, 0, ipba.ipl());
                    (void)new OptFlexCumulative(c, 0, 2, IntArgs{0}, 0, ipba.ipl());
                }
                // Regression test: check correct detection of disjunctive case
                (void)new ManFixPCumulative(3, p5, u5, 0, ipba.ipl());

                for (int c = -7; c < 8; c++) {
                    int off = 0;
                    for (int coff = 0; coff < 2; coff++) {
                        (void)new ManFixPCumulative(c, p1, u1, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p1, u2, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p1, u3, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p1, u4, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p2, u1, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p2, u2, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p2, u3, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p2, u4, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p3, u1, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p3, u2, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p3, u3, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p3, u4, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p4, u1, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p4, u2, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p4, u3, off, ipba.ipl());
                        (void)new ManFixPCumulative(c, p4, u4, off, ipba.ipl());

                        (void)new ManFlexCumulative(c, 0, 1, u1, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 0, 1, u2, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 0, 1, u3, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 0, 1, u4, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 0, 2, u1, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 0, 2, u2, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 0, 2, u3, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 0, 2, u4, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 3, 5, u1, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 3, 5, u2, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 3, 5, u3, off, ipba.ipl());
                        (void)new ManFlexCumulative(c, 3, 5, u4, off, ipba.ipl());

                        (void)new OptFixPCumulative(c, p1, u1, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p1, u2, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p1, u3, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p1, u4, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p2, u1, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p2, u2, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p2, u3, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p2, u4, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p3, u1, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p3, u2, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p3, u3, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p3, u4, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p4, u1, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p4, u2, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p4, u3, off, ipba.ipl());
                        (void)new OptFixPCumulative(c, p4, u4, off, ipba.ipl());

                        (void)new OptFlexCumulative(c, 0, 1, u1, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 0, 1, u2, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 0, 1, u3, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 0, 1, u4, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 0, 2, u1, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 0, 2, u2, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 0, 2, u3, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 0, 2, u4, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 3, 5, u1, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 3, 5, u2, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 3, 5, u3, off, ipba.ipl());
                        (void)new OptFlexCumulative(c, 3, 5, u4, off, ipba.ipl());

                        off = Gecode::Int::Limits::min;
                    }
                }
            }
        }
    };

    Create c;
    //@}

} // namespace Test::Int::Cumulative
// STATISTICS: test-int
