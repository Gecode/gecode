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

#include <algorithm>
#include <utility>
#include <vector>

/// %Tests for basic setup
namespace Test::Int::Basic {

    /**
     * \defgroup TaskTestIntBasic Basic setup
     * \ingroup TaskTestInt
     */
    //@{

    /// %Test whether testing infrastructure for integer variables works
    class Basic : public Test {
    public:
        /// Initialize test
        Basic(int n) : Test("Basic::A", 3, -n, n, true) {}
        /// Initialize test
        Basic(Gecode::IntArgs& i) : Test("Basic::B", 3, Gecode::IntSet(i), true) {}
        /// Check whether \a x is a solution
        bool
        solution(const Assignment&) const override {
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space&, Gecode::IntVarArray&) override {}
        /// Post reified constraint on \a x for \a r
        void
        post(Gecode::Space& home, Gecode::IntVarArray&, Gecode::Reify r) override {
            if (r.mode() != Gecode::RM_IMP)
                Gecode::rel(home, r.var(), Gecode::IRT_EQ, 1);
        }
    };

    Gecode::IntArgs i({1, 2, 3, 4});
    Basic b1(3);
    Basic b2(i);

    /// Space used to check sparse-domain queries and cloning
    class SparseSpace : public Gecode::Space {
    public:
        Gecode::IntVar x;
        SparseSpace(const Gecode::IntSet& d) : x(*this, d) {}
        SparseSpace(SparseSpace& s) : Gecode::Space(s) {
            x.update(*this, s.x);
        }
        Gecode::Space*
        copy() override {
            return new SparseSpace(*this);
        }
    };

    /// %Test that an empty domain throws VariableEmptyDomain
    class EmptyDomain : public Test::Base {
    public:
        EmptyDomain() : Test::Base("Int::Basic::EmptyDomain") {}
        bool
        run() override {
            SparseSpace s(Gecode::IntSet(0, 0));
            for (int k = 0; k < 2; ++k)
                try {
                    if (k == 0) {
                        Gecode::IntVar x(s, 5, 4);
                    } else {
                        Gecode::IntVar x(s, Gecode::IntSet::empty);
                    }
                    return false;
                } catch (Gecode::Int::VariableEmptyDomain&) {
                    // Expected
                }
            return true;
        }
    } empty_domain;

    /// %Test regret and median queries near the integer limits
    class SparseQueries : public Test::Base {
    public:
        SparseQueries() : Test::Base("Int::Basic::SparseQueries") {}
        bool
        run() override {
            const int limits[2][2] = {{Gecode::Int::Limits::min, Gecode::Int::Limits::min},
                                      {Gecode::Int::Limits::max, Gecode::Int::Limits::max}};
            SparseSpace extremes(Gecode::IntSet(limits, 2));
            const unsigned int limit_gap = static_cast<unsigned int>(Gecode::Int::Limits::max) -
                                           static_cast<unsigned int>(Gecode::Int::Limits::min);
            if ((extremes.status() == Gecode::SS_FAILED) || (extremes.x.regret_min() != limit_gap) ||
                (extremes.x.regret_max() != limit_gap))
                return false;

            const int wide[3][2] = {{-1000000000, -1000000000}, {0, 1}, {1000000000, 1000000000}};
            SparseSpace wide_gap(Gecode::IntSet(wide, 3));
            if ((wide_gap.status() == Gecode::SS_FAILED) || (wide_gap.x.regret_min() != 1000000000U) ||
                (wide_gap.x.regret_max() != 999999999U))
                return false;

            SparseSpace positive(Gecode::IntSet(Gecode::Int::Limits::max - 4, Gecode::Int::Limits::max));
            SparseSpace negative(Gecode::IntSet(Gecode::Int::Limits::min, Gecode::Int::Limits::min + 4));
            SparseSpace spanning(Gecode::IntSet(Gecode::Int::Limits::min, Gecode::Int::Limits::max));
            SparseSpace negative_even(Gecode::IntSet(-5, -2));
            SparseSpace negative_odd(Gecode::IntSet(-5, -1));
            return (positive.x.med() == Gecode::Int::Limits::max - 2) &&
                   (negative.x.med() == Gecode::Int::Limits::min + 2) && (spanning.x.med() == 0) &&
                   (negative_even.x.med() == -4) && (negative_odd.x.med() == -3) && positive.x.in(positive.x.med()) &&
                   negative.x.in(negative.x.med()) && spanning.x.in(spanning.x.med()) &&
                   negative_even.x.in(negative_even.x.med()) && negative_odd.x.in(negative_odd.x.med());
        }
    };

    SparseQueries sparse_queries;

    namespace {
        /// Test whether the ranges of \a x are the \a n ranges \a expected
        bool
        matches_ranges(const Gecode::IntVar& x, const int expected[][2], int n) {
            int j = 0;
            for (Gecode::IntVarRanges i(x); i(); ++i, ++j)
                if ((j >= n) || (i.min() != expected[j][0]) || (i.max() != expected[j][1]))
                    return false;
            return j == n;
        }
    } // namespace

    /// %Test scalar exclusion events in bounds mode
    class ScalarNq : public Test::Base {
    public:
        ScalarNq() : Test::Base("Int::Basic::ScalarNq") {}
        bool
        run() override {
            using namespace Gecode::Int;
            const struct {
                int lo, hi, v;
                Gecode::ModEvent event;
            } cases[] = {{0, 4, -1, ME_INT_NONE},
                         {0, 4, 0, ME_INT_BND},
                         {0, 4, 2, ME_INT_DOM},
                         {0, 1, 1, ME_INT_VAL},
                         {0, 0, 0, ME_INT_FAILED}};
            for (const auto& c : cases) {
                SparseSpace s(Gecode::IntSet(c.lo, c.hi));
                IntView x(s.x);
                const Gecode::ModEvent me = x.nq(s, c.v);
                const unsigned int size = static_cast<unsigned int>(c.hi - c.lo + 1) - ((me == ME_INT_NONE) ? 0U : 1U);
                if ((me != c.event) || ((me != ME_INT_FAILED) && (s.x.in(c.v) || (s.x.size() != size))))
                    return false;
            }
            return true;
        }
    };

    ScalarNq scalar_nq;

    /// Observe the delta delivered for an integer variable update
    class DeltaObserver : public Gecode::Propagator {
    private:
        class A : public Gecode::Advisor {
        public:
            A(Gecode::Space& home, Gecode::Propagator& p, Gecode::Council<A>& c) : Gecode::Advisor(home, p, c) {}
            A(Gecode::Space& home, A& a) : Gecode::Advisor(home, a) {}
        };
        Gecode::Int::IntView x;
        Gecode::Council<A> c;
        bool advised0;
        bool any0;
        int min0;
        int max0;

