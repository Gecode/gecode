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
#include <gecode/model/legalize-emitter.hpp>
#include <gecode/model/legalize-internal.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <span>
#include <utility>

namespace Gecode::ModelDetail {

    namespace {
        /**
         * Throw ModelInvalidArgument unless the \a role variable \a x of a
         * \a family graph over \a n nodes can take a node index. Only offset
         * zero is checked: at another offset, graph_node_index creates the node
         * index over the nodes.
         */
        void
        check_graph_terminal(const Store& s, const char* family, std::uint32_t x, int offset, std::uint32_t n,
                             const char* role) {
            if (offset != 0)
                return;
            const IntDomain& domain = s.int_domains[x];
            if (domain.max < 0 || std::cmp_greater_equal(domain.min, n))
                throw ModelInvalidArgument(std::string("Model::compile: ") + family + ": variable " + role +
                                           " domain outside node range");
        }
        /**
         * Return a new auxiliary integer variable over \a min to \a max in
         * \a generated. Graph decompositions read their auxiliaries only through
         * the constraints they post and through the dependencies of FlatZinc
         * auxiliary completion, which lowering resolves before compaction, so
         * none is retained.
         */
        IntRef
        graph_int_var(Model& generated, int min, int max) {
            const char* where = "graph legalization";
            Int::Limits::check(min, where);
            Int::Limits::check(max, where);
            if (min > max)
                throw Int::VariableEmptyDomain(where);
            Store& s = *Access::store(generated);
            return int_ref(s, append_auxiliary(s.int_domains, s.int_retained, IntDomain{min, max}));
        }
        /// Return a new auxiliary Boolean variable over \a min to \a max in
        /// \a generated, unretained as for graph_int_var.
        BoolRef
        graph_bool_var(Model& generated, unsigned char min = 0, unsigned char max = 1) {
            assert(min <= max && max <= 1);
            Store& s = *Access::store(generated);
            return bool_ref(s, append_auxiliary(s.bool_domains, s.bool_retained, BoolDomain{min, max}));
        }
        /**
         * Return the node index of the variable terminal \a x of a graph over
         * \a n nodes counted from \a offset in \a generated: \a x itself at
         * offset zero, otherwise a new variable over the nodes that equals
         * x - offset.
         */
        IntRef
        graph_node_index(Model& generated, std::uint32_t x, int offset, std::uint32_t n, IntPropLevel p) {
            const IntRef variable = int_ref(*Access::store(generated), x);
            if (offset == 0)
                return variable;
            const IntRef index = graph_int_var(generated, 0, static_cast<int>(n) - 1);
            linear(generated, IntArgs({1, -1}), Model::IntExprArgs{variable, index}, IRT_EQ, offset, p);
            return index;
        }
        /// Return the \a kind root \a root of a graph over \a n nodes counted
        /// from \a offset in \a generated.
        IntRef
        graph_root(Model& generated, GraphTerminalKind kind, std::uint32_t root, int offset, std::uint32_t n,
                   IntPropLevel p) {
            switch (kind) {
            case GraphTerminalKind::Literal:
                return graph_int_var(generated, static_cast<int>(root), static_cast<int>(root));
            case GraphTerminalKind::Free:
                return graph_int_var(generated, 0, static_cast<int>(n) - 1);
            case GraphTerminalKind::Variable:
                break;
            }
            return graph_node_index(generated, root, offset, n, p);
        }
        /// Return the root of graph record \a r in \a generated.
        IntRef
        graph_root(Model& generated, const GraphRecord& r, IntPropLevel p) {
            return graph_root(generated, r.root_kind, r.root, r.offset, r.node_count, p);
        }

        /// Return the Boolean \a i of \a generated.
        BoolRef
        graph_bool(Model& generated, std::uint32_t i) {
            return bool_ref(*Access::store(generated), i);
        }
        /// Return the posting arguments of the Booleans \a x.
        Model::BoolExprArgs
        bool_args(const Pool<BoolRef>& x) {
            return Model::BoolExprArgs(x.begin(), x.end());
        }
        /// Return the posting arguments of the integers \a x.
        Model::IntExprArgs
        int_args(const Pool<IntRef>& x) {
            return Model::IntExprArgs(x.begin(), x.end());
        }
        /// Return the node Booleans of a record over \a count nodes from \a first in \a generated.
        Pool<BoolRef>
        graph_nodes(Model& generated, const GraphModule& graphs, std::uint32_t first, std::uint32_t count) {
            Pool<BoolRef> nodes;
            nodes.reserve(count);
            for (std::uint32_t i = 0; i < count; i++)
                nodes.push_back(graph_bool(generated, graphs.nodes[first + i]));
            return nodes;
        }

