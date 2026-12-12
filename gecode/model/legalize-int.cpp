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
#include <algorithm>
#include <gecode/model/legalize-emitter.hpp>

#include <cstdint>
#include <initializer_list>
#include <limits>
#include <span>
#include <utility>

namespace Gecode::ModelDetail {

    /// Append the transitions of the deterministic matrix of \a regular.
    static void
    regular_matrix_transitions(const AutomatonStore& automata, const RegularRecord& regular,
                               Pool<DFA::Transition>& transitions) {
        transitions.reserve(regular.transition_count + 1);
        for (int state = 1; state <= regular.states; state++)
            for (int symbol = 1; symbol <= regular.symbols; symbol++) {
                const std::uint32_t offset = static_cast<std::uint32_t>((state - 1) * regular.symbols + symbol - 1);
                const int next = automata.regular_transitions[regular.transition_first + offset];
                if (next != 0)
                    transitions.emplace_back(state, regular.symbol_min + symbol - 1, next);
            }
    }

    /**
     * Append every transition of the NFA \a regular. Its cells, in row-major
     * order, each hold a target count followed by the targets.
     */
    static void
    regular_nfa_transitions(const AutomatonStore& automata, const RegularRecord& regular,
                            Pool<DFA::Transition>& transitions) {
        transitions.reserve(regular.transition_count + 1);
        std::uint32_t cursor = regular.transition_first;
        for (int state = 1; state <= regular.states; state++)
            for (int symbol = 1; symbol <= regular.symbols; symbol++) {
                const std::uint32_t targets = static_cast<std::uint32_t>(automata.regular_transitions[cursor++]);
                for (std::uint32_t i = 0; i < targets; i++)
                    transitions.emplace_back(state, regular.symbol_min + symbol - 1,
                                             automata.regular_transitions[cursor++]);
            }
    }

    /**
     * Replace \a operation on \a regular by an extensional record over
     * \a transitions. DFA::nfa keeps nondeterministic transitions, so the
     * native propagator runs on the automaton as given.
     */
    static void
    append_regular_automaton(AutomatonStore& automata, const RegularRecord& regular, Pool<DFA::Transition>& transitions,
                             Operation& operation) {
        transitions.emplace_back(-1, 0, 0);
        Pool<int> finals;
        finals.reserve(regular.final_count + 1);
        for (std::uint32_t i = 0; i < regular.final_count; i++)
            finals.push_back(automata.regular_finals[regular.final_first + i]);
        finals.push_back(-1);
        const DFA dfa = DFA::nfa(regular.initial, transitions.data(), finals.data());

        std::size_t generated_count = 0;
        for (DFA::Transitions transition(dfa); transition(); ++transition)
            ++generated_count;
        if (automata.transitions.size() > std::numeric_limits<std::uint32_t>::max() ||
            generated_count > std::numeric_limits<std::uint32_t>::max() - automata.transitions.size() ||
            automata.records.size() >= std::numeric_limits<std::uint32_t>::max())
            throw ModelLimitExceeded("Model::compile: generated DFA index exhausted");
        prepare(automata.transitions, generated_count);
        const std::uint32_t transition_first = static_cast<std::uint32_t>(automata.transitions.size());
        for (DFA::Transitions transition(dfa); transition(); ++transition)
            automata.transitions.emplace_back(transition.i_state(), transition.symbol(), transition.o_state());
        operation.index = static_cast<std::uint32_t>(automata.records.size());
        operation.kind = OperationKind::Extensional;
        automata.records.push_back({regular.variable_first,
                                    regular.variable_count,
                                    transition_first,
                                    static_cast<std::uint32_t>(generated_count),
                                    dfa.final_fst(),
                                    dfa.final_lst(),
                                    regular.ipl,
                                    0,
                                    {0, 0}});
    }

    /*
     * Each regular record, a deterministic transition matrix or an NFA,
     * becomes an extensional record over the automaton DFA::nfa builds from
     * its transitions and finals. A raw cost-regular record becomes a
     * cost-regular record that keeps its matrix and finals.
     */
    void
    regular_to_dfa(Store& s) {
        if (!s.automata || (s.automata->regular_records.empty() && s.automata->cost_regular_records.empty()))
            return;
        // Another store, such as the source model of a const compile, may share the automata.
        if (s.automata.use_count() != 1)
            s.automata = std::make_shared<AutomatonStore>(*s.automata);
        AutomatonStore& automata = *s.automata;
        compilation_check();
        LegalizeEmitter out(s);
        out.reserve_operations(s.operations.size());
        for (const Operation& operation : s.operations) {
            if (operation.kind == OperationKind::RawCostRegular) {
                out.emit(operation.index, OperationKind::CostRegular, operation.flags);
                compilation_check();
                continue;
            }
            if (operation.kind != OperationKind::Regular && operation.kind != OperationKind::RegularNfa) {
                out.keep(operation);
                continue;
            }
            const RegularRecord regular = automata.regular_records[operation.index];
            Pool<DFA::Transition> transitions;
            if (operation.kind == OperationKind::Regular)
                regular_matrix_transitions(automata, regular, transitions);
            else
                regular_nfa_transitions(automata, regular, transitions);
            Operation extensional = operation;
            append_regular_automaton(automata, regular, transitions, extensional);
            out.keep(extensional);
        }
        Pool<int> retained_transitions, retained_finals;
        for (const CostRegularRecord& cost : automata.cost_regular_records) {
            const std::size_t matrix = static_cast<std::size_t>(cost.states) * cost.symbols;
            retained_transitions.append(automata.regular_transitions.begin() + cost.transition_first,
                                        automata.regular_transitions.begin() + cost.transition_first + matrix);
            retained_finals.append(automata.regular_finals.begin() + cost.final_first,
                                   automata.regular_finals.begin() + cost.final_first + cost.final_count);
        }
        out.commit([&]() noexcept {
            // The retained spans follow each other in record order.
            std::uint32_t transition_first = 0, final_first = 0;
            for (CostRegularRecord& cost : automata.cost_regular_records) {
                cost.transition_first = transition_first;
                transition_first += static_cast<std::uint32_t>(static_cast<std::size_t>(cost.states) * cost.symbols);
                cost.final_first = final_first;
                final_first += cost.final_count;
            }
            automata.regular_transitions.swap(retained_transitions);
            automata.regular_finals.swap(retained_finals);
            automata.regular_records = Pool<RegularRecord>();
        });
    }

