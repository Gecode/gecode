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

#include <cassert>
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

        struct CliqueCandidate {
            Pool<CliqueTerm> terms;
            Pool<std::size_t> operations;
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
            /// The adjacency of the \a vertex_count vertices joined by \a edges:
            /// pairs of distinct vertex numbers, numbered from \a edge_first.
            template <class Edges>
            CliqueAdjacency(std::size_t vertex_count, const Edges& edges, std::size_t edge_first)
                : _first(vertex_count + 1, 0), _neighbors(2 * edges.size()) {
                for (const auto& edge : edges) {
                    ++_first[edge.first + 1];
                    ++_first[edge.second + 1];
                }
                for (std::size_t v = 0; v < vertex_count; v++)
                    _first[v + 1] += _first[v];
                Pool<std::size_t> next(_first.begin(), _first.end() - 1);
                for (std::size_t i = 0; i < edges.size(); i++) {
                    _neighbors[next[edges[i].first]++] = {edges[i].second, edge_first + i};
                    _neighbors[next[edges[i].second]++] = {edges[i].first, edge_first + i};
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

        bool
        same_candidate(const CliqueCandidate& a, const CliqueCandidate& b) noexcept {
            return a.ipl == b.ipl && a.terms == b.terms && a.operations == b.operations;
        }

        struct CliqueBuilder {
            Pool<std::size_t> vertices;
            Pool<std::int64_t> offsets;
            Pool<std::size_t> operations;
        };

        /// Insert \a value into \a elements before position \a position.
        template <class T>
        void
        insert_at(Pool<T>& elements, std::size_t position, T value) {
            elements.push_back(value);
            std::rotate(elements.begin() + position, elements.end() - 1, elements.end());
        }

        bool
        add_clique_vertex(CliqueBuilder& clique, std::size_t vertex, const Pool<std::uint32_t>& variables,
                          const CliqueAdjacency& adjacency, const Pool<CliqueEdge>& edges,
                          std::size_t* probes_left = nullptr) {
            std::int64_t offset = 0;
            const std::size_t operation_count = clique.operations.size();
            for (std::size_t i = 0; i < clique.vertices.size(); i++) {
                if (probes_left) {
                    if (!*probes_left) {
                        clique.operations.truncate(operation_count);
                        return false;
                    }
                    --*probes_left;
                }
                const std::size_t edge_index = clique_edge(adjacency, clique.vertices[i], vertex);
                if (edge_index == std::numeric_limits<std::size_t>::max()) {
                    clique.operations.truncate(operation_count);
                    return false;
                }
                const auto& edge = edges[edge_index];
                const std::int64_t delta = variables[clique.vertices[i]] == edge.first ? edge.delta : -edge.delta;
                const std::int64_t candidate_offset = clique.offsets[i] + delta;
                if (i == 0) {
                    offset = candidate_offset;
                } else if (offset != candidate_offset) {
                    clique.operations.truncate(operation_count);
                    return false;
                }
                clique.operations.push_back(edge.operation);
            }
            const std::size_t position =
                static_cast<std::size_t>(std::ranges::lower_bound(clique.vertices, vertex) - clique.vertices.begin());
            insert_at(clique.vertices, position, vertex);
            insert_at(clique.offsets, position, offset);
            return true;
        }

        bool
        finish_candidate(const ModelDetail::Store& s, const CliqueBuilder& clique, const Pool<std::uint32_t>& variables,
                         unsigned char ipl, Pool<CliqueCandidate>& candidates) {
            CliqueCandidate candidate;
            candidate.ipl = ipl;
            candidate.terms.reserve(clique.vertices.size());
            candidate.operations = clique.operations;
            std::int64_t shift_min = std::numeric_limits<std::int64_t>::min() / 2;
            std::int64_t shift_max = std::numeric_limits<std::int64_t>::max() / 2;
            for (std::size_t i = 0; i < clique.vertices.size(); i++) {
                const auto& domain = s.int_domains[variables[clique.vertices[i]]];
                const std::int64_t allowed_min =
                    std::max<std::int64_t>(Int::Limits::min, static_cast<std::int64_t>(Int::Limits::min) - domain.min);
                const std::int64_t allowed_max =
                    std::min<std::int64_t>(Int::Limits::max, static_cast<std::int64_t>(Int::Limits::max) - domain.max);
                shift_min = std::max(shift_min, allowed_min - clique.offsets[i]);
                shift_max = std::min(shift_max, allowed_max - clique.offsets[i]);
            }
            if (shift_min > shift_max)
                return false;
            const std::int64_t shift = shift_min > 0 ? shift_min : (shift_max < 0 ? shift_max : 0);
            for (std::size_t i = 0; i < clique.vertices.size(); i++)
                candidate.terms.push_back({variables[clique.vertices[i]], static_cast<int>(clique.offsets[i] + shift)});
            std::ranges::sort(candidate.terms);
            std::ranges::sort(candidate.operations);
            candidates.push_back(std::move(candidate));
            return true;
        }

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

        /**
         * Add the clique candidates among edges[first,end), which share one
         * segment and propagation level, to \a candidates. A complete
         * component yields itself; an incomplete one yields deterministic
         * greedy maximal cliques under a budget of \a probes_per_edge probes
         * per edge, and at least 64.
         */
        void
        add_group_candidates(const ModelDetail::Store& s, const Pool<CliqueEdge>& edges, std::size_t first,
                             std::size_t end, const ModelDetail::DistinctCliqueSettings& settings,
                             Pool<CliqueCandidate>& candidates) {
            Pool<std::uint32_t> variables;
            variables.reserve((end - first) * 2);
            for (std::size_t i = first; i < end; i++) {
                variables.push_back(edges[i].first);
                variables.push_back(edges[i].second);
            }
            std::ranges::sort(variables);
            variables.truncate(static_cast<std::size_t>(std::ranges::unique(variables).begin() - variables.begin()));
            auto vertex_of = [&](std::uint32_t variable) {
                return static_cast<std::size_t>(std::ranges::lower_bound(variables, variable) - variables.begin());
            };
            struct VertexPair {
                std::size_t first, second;
            };
            Pool<VertexPair> vertex_pairs;
            vertex_pairs.reserve(end - first);
            for (std::size_t i = first; i < end; i++)
                vertex_pairs.push_back({vertex_of(edges[i].first), vertex_of(edges[i].second)});
            const CliqueAdjacency adjacency(variables.size(), vertex_pairs, first);

            const unsigned char ipl = edges[first].ipl;
            Pool<unsigned char> visited(variables.size(), 0);
            for (std::size_t seed = 0; seed < variables.size(); seed++) {
                if (visited[seed])
                    continue;
                Pool<std::size_t> component{seed};
                visited[seed] = 1;
                for (std::size_t head = 0; head < component.size(); head++)
                    for (const auto& neighbor : adjacency[component[head]])
                        if (!visited[neighbor.vertex]) {
                            visited[neighbor.vertex] = 1;
                            component.push_back(neighbor.vertex);
                        }
                std::ranges::sort(component);
                if (component.size() < settings.min_size)
                    continue;
                const bool complete = std::ranges::all_of(
                    component, [&](std::size_t vertex) { return adjacency[vertex].size() == component.size() - 1; });
                if (complete) {
                    const std::size_t edge_index = clique_edge(adjacency, component[0], component[1]);
                    CliqueBuilder clique{
                        {component[0], component[1]}, {0, edges[edge_index].delta}, {edges[edge_index].operation}};
                    bool valid = true;
                    for (std::size_t i = 2; i < component.size(); i++)
                        if (!add_clique_vertex(clique, component[i], variables, adjacency, edges)) {
                            valid = false;
                            break;
                        }
                    if (valid)
                        (void)finish_candidate(s, clique, variables, ipl, candidates);
                    continue;
                }

                Pool<std::size_t> component_edges;
                for (std::size_t vertex : component)
                    for (const auto& neighbor : adjacency[vertex])
                        if (vertex < neighbor.vertex)
                            component_edges.push_back(neighbor.edge);
                std::ranges::sort(component_edges);

                const std::size_t probes_per_edge = settings.probes_per_edge;
                const std::size_t probe_budget =
                    component_edges.size() > std::numeric_limits<std::size_t>::max() / probes_per_edge
                        ? std::numeric_limits<std::size_t>::max()
                        : component_edges.size() * probes_per_edge;
                std::size_t probes_left = std::max<std::size_t>(64, probe_budget);
                for (std::size_t edge_index : component_edges) {
                    if (!probes_left)
                        break;
                    const std::size_t a = vertex_of(edges[edge_index].first);
                    const std::size_t b = vertex_of(edges[edge_index].second);
                    CliqueBuilder clique{{a, b}, {0, edges[edge_index].delta}, {edges[edge_index].operation}};
                    for (std::size_t vertex : component) {
                        if (std::ranges::binary_search(clique.vertices, vertex))
                            continue;
                        (void)add_clique_vertex(clique, vertex, variables, adjacency, edges, &probes_left);
                    }
                    if (clique.vertices.size() >= settings.min_size)
                        (void)finish_candidate(s, clique, variables, ipl, candidates);
                }
            }
        }

        /// Return the clique candidates of \a edges with at least the minimum
        /// size of \a settings in terms, largest first and without repeats.
        Pool<CliqueCandidate>
        clique_candidates(const ModelDetail::Store& s, const Pool<CliqueEdge>& edges,
                          const ModelDetail::DistinctCliqueSettings& settings) {
            Pool<CliqueCandidate> candidates;
            for (std::size_t group_first = 0; group_first < edges.size();) {
                std::size_t group_end = group_first + 1;
                while (group_end < edges.size() && edges[group_end].segment == edges[group_first].segment &&
                       edges[group_end].ipl == edges[group_first].ipl)
                    ++group_end;
                add_group_candidates(s, edges, group_first, group_end, settings, candidates);
                group_first = group_end;
            }
            std::ranges::sort(candidates, [](const CliqueCandidate& a, const CliqueCandidate& b) {
                if (a.terms.size() != b.terms.size())
                    return a.terms.size() > b.terms.size();
                if (a.terms != b.terms)
                    return std::ranges::lexicographical_compare(a.terms, b.terms);
                return std::ranges::lexicographical_compare(a.operations, b.operations);
            });
            candidates.truncate(
                static_cast<std::size_t>(std::ranges::unique(candidates, same_candidate).begin() - candidates.begin()));
            return candidates;
        }

        /// Cliques chosen for replacement and where they go in the stream.
        struct CliqueSelection {
            Pool<CliqueCandidate> cliques;
            /// Whether each operation is a replaced disequality.
            Pool<unsigned char> removed;
            /// The clique posted before each operation, or absent.
            Pool<std::uint32_t> insertion;
        };

        /// Greedily select the \a candidates, in order, whose disequalities no
        /// earlier selection replaces, among \a operation_count operations.
        CliqueSelection
        select_disjoint_cliques(Pool<CliqueCandidate> candidates, std::size_t operation_count) {
            CliqueSelection selection{
                {}, Pool<unsigned char>(operation_count, 0), Pool<std::uint32_t>(operation_count, absent)};
            for (CliqueCandidate& candidate : candidates) {
                if (std::ranges::any_of(candidate.operations,
                                        [&](std::size_t operation) { return selection.removed[operation] != 0; }))
                    continue;
                const auto selected_index = static_cast<std::uint32_t>(selection.cliques.size());
                for (std::size_t operation : candidate.operations)
                    selection.removed[operation] = 1;
                selection.insertion[candidate.operations.front()] = selected_index;
                selection.cliques.push_back(std::move(candidate));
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
        // The public setters reject smaller values.
        assert(settings.min_size >= 2 && settings.probes_per_edge >= 1);
        const auto edges = disequality_edges(s);
        auto candidates = clique_candidates(s, edges, settings);
        if (candidates.empty())
            return;
        const auto selection = select_disjoint_cliques(std::move(candidates), s.operations.size());
        splice_cliques(s, selection);
        report.distinct_cliques += static_cast<std::uint32_t>(selection.cliques.size());
        for (const auto& clique : selection.cliques)
            report.replaced_disequalities += static_cast<std::uint32_t>(clique.operations.size());
    }

} // namespace Gecode

// STATISTICS: model-any
