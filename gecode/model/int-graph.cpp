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
#include <gecode/model/flatzinc.hh>
#include <gecode/model/posting-internal.hpp>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace {
        /**
         * Record circuit or path \a kind over successors \a x: \a present
         * holds optional presences, \a edge edge cost variables, and \a ends
         * the start and end of a path. Each may be empty.
         */
        void
        record_circuit(Model& m, ModelDetail::IntGlobalKind kind, std::span<const IntRef> x,
                       std::span<const BoolRef> present, std::span<const IntRef> edge, std::span<const IntRef> ends,
                       const IntArgs& costs, IntRef total, int offset, IntPropLevel p, const char* where) {
            auto& s = ModelDetail::construction_store(Access::store(m), where);
            validate_propagation_level(p, where);
            if (x.empty())
                throw Int::TooFewArguments(where);
            Int::Limits::nonnegative(offset, where);
            // The successor labels, and the end label of a path, are integers.
            Int::Limits::check(static_cast<long long>(offset) + static_cast<long long>(x.size()) -
                                   (ModelDetail::is_path(kind) ? 0 : 1),
                               where);
            for (auto v : x)
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, v.id(), where);
            for (auto v : present)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, v.id(), where);
            for (auto v : edge)
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, v.id(), where);
            for (auto v : ends)
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, v.id(), where);
            if (!present.empty() && present.size() != x.size())
                throw Int::ArgumentSizeMismatch(where);
            if (edge.size() != (ModelDetail::has_edge_costs(kind) ? x.size() : 0))
                throw Int::ArgumentSizeMismatch(where);
            const bool cost = ModelDetail::has_cost_matrix(kind);
            if (static_cast<std::size_t>(costs.size()) != (cost ? x.size() * x.size() : 0))
                throw Int::ArgumentSizeMismatch(where);
            if (cost)
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, total.id(), where);
            for (int c : costs)
                Int::Limits::check(c, where);
            ModelDetail::StoreEdit edit(s, where);
            auto& globals = edit.family(s.globals).int_globals;
            // The successors are followed by the edge variables and the path
            // ends, and the offset by the costs.
            const std::uint32_t variable_first = edit.reserve(globals.variables, x.size() + edge.size() + ends.size());
            append_indexes(globals.variables, x);
            append_indexes(globals.variables, edge);
            append_indexes(globals.variables, ends);
            const std::uint32_t presence_first = edit.reserve(globals.presences, present.size());
            append_indexes(globals.presences, present);
            const std::uint32_t data_first =
                edit.reserve(globals.exceptions, static_cast<std::size_t>(costs.size()) + 1);
            globals.exceptions.push_back(offset);
            for (int c : costs)
                globals.exceptions.push_back(c);
            const std::uint32_t result =
                present.empty() ? (cost ? ModelDetail::handle_index(total.id()) + 1 : 0) : presence_first + 1;
            const std::uint32_t record = edit.reserve(globals.records, 1);
            globals.records.push_back({variable_first,
                                       data_first,
                                       static_cast<std::uint32_t>(x.size()),
                                       static_cast<std::uint32_t>(costs.size() + 1),
                                       result,
                                       kind,
                                       static_cast<unsigned char>(p),
                                       {0, 0}});
            (void)edit.append_operation(ModelDetail::OperationKind::IntGlobal, record);
            edit.commit();
        }
    } // namespace

    void
    circuit(Model& m, int o, const Model::IntExprArgs& x, IntPropLevel p) {
        const char* where = "circuit(Model)";
        record_circuit(m, ModelDetail::IntGlobalKind::Circuit,
                       ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), {}, {}, {}, {}, IntRef(), o, p,
                       where);
    }
    void
    subcircuit(Model& m, int o, const Model::IntExprArgs& x, IntPropLevel p) {
        const char* where = "subcircuit(Model)";
        record_circuit(m, ModelDetail::IntGlobalKind::Subcircuit,
                       ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), {}, {}, {}, {}, IntRef(), o, p,
                       where);
    }
    void
    circuit(Model& m, int o, const Model::OptionalIntExprArgs& x, IntPropLevel p) {
        const char* where = "circuit(Model,optional)";
        const auto split = ModelDetail::parallel_presence(x, where);
        record_circuit(m, ModelDetail::IntGlobalKind::Circuit, ModelDetail::view(split.values),
                       ModelDetail::view(split.presences), {}, {}, {}, IntRef(), o, p, where);
    }
    void
    subcircuit(Model& m, int o, const Model::OptionalIntExprArgs& x, IntPropLevel p) {
        const char* where = "subcircuit(Model,optional)";
        const auto split = ModelDetail::parallel_presence(x, where);
        record_circuit(m, ModelDetail::IntGlobalKind::Subcircuit, ModelDetail::view(split.values),
                       ModelDetail::view(split.presences), {}, {}, {}, IntRef(), o, p, where);
    }

    namespace {
        using ModelDetail::GraphTerminalKind;

        /**
         * A root, source or sink of a graph recorder: an integer variable, a
         * node number, or for a root, any selected node (Free). Node numbers
         * and the edge endpoints are counted from the recorder's offset.
         */
        struct GraphTerminal {
            GraphTerminalKind kind;
            /// The variable identity of a Variable terminal
            std::uint64_t variable;
            /// The node number of a Literal terminal
            int node;
        };

        /// Whether \a node numbers one of \a n nodes counted from \a offset.
        bool
        is_node(int node, int offset, std::size_t n) {
            const std::int64_t index = static_cast<std::int64_t>(node) - offset;
            return index >= 0 && std::cmp_less(index, n);
        }
        /// The zero-based index of \a node counted from \a offset.
        std::uint32_t
        node_index(int node, int offset) {
            return static_cast<std::uint32_t>(static_cast<std::int64_t>(node) - offset);
        }

        /// Throw unless each endpoint in \a from and \a to numbers one of \a n
        /// nodes counted from \a offset.
        void
        validate_endpoints(const IntArgs& from, const IntArgs& to, int offset, std::size_t n, const char* where) {
            for (int i = 0; i < from.size(); i++)
                if (!is_node(from[i], offset, n) || !is_node(to[i], offset, n))
                    throw ModelOutOfRange(std::string(where) + ": endpoint out of range");
        }

        /// Throw unless each of \a weights and the sums of the negative and of
        /// the positive weights are within integer limits.
        void
        validate_weights(const IntArgs& weights, const char* where) {
            std::int64_t lo = 0, hi = 0;
            for (int w : weights) {
                Int::Limits::check(w, where);
                if (w < 0) {
                    if (lo < static_cast<std::int64_t>(Int::Limits::min) - w)
                        throw ModelLimitExceeded(std::string(where) + ": weighted sum out of limits");
                    lo += w;
                } else {
                    if (hi > static_cast<std::int64_t>(Int::Limits::max) - w)
                        throw ModelLimitExceeded(std::string(where) + ": weighted sum out of limits");
                    hi += w;
                }
            }
        }

        /**
         * Validate the \a role terminal of a graph over \a n nodes counted from
         * \a offset, and return its record value: the variable index, the
         * zero-based node index, or zero for a free root.
         */
        std::uint32_t
        terminal_value(const ModelDetail::Store& s, const GraphTerminal& terminal, int offset, std::size_t n,
                       const char* where, const char* role) {
            switch (terminal.kind) {
            case GraphTerminalKind::Variable:
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, terminal.variable, where);
                return ModelDetail::handle_index(terminal.variable);
            case GraphTerminalKind::Literal:
                if (!is_node(terminal.node, offset, n))
                    throw ModelOutOfRange(std::string(where) + ": " + role + " out of range");
                return node_index(terminal.node, offset);
            case GraphTerminalKind::Free:
                return 0;
            }
            GECODE_NEVER;
            return 0;
        }

        /// The graph terminal \a e: an integer variable or a node number.
        GraphTerminal
        graph_terminal(const Model::IntExpr& e, const char* where) {
            const ModelDetail::IntOperand operand = ModelDetail::IntIdentity::operand(e, where);
            if (operand.constant)
                return {GraphTerminalKind::Literal, 0, operand.value};
            return {GraphTerminalKind::Variable, operand.id, 0};
        }
        /// A root that legalization chooses among the selected nodes.
        constexpr GraphTerminal free_root{GraphTerminalKind::Free, 0, 0};

        /// Validate the cost of a weighted graph: a variable or a constant.
        void
        validate_cost(const ModelDetail::Store& s, const ModelDetail::IntOperand& cost, const char* where) {
            if (cost.constant)
                Int::Limits::check(cost.value, where);
            else
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, cost.id, where);
        }

        /// Append the node selectors \a nodes within \a edit and return the first.
        std::uint32_t
        push_nodes(ModelDetail::StoreEdit& edit, ModelDetail::GraphModule& graphs, std::span<const BoolRef> nodes) {
            const std::uint32_t first = edit.reserve(graphs.nodes, nodes.size());
            append_indexes(graphs.nodes, nodes);
            return first;
        }

        /// Append the edges \a from to \a to selected by \a edges, within
        /// \a edit, and return the first.
        std::uint32_t
        push_edges(ModelDetail::StoreEdit& edit, ModelDetail::Pool<ModelDetail::GraphEdge>& pool, const IntArgs& from,
                   const IntArgs& to, std::span<const BoolRef> edges, int offset) {
            const std::uint32_t first = edit.reserve(pool, edges.size());
            for (int i = 0; i < from.size(); i++)
                pool.push_back({node_index(from[i], offset), node_index(to[i], offset),
                                ModelDetail::handle_index(edges[static_cast<std::size_t>(i)].id())});
            return first;
        }
        /// Append the edges as above, each with its weight from \a weights.
        std::uint32_t
        push_edges(ModelDetail::StoreEdit& edit, ModelDetail::Pool<ModelDetail::WeightedGraphEdge>& pool,
                   const IntArgs& from, const IntArgs& to, const IntArgs& weights, std::span<const BoolRef> edges,
                   int offset) {
            const std::uint32_t first = edit.reserve(pool, edges.size());
            for (int i = 0; i < from.size(); i++)
                pool.push_back({node_index(from[i], offset), node_index(to[i], offset), weights[i],
                                ModelDetail::handle_index(edges[static_cast<std::size_t>(i)].id())});
            return first;
        }

        /// Record a Reachability or Tree \a kind over selectable \a nodes.
        void
        record_selectable(Model& m, ModelDetail::OperationKind kind, const IntArgs& from, const IntArgs& to,
                          GraphTerminal root, std::span<const BoolRef> nodes, std::span<const BoolRef> edges,
                          int offset, bool directed, IntPropLevel p) {
            const bool tree = kind == ModelDetail::OperationKind::Tree;
            const char* where = tree ? (directed ? "dtree(Model)" : "tree(Model)")
                                     : (directed ? "dreachable(Model)" : "reachable(Model)");
            auto& s = ModelDetail::construction_store(Access::store(m), where);
            const std::size_t n = nodes.size(), e = edges.size();
            if (!n)
                throw ModelInvalidArgument(std::string(where) + ": empty node array");
            if (n > static_cast<std::size_t>(Int::Limits::max))
                throw ModelLimitExceeded(std::string(where) + ": node count out of limits");
            if (from.size() != static_cast<int>(e) || to.size() != static_cast<int>(e))
                throw Int::ArgumentSizeMismatch(where);
            validate_propagation_level(p, where);
            for (auto q : nodes)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, q.id(), where);
            for (auto q : edges)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, q.id(), where);
            const std::uint32_t root_value = terminal_value(s, root, offset, n, where, "root");
            validate_endpoints(from, to, offset, n, where);
            ModelDetail::StoreEdit edit(s, where);
            auto& graphs = edit.family(s.graphs);
            const std::uint32_t node_first = push_nodes(edit, graphs, nodes);
            const std::uint32_t edge_first = push_edges(edit, graphs.edges, from, to, edges, offset);
            auto& records = tree ? graphs.trees : graphs.reachability;
            const std::uint32_t record = edit.reserve(records, 1);
            records.push_back({node_first, static_cast<std::uint32_t>(n), edge_first, static_cast<std::uint32_t>(e),
                               root_value, offset, static_cast<unsigned char>(directed), root.kind,
                               static_cast<unsigned char>(p), 0});
            (void)edit.append_operation(kind, record);
            edit.commit();
        }

        /// Record a weighted spanning tree; an undirected one has a Free \a root.
        void
        record_weighted_tree(Model& m, unsigned n, const IntArgs& from, const IntArgs& to, const IntArgs& weight,
                             GraphTerminal root, std::span<const BoolRef> edges, const ModelDetail::IntOperand& cost,
                             int offset, bool directed, IntPropLevel p) {
            const char* where = directed ? "d_weighted_spanning_tree(Model)" : "weighted_spanning_tree(Model)";
            auto& s = ModelDetail::construction_store(Access::store(m), where);
            const std::size_t e = edges.size();
            if (!n)
                throw ModelInvalidArgument(std::string(where) + ": empty node set");
            if (n > static_cast<unsigned>(Int::Limits::max))
                throw ModelLimitExceeded(std::string(where) + ": node count out of limits");
            if (from.size() != static_cast<int>(e) || to.size() != static_cast<int>(e) ||
                weight.size() != static_cast<int>(e))
                throw Int::ArgumentSizeMismatch(where);
            validate_propagation_level(p, where);
            for (auto q : edges)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, q.id(), where);
            const std::uint32_t root_value = terminal_value(s, root, offset, n, where, "root");
            validate_cost(s, cost, where);
            validate_endpoints(from, to, offset, n, where);
            validate_weights(weight, where);
            ModelDetail::StoreEdit edit(s, where);
            auto& graphs = edit.family(s.graphs);
            const std::uint32_t edge_first = push_edges(edit, graphs.weighted_edges, from, to, weight, edges, offset);
            const std::uint32_t record = edit.reserve(graphs.weighted_trees, 1);
            graphs.weighted_trees.push_back({n, edge_first, static_cast<std::uint32_t>(e), root_value,
                                             cost.constant ? 0 : ModelDetail::handle_index(cost.id),
                                             cost.constant ? cost.value : 0, offset,
                                             static_cast<unsigned char>(directed),
                                             static_cast<unsigned char>(root.kind != GraphTerminalKind::Variable),
                                             static_cast<unsigned char>(cost.constant), static_cast<unsigned char>(p)});
            (void)edit.append_operation(ModelDetail::OperationKind::WeightedTree, record);
            edit.commit();
        }

        /// Throw unless a graph with \a n nodes and \a e edges fits a record.
        void
        check_graph_size(std::size_t n, std::size_t e, const char* where) {
            if (!n)
                throw ModelInvalidArgument(std::string(where) + ": empty node array");
            if (n > static_cast<std::size_t>(Int::Limits::max) ||
                e > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(std::string(where) + ": graph count out of limits");
        }

        /// Record a path; one without \a weight ignores \a cost.
        void
        record_graph_path(Model& m, const IntArgs& from, const IntArgs& to, const IntArgs* weight, GraphTerminal source,
                          GraphTerminal sink, std::span<const BoolRef> nodes, std::span<const BoolRef> edges,
                          const ModelDetail::IntOperand& cost, int offset, bool directed, IntPropLevel p) {
            const bool weighted = weight != nullptr;
            const char* where = weighted ? (directed ? "bounded_dpath(Model)" : "bounded_path(Model)")
                                         : (directed ? "dpath(Model)" : "graph_path(Model)");
            auto& s = ModelDetail::construction_store(Access::store(m), where);
            const std::size_t n = nodes.size(), e = edges.size();
            check_graph_size(n, e, where);
            if (from.size() != static_cast<int>(e) || to.size() != static_cast<int>(e) ||
                (weighted && weight->size() != static_cast<int>(e)))
                throw Int::ArgumentSizeMismatch(where);
            validate_propagation_level(p, where);
            for (auto q : nodes)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, q.id(), where);
            for (auto q : edges)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, q.id(), where);
            const std::uint32_t source_value = terminal_value(s, source, offset, n, where, "source");
            const std::uint32_t sink_value = terminal_value(s, sink, offset, n, where, "sink");
            const bool cost_literal = !weighted || cost.constant;
            if (weighted)
                validate_cost(s, cost, where);
            validate_endpoints(from, to, offset, n, where);
            if (weighted)
                validate_weights(*weight, where);
            ModelDetail::StoreEdit edit(s, where);
            auto& graphs = edit.family(s.graphs);
            const std::uint32_t node_first = push_nodes(edit, graphs, nodes);
            const std::uint32_t edge_first =
                weighted ? push_edges(edit, graphs.weighted_edges, from, to, *weight, edges, offset)
                         : push_edges(edit, graphs.edges, from, to, edges, offset);
            const std::uint32_t record = edit.reserve(graphs.paths, 1);
            graphs.paths.push_back({node_first,
                                    static_cast<std::uint32_t>(n),
                                    edge_first,
                                    static_cast<std::uint32_t>(e),
                                    source_value,
                                    sink_value,
                                    cost_literal ? 0 : ModelDetail::handle_index(cost.id),
                                    weighted && cost.constant ? cost.value : 0,
                                    offset,
                                    static_cast<unsigned char>(directed),
                                    static_cast<unsigned char>(weighted),
                                    static_cast<unsigned char>(source.kind == GraphTerminalKind::Literal),
                                    static_cast<unsigned char>(sink.kind == GraphTerminalKind::Literal),
                                    static_cast<unsigned char>(cost_literal),
                                    static_cast<unsigned char>(p),
                                    {0, 0}});
            (void)edit.append_operation(ModelDetail::OperationKind::Path, record);
            edit.commit();
        }

        /// Record a Steiner tree; an undirected one has a Free \a root.
        void
        record_steiner(Model& m, const IntArgs& from, const IntArgs& to, const IntArgs& weight, GraphTerminal root,
                       std::span<const BoolRef> nodes, std::span<const BoolRef> edges,
                       const ModelDetail::IntOperand& cost, int offset, bool directed, IntPropLevel p) {
            const char* where = directed ? "dsteiner(Model)" : "steiner(Model)";
            auto& s = ModelDetail::construction_store(Access::store(m), where);
            const std::size_t n = nodes.size(), e = edges.size();
            check_graph_size(n, e, where);
            if (from.size() != static_cast<int>(e) || to.size() != static_cast<int>(e) ||
                weight.size() != static_cast<int>(e))
                throw Int::ArgumentSizeMismatch(where);
            validate_propagation_level(p, where);
            for (auto q : nodes)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, q.id(), where);
            for (auto q : edges)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, q.id(), where);
            const std::uint32_t root_value = terminal_value(s, root, offset, n, where, "root");
            validate_cost(s, cost, where);
            validate_endpoints(from, to, offset, n, where);
            validate_weights(weight, where);
            ModelDetail::StoreEdit edit(s, where);
            auto& graphs = edit.family(s.graphs);
            const std::uint32_t node_first = push_nodes(edit, graphs, nodes);
            const std::uint32_t edge_first = push_edges(edit, graphs.weighted_edges, from, to, weight, edges, offset);
            const std::uint32_t record = edit.reserve(graphs.steiners, 1);
            graphs.steiners.push_back({node_first, static_cast<std::uint32_t>(n), edge_first,
                                       static_cast<std::uint32_t>(e), root_value,
                                       cost.constant ? 0 : ModelDetail::handle_index(cost.id),
                                       cost.constant ? cost.value : 0, offset, static_cast<unsigned char>(directed),
                                       static_cast<unsigned char>(root.kind != GraphTerminalKind::Variable),
                                       static_cast<unsigned char>(cost.constant), static_cast<unsigned char>(p)});
            (void)edit.append_operation(ModelDetail::OperationKind::Steiner, record);
            edit.commit();
        }

        /// Record selectable \a kind over the nodes \a n and edges \a e.
        void
        record_selectable(Model& m, ModelDetail::OperationKind kind, const IntArgs& f, const IntArgs& t,
                          GraphTerminal root, const Model::BoolExprArgs& n, const Model::BoolExprArgs& e, int offset,
                          bool directed, IntPropLevel p, const char* where) {
            record_selectable(m, kind, f, t, root, ModelDetail::view(ModelDetail::BoolIdentity::extract(n, where)),
                              ModelDetail::view(ModelDetail::BoolIdentity::extract(e, where)), offset, directed, p);
        }

        void
        record_path(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs* w, const Model::IntExpr& s,
                    const Model::IntExpr& z, const Model::BoolExprArgs& n, const Model::BoolExprArgs& e,
                    const Model::IntExpr& c, int offset, bool directed, IntPropLevel p, const char* where) {
            record_graph_path(m, f, t, w, graph_terminal(s, where), graph_terminal(z, where),
                              ModelDetail::view(ModelDetail::BoolIdentity::extract(n, where)),
                              ModelDetail::view(ModelDetail::BoolIdentity::extract(e, where)),
                              ModelDetail::IntIdentity::operand(c, where), offset, directed, p);
        }

        /// Record a Steiner tree over the nodes \a n and edges \a e.
        void
        record_steiner(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs& w, GraphTerminal root,
                       const Model::BoolExprArgs& n, const Model::BoolExprArgs& e, const Model::IntExpr& c, int offset,
                       bool directed, IntPropLevel p, const char* where) {
            record_steiner(m, f, t, w, root, ModelDetail::view(ModelDetail::BoolIdentity::extract(n, where)),
                           ModelDetail::view(ModelDetail::BoolIdentity::extract(e, where)),
                           ModelDetail::IntIdentity::operand(c, where), offset, directed, p);
        }

        /// Record a weighted spanning tree over the edges \a e.
        void
        record_weighted_tree(Model& m, unsigned n, const IntArgs& f, const IntArgs& t, const IntArgs& w,
                             GraphTerminal root, const Model::BoolExprArgs& e, const Model::IntExpr& c, int offset,
                             bool directed, IntPropLevel p, const char* where) {
            record_weighted_tree(m, n, f, t, w, root, ModelDetail::view(ModelDetail::BoolIdentity::extract(e, where)),
                                 ModelDetail::IntIdentity::operand(c, where), offset, directed, p);
        }
    } // namespace

    void
    dreachable(Model& m, const IntArgs& f, const IntArgs& t, const Model::IntExpr& r, const Model::BoolExprArgs& n,
               const Model::BoolExprArgs& e, IntPropLevel p) {
        const char* where = "dreachable(Model)";
        record_selectable(m, ModelDetail::OperationKind::Reachability, f, t, graph_terminal(r, where), n, e, 0, true, p,
                          where);
    }
    void
    reachable(Model& m, const IntArgs& f, const IntArgs& t, const Model::IntExpr& r, const Model::BoolExprArgs& n,
              const Model::BoolExprArgs& e, IntPropLevel p) {
        const char* where = "reachable(Model)";
        record_selectable(m, ModelDetail::OperationKind::Reachability, f, t, graph_terminal(r, where), n, e, 0, false,
                          p, where);
    }
    void
    dtree(Model& m, const IntArgs& f, const IntArgs& t, const Model::IntExpr& r, const Model::BoolExprArgs& n,
          const Model::BoolExprArgs& e, IntPropLevel p) {
        const char* where = "dtree(Model)";
        record_selectable(m, ModelDetail::OperationKind::Tree, f, t, graph_terminal(r, where), n, e, 0, true, p, where);
    }
    void
    tree(Model& m, const IntArgs& f, const IntArgs& t, const Model::IntExpr& r, const Model::BoolExprArgs& n,
         const Model::BoolExprArgs& e, IntPropLevel p) {
        const char* where = "tree(Model)";
        record_selectable(m, ModelDetail::OperationKind::Tree, f, t, graph_terminal(r, where), n, e, 0, false, p,
                          where);
    }
    void
    d_weighted_spanning_tree(Model& m, unsigned n, const IntArgs& f, const IntArgs& t, const IntArgs& w,
                             const Model::IntExpr& r, const Model::BoolExprArgs& e, const Model::IntExpr& c,
                             IntPropLevel p) {
        const char* where = "d_weighted_spanning_tree(Model)";
        record_weighted_tree(m, n, f, t, w, graph_terminal(r, where), e, c, 0, true, p, where);
    }
    void
    weighted_spanning_tree(Model& m, unsigned n, const IntArgs& f, const IntArgs& t, const IntArgs& w,
                           const Model::BoolExprArgs& e, const Model::IntExpr& c, IntPropLevel p) {
        record_weighted_tree(m, n, f, t, w, free_root, e, c, 0, false, p, "weighted_spanning_tree(Model)");
    }
    void
    dpath(Model& m, const IntArgs& f, const IntArgs& t, const Model::IntExpr& s, const Model::IntExpr& z,
          const Model::BoolExprArgs& n, const Model::BoolExprArgs& e, IntPropLevel p) {
        record_path(m, f, t, nullptr, s, z, n, e, 0, 0, true, p, "dpath(Model)");
    }
    void
    graph_path(Model& m, const IntArgs& f, const IntArgs& t, const Model::IntExpr& s, const Model::IntExpr& z,
               const Model::BoolExprArgs& n, const Model::BoolExprArgs& e, IntPropLevel p) {
        record_path(m, f, t, nullptr, s, z, n, e, 0, 0, false, p, "graph_path(Model)");
    }
    void
    bounded_dpath(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs& w, const Model::IntExpr& s,
                  const Model::IntExpr& z, const Model::BoolExprArgs& n, const Model::BoolExprArgs& e,
                  const Model::IntExpr& c, IntPropLevel p) {
        record_path(m, f, t, &w, s, z, n, e, c, 0, true, p, "bounded_dpath(Model)");
    }
    void
    bounded_path(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs& w, const Model::IntExpr& s,
                 const Model::IntExpr& z, const Model::BoolExprArgs& n, const Model::BoolExprArgs& e,
                 const Model::IntExpr& c, IntPropLevel p) {
        record_path(m, f, t, &w, s, z, n, e, c, 0, false, p, "bounded_path(Model)");
    }

    void
    dsteiner(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs& w, const Model::IntExpr& r,
             const Model::BoolExprArgs& n, const Model::BoolExprArgs& e, const Model::IntExpr& c, IntPropLevel p) {
        const char* where = "dsteiner(Model)";
        record_steiner(m, f, t, w, graph_terminal(r, where), n, e, c, 0, true, p, where);
    }
    void
    steiner(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs& w, const Model::BoolExprArgs& n,
            const Model::BoolExprArgs& e, const Model::IntExpr& c, IntPropLevel p) {
        const char* where = "steiner(Model)";
        record_steiner(m, f, t, w, free_root, n, e, c, 0, false, p, where);
    }

    // FlatZinc frontend entry points declared in <gecode/model/flatzinc.hh>.
    void
    gecode_reachable(Model& m, const IntArgs& f, const IntArgs& t, const Model::IntExpr& r,
                     const Model::BoolExprArgs& n, const Model::BoolExprArgs& e, int offset, bool directed,
                     IntPropLevel p) {
        const char* where = "gecode_reachable(Model)";
        record_selectable(m, ModelDetail::OperationKind::Reachability, f, t, graph_terminal(r, where), n, e, offset,
                          directed, p, where);
    }
    void
    gecode_connected(Model& m, const IntArgs& f, const IntArgs& t, const Model::BoolExprArgs& n,
                     const Model::BoolExprArgs& e, int offset, bool directed, IntPropLevel p) {
        const char* where = "gecode_connected(Model)";
        record_selectable(m, ModelDetail::OperationKind::Reachability, f, t, free_root, n, e, offset, directed, p,
                          where);
    }
    void
    gecode_tree(Model& m, const IntArgs& f, const IntArgs& t, const Model::IntExpr& r, const Model::BoolExprArgs& n,
                const Model::BoolExprArgs& e, int offset, bool directed, IntPropLevel p) {
        const char* where = "gecode_tree(Model)";
        record_selectable(m, ModelDetail::OperationKind::Tree, f, t, graph_terminal(r, where), n, e, offset, directed,
                          p, where);
    }
    void
    gecode_wst(Model& m, unsigned n, const IntArgs& f, const IntArgs& t, const IntArgs& w, const Model::BoolExprArgs& e,
               const Model::IntExpr& c, int offset, IntPropLevel p) {
        const char* where = "gecode_wst(Model)";
        record_weighted_tree(m, n, f, t, w, free_root, e, c, offset, false, p, where);
    }
    void
    gecode_dwst(Model& m, unsigned n, const IntArgs& f, const IntArgs& t, const IntArgs& w, const Model::IntExpr& r,
                const Model::BoolExprArgs& e, const Model::IntExpr& c, int offset, IntPropLevel p) {
        const char* where = "gecode_dwst(Model)";
        record_weighted_tree(m, n, f, t, w, graph_terminal(r, where), e, c, offset, true, p, where);
    }
    void
    gecode_path(Model& m, const IntArgs& f, const IntArgs& t, const Model::IntExpr& s, const Model::IntExpr& z,
                const Model::BoolExprArgs& n, const Model::BoolExprArgs& e, int offset, bool directed, IntPropLevel p) {
        record_path(m, f, t, nullptr, s, z, n, e, 0, offset, directed, p, "gecode_path(Model)");
    }
    void
    gecode_bounded_path(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs& w, const Model::IntExpr& s,
                        const Model::IntExpr& z, const Model::BoolExprArgs& n, const Model::BoolExprArgs& e,
                        const Model::IntExpr& c, int offset, bool directed, IntPropLevel p) {
        record_path(m, f, t, &w, s, z, n, e, c, offset, directed, p, "gecode_bounded_path(Model)");
    }
    void
    gecode_steiner(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs& w, const Model::BoolExprArgs& n,
                   const Model::BoolExprArgs& e, const Model::IntExpr& c, int offset, IntPropLevel p) {
        const char* where = "gecode_steiner(Model)";
        record_steiner(m, f, t, w, free_root, n, e, c, offset, false, p, where);
    }
    void
    gecode_dsteiner(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs& w, const Model::IntExpr& r,
                    const Model::BoolExprArgs& n, const Model::BoolExprArgs& e, const Model::IntExpr& c, int offset,
                    IntPropLevel p) {
        const char* where = "gecode_dsteiner(Model)";
        record_steiner(m, f, t, w, graph_terminal(r, where), n, e, c, offset, true, p, where);
    }
    void
    circuit(Model& m, const IntArgs& c, int o, const Model::IntExprArgs& x, Model::IntExpr z, IntPropLevel p) {
        const char* where = "circuit(Model,cost)";
        record_circuit(m, ModelDetail::IntGlobalKind::CircuitCost,
                       ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), {}, {}, {}, c,
                       ModelDetail::IntIdentity::require(std::move(z), where), o, p, where);
    }
    void
    circuit(Model& m, const IntArgs& c, int o, const Model::IntExprArgs& x, const Model::IntExprArgs& y,
            Model::IntExpr z, IntPropLevel p) {
        const char* where = "circuit(Model,cost-array)";
        record_circuit(m, ModelDetail::IntGlobalKind::CircuitCostArray,
                       ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), {},
                       ModelDetail::view(ModelDetail::IntIdentity::extract(y, where)), {}, c,
                       ModelDetail::IntIdentity::require(std::move(z), where), o, p, where);
    }

    namespace {
        /// Record path \a kind with start \a s and end \a e, as for circuit.
        void
        record_path(Model& m, ModelDetail::IntGlobalKind kind, const Model::IntExprArgs& x, const Model::IntExpr& s,
                    const Model::IntExpr& e, const Model::IntExprArgs& y, const IntArgs& c, IntRef total, int offset,
                    IntPropLevel p, const char* where) {
            const IntRef ends[] = {ModelDetail::IntIdentity::extract(s, where),
                                   ModelDetail::IntIdentity::extract(e, where)};
            record_circuit(m, kind, ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), {},
                           ModelDetail::view(ModelDetail::IntIdentity::extract(y, where)),
                           std::span<const IntRef>(ends, 2), c, total, offset, p, where);
        }
    } // namespace

    void
    path(Model& m, int o, const Model::IntExprArgs& x, const Model::IntExpr& s, const Model::IntExpr& e,
         IntPropLevel p) {
        record_path(m, ModelDetail::IntGlobalKind::Path, x, s, e, {}, {}, IntRef(), o, p, "path(Model)");
    }
    void
    path(Model& m, const IntArgs& c, int o, const Model::IntExprArgs& x, const Model::IntExpr& s,
         const Model::IntExpr& e, Model::IntExpr z, IntPropLevel p) {
        const char* where = "path(Model,cost)";
        record_path(m, ModelDetail::IntGlobalKind::PathCost, x, s, e, {}, c,
                    ModelDetail::IntIdentity::require(std::move(z), where), o, p, where);
    }
    void
    path(Model& m, const IntArgs& c, int o, const Model::IntExprArgs& x, const Model::IntExpr& s,
         const Model::IntExpr& e, const Model::IntExprArgs& y, Model::IntExpr z, IntPropLevel p) {
        const char* where = "path(Model,cost-array)";
        record_path(m, ModelDetail::IntGlobalKind::PathCostArray, x, s, e, y, c,
                    ModelDetail::IntIdentity::require(std::move(z), where), o, p, where);
    }

} // namespace Gecode

// STATISTICS: model-any
