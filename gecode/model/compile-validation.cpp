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
#include <gecode/model.hh>
#include <gecode/model/compile-internal.hpp>

#include <limits>
#include <type_traits>
#include <utility>

namespace Gecode::ModelDetail {

    namespace {

        /// Throw unless the \a count terms from \a first in \a payload, of
        /// operation \a operation, have nonzero coefficients and ascending
        /// variables.
        template <class Terms>
        void
        validate_normalized_terms(const Terms& payload, std::uint32_t first, std::uint32_t count,
                                  const std::string& key, std::size_t operation) {
            if (first > payload.size() || count > payload.size() - first)
                throw ModelInvalidState("Model::compile: pass '" + key + "': invalid linear span at operation " +
                                        std::to_string(operation));
            for (std::uint32_t i = 0; i < count; ++i)
                if (payload[first + i].coefficient == 0 ||
                    (i && payload[first + i - 1].variable >= payload[first + i].variable))
                    throw ModelInvalidState("Model::compile: pass '" + key +
                                            "': normalization postcondition failed at operation " +
                                            std::to_string(operation));
        }

        /// Return why constant element record \a index of \a records lacks its
        /// prepared array in \a indexes, or nullptr.
        template <class Records>
        const char*
        unprepared_element(const Records& records, const Pool<std::uint32_t>* indexes,
                           const ExtensionalPayloads* payloads, std::uint32_t index) {
            const auto& r = records[index];
            if (r.payload_kind != ModelElementPayloadKind::ConstantInt &&
                r.payload_kind != ModelElementPayloadKind::ConstantBool)
                return nullptr;
            const bool prepared =
                indexes && indexes->size() == records.size() && (*indexes)[index] < payloads->element_arrays.size() &&
                payloads->element_arrays[(*indexes)[index]].size() == static_cast<int>(r.payload_count);
            return prepared ? nullptr : "element payload was not prepared";
        }

        /// Return why \a op lacks the extensional payload that lowering
        /// needs from \a payloads, or nullptr.
        const char*
        unprepared_payload(const Store& s, const ExtensionalPayloads* payloads, const Operation& op) {
            if (op.kind == OperationKind::Table) {
                const ModelTableKind kind = s.lookups->tables[op.index].kind;
                if (kind != ModelTableKind::IntegerTable && kind != ModelTableKind::BooleanTable)
                    return nullptr;
                const bool prepared = payloads && payloads->table_payloads.size() == s.lookups->tables.size() &&
                                      payloads->table_payload(op.index) < payloads->tuple_sets.size();
                return prepared ? nullptr : "table payload was not prepared";
            }
            if (op.kind == OperationKind::Extensional) {
                const bool prepared = payloads && payloads->automaton_payloads.size() == s.automata->records.size() &&
                                      payloads->automaton_payload(op.index) < payloads->automata.size();
                return prepared ? nullptr : "automaton payload was not prepared";
            }
            if (op.kind == OperationKind::Element)
                return unprepared_element(s.lookups->elements, payloads ? &payloads->element_payloads : nullptr,
                                          payloads, op.index);
            if (op.kind == OperationKind::Element2D)
                return unprepared_element(s.lookups->elements2d, payloads ? &payloads->element2d_payloads : nullptr,
                                          payloads, op.index);
            return nullptr;
        }

    } // namespace

    void
    validate_normalized(const Store& s, const std::string& key) {
        for (std::size_t i = 0; i < s.operations.size(); ++i) {
            const auto& operation = s.operations[i];
            if (operation.kind == OperationKind::Linear || operation.kind == OperationKind::Reified) {
                const auto index = operation.kind == OperationKind::Linear
                                       ? operation.index
                                       : s.core->reifications[operation.index].linear;
                const auto& row = s.linears[index];
                validate_normalized_terms(s.linear_terms, row.first, row.count, key, i);
            } else if (operation.kind == OperationKind::BoolLinear) {
                const auto& row = s.core->bool_linears[operation.index];
                validate_normalized_terms(s.core->bool_linear_terms, row.first, row.count, key, i);
            }
        }
    }

