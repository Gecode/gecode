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
#include <gecode/model.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/print.hh>
#include <gecode/search.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <cctype>
#include <cstddef>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::ModelPrint {

    using namespace Gecode;
    using ModelDetail::OperationKind;
    using ModelSupport::Inspector;
    using ModelSupport::solution_count;

    /// Where the operation of a family case first appears.
    enum class Stage { Authored, Compiled };

    static void
    post_linear(Gecode::Model& m) {
        const auto x = m.int_vars(2, 0, 3);
        linear(m, IntArgs({2, -1}), {x[0], x[1]}, IRT_LQ, 5);
    }
    static void
    post_bool_linear(Gecode::Model& m) {
        const auto b = m.bool_vars(2);
        linear(m, IntArgs({1, 1}), {b[0], b[1]}, IRT_GQ, 1);
    }
    static void
    post_bool_relation(Gecode::Model& m) {
        const auto b = m.bool_vars(2);
        rel(m, b[0], IRT_LT, b[1]);
    }
    static void
    post_bool_expression(Gecode::Model& m) {
        const auto b = m.bool_vars(2);
        rel(m, b[0] && !b[1]);
    }
    static void
    post_int_expression(Gecode::Model& m) {
        const auto x = m.int_vars(2, 0, 3);
        // The printed definition is checked; its handle is not needed.
        static_cast<void>(expr(m, x[0] * x[1]));
    }
#ifdef GECODE_HAS_FLOAT_VARS
    static void
    post_float_expression(Gecode::Model& m) {
        const FloatRef f = m.float_var(0, 1), g = m.float_var(0, 1);
        static_cast<void>(expr(m, f * g)); // only the definition is printed
    }