        DeltaObserver(Gecode::Home home, Gecode::Int::IntView x0)
            : Gecode::Propagator(home), x(x0), c(home), advised0(false), any0(false), min0(0), max0(0) {
            A* a = new (home) A(home, *this, c);
            x.subscribe(home, *a);
        }
        DeltaObserver(Gecode::Space& home, DeltaObserver& p)
            : Gecode::Propagator(home, p), advised0(p.advised0), any0(p.any0), min0(p.min0), max0(p.max0) {
            x.update(home, p.x);
            c.update(home, p.c);
        }

    public:
        static DeltaObserver*
        post(Gecode::Home home, Gecode::Int::IntView x) {
            return new (home) DeltaObserver(home, x);
        }
        bool
        advised() const {
            return advised0;
        }
        bool
        any() const {
            return any0;
        }
        int
        min() const {
            return min0;
        }
        int
        max() const {
            return max0;
        }
        Gecode::Actor*
        copy(Gecode::Space& home) override {
            return new (home) DeltaObserver(home, *this);
        }
        Gecode::PropCost
        cost(const Gecode::Space&, const Gecode::ModEventDelta&) const override {
            return Gecode::PropCost::unary(Gecode::PropCost::LO);
        }
        void
        reschedule(Gecode::Space&) override {}
        Gecode::ExecStatus
        propagate(Gecode::Space&, const Gecode::ModEventDelta&) override {
            return Gecode::ES_FIX;
        }
        Gecode::ExecStatus
        advise(Gecode::Space&, Gecode::Advisor&, const Gecode::Delta& d) override {
            advised0 = true;
            any0 = x.any(d);
            if (!any0) {
                min0 = x.min(d);
                max0 = x.max(d);
            }
            return Gecode::ES_FIX;
        }
        size_t
        dispose(Gecode::Space& home) override {
            for (Gecode::Advisors<A> as(c); as(); ++as)
                x.cancel(home, as.advisor());
            c.dispose(home);
            (void)Gecode::Propagator::dispose(home);
            return sizeof(*this);
        }
    };

    /// %Test sparse scalar bound restrictions and their deltas
    class ScalarBounds : public Test::Base {
    public:
        ScalarBounds() : Test::Base("Int::Basic::ScalarBounds") {}
        bool
        run() override {
            using namespace Gecode::Int;
            // Successful bounds tells must report the exact removed interval.
            for (int base : {Limits::min, -5, Limits::max - 4})
                for (bool lower : {false, true})
                    for (bool wide : {false, true}) {
                        SparseSpace s(Gecode::IntSet(base, base + 4));
                        IntView x(s.x);
                        DeltaObserver* o = DeltaObserver::post(s, x);
                        const int bound = base + 2;
                        const Gecode::ModEvent me =
                            lower ? (wide ? x.gq(s, static_cast<long long int>(bound)) : x.gq(s, bound))
                                  : (wide ? x.lq(s, static_cast<long long int>(bound)) : x.lq(s, bound));
                        if ((me != ME_INT_BND) || !o->advised() || o->any() ||
                            (o->min() != (lower ? base : base + 3)) || (o->max() != (lower ? base + 1 : base + 4)) ||
                            (s.x.min() != (lower ? bound : base)) || (s.x.max() != (lower ? base + 4 : bound)) ||
                            (s.x.size() != 3))
                            return false;
                        o = DeltaObserver::post(s, x);
                        const Gecode::ModEvent assigned = lower ? x.gq(s, base + 4) : x.lq(s, base);
                        if ((assigned != ME_INT_VAL) || !o->advised() || o->any() ||
                            (o->min() != (lower ? base + 2 : base + 1)) ||
                            (o->max() != (lower ? base + 3 : base + 2)) || !s.x.assigned() ||
                            (s.x.val() != (lower ? base + 4 : base)))
                            return false;
                    }
            const struct {
                int values[5];
                int n;
                int base;
                int bound;
                int expected[3][2];
                int nr;
                unsigned int size;
                Gecode::ModEvent event;
            } cases[] = {{{0, 4, 8}, 3, 0, 6, {{0, 0}, {4, 4}}, 2, 2, ME_INT_BND},
                         {{0, 4, 8}, 3, 0, 4, {{0, 0}, {4, 4}}, 2, 2, ME_INT_BND},
                         {{0, 4, 8}, 3, 0, 2, {{0, 0}}, 1, 1, ME_INT_VAL},
                         {{0, 4, 8}, 3, 0, 0, {{0, 0}}, 1, 1, ME_INT_VAL},
                         {{0, 4, 8}, 3, 0, 8, {{0, 0}, {4, 4}, {8, 8}}, 3, 3, ME_INT_NONE},
                         {{0, 4, 8}, 3, 0, 9, {{0, 0}, {4, 4}, {8, 8}}, 3, 3, ME_INT_NONE},
                         {{0, 4, 8}, 3, 0, -1, {}, 0, 0, ME_INT_FAILED},
                         {{0, 1, 4, 7, 8}, 5, 0, 2, {{0, 1}}, 1, 2, ME_INT_BND},
                         {{0, 31, 63}, 3, -32, 40, {{0, 0}, {31, 31}}, 2, 2, ME_INT_BND},
                         {{0, 4, 8}, 3, Limits::min, 6, {{0, 0}, {4, 4}}, 2, 2, ME_INT_BND},
                         {{0, 4, 8}, 3, Limits::max - 8, 6, {{0, 0}, {4, 4}}, 2, 2, ME_INT_BND}};
            // Reflect each upper-bound case to exercise the lower-bound path.
            for (const auto& t : cases)
                for (int lower = 0; lower < 2; lower++)
                    for (int wide = 0; wide < 2; wide++) {
                        const int top = t.values[t.n - 1];
                        int values[5];
                        for (int i = 0; i < t.n; i++)
                            values[i] = t.base + (lower ? top - t.values[t.n - 1 - i] : t.values[i]);
                        SparseSpace s(Gecode::IntSet(values, t.n));
                        IntView x(s.x);
                        DeltaObserver* o = DeltaObserver::post(s, x);
                        const int bound = t.base + (lower ? top - t.bound : t.bound);
                        const Gecode::ModEvent me =
                            lower ? (wide ? x.gq(s, static_cast<long long int>(bound)) : x.gq(s, bound))
                                  : (wide ? x.lq(s, static_cast<long long int>(bound)) : x.lq(s, bound));
                        if (me != t.event)
                            return false;
                        if ((me == ME_INT_NONE) || (me == ME_INT_FAILED)) {
                            if (o->advised())
                                return false;
                            if (me == ME_INT_FAILED)
                                continue;
                        }
                        int expected[3][2];
                        for (int i = 0; i < t.nr; i++) {
                            expected[i][0] = t.base + (lower ? top - t.expected[t.nr - 1 - i][1] : t.expected[i][0]);
                            expected[i][1] = t.base + (lower ? top - t.expected[t.nr - 1 - i][0] : t.expected[i][1]);
                        }
                        if ((s.x.size() != t.size) || !matches_ranges(s.x, expected, t.nr))
                            return false;
                        if ((me != ME_INT_NONE) && (!o->advised() || o->any() ||
                                                    (o->min() != (lower ? values[0] : expected[t.nr - 1][1] + 1)) ||
                                                    (o->max() != (lower ? expected[0][0] - 1 : values[t.n - 1]))))
                            return false;
                    }
            // Removing the isolated first value must preserve exact nq deltas,
            // including the independent singleton minus_v adapter.
            for (int base : {-128, -1, 0, 63})
                for (bool adapter : {false, true}) {
                    const int input[] = {base, base + 65, base + 67};
                    SparseSpace s(Gecode::IntSet(input, 3));
                    IntView x(s.x);
                    DeltaObserver* o = DeltaObserver::post(s, x);
                    Gecode::Iter::Values::Singleton i(base);
                    const Gecode::ModEvent me = adapter ? x.minus_v(s, i, false) : x.nq(s, base);
                    const int expected[][2] = {{base + 65, base + 65}, {base + 67, base + 67}};
                    if ((me != ME_INT_BND) || !matches_ranges(s.x, expected, 2) || !o->advised() || o->any() ||
                        (o->min() != base) || (o->max() != base))
                        return false;
                }
            {
                const int near_limits[][2] = {{Gecode::Int::Limits::min, Gecode::Int::Limits::min + 2},
                                              {Gecode::Int::Limits::max - 2, Gecode::Int::Limits::max}};
                SparseSpace s(Gecode::IntSet(near_limits, 2));
                Gecode::Int::IntView x(s.x);
                if ((x.gq(s, Gecode::Int::Limits::max - 1) != Gecode::Int::ME_INT_BND) || (s.x.size() != 2) ||
                    (x.lq(s, Gecode::Int::Limits::max - 1) != Gecode::Int::ME_INT_VAL) ||
                    (s.x.val() != Gecode::Int::Limits::max - 1))
                    return false;
            }
            {
                const int wide_endpoint[][2] = {{Gecode::Int::Limits::min, 3}, {10, 10}};
                SparseSpace s(Gecode::IntSet(wide_endpoint, 2));
                Gecode::Int::IntView x(s.x);
                if ((x.gq(s, 2) != Gecode::Int::ME_INT_BND) || (s.x.min() != 2) || (s.x.max() != 10) ||
                    (s.x.size() != 3))
                    return false;
                const int expected[][2] = {{2, 3}, {10, 10}};
                if (!matches_ranges(s.x, expected, 2))
                    return false;
            }
            return true;
        }
    };

