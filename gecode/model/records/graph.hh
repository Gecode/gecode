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
#ifndef GECODE_MODEL_RECORDS_GRAPH_HH
#define GECODE_MODEL_RECORDS_GRAPH_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelIntRecords
    /// @{

    /**
     * Accessor of one edge of a graph record. The edge joins two zero-based
     * node indexes and is present when its Boolean selector is.
     */
    class GECODE_MODEL_EXPORT ModelGraphEdge {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        const void* _record;
        explicit ModelGraphEdge(const void* record) noexcept : _record(record) {}

    public:
        /// The node index of the from endpoint.
        std::uint32_t from() const noexcept;
        /// The node index of the to endpoint.
        std::uint32_t to() const noexcept;
        /// The local index of the Boolean selector.
        std::uint32_t selector() const noexcept;
    };

    /// Accessor of one weighted edge of a graph record, as ModelGraphEdge.
    class GECODE_MODEL_EXPORT ModelWeightedGraphEdge {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelRecordView;
        const void* _record;
        explicit ModelWeightedGraphEdge(const void* record) noexcept : _record(record) {}

    public:
        /// The node index of the from endpoint.
        std::uint32_t from() const noexcept;
        /// The node index of the to endpoint.
        std::uint32_t to() const noexcept;
        /// The weight.
        int weight() const noexcept;
        /// The local index of the Boolean selector.
        std::uint32_t selector() const noexcept;
    };

    /// How the root of a ModelRootedGraphRecord is given.
    enum class ModelGraphTerminalKind : unsigned char {
        /// An integer variable whose value is the node plus the offset.
        Variable,
        /// A zero-based node index.
        Literal,
        /// No fixed root: any selected node.
        Free
    };

    /**
     * Accessor of one reachable or tree record, the dreachable or dtree form
     * when directed().
     *
     * In every graph record, edge endpoints and constant terminals are
     * zero-based node indexes, and a variable terminal with value v names
     * node v - offset().
     */
    class GECODE_MODEL_EXPORT ModelRootedGraphRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelRootedGraphRecord(const void* record) noexcept : _record(record) {}

    public:
        /// Whether the record is the directed form.
        bool directed() const noexcept;
        /// How the root is given.
        ModelGraphTerminalKind root_kind() const noexcept;
        /// The root variable or node index by root_kind(); zero when Free.
        std::uint32_t root() const noexcept;
        /// The node number of index 0 in the values of variable terminals.
        int offset() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /**
     * Inspection of the reachable and dreachable records during a pass
     * callback.
     */
    class GECODE_MODEL_EXPORT ModelReachability {
    public:
        /// The reachable and dreachable records of the callback's entry
        /// operations.
        static ModelPassRecords<ModelRootedGraphRecord> records(const ModelPassContext&);
        /// Return the Boolean node selectors of record \a record.
        static std::span<const std::uint32_t> nodes(const ModelPassContext&, std::size_t record);
        /// Return the edges of record \a record.
        static ModelRecordView<ModelGraphEdge> edges(const ModelPassContext&, std::size_t record);
    };

    /// Inspection of the tree and dtree records during a pass callback.
    class GECODE_MODEL_EXPORT ModelTree {
    public:
        /// The tree and dtree records of the callback's entry operations.
        static ModelPassRecords<ModelRootedGraphRecord> records(const ModelPassContext&);
        /// Return the Boolean node selectors of record \a record.
        static std::span<const std::uint32_t> nodes(const ModelPassContext&, std::size_t record);
        /// Return the edges of record \a record.
        static ModelRecordView<ModelGraphEdge> edges(const ModelPassContext&, std::size_t record);
    };

    /**
     * Accessor of one weighted_spanning_tree record, the
     * d_weighted_spanning_tree form when directed(). Node indexes and
     * offset() are as in ModelRootedGraphRecord.
     *
     * An operand is a variable, or a constant that holds its value cast to
     * std::uint32_t when its constant predicate is true.
     */
    class GECODE_MODEL_EXPORT ModelWeightedTreeRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelWeightedTreeRecord(const void* record) noexcept : _record(record) {}

    public:
        /// The number of nodes.
        std::uint32_t node_count() const noexcept;
        /// Whether the record is the directed form.
        bool directed() const noexcept;
        /// The root of a directed record, or a node index when
        /// constant_root(); zero and constant when undirected.
        std::uint32_t root() const noexcept;
        /// Whether the root is a constant.
        bool constant_root() const noexcept;
        /// The total weight of the selected edges.
        std::uint32_t cost() const noexcept;
        /// Whether the cost is a constant.
        bool constant_cost() const noexcept;
        /// The node number of index 0 in the values of variable terminals.
        int offset() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /**
     * Inspection of the weighted spanning tree records during a pass
     * callback.
     */
    class GECODE_MODEL_EXPORT ModelWeightedTree {
    public:
        /// The weighted spanning tree records of the callback's entry
        /// operations.
        static ModelPassRecords<ModelWeightedTreeRecord> records(const ModelPassContext&);
        /// Return the edges of record \a record.
        static ModelRecordView<ModelWeightedGraphEdge> edges(const ModelPassContext&, std::size_t record);
    };

    /**
     * Accessor of one graph_path, dpath, bounded_path or bounded_dpath
     * record. Node indexes and offset() are as in ModelRootedGraphRecord.
     *
     * An operand is a variable, or a constant that holds its value cast to
     * std::uint32_t when its constant predicate is true; a constant source
     * or sink is a node index.
     */
    class GECODE_MODEL_EXPORT ModelGraphPathRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelGraphPathRecord(const void* record) noexcept : _record(record) {}

    public:
        /// Whether the record is the directed form.
        bool directed() const noexcept;
        /// Whether the edges have weights, as for bounded_path.
        bool weighted() const noexcept;
        /// The source of the path.
        std::uint32_t source() const noexcept;
        /// Whether the source is a constant.
        bool constant_source() const noexcept;
        /// The sink of the path.
        std::uint32_t sink() const noexcept;
        /// Whether the sink is a constant.
        bool constant_sink() const noexcept;
        /// The total weight of a weighted path; the constant zero otherwise.
        std::uint32_t cost() const noexcept;
        /// Whether the cost is a constant.
        bool constant_cost() const noexcept;
        /// The node number of index 0 in the values of variable terminals.
        int offset() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the graph path records during a pass callback.
    class GECODE_MODEL_EXPORT ModelGraphPath {
    public:
        /// The graph path records of the callback's entry operations.
        static ModelPassRecords<ModelGraphPathRecord> records(const ModelPassContext&);
        /// Return the Boolean node selectors of record \a record.
        static std::span<const std::uint32_t> nodes(const ModelPassContext&, std::size_t record);
        /**
         * Return the edges of an unweighted record \a record, and an empty
         * view for a weighted one.
         */
        static ModelRecordView<ModelGraphEdge> edges(const ModelPassContext&, std::size_t record);
        /**
         * Return the edges of a weighted record \a record, and an empty view
         * for an unweighted one.
         */
        static ModelRecordView<ModelWeightedGraphEdge> weighted_edges(const ModelPassContext&, std::size_t record);
    };

    /**
     * Accessor of one steiner or dsteiner record. Node indexes and offset()
     * are as in ModelRootedGraphRecord.
     *
     * An operand is a variable, or a constant that holds its value cast to
     * std::uint32_t when its constant predicate is true.
     */
    class GECODE_MODEL_EXPORT ModelSteinerRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelSteinerRecord(const void* record) noexcept : _record(record) {}

    public:
        /// Whether the record is the directed form.
        bool directed() const noexcept;
        /// The root of a directed record, or a node index when
        /// constant_root(); zero and constant when undirected.
        std::uint32_t root() const noexcept;
        /// Whether the root is a constant.
        bool constant_root() const noexcept;
        /// The total weight of the selected edges.
        std::uint32_t cost() const noexcept;
        /// Whether the cost is a constant.
        bool constant_cost() const noexcept;
        /// The node number of index 0 in the values of variable terminals.
        int offset() const noexcept;
        /// The propagation level.
        IntPropLevel ipl() const noexcept;
    };

    /// Inspection of the Steiner tree records during a pass callback.
    class GECODE_MODEL_EXPORT ModelSteiner {
    public:
        /// The Steiner tree records of the callback's entry operations.
        static ModelPassRecords<ModelSteinerRecord> records(const ModelPassContext&);
        /// Return the Boolean node selectors of record \a record.
        static std::span<const std::uint32_t> nodes(const ModelPassContext&, std::size_t record);
        /// Return the edges of record \a record.
        static ModelRecordView<ModelWeightedGraphEdge> edges(const ModelPassContext&, std::size_t record);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