    /*
     * Linear arithmetic records become linears: x + y = z as x + y - z = 0,
     * x - y = z as x - y - z = 0 and -x = y as x + y = 0, with literal
     * operands folded into the right-hand side. Other arithmetic records
     * are kept.
     */
    void
    legalize_integer_arithmetic(Store& s) {
        if (!s.core || (s.core->int_arithmetic.empty() && s.core->ites.empty()))
            return;
        LegalizeEmitter out(s);
        Pool<IntArithmeticRecord> arithmetic;
        arithmetic.reserve(s.core->int_arithmetic.size());
        out.reserve_operations(s.operations.size());
        for (const Operation& operation : s.operations) {
            if (operation.kind != OperationKind::IntArithmetic) {
                out.keep(operation);
                continue;
            }
            const IntArithmeticRecord& r = s.core->int_arithmetic[operation.index];
            int coefficients[3] = {0, 0, 0};
            unsigned int arity = 3;
            if (r.opcode == ModelIntArithmeticOpcode::IntPlus) {
                coefficients[0] = 1, coefficients[1] = 1, coefficients[2] = -1;
            } else if (r.opcode == ModelIntArithmeticOpcode::IntMinus) {
                coefficients[0] = 1, coefficients[1] = -1, coefficients[2] = -1;
            } else if (r.opcode == ModelIntArithmeticOpcode::IntNegate) {
                coefficients[0] = 1, coefficients[1] = 1, arity = 2;
            } else {
                out.room(arithmetic.size(), 1, "integer arithmetic");
                out.emit(next_index(arithmetic), OperationKind::IntArithmetic, operation.flags);
                arithmetic.push_back(r);
                continue;
            }
            out.room(s.linear_terms.size(), 0, "integer arithmetic linear");
            out.room(s.linears.size(), 1, "integer arithmetic linear");
            long long literal_sum = 0;
            LinearTerm terms[3];
            std::size_t term_count = 0;
            for (unsigned int i = 0; i < arity; i++)
                if (r.terminals & (1U << i))
                    literal_sum +=
                        static_cast<std::int64_t>(coefficients[i]) * static_cast<std::int32_t>(r.operands[i]);
                else
                    terms[term_count++] = {r.operands[i], coefficients[i]};
            out.room(s.linear_terms.size(), term_count, "integer arithmetic term");
            Int::Limits::check(-literal_sum, "Model::compile: integer-arithmetic-legalization");
            const std::uint32_t linear = out.append_linear(std::span<const LinearTerm>(terms, term_count), IRT_EQ,
                                                           static_cast<int>(-literal_sum), r.ipl);
            out.emit(linear, OperationKind::Linear, operation.flags);
            compilation_check();
        }
        compilation_check();
        out.commit([&]() noexcept { s.core->int_arithmetic.swap(arithmetic); });
    }

    namespace {

        /// Whether \a operation is an integer global that legalization rewrites.
        bool
        rewrites_int_global(const Store& s, const Operation& operation) {
            return operation.kind == OperationKind::IntGlobal &&
                   int_global_needs_rewrite(s.globals->int_globals.records[operation.index]);
        }

        /// Whether a kept integer global of \a kind stores its auxiliaries as exceptions.
        bool
        keeps_exceptions(IntGlobalKind kind) {
            return kind == IntGlobalKind::DistinctExcept || kind == IntGlobalKind::SequenceInt ||
                   kind == IntGlobalKind::SequenceBool || kind == IntGlobalKind::Precede ||
                   kind == IntGlobalKind::PrecedeOptional || kind == IntGlobalKind::SeqPrecedeChain ||
                   kind == IntGlobalKind::Circuit || kind == IntGlobalKind::Subcircuit ||
                   kind == IntGlobalKind::CircuitCost || kind == IntGlobalKind::CircuitCostArray || is_path(kind);
        }

        /// Whether a kept integer global \a r stores presences after its variables.
        bool
        keeps_trailing_presences(const IntGlobalRecord& r) {
            return r.result && (r.kind == IntGlobalKind::SequenceInt || r.kind == IntGlobalKind::Circuit ||
                                r.kind == IntGlobalKind::Subcircuit);
        }

        /// Copy the kept integer global \a old into \a globals and return its index there.
        std::uint32_t
        retain_int_global(const LegalizeEmitter& out, IntGlobalPools& globals, const IntGlobalRecord& old) {
            const IntGlobalPools& source = out.store().globals->int_globals;
            out.room(globals.records.size(), 1, "integer-global record");
            const auto stored_variables = static_cast<std::uint32_t>(int_global_variable_count(old));
            out.room(globals.variables.size(), stored_variables, "integer-global variable");
            IntGlobalRecord record = old;
            record.variable_first =
                LegalizeEmitter::copy_span(globals.variables, source.variables, old.variable_first, stored_variables);
            record.auxiliary_first = next_index(globals.exceptions);
            if (keeps_exceptions(old.kind)) {
                out.room(globals.exceptions.size(), old.auxiliary_count, "integer-global exception");
                LegalizeEmitter::copy_span(globals.exceptions, source.exceptions, old.auxiliary_first,
                                           old.auxiliary_count);
            }
            const std::uint32_t pf = next_index(globals.presences);
            if (old.kind == IntGlobalKind::DistinctOptional) {
                out.room(globals.presences.size(), old.auxiliary_count, "integer-global presence");
                LegalizeEmitter::copy_span(globals.presences, source.presences, old.auxiliary_first,
                                           old.auxiliary_count);
                record.auxiliary_first = pf;
            }
            // These presences are appended without a room check.
            if (old.kind == IntGlobalKind::PrecedeOptional || keeps_trailing_presences(old)) {
                LegalizeEmitter::copy_span(globals.presences, source.presences, old.result - 1, old.variable_count);
                record.result = pf + 1;
            }
            const std::uint32_t index = next_index(globals.records);
            globals.records.push_back(record);
            return index;
        }

        /// Append d <-> \a left != \a right over a fresh d and return d.
        std::uint32_t
        append_different(LegalizeEmitter& out, std::uint32_t left, std::uint32_t right, unsigned char ipl) {
            const std::uint32_t control = fresh_bool(out);
            const LinearTerm terms[2] = {{left, 1}, {right, -1}};
            emit_reified(out, terms, IRT_NQ, 0, ipl, control, RM_EQV);
            return control;
        }

        /// Append e <-> \a variable in the exceptions of \a r over a fresh e and return e.
        std::uint32_t
        append_exception_membership(LegalizeEmitter& out, std::uint32_t variable, const IntGlobalRecord& r) {
            Store& s = out.store();
            LookupModule& lookups = *s.lookups;
            out.room(lookups.variables.size(), 1, "exception-membership variable");
            out.room(lookups.tables.size(), 1, "exception-membership record");
            out.room(out.operations().size(), 1, "integer-global operation");
            const std::uint32_t control = fresh_bool(out);
            const std::uint32_t vf = next_index(lookups.variables);
            const std::uint32_t tf = next_index(lookups.tuples);
            lookups.variables.push_back(variable);
            const Pool<int>& exceptions = s.globals->int_globals.exceptions;
            std::size_t ranges = 0;
            for (std::uint32_t i = 0; i < r.auxiliary_count;) {
                int lo = exceptions[r.auxiliary_first + i], hi = lo;
                ++i;
                while (i < r.auxiliary_count && hi != std::numeric_limits<int>::max() &&
                       exceptions[r.auxiliary_first + i] == hi + 1)
                    hi = exceptions[r.auxiliary_first + i++];
                out.room(lookups.tuples.size(), 2, "exception-membership tuple");
                lookups.tuples.push_back(lo);
                lookups.tuples.push_back(hi);
                ++ranges;
            }
            const std::uint32_t index = next_index(lookups.tables);
            lookups.tables.push_back({vf,
                                      1,
                                      tf,
                                      static_cast<std::uint32_t>(ranges * 2),
                                      next_index(lookups.table_presences),
                                      0,
                                      control,
                                      ModelDetail::TableOpcode::IntInReif,
                                      ModelTableKind::IntegerDomain,
                                      static_cast<unsigned char>(RM_EQV),
                                      2,
                                      r.ipl,
                                      0,
                                      {0, 0}});
            out.emit(index, OperationKind::Table);
            compilation_check();
            return control;
        }

