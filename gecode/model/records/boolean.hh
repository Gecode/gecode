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
#ifndef GECODE_MODEL_RECORDS_BOOLEAN_HH
#define GECODE_MODEL_RECORDS_BOOLEAN_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/record-kinds.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelIntRecords
    /// @{

    /**
     * Accessor of one Boolean relation record: left() relation() right(),
     * possibly reified.
     *
     * Each operand is a Boolean variable or constant.
     */
    class GECODE_MODEL_EXPORT ModelBoolRelationRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelBoolRelationRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The relation between the left and the right operand.
        IntRelType relation() const noexcept;
        /// The left operand.
        ModelBoolOperand left() const noexcept;
        /// The right operand.
        ModelBoolOperand right() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the Boolean relation records during a pass callback.
    class GECODE_MODEL_EXPORT ModelBoolRelation {
    public:
        /// The Boolean relation records of the callback's entry operations.
        static ModelPassRecords<ModelBoolRelationRecord> records(const ModelPassContext&);
    };

    /**
     * Accessor of one binary Boolean connective record.
     *
     * Each operand is a Boolean variable or constant.
     */
    class GECODE_MODEL_EXPORT ModelBoolConnectiveRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelBoolConnectiveRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The connective.
        ModelBoolConnectiveOpcode opcode() const noexcept;
        /// The left operand x.
        ModelBoolOperand left() const noexcept;
        /// The right operand y, absent for Not.
        std::optional<ModelBoolOperand> right() const noexcept;
        /// The result r.
        ModelBoolOperand result() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the Boolean connective records during a pass callback.
    class GECODE_MODEL_EXPORT ModelBoolConnective {
    public:
        /// The Boolean connective records of the callback's entry operations.
        static ModelPassRecords<ModelBoolConnectiveRecord> records(const ModelPassContext&);
    };

    /**
     * Accessor of one Boolean array aggregate record. The variables are read
     * through ModelBoolAggregate::variables.
     */
    class GECODE_MODEL_EXPORT ModelBoolAggregateRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelBoolAggregateRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The aggregate.
        ModelBoolAggregateOpcode opcode() const noexcept;
        /// The result variable or constant.
        ModelBoolOperand result() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the Boolean aggregate records during a pass callback.
    class GECODE_MODEL_EXPORT ModelBoolAggregate {
    public:
        /// The Boolean aggregate records of the callback's entry operations.
        static ModelPassRecords<ModelBoolAggregateRecord> records(const ModelPassContext&);
        /// Return the Boolean variables of aggregate record \a record.
        static ModelBoolIndexes variables(const ModelPassContext&, ModelRecordIndex<ModelBoolAggregateRecord> record);
    };

    /**
     * Accessor of one native clause record: operation() over the positive
     * variables and the negations of the negative variables equals
     * result(), as native clause.
     */
    class GECODE_MODEL_EXPORT ModelClauseRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelClauseRecord(const void* record) noexcept : _record(record) {}

    public:
        /// BOT_AND or BOT_OR.
        BoolOpType operation() const noexcept;
        /// The Boolean control or the constant that the clause equals.
        ModelBoolOperand result() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Accessor of one term of a raw clause.
    class GECODE_MODEL_EXPORT ModelClauseTerm {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        const void* _record;
        explicit ModelClauseTerm(const void* record) noexcept : _record(record) {}

    public:
        /// The Boolean variable or constant.
        ModelBoolOperand value() const noexcept;
    };

    /**
     * Accessor of one raw clause record, the FlatZinc bool_clause form that
     * Boolean legalization turns into native clauses. Its disjunction is
     * over the positive terms and the negations of the negative terms, read
     * through ModelClause::raw_positives and ModelClause::raw_negatives.
     */
    class GECODE_MODEL_EXPORT ModelRawClauseRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelRawClauseRecord(const void* record) noexcept : _record(record) {}

    public:
        /// How the clause holds.
        ModelRawClauseOpcode opcode() const noexcept;
        /// The Boolean control of Reif and Imp, absent for Direct.
        std::optional<ModelBoolOperand> control() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the native and raw clause records during a pass callback.
    class GECODE_MODEL_EXPORT ModelClause {
    public:
        /// The native clause records of the callback's entry operations.
        static ModelPassRecords<ModelClauseRecord> records(const ModelPassContext&);
        /// Return the positive Boolean variables of clause record \a record.
        static ModelBoolIndexes positives(const ModelPassContext&, ModelRecordIndex<ModelClauseRecord> record);
        /// Return the negative Boolean variables of clause record \a record.
        static ModelBoolIndexes negatives(const ModelPassContext&, ModelRecordIndex<ModelClauseRecord> record);
        /// The raw clause records of the callback's entry operations.
        static ModelPassRecords<ModelRawClauseRecord> raw_records(const ModelPassContext&);
        /// Return the positive terms of raw clause record \a record.
        static ModelRecordView<ModelClauseTerm> raw_positives(const ModelPassContext&,
                                                              ModelRecordIndex<ModelRawClauseRecord> record);
        /// Return the negative terms of raw clause record \a record.
        static ModelRecordView<ModelClauseTerm> raw_negatives(const ModelPassContext&,
                                                              ModelRecordIndex<ModelRawClauseRecord> record);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
