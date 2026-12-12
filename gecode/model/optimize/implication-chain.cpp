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
#include <gecode/model/passes-internal.hpp>
#include <gecode/model/record-families.hpp>

#include <limits>

namespace Gecode {

    namespace {

        using ModelDetail::Pool;

        constexpr std::uint32_t absent = std::numeric_limits<std::uint32_t>::max();

        struct ImplicationEdge {
            std::uint32_t operation;
            std::uint32_t antecedent;
            std::uint32_t consequent;
            unsigned char ipl;
            unsigned char flags;
        };

        bool
        decode_implication(const ModelDetail::Store& s, std::uint32_t operation_index, ImplicationEdge& edge) {
            const auto& operation = s.operations[operation_index];
            if (operation.kind != ModelDetail::OperationKind::BoolConnective || !s.core ||
                operation.index >= s.core->connectives.size())
                return false;
            const auto& record = s.core->connectives[operation.index];
            const auto opcode = record.opcode;
            if ((opcode != ModelDetail::BoolConnectiveOpcode::LeftImp &&
                 opcode != ModelDetail::BoolConnectiveOpcode::RightImp) ||
                record.terminals != 4U || record.result != 1U)
                return false;
            edge = {operation_index, opcode == ModelDetail::BoolConnectiveOpcode::LeftImp ? record.right : record.left,
                    opcode == ModelDetail::BoolConnectiveOpcode::LeftImp ? record.left : record.right, record.ipl,
                    operation.flags};
            return true;
        }

        void
        compact_implications(ModelDetail::Store& s, const Pool<unsigned char>& removed,
                             const Pool<std::uint32_t>& replacement_consequent) {
            ModelDetail::Pool<ModelDetail::Operation> operations;
            ModelDetail::Pool<ModelDetail::BoolConnectiveRecord> connectives;
            operations.reserve(s.operations.size());
            connectives.reserve(s.core->connectives.size());
            for (std::uint32_t oi = 0; oi < s.operations.size(); oi++) {
                if (removed[oi])
                    continue;
                auto operation = s.operations[oi];
                if (operation.kind == ModelDetail::OperationKind::BoolConnective) {
                    auto record = s.core->connectives[operation.index];
                    if (replacement_consequent[oi] != absent) {
                        if (record.opcode == ModelDetail::BoolConnectiveOpcode::LeftImp)
                            record.left = replacement_consequent[oi];
                        else
                            record.right = replacement_consequent[oi];
                    }
                    operation.index = static_cast<std::uint32_t>(connectives.size());
                    connectives.push_back(record);
                }
                operations.push_back(operation);
            }
            s.operations.swap(operations);
            s.core->connectives.swap(connectives);
        }

        /// Implication edges and the intermediary Booleans that chains pass
        /// through, each with one incoming and one outgoing edge.
        struct ImplicationGraph {
            Pool<ImplicationEdge> edges;
            /// Barrier segment of each operation.
            Pool<std::uint32_t> segments;
            Pool<std::uint32_t> incoming_edge, outgoing_edge;
            Pool<unsigned char> intermediary;

            /// Whether edges \a a and \a b may join one chain.
            bool
            compatible(std::uint32_t a, std::uint32_t b) const {
                return edges[a].ipl == edges[b].ipl && edges[a].flags == edges[b].flags &&
                       segments[edges[a].operation] == segments[edges[b].operation];
            }
            /// Return the compatible edge before \a edge in its chain, or absent.
            std::uint32_t
            previous(std::uint32_t edge) const {
                const std::uint32_t variable = edges[edge].antecedent;
                if (!intermediary[variable])
                    return absent;
                const std::uint32_t prior = incoming_edge[variable];
                return compatible(prior, edge) ? prior : absent;
            }
            /// Return the compatible edge after \a edge in its chain, or absent.
            std::uint32_t
            next(std::uint32_t edge) const {
                const std::uint32_t variable = edges[edge].consequent;
                if (!intermediary[variable])
                    return absent;
                const std::uint32_t following = outgoing_edge[variable];
                return compatible(edge, following) ? following : absent;
            }
        };

