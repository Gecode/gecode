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
#include <gecode/model/legalize-emitter.hpp>

#include <cstdint>
#include <initializer_list>
#include <span>

#ifdef GECODE_HAS_FLOAT_VARS

namespace Gecode::ModelDetail {

    namespace {

        /// The reification of a record by \a control in \a mode.
        FloatReification
        controlled_by(std::uint32_t control, ReifyMode mode) noexcept {
            return {control, FloatControl::Variable, mode};
        }

        /// Append a float auxiliary over [\a lo, \a hi] and return its index.
        std::uint32_t
        fresh_float(LegalizeEmitter& out, FloatNum lo, FloatNum hi) {
            Store& s = out.store();
            out.room(s.floats->domains.size(), 1, "float variable");
            const std::uint32_t index = append_auxiliary(s.floats->domains, s.float_retained, FloatDomain{lo, hi});
            compilation_check();
            return index;
        }

        /// Append sum(\a terms) \a relation \a right, implied by \a control unless it is no_control.
        void
        append_implied_bool_linear(LegalizeEmitter& out, std::initializer_list<BoolLinearTerm> terms,
                                   IntRelType relation, int right, std::uint32_t control = no_control) {
            CoreModule& core = *out.store().core;
            out.room(core.bool_linear_terms.size(), terms.size(), "Boolean term");
            out.room(core.bool_linears.size(), 1, "Boolean linear");
            const std::uint32_t first = next_index(core.bool_linear_terms);
            core.bool_linear_terms.append(terms.begin(), terms.end());
            const std::uint32_t index = next_index(core.bool_linears);
            const bool controlled = control != no_control;
            core.bool_linears.push_back({first,
                                         static_cast<std::uint32_t>(terms.size()),
                                         controlled ? control : 0U,
                                         static_cast<unsigned char>(relation),
                                         static_cast<unsigned char>(RM_IMP),
                                         0,
                                         static_cast<unsigned char>(IPL_DEF),
                                         static_cast<unsigned char>(controlled),
                                         0,
                                         {0, 0},
                                         right});
            emit_operation(out, index, OperationKind::BoolLinear);
        }

        /// Append sum(\a terms) = 1.
        void
        append_exactly_one(LegalizeEmitter& out, std::span<const BoolLinearTerm> terms) {
            const CoreModule& core = *out.store().core;
            out.room(core.bool_linear_terms.size(), terms.size(), "Boolean term");
            out.room(core.bool_linears.size(), 1, "Boolean linear");
            const std::uint32_t index = out.append_bool_linear(terms, IRT_EQ, 1, static_cast<unsigned char>(IPL_DEF));
            emit_operation(out, index, OperationKind::BoolLinear);
        }

        /// Append \a left \a relation \a right, or \a left \a relation \a literal when \a is_literal.
        void
        append_float_relation(LegalizeEmitter& out, std::uint32_t left, FloatRelType relation, std::uint32_t right,
                              const FloatVal& literal, bool is_literal, const FloatReification& reification) {
            FloatModule& floats = *out.store().floats;
            out.room(floats.relations.size(), 1, "float relation");
            const std::uint32_t index = next_index(floats.relations);
            floats.relations.push_back({literal, left, right, reification, relation, is_literal});
            emit_operation(out, index, OperationKind::FloatRelation);
        }

        /// Append sum(\a terms) = \a right.
        void
        append_float_linear(LegalizeEmitter& out, std::span<const FloatTerm> terms, const FloatVal& right,
                            const FloatReification& reification) {
            FloatModule& floats = *out.store().floats;
            out.room(floats.terms.size(), terms.size(), "float term");
            out.room(floats.linears.size(), 1, "float linear");
            const std::uint32_t first = next_index(floats.terms);
            floats.terms.append(terms.begin(), terms.end());
            const std::uint32_t index = next_index(floats.linears);
            floats.linears.push_back({right, first, static_cast<std::uint32_t>(terms.size()), reification, FRT_EQ});
            emit_operation(out, index, OperationKind::FloatLinear);
        }

        /// Append \a result = \a x \a opcode \a y.
        void
        append_float_arithmetic(LegalizeEmitter& out, FloatArithmeticOpcode opcode, std::uint32_t x, std::uint32_t y,
                                std::uint32_t result) {
            FloatModule& floats = *out.store().floats;
            out.room(floats.arithmetic.size(), 1, "float arithmetic");
            const std::uint32_t index = next_index(floats.arithmetic);
            floats.arithmetic.push_back({0.0, x, y, result, 0, opcode});
            emit_operation(out, index, OperationKind::FloatArithmetic);
        }