        /// The edges of a weighted graph record in a generated model.
        struct WeightedEdges {
            Pool<GraphEdge> edges;
            /// The Boolean that selects each edge.
            Pool<BoolRef> selectors;
            IntArgs weights;
        };
        /// Return the \a count weighted edges from \a first in \a generated.
        WeightedEdges
        weighted_edges(Model& generated, const GraphModule& graphs, std::uint32_t first, std::uint32_t count) {
            WeightedEdges result;
            result.edges.reserve(count);
            result.selectors.reserve(count);
            result.weights = IntArgs(static_cast<int>(count));
            for (std::uint32_t i = 0; i < count; i++) {
                const WeightedGraphEdge e = graphs.weighted_edges[first + i];
                result.edges.push_back({e.from, e.to, e.selector});
                result.selectors.push_back(graph_bool(generated, e.selector));
                result.weights[static_cast<int>(i)] = e.weight;
            }
            return result;
        }

        /// The arcs into each node: positions into an arc list, grouped by target in arc order.
        class IncomingArcs {
        public:
            /// Group the \a arcs over \a n nodes.
            IncomingArcs(std::span<const GraphEdge> arcs, std::uint32_t n) : _first(n + 1U, 0), _arcs(arcs.size()) {
                for (const GraphEdge& arc : arcs)
                    ++_first[arc.to + 1U];
                for (std::uint32_t node = 0; node < n; node++)
                    _first[node + 1U] += _first[node];
                Pool<std::uint32_t> next(_first.begin(), _first.end() - 1);
                for (std::uint32_t j = 0; j < arcs.size(); j++)
                    _arcs[next[arcs[j].to]++] = j;
            }
            /// Return the positions of the arcs into \a node.
            std::span<const std::uint32_t>
            into(std::uint32_t node) const {
                return {_arcs.data() + _first[node], _first[node + 1U] - _first[node]};
            }

        private:
            Pool<std::uint32_t> _first, _arcs;
        };

        /// The arcs of a graph oriented for an arborescence and the Boolean that selects each.
        struct OrientedArcs {
            Pool<GraphEdge> arcs;
            Pool<BoolRef> selectors;
        };
        /**
         * Return \a edges as arcs in \a generated: each edge itself when
         * \a directed, otherwise arcs f and r both ways with edge = f v r.
         * A selected edge selects both of its \a nodes.
         */
        OrientedArcs
        orient_arcs(Model& generated, std::span<const GraphEdge> edges, const Pool<BoolRef>& nodes, bool directed,
                    IntPropLevel p) {
            OrientedArcs oriented;
            oriented.arcs.reserve(directed ? edges.size() : 2 * edges.size());
            oriented.selectors.reserve(directed ? edges.size() : 2 * edges.size());
            for (const GraphEdge& e : edges) {
                const BoolRef original = graph_bool(generated, e.selector);
                if (directed) {
                    oriented.arcs.push_back(e);
                    oriented.selectors.push_back(original);
                } else {
                    auto f = graph_bool_var(generated), r = graph_bool_var(generated);
                    rel(generated, BOT_OR, Model::BoolExprArgs{f, r}, original, p);
                    oriented.arcs.push_back({e.from, e.to, static_cast<std::uint32_t>(f.id())});
                    oriented.arcs.push_back({e.to, e.from, static_cast<std::uint32_t>(r.id())});
                    oriented.selectors.push_back(f);
                    oriented.selectors.push_back(r);
                }
                rel(generated, original, IRT_LQ, nodes[e.from], p);
                rel(generated, original, IRT_LQ, nodes[e.to], p);
            }
            return oriented;
        }

