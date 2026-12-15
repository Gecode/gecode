/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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
#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/store.hpp>
#include <gecode/model/model-internal.hpp>

#include <cstdint>
#include <limits>
#include <optional>
#include <utility>

namespace Gecode {

    namespace {

        using ModelDetail::Pool;
        using ModelDetail::SequenceSet;

        // Shape limits of a group; the whole-pass budgets are settings (passes.hh).

        /// Most tasks in an aligned group.
        constexpr std::uint32_t max_group_tasks = 64U;
        /// Most resource rows in an aligned group.
        constexpr std::size_t max_group_rows = 16U;
        /// Most tasks in a cover.
        constexpr std::size_t max_cover_size = 8U;
        /// Most covers of a group that are lifted, by duration per capacity.
        constexpr std::size_t max_group_covers = 32U;
        /// Most derived rows emitted for a group.
        constexpr std::size_t max_selected_rows = 3U;
        /// Smallest equal-demand cover; the pair scan finds pairs and triples.
        constexpr std::size_t min_equal_demand_cover = 4U;

        struct LiftedGroup {
            // Every resource row refers to these same ordered tasks.
            Pool<std::uint32_t> starts;
            Pool<int> durations;
            Pool<int> capacities;
            Pool<Pool<int>> demands;
            unsigned char ipl = 0;
        };

        /// Fixed cumulative rows, compared to suppress duplicate derived rows.
        using FixedRows = SequenceSet<std::int64_t>;

        /// Return the key in FixedRows of the fixed row over \a starts with
        /// \a durations and \a demands; the three have equal length.
        template <class Starts, class Values>
        Pool<std::int64_t>
        fixed_row_key(const Starts& starts, const Values& durations, const Values& demands, std::uint32_t capacity,
                      unsigned char ipl) {
            Pool<std::int64_t> key;
            key.reserve(3 * starts.size() + 2);
            key.append(starts.begin(), starts.end());
            key.append(durations.begin(), durations.end());
            key.append(demands.begin(), demands.end());
            key.push_back(capacity);
            key.push_back(ipl);
            return key;
        }

        bool
        lifted_feasible(const LiftedGroup& group, const Pool<std::size_t>& tasks,
                        std::size_t omitted_task = std::numeric_limits<std::size_t>::max()) {
            for (std::size_t resource = 0; resource < group.demands.size(); resource++) {
                long long sum = 0;
                for (auto task : tasks)
                    if (task != omitted_task)
                        sum += group.demands[resource][task];
                if (sum > group.capacities[resource])
                    return false;
            }
            return true;
        }

        bool
        lifted_fits(const LiftedGroup& group, std::size_t task, const Pool<int>& available) {
            bool fits = true;
            for (std::size_t resource = 0; resource < available.size(); resource++)
                fits &= group.demands[resource][task] <= available[resource];
            return fits;
        }

        int
        lifted_greedy_value(const LiftedGroup& group, const Pool<int>& coefficients, const Pool<std::size_t>& order,
                            const Pool<int>& residual) {
            int value = 0;
            auto available = residual;
            for (auto task : order) {
                if (lifted_fits(group, task, available)) {
                    value += coefficients[task];
                    for (std::size_t resource = 0; resource < available.size(); resource++)
                        available[resource] -= group.demands[resource][task];
                }
            }
            return value;
        }

        /// Exact branch and bound over the positive-coefficient tasks of a
        /// lifting proof, memoized on the next task and the residual.
        class LiftedSearch {
        public:
            LiftedSearch(const LiftedGroup& group, const Pool<int>& coefficients, const Pool<std::size_t>& tasks,
                         Pool<int>& residual, std::uint32_t state_limit, int optimum)
                : group(group), coefficients(coefficients), tasks(tasks), residual(residual), state_limit(state_limit),
                  suffix_bound(tasks.size() + 1, 0), key(1 + residual.size()), optimum(optimum) {
                // Ignoring resource limits gives an optimistic bound for each suffix.
                for (std::size_t i = tasks.size(); i--;)
                    suffix_bound[i] = suffix_bound[i + 1] + coefficients[tasks[i]];
            }
            /// Explore the tasks from \a next_item on, after a prefix of \a value.
            void
            search(std::size_t next_item, int value) {
                if (exhausted)
                    return;
                // Count before pruning; limit+1 marks an exhausted proof.
                if (++states > state_limit) {
                    exhausted = true;
                    return;
                }
                if (value + suffix_bound[next_item] <= optimum)
                    return;
                // best holds the greatest prefix value explored at each memo key.
                key[0] = static_cast<int>(next_item);
                std::ranges::copy(residual, key.begin() + 1);
                const auto [entry, added] = memo.insert(key);
                if (added) {
                    best.push_back(value);
                } else {
                    if (best[entry] >= value)
                        return;
                    best[entry] = value;
                }
                if (next_item == tasks.size()) {
                    optimum = std::max(optimum, value);
                    return;
                }

                // Residual capacities exclude the fixed task and selected prefix.
                const auto task = tasks[next_item];
                if (lifted_fits(group, task, residual)) {
                    for (std::size_t resource = 0; resource < residual.size(); resource++)
                        residual[resource] -= group.demands[resource][task];
                    search(next_item + 1, value + coefficients[task]);
                    // Restore even when the include branch exhausted the proof budget.
                    for (std::size_t resource = 0; resource < residual.size(); resource++)
                        residual[resource] += group.demands[resource][task];
                }
                search(next_item + 1, value);
            }

