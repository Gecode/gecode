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

    namespace {

        /// Whether the literal-controlled reified linear \a record still constrains anything.
        bool
        keeps_literal_reification(const ReifiedRecord& record) {
            const bool value = record.literal == 2;
            const ReifyMode mode = static_cast<ReifyMode>(record.mode);
            return (mode == RM_EQV) || (mode == RM_IMP && value) || (mode == RM_RIMP && !value);
        }

        /// Copy linear \a old_index of \a s to \a terms and \a linears, complemented if \a negate.
        std::uint32_t
        copy_linear(const Store& s, Pool<LinearTerm>& terms, Pool<LinearRecord>& linears, std::uint32_t old_index,
                    bool negate) {
            LinearRecord record = s.linears[old_index];
            if (negate)
                record.relation = static_cast<unsigned char>(complement(static_cast<IntRelType>(record.relation)));
            record.first = LegalizeEmitter::copy_span(terms, s.linear_terms, record.first, record.count);
            const std::uint32_t index = next_index(linears);
            linears.push_back(record);
            return index;
        }

    } // namespace

    /*
     * A reified linear whose control is a literal b becomes a plain linear:
     * the linear itself for EQV or IMP with b = 1, and its complemented
     * relation for EQV or RIMP with b = 0. IMP with b = 0 and RIMP with b = 1
     * hold trivially and are dropped.
     */
    void
    legalize_reification(Store& s) {
        if (!s.core)
            return;
        const bool needed = std::ranges::any_of(s.operations, [&](const Operation& operation) {
            return operation.kind == OperationKind::Reified && s.core->reifications[operation.index].literal != 0;
        });
        if (!needed)
            return;

        LegalizeEmitter out(s);
        std::size_t retained_operations = 0, retained_linears = 0, retained_terms = 0, retained_reified = 0;
        for (const Operation& operation : s.operations) {
            std::uint32_t linear = 0;
            if (operation.kind == OperationKind::Linear) {
                linear = operation.index;
            } else if (operation.kind == OperationKind::Reified) {
                const ReifiedRecord& record = s.core->reifications[operation.index];
                if (record.literal && !keeps_literal_reification(record))
                    continue;
                linear = record.linear;
                retained_reified += record.literal == 0;
            } else {
                ++retained_operations;
                continue;
            }
            out.room(retained_linears, 1, "legalized reification");
            out.room(retained_terms, s.linears[linear].count, "legalized reification");
            ++retained_linears;
            ++retained_operations;
            retained_terms += s.linears[linear].count;
        }

        Pool<LinearTerm> terms;
        Pool<LinearRecord> linears;
        Pool<ReifiedRecord> reifications;
        terms.reserve(retained_terms);
        linears.reserve(retained_linears);
        out.reserve_operations(retained_operations);
        reifications.reserve(retained_reified);
        for (const Operation& operation : s.operations) {
            if (operation.kind == OperationKind::Linear) {
                Operation kept = operation;
                kept.index = copy_linear(s, terms, linears, operation.index, false);
                out.keep(kept);
                continue;
            }
            if (operation.kind != OperationKind::Reified) {
                out.keep(operation);
                continue;
            }
            const ReifiedRecord& reified = s.core->reifications[operation.index];
            if (reified.literal == 0) {
                ReifiedRecord record = reified;
                record.linear = copy_linear(s, terms, linears, record.linear, false);
                Operation kept = operation;
                kept.index = next_index(reifications);
                reifications.push_back(record);
                out.keep(kept);
                continue;
            }
            const bool value = reified.literal == 2;
            const ReifyMode mode = static_cast<ReifyMode>(reified.mode);
            if (!keeps_literal_reification(reified))
                continue;
            const bool negate = (mode == RM_EQV && !value) || (mode == RM_RIMP && !value);
            out.emit(copy_linear(s, terms, linears, reified.linear, negate), OperationKind::Linear, operation.flags);
        }
        out.commit([&]() noexcept {
            s.linear_terms.swap(terms);
            s.linears.swap(linears);
            s.core->reifications.swap(reifications);
        });
    }

    namespace {

        /**
         * The variable groups of a store, with each Boolean group followed by
         * a same-named integer group of the integers that its members'
         * Bool2Int records lower to. prepare() builds the new groups and
         * install() replaces the old ones without allocating.
         */
        class LoweredIntegerGroups {
        public:
            /// Build the rebuilt groups of \a s.
            void
            prepare(const Store& s) {
                if (!s.variable_metadata)
                    return;
                const std::uint32_t absent = std::numeric_limits<std::uint32_t>::max();
                Pool<std::uint32_t> lowered(s.bool_domains.size(), absent);
                for (const Operation& operation : s.operations) {
                    if (operation.kind != OperationKind::Bool2Int)
                        continue;
                    const BoolIntRecord& record = s.core->bool_ints[operation.index];
                    if ((record.operands & 3U) == 0 && record.boolean < lowered.size() &&
                        lowered[record.boolean] == absent)
                        lowered[record.boolean] = record.integer;
                }
                const Pool<VariableGroupRecord>& old = s.variable_metadata->groups;
                _groups.reserve(old.size() * 2U);
                for (const VariableGroupRecord& group : old) {
                    if (group.type != ModelVariableType::Boolean)
                        continue;
                    // The lowered integers are readable exactly when the Booleans are.
                    VariableGroupRecord booleans{group.name, ModelVariableType::Boolean, {}, group.readable};
                    VariableGroupRecord integers{group.name, ModelVariableType::Integer, {}, group.readable};
                    for (std::uint32_t variable : group.variables) {
                        const std::uint32_t mapped = variable < lowered.size() ? lowered[variable] : absent;
                        booleans.variables.push_back(variable);
                        if (mapped != absent)
                            integers.variables.push_back(mapped);
                    }
                    const bool has_integers = !integers.variables.empty();
                    _rebuilt.push_back(std::move(booleans));
                    if (has_integers)
                        _rebuilt.push_back(std::move(integers));
                    _counts.push_back(has_integers ? 2 : 1);
                }
                _prepared = true;
            }

            /// Replace the groups of \a s by the rebuilt ones.
            void
            // NOLINTNEXTLINE(bugprone-exception-escape): prepare() reserved _groups, so appends never allocate
            install(Store& s) noexcept {
                if (!_prepared)
                    return;
                std::size_t rebuilt = 0, count = 0;
                // _groups has room for every group, so the appends do not allocate.
                for (VariableGroupRecord& group : s.variable_metadata->groups) {
                    if (group.type != ModelVariableType::Boolean) {
                        _groups.push_back(std::move(group));
                        continue;
                    }
                    for (unsigned char i = 0; i < _counts[count]; i++)
                        _groups.push_back(std::move(_rebuilt[rebuilt++]));
                    count++;
                }
                s.variable_metadata->groups.swap(_groups);
            }

        private:
            Pool<VariableGroupRecord> _groups;
            /// The rebuilt groups of each Boolean group, in order.
            Pool<VariableGroupRecord> _rebuilt;
            /// How many rebuilt groups each Boolean group has.
            Pool<unsigned char> _counts;
            bool _prepared = false;
        };

    } // namespace

    /*
     * Each Bool2Int record x = b becomes a channel record between b and x,
     * and one over two equal literals is dropped. A Bool2Int over two
     * variables also records x as a view of b for lowering.
     */
    void
    legalize_bool2int(Store& s, Pool<Bool2IntView>& views) {
        if (!s.core)
            return;
        const bool needed = std::ranges::any_of(
            s.operations, [](const Operation& operation) { return operation.kind == OperationKind::Bool2Int; });
        if (!needed)
            return;
        LoweredIntegerGroups groups;
        groups.prepare(s);
        LegalizeEmitter out(s);
        std::size_t retained_operations = 0, retained_records = 0;
        for (const Operation& operation : s.operations) {
            if (operation.kind != OperationKind::Bool2Int && operation.kind != OperationKind::Channel) {
                ++retained_operations;
                continue;
            }
            const BoolIntRecord& record = s.core->bool_ints[operation.index];
            const bool both_literals = (record.operands & 3U) == 3U;
            // Both literals are stored as 32-bit patterns, so compare the patterns.
            const bool equal = record.boolean == record.integer;
            if (operation.kind == OperationKind::Bool2Int && both_literals && equal)
                continue;
            ++retained_operations;
            ++retained_records;
        }
        Pool<BoolIntRecord> records;
        out.reserve_operations(retained_operations);
        records.reserve(retained_records);
        for (const Operation& operation : s.operations) {
            if (operation.kind != OperationKind::Bool2Int && operation.kind != OperationKind::Channel) {
                out.keep(operation);
                continue;
            }
            BoolIntRecord record = s.core->bool_ints[operation.index];
            const bool both_literals = (record.operands & 3U) == 3U;
            // Both literals are stored as 32-bit patterns, so compare the patterns.
            const bool equal = record.boolean == record.integer;
            if (operation.kind == OperationKind::Bool2Int && both_literals && equal)
                continue;
            if (operation.kind == OperationKind::Bool2Int && (record.operands & 3U) == 0)
                views.push_back({record.integer, record.boolean});
            record.opcode = static_cast<unsigned char>(BoolIntOpcode::Channel);
            out.emit(next_index(records), OperationKind::Channel, operation.flags);
            records.push_back(record);
        }
        std::ranges::sort(views, [](const Bool2IntView& a, const Bool2IntView& b) {
            return a.integer < b.integer || (a.integer == b.integer && a.boolean < b.boolean);
        });
        views.truncate(std::ranges::unique(
                           views, [](const Bool2IntView& a, const Bool2IntView& b) { return a.integer == b.integer; })
                           .begin() -
                       views.begin());
        out.commit([&]() noexcept {
            groups.install(s);
            s.core->bool_ints.swap(records);
        });
    }

    struct BooleanTerm {
        std::uint32_t value;
        bool literal;
    };

    struct SignedBooleanTerm {
        BooleanTerm term;
        bool positive;
    };

    namespace {

        /// Whether legalize_boolean rewrites \a operation of \a s.
        bool
        boolean_needs_rewrite(const Store& s, const Operation& operation) {
            if (operation.kind == OperationKind::RawBoolClause)
                return true;
            return operation.kind == OperationKind::BoolConnective &&
                   bool_connective_needs_rewrite(s.core->connectives[operation.index]);
        }

        /// Rebuilds the clauses, connectives and aggregates of a store.
        class BooleanLegalizer {
        public:
            explicit BooleanLegalizer(Store& s) : s(s), out(s) {
                bool_variables.reserve(s.bool_variables.size());
                clauses.reserve(s.clauses.size());
                out.reserve_operations(s.operations.size());
                connectives.reserve(s.core->connectives.size());
            }

            /// Rewrite every operation and install the result.
            void
            run() {
                for (const Operation& operation : s.operations) {
                    source_flags = operation.flags;
                    legalize(operation);
                }
                out.commit([&]() noexcept {
                    s.bool_variables.swap(bool_variables);
                    s.clauses.swap(clauses);
                    s.core->connectives.swap(connectives);
                    s.core->aggregates.swap(aggregates);
                    s.core->clause_terms = Pool<BoolClauseTerm>();
                    s.core->raw_clauses = Pool<RawBoolClauseRecord>();
                });
            }

        private:
            Store& s;
            LegalizeEmitter out;
            Pool<std::uint32_t> bool_variables;
            Pool<ClauseRecord> clauses;
            // Aggregates keep their spans of the shared Boolean arrays.
            Pool<BoolConnectiveRecord> connectives;
            Pool<BoolAggregateRecord> aggregates;
            /// The flags of the operation being rewritten, kept by what it becomes.
            unsigned char source_flags = 0;
            /// Scratch for the literals of the clause being appended.
            Pool<std::uint32_t> positives, negatives;
            /// Scratch for the terms of the raw clause being rewritten.
            Pool<SignedBooleanTerm> disjunction;

            /// Check that a clause over \a positive and \a negative variables fits.
            void
            clause_room(std::size_t positive, std::size_t negative) const {
                out.room(bool_variables.size(), positive + negative, "Boolean legalization");
                out.room(clauses.size(), 1, "Boolean legalization");
                out.room(out.operations().size(), 1, "Boolean legalization");
            }

            /// Append the clause \a record over \a positive and \a negative variables.
            void
            append_clause_record(std::span<const std::uint32_t> positive, std::span<const std::uint32_t> negative,
                                 ClauseRecord record) {
                record.positive_first = next_index(bool_variables);
                bool_variables.append(positive.begin(), positive.end());
                record.negative_first = next_index(bool_variables);
                bool_variables.append(negative.begin(), negative.end());
                out.emit(next_index(clauses), OperationKind::Clause, source_flags);
                clauses.push_back(record);
            }

            /// Append the disjunction of \a positive and negated \a negative.
            void
            append_clause_values(std::span<const std::uint32_t> positive, std::span<const std::uint32_t> negative,
                                 unsigned char opcode, unsigned char ipl) {
                clause_room(positive.size(), negative.size());
                append_clause_record(positive, negative,
                                     {0, 0, static_cast<std::uint32_t>(positive.size()),
                                      static_cast<std::uint32_t>(negative.size()), static_cast<unsigned char>(BOT_OR),
                                      1, ipl, opcode, 0});
            }

            /// Whether a literal of \a terms is true, which makes their disjunction true.
            static bool
            has_true_literal(std::span<const SignedBooleanTerm> terms) {
                return std::ranges::any_of(terms, [](const SignedBooleanTerm& signed_term) {
                    return signed_term.term.literal && (signed_term.term.value != 0) == signed_term.positive;
                });
            }

            /// Collect the variables of \a terms into positives and negatives.
            void
            collect_variables(std::span<const SignedBooleanTerm> terms) {
                positives.clear();
                negatives.clear();
                for (const SignedBooleanTerm& signed_term : terms) {
                    if (signed_term.term.literal)
                        continue;
                    if (signed_term.positive)
                        positives.push_back(signed_term.term.value);
                    else
                        negatives.push_back(signed_term.term.value);
                }
            }

            /// Append the disjunction of \a terms, dropping false literals and true disjunctions.
            void
            append_disjunction(std::span<const SignedBooleanTerm> terms, unsigned char opcode, unsigned char ipl) {
                if (has_true_literal(terms))
                    return;
                collect_variables(terms);
                append_clause_values(positives, negatives, opcode, ipl);
            }
            void
            append_disjunction(std::initializer_list<SignedBooleanTerm> terms, unsigned char opcode,
                               unsigned char ipl) {
                append_disjunction(std::span<const SignedBooleanTerm>(terms.begin(), terms.size()), opcode, ipl);
            }

            /**
             * Append the native clause of \a terms that equals the Boolean
             * variable \a control, or fix \a control when the literals decide
             * the disjunction.
             */
            void
            append_controlled_disjunction(std::span<const SignedBooleanTerm> terms, std::uint32_t control,
                                          unsigned char opcode, unsigned char ipl) {
                const BooleanTerm control_term = {control, false};
                if (has_true_literal(terms)) {
                    fix(control_term, true, opcode, ipl);
                    return;
                }
                collect_variables(terms);
                if (positives.empty() && negatives.empty()) {
                    fix(control_term, false, opcode, ipl);
                    return;
                }
                clause_room(positives.size(), negatives.size());
                append_clause_record(positives, negatives,
                                     {0, 0, static_cast<std::uint32_t>(positives.size()),
                                      static_cast<std::uint32_t>(negatives.size()), static_cast<unsigned char>(BOT_OR),
                                      clause_control_value, ipl, opcode, control});
            }

            /// Append \a term = \a value.
            void
            fix(BooleanTerm term, bool value, unsigned char opcode, unsigned char ipl) {
                append_disjunction({SignedBooleanTerm{term, value}}, opcode, ipl);
            }

            /// Append \a a = \a b, or \a a = ~\a b if \a negate.
            void
            equal(BooleanTerm a, BooleanTerm b, bool negate, unsigned char opcode, unsigned char ipl) {
                if (a.literal) {
                    fix(b, (a.value != 0) ^ negate, opcode, ipl);
                    return;
                }
                if (b.literal) {
                    fix(a, (b.value != 0) ^ negate, opcode, ipl);
                    return;
                }
                if (!negate) {
                    append_disjunction({{a, false}, {b, true}}, opcode, ipl);
                    append_disjunction({{a, true}, {b, false}}, opcode, ipl);
                } else {
                    append_disjunction({{a, true}, {b, true}}, opcode, ipl);
                    append_disjunction({{a, false}, {b, false}}, opcode, ipl);
                }
            }

            /// Append the Not \a record of two variables as the native (left xor result) = 1.
            void
            append_disequality(const Operation& operation, const BoolConnectiveRecord& record) {
                out.room(connectives.size(), 1, "Boolean connective");
                out.emit(next_index(connectives), operation.kind, source_flags);
                connectives.push_back({record.left, record.result, 1, BoolConnectiveOpcode::Xor,
                                       BoolConnectiveTerminal::result_literal, record.ipl, 0});
            }

            /// Copy the clause \a old.
            void
            copy_clause(const ClauseRecord& old) {
                const std::span<const std::uint32_t> positive(s.bool_variables.data() + old.positive_first,
                                                              old.positive_count);
                const std::span<const std::uint32_t> negative(s.bool_variables.data() + old.negative_first,
                                                              old.negative_count);
                if (old.operation == std::to_underlying(BOT_OR) && old.value == 1) {
                    append_clause_values(positive, negative, old.opcode, old.ipl);
                    return;
                }
                clause_room(positive.size(), negative.size());
                append_clause_record(positive, negative, old);
            }

            /// Rewrite the raw clause \a record.
            void
            legalize_raw_clause(const RawBoolClauseRecord& record) {
                disjunction.clear();
                for (std::uint32_t i = 0; i < record.positive_count; i++) {
                    const BoolClauseTerm& term = s.core->clause_terms[record.first + i];
                    disjunction.push_back({{term.value, term.literal != 0}, true});
                }
                for (std::uint32_t i = 0; i < record.negative_count; i++) {
                    const BoolClauseTerm& term = s.core->clause_terms[record.first + record.positive_count + i];
                    disjunction.push_back({{term.value, term.literal != 0}, false});
                }
                // A legalized clause keeps its raw clause form as its origin.
                const unsigned char origin = static_cast<unsigned char>(record.opcode);
                if (record.opcode == RawBoolClauseOpcode::Direct) {
                    append_disjunction(disjunction, origin, record.ipl);
                    return;
                }
                if (record.opcode == RawBoolClauseOpcode::Reif && record.control_literal == 0) {
                    append_controlled_disjunction(disjunction, record.control, origin, record.ipl);
                    return;
                }
                const BooleanTerm control = {record.control, record.control_literal != 0};
                disjunction.push_back({control, false});
                append_disjunction(disjunction, origin, record.ipl);
                disjunction.pop_back();
                if (record.opcode == RawBoolClauseOpcode::Imp)
                    return;
                for (const SignedBooleanTerm& term : disjunction)
                    append_disjunction({{term.term, !term.positive}, {control, true}}, origin, record.ipl);
            }

            /// Keep the connective \a record of \a operation, or rewrite it into clauses.
            void
            legalize_connective(const Operation& operation, const BoolConnectiveRecord& record) {
                const BoolConnectiveOpcode kind = record.opcode;
                const BooleanTerm left = {record.left, (record.terminals & 1U) != 0};
                const BooleanTerm right = {record.right, (record.terminals & 2U) != 0};
                const BooleanTerm result = {record.result, (record.terminals & 4U) != 0};
                const unsigned char clause_opcode =
                    static_cast<unsigned char>(0x80U | static_cast<unsigned char>(record.opcode));
                if (kind <= BoolConnectiveOpcode::RightImp && kind != BoolConnectiveOpcode::Not && !left.literal &&
                    !right.literal) {
                    out.room(connectives.size(), 1, "Boolean connective");
                    out.emit(next_index(connectives), operation.kind, source_flags);
                    connectives.push_back(record);
                    return;
                }
                switch (kind) {
                case BoolConnectiveOpcode::And:
                    if (left.literal) {
                        if (left.value)
                            equal(result, right, false, clause_opcode, record.ipl);
                        else
                            fix(result, false, clause_opcode, record.ipl);
                    } else if (right.literal) {
                        if (right.value)
                            equal(result, left, false, clause_opcode, record.ipl);
                        else
                            fix(result, false, clause_opcode, record.ipl);
                    }
                    break;
                case BoolConnectiveOpcode::Or:
                    if (left.literal) {
                        if (left.value)
                            fix(result, true, clause_opcode, record.ipl);
                        else
                            equal(result, right, false, clause_opcode, record.ipl);
                    } else if (right.literal) {
                        if (right.value)
                            fix(result, true, clause_opcode, record.ipl);
                        else
                            equal(result, left, false, clause_opcode, record.ipl);
                    }
                    break;
                case BoolConnectiveOpcode::Xor:
                    if (left.literal)
                        equal(result, right, left.value != 0, clause_opcode, record.ipl);
                    else
                        equal(result, left, right.value != 0, clause_opcode, record.ipl);
                    break;
                case BoolConnectiveOpcode::Not:
                    if (left.literal || result.literal)
                        equal(result, left, true, clause_opcode, record.ipl);
                    else
                        append_disequality(operation, record);
                    break;
                case BoolConnectiveOpcode::LeftImp:
                case BoolConnectiveOpcode::RightImp: {
                    const BooleanTerm antecedent = kind == BoolConnectiveOpcode::LeftImp ? right : left;
                    const BooleanTerm consequent = kind == BoolConnectiveOpcode::LeftImp ? left : right;
                    if (antecedent.literal) {
                        if (antecedent.value)
                            equal(result, consequent, false, clause_opcode, record.ipl);
                        else
                            fix(result, true, clause_opcode, record.ipl);
                    } else if (consequent.literal) {
                        if (consequent.value)
                            fix(result, true, clause_opcode, record.ipl);
                        else
                            equal(result, antecedent, true, clause_opcode, record.ipl);
                    }
                    break;
                }
                case BoolConnectiveOpcode::AndImp:
                    append_disjunction({{result, false}, {left, true}}, clause_opcode, record.ipl);
                    append_disjunction({{result, false}, {right, true}}, clause_opcode, record.ipl);
                    break;
                case BoolConnectiveOpcode::OrImp:
                    append_disjunction({{result, false}, {left, true}, {right, true}}, clause_opcode, record.ipl);
                    break;
                case BoolConnectiveOpcode::XorImp:
                    append_disjunction({{result, false}, {left, true}, {right, true}}, clause_opcode, record.ipl);
                    append_disjunction({{result, false}, {left, false}, {right, false}}, clause_opcode, record.ipl);
                    break;
                }
            }

            /// Legalize \a operation.
            void
            legalize(const Operation& operation) {
                switch (operation.kind) {
                case OperationKind::Clause:
                    copy_clause(s.clauses[operation.index]);
                    break;
                case OperationKind::RawBoolClause:
                    legalize_raw_clause(s.core->raw_clauses[operation.index]);
                    break;
                case OperationKind::BoolAggregate:
                    out.room(aggregates.size(), 1, "Boolean aggregate");
                    out.emit(next_index(aggregates), operation.kind, source_flags);
                    aggregates.push_back(s.core->aggregates[operation.index]);
                    break;
                case OperationKind::BoolConnective:
                    legalize_connective(operation, s.core->connectives[operation.index]);
                    break;
                default:
                    out.keep(operation);
                    break;
                }
            }
        };

    } // namespace

    /*
     * Rewrite raw clauses and connectives into clause records. A raw clause
     * reified by c is one native clause equal to c, or (l1 v ... v ln v ~c)
     * when implied. A connective with a literal operand reduces to r fixed,
     * r = x or r = ~x. A Not over two variables becomes (a xor r) = 1, one
     * propagator, and each one-way form becomes clauses on ~r. Clauses drop
     * false literals and are dropped when a literal is true.
     */
    void
    legalize_boolean(Store& s) {
        if (!s.core)
            return;
        if (!std::ranges::any_of(s.operations,
                                 [&](const Operation& operation) { return boolean_needs_rewrite(s, operation); }))
            return;
        BooleanLegalizer(s).run();
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
