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
#include <cmath>
#include <limits>

namespace Gecode::FlatZinc {

#ifdef GECODE_HAS_FLOAT_VARS

    using namespace ModelRouteDetail;

    namespace {

        // Relation codes are documented in gecode_fzn.mzn.
        FloatRelType
        float_relation_type(AST::Node* arg) {
            switch (arg->get_int()) {
            case 1:
                return FRT_EQ;
            case 2:
                return FRT_NQ;
            case 3:
                return FRT_LQ;
            case 4:
                return FRT_LT;
            case 5:
                return FRT_GQ;
            case 6:
                return FRT_GR;
            default:
                throw FlatZinc::Error("Model FlatZinc constraint", "invalid float relation");
            }
        }

        bool
        native_float_exponent(AST::Node* node, int& exponent) {
            if (!node->is_float())
                return false;
            const double value = node->get_float();
            if (!std::isfinite(value) || value < 0.0 || value > static_cast<double>(std::numeric_limits<int>::max()) ||
                std::floor(value) != value)
                return false;
            exponent = static_cast<int>(value);
            return true;
        }

    } // namespace

    ModelRoute::PredicateRows
    ModelRoute::float_predicate_rows() {
        static const PredicateRow rows[] = {
            prefixed("int2float", {2, 2}, &ModelRoute::post_int2float),
            exact("gecode_float_rel_imp_fzn", {4, 4}, &ModelRoute::post_float_relation_imp),
            exact("gecode_float_ite", {4, 4}, &ModelRoute::post_float_ite),
            exact("gecode_float_pow", {3, 3}, &ModelRoute::post_gecode_float_pow),
            exact("gecode_float_array_min", {2, 2}, &ModelRoute::post_gecode_float_array_extremum<FloatOperation::Min>),
            exact("gecode_float_array_max", {2, 2}, &ModelRoute::post_gecode_float_array_extremum<FloatOperation::Max>),
            prefixed("float_abs", {2, 2}, &ModelRoute::post_float_abs),
            prefixed("float_sqrt", {2, 2}, &ModelRoute::post_float_sqrt),
            prefixed("float_pow", {3, 3}, &ModelRoute::post_float_pow),
            prefixed("float_eq", {2, 2}, &ModelRoute::post_float_relation<FRT_EQ>),
            prefixed("float_eq_reif", {3, 3}, &ModelRoute::post_float_relation_reified<FRT_EQ>),
            prefixed("float_le", {2, 2}, &ModelRoute::post_float_relation<FRT_LQ>),
            prefixed("float_le_reif", {3, 3}, &ModelRoute::post_float_relation_reified<FRT_LQ>),
            prefixed("float_lt", {2, 2}, &ModelRoute::post_float_relation<FRT_LT>),
            prefixed("float_lt_reif", {3, 3}, &ModelRoute::post_float_relation_reified<FRT_LT>),
            prefixed("float_ne", {2, 2}, &ModelRoute::post_float_relation<FRT_NQ>),
            prefixed("float_times", {3, 3}, &ModelRoute::post_float_operation<FloatOperation::Times>),
            prefixed("float_div", {3, 3}, &ModelRoute::post_float_operation<FloatOperation::Div>),
            prefixed("float_plus", {3, 3}, &ModelRoute::post_float_operation<FloatOperation::Plus>),
            prefixed("float_max", {3, 3}, &ModelRoute::post_float_operation<FloatOperation::Max>),
            prefixed("float_min", {3, 3}, &ModelRoute::post_float_operation<FloatOperation::Min>),
            exact("gecode_piecewise_linear", {4, 4}, &ModelRoute::post_piecewise_linear),
            exact("fzn_piecewise_linear", {4, 4}, &ModelRoute::post_piecewise_linear),
            exact("gecode_piecewise_linear_non_continuous", {6, 6}, &ModelRoute::post_piecewise_linear_non_continuous),
            exact("fzn_piecewise_linear_non_continuous", {6, 6}, &ModelRoute::post_piecewise_linear_non_continuous),
            exact("gecode_if_then_else_float", {3, 3}, &ModelRoute::post_float_if_then_else<true>),
            exact("fzn_if_then_else_float", {3, 3}, &ModelRoute::post_float_if_then_else<true>),
            exact("gecode_if_then_else_var_float", {3, 3}, &ModelRoute::post_float_if_then_else<false>),
            exact("fzn_if_then_else_var_float", {3, 3}, &ModelRoute::post_float_if_then_else<false>),
            exact("gecode_neural_net", {11, 11}, &ModelRoute::post_neural_net),
            exact("fzn_neural_net", {11, 11}, &ModelRoute::post_neural_net),
            prefixed("lex_less_float", {2, 2}, &ModelRoute::post_float_lex<FRT_LT>),
            prefixed("lex_lesseq_float", {2, 2}, &ModelRoute::post_float_lex<FRT_LQ>),
            prefixed("increasing_float", {1, 1}, &ModelRoute::post_float_monotone<FRT_LQ>),
            prefixed("strictly_increasing_float", {1, 1}, &ModelRoute::post_float_monotone<FRT_LT>),
            prefixed("array_float_minimum", {2, 2}, &ModelRoute::post_float_array_extremum<true>),
            prefixed("array_float_maximum", {2, 2}, &ModelRoute::post_float_array_extremum<false>),
            prefixed("minimum_arg_float_offset", {3, 3}, &ModelRoute::post_float_arg_extremum<true>),
            prefixed("maximum_arg_float_offset", {3, 3}, &ModelRoute::post_float_arg_extremum<false>),
            prefixed("arg_sort_float_offset", {3, 3}, &ModelRoute::post_float_arg_sort),
            prefixed("float_lin_eq", {3, 3}, &ModelRoute::post_float_linear<FRT_EQ>),
            prefixed("float_lin_eq_reif", {4, 4}, &ModelRoute::post_float_linear_reified<FRT_EQ>),
            prefixed("float_lin_le", {3, 3}, &ModelRoute::post_float_linear<FRT_LQ>),
            prefixed("float_lin_lt", {3, 3}, &ModelRoute::post_float_linear<FRT_LT>),
            prefixed("float_lin_le_reif", {4, 4}, &ModelRoute::post_float_linear_reified<FRT_LQ>),
            prefixed("float_lin_lt_reif", {4, 4}, &ModelRoute::post_float_linear_reified<FRT_LT>),
#ifdef GECODE_HAS_MPFR
            exact("gecode_float_pow_base", {3, 3}, &ModelRoute::post_float_pow_base),
            prefixed("float_acos", {2, 2}, &ModelRoute::post_float_function<FloatFunction::Acos>),
            prefixed("float_asin", {2, 2}, &ModelRoute::post_float_function<FloatFunction::Asin>),
            prefixed("float_atan", {2, 2}, &ModelRoute::post_float_function<FloatFunction::Atan>),
            prefixed("float_cos", {2, 2}, &ModelRoute::post_float_function<FloatFunction::Cos>),
            prefixed("float_exp", {2, 2}, &ModelRoute::post_float_function<FloatFunction::Exp>),
            prefixed("float_ln", {2, 2}, &ModelRoute::post_float_function<FloatFunction::Ln>),
            prefixed("float_log10", {2, 2}, &ModelRoute::post_float_function<FloatFunction::Log10>),
            prefixed("float_log2", {2, 2}, &ModelRoute::post_float_function<FloatFunction::Log2>),
            prefixed("float_sin", {2, 2}, &ModelRoute::post_float_function<FloatFunction::Sin>),
            prefixed("float_tan", {2, 2}, &ModelRoute::post_float_function<FloatFunction::Tan>),
#endif
        };
        return {rows, sizeof(rows) / sizeof(rows[0])};
    }

