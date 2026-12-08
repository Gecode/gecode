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
#include <gecode/model.hh>
#include <gecode/model/store.hpp>
#include <gecode/model/model-internal.hpp>

#include <cassert>
#include <limits>

namespace Gecode::ModelDetail {

    namespace {

        /// Whether table record \a r posts tuple rows.
        bool
        has_tuple_rows(const TableRecord& r) noexcept {
            return r.kind == ModelTableKind::IntegerTable || r.kind == ModelTableKind::BooleanTable;
        }

        /// Return which of the \a count records an operation of \a kind in
        /// \a s posts.
        BitPool
        posted_records(const Store& s, OperationKind kind, std::size_t count) {
            BitPool posted(count, false);
            for (const Operation& operation : s.operations)
                if (operation.kind == kind) {
                    assert(operation.index < count);
                    posted.set(operation.index, true);
                }
            return posted;
        }

        /// Return the payload of \a entry in \a payloads, adding it unless
        /// \a numbers holds its cache number.
        template <class Payload>
        std::uint32_t
        local_payload(SequenceSet<std::uint32_t>& numbers, Pool<Payload>& payloads,
                      const PayloadCache::Entry<Payload>& entry) {
            const auto [payload, added] = numbers.insert({entry.number});
            if (added)
                payloads.push_back(entry.payload);
            return payload;
        }

        /// Take the tuple sets of the tables that operations of \a s post
        /// from \a cache.
        void
        prepare_tables(const Store& s, PayloadCache& cache, LoweringPayloads& payloads) {
            const LookupModule& lookups = *s.lookups;
            const auto& tables = lookups.tables;
            payloads.table_payloads.assign(tables.size(), LoweringPayloads::no_payload);
            const BitPool posted = posted_records(s, OperationKind::Table, tables.size());
            SequenceSet<std::uint32_t> numbers;
            for (std::uint32_t i = 0; i < tables.size(); i++)
                if (posted[i] && has_tuple_rows(tables[i]))
                    payloads.table_payloads[i] =
                        local_payload(numbers, payloads.tuple_sets, cache.tuple_set(lookups, tables[i]));
        }

        /// Take the DFAs of the automata that operations of \a s post from
        /// \a cache.
        void
        prepare_automata(const Store& s, PayloadCache& cache, LoweringPayloads& payloads) {
            const AutomatonStore& automata = *s.automata;
            const auto& records = automata.records;
            payloads.automaton_payloads.assign(records.size(), LoweringPayloads::no_payload);
            const BitPool posted = posted_records(s, OperationKind::Extensional, records.size());
            SequenceSet<std::uint32_t> numbers;
            for (std::uint32_t i = 0; i < records.size(); i++)
                if (posted[i])
                    payloads.automaton_payloads[i] =
                        local_payload(numbers, payloads.automata, cache.dfa(automata, records[i]));
        }

        /// Set \a indexes to the array of each record of \a records with a
        /// constant payload that an operation of \a kind in \a s posts.
        template <class Records>
        void
        prepare_element_records(const Store& s, OperationKind kind, const Records& records, PayloadCache& cache,
                                SequenceSet<std::uint32_t>& numbers, LoweringPayloads& payloads,
                                Pool<std::uint32_t>& indexes) {
            indexes.assign(records.size(), LoweringPayloads::no_payload);
            const BitPool posted = posted_records(s, kind, records.size());
            for (std::uint32_t i = 0; i < records.size(); i++) {
                const auto& r = records[i];
                // Validation rejects payloads beyond the native argument limit.
                if (!posted[i] ||
                    (r.payload_kind != ModelElementPayloadKind::ConstantInt &&
                     r.payload_kind != ModelElementPayloadKind::ConstantBool) ||
                    r.payload_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
                    continue;
                const int* const values = s.lookups->element_constants.data() + r.payload_first;
                indexes[i] = local_payload(numbers, payloads.arrays, cache.array(values, r.payload_count));
            }
        }

#ifdef GECODE_HAS_SET_VARS
        /// Take the value and weight arrays of the set weights that
        /// operations of \a s post from \a cache.
        void
        prepare_weight_arrays(const Store& s, PayloadCache& cache, SequenceSet<std::uint32_t>& numbers,
                              LoweringPayloads& payloads) {
            const SetModule& m = *s.sets;
            payloads.weight_value_payloads.assign(m.records.size(), LoweringPayloads::no_payload);
            payloads.weight_payloads.assign(m.records.size(), LoweringPayloads::no_payload);
            const BitPool posted = posted_records(s, OperationKind::Set, m.records.size());
            for (std::uint32_t i = 0; i < m.records.size(); i++) {
                const SetRecord& r = m.records[i];
                if (!posted[i] || r.opcode != SetOpcode::Weights)
                    continue;
                payloads.weight_value_payloads[i] =
                    local_payload(numbers, payloads.arrays, cache.array(m.values.data() + r.control, r.auxiliary));
                payloads.weight_payloads[i] =
                    local_payload(numbers, payloads.arrays, cache.array(m.weights.data() + r.control, r.auxiliary));
            }
        }
#endif

    } // namespace

    /**
     * Take the tuple set of every posted table with tuple rows, the DFA of
     * every posted automaton and the array of every posted constant element
     * or set weights from the payload cache of \a s, which its copies share. Roots then
     * post the same handles, and records with equal contents share one.
     * Records that no operation posts get no payload.
     */
    ValuePtr<LoweringPayloads>
    ModelOptimizer::lowering_preparation(const Store& s) {
        const bool tables = s.lookups && !s.lookups->tables.empty();
        const bool automata = s.automata && !s.automata->records.empty();
        const bool elements = s.lookups && !s.lookups->element_constants.empty();
#ifdef GECODE_HAS_SET_VARS
        const bool weights = s.sets && !s.sets->records.empty();
#else
        const bool weights = false;
#endif
        if (!tables && !automata && !elements && !weights)
            return nullptr;
        assert(s.payload_cache);
        PayloadCache& cache = *s.payload_cache;
        ValuePtr<LoweringPayloads> payloads(new LoweringPayloads);
        if (tables)
            prepare_tables(s, cache, *payloads);
        if (automata)
            prepare_automata(s, cache, *payloads);
        SequenceSet<std::uint32_t> arrays;
        if (elements) {
            prepare_element_records(s, OperationKind::Element, s.lookups->elements, cache, arrays, *payloads,
                                    payloads->element_payloads);
            prepare_element_records(s, OperationKind::Element2D, s.lookups->elements2d, cache, arrays, *payloads,
                                    payloads->element2d_payloads);
        }
#ifdef GECODE_HAS_SET_VARS
        if (weights)
            prepare_weight_arrays(s, cache, arrays, *payloads);
#endif
        return payloads;
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
