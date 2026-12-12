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
#include <gecode/model.hh>
#include <gecode/model/inspection-internal.hpp>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/records/boolean.hh>
#include <gecode/model/records/channel.hh>
#include <gecode/model/records/expression.hh>
#include <gecode/model/records/global.hh>
#include <gecode/model/records/linear.hh>

namespace Gecode {

    using ModelDetail::Access;
    using ModelDetail::entry_store;
    using ModelDetail::inspector_payload;
    using ModelDetail::make_reification;
    using ModelDetail::no_variables;
    using ModelDetail::pass_records;
    using ModelDetail::PassView;
    using ModelDetail::Store;
    using ModelDetail::stored;

    // Integer linear

    namespace {
        /// Return the terms of integer linear \a linear of \a s.
        ModelRecordView<ModelIntTerm>
        linear_terms(const Store& s, std::uint32_t linear) {
            const ModelDetail::LinearRecord& r = s.linears[linear];
            return ModelDetail::inspector_records<ModelIntTerm>(s.linear_terms, r.first, r.count);
        }
    } // namespace

    std::uint32_t
    ModelIntTerm::variable() const noexcept {
        return stored<ModelDetail::LinearTerm>(_record).variable;
    }

    int
    ModelIntTerm::coefficient() const noexcept {
        return stored<ModelDetail::LinearTerm>(_record).coefficient;
    }

    IntRelType
    ModelIntLinearRecord::relation() const noexcept {
        return static_cast<IntRelType>(stored<ModelDetail::LinearRecord>(_record).relation);
    }

    int
    ModelIntLinearRecord::right() const noexcept {
        return stored<ModelDetail::LinearRecord>(_record).right;
    }

