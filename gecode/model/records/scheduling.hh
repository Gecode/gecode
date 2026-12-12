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
#ifndef GECODE_MODEL_RECORDS_SCHEDULING_HH
#define GECODE_MODEL_RECORDS_SCHEDULING_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/record-kinds.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelIntRecords
    /// @{

    /// Accessor of one unary record over tasks with constant durations.
    class GECODE_MODEL_EXPORT ModelUnaryRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelUnaryRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The number of tasks.
        std::size_t size() const noexcept;
        /// Whether each task has a presence literal.
        bool optional() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the unary records during a pass callback.
    class GECODE_MODEL_EXPORT ModelUnary {
    public:
        /// The unary records of the callback's entry operations.
        static ModelPassRecords<ModelUnaryRecord> records(const ModelPassContext&);
        /// Return the start variables of record \a record, one per task.
        static ModelIntIndexes starts(const ModelPassContext&, ModelRecordIndex<ModelUnaryRecord> record);
        /// Return the durations of record \a record, one per task.
        static std::span<const int> durations(const ModelPassContext&, ModelRecordIndex<ModelUnaryRecord> record);
        /**
         * Return the presence literals of an optional record \a record, one
         * per task, and an empty view otherwise.
         */
        static ModelBoolIndexes presences(const ModelPassContext&, ModelRecordIndex<ModelUnaryRecord> record);
    };

    /**
     * Accessor of one cumulative scheduling record. Its arrays are read
     * through ModelCumulative.
     */
    class GECODE_MODEL_EXPORT ModelCumulativeRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelCumulativeRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The resource.
        ModelCumulativeKind kind() const noexcept;
        /// The number of tasks.
        std::size_t size() const noexcept;
        /// The number of machine capacities of the Cumulatives kinds.
        std::size_t capacity_count() const noexcept;
        /// Whether the tasks have end variables, as native overloads take.
        bool explicit_ends() const noexcept;
        /// Whether the tasks are native typed tasks.
        bool task_types() const noexcept;
        /// Whether a capacity bounds the usage from above (at most).
        bool upper() const noexcept;
        /// The capacity of a single resource, a variable or a constant; absent
        /// for the unary kinds and the Cumulatives kinds.
        std::optional<ModelIntOperand> capacity() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /**
     * Inspection of the cumulative scheduling records during a pass
     * callback.
     */
    class GECODE_MODEL_EXPORT ModelCumulative {
    public:
        /// The cumulative scheduling records of the callback's entry operations.
        static ModelPassRecords<ModelCumulativeRecord> records(const ModelPassContext&);
        /**
         * Return the integer variables of record \a record, each block in
         * task order.
         *
         * By default they are the starts, followed by whichever of the
         * durations, resources and machines are variables, in that order.
         * With explicit_ends() they are the starts, durations and ends,
         * followed for Cumulatives by the resources and machines. With
         * task_types() they are the flexible times.
         */
        static ModelIntIndexes variables(const ModelPassContext&, ModelRecordIndex<ModelCumulativeRecord> record);
        /**
         * Return the constants of record \a record, each block in task order.
         *
         * By default they are whichever of the durations, resources and
         * machines are constants, in that order, followed by the
         * capacity_count() capacities. With explicit_ends() they are the
         * resources of Cumulative and OptionalCumulative and the capacities
         * of Cumulatives. With task_types() they are the fixed times and the
         * TaskType values, followed for Cumulative and OptionalCumulative by
         * the resources.
         */
        static std::span<const int> values(const ModelPassContext&, ModelRecordIndex<ModelCumulativeRecord> record);
        /**
         * Return the presence literals of an Optional record \a record, one
         * per task, and an empty view otherwise.
         */
        static ModelBoolIndexes presences(const ModelPassContext&, ModelRecordIndex<ModelCumulativeRecord> record);
    };

    /// Accessor of one span or alternative record over optional tasks.
    class GECODE_MODEL_EXPORT ModelSpanRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelSpanRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelSpanKind kind() const noexcept;
        /// The number of child tasks.
        std::size_t size() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the span and alternative records during a pass callback.
    class GECODE_MODEL_EXPORT ModelSpan {
    public:
        /// The span and alternative records of the callback's entry operations.
        static ModelPassRecords<ModelSpanRecord> records(const ModelPassContext&);
        /**
         * Return the integer variables of record \a record: the master start
         * and duration, then the child starts, then the child durations.
         */
        static ModelIntIndexes variables(const ModelPassContext&, ModelRecordIndex<ModelSpanRecord> record);
        /**
         * Return the presence literals of record \a record: the master's,
         * then one per child.
         */
        static ModelBoolIndexes presences(const ModelPassContext&, ModelRecordIndex<ModelSpanRecord> record);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
