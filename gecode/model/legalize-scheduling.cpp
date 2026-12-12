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
#include <algorithm>
#include <gecode/model/legalize-emitter.hpp>

#include <climits>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>

namespace Gecode::ModelDetail {

    static std::uint32_t
    cumulative_width(std::uint32_t count, std::uint32_t factor) {
        assert(!factor || count <= std::numeric_limits<std::uint32_t>::max() / factor);
        return count * factor;
    }

    std::uint32_t
    cumulative_variable_width(const CumulativeSchedulingRecord& record) {
        // The variables per task: start, then duration, demand and machine.
        // With explicit ends: start, duration and end, then for cumulatives
        // demand and machine. Typed tasks have their flexible times only.
        if (has_task_types(record))
            return record.count;
        if (has_explicit_ends(record))
            return cumulative_width(record.count, record.kind == CumulativeSchedulingKind::Cumulatives ? 5U : 3U);
        std::uint32_t factor = 0;
        switch (record.kind) {
        case CumulativeSchedulingKind::OptionalCumulative:
        case CumulativeSchedulingKind::FixedCumulative:
        case CumulativeSchedulingKind::FixedCumulatives:
            factor = 1U;
            break;
        case CumulativeSchedulingKind::FlexibleUnary:
        case CumulativeSchedulingKind::OptionalFlexibleUnary:
            factor = 2U;
            break;
        case CumulativeSchedulingKind::Cumulative:
            factor = 3U;
            break;
        case CumulativeSchedulingKind::Cumulatives:
        case CumulativeSchedulingKind::OptionalCumulatives:
            factor = 4U;
            break;
        }
        return cumulative_width(record.count, factor);
    }

    std::uint32_t
    cumulative_value_width(const CumulativeSchedulingRecord& record) {
        // With explicit ends, cumulatives keep their capacities, cumulative
        // resources are constants, and unary resources have no values.
        // Typed tasks have fixed times and types, and cumulative resources.
        if (has_task_types(record))
            return cumulative_width(record.count, record.kind == CumulativeSchedulingKind::Cumulative ||
                                                          record.kind == CumulativeSchedulingKind::OptionalCumulative
                                                      ? 3U
                                                      : 2U);
        if (has_explicit_ends(record))
            switch (record.kind) {
            case CumulativeSchedulingKind::Cumulative:
            case CumulativeSchedulingKind::OptionalCumulative:
                return record.count;
            case CumulativeSchedulingKind::Cumulatives:
                return record.capacity_count;
            default:
                return 0;
            }
        switch (record.kind) {
        case CumulativeSchedulingKind::FixedCumulatives: {
            const auto fixed = cumulative_width(record.count, 3U);
            assert(record.capacity_count <= UINT32_MAX - fixed);
            return fixed + record.capacity_count;
        }
        case CumulativeSchedulingKind::OptionalCumulative:
        case CumulativeSchedulingKind::FixedCumulative:
            return cumulative_width(record.count, 2U);
        case CumulativeSchedulingKind::FlexibleUnary:
        case CumulativeSchedulingKind::OptionalFlexibleUnary:
            return 0;
        case CumulativeSchedulingKind::Cumulative:
        case CumulativeSchedulingKind::Cumulatives:
        case CumulativeSchedulingKind::OptionalCumulatives:
            return record.capacity_count;
        }
        GECODE_NEVER;
        return 0;
    }

    bool
    rectangle_kind(PackingKind kind) noexcept {
        return kind == PackingKind::RectangleStrict || kind == PackingKind::RectangleNonstrict;
    }
    std::uint32_t
    packing_variable_width(const PackingRecord& r) {
        if (r.kind == PackingKind::Knapsack) {
            assert(r.first_count <= UINT32_MAX - 2U);
            return r.first_count + 2U;
        }
        if (rectangle_kind(r.kind))
            return cumulative_width(r.first_count, (r.flags & PackingFlag::fixed_sizes)     ? 2U
                                                   : (r.flags & PackingFlag::explicit_ends) ? 6U
                                                                                            : 4U);
        assert(r.first_count <= UINT32_MAX - r.second_count);
        return r.first_count + r.second_count;
    }
    std::uint32_t
    packing_value_width(const PackingRecord& r) {
        if (r.kind == PackingKind::Multidimensional) {
            assert(r.offset > 0 && (static_cast<std::uint64_t>(r.second_count) + 1U) * r.offset <= UINT32_MAX);
            return (r.second_count + 1U) * static_cast<std::uint32_t>(r.offset);
        }
        if (r.kind == PackingKind::Knapsack)
            return cumulative_width(r.first_count, 2U);
        if (rectangle_kind(r.kind))
            return (r.flags & PackingFlag::fixed_sizes) ? cumulative_width(r.first_count, 2U) : 0U;
        return r.second_count;
    }
    std::uint32_t
    packing_presence_width(const PackingRecord& r) {
        if (rectangle_kind(r.kind))
            return (r.flags & PackingFlag::optional) ? r.first_count : 0U;
        return r.kind == PackingKind::OptionalBinPackingLoad ? r.second_count : 0U;
    }

    namespace {

        /// Append an integer auxiliary over \a domain, one of at most \a limit.
        std::uint32_t
        fresh_scheduling_int(LegalizeEmitter& out, const IntDomain& domain, std::uint64_t limit = UINT32_MAX) {
            out.room(out.store().int_domains.size(), 1, "integer variable", limit);
            const std::uint32_t index = out.fresh_int(domain);
            compilation_check();
            return index;
        }

