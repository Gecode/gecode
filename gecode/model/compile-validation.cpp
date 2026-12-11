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
#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/compile-internal.hpp>

#include <limits>
#include <type_traits>
#include <utility>

namespace Gecode::ModelDetail {

    namespace {

        /// Throw unless the \a count terms from \a first in \a payload, of
        /// operation \a operation, have nonzero coefficients and ascending
        /// variables.
        template <class Terms>
        void
        validate_normalized_terms(const Terms& payload, std::uint32_t first, std::uint32_t count,
                                  const std::string& key, std::size_t operation) {
            if (first > payload.size() || count > payload.size() - first)
                throw ModelInvalidState("Model::compile: pass '" + key + "': invalid linear span at operation " +
                                        std::to_string(operation));
            for (std::uint32_t i = 0; i < count; ++i)
                if (payload[first + i].coefficient == 0 ||
                    (i && payload[first + i - 1].variable >= payload[first + i].variable))
                    throw ModelInvalidState("Model::compile: pass '" + key +
                                            "': normalization postcondition failed at operation " +
                                            std::to_string(operation));
        }

        /// Return why constant element record \a index of \a records lacks its
        /// prepared array in \a indexes, or nullptr.
        template <class Records>
        const char*
        unprepared_element(const Records& records, const Pool<std::uint32_t>* indexes,
                           const ExtensionalPayloads* payloads, std::uint32_t index) {
            const auto& r = records[index];
            if (r.payload_kind != ModelElementPayloadKind::ConstantInt &&
                r.payload_kind != ModelElementPayloadKind::ConstantBool)
                return nullptr;
            const bool prepared =
                indexes && indexes->size() == records.size() && (*indexes)[index] < payloads->element_arrays.size() &&
                payloads->element_arrays[(*indexes)[index]].size() == static_cast<int>(r.payload_count);
            return prepared ? nullptr : "element payload was not prepared";
        }

        /// Return why \a op lacks the extensional payload that lowering
        /// needs from \a payloads, or nullptr.
        const char*
        unprepared_payload(const Store& s, const ExtensionalPayloads* payloads, const Operation& op) {
            if (op.kind == OperationKind::Table) {
                const ModelTableKind kind = s.lookups->tables[op.index].kind;
                if (kind != ModelTableKind::IntegerTable && kind != ModelTableKind::BooleanTable)
                    return nullptr;
                const bool prepared = payloads && payloads->table_payloads.size() == s.lookups->tables.size() &&
                                      payloads->table_payload(op.index) < payloads->tuple_sets.size();
                return prepared ? nullptr : "table payload was not prepared";
            }
            if (op.kind == OperationKind::Extensional) {
                const bool prepared = payloads && payloads->automaton_payloads.size() == s.automata->records.size() &&
                                      payloads->automaton_payload(op.index) < payloads->automata.size();
                return prepared ? nullptr : "automaton payload was not prepared";
            }
            if (op.kind == OperationKind::Element)
                return unprepared_element(s.lookups->elements, payloads ? &payloads->element_payloads : nullptr,
                                          payloads, op.index);
            if (op.kind == OperationKind::Element2D)
                return unprepared_element(s.lookups->elements2d, payloads ? &payloads->element2d_payloads : nullptr,
                                          payloads, op.index);
            return nullptr;
        }

    } // namespace

    void
    validate_normalized(const Store& s, const std::string& key) {
        for (std::size_t i = 0; i < s.operations.size(); ++i) {
            const auto& operation = s.operations[i];
            if (operation.kind == OperationKind::Linear || operation.kind == OperationKind::Reified) {
                const auto index = operation.kind == OperationKind::Linear
                                       ? operation.index
                                       : s.core->reifications[operation.index].linear;
                const auto& row = s.linears[index];
                validate_normalized_terms(s.linear_terms, row.first, row.count, key, i);
            } else if (operation.kind == OperationKind::BoolLinear) {
                const auto& row = s.core->bool_linears[operation.index];
                validate_normalized_terms(s.core->bool_linear_terms, row.first, row.count, key, i);
            }
        }
    }

    void
    validate_pass_readiness(const Store& s, const ExtensionalPayloads* payloads, const std::string& key, bool final,
                            std::size_t checked_through) {
        if (s.objective.kind == ObjectiveKind::Pending && (final || checked_through > PassExpressionLegalization))
            throw ModelInvalidState("Model::compile: pass '" + key + "': objective still requires legalization");
        const bool expects_payloads = final || checked_through > PassLoweringPreparation;
        for (std::size_t ordinal = 0; ordinal < s.operations.size(); ordinal++) {
            const Operation& op = s.operations[ordinal];
            const std::size_t owner = owning_slot(s, op);
            const char* problem = nullptr;
            if (owner != BuiltinPassCount && (final || checked_through > owner))
                problem = "operation still requires legalization";
            else if (expects_payloads)
                problem = unprepared_payload(s, payloads, op);
            if (problem)
                throw ModelInvalidState("Model::compile: pass '" + key + "': operation " + std::to_string(ordinal) +
                                        ": " + problem);
        }
    }

#ifndef NDEBUG
    namespace {

#if defined(GECODE_HAS_FLOAT_VARS) || defined(GECODE_HAS_SET_VARS)
        /**
         * Whether \a selections hold \a count variable selections no larger
         * than \a last, as native tiebreak truncation leaves them, followed by
         * zeros. A scalar assignment has no selections when \a empty is set.
         */
        bool
        valid_var_selections(const unsigned char (&selections)[max_tiebreak_selectors], unsigned int count,
                             unsigned char last, bool empty = false) {
            if (count > max_tiebreak_selectors || (count == 0 && !empty))
                return false;
            for (unsigned int i = 0; i < max_tiebreak_selectors; i++) {
                const unsigned char selection = selections[i];
                if (i >= count) {
                    if (selection != 0)
                        return false;
                    continue;
                }
                const bool none = selection == std::to_underlying(IntVarBranch::SEL_NONE);
                const bool random = selection == std::to_underlying(IntVarBranch::SEL_RND);
                if (selection > last || (i > 0 && none) || (i + 1 < count && (none || random)))
                    return false;
            }
            return true;
        }

        /**
         * Whether branch record \a record of the family of \a Var in \a s
         * has the functions that its \a count variable selections of
         * \a selections need, and a value function when \a value_commit
         * holds. The family's function pool may not outgrow its \a records.
         */
        template <class Var>
        bool
        valid_branch_functions(const ModelDetail::Records& s, std::uint32_t record, std::size_t records,
                               const unsigned char (&selections)[max_tiebreak_selectors], unsigned int count,
                               bool value_commit) {
            if (s.custom && branch_function_pool<Var>(*s.custom).size() > records)
                return false;
            const BranchFunctions<Var>* functions = branch_functions<Var>(s, record);
            for (unsigned int i = 0; i < count && i < max_tiebreak_selectors; i++)
                if (is_merit_selection(selections[i]) && !(functions && functions->merits[i]))
                    return false;
            return !value_commit || (functions && functions->value);
        }

        /**
         * Whether \a functions hold solution values exactly when
         * \a solution_guided, and a last-conflict size only when
         * \a last_conflict allows one.
         */
        template <class Var>
        bool
        valid_branch_payload(const BranchFunctions<Var>* functions, bool solution_guided, bool last_conflict) {
            if (!functions)
                return !solution_guided;
            return static_cast<bool>(functions->solution_values) == solution_guided && functions->last_conflict >= 0 &&
                   (last_conflict || functions->last_conflict == 0);
        }

