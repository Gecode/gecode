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
#ifndef GECODE_MODEL_RECORDS_ELEMENT_HH
#define GECODE_MODEL_RECORDS_ELEMENT_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

namespace Gecode {

    /**
     * Typed payload stored by an element operation. Boolean payloads have
     * a Boolean result and integer payloads an integer result.
     * \ingroup TaskModelModelIntRecords
     */
    enum class ModelElementPayloadKind : unsigned char {
        ConstantInt,  ///< Integer constants
        ConstantBool, ///< Boolean constants
        IntVariables, ///< Integer variables
        BoolVariables ///< Boolean variables
    };

    /**
     * Accessor of one canonical one-dimensional element record.
     *
     * The result is entry selector() + offset() of the payload, which is read
     * through ModelElement::constants or ModelElement::variables, as
     * payload_kind() selects.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelElementRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelElementRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The kind of payload.
        ModelElementPayloadKind payload_kind() const noexcept;
        /// The selector variable.
        std::uint32_t selector() const noexcept;
        /// The result variable, or the result value cast to std::uint32_t when
        /// constant_result().
        std::uint32_t result() const noexcept;
        /// The selector offset.
        int offset() const noexcept;
        /// Whether the result is a constant rather than a variable.
        bool constant_result() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /**
     * Accessor of one canonical two-dimensional element record.
     *
     * The result is the payload entry at column column() + column_offset()
     * and row row() + row_offset() of the row-major width() by height()
     * payload, which is read through ModelElement::constants2d or
     * ModelElement::variables2d.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelElement2DRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelElement2DRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The kind of payload.
        ModelElementPayloadKind payload_kind() const noexcept;
        /// The column selector variable.
        std::uint32_t column() const noexcept;
        /// The row selector variable.
        std::uint32_t row() const noexcept;
        /// The result variable.
        std::uint32_t result() const noexcept;
        /// The column selector offset.
        int column_offset() const noexcept;
        /// The number of columns.
        std::uint32_t width() const noexcept;
        /// The row selector offset.
        int row_offset() const noexcept;
        /// The number of rows.
        std::uint32_t height() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Opt-in typed inspection of canonical element operations.
    /// \ingroup TaskModelModelIntRecords
    class GECODE_MODEL_EXPORT ModelElement {
    public:
        /// The one-dimensional element records of the callback's entry operations.
        static ModelPassRecords<ModelElementRecord> records(const ModelPassContext&);
        /// The two-dimensional element records of the callback's entry operations.
        static ModelPassRecords<ModelElement2DRecord> records2d(const ModelPassContext&);
        /**
         * The constant payload of one-dimensional record \a record.
         * \exception ModelInvalidArgument if the payload holds variables.
         */
        static std::span<const int> constants(const ModelPassContext&, std::size_t record);
        /**
         * The constant payload of two-dimensional record \a record.
         * \exception ModelInvalidArgument if the payload holds variables.
         */
        static std::span<const int> constants2d(const ModelPassContext&, std::size_t record);
        /**
         * The variable payload of one-dimensional record \a record.
         * \exception ModelInvalidArgument if the payload holds constants.
         */
        static std::span<const std::uint32_t> variables(const ModelPassContext&, std::size_t record);
        /**
         * The variable payload of two-dimensional record \a record.
         * \exception ModelInvalidArgument if the payload holds constants.
         */
        static std::span<const std::uint32_t> variables2d(const ModelPassContext&, std::size_t record);
    };

} // namespace Gecode

#endif

// STATISTICS: model-any