        /// Append the pairwise decomposition of the distinct-except record \a r.
        void
        append_distinct_except(LegalizeEmitter& out, const IntGlobalRecord& r) {
            const Pool<std::uint32_t>& variables = out.store().globals->int_globals.variables;
            Pool<std::uint32_t> controls;
            if (r.auxiliary_count != 0) {
                controls.reserve(r.variable_count);
                for (std::uint32_t i = 0; i < r.variable_count; i++)
                    controls.push_back(append_exception_membership(out, variables[r.variable_first + i], r));
            }
            for (std::uint32_t i = 0; i < r.variable_count; i++)
                for (std::uint32_t j = i + 1; j < r.variable_count; j++) {
                    const std::uint32_t different =
                        append_different(out, variables[r.variable_first + i], variables[r.variable_first + j], r.ipl);
                    if (controls.empty())
                        emit_clause(out, {different}, {}, r.ipl);
                    else
                        emit_clause(out, {controls[i], controls[j], different}, {}, r.ipl);
                }
        }

    } // namespace

    /*
     * A distinct-except record over x with no exceptions or more than one
     * becomes, for every pair i < j, d[i][j] <-> x[i] != x[j] and the
     * clause (d[i][j]), or (e[i] v e[j] v d[i][j]) with exceptions, where
     * e[i] <-> x[i] in exceptions. Other integer globals are kept.
     */
    void
    legalize_int_globals(Store& s) {
        if (!s.globals || !std::ranges::any_of(s.operations, [&](const Operation& operation) {
                return rewrites_int_global(s, operation);
            }))
            return;
        ensure_module(s.core);
        ensure_module(s.lookups);
        LegalizeEmitter out(s);
        IntGlobalPools globals;
        out.reserve_operations(s.operations.size());
        for (const Operation& operation : s.operations) {
            if (rewrites_int_global(s, operation)) {
                append_distinct_except(out, s.globals->int_globals.records[operation.index]);
            } else if (operation.kind == OperationKind::IntGlobal) {
                Operation kept = operation;
                kept.index = retain_int_global(out, globals, s.globals->int_globals.records[operation.index]);
                out.keep(kept);
            } else {
                out.keep(operation);
            }
        }
        compilation_check();
        out.commit([&]() noexcept { s.globals->int_globals = std::move(globals); });
    }

    namespace {

        /// The position of the cover values of cardinality record \a r.
        std::uint32_t
        cover_first(const CountGlobalRecord& r) {
            return r.kind == CountGlobalKind::Gcc       ? r.result
                   : r.kind == CountGlobalKind::GccSets ? r.value
                                                        : r.auxiliary_first;
        }

        /// The sorted, disjoint ranges of the cover of \a r; a closed cover may repeat a value.
        Pool<std::pair<int, int>>
        cover_ranges(const Store& s, const CountGlobalRecord& r) {
            Pool<std::pair<int, int>> result;
            const std::uint32_t first = cover_first(r);
            for (std::uint32_t i = 0; i < r.auxiliary_count; i++) {
                int value = s.globals->count_globals.values[first + i];
                if (!result.empty() && value <= result.back().second)
                    continue;
                if (!result.empty() && value == result.back().second + 1)
                    result.back().second = value;
                else
                    result.emplace_back(value, value);
            }
            return result;
        }

        /**
         * Append to \a added the values outside \a values that the variables
         * of the open bounds record \a r can take, stopping once there are
         * more than r.variable_count of them.
         */
        void
        open_cover_additions(const Store& s, const CountGlobalRecord& r, std::span<const int> values,
                             Pool<int>& added) {
            const CountGlobalPools& old = s.globals->count_globals;
            const std::size_t cap = r.variable_count;
            Pool<std::pair<int, int>> domain_union;
            domain_union.reserve(r.variable_count);
            for (std::uint32_t i = 0; i < r.variable_count; i++) {
                const IntDomain& domain = s.int_domains[old.variables[r.variable_first + i]];
                domain_union.emplace_back(domain.min, domain.max);
            }
            std::ranges::sort(domain_union);
            Pool<std::pair<int, int>> merged;
            for (const auto& domain : domain_union) {
                if (!merged.empty() && (merged.back().second == std::numeric_limits<int>::max() ||
                                        domain.first <= merged.back().second + 1))
                    merged.back().second = std::max(merged.back().second, domain.second);
                else
                    merged.push_back(domain);
            }
            std::size_t cover_position = 0;
            for (const auto& domain : merged) {
                int candidate = domain.first;
                bool exhausted = false;
                while (cover_position < values.size() && values[cover_position] < candidate)
                    cover_position++;
                for (; cover_position < values.size(); cover_position++) {
                    const int covered = values[cover_position];
                    if (covered < candidate)
                        continue;
                    if (covered > domain.second)
                        break;
                    while (candidate < covered && added.size() <= cap) {
                        added.push_back(candidate);
                        if (candidate == std::numeric_limits<int>::max())
                            break;
                        candidate++;
                    }
                    if (covered == std::numeric_limits<int>::max()) {
                        exhausted = true;
                        break;
                    }
                    candidate = covered + 1;
                }
                while (!exhausted && candidate <= domain.second && added.size() <= cap) {
                    added.push_back(candidate);
                    if (candidate == std::numeric_limits<int>::max())
                        break;
                    candidate++;
                }
                if (added.size() > cap)
                    break;
            }
        }

        /// Rewrites the count globals of a store and rebuilds the kept records.
        class CountGlobalLegalizer {
        public:
            explicit CountGlobalLegalizer(Store& s) : s(s), out(s, "count-global") {}

            /// Rewrite every count global and install the result.
            void
            run() {
                ensure_module(s.core);
                ensure_module(s.lookups);
                out.reserve_operations(s.operations.size());
                for (const Operation& operation : s.operations)
                    legalize(operation);
                compilation_check();
                out.commit([&]() noexcept { s.globals->count_globals = std::move(globals); });
            }

        private:
            Store& s;
            LegalizeEmitter out;
            /// The kept records and their data.
            CountGlobalPools globals;

            /// Copy \a r to the kept records and return its index there.
            std::uint32_t
            retain(CountGlobalRecord r) {
                out.room(globals.records.size(), 1, "record");
                out.room(globals.variables.size(), r.variable_count, "variable");
                const CountGlobalPools& old = s.globals->count_globals;
                r.variable_first =
                    LegalizeEmitter::copy_span(globals.variables, old.variables, r.variable_first, r.variable_count);
                r.presence_first = 0;
                if (r.kind == CountGlobalKind::Gcc) {
                    out.room(globals.auxiliaries.size(), r.auxiliary_count, "auxiliary");
                    out.room(globals.values.size(), r.auxiliary_count, "value");
                    r.auxiliary_first = LegalizeEmitter::copy_span(globals.auxiliaries, old.auxiliaries,
                                                                   r.auxiliary_first, r.auxiliary_count);
                    r.result = LegalizeEmitter::copy_span(globals.values, old.values, r.result, r.auxiliary_count);
                } else if (r.kind == CountGlobalKind::Among || r.kind == CountGlobalKind::CountMatches) {
                    out.room(globals.values.size(), r.auxiliary_count, "value");
                    r.auxiliary_first =
                        LegalizeEmitter::copy_span(globals.values, old.values, r.auxiliary_first, r.auxiliary_count);
                } else if (r.kind == CountGlobalKind::GccBounds) {
                    out.room(globals.values.size(), r.auxiliary_count, "value");
                    out.room(globals.bounds.size(), 2U * r.auxiliary_count, "bound");
                    r.auxiliary_first =
                        LegalizeEmitter::copy_span(globals.values, old.values, r.auxiliary_first, r.auxiliary_count);
                    r.value = LegalizeEmitter::copy_span(globals.bounds, old.bounds, r.value, 2U * r.auxiliary_count);
                } else if (r.kind == CountGlobalKind::GccSets) {
                    out.room(globals.sets.size(), r.auxiliary_count, "cardinality set");
                    out.room(globals.values.size(), r.auxiliary_count, "value");
                    r.auxiliary_first =
                        LegalizeEmitter::copy_span(globals.sets, old.sets, r.auxiliary_first, r.auxiliary_count);
                    r.value = LegalizeEmitter::copy_span(globals.values, old.values, r.value, r.auxiliary_count);
                }
                const std::uint32_t index = next_index(globals.records);
                globals.records.push_back(r);
                compilation_check();
                return index;
            }

