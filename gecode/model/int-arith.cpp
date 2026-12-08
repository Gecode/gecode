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
#include <gecode/model/posting-internal.hpp>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    void
    ModelDetail::IntArithmeticRecorder::record(Model& model, ModelIntArithmeticOpcode opcode,
                                               const std::uint64_t operands[3], unsigned char terminals,
                                               IntPropLevel ipl, const char* where) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        validate_propagation_level(ipl, where);
        const unsigned int arity = model_int_arithmetic_arity(opcode);
        // Callers mark constant operands only among the first arity positions.
        assert((terminals & ~static_cast<unsigned char>((1U << arity) - 1U)) == 0);
        for (unsigned int i = 0; i < arity; i++) {
            if (terminals & (1U << i))
                Int::Limits::check(static_cast<long long>(operands[i]), where);
            else
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, operands[i], where);
        }
        // Lowering reads the exponent of pow and nroot as a constant.
        if (opcode == ModelIntArithmeticOpcode::IntPow || opcode == ModelIntArithmeticOpcode::IntNRoot) {
            if (!(terminals & 2U))
                throw ModelInvalidArgument(std::string(where) + ": exponent must be a constant");
            const int n = static_cast<int>(static_cast<std::int64_t>(operands[1]));
            if (opcode == ModelIntArithmeticOpcode::IntPow)
                Int::Limits::nonnegative(n, where);
            else
                Int::Limits::positive(n, where);
        }
        ModelDetail::IntArithmeticRecord record = {{0, 0, 0}, opcode, terminals, static_cast<unsigned char>(ipl), 0};
        for (unsigned int i = 0; i < arity; i++)
            record.operands[i] = (terminals & (1U << i))
                                     ? static_cast<std::uint32_t>(static_cast<std::int32_t>(operands[i]))
                                     : ModelDetail::handle_index(operands[i]);
        ModelDetail::StoreEdit edit(s, where);
        auto& records = edit.family(s.core).int_arithmetic;
        const std::uint32_t index = edit.reserve(records, 1);
        records.push_back(record);
        (void)edit.append_operation(ModelDetail::OperationKind::IntArithmetic, index);
        edit.commit();
    }

    void
    ModelDetail::IntArithmeticRecorder::record(Model& model, ModelIntArithmeticOpcode opcode,
                                               const Model::IntExpr expressions[3], IntPropLevel ipl,
                                               const char* where) {
        std::uint64_t operands[3] = {0, 0, 0};
        unsigned char terminals = 0;
        const unsigned int arity = model_int_arithmetic_arity(opcode);
        for (unsigned int i = 0; i < arity; i++) {
            const ModelDetail::IntOperand operand = ModelDetail::IntIdentity::operand(expressions[i], where);
            if (operand.constant) {
                operands[i] = static_cast<std::uint64_t>(static_cast<std::int64_t>(operand.value));
                terminals |= static_cast<unsigned char>(1U << i);
            } else {
                operands[i] = operand.id;
            }
        }
        record(model, opcode, operands, terminals, ipl, where);
    }

    void
    mult(Model& model, Model::IntExpr x, Model::IntExpr y, Model::IntExpr z, IntPropLevel ipl) {
        const Model::IntExpr operands[3] = {std::move(x), std::move(y), std::move(z)};
        ModelDetail::IntArithmeticRecorder::record(model, ModelIntArithmeticOpcode::IntTimes, operands, ipl,
                                                   "mult(Model)");
    }

    void
    abs(Model& model, Model::IntExpr x, Model::IntExpr y, IntPropLevel ipl) {
        const Model::IntExpr operands[3] = {std::move(x), std::move(y), 0};
        ModelDetail::IntArithmeticRecorder::record(model, ModelIntArithmeticOpcode::IntAbs, operands, ipl,
                                                   "abs(Model)");
    }

    void
    div(Model& model, Model::IntExpr x0, Model::IntExpr x1, Model::IntExpr x2, IntPropLevel ipl) {
        const Model::IntExpr operands[3] = {std::move(x0), std::move(x1), std::move(x2)};
        ModelDetail::IntArithmeticRecorder::record(model, ModelIntArithmeticOpcode::IntDiv, operands, ipl,
                                                   "div(Model)");
    }

    void
    mod(Model& model, Model::IntExpr x0, Model::IntExpr x1, Model::IntExpr x2, IntPropLevel ipl) {
        const Model::IntExpr operands[3] = {std::move(x0), std::move(x1), std::move(x2)};
        ModelDetail::IntArithmeticRecorder::record(model, ModelIntArithmeticOpcode::IntMod, operands, ipl,
                                                   "mod(Model)");
    }

    void
    sqr(Model& model, Model::IntExpr x0, Model::IntExpr x1, IntPropLevel ipl) {
        const Model::IntExpr operands[3] = {std::move(x0), std::move(x1), 0};
        ModelDetail::IntArithmeticRecorder::record(model, ModelIntArithmeticOpcode::IntSqr, operands, ipl,
                                                   "sqr(Model)");
    }

    void
    sqrt(Model& model, Model::IntExpr x0, Model::IntExpr x1, IntPropLevel ipl) {
        const Model::IntExpr operands[3] = {std::move(x0), std::move(x1), 0};
        ModelDetail::IntArithmeticRecorder::record(model, ModelIntArithmeticOpcode::IntSqrt, operands, ipl,
                                                   "sqrt(Model)");
    }

    void
    pow(Model& model, Model::IntExpr x0, int n, Model::IntExpr x1, IntPropLevel ipl) {
        const char* where = "pow(Model)";
        Int::Limits::nonnegative(n, where);
        const Model::IntExpr operands[3] = {std::move(x0), n, std::move(x1)};
        ModelDetail::IntArithmeticRecorder::record(model, ModelIntArithmeticOpcode::IntPow, operands, ipl, where);
    }

    void
    nroot(Model& model, Model::IntExpr x0, int n, Model::IntExpr x1, IntPropLevel ipl) {
        const char* where = "nroot(Model)";
        Int::Limits::positive(n, where);
        const Model::IntExpr operands[3] = {std::move(x0), n, std::move(x1)};
        ModelDetail::IntArithmeticRecorder::record(model, ModelIntArithmeticOpcode::IntNRoot, operands, ipl, where);
    }

    namespace {

        /// Record result = condition ? yes : no with IteFlag bits \a flags.
        void
        record_ite(Model& model, BoolRef condition, std::uint64_t yes, std::uint64_t no, std::uint64_t result,
                   unsigned char flags, IntPropLevel ipl, const char* where) {
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
            validate_propagation_level(ipl, where);
            validate_bool(s, condition.id(), where);
            for (std::uint64_t id : {yes, no, result})
                if (flags & ModelDetail::IteFlag::boolean)
                    validate_bool(s, id, where);
                else
                    validate_int(s, id, where);
            ModelDetail::StoreEdit edit(s, where);
            auto& records = edit.family(s.core).ites;
            const std::uint32_t index = edit.reserve(records, 1);
            records.push_back({ModelDetail::handle_index(condition.id()),
                               ModelDetail::handle_index(yes),
                               ModelDetail::handle_index(no),
                               ModelDetail::handle_index(result),
                               static_cast<unsigned char>(ipl),
                               flags,
                               {0, 0}});
            (void)edit.append_operation(ModelDetail::OperationKind::IntIte, index);
            edit.commit();
        }

    } // namespace

    void
    ite(Model& model, const Model::BoolExpr& b, Model::IntExpr x, Model::IntExpr y, Model::IntExpr z,
        IntPropLevel ipl) {
        const char* where = "ite(Model,int)";
        record_ite(model, ModelDetail::BoolIdentity::extract(b, where),
                   ModelDetail::IntIdentity::require(std::move(x), where).id(),
                   ModelDetail::IntIdentity::require(std::move(y), where).id(),
                   ModelDetail::IntIdentity::require(std::move(z), where).id(), 0, ipl, where);
    }

    void
    ite(Model& model, const Model::BoolExpr& b, const Model::BoolExpr& x, const Model::BoolExpr& y,
        const Model::BoolExpr& z, IntPropLevel ipl) {
        const char* where = "ite(Model,bool)";
        record_ite(model, ModelDetail::BoolIdentity::extract(b, where),
                   ModelDetail::BoolIdentity::extract(x, where).id(), ModelDetail::BoolIdentity::extract(y, where).id(),
                   ModelDetail::BoolIdentity::extract(z, where).id(), ModelDetail::IteFlag::boolean, ipl, where);
    }

    namespace {

        /// Set the reification fields of \a record from the validated \a q.
        void
        set_int_factor_reification(ModelDetail::IntFactorRecord& record, const Model::Reify& q) {
            using namespace ModelDetail::IntFactorFlag;
            record.flags |= reified;
            record.mode = Access::mode(q);
            switch (Access::literal(q)) {
            case 0:
                record.control = handle_index(Access::control(q));
                break;
            case 1:
                record.flags |= false_control;
                break;
            default:
                record.flags |= true_control;
                break;
            }
        }

        /**
         * Record the integer factor constraint \a opcode over \a factors,
         * reified by \a q when it is given. \a result is ignored unless
         * int_factor_has_result and \a modulus is used only by ProductMod. Every check precedes the
         * store edit, so a rejected posting leaves the model unchanged.
         */
        void
        record_int_factor(Model& model, ModelIntFactorOpcode opcode, std::span<const IntRef> factors, IntRef result,
                          ModelDetail::IntOperand modulus, const Model::Reify* q, IntPropLevel ipl, const char* where) {
            ModelDetail::Store& s = construction_store(Access::store(model), where);
            validate_propagation_level(ipl, where);
            for (IntRef factor : factors)
                validate_int(s, factor.id(), where);
            const bool has_result = ModelDetail::int_factor_has_result(opcode);
            const bool has_modulus = opcode == ModelIntFactorOpcode::ProductMod;
            if (has_result)
                validate_int(s, result.id(), where);
            if (has_modulus && !modulus.constant)
                validate_int(s, modulus.id, where);
            if (q)
                ModelDetail::ReificationValidator::validate(s, *q, where);
            if (has_modulus && modulus.constant)
                Int::Limits::positive(modulus.value, where);
            if (factors.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(std::string(where) + ": too many arguments");
            ModelDetail::IntFactorRecord record = {
                0, static_cast<std::uint32_t>(factors.size()), 0, 0, 0, opcode, 0, 0, static_cast<unsigned char>(ipl)};
            if (has_result)
                record.result = handle_index(result.id());
            if (has_modulus && modulus.constant) {
                record.modulus = static_cast<std::uint32_t>(modulus.value);
                record.flags |= ModelDetail::IntFactorFlag::constant_modulus;
            } else if (has_modulus) {
                record.modulus = handle_index(modulus.id);
            }
            if (q)
                set_int_factor_reification(record, *q);
            ModelDetail::StoreEdit edit(s, where);
            auto& core = edit.family(s.core);
            record.first = edit.reserve(core.int_factor_variables, factors.size());
            append_indexes(core.int_factor_variables, factors);
            const std::uint32_t index = edit.reserve(core.int_factors, 1);
            core.int_factors.push_back(record);
            (void)edit.append_operation(ModelDetail::OperationKind::IntFactor, index);
            edit.commit();
        }

        /// The modulus operand of the opcodes without a modulus.
        constexpr ModelDetail::IntOperand no_modulus{0, 0, false};

        /// Record gcd(x0,x1) = x2, reified by \a q when it is given.
        void
        record_gcd(Model& model, const Model::IntExpr& x0, const Model::IntExpr& x1, const Model::IntExpr& x2,
                   const Model::Reify* q, IntPropLevel ipl, const char* where) {
            const IntRef operands[2] = {ModelDetail::IntIdentity::extract(x0, where),
                                        ModelDetail::IntIdentity::extract(x1, where)};
            record_int_factor(model, ModelIntFactorOpcode::Gcd, {operands, 2},
                              ModelDetail::IntIdentity::extract(x2, where), no_modulus, q, ipl, where);
        }

        /// Record that \a y is the product of \a x modulo \a m, or the plain
        /// product without \a m, reified by \a q when it is given.
        void
        record_product(Model& model, ModelIntFactorOpcode opcode, const Model::IntExprArgs& x,
                       ModelDetail::IntOperand m, const Model::IntExpr& y, const Model::Reify* q, IntPropLevel ipl,
                       const char* where) {
            const auto factors = ModelDetail::IntIdentity::extract(x, where);
            record_int_factor(model, opcode, ModelDetail::view(factors), ModelDetail::IntIdentity::extract(y, where), m,
                              q, ipl, where);
        }

        /// The constant modulus \a m of product_mod.
        ModelDetail::IntOperand
        constant_modulus(int m) {
            return {0, m, true};
        }

        /// The variable modulus \a m of product_mod.
        ModelDetail::IntOperand
        variable_modulus(const Model::IntExpr& m, const char* where) {
            return {ModelDetail::IntIdentity::extract(m, where).id(), 0, false};
        }

    } // namespace

    void
    gcd(Model& model, const Model::IntExpr& x0, const Model::IntExpr& x1, const Model::IntExpr& x2, IntPropLevel ipl) {
        record_gcd(model, x0, x1, x2, nullptr, ipl, "gcd(Model)");
    }

    void
    gcd(Model& model, const Model::IntExpr& x0, const Model::IntExpr& x1, const Model::IntExpr& x2, Model::Reify q,
        IntPropLevel ipl) {
        record_gcd(model, x0, x1, x2, &q, ipl, "gcd(Model,reified)");
    }

    void
    divides(Model& model, const Model::IntExpr& divisor, const Model::IntExpr& dividend, Model::Reify q,
            IntPropLevel ipl) {
        const char* where = "divides(Model)";
        const IntRef operands[2] = {ModelDetail::IntIdentity::extract(divisor, where),
                                    ModelDetail::IntIdentity::extract(dividend, where)};
        record_int_factor(model, ModelIntFactorOpcode::Divides, {operands, 2}, IntRef(), no_modulus, &q, ipl, where);
    }

    void
    divmod(Model& model, const Model::IntExpr& x0, const Model::IntExpr& x1, const Model::IntExpr& x2,
           const Model::IntExpr& x3, IntPropLevel ipl) {
        const char* where = "divmod(Model)";
        const IntRef operands[4] = {
            ModelDetail::IntIdentity::extract(x0, where), ModelDetail::IntIdentity::extract(x1, where),
            ModelDetail::IntIdentity::extract(x2, where), ModelDetail::IntIdentity::extract(x3, where)};
        record_int_factor(model, ModelIntFactorOpcode::DivMod, {operands, 4}, IntRef(), no_modulus, nullptr, ipl,
                          where);
    }

    void
    product(Model& model, const Model::IntExprArgs& x, const Model::IntExpr& y, IntPropLevel ipl) {
        record_product(model, ModelIntFactorOpcode::Product, x, no_modulus, y, nullptr, ipl, "product(Model)");
    }

    void
    product(Model& model, const Model::IntExprArgs& x, const Model::IntExpr& y, Model::Reify q, IntPropLevel ipl) {
        record_product(model, ModelIntFactorOpcode::Product, x, no_modulus, y, &q, ipl, "product(Model,reified)");
    }

    void
    product_mod(Model& model, const Model::IntExprArgs& x, int m, const Model::IntExpr& y, IntPropLevel ipl) {
        record_product(model, ModelIntFactorOpcode::ProductMod, x, constant_modulus(m), y, nullptr, ipl,
                       "product_mod(Model)");
    }

    void
    product_mod(Model& model, const Model::IntExprArgs& x, int m, const Model::IntExpr& y, Model::Reify q,
                IntPropLevel ipl) {
        record_product(model, ModelIntFactorOpcode::ProductMod, x, constant_modulus(m), y, &q, ipl,
                       "product_mod(Model,reified)");
    }

    void
    product_mod(Model& model, const Model::IntExprArgs& x, const Model::IntExpr& m, const Model::IntExpr& y,
                IntPropLevel ipl) {
        const char* where = "product_mod(Model,variable modulus)";
        record_product(model, ModelIntFactorOpcode::ProductMod, x, variable_modulus(m, where), y, nullptr, ipl, where);
    }

    void
    product_mod(Model& model, const Model::IntExprArgs& x, const Model::IntExpr& m, const Model::IntExpr& y,
                Model::Reify q, IntPropLevel ipl) {
        const char* where = "product_mod(Model,variable modulus,reified)";
        record_product(model, ModelIntFactorOpcode::ProductMod, x, variable_modulus(m, where), y, &q, ipl, where);
    }

    void
    ModelDetail::ExtremaRecorder::record(Model& model, ModelExtremaOpcode opcode, ModelExtremaKind kind,
                                         std::span<const std::uint64_t> variables,
                                         std::span<const std::uint64_t> presences, std::uint64_t result,
                                         std::uint64_t selector, int offset, bool tiebreak, IntPropLevel ipl,
                                         const char* where) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        validate_propagation_level(ipl, where);
        if (variables.empty())
            throw Int::TooFewArguments(where);
        if (!presences.empty() && presences.size() != variables.size())
            throw Int::ArgumentSizeMismatch(where);
        if (variables.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded(std::string(where) + ": too many arguments");
        const bool ordered_argument =
            opcode == ModelExtremaOpcode::ArgMinimum || opcode == ModelExtremaOpcode::ArgMaximum;
        if (ordered_argument && offset < 0)
            throw Int::OutOfLimits(where);
        if (ordered_argument) {
            const std::int64_t last =
                static_cast<std::int64_t>(offset) + static_cast<std::int64_t>(variables.size() - 1U);
            if (offset < Int::Limits::min || offset > Int::Limits::max || last < Int::Limits::min ||
                last > Int::Limits::max)
                throw Int::OutOfLimits(where);
        }
        if (opcode == ModelExtremaOpcode::ArgValue)
            validate_element_selectors(offset, variables.size(), where);
        for (auto v : variables)
            kind == ModelExtremaKind::Integer
                ? ModelDetail::construction_validate<ModelDetail::IntFamily>(s, v, where)
                : ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, v, where);
        for (auto p : presences)
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, p, where);
        const bool argument = opcode == ModelExtremaOpcode::ArgMinimum || opcode == ModelExtremaOpcode::ArgMaximum ||
                              opcode == ModelExtremaOpcode::ArgValue;
        if (argument)
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, selector, where);
        // Native integer argmin and argmax reject this sharing; the Boolean
        // and optional forms accept it.
        if (ordered_argument && kind == ModelExtremaKind::Integer && presences.empty() &&
            std::ranges::find(variables, selector) != variables.end())
            throw Int::ArgumentSame(where);
        if (opcode == ModelExtremaOpcode::Minimum || opcode == ModelExtremaOpcode::Maximum ||
            opcode == ModelExtremaOpcode::ArgValue)
            kind == ModelExtremaKind::Integer
                ? ModelDetail::construction_validate<ModelDetail::IntFamily>(s, result, where)
                : ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, result, where);
        ModelDetail::StoreEdit edit(s, where);
        auto& extrema = edit.family(s.globals).extrema;
        // Presences run parallel to the variables, zero when absent.
        const std::uint32_t first = edit.reserve(extrema.variables, variables.size());
        (void)edit.reserve(extrema.presences, variables.size());
        for (auto v : variables)
            extrema.variables.push_back(ModelDetail::handle_index(v));
        if (presences.empty())
            extrema.presences.resize(extrema.presences.size() + variables.size(), 0);
        else
            for (auto p : presences)
                extrema.presences.push_back(ModelDetail::handle_index(p));
        const std::uint32_t record = edit.reserve(extrema.records, 1);
        extrema.records.push_back({first, static_cast<std::uint32_t>(variables.size()),
                                   ModelDetail::handle_index(result),
                                   argument ? ModelDetail::handle_index(selector) : 0U, offset, opcode, kind,
                                   static_cast<unsigned char>((presences.empty() ? 0U : 1U) | (tiebreak ? 2U : 0U)),
                                   static_cast<unsigned char>(ipl)});
        (void)edit.append_operation(ModelDetail::OperationKind::Extrema, record);
        edit.commit();
    }

    namespace {
        template <class Handles>
        ModelDetail::Pool<std::uint64_t>
        extrema_ids(const Handles& a) {
            ModelDetail::Pool<std::uint64_t> r;
            r.reserve(a.size());
            for (auto x : a)
                r.push_back(x.id());
            return r;
        }
        ModelDetail::Pool<std::uint64_t>
        extrema_ids(const Model::IntExprArgs& a, const char* where) {
            return extrema_ids(ModelDetail::IntIdentity::extract(a, where));
        }
        ModelDetail::Pool<std::uint64_t>
        extrema_ids(const Model::BoolExprArgs& a, const char* where) {
            return extrema_ids(ModelDetail::BoolIdentity::extract(a, where));
        }
    } // namespace
    void
    min(Model& m, Model::IntExpr a, Model::IntExpr b, const Model::IntExpr& z, IntPropLevel p) {
        min(m, Model::IntExprArgs{std::move(a), std::move(b)}, z, p);
    }
    void
    max(Model& m, Model::IntExpr a, Model::IntExpr b, const Model::IntExpr& z, IntPropLevel p) {
        max(m, Model::IntExprArgs{std::move(a), std::move(b)}, z, p);
    }
    void
    min(Model& m, const Model::IntExprArgs& a, const Model::IntExpr& z, IntPropLevel p) {
        const char* where = "min(Model)";
        ModelDetail::ExtremaRecorder::record(m, ModelExtremaOpcode::Minimum, ModelExtremaKind::Integer,
                                             ModelDetail::view(extrema_ids(a, where)), {},
                                             ModelDetail::IntIdentity::extract(z, where).id(), 0, 0, false, p, where);
    }
    void
    max(Model& m, const Model::IntExprArgs& a, const Model::IntExpr& z, IntPropLevel p) {
        const char* where = "max(Model)";
        ModelDetail::ExtremaRecorder::record(m, ModelExtremaOpcode::Maximum, ModelExtremaKind::Integer,
                                             ModelDetail::view(extrema_ids(a, where)), {},
                                             ModelDetail::IntIdentity::extract(z, where).id(), 0, 0, false, p, where);
    }
    void
    min(Model& m, const Model::BoolExprArgs& a, Model::BoolExpr z, IntPropLevel p) {
        const char* where = "min(Model,bool)";
        ModelDetail::ExtremaRecorder::record(
            m, ModelExtremaOpcode::Minimum, ModelExtremaKind::Boolean, ModelDetail::view(extrema_ids(a, where)), {},
            ModelDetail::BoolIdentity::require(std::move(z), where).id(), 0, 0, false, p, where);
    }
    void
    max(Model& m, const Model::BoolExprArgs& a, Model::BoolExpr z, IntPropLevel p) {
        const char* where = "max(Model,bool)";
        ModelDetail::ExtremaRecorder::record(
            m, ModelExtremaOpcode::Maximum, ModelExtremaKind::Boolean, ModelDetail::view(extrema_ids(a, where)), {},
            ModelDetail::BoolIdentity::require(std::move(z), where).id(), 0, 0, false, p, where);
    }
    void
    argmin(Model& m, const Model::IntExprArgs& a, int o, const Model::IntExpr& z, bool t, IntPropLevel p) {
        const char* where = "argmin(Model)";
        ModelDetail::ExtremaRecorder::record(m, ModelExtremaOpcode::ArgMinimum, ModelExtremaKind::Integer,
                                             ModelDetail::view(extrema_ids(a, where)), {}, 0,
                                             ModelDetail::IntIdentity::extract(z, where).id(), o, t, p, where);
    }
    void
    argmax(Model& m, const Model::IntExprArgs& a, int o, const Model::IntExpr& z, bool t, IntPropLevel p) {
        const char* where = "argmax(Model)";
        ModelDetail::ExtremaRecorder::record(m, ModelExtremaOpcode::ArgMaximum, ModelExtremaKind::Integer,
                                             ModelDetail::view(extrema_ids(a, where)), {}, 0,
                                             ModelDetail::IntIdentity::extract(z, where).id(), o, t, p, where);
    }
    void
    argmin(Model& m, const Model::BoolExprArgs& a, int o, const Model::IntExpr& z, bool t, IntPropLevel p) {
        const char* where = "argmin(Model,bool)";
        ModelDetail::ExtremaRecorder::record(m, ModelExtremaOpcode::ArgMinimum, ModelExtremaKind::Boolean,
                                             ModelDetail::view(extrema_ids(a, where)), {}, 0,
                                             ModelDetail::IntIdentity::extract(z, where).id(), o, t, p, where);
    }
    void
    argmax(Model& m, const Model::BoolExprArgs& a, int o, const Model::IntExpr& z, bool t, IntPropLevel p) {
        const char* where = "argmax(Model,bool)";
        ModelDetail::ExtremaRecorder::record(m, ModelExtremaOpcode::ArgMaximum, ModelExtremaKind::Boolean,
                                             ModelDetail::view(extrema_ids(a, where)), {}, 0,
                                             ModelDetail::IntIdentity::extract(z, where).id(), o, t, p, where);
    }
    namespace {
        /// Record extrema over the present entries of optional \a a.
        template <class OptionalArgs>
        void
        record_optional_extrema(Model& m, ModelExtremaOpcode opcode, ModelExtremaKind kind, const OptionalArgs& a,
                                std::uint64_t result, std::uint64_t selector, int o, bool t, IntPropLevel p,
                                const char* where) {
            const auto split = ModelDetail::parallel_presence(a, where);
            ModelDetail::ExtremaRecorder::record(m, opcode, kind, ModelDetail::view(extrema_ids(split.values)),
                                                 ModelDetail::view(extrema_ids(split.presences)), result, selector, o,
                                                 t, p, where);
        }
    } // namespace
    void
    min(Model& m, const Model::OptionalIntExprArgs& a, const Model::IntExpr& z, IntPropLevel p) {
        const char* where = "min(Model,optional)";
        record_optional_extrema(m, ModelExtremaOpcode::Minimum, ModelExtremaKind::Integer, a,
                                ModelDetail::IntIdentity::extract(z, where).id(), 0, 0, false, p, where);
    }
    void
    max(Model& m, const Model::OptionalIntExprArgs& a, const Model::IntExpr& z, IntPropLevel p) {
        const char* where = "max(Model,optional)";
        record_optional_extrema(m, ModelExtremaOpcode::Maximum, ModelExtremaKind::Integer, a,
                                ModelDetail::IntIdentity::extract(z, where).id(), 0, 0, false, p, where);
    }
    void
    min(Model& m, const Model::OptionalBoolExprArgs& a, const Model::BoolExpr& z, IntPropLevel p) {
        const char* where = "min(Model,optional bool)";
        record_optional_extrema(m, ModelExtremaOpcode::Minimum, ModelExtremaKind::Boolean, a,
                                ModelDetail::BoolIdentity::extract(z, where).id(), 0, 0, false, p, where);
    }
    void
    max(Model& m, const Model::OptionalBoolExprArgs& a, const Model::BoolExpr& z, IntPropLevel p) {
        const char* where = "max(Model,optional bool)";
        record_optional_extrema(m, ModelExtremaOpcode::Maximum, ModelExtremaKind::Boolean, a,
                                ModelDetail::BoolIdentity::extract(z, where).id(), 0, 0, false, p, where);
    }
    void
    argmin(Model& m, const Model::OptionalIntExprArgs& a, int o, const Model::IntExpr& z, bool t, IntPropLevel p) {
        const char* where = "argmin(Model,optional)";
        record_optional_extrema(m, ModelExtremaOpcode::ArgMinimum, ModelExtremaKind::Integer, a, 0,
                                ModelDetail::IntIdentity::extract(z, where).id(), o, t, p, where);
    }
    void
    argmax(Model& m, const Model::OptionalIntExprArgs& a, int o, const Model::IntExpr& z, bool t, IntPropLevel p) {
        const char* where = "argmax(Model,optional)";
        record_optional_extrema(m, ModelExtremaOpcode::ArgMaximum, ModelExtremaKind::Integer, a, 0,
                                ModelDetail::IntIdentity::extract(z, where).id(), o, t, p, where);
    }
    void
    argmin(Model& m, const Model::OptionalBoolExprArgs& a, int o, const Model::IntExpr& z, bool t, IntPropLevel p) {
        const char* where = "argmin(Model,optional bool)";
        record_optional_extrema(m, ModelExtremaOpcode::ArgMinimum, ModelExtremaKind::Boolean, a, 0,
                                ModelDetail::IntIdentity::extract(z, where).id(), o, t, p, where);
    }
    void
    argmax(Model& m, const Model::OptionalBoolExprArgs& a, int o, const Model::IntExpr& z, bool t, IntPropLevel p) {
        const char* where = "argmax(Model,optional bool)";
        record_optional_extrema(m, ModelExtremaOpcode::ArgMaximum, ModelExtremaKind::Boolean, a, 0,
                                ModelDetail::IntIdentity::extract(z, where).id(), o, t, p, where);
    }
    void
    argval(Model& m, const Model::IntExprArgs& a, int o, const Model::IntExpr& i, const Model::IntExpr& z,
           IntPropLevel p) {
        const char* where = "argval(Model)";
        ModelDetail::ExtremaRecorder::record(m, ModelExtremaOpcode::ArgValue, ModelExtremaKind::Integer,
                                             ModelDetail::view(extrema_ids(a, where)), {},
                                             ModelDetail::IntIdentity::extract(z, where).id(),
                                             ModelDetail::IntIdentity::extract(i, where).id(), o, false, p, where);
    }
    void
    argval(Model& m, const Model::BoolExprArgs& a, int o, const Model::IntExpr& i, Model::BoolExpr z, IntPropLevel p) {
        const char* where = "argval(Model,bool)";
        ModelDetail::ExtremaRecorder::record(m, ModelExtremaOpcode::ArgValue, ModelExtremaKind::Boolean,
                                             ModelDetail::view(extrema_ids(a, where)), {},
                                             ModelDetail::BoolIdentity::require(std::move(z), where).id(),
                                             ModelDetail::IntIdentity::extract(i, where).id(), o, false, p, where);
    }
    void
    argval(Model& m, const Model::OptionalIntExprArgs& a, int o, const Model::IntExpr& i, const Model::IntExpr& z,
           IntPropLevel p) {
        const char* where = "argval(Model,optional)";
        record_optional_extrema(m, ModelExtremaOpcode::ArgValue, ModelExtremaKind::Integer, a,
                                ModelDetail::IntIdentity::extract(z, where).id(),
                                ModelDetail::IntIdentity::extract(i, where).id(), o, false, p, where);
    }
    void
    argval(Model& m, const Model::OptionalBoolExprArgs& a, int o, const Model::IntExpr& i, const Model::BoolExpr& z,
           IntPropLevel p) {
        const char* where = "argval(Model,optional bool)";
        record_optional_extrema(m, ModelExtremaOpcode::ArgValue, ModelExtremaKind::Boolean, a,
                                ModelDetail::BoolIdentity::extract(z, where).id(),
                                ModelDetail::IntIdentity::extract(i, where).id(), o, false, p, where);
    }

} // namespace Gecode

// STATISTICS: model-any
