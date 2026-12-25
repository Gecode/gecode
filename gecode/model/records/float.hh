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
#ifndef GECODE_MODEL_RECORDS_FLOAT_HH
#define GECODE_MODEL_RECORDS_FLOAT_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/record-kinds.hh>

#ifdef GECODE_HAS_FLOAT_VARS

namespace Gecode {

    /**
     * Accessor of one float relation record: left() relation() right(), or
     * left() relation() constant() without a right().
     * \ingroup TaskModelModelFloatRecords
     */
    class GECODE_MODEL_EXPORT ModelFloatRelationRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFloatRelationRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The relation.
        FloatRelType relation() const noexcept;
        /// The left float.
        ModelFloatIndex left() const noexcept;
        /// The right float, absent for a constant right operand.
        std::optional<ModelFloatIndex> right() const noexcept;
        /// The right constant, absent for a variable right operand.
        std::optional<FloatVal> constant() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
    };

    /// Inspection of the float relation records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatRelation {
    public:
        /// The float relation records of the callback's entry operations.
        static ModelPassRecords<ModelFloatRelationRecord> records(const ModelPassContext&);
    };

    /// Accessor of one term coefficient*variable of a float linear record.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatTerm {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        const void* _record;
        explicit ModelFloatTerm(const void* record) noexcept : _record(record) {}

    public:
        /// The float variable.
        ModelFloatIndex variable() const noexcept;
        /// The coefficient.
        FloatVal coefficient() const noexcept;
    };

    /**
     * Accessor of one float linear record: the sum of its terms relation()
     * constant(). Its terms are read through ModelFloatLinear.
     * \ingroup TaskModelModelFloatRecords
     */
    class GECODE_MODEL_EXPORT ModelFloatLinearRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFloatLinearRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The relation.
        FloatRelType relation() const noexcept;
        /// The constant on the right side.
        FloatVal constant() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
    };

    /// Inspection of the float linear records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatLinear {
    public:
        /// The float linear records of the callback's entry operations.
        static ModelPassRecords<ModelFloatLinearRecord> records(const ModelPassContext&);
        /// Return the terms of record \a record in posting order.
        static ModelRecordView<ModelFloatTerm> terms(const ModelPassContext&,
                                                     ModelRecordIndex<ModelFloatLinearRecord> record);
    };

    /// Accessor of one float arithmetic record; ModelFloatArithmeticOpcode
    /// gives the meaning of each operand.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatArithmeticRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFloatArithmeticRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelFloatArithmeticOpcode opcode() const noexcept;
        /// The first float.
        ModelFloatIndex x() const noexcept;
        /// The second float of Plus, Times, Div, Min, Max and Ite.
        std::optional<ModelFloatIndex> y() const noexcept;
        /// The result float.
        ModelFloatIndex result() const noexcept;
        /// The exponent of Pow and NRoot.
        std::optional<int> exponent() const noexcept;
        /// The base of Log and PowBase.
        std::optional<FloatNum> base() const noexcept;
        /// The Boolean condition of Ite.
        std::optional<ModelBoolIndex> condition() const noexcept;
    };

    /// Inspection of the float arithmetic records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatArithmetic {
    public:
        /// The float arithmetic records of the callback's entry operations.
        static ModelPassRecords<ModelFloatArithmeticRecord> records(const ModelPassContext&);
    };

    /// Accessor of one float element or membership record. Its entries are
    /// read through ModelFloatArray.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatArrayRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFloatArrayRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelFloatArrayOpcode opcode() const noexcept;
        /// The number of entries.
        std::size_t size() const noexcept;
        /// The integer selector of the Element opcodes.
        std::optional<ModelIntIndex> selector() const noexcept;
        /// The first index of the Element opcodes.
        std::optional<int> offset() const noexcept;
        /// The result float.
        ModelFloatIndex result() const noexcept;
    };

    /**
     * Inspection of the float element and membership records during a pass
     * callback.
     *
     * \ingroup TaskModelModelFloatRecords
     */
    class GECODE_MODEL_EXPORT ModelFloatArray {
    public:
        /// The float element and membership records of the callback's entry operations.
        static ModelPassRecords<ModelFloatArrayRecord> records(const ModelPassContext&);
        /**
         * Return the float entries of record \a record, and an empty view for
         * the Constants opcodes.
         */
        static ModelFloatIndexes variables(const ModelPassContext&, ModelRecordIndex<ModelFloatArrayRecord> record);
        /**
         * Return the constant entries of a Constants record \a record, and an
         * empty view otherwise.
         */
        static std::span<const FloatVal> constants(const ModelPassContext&,
                                                   ModelRecordIndex<ModelFloatArrayRecord> record);
        /**
         * Return the presence literals of an Optional record \a record, one
         * per entry, and an empty view otherwise.
         */
        static ModelBoolIndexes presences(const ModelPassContext&, ModelRecordIndex<ModelFloatArrayRecord> record);
    };

    /// Accessor of one float order record. Its arrays are read through
    /// ModelFloatOrder.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatOrderRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFloatOrderRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelFloatOrderOpcode opcode() const noexcept;
        /// The number of first floats.
        std::size_t size() const noexcept;
        /// The first position of ArgSort, ArgMinimum and ArgMaximum.
        std::optional<int> offset() const noexcept;
        /// Whether each first float has a presence literal.
        bool optional() const noexcept;
        /// Whether ArgMinimum and ArgMaximum choose the first position.
        bool tiebreak() const noexcept;
        /// Whether the result of ArgMinimum and ArgMaximum is optional.
        bool weak() const noexcept;
        /// The float result of Minimum and Maximum and the integer result of
        /// ArgMinimum and ArgMaximum.
        std::optional<ModelVariableIndex> result() const noexcept;
        /// The Boolean presence of a weak() result.
        std::optional<ModelBoolIndex> result_presence() const noexcept;
    };

    /// Inspection of the float order records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatOrder {
    public:
        /// The float order records of the callback's entry operations.
        static ModelPassRecords<ModelFloatOrderRecord> records(const ModelPassContext&);
        /// Return the first floats of record \a record.
        static ModelFloatIndexes first(const ModelPassContext&, ModelRecordIndex<ModelFloatOrderRecord> record);
        /**
         * Return the second array of record \a record: the floats of Lex and
         * Sort, the integers of ArgSort, and an empty view otherwise.
         */
        static ModelIndexes<ModelVariableIndex> second(const ModelPassContext&,
                                                       ModelRecordIndex<ModelFloatOrderRecord> record);
        /**
         * Return the presence literals of an optional record \a record, one
         * per first float, and an empty view otherwise.
         */
        static ModelBoolIndexes presences(const ModelPassContext&, ModelRecordIndex<ModelFloatOrderRecord> record);
    };

    /**
     * Accessor of one piecewise linear record, an early form that float
     * legalization rewrites: float y() is the function of float x() given
     * by the values that ModelFloatPiecewise reads.
     * \ingroup TaskModelModelFloatRecords
     */
    class GECODE_MODEL_EXPORT ModelFloatPiecewiseRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFloatPiecewiseRecord(const void* record) noexcept : _record(record) {}

    public:
        /// How the function is given.
        ModelFloatPiecewiseKind kind() const noexcept;
        /// The argument float.
        ModelFloatIndex x() const noexcept;
        /// The function value float.
        ModelFloatIndex y() const noexcept;
        /// The number of breakpoints or segments.
        std::size_t size() const noexcept;
    };

    /// Inspection of the piecewise linear records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatPiecewise {
    public:
        /// The piecewise linear records of the callback's entry operations.
        static ModelPassRecords<ModelFloatPiecewiseRecord> records(const ModelPassContext&);
        /**
         * Return the values of record \a record, size() of each array in
         * posting order: the x and y breakpoints of Continuous, and the x
         * starts, x ends, y starts and y ends of NonContinuous.
         */
        static std::span<const FloatVal> values(const ModelPassContext&,
                                                ModelRecordIndex<ModelFloatPiecewiseRecord> record);
    };

    /**
     * Accessor of one multi-way conditional record, an early form that
     * float legalization rewrites: result() follows the branch of the first
     * control that holds, and is unconstrained when none does.
     * \ingroup TaskModelModelFloatRecords
     */
    class GECODE_MODEL_EXPORT ModelFloatConditionalRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFloatConditionalRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The kind of branches.
        ModelFloatConditionalKind kind() const noexcept;
        /// The result float.
        ModelFloatIndex result() const noexcept;
        /// The Boolean presence of the result of the Optional kinds.
        std::optional<ModelBoolIndex> result_presence() const noexcept;
        /// The number of branches.
        std::size_t size() const noexcept;
    };

    /**
     * Inspection of the multi-way conditional records during a pass
     * callback.
     *
     * \ingroup TaskModelModelFloatRecords
     */
    class GECODE_MODEL_EXPORT ModelFloatConditional {
    public:
        /// The multi-way conditional records of the callback's entry operations.
        static ModelPassRecords<ModelFloatConditionalRecord> records(const ModelPassContext&);
        /// Return the Boolean controls of record \a record, one per branch.
        static ModelBoolIndexes controls(const ModelPassContext&, ModelRecordIndex<ModelFloatConditionalRecord> record);
        /**
         * Return the float branches of a Variable or OptionalVariable record
         * \a record, and an empty view otherwise.
         */
        static ModelFloatIndexes branches(const ModelPassContext&,
                                          ModelRecordIndex<ModelFloatConditionalRecord> record);
        /**
         * Return the constant branches of a Literal or OptionalLiteral record
         * \a record, and an empty view otherwise. An absent optional branch
         * reads as zero.
         */
        static std::span<const FloatVal> literals(const ModelPassContext&,
                                                  ModelRecordIndex<ModelFloatConditionalRecord> record);
        /**
         * Return the Boolean branch presences of an OptionalVariable record
         * \a record, and an empty view otherwise.
         */
        static ModelBoolIndexes presences(const ModelPassContext&,
                                          ModelRecordIndex<ModelFloatConditionalRecord> record);
        /**
         * Return 1 for a present and 0 for an absent branch of an
         * OptionalLiteral record \a record, and an empty view otherwise.
         */
        static std::span<const std::uint32_t> literal_presences(const ModelPassContext&,
                                                                ModelRecordIndex<ModelFloatConditionalRecord> record);
    };

    /**
     * Accessor of one neural network record, an early form that float
     * legalization rewrites. Nodes are numbered from node_offset() and edges
     * from edge_offset(); ModelFloatNeural reads the arrays.
     * \ingroup TaskModelModelFloatRecords
     */
    class GECODE_MODEL_EXPORT ModelFloatNeuralRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFloatNeuralRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The number of input floats.
        std::size_t input_count() const noexcept;
        /// The number of output floats.
        std::size_t output_count() const noexcept;
        /// The number of nodes.
        std::size_t node_count() const noexcept;
        /// The number of edges.
        std::size_t edge_count() const noexcept;
        /// The number of the first node.
        int node_offset() const noexcept;
        /// The number of the first edge.
        int edge_offset() const noexcept;
        /// The activation of every non-input node.
        ModelNeuronType activation() const noexcept;
    };

    /// Inspection of the neural network records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatNeural {
    public:
        /// The neural network records of the callback's entry operations.
        static ModelPassRecords<ModelFloatNeuralRecord> records(const ModelPassContext&);
        /**
         * Return the input floats followed by the output floats of record
         * \a record.
         */
        static ModelFloatIndexes variables(const ModelPassContext&, ModelRecordIndex<ModelFloatNeuralRecord> record);
        /**
         * Return the values of record \a record: the bias of each node, then
         * the weight of each edge.
         */
        static std::span<const FloatVal> values(const ModelPassContext&,
                                                ModelRecordIndex<ModelFloatNeuralRecord> record);
        /**
         * Return the identifiers of record \a record: the node of each input
         * and of each output, the parent node of each edge, and the first
         * edge of each node.
         */
        static std::span<const int> ids(const ModelPassContext&, ModelRecordIndex<ModelFloatNeuralRecord> record);
    };

    /// Accessor of one channel between an integer and a float.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatChannelRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFloatChannelRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The integer variable.
        ModelIntIndex integer() const noexcept;
        /// The float variable.
        ModelFloatIndex floating() const noexcept;
    };

    /// Inspection of the integer-float channel records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatChannel {
    public:
        /// The integer-float channel records of the callback's entry operations.
        static ModelPassRecords<ModelFloatChannelRecord> records(const ModelPassContext&);
    };

    /**
     * Accessor of one float expression record that expression legalization
     * has not yet decomposed.
     *
     * The accessor does not expose the Model::FloatExpr operands, for the
     * reason given at ModelIntExpressionRecord.
     * \ingroup TaskModelModelFloatRecords
     */
    class GECODE_MODEL_EXPORT ModelFloatExpressionRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFloatExpressionRecord(const void* record) noexcept : _record(record) {}

    public:
        /// How the record uses its expressions.
        ModelFloatExpressionUse use() const noexcept;
        /// The relation of Relation and Reify.
        FloatRelType relation() const noexcept;
        /// The float result of Materialize.
        std::optional<ModelFloatIndex> result() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
    };

    /// Inspection of the float expression records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatExpression {
    public:
        /// The float expression records of the callback's entry operations.
        static ModelPassRecords<ModelFloatExpressionRecord> records(const ModelPassContext&);
    };

} // namespace Gecode

#endif

#endif

// STATISTICS: model-any