    ScalarBounds scalar_bounds;

    /// %Test how far value tells read their input, and small value subtractions
    class IteratorTellDelta : public Test::Base {
    private:
        /// Values \a v to \a last except \a gap, \a dup twice, counting increments
        struct CountingValues {
            int v;
            int last;
            int dup;
            int gap;
            bool repeated;
            int* steps;
            bool
            operator()() const {
                return v <= last;
            }
            int
            val() const {
                return v;
            }
            void
            operator++() {
                ++*steps;
                if ((v == dup) && !repeated)
                    repeated = true;
                else
                    v += (v + 1 == gap) ? 2 : 1;
            }
        };

    public:
        IteratorTellDelta() : Test::Base("Int::Basic::IteratorTellDelta") {}
        bool
        run() override {
            {
                // The step bound checks that a run of values is not read beyond
                // the domain maximum
                SparseSpace s(Gecode::IntSet(0, 200));
                Gecode::Int::IntView x(s.x);
                int steps = 0;
                CountingValues i{199, 1000000, 200, 0, false, &steps};
                if ((x.minus_v(s, i, false) != Gecode::Int::ME_INT_BND) || (s.x.max() != 198) || (steps > 4))
                    return false;
            }
            {
                // The same for a later run
                SparseSpace s(Gecode::IntSet(0, 200));
                Gecode::Int::IntView x(s.x);
                int steps = 0;
                CountingValues i{0, 1000000, -1, 1, false, &steps};
                if ((x.minus_v(s, i, false) != Gecode::Int::ME_INT_VAL) || (s.x.val() != 1) || (steps > 300))
                    return false;
            }
            {
                // The same for an intersection
                const int wide[][2] = {{0, 100}, {150, 300}};
                SparseSpace s(Gecode::IntSet(wide, 2));
                Gecode::Int::IntView x(s.x);
                int steps = 0;
                CountingValues i{0, 1000000, -1, -1, false, &steps};
                if ((x.inter_v(s, i, false) != Gecode::Int::ME_INT_NONE) || (steps > 400))
                    return false;
            }
            // Small subtractions with duplicate and irrelevant values
            struct {
                int domain[2][2];
                int nd;
                int removed[5];
                int n;
                Gecode::ModEvent event;
                unsigned int size;
            } cases[] = {{{{0, 0}, {2, 4}}, 2, {-2, -2, 1, 1, 9}, 5, Gecode::Int::ME_INT_NONE, 4},
                         {{{0, 4}}, 1, {-1, 0, 0, 9}, 4, Gecode::Int::ME_INT_BND, 4},
                         {{{0, 6}}, 1, {2, 4}, 2, Gecode::Int::ME_INT_DOM, 5},
                         {{{1, 2}}, 1, {1}, 1, Gecode::Int::ME_INT_VAL, 1},
                         {{{1, 1}}, 1, {1}, 1, Gecode::Int::ME_INT_FAILED, 0}};
            for (auto& c : cases) {
                SparseSpace s(Gecode::IntSet(c.domain, c.nd));
                Gecode::Int::IntView x(s.x);
                Gecode::Iter::Values::Array i(c.removed, c.n);
                const Gecode::ModEvent me = x.minus_v(s, i, false);
                if (me != c.event)
                    return false;
                if (me == Gecode::Int::ME_INT_FAILED)
                    continue;
                if (s.x.size() != c.size)
                    return false;
                for (int j = 0; j < c.n; ++j)
                    if (s.x.in(c.removed[j]))
                        return false;
            }
            return true;
        }
    };

