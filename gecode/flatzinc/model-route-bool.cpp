/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment:
 *     http://www.gecode.dev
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
 *
 */

#include <gecode/flatzinc/model-route-internal.hh>

namespace Gecode::FlatZinc {

    using namespace ModelRouteDetail;

    namespace {

        /// The Boolean literal or variable \a node.
        FlatZincBool
        bool_operand(AST::Node* node, const std::vector<BoolRef>& bools, const std::string& predicate) {
            if (node->is_bool())
                return FlatZincBool::constant(node->get_bool());
            if (!node->is_bool_var())
                throw AST::TypeError("Boolean operand expected in " + predicate);
            const int index = node->get_bool_var();
            if (index < 0 || static_cast<std::size_t>(index) >= bools.size())
                throw AST::TypeError("invalid Boolean variable in " + predicate);
            return bools[index];
        }

        FlatZincBoolArgs
        clause_terms(AST::Node* node, const std::vector<BoolRef>& bools, const std::string& predicate) {
            if (!node->is_array())
                throw AST::TypeError("Boolean array expected in " + predicate);
            AST::Array* array = node->get_array();
            FlatZincBoolArgs terms(static_cast<int>(array->a.size()));
            for (std::size_t i = 0; i < array->a.size(); i++)
                terms[static_cast<int>(i)] = bool_operand(array->a[i], bools, predicate);
            return terms;
        }

    } // namespace