        /**
         * Mark the Booleans of \a s that outside readers observe: retained
         * values, variable groups, custom and objective dependencies, and
         * outputs. Branch operands are marked while scanning the stream.
         */
        void
        mark_observable_booleans(const ModelDetail::Store& s, const ModelDetail::HandleMap* handles,
                                 Pool<unsigned char>& observable) {
            const std::size_t boolean_count = observable.size();
            if (s.bool_retained) {
                for (std::uint32_t variable = 0; variable < boolean_count; variable++)
                    if ((*s.bool_retained)[variable])
                        observable[variable] = 1;
            } else {
                std::ranges::fill(observable, 1);
            }

            if (s.variable_metadata)
                for (const auto& group : s.variable_metadata->groups)
                    if (group.type == ModelVariableType::Boolean)
                        for (std::uint32_t variable : group.variables)
                            if (variable < boolean_count)
                                observable[variable] = 1;
            if (s.custom)
                for (std::uint32_t index : s.custom->bool_dependencies) {
                    const std::uint32_t variable =
                        ModelDetail::pass_local_index(handles, ModelVariableType::Boolean, index);
                    if (variable < boolean_count)
                        observable[variable] = 1;
                }
            if (s.objective.custom)
                for (std::uint32_t index : s.objective.custom->booleans) {
                    const std::uint32_t variable =
                        ModelDetail::pass_local_index(handles, ModelVariableType::Boolean, index);
                    if (variable < boolean_count)
                        observable[variable] = 1;
                }
            if (s.output) {
                for (const auto& segment : s.output->segments)
                    if (segment.kind == ModelOutputKind::BoolScalar || segment.kind == ModelOutputKind::BoolArray)
                        for (std::uint32_t i = 0; i < segment.columns; i++)
                            if (segment.first + i < boolean_count)
                                observable[segment.first + i] = 1;
                for (const auto& callback : s.output->callback_records)
                    for (std::uint32_t i = 0; i < callback.bool_count; i++) {
                        const std::uint32_t variable =
                            ModelDetail::pass_local_index(handles, ModelVariableType::Boolean,
                                                          s.output->callback_dependencies[callback.bool_first + i]);
                        if (variable < boolean_count)
                            observable[variable] = 1;
                    }
            }
        }

    } // namespace