    IteratorTellDelta iterator_tell_delta;

    /// %Test iterator tells for ordering, aliasing, and depends safety
    class IteratorTellOrdering : public Test::Base {
    private:
        // Copies share the cursor, so the adapters cannot restart this input.
        struct ObservedRanges {
            const Gecode::IntVar& owner;
            const int (*r)[2];
            int n;
            int& next;
            bool& unchanged;
            int old_min, old_max;
            unsigned int old_size;
            const int (*old_ranges)[2] = nullptr;
            int old_count = 0;
            // Only a dependent iterator may read the owner during the tell
            bool observe = true;
            void
            check() const {
                if (!observe)
                    return;
                unchanged = unchanged && (owner.min() == old_min) && (owner.max() == old_max) &&
                            (owner.size() == old_size) &&
                            (old_ranges ? matches_ranges(owner, old_ranges, old_count) : owner.range());
            }
            bool
            operator()() const {
                check();
                return next < n;
            }
            int
            min() const {
                check();
                return r[next][0];
            }
            int
            max() const {
                check();
                return r[next][1];
            }
            unsigned int
            width() const {
                return static_cast<unsigned int>(max() - min() + 1);
            }
            void
            operator++() {
                check();
                ++next;
                check();
            }
        };

        static bool
        stopping_tells() {
            using namespace Gecode::Int;
            // Mode 0: small sparse, Mode 1: bounds, Mode 2: wide sparse (span > 128)
            for (int mode = 0; mode < 3; ++mode) {
                const int step = mode == 2 ? 80 : 2;
                const int top = 2 * step;
                const int old[][2] = {{0, 0}, {step, step}, {top, top}};
                const int bounds[][2] = {{0, top}};
                const int (*domain)[2] = mode == 1 ? bounds : old;
                const int count = mode == 1 ? 1 : 3;
                const unsigned int old_size = mode == 1 ? top + 1 : 3;
                struct Input {
                    int n;
                    int r[3][2];
                };
                const Input inputs[] = {
                    {2, {{0, top}, {200, 210}}},             // endpoint tie
                    {2, {{-2, top + 1}, {200, 210}}},        // strictly covering
                    {3, {{-5, -2}, {0, top}, {200, 210}}},   // irrelevant prefix
                    {3, {{-5, -2}, {200, 210}, {220, 230}}}, // prefix and suffix only
                    {2, {{step, top}, {200, 210}}},          // partial overlap, endpoint tie
                    {2, {{0, step}, {200, 210}}},            // advance to irrelevant suffix
                    {2, {{step, step}, {200, 210}}},         // assignment / interior removal
                    {2, {{1, 1}, {200, 210}}},               // hole only for fragmented owners
                    {1, {{0, 0}}},                           // scalar subtraction shortcut
                    {1, {{top, top}}},                       // scalar upper-bound shortcut
                    {1, {{200, 210}}},                       // wholly irrelevant
                    {0, {}}                                  // empty
                };
                for (bool depends : {true, false})
                    for (int op = 0; op < 2; ++op)
                        for (const Input& input : inputs) {
                            SparseSpace s(Gecode::IntSet(domain, count));
                            IntView x(s.x);
                            DeltaObserver* o = DeltaObserver::post(s, x);
                            const int n = input.n;
                            int next = 0;
                            bool unchanged = true;
                            ObservedRanges i{s.x, input.r,  n,      next,  unchanged, 0,
                                             top, old_size, domain, count, depends};
                            int expected[161][2], ne = 0;
                            unsigned int size = 0;
                            for (int v = 0; v <= top; ++v) {
                                bool in = false;
                                for (int j = 0; j < n; ++j)
                                    in |= input.r[j][0] <= v && v <= input.r[j][1];
                                if (s.x.in(v) && (in != (op == 1))) {
                                    ++size;
                                    if (ne && expected[ne - 1][1] == v - 1) {
                                        expected[ne - 1][1] = v;
                                    } else {
                                        expected[ne][0] = expected[ne][1] = v;
                                        ++ne;
                                    }
                                }
                            }
                            const Gecode::ModEvent want = size == 0          ? ME_INT_FAILED
                                                          : size == old_size ? ME_INT_NONE
                                                          : size == 1        ? ME_INT_VAL
                                                          : (expected[0][0] != 0 || expected[ne - 1][1] != top)
                                                              ? ME_INT_BND
                                                              : ME_INT_DOM;
                            const Gecode::ModEvent me = op == 0 ? x.inter_r(s, i, depends) : x.minus_r(s, i, depends);
                            if (me != want || (depends && !unchanged)) {
                                if (opt.log)
                                    olog << "stopping mode=" << mode << " op=" << op << " depends=" << depends
                                         << " shape=" << (&input - inputs) << " unchanged=" << unchanged
                                         << " event=" << me << " expected=" << want << '\n';
                                return false;
                            }
                            if (size && (s.x.size() != size || !matches_ranges(s.x, expected, ne)))
                                return false;
                            if (me == ME_INT_NONE || me == ME_INT_FAILED) {
                                if (o->advised())
                                    return false;
                            } else {
                                if (!o->advised())
                                    return false;
                                // Removing one range at an end of the domain gives an exact delta
                                int relevant = 0, first = 0;
                                for (int j = n - 1; j >= 0; --j)
                                    if (input.r[j][1] >= 0 && input.r[j][0] <= top) {
                                        ++relevant;
                                        first = j;
                                    }
                                const bool lower = input.r[first][0] <= 0;
                                if (op == 1 && relevant == 1 && (lower || input.r[first][1] >= top)) {
                                    const int dmin = lower ? 0 : expected[ne - 1][1] + 1;
                                    const int dmax = lower ? expected[0][0] - 1 : top;
                                    if (o->any() || o->min() != dmin || o->max() != dmax)
                                        return false;
                                } else if (!o->any()) {
                                    return false;
                                }
                            }
                        }
            }
            return true;
        }