        private:
            const LiftedGroup& group;
            const Pool<int>& coefficients;
            const Pool<std::size_t>& tasks;
            Pool<int>& residual;
            std::uint32_t state_limit;
            Pool<int> suffix_bound;
            SequenceSet<int> memo;
            Pool<int> best;
            Pool<int> key;

        public:
            int optimum;
            std::uint64_t states = 0;
            bool exhausted = false;
        };

        // Only true certifies an exact maximum; a heuristic incumbent on false
        // cannot justify a lifted coefficient. A proof whose \a states exceed
        // \a state_limit is exhausted.
        bool
        lifted_optimum(const LiftedGroup& group, const Pool<int>& coefficients, const Pool<std::size_t>& lifted_tasks,
                       std::size_t fixed_task, std::uint32_t state_limit, int& optimum, std::uint64_t& states) {
            Pool<int> residual = group.capacities;
            for (std::size_t resource = 0; resource < residual.size(); resource++) {
                residual[resource] -= group.demands[resource][fixed_task];
                if (residual[resource] < 0)
                    return false;
            }

            Pool<std::size_t> ordered_tasks;
            for (auto task : lifted_tasks)
                if (coefficients[task] > 0)
                    ordered_tasks.push_back(task);
            std::ranges::sort(ordered_tasks, [&](auto x, auto y) {
                return coefficients[x] != coefficients[y] ? coefficients[x] > coefficients[y] : x < y;
            });

            optimum = lifted_greedy_value(group, coefficients, ordered_tasks, residual);
            // Density is coefficient over pressure sum_r d_r/max(1,residual_r).
            // Tasks without pressure come first, then decreasing density.
            Pool<double> pressures(group.starts.size(), 0.0);
            for (auto task : ordered_tasks)
                for (std::size_t resource = 0; resource < residual.size(); resource++)
                    pressures[task] +=
                        static_cast<double>(group.demands[resource][task]) / std::max(1, residual[resource]);
            auto density_order = ordered_tasks;
            std::ranges::sort(density_order, [&](auto x, auto y) {
                const bool x_free = pressures[x] == 0.0;
                const bool y_free = pressures[y] == 0.0;
                if (x_free != y_free)
                    return x_free;
                if (!x_free) {
                    const double x_density = coefficients[x] / pressures[x];
                    const double y_density = coefficients[y] / pressures[y];
                    if (x_density != y_density)
                        return x_density > y_density;
                }
                return x < y;
            });
            optimum = std::max(optimum, lifted_greedy_value(group, coefficients, density_order, residual));

            LiftedSearch search(group, coefficients, ordered_tasks, residual, state_limit, optimum);
            search.search(0, 0);
            optimum = search.optimum;
            states = search.states;
            return !search.exhausted;
        }

        struct LiftedCandidate {
            Pool<int> coefficients;
            int capacity;
            long long score;
        };

