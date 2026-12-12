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
#include <gecode/model/lowering-internal.hpp>

#include <algorithm>
#include <climits>

namespace Gecode::ModelDetail {

    namespace {

        /// Return the variables of cumulative record \a r in their \a block:
        /// starts, durations, resources and machines, or with explicit ends
        /// starts, durations, ends, resources and machines.
        IntVarArgs
        cumulative_variables(const Lowering& lowering, const CumulativeSchedulingRecord& r, std::uint32_t block) {
            const SchedulingModule& scheduling = *lowering.store.scheduling;
            IntVarArgs x(static_cast<int>(r.count));
            for (int i = 0; i < x.size(); i++)
                x[i] = lowering.ints[scheduling.cumulative_variables[r.variable_first + block * r.count +
                                                                     static_cast<std::uint32_t>(i)]];
            return x;
        }

        /// Return \a count constants of cumulative record \a r from its
        /// \a block of task values: durations, resources, machines, and
        /// then capacities.
        IntArgs
        cumulative_values(const Lowering& lowering, const CumulativeSchedulingRecord& r, std::uint32_t block,
                          int count) {
            const SchedulingModule& scheduling = *lowering.store.scheduling;
            IntArgs values(count);
            for (int i = 0; i < count; i++)
                values[i] =
                    scheduling.cumulative_values[r.value_first + block * r.count + static_cast<std::uint32_t>(i)];
            return values;
        }

        /// Post fixed-size cumulative record \a r over \a starts.
        void
        post_fixed_cumulative(Lowering& lowering, const CumulativeSchedulingRecord& r, IntVarArgs& starts,
                              IntPropLevel ipl) {
            const IntArgs durations = cumulative_values(lowering, r, 0, starts.size());
            const IntArgs resources = cumulative_values(lowering, r, 1, starts.size());
            unshare(lowering.home, starts);
            Gecode::cumulative(lowering.home, static_cast<int>(r.capacity), starts, durations, resources, ipl);
        }

        /// Post optional fixed-size cumulative record \a r over the tasks of
        /// \a starts with positive durations.
        void
        post_optional_cumulative(Lowering& lowering, const CumulativeSchedulingRecord& r, const IntVarArgs& starts,
                                 IntPropLevel ipl) {
            const SchedulingModule& scheduling = *lowering.store.scheduling;
            const int count = starts.size();
            const IntArgs durations = cumulative_values(lowering, r, 0, count);
            const IntArgs resources = cumulative_values(lowering, r, 1, count);
            int positive_count = 0;
            for (int i = 0; i < count; i++)
                positive_count += durations[i] > 0;
            IntVarArgs selected(positive_count);
            IntArgs fixed_durations(positive_count), fixed_resources(positive_count);
            BoolVarArgs present(positive_count);
            int target = 0;
            for (int i = 0; i < count; i++) {
                if (durations[i] == 0)
                    continue;
                selected[target] = starts[i];
                fixed_durations[target] = durations[i];
                fixed_resources[target] = resources[i];
                present[target] =
                    lowering.bools[scheduling.presences[r.presence_first + static_cast<std::uint32_t>(i)]];
                ++target;
            }
            unshare(lowering.home, selected);
            unshare(lowering.home, present);
            Gecode::cumulative(lowering.home, static_cast<int>(r.capacity), selected, fixed_durations, fixed_resources,
                               present, ipl);
        }

        /// Post fixed-size cumulatives record \a r over \a starts on machines
        /// with fixed capacities.
        void
        post_fixed_cumulatives(Lowering& lowering, const CumulativeSchedulingRecord& r, IntVarArgs& starts,
                               IntPropLevel ipl) {
            Space& home = lowering.home;
            const int count = starts.size();
            const IntArgs durations = cumulative_values(lowering, r, 0, count);
            const IntArgs resources = cumulative_values(lowering, r, 1, count);
            const IntArgs machines = cumulative_values(lowering, r, 2, count);
            IntVarArgs ends(count);
            for (int i = 0; i < count; i++) {
                const long long lo = static_cast<long long>(starts[i].min()) + durations[i];
                const long long hi = static_cast<long long>(starts[i].max()) + durations[i];
                Int::Limits::check(lo, "Model cumulatives end");
                Int::Limits::check(hi, "Model cumulatives end");
                ends[i] = IntVar(home, static_cast<int>(lo), static_cast<int>(hi));
                linear(home, IntArgs({1, -1}), IntVarArgs({ends[i], starts[i]}), IRT_EQ, durations[i], ipl);
            }
            const IntArgs capacities = cumulative_values(lowering, r, 3, static_cast<int>(r.capacity_count));
            unshare(home, starts);
            Gecode::cumulatives(home, machines, starts, durations, ends, resources, capacities, r.upper != 0, ipl);
        }

