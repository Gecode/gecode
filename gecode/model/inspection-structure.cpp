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
#include <gecode/model/inspection-internal.hpp>
#include <gecode/model/records/graph.hh>
#include <gecode/model/records/packing.hh>
#include <gecode/model/records/scheduling.hh>

namespace Gecode {

    using ModelDetail::CumulativeSchedulingRecord;
    using ModelDetail::entry_store;
    using ModelDetail::GraphEdge;
    using ModelDetail::GraphModule;
    using ModelDetail::GraphRecord;
    using ModelDetail::inspector_payload;
    using ModelDetail::inspector_records;
    using ModelDetail::no_variables;
    using ModelDetail::PackingRecord;
    using ModelDetail::pass_records;
    using ModelDetail::PassView;
    using ModelDetail::PathRecord;
    using ModelDetail::SchedulingModule;
    using ModelDetail::SpanSchedulingRecord;
    using ModelDetail::SteinerRecord;
    using ModelDetail::stored;
    using ModelDetail::UnarySchedulingRecord;
    using ModelDetail::WeightedGraphEdge;
    using ModelDetail::WeightedTreeRecord;
    namespace PackingFlag = ModelDetail::PackingFlag;

    // Graph edges

    std::uint32_t
    ModelGraphEdge::from() const noexcept {
        return stored<GraphEdge>(_record).from;
    }

    std::uint32_t
    ModelGraphEdge::to() const noexcept {
        return stored<GraphEdge>(_record).to;
    }

    std::uint32_t
    ModelGraphEdge::selector() const noexcept {
        return stored<GraphEdge>(_record).selector;
    }

    std::uint32_t
    ModelWeightedGraphEdge::from() const noexcept {
        return stored<WeightedGraphEdge>(_record).from;
    }

    std::uint32_t
    ModelWeightedGraphEdge::to() const noexcept {
        return stored<WeightedGraphEdge>(_record).to;
    }

    int
    ModelWeightedGraphEdge::weight() const noexcept {
        return stored<WeightedGraphEdge>(_record).weight;
    }

    std::uint32_t
    ModelWeightedGraphEdge::selector() const noexcept {
        return stored<WeightedGraphEdge>(_record).selector;
    }

    namespace {
        /// Return the graph module of \a context after checking that an
        /// entry operation of \a view uses \a record.
        const GraphModule&
        entry_graphs(const ModelPassContext& context, PassView view, std::size_t record) {
            return *entry_store(context, view, record).graphs;
        }

        /// Return the node selectors of graph record \a r of \a graphs.
        template <class Record>
        std::span<const std::uint32_t>
        graph_nodes(const GraphModule& graphs, const Record& r) {
            return inspector_payload(graphs.nodes, r.node_first, r.node_count);
        }

        /// Return the edges of graph record \a r in \a edges.
        template <class Edge, class Stored, class Record>
        ModelRecordView<Edge>
        graph_edges(const ModelDetail::Pool<Stored>& edges, const Record& r) {
            return inspector_records<Edge>(edges, r.edge_first, r.edge_count);
        }

        /// Return the constant \a value of an operand cast to std::uint32_t.
        std::uint32_t
        constant_operand(int value) noexcept {
            return static_cast<std::uint32_t>(value);
        }
    } // namespace

    // Reachability and tree

    bool
    ModelRootedGraphRecord::directed() const noexcept {
        return stored<GraphRecord>(_record).directed != 0;
    }

    ModelGraphTerminalKind
    ModelRootedGraphRecord::root_kind() const noexcept {
        return stored<GraphRecord>(_record).root_kind;
    }

    std::uint32_t
    ModelRootedGraphRecord::root() const noexcept {
        return stored<GraphRecord>(_record).root;
    }

    int
    ModelRootedGraphRecord::offset() const noexcept {
        return stored<GraphRecord>(_record).offset;
    }

