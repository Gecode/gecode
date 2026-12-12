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

#include <algorithm>
#include <gecode/flatzinc/model-route-internal.hh>
#include <gecode/model/records/flow.hh>
#include <cmath>
#include <limits>
#include <tuple>
#include <utility>

namespace Gecode::FlatZinc {

    using namespace ModelRouteDetail;

    namespace {

        // Relation codes are documented in gecode_fzn.mzn.
        IntRelType
        int_relation_type(AST::Node* arg) {
            switch (arg->get_int()) {
            case 1:
                return IRT_EQ;
            case 2:
                return IRT_NQ;
            case 3:
                return IRT_LQ;
            case 4:
                return IRT_LT;
            case 5:
                return IRT_GQ;
            case 6:
                return IRT_GR;
            default:
                throw FlatZinc::Error("Model FlatZinc constraint", "invalid integer relation");
            }
        }

        /// MDP_DECOMPOSED under gecode_decomposed_propagation, else MDP_SINGLE
        MinDistancePropKind
        minimum_distance_kind(const ConExpr& c) {
            return c.ann != nullptr && c.ann->has_atom("gecode_decomposed_propagation") ? MDP_DECOMPOSED : MDP_SINGLE;
        }

        /// The string \a node of a blackbox annotation, where \a what names it
        std::string
        blackbox_string(AST::Node* node, const char* what) {
            if ((node == nullptr) || !node->is_string())
                throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                      std::string("Malformed blackbox annotation: ") + what + " must be a string.");
            return node->get_string();
        }

