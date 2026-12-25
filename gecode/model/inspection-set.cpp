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
#include <gecode/model/records/set.hh>

namespace Gecode {

    using ModelDetail::entry_store;
    using ModelDetail::inspector_payload;
    using ModelDetail::make_reification;
    using ModelDetail::optional_index;
    using ModelDetail::optional_value;
    using ModelDetail::pass_records;
    using ModelDetail::PassView;
    using ModelDetail::Pool;
    using ModelDetail::SetArrayRecord;
    using ModelDetail::SetChannelRecord;
    using ModelDetail::SetDomain;
    using ModelDetail::SetExpressionRecord;
    using ModelDetail::SetGlobalRecord;
    using ModelDetail::SetModule;
    using ModelDetail::SetRecord;
    using ModelDetail::stored;
    namespace SetArrayFlag = ModelDetail::SetArrayFlag;
    namespace SetGlobalFlag = ModelDetail::SetGlobalFlag;

    namespace {

        /// Return the set module of \a context after checking that an entry
        /// operation of \a view uses \a record.
        const SetModule&
        entry_sets(const ModelPassContext& context, PassView view, std::size_t record) {
            return *entry_store(context, view, record).sets;
        }

        /// Return the set of the \a ranges range pairs of \a bounds from
        /// \a first.
        IntSet
        stored_set(const Pool<int>& bounds, std::size_t first, std::size_t ranges) {
            const std::span<const int> pairs = inspector_payload(bounds, first, 2 * ranges);
            if (ranges == 0)
                return IntSet::empty;
            return IntSet(reinterpret_cast<const int (*)[2]>(pairs.data()), static_cast<int>(ranges));
        }

    } // namespace

    // Domains

    std::size_t
    ModelPassContext::set_var_count() const {
        const ModelDetail::Store& s = ModelDetail::pass_store(*this);
        return s.sets ? s.sets->domains.size() : 0;
    }

    ModelSetDomain
    ModelPassContext::set_domain(ModelSetIndex local_index) const {
        _state->inspect();
        _state->require_local(ModelVariableType::Set, local_index.value());
        const SetModule& sets = *_state->owned->sets;
        const SetDomain& d = sets.domains[local_index.value()];
        return {stored_set(sets.bounds, d.first, d.glb_ranges),
                stored_set(sets.bounds, d.first + 2 * std::size_t{d.glb_ranges}, d.lub_ranges), d.card_min, d.card_max};
    }

    // Set constraints

    namespace {

        /// Return the set constraint record of accessor storage \a record.
        const SetRecord&
        set_record(const void* record) noexcept {
            return stored<SetRecord>(record);
        }

        bool
        set_reified(const SetRecord& r) noexcept {
            return (r.flags & ModelDetail::SetFlag::reified) != 0;
        }

    } // namespace

    ModelSetOpcode
    ModelSetConstraintRecord::opcode() const noexcept {
        return set_record(_record).opcode;
    }

    ModelVariableIndex
    ModelSetConstraintRecord::left() const noexcept {
        const SetRecord& r = set_record(_record);
        return {r.opcode == ModelSetOpcode::Member ? ModelVariableType::Integer : ModelVariableType::Set, r.left};
    }

    std::optional<ModelVariableIndex>
    ModelSetConstraintRecord::right() const noexcept {
        const SetRecord& r = set_record(_record);
        switch (r.opcode) {
        case ModelSetOpcode::Domain:
            // The right operand of Domain addresses its ranges.
            return std::nullopt;
        case ModelSetOpcode::Relation:
        case ModelSetOpcode::Member:
        case ModelSetOpcode::Algebra:
        case ModelSetOpcode::ConvexHull:
        case ModelSetOpcode::Ite:
            return ModelVariableIndex(ModelVariableType::Set, r.right);
        default:
            return ModelVariableIndex(ModelVariableType::Integer, r.right);
        }
    }

    std::optional<ModelSetIndex>
    ModelSetConstraintRecord::result() const noexcept {
        const SetRecord& r = set_record(_record);
        return optional_index<ModelSetIndex>(r.opcode == ModelSetOpcode::Algebra || r.opcode == ModelSetOpcode::Ite,
                                             r.control);
    }

    std::optional<ModelBoolIndex>
    ModelSetConstraintRecord::condition() const noexcept {
        const SetRecord& r = set_record(_record);
        return optional_index<ModelBoolIndex>(r.opcode == ModelSetOpcode::Ite, r.auxiliary);
    }