    IntPropLevel
    ModelRootedGraphRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<GraphRecord>(_record).ipl);
    }

    ModelPassRecords<ModelRootedGraphRecord>
    ModelReachability::records(const ModelPassContext& context) {
        return pass_records<ModelRootedGraphRecord>(context, PassView::Reachability);
    }

    std::span<const std::uint32_t>
    ModelReachability::nodes(const ModelPassContext& context, std::size_t record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Reachability, record);
        return graph_nodes(graphs, graphs.reachability[record]);
    }

    ModelRecordView<ModelGraphEdge>
    ModelReachability::edges(const ModelPassContext& context, std::size_t record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Reachability, record);
        return graph_edges<ModelGraphEdge>(graphs.edges, graphs.reachability[record]);
    }

    ModelPassRecords<ModelRootedGraphRecord>
    ModelTree::records(const ModelPassContext& context) {
        return pass_records<ModelRootedGraphRecord>(context, PassView::Tree);
    }

    std::span<const std::uint32_t>
    ModelTree::nodes(const ModelPassContext& context, std::size_t record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Tree, record);
        return graph_nodes(graphs, graphs.trees[record]);
    }

    ModelRecordView<ModelGraphEdge>
    ModelTree::edges(const ModelPassContext& context, std::size_t record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Tree, record);
        return graph_edges<ModelGraphEdge>(graphs.edges, graphs.trees[record]);
    }

    // Weighted spanning tree

    std::uint32_t
    ModelWeightedTreeRecord::node_count() const noexcept {
        return stored<WeightedTreeRecord>(_record).node_count;
    }

    bool
    ModelWeightedTreeRecord::directed() const noexcept {
        return stored<WeightedTreeRecord>(_record).directed != 0;
    }

    std::uint32_t
    ModelWeightedTreeRecord::root() const noexcept {
        return stored<WeightedTreeRecord>(_record).root;
    }

    bool
    ModelWeightedTreeRecord::constant_root() const noexcept {
        return stored<WeightedTreeRecord>(_record).root_literal != 0;
    }

    std::uint32_t
    ModelWeightedTreeRecord::cost() const noexcept {
        const auto& r = stored<WeightedTreeRecord>(_record);
        return r.cost_literal ? constant_operand(r.literal_cost) : r.cost;
    }

    bool
    ModelWeightedTreeRecord::constant_cost() const noexcept {
        return stored<WeightedTreeRecord>(_record).cost_literal != 0;
    }

    int
    ModelWeightedTreeRecord::offset() const noexcept {
        return stored<WeightedTreeRecord>(_record).offset;
    }

    IntPropLevel
    ModelWeightedTreeRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<WeightedTreeRecord>(_record).ipl);
    }

    ModelPassRecords<ModelWeightedTreeRecord>
    ModelWeightedTree::records(const ModelPassContext& context) {
        return pass_records<ModelWeightedTreeRecord>(context, PassView::WeightedTree);
    }

    ModelRecordView<ModelWeightedGraphEdge>
    ModelWeightedTree::edges(const ModelPassContext& context, std::size_t record) {
        const GraphModule& graphs = entry_graphs(context, PassView::WeightedTree, record);
        return graph_edges<ModelWeightedGraphEdge>(graphs.weighted_edges, graphs.weighted_trees[record]);
    }

    // Graph path

    bool
    ModelGraphPathRecord::directed() const noexcept {
        return stored<PathRecord>(_record).directed != 0;
    }

    bool
    ModelGraphPathRecord::weighted() const noexcept {
        return stored<PathRecord>(_record).weighted != 0;
    }

    std::uint32_t
    ModelGraphPathRecord::source() const noexcept {
        return stored<PathRecord>(_record).source;
    }

    bool
    ModelGraphPathRecord::constant_source() const noexcept {
        return stored<PathRecord>(_record).source_literal != 0;
    }

    std::uint32_t
    ModelGraphPathRecord::sink() const noexcept {
        return stored<PathRecord>(_record).sink;
    }

    bool
    ModelGraphPathRecord::constant_sink() const noexcept {
        return stored<PathRecord>(_record).sink_literal != 0;
    }

    std::uint32_t
    ModelGraphPathRecord::cost() const noexcept {
        const auto& r = stored<PathRecord>(_record);
        return r.cost_literal ? constant_operand(r.literal_cost) : r.cost;
    }

    bool
    ModelGraphPathRecord::constant_cost() const noexcept {
        return stored<PathRecord>(_record).cost_literal != 0;
    }

    int
    ModelGraphPathRecord::offset() const noexcept {
        return stored<PathRecord>(_record).offset;
    }

    IntPropLevel
    ModelGraphPathRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<PathRecord>(_record).ipl);
    }

    ModelPassRecords<ModelGraphPathRecord>
    ModelGraphPath::records(const ModelPassContext& context) {
        return pass_records<ModelGraphPathRecord>(context, PassView::GraphPath);
    }

    std::span<const std::uint32_t>
    ModelGraphPath::nodes(const ModelPassContext& context, std::size_t record) {
        const GraphModule& graphs = entry_graphs(context, PassView::GraphPath, record);
        return graph_nodes(graphs, graphs.paths[record]);
    }

    ModelRecordView<ModelGraphEdge>
    ModelGraphPath::edges(const ModelPassContext& context, std::size_t record) {
        const GraphModule& graphs = entry_graphs(context, PassView::GraphPath, record);
        const PathRecord& r = graphs.paths[record];
        if (r.weighted)
            return {};
        return graph_edges<ModelGraphEdge>(graphs.edges, r);
    }

    ModelRecordView<ModelWeightedGraphEdge>
    ModelGraphPath::weighted_edges(const ModelPassContext& context, std::size_t record) {
        const GraphModule& graphs = entry_graphs(context, PassView::GraphPath, record);
        const PathRecord& r = graphs.paths[record];
        if (!r.weighted)
            return {};
        return graph_edges<ModelWeightedGraphEdge>(graphs.weighted_edges, r);
    }

    // Steiner tree

    bool
    ModelSteinerRecord::directed() const noexcept {
        return stored<SteinerRecord>(_record).directed != 0;
    }

    std::uint32_t
    ModelSteinerRecord::root() const noexcept {
        return stored<SteinerRecord>(_record).root;
    }

    bool
    ModelSteinerRecord::constant_root() const noexcept {
        return stored<SteinerRecord>(_record).root_literal != 0;
    }

    std::uint32_t
    ModelSteinerRecord::cost() const noexcept {
        const auto& r = stored<SteinerRecord>(_record);
        return r.cost_literal ? constant_operand(r.literal_cost) : r.cost;
    }

    bool
    ModelSteinerRecord::constant_cost() const noexcept {
        return stored<SteinerRecord>(_record).cost_literal != 0;
    }

    int
    ModelSteinerRecord::offset() const noexcept {
        return stored<SteinerRecord>(_record).offset;
    }

    IntPropLevel
    ModelSteinerRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<SteinerRecord>(_record).ipl);
    }

    ModelPassRecords<ModelSteinerRecord>
    ModelSteiner::records(const ModelPassContext& context) {
        return pass_records<ModelSteinerRecord>(context, PassView::Steiner);
    }

    std::span<const std::uint32_t>
    ModelSteiner::nodes(const ModelPassContext& context, std::size_t record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Steiner, record);
        return graph_nodes(graphs, graphs.steiners[record]);
    }

    ModelRecordView<ModelWeightedGraphEdge>
    ModelSteiner::edges(const ModelPassContext& context, std::size_t record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Steiner, record);
        return graph_edges<ModelWeightedGraphEdge>(graphs.weighted_edges, graphs.steiners[record]);
    }

    namespace {
        /// Return the scheduling module of \a context after checking that an
        /// entry operation of \a view uses \a record.
        const SchedulingModule&
        entry_scheduling(const ModelPassContext& context, PassView view, std::size_t record) {
            return *entry_store(context, view, record).scheduling;
        }
    } // namespace

    // Unary scheduling

    std::size_t
    ModelUnaryRecord::size() const noexcept {
        return stored<UnarySchedulingRecord>(_record).count;
    }

    bool
    ModelUnaryRecord::optional() const noexcept {
        return stored<UnarySchedulingRecord>(_record).optional != 0;
    }

    IntPropLevel
    ModelUnaryRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<UnarySchedulingRecord>(_record).ipl);
    }

    ModelPassRecords<ModelUnaryRecord>
    ModelUnary::records(const ModelPassContext& context) {
        return pass_records<ModelUnaryRecord>(context, PassView::Unary);
    }

    std::span<const std::uint32_t>
    ModelUnary::starts(const ModelPassContext& context, std::size_t record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Unary, record);
        const UnarySchedulingRecord& r = scheduling.unary_records[record];
        return inspector_payload(scheduling.starts, r.first, r.count);
    }

    std::span<const int>
    ModelUnary::durations(const ModelPassContext& context, std::size_t record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Unary, record);
        const UnarySchedulingRecord& r = scheduling.unary_records[record];
        return inspector_payload(scheduling.durations, r.first, r.count);
    }

    std::span<const std::uint32_t>
    ModelUnary::presences(const ModelPassContext& context, std::size_t record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Unary, record);
        const UnarySchedulingRecord& r = scheduling.unary_records[record];
        if (!r.optional)
            return no_variables();
        return inspector_payload(scheduling.presences, r.presence_first, r.count);
    }

    // Cumulative scheduling

    ModelCumulativeKind
    ModelCumulativeRecord::kind() const noexcept {
        return stored<CumulativeSchedulingRecord>(_record).kind;
    }

    std::size_t
    ModelCumulativeRecord::size() const noexcept {
        return stored<CumulativeSchedulingRecord>(_record).count;
    }

    std::size_t
    ModelCumulativeRecord::capacity_count() const noexcept {
        return stored<CumulativeSchedulingRecord>(_record).capacity_count;
    }

    bool
    ModelCumulativeRecord::explicit_ends() const noexcept {
        return ModelDetail::has_explicit_ends(stored<CumulativeSchedulingRecord>(_record));
    }

    bool
    ModelCumulativeRecord::task_types() const noexcept {
        return ModelDetail::has_task_types(stored<CumulativeSchedulingRecord>(_record));
    }

    bool
    ModelCumulativeRecord::upper() const noexcept {
        return stored<CumulativeSchedulingRecord>(_record).upper != 0;
    }

    std::uint32_t
    ModelCumulativeRecord::capacity() const noexcept {
        return stored<CumulativeSchedulingRecord>(_record).capacity;
    }

    bool
    ModelCumulativeRecord::constant_capacity() const noexcept {
        return !ModelDetail::has_capacity_variable(stored<CumulativeSchedulingRecord>(_record));
    }

    IntPropLevel
    ModelCumulativeRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<CumulativeSchedulingRecord>(_record).ipl);
    }

    ModelPassRecords<ModelCumulativeRecord>
    ModelCumulative::records(const ModelPassContext& context) {
        return pass_records<ModelCumulativeRecord>(context, PassView::Cumulative);
    }

    std::span<const std::uint32_t>
    ModelCumulative::variables(const ModelPassContext& context, std::size_t record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Cumulative, record);
        const CumulativeSchedulingRecord& r = scheduling.cumulative_records[record];
        return inspector_payload(scheduling.cumulative_variables, r.variable_first,
                                 ModelDetail::cumulative_variable_width(r));
    }

    std::span<const int>
    ModelCumulative::values(const ModelPassContext& context, std::size_t record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Cumulative, record);
        const CumulativeSchedulingRecord& r = scheduling.cumulative_records[record];
        return inspector_payload(scheduling.cumulative_values, r.value_first, ModelDetail::cumulative_value_width(r));
    }

    std::span<const std::uint32_t>
    ModelCumulative::presences(const ModelPassContext& context, std::size_t record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Cumulative, record);
        const CumulativeSchedulingRecord& r = scheduling.cumulative_records[record];
        if (!ModelDetail::has_task_presences(r.kind))
            return no_variables();
        return inspector_payload(scheduling.presences, r.presence_first, r.count);
    }

    // Span scheduling

    ModelSpanKind
    ModelSpanRecord::kind() const noexcept {
        return stored<SpanSchedulingRecord>(_record).kind;
    }

    std::size_t
    ModelSpanRecord::size() const noexcept {
        return stored<SpanSchedulingRecord>(_record).count;
    }

    IntPropLevel
    ModelSpanRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<SpanSchedulingRecord>(_record).ipl);
    }

    ModelPassRecords<ModelSpanRecord>
    ModelSpan::records(const ModelPassContext& context) {
        return pass_records<ModelSpanRecord>(context, PassView::Span);
    }

    std::span<const std::uint32_t>
    ModelSpan::variables(const ModelPassContext& context, std::size_t record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Span, record);
        const SpanSchedulingRecord& r = scheduling.span_records[record];
        return inspector_payload(scheduling.span_variables, r.variable_first, 2U * (std::size_t{r.count} + 1U));
    }

    std::span<const std::uint32_t>
    ModelSpan::presences(const ModelPassContext& context, std::size_t record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Span, record);
        const SpanSchedulingRecord& r = scheduling.span_records[record];
        return inspector_payload(scheduling.span_presences, r.presence_first, std::size_t{r.count} + 1U);
    }

    // Packing

    namespace {
        /// Whether the packing record of accessor storage \a record has \a flag.
        bool
        packing_flag(const void* record, unsigned char flag) noexcept {
            return (stored<PackingRecord>(record).flags & flag) != 0;
        }
    } // namespace

    ModelPackingKind
    ModelPackingRecord::kind() const noexcept {
        return stored<PackingRecord>(_record).kind;
    }

    std::size_t
    ModelPackingRecord::first_count() const noexcept {
        return stored<PackingRecord>(_record).first_count;
    }

    std::size_t
    ModelPackingRecord::second_count() const noexcept {
        return stored<PackingRecord>(_record).second_count;
    }

    int
    ModelPackingRecord::offset() const noexcept {
        return stored<PackingRecord>(_record).offset;
    }

    bool
    ModelPackingRecord::fixed_sizes() const noexcept {
        return packing_flag(_record, PackingFlag::fixed_sizes);
    }

    bool
    ModelPackingRecord::optional() const noexcept {
        return packing_flag(_record, PackingFlag::optional);
    }

    bool
    ModelPackingRecord::explicit_ends() const noexcept {
        return packing_flag(_record, PackingFlag::explicit_ends);
    }

    bool
    ModelPackingRecord::size_derived_presence() const noexcept {
        return packing_flag(_record, PackingFlag::size_derived_presence);
    }

    IntPropLevel
    ModelPackingRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<PackingRecord>(_record).ipl);
    }

    ModelPassRecords<ModelPackingRecord>
    ModelPacking::records(const ModelPassContext& context) {
        return pass_records<ModelPackingRecord>(context, PassView::Packing);
    }

    std::span<const std::uint32_t>
    ModelPacking::variables(const ModelPassContext& context, std::size_t record) {
        const auto& packing = entry_scheduling(context, PassView::Packing, record).packing;
        const PackingRecord& r = packing.records[record];
        return inspector_payload(packing.variables, r.variable_first, ModelDetail::packing_variable_width(r));
    }

    std::span<const int>
    ModelPacking::values(const ModelPassContext& context, std::size_t record) {
        const auto& packing = entry_scheduling(context, PassView::Packing, record).packing;
        const PackingRecord& r = packing.records[record];
        return inspector_payload(packing.values, r.value_first, ModelDetail::packing_value_width(r));
    }

    std::span<const std::uint32_t>
    ModelPacking::presences(const ModelPassContext& context, std::size_t record) {
        const auto& packing = entry_scheduling(context, PassView::Packing, record).packing;
        const PackingRecord& r = packing.records[record];
        return inspector_payload(packing.presences, r.presence_first, ModelDetail::packing_presence_width(r));
    }

} // namespace Gecode

// STATISTICS: model-any