        /// Append a Boolean auxiliary over \a domain, one of at most \a limit.
        std::uint32_t
        fresh_scheduling_bool(LegalizeEmitter& out, const BoolDomain& domain = BoolDomain{0, 1},
                              std::uint64_t limit = UINT32_MAX) {
            out.room(out.store().bool_domains.size(), 1, "Boolean variable", limit);
            const std::uint32_t index = out.fresh_bool(domain);
            compilation_check();
            return index;
        }

        /**
         * Append sum(\a terms) \a relation \a right, reified by \a control in
         * \a mode unless \a control is no_control. \a record names the linear
         * in room failures. Requires the core module.
         */
        void
        append_scheduling_linear(LegalizeEmitter& out, std::span<const LinearTerm> terms, IntRelType relation,
                                 int right, unsigned char ipl, std::uint32_t control = no_control,
                                 ReifyMode mode = RM_IMP, const char* record = "linear") {
            const Store& s = out.store();
            out.room(s.linear_terms.size(), terms.size(), "linear term");
            out.room(s.linears.size(), 1, record);
            const std::uint32_t linear = out.append_linear(terms, relation, right, ipl);
            compilation_check();
            if (control == no_control) {
                emit_operation(out, linear, OperationKind::Linear);
                return;
            }
            out.room(s.core->reifications.size(), 1, "reification");
            emit_operation(out, out.append_reified(linear, control, mode), OperationKind::Reified);
        }
        void
        append_scheduling_linear(LegalizeEmitter& out, std::initializer_list<LinearTerm> terms, IntRelType relation,
                                 int right, unsigned char ipl, std::uint32_t control = no_control,
                                 ReifyMode mode = RM_IMP, const char* record = "linear") {
            append_scheduling_linear(out, std::span<const LinearTerm>(terms.begin(), terms.size()), relation, right,
                                     ipl, control, mode, record);
        }

        /**
         * Append the Boolean linear sum(\a terms) \a relation \a right, naming
         * its terms \a term and itself \a record in room failures. Requires
         * the core module.
         */
        void
        append_scheduling_bool_linear(LegalizeEmitter& out, std::span<const BoolLinearTerm> terms, IntRelType relation,
                                      int right, unsigned char ipl, const char* term = "Boolean term",
                                      const char* record = "Boolean linear") {
            const CoreModule& core = *out.store().core;
            out.room(core.bool_linear_terms.size(), terms.size(), term);
            out.room(core.bool_linears.size(), 1, record);
            emit_operation(out, out.append_bool_linear(terms, relation, right, ipl), OperationKind::BoolLinear);
        }
        void
        append_scheduling_bool_linear(LegalizeEmitter& out, std::initializer_list<BoolLinearTerm> terms,
                                      IntRelType relation, int right, unsigned char ipl) {
            append_scheduling_bool_linear(out, std::span<const BoolLinearTerm>(terms.begin(), terms.size()), relation,
                                          right, ipl);
        }

        /// Return a fresh z = a & b, posted as three Boolean linears.
        std::uint32_t
        append_conjunction(LegalizeEmitter& out, std::uint32_t a, std::uint32_t b, unsigned char ipl) {
            const std::uint32_t z = fresh_scheduling_bool(out);
            append_scheduling_bool_linear(out, {{z, 1}, {a, -1}}, IRT_LQ, 0, ipl);
            append_scheduling_bool_linear(out, {{z, 1}, {b, -1}}, IRT_LQ, 0, ipl);
            append_scheduling_bool_linear(out, {{z, 1}, {a, -1}, {b, -1}}, IRT_GQ, -1, ipl);
            return z;
        }

        /// Append sum(\a hits) >= \a presence, adding the master term to \a hits: a present master meets one hit.
        void
        append_extrema_hit(LegalizeEmitter& out, Pool<BoolLinearTerm>& hits, std::uint32_t presence,
                           unsigned char ipl) {
            hits.push_back({presence, -1});
            append_scheduling_bool_linear(out, hits, IRT_GQ, 0, ipl, "extrema hit term", "extrema hit record");
        }