        /// Post the single cumulative of one task with variable \a duration
        /// and \a resource under \a capacity.
        void
        post_cumulative_singleton(Home home, IntVar duration, IntVar resource, IntVar capacity, IntPropLevel ipl) {
            if (duration.max() == 0)
                return;
            if (duration.min() > 0) {
                rel(home, resource, IRT_LQ, capacity, ipl);
                return;
            }
            BoolVar positive(home, 0, 1);
            rel(home, duration, IRT_GR, 0, Reify(positive, RM_EQV), ipl);
            rel(home, resource, IRT_LQ, capacity, Reify(positive, RM_IMP), ipl);
        }

        /**
         * Post the cumulative of record \a r with variable \a durations and
         * \a resources under its variable capacity. Legalization leaves only
         * forms with native propagators: a fixed capacity, or fixed resources
         * and positive durations.
         */
        void
        post_variable_capacity_cumulative(Lowering& lowering, const CumulativeSchedulingRecord& r,
                                          const IntVarArgs& starts, const IntVarArgs& durations, const IntVarArgs& ends,
                                          const IntVarArgs& resources, IntPropLevel ipl) {
            Space& home = lowering.home;
            const int count = starts.size();
            if (count == 0)
                return;
            const IntVar capacity = lowering.ints[r.capacity];
            if (count == 1) {
                post_cumulative_singleton(home, durations[0], resources[0], capacity, ipl);
                return;
            }
            if (capacity.assigned()) {
                IntArgs fixed_machines = IntArgs::create(count, 0, 0), capacities({capacity.val()});
                Gecode::cumulatives(home, fixed_machines, starts, durations, ends, resources, capacities, true, ipl);
                return;
            }
            // Compact-cumulative legalization leaves fixed resources and positive
            // durations, and earlier posting only narrows them unless it failed.
            if (home.failed())
                return;
            for (int i = 0; i < count; i++)
                assert(resources[i].assigned() && durations[i].min() > 0);
            IntArgs usage(count);
            for (int i = 0; i < count; i++)
                usage[i] = resources[i].val();
            Gecode::cumulative(home, capacity, starts, durations, ends, usage, ipl);
        }

        /// Return the values of \a x, which are all assigned.
        IntArgs
        assigned_values(const IntVarArgs& x) {
            IntArgs values(x.size());
            for (int i = 0; i < x.size(); i++)
                values[i] = x[i].val();
            return values;
        }

        /// Return the end variables of the tasks with \a starts and
        /// \a durations, linked to them in \a home.
        IntVarArgs
        task_ends(Home home, const IntVarArgs& starts, const IntVarArgs& durations, IntPropLevel ipl) {
            IntVarArgs ends(starts.size());
            for (int i = 0; i < starts.size(); i++) {
                const long long lo = static_cast<long long>(starts[i].min()) + durations[i].min();
                const long long hi = static_cast<long long>(starts[i].max()) + durations[i].max();
                Int::Limits::check(lo, "Model cumulative end");
                Int::Limits::check(hi, "Model cumulative end");
                ends[i] = IntVar(home, static_cast<int>(lo), static_cast<int>(hi));
                linear(home, IntArgs({1, 1, -1}), IntVarArgs({starts[i], durations[i], ends[i]}), IRT_EQ, 0, ipl);
            }
            return ends;
        }

        /// Whether all tasks have positive \a durations and assigned
        /// nonnegative \a resources.
        bool
        fixed_resource_tasks(const IntVarArgs& durations, const IntVarArgs& resources) {
            for (int i = 0; i < durations.size(); i++)
                if (durations[i].min() <= 0 || !resources[i].assigned() || resources[i].val() < 0)
                    return false;
            return true;
        }

        /// Whether native cumulative accepts \a capacity and the tasks with
        /// \a durations and \a resources over \a starts without overflow, by
        /// the checks it makes when posting.
        bool
        native_cumulative_fits(int capacity, const IntVarArgs& starts, const IntVarArgs& durations,
                               const IntArgs& resources) {
            long long width = 0;
            for (int i = 0; i < starts.size(); i++) {
                if (!Int::Limits::valid(static_cast<long long>(starts[i].max()) + durations[i].max()) ||
                    Int::Limits::overflow_mul(static_cast<long long>(durations[i].max()),
                                              static_cast<long long>(resources[i])))
                    return false;
                width += starts[i].width();
            }
            return !Int::Limits::overflow_mul(static_cast<long long>(capacity), width) &&
                   !Int::Limits::overflow_mul(capacity * width, static_cast<long long>(starts.size()));
        }