    std::optional<SetRelType>
    ModelSetConstraintRecord::set_relation() const noexcept {
        const SetRecord& r = set_record(_record);
        return optional_value(r.opcode == ModelSetOpcode::Relation || r.opcode == ModelSetOpcode::Member ||
                                  r.opcode == ModelSetOpcode::Domain,
                              static_cast<SetRelType>(r.relation));
    }

    std::optional<IntRelType>
    ModelSetConstraintRecord::int_relation() const noexcept {
        const SetRecord& r = set_record(_record);
        return optional_value(r.opcode == ModelSetOpcode::Mixed, static_cast<IntRelType>(r.relation));
    }

    std::optional<SetOpType>
    ModelSetConstraintRecord::set_operation() const noexcept {
        const SetRecord& r = set_record(_record);
        return optional_value(r.opcode == ModelSetOpcode::Algebra && !symmetric_difference(),
                              static_cast<SetOpType>(r.relation));
    }

    bool
    ModelSetConstraintRecord::symmetric_difference() const noexcept {
        const SetRecord& r = set_record(_record);
        return r.opcode == ModelSetOpcode::Algebra && r.relation == ModelDetail::symmetric_difference_relation;
    }

    ModelReification
    ModelSetConstraintRecord::reification() const noexcept {
        const SetRecord& r = set_record(_record);
        return make_reification(set_reified(r), r.control, r.mode, r.literal);
    }

    ModelPassRecords<ModelSetConstraintRecord>
    ModelSetConstraint::records(const ModelPassContext& context) {
        return pass_records<ModelSetConstraintRecord>(context, PassView::SetConstraint);
    }

    std::span<const int>
    ModelSetConstraint::values(const ModelPassContext& context, ModelRecordIndex<ModelSetConstraintRecord> record) {
        const SetModule& sets = entry_sets(context, PassView::SetConstraint, record.value());
        const SetRecord& r = sets.records[record.value()];
        if (r.opcode != ModelSetOpcode::Weights)
            return {};
        // The control of Weights addresses its values and weights.
        return inspector_payload(sets.values, r.control, r.auxiliary);
    }

    std::span<const int>
    ModelSetConstraint::weights(const ModelPassContext& context, ModelRecordIndex<ModelSetConstraintRecord> record) {
        const SetModule& sets = entry_sets(context, PassView::SetConstraint, record.value());
        const SetRecord& r = sets.records[record.value()];
        if (r.opcode != ModelSetOpcode::Weights)
            return {};
        return inspector_payload(sets.weights, r.control, r.auxiliary);
    }

    IntSet
    ModelSetConstraint::domain(const ModelPassContext& context, ModelRecordIndex<ModelSetConstraintRecord> record) {
        const SetModule& sets = entry_sets(context, PassView::SetConstraint, record.value());
        const SetRecord& r = sets.records[record.value()];
        if (r.opcode != ModelSetOpcode::Domain)
            return IntSet::empty;
        // The right operand of Domain addresses its ranges.
        return stored_set(sets.bounds, r.right, r.auxiliary);
    }

    // Set globals

    namespace {

        const SetGlobalRecord&
        set_global(const void* record) noexcept {
            return stored<SetGlobalRecord>(record);
        }

        bool
        set_global_flag(const void* record, unsigned char flag) noexcept {
            return (set_global(record).flags & flag) != 0;
        }

        /// Return the literal of the reification of \a r: 1 for false, 2 for
        /// true and 0 for a control variable or no reification.
        unsigned int
        set_global_literal(const SetGlobalRecord& r) noexcept {
            return (r.flags & SetGlobalFlag::control_literal_value) >> SetGlobalFlag::control_literal_value_shift;
        }

    } // namespace

    ModelSetGlobalKind
    ModelSetGlobalRecord::kind() const noexcept {
        return set_global(_record).kind;
    }

    std::optional<IntRelType>
    ModelSetGlobalRecord::relation() const noexcept {
        const SetGlobalRecord& r = set_global(_record);
        return optional_value(r.kind == ModelSetGlobalKind::Count, static_cast<IntRelType>(r.relation));
    }

    bool
    ModelSetGlobalRecord::constant_sets() const noexcept {
        return set_global_flag(_record, SetGlobalFlag::constant_sets);
    }