    IntPropLevel
    ModelIntLinearRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::LinearRecord>(_record).ipl);
    }

    ModelPassRecords<ModelIntLinearRecord>
    ModelIntLinear::records(const ModelPassContext& context) {
        return pass_records<ModelIntLinearRecord>(context, PassView::IntLinear);
    }

    ModelRecordView<ModelIntTerm>
    ModelIntLinear::terms(const ModelPassContext& context, std::size_t record) {
        return linear_terms(entry_store(context, PassView::IntLinear, record), static_cast<std::uint32_t>(record));
    }

    // Reified integer linear

    ModelReification
    ModelReifiedLinearRecord::reification() const noexcept {
        const auto& r = stored<ModelDetail::ReifiedRecord>(_record);
        return make_reification(true, r.control, r.mode, r.literal);
    }

    ModelPassRecords<ModelReifiedLinearRecord>
    ModelReifiedLinear::records(const ModelPassContext& context) {
        return pass_records<ModelReifiedLinearRecord>(context, PassView::ReifiedLinear);
    }

    ModelIntLinearRecord
    ModelReifiedLinear::linear(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::ReifiedLinear, record);
        return Access::make<ModelIntLinearRecord>(
            static_cast<const void*>(&s.linears[s.core->reifications[record].linear]));
    }

    ModelRecordView<ModelIntTerm>
    ModelReifiedLinear::terms(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::ReifiedLinear, record);
        return linear_terms(s, s.core->reifications[record].linear);
    }

    // Boolean linear

    std::uint32_t
    ModelBoolTerm::variable() const noexcept {
        return stored<ModelDetail::BoolLinearTerm>(_record).variable;
    }

    int
    ModelBoolTerm::coefficient() const noexcept {
        return stored<ModelDetail::BoolLinearTerm>(_record).coefficient;
    }

    IntRelType
    ModelBoolLinearRecord::relation() const noexcept {
        return static_cast<IntRelType>(stored<ModelDetail::BoolLinearRecord>(_record).relation);
    }

    std::uint32_t
    ModelBoolLinearRecord::right() const noexcept {
        return static_cast<std::uint32_t>(stored<ModelDetail::BoolLinearRecord>(_record).right);
    }

    bool
    ModelBoolLinearRecord::constant_right() const noexcept {
        return !stored<ModelDetail::BoolLinearRecord>(_record).right_variable;
    }

    ModelReification
    ModelBoolLinearRecord::reification() const noexcept {
        const auto& r = stored<ModelDetail::BoolLinearRecord>(_record);
        return make_reification(r.controlled != 0, r.control, r.mode, r.literal);
    }

    IntPropLevel
    ModelBoolLinearRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::BoolLinearRecord>(_record).ipl);
    }

    ModelPassRecords<ModelBoolLinearRecord>
    ModelBoolLinear::records(const ModelPassContext& context) {
        return pass_records<ModelBoolLinearRecord>(context, PassView::BoolLinear);
    }

    ModelRecordView<ModelBoolTerm>
    ModelBoolLinear::terms(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::BoolLinear, record);
        const auto& core = *s.core;
        const auto& r = core.bool_linears[record];
        return Access::make<ModelRecordView<ModelBoolTerm>>(
            static_cast<const void*>(r.count ? core.bool_linear_terms.data() + r.first : nullptr), std::size_t{r.count},
            sizeof(ModelDetail::BoolLinearTerm));
    }

    // Boolean relation

    namespace {
        const ModelDetail::BoolRelationRecord&
        bool_relation(const void* record) noexcept {
            return stored<ModelDetail::BoolRelationRecord>(record);
        }
    } // namespace

    IntRelType
    ModelBoolRelationRecord::relation() const noexcept {
        return ModelDetail::bool_relation_type(bool_relation(_record).opcode);
    }

    std::uint32_t
    ModelBoolRelationRecord::left() const noexcept {
        return bool_relation(_record).left;
    }

    std::uint32_t
    ModelBoolRelationRecord::right() const noexcept {
        return bool_relation(_record).right;
    }

    ModelReification
    ModelBoolRelationRecord::reification() const noexcept {
        const auto& r = bool_relation(_record);
        const bool literal = (r.terminals & ModelDetail::BoolRelationTerminal::control_literal) != 0;
        return make_reification(ModelDetail::bool_relation_is_reified(r), r.control, r.mode,
                                literal ? r.control + 1 : 0);
    }

    bool
    ModelBoolRelationRecord::constant_left() const noexcept {
        return (bool_relation(_record).terminals & ModelDetail::BoolRelationTerminal::left_literal) != 0;
    }

    bool
    ModelBoolRelationRecord::constant_right() const noexcept {
        return (bool_relation(_record).terminals & ModelDetail::BoolRelationTerminal::right_literal) != 0;
    }

    IntPropLevel
    ModelBoolRelationRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(bool_relation(_record).ipl);
    }

    ModelPassRecords<ModelBoolRelationRecord>
    ModelBoolRelation::records(const ModelPassContext& context) {
        return pass_records<ModelBoolRelationRecord>(context, PassView::BoolRelation);
    }

    // Boolean connective

    namespace {
        const ModelDetail::BoolConnectiveRecord&
        connective(const void* record) noexcept {
            return stored<ModelDetail::BoolConnectiveRecord>(record);
        }
    } // namespace

    ModelBoolConnectiveOpcode
    ModelBoolConnectiveRecord::opcode() const noexcept {
        return connective(_record).opcode;
    }

    std::uint32_t
    ModelBoolConnectiveRecord::left() const noexcept {
        return connective(_record).left;
    }

    std::uint32_t
    ModelBoolConnectiveRecord::right() const noexcept {
        return connective(_record).right;
    }

    std::uint32_t
    ModelBoolConnectiveRecord::result() const noexcept {
        return connective(_record).result;
    }

    bool
    ModelBoolConnectiveRecord::constant_left() const noexcept {
        return (connective(_record).terminals & ModelDetail::BoolConnectiveTerminal::left_literal) != 0;
    }

    bool
    ModelBoolConnectiveRecord::constant_right() const noexcept {
        return (connective(_record).terminals & ModelDetail::BoolConnectiveTerminal::right_literal) != 0;
    }

    bool
    ModelBoolConnectiveRecord::constant_result() const noexcept {
        return (connective(_record).terminals & ModelDetail::BoolConnectiveTerminal::result_literal) != 0;
    }

    IntPropLevel
    ModelBoolConnectiveRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(connective(_record).ipl);
    }

    ModelPassRecords<ModelBoolConnectiveRecord>
    ModelBoolConnective::records(const ModelPassContext& context) {
        return pass_records<ModelBoolConnectiveRecord>(context, PassView::BoolConnective);
    }

    // Boolean aggregate

    ModelBoolAggregateOpcode
    ModelBoolAggregateRecord::opcode() const noexcept {
        return stored<ModelDetail::BoolAggregateRecord>(_record).opcode;
    }

    std::uint32_t
    ModelBoolAggregateRecord::result() const noexcept {
        return stored<ModelDetail::BoolAggregateRecord>(_record).result;
    }

    bool
    ModelBoolAggregateRecord::constant_result() const noexcept {
        return stored<ModelDetail::BoolAggregateRecord>(_record).result_literal != 0;
    }

    IntPropLevel
    ModelBoolAggregateRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::BoolAggregateRecord>(_record).ipl);
    }

    ModelPassRecords<ModelBoolAggregateRecord>
    ModelBoolAggregate::records(const ModelPassContext& context) {
        return pass_records<ModelBoolAggregateRecord>(context, PassView::BoolAggregate);
    }

    std::span<const std::uint32_t>
    ModelBoolAggregate::variables(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::BoolAggregate, record);
        const auto& r = s.core->aggregates[record];
        return inspector_payload(s.core->bool_arrays, r.first, r.count);
    }

    // Clauses

    BoolOpType
    ModelClauseRecord::operation() const noexcept {
        return static_cast<BoolOpType>(stored<ModelDetail::ClauseRecord>(_record).operation);
    }

    int
    ModelClauseRecord::value() const noexcept {
        return stored<ModelDetail::ClauseRecord>(_record).value;
    }

    bool
    ModelClauseRecord::controlled() const noexcept {
        return ModelDetail::clause_has_control(stored<ModelDetail::ClauseRecord>(_record));
    }

    std::uint32_t
    ModelClauseRecord::control() const noexcept {
        return stored<ModelDetail::ClauseRecord>(_record).control;
    }

    IntPropLevel
    ModelClauseRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::ClauseRecord>(_record).ipl);
    }

    std::uint32_t
    ModelClauseTerm::value() const noexcept {
        return stored<ModelDetail::BoolClauseTerm>(_record).value;
    }

    bool
    ModelClauseTerm::constant() const noexcept {
        return stored<ModelDetail::BoolClauseTerm>(_record).literal != 0;
    }

    ModelRawClauseOpcode
    ModelRawClauseRecord::opcode() const noexcept {
        return stored<ModelDetail::RawBoolClauseRecord>(_record).opcode;
    }

    std::uint32_t
    ModelRawClauseRecord::control() const noexcept {
        return stored<ModelDetail::RawBoolClauseRecord>(_record).control;
    }

    bool
    ModelRawClauseRecord::constant_control() const noexcept {
        const auto literal = stored<ModelDetail::RawBoolClauseRecord>(_record).control_literal;
        return literal == 1 || literal == 2;
    }

    IntPropLevel
    ModelRawClauseRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::RawBoolClauseRecord>(_record).ipl);
    }

    ModelPassRecords<ModelClauseRecord>
    ModelClause::records(const ModelPassContext& context) {
        return pass_records<ModelClauseRecord>(context, PassView::Clause);
    }

    std::span<const std::uint32_t>
    ModelClause::positives(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::Clause, record);
        const auto& r = s.clauses[record];
        return inspector_payload(s.bool_variables, r.positive_first, r.positive_count);
    }

    std::span<const std::uint32_t>
    ModelClause::negatives(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::Clause, record);
        const auto& r = s.clauses[record];
        return inspector_payload(s.bool_variables, r.negative_first, r.negative_count);
    }

    ModelPassRecords<ModelRawClauseRecord>
    ModelClause::raw_records(const ModelPassContext& context) {
        return pass_records<ModelRawClauseRecord>(context, PassView::RawClause);
    }

    ModelRecordView<ModelClauseTerm>
    ModelClause::raw_positives(const ModelPassContext& context, std::size_t record) {
        const auto& core = *entry_store(context, PassView::RawClause, record).core;
        const auto& r = core.raw_clauses[record];
        return ModelDetail::inspector_records<ModelClauseTerm>(core.clause_terms, r.first, r.positive_count);
    }

    ModelRecordView<ModelClauseTerm>
    ModelClause::raw_negatives(const ModelPassContext& context, std::size_t record) {
        const auto& core = *entry_store(context, PassView::RawClause, record).core;
        const auto& r = core.raw_clauses[record];
        return ModelDetail::inspector_records<ModelClauseTerm>(core.clause_terms, r.first + r.positive_count,
                                                               r.negative_count);
    }

    // Boolean-integer channel

    ModelChannelOpcode
    ModelChannelRecord::opcode() const noexcept {
        return static_cast<ModelChannelOpcode>(stored<ModelDetail::BoolIntRecord>(_record).opcode);
    }

    std::uint32_t
    ModelChannelRecord::boolean() const noexcept {
        return stored<ModelDetail::BoolIntRecord>(_record).boolean;
    }

    std::uint32_t
    ModelChannelRecord::integer() const noexcept {
        return stored<ModelDetail::BoolIntRecord>(_record).integer;
    }

    bool
    ModelChannelRecord::constant_boolean() const noexcept {
        return (stored<ModelDetail::BoolIntRecord>(_record).operands & ModelDetail::BoolIntOperand::bool_literal) != 0;
    }

    bool
    ModelChannelRecord::constant_integer() const noexcept {
        return (stored<ModelDetail::BoolIntRecord>(_record).operands & ModelDetail::BoolIntOperand::int_literal) != 0;
    }

    IntPropLevel
    ModelChannelRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::BoolIntRecord>(_record).ipl);
    }

    ModelPassRecords<ModelChannelRecord>
    ModelChannel::records(const ModelPassContext& context) {
        return pass_records<ModelChannelRecord>(context, PassView::Channel);
    }

    // Array channel

    ModelArrayChannelOpcode
    ModelArrayChannelRecord::opcode() const noexcept {
        return stored<ModelDetail::ArrayChannelRecord>(_record).opcode;
    }

    int
    ModelArrayChannelRecord::first_offset() const noexcept {
        return stored<ModelDetail::ArrayChannelRecord>(_record).first_offset;
    }

    int
    ModelArrayChannelRecord::second_offset() const noexcept {
        return stored<ModelDetail::ArrayChannelRecord>(_record).second_offset;
    }

    std::uint32_t
    ModelArrayChannelRecord::integer() const noexcept {
        const auto& r = stored<ModelDetail::ArrayChannelRecord>(_record);
        return r.opcode == ModelArrayChannelOpcode::Boolean ? r.second : 0;
    }

    IntPropLevel
    ModelArrayChannelRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::ArrayChannelRecord>(_record).ipl);
    }

    ModelPassRecords<ModelArrayChannelRecord>
    ModelArrayChannel::records(const ModelPassContext& context) {
        return pass_records<ModelArrayChannelRecord>(context, PassView::ArrayChannel);
    }

    std::span<const std::uint32_t>
    ModelArrayChannel::first(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::ArrayChannel, record);
        const auto& core = *s.core;
        const auto& r = core.array_channels[record];
        return inspector_payload(r.opcode == ModelArrayChannelOpcode::Boolean ? core.bool_arrays : core.int_arrays,
                                 r.first, r.count);
    }

    std::span<const std::uint32_t>
    ModelArrayChannel::second(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::ArrayChannel, record);
        const auto& core = *s.core;
        const auto& r = core.array_channels[record];
        if (r.opcode == ModelArrayChannelOpcode::Boolean)
            return no_variables();
        return inspector_payload(core.int_arrays, r.second, r.count);
    }

    // If-then-else

    std::uint32_t
    ModelIteRecord::condition() const noexcept {
        return stored<ModelDetail::IntIteRecord>(_record).condition;
    }

    std::uint32_t
    ModelIteRecord::yes() const noexcept {
        return stored<ModelDetail::IntIteRecord>(_record).yes;
    }

    std::uint32_t
    ModelIteRecord::no() const noexcept {
        return stored<ModelDetail::IntIteRecord>(_record).no;
    }

    std::uint32_t
    ModelIteRecord::result() const noexcept {
        return stored<ModelDetail::IntIteRecord>(_record).result;
    }

    bool
    ModelIteRecord::boolean() const noexcept {
        return (stored<ModelDetail::IntIteRecord>(_record).flags & ModelDetail::IteFlag::boolean) != 0;
    }

    IntPropLevel
    ModelIteRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::IntIteRecord>(_record).ipl);
    }

    ModelPassRecords<ModelIteRecord>
    ModelIte::records(const ModelPassContext& context) {
        return pass_records<ModelIteRecord>(context, PassView::Ite);
    }

    // Integer global

    ModelIntGlobalKind
    ModelIntGlobalRecord::kind() const noexcept {
        return stored<ModelDetail::IntGlobalRecord>(_record).kind;
    }

    std::uint32_t
    ModelIntGlobalRecord::result() const noexcept {
        const auto& r = stored<ModelDetail::IntGlobalRecord>(_record);
        switch (r.kind) {
        case ModelIntGlobalKind::NValue:
            return r.result;
        case ModelIntGlobalKind::CircuitCost:
        case ModelIntGlobalKind::CircuitCostArray:
        case ModelIntGlobalKind::PathCost:
        case ModelIntGlobalKind::PathCostArray:
            // The record holds the total cost variable plus one.
            return r.result - 1;
        default:
            return 0;
        }
    }

    IntPropLevel
    ModelIntGlobalRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::IntGlobalRecord>(_record).ipl);
    }

    ModelPassRecords<ModelIntGlobalRecord>
    ModelIntGlobal::records(const ModelPassContext& context) {
        return pass_records<ModelIntGlobalRecord>(context, PassView::IntGlobal);
    }

    std::span<const std::uint32_t>
    ModelIntGlobal::variables(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::IntGlobal, record);
        const auto& g = s.globals->int_globals;
        const auto& r = g.records[record];
        return inspector_payload(g.variables, r.variable_first, r.variable_count);
    }

    std::span<const std::uint32_t>
    ModelIntGlobal::edge_costs(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::IntGlobal, record);
        const auto& g = s.globals->int_globals;
        const auto& r = g.records[record];
        if (!ModelDetail::has_edge_costs(r.kind))
            return no_variables();
        return inspector_payload(g.variables, static_cast<std::size_t>(r.variable_first) + r.variable_count,
                                 r.variable_count);
    }

    std::span<const std::uint32_t>
    ModelIntGlobal::path_ends(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::IntGlobal, record);
        const auto& g = s.globals->int_globals;
        const auto& r = g.records[record];
        if (!ModelDetail::is_path(r.kind))
            return no_variables();
        return inspector_payload(g.variables, ModelDetail::path_ends_first(r), 2);
    }

    std::span<const std::uint32_t>
    ModelIntGlobal::presences(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::IntGlobal, record);
        const auto& g = s.globals->int_globals;
        const auto& r = g.records[record];
        switch (r.kind) {
        case ModelIntGlobalKind::DistinctOptional:
            return inspector_payload(g.presences, r.auxiliary_first, r.auxiliary_count);
        case ModelIntGlobalKind::PrecedeOptional:
        case ModelIntGlobalKind::SequenceInt:
        case ModelIntGlobalKind::Circuit:
        case ModelIntGlobalKind::Subcircuit:
            // A nonzero result holds the first presence plus one.
            if (r.result)
                return inspector_payload(g.presences, r.result - 1, r.variable_count);
            return no_variables();
        default:
            return no_variables();
        }
    }

    std::span<const int>
    ModelIntGlobal::values(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::IntGlobal, record);
        const auto& g = s.globals->int_globals;
        const auto& r = g.records[record];
        // The auxiliary span of these kinds starts at their presences.
        switch (r.kind) {
        case ModelIntGlobalKind::DistinctOptional:
        case ModelIntGlobalKind::NValue:
        case ModelIntGlobalKind::AllEqual:
        case ModelIntGlobalKind::NotAllEqual:
            return {};
        default:
            return inspector_payload(g.exceptions, r.auxiliary_first, r.auxiliary_count);
        }
    }

    // Counting and global cardinality

    namespace {
        const ModelDetail::CountGlobalRecord&
        count_global(const void* record) noexcept {
            return stored<ModelDetail::CountGlobalRecord>(record);
        }

        bool
        count_flag(const void* record, unsigned char flag) noexcept {
            return (count_global(record).flags & flag) != 0;
        }

        bool
        cardinality_kind(ModelCountGlobalKind kind) noexcept {
            return kind == ModelCountGlobalKind::Gcc || kind == ModelCountGlobalKind::GccBounds ||
                   kind == ModelCountGlobalKind::GccSets;
        }

        /// Return the reification literal of a reified count \a r: 0 for a
        /// variable control, 1 for false and 2 for true.
        unsigned int
        count_literal(const ModelDetail::CountGlobalRecord& r) noexcept {
            return (r.flags >> ModelDetail::CountGlobalFlag::reification_literal_shift) & 3U;
        }

        bool
        count_reified(const ModelDetail::CountGlobalRecord& r) noexcept {
            return r.kind == ModelCountGlobalKind::Count && (r.flags & ModelDetail::CountGlobalFlag::reified) != 0;
        }
    } // namespace

    ModelCountGlobalKind
    ModelCountGlobalRecord::kind() const noexcept {
        return count_global(_record).kind;
    }

    IntRelType
    ModelCountGlobalRecord::relation() const noexcept {
        return static_cast<IntRelType>(count_global(_record).relation);
    }

    std::uint32_t
    ModelCountGlobalRecord::value() const noexcept {
        const auto& r = count_global(_record);
        return r.kind == ModelCountGlobalKind::Count ? r.value : 0;
    }

    bool
    ModelCountGlobalRecord::constant_value() const noexcept {
        return count_flag(_record, ModelDetail::CountGlobalFlag::constant_value);
    }

    std::uint32_t
    ModelCountGlobalRecord::result() const noexcept {
        const auto& r = count_global(_record);
        return cardinality_kind(r.kind) ? 0 : r.result;
    }

    bool
    ModelCountGlobalRecord::constant_result() const noexcept {
        return count_flag(_record, ModelDetail::CountGlobalFlag::constant_result);
    }

    ModelReification
    ModelCountGlobalRecord::reification() const noexcept {
        const auto& r = count_global(_record);
        return make_reification(count_reified(r), r.auxiliary_first,
                                (r.flags >> ModelDetail::CountGlobalFlag::reification_mode_shift) & 3U,
                                count_literal(r));
    }

    bool
    ModelCountGlobalRecord::closed() const noexcept {
        const auto& r = count_global(_record);
        return cardinality_kind(r.kind) && (r.flags & ModelDetail::CountGlobalFlag::closed) != 0;
    }

    bool
    ModelCountGlobalRecord::optional() const noexcept {
        return count_flag(_record, ModelDetail::CountGlobalFlag::optional);
    }

    IntPropLevel
    ModelCountGlobalRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(count_global(_record).ipl);
    }

    ModelPassRecords<ModelCountGlobalRecord>
    ModelCountGlobal::records(const ModelPassContext& context) {
        return pass_records<ModelCountGlobalRecord>(context, PassView::CountGlobal);
    }

    std::span<const std::uint32_t>
    ModelCountGlobal::variables(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record);
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record];
        return inspector_payload(c.variables, r.variable_first, r.variable_count);
    }

    std::span<const std::uint32_t>
    ModelCountGlobal::presences(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record);
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record];
        if (!(r.flags & ModelDetail::CountGlobalFlag::optional))
            return no_variables();
        return inspector_payload(c.presences, r.presence_first, r.variable_count);
    }

    std::span<const int>
    ModelCountGlobal::values(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record);
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record];
        switch (r.kind) {
        case ModelCountGlobalKind::Among:
        case ModelCountGlobalKind::CountMatches:
        case ModelCountGlobalKind::GccBounds:
            return inspector_payload(c.values, r.auxiliary_first, r.auxiliary_count);
        case ModelCountGlobalKind::Gcc:
            return inspector_payload(c.values, r.result, r.auxiliary_count);
        case ModelCountGlobalKind::GccSets:
            return inspector_payload(c.values, r.value, r.auxiliary_count);
        case ModelCountGlobalKind::Count:
            break;
        }
        return {};
    }

    std::span<const std::uint32_t>
    ModelCountGlobal::cardinalities(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record);
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record];
        if (r.kind != ModelCountGlobalKind::Gcc)
            return no_variables();
        return inspector_payload(c.auxiliaries, r.auxiliary_first, r.auxiliary_count);
    }

    std::span<const int>
    ModelCountGlobal::bounds(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record);
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record];
        if (r.kind != ModelCountGlobalKind::GccBounds)
            return {};
        return inspector_payload(c.bounds, r.value, 2 * static_cast<std::size_t>(r.auxiliary_count));
    }

    std::span<const IntSet>
    ModelCountGlobal::sets(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record);
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record];
        if (r.kind != ModelCountGlobalKind::GccSets)
            return {};
        return inspector_payload(c.sets, r.auxiliary_first, r.auxiliary_count);
    }

    // Order

    namespace {
        /// Return the pool of the variables of order record \a r.
        const ModelDetail::Pool<std::uint32_t>&
        order_pool(const ModelDetail::OrderPools& o, const ModelDetail::OrderRecord& r) noexcept {
            switch (r.kind) {
            case ModelOrderKind::Boolean:
                return o.booleans;
            case ModelOrderKind::Set:
                return o.sets;
            case ModelOrderKind::Integer:
                break;
            }
            return o.integers;
        }
    } // namespace

    ModelOrderOpcode
    ModelOrderRecord::opcode() const noexcept {
        return stored<ModelDetail::OrderRecord>(_record).opcode;
    }

    ModelOrderKind
    ModelOrderRecord::kind() const noexcept {
        return stored<ModelDetail::OrderRecord>(_record).kind;
    }

    int
    ModelOrderRecord::offset() const noexcept {
        return stored<ModelDetail::OrderRecord>(_record).offset;
    }

    int
    ModelOrderRecord::second_duration() const noexcept {
        return stored<ModelDetail::OrderRecord>(_record).second_duration;
    }

    bool
    ModelOrderRecord::optional() const noexcept {
        return (stored<ModelDetail::OrderRecord>(_record).flags & ModelDetail::OrderFlag::optional) != 0;
    }

    IntPropLevel
    ModelOrderRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::OrderRecord>(_record).ipl);
    }

    ModelPassRecords<ModelOrderRecord>
    ModelOrder::records(const ModelPassContext& context) {
        return pass_records<ModelOrderRecord>(context, PassView::Order);
    }

    std::span<const std::uint32_t>
    ModelOrder::first(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::Order, record);
        const auto& o = s.globals->orders;
        const auto& r = o.records[record];
        return inspector_payload(order_pool(o, r), r.first, r.count);
    }

    std::span<const std::uint32_t>
    ModelOrder::second(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::Order, record);
        const auto& o = s.globals->orders;
        const auto& r = o.records[record];
        return inspector_payload(order_pool(o, r), r.second_first, r.second_count);
    }

    std::span<const std::uint32_t>
    ModelOrder::third(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::Order, record);
        const auto& o = s.globals->orders;
        const auto& r = o.records[record];
        return inspector_payload(order_pool(o, r), r.third_first, r.third_count);
    }

    std::span<const std::uint32_t>
    ModelOrder::presences(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::Order, record);
        const auto& o = s.globals->orders;
        const auto& r = o.records[record];
        return inspector_payload(o.presences, r.presence_first, r.presence_count);
    }

    // Symmetry

    bool
    ModelSymmetryRecord::square() const noexcept {
        return stored<ModelDetail::SymmetryRecord>(_record).square != 0;
    }

    std::size_t
    ModelSymmetryRecord::rows() const noexcept {
        return stored<ModelDetail::SymmetryRecord>(_record).rows;
    }

    std::size_t
    ModelSymmetryRecord::width() const noexcept {
        return stored<ModelDetail::SymmetryRecord>(_record).width;
    }

    IntPropLevel
    ModelSymmetryRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::SymmetryRecord>(_record).ipl);
    }

    ModelPassRecords<ModelSymmetryRecord>
    ModelSymmetry::records(const ModelPassContext& context) {
        return pass_records<ModelSymmetryRecord>(context, PassView::Symmetry);
    }

    std::span<const std::uint32_t>
    ModelSymmetry::variables(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::Symmetry, record);
        const auto& y = s.globals->symmetries;
        const auto& r = y.records[record];
        return inspector_payload(y.variables, r.variable_first, r.variable_count);
    }

    std::span<const std::uint32_t>
    ModelSymmetry::permutations(const ModelPassContext& context, std::size_t record) {
        const Store& s = entry_store(context, PassView::Symmetry, record);
        const auto& y = s.globals->symmetries;
        const auto& r = y.records[record];
        if (r.square)
            return no_variables();
        return inspector_payload(y.permutations, r.permutation_first, static_cast<std::size_t>(r.rows) * r.width);
    }

    // Array update

    namespace {
        /// The pool position and size of array \a part of array update
        /// \a record: input, positions, values or output.
        enum class UpdatePart : unsigned char { Input, Positions, Values, Output };

        std::span<const std::uint32_t>
        update_part(const ModelPassContext& context, std::size_t record, UpdatePart part) {
            const Store& s = entry_store(context, PassView::ArrayUpdate, record);
            const auto& u = s.globals->array_updates;
            const auto& r = u.records[record];
            const std::size_t n = r.input_count;
            const std::size_t m = r.update_count;
            std::size_t first = r.variable_first;
            std::size_t count = n;
            switch (part) {
            case UpdatePart::Input:
                break;
            case UpdatePart::Positions:
                first += n;
                count = m;
                break;
            case UpdatePart::Values:
                first += n + m;
                count = m;
                break;
            case UpdatePart::Output:
                first += n + 2 * m;
                break;
            }
            return inspector_payload(u.variables, first, count);
        }
    } // namespace

    ModelArrayUpdateKind
    ModelArrayUpdateRecord::kind() const noexcept {
        return stored<ModelDetail::ArrayUpdateRecord>(_record).kind;
    }

    int
    ModelArrayUpdateRecord::offset() const noexcept {
        return stored<ModelDetail::ArrayUpdateRecord>(_record).offset;
    }

    IntPropLevel
    ModelArrayUpdateRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::ArrayUpdateRecord>(_record).ipl);
    }

    ModelPassRecords<ModelArrayUpdateRecord>
    ModelArrayUpdate::records(const ModelPassContext& context) {
        return pass_records<ModelArrayUpdateRecord>(context, PassView::ArrayUpdate);
    }

    std::span<const std::uint32_t>
    ModelArrayUpdate::input(const ModelPassContext& context, std::size_t record) {
        return update_part(context, record, UpdatePart::Input);
    }

    std::span<const std::uint32_t>
    ModelArrayUpdate::positions(const ModelPassContext& context, std::size_t record) {
        return update_part(context, record, UpdatePart::Positions);
    }

    std::span<const std::uint32_t>
    ModelArrayUpdate::values(const ModelPassContext& context, std::size_t record) {
        return update_part(context, record, UpdatePart::Values);
    }

    std::span<const std::uint32_t>
    ModelArrayUpdate::output(const ModelPassContext& context, std::size_t record) {
        return update_part(context, record, UpdatePart::Output);
    }

    // Expressions

    ModelIntExpressionUse
    ModelIntExpressionRecord::use() const noexcept {
        return stored<ModelDetail::IntExpressionRecord>(_record).use;
    }

    IntRelType
    ModelIntExpressionRecord::relation() const noexcept {
        return stored<ModelDetail::IntExpressionRecord>(_record).relation;
    }

    std::uint32_t
    ModelIntExpressionRecord::result() const noexcept {
        const auto& r = stored<ModelDetail::IntExpressionRecord>(_record);
        return r.use == ModelIntExpressionUse::Materialize ? r.result : 0;
    }

    ModelReification
    ModelIntExpressionRecord::reification() const noexcept {
        const auto& r = stored<ModelDetail::IntExpressionRecord>(_record);
        return make_reification(r.use == ModelIntExpressionUse::Reify, r.control, r.mode, r.literal);
    }

    ModelPassRecords<ModelIntExpressionRecord>
    ModelIntExpression::records(const ModelPassContext& context) {
        return pass_records<ModelIntExpressionRecord>(context, PassView::IntExpression);
    }

    ModelBoolExpressionUse
    ModelBoolExpressionRecord::use() const noexcept {
        return stored<ModelDetail::BoolExpressionRecord>(_record).use;
    }

    std::uint32_t
    ModelBoolExpressionRecord::result() const noexcept {
        const auto& r = stored<ModelDetail::BoolExpressionRecord>(_record);
        return r.use == ModelBoolExpressionUse::Materialize ? r.result : 0;
    }

    ModelReification
    ModelBoolExpressionRecord::reification() const noexcept {
        const auto& r = stored<ModelDetail::BoolExpressionRecord>(_record);
        return make_reification(r.use == ModelBoolExpressionUse::Reify, r.control, r.mode, r.literal);
    }

    ModelPassRecords<ModelBoolExpressionRecord>
    ModelBoolExpression::records(const ModelPassContext& context) {
        return pass_records<ModelBoolExpressionRecord>(context, PassView::BoolExpression);
    }

} // namespace Gecode

// STATISTICS: model-any