            /**
             * Keep the open bounds record \a r over \a values extended by
             * \a added with bounds 0..n. The cover then holds every value the
             * variables can take, so the record is closed.
             */
            std::uint32_t
            retain_open_bounds(CountGlobalRecord r, std::span<const int> values, std::span<const int> added) {
                out.room(globals.records.size(), 1, "record");
                out.room(globals.variables.size(), r.variable_count, "variable");
                out.room(globals.values.size(), values.size() + added.size(), "value");
                out.room(globals.bounds.size(), 2U * (values.size() + added.size()), "bound");
                const CountGlobalPools& old = s.globals->count_globals;
                const std::uint32_t old_bound_first = r.value;
                r.variable_first =
                    LegalizeEmitter::copy_span(globals.variables, old.variables, r.variable_first, r.variable_count);
                r.auxiliary_first = next_index(globals.values);
                r.value = next_index(globals.bounds);
                std::size_t original = 0, extra = 0;
                while (original < values.size() || extra < added.size()) {
                    const bool take_original =
                        extra == added.size() || (original < values.size() && values[original] < added[extra]);
                    if (take_original) {
                        globals.values.push_back(values[original]);
                        globals.bounds.push_back(old.bounds[old_bound_first + 2U * original]);
                        globals.bounds.push_back(old.bounds[old_bound_first + 2U * original + 1U]);
                        original++;
                    } else {
                        globals.values.push_back(added[extra++]);
                        globals.bounds.push_back(0);
                        globals.bounds.push_back(count_global_width(r.variable_count));
                    }
                }
                r.auxiliary_count = static_cast<std::uint32_t>(values.size() + added.size());
                r.presence_first = 0;
                r.flags |= CountGlobalFlag::closed;
                const std::uint32_t index = next_index(globals.records);
                globals.records.push_back(r);
                compilation_check();
                return index;
            }

            /**
             * Append \a variable in \a ranges, a sorted, disjoint sequence of
             * (min,max) pairs, reified by \a control in \a mode, or posted
             * when \a control is no_control.
             */
            template <class Ranges>
            void
            append_membership(std::uint32_t variable, const Ranges& ranges, std::uint32_t control, ReifyMode mode,
                              unsigned char ipl) {
                LookupModule& lookups = *s.lookups;
                const std::size_t range_count = static_cast<std::size_t>(ranges.size());
                out.room(lookups.variables.size(), 1, "domain variable");
                out.room(lookups.tuples.size(), 2 * range_count, "domain tuple");
                out.room(lookups.tables.size(), 1, "domain record");
                out.room(out.operations().size(), 1, "operation");
                const std::uint32_t vf = next_index(lookups.variables);
                const std::uint32_t tf = next_index(lookups.tuples);
                lookups.variables.push_back(variable);
                for (const auto& range : ranges) {
                    lookups.tuples.push_back(range.first);
                    lookups.tuples.push_back(range.second);
                }
                const bool controlled = control != no_control;
                const std::uint32_t qi = next_index(lookups.tables);
                lookups.tables.push_back({vf,
                                          1,
                                          tf,
                                          static_cast<std::uint32_t>(2 * range_count),
                                          next_index(lookups.table_presences),
                                          0,
                                          controlled ? control : 0U,
                                          controlled && mode == RM_IMP ? ModelDetail::TableOpcode::IntInImp
                                          : controlled                 ? ModelDetail::TableOpcode::IntInReif
                                                                       : ModelDetail::TableOpcode::IntIn,
                                          ModelTableKind::IntegerDomain,
                                          static_cast<unsigned char>(mode),
                                          static_cast<unsigned char>(controlled ? 2U : 0U),
                                          ipl,
                                          0,
                                          {0, 0}});
                out.emit(qi, OperationKind::Table);
                compilation_check();
            }

            /// Append a fresh integer that takes exactly the values of cardinality set \a c.
            std::uint32_t
            append_cardinality(const IntSet& c, unsigned char ipl) {
                const bool empty = c.size() == 0;
                const std::uint32_t variable = fresh_int(out, empty ? IntDomain{0, 0} : IntDomain{c.min(), c.max()});
                if (empty) {
                    const LinearTerm term{variable, 1};
                    emit_linear(out, std::span<const LinearTerm>(&term, 1), IRT_NQ, 0, ipl);
                } else if (c.ranges() > 1) {
                    Pool<std::pair<int, int>> set_ranges;
                    for (IntSetRanges i(c); i(); ++i)
                        set_ranges.push_back({i.min(), i.max()});
                    append_membership(variable, set_ranges, no_control, RM_EQV, ipl);
                }
                return variable;
            }

            /// Append b <-> \a variable = cover value \a cover_index of \a r over a fresh b and return b.
            std::uint32_t
            append_equal(std::uint32_t variable, const CountGlobalRecord& r, std::uint32_t cover_index) {
                const std::uint32_t result = fresh_bool(out);
                LinearTerm terms[2] = {{variable, 1}, {r.value, -1}};
                std::span<const LinearTerm> add(terms, 1);
                int right = 0;
                if (r.kind == CountGlobalKind::Count) {
                    if (r.flags & 1U)
                        right = static_cast<std::int32_t>(r.value);
                    else
                        add = terms;
                } else {
                    right = s.globals->count_globals.values[cover_first(r) + cover_index];
                }
                emit_reified(out, add, IRT_EQ, right, r.ipl, result, RM_EQV);
                return result;
            }

            /// Append a fresh 0..1 integer channelled to \a boolean and return it.
            std::uint32_t
            append_channel(std::uint32_t boolean, unsigned char ipl) {
                const std::uint32_t integer = fresh_int(out, IntDomain{0, 1});
                Pool<BoolIntRecord>& bool_ints = s.core->bool_ints;
                out.room(bool_ints.size(), 1, "channel");
                out.room(out.operations().size(), 1, "operation");
                const std::uint32_t qi = next_index(bool_ints);
                bool_ints.push_back({boolean, integer, static_cast<unsigned char>(BoolIntOpcode::Channel), 0, ipl, 0});
                out.emit(qi, OperationKind::Channel);
                compilation_check();
                return integer;
            }

            /// Append a 0..1 integer for \a present and \a member and return it.
            std::uint32_t
            append_active(std::uint32_t present, std::uint32_t member, unsigned char ipl) {
                const std::uint32_t active = fresh_bool(out);
                emit_clause(out, {present}, {active}, ipl);
                emit_clause(out, {member}, {active}, ipl);
                emit_clause(out, {active}, {present, member}, ipl);
                return append_channel(active, ipl);
            }