        /**
         * Post the cumulative of the fixed tasks with \a durations and
         * \a resources over \a starts under \a capacity, plus a root-only
         * cumulatives sweep. When native cumulative would overflow, the sweep
         * alone propagates.
         */
        void
        post_fixed_task_cumulative(Lowering& lowering, int capacity, const IntVarArgs& starts,
                                   const IntVarArgs& durations, const IntVarArgs& resources, IntPropLevel ipl) {
            const IntArgs fixed_durations = assigned_values(durations);
            const IntArgs fixed_resources = assigned_values(resources);
            const bool native = native_cumulative_fits(capacity, starts, durations, fixed_resources);
            if (native)
                Gecode::cumulative(lowering.home, capacity, starts, fixed_durations, fixed_resources, ipl);
            const Home root = native ? lowering.root_only_home() : Home(lowering.home);
            const IntVarArgs ends = task_ends(root, starts, durations, ipl);
            Gecode::cumulatives(root, IntArgs::create(starts.size(), 0, 0), starts, fixed_durations, ends,
                                fixed_resources, IntArgs({capacity}), true, ipl);
        }

        /// Whether no two tasks with \a resources fit together under
        /// \a capacity, by the test native cumulative uses to post unary.
        bool
        disjunctive(int capacity, const IntArgs& resources) {
            int least = INT_MAX;
            int second = INT_MAX;
            for (int resource : resources)
                if (resource < least) {
                    second = least;
                    least = resource;
                } else if (resource < second) {
                    second = resource;
                }
            return least > capacity / 2 || (second > capacity / 2 && static_cast<long long>(least) + second > capacity);
        }

        /**
         * Post native unary over the tasks with variable \a durations,
         * \a ends and \a resources over \a starts when no two of them fit
         * together under \a capacity, and native cumulative otherwise.
         * Return false, posting nothing, when native cumulative would
         * overflow.
         */
        bool
        post_native_flexible_cumulative(Space& home, int capacity, const IntVarArgs& starts,
                                        const IntVarArgs& durations, const IntVarArgs& ends, const IntArgs& resources,
                                        IntPropLevel ipl) {
            if (disjunctive(capacity, resources)) {
                if (*std::ranges::max_element(resources) > capacity)
                    home.fail();
                else
                    Gecode::unary(home, starts, durations, ends, ipl);
                return true;
            }
            if (!native_cumulative_fits(capacity, starts, durations, resources))
                return false;
            Gecode::cumulative(home, capacity, starts, durations, ends, resources, ipl);
            return true;
        }

        /**
         * Post the cumulative of the tasks with positive variable
         * \a durations and fixed \a resources over \a starts under
         * \a capacity. Native propagators propagate as for fixed tasks, and
         * the cumulatives sweep shares their ends.
         */
        void
        post_flexible_task_cumulative(Lowering& lowering, int capacity, const IntVarArgs& starts,
                                      const IntVarArgs& durations, const IntVarArgs& resources, IntPropLevel ipl) {
            const IntArgs fixed_resources = assigned_values(resources);
            const IntVarArgs ends = task_ends(lowering.home, starts, durations, ipl);
            const bool native =
                post_native_flexible_cumulative(lowering.home, capacity, starts, durations, ends, fixed_resources, ipl);
            const Home root = native ? lowering.root_only_home() : Home(lowering.home);
            Gecode::cumulatives(root, IntArgs::create(starts.size(), 0, 0), starts, durations, ends, fixed_resources,
                                IntArgs({capacity}), true, ipl);
        }

        /// Post cumulative or cumulatives record \a r with variable durations
        /// and resources over \a starts.
        void
        post_variable_cumulative(Lowering& lowering, const CumulativeSchedulingRecord& r, IntVarArgs& starts,
                                 IntPropLevel ipl) {
            Space& home = lowering.home;
            const int count = starts.size();
            const IntVarArgs durations = cumulative_variables(lowering, r, 1);
            const IntVarArgs resources = cumulative_variables(lowering, r, 2);
            const bool on_machines = r.kind != CumulativeSchedulingKind::Cumulative;
            const IntVarArgs machines = on_machines ? cumulative_variables(lowering, r, 3) : IntVarArgs(count);
            // optional-cumulatives-legalization rewrites these records.
            assert(r.kind != CumulativeSchedulingKind::OptionalCumulatives);
            if (r.kind == CumulativeSchedulingKind::Cumulatives)
                for (int i = 0; i < count; i++)
                    if (machines[i].min() < 0 || machines[i].max() >= static_cast<int>(r.capacity_count))
                        throw ModelInvalidArgument("cumulatives(Model): machine domain outside capacity indices");
            if (!on_machines && count > 1 && lowering.ints[r.capacity].assigned() &&
                fixed_resource_tasks(durations, resources)) {
                unshare(home, starts);
                const int capacity = lowering.ints[r.capacity].val();
                if (durations.assigned())
                    post_fixed_task_cumulative(lowering, capacity, starts, durations, resources, ipl);
                else
                    post_flexible_task_cumulative(lowering, capacity, starts, durations, resources, ipl);
                return;
            }
            const IntVarArgs ends = task_ends(home, starts, durations, ipl);
            unshare(home, starts);
            if (!on_machines) {
                post_variable_capacity_cumulative(lowering, r, starts, durations, ends, resources, ipl);
                return;
            }
            const IntArgs capacities = cumulative_values(lowering, r, 0, static_cast<int>(r.capacity_count));
            Gecode::cumulatives(home, machines, starts, durations, ends, resources, capacities, r.upper != 0, ipl);
        }