        /// Post an arborescence from \a root over the \a arcs, selected by \a selectors, of \a n \a nodes.
        void
        post_arborescence(Model& generated, unsigned n, std::span<const GraphEdge> arcs, const Pool<BoolRef>& selectors,
                          const Pool<BoolRef>& nodes, IntRef root, IntPropLevel p) {
            dom(generated, root, IntSet(0, static_cast<int>(n) - 1), p);
            Pool<IntRef> parent, dist;
            parent.reserve(n);
            dist.reserve(n);
            for (unsigned i = 0; i < n; i++) {
                parent.push_back(graph_int_var(generated, 0, static_cast<int>(n)));
                dist.push_back(graph_int_var(generated, 0, static_cast<int>(n) - 1));
            }
            auto root_node = graph_bool_var(generated);
            element(generated, bool_args(nodes), root, root_node, p);
            rel(generated, root_node, IRT_EQ, 1, p);
            auto root_parent = graph_int_var(generated, 0, static_cast<int>(n));
            element(generated, int_args(parent), root, root_parent, p);
            linear(generated, IntArgs({1}), Model::IntExprArgs{root_parent}, IRT_EQ, 0, p);
            auto root_dist = graph_int_var(generated, 0, static_cast<int>(n) - 1);
            element(generated, int_args(dist), root, root_dist, p);
            linear(generated, IntArgs({1}), Model::IntExprArgs{root_dist}, IRT_EQ, 0, p);
            auto zero = graph_int_var(generated, 0, 0);
            Model::IntExprArgs pd;
            pd << zero << int_args(dist);
            for (std::size_t j = 0; j < arcs.size(); j++) {
                const auto& e = arcs[j];
                auto parent_match = graph_bool_var(generated);
                linear(generated, IntArgs({1}), Model::IntExprArgs{parent[e.to]}, IRT_EQ, static_cast<int>(e.from) + 1,
                       eqv(parent_match), p);
                rel(generated, selectors[j], IRT_LQ, parent_match, p);
            }
            const IncomingArcs incoming(arcs, n);
            for (unsigned i = 0; i < n; i++) {
                auto isroot = graph_bool_var(generated), notroot = graph_bool_var(generated),
                     need = graph_bool_var(generated), has = graph_bool_var(generated),
                     absent = graph_bool_var(generated);
                linear(generated, IntArgs({1}), Model::IntExprArgs{root}, IRT_EQ, static_cast<int>(i), eqv(isroot), p);
                rel(generated, isroot, IRT_NQ, notroot, p);
                rel(generated, nodes[i], IRT_NQ, absent, p);
                rel(generated, BOT_AND, Model::BoolExprArgs{nodes[i], notroot}, need, p);
                linear(generated, IntArgs({1}), Model::IntExprArgs{parent[i]}, IRT_GR, 0, eqv(has), p);
                rel(generated, has, IRT_EQ, need, p);
                linear(generated, IntArgs({1}), Model::IntExprArgs{parent[i]}, IRT_EQ, 0, imp(absent), p);
                linear(generated, IntArgs({1}), Model::IntExprArgs{dist[i]}, IRT_EQ, 0, imp(absent), p);
                auto pdis = graph_int_var(generated, 0, static_cast<int>(n) - 1);
                element(generated, pd, parent[i], pdis, p);
                linear(generated, IntArgs({1, -1}), Model::IntExprArgs{dist[i], pdis}, IRT_EQ, 1, imp(has), p);
                const std::span<const std::uint32_t> into = incoming.into(i);
                if (into.empty()) {
                    rel(generated, has, IRT_EQ, 0, p);
                } else {
                    Model::BoolExprArgs in_selectors;
                    for (std::uint32_t j : into)
                        in_selectors << selectors[j];
                    auto any = graph_bool_var(generated);
                    rel(generated, BOT_OR, in_selectors, any, p);
                    rel(generated, has, IRT_EQ, any, p);
                }
            }
            Model::BoolExprArgs all = bool_args(selectors);
            all << bool_args(nodes);
            IntArgs coeff(all.size());
            for (int i = 0; std::cmp_less(i, selectors.size()); i++)
                coeff[i] = 1;
            for (int i = static_cast<int>(selectors.size()); i < coeff.size(); i++)
                coeff[i] = -1;
            linear(generated, coeff, all, IRT_EQ, -1, p);
        }

        /// Post sum(\a weights * \a edges) = \a cost, or = \a literal_cost when \a cost_literal.
        void
        post_weighted_cost(Model& generated, const IntArgs& weights, const Pool<BoolRef>& edges, std::uint32_t cost,
                           int literal_cost, bool cost_literal, IntPropLevel p) {
            if (cost_literal) {
                linear(generated, weights, bool_args(edges), IRT_EQ, literal_cost, p);
                return;
            }
            linear(generated, weights, bool_args(edges), IRT_EQ,
                   Model::IntExpr(int_ref(*Access::store(generated), cost)), p);
        }

