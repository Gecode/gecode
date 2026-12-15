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
#include <gecode/model/runtime-internal.hpp>
#include <gecode/search.hh>

#include <cassert>
#include <limits>
#include <memory>
#include <optional>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;

    namespace {

        using ModelDetail::append_span;
        using ModelDetail::ensure_module;
        using ModelDetail::family_variables;
        using ModelDetail::Pool;
        using ModelDetail::require_index_room;

        constexpr std::uint32_t absent = std::numeric_limits<std::uint32_t>::max();

        /// Whether \a operations mix reified linears and Boolean-integer channels,
        /// which auto-table rejects as unprofitable.
        bool
        mixes_reified_and_channel(const ModelDetail::Store& s, const Pool<std::uint32_t>& operations) noexcept {
            bool reified = false, channel = false;
            for (auto oi : operations) {
                const auto kind = s.operations[oi].kind;
                reified |= kind == ModelDetail::OperationKind::Reified;
                channel |= kind == ModelDetail::OperationKind::Channel;
            }
            return reified && channel;
        }

        /**
         * Whether operation \a op propagates to domain consistency: Boolean
         * relations, connectives, aggregates and clauses, Boolean-integer
         * channels, plain extensional tables, constant elements, unary
         * linears, and unary reified linears at IPL_DEF or IPL_DOM.
         */
        bool
        is_domain_consistent(const ModelDetail::Store& s, const ModelDetail::Operation& op) noexcept {
            using Kind = ModelDetail::OperationKind;
            switch (op.kind) {
            case Kind::BoolRelation:
            case Kind::BoolConnective:
            case Kind::BoolAggregate:
            case Kind::Clause:
            case Kind::Channel:
                return true;
            case Kind::Table: {
                const auto& table = s.lookups->tables[op.index];
                const bool extensional =
                    table.kind == ModelTableKind::IntegerTable || table.kind == ModelTableKind::BooleanTable;
                const unsigned char excluded = ModelDetail::TableFlag::optional | ModelDetail::TableFlag::reified;
                return extensional && !(table.flags & excluded);
            }
            case Kind::Element: {
                const auto payload = s.lookups->elements[op.index].payload_kind;
                return payload == ModelElementPayloadKind::ConstantInt ||
                       payload == ModelElementPayloadKind::ConstantBool;
            }
            case Kind::Linear:
                return s.linears[op.index].count == 1;
            case Kind::Reified: {
                const auto& linear = s.linears[s.core->reifications[op.index].linear];
                const auto strength = vbd(static_cast<IntPropLevel>(linear.ipl));
                return linear.count == 1 && (strength == IPL_DEF || strength == IPL_DOM);
            }
            default:
                return false;
            }
        }

        /**
         * The distinct integer and Boolean operands of every operation and the
         * operations incident to every variable, each stored as ascending rows
         * of one pool. Variables number integers first, then Booleans.
         */
        class OperationGraph {
        public:
            /// Record the operations of \a s; graph-generated operations are not
            /// replayable.
            explicit OperationGraph(const ModelDetail::Store& s) {
                const std::size_t ni = s.int_domains.size();
                const std::size_t no = s.operations.size();
                operand_first.reserve(no + 1);
                term_counts.reserve(no);
                replayables.reserve(no);
                operand_first.push_back(0);
                for (const auto& operation : s.operations)
                    add_operation(s, operation, ni);
                index_incident_operations(ni + s.bool_domains.size());
            }

            /// Return the distinct variables of operation \a oi.
            std::span<const std::uint32_t>
            variables(std::uint32_t oi) const {
                return row(operands, operand_first, oi);
            }
            /// Return the operations incident to variable \a v.
            std::span<const std::uint32_t>
            operations(std::uint32_t v) const {
                return row(incident, incident_first, v);
            }
            /// Return the operand count of operation \a oi, repeats included.
            std::uint32_t
            terms(std::uint32_t oi) const {
                return term_counts[oi];
            }
            /// Whether auto-table may absorb operation \a oi.
            bool
            replayable(std::uint32_t oi) const {
                return replayables[oi];
            }

        private:
            /// Rows of operation variables, delimited by operand_first.
            Pool<std::uint32_t> operand_first, operands;
            /// Rows of variable operations, delimited by incident_first.
            Pool<std::uint32_t> incident_first, incident;
            Pool<std::uint32_t> term_counts;
            Pool<unsigned char> replayables;

            static std::span<const std::uint32_t>
            row(const Pool<std::uint32_t>& pool, const Pool<std::uint32_t>& first, std::uint32_t i) {
                return {pool.data() + first[i], static_cast<std::size_t>(first[i + 1] - first[i])};
            }

            /// Append the operand row of \a operation over \a ni integers.
            void
            add_operation(const ModelDetail::Store& s, const ModelDetail::Operation& operation, std::size_t ni) {
                const std::size_t first = operands.size();
                std::uint32_t terms = 0;
                if (ModelDetail::operand_scope(operation.kind) == ModelDetail::OperandScope::Constraint) {
                    auto integer = [&](std::uint32_t v) {
                        operands.push_back(v);
                        ++terms;
                    };
                    auto boolean = [&](std::uint32_t v) {
                        operands.push_back(static_cast<std::uint32_t>(ni + v));
                        ++terms;
                    };
                    auto ignore = [](std::uint32_t) {};
                    ModelDetail::for_each_operand(s, operation, integer, boolean, ignore, ignore);
                }
                std::sort(operands.begin() + first, operands.end());
                operands.truncate(
                    static_cast<std::size_t>(std::unique(operands.begin() + first, operands.end()) - operands.begin()));
                require_index_room(0, operands.size(), "auto-table operand");
                operand_first.push_back(static_cast<std::uint32_t>(operands.size()));
                term_counts.push_back(terms);
                replayables.push_back(ModelDetail::replayable(operation.kind) &&
                                      !ModelDetail::is_graph_generated(operation));
            }

            /// Fill the incident rows of \a nv variables in operation order.
            void
            index_incident_operations(std::size_t nv) {
                incident_first.assign(nv + 1, 0);
                for (auto v : operands)
                    ++incident_first[v + 1];
                for (std::size_t v = 0; v < nv; v++)
                    incident_first[v + 1] += incident_first[v];
                Pool<std::uint32_t> next(incident_first.begin(), incident_first.end() - 1);
                incident.resize(operands.size());
                const auto no = static_cast<std::uint32_t>(term_counts.size());
                for (std::uint32_t oi = 0; oi < no; oi++)
                    for (auto v : variables(oi))
                        incident[next[v]++] = oi;
            }
        };

        /**
         * Local numbers of the variables of one candidate, written into a
         * shared array indexed by variable. Integers and Booleans count
         * separately in the order of the candidate's variables, which is also
         * their order in the projected candidate model. Destruction clears the
         * numbers, so one model-sized array serves every candidate.
         */
        class LocalNumbering {
        public:
            LocalNumbering(Pool<std::uint32_t>& numbers0, const Pool<std::uint32_t>& variables0, std::size_t ni0)
                : numbers(numbers0), variables(variables0), ni(ni0) {
                for (auto v : variables) {
                    assert(numbers[v] == absent);
                    numbers[v] = v < ni ? next_integer++ : next_boolean++;
                }
            }
            ~LocalNumbering() {
                for (auto v : variables)
                    numbers[v] = absent;
            }
            LocalNumbering(const LocalNumbering&) = delete;
            LocalNumbering& operator=(const LocalNumbering&) = delete;

            /// Return the local number of candidate integer \a v.
            std::uint32_t
            integer(std::uint32_t v) const {
                return numbers[v];
            }
            /// Return the local number of candidate Boolean \a v.
            std::uint32_t
            boolean(std::uint32_t v) const {
                return numbers[ni + v];
            }
            std::uint32_t
            integer_count() const {
                return next_integer;
            }
            std::uint32_t
            boolean_count() const {
                return next_boolean;
            }

        private:
            Pool<std::uint32_t>& numbers;
            const Pool<std::uint32_t>& variables;
            const std::size_t ni;
            std::uint32_t next_integer = 0, next_boolean = 0;
        };

        /// Append payload span [\a first, \a first + \a count) of an element of
        /// \a kind from \a source to \a target; return its offset there.
        std::uint32_t
        copy_element_payload(const ModelDetail::LookupModule& source, ModelDetail::LookupModule& target,
                             ModelElementPayloadKind kind, std::uint32_t first, std::uint32_t count) {
            const bool constant =
                kind == ModelElementPayloadKind::ConstantInt || kind == ModelElementPayloadKind::ConstantBool;
            require_index_room(constant ? target.element_constants.size() : target.variables.size(), count,
                               "auto-table candidate element payload");
            return constant ? append_span(target.element_constants, source.element_constants, first, count)
                            : append_span(target.variables, source.variables, first, count);
        }

        /**
         * Append a copy of replayable record \a op of \a source and its pooled
         * spans to \a target, and return its operation there. Operands keep
         * their source indexes. Source records may share payload spans, so each
         * target pool is checked separately.
         */
        ModelDetail::Operation
        copy_replayable_record(const ModelDetail::Store& source, ModelDetail::Operation op,
                               ModelDetail::Store& target) {
            std::size_t index = 0;
            switch (op.kind) {
            case ModelDetail::OperationKind::Linear: {
                const auto& old = source.linears[op.index];
                require_index_room(target.linear_terms.size(), old.count, "auto-table candidate linear term");
                require_index_room(target.linears.size(), 1, "auto-table candidate linear record");
                auto r = old;
                r.first = append_span(target.linear_terms, source.linear_terms, old.first, old.count);
                index = target.linears.size();
                target.linears.push_back(r);
                break;
            }
            case ModelDetail::OperationKind::Reified: {
                auto q = source.core->reifications[op.index];
                const auto& old = source.linears[q.linear];
                require_index_room(target.linear_terms.size(), old.count, "auto-table candidate linear term");
                require_index_room(target.linears.size(), 1, "auto-table candidate linear record");
                auto r = old;
                r.first = append_span(target.linear_terms, source.linear_terms, old.first, old.count);
                q.linear = static_cast<std::uint32_t>(target.linears.size());
                target.linears.push_back(r);
                auto& core = ensure_module(target.core);
                index = core.reifications.size();
                core.reifications.push_back(q);
                break;
            }
            case ModelDetail::OperationKind::BoolLinear: {
                const auto& old = source.core->bool_linears[op.index];
                auto& core = ensure_module(target.core);
                require_index_room(core.bool_linear_terms.size(), old.count, "auto-table candidate Boolean term");
                auto r = old;
                r.first = append_span(core.bool_linear_terms, source.core->bool_linear_terms, old.first, old.count);
                index = core.bool_linears.size();
                core.bool_linears.push_back(r);
                break;
            }
            case ModelDetail::OperationKind::BoolRelation: {
                auto& core = ensure_module(target.core);
                index = core.bool_relations.size();
                core.bool_relations.push_back(source.core->bool_relations[op.index]);
                break;
            }
            case ModelDetail::OperationKind::BoolConnective: {
                auto& core = ensure_module(target.core);
                index = core.connectives.size();
                core.connectives.push_back(source.core->connectives[op.index]);
                break;
            }
            case ModelDetail::OperationKind::BoolAggregate: {
                const auto& old = source.core->aggregates[op.index];
                auto& core = ensure_module(target.core);
                require_index_room(core.bool_arrays.size(), old.count, "auto-table candidate Boolean payload");
                auto r = old;
                r.first = append_span(core.bool_arrays, source.core->bool_arrays, old.first, old.count);
                index = core.aggregates.size();
                core.aggregates.push_back(r);
                break;
            }
            case ModelDetail::OperationKind::Channel: {
                auto& core = ensure_module(target.core);
                index = core.bool_ints.size();
                core.bool_ints.push_back(source.core->bool_ints[op.index]);
                break;
            }
            case ModelDetail::OperationKind::ArrayChannel: {
                const auto& old = source.core->array_channels[op.index];
                auto& core = ensure_module(target.core);
                auto r = old;
                if (old.opcode == ModelDetail::ArrayChannelOpcode::Boolean) {
                    require_index_room(core.bool_arrays.size(), old.count, "auto-table candidate channel payload");
                    r.first = append_span(core.bool_arrays, source.core->bool_arrays, old.first, old.count);
                } else {
                    require_index_room(core.int_arrays.size(), 2 * static_cast<std::size_t>(old.count),
                                       "auto-table candidate channel payload");
                    r.first = append_span(core.int_arrays, source.core->int_arrays, old.first, old.count);
                    r.second = append_span(core.int_arrays, source.core->int_arrays, old.second, old.count);
                }
                index = core.array_channels.size();
                core.array_channels.push_back(r);
                break;
            }
            case ModelDetail::OperationKind::IntArithmetic: {
                auto& core = ensure_module(target.core);
                index = core.int_arithmetic.size();
                core.int_arithmetic.push_back(source.core->int_arithmetic[op.index]);
                break;
            }
            case ModelDetail::OperationKind::IntIte: {
                auto& core = ensure_module(target.core);
                index = core.ites.size();
                core.ites.push_back(source.core->ites[op.index]);
                break;
            }
            case ModelDetail::OperationKind::IntFactor: {
                const auto& old = source.core->int_factors[op.index];
                auto& core = ensure_module(target.core);
                require_index_room(core.int_factor_variables.size(), old.count, "auto-table candidate factor");
                auto r = old;
                r.first =
                    append_span(core.int_factor_variables, source.core->int_factor_variables, old.first, old.count);
                index = core.int_factors.size();
                core.int_factors.push_back(r);
                break;
            }
            case ModelDetail::OperationKind::Extrema: {
                const auto& old = source.globals->extrema.records[op.index];
                auto& extrema = ensure_module(target.globals).extrema;
                require_index_room(extrema.variables.size(), old.count, "auto-table candidate extrema payload");
                auto r = old;
                r.first = append_span(extrema.variables, source.globals->extrema.variables, old.first, old.count);
                if (old.flags & 1U) {
                    require_index_room(r.first, old.count, "auto-table candidate presence");
                    // Presences parallel the variables.
                    extrema.presences.resize(r.first);
                    append_span(extrema.presences, source.globals->extrema.presences, old.first, old.count);
                }
                index = extrema.records.size();
                extrema.records.push_back(r);
                break;
            }
            case ModelDetail::OperationKind::Distinct: {
                const auto& old = source.distincts[op.index];
                require_index_room(target.distinct_terms.size(), old.count, "auto-table candidate distinct term");
                auto r = old;
                r.first = append_span(target.distinct_terms, source.distinct_terms, old.first, old.count);
                index = target.distincts.size();
                target.distincts.push_back(r);
                break;
            }
            case ModelDetail::OperationKind::Clause: {
                const auto& old = source.clauses[op.index];
                require_index_room(target.bool_variables.size(),
                                   static_cast<std::size_t>(old.positive_count) + old.negative_count,
                                   "auto-table candidate clause payload");
                auto r = old;
                r.positive_first =
                    append_span(target.bool_variables, source.bool_variables, old.positive_first, old.positive_count);
                r.negative_first =
                    append_span(target.bool_variables, source.bool_variables, old.negative_first, old.negative_count);
                index = target.clauses.size();
                target.clauses.push_back(r);
                break;
            }
            case ModelDetail::OperationKind::Element:
            case ModelDetail::OperationKind::Element2D: {
                auto& lookups = ensure_module(target.lookups);
                if (op.kind == ModelDetail::OperationKind::Element) {
                    auto r = source.lookups->elements[op.index];
                    r.payload_first = copy_element_payload(*source.lookups, lookups, r.payload_kind, r.payload_first,
                                                           r.payload_count);
                    index = lookups.elements.size();
                    lookups.elements.push_back(r);
                } else {
                    auto r = source.lookups->elements2d[op.index];
                    r.payload_first = copy_element_payload(*source.lookups, lookups, r.payload_kind, r.payload_first,
                                                           r.payload_count);
                    index = lookups.elements2d.size();
                    lookups.elements2d.push_back(r);
                }
                break;
            }
            case ModelDetail::OperationKind::Table: {
                const auto& old = source.lookups->tables[op.index];
                auto& lookups = ensure_module(target.lookups);
                require_index_room(lookups.variables.size(), old.variable_count, "auto-table candidate table variable");
                require_index_room(lookups.tuples.size(), old.tuple_count, "auto-table candidate table tuple");
                auto r = old;
                r.variable_first =
                    append_span(lookups.variables, source.lookups->variables, old.variable_first, old.variable_count);
                r.tuple_first = append_span(lookups.tuples, source.lookups->tuples, old.tuple_first, old.tuple_count);
                if (old.flags & 1U) {
                    require_index_room(lookups.table_presences.size(), old.variable_count,
                                       "auto-table candidate table presence");
                    r.presence_first = append_span(lookups.table_presences, source.lookups->table_presences,
                                                   old.presence_first, old.variable_count);
                }
                index = lookups.tables.size();
                lookups.tables.push_back(r);
                break;
            }
            default:
                GECODE_NEVER;
            }
            return {static_cast<std::uint32_t>(index), op.kind};
        }

        /// Add \a amount to the counter \a value, saturating at its maximum.
        template <class Value>
        void
        saturating_add(Value& value, std::size_t amount = 1) {
            const auto room = std::numeric_limits<Value>::max() - value;
            value += static_cast<Value>(std::min<std::size_t>(room, amount));
        }

        // Fixed caps of bounded auto-tabling (Dekker et al., 2017).

        /// Most operations in a candidate.
        constexpr std::size_t operation_cap = 24;
        /// Most variables in a candidate.
        constexpr std::size_t variable_cap = 16;
        /// Most operations incident to a variable that discovery grows through.
        constexpr std::size_t expansion_degree = 3;
        /// Largest domain-width product of a candidate's variables or boundary.
        constexpr std::uint64_t domain_cap = 16777216;
        /// Most solutions of one candidate enumeration.
        constexpr std::size_t solution_cap = 16384;
        /// Most projected rows, and cells, of one table.
        constexpr std::size_t row_cap = 4096, cell_cap = 32768;
        /// Most discovery steps of the whole pass.
        constexpr std::size_t discovery_work_cap = 1048575;

        /// Discovery work of the whole pass and the component grown from the
        /// current seed.
        struct Discovery {
            Discovery(std::size_t no, std::size_t nv)
                : seen_op(no, 0), seen_var(nv, 0), nv(nv), work(std::min<std::size_t>(nv, discovery_work_cap)),
                  exhausted(nv >= discovery_work_cap) {}

            /// Spend one step, or mark discovery exhausted and return false.
            bool
            step() {
                if (work == discovery_work_cap) {
                    exhausted = true;
                    return false;
                }
                ++work;
                return true;
            }
            /// Start a fresh seen_var generation, or mark discovery exhausted
            /// and return false when resetting seen_var exceeds the budget.
            bool
            next_generation() {
                if (seen_var_generation == std::numeric_limits<std::uint32_t>::max()) {
                    if (nv > discovery_work_cap - work) {
                        exhausted = true;
                        return false;
                    }
                    work += nv;
                    std::ranges::fill(seen_var, 0);
                    seen_var_generation = 1;
                } else {
                    ++seen_var_generation;
                }
                return true;
            }

            Pool<unsigned char> seen_op;
            Pool<std::uint32_t> seen_var;
            std::uint32_t seen_var_generation = 0;
            std::size_t nv, work;
            bool exhausted;
            Pool<std::uint32_t> queue, ops, vars;
            bool oversized = false;
        };

        /// Operations and variables of a candidate, and its boundary: the
        /// variables that are external or shared with outside operations.
        /// Variables number integers first, then Booleans.
        struct CandidateRegion {
            Pool<std::uint32_t> variables, boundary;
        };

        /// Projected boundary rows of a candidate relation.
        struct Relation {
            Pool<int> rows;
            bool accepted = false;
        };

        /// A candidate whose relation was accepted.
        struct CompletedTable {
            Pool<std::uint32_t> ops, boundary;
            std::uint64_t boundary_product = 0;
            std::uint32_t terms = 0, locals = 0, relation = 0;
        };

        /// Tables chosen for splicing and where they go in the stream.
        struct TableSelection {
            Pool<CompletedTable> tables;
            /// Whether each operation belongs to a selected table.
            Pool<unsigned char> removed;
            /// The table posted before each operation, or absent.
            Pool<std::uint32_t> insertion;
        };

        /// Entries that splicing adds to each pool.
        struct TableRoom {
            std::size_t variables = 0, channels = 0, records = 0, tuples = 0;
            std::size_t operations = 0, retained_operations = 0;
        };

        /**
         * One auto-table rewrite of a store. It discovers bounded regions of
         * replayable operations, enumerates the relation each projects onto its
         * boundary with an O0 compile and DFS, and splices accepted tables in
         * place of disjoint regions. Construction records the operation
         * graph; the steps run in the order ModelOptimizer::auto_table calls
         * them. Model-sized scratch is allocated once per rewrite, so each
         * candidate costs time proportional to its own region.
         *
         * Auto-tabling follows:
         *   Jip J. Dekker, Gustav Björdal, Mats Carlsson, Pierre Flener, and
         *   Jean-Noël Monette. Auto-tabling for Subproblem Presolving in
         *   MiniZinc. Constraints 22(4), 2017.
         */
        class AutoTableRewrite {
        public:
            AutoTableRewrite(ModelDetail::Store& s0, ModelDetail::CompileDiagnostics& report0,
                             const ModelDetail::AutoTableSettings& settings0, const ModelDetail::HandleMap* previous0)
                : s(s0), report(report0), settings(settings0), previous(previous0), ni(s0.int_domains.size()),
                  nb(s0.bool_domains.size()), nv(ni + nb), no(s0.operations.size()), graph(s0),
                  local_numbers(nv, absent) {}

            /// Record the barrier segment of each operation.
            void
            mark_barrier_segments() {
                segments.reserve(no);
                std::uint32_t segment = 0;
                for (const auto& operation : s.operations) {
                    segments.push_back(segment);
                    if (ModelDetail::is_rewrite_barrier(s, operation))
                        ++segment;
                }
            }

            /// Mark the variables that outside readers observe: groups, operands
            /// of non-replayable operations, custom and objective dependencies,
            /// variables of function branchings, outputs and output callbacks.
            void
            mark_external_variables() {
                external.assign(nv, 0);
                if (s.variable_metadata)
                    for (const auto& group : s.variable_metadata->groups)
                        for (auto variable : group.variables) {
                            switch (group.type) {
                            case ModelVariableType::Integer:
                                external[variable] = 1;
                                break;
                            case ModelVariableType::Boolean:
                                external[ni + variable] = 1;
                                break;
                            case ModelVariableType::Set:
                            case ModelVariableType::Float:
                                break;
                            }
                        }
                for (std::size_t oi = 0; oi < no; oi++)
                    if (!graph.replayable(oi))
                        for (auto v : graph.variables(oi))
                            external[v] = 1;
                if (s.open_lists) {
                    for (const auto& declaration : s.open_lists->declarations)
                        external[integer_index(declaration.length)] = 1;
                    for (auto index : s.open_lists->results)
                        external[integer_index(index)] = 1;
                }
                if (s.custom) {
                    for (auto index : s.custom->int_dependencies)
                        external[integer_index(index)] = 1;
                    for (auto index : s.custom->bool_dependencies)
                        external[ni + boolean_index(index)] = 1;
                    // Branch functions and symmetries see their variables at their posted positions.
                    for (std::uint32_t record = 0; record < s.int_branches.size(); record++)
                        if (ModelDetail::keeps_branch_variables<IntVar>(s, record)) {
                            const auto& branch = s.int_branches[record];
                            for (std::uint32_t i = 0; i < branch.count; i++)
                                external[s.int_branch_variables[branch.first + i]] = 1;
                        }
                    for (std::uint32_t record = 0; record < s.bool_branches.size(); record++)
                        if (ModelDetail::keeps_branch_variables<BoolVar>(s, record)) {
                            const auto& branch = s.bool_branches[record];
                            for (std::uint32_t i = 0; i < branch.count; i++)
                                external[ni + s.bool_branch_variables[branch.first + i]] = 1;
                        }
                }
                if (const auto& custom = s.objective.custom) {
                    for (auto index : custom->integers)
                        external[integer_index(index)] = 1;
                    for (auto index : custom->booleans)
                        external[ni + boolean_index(index)] = 1;
                }
                if (s.objective.records)
                    for (const auto& objective : *s.objective.records)
                        for (const auto& term : objective.terms)
                            external[term.variable] = 1;
                if (!s.output)
                    return;
                for (const auto& segment : s.output->segments) {
                    if (segment.kind == ModelOutputKind::IntGrid && segment.rows && segment.columns &&
                        segment.stride == ModelDetail::OutputStore::explicit_grid_stride && s.output->grid_indexes) {
                        const auto& indexes = *s.output->grid_indexes;
                        for (std::uint32_t r = 0; r < segment.rows; ++r) {
                            const auto first = indexes.rows[segment.first + r];
                            for (std::uint32_t c = 0; c < segment.columns; ++c)
                                external[indexes.cells[first + c]] = 1;
                        }
                    } else if (segment.kind == ModelOutputKind::IntScalar ||
                               segment.kind == ModelOutputKind::IntArray || segment.kind == ModelOutputKind::IntGrid) {
                        for (std::uint32_t r = 0; r < segment.rows; r++)
                            for (std::uint32_t c = 0; c < segment.columns; c++)
                                external[segment.first + r * segment.stride + c] = 1;
                    } else if (segment.kind == ModelOutputKind::BoolScalar ||
                               segment.kind == ModelOutputKind::BoolArray) {
                        for (std::uint32_t c = 0; c < segment.columns; c++)
                            external[ni + segment.first + c] = 1;
                    }
                }
                for (const auto& callback : s.output->callback_records) {
                    for (std::uint32_t i = 0; i < callback.int_count; i++)
                        external[integer_index(s.output->callback_dependencies[callback.int_first + i])] = 1;
                    for (std::uint32_t i = 0; i < callback.bool_count; i++)
                        external[ni + boolean_index(s.output->callback_dependencies[callback.bool_first + i])] = 1;
                }
            }

            /**
             * Return the candidate regions: from each unvisited replayable seed,
             * a breadth-first component within the seed's barrier segment that
             * grows only through non-external variables of at most
             * expansion_degree operations. Components are disjoint, since each
             * operation joins the first component that reaches it. Components
             * over the caps and those beyond the domain cap are skipped; the
             * whole pass stops when the discovery work budget is spent.
             */
            Pool<Pool<std::uint32_t>>
            discover_candidates() {
                Pool<Pool<std::uint32_t>> candidates;
                Discovery d(no, nv);
                for (std::uint32_t seed = 0; seed < no; seed++) {
                    if (!graph.replayable(seed) || d.seen_op[seed])
                        continue;
                    if (report.auto_table_discovery_attempts < std::numeric_limits<std::uint16_t>::max())
                        ++report.auto_table_discovery_attempts;
                    if (!d.next_generation())
                        break;
                    d.queue.clear();
                    d.queue.push_back(seed);
                    d.ops.clear();
                    d.vars.clear();
                    d.oversized = false;
                    d.seen_op[seed] = 1;
                    for (std::size_t q = 0; q < d.queue.size(); q++) {
                        if (!d.step())
                            break;
                        const auto oi = d.queue[q];
                        if (d.ops.size() < operation_cap + 1)
                            d.ops.push_back(oi);
                        else
                            d.oversized = true;
                        for (auto v : graph.variables(oi))
                            if (!d.exhausted)
                                discover_through(d, segments[seed], v);
                        if (d.exhausted)
                            break;
                    }
                    if (d.exhausted)
                        break;
                    if (d.oversized || d.ops.size() > operation_cap || d.vars.size() > variable_cap ||
                        candidates.size() == settings.candidates)
                        continue;
                    std::ranges::sort(d.ops);
                    if (domain_product(d.vars))
                        candidates.push_back(d.ops);
                }
                report.auto_table_discovery_work =
                    static_cast<std::uint32_t>(std::min<std::size_t>(d.work, discovery_work_cap));
                if (d.exhausted)
                    report.auto_table_discovery_budget_exits = 1;
                report.auto_table_candidates = static_cast<std::uint16_t>(
                    std::min<std::size_t>(candidates.size(), std::numeric_limits<std::uint16_t>::max()));
                return candidates;
            }

            /// Mark retained variables external. Retention selects boundary
            /// columns without splitting discovery; variables appended by later
            /// legalization helpers are not covered by this metadata.
            void
            mark_retained_external() {
                const std::size_t retained_integers = s.int_retained ? std::min(ni, s.int_retained->size()) : ni;
                for (std::size_t v = 0; v < retained_integers; v++)
                    if (!s.int_retained || (*s.int_retained)[v])
                        external[v] = 1;
                const std::size_t retained_booleans = s.bool_retained ? std::min(nb, s.bool_retained->size()) : nb;
                for (std::size_t v = 0; v < retained_booleans; v++)
                    if (!s.bool_retained || (*s.bool_retained)[v])
                        external[ni + v] = 1;
            }

            /**
             * Complete candidate \a ops when its relation is accepted: a cached
             * relation with the same signature, or one enumerated now. The table
             * must have a boundary and keep at most half of the boundary domain
             * product as rows. Without projected locals it must replace two
             * operations that do not already reach domain consistency together,
             * and post no more propagators than they do.
             */
            void
            evaluate_candidate(const Pool<std::uint32_t>& ops) {
                if (mixes_reified_and_channel(s, ops))
                    return;
                const CandidateRegion region = candidate_region(ops);
                if (region.boundary.empty())
                    return;
                const auto boundary_product = domain_product(region.boundary);
                if (!boundary_product)
                    return;
                const std::size_t locals = region.variables.size() - region.boundary.size();
                if (locals == 0 &&
                    (ops.size() < 2 || adds_no_pruning(ops, region) || adds_propagators(ops, region.boundary)))
                    return;
                const LocalNumbering numbering(local_numbers, region.variables, ni);
                const Pool<std::uint64_t> signature = relation_signature(ops, region, numbering);
                const std::uint32_t cached = relation_signatures.find(signature);
                if (cached != absent) {
                    if (relations[cached].accepted)
                        record_completed(ops, region.boundary, *boundary_product, locals, cached);
                    return;
                }
                if (relations.size() >= std::numeric_limits<std::uint32_t>::max())
                    throw ModelLimitExceeded("Model::compile: auto-table relation index exhausted");
                const std::uint32_t relation = static_cast<std::uint32_t>(relations.size());
                relations.emplace_back();
                (void)relation_signatures.insert(signature);
                const auto rows = enumerate_relation(ops, region, numbering);
                if (!rows || 2 * rows->size() > *boundary_product)
                    return;
                relations[relation].accepted = true;
                for (const auto& row : *rows)
                    relations[relation].rows.append(row.begin(), row.end());
                record_completed(ops, region.boundary, *boundary_product, locals, relation);
            }

            /// Select completed tables by decreasing benefit, skipping those
            /// that overlap an earlier selection.
            TableSelection
            select_disjoint_tables() {
                std::ranges::sort(completed, [&](const CompletedTable& a, const CompletedTable& b) {
                    if (a.terms != b.terms)
                        return a.terms > b.terms;
                    if (a.ops.size() != b.ops.size())
                        return a.ops.size() > b.ops.size();
                    if (a.locals != b.locals)
                        return a.locals > b.locals;
                    if (a.boundary.size() != b.boundary.size())
                        return a.boundary.size() < b.boundary.size();
                    if (a.boundary_product != b.boundary_product)
                        return a.boundary_product > b.boundary_product;
                    if (relations[a.relation].rows.size() != relations[b.relation].rows.size())
                        return relations[a.relation].rows.size() < relations[b.relation].rows.size();
                    return a.ops < b.ops;
                });
                TableSelection selection;
                selection.removed.assign(no, 0);
                selection.insertion.assign(no, absent);
                for (auto& c : completed) {
                    bool overlap = false;
                    for (auto oi : c.ops)
                        overlap |= selection.removed[oi];
                    if (overlap)
                        continue;
                    for (auto oi : c.ops)
                        selection.removed[oi] = 1;
                    selection.insertion[c.ops.front()] = static_cast<std::uint32_t>(selection.tables.size());
                    selection.tables.push_back(std::move(c));
                }
                return selection;
            }

            /// Return what splicing \a selection adds to each pool, throwing
            /// when an index would be exhausted.
            TableRoom
            check_table_room(const TableSelection& selection) const {
                TableRoom room;
                Pool<unsigned char> payload_needed(relations.size(), 0);
                for (const auto& c : selection.tables) {
                    require_index_room(room.variables, c.boundary.size(), "auto-table variable");
                    room.variables += c.boundary.size();
                    ++room.records;
                    ++room.operations;
                    if (mixes_integers_and_booleans(c.boundary))
                        for (auto v : c.boundary)
                            if (v >= ni) {
                                ++room.channels;
                                ++room.operations;
                            }
                    if (!payload_needed[c.relation]) {
                        payload_needed[c.relation] = 1;
                        require_index_room(room.tuples, relations[c.relation].rows.size(), "auto-table tuple");
                        room.tuples += relations[c.relation].rows.size();
                    }
                }
                room.retained_operations =
                    static_cast<std::size_t>(std::count(selection.removed.begin(), selection.removed.end(), 0));
                require_index_room(s.int_domains.size(), room.channels, "auto-table integer");
                require_index_room(s.core ? s.core->bool_ints.size() : 0, room.channels, "auto-table channel");
                require_index_room(s.lookups ? s.lookups->variables.size() : 0, room.variables, "auto-table variable");
                require_index_room(s.lookups ? s.lookups->tuples.size() : 0, room.tuples, "auto-table tuple");
                require_index_room(s.lookups ? s.lookups->tables.size() : 0, room.records, "auto-table record");
                require_index_room(room.retained_operations, room.operations, "auto-table operation");
                return room;
            }

            /// Remove the projected locals of \a selection from branch records;
            /// branching is not part of the relation, and liveness then drops
            /// the locals.
            void
            prune_projected_branch_variables(const TableSelection& selection) {
                Pool<unsigned char> projected(nv, 0);
                for (const auto& c : selection.tables) {
                    for (auto oi : c.ops) {
                        for (auto v : graph.variables(oi))
                            projected[v] = 1;
                    }
                    for (auto v : c.boundary)
                        projected[v] = 0;
                }
                const auto old_int_branch_variables = s.int_branch_variables;
                s.int_branch_variables.clear();
                for (auto& branch : s.int_branches) {
                    const auto first = branch.first;
                    branch.first = static_cast<std::uint32_t>(s.int_branch_variables.size());
                    for (std::uint32_t i = 0; i < branch.count; i++) {
                        const auto v = old_int_branch_variables[first + i];
                        if (!projected[v])
                            s.int_branch_variables.push_back(v);
                    }
                    branch.count = static_cast<std::uint32_t>(s.int_branch_variables.size() - branch.first);
                }
                const auto old_bool_branch_variables = s.bool_branch_variables;
                s.bool_branch_variables.clear();
                for (auto& branch : s.bool_branches) {
                    const auto first = branch.first;
                    branch.first = static_cast<std::uint32_t>(s.bool_branch_variables.size());
                    for (std::uint32_t i = 0; i < branch.count; i++) {
                        const auto v = old_bool_branch_variables[first + i];
                        if (!projected[ni + v])
                            s.bool_branch_variables.push_back(v);
                    }
                    branch.count = static_cast<std::uint32_t>(s.bool_branch_variables.size() - branch.first);
                }
            }

            /// Rebuild the stream: post each selected table at the first
            /// operation it replaces and drop the replaced operations.
            void
            splice_tables(const TableSelection& selection, const TableRoom& room) {
                if (!s.lookups)
                    s.lookups.reset(new ModelDetail::LookupModule);
                if (!s.core)
                    s.core.reset(new ModelDetail::CoreModule);
                s.int_domains.reserve(s.int_domains.size() + room.channels);
                s.core->bool_ints.reserve(s.core->bool_ints.size() + room.channels);
                s.lookups->variables.reserve(s.lookups->variables.size() + room.variables);
                s.lookups->tuples.reserve(s.lookups->tuples.size() + room.tuples);
                s.lookups->tables.reserve(s.lookups->tables.size() + room.records);
                ModelDetail::Pool<ModelDetail::Operation> operations;
                operations.reserve(room.retained_operations + room.operations);
                Pool<std::uint32_t> relation_payloads(relations.size(), std::numeric_limits<std::uint32_t>::max());
                for (std::uint32_t oi = 0; oi < no; oi++) {
                    if (selection.insertion[oi] != absent)
                        append_table(selection.tables[selection.insertion[oi]], relation_payloads, operations);
                    if (!selection.removed[oi])
                        operations.push_back(s.operations[oi]);
                }
                s.operations.swap(operations);
            }

        private:
            ModelDetail::Store& s;
            ModelDetail::CompileDiagnostics& report;
            const ModelDetail::AutoTableSettings settings;
            /// Handle map that resolves declared dependency ids, if any.
            const ModelDetail::HandleMap* previous;
            /// Integer, Boolean, variable and operation counts of the source.
            const std::size_t ni, nb, nv, no;
            const OperationGraph graph;
            /// Barrier segment of each operation.
            Pool<std::uint32_t> segments;
            /// Scratch of the current candidate's LocalNumbering, otherwise absent.
            Pool<std::uint32_t> local_numbers;
            /// Whether each variable is observed outside the candidates.
            Pool<unsigned char> external;
            /// The signature of each relation, numbered as relations.
            ModelDetail::SequenceSet<std::uint64_t> relation_signatures;
            Pool<Relation> relations;
            Pool<CompletedTable> completed;

            /// Add variable \a v to the component of \a d and queue the unseen
            /// operations of \a segment that the component grows through.
            void
            discover_through(Discovery& d, std::uint32_t segment, std::uint32_t v) const {
                if (!d.step())
                    return;
                if (d.seen_var[v] != d.seen_var_generation) {
                    d.seen_var[v] = d.seen_var_generation;
                    if (d.vars.size() < variable_cap + 1)
                        d.vars.push_back(v);
                    else
                        d.oversized = true;
                }
                const auto incident = graph.operations(v);
                if (external[v] || incident.size() > expansion_degree)
                    return;
                for (auto next : incident) {
                    if (!d.step())
                        return;
                    if (graph.replayable(next) && !d.seen_op[next] && segments[next] == segment) {
                        d.seen_op[next] = 1;
                        d.queue.push_back(next);
                    }
                }
            }

            /// Return the pass-local index of declared integer \a index.
            std::uint32_t
            integer_index(std::uint32_t index) const {
                return ModelDetail::pass_local_index(previous, ModelVariableType::Integer, index);
            }
            /// Return the pass-local index of declared Boolean \a index.
            std::uint32_t
            boolean_index(std::uint32_t index) const {
                return ModelDetail::pass_local_index(previous, ModelVariableType::Boolean, index);
            }

            /// Return the declared domain width of variable \a v.
            std::uint64_t
            domain_width(std::uint32_t v) const {
                return v < ni ? static_cast<std::uint64_t>(static_cast<std::int64_t>(s.int_domains[v].max) -
                                                           s.int_domains[v].min + 1)
                              : static_cast<std::uint64_t>(s.bool_domains[v - ni].max - s.bool_domains[v - ni].min + 1);
            }

            /// Return the product of the domain widths of \a vars, or nothing
            /// when it exceeds domain_cap.
            std::optional<std::uint64_t>
            domain_product(const Pool<std::uint32_t>& vars) const {
                std::uint64_t product = 1;
                for (auto v : vars) {
                    const std::uint64_t width = domain_width(v);
                    if (!width || product > domain_cap / width)
                        return std::nullopt;
                    product *= width;
                }
                return product;
            }

            /// Whether \a boundary mixes integers and Booleans.
            bool
            mixes_integers_and_booleans(const Pool<std::uint32_t>& boundary) const {
                const bool ints = std::ranges::all_of(boundary, [&](auto v) { return v < ni; });
                const bool bools = std::ranges::all_of(boundary, [&](auto v) { return v >= ni; });
                return !ints && !bools;
            }

            /// Return the variables and boundary of candidate \a ops, which are
            /// sorted.
            CandidateRegion
            candidate_region(const Pool<std::uint32_t>& ops) const {
                assert(std::ranges::is_sorted(ops));
                CandidateRegion region;
                for (auto oi : ops) {
                    const auto variables = graph.variables(oi);
                    region.variables.append(variables.begin(), variables.end());
                }
                std::ranges::sort(region.variables);
                region.variables.truncate(
                    static_cast<std::size_t>(std::ranges::unique(region.variables).begin() - region.variables.begin()));
                auto outside = [&](std::uint32_t oi) { return !std::ranges::binary_search(ops, oi); };
                for (auto v : region.variables) {
                    const auto incident = graph.operations(v);
                    if (external[v] || std::ranges::any_of(incident, outside))
                        region.boundary.push_back(v);
                }
                return region;
            }

            /**
             * Whether a table of candidate \a ops over \a region can prune no
             * more than its operations: they are domain consistent, repeat no
             * variable, and form a tree with the variables (Berge-acyclic), so
             * together they already reach domain consistency. Discovery makes
             * the region connected, so it is a tree exactly when it has one
             * incidence fewer than it has operations and variables.
             */
            bool
            adds_no_pruning(const Pool<std::uint32_t>& ops, const CandidateRegion& region) const {
                std::size_t incidences = 0;
                for (auto oi : ops) {
                    if (!is_domain_consistent(s, s.operations[oi]) || graph.terms(oi) != graph.variables(oi).size())
                        return false;
                    incidences += graph.variables(oi).size();
                }
                return incidences < ops.size() + region.variables.size();
            }

            /**
             * Whether a table over \a boundary posts more propagators than the
             * operations \a ops it replaces: the table, plus a channel for each
             * Boolean of a boundary that mixes integers and Booleans.
             */
            bool
            adds_propagators(const Pool<std::uint32_t>& ops, const Pool<std::uint32_t>& boundary) const {
                std::size_t channels = 0;
                if (mixes_integers_and_booleans(boundary))
                    channels =
                        static_cast<std::size_t>(std::ranges::count_if(boundary, [&](auto v) { return v >= ni; }));
                return 1 + channels > ops.size();
            }

            /// Return the signature of replayable \a ops over \a region in its
            /// local \a numbering.
            Pool<std::uint64_t>
            relation_signature(const Pool<std::uint32_t>& ops, const CandidateRegion& region,
                               const LocalNumbering& numbering) const {
                Pool<std::uint64_t> signature;
                auto put = [&](auto value) { signature.push_back(static_cast<std::uint64_t>(value)); };
                put(numbering.integer_count());
                for (auto v : region.variables)
                    if (v < ni) {
                        put(s.int_domains[v].min);
                        put(s.int_domains[v].max);
                    }
                put(numbering.boolean_count());
                for (auto v : region.variables)
                    if (v >= ni) {
                        put(s.bool_domains[v - ni].min);
                        put(s.bool_domains[v - ni].max);
                    }
                put(region.boundary.size());
                for (auto v : region.boundary) {
                    put(v < ni ? 0U : 1U);
                    put(v < ni ? numbering.integer(v) : numbering.boolean(v - ni));
                }
                auto word = [&](std::uint64_t value) { put(value); };
                auto local = [&](ModelDetail::OperandRole role, std::uint32_t v) {
                    assert(role == ModelDetail::OperandRole::Integer || role == ModelDetail::OperandRole::Boolean);
                    return role == ModelDetail::OperandRole::Integer ? numbering.integer(v) : numbering.boolean(v);
                };
                ModelDetail::KeyWriter<decltype(word), decltype(local)> writer(word, local);
                put(ops.size());
                for (auto oi : ops) {
                    const auto& op = s.operations[oi];
                    assert(ModelDetail::replayable(op.kind));
                    put(static_cast<unsigned char>(op.kind));
                    ModelDetail::describe(s, op, writer);
                }
                return signature;
            }

            /// Record candidate \a ops with its accepted \a relation.
            void
            record_completed(const Pool<std::uint32_t>& ops, const Pool<std::uint32_t>& boundary,
                             std::uint64_t boundary_product, std::size_t locals, std::uint32_t relation) {
                CompletedTable c;
                c.ops = ops;
                c.boundary = boundary;
                c.boundary_product = boundary_product;
                c.locals = static_cast<std::uint32_t>(locals);
                c.relation = relation;
                for (auto oi : ops)
                    c.terms += graph.terms(oi);
                completed.push_back(std::move(c));
            }

            /**
             * Return the sorted distinct boundary rows of candidate \a ops, or
             * nothing when Basic removes a boundary variable or enumeration
             * exceeds a cap. The candidate is projected into its own Model,
             * which branches on every variable and compiles at O0 without
             * auto-table.
             */
            std::optional<Pool<Pool<int>>>
            enumerate_relation(const Pool<std::uint32_t>& ops, const CandidateRegion& region,
                               const LocalNumbering& numbering) {
                const auto& vars = region.variables;
                const auto& boundary = region.boundary;
                Model candidate = project_candidate(ops, vars, numbering);
                ModelDetail::HandleMap dense_map;
                ModelCompileReport dense_report;
                ModelDetail::ModelOptimizer::basic(*Access::store(candidate), dense_map, dense_report, nullptr, false,
                                                   true, false);
                const auto& projected = *Access::store(candidate);
                Pool<std::uint32_t> columns;
                columns.reserve(boundary.size());
                for (auto v : boundary) {
                    const bool is_int = v < ni;
                    const auto& local = *dense_map.local;
                    const std::uint32_t mapped =
                        local.indexes[is_int ? numbering.integer(v)
                                             : local.first(ModelDetail::family_index<ModelDetail::BoolFamily>()) +
                                                   numbering.boolean(v - ni)];
                    if (mapped == absent ||
                        (is_int ? mapped >= projected.int_domains.size() : mapped >= projected.bool_domains.size()))
                        return std::nullopt;
                    columns.push_back(mapped);
                }
                Access::store(candidate)->ancestry.clear();
                auto& origin_first = Access::store(candidate)->origin_first;
                origin_first[ModelDetail::family_index<ModelDetail::IntFamily>()] = 0;
                origin_first[ModelDetail::family_index<ModelDetail::BoolFamily>()] = 0;
                ModelCompileOptions options;
                options.level = ModelCompileLevel::Direct;
                options.disable_passes = {"auto-table"};
                CompiledModel artifact = std::move(candidate).compile(options);
                saturating_add(report.auto_table_searches);
                auto rows = boundary_rows(artifact, boundary, columns);
                if (!rows) {
                    saturating_add(report.auto_table_budget_exits);
                    return std::nullopt;
                }
                std::sort(rows->begin(), rows->end());
                rows->truncate(static_cast<std::size_t>(std::unique(rows->begin(), rows->end()) - rows->begin()));
                if (rows->size() > row_cap || rows->size() * boundary.size() > cell_cap) {
                    saturating_add(report.auto_table_budget_exits);
                    return std::nullopt;
                }
                return rows;
            }

            /**
             * Return the projection of candidate \a ops over \a vars, where each
             * variable takes its index from \a numbering, branching on every
             * candidate variable. The projection shares the origin of the compile
             * store.
             */
            Model
            project_candidate(const Pool<std::uint32_t>& ops, const Pool<std::uint32_t>& vars,
                              const LocalNumbering& numbering) const {
                Model candidate = Access::make<Model>(std::make_unique<ModelDetail::Store>(s.origin));
                auto& projected = *Access::store(candidate);
                for (auto v : vars)
                    if (v < ni) {
                        assert(numbering.integer(v) == projected.int_domains.size());
                        projected.int_domains.push_back(s.int_domains[v]);
                    } else {
                        assert(numbering.boolean(v - ni) == projected.bool_domains.size());
                        projected.bool_domains.push_back(s.bool_domains[v - ni]);
                    }
                auto mi = [&](std::uint32_t v) { return numbering.integer(v); };
                auto mb = [&](std::uint32_t v) { return numbering.boolean(v); };
                auto unmapped = [](std::uint32_t) -> std::uint32_t {
                    GECODE_NEVER;
                    return 0;
                };
                for (auto oi : ops) {
                    const auto copied = copy_replayable_record(s, s.operations[oi], projected);
                    ModelDetail::remap_operands(projected, copied, mi, mb, unmapped, unmapped);
                    projected.operations.push_back(copied);
                }
                // The projection numbers exactly the candidate variables.
                if (numbering.integer_count() > 0)
                    branch(candidate, Access::make<Model::IntRefArray>(projected.origin, 0U, numbering.integer_count()),
                           INT_VAR_NONE(), INT_VAL_MIN());
                if (numbering.boolean_count() > 0)
                    branch(candidate,
                           Access::make<Model::BoolRefArray>(projected.origin, 0U, numbering.boolean_count()),
                           BOOL_VAR_NONE(), BOOL_VAL_MIN());
                return candidate;
            }

            /// Return the values of \a boundary, read from \a columns, in every
            /// solution of \a artifact, or nothing when the search exceeds a cap.
            std::optional<Pool<Pool<int>>>
            boundary_rows(const CompiledModel& artifact, const Pool<std::uint32_t>& boundary,
                          const Pool<std::uint32_t>& columns) const {
                Search::NodeStop stop(settings.nodes);
                Search::Options so;
                so.threads = 1;
                so.stop = &stop;
                DFS<ModelSpace> search(artifact.root().get(), so);
                Pool<Pool<int>> rows;
                std::size_t solutions = 0;
                while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                    if (++solutions > solution_cap)
                        return std::nullopt;
                    Pool<int> row;
                    row.reserve(boundary.size());
                    for (std::size_t j = 0; j < boundary.size(); j++)
                        if (boundary[j] < ni)
                            row.push_back(family_variables<ModelDetail::IntFamily>(*solution)[columns[j]].val());
                        else
                            row.push_back(family_variables<ModelDetail::BoolFamily>(*solution)[columns[j]].val());
                    rows.push_back(std::move(row));
                }
                if (search.end_reason() == Search::EndReason::Limit)
                    return std::nullopt;
                return rows;
            }

            /// Append the table of \a c, sharing the payload of its relation
            /// through \a relation_payloads, and its operations to \a operations.
            /// A mixed boundary channels each Boolean to a fresh [0,1] integer
            /// and posts an integer table.
            void
            append_table(const CompletedTable& c, Pool<std::uint32_t>& relation_payloads,
                         ModelDetail::Pool<ModelDetail::Operation>& operations) {
                const bool boolean_table = std::ranges::all_of(c.boundary, [&](auto v) { return v >= ni; });
                const std::uint32_t vf = s.lookups->variables.size();
                const auto& rows = relations[c.relation].rows;
                std::uint32_t tf = relation_payloads[c.relation];
                if (tf == absent) {
                    if (s.lookups->tuples.size() > std::numeric_limits<std::uint32_t>::max())
                        throw ModelLimitExceeded("Model::compile: auto-table tuple index exhausted");
                    tf = static_cast<std::uint32_t>(s.lookups->tuples.size());
                    s.lookups->tuples.append(rows.begin(), rows.end());
                    relation_payloads[c.relation] = tf;
                }
                for (auto v : c.boundary) {
                    if (v < ni) {
                        s.lookups->variables.push_back(v);
                    } else if (boolean_table) {
                        s.lookups->variables.push_back(v - ni);
                    } else {
                        const std::uint32_t x = s.int_domains.size();
                        s.int_domains.push_back({0, 1});
                        if (s.int_retained)
                            s.int_retained->push_back(false);
                        s.lookups->variables.push_back(x);
                        const std::uint32_t ci = s.core->bool_ints.size();
                        s.core->bool_ints.push_back({static_cast<std::uint32_t>(v - ni), x,
                                                     static_cast<unsigned char>(ModelDetail::BoolIntOpcode::Channel), 0,
                                                     static_cast<unsigned char>(IPL_DEF), 0});
                        operations.push_back({ci, ModelDetail::OperationKind::Channel});
                    }
                }
                const std::uint32_t ri = s.lookups->tables.size();
                const bool integer_table = !boolean_table;
                s.lookups->tables.push_back(
                    {vf,
                     static_cast<std::uint32_t>(c.boundary.size()),
                     tf,
                     static_cast<std::uint32_t>(rows.size()),
                     0,
                     0,
                     0,
                     integer_table ? ModelDetail::TableOpcode::TableInt : ModelDetail::TableOpcode::TableBool,
                     integer_table ? ModelTableKind::IntegerTable : ModelTableKind::BooleanTable,
                     0,
                     0,
                     static_cast<unsigned char>(IPL_DEF),
                     0,
                     {0, 0}});
                operations.push_back({ri, ModelDetail::OperationKind::Table});
                saturating_add(report.auto_tables);
                saturating_add(report.auto_table_constraints, c.ops.size());
            }
        };

    } // namespace

    void
    ModelDetail::ModelOptimizer::auto_table(std::unique_ptr<Store>& owned, CompileDiagnostics& report,
                                            const AutoTableSettings& settings, const HandleMap* previous) {
        AutoTableRewrite rewrite(*owned, report, settings, previous);
        rewrite.mark_barrier_segments();
        rewrite.mark_external_variables();
        const auto candidates = rewrite.discover_candidates();
        rewrite.mark_retained_external();
        for (const auto& ops : candidates)
            rewrite.evaluate_candidate(ops);
        const auto selection = rewrite.select_disjoint_tables();
        if (selection.tables.empty())
            return;
        const TableRoom room = rewrite.check_table_room(selection);
        rewrite.prune_projected_branch_variables(selection);
        rewrite.splice_tables(selection, room);
    }

} // namespace Gecode

// STATISTICS: model-any
