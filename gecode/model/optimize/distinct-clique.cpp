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
#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/store.hpp>
#include <gecode/model/model-internal.hpp>

#include <compare>
#include <limits>
#include <utility>

namespace Gecode {

    namespace {

        using ModelDetail::Pool;

        constexpr std::uint32_t absent = std::numeric_limits<std::uint32_t>::max();

        struct CliqueTerm {
            std::uint32_t variable;
            int offset;
            auto operator<=>(const CliqueTerm& other) const = default;
        };

        struct CliqueEdge {
            std::uint32_t first, second;
            int delta;
            std::size_t operation;
            std::uint32_t segment;
            unsigned char ipl;
        };

        struct Clique {
            Pool<CliqueTerm> terms;
            unsigned char ipl;
        };

        bool
        disequality_edge(const ModelDetail::Store& s, const ModelDetail::Operation& operation,
                         std::size_t operation_index, std::uint32_t segment, CliqueEdge& edge) {
            if (operation.kind != ModelDetail::OperationKind::Linear)
                return false;
            const auto& record = s.linears[operation.index];
            if (record.relation != std::to_underlying(IRT_NQ) || record.count != 2)
                return false;
            const auto& a = s.linear_terms[record.first];
            const auto& b = s.linear_terms[record.first + 1];
            const ModelDetail::LinearTerm* positive = nullptr;
            const ModelDetail::LinearTerm* negative = nullptr;
            if (a.coefficient == 1 && b.coefficient == -1) {
                positive = &a;
                negative = &b;
            } else if (a.coefficient == -1 && b.coefficient == 1) {
                positive = &b;
                negative = &a;
            } else {
                return false;
            }
            if (positive->variable == negative->variable)
                return false;

            // positive != negative + right.  Remove the irrelevant common offset
            // by anchoring the lower-numbered variable at zero.
            const std::int64_t right = record.right;
            std::uint32_t first, second;
            std::int64_t delta;
            if (positive->variable < negative->variable) {
                first = positive->variable;
                second = negative->variable;
                delta = right;
            } else {
                first = negative->variable;
                second = positive->variable;
                delta = -right;
            }
            if (delta < Int::Limits::min || delta > Int::Limits::max)
                return false;
            edge = {first, second, static_cast<int>(delta), operation_index, segment, record.ipl};
            return true;
        }

        /// The vertices that an edge joins.
        struct CliqueEnds {
            std::size_t first, second;
        };

        /// A vertex adjacent through edge number \a edge.
        struct CliqueNeighbor {
            std::size_t vertex, edge;
        };

        /// The neighbors of each vertex, by increasing vertex.
        class CliqueAdjacency {
            /// Where the neighbors of each vertex start, then the neighbor count.
            Pool<std::size_t> _first;
            Pool<CliqueNeighbor> _neighbors;

        public:
            /// The adjacency of the \a vertex_count vertices joined by \a edges.
            CliqueAdjacency(std::size_t vertex_count, const Pool<CliqueEnds>& edges)
                : _first(vertex_count + 1, 0), _neighbors(2 * edges.size()) {
                for (const auto& edge : edges) {
                    ++_first[edge.first + 1];
                    ++_first[edge.second + 1];
                }
                for (std::size_t v = 0; v < vertex_count; v++)
                    _first[v + 1] += _first[v];
                Pool<std::size_t> next(_first.begin(), _first.end() - 1);
                for (std::size_t i = 0; i < edges.size(); i++) {
                    _neighbors[next[edges[i].first]++] = {edges[i].second, i};
                    _neighbors[next[edges[i].second]++] = {edges[i].first, i};
                }
                for (std::size_t v = 0; v < vertex_count; v++)
                    std::sort(_neighbors.begin() + _first[v], _neighbors.begin() + _first[v + 1],
                              [](const CliqueNeighbor& x, const CliqueNeighbor& y) {
                                  return x.vertex != y.vertex ? x.vertex < y.vertex : x.edge < y.edge;
                              });
            }
            std::span<const CliqueNeighbor>
            operator[](std::size_t vertex) const noexcept {
                return std::span<const CliqueNeighbor>(_neighbors.data() + _first[vertex],
                                                       _first[vertex + 1] - _first[vertex]);
            }
        };

