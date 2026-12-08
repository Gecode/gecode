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
#include <gecode/model/flatzinc.hh>
#include <gecode/model/posting-internal.hpp>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    static void
    record_extensional(ModelDetail::Store& s, std::span<const std::uint32_t> variables, const DFA& dfa,
                       IntPropLevel ipl, bool boolean) {
        validate_propagation_level(ipl, "extensional(Model)");
        if (variables.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("extensional(Model): too many arguments");
        ModelDetail::Pool<DFA::Transition> transitions;
        transitions.reserve(static_cast<std::size_t>(dfa.n_transitions()));
        for (DFA::Transitions transition(dfa); transition(); ++transition)
            transitions.emplace_back(transition.i_state(), transition.symbol(), transition.o_state());
        if (transitions.size() > std::numeric_limits<std::uint32_t>::max())
            throw ModelLimitExceeded("extensional(Model): too many transitions");

        ModelDetail::StoreEdit edit(s, "extensional(Model)");
        auto& automata = edit.family(s.automata);
        const std::uint32_t variable_first = edit.reserve(automata.variables, variables.size());
        automata.variables.append(variables.begin(), variables.end());
        const std::uint32_t transition_first = edit.reserve(automata.transitions, transitions.size());
        automata.transitions.append(transitions.begin(), transitions.end());
        const std::uint32_t record = edit.reserve(automata.records, 1);
        automata.records.push_back({variable_first,
                                    static_cast<std::uint32_t>(variables.size()),
                                    transition_first,
                                    static_cast<std::uint32_t>(transitions.size()),
                                    dfa.final_fst(),
                                    dfa.final_lst(),
                                    static_cast<unsigned char>(ipl),
                                    static_cast<unsigned char>(boolean),
                                    {0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::Extensional, record);
        edit.commit();
    }

    void
    extensional(Model& model, const Model::IntExprArgs& x, const DFA& dfa, IntPropLevel ipl) {
        const char* where = "extensional(Model)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        ModelDetail::Pool<std::uint32_t> indexes;
        indexes.reserve(static_cast<std::size_t>(x.size()));
        for (IntRef variable : ModelDetail::IntIdentity::extract(x, where)) {
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, variable.id(), where);
            indexes.push_back(ModelDetail::handle_index(variable.id()));
        }
        record_extensional(s, ModelDetail::view(indexes), dfa, ipl, false);
    }

    void
    extensional(Model& model, const Model::BoolExprArgs& x, const DFA& dfa, IntPropLevel ipl) {
        const char* where = "extensional(Model,bool)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        ModelDetail::Pool<std::uint32_t> indexes;
        indexes.reserve(static_cast<std::size_t>(x.size()));
        for (BoolRef variable : ModelDetail::BoolIdentity::extract(x, where)) {
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, variable.id(), where);
            indexes.push_back(ModelDetail::handle_index(variable.id()));
        }
        record_extensional(s, ModelDetail::view(indexes), dfa, ipl, true);
    }

    namespace {
        /**
         * Throw unless \a states and \a symbols are positive, there are \a cells
         * transition cells, one per state and symbol, and \a initial and
         * \a finals are states.
         */
        void
        check_automaton_header(int states, std::int64_t symbols, std::int64_t cells, int initial, const IntSet& finals,
                               const char* where) {
            if (states <= 0 || symbols <= 0 || symbols > std::numeric_limits<int>::max())
                throw ModelInvalidArgument(std::string(where) + ": states and symbols must be positive");
            if (static_cast<std::int64_t>(states) * symbols != cells)
                throw Int::ArgumentSizeMismatch(where);
            if (initial < 1 || initial > states)
                throw ModelInvalidArgument(std::string(where) + ": invalid initial state");
            for (IntSetValues final(finals); final(); ++final)
                if (final.val() < 1 || final.val() > states)
                    throw ModelInvalidArgument(std::string(where) + ": invalid final state");
        }

        /// Throw unless each of \a transitions is a state or zero.
        void
        check_dfa_transitions(const IntArgs& transitions, int states, const char* where) {
            for (int transition : transitions)
                if (transition < 0 || transition > states)
                    throw ModelInvalidArgument(std::string(where) + ": invalid transition state");
        }
    } // namespace

    void
    regular(Model& model, const Model::IntExprArgs& x, int states, int symbols, const IntArgs& transitions, int initial,
            const IntSet& finals, IntPropLevel ipl) {
        const char* where = "regular(Model)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        validate_propagation_level(ipl, where);
        check_automaton_header(states, symbols, transitions.size(), initial, finals, where);
        check_dfa_transitions(transitions, states, where);
        if (variables.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded(std::string(where) + ": too many arguments");
        for (IntRef variable : variables)
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, variable.id(), where);

        ModelDetail::StoreEdit edit(s, where);
        auto& automata = edit.family(s.automata);
        const std::uint32_t variable_first = edit.reserve(automata.variables, variables.size());
        for (IntRef variable : variables)
            automata.variables.push_back(ModelDetail::handle_index(variable.id()));
        const std::uint32_t transition_first = edit.reserve(automata.regular_transitions, transitions.size());
        for (int transition : transitions)
            automata.regular_transitions.push_back(transition);
        const std::uint32_t final_first = edit.reserve(automata.regular_finals, finals.size());
        for (IntSetValues final(finals); final(); ++final)
            automata.regular_finals.push_back(final.val());
        const std::uint32_t record = edit.reserve(automata.regular_records, 1);
        automata.regular_records.push_back({variable_first,
                                            static_cast<std::uint32_t>(variables.size()),
                                            transition_first,
                                            static_cast<std::uint32_t>(transitions.size()),
                                            final_first,
                                            finals.size(),
                                            states,
                                            symbols,
                                            1,
                                            initial,
                                            static_cast<unsigned char>(ipl),
                                            {0, 0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::Regular, record);
        edit.commit();
    }

    void
    regular_nfa(Model& model, const Model::IntExprArgs& x, int states, int symbols, const IntSetArgs& transitions,
                int initial, const IntSet& finals, IntPropLevel ipl) {
        regular_nfa(model, x, states, 1, symbols, transitions, initial, finals, ipl);
    }

    void
    regular_nfa(Model& model, const Model::IntExprArgs& x, int states, int symbol_min, int symbol_max,
                const IntSetArgs& transitions, int initial, const IntSet& finals, IntPropLevel ipl) {
        const char* where = "regular_nfa(Model)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        validate_propagation_level(ipl, where);
        const std::int64_t symbol_count = static_cast<std::int64_t>(symbol_max) - symbol_min + 1;
        check_automaton_header(states, symbol_count, transitions.size(), initial, finals, where);
        const int symbols = static_cast<int>(symbol_count);
        std::size_t targets = 0;
        for (const IntSet& cell : transitions) {
            targets += cell.size();
            for (IntSetValues state(cell); state(); ++state)
                if (state.val() < 1 || state.val() > states)
                    throw ModelInvalidArgument(std::string(where) + ": invalid transition state");
        }
        for (IntRef variable : variables)
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, variable.id(), where);
        // Each cell is encoded as its target count followed by its targets.
        const std::size_t encoded = static_cast<std::size_t>(transitions.size()) + targets;
        ModelDetail::StoreEdit edit(s, where);
        auto& automata = edit.family(s.automata);
        const std::uint32_t variable_first = edit.reserve(automata.variables, variables.size());
        for (IntRef variable : variables)
            automata.variables.push_back(ModelDetail::handle_index(variable.id()));
        const std::uint32_t transition_first = edit.reserve(automata.regular_transitions, encoded);
        for (const IntSet& cell : transitions) {
            automata.regular_transitions.push_back(cell.size());
            for (IntSetValues state(cell); state(); ++state)
                automata.regular_transitions.push_back(state.val());
        }
        const std::uint32_t final_first = edit.reserve(automata.regular_finals, finals.size());
        for (IntSetValues state(finals); state(); ++state)
            automata.regular_finals.push_back(state.val());
        const std::uint32_t record = edit.reserve(automata.regular_records, 1);
        automata.regular_records.push_back({variable_first,
                                            static_cast<std::uint32_t>(variables.size()),
                                            transition_first,
                                            static_cast<std::uint32_t>(encoded),
                                            final_first,
                                            finals.size(),
                                            states,
                                            symbols,
                                            symbol_min,
                                            initial,
                                            static_cast<unsigned char>(ipl),
                                            {0, 0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::RegularNfa, record);
        edit.commit();
    }

    void
    cost_regular(Model& model, const Model::IntExprArgs& x, int states, int symbols, const IntArgs& transitions,
                 int initial, const IntSet& finals, const IntArgs& costs, const Model::IntExpr& total,
                 IntPropLevel ipl) {
        const char* where = "cost_regular(Model)";
        const auto variables = ModelDetail::IntIdentity::extract(x, where);
        const IntRef total_cost = ModelDetail::IntIdentity::extract(total, where);
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        validate_propagation_level(ipl, where);
        check_automaton_header(states, symbols, transitions.size(), initial, finals, where);
        if (costs.size() != transitions.size())
            throw Int::ArgumentSizeMismatch(where);
        check_dfa_transitions(transitions, states, where);
        for (int cost : costs)
            Int::Limits::check(cost, where);
        for (IntRef variable : variables)
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, variable.id(), where);
        ModelDetail::construction_validate<ModelDetail::IntFamily>(s, total_cost.id(), where);
        ModelDetail::StoreEdit edit(s, where);
        auto& automata = edit.family(s.automata);
        // The total cost variable follows the sequence variables.
        const std::uint32_t variable_first = edit.reserve(automata.variables, variables.size() + 1);
        for (IntRef variable : variables)
            automata.variables.push_back(ModelDetail::handle_index(variable.id()));
        automata.variables.push_back(ModelDetail::handle_index(total_cost.id()));
        const std::uint32_t transition_first = edit.reserve(automata.regular_transitions, transitions.size());
        for (int state : transitions)
            automata.regular_transitions.push_back(state);
        const std::uint32_t cost_first = edit.reserve(automata.regular_costs, costs.size());
        for (int cost : costs)
            automata.regular_costs.push_back(cost);
        const std::uint32_t final_first = edit.reserve(automata.regular_finals, finals.size());
        for (IntSetValues state(finals); state(); ++state)
            automata.regular_finals.push_back(state.val());
        const std::uint32_t record = edit.reserve(automata.cost_regular_records, 1);
        automata.cost_regular_records.push_back({variable_first,
                                                 static_cast<std::uint32_t>(variables.size()),
                                                 transition_first,
                                                 cost_first,
                                                 final_first,
                                                 finals.size(),
                                                 ModelDetail::handle_index(total_cost.id()),
                                                 states,
                                                 symbols,
                                                 initial,
                                                 static_cast<unsigned char>(ipl),
                                                 {0, 0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::RawCostRegular, record);
        edit.commit();
    }

} // namespace Gecode

// STATISTICS: model-any
