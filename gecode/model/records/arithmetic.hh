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
#ifndef GECODE_MODEL_RECORDS_ARITHMETIC_HH
#define GECODE_MODEL_RECORDS_ARITHMETIC_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

namespace Gecode {
    /**
     * The operation of a ModelIntArithmeticRecord, over its operands x0, x1
     * and, for three operands, x2.
     * \ingroup TaskModelModelIntRecords
     */
    enum class ModelIntArithmeticOpcode : unsigned char {
        IntAbs,    ///< |x0| = x1
        IntPlus,   ///< x0 + x1 = x2
        IntMinus,  ///< x0 - x1 = x2
        IntTimes,  ///< x0 * x1 = x2
        IntDiv,    ///< x0 div x1 = x2
        IntMod,    ///< x0 mod x1 = x2
        IntNegate, ///< -x0 = x1
        IntPow,    ///< x0 to the power of the constant x1 is x2
        IntNRoot,  ///< The constant x1-th root of x0, rounded down, is x2
        IntSqr,    ///< x0 * x0 = x1
        IntSqrt    ///< The square root of x0, rounded down, is x1
    };

    /// The number of operands, including the result, of \a opcode.
    /// \ingroup TaskModelModelIntRecords
    inline unsigned int
    model_int_arithmetic_arity(ModelIntArithmeticOpcode opcode) noexcept {
        return opcode == ModelIntArithmeticOpcode::IntAbs || opcode == ModelIntArithmeticOpcode::IntNegate ||
                       opcode == ModelIntArithmeticOpcode::IntSqr || opcode == ModelIntArithmeticOpcode::IntSqrt
                   ? 2
                   : 3;
    }

    /**
     * Accessor of one canonical integer arithmetic record.
     *
     * The record has model_int_arithmetic_arity(opcode()) operands; the last
     * one is the result. An operand is a variable, or a constant that holds
     * its value cast to std::uint32_t.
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
        std::uint32_t operand(unsigned int i) const;
        /**
         * Whether operand \a i is a constant rather than a variable.
         * \exception ModelOutOfRange if \a i is not below the arity.
         */
        bool constant(unsigned int i) const;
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

    /// The native integer factor constraint of a ModelIntFactorRecord.
    /// \ingroup TaskModelModelIntRecords
    enum class ModelIntFactorOpcode : unsigned char {
        Gcd,        ///< gcd()
        Divides,    ///< divides()
        Product,    ///< product()
        ProductMod, ///< product_mod()
        DivMod      ///< divmod()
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
        /// The result variable, zero for Divides and DivMod.
        std::uint32_t result() const noexcept;
        /**
         * The modulus variable of ProductMod, or its positive constant when
         * constant_modulus(), and zero otherwise.
         */
        std::uint32_t modulus() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
        /// Whether the modulus is a constant rather than a variable.
        bool constant_modulus() const noexcept;
    };

    /// Inspection of the integer factor records and their factors.
    /// \ingroup TaskModelModelIntRecords
    class GECODE_MODEL_EXPORT ModelIntFactor {
    public:
        /// The integer factor records of the callback's entry operations.
        static ModelPassRecords<ModelIntFactorRecord> records(const ModelPassContext&);
        /// The factors of a record.
        static std::span<const std::uint32_t> factors(const ModelPassContext&, std::size_t);
    };

    /// The constraint of a ModelExtremaRecord.
    /// \ingroup TaskModelModelIntRecords
    enum class ModelExtremaOpcode : unsigned char {
        Minimum,    ///< min()
        Maximum,    ///< max()
        ArgMinimum, ///< argmin()
        ArgMaximum, ///< argmax()
        ArgValue    ///< argval()
    };

    /// The variable type of a ModelExtremaRecord.
    /// \ingroup TaskModelModelIntRecords
    enum class ModelExtremaKind : unsigned char {
        Integer, ///< Integer variables
        Boolean  ///< Boolean variables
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
        /// The result variable of a minimum or maximum, otherwise zero.
        std::uint32_t result() const noexcept;
        /// The selector variable of an arg-extremum, otherwise zero.
        std::uint32_t selector() const noexcept;
        /// The selector offset of an arg-extremum.
        int offset() const noexcept;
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
        /// The variables of a record.
        static std::span<const std::uint32_t> variables(const ModelPassContext&, std::size_t);
        /// The presence literals of a record, empty unless it is optional().
        static std::span<const std::uint32_t> presences(const ModelPassContext&, std::size_t);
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
        std::uint32_t condition() const noexcept;
        /// The variable that result() equals when condition() holds.
        std::uint32_t yes() const noexcept;
        /// The variable that result() equals otherwise.
        std::uint32_t no() const noexcept;
        /// The result variable.
        std::uint32_t result() const noexcept;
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
