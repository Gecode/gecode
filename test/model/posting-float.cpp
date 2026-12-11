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

/*
 * Float posting tests.
 */

#include <gecode/kernel.hh>

#ifdef GECODE_HAS_FLOAT_VARS

#include <gecode/model.hh>
#include <gecode/model/records/element.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <memory>
#include <limits>
#include <stdexcept>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::Inspector;
    using ModelSupport::legalizes_independently_of_cse;
    using ModelSupport::order_levels;
    using ModelSupport::rejects;

    /// Float auxiliaries as operands, kept, and rejected from foreign or later models
    class FloatAuxRetention : public Test::Base {
    public:
        FloatAuxRetention() : Test::Base("Model::Posting::Float::AuxRetention") {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model source;
                FloatAux ancestral = source.float_aux(2, 2);
                Gecode::Model model(source);
                if (!model.float_auxs(0, 0, 0).empty())
                    return false;
                FloatAux helper = model.float_aux(3, 3);
                FloatRef kept = model.keep(helper);
                FloatRef observed = model.float_var(5, 5);
                IntAux index = model.int_aux(0, 0);
                BoolAux enabled = model.bool_aux(1, 1);
                flatzinc_float_plus(model, ancestral, helper, observed);
                std::vector<Gecode::Model::FloatExpr> mixed{ancestral, helper, kept};
                linear(model, FloatValArgs{1.0, 1.0, 1.0}, mixed, FRT_EQ, FloatVal(8));
                member(model, mixed, helper);
                member(model, std::vector<Gecode::Model::OptionalFloatExpr>{{helper, enabled}}, helper);
                element(model, FloatValArgs{3.0}, index, 0, helper);
                rel(model, ancestral, FRT_EQ, FloatVal(2), eqv(enabled));
                minimize(model, helper);
                branch(model, mixed, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
                Gecode::Model foreign;
                FloatAux outsider = foreign.float_aux(0, 0);
                FloatAux later = source.float_aux(0, 0);
                if (!rejects<ModelInvalidHandle>(model, [&] { rel(model, helper, FRT_EQ, outsider); }) ||
                    !rejects<ModelInvalidHandle>(model, [&] { rel(model, helper, FRT_EQ, later); }))
                    return false;
                CompiledModel compiled = model.compile(level);
                auto root = compiled.root();
                if (!compiled.has_objective() || root->status() == SS_FAILED ||
                    root->values({observed, kept}) != std::vector<FloatVal>({FloatVal(5), FloatVal(3)}))
                    return false;
            }
            return true;
        }
    } float_aux_retention;

    class NativeAffine : public Space {
    public:
        FloatVar x, y;
        NativeAffine(double a, double b, const FloatVal& coefficient, const FloatVal& constant)
            : x(*this, a, a), y(*this, b, b) {
            rel(*this, coefficient * x + y == constant);
        }
        NativeAffine(NativeAffine& other) : Space(other) {
            x.update(*this, other.x);
            y.update(*this, other.y);
        }
        Space*
        copy() override {
            return new NativeAffine(*this);
        }
    };
    class NativeDivision : public Space {
    public:
        FloatVar x, y, z;
        NativeDivision() : x(*this, 1.0, 1.0), y(*this, 0.0, 0.0), z(*this, 1.0, 1.0) {
            div(*this, x, y, z);
        }
        NativeDivision(NativeDivision& other) : Space(other) {
            x.update(*this, other.x);
            y.update(*this, other.y);
            z.update(*this, other.z);
        }
        Space*
        copy() override {
            return new NativeDivision(*this);
        }
    };
    class NativeSquareRoot : public Space {
    public:
        FloatVar x, z;
        NativeSquareRoot() : x(*this, -1.0, -1.0), z(*this, 1.0, 1.0) {
            sqrt(*this, x, z);
        }
        NativeSquareRoot(NativeSquareRoot& other) : Space(other) {
            x.update(*this, other.x);
            z.update(*this, other.z);
        }
        Space*
        copy() override {
            return new NativeSquareRoot(*this);
        }
    };

    /// Linear float expressions, aliases, shared subterms and relation operators agree with native posting
    class FloatExpressionCompositionLinear : public Test::Base {
    public:
        FloatExpressionCompositionLinear() : Test::Base("Model::Posting::Float::ExpressionComposition::Linear") {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced}) {
                for (const FloatVal& coefficient : {FloatVal(0.5), FloatVal(0.5, 0.75)})
                    for (double rhs : {2.75, 3.75}) {
                        Gecode::Model model;
                        auto x = model.float_var(1.5, 1.5), y = model.float_var(2.0, 2.0);
                        rel(model, coefficient * x + y == FloatVal(rhs));
                        NativeAffine native(1.5, 2.0, coefficient, FloatVal(rhs));
                        if ((model.compile(level).root()->status() == SS_FAILED) != (native.status() == SS_FAILED))
                            return false;
                    }
                {
                    Gecode::Model model;
                    auto x = model.float_var(1.5, 1.5), y = model.float_var(2.0, 2.0);
                    const auto revision = Inspector::revision(model);
                    auto alias = expr(model, x);
                    if (alias.id() != x.id() || Inspector::revision(model) != revision || model.operation_count() != 0)
                        return false;
                    auto result = model.keep(expr(model, x + y));
                    rel(model, (x == FloatVal(1.5)) && dom(y, 1.5, 2.5));
                    auto root = model.compile(level).root();
                    if (root->status() == SS_FAILED || root->var(result).val() != FloatVal(3.5))
                        return false;
                }
                {
                    Gecode::Model model;
                    auto x = model.float_var(1.0, 1.0), y = model.float_var(2.0, 2.0);
                    auto incompatible = model.float_var(5.0, 5.0);
                    rel(model, x * y == incompatible);
                    if (model.compile(level).root()->status() != SS_FAILED)
                        return false;
                }
                {
                    Gecode::Model model;
                    auto values = model.float_vars(6, 1.0, 1.0);
                    std::vector<Gecode::Model::FloatExpr> terms(values.begin(), values.end());
                    FloatValArgs weights(6);
                    for (int i = 0; i < 6; ++i)
                        weights[i] = FloatVal(i + 1);
                    auto weighted = sum(weights, terms);
                    // The test copies on purpose.
                    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
                    auto reused = weighted;
                    rel(model, weighted + sum(terms) == FloatVal(27.0));
                    rel(model, reused == FloatVal(21.0));
                    rel(model, sqrt(sqr(values[0])) == FloatVal(1.0));
                    rel(model, nroot(pow(values[1], 3), 3) == FloatVal(1.0));
                    rel(model, min(terms) <= max(terms));
                    if (model.compile(level).root()->status() == SS_FAILED)
                        return false;
                }
                // Shared subterms 32 levels deep compile without exponential blow-up.
                constexpr int depth = 32;
                {
                    Gecode::Model model;
                    auto x = model.float_var(1.0, 1.0);
                    Gecode::Model::FloatExpr shared = x;
                    for (int i = 0; i < depth; ++i)
                        shared = max(shared, shared);
                    rel(model, shared == shared);
                    Gecode::Model::BoolExpr relations = shared == FloatVal(1.0);
                    for (int i = 0; i < depth; ++i)
                        relations = relations && (shared <= FloatVal(1.0));
                    rel(model, relations);
                    (void)expr(model, shared);
                    if (model.compile(level).root()->status() == SS_FAILED)
                        return false;
                }
                {
                    Gecode::Model model;
                    auto x = model.float_var(1.0, 1.0), y = model.float_var(1.0, 1.0);
                    Gecode::Model::FloatExpr shared = x * y;
                    for (int i = 0; i < depth; ++i)
                        shared = shared + shared;
                    rel(model, shared == FloatVal(static_cast<double>(1ULL << depth)));
                    if (model.compile(level).root()->status() == SS_FAILED)
                        return false;
                }
                {
                    Gecode::Model model;
                    auto x = model.float_var(1.0, 1.0), y = model.float_var(2.0, 2.0);
                    rel(model, FloatVal(1.0) == x);
                    rel(model, x != FloatVal(2.0));
                    rel(model, FloatVal(0.0) < x);
                    rel(model, x <= FloatVal(1.0));
                    rel(model, FloatVal(2.0) > x);
                    rel(model, y >= FloatVal(2.0));
                    if (model.compile(level).root()->status() == SS_FAILED)
                        return false;
                }
            }
            return true;
        }
    } float_expression_composition_linear;

    /// Reified float domain and relation expressions
    class FloatExpressionCompositionReification : public Test::Base {
    public:
        FloatExpressionCompositionReification()
            : Test::Base("Model::Posting::Float::ExpressionComposition::Reification") {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced}) {
                {
                    Gecode::Model model;
                    auto x = model.float_var(1.5, 1.5), y = model.float_var(3.0, 3.0);
                    auto truth = model.bool_var(0, 0);
                    rel(model, dom(x, 1.0, 2.0) && (y < FloatVal(2.0)), eqv(truth));
                    if (model.compile(level).root()->status() == SS_FAILED)
                        return false;
                }
                {
                    Gecode::Model model;
                    auto x = model.float_var(1.5, 1.5);
                    auto yes = model.bool_var(1, 1), no = model.bool_var(0, 0);
                    rel(model, dom(x, FloatVal(1.5)), eqv(yes));
                    rel(model, dom(x, 2.0, 3.0), eqv(no));
                    if (model.compile(level).root()->status() == SS_FAILED)
                        return false;
                }
                {
                    Gecode::Model good, bad;
                    rel(good, dom(good.float_var(1.5, 1.5), 1.0, 2.0));
                    rel(bad, dom(bad.float_var(1.5, 1.5), 2.0, 3.0));
                    if (good.compile(level).root()->status() == SS_FAILED ||
                        bad.compile(level).root()->status() != SS_FAILED)
                        return false;
                }
            }
            return true;
        }
    } float_expression_composition_reification;

    /// Nonlinear float expressions agree with native division and square root
    class FloatExpressionCompositionNonlinear : public Test::Base {
    public:
        FloatExpressionCompositionNonlinear() : Test::Base("Model::Posting::Float::ExpressionComposition::Nonlinear") {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced}) {
                {
                    Gecode::Model model;
                    auto x = model.float_var(1.0, 1.0), zero = model.float_var(0.0, 0.0);
                    rel(model, x / zero == FloatVal(1.0));
                    bool native_threw = false, model_threw = false;
                    bool native_failed = false, model_failed = false;
                    try {
                        NativeDivision native;
                        native_failed = native.status() == SS_FAILED;
                    } catch (const std::exception&) {
                        native_threw = true;
                    }
                    try {
                        model_failed = model.compile(level).root()->status() == SS_FAILED;
                    } catch (const std::exception&) {
                        model_threw = true;
                    }
                    if (native_threw != model_threw || native_failed != model_failed || !(model_threw || model_failed))
                        return false;
                }
                {
                    Gecode::Model model;
                    auto x = model.float_var(-1.0, -1.0);
                    rel(model, sqrt(x) == FloatVal(1.0));
                    bool native_threw = false, model_threw = false;
                    bool native_failed = false, model_failed = false;
                    try {
                        NativeSquareRoot native;
                        native_failed = native.status() == SS_FAILED;
                    } catch (const std::exception&) {
                        native_threw = true;
                    }
                    try {
                        model_failed = model.compile(level).root()->status() == SS_FAILED;
                    } catch (const std::exception&) {
                        model_threw = true;
                    }
                    if (native_threw != model_threw || native_failed != model_failed || !(model_threw || model_failed))
                        return false;
                }
#ifdef GECODE_HAS_MPFR
                {
                    Gecode::Model model;
                    auto x = model.float_var(0.0, 0.0), result = model.float_var(1.0, 1.0);
                    rel(model, exp(sin(x)) == result);
                    if (model.compile(level).root()->status() == SS_FAILED)
                        return false;
                }
                {
                    Gecode::Model model;
                    auto zero = model.float_var(0.0, 0.0);
                    auto one = model.float_var(1.0, 1.0);
                    (void)expr(model,
                               exp(log(one)) + asin(zero) + sin(zero) + acos(one) + cos(zero) + atan(zero) + tan(zero));
                    if (model.compile(level).root()->status() == SS_FAILED)
                        return false;
                }
#endif
            }
            return true;
        }
    } float_expression_composition_nonlinear;

    /// Float expressions reject foreign and post-copy handles and leave the copy unchanged
    class FloatExpressionCompositionAncestry : public Test::Base {
    public:
        FloatExpressionCompositionAncestry() : Test::Base("Model::Posting::Float::ExpressionComposition::Ancestry") {}
        bool
        run() override {
            Gecode::Model source;
            auto ancestral = source.float_var(1.0, 1.0);
            Gecode::Model copy(source), foreign;
            auto outsider = foreign.float_var(2.0, 2.0);
            auto later = source.float_var(3.0, 3.0);
            return rejects<ModelInvalidHandle>(copy, [&] { rel(copy, ancestral + outsider == FloatVal(3.0)); }) &&
                   rejects<ModelInvalidHandle>(copy, [&] { rel(copy, ancestral + later == FloatVal(4.0)); }) &&
                   rejects<Float::OutOfLimits>(copy, [&] { rel(copy, nroot(ancestral, 0) == FloatVal(1.0)); }) &&
                   copy.operation_count() == 0;
        }
    } float_expression_composition_ancestry;

    /// Float relations, reification and objectives across levels
    class FloatRelationLinearCore : public Test::Base {
    public:
        FloatRelationLinearCore() : Test::Base("Model::Posting::Float::RelationLinearCore") {}
        bool
        run() override {
            for (auto level : order_levels) {
                Gecode::Model m;
                auto x = m.float_var(0.0, 2.0), y = m.float_var(1.0, 1.0);
                auto yes = m.bool_var(1, 1);
                rel(m, x, FRT_EQ, y, eqv(yes));
                linear(m, FloatValArgs{1.0, 1.0}, {x, y}, FRT_EQ, 2.0);
                minimize(m, x);
                auto c = m.compile(level);
                auto root = c.root();
                if (root->status() == SS_FAILED || !c.has_objective() || c.objective_sense() != Sense::Minimize)
                    return false;
                std::unique_ptr<Space> clone(root->clone());
                if (clone->status() == SS_FAILED)
                    return false;
            }
            Gecode::Model source;
            auto x = source.float_var(1.0, 1.0);
            Gecode::Model copy(source);
            rel(copy, x, FRT_GQ, x);
            if (copy.compile().root()->status() == SS_FAILED)
                return false;
            {
                for (bool value : {false, true}) {
                    Gecode::Model m;
                    auto control = m.bool_var(value, value);
                    auto x = m.float_var(1, 1);
                    rel(m, x, FRT_EQ, FloatVal(2), eqv(control));
                    if ((m.compile().root()->status() != SS_FAILED) != (!value))
                        return false;
                }
                Gecode::Model good;
                auto x = good.float_var(1, 1);
                rel(good, x, FRT_EQ, FloatVal(2), eqv(false));
                if (good.compile().root()->status() == SS_FAILED)
                    return false;
                Gecode::Model bad;
                auto y = bad.float_var(1, 1);
                rel(bad, y, FRT_EQ, FloatVal(1), eqv(false));
                if (bad.compile().root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto dead = m.float_var(0, 1), live = m.float_var(1, 1);
                output(m, live);
                rel(m, live, FRT_EQ, FloatVal(1));
                rel(m, live, FRT_EQ, FloatVal(1));
                auto r = m.compile(ModelCompileLevel::Advanced).root();
                if (r->status() == SS_FAILED || !r->var(live).assigned() || r->var(dead).size() == 0)
                    return false;
            }
            {
                Gecode::Model m;
                auto live = m.float_var(0, 2), dead = m.float_var(0, 2);
                maximize(m, live);
                auto root = m.compile(ModelCompileLevel::Advanced).root();
                if (root->status() == SS_FAILED)
                    return false;
                std::unique_ptr<ModelSpace> clone(root->clone());
                if (clone->status() == SS_FAILED || clone->var(live).size() == 0 || root->var(dead).size() == 0)
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.float_var(0, 2);
                maximize(m, x);
                auto c = m.compile();
                auto incumbent = c.root();
                rel(*incumbent, incumbent->var(x), FRT_EQ, 1.0);
                if (incumbent->status() == SS_FAILED || !incumbent->var(x).assigned())
                    return false;
                auto improved = c.root();
                improved->constrain(*incumbent);
                rel(*improved, improved->var(x), FRT_EQ, 2.0);
                if (improved->status() == SS_FAILED)
                    return false;
                auto rejected = c.root();
                rejected->constrain(*incumbent);
                rel(*rejected, rejected->var(x), FRT_EQ, 1.0);
                if (rejected->status() != SS_FAILED)
                    return false;
            }
            Gecode::Model m;
            minimize(m, m.float_var(1, 1));
            Gecode::Model n;
            minimize(n, n.int_var(0, 0));
            auto z = n.float_var(0, 0);
            return rejects<ModelInvalidArgument>(m, [&] { minimize(m, Gecode::Model::IntExpr(0)); }) &&
                   rejects<ModelInvalidArgument>(n, [&] { maximize(n, z); });
        }
    } float_relation_linear_core;

    /// Native float relations reject interval coefficients and constants
    class FloatIntervalIdentity : public Test::Base {
    public:
        FloatIntervalIdentity() : Test::Base("Model::Posting::Float::IntervalIdentity") {}
        bool
        run() override {
            Gecode::Model m;
            auto x = m.float_var(0.0, 10.0);
            return rejects<ModelInvalidArgument>(m, [&] { rel(m, FloatVal(1.0, 2.0) * x, FRT_EQ, FloatVal(4.0)); }) &&
                   rejects<ModelInvalidArgument>(m, [&] { rel(m, x + FloatVal(-1.0, 1.0), FRT_EQ, FloatVal(4.0)); }) &&
                   m.operation_count() == 0;
        }
    } float_interval_identity;

    /// Float powers and roots at the exponent edges, rejected and throwing arguments
    class FloatArithmeticPowers : public Test::Base {
    public:
        FloatArithmeticPowers() : Test::Base("Model::Posting::Float::Arithmetic::Powers") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto x = m.float_var(2, 2), one = m.float_var(1, 1);
                pow(m, x, 0, one);
                if (m.compile().root()->status() == SS_FAILED)
                    return false;
                Gecode::Model maximum;
                auto a = maximum.float_var(1, 1), b = maximum.float_var(1, 1);
                pow(maximum, a, std::numeric_limits<int>::max(), b);
                if (maximum.compile().root()->status() == SS_FAILED)
                    return false;
                Gecode::Model zero;
                auto c = zero.float_var(0, 0), d = zero.float_var(-1, 1);
                nroot(zero, c, 0, d);
                if (zero.compile().root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.float_var(1, 2), z = m.float_var(1, 4);
                if (!rejects<Float::OutOfLimits>(m, [&] { pow(m, x, -1, z); }) ||
                    !rejects<Float::OutOfLimits>(m, [&] { nroot(m, x, -1, z); }) || m.operation_count() != 0)
                    return false;
            }
            Gecode::Model m;
            auto a = m.float_var(1, 1), zero = m.float_var(0, 0), z = m.float_var(-10, 10);
            div(m, a, zero, z);
            try {
                (void)m.compile().root();
                return false;
            } catch (const std::runtime_error&) {
                // Expected
            }
            return true;
        }
    } float_arithmetic_powers;

    /// Float arithmetic under cse and with foreign handles
    class FloatArithmeticCompilation : public Test::Base {
    public:
        FloatArithmeticCompilation() : Test::Base("Model::Posting::Float::Arithmetic::Compilation") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto dead = m.float_var(0, 1), x = m.float_var(-2, -2), cube = m.float_var(-8, -8);
                pow(m, x, 3, cube);
                pow(m, x, 3, cube);
                output(m, cube);
                auto c = m.compile(ModelCompileLevel::Advanced);
                auto root = c.root();
                if (c.report().common_operations != 1 || root->status() == SS_FAILED || root->var(dead).size() == 0)
                    return false;
            }
            Gecode::Model m, foreign;
            auto a = m.float_var(1, 1), z = m.float_var(2, 2), b = foreign.float_var(1, 1);
            return rejects<ModelInvalidHandle>(m, [&] { flatzinc_float_plus(m, a, b, z); }) && m.operation_count() == 0;
        }
    } float_arithmetic_compilation;

    /// Float element at the index limit
    class FloatArithmeticElement : public Test::Base {
    public:
        FloatArithmeticElement() : Test::Base("Model::Posting::Float::Arithmetic::Element") {}
        bool
        run() override {
            Gecode::Model m;
            auto i = m.int_var(Int::Limits::max, Int::Limits::max);
            auto z = m.float_var(1, 1);
            element(m, FloatValArgs{1.0}, i, Int::Limits::max, z);
            if (m.compile().root()->status() == SS_FAILED)
                return false;
            Gecode::Model bad;
            auto j = bad.int_var(0, 0);
            auto w = bad.float_var(1, 1);
            return rejects<ModelLimitExceeded>(bad,
                                               [&] { element(bad, FloatValArgs{1.0, 2.0}, j, Int::Limits::max, w); }) &&
                   bad.operation_count() == 0;
        }
    } float_arithmetic_element;

    /// Float piecewise and ite: empty, copied and rejected
    class FloatPiecewiseConditional : public Test::Base {
    public:
        FloatPiecewiseConditional() : Test::Base("Model::Posting::Float::PiecewiseConditional") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto y = m.float_var(1, 1);
                ite(m, {}, FloatValArgs(0), y);
                if (m.compile().root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model source;
                auto x = source.float_var(0, 0), y = source.float_var(0, 0);
                piecewise_linear(source, x, y, FloatValArgs{0.0, 1.0}, FloatValArgs{0.0, 1.0});
                Gecode::Model copy(source);
                if (copy.compile().root()->status() == SS_FAILED)
                    return false;
            }
            Gecode::Model m;
            auto x = m.float_var(0, 0), y = m.float_var(0, 0);
            return rejects<Float::ArgumentSizeMismatch>(
                       m, [&] { piecewise_linear(m, x, y, FloatValArgs{0.0, 1.0}, FloatValArgs{0.0}); }) &&
                   rejects<ModelInvalidArgument>(m,
                                                 [&] {
                                                     piecewise_linear_non_continuous(
                                                         m, x, y, FloatValArgs{1.0}, FloatValArgs{0.0},
                                                         FloatValArgs{0.0}, FloatValArgs{1.0});
                                                 }) &&
                   m.operation_count() == 0;
        }
    } float_piecewise_conditional;

    /// Post a continuous function with a rising vertical segment at x = 0
    void
    post_rising_vertical(Gecode::Model& m, FloatRef x, FloatRef y) {
        piecewise_linear(m, x, y, FloatValArgs{0.0, 0.0, 1.0}, FloatValArgs{0.0, 2.0, 2.0});
    }
    /// Post a continuous function that is one falling vertical segment
    void
    post_falling_vertical(Gecode::Model& m, FloatRef x, FloatRef y) {
        piecewise_linear(m, x, y, FloatValArgs{0.0, 0.0}, FloatValArgs{2.0, 0.0});
    }
    /// Post a non-continuous function that is one vertical segment
    void
    post_separate_vertical(Gecode::Model& m, FloatRef x, FloatRef y) {
        piecewise_linear_non_continuous(m, x, y, FloatValArgs{0.0}, FloatValArgs{0.0}, FloatValArgs{0.0},
                                        FloatValArgs{2.0});
    }
    /// Whether \a post over fixed \a x and \a y compiles to a consistent root
    bool
    piecewise_holds(double x, double y, void (*post)(Gecode::Model&, FloatRef, FloatRef)) {
        Gecode::Model m;
        auto vx = m.float_var(x, x), vy = m.float_var(y, y);
        post(m, vx, vy);
        return m.compile().root()->status() != SS_FAILED;
    }

    /// Float piecewise vertical segments: continuous spans, separate pins
    class FloatPiecewiseVertical : public Test::Base {
    public:
        FloatPiecewiseVertical() : Test::Base("Model::Posting::Float::PiecewiseVertical") {}
        bool
        run() override {
            return piecewise_holds(0.0, 1.0, post_rising_vertical) &&
                   !piecewise_holds(0.0, 3.0, post_rising_vertical) &&
                   piecewise_holds(0.0, 1.0, post_falling_vertical) &&
                   !piecewise_holds(0.0, -1.0, post_falling_vertical) &&
                   piecewise_holds(0.0, 0.0, post_separate_vertical) &&
                   !piecewise_holds(0.0, 1.0, post_separate_vertical);
        }
    } float_piecewise_vertical;

    /// Post a one-neuron linear network from \a x to \a y with first-edge \a first
    void
    post_single_neuron(Gecode::Model& m, FloatRef x, FloatRef y, const IntArgs& first,
                       ModelNeuronType type = ModelNeuronType::Linear) {
        neural_net(m, {x}, IntArgs{0}, {y}, IntArgs{1}, FloatValArgs{0.0, 0.0}, FloatValArgs{1.0}, IntArgs{0}, first,
                   type);
    }

    /// Float neural networks: cse independence, size and rejections
    class FloatNeural : public Test::Base {
    public:
        FloatNeural() : Test::Base("Model::Posting::Float::Neural") {}
        bool
        run() override {
#ifndef GECODE_HAS_MPFR
            {
                Gecode::Model m;
                auto x = m.float_var(0, 0), y = m.float_var(0, 1);
                if (!rejects<ModelInvalidArgument>(
                        m, [&] { post_single_neuron(m, x, y, IntArgs{0, 0}, ModelNeuronType::Softplus); }) ||
                    m.operation_count() != 0)
                    return false;
            }
#endif
            {
                Gecode::Model source;
                auto x = source.float_var(1, 1), y = source.float_var(1, 1);
                post_single_neuron(source, x, y, IntArgs{0, 0});
                post_single_neuron(source, x, y, IntArgs{0, 0});
                if (!legalizes_independently_of_cse(Gecode::Model(source)))
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.float_var(Float::Limits::min, Float::Limits::max);
                auto y = m.float_var(0, 1);
                if (!rejects<ModelInvalidArgument>(m, [&] { post_single_neuron(m, x, y, IntArgs{0, 0}); }) ||
                    !rejects<ModelOutOfRange>(m,
                                              [&] {
                                                  neural_net(m, {y}, IntArgs{0}, {y}, IntArgs{1},
                                                             FloatValArgs{0.0, 0.0}, FloatValArgs{1.0}, IntArgs{2},
                                                             IntArgs{0, 0}, ModelNeuronType::Linear);
                                              }) ||
                    !rejects<Float::ArgumentSizeMismatch>(m,
                                                          [&] {
                                                              neural_net(m, {y}, IntArgs{0}, {y}, IntArgs(),
                                                                         FloatValArgs{0.0, 0.0}, FloatValArgs{1.0},
                                                                         IntArgs{0}, IntArgs{0, 0},
                                                                         ModelNeuronType::Linear);
                                                          }) ||
                    !rejects<ModelInvalidArgument>(
                        m, [&] { post_single_neuron(m, y, y, IntArgs{0, 0}, static_cast<ModelNeuronType>(99)); }) ||
                    m.operation_count() != 0)
                    return false;
            }
            const int n = 4096;
            Gecode::Model m;
            auto input = m.float_var(1, 1);
            auto output = m.float_var(1, 1);
            IntArgs parents(n - 1), first(n);
            FloatValArgs bias(n), weights(n - 1);
            for (int i = 0; i < n; i++) {
                bias[i] = 0;
                first[i] = i ? i - 1 : 0;
            }
            for (int i = 0; i < n - 2; i++) {
                parents[i] = i + 2;
                weights[i] = 1;
            }
            parents[n - 2] = 0;
            weights[n - 2] = 1;
            neural_net(m, {input}, IntArgs{0}, {output}, IntArgs{1}, bias, weights, parents, first,
                       ModelNeuronType::Linear);
            return m.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED;
        }
    } float_neural;