        Pool<LiftedCandidate>
        select_lifted_rows(Pool<LiftedCandidate> candidates, const Pool<int>& durations) {
            Pool<LiftedCandidate> selected;
            ModelDetail::BitPool covered(durations.size(), false);
            while (!candidates.empty() && selected.size() < max_selected_rows) {
                std::size_t best = 0;
                long long best_new = 0;
                for (std::size_t task = 0; task < durations.size(); task++)
                    if (!covered[task] && candidates[0].coefficients[task] > 0)
                        best_new += durations[task];
                for (std::size_t i = 1; i < candidates.size(); i++) {
                    long long fresh = 0;
                    for (std::size_t task = 0; task < durations.size(); task++)
                        if (!covered[task] && candidates[i].coefficients[task] > 0)
                            fresh += durations[task];
                    const auto left = candidates[i].score * candidates[best].capacity;
                    const auto right = candidates[best].score * candidates[i].capacity;
                    if (left > right || (left == right && (fresh > best_new ||
                                                           (fresh == best_new && candidates[i].coefficients <
                                                                                     candidates[best].coefficients)))) {
                        best = i;
                        best_new = fresh;
                    }
                }
                for (std::size_t task = 0; task < durations.size(); task++)
                    if (candidates[best].coefficients[task] > 0)
                        covered.set(task, true);
                selected.push_back(std::move(candidates[best]));
                std::move(candidates.begin() + best + 1, candidates.end(), candidates.begin() + best);
                candidates.pop_back();
            }
            return selected;
        }

        /// A cumulative row in the supported class, before grouping.
        struct AlignedRow {
            Pool<std::uint32_t> starts;
            Pool<int> durations, demands;
            int capacity;
            unsigned char ipl;
        };

        /// Return \a row of \a s when its shape is in the supported class:
        /// distinct starts, and fixed positive durations, fixed demands and a
        /// fixed positive capacity that each demand fits.
        std::optional<AlignedRow>
        aligned_row(const ModelDetail::Store& s, const ModelDetail::CumulativeSchedulingRecord& row) {
            if (row.kind != ModelDetail::CumulativeSchedulingKind::Cumulative || ModelDetail::has_explicit_ends(row) ||
                ModelDetail::has_task_types(row) || row.count < 2 || row.count > max_group_tasks)
                return std::nullopt;
            const auto& variables = s.scheduling->cumulative_variables;
            AlignedRow aligned{Pool<std::uint32_t>(variables.begin() + row.variable_first,
                                                   variables.begin() + row.variable_first + row.count),
                               Pool<int>(row.count), Pool<int>(row.count), 0, row.ipl};
            Pool<std::uint32_t> sorted_starts = aligned.starts;
            std::ranges::sort(sorted_starts);
            if (std::ranges::adjacent_find(sorted_starts) != sorted_starts.end())
                return std::nullopt;
            for (std::uint32_t i = 0; i < row.count; i++) {
                const auto& duration = s.int_domains[variables[row.variable_first + row.count + i]];
                const auto& demand = s.int_domains[variables[row.variable_first + 2 * row.count + i]];
                if (duration.min != duration.max || duration.min <= 0 || demand.min != demand.max || demand.min < 0)
                    return std::nullopt;
                aligned.durations[i] = duration.min;
                aligned.demands[i] = demand.min;
            }
            const auto& capacity = s.int_domains[row.capacity];
            if (capacity.min != capacity.max || capacity.min <= 0)
                return std::nullopt;
            for (int demand : aligned.demands)
                if (demand > capacity.min)
                    return std::nullopt;
            aligned.capacity = capacity.min;
            return aligned;
        }

        /// Return the aligned groups of the cumulative rows of \a s, ordered
        /// lexicographically by their ordered starts. Rows outside the
        /// supported class, and starts whose rows disagree on durations or
        /// level, form no group.
        Pool<LiftedGroup>
        aligned_groups(const ModelDetail::Store& s) {
            Pool<AlignedRow> rows;
            for (const auto& operation : s.operations)
                if (operation.kind == ModelDetail::OperationKind::CumulativeScheduling)
                    if (auto row = aligned_row(s, s.scheduling->cumulative_records[operation.index]))
                        rows.push_back(std::move(*row));
            // Rows with equal starts stay in stream order.
            Pool<std::uint32_t> order(rows.size());
            for (std::uint32_t i = 0; i < order.size(); i++)
                order[i] = i;
            std::ranges::stable_sort(order,
                                     [&](std::uint32_t x, std::uint32_t y) { return rows[x].starts < rows[y].starts; });
            Pool<LiftedGroup> groups;
            for (std::size_t first = 0, last = 0; first < order.size(); first = last) {
                const AlignedRow& leader = rows[order[first]];
                bool aligned = true;
                for (last = first; last < order.size() && rows[order[last]].starts == leader.starts; last++)
                    aligned &= rows[order[last]].durations == leader.durations && rows[order[last]].ipl == leader.ipl;
                if (!aligned)
                    continue;
                LiftedGroup& group = groups.emplace_back();
                group.starts = leader.starts;
                group.durations = leader.durations;
                group.ipl = leader.ipl;
                for (std::size_t i = first; i < last; i++) {
                    group.demands.push_back(rows[order[i]].demands);
                    group.capacities.push_back(rows[order[i]].capacity);
                }
            }
            return groups;
        }

