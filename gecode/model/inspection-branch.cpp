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
#include <gecode/model/records/branching.hh>
#include <gecode/model/records/custom.hh>

#include <cstddef>
#include <cstring>

namespace Gecode {

    using ModelDetail::BoolBranchRecord;
    using ModelDetail::BranchObjectRecord;
    using ModelDetail::CustomRecord;
    using ModelDetail::IntBranchRecord;
    using ModelDetail::is_assignment;
    using ModelDetail::OpenListRecord;
    using ModelDetail::optional_value;
    using ModelDetail::PackingAssignRecord;
    using ModelDetail::pass_records;
    using ModelDetail::PassView;
    using ModelDetail::stored;
    using ModelDetail::TraceRecord;

    // Branchings

    namespace {
        /// Whether branch record type \a Record stores its count and value
        /// selection where IntBranchRecord does.
        template <class Record>
        constexpr bool same_branch_layout =
            offsetof(Record, count) == offsetof(IntBranchRecord, count) &&
            offsetof(Record, value_selection) == offsetof(IntBranchRecord, value_selection);
        static_assert(same_branch_layout<BoolBranchRecord>);
#ifdef GECODE_HAS_SET_VARS
        static_assert(same_branch_layout<ModelDetail::SetBranchRecord>);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        static_assert(same_branch_layout<ModelDetail::FloatBranchRecord>);
#endif

        /// Return the field of type \a T at \a offset of the branch record at
        /// \a record, whatever its variable type.
        template <class T>
        T
        branch_field(const void* record, std::size_t offset) noexcept {
            T value;
            std::memcpy(&value, static_cast<const unsigned char*>(record) + offset, sizeof(T));
            return value;
        }
    } // namespace

    std::size_t
    ModelBranchRecord::size() const noexcept {
        return branch_field<std::uint32_t>(_record, offsetof(IntBranchRecord, count));
    }

    bool
    ModelBranchRecord::assignment() const noexcept {
        return is_assignment(branch_field<unsigned char>(_record, offsetof(IntBranchRecord, value_selection)));
    }

    ModelPassRecords<ModelBranchRecord>
    ModelIntBranch::records(const ModelPassContext& context) {
        return pass_records<ModelBranchRecord>(context, PassView::IntBranch);
    }

    ModelPassRecords<ModelBranchRecord>
    ModelBoolBranch::records(const ModelPassContext& context) {
        return pass_records<ModelBranchRecord>(context, PassView::BoolBranch);
    }

#ifdef GECODE_HAS_SET_VARS
    ModelPassRecords<ModelBranchRecord>
    ModelSetBranch::records(const ModelPassContext& context) {
        return pass_records<ModelBranchRecord>(context, PassView::SetBranch);
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    ModelPassRecords<ModelBranchRecord>
    ModelFloatBranch::records(const ModelPassContext& context) {
        return pass_records<ModelBranchRecord>(context, PassView::FloatBranch);
    }
#endif

    // Packing assignments

    ModelRecordIndex<ModelPackingRecord>
    ModelPackingAssignRecord::producer() const noexcept {
        return ModelRecordIndex<ModelPackingRecord>(stored<PackingAssignRecord>(_record).producer);
    }

    IntAssign::Select
    ModelPackingAssignRecord::selection() const noexcept {
        return static_cast<IntAssign::Select>(stored<PackingAssignRecord>(_record).selection);
    }

    ModelPassRecords<ModelPackingAssignRecord>
    ModelPackingAssign::records(const ModelPassContext& context) {
        return pass_records<ModelPackingAssignRecord>(context, PassView::PackingAssign);
    }

    // Open integer lists

    std::size_t
    ModelOpenIntListRecord::list() const noexcept {
        return stored<OpenListRecord>(_record).list;
    }

    ModelOpenIntListUse
    ModelOpenIntListRecord::use() const noexcept {
        return stored<OpenListRecord>(_record).use;
    }

    ModelVariableType
    ModelOpenIntListRecord::type() const noexcept {
        return stored<OpenListRecord>(_record).type;
    }

    ModelPassRecords<ModelOpenIntListRecord>
    ModelOpenIntList::records(const ModelPassContext& context) {
        return pass_records<ModelOpenIntListRecord>(context, PassView::OpenIntList);
    }

    // Custom actors and branching objects

    std::size_t
    ModelCustomRecord::int_count() const noexcept {
        return stored<CustomRecord>(_record).int_count;
    }

    std::size_t
    ModelCustomRecord::bool_count() const noexcept {
        return stored<CustomRecord>(_record).bool_count;
    }

#ifdef GECODE_HAS_SET_VARS
    std::size_t
    ModelCustomRecord::set_count() const noexcept {
        return stored<CustomRecord>(_record).set_count;
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    std::size_t
    ModelCustomRecord::float_count() const noexcept {
        return stored<CustomRecord>(_record).float_count;
    }
#endif

    bool
    ModelBranchObjectRecord::boolean() const noexcept {
        return ModelDetail::is_bool_branch_object(stored<BranchObjectRecord>(_record).kind);
    }

    std::size_t
    ModelBranchObjectRecord::size() const noexcept {
        return stored<BranchObjectRecord>(_record).count;
    }

    std::optional<double>
    ModelBranchObjectRecord::decay() const noexcept {
        const auto& r = stored<BranchObjectRecord>(_record);
        return optional_value(r.kind != ModelDetail::BranchObjectKind::IntCHB &&
                                  r.kind != ModelDetail::BranchObjectKind::BoolCHB,
                              r.decay);
    }

    bool
    ModelTraceRecord::general() const noexcept {
        return stored<TraceRecord>(_record).kind == ModelDetail::TraceKind::General;
    }

    std::size_t
    ModelTraceRecord::size() const noexcept {
        return stored<TraceRecord>(_record).count;
    }

    int
    ModelTraceRecord::events() const noexcept {
        return stored<TraceRecord>(_record).events;
    }

    ModelPassRecords<ModelCustomRecord>
    ModelCustom::records(const ModelPassContext& context) {
        return pass_records<ModelCustomRecord>(context, PassView::CustomPropagator);
    }

    ModelPassRecords<ModelCustomRecord>
    ModelCustom::brancher_records(const ModelPassContext& context) {
        return pass_records<ModelCustomRecord>(context, PassView::CustomBrancher);
    }

    ModelPassRecords<ModelBranchObjectRecord>
    ModelCustom::branch_object_records(const ModelPassContext& context) {
        return pass_records<ModelBranchObjectRecord>(context, PassView::BranchObject);
    }

    ModelPassRecords<ModelTraceRecord>
    ModelCustom::trace_records(const ModelPassContext& context) {
        return pass_records<ModelTraceRecord>(context, PassView::Trace);
    }

} // namespace Gecode

// STATISTICS: model-any