#ifdef GECODE_HAS_MPFR

    /// MPFR float functions across copies and with foreign handles
    class FloatMpfr : public Test::Base {
    public:
        FloatMpfr() : Test::Base("Model::Posting::Float::MPFR") {}
        bool
        run() override {
            Gecode::Model source;
            auto x = source.float_var(0, 0), z = source.float_var(1, 1);
            Gecode::Model copy(source);
            exp(copy, x, z);
            if (copy.compile().root()->status() == SS_FAILED)
                return false;
            Gecode::Model foreign;
            auto other = foreign.float_var(0, 0);
            return rejects<ModelInvalidHandle>(source, [&] { exp(source, other, z); }) && source.operation_count() == 0;
        }
    } float_mpfr;
#endif

    /// Float lex on empty and unequal-length arrays, and sorted on aliased arrays
    class FloatOrderLex : public Test::Base {
    public:
        FloatOrderLex() : Test::Base("Model::Posting::Float::OrderSort::Lex") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto one = m.float_var(1, 1), two = m.float_var(2, 2);
                rel(m, std::vector<FloatRef>{}, FRT_LT, {one});
                rel(m, {one}, FRT_LT, {one, two});
                rel(m, std::vector<FloatRef>{}, FRT_LQ, std::vector<FloatRef>{});
                if (m.compile().root()->status() == SS_FAILED)
                    return false;
                Gecode::Model bad;
                auto x = bad.float_var(1, 1);
                rel(bad, Gecode::Model::FloatExprArgs{x}, FRT_LT, Gecode::Model::FloatExprArgs());
                if (bad.compile().root()->status() != SS_FAILED)
                    return false;
            }
            Gecode::Model m;
            auto a = m.float_var(2, 2), b = m.float_var(1, 1);
            Gecode::sorted(m, {a, b}, {b, a});
            return m.compile().root()->status() != SS_FAILED;
        }
    } float_order_lex;

    /// Float extrema reject missing handles, size mismatches and offset overflow
    class FloatOrderExtrema : public Test::Base {
    public:
        FloatOrderExtrema() : Test::Base("Model::Posting::Float::OrderSort::Extrema") {}
        bool
        run() override {
            Gecode::Model m;
            auto x = m.float_var(1, 1);
            auto present = m.bool_var(1, 1);
            auto q = m.int_var(0, 0);
            return rejects<ModelInvalidHandle>(m,
                                               [&] {
                                                   argmin(m,
                                                          std::vector<Gecode::Model::OptionalFloatExpr>{{x, present}},
                                                          0, Gecode::Model::OptionalIntExpr{q, BoolRef()});
                                               }) &&
                   rejects<Float::ArgumentSizeMismatch>(m, [&] { arg_sort(m, {x}, {}); }) &&
                   rejects<ModelLimitExceeded>(m, [&] { argmin(m, {x, x}, Int::Limits::max, q); }) &&
                   m.operation_count() == 0;
        }
    } float_order_extrema;

    /// Float order chains of 1024 variables post as one operation
    class FloatOrderCompilation : public Test::Base {
    public:
        FloatOrderCompilation() : Test::Base("Model::Posting::Float::OrderSort::Compilation") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto x = m.float_vars(1024, 0, 1);
                std::vector<FloatRef> values(x.begin(), x.end());
                rel(m, values, FRT_LQ);
                if (m.compile(ModelCompileLevel::Direct).operation_count() != 1)
                    return false;
            }
            Gecode::Model m;
            auto x = m.float_vars(1024, 0, 1);
            auto yes = m.bool_var(1, 1);
            std::vector<Gecode::Model::OptionalFloatExpr> values;
            values.reserve(x.size());
            for (auto xi : x)
                values.push_back({xi, yes});
            rel(m, values, FRT_LQ);
            auto c = m.compile(ModelCompileLevel::Direct);
            return c.operation_count() == 1 && c.root()->status() != SS_FAILED;
        }
    } float_order_compilation;

}} // namespace Test::Model

#endif

// STATISTICS: test-model