            /// Keep the open global cardinality record \a r of \a operation, or split it into counts.
            void
            legalize_open_gcc(Operation operation, const CountGlobalRecord& r) {
                if (r.kind == CountGlobalKind::Gcc) {
                    operation.index = retain(r);
                    out.keep(operation);
                    return;
                }
                const CountGlobalPools& old = s.globals->count_globals;
                const std::span<const int> values(old.values.data() + r.auxiliary_first, r.auxiliary_count);
                Pool<int> added;
                open_cover_additions(s, r, values, added);
                if (added.size() <= r.variable_count) {
                    operation.index = retain_open_bounds(r, values, added);
                    out.keep(operation);
                    compilation_check();
                    return;
                }
                for (std::uint32_t c = 0; c < r.auxiliary_count; c++) {
                    out.room(s.int_domains.size(), 1, "integer variable");
                    const std::uint32_t result =
                        out.fresh_int(IntDomain{old.bounds[r.value + 2U * c], old.bounds[r.value + 2U * c + 1U]});
                    CountGlobalRecord count_record = r;
                    count_record.kind = CountGlobalKind::Count;
                    count_record.auxiliary_first = 0;
                    count_record.auxiliary_count = 0;
                    count_record.value = static_cast<std::uint32_t>(values[c]);
                    count_record.result = result;
                    count_record.relation = static_cast<unsigned char>(IRT_EQ);
                    count_record.flags = 1U;
                    out.room(out.operations().size(), 1, "operation");
                    out.emit(retain(count_record), OperationKind::CountGlobal);
                    compilation_check();
                }
            }

            /// Decompose the optional record \a r into channelled memberships and linears.
            void
            legalize_optional(const CountGlobalRecord& r) {
                const CountGlobalPools& old = s.globals->count_globals;
                const auto ranges = cover_ranges(s, r);
                const std::uint32_t cover_count =
                    (r.kind == CountGlobalKind::Count || r.kind == CountGlobalKind::Among) ? 1U : r.auxiliary_count;
                if ((r.flags & 16U))
                    for (std::uint32_t i = 0; i < r.variable_count; i++)
                        append_membership(old.variables[r.variable_first + i], ranges,
                                          old.presences[r.presence_first + i], RM_IMP, r.ipl);
                Pool<LinearTerm> add;
                add.reserve(r.variable_count + 1);
                for (std::uint32_t c = 0; c < cover_count; c++) {
                    add.clear();
                    for (std::uint32_t i = 0; i < r.variable_count; i++) {
                        const std::uint32_t variable = old.variables[r.variable_first + i];
                        std::uint32_t member;
                        if (r.kind == CountGlobalKind::Among) {
                            member = fresh_bool(out);
                            append_membership(variable, ranges, member, RM_EQV, r.ipl);
                        } else {
                            member = append_equal(variable, r, c);
                        }
                        add.push_back({append_active(old.presences[r.presence_first + i], member, r.ipl), 1});
                    }
                    if (r.kind == CountGlobalKind::Gcc)
                        add.push_back({old.auxiliaries[r.auxiliary_first + c], -1});
                    else if (r.kind == CountGlobalKind::GccSets)
                        add.push_back({append_cardinality(old.sets[r.auxiliary_first + c], r.ipl), -1});
                    else if ((r.kind == CountGlobalKind::Count || r.kind == CountGlobalKind::Among) && !(r.flags & 2U))
                        add.push_back({r.result, -1});
                    if (r.kind == CountGlobalKind::GccBounds) {
                        emit_linear(out, add, IRT_GQ, old.bounds[r.value + 2 * c], r.ipl);
                        emit_linear(out, add, IRT_LQ, old.bounds[r.value + 2 * c + 1], r.ipl);
                    } else {
                        const int right = (r.kind != CountGlobalKind::Gcc && (r.flags & 2U))
                                              ? static_cast<std::int32_t>(r.result)
                                              : 0;
                        emit_linear(out, add, static_cast<IntRelType>(r.relation), right, r.ipl);
                    }
                }
            }

            /// Replace the reified record \a r of \a operation by a count into a fresh actual.
            void
            legalize_reified(Operation operation, CountGlobalRecord r) {
                const CountGlobalRecord source = r;
                const unsigned char mode = (r.flags >> 3U) & 3U;
                const unsigned char literal = r.flags >> 6U;
                if (literal && ((mode == std::to_underlying(RM_IMP) && literal == 1) ||
                                (mode == std::to_underlying(RM_RIMP) && literal == 2)))
                    return;
                const int variable_count = count_global_width(r.variable_count);
                out.room(s.int_domains.size(), 1, "actual variable");
                const std::uint32_t actual = out.fresh_int(IntDomain{0, variable_count});
                compilation_check();
                const std::uint32_t control = r.auxiliary_first;
                r.auxiliary_first = 0;
                r.result = actual;
                r.relation = static_cast<unsigned char>(IRT_EQ);
                // Keep a constant value and the presences; the result is now actual.
                r.flags = static_cast<unsigned char>(r.flags & (1U | 32U));
                operation.index = retain(r);
                out.keep(operation);
                compilation_check();
                out.room(s.linear_terms.size(), (r.flags & 2U) ? 1 : 2, "linear term");
                out.room(s.linears.size(), 1, "linear");
                out.room(s.core->reifications.size(), 1, "reification");
                const LinearTerm terms[] = {{actual, 1}, {source.result, -1}};
                const bool constant = (source.flags & 2U) != 0;
                const int right = constant ? static_cast<std::int32_t>(source.result) : 0;
                const IntRelType relation = literal == 1 ? complement(static_cast<IntRelType>(source.relation))
                                                         : static_cast<IntRelType>(source.relation);
                const std::uint32_t linear =
                    out.append_linear(std::span<const LinearTerm>(terms, constant ? 1 : 2), relation, right, r.ipl);
                if (literal) {
                    out.emit(linear, OperationKind::Linear);
                    compilation_check();
                    return;
                }
                out.emit(out.append_reified(linear, control, static_cast<ReifyMode>(mode)), OperationKind::Reified);
                compilation_check();
            }

            /// Legalize \a operation.
            void
            legalize(const Operation& operation) {
                if (operation.kind != OperationKind::CountGlobal) {
                    out.keep(operation);
                    return;
                }
                const CountGlobalRecord r = s.globals->count_globals.records[operation.index];
                const bool optional = (r.flags & 32U) != 0;
                const bool open_gcc =
                    !(r.flags & 16U) && (r.kind == CountGlobalKind::Gcc || r.kind == CountGlobalKind::GccBounds);
                if (open_gcc && !optional) {
                    legalize_open_gcc(operation, r);
                } else if (optional) {
                    legalize_optional(r);
                } else if (!(r.flags & 4U)) {
                    Operation kept = operation;
                    kept.index = retain(r);
                    out.keep(kept);
                } else {
                    legalize_reified(operation, r);
                }
            }
        };

    } // namespace

    /*
     * Rewrite the count records that native posting cannot take. An open
     * GccBounds cover is closed with the outside values when there are at
     * most n of them, else split into one count per cover value. An optional
     * record becomes one linear per cover value over channels
     * a[i] <-> present[i] & x[i] matches. A reified record counts into a
     * fresh result that a reified linear relates. Others are kept.
     */
    void
    legalize_count_globals(Store& s) {
        if (!s.globals || s.globals->count_globals.records.empty())
            return;
        CountGlobalLegalizer(s).run();
    }

    namespace {