    ModelRoute::PredicateRows
    ModelRoute::bool_predicate_rows() {
        static const PredicateRow rows[] = {
            prefixed("bool_eq", {2, 2}, &ModelRoute::post_bool_relation<IRT_EQ, BoolForm::Direct>),
            prefixed("bool_eq_reif", {3, 3}, &ModelRoute::post_bool_relation<IRT_EQ, BoolForm::Reif>),
            prefixed("bool_eq_imp", {3, 3}, &ModelRoute::post_bool_relation<IRT_EQ, BoolForm::Imp>),
            prefixed("bool_ne", {2, 2}, &ModelRoute::post_bool_relation<IRT_NQ, BoolForm::Direct>),
            prefixed("bool_ne_reif", {3, 3}, &ModelRoute::post_bool_relation<IRT_NQ, BoolForm::Reif>),
            prefixed("bool_ne_imp", {3, 3}, &ModelRoute::post_bool_relation<IRT_NQ, BoolForm::Imp>),
            prefixed("bool_ge", {2, 2}, &ModelRoute::post_bool_relation<IRT_GQ, BoolForm::Direct>),
            prefixed("bool_ge_reif", {3, 3}, &ModelRoute::post_bool_relation<IRT_GQ, BoolForm::Reif>),
            prefixed("bool_ge_imp", {3, 3}, &ModelRoute::post_bool_relation<IRT_GQ, BoolForm::Imp>),
            prefixed("bool_le", {2, 2}, &ModelRoute::post_bool_relation<IRT_LQ, BoolForm::Direct>),
            prefixed("bool_le_reif", {3, 3}, &ModelRoute::post_bool_relation<IRT_LQ, BoolForm::Reif>),
            prefixed("bool_le_imp", {3, 3}, &ModelRoute::post_bool_relation<IRT_LQ, BoolForm::Imp>),
            prefixed("bool_gt", {2, 2}, &ModelRoute::post_bool_relation<IRT_GR, BoolForm::Direct>),
            prefixed("bool_gt_reif", {3, 3}, &ModelRoute::post_bool_relation<IRT_GR, BoolForm::Reif>),
            prefixed("bool_gt_imp", {3, 3}, &ModelRoute::post_bool_relation<IRT_GR, BoolForm::Imp>),
            prefixed("bool_lt", {2, 2}, &ModelRoute::post_bool_relation<IRT_LT, BoolForm::Direct>),
            prefixed("bool_lt_reif", {3, 3}, &ModelRoute::post_bool_relation<IRT_LT, BoolForm::Reif>),
            prefixed("bool_lt_imp", {3, 3}, &ModelRoute::post_bool_relation<IRT_LT, BoolForm::Imp>),
            prefixed("bool_or", {3, 3}, &ModelRoute::post_bool_connective<FlatZincBoolConnective::Or>),
            prefixed("bool_or_imp", {3, 3}, &ModelRoute::post_bool_connective<FlatZincBoolConnective::OrImp>),
            prefixed("bool_and", {3, 3}, &ModelRoute::post_bool_connective<FlatZincBoolConnective::And>),
            prefixed("bool_and_imp", {3, 3}, &ModelRoute::post_bool_connective<FlatZincBoolConnective::AndImp>),
            prefixed("bool_xor", {3, 3}, &ModelRoute::post_bool_connective<FlatZincBoolConnective::Xor>),
            prefixed("bool_xor_imp", {3, 3}, &ModelRoute::post_bool_connective<FlatZincBoolConnective::XorImp>),
            prefixed("array_bool_and", {1, 2}, &ModelRoute::post_bool_aggregate<BOT_AND, false>),
            prefixed("array_bool_and_imp", {2, 2}, &ModelRoute::post_bool_aggregate<BOT_AND, true>),
            prefixed("array_bool_or", {1, 2}, &ModelRoute::post_bool_aggregate<BOT_OR, false>),
            prefixed("array_bool_or_imp", {2, 2}, &ModelRoute::post_bool_aggregate<BOT_OR, true>),
            prefixed("array_bool_xor", {1, 2}, &ModelRoute::post_bool_aggregate<BOT_XOR, false>),
            prefixed("array_bool_xor_imp", {2, 2}, &ModelRoute::post_bool_aggregate<BOT_XOR, true>),
            prefixed("bool_clause", {2, 2}, &ModelRoute::post_bool_clause<BoolForm::Direct>),
            prefixed("bool_clause_reif", {3, 3}, &ModelRoute::post_bool_clause<BoolForm::Reif>),
            prefixed("bool_clause_imp", {3, 3}, &ModelRoute::post_bool_clause<BoolForm::Imp>),
            prefixed("bool_left_imp", {3, 3}, &ModelRoute::post_bool_connective<FlatZincBoolConnective::LeftImp>),
            prefixed("bool_right_imp", {3, 3}, &ModelRoute::post_bool_connective<FlatZincBoolConnective::RightImp>),
            prefixed("bool_not", {2, 2}, &ModelRoute::post_bool_not),
            prefixed("bool2int", {2, 2}, &ModelRoute::post_bool2int),
            exact("gecode_among_seq_bool", {5, 5}, &ModelRoute::post_bool_sequence),
            prefixed("bool_lin_eq", {3, 3}, &ModelRoute::post_bool_linear<IRT_EQ, BoolForm::Direct>),
            prefixed("bool_lin_ne", {3, 3}, &ModelRoute::post_bool_linear<IRT_NQ, BoolForm::Direct>),
            prefixed("bool_lin_le", {3, 3}, &ModelRoute::post_bool_linear<IRT_LQ, BoolForm::Direct>),
            prefixed("bool_lin_lt", {3, 3}, &ModelRoute::post_bool_linear<IRT_LT, BoolForm::Direct>),
            prefixed("bool_lin_ge", {3, 3}, &ModelRoute::post_bool_linear<IRT_GQ, BoolForm::Direct>),
            prefixed("bool_lin_gt", {3, 3}, &ModelRoute::post_bool_linear<IRT_GR, BoolForm::Direct>),
            prefixed("bool_lin_eq_reif", {4, 4}, &ModelRoute::post_bool_linear<IRT_EQ, BoolForm::Reif>),
            prefixed("bool_lin_eq_imp", {4, 4}, &ModelRoute::post_bool_linear<IRT_EQ, BoolForm::Imp>),
            prefixed("bool_lin_ne_reif", {4, 4}, &ModelRoute::post_bool_linear<IRT_NQ, BoolForm::Reif>),
            prefixed("bool_lin_ne_imp", {4, 4}, &ModelRoute::post_bool_linear<IRT_NQ, BoolForm::Imp>),
            prefixed("bool_lin_le_reif", {4, 4}, &ModelRoute::post_bool_linear<IRT_LQ, BoolForm::Reif>),
            prefixed("bool_lin_le_imp", {4, 4}, &ModelRoute::post_bool_linear<IRT_LQ, BoolForm::Imp>),
            prefixed("bool_lin_lt_reif", {4, 4}, &ModelRoute::post_bool_linear<IRT_LT, BoolForm::Reif>),
            prefixed("bool_lin_lt_imp", {4, 4}, &ModelRoute::post_bool_linear<IRT_LT, BoolForm::Imp>),
            prefixed("bool_lin_ge_reif", {4, 4}, &ModelRoute::post_bool_linear<IRT_GQ, BoolForm::Reif>),
            prefixed("bool_lin_ge_imp", {4, 4}, &ModelRoute::post_bool_linear<IRT_GQ, BoolForm::Imp>),
            prefixed("bool_lin_gt_reif", {4, 4}, &ModelRoute::post_bool_linear<IRT_GR, BoolForm::Reif>),
            prefixed("bool_lin_gt_imp", {4, 4}, &ModelRoute::post_bool_linear<IRT_GR, BoolForm::Imp>),
            exact("gecode_bool_int_channel", {3, 3}, &ModelRoute::post_bool_int_channel),
            exact("gecode_bool_ite", {4, 4}, &ModelRoute::post_bool_ite),
        };
        return {rows, sizeof(rows) / sizeof(rows[0])};
    }

