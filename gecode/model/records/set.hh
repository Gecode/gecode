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
#ifndef GECODE_MODEL_RECORDS_SET_HH
#define GECODE_MODEL_RECORDS_SET_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/record-kinds.hh>

#ifdef GECODE_HAS_SET_VARS

namespace Gecode {

    /**
     * Accessor of one set constraint record. Its constants are read through
     * ModelSetConstraint, and ModelSetOpcode gives the type of each operand.
     * \ingroup TaskModelModelSetRecords
     */
    class GECODE_MODEL_EXPORT ModelSetConstraintRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelSetConstraintRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelSetOpcode opcode() const noexcept;
        /// The left operand: an integer for Member, a set otherwise.
        ModelVariableIndex left() const noexcept;
        /// The right operand: absent for Domain, a set for Relation, Member,
        /// Algebra, ConvexHull and Ite, and an integer otherwise.
        std::optional<ModelVariableIndex> right() const noexcept;
        /// The result set of Algebra and Ite.
        std::optional<ModelSetIndex> result() const noexcept;
        /// The Boolean condition of Ite.
        std::optional<ModelBoolIndex> condition() const noexcept;
        /// The relation of Relation, Member and Domain.
        std::optional<SetRelType> set_relation() const noexcept;
        /// The relation of Mixed.
        std::optional<IntRelType> int_relation() const noexcept;
        /// The operation of Algebra unless symmetric_difference().
        std::optional<SetOpType> set_operation() const noexcept;
        /// Whether Algebra posts the symmetric difference.
        bool symmetric_difference() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
    };

    /// Inspection of the set constraint records during a pass callback.
    /// \ingroup TaskModelModelSetRecords
    class GECODE_MODEL_EXPORT ModelSetConstraint {
    public:
        /// The set constraint records of the callback's entry operations.
        static ModelPassRecords<ModelSetConstraintRecord> records(const ModelPassContext&);
        /**
         * Return the elements of a Weights record \a record, parallel to its
         * weights, and an empty view otherwise.
         */
        static std::span<const int> values(const ModelPassContext&, ModelRecordIndex<ModelSetConstraintRecord> record);
        /**
         * Return the weights of a Weights record \a record, and an empty view
         * otherwise.
         */
        static std::span<const int> weights(const ModelPassContext&, ModelRecordIndex<ModelSetConstraintRecord> record);
        /**
         * Return the constant domain of a Domain record \a record, and the
         * empty set otherwise.
         */
        static IntSet domain(const ModelPassContext&, ModelRecordIndex<ModelSetConstraintRecord> record);
    };

    /**
     * Accessor of one set global record. Its arrays are read through
     * ModelSetGlobal.
     * \ingroup TaskModelModelSetRecords
     */
    class GECODE_MODEL_EXPORT ModelSetGlobalRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelSetGlobalRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelSetGlobalKind kind() const noexcept;
        /// The relation of Count.
        std::optional<IntRelType> relation() const noexcept;
        /// Whether Count compares against a constant set.
        bool constant_sets() const noexcept;
        /// Whether Count has a constant result.
        bool constant_result() const noexcept;
        /// Whether Gcc or GccBounds is closed over its cover values.
        bool closed() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
        /// The propagation level of Count, Gcc and GccBounds, IPL_DEF otherwise.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the set global records during a pass callback.
    /// \ingroup TaskModelModelSetRecords
    class GECODE_MODEL_EXPORT ModelSetGlobal {
    public:
        /// The set global records of the callback's entry operations.
        static ModelPassRecords<ModelSetGlobalRecord> records(const ModelPassContext&);
        /**
         * Return the set variables of record \a record. Count without
         * constant_sets() has the counted sets followed by the compared set.
         * SumPred has none.
         */
        static ModelSetIndexes sets(const ModelPassContext&, ModelRecordIndex<ModelSetGlobalRecord> record);
        /**
         * Return the integer variables of record \a record: the result of
         * Count without constant_result(), the counts of Gcc, and the
         * selector and the sum of SumPred. The view is empty otherwise.
         */
        static ModelIntIndexes integers(const ModelPassContext&, ModelRecordIndex<ModelSetGlobalRecord> record);
        /**
         * Return the values of record \a record: the range pairs of the
         * constant set of Count with constant_sets(), the cover values of
         * Gcc and GccBounds, and the sum of each constant set of SumPred.
         * The view is empty otherwise.
         */
        static std::span<const int> values(const ModelPassContext&, ModelRecordIndex<ModelSetGlobalRecord> record);
        /**
         * Return the bounds of record \a record: the constant result of
         * Count with constant_result(), and the lower and upper occurrence
         * bound of each cover value of GccBounds. The view is empty
         * otherwise.
         */
        static std::span<const int> bounds(const ModelPassContext&, ModelRecordIndex<ModelSetGlobalRecord> record);
    };

    /**
     * Accessor of one set array record. Its arrays and constant sets are
     * read through ModelSetArray, and ModelSetArrayKind gives the meaning
     * of each operand.
     * \ingroup TaskModelModelSetRecords
     */
    class GECODE_MODEL_EXPORT ModelSetArrayRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelSetArrayRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelSetArrayKind kind() const noexcept;
        /// The operation of the Select kinds, SOT_DISJOINT_UNION or SOT_UNION
        /// for Union, and SOT_INTERSECTION for Intersect.
        std::optional<SetOpType> operation() const noexcept;
        /// The number of set variables.
        std::size_t size() const noexcept;
        /// The number of constant sets of ElementConst and SelectConst.
        std::size_t literal_count() const noexcept;
        /// Whether each set has a presence literal.
        bool optional() const noexcept;
        /// Whether an element is a matrix element with row_selector().
        bool matrix() const noexcept;
        /// The selector: a set for Member, SequenceUnion and the Select
        /// kinds, and the index or column integer of the Element kinds.
        std::optional<ModelVariableIndex> selector() const noexcept;
        /// The row integer of a matrix() element.
        std::optional<ModelIntIndex> row_selector() const noexcept;
        /// The result set of the Element, Select, Union and Intersect kinds.
        std::optional<ModelSetIndex> result() const noexcept;
        /// The width of a matrix() element, zero otherwise.
        std::size_t width() const noexcept;
        /// The height of a matrix() element, zero otherwise.
        std::size_t height() const noexcept;
        /// The first index, or the first column of a matrix(), of the
        /// Element and Select kinds.
        std::optional<int> offset() const noexcept;
        /// The first row of a matrix() element.
        std::optional<int> row_offset() const noexcept;
        /// The value of Precede that comes first.
        std::optional<int> before() const noexcept;
        /// The value of Precede that comes second.
        std::optional<int> after() const noexcept;
        /// The cardinality of the sets of AtmostOne.
        std::optional<int> cardinality() const noexcept;
    };

    /// Inspection of the set array records during a pass callback.
    /// \ingroup TaskModelModelSetRecords
    class GECODE_MODEL_EXPORT ModelSetArray {
    public:
        /// The set array records of the callback's entry operations.
        static ModelPassRecords<ModelSetArrayRecord> records(const ModelPassContext&);
        /// Return the set variables of record \a record, in posting order.
        static ModelSetIndexes sets(const ModelPassContext&, ModelRecordIndex<ModelSetArrayRecord> record);
        /**
         * Return the presence literals of an optional record \a record, one
         * per set, and an empty view otherwise.
         */
        static ModelBoolIndexes presences(const ModelPassContext&, ModelRecordIndex<ModelSetArrayRecord> record);
        /**
         * Return constant set \a k of record \a record.
         * \exception ModelOutOfRange unless \a k is below literal_count().
         */
        static IntSet literal(const ModelPassContext&, ModelRecordIndex<ModelSetArrayRecord> record, std::size_t k);
        /**
         * Return the universe of a Select record \a record, and the empty set
         * otherwise.
         */
        static IntSet universe(const ModelPassContext&, ModelRecordIndex<ModelSetArrayRecord> record);
    };

    /// Accessor of one set channel record. Its arrays are read through
    /// ModelSetChannel.
    /// \ingroup TaskModelModelSetRecords
    class GECODE_MODEL_EXPORT ModelSetChannelRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelSetChannelRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The channel.
        ModelSetChannelKind kind() const noexcept;
        /// The index of the first entry of the first array.
        int first_offset() const noexcept;
        /// The index of the first entry of the second array.
        int second_offset() const noexcept;
        /// The set of Sorted, BoolSet, Range and Roots.
        std::optional<ModelSetIndex> selector() const noexcept;
        /// The result set of Range and Roots.
        std::optional<ModelSetIndex> result() const noexcept;
        /// The propagation level of the integer or Boolean side of IntSet,
        /// BoolSet and Exact Roots.
        IntPropLevel ipl() const noexcept;
        /// The sizing of Roots.
        std::optional<ModelRootsSizing> roots_sizing() const noexcept;
    };

    /// Inspection of the set channel records during a pass callback.
    /// \ingroup TaskModelModelSetRecords
    class GECODE_MODEL_EXPORT ModelSetChannel {
    public:
        /// The set channel records of the callback's entry operations.
        static ModelPassRecords<ModelSetChannelRecord> records(const ModelPassContext&);
        /**
         * Return the first array of record \a record: the Booleans of
         * BoolSet, the sets of SetInverse, and the integers otherwise.
         */
        static ModelIndexes<ModelVariableIndex> first(const ModelPassContext&,
                                                      ModelRecordIndex<ModelSetChannelRecord> record);
        /**
         * Return the sets of the second array of an IntSet or SetInverse
         * record \a record, and an empty view otherwise.
         */
        static ModelSetIndexes second(const ModelPassContext&, ModelRecordIndex<ModelSetChannelRecord> record);
    };

    /**
     * Accessor of one set expression record that expression legalization
     * has not yet decomposed.
     *
     * The accessor does not expose the Model::SetExpr operands, for the
     * reason given at ModelIntExpressionRecord.
     * \ingroup TaskModelModelSetRecords
     */
    class GECODE_MODEL_EXPORT ModelSetExpressionRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelSetExpressionRecord(const void* record) noexcept : _record(record) {}

    public:
        /// How the record uses its expressions.
        ModelSetExpressionUse use() const noexcept;
        /// The relation of Relation and Reify.
        SetRelType relation() const noexcept;
        /// The set result of Materialize.
        std::optional<ModelSetIndex> result() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
    };

    /// Inspection of the set expression records during a pass callback.
    /// \ingroup TaskModelModelSetRecords
    class GECODE_MODEL_EXPORT ModelSetExpression {
    public:
        /// The set expression records of the callback's entry operations.
        static ModelPassRecords<ModelSetExpressionRecord> records(const ModelPassContext&);
    };

} // namespace Gecode

#endif

#endif

// STATISTICS: model-any
