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

#ifdef GECODE_HAS_SET_VARS

    using namespace ModelRouteDetail;

    namespace {

        // Relation codes are documented in gecode_fzn.mzn.
        SetRelType
        set_relation_type(AST::Node* arg) {
            switch (arg->get_int()) {
            case 1:
                return SRT_EQ;
            case 2:
                return SRT_NQ;
            case 3:
                return SRT_SUB;
            case 4:
                return SRT_SUP;
            case 5:
                return SRT_DISJOINT;
            case 6:
                return SRT_COMPLEMENT;
            case 7:
                return SRT_LQ;
            case 8:
                return SRT_LT;
            case 9:
                return SRT_GQ;
            case 10:
                return SRT_GR;
            default:
                throw FlatZinc::Error("Model FlatZinc constraint", "invalid set relation");
            }
        }

        /// The set variable or set literal \a node
        SetRef
        set_operand(Model& model, const std::vector<SetRef>& sets, AST::Node* node, const std::string& predicate) {
            if (node->is_set_var())
                return set_variable(sets, node, "set variable expected in " + predicate, predicate);
            const IntSet value = int_set(node);
            return model.set_var(value, value);
        }

        /// The set operands of the array \a node
        std::vector<SetRef>
        set_operand_array(Model& model, const std::vector<SetRef>& sets, AST::Node* node,
                          const std::string& predicate) {
            AST::Array* array = node->get_array();
            std::vector<SetRef> result;
            result.reserve(array->a.size());
            for (AST::Node* element : array->a)
                result.push_back(set_operand(model, sets, element, predicate));
            return result;
        }

        /// Whether every entry of the array \a node is a set literal
        bool
        set_literal_array(AST::Node* node) {
            for (AST::Node* element : node->get_array()->a)
                if (element->is_set_var())
                    return false;
            return true;
        }

        /// Post gecode_array_set_element for the selector and result of \a c
        void
        post_array_set_element(Model& model, const std::vector<SetRef>& sets, const ConExpr& c, SetOpType sot,
                               const IntSet& universe, IntPropLevel ipl) {
            SetRef selector = set_operand(model, sets, c[0], c.id);
            SetRef result = set_operand(model, sets, c[2], c.id);
            if (set_literal_array(c[1]))
                gecode_array_set_element(model, sot, int_set_array(c[1]), 1, selector, result, universe, ipl);
            else
                gecode_array_set_element(model, sot, set_operand_array(model, sets, c[1], c.id), 1, selector, result,
                                         universe, ipl);
        }

    } // namespace

    ModelRoute::PredicateRows
    ModelRoute::set_predicate_rows() {
        static const PredicateRow rows[] = {
            prefixed("set_eq", {2, 2}, &ModelRoute::post_set_relation<SRT_EQ>),
            prefixed("set_le", {2, 2}, &ModelRoute::post_set_relation<SRT_LQ>),
            prefixed("set_lt", {2, 2}, &ModelRoute::post_set_relation<SRT_LT>),
            prefixed("equal", {2, 2}, &ModelRoute::post_set_relation<SRT_EQ>),
            prefixed("set_ne", {2, 2}, &ModelRoute::post_set_relation<SRT_NQ>),
            prefixed("set_union", {3, 3}, &ModelRoute::post_set_operation<SOT_UNION>),
            prefixed("array_set_element", {3, 3}, &ModelRoute::post_set_element),
            prefixed("array_var_set_element", {3, 3}, &ModelRoute::post_set_element),
            prefixed("set_intersect", {3, 3}, &ModelRoute::post_set_operation<SOT_INTERSECTION>),
            prefixed("set_diff", {3, 3}, &ModelRoute::post_set_operation<SOT_MINUS>),
            prefixed("set_symdiff", {3, 3}, &ModelRoute::post_set_symmetric_difference),
            prefixed("set_subset", {2, 2}, &ModelRoute::post_set_relation<SRT_SUB>),
            prefixed("set_superset", {2, 2}, &ModelRoute::post_set_relation<SRT_SUP>),
            prefixed("set_card", {2, 2}, &ModelRoute::post_set_cardinality),
            prefixed("set_in", {2, 2}, &ModelRoute::post_set_member<BoolForm::Direct>),
            prefixed("set_eq_reif", {3, 3}, &ModelRoute::post_set_relation_reified<SRT_EQ>),
            prefixed("set_le_reif", {3, 3}, &ModelRoute::post_set_relation_reified<SRT_LQ>),
            prefixed("set_lt_reif", {3, 3}, &ModelRoute::post_set_relation_reified<SRT_LT>),
            prefixed("equal_reif", {3, 3}, &ModelRoute::post_set_relation_reified<SRT_EQ>),
            prefixed("set_ne_reif", {3, 3}, &ModelRoute::post_set_relation_reified<SRT_NQ>),
            prefixed("set_subset_reif", {3, 3}, &ModelRoute::post_set_relation_reified<SRT_SUB>),
            prefixed("set_superset_reif", {3, 3}, &ModelRoute::post_set_relation_reified<SRT_SUP>),
            prefixed("set_in_reif", {3, 3}, &ModelRoute::post_set_member<BoolForm::Reif>),
            prefixed("set_in_imp", {3, 3}, &ModelRoute::post_set_member<BoolForm::Imp>),
            prefixed("disjoint", {2, 2}, &ModelRoute::post_set_relation<SRT_DISJOINT>),
            exact("gecode_link_set_to_booleans", {3, 3}, &ModelRoute::post_link_set_to_booleans),
            prefixed("array_set_union", {2, 2}, &ModelRoute::post_set_union_array),
            prefixed("array_set_partition", {2, 2}, &ModelRoute::post_set_partition),
            prefixed("set_convex", {1, 1}, &ModelRoute::post_set_convex),
            prefixed("array_set_seq", {1, 1}, &ModelRoute::post_set_sequence),
            prefixed("array_set_seq_union", {2, 2}, &ModelRoute::post_set_sequence_union),
            exact("gecode_array_set_element_union", {3, 3}, &ModelRoute::post_set_element_operation<SOT_UNION>),
            exact("gecode_array_set_element_intersect", {3, 3},
                  &ModelRoute::post_set_element_operation<SOT_INTERSECTION>),
            exact("gecode_array_set_element_intersect_in", {4, 4}, &ModelRoute::post_set_element_intersect_in),
            exact("gecode_array_set_element_partition", {3, 3},
                  &ModelRoute::post_set_element_operation<SOT_DISJOINT_UNION>),
            exact("gecode_int_set_channel", {4, 4}, &ModelRoute::post_int_set_channel),
            exact("gecode_range", {4, 4}, &ModelRoute::post_set_range),
            exact("gecode_roots", {4, 4}, &ModelRoute::post_set_roots),
            exact("gecode_set_weights", {4, 4}, &ModelRoute::post_set_weights),
            exact("gecode_inverse_set", {4, 4}, &ModelRoute::post_inverse_set),
            exact("gecode_precede_set", {3, 3}, &ModelRoute::post_set_precede),
            exact("gecode_set_rel_imp_fzn", {4, 4}, &ModelRoute::post_set_relation_implied),
            exact("gecode_set_ite", {4, 4}, &ModelRoute::post_set_ite),
            exact("gecode_set_convex_hull", {2, 2}, &ModelRoute::post_set_convex_hull),
            exact("gecode_set_atmost_one", {2, 2}, &ModelRoute::post_set_atmost_one),
            exact("gecode_set_channel_sorted", {2, 2}, &ModelRoute::post_set_channel_sorted),
            exact("gecode_array_set_intersect", {2, 2}, &ModelRoute::post_set_intersect_array),
            exact("gecode_set_element2d", {6, 6}, &ModelRoute::post_set_element2d),
            exact("gecode_set_min", {2, 2}, &ModelRoute::post_set_extremum<true, BoolForm::Direct>),
            exact("gecode_set_min_reif", {3, 3}, &ModelRoute::post_set_extremum<true, BoolForm::Reif>),
            exact("gecode_set_min_imp", {3, 3}, &ModelRoute::post_set_extremum<true, BoolForm::Imp>),
            exact("gecode_set_max", {2, 2}, &ModelRoute::post_set_extremum<false, BoolForm::Direct>),
            exact("gecode_set_max_reif", {3, 3}, &ModelRoute::post_set_extremum<false, BoolForm::Reif>),
            exact("gecode_set_max_imp", {3, 3}, &ModelRoute::post_set_extremum<false, BoolForm::Imp>),
        };
        return {rows, sizeof(rows) / sizeof(rows[0])};
    }

    template <SetRelType srt>
    void
    ModelRoute::post_set_relation(const ConExpr& c, IntPropLevel) {
        const SetRef left = set_operand(model, sets, c[0], c.id);
        rel(model, left, srt, set_operand(model, sets, c[1], c.id));
    }

    template <SetRelType srt>
    void
    ModelRoute::post_set_relation_reified(const ConExpr& c, IntPropLevel) {
        const SetRef left = set_operand(model, sets, c[0], c.id);
        const SetRef right = set_operand(model, sets, c[1], c.id);
        rel(model, left, srt, right, eqv(bool_variable(model, bools, c[2], c.id)));
        mark_defined_variable(c, c[2]);
    }

    template <BoolForm form>
    void
    ModelRoute::post_set_member(const ConExpr& c, IntPropLevel ipl) {
        IntRef value = int_variable(model, ints, c[0], c.id);
        if (c[1]->is_set_var()) {
            const SetRef set = set_operand(model, sets, c[1], c.id);
            if (form == BoolForm::Direct)
                rel(model, value, SRT_SUB, set);
            else
                rel(model, value, SRT_SUB, set, reification(form, bool_variable(model, bools, c[2], c.id)));
        } else {
            const IntSet domain = int_set(c[1]);
            if (form == BoolForm::Direct)
                dom(model, value, domain, ipl);
            else
                dom(model, value, domain, reification(form, bool_variable(model, bools, c[2], c.id)), ipl);
        }
        if (form != BoolForm::Direct)
            mark_defined_variable(c, c[2]);
    }

    void
    ModelRoute::post_set_cardinality(const ConExpr& c, IntPropLevel) {
        const SetRef set = set_operand(model, sets, c[0], c.id);
        cardinality(model, set, int_variable(model, ints, c[1], c.id));
        mark_defined_variable(c, c[1]);
    }

    template <SetOpType sot>
    void
    ModelRoute::post_set_operation(const ConExpr& c, IntPropLevel) {
        const SetRef a = set_operand(model, sets, c[0], c.id);
        const SetRef b = set_operand(model, sets, c[1], c.id);
        const SetRef r = set_operand(model, sets, c[2], c.id);
        rel(model, a, sot, b, SRT_EQ, r);
        mark_defined_variable(c, c[2]);
    }

    void
    ModelRoute::post_set_symmetric_difference(const ConExpr& c, IntPropLevel) {
        const SetRef a = set_operand(model, sets, c[0], c.id);
        const SetRef b = set_operand(model, sets, c[1], c.id);
        const SetRef r = set_operand(model, sets, c[2], c.id);
        set_symmetric_difference(model, a, b, r);
        mark_defined_variable(c, c[2]);
    }

    void
    ModelRoute::post_set_element(const ConExpr& c, IntPropLevel) {
        IntRef index = int_variable(model, ints, c[0], c.id);
        SetRef result = set_operand(model, sets, c[2], c.id);
        if (set_literal_array(c[1]))
            element(model, int_set_array(c[1]), index, 1, result);
        else
            element(model, set_operand_array(model, sets, c[1], c.id), index, 1, result);
        mark_defined_variable(c, c[2]);
    }

    template <SetOpType sot>
    void
    ModelRoute::post_set_element_operation(const ConExpr& c, IntPropLevel ipl) {
        post_array_set_element(model, sets, c, sot, IntSet(Set::Limits::min, Set::Limits::max), ipl);
        mark_defined_variable(c, c[2]);
    }

    void
    ModelRoute::post_set_element_intersect_in(const ConExpr& c, IntPropLevel ipl) {
        post_array_set_element(model, sets, c, SOT_INTERSECTION, int_set(c[3]), ipl);
        mark_defined_variable(c, c[2]);
    }

    void
    ModelRoute::post_set_union_array(const ConExpr& c, IntPropLevel) {
        const std::vector<SetRef> operands = set_operand_array(model, sets, c[0], c.id);
        rel(model, SOT_UNION, operands, set_operand(model, sets, c[1], c.id));
        mark_defined_variable(c, c[1]);
    }

    void
    ModelRoute::post_set_partition(const ConExpr& c, IntPropLevel) {
        const IntSet universe = int_set(c[1]);
        rel(model, SOT_DISJOINT_UNION, set_operand_array(model, sets, c[0], c.id), model.set_aux(universe, universe));
    }

    void
    ModelRoute::post_set_intersect_array(const ConExpr& c, IntPropLevel) {
        const std::vector<SetRef> operands = set_operand_array(model, sets, c[0], c.id);
        rel(model, SOT_INTERSECTION, operands, set_operand(model, sets, c[1], c.id));
        mark_defined_variable(c, c[1]);
    }

    void
    ModelRoute::post_set_sequence(const ConExpr& c, IntPropLevel) {
        // An empty sequence holds trivially, while native sequence rejects it.
        const std::vector<SetRef> operands = set_operand_array(model, sets, c[0], c.id);
        if (!operands.empty())
            sequence(model, operands);
    }

    void
    ModelRoute::post_set_sequence_union(const ConExpr& c, IntPropLevel) {
        const std::vector<SetRef> operands = set_operand_array(model, sets, c[0], c.id);
        sequence(model, operands, set_operand(model, sets, c[1], c.id));
        mark_defined_variable(c, c[1]);
    }

    void
    ModelRoute::post_set_convex(const ConExpr& c, IntPropLevel) {
        convex(model, set_operand(model, sets, c[0], c.id));
    }

    void
    ModelRoute::post_set_convex_hull(const ConExpr& c, IntPropLevel) {
        const SetRef set = set_operand(model, sets, c[0], c.id);
        convex(model, set, set_operand(model, sets, c[1], c.id));
    }

    void
    ModelRoute::post_set_atmost_one(const ConExpr& c, IntPropLevel) {
        const int cardinality = c[1]->get_int();
        if (cardinality < 0)
            throw FlatZinc::Error("Model FlatZinc constraint", "set cardinality must be nonnegative");
        atmost_one(model, set_operand_array(model, sets, c[0], c.id), static_cast<unsigned int>(cardinality));
    }

    void
    ModelRoute::post_set_channel_sorted(const ConExpr& c, IntPropLevel) {
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        const SetRef set = set_operand(model, sets, c[1], c.id);
        // Native channel_sorted rejects an empty x, whose set is empty
        if (x.empty())
            cardinality(model, set, model.int_var(0, 0));
        else
            channel_sorted(model, x, set);
    }

    void
    ModelRoute::post_set_element2d(const ConExpr& c, IntPropLevel) {
        const std::vector<SetRef> x = set_operand_array(model, sets, c[0], c.id);
        const int width = c[2]->get_int();
        const int height = c[4]->get_int();
        if ((width <= 0) || (height <= 0) ||
            (static_cast<long long>(width) * height != static_cast<long long>(x.size())))
            throw FlatZinc::Error("Model FlatZinc constraint", "invalid set matrix dimensions");
        const IntRef column = int_variable(model, ints, c[1], c.id);
        const IntRef row = int_variable(model, ints, c[3], c.id);
        element(model, x, column, 0, static_cast<std::uint32_t>(width), row, 0, static_cast<std::uint32_t>(height),
                set_operand(model, sets, c[5], c.id));
        mark_defined_variable(c, c[5]);
    }

    template <bool minimum, BoolForm form>
    void
    ModelRoute::post_set_extremum(const ConExpr& c, IntPropLevel) {
        const SetRef set = set_operand(model, sets, c[0], c.id);
        const IntRef extremum = int_variable(model, ints, c[1], c.id);
        if (form == BoolForm::Direct) {
            if (minimum)
                min(model, set, extremum);
            else
                max(model, set, extremum);
        } else {
            const Model::Reify control = bool_control(model, bools, form, c[2], c.id);
            if (minimum)
                min(model, set, extremum, control);
            else
                max(model, set, extremum, control);
        }
        // MiniZinc defines the extremum, or the control of a reification.
        mark_defined_variable(c, form == BoolForm::Reif ? c[2] : c[1]);
    }

    void
    ModelRoute::post_set_relation_implied(const ConExpr& c, IntPropLevel) {
        const SetRef left = set_operand(model, sets, c[0], c.id);
        const SetRelType relation = set_relation_type(c[1]);
        const SetRef right = set_operand(model, sets, c[2], c.id);
        rel(model, left, relation, right, bool_control(model, bools, BoolForm::Imp, c[3], c.id));
        check_defined_variable(c, c[3]);
    }

    void
    ModelRoute::post_set_ite(const ConExpr& c, IntPropLevel) {
        const BoolRef condition = bool_variable(model, bools, c[0], c.id);
        const SetRef then = set_operand(model, sets, c[1], c.id);
        const SetRef otherwise = set_operand(model, sets, c[2], c.id);
        ite(model, condition, then, otherwise, set_operand(model, sets, c[3], c.id));
        mark_defined_variable(c, c[3]);
    }

    void
    ModelRoute::post_set_range(const ConExpr& c, IntPropLevel ipl) {
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        const SetRef s = set_operand(model, sets, c[2], c.id);
        gecode_range(model, x, c[1]->get_int(), s, set_operand(model, sets, c[3], c.id), ipl);
        mark_defined_variable(c, c[3]);
    }

    void
    ModelRoute::post_set_roots(const ConExpr& c, IntPropLevel ipl) {
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        const SetRef s = set_operand(model, sets, c[2], c.id);
        gecode_roots(model, x, c[1]->get_int(), s, set_operand(model, sets, c[3], c.id), ipl);
        mark_defined_variable(c, c[2]);
    }

    void
    ModelRoute::post_set_weights(const ConExpr& c, IntPropLevel) {
        const IntArgs element_values = int_literals(c[0], 0, "integer literal expected in " + c.id);
        const IntArgs weight_values = int_literals(c[1], 0, "integer literal expected in " + c.id);
        const SetRef s = set_operand(model, sets, c[2], c.id);
        weights(model, element_values, weight_values, s, int_variable(model, ints, c[3], c.id));
        mark_defined_variable(c, c[3]);
    }

    void
    ModelRoute::post_int_set_channel(const ConExpr& c, IntPropLevel ipl) {
        if (!c[1]->is_int() || !c[3]->is_int())
            throw AST::TypeError("integer offsets expected in " + c.id);
        const std::vector<IntRef> x = int_array(model, ints, c[0], c.id);
        gecode_int_set_channel(model, x, c[1]->get_int(), set_operand_array(model, sets, c[2], c.id), c[3]->get_int(),
                               ipl);
    }

    void
    ModelRoute::post_inverse_set(const ConExpr& c, IntPropLevel ipl) {
        if (!c[2]->is_int() || !c[3]->is_int())
            throw AST::TypeError("integer offsets expected in " + c.id);
        const std::vector<SetRef> x = set_operand_array(model, sets, c[0], c.id);
        gecode_inverse_set(model, x, set_operand_array(model, sets, c[1], c.id), c[2]->get_int(), c[3]->get_int(), ipl);
    }

    void
    ModelRoute::post_link_set_to_booleans(const ConExpr& c, IntPropLevel ipl) {
        if (!c[2]->is_int())
            throw AST::TypeError("integer offset expected in " + c.id);
        const SetRef set = set_operand(model, sets, c[0], c.id);
        gecode_link_set_to_booleans(model, set, bool_array(model, bools, c[1], c.id), c[2]->get_int(), ipl);
    }

    void
    ModelRoute::post_set_precede(const ConExpr& c, IntPropLevel) {
        if (!c[1]->is_int() || !c[2]->is_int())
            throw AST::TypeError("integer precedence values expected in " + c.id);
        precede(model, set_operand_array(model, sets, c[0], c.id), c[1]->get_int(), c[2]->get_int());
    }

#endif

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
