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
#ifndef GECODE_MODEL_RECORDS_FLOAT_HH
#define GECODE_MODEL_RECORDS_FLOAT_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

#ifdef GECODE_HAS_FLOAT_VARS

namespace Gecode {

    /**
     * Accessor of one float relation record: left() relation() right(), or
     * left() relation() constant() when constant_right().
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
        std::uint32_t left() const noexcept;
        /// The right float, zero when constant_right().
        std::uint32_t right() const noexcept;
        /// Whether the right operand is constant().
        bool constant_right() const noexcept;
        /// The right constant when constant_right(), zero otherwise.
        FloatVal constant() const noexcept;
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
        std::uint32_t variable() const noexcept;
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
        static ModelRecordView<ModelFloatTerm> terms(const ModelPassContext&, std::size_t record);
    };

    /**
     * The constraint of a ModelFloatArithmeticRecord over its floats.
     *
     * - Plus, Times, Div, Min and Max: result() is x() op y().
     * - Abs, Sqr and Sqrt: result() is op(x()).
     * - Pow and NRoot: result() is the exponent()-th power and root of x().
     * - Ite: result() is x() when Boolean condition() holds and y()
     *   otherwise.
     * - Exp, Ln, the trigonometric functions and their inverses: result()
     *   is op(x()), with MPFR only.
     * - Log and PowBase: result() is the base()-logarithm of x() and base()
     *   raised to x(), with MPFR only.
     * \ingroup TaskModelModelFloatRecords
     */
    enum class ModelFloatArithmeticOpcode : unsigned char {
        Plus,
        Times,
        Div,
        Min,
        Max,
        Abs,
        Sqr,
        Sqrt,
        Pow,
        NRoot,
        Ite
#ifdef GECODE_HAS_MPFR
        ,
        Exp,
        Ln,
        Log,
        PowBase,
        ASin,
        Sin,
        ACos,
        Cos,
        ATan,
        Tan
#endif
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
        std::uint32_t x() const noexcept;
        /// The second float of Plus, Times, Div, Min, Max and Ite, zero
        /// otherwise.
        std::uint32_t y() const noexcept;
        /// The result float.
        std::uint32_t result() const noexcept;
        /// The exponent of Pow and NRoot, zero otherwise.
        int exponent() const noexcept;
        /// The base of Log and PowBase, zero otherwise.
        FloatNum base() const noexcept;
        /// The Boolean condition of Ite, zero otherwise.
        std::uint32_t condition() const noexcept;
    };