    void
    validate_pass_readiness(const Store& s, const ExtensionalPayloads* payloads, const std::string& key, bool final,
                            std::size_t checked_through) {
        if (s.objective.kind == ObjectiveKind::Pending && (final || checked_through > PassExpressionLegalization))
            throw ModelInvalidState("Model::compile: pass '" + key + "': objective still requires legalization");
        const bool expects_payloads = final || checked_through > PassLoweringPreparation;
        for (std::size_t ordinal = 0; ordinal < s.operations.size(); ordinal++) {
            const Operation& op = s.operations[ordinal];
            const std::size_t owner = owning_slot(s, op);
            const char* problem = nullptr;
            if (owner != BuiltinPassCount && (final || checked_through > owner))
                problem = "operation still requires legalization";
            else if (expects_payloads)
                problem = unprepared_payload(s, payloads, op);
            if (problem)
                throw ModelInvalidState("Model::compile: pass '" + key + "': operation " + std::to_string(ordinal) +
                                        ": " + problem);
        }
    }

#ifndef NDEBUG
    namespace {

        void
        validate_packing(const ModelDetail::Store& s) {
            ModelDetail::BitPool preceding(s.scheduling ? s.scheduling->packing.records.size() : 0, false);
            for (const auto& op : s.operations) {
                if (op.kind == ModelDetail::OperationKind::PackingAssign) {
                    if (!s.scheduling || op.index >= s.scheduling->packing.assignments.size())
                        throw ModelInvalidState("Model::compile: corrupt packing assignment");
                    const auto& r = s.scheduling->packing.assignments[op.index];
                    if (r.producer >= s.scheduling->packing.records.size() ||
                        s.scheduling->packing.records[r.producer].kind != ModelDetail::PackingKind::Multidimensional ||
                        (r.selection != std::to_underlying(IntAssign::SEL_MIN) &&
                         r.selection != std::to_underlying(IntAssign::SEL_MED) &&
                         r.selection != std::to_underlying(IntAssign::SEL_MAX)))
                        throw ModelInvalidState("Model::compile: corrupt packing assignment");
                    if (!preceding[r.producer])
                        throw ModelInvalidState("Model::compile: packing assignment precedes producer");
                    continue;
                }
                if (op.kind != ModelDetail::OperationKind::Packing)
                    continue;
                if (!s.scheduling || op.index >= s.scheduling->packing.records.size())
                    throw ModelInvalidState("Model::compile: corrupt packing record index");
                const auto& r = s.scheduling->packing.records[op.index];
                if (static_cast<unsigned char>(r.kind) >
                        static_cast<unsigned char>(ModelDetail::PackingKind::Multidimensional) ||
                    !ModelDetail::valid_propagation_level(r.ipl))
                    throw ModelInvalidState("Model::compile: corrupt packing record");
                const bool knapsack = r.kind == ModelDetail::PackingKind::Knapsack;
                const bool rectangle = rectangle_kind(r.kind);
                const bool multi = r.kind == ModelDetail::PackingKind::Multidimensional;
                const std::uint64_t variables = ModelDetail::packing_variable_width(r);
                const std::uint64_t values = ModelDetail::packing_value_width(r);
                const std::uint64_t presences = ModelDetail::packing_presence_width(r);
                if (variables > UINT32_MAX || values > UINT32_MAX || (knapsack && (r.second_count || r.offset)) ||
                    (rectangle &&
                     (r.second_count || r.offset ||
                      (r.flags & ~(ModelDetail::PackingFlag::fixed_sizes | ModelDetail::PackingFlag::optional |
                                   ModelDetail::PackingFlag::explicit_ends)) ||
                      ((r.flags & ModelDetail::PackingFlag::explicit_ends) &&
                       (r.kind != ModelDetail::PackingKind::RectangleStrict ||
                        (r.flags & ModelDetail::PackingFlag::fixed_sizes))))) ||
                    (!rectangle && r.flags) ||
                    (multi &&
                     (r.offset <= 0 || r.first_count % static_cast<unsigned int>(r.offset) != 0 ||
                      static_cast<std::uint64_t>(r.second_count) * r.offset > std::numeric_limits<int>::max() ||
                      r.first_count > std::numeric_limits<int>::max())) ||
                    !ModelDetail::valid_span(r.variable_first, variables, s.scheduling->packing.variables.size()) ||
                    !ModelDetail::valid_span(r.value_first, values, s.scheduling->packing.values.size()) ||
                    !ModelDetail::valid_span(r.presence_first, presences, s.scheduling->packing.presences.size()))
                    throw ModelInvalidState("Model::compile: corrupt packing pools");
                if (!knapsack && !rectangle && !multi && r.first_count)
                    try {
                        Int::Limits::check(static_cast<long long>(r.offset) + r.first_count - 1, "Model::compile");
                    } catch (const Int::OutOfLimits&) {
                        throw ModelInvalidState("Model::compile: corrupt packing bin range");
                    }
                for (std::uint64_t i = 0; i < variables; i++)
                    if (s.scheduling->packing.variables[r.variable_first + i] >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt packing variable");
                for (std::uint64_t i = 0; i < values; i++)
                    if (s.scheduling->packing.values[r.value_first + i] < 0)
                        throw ModelInvalidState("Model::compile: corrupt packing weight");
                if (presences)
                    for (std::uint32_t i = 0; i < presences; i++)
                        if (s.scheduling->packing.presences[r.presence_first + i] >= s.bool_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt packing presence");
                if (multi)
                    preceding.set(op.index, true);
            }
        }

        void
        validate_array_updates(const ModelDetail::Store& s) {
            for (const auto& op : s.operations) {
                if (op.kind != ModelDetail::OperationKind::ArrayUpdate)
                    continue;
                if (!s.globals || op.index >= s.globals->array_updates.records.size())
                    throw ModelInvalidState("Model::compile: corrupt array update record index");
                const auto& r = s.globals->array_updates.records[op.index];
                const std::uint64_t width = 2ULL * r.input_count + 2ULL * r.update_count;
                if (static_cast<unsigned char>(r.kind) >
                        static_cast<unsigned char>(ModelDetail::ArrayUpdateKind::WritesSeq) ||
                    (r.kind == ModelDetail::ArrayUpdateKind::Write && r.update_count != 1U) || width > UINT32_MAX ||
                    !ModelDetail::valid_span(r.variable_first, width, s.globals->array_updates.variables.size()) ||
                    !ModelDetail::valid_propagation_level(r.ipl))
                    throw ModelInvalidState("Model::compile: corrupt array update record");
                if (r.update_count && r.input_count) {
                    try {
                        Int::Limits::check(static_cast<long long>(r.offset) + r.input_count - 1U, "Model::compile");
                    } catch (const Int::OutOfLimits&) {
                        throw ModelInvalidState("Model::compile: corrupt array update index range");
                    }
                }
                for (std::uint64_t i = 0; i < width; i++)
                    if (s.globals->array_updates.variables[r.variable_first + i] >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt array update variable");
            }
        }

        /// Whether a cumulative scheduling record of \a kind may have explicit
        /// ends.
        bool
        takes_explicit_ends(ModelDetail::CumulativeSchedulingKind kind) {
            using Kind = ModelDetail::CumulativeSchedulingKind;
            switch (kind) {
            case Kind::Cumulative:
            case Kind::OptionalCumulative:
            case Kind::Cumulatives:
            case Kind::FlexibleUnary:
            case Kind::OptionalFlexibleUnary:
                return true;
            case Kind::OptionalCumulatives:
            case Kind::FixedCumulative:
            case Kind::FixedCumulatives:
                return false;
            }
            return false;
        }

        /// Whether a cumulative scheduling record of \a kind may have typed
        /// tasks.
        bool
        takes_task_types(ModelDetail::CumulativeSchedulingKind kind) {
            using Kind = ModelDetail::CumulativeSchedulingKind;
            return kind == Kind::Cumulative || kind == Kind::OptionalCumulative || kind == Kind::FlexibleUnary ||
                   kind == Kind::OptionalFlexibleUnary;
        }

        void
        validate_unary_scheduling(const ModelDetail::Store& s) {
            for (const auto& operation : s.operations) {
                if (operation.kind == ModelDetail::OperationKind::SpanScheduling) {
                    if (!s.scheduling || operation.index >= s.scheduling->span_records.size())
                        throw ModelInvalidState("Model::compile: corrupt span scheduling record index");
                    const auto& r = s.scheduling->span_records[operation.index];
                    if (static_cast<unsigned int>(r.kind) >
                            static_cast<unsigned int>(ModelDetail::SpanSchedulingKind::Alternative) ||
                        !ModelDetail::valid_propagation_level(r.ipl) || r.count > (UINT32_MAX - 2U) / 2U ||
                        !ModelDetail::valid_span(r.variable_first, 2U + 2U * r.count,
                                                 s.scheduling->span_variables.size()) ||
                        !ModelDetail::valid_span(r.presence_first, 1U + r.count, s.scheduling->span_presences.size()))
                        throw ModelInvalidState("Model::compile: corrupt span scheduling record");
                    for (std::uint32_t i = 0; i < 2U + 2U * r.count; i++)
                        if (s.scheduling->span_variables[r.variable_first + i] >= s.int_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt span scheduling variable");
                    for (std::uint32_t i = 0; i < 1U + r.count; i++)
                        if (s.scheduling->span_presences[r.presence_first + i] >= s.bool_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt span scheduling presence");
                    continue;
                }
                if (operation.kind == ModelDetail::OperationKind::CumulativeScheduling) {
                    if (!s.scheduling || operation.index >= s.scheduling->cumulative_records.size())
                        throw ModelInvalidState("Model::compile: corrupt cumulative scheduling record index");
                    const auto& r = s.scheduling->cumulative_records[operation.index];
                    if (static_cast<unsigned int>(r.kind) >
                            static_cast<unsigned int>(ModelDetail::CumulativeSchedulingKind::OptionalFlexibleUnary) ||
                        r.upper > 1U || !ModelDetail::valid_propagation_level(r.ipl) ||
                        (r.flags & ~ModelDetail::CumulativeSchedulingFlag::all) != 0 ||
                        (ModelDetail::has_explicit_ends(r) && !takes_explicit_ends(r.kind)) ||
                        (ModelDetail::has_task_types(r) &&
                         (ModelDetail::has_explicit_ends(r) || !takes_task_types(r.kind))))
                        throw ModelInvalidState("Model::compile: corrupt cumulative scheduling record");
                    const std::uint32_t vw = cumulative_variable_width(r);
                    const std::uint32_t xw = cumulative_value_width(r);
                    if (!ModelDetail::valid_span(r.variable_first, vw, s.scheduling->cumulative_variables.size()) ||
                        !ModelDetail::valid_span(r.value_first, xw, s.scheduling->cumulative_values.size()))
                        throw ModelInvalidState("Model::compile: corrupt cumulative scheduling pools");
                    // The task types follow the fixed times.
                    for (std::uint32_t i = 0; ModelDetail::has_task_types(r) && i < r.count; i++) {
                        const int type = s.scheduling->cumulative_values[r.value_first + r.count + i];
                        if (type < 0 || type > std::to_underlying(TT_FIXED_END))
                            throw ModelInvalidState("Model::compile: corrupt cumulative task type");
                    }
                    for (std::uint32_t i = 0; i < vw; i++)
                        if (s.scheduling->cumulative_variables[r.variable_first + i] >= s.int_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt cumulative variable");
                    const bool optional = ModelDetail::has_task_presences(r.kind);
                    if (optional && !ModelDetail::valid_span(r.presence_first, r.count, s.scheduling->presences.size()))
                        throw ModelInvalidState("Model::compile: corrupt cumulative presence pool");
                    if (optional)
                        for (std::uint32_t i = 0; i < r.count; i++)
                            if (s.scheduling->presences[r.presence_first + i] >= s.bool_domains.size())
                                throw ModelInvalidState("Model::compile: corrupt cumulative presence");
                    if (ModelDetail::has_capacity_variable(r) && r.capacity >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt cumulative capacity");
                    continue;
                }
                if (operation.kind != ModelDetail::OperationKind::UnaryScheduling)
                    continue;
                if (!s.scheduling || operation.index >= s.scheduling->unary_records.size())
                    throw ModelInvalidState("Model::compile: corrupt unary scheduling record index");
                const auto& r = s.scheduling->unary_records[operation.index];
                if (r.optional > 1U || !ModelDetail::valid_propagation_level(r.ipl) ||
                    !ModelDetail::valid_span(r.first, r.count, s.scheduling->starts.size()) ||
                    !ModelDetail::valid_span(r.first, r.count, s.scheduling->durations.size()) ||
                    (r.optional && !ModelDetail::valid_span(r.presence_first, r.count, s.scheduling->presences.size())))
                    throw ModelInvalidState("Model::compile: corrupt unary scheduling record");
                for (std::uint32_t i = 0; i < r.count; i++) {
                    const auto start = s.scheduling->starts[r.first + i];
                    const int duration = s.scheduling->durations[r.first + i];
                    if (start >= s.int_domains.size() || duration < 0)
                        throw ModelInvalidState("Model::compile: corrupt unary scheduling task");
                    try {
                        Int::Limits::check(static_cast<long long>(s.int_domains[start].max) + duration,
                                           "Model::compile");
                    } catch (const Int::OutOfLimits&) {
                        throw ModelInvalidState("Model::compile: corrupt unary scheduling end bound");
                    }
                    if (r.optional && s.scheduling->presences[r.presence_first + i] >= s.bool_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt unary scheduling presence");
                }
            }
        }

        void
        validate_orders(const ModelDetail::Store& s) {
            for (const auto& op : s.operations)
                if (op.kind == ModelDetail::OperationKind::Order) {
                    if (!s.globals || op.index >= s.globals->orders.records.size())
                        throw ModelInvalidState("Model::compile: corrupt order record index");
                    const auto& r = s.globals->orders.records[op.index];
                    if (static_cast<unsigned char>(r.kind) > static_cast<unsigned char>(ModelDetail::OrderKind::Set) ||
                        static_cast<unsigned char>(r.opcode) >
                            static_cast<unsigned char>(ModelDetail::OrderOpcode::LexNotEqual) ||
                        r.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
                        r.second_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
                        r.third_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
                        r.presence_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
                        throw ModelInvalidState("Model::compile: corrupt order record");
                    const auto& p = r.kind == ModelDetail::OrderKind::Integer   ? s.globals->orders.integers
                                    : r.kind == ModelDetail::OrderKind::Boolean ? s.globals->orders.booleans
                                                                                : s.globals->orders.sets;
                    if (!ModelDetail::valid_span(r.first, r.count, p.size()) ||
                        !ModelDetail::valid_span(r.second_first, r.second_count, p.size()) ||
                        !ModelDetail::valid_span(r.third_first, r.third_count, p.size()) ||
                        !ModelDetail::valid_span(r.presence_first, r.presence_count,
                                                 s.globals->orders.presences.size()))
                        throw ModelInvalidState("Model::compile: corrupt order span");
                    // An integer Sort may carry its permutation as the third block.
                    if ((r.opcode == ModelDetail::OrderOpcode::Sort || r.opcode == ModelDetail::OrderOpcode::ArgSort) &&
                        (r.count != r.second_count ||
                         (r.third_count != 0 &&
                          (r.opcode != ModelDetail::OrderOpcode::Sort || r.kind != ModelDetail::OrderKind::Integer ||
                           r.third_count != r.count))))
                        throw ModelInvalidState("Model::compile: corrupt order width");
                    if (r.opcode == ModelDetail::OrderOpcode::SortBy &&
                        (r.count != r.second_count || r.count != r.third_count))
                        throw ModelInvalidState("Model::compile: corrupt sort_by width");
                    const bool is_relation_order = r.opcode == ModelDetail::OrderOpcode::StrictIncreasing ||
                                                   r.opcode == ModelDetail::OrderOpcode::StrictDecreasing ||
                                                   r.opcode == ModelDetail::OrderOpcode::LexEqual ||
                                                   r.opcode == ModelDetail::OrderOpcode::LexNotEqual;
                    // Boolean orders take only array disequality among these opcodes.
                    const bool has_relation_kind = r.kind == ModelDetail::OrderKind::Integer ||
                                                   (r.kind == ModelDetail::OrderKind::Boolean &&
                                                    r.opcode == ModelDetail::OrderOpcode::LexNotEqual);
                    if (is_relation_order && (!has_relation_kind || r.presence_count != 0 || r.third_count != 0 ||
                                              ((r.opcode == ModelDetail::OrderOpcode::StrictIncreasing ||
                                                r.opcode == ModelDetail::OrderOpcode::StrictDecreasing) &&
                                               r.second_count != 0)))
                        throw ModelInvalidState("Model::compile: corrupt integer relation order");
                    if ((r.flags & 1U) != (r.presence_count != 0) ||
                        (r.opcode == ModelDetail::OrderOpcode::TaskOrder
                             ? (r.kind != ModelDetail::OrderKind::Integer || r.count != 2 || r.second_count != 0 ||
                                r.third_count != 0 || r.presence_count != 1)
                             : (r.presence_count && r.presence_count != r.count)))
                        throw ModelInvalidState("Model::compile: corrupt order presence span");
                }
        }
        void
        validate_symmetries(const ModelDetail::Store& s) {
            for (const auto& op : s.operations)
                if (op.kind == ModelDetail::OperationKind::Symmetry) {
                    if (!s.globals || op.index >= s.globals->symmetries.records.size())
                        throw ModelInvalidState("Model::compile: corrupt symmetry record index");
                    const auto& r = s.globals->symmetries.records[op.index];
                    if (r.square > 1U || r.rows == 0 || r.width > static_cast<std::uint32_t>(INT_MAX) ||
                        r.rows > static_cast<std::uint32_t>(INT_MAX) || !ModelDetail::valid_propagation_level(r.ipl) ||
                        !ModelDetail::valid_span(r.variable_first, r.variable_count,
                                                 s.globals->symmetries.variables.size()))
                        throw ModelInvalidState("Model::compile: corrupt symmetry record");
                    for (std::uint32_t i = 0; i < r.variable_count; i++)
                        if (s.globals->symmetries.variables[r.variable_first + i] >= s.int_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt symmetry variable");
                    if (r.square) {
                        if (static_cast<std::uint64_t>(r.width) * r.width != r.variable_count || r.rows != 1 ||
                            !ModelDetail::valid_span(r.permutation_first, 0, s.globals->symmetries.permutations.size()))
                            throw ModelInvalidState("Model::compile: corrupt square symmetry");
                    } else {
                        const std::uint64_t n = static_cast<std::uint64_t>(r.rows) * r.width;
                        if (r.width != r.variable_count || n > UINT32_MAX ||
                            !ModelDetail::valid_span(r.permutation_first, static_cast<std::uint32_t>(n),
                                                     s.globals->symmetries.permutations.size()))
                            throw ModelInvalidState("Model::compile: corrupt permutation symmetry");
                        ModelDetail::Pool<unsigned char> seen(r.width, 0);
                        for (std::uint32_t row = 0; row < r.rows; row++) {
                            std::ranges::fill(seen, 0);
                            for (std::uint32_t i = 0; i < r.width; i++) {
                                const auto v =
                                    s.globals->symmetries.permutations[r.permutation_first + row * r.width + i];
                                if (v >= r.width || seen[v])
                                    throw ModelInvalidState("Model::compile: corrupt symmetry permutation");
                                seen[v] = 1;
                            }
                        }
                    }
                }
        }
        void
        validate_output_callbacks(const ModelDetail::Store& s) {
            if (!s.output)
                return;
            if (s.output->callbacks.size() != s.output->callback_records.size())
                throw ModelInvalidState("Model::compile: corrupt output callback records");
            for (const auto& record : s.output->callback_records) {
                if (!ModelDetail::valid_span(record.int_first, record.int_count,
                                             s.output->callback_dependencies.size()) ||
                    !ModelDetail::valid_span(record.bool_first, record.bool_count,
                                             s.output->callback_dependencies.size()))
                    throw ModelInvalidState("Model::compile: corrupt output callback dependency span");
                for (std::uint32_t i = 0; i < record.int_count; i++)
                    if (s.output->callback_dependencies[record.int_first + i] >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt output integer dependency");
                for (std::uint32_t i = 0; i < record.bool_count; i++)
                    if (s.output->callback_dependencies[record.bool_first + i] >= s.bool_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt output Boolean dependency");
            }
        }

    } // namespace

    /// Return whether every record of \a s is structurally sound.
    bool
    has_sound_records(const ModelDetail::Store& s) {
        try {
            validate_unary_scheduling(s);
            validate_packing(s);
            validate_array_updates(s);
            validate_orders(s);
            validate_symmetries(s);
        } catch (const ModelInvalidState&) {
            return false;
        }
        return true;
    }

    /// Return whether the output callback records of \a s are sound.
    bool
    has_sound_output(const ModelDetail::Store& s) {
        try {
            validate_output_callbacks(s);
        } catch (const ModelInvalidState&) {
            return false;
        }
        return true;
    }
#endif

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
