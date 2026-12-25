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
    using ModelDetail::int_operand;
    using ModelDetail::optional_value;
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

    ModelBoolIndex
    ModelGraphEdge::selector() const noexcept {
        return ModelBoolIndex(stored<GraphEdge>(_record).selector);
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

    ModelBoolIndex
    ModelWeightedGraphEdge::selector() const noexcept {
        return ModelBoolIndex(stored<WeightedGraphEdge>(_record).selector);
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
        ModelBoolIndexes
        graph_nodes(const GraphModule& graphs, const Record& r) {
            return ModelBoolIndexes(inspector_payload(graphs.nodes, r.node_first, r.node_count));
        }

        /// Return the edges of graph record \a r in \a edges.
        template <class Edge, class Stored, class Record>
        ModelRecordView<Edge>
        graph_edges(const ModelDetail::Pool<Stored>& edges, const Record& r) {
            return inspector_records<Edge>(edges, r.edge_first, r.edge_count);
        }

        /// Return the cost of graph record \a r, a variable or a constant.
        template <class Record>
        ModelIntOperand
        graph_cost(const Record& r) noexcept {
            return r.cost_literal ? ModelIntOperand(r.literal_cost) : ModelIntOperand(ModelIntIndex(r.cost));
        }

        /// Return the root of a directed graph record \a r.
        template <class Record>
        std::optional<ModelIntOperand>
        directed_root(const Record& r) noexcept {
            if (!r.directed)
                return std::nullopt;
            return int_operand(r.root, r.root_literal != 0);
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

    std::optional<ModelIntOperand>
    ModelRootedGraphRecord::root() const noexcept {
        const GraphRecord& r = stored<GraphRecord>(_record);
        if (r.root_kind == ModelGraphTerminalKind::Free)
            return std::nullopt;
        return int_operand(r.root, r.root_kind == ModelGraphTerminalKind::Literal);
    }

    int
    ModelRootedGraphRecord::offset() const noexcept {
        return stored<GraphRecord>(_record).offset;
    }

    IntPropLevel
    ModelRootedGraphRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<GraphRecord>(_record).ipl);
    }

    ModelPassRecords<ModelReachabilityRecord>
    ModelReachability::records(const ModelPassContext& context) {
        return pass_records<ModelReachabilityRecord>(context, PassView::Reachability);
    }

    ModelBoolIndexes
    ModelReachability::nodes(const ModelPassContext& context, ModelRecordIndex<ModelReachabilityRecord> record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Reachability, record.value());
        return graph_nodes(graphs, graphs.reachability[record.value()]);
    }

    ModelRecordView<ModelGraphEdge>
    ModelReachability::edges(const ModelPassContext& context, ModelRecordIndex<ModelReachabilityRecord> record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Reachability, record.value());
        return graph_edges<ModelGraphEdge>(graphs.edges, graphs.reachability[record.value()]);
    }

    ModelPassRecords<ModelTreeRecord>
    ModelTree::records(const ModelPassContext& context) {
        return pass_records<ModelTreeRecord>(context, PassView::Tree);
    }

    ModelBoolIndexes
    ModelTree::nodes(const ModelPassContext& context, ModelRecordIndex<ModelTreeRecord> record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Tree, record.value());
        return graph_nodes(graphs, graphs.trees[record.value()]);
    }

    ModelRecordView<ModelGraphEdge>
    ModelTree::edges(const ModelPassContext& context, ModelRecordIndex<ModelTreeRecord> record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Tree, record.value());
        return graph_edges<ModelGraphEdge>(graphs.edges, graphs.trees[record.value()]);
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

    std::optional<ModelIntOperand>
    ModelWeightedTreeRecord::root() const noexcept {
        return directed_root(stored<WeightedTreeRecord>(_record));
    }

    ModelIntOperand
    ModelWeightedTreeRecord::cost() const noexcept {
        return graph_cost(stored<WeightedTreeRecord>(_record));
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
    ModelWeightedTree::edges(const ModelPassContext& context, ModelRecordIndex<ModelWeightedTreeRecord> record) {
        const GraphModule& graphs = entry_graphs(context, PassView::WeightedTree, record.value());
        return graph_edges<ModelWeightedGraphEdge>(graphs.weighted_edges, graphs.weighted_trees[record.value()]);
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

    ModelIntOperand
    ModelGraphPathRecord::source() const noexcept {
        const PathRecord& r = stored<PathRecord>(_record);
        return int_operand(r.source, r.source_literal != 0);
    }

    ModelIntOperand
    ModelGraphPathRecord::sink() const noexcept {
        const PathRecord& r = stored<PathRecord>(_record);
        return int_operand(r.sink, r.sink_literal != 0);
    }

    std::optional<ModelIntOperand>
    ModelGraphPathRecord::cost() const noexcept {
        return optional_value(weighted(), graph_cost(stored<PathRecord>(_record)));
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

    ModelBoolIndexes
    ModelGraphPath::nodes(const ModelPassContext& context, ModelRecordIndex<ModelGraphPathRecord> record) {
        const GraphModule& graphs = entry_graphs(context, PassView::GraphPath, record.value());
        return graph_nodes(graphs, graphs.paths[record.value()]);
    }

    ModelRecordView<ModelGraphEdge>
    ModelGraphPath::edges(const ModelPassContext& context, ModelRecordIndex<ModelGraphPathRecord> record) {
        const GraphModule& graphs = entry_graphs(context, PassView::GraphPath, record.value());
        const PathRecord& r = graphs.paths[record.value()];
        if (r.weighted)
            return {};
        return graph_edges<ModelGraphEdge>(graphs.edges, r);
    }

    ModelRecordView<ModelWeightedGraphEdge>
    ModelGraphPath::weighted_edges(const ModelPassContext& context, ModelRecordIndex<ModelGraphPathRecord> record) {
        const GraphModule& graphs = entry_graphs(context, PassView::GraphPath, record.value());
        const PathRecord& r = graphs.paths[record.value()];
        if (!r.weighted)
            return {};
        return graph_edges<ModelWeightedGraphEdge>(graphs.weighted_edges, r);
    }

    // Steiner tree

    bool
    ModelSteinerRecord::directed() const noexcept {
        return stored<SteinerRecord>(_record).directed != 0;
    }

    std::optional<ModelIntOperand>
    ModelSteinerRecord::root() const noexcept {
        return directed_root(stored<SteinerRecord>(_record));
    }

    ModelIntOperand
    ModelSteinerRecord::cost() const noexcept {
        return graph_cost(stored<SteinerRecord>(_record));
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

    ModelBoolIndexes
    ModelSteiner::nodes(const ModelPassContext& context, ModelRecordIndex<ModelSteinerRecord> record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Steiner, record.value());
        return graph_nodes(graphs, graphs.steiners[record.value()]);
    }

    ModelRecordView<ModelWeightedGraphEdge>
    ModelSteiner::edges(const ModelPassContext& context, ModelRecordIndex<ModelSteinerRecord> record) {
        const GraphModule& graphs = entry_graphs(context, PassView::Steiner, record.value());
        return graph_edges<ModelWeightedGraphEdge>(graphs.weighted_edges, graphs.steiners[record.value()]);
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

    ModelIntIndexes
    ModelUnary::starts(const ModelPassContext& context, ModelRecordIndex<ModelUnaryRecord> record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Unary, record.value());
        const UnarySchedulingRecord& r = scheduling.unary_records[record.value()];
        return ModelIntIndexes(inspector_payload(scheduling.starts, r.first, r.count));
    }

    std::span<const int>
    ModelUnary::durations(const ModelPassContext& context, ModelRecordIndex<ModelUnaryRecord> record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Unary, record.value());
        const UnarySchedulingRecord& r = scheduling.unary_records[record.value()];
        return inspector_payload(scheduling.durations, r.first, r.count);
    }

    ModelBoolIndexes
    ModelUnary::presences(const ModelPassContext& context, ModelRecordIndex<ModelUnaryRecord> record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Unary, record.value());
        const UnarySchedulingRecord& r = scheduling.unary_records[record.value()];
        if (!r.optional)
            return {};
        return ModelBoolIndexes(inspector_payload(scheduling.presences, r.presence_first, r.count));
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

    std::optional<ModelIntOperand>
    ModelCumulativeRecord::capacity() const noexcept {
        const auto& r = stored<CumulativeSchedulingRecord>(_record);
        switch (kind()) {
        case ModelCumulativeKind::Cumulative:
        case ModelCumulativeKind::OptionalCumulative:
        case ModelCumulativeKind::FixedCumulative:
            return int_operand(r.capacity, !ModelDetail::has_capacity_variable(r));
        default:
            return std::nullopt;
        }
    }

    IntPropLevel
    ModelCumulativeRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<CumulativeSchedulingRecord>(_record).ipl);
    }

    ModelPassRecords<ModelCumulativeRecord>
    ModelCumulative::records(const ModelPassContext& context) {
        return pass_records<ModelCumulativeRecord>(context, PassView::Cumulative);
    }

    ModelIntIndexes
    ModelCumulative::variables(const ModelPassContext& context, ModelRecordIndex<ModelCumulativeRecord> record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Cumulative, record.value());
        const CumulativeSchedulingRecord& r = scheduling.cumulative_records[record.value()];
        return ModelIntIndexes(inspector_payload(scheduling.cumulative_variables, r.variable_first,
                                                 ModelDetail::cumulative_variable_width(r)));
    }

    std::span<const int>
    ModelCumulative::values(const ModelPassContext& context, ModelRecordIndex<ModelCumulativeRecord> record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Cumulative, record.value());
        const CumulativeSchedulingRecord& r = scheduling.cumulative_records[record.value()];
        return inspector_payload(scheduling.cumulative_values, r.value_first, ModelDetail::cumulative_value_width(r));
    }

    ModelBoolIndexes
    ModelCumulative::presences(const ModelPassContext& context, ModelRecordIndex<ModelCumulativeRecord> record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Cumulative, record.value());
        const CumulativeSchedulingRecord& r = scheduling.cumulative_records[record.value()];
        if (!ModelDetail::has_task_presences(r.kind))
            return {};
        return ModelBoolIndexes(inspector_payload(scheduling.presences, r.presence_first, r.count));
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

    ModelIntIndexes
    ModelSpan::variables(const ModelPassContext& context, ModelRecordIndex<ModelSpanRecord> record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Span, record.value());
        const SpanSchedulingRecord& r = scheduling.span_records[record.value()];
        return ModelIntIndexes(
            inspector_payload(scheduling.span_variables, r.variable_first, 2U * (std::size_t{r.count} + 1U)));
    }

    ModelBoolIndexes
    ModelSpan::presences(const ModelPassContext& context, ModelRecordIndex<ModelSpanRecord> record) {
        const SchedulingModule& scheduling = entry_scheduling(context, PassView::Span, record.value());
        const SpanSchedulingRecord& r = scheduling.span_records[record.value()];
        return ModelBoolIndexes(
            inspector_payload(scheduling.span_presences, r.presence_first, std::size_t{r.count} + 1U));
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

    std::optional<int>
    ModelPackingRecord::offset() const noexcept {
        const auto& r = stored<PackingRecord>(_record);
        return optional_value(
            r.kind == ModelPackingKind::BinPackingLoad || r.kind == ModelPackingKind::OptionalBinPackingLoad, r.offset);
    }

    std::size_t
    ModelPackingRecord::dimension_count() const noexcept {
        const auto& r = stored<PackingRecord>(_record);
        return r.kind == ModelPackingKind::Multidimensional ? static_cast<std::size_t>(r.offset) : 0;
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

    ModelIntIndexes
    ModelPacking::variables(const ModelPassContext& context, ModelRecordIndex<ModelPackingRecord> record) {
        const auto& packing = entry_scheduling(context, PassView::Packing, record.value()).packing;
        const PackingRecord& r = packing.records[record.value()];
        return ModelIntIndexes(
            inspector_payload(packing.variables, r.variable_first, ModelDetail::packing_variable_width(r)));
    }

    std::span<const int>
    ModelPacking::values(const ModelPassContext& context, ModelRecordIndex<ModelPackingRecord> record) {
        const auto& packing = entry_scheduling(context, PassView::Packing, record.value()).packing;
        const PackingRecord& r = packing.records[record.value()];
        return inspector_payload(packing.values, r.value_first, ModelDetail::packing_value_width(r));
    }

    ModelBoolIndexes
    ModelPacking::presences(const ModelPassContext& context, ModelRecordIndex<ModelPackingRecord> record) {
        const auto& packing = entry_scheduling(context, PassView::Packing, record.value()).packing;
        const PackingRecord& r = packing.records[record.value()];
        return ModelBoolIndexes(
            inspector_payload(packing.presences, r.presence_first, ModelDetail::packing_presence_width(r)));
    }

} // namespace Gecode

// STATISTICS: model-any