        /// Whether x - y fits the integer limits for every x of \a domain.
        bool
        count_match_fits(const IntDomain& domain, int y) {
            return Int::Limits::valid(y) && Int::Limits::valid(static_cast<long long>(domain.min) - y) &&
                   Int::Limits::valid(static_cast<long long>(domain.max) - y);
        }

        /// Whether x can take the value \a y for some x of \a domain.
        bool
        count_match_possible(const IntDomain& domain, int y) {
            return Int::Limits::valid(y) && domain.min <= y && y <= domain.max;
        }

        /// Whether \a op is a count-matches record that needs a rewrite.
        bool
        rewrites_count_matches(const Store& s, const Operation& op) {
            return op.kind == OperationKind::CountGlobal &&
                   s.globals->count_globals.records[op.index].kind == CountGlobalKind::CountMatches &&
                   count_matches_needs_rewrite(s, s.globals->count_globals.records[op.index]);
        }

    } // namespace

    bool
    count_matches_needs_rewrite(const Store& s, const CountGlobalRecord& r) {
        const CountGlobalPools& g = s.globals->count_globals;
        for (std::uint32_t i = 0; i < r.variable_count; i++)
            if (!count_match_fits(s.int_domains[g.variables[r.variable_first + i]], g.values[r.auxiliary_first + i]))
                return true;
        return false;
    }

    /**
     * Rewrite every count-matches record whose offsets the native propagator
     * cannot hold into b[i] = (x[i] = y[i]) for each y[i] that x[i] can take,
     * and sum(b) relation result. Other positions never match and contribute
     * nothing.
     */
    void
    legalize_count_matches(Store& s) {
        if (!s.globals)
            return;
        std::size_t matches = 0, records = 0;
        for (const Operation& op : s.operations)
            if (rewrites_count_matches(s, op)) {
                const CountGlobalRecord& r = s.globals->count_globals.records[op.index];
                const CountGlobalPools& g = s.globals->count_globals;
                for (std::uint32_t i = 0; i < r.variable_count; i++)
                    if (count_match_possible(s.int_domains[g.variables[r.variable_first + i]],
                                             g.values[r.auxiliary_first + i]))
                        matches++;
                records++;
            }
        if (!records)
            return;
        CoreModule& core = ensure_module(s.core);
        LegalizeEmitter out(s);
        const char* const subject = "count-matches-legalization";
        out.room(s.bool_domains.size(), matches, subject);
        out.room(s.linear_terms.size(), matches, subject);
        out.room(s.linears.size(), matches, subject);
        out.room(core.reifications.size(), matches, subject);
        out.room(core.bool_linear_terms.size(), matches, subject);
        out.room(core.bool_linears.size(), records, subject);
        out.room(s.operations.size(), matches + records, subject);
        out.reserve_operations(s.operations.size() + matches);
        reserve_auxiliaries(s.bool_domains, s.bool_retained, matches);
        s.linear_terms.reserve(s.linear_terms.size() + matches);
        s.linears.reserve(s.linears.size() + matches);
        core.reifications.reserve(core.reifications.size() + matches);
        core.bool_linear_terms.reserve(core.bool_linear_terms.size() + matches);
        core.bool_linears.reserve(core.bool_linears.size() + records);
        compilation_check();
        for (const Operation& op : s.operations) {
            if (!rewrites_count_matches(s, op)) {
                out.keep(op);
                continue;
            }
            const CountGlobalRecord r = s.globals->count_globals.records[op.index];
            const CountGlobalPools& g = s.globals->count_globals;
            const std::uint32_t terms = next_index(core.bool_linear_terms);
            for (std::uint32_t i = 0; i < r.variable_count; i++) {
                const std::uint32_t x = g.variables[r.variable_first + i];
                const int y = g.values[r.auxiliary_first + i];
                if (!count_match_possible(s.int_domains[x], y))
                    continue;
                const std::uint32_t match = out.fresh_bool();
                const std::uint32_t linear = out.append_linear({{x, 1}}, IRT_EQ, y, r.ipl);
                out.emit(out.append_reified(linear, match, RM_EQV), OperationKind::Reified);
                core.bool_linear_terms.push_back({match, 1});
            }
            const bool variable_result = !(r.flags & CountGlobalFlag::constant_result);
            const std::uint32_t sum = next_index(core.bool_linears);
            core.bool_linears.push_back({terms,
                                         next_index(core.bool_linear_terms) - terms,
                                         0,
                                         r.relation,
                                         static_cast<unsigned char>(RM_EQV),
                                         0,
                                         r.ipl,
                                         0,
                                         static_cast<unsigned char>(variable_result),
                                         {0, 0},
                                         static_cast<int>(r.result)});
            out.emit(sum, OperationKind::BoolLinear);
        }
        out.commit();
    }

    /*
     * A network flow becomes one linear per node, the flow on its outgoing
     * arcs minus the flow on its incoming arcs equals its balance, and with
     * a cost the linear sum(weight[a]*flow[a]) = cost.
     */
    void
    legalize_network_flows(Store& s) {
        if (!s.graphs || s.graphs->flows.records.empty())
            return;
        LegalizeEmitter out(s, "network-flow");
        out.reserve_operations(s.operations.size());
        for (const Operation& operation : s.operations) {
            if (operation.kind != OperationKind::NetworkFlow) {
                out.keep(operation);
                continue;
            }
            const auto& r = s.graphs->flows.records[operation.index];
            Pool<std::size_t> offsets(static_cast<std::size_t>(r.balance_count) + 1, 0);
            for (std::uint32_t i = 0; i < r.arc_count; i++) {
                ++offsets[static_cast<std::size_t>(s.graphs->flows.from[r.arc_first + i])];
                ++offsets[static_cast<std::size_t>(s.graphs->flows.to[r.arc_first + i])];
            }
            std::size_t sum = 0;
            for (std::size_t node = 1; node < offsets.size(); node++) {
                const std::size_t count = offsets[node];
                offsets[node] = sum;
                sum += count;
            }
            Pool<std::size_t> cursor = offsets;
            Pool<LinearTerm> incidence(sum);
            for (std::uint32_t i = 0; i < r.arc_count; i++) {
                const std::uint32_t variable = s.graphs->flows.variables[r.arc_first + i];
                const std::size_t from = static_cast<std::size_t>(s.graphs->flows.from[r.arc_first + i]);
                const std::size_t to = static_cast<std::size_t>(s.graphs->flows.to[r.arc_first + i]);
                incidence[cursor[from]++] = {variable, 1};
                incidence[cursor[to]++] = {variable, -1};
            }
            for (std::uint32_t node = 1; node <= r.balance_count; node++) {
                const std::span<const LinearTerm> row(incidence.data() + offsets[node], cursor[node] - offsets[node]);
                emit_linear(out, row, IRT_EQ, s.graphs->flows.balances[r.balance_first + node - 1], r.ipl);
            }
            if (r.flags & 1U) {
                Pool<LinearTerm> row;
                row.reserve(static_cast<std::size_t>(r.arc_count) + 1);
                for (std::uint32_t i = 0; i < r.arc_count; i++)
                    row.push_back(
                        {s.graphs->flows.variables[r.arc_first + i], s.graphs->flows.weights[r.weight_first + i]});
                row.push_back({r.cost, -1});
                emit_linear(out, row, IRT_EQ, 0, r.ipl);
            }
        }
        compilation_check();
        out.commit();
    }

    namespace {

