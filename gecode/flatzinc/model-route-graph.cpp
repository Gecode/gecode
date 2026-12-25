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

#include <utility>

namespace Gecode::FlatZinc {

    using namespace ModelRouteDetail;

    namespace {

        /// The integer literal array \a node of a path or Steiner predicate
        IntArgs
        graph_literals(AST::Node* node, const std::string& predicate) {
            return int_literals(node, 0, predicate + ": literal integer array expected");
        }

        /// The endpoints \a node of a path or Steiner predicate on \a n nodes
        IntArgs
        graph_endpoints(AST::Node* node, int n, const std::string& predicate) {
            IntArgs endpoints = graph_literals(node, predicate);
            for (int endpoint : endpoints)
                if (endpoint < 1 || endpoint > n)
                    throw AST::TypeError(predicate + ": endpoint outside 1..N");
            return endpoints;
        }

        /// The root or path end \a node of \a predicate on \a n nodes. A literal
        /// outside them makes the constraint false, so it becomes a variable,
        /// which graph legalization relates to the node numbers.
        Model::IntExpr
        graph_endpoint(Model& model, const std::vector<IntRef>& ints, AST::Node* node, std::size_t n,
                       const std::string& predicate) {
            if (node->is_int() && (node->get_int() < 1 || std::cmp_greater(node->get_int(), n)))
                return model.int_var(0, 0);
            return int_expression(ints, node, predicate);
        }

        /// The node and edge counts of the graph predicate \a c
        void
        graph_counts(const ConExpr& c, int& n, int& e) {
            n = c[0]->get_int();
            e = c[1]->get_int();
            if (n < 1 || n > Int::Limits::max)
                throw AST::TypeError(c.id + ": N must be in Gecode integer limits");
            if (e < 0 || e > Int::Limits::max)
                throw AST::TypeError(c.id + ": E must be in Gecode integer limits");
        }

    } // namespace

    ModelRoute::PredicateRows
    ModelRoute::graph_predicate_rows() {
        static const PredicateRow rows[] = {
            prefixed("network_flow", {3, 3}, &ModelRoute::post_network_flow<false>),
            prefixed("network_flow_cost", {5, 5}, &ModelRoute::post_network_flow<true>),
            exact("gecode_circuit", {2, 2}, &ModelRoute::post_circuit<false>),
            exact("gecode_reachable", {5, 5}, &ModelRoute::post_graph_reachability<false, false>),
            exact("gecode_dreachable", {5, 5}, &ModelRoute::post_graph_reachability<false, true>),
            exact("gecode_connected", {4, 4}, &ModelRoute::post_graph_reachability<true, false>),
            exact("gecode_dconnected", {4, 4}, &ModelRoute::post_graph_reachability<true, true>),
            exact("gecode_tree", {7, 7}, &ModelRoute::post_graph_tree<false, false>),
            exact("gecode_dtree", {7, 7}, &ModelRoute::post_graph_tree<false, true>),
            exact("gecode_wst", {7, 7}, &ModelRoute::post_graph_tree<true, false>),
            exact("gecode_dwst", {8, 8}, &ModelRoute::post_graph_tree<true, true>),
            exact("gecode_path", {8, 8}, &ModelRoute::post_graph_path<false, false>),
            exact("gecode_dpath", {8, 8}, &ModelRoute::post_graph_path<false, true>),
            exact("gecode_bounded_path", {10, 10}, &ModelRoute::post_graph_path<true, false>),
            exact("gecode_bounded_dpath", {10, 10}, &ModelRoute::post_graph_path<true, true>),
            exact("gecode_steiner", {8, 8}, &ModelRoute::post_graph_steiner<false>),
            exact("gecode_dsteiner", {9, 9}, &ModelRoute::post_graph_steiner<true>),
            exact("gecode_subcircuit", {2, 2}, &ModelRoute::post_circuit<true>),
            exact("gecode_circuit_cost_array", {4, 4}, &ModelRoute::post_circuit_cost_array),
            exact("gecode_circuit_cost", {3, 3}, &ModelRoute::post_circuit_cost),
        };
        return {rows, sizeof(rows) / sizeof(rows[0])};
    }