        /// Append the rows of span or alternative record \a r.
        void
        append_span_rows(LegalizeEmitter& out, const SchedulingModule& scheduling, const SpanSchedulingRecord& r) {
            const Store& s = out.store();
            const auto n = r.count;
            const auto vf = r.variable_first, pf = r.presence_first;
            const auto master_start = scheduling.span_variables[vf];
            const auto master_duration = scheduling.span_variables[vf + 1U];
            const auto master_presence = scheduling.span_presences[pf];
            const auto master_absence = fresh_scheduling_bool(out);
            append_scheduling_bool_linear(out, {{master_absence, 1}, {master_presence, 1}}, IRT_EQ, 1, r.ipl);
            append_scheduling_linear(out, {{master_duration, 1}}, IRT_EQ, 0, r.ipl, master_absence, RM_IMP);
            if (n == 0) {
                append_scheduling_bool_linear(out, {{master_presence, 1}}, IRT_EQ, 0, r.ipl);
                return;
            }
            const IntDomain ms = s.int_domains[master_start];
            const IntDomain md = s.int_domains[master_duration];
            const auto master_end = fresh_scheduling_int(out, IntDomain{ms.min + md.min, ms.max + md.max});
            append_scheduling_linear(out, {{master_start, 1}, {master_duration, 1}, {master_end, -1}}, IRT_EQ, 0,
                                     r.ipl);
            // The rows over the tasks, each completed by the master term.
            Pool<BoolLinearTerm> presence_terms, start_hits, end_hits;
            presence_terms.reserve(n + 1U);
            start_hits.reserve(n + 1U);
            end_hits.reserve(n + 1U);
            for (std::uint32_t i = 0; i < n; i++) {
                const auto start = scheduling.span_variables[vf + 2U + i];
                const auto duration = scheduling.span_variables[vf + 2U + n + i];
                const auto present = scheduling.span_presences[pf + 1U + i];
                const IntDomain sd = s.int_domains[start];
                const IntDomain dd = s.int_domains[duration];
                const auto end = fresh_scheduling_int(out, IntDomain{sd.min + dd.min, sd.max + dd.max});
                append_scheduling_linear(out, {{start, 1}, {duration, 1}, {end, -1}}, IRT_EQ, 0, r.ipl);
                append_scheduling_linear(out, {{master_start, 1}, {start, -1}}, IRT_LQ, 0, r.ipl, present);
                append_scheduling_linear(out, {{end, 1}, {master_end, -1}}, IRT_LQ, 0, r.ipl, present);
                const auto start_equal = fresh_scheduling_bool(out), end_equal = fresh_scheduling_bool(out);
                append_scheduling_linear(out, {{start, 1}, {master_start, -1}}, IRT_EQ, 0, r.ipl, start_equal, RM_EQV);
                append_scheduling_linear(out, {{end, 1}, {master_end, -1}}, IRT_EQ, 0, r.ipl, end_equal, RM_EQV);
                presence_terms.push_back({present, 1});
                start_hits.push_back({append_conjunction(out, present, start_equal, r.ipl), 1});
                end_hits.push_back({append_conjunction(out, present, end_equal, r.ipl), 1});
            }
            presence_terms.push_back({master_presence, -1});
            append_scheduling_bool_linear(out, presence_terms,
                                          r.kind == SpanSchedulingKind::Alternative ? IRT_EQ : IRT_GQ, 0, r.ipl,
                                          "presence term", "presence record");
            if (r.kind == SpanSchedulingKind::Span)
                for (std::uint32_t i = 0; i < n; i++)
                    append_scheduling_bool_linear(out, {{presence_terms[i].variable, 1}, {master_presence, -1}}, IRT_LQ,
                                                  0, r.ipl);
            append_extrema_hit(out, start_hits, master_presence, r.ipl);
            append_extrema_hit(out, end_hits, master_presence, r.ipl);
        }

    } // namespace

    /*
     * A span or alternative over a master task (s0, d0, p0) and tasks
     * (s[i], d[i], p[i]) becomes, with ends e0 = s0 + d0 and
     * e[i] = s[i] + d[i]: ~p0 -> d0 = 0, p[i] -> s0 <= s[i] and
     * p[i] -> e[i] <= e0. Alternative requires sum(p) = p0; span requires
     * sum(p) >= p0 and p[i] <= p0. A present master starts with some
     * present task, sum(p[i] & s[i] = s0) >= p0, and likewise ends with
     * one. Without tasks the master is absent.
     */
    void
    legalize_span_scheduling(Store& s) {
        if (!s.scheduling || s.scheduling->span_records.empty())
            return;
        SchedulingModule& scheduling = *s.scheduling;
        LegalizeEmitter out(s, "alternative-span");
        ensure_module(s.core);
        out.reserve_operations(s.operations.size());
        compilation_check();
        for (const auto& op : s.operations) {
            if (op.kind == OperationKind::SpanScheduling)
                append_span_rows(out, scheduling, scheduling.span_records[op.index]);
            else
                keep_operation(out, op);
        }
        compilation_check();
        out.commit([&scheduling]() noexcept {
            scheduling.span_variables = Pool<std::uint32_t>();
            scheduling.span_presences = Pool<std::uint32_t>();
            scheduling.span_records = Pool<SpanSchedulingRecord>();
        });
    }

    bool
    is_derived_end_unary(const CumulativeSchedulingRecord& record) {
        return (record.kind == CumulativeSchedulingKind::FlexibleUnary ||
                record.kind == CumulativeSchedulingKind::OptionalFlexibleUnary) &&
               !has_explicit_ends(record) && !has_task_types(record);
    }

    namespace {

        /// Whether flexible-unary legalization rewrites \a operation.
        bool
        rewrites_flexible_unary(const SchedulingModule& scheduling, const Operation& operation) {
            return operation.kind == OperationKind::CumulativeScheduling &&
                   is_derived_end_unary(scheduling.cumulative_records[operation.index]);
        }

        /// The pool sizes after flexible-unary legalization, checked in its append order.
        struct FlexibleUnarySizes {
            std::size_t int_domains, variables, values;
            /// Count the appends for \a record, throwing as the rewrite would.
            void
            add(const CumulativeSchedulingRecord& record) {
                const bool optional = record.kind == CumulativeSchedulingKind::OptionalFlexibleUnary;
                for (unsigned int i = 0; i < (optional ? 2U : 1U); i++) {
                    require_index_room(int_domains, 1, "flexible-unary integer variable");
                    int_domains++;
                }
                const std::uint32_t width = cumulative_width(record.count, optional ? 4U : 3U);
                require_index_room(variables, width, "flexible-unary cumulative variable");
                variables += width;
                if (optional) {
                    require_index_room(values, 1, "flexible-unary cumulative value");
                    values++;
                }
            }
        };

    } // namespace

