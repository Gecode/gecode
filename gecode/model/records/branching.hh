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
#ifndef GECODE_MODEL_RECORDS_BRANCHING_HH
#define GECODE_MODEL_RECORDS_BRANCHING_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelBranch
    /// @{

    /// Accessor of one branching or assignment of any variable type.
    class GECODE_MODEL_EXPORT ModelBranchRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelBranchRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The number of variables.
        std::size_t size() const noexcept;
        /// Whether the record is an assignment rather than a branching.
        bool assignment() const noexcept;
    };

    /**
     * Inspection of the branchings during a pass callback, one class per
     * variable type. Their tokens cannot be erased or replaced.
     * ModelPassContext::for_each_operand reads the variables of a branching;
     * its selection stays private.
     */
    class GECODE_MODEL_EXPORT ModelIntBranch {
    public:
        /// The integer branchings and assignments of the callback's entry operations.
        static ModelPassRecords<ModelBranchRecord> records(const ModelPassContext&);
    };

    /// Inspection of the Boolean branchings during a pass callback.
    class GECODE_MODEL_EXPORT ModelBoolBranch {
    public:
        /// The Boolean branchings and assignments of the callback's entry operations.
        static ModelPassRecords<ModelBranchRecord> records(const ModelPassContext&);
    };

#ifdef GECODE_HAS_SET_VARS
    /// Inspection of the set branchings during a pass callback.
    class GECODE_MODEL_EXPORT ModelSetBranch {
    public:
        /// The set branchings and assignments of the callback's entry operations.
        static ModelPassRecords<ModelBranchRecord> records(const ModelPassContext&);
    };
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    /// Inspection of the float branchings during a pass callback.
    class GECODE_MODEL_EXPORT ModelFloatBranch {
    public:
        /// The float branchings and assignments of the callback's entry operations.
        static ModelPassRecords<ModelBranchRecord> records(const ModelPassContext&);
    };
#endif

    /**
     * Accessor of one assignment of the items of a multidimensional bin
     * packing, posted by assign(Model&, ModelBinPackingConflicts, const
     * IntAssign&). It lowers to an assign brancher over the item bins that
     * the packing's conflicts select, so its operands stay opaque.
     */
    class GECODE_MODEL_EXPORT ModelPackingAssignRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelPackingAssignRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The record index of the multidimensional packing, valid for the
        /// ModelPacking payload accessors.
        std::size_t producer() const noexcept;
        /// The value selection of the assignment.
        IntAssign::Select selection() const noexcept;
    };

    /**
     * Inspection of the packing assignments during a pass callback. Their
     * tokens cannot be erased or replaced, and erasing the packing of an
     * assignment fails the compilation.
     */
    class GECODE_MODEL_EXPORT ModelPackingAssign {
    public:
        /// The packing assignments of the callback's entry operations.
        static ModelPassRecords<ModelPackingAssignRecord> records(const ModelPassContext&);
    };

    /// The operation of a ModelOpenIntListRecord.
    enum class ModelOpenIntListUse : unsigned char {
        Distinct,    ///< distinct over the list
        Extensional, ///< extensional over the list
        Branch,      ///< A branching over the list
        Rel,         ///< rel between consecutive positions
        Precede,     ///< precede over the list
        Sequence,    ///< sequence over the list
        SlidingSum,  ///< sliding_sum over the list
        Min,         ///< min of the list
        Max          ///< max of the list
    };

    /**
     * Accessor of one constraint or branching over an open integer or
     * Boolean list. Its positions exist only at runtime, so its operands
     * stay opaque.
     */
    class GECODE_MODEL_EXPORT ModelOpenIntListRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelOpenIntListRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The declaration index of the list.
        std::size_t list() const noexcept;
        /// The operation.
        ModelOpenIntListUse use() const noexcept;
        /// The variable type of the list, Integer or Boolean.
        ModelVariableType type() const noexcept;
    };

    /**
     * Inspection of the operations over open integer and Boolean lists
     * during a pass callback. Their tokens cannot be erased or replaced.
     */
    class GECODE_MODEL_EXPORT ModelOpenIntList {
    public:
        /// The open-list operations of the callback's entry operations.
        static ModelPassRecords<ModelOpenIntListRecord> records(const ModelPassContext&);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
