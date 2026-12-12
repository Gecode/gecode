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
#include <gecode/model/compile-internal.hpp>

#include <string>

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

        /// Return why \a payloads lacks an array of \a count values for
        /// record \a record of \a table, or nullptr.
        const char*
        unprepared_array(const LoweringPayloads* payloads, Pool<std::uint32_t> LoweringPayloads::* table,
                         std::uint32_t record, std::uint32_t count) {
            if (!payloads)
                return "constant array was not prepared";
            const std::uint32_t payload = LoweringPayloads::payload(payloads->*table, record);
            const bool prepared =
                payload < payloads->arrays.size() && payloads->arrays[payload].size() == static_cast<int>(count);
            return prepared ? nullptr : "constant array was not prepared";
        }

        /// Return why constant element record \a index of \a records lacks its
        /// prepared array in \a table, or nullptr.
        template <class Records>
        const char*
        unprepared_element(const Records& records, const LoweringPayloads* payloads,
                           Pool<std::uint32_t> LoweringPayloads::* table, std::uint32_t index) {
            const auto& r = records[index];
            if (r.payload_kind != ModelElementPayloadKind::ConstantInt &&
                r.payload_kind != ModelElementPayloadKind::ConstantBool)
                return nullptr;
            return unprepared_array(payloads, table, index, r.payload_count);
        }

        /// Return why \a op lacks the prepared payload that lowering
        /// needs from \a payloads, or nullptr.
        const char*
        unprepared_payload(const Store& s, const LoweringPayloads* payloads, const Operation& op) {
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
                return unprepared_element(s.lookups->elements, payloads, &LoweringPayloads::element_payloads, op.index);
            if (op.kind == OperationKind::Element2D)
                return unprepared_element(s.lookups->elements2d, payloads, &LoweringPayloads::element2d_payloads,
                                          op.index);
#ifdef GECODE_HAS_SET_VARS
            if (op.kind == OperationKind::Set && s.sets->records[op.index].opcode == SetOpcode::Weights) {
                const std::uint32_t count = s.sets->records[op.index].auxiliary;
                const char* problem =
                    unprepared_array(payloads, &LoweringPayloads::weight_value_payloads, op.index, count);
                return problem ? problem
                               : unprepared_array(payloads, &LoweringPayloads::weight_payloads, op.index, count);
            }
#endif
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
    validate_pass_readiness(const Store& s, const LoweringPayloads* payloads, const std::string& key, bool final,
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

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