    /*
     * A unary resource over tasks with variable durations is a cumulative
     * resource of capacity one on which every task uses one unit. Each
     * record gets its own unit variable 1..1, used as every demand and as
     * the capacity. An optional record becomes cumulatives on the single
     * machine 0..0 of capacity 1, which optional-cumulatives-legalization
     * then rewrites. Operations keep their positions and record indexes.
     * Records with explicit ends or typed tasks keep their kind, since
     * native unary overloads take them directly.
     *
     * A precheck covers every append and exact reserves make them
     * allocation free, so only fault points throw once the records start to
     * change.
     */
    void
    legalize_flexible_unary(Store& s) {
        if (!s.scheduling)
            return;
        SchedulingModule& scheduling = *s.scheduling;
        const bool needed = std::ranges::any_of(
            s.operations, [&](const Operation& operation) { return rewrites_flexible_unary(scheduling, operation); });
        if (!needed)
            return;

        Pool<std::uint32_t>& variables = scheduling.cumulative_variables;
        Pool<int>& values = scheduling.cumulative_values;
        FlexibleUnarySizes sizes{s.int_domains.size(), variables.size(), values.size()};
        for (const auto& operation : s.operations)
            if (rewrites_flexible_unary(scheduling, operation))
                sizes.add(scheduling.cumulative_records[operation.index]);
        reserve_auxiliaries(s.int_domains, s.int_retained, sizes.int_domains - s.int_domains.size());
        variables.reserve(sizes.variables);
        values.reserve(sizes.values);
        compilation_check();
        for (const auto& operation : s.operations) {
            if (!rewrites_flexible_unary(scheduling, operation))
                continue;
            CumulativeSchedulingRecord& record = scheduling.cumulative_records[operation.index];
            const bool optional = record.kind == CumulativeSchedulingKind::OptionalFlexibleUnary;
            const std::uint32_t n = record.count;
            const std::uint32_t unit = append_auxiliary(s.int_domains, s.int_retained, IntDomain{1, 1});
            compilation_check();
            std::uint32_t machine = 0;
            if (optional) {
                machine = append_auxiliary(s.int_domains, s.int_retained, IntDomain{0, 0});
                compilation_check();
            }
            // Starts and durations, then the unit demands and, when optional,
            // the machines.
            const std::uint32_t first =
                LegalizeEmitter::copy_span(variables, variables, record.variable_first, cumulative_width(n, 2U));
            for (std::uint32_t i = 0; i < n; i++)
                variables.push_back(unit);
            if (optional)
                for (std::uint32_t i = 0; i < n; i++)
                    variables.push_back(machine);
            compilation_check();
            record.variable_first = first;
            record.value_first = next_index(values);
            record.upper = 1;
            if (optional) {
                values.push_back(1);
                compilation_check();
                record.kind = CumulativeSchedulingKind::OptionalCumulatives;
                record.capacity_count = 1;
                record.capacity = 0;
            } else {
                record.kind = CumulativeSchedulingKind::Cumulative;
                record.capacity_count = 0;
                record.capacity = unit;
            }
        }
    }

    namespace {

        /// The unary and cumulative pools that optional-cumulatives legalization rebuilds.
        struct TaskPools {
            Pool<std::uint32_t> starts, presences;
            Pool<int> durations;
            Pool<UnarySchedulingRecord> unary_records;
            Pool<std::uint32_t> cumulative_variables;
            Pool<int> cumulative_values;
            Pool<CumulativeSchedulingRecord> cumulative_records;
            /// Replace the corresponding pools of \a scheduling.
            void
            install(SchedulingModule& scheduling) noexcept {
                scheduling.starts.swap(starts);
                scheduling.presences.swap(presences);
                scheduling.durations.swap(durations);
                scheduling.unary_records.swap(unary_records);
                scheduling.cumulative_variables.swap(cumulative_variables);
                scheduling.cumulative_values.swap(cumulative_values);
                scheduling.cumulative_records.swap(cumulative_records);
            }
        };

        /// Return a fresh 0/1 integer channelled to \a boolean; requires the core module.
        std::uint32_t
        append_channel(LegalizeEmitter& out, std::uint32_t boolean, unsigned char ipl) {
            const std::uint32_t integer = fresh_scheduling_int(out, IntDomain{0, 1});
            Pool<BoolIntRecord>& channels = out.store().core->bool_ints;
            out.room(channels.size(), 1, "channel");
            const std::uint32_t index = next_index(channels);
            channels.push_back({boolean, integer, static_cast<unsigned char>(BoolIntOpcode::Channel), 0, ipl, 0});
            emit_operation(out, index, OperationKind::Channel);
            return integer;
        }

        /// Return a fresh [zero, source][selector] over \a domain; requires the lookup module.
        std::uint32_t
        append_selection(LegalizeEmitter& out, std::uint32_t zero, std::uint32_t source, std::uint32_t selector,
                         const IntDomain& domain, unsigned char ipl) {
            const std::uint32_t result = fresh_scheduling_int(out, domain);
            LookupModule& lookups = *out.store().lookups;
            out.room(lookups.variables.size(), 2, "element variable");
            const std::uint32_t first = next_index(lookups.variables);
            lookups.variables.push_back(zero);
            lookups.variables.push_back(source);
            compilation_check();
            out.room(lookups.elements.size(), 1, "element record");
            const std::uint32_t index = next_index(lookups.elements);
            lookups.elements.push_back(
                {first, 2, selector, result, 0, ModelElementPayloadKind::IntVariables, ipl, 0, 0});
            emit_operation(out, index, OperationKind::Element);
            return result;
        }

        /// Copy the unary record of \a operation from \a source into \a pools.
        void
        copy_unary(LegalizeEmitter& out, TaskPools& pools, const SchedulingModule& source, Operation operation) {
            const UnarySchedulingRecord& old = source.unary_records[operation.index];
            UnarySchedulingRecord record = old;
            record.first = next_index(pools.starts);
            record.presence_first = next_index(pools.presences);
            out.room(pools.starts.size(), old.count, "unary task");
            out.room(pools.durations.size(), old.count, "unary duration");
            if (old.optional)
                out.room(pools.presences.size(), old.count, "unary presence");
            LegalizeEmitter::copy_span(pools.starts, source.starts, old.first, old.count);
            LegalizeEmitter::copy_span(pools.durations, source.durations, old.first, old.count);
            if (old.optional)
                LegalizeEmitter::copy_span(pools.presences, source.presences, old.presence_first, old.count);
            out.room(pools.unary_records.size(), 1, "unary record");
            operation.index = next_index(pools.unary_records);
            pools.unary_records.push_back(record);
            compilation_check();
            keep_operation(out, operation);
        }

    } // namespace