        /// Return the presences of the tasks of cumulative record \a r.
        BoolVarArgs
        task_presences(const Lowering& lowering, const CumulativeSchedulingRecord& r) {
            const SchedulingModule& scheduling = *lowering.store.scheduling;
            BoolVarArgs present(static_cast<int>(r.count));
            for (int i = 0; i < present.size(); i++)
                present[i] = lowering.bools[scheduling.presences[r.presence_first + static_cast<std::uint32_t>(i)]];
            return present;
        }

        /// Post native cumulatives with explicit \a ends, passing \a resources
        /// as constants when they are all assigned.
        template <class Machines, class Durations>
        void
        post_cumulatives_choosing_resources(Space& home, const Machines& machines, const IntVarArgs& starts,
                                            const Durations& durations, const IntVarArgs& ends,
                                            const IntVarArgs& resources, const IntArgs& capacities, bool upper,
                                            IntPropLevel ipl) {
            if (resources.assigned())
                Gecode::cumulatives(home, machines, starts, durations, ends, assigned_values(resources), capacities,
                                    upper, ipl);
            else
                Gecode::cumulatives(home, machines, starts, durations, ends, resources, capacities, upper, ipl);
        }

        /// Post native cumulatives with explicit \a ends, passing
        /// \a durations as constants when they are all assigned.
        template <class Machines>
        void
        post_cumulatives_choosing_durations(Space& home, const Machines& machines, const IntVarArgs& starts,
                                            const IntVarArgs& durations, const IntVarArgs& ends,
                                            const IntVarArgs& resources, const IntArgs& capacities, bool upper,
                                            IntPropLevel ipl) {
            if (durations.assigned())
                post_cumulatives_choosing_resources(home, machines, starts, assigned_values(durations), ends, resources,
                                                    capacities, upper, ipl);
            else
                post_cumulatives_choosing_resources(home, machines, starts, durations, ends, resources, capacities,
                                                    upper, ipl);
        }

        /**
         * Post cumulatives record \a r with explicit \a ends. Like the
         * FlatZinc poster, it first checks each task against the current
         * domains, in its order: a nonnegative duration and a machine domain
         * within the capacity indices. The end variables are the task ends,
         * so start plus duration need not be representable, as for native
         * cumulatives. It then passes machines, durations and resources as
         * constants when they are all assigned.
         */
        void
        post_explicit_end_cumulatives(Lowering& lowering, const CumulativeSchedulingRecord& r, const IntVarArgs& starts,
                                      const IntVarArgs& durations, const IntVarArgs& ends, IntPropLevel ipl) {
            const char* where = "cumulatives(Model,ends)";
            const IntVarArgs resources = cumulative_variables(lowering, r, 3);
            const IntVarArgs machines = cumulative_variables(lowering, r, 4);
            for (int i = 0; i < machines.size(); i++) {
                Int::Limits::nonnegative(durations[i].min(), where);
                if (machines[i].min() < 0 || machines[i].max() >= static_cast<int>(r.capacity_count))
                    throw ModelInvalidArgument("cumulatives(Model): machine domain outside capacity indices");
            }
            const IntArgs capacities = cumulative_values(lowering, r, 0, static_cast<int>(r.capacity_count));
            if (machines.assigned())
                post_cumulatives_choosing_durations(lowering.home, assigned_values(machines), starts, durations, ends,
                                                    resources, capacities, r.upper != 0, ipl);
            else
                post_cumulatives_choosing_durations(lowering.home, machines, starts, durations, ends, resources,
                                                    capacities, r.upper != 0, ipl);
        }

