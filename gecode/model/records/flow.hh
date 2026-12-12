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
#ifndef GECODE_MODEL_RECORDS_FLOW_HH
#define GECODE_MODEL_RECORDS_FLOW_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/record-kinds.hh>

namespace Gecode {

    /**
     * Accessor of one canonical network_flow or network_flow_cost record.
     *
     * The arcs, balances, weights and cost are read through ModelFlow.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelFlowRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelFlowRecord(const void* record) noexcept : _record(record) {}

    public:
        /// Whether the arcs have weights and the record has a cost variable.
        bool weighted() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /**
     * Inspection of the network flow records.
     *
     * Arc i runs from from()[i] to to()[i] and carries the flow variable
     * variables()[i]; nodes are numbered from 1, and balances()[k] is the
     * balance of node k + 1. An accessor throws ModelInvalidArgument unless
     * an entry operation uses the record.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelFlow {
    public:
        /// The network flow records used by the callback's entry operations.
        static ModelPassRecords<ModelFlowRecord> records(const ModelPassContext&);
        /// The arc sources of a record.
        static std::span<const int> from(const ModelPassContext&, ModelRecordIndex<ModelFlowRecord>);
        /// The arc targets of a record.
        static std::span<const int> to(const ModelPassContext&, ModelRecordIndex<ModelFlowRecord>);
        /// The flow variables of a record, one per arc.
        static ModelIntIndexes variables(const ModelPassContext&, ModelRecordIndex<ModelFlowRecord>);
        /// The node balances of a record.
        static std::span<const int> balances(const ModelPassContext&, ModelRecordIndex<ModelFlowRecord>);
        /// The arc weights of a record, empty unless it is weighted().
        static std::span<const int> weights(const ModelPassContext&, ModelRecordIndex<ModelFlowRecord>);
        /**
         * The cost variable of a record.
         * \exception ModelInvalidState unless the record is weighted().
         */
        static ModelIntIndex cost(const ModelPassContext&, ModelRecordIndex<ModelFlowRecord>);
    };

} // namespace Gecode
#endif

// STATISTICS: model-any
