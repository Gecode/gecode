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
#ifndef GECODE_MODEL_RECORDS_LINEAR_HH
#define GECODE_MODEL_RECORDS_LINEAR_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/record-kinds.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelIntRecords
    /// @{

    /// Accessor of one term coefficient*variable of an integer linear.
    class GECODE_MODEL_EXPORT ModelIntTerm {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        const void* _record;
        explicit ModelIntTerm(const void* record) noexcept : _record(record) {}

    public:
        /// The local index of the integer variable.
        ModelIntIndex variable() const noexcept;
        /// The coefficient.
        int coefficient() const noexcept;
    };

    /// Accessor of one integer linear record: the sum of its terms related
    /// to right().
    class GECODE_MODEL_EXPORT ModelIntLinearRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelIntLinearRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The relation between the sum and the right-hand side.
        IntRelType relation() const noexcept;
        /// The constant right-hand side.
        int right() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the unreified integer linear records.
    class GECODE_MODEL_EXPORT ModelIntLinear {
    public:
        /// The integer linear records of the callback's entry operations.
        static ModelPassRecords<ModelIntLinearRecord> records(const ModelPassContext&);
        /// Return the terms of integer linear record \a record, in posting order.
        static ModelRecordView<ModelIntTerm> terms(const ModelPassContext&,
                                                   ModelRecordIndex<ModelIntLinearRecord> record);
    };

    /// Accessor of the reification of one reified integer linear record.
    class GECODE_MODEL_EXPORT ModelReifiedLinearRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelReifiedLinearRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The reification.
        ModelReification reification() const noexcept;
    };

    /// Inspection of the reified integer linear records.
    class GECODE_MODEL_EXPORT ModelReifiedLinear {
    public:
        /// The reified integer linear records of the callback's entry operations.
        static ModelPassRecords<ModelReifiedLinearRecord> records(const ModelPassContext&);
        /// Return the linear that reified record \a record reifies.
        static ModelIntLinearRecord linear(const ModelPassContext&, ModelRecordIndex<ModelReifiedLinearRecord> record);
        /// Return the terms of the linear of reified record \a record.
        static ModelRecordView<ModelIntTerm> terms(const ModelPassContext&,
                                                   ModelRecordIndex<ModelReifiedLinearRecord> record);
    };

    /// Accessor of one term coefficient*variable of a Boolean linear.
    class GECODE_MODEL_EXPORT ModelBoolTerm {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        const void* _record;
        explicit ModelBoolTerm(const void* record) noexcept : _record(record) {}

    public:
        /// The local index of the Boolean variable.
        ModelBoolIndex variable() const noexcept;
        /// The coefficient.
        int coefficient() const noexcept;
    };

    /**
     * Accessor of one Boolean linear record: the sum of its terms, read
     * through ModelBoolLinear::terms, related to right().
     */
    class GECODE_MODEL_EXPORT ModelBoolLinearRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelBoolLinearRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The relation between the sum and the right-hand side.
        IntRelType relation() const noexcept;
        /// The right-hand side, an integer variable or a constant.
        ModelIntOperand right() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the Boolean linear records during a pass callback.
    class GECODE_MODEL_EXPORT ModelBoolLinear {
    public:
        /// The Boolean linear records of the callback's entry operations.
        static ModelPassRecords<ModelBoolLinearRecord> records(const ModelPassContext&);
        /**
         * Return the terms of Boolean linear record \a record, in posting
         * order.
         */
        static ModelRecordView<ModelBoolTerm> terms(const ModelPassContext&,
                                                    ModelRecordIndex<ModelBoolLinearRecord> record);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