        /**
         * Post scheduling record \a r with explicit ends to the native
         * overload with ends. Like those overloads, it leaves the relation of
         * starts, durations and ends to the caller and keeps zero-duration
         * tasks. Like the FlatZinc posters, it unshares the starts of unary
         * and cumulative resources but not of cumulatives, and native
         * cumulative checks the task ends against the current domains.
         */
        void
        post_explicit_end_scheduling(Lowering& lowering, const CumulativeSchedulingRecord& r, IntVarArgs& starts,
                                     IntPropLevel ipl) {
            Space& home = lowering.home;
            const IntVarArgs durations = cumulative_variables(lowering, r, 1);
            const IntVarArgs ends = cumulative_variables(lowering, r, 2);
            if (r.kind != CumulativeSchedulingKind::Cumulatives)
                unshare(home, starts);
            const int count = starts.size();
            switch (r.kind) {
            case CumulativeSchedulingKind::FlexibleUnary:
                Gecode::unary(home, starts, durations, ends, ipl);
                return;
            case CumulativeSchedulingKind::OptionalFlexibleUnary:
                Gecode::unary(home, starts, durations, ends, task_presences(lowering, r), ipl);
                return;
            case CumulativeSchedulingKind::Cumulative:
                Gecode::cumulative(home, lowering.ints[r.capacity], starts, durations, ends,
                                   cumulative_values(lowering, r, 0, count), ipl);
                return;
            case CumulativeSchedulingKind::OptionalCumulative:
                Gecode::cumulative(home, lowering.ints[r.capacity], starts, durations, ends,
                                   cumulative_values(lowering, r, 0, count), task_presences(lowering, r), ipl);
                return;
            case CumulativeSchedulingKind::Cumulatives:
                post_explicit_end_cumulatives(lowering, r, starts, durations, ends, ipl);
                return;
            case CumulativeSchedulingKind::OptionalCumulatives:
            case CumulativeSchedulingKind::FixedCumulative:
            case CumulativeSchedulingKind::FixedCumulatives:
                // Posting records explicit ends only for the kinds above, and
                // optional-cumulatives-legalization rewrites OptionalCumulatives.
                GECODE_NEVER;
                return;
            }
        }

        /// Return the task types of typed record \a r, which follow its
        /// fixed times.
        TaskTypeArgs
        task_types(const Lowering& lowering, const CumulativeSchedulingRecord& r) {
            const IntArgs values = cumulative_values(lowering, r, 1, static_cast<int>(r.count));
            TaskTypeArgs types(values.size());
            for (int i = 0; i < values.size(); i++)
                types[i] = static_cast<TaskType>(values[i]);
            return types;
        }

        /**
         * Post typed record \a r over its flexible times \a flex to the
         * native TaskType overload. Like the other unary and cumulative
         * posters, it unshares the flexible times.
         */
        void
        post_typed_scheduling(Lowering& lowering, const CumulativeSchedulingRecord& r, IntVarArgs& flex,
                              IntPropLevel ipl) {
            Space& home = lowering.home;
            const int count = flex.size();
            const IntArgs fix = cumulative_values(lowering, r, 0, count);
            const TaskTypeArgs types = task_types(lowering, r);
            unshare(home, flex);
            switch (r.kind) {
            case CumulativeSchedulingKind::FlexibleUnary:
                Gecode::unary(home, types, flex, fix, ipl);
                return;
            case CumulativeSchedulingKind::OptionalFlexibleUnary:
                Gecode::unary(home, types, flex, fix, task_presences(lowering, r), ipl);
                return;
            case CumulativeSchedulingKind::Cumulative:
                Gecode::cumulative(home, lowering.ints[r.capacity], types, flex, fix,
                                   cumulative_values(lowering, r, 2, count), ipl);
                return;
            case CumulativeSchedulingKind::OptionalCumulative:
                Gecode::cumulative(home, lowering.ints[r.capacity], types, flex, fix,
                                   cumulative_values(lowering, r, 2, count), task_presences(lowering, r), ipl);
                return;
            case CumulativeSchedulingKind::Cumulatives:
            case CumulativeSchedulingKind::OptionalCumulatives:
            case CumulativeSchedulingKind::FixedCumulative:
            case CumulativeSchedulingKind::FixedCumulatives:
                // Posting records typed tasks only for the kinds above.
                GECODE_NEVER;
                return;
            }
        }

        /// Return the variable of rectangle \a i in the \a block of variables
        /// of rectangle packing record \a r: x, y, widths, heights and, with
        /// explicit ends, the x and y ends.
        IntVar
        rectangle_variable(const Lowering& lowering, const PackingRecord& r, std::uint32_t block, int i) {
            return lowering.ints[lowering.store.scheduling->packing.variables[r.variable_first + block * r.first_count +
                                                                              static_cast<std::uint32_t>(i)]];
        }

        /**
         * Fill \a widths and \a heights with the sizes of rectangle packing
         * record \a r and return whether all of them are fixed: constants, or
         * variables that are already assigned.
         */
        bool
        fixed_rectangle_sizes(const Lowering& lowering, const PackingRecord& r, IntArgs& widths, IntArgs& heights) {
            const PackingPools& packing = lowering.store.scheduling->packing;
            if (r.flags & PackingFlag::fixed_sizes) {
                for (int i = 0; i < widths.size(); i++) {
                    widths[i] = packing.values[r.value_first + static_cast<std::uint32_t>(i)];
                    heights[i] = packing.values[r.value_first + r.first_count + static_cast<std::uint32_t>(i)];
                }
                return true;
            }
            for (int i = 0; i < widths.size(); i++) {
                const IntVar width = rectangle_variable(lowering, r, 2, i);
                const IntVar height = rectangle_variable(lowering, r, 3, i);
                if (!width.assigned() || !height.assigned())
                    return false;
                widths[i] = width.val();
                heights[i] = height.val();
            }
            return true;
        }

