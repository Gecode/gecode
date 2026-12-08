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
#include <gecode/model/lowering-internal.hpp>

#include <algorithm>
#include <cassert>
#include <limits>
#include <utility>

namespace Gecode::ModelDetail {

    void
    lower_element(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const IntVarArray& ints = lowering.ints;
        const BoolVarArray& bools = lowering.bools;
        const LookupModule& lookups = *lowering.store.lookups;
        const ElementRecord& record = lookups.elements[index];
        if (record.payload_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: element has too many arguments");
        const int count = static_cast<int>(record.payload_count);
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        const IntVar& selector = ints[record.selector];
        const bool constant_result = (record.flags & ElementFlag::constant_result) != 0;
        switch (record.payload_kind) {
        case ModelElementPayloadKind::ConstantInt:
        case ModelElementPayloadKind::ConstantBool: {
            const ExtensionalPayloads& payloads = *lowering.store.artifact.payloads;
            assert(payloads.element_payload(index) < payloads.element_arrays.size());
            const IntSharedArray& values = payloads.element_arrays[payloads.element_payload(index)];
            if (record.payload_kind == ModelElementPayloadKind::ConstantBool)
                element(home, values, selector, record.offset, bools[record.result], ipl);
            else
                element(home, values, selector, record.offset, ints[record.result], ipl);
            break;
        }
        case ModelElementPayloadKind::IntVariables: {
            IntVarArgs values(count);
            for (int i = 0; i < count; i++)
                values[i] = ints[lookups.variables[record.payload_first + i]];
            if (constant_result)
                element(home, values, selector, record.offset, static_cast<std::int32_t>(record.result), ipl);
            else
                element(home, values, selector, record.offset, ints[record.result], ipl);
            break;
        }
        case ModelElementPayloadKind::BoolVariables: {
            BoolVarArgs values(count);
            for (int i = 0; i < count; i++)
                values[i] = bools[lookups.variables[record.payload_first + i]];
            if (constant_result)
                element(home, values, selector, record.offset, static_cast<int>(record.result), ipl);
            else
                element(home, values, selector, record.offset, bools[record.result], ipl);
            break;
        }
        }
    }

    void
    lower_element2d(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const IntVarArray& ints = lowering.ints;
        const BoolVarArray& bools = lowering.bools;
        const LookupModule& lookups = *lowering.store.lookups;
        const Element2DRecord& record = lookups.elements2d[index];
        if (record.payload_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
            record.width > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
            record.height > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: 2D element has too many arguments");
        const int count = static_cast<int>(record.payload_count);
        const int width = static_cast<int>(record.width);
        const int height = static_cast<int>(record.height);
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        const IntVar& column = ints[record.column];
        const IntVar& row = ints[record.row];
        switch (record.payload_kind) {
        case ModelElementPayloadKind::ConstantInt:
        case ModelElementPayloadKind::ConstantBool: {
            const ExtensionalPayloads& payloads = *lowering.store.artifact.payloads;
            assert(payloads.element2d_payload(index) < payloads.element_arrays.size());
            const IntSharedArray& values = payloads.element_arrays[payloads.element2d_payload(index)];
            if (record.payload_kind == ModelElementPayloadKind::ConstantBool)
                element(home, values, column, record.column_offset, width, row, record.row_offset, height,
                        bools[record.result], ipl);
            else
                element(home, values, column, record.column_offset, width, row, record.row_offset, height,
                        ints[record.result], ipl);
            break;
        }
        case ModelElementPayloadKind::IntVariables: {
            IntVarArgs values(count);
            for (int i = 0; i < count; i++)
                values[i] = ints[lookups.variables[record.payload_first + i]];
            element(home, values, column, record.column_offset, width, row, record.row_offset, height,
                    ints[record.result], ipl);
            break;
        }
        case ModelElementPayloadKind::BoolVariables: {
            BoolVarArgs values(count);
            for (int i = 0; i < count; i++)
                values[i] = bools[lookups.variables[record.payload_first + i]];
            element(home, values, column, record.column_offset, width, row, record.row_offset, height,
                    bools[record.result], ipl);
            break;
        }
        }
    }

    namespace {

        /// The reification under which a table record posts.
        struct TableControl {
            /// Whether the record is reified, by control or by literal.
            bool controlled;
            /// Whether its control is the literal true.
            bool literal;
            /// The control variable of a reified record without literal control.
            BoolVar control;
        };

        /**
         * Call \a post with the reification of table record \a r under
         * \a control: none when it is unreified or reified by the literal
         * true, and a false constant when it is reified by the literal false.
         * A record that only implies the literal true posts nothing.
         */
        template <class Post>
        void
        post_controlled(Space& home, const TableRecord& r, const TableControl& control, Post post) {
            const ReifyMode mode = static_cast<ReifyMode>(r.mode);
            if (!control.controlled)
                post();
            else if (r.flags & TableFlag::false_control)
                post(Reify(BoolVar(home, 0, 0), mode));
            else if (control.literal && mode == RM_RIMP)
                return;
            else if (control.literal)
                post();
            else
                post(Reify(control.control, mode));
        }

        /// Return the tuple set that lowering preparation built for table
        /// record \a index.
        const TupleSet&
        table_tuples(const Lowering& lowering, std::uint32_t index) {
            const ExtensionalPayloads& payloads = *lowering.store.artifact.payloads;
            assert(payloads.table_payload(index) < payloads.tuple_sets.size());
            return payloads.tuple_sets[payloads.table_payload(index)];
        }

        /// Return the integer variables of table record \a r.
        IntVarArgs
        table_ints(const Lowering& lowering, const TableRecord& r) {
            const LookupModule& lookups = *lowering.store.lookups;
            IntVarArgs x(static_cast<int>(r.variable_count));
            for (int i = 0; i < x.size(); i++)
                x[i] = lowering.ints[lookups.variables[r.variable_first + i]];
            return x;
        }

        /// Return the Boolean variables of table record \a r.
        BoolVarArgs
        table_bools(const Lowering& lowering, const TableRecord& r) {
            const LookupModule& lookups = *lowering.store.lookups;
            BoolVarArgs x(static_cast<int>(r.variable_count));
            for (int i = 0; i < x.size(); i++)
                x[i] = lowering.bools[lookups.variables[r.variable_first + i]];
            return x;
        }

        /// Post the domain constraint of table record \a r, whose tuples are
        /// the ranges of the domain.
        void
        post_table_domain(Lowering& lowering, const TableRecord& r, const TableControl& control, IntPropLevel ipl) {
            Space& home = lowering.home;
            const LookupModule& lookups = *lowering.store.lookups;
            const IntSet domain = range_set(lookups.tuples, r.tuple_first, static_cast<int>(r.tuple_count / 2));
            IntVar x = lowering.ints[lookups.variables[r.variable_first]];
            post_controlled(home, r, control, [&](auto... reify) { dom(home, x, domain, reify..., ipl); });
        }

        /// Post the extensional constraint of table record \a r at \a index.
        void
        post_table_tuples(Lowering& lowering, const TableRecord& r, std::uint32_t index, const TableControl& control,
                          bool boolean, IntPropLevel ipl) {
            Space& home = lowering.home;
            const TupleSet& tuples = table_tuples(lowering, index);
            if (boolean) {
                BoolVarArgs x = table_bools(lowering, r);
                unshare(home, x);
                post_controlled(home, r, control, [&](auto... reify) { extensional(home, x, tuples, reify..., ipl); });
            } else {
                IntVarArgs x = table_ints(lowering, r);
                unshare(home, x);
                post_controlled(home, r, control, [&](auto... reify) { extensional(home, x, tuples, reify..., ipl); });
            }
        }

        /// Post the membership constraint of table record \a r.
        void
        post_table_member(Lowering& lowering, const TableRecord& r, const TableControl& control, bool boolean,
                          IntPropLevel ipl) {
            Space& home = lowering.home;
            if (boolean) {
                const BoolVarArgs x = table_bools(lowering, r);
                const BoolVar& value = lowering.bools[r.value];
                post_controlled(home, r, control, [&](auto... reify) { member(home, x, value, reify..., ipl); });
            } else {
                const IntVarArgs x = table_ints(lowering, r);
                const IntVar& value = lowering.ints[r.value];
                post_controlled(home, r, control, [&](auto... reify) { member(home, x, value, reify..., ipl); });
            }
        }

        /// Post the membership constraint of optional table record \a r: the
        /// value equals one of the present variables.
        void
        post_optional_table_member(Lowering& lowering, const TableRecord& r, const TableControl& control, bool boolean,
                                   IntPropLevel ipl) {
            Space& home = lowering.home;
            const LookupModule& lookups = *lowering.store.lookups;
            const int n = static_cast<int>(r.variable_count);
            BoolVarArgs matches(n);
            for (int i = 0; i < n; i++) {
                BoolVar equal(home, 0, 1), active(home, 0, 1);
                const std::uint32_t variable = lookups.variables[r.variable_first + i];
                if (boolean)
                    rel(home, lowering.bools[variable], IRT_EQ, lowering.bools[r.value], Reify(equal, RM_EQV), ipl);
                else
                    rel(home, lowering.ints[variable], IRT_EQ, lowering.ints[r.value], Reify(equal, RM_EQV), ipl);
                BoolVarArgs pair(2);
                pair[0] = equal;
                pair[1] = lowering.bools[lookups.table_presences[r.presence_first + i]];
                rel(home, BOT_AND, pair, active, ipl);
                matches[i] = active;
            }
            BoolVar sat(home, 0, 1);
            rel(home, BOT_OR, matches, sat, ipl);
            if (control.controlled && !(r.flags & TableFlag::control_literal))
                rel(home, sat, IRT_EQ, 1, Reify(control.control, static_cast<ReifyMode>(r.mode)), ipl);
            else if (!control.controlled || control.literal)
                rel(home, sat, IRT_EQ, 1, ipl);
        }

    } // namespace

    void
    lower_table(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const LookupModule& lookups = *lowering.store.lookups;
        const TableRecord& r = lookups.tables[index];
        const int n = static_cast<int>(r.variable_count);
        const IntPropLevel ipl = static_cast<IntPropLevel>(r.ipl);
        const bool boolean = r.kind == ModelTableKind::BooleanTable || r.kind == ModelTableKind::BooleanMember;
        const bool tuple_kind = r.kind == ModelTableKind::IntegerTable || r.kind == ModelTableKind::BooleanTable;
        const bool optional = (r.flags & TableFlag::optional) != 0;
        const bool variable_control = (r.flags & TableFlag::reified) && !(r.flags & TableFlag::control_literal);
        TableControl control{(r.flags & TableFlag::reified) != 0, (r.flags & TableFlag::true_control) != 0, BoolVar()};
        if (variable_control)
            control.control = lowering.bools[r.control];
        if (optional && tuple_kind) {
            // The tuples need hold only when every variable is present.
            BoolVarArgs guards(n + (variable_control ? 1 : 0));
            for (int i = 0; i < n; i++)
                guards[i] = lowering.bools[lookups.table_presences[r.presence_first + i]];
            if (guards.size() > n)
                guards[n] = control.control;
            control.control = BoolVar(home, 0, 1);
            rel(home, BOT_AND, guards, control.control, ipl);
            control.controlled = true;
            control.literal = false;
        }
        if (r.kind == ModelTableKind::IntegerDomain)
            post_table_domain(lowering, r, control, ipl);
        else if (tuple_kind)
            post_table_tuples(lowering, r, index, control, boolean, ipl);
        else if (!optional)
            post_table_member(lowering, r, control, boolean, ipl);
        else
            post_optional_table_member(lowering, r, control, boolean, ipl);
    }

    void
    lower_extensional(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const AutomatonStore& automata = *lowering.store.automata;
        const AutomatonRecord& record = automata.records[index];
        if (record.variable_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: extensional has too many arguments");
        const int variable_count = static_cast<int>(record.variable_count);
        const ExtensionalPayloads& payloads = *lowering.store.artifact.payloads;
        assert(payloads.automaton_payload(index) < payloads.automata.size());
        const DFA& dfa = payloads.automata[payloads.automaton_payload(index)];
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        if (record.boolean) {
            BoolVarArgs variables(variable_count);
            for (int i = 0; i < variable_count; i++)
                variables[i] = lowering.bools[automata.variables[record.variable_first + i]];
            unshare(home, variables);
            extensional(home, variables, dfa, ipl);
        } else {
            IntVarArgs variables(variable_count);
            for (int i = 0; i < variable_count; i++)
                variables[i] = lowering.ints[automata.variables[record.variable_first + i]];
            unshare(home, variables);
            extensional(home, variables, dfa, ipl);
        }
    }

    void
    lower_cost_regular(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const AutomatonStore& automata = *lowering.store.automata;
        const CostRegularRecord& r = automata.cost_regular_records[index];
        const IntPropLevel ipl = static_cast<IntPropLevel>(r.ipl);
        const int n = static_cast<int>(r.variable_count);
        IntVarArgs states(n + 1), edge_costs(n);
        for (int i = 0; i <= n; i++)
            states[i] = IntVar(home, 1, r.states);
        rel(home, states[0], IRT_EQ, r.initial);
        IntArgs transitions(r.states * r.symbols), costs(r.states * r.symbols);
        int cost_min = Int::Limits::max, cost_max = Int::Limits::min;
        for (int i = 0; i < transitions.size(); i++) {
            transitions[i] = automata.regular_transitions[r.transition_first + i];
            costs[i] = automata.regular_costs[r.cost_first + i];
            cost_min = std::min(cost_min, costs[i]);
            cost_max = std::max(cost_max, costs[i]);
        }
        for (int i = 0; i < n; i++) {
            IntVar symbol = lowering.ints[automata.variables[r.variable_first + i]];
            dom(home, symbol, 1, r.symbols);
            element(home, transitions, symbol, -1, r.symbols, states[i], -1, r.states, states[i + 1], ipl);
            edge_costs[i] = IntVar(home, cost_min, cost_max);
            element(home, costs, symbol, -1, r.symbols, states[i], -1, r.states, edge_costs[i], ipl);
        }
        // The total cost variable follows the symbols.
        IntVar total = lowering.ints[automata.variables[r.variable_first + r.variable_count]];
        if (n == 0) {
            rel(home, total, IRT_EQ, 0);
            bool accepted = false;
            for (std::uint32_t i = 0; i < r.final_count; i++)
                accepted |= automata.regular_finals[r.final_first + i] == r.initial;
            if (!accepted)
                home.fail();
        } else {
            linear(home, edge_costs, IRT_EQ, total, ipl);
            IntArgs finals(static_cast<int>(r.final_count));
            for (int i = 0; i < finals.size(); i++)
                finals[i] = automata.regular_finals[r.final_first + i];
            dom(home, states[n], IntSet(finals));
        }
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