        static bool
        bounds_tells() {
            using namespace Gecode::Int;
            const int bases[] = {-37, 0, Limits::min, Limits::max - 199};
            for (int base : bases)
                for (int width : {1, 64, 128, 200})
                    for (int shape = 0; shape < 10; ++shape)
                        for (int op = 0; op < 3; ++op)
                            for (int depends = 0; depends < 2; ++depends) {
                                bool keep[200];
                                int expected[200][2], input[200][2];
                                int ne = 0, ni = 0;
                                unsigned int size = 0;
                                for (int j = 0; j < width; ++j) {
                                    keep[j] = shape == 0   ? true
                                              : shape == 1 ? false
                                              : shape == 2 ? j == width / 2
                                              : shape == 3 ? (j >= width / 4 && j <= width / 2)
                                              : shape == 4 ? j % 2 == 0
                                              : shape == 5 ? j % 2 != 0
                                              : shape == 6 ? (j == 0 || j == width - 1)
                                              : shape == 7 ? j != width / 2
                                              : shape == 8 ? j != 0
                                                           : j != width - 1;
                                    if (keep[j]) {
                                        ++size;
                                        if (ne && expected[ne - 1][1] == base + j - 1) {
                                            expected[ne - 1][1] = base + j;
                                        } else {
                                            expected[ne][0] = expected[ne][1] = base + j;
                                            ++ne;
                                        }
                                    }
                                    if (keep[j] != (op == 2)) {
                                        if (ni && input[ni - 1][1] == base + j - 1) {
                                            input[ni - 1][1] = base + j;
                                        } else {
                                            input[ni][0] = input[ni][1] = base + j;
                                            ++ni;
                                        }
                                    }
                                }
                                SparseSpace s(Gecode::IntSet(base, base + width - 1));
                                IntView x(s.x);
                                DeltaObserver* o = DeltaObserver::post(s, x);
                                int next = 0;
                                bool unchanged = true;
                                ObservedRanges i{s.x,
                                                 input,
                                                 ni,
                                                 next,
                                                 unchanged,
                                                 base,
                                                 base + width - 1,
                                                 static_cast<unsigned int>(width),
                                                 nullptr,
                                                 0,
                                                 depends != 0};
                                const Gecode::ModEvent me = op == 0   ? x.narrow_r(s, i, depends != 0)
                                                            : op == 1 ? x.inter_r(s, i, depends != 0)
                                                                      : x.minus_r(s, i, depends != 0);
                                const Gecode::ModEvent want =
                                    size == 0                     ? ME_INT_FAILED
                                    : std::cmp_equal(size, width) ? ME_INT_NONE
                                    : size == 1                   ? ME_INT_VAL
                                    : (expected[0][0] != base || expected[ne - 1][1] != base + width - 1) ? ME_INT_BND
                                                                                                          : ME_INT_DOM;
                                if ((depends && !unchanged) || me != want)
                                    return false;
                                if (me == ME_INT_FAILED || me == ME_INT_NONE) {
                                    if (o->advised())
                                        return false;
                                } else {
                                    if (!o->advised())
                                        return false;
                                    const bool scalar =
                                        op == 2 && ni == 1 && (input[0][0] <= base || input[0][1] >= base + width - 1);
                                    if (scalar) {
                                        if (o->any() || o->min() != input[0][0] || o->max() != input[0][1])
                                            return false;
                                    } else if (!o->any()) {
                                        return false;
                                    }
                                }
                                if (size && (s.x.size() != size || !matches_ranges(s.x, expected, ne) ||
                                             s.x.range() != (ne == 1)))
                                    return false;
                            }
            return true;
        }

        /// Tells on a domain of 25 ranges, in place or into a new buffer
        static bool
        in_place_tells() {
            using namespace Gecode::Int;
            // Domain [10k,10k+5] for k < 25; the input covers the same offsets
            // in every step-th range from range from on
            struct Case {
                int op;
                int from;
                int step;
                int trim;
                int offsets[3][2];
                int n;
            };
            const Case cases[] = {
                {2, 0, 1, 0, {{2, 2}}, 1},                 // split every range
                {1, 0, 1, 0, {{0, 0}, {2, 2}, {4, 5}}, 3}, // three pieces per range
                {0, 0, 1, 0, {{1, 1}, {3, 4}}, 2},         // two pieces per range
                {2, 1, 1, 10, {{2, 2}}, 1},                // split after a front trim
                {2, 0, 2, 0, {{0, 5}}, 1}                  // remove every second range
            };
            for (bool depends : {false, true})
                for (const Case& c : cases) {
                    SparseSpace s(Gecode::IntSet(0, 249));
                    IntView x(s.x);
                    for (int k = 0; k < 25; ++k) {
                        Gecode::Iter::Ranges::Singleton gap(10 * k + 6, 10 * k + 9);
                        if (Gecode::me_failed(x.minus_r(s, gap, false)))
                            return false;
                    }
                    if ((c.trim != 0) && (x.gq(s, c.trim) != ME_INT_BND))
                        return false;
                    Gecode::Iter::Ranges::Array::Range input[75];
                    int ni = 0;
                    for (int k = c.from; k < 25; k += c.step)
                        for (int j = 0; j < c.n; ++j)
                            input[ni++] = {10 * k + c.offsets[j][0], 10 * k + c.offsets[j][1]};
                    int expected[75][2], ne = 0;
                    unsigned int size = 0;
                    for (int v = 0; v < 250; ++v) {
                        bool in = false;
                        for (int j = 0; j < ni; ++j)
                            in |= (input[j].min <= v) && (v <= input[j].max);
                        if (s.x.in(v) && (in != (c.op == 2))) {
                            ++size;
                            if ((ne > 0) && (expected[ne - 1][1] == v - 1)) {
                                expected[ne - 1][1] = v;
                            } else {
                                expected[ne][0] = expected[ne][1] = v;
                                ++ne;
                            }
                        }
                    }
                    Gecode::Iter::Ranges::Array i(input, ni);
                    const Gecode::ModEvent me = (c.op == 0)   ? x.narrow_r(s, i, depends)
                                                : (c.op == 1) ? x.inter_r(s, i, depends)
                                                              : x.minus_r(s, i, depends);
                    if (Gecode::me_failed(me) || (s.x.size() != size) || !matches_ranges(s.x, expected, ne))
                        return false;
                }
            return true;
        }

        /// Intersect a domain with an iterator that reads the same domain
        static bool
        self_inter() {
            using namespace Gecode::Int;
            // Domain [0,21] and 24, 27, ..., 138
            SparseSpace s(Gecode::IntSet(0, 138));
            IntView x(s.x);
            for (int v = 22; v < 138; ++v)
                if ((v % 3 != 0) && Gecode::me_failed(x.nq(s, v)))
                    return false;
            ViewRanges<OffsetView> i(OffsetView(x, 30));
            int expected[37][2];
            for (int k = 0; k < 37; ++k)
                expected[k][0] = expected[k][1] = 30 + 3 * k;
            return (x.inter_r(s, i, false) == ME_INT_BND) && matches_ranges(s.x, expected, 37);
        }