        /// Whether native cumulative accepts \a capacity over the starts \a s:
        /// capacity times total start width times task count must not overflow.
        bool
        cumulative_fits(long long capacity, const IntVarArgs& s) {
            long long width = 0;
            for (const IntVar& x : s)
                width += x.width();
            return !Int::Limits::overflow_mul(capacity, width) &&
                   !Int::Limits::overflow_mul(capacity * width, static_cast<long long>(s.size()));
        }

        /// Post the redundant cumulatives of the nonempty fixed-size
        /// rectangles along both axes, skipping an axis whose extent exceeds
        /// the integer limits or that native cumulative would reject.
        void
        post_rectangle_cumulatives(Space& home, const IntVarArgs& x, const IntArgs& w, const IntVarArgs& y,
                                   const IntArgs& h) {
            int minx = x[0].min(), maxx = x[0].max(), maxw = w[0];
            int miny = y[0].min(), maxy = y[0].max(), maxh = h[0];
            for (int i = 1; i < x.size(); i++) {
                minx = std::min(minx, x[i].min());
                maxx = std::max(maxx, x[i].max());
                miny = std::min(miny, y[i].min());
                maxy = std::max(maxy, y[i].max());
                maxw = std::max(maxw, w[i]);
                maxh = std::max(maxh, h[i]);
            }
            const long long cx = static_cast<long long>(maxw) + maxx - minx;
            const long long cy = static_cast<long long>(maxh) + maxy - miny;
            IntVarArgs px, py;
            IntArgs pw, ph;
            for (int i = 0; i < x.size(); i++)
                if (w[i] != 0 && h[i] != 0) {
                    px << x[i];
                    py << y[i];
                    pw << w[i];
                    ph << h[i];
                }
            if (miny > Int::Limits::min && maxy < Int::Limits::max && cy <= Int::Limits::max && px.size() &&
                cumulative_fits(cy, px))
                Gecode::cumulative(home, static_cast<int>(cy), px, pw, ph);
            if (minx > Int::Limits::min && maxx < Int::Limits::max && cx <= Int::Limits::max && py.size() &&
                cumulative_fits(cx, py))
                Gecode::cumulative(home, static_cast<int>(cx), py, ph, pw);
        }

        /// Post strict rectangle packing record \a r with fixed sizes \a w
        /// and \a h.
        void
        post_fixed_rectangles(Space& home, const PackingRecord& r, const IntVarArgs& x, const IntArgs& w,
                              const IntVarArgs& y, const IntArgs& h, const BoolVarArgs& present, IntPropLevel p) {
            for (int i = 0; i < x.size(); i++) {
                if (w[i] < 0 || h[i] < 0)
                    home.fail();
                Int::Limits::check(static_cast<long long>(x[i].max()) + w[i], "Model nooverlap end");
                Int::Limits::check(static_cast<long long>(y[i].max()) + h[i], "Model nooverlap end");
            }
            if (home.failed())
                return;
            const bool optional = (r.flags & PackingFlag::optional) != 0;
            if (optional)
                Gecode::no_overlap(home, x, w, y, h, present, p);
            else
                Gecode::no_overlap(home, x, w, y, h, p);
            // The redundant cumulatives count every nonempty rectangle, so they
            // hold only when its presence follows from its sizes.
            if (optional && !(r.flags & PackingFlag::size_derived_presence))
                return;
            post_rectangle_cumulatives(home, x, w, y, h);
        }

