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
#ifndef GECODE_MODEL_RECORDS_DISTANCE_HH
#define GECODE_MODEL_RECORDS_DISTANCE_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelIntRecords
    /// @{

    /// The native distance constraint of a ModelDistanceRecord.
    enum class ModelDistanceOpcode : unsigned char { InterDistance, MinimumDistance };

    /**
     * Accessor of one canonical inter_distance or minimum_distance record.
     *
     * The positions are read through ModelDistance::variables, the metric of
     * MinimumDistance through ModelDistance::distance and its optional
     * row-major requirement matrix through ModelDistance::requirements.
     */
    class GECODE_MODEL_EXPORT ModelDistanceRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelDistanceRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The native distance constraint.
        ModelDistanceOpcode opcode() const noexcept;
        /**
         * The separation variable of InterDistance, or its constant cast to
         * std::uint32_t when constant_separation(), and the minimum-distance
         * variable z of MinimumDistance.
         */
        std::uint32_t operand() const noexcept;
        /// Whether the separation of InterDistance is a constant.
        bool constant_separation() const noexcept;
        /// Whether a MinimumDistance record has a requirement matrix.
        bool has_requirements() const noexcept;
        /// The propagator organization of MinimumDistance, MDP_DECOMPOSED for
        /// InterDistance.
        MinDistancePropKind organization() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /**
     * Inspection of the distance records and their payloads.
     *
     * requirements() is empty for a record without requirements. distance()
     * throws ModelOutOfRange for an InterDistance record, which has no
     * metric.
     */
    class GECODE_MODEL_EXPORT ModelDistance {
    public:
        /// The distance records of the callback's entry operations.
        static ModelPassRecords<ModelDistanceRecord> records(const ModelPassContext&);
        /// Return the integer positions of distance record \a record.
        static std::span<const std::uint32_t> variables(const ModelPassContext&, std::size_t record);
        /// Return the requirement matrix of distance record \a record.
        static std::span<const int> requirements(const ModelPassContext&, std::size_t record);
        /// Return the metric of distance record \a record.
        static const IntDistance& distance(const ModelPassContext&, std::size_t record);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