        std::size_t
        clique_edge(const CliqueAdjacency& adjacency, std::size_t a, std::size_t b) noexcept {
            const auto neighbors = adjacency[a];
            const auto found = std::ranges::lower_bound(neighbors, b, {}, &CliqueNeighbor::vertex);
            return found != neighbors.end() && found->vertex == b ? found->edge
                                                                  : std::numeric_limits<std::size_t>::max();
        }

        /// Cliques chosen for replacement and where they go in the stream.
        struct CliqueSelection {
            Pool<Clique> cliques;
            /// Whether each operation is a replaced disequality.
            Pool<unsigned char> removed;
            /// The clique posted before each operation, or absent.
            Pool<std::uint32_t> insertion;
        };

        /**
         * Return the disequality edges x != y + delta of \a s, ordered by
         * barrier segment, propagation level, endpoints and delta. Edges with
         * a parallel edge are dropped: replacing just one would not be a
         * replacement, while removing all could discard a stronger IPL.
         */
        Pool<CliqueEdge>
        disequality_edges(const ModelDetail::Store& s) {
            Pool<CliqueEdge> edges;
            std::uint32_t segment = 0;
            for (std::size_t oi = 0; oi < s.operations.size(); oi++) {
                const auto& operation = s.operations[oi];
                CliqueEdge edge;
                if (disequality_edge(s, operation, oi, segment, edge))
                    edges.push_back(edge);
                if (ModelDetail::is_rewrite_barrier(s, operation))
                    ++segment;
            }
            std::ranges::sort(edges, [](const CliqueEdge& a, const CliqueEdge& b) {
                if (a.segment != b.segment)
                    return a.segment < b.segment;
                if (a.ipl != b.ipl)
                    return a.ipl < b.ipl;
                if (a.first != b.first)
                    return a.first < b.first;
                if (a.second != b.second)
                    return a.second < b.second;
                if (a.delta != b.delta)
                    return a.delta < b.delta;
                return a.operation < b.operation;
            });
            std::size_t single_edges = 0;
            for (std::size_t first = 0; first < edges.size();) {
                std::size_t end = first + 1;
                while (end < edges.size() && edges[end].segment == edges[first].segment &&
                       edges[end].ipl == edges[first].ipl && edges[end].first == edges[first].first &&
                       edges[end].second == edges[first].second)
                    ++end;
                if (end == first + 1)
                    edges[single_edges++] = edges[first];
                first = end;
            }
            edges.truncate(single_edges);
            return edges;
        }

        /// Return the variables of \a edges in increasing order.
        Pool<std::uint32_t>
        edge_variables(const Pool<CliqueEdge>& edges) {
            Pool<std::uint32_t> variables;
            variables.reserve(edges.size() * 2);
            for (const auto& edge : edges) {
                variables.push_back(edge.first);
                variables.push_back(edge.second);
            }
            std::ranges::sort(variables);
            variables.truncate(static_cast<std::size_t>(std::ranges::unique(variables).begin() - variables.begin()));
            return variables;
        }

        /// Return the position of \a variable in the increasing \a variables.
        std::size_t
        position(const Pool<std::uint32_t>& variables, std::uint32_t variable) {
            return static_cast<std::size_t>(std::ranges::lower_bound(variables, variable) - variables.begin());
        }

        /// Return the positions in \a variables of the ends of each of \a edges.
        Pool<CliqueEnds>
        edge_ends(const Pool<CliqueEdge>& edges, const Pool<std::uint32_t>& variables) {
            Pool<CliqueEnds> ends;
            ends.reserve(edges.size());
            for (const auto& edge : edges)
                ends.push_back({position(variables, edge.first), position(variables, edge.second)});
            return ends;
        }