        /// Return the nodes of a spanning tree over \a r, all selected.
        Pool<BoolRef>
        tree_nodes(Model& generated, const GraphModule&, const WeightedTreeRecord& r) {
            Pool<BoolRef> nodes;
            nodes.reserve(r.node_count);
            for (unsigned i = 0; i < r.node_count; i++)
                nodes.push_back(graph_bool_var(generated, 1, 1));
            return nodes;
        }
        /// Return the selectable nodes of the Steiner tree \a r.
        Pool<BoolRef>
        tree_nodes(Model& generated, const GraphModule& graphs, const SteinerRecord& r) {
            return graph_nodes(generated, graphs, r.node_first, r.node_count);
        }

        /**
         * Post the weighted spanning tree or Steiner tree \a r of \a family:
         * one arborescence from its root, free when undirected, and its cost.
         */
        template <class Record>
        void
        post_weighted_tree(Model& generated, const GraphModule& graphs, const Record& r, const char* family) {
            if (r.directed && !r.root_literal)
                check_graph_terminal(*Access::store(generated), family, r.root, r.offset, r.node_count, "root");
            const WeightedEdges edges = weighted_edges(generated, graphs, r.edge_first, r.edge_count);
            const Pool<BoolRef> nodes = tree_nodes(generated, graphs, r);
            const IntPropLevel p = static_cast<IntPropLevel>(r.ipl);
            const GraphTerminalKind kind = !r.directed      ? GraphTerminalKind::Free
                                           : r.root_literal ? GraphTerminalKind::Literal
                                                            : GraphTerminalKind::Variable;
            const IntRef root = graph_root(generated, kind, r.root, r.offset, r.node_count, p);
            const OrientedArcs oriented = orient_arcs(generated, edges.edges, nodes, r.directed, p);
            post_arborescence(generated, r.node_count, oriented.arcs, oriented.selectors, nodes, root, p);
            post_weighted_cost(generated, edges.weights, edges.selectors, r.cost, r.literal_cost, r.cost_literal, p);
        }

        /// The operations [first, last) of the live operation stream.
        struct OperationRange {
            std::size_t first;
            std::size_t last;
        };
        /// The operations each graph record's decomposition appended, indexed like the record pools.
        struct Decompositions {
            Pool<OperationRange> trees, weighted_trees, paths, steiners, reachability;
        };
        /// Return the decomposition that replaces \a operation, or null for an operation over no graph record.
        const OperationRange*
        decomposition_of(const Decompositions& decompositions, const Operation& operation) noexcept {
            switch (operation.kind) {
            case OperationKind::Tree:
                return &decompositions.trees[operation.index];
            case OperationKind::WeightedTree:
                return &decompositions.weighted_trees[operation.index];
            case OperationKind::Path:
                return &decompositions.paths[operation.index];
            case OperationKind::Steiner:
                return &decompositions.steiners[operation.index];
            case OperationKind::Reachability:
                return &decompositions.reachability[operation.index];
            default:
                return nullptr;
            }
        }
        /**
         * Rebuild the operation stream of \a s from its first \a original
         * operations, with each graph operation replaced by its decomposition
         * marked as graph-generated, and install it.
         */
        void
        rebuild_operations(Store& s, std::size_t original, const Decompositions& decompositions) {
            std::size_t graph_operations = 0;
            for (std::size_t i = 0; i < original; i++)
                if (decomposition_of(decompositions, s.operations[i]) != nullptr)
                    graph_operations++;
            LegalizeEmitter out(s);
            out.reserve_operations(s.operations.size() - graph_operations);
            for (std::size_t i = 0; i < original; i++) {
                const Operation operation = s.operations[i];
                const OperationRange* decomposition = decomposition_of(decompositions, operation);
                if (decomposition == nullptr) {
                    out.keep(operation);
                    continue;
                }
                for (std::size_t j = decomposition->first; j < decomposition->last; j++) {
                    Operation generated = s.operations[j];
                    mark_graph_generated(generated);
                    out.keep(generated);
                }
            }
            out.commit();
        }

