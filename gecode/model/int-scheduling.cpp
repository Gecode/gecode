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
#include <gecode/model/flatzinc.hh>
#include <gecode/model/posting-internal.hpp>
#include <optional>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace {
        void
        record_unary(Model& model, std::span<const IntRef> starts, const IntArgs& durations,
                     std::optional<std::span<const BoolRef>> presences, IntPropLevel ipl) {
            const char* where = presences ? "unary(Model,optional)" : "unary(Model)";
            ModelDetail::Store& s = construction_store(Access::store(model), where);
            if (starts.size() != static_cast<std::size_t>(durations.size()) ||
                (presences && presences->size() != starts.size()))
                throw Int::ArgumentSizeMismatch(where);
            if (starts.size() > std::numeric_limits<std::uint32_t>::max())
                throw ModelLimitExceeded(std::string(where) + ": too many tasks");
            validate_propagation_level(ipl, where);
            for (std::size_t i = 0; i < starts.size(); i++) {
                validate_int(s, starts[i].id(), where);
                Int::Limits::nonnegative(durations[static_cast<int>(i)], where);
                const auto& domain = s.int_domains[handle_index(starts[i].id())];
                Int::Limits::check(static_cast<long long>(domain.max) + durations[static_cast<int>(i)], where);
                if (presences)
                    validate_bool(s, (*presences)[i].id(), where);
            }
            ModelDetail::StoreEdit edit(s, where);
            auto& scheduling = edit.family(s.scheduling);
            // Starts and durations run parallel.
            const std::uint32_t first = edit.reserve(scheduling.starts, starts.size());
            (void)edit.reserve(scheduling.durations, starts.size());
            const std::uint32_t presence_first = edit.reserve(scheduling.presences, presences ? presences->size() : 0);
            for (std::size_t i = 0; i < starts.size(); i++) {
                scheduling.starts.push_back(handle_index(starts[i].id()));
                scheduling.durations.push_back(durations[static_cast<int>(i)]);
                if (presences)
                    scheduling.presences.push_back(handle_index((*presences)[i].id()));
            }
            const std::uint32_t record = edit.reserve(scheduling.unary_records, 1);
            scheduling.unary_records.push_back({first,
                                                presence_first,
                                                static_cast<std::uint32_t>(starts.size()),
                                                static_cast<unsigned char>(presences ? 1U : 0U),
                                                static_cast<unsigned char>(ipl),
                                                {0, 0}});
            (void)edit.append_operation(ModelDetail::OperationKind::UnaryScheduling, record);
            edit.commit();
        }
    } // namespace

    void
    unary(Model& m, const Model::IntExprArgs& s, const IntArgs& d, IntPropLevel p) {
        record_unary(m, view(ModelDetail::IntIdentity::extract(s, "unary(Model)")), d, std::nullopt, p);
    }
    void
    unary(Model& m, const Model::IntExprArgs& s, const IntArgs& d, const Model::BoolExprArgs& present, IntPropLevel p) {
        const char* where = "unary(Model,optional)";
        const auto presences = ModelDetail::BoolIdentity::extract(present, where);
        record_unary(m, view(ModelDetail::IntIdentity::extract(s, where)), d, view(presences), p);
    }

    namespace {
        /// Append the identities of \a variables to \a pool.
        void
        append_variables(ModelDetail::Pool<std::uint32_t>& pool, std::span<const IntRef> variables) {
            for (IntRef x : variables)
                pool.push_back(handle_index(x.id()));
        }

        void
        record_cumulative(ModelDetail::CumulativeSchedulingKind kind, Model& model, std::span<const IntRef> starts,
                          std::span<const IntRef> durations, std::span<const IntRef> resources,
                          std::optional<std::span<const IntRef>> machines, const IntArgs* fixed_durations,
                          const IntArgs* fixed_resources, const IntArgs* fixed_machines,
                          std::optional<std::span<const BoolRef>> presences, const IntArgs* capacities,
                          const IntRef* capacity, int fixed_capacity, bool upper, IntPropLevel ipl, const char* where) {
            auto& s = construction_store(Access::store(model), where);
            const std::size_t n = starts.size();
            if ((fixed_durations ? static_cast<std::size_t>(fixed_durations->size()) : durations.size()) != n ||
                (fixed_resources ? static_cast<std::size_t>(fixed_resources->size()) : resources.size()) != n ||
                (machines && machines->size() != n) ||
                (fixed_machines && std::cmp_not_equal(fixed_machines->size(), n)) ||
                (presences && presences->size() != n))
                throw Int::ArgumentSizeMismatch(where);
            if (n > UINT32_MAX)
                throw ModelLimitExceeded(std::string(where) + ": too many tasks for operand storage");
            validate_propagation_level(ipl, where);
            for (std::size_t i = 0; i < n; i++) {
                validate_int(s, starts[i].id(), where);
                if (fixed_durations) {
                    Int::Limits::nonnegative((*fixed_durations)[static_cast<int>(i)], where);
                    Int::Limits::check(static_cast<long long>(s.int_domains[handle_index(starts[i].id())].max) +
                                           (*fixed_durations)[static_cast<int>(i)],
                                       where);
                } else {
                    validate_int(s, durations[i].id(), where);
                    const auto& dd = s.int_domains[handle_index(durations[i].id())];
                    Int::Limits::nonnegative(dd.min, where);
                    Int::Limits::check(static_cast<long long>(s.int_domains[handle_index(starts[i].id())].max) + dd.max,
                                       where);
                }
                if (fixed_resources) {
                    if (kind != ModelDetail::CumulativeSchedulingKind::FixedCumulatives)
                        Int::Limits::nonnegative((*fixed_resources)[static_cast<int>(i)], where);
                    else
                        Int::Limits::check((*fixed_resources)[static_cast<int>(i)], where);
                } else {
                    validate_int(s, resources[i].id(), where);
                    if (kind == ModelDetail::CumulativeSchedulingKind::Cumulative)
                        Int::Limits::nonnegative(s.int_domains[handle_index(resources[i].id())].min, where);
                }
                if (machines)
                    validate_int(s, (*machines)[i].id(), where);
                if (fixed_machines && capacities &&
                    ((*fixed_machines)[static_cast<int>(i)] < 0 ||
                     (*fixed_machines)[static_cast<int>(i)] >= capacities->size()))
                    throw ModelOutOfRange(std::string(where) + ": machine outside capacity indices");
                if (presences)
                    validate_bool(s, (*presences)[i].id(), where);
            }
            if (capacity) {
                validate_int(s, capacity->id(), where);
                if (n)
                    Int::Limits::nonnegative(s.int_domains[handle_index(capacity->id())].min, where);
            } else if (!capacities) {
                Int::Limits::nonnegative(fixed_capacity, where);
            }
            if (capacities && capacities->size() == 0 && n)
                throw Int::TooFewArguments(where);
            if (capacities)
                for (int capacity : *capacities)
                    Int::Limits::check(capacity, where);
            const std::size_t variable_width =
                n + (fixed_durations ? 0U : n) + (fixed_resources ? 0U : n) + (machines ? n : 0U);
            const std::size_t value_width = (fixed_durations ? n : 0) + (fixed_resources ? n : 0) +
                                            (fixed_machines ? n : 0) +
                                            (capacities ? static_cast<std::size_t>(capacities->size()) : 0);
            ModelDetail::StoreEdit edit(s, where);
            auto& scheduling = edit.family(s.scheduling);
            const std::uint32_t variable_first = edit.reserve(scheduling.cumulative_variables, variable_width);
            append_variables(scheduling.cumulative_variables, starts);
            if (!fixed_durations)
                append_variables(scheduling.cumulative_variables, durations);
            if (!fixed_resources)
                append_variables(scheduling.cumulative_variables, resources);
            if (machines)
                append_variables(scheduling.cumulative_variables, *machines);
            const std::uint32_t value_first = edit.reserve(scheduling.cumulative_values, value_width);
            for (const IntArgs* values : {fixed_durations, fixed_resources, fixed_machines, capacities})
                if (values)
                    for (int x : *values)
                        scheduling.cumulative_values.push_back(x);
            const std::uint32_t presence_first = edit.reserve(scheduling.presences, presences ? n : 0);
            if (presences)
                for (auto x : *presences)
                    scheduling.presences.push_back(handle_index(x.id()));
            const std::uint32_t record = edit.reserve(scheduling.cumulative_records, 1);
            scheduling.cumulative_records.push_back(
                {variable_first, value_first, presence_first, static_cast<std::uint32_t>(n),
                 capacities ? static_cast<std::uint32_t>(capacities->size()) : 0U,
                 capacity ? handle_index(capacity->id()) : static_cast<std::uint32_t>(fixed_capacity), kind,
                 static_cast<unsigned char>(upper), static_cast<unsigned char>(ipl), 0});
            (void)edit.append_operation(ModelDetail::OperationKind::CumulativeScheduling, record);
            edit.commit();
        }
        /// Record a FlexibleUnary, or with \a presences an OptionalFlexibleUnary,
        /// over \a starts and variable \a durations.
        void
        record_flexible_unary(Model& model, std::span<const IntRef> starts, std::span<const IntRef> durations,
                              std::optional<std::span<const BoolRef>> presences, IntPropLevel ipl) {
            const char* where = presences ? "gecode_schedule_unary(Model,optional)" : "gecode_schedule_unary(Model)";
            auto& s = construction_store(Access::store(model), where);
            const std::size_t n = starts.size();
            if (durations.size() != n || (presences && presences->size() != n))
                throw Int::ArgumentSizeMismatch(where);
            if (n > UINT32_MAX / 2U)
                throw ModelLimitExceeded(std::string(where) + ": too many tasks");
            validate_propagation_level(ipl, where);
            for (std::size_t i = 0; i < n; i++) {
                validate_int(s, starts[i].id(), where);
                validate_int(s, durations[i].id(), where);
                const auto& duration = s.int_domains[handle_index(durations[i].id())];
                Int::Limits::nonnegative(duration.min, where);
                Int::Limits::check(
                    static_cast<long long>(s.int_domains[handle_index(starts[i].id())].max) + duration.max, where);
                if (presences)
                    validate_bool(s, (*presences)[i].id(), where);
            }
            ModelDetail::StoreEdit edit(s, where);
            auto& scheduling = edit.family(s.scheduling);
            // The starts are followed by the durations.
            const std::uint32_t variable_first = edit.reserve(scheduling.cumulative_variables, 2U * n);
            for (auto x : starts)
                scheduling.cumulative_variables.push_back(handle_index(x.id()));
            for (auto x : durations)
                scheduling.cumulative_variables.push_back(handle_index(x.id()));
            const std::uint32_t presence_first = edit.reserve(scheduling.presences, presences ? n : 0);
            if (presences)
                for (auto x : *presences)
                    scheduling.presences.push_back(handle_index(x.id()));
            const std::uint32_t value_first = static_cast<std::uint32_t>(scheduling.cumulative_values.size());
            const std::uint32_t record = edit.reserve(scheduling.cumulative_records, 1);
            scheduling.cumulative_records.push_back(
                {variable_first, value_first, presence_first, static_cast<std::uint32_t>(n), 0, 0,
                 presences ? ModelDetail::CumulativeSchedulingKind::OptionalFlexibleUnary
                           : ModelDetail::CumulativeSchedulingKind::FlexibleUnary,
                 1, static_cast<unsigned char>(ipl), 0});
            (void)edit.append_operation(ModelDetail::OperationKind::CumulativeScheduling, record);
            edit.commit();
        }
    } // namespace

    // FlatZinc frontend entry points declared in <gecode/model/flatzinc.hh>.
    void
    gecode_schedule_unary(Model& m, const Model::IntExprArgs& s, const Model::IntExprArgs& d, IntPropLevel p) {
        const char* where = "gecode_schedule_unary(Model)";
        record_flexible_unary(m, view(ModelDetail::IntIdentity::extract(s, where)),
                              view(ModelDetail::IntIdentity::extract(d, where)), std::nullopt, p);
    }
    void
    gecode_schedule_unary(Model& m, const Model::IntExprArgs& s, const Model::IntExprArgs& d,
                          const Model::BoolExprArgs& present, IntPropLevel p) {
        const char* where = "gecode_schedule_unary(Model,optional)";
        const auto presences = ModelDetail::BoolIdentity::extract(present, where);
        record_flexible_unary(m, view(ModelDetail::IntIdentity::extract(s, where)),
                              view(ModelDetail::IntIdentity::extract(d, where)), view(presences), p);
    }

    void
    cumulative(Model& m, const Model::IntExpr& c, const Model::IntExprArgs& s, const Model::IntExprArgs& d,
               const Model::IntExprArgs& u, IntPropLevel p) {
        const char* where = "cumulative(Model)";
        const IntRef capacity = ModelDetail::IntIdentity::extract(c, where);
        record_cumulative(
            ModelDetail::CumulativeSchedulingKind::Cumulative, m, view(ModelDetail::IntIdentity::extract(s, where)),
            view(ModelDetail::IntIdentity::extract(d, where)), view(ModelDetail::IntIdentity::extract(u, where)),
            std::nullopt, nullptr, nullptr, nullptr, std::nullopt, nullptr, &capacity, 0, true, p, where);
    }
    void
    cumulatives(Model& m, const Model::IntExprArgs& machine, const Model::IntExprArgs& s, const Model::IntExprArgs& d,
                const Model::IntExprArgs& u, const IntArgs& c, bool at_most, IntPropLevel p) {
        const char* where = "cumulatives(Model)";
        const auto machines = ModelDetail::IntIdentity::extract(machine, where);
        record_cumulative(
            ModelDetail::CumulativeSchedulingKind::Cumulatives, m, view(ModelDetail::IntIdentity::extract(s, where)),
            view(ModelDetail::IntIdentity::extract(d, where)), view(ModelDetail::IntIdentity::extract(u, where)),
            view(machines), nullptr, nullptr, nullptr, std::nullopt, &c, nullptr, 0, at_most, p, where);
    }
    void
    cumulatives(Model& m, const Model::IntExprArgs& machine, const Model::IntExprArgs& s, const Model::IntExprArgs& d,
                const Model::IntExprArgs& u, const IntArgs& c, bool at_most, const Model::BoolExprArgs& q,
                IntPropLevel p) {
        const char* where = "cumulatives(Model,optional)";
        const auto machines = ModelDetail::IntIdentity::extract(machine, where);
        const auto presences = ModelDetail::BoolIdentity::extract(q, where);
        record_cumulative(ModelDetail::CumulativeSchedulingKind::OptionalCumulatives, m,
                          view(ModelDetail::IntIdentity::extract(s, where)),
                          view(ModelDetail::IntIdentity::extract(d, where)),
                          view(ModelDetail::IntIdentity::extract(u, where)), view(machines), nullptr, nullptr, nullptr,
                          view(presences), &c, nullptr, 0, at_most, p, where);
    }
    void
    cumulatives(Model& m, const IntArgs& machine, const Model::IntExprArgs& s, const IntArgs& d, const IntArgs& u,
                const IntArgs& c, bool at_most, IntPropLevel p) {
        const char* where = "cumulatives(Model)";
        record_cumulative(ModelDetail::CumulativeSchedulingKind::FixedCumulatives, m,
                          view(ModelDetail::IntIdentity::extract(s, where)), {}, {}, std::nullopt, &d, &u, &machine,
                          std::nullopt, &c, nullptr, 0, at_most, p, where);
    }

    namespace {
        /**
         * Return the capacity variable for \a capacity: its identity, or for
         * a constant a fixed auxiliary, which native cumulative posts as that
         * constant. Call it after the other checks, so that a rejected
         * posting adds no auxiliary.
         */
        IntRef
        capacity_variable(Model& m, const Model::IntExpr& capacity, const char* where) {
            const ModelDetail::IntOperand operand = ModelDetail::IntIdentity::operand(capacity, where);
            if (!operand.constant)
                return ModelDetail::IntIdentity::from_id(operand.id);
            Int::Limits::nonnegative(operand.value, where);
            return ModelDetail::IntIdentity::require(m.int_aux(operand.value, operand.value), where);
        }

        /// Return the constant \a capacity, or nothing for a variable.
        std::optional<int>
        constant_capacity(const Model::IntExpr& capacity, const char* where) {
            const ModelDetail::IntOperand operand = ModelDetail::IntIdentity::operand(capacity, where);
            return operand.constant ? std::optional<int>(operand.value) : std::nullopt;
        }

        /**
         * Native typed tasks, borrowed from the caller: a task type, a
         * flexible time and a fixed time per task, and a presence per task
         * unless \a presences is absent.
         */
        struct TypedTasks {
            const TaskTypeArgs& types;
            std::span<const IntRef> flex;
            const IntArgs& fix;
            std::optional<std::span<const BoolRef>> presences;
        };

        /// Return \a n task types with fixed processing times.
        TaskTypeArgs
        processing_types(int n) {
            TaskTypeArgs types(n);
            for (int i = 0; i < n; i++)
                types[i] = TT_FIXED_PROCESSING;
            return types;
        }

        /**
         * Record \a tasks on a unary resource, or with \a resources on a
         * cumulative resource of \a capacity when \a resources is not null.
         * The checks are those of native posting, against the declared
         * domains.
         */
        void
        record_typed_tasks(Model& m, const TypedTasks& tasks, const IntArgs* resources, const Model::IntExpr* capacity,
                           IntPropLevel ipl, const char* where) {
            ModelDetail::Store& s = construction_store(Access::store(m), where);
            const std::size_t n = tasks.flex.size();
            if (std::cmp_not_equal(tasks.types.size(), n) || std::cmp_not_equal(tasks.fix.size(), n) ||
                (resources && std::cmp_not_equal(resources->size(), n)) ||
                (tasks.presences && tasks.presences->size() != n))
                throw Int::ArgumentSizeMismatch(where);
            if (n > std::numeric_limits<std::uint32_t>::max() / 3U)
                throw ModelLimitExceeded(std::string(where) + ": too many tasks");
            validate_propagation_level(ipl, where);
            for (std::size_t i = 0; i < n; i++) {
                const int task = static_cast<int>(i);
                validate_int(s, tasks.flex[i].id(), where);
                // Native cumulative requires every fixed time to be nonnegative.
                if (resources || tasks.types[task] == TT_FIXED_PROCESSING)
                    Int::Limits::nonnegative(tasks.fix[task], where);
                else
                    Int::Limits::check(tasks.fix[task], where);
                const auto& domain = s.int_domains[handle_index(tasks.flex[i].id())];
                Int::Limits::check(static_cast<long long>(domain.max) + tasks.fix[task], where);
                if (resources)
                    Int::Limits::nonnegative((*resources)[task], where);
                if (tasks.presences)
                    validate_bool(s, (*tasks.presences)[i].id(), where);
            }
            std::uint32_t limit = 0;
            if (capacity) {
                const IntRef variable = capacity_variable(m, *capacity, where);
                validate_int(s, variable.id(), where);
                limit = handle_index(variable.id());
            }
            ModelDetail::StoreEdit edit(s, where);
            auto& scheduling = edit.family(s.scheduling);
            const std::uint32_t variable_first = edit.reserve(scheduling.cumulative_variables, n);
            for (IntRef x : tasks.flex)
                scheduling.cumulative_variables.push_back(handle_index(x.id()));
            // The fixed times, the task types and the resources.
            const std::uint32_t value_first = edit.reserve(scheduling.cumulative_values, (resources ? 3U : 2U) * n);
            for (int x : tasks.fix)
                scheduling.cumulative_values.push_back(x);
            for (TaskType type : tasks.types)
                scheduling.cumulative_values.push_back(std::to_underlying(type));
            if (resources)
                for (int x : *resources)
                    scheduling.cumulative_values.push_back(x);
            const std::uint32_t presence_first = edit.reserve(scheduling.presences, tasks.presences ? n : 0);
            if (tasks.presences)
                for (BoolRef x : *tasks.presences)
                    scheduling.presences.push_back(handle_index(x.id()));
            using Kind = ModelDetail::CumulativeSchedulingKind;
            const Kind kind = resources ? (tasks.presences ? Kind::OptionalCumulative : Kind::Cumulative)
                                        : (tasks.presences ? Kind::OptionalFlexibleUnary : Kind::FlexibleUnary);
            const std::uint32_t record = edit.reserve(scheduling.cumulative_records, 1);
            scheduling.cumulative_records.push_back(
                {variable_first, value_first, presence_first, static_cast<std::uint32_t>(n), 0, limit, kind, 1,
                 static_cast<unsigned char>(ipl), ModelDetail::CumulativeSchedulingFlag::task_types});
            (void)edit.append_operation(ModelDetail::OperationKind::CumulativeScheduling, record);
            edit.commit();
        }
    } // namespace

    void
    unary(Model& m, const TaskTypeArgs& t, const Model::IntExprArgs& flex, const IntArgs& fix, IntPropLevel ipl) {
        const char* where = "unary(Model,types)";
        const auto times = ModelDetail::IntIdentity::extract(flex, where);
        record_typed_tasks(m, {t, view(times), fix, std::nullopt}, nullptr, nullptr, ipl, where);
    }
    void
    unary(Model& m, const TaskTypeArgs& t, const Model::IntExprArgs& flex, const IntArgs& fix,
          const Model::BoolExprArgs& present, IntPropLevel ipl) {
        const char* where = "unary(Model,types,optional)";
        const auto times = ModelDetail::IntIdentity::extract(flex, where);
        const auto presences = ModelDetail::BoolIdentity::extract(present, where);
        record_typed_tasks(m, {t, view(times), fix, view(presences)}, nullptr, nullptr, ipl, where);
    }
    void
    cumulative(Model& m, const Model::IntExpr& c, const TaskTypeArgs& t, const Model::IntExprArgs& flex,
               const IntArgs& fix, const IntArgs& u, IntPropLevel ipl) {
        const char* where = "cumulative(Model,types)";
        const auto times = ModelDetail::IntIdentity::extract(flex, where);
        record_typed_tasks(m, {t, view(times), fix, std::nullopt}, &u, &c, ipl, where);
    }
    void
    cumulative(Model& m, const Model::IntExpr& c, const TaskTypeArgs& t, const Model::IntExprArgs& flex,
               const IntArgs& fix, const IntArgs& u, const Model::BoolExprArgs& present, IntPropLevel ipl) {
        const char* where = "cumulative(Model,types,optional)";
        const auto times = ModelDetail::IntIdentity::extract(flex, where);
        const auto presences = ModelDetail::BoolIdentity::extract(present, where);
        record_typed_tasks(m, {t, view(times), fix, view(presences)}, &u, &c, ipl, where);
    }
    // A constant capacity keeps the fixed records, and a variable one takes
    // typed tasks with fixed processing times.
    void
    cumulative(Model& m, const Model::IntExpr& c, const Model::IntExprArgs& s, const IntArgs& d, const IntArgs& u,
               IntPropLevel p) {
        const char* where = "cumulative(Model,fixed)";
        const auto starts = ModelDetail::IntIdentity::extract(s, where);
        if (const std::optional<int> capacity = constant_capacity(c, where)) {
            record_cumulative(ModelDetail::CumulativeSchedulingKind::FixedCumulative, m, view(starts), {}, {},
                              std::nullopt, &d, &u, nullptr, std::nullopt, nullptr, nullptr, *capacity, true, p, where);
            return;
        }
        record_typed_tasks(m, {processing_types(s.size()), view(starts), d, std::nullopt}, &u, &c, p, where);
    }
    void
    cumulative(Model& m, const Model::IntExpr& c, const Model::IntExprArgs& s, const IntArgs& d, const IntArgs& u,
               const Model::BoolExprArgs& q, IntPropLevel p) {
        const char* where = "cumulative(Model,optional)";
        const auto starts = ModelDetail::IntIdentity::extract(s, where);
        const auto presences = ModelDetail::BoolIdentity::extract(q, where);
        if (const std::optional<int> capacity = constant_capacity(c, where)) {
            record_cumulative(ModelDetail::CumulativeSchedulingKind::OptionalCumulative, m, view(starts), {}, {},
                              std::nullopt, &d, &u, nullptr, view(presences), nullptr, nullptr, *capacity, true, p,
                              where);
            return;
        }
        record_typed_tasks(m, {processing_types(s.size()), view(starts), d, view(presences)}, &u, &c, p, where);
    }

    namespace {
        /**
         * The tasks of a resource with explicit end variables, borrowed from
         * the caller: parallel starts, durations and ends, and a presence per
         * task unless \a presences is absent.
         */
        struct ExplicitEndTasks {
            std::span<const IntRef> starts;
            std::span<const IntRef> durations;
            std::span<const IntRef> ends;
            std::optional<std::span<const BoolRef>> presences;
        };

        /**
         * Return the construction store of \a model after checking that \a tasks
         * are parallel, belong to it and fit a record of \a width per task, and
         * that \a ipl is valid. Lowering checks the task domains.
         */
        ModelDetail::Store&
        checked_explicit_end_store(Model& model, const ExplicitEndTasks& tasks, std::uint32_t width, IntPropLevel ipl,
                                   const char* where) {
            ModelDetail::Store& s = construction_store(Access::store(model), where);
            const std::size_t n = tasks.starts.size();
            if (tasks.durations.size() != n || tasks.ends.size() != n ||
                (tasks.presences && tasks.presences->size() != n))
                throw Int::ArgumentSizeMismatch(where);
            if (n > std::numeric_limits<std::uint32_t>::max() / width)
                throw ModelLimitExceeded(std::string(where) + ": too many tasks");
            validate_propagation_level(ipl, where);
            for (std::size_t i = 0; i < n; i++) {
                validate_int(s, tasks.starts[i].id(), where);
                validate_int(s, tasks.durations[i].id(), where);
                validate_int(s, tasks.ends[i].id(), where);
                if (tasks.presences)
                    validate_bool(s, (*tasks.presences)[i].id(), where);
            }
            return s;
        }

        /**
         * Append to \a s a \a kind record with explicit ends over \a tasks.
         * The task variables are followed by \a resources and \a machines
         * unless they are absent, and \a values, \a capacity and
         * \a capacity_count fill the record's other fields, as
         * ModelDetail::CumulativeSchedulingKind describes.
         */
        void
        append_explicit_end_record(ModelDetail::Store& s, ModelDetail::CumulativeSchedulingKind kind,
                                   const ExplicitEndTasks& tasks, std::optional<std::span<const IntRef>> resources,
                                   std::optional<std::span<const IntRef>> machines, const IntArgs& values,
                                   std::uint32_t capacity, std::uint32_t capacity_count, bool upper, IntPropLevel ipl,
                                   const char* where) {
            const std::size_t n = tasks.starts.size();
            ModelDetail::StoreEdit edit(s, where);
            auto& scheduling = edit.family(s.scheduling);
            const std::uint32_t variable_first =
                edit.reserve(scheduling.cumulative_variables, (3U + (resources ? 1U : 0U) + (machines ? 1U : 0U)) * n);
            const std::optional<std::span<const IntRef>> blocks[] = {tasks.starts, tasks.durations, tasks.ends,
                                                                     resources, machines};
            for (const auto& block : blocks)
                if (block)
                    for (IntRef x : *block)
                        scheduling.cumulative_variables.push_back(handle_index(x.id()));
            const std::uint32_t value_first =
                edit.reserve(scheduling.cumulative_values, static_cast<std::size_t>(values.size()));
            for (int x : values)
                scheduling.cumulative_values.push_back(x);
            const std::uint32_t presence_first = edit.reserve(scheduling.presences, tasks.presences ? n : 0);
            if (tasks.presences)
                for (BoolRef x : *tasks.presences)
                    scheduling.presences.push_back(handle_index(x.id()));
            const std::uint32_t record = edit.reserve(scheduling.cumulative_records, 1);
            scheduling.cumulative_records.push_back({variable_first, value_first, presence_first,
                                                     static_cast<std::uint32_t>(n), capacity_count, capacity, kind,
                                                     static_cast<unsigned char>(upper), static_cast<unsigned char>(ipl),
                                                     ModelDetail::CumulativeSchedulingFlag::explicit_ends});
            (void)edit.append_operation(ModelDetail::OperationKind::CumulativeScheduling, record);
            edit.commit();
        }

        /// Record a unary resource over \a tasks with explicit ends.
        void
        record_explicit_end_unary(Model& m, const ExplicitEndTasks& tasks, IntPropLevel ipl, const char* where) {
            ModelDetail::Store& s = checked_explicit_end_store(m, tasks, 3U, ipl, where);
            append_explicit_end_record(s,
                                       tasks.presences ? ModelDetail::CumulativeSchedulingKind::OptionalFlexibleUnary
                                                       : ModelDetail::CumulativeSchedulingKind::FlexibleUnary,
                                       tasks, std::nullopt, std::nullopt, IntArgs(), 0, 0, true, ipl, where);
        }

        /// Record a cumulative resource of \a capacity over \a tasks with
        /// explicit ends and fixed \a resources.
        void
        record_explicit_end_cumulative(Model& m, const ExplicitEndTasks& tasks, const IntArgs& resources,
                                       const Model::IntExpr& capacity, IntPropLevel ipl, const char* where) {
            ModelDetail::Store& s = checked_explicit_end_store(m, tasks, 3U, ipl, where);
            if (static_cast<std::size_t>(resources.size()) != tasks.starts.size())
                throw Int::ArgumentSizeMismatch(where);
            for (int resource : resources)
                Int::Limits::nonnegative(resource, where);
            const IntRef limit = capacity_variable(m, capacity, where);
            validate_int(s, limit.id(), where);
            append_explicit_end_record(s,
                                       tasks.presences ? ModelDetail::CumulativeSchedulingKind::OptionalCumulative
                                                       : ModelDetail::CumulativeSchedulingKind::Cumulative,
                                       tasks, std::nullopt, std::nullopt, resources, handle_index(limit.id()), 0, true,
                                       ipl, where);
        }
    } // namespace

    void
    unary(Model& m, const Model::IntExprArgs& s, const Model::IntExprArgs& p, const Model::IntExprArgs& e,
          IntPropLevel ipl) {
        const char* where = "unary(Model,ends)";
        const auto starts = ModelDetail::IntIdentity::extract(s, where);
        const auto durations = ModelDetail::IntIdentity::extract(p, where);
        const auto ends = ModelDetail::IntIdentity::extract(e, where);
        record_explicit_end_unary(m, {view(starts), view(durations), view(ends), std::nullopt}, ipl, where);
    }
    void
    unary(Model& m, const Model::IntExprArgs& s, const Model::IntExprArgs& p, const Model::IntExprArgs& e,
          const Model::BoolExprArgs& present, IntPropLevel ipl) {
        const char* where = "unary(Model,ends,optional)";
        const auto starts = ModelDetail::IntIdentity::extract(s, where);
        const auto durations = ModelDetail::IntIdentity::extract(p, where);
        const auto ends = ModelDetail::IntIdentity::extract(e, where);
        const auto presences = ModelDetail::BoolIdentity::extract(present, where);
        record_explicit_end_unary(m, {view(starts), view(durations), view(ends), view(presences)}, ipl, where);
    }
    void
    cumulative(Model& m, const Model::IntExpr& c, const Model::IntExprArgs& s, const Model::IntExprArgs& p,
               const Model::IntExprArgs& e, const IntArgs& u, IntPropLevel ipl) {
        const char* where = "cumulative(Model,ends)";
        const auto starts = ModelDetail::IntIdentity::extract(s, where);
        const auto durations = ModelDetail::IntIdentity::extract(p, where);
        const auto ends = ModelDetail::IntIdentity::extract(e, where);
        record_explicit_end_cumulative(m, {view(starts), view(durations), view(ends), std::nullopt}, u, c, ipl, where);
    }
    void
    cumulative(Model& m, const Model::IntExpr& c, const Model::IntExprArgs& s, const Model::IntExprArgs& p,
               const Model::IntExprArgs& e, const IntArgs& u, const Model::BoolExprArgs& present, IntPropLevel ipl) {
        const char* where = "cumulative(Model,ends,optional)";
        const auto starts = ModelDetail::IntIdentity::extract(s, where);
        const auto durations = ModelDetail::IntIdentity::extract(p, where);
        const auto ends = ModelDetail::IntIdentity::extract(e, where);
        const auto presences = ModelDetail::BoolIdentity::extract(present, where);
        record_explicit_end_cumulative(m, {view(starts), view(durations), view(ends), view(presences)}, u, c, ipl,
                                       where);
    }
    void
    cumulatives(Model& m, const Model::IntExprArgs& machine, const Model::IntExprArgs& s, const Model::IntExprArgs& p,
                const Model::IntExprArgs& e, const Model::IntExprArgs& u, const IntArgs& c, bool at_most,
                IntPropLevel ipl) {
        const char* where = "cumulatives(Model,ends)";
        const auto starts = ModelDetail::IntIdentity::extract(s, where);
        const auto durations = ModelDetail::IntIdentity::extract(p, where);
        const auto ends = ModelDetail::IntIdentity::extract(e, where);
        const auto resources = ModelDetail::IntIdentity::extract(u, where);
        const auto machines = ModelDetail::IntIdentity::extract(machine, where);
        const ExplicitEndTasks tasks{view(starts), view(durations), view(ends), std::nullopt};
        ModelDetail::Store& store = checked_explicit_end_store(m, tasks, 5U, ipl, where);
        const std::size_t n = starts.size();
        if (resources.size() != n || machines.size() != n)
            throw Int::ArgumentSizeMismatch(where);
        if (n && c.size() == 0)
            throw Int::TooFewArguments(where);
        for (std::size_t i = 0; i < n; i++) {
            validate_int(store, resources[i].id(), where);
            validate_int(store, machines[i].id(), where);
        }
        for (int capacity : c)
            Int::Limits::check(capacity, where);
        // Lowering checks the durations and machine domains.
        append_explicit_end_record(store, ModelDetail::CumulativeSchedulingKind::Cumulatives, tasks, view(resources),
                                   view(machines), c, 0, static_cast<std::uint32_t>(c.size()), at_most, ipl, where);
    }

    namespace {
        void
        record_span(ModelDetail::SpanSchedulingKind kind, Model& model, IntRef master, BoolRef master_presence,
                    IntRef master_duration, const ModelDetail::ParallelPresence<IntRef>& children,
                    std::span<const IntRef> durations, IntPropLevel ipl) {
            const char* where =
                kind == ModelDetail::SpanSchedulingKind::Span ? "span(Model,optional)" : "alternative(Model,optional)";
            auto& s = construction_store(Access::store(model), where);
            const std::size_t n = children.values.size();
            if (durations.size() != n)
                throw Int::ArgumentSizeMismatch(where);
            if (n > (UINT32_MAX - 2U) / 2U)
                throw ModelLimitExceeded(std::string(where) + ": too many children");
            validate_propagation_level(ipl, where);
            validate_int(s, master.id(), where);
            validate_bool(s, master_presence.id(), where);
            validate_int(s, master_duration.id(), where);
            for (std::size_t i = 0; i < n; i++) {
                validate_int(s, children.values[i].id(), where);
                validate_bool(s, children.presences[i].id(), where);
                validate_int(s, durations[i].id(), where);
                const auto& sd = s.int_domains[handle_index(children.values[i].id())];
                const auto& dd = s.int_domains[handle_index(durations[i].id())];
                Int::Limits::check(static_cast<long long>(sd.min) + dd.min, where);
                Int::Limits::check(static_cast<long long>(sd.max) + dd.max, where);
            }
            const auto& ms = s.int_domains[handle_index(master.id())];
            const auto& md = s.int_domains[handle_index(master_duration.id())];
            Int::Limits::check(static_cast<long long>(ms.min) + md.min, where);
            Int::Limits::check(static_cast<long long>(ms.max) + md.max, where);
            ModelDetail::StoreEdit edit(s, where);
            auto& scheduling = edit.family(s.scheduling);
            // The master and its duration precede the children and their durations.
            const std::uint32_t variable_first = edit.reserve(scheduling.span_variables, 2U + 2U * n);
            scheduling.span_variables.push_back(handle_index(master.id()));
            scheduling.span_variables.push_back(handle_index(master_duration.id()));
            for (const auto& x : children.values)
                scheduling.span_variables.push_back(handle_index(x.id()));
            for (const auto& x : durations)
                scheduling.span_variables.push_back(handle_index(x.id()));
            const std::uint32_t presence_first = edit.reserve(scheduling.span_presences, 1U + n);
            scheduling.span_presences.push_back(handle_index(master_presence.id()));
            for (const auto& x : children.presences)
                scheduling.span_presences.push_back(handle_index(x.id()));
            const std::uint32_t record = edit.reserve(scheduling.span_records, 1);
            scheduling.span_records.push_back({variable_first,
                                               presence_first,
                                               static_cast<std::uint32_t>(n),
                                               kind,
                                               static_cast<unsigned char>(ipl),
                                               {0, 0}});
            (void)edit.append_operation(ModelDetail::OperationKind::SpanScheduling, record);
            edit.commit();
        }

        void
        record_span(ModelDetail::SpanSchedulingKind kind, Model& m, const Model::OptionalIntExpr& master,
                    const Model::IntExpr& duration, const Model::OptionalIntExprArgs& children,
                    const Model::IntExprArgs& durations, IntPropLevel p) {
            const char* where =
                kind == ModelDetail::SpanSchedulingKind::Span ? "span(Model,optional)" : "alternative(Model,optional)";
            record_span(kind, m, ModelDetail::IntIdentity::extract(master.value, where),
                        ModelDetail::BoolIdentity::extract(master.present, where),
                        ModelDetail::IntIdentity::extract(duration, where),
                        ModelDetail::parallel_presence(children, where),
                        view(ModelDetail::IntIdentity::extract(durations, where)), p);
        }
    } // namespace
    void
    span(Model& m, const Model::OptionalIntExpr& master, const Model::IntExpr& duration,
         const Model::OptionalIntExprArgs& children, const Model::IntExprArgs& durations, IntPropLevel p) {
        record_span(ModelDetail::SpanSchedulingKind::Span, m, master, duration, children, durations, p);
    }
    void
    alternative(Model& m, const Model::OptionalIntExpr& master, const Model::IntExpr& duration,
                const Model::OptionalIntExprArgs& children, const Model::IntExprArgs& durations, IntPropLevel p) {
        record_span(ModelDetail::SpanSchedulingKind::Alternative, m, master, duration, children, durations, p);
    }

} // namespace Gecode

// STATISTICS: model-any
