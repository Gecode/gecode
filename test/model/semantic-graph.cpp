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

#include "test/model/semantic.hh"

#include <gecode/model/flatzinc.hh>

#include <algorithm>
#include <numeric>
#include <utility>

namespace Test::Model::Semantic { namespace {

    using namespace Gecode;

    /// Return the number of ones in \a values
    int
    ones(const std::vector<int>& values) {
        return static_cast<int>(std::ranges::count(values, 1));
    }

    /**
     * Whether the successors \a x, numbered from \a offset, form one circuit
     * through the nodes that do not point to themselves, or no circuit
     */
    bool
    is_subcircuit(const std::vector<int>& x, int offset) {
        const int n = static_cast<int>(x.size());
        std::vector<int> successor(x.size());
        for (int i = 0; i < n; i++) {
            successor[i] = x[i] - offset;
            if (successor[i] < 0 || successor[i] >= n)
                return false;
        }
        std::vector<int> sorted = successor;
        std::ranges::sort(sorted);
        if (std::ranges::adjacent_find(sorted) != sorted.end())
            return false;
        int active = 0, first = -1;
        for (int i = 0; i < n; i++)
            if (successor[i] != i) {
                active++;
                first = first < 0 ? i : first;
            }
        if (active == 0)
            return true;
        int length = 1;
        for (int node = successor[first]; node != first; node = successor[node])
            length++;
        return length == active;
    }

    /// Whether \a x forms a subcircuit whose active nodes are those of \a present
    bool
    is_optional_circuit(const std::vector<int>& x, const std::vector<int>& present, int offset) {
        for (int i = 0; std::cmp_less(i, x.size()); i++)
            if ((x[i] != i + offset) != (present[i] == 1))
                return false;
        return is_subcircuit(x, offset);
    }

    /// The circuit costs: costs[i*3 + j] for an arc from i to j
    const IntArgs circuit_costs{0, 1, 0, 0, 0, 1, 1, 0, 0};