        /**
         * Record the auxiliaries of \a s from \a integers and \a booleans on
         * as its graph witnesses. A search that leaves them unassigned has not
         * proved the graph constraints.
         */
        void
        record_graph_witnesses(Store& s, std::size_t integers, std::size_t booleans) {
            if (integers == s.int_domains.size() && booleans == s.bool_domains.size())
                return;
            // Legalization must not alter custom state shared with an authored model.
            if (!s.custom)
                s.custom = std::make_shared<CustomStore>();
            else if (s.custom.use_count() != 1)
                s.custom = std::make_shared<CustomStore>(*s.custom);
            CustomStore& custom = *s.custom;
            const std::size_t limit = std::numeric_limits<std::uint32_t>::max();
            if (s.int_domains.size() - integers > limit - custom.int_dependencies.size() ||
                s.bool_domains.size() - booleans > limit - custom.bool_dependencies.size())
                throw ModelLimitExceeded("Model::compile: graph completion is too wide");
            custom.graph_witnesses = {static_cast<std::uint32_t>(custom.int_dependencies.size()),
                                      static_cast<std::uint32_t>(custom.bool_dependencies.size()),
                                      static_cast<std::uint32_t>(s.int_domains.size() - integers),
                                      static_cast<std::uint32_t>(s.bool_domains.size() - booleans)};
            for (std::size_t i = integers; i < s.int_domains.size(); i++)
                custom.int_dependencies.push_back(static_cast<std::uint32_t>(i));
            for (std::size_t i = booleans; i < s.bool_domains.size(); i++)
                custom.bool_dependencies.push_back(static_cast<std::uint32_t>(i));
        }
    } // namespace