    /*
     * An optional cumulatives record becomes cumulatives in which an absent
     * task has start and duration 0: start'[i] = [0, start[i]][p[i]] and
     * duration'[i] = [0, duration[i]][p[i]], as elements selected by a 0/1
     * channel of the presence p[i]. Other unary and cumulative records are
     * copied.
     */
    void
    legalize_optional_cumulatives(Store& s) {
        if (!s.scheduling)
            return;
        bool needed = false;
        for (const auto& operation : s.operations)
            if (operation.kind == OperationKind::CumulativeScheduling &&
                s.scheduling->cumulative_records[operation.index].kind ==
                    CumulativeSchedulingKind::OptionalCumulatives) {
                needed = true;
                break;
            }
        if (!needed)
            return;

        SchedulingModule& scheduling = *s.scheduling;
        LegalizeEmitter out(s, "optional-cumulatives");
        // The unary and cumulative pools are rebuilt; the span pools, which
        // span legalization has emptied, and the packing pools are kept.
        TaskPools pools;
        const CoreModule& core = ensure_module(s.core);
        ensure_module(s.lookups);
        out.reserve_operations(s.operations.size());
        compilation_check();

        std::uint32_t zero = UINT32_MAX;
        for (const auto& operation : s.operations) {
            if (operation.kind == OperationKind::UnaryScheduling) {
                copy_unary(out, pools, scheduling, operation);
                continue;
            }
            if (operation.kind != OperationKind::CumulativeScheduling) {
                keep_operation(out, operation);
                continue;
            }
            const auto& old = scheduling.cumulative_records[operation.index];
            // flexible-unary-legalization runs first.
            assert(!is_derived_end_unary(old));
            const bool rewrite = old.kind == CumulativeSchedulingKind::OptionalCumulatives;
            auto record = old;
            record.variable_first = next_index(pools.cumulative_variables);
            record.value_first = next_index(pools.cumulative_values);
            record.presence_first = next_index(pools.presences);
            const std::uint32_t width = cumulative_variable_width(old);
            const std::uint32_t value_width = cumulative_value_width(old);
            out.room(pools.cumulative_variables.size(), width, "cumulative variable");
            out.room(pools.cumulative_values.size(), value_width, "cumulative value");
            if (rewrite) {
                if (old.count && zero == UINT32_MAX)
                    zero = fresh_scheduling_int(out, IntDomain{0, 0});
                for (std::uint32_t i = 0; i < old.count; i++) {
                    const auto source = scheduling.cumulative_variables[old.variable_first + i];
                    const auto selector = append_channel(out, scheduling.presences[old.presence_first + i], old.ipl);
                    const IntDomain domain = s.int_domains[source];
                    pools.cumulative_variables.push_back(
                        append_selection(out, zero, source, selector,
                                         IntDomain{std::min(0, domain.min), std::max(0, domain.max)}, old.ipl));
                }
                for (std::uint32_t i = 0; i < old.count; i++) {
                    const auto source = scheduling.cumulative_variables[old.variable_first + old.count + i];
                    const auto selector = core.bool_ints[core.bool_ints.size() - old.count + i].integer;
                    const IntDomain domain = s.int_domains[source];
                    pools.cumulative_variables.push_back(
                        append_selection(out, zero, source, selector, IntDomain{0, std::max(0, domain.max)}, old.ipl));
                }
                const auto twice = cumulative_width(old.count, 2U);
                LegalizeEmitter::copy_span(pools.cumulative_variables, scheduling.cumulative_variables,
                                           old.variable_first + twice, width - twice);
                record.kind = CumulativeSchedulingKind::Cumulatives;
            } else {
                LegalizeEmitter::copy_span(pools.cumulative_variables, scheduling.cumulative_variables,
                                           old.variable_first, width);
                if (has_task_presences(old.kind)) {
                    out.room(pools.presences.size(), old.count, "cumulative presence");
                    LegalizeEmitter::copy_span(pools.presences, scheduling.presences, old.presence_first, old.count);
                }
            }
            LegalizeEmitter::copy_span(pools.cumulative_values, scheduling.cumulative_values, old.value_first,
                                       value_width);
            out.room(pools.cumulative_records.size(), 1, "cumulative record");
            auto kept = operation;
            kept.index = next_index(pools.cumulative_records);
            pools.cumulative_records.push_back(record);
            compilation_check();
            keep_operation(out, kept);
        }
        compilation_check();
        out.commit([&]() noexcept { pools.install(scheduling); });
    }

    bool
    needs_compact_cumulative(const SchedulingModule& scheduling, const CumulativeSchedulingRecord& record,
                             const Pool<IntDomain>& domains) {
        if (record.kind != CumulativeSchedulingKind::Cumulative || has_explicit_ends(record) ||
            has_task_types(record) || record.count < 2)
            return false;
        const auto& capacity = domains[record.capacity];
        if (capacity.min == capacity.max)
            return false;
        for (std::uint32_t i = 0; i < record.count; i++) {
            const auto& duration = domains[scheduling.cumulative_variables[record.variable_first + record.count + i]];
            const auto& demand =
                domains[scheduling.cumulative_variables[record.variable_first + 2ULL * record.count + i]];
            if (duration.min == 0 || demand.min != demand.max)
                return true;
        }
        return false;
    }

    namespace {
        /// Return whether \a operation is a cumulative that compact cumulative
        /// legalization rewrites.
        bool
        selects_compact(const Store& s, const Operation& operation) {
            return operation.kind == OperationKind::CumulativeScheduling &&
                   needs_compact_cumulative(*s.scheduling, s.scheduling->cumulative_records[operation.index],
                                            s.int_domains);
        }
    } // namespace