    template <bool cost>
    void
    ModelRoute::post_network_flow(const ConExpr& c, IntPropLevel ipl) {
        const std::string literal_message = "literal integer array expected in " + c.id;
        IntArgs arcs = int_literals(c[0], 0, literal_message);
        IntArgs balances = int_literals(c[1], 0, literal_message);
        AST::Node* flow_argument = c[cost ? 3 : 2];
        if (!flow_argument->is_array())
            throw AST::TypeError("integer variable array expected in " + c.id);
        std::vector<IntRef> flows = int_array(model, ints, flow_argument, c.id);
        if ((arcs.size() & 1) || arcs.size() / 2 != static_cast<int>(flows.size()))
            throw Int::ArgumentSizeMismatch(c.id.c_str());
        IntArgs from(static_cast<int>(flows.size())), to(static_cast<int>(flows.size()));
        for (int i = 0; i < from.size(); i++) {
            from[i] = arcs[2 * i];
            to[i] = arcs[2 * i + 1];
        }
        if (cost) {
            IntArgs weights = int_literals(c[2], 0, literal_message);
            network_flow_cost(model, from, to, balances, weights, flows, int_variable(model, ints, c[4], c.id), ipl);
        } else {
            network_flow(model, from, to, balances, flows, ipl);
        }
    }

    template <bool connected, bool directed>
    void
    ModelRoute::post_graph_reachability(const ConExpr& c, IntPropLevel ipl) {
        const std::string literal_message = "literal endpoint array expected in reachability";
        IntArgs from = int_literals(c[0], 0, literal_message);
        IntArgs to = int_literals(c[1], 0, literal_message);
        auto nodes = bool_array(model, bools, c[connected ? 2 : 3], c.id);
        auto edges = bool_array(model, bools, c[connected ? 3 : 4], c.id);
        // FlatZinc numbers the nodes from one.
        if (connected)
            gecode_connected(model, from, to, nodes, edges, 1, directed, ipl);
        else
            gecode_reachable(model, from, to, graph_endpoint(model, ints, c[2], nodes.size(), c.id), nodes, edges, 1,
                             directed, ipl);
    }

    template <bool weighted, bool directed>
    void
    ModelRoute::post_graph_tree(const ConExpr& c, IntPropLevel ipl) {
        int raw_n, raw_e;
        graph_counts(c, raw_n, raw_e);
        const unsigned n = static_cast<unsigned>(raw_n), e = static_cast<unsigned>(raw_e);
        const std::string literal_message = "literal integer array expected in tree";
        IntArgs from = int_literals(c[2], 0, literal_message);
        IntArgs to = int_literals(c[3], 0, literal_message);
        if (from.size() != static_cast<int>(e) || to.size() != static_cast<int>(e))
            throw AST::TypeError("tree E does not match endpoints");
        // FlatZinc numbers the nodes from one.
        if (!weighted) {
            auto nodes = bool_array(model, bools, c[5], c.id);
            auto edges = bool_array(model, bools, c[6], c.id);
            if (nodes.size() != n)
                throw AST::TypeError("tree N does not match nodes");
            gecode_tree(model, from, to, graph_endpoint(model, ints, c[4], n, c.id), nodes, edges, 1, directed, ipl);
        } else {
            IntArgs weights = int_literals(c[4], 0, literal_message);
            if (weights.size() != static_cast<int>(e))
                throw AST::TypeError("tree E does not match weights");
            auto edges = bool_array(model, bools, c[directed ? 6 : 5], c.id);
            const Model::IntExpr cost = int_expression(ints, c[directed ? 7 : 6], c.id);
            if (directed)
                gecode_dwst(model, n, from, to, weights, graph_endpoint(model, ints, c[5], n, c.id), edges, cost, 1,
                            ipl);
            else
                gecode_wst(model, n, from, to, weights, edges, cost, 1, ipl);
        }
    }