    template <FloatRelType frt>
    void
    ModelRoute::post_float_relation(const ConExpr& c, IntPropLevel) {
        FloatRef a = float_variable(model, floats, c[0], c.id);
        FloatRef b = float_variable(model, floats, c[1], c.id);
        rel(model, a, frt, b);
    }

    template <FloatRelType frt>
    void
    ModelRoute::post_float_relation_reified(const ConExpr& c, IntPropLevel) {
        FloatRef a = float_variable(model, floats, c[0], c.id);
        FloatRef b = float_variable(model, floats, c[1], c.id);
        rel(model, a, frt, b, eqv(bool_variable(model, bools, c[2], c.id)));
        mark_defined_variable(c, c.args->a.back());
    }

    void
    ModelRoute::post_float_relation_imp(const ConExpr& c, IntPropLevel) {
        const FloatRef a = float_variable(model, floats, c[0], c.id);
        const FloatRelType frt = float_relation_type(c[1]);
        const FloatRef b = float_variable(model, floats, c[2], c.id);
        rel(model, a, frt, b, imp(bool_variable(model, bools, c[3], c.id)));
        check_defined_variable(c, c[3]);
    }

    void
    ModelRoute::post_float_ite(const ConExpr& c, IntPropLevel) {
        const BoolRef condition = bool_variable(model, bools, c[0], c.id);
        const FloatRef then = float_variable(model, floats, c[1], c.id);
        const FloatRef otherwise = float_variable(model, floats, c[2], c.id);
        ite(model, condition, then, otherwise, float_variable(model, floats, c[3], c.id));
        mark_defined_variable(c, c[3]);
    }

