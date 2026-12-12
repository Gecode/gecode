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
    using ModelDetail::bool_operand;
    using ModelDetail::entry_store;
    using ModelDetail::inspector_payload;
    using ModelDetail::int_operand;
    using ModelDetail::make_reification;
    using ModelDetail::optional_index;
    using ModelDetail::optional_value;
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

    ModelIntIndex
    ModelIntTerm::variable() const noexcept {
        return ModelIntIndex(stored<ModelDetail::LinearTerm>(_record).variable);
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
    ModelIntLinear::terms(const ModelPassContext& context, ModelRecordIndex<ModelIntLinearRecord> record) {
        return linear_terms(entry_store(context, PassView::IntLinear, record.value()),
                            static_cast<std::uint32_t>(record.value()));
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
    ModelReifiedLinear::linear(const ModelPassContext& context, ModelRecordIndex<ModelReifiedLinearRecord> record) {
        const Store& s = entry_store(context, PassView::ReifiedLinear, record.value());
        return Access::make<ModelIntLinearRecord>(
            static_cast<const void*>(&s.linears[s.core->reifications[record.value()].linear]));
    }

    ModelRecordView<ModelIntTerm>
    ModelReifiedLinear::terms(const ModelPassContext& context, ModelRecordIndex<ModelReifiedLinearRecord> record) {
        const Store& s = entry_store(context, PassView::ReifiedLinear, record.value());
        return linear_terms(s, s.core->reifications[record.value()].linear);
    }

    // Boolean linear

    ModelBoolIndex
    ModelBoolTerm::variable() const noexcept {
        return ModelBoolIndex(stored<ModelDetail::BoolLinearTerm>(_record).variable);
    }

    int
    ModelBoolTerm::coefficient() const noexcept {
        return stored<ModelDetail::BoolLinearTerm>(_record).coefficient;
    }

    IntRelType
    ModelBoolLinearRecord::relation() const noexcept {
        return static_cast<IntRelType>(stored<ModelDetail::BoolLinearRecord>(_record).relation);
    }

    ModelIntOperand
    ModelBoolLinearRecord::right() const noexcept {
        const auto& r = stored<ModelDetail::BoolLinearRecord>(_record);
        return int_operand(static_cast<std::uint32_t>(r.right), !r.right_variable);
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
    ModelBoolLinear::terms(const ModelPassContext& context, ModelRecordIndex<ModelBoolLinearRecord> record) {
        const Store& s = entry_store(context, PassView::BoolLinear, record.value());
        const auto& core = *s.core;
        const auto& r = core.bool_linears[record.value()];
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

    ModelBoolOperand
    ModelBoolRelationRecord::left() const noexcept {
        const auto& r = bool_relation(_record);
        return bool_operand(r.left, (r.terminals & ModelDetail::BoolRelationTerminal::left_literal) != 0);
    }

    ModelBoolOperand
    ModelBoolRelationRecord::right() const noexcept {
        const auto& r = bool_relation(_record);
        return bool_operand(r.right, (r.terminals & ModelDetail::BoolRelationTerminal::right_literal) != 0);
    }

    ModelReification
    ModelBoolRelationRecord::reification() const noexcept {
        const auto& r = bool_relation(_record);
        const bool literal = (r.terminals & ModelDetail::BoolRelationTerminal::control_literal) != 0;
        return make_reification(ModelDetail::bool_relation_is_reified(r), r.control, r.mode,
                                literal ? r.control + 1 : 0);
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

    ModelBoolOperand
    ModelBoolConnectiveRecord::left() const noexcept {
        const auto& r = connective(_record);
        return bool_operand(r.left, (r.terminals & ModelDetail::BoolConnectiveTerminal::left_literal) != 0);
    }

    std::optional<ModelBoolOperand>
    ModelBoolConnectiveRecord::right() const noexcept {
        const auto& r = connective(_record);
        if (r.opcode == ModelBoolConnectiveOpcode::Not)
            return std::nullopt;
        return bool_operand(r.right, (r.terminals & ModelDetail::BoolConnectiveTerminal::right_literal) != 0);
    }

    ModelBoolOperand
    ModelBoolConnectiveRecord::result() const noexcept {
        const auto& r = connective(_record);
        return bool_operand(r.result, (r.terminals & ModelDetail::BoolConnectiveTerminal::result_literal) != 0);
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

    ModelBoolOperand
    ModelBoolAggregateRecord::result() const noexcept {
        const auto& r = stored<ModelDetail::BoolAggregateRecord>(_record);
        return bool_operand(r.result, r.result_literal != 0);
    }

    IntPropLevel
    ModelBoolAggregateRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::BoolAggregateRecord>(_record).ipl);
    }

    ModelPassRecords<ModelBoolAggregateRecord>
    ModelBoolAggregate::records(const ModelPassContext& context) {
        return pass_records<ModelBoolAggregateRecord>(context, PassView::BoolAggregate);
    }

    ModelBoolIndexes
    ModelBoolAggregate::variables(const ModelPassContext& context, ModelRecordIndex<ModelBoolAggregateRecord> record) {
        const Store& s = entry_store(context, PassView::BoolAggregate, record.value());
        const auto& r = s.core->aggregates[record.value()];
        return ModelBoolIndexes(inspector_payload(s.core->bool_arrays, r.first, r.count));
    }

    // Clauses

    BoolOpType
    ModelClauseRecord::operation() const noexcept {
        return static_cast<BoolOpType>(stored<ModelDetail::ClauseRecord>(_record).operation);
    }

    ModelBoolOperand
    ModelClauseRecord::result() const noexcept {
        const auto& r = stored<ModelDetail::ClauseRecord>(_record);
        if (ModelDetail::clause_has_control(r))
            return bool_operand(r.control, false);
        return bool_operand(r.value, true);
    }

    IntPropLevel
    ModelClauseRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::ClauseRecord>(_record).ipl);
    }

    ModelBoolOperand
    ModelClauseTerm::value() const noexcept {
        const auto& r = stored<ModelDetail::BoolClauseTerm>(_record);
        return bool_operand(r.value, r.literal != 0);
    }

    ModelRawClauseOpcode
    ModelRawClauseRecord::opcode() const noexcept {
        return stored<ModelDetail::RawBoolClauseRecord>(_record).opcode;
    }

    std::optional<ModelBoolOperand>
    ModelRawClauseRecord::control() const noexcept {
        const auto& r = stored<ModelDetail::RawBoolClauseRecord>(_record);
        if (r.control_literal == 3)
            return std::nullopt;
        return bool_operand(r.control, r.control_literal != 0);
    }

    IntPropLevel
    ModelRawClauseRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::RawBoolClauseRecord>(_record).ipl);
    }

    ModelPassRecords<ModelClauseRecord>
    ModelClause::records(const ModelPassContext& context) {
        return pass_records<ModelClauseRecord>(context, PassView::Clause);
    }

    ModelBoolIndexes
    ModelClause::positives(const ModelPassContext& context, ModelRecordIndex<ModelClauseRecord> record) {
        const Store& s = entry_store(context, PassView::Clause, record.value());
        const auto& r = s.clauses[record.value()];
        return ModelBoolIndexes(inspector_payload(s.bool_variables, r.positive_first, r.positive_count));
    }

    ModelBoolIndexes
    ModelClause::negatives(const ModelPassContext& context, ModelRecordIndex<ModelClauseRecord> record) {
        const Store& s = entry_store(context, PassView::Clause, record.value());
        const auto& r = s.clauses[record.value()];
        return ModelBoolIndexes(inspector_payload(s.bool_variables, r.negative_first, r.negative_count));
    }

    ModelPassRecords<ModelRawClauseRecord>
    ModelClause::raw_records(const ModelPassContext& context) {
        return pass_records<ModelRawClauseRecord>(context, PassView::RawClause);
    }

    ModelRecordView<ModelClauseTerm>
    ModelClause::raw_positives(const ModelPassContext& context, ModelRecordIndex<ModelRawClauseRecord> record) {
        const auto& core = *entry_store(context, PassView::RawClause, record.value()).core;
        const auto& r = core.raw_clauses[record.value()];
        return ModelDetail::inspector_records<ModelClauseTerm>(core.clause_terms, r.first, r.positive_count);
    }

    ModelRecordView<ModelClauseTerm>
    ModelClause::raw_negatives(const ModelPassContext& context, ModelRecordIndex<ModelRawClauseRecord> record) {
        const auto& core = *entry_store(context, PassView::RawClause, record.value()).core;
        const auto& r = core.raw_clauses[record.value()];
        return ModelDetail::inspector_records<ModelClauseTerm>(core.clause_terms, r.first + r.positive_count,
                                                               r.negative_count);
    }

    // Boolean-integer channel

    ModelChannelOpcode
    ModelChannelRecord::opcode() const noexcept {
        return static_cast<ModelChannelOpcode>(stored<ModelDetail::BoolIntRecord>(_record).opcode);
    }

    ModelBoolOperand
    ModelChannelRecord::boolean() const noexcept {
        const auto& r = stored<ModelDetail::BoolIntRecord>(_record);
        return bool_operand(r.boolean, (r.operands & ModelDetail::BoolIntOperand::bool_literal) != 0);
    }

    ModelIntOperand
    ModelChannelRecord::integer() const noexcept {
        const auto& r = stored<ModelDetail::BoolIntRecord>(_record);
        return int_operand(r.integer, (r.operands & ModelDetail::BoolIntOperand::int_literal) != 0);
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

    std::optional<int>
    ModelArrayChannelRecord::second_offset() const noexcept {
        const auto& r = stored<ModelDetail::ArrayChannelRecord>(_record);
        return optional_value(r.opcode != ModelArrayChannelOpcode::Boolean, r.second_offset);
    }

    std::optional<ModelIntIndex>
    ModelArrayChannelRecord::integer() const noexcept {
        const auto& r = stored<ModelDetail::ArrayChannelRecord>(_record);
        return optional_index<ModelIntIndex>(r.opcode == ModelArrayChannelOpcode::Boolean, r.second);
    }

    IntPropLevel
    ModelArrayChannelRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ModelDetail::ArrayChannelRecord>(_record).ipl);
    }

    ModelPassRecords<ModelArrayChannelRecord>
    ModelArrayChannel::records(const ModelPassContext& context) {
        return pass_records<ModelArrayChannelRecord>(context, PassView::ArrayChannel);
    }

    ModelIndexes<ModelVariableIndex>
    ModelArrayChannel::first(const ModelPassContext& context, ModelRecordIndex<ModelArrayChannelRecord> record) {
        const Store& s = entry_store(context, PassView::ArrayChannel, record.value());
        const auto& core = *s.core;
        const auto& r = core.array_channels[record.value()];
        if (r.opcode == ModelArrayChannelOpcode::Boolean)
            return {ModelVariableType::Boolean, inspector_payload(core.bool_arrays, r.first, r.count)};
        return {ModelVariableType::Integer, inspector_payload(core.int_arrays, r.first, r.count)};
    }

    ModelIntIndexes
    ModelArrayChannel::second(const ModelPassContext& context, ModelRecordIndex<ModelArrayChannelRecord> record) {
        const Store& s = entry_store(context, PassView::ArrayChannel, record.value());
        const auto& core = *s.core;
        const auto& r = core.array_channels[record.value()];
        if (r.opcode == ModelArrayChannelOpcode::Boolean)
            return {};
        return ModelIntIndexes(inspector_payload(core.int_arrays, r.second, r.count));
    }

    // If-then-else

    namespace {
        /// Return branch operand \a value of if-then-else \a record.
        ModelVariableIndex
        ite_variable(const void* record, std::uint32_t value) noexcept {
            const bool boolean = (stored<ModelDetail::IntIteRecord>(record).flags & ModelDetail::IteFlag::boolean) != 0;
            return {boolean ? ModelVariableType::Boolean : ModelVariableType::Integer, value};
        }
    } // namespace

    ModelBoolIndex
    ModelIteRecord::condition() const noexcept {
        return ModelBoolIndex(stored<ModelDetail::IntIteRecord>(_record).condition);
    }

    ModelVariableIndex
    ModelIteRecord::yes() const noexcept {
        return ite_variable(_record, stored<ModelDetail::IntIteRecord>(_record).yes);
    }

    ModelVariableIndex
    ModelIteRecord::no() const noexcept {
        return ite_variable(_record, stored<ModelDetail::IntIteRecord>(_record).no);
    }

    ModelVariableIndex
    ModelIteRecord::result() const noexcept {
        return ite_variable(_record, stored<ModelDetail::IntIteRecord>(_record).result);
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

    std::optional<ModelIntIndex>
    ModelIntGlobalRecord::result() const noexcept {
        const auto& r = stored<ModelDetail::IntGlobalRecord>(_record);
        switch (r.kind) {
        case ModelIntGlobalKind::NValue:
            return ModelIntIndex(r.result);
        case ModelIntGlobalKind::CircuitCost:
        case ModelIntGlobalKind::CircuitCostArray:
        case ModelIntGlobalKind::PathCost:
        case ModelIntGlobalKind::PathCostArray:
            // The record holds the total cost variable plus one.
            return ModelIntIndex(r.result - 1);
        default:
            return std::nullopt;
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

    ModelIndexes<ModelVariableIndex>
    ModelIntGlobal::variables(const ModelPassContext& context, ModelRecordIndex<ModelIntGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::IntGlobal, record.value());
        const auto& g = s.globals->int_globals;
        const auto& r = g.records[record.value()];
        return {r.kind == ModelIntGlobalKind::SequenceBool ? ModelVariableType::Boolean : ModelVariableType::Integer,
                inspector_payload(g.variables, r.variable_first, r.variable_count)};
    }

    ModelIntIndexes
    ModelIntGlobal::edge_costs(const ModelPassContext& context, ModelRecordIndex<ModelIntGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::IntGlobal, record.value());
        const auto& g = s.globals->int_globals;
        const auto& r = g.records[record.value()];
        if (!ModelDetail::has_edge_costs(r.kind))
            return {};
        return ModelIntIndexes(inspector_payload(
            g.variables, static_cast<std::size_t>(r.variable_first) + r.variable_count, r.variable_count));
    }

    ModelIntIndexes
    ModelIntGlobal::path_ends(const ModelPassContext& context, ModelRecordIndex<ModelIntGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::IntGlobal, record.value());
        const auto& g = s.globals->int_globals;
        const auto& r = g.records[record.value()];
        if (!ModelDetail::is_path(r.kind))
            return {};
        return ModelIntIndexes(inspector_payload(g.variables, ModelDetail::path_ends_first(r), 2));
    }

    ModelBoolIndexes
    ModelIntGlobal::presences(const ModelPassContext& context, ModelRecordIndex<ModelIntGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::IntGlobal, record.value());
        const auto& g = s.globals->int_globals;
        const auto& r = g.records[record.value()];
        switch (r.kind) {
        case ModelIntGlobalKind::DistinctOptional:
            return ModelBoolIndexes(inspector_payload(g.presences, r.auxiliary_first, r.auxiliary_count));
        case ModelIntGlobalKind::PrecedeOptional:
        case ModelIntGlobalKind::SequenceInt:
        case ModelIntGlobalKind::Circuit:
        case ModelIntGlobalKind::Subcircuit:
            // A nonzero result holds the first presence plus one.
            if (r.result)
                return ModelBoolIndexes(inspector_payload(g.presences, r.result - 1, r.variable_count));
            return {};
        default:
            return {};
        }
    }

    std::span<const int>
    ModelIntGlobal::values(const ModelPassContext& context, ModelRecordIndex<ModelIntGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::IntGlobal, record.value());
        const auto& g = s.globals->int_globals;
        const auto& r = g.records[record.value()];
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

    std::optional<ModelIntOperand>
    ModelCountGlobalRecord::value() const noexcept {
        const auto& r = count_global(_record);
        if (r.kind != ModelCountGlobalKind::Count)
            return std::nullopt;
        return int_operand(r.value, count_flag(_record, ModelDetail::CountGlobalFlag::constant_value));
    }

    std::optional<ModelIntOperand>
    ModelCountGlobalRecord::result() const noexcept {
        const auto& r = count_global(_record);
        if (cardinality_kind(r.kind))
            return std::nullopt;
        return int_operand(r.result, count_flag(_record, ModelDetail::CountGlobalFlag::constant_result));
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

    ModelIntIndexes
    ModelCountGlobal::variables(const ModelPassContext& context, ModelRecordIndex<ModelCountGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record.value());
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record.value()];
        return ModelIntIndexes(inspector_payload(c.variables, r.variable_first, r.variable_count));
    }

    ModelBoolIndexes
    ModelCountGlobal::presences(const ModelPassContext& context, ModelRecordIndex<ModelCountGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record.value());
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record.value()];
        if (!(r.flags & ModelDetail::CountGlobalFlag::optional))
            return {};
        return ModelBoolIndexes(inspector_payload(c.presences, r.presence_first, r.variable_count));
    }

    std::span<const int>
    ModelCountGlobal::values(const ModelPassContext& context, ModelRecordIndex<ModelCountGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record.value());
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record.value()];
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

    ModelIntIndexes
    ModelCountGlobal::cardinalities(const ModelPassContext& context, ModelRecordIndex<ModelCountGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record.value());
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record.value()];
        if (r.kind != ModelCountGlobalKind::Gcc)
            return {};
        return ModelIntIndexes(inspector_payload(c.auxiliaries, r.auxiliary_first, r.auxiliary_count));
    }

    std::span<const int>
    ModelCountGlobal::bounds(const ModelPassContext& context, ModelRecordIndex<ModelCountGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record.value());
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record.value()];
        if (r.kind != ModelCountGlobalKind::GccBounds)
            return {};
        return inspector_payload(c.bounds, r.value, 2 * static_cast<std::size_t>(r.auxiliary_count));
    }

    std::span<const IntSet>
    ModelCountGlobal::sets(const ModelPassContext& context, ModelRecordIndex<ModelCountGlobalRecord> record) {
        const Store& s = entry_store(context, PassView::CountGlobal, record.value());
        const auto& c = s.globals->count_globals;
        const auto& r = c.records[record.value()];
        if (r.kind != ModelCountGlobalKind::GccSets)
            return {};
        return inspector_payload(c.sets, r.auxiliary_first, r.auxiliary_count);
    }

    // Order

    namespace {
        /// Return \a count variables of order record \a r from \a first.
        ModelIndexes<ModelVariableIndex>
        order_variables(const ModelDetail::OrderPools& o, const ModelDetail::OrderRecord& r, std::size_t first,
                        std::size_t count) noexcept {
            switch (r.kind) {
            case ModelOrderKind::Boolean:
                return {ModelVariableType::Boolean, inspector_payload(o.booleans, first, count)};
            case ModelOrderKind::Set:
                return {ModelVariableType::Set, inspector_payload(o.sets, first, count)};
            case ModelOrderKind::Integer:
                break;
            }
            return {ModelVariableType::Integer, inspector_payload(o.integers, first, count)};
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

    std::optional<int>
    ModelOrderRecord::offset() const noexcept {
        const auto& r = stored<ModelDetail::OrderRecord>(_record);
        return optional_value(r.opcode == ModelOrderOpcode::ArgSort || r.opcode == ModelOrderOpcode::TaskOrder,
                              r.offset);
    }

    std::optional<int>
    ModelOrderRecord::second_duration() const noexcept {
        const auto& r = stored<ModelDetail::OrderRecord>(_record);
        return optional_value(r.opcode == ModelOrderOpcode::TaskOrder, r.second_duration);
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

    ModelIndexes<ModelVariableIndex>
    ModelOrder::first(const ModelPassContext& context, ModelRecordIndex<ModelOrderRecord> record) {
        const Store& s = entry_store(context, PassView::Order, record.value());
        const auto& o = s.globals->orders;
        const auto& r = o.records[record.value()];
        return order_variables(o, r, r.first, r.count);
    }

    ModelIndexes<ModelVariableIndex>
    ModelOrder::second(const ModelPassContext& context, ModelRecordIndex<ModelOrderRecord> record) {
        const Store& s = entry_store(context, PassView::Order, record.value());
        const auto& o = s.globals->orders;
        const auto& r = o.records[record.value()];
        return order_variables(o, r, r.second_first, r.second_count);
    }

    ModelIndexes<ModelVariableIndex>
    ModelOrder::third(const ModelPassContext& context, ModelRecordIndex<ModelOrderRecord> record) {
        const Store& s = entry_store(context, PassView::Order, record.value());
        const auto& o = s.globals->orders;
        const auto& r = o.records[record.value()];
        return order_variables(o, r, r.third_first, r.third_count);
    }

    ModelBoolIndexes
    ModelOrder::presences(const ModelPassContext& context, ModelRecordIndex<ModelOrderRecord> record) {
        const Store& s = entry_store(context, PassView::Order, record.value());
        const auto& o = s.globals->orders;
        const auto& r = o.records[record.value()];
        return ModelBoolIndexes(inspector_payload(o.presences, r.presence_first, r.presence_count));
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

    ModelIntIndexes
    ModelSymmetry::variables(const ModelPassContext& context, ModelRecordIndex<ModelSymmetryRecord> record) {
        const Store& s = entry_store(context, PassView::Symmetry, record.value());
        const auto& y = s.globals->symmetries;
        const auto& r = y.records[record.value()];
        return ModelIntIndexes(inspector_payload(y.variables, r.variable_first, r.variable_count));
    }

    std::span<const std::uint32_t>
    ModelSymmetry::permutations(const ModelPassContext& context, ModelRecordIndex<ModelSymmetryRecord> record) {
        const Store& s = entry_store(context, PassView::Symmetry, record.value());
        const auto& y = s.globals->symmetries;
        const auto& r = y.records[record.value()];
        if (r.square)
            return {};
        return inspector_payload(y.permutations, r.permutation_first, static_cast<std::size_t>(r.rows) * r.width);
    }

    // Array update

    namespace {
        /// The pool position and size of array \a part of array update
        /// \a record: input, positions, values or output.
        enum class UpdatePart : unsigned char { Input, Positions, Values, Output };

        ModelIntIndexes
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
            return ModelIntIndexes(inspector_payload(u.variables, first, count));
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

    ModelIntIndexes
    ModelArrayUpdate::input(const ModelPassContext& context, ModelRecordIndex<ModelArrayUpdateRecord> record) {
        return update_part(context, record.value(), UpdatePart::Input);
    }

    ModelIntIndexes
    ModelArrayUpdate::positions(const ModelPassContext& context, ModelRecordIndex<ModelArrayUpdateRecord> record) {
        return update_part(context, record.value(), UpdatePart::Positions);
    }

    ModelIntIndexes
    ModelArrayUpdate::values(const ModelPassContext& context, ModelRecordIndex<ModelArrayUpdateRecord> record) {
        return update_part(context, record.value(), UpdatePart::Values);
    }

    ModelIntIndexes
    ModelArrayUpdate::output(const ModelPassContext& context, ModelRecordIndex<ModelArrayUpdateRecord> record) {
        return update_part(context, record.value(), UpdatePart::Output);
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

    std::optional<ModelIntIndex>
    ModelIntExpressionRecord::result() const noexcept {
        const auto& r = stored<ModelDetail::IntExpressionRecord>(_record);
        return optional_index<ModelIntIndex>(r.use == ModelIntExpressionUse::Materialize, r.result);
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

    std::optional<ModelBoolIndex>
    ModelBoolExpressionRecord::result() const noexcept {
        const auto& r = stored<ModelDetail::BoolExpressionRecord>(_record);
        return optional_index<ModelBoolIndex>(r.use == ModelBoolExpressionUse::Materialize, r.result);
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
