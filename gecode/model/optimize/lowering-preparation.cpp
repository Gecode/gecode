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
#include <gecode/model.hh>
#include <gecode/model/store.hpp>
#include <gecode/model/model-internal.hpp>

#include <algorithm>
#include <cassert>
#include <limits>

namespace Gecode::ModelDetail {

    namespace {

        /// Whether table record \a r posts tuple rows.
        bool
        has_tuple_rows(const TableRecord& r) noexcept {
            return r.kind == ModelTableKind::IntegerTable || r.kind == ModelTableKind::BooleanTable;
        }

        /// Return the tuple set of the rows of table record \a r, finalized
        /// with its representation.
        TupleSet
        table_tuple_set(const LookupModule& lookups, const TableRecord& r) {
            assert(r.variable_count && r.tuple_count % r.variable_count == 0);
            const int arity = static_cast<int>(r.variable_count);
            TupleSet tuples(arity);
            IntArgs row(arity);
            for (std::uint32_t first = 0; first < r.tuple_count; first += r.variable_count) {
                for (int column = 0; column < arity; column++)
                    row[column] = lookups.tuples[r.tuple_first + first + column];
                tuples.add(row);
            }
            tuples.finalize(static_cast<ExtensionalPropKind>(r.representation));
            return tuples;
        }

        /// Return the DFA of automaton record \a r. Without minimization
        /// this is DFA::nfa, so NFA records stay nondeterministic.
        DFA
        automaton_dfa(const AutomatonStore& automata, const AutomatonRecord& r) {
            Pool<DFA::Transition> transitions(r.transition_count + 1);
            for (std::uint32_t i = 0; i < r.transition_count; i++)
                transitions[i] = automata.transitions[r.transition_first + i];
            transitions.back().i_state = -1;
            Pool<int> finals;
            finals.reserve(static_cast<std::size_t>(r.final_end - r.final_first) + 1);
            for (int state = r.final_first; state < r.final_end; state++)
                finals.push_back(state);
            finals.push_back(-1);
            return DFA(0, transitions.data(), finals.data(), false);
        }

        /// Encode the final states and transitions of automaton record \a r
        /// in \a key, which equal automata share.
        void
        encode_automaton(const AutomatonStore& automata, const AutomatonRecord& r, Pool<int>& key) {
            key.clear();
            key.reserve(2 + 3 * static_cast<std::size_t>(r.transition_count));
            key.push_back(r.final_first);
            key.push_back(r.final_end);
            for (std::uint32_t i = 0; i < r.transition_count; i++) {
                const DFA::Transition& t = automata.transitions[r.transition_first + i];
                key.push_back(t.i_state);
                key.push_back(t.symbol);
                key.push_back(t.o_state);
            }
        }

        /// Build one tuple set per distinct arity, rows and representation of
        /// the tables in \a lookups.
        void
        prepare_tables(const LookupModule& lookups, ExtensionalPayloads& payloads) {
            const auto& tables = lookups.tables;
            payloads.table_payloads.assign(tables.size(), ExtensionalPayloads::no_payload);
            SequenceSet<int> rows;
            // Each payload is keyed by its rows, arity and representation.
            SequenceSet<std::uint32_t> keys;
            for (std::uint32_t i = 0; i < tables.size(); i++) {
                const TableRecord& r = tables[i];
                if (!has_tuple_rows(r))
                    continue;
                const std::uint32_t content = rows.insert(lookups.tuples.data() + r.tuple_first, r.tuple_count).first;
                const auto [payload, added] = keys.insert({content, r.variable_count, r.representation});
                if (added)
                    payloads.tuple_sets.push_back(table_tuple_set(lookups, r));
                payloads.table_payloads[i] = payload;
            }
        }

        /// Build one DFA per distinct automaton of the records in \a automata.
        void
        prepare_automata(const AutomatonStore& automata, ExtensionalPayloads& payloads) {
            const auto& records = automata.records;
            payloads.automaton_payloads.assign(records.size(), ExtensionalPayloads::no_payload);
            SequenceSet<int> keys;
            Pool<int> key;
            for (std::uint32_t i = 0; i < records.size(); i++) {
                encode_automaton(automata, records[i], key);
                const auto [payload, added] = keys.insert(key);
                if (added)
                    payloads.automata.push_back(automaton_dfa(automata, records[i]));
                payloads.automaton_payloads[i] = payload;
            }
        }

        /// Set \a indexes to the array of each record of \a records with a
        /// constant payload, adding arrays for new \a contents.
        template <class Records>
        void
        prepare_element_records(const LookupModule& lookups, const Records& records, SequenceSet<int>& contents,
                                ExtensionalPayloads& payloads, Pool<std::uint32_t>& indexes) {
            indexes.assign(records.size(), ExtensionalPayloads::no_payload);
            for (std::uint32_t i = 0; i < records.size(); i++) {
                const auto& r = records[i];
                // Validation rejects payloads beyond the native argument limit.
                if ((r.payload_kind != ModelElementPayloadKind::ConstantInt &&
                     r.payload_kind != ModelElementPayloadKind::ConstantBool) ||
                    r.payload_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
                    continue;
                const int* const values = lookups.element_constants.data() + r.payload_first;
                const auto [array, added] = contents.insert(values, r.payload_count);
                if (added) {
                    IntSharedArray shared(static_cast<int>(r.payload_count));
                    std::copy(values, values + r.payload_count, &shared[0]);
                    payloads.element_arrays.push_back(shared);
                }
                indexes[i] = array;
            }
        }

    } // namespace

    /**
     * Build the tuple set of every table with tuple rows, the DFA of every
     * automaton record and the array of every constant element payload
     * once, so that roots only share them.
     */
    ValuePtr<ExtensionalPayloads>
    ModelOptimizer::lowering_preparation(const Store& s) {
        const bool tables = s.lookups && !s.lookups->tables.empty();
        const bool automata = s.automata && !s.automata->records.empty();
        const bool elements = s.lookups && !s.lookups->element_constants.empty();
        if (!tables && !automata && !elements)
            return nullptr;
        ValuePtr<ExtensionalPayloads> payloads(new ExtensionalPayloads);
        if (tables)
            prepare_tables(*s.lookups, *payloads);
        if (automata)
            prepare_automata(*s.automata, *payloads);
        if (elements) {
            SequenceSet<int> contents;
            prepare_element_records(*s.lookups, s.lookups->elements, contents, *payloads, payloads->element_payloads);
            prepare_element_records(*s.lookups, s.lookups->elements2d, contents, *payloads,
                                    payloads->element2d_payloads);
        }
        return payloads;
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