    template <bool bounded, bool directed>
    void
    ModelRoute::post_graph_path(const ConExpr& c, IntPropLevel ipl) {
        int raw_n, raw_e;
        graph_counts(c, raw_n, raw_e);
        const unsigned n = static_cast<unsigned>(raw_n), e = static_cast<unsigned>(raw_e);
        IntArgs from = graph_endpoints(c[2], raw_n, c.id);
        IntArgs to = graph_endpoints(c[3], raw_n, c.id);
        if (from.size() != static_cast<int>(e) || to.size() != static_cast<int>(e))
            throw AST::TypeError(c.id + ": E does not match endpoint arrays");
        // FlatZinc numbers the nodes from one.
        const unsigned source_index = bounded ? 5U : 4U, sink_index = source_index + 1, node_index = source_index + 2,
                       edge_index = source_index + 3;
        const Model::IntExpr source = graph_endpoint(model, ints, c[source_index], n, c.id);
        const Model::IntExpr sink = graph_endpoint(model, ints, c[sink_index], n, c.id);
        auto nodes = bool_array(model, bools, c[node_index], c.id);
        auto edges = bool_array(model, bools, c[edge_index], c.id);
        if (nodes.size() != n || edges.size() != e)
            throw AST::TypeError(c.id + ": N/E do not match selector arrays");
        if (!bounded) {
            gecode_path(model, from, to, source, sink, nodes, edges, 1, directed, ipl);
        } else {
            IntArgs weights = graph_literals(c[4], c.id);
            if (weights.size() != static_cast<int>(e))
                throw AST::TypeError(c.id + ": E does not match weight array");
            gecode_bounded_path(model, from, to, weights, source, sink, nodes, edges, int_expression(ints, c[9], c.id),
                                1, directed, ipl);
        }
    }

    template <bool directed>
    void
    ModelRoute::post_graph_steiner(const ConExpr& c, IntPropLevel ipl) {
        int raw_n, raw_e;
        graph_counts(c, raw_n, raw_e);
        const unsigned n = static_cast<unsigned>(raw_n), e = static_cast<unsigned>(raw_e);
        IntArgs from = graph_endpoints(c[2], raw_n, c.id);
        IntArgs to = graph_endpoints(c[3], raw_n, c.id);
        if (from.size() != static_cast<int>(e) || to.size() != static_cast<int>(e))
            throw AST::TypeError(c.id + ": E does not match endpoint arrays");
        // FlatZinc numbers the nodes from one.
        IntArgs weights = graph_literals(c[4], c.id);
        if (weights.size() != static_cast<int>(e))
            throw AST::TypeError(c.id + ": E does not match weight array");
        const unsigned root_index = 5, node_index = directed ? 6U : 5U, edge_index = node_index + 1,
                       cost_index = edge_index + 1;
        auto nodes = bool_array(model, bools, c[node_index], c.id);
        auto edges = bool_array(model, bools, c[edge_index], c.id);
        if (nodes.size() != n || edges.size() != e)
            throw AST::TypeError(c.id + ": N/E do not match selector arrays");
        const Model::IntExpr cost = int_expression(ints, c[cost_index], c.id);
        if (directed)
            gecode_dsteiner(model, from, to, weights, graph_endpoint(model, ints, c[root_index], n, c.id), nodes, edges,
                            cost, 1, ipl);
        else
            gecode_steiner(model, from, to, weights, nodes, edges, cost, 1, ipl);
    }

    template <bool sub>
    void
    ModelRoute::post_circuit(const ConExpr& c, IntPropLevel ipl) {
        if (!c[0]->is_int())
            throw AST::TypeError("integer offset expected in " + c.id);
        const int offset = c[0]->get_int();
        auto successors = int_array(model, ints, c[1], c.id, "integer variable array");
        if (sub)
            subcircuit(model, offset, successors, ipl);
        else
            circuit(model, offset, successors, ipl);
    }

    void
    ModelRoute::post_circuit_cost(const ConExpr& c, IntPropLevel ipl) {
        IntArgs costs = int_literals(c[0], 0, "literal integer array expected in " + c.id);
        auto successors = int_array(model, ints, c[1], c.id, "integer variable array");
        const std::size_t n = successors.size();
        if (static_cast<std::size_t>(costs.size()) != n * n)
            throw Int::ArgumentSizeMismatch(c.id.c_str());
        circuit(model, costs, 0, successors, int_variable(model, ints, c[2], c.id), ipl);
    }

    void
    ModelRoute::post_circuit_cost_array(const ConExpr& c, IntPropLevel ipl) {
        IntArgs costs = int_literals(c[0], 0, "literal integer array expected in " + c.id);
        auto successors = int_array(model, ints, c[1], c.id, "integer variable array");
        const std::size_t n = successors.size();
        if (static_cast<std::size_t>(costs.size()) != n * n)
            throw Int::ArgumentSizeMismatch(c.id.c_str());
        auto edge_costs = int_array(model, ints, c[2], c.id, "integer variable array");
        if (edge_costs.size() != n)
            throw Int::ArgumentSizeMismatch(c.id.c_str());
        circuit(model, costs, 0, successors, edge_costs, int_variable(model, ints, c[3], c.id), ipl);
    }

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