        /// Append the conjunction of \a left and \a right as a fresh Boolean and return it.
        std::uint32_t
        append_and(LegalizeEmitter& out, std::uint32_t left, std::uint32_t right) {
            const std::uint32_t result = fresh_bool(out);
            Store& s = out.store();
            out.room(s.bool_variables.size(), 2, "clause variable");
            out.room(s.clauses.size(), 1, "clause");
            const std::uint32_t first = next_index(s.bool_variables);
            s.bool_variables.push_back(left);
            s.bool_variables.push_back(right);
            const std::uint32_t index = next_index(s.clauses);
            s.clauses.push_back({first, first + 2, 2, 0, static_cast<unsigned char>(BOT_AND), clause_control_value,
                                 static_cast<unsigned char>(IPL_DEF), 0, result});
            emit_operation(out, index, OperationKind::Clause);
            return result;
        }

    } // namespace

    /*
     * A piecewise function y = f(x) becomes one Boolean a[i] per segment
     * from (x0,y0) to (x1,y1), with a[i] -> x between x0 and x1, and
     * a[i] -> dx*y - dy*x = dx*y0 - dy*x0, and sum(a) = 1. A vertical
     * segment instead has a[i] -> y between y0 and y1 when continuous, and
     * a[i] -> y = y0 otherwise, as in MiniZinc.
     *
     * A conditional over controls c and branches v becomes
     * a[i] = c[i] & ~c[0] & ... & ~c[i-1] and a[i] -> result = v[i]. An
     * optional conditional instead posts a[i] -> presence = presence[i] and
     * a[i] & presence -> result = v[i].
     */
    void
    legalize_float_piecewise(Store& s) {
        if (!s.floats || s.floats->piecewise_records.empty() && s.floats->conditional_records.empty())
            return;
        ensure_module(s.core);
        FloatModule& floats = *s.floats;
        LegalizeEmitter out(s, "float-piecewise");
        out.reserve_operations(s.operations.size());
        // Scratch for the segment selectors of one piecewise record.
        Pool<BoolLinearTerm> active_terms;
        for (const auto& source : s.operations) {
            if (source.kind == OperationKind::FloatPiecewise) {
                const auto& r = floats.piecewise_records[source.index];
                const bool continuous = r.kind == FloatPiecewiseKind::Continuous;
                const std::uint32_t segments = continuous ? r.count - 1 : r.count;
                active_terms.clear();
                for (std::uint32_t i = 0; i < segments; i++) {
                    const auto active = fresh_bool(out);
                    active_terms.push_back({active, 1});
                    const FloatVal x0 = floats.piecewise_values[r.first + i];
                    const FloatVal x1 = floats.piecewise_values[r.first + (continuous ? i + 1 : r.count + i)];
                    const FloatVal y0 = floats.piecewise_values[r.first + (continuous ? r.count : 2 * r.count) + i];
                    const FloatVal y1 =
                        floats.piecewise_values[r.first + (continuous ? r.count + i + 1 : 3 * r.count + i)];
                    const bool ascending = x0 <= x1;
                    const FloatReification implied = controlled_by(active, RM_IMP);
                    append_float_relation(out, r.x, FRT_GQ, 0, ascending ? x0 : x1, true, implied);
                    append_float_relation(out, r.x, FRT_LQ, 0, ascending ? x1 : x0, true, implied);
                    if (x0 == x1 && continuous) {
                        const bool rising = y0 <= y1;
                        append_float_relation(out, r.y, FRT_GQ, 0, rising ? y0 : y1, true, implied);
                        append_float_relation(out, r.y, FRT_LQ, 0, rising ? y1 : y0, true, implied);
                    } else if (x0 == x1) {
                        append_float_relation(out, r.y, FRT_EQ, 0, y0, true, implied);
                    } else {
                        const FloatVal dx = x1 - x0, dy = y1 - y0;
                        const FloatVal rhs = dx * y0 - dy * x0;
                        Float::Limits::check(dx, "Model::compile: float-piecewise-legalization");
                        Float::Limits::check(dy, "Model::compile: float-piecewise-legalization");
                        Float::Limits::check(rhs, "Model::compile: float-piecewise-legalization");
                        const FloatTerm terms[] = {{r.y, dx}, {r.x, -dy}};
                        append_float_linear(out, terms, rhs, implied);
                    }
                }
                append_exactly_one(out, active_terms);
                continue;
            }
            if (source.kind != OperationKind::FloatConditional) {
                keep_operation(out, source);
                continue;
            }
            const auto& r = floats.conditional_records[source.index];
            std::uint32_t none = 0;
            for (std::uint32_t i = 0; i < r.count; i++) {
                const auto control = floats.conditional_controls[r.control_first + i];
                std::uint32_t active = control;
                if (i) {
                    const auto previous_control = floats.conditional_controls[r.control_first + i - 1];
                    const auto previous_none = none;
                    none = fresh_bool(out);
                    if (i == 1) {
                        append_implied_bool_linear(out, {{none, 1}, {previous_control, 1}}, IRT_EQ, 1);
                    } else {
                        append_implied_bool_linear(out, {{none, 1}, {previous_none, -1}}, IRT_LQ, 0);
                        append_implied_bool_linear(out, {{none, 1}, {previous_control, 1}}, IRT_LQ, 1);
                        append_implied_bool_linear(out, {{none, 1}, {previous_none, -1}, {previous_control, 1}}, IRT_GQ,
                                                   0);
                    }
                    active = append_and(out, control, none);
                }
                const bool optional =
                    r.kind == FloatConditionalKind::OptionalLiteral || r.kind == FloatConditionalKind::OptionalVariable;
                const bool literal =
                    r.kind == FloatConditionalKind::Literal || r.kind == FloatConditionalKind::OptionalLiteral;
                std::uint32_t value_active = active;
                if (optional) {
                    if (literal)
                        append_implied_bool_linear(out, {{r.result_presence, 1}}, IRT_EQ,
                                                   static_cast<int>(floats.conditional_presences[r.presence_first + i]),
                                                   active);
                    else
                        append_implied_bool_linear(
                            out, {{r.result_presence, 1}, {floats.conditional_presences[r.presence_first + i], -1}},
                            IRT_EQ, 0, active);
                    value_active = append_and(out, active, r.result_presence);
                }
                if (literal)
                    append_float_relation(out, r.result, FRT_EQ, 0, floats.conditional_literals[r.branch_first + i],
                                          true, controlled_by(value_active, RM_IMP));
                else
                    append_float_relation(out, r.result, FRT_EQ, floats.conditional_branches[r.branch_first + i], 0.0,
                                          false, controlled_by(value_active, RM_IMP));
            }
        }
        compilation_check();
        out.commit([&]() noexcept {
            floats.piecewise_values = Pool<FloatVal>();
            floats.conditional_literals = Pool<FloatVal>();
            floats.conditional_controls = Pool<std::uint32_t>();
            floats.conditional_branches = Pool<std::uint32_t>();
            floats.conditional_presences = Pool<std::uint32_t>();
            floats.piecewise_records = Pool<FloatPiecewiseRecord>();
            floats.conditional_records = Pool<FloatConditionalRecord>();
        });
    }