    public:
        IteratorTellOrdering() : Test::Base("Int::Basic::IteratorTellOrdering") {}
        bool
        run() override {
            return stopping_tells() && bounds_tells() && in_place_tells() && self_inter();
        }
    };

    IteratorTellOrdering iterator_tell_ordering;

    /// %Test 64/128-bit boundaries, mode transitions, limits, and iterators
    class CompactDomainEdgeCases : public Test::Base {
    private:
        static bool
        check_domain(const Gecode::IntVar& x, const std::vector<int>& expected) {
            if (expected.empty() || (x.size() != expected.size()))
                return false;
            if ((x.min() != expected.front()) || (x.max() != expected.back()))
                return false;
            // Median (lower median: element at (size - 1) / 2)
            if (x.med() != expected[(expected.size() - 1) / 2])
                return false;
            // Regrets
            unsigned int exp_rmin =
                (expected.size() > 1) ? static_cast<unsigned int>(expected[1]) - static_cast<unsigned int>(expected[0])
                                      : 0U;
            unsigned int exp_rmax = (expected.size() > 1) ? static_cast<unsigned int>(expected[expected.size() - 1]) -
                                                                static_cast<unsigned int>(expected[expected.size() - 2])
                                                          : 0U;
            if ((x.regret_min() != exp_rmin) || (x.regret_max() != exp_rmax))
                return false;

            // Native ViewValues<IntView>
            Gecode::Int::IntView xv(x);
            std::size_t idx = 0;
            for (Gecode::Int::ViewValues<Gecode::Int::IntView> vv(xv); vv(); ++vv) {
                if ((idx >= expected.size()) || (vv.val() != expected[idx]))
                    return false;
                ++idx;
            }
            if (idx != expected.size())
                return false;

            // Forward ranges (IntVarImpFwd via ViewRanges<IntView>)
            std::vector<std::pair<int, int>> fwd;
            for (Gecode::Int::ViewRanges<Gecode::Int::IntView> r(xv); r(); ++r) {
                if (r.min() > r.max())
                    return false;
                if (!fwd.empty() &&
                    (static_cast<long long>(fwd.back().second) + 1LL >= static_cast<long long>(r.min())))
                    return false;
                fwd.emplace_back(r.min(), r.max());
            }
            if (x.range() != (fwd.size() == 1))
                return false;

            // Backward ranges (IntVarImpBwd)
            std::vector<std::pair<int, int>> bwd;
            for (Gecode::Int::IntVarImpBwd b(xv.varimp()); b(); ++b)
                bwd.emplace_back(b.min(), b.max());
            if (bwd.size() != fwd.size())
                return false;
            for (std::size_t i = 0; i < fwd.size(); ++i)
                if (bwd[i] != fwd[fwd.size() - 1 - i])
                    return false;

            // Ranges hold exactly the domain, and each range is maximal
            idx = 0;
            for (const auto& r : fwd) {
                for (long long v = r.first; v <= r.second; ++v, ++idx)
                    if (!x.in(static_cast<int>(v)))
                        return false;
                if ((r.first > Gecode::Int::Limits::min) && x.in(r.first - 1))
                    return false;
                if ((r.second < Gecode::Int::Limits::max) && x.in(r.second + 1))
                    return false;
            }
            return idx == expected.size();
        }

        static std::vector<int>
        range_vec(int lo, int hi) {
            std::vector<int> v;
            for (int x = lo; x <= hi; ++x)
                v.push_back(x);
            return v;
        }