#endif
    static void
    post_bool_connective(Gecode::Model& m) {
        const auto b = m.bool_vars(3);
        rel(m, b[0], BOT_AND, b[1], b[2]);
    }
    static void
    post_bool_aggregate(Gecode::Model& m) {
        const auto b = m.bool_vars(3);
        rel(m, BOT_OR, {b[0], b[1]}, b[2]);
    }
    static void
    post_raw_clause(Gecode::Model& m) {
        const auto b = m.bool_vars(2);
        flatzinc_bool_clause(m, {b[0]}, {b[1]});
    }
    static void
    post_distinct(Gecode::Model& m) {
        const auto x = m.int_vars(3, 0, 3);
        distinct(m, {x[0], x[1], x[2]});
    }
    static void
    post_clause(Gecode::Model& m) {
        const auto b = m.bool_vars(2);
        clause(m, BOT_OR, {b[0]}, {b[1]}, 1);
    }
    static void
    post_reified(Gecode::Model& m) {
        const auto x = m.int_vars(2, 0, 3);
        const BoolRef b = m.bool_var();
        linear(m, IntArgs({1, 1}), {x[0], x[1]}, IRT_LQ, 3, eqv(b));
    }
    static void
    post_bool2int(Gecode::Model& m) {
        const BoolRef b = m.bool_var();
        const IntRef x = m.int_var(0, 1);
        flatzinc_bool2int(m, b, x);
    }
    static void
    post_channel(Gecode::Model& m) {
        const BoolRef b = m.bool_var();
        const IntRef x = m.int_var(0, 1);
        channel(m, b, x);
    }
    static void
    post_array_channel(Gecode::Model& m) {
        const auto x = m.int_vars(2, 0, 1);
        const auto y = m.int_vars(2, 0, 1);
        channel(m, {x[0], x[1]}, {y[0], y[1]});
    }
    static void
    post_regular(Gecode::Model& m) {
        const auto x = m.int_vars(2, 1, 2);
        regular(m, {x[0], x[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet(2, 2));
    }
    static void
    post_regular_nfa(Gecode::Model& m) {
        const auto x = m.int_vars(2, 1, 2);
        regular_nfa(m, std::vector<IntRef>{x[0], x[1]}, 2, 2, {IntSet({1, 2}), IntSet({1}), IntSet({2}), IntSet({1})},
                    1, IntSet({2}));
    }
    static void
    post_cost_regular(Gecode::Model& m) {
        const auto x = m.int_vars(2, 1, 2);
        const IntRef cost = m.int_var(0, 4);
        cost_regular(m, {x[0], x[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet(2, 2), IntArgs({0, 1, 1, 0}), cost);
    }
    static void
    post_extensional(Gecode::Model& m) {
        const auto x = m.int_vars(2, 0, 1);
        DFA::Transition transitions[] = {{0, 0, 1}, {0, 1, 1}, {1, 0, 1}, {-1, 0, 0}};
        int finals[] = {1, -1};
        extensional(m, {x[0], x[1]}, DFA(0, transitions, finals));
    }
    static void
    post_int_branch(Gecode::Model& m) {
        const auto x = m.int_vars(2, 0, 3);
        branch(m, x, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
    }
    static void
    post_bool_branch(Gecode::Model& m) {
        const auto b = m.bool_vars(2);
        branch(m, b, BOOL_VAR_NONE(), BOOL_VAL_MAX());
    }
    static void
    post_element(Gecode::Model& m) {
        const IntRef i = m.int_var(0, 2), r = m.int_var(0, 9);
        element(m, IntArgs({4, 5, 6}), i, r);
    }
    static void
    post_element2d(Gecode::Model& m) {
        const IntRef c = m.int_var(0, 1), r = m.int_var(0, 1), v = m.int_var(0, 9);
        element(m, IntArgs({1, 2, 3, 4}), c, 0, 2, r, 0, 2, v);
    }
    static void
    post_table(Gecode::Model& m) {
        const IntRef x = m.int_var(0, 4);
        dom(m, x, IntSet(IntArgs({1, 3})));
    }
    static void
    post_int_arithmetic(Gecode::Model& m) {
        const auto x = m.int_vars(3, 0, 3);
        mult(m, x[0], x[1], x[2]);
    }
    static void
    post_int_ite(Gecode::Model& m) {
        const BoolRef b = m.bool_var();
        const auto x = m.int_vars(3, 0, 3);
        ite(m, b, x[0], x[1], x[2]);
    }
    static void
    post_int_factor(Gecode::Model& m) {
        const auto x = m.int_vars(3, 1, 4);
        gcd(m, x[0], x[1], x[2]);
    }
    static void
    post_extrema(Gecode::Model& m) {
        const auto x = m.int_vars(3, 0, 3);
        max(m, {x[0], x[1]}, x[2]);
    }
    static void
    post_distance(Gecode::Model& m) {
        const auto x = m.int_vars(3, 0, 3);
        const IntRef p = m.int_var(0, 3);
        inter_distance(m, {x[0], x[1], x[2]}, p);
    }
    static void
    post_int_global(Gecode::Model& m) {
        const auto x = m.int_vars(3, 0, 2);
        circuit(m, {x[0], x[1], x[2]});
    }
    static void
    post_count_global(Gecode::Model& m) {
        const auto x = m.int_vars(3, 0, 2);
        const IntRef n = m.int_var(0, 3);
        count(m, {x[0], x[1], x[2]}, IntSet(1, 1), IRT_EQ, n);
    }
    static void
    post_network_flow(Gecode::Model& m) {
        const auto f = m.int_vars(1, 0, 2);
        network_flow(m, IntArgs({1}), IntArgs({2}), IntArgs({1, -1}), {f[0]});
    }
    static void
    post_reachability(Gecode::Model& m) {
        const auto n = m.bool_vars(2), e = m.bool_vars(1);
        reachable(m, IntArgs({0}), IntArgs({1}), 0, {n[0], n[1]}, {e[0]});
    }
    static void
    post_tree(Gecode::Model& m) {
        const auto n = m.bool_vars(2), e = m.bool_vars(1);
        tree(m, IntArgs({0}), IntArgs({1}), 0, {n[0], n[1]}, {e[0]});
    }
    static void
    post_weighted_tree(Gecode::Model& m) {
        const auto e = m.bool_vars(1);
        const IntRef w = m.int_var(0, 9);
        weighted_spanning_tree(m, 2, IntArgs({0}), IntArgs({1}), IntArgs({3}), {e[0]}, w);
    }
    static void
    post_path(Gecode::Model& m) {
        const auto n = m.bool_vars(2), e = m.bool_vars(1);
        graph_path(m, IntArgs({0}), IntArgs({1}), 0, 1, {n[0], n[1]}, {e[0]});
    }
    static void
    post_steiner(Gecode::Model& m) {
        const auto n = m.bool_vars(2), e = m.bool_vars(1);
        const IntRef cost = m.int_var(0, 9);
        steiner(m, IntArgs({0}), IntArgs({1}), IntArgs({3}), {n[0], n[1]}, {e[0]}, cost);
    }
    static void
    post_packing(Gecode::Model& m) {
        const auto l = m.int_vars(2, 0, 4), b = m.int_vars(2, 0, 1);
        bin_packing(m, {l[0], l[1]}, {b[0], b[1]}, IntArgs({2, 2}));
    }
    static void
    post_packing_assign(Gecode::Model& m) {
        const auto l = m.int_vars(2, 0, 4), b = m.int_vars(2, 0, 1);
        const auto conflicts = bin_packing(m, 1, {l[0], l[1]}, {b[0], b[1]}, IntArgs({2, 2}), IntArgs({3}));
        assign(m, conflicts, INT_ASSIGN_MIN());
    }
    static void
    post_array_update(Gecode::Model& m) {
        const auto a = m.int_vars(2, 0, 3), o = m.int_vars(2, 0, 3);
        const IntRef i = m.int_var(0, 1), v = m.int_var(0, 3);
        write(m, {a[0], a[1]}, i, v, {o[0], o[1]});
    }
    static void
    post_unary(Gecode::Model& m) {
        const auto s = m.int_vars(2, 0, 4);
        unary(m, {s[0], s[1]}, IntArgs({2, 3}));
    }
    static void
    post_cumulative(Gecode::Model& m) {
        const auto s = m.int_vars(2, 0, 4), d = m.int_vars(2, 1, 2), r = m.int_vars(2, 1, 1);
        cumulative(m, 2, {s[0], s[1]}, IntArgs({1, 2}), IntArgs({1, 1}), {m.bool_var(), m.bool_var()});
        static_cast<void>(d);
        static_cast<void>(r);
    }
    static void
    post_span(Gecode::Model& m) {
        const IntRef start = m.int_var(0, 3), child = m.int_var(0, 3), duration = m.int_var(1, 3);
        const BoolRef present = m.bool_var(), child_present = m.bool_var();
        span(m, {start, present}, duration, {{child, child_present}}, {m.int_var(1, 1)});
    }
    static void
    post_order(Gecode::Model& m) {
        const auto x = m.int_vars(2, 0, 4);
        const BoolRef b = m.bool_var();
        order(m, x[0], 2, x[1], 1, b);
    }
    static void
    post_symmetry(Gecode::Model& m) {
        const auto x = m.int_vars(2, 0, 1);
        var_perm_sym(m, {x[0], x[1]}, {0, 1, 1, 0}, 2);
    }
    static void
    post_custom_propagator(Gecode::Model& m) {
        const IntRef x = m.int_var(0, 1);
        const BoolRef b = m.bool_var();
        post(m, "watch", {{x}, {b}}, ModelPropagatorCallback([](ModelPropagatorContext&) {}));
    }
    static void
    post_custom_brancher(Gecode::Model& m) {
        const IntRef x = m.int_var(0, 1);
        branch(m, "pick", {{x}}, ModelBrancherCallback([](ModelBrancherContext&) {}));
    }
    static void
    post_branch_object(Gecode::Model& m) {
        const IntRef x = m.int_var(0, 1);
        const IntRef y = m.int_var(0, 1);
        (void)action(m, {x, y}, 0.5);
    }
    static void
    post_trace(Gecode::Model& m) {
        const BoolRef x = m.bool_var();
        const BoolRef y = m.bool_var();
        trace(m, {x, y}, TE_INIT | TE_PRUNE);
    }
    static void
    post_open_int_list(Gecode::Model& m) {
        distinct(m, m.open_int_list(IntSet(0, 2), 3), IPL_DOM);
    }
#ifdef GECODE_HAS_FLOAT_VARS
    /// Return the float arguments \a values.
    static FloatValArgs
    float_values(std::initializer_list<double> values) {
        FloatValArgs args(static_cast<int>(values.size()));
        int i = 0;
        for (double value : values)
            args[i++] = value;
        return args;
    }
    static void
    post_float_relation(Gecode::Model& m) {
        const FloatRef f = m.float_var(0, 1), g = m.float_var(0, 1);
        rel(m, f, FRT_LQ, g);
    }
    static void
    post_float_linear(Gecode::Model& m) {
        const FloatRef f = m.float_var(0, 1), g = m.float_var(0, 1);
        linear(m, float_values({1, 2}), {f, g}, FRT_LQ, 1);
    }
    static void
    post_float_arithmetic(Gecode::Model& m) {
        const FloatRef f = m.float_var(0, 1), g = m.float_var(0, 1), h = m.float_var(0, 1);
        mult(m, f, g, h);
    }
    static void
    post_float_array(Gecode::Model& m) {
        const FloatRef f = m.float_var(0, 1), g = m.float_var(0, 1);
        member(m, float_values({0.5, 1}), f);
        static_cast<void>(g);
    }
    static void
    post_float_order(Gecode::Model& m) {
        const FloatRef f = m.float_var(0, 1), g = m.float_var(0, 1);
        rel(m, {f, g}, FRT_LQ);
    }
    static void
    post_float_piecewise(Gecode::Model& m) {
        const FloatRef f = m.float_var(0, 1), g = m.float_var(0, 2);
        piecewise_linear(m, f, g, float_values({0, 1}), float_values({0, 2}));
    }
    static void
    post_float_conditional(Gecode::Model& m) {
        const BoolRef b = m.bool_var();
        const FloatRef f = m.float_var(0, 2);
        ite(m, {b}, float_values({2}), f);
    }
    static void
    post_float_neural(Gecode::Model& m) {
        const FloatRef x = m.float_var(1, 1), y = m.float_var(1, 1);
        neural_net(m, {x}, IntArgs({0}), {y}, IntArgs({1}), float_values({0, 0}), float_values({1}), IntArgs({0}),
                   IntArgs({0, 0}), ModelNeuronType::Relu);
    }
    static void
    post_float_channel(Gecode::Model& m) {
        const IntRef x = m.int_var(0, 3);
        const FloatRef f = m.float_var(0, 3);
        channel(m, x, f);
    }
    static void
    post_float_branch(Gecode::Model& m) {
        const FloatRef f = m.float_var(0, 1);
        branch(m, std::vector<Gecode::Model::FloatExpr>{f}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
    }
#endif
#ifdef GECODE_HAS_SET_VARS
    static void
    post_set(Gecode::Model& m) {
        const SetRef s = m.set_var(IntSet::empty, IntSet(1, 3)), t = m.set_var(IntSet::empty, IntSet(1, 3));
        rel(m, s, SRT_SUB, t);
    }
    static void
    post_set_global(Gecode::Model& m) {
        const SetRef s = m.set_var(IntSet::empty, IntSet(1, 3)), t = m.set_var(IntSet::empty, IntSet(1, 3));
        disjoint(m, {s, t});
    }
    static void
    post_set_array(Gecode::Model& m) {
        const SetRef s = m.set_var(IntSet::empty, IntSet(1, 3));
        convex(m, s);
    }
    static void
    post_set_channel(Gecode::Model& m) {
        const auto b = m.bool_vars(2);
        const SetRef s = m.set_var(IntSet::empty, IntSet(0, 1));
        channel(m, {b[0], b[1]}, s);
    }
    static void
    post_set_branch(Gecode::Model& m) {
        const SetRef s = m.set_var(IntSet::empty, IntSet(1, 3));
        branch(m, std::vector<SetRef>{s}, SET_VAR_NONE(), SET_VAL_MIN_INC());
    }
    static void
    post_set_expression(Gecode::Model& m) {
        const SetRef s = m.set_var(IntSet::empty, IntSet(1, 3)), t = m.set_var(IntSet::empty, IntSet(1, 3));
        static_cast<void>(expr(m, s | t)); // only the definition is printed
    }
#endif

    /// One test case per operation family.
    struct FamilyCase {
        OperationKind kind;
        const char* name;
        Stage stage;
        void (*build)(Gecode::Model&);
        /// The operands that the line names, separated by spaces.
        const char* operands;
    };

    using K = OperationKind;
    constexpr FamilyCase family_cases[] = {
        {K::Linear, "linear", Stage::Authored, post_linear, "i0 i1"},
        {K::BoolLinear, "bool-linear", Stage::Authored, post_bool_linear, "b0 b1"},
        {K::BoolRelation, "bool-relation", Stage::Authored, post_bool_relation, "b0 b1"},
        {K::BoolExpression, "bool-expr", Stage::Authored, post_bool_expression, "b0 b1"},
        {K::IntExpression, "int-expr", Stage::Authored, post_int_expression, "i2 i0 i1"},
#ifdef GECODE_HAS_FLOAT_VARS
        {K::FloatExpression, "float-expr", Stage::Authored, post_float_expression, "f2 f0 f1"},
#endif
        {K::BoolConnective, "bool-connective", Stage::Authored, post_bool_connective, "b0 b1 b2"},
        {K::BoolAggregate, "bool-aggregate", Stage::Authored, post_bool_aggregate, "b2 b0 b1"},
        {K::RawBoolClause, "raw-clause", Stage::Authored, post_raw_clause, "b0 b1"},
        {K::Distinct, "distinct", Stage::Authored, post_distinct, "i0 i1 i2"},
        {K::Clause, "clause", Stage::Authored, post_clause, "b0 b1"},
        {K::Reified, "reified", Stage::Authored, post_reified, "b0 i0 i1"},
        {K::Bool2Int, "bool2int", Stage::Authored, post_bool2int, "b0 i0"},
        {K::Channel, "channel", Stage::Authored, post_channel, "b0 i0"},
        {K::ArrayChannel, "array-channel", Stage::Authored, post_array_channel, "i0 i1 i2 i3"},
        {K::Regular, "regular", Stage::Authored, post_regular, "i0 i1"},
        {K::RegularNfa, "regular-nfa", Stage::Authored, post_regular_nfa, "i0 i1"},
        {K::RawCostRegular, "raw-cost-regular", Stage::Authored, post_cost_regular, "i0 i1 i2"},
        {K::CostRegular, "cost-regular", Stage::Compiled, post_cost_regular, "i0 i1 i2"},
        {K::Extensional, "extensional", Stage::Authored, post_extensional, "i0 i1"},
        {K::IntBranch, "branch-int", Stage::Authored, post_int_branch, "i0 i1"},
        {K::BoolBranch, "branch-bool", Stage::Authored, post_bool_branch, "b0 b1"},
        {K::Element, "element", Stage::Authored, post_element, "i0 i1"},
        {K::Element2D, "element2d", Stage::Authored, post_element2d, "i0 i1 i2"},
        {K::Table, "table", Stage::Authored, post_table, "i0"},
        {K::IntArithmetic, "int-arithmetic", Stage::Authored, post_int_arithmetic, "i0 i1 i2"},
        {K::IntIte, "ite", Stage::Authored, post_int_ite, "b0 i0 i1 i2"},
        {K::IntFactor, "int-factor", Stage::Authored, post_int_factor, "i0 i1 i2"},
        {K::Extrema, "extrema", Stage::Authored, post_extrema, "i0 i1 i2"},
        {K::Distance, "distance", Stage::Authored, post_distance, "i0 i1 i2 i3"},
        {K::IntGlobal, "int-global", Stage::Authored, post_int_global, "i0 i1 i2"},
        {K::CountGlobal, "count-global", Stage::Authored, post_count_global, "i0 i1 i2 i3"},
        {K::NetworkFlow, "network-flow", Stage::Authored, post_network_flow, "i0"},
        {K::Reachability, "reachability", Stage::Authored, post_reachability, "b0 b1 b2"},
        {K::Tree, "tree", Stage::Authored, post_tree, "b0 b1 b2"},
        {K::WeightedTree, "weighted-tree", Stage::Authored, post_weighted_tree, "b0 i0"},
        {K::Path, "path", Stage::Authored, post_path, "b0 b1 b2"},
        {K::Steiner, "steiner", Stage::Authored, post_steiner, "b0 b1 b2 i0"},
        {K::Packing, "packing", Stage::Authored, post_packing, "i0 i1 i2 i3"},
        {K::PackingAssign, "packing-assign", Stage::Authored, post_packing_assign, ""},
        {K::ArrayUpdate, "array-update", Stage::Authored, post_array_update, "i0 i1 i4 i5 i2 i3"},
        {K::UnaryScheduling, "unary", Stage::Authored, post_unary, "i0 i1"},
        {K::CumulativeScheduling, "cumulative", Stage::Authored, post_cumulative, "i0 i1 b0 b1"},
        {K::SpanScheduling, "span", Stage::Authored, post_span, "i0 i2 b0 i1 i3 b1"},
        {K::Order, "order", Stage::Authored, post_order, "i0 i1 b0"},
        {K::Symmetry, "symmetry", Stage::Authored, post_symmetry, "i0 i1"},
        {K::CustomPropagator, "custom-propagator", Stage::Authored, post_custom_propagator, "i0 b0"},
        {K::CustomBrancher, "custom-brancher", Stage::Authored, post_custom_brancher, "i0"},
        {K::BranchObject, "branch-object", Stage::Authored, post_branch_object, "i0 i1"},
        {K::Trace, "trace", Stage::Authored, post_trace, "b0 b1"},
        {K::OpenIntList, "open-int-list", Stage::Authored, post_open_int_list, ""},
#ifdef GECODE_HAS_FLOAT_VARS
        {K::FloatRelation, "float-relation", Stage::Authored, post_float_relation, "f0 f1"},
        {K::FloatLinear, "float-linear", Stage::Authored, post_float_linear, "f0 f1"},
        {K::FloatArithmetic, "float-arithmetic", Stage::Authored, post_float_arithmetic, "f0 f1 f2"},
        {K::FloatArray, "float-array", Stage::Authored, post_float_array, "f0"},
        {K::FloatOrder, "float-order", Stage::Authored, post_float_order, "f0 f1"},
        {K::FloatPiecewise, "float-piecewise", Stage::Authored, post_float_piecewise, "f0 f1"},
        {K::FloatConditional, "float-conditional", Stage::Authored, post_float_conditional, "f0 b0"},
        {K::FloatNeural, "float-neural", Stage::Authored, post_float_neural, "f0 f1"},
        {K::FloatChannel, "float-channel", Stage::Authored, post_float_channel, "i0 f0"},
        {K::FloatBranch, "branch-float", Stage::Authored, post_float_branch, "f0"},
#endif
#ifdef GECODE_HAS_SET_VARS
        {K::Set, "set", Stage::Authored, post_set, "s0 s1"},
        {K::SetGlobal, "set-global", Stage::Authored, post_set_global, "s0 s1"},
        {K::SetArray, "set-array", Stage::Authored, post_set_array, "s0"},
        {K::SetChannel, "set-channel", Stage::Authored, post_set_channel, "b0 b1 s0"},
        {K::SetBranch, "branch-set", Stage::Authored, post_set_branch, "s0"},
        {K::SetExpression, "set-expr", Stage::Authored, post_set_expression, "s2 s0 s1"},
#endif
    };

    static constexpr bool
    cases_cover_every_kind() {
        if (std::size(family_cases) != ModelDetail::operation_kind_count)
            return false;
        for (std::size_t i = 0; i < std::size(family_cases); i++)
            if (static_cast<std::size_t>(family_cases[i].kind) != i)
                return false;
        return true;
    }
    static_assert(cases_cover_every_kind(), "every operation kind needs exactly one case, in kind order");

    /// Return the ordinal of the first operation of \a kind, or -1.
    static long
    first_operation(const ModelDetail::Records& records, OperationKind kind) {
        for (std::size_t i = 0; i < records.operations.size(); i++)
            if (records.operations[i].kind == kind)
                return static_cast<long>(i);
        return -1;
    }

    /// Return the line of \a text that starts with \a prefix, or an empty string.
    static std::string
    line_with_prefix(const std::string& text, const std::string& prefix) {
        std::istringstream lines(text);
        std::string line;
        while (std::getline(lines, line))
            if (line.starts_with(prefix))
                return line;
        return std::string();
    }

    /// Return whether \a line names \a operand, not merely a longer index.
    static bool
    names_operand(const std::string& line, const std::string& operand) {
        for (std::size_t at = line.find(operand); at != std::string::npos; at = line.find(operand, at + 1)) {
            const std::size_t end = at + operand.size();
            const bool starts = at == 0 || std::isalnum(static_cast<unsigned char>(line[at - 1])) == 0;
            const bool ends = end == line.size() || std::isdigit(static_cast<unsigned char>(line[end])) == 0;
            if (starts && ends)
                return true;
        }
        return false;
    }

    /// Print the first operation of a family and check its line.
    class PrintFamily : public Test::Base {
        const FamilyCase& family;

    public:
        explicit PrintFamily(const FamilyCase& family0)
            : Test::Base(std::string("Model::Print::Family::") + family0.name), family(family0) {}
        bool
        run() override {
            Gecode::Model model;
            family.build(model);
            std::ostringstream text;
            long ordinal;
            if (family.stage == Stage::Authored) {
                ordinal = first_operation(*ModelDetail::Access::store(model), family.kind);
                print(text, model);
            } else {
                const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
                ordinal = first_operation(Inspector::store(compiled), family.kind);
                print(text, compiled);
            }
            if (ordinal < 0) {
                olog << ind(2) << "no operation of the family at this stage:\n" << text.str();
                return false;
            }
            const std::string prefix = "  #" + std::to_string(ordinal) + " " + family.name;
            const std::string line = line_with_prefix(text.str(), prefix);
            bool found = !line.empty() &&
                         (line.size() == prefix.size() || line[prefix.size()] == ' ' || line[prefix.size()] == '.');
            std::istringstream operands(family.operands);
            for (std::string operand; operands >> operand;)
                if (!names_operand(line, operand))
                    found = false;
            if (!found)
                olog << ind(2) << "line \"" << line << "\" in:\n" << text.str();
            return found;
        }
    };

    /// Register one test per family case.
    class PrintFamilies {
        std::vector<std::unique_ptr<PrintFamily>> tests;

    public:
        PrintFamilies() {
            for (const FamilyCase& family : family_cases)
                tests.emplace_back(new PrintFamily(family));
        }
    } print_families;

    /*
     * Builders whose models differ only in the constant c, so that their
     * printed texts must differ in it.
     */
    static void
    constant_raw_clause(Gecode::Model& m, int c) {
        const auto b = m.bool_vars(2);
        flatzinc_bool_clause(m, {b[0], b[1]}, {FlatZincBool::constant(c != 0)});
    }
    static void
    constant_bool2int(Gecode::Model& m, int c) {
        const BoolRef b = m.bool_var();
        flatzinc_bool2int(m, b, c);
    }
    static void
    constant_regular(Gecode::Model& m, int c) {
        const auto x = m.int_vars(2, 1, 2);
        regular(m, {x[0], x[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet(c, c));
    }
    static void
    constant_regular_nfa(Gecode::Model& m, int c) {
        const auto x = m.int_vars(2, 1, 2);
        regular_nfa(m, std::vector<IntRef>{x[0], x[1]}, 2, 2, {IntSet({1, 2}), IntSet({c}), IntSet({2}), IntSet({1})},
                    1, IntSet({2}));
    }
    static void
    constant_cost_regular(Gecode::Model& m, int c) {
        const auto x = m.int_vars(2, 1, 2);
        const IntRef cost = m.int_var(0, 9);
        cost_regular(m, {x[0], x[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet(2, 2), IntArgs({0, c, c, 0}), cost);
    }
    static void
    constant_extensional(Gecode::Model& m, int c) {
        const auto x = m.int_vars(2, 0, 3);
        DFA::Transition transitions[] = {{0, c, 1}, {1, 0, 1}, {-1, 0, 0}};
        int finals[] = {1, -1};
        extensional(m, {x[0], x[1]}, DFA(0, transitions, finals));
    }
    static void
    constant_table(Gecode::Model& m, int c) {
        const auto x = m.int_vars(2, 0, 3);
        TupleSet tuples(2);
        tuples.add(IntArgs({0, c})).add(IntArgs({2, 2})).finalize();
        extensional(m, {x[0], x[1]}, tuples);
    }
    static void
    constant_int_branch(Gecode::Model& m, int c) {
        const auto x = m.int_vars(2, 0, 3);
        branch(m, x, INT_VAR_AFC_MAX(c / 4.0), INT_VAL_MIN());
    }
    static void
    constant_bool_branch(Gecode::Model& m, int c) {
        const auto b = m.bool_vars(2);
        branch(m, b, BOOL_VAR_RND(Rnd(static_cast<unsigned int>(c))), BOOL_VAL_MAX());
    }
    static void
    constant_inter_distance(Gecode::Model& m, int c) {
        const auto x = m.int_vars(3, 0, 9);
        inter_distance(m, {x[0], x[1], x[2]}, c);
    }
    static void
    constant_sequence(Gecode::Model& m, int c) {
        const auto x = m.int_vars(3, 0, 2);
        sequence(m, {x[0], x[1], x[2]}, IntSet(1, 1), 2, 0, c);
    }
    static void
    constant_precede(Gecode::Model& m, int c) {
        const auto x = m.int_vars(3, 0, 5);
        precede(m, {x[0], x[1], x[2]}, c, c + 1);
    }
    static void
    constant_circuit(Gecode::Model& m, int c) {
        const auto x = m.int_vars(3, 0, 5);
        circuit(m, c, {x[0], x[1], x[2]});
    }
    static void
    constant_count_value(Gecode::Model& m, int c) {
        const auto x = m.int_vars(3, 0, 3);
        count(m, {x[0], x[1], x[2]}, c, IRT_EQ, 2);
    }
    static void
    constant_count_result(Gecode::Model& m, int c) {
        const auto x = m.int_vars(3, 0, 3);
        count(m, {x[0], x[1], x[2]}, 2, IRT_LQ, c);
    }
    static void
    constant_among(Gecode::Model& m, int c) {
        const auto x = m.int_vars(3, 0, 3);
        const IntRef n = m.int_var(0, 3);
        count(m, {x[0], x[1], x[2]}, IntSet(c, c), IRT_EQ, n);
    }
    static void
    constant_gcc_sets(Gecode::Model& m, int c) {
        const auto x = m.int_vars(3, 1, 2);
        count(m, {x[0], x[1], x[2]}, IntSetArgs({IntSet(0, c), IntSet(0, 3)}), IntArgs({1, 2}));
    }
    static void
    constant_network_flow(Gecode::Model& m, int c) {
        const auto f = m.int_vars(1, 0, 3);
        network_flow(m, IntArgs({1}), IntArgs({2}), IntArgs({c, -c}), {f[0]});
    }
    static void
    constant_reachability(Gecode::Model& m, int c) {
        const auto n = m.bool_vars(2), e = m.bool_vars(1);
        reachable(m, IntArgs({0}), IntArgs({1}), c, {n[0], n[1]}, {e[0]});
    }
    static void
    constant_tree(Gecode::Model& m, int c) {
        const auto n = m.bool_vars(2), e = m.bool_vars(1);
        tree(m, IntArgs({0}), IntArgs({1}), c, {n[0], n[1]}, {e[0]});
    }
    static void
    constant_weighted_tree(Gecode::Model& m, int c) {
        const auto e = m.bool_vars(1);
        const IntRef w = m.int_var(0, 9);
        weighted_spanning_tree(m, 2, IntArgs({0}), IntArgs({1}), IntArgs({c}), {e[0]}, w);
    }
    static void
    constant_path(Gecode::Model& m, int c) {
        const auto n = m.bool_vars(2), e = m.bool_vars(2);
        graph_path(m, IntArgs({0, 1}), IntArgs({1, 0}), c, 1 - c, {n[0], n[1]}, {e[0], e[1]});
    }
    static void
    constant_steiner(Gecode::Model& m, int c) {
        const auto n = m.bool_vars(2), e = m.bool_vars(1);
        const IntRef cost = m.int_var(0, 9);
        steiner(m, IntArgs({0}), IntArgs({1}), IntArgs({c}), {n[0], n[1]}, {e[0]}, cost);
    }
    static void
    constant_array_update(Gecode::Model& m, int c) {
        const auto a = m.int_vars(2, 0, 3), o = m.int_vars(2, 0, 3);
        const IntRef i = m.int_var(c, c + 1), v = m.int_var(0, 3);
        write(m, c, {a[0], a[1]}, i, v, {o[0], o[1]});
    }
    static void
    constant_symmetry(Gecode::Model& m, int c) {
        const auto x = m.int_vars(2, 0, 1);
        var_perm_sym(m, {x[0], x[1]}, {c, 1 - c, 1 - c, c}, 2);
    }
#ifdef GECODE_HAS_FLOAT_VARS
    static void
    constant_float_branch(Gecode::Model& m, int c) {
        const FloatRef f = m.float_var(0, 1);
        branch(m, std::vector<Gecode::Model::FloatExpr>{f}, FLOAT_VAR_AFC_MAX(c / 4.0), FLOAT_VAL_SPLIT_MIN());
    }
#endif
#ifdef GECODE_HAS_SET_VARS
    static void
    constant_set_count(Gecode::Model& m, int c) {
        const SetRef s = m.set_var(IntSet::empty, IntSet(1, 3)), t = m.set_var(IntSet::empty, IntSet(1, 3));
        count(m, {s, t}, IntSet(c, c), IRT_EQ, 1);
    }
    static void
    constant_set_branch(Gecode::Model& m, int c) {
        const SetRef s = m.set_var(IntSet::empty, IntSet(1, 3));
        branch(m, std::vector<SetRef>{s}, SET_VAR_AFC_MAX(c / 4.0), SET_VAL_MIN_INC());
    }
#endif

    /// Two models that differ only in one constant, and how each prints it.
    struct ConstantCase {
        const char* name;
        void (*build)(Gecode::Model&, int);
        int first, second;
        const char* first_fragment;
        const char* second_fragment;
    };

    constexpr ConstantCase constant_cases[] = {
        {"raw-clause", constant_raw_clause, 0, 1, "neg=[0]", "neg=[1]"},
        {"bool2int", constant_bool2int, 0, 1, "value=0", "value=1"},
        {"regular", constant_regular, 1, 2, "finals=[1]", "finals=[2]"},
        {"regular-nfa", constant_regular_nfa, 1, 2, "[{1 2} {1} {2} {1}]", "[{1 2} {2} {2} {1}]"},
        {"cost-regular", constant_cost_regular, 1, 3, "costs=[0 1 1 0]", "costs=[0 3 3 0]"},
        {"extensional", constant_extensional, 1, 3, "0:1->1", "0:3->1"},
        {"table", constant_table, 1, 3, "(0 1)", "(0 3)"},
        {"branch-int", constant_int_branch, 1, 3, "decay=0.25", "decay=0.75"},
        {"branch-bool", constant_bool_branch, 1, 3,
         "rnd=splitmix-v1:0000000000000001:", "rnd=splitmix-v1:0000000000000003:"},
        {"inter-distance", constant_inter_distance, 1, 3, "separation=1", "separation=3"},
        {"sequence", constant_sequence, 1, 2, "bounds=0..1", "bounds=0..2"},
        {"precede", constant_precede, 1, 3, "chain=[1 2]", "chain=[3 4]"},
        {"circuit", constant_circuit, 0, 1, "offset=0", "offset=1"},
        {"count-value", constant_count_value, 1, 3, "value=1 == 2", "value=3 == 2"},
        {"count-result", constant_count_result, 1, 3, "value=2 <= 1", "value=2 <= 3"},
        {"among", constant_among, 1, 3, "values=[1]", "values=[3]"},
        {"gcc-sets", constant_gcc_sets, 1, 2, "sets=[{0..1} {0..3}]", "sets=[{0..2} {0..3}]"},
        {"network-flow", constant_network_flow, 1, 2, "balances=[1 -1]", "balances=[2 -2]"},
        {"reachability", constant_reachability, 0, 1, "root=0", "root=1"},
        {"tree", constant_tree, 0, 1, "root=0", "root=1"},
        {"weighted-tree", constant_weighted_tree, 1, 3, "0-1(1):b0", "0-1(3):b0"},
        {"path", constant_path, 0, 1, "source=0 sink=1", "source=1 sink=0"},
        {"steiner", constant_steiner, 1, 3, "0-1(1):b2", "0-1(3):b2"},
        {"array-update", constant_array_update, 0, 1, "offset=0", "offset=1"},
        {"symmetry", constant_symmetry, 0, 1, "permutations=[0 1 1 0]", "permutations=[1 0 0 1]"},
#ifdef GECODE_HAS_FLOAT_VARS
        {"branch-float", constant_float_branch, 1, 3, "decay=0.25", "decay=0.75"},
#endif
#ifdef GECODE_HAS_SET_VARS
        {"set-count", constant_set_count, 1, 3, "value={1}", "value={3}"},
        {"branch-set", constant_set_branch, 1, 3, "decay=0.25", "decay=0.75"},
#endif
    };

    /// Two models that differ only in one constant print differently.
    class PrintConstant : public Test::Base {
        const ConstantCase& constant;

    public:
        explicit PrintConstant(const ConstantCase& constant0)
            : Test::Base(std::string("Model::Print::Constant::") + constant0.name), constant(constant0) {}
        bool
        run() override {
            Gecode::Model first, second;
            constant.build(first, constant.first);
            constant.build(second, constant.second);
            std::ostringstream first_text, second_text;
            print(first_text, first);
            print(second_text, second);
            if (first_text.str() != second_text.str() && first_text.str().contains(constant.first_fragment) &&
                second_text.str().contains(constant.second_fragment))
                return true;
            olog << ind(2) << "expected \"" << constant.first_fragment << "\" in:\n"
                 << first_text.str() << ind(2) << "and \"" << constant.second_fragment << "\" in:\n"
                 << second_text.str();
            return false;
        }
    };

    /// Register one test per constant case.
    class PrintConstants {
        std::vector<std::unique_ptr<PrintConstant>> tests;

    public:
        PrintConstants() {
            for (const ConstantCase& constant : constant_cases)
                tests.emplace_back(new PrintConstant(constant));
        }
    } print_constants;

    /// Return the text that print() writes for \a model.
    template <class M>
    static std::string
    printed(const M& model) {
        std::ostringstream out;
        print(out, model);
        return out.str();
    }

    /// Check that \a text contains each of \a parts, and log it otherwise.
    static bool
    contains_all(const std::string& text, std::initializer_list<const char*> parts) {
        for (const char* part : parts)
            if (!text.contains(part)) {
                olog << ind(2) << "missing \"" << part << "\" in:\n" << text;
                return false;
            }
        return true;
    }

    /// Heading, variables, objective, output and relaxation sections.
    class Sections : public Test::Base {
    public:
        Sections() : Test::Base("Model::Print::Sections") {}
        bool
        run() override {
            Gecode::Model empty;
            if (!contains_all(printed(empty), {"model: 0 int, 0 bool, ", "\nvariables: none\n", "\noperations: none\n",
                                               "\nobjective: none\n", "\noutput: none\n", "\nrelax: none\n"}))
                return false;
            Gecode::Model m;
            const auto x = m.int_vars(3, 0, 3);
            const IntRef y = m.int_var(-2, 9);
            const BoolRef b = m.bool_var();
            dom(m, y, IntSet(IntArgs({-2, 4, 9})));
            rel(m, x[0] + x[1] == b);
            minimize(m, x[0] + 2 * x[1]);
            output_text(m, "v=\t");
            output(m, y);
            restart_relax(m, {x[0]});
            if (!contains_all(printed(m),
                              {"model: 5 int, 1 bool, ", "3 operations\n", "\n  i0..i2 in 0..3\n", "\n  i3 in -2..9\n",
                               "\n  i4 in 0..1 aux\n", "\n  b0 in 0..1\n", "\n  #0 table.int-in [i3] in {-2 4 9}\n",
                               "\nobjective: minimize i0 + 2*i1\n", "\n  text \"v=\\t\"\n", "\n  int i3\n",
                               "\nrelax: [i0]\n"}))
                return false;
            const CompiledModel compiled = m.compile(ModelCompileLevel::Direct);
            return contains_all(printed(compiled), {"compiled model O0: ", "\npasses: ", "\nviews:\n  i4 = b0\n",
                                                    "\nobjective: minimize i0 + 2*i1\n"});
        }
    } sections;

    /// Lexicographic, float and custom objectives.
    class Objectives : public Test::Base {
    public:
        Objectives() : Test::Base("Model::Print::Objectives") {}
        bool
        run() override {
            Gecode::Model lex;
            const auto x = lex.int_vars(2, 0, 3);
            maximize(lex, std::vector<Gecode::Model::IntExpr>{x[0], x[1] + 1});
            if (!contains_all(printed(lex), {"\nobjective: maximize lex i0, i1 + 1\n"}))
                return false;
            Gecode::Model custom;
            const IntRef c = custom.int_var(0, 3);
            ModelDependencies dependencies;
            dependencies.integers = {c};
            custom_objective(
                custom, dependencies, [](ModelObjectivePruneContext&, const ModelObjectiveReadContext&) {},
                [](const ModelObjectiveReadContext&, const ModelObjectiveReadContext&) {
                    return SpaceComparison::Equivalent;
                });
            if (!contains_all(printed(custom), {"\nobjective: custom deps=[i0]\n"}))
                return false;
#ifdef GECODE_HAS_FLOAT_VARS
            Gecode::Model floating;
            const FloatRef f = floating.float_var(0, 1);
            minimize(floating, f);
            if (!contains_all(printed(floating), {"\n  f0 in [0, 1]\n", "\nobjective: minimize f0\n"}))
                // NOLINTNEXTLINE(readability-simplify-boolean-expr): the checks above depend on the configuration
                return false;
#endif
            return true;
        }
    } objectives;

    /// Affine operands of products and quotients keep their parentheses.
    class Precedence : public Test::Base {
    public:
        Precedence() : Test::Base("Model::Print::Precedence") {}
        bool
        run() override {
            Gecode::Model m;
            const auto x = m.int_vars(3, 1, 4);
            // Only the printed definitions are checked, not their handles.
            static_cast<void>(expr(m, (x[0] + x[1]) * x[2]));
            static_cast<void>(expr(m, x[0] / (x[1] + x[2])));
            static_cast<void>(expr(m, (x[0] + 1) * x[1]));
            static_cast<void>(expr(m, x[0] % (2 * x[1])));
            if (!contains_all(printed(m), {"i3 = ((i0 + i1) * i2)\n", "i4 = (i0 / (i1 + i2))\n",
                                           "i5 = ((i0 + 1) * i1)\n", "i6 = (i0 % (2*i1))\n"}))
                return false;
#ifdef GECODE_HAS_FLOAT_VARS
            Gecode::Model floating;
            const FloatRef f = floating.float_var(1, 2), g = floating.float_var(1, 2), h = floating.float_var(1, 2);
            static_cast<void>(expr(floating, (f + g) * h));
            static_cast<void>(expr(floating, f / (g + h)));
            if (!contains_all(printed(floating), {"f3 = ((f0 + f1) * f2)\n", "f4 = (f0 / (f1 + f2))\n"}))
                // NOLINTNEXTLINE(readability-simplify-boolean-expr): the checks above depend on the configuration
                return false;
#endif
            return true;
        }
    } precedence;

    /// Branchings print their selections, functions, assignments and
    /// symmetries.
    class PrintBranch : public Test::Base {
        /// One printed branching: what to post and the lines it prints.
        struct Row {
            const char* label;
            std::function<void(Gecode::Model&)> post;
            std::vector<std::string> lines;
        };

    public:
        PrintBranch() : Test::Base("Model::Print::Branch") {}
        bool
        run() override {
            std::vector<Row> rows{
                {"functions",
                 [](Gecode::Model& m) {
                     const auto x = m.int_vars(2, 0, 3);
                     branch(m, x, INT_VAR_MERIT_MAX([](const Space&, IntVar v, int) {
                                return static_cast<double>(v.size());
                            }),
                            INT_VAL([](const Space&, IntVar v, int) { return v.min(); }), nullptr,
                            [](const Space&, const Brancher&, unsigned int, IntVar, int, const int&, std::ostream&) {});
                 },
                 {"[i0 i1] var=merit-max val=val-commit functions=merit,value,print\n"}},
                {"last conflict and solution values",
                 [](Gecode::Model& m) {
                     const auto x = m.int_vars(2, 0, 3);
                     const IntSolutionValues sv(2);
                     branch(m, x, INT_VAR_LAST_CONFLICT(2, INT_VAR_SIZE_MIN()), INT_VAL_SOLUTION(sv, INT_VAL_MIN()));
                 },
                 {"[i0 i1] var=size-min val=solution-min lc=2 functions=solution\n"}},
                {"Boolean assignments",
                 [](Gecode::Model& m) {
                     const auto b = m.bool_vars(2);
                     assign(m, b, BOOL_VAR_DEGREE_MAX(), BOOL_ASSIGN_MAX());
                     branch(m, b[1], BOOL_VAL_MIN());
                 },
                 {"[b0 b1] var=degree-max assign=max\n", "[b1] var=none val=min\n"}},
                {"symmetries",
                 [](Gecode::Model& m) {
                     const auto x = m.int_vars(4, 0, 2);
                     const auto b = m.bool_vars(2);
                     branch(m, x, INT_VAR_NONE(), INT_VAL_MIN(),
                            {variable_symmetry(Gecode::Model::IntExprArgs({x[2], x[0]})),
                             variable_sequence_symmetry(x, 2), values_reflect(x[0]), value_symmetry(IntSet({0, 2})),
                             value_sequence_symmetry(IntArgs({0, 1, 1, 0}), 2)});
                     branch(m, b, BOOL_VAR_NONE(), BOOL_VAL_MIN(), ModelSymmetries());
                     branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
                 },
                 {"val=min symmetries=variables[i2 i0],variable-sequences/2[i0 i1 i2 i3],"
                  "value-sequences/1[2 0],values{0,2},value-sequences/2[0 1 1 0]\n",
                  "[b0 b1] var=none val=min symmetries=none\n", "[i0 i1 i2 i3] var=none val=min\n"}}};
#ifdef GECODE_HAS_SET_VARS
            rows.push_back(
                {"set assignments",
                 [](Gecode::Model& m) { assign(m, m.set_var(IntSet::empty, IntSet(0, 2)), SET_ASSIGN_MAX_EXC()); },
                 {"[s0] var=none assign=max-exc\n"}});
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            rows.push_back({"float assignments",
                            [](Gecode::Model& m) { assign(m, m.float_var(0, 1), FLOAT_ASSIGN_RND(Rnd(3))); },
                            {"[f0] var=none assign=rnd"}});
#endif
            for (const Row& row : rows) {
                Gecode::Model m;
                row.post(m);
                const std::string text = printed(m);
                for (const std::string& line : row.lines)
                    if (!text.contains(line)) {
                        olog << "Model check failed: " << row.label << " print without " << line << '\n';
                        return false;
                    }
            }
            return true;
        }
    } print_branch;

    /// Long lists, expression trees and output text are truncated.
    class Truncation : public Test::Base {
    public:
        Truncation() : Test::Base("Model::Print::Truncation") {}
        bool
        run() override {
            Gecode::Model m;
            const auto x = m.int_vars(40, 0, 3);
            distinct(m, std::vector<IntRef>(x.begin(), x.end()));
            Gecode::Model::IntExpr product = x[0];
            for (int i = 1; i < 400; i++)
                product = product * x[i % 40];
            static_cast<void>(expr(m, product)); // only the definition is printed
            output_text(m, std::string(500, 'z'));
            const std::string text = printed(m);
            if (!contains_all(text, {" i15 ... (40 total)]\n", "...", " ... (500 characters)\n"}))
                return false;
            std::istringstream lines(text);
            std::string line;
            while (std::getline(lines, line))
                if (line.size() > 1000) {
                    olog << ind(2) << "line of " << line.size() << " characters\n";
                    return false;
                }
            return true;
        }
    } truncation;

    /// Build a model that holds every callback kind and counts their calls.
    static void
    post_callbacks(Gecode::Model& m, const std::shared_ptr<unsigned int>& calls) {
        const IntRef x = m.int_var(0, 3);
        const BoolRef b = m.bool_var();
        post(m, "watch", {{x}, {b}}, ModelPropagatorCallback([calls](ModelPropagatorContext&) { ++*calls; }));
        branch(m, "pick", {{x}}, ModelBrancherCallback([calls](ModelBrancherContext&) { ++*calls; }));
        ModelDependencies dependencies;
        dependencies.integers = {x};
        custom_objective(
            m, dependencies, [calls](ModelObjectivePruneContext&, const ModelObjectiveReadContext&) { ++*calls; },
            [calls](const ModelObjectiveReadContext&, const ModelObjectiveReadContext&) {
                ++*calls;
                return SpaceComparison::Equivalent;
            });
        output_callback(m, "show", {{x}, {b}}, [calls](ModelOutputContext&) { ++*calls; });
    }

    /// Printing runs no callback and leaves the model unchanged.
    class Immutable : public Test::Base {
    public:
        Immutable() : Test::Base("Model::Print::Immutable") {}
        bool
        run() override {
            const auto calls = std::make_shared<unsigned int>(0);
            Gecode::Model m;
            post_callbacks(m, calls);
            const auto x = m.int_vars(2, 0, 3);
            rel(m, x[0] * x[1] <= 2);
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
            const auto revision = Inspector::revision(m);
            const auto identity = Inspector::identity(m);
            const auto operations = ModelDetail::Access::store(m)->operations.size();
            const std::string first = printed(m);
            if (printed(m) != first || Inspector::revision(m) != revision || Inspector::identity(m) != identity ||
                ModelDetail::Access::store(m)->operations.size() != operations || *calls != 0)
                return false;
            if (!contains_all(first, {"custom-propagator \"watch\" deps=[i0 b0]", "custom-brancher \"pick\" deps=[i0]",
                                      "objective: custom deps=[i0]", "callback \"show\" deps=[i0 b0]"}))
                return false;
            const CompiledModel compiled = m.compile(ModelCompileLevel::Basic);
            const unsigned int after_compile = *calls;
            const std::string text = printed(compiled);
            return printed(compiled) == text && *calls == after_compile && Inspector::revision(m) == revision;
        }
    } immutable;

    /// Empty, moved-from and consumed models cannot print.
    class InvalidState : public Test::Base {
    public:
        InvalidState() : Test::Base("Model::Print::InvalidState") {}
        /// Return whether printing \a model throws ModelInvalidState.
        template <class M>
        static bool
        rejects(const M& model) {
            try {
                printed(model);
            } catch (const ModelInvalidState&) {
                return true;
            }
            return false;
        }
        bool
        run() override {
            Gecode::Model moved;
            static_cast<void>(moved.int_var(0, 1)); // a nonempty model
            Gecode::Model target(std::move(moved));
            Gecode::Model consumed;
            static_cast<void>(consumed.int_var(0, 1)); // a nonempty model
            const CompiledModel compiled = std::move(consumed).compile();
            // The test checks the moved-from state.
            // NOLINTNEXTLINE(bugprone-use-after-move)
            return rejects(moved) && rejects(consumed) && rejects(CompiledModel()) && !rejects(target) &&
                   !rejects(compiled);
        }
    } invalid_state;

    /// The dumps that compiling \a model with \a options writes.
    static std::string
    dumped(const Gecode::Model& model, ModelCompileOptions options, const std::string& key) {
        std::ostringstream out;
        model_dump_pass(options, key, out);
        (void)model.compile(options);
        return out.str();
    }

    /// Return the number of times \a part occurs in \a text.
    static std::size_t
    occurrences(const std::string& text, const std::string& part) {
        std::size_t count = 0;
        for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size()))
            count++;
        return count;
    }

    /// The two dumps of one pass, split at their headings.
    struct DumpParts {
        std::string before, after;
    };

    /**
     * Split \a text into the dumps before and after pass \a key. Return
     * false, logging \a text, unless \a text is exactly the before dump
     * followed by the after dump, each with one heading.
     */
    static bool
    split_dump(const std::string& text, const std::string& key, DumpParts& parts) {
        const std::string before = "model before pass " + key + ": ";
        const std::string after = "model after pass " + key + ": ";
        const std::size_t middle = text.find(after);
        if (!text.starts_with(before) || middle == std::string::npos || occurrences(text, before) != 1 ||
            occurrences(text, after) != 1 || occurrences(text, "model before pass ") != 1 ||
            occurrences(text, "model after pass ") != 1) {
            olog << ind(2) << "no single dump around " << key << " in:\n" << text;
            return false;
        }
        parts.before = text.substr(0, middle);
        parts.after = text.substr(middle);
        return true;
    }

    /// A small model with an equality for aliasing and a raw expression.
    static Gecode::Model
    dump_model() {
        Gecode::Model m;
        const auto x = m.int_vars(3, 0, 3);
        rel(m, x[0] == x[1]);
        rel(m, x[0] * x[2] <= 4);
        branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
        return m;
    }

    /// Compile options at \a level.
    static ModelCompileOptions
    at_level(ModelCompileLevel level) {
        ModelCompileOptions options;
        options.level = level;
        return options;
    }

    /// The dumps around expression legalization show the raw expression
    /// before and its legalized records after.
    class DumpLegalization : public Test::Base {
    public:
        DumpLegalization() : Test::Base("Model::Print::Dump::Legalization") {}
        bool
        run() override {
            const Gecode::Model m = dump_model();
            DumpParts parts;
            if (!split_dump(dumped(m, at_level(ModelCompileLevel::Direct), "expression-legalization"),
                            "expression-legalization", parts))
                return false;
            if (!contains_all(parts.before, {"int-expr", "3 int, 0 bool, "}) ||
                !contains_all(parts.after, {"int-arithmetic.times"}) || parts.after.contains("int-expr")) {
                olog << ind(2) << "after:\n" << parts.after;
                return false;
            }
            return true;
        }
    } dump_legalization;

    /// A dump at a fused Basic pass shows that pass alone and keeps the
    /// solutions of the compiled model.
    class DumpBasic : public Test::Base {
    public:
        DumpBasic() : Test::Base("Model::Print::Dump::Basic") {}
        bool
        run() override {
            const Gecode::Model m = dump_model();
            const ModelCompileOptions options = at_level(ModelCompileLevel::Basic);
            DumpParts parts;
            if (!split_dump(dumped(m, options, "aliasing"), "aliasing", parts))
                return false;
            // Normalization has run before the dump; aliasing then merges the
            // equal pair, which removes their equality.
            const char* equality = "linear [1*i0 -1*i1] == 0";
            if (!contains_all(parts.before, {equality}) || parts.after.contains(equality) ||
                occurrences(parts.after, "\n  #") >= occurrences(parts.before, "\n  #")) {
                olog << ind(2) << "aliasing did not remove the equality:\n" << parts.after;
                return false;
            }
            std::ostringstream out;
            ModelCompileOptions dumping = options;
            model_dump_pass(dumping, "aliasing", out);
            const unsigned int with_dump = solution_count(m.compile(dumping));
            const unsigned int without_dump = solution_count(m.compile(options));
            if (with_dump != without_dump || with_dump == 0) {
                olog << ind(2) << with_dump << " solutions with the dump, " << without_dump << " without\n";
                return false;
            }
            for (const char* key : {"normalization", "liveness"}) {
                if (!split_dump(dumped(m, options, key), key, parts))
                    return false;
            }
            return true;
        }
    } dump_basic;

    /// A registered local pass and a replaced built-in are dump points.
    class DumpLocalPass : public Test::Base {
    public:
        DumpLocalPass() : Test::Base("Model::Print::Dump::LocalPass") {}
        bool
        run() override {
            const Gecode::Model m = dump_model();
            unsigned int calls = 0;
            ModelCompileOptions local = at_level(ModelCompileLevel::Basic);
            model_add_pass(local, "test/probe", ModelPassPlacement::after("aliasing"),
                           [&calls](ModelPassContext&) { calls++; });
            DumpParts parts;
            if (!split_dump(dumped(m, local, "test/probe"), "test/probe", parts) || calls != 1 ||
                parts.before.substr(parts.before.find(':')) != parts.after.substr(parts.after.find(':')))
                return false;
            ModelCompileOptions replaced = at_level(ModelCompileLevel::Basic);
            model_replace_pass(replaced, "aliasing", [](ModelPassContext& context) { context.run_builtin(); });
            if (!split_dump(dumped(m, replaced, "aliasing"), "aliasing", parts))
                return false;
            std::ostringstream out;
            model_dump_pass(replaced, "aliasing", out);
            return solution_count(m.compile(replaced)) == solution_count(m.compile(ModelCompileLevel::Basic));
        }
    } dump_local_pass;

    /// Unknown and disabled dump passes are rejected before the model is
    /// taken, and the dump request belongs to the options.
    class DumpOptions : public Test::Base {
    public:
        DumpOptions() : Test::Base("Model::Print::Dump::Options") {}
        /// Return whether compiling \a m with a dump of \a key in \a options
        /// throws ModelInvalidArgument, from both compile overloads and from
        /// model_compile_pipeline, while \a m stays intact and nothing is
        /// written.
        static bool
        rejects(Gecode::Model& m, ModelCompileOptions options, const std::string& key) {
            std::ostringstream out;
            model_dump_pass(options, key, out);
            unsigned int thrown = 0;
            try {
                (void)model_compile_pipeline(options);
            } catch (const ModelInvalidArgument&) {
                thrown++;
            }
            try {
                (void)m.compile(options);
            } catch (const ModelInvalidArgument&) {
                thrown++;
            }
            try {
                (void)std::move(m).compile(options);
            } catch (const ModelInvalidArgument&) {
                thrown++;
            }
            // The test checks the moved-from state.
            // NOLINTNEXTLINE(bugprone-use-after-move)
            return thrown == 3 && out.str().empty() && printed(m).starts_with("model: 3 int");
        }
        bool
        run() override {
            Gecode::Model m = dump_model();
            ModelCompileOptions local = at_level(ModelCompileLevel::Basic);
            model_add_pass(local, "test/probe", ModelPassPlacement::after("aliasing"), [](ModelPassContext&) {});
            local.disable_passes = {"test/probe"};
            if (!rejects(m, at_level(ModelCompileLevel::Basic), "no-such-pass") ||
                !rejects(m, at_level(ModelCompileLevel::Basic), "cse") || !rejects(m, local, "test/probe"))
                return false;
            ModelCompileOptions options;
            if (ModelDetail::Access::passes(options))
                return false;
            try {
                model_dump_pass(options, "", std::cout);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            // A later request replaces an earlier one, and copies keep it.
            std::ostringstream first, second;
            model_dump_pass(options, "aliasing", first);
            model_dump_pass(options, "liveness", second);
            const ModelCompileOptions copy = options;
            (void)std::move(m).compile(copy);
            DumpParts parts;
            return first.str().empty() && split_dump(second.str(), "liveness", parts);
        }
    } dump_options;

    /// Print the count and the declarations of open lists
    class OpenListDeclarations : public Test::Base {
    public:
        OpenListDeclarations() : Test::Base("Model::Print::OpenListDeclarations") {}
        bool
        run() override {
            Gecode::Model m;
            (void)m.open_int_list(IntSet(0, 2), 3);
            (void)m.open_int_list(IntSet({1, 4}), [](Space&, OpenIntVarList, int) {}, 2);
            const std::string text = printed(m);
            const bool ok = text.starts_with("model: 2 int, ") && text.contains(" 2 open-int-list, 0 operations\n") &&
                            text.contains("\n  list0 in {0..2} max 3\n") &&
                            text.contains("\n  list1 in {1 4} max 2 transition\n");
            if (!ok)
                olog << ind(2) << text;
            return ok;
        }
    } open_list_declarations;

    /// Return the domain 0..1 for every position
    static IntSet
    unit_position_domain(int) {
        return IntSet(0, 1);
    }

    /// Return a Boolean variable for every position
    static BoolVar
    bool_position(Space& home, int) {
        return BoolVar(home, 0, 1);
    }

    /// Labels of the open-list constructor forms, postings and outputs
    class OpenListLabels : public Test::Base {
    public:
        OpenListLabels() : Test::Base("Model::Print::OpenListLabels") {}
        bool
        run() override {
            Gecode::Model m;
            const OpenIntRefList x = m.open_int_list(IntSet(0, 2), 3);
            (void)m.open_int_list(4);
            (void)m.open_int_list(OpenIntVarList::Domain(&unit_position_domain), 2);
            (void)m.open_int_list([](Space& home, int) { return IntVar(home, 0, 1); }, 2);
            const OpenBoolRefList b = m.open_bool_list(3);
            (void)m.open_bool_list(OpenBoolVarList::Factory(&bool_position), [](Space&, OpenBoolVarList, int) {}, 2);
            const IntRef y = m.int_var(0, 2);
            rel(m, x, IRT_LQ);
            precede(m, x, 0, 1);
            precede(m, x, IntArgs({0, 1, 2}), IPL_DOM);
            sequence(m, x, IntSet(1, 2), 2, 0, 1);
            sliding_sum(m, x, 2, 1, 3);
            min(m, x, y);
            max(m, x, y);
            branch(m, x);
            extensional(m, b, DFA(0, {{0, 0, 0}, {0, 1, 0}}, {0}));
            branch(m, b, BOOL_VAR_NONE(), BOOL_VAL_MAX());
            output(m, b);
            const std::string text = printed(m);
            const bool ok = text.contains(" 4 open-int-list, 2 open-bool-list, ") &&
                            text.contains("\n  list1 in {-2147483646..2147483646} max 4\n") &&
                            text.contains("\n  list2 domain-function max 2\n") &&
                            text.contains("\n  list3 factory max 2\n") && text.contains("\n  list4 bool max 3\n") &&
                            text.contains("\n  list5 bool factory max 2 transition\n") &&
                            text.contains("list0 rel <=") && text.contains("list0 precede values=[0 1]") &&
                            text.contains("list0 precede values=[0 1 2] ipl=dom") &&
                            text.contains("list0 sequence values={1..2} q=2 l=0 u=1") &&
                            text.contains("list0 sliding-sum q=2 l=1 u=3") && text.contains("list0 min result=i") &&
                            text.contains("list0 max result=i") && text.contains("list0 branch") &&
                            text.contains("list4 extensional states=") && text.contains("list4 branch") &&
                            text.contains("val=max") && text.contains("open-bool-list list4");
            if (!ok)
                olog << ind(2) << text;
            return ok;
        }
    } open_list_labels;

} // namespace Test::ModelPrint

// STATISTICS: test-model-print