    /*
     * A cumulative that needs_compact_cumulative selects becomes a check of
     * the load at every task start: with e[j] = s[j] + d[j],
     * a[i][j] <-> s[j] <= s[i] & s[i] < e[j] (for j = i, d[i] > 0),
     * load[i][j] = a[i][j] ? demand[j] : 0 and
     * sum_j load[i][j] <= capacity for each task i. Nonnegative half-open
     * loads need checking only at task starts.
     */
    void
    legalize_compact_cumulative(Store& s) {
        if (!s.scheduling)
            return;
        if (!std::ranges::any_of(s.operations,
                                 [&](const Operation& operation) { return selects_compact(s, operation); }))
            return;

        LegalizeEmitter out(s, "compact-cumulative");
        // Check the complete row sizes before reserving or narrowing counts.
        for (const auto& operation : s.operations) {
            if (!selects_compact(s, operation))
                continue;
            const std::uint64_t n = s.scheduling->cumulative_records[operation.index].count;
            const std::uint64_t pairs = n * n;
            out.room(s.int_domains.size(), pairs + n + 1, "integer variable", INT_MAX);
            out.room(s.bool_domains.size(), 3 * pairs - 2 * n, "Boolean variable", INT_MAX);
            out.room(s.operations.size(), 4 * pairs, "operation");
            out.room(s.linear_terms.size(), 5 * pairs + n, "linear term");
            out.room(0, n + 1, "linear width", INT_MAX);
        }

        SchedulingModule& scheduling = *s.scheduling;
        CoreModule& core = ensure_module(s.core);
        // The cumulative pools are rebuilt with the capacity of the old ones.
        Pool<std::uint32_t> cumulative_variables;
        Pool<int> cumulative_values;
        Pool<CumulativeSchedulingRecord> cumulative_records;
        cumulative_variables.reserve(scheduling.cumulative_variables.size());
        cumulative_values.reserve(scheduling.cumulative_values.size());
        cumulative_records.reserve(scheduling.cumulative_records.size());
        out.reserve_operations(s.operations.size());
        compilation_check();

        std::uint32_t zero = UINT32_MAX;
        // Scratch for the task ends of one record and the loads at one task start.
        Pool<std::uint32_t> ends;
        Pool<LinearTerm> loads;
        for (const auto& operation : s.operations) {
            if (operation.kind != OperationKind::CumulativeScheduling) {
                out.room(out.operations().size(), 1, "operation");
                out.keep(operation);
                continue;
            }
            const auto& record = scheduling.cumulative_records[operation.index];
            if (!selects_compact(s, operation)) {
                auto kept = record;
                const auto width = cumulative_variable_width(record);
                const auto values = cumulative_value_width(record);
                out.room(cumulative_variables.size(), width, "scheduling variable");
                out.room(cumulative_values.size(), values, "scheduling value");
                kept.variable_first = LegalizeEmitter::copy_span(cumulative_variables, scheduling.cumulative_variables,
                                                                 record.variable_first, width);
                kept.value_first = LegalizeEmitter::copy_span(cumulative_values, scheduling.cumulative_values,
                                                              record.value_first, values);
                out.room(cumulative_records.size(), 1, "scheduling record");
                auto kept_operation = operation;
                kept_operation.index = next_index(cumulative_records);
                cumulative_records.push_back(kept);
                keep_operation(out, kept_operation);
                continue;
            }
            const auto n = record.count;
            const auto at = record.variable_first;
            const auto& variables = scheduling.cumulative_variables;
            if (zero == UINT32_MAX)
                zero = fresh_scheduling_int(out, IntDomain{0, 0}, INT_MAX);
            ends.clear();
            for (std::uint32_t j = 0; j < n; j++) {
                const auto start = variables[at + j], duration = variables[at + n + j];
                const auto lo = static_cast<long long>(s.int_domains[start].min) + s.int_domains[duration].min;
                const auto hi = static_cast<long long>(s.int_domains[start].max) + s.int_domains[duration].max;
                Int::Limits::check(lo, "Model::compile: cumulative end");
                Int::Limits::check(hi, "Model::compile: cumulative end");
                const auto end =
                    fresh_scheduling_int(out, IntDomain{static_cast<int>(lo), static_cast<int>(hi)}, INT_MAX);
                append_scheduling_linear(out, {{start, 1}, {duration, 1}, {end, -1}}, IRT_EQ, 0, record.ipl, no_control,
                                         RM_EQV, "linear record");
                ends.push_back(end);
            }
            for (std::uint32_t i = 0; i < n; i++) {
                loads.clear();
                for (std::uint32_t j = 0; j < n; j++) {
                    const auto active = fresh_scheduling_bool(out, BoolDomain{0, 1}, INT_MAX);
                    if (i == j) {
                        append_scheduling_linear(out, {{variables[at + n + i], 1}}, IRT_GR, 0, record.ipl, active,
                                                 RM_EQV, "linear record");
                    } else {
                        const auto begun = fresh_scheduling_bool(out, BoolDomain{0, 1}, INT_MAX);
                        const auto unfinished = fresh_scheduling_bool(out, BoolDomain{0, 1}, INT_MAX);
                        append_scheduling_linear(out, {{variables[at + j], 1}, {variables[at + i], -1}}, IRT_LQ, 0,
                                                 record.ipl, begun, RM_EQV, "linear record");
                        append_scheduling_linear(out, {{ends[j], 1}, {variables[at + i], -1}}, IRT_GR, 0, record.ipl,
                                                 unfinished, RM_EQV, "linear record");
                        out.room(core.connectives.size(), 1, "conjunction");
                        const auto index = next_index(core.connectives);
                        core.connectives.push_back(
                            {begun, unfinished, active, BoolConnectiveOpcode::And, 0, record.ipl, 0});
                        emit_operation(out, index, OperationKind::BoolConnective);
                    }
                    const auto demand = variables[at + 2ULL * n + j];
                    const auto load = fresh_scheduling_int(out, IntDomain{0, s.int_domains[demand].max}, INT_MAX);
                    out.room(core.ites.size(), 1, "conditional load");
                    const auto index = next_index(core.ites);
                    core.ites.push_back({active, demand, zero, load, record.ipl, 0, {0, 0}});
                    emit_operation(out, index, OperationKind::IntIte);
                    loads.push_back({load, 1});
                }
                loads.push_back({record.capacity, -1});
                append_scheduling_linear(out, loads, IRT_LQ, 0, record.ipl, no_control, RM_EQV, "linear record");
            }
        }
        compilation_check();
        out.commit([&]() noexcept {
            scheduling.cumulative_variables.swap(cumulative_variables);
            scheduling.cumulative_values.swap(cumulative_values);
            scheduling.cumulative_records.swap(cumulative_records);
        });
    }

