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
#ifndef GECODE_MODEL_RECORDS_AUTOMATON_HH
#define GECODE_MODEL_RECORDS_AUTOMATON_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/record-kinds.hh>

namespace Gecode {

    /**
     * Accessor of one canonical extensional-automaton record for integer or
     * Boolean variables.
     *
     * The transitions, read through ModelAutomaton::transitions, are those of
     * the posted DFA, or of an NFA from DFA::nfa or regular_nfa, which keeps
     * its nondeterministic transitions instead of being determinized.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelAutomatonRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelAutomatonRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The first accepted final state; they are [final_first(), final_end()).
        int final_first() const noexcept;
        /// The end of the accepted final states.
        int final_end() const noexcept;
        /// Whether the variables are Boolean.
        bool boolean() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /**
     * Accessor of one canonical weighted regular record.
     *
     * The states() by symbols() transition and cost matrices are read through
     * ModelAutomaton::cost_transitions and ModelAutomaton::costs.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelCostRegularRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelCostRegularRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The total cost variable.
        ModelIntIndex total_cost() const noexcept;
        /// The number of states.
        int states() const noexcept;
        /// The number of symbols.
        int symbols() const noexcept;
        /// The initial state.
        int initial() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Opt-in typed inspection of canonical automaton operations.
    /// \ingroup TaskModelModelIntRecords
    class GECODE_MODEL_EXPORT ModelAutomaton {
    public:
        /// The automaton records of the callback's entry operations.
        static ModelPassRecords<ModelAutomatonRecord> records(const ModelPassContext&);
        /// The integer or Boolean variable sequence of automaton record \a record.
        static ModelIndexes<ModelVariableIndex> variables(const ModelPassContext&,
                                                          ModelRecordIndex<ModelAutomatonRecord> record);
        /// The transitions of automaton record \a record.
        static std::span<const DFA::Transition> transitions(const ModelPassContext&,
                                                            ModelRecordIndex<ModelAutomatonRecord> record);
        /// The weighted regular records of the callback's entry operations.
        static ModelPassRecords<ModelCostRegularRecord> cost_records(const ModelPassContext&);
        /// The row-major cost matrix of weighted regular record \a record.
        static std::span<const int> costs(const ModelPassContext&, ModelRecordIndex<ModelCostRegularRecord> record);
        /// The row-major transition matrix of weighted regular record \a record.
        static std::span<const int> cost_transitions(const ModelPassContext&,
                                                     ModelRecordIndex<ModelCostRegularRecord> record);
    };

    /**
     * Accessor of one regular or regular_nfa record, the raw forms that
     * regular-to-dfa turns into ModelAutomaton records.
     *
     * States are numbered from 1 and the symbols are symbol_min() to
     * symbol_min() + symbols() - 1.
     * \ingroup TaskModelModelIntRecords
     */
    class GECODE_MODEL_EXPORT ModelRegularRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelRegularRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The number of states.
        int states() const noexcept;
        /// The number of symbols.
        int symbols() const noexcept;
        /// The first symbol.
        int symbol_min() const noexcept;
        /// The initial state.
        int initial() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the regular records during a pass callback.
    /// \ingroup TaskModelModelIntRecords
    class GECODE_MODEL_EXPORT ModelRegular {
    public:
        /// The regular records of the callback's entry operations.
        static ModelPassRecords<ModelRegularRecord> records(const ModelPassContext&);
        /// Return the integer sequence of record \a record.
        static ModelIntIndexes variables(const ModelPassContext&, ModelRecordIndex<ModelRegularRecord> record);
        /**
         * Return the states() by symbols() transition matrix of record
         * \a record in row-major order, as posted: the target state, or 0
         * when the transition rejects.
         */
        static std::span<const int> transitions(const ModelPassContext&, ModelRecordIndex<ModelRegularRecord> record);
        /// Return the final states of record \a record.
        static std::span<const int> finals(const ModelPassContext&, ModelRecordIndex<ModelRegularRecord> record);
    };

    /// Inspection of the regular_nfa records during a pass callback.
    /// \ingroup TaskModelModelIntRecords
    class GECODE_MODEL_EXPORT ModelRegularNfa {
    public:
        /// The regular_nfa records of the callback's entry operations.
        static ModelPassRecords<ModelRegularRecord> records(const ModelPassContext&);
        /// Return the integer sequence of record \a record.
        static ModelIntIndexes variables(const ModelPassContext&, ModelRecordIndex<ModelRegularRecord> record);
        /**
         * Return the encoded transitions of record \a record: for each state
         * and symbol in row-major order, the number of target states
         * followed by those targets.
         */
        static std::span<const int> transitions(const ModelPassContext&, ModelRecordIndex<ModelRegularRecord> record);
        /// Return the final states of record \a record.
        static std::span<const int> finals(const ModelPassContext&, ModelRecordIndex<ModelRegularRecord> record);
    };

} // namespace Gecode

#endif

// STATISTICS: model-any