        /// Post strict rectangle packing record \a r with variable sizes,
        /// deriving end variables unless the record has explicit ends.
        void
        post_variable_rectangles(Lowering& lowering, const PackingRecord& r, const IntVarArgs& x, const IntVarArgs& y,
                                 const BoolVarArgs& present, IntPropLevel p) {
            Space& home = lowering.home;
            const int n = x.size();
            IntVarArgs w(n), h(n), xe(n), ye(n);
            bool impossible = false;
            for (int i = 0; i < n; i++) {
                w[i] = rectangle_variable(lowering, r, 2, i);
                h[i] = rectangle_variable(lowering, r, 3, i);
                if (r.flags & PackingFlag::explicit_ends) {
                    xe[i] = rectangle_variable(lowering, r, 4, i);
                    ye[i] = rectangle_variable(lowering, r, 5, i);
                    continue;
                }
                rel(home, w[i], IRT_GQ, 0, p);
                rel(home, h[i], IRT_GQ, 0, p);
                if (home.failed()) {
                    impossible = true;
                    continue;
                }
                const long long xlo = static_cast<long long>(x[i].min()) + std::max(0, w[i].min());
                const long long xhi = static_cast<long long>(x[i].max()) + w[i].max();
                const long long ylo = static_cast<long long>(y[i].min()) + std::max(0, h[i].min());
                const long long yhi = static_cast<long long>(y[i].max()) + h[i].max();
                Int::Limits::check(xlo, "Model nooverlap end");
                Int::Limits::check(xhi, "Model nooverlap end");
                Int::Limits::check(ylo, "Model nooverlap end");
                Int::Limits::check(yhi, "Model nooverlap end");
                xe[i] = IntVar(home, static_cast<int>(xlo), static_cast<int>(xhi));
                ye[i] = IntVar(home, static_cast<int>(ylo), static_cast<int>(yhi));
                linear(home, IntArgs({1, 1, -1}), IntVarArgs({x[i], w[i], xe[i]}), IRT_EQ, 0, p);
                linear(home, IntArgs({1, 1, -1}), IntVarArgs({y[i], h[i], ye[i]}), IRT_EQ, 0, p);
            }
            if (impossible)
                return;
            if (r.flags & PackingFlag::optional)
                Gecode::no_overlap(home, x, w, xe, y, h, ye, present, p);
            else
                Gecode::no_overlap(home, x, w, xe, y, h, ye, p);
        }

        /// Post strict rectangle packing record \a r.
        void
        lower_strict_rectangles(Lowering& lowering, const PackingRecord& r) {
            const int n = static_cast<int>(r.first_count);
            if (!n)
                return;
            const auto p = static_cast<IntPropLevel>(r.ipl);
            IntVarArgs x(n), y(n);
            for (int i = 0; i < n; i++) {
                x[i] = rectangle_variable(lowering, r, 0, i);
                y[i] = rectangle_variable(lowering, r, 1, i);
            }
            BoolVarArgs present;
            if (r.flags & PackingFlag::optional) {
                const PackingPools& packing = lowering.store.scheduling->packing;
                present = BoolVarArgs(n);
                for (int i = 0; i < n; i++)
                    present[i] = lowering.bools[packing.presences[r.presence_first + static_cast<std::uint32_t>(i)]];
            }
            IntArgs w(n), h(n);
            if (fixed_rectangle_sizes(lowering, r, w, h))
                post_fixed_rectangles(lowering.home, r, x, w, y, h, present, p);
            else
                post_variable_rectangles(lowering, r, x, y, present, p);
        }

        /// Post multidimensional bin packing record \a r at \a index and keep
        /// its conflict bins for lower_packing_assign.
        void
        lower_multidimensional_packing(Lowering& lowering, std::uint32_t index, const PackingRecord& r) {
            const PackingPools& packing = lowering.store.scheduling->packing;
            if (index >= lowering.packing_conflicts.size())
                lowering.packing_conflicts.resize(index + 1);
            // The record stores its dimension count in offset.
            const int d = r.offset;
            IntVarArgs loads(static_cast<int>(r.first_count));
            IntVarArgs bins(static_cast<int>(r.second_count));
            IntArgs sizes(static_cast<int>(r.second_count) * d), capacities(d);
            for (int i = 0; i < loads.size(); i++)
                loads[i] = lowering.ints[packing.variables[r.variable_first + i]];
            for (int i = 0; i < bins.size(); i++)
                bins[i] = lowering.ints[packing.variables[r.variable_first + r.first_count + i]];
            for (int i = 0; i < sizes.size(); i++)
                sizes[i] = packing.values[r.value_first + i];
            for (int i = 0; i < d; i++)
                capacities[i] = packing.values[r.value_first + sizes.size() + i];
            lowering.packing_conflicts[index] =
                Gecode::bin_packing(lowering.home, d, loads, bins, sizes, capacities, static_cast<IntPropLevel>(r.ipl));
        }