        /**
         * Selects edge-disjoint cliques among edges that share one segment
         * and propagation level. An edge seeds a greedy maximal clique, grown
         * from the common neighbors of its ends. Rounds of decreasing size
         * prefer large cliques: a round selects the cliques of at least its
         * size, and the largest one below it sets the size of the next round.
         */
        class CliqueSearch {
        public:
            /// Search among edges[first,end) of \a s.
            CliqueSearch(const ModelDetail::Store& s, const Pool<CliqueEdge>& edges, std::size_t first, std::size_t end,
                         CliqueSelection& selection)
                : s(s), edges(edges.begin() + first, edges.begin() + end), selection(selection),
                  variables(edge_variables(this->edges)), ends(edge_ends(this->edges, variables)),
                  adjacency(variables.size(), ends), state(this->edges.size(), 0) {}

            /// Select cliques of at least \a min_size variables.
            void
            run(std::size_t min_size) {
                std::size_t size = std::numeric_limits<std::size_t>::max();
                for (std::uint32_t round = 1; size > min_size; round++)
                    size =
                        std::max(min_size, std::min(select(size, round, round_probes * edges.size()), size - size / 4));
                (void)select(min_size, absent - 1, std::numeric_limits<std::size_t>::max());
            }

        private:
            /// A vertex of a clique, whose term is its variable plus \a offset.
            struct Vertex {
                std::size_t vertex;
                std::int64_t offset;
            };
            /// Probes per edge of a round that prefers large cliques. Edges that
            /// such a round leaves are searched in a later one.
            static constexpr std::size_t round_probes = 8;
            /// State of an edge that a selected clique replaces.
            static constexpr std::uint32_t replaced = absent;

            const ModelDetail::Store& s;
            const Pool<CliqueEdge> edges;
            CliqueSelection& selection;
            /// The variable of each vertex, increasing.
            const Pool<std::uint32_t> variables;
            const Pool<CliqueEnds> ends;
            const CliqueAdjacency adjacency;
            /// The last round that searched each edge, or replaced.
            Pool<std::uint32_t> state;
            /// The clique of the current seed and its remaining candidates.
            Pool<Vertex> clique, rest;
            std::size_t probes = 0;

            /// Select cliques of at least \a size vertices within
            /// \a probe_limit probes; return the largest smaller size seen.
            std::size_t
            select(std::size_t size, std::uint32_t round, std::size_t probe_limit) {
                std::size_t next = 0;
                probes = 0;
                for (std::size_t seed = 0; seed < edges.size() && probes < probe_limit; seed++) {
                    if (state[seed] >= round)
                        continue;
                    grow(seed);
                    const bool large = clique.size() >= size;
                    if (!large)
                        next = std::max(next, clique.size());
                    mark(large ? replaced : round);
                }
                return next;
            }

            /// Grow the clique of edge \a seed over the edges not replaced.
            void
            grow(std::size_t seed) {
                clique.clear();
                clique.push_back({ends[seed].first, 0});
                clique.push_back({ends[seed].second, edges[seed].delta});
                if (adjacency[clique[0].vertex].size() > adjacency[clique[1].vertex].size())
                    std::swap(clique[0], clique[1]);
                rest.clear();
                for (const auto& neighbor : adjacency[clique[0].vertex])
                    if (state[neighbor.edge] != replaced)
                        rest.push_back({neighbor.vertex, offset_across(neighbor.edge, clique[0])});
                keep_adjacent(0, clique[1]);
                for (std::size_t i = 0; i < rest.size(); i++) {
                    clique.push_back(rest[i]);
                    keep_adjacent(i + 1, rest[i]);
                }
            }

            /// Return the offset that edge \a edge from \a x requires of its
            /// other end.
            std::int64_t
            offset_across(std::size_t edge, const Vertex& x) const {
                return x.vertex == ends[edge].first ? x.offset + edges[edge].delta : x.offset - edges[edge].delta;
            }

