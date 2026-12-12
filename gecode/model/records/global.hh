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
#ifndef GECODE_MODEL_RECORDS_GLOBAL_HH
#define GECODE_MODEL_RECORDS_GLOBAL_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelIntRecords
    /// @{

    /// Accessor of one term x+offset of a ModelDistinctRecord.
    class GECODE_MODEL_EXPORT ModelDistinctTerm {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        const void* _record;
        explicit ModelDistinctTerm(const void* record) noexcept : _record(record) {}

    public:
        /// The local index of the integer variable x.
        std::uint32_t variable() const noexcept;
        /// The constant added to x.
        int offset() const noexcept;
    };

    /**
     * Accessor of one canonical integer distinct record.
     *
     * The record requires its terms x+offset, read through
     * ModelDistinct::terms, to take pairwise different values. Its
     * variables are pairwise different.
     */
    class GECODE_MODEL_EXPORT ModelDistinctRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelDistinctRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the integer distinct records during a pass callback.
    class GECODE_MODEL_EXPORT ModelDistinct {
    public:
        /// The integer distinct records of the callback's entry operations.
        static ModelPassRecords<ModelDistinctRecord> records(const ModelPassContext&);
        /// Return the terms of distinct record \a record, in posting order.
        static ModelRecordView<ModelDistinctTerm> terms(const ModelPassContext&, std::size_t record);
    };

    /**
     * The constraint of a ModelIntGlobalRecord over its variables x.
     *
     * AllEqual and NotAllEqual relate all of x, NValue makes the number of
     * distinct values of x equal to the result, DistinctOptional makes the
     * present entries distinct, and DistinctExcept makes x distinct except
     * for the excepted values. SequenceInt and SequenceBool are native
     * sequence, Precede and PrecedeOptional native precede, SeqPrecedeChain
     * the MiniZinc seq_precede_chain, Circuit and Subcircuit native circuit
     * and subcircuit, and CircuitCost and CircuitCostArray native circuit
     * with a cost matrix, without and with edge cost variables. Path,
     * PathCost and PathCostArray are the corresponding native Hamiltonian
     * paths.
     */
    enum class ModelIntGlobalKind : unsigned char {
        AllEqual,
        NValue,
        DistinctOptional,
        DistinctExcept,
        SequenceInt,
        SequenceBool,
        Precede,
        PrecedeOptional,
        SeqPrecedeChain,
        Circuit,
        Subcircuit,
        CircuitCost,
        CircuitCostArray,
        Path,
        PathCost,
        PathCostArray,
        NotAllEqual
    };

    /**
     * Accessor of one integer global record. Its arrays are read through
     * ModelIntGlobal.
     */
    class GECODE_MODEL_EXPORT ModelIntGlobalRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelIntGlobalRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelIntGlobalKind kind() const noexcept;
        /**
         * The integer result: the number of values of NValue, or the total
         * cost of CircuitCost, CircuitCostArray, PathCost and PathCostArray;
         * zero otherwise.
         */
        std::uint32_t result() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the integer global records during a pass callback.
    class GECODE_MODEL_EXPORT ModelIntGlobal {
    public:
        /// The integer global records of the callback's entry operations.
        static ModelPassRecords<ModelIntGlobalRecord> records(const ModelPassContext&);
        /**
         * Return the variables x of record \a record: Booleans for
         * SequenceBool and integers otherwise. A circuit's x are successors.
         */
        static std::span<const std::uint32_t> variables(const ModelPassContext&, std::size_t record);
        /**
         * Return the edge cost variables of a CircuitCostArray or
         * PathCostArray record \a record, one per entry of x, and an empty
         * view otherwise.
         */
        static std::span<const std::uint32_t> edge_costs(const ModelPassContext&, std::size_t record);
        /**
         * Return the start and end variables of a path record \a record, in
         * that order, and an empty view otherwise.
         */
        static std::span<const std::uint32_t> path_ends(const ModelPassContext&, std::size_t record);
        /**
         * Return the presence literals of record \a record, one per entry of
         * x: those of DistinctOptional, PrecedeOptional, and of SequenceInt,
         * Circuit and Subcircuit over optional entries. The view is empty for
         * records without presences.
         */
        static std::span<const std::uint32_t> presences(const ModelPassContext&, std::size_t record);
        /**
         * Return the integer data of record \a record: the excepted values of
         * DistinctExcept, sorted without repeats; the window q, bounds l and u
         * and the counted values of SequenceInt and SequenceBool; the chain of
         * values of Precede and PrecedeOptional; the offset of Circuit,
         * Subcircuit and Path; and the offset followed by the row-major cost
         * matrix of CircuitCost, CircuitCostArray, PathCost and PathCostArray.
         * The view is empty for the other kinds.
         */
        static std::span<const int> values(const ModelPassContext&, std::size_t record);
    };

    /**
     * The constraint of a ModelCountGlobalRecord over its variables x.
     *
     * Count counts the entries of x equal to value(), Among those in a set
     * of values, and CountMatches the positions where x equals the
     * parallel values; each relates the count to result(). Gcc, GccBounds
     * and GccSets are global cardinality over cover values, with
     * cardinality variables, with low and up bounds, and with cardinality
     * sets.
     */
    enum class ModelCountGlobalKind : unsigned char { Count, Among, Gcc, GccBounds, GccSets, CountMatches };

    /**
     * Accessor of one counting or global cardinality record. Its arrays are
     * read through ModelCountGlobal.
     *
     * An operand is a variable, or a constant that holds its value cast to
     * std::uint32_t when its constant predicate is true.
     */
    class GECODE_MODEL_EXPORT ModelCountGlobalRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelCountGlobalRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelCountGlobalKind kind() const noexcept;
        /// The relation of the count to result() for Count, Among and
        /// CountMatches.
        IntRelType relation() const noexcept;
        /// The counted value of Count, zero for the other kinds.
        std::uint32_t value() const noexcept;
        /// Whether the counted value of Count is a constant.
        bool constant_value() const noexcept;
        /// The result of Count, Among and CountMatches, zero for the others.
        std::uint32_t result() const noexcept;
        /// Whether the result of Count, Among and CountMatches is a constant.
        bool constant_result() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
        /**
         * Whether a cardinality kind is closed: every entry of x takes one of
         * the cover values.
         */
        bool closed() const noexcept;
        /// Whether each entry of x has a presence literal.
        bool optional() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /**
     * Inspection of the counting and global cardinality records during a
     * pass callback.
     */
    class GECODE_MODEL_EXPORT ModelCountGlobal {
    public:
        /// The counting and global cardinality records of the callback's entry
        /// operations.
        static ModelPassRecords<ModelCountGlobalRecord> records(const ModelPassContext&);
        /// Return the integer variables x of record \a record.
        static std::span<const std::uint32_t> variables(const ModelPassContext&, std::size_t record);
        /// Return the presence literals of an optional record \a record, one
        /// per entry of x, and an empty view otherwise.
        static std::span<const std::uint32_t> presences(const ModelPassContext&, std::size_t record);
        /**
         * Return the values of record \a record: the counted values of Among,
         * the values parallel to x of CountMatches, the sorted cover values of
         * the cardinality kinds, and an empty view for Count.
         */
        static std::span<const int> values(const ModelPassContext&, std::size_t record);
        /// Return the cardinality variables of a Gcc record \a record, one per
        /// cover value, and an empty view otherwise.
        static std::span<const std::uint32_t> cardinalities(const ModelPassContext&, std::size_t record);
        /// Return the low and up bound of each cover value of a GccBounds
        /// record \a record, interleaved, and an empty view otherwise.
        static std::span<const int> bounds(const ModelPassContext&, std::size_t record);
        /// Return the cardinality set of each cover value of a GccSets record
        /// \a record, and an empty view otherwise.
        static std::span<const IntSet> sets(const ModelPassContext&, std::size_t record);
    };

    /**
     * The order constraint of a ModelOrderRecord over its first, second and
     * third arrays.
     *
     * LexLess, LexLessEqual, LexEqual and LexNotEqual relate the first and
     * the second array lexicographically. Increasing, Decreasing,
     * StrictIncreasing and StrictDecreasing order the first array. Sort
     * makes the second array the first in increasing order, with the
     * permutation as third array when it is not empty. ArgSort makes the
     * second array the permutation that sorts the first, shifted by the
     * offset, and SortBy makes the third array the second sorted by the keys
     * of the first. TaskOrder orders two tasks by a Boolean decision, as
     * native order does.
     */
    enum class ModelOrderOpcode : unsigned char {
        LexLess,
        LexLessEqual,
        Increasing,
        Decreasing,
        Sort,
        ArgSort,
        SortBy,
        TaskOrder,
        StrictIncreasing,
        StrictDecreasing,
        LexEqual,
        LexNotEqual
    };

    /// The variable type of the arrays of a ModelOrderRecord.
    enum class ModelOrderKind : unsigned char { Integer, Boolean, Set };

    /**
     * Accessor of one order record. Its arrays are read through ModelOrder
     * as local indexes of variables of kind(). Set records exist only when
     * set variables are enabled.
     */
    class GECODE_MODEL_EXPORT ModelOrderRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelOrderRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The order constraint.
        ModelOrderOpcode opcode() const noexcept;
        /// The variable type of the arrays.
        ModelOrderKind kind() const noexcept;
        /// The offset of ArgSort, or the duration of the first task of
        /// TaskOrder; zero otherwise.
        int offset() const noexcept;
        /// The duration of the second task of TaskOrder, zero otherwise.
        int second_duration() const noexcept;
        /// Whether each entry of the first array has a presence literal.
        bool optional() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the order records during a pass callback.
    class GECODE_MODEL_EXPORT ModelOrder {
    public:
        /// The order records of the callback's entry operations.
        static ModelPassRecords<ModelOrderRecord> records(const ModelPassContext&);
        /// Return the first array of record \a record; the two task starts of
        /// TaskOrder.
        static std::span<const std::uint32_t> first(const ModelPassContext&, std::size_t record);
        /// Return the second array of record \a record.
        static std::span<const std::uint32_t> second(const ModelPassContext&, std::size_t record);
        /// Return the third array of record \a record.
        static std::span<const std::uint32_t> third(const ModelPassContext&, std::size_t record);
        /**
         * Return the Boolean literals of record \a record: the presences of an
         * optional record, the decision of TaskOrder, and an empty view
         * otherwise.
         */
        static std::span<const std::uint32_t> presences(const ModelPassContext&, std::size_t record);
    };

    /**
     * Accessor of one static symmetry record, whose lex-leader constraints
     * symmetry legalization adds. A square record covers the seven
     * non-identity symmetries of its width x width matrix of variables, as
     * var_sqr_sym; otherwise each of its rows() permutations, read through
     * ModelSymmetry::permutations, maps the variables, as var_perm_sym.
     */
    class GECODE_MODEL_EXPORT ModelSymmetryRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelSymmetryRecord(const void* record) noexcept : _record(record) {}

    public:
        /// Whether the record covers the symmetries of a square matrix.
        bool square() const noexcept;
        /// The number of permutations, one for a square record.
        std::size_t rows() const noexcept;
        /// The number of variables of a permutation, or the matrix dimension.
        std::size_t width() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the static symmetry records during a pass callback.
    class GECODE_MODEL_EXPORT ModelSymmetry {
    public:
        /// The static symmetry records of the callback's entry operations.
        static ModelPassRecords<ModelSymmetryRecord> records(const ModelPassContext&);
        /// Return the integer variables of record \a record, row-major for a
        /// square record.
        static std::span<const std::uint32_t> variables(const ModelPassContext&, std::size_t record);
        /// Return the permutations of record \a record, row-major with
        /// width() entries per row, and an empty view for a square record.
        static std::span<const std::uint32_t> permutations(const ModelPassContext&, std::size_t record);
    };

    /**
     * The array update of a ModelArrayUpdateRecord, as MiniZinc array
     * update: Write sets one position, Writes several distinct positions,
     * and WritesSeq several positions in sequence, the last write winning.
     */
    enum class ModelArrayUpdateKind : unsigned char { Write, Writes, WritesSeq };

    /**
     * Accessor of one array update record: the output array is the input
     * array with each value written at its position, counted from offset().
     * Its arrays are read through ModelArrayUpdate.
     */
    class GECODE_MODEL_EXPORT ModelArrayUpdateRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelArrayUpdateRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The array update.
        ModelArrayUpdateKind kind() const noexcept;
        /// The number of the first position of the arrays.
        int offset() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the array update records during a pass callback.
    class GECODE_MODEL_EXPORT ModelArrayUpdate {
    public:
        /// The array update records of the callback's entry operations.
        static ModelPassRecords<ModelArrayUpdateRecord> records(const ModelPassContext&);
        /// Return the integer input array of record \a record.
        static std::span<const std::uint32_t> input(const ModelPassContext&, std::size_t record);
        /// Return the integer positions of record \a record.
        static std::span<const std::uint32_t> positions(const ModelPassContext&, std::size_t record);
        /// Return the integer values of record \a record, one per position.
        static std::span<const std::uint32_t> values(const ModelPassContext&, std::size_t record);
        /// Return the integer output array of record \a record.
        static std::span<const std::uint32_t> output(const ModelPassContext&, std::size_t record);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
