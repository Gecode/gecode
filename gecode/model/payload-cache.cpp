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

namespace Gecode::ModelDetail {

    namespace {

        /// Return the tuple set of the rows of table record \a r, finalized
        /// with its representation.
        TupleSet
        table_tuple_set(const LookupModule& lookups, const TableRecord& r) {
            assert(r.variables.count && r.tuples.count % r.variables.count == 0);
            const int arity = static_cast<int>(r.variables.count);
            const std::span<const int> rows = lookups.tuples[r.tuples];
            TupleSet tuples(arity);
            IntArgs row(arity);
            for (std::uint32_t first = 0; first < rows.size(); first += r.variables.count) {
                for (int column = 0; column < arity; column++)
                    row[column] = rows[first + column];
                tuples.add(row);
            }
            tuples.finalize(r.representation.get());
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

        /// Return the entry of \a key in \a keys and \a payloads, adding the
        /// payload that \a build returns unless \a keys holds \a key. The
        /// cache stays consistent when \a build or an allocation throws.
        template <class Payload, class Key, class Build>
        PayloadCache::Entry<Payload>
        find_or_add(SequenceSet<Key>& keys, Pool<Payload>& payloads, const Key* key, std::size_t count,
                    const Build& build) {
            const std::uint32_t found = keys.find(key, count);
            if (found != SequenceSet<Key>::absent)
                return {found, payloads[found]};
            Payload payload = build();
            prepare(payloads, 1);
            const std::uint32_t number = keys.insert(key, count).first;
            assert(number == payloads.size());
            payloads.push_back(payload);
            return {number, payload};
        }

    } // namespace

    PayloadCache::Entry<TupleSet>
    PayloadCache::tuple_set(const LookupModule& lookups, const TableRecord& r) {
        const std::scoped_lock lock(_mutex);
        const std::uint32_t rows = _rows.insert(lookups.tuples[r.tuples].data(), r.tuples.count).first;
        const std::uint32_t key[] = {rows, r.variables.count, static_cast<std::uint32_t>(r.representation.get())};
        return find_or_add(_table_keys, _tuple_sets, key, std::size(key), [&] { return table_tuple_set(lookups, r); });
    }

    void
    PayloadCache::add(const LookupModule& lookups, const TableRecord& r, const TupleSet& tuples) {
        const std::scoped_lock lock(_mutex);
        const std::uint32_t rows = _rows.insert(lookups.tuples[r.tuples].data(), r.tuples.count).first;
        const std::uint32_t key[] = {rows, r.variables.count, static_cast<std::uint32_t>(r.representation.get())};
        (void)find_or_add(_table_keys, _tuple_sets, key, std::size(key), [&] { return tuples; });
    }

    PayloadCache::Entry<DFA>
    PayloadCache::dfa(const AutomatonStore& automata, const AutomatonRecord& r) {
        Pool<int> key;
        encode_automaton(automata, r, key);
        const std::scoped_lock lock(_mutex);
        return find_or_add(_automaton_keys, _automata, key.data(), key.size(),
                           [&] { return automaton_dfa(automata, r); });
    }

    void
    PayloadCache::add(const AutomatonStore& automata, const AutomatonRecord& r, const DFA& dfa) {
        Pool<int> key;
        encode_automaton(automata, r, key);
        const std::scoped_lock lock(_mutex);
        (void)find_or_add(_automaton_keys, _automata, key.data(), key.size(), [&] { return dfa; });
    }

    PayloadCache::Entry<IntSharedArray>
    PayloadCache::array(const int* first, std::size_t count) {
        const std::scoped_lock lock(_mutex);
        return find_or_add(_array_keys, _arrays, first, count, [&] {
            IntSharedArray values(static_cast<int>(count));
            for (std::size_t i = 0; i < count; i++)
                values[static_cast<int>(i)] = first[i];
            return values;
        });
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
