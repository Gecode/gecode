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
#ifndef GECODE_MODEL_RECORDS_CUSTOM_HH
#define GECODE_MODEL_RECORDS_CUSTOM_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/record-kinds.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelPasses
    /// @{

    /// Accessor of one custom propagator or brancher, by the counts of its
    /// declared dependencies.
    class GECODE_MODEL_EXPORT ModelCustomRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelCustomRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The number of declared integer dependencies.
        std::size_t int_count() const noexcept;
        /// The number of declared Boolean dependencies.
        std::size_t bool_count() const noexcept;
#ifdef GECODE_HAS_SET_VARS
        /// The number of declared set dependencies.
        std::size_t set_count() const noexcept;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        /// The number of declared float dependencies.
        std::size_t float_count() const noexcept;
#endif
    };

    /// Accessor of one AFC, action or CHB object declaration.
    class GECODE_MODEL_EXPORT ModelBranchObjectRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelBranchObjectRecord(const void* record) noexcept : _record(record) {}

    public:
        /// Whether the object is over Boolean rather than integer variables.
        bool boolean() const noexcept;
        /// The number of variables.
        std::size_t size() const noexcept;
        /// The decay of an AFC or action object.
        std::optional<double> decay() const noexcept;
    };

    /// Accessor of one trace declaration.
    class GECODE_MODEL_EXPORT ModelTraceRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelTraceRecord(const void* record) noexcept : _record(record) {}

    public:
        /// Whether it traces propagation, commits and posting, not variables.
        bool general() const noexcept;
        /// The number of traced variables.
        std::size_t size() const noexcept;
        /// The traced events, as passed to trace().
        int events() const noexcept;
    };

    /**
     * Inspection of the custom actors, branching objects and traces during a
     * pass callback.
     *
     * Their tokens cannot be erased or replaced.
     * ModelPassContext::for_each_operand reads their declared dependencies
     * as pass-local indexes, like the operands of the other views.
     */
    class GECODE_MODEL_EXPORT ModelCustom {
    public:
        /// The custom propagators.
        static ModelPassRecords<ModelCustomRecord> records(const ModelPassContext&);
        /// The custom branchers.
        static ModelPassRecords<ModelCustomRecord> brancher_records(const ModelPassContext&);
        /// The AFC, action and CHB object declarations.
        static ModelPassRecords<ModelBranchObjectRecord> branch_object_records(const ModelPassContext&);
        /// The trace declarations.
        static ModelPassRecords<ModelTraceRecord> trace_records(const ModelPassContext&);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