    template <FloatRelType frt>
    void
    ModelRoute::post_float_linear(const ConExpr& c, IntPropLevel) {
        FloatValArgs coefficients = float_literals(c[0], 0, "float literal expected in " + c.id);
        std::vector<FloatRef> variables = float_array(model, floats, c[1], c.id);
        if (!c[2]->is_float())
            throw AST::TypeError("float right hand side expected in " + c.id);
        linear(model, coefficients, variables, frt, c[2]->get_float());
    }

    template <FloatRelType frt>
    void
    ModelRoute::post_float_linear_reified(const ConExpr& c, IntPropLevel) {
        FloatValArgs coefficients = float_literals(c[0], 0, "float literal expected in " + c.id);
        std::vector<FloatRef> variables = float_array(model, floats, c[1], c.id);
        if (!c[2]->is_float())
            throw AST::TypeError("float right hand side expected in " + c.id);
        linear(model, coefficients, variables, frt, c[2]->get_float(), eqv(bool_variable(model, bools, c[3], c.id)));
        mark_defined_variable(c, c.args->a.back());
    }

    template <FloatOperation operation>
    void
    ModelRoute::post_float_operation(const ConExpr& c, IntPropLevel) {
        FloatRef a = float_variable(model, floats, c[0], c.id);
        FloatRef b = float_variable(model, floats, c[1], c.id);
        FloatRef z = float_variable(model, floats, c[2], c.id);
        switch (operation) {
        case FloatOperation::Plus:
            flatzinc_float_plus(model, a, b, z);
            break;
        case FloatOperation::Times:
            mult(model, a, b, z);
            break;
        case FloatOperation::Div:
            div(model, a, b, z);
            break;
        case FloatOperation::Min:
            min(model, a, b, z);
            break;
        case FloatOperation::Max:
            max(model, a, b, z);
            break;
        }
        mark_defined_variable(c, c.args->a.back());
    }

    void
    ModelRoute::post_float_abs(const ConExpr& c, IntPropLevel) {
        FloatRef a = float_variable(model, floats, c[0], c.id);
        abs(model, a, float_variable(model, floats, c[1], c.id));
        mark_defined_variable(c, c.args->a.back());
    }

    void
    ModelRoute::post_int2float(const ConExpr& c, IntPropLevel) {
        IntRef a = int_variable(model, ints, c[0], c.id);
        channel(model, a, float_variable(model, floats, c[1], c.id));
        mark_defined_variable(c, c.args->a.back());
    }

    void
    ModelRoute::post_float_sqrt(const ConExpr& c, IntPropLevel) {
        FloatRef input = float_variable(model, floats, c[0], c.id);
        sqrt(model, input, float_variable(model, floats, c[1], c.id));
        mark_defined_variable(c, c.args->a.back());
    }