        void
        blackbox_source(AST::Node* annotation, std::string& mode, std::string& target,
                        std::vector<std::string>& arguments) {
            AST::Call* call = nullptr;
            const bool has_dll = annotation && annotation->has_call("blackbox_dll");
            const bool has_exec = annotation && annotation->has_call("blackbox_exec");
            if (has_dll && has_exec)
                throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                      "Blackbox constraint has multiple execution method annotations.");
            if (has_dll) {
                call = annotation->get_call("blackbox_dll");
                mode = "dll";
            } else if (has_exec) {
                call = annotation->get_call("blackbox_exec");
                mode = "exec";
            } else {
                throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                      "Blackbox constraint is missing a valid annotation specifying execution method.");
            }
            if ((call == nullptr) || (call->args == nullptr))
                throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                      "Malformed blackbox annotation: missing target.");
            if (AST::Array* array = dynamic_cast<AST::Array*>(call->args)) {
                if (array->a.size() != 2)
                    throw FlatZinc::Error(
                        "Model FlatZinc constraint annotation",
                        "Malformed blackbox annotation: expected a target string and an argument array.");
                target = blackbox_string(array->a[0], "target");
                if (!array->a[1]->is_array())
                    throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                          "Malformed blackbox annotation: argument list must be an array of strings.");
                for (AST::Node* argument : array->a[1]->get_array()->a)
                    arguments.push_back(blackbox_string(argument, "argument"));
            } else {
                target = blackbox_string(call->args, "target");
            }
        }

        /// Return the route space owning the blackbox context of \a home.
        ModelRouteSpace&
        blackbox_space(Space& home, const std::string& predicate) {
            if (auto* route = dynamic_cast<ModelRouteSpace*>(&home))
                return *route;
            throw FlatZinc::Error("Model FlatZinc constraint",
                                  predicate + " requires a FlatZinc Model route space; spaces built "
                                              "through CompiledModel::root() have no blackbox context");
        }

        bool
        checked_power_product(std::int64_t left, std::int64_t right, std::int64_t& product) {
            if (left > 0) {
                if ((right > 0 && left > Int::Limits::max / right) || (right < 0 && right < Int::Limits::min / left))
                    return false;
            } else if (left < 0) {
                if ((right > 0 && left < Int::Limits::min / right) || (right < 0 && left < Int::Limits::max / right))
                    return false;
            }
            product = left * right;
            return true;
        }

        /// Whether the integer arithmetic \a opcode holds for the constants
        /// \a a, \a b and, for a ternary opcode, \a z.
        bool
        constant_arithmetic_holds(ModelIntArithmeticOpcode opcode, std::int64_t a, std::int64_t b, std::int64_t z) {
            switch (opcode) {
            case ModelIntArithmeticOpcode::IntAbs:
                return (a < 0 ? -a : a) == b;
            case ModelIntArithmeticOpcode::IntPlus:
                return a + b == z;
            case ModelIntArithmeticOpcode::IntMinus:
                return a - b == z;
            case ModelIntArithmeticOpcode::IntTimes:
                return a * b == z;
            case ModelIntArithmeticOpcode::IntDiv:
                return b != 0 && a / b == z;
            case ModelIntArithmeticOpcode::IntMod:
                return b != 0 && a % b == z;
            case ModelIntArithmeticOpcode::IntNegate:
                return a == -b;
            case ModelIntArithmeticOpcode::IntPow: {
                if (b < 0)
                    throw Int::OutOfLimits("gecode_int_pow");
                std::int64_t value = 1, base = a, exponent = b;
                while (exponent) {
                    if ((exponent & 1) && !checked_power_product(value, base, value))
                        return false;
                    exponent >>= 1;
                    if (exponent && !checked_power_product(base, base, base))
                        return false;
                }
                return value == z;
            }
            case ModelIntArithmeticOpcode::IntNRoot:
            case ModelIntArithmeticOpcode::IntSqr:
            case ModelIntArithmeticOpcode::IntSqrt:
                break;
            }
            throw std::logic_error("generated arithmetic opcode is not a source predicate");
        }

        int
        element_offset(int minimum, const std::string& name) {
            if (minimum == std::numeric_limits<int>::min())
                throw Int::OutOfLimits(name.c_str());
            return -minimum;
        }

        /// The element payload of an element predicate: its constants when
        /// every entry is a literal, otherwise its variables.
        struct ElementPayload {
            bool constant;
            IntArgs constants;
            std::vector<IntRef> integers;
            std::vector<BoolRef> booleans;
        };

        ElementPayload
        element_payload(Model& model, const std::vector<IntRef>& ints, const std::vector<BoolRef>& bools,
                        AST::Array* nodes, bool boolean, const std::string& name) {
            ElementPayload payload{true, IntArgs(), {}, {}};
            for (AST::Node* node : nodes->a)
                if (boolean ? !node->is_bool() : !node->is_int()) {
                    payload.constant = false;
                    break;
                }
            if (payload.constant) {
                payload.constants = IntArgs(static_cast<int>(nodes->a.size()));
                for (std::size_t i = 0; i < nodes->a.size(); i++)
                    payload.constants[static_cast<int>(i)] =
                        boolean ? (nodes->a[i]->get_bool() ? 1 : 0) : nodes->a[i]->get_int();
            } else if (boolean) {
                payload.booleans.reserve(nodes->a.size());
                for (AST::Node* node : nodes->a)
                    payload.booleans.push_back(bool_variable(model, bools, node, name));
            } else {
                payload.integers.reserve(nodes->a.size());
                for (AST::Node* node : nodes->a)
                    payload.integers.push_back(int_variable(model, ints, node, name));
            }
            return payload;
        }

        /// The relation \a irt between \a left and \a right
        Model::IntRelation
        int_relation(IntRelType irt, const Model::IntExpr& left, const Model::IntExpr& right) {
            switch (irt) {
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
                break;
            }
            throw std::logic_error("invalid integer relation");
        }

        /// Whether some variable occurs twice in \a variables
        bool
        has_repeated_variable(const std::vector<IntRef>& variables) {
            std::vector<std::uint64_t> ids;
            ids.reserve(variables.size());
            for (IntRef variable : variables)
                ids.push_back(variable.id());
            std::ranges::sort(ids);
            return std::ranges::adjacent_find(ids) != ids.end();
        }

        /// Replace each repeat of a variable x with offset o in \a variables
        /// and \a offsets by a new variable equal to x + o with offset 0, as
        /// native distinct rejects shared variables. Return false, replacing
        /// nothing more, when a variable occurs twice with the same offset.
        bool
        unshare_offset_variables(Model& model, IntArgs& offsets, std::vector<IntRef>& variables) {
            struct Entry {
                std::uint64_t id;
                int offset;
                std::size_t index;
            };
            std::vector<Entry> entries;
            entries.reserve(variables.size());
            for (std::size_t i = 0; i < variables.size(); i++)
                entries.push_back({variables[i].id(), offsets[static_cast<int>(i)], i});
            std::ranges::sort(entries, [](const Entry& left, const Entry& right) {
                return std::tie(left.id, left.offset, left.index) < std::tie(right.id, right.offset, right.index);
            });
            for (std::size_t i = 1; i < entries.size(); i++) {
                if (entries[i].id != entries[i - 1].id)
                    continue;
                if (entries[i].offset == entries[i - 1].offset)
                    return false;
                const int index = static_cast<int>(entries[i].index);
                const IntRef copy = model.int_var(Int::Limits::min, Int::Limits::max);
                rel(model, Model::IntExpr(copy) == Model::IntExpr(variables[index]) + offsets[index], IPL_DOM);
                variables[index] = copy;
                offsets[index] = 0;
            }
            return true;
        }

        /// \a selector, or an equal copy when it occurs in \a values, since
        /// integer argmin and argmax reject a selector inside their array
        IntRef
        unshared_selector(Model& model, const std::vector<IntRef>& values, IntRef selector) {
            for (IntRef value : values)
                if (value.id() == selector.id()) {
                    const IntRef copy = model.int_var(Int::Limits::min, Int::Limits::max);
                    rel(model, Model::IntExpr(copy) == Model::IntExpr(selector), IPL_DOM);
                    return copy;
                }
            return selector;
        }

        /// Post the element constraint of shape \a shape selecting \a result
        /// from \a values by the first index \a first of \a c
        template <class Values, class Result>
        void
        post_element_values(Model& model, const std::vector<IntRef>& ints, const ConExpr& c, const Values& values,
                            IntRef first, const Result& result, ElementShape shape, IntPropLevel ipl) {
            if (shape != ElementShape::TwoDimensional) {
                const int offset = shape == ElementShape::Offset ? element_offset(c[1]->get_int(), c.id) : -1;
                element(model, values, first, offset, result, ipl);
                return;
            }
            const IntRef second = int_variable(model, ints, c[1], c.id);
            const IntSet rows = int_set(c[3]);
            const IntSet columns = int_set(c[4]);
            if (!rows.size() || !columns.size())
                throw std::invalid_argument(c.id + ": empty index set");
            // The second selector picks the column.
            element(model, values, second, element_offset(columns.min(), c.id), columns.size(), first,
                    element_offset(rows.min(), c.id), rows.size(), result, ipl);
        }

        /// Whether \a node is an array of integer literals.
        bool
        all_int_literals(AST::Node* node) {
            if (!node->is_array())
                return false;
            for (AST::Node* value : node->get_array()->a)
                if (!value->is_int())
                    return false;
            return true;
        }

    } // namespace

    ModelRoute::PredicateRows
    ModelRoute::int_predicate_rows() {
        static const PredicateRow rows[] = {
            prefixed("all_different_int", {1, 1}, &ModelRoute::post_all_different),
            prefixed("all_different_offset", {2, 2}, &ModelRoute::post_all_different_offset),
            exact("gecode_all_different_offset_fzn", {2, 2}, &ModelRoute::post_all_different_offset),
            prefixed("all_equal_int", {1, 1}, &ModelRoute::post_all_equal),
            prefixed("int_eq", {2, 2}, &ModelRoute::post_int_relation<IRT_EQ, BoolForm::Direct>),
            prefixed("int_ne", {2, 2}, &ModelRoute::post_int_relation<IRT_NQ, BoolForm::Direct>),
            prefixed("int_ge", {2, 2}, &ModelRoute::post_int_relation<IRT_GQ, BoolForm::Direct>),
            prefixed("int_gt", {2, 2}, &ModelRoute::post_int_relation<IRT_GR, BoolForm::Direct>),
            prefixed("int_le", {2, 2}, &ModelRoute::post_int_relation<IRT_LQ, BoolForm::Direct>),
            prefixed("int_lt", {2, 2}, &ModelRoute::post_int_relation<IRT_LT, BoolForm::Direct>),
            prefixed("int_eq_reif", {3, 3}, &ModelRoute::post_int_relation<IRT_EQ, BoolForm::Reif>),
            prefixed("int_ne_reif", {3, 3}, &ModelRoute::post_int_relation<IRT_NQ, BoolForm::Reif>),
            prefixed("int_ge_reif", {3, 3}, &ModelRoute::post_int_relation<IRT_GQ, BoolForm::Reif>),
            prefixed("int_gt_reif", {3, 3}, &ModelRoute::post_int_relation<IRT_GR, BoolForm::Reif>),
            prefixed("int_le_reif", {3, 3}, &ModelRoute::post_int_relation<IRT_LQ, BoolForm::Reif>),
            prefixed("int_lt_reif", {3, 3}, &ModelRoute::post_int_relation<IRT_LT, BoolForm::Reif>),
            prefixed("int_eq_imp", {3, 3}, &ModelRoute::post_int_relation<IRT_EQ, BoolForm::Imp>),
            prefixed("int_ne_imp", {3, 3}, &ModelRoute::post_int_relation<IRT_NQ, BoolForm::Imp>),
            prefixed("int_ge_imp", {3, 3}, &ModelRoute::post_int_relation<IRT_GQ, BoolForm::Imp>),
            prefixed("int_gt_imp", {3, 3}, &ModelRoute::post_int_relation<IRT_GR, BoolForm::Imp>),
            prefixed("int_le_imp", {3, 3}, &ModelRoute::post_int_relation<IRT_LQ, BoolForm::Imp>),
            prefixed("int_lt_imp", {3, 3}, &ModelRoute::post_int_relation<IRT_LT, BoolForm::Imp>),
            prefixed("int_lin_eq", {3, 3}, &ModelRoute::post_int_linear<IRT_EQ, BoolForm::Direct>),
            prefixed("int_lin_eq_reif", {4, 4}, &ModelRoute::post_int_linear<IRT_EQ, BoolForm::Reif>),
            prefixed("int_lin_eq_imp", {4, 4}, &ModelRoute::post_int_linear<IRT_EQ, BoolForm::Imp>),
            prefixed("int_lin_ne", {3, 3}, &ModelRoute::post_int_linear<IRT_NQ, BoolForm::Direct>),
            prefixed("int_lin_ne_reif", {4, 4}, &ModelRoute::post_int_linear<IRT_NQ, BoolForm::Reif>),
            prefixed("int_lin_ne_imp", {4, 4}, &ModelRoute::post_int_linear<IRT_NQ, BoolForm::Imp>),
            prefixed("int_lin_le", {3, 3}, &ModelRoute::post_int_linear<IRT_LQ, BoolForm::Direct>),
            prefixed("int_lin_le_reif", {4, 4}, &ModelRoute::post_int_linear<IRT_LQ, BoolForm::Reif>),
            prefixed("int_lin_le_imp", {4, 4}, &ModelRoute::post_int_linear<IRT_LQ, BoolForm::Imp>),
            prefixed("int_lin_lt", {3, 3}, &ModelRoute::post_int_linear<IRT_LT, BoolForm::Direct>),
            prefixed("int_lin_lt_reif", {4, 4}, &ModelRoute::post_int_linear<IRT_LT, BoolForm::Reif>),
            prefixed("int_lin_lt_imp", {4, 4}, &ModelRoute::post_int_linear<IRT_LT, BoolForm::Imp>),
            prefixed("int_lin_ge", {3, 3}, &ModelRoute::post_int_linear<IRT_GQ, BoolForm::Direct>),
            prefixed("int_lin_ge_reif", {4, 4}, &ModelRoute::post_int_linear<IRT_GQ, BoolForm::Reif>),
            prefixed("int_lin_ge_imp", {4, 4}, &ModelRoute::post_int_linear<IRT_GQ, BoolForm::Imp>),
            prefixed("int_lin_gt", {3, 3}, &ModelRoute::post_int_linear<IRT_GR, BoolForm::Direct>),
            prefixed("int_lin_gt_reif", {4, 4}, &ModelRoute::post_int_linear<IRT_GR, BoolForm::Reif>),
            prefixed("int_lin_gt_imp", {4, 4}, &ModelRoute::post_int_linear<IRT_GR, BoolForm::Imp>),
            prefixed("int_plus", {3, 3}, &ModelRoute::post_int_arithmetic<ModelIntArithmeticOpcode::IntPlus>),
            prefixed("int_minus", {3, 3}, &ModelRoute::post_int_arithmetic<ModelIntArithmeticOpcode::IntMinus>),
            prefixed("int_times", {3, 3}, &ModelRoute::post_int_arithmetic<ModelIntArithmeticOpcode::IntTimes>),
            exact("gecode_int_pow", {3, 3}, &ModelRoute::post_int_arithmetic<ModelIntArithmeticOpcode::IntPow>),
            prefixed("int_div", {3, 3}, &ModelRoute::post_int_arithmetic<ModelIntArithmeticOpcode::IntDiv>),
            prefixed("int_mod", {3, 3}, &ModelRoute::post_int_arithmetic<ModelIntArithmeticOpcode::IntMod>),
            prefixed("int_min", {3, 3}, &ModelRoute::post_int_extremum<true>),
            prefixed("int_max", {3, 3}, &ModelRoute::post_int_extremum<false>),
            prefixed("int_abs", {2, 2}, &ModelRoute::post_int_arithmetic<ModelIntArithmeticOpcode::IntAbs>),
            prefixed("int_negate", {2, 2}, &ModelRoute::post_int_arithmetic<ModelIntArithmeticOpcode::IntNegate>),
            prefixed("array_int_element", {3, 3}, &ModelRoute::post_element<false, ElementShape::OneBased>),
            prefixed("array_var_int_element", {3, 3}, &ModelRoute::post_element<false, ElementShape::OneBased>),
            exact("gecode_int_element", {4, 4}, &ModelRoute::post_element<false, ElementShape::Offset>),
            exact("gecode_var_int_element", {4, 4}, &ModelRoute::post_element<false, ElementShape::Offset>),
            exact("gecode_int_element2d", {6, 6}, &ModelRoute::post_element<false, ElementShape::TwoDimensional>),
            prefixed("array_bool_element", {3, 3}, &ModelRoute::post_element<true, ElementShape::OneBased>),
            prefixed("array_var_bool_element", {3, 3}, &ModelRoute::post_element<true, ElementShape::OneBased>),
            exact("gecode_bool_element", {4, 4}, &ModelRoute::post_element<true, ElementShape::Offset>),
            exact("gecode_var_bool_element", {4, 4}, &ModelRoute::post_element<true, ElementShape::Offset>),
            exact("gecode_bool_element2d", {6, 6}, &ModelRoute::post_element<true, ElementShape::TwoDimensional>),
            prefixed("int_in", {2, 2}, &ModelRoute::post_int_domain<BoolForm::Direct>),
            prefixed("int_in_reif", {3, 3}, &ModelRoute::post_int_domain<BoolForm::Reif>),
            prefixed("int_in_imp", {3, 3}, &ModelRoute::post_int_domain<BoolForm::Imp>),
#ifndef GECODE_HAS_SET_VARS
            prefixed("set_in", {2, 2}, &ModelRoute::post_int_domain<BoolForm::Direct>),
            prefixed("set_in_reif", {3, 3}, &ModelRoute::post_int_domain<BoolForm::Reif>),
            prefixed("set_in_imp", {3, 3}, &ModelRoute::post_int_domain<BoolForm::Imp>),
#endif
            prefixed("array_int_lt", {2, 2}, &ModelRoute::post_lex<false, IRT_LT>),
            prefixed("array_int_lq", {2, 2}, &ModelRoute::post_lex<false, IRT_LQ>),
            prefixed("array_bool_lt", {2, 2}, &ModelRoute::post_lex<true, IRT_LT>),
            prefixed("array_bool_lq", {2, 2}, &ModelRoute::post_lex<true, IRT_LQ>),
            prefixed("count", {3, 3}, &ModelRoute::post_count<BoolForm::Direct>),
            prefixed("count_reif", {4, 4}, &ModelRoute::post_count<BoolForm::Reif>),
            prefixed("count_imp", {4, 4}, &ModelRoute::post_count<BoolForm::Imp>),
            prefixed("count_eq", {3, 3}, &ModelRoute::post_count<BoolForm::Direct>),
            prefixed("count_eq_reif", {4, 4}, &ModelRoute::post_count<BoolForm::Reif>),
            prefixed("count_eq_imp", {4, 4}, &ModelRoute::post_count<BoolForm::Imp>),
            prefixed("at_least_int", {3, 3}, &ModelRoute::post_count_bound<IRT_GQ>),
            prefixed("at_most_int", {3, 3}, &ModelRoute::post_count_bound<IRT_LQ>),
            exact("gecode_bin_packing_load", {4, 4}, &ModelRoute::post_bin_packing_load),
            exact("gecode_knapsack", {5, 5}, &ModelRoute::post_knapsack),
            exact("fzn_write", {4, 4}, &ModelRoute::post_array_update<ArrayUpdate::Write>),
            exact("fzn_writes", {4, 4}, &ModelRoute::post_array_update<ArrayUpdate::Writes>),
            exact("fzn_writes_seq", {4, 4}, &ModelRoute::post_array_update<ArrayUpdate::WritesSequence>),
            exact("gecode_write_offset", {5, 5}, &ModelRoute::post_array_update<ArrayUpdate::Write>),
            exact("gecode_writes_offset", {5, 5}, &ModelRoute::post_array_update<ArrayUpdate::Writes>),
            exact("gecode_writes_seq_offset", {5, 5}, &ModelRoute::post_array_update<ArrayUpdate::WritesSequence>),
            exact("gecode_global_cardinality", {3, 3}, &ModelRoute::post_global_cardinality<false>),
            exact("gecode_global_cardinality_closed", {3, 3}, &ModelRoute::post_global_cardinality<true>),
            prefixed("global_cardinality_low_up", {4, 4}, &ModelRoute::post_global_cardinality_bounds<false>),
            prefixed("global_cardinality_low_up_closed", {4, 4}, &ModelRoute::post_global_cardinality_bounds<true>),
            prefixed("array_int_minimum", {2, 2}, &ModelRoute::post_array_int_extremum<true>),
            prefixed("array_int_maximum", {2, 2}, &ModelRoute::post_array_int_extremum<false>),
            exact("gecode_minimum_arg_int_offset", {3, 3}, &ModelRoute::post_arg_extremum<true, false>),
            exact("gecode_maximum_arg_int_offset", {3, 3}, &ModelRoute::post_arg_extremum<false, false>),
            exact("gecode_minimum_arg_bool_offset", {3, 3}, &ModelRoute::post_arg_extremum<true, true>),
            exact("gecode_maximum_arg_bool_offset", {3, 3}, &ModelRoute::post_arg_extremum<false, true>),
            exact("gecode_regular", {6, 6}, &ModelRoute::post_regular),
            exact("gecode_cost_regular", {8, 8}, &ModelRoute::post_cost_regular),
            exact("gecode_regular_nfa", {6, 6}, &ModelRoute::post_regular_nfa),
            exact("gecode_regular_nfa_set", {7, 7}, &ModelRoute::post_regular_nfa_set),
            exact("gecode_regular_set", {7, 7}, &ModelRoute::post_regular_set),
            prefixed("sort", {2, 2}, &ModelRoute::post_sort),
            prefixed("inverse_offsets", {4, 4}, &ModelRoute::post_inverse_offsets),
            prefixed("increasing_int", {1, 1}, &ModelRoute::post_monotone<false, IRT_LQ>),
            prefixed("strictly_increasing_int", {1, 1}, &ModelRoute::post_monotone<false, IRT_LT>),
            prefixed("increasing_bool", {1, 1}, &ModelRoute::post_monotone<true, IRT_LQ>),
            prefixed("decreasing_int", {1, 1}, &ModelRoute::post_monotone<false, IRT_GQ>),
            prefixed("decreasing_bool", {1, 1}, &ModelRoute::post_monotone<true, IRT_GQ>),
            exact("gecode_table_int", {2, 2}, &ModelRoute::post_table<false, BoolForm::Direct>),
            exact("gecode_table_int_reif", {3, 3}, &ModelRoute::post_table<false, BoolForm::Reif>),
            exact("gecode_table_int_imp", {3, 3}, &ModelRoute::post_table<false, BoolForm::Imp>),
            exact("gecode_table_bool", {2, 2}, &ModelRoute::post_table<true, BoolForm::Direct>),
            exact("gecode_table_bool_reif", {3, 3}, &ModelRoute::post_table<true, BoolForm::Reif>),
            exact("gecode_table_bool_imp", {3, 3}, &ModelRoute::post_table<true, BoolForm::Imp>),
            prefixed("cumulatives", {4, 7}, &ModelRoute::post_cumulatives),
            exact("gecode_among_seq_int", {5, 5}, &ModelRoute::post_int_sequence),
            exact("gecode_schedule_unary", {2, 2}, &ModelRoute::post_unary_schedule<false>),
            exact("gecode_schedule_unary_optional", {3, 3}, &ModelRoute::post_unary_schedule<true>),
            exact("gecode_schedule_cumulative_optional", {5, 5}, &ModelRoute::post_optional_cumulative),
            exact("gecode_schedule_cumulative_end", {10, 10}, &ModelRoute::post_cumulative_end),
            exact("gecode_span_optional", {6, 6}, &ModelRoute::post_optional_span<false>),
            exact("gecode_alternative_optional", {6, 6}, &ModelRoute::post_optional_span<true>),
            exact("gecode_nooverlap", {4, 5}, &ModelRoute::post_nooverlap),
            exact("gecode_nooverlap_fzn", {4, 5}, &ModelRoute::post_nooverlap),
            exact("gecode_precede", {3, 3}, &ModelRoute::post_precede),
            prefixed("nvalue", {2, 2}, &ModelRoute::post_nvalue),
            prefixed("among", {3, 3}, &ModelRoute::post_among),
            prefixed("member_int", {2, 2}, &ModelRoute::post_member<false, BoolForm::Direct>),
            exact("gecode_member_int_reif", {3, 3}, &ModelRoute::post_member<false, BoolForm::Reif>),
            prefixed("member_bool", {2, 2}, &ModelRoute::post_member<true, BoolForm::Direct>),
            exact("gecode_member_bool_reif", {3, 3}, &ModelRoute::post_member<true, BoolForm::Reif>),
            exact("gecode_unary_flex", {3, 3}, &ModelRoute::post_unary_flex<false>),
            exact("gecode_cumulative_flex", {5, 5}, &ModelRoute::post_cumulative_flex<false>),
            exact("gecode_cumulatives_flex", {4, 7}, &ModelRoute::post_cumulatives),
            exact("gecode_unary_flex_optional", {4, 4}, &ModelRoute::post_unary_flex<true>),
            exact("gecode_cumulative_flex_optional", {6, 6}, &ModelRoute::post_cumulative_flex<true>),
            exact("gecode_array_int_ne", {2, 2}, &ModelRoute::post_lex<false, IRT_NQ>),
            exact("gecode_not_all_equal_int", {1, 1}, &ModelRoute::post_monotone<false, IRT_NQ>),
            exact("gecode_array_bool_ne", {2, 2}, &ModelRoute::post_lex<true, IRT_NQ>),
            exact("gecode_inter_distance", {2, 2}, &ModelRoute::post_inter_distance),
            exact("gecode_inter_distance_fzn", {2, 2}, &ModelRoute::post_inter_distance),
            exact("gecode_sort_permutation", {4, 4}, &ModelRoute::post_sort_permutation),
            prefixed("arg_sort_int_offset", {3, 3}, &ModelRoute::post_arg_sort),
            exact("gecode_count_int_fzn", {4, 4}, &ModelRoute::post_count_relation),
            exact("gecode_count_matches_fzn", {4, 4}, &ModelRoute::post_count_matches),
            exact("gecode_int_ite", {4, 4}, &ModelRoute::post_int_ite),
            exact("gecode_gcd_int", {3, 3}, &ModelRoute::post_gcd<BoolForm::Direct>),
            exact("gecode_gcd_int_reif", {4, 4}, &ModelRoute::post_gcd<BoolForm::Reif>),
            exact("gecode_gcd_int_imp", {4, 4}, &ModelRoute::post_gcd<BoolForm::Imp>),
            exact("gecode_divides_int", {2, 2}, &ModelRoute::post_divides<BoolForm::Direct>),
            exact("gecode_divides_int_reif", {3, 3}, &ModelRoute::post_divides<BoolForm::Reif>),
            exact("gecode_divides_int_imp", {3, 3}, &ModelRoute::post_divides<BoolForm::Imp>),
            exact("gecode_product_int", {2, 2}, &ModelRoute::post_product<BoolForm::Direct>),
            exact("gecode_product_int_reif", {3, 3}, &ModelRoute::post_product<BoolForm::Reif>),
            exact("gecode_product_int_imp", {3, 3}, &ModelRoute::post_product<BoolForm::Imp>),
            exact("gecode_product_mod_fixed_fzn", {3, 3},
                  &ModelRoute::post_product_mod<ModulusForm::Literal, BoolForm::Direct>),
            exact("gecode_product_mod_fixed_fzn_reif", {4, 4},
                  &ModelRoute::post_product_mod<ModulusForm::Literal, BoolForm::Reif>),
            exact("gecode_product_mod_fixed_fzn_imp", {4, 4},
                  &ModelRoute::post_product_mod<ModulusForm::Literal, BoolForm::Imp>),
            exact("gecode_product_mod_var_fzn", {3, 3},
                  &ModelRoute::post_product_mod<ModulusForm::Variable, BoolForm::Direct>),
            exact("gecode_product_mod_var_fzn_reif", {4, 4},
                  &ModelRoute::post_product_mod<ModulusForm::Variable, BoolForm::Reif>),
            exact("gecode_product_mod_var_fzn_imp", {4, 4},
                  &ModelRoute::post_product_mod<ModulusForm::Variable, BoolForm::Imp>),
            exact("gecode_minimum_distance_fzn", {4, 5}, &ModelRoute::post_minimum_distance),
            exact("gecode_minimum_distance_required_fzn", {4, 5}, &ModelRoute::post_minimum_distance),
            exact("gecode_int_nroot", {3, 3}, &ModelRoute::post_int_nroot),
            exact("gecode_nooverlap_optional", {5, 5}, &ModelRoute::post_nooverlap_optional),
            exact("gecode_all_different_optional", {2, 2}, &ModelRoute::post_all_different_optional),
            exact("gecode_all_different_except", {2, 2}, &ModelRoute::post_all_different_except_value),
            exact("gecode_regular_nfa_int_fzn", {7, 7}, &ModelRoute::post_regular_nfa_symbol_count),
            exact("gecode_nooverlap_flex_optional", {7, 7}, &ModelRoute::post_nooverlap_flex),
            exact("gecode_arg_min_int", {4, 4}, &ModelRoute::post_arg_extremum<true, false>),
            exact("gecode_arg_max_int", {4, 4}, &ModelRoute::post_arg_extremum<false, false>),
            exact("gecode_arg_min_bool", {4, 4}, &ModelRoute::post_arg_extremum<true, true>),
            exact("gecode_arg_max_bool", {4, 4}, &ModelRoute::post_arg_extremum<false, true>),
            exact("gecode_blackbox", {4, 4}, &ModelRoute::post_blackbox),
            exact("gecode_blackbox_bounds", {3, 3}, &ModelRoute::post_blackbox_bounds),
            exact("alldifferent", {1, 1}, &ModelRoute::post_all_different),
            exact("all_different", {1, 1}, &ModelRoute::post_all_different),
            exact("all_equal", {1, 1}, &ModelRoute::post_all_equal),
            exact("all_different_except", {2, 2}, &ModelRoute::post_all_different_except),
            exact("fzn_all_different_except", {2, 2}, &ModelRoute::post_all_different_except),
            exact("fzn_exactly_int", {3, 3}, &ModelRoute::post_count_bound<IRT_EQ>),
        };
        return {rows, sizeof(rows) / sizeof(rows[0])};
    }

    template <IntRelType irt, BoolForm form>
    void
    ModelRoute::post_int_relation(const ConExpr& c, IntPropLevel ipl) {
        if (form != BoolForm::Direct) {
            const bool controlled_definition =
                form == BoolForm::Reif || (c.ann != nullptr && c.ann->has_call("defines_var"));
            if (controlled_definition && form == BoolForm::Reif)
                mark_defined_variable(c, c[2]);
            else if (controlled_definition)
                check_defined_variable(c, c[2]);
        }
        const Model::IntExpr left = int_expression(ints, c[0], c.id);
        const Model::IntExpr right = int_expression(ints, c[1], c.id);
        const Model::IntRelation relation = int_relation(irt, left, right);
        if (form == BoolForm::Direct)
            rel(model, relation, ipl);
        else
            rel(model, relation, bool_control(model, bools, form, c[2], c.id), ipl);
    }

    template <IntRelType irt, BoolForm form>
    void
    ModelRoute::post_int_linear(const ConExpr& c, IntPropLevel ipl) {
        const bool reified = form == BoolForm::Reif;
        const bool implication = form == BoolForm::Imp;
        AST::Array* coefficient_nodes = c[0]->get_array();
        AST::Array* variable_nodes = c[1]->get_array();
        if (coefficient_nodes->a.size() != variable_nodes->a.size())
            throw Int::ArgumentSizeMismatch("int_lin");
        const std::vector<IntRef> variables = int_array(model, ints, c[1], c.id, "pure integer variable array");
        AST::Call* definition = form == BoolForm::Direct && irt == IRT_EQ ? defines_var_call(c) : nullptr;
        AST::Node* defining_target = definition == nullptr ? nullptr : definition->args;
        if (definition != nullptr) {
            if (defining_target == nullptr || !defining_target->is_int_var())
                throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                      "defines_var requires an integer result on int_lin_eq", c.ann);
            if (defining_target->get_int_var() < 0 ||
                static_cast<std::size_t>(defining_target->get_int_var()) >= ints.size())
                throw AST::TypeError("invalid integer defines_var target in int_lin_eq");
        }
        if (reified)
            mark_defined_variable(c, c[3]);
        else if (implication)
            check_defined_variable(c, c[3]);
        IntArgs coefficients(static_cast<int>(coefficient_nodes->a.size()));
        std::vector<std::pair<std::uint64_t, int>> repeated;
        repeated.reserve(variable_nodes->a.size());
        for (std::size_t i = 0; i < coefficient_nodes->a.size(); i++) {
            coefficients[static_cast<int>(i)] = coefficient_nodes->a[i]->get_int();
            Int::Limits::check(coefficients[static_cast<int>(i)], "Model FlatZinc int_lin");
            if (variable_nodes->a[i]->is_int_var())
                repeated.emplace_back(variables[i].id(), coefficients[static_cast<int>(i)]);
        }
        const int right = c[2]->get_int();
        Int::Limits::check(right, "Model FlatZinc int_lin");
        const unsigned int propagation = static_cast<unsigned int>(ipl);
        if (propagation > static_cast<unsigned int>(IPL_FULL | IPL_DOM))
            throw std::invalid_argument("int_lin: unsupported propagation level");
        std::sort(repeated.begin(), repeated.end(),
                  [](const std::pair<std::uint64_t, int>& a, const std::pair<std::uint64_t, int>& b) {
                      return a.first < b.first;
                  });
        const std::uint64_t defining_id = defining_target == nullptr ? 0 : ints[defining_target->get_int_var()].id();
        bool defining_coefficient = false;
        for (std::size_t i = 0; i < repeated.size();) {
            const std::uint64_t variable = repeated[i].first;
            long long coefficient = 0;
            do {
                coefficient += repeated[i++].second;
            } while ((i < repeated.size()) && (repeated[i].first == variable));
            Int::Limits::check(coefficient, "Model FlatZinc int_lin");
            if (defining_target != nullptr && variable == defining_id && coefficient != 0)
                defining_coefficient = true;
        }
        if (defining_target != nullptr) {
            if (!defining_coefficient)
                throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                      "defines_var target has zero net coefficient in int_lin_eq", c.ann);
            mark_defined_variable(c, defining_target);
        }
        if (reified || implication)
            linear(model, coefficients, variables, irt, right, bool_control(model, bools, form, c[3], c.id), ipl);
        else
            linear(model, coefficients, variables, irt, right, ipl);
    }

    template <ModelIntArithmeticOpcode opcode>
    void
    ModelRoute::post_int_arithmetic(const ConExpr& c, IntPropLevel ipl) {
        mark_defined_variable(c, c.args->a.back());
        const unsigned int arity = model_int_arithmetic_arity(opcode);
        if (opcode == ModelIntArithmeticOpcode::IntPow && !c[1]->is_int())
            throw AST::TypeError("integer exponent expected in " + c.id);
        if (opcode == ModelIntArithmeticOpcode::IntPow && c[1]->get_int() < 0)
            throw Int::OutOfLimits("gecode_int_pow");
        Model::IntExpr operands[3] = {0, 0, 0};
        bool constant = true;
        for (unsigned int i = 0; i < arity; i++) {
            operands[i] = int_expression(ints, c[i], c.id);
            constant = constant && c[i]->is_int();
        }
        if (constant) {
            const std::int64_t b = c[1]->get_int();
            if (!constant_arithmetic_holds(opcode, c[0]->get_int(), b, arity == 3 ? c[2]->get_int() : b))
                rel(model, Model::IntExpr(0) == Model::IntExpr(1), ipl);
        } else {
            switch (opcode) {
            case ModelIntArithmeticOpcode::IntTimes:
                mult(model, operands[0], operands[1], operands[2], ipl);
                break;
            case ModelIntArithmeticOpcode::IntAbs:
                abs(model, operands[0], operands[1], ipl);
                break;
            default:
                flatzinc_int_arithmetic(model, opcode, operands[0], operands[1], operands[2], ipl);
            }
        }
    }

    template <BoolForm form>
    void
    ModelRoute::post_gcd(const ConExpr& c, IntPropLevel ipl) {
        const IntRef x = int_variable(model, ints, c[0], c.id);
        const IntRef y = int_variable(model, ints, c[1], c.id);
        const IntRef result = int_variable(model, ints, c[2], c.id);
        if (form == BoolForm::Direct)
            gcd(model, x, y, result, ipl);
        else
            gcd(model, x, y, result, bool_control(model, bools, form, c[3], c.id), ipl);
    }

    template <BoolForm form>
    void
    ModelRoute::post_divides(const ConExpr& c, IntPropLevel ipl) {
        const IntRef divisor = int_variable(model, ints, c[0], c.id);
        const IntRef dividend = int_variable(model, ints, c[1], c.id);
        divides(model, divisor, dividend,
                form == BoolForm::Direct ? eqv(true) : bool_control(model, bools, form, c[2], c.id), ipl);
    }

    template <BoolForm form>
    void
    ModelRoute::post_product(const ConExpr& c, IntPropLevel ipl) {
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        const IntRef result = int_variable(model, ints, c[1], c.id);
        if (form == BoolForm::Direct)
            product(model, x, result, ipl);
        else
            product(model, x, result, bool_control(model, bools, form, c[2], c.id), ipl);
    }

    template <ModulusForm modulus_form, BoolForm form>
    void
    ModelRoute::post_product_mod(const ConExpr& c, IntPropLevel ipl) {
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        const IntRef result = int_variable(model, ints, c[2], c.id);
        // A literal modulus of the variable form stays a fixed variable, so that
        // an invalid one falsifies a reified proposition instead of throwing.
        if (modulus_form == ModulusForm::Literal) {
            const int modulus = c[1]->get_int();
            if (form == BoolForm::Direct)
                product_mod(model, x, modulus, result, ipl);
            else
                product_mod(model, x, modulus, result, bool_control(model, bools, form, c[3], c.id), ipl);
        } else {
            const IntRef modulus = int_variable(model, ints, c[1], c.id);
            if (form == BoolForm::Direct)
                product_mod(model, x, modulus, result, ipl);
            else
                product_mod(model, x, modulus, result, bool_control(model, bools, form, c[3], c.id), ipl);
        }
    }

    void
    ModelRoute::post_int_nroot(const ConExpr& c, IntPropLevel ipl) {
        const int degree = c[1]->get_int();
        if (degree <= 0)
            throw Int::OutOfLimits("gecode_int_nroot");
        flatzinc_int_arithmetic(model, ModelIntArithmeticOpcode::IntNRoot, int_variable(model, ints, c[0], c.id),
                                degree, int_variable(model, ints, c[2], c.id), ipl);
    }

    template <bool minimum>
    void
    ModelRoute::post_int_extremum(const ConExpr& c, IntPropLevel ipl) {
        IntRef a = int_variable(model, ints, c[0], c.id);
        IntRef b = int_variable(model, ints, c[1], c.id);
        IntRef z = int_variable(model, ints, c[2], c.id);
        if (minimum)
            min(model, a, b, z, ipl);
        else
            max(model, a, b, z, ipl);
        mark_defined_variable(c, c[2]);
    }

    template <bool minimum>
    void
    ModelRoute::post_array_int_extremum(const ConExpr& c, IntPropLevel ipl) {
        AST::Array* array = c[1]->get_array();
        if (array->a.empty())
            throw Int::TooFewArguments("extrema");
        IntRef result = int_variable(model, ints, c[0], c.id);
        std::vector<IntRef> a = int_array(model, ints, c[1], c.id);
        if (minimum)
            min(model, a, result, ipl);
        else
            max(model, a, result, ipl);
        mark_defined_variable(c, c[0]);
    }

    template <bool minimum, bool boolean>
    void
    ModelRoute::post_arg_extremum(const ConExpr& c, IntPropLevel ipl) {
        AST::Array* array = c[0]->get_array();
        if (array->a.empty())
            throw Int::TooFewArguments("extrema");
        const int offset = c[1]->get_int();
        IntRef result = int_variable(model, ints, c[2], c.id);
        // The gecode_arg_* rows add whether ties select the first position.
        const bool tiebreak = c.size() < 4 || c[3]->get_bool();
        if (boolean) {
            std::vector<BoolRef> a = bool_array(model, bools, c[0], c.id);
            if (minimum)
                argmin(model, a, offset, result, tiebreak, ipl);
            else
                argmax(model, a, offset, result, tiebreak, ipl);
        } else {
            std::vector<IntRef> a = int_array(model, ints, c[0], c.id);
            const IntRef selector = unshared_selector(model, a, result);
            if (minimum)
                argmin(model, a, offset, selector, tiebreak, ipl);
            else
                argmax(model, a, offset, selector, tiebreak, ipl);
        }
        mark_defined_variable(c, c[2]);
    }

    template <bool boolean, ElementShape shape>
    void
    ModelRoute::post_element(const ConExpr& c, IntPropLevel ipl) {
        const std::size_t payload_index = shape == ElementShape::OneBased ? 1 : 2;
        const ElementPayload payload =
            element_payload(model, ints, bools, c[payload_index]->get_array(), boolean, c.id);
        // Index and result after the payload, which fixes the variable order.
        const IntRef first = int_variable(model, ints, c[0], c.id);
        AST::Node* result_node = c.args->a.back();
        const Model::IntExpr int_result =
            boolean ? Model::IntExpr() : Model::IntExpr(int_variable(model, ints, result_node, c.id));
        const Model::BoolExpr bool_result =
            !boolean ? Model::BoolExpr() : Model::BoolExpr(bool_variable(model, bools, result_node, c.id));
        if (payload.constant && boolean)
            post_element_values(model, ints, c, payload.constants, first, bool_result, shape, ipl);
        else if (payload.constant)
            post_element_values(model, ints, c, payload.constants, first, int_result, shape, ipl);
        else if (boolean)
            post_element_values(model, ints, c, Model::BoolExprArgs(payload.booleans), first, bool_result, shape, ipl);
        else
            post_element_values(model, ints, c, Model::IntExprArgs(payload.integers), first, int_result, shape, ipl);
        mark_defined_variable(c, c.args->a.back());
    }

    template <bool boolean, BoolForm form>
    void
    ModelRoute::post_table(const ConExpr& c, IntPropLevel ipl) {
        AST::Node* target = !boolean && form == BoolForm::Direct ? defined_argument(c, c[0]) : nullptr;
        std::vector<IntRef> integers;
        std::vector<BoolRef> booleans;
        if (boolean)
            booleans = bool_array(model, bools, c[0], c.id);
        else
            integers = int_array(model, ints, c[0], c.id);
        const std::size_t arity = boolean ? booleans.size() : integers.size();
        const Model::Reify control =
            form != BoolForm::Direct ? reification(form, bool_variable(model, bools, c[2], c.id)) : eqv(true);
        if (arity == 0)
            throw Int::ArgumentSizeMismatch("table");
        AST::Array* flat = c[1]->get_array();
        if (flat->a.size() % arity != 0)
            throw Int::ArgumentSizeMismatch("table");
        TupleSet tuples(static_cast<int>(arity));
        for (std::size_t first = 0; first < flat->a.size(); first += arity) {
            IntArgs row(static_cast<int>(arity));
            for (std::size_t i = 0; i < arity; i++)
                row[static_cast<int>(i)] =
                    boolean ? (flat->a[first + i]->get_bool() ? 1 : 0) : flat->a[first + i]->get_int();
            tuples.add(row);
        }
        tuples.finalize(EPK_AUTO);
        if (boolean && form != BoolForm::Direct)
            extensional(model, booleans, tuples, control, ipl);
        else if (boolean)
            extensional(model, booleans, tuples, ipl);
        else if (form != BoolForm::Direct)
            extensional(model, integers, tuples, control, ipl);
        else
            extensional(model, integers, tuples, ipl);
        if (target != nullptr)
            mark_defined_variable(c, target);
    }

    template <bool boolean, BoolForm form>
    void
    ModelRoute::post_member(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> integers;
        std::vector<BoolRef> booleans;
        if (boolean)
            booleans = bool_array(model, bools, c[0], c.id);
        else
            integers = int_array(model, ints, c[0], c.id);
        const Model::Reify control =
            form != BoolForm::Direct ? reification(form, bool_variable(model, bools, c[2], c.id)) : eqv(true);
        if (boolean) {
            const BoolRef value = bool_variable(model, bools, c[1], c.id);
            if (form != BoolForm::Direct)
                member(model, booleans, value, control, ipl);
            else
                member(model, booleans, value, ipl);
        } else {
            const IntRef value = int_variable(model, ints, c[1], c.id);
            if (form != BoolForm::Direct)
                member(model, integers, value, control, ipl);
            else
                member(model, integers, value, ipl);
        }
    }

    template <bool boolean, IntRelType irt>
    void
    ModelRoute::post_lex(const ConExpr& c, IntPropLevel ipl) {
        if (boolean) {
            std::vector<BoolRef> left = bool_array(model, bools, c[0], c.id);
            rel(model, left, irt, bool_array(model, bools, c[1], c.id), ipl);
        } else {
            std::vector<IntRef> left = int_array(model, ints, c[0], c.id);
            rel(model, left, irt, int_array(model, ints, c[1], c.id), ipl);
        }
    }

    template <bool boolean, IntRelType irt>
    void
    ModelRoute::post_monotone(const ConExpr& c, IntPropLevel ipl) {
        if (boolean)
            rel(model, bool_array(model, bools, c[0], c.id), irt, ipl);
        else
            rel(model, int_array(model, ints, c[0], c.id), irt, ipl);
    }

    void
    ModelRoute::post_sort(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        sorted(model, x, int_array(model, ints, c[1], c.id), ipl);
    }

    void
    ModelRoute::post_sort_permutation(const ConExpr& c, IntPropLevel ipl) {
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        const std::vector<IntRef> y = int_array(model, ints, c[1], c.id);
        const std::vector<IntRef> z = int_array(model, ints, c[2], c.id);
        if (x.size() != y.size() || x.size() != z.size())
            throw FlatZinc::Error("Model FlatZinc constraint", "sort arrays must have equal lengths");
        // The permutation counts from the offset; native sorted counts from 0.
        const int offset = c[3]->get_int();
        Model::IntExprArgs permutation(static_cast<int>(z.size()));
        for (std::size_t i = 0; i < z.size(); i++)
            permutation[static_cast<int>(i)] =
                offset == 0 ? Model::IntExpr(z[i]) : Model::IntExpr(expr(model, Model::IntExpr(z[i]) - offset));
        sorted(model, x, y, permutation, ipl);
    }

    void
    ModelRoute::post_arg_sort(const ConExpr& c, IntPropLevel ipl) {
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        arg_sort(model, c[1]->get_int(), x, int_array(model, ints, c[2], c.id), ipl);
    }

    void
    ModelRoute::post_int_ite(const ConExpr& c, IntPropLevel ipl) {
        const BoolRef condition = bool_variable(model, bools, c[0], c.id);
        const IntRef then = int_variable(model, ints, c[1], c.id);
        const IntRef otherwise = int_variable(model, ints, c[2], c.id);
        ite(model, condition, then, otherwise, int_variable(model, ints, c[3], c.id), ipl);
        mark_defined_variable(c, c[3]);
    }

    template <BoolForm form>
    void
    ModelRoute::post_int_domain(const ConExpr& c, IntPropLevel ipl) {
        IntSet domain = int_set(c[1]);
        IntRef x = int_variable(model, ints, c[0], c.id);
        if (form == BoolForm::Direct)
            dom(model, x, domain, ipl);
        else
            dom(model, x, domain, reification(form, bool_variable(model, bools, c[2], c.id)), ipl);
    }

    template <BoolForm form>
    void
    ModelRoute::post_count(const ConExpr& c, IntPropLevel ipl) {
        if (form == BoolForm::Reif)
            mark_defined_variable(c, c[3]);
        else if (form == BoolForm::Imp)
            check_defined_variable(c, c[3]);
        else
            mark_defined_variable(c, c[2]);
        std::vector<IntRef> variables = int_array(model, ints, c[0], c.id);
        IntRef value = int_variable(model, ints, c[1], c.id);
        IntRef result = int_variable(model, ints, c[2], c.id);
        if (form != BoolForm::Direct)
            count(model, variables, value, IRT_EQ, result, bool_control(model, bools, form, c[3], c.id), ipl);
        else
            count(model, variables, value, IRT_EQ, result, ipl);
    }

    void
    ModelRoute::post_count_relation(const ConExpr& c, IntPropLevel ipl) {
        const IntRelType irt = int_relation_type(c[2]);
        const std::vector<IntRef> variables = int_array(model, ints, c[0], c.id);
        const IntRef value = int_variable(model, ints, c[1], c.id);
        count(model, variables, value, irt, int_variable(model, ints, c[3], c.id), ipl);
    }

    void
    ModelRoute::post_count_matches(const ConExpr& c, IntPropLevel ipl) {
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        const IntArgs y = int_literals(c[1], 0, "integer literal expected in " + c.id);
        const IntRelType irt = int_relation_type(c[2]);
        count(model, x, y, irt, int_variable(model, ints, c[3], c.id), ipl);
    }

    void
    ModelRoute::post_among(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> variables = int_array(model, ints, c[1], c.id);
        IntSet values = int_set(c[2]);
        IntRef result = int_variable(model, ints, c[0], c.id);
        count(model, variables, values, IRT_EQ, result, ipl);
        mark_defined_variable(c, c[0]);
    }

    void
    ModelRoute::post_int_sequence(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> variables = int_array(model, ints, c[0], c.id);
        IntSet values = int_set(c[1]);
        sequence(model, variables, values, c[2]->get_int(), c[3]->get_int(), c[4]->get_int(), ipl);
    }

    void
    ModelRoute::post_precede(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> variables = int_array(model, ints, c[0], c.id);
        precede(model, variables, c[1]->get_int(), c[2]->get_int(), ipl);
    }

    template <IntRelType irt>
    void
    ModelRoute::post_count_bound(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> variables = int_array(model, ints, c[1], c.id);
        count(model, variables, c[2]->get_int(), irt, c[0]->get_int(), ipl);
    }

    template <bool closed>
    void
    ModelRoute::post_global_cardinality(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> variables = int_array(model, ints, c[0], c.id);
        IntArgs cover = int_literals(c[1]);
        std::vector<IntRef> counts = int_array(model, ints, c[2], c.id);
        // IPL_DEF means bounds propagation.
        if (closed)
            count(model, variables, counts, cover, ipl == IPL_DEF ? IPL_BND : ipl);
        else
            gecode_global_cardinality(model, variables, cover, counts, ipl);
    }

    template <bool closed>
    void
    ModelRoute::post_global_cardinality_bounds(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> variables = int_array(model, ints, c[0], c.id);
        IntArgs cover = int_literals(c[1]);
        IntArgs low = int_literals(c[2]);
        IntArgs up = int_literals(c[3]);
        if (closed) {
            if (low.size() != up.size())
                throw Int::ArgumentSizeMismatch("global_cardinality_low_up_closed");
            IntSetArgs occurrences;
            for (int i = 0; i < low.size(); i++)
                occurrences << IntSet(low[i], up[i]);
            count(model, variables, occurrences, cover, ipl == IPL_DEF ? IPL_BND : ipl);
        } else {
            gecode_global_cardinality(model, variables, cover, low, up, ipl);
        }
    }

    void
    ModelRoute::post_all_different(const ConExpr& c, IntPropLevel ipl) {
        AST::Array* arguments = c[0]->get_array();
        std::vector<IntRef> variables;
        std::vector<int> literals;
        bool duplicate_literal = false;
        for (AST::Node* argument : arguments->a) {
            if (argument->is_int()) {
                const int value = argument->get_int();
                duplicate_literal |= std::ranges::find(literals, value) != literals.end();
                literals.push_back(value);
            } else {
                variables.push_back(int_variable(model, ints, argument, c.id));
            }
        }
        // A repeated literal or variable cannot take distinct values
        if (duplicate_literal || has_repeated_variable(variables)) {
            rel(model, Model::IntExpr(0) != Model::IntExpr(0), ipl);
        } else {
            // Each literal removes one value; the variables get one native
            // distinct constraint, with bounds propagation for IPL_DEF.
            for (IntRef variable : variables)
                for (int literal : literals)
                    rel(model, Model::IntExpr(variable) != Model::IntExpr(literal), ipl);
            if (variables.size() > 1U) {
                std::vector<Model::IntExpr> expressions;
                expressions.reserve(variables.size());
                for (IntRef variable : variables)
                    expressions.emplace_back(variable);
                distinct(model, expressions, ipl == IPL_DEF ? IPL_BND : ipl);
            }
        }
    }

    void
    ModelRoute::post_all_different_offset(const ConExpr& c, IntPropLevel ipl) {
        AST::Array* offsets = c[0]->get_array();
        IntArgs values(static_cast<int>(offsets->a.size()));
        for (int i = 0; i < values.size(); i++)
            values[i] = offsets->a[i]->get_int();
        std::vector<IntRef> variables = int_array(model, ints, c[1], c.id);
        if (std::cmp_not_equal(variables.size(), values.size()))
            throw Int::ArgumentSizeMismatch("gecode_all_different_offset_fzn");
        if (unshare_offset_variables(model, values, variables))
            distinct(model, values, variables, ipl == IPL_DEF ? IPL_BND : ipl);
        else
            rel(model, Model::IntExpr(0) != Model::IntExpr(0), ipl);
    }

    void
    ModelRoute::post_all_different_except(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> variables = int_array(model, ints, c[0], c.id);
        distinct(model, variables, int_set(c[1]), ipl);
    }

    void
    ModelRoute::post_all_different_except_value(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> variables = int_array(model, ints, c[0], c.id);
        const int value = c[1]->get_int();
        // A value outside the variable limits cannot occur in x.
        if (Int::Limits::valid(value))
            distinct(model, variables, IntSet(value, value), ipl);
        else
            distinct(model, variables, ipl);
    }

    void
    ModelRoute::post_all_different_optional(const ConExpr& c, IntPropLevel ipl) {
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        const std::vector<BoolRef> present = bool_array(model, bools, c[1], c.id);
        if (x.size() != present.size())
            throw FlatZinc::Error("Model FlatZinc constraint", "optional distinct arrays must have equal lengths");
        Model::OptionalIntExprArgs entries(static_cast<int>(x.size()));
        for (std::size_t i = 0; i < x.size(); i++)
            entries[static_cast<int>(i)] = {x[i], present[i]};
        distinct(model, entries, ipl);
    }

    void
    ModelRoute::post_all_equal(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> variables = int_array(model, ints, c[0], c.id);
        rel(model, variables, IRT_EQ, ipl);
    }

    void
    ModelRoute::post_nvalue(const ConExpr& c, IntPropLevel ipl) {
        check_defined_variable(c, c[0]);
        std::vector<IntRef> variables = int_array(model, ints, c[1], c.id);
        nvalues(model, variables, IRT_EQ, int_variable(model, ints, c[0], c.id), ipl);
        mark_defined_variable(c, c[0]);
    }

    void
    ModelRoute::post_inter_distance(const ConExpr& c, IntPropLevel ipl) {
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        inter_distance(model, x, int_expression(ints, c[1], c.id), ipl);
    }

    void
    ModelRoute::post_minimum_distance(const ConExpr& c, IntPropLevel ipl) {
        const MinDistancePropKind kind = minimum_distance_kind(c);
        const std::string literal_message = "literal integer array expected in " + c.id;
        const std::vector<IntRef> sites = int_array(model, ints, c[0], c.id);
        const IntDistance distances(c[1]->get_int(), int_literals(c[2], 0, literal_message));
        const IntRef result = int_variable(model, ints, c[3], c.id);
        if (c.size() == 5)
            minimum_distance(model, sites, result, distances, int_literals(c[4], 0, literal_message), ipl, kind);
        else
            minimum_distance(model, sites, result, distances, ipl, kind);
    }

    void
    ModelRoute::post_cost_regular(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        IntArgs d = int_literals(c[3], 0, "integer literal expected in " + c.id);
        IntArgs costs = int_literals(c[6], 0, "integer literal expected in " + c.id);
        IntSet finals = int_set(c[5]);
        cost_regular(model, x, c[1]->get_int(), c[2]->get_int(), d, c[4]->get_int(), finals, costs,
                     int_variable(model, ints, c[7], c.id), ipl);
    }

    void
    ModelRoute::post_regular_nfa(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        IntSetArgs d = int_set_array(c[3]);
        IntSet finals = int_set(c[5]);
        regular_nfa(model, x, c[1]->get_int(), c[2]->get_int(), d, c[4]->get_int(), finals, ipl);
    }

    void
    ModelRoute::post_regular_nfa_set(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        IntSetArgs d = int_set_array(c[4]);
        IntSet finals = int_set(c[6]);
        regular_nfa(model, x, c[1]->get_int(), c[2]->get_int(), c[3]->get_int(), d, c[5]->get_int(), finals, ipl);
    }

    void
    ModelRoute::post_regular_nfa_symbol_count(const ConExpr& c, IntPropLevel ipl) {
        const int first_symbol = c[2]->get_int();
        const int symbols = c[3]->get_int();
        const long long last_symbol = static_cast<long long>(first_symbol) + symbols - 1;
        if ((symbols <= 0) || (first_symbol < Int::Limits::min) || (last_symbol > Int::Limits::max))
            throw FlatZinc::Error("Model FlatZinc constraint", "invalid NFA dimensions or states");
        std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        IntSetArgs d = int_set_array(c[4]);
        IntSet finals = int_set(c[6]);
        regular_nfa(model, x, c[1]->get_int(), first_symbol, static_cast<int>(last_symbol), d, c[5]->get_int(), finals,
                    ipl);
    }

    void
    ModelRoute::post_regular_set(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        AST::Array* cells = c[4]->get_array();
        IntSetArgs d(static_cast<int>(cells->a.size()));
        for (int i = 0; i < d.size(); i++) {
            const int state = cells->a[static_cast<std::size_t>(i)]->get_int();
            d[i] = state == 0 ? IntSet() : IntSet(state, state);
        }
        IntSet finals = int_set(c[6]);
        regular_nfa(model, x, c[1]->get_int(), c[2]->get_int(), c[3]->get_int(), d, c[5]->get_int(), finals, ipl);
    }

    void
    ModelRoute::post_regular(const ConExpr& c, IntPropLevel ipl) {
        std::vector<IntRef> variables = int_array(model, ints, c[0], c.id, "pure integer variable array");
        IntArgs transitions = int_literals(c[3]);
        IntSet finals = int_set(c[5]);
        regular(model, variables, c[1]->get_int(), c[2]->get_int(), transitions, c[4]->get_int(), finals, ipl);
    }

    void
    ModelRoute::post_inverse_offsets(const ConExpr& c, IntPropLevel ipl) {
        const bool defines = c.ann != nullptr && c.ann->has_call("defines_var");
        if (defines)
            check_defined_integer_array(c, c[0], c[2]);
        std::vector<IntRef> x = int_array(model, ints, c[0], c.id, "pure integer variable array");
        std::vector<IntRef> y = int_array(model, ints, c[2], c.id, "pure integer variable array");
        channel(model, Model::IntExprArgs(x), c[1]->get_int(), Model::IntExprArgs(y), c[3]->get_int(), ipl);
        if (defines)
            mark_defined_integer_array(c, c[0], c[2]);
    }

    template <ArrayUpdate update>
    void
    ModelRoute::post_array_update(const ConExpr& c, IntPropLevel ipl) {
        // The gecode_*_offset form gives the first index of the input as its
        // second argument; the fzn_ form numbers the input from one.
        const int shift = c.size() == 5 ? 1 : 0;
        const int offset = shift == 1 ? c[1]->get_int() : 1;
        auto input = int_array(model, ints, c[0], c.id);
        auto output = int_array(model, ints, c[3 + shift], c.id);
        switch (update) {
        case ArrayUpdate::Write: {
            IntRef position = int_variable(model, ints, c[1 + shift], c.id);
            write(model, offset, input, position, int_variable(model, ints, c[2 + shift], c.id), output, ipl);
            break;
        }
        case ArrayUpdate::Writes: {
            auto positions = int_array(model, ints, c[1 + shift], c.id);
            writes(model, offset, input, positions, int_array(model, ints, c[2 + shift], c.id), output, ipl);
            break;
        }
        case ArrayUpdate::WritesSequence: {
            auto positions = int_array(model, ints, c[1 + shift], c.id);
            writes_seq(model, offset, input, positions, int_array(model, ints, c[2 + shift], c.id), output, ipl);
            break;
        }
        }
    }

    void
    ModelRoute::post_knapsack(const ConExpr& c, IntPropLevel ipl) {
        IntArgs weights = int_literals(c[0], 0, "integer literal expected in " + c.id);
        IntArgs profits = int_literals(c[1], 0, "integer literal expected in " + c.id);
        auto counts = int_array(model, ints, c[2], c.id);
        IntRef weight = int_variable(model, ints, c[3], c.id);
        knapsack(model, weights, profits, counts, weight, int_variable(model, ints, c[4], c.id), ipl);
    }

    void
    ModelRoute::post_bin_packing_load(const ConExpr& c, IntPropLevel ipl) {
        const bool defines = c.ann != nullptr && c.ann->has_call("defines_var");
        if (defines)
            check_defined_integer_array(c, c[0]);
        if (!c[3]->is_int())
            throw AST::TypeError("integer bin offset expected in " + c.id);
        auto loads = int_array(model, ints, c[0], c.id);
        auto bins = int_array(model, ints, c[1], c.id);
        bin_packing(model, loads, c[3]->get_int(), bins, int_literals(c[2], 0, "integer literal expected in " + c.id),
                    ipl);
        if (defines)
            mark_defined_integer_array(c, c[0]);
    }

    void
    ModelRoute::post_nooverlap(const ConExpr& c, IntPropLevel ipl) {
        const bool strict = c.args->a.size() == 4U ? true
                            : c[4]->is_bool()      ? c[4]->get_bool()
                                                   : throw AST::TypeError("Boolean strictness expected in " + c.id);
        auto x = int_array(model, ints, c[0], c.id);
        auto y = int_array(model, ints, c[2], c.id);
        if (all_int_literals(c[1]) && all_int_literals(c[3])) {
            const IntArgs w = int_literals(c[1], 0, "integer literal expected in " + c.id);
            const IntArgs h = int_literals(c[3], 0, "integer literal expected in " + c.id);
            if (strict)
                no_overlap(model, x, w, y, h, ipl);
            else
                diffn_nonstrict(model, x, w, y, h, ipl);
        } else {
            auto w = int_array(model, ints, c[1], c.id);
            auto h = int_array(model, ints, c[3], c.id);
            if (strict)
                no_overlap(model, x, w, y, h, ipl);
            else
                diffn_nonstrict(model, x, w, y, h, ipl);
        }
    }

    void
    ModelRoute::post_nooverlap_optional(const ConExpr& c, IntPropLevel ipl) {
        auto x = int_array(model, ints, c[0], c.id);
        const IntArgs w = int_literals(c[1], 0, "integer literal expected in " + c.id);
        auto y = int_array(model, ints, c[2], c.id);
        const IntArgs h = int_literals(c[3], 0, "integer literal expected in " + c.id);
        no_overlap(model, x, w, y, h, bool_array(model, bools, c[4], c.id), ipl);
    }

    void
    ModelRoute::post_nooverlap_flex(const ConExpr& c, IntPropLevel ipl) {
        auto x = int_array(model, ints, c[0], c.id);
        auto w = int_array(model, ints, c[1], c.id);
        auto xe = int_array(model, ints, c[2], c.id);
        auto y = int_array(model, ints, c[3], c.id);
        auto h = int_array(model, ints, c[4], c.id);
        auto ye = int_array(model, ints, c[5], c.id);
        no_overlap(model, x, w, xe, y, h, ye, bool_array(model, bools, c[6], c.id), ipl);
    }

    template <bool is_alternative>
    void
    ModelRoute::post_optional_span(const ConExpr& c, IntPropLevel ipl) {
        const auto starts = int_array(model, ints, c[3], c.id);
        const auto presences = bool_array(model, bools, c[4], c.id);
        const auto durations = int_array(model, ints, c[5], c.id);
        if (starts.size() != presences.size() || starts.size() != durations.size())
            throw Int::ArgumentSizeMismatch(c.id.c_str());
        Model::OptionalIntExprArgs children(static_cast<int>(starts.size()));
        for (std::size_t i = 0; i < starts.size(); i++)
            children[static_cast<int>(i)] = {starts[i], presences[i]};
        const IntRef parent_start = int_variable(model, ints, c[0], c.id);
        const Model::OptionalIntExpr parent{parent_start, bool_variable(model, bools, c[1], c.id)};
        IntRef duration = int_variable(model, ints, c[2], c.id);
        if (is_alternative)
            alternative(model, parent, duration, children, durations, ipl);
        else
            span(model, parent, duration, children, durations, ipl);
    }

    void
    ModelRoute::post_optional_cumulative(const ConExpr& c, IntPropLevel ipl) {
        if (!c[4]->is_int())
            throw AST::TypeError("integer capacity expected in " + c.id);
        auto starts = int_array(model, ints, c[0], c.id);
        IntArgs durations = int_literals(c[1], 0, "integer literal expected in " + c.id);
        IntArgs usages = int_literals(c[2], 0, "integer literal expected in " + c.id);
        auto presences = bool_array(model, bools, c[3], c.id);
        if (starts.size() == static_cast<std::size_t>(durations.size()) &&
            starts.size() == static_cast<std::size_t>(usages.size()) && starts.size() == presences.size()) {
            // FlatZinc ignores zero-duration tasks, while Model posts them.
            std::vector<IntRef> kept_starts;
            std::vector<BoolRef> kept_presences;
            IntArgs kept_durations;
            IntArgs kept_usages;
            for (int i = 0; i < durations.size(); i++)
                if (durations[i] != 0) {
                    kept_starts.push_back(starts[static_cast<std::size_t>(i)]);
                    kept_presences.push_back(presences[static_cast<std::size_t>(i)]);
                    kept_durations << durations[i];
                    kept_usages << usages[i];
                }
            cumulative(model, c[4]->get_int(), kept_starts, kept_durations, kept_usages, kept_presences, ipl);
            return;
        }
        cumulative(model, c[4]->get_int(), starts, durations, usages, presences, ipl);
    }

    void
    ModelRoute::post_cumulative_end(const ConExpr& c, IntPropLevel ipl) {
        const auto starts = int_array(model, ints, c[0], c.id);
        const auto durations = int_array(model, ints, c[1], c.id);
        const auto ends = int_array(model, ints, c[2], c.id);
        const auto heights = int_array(model, ints, c[3], c.id);
        const auto presences = bool_array(model, bools, c[4], c.id);
        const auto memberships = bool_array(model, bools, c[5], c.id);
        const std::size_t n = starts.size();
        if (durations.size() != n || ends.size() != n || heights.size() != n || presences.size() != n ||
            memberships.size() != n)
            throw Int::ArgumentSizeMismatch(c.id.c_str());
        const int first = c[6]->get_int();
        const int last = c[7]->get_int();
        const int lower = c[8]->get_int();
        const int upper = c[9]->get_int();
        for (int value : {first, last, lower, upper})
            Int::Limits::check(value, c.id.c_str());
        const long long span = static_cast<long long>(last) - first;
        if (span <= 0 || span > Int::Limits::max)
            throw Int::OutOfLimits(c.id.c_str());
        // The horizon task makes every time point carry some profile value.
        if (lower > upper) {
            rel(model, Model::BoolExpr(model.bool_var(0, 0)), ipl);
            return;
        }
        const IntRef zero = model.int_var(0, 0);
        const IntRef origin = model.int_var(first, first);
        Model::IntExprArgs s, d, e, h;
        for (std::size_t i = 0; i < n; i++) {
            linear(model, IntArgs({1, 1, -1}), Model::IntExprArgs({starts[i], durations[i], ends[i]}), IRT_EQ, 0,
                   imp(presences[i]), ipl);
            rel(model, durations[i], IRT_GQ, 0, imp(presences[i]), ipl);
            // An inactive task becomes an empty task at the horizon start.
            const Model::BoolAux active = expr(model, Model::BoolExpr(presences[i]) && memberships[i], ipl);
            const IntRef task_start = model.int_var(first, last);
            const IntRef task_duration = model.int_var(0, static_cast<int>(span));
            const IntRef task_end = model.int_var(first, last);
            ite(model, active, starts[i], origin, task_start, ipl);
            ite(model, active, durations[i], zero, task_duration, ipl);
            ite(model, active, ends[i], origin, task_end, ipl);
            s << task_start;
            d << task_duration;
            e << task_end;
            h << expr(model, ite(active, heights[i], 0), ipl);
        }
        s << origin;
        d << model.int_var(static_cast<int>(span), static_cast<int>(span));
        e << model.int_var(last, last);
        h << zero;
        const Model::IntExprArgs machines(std::vector<IntRef>(n + 1, zero));
        cumulatives(model, machines, s, d, e, h, IntArgs({upper}), true, ipl);
        cumulatives(model, machines, s, d, e, h, IntArgs({lower}), false, ipl);
    }

    void
    ModelRoute::post_cumulatives(const ConExpr& c, IntPropLevel ipl) {
        const std::size_t arity = c.args->a.size();
        if (arity != 4U && arity != 6U && arity != 7U)
            throw AST::TypeError("invalid cumulatives arguments");
        if (arity >= 6U && !c[arity - 1]->is_bool())
            throw AST::TypeError("Boolean mode expected in " + c.id);
        auto starts = int_array(model, ints, c[0], c.id);
        auto durations = int_array(model, ints, c[1], c.id);
        if (arity == 7U) {
            // The seven-argument form supplies the end variables explicitly.
            auto ends = int_array(model, ints, c[2], c.id);
            auto resources = int_array(model, ints, c[3], c.id);
            auto machines = int_array(model, ints, c[4], c.id);
            cumulatives(model, machines, starts, durations, ends, resources,
                        int_literals(c[5], 0, "integer literal expected in " + c.id), c[6]->get_bool(), ipl);
            return;
        }
        auto resources = int_array(model, ints, c[2], c.id);
        if (arity == 4U) {
            cumulative(model, int_variable(model, ints, c[3], c.id), starts, durations, resources, ipl);
        } else {
            auto machines = int_array(model, ints, c[3], c.id);
            cumulatives(model, machines, starts, durations, resources,
                        int_literals(c[4], 0, "integer literal expected in " + c.id), c[5]->get_bool(), ipl);
        }
    }

    template <bool optional>
    void
    ModelRoute::post_unary_flex(const ConExpr& c, IntPropLevel ipl) {
        auto starts = int_array(model, ints, c[0], c.id);
        auto durations = int_array(model, ints, c[1], c.id);
        auto ends = int_array(model, ints, c[2], c.id);
        if (optional)
            unary(model, starts, durations, ends, bool_array(model, bools, c[3], c.id), ipl);
        else
            unary(model, starts, durations, ends, ipl);
    }

    template <bool optional>
    void
    ModelRoute::post_cumulative_flex(const ConExpr& c, IntPropLevel ipl) {
        auto starts = int_array(model, ints, c[0], c.id);
        auto durations = int_array(model, ints, c[1], c.id);
        auto ends = int_array(model, ints, c[2], c.id);
        const IntArgs resources = int_literals(c[3], 0, "integer literal expected in " + c.id);
        IntRef capacity = int_variable(model, ints, c[4], c.id);
        if (optional)
            cumulative(model, capacity, starts, durations, ends, resources, bool_array(model, bools, c[5], c.id), ipl);
        else
            cumulative(model, capacity, starts, durations, ends, resources, ipl);
    }

    template <bool optional>
    void
    ModelRoute::post_unary_schedule(const ConExpr& c, IntPropLevel ipl) {
        const auto starts = int_array(model, ints, c[0], c.id);
        bool fixed = true;
        for (AST::Node* node : c[1]->get_array()->a)
            fixed &= node->is_int();
        if (fixed) {
            const auto durations = int_literals(c[1], 0, "integer literal expected in " + c.id);
            if (optional)
                unary(model, starts, durations, bool_array(model, bools, c[2], c.id), ipl);
            else
                unary(model, starts, durations, ipl);
        } else {
            const auto durations = int_array(model, ints, c[1], c.id);
            if (optional)
                gecode_schedule_unary(model, starts, durations, bool_array(model, bools, c[2], c.id), ipl);
            else
                gecode_schedule_unary(model, starts, durations, ipl);
        }
    }

    void
    ModelRoute::post_blackbox(const ConExpr& c, IntPropLevel) {
        std::string mode, target;
        std::vector<std::string> arguments;
        blackbox_source(c.ann, mode, target, arguments);
        const auto int_input = int_array(model, ints, c[0], c.id);
        const auto int_output = int_array(model, ints, c[2], c.id);
        std::vector<IntRef> int_dependencies = int_input;
        int_dependencies.insert(int_dependencies.end(), int_output.begin(), int_output.end());
#ifdef GECODE_HAS_FLOAT_VARS
        const auto float_input = float_array(model, floats, c[1], c.id);
        const auto float_output = float_array(model, floats, c[3], c.id);
        std::vector<FloatRef> float_dependencies = float_input;
        float_dependencies.insert(float_dependencies.end(), float_output.begin(), float_output.end());
        post(model, c.id, {int_dependencies, {}, float_dependencies},
             [mode, target, arguments, int_inputs = int_input.size(), int_outputs = int_output.size(),
              float_inputs = float_input.size(), float_outputs = float_output.size()](ModelPropagatorContext& context) {
#else
        if (!c[1]->get_array()->a.empty() || !c[3]->get_array()->a.empty())
            throw FlatZinc::Error("Model FlatZinc constraint",
                                  "Blackbox propagator cannot use floating point values when Gecode is "
                                  "compiled without floating point decision variable support.");
        post(model, c.id, {int_dependencies},
             [mode, target, arguments, int_inputs = int_input.size(),
              int_outputs = int_output.size()](ModelPropagatorContext& context) {
#endif
                 IntVarArgs in(static_cast<int>(int_inputs));
                 IntVarArgs out(static_cast<int>(int_outputs));
                 for (int i = 0; i < in.size(); i++)
                     in[i] = context.int_var(i);
                 for (int i = 0; i < out.size(); i++)
                     out[i] = context.int_var(int_inputs + i);
#ifdef GECODE_HAS_FLOAT_VARS
                 FloatVarArgs fin(static_cast<int>(float_inputs));
                 FloatVarArgs fout(static_cast<int>(float_outputs));
                 for (int i = 0; i < fin.size(); i++)
                     fin[i] = context.float_var(i);
                 for (int i = 0; i < fout.size(); i++)
                     fout[i] = context.float_var(float_inputs + i);
#endif
                 ModelRouteSpace& root = blackbox_space(context.home(), "gecode_blackbox");
                 FlatZinc::blackbox(root, root.black_box_context(), in, out,
#ifdef GECODE_HAS_FLOAT_VARS
                                    fin, fout,
#endif
                                    mode, target, arguments);
             });
    }

    void
    ModelRoute::post_blackbox_bounds(const ConExpr& c, IntPropLevel) {
        std::string mode, target;
        std::vector<std::string> arguments;
        blackbox_source(c.ann, mode, target, arguments);
        const auto int_dependencies = int_array(model, ints, c[0], c.id);
#ifdef GECODE_HAS_FLOAT_VARS
        const auto float_dependencies = float_array(model, floats, c[1], c.id);
#else
        if (!c[1]->get_array()->a.empty())
            throw FlatZinc::Error("Model FlatZinc constraint",
                                  "Blackbox propagator cannot use floating point values when Gecode is "
                                  "compiled without floating point decision variable support.");
#endif
        const IntArgs flat_reason = int_literals(c[2], 0, "integer literal expected in " + c.id);
        std::vector<int> reason(static_cast<std::size_t>(flat_reason.size()));
        for (int i = 0; i < flat_reason.size(); i++)
            reason[static_cast<std::size_t>(i)] = flat_reason[i];
        post(model, c.id,
             {int_dependencies,
              {}
#ifdef GECODE_HAS_FLOAT_VARS
              ,
              float_dependencies
#endif
             },
             [mode, target, arguments, reason, int_count = int_dependencies.size()
#ifdef GECODE_HAS_FLOAT_VARS
                                                   ,
              float_count = float_dependencies.size()
#endif
        ](ModelPropagatorContext& context) {
                 IntVarArgs ivar(static_cast<int>(int_count));
                 for (int i = 0; i < ivar.size(); i++)
                     ivar[i] = context.int_var(i);
#ifdef GECODE_HAS_FLOAT_VARS
                 FloatVarArgs fvar(static_cast<int>(float_count));
                 for (int i = 0; i < fvar.size(); i++)
                     fvar[i] = context.float_var(i);
#endif
                 ModelRouteSpace& root = blackbox_space(context.home(), "gecode_blackbox_bounds");
                 FlatZinc::blackbox_bounds(root, root.black_box_context(), ivar,
#ifdef GECODE_HAS_FLOAT_VARS
                                           fvar,
#endif
                                           mode, target, arguments, reason);
             });
    }

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
