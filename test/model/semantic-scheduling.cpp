/*
 *  Main authors:
 *     The Gecode team
 *
 *  Copyright:
 *     The Gecode team, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment.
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
 */

#include "test/model/semantic.hh"

#include <gecode/model/flatzinc.hh>

#include <algorithm>
#include <utility>

namespace Test::Model::Semantic { namespace {

    using namespace Gecode;
    using OptionalIntExpr = Gecode::Model::OptionalIntExpr;

    /// Return the levels that native scheduling propagators distinguish
    std::vector<IntPropLevel>
    scheduling_levels() {
        return {IPL_DEF, IPL_BASIC, IPL_ADVANCED};
    }

    /// Return end variables in \a home equal to \a starts plus \a durations
    IntVarArgs
    native_ends(Space& home, const IntVarArgs& starts, const IntVarArgs& durations) {
        IntVarArgs ends(starts.size());
        for (int i = 0; i < starts.size(); i++) {
            ends[i] = IntVar(home, starts[i].min() + durations[i].min(), starts[i].max() + durations[i].max());
            linear(home, IntArgs({1, 1, -1}), IntVarArgs({starts[i], durations[i], ends[i]}), IRT_EQ, 0);
        }
        return ends;
    }

    /// Return end variables in \a home equal to \a starts plus \a durations
    IntVarArgs
    native_ends(Space& home, const IntVarArgs& starts, const IntArgs& durations) {
        IntVarArgs ends(starts.size());
        for (int i = 0; i < starts.size(); i++) {
            ends[i] = IntVar(home, starts[i].min() + durations[i], starts[i].max() + durations[i]);
            linear(home, IntArgs({1, -1}), IntVarArgs({ends[i], starts[i]}), IRT_EQ, durations[i]);
        }
        return ends;
    }

    /// One task of a scheduling predicate
    struct Task {
        int start, duration, resource;
        int machine = 0;
        bool present = true;
    };

    /// Return present tasks on machine 0 with \a starts, \a durations and \a resources
    std::vector<Task>
    tasks(const std::vector<int>& starts, const std::vector<int>& durations, const std::vector<int>& resources) {
        std::vector<Task> t;
        t.reserve(starts.size());
        for (std::size_t i = 0; i < starts.size(); i++)
            t.push_back({starts[i], durations[i], resources[i]});
        return t;
    }

    /// Whether \a task is present and runs at time \a t
    bool
    runs_at(const Task& task, int t) {
        return task.present && task.duration > 0 && task.start <= t && t < task.start + task.duration;
    }

    /// Return the time range [first, last) in which some task may run
    std::pair<int, int>
    horizon(const std::vector<Task>& tasks) {
        int first = 0, last = 0;
        for (const Task& task : tasks) {
            first = std::min(first, task.start);
            last = std::max(last, task.start + task.duration);
        }
        return {first, last};
    }

    /// Whether the tasks never use more than \a capacity at once
    bool
    fits_capacity(const std::vector<Task>& tasks, int capacity) {
        const auto [first, last] = horizon(tasks);
        for (int t = first; t < last; t++) {
            int usage = 0;
            for (const Task& task : tasks)
                if (runs_at(task, t))
                    usage += task.resource;
            if (usage > capacity)
                return false;
        }
        return true;
    }

    /**
     * Whether, on each machine and at each time some task runs there, the
     * running tasks use at most (\a at_most) or at least their capacity
     */
    bool
    fits_machines(const std::vector<Task>& tasks, const std::vector<int>& capacities, bool at_most) {
        const auto [first, last] = horizon(tasks);
        for (std::size_t machine = 0; machine < capacities.size(); machine++)
            for (int t = first; t < last; t++) {
                int usage = 0;
                bool busy = false;
                for (const Task& task : tasks)
                    if (std::cmp_equal(task.machine, machine) && runs_at(task, t)) {
                        usage += task.resource;
                        busy = true;
                    }
                const int capacity = capacities[machine];
                if (busy && (at_most ? usage > capacity : usage < capacity))
                    return false;
            }
        return true;
    }

    /// Whether every present task runs on one of \a machines machines
    bool
    on_machines(const std::vector<Task>& tasks, int machines) {
        return std::ranges::all_of(tasks, [machines](const Task& task) {
            return !task.present || (task.machine >= 0 && task.machine < machines);
        });
    }

    /**
     * Whether tasks 0 and 1 with starts x0, x1 and durations x2, x3 do not
     * overlap when both are present; a task of duration zero overlaps none
     */
    bool
    flexible_tasks_disjoint(const Assignment& a, bool optional) {
        if (optional && (a.bools[0] == 0 || a.bools[1] == 0))
            return true;
        const int s0 = a.ints[0], s1 = a.ints[1], d0 = a.ints[2], d1 = a.ints[3];
        return d0 == 0 || d1 == 0 || s0 + d0 <= s1 || s1 + d1 <= s0;
    }