    /*
     * A neural network becomes a float variable per node within its bounds,
     * equal to its input or output variable where it has one. Every
     * non-input node, including output nodes, gets
     * z = bias + sum(weight*parent) as a linear, and then
     * node = z for linear activation, node = max(z, 0) for ReLU,
     * node = ln(1 + exp(z)) for softplus, and for step
     * s <-> z >= 0, s + t = 1, s -> node = 1 and t -> node = 0.
     */
    void
    legalize_float_neural(Store& s) {
        if (!s.floats || s.floats->neural_records.empty())
            return;
        ensure_module(s.core);
        FloatModule& floats = *s.floats;
        LegalizeEmitter out(s, "float-neural");
        out.reserve_operations(s.operations.size());
        // Scratch for one network: input flags, node variables and one neuron's terms.
        Pool<unsigned char> is_input;
        Pool<std::uint32_t> nodes;
        Pool<FloatTerm> terms;
        for (const auto& source : s.operations) {
            if (source.kind != OperationKind::FloatNeural) {
                keep_operation(out, source);
                continue;
            }
            const auto& r = floats.neural_records[source.index];
            is_input.clear();
            is_input.resize(r.node_count, 0);
            nodes.clear();
            nodes.resize(r.node_count);
            for (std::uint32_t i = 0; i < r.input_count; i++)
                is_input[static_cast<std::uint32_t>(floats.neural_ids[r.id_first + i] - r.node_offset)] = 1;
            const auto bound_first = r.value_first + r.node_count + r.edge_count;
            for (std::uint32_t i = 0; i < r.node_count; i++) {
                const auto bounds = floats.neural_values[bound_first + 2 * i + 1];
                nodes[i] = fresh_float(out, bounds.min(), bounds.max());
            }
            for (std::uint32_t i = 0; i < r.input_count; i++)
                append_float_relation(
                    out, nodes[static_cast<std::uint32_t>(floats.neural_ids[r.id_first + i] - r.node_offset)], FRT_EQ,
                    floats.neural_variables[r.variable_first + i], 0.0, false, FloatReification{});
            for (std::uint32_t i = 0; i < r.output_count; i++)
                append_float_relation(out,
                                      nodes[static_cast<std::uint32_t>(
                                          floats.neural_ids[r.id_first + r.input_count + i] - r.node_offset)],
                                      FRT_EQ, floats.neural_variables[r.variable_first + r.input_count + i], 0.0, false,
                                      FloatReification{});
            std::uint32_t zero = UINT32_MAX, one = UINT32_MAX;
            const auto parent_first = r.id_first + r.input_count + r.output_count;
            const auto edge_first = parent_first + r.edge_count;
            const auto weight_first = r.value_first + r.node_count;
            for (std::uint32_t ni = 0; ni < r.node_count; ni++) {
                if (is_input[ni])
                    continue;
                const int first = floats.neural_ids[edge_first + ni] - r.edge_offset;
                const int last = ni + 1 == r.node_count ? static_cast<int>(r.edge_count) - 1
                                                        : floats.neural_ids[edge_first + ni + 1] - r.edge_offset - 1;
                const std::uint32_t result = nodes[ni];
                std::uint32_t affine = result;
                if (r.activation != ModelNeuronType::Linear) {
                    const auto bounds = floats.neural_values[bound_first + 2 * ni];
                    affine = fresh_float(out, bounds.min(), bounds.max());
                }
                terms.clear();
                for (int ei = first; ei <= last; ei++) {
                    const int parent = floats.neural_ids[parent_first + static_cast<std::uint32_t>(ei)] - r.node_offset;
                    terms.push_back({nodes[static_cast<std::uint32_t>(parent)],
                                     floats.neural_values[weight_first + static_cast<std::uint32_t>(ei)]});
                }
                terms.push_back({affine, -1.0});
                append_float_linear(out, terms, -floats.neural_values[r.value_first + ni], FloatReification{});
                if (r.activation == ModelNeuronType::Linear)
                    continue;
                if (r.activation == ModelNeuronType::Relu) {
                    if (zero == UINT32_MAX)
                        zero = fresh_float(out, 0.0, 0.0);
                    append_float_arithmetic(out, FloatArithmeticOpcode::Max, affine, zero, result);
                    continue;
                }
                if (r.activation == ModelNeuronType::Step) {
                    const auto selected = fresh_bool(out), negative = fresh_bool(out);
                    append_float_relation(out, affine, FRT_GQ, 0, 0.0, true, controlled_by(selected, RM_EQV));
                    const BoolLinearTerm either[] = {{selected, 1}, {negative, 1}};
                    append_exactly_one(out, either);
                    append_float_relation(out, result, FRT_EQ, 0, 1.0, true, controlled_by(selected, RM_IMP));
                    append_float_relation(out, result, FRT_EQ, 0, 0.0, true, controlled_by(negative, RM_IMP));
                    continue;
                }
#ifdef GECODE_HAS_MPFR
                const auto affine_bounds = floats.neural_values[bound_first + 2 * ni];
                const auto exponential_bounds = exp(affine_bounds);
                const auto shifted_bounds = FloatVal(1.0) + exponential_bounds;
                const auto exponential = fresh_float(out, exponential_bounds.min(), exponential_bounds.max());
                const auto shifted = fresh_float(out, shifted_bounds.min(), shifted_bounds.max());
                if (one == UINT32_MAX)
                    one = fresh_float(out, 1.0, 1.0);
                append_float_arithmetic(out, FloatArithmeticOpcode::Exp, affine, 0, exponential);
                append_float_arithmetic(out, FloatArithmeticOpcode::Plus, exponential, one, shifted);
                append_float_arithmetic(out, FloatArithmeticOpcode::Ln, shifted, 0, result);
#else
                // Posting rejects ModelNeuronType::Softplus without MPFR support.
                GECODE_NEVER;
#endif
            }
        }
        compilation_check();
        out.commit([&]() noexcept {
            floats.neural_values = Pool<FloatVal>();
            floats.neural_variables = Pool<std::uint32_t>();
            floats.neural_ids = Pool<int>();
            floats.neural_records = Pool<FloatNeuralRecord>();
        });
    }

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