    template <IntRelType irt, BoolForm form>
    void
    ModelRoute::post_bool_linear(const ConExpr& c, IntPropLevel ipl) {
        AST::Array* ca = c[0]->get_array();
        AST::Array* va = c[1]->get_array();
        if (ca->a.size() != va->a.size())
            throw Int::ArgumentSizeMismatch("bool_lin");
        IntArgs coefficients(static_cast<int>(ca->a.size()));
        std::vector<BoolRef> variables;
        variables.reserve(va->a.size());
        for (std::size_t i = 0; i < ca->a.size(); i++) {
            coefficients[static_cast<int>(i)] = ca->a[i]->get_int();
            variables.push_back(bool_variable(model, bools, va->a[i], c.id));
        }
        AST::Node* right = c[2];
        if (!right->is_int() && !right->is_int_var())
            throw AST::TypeError("integer right-hand side expected in " + c.id);
        if (right->is_int_var() &&
            (right->get_int_var() < 0 || static_cast<std::size_t>(right->get_int_var()) >= ints.size()))
            throw AST::TypeError("integer right-hand side expected in " + c.id);
        const Model::BoolExprArgs terms(variables);
        if (form != BoolForm::Direct) {
            const Model::Reify control = reification(form, bool_operand(c[3], bools, c.id));
            if (right->is_int())
                linear(model, coefficients, terms, irt, right->get_int(), control, ipl);
            else
                linear(model, coefficients, terms, irt, Model::IntExpr(ints[right->get_int_var()]), control, ipl);
        } else if (right->is_int()) {
            linear(model, coefficients, terms, irt, right->get_int(), ipl);
        } else {
            linear(model, coefficients, terms, irt, Model::IntExpr(ints[right->get_int_var()]), ipl);
        }
    }

    template <IntRelType irt, BoolForm form>
    void
    ModelRoute::post_bool_relation(const ConExpr& c, IntPropLevel ipl) {
        if (form == BoolForm::Reif)
            mark_defined_variable(c, c.args->a.back());
        const FlatZincBool x = bool_operand(c[0], bools, c.id);
        const FlatZincBool y = bool_operand(c[1], bools, c.id);
        if (form == BoolForm::Direct)
            flatzinc_bool_rel(model, x, irt, y, ipl);
        else
            flatzinc_bool_rel(model, x, irt, y, reification(form, bool_operand(c[2], bools, c.id)), ipl);
    }

    void
    ModelRoute::post_bool_not(const ConExpr& c, IntPropLevel ipl) {
        mark_defined_variable(c, c.args->a.back());
        flatzinc_bool_not(model, bool_operand(c[0], bools, c.id), bool_operand(c[1], bools, c.id), ipl);
    }