        /// Post bin packing load record \a r, shifting bins with an offset
        /// to start at zero.
        void
        lower_bin_packing_load(Lowering& lowering, const PackingRecord& r) {
            Space& home = lowering.home;
            const PackingPools& packing = lowering.store.scheduling->packing;
            const int m = static_cast<int>(r.first_count);
            const int n = static_cast<int>(r.second_count);
            if (!m) {
                if (n)
                    home.fail();
                return;
            }
            IntVarArgs loads(m), bins(n), all(m + n);
            IntArgs weights(n);
            for (int i = 0; i < m; i++)
                loads[i] = all[i] = lowering.ints[packing.variables[r.variable_first + i]];
            const auto p = static_cast<IntPropLevel>(r.ipl);
            const int last = static_cast<int>(static_cast<long long>(r.offset) + m - 1);
            for (int i = 0; i < n; i++) {
                bins[i] = lowering.ints[packing.variables[r.variable_first + r.first_count + i]];
                dom(home, bins[i], r.offset, last, p);
                if (r.offset) {
                    IntVar shifted(home, 0, m - 1);
                    linear(home, IntArgs({1, -1}), IntVarArgs({bins[i], shifted}), IRT_EQ, r.offset, p);
                    bins[i] = shifted;
                }
                all[m + i] = bins[i];
                weights[i] = packing.values[r.value_first + i];
            }
            unshare(home, all, p);
            for (int i = 0; i < m; i++)
                loads[i] = all[i];
            for (int i = 0; i < n; i++)
                bins[i] = all[m + i];
            Gecode::bin_packing(home, loads, bins, weights, p);
        }

    } // namespace

    void
    lower_cumulative_scheduling(Lowering& lowering, std::uint32_t index) {
        const CumulativeSchedulingRecord& r = lowering.store.scheduling->cumulative_records[index];
        const auto ipl = static_cast<IntPropLevel>(r.ipl);
        IntVarArgs starts = cumulative_variables(lowering, r, 0);
        if (has_task_types(r)) {
            post_typed_scheduling(lowering, r, starts, ipl);
            return;
        }
        if (has_explicit_ends(r)) {
            post_explicit_end_scheduling(lowering, r, starts, ipl);
            return;
        }
        switch (r.kind) {
        case CumulativeSchedulingKind::FixedCumulative:
            post_fixed_cumulative(lowering, r, starts, ipl);
            break;
        case CumulativeSchedulingKind::OptionalCumulative:
            post_optional_cumulative(lowering, r, starts, ipl);
            break;
        case CumulativeSchedulingKind::FixedCumulatives:
            post_fixed_cumulatives(lowering, r, starts, ipl);
            break;
        case CumulativeSchedulingKind::Cumulative:
        case CumulativeSchedulingKind::Cumulatives:
        case CumulativeSchedulingKind::OptionalCumulatives:
            post_variable_cumulative(lowering, r, starts, ipl);
            break;
        case CumulativeSchedulingKind::FlexibleUnary:
        case CumulativeSchedulingKind::OptionalFlexibleUnary:
            // Without explicit ends flexible-unary-legalization rewrites these.
            GECODE_NEVER;
            break;
        }
    }

    void
    lower_unary_scheduling(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const SchedulingModule& scheduling = *lowering.store.scheduling;
        const UnarySchedulingRecord& record = scheduling.unary_records[index];
        IntVarArgs starts(static_cast<int>(record.count));
        IntArgs durations(static_cast<int>(record.count));
        for (std::uint32_t i = 0; i < record.count; i++) {
            starts[static_cast<int>(i)] = lowering.ints[scheduling.starts[record.first + i]];
            durations[static_cast<int>(i)] = scheduling.durations[record.first + i];
        }
        unshare(home, starts);
        const auto ipl = static_cast<IntPropLevel>(record.ipl);
        if (!record.optional) {
            Gecode::unary(home, starts, durations, ipl);
        } else {
            BoolVarArgs present(static_cast<int>(record.count));
            for (std::uint32_t i = 0; i < record.count; i++)
                present[static_cast<int>(i)] = lowering.bools[scheduling.presences[record.presence_first + i]];
            Gecode::unary(home, starts, durations, present, ipl);
        }
    }

    void
    lower_packing(Lowering& lowering, std::uint32_t index) {
        const PackingRecord& r = lowering.store.scheduling->packing.records[index];
        switch (r.kind) {
        case PackingKind::Multidimensional:
            lower_multidimensional_packing(lowering, index, r);
            return;
        case PackingKind::RectangleStrict:
            lower_strict_rectangles(lowering, r);
            return;
        case PackingKind::BinPackingLoad:
            lower_bin_packing_load(lowering, r);
            return;
        case PackingKind::OptionalBinPackingLoad:
        case PackingKind::Knapsack:
        case PackingKind::RectangleNonstrict:
            // packing-legalization rewrites these kinds.
            GECODE_NEVER;
            return;
        }
    }

    void
    lower_packing_assign(Lowering& lowering, std::uint32_t index) {
        const PackingPools& packing = lowering.store.scheduling->packing;
        const PackingAssignRecord& record = packing.assignments[index];
        const PackingRecord& producer = packing.records[record.producer];
        const IntSet& selected = lowering.packing_conflicts[record.producer];
        IntVarArgs variables(selected.size());
        int i = 0;
        for (IntSetValues item(selected); item(); ++item)
            variables[i++] =
                lowering.ints[packing.variables[producer.variable_first + producer.first_count + item.val()]];
        assign(lowering.home, variables, decode_int_assign(record.selection));
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