    void
    create_circuits() {
        // x0..x3 successors
        (void)new NativeTest(
            "Int::Circuit", "circuit(Model&,const Model::IntExprArgs&,IntPropLevel)", {4, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) { circuit(m, v.int_args(0, 4), p.ipl); },
            [](Space& home, const NativeVariables& v, const Posting& p) { circuit(home, v.int_args(0, 4), p.ipl); });
        // x0..x2 successors numbered from 1
        (void)new NativeTest(
            "Int::Circuit::Offset", "circuit(Model&,int,const Model::IntExprArgs&,IntPropLevel)", {3, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) { circuit(m, 1, v.int_args(0, 3), p.ipl); },
            [](Space& home, const NativeVariables& v, const Posting& p) { circuit(home, 1, v.int_args(0, 3), p.ipl); });
        // x0..x2 successors, x3 total cost
        (void)new NativeTest(
            "Int::Circuit::Cost",
            "circuit(Model&,const IntArgs&,const Model::IntExprArgs&,Model::IntExpr,IntPropLevel)", {4, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                circuit(m, circuit_costs, v.int_args(0, 3), v.ints[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                circuit(home, circuit_costs, v.int_args(0, 3), v.ints[3], p.ipl);
            });
        // x0..x2 successors numbered from 1, x3 total cost
        (void)new NativeTest(
            "Int::Circuit::Cost::Offset",
            "circuit(Model&,const IntArgs&,int,const Model::IntExprArgs&,Model::IntExpr,IntPropLevel)", {4, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                circuit(m, circuit_costs, 1, v.int_args(0, 3), v.ints[3], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                circuit(home, circuit_costs, 1, v.int_args(0, 3), v.ints[3], p.ipl);
            });
        // x0..x2 successors, x3..x5 arc costs, x6 total cost
        (void)new NativeTest(
            "Int::Circuit::ArcCosts",
            "circuit(Model&,const IntArgs&,const Model::IntExprArgs&,const Model::IntExprArgs&,Model::IntExpr,"
            "IntPropLevel)",
            {7, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                circuit(m, circuit_costs, v.int_args(0, 3), v.int_args(3, 3), v.ints[6], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                circuit(home, circuit_costs, v.int_args(0, 3), v.int_args(3, 3), v.ints[6], p.ipl);
            });
        // As above, successors numbered from 1
        (void)new NativeTest(
            "Int::Circuit::ArcCosts::Offset",
            "circuit(Model&,const IntArgs&,int,const Model::IntExprArgs&,const Model::IntExprArgs&,Model::IntExpr,"
            "IntPropLevel)",
            {7, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                circuit(m, circuit_costs, 1, v.int_args(0, 3), v.int_args(3, 3), v.ints[6], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                circuit(home, circuit_costs, 1, v.int_args(0, 3), v.int_args(3, 3), v.ints[6], p.ipl);
            });
    }

    void
    create_paths() {
        // x0..x2 successors, x3 start, x4 end
        (void)new NativeTest(
            "Int::Path",
            "path(Model&,const Model::IntExprArgs&,const Model::IntExpr&,const Model::IntExpr&,IntPropLevel)",
            {5, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                path(m, v.int_args(0, 3), v.ints[3], v.ints[4], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                path(home, v.int_args(0, 3), v.ints[3], v.ints[4], p.ipl);
            });
        // As above, nodes numbered from 1
        (void)new NativeTest(
            "Int::Path::Offset",
            "path(Model&,int,const Model::IntExprArgs&,const Model::IntExpr&,const Model::IntExpr&,IntPropLevel)",
            {5, 0, 4, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                path(m, 1, v.int_args(0, 3), v.ints[3], v.ints[4], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                path(home, 1, v.int_args(0, 3), v.ints[3], v.ints[4], p.ipl);
            });
        // x0..x2 successors, x3 start, x4 end, x5 total cost
        (void)new NativeTest(
            "Int::Path::Cost",
            "path(Model&,const IntArgs&,const Model::IntExprArgs&,const Model::IntExpr&,const Model::IntExpr&,"
            "Model::IntExpr,IntPropLevel)",
            {6, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                path(m, circuit_costs, v.int_args(0, 3), v.ints[3], v.ints[4], v.ints[5], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                path(home, circuit_costs, v.int_args(0, 3), v.ints[3], v.ints[4], v.ints[5], p.ipl);
            });
        // As above, nodes numbered from 1
        (void)new NativeTest(
            "Int::Path::Cost::Offset",
            "path(Model&,const IntArgs&,int,const Model::IntExprArgs&,const Model::IntExpr&,const Model::IntExpr&,"
            "Model::IntExpr,IntPropLevel)",
            {6, 0, 4, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                path(m, circuit_costs, 1, v.int_args(0, 3), v.ints[3], v.ints[4], v.ints[5], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                path(home, circuit_costs, 1, v.int_args(0, 3), v.ints[3], v.ints[4], v.ints[5], p.ipl);
            });
        // x0..x2 successors, x3 start, x4 end, x5..x7 arc costs, x8 total cost
        (void)new NativeTest(
            "Int::Path::ArcCosts",
            "path(Model&,const IntArgs&,const Model::IntExprArgs&,const Model::IntExpr&,const Model::IntExpr&,"
            "const Model::IntExprArgs&,Model::IntExpr,IntPropLevel)",
            {9, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                path(m, circuit_costs, v.int_args(0, 3), v.ints[3], v.ints[4], v.int_args(5, 3), v.ints[8], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                path(home, circuit_costs, v.int_args(0, 3), v.ints[3], v.ints[4], v.int_args(5, 3), v.ints[8], p.ipl);
            });
        // As above, nodes numbered from 1
        (void)new NativeTest(
            "Int::Path::ArcCosts::Offset",
            "path(Model&,const IntArgs&,int,const Model::IntExprArgs&,const Model::IntExpr&,const Model::IntExpr&,"
            "const Model::IntExprArgs&,Model::IntExpr,IntPropLevel)",
            {9, 0, 4, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                path(m, circuit_costs, 1, v.int_args(0, 3), v.ints[3], v.ints[4], v.int_args(5, 3), v.ints[8], p.ipl);
            },
            [](Space& home, const NativeVariables& v, const Posting& p) {
                path(home, circuit_costs, 1, v.int_args(0, 3), v.ints[3], v.ints[4], v.int_args(5, 3), v.ints[8],
                     p.ipl);
            });
    }

    void
    create_subcircuits() {
        // x0..x3 successors
        (void)new PredicateTest(
            "Int::Subcircuit", "subcircuit(Model&,const Model::IntExprArgs&,IntPropLevel)", {4, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) { subcircuit(m, v.int_args(0, 4), p.ipl); },
            [](const Assignment& a) { return is_subcircuit(a.ints, 0); });
        // x0..x2 successors numbered from 1
        (void)new PredicateTest(
            "Int::Subcircuit::Offset", "subcircuit(Model&,int,const Model::IntExprArgs&,IntPropLevel)", {3, 0, 3, 0},
            [](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                subcircuit(m, 1, v.int_args(0, 3), p.ipl);
            },
            [](const Assignment& a) { return is_subcircuit(a.ints, 1); });
        for (bool sub : {false, true}) {
            const std::string name = sub ? "Int::Subcircuit::Optional" : "Int::Circuit::Optional";
            const std::string function = sub ? "subcircuit" : "circuit";
            // x0..x3 successors, b0..b3 presences
            (void)new PredicateTest(
                name, function + "(Model&,const Model::OptionalIntExprArgs&,IntPropLevel)", {4, 0, 3, 4},
                [sub](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (sub)
                        subcircuit(m, v.optional_int_args(0, 0, 4), p.ipl);
                    else
                        circuit(m, v.optional_int_args(0, 0, 4), p.ipl);
                },
                [](const Assignment& a) { return is_optional_circuit(a.ints, a.bools, 0); });
            // x0..x2 successors numbered from 1, b0..b2 presences
            (void)new PredicateTest(
                name + "::Offset", function + "(Model&,int,const Model::OptionalIntExprArgs&,IntPropLevel)",
                {3, 0, 3, 3},
                [sub](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (sub)
                        subcircuit(m, 1, v.optional_int_args(0, 0, 3), p.ipl);
                    else
                        circuit(m, 1, v.optional_int_args(0, 0, 3), p.ipl);
                },
                [](const Assignment& a) { return is_optional_circuit(a.ints, a.bools, 1); });
        }
    }

    /// A graph over nodes 0 to nodes-1 with edges from[i] to to[i]
    struct Graph {
        int nodes;
        std::vector<int> from, to;
        /// Whether an edge joins its nodes in both directions
        bool undirected;

        int
        edges() const {
            return static_cast<int>(from.size());
        }
    };

    /// The directed test graph: arcs 0->1, 1->2, 0->2 and 2->1
    const Graph digraph{3, {0, 1, 0, 2}, {1, 2, 2, 1}, false};
    /**
     * The undirected test graph: the triangle 0-1, 1-2, 0-2 and the edge 2-3,
     * so that a selection with one edge fewer than nodes can be disconnected
     */
    const Graph undirected_graph{4, {0, 1, 0, 2}, {1, 2, 2, 3}, true};

    /// The selected nodes and edges of a graph
    struct Selection {
        std::vector<int> nodes, edges;
    };

    /// Return the selection of \a g in \a a: the nodes from b0, then the edges
    Selection
    selection(const Graph& g, const Assignment& a) {
        return {slice(a.bools, 0, g.nodes), slice(a.bools, g.nodes, g.edges())};
    }

    /// Whether \a node is a node of \a g that \a s selects
    bool
    is_selected_node(const Graph& g, const Selection& s, int node) {
        return node >= 0 && node < g.nodes && s.nodes[node] == 1;
    }

    /// Whether every selected edge joins selected nodes
    bool
    edges_join_selected_nodes(const Graph& g, const Selection& s) {
        for (int e = 0; e < g.edges(); e++)
            if (s.edges[e] == 1 && (s.nodes[g.from[e]] == 0 || s.nodes[g.to[e]] == 0))
                return false;
        return true;
    }

    /**
     * Whether \a root is selected, every selected edge joins selected nodes,
     * and the selected edges reach every selected node from \a root
     */
    bool
    reaches_selected(const Graph& g, const Selection& s, int root) {
        if (!is_selected_node(g, s, root) || !edges_join_selected_nodes(g, s))
            return false;
        std::vector<int> reached(g.nodes, 0);
        std::vector<int> pending{root};
        reached[root] = 1;
        while (!pending.empty()) {
            const int node = pending.back();
            pending.pop_back();
            for (int e = 0; e < g.edges(); e++) {
                if (s.edges[e] == 0)
                    continue;
                int next = -1;
                if (g.from[e] == node)
                    next = g.to[e];
                else if (g.undirected && g.to[e] == node)
                    next = g.from[e];
                if (next >= 0 && reached[next] == 0) {
                    reached[next] = 1;
                    pending.push_back(next);
                }
            }
        }
        return reached == s.nodes;
    }

    /// Whether the selection is a tree, directed away from \a root
    bool
    is_tree(const Graph& g, const Selection& s, int root) {
        return reaches_selected(g, s, root) && ones(s.edges) == ones(s.nodes) - 1;
    }

    /// Return the number of selected edges into (\a in) or out of \a node
    int
    degree(const Graph& g, const Selection& s, int node, bool in) {
        int d = 0;
        for (int e = 0; e < g.edges(); e++)
            if (s.edges[e] == 1 && (in ? g.to[e] : g.from[e]) == node)
                d++;
        return d;
    }

    /// Whether the selection is a path from \a source to \a sink
    bool
    is_path(const Graph& g, const Selection& s, int source, int sink) {
        if (!is_tree(g, s, source) || !is_selected_node(g, s, sink))
            return false;
        for (int node = 0; node < g.nodes; node++) {
            const int in = degree(g, s, node, true), out = degree(g, s, node, false);
            if (g.undirected ? in + out > ((node == source || node == sink) ? 1 : 2) : in > 1 || out > 1)
                return false;
        }
        if (g.undirected)
            return (source == sink) == (ones(s.nodes) == 1);
        return degree(g, s, source, true) == 0 && degree(g, s, sink, false) == 0;
    }

    /// Return the weight of the selected edges
    int
    weight(const std::vector<int>& weights, const Selection& s) {
        return std::inner_product(weights.begin(), weights.end(), s.edges.begin(), 0);
    }

    /// Return \a g as Gecode arguments: the from and to arrays
    std::pair<IntArgs, IntArgs>
    endpoints(const Graph& g) {
        return {IntArgs(g.from), IntArgs(g.to)};
    }

    void
    create_reachability() {
        for (const Graph* g : {&digraph, &undirected_graph}) {
            const bool directed = !g->undirected;
            const std::string prefix = directed ? "Int::Graph::Directed::" : "Int::Graph::Undirected::";
            const auto [from, to] = endpoints(*g);
            const int n = g->nodes, e = g->edges();
            // x0 root over [0,n], one more than the nodes; b0.. nodes, then edges
            (void)new PredicateTest(
                prefix + "Reachable",
                std::string(directed ? "dreachable" : "reachable") +
                    "(Model&,const IntArgs&,const IntArgs&,const Model::IntExpr&,const Model::BoolExprArgs&,"
                    "const Model::BoolExprArgs&,IntPropLevel)",
                {1, 0, n, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (directed)
                        dreachable(m, from, to, v.ints[0], v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                    else
                        reachable(m, from, to, v.ints[0], v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                },
                [g](const Assignment& a) { return reaches_selected(*g, selection(*g, a), a.ints[0]); },
                default_level());
            (void)new PredicateTest(
                prefix + "Tree",
                std::string(directed ? "dtree" : "tree") +
                    "(Model&,const IntArgs&,const IntArgs&,const Model::IntExpr&,const Model::BoolExprArgs&,"
                    "const Model::BoolExprArgs&,IntPropLevel)",
                {1, 0, n, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (directed)
                        dtree(m, from, to, v.ints[0], v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                    else
                        tree(m, from, to, v.ints[0], v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                },
                [g](const Assignment& a) { return is_tree(*g, selection(*g, a), a.ints[0]); }, default_level());
            // x0 source, x1 sink
            (void)new PredicateTest(
                prefix + "Path",
                std::string(directed ? "dpath" : "graph_path") +
                    "(Model&,const IntArgs&,const IntArgs&,const Model::IntExpr&,const Model::IntExpr&,"
                    "const Model::BoolExprArgs&,const Model::BoolExprArgs&,IntPropLevel)",
                {2, 0, n, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (directed)
                        dpath(m, from, to, v.ints[0], v.ints[1], v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                    else
                        graph_path(m, from, to, v.ints[0], v.ints[1], v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                },
                [g](const Assignment& a) { return is_path(*g, selection(*g, a), a.ints[0], a.ints[1]); },
                default_level());
            // Constant root 0, and constant ends 0 and 2
            (void)new PredicateTest(
                prefix + "Reachable::ConstantRoot",
                std::string(directed ? "dreachable" : "reachable") +
                    "(Model&,const IntArgs&,const IntArgs&,const Model::IntExpr&,const Model::BoolExprArgs&,"
                    "const Model::BoolExprArgs&,IntPropLevel)",
                {0, 0, 0, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (directed)
                        dreachable(m, from, to, 0, v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                    else
                        reachable(m, from, to, 0, v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                },
                [g](const Assignment& a) { return reaches_selected(*g, selection(*g, a), 0); }, default_level());
            (void)new PredicateTest(
                prefix + "Tree::ConstantRoot",
                std::string(directed ? "dtree" : "tree") +
                    "(Model&,const IntArgs&,const IntArgs&,const Model::IntExpr&,const Model::BoolExprArgs&,"
                    "const Model::BoolExprArgs&,IntPropLevel)",
                {0, 0, 0, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (directed)
                        dtree(m, from, to, 0, v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                    else
                        tree(m, from, to, 0, v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                },
                [g](const Assignment& a) { return is_tree(*g, selection(*g, a), 0); }, default_level());
            (void)new PredicateTest(
                prefix + "Path::ConstantEnds",
                std::string(directed ? "dpath" : "graph_path") +
                    "(Model&,const IntArgs&,const IntArgs&,const Model::IntExpr&,const Model::IntExpr&,"
                    "const Model::BoolExprArgs&,const Model::BoolExprArgs&,IntPropLevel)",
                {0, 0, 0, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (directed)
                        dpath(m, from, to, 0, 2, v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                    else
                        graph_path(m, from, to, 0, 2, v.bool_args(0, n), v.bool_args(n, e), p.ipl);
                },
                [g](const Assignment& a) { return is_path(*g, selection(*g, a), 0, 2); }, default_level());
        }
    }

    void
    create_weighted_graphs() {
        for (const Graph* g : {&digraph, &undirected_graph}) {
            const bool directed = !g->undirected;
            const std::string prefix = directed ? "Int::Graph::Directed::" : "Int::Graph::Undirected::";
            const auto [from, to] = endpoints(*g);
            const int n = g->nodes, e = g->edges();
            const std::vector<int> weights = directed ? std::vector<int>{1, 1, 2, 1} : std::vector<int>{1, 2, 1, 1};
            const IntArgs w(weights);
            // x0 source, x1 sink, x2 cost; b0.. nodes, then edges
            (void)new PredicateTest(
                prefix + "BoundedPath",
                std::string(directed ? "bounded_dpath" : "bounded_path") +
                    "(Model&,const IntArgs&,const IntArgs&,const IntArgs&,const Model::IntExpr&,"
                    "const Model::IntExpr&,const Model::BoolExprArgs&,const Model::BoolExprArgs&,"
                    "const Model::IntExpr&,IntPropLevel)",
                {3, 0, n, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (directed)
                        bounded_dpath(m, from, to, w, v.ints[0], v.ints[1], v.bool_args(0, n), v.bool_args(n, e),
                                      v.ints[2], p.ipl);
                    else
                        bounded_path(m, from, to, w, v.ints[0], v.ints[1], v.bool_args(0, n), v.bool_args(n, e),
                                     v.ints[2], p.ipl);
                },
                [g, weights](const Assignment& a) {
                    const Selection s = selection(*g, a);
                    return is_path(*g, s, a.ints[0], a.ints[1]) && weight(weights, s) == a.ints[2];
                },
                default_level());
            // Directed: x0 root, x1 cost; undirected: x0 cost
            (void)new PredicateTest(
                prefix + "Steiner",
                directed ? "dsteiner(Model&,const IntArgs&,const IntArgs&,const IntArgs&,const Model::IntExpr&,"
                           "const Model::BoolExprArgs&,const Model::BoolExprArgs&,const Model::IntExpr&,IntPropLevel)"
                         : "steiner(Model&,const IntArgs&,const IntArgs&,const IntArgs&,const Model::BoolExprArgs&,"
                           "const Model::BoolExprArgs&,const Model::IntExpr&,IntPropLevel)",
                {directed ? 2 : 1, 0, n, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (directed)
                        dsteiner(m, from, to, w, v.ints[0], v.bool_args(0, n), v.bool_args(n, e), v.ints[1], p.ipl);
                    else
                        steiner(m, from, to, w, v.bool_args(0, n), v.bool_args(n, e), v.ints[0], p.ipl);
                },
                [g, weights, directed](const Assignment& a) {
                    const Selection s = selection(*g, a);
                    const int cost = a.ints[directed ? 1 : 0];
                    if (weight(weights, s) != cost)
                        return false;
                    if (directed)
                        return is_tree(*g, s, a.ints[0]);
                    for (int root = 0; root < g->nodes; root++)
                        if (is_tree(*g, s, root))
                            return true;
                    return false;
                },
                default_level());
            // Directed: x0 root, x1 weight; undirected: x0 weight; b0.. edges
            (void)new PredicateTest(
                prefix + "SpanningTree",
                directed ? "d_weighted_spanning_tree(Model&,unsigned,const IntArgs&,const IntArgs&,const IntArgs&,"
                           "const Model::IntExpr&,const Model::BoolExprArgs&,const Model::IntExpr&,IntPropLevel)"
                         : "weighted_spanning_tree(Model&,unsigned,const IntArgs&,const IntArgs&,const IntArgs&,"
                           "const Model::BoolExprArgs&,const Model::IntExpr&,IntPropLevel)",
                {directed ? 2 : 1, 0, n, e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    if (directed)
                        d_weighted_spanning_tree(m, n, from, to, w, v.ints[0], v.bool_args(0, e), v.ints[1], p.ipl);
                    else
                        weighted_spanning_tree(m, n, from, to, w, v.bool_args(0, e), v.ints[0], p.ipl);
                },
                [g, weights, directed](const Assignment& a) {
                    const Selection s{std::vector<int>(g->nodes, 1), a.bools};
                    const int cost = a.ints[directed ? 1 : 0];
                    return is_tree(*g, s, directed ? a.ints[0] : 0) && weight(weights, s) == cost;
                },
                default_level());
        }
    }

    /// Whether \a flow on arcs \a from -> \a to, nodes numbered from 1, meets \a balances
    bool
    balances_flow(const std::vector<int>& from, const std::vector<int>& to, const std::vector<int>& balances,
                  const std::vector<int>& flow) {
        std::vector<int> net(balances.size(), 0);
        for (std::size_t a = 0; a < flow.size(); a++) {
            net[static_cast<std::size_t>(from[a] - 1)] += flow[a];
            net[static_cast<std::size_t>(to[a] - 1)] -= flow[a];
        }
        return net == balances;
    }

    void
    create_flows() {
        const std::vector<int> from{1, 2, 1}, to{2, 3, 3}, balances{2, 0, -2};
        // x0..x2 arc flows
        (void)new PredicateTest(
            "Int::NetworkFlow",
            "network_flow(Model&,const IntArgs&,const IntArgs&,const IntArgs&,const Model::IntExprArgs&,IntPropLevel)",
            {3, -1, 3, 0},
            [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                network_flow(m, IntArgs(from), IntArgs(to), IntArgs(balances), v.int_args(0, 3), p.ipl);
            },
            [=](const Assignment& a) { return balances_flow(from, to, balances, a.ints); }, default_level());
        // x0..x2 arc flows, x3 cost
        (void)new PredicateTest(
            "Int::NetworkFlow::Cost",
            "network_flow_cost(Model&,const IntArgs&,const IntArgs&,const IntArgs&,const IntArgs&,"
            "const Model::IntExprArgs&,const Model::IntExpr&,IntPropLevel)",
            {4, -1, 3, 0},
            [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                network_flow_cost(m, IntArgs(from), IntArgs(to), IntArgs(balances), IntArgs{1, 2, 1}, v.int_args(0, 3),
                                  v.ints[3], p.ipl);
            },
            [=](const Assignment& a) {
                const std::vector<int> flow = slice(a.ints, 0, 3);
                return balances_flow(from, to, balances, flow) && flow[0] + 2 * flow[1] + flow[2] == a.ints[3];
            },
            default_level());
    }

    /// The node offset of the FlatZinc graph adapters
    constexpr int graph_offset = 1;

    /// Return \a g as Gecode arguments with nodes numbered from graph_offset
    std::pair<IntArgs, IntArgs>
    offset_endpoints(const Graph& g) {
        IntArgs from(g.edges()), to(g.edges());
        for (int e = 0; e < g.edges(); e++) {
            from[e] = g.from[static_cast<std::size_t>(e)] + graph_offset;
            to[e] = g.to[static_cast<std::size_t>(e)] + graph_offset;
        }
        return {from, to};
    }

    /// Whether some selected root reaches every selected node and edge
    bool
    is_connected(const Graph& g, const Selection& s) {
        for (int root = 0; root < g.nodes; root++)
            if (reaches_selected(g, s, root))
                return true;
        return false;
    }

    /**
     * The FlatZinc graph adapters number the nodes from graph_offset, so a
     * terminal x over [0,n] names node x - 1, and 0 names no node
     */
    void
    create_offset_graphs() {
        for (const Graph* g : {&digraph, &undirected_graph}) {
            const bool directed = !g->undirected;
            const std::string prefix =
                directed ? "Int::Graph::FlatZinc::Directed::" : "Int::Graph::FlatZinc::Undirected::";
            const auto [from, to] = offset_endpoints(*g);
            const int n = g->nodes, e = g->edges();
            const std::vector<int> weights = directed ? std::vector<int>{1, 1, 2, 1} : std::vector<int>{1, 2, 1, 1};
            const IntArgs w(weights);
            const int k = graph_offset;
            (void)new PredicateTest(
                prefix + "Reachable",
                "gecode_reachable(Model&,const IntArgs&,const IntArgs&,const Model::IntExpr&,"
                "const Model::BoolExprArgs&,const Model::BoolExprArgs&,int,bool,IntPropLevel)",
                {1, 0, n, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    gecode_reachable(m, from, to, v.ints[0], v.bool_args(0, n), v.bool_args(n, e), k, directed, p.ipl);
                },
                [g, k](const Assignment& a) { return reaches_selected(*g, selection(*g, a), a.ints[0] - k); },
                default_level());
            (void)new PredicateTest(
                prefix + "Connected",
                "gecode_connected(Model&,const IntArgs&,const IntArgs&,const Model::BoolExprArgs&,"
                "const Model::BoolExprArgs&,int,bool,IntPropLevel)",
                {0, 0, 0, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    gecode_connected(m, from, to, v.bool_args(0, n), v.bool_args(n, e), k, directed, p.ipl);
                },
                [g](const Assignment& a) { return is_connected(*g, selection(*g, a)); }, default_level());
            (void)new PredicateTest(
                prefix + "Tree",
                "gecode_tree(Model&,const IntArgs&,const IntArgs&,const Model::IntExpr&,const Model::BoolExprArgs&,"
                "const Model::BoolExprArgs&,int,bool,IntPropLevel)",
                {1, 0, n, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    gecode_tree(m, from, to, v.ints[0], v.bool_args(0, n), v.bool_args(n, e), k, directed, p.ipl);
                },
                [g, k](const Assignment& a) { return is_tree(*g, selection(*g, a), a.ints[0] - k); }, default_level());
            (void)new PredicateTest(
                prefix + "Path",
                "gecode_path(Model&,const IntArgs&,const IntArgs&,const Model::IntExpr&,const Model::IntExpr&,"
                "const Model::BoolExprArgs&,const Model::BoolExprArgs&,int,bool,IntPropLevel)",
                {2, 0, n, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    gecode_path(m, from, to, v.ints[0], v.ints[1], v.bool_args(0, n), v.bool_args(n, e), k, directed,
                                p.ipl);
                },
                [g, k](const Assignment& a) { return is_path(*g, selection(*g, a), a.ints[0] - k, a.ints[1] - k); },
                default_level());
            // x0 source, x1 sink, x2 cost
            (void)new PredicateTest(
                prefix + "BoundedPath",
                "gecode_bounded_path(Model&,const IntArgs&,const IntArgs&,const IntArgs&,const Model::IntExpr&,"
                "const Model::IntExpr&,const Model::BoolExprArgs&,const Model::BoolExprArgs&,const Model::IntExpr&,"
                "int,bool,IntPropLevel)",
                {3, 0, n, n + e},
                [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                    gecode_bounded_path(m, from, to, w, v.ints[0], v.ints[1], v.bool_args(0, n), v.bool_args(n, e),
                                        v.ints[2], k, directed, p.ipl);
                },
                [g, k, weights](const Assignment& a) {
                    const Selection s = selection(*g, a);
                    return is_path(*g, s, a.ints[0] - k, a.ints[1] - k) && weight(weights, s) == a.ints[2];
                },
                default_level());
            if (directed) {
                // x0 root, x1 cost
                (void)new PredicateTest(
                    prefix + "Steiner",
                    "gecode_dsteiner(Model&,const IntArgs&,const IntArgs&,const IntArgs&,const Model::IntExpr&,"
                    "const Model::BoolExprArgs&,const Model::BoolExprArgs&,const Model::IntExpr&,int,IntPropLevel)",
                    {2, 0, n, n + e},
                    [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        gecode_dsteiner(m, from, to, w, v.ints[0], v.bool_args(0, n), v.bool_args(n, e), v.ints[1], k,
                                        p.ipl);
                    },
                    [g, k, weights](const Assignment& a) {
                        const Selection s = selection(*g, a);
                        return weight(weights, s) == a.ints[1] && is_tree(*g, s, a.ints[0] - k);
                    },
                    default_level());
                // x0 root, x1 weight; b0.. edges
                (void)new PredicateTest(
                    prefix + "SpanningTree",
                    "gecode_dwst(Model&,unsigned,const IntArgs&,const IntArgs&,const IntArgs&,const Model::IntExpr&,"
                    "const Model::BoolExprArgs&,const Model::IntExpr&,int,IntPropLevel)",
                    {2, 0, n, e},
                    [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        gecode_dwst(m, n, from, to, w, v.ints[0], v.bool_args(0, e), v.ints[1], k, p.ipl);
                    },
                    [g, k, weights](const Assignment& a) {
                        const Selection s{std::vector<int>(g->nodes, 1), a.bools};
                        return is_tree(*g, s, a.ints[0] - k) && weight(weights, s) == a.ints[1];
                    },
                    default_level());
            } else {
                // x0 cost
                (void)new PredicateTest(
                    prefix + "Steiner",
                    "gecode_steiner(Model&,const IntArgs&,const IntArgs&,const IntArgs&,const Model::BoolExprArgs&,"
                    "const Model::BoolExprArgs&,const Model::IntExpr&,int,IntPropLevel)",
                    {1, 0, n, n + e},
                    [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        gecode_steiner(m, from, to, w, v.bool_args(0, n), v.bool_args(n, e), v.ints[0], k, p.ipl);
                    },
                    [g, weights](const Assignment& a) {
                        const Selection s = selection(*g, a);
                        if (weight(weights, s) != a.ints[0])
                            return false;
                        for (int root = 0; root < g->nodes; root++)
                            if (is_tree(*g, s, root))
                                return true;
                        return false;
                    },
                    default_level());
                // x0 weight; b0.. edges
                (void)new PredicateTest(
                    prefix + "SpanningTree",
                    "gecode_wst(Model&,unsigned,const IntArgs&,const IntArgs&,const IntArgs&,"
                    "const Model::BoolExprArgs&,const Model::IntExpr&,int,IntPropLevel)",
                    {1, 0, n, e},
                    [=](Gecode::Model& m, const ModelVariables& v, const Posting& p) {
                        gecode_wst(m, n, from, to, w, v.bool_args(0, e), v.ints[0], k, p.ipl);
                    },
                    [g, weights](const Assignment& a) {
                        const Selection s{std::vector<int>(g->nodes, 1), a.bools};
                        return is_tree(*g, s, 0) && weight(weights, s) == a.ints[0];
                    },
                    default_level());
            }
        }
    }

    /// Register the circuit, path, graph and flow semantic tests
    class Create {
    public:
        Create() {
            create_circuits();
            create_paths();
            create_subcircuits();
            create_reachability();
            create_weighted_graphs();
            create_flows();
            create_offset_graphs();
        }
    };

    Create create;

}} // namespace Test::Model::Semantic

// STATISTICS: test-model
