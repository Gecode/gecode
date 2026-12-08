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
#include <gecode/model/flatzinc.hh>
#include <gecode/model/posting-internal.hpp>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace {
        /// The identity of the float variable \a value names.
        std::uint64_t
        float_operand_id(const Model::FloatExpr& value, const char* where) {
            return ModelDetail::FloatIdentity::require(value, where);
        }
        /// The reification record of \a q, which the caller validated.
        ModelDetail::FloatReification
        float_reification(Model::Reify q) {
            using ModelDetail::FloatControl;
            const auto mode = static_cast<ReifyMode>(Access::mode(q));
            switch (Access::literal(q)) {
            case 0:
                return {handle_index(Access::control(q)), FloatControl::Variable, mode};
            case 2:
                return {0, FloatControl::True, mode};
            default:
                return {0, FloatControl::False, mode};
            }
        }
        void
        record_float_relation(ModelDetail::Store& s, const ModelDetail::FloatRelationRecord& r, const char* where) {
            ModelDetail::StoreEdit edit(s, where);
            auto& f = edit.family(s.floats);
            const std::uint32_t record = edit.reserve(f.relations, 1);
            f.relations.push_back(r);
            (void)edit.append_operation(ModelDetail::OperationKind::FloatRelation, record);
            edit.commit();
        }
        void
        record_float_linear(ModelDetail::Store& s, const FloatValArgs& a, const Model::FloatExprArgs& x, FloatRelType r,
                            const FloatVal& c, const ModelDetail::FloatReification& reification, const char* where) {
            if (a.size() != x.size())
                throw Float::ArgumentSizeMismatch(where);
            for (const auto& v : x)
                validate_float(s, float_operand_id(v, where), where);
            for (auto value : a)
                Float::Limits::check(value, where);
            ModelDetail::StoreEdit edit(s, where);
            auto& f = edit.family(s.floats);
            const auto count = static_cast<std::size_t>(x.size());
            const std::uint32_t first = edit.reserve(f.terms, count);
            for (int i = 0; i < x.size(); i++)
                f.terms.push_back({handle_index(float_operand_id(x[i], where)), a[i]});
            const std::uint32_t record = edit.reserve(f.linears, 1);
            f.linears.push_back({c, first, static_cast<std::uint32_t>(count), reification, r});
            (void)edit.append_operation(ModelDetail::OperationKind::FloatLinear, record);
            edit.commit();
        }
    } // namespace
    namespace {
        /// Record \a a \a r \a b, or \a a \a r \a *literal when given, reified
        /// by \a q when given.
        void
        record_float_rel(Model& m, const Model::FloatExpr& a, FloatRelType r, const Model::FloatExpr& b,
                         const FloatVal* literal, const Model::Reify* q, const char* where) {
            auto& s = construction_store(Access::store(m), where);
            validate_relation(r, where);
            const std::uint64_t x = float_operand_id(a, where);
            validate_float(s, x, where);
            std::uint64_t y = 0;
            if (literal) {
                Float::Limits::check(*literal, where);
            } else {
                y = float_operand_id(b, where);
                validate_float(s, y, where);
            }
            if (q)
                ModelDetail::ReificationValidator::validate(s, *q, where);
            record_float_relation(s,
                                  {literal ? *literal : FloatVal(0.0), handle_index(x), literal ? 0 : handle_index(y),
                                   q ? float_reification(*q) : ModelDetail::FloatReification{}, r, literal != nullptr},
                                  where);
        }
    } // namespace
    void
    rel(Model& m, const Model::FloatExpr& a, FloatRelType r, const Model::FloatExpr& b) {
        record_float_rel(m, a, r, b, nullptr, nullptr, "rel(Model,float)");
    }
    void
    rel(Model& m, const Model::FloatExpr& a, FloatRelType r, const FloatVal& b) {
        record_float_rel(m, a, r, Model::FloatExpr(), &b, nullptr, "rel(Model,float literal)");
    }
    void
    rel(Model& m, const Model::FloatExpr& a, FloatRelType r, const Model::FloatExpr& b, Model::Reify q) {
        record_float_rel(m, a, r, b, nullptr, &q, "rel(Model,float,reif)");
    }
    void
    rel(Model& m, const Model::FloatExpr& a, FloatRelType r, const FloatVal& b, Model::Reify q) {
        record_float_rel(m, a, r, Model::FloatExpr(), &b, &q, "rel(Model,float literal,reif)");
    }
    void
    linear(Model& m, const FloatValArgs& a, const Model::FloatExprArgs& x, FloatRelType r, const FloatVal& c) {
        Float::Limits::check(c, "linear(Model,float)");
        auto& s = construction_store(Access::store(m), "linear(Model,float)");
        validate_relation(r, "linear(Model,float)");
        record_float_linear(s, a, x, r, c, {}, "linear(Model,float)");
    }
    void
    linear(Model& m, const FloatValArgs& a, const Model::FloatExprArgs& x, FloatRelType r, const FloatVal& c,
           Model::Reify q) {
        Float::Limits::check(c, "linear(Model,float,reif)");
        auto& s = construction_store(Access::store(m), "linear(Model,float,reif)");
        validate_relation(r, "linear(Model,float,reif)");
        ModelDetail::ReificationValidator::validate(s, q, "linear(Model,float,reif)");
        record_float_linear(s, a, x, r, c, float_reification(q), "linear(Model,float,reif)");
    }
    void
    channel(Model& m, Model::IntExpr x, const Model::FloatExpr& floating) {
        const char* where = "channel(Model,int,float)";
        const IntRef integer = ModelDetail::IntIdentity::require(std::move(x), where);
        auto& s = construction_store(Access::store(m), where);
        validate_int(s, integer.id(), where);
        const std::uint64_t f = float_operand_id(floating, where);
        validate_float(s, f, where);
        ModelDetail::StoreEdit edit(s, where);
        auto& channels = edit.family(s.floats).int_float_channels;
        const std::uint32_t record = edit.reserve(channels, 1);
        channels.push_back(
            {handle_index(integer.id()), handle_index(f), ModelDetail::IntFloatChannelOpcode::Channel, {0, 0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::FloatChannel, record);
        edit.commit();
    }
    namespace {
        void
        append_float_arithmetic(ModelDetail::Store& s, const ModelDetail::FloatArithmeticRecord& r, const char* where) {
            ModelDetail::StoreEdit edit(s, where);
            auto& f = edit.family(s.floats);
            const std::uint32_t record = edit.reserve(f.arithmetic, 1);
            f.arithmetic.push_back(r);
            (void)edit.append_operation(ModelDetail::OperationKind::FloatArithmetic, record);
            edit.commit();
        }
        void
        record_float_arithmetic(ModelDetail::Store& s, const Model::FloatExpr& a, const Model::FloatExpr& b,
                                const Model::FloatExpr& c, ModelDetail::FloatArithmeticOpcode op, const char* where,
                                BoolRef condition = BoolRef()) {
            const bool binary = ModelDetail::has_second_operand(op);
            const std::uint64_t x = ModelDetail::FloatIdentity::require(a, where, true, ": first operand");
            validate_float(s, x, where);
            const std::uint64_t y =
                binary ? ModelDetail::FloatIdentity::require(b, where, true, ": second operand") : 0;
            if (binary)
                validate_float(s, y, where);
            const std::uint64_t z = ModelDetail::FloatIdentity::require(c, where, true, ": result");
            validate_float(s, z, where);
            append_float_arithmetic(s,
                                    {0.0, handle_index(x), binary ? handle_index(y) : 0, handle_index(z), 0, op,
                                     condition.id() ? handle_index(condition.id()) : 0},
                                    where);
        }
        void
        record_float_power(ModelDetail::Store& s, const Model::FloatExpr& a, int n, const Model::FloatExpr& b,
                           ModelDetail::FloatArithmeticOpcode op, const char* where) {
            if (n < 0)
                throw Float::OutOfLimits(where);
            const std::uint64_t x = float_operand_id(a, where);
            validate_float(s, x, where);
            const std::uint64_t y = float_operand_id(b, where);
            validate_float(s, y, where);
            append_float_arithmetic(s, {0.0, handle_index(x), 0, handle_index(y), n, op}, where);
        }
#ifdef GECODE_HAS_MPFR
        /// Record \a b = \a op(\a a), with \a base for Log and PowBase.
        void
        record_float_mpfr(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b,
                          ModelDetail::FloatArithmeticOpcode op, const char* where, FloatNum base = 0.0) {
            auto& s = construction_store(Access::store(m), where);
            const std::uint64_t x = float_operand_id(a, where);
            validate_float(s, x, where);
            const std::uint64_t y = float_operand_id(b, where);
            validate_float(s, y, where);
            append_float_arithmetic(s, {base, handle_index(x), 0, handle_index(y), 0, op}, where);
        }
#endif
    } // namespace
    void
    flatzinc_float_plus(Model& m, const Model::FloatExpr& x, const Model::FloatExpr& y, const Model::FloatExpr& z) {
        const char* where = "flatzinc_float_plus(Model)";
        record_float_arithmetic(construction_store(Access::store(m), where), x, y, z,
                                ModelDetail::FloatArithmeticOpcode::Plus, where);
    }
    void
    mult(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b, const Model::FloatExpr& c) {
        record_float_arithmetic(construction_store(Access::store(m), "mult(Model,float)"), a, b, c,
                                ModelDetail::FloatArithmeticOpcode::Times, "mult(Model,float)");
    }
    void
    div(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b, const Model::FloatExpr& c) {
        record_float_arithmetic(construction_store(Access::store(m), "div(Model,float)"), a, b, c,
                                ModelDetail::FloatArithmeticOpcode::Div, "div(Model,float)");
    }
    void
    min(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b, const Model::FloatExpr& c) {
        record_float_arithmetic(construction_store(Access::store(m), "min(Model,float)"), a, b, c,
                                ModelDetail::FloatArithmeticOpcode::Min, "min(Model,float)");
    }
    void
    max(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b, const Model::FloatExpr& c) {
        record_float_arithmetic(construction_store(Access::store(m), "max(Model,float)"), a, b, c,
                                ModelDetail::FloatArithmeticOpcode::Max, "max(Model,float)");
    }
    void
    abs(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_arithmetic(construction_store(Access::store(m), "abs(Model,float)"), a, Model::FloatExpr(), b,
                                ModelDetail::FloatArithmeticOpcode::Abs, "abs(Model,float)");
    }
    void
    sqr(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_arithmetic(construction_store(Access::store(m), "sqr(Model,float)"), a, Model::FloatExpr(), b,
                                ModelDetail::FloatArithmeticOpcode::Sqr, "sqr(Model,float)");
    }
    void
    sqrt(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_arithmetic(construction_store(Access::store(m), "sqrt(Model,float)"), a, Model::FloatExpr(), b,
                                ModelDetail::FloatArithmeticOpcode::Sqrt, "sqrt(Model,float)");
    }
    void
    pow(Model& m, const Model::FloatExpr& a, int n, const Model::FloatExpr& b) {
        record_float_power(construction_store(Access::store(m), "pow(Model,float)"), a, n, b,
                           ModelDetail::FloatArithmeticOpcode::Pow, "pow(Model,float)");
    }
    void
    nroot(Model& m, const Model::FloatExpr& a, int n, const Model::FloatExpr& b) {
        record_float_power(construction_store(Access::store(m), "nroot(Model,float)"), a, n, b,
                           ModelDetail::FloatArithmeticOpcode::NRoot, "nroot(Model,float)");
    }
    void
    ite(Model& m, const Model::BoolExpr& b, const Model::FloatExpr& x, const Model::FloatExpr& y,
        const Model::FloatExpr& z) {
        const char* where = "ite(Model,float)";
        ModelDetail::Store& s = construction_store(Access::store(m), where);
        const BoolRef condition = ModelDetail::BoolIdentity::extract(b, where);
        validate_bool(s, condition.id(), where);
        record_float_arithmetic(s, x, y, z, ModelDetail::FloatArithmeticOpcode::Ite, where, condition);
    }
    void
    ModelDetail::FloatPiecewiseRecorder::record(Model& m, const Model::FloatExpr& x, const Model::FloatExpr& y,
                                                const FloatValArgs& start_x, const FloatValArgs& start_y,
                                                const FloatValArgs* end_x, const FloatValArgs* end_y,
                                                FloatPiecewiseKind kind, const char* where) {
        auto& s = construction_store(Access::store(m), where);
        const std::uint64_t x_id = float_operand_id(x, where);
        validate_float(s, x_id, where);
        const std::uint64_t y_id = float_operand_id(y, where);
        validate_float(s, y_id, where);
        if (start_x.size() != start_y.size() ||
            (end_x && (start_x.size() != end_x->size() || start_x.size() != end_y->size())))
            throw Float::ArgumentSizeMismatch(where);
        if (start_x.size() < 1)
            throw Float::TooFewArguments(where);
        for (int i = 0; i < start_x.size(); i++) {
            Float::Limits::check(start_x[i], where);
            Float::Limits::check(start_y[i], where);
            if (end_x) {
                Float::Limits::check((*end_x)[i], where);
                Float::Limits::check((*end_y)[i], where);
                if (start_x[i] > (*end_x)[i])
                    throw ModelInvalidArgument(std::string(where) + ": segment start exceeds end");
            }
        }
        ModelDetail::StoreEdit edit(s, where);
        auto& f = edit.family(s.floats);
        const std::size_t segments = static_cast<std::size_t>(start_x.size());
        const std::uint32_t values = edit.reserve(f.piecewise_values, (end_x ? 4U : 2U) * segments);
        for (const FloatValArgs* points : {&start_x, end_x, &start_y, end_y})
            if (points)
                f.piecewise_values.append(points->begin(), points->end());
        const std::uint32_t piecewise = edit.reserve(f.piecewise_records, 1);
        f.piecewise_records.push_back(
            {values, static_cast<std::uint32_t>(segments), handle_index(x_id), handle_index(y_id), kind});
        (void)edit.append_operation(ModelDetail::OperationKind::FloatPiecewise, piecewise);
        edit.commit();
    }

    namespace {
        void
        record_float_conditional(ModelDetail::Store& s, std::span<const BoolRef> controls, const FloatValArgs* literals,
                                 const Model::FloatExprArgs* variables,
                                 const Model::OptionalFloatValArgs* optional_literals,
                                 const Model::OptionalFloatExprArgs* optional_variables, const Model::FloatExpr& result,
                                 BoolRef result_presence, ModelDetail::FloatConditionalKind kind, const char* where) {
            const std::size_t count = controls.size();
            const std::size_t width = literals            ? static_cast<std::size_t>(literals->size())
                                      : variables         ? static_cast<std::size_t>(variables->size())
                                      : optional_literals ? static_cast<std::size_t>(optional_literals->size())
                                                          : static_cast<std::size_t>(optional_variables->size());
            if (count != width)
                throw Float::ArgumentSizeMismatch(where);
            if (count > UINT32_MAX)
                throw ModelLimitExceeded(std::string(where) + ": too many branches");
            for (auto v : controls)
                validate_bool(s, v.id(), where);
            const std::uint64_t result_id = float_operand_id(result, where);
            validate_float(s, result_id, where);
            if (optional_literals || optional_variables)
                validate_bool(s, result_presence.id(), where);
            if (literals)
                for (auto literal : *literals)
                    Float::Limits::check(literal, where);
            if (variables)
                for (const auto& v : *variables)
                    validate_float(s, float_operand_id(v, where), where);
            if (optional_literals)
                for (const auto& v : *optional_literals)
                    if (v.present)
                        Float::Limits::check(v.value, where);
            if (optional_variables)
                for (const auto& v : *optional_variables) {
                    validate_float(s, float_operand_id(v.value, where), where);
                    validate_bool(s, v.present.id(), where);
                }
            const bool optional = optional_literals || optional_variables;
            ModelDetail::StoreEdit edit(s, where);
            auto& f = edit.family(s.floats);
            const std::uint32_t first_control = edit.reserve(f.conditional_controls, count);
            for (auto v : controls)
                f.conditional_controls.push_back(handle_index(v.id()));
            const std::uint32_t first_branch = variables || optional_variables
                                                   ? edit.reserve(f.conditional_branches, count)
                                                   : edit.reserve(f.conditional_literals, count);
            const std::uint32_t first_presence = optional ? edit.reserve(f.conditional_presences, count)
                                                          : static_cast<std::uint32_t>(f.conditional_presences.size());
            if (literals)
                for (auto literal : *literals)
                    f.conditional_literals.push_back(literal);
            if (variables)
                for (const auto& v : *variables)
                    f.conditional_branches.push_back(handle_index(float_operand_id(v, where)));
            if (optional_literals)
                for (const auto& v : *optional_literals) {
                    f.conditional_literals.push_back(v.present ? v.value : FloatVal(0.0));
                    f.conditional_presences.push_back(v.present ? 1U : 0U);
                }
            if (optional_variables)
                for (const auto& v : *optional_variables) {
                    f.conditional_branches.push_back(handle_index(float_operand_id(v.value, where)));
                    f.conditional_presences.push_back(handle_index(v.present.id()));
                }
            const std::uint32_t conditional = edit.reserve(f.conditional_records, 1);
            f.conditional_records.push_back({first_control, first_branch, first_presence,
                                             static_cast<std::uint32_t>(count), handle_index(result_id),
                                             optional ? handle_index(result_presence.id()) : 0U, kind});
            (void)edit.append_operation(ModelDetail::OperationKind::FloatConditional, conditional);
            edit.commit();
        }
    } // namespace
    void
    piecewise_linear(Model& m, const Model::FloatExpr& x, const Model::FloatExpr& y, const FloatValArgs& xs,
                     const FloatValArgs& ys) {
        ModelDetail::FloatPiecewiseRecorder::record(m, x, y, xs, ys, nullptr, nullptr,
                                                    ModelDetail::FloatPiecewiseKind::Continuous,
                                                    "piecewise_linear(Model,float)");
    }
    void
    piecewise_linear_non_continuous(Model& m, const Model::FloatExpr& x, const Model::FloatExpr& y,
                                    const FloatValArgs& xs, const FloatValArgs& xe, const FloatValArgs& ys,
                                    const FloatValArgs& ye) {
        ModelDetail::FloatPiecewiseRecorder::record(m, x, y, xs, ys, &xe, &ye,
                                                    ModelDetail::FloatPiecewiseKind::NonContinuous,
                                                    "piecewise_linear_non_continuous(Model,float)");
    }
    void
    ite(Model& m, const Model::BoolExprArgs& controls, const FloatValArgs& x, const Model::FloatExpr& y) {
        const char* where = "ite(Model,float literals)";
        record_float_conditional(construction_store(Access::store(m), where),
                                 ModelDetail::view(ModelDetail::BoolIdentity::extract(controls, where)), &x, nullptr,
                                 nullptr, nullptr, y, BoolRef(), ModelDetail::FloatConditionalKind::Literal, where);
    }
    void
    ite(Model& m, const Model::BoolExprArgs& controls, const Model::FloatExprArgs& x, const Model::FloatExpr& y) {
        const char* where = "ite(Model,float variables)";
        record_float_conditional(construction_store(Access::store(m), where),
                                 ModelDetail::view(ModelDetail::BoolIdentity::extract(controls, where)), nullptr, &x,
                                 nullptr, nullptr, y, BoolRef(), ModelDetail::FloatConditionalKind::Variable, where);
    }
    void
    ite(Model& m, const Model::BoolExprArgs& controls, const Model::OptionalFloatValArgs& x,
        const Model::OptionalFloatExpr& y) {
        const char* where = "ite(Model,optional float literals)";
        record_float_conditional(construction_store(Access::store(m), where),
                                 ModelDetail::view(ModelDetail::BoolIdentity::extract(controls, where)), nullptr,
                                 nullptr, &x, nullptr, y.value, ModelDetail::BoolIdentity::require(y.present, where),
                                 ModelDetail::FloatConditionalKind::OptionalLiteral, where);
    }
    void
    ite(Model& m, const Model::BoolExprArgs& controls, const Model::OptionalFloatExprArgs& x,
        const Model::OptionalFloatExpr& y) {
        const char* where = "ite(Model,optional float variables)";
        record_float_conditional(construction_store(Access::store(m), where),
                                 ModelDetail::view(ModelDetail::BoolIdentity::extract(controls, where)), nullptr,
                                 nullptr, nullptr, &x, y.value, ModelDetail::BoolIdentity::require(y.present, where),
                                 ModelDetail::FloatConditionalKind::OptionalVariable, where);
    }
    namespace {
        /// Throw unless node \a id lies in [\a node_offset, \a node_end).
        void
        check_node(int id, int node_offset, std::int64_t node_end, const char* what, const char* where) {
            if (id < node_offset || static_cast<std::int64_t>(id) >= node_end)
                throw ModelOutOfRange(std::string(where) + ": " + what + " is outside the node index set");
        }
        /// Whether \a v is finite and inside the float limits.
        bool
        bounded(const FloatVal& v) {
            return std::isfinite(v.min()) && std::isfinite(v.max()) && v.min() >= Float::Limits::min &&
                   v.max() <= Float::Limits::max;
        }
        /// Intersect the bounds of node \a i with \a v, keeping the old
        /// bounds when the intersection is empty.
        void
        intersect_bounds(ModelDetail::Pool<unsigned char>& known, ModelDetail::Pool<FloatVal>& node_bounds,
                         std::size_t i, const FloatVal& v) {
            if (!known[i]) {
                node_bounds[i] = v;
                known[i] = 1;
                return;
            }
            const FloatNum lo = std::max(node_bounds[i].min(), v.min());
            const FloatNum hi = std::min(node_bounds[i].max(), v.max());
            if (lo <= hi)
                node_bounds[i] = FloatVal(lo, hi);
        }
        /// The incoming edges of a node, as zero-based indices.
        struct EdgeRange {
            int first;
            int last;
        };
        /// The incoming edges of node \a ni out of \a nodes.
        EdgeRange
        edge_range(const IntArgs& first_edge, int edge_offset, int edge_count, std::size_t ni, std::size_t nodes) {
            const int first = first_edge[static_cast<int>(ni)] - edge_offset;
            const int last = ni + 1 == nodes ? edge_count - 1 : first_edge[static_cast<int>(ni + 1)] - edge_offset - 1;
            return {first, last};
        }
    } // namespace
    void
    ModelDetail::FloatNeuralRecorder::record(Model& m, const Model::FloatExprArgs& inputs, const IntArgs& input_id,
                                             const Model::FloatExprArgs& outputs, const IntArgs& output_id,
                                             const FloatValArgs& bias, const FloatValArgs& weights,
                                             const IntArgs& parents, const IntArgs& first_edge,
                                             ModelNeuronType activation, int node_offset, int edge_offset) {
        const char* where = "neural_net(Model,float)";
        auto& s = construction_store(Access::store(m), where);
        if (inputs.size() != input_id.size() || outputs.size() != output_id.size() ||
            bias.size() != first_edge.size() || weights.size() != parents.size())
            throw Float::ArgumentSizeMismatch(where);
        if (!bias.size() || !weights.size())
            throw Float::TooFewArguments(where);
        if (static_cast<unsigned int>(activation) > static_cast<unsigned int>(ModelNeuronType::Softplus))
            throw ModelInvalidArgument(std::string(where) + ": unsupported neuron type");
#ifndef GECODE_HAS_MPFR
        if (activation == ModelNeuronType::Softplus)
            throw ModelInvalidArgument(std::string(where) + ": ModelNeuronType::Softplus requires MPFR support");
#endif
        const std::int64_t node_end = static_cast<std::int64_t>(node_offset) + bias.size();
        const std::int64_t edge_end = static_cast<std::int64_t>(edge_offset) + weights.size();
        if (node_end > static_cast<std::int64_t>(std::numeric_limits<int>::max()) + 1 ||
            edge_end > static_cast<std::int64_t>(std::numeric_limits<int>::max()) + 1)
            throw ModelLimitExceeded(std::string(where) + ": index range exhausted");
        for (const auto& v : inputs)
            validate_float(s, float_operand_id(v, where), where);
        for (const auto& v : outputs)
            validate_float(s, float_operand_id(v, where), where);
        for (int id : input_id)
            check_node(id, node_offset, node_end, "input_id", where);
        for (int id : output_id)
            check_node(id, node_offset, node_end, "output_id", where);
        for (int parent : parents)
            check_node(parent, node_offset, node_end, "edge_parent", where);
        for (int i = 0; i < first_edge.size(); i++) {
            if (first_edge[i] < edge_offset || static_cast<std::int64_t>(first_edge[i]) >= edge_end)
                throw ModelOutOfRange(std::string(where) + ": first_edge is outside the edge index set");
            if (i && first_edge[i] < first_edge[i - 1])
                throw ModelInvalidArgument(std::string(where) + ": first_edge is not in increasing order");
        }
        for (auto bias_value : bias)
            Float::Limits::check(bias_value, where);
        for (auto weight : weights)
            Float::Limits::check(weight, where);
        const std::size_t nodes = static_cast<std::size_t>(bias.size());
        ModelDetail::Pool<unsigned char> is_input(nodes, 0), known(nodes, 0), affine_known(nodes, 0);
        ModelDetail::Pool<FloatVal> node_bounds(nodes), affine_bounds(nodes);
        for (int i = 0; i < inputs.size(); i++) {
            const auto index = static_cast<std::size_t>(input_id[i] - node_offset);
            const auto& d = s.floats->domains[handle_index(float_operand_id(inputs[i], where))];
            if (d.min == Float::Limits::min || d.max == Float::Limits::max)
                throw ModelInvalidArgument(std::string(where) + ": input domain is unbounded");
            is_input[index] = 1;
            intersect_bounds(known, node_bounds, index, FloatVal(d.min, d.max));
            affine_bounds[index] = node_bounds[index];
            affine_known[index] = 1;
        }
        for (int i = 0; i < outputs.size(); i++) {
            const auto index = static_cast<std::size_t>(output_id[i] - node_offset);
            const auto& d = s.floats->domains[handle_index(float_operand_id(outputs[i], where))];
            if (d.min != Float::Limits::min && d.max != Float::Limits::max)
                intersect_bounds(known, node_bounds, index, FloatVal(d.min, d.max));
        }
        ModelDetail::Pool<std::uint32_t> unresolved(nodes, 0), offsets(nodes + 1, 0);
        for (std::size_t ni = 0; ni < nodes; ni++) {
            if (is_input[ni])
                continue;
            const auto [first, last] = edge_range(first_edge, edge_offset, weights.size(), ni, nodes);
            for (int ei = first; ei <= last; ei++) {
                const auto parent = static_cast<std::size_t>(parents[ei] - node_offset);
                if (!known[parent]) {
                    unresolved[ni]++;
                    offsets[parent + 1]++;
                }
            }
        }
        for (std::size_t i = 1; i < offsets.size(); i++)
            offsets[i] += offsets[i - 1];
        ModelDetail::Pool<std::uint32_t> cursor(offsets.begin(), offsets.end() - 1);
        ModelDetail::Pool<std::uint32_t> dependents(offsets.back());
        for (std::size_t ni = 0; ni < nodes; ni++) {
            if (is_input[ni])
                continue;
            const auto [first, last] = edge_range(first_edge, edge_offset, weights.size(), ni, nodes);
            for (int ei = first; ei <= last; ei++) {
                const auto parent = static_cast<std::size_t>(parents[ei] - node_offset);
                if (!known[parent])
                    dependents[cursor[parent]++] = static_cast<std::uint32_t>(ni);
            }
        }
        ModelDetail::Pool<std::uint32_t> ready;
        ready.reserve(nodes);
        for (std::size_t ni = 0; ni < nodes; ni++)
            if (!is_input[ni] && !unresolved[ni])
                ready.push_back(static_cast<std::uint32_t>(ni));
        for (std::size_t next = 0; next < ready.size(); next++) {
            const std::size_t ni = ready[next];
            const auto [first, last] = edge_range(first_edge, edge_offset, weights.size(), ni, nodes);
            FloatVal affine = bias[static_cast<int>(ni)];
            for (int ei = first; ei <= last; ei++)
                affine += weights[ei] * node_bounds[static_cast<std::size_t>(parents[ei] - node_offset)];
            if (!bounded(affine))
                throw ModelInvalidArgument(std::string(where) + ": affine bounds exceed the supported float range");
            FloatVal activated = affine;
            if (activation == ModelNeuronType::Relu)
                activated = FloatVal(std::max(0.0, affine.min()), std::max(0.0, affine.max()));
            else if (activation == ModelNeuronType::Step)
                activated = FloatVal(0.0, 1.0);
#ifdef GECODE_HAS_MPFR
            else if (activation == ModelNeuronType::Softplus)
                activated = log(FloatVal(1.0) + exp(affine));
#endif
            if (!bounded(activated))
                throw ModelInvalidArgument(std::string(where) + ": activation bounds exceed the supported float range");
            affine_bounds[ni] = affine;
            affine_known[ni] = 1;
            const bool transitioned = !known[ni];
            intersect_bounds(known, node_bounds, ni, activated);
            if (transitioned)
                for (std::uint32_t i = offsets[ni]; i < offsets[ni + 1]; i++)
                    if (--unresolved[dependents[i]] == 0)
                        ready.push_back(dependents[i]);
        }
        for (std::size_t i = 0; i < nodes; i++)
            if (!known[i] || (!is_input[i] && !affine_known[i]))
                throw ModelInvalidArgument(std::string(where) + ": cyclic or unbounded neuron bounds are unsupported");
        ModelDetail::StoreEdit edit(s, where);
        auto& f = edit.family(s.floats);
        const std::uint32_t variables = edit.reserve(f.neural_variables, static_cast<std::size_t>(inputs.size()) +
                                                                             static_cast<std::size_t>(outputs.size()));
        for (const auto& v : inputs)
            f.neural_variables.push_back(handle_index(float_operand_id(v, where)));
        for (const auto& v : outputs)
            f.neural_variables.push_back(handle_index(float_operand_id(v, where)));
        const std::uint32_t ids = edit.reserve(
            f.neural_ids, static_cast<std::size_t>(input_id.size()) + static_cast<std::size_t>(output_id.size()) +
                              static_cast<std::size_t>(parents.size()) + static_cast<std::size_t>(first_edge.size()));
        for (const IntArgs* id : {&input_id, &output_id, &parents, &first_edge})
            for (int index : *id)
                f.neural_ids.push_back(index);
        const std::uint32_t values =
            edit.reserve(f.neural_values,
                         static_cast<std::size_t>(bias.size()) + static_cast<std::size_t>(weights.size()) + 2U * nodes);
        for (auto bias_value : bias)
            f.neural_values.push_back(bias_value);
        for (auto weight : weights)
            f.neural_values.push_back(weight);
        for (std::size_t i = 0; i < nodes; i++) {
            f.neural_values.push_back(affine_bounds[i]);
            f.neural_values.push_back(node_bounds[i]);
        }
        const std::uint32_t neural = edit.reserve(f.neural_records, 1);
        f.neural_records.push_back({variables,
                                    static_cast<std::uint32_t>(inputs.size()),
                                    static_cast<std::uint32_t>(outputs.size()),
                                    ids,
                                    values,
                                    static_cast<std::uint32_t>(bias.size()),
                                    static_cast<std::uint32_t>(weights.size()),
                                    node_offset,
                                    edge_offset,
                                    activation,
                                    {0, 0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::FloatNeural, neural);
        edit.commit();
    }
    void
    neural_net(Model& m, const Model::FloatExprArgs& inputs, const IntArgs& input_id,
               const Model::FloatExprArgs& outputs, const IntArgs& output_id, const FloatValArgs& bias,
               const FloatValArgs& weights, const IntArgs& parents, const IntArgs& first_edge,
               ModelNeuronType activation, int node_offset, int edge_offset) {
        ModelDetail::FloatNeuralRecorder::record(m, inputs, input_id, outputs, output_id, bias, weights, parents,
                                                 first_edge, activation, node_offset, edge_offset);
    }
#ifdef GECODE_HAS_MPFR
    void
    exp(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::Exp, "exp(Model,float)");
    }
    void
    log(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::Ln, "log(Model,float)");
    }
    void
    log(Model& m, FloatNum n, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::Log, "log(Model,float base)", n);
    }
    void
    log10(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::Log, "log10(Model,float)", 10.0);
    }
    void
    log2(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::Log, "log2(Model,float)", 2.0);
    }
    void
    pow(Model& m, FloatNum n, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::PowBase, "pow(Model,float base)", n);
    }
    void
    asin(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::ASin, "asin(Model,float)");
    }
    void
    sin(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::Sin, "sin(Model,float)");
    }
    void
    acos(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::ACos, "acos(Model,float)");
    }
    void
    cos(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::Cos, "cos(Model,float)");
    }
    void
    atan(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::ATan, "atan(Model,float)");
    }
    void
    tan(Model& m, const Model::FloatExpr& a, const Model::FloatExpr& b) {
        record_float_mpfr(m, a, b, ModelDetail::FloatArithmeticOpcode::Tan, "tan(Model,float)");
    }