            /// Keep the vertices of rest from position \a from on that an edge
            /// joins to \a x with their offset.
            void
            keep_adjacent(std::size_t from, const Vertex x) {
                probes += rest.size() - from + 1;
                std::size_t kept = from;
                auto neighbors = adjacency[x.vertex];
                for (std::size_t i = from; i < rest.size() && !neighbors.empty(); i++) {
                    // Gallop, as the next neighbor is near when rest is dense.
                    std::size_t bound = 1;
                    while (bound < neighbors.size() && neighbors[bound].vertex <= rest[i].vertex)
                        bound *= 2;
                    const auto window = neighbors.subspan(bound / 2, std::min(bound, neighbors.size()) - bound / 2);
                    const auto found = std::ranges::lower_bound(window, rest[i].vertex, {}, &CliqueNeighbor::vertex);
                    neighbors = neighbors.subspan(bound / 2 + static_cast<std::size_t>(found - window.begin()));
                    if (!neighbors.empty() && neighbors.front().vertex == rest[i].vertex &&
                        state[neighbors.front().edge] != replaced &&
                        offset_across(neighbors.front().edge, x) == rest[i].offset)
                        rest[kept++] = rest[i];
                }
                rest.truncate(kept);
            }

            /// Set the state of the clique's edges to \a value, and select the
            /// clique when that is replaced.
            void
            mark(std::uint32_t value) {
                const bool select = value == replaced && add_clique();
                std::size_t first = std::numeric_limits<std::size_t>::max();
                for (std::size_t i = 0; i < clique.size(); i++)
                    for (std::size_t j = 0; j < i; j++) {
                        const std::size_t edge = clique_edge(adjacency, clique[i].vertex, clique[j].vertex);
                        state[edge] = value;
                        if (select) {
                            selection.removed[edges[edge].operation] = 1;
                            first = std::min(first, edges[edge].operation);
                        }
                    }
                if (select)
                    selection.insertion[first] = static_cast<std::uint32_t>(selection.cliques.size() - 1);
            }

            /// Append the clique to the selection, shifting its offsets into
            /// range; return false when no shift fits.
            bool
            add_clique() {
                std::int64_t shift_min = std::numeric_limits<std::int64_t>::min() / 2;
                std::int64_t shift_max = std::numeric_limits<std::int64_t>::max() / 2;
                for (const auto& [vertex, offset] : clique) {
                    const auto& domain = s.int_domains[variables[vertex]];
                    const std::int64_t allowed_min = std::max<std::int64_t>(
                        Int::Limits::min, static_cast<std::int64_t>(Int::Limits::min) - domain.min);
                    const std::int64_t allowed_max = std::min<std::int64_t>(
                        Int::Limits::max, static_cast<std::int64_t>(Int::Limits::max) - domain.max);
                    shift_min = std::max(shift_min, allowed_min - offset);
                    shift_max = std::min(shift_max, allowed_max - offset);
                }
                if (shift_min > shift_max)
                    return false;
                const std::int64_t shift = shift_min > 0 ? shift_min : (shift_max < 0 ? shift_max : 0);
                auto& selected = selection.cliques.emplace_back();
                selected.ipl = edges[0].ipl;
                for (const auto& [vertex, offset] : clique)
                    selected.terms.push_back({variables[vertex], static_cast<int>(offset + shift)});
                std::ranges::sort(selected.terms);
                return true;
            }
        };

        /// Select the cliques of \a edges to replace in \a s.
        CliqueSelection
        select_cliques(const ModelDetail::Store& s, const Pool<CliqueEdge>& edges, std::size_t min_size) {
            CliqueSelection selection{
                {}, Pool<unsigned char>(s.operations.size(), 0), Pool<std::uint32_t>(s.operations.size(), absent)};
            for (std::size_t first = 0, end = 0; first < edges.size(); first = end) {
                while (end < edges.size() && edges[end].segment == edges[first].segment &&
                       edges[end].ipl == edges[first].ipl)
                    ++end;
                CliqueSearch(s, edges, first, end, selection).run(min_size);
            }
            return selection;
        }