    /// Inspection of the float arithmetic records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatArithmetic {
    public:
        /// The float arithmetic records of the callback's entry operations.
        static ModelPassRecords<ModelFloatArithmeticRecord> records(const ModelPassContext&);
    };

    /**
     * The constraint of a ModelFloatArrayRecord over its entries.
     *
     * - ElementConstants, ElementVariables and ElementOptional: float
     *   result() is the entry at integer selector() minus offset(); the
     *   optional entry must be present.
     * - MemberConstants, MemberVariables and MemberOptional: float result()
     *   equals one of the entries, or one of the present entries.
     * \ingroup TaskModelModelFloatRecords
     */
    enum class ModelFloatArrayOpcode : unsigned char {
        ElementConstants,
        ElementVariables,
        ElementOptional,
        MemberVariables,
        MemberOptional,
        MemberConstants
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
        /// The integer selector of the Element opcodes, zero otherwise.
        std::uint32_t selector() const noexcept;
        /// The first index of the Element opcodes, zero otherwise.
        int offset() const noexcept;
        /// The result float.
        std::uint32_t result() const noexcept;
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
        static std::span<const std::uint32_t> variables(const ModelPassContext&, std::size_t record);
        /**
         * Return the constant entries of a Constants record \a record, and an
         * empty view otherwise.
         */
        static std::span<const FloatVal> constants(const ModelPassContext&, std::size_t record);
        /**
         * Return the presence literals of an Optional record \a record, one
         * per entry, and an empty view otherwise.
         */
        static std::span<const std::uint32_t> presences(const ModelPassContext&, std::size_t record);
    };

    /**
     * The constraint of a ModelFloatOrderRecord over its first floats x and
     * its second array y.
     *
     * - LexLess and LexLessEqual: x is lexicographically less than, or less
     *   than or equal to, the floats y.
     * - Increasing, StrictIncreasing, Decreasing and StrictDecreasing: x is
     *   monotone.
     * - Sort: the floats y are x sorted.
     * - ArgSort: the integers y are the stable sorting permutation of x,
     *   numbered from offset().
     * - Minimum and Maximum: float result() is the least and greatest of x.
     * - ArgMinimum and ArgMaximum: integer result() is the position of the
     *   least and greatest of x, numbered from offset(), the first one when
     *   tiebreak(). A weak() result is present by result_presence() only
     *   when an entry is.
     *
     * An optional() record orders, sorts or compares only the present
     * entries of x.
     * \ingroup TaskModelModelFloatRecords
     */
    enum class ModelFloatOrderOpcode : unsigned char {
        LexLess,
        LexLessEqual,
        Increasing,
        StrictIncreasing,
        Decreasing,
        StrictDecreasing,
        Sort,
        ArgSort,
        Minimum,
        Maximum,
        ArgMinimum,
        ArgMaximum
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
        int offset() const noexcept;
        /// Whether each first float has a presence literal.
        bool optional() const noexcept;
        /// Whether ArgMinimum and ArgMaximum choose the first position.
        bool tiebreak() const noexcept;
        /// Whether the result of ArgMinimum and ArgMaximum is optional.
        bool weak() const noexcept;
        /// The float result of Minimum and Maximum, the integer result of
        /// ArgMinimum and ArgMaximum, and zero otherwise.
        std::uint32_t result() const noexcept;
        /// The Boolean presence of a weak() result, zero otherwise.
        std::uint32_t result_presence() const noexcept;
    };

    /// Inspection of the float order records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatOrder {
    public:
        /// The float order records of the callback's entry operations.
        static ModelPassRecords<ModelFloatOrderRecord> records(const ModelPassContext&);
        /// Return the first floats of record \a record.
        static std::span<const std::uint32_t> first(const ModelPassContext&, std::size_t record);
        /**
         * Return the second array of record \a record: the floats of Lex and
         * Sort, the integers of ArgSort, and an empty view otherwise.
         */
        static std::span<const std::uint32_t> second(const ModelPassContext&, std::size_t record);
        /**
         * Return the presence literals of an optional record \a record, one
         * per first float, and an empty view otherwise.
         */
        static std::span<const std::uint32_t> presences(const ModelPassContext&, std::size_t record);
    };

    /// Whether a piecewise linear function is continuous, given by its
    /// breakpoints, or given by separate segments.
    /// \ingroup TaskModelModelFloatRecords
    enum class ModelFloatPiecewiseKind : unsigned char { Continuous, NonContinuous };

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
        std::uint32_t x() const noexcept;
        /// The function value float.
        std::uint32_t y() const noexcept;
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
        static std::span<const FloatVal> values(const ModelPassContext&, std::size_t record);
    };

    /**
     * The branches of a ModelFloatConditionalRecord: constants for Literal
     * and OptionalLiteral, floats otherwise. An Optional result and branch
     * have a presence.
     * \ingroup TaskModelModelFloatRecords
     */
    enum class ModelFloatConditionalKind : unsigned char { Literal, Variable, OptionalLiteral, OptionalVariable };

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
        std::uint32_t result() const noexcept;
        /// The Boolean presence of the result of the Optional kinds, zero
        /// otherwise.
        std::uint32_t result_presence() const noexcept;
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
        static std::span<const std::uint32_t> controls(const ModelPassContext&, std::size_t record);
        /**
         * Return the float branches of a Variable or OptionalVariable record
         * \a record, and an empty view otherwise.
         */
        static std::span<const std::uint32_t> branches(const ModelPassContext&, std::size_t record);
        /**
         * Return the constant branches of a Literal or OptionalLiteral record
         * \a record, and an empty view otherwise. An absent optional branch
         * reads as zero.
         */
        static std::span<const FloatVal> literals(const ModelPassContext&, std::size_t record);
        /**
         * Return the branch presences of an Optional record \a record, and an
         * empty view otherwise: the Boolean presences of OptionalVariable,
         * and 1 for a present and 0 for an absent branch of OptionalLiteral.
         */
        static std::span<const std::uint32_t> presences(const ModelPassContext&, std::size_t record);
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
        static std::span<const std::uint32_t> variables(const ModelPassContext&, std::size_t record);
        /**
         * Return the values of record \a record: the bias of each node, then
         * the weight of each edge.
         */
        static std::span<const FloatVal> values(const ModelPassContext&, std::size_t record);
        /**
         * Return the identifiers of record \a record: the node of each input
         * and of each output, the parent node of each edge, and the first
         * edge of each node.
         */
        static std::span<const int> ids(const ModelPassContext&, std::size_t record);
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
        std::uint32_t integer() const noexcept;
        /// The float variable.
        std::uint32_t floating() const noexcept;
    };

    /// Inspection of the integer-float channel records during a pass callback.
    /// \ingroup TaskModelModelFloatRecords
    class GECODE_MODEL_EXPORT ModelFloatChannel {
    public:
        /// The integer-float channel records of the callback's entry operations.
        static ModelPassRecords<ModelFloatChannelRecord> records(const ModelPassContext&);
    };

    /**
     * How a ModelFloatExpressionRecord uses its expressions: Materialize
     * makes result() equal to the left expression, Relation posts the left
     * expression relation() the right one, and Reify reifies that relation
     * by control() in mode().
     * \ingroup TaskModelModelFloatRecords
     */
    enum class ModelFloatExpressionUse : unsigned char { Materialize, Relation, Reify };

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
        /// The float result of Materialize, zero otherwise.
        std::uint32_t result() const noexcept;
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