        /// Return the fixed cumulative rows of \a scheduling.
        FixedRows
        existing_fixed_rows(const ModelDetail::SchedulingModule& scheduling) {
            FixedRows rows;
            for (const auto& old : scheduling.cumulative_records) {
                if (old.kind != ModelDetail::CumulativeSchedulingKind::FixedCumulative)
                    continue;
                const auto* const variables = scheduling.cumulative_variables.begin() + old.variable_first;
                const auto* const values = scheduling.cumulative_values.begin() + old.value_first;
                const auto count = static_cast<std::size_t>(old.count);
                rows.insert(fixed_row_key(std::span<const std::uint32_t>(variables, count),
                                          std::span<const int>(values, count),
                                          std::span<const int>(values + count, count), old.capacity, old.ipl));
            }
            return rows;
        }

        /// Work spent from the whole-pass budgets of \a limits.
        struct LiftedWork {
            const ModelDetail::LiftedCumulativeSettings& limits;
            std::uint32_t cover_checks = 0, proof_calls = 0;
            bool cover_exhausted = false;
        };

        /// Return \a count, saturated to a 32-bit counter.
        std::uint32_t
        saturated(std::uint64_t count) {
            return static_cast<std::uint32_t>(
                std::min<std::uint64_t>(count, std::numeric_limits<std::uint32_t>::max()));
        }

        /// Count one cover check; return false once the cover budget is spent.
        bool
        cover_step(LiftedWork& work, ModelDetail::CompileDiagnostics& report) {
            if (work.cover_checks >= work.limits.cover_checks) {
                if (!work.cover_exhausted) {
                    work.cover_exhausted = true;
                    report.lifted_cumulative_cover_budget_exits++;
                }
                return false;
            }
            ++work.cover_checks;
            return true;
        }

        /// Add \a cover to \a covers if it is a new minimal cover of \a group.
        void
        add_cover(const LiftedGroup& group, LiftedWork& work, ModelDetail::CompileDiagnostics& report,
                  SequenceSet<std::size_t>& covers, Pool<std::size_t> cover) {
            std::ranges::sort(cover);
            if (cover.size() > max_cover_size || covers.find(cover) != SequenceSet<std::size_t>::absent)
                return;
            if (!cover_step(work, report) || lifted_feasible(group, cover))
                return;
            for (auto task : cover)
                if (!cover_step(work, report) || !lifted_feasible(group, cover, task))
                    return;
            covers.insert(cover);
        }