    /*
     * Graph records become flat constraints over their node and edge
     * Booleans, posted in place of the graph operation:
     * - An undirected edge b becomes arcs f and r with b = f v r; each
     *   selected edge selects both of its nodes.
     * - An arborescence from root over the arcs has parent[i] in 0..n, where
     *   j + 1 names parent j, and distance dist[i]. The root is selected
     *   with parent and distance 0; a selected arc j -> i forces
     *   parent[i] = j + 1; a node has a parent exactly when it is selected
     *   and not the root, and exactly when an incoming arc is selected, and
     *   then dist[i] = dist[parent[i] - 1] + 1; an unselected node has parent
     *   and distance 0; and the selected arcs number the selected nodes
     *   minus one.
     * - Trees and Steiner trees post one arborescence from their root, a
     *   spanning tree with all nodes selected, and a path one from its
     *   source over the arcs and one from its sink over the reversed arcs.
     *   A weight adds sum(weight*edge) = cost.
     * - Reachability uses the same parent and distance scheme without the
     *   arc count: each selected node other than the root has a parent, a
     *   selected node joined to it by a selected edge, at distance one less.
     */
    void
    ModelLegalizer::graphs(std::unique_ptr<Store>& owned) {
        // Posting only appends, so the original operations stay in front of
        // the decompositions until the stream is rebuilt.
        const std::size_t original = owned->operations.size();
        const std::size_t integers = owned->int_domains.size(), booleans = owned->bool_domains.size();
        const GraphModule& graphs = *owned->graphs;
        Decompositions decompositions;
        decompositions.trees.reserve(graphs.trees.size());
        decompositions.weighted_trees.reserve(graphs.weighted_trees.size());
        decompositions.paths.reserve(graphs.paths.size());
        decompositions.steiners.reserve(graphs.steiners.size());
        decompositions.reachability.reserve(graphs.reachability.size());
        if (graphs.has_graph_records()) {
            Model generated = Access::make<Model>(std::move(owned));
            for (std::size_t ri = 0; ri < graphs.trees.size(); ri++) {
                const GraphRecord r = graphs.trees[ri];
                const std::size_t first = Access::store(generated)->operations.size();
                const char* family = r.directed ? "dtree" : "tree";
                if (r.root_kind == GraphTerminalKind::Variable)
                    check_graph_terminal(*Access::store(generated), family, r.root, r.offset, r.node_count, "root");
                const std::span<const GraphEdge> edges(graphs.edges.data() + r.edge_first, r.edge_count);
                const Pool<BoolRef> nodes = graph_nodes(generated, graphs, r.node_first, r.node_count);
                const IntPropLevel p = static_cast<IntPropLevel>(r.ipl);
                const OrientedArcs oriented = orient_arcs(generated, edges, nodes, r.directed, p);
                post_arborescence(generated, r.node_count, oriented.arcs, oriented.selectors, nodes,
                                  graph_root(generated, r, p), p);
                decompositions.trees.push_back({first, Access::store(generated)->operations.size()});
            }
            for (std::size_t ri = 0; ri < graphs.weighted_trees.size(); ri++) {
                const WeightedTreeRecord& r = graphs.weighted_trees[ri];
                const std::size_t first = Access::store(generated)->operations.size();
                post_weighted_tree(generated, graphs, r,
                                   r.directed ? "d_weighted_spanning_tree" : "weighted_spanning_tree");
                decompositions.weighted_trees.push_back({first, Access::store(generated)->operations.size()});
            }
            for (std::size_t ri = 0; ri < graphs.paths.size(); ri++) {
                const PathRecord r = graphs.paths[ri];
                const std::size_t first = Access::store(generated)->operations.size();
                const char* family =
                    r.weighted ? (r.directed ? "bounded_dpath" : "bounded_path") : (r.directed ? "dpath" : "path");
                if (!r.source_literal)
                    check_graph_terminal(*Access::store(generated), family, r.source, r.offset, r.node_count, "source");
                if (!r.sink_literal)
                    check_graph_terminal(*Access::store(generated), family, r.sink, r.offset, r.node_count, "sink");
                const WeightedEdges weighted =
                    r.weighted ? weighted_edges(generated, graphs, r.edge_first, r.edge_count) : WeightedEdges{};
                const std::span<const GraphEdge> edges =
                    r.weighted ? std::span<const GraphEdge>(weighted.edges)
                               : std::span<const GraphEdge>(graphs.edges.data() + r.edge_first, r.edge_count);
                const Pool<BoolRef> nodes = graph_nodes(generated, graphs, r.node_first, r.node_count);
                const IntPropLevel p = static_cast<IntPropLevel>(r.ipl);
                auto source = r.source_literal ? graph_int_var(generated, r.source, r.source)
                                               : graph_node_index(generated, r.source, r.offset, r.node_count, p);
                auto sink = r.sink_literal ? graph_int_var(generated, r.sink, r.sink)
                                           : graph_node_index(generated, r.sink, r.offset, r.node_count, p);
                const OrientedArcs oriented = orient_arcs(generated, edges, nodes, r.directed, p);
                post_arborescence(generated, r.node_count, oriented.arcs, oriented.selectors, nodes, source, p);
                Pool<GraphEdge> reverse = oriented.arcs;
                for (auto& e : reverse)
                    std::swap(e.from, e.to);
                post_arborescence(generated, r.node_count, reverse, oriented.selectors, nodes, sink, p);
                if (r.weighted)
                    post_weighted_cost(generated, weighted.weights, weighted.selectors, r.cost, r.literal_cost,
                                       r.cost_literal, p);
                decompositions.paths.push_back({first, Access::store(generated)->operations.size()});
            }
            for (std::size_t ri = 0; ri < graphs.steiners.size(); ri++) {
                const SteinerRecord& r = graphs.steiners[ri];
                const std::size_t first = Access::store(generated)->operations.size();
                post_weighted_tree(generated, graphs, r, r.directed ? "dsteiner" : "steiner");
                decompositions.steiners.push_back({first, Access::store(generated)->operations.size()});
            }
            for (std::size_t ri = 0; ri < graphs.reachability.size(); ri++) {
                const std::size_t first = Access::store(generated)->operations.size();
                const GraphRecord r = graphs.reachability[ri];
                const int n = static_cast<int>(r.node_count);
                const IntPropLevel p = static_cast<IntPropLevel>(r.ipl);
                if (r.root_kind == GraphTerminalKind::Variable)
                    check_graph_terminal(*Access::store(generated), r.directed ? "dreachable" : "reachable", r.root,
                                         r.offset, r.node_count, "root");
                const Pool<BoolRef> selected = graph_nodes(generated, graphs, r.node_first, r.node_count);
                IntRef root = graph_root(generated, r, p);
                if (r.root_kind == GraphTerminalKind::Literal)
                    dom(generated, root, IntSet(0, n - 1), p);
                Pool<IntRef> parent, distance;
                parent.reserve(r.node_count);
                distance.reserve(r.node_count);
                for (int i = 0; i < n; i++) {
                    parent.push_back(graph_int_var(generated, 0, n));
                    distance.push_back(graph_int_var(generated, 0, n - 1));
                }
                BoolRef root_selected = graph_bool_var(generated);
                element(generated, bool_args(selected), root, root_selected, p);
                rel(generated, root_selected, IRT_EQ, 1, p);
                IntRef root_distance = graph_int_var(generated, 0, n - 1);
                element(generated, int_args(distance), root, root_distance, p);
                rel(generated, root_distance == 0, p);
                // An undirected edge is an arc each way.
                Pool<GraphEdge> arcs;
                arcs.reserve(r.directed ? r.edge_count : 2 * r.edge_count);
                for (std::uint32_t j = 0; j < r.edge_count; j++) {
                    const GraphEdge e = graphs.edges[r.edge_first + j];
                    auto edge = graph_bool(generated, e.selector);
                    arcs.push_back(e);
                    if (!r.directed)
                        arcs.push_back({e.to, e.from, e.selector});
                    rel(generated, edge, IRT_LQ, selected[e.from], p);
                    rel(generated, edge, IRT_LQ, selected[e.to], p);
                }
                // Parallel arcs into a node become neighbours, as grouping keeps the order.
                std::ranges::stable_sort(arcs, {}, &GraphEdge::from);
                const IncomingArcs incoming(arcs, r.node_count);
                auto zero = graph_int_var(generated, 0, 0);
                auto no = graph_bool_var(generated, 0, 0);
                Model::IntExprArgs padded_distance;
                padded_distance << zero << int_args(distance);
                Model::BoolExprArgs padded_nodes;
                padded_nodes << no << bool_args(selected);
                for (int i = 0; i < n; i++) {
                    auto is_root = graph_bool_var(generated), not_root = graph_bool_var(generated),
                         needs_parent = graph_bool_var(generated), has_parent = graph_bool_var(generated);
                    linear(generated, IntArgs({1}), Model::IntExprArgs{distance[i]}, IRT_NQ, 0, rimp(selected[i]), p);
                    linear(generated, IntArgs({1}), Model::IntExprArgs{root}, IRT_EQ, i, eqv(is_root), p);
                    rel(generated, is_root, IRT_NQ, not_root, p);
                    rel(generated, BOT_AND, Model::BoolExprArgs{selected[i], not_root}, needs_parent, p);
                    linear(generated, IntArgs({1}), Model::IntExprArgs{parent[i]}, IRT_GR, 0, imp(needs_parent), p);
                    linear(generated, IntArgs({1}), Model::IntExprArgs{parent[i]}, IRT_GR, 0, eqv(has_parent), p);
                    rel(generated, has_parent, IRT_LQ, selected[i], p);
                    element(generated, padded_nodes, parent[i], has_parent, p);
                    auto parent_distance = graph_int_var(generated, 0, n - 1);
                    element(generated, padded_distance, parent[i], parent_distance, p);
                    linear(generated, IntArgs({1, -1}), Model::IntExprArgs{distance[i], parent_distance}, IRT_EQ, 1,
                           imp(has_parent), p);
                    // The parent is the source of a selected incoming arc.
                    const std::span<const std::uint32_t> into = incoming.into(static_cast<std::uint32_t>(i));
                    IntArgs parents({0});
                    for (std::size_t k = 0; k < into.size();) {
                        const std::uint32_t from = arcs[into[k]].from;
                        Model::BoolExprArgs selectors;
                        for (; k < into.size() && arcs[into[k]].from == from; k++)
                            selectors << graph_bool(generated, arcs[into[k]].selector);
                        auto source = graph_bool_var(generated);
                        linear(generated, IntArgs({1}), Model::IntExprArgs{parent[i]}, IRT_EQ,
                               static_cast<int>(from) + 1, eqv(source), p);
                        clause(generated, BOT_OR, selectors, Model::BoolExprArgs{source}, 1, p);
                        parents << static_cast<int>(from) + 1;
                    }
                    dom(generated, parent[i], IntSet(parents), p);
                }
                decompositions.reachability.push_back({first, Access::store(generated)->operations.size()});
            }
            owned = std::move(Access::store(generated));
            record_graph_witnesses(*owned, integers, booleans);
        }
        rebuild_operations(*owned, original, decompositions);
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
