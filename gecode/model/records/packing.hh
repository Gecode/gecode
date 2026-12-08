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
#ifndef GECODE_MODEL_RECORDS_PACKING_HH
#define GECODE_MODEL_RECORDS_PACKING_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelIntRecords
    /// @{

    /**
     * The constraint of a ModelPackingRecord.
     *
     * BinPackingLoad is bin_packing with loads, and OptionalBinPackingLoad
     * its form over present items. Knapsack is knapsack. RectangleStrict is
     * no_overlap and RectangleNonstrict diffn_nonstrict. Multidimensional is
     * the multidimensional bin_packing.
     */
    enum class ModelPackingKind : unsigned char {
        BinPackingLoad,
        OptionalBinPackingLoad,
        Knapsack,
        RectangleStrict,
        RectangleNonstrict,
        Multidimensional
    };

    /**
     * Accessor of one packing record. Its arrays are read through
     * ModelPacking.
     */
    class GECODE_MODEL_EXPORT ModelPackingRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelPackingRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The constraint.
        ModelPackingKind kind() const noexcept;
        /// The number of loads of bin packing, of items of Knapsack and of
        /// rectangles.
        std::size_t first_count() const noexcept;
        /// The number of items of bin packing, zero for the other kinds.
        std::size_t second_count() const noexcept;
        /// The number of the first bin of bin packing, the dimension count of
        /// Multidimensional, and zero for the other kinds.
        int offset() const noexcept;
        /// Whether the rectangle sizes are constants.
        bool fixed_sizes() const noexcept;
        /// Whether each rectangle has a presence literal.
        bool optional() const noexcept;
        /// Whether the rectangles have end variables.
        bool explicit_ends() const noexcept;
        /// Whether a rectangle is present exactly when its sizes are positive.
        bool size_derived_presence() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the packing records during a pass callback.
    class GECODE_MODEL_EXPORT ModelPacking {
    public:
        /// The packing records of the callback's entry operations.
        static ModelPassRecords<ModelPackingRecord> records(const ModelPassContext&);
        /**
         * Return the integer variables of record \a record.
         *
         * Bin packing has the first_count() loads followed by the
         * second_count() item bins; for Multidimensional, the loads are
         * bin-major over the offset() dimensions. Knapsack has the counts
         * followed by the total weight and the total profit. Rectangles have
         * the x and y coordinates, then the widths and heights unless
         * fixed_sizes(), then the x and y ends when explicit_ends(), each
         * block with one entry per rectangle.
         */
        static std::span<const std::uint32_t> variables(const ModelPassContext&, std::size_t record);
        /**
         * Return the constants of record \a record: the item weights of
         * BinPackingLoad and OptionalBinPackingLoad; the item-major sizes
         * followed by the capacities of Multidimensional; the weights
         * followed by the profits of Knapsack; and the widths followed by
         * the heights of rectangles with fixed_sizes(). The view is empty
         * otherwise.
         */
        static std::span<const int> values(const ModelPassContext&, std::size_t record);
        /**
         * Return the presence literals of record \a record: one per item of
         * OptionalBinPackingLoad and one per rectangle when optional(). The
         * view is empty otherwise.
         */
        static std::span<const std::uint32_t> presences(const ModelPassContext&, std::size_t record);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