        /**
         * Whether the symmetries of branch record \a record of the family of
         * \a Var in \a s fit its \a count variables: positions below
         * \a count, sequence sizes that divide their entries, and range
         * bounds in pairs. The family's symmetry pool may not outgrow its
         * \a records.
         */
        template <class Var>
        bool
        valid_branch_symmetries(const ModelDetail::Records& s, std::uint32_t record, std::size_t records,
                                std::uint32_t count) {
            if (s.custom && branch_symmetry_pool<Var>(*s.custom).size() > records)
                return false;
            const BranchSymmetries* symmetries = branch_symmetries<Var>(s, record);
            if (!symmetries)
                return true;
            for (const BranchSymmetries::Symmetry& symmetry : symmetries->symmetries) {
                if (symmetry.count == 0 || symmetry.first > symmetries->entries.size() ||
                    symmetry.count > symmetries->entries.size() - symmetry.first)
                    return false;
                const int* entries = symmetries->entries.data() + symmetry.first;
                switch (symmetry.kind) {
                case BranchSymmetryKind::VariableSequences:
                case BranchSymmetryKind::ValueSequences:
                    if (symmetry.sequence_size == 0 || symmetry.count % symmetry.sequence_size != 0)
                        return false;
                    break;
                case BranchSymmetryKind::Values:
                    if (symmetry.count % 2 != 0)
                        return false;
                    break;
                default:
                    break;
                }
                if (symmetry.kind == BranchSymmetryKind::Variables ||
                    symmetry.kind == BranchSymmetryKind::VariableSequences)
                    for (std::uint32_t i = 0; i < symmetry.count; i++)
                        if (entries[i] < 0 || std::cmp_greater_equal(entries[i], count))
                            return false;
            }
            return true;
        }

        /**
         * Whether \a s holds the selector states from \a first on that the
         * \a count variable selections of \a selections and the value selector
         * with \a value_state keep, with every decay in [0, 1].
         */
        bool
        valid_branch_states(const ModelDetail::Store& s, std::uint32_t first,
                            const unsigned char (&selections)[max_tiebreak_selectors], unsigned int count,
                            BranchStateKind value_state) {
            BranchStateKind kinds[max_tiebreak_selectors + 1];
            unsigned int states = 0;
            for (unsigned int i = 0; i < count; i++)
                if (const BranchStateKind kind = variable_selection_state(selections[i]); kind != BranchStateKind::None)
                    kinds[states++] = kind;
            if (value_state != BranchStateKind::None)
                kinds[states++] = value_state;
            if (states == 0)
                return first == std::numeric_limits<std::uint32_t>::max();
            if (!s.branch_states || first >= s.branch_states->selectors.size() ||
                states > s.branch_states->selectors.size() - first)
                return false;
            for (unsigned int i = 0; i < states; i++) {
                const double decay = s.branch_states->selectors[first + i].decay;
                if (kinds[i] == BranchStateKind::Decay && !(decay >= 0.0 && decay <= 1.0))
                    return false;
            }
            return true;
        }

#endif