    namespace {

        /// Copy the packing record of \a operation from \a source into \a packing, noting its index in \a producers.
        void
        copy_packing_record(LegalizeEmitter& out, PackingPools& packing, Pool<std::uint32_t>& producers,
                            const PackingPools& source, Operation operation) {
            const PackingRecord& r = source.records[operation.index];
            const auto vw = packing_variable_width(r), xw = packing_value_width(r), pw = packing_presence_width(r);
            out.room(packing.variables.size(), vw, "variable");
            out.room(packing.values.size(), xw, "value");
            out.room(packing.presences.size(), pw, "presence");
            out.room(packing.records.size(), 1, "record");
            auto q = r;
            q.variable_first = LegalizeEmitter::copy_span(packing.variables, source.variables, r.variable_first, vw);
            q.value_first = LegalizeEmitter::copy_span(packing.values, source.values, r.value_first, xw);
            q.presence_first = LegalizeEmitter::copy_span(packing.presences, source.presences, r.presence_first, pw);
            const auto index = next_index(packing.records);
            packing.records.push_back(q);
            producers[operation.index] = index;
            operation.index = index;
            keep_operation(out, operation);
        }

        /// Append nonstrict rectangles \a r of \a source to \a packing as optional strict rectangles.
        void
        append_nonstrict_rectangles(LegalizeEmitter& out, PackingPools& packing, const PackingPools& source,
                                    const PackingRecord& r) {
            const auto n = r.first_count;
            const bool fixed = (r.flags & PackingFlag::fixed_sizes) != 0;
            const bool source_optional = (r.flags & PackingFlag::optional) != 0;
            out.room(packing.variables.size(), 2U * n, "rectangle variable");
            out.room(packing.values.size(), fixed ? 2U * n : 0U, "rectangle value");
            out.room(packing.presences.size(), n, "rectangle presence");
            auto q = r;
            q.variable_first =
                LegalizeEmitter::copy_span(packing.variables, source.variables, r.variable_first, 2U * n);
            q.value_first = next_index(packing.values);
            q.presence_first = next_index(packing.presences);
            if (fixed)
                LegalizeEmitter::copy_span(packing.values, source.values, r.value_first, 2U * n);
            else
                LegalizeEmitter::copy_span(packing.variables, source.variables, r.variable_first + 2U * n, 2U * n);
            for (std::uint32_t i = 0; i < n; i++) {
                std::uint32_t active;
                if (fixed) {
                    const bool positive =
                        packing.values[q.value_first + i] != 0 && packing.values[q.value_first + n + i] != 0;
                    if (!positive)
                        active = fresh_scheduling_bool(out, BoolDomain{0, 0});
                    else if (source_optional)
                        active = source.presences[r.presence_first + i];
                    else
                        active = fresh_scheduling_bool(out, BoolDomain{1, 1});
                } else {
                    const auto width = source.variables[r.variable_first + 2U * n + i];
                    const auto height = source.variables[r.variable_first + 3U * n + i];
                    const auto width_positive = fresh_scheduling_bool(out),
                               height_positive = fresh_scheduling_bool(out);
                    append_scheduling_linear(out, {{width, 1}}, IRT_NQ, 0, r.ipl, width_positive, RM_EQV);
                    append_scheduling_linear(out, {{height, 1}}, IRT_NQ, 0, r.ipl, height_positive, RM_EQV);
                    active = append_conjunction(out, width_positive, height_positive, r.ipl);
                    if (source_optional)
                        active = append_conjunction(out, active, source.presences[r.presence_first + i], r.ipl);
                }
                packing.presences.push_back(active);
            }
            out.room(packing.records.size(), 1, "rectangle record");
            q.kind = PackingKind::RectangleStrict;
            q.flags = static_cast<unsigned char>((fixed ? PackingFlag::fixed_sizes : 0) | PackingFlag::optional |
                                                 (source_optional ? 0 : PackingFlag::size_derived_presence));
            const auto index = next_index(packing.records);
            packing.records.push_back(q);
            emit_operation(out, index, OperationKind::Packing);
        }