    bool
    ModelSetGlobalRecord::constant_result() const noexcept {
        return set_global_flag(_record, SetGlobalFlag::constant_result);
    }

    bool
    ModelSetGlobalRecord::closed() const noexcept {
        return set_global_flag(_record, SetGlobalFlag::closed);
    }

    ModelReification
    ModelSetGlobalRecord::reification() const noexcept {
        const SetGlobalRecord& r = set_global(_record);
        return make_reification(set_global_flag(_record, SetGlobalFlag::reified), r.control, r.mode,
                                set_global_literal(r));
    }

    IntPropLevel
    ModelSetGlobalRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(set_global(_record).ipl);
    }

    ModelPassRecords<ModelSetGlobalRecord>
    ModelSetGlobal::records(const ModelPassContext& context) {
        return pass_records<ModelSetGlobalRecord>(context, PassView::SetGlobal);
    }

    ModelSetIndexes
    ModelSetGlobal::sets(const ModelPassContext& context, ModelRecordIndex<ModelSetGlobalRecord> record) {
        const auto& globals = entry_sets(context, PassView::SetGlobal, record.value()).globals;
        const SetGlobalRecord& r = globals.records[record.value()];
        return ModelSetIndexes(inspector_payload(globals.sets, r.set_first, r.set_count));
    }

    ModelIntIndexes
    ModelSetGlobal::integers(const ModelPassContext& context, ModelRecordIndex<ModelSetGlobalRecord> record) {
        const auto& globals = entry_sets(context, PassView::SetGlobal, record.value()).globals;
        const SetGlobalRecord& r = globals.records[record.value()];
        return ModelIntIndexes(inspector_payload(globals.integers, r.int_first, r.int_count));
    }

    std::span<const int>
    ModelSetGlobal::values(const ModelPassContext& context, ModelRecordIndex<ModelSetGlobalRecord> record) {
        const auto& globals = entry_sets(context, PassView::SetGlobal, record.value()).globals;
        const SetGlobalRecord& r = globals.records[record.value()];
        return inspector_payload(globals.values, r.value_first, r.value_count);
    }

    std::span<const int>
    ModelSetGlobal::bounds(const ModelPassContext& context, ModelRecordIndex<ModelSetGlobalRecord> record) {
        const auto& globals = entry_sets(context, PassView::SetGlobal, record.value()).globals;
        const SetGlobalRecord& r = globals.records[record.value()];
        return inspector_payload(globals.bounds, r.bound_first, r.bound_count);
    }

    // Set arrays

    namespace {

        const SetArrayRecord&
        set_array(const void* record) noexcept {
            return stored<SetArrayRecord>(record);
        }

        bool
        set_array_flag(const void* record, unsigned char flag) noexcept {
            return (set_array(record).flags & flag) != 0;
        }

        /// Whether \a kind selects with a set; its record keeps the universe
        /// in a and b.
        bool
        is_select(ModelSetArrayKind kind) noexcept {
            return kind == ModelSetArrayKind::SelectVar || kind == ModelSetArrayKind::SelectConst;
        }

    } // namespace

    ModelSetArrayKind
    ModelSetArrayRecord::kind() const noexcept {
        return set_array(_record).kind;
    }

    std::optional<SetOpType>
    ModelSetArrayRecord::operation() const noexcept {
        const SetArrayRecord& r = set_array(_record);
        if (r.kind == ModelSetArrayKind::Intersect)
            return SOT_INTERSECTION;
        return optional_value(is_select(r.kind) || r.kind == ModelSetArrayKind::Union, static_cast<SetOpType>(r.op));
    }

    std::size_t
    ModelSetArrayRecord::size() const noexcept {
        return set_array(_record).count;
    }

    std::size_t
    ModelSetArrayRecord::literal_count() const noexcept {
        return set_array(_record).literal_count;
    }

    bool
    ModelSetArrayRecord::optional() const noexcept {
        return set_array_flag(_record, SetArrayFlag::optional);
    }

    bool
    ModelSetArrayRecord::matrix() const noexcept {
        return set_array_flag(_record, SetArrayFlag::row_selector);
    }

    std::optional<ModelVariableIndex>
    ModelSetArrayRecord::selector() const noexcept {
        const SetArrayRecord& r = set_array(_record);
        if (r.flags & SetArrayFlag::set_selector)
            return ModelVariableIndex(ModelVariableType::Set, r.selector);
        if (r.flags & SetArrayFlag::int_selector)
            return ModelVariableIndex(ModelVariableType::Integer, r.selector);
        return std::nullopt;
    }

    std::optional<ModelIntIndex>
    ModelSetArrayRecord::row_selector() const noexcept {
        const SetArrayRecord& r = set_array(_record);
        return optional_index<ModelIntIndex>(r.flags & SetArrayFlag::row_selector, r.selector2);
    }

    std::optional<ModelSetIndex>
    ModelSetArrayRecord::result() const noexcept {
        const SetArrayRecord& r = set_array(_record);
        return optional_index<ModelSetIndex>(r.flags & SetArrayFlag::set_result, r.result);
    }

    std::size_t
    ModelSetArrayRecord::width() const noexcept {
        return set_array(_record).width;
    }

    std::size_t
    ModelSetArrayRecord::height() const noexcept {
        return set_array(_record).height;
    }

    std::optional<int>
    ModelSetArrayRecord::offset() const noexcept {
        const SetArrayRecord& r = set_array(_record);
        return optional_value(is_select(r.kind) || (r.flags & SetArrayFlag::int_selector) != 0, r.offset);
    }

    std::optional<int>
    ModelSetArrayRecord::row_offset() const noexcept {
        return optional_value(matrix(), set_array(_record).offset2);
    }

    std::optional<int>
    ModelSetArrayRecord::before() const noexcept {
        const SetArrayRecord& r = set_array(_record);
        return optional_value(r.kind == ModelSetArrayKind::Precede, r.a);
    }

    std::optional<int>
    ModelSetArrayRecord::after() const noexcept {
        const SetArrayRecord& r = set_array(_record);
        return optional_value(r.kind == ModelSetArrayKind::Precede, r.b);
    }

    std::optional<int>
    ModelSetArrayRecord::cardinality() const noexcept {
        const SetArrayRecord& r = set_array(_record);
        return optional_value(r.kind == ModelSetArrayKind::AtmostOne, r.a);
    }

    ModelPassRecords<ModelSetArrayRecord>
    ModelSetArray::records(const ModelPassContext& context) {
        return pass_records<ModelSetArrayRecord>(context, PassView::SetArray);
    }

    ModelSetIndexes
    ModelSetArray::sets(const ModelPassContext& context, ModelRecordIndex<ModelSetArrayRecord> record) {
        const SetModule& sets = entry_sets(context, PassView::SetArray, record.value());
        const SetArrayRecord& r = sets.array_records[record.value()];
        return ModelSetIndexes(inspector_payload(sets.array_sets, r.first, r.count));
    }

    ModelBoolIndexes
    ModelSetArray::presences(const ModelPassContext& context, ModelRecordIndex<ModelSetArrayRecord> record) {
        const SetModule& sets = entry_sets(context, PassView::SetArray, record.value());
        const SetArrayRecord& r = sets.array_records[record.value()];
        return ModelBoolIndexes(inspector_payload(sets.array_presences, r.presence_first, r.presence_count));
    }

    IntSet
    ModelSetArray::literal(const ModelPassContext& context, ModelRecordIndex<ModelSetArrayRecord> record,
                           std::size_t k) {
        const SetModule& sets = entry_sets(context, PassView::SetArray, record.value());
        const SetArrayRecord& r = sets.array_records[record.value()];
        if (k >= r.literal_count)
            throw ModelOutOfRange("ModelSetArray::literal: constant set index out of range");
        const SetDomain& d = inspector_payload(sets.array_literals, r.literal_first, r.literal_count)[k];
        return stored_set(sets.array_bounds, d.first, d.lub_ranges);
    }

    IntSet
    ModelSetArray::universe(const ModelPassContext& context, ModelRecordIndex<ModelSetArrayRecord> record) {
        const SetModule& sets = entry_sets(context, PassView::SetArray, record.value());
        const SetArrayRecord& r = sets.array_records[record.value()];
        if (!is_select(r.kind))
            return IntSet::empty;
        // A selection keeps its b universe ranges at a.
        return stored_set(sets.array_bounds, static_cast<std::size_t>(r.a), static_cast<std::size_t>(r.b));
    }

    // Set channels

    namespace {

        const SetChannelRecord&
        set_channel(const void* record) noexcept {
            return stored<SetChannelRecord>(record);
        }

        /// Whether a channel of \a kind relates the integers to set selector.
        bool
        has_selector(ModelSetChannelKind kind) noexcept {
            return kind != ModelSetChannelKind::IntSet && kind != ModelSetChannelKind::SetInverse;
        }

        /// Whether a channel of \a kind has a result set.
        bool
        has_result(ModelSetChannelKind kind) noexcept {
            return kind == ModelSetChannelKind::Range || kind == ModelSetChannelKind::Roots;
        }

    } // namespace

    ModelSetChannelKind
    ModelSetChannelRecord::kind() const noexcept {
        return set_channel(_record).kind;
    }

    int
    ModelSetChannelRecord::first_offset() const noexcept {
        return set_channel(_record).first_offset;
    }

    int
    ModelSetChannelRecord::second_offset() const noexcept {
        return set_channel(_record).second_offset;
    }

    std::optional<ModelSetIndex>
    ModelSetChannelRecord::selector() const noexcept {
        const SetChannelRecord& r = set_channel(_record);
        return optional_index<ModelSetIndex>(has_selector(r.kind), r.selector);
    }

    std::optional<ModelSetIndex>
    ModelSetChannelRecord::result() const noexcept {
        const SetChannelRecord& r = set_channel(_record);
        return optional_index<ModelSetIndex>(has_result(r.kind), r.result);
    }

    IntPropLevel
    ModelSetChannelRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(set_channel(_record).ipl);
    }

    std::optional<ModelRootsSizing>
    ModelSetChannelRecord::roots_sizing() const noexcept {
        const SetChannelRecord& r = set_channel(_record);
        return optional_value(r.kind == ModelSetChannelKind::Roots, r.sizing);
    }

    ModelPassRecords<ModelSetChannelRecord>
    ModelSetChannel::records(const ModelPassContext& context) {
        return pass_records<ModelSetChannelRecord>(context, PassView::SetChannel);
    }

    ModelIndexes<ModelVariableIndex>
    ModelSetChannel::first(const ModelPassContext& context, ModelRecordIndex<ModelSetChannelRecord> record) {
        const SetModule& sets = entry_sets(context, PassView::SetChannel, record.value());
        const SetChannelRecord& r = sets.channel_records[record.value()];
        switch (r.kind) {
        case ModelSetChannelKind::BoolSet:
            return {ModelVariableType::Boolean, inspector_payload(sets.channel_bools, r.first, r.first_count)};
        case ModelSetChannelKind::SetInverse:
            return {ModelVariableType::Set, inspector_payload(sets.channel_sets, r.first, r.first_count)};
        default:
            return {ModelVariableType::Integer, inspector_payload(sets.channel_ints, r.first, r.first_count)};
        }
    }

    ModelSetIndexes
    ModelSetChannel::second(const ModelPassContext& context, ModelRecordIndex<ModelSetChannelRecord> record) {
        const SetModule& sets = entry_sets(context, PassView::SetChannel, record.value());
        const SetChannelRecord& r = sets.channel_records[record.value()];
        if (has_selector(r.kind))
            return {};
        return ModelSetIndexes(inspector_payload(sets.channel_sets, r.second, r.second_count));
    }

    // Set expressions

    ModelSetExpressionUse
    ModelSetExpressionRecord::use() const noexcept {
        return stored<SetExpressionRecord>(_record).use;
    }

    SetRelType
    ModelSetExpressionRecord::relation() const noexcept {
        return stored<SetExpressionRecord>(_record).relation;
    }

    std::optional<ModelSetIndex>
    ModelSetExpressionRecord::result() const noexcept {
        const auto& r = stored<SetExpressionRecord>(_record);
        return optional_index<ModelSetIndex>(r.use == ModelSetExpressionUse::Materialize, r.result);
    }

    ModelReification
    ModelSetExpressionRecord::reification() const noexcept {
        const auto& r = stored<SetExpressionRecord>(_record);
        return make_reification(r.use == ModelSetExpressionUse::Reify, r.control, r.mode, r.literal);
    }

    ModelPassRecords<ModelSetExpressionRecord>
    ModelSetExpression::records(const ModelPassContext& context) {
        return pass_records<ModelSetExpressionRecord>(context, PassView::SetExpression);
    }

} // namespace Gecode

// STATISTICS: model-any