        /**
         * Append the linear sum(\a terms) \a relation \a right of an array
         * update, reified by \a control in \a mode unless it is no_control.
         */
        void
        append_update_linear(LegalizeEmitter& out, std::initializer_list<LinearTerm> terms, IntRelType relation,
                             int right, unsigned char ipl, std::uint32_t control = no_control,
                             ReifyMode mode = RM_IMP) {
            const std::span<const LinearTerm> row(terms.begin(), terms.size());
            if (control == no_control)
                emit_linear(out, row, relation, right, ipl);
            else
                emit_reified(out, row, relation, right, ipl, control, mode);
        }

        /// Append the Boolean linear sum(\a terms) \a relation \a right of an array update.
        void
        append_update_bool_linear(LegalizeEmitter& out, std::span<const BoolLinearTerm> terms, IntRelType relation,
                                  int right, unsigned char ipl) {
            const CoreModule& core = *out.store().core;
            out.room(core.bool_linear_terms.size(), terms.size(), "Boolean term");
            out.room(core.bool_linears.size(), 1, "Boolean linear");
            emit_operation(out, out.append_bool_linear(terms, relation, right, ipl), OperationKind::BoolLinear);
        }
        void
        append_update_bool_linear(LegalizeEmitter& out, std::initializer_list<BoolLinearTerm> terms,
                                  IntRelType relation, int right, unsigned char ipl) {
            append_update_bool_linear(out, std::span<const BoolLinearTerm>(terms.begin(), terms.size()), relation,
                                      right, ipl);
        }

        /// Append result = array[index + offset] over the \a n variables of \a array.
        void
        append_update_element(LegalizeEmitter& out, const std::uint32_t* array, std::uint32_t n, std::uint32_t index,
                              std::uint32_t result, int offset, unsigned char ipl) {
            LookupModule& lookups = *out.store().lookups;
            out.room(lookups.variables.size(), n, "element variable");
            out.room(lookups.elements.size(), 1, "element record");
            const std::uint32_t first = next_index(lookups.variables);
            lookups.variables.append(array, array + n);
            const std::uint32_t element = next_index(lookups.elements);
            lookups.elements.push_back(
                {first, n, index, result, offset, ModelElementPayloadKind::IntVariables, ipl, 0, 0});
            emit_operation(out, element, OperationKind::Element);
        }

    } // namespace

    /*
     * An array update out = in with value[k] written at position[k] becomes,
     * for each index j, match[k] <-> position[k] = j, a flag hit[j] that
     * some write matches, and out[j] != in[j] -> hit[j]. Write adds
     * match[0] -> out[j] = value[0], writes posts out[position[k]] = value[k]
     * as an element, and in writes_seq the last matching write wins.
     */
    void
    legalize_array_updates(Store& s) {
        if (!s.globals || s.globals->array_updates.records.empty())
            return;
        ensure_module(s.lookups);
        ensure_module(s.core);
        LegalizeEmitter out(s, "array-update");
        out.reserve_operations(s.operations.size());
        compilation_check();
        // Scratch for the write matches at one index and the row bounding its hit.
        Pool<std::uint32_t> matches;
        Pool<BoolLinearTerm> hit_terms;
        for (const auto& op : s.operations) {
            if (op.kind != OperationKind::ArrayUpdate) {
                out.room(out.operations().size(), 1, "operation");
                out.keep(op);
                compilation_check();
                continue;
            }
            const auto& r = s.globals->array_updates.records[op.index];
            const auto* pool = s.globals->array_updates.variables.data() + r.variable_first;
            const auto n = r.input_count, m = r.update_count;
            const auto* input = pool;
            const auto* positions = input + n;
            const auto* values = positions + m;
            const auto* output = values + m;
            if (r.kind == ArrayUpdateKind::Writes && m && !n) {
                append_update_linear(out, {}, IRT_EQ, 1, r.ipl);
                continue;
            }
            if (r.kind == ArrayUpdateKind::Writes && m) {
                const int last = static_cast<int>(static_cast<long long>(r.offset) + n - 1U);
                for (std::uint32_t k = 0; k < m; k++) {
                    append_update_linear(out, {{positions[k], 1}}, IRT_GQ, r.offset, r.ipl);
                    append_update_linear(out, {{positions[k], 1}}, IRT_LQ, last, r.ipl);
                    if (r.kind == ArrayUpdateKind::Writes)
                        append_update_element(out, output, n, positions[k], values[k], -r.offset, r.ipl);
                }
            }
            for (std::uint32_t j = 0; j < n; j++) {
                if (!m) {
                    append_update_linear(out, {{output[j], 1}, {input[j], -1}}, IRT_EQ, 0, r.ipl);
                    continue;
                }
                matches.clear();
                for (std::uint32_t k = 0; k < m; k++) {
                    const std::uint32_t match = fresh_bool(out);
                    matches.push_back(match);
                    append_update_linear(out, {{positions[k], 1}}, IRT_EQ, r.offset + static_cast<int>(j), r.ipl, match,
                                         RM_EQV);
                }
                std::uint32_t hit;
                if (r.kind != ArrayUpdateKind::WritesSeq) {
                    if (r.kind == ArrayUpdateKind::Write)
                        append_update_linear(out, {{output[j], 1}, {values[0], -1}}, IRT_EQ, 0, r.ipl, matches[0],
                                             RM_IMP);
                    hit = fresh_bool(out);
                    hit_terms.clear();
                    hit_terms.push_back({hit, 1});
                    for (auto b : matches)
                        hit_terms.push_back({b, -1});
                    append_update_bool_linear(out, hit_terms, IRT_LQ, 0, r.ipl);
                    for (auto b : matches)
                        append_update_bool_linear(out, {{hit, 1}, {b, -1}}, IRT_GQ, 0, r.ipl);
                } else {
                    std::uint32_t seen_before = fresh_bool(out, BoolDomain{0, 0});
                    for (std::uint32_t kk = m; kk--;) {
                        const std::uint32_t win = fresh_bool(out);
                        append_update_bool_linear(out, {{win, 1}, {matches[kk], -1}}, IRT_LQ, 0, r.ipl);
                        append_update_bool_linear(out, {{win, 1}, {seen_before, 1}}, IRT_LQ, 1, r.ipl);
                        append_update_bool_linear(out, {{win, 1}, {matches[kk], -1}, {seen_before, 1}}, IRT_GQ, 0,
                                                  r.ipl);
                        append_update_linear(out, {{output[j], 1}, {values[kk], -1}}, IRT_EQ, 0, r.ipl, win, RM_IMP);
                        const std::uint32_t next = fresh_bool(out);
                        append_update_bool_linear(out, {{next, 1}, {seen_before, -1}}, IRT_GQ, 0, r.ipl);
                        append_update_bool_linear(out, {{next, 1}, {matches[kk], -1}}, IRT_GQ, 0, r.ipl);
                        append_update_bool_linear(out, {{next, 1}, {seen_before, -1}, {matches[kk], -1}}, IRT_LQ, 0,
                                                  r.ipl);
                        seen_before = next;
                    }
                    hit = seen_before;
                }
                const std::uint32_t changed = fresh_bool(out);
                append_update_linear(out, {{output[j], 1}, {input[j], -1}}, IRT_NQ, 0, r.ipl, changed, RM_EQV);
                append_update_bool_linear(out, {{changed, 1}, {hit, -1}}, IRT_LQ, 0, r.ipl);
            }
        }
        compilation_check();
        out.commit([&]() noexcept { s.globals->array_updates = ArrayUpdatePools(); });
    }