    public:
        CompactDomainEdgeCases() : Test::Base("Int::Basic::CompactDomainEdgeCases") {}
        bool
        run() override {
            using namespace Gecode::Int;

            // 1. Exact 64-bit and 128-bit span boundaries: 63, 64, 65, 127, 128, 129
            for (int span : {63, 64, 65, 127, 128, 129}) {
                const int vals[] = {0, 1, span / 2, span - 2, span - 1};
                SparseSpace s(Gecode::IntSet(vals, 5));
                std::vector<int> exp(vals, vals + 5);
                if (!check_domain(s.x, exp))
                    return false;
                SparseSpace* c = s.clone();
                bool ok = check_domain(c->x, exp);
                IntView cv(c->x);
                // Trim front into upper word (for span >= 65) and back into single range
                if (ok && (cv.gq(*c, span / 2) != ME_INT_BND))
                    ok = false;
                std::vector<int> exp_c = {span / 2, span - 2, span - 1};
                if (ok && !check_domain(c->x, exp_c))
                    ok = false;
                if (ok && (cv.nq(*c, span / 2) != ME_INT_BND))
                    ok = false;
                std::vector<int> exp_c2 = {span - 2, span - 1};
                if (ok && (!check_domain(c->x, exp_c2) || !c->x.range()))
                    ok = false;
                // Parent unaffected
                if (ok && !check_domain(s.x, exp))
                    ok = false;
                delete c;
                if (!ok)
                    return false;
            }

            // 2. Extreme Limits::min and Limits::max in 128-bit bits mode
            {
                const int lo_vals[] = {Limits::min,      Limits::min + 1,   Limits::min + 63,
                                       Limits::min + 64, Limits::min + 126, Limits::min + 127};
                SparseSpace s(Gecode::IntSet(lo_vals, 6));
                std::vector<int> exp(lo_vals, lo_vals + 6);
                if (!check_domain(s.x, exp))
                    return false;
                IntView xv(s.x);
                // Clear lower 64-bit word completely so w[0] == 0, w[1] != 0
                if (xv.gq(s, Limits::min + 64) != ME_INT_BND)
                    return false;
                std::vector<int> exp2 = {Limits::min + 64, Limits::min + 126, Limits::min + 127};
                if (!check_domain(s.x, exp2))
                    return false;
                if (xv.nq(s, Limits::min + 127) != ME_INT_BND)
                    return false;
                exp2.pop_back();
                if (!check_domain(s.x, exp2))
                    return false;
            }
            {
                const int hi_vals[] = {Limits::max - 127, Limits::max - 126, Limits::max - 64,
                                       Limits::max - 63,  Limits::max - 1,   Limits::max};
                SparseSpace s(Gecode::IntSet(hi_vals, 6));
                std::vector<int> exp(hi_vals, hi_vals + 6);
                if (!check_domain(s.x, exp))
                    return false;
                IntView xv(s.x);
                // Clear lower word so w[0] == 0 while _max == Limits::max
                if (xv.gq(s, Limits::max - 63) != ME_INT_BND)
                    return false;
                std::vector<int> exp2 = {Limits::max - 63, Limits::max - 1, Limits::max};
                if (!check_domain(s.x, exp2))
                    return false;
                // Clear upper bits while leaving lower bits
                SparseSpace s2(Gecode::IntSet(hi_vals, 6));
                IntView xv2(s2.x);
                if (xv2.lq(s2, Limits::max - 64) != ME_INT_BND)
                    return false;
                std::vector<int> exp3 = {Limits::max - 127, Limits::max - 126, Limits::max - 64};
                if (!check_domain(s2.x, exp3))
                    return false;
            }

            // 3. Ranges -> bits -> bounds transitions via gq/lq
            {
                const int wide[][2] = {{-100, -98}, {0, 2}, {20, 22}, {200, 202}};
                SparseSpace s(Gecode::IntSet(wide, 4));
                IntView xv(s.x);
                // Span 303 (ranges) -> gq(0) shrinks to [0, 202] (still ranges, _lead > 0)
                if (xv.gq(s, 0) != ME_INT_BND)
                    return false;
                std::vector<int> exp = {0, 1, 2, 20, 21, 22, 200, 201, 202};
                if (!check_domain(s.x, exp))
                    return false;
                // lq(201) inside the last range stays in ranges mode
                DeltaObserver* o = DeltaObserver::post(s, xv);
                if ((xv.lq(s, 201) != ME_INT_BND) || !o->advised() || o->any() || (o->min() != 202) ||
                    (o->max() != 202))
                    return false;
                exp.pop_back();
                if (!check_domain(s.x, exp))
                    return false;
                // lq(22) shrinks to [0, 22] (span 23 <= 128 -> transitions ranges -> bits)
                if (xv.lq(s, 22) != ME_INT_BND)
                    return false;
                exp = {0, 1, 2, 20, 21, 22};
                if (!check_domain(s.x, exp))
                    return false;
                // Clone in bits mode and reduce to bounds
                SparseSpace* c = s.clone();
                IntView cv(c->x);
                bool ok = check_domain(c->x, exp);
                if (ok && (cv.gq(*c, 20) != ME_INT_BND))
                    ok = false;
                std::vector<int> exp_b = {20, 21, 22};
                if (ok && (!check_domain(c->x, exp_b) || !c->x.range()))
                    ok = false;
                delete c;
                if (!ok)
                    return false;
            }

            // 4. Ranges-mode repeated splits, _lead reuse, endpoint trims, and commits
            {
                SparseSpace s(Gecode::IntSet(0, 200));
                IntView xv(s.x);
                std::vector<int> exp = range_vec(0, 200);
                // Punch holes to force several growths of the range array
                for (int v : {10, 30, 50, 70, 90, 110, 130, 150, 170, 190}) {
                    if (xv.nq(s, v) != ME_INT_DOM)
                        return false;
                    std::erase(exp, v);
                    if (!check_domain(s.x, exp))
                        return false;
                }
                // Front trim to create _lead > 0, then split to exercise _lead left-shift path
                if (xv.gq(s, 31) != ME_INT_BND)
                    return false;
                exp.erase(exp.begin(), std::ranges::lower_bound(exp, 31));
                if (!check_domain(s.x, exp))
                    return false;
                for (int v : {40, 60, 80, 100, 120, 140, 160, 180}) {
                    if (xv.nq(s, v) != ME_INT_DOM)
                        return false;
                    std::erase(exp, v);
                }
                if (!check_domain(s.x, exp))
                    return false;
                // Trim interior range endpoints (n == p.max and n == p.min)
                if (xv.nq(s, 39) != ME_INT_DOM || xv.nq(s, 41) != ME_INT_DOM)
                    return false;
                std::erase(exp, 39);
                std::erase(exp, 41);
                if (!check_domain(s.x, exp))
                    return false;
                // inter_r shrinking into bits mode (span <= 128)
                Gecode::Iter::Ranges::Array::Range keep[] = {{31, 45}, {135, 155}};
                Gecode::Iter::Ranges::Array it(keep, 2);
                if (xv.inter_r(s, it, false) != ME_INT_BND)
                    return false;
                std::vector<int> exp_sub;
                for (int v : exp)
                    if ((v >= 31 && v <= 45) || (v >= 135 && v <= 155))
                        exp_sub.push_back(v);
                if (!check_domain(s.x, exp_sub))
                    return false;
            }

            // 5. nq_ranges singleton deletion: interior (memmove), front (k==0), back (k==n-1)
            {
                const int singletons[][2] = {{0, 0}, {100, 100}, {200, 200}, {300, 300}, {400, 400}};
                SparseSpace s(Gecode::IntSet(singletons, 5));
                IntView xv(s.x);
                std::vector<int> exp = {0, 100, 200, 300, 400};
                if (!check_domain(s.x, exp))
                    return false;
                // Interior singleton (memmove)
                if (xv.nq(s, 200) != ME_INT_DOM)
                    return false;
                std::erase(exp, 200);
                if (!check_domain(s.x, exp))
                    return false;
                // Front singleton (k == 0), stays in ranges mode (span 301)
                if (xv.nq(s, 0) != ME_INT_BND)
                    return false;
                std::erase(exp, 0);
                if (!check_domain(s.x, exp))
                    return false;
                // Back singleton (k == n-1), stays in ranges mode (span 201)
                if (xv.nq(s, 400) != ME_INT_BND)
                    return false;
                std::erase(exp, 400);
                if (!check_domain(s.x, exp))
                    return false;
                // Back singleton -> assigned (ME_INT_VAL, normalizes to bounds)
                if (xv.nq(s, 300) != ME_INT_VAL)
                    return false;
                exp = {100};
                if (!check_domain(s.x, exp) || !s.x.assigned())
                    return false;
            }

            // 6. Wide (>128) value-iterator tells: narrow_v, inter_v, minus_v
            {
                // Wide narrow_v: single run (set_bounds) and several runs
                {
                    SparseSpace s(Gecode::IntSet(0, 250));
                    IntView xv(s.x);
                    int vals[] = {10, 11, 11, 12, 13};
                    Gecode::Iter::Values::Array it(vals, 5);
                    if (xv.narrow_v(s, it, false) != ME_INT_BND)
                        return false;
                    std::vector<int> exp = {10, 11, 12, 13};
                    if (!check_domain(s.x, exp) || !s.x.range())
                        return false;
                }
                {
                    SparseSpace s(Gecode::IntSet(0, 250));
                    IntView xv(s.x);
                    int vals[] = {0, 1, 1, 50, 200, 201, 201};
                    Gecode::Iter::Values::Array it(vals, 7);
                    if (xv.narrow_v(s, it, false) != ME_INT_BND)
                        return false;
                    std::vector<int> exp = {0, 1, 50, 200, 201};
                    if (!check_domain(s.x, exp))
                        return false;
                }
                // Wide inter_v: bounds mode (one and several runs) and ranges mode
                {
                    SparseSpace s(Gecode::IntSet(0, 250));
                    IntView xv(s.x);
                    int vals[] = {-5, 20, 21, 21, 22, 300};
                    Gecode::Iter::Values::Array it(vals, 6);
                    if (xv.inter_v(s, it, false) != ME_INT_BND)
                        return false;
                    std::vector<int> exp = {20, 21, 22};
                    if (!check_domain(s.x, exp) || !s.x.range())
                        return false;
                }
                {
                    SparseSpace s(Gecode::IntSet(0, 250));
                    IntView xv(s.x);
                    int vals[] = {-1, 0, 1, 1, 100, 249, 250, 250, 300};
                    Gecode::Iter::Values::Array it(vals, 9);
                    if (xv.inter_v(s, it, false) != ME_INT_DOM)
                        return false;
                    std::vector<int> exp = {0, 1, 100, 249, 250};
                    if (!check_domain(s.x, exp))
                        return false;
                    // Now in ranges mode: wide inter_v with duplicates
                    int vals2[] = {1, 1, 50, 100, 100, 250};
                    Gecode::Iter::Values::Array it2(vals2, 6);
                    if (xv.inter_v(s, it2, false) != ME_INT_BND)
                        return false;
                    std::vector<int> exp2 = {1, 100, 250};
                    if (!check_domain(s.x, exp2))
                        return false;
                }
                // Wide minus_v: bounds and ranges mode, duplicates, depends=true
                {
                    SparseSpace s(Gecode::IntSet(0, 200));
                    IntView xv(s.x);
                    int rem[] = {-10, 0, 0, 50, 50, 150, 200, 300};
                    Gecode::Iter::Values::Array it(rem, 8);
                    if (xv.minus_v(s, it, false) != ME_INT_BND)
                        return false;
                    std::vector<int> exp = range_vec(1, 199);
                    std::erase(exp, 50);
                    std::erase(exp, 150);
                    if (!check_domain(s.x, exp))
                        return false;
                    // Ranges mode minus_v with own value iterator (depends=true) -> fail
                    ViewValues<IntView> own(xv);
                    if (xv.minus_v(s, own, true) != ME_INT_FAILED)
                        return false;
                }
            }

            return true;
        }
    };