        void
        validate_packing(const ModelDetail::Store& s) {
            ModelDetail::BitPool preceding(s.scheduling ? s.scheduling->packing.records.size() : 0, false);
            for (const auto& op : s.operations) {
                if (op.kind == ModelDetail::OperationKind::PackingAssign) {
                    if (!s.scheduling || op.index >= s.scheduling->packing.assignments.size())
                        throw ModelInvalidState("Model::compile: corrupt packing assignment");
                    const auto& r = s.scheduling->packing.assignments[op.index];
                    if (r.producer >= s.scheduling->packing.records.size() ||
                        s.scheduling->packing.records[r.producer].kind != ModelDetail::PackingKind::Multidimensional ||
                        (r.selection != std::to_underlying(IntAssign::SEL_MIN) &&
                         r.selection != std::to_underlying(IntAssign::SEL_MED) &&
                         r.selection != std::to_underlying(IntAssign::SEL_MAX)))
                        throw ModelInvalidState("Model::compile: corrupt packing assignment");
                    if (!preceding[r.producer])
                        throw ModelInvalidState("Model::compile: packing assignment precedes producer");
                    continue;
                }
                if (op.kind != ModelDetail::OperationKind::Packing)
                    continue;
                if (!s.scheduling || op.index >= s.scheduling->packing.records.size())
                    throw ModelInvalidState("Model::compile: corrupt packing record index");
                const auto& r = s.scheduling->packing.records[op.index];
                if (static_cast<unsigned char>(r.kind) >
                        static_cast<unsigned char>(ModelDetail::PackingKind::Multidimensional) ||
                    !ModelDetail::valid_propagation_level(r.ipl))
                    throw ModelInvalidState("Model::compile: corrupt packing record");
                const bool knapsack = r.kind == ModelDetail::PackingKind::Knapsack;
                const bool rectangle = rectangle_kind(r.kind);
                const bool multi = r.kind == ModelDetail::PackingKind::Multidimensional;
                const std::uint64_t variables = ModelDetail::packing_variable_width(r);
                const std::uint64_t values = ModelDetail::packing_value_width(r);
                const std::uint64_t presences = ModelDetail::packing_presence_width(r);
                if (variables > UINT32_MAX || values > UINT32_MAX || (knapsack && (r.second_count || r.offset)) ||
                    (rectangle &&
                     (r.second_count || r.offset ||
                      (r.flags & ~(ModelDetail::PackingFlag::fixed_sizes | ModelDetail::PackingFlag::optional |
                                   ModelDetail::PackingFlag::explicit_ends)) ||
                      ((r.flags & ModelDetail::PackingFlag::explicit_ends) &&
                       (r.kind != ModelDetail::PackingKind::RectangleStrict ||
                        (r.flags & ModelDetail::PackingFlag::fixed_sizes))))) ||
                    (!rectangle && r.flags) ||
                    (multi &&
                     (r.offset <= 0 || r.first_count % static_cast<unsigned int>(r.offset) != 0 ||
                      static_cast<std::uint64_t>(r.second_count) * r.offset > std::numeric_limits<int>::max() ||
                      r.first_count > std::numeric_limits<int>::max())) ||
                    !ModelDetail::valid_span(r.variable_first, variables, s.scheduling->packing.variables.size()) ||
                    !ModelDetail::valid_span(r.value_first, values, s.scheduling->packing.values.size()) ||
                    !ModelDetail::valid_span(r.presence_first, presences, s.scheduling->packing.presences.size()))
                    throw ModelInvalidState("Model::compile: corrupt packing pools");
                if (!knapsack && !rectangle && !multi && r.first_count)
                    try {
                        Int::Limits::check(static_cast<long long>(r.offset) + r.first_count - 1, "Model::compile");
                    } catch (const Int::OutOfLimits&) {
                        throw ModelInvalidState("Model::compile: corrupt packing bin range");
                    }
                for (std::uint64_t i = 0; i < variables; i++)
                    if (s.scheduling->packing.variables[r.variable_first + i] >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt packing variable");
                for (std::uint64_t i = 0; i < values; i++)
                    if (s.scheduling->packing.values[r.value_first + i] < 0)
                        throw ModelInvalidState("Model::compile: corrupt packing weight");
                if (presences)
                    for (std::uint32_t i = 0; i < presences; i++)
                        if (s.scheduling->packing.presences[r.presence_first + i] >= s.bool_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt packing presence");
                if (multi)
                    preceding.set(op.index, true);
            }
        }

        void
        validate_array_updates(const ModelDetail::Store& s) {
            for (const auto& op : s.operations) {
                if (op.kind != ModelDetail::OperationKind::ArrayUpdate)
                    continue;
                if (!s.globals || op.index >= s.globals->array_updates.records.size())
                    throw ModelInvalidState("Model::compile: corrupt array update record index");
                const auto& r = s.globals->array_updates.records[op.index];
                const std::uint64_t width = 2ULL * r.input_count + 2ULL * r.update_count;
                if (static_cast<unsigned char>(r.kind) >
                        static_cast<unsigned char>(ModelDetail::ArrayUpdateKind::WritesSeq) ||
                    (r.kind == ModelDetail::ArrayUpdateKind::Write && r.update_count != 1U) || width > UINT32_MAX ||
                    !ModelDetail::valid_span(r.variable_first, width, s.globals->array_updates.variables.size()) ||
                    !ModelDetail::valid_propagation_level(r.ipl))
                    throw ModelInvalidState("Model::compile: corrupt array update record");
                if (r.update_count && r.input_count) {
                    try {
                        Int::Limits::check(static_cast<long long>(r.offset) + r.input_count - 1U, "Model::compile");
                    } catch (const Int::OutOfLimits&) {
                        throw ModelInvalidState("Model::compile: corrupt array update index range");
                    }
                }
                for (std::uint64_t i = 0; i < width; i++)
                    if (s.globals->array_updates.variables[r.variable_first + i] >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt array update variable");
            }
        }

#ifdef GECODE_HAS_FLOAT_VARS
        /// The float module of \a s, which float operations require.
        const ModelDetail::FloatModule&
        float_module(const ModelDetail::Store& s) {
            if (!s.floats)
                throw ModelInvalidState("Model::compile: corrupt float record index");
            return *s.floats;
        }

        template <class Record>
        void
        require_float_record(const ModelDetail::Pool<Record>& records, const ModelDetail::Operation& op) {
            if (op.index >= records.size())
                throw ModelInvalidState("Model::compile: corrupt float record index");
        }

        void
        validate_float_piecewise_record(const ModelDetail::FloatModule& f, std::uint32_t record_index) {
            if (record_index >= f.piecewise_records.size())
                throw ModelInvalidState("Model::compile: corrupt piecewise record index");
            const auto& q = f.piecewise_records[record_index];
            const std::size_t width = q.kind == ModelDetail::FloatPiecewiseKind::Continuous ? 2U : 4U;
            if (static_cast<unsigned char>(q.kind) >
                    static_cast<unsigned char>(ModelDetail::FloatPiecewiseKind::NonContinuous) ||
                !q.count || q.first > f.piecewise_values.size() ||
                width * q.count > f.piecewise_values.size() - q.first || q.x >= f.domains.size() ||
                q.y >= f.domains.size())
                throw ModelInvalidState("Model::compile: corrupt piecewise record");
        }

        void
        validate_float_neural_record(const ModelDetail::FloatModule& f, std::uint32_t record_index) {
            if (record_index >= f.neural_records.size())
                throw ModelInvalidState("Model::compile: corrupt float neural index");
            const auto& q = f.neural_records[record_index];
            const std::uint32_t variables = q.input_count + q.output_count;
            const std::uint32_t ids = variables + q.edge_count + q.node_count;
            const std::uint64_t value_width = 3ULL * q.node_count + q.edge_count;
            const std::int64_t node_end = static_cast<std::int64_t>(q.node_offset) + q.node_count;
            const std::int64_t edge_end = static_cast<std::int64_t>(q.edge_offset) + q.edge_count;
            if (!q.node_count || !q.edge_count || variables < q.input_count || ids < variables || ids < q.edge_count ||
                value_width > UINT32_MAX ||
                !ModelDetail::valid_span(q.variable_first, variables, f.neural_variables.size()) ||
                !ModelDetail::valid_span(q.id_first, ids, f.neural_ids.size()) ||
                !ModelDetail::valid_span(q.value_first, static_cast<std::uint32_t>(value_width),
                                         f.neural_values.size()) ||
                node_end > static_cast<std::int64_t>(std::numeric_limits<int>::max()) + 1 ||
                edge_end > static_cast<std::int64_t>(std::numeric_limits<int>::max()) + 1 ||
                static_cast<unsigned char>(q.activation) > static_cast<unsigned char>(ModelNeuronType::Softplus))
                throw ModelInvalidState("Model::compile: corrupt float neural record");
#ifndef GECODE_HAS_MPFR
            if (q.activation == ModelNeuronType::Softplus)
                throw ModelInvalidState("Model::compile: corrupt MPFR-disabled float neural record");
#endif
            for (std::uint32_t i = 0; i < variables; i++)
                if (f.neural_variables[q.variable_first + i] >= f.domains.size())
                    throw ModelInvalidState("Model::compile: corrupt float neural variable");
            for (std::uint32_t i = 0; i < q.input_count + q.output_count + q.edge_count; i++)
                if (const int id = f.neural_ids[q.id_first + i];
                    id < q.node_offset || static_cast<std::int64_t>(id) >= node_end)
                    throw ModelInvalidState("Model::compile: corrupt float neural node id");
            const auto first = q.id_first + q.input_count + q.output_count + q.edge_count;
            for (std::uint32_t i = 0; i < q.node_count; i++) {
                const int edge = f.neural_ids[first + i];
                if (edge < q.edge_offset || static_cast<std::int64_t>(edge) >= edge_end ||
                    (i && edge < f.neural_ids[first + i - 1]))
                    throw ModelInvalidState("Model::compile: corrupt float neural edge span");
            }
        }

        void
        validate_float_conditional_record(const ModelDetail::Store& s, std::uint32_t record_index) {
            const auto& f = float_module(s);
            if (record_index >= f.conditional_records.size())
                throw ModelInvalidState("Model::compile: corrupt float conditional index");
            const auto& q = f.conditional_records[record_index];
            const bool literal = q.kind == ModelDetail::FloatConditionalKind::Literal ||
                                 q.kind == ModelDetail::FloatConditionalKind::OptionalLiteral;
            const bool optional = q.kind == ModelDetail::FloatConditionalKind::OptionalLiteral ||
                                  q.kind == ModelDetail::FloatConditionalKind::OptionalVariable;
            if (static_cast<unsigned char>(q.kind) >
                    static_cast<unsigned char>(ModelDetail::FloatConditionalKind::OptionalVariable) ||
                !ModelDetail::valid_span(q.control_first, q.count, f.conditional_controls.size()) ||
                !ModelDetail::valid_span(q.branch_first, q.count,
                                         literal ? f.conditional_literals.size() : f.conditional_branches.size()) ||
                (optional && !ModelDetail::valid_span(q.presence_first, q.count, f.conditional_presences.size())) ||
                q.result >= f.domains.size() || (optional && q.result_presence >= s.bool_domains.size()))
                throw ModelInvalidState("Model::compile: corrupt float conditional record");
            for (std::uint32_t i = 0; i < q.count; i++) {
                if (f.conditional_controls[q.control_first + i] >= s.bool_domains.size())
                    throw ModelInvalidState("Model::compile: corrupt float conditional control");
                if (!literal && f.conditional_branches[q.branch_first + i] >= f.domains.size())
                    throw ModelInvalidState("Model::compile: corrupt float conditional branch");
                if (q.kind == ModelDetail::FloatConditionalKind::OptionalVariable &&
                    f.conditional_presences[q.presence_first + i] >= s.bool_domains.size())
                    throw ModelInvalidState("Model::compile: corrupt float conditional presence");
                if (q.kind == ModelDetail::FloatConditionalKind::OptionalLiteral &&
                    f.conditional_presences[q.presence_first + i] > 1U)
                    throw ModelInvalidState("Model::compile: corrupt float conditional literal presence");
            }
        }

        void
        validate_float_order_record(const ModelDetail::Store& s, std::uint32_t record_index) {
            using ModelDetail::FloatOrderOpcode;
            const auto& f = float_module(s);
            if (record_index >= f.orders.size())
                throw ModelInvalidState("Model::compile: corrupt float-order index");
            const auto& r = f.orders[record_index];
            if (r.opcode > FloatOrderOpcode::ArgMaximum ||
                !ModelDetail::valid_span(r.first, r.count, f.array_variables.size()))
                throw ModelInvalidState("Model::compile: corrupt float-order record");
            for (std::uint32_t i = 0; i < r.count; i++)
                if (f.array_variables[r.first + i] >= f.domains.size())
                    throw ModelInvalidState("Model::compile: corrupt float-order operand");
            if (r.optional) {
                if (!ModelDetail::valid_span(r.presence_first, r.count, f.array_presences.size()))
                    throw ModelInvalidState("Model::compile: corrupt float-order presence span");
                for (std::uint32_t i = 0; i < r.count; i++)
                    if (f.array_presences[r.presence_first + i] >= s.bool_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt float-order presence");
            }
            const bool options = r.optional || r.tiebreak || r.weak;
            switch (r.opcode) {
            case FloatOrderOpcode::LexLess:
            case FloatOrderOpcode::LexLessEqual:
                if (options || !ModelDetail::valid_span(r.second_first, r.second_count, f.array_variables.size()))
                    throw ModelInvalidState("Model::compile: corrupt float lex record");
                for (std::uint32_t i = 0; i < r.second_count; i++)
                    if (f.array_variables[r.second_first + i] >= f.domains.size())
                        throw ModelInvalidState("Model::compile: corrupt float lex operand");
                break;
            case FloatOrderOpcode::Sort:
                if (options || r.second_count != r.count ||
                    !ModelDetail::valid_span(r.second_first, r.count, f.array_variables.size()))
                    throw ModelInvalidState("Model::compile: corrupt float sort record");
                for (std::uint32_t i = 0; i < r.count; i++)
                    if (f.array_variables[r.second_first + i] >= f.domains.size())
                        throw ModelInvalidState("Model::compile: corrupt float sort output");
                break;
            case FloatOrderOpcode::ArgSort:
                if (r.optional || r.weak || r.second_count != r.count ||
                    !ModelDetail::valid_span(r.second_first, r.count, f.array_integers.size()))
                    throw ModelInvalidState("Model::compile: corrupt float arg-sort record");
                for (std::uint32_t i = 0; i < r.count; i++)
                    if (f.array_integers[r.second_first + i] >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt float arg-sort output");
                break;
            case FloatOrderOpcode::Minimum:
            case FloatOrderOpcode::Maximum:
                if (!r.count || r.tiebreak || r.weak || r.result >= f.domains.size())
                    throw ModelInvalidState("Model::compile: corrupt float extrema record");
                break;
            case FloatOrderOpcode::ArgMinimum:
            case FloatOrderOpcode::ArgMaximum:
                if ((!r.count && !r.weak) || r.result >= s.int_domains.size() ||
                    (r.weak && ((r.count && !r.optional) || r.result_presence >= s.bool_domains.size())))
                    throw ModelInvalidState("Model::compile: corrupt float argument record");
                break;
            case FloatOrderOpcode::Increasing:
            case FloatOrderOpcode::StrictIncreasing:
            case FloatOrderOpcode::Decreasing:
            case FloatOrderOpcode::StrictDecreasing:
                if (r.tiebreak || r.weak)
                    throw ModelInvalidState("Model::compile: corrupt float order flags");
                break;
            }
        }

        void
        validate_floats(const ModelDetail::Store& s) {
            using ModelDetail::OperationKind;
            for (const auto& op : s.operations) {
                switch (op.kind) {
                case OperationKind::FloatChannel: {
                    if (!s.floats || op.index >= s.floats->int_float_channels.size())
                        throw ModelInvalidState("Model::compile: corrupt int-float channel index");
                    const auto& r = s.floats->int_float_channels[op.index];
                    if (r.integer >= s.int_domains.size() || r.floating >= s.floats->domains.size() ||
                        r.opcode != ModelDetail::IntFloatChannelOpcode::Channel)
                        throw ModelInvalidState("Model::compile: corrupt int-float channel record");
                    break;
                }
                case OperationKind::FloatRelation:
                    require_float_record(float_module(s).relations, op);
                    break;
                case OperationKind::FloatLinear:
                    require_float_record(float_module(s).linears, op);
                    break;
                case OperationKind::FloatArithmetic:
                    require_float_record(float_module(s).arithmetic, op);
                    break;
                case OperationKind::FloatArray:
                    require_float_record(float_module(s).arrays, op);
                    break;
                case OperationKind::FloatPiecewise:
                    validate_float_piecewise_record(float_module(s), op.index);
                    break;
                case OperationKind::FloatConditional:
                    validate_float_conditional_record(s, op.index);
                    break;
                case OperationKind::FloatNeural:
                    validate_float_neural_record(float_module(s), op.index);
                    break;
                case OperationKind::FloatOrder:
                    validate_float_order_record(s, op.index);
                    break;
                default:
                    break;
                }
            }
        }

        void
        validate_float_branches(const ModelDetail::Store& s) {
            for (const auto& op : s.operations)
                if (op.kind == ModelDetail::OperationKind::FloatBranch) {
                    if (!s.floats || op.index >= s.floats->branches.size())
                        throw ModelInvalidState("Model::compile: corrupt float branch index");
                    const auto& r = s.floats->branches[op.index];
                    if (!ModelDetail::valid_span(r.first, r.count, s.floats->branch_variables.size()) ||
                        r.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
                        throw ModelInvalidState("Model::compile: corrupt float branch span");
                    for (std::uint32_t i = 0; i < r.count; i++)
                        if (s.floats->branch_variables[r.first + i] >= s.floats->domains.size())
                            throw ModelInvalidState("Model::compile: corrupt float branch variable");
                    const unsigned char value = value_code(r.value_selection);
                    const bool assignment = is_assignment(r.value_selection);
                    const bool value_commit = value == std::to_underlying(FloatValBranch::SEL_VAL_COMMIT);
                    const bool solution_guided =
                        !assignment && is_solution_selection(static_cast<FloatValBranch::Select>(value));
                    const unsigned char last_value = assignment
                                                         ? std::to_underlying(FloatAssign::SEL_VAL_COMMIT)
                                                         : std::to_underlying(FloatValBranch::SEL_SOLUTION_SPLIT_RND);
                    if (!valid_var_selections(r.variable_selections, r.variable_count,
                                              std::to_underlying(FloatVarBranch::SEL_CHB_SIZE_MAX)) ||
                        r.completion > 1 || value > last_value || (r.completion && assignment) ||
                        !valid_branch_functions<FloatVar>(s, op.index, s.floats->branches.size(), r.variable_selections,
                                                          r.variable_count, value_commit) ||
                        !valid_branch_payload(branch_functions<FloatVar>(s, op.index), solution_guided, !assignment) ||
                        (r.completion && branch_functions<FloatVar>(s, op.index)))
                        throw ModelInvalidState("Model::compile: corrupt float branch selector");
                    if (!valid_branch_states(s, r.state_index, r.variable_selections, r.variable_count,
                                             float_value_state(r.value_selection)))
                        throw ModelInvalidState("Model::compile: corrupt float branch state");
                }
        }
#endif

        /// Whether a cumulative scheduling record of \a kind may have explicit
        /// ends.
        bool
        takes_explicit_ends(ModelDetail::CumulativeSchedulingKind kind) {
            using Kind = ModelDetail::CumulativeSchedulingKind;
            switch (kind) {
            case Kind::Cumulative:
            case Kind::OptionalCumulative:
            case Kind::Cumulatives:
            case Kind::FlexibleUnary:
            case Kind::OptionalFlexibleUnary:
                return true;
            case Kind::OptionalCumulatives:
            case Kind::FixedCumulative:
            case Kind::FixedCumulatives:
                return false;
            }
            return false;
        }

        /// Whether a cumulative scheduling record of \a kind may have typed
        /// tasks.
        bool
        takes_task_types(ModelDetail::CumulativeSchedulingKind kind) {
            using Kind = ModelDetail::CumulativeSchedulingKind;
            return kind == Kind::Cumulative || kind == Kind::OptionalCumulative || kind == Kind::FlexibleUnary ||
                   kind == Kind::OptionalFlexibleUnary;
        }

        void
        validate_unary_scheduling(const ModelDetail::Store& s) {
            for (const auto& operation : s.operations) {
                if (operation.kind == ModelDetail::OperationKind::SpanScheduling) {
                    if (!s.scheduling || operation.index >= s.scheduling->span_records.size())
                        throw ModelInvalidState("Model::compile: corrupt span scheduling record index");
                    const auto& r = s.scheduling->span_records[operation.index];
                    if (static_cast<unsigned int>(r.kind) >
                            static_cast<unsigned int>(ModelDetail::SpanSchedulingKind::Alternative) ||
                        !ModelDetail::valid_propagation_level(r.ipl) || r.count > (UINT32_MAX - 2U) / 2U ||
                        !ModelDetail::valid_span(r.variable_first, 2U + 2U * r.count,
                                                 s.scheduling->span_variables.size()) ||
                        !ModelDetail::valid_span(r.presence_first, 1U + r.count, s.scheduling->span_presences.size()))
                        throw ModelInvalidState("Model::compile: corrupt span scheduling record");
                    for (std::uint32_t i = 0; i < 2U + 2U * r.count; i++)
                        if (s.scheduling->span_variables[r.variable_first + i] >= s.int_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt span scheduling variable");
                    for (std::uint32_t i = 0; i < 1U + r.count; i++)
                        if (s.scheduling->span_presences[r.presence_first + i] >= s.bool_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt span scheduling presence");
                    continue;
                }
                if (operation.kind == ModelDetail::OperationKind::CumulativeScheduling) {
                    if (!s.scheduling || operation.index >= s.scheduling->cumulative_records.size())
                        throw ModelInvalidState("Model::compile: corrupt cumulative scheduling record index");
                    const auto& r = s.scheduling->cumulative_records[operation.index];
                    if (static_cast<unsigned int>(r.kind) >
                            static_cast<unsigned int>(ModelDetail::CumulativeSchedulingKind::OptionalFlexibleUnary) ||
                        r.upper > 1U || !ModelDetail::valid_propagation_level(r.ipl) ||
                        (r.flags & ~ModelDetail::CumulativeSchedulingFlag::all) != 0 ||
                        (ModelDetail::has_explicit_ends(r) && !takes_explicit_ends(r.kind)) ||
                        (ModelDetail::has_task_types(r) &&
                         (ModelDetail::has_explicit_ends(r) || !takes_task_types(r.kind))))
                        throw ModelInvalidState("Model::compile: corrupt cumulative scheduling record");
                    const std::uint32_t vw = cumulative_variable_width(r);
                    const std::uint32_t xw = cumulative_value_width(r);
                    if (!ModelDetail::valid_span(r.variable_first, vw, s.scheduling->cumulative_variables.size()) ||
                        !ModelDetail::valid_span(r.value_first, xw, s.scheduling->cumulative_values.size()))
                        throw ModelInvalidState("Model::compile: corrupt cumulative scheduling pools");
                    // The task types follow the fixed times.
                    for (std::uint32_t i = 0; ModelDetail::has_task_types(r) && i < r.count; i++) {
                        const int type = s.scheduling->cumulative_values[r.value_first + r.count + i];
                        if (type < 0 || type > std::to_underlying(TT_FIXED_END))
                            throw ModelInvalidState("Model::compile: corrupt cumulative task type");
                    }
                    for (std::uint32_t i = 0; i < vw; i++)
                        if (s.scheduling->cumulative_variables[r.variable_first + i] >= s.int_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt cumulative variable");
                    const bool optional = ModelDetail::has_task_presences(r.kind);
                    if (optional && !ModelDetail::valid_span(r.presence_first, r.count, s.scheduling->presences.size()))
                        throw ModelInvalidState("Model::compile: corrupt cumulative presence pool");
                    if (optional)
                        for (std::uint32_t i = 0; i < r.count; i++)
                            if (s.scheduling->presences[r.presence_first + i] >= s.bool_domains.size())
                                throw ModelInvalidState("Model::compile: corrupt cumulative presence");
                    if (ModelDetail::has_capacity_variable(r) && r.capacity >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt cumulative capacity");
                    continue;
                }
                if (operation.kind != ModelDetail::OperationKind::UnaryScheduling)
                    continue;
                if (!s.scheduling || operation.index >= s.scheduling->unary_records.size())
                    throw ModelInvalidState("Model::compile: corrupt unary scheduling record index");
                const auto& r = s.scheduling->unary_records[operation.index];
                if (r.optional > 1U || !ModelDetail::valid_propagation_level(r.ipl) ||
                    !ModelDetail::valid_span(r.first, r.count, s.scheduling->starts.size()) ||
                    !ModelDetail::valid_span(r.first, r.count, s.scheduling->durations.size()) ||
                    (r.optional && !ModelDetail::valid_span(r.presence_first, r.count, s.scheduling->presences.size())))
                    throw ModelInvalidState("Model::compile: corrupt unary scheduling record");
                for (std::uint32_t i = 0; i < r.count; i++) {
                    const auto start = s.scheduling->starts[r.first + i];
                    const int duration = s.scheduling->durations[r.first + i];
                    if (start >= s.int_domains.size() || duration < 0)
                        throw ModelInvalidState("Model::compile: corrupt unary scheduling task");
                    try {
                        Int::Limits::check(static_cast<long long>(s.int_domains[start].max) + duration,
                                           "Model::compile");
                    } catch (const Int::OutOfLimits&) {
                        throw ModelInvalidState("Model::compile: corrupt unary scheduling end bound");
                    }
                    if (r.optional && s.scheduling->presences[r.presence_first + i] >= s.bool_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt unary scheduling presence");
                }
            }
        }

        void
        validate_orders(const ModelDetail::Store& s) {
            for (const auto& op : s.operations)
                if (op.kind == ModelDetail::OperationKind::Order) {
                    if (!s.globals || op.index >= s.globals->orders.records.size())
                        throw ModelInvalidState("Model::compile: corrupt order record index");
                    const auto& r = s.globals->orders.records[op.index];
                    if (static_cast<unsigned char>(r.kind) > static_cast<unsigned char>(ModelDetail::OrderKind::Set) ||
                        static_cast<unsigned char>(r.opcode) >
                            static_cast<unsigned char>(ModelDetail::OrderOpcode::LexNotEqual) ||
                        r.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
                        r.second_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
                        r.third_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
                        r.presence_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
                        throw ModelInvalidState("Model::compile: corrupt order record");
                    const auto& p = r.kind == ModelDetail::OrderKind::Integer   ? s.globals->orders.integers
                                    : r.kind == ModelDetail::OrderKind::Boolean ? s.globals->orders.booleans
                                                                                : s.globals->orders.sets;
                    if (!ModelDetail::valid_span(r.first, r.count, p.size()) ||
                        !ModelDetail::valid_span(r.second_first, r.second_count, p.size()) ||
                        !ModelDetail::valid_span(r.third_first, r.third_count, p.size()) ||
                        !ModelDetail::valid_span(r.presence_first, r.presence_count,
                                                 s.globals->orders.presences.size()))
                        throw ModelInvalidState("Model::compile: corrupt order span");
                    // An integer Sort may carry its permutation as the third block.
                    if ((r.opcode == ModelDetail::OrderOpcode::Sort || r.opcode == ModelDetail::OrderOpcode::ArgSort) &&
                        (r.count != r.second_count ||
                         (r.third_count != 0 &&
                          (r.opcode != ModelDetail::OrderOpcode::Sort || r.kind != ModelDetail::OrderKind::Integer ||
                           r.third_count != r.count))))
                        throw ModelInvalidState("Model::compile: corrupt order width");
                    if (r.opcode == ModelDetail::OrderOpcode::SortBy &&
                        (r.count != r.second_count || r.count != r.third_count))
                        throw ModelInvalidState("Model::compile: corrupt sort_by width");
                    const bool is_relation_order = r.opcode == ModelDetail::OrderOpcode::StrictIncreasing ||
                                                   r.opcode == ModelDetail::OrderOpcode::StrictDecreasing ||
                                                   r.opcode == ModelDetail::OrderOpcode::LexEqual ||
                                                   r.opcode == ModelDetail::OrderOpcode::LexNotEqual;
                    // Boolean orders take only array disequality among these opcodes.
                    const bool has_relation_kind = r.kind == ModelDetail::OrderKind::Integer ||
                                                   (r.kind == ModelDetail::OrderKind::Boolean &&
                                                    r.opcode == ModelDetail::OrderOpcode::LexNotEqual);
                    if (is_relation_order && (!has_relation_kind || r.presence_count != 0 || r.third_count != 0 ||
                                              ((r.opcode == ModelDetail::OrderOpcode::StrictIncreasing ||
                                                r.opcode == ModelDetail::OrderOpcode::StrictDecreasing) &&
                                               r.second_count != 0)))
                        throw ModelInvalidState("Model::compile: corrupt integer relation order");
                    if ((r.flags & 1U) != (r.presence_count != 0) ||
                        (r.opcode == ModelDetail::OrderOpcode::TaskOrder
                             ? (r.kind != ModelDetail::OrderKind::Integer || r.count != 2 || r.second_count != 0 ||
                                r.third_count != 0 || r.presence_count != 1)
                             : (r.presence_count && r.presence_count != r.count)))
                        throw ModelInvalidState("Model::compile: corrupt order presence span");
                }
        }
        void
        validate_symmetries(const ModelDetail::Store& s) {
            for (const auto& op : s.operations)
                if (op.kind == ModelDetail::OperationKind::Symmetry) {
                    if (!s.globals || op.index >= s.globals->symmetries.records.size())
                        throw ModelInvalidState("Model::compile: corrupt symmetry record index");
                    const auto& r = s.globals->symmetries.records[op.index];
                    if (r.square > 1U || r.rows == 0 || r.width > static_cast<std::uint32_t>(INT_MAX) ||
                        r.rows > static_cast<std::uint32_t>(INT_MAX) || !ModelDetail::valid_propagation_level(r.ipl) ||
                        !ModelDetail::valid_span(r.variable_first, r.variable_count,
                                                 s.globals->symmetries.variables.size()))
                        throw ModelInvalidState("Model::compile: corrupt symmetry record");
                    for (std::uint32_t i = 0; i < r.variable_count; i++)
                        if (s.globals->symmetries.variables[r.variable_first + i] >= s.int_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt symmetry variable");
                    if (r.square) {
                        if (static_cast<std::uint64_t>(r.width) * r.width != r.variable_count || r.rows != 1 ||
                            !ModelDetail::valid_span(r.permutation_first, 0, s.globals->symmetries.permutations.size()))
                            throw ModelInvalidState("Model::compile: corrupt square symmetry");
                    } else {
                        const std::uint64_t n = static_cast<std::uint64_t>(r.rows) * r.width;
                        if (r.width != r.variable_count || n > UINT32_MAX ||
                            !ModelDetail::valid_span(r.permutation_first, static_cast<std::uint32_t>(n),
                                                     s.globals->symmetries.permutations.size()))
                            throw ModelInvalidState("Model::compile: corrupt permutation symmetry");
                        ModelDetail::Pool<unsigned char> seen(r.width, 0);
                        for (std::uint32_t row = 0; row < r.rows; row++) {
                            std::ranges::fill(seen, 0);
                            for (std::uint32_t i = 0; i < r.width; i++) {
                                const auto v =
                                    s.globals->symmetries.permutations[r.permutation_first + row * r.width + i];
                                if (v >= r.width || seen[v])
                                    throw ModelInvalidState("Model::compile: corrupt symmetry permutation");
                                seen[v] = 1;
                            }
                        }
                    }
                }
        }
        void
        validate_output_callbacks(const ModelDetail::Store& s) {
            if (!s.output)
                return;
            if (s.output->callbacks.size() != s.output->callback_records.size())
                throw ModelInvalidState("Model::compile: corrupt output callback records");
            for (const auto& record : s.output->callback_records) {
                if (!ModelDetail::valid_span(record.int_first, record.int_count,
                                             s.output->callback_dependencies.size()) ||
                    !ModelDetail::valid_span(record.bool_first, record.bool_count,
                                             s.output->callback_dependencies.size())
#ifdef GECODE_HAS_FLOAT_VARS
                    || !ModelDetail::valid_span(record.float_first, record.float_count,
                                                s.output->callback_dependencies.size())
#endif
#ifdef GECODE_HAS_SET_VARS
                    ||
                    !ModelDetail::valid_span(record.set_first, record.set_count, s.output->callback_dependencies.size())
#endif
                )
                    throw ModelInvalidState("Model::compile: corrupt output callback dependency span");
                for (std::uint32_t i = 0; i < record.int_count; i++)
                    if (s.output->callback_dependencies[record.int_first + i] >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt output integer dependency");
                for (std::uint32_t i = 0; i < record.bool_count; i++)
                    if (s.output->callback_dependencies[record.bool_first + i] >= s.bool_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt output Boolean dependency");
#ifdef GECODE_HAS_FLOAT_VARS
                for (std::uint32_t i = 0; i < record.float_count; i++)
                    if (!s.floats ||
                        s.output->callback_dependencies[record.float_first + i] >= s.floats->domains.size())
                        throw ModelInvalidState("Model::compile: corrupt output float dependency");
#endif
#ifdef GECODE_HAS_SET_VARS
                for (std::uint32_t i = 0; i < record.set_count; i++)
                    if (!s.sets || s.output->callback_dependencies[record.set_first + i] >= s.sets->domains.size())
                        throw ModelInvalidState("Model::compile: corrupt output set dependency");
#endif
            }
        }
#ifdef GECODE_HAS_SET_VARS
        void
        validate_set_globals(const ModelDetail::Store& s) {
            for (const auto& op : s.operations)
                if (op.kind == ModelDetail::OperationKind::SetGlobal) {
                    if (!s.sets || op.index >= s.sets->globals.records.size())
                        throw ModelInvalidState("Model::compile: corrupt set-global record index");
                    const auto& r = s.sets->globals.records[op.index];
                    const auto& g = s.sets->globals;
                    if (static_cast<unsigned char>(r.kind) >
                            static_cast<unsigned char>(ModelDetail::SetGlobalKind::SumPred) ||
                        !ModelDetail::valid_span(r.set_first, r.set_count, g.sets.size()) ||
                        !ModelDetail::valid_span(r.int_first, r.int_count, g.integers.size()) ||
                        !ModelDetail::valid_span(r.value_first, r.value_count, g.values.size()) ||
                        !ModelDetail::valid_span(r.bound_first, r.bound_count, g.bounds.size()))
                        throw ModelInvalidState("Model::compile: corrupt set-global span");
                    for (std::uint32_t i = 0; i < r.set_count; i++)
                        if (!s.sets || g.sets[r.set_first + i] >= s.sets->domains.size())
                            throw ModelInvalidState("Model::compile: corrupt set-global set index");
                    for (std::uint32_t i = 0; i < r.int_count; i++)
                        if (g.integers[r.int_first + i] >= s.int_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt set-global integer index");
                    const unsigned char terminal = static_cast<unsigned char>((r.flags >> 5) & 3U);
                    if ((r.flags & 1U) && !terminal && r.control >= s.bool_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt set-global control index");
                    if (r.mode > std::to_underlying(RM_RIMP) || !ModelDetail::valid_propagation_level(r.ipl) ||
                        terminal > 2U)
                        throw ModelInvalidState("Model::compile: corrupt set-global control");
                    if (r.kind == ModelDetail::SetGlobalKind::Count) {
                        const bool lit = (r.flags & 4U) != 0;
                        if (r.relation > std::to_underlying(IRT_GR) || (lit && (r.value_count & 1U)) ||
                            (!lit && r.set_count == 0) || ((r.flags & 8U) ? r.bound_count != 1 : r.int_count != 1))
                            throw ModelInvalidState("Model::compile: corrupt set count shape");
                        if (lit)
                            for (std::uint32_t i = 0; i < r.value_count; i += 2)
                                if (g.values[r.value_first + i] > g.values[r.value_first + i + 1] ||
                                    (i && g.values[r.value_first + i] <= g.values[r.value_first + i - 1]))
                                    throw ModelInvalidState("Model::compile: corrupt set count literal");
                    }
                    if (r.kind == ModelDetail::SetGlobalKind::Gcc && r.int_count != r.value_count)
                        throw ModelInvalidState("Model::compile: corrupt set GCC shape");
                    if (r.kind == ModelDetail::SetGlobalKind::GccBounds) {
                        if ((r.bound_count & 1U) || r.value_count != r.bound_count / 2U)
                            throw ModelInvalidState("Model::compile: corrupt set GCC bounds shape");
                        for (std::uint32_t i = 0; i < r.bound_count; i += 2)
                            if (g.bounds[r.bound_first + i] < 0 ||
                                g.bounds[r.bound_first + i] > g.bounds[r.bound_first + i + 1] ||
                                std::cmp_greater(g.bounds[r.bound_first + i + 1], r.set_count))
                                throw ModelInvalidState("Model::compile: corrupt set GCC bounds");
                    }
                    if (r.kind == ModelDetail::SetGlobalKind::Gcc || r.kind == ModelDetail::SetGlobalKind::GccBounds)
                        for (std::uint32_t i = 1; i < r.value_count; i++)
                            if (g.values[r.value_first + i - 1] >= g.values[r.value_first + i])
                                throw ModelInvalidState("Model::compile: corrupt set GCC cover");
                    if (r.kind == ModelDetail::SetGlobalKind::SumPred && (r.int_count != 2 || r.value_count == 0))
                        throw ModelInvalidState("Model::compile: corrupt sum_pred shape");
                }
        }
        void
        validate_set_arrays(const ModelDetail::Store& s) {
            for (const auto& op : s.operations)
                if (op.kind == ModelDetail::OperationKind::SetArray) {
                    if (!s.sets || op.index >= s.sets->array_records.size())
                        throw ModelInvalidState("Model::compile: corrupt set-array record index");
                    const auto& r = s.sets->array_records[op.index];
                    if (static_cast<unsigned char>(r.kind) >
                            static_cast<unsigned char>(ModelDetail::SetArrayKind::AtmostOne) ||
                        !ModelDetail::valid_propagation_level(r.ipl) ||
                        !ModelDetail::valid_span(r.first, r.count, s.sets->array_sets.size()) ||
                        !ModelDetail::valid_span(r.literal_first, r.literal_count, s.sets->array_literals.size()) ||
                        !ModelDetail::valid_span(r.presence_first, r.presence_count, s.sets->array_presences.size()) ||
                        (!(r.flags & 16U) && r.presence_count) || ((r.flags & 16U) && r.presence_count != r.count))
                        throw ModelInvalidState("Model::compile: corrupt set-array record");
                    for (std::uint32_t i = 0; i < r.presence_count; i++)
                        if (s.sets->array_presences[r.presence_first + i] >= s.bool_domains.size())
                            throw ModelInvalidState("Model::compile: corrupt set-array presence index");
                    for (std::uint32_t i = 0; i < r.count; i++)
                        if (s.sets->array_sets[r.first + i] >= s.sets->domains.size())
                            throw ModelInvalidState("Model::compile: corrupt set-array set index");
                    for (std::uint32_t i = 0; i < r.literal_count; i++) {
                        const auto& d = s.sets->array_literals[r.literal_first + i];
                        if (!ModelDetail::valid_span(d.first, 2 * d.lub_ranges, s.sets->array_bounds.size()))
                            throw ModelInvalidState("Model::compile: corrupt set-array literal span");
                    }
                    if ((r.flags & 1U) && r.selector >= s.sets->domains.size())
                        throw ModelInvalidState("Model::compile: corrupt set-array selector");
                    if ((r.flags & 2U) && r.result >= s.sets->domains.size())
                        throw ModelInvalidState("Model::compile: corrupt set-array result");
                    if ((r.flags & 4U) && r.selector >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt set-array index");
                    if ((r.flags & 8U) && r.selector2 >= s.int_domains.size())
                        throw ModelInvalidState("Model::compile: corrupt set-array second index");
                    const bool variable_payload = r.kind != ModelDetail::SetArrayKind::ElementConst &&
                                                  r.kind != ModelDetail::SetArrayKind::SelectConst;
                    if ((variable_payload && r.literal_count != 0) || (!variable_payload && r.count != 0))
                        throw ModelInvalidState("Model::compile: corrupt set-array payload kind");
                    if ((r.flags & 8U) && (!r.width || !r.height || r.width > static_cast<std::uint32_t>(INT_MAX) ||
                                           static_cast<std::uint64_t>(r.width) * r.height !=
                                               (variable_payload ? r.count : r.literal_count)))
                        throw ModelInvalidState("Model::compile: corrupt set-array dimensions");
                    const auto flags = r.flags;
                    switch (r.kind) {
                    case ModelDetail::SetArrayKind::Member:
                        if (flags != 1U && flags != 17U)
                            throw ModelInvalidState("Model::compile: corrupt set-array member shape");
                        break;
                    case ModelDetail::SetArrayKind::Precede:
                        if (flags != 0U && flags != 16U)
                            throw ModelInvalidState("Model::compile: corrupt set-array precede shape");
                        break;
                    case ModelDetail::SetArrayKind::ElementVar:
                    case ModelDetail::SetArrayKind::ElementConst:
                        if ((flags != 6U && flags != 14U) || (variable_payload ? r.count : r.literal_count) == 0)
                            throw ModelInvalidState("Model::compile: corrupt set-array element shape");
                        break;
                    case ModelDetail::SetArrayKind::SelectVar:
                    case ModelDetail::SetArrayKind::SelectConst:
                        if (flags != 3U ||
                            (r.op != std::to_underlying(SOT_UNION) && r.op != std::to_underlying(SOT_INTERSECTION) &&
                             r.op != std::to_underlying(SOT_DISJOINT_UNION)) ||
                            !ModelDetail::valid_span(static_cast<std::uint32_t>(r.a),
                                                     2U * static_cast<std::uint32_t>(r.b), s.sets->array_bounds.size()))
                            throw ModelInvalidState("Model::compile: corrupt set-array selection shape");
                        break;
                    case ModelDetail::SetArrayKind::Union:
                    case ModelDetail::SetArrayKind::Intersect:
                        if (flags != 2U ||
                            (r.op != std::to_underlying(SOT_UNION) && (r.kind != ModelDetail::SetArrayKind::Union ||
                                                                       r.op != std::to_underlying(SOT_DISJOINT_UNION))))
                            throw ModelInvalidState("Model::compile: corrupt set-array aggregate shape");
                        break;
                    case ModelDetail::SetArrayKind::Convex:
                        if (flags != 0U || r.count != 1U)
                            throw ModelInvalidState("Model::compile: corrupt set convex shape");
                        break;
                    case ModelDetail::SetArrayKind::Sequence:
                        if (flags != 0U)
                            throw ModelInvalidState("Model::compile: corrupt set sequence shape");
                        break;
                    case ModelDetail::SetArrayKind::SequenceUnion:
                        if (flags != 1U)
                            throw ModelInvalidState("Model::compile: corrupt set sequence-union shape");
                        break;
                    case ModelDetail::SetArrayKind::AtmostOne:
                        if (flags != 0U || r.a < 0 || std::cmp_greater(r.a, Set::Limits::card))
                            throw ModelInvalidState("Model::compile: corrupt set atmost-one shape");
                        break;
                    }
                }
        }
        void
        validate_set_channels(const ModelDetail::Store& s) {
            for (const auto& op : s.operations)
                if (op.kind == ModelDetail::OperationKind::SetChannel) {
                    if (!s.sets || op.index >= s.sets->channel_records.size())
                        throw ModelInvalidState("Model::compile: corrupt set-channel record index");
                    const auto& r = s.sets->channel_records[op.index];
                    if (static_cast<unsigned char>(r.kind) >
                            static_cast<unsigned char>(ModelDetail::SetChannelKind::Roots) ||
                        !ModelDetail::valid_propagation_level(r.ipl) ||
                        (r.sizing != ModelDetail::RootsSizing::Native &&
                         (r.sizing != ModelDetail::RootsSizing::Exact || r.kind != ModelDetail::SetChannelKind::Roots)))
                        throw ModelInvalidState("Model::compile: corrupt set-channel record");
                    const auto& pool = r.kind == ModelDetail::SetChannelKind::BoolSet      ? s.sets->channel_bools
                                       : r.kind == ModelDetail::SetChannelKind::SetInverse ? s.sets->channel_sets
                                                                                           : s.sets->channel_ints;
                    if (!ModelDetail::valid_span(r.first, r.first_count, pool.size()) ||
                        !ModelDetail::valid_span(r.second, r.second_count, s.sets->channel_sets.size()))
                        throw ModelInvalidState("Model::compile: corrupt set-channel span");
                    for (std::uint32_t i = 0; i < r.first_count; i++) {
                        auto v = pool[r.first + i];
                        if ((r.kind == ModelDetail::SetChannelKind::BoolSet      ? v >= s.bool_domains.size()
                             : r.kind == ModelDetail::SetChannelKind::SetInverse ? v >= s.sets->domains.size()
                                                                                 : v >= s.int_domains.size()))
                            throw ModelInvalidState("Model::compile: corrupt set-channel operand");
                    }
                    for (std::uint32_t i = 0; i < r.second_count; i++)
                        if (s.sets->channel_sets[r.second + i] >= s.sets->domains.size())
                            throw ModelInvalidState("Model::compile: corrupt set-channel set operand");
                    if ((r.kind == ModelDetail::SetChannelKind::Sorted ||
                         r.kind == ModelDetail::SetChannelKind::BoolSet ||
                         r.kind == ModelDetail::SetChannelKind::Range ||
                         r.kind == ModelDetail::SetChannelKind::Roots) &&
                        r.selector >= s.sets->domains.size())
                        throw ModelInvalidState("Model::compile: corrupt set-channel selector");
                    if ((r.kind == ModelDetail::SetChannelKind::Range ||
                         r.kind == ModelDetail::SetChannelKind::Roots) &&
                        r.result >= s.sets->domains.size())
                        throw ModelInvalidState("Model::compile: corrupt set-channel result");
                }
        }
        void
        validate_set_branches(const ModelDetail::Store& s) {
            for (const auto& op : s.operations)
                if (op.kind == ModelDetail::OperationKind::SetBranch) {
                    if (!s.sets || op.index >= s.sets->branches.size())
                        throw ModelInvalidState("Model::compile: corrupt set branch index");
                    const auto& r = s.sets->branches[op.index];
                    if (!ModelDetail::valid_span(r.first, r.count, s.sets->branch_variables.size()) ||
                        r.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
                        throw ModelInvalidState("Model::compile: corrupt set branch span");
                    for (std::uint32_t i = 0; i < r.count; i++)
                        if (s.sets->branch_variables[r.first + i] >= s.sets->domains.size())
                            throw ModelInvalidState("Model::compile: corrupt set branch variable");
                    const unsigned char value = value_code(r.value_selection);
                    const bool assignment = is_assignment(r.value_selection);
                    const bool value_commit = value == std::to_underlying(SetValBranch::SEL_VAL_COMMIT);
                    const bool symmetric = branch_symmetries<SetVar>(s, op.index) != nullptr;
                    const bool solution_guided =
                        !assignment && is_solution_selection(static_cast<SetValBranch::Select>(value));
                    const unsigned char last_value = assignment
                                                         ? std::to_underlying(SetAssign::SEL_VAL_COMMIT)
                                                         : std::to_underlying(SetValBranch::SEL_SOLUTION_RND_EXC);
                    if (!valid_var_selections(r.variable_selections, r.variable_count,
                                              std::to_underlying(SetVarBranch::SEL_CHB_SIZE_MAX)) ||
                        r.completion > 1 || value > last_value || (assignment && (r.completion || symmetric)) ||
                        (solution_guided && symmetric) ||
                        !valid_branch_functions<SetVar>(s, op.index, s.sets->branches.size(), r.variable_selections,
                                                        r.variable_count, value_commit) ||
                        !valid_branch_payload(branch_functions<SetVar>(s, op.index), solution_guided,
                                              !assignment && !symmetric) ||
                        (r.completion && branch_functions<SetVar>(s, op.index)) ||
                        !valid_branch_symmetries<SetVar>(s, op.index, s.sets->branches.size(), r.count) ||
                        (r.completion && branch_symmetries<SetVar>(s, op.index)) ||
                        !valid_branch_states(s, r.state_index, r.variable_selections, r.variable_count,
                                             set_value_state(r.value_selection)))
                        throw ModelInvalidState("Model::compile: corrupt set branch selector");
                }
        }
#endif

    } // namespace

    /// Return whether every record of \a s is structurally sound.
    bool
    has_sound_records(const ModelDetail::Store& s) {
        try {
#ifdef GECODE_HAS_FLOAT_VARS
            validate_floats(s);
            validate_float_branches(s);
#endif
            validate_unary_scheduling(s);
            validate_packing(s);
            validate_array_updates(s);
            validate_orders(s);
            validate_symmetries(s);
#ifdef GECODE_HAS_SET_VARS
            validate_set_globals(s);
            validate_set_arrays(s);
            validate_set_channels(s);
            validate_set_branches(s);
#endif
        } catch (const ModelInvalidState&) {
            return false;
        }
        return true;
    }

    /// Return whether the output callback records of \a s are sound.
    bool
    has_sound_output(const ModelDetail::Store& s) {
        try {
            validate_output_callbacks(s);
        } catch (const ModelInvalidState&) {
            return false;
        }
        return true;
    }
#endif

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