    template <FlatZincBoolConnective connective>
    void
    ModelRoute::post_bool_connective(const ConExpr& c, IntPropLevel ipl) {
        mark_defined_variable(c, c.args->a.back());
        const FlatZincBool x = bool_operand(c[0], bools, c.id);
        const FlatZincBool y = bool_operand(c[1], bools, c.id);
        const FlatZincBool r = bool_operand(c[2], bools, c.id);
        flatzinc_bool_connective(model, x, connective, y, r, ipl);
    }

    template <BoolForm form>
    void
    ModelRoute::post_bool_clause(const ConExpr& c, IntPropLevel ipl) {
        const FlatZincBoolArgs positive = clause_terms(c[0], bools, c.id);
        const FlatZincBoolArgs negative = clause_terms(c[1], bools, c.id);
        if (form == BoolForm::Direct)
            flatzinc_bool_clause(model, positive, negative, ipl);
        else
            flatzinc_bool_clause(model, positive, negative, reification(form, bool_operand(c[2], bools, c.id)), ipl);
        if (form == BoolForm::Reif)
            mark_defined_variable(c, c.args->a.back());
    }

    template <BoolOpType operation, bool implied>
    void
    ModelRoute::post_bool_aggregate(const ConExpr& c, IntPropLevel ipl) {
        AST::Node* defining_xor = nullptr;
        if (operation == BOT_XOR && !implied && c.args->a.size() == 1U)
            defining_xor = defined_argument(c, c[0]);
        AST::Array* array = c[0]->get_array();
        std::vector<BoolRef> variables;
        variables.reserve(array->a.size());
        for (AST::Node* node : array->a)
            variables.push_back(bool_variable(model, bools, node, c.id));
        if (c.args->a.size() == 1U) {
            rel(model, operation, variables, 1, ipl);
        } else {
            AST::Node* result = c[1];
            if (implied)
                flatzinc_array_bool_imp(model, operation, variables, bool_operand(result, bools, c.id), ipl);
            else if (result->is_bool())
                rel(model, operation, variables, result->get_bool() ? 1 : 0, ipl);
            else
                rel(model, operation, variables, Model::BoolExpr(bool_variable(model, bools, result, c.id)), ipl);
        }
        if (defining_xor != nullptr)
            mark_defined_variable(c, defining_xor);
    }

    void
    ModelRoute::post_bool_ite(const ConExpr& c, IntPropLevel ipl) {
        const BoolRef condition = bool_variable(model, bools, c[0], c.id);
        const BoolRef then = bool_variable(model, bools, c[1], c.id);
        const BoolRef otherwise = bool_variable(model, bools, c[2], c.id);
        ite(model, condition, then, otherwise, bool_variable(model, bools, c[3], c.id), ipl);
        mark_defined_variable(c, c[3]);
    }

    void
    ModelRoute::post_bool_int_channel(const ConExpr& c, IntPropLevel ipl) {
        const std::vector<BoolRef> x = bool_array(model, bools, c[0], c.id);
        channel(model, x, int_variable(model, ints, c[1], c.id), c[2]->get_int(), ipl);
    }

    void
    ModelRoute::post_bool2int(const ConExpr& c, IntPropLevel ipl) {
        AST::Node* boolean = c[0];
        AST::Node* integer = c[1];
        mark_defined_variable(c, integer);
        if (integer->is_int() && integer->get_int() != 0 && integer->get_int() != 1) {
            rel(model, Model::IntExpr(0) == Model::IntExpr(1), ipl);
            return;
        }
        flatzinc_bool2int(model, bool_operand(boolean, bools, "bool2int"), int_expression(ints, integer, "bool2int"),
                          ipl);
    }

    void
    ModelRoute::post_bool_sequence(const ConExpr& c, IntPropLevel ipl) {
        std::vector<BoolRef> variables = bool_array(model, bools, c[0], c.id);
        const int value = c[1]->get_bool() ? 1 : 0;
        sequence(model, variables, IntSet(value, value), c[2]->get_int(), c[3]->get_int(), c[4]->get_int(), ipl);
    }

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