        /**
         * Rebuild the stream of \a s: post each selected clique as a distinct
         * at its first disequality, drop the replaced disequalities and
         * compact the linear pools of the remaining linear operations.
         */
        void
        splice_cliques(ModelDetail::Store& s, const CliqueSelection& selection) {
            const auto old_terms = std::move(s.linear_terms);
            const auto old_linears = std::move(s.linears);
            const auto old_operations = std::move(s.operations);
            s.linear_terms.clear();
            s.linears.clear();
            s.operations.clear();
            const std::size_t removed_operations =
                static_cast<std::size_t>(std::count(selection.removed.begin(), selection.removed.end(), 1));
            s.operations.reserve(old_operations.size() - removed_operations + selection.cliques.size());
            for (std::size_t oi = 0; oi < old_operations.size(); oi++) {
                if (selection.insertion[oi] != absent) {
                    const auto& candidate = selection.cliques[selection.insertion[oi]];
                    if (candidate.terms.size() > std::numeric_limits<std::uint32_t>::max() - s.distinct_terms.size() ||
                        s.distincts.size() >= std::numeric_limits<std::uint32_t>::max())
                        throw ModelLimitExceeded("Model::compile: distinct clique record index exhausted");
                    const std::uint32_t first = static_cast<std::uint32_t>(s.distinct_terms.size());
                    for (const CliqueTerm& term : candidate.terms)
                        s.distinct_terms.push_back({term.variable, term.offset});
                    const std::uint32_t index = static_cast<std::uint32_t>(s.distincts.size());
                    s.distincts.push_back(
                        {first, static_cast<std::uint32_t>(candidate.terms.size()), candidate.ipl, 0});
                    s.operations.push_back({index, ModelDetail::OperationKind::Distinct});
                }
                if (selection.removed[oi])
                    continue;
                ModelDetail::Operation operation = old_operations[oi];
                if (operation.kind == ModelDetail::OperationKind::Linear ||
                    operation.kind == ModelDetail::OperationKind::Reified) {
                    const std::uint32_t old_index = operation.kind == ModelDetail::OperationKind::Linear
                                                        ? operation.index
                                                        : s.core->reifications[operation.index].linear;
                    const auto& record = old_linears[old_index];
                    const std::uint32_t first = static_cast<std::uint32_t>(s.linear_terms.size());
                    s.linear_terms.append(old_terms.begin() + record.first,
                                          old_terms.begin() + record.first + record.count);
                    const std::uint32_t new_index = static_cast<std::uint32_t>(s.linears.size());
                    if (operation.kind == ModelDetail::OperationKind::Linear)
                        operation.index = new_index;
                    else
                        s.core->reifications[operation.index].linear = new_index;
                    s.linears.push_back({first, record.count, record.relation, record.ipl, record.right});
                }
                s.operations.push_back(operation);
            }
        }

    } // namespace

    /**
     * Replace cliques of pairwise disequalities x_i != x_j + d with one
     * distinct over offset terms. Cliques stay within barrier segments and
     * propagation levels.
     */
    void
    ModelDetail::ModelOptimizer::distinct_clique(Store& s, CompileDiagnostics& report,
                                                 const DistinctCliqueSettings& settings) {
        const auto edges = disequality_edges(s);
        const auto selection = select_cliques(s, edges, settings.min_size);
        if (selection.cliques.empty())
            return;
        splice_cliques(s, selection);
        report.distinct_cliques += static_cast<std::uint32_t>(selection.cliques.size());
        report.replaced_disequalities +=
            static_cast<std::uint32_t>(std::count(selection.removed.begin(), selection.removed.end(), 1));
    }

} // namespace Gecode

// STATISTICS: model-any