        /**
         * Return the minimal covers of \a group that are lifted: task sets
         * whose demands exceed a capacity while every proper subset fits,
         * found from pairs, best third tasks and equal-demand buckets, ordered
         * by total duration per capacity and limited to max_group_covers.
         */
        Pool<Pool<std::size_t>>
        group_covers(const LiftedGroup& group, LiftedWork& work, ModelDetail::CompileDiagnostics& report) {
            SequenceSet<std::size_t> covers;
            const std::size_t task_count = group.starts.size();
            for (std::size_t resource = 0; resource < group.demands.size() && !work.cover_exhausted; resource++) {
                const auto& row = group.demands[resource];
                const int capacity = group.capacities[resource];
                for (std::size_t left = 0; left < task_count; left++) {
                    for (std::size_t right = left + 1; right < task_count; right++) {
                        if (!cover_step(work, report))
                            break;
                        const long long pair = static_cast<long long>(row[left]) + row[right];
                        if (pair > capacity) {
                            add_cover(group, work, report, covers, {left, right});
                            continue;
                        }
                        std::size_t third = task_count;
                        for (std::size_t task = 0; task < task_count; task++) {
                            if (task != left && task != right) {
                                if (!cover_step(work, report))
                                    break;
                                if (row[task] <= capacity - pair)
                                    continue;
                                if (third == task_count || group.durations[task] > group.durations[third] ||
                                    (group.durations[task] == group.durations[third] && task < third))
                                    third = task;
                            }
                        }
                        if (third != task_count)
                            add_cover(group, work, report, covers, {left, right, third});
                    }
                }
                // Buckets of the tasks with equal positive demand, by increasing
                // demand.
                Pool<std::size_t> demanding;
                for (std::size_t task = 0; task < task_count; task++) {
                    if (!cover_step(work, report))
                        break;
                    if (row[task] > 0)
                        demanding.push_back(task);
                }
                std::ranges::stable_sort(demanding, [&](auto x, auto y) { return row[x] < row[y]; });
                for (std::size_t first = 0, last = 0; first < demanding.size(); first = last) {
                    const int demand = row[demanding[first]];
                    last = first + 1;
                    while (last < demanding.size() && row[demanding[last]] == demand)
                        ++last;
                    const auto cover_size = static_cast<std::size_t>(capacity / demand) + 1U;
                    if (cover_size < min_equal_demand_cover || cover_size > max_cover_size || cover_size > last - first)
                        continue;
                    Pool<std::size_t> tasks(demanding.begin() + first, demanding.begin() + last);
                    std::ranges::sort(tasks, [&](auto x, auto y) {
                        return group.durations[x] != group.durations[y] ? group.durations[x] > group.durations[y]
                                                                        : x < y;
                    });
                    add_cover(group, work, report, covers,
                              Pool<std::size_t>(tasks.begin(), tasks.begin() + cover_size));
                    add_cover(group, work, report, covers, Pool<std::size_t>(tasks.end() - cover_size, tasks.end()));
                }
            }
            Pool<Pool<std::size_t>> ordered;
            ordered.reserve(covers.size());
            for (std::uint32_t i = 0; i < covers.size(); i++)
                ordered.emplace_back(covers[i].begin(), covers[i].end());
            std::ranges::sort(ordered, [&](const auto& a, const auto& b) {
                long long a_duration = 0, b_duration = 0;
                for (auto task : a)
                    a_duration += group.durations[task];
                for (auto task : b)
                    b_duration += group.durations[task];
                const auto left = a_duration * static_cast<long long>(b.size() - 1);
                const auto right = b_duration * static_cast<long long>(a.size() - 1);
                return left != right ? left > right : a < b;
            });
            if (ordered.size() > max_group_covers)
                ordered.truncate(max_group_covers);
            return ordered;
        }

        /**
         * Lift each of \a covers of \a group into a candidate row by exact
         * sequential lifting, shortest remaining task first. Return the proved
         * candidates that no source row dominates, without duplicates.
         */
        Pool<LiftedCandidate>
        lift_covers(const LiftedGroup& group, const Pool<Pool<std::size_t>>& covers, LiftedWork& work,
                    ModelDetail::CompileDiagnostics& report) {
            const std::size_t task_count = group.starts.size();
            Pool<LiftedCandidate> candidates;
            for (const auto& cover : covers) {
                LiftedCandidate candidate{Pool<int>(task_count, 0), static_cast<int>(cover.size() - 1), 0};
                Pool<std::size_t> lifted_tasks = cover, remaining_tasks;
                for (auto task : cover)
                    candidate.coefficients[task] = 1;
                for (std::size_t task = 0; task < task_count; task++)
                    if (!candidate.coefficients[task])
                        remaining_tasks.push_back(task);
                std::ranges::sort(remaining_tasks, [&](auto x, auto y) {
                    return group.durations[x] != group.durations[y] ? group.durations[x] < group.durations[y] : x < y;
                });
                bool proved = true, budget_rejected = false;
                for (auto task : remaining_tasks) {
                    if (work.proof_calls >= work.limits.proofs) {
                        proved = false;
                        budget_rejected = true;
                        break;
                    }
                    ++work.proof_calls;
                    int optimum = 0;
                    std::uint64_t states = 0;
                    const bool optimal = lifted_optimum(group, candidate.coefficients, lifted_tasks, task,
                                                        work.limits.proof_states, optimum, states);
                    report.lifted_cumulative_proof_states =
                        saturated(std::uint64_t{report.lifted_cumulative_proof_states} + states);
                    report.lifted_cumulative_max_proof_states =
                        std::max(report.lifted_cumulative_max_proof_states, saturated(states));
                    if (!optimal) {
                        proved = false;
                        budget_rejected = states > work.limits.proof_states;
                        break;
                    }
                    candidate.coefficients[task] = candidate.capacity - optimum;
                    lifted_tasks.push_back(task);
                }
                if (!proved) {
                    if (budget_rejected)
                        report.lifted_cumulative_budget_rejections++;
                    else
                        report.lifted_cumulative_proof_failures++;
                    continue;
                }
                bool dominated = false;
                for (std::size_t resource = 0; resource < group.demands.size(); resource++)
                    if (group.capacities[resource] <= candidate.capacity) {
                        bool all = true;
                        for (std::size_t task = 0; task < task_count; task++)
                            all &= group.demands[resource][task] >= candidate.coefficients[task];
                        dominated |= all;
                    }
                if (dominated)
                    continue;
                bool duplicate = false;
                for (const auto& other : candidates)
                    duplicate |= other.capacity == candidate.capacity && other.coefficients == candidate.coefficients;
                if (duplicate)
                    continue;
                for (std::size_t task = 0; task < task_count; task++)
                    candidate.score += static_cast<long long>(group.durations[task]) * candidate.coefficients[task];
                candidates.push_back(std::move(candidate));
            }
            return candidates;
        }

