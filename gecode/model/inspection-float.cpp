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
#include <gecode/model/records/float.hh>
#include <gecode/model/inspection-internal.hpp>

namespace Gecode {

    using ModelDetail::entry_store;
    using ModelDetail::FloatArithmeticRecord;
    using ModelDetail::FloatArrayRecord;
    using ModelDetail::FloatConditionalRecord;
    using ModelDetail::FloatControl;
    using ModelDetail::FloatExpressionRecord;
    using ModelDetail::FloatLinearRecord;
    using ModelDetail::FloatModule;
    using ModelDetail::FloatNeuralRecord;
    using ModelDetail::FloatOrderRecord;
    using ModelDetail::FloatPiecewiseRecord;
    using ModelDetail::FloatReification;
    using ModelDetail::FloatRelationRecord;
    using ModelDetail::FloatTerm;
    using ModelDetail::inspector_payload;
    using ModelDetail::inspector_records;
    using ModelDetail::IntFloatChannelRecord;
    using ModelDetail::make_reification;
    using ModelDetail::optional_index;
    using ModelDetail::optional_value;
    using ModelDetail::pass_records;
    using ModelDetail::PassView;
    using ModelDetail::stored;

    namespace {

        /// Return the float module of \a context after checking that an
        /// entry operation of \a view uses \a record.
        const FloatModule&
        entry_floats(const ModelPassContext& context, PassView view, std::size_t record) {
            return *entry_store(context, view, record).floats;
        }

        ModelReification
        float_reification(const FloatReification& r) noexcept {
            return make_reification(r.form != FloatControl::None, r.control, std::to_underlying(r.mode),
                                    r.form == FloatControl::False  ? 1
                                    : r.form == FloatControl::True ? 2
                                                                   : 0);
        }

    } // namespace

    // Domains

    std::span<const ModelFloatDomain>
    ModelPassContext::float_domains() const {
        const ModelDetail::Store& s = ModelDetail::pass_store(*this);
        if (!s.floats)
            return {};
        return {s.floats->domains.data(), s.floats->domains.size()};
    }

    // Relations

    namespace {

        const FloatRelationRecord&
        float_relation(const void* record) noexcept {
            return stored<FloatRelationRecord>(record);
        }

    } // namespace

    FloatRelType
    ModelFloatRelationRecord::relation() const noexcept {
        return float_relation(_record).relation;
    }

    ModelFloatIndex
    ModelFloatRelationRecord::left() const noexcept {
        return ModelFloatIndex(float_relation(_record).left);
    }

    std::optional<ModelFloatIndex>
    ModelFloatRelationRecord::right() const noexcept {
        const FloatRelationRecord& r = float_relation(_record);
        return optional_index<ModelFloatIndex>(!r.constant_right, r.right);
    }

    std::optional<FloatVal>
    ModelFloatRelationRecord::constant() const noexcept {
        const FloatRelationRecord& r = float_relation(_record);
        return optional_value(r.constant_right, r.constant);
    }

    ModelReification
    ModelFloatRelationRecord::reification() const noexcept {
        return float_reification(float_relation(_record).reification);
    }

    ModelPassRecords<ModelFloatRelationRecord>
    ModelFloatRelation::records(const ModelPassContext& context) {
        return pass_records<ModelFloatRelationRecord>(context, PassView::FloatRelation);
    }

    // Linears

    ModelFloatIndex
    ModelFloatTerm::variable() const noexcept {
        return ModelFloatIndex(stored<FloatTerm>(_record).variable);
    }

    FloatVal
    ModelFloatTerm::coefficient() const noexcept {
        return stored<FloatTerm>(_record).coefficient;
    }

    namespace {

        const FloatLinearRecord&
        float_linear(const void* record) noexcept {
            return stored<FloatLinearRecord>(record);
        }

    } // namespace

    FloatRelType
    ModelFloatLinearRecord::relation() const noexcept {
        return float_linear(_record).relation;
    }

    FloatVal
    ModelFloatLinearRecord::constant() const noexcept {
        return float_linear(_record).constant;
    }

    ModelReification
    ModelFloatLinearRecord::reification() const noexcept {
        return float_reification(float_linear(_record).reification);
    }

    ModelPassRecords<ModelFloatLinearRecord>
    ModelFloatLinear::records(const ModelPassContext& context) {
        return pass_records<ModelFloatLinearRecord>(context, PassView::FloatLinear);
    }

