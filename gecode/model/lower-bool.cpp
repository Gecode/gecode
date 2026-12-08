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
#include <gecode/model/lowering-internal.hpp>

#include <limits>

namespace Gecode::ModelDetail {

    void
    lower_bool_linear(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const CoreModule& core = *lowering.store.core;
        const BoolLinearRecord& record = core.bool_linears[index];
        if (record.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: Boolean linear has too many arguments");
        IntArgs coefficients(static_cast<int>(record.count));
        BoolVarArgs variables(static_cast<int>(record.count));
        for (std::uint32_t i = 0; i < record.count; i++) {
            const BoolLinearTerm& term = core.bool_linear_terms[record.first + i];
            coefficients[static_cast<int>(i)] = term.coefficient;
            variables[static_cast<int>(i)] = lowering.bools[term.variable];
        }
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        // The right side is a constant or the integer variable it indexes.
        auto post = [&](IntRelType relation) {
            if (record.right_variable)
                linear(home, coefficients, variables, relation, lowering.ints[static_cast<std::uint32_t>(record.right)],
                       ipl);
            else
                linear(home, coefficients, variables, relation, record.right, ipl);
        };
        const IntRelType relation = static_cast<IntRelType>(record.relation);
        const ReifyMode mode = static_cast<ReifyMode>(record.mode);
        if (record.literal) {
            const bool value = record.literal == 2;
            if ((mode == RM_IMP && !value) || (mode == RM_RIMP && value))
                return;
            post(value ? relation : complement_relation(relation));
        } else if (record.controlled) {
            const Reify reification(lowering.bools[record.control], mode);
            if (record.right_variable)
                linear(home, coefficients, variables, relation, lowering.ints[static_cast<std::uint32_t>(record.right)],
                       reification, ipl);
            else
                linear(home, coefficients, variables, relation, record.right, reification, ipl);
        } else {
            post(relation);
        }
    }

    namespace {

        /// Whether \a relation holds between the constants \a left and \a right.
        bool
        boolean_relation_holds(int left, IntRelType relation, int right) {
            switch (relation) {
            case IRT_EQ:
                return left == right;
            case IRT_NQ:
                return left != right;
            case IRT_LQ:
                return left <= right;
            case IRT_LT:
                return left < right;
            case IRT_GQ:
                return left >= right;
            case IRT_GR:
                return left > right;
            default:
                GECODE_NEVER;
                return false;
            }
        }

    } // namespace

    void
    lower_bool_relation(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const BoolVarArray& bools = lowering.bools;
        const BoolRelationRecord& record = lowering.store.core->bool_relations[index];
        IntRelType relation = bool_relation_type(record.opcode);
        const bool left_literal = (record.terminals & BoolRelationTerminal::left_literal) != 0;
        const bool right_literal = (record.terminals & BoolRelationTerminal::right_literal) != 0;
        const bool variable_control = bool_relation_has_variable_control(record);
        const ReifyMode mode = static_cast<ReifyMode>(record.mode);
        if (bool_relation_is_reified(record) && !variable_control) {
            // The control is the constant in control.
            const bool value = record.control != 0;
            if ((mode == RM_IMP && !value) || (mode == RM_RIMP && value))
                return;
            if ((mode == RM_EQV && !value) || (mode == RM_RIMP && !value))
                relation = complement_relation(relation);
        }
        const IntPropLevel propagation = static_cast<IntPropLevel>(record.ipl);
        auto post = [&](const BoolVar& x, IntRelType r, const auto& y) {
            if (variable_control)
                rel(home, x, r, y, Reify(bools[record.control], mode), propagation);
            else
                rel(home, x, r, y, propagation);
        };
        if (!left_literal && !right_literal) {
            post(bools[record.left], relation, bools[record.right]);
            return;
        }
        if (!left_literal) {
            post(bools[record.left], relation, static_cast<int>(record.right));
            return;
        }
        if (!right_literal) {
            post(bools[record.right], inverse_relation(relation), static_cast<int>(record.left));
            return;
        }
        const bool holds =
            boolean_relation_holds(static_cast<int>(record.left), relation, static_cast<int>(record.right));
        if (!variable_control) {
            if (!holds)
                home.fail();
        } else if (mode == RM_EQV || (mode == RM_IMP && !holds) || (mode == RM_RIMP && holds)) {
            const int control = mode == RM_EQV ? static_cast<int>(holds) : (mode == RM_IMP ? 0 : 1);
            rel(home, bools[record.control], IRT_EQ, control, propagation);
        }
    }

    void
    lower_bool_connective(Lowering& lowering, std::uint32_t index) {
        const BoolVarArray& bools = lowering.bools;
        const BoolConnectiveRecord& record = lowering.store.core->connectives[index];
        BoolOpType connective;
        bool swap = false;
        switch (record.opcode) {
        case BoolConnectiveOpcode::And:
            connective = BOT_AND;
            break;
        case BoolConnectiveOpcode::Or:
            connective = BOT_OR;
            break;
        case BoolConnectiveOpcode::Xor:
            connective = BOT_XOR;
            break;
        case BoolConnectiveOpcode::LeftImp:
            connective = BOT_IMP;
            swap = true;
            break;
        case BoolConnectiveOpcode::RightImp:
            connective = BOT_IMP;
            break;
        default:
            // boolean-legalization rewrites the remaining connectives.
            GECODE_NEVER;
            return;
        }
        const BoolVar& left = swap ? bools[record.right] : bools[record.left];
        const BoolVar& right = swap ? bools[record.left] : bools[record.right];
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        if (record.terminals & BoolConnectiveTerminal::result_literal)
            rel(lowering.home, left, connective, right, static_cast<int>(record.result), ipl);
        else
            rel(lowering.home, left, connective, right, bools[record.result], ipl);
    }

    namespace {

        /// Post the half-reified Boolean aggregate \a operation of
        /// \a variables, implied by the result of \a record.
        void
        post_implied_aggregate(Lowering& lowering, const BoolAggregateRecord& record, BoolOpType operation,
                               const BoolVarArgs& variables, IntPropLevel ipl) {
            Space& home = lowering.home;
            if (record.result_literal && record.result == 0)
                return;
            const BoolVar result = record.result_literal ? BoolVar() : lowering.bools[record.result];
            if (operation == BOT_AND) {
                for (auto variable : variables) {
                    if (record.result_literal)
                        rel(home, variable, IRT_EQ, 1, ipl);
                    else
                        rel(home, result, BOT_IMP, variable, 1, ipl);
                }
            } else if (operation == BOT_OR) {
                if (record.result_literal)
                    rel(home, BOT_OR, variables, 1, ipl);
                else
                    clause(home, BOT_OR, variables, BoolVarArgs() << result, 1, ipl);
            } else {
                BoolVar aggregate(home, 0, 1);
                rel(home, BOT_XOR, variables, aggregate, ipl);
                if (record.result_literal)
                    rel(home, aggregate, IRT_EQ, 1, ipl);
                else
                    rel(home, result, BOT_IMP, aggregate, 1, ipl);
            }
        }

    } // namespace

    void
    lower_bool_aggregate(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const CoreModule& core = *lowering.store.core;
        const BoolAggregateRecord& record = core.aggregates[index];
        if (record.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: Boolean aggregate has too many arguments");
        BoolVarArgs variables(static_cast<int>(record.count));
        for (std::uint32_t i = 0; i < record.count; i++)
            variables[static_cast<int>(i)] = lowering.bools[core.bool_arrays[record.first + i]];
        const BoolAggregateOpcode opcode = record.opcode;
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        BoolOpType operation = BOT_AND;
        switch (opcode) {
        case BoolAggregateOpcode::And:
        case BoolAggregateOpcode::AndImp:
            operation = BOT_AND;
            break;
        case BoolAggregateOpcode::Or:
        case BoolAggregateOpcode::OrImp:
            operation = BOT_OR;
            break;
        case BoolAggregateOpcode::Xor:
        case BoolAggregateOpcode::XorImp:
            operation = BOT_XOR;
            break;
        }
        const bool implication = opcode >= BoolAggregateOpcode::AndImp;
        if (implication)
            post_implied_aggregate(lowering, record, operation, variables, ipl);
        else if (record.result_literal)
            rel(home, operation, variables, static_cast<int>(record.result), ipl);
        else
            rel(home, operation, variables, lowering.bools[record.result], ipl);
    }

    void
    lower_clause(Lowering& lowering, std::uint32_t index) {
        const CompiledStore& s = lowering.store;
        const ClauseRecord& record = s.clauses[index];
        if (record.positive_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
            record.negative_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: clause has too many arguments");
        const int positive_count = static_cast<int>(record.positive_count);
        const int negative_count = static_cast<int>(record.negative_count);
        BoolVarArgs positive(positive_count);
        BoolVarArgs negative(negative_count);
        for (int i = 0; i < positive_count; i++)
            positive[i] = lowering.bools[s.bool_variables[record.positive_first + i]];
        for (int i = 0; i < negative_count; i++)
            negative[i] = lowering.bools[s.bool_variables[record.negative_first + i]];
        const BoolOpType operation = static_cast<BoolOpType>(record.operation);
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        if (clause_has_control(record))
            clause(lowering.home, operation, positive, negative, lowering.bools[record.control], ipl);
        else
            clause(lowering.home, operation, positive, negative, record.value, ipl);
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