    void
    ModelRoute::post_float_pow(const ConExpr& c, IntPropLevel) {
        int exponent;
        if (native_float_exponent(c[1], exponent)) {
            FloatRef input = float_variable(model, floats, c[0], c.id);
            pow(model, input, exponent, float_variable(model, floats, c[2], c.id));
        }
#ifdef GECODE_HAS_MPFR
        else if (c[0]->is_float()) {
            FloatRef exponent_variable = float_variable(model, floats, c[1], c.id);
            pow(model, c[0]->get_float(), exponent_variable, float_variable(model, floats, c[2], c.id));
        }
#endif
        else {
            throw AST::TypeError("literal base or non-negative integer literal exponent expected in " + c.id);
        }
        mark_defined_variable(c, c.args->a.back());
    }

    void
    ModelRoute::post_gecode_float_pow(const ConExpr& c, IntPropLevel ipl) {
        // An integer exponent is the gecode_float_pow form; the other forms are
        // those of float_pow.
        if (!c[1]->is_int()) {
            post_float_pow(c, ipl);
            return;
        }
        const FloatRef input = float_variable(model, floats, c[0], c.id);
        pow(model, input, c[1]->get_int(), float_variable(model, floats, c[2], c.id));
        mark_defined_variable(c, c.args->a.back());
    }

    void
    ModelRoute::post_neural_net(const ConExpr& c, IntPropLevel) {
        if (!c[8]->is_int() || !c[9]->is_int() || !c[10]->is_int())
            throw AST::TypeError("integer offsets and neuron type expected in " + c.id);
        const int type = c[10]->get_int();
        if (type < 1 || type > 4)
            throw AST::TypeError("unsupported neuron type in " + c.id);
        const std::string int_message = "integer literal expected in " + c.id;
        const std::string float_message = "float literal expected in " + c.id;
        std::vector<FloatRef> inputs = float_array(model, floats, c[0], c.id);
        IntArgs input_ids = int_literals(c[1], 0, int_message);
        std::vector<FloatRef> outputs = float_array(model, floats, c[2], c.id);
        neural_net(model, inputs, input_ids, outputs, int_literals(c[3], 0, int_message),
                   float_literals(c[4], 0, float_message), float_literals(c[5], 0, float_message),
                   int_literals(c[6], 0, int_message), int_literals(c[7], 0, int_message),
                   static_cast<ModelNeuronType>(type - 1), c[8]->get_int(), c[9]->get_int());
    }

    void
    ModelRoute::post_piecewise_linear(const ConExpr& c, IntPropLevel) {
        FloatRef x = float_variable(model, floats, c[0], c.id);
        FloatRef y = float_variable(model, floats, c[1], c.id);
        const std::string message = "float literal expected in " + c.id;
        piecewise_linear(model, x, y, float_literals(c[2], 0, message), float_literals(c[3], 0, message));
        mark_defined_variable(c, c[1]);
    }

    void
    ModelRoute::post_piecewise_linear_non_continuous(const ConExpr& c, IntPropLevel) {
        FloatRef x = float_variable(model, floats, c[0], c.id);
        FloatRef y = float_variable(model, floats, c[1], c.id);
        const std::string message = "float literal expected in " + c.id;
        piecewise_linear_non_continuous(model, x, y, float_literals(c[2], 0, message), float_literals(c[3], 0, message),
                                        float_literals(c[4], 0, message), float_literals(c[5], 0, message));
        mark_defined_variable(c, c[1]);
    }