    ModelRecordView<ModelFloatTerm>
    ModelFloatLinear::terms(const ModelPassContext& context, ModelRecordIndex<ModelFloatLinearRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatLinear, record.value());
        const FloatLinearRecord& r = floats.linears[record.value()];
        return inspector_records<ModelFloatTerm>(floats.terms, r.first, r.count);
    }

    // Arithmetic

    namespace {

        const FloatArithmeticRecord&
        float_arithmetic(const void* record) noexcept {
            return stored<FloatArithmeticRecord>(record);
        }

        /// Whether \a opcode reads the base of its record.
        bool
        has_base(ModelFloatArithmeticOpcode opcode) noexcept {
#ifdef GECODE_HAS_MPFR
            switch (opcode) {
            case ModelFloatArithmeticOpcode::Log:
            case ModelFloatArithmeticOpcode::PowBase:
                return true;
            default:
                return false;
            }
#else
            (void)opcode;
            return false;
#endif
        }

    } // namespace

    ModelFloatArithmeticOpcode
    ModelFloatArithmeticRecord::opcode() const noexcept {
        return float_arithmetic(_record).opcode;
    }

    ModelFloatIndex
    ModelFloatArithmeticRecord::x() const noexcept {
        return ModelFloatIndex(float_arithmetic(_record).x);
    }

    std::optional<ModelFloatIndex>
    ModelFloatArithmeticRecord::y() const noexcept {
        const FloatArithmeticRecord& r = float_arithmetic(_record);
        return optional_index<ModelFloatIndex>(ModelDetail::has_second_operand(r.opcode), r.y);
    }

    ModelFloatIndex
    ModelFloatArithmeticRecord::result() const noexcept {
        return ModelFloatIndex(float_arithmetic(_record).result);
    }

    std::optional<int>
    ModelFloatArithmeticRecord::exponent() const noexcept {
        const FloatArithmeticRecord& r = float_arithmetic(_record);
        return optional_value(
            r.opcode == ModelFloatArithmeticOpcode::Pow || r.opcode == ModelFloatArithmeticOpcode::NRoot, r.exponent);
    }

    std::optional<FloatNum>
    ModelFloatArithmeticRecord::base() const noexcept {
        const FloatArithmeticRecord& r = float_arithmetic(_record);
        return optional_value(has_base(r.opcode), r.base);
    }

    std::optional<ModelBoolIndex>
    ModelFloatArithmeticRecord::condition() const noexcept {
        const FloatArithmeticRecord& r = float_arithmetic(_record);
        return optional_index<ModelBoolIndex>(r.opcode == ModelFloatArithmeticOpcode::Ite, r.condition);
    }

    ModelPassRecords<ModelFloatArithmeticRecord>
    ModelFloatArithmetic::records(const ModelPassContext& context) {
        return pass_records<ModelFloatArithmeticRecord>(context, PassView::FloatArithmetic);
    }

    // Element and membership

    namespace {

        const FloatArrayRecord&
        float_array(const void* record) noexcept {
            return stored<FloatArrayRecord>(record);
        }

    } // namespace

    ModelFloatArrayOpcode
    ModelFloatArrayRecord::opcode() const noexcept {
        return float_array(_record).opcode;
    }

    std::size_t
    ModelFloatArrayRecord::size() const noexcept {
        return float_array(_record).count;
    }

    std::optional<ModelIntIndex>
    ModelFloatArrayRecord::selector() const noexcept {
        const FloatArrayRecord& r = float_array(_record);
        return optional_index<ModelIntIndex>(ModelDetail::has_selector(r.opcode), r.selector);
    }

    std::optional<int>
    ModelFloatArrayRecord::offset() const noexcept {
        const FloatArrayRecord& r = float_array(_record);
        return optional_value(ModelDetail::has_selector(r.opcode), r.offset);
    }

    ModelFloatIndex
    ModelFloatArrayRecord::result() const noexcept {
        return ModelFloatIndex(float_array(_record).result);
    }

    ModelPassRecords<ModelFloatArrayRecord>
    ModelFloatArray::records(const ModelPassContext& context) {
        return pass_records<ModelFloatArrayRecord>(context, PassView::FloatArray);
    }

    ModelFloatIndexes
    ModelFloatArray::variables(const ModelPassContext& context, ModelRecordIndex<ModelFloatArrayRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatArray, record.value());
        const FloatArrayRecord& r = floats.arrays[record.value()];
        if (ModelDetail::has_constants(r.opcode))
            return {};
        return ModelFloatIndexes(inspector_payload(floats.array_variables, r.first, r.count));
    }

    std::span<const FloatVal>
    ModelFloatArray::constants(const ModelPassContext& context, ModelRecordIndex<ModelFloatArrayRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatArray, record.value());
        const FloatArrayRecord& r = floats.arrays[record.value()];
        if (!ModelDetail::has_constants(r.opcode))
            return {};
        return inspector_payload(floats.array_constants, r.first, r.count);
    }

    ModelBoolIndexes
    ModelFloatArray::presences(const ModelPassContext& context, ModelRecordIndex<ModelFloatArrayRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatArray, record.value());
        const FloatArrayRecord& r = floats.arrays[record.value()];
        if (!ModelDetail::has_presences(r.opcode))
            return {};
        return ModelBoolIndexes(inspector_payload(floats.array_presences, r.presence_first, r.count));
    }

    // Order

    namespace {

        const FloatOrderRecord&
        float_order(const void* record) noexcept {
            return stored<FloatOrderRecord>(record);
        }

        /// Whether \a opcode has a result variable.
        bool
        has_result(ModelFloatOrderOpcode opcode) noexcept {
            return opcode >= ModelFloatOrderOpcode::Minimum;
        }

    } // namespace

    ModelFloatOrderOpcode
    ModelFloatOrderRecord::opcode() const noexcept {
        return float_order(_record).opcode;
    }

    std::size_t
    ModelFloatOrderRecord::size() const noexcept {
        return float_order(_record).count;
    }

    std::optional<int>
    ModelFloatOrderRecord::offset() const noexcept {
        const FloatOrderRecord& r = float_order(_record);
        return optional_value(r.opcode == ModelFloatOrderOpcode::ArgSort ||
                                  r.opcode == ModelFloatOrderOpcode::ArgMinimum ||
                                  r.opcode == ModelFloatOrderOpcode::ArgMaximum,
                              r.offset);
    }

    bool
    ModelFloatOrderRecord::optional() const noexcept {
        return float_order(_record).optional;
    }

    bool
    ModelFloatOrderRecord::tiebreak() const noexcept {
        return float_order(_record).tiebreak;
    }

    bool
    ModelFloatOrderRecord::weak() const noexcept {
        return float_order(_record).weak;
    }

    std::optional<ModelVariableIndex>
    ModelFloatOrderRecord::result() const noexcept {
        const FloatOrderRecord& r = float_order(_record);
        if (!has_result(r.opcode))
            return std::nullopt;
        const bool arg = r.opcode == ModelFloatOrderOpcode::ArgMinimum || r.opcode == ModelFloatOrderOpcode::ArgMaximum;
        return ModelVariableIndex(arg ? ModelVariableType::Integer : ModelVariableType::Float, r.result);
    }

    std::optional<ModelBoolIndex>
    ModelFloatOrderRecord::result_presence() const noexcept {
        const FloatOrderRecord& r = float_order(_record);
        return optional_index<ModelBoolIndex>(r.weak, r.result_presence);
    }

    ModelPassRecords<ModelFloatOrderRecord>
    ModelFloatOrder::records(const ModelPassContext& context) {
        return pass_records<ModelFloatOrderRecord>(context, PassView::FloatOrder);
    }

    ModelFloatIndexes
    ModelFloatOrder::first(const ModelPassContext& context, ModelRecordIndex<ModelFloatOrderRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatOrder, record.value());
        const FloatOrderRecord& r = floats.orders[record.value()];
        return ModelFloatIndexes(inspector_payload(floats.array_variables, r.first, r.count));
    }

    ModelIndexes<ModelVariableIndex>
    ModelFloatOrder::second(const ModelPassContext& context, ModelRecordIndex<ModelFloatOrderRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatOrder, record.value());
        const FloatOrderRecord& r = floats.orders[record.value()];
        switch (r.opcode) {
        case ModelFloatOrderOpcode::LexLess:
        case ModelFloatOrderOpcode::LexLessEqual:
        case ModelFloatOrderOpcode::Sort:
            return {ModelVariableType::Float,
                    inspector_payload(floats.array_variables, r.second_first, r.second_count)};
        case ModelFloatOrderOpcode::ArgSort:
            return {ModelVariableType::Integer,
                    inspector_payload(floats.array_integers, r.second_first, r.second_count)};
        default:
            return {};
        }
    }

    ModelBoolIndexes
    ModelFloatOrder::presences(const ModelPassContext& context, ModelRecordIndex<ModelFloatOrderRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatOrder, record.value());
        const FloatOrderRecord& r = floats.orders[record.value()];
        if (!r.optional)
            return {};
        return ModelBoolIndexes(inspector_payload(floats.array_presences, r.presence_first, r.count));
    }

    // Piecewise linear functions

    ModelFloatPiecewiseKind
    ModelFloatPiecewiseRecord::kind() const noexcept {
        return stored<FloatPiecewiseRecord>(_record).kind;
    }

    ModelFloatIndex
    ModelFloatPiecewiseRecord::x() const noexcept {
        return ModelFloatIndex(stored<FloatPiecewiseRecord>(_record).x);
    }

    ModelFloatIndex
    ModelFloatPiecewiseRecord::y() const noexcept {
        return ModelFloatIndex(stored<FloatPiecewiseRecord>(_record).y);
    }

    std::size_t
    ModelFloatPiecewiseRecord::size() const noexcept {
        return stored<FloatPiecewiseRecord>(_record).count;
    }

    ModelPassRecords<ModelFloatPiecewiseRecord>
    ModelFloatPiecewise::records(const ModelPassContext& context) {
        return pass_records<ModelFloatPiecewiseRecord>(context, PassView::FloatPiecewise);
    }

    std::span<const FloatVal>
    ModelFloatPiecewise::values(const ModelPassContext& context, ModelRecordIndex<ModelFloatPiecewiseRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatPiecewise, record.value());
        const FloatPiecewiseRecord& r = floats.piecewise_records[record.value()];
        const std::size_t width = r.kind == ModelFloatPiecewiseKind::Continuous ? 2 : 4;
        return inspector_payload(floats.piecewise_values, r.first, width * r.count);
    }

    // Multi-way conditionals

    namespace {

        const FloatConditionalRecord&
        float_conditional(const void* record) noexcept {
            return stored<FloatConditionalRecord>(record);
        }

        bool
        has_literals(ModelFloatConditionalKind kind) noexcept {
            return kind == ModelFloatConditionalKind::Literal || kind == ModelFloatConditionalKind::OptionalLiteral;
        }

        bool
        is_optional(ModelFloatConditionalKind kind) noexcept {
            return kind == ModelFloatConditionalKind::OptionalLiteral ||
                   kind == ModelFloatConditionalKind::OptionalVariable;
        }

    } // namespace

    ModelFloatConditionalKind
    ModelFloatConditionalRecord::kind() const noexcept {
        return float_conditional(_record).kind;
    }

    ModelFloatIndex
    ModelFloatConditionalRecord::result() const noexcept {
        return ModelFloatIndex(float_conditional(_record).result);
    }

    std::optional<ModelBoolIndex>
    ModelFloatConditionalRecord::result_presence() const noexcept {
        const FloatConditionalRecord& r = float_conditional(_record);
        return optional_index<ModelBoolIndex>(is_optional(r.kind), r.result_presence);
    }

    std::size_t
    ModelFloatConditionalRecord::size() const noexcept {
        return float_conditional(_record).count;
    }

    ModelPassRecords<ModelFloatConditionalRecord>
    ModelFloatConditional::records(const ModelPassContext& context) {
        return pass_records<ModelFloatConditionalRecord>(context, PassView::FloatConditional);
    }

    ModelBoolIndexes
    ModelFloatConditional::controls(const ModelPassContext& context,
                                    ModelRecordIndex<ModelFloatConditionalRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatConditional, record.value());
        const FloatConditionalRecord& r = floats.conditional_records[record.value()];
        return ModelBoolIndexes(inspector_payload(floats.conditional_controls, r.control_first, r.count));
    }

    ModelFloatIndexes
    ModelFloatConditional::branches(const ModelPassContext& context,
                                    ModelRecordIndex<ModelFloatConditionalRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatConditional, record.value());
        const FloatConditionalRecord& r = floats.conditional_records[record.value()];
        if (has_literals(r.kind))
            return {};
        return ModelFloatIndexes(inspector_payload(floats.conditional_branches, r.branch_first, r.count));
    }

    std::span<const FloatVal>
    ModelFloatConditional::literals(const ModelPassContext& context,
                                    ModelRecordIndex<ModelFloatConditionalRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatConditional, record.value());
        const FloatConditionalRecord& r = floats.conditional_records[record.value()];
        if (!has_literals(r.kind))
            return {};
        return inspector_payload(floats.conditional_literals, r.branch_first, r.count);
    }

    ModelBoolIndexes
    ModelFloatConditional::presences(const ModelPassContext& context,
                                     ModelRecordIndex<ModelFloatConditionalRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatConditional, record.value());
        const FloatConditionalRecord& r = floats.conditional_records[record.value()];
        if (r.kind != ModelFloatConditionalKind::OptionalVariable)
            return {};
        return ModelBoolIndexes(inspector_payload(floats.conditional_presences, r.presence_first, r.count));
    }

    std::span<const std::uint32_t>
    ModelFloatConditional::literal_presences(const ModelPassContext& context,
                                             ModelRecordIndex<ModelFloatConditionalRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatConditional, record.value());
        const FloatConditionalRecord& r = floats.conditional_records[record.value()];
        if (r.kind != ModelFloatConditionalKind::OptionalLiteral)
            return {};
        return inspector_payload(floats.conditional_presences, r.presence_first, r.count);
    }

    // Neural networks

    namespace {

        const FloatNeuralRecord&
        float_neural(const void* record) noexcept {
            return stored<FloatNeuralRecord>(record);
        }

    } // namespace

    std::size_t
    ModelFloatNeuralRecord::input_count() const noexcept {
        return float_neural(_record).input_count;
    }

    std::size_t
    ModelFloatNeuralRecord::output_count() const noexcept {
        return float_neural(_record).output_count;
    }

    std::size_t
    ModelFloatNeuralRecord::node_count() const noexcept {
        return float_neural(_record).node_count;
    }

    std::size_t
    ModelFloatNeuralRecord::edge_count() const noexcept {
        return float_neural(_record).edge_count;
    }

    int
    ModelFloatNeuralRecord::node_offset() const noexcept {
        return float_neural(_record).node_offset;
    }

    int
    ModelFloatNeuralRecord::edge_offset() const noexcept {
        return float_neural(_record).edge_offset;
    }

    ModelNeuronType
    ModelFloatNeuralRecord::activation() const noexcept {
        return float_neural(_record).activation;
    }

    ModelPassRecords<ModelFloatNeuralRecord>
    ModelFloatNeural::records(const ModelPassContext& context) {
        return pass_records<ModelFloatNeuralRecord>(context, PassView::FloatNeural);
    }

    ModelFloatIndexes
    ModelFloatNeural::variables(const ModelPassContext& context, ModelRecordIndex<ModelFloatNeuralRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatNeural, record.value());
        const FloatNeuralRecord& r = floats.neural_records[record.value()];
        return ModelFloatIndexes(inspector_payload(floats.neural_variables, r.variable_first,
                                                   static_cast<std::size_t>(r.input_count) + r.output_count));
    }

    std::span<const FloatVal>
    ModelFloatNeural::values(const ModelPassContext& context, ModelRecordIndex<ModelFloatNeuralRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatNeural, record.value());
        const FloatNeuralRecord& r = floats.neural_records[record.value()];
        return inspector_payload(floats.neural_values, r.value_first,
                                 static_cast<std::size_t>(r.node_count) + r.edge_count);
    }

    std::span<const int>
    ModelFloatNeural::ids(const ModelPassContext& context, ModelRecordIndex<ModelFloatNeuralRecord> record) {
        const FloatModule& floats = entry_floats(context, PassView::FloatNeural, record.value());
        const FloatNeuralRecord& r = floats.neural_records[record.value()];
        const std::size_t count =
            static_cast<std::size_t>(r.input_count) + r.output_count + r.edge_count + r.node_count;
        return inspector_payload(floats.neural_ids, r.id_first, count);
    }

    // Integer-float channels

    ModelIntIndex
    ModelFloatChannelRecord::integer() const noexcept {
        return ModelIntIndex(stored<IntFloatChannelRecord>(_record).integer);
    }

    ModelFloatIndex
    ModelFloatChannelRecord::floating() const noexcept {
        return ModelFloatIndex(stored<IntFloatChannelRecord>(_record).floating);
    }

    ModelPassRecords<ModelFloatChannelRecord>
    ModelFloatChannel::records(const ModelPassContext& context) {
        return pass_records<ModelFloatChannelRecord>(context, PassView::FloatChannel);
    }

    // Float expressions

    ModelFloatExpressionUse
    ModelFloatExpressionRecord::use() const noexcept {
        return stored<FloatExpressionRecord>(_record).use;
    }

    FloatRelType
    ModelFloatExpressionRecord::relation() const noexcept {
        return stored<FloatExpressionRecord>(_record).relation;
    }

    std::optional<ModelFloatIndex>
    ModelFloatExpressionRecord::result() const noexcept {
        const auto& r = stored<FloatExpressionRecord>(_record);
        return optional_index<ModelFloatIndex>(r.use == ModelFloatExpressionUse::Materialize, r.result);
    }

    ModelReification
    ModelFloatExpressionRecord::reification() const noexcept {
        const auto& r = stored<FloatExpressionRecord>(_record);
        return make_reification(r.use == ModelFloatExpressionUse::Reify, r.control, r.mode, r.literal);
    }

    ModelPassRecords<ModelFloatExpressionRecord>
    ModelFloatExpression::records(const ModelPassContext& context) {
        return pass_records<ModelFloatExpressionRecord>(context, PassView::FloatExpression);
    }

} // namespace Gecode

// STATISTICS: model-any