    void
    create_flatzinc_unaries() {
        // x0, x1 starts, x2, x3 durations, b0, b1 presences
        for (bool optional : {false, true})
            (void)new PredicateTest(
                optional ? "Int::Unary::FlatZinc::Optional" : "Int::Unary::FlatZinc",
                optional ? "gecode_schedule_unary(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
                           "const Model::BoolExprArgs&,IntPropLevel)"
                         : "gecode_schedule_unary(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
                           "IntPropLevel)",
                {4, 0, 2, optional ? 2 : 0},
                [optional](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (optional)
                        gecode_schedule_unary(m, v.int_args(0, 2), v.int_args(2, 2), v.bool_args(0, 2), p.ipl);
                    else
                        gecode_schedule_unary(m, v.int_args(0, 2), v.int_args(2, 2), p.ipl);
                },
                [optional](const Assignment& a) { return flexible_tasks_disjoint(a, optional); }, scheduling_levels());
    }

    void
    create_unaries() {
        const IntArgs durations{2, 1, 0};
        // x0..x2 starts
        (void)new NativeTest(
            "Int::Unary::Fixed", "unary(Model&,const Model::IntExprArgs&,const IntArgs&,IntPropLevel)", {3, 0, 3, 0},
            [durations](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                unary(m, v.int_args(0, 3), durations, p.ipl);
            },
            [durations](Space& home, const NativeVariables& v, const Posting& p) {
                unary(home, v.int_args(0, 3), durations, p.ipl);
            },
            scheduling_levels());
        // x0..x2 starts, b0..b2 presences
        (void)new NativeTest(
            "Int::Unary::Fixed::Optional",
            "unary(Model&,const Model::IntExprArgs&,const IntArgs&,const Model::BoolExprArgs&,IntPropLevel)",
            {3, 0, 3, 3},
            [durations](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                unary(m, v.int_args(0, 3), durations, v.bool_args(0, 3), p.ipl);
            },
            [durations](Space& home, const NativeVariables& v, const Posting& p) {
                unary(home, v.int_args(0, 3), durations, v.bool_args(0, 3), p.ipl);
            },
            scheduling_levels());
        // x0, x1 starts, x2, x3 durations, x4, x5 ends
        (void)new NativeTest(
            "Int::Unary::Ends",
            "unary(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "IntPropLevel)",
            {6, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                unary(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                unary(home, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), p.ipl);
            },
            scheduling_levels());
        // x0, x1 starts, x2, x3 durations, x4, x5 ends, b0, b1 presences
        (void)new NativeTest(
            "Int::Unary::Ends::Optional",
            "unary(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::BoolExprArgs&,IntPropLevel)",
            {6, 0, 2, 2},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                unary(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.bool_args(0, 2), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                unary(home, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.bool_args(0, 2), p.ipl);
            },
            scheduling_levels());
        const TaskTypeArgs types{TT_FIXED_PROCESSING, TT_FIXED_START, TT_FIXED_END};
        const IntArgs times{2, 1, 3};
        // x0..x2 flexible times
        (void)new NativeTest(
            "Int::Unary::Types",
            "unary(Model&,const TaskTypeArgs&,const Model::IntExprArgs&,const IntArgs&,IntPropLevel)", {3, 0, 3, 0},
            [types, times](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                unary(m, types, v.int_args(0, 3), times, p.ipl);
            },
            [types, times](Space& home, const NativeVariables& v, const Posting& p) {
                unary(home, types, v.int_args(0, 3), times, p.ipl);
            },
            scheduling_levels());
        // x0..x2 flexible times, b0..b2 presences
        (void)new NativeTest(
            "Int::Unary::Types::Optional",
            "unary(Model&,const TaskTypeArgs&,const Model::IntExprArgs&,const IntArgs&,const Model::BoolExprArgs&,"
            "IntPropLevel)",
            {3, 0, 3, 3},
            [types, times](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                unary(m, types, v.int_args(0, 3), times, v.bool_args(0, 3), p.ipl);
            },
            [types, times](Space& home, const NativeVariables& v, const Posting& p) {
                unary(home, types, v.int_args(0, 3), times, v.bool_args(0, 3), p.ipl);
            },
            scheduling_levels());
    }

    /// The durations of the lifted rows
    const std::vector<int> lifted_durations{2, 2, 2, 2};
    /// The demands of the lifted rows, one row each
    const std::vector<std::vector<int>> lifted_demands{{3, 1, 2, 4}, {1, 3, 2, 4}, {2, 2, 1, 4}};
    /// The capacity of every lifted row
    constexpr int lifted_capacity = 5;

