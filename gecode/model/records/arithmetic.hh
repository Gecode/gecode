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
#ifndef GECODE_MODEL_RECORDS_ARITHMETIC_HH
#define GECODE_MODEL_RECORDS_ARITHMETIC_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/record-kinds.hh>

namespace Gecode {

    /**
     * Accessor of one canonical integer arithmetic record.
     *
     * The record has model_int_arithmetic_arity(opcode()) operands; the last
     * one is the result. An operand is a variable or a constant.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelIntArithmeticRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelIntArithmeticRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The operation.
        ModelIntArithmeticOpcode opcode() const noexcept;
        /**
         * Return operand \a i.
         * \exception ModelOutOfRange if \a i is not below the arity.
         */
        ModelIntOperand operand(unsigned int i) const;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the integer arithmetic records.
    /// \ingroup TaskModelModelIntRecords
    class GECODE_MODEL_EXPORT ModelIntArithmetic {
    public:
        /// The integer arithmetic records of the callback's entry operations.
        static ModelPassRecords<ModelIntArithmeticRecord> records(const ModelPassContext&);
    };

    /**
     * Accessor of one canonical gcd, divides, product, product_mod or divmod
     * record.
     *
     * The factors, read through ModelIntFactor::factors, are x0 and x1 for
     * Gcd, divisor and dividend for Divides, every factor, possibly none, for
     * Product and ProductMod, and x0, x1, x2 and x3 for DivMod.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelIntFactorRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelIntFactorRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelIntFactorOpcode opcode() const noexcept;
        /// The result variable, absent for Divides and DivMod.
        std::optional<ModelIntIndex> result() const noexcept;
        /// The modulus of ProductMod, a variable or a positive constant.
        std::optional<ModelIntOperand> modulus() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the integer factor records and their factors.
    /// \ingroup TaskModelModelIntRecords
    class GECODE_MODEL_EXPORT ModelIntFactor {
    public:
        /// The integer factor records of the callback's entry operations.
        static ModelPassRecords<ModelIntFactorRecord> records(const ModelPassContext&);
        /// The factors of a record.
        static ModelIntIndexes factors(const ModelPassContext&, ModelRecordIndex<ModelIntFactorRecord>);
    };

    /**
     * Accessor of one canonical minimum, maximum, arg-extremum or arg-value
     * record.
     *
     * The variables and presences are read through ModelExtrema.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelExtremaRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelExtremaRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelExtremaOpcode opcode() const noexcept;
        /// The variable type.
        ModelExtremaKind kind() const noexcept;
        /// The result variable of kind(), absent for an arg-extremum.
        std::optional<ModelVariableIndex> result() const noexcept;
        /// The selector variable of an arg-extremum or arg-value.
        std::optional<ModelIntIndex> selector() const noexcept;
        /// The selector offset of an arg-extremum.
        std::optional<int> offset() const noexcept;
        /// Whether each variable has a presence literal.
        bool optional() const noexcept;
        /// Whether an arg-extremum selects the first of several extremal
        /// positions.
        bool tiebreak() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the extrema records.
    /// \ingroup TaskModelModelIntRecords
    class GECODE_MODEL_EXPORT ModelExtrema {
    public:
        /// The extrema records of the callback's entry operations.
        static ModelPassRecords<ModelExtremaRecord> records(const ModelPassContext&);
        /// The variables of a record, of kind().
        static ModelIndexes<ModelVariableIndex> variables(const ModelPassContext&,
                                                          ModelRecordIndex<ModelExtremaRecord>);
        /// The presence literals of a record, empty unless it is optional().
        static ModelBoolIndexes presences(const ModelPassContext&, ModelRecordIndex<ModelExtremaRecord>);
    };

    /**
     * Accessor of one if-then-else record: result() equals yes() when the
     * Boolean condition() holds and no() otherwise. The three branch
     * operands are integer variables, or Boolean variables when boolean().
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelIteRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelIteRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The Boolean condition variable.
        ModelBoolIndex condition() const noexcept;
        /// The variable that result() equals when condition() holds.
        ModelVariableIndex yes() const noexcept;
        /// The variable that result() equals otherwise.
        ModelVariableIndex no() const noexcept;
        /// The result variable.
        ModelVariableIndex result() const noexcept;
        /// Whether yes(), no() and result() are Boolean variables.
        bool boolean() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the if-then-else records during a pass callback.
    /// \ingroup TaskModelModelIntRecords
    class GECODE_MODEL_EXPORT ModelIte {
    public:
        /// The if-then-else records of the callback's entry operations.
        static ModelPassRecords<ModelIteRecord> records(const ModelPassContext&);
    };
} // namespace Gecode

#endif

// STATISTICS: model-any