    CompactDomainEdgeCases compact_domain_edge_cases;

    /// %Test for domains of views as bits
    class ViewBits : public Base {
    private:
        /// Test whether the bits of \a x are its values from \a base on
        template <class View>
        static bool
        matches(const View& x, int base) {
            const Gecode::Int::InlineBits b = Gecode::Int::domain_bits(x, base);
            for (int i = 0; i < 128; i++)
                if (b.test(static_cast<unsigned int>(i)) != x.in(base + i))
                    return false;
            return true;
        }

    public:
        /// Create and register test
        ViewBits() : Base("Int::Basic::View::Bits") {}
        /// Perform test
        bool
        run() override {
            using namespace Gecode;
            using namespace Gecode::Int;
            // A single range, a small domain, and a domain with many values
            for (const IntSet& d :
                 {IntSet(-20, 40), IntSet({-70, -7, -6, 3, 57}), IntSet({-300, -70, 0, 1, 60, 900})}) {
                SparseSpace home(d);
                IntView x(home.x);
                for (int base : {-250, -200, -133, -100, -71, -70, -69, -7, -6, 0, 57, 58})
                    if (!matches(x, base) || !matches(OffsetView(x, 5), base) || !matches(MinusView(x), base))
                        return false;
            }
            return true;
        }
    };

    ViewBits view_bits;

    /// %Test for comparing integer sets
    class IntSetCompare : public Base {
    public:
        /// Create and register test
        IntSetCompare() : Base("Int::Basic::IntSet::Compare") {}
        /// Perform test
        bool
        run() override {
            using namespace Gecode;
            IntSet s({1, 3, 5});
            IntSet same({1, 3, 5});
            IntSet other(1, 5);
            IntSet s_copy(s);
            return compares_equal(s, same) && compares_equal(s, s_copy) && compares_unequal(s, other) &&
                   compares_equal(IntSet::empty, IntSet(1, 0)) && compares_unequal(s, IntSet::empty);
        }
    };

    IntSetCompare int_set_compare;

    /// %Test for comparing integer and Boolean views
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
        ViewCompare() : Base("Int::Basic::View::Compare") {}
        /// Perform test
        bool
        run() override {
            using namespace Gecode;
            using namespace Gecode::Int;
            Fixture home;
            IntView x(IntVar(home, 0, 5));
            IntView y(IntVar(home, 0, 5));
            BoolView b(BoolVar(home, 0, 1));
            BoolView c(BoolVar(home, 0, 1));
            MinusView mx(x);
            return compares_equal(mx, MinusView(x)) && compares_unequal(mx, MinusView(y)) &&
                   compares_equal(OffsetView(x, 2), OffsetView(x, 2)) &&
                   compares_unequal(OffsetView(x, 2), OffsetView(x, 3)) &&
                   compares_unequal(OffsetView(x, 2), OffsetView(y, 2)) &&
                   compares_equal(IntScaleView(2, x), IntScaleView(2, x)) &&
                   compares_unequal(IntScaleView(2, x), IntScaleView(3, x)) &&
                   compares_unequal(IntScaleView(2, x), IntScaleView(2, y)) &&
                   compares_equal(ConstIntView(4), ConstIntView(4)) &&
                   compares_unequal(ConstIntView(4), ConstIntView(5)) && compares_equal(ZeroIntView(), ZeroIntView()) &&
                   compares_equal(CachedView<IntView>(x), CachedView<IntView>(x)) &&
                   compares_unequal(CachedView<IntView>(x), CachedView<IntView>(y)) &&
                   compares_equal(NegBoolView(b), NegBoolView(b)) && compares_unequal(NegBoolView(b), NegBoolView(c)) &&
                   compares_unequal(x, mx);
        }
    };

    ViewCompare view_compare;
    //@}

} // namespace Test::Int::Basic
// STATISTICS: test-int