    namespace {

        /// Append r.variables <=lex action(r.variables) as an order record and its operation.
        void
        append_symmetry_order(LegalizeEmitter& out, const SymmetryRecord& r, std::span<const std::uint32_t> action) {
            Store& s = out.store();
            OrderPools& o = s.globals->orders;
            const char* const subject = "static symmetry";
            out.room(o.integers.size(), 2 * static_cast<std::uint64_t>(action.size()), subject);
            out.room(o.records.size(), 1, subject);
            out.room(out.operations().size(), 1, subject);
            const std::uint32_t first = next_index(o.integers);
            for (std::uint32_t i = 0; i < r.variable_count; i++)
                o.integers.push_back(s.globals->symmetries.variables[r.variable_first + i]);
            const std::uint32_t second = next_index(o.integers);
            for (std::uint32_t i : action)
                o.integers.push_back(s.globals->symmetries.variables[r.variable_first + i]);
            const std::uint32_t index = next_index(o.records);
            o.records.push_back({first, r.variable_count, second, r.variable_count, second + r.variable_count, 0, 0, 0,
                                 0, OrderOpcode::LexLessEqual, OrderKind::Integer, 0, r.ipl});
            out.emit(index, OperationKind::Order);
        }

    } // namespace

    /*
     * A symmetry over x becomes x <=lex sigma(x) for each distinct
     * non-identity action sigma: the seven rotations and reflections of a
     * square grid, or for permutation rows p and q the composition of q
     * with the inverse of p.
     */
    void
    legalize_static_symmetry(Store& s) {
        if (!s.globals || s.globals->symmetries.records.empty())
            return;
        LegalizeEmitter out(s);
        out.reserve_operations(s.operations.size());
        // Scratch for one action and the inverse of one permutation row.
        Pool<std::uint32_t> a, inverse;
        for (const auto& operation : s.operations) {
            if (operation.kind != OperationKind::Symmetry) {
                out.keep(operation);
                continue;
            }
            assert(operation.index < s.globals->symmetries.records.size());
            const auto& r = s.globals->symmetries.records[operation.index];
            SequenceSet<std::uint32_t> actions;
            if (r.square) {
                const std::uint32_t d = r.width;
                for (unsigned int k = 1; k < 8; k++) {
                    a.clear();
                    for (std::uint32_t y = 0; y < d; y++)
                        for (std::uint32_t x = 0; x < d; x++) {
                            std::uint32_t xx = 0, yy = 0;
                            switch (k) {
                            case 1:
                                xx = d - 1 - y;
                                yy = x;
                                break;
                            case 2:
                                xx = d - 1 - x;
                                yy = d - 1 - y;
                                break;
                            case 3:
                                xx = y;
                                yy = d - 1 - x;
                                break;
                            case 4:
                                xx = d - 1 - x;
                                yy = y;
                                break;
                            case 5:
                                xx = x;
                                yy = d - 1 - y;
                                break;
                            case 6:
                                xx = y;
                                yy = x;
                                break;
                            default:
                                xx = d - 1 - y;
                                yy = d - 1 - x;
                                break;
                            }
                            a.push_back(yy * d + xx);
                        }
                    actions.insert(a);
                }
            } else {
                const std::uint32_t n = r.width;
                inverse.clear();
                inverse.resize(n);
                a.clear();
                a.resize(n);
                for (std::uint32_t i = 0; i < r.rows; i++) {
                    for (std::uint32_t j = 0; j < n; j++)
                        inverse[s.globals->symmetries.permutations[r.permutation_first + i * n + j]] = j;
                    for (std::uint32_t k = 0; k < r.rows; k++) {
                        bool identity = true;
                        for (std::uint32_t j = 0; j < n; j++) {
                            a[j] = s.globals->symmetries.permutations[r.permutation_first + k * n + inverse[j]];
                            identity &= a[j] == j;
                        }
                        if (!identity)
                            actions.insert(a);
                    }
                }
            }
            // The orders follow the lexicographic order of the actions.
            Pool<std::uint32_t> order(actions.size());
            for (std::size_t i = 0; i < order.size(); i++)
                order[i] = static_cast<std::uint32_t>(i);
            std::ranges::sort(order, [&](std::uint32_t x, std::uint32_t y) {
                return std::ranges::lexicographical_compare(actions[x], actions[y]);
            });
            for (std::uint32_t i : order)
                append_symmetry_order(out, r, actions[i]);
        }
        out.commit([&]() noexcept { s.globals->symmetries = SymmetryPools(); });
    }

    /*
     * sort_by(x, keys) = y becomes arg_sort(keys, p) over fresh p[i] in
     * 0..n-1, which replaces the record in place, followed by the elements
     * y[i] = x[p[i]].
     */
    void
    legalize_sort_by(Store& s) {
        if (!s.globals)
            return;
        SortByLegalizationSizes sizes = {s.int_domains.size(), s.globals->orders.integers.size(),
                                         s.lookups ? s.lookups->variables.size() : 0,
                                         s.lookups ? s.lookups->elements.size() : 0, s.operations.size()};
        bool found = false;
        for (const auto& op : s.operations) {
            if (op.kind != OperationKind::Order || s.globals->orders.records[op.index].opcode != OrderOpcode::SortBy)
                continue;
            found = true;
            sizes.add(s.globals->orders.records[op.index].count);
        }
        if (!found)
            return;
        // The precheck above covers every append, and the exact reserves
        // below make them allocation free, so nothing throws once the
        // records start to change.
        LegalizeEmitter out(s);
        out.reserve_operations(sizes.operations);
        reserve_auxiliaries(s.int_domains, s.int_retained, sizes.int_domains - s.int_domains.size());
        Pool<std::uint32_t>& integers = s.globals->orders.integers;
        integers.reserve(sizes.order_integers);
        ensure_module(s.lookups);
        s.lookups->variables.reserve(sizes.element_variables);
        s.lookups->elements.reserve(sizes.element_records);
        for (const Operation& op : s.operations) {
            if (op.kind != OperationKind::Order || s.globals->orders.records[op.index].opcode != OrderOpcode::SortBy) {
                out.keep(op);
                continue;
            }
            const OrderRecord r = s.globals->orders.records[op.index];
            const std::uint32_t qfirst = next_index(s.int_domains);
            for (std::uint32_t i = 0; i < r.count; i++)
                (void)out.fresh_int(IntDomain{0, static_cast<int>(r.count - 1)});
            const std::uint32_t pf = LegalizeEmitter::copy_span(integers, integers, r.first, r.count);
            const std::uint32_t sf = next_index(integers);
            for (std::uint32_t i = 0; i < r.count; i++)
                integers.push_back(qfirst + i);
            s.globals->orders.records[op.index] = {
                pf, r.count, sf, r.count, sf + r.count, 0, 0, 0, 0, OrderOpcode::ArgSort, OrderKind::Integer, 0, r.ipl};
            out.keep(op);
            const std::uint32_t payload =
                LegalizeEmitter::copy_span(s.lookups->variables, integers, r.second_first, r.second_count);
            for (std::uint32_t i = 0; i < r.count; i++) {
                const std::uint32_t element = next_index(s.lookups->elements);
                s.lookups->elements.push_back({payload, r.second_count, qfirst + i, integers[r.third_first + i], 0,
                                               ModelElementPayloadKind::IntVariables, r.ipl, 0, 0});
                out.emit(element, OperationKind::Element);
            }
        }
        out.commit();
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