        /// Append \a candidate of \a group to \a s as a fixed cumulative row
        /// unless \a fixed_rows already holds an equal row.
        void
        append_fixed_row(ModelDetail::Store& s, const LiftedGroup& group, const LiftedCandidate& candidate,
                         FixedRows& fixed_rows, ModelDetail::CompileDiagnostics& report) {
            auto& scheduling = *s.scheduling;
            const std::size_t task_count = group.starts.size();
            if (!fixed_rows
                     .insert(fixed_row_key(group.starts, group.durations, candidate.coefficients,
                                           static_cast<std::uint32_t>(candidate.capacity), group.ipl))
                     .second)
                return;
            ModelDetail::require_index_room(scheduling.cumulative_variables.size(), task_count,
                                            "lifted-cumulative variable");
            ModelDetail::require_index_room(scheduling.cumulative_values.size(), 2U * task_count,
                                            "lifted-cumulative value");
            ModelDetail::require_index_room(scheduling.cumulative_records.size(), 1, "lifted-cumulative record");
            ModelDetail::require_index_room(s.operations.size(), 1, "lifted-cumulative operation");
            ModelDetail::CumulativeSchedulingRecord row{};
            row.variable_first = static_cast<std::uint32_t>(scheduling.cumulative_variables.size());
            row.value_first = static_cast<std::uint32_t>(scheduling.cumulative_values.size());
            row.count = static_cast<std::uint32_t>(task_count);
            row.capacity = static_cast<std::uint32_t>(candidate.capacity);
            row.kind = ModelDetail::CumulativeSchedulingKind::FixedCumulative;
            row.upper = 1;
            row.ipl = group.ipl;
            scheduling.cumulative_variables.append(group.starts.begin(), group.starts.end());
            scheduling.cumulative_values.append(group.durations.begin(), group.durations.end());
            scheduling.cumulative_values.append(candidate.coefficients.begin(), candidate.coefficients.end());
            const auto index = static_cast<std::uint32_t>(scheduling.cumulative_records.size());
            scheduling.cumulative_records.push_back(row);
            s.operations.push_back({index, ModelDetail::OperationKind::CumulativeScheduling});
            report.lifted_cumulative_constraints++;
        }

    } // namespace

    /**
     * Add lifted cover rows to aligned cumulative groups: rows over the same
     * ordered starts with fixed durations, demands and capacities. Source
     * rows are retained and derived fixed rows are appended at the end.
     *
     * The inference follows:
     *   Konstantin Sidorov. On Inferring Cumulative Constraints. CP 2026.
     */
    void
    ModelDetail::ModelOptimizer::lifted_cumulative(Store& s, CompileDiagnostics& report,
                                                   const LiftedCumulativeSettings& settings) {
        if (!s.scheduling)
            return;
        const auto groups = aligned_groups(s);
        auto fixed_rows = existing_fixed_rows(*s.scheduling);
        LiftedWork work{settings};
        // Groups and covers use lexicographic key order. Once either whole-pass
        // budget is spent, later work in that order is rejected deterministically.
        for (const LiftedGroup& group : groups) {
            if (group.demands.size() < 2 || group.demands.size() > max_group_rows)
                continue;
            report.lifted_cumulative_groups++;
            const auto covers = group_covers(group, work, report);
            report.lifted_cumulative_covers += static_cast<std::uint32_t>(covers.size());
            const auto selected = select_lifted_rows(lift_covers(group, covers, work, report), group.durations);
            for (const auto& candidate : selected)
                append_fixed_row(s, group, candidate, fixed_rows, report);
        }
    }

} // namespace Gecode

// STATISTICS: model-any
