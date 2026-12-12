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
#ifndef GECODE_MODEL_RECORDS_CHANNEL_HH
#define GECODE_MODEL_RECORDS_CHANNEL_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelIntRecords
    /// @{

    /**
     * The form of a ModelChannelRecord. Channel is native channel(b,x).
     * Bool2Int is FlatZinc bool2int: it may have constant operands, and
     * legalization turns it into a Channel or into a view of the Boolean.
     */
    enum class ModelChannelOpcode : unsigned char { Bool2Int, Channel };

    /**
     * Accessor of one record that makes an integer equal to a Boolean.
     *
     * An operand is a variable, or a constant that holds its value cast to
     * std::uint32_t when its constant predicate is true.
     */
    class GECODE_MODEL_EXPORT ModelChannelRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelChannelRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The form of the record.
        ModelChannelOpcode opcode() const noexcept;
        /// The Boolean operand.
        std::uint32_t boolean() const noexcept;
        /// The integer operand.
        std::uint32_t integer() const noexcept;
        /// Whether the Boolean operand is a constant.
        bool constant_boolean() const noexcept;
        /// Whether the integer operand is a constant.
        bool constant_integer() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /**
     * Inspection of the Boolean-integer channel records during a pass
     * callback.
     */
    class GECODE_MODEL_EXPORT ModelChannel {
    public:
        /// The Boolean-integer channel records of the callback's entry operations.
        static ModelPassRecords<ModelChannelRecord> records(const ModelPassContext&);
    };

    /**
     * The native channel of a ModelArrayChannelRecord. Integer is
     * channel(x,xoff,y,yoff) over two integer arrays, with zero offsets for
     * channel(x,y). Boolean is channel(x,y,offset) over a Boolean array x and
     * the integer y.
     */
    enum class ModelArrayChannelOpcode : unsigned char { Integer, Boolean };

    /**
     * Accessor of one array channel record. Its arrays are read through
     * ModelArrayChannel.
     */
    class GECODE_MODEL_EXPORT ModelArrayChannelRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelArrayChannelRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The native channel.
        ModelArrayChannelOpcode opcode() const noexcept;
        /// The offset of the first array; the offset of a Boolean channel.
        int first_offset() const noexcept;
        /// The offset of the second array, zero for a Boolean channel.
        int second_offset() const noexcept;
        /// The integer y of a Boolean channel, zero otherwise.
        std::uint32_t integer() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the array channel records during a pass callback.
    class GECODE_MODEL_EXPORT ModelArrayChannel {
    public:
        /// The array channel records of the callback's entry operations.
        static ModelPassRecords<ModelArrayChannelRecord> records(const ModelPassContext&);
        /**
         * Return the first array of record \a record: the integers x, or the
         * Booleans of a Boolean channel.
         */
        static std::span<const std::uint32_t> first(const ModelPassContext&, std::size_t record);
        /**
         * Return the second array of record \a record: the integers y, empty
         * for a Boolean channel.
         */
        static std::span<const std::uint32_t> second(const ModelPassContext&, std::size_t record);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