        /// Append the linear rows of knapsack \a r of \a source.
        void
        append_knapsack_rows(LegalizeEmitter& out, const PackingPools& source, const PackingRecord& r) {
            const auto n = r.first_count;
            Pool<LinearTerm> w, p;
            w.reserve(n + 1U);
            p.reserve(n + 1U);
            for (std::uint32_t i = 0; i < n; i++) {
                const auto x = source.variables[r.variable_first + i];
                append_scheduling_linear(out, {{x, 1}}, IRT_GQ, 0, r.ipl);
                w.push_back({x, source.values[r.value_first + i]});
                p.push_back({x, source.values[r.value_first + n + i]});
            }
            const auto tw = source.variables[r.variable_first + n];
            const auto tp = source.variables[r.variable_first + n + 1U];
            append_scheduling_linear(out, {{tw, 1}}, IRT_GQ, 0, r.ipl);
            append_scheduling_linear(out, {{tp, 1}}, IRT_GQ, 0, r.ipl);
            w.push_back({tw, -1});
            p.push_back({tp, -1});
            append_scheduling_linear(out, w, IRT_EQ, 0, r.ipl);
            append_scheduling_linear(out, p, IRT_EQ, 0, r.ipl);
        }

        /// Append the rows of optional bin packing load \a r of \a source.
        void
        append_optional_bin_packing_rows(LegalizeEmitter& out, const PackingPools& source, const PackingRecord& r) {
            const auto m = r.first_count, n = r.second_count;
            if (!m) {
                for (std::uint32_t i = 0; i < n; i++)
                    append_scheduling_bool_linear(out, {{source.presences[r.presence_first + i], 1}}, IRT_EQ, 0, r.ipl);
                return;
            }
            if (static_cast<std::uint64_t>(m) * n > UINT32_MAX)
                throw ModelLimitExceeded("Model::compile: packing selector count exhausted");
            Pool<std::uint32_t> hits(static_cast<std::size_t>(m) * n);
            const int last = static_cast<int>(static_cast<long long>(r.offset) + m - 1);
            for (std::uint32_t i = 0; i < n; i++) {
                const auto bin = source.variables[r.variable_first + m + i];
                const auto present = source.presences[r.presence_first + i];
                append_scheduling_linear(out, {{bin, 1}}, IRT_GQ, r.offset, r.ipl, present);
                append_scheduling_linear(out, {{bin, 1}}, IRT_LQ, last, r.ipl, present);
                for (std::uint32_t j = 0; j < m; j++) {
                    const auto equal = fresh_scheduling_bool(out);
                    append_scheduling_linear(out, {{bin, 1}}, IRT_EQ, r.offset + static_cast<int>(j), r.ipl, equal,
                                             RM_EQV);
                    hits[static_cast<std::size_t>(j) * n + i] =
                        append_channel(out, append_conjunction(out, present, equal, r.ipl), r.ipl);
                }
            }
            Pool<LinearTerm> load;
            load.reserve(n + 1U);
            for (std::uint32_t j = 0; j < m; j++) {
                load.clear();
                for (std::uint32_t i = 0; i < n; i++)
                    load.push_back({hits[static_cast<std::size_t>(j) * n + i], source.values[r.value_first + i]});
                load.push_back({source.variables[r.variable_first + j], -1});
                append_scheduling_linear(out, load, IRT_EQ, 0, r.ipl);
            }
        }

    } // namespace

    /*
     * Packing records native posting cannot take are rewritten; bin packing
     * loads, multidimensional bin packing and strict rectangles are copied.
     * - Nonstrict rectangles become optional strict rectangles in which a
     *   rectangle is present when its width and height are positive, and
     *   its own presence holds when it has one.
     * - A knapsack becomes x[i] >= 0, W >= 0, P >= 0,
     *   sum(weight[i]*x[i]) = W and sum(profit[i]*x[i]) = P.
     * - An optional bin packing load over m bins becomes
     *   p[i] -> offset <= bin[i] < offset + m, 0/1 channels h[j][i] of
     *   p[i] & bin[i] = offset + j, and load[j] = sum(size[i]*h[j][i]);
     *   without bins every item is absent.
     */
    void
    legalize_packing(Store& s) {
        if (!s.scheduling)
            return;
        bool needed = false;
        for (const auto& op : s.operations)
            if (op.kind == OperationKind::Packing &&
                (s.scheduling->packing.records[op.index].kind != PackingKind::BinPackingLoad &&
                 s.scheduling->packing.records[op.index].kind != PackingKind::Multidimensional &&
                 s.scheduling->packing.records[op.index].kind != PackingKind::RectangleStrict)) {
                needed = true;
                break;
            }
        if (!needed)
            return;
        LegalizeEmitter out(s, "packing");
        const PackingPools& old = s.scheduling->packing;
        PackingPools packing;
        ensure_module(s.core);
        out.reserve_operations(s.operations.size());
        compilation_check();
        Pool<std::uint32_t> producers(old.records.size(), UINT32_MAX);
        for (const auto& op : s.operations) {
            if (op.kind == OperationKind::PackingAssign) {
                auto assignment = old.assignments[op.index];
                assignment.producer = producers[assignment.producer];
                auto kept = op;
                kept.index = next_index(packing.assignments);
                packing.assignments.push_back(assignment);
                keep_operation(out, kept);
                continue;
            }
            if (op.kind != OperationKind::Packing) {
                keep_operation(out, op);
                continue;
            }
            const auto& r = old.records[op.index];
            switch (r.kind) {
            case PackingKind::BinPackingLoad:
            case PackingKind::Multidimensional:
            case PackingKind::RectangleStrict:
                copy_packing_record(out, packing, producers, old, op);
                break;
            case PackingKind::RectangleNonstrict:
                append_nonstrict_rectangles(out, packing, old, r);
                break;
            case PackingKind::Knapsack:
                append_knapsack_rows(out, old, r);
                break;
            case PackingKind::OptionalBinPackingLoad:
                append_optional_bin_packing_rows(out, old, r);
                break;
            }
        }
        compilation_check();
        out.commit([&]() noexcept { s.scheduling->packing = std::move(packing); });
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