    /// Return fixed variables of \a m with \a values
    Gecode::Model::IntExprArgs
    fixed_ints(Gecode::Model& m, const std::vector<int>& values) {
        Gecode::Model::IntExprArgs x(static_cast<int>(values.size()));
        for (int i = 0; i < x.size(); i++)
            x[i] = m.int_var(values[i], values[i]);
        return x;
    }

    /**
     * Post the lifted rows over the starts x0..x3: cumulative rows over the
     * same starts with fixed durations, demands and capacity
     */
    void
    post_lifted_rows(Gecode::Model& m, const ModelVariables& v, const Posting& p) {
        const Gecode::Model::IntExprArgs durations = fixed_ints(m, lifted_durations);
        for (const std::vector<int>& demands : lifted_demands)
            cumulative(m, m.int_var(lifted_capacity, lifted_capacity), v.int_args(0, 4), durations,
                       fixed_ints(m, demands), p.ipl);
    }

    /**
     * Register cumulative over fixed durations and resources, with a
     * constant capacity 2 and with the capacity x0 over [0,3]
     */
    void
    create_fixed_cumulatives() {
        const IntArgs durations{2, 1, 0}, resources{1, 2, 1};
        const char* required = "cumulative(Model&,const Model::IntExpr&,const Model::IntExprArgs&,const IntArgs&,"
                               "const IntArgs&,IntPropLevel)";
        const char* optional = "cumulative(Model&,const Model::IntExpr&,const Model::IntExprArgs&,const IntArgs&,"
                               "const IntArgs&,const Model::BoolExprArgs&,IntPropLevel)";
        // x0..x2 starts
        (void)new NativeTest(
            "Int::Cumulative::Fixed", required, {3, 0, 3, 0},
            [durations, resources](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, 2, v.int_args(0, 3), durations, resources, p.ipl);
            },
            [durations, resources](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, 2, v.int_args(0, 3), durations, resources, p.ipl);
            },
            scheduling_levels());
        // x0 capacity, x1..x3 starts
        (void)new NativeTest(
            "Int::Cumulative::Fixed::Variable", required, {4, 0, 3, 0},
            [durations, resources](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, v.ints[0], v.int_args(1, 3), durations, resources, p.ipl);
            },
            [durations, resources](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, v.ints[0], v.int_args(1, 3), durations, resources, p.ipl);
            },
            scheduling_levels());
        // x0..x2 starts, b0..b2 presences
        (void)new NativeTest(
            "Int::Cumulative::Fixed::Optional", optional, {3, 0, 3, 3},
            [durations, resources](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, 2, v.int_args(0, 3), durations, resources, v.bool_args(0, 3), p.ipl);
            },
            [durations, resources](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, 2, v.int_args(0, 3), durations, resources, v.bool_args(0, 3), p.ipl);
            },
            scheduling_levels());
        // x0 capacity, x1..x3 starts, b0..b2 presences
        (void)new NativeTest(
            "Int::Cumulative::Fixed::Optional::Variable", optional, {4, 0, 3, 3},
            [durations, resources](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, v.ints[0], v.int_args(1, 3), durations, resources, v.bool_args(0, 3), p.ipl);
            },
            [durations, resources](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, v.ints[0], v.int_args(1, 3), durations, resources, v.bool_args(0, 3), p.ipl);
            },
            scheduling_levels());
    }

    /**
     * Register cumulative over typed tasks, with a constant capacity 2 and
     * with the capacity x0 over [0,3]
     */
    void
    create_typed_cumulatives() {
        const TaskTypeArgs types{TT_FIXED_PROCESSING, TT_FIXED_START, TT_FIXED_END};
        const IntArgs times{2, 1, 3}, resources{1, 2, 1};
        const char* required = "cumulative(Model&,const Model::IntExpr&,const TaskTypeArgs&,const Model::IntExprArgs&,"
                               "const IntArgs&,const IntArgs&,IntPropLevel)";
        const char* optional = "cumulative(Model&,const Model::IntExpr&,const TaskTypeArgs&,const Model::IntExprArgs&,"
                               "const IntArgs&,const IntArgs&,const Model::BoolExprArgs&,IntPropLevel)";
        // x0..x2 flexible times
        (void)new NativeTest(
            "Int::Cumulative::Types", required, {3, 0, 3, 0},
            [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, 2, types, v.int_args(0, 3), times, resources, p.ipl);
            },
            [=](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, 2, types, v.int_args(0, 3), times, resources, p.ipl);
            },
            scheduling_levels());
        // x0 capacity, x1..x3 flexible times
        (void)new NativeTest(
            "Int::Cumulative::Types::Variable", required, {4, 0, 3, 0},
            [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, v.ints[0], types, v.int_args(1, 3), times, resources, p.ipl);
            },
            [=](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, v.ints[0], types, v.int_args(1, 3), times, resources, p.ipl);
            },
            scheduling_levels());
        // x0..x2 flexible times, b0..b2 presences
        (void)new NativeTest(
            "Int::Cumulative::Types::Optional", optional, {3, 0, 3, 3},
            [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, 2, types, v.int_args(0, 3), times, resources, v.bool_args(0, 3), p.ipl);
            },
            [=](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, 2, types, v.int_args(0, 3), times, resources, v.bool_args(0, 3), p.ipl);
            },
            scheduling_levels());
        // x0 capacity, x1..x3 flexible times, b0..b2 presences
        (void)new NativeTest(
            "Int::Cumulative::Types::Optional::Variable", optional, {4, 0, 3, 3},
            [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, v.ints[0], types, v.int_args(1, 3), times, resources, v.bool_args(0, 3), p.ipl);
            },
            [=](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, v.ints[0], types, v.int_args(1, 3), times, resources, v.bool_args(0, 3), p.ipl);
            },
            scheduling_levels());
    }

    void
    create_cumulatives() {
        // x0 capacity, x1, x2 starts, x3, x4 durations, x5, x6 resources
        (void)new PredicateTest(
            "Int::Cumulative::Variable",
            "cumulative(Model&,const Model::IntExpr&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,IntPropLevel)",
            {7, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, v.ints[0], v.int_args(1, 2), v.int_args(3, 2), v.int_args(5, 2), p.ipl);
            },
            [](const Assignment& a) {
                return fits_capacity(tasks(slice(a.ints, 1, 2), slice(a.ints, 3, 2), slice(a.ints, 5, 2)), a.ints[0]);
            },
            scheduling_levels());
        // x0..x3 starts of three aligned rows, which O3 lifts
        (void)new PredicateTest(
            "Int::Cumulative::Variable::Lifted",
            "cumulative(Model&,const Model::IntExpr&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,IntPropLevel)",
            {4, 0, 4, 0}, post_lifted_rows,
            [](const Assignment& a) {
                return std::ranges::all_of(lifted_demands, [&a](const std::vector<int>& demands) {
                    return fits_capacity(tasks(a.ints, lifted_durations, demands), lifted_capacity);
                });
            },
            scheduling_levels());
        create_fixed_cumulatives();
        create_typed_cumulatives();
        const IntArgs usage{1, 2};
        // x0 capacity, x1, x2 starts, x3, x4 durations, x5, x6 ends
        (void)new NativeTest(
            "Int::Cumulative::Ends",
            "cumulative(Model&,const Model::IntExpr&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,const IntArgs&,IntPropLevel)",
            {7, 0, 1, 0},
            [usage](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, v.ints[0], v.int_args(1, 2), v.int_args(3, 2), v.int_args(5, 2), usage, p.ipl);
            },
            [usage](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, v.ints[0], v.int_args(1, 2), v.int_args(3, 2), v.int_args(5, 2), usage, p.ipl);
            },
            scheduling_levels());
        // As above, b0, b1 presences
        (void)new NativeTest(
            "Int::Cumulative::Ends::Optional",
            "cumulative(Model&,const Model::IntExpr&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,const IntArgs&,const Model::BoolExprArgs&,IntPropLevel)",
            {7, 0, 1, 2},
            [usage](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, v.ints[0], v.int_args(1, 2), v.int_args(3, 2), v.int_args(5, 2), usage, v.bool_args(0, 2),
                           p.ipl);
            },
            [usage](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, v.ints[0], v.int_args(1, 2), v.int_args(3, 2), v.int_args(5, 2), usage,
                           v.bool_args(0, 2), p.ipl);
            },
            scheduling_levels());
        // x0, x1 starts, x2, x3 durations, x4, x5 ends
        (void)new NativeTest(
            "Int::Cumulative::Ends::Constant",
            "cumulative(Model&,const Model::IntExpr&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,const IntArgs&,IntPropLevel)",
            {6, 0, 2, 0},
            [usage](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, 2, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), usage, p.ipl);
            },
            [usage](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, 2, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), usage, p.ipl);
            },
            scheduling_levels());
        // As above, b0, b1 presences
        (void)new NativeTest(
            "Int::Cumulative::Ends::Optional::Constant",
            "cumulative(Model&,const Model::IntExpr&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,const IntArgs&,const Model::BoolExprArgs&,IntPropLevel)",
            {6, 0, 2, 2},
            [usage](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                cumulative(m, 2, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), usage, v.bool_args(0, 2), p.ipl);
            },
            [usage](Space& home, const NativeVariables& v, const Posting& p) {
                cumulative(home, 2, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), usage, v.bool_args(0, 2),
                           p.ipl);
            },
            scheduling_levels());
    }

    void
    create_multi_machine_cumulatives() {
        const IntArgs capacities{1, 2, 1};
        for (bool at_most : {true, false}) {
            const std::string bound = at_most ? "AtMost" : "AtLeast";
            // x0, x1 machines, x2, x3 starts, x4, x5 durations, x6, x7 resources
            (void)new NativeTest(
                "Int::Cumulatives::Variable::" + bound,
                "cumulatives(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
                "const Model::IntExprArgs&,const IntArgs&,bool,IntPropLevel)",
                {8, 0, 2, 0},
                [capacities, at_most](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    cumulatives(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.int_args(6, 2), capacities,
                                at_most, p.ipl);
                },
                [capacities, at_most](Space& home, const NativeVariables& v, const Posting& p) {
                    const IntVarArgs ends = native_ends(home, v.int_args(2, 2), v.int_args(4, 2));
                    cumulatives(home, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), ends, v.int_args(6, 2),
                                capacities, at_most, p.ipl);
                },
                default_level());
            const IntArgs two_capacities{1, 2};
            // As above over [0,1] on two machines, b0, b1 presences
            (void)new PredicateTest(
                "Int::Cumulatives::Variable::Optional::" + bound,
                "cumulatives(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
                "const Model::IntExprArgs&,const IntArgs&,bool,const Model::BoolExprArgs&,IntPropLevel)",
                {8, 0, 1, 2},
                [two_capacities, at_most](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    cumulatives(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.int_args(6, 2),
                                two_capacities, at_most, v.bool_args(0, 2), p.ipl);
                },
                [at_most](const Assignment& a) {
                    std::vector<Task> t = tasks(slice(a.ints, 2, 2), slice(a.ints, 4, 2), slice(a.ints, 6, 2));
                    for (std::size_t i = 0; i < t.size(); i++) {
                        t[i].machine = a.ints[i];
                        t[i].present = a.bools[i] == 1;
                    }
                    return on_machines(t, 2) && fits_machines(t, {1, 2}, at_most);
                },
                default_level());
            // x0, x1 machines, x2, x3 starts, x4, x5 durations, x6, x7 ends,
            // x8, x9 resources
            (void)new NativeTest(
                "Int::Cumulatives::Ends::" + bound,
                "cumulatives(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
                "const Model::IntExprArgs&,const Model::IntExprArgs&,const IntArgs&,bool,IntPropLevel)",
                {10, 0, 1, 0},
                [two_capacities, at_most](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    cumulatives(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.int_args(6, 2),
                                v.int_args(8, 2), two_capacities, at_most, p.ipl);
                },
                [two_capacities, at_most](Space& home, const NativeVariables& v, const Posting& p) {
                    cumulatives(home, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.int_args(6, 2),
                                v.int_args(8, 2), two_capacities, at_most, p.ipl);
                },
                default_level());
            const IntArgs machines{0, 1, 0}, durations{2, 1, 2}, resources{1, 1, 1};
            // x0..x2 starts
            (void)new NativeTest(
                "Int::Cumulatives::Fixed::" + bound,
                "cumulatives(Model&,const IntArgs&,const Model::IntExprArgs&,const IntArgs&,const IntArgs&,"
                "const IntArgs&,bool,IntPropLevel)",
                {3, 0, 3, 0},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    cumulatives(m, machines, v.int_args(0, 3), durations, resources, two_capacities, at_most, p.ipl);
                },
                [=](Space& home, const NativeVariables& v, const Posting& p) {
                    const IntVarArgs ends = native_ends(home, v.int_args(0, 3), durations);
                    cumulatives(home, machines, v.int_args(0, 3), durations, ends, resources, two_capacities, at_most,
                                p.ipl);
                },
                default_level());
        }
    }

    /**
     * Whether the tasks of \a a satisfy span, or alternative when
     * \a alternative holds: x0 is the master start, x1 its duration and b0
     * its presence; x2, x3 are the task starts, x4, x5 their durations and
     * b1, b2 their presences.
     */
    bool
    spans(const Assignment& a, bool alternative) {
        const int start = a.ints[0], end = a.ints[0] + a.ints[1];
        const bool present = a.bools[0] == 1;
        if (!present && a.ints[1] != 0)
            return false;
        int count = 0;
        bool starts_with = false, ends_with = false;
        for (int i = 0; i < 2; i++) {
            if (a.bools[1 + i] == 0)
                continue;
            const int task_start = a.ints[2 + i], task_end = task_start + a.ints[4 + i];
            if (task_start < start || task_end > end)
                return false;
            count++;
            starts_with = starts_with || task_start == start;
            ends_with = ends_with || task_end == end;
        }
        if (alternative ? count != static_cast<int>(present) : present != (count > 0))
            return false;
        return !present || (starts_with && ends_with);
    }

    void
    create_spans() {
        for (bool alternative : {false, true}) {
            const std::string name = alternative ? "Alternative" : "Span";
            const std::string function = alternative ? "alternative" : "span";
            (void)new PredicateTest(
                "Int::" + name,
                function + "(Model&,const Model::OptionalIntExpr&,const Model::IntExpr&,"
                           "const Model::OptionalIntExprArgs&,const Model::IntExprArgs&,IntPropLevel)",
                {6, 0, 2, 3},
                [alternative](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    const OptionalIntExpr master{v.ints[0], v.bools[0]};
                    if (alternative)
                        Gecode::alternative(m, master, v.ints[1], v.optional_int_args(2, 1, 2), v.int_args(4, 2),
                                            p.ipl);
                    else
                        span(m, master, v.ints[1], v.optional_int_args(2, 1, 2), v.int_args(4, 2), p.ipl);
                },
                [alternative](const Assignment& a) { return spans(a, alternative); }, default_level());
        }
        // x0, x1 starts, b0 whether task 0 precedes task 1
        (void)new NativeTest(
            "Int::Order", "order(Model&,Model::IntExpr,int,Model::IntExpr,int,Model::BoolExpr,IntPropLevel)",
            {2, 0, 3, 1},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                order(m, v.ints[0], 2, v.ints[1], 1, v.bools[0], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                order(home, v.ints[0], 2, v.ints[1], 1, v.bools[0], p.ipl);
            },
            default_level());
    }

    /**
     * Whether \a loads are the loads of the present items, weighted by
     * \a weights, in \a bins numbered from \a offset
     */
    bool
    packs(const std::vector<int>& loads, const std::vector<int>& bins, const std::vector<int>& weights,
          const std::vector<int>& present, int offset) {
        std::vector<int> sums(loads.size(), 0);
        for (std::size_t i = 0; i < bins.size(); i++) {
            if (present[i] == 0)
                continue;
            const int bin = bins[i] - offset;
            if (bin < 0 || std::cmp_greater_equal(bin, loads.size()))
                return false;
            sums[static_cast<std::size_t>(bin)] += weights[i];
        }
        return sums == loads;
    }

    void
    create_bin_packings() {
        const IntArgs weights{1, 2, 1};
        const std::vector<int> weight_values{1, 2, 1};
        // x0, x1 loads, x2..x4 bins
        (void)new NativeTest(
            "Int::BinPacking",
            "bin_packing(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const IntArgs&,IntPropLevel)",
            {5, 0, 3, 0},
            [weights](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                bin_packing(m, v.int_args(0, 2), v.int_args(2, 3), weights, p.ipl);
            },
            [weights](Space& home, const NativeVariables& v, const Posting& p) {
                bin_packing(home, v.int_args(0, 2), v.int_args(2, 3), weights, p.ipl);
            },
            default_level());
        (void)new PredicateTest(
            "Int::BinPacking::Offset",
            "bin_packing(Model&,const Model::IntExprArgs&,int,const Model::IntExprArgs&,const IntArgs&,"
            "IntPropLevel)",
            {5, 0, 3, 0},
            [weights](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                bin_packing(m, v.int_args(0, 2), 1, v.int_args(2, 3), weights, p.ipl);
            },
            [weight_values](const Assignment& a) {
                return packs(slice(a.ints, 0, 2), slice(a.ints, 2, 3), weight_values, {1, 1, 1}, 1);
            },
            default_level());
        // As above, b0..b2 presences
        (void)new PredicateTest(
            "Int::BinPacking::Optional",
            "bin_packing(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const IntArgs&,"
            "const Model::BoolExprArgs&,IntPropLevel)",
            {5, 0, 3, 3},
            [weights](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                bin_packing(m, v.int_args(0, 2), v.int_args(2, 3), weights, v.bool_args(0, 3), p.ipl);
            },
            [weight_values](const Assignment& a) {
                return packs(slice(a.ints, 0, 2), slice(a.ints, 2, 3), weight_values, a.bools, 0);
            },
            default_level());
        (void)new PredicateTest(
            "Int::BinPacking::Optional::Offset",
            "bin_packing(Model&,const Model::IntExprArgs&,int,const Model::IntExprArgs&,const IntArgs&,"
            "const Model::BoolExprArgs&,IntPropLevel)",
            {5, 0, 3, 3},
            [weights](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                bin_packing(m, v.int_args(0, 2), 1, v.int_args(2, 3), weights, v.bool_args(0, 3), p.ipl);
            },
            [weight_values](const Assignment& a) {
                return packs(slice(a.ints, 0, 2), slice(a.ints, 2, 3), weight_values, a.bools, 1);
            },
            default_level());
        const IntArgs sizes{1, 2, 2, 1}, capacities{3, 2};
        // x0..x3 loads of two bins in two dimensions, x4, x5 bins
        (void)new NativeTest(
            "Int::BinPacking::Multidimensional",
            "bin_packing(Model&,int,const Model::IntExprArgs&,const Model::IntExprArgs&,const IntArgs&,"
            "const IntArgs&,IntPropLevel)",
            {6, 0, 3, 0},
            [sizes, capacities](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                (void)bin_packing(m, 2, v.int_args(0, 4), v.int_args(4, 2), sizes, capacities, p.ipl);
            },
            [sizes, capacities](Space& home, const NativeVariables& v, const Posting& p) {
                (void)bin_packing(home, 2, v.int_args(0, 4), v.int_args(4, 2), sizes, capacities, p.ipl);
            },
            scheduling_levels());
        // x0, x1 counts, x2 total weight, x3 total profit
        (void)new PredicateTest(
            "Int::Knapsack",
            "knapsack(Model&,const IntArgs&,const IntArgs&,const Model::IntExprArgs&,const Model::IntExpr&,"
            "const Model::IntExpr&,IntPropLevel)",
            {4, -1, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                knapsack(m, IntArgs{1, 2}, IntArgs{2, 1}, v.int_args(0, 2), v.ints[2], v.ints[3], p.ipl);
            },
            [](const Assignment& a) {
                const int x = a.ints[0], y = a.ints[1];
                return x >= 0 && y >= 0 && a.ints[2] == x + 2 * y && a.ints[3] == 2 * x + y;
            },
            default_level());
    }

    /// One rectangle of a packing predicate
    struct Rectangle {
        int x, width, y, height;
        bool present;
    };

    /**
     * Return \a n rectangles from \a a: the integers x, widths, y and
     * heights, each \a n from \a first, with the presences from b0, or all
     * present when \a optional does not hold
     */
    std::vector<Rectangle>
    rectangles(const Assignment& a, int first, int n, bool optional) {
        std::vector<Rectangle> r;
        for (int i = 0; i < n; i++) {
            const int at = first + i;
            r.push_back(
                {a.ints[at], a.ints[at + n], a.ints[at + 2 * n], a.ints[at + 3 * n], !optional || a.bools[i] == 1});
        }
        return r;
    }

    /// Whether \a a and \a b overlap in an area
    bool
    overlap(const Rectangle& a, const Rectangle& b) {
        return a.x < b.x + b.width && b.x < a.x + a.width && a.y < b.y + b.height && b.y < a.y + a.height;
    }

    /// Whether \a a is present and has positive sizes
    bool
    has_area(const Rectangle& a) {
        return a.present && a.width > 0 && a.height > 0;
    }

    /// Whether no two present rectangles of positive sizes overlap
    bool
    nonstrict_disjoint(const std::vector<Rectangle>& r) {
        for (std::size_t i = 0; i < r.size(); i++)
            for (std::size_t j = i + 1; j < r.size(); j++)
                if (has_area(r[i]) && has_area(r[j]) && overlap(r[i], r[j]))
                    return false;
        return true;
    }

    /// Return the fixed-size rectangles of \a a: x0..x2 x, x3..x5 y
    Assignment
    with_fixed_sizes(const Assignment& a) {
        Assignment b = a;
        b.ints = {a.ints[0], a.ints[1], a.ints[2], 2, 1, 0, a.ints[3], a.ints[4], a.ints[5], 1, 2, 1};
        return b;
    }

    void
    create_rectangles() {
        const IntArgs widths{2, 1, 0}, heights{1, 2, 1};
        // x0..x2 x, x3..x5 y
        (void)new NativeTest(
            "Int::NoOverlap::Fixed",
            "no_overlap(Model&,const Model::IntExprArgs&,const IntArgs&,const Model::IntExprArgs&,const IntArgs&,"
            "IntPropLevel)",
            {6, 0, 2, 0},
            [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                no_overlap(m, v.int_args(0, 3), widths, v.int_args(3, 3), heights, p.ipl);
            },
            [=](Space& home, const NativeVariables& v, const Posting& p) {
                no_overlap(home, v.int_args(0, 3), widths, v.int_args(3, 3), heights, p.ipl);
            },
            default_level());
        // As above, b0..b2 presences
        (void)new NativeTest(
            "Int::NoOverlap::Fixed::Optional",
            "no_overlap(Model&,const Model::IntExprArgs&,const IntArgs&,const Model::IntExprArgs&,const IntArgs&,"
            "const Model::BoolExprArgs&,IntPropLevel)",
            {6, 0, 2, 3},
            [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                no_overlap(m, v.int_args(0, 3), widths, v.int_args(3, 3), heights, v.bool_args(0, 3), p.ipl);
            },
            [=](Space& home, const NativeVariables& v, const Posting& p) {
                no_overlap(home, v.int_args(0, 3), widths, v.int_args(3, 3), heights, v.bool_args(0, 3), p.ipl);
            },
            default_level());
        // x0, x1 x, x2, x3 widths, x4, x5 y, x6, x7 heights
        (void)new NativeTest(
            "Int::NoOverlap::Variable",
            "no_overlap(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,IntPropLevel)",
            {8, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                no_overlap(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.int_args(6, 2), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                const IntVarArgs x = v.int_args(0, 2), w = v.int_args(2, 2), y = v.int_args(4, 2), h = v.int_args(6, 2);
                no_overlap(home, x, w, native_ends(home, x, w), y, h, native_ends(home, y, h), p.ipl);
            },
            default_level());
        // As above over [0,1], b0, b1 presences
        (void)new NativeTest(
            "Int::NoOverlap::Variable::Optional",
            "no_overlap(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,const Model::BoolExprArgs&,IntPropLevel)",
            {8, 0, 1, 2},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                no_overlap(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.int_args(6, 2), v.bool_args(0, 2),
                           p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                const IntVarArgs x = v.int_args(0, 2), w = v.int_args(2, 2), y = v.int_args(4, 2), h = v.int_args(6, 2);
                no_overlap(home, x, w, native_ends(home, x, w), y, h, native_ends(home, y, h), v.bool_args(0, 2),
                           p.ipl);
            },
            default_level());
        // x0, x1 starts, x2, x3 sizes, x4, x5 ends, b0, b1 presences; the
        // same variables give both dimensions to keep the instance small
        (void)new NativeTest(
            "Int::NoOverlap::Ends::Optional",
            "no_overlap(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::BoolExprArgs&,IntPropLevel)",
            {6, 0, 1, 2},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                no_overlap(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.int_args(0, 2), v.int_args(2, 2),
                           v.int_args(4, 2), v.bool_args(0, 2), p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                no_overlap(home, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.int_args(0, 2),
                           v.int_args(2, 2), v.int_args(4, 2), v.bool_args(0, 2), p.ipl);
            },
            default_level());

        // x0..x2 x, x3..x5 y
        (void)new PredicateTest(
            "Int::DiffnNonstrict::Fixed",
            "diffn_nonstrict(Model&,const Model::IntExprArgs&,const IntArgs&,const Model::IntExprArgs&,"
            "const IntArgs&,IntPropLevel)",
            {6, 0, 2, 0},
            [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                diffn_nonstrict(m, v.int_args(0, 3), widths, v.int_args(3, 3), heights, p.ipl);
            },
            [](const Assignment& a) { return nonstrict_disjoint(rectangles(with_fixed_sizes(a), 0, 3, false)); },
            default_level());
        // As above, b0..b2 presences
        (void)new PredicateTest(
            "Int::DiffnNonstrict::Fixed::Optional",
            "diffn_nonstrict(Model&,const Model::IntExprArgs&,const IntArgs&,const Model::IntExprArgs&,"
            "const IntArgs&,const Model::BoolExprArgs&,IntPropLevel)",
            {6, 0, 2, 3},
            [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                diffn_nonstrict(m, v.int_args(0, 3), widths, v.int_args(3, 3), heights, v.bool_args(0, 3), p.ipl);
            },
            [](const Assignment& a) { return nonstrict_disjoint(rectangles(with_fixed_sizes(a), 0, 3, true)); },
            default_level());
        // x0, x1 x, x2, x3 widths, x4, x5 y, x6, x7 heights
        (void)new PredicateTest(
            "Int::DiffnNonstrict::Variable",
            "diffn_nonstrict(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,const Model::IntExprArgs&,IntPropLevel)",
            {8, 0, 2, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                diffn_nonstrict(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.int_args(6, 2), p.ipl);
            },
            [](const Assignment& a) { return nonstrict_disjoint(rectangles(a, 0, 2, false)); }, default_level());
        // As above over [0,1], b0, b1 presences
        (void)new PredicateTest(
            "Int::DiffnNonstrict::Variable::Optional",
            "diffn_nonstrict(Model&,const Model::IntExprArgs&,const Model::IntExprArgs&,"
            "const Model::IntExprArgs&,const Model::IntExprArgs&,const Model::BoolExprArgs&,IntPropLevel)",
            {8, 0, 1, 2},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                diffn_nonstrict(m, v.int_args(0, 2), v.int_args(2, 2), v.int_args(4, 2), v.int_args(6, 2),
                                v.bool_args(0, 2), p.ipl);
            },
            [](const Assignment& a) { return nonstrict_disjoint(rectangles(a, 0, 2, true)); }, default_level());
    }

    /// Register the scheduling and packing semantic tests
    class Create {
    public:
        Create() {
            create_unaries();
            create_flatzinc_unaries();
            create_cumulatives();
            create_multi_machine_cumulatives();
            create_spans();
            create_bin_packings();
            create_rectangles();
        }
    };

    Create create;

}} // namespace Test::Model::Semantic

// STATISTICS: test-model