    void
    ModelDetail::ModelOptimizer::implication_chain(Store& s, const HandleMap* handles) {
        if (!s.core || s.operations.size() < 2 || s.bool_domains.empty())
            return;
        const std::size_t boolean_count = s.bool_domains.size();
        Pool<std::uint32_t> incidences(boolean_count, 0);
        Pool<std::uint32_t> incoming_count(boolean_count, 0);
        Pool<std::uint32_t> outgoing_count(boolean_count, 0);
        Pool<unsigned char> observable(boolean_count, 0);
        ImplicationGraph g;
        auto& edges = g.edges;
        g.incoming_edge.assign(boolean_count, absent);
        g.outgoing_edge.assign(boolean_count, absent);
        edges.reserve(s.operations.size());
        g.segments.resize(s.operations.size());
        std::uint32_t segment = 0;

        for (std::uint32_t oi = 0; oi < s.operations.size(); oi++) {
            const auto& operation = s.operations[oi];
            g.segments[oi] = segment;
            if (is_rewrite_barrier(s, operation))
                ++segment;
            // Raw forms that later legalization slots consume use their operands too.
            const auto scope = ModelDetail::operand_scope(operation.kind);
            if (scope == ModelDetail::OperandScope::Constraint || scope == ModelDetail::OperandScope::EarlyForm)
                ModelDetail::for_each_operand(
                    s, operation, [](std::uint32_t) {},
                    [&](std::uint32_t variable) {
                        if (variable < boolean_count)
                            ++incidences[variable];
                    },
                    [](std::uint32_t) {}, [](std::uint32_t) {});
            if (operation.kind == ModelDetail::OperationKind::BoolBranch) {
                const auto& branch = s.bool_branches[operation.index];
                for (std::uint32_t i = 0; i < branch.count; i++)
                    observable[s.bool_branch_variables[branch.first + i]] = 1;
            }
            ImplicationEdge edge;
            if (!decode_implication(s, oi, edge))
                continue;
            if (edge.antecedent >= boolean_count || edge.consequent >= boolean_count)
                continue;
            const std::uint32_t ei = static_cast<std::uint32_t>(edges.size());
            edges.push_back(edge);
            if (++outgoing_count[edge.antecedent] == 1)
                g.outgoing_edge[edge.antecedent] = ei;
            if (++incoming_count[edge.consequent] == 1)
                g.incoming_edge[edge.consequent] = ei;
        }
        if (edges.size() < 2)
            return;

        mark_observable_booleans(s, handles, observable);

        g.intermediary.assign(boolean_count, 0);
        bool has_intermediary = false;
        for (std::uint32_t variable = 0; variable < boolean_count; variable++) {
            const bool eligible = s.bool_domains[variable].min == 0 && s.bool_domains[variable].max == 1 &&
                                  incoming_count[variable] == 1 && outgoing_count[variable] == 1 &&
                                  incidences[variable] == 2 && !observable[variable];
            g.intermediary[variable] = static_cast<unsigned char>(eligible);
            has_intermediary |= eligible;
        }
        if (!has_intermediary)
            return;

        Pool<unsigned char> cyclic(edges.size(), 0);
        Pool<unsigned char> cycle_done(edges.size(), 0);
        Pool<std::uint32_t> cycle_generation(edges.size(), 0);
        std::uint32_t cycle_run = 0;
        for (std::uint32_t seed = 0; seed < edges.size(); seed++) {
            if (cycle_done[seed])
                continue;
            ++cycle_run;
            Pool<std::uint32_t> trail;
            std::uint32_t edge = seed;
            while (edge != absent && !cycle_done[edge] && cycle_generation[edge] != cycle_run) {
                cycle_generation[edge] = cycle_run;
                trail.push_back(edge);
                const std::uint32_t variable = edges[edge].consequent;
                edge = g.intermediary[variable] ? g.outgoing_edge[variable] : absent;
            }
            if (edge != absent && cycle_generation[edge] == cycle_run) {
                auto* const first = std::ranges::find(trail, edge);
                for (auto* i = first; i != trail.end(); ++i)
                    cyclic[*i] = 1;
            }
            for (std::uint32_t visited : trail)
                cycle_done[visited] = 1;
        }

        Pool<unsigned char> processed = cyclic;
        Pool<std::uint32_t> generation(edges.size(), 0);
        Pool<unsigned char> removed(s.operations.size(), 0);
        Pool<std::uint32_t> replacement(s.operations.size(), absent);
        std::uint32_t current_generation = 0;
        bool changed = false;
        for (std::uint32_t seed = 0; seed < edges.size(); seed++) {
            if (processed[seed])
                continue;
            // Walk back over compatible links to the first edge of the chain of
            // seed. Edges on intermediary cycles are processed above, so the walk
            // ends; the forward walk then folds the chain into its first edge,
            // which takes the consequent of the last.
            ++current_generation;
            std::uint32_t start = seed;
            Pool<std::uint32_t> backward;
            for (;;) {
                if (generation[start] == current_generation) {
                    for (std::uint32_t edge : backward)
                        processed[edge] = 1;
                    start = absent;
                    break;
                }
                generation[start] = current_generation;
                backward.push_back(start);
                const std::uint32_t prior = g.previous(start);
                if (prior == absent)
                    break;
                start = prior;
            }
            if (start == absent)
                continue;

            Pool<std::uint32_t> path;
            for (std::uint32_t edge = start; edge != absent; edge = g.next(edge)) {
                if (processed[edge])
                    break;
                processed[edge] = 1;
                path.push_back(edge);
            }
            if (path.size() < 2)
                continue;
            const auto& first = edges[path.front()];
            const auto& last = edges[path.back()];
            if (first.antecedent == last.consequent)
                continue;
            replacement[first.operation] = last.consequent;
            for (std::size_t i = 1; i < path.size(); i++)
                removed[edges[path[i]].operation] = 1;
            changed = true;
        }
        if (changed)
            compact_implications(s, removed, replacement);
    }

} // namespace Gecode

// STATISTICS: model-any