#endif
    namespace {
        void
        record_float_array(ModelDetail::Store& s, const FloatValArgs* literals, std::span<const Model::FloatExpr> vars,
                           std::span<const BoolRef> presence, IntRef selector, int offset,
                           const Model::FloatExpr& result, ModelDetail::FloatArrayOpcode opcode, const char* where) {
            const bool selected = ModelDetail::has_selector(opcode);
            const std::uint64_t result_id = float_operand_id(result, where);
            validate_float(s, result_id, where);
            if (selected)
                validate_int(s, selector.id(), where);
            for (const auto& v : vars)
                validate_float(s, float_operand_id(v, where), where);
            for (auto b : presence)
                validate_bool(s, b.id(), where);
            if (literals)
                for (auto literal : *literals)
                    Float::Limits::check(literal, where);
            const std::size_t n = literals ? static_cast<std::size_t>(literals->size()) : vars.size();
            if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(std::string(where) + ": too many entries");
            if (!presence.empty() && presence.size() != n)
                throw Float::ArgumentSizeMismatch(where);
            if (selected && n) {
                const std::int64_t last = static_cast<std::int64_t>(offset) + static_cast<std::int64_t>(n) - 1;
                Int::Limits::check(offset, where);
                if (last < Int::Limits::min || last > Int::Limits::max)
                    throw ModelLimitExceeded(std::string(where) + ": selector span outside integer limits");
            }
            ModelDetail::StoreEdit edit(s, where);
            auto& f = edit.family(s.floats);
            std::uint32_t first;
            if (literals) {
                first = edit.reserve(f.array_constants, n);
                for (auto literal : *literals)
                    f.array_constants.push_back(literal);
            } else {
                first = edit.reserve(f.array_variables, n);
                for (const auto& v : vars)
                    f.array_variables.push_back(handle_index(float_operand_id(v, where)));
            }
            const std::uint32_t presences = edit.reserve(f.array_presences, presence.size());
            for (auto b : presence)
                f.array_presences.push_back(handle_index(b.id()));
            const std::uint32_t record = edit.reserve(f.arrays, 1);
            f.arrays.push_back({first, static_cast<std::uint32_t>(n), selected ? handle_index(selector.id()) : 0,
                                handle_index(result_id), presences, offset, opcode});
            (void)edit.append_operation(ModelDetail::OperationKind::FloatArray, record);
            edit.commit();
        }
    } // namespace
    namespace {
        /// The values of optional floats \a x.
        ModelDetail::Pool<Model::FloatExpr>
        float_optional_values(const Model::OptionalFloatExprArgs& x) {
            ModelDetail::Pool<Model::FloatExpr> values;
            values.reserve(static_cast<std::size_t>(x.size()));
            for (const auto& entry : x)
                values.push_back(entry.value);
            return values;
        }
        /// The Boolean presences of optional floats \a x.
        ModelDetail::Pool<BoolRef>
        float_optional_presences(const Model::OptionalFloatExprArgs& x, const char* where) {
            ModelDetail::Pool<BoolRef> presences;
            presences.reserve(static_cast<std::size_t>(x.size()));
            for (const auto& entry : x)
                presences.push_back(ModelDetail::BoolIdentity::require(entry.present, where));
            return presences;
        }
    } // namespace
    void
    element(Model& m, const FloatValArgs& a, Model::IntExpr index, int o, const Model::FloatExpr& z) {
        const IntRef i = ModelDetail::IntIdentity::require(std::move(index), "element(Model,float)");
        record_float_array(construction_store(Access::store(m), "element(Model,float literals)"), &a, {}, {}, i, o, z,
                           ModelDetail::FloatArrayOpcode::ElementConstants, "element(Model,float literals)");
    }
    void
    element(Model& m, const Model::FloatExprArgs& a, Model::IntExpr index, int o, const Model::FloatExpr& z) {
        const IntRef i = ModelDetail::IntIdentity::require(std::move(index), "element(Model,float)");
        record_float_array(construction_store(Access::store(m), "element(Model,float variables)"), nullptr,
                           ModelDetail::view(a), {}, i, o, z, ModelDetail::FloatArrayOpcode::ElementVariables,
                           "element(Model,float variables)");
    }
    void
    element(Model& m, const Model::OptionalFloatExprArgs& a, Model::IntExpr index, int o, const Model::FloatExpr& z) {
        const char* where = "element(Model,optional float variables)";
        const IntRef i = ModelDetail::IntIdentity::require(std::move(index), where);
        record_float_array(construction_store(Access::store(m), where), nullptr,
                           ModelDetail::view(float_optional_values(a)),
                           ModelDetail::view(float_optional_presences(a, where)), i, o, z,
                           ModelDetail::FloatArrayOpcode::ElementOptional, where);
    }
    void
    member(Model& m, const Model::FloatExprArgs& a, const Model::FloatExpr& z) {
        record_float_array(construction_store(Access::store(m), "member(Model,float variables)"), nullptr,
                           ModelDetail::view(a), {}, IntRef(), 0, z, ModelDetail::FloatArrayOpcode::MemberVariables,
                           "member(Model,float variables)");
    }
    void
    member(Model& m, const FloatValArgs& a, const Model::FloatExpr& z) {
        record_float_array(construction_store(Access::store(m), "member(Model,float literals)"), &a, {}, {}, IntRef(),
                           0, z, ModelDetail::FloatArrayOpcode::MemberConstants, "member(Model,float literals)");
    }
    void
    member(Model& m, const Model::OptionalFloatExprArgs& a, const Model::FloatExpr& z) {
        const char* where = "member(Model,optional float variables)";
        record_float_array(construction_store(Access::store(m), where), nullptr,
                           ModelDetail::view(float_optional_values(a)),
                           ModelDetail::view(float_optional_presences(a, where)), IntRef(), 0, z,
                           ModelDetail::FloatArrayOpcode::MemberOptional, where);
    }
    namespace {
        void
        record_float_order(ModelDetail::Store& s, ModelDetail::FloatOrderOpcode opcode,
                           std::span<const Model::FloatExpr> a, std::span<const Model::FloatExpr> b,
                           std::span<const IntRef> q, std::span<const BoolRef> presence,
                           const Model::FloatExpr& float_result, IntRef int_result, int offset, bool tiebreak,
                           const char* where, bool weak = false, BoolRef result_presence = BoolRef()) {
            const bool extrema = opcode >= ModelDetail::FloatOrderOpcode::Minimum;
            const bool argument = opcode == ModelDetail::FloatOrderOpcode::ArgMinimum ||
                                  opcode == ModelDetail::FloatOrderOpcode::ArgMaximum;
            if (weak && !argument)
                throw ModelInvalidArgument(std::string(where) + ": weak result on non-argument constraint");
            if (a.size() > static_cast<std::size_t>(INT_MAX) || b.size() > static_cast<std::size_t>(INT_MAX) ||
                q.size() > static_cast<std::size_t>(INT_MAX))
                throw ModelLimitExceeded(std::string(where) + ": too many entries");
            if ((opcode == ModelDetail::FloatOrderOpcode::Sort || opcode == ModelDetail::FloatOrderOpcode::ArgSort) &&
                a.size() != (opcode == ModelDetail::FloatOrderOpcode::Sort ? b.size() : q.size()))
                throw Float::ArgumentSizeMismatch(where);
            if (extrema && a.empty() && !weak)
                throw Float::TooFewArguments(where);
            if (!presence.empty() && presence.size() != a.size())
                throw Float::ArgumentSizeMismatch(where);
            for (const auto& v : a)
                validate_float(s, float_operand_id(v, where), where);
            for (const auto& v : b)
                validate_float(s, float_operand_id(v, where), where);
            for (auto v : q)
                validate_int(s, v.id(), where);
            for (auto v : presence)
                validate_bool(s, v.id(), where);
            const std::uint64_t float_result_id = extrema && !argument ? float_operand_id(float_result, where) : 0;
            if (extrema && !argument)
                validate_float(s, float_result_id, where);
            if (argument)
                validate_int(s, int_result.id(), where);
            if (weak)
                validate_bool(s, result_presence.id(), where);
            if ((opcode == ModelDetail::FloatOrderOpcode::ArgSort || argument) && !a.empty()) {
                const std::int64_t last = static_cast<std::int64_t>(offset) + static_cast<std::int64_t>(a.size()) - 1;
                Int::Limits::check(offset, where);
                if (last < Int::Limits::min || last > Int::Limits::max)
                    throw ModelLimitExceeded(std::string(where) + ": index span outside integer limits");
            }
            ModelDetail::StoreEdit edit(s, where);
            auto& f = edit.family(s.floats);
            const std::uint32_t first = edit.reserve(f.array_variables, a.size() + b.size());
            for (const auto& v : a)
                f.array_variables.push_back(handle_index(float_operand_id(v, where)));
            for (const auto& v : b)
                f.array_variables.push_back(handle_index(float_operand_id(v, where)));
            const std::uint32_t integers = edit.reserve(f.array_integers, q.size());
            for (auto v : q)
                f.array_integers.push_back(handle_index(v.id()));
            const std::uint32_t presences = edit.reserve(f.array_presences, presence.size());
            for (auto v : presence)
                f.array_presences.push_back(handle_index(v.id()));
            const bool is_arg_sort = opcode == ModelDetail::FloatOrderOpcode::ArgSort;
            const std::uint32_t second_first = is_arg_sort ? integers : static_cast<std::uint32_t>(first + a.size());
            const std::size_t second_count = is_arg_sort ? q.size() : b.size();
            const std::uint32_t result =
                argument ? handle_index(int_result.id()) : (extrema ? handle_index(float_result_id) : 0);
            const std::uint32_t record = edit.reserve(f.orders, 1);
            f.orders.push_back({first, static_cast<std::uint32_t>(a.size()), second_first,
                                static_cast<std::uint32_t>(second_count), result,
                                weak ? handle_index(result_presence.id()) : 0, presences, offset, opcode,
                                !presence.empty(), tiebreak, weak});
            (void)edit.append_operation(ModelDetail::OperationKind::FloatOrder, record);
            edit.commit();
        }
    } // namespace
    namespace {
        /// The monotone order opcode for \a relation.
        ModelDetail::FloatOrderOpcode
        monotone_order(FloatRelType relation, const char* where) {
            using ModelDetail::FloatOrderOpcode;
            switch (relation) {
            case FRT_LQ:
                return FloatOrderOpcode::Increasing;
            case FRT_LT:
                return FloatOrderOpcode::StrictIncreasing;
            case FRT_GQ:
                return FloatOrderOpcode::Decreasing;
            case FRT_GR:
                return FloatOrderOpcode::StrictDecreasing;
            default:
                throw Float::UnknownRelation(where);
            }
        }
    } // namespace
    void
    rel(Model& m, const Model::FloatExprArgs& x, FloatRelType relation) {
        const char* where = "rel(Model,float-array)";
        const auto opcode = monotone_order(relation, where);
        record_float_order(construction_store(Access::store(m), where), opcode, ModelDetail::view(x), {}, {}, {},
                           Model::FloatExpr(), IntRef(), 0, false, where);
    }
    void
    rel(Model& m, const Model::OptionalFloatExprArgs& x, FloatRelType relation) {
        const char* where = "rel(Model,optional-float-array)";
        const auto opcode = monotone_order(relation, where);
        record_float_order(
            construction_store(Access::store(m), where), opcode, ModelDetail::view(float_optional_values(x)), {}, {},
            ModelDetail::view(float_optional_presences(x, where)), Model::FloatExpr(), IntRef(), 0, false, where);
    }
    void
    rel(Model& m, const Model::FloatExprArgs& x, FloatRelType relation, const Model::FloatExprArgs& y) {
        const char* where = "rel(Model,float-arrays)";
        using ModelDetail::FloatOrderOpcode;
        const bool strict = relation == FRT_LT || relation == FRT_GR;
        const FloatOrderOpcode opcode = strict ? FloatOrderOpcode::LexLess : FloatOrderOpcode::LexLessEqual;
        switch (relation) {
        case FRT_LT:
        case FRT_LQ:
            record_float_order(construction_store(Access::store(m), where), opcode, ModelDetail::view(x),
                               ModelDetail::view(y), {}, {}, Model::FloatExpr(), IntRef(), 0, false, where);
            break;
        case FRT_GR:
        case FRT_GQ:
            record_float_order(construction_store(Access::store(m), where), opcode, ModelDetail::view(y),
                               ModelDetail::view(x), {}, {}, Model::FloatExpr(), IntRef(), 0, false, where);
            break;
        default:
            throw Float::UnknownRelation(where);
        }
    }
    void
    sorted(Model& m, const Model::FloatExprArgs& a, const Model::FloatExprArgs& b) {
        record_float_order(construction_store(Access::store(m), "sorted(Model,float)"),
                           ModelDetail::FloatOrderOpcode::Sort, ModelDetail::view(a), ModelDetail::view(b), {}, {},
                           Model::FloatExpr(), IntRef(), 0, false, "sorted(Model,float)");
    }
    void
    arg_sort(Model& m, int o, const Model::FloatExprArgs& values, const Model::IntExprArgs& indexes) {
        const char* where = "arg_sort(Model,float)";
        record_float_order(construction_store(Access::store(m), where), ModelDetail::FloatOrderOpcode::ArgSort,
                           ModelDetail::view(values), {},
                           ModelDetail::view(ModelDetail::IntIdentity::extract(indexes, where)), {}, Model::FloatExpr(),
                           IntRef(), o, true, where);
    }
    namespace {
        /// Record \a z as the extremum \a opcode of \a a.
        void
        record_float_extremum(Model& m, const Model::FloatExprArgs& a, const Model::FloatExpr& z,
                              ModelDetail::FloatOrderOpcode opcode, const char* where) {
            record_float_order(construction_store(Access::store(m), where), opcode, ModelDetail::view(a), {}, {}, {}, z,
                               IntRef(), 0, false, where);
        }
        /// Record \a z as the extremum \a opcode of the present values of \a a.
        void
        record_float_extremum(Model& m, const Model::OptionalFloatExprArgs& a, const Model::FloatExpr& z,
                              ModelDetail::FloatOrderOpcode opcode, const char* where) {
            record_float_order(construction_store(Access::store(m), where), opcode,
                               ModelDetail::view(float_optional_values(a)), {}, {},
                               ModelDetail::view(float_optional_presences(a, where)), z, IntRef(), 0, false, where);
        }
        /// Record \a z as the argument extremum \a opcode of \a a.
        void
        record_float_arg_extremum(Model& m, const Model::FloatExprArgs& a, int o, Model::IntExpr z, bool t,
                                  ModelDetail::FloatOrderOpcode opcode, const char* where) {
            const IntRef r = ModelDetail::IntIdentity::require(std::move(z), where);
            record_float_order(construction_store(Access::store(m), where), opcode, ModelDetail::view(a), {}, {}, {},
                               Model::FloatExpr(), r, o, t, where);
        }
        /// Record \a z as the argument extremum \a opcode of the present
        /// values of \a a; \a present makes the result weak.
        void
        record_float_arg_extremum(Model& m, const Model::OptionalFloatExprArgs& a, int o, const Model::IntExpr& z,
                                  const Model::BoolExpr* present, bool t, ModelDetail::FloatOrderOpcode opcode,
                                  const char* where) {
            record_float_order(construction_store(Access::store(m), where), opcode,
                               ModelDetail::view(float_optional_values(a)), {}, {},
                               ModelDetail::view(float_optional_presences(a, where)), Model::FloatExpr(),
                               ModelDetail::IntIdentity::extract(z, where), o, t, where, present != nullptr,
                               present ? ModelDetail::BoolIdentity::extract(*present, where) : BoolRef());
        }
    } // namespace
    void
    min(Model& m, const Model::FloatExprArgs& a, const Model::FloatExpr& z) {
        record_float_extremum(m, a, z, ModelDetail::FloatOrderOpcode::Minimum, "min(Model,float array)");
    }
    void
    max(Model& m, const Model::FloatExprArgs& a, const Model::FloatExpr& z) {
        record_float_extremum(m, a, z, ModelDetail::FloatOrderOpcode::Maximum, "max(Model,float array)");
    }
    void
    min(Model& m, const Model::OptionalFloatExprArgs& a, const Model::FloatExpr& z) {
        record_float_extremum(m, a, z, ModelDetail::FloatOrderOpcode::Minimum, "min(Model,optional float)");
    }
    void
    max(Model& m, const Model::OptionalFloatExprArgs& a, const Model::FloatExpr& z) {
        record_float_extremum(m, a, z, ModelDetail::FloatOrderOpcode::Maximum, "max(Model,optional float)");
    }
    void
    argmin(Model& m, const Model::FloatExprArgs& a, int o, Model::IntExpr result, bool t) {
        record_float_arg_extremum(m, a, o, std::move(result), t, ModelDetail::FloatOrderOpcode::ArgMinimum,
                                  "argmin(Model,float)");
    }
    void
    argmax(Model& m, const Model::FloatExprArgs& a, int o, Model::IntExpr result, bool t) {
        record_float_arg_extremum(m, a, o, std::move(result), t, ModelDetail::FloatOrderOpcode::ArgMaximum,
                                  "argmax(Model,float)");
    }
    void
    argmin(Model& m, const Model::OptionalFloatExprArgs& a, int o, const Model::IntExpr& result, bool t) {
        record_float_arg_extremum(m, a, o, result, nullptr, t, ModelDetail::FloatOrderOpcode::ArgMinimum,
                                  "argmin(Model,optional float)");
    }
    void
    argmax(Model& m, const Model::OptionalFloatExprArgs& a, int o, const Model::IntExpr& result, bool t) {
        record_float_arg_extremum(m, a, o, result, nullptr, t, ModelDetail::FloatOrderOpcode::ArgMaximum,
                                  "argmax(Model,optional float)");
    }
    void
    argmin(Model& m, const Model::OptionalFloatExprArgs& a, int o, const Model::OptionalIntExpr& z, bool t) {
        record_float_arg_extremum(m, a, o, z.value, &z.present, t, ModelDetail::FloatOrderOpcode::ArgMinimum,
                                  "argmin(Model,weak optional float)");
    }
    void
    argmax(Model& m, const Model::OptionalFloatExprArgs& a, int o, const Model::OptionalIntExpr& z, bool t) {
        record_float_arg_extremum(m, a, o, z.value, &z.present, t, ModelDetail::FloatOrderOpcode::ArgMaximum,
                                  "argmax(Model,weak optional float)");
    }

} // namespace Gecode

// STATISTICS: model-any