    template <bool literal>
    void
    ModelRoute::post_float_if_then_else(const ConExpr& c, IntPropLevel) {
        const auto controls = bool_array(model, bools, c[0], c.id);
        const auto result = float_variable(model, floats, c[2], c.id);
        if (literal)
            ite(model, controls, float_literals(c[1], 0, "float literal expected in " + c.id), result);
        else
            ite(model, controls, float_array(model, floats, c[1], c.id), result);
        mark_defined_variable(c, c[2]);
    }

#ifdef GECODE_HAS_MPFR
    template <FloatFunction function>
    void
    ModelRoute::post_float_function(const ConExpr& c, IntPropLevel) {
        FloatRef input = float_variable(model, floats, c[0], c.id);
        FloatRef result = float_variable(model, floats, c[1], c.id);
        switch (function) {
        case FloatFunction::Exp:
            exp(model, input, result);
            break;
        case FloatFunction::Ln:
            log(model, input, result);
            break;
        case FloatFunction::Log10:
            log10(model, input, result);
            break;
        case FloatFunction::Log2:
            log2(model, input, result);
            break;
        case FloatFunction::Asin:
            asin(model, input, result);
            break;
        case FloatFunction::Sin:
            sin(model, input, result);
            break;
        case FloatFunction::Acos:
            acos(model, input, result);
            break;
        case FloatFunction::Cos:
            cos(model, input, result);
            break;
        case FloatFunction::Atan:
            atan(model, input, result);
            break;
        case FloatFunction::Tan:
            tan(model, input, result);
            break;
        }
        mark_defined_variable(c, c.args->a.back());
    }

    void
    ModelRoute::post_float_pow_base(const ConExpr& c, IntPropLevel) {
        const FloatRef exponent = float_variable(model, floats, c[1], c.id);
        pow(model, c[0]->get_float(), exponent, float_variable(model, floats, c[2], c.id));
        mark_defined_variable(c, c[2]);
    }
#endif

    template <FloatRelType frt>
    void
    ModelRoute::post_float_lex(const ConExpr& c, IntPropLevel) {
        std::vector<FloatRef> left = float_array(model, floats, c[0], c.id);
        std::vector<FloatRef> right = float_array(model, floats, c[1], c.id);
        rel(model, left, frt, right);
    }

    template <FloatRelType frt>
    void
    ModelRoute::post_float_monotone(const ConExpr& c, IntPropLevel) {
        std::vector<FloatRef> variables = float_array(model, floats, c[0], c.id);
        rel(model, variables, frt);
    }

    template <bool minimum>
    void
    ModelRoute::post_float_array_extremum(const ConExpr& c, IntPropLevel) {
        std::vector<FloatRef> variables = float_array(model, floats, c[1], c.id);
        FloatRef result = float_variable(model, floats, c[0], c.id);
        if (minimum)
            min(model, variables, result);
        else
            max(model, variables, result);
        mark_defined_variable(c, c[0]);
    }

    template <FloatOperation operation>
    void
    ModelRoute::post_gecode_float_array_extremum(const ConExpr& c, IntPropLevel) {
        static_assert(operation == FloatOperation::Min || operation == FloatOperation::Max,
                      "an array extremum is a minimum or a maximum");
        const std::vector<FloatRef> variables = float_array(model, floats, c[0], c.id);
        const FloatRef result = float_variable(model, floats, c[1], c.id);
        if (operation == FloatOperation::Min)
            min(model, variables, result);
        else
            max(model, variables, result);
        mark_defined_variable(c, c[1]);
    }

    template <bool minimum>
    void
    ModelRoute::post_float_arg_extremum(const ConExpr& c, IntPropLevel) {
        if (!c[1]->is_int())
            throw AST::TypeError("invalid float argument-order arguments in " + c.id);
        std::vector<FloatRef> variables = float_array(model, floats, c[0], c.id);
        const int offset = c[1]->get_int();
        IntRef result = int_variable(model, ints, c[2], c.id);
        if (minimum)
            argmin(model, variables, offset, result);
        else
            argmax(model, variables, offset, result);
        mark_defined_variable(c, c[2]);
    }

    void
    ModelRoute::post_float_arg_sort(const ConExpr& c, IntPropLevel) {
        if (!c[1]->is_int())
            throw AST::TypeError("invalid float argument-order arguments in " + c.id);
        std::vector<FloatRef> variables = float_array(model, floats, c[0], c.id);
        arg_sort(model, c[1]->get_int(), variables, int_array(model, ints, c[2], c.id));
    }

#endif

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
