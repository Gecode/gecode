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
#ifndef GECODE_MODEL_RECORDS_TABLE_HH
#define GECODE_MODEL_RECORDS_TABLE_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

namespace Gecode {

    /// The constraint family of a table, member or domain record.
    /// \ingroup TaskModelModelIntRecords
    enum class ModelTableKind : unsigned char {
        IntegerTable,  ///< Extensional constraint on integer variables
        BooleanTable,  ///< Extensional constraint on Boolean variables
        IntegerMember, ///< Member on integer variables
        BooleanMember, ///< Member on Boolean variables
        IntegerDomain  ///< Domain constraint on integer variables
    };

    /**
     * Accessor of one canonical table, member or domain record.
     *
     * The variables, presences and tuples are read through ModelTable.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelTableRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelTableRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint family.
        ModelTableKind kind() const noexcept;
        /// The value variable of a member record, zero otherwise.
        std::uint32_t value() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
        /// Whether each variable has a presence literal.
        bool optional() const noexcept;
    };

    /**
     * Inspection of the table, member and domain records.
     *
     * A table record stores its tuples row-major, one entry per variable. A
     * domain record stores the ranges of its set as minimum and maximum
     * pairs, and a member record stores no tuples.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelTable {
    public:
        /// The table, member and domain records of the callback's entry operations.
        static ModelPassRecords<ModelTableRecord> records(const ModelPassContext&);
        /// The variables of a record.
        static std::span<const std::uint32_t> variables(const ModelPassContext&, std::size_t);
        /// The presence literals of a record, empty unless it is optional().
        static std::span<const std::uint32_t> presences(const ModelPassContext&, std::size_t);
        /// The tuples or domain ranges of a record.
        static std::span<const int> tuples(const ModelPassContext&, std::size_t);
    };

} // namespace Gecode
#endif

// STATISTICS: model-any
