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
 * Expression legalization tests: Boolean, affine and composite
 * expressions, deep chains, and bounds parity with the native posting.
 */

#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/records/linear.hh>
#include <gecode/model/passes.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <cstdint>
#include <cstdlib>
#include <limits>
#include <map>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::Compiled;
    using ModelSupport::Inspector;

    class NativeBooleanExpression : public Space {
    public:
        NativeBooleanExpression(int a_value, int b_value, int x_value) {
            BoolVar a(*this, a_value, a_value), b(*this, b_value, b_value);
            IntVar x(*this, x_value, x_value);
            BoolVar equal(*this, 0, 1), member(*this, 0, 1), xor_value(*this, 0, 1);
            BoolVar both(*this, 0, 1), not_both(*this, 0, 1), result(*this, 0, 1);
            rel(*this, a, IRT_EQ, b, Reify(equal, RM_EQV));
            dom(*this, x, IntSet(1, 1), Reify(member, RM_EQV));
            rel(*this, equal, BOT_XOR, member, xor_value);
            rel(*this, a, BOT_AND, b, both);
            rel(*this, both, IRT_NQ, not_both);
            rel(*this, xor_value, BOT_OR, not_both, result);
            rel(*this, result, IRT_EQ, 1);
        }
        /// Constructor for cloning \a other
        // NOLINTNEXTLINE(modernize-use-equals-default)
        NativeBooleanExpression(NativeBooleanExpression& other) : Space(other) {}
        Space*
        copy() override {
            return new NativeBooleanExpression(*this);
        }
    };

    /// Return levels with \a two and \a many for linear relations and
    /// IPL_DEF otherwise
    ModelExprPropLevels
    linear_levels(IntPropLevel two, IntPropLevel many) {
        ModelExprPropLevels levels;
        levels.linear2 = two;
        levels.linear = many;
        return levels;
    }

    /// Return the propagation levels of the reified integer linears that a
    /// compile of \a model at \a level has before lowering preparation
    std::vector<IntPropLevel>
    reified_linear_levels(const Gecode::Model& model, ModelCompileLevel level) {
        ModelCompileOptions options;
        options.level = level;
        std::vector<IntPropLevel> levels;
        (void)ModelSupport::compile_observed(model, options, [&](ModelPassContext& context) {
            for (const auto& reified : ModelReifiedLinear::records(context))
                levels.push_back(ModelReifiedLinear::linear(context, reified.index).ipl());
        });
        return levels;
    }

    class BooleanExpressions : public Test::Base {
    public:
        BooleanExpressions() : Test::Base("Model::Compile::Legalize::Expression::Boolean") {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                for (int a = 0; a <= 1; ++a)
                    for (int b = 0; b <= 1; ++b)
                        for (int x = 0; x <= 1; ++x) {
                            const bool predicate = ((a == b) != (x == 1)) || !(a && b);
                            for (int control = 0; control <= 1; ++control)
                                for (auto mode : {RM_EQV, RM_IMP, RM_RIMP}) {
                                    Gecode::Model model;
                                    auto left = model.bool_var(a, a);
                                    auto right = model.bool_aux(b, b);
                                    auto integer = model.int_var(x, x);
                                    auto reifier = model.bool_var(control, control);
                                    auto relation = integer == 1;
                                    Gecode::Model::BoolExpr shared = (left == right) ^ relation;
                                    Gecode::Model::BoolExpr expression = shared || !(left && right);
                                    auto auxiliary = expr(model, dom(integer, 1) == relation);
                                    rel(model, auxiliary, IRT_EQ, 1);
                                    const Gecode::Model::Reify q = mode == RM_EQV   ? eqv(reifier)
                                                                   : mode == RM_IMP ? imp(reifier)
                                                                                    : rimp(reifier);
                                    rel(model, expression, q);
                                    const bool expected = mode == RM_EQV   ? predicate == static_cast<bool>(control)
                                                          : mode == RM_IMP ? !control || predicate
                                                                           : !predicate || control;
                                    if ((model.compile(level).root()->status() != SS_FAILED) != expected)
                                        return false;
                                    Gecode::Model literal_model;
                                    auto literal_a = literal_model.bool_var(a, a);
                                    auto literal_b = literal_model.bool_var(b, b);
                                    auto literal_x = literal_model.int_var(x, x);
                                    const Gecode::Model::Reify literal_q = mode == RM_EQV   ? eqv(control != 0)
                                                                           : mode == RM_IMP ? imp(control != 0)
                                                                                            : rimp(control != 0);
                                    rel(literal_model,
                                        ((literal_a == literal_b) ^ dom(literal_x, 1)) || !(literal_a && literal_b),
                                        literal_q);
                                    if ((literal_model.compile(level).root()->status() != SS_FAILED) != expected)
                                        return false;
                                }
                            Gecode::Model direct;
                            auto left = direct.bool_var(a, a);
                            auto right = direct.bool_aux(b, b);
                            auto integer = direct.int_var(x, x);
                            rel(direct, ((left == right) ^ dom(integer, 1)) || !(left && right));
                            NativeBooleanExpression native(a, b, x);
                            const bool native_accepts = native.status() != SS_FAILED;
                            if (native_accepts != predicate ||
                                (direct.compile(level).root()->status() != SS_FAILED) != native_accepts)
                                return false;
                        }
                for (int left_value = 0; left_value <= 1; ++left_value)
                    for (int right_value = 0; right_value <= 1; ++right_value)
                        for (int operation = 0; operation < 8; ++operation) {
                            Gecode::Model model;
                            Gecode::Model::BoolExpr left = model.bool_var(left_value, left_value);
                            Gecode::Model::BoolExpr right = model.bool_aux(right_value, right_value);
                            Gecode::Model::BoolExpr expression;
                            bool expected = false;
                            switch (operation) {
                            case 0:
                                expression = !left;
                                expected = !left_value;
                                break;
                            case 1:
                                expression = left && right;
                                expected = left_value && right_value;
                                break;
                            case 2:
                                expression = left || right;
                                expected = left_value || right_value;
                                break;
                            case 3:
                                expression = left ^ right;
                                expected = left_value != right_value;
                                break;
                            case 4:
                                expression = left == right;
                                expected = left_value == right_value;
                                break;
                            case 5:
                                expression = left != right;
                                expected = left_value != right_value;
                                break;
                            case 6:
                                expression = left >> right;
                                expected = !left_value || right_value;
                                break;
                            case 7:
                                expression = left << right;
                                expected = !right_value || left_value;
                                break;
                            }
                            rel(model, expression);
                            if ((model.compile(level).root()->status() != SS_FAILED) != expected)
                                return false;
                        }
                Gecode::Model enumerated;
                auto a = enumerated.bool_var(), b = enumerated.bool_var();
                auto x = enumerated.int_var(0, 1);
                Gecode::Model::BoolExpr shared = (a == b) ^ dom(x, 1);
                rel(enumerated, shared && (shared || !b));
                branch(enumerated, std::vector<BoolRef>{a, b}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                branch(enumerated, std::vector<IntRef>{x}, INT_VAR_NONE(), INT_VAL_MIN());
                auto root = enumerated.compile(level).root();
                DFS<ModelSpace> search(root.get());
                std::set<std::tuple<int, int, int>> solutions;
                std::size_t count = 0;
                for (;;) {
                    std::unique_ptr<ModelSpace> solution(search.next());
                    if (!solution)
                        break;
                    ++count;
                    solutions.emplace(solution->var(a).val(), solution->var(b).val(), solution->var(x).val());
                }
                if (count != solutions.size() || count != 4)
                    return false;
            }
            Gecode::Model leveled;
            auto x = leveled.int_vars(3, 1, 1);
            const ModelExprPropLevels levels = linear_levels(IPL_VAL, IPL_DOM);
            auto predicate = expr(leveled, Gecode::Model::BoolExpr(x[0] + x[1] + x[2] == 3), levels);
            rel(leveled, predicate, IRT_EQ, 1);
            auto compiled = leveled.compile(ModelCompileLevel::Direct);
            const auto reified = reified_linear_levels(leveled, ModelCompileLevel::Direct);
            return check(std::ranges::count(reified, IPL_DOM) > 0, "the reified linear has the reification level") &&
                   check(std::ranges::count(reified, IPL_VAL) == 0, "no reified linear has the expression level") &&
                   check(compiled.root()->status() != SS_FAILED, "the leveled model is satisfiable");
        }
    } boolean_expressions;

    class UniformExpressionLevel : public Test::Base {
    public:
        UniformExpressionLevel() : Test::Base("Model::Compile::Legalize::Expression::UniformLevel") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(3, 0, 2);
            IntRef index = model.int_var(0, 2);
            IntRef y = model.int_var(0, 2);
            rel(model, Gecode::Model::BoolExpr(element(Gecode::Model::IntExprArgs(x), index) == y), IPL_DOM);
            CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            const auto records = Compiled::Element::records(compiled);
            return check(!records.empty(), "the element is a record") &&
                   check(std::ranges::all_of(records, [](const auto& r) { return r.ipl() == IPL_DOM; }),
                         "one level applies to the element");
        }
    } uniform_expression_level;

    class BooleanExpressionBoundary : public Test::Base {
    public:
        BooleanExpressionBoundary() : Test::Base("Model::Compile::Legalize::Expression::BooleanBoundary") {}
        bool
        run() override {
            Gecode::Model source;
            auto flag = source.bool_var();
            auto integer = source.int_var(0, 1);
            auto accepted = (flag == 1) && dom(integer, 1);
            Gecode::Model child(source);
            Gecode::Model grandchild(child);
            auto alias = expr(grandchild, flag);
            if (alias.id() != flag.id())
                return false;
            rel(grandchild, accepted || !flag);
            auto materialized = expr(child, accepted);
            rel(child, materialized, IRT_EQ, 1);
            if (child.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED ||
                grandchild.compile(ModelCompileLevel::Basic).root()->status() == SS_FAILED)
                return false;
            auto late = source.bool_var();
            Gecode::Model foreign;
            auto unrelated = foreign.bool_var();
            const auto revision = Inspector::revision(child);
            const auto operations = child.operation_count();
            const auto variables = child.bool_var_count();
            auto rejected = [&](Gecode::Model::BoolExpr value) {
                try {
                    rel(child, std::move(value));
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                return Inspector::revision(child) == revision && child.operation_count() == operations &&
                       child.bool_var_count() == variables;
            };
            if (!rejected(late && flag) || !rejected(unrelated || flag) || !rejected(!Gecode::Model::BoolExpr()) ||
                !rejected(Gecode::Model::BoolExpr() ^ flag) || !rejected(Gecode::Model::BoolExpr() == flag) ||
                !rejected(Gecode::Model::BoolExpr() >> flag))
                return false;
            Gecode::Model::BoolExpr empty;
            if ((empty && flag).id() != flag.id() || (flag && empty).id() != flag.id() ||
                (empty || flag).id() != flag.id() || (flag || empty).id() != flag.id())
                return false;
            try {
                (void)expr(child, empty);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                (void)as_int(accepted);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            try {
                (void)eqv(accepted);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            // Identity-only errors distinguish composition from uninitialized handles.
            auto diagnostic = [](auto call, const char* context, const char* reason, bool materialize) {
                auto matches = [&](const std::exception& error) {
                    const std::string message = error.what();
                    const bool found = message.contains(context) && message.contains(reason) &&
                                       (message.contains("expr(model,")) == materialize;
                    if (!found)
                        olog << context << ": " << message << '\n';
                    return found;
                };
                try {
                    call();
                    olog << context << ": no rejection\n";
                    return false;
                } catch (const ModelInvalidHandle& error) {
                    return matches(error);
                } catch (const ModelInvalidArgument& error) {
                    return matches(error);
                }
            };
            if (!diagnostic([&] { rel(child, accepted, IRT_EQ, 1); }, "rel(Model,bool): left", "compound", true) ||
                !diagnostic([&] { rel(child, Gecode::Model::BoolExpr(), IRT_EQ, 1); }, "rel(Model,bool): left",
                            "invalid", false) ||
                !diagnostic([&] { rel(child, unrelated, IRT_EQ, 1); }, "rel(Model", "belongs to another model",
                            false) ||
                !diagnostic([&] { (void)eqv(accepted); }, "eqv: control", "compound", false) ||
                !diagnostic([&] { (void)imp(accepted); }, "imp: control", "compound", false) ||
                !diagnostic([&] { (void)rimp(accepted); }, "rimp: control", "compound", false) ||
                !diagnostic([&] { (void)as_int(accepted); }, "as_int: operand", "compound", false))
                return false;
            if (!diagnostic([&] { element(child, IntArgs({0, 1}), integer + 1, 0, integer); }, "element(Model): index",
                            "identity", true) ||
                !diagnostic([&] { element(child, IntArgs({0, 1}), Gecode::Model::IntExpr(IntRef()), 0, integer); },
                            "element(Model): index", "invalid", false))
                return false;
#ifdef GECODE_HAS_SET_VARS
            Gecode::Model set_model;
            auto set = set_model.set_var(IntSet(), IntSet(0, 1));
            auto result = set_model.int_var(0, 2);
            if (!diagnostic([&] { cardinality(set_model, set | set, result); }, "cardinality(Model): set", "identity",
                            true) ||
                !diagnostic([&] { cardinality(set_model, set, result + 1); }, "cardinality(Model): result", "identity",
                            true) ||
                !diagnostic([&] { cardinality(set_model, Gecode::Model::SetExpr(), result); },
                            "cardinality(Model): set", "invalid", false))
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            Gecode::Model float_model;
            auto floating = float_model.float_var(0.0, 1.0);
            if (!diagnostic([&] { mult(float_model, floating + floating, floating, floating); },
                            "mult(Model,float): first operand", "identity", true) ||
                !diagnostic([&] { mult(float_model, Gecode::FloatRef(), floating, floating); },
                            "mult(Model,float): first operand", "invalid", false))
                return false;
#endif
            return Inspector::revision(child) == revision && child.operation_count() == operations &&
                   child.bool_var_count() == variables;
        }
    } boolean_expression_boundary;

    /*
     * Boolean connective shapes, each posted the same way with MiniModel
     * (Space, IntVarArray, BoolVarArray, IntPropLevels) and with Model
     * (Model, IntRefArray, BoolRefArray, ModelExprPropLevels).
     */

    template <class Home, class Ints, class Bools, class Levels>
    void
    post_and_chain(Home& home, const Ints& x, const Bools& b, const Levels& levels) {
        rel(home, (x[0] != x[1]) && (x[1] != x[2]) && b[0] && (x[2] + x[3] >= 3), levels);
    }

    template <class Home, class Ints, class Bools, class Levels>
    void
    post_or_chain(Home& home, const Ints& x, const Bools& b, const Levels& levels) {
        rel(home, (x[0] == x[1]) || (x[1] < x[2]) || b[0] || (x[3] == 2), levels);
    }

    template <class Home, class Ints, class Bools, class Levels>
    void
    post_mixed_nesting(Home& home, const Ints& x, const Bools& b, const Levels& levels) {
        rel(home, ((x[0] == x[1]) && !(x[3] == 2)) || !b[1] || (b[2] && (b[3] || (x[2] != 1) || !(x[0] < x[2]))),
            levels);
    }

    template <class Home, class Ints, class Bools, class Levels>
    void
    post_negated_variable_nesting(Home& home, const Ints& x, const Bools& b, const Levels& levels) {
        rel(home, ((x[0] == x[1]) && !b[1]) || (b[2] && (b[3] || (x[2] != 1) || !b[0])), levels);
    }

    template <class Home, class Ints, class Bools, class Levels>
    void
    post_guarded_equality(Home& home, const Ints& x, const Bools&, const Levels& levels) {
        rel(home, ((x[0] != 1) && (x[1] != 1)) >> (x[2] == x[3]), levels);
    }

    template <class Home, class Ints, class Bools, class Levels>
    void
    post_long_guard(Home& home, const Ints& x, const Bools& b, const Levels& levels) {
        rel(home, ((x[0] != 1) && (x[1] != 1) && b[0] && (x[4] != 0)) >> (x[2] == x[3]), levels);
    }

    template <class Home, class Ints, class Bools, class Levels>
    void
    post_reified_chain(Home& home, const Ints& x, const Bools& b, const Levels& levels) {
        rel(home, b[0] == ((x[0] == x[1]) && (x[1] == x[2]) && b[1]), levels);
        rel(home, b[2] != ((x[0] == 1) || (x[1] == 2) || (x[3] == 3)), levels);
    }

    template <class Home, class Ints, class Bools, class Levels>
    void
    post_materialized_chain(Home& home, const Ints& x, const Bools&, const Levels& levels) {
        auto matches = (x[0] == 0) && (x[1] == 1);
        for (int i = 2; i < 4; i++)
            matches = matches && (x[i] == i);
        auto solved = expr(home, matches, levels);
        rel(home, (x[5] == 3) >> solved, levels);
        rel(home, solved >> (x[4] <= 2), levels);
    }

    /// The variables that the connective shapes post on, natively.
    class NativeConnective : public Space {
    public:
        IntVarArray x;
        BoolVarArray b;
        NativeConnective() : x(*this, 6, 0, 3), b(*this, 4, 0, 1) {}
        NativeConnective(NativeConnective& other) : Space(other) {
            x.update(*this, other.x);
            b.update(*this, other.b);
        }
        Space*
        copy() override {
            return new NativeConnective(*this);
        }
    };

    /**
     * A connective shape with its MiniModel and Model posting, and how many
     * more propagators than MiniModel Model may post for it. Model has no
     * clause with a Boolean result, so a reified connective that mixes a
     * negated Boolean variable with several other literals needs one more.
     */
    struct ConnectiveShape {
        const char* name;
        void (*native)(Space&, const IntVarArray&, const BoolVarArray&, const IntPropLevels&);
        void (*model)(Gecode::Model&, const IntRefArray&, const BoolRefArray&, const ModelExprPropLevels&);
        unsigned int extra_propagators;
    };

    /// Variables fixed before propagation, as (index, value) pairs.
    struct ConnectiveFixings {
        std::vector<std::pair<int, int>> integers, booleans;
    };

    /// Fix \a fixings of \a x and \a b in \a home.
    template <class Ints, class Bools>
    void
    fix(Space& home, const Ints& x, const Bools& b, const ConnectiveFixings& fixings) {
        for (auto [index, value] : fixings.integers)
            rel(home, x[index], IRT_EQ, value);
        for (auto [index, value] : fixings.booleans)
            rel(home, b[index], IRT_EQ, value);
    }

    /// Whether \a x and \a y have the same domain.
    bool
    same_domain(IntVar x, IntVar y) {
        if (x.size() != y.size())
            return false;
        for (IntVarValues i(x), j(y); i(); ++i, ++j)
            if (i.val() != j.val())
                return false;
        return true;
    }
    bool
    same_domain(BoolVar x, BoolVar y) {
        return x.min() == y.min() && x.max() == y.max();
    }

    class ConnectiveNativeParity : public Test::Base {
    public:
        ConnectiveNativeParity() : Test::Base("Model::Compile::Legalize::Expression::ConnectiveNativeParity") {}
        /// Compare the propagators and the propagated domains of \a shape after \a fixings.
        static bool
        same_propagation(const ConnectiveShape& shape, ModelCompileLevel level, IntPropLevel ipl,
                         const ConnectiveFixings& fixings) {
            NativeConnective native;
            shape.native(native, native.x, native.b, IntPropLevels(ipl));
            fix(native, native.x, native.b, fixings);
            Gecode::Model model;
            const IntRefArray x = model.int_vars(6, 0, 3);
            const BoolRefArray b = model.bool_vars(4, 0, 1);
            shape.model(model, x, b, ModelExprPropLevels(ipl));
            auto root = model.compile(level).root();
            IntVarArgs integers(x.size());
            BoolVarArgs booleans(b.size());
            for (int i = 0; i < integers.size(); i++)
                integers[i] = root->var(x[i]);
            for (int i = 0; i < booleans.size(); i++)
                booleans[i] = root->var(b[i]);
            fix(*root, integers, booleans, fixings);
            const SpaceStatus status = native.status();
            if (!check(root->status() == status, "the status matches MiniModel"))
                return false;
            if (status == SS_FAILED)
                return true;
            if (!check(PropagatorGroup::all.size(*root) <= PropagatorGroup::all.size(native) + shape.extra_propagators,
                       "Model posts no more propagators than MiniModel"))
                return false;
            for (int i = 0; i < integers.size(); i++)
                if (!check(same_domain(integers[i], native.x[i]), "integer domains match MiniModel"))
                    return false;
            for (int i = 0; i < booleans.size(); i++)
                if (!check(same_domain(booleans[i], native.b[i]), "Boolean domains match MiniModel"))
                    return false;
            return true;
        }
        bool
        run() override {
            const ConnectiveShape shapes[] = {
                {"and chain", post_and_chain, post_and_chain, 0},
                {"or chain", post_or_chain, post_or_chain, 0},
                {"mixed nesting", post_mixed_nesting, post_mixed_nesting, 0},
                {"negated variable nesting", post_negated_variable_nesting, post_negated_variable_nesting, 1},
                {"guarded equality", post_guarded_equality, post_guarded_equality, 0},
                {"long guard", post_long_guard, post_long_guard, 0},
                {"reified chain", post_reified_chain, post_reified_chain, 0},
                {"materialized chain", post_materialized_chain, post_materialized_chain, 0},
            };
            const std::vector<ConnectiveFixings> scenarios = {
                {},
                {{{0, 1}}, {}},
                {{{0, 0}, {1, 0}}, {}},
                {{{2, 0}, {3, 1}}, {{0, 1}}},
                {{{5, 3}}, {{0, 0}, {1, 1}}},
                {{{0, 0}, {1, 1}, {2, 2}, {3, 3}}, {{2, 1}}},
            };
            for (const ConnectiveShape& shape : shapes)
                for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic})
                    for (IntPropLevel ipl : {IPL_DEF, IPL_VAL, IPL_BND, IPL_DOM})
                        for (const ConnectiveFixings& fixings : scenarios)
                            if (!check(same_propagation(shape, level, ipl, fixings), shape.name))
                                return false;
            return true;
        }
    } connective_native_parity;

    /*
     * Shapes that MiniModel posts as one native propagator, each posted the
     * same way with MiniModel and with Model, on three integers in 0..3,
     * three Booleans, and two sets in 0..2.
     */

    IntPropLevel
    linear_level(const IntPropLevels& levels) {
        return levels.linear();
    }
    IntPropLevel
    linear_level(const ModelExprPropLevels& levels) {
        return levels.linear;
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_bool_sum(Home& home, const Ints& x, const Bools& b, const Sets&, const Levels& levels) {
        rel(home, x[0] == sum(b), levels);
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_weighted_bool_sum(Home& home, const Ints& x, const Bools& b, const Sets&, const Levels& levels) {
        rel(home, sum(IntArgs({1, 2, 1}), b) <= x[1], levels);
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_bool_linear(Home& home, const Ints& x, const Bools& b, const Sets&, const Levels& levels) {
        linear(home, b, IRT_GQ, x[2], linear_level(levels));
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_equivalent_relation(Home& home, const Ints& x, const Bools& b, const Sets&, const Levels& levels) {
        rel(home, b[0] == (x[0] < x[1]), levels);
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_nonequivalent_linear(Home& home, const Ints& x, const Bools& b, const Sets&, const Levels& levels) {
        rel(home, (x[0] + x[2] <= 2) != b[1], levels);
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_negated_equivalence(Home& home, const Ints& x, const Bools& b, const Sets&, const Levels& levels) {
        rel(home, !b[2] == (x[1] == x[2]), levels);
    }

#ifdef GECODE_HAS_SET_VARS
    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_singleton_subset(Home& home, const Ints& x, const Bools&, const Sets& s, const Levels& levels) {
        rel(home, singleton(x[0]) <= s[0], levels);
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_singleton_superset(Home& home, const Ints& x, const Bools&, const Sets& s, const Levels& levels) {
        rel(home, s[0] >= singleton(x[1]), levels);
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_singleton_disjoint(Home& home, const Ints& x, const Bools&, const Sets& s, const Levels& levels) {
        rel(home, singleton(x[0]) || s[1], levels);
    }

    /*
     * Model posts b == e as e reified by b. b >> e posts a clause in both
     * MiniModel and Model, so the half-reified shape gives its control.
     */

    void
    post_reified_singleton(Space& home, const IntVarArray& x, const BoolVarArray& b, const SetVarArray& s,
                           const IntPropLevels&) {
        rel(home, x[0], SRT_SUB, s[0], eqv(b[0]));
        rel(home, x[1], SRT_DISJOINT, s[1], imp(b[1]));
    }
    void
    post_reified_singleton(Gecode::Model& home, const IntRefArray& x, const BoolRefArray& b, const SetRefArray& s,
                           const ModelExprPropLevels& levels) {
        rel(home, b[0] == (singleton(x[0]) <= s[0]), levels);
        rel(home, Gecode::Model::SetExpr(s[1]) || singleton(x[1]), imp(b[1]), levels);
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_equivalent_set_relation(Home& home, const Ints&, const Bools& b, const Sets& s, const Levels& levels) {
        rel(home, b[2] == (s[0] <= s[1]), levels);
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_intersection_cardinality(Home& home, const Ints&, const Bools&, const Sets& s, const Levels& levels) {
        rel(home, cardinality(s[0] & s[1]) <= 1, levels);
    }

    template <class Home, class Ints, class Bools, class Sets, class Levels>
    void
    post_union_cardinality(Home& home, const Ints&, const Bools&, const Sets& s, const Levels& levels) {
        rel(home, 1 < cardinality(s[0] | s[1]), levels);
    }

    using NativeSets = SetVarArray;
    using ModelSets = SetRefArray;
    using ShapeSetArgs = SetVarArgs;
#else
    using NativeSets = int;
    using ModelSets = int;
    using ShapeSetArgs = int;
#endif

    /*
     * A half-reified equivalence keeps its mode: b[1] implies, or is implied
     * by, b[0] == (x[0] < x[1]). MiniModel has no reified Boolean
     * expression, so it posts the implication.
     */

    void
    post_implied_equivalence(Space& home, const IntVarArray& x, const BoolVarArray& b, const NativeSets&,
                             const IntPropLevels& levels) {
        rel(home, b[1] >> (b[0] == (x[0] < x[1])), levels);
    }
    void
    post_implied_equivalence(Gecode::Model& home, const IntRefArray& x, const BoolRefArray& b, const ModelSets&,
                             const ModelExprPropLevels& levels) {
        rel(home, b[0] == (x[0] < x[1]), imp(b[1]), levels);
    }

    void
    post_implying_equivalence(Space& home, const IntVarArray& x, const BoolVarArray& b, const NativeSets&,
                              const IntPropLevels& levels) {
        rel(home, b[1] << (b[0] == (x[0] < x[1])), levels);
    }
    void
    post_implying_equivalence(Gecode::Model& home, const IntRefArray& x, const BoolRefArray& b, const ModelSets&,
                              const ModelExprPropLevels& levels) {
        rel(home, b[0] == (x[0] < x[1]), rimp(b[1]), levels);
    }

    /// The variables that the native shapes post on, natively.
    class NativeShapeSpace : public Space {
    public:
        IntVarArray x;
        BoolVarArray b;
        NativeSets s;
#ifdef GECODE_HAS_SET_VARS
        NativeShapeSpace() : x(*this, 3, 0, 3), b(*this, 3, 0, 1), s(*this, 2, IntSet::empty, IntSet(0, 2)) {}
#else
        NativeShapeSpace() : x(*this, 3, 0, 3), b(*this, 3, 0, 1), s(0) {}
#endif
        NativeShapeSpace(NativeShapeSpace& other) : Space(other), s(other.s) {
            x.update(*this, other.x);
            b.update(*this, other.b);
#ifdef GECODE_HAS_SET_VARS
            s.update(*this, other.s);
#endif
        }
        Space*
        copy() override {
            return new NativeShapeSpace(*this);
        }
    };

    /// How the propagators that Model posts for a shape compare with MiniModel's.
    enum class ShapeCount { AtMost, Same };

    /// A shape with its MiniModel and Model posting.
    struct NativeShape {
        const char* name;
        void (*native)(Space&, const IntVarArray&, const BoolVarArray&, const NativeSets&, const IntPropLevels&);
        void (*model)(Gecode::Model&, const IntRefArray&, const BoolRefArray&, const ModelSets&,
                      const ModelExprPropLevels&);
        ShapeCount count = ShapeCount::AtMost;
    };

    /// The values of a solution, with each set as a bit mask.
    using ShapeSolution = std::vector<int>;

    /// Append the values of \a x, \a b, and \a s to \a solution.
    void
    append_values(ShapeSolution& solution, const IntVarArgs& x, const BoolVarArgs& b, const ShapeSetArgs& s) {
        for (const IntVar& integer : x)
            solution.push_back(integer.val());
        for (const BoolVar& boolean : b)
            solution.push_back(boolean.val());
#ifdef GECODE_HAS_SET_VARS
        for (const SetVar& set : s) {
            int mask = 0;
            for (SetVarGlbValues value(set); value(); ++value)
                mask |= 1 << value.val();
            solution.push_back(mask);
        }
#else
        (void)s;
#endif
    }

    /// Branch on \a x, \a b, and \a s in \a home.
    void
    branch_on(Space& home, const IntVarArgs& x, const BoolVarArgs& b, const ShapeSetArgs& s) {
        branch(home, x, INT_VAR_NONE(), INT_VAL_MIN());
        branch(home, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
#ifdef GECODE_HAS_SET_VARS
        branch(home, s, SET_VAR_NONE(), SET_VAL_MIN_INC());
#else
        (void)s;
#endif
    }

    /// The variables of \a home.
    struct NativeShapeVariables {
        IntVarArgs x;
        BoolVarArgs b;
        ShapeSetArgs s{};
        explicit NativeShapeVariables(const NativeShapeSpace& home) : x(home.x), b(home.b) {
#ifdef GECODE_HAS_SET_VARS
            s = SetVarArgs(home.s);
#endif
        }
    };

    /// The variables of \a home for \a x, \a b, and \a s.
    struct ModelShapeVariables {
        IntVarArgs x;
        BoolVarArgs b;
        ShapeSetArgs s{};
        ModelShapeVariables(const ModelSpace& home, const IntRefArray& integers, const BoolRefArray& booleans,
                            const ModelSets& sets) {
            for (IntRef integer : integers)
                x << home.var(integer);
            for (BoolRef boolean : booleans)
                b << home.var(boolean);
#ifdef GECODE_HAS_SET_VARS
            for (SetRef set : sets)
                s << home.var(set);
#else
            (void)sets;
#endif
        }
    };

    class NativeShapeParity : public Test::Base {
    public:
        NativeShapeParity() : Test::Base("Model::Compile::Legalize::Expression::NativeShapeParity") {}
        /**
         * Compare the propagators and the propagated domains of \a shape,
         * with the integer \a fixed fixed to \a value, and its solutions
         * when nothing is fixed and \a ipl is IPL_DEF.
         */
        static bool
        same_propagation(const NativeShape& shape, ModelCompileLevel level, IntPropLevel ipl, int fixed, int value) {
            NativeShapeSpace native;
            shape.native(native, native.x, native.b, native.s, IntPropLevels(ipl));
            Gecode::Model model;
            const IntRefArray x = model.int_vars(3, 0, 3);
            const BoolRefArray b = model.bool_vars(3, 0, 1);
#ifdef GECODE_HAS_SET_VARS
            const ModelSets s = model.set_vars(2, IntSet::empty, IntSet(0, 2));
#else
            const ModelSets s = 0;
#endif
            shape.model(model, x, b, s, ModelExprPropLevels(ipl));
            const std::unique_ptr<ModelSpace> root = model.compile(level).root();
            const NativeShapeVariables native_variables(native);
            const ModelShapeVariables model_variables(*root, x, b, s);
            if (fixed >= 0) {
                rel(native, native.x[fixed], IRT_EQ, value);
                rel(*root, model_variables.x[fixed], IRT_EQ, value);
            }
            const SpaceStatus status = native.status();
            if (!check(root->status() == status, "the status matches MiniModel"))
                return false;
            if (status == SS_FAILED)
                return true;
            const unsigned int propagators = PropagatorGroup::all.size(*root);
            if (!check(propagators <= PropagatorGroup::all.size(native),
                       "Model posts no more propagators than MiniModel") ||
                !check(shape.count == ShapeCount::AtMost || propagators == PropagatorGroup::all.size(native),
                       "Model posts the propagators of MiniModel"))
                return false;
            for (int i = 0; i < native_variables.x.size(); i++)
                if (!check(same_domain(model_variables.x[i], native_variables.x[i]), "integer domains match MiniModel"))
                    return false;
            for (int i = 0; i < native_variables.b.size(); i++)
                if (!check(same_domain(model_variables.b[i], native_variables.b[i]), "Boolean domains match MiniModel"))
                    return false;
#ifdef GECODE_HAS_SET_VARS
            for (int i = 0; i < native_variables.s.size(); i++) {
                const SetVar m = model_variables.s[i], n = native_variables.s[i];
                if (!check(m.glb_size() == n.glb_size() && m.lub_size() == n.lub_size() &&
                               m.card_min() == n.card_min() && m.card_max() == n.card_max(),
                           "set domains match MiniModel"))
                    return false;
            }
#endif
            return fixed >= 0 || ipl != IPL_DEF ||
                   check(native_solutions(native) == model_solutions(*root, x, b, s), "solutions match MiniModel");
        }
        /// Return the sorted solutions of \a home.
        static std::vector<ShapeSolution>
        native_solutions(NativeShapeSpace& home) {
            const NativeShapeVariables variables(home);
            branch_on(home, variables.x, variables.b, variables.s);
            DFS<NativeShapeSpace> search(&home);
            std::vector<ShapeSolution> solutions;
            while (std::unique_ptr<NativeShapeSpace> solution{search.next()}) {
                const NativeShapeVariables values(*solution);
                append_values(solutions.emplace_back(), values.x, values.b, values.s);
            }
            std::ranges::sort(solutions);
            return solutions;
        }
        /// Return the sorted solutions of \a home over \a x, \a b, and \a s.
        static std::vector<ShapeSolution>
        model_solutions(ModelSpace& home, const IntRefArray& x, const BoolRefArray& b, const ModelSets& s) {
            const ModelShapeVariables variables(home, x, b, s);
            branch_on(home, variables.x, variables.b, variables.s);
            DFS<ModelSpace> search(&home);
            std::vector<ShapeSolution> solutions;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                const ModelShapeVariables values(*solution, x, b, s);
                append_values(solutions.emplace_back(), values.x, values.b, values.s);
            }
            std::ranges::sort(solutions);
            return solutions;
        }
        bool
        run() override {
            const NativeShape shapes[] = {
                {"bool sum", post_bool_sum, post_bool_sum},
                {"weighted bool sum", post_weighted_bool_sum, post_weighted_bool_sum},
                {"bool linear", post_bool_linear, post_bool_linear},
                {"equivalent relation", post_equivalent_relation, post_equivalent_relation, ShapeCount::Same},
                {"nonequivalent linear", post_nonequivalent_linear, post_nonequivalent_linear, ShapeCount::Same},
                {"negated equivalence", post_negated_equivalence, post_negated_equivalence, ShapeCount::Same},
                {"implied equivalence", post_implied_equivalence, post_implied_equivalence, ShapeCount::Same},
                {"implying equivalence", post_implying_equivalence, post_implying_equivalence, ShapeCount::Same},
#ifdef GECODE_HAS_SET_VARS
                {"singleton subset", post_singleton_subset, post_singleton_subset},
                {"singleton superset", post_singleton_superset, post_singleton_superset},
                {"singleton disjoint", post_singleton_disjoint, post_singleton_disjoint},
                {"reified singleton", post_reified_singleton, post_reified_singleton, ShapeCount::Same},
                {"equivalent set relation", post_equivalent_set_relation, post_equivalent_set_relation,
                 ShapeCount::Same},
                {"intersection cardinality", post_intersection_cardinality, post_intersection_cardinality},
                {"union cardinality", post_union_cardinality, post_union_cardinality},
#endif
            };
            const std::pair<int, int> fixings[] = {{-1, 0}, {0, 1}, {1, 3}, {2, 0}};
            for (const NativeShape& shape : shapes)
                for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                ModelCompileLevel::Advanced, ModelCompileLevel::Full})
                    for (IntPropLevel ipl : {IPL_DEF, IPL_DOM})
                        for (auto [fixed, value] : fixings)
                            if (!check(same_propagation(shape, level, ipl, fixed, value), shape.name))
                                return false;
            return true;
        }
    } native_shape_parity;

#ifdef GECODE_HAS_FLOAT_VARS
    /*
     * A Boolean equated with a float relation, or with its negation, posts
     * the relation reified by the Boolean, as MiniModel does, on two floats
     * in 0..3.
     */

    /// The variables that the float equivalences post on, natively.
    class FloatEquivalenceSpace : public Space {
    public:
        FloatVarArray f;
        BoolVar b;
        FloatEquivalenceSpace() : f(*this, 2, 0, 3), b(*this, 0, 1) {}
        FloatEquivalenceSpace(FloatEquivalenceSpace& other) : Space(other) {
            f.update(*this, other.f);
            b.update(*this, other.b);
        }
        Space*
        copy() override {
            return new FloatEquivalenceSpace(*this);
        }
    };

    /// Values that a float equivalence case fixes, with -1 for none.
    struct FloatEquivalenceFixing {
        int first, second, boolean;
    };

    class FloatEquivalenceParity : public Test::Base {
    public:
        FloatEquivalenceParity() : Test::Base("Model::Compile::Legalize::Expression::FloatEquivalenceParity") {}
        /// Fix \a f and \a b to the values of \a fixing.
        template <class Home, class Floats, class Boolean>
        static void
        fix(Home& home, const Floats& f, const Boolean& b, const FloatEquivalenceFixing& fixing) {
            if (fixing.first >= 0)
                rel(home, f[0], FRT_EQ, fixing.first);
            if (fixing.second >= 0)
                rel(home, f[1], FRT_EQ, fixing.second);
            if (fixing.boolean >= 0)
                rel(home, b, IRT_EQ, fixing.boolean);
        }
        /**
         * Compare the status, propagators and domains of b == (f[0] <= f[1]),
         * or of b != (f[0] <= f[1]) if \a complemented, with MiniModel.
         */
        static bool
        same_propagation(bool complemented, ModelCompileLevel level, const FloatEquivalenceFixing& fixing) {
            FloatEquivalenceSpace native;
            if (complemented)
                rel(native, native.b != (native.f[0] <= native.f[1]));
            else
                rel(native, native.b == (native.f[0] <= native.f[1]));
            Gecode::Model model;
            const FloatRefArray f = model.float_vars(2, 0, 3);
            const BoolRef b = model.bool_var(0, 1);
            if (complemented)
                rel(model, b != (f[0] <= f[1]));
            else
                rel(model, b == (f[0] <= f[1]));
            const std::unique_ptr<ModelSpace> root = model.compile(level).root();
            const FloatVarArgs model_floats({root->var(f[0]), root->var(f[1])});
            fix(native, native.f, native.b, fixing);
            fix(*root, model_floats, root->var(b), fixing);
            const SpaceStatus status = native.status();
            if (!check(root->status() == status, "the status matches MiniModel"))
                return false;
            if (status == SS_FAILED)
                return true;
            if (!check(PropagatorGroup::all.size(*root) == PropagatorGroup::all.size(native),
                       "Model posts the propagators of MiniModel"))
                return false;
            for (int i = 0; i < 2; i++)
                if (!check(model_floats[i].min() == native.f[i].min() && model_floats[i].max() == native.f[i].max(),
                           "float domains match MiniModel"))
                    return false;
            return check(same_domain(root->var(b), native.b), "Boolean domains match MiniModel");
        }
        bool
        run() override {
            const FloatEquivalenceFixing fixings[] = {
                {-1, -1, -1}, {1, 2, -1}, {2, 1, -1}, {1, 1, -1}, {1, -1, 0}, {-1, 2, 1},
            };
            for (bool complemented : {false, true})
                for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                ModelCompileLevel::Advanced, ModelCompileLevel::Full})
                    for (const FloatEquivalenceFixing& fixing : fixings)
                        if (!check(same_propagation(complemented, level, fixing),
                                   complemented ? "complemented float relation" : "float relation"))
                            return false;
            return true;
        }
    } float_equivalence_parity;
#endif

#ifdef GECODE_HAS_SET_VARS
    /*
     * Chains of one associative set operation over the sets x[0..3] with
     * result x[4], all in {}..{0,1}. From O1, normalization merges a chain
     * into the one n-ary propagator that MiniModel posts; O0 keeps one binary
     * propagator per operation. A joining set that is observed apart from the
     * chain keeps the binary operations at every level.
     */

    /// The sets that a chain shape posts on, natively.
    class SetChainSpace : public Space {
    public:
        SetVarArray x;
        SetChainSpace() : x(*this, 5, IntSet::empty, IntSet(0, 1)) {}
        SetChainSpace(SetChainSpace& other) : Space(other) {
            x.update(*this, other.x);
        }
        Space*
        copy() override {
            return new SetChainSpace(*this);
        }
    };

    /// The operands of a chain over \a x.
    SetVarArgs
    chain_operands(const SetVarArray& x) {
        return {x[0], x[1], x[2], x[3]};
    }
    Gecode::Model::SetExprArgs
    chain_operands(const SetRefArray& x) {
        return {x[0], x[1], x[2], x[3]};
    }

    template <class Home, class Sets>
    void
    post_disjoint_union_chain(Home& home, const Sets& x) {
        rel(home, set_disjoint_union(chain_operands(x)) == x[4]);
    }

    template <class Home, class Sets>
    void
    post_union_chain(Home& home, const Sets& x) {
        rel(home, set_union(chain_operands(x)) == x[4]);
    }

    template <class Home, class Sets>
    void
    post_intersection_chain(Home& home, const Sets& x) {
        rel(home, inter(chain_operands(x)) == x[4]);
    }

    template <class Home, class Sets>
    void
    post_union_tree(Home& home, const Sets& x) {
        rel(home, ((x[0] | x[1]) | (x[2] | x[3])) == x[4]);
    }

    void
    post_auxiliary_union(Space& home, const SetVarArray& x) {
        post_union_chain(home, x);
    }
    /// A union whose first operation an unretained auxiliary holds.
    void
    post_auxiliary_union(Gecode::Model& model, const SetRefArray& x) {
        const Gecode::Model::SetAux first = expr(model, x[0] | x[1]);
        rel(model, set_union({first, x[2], x[3]}) == x[4]);
    }

    /// The shape of the operations of a chain.
    enum class ChainTree { LeftDeep, Balanced };

    /// Return a set with the domain of a Model auxiliary.
    SetVar
    free_set(Space& home) {
        return SetVar(home, IntSet::empty, IntSet(Set::Limits::min, Set::Limits::max));
    }

    /// Return a free set that is \a x \a op \a y.
    SetVar
    post_binary(Space& home, SetVar x, SetOpType op, SetVar y) {
        SetVar z = free_set(home);
        rel(home, x, op, y, SRT_EQ, z);
        return z;
    }

    /// Post the chain of \a op over \a x in the shape of \a tree, one binary
    /// operation at a time.
    void
    post_binary_chain(Space& home, const SetVarArray& x, SetOpType op, ChainTree tree) {
        if (tree == ChainTree::LeftDeep)
            rel(home, post_binary(home, post_binary(home, x[0], op, x[1]), op, x[2]), op, x[3], SRT_EQ, x[4]);
        else
            rel(home, post_binary(home, x[0], op, x[1]), op, post_binary(home, x[2], op, x[3]), SRT_EQ, x[4]);
    }

    /// A chain with its MiniModel and Model posting and its binary shape.
    struct SetChainShape {
        const char* name;
        void (*native)(Space&, const SetVarArray&);
        void (*model)(Gecode::Model&, const SetRefArray&);
        SetOpType operation;
        ChainTree tree;
    };

    /// The set values of a solution of \a x.
    ShapeSolution
    set_values(const SetVarArgs& x) {
        ShapeSolution solution;
        append_values(solution, IntVarArgs(), BoolVarArgs(), x);
        return solution;
    }

    /// The sets of \a home for \a x.
    SetVarArgs
    model_sets(const ModelSpace& home, const SetRefArray& x) {
        SetVarArgs sets;
        for (SetRef set : x)
            sets << home.var(set);
        return sets;
    }

    /// Return the sorted solutions of \a home over its sets.
    std::vector<ShapeSolution>
    chain_solutions(SetChainSpace& home) {
        branch_on(home, IntVarArgs(), BoolVarArgs(), home.x);
        DFS<SetChainSpace> search(&home);
        std::vector<ShapeSolution> solutions;
        while (std::unique_ptr<SetChainSpace> solution{search.next()})
            solutions.push_back(set_values(solution->x));
        std::ranges::sort(solutions);
        return solutions;
    }

    /// Return the sorted solutions of \a home over the sets \a x.
    std::vector<ShapeSolution>
    chain_solutions(ModelSpace& home, const SetRefArray& x) {
        branch_on(home, IntVarArgs(), BoolVarArgs(), model_sets(home, x));
        DFS<ModelSpace> search(&home);
        std::vector<ShapeSolution> solutions;
        while (std::unique_ptr<ModelSpace> solution{search.next()})
            solutions.push_back(set_values(model_sets(*solution, x)));
        std::ranges::sort(solutions);
        return solutions;
    }

    /// The four compile levels.
    constexpr ModelCompileLevel compile_levels[] = {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                    ModelCompileLevel::Advanced, ModelCompileLevel::Full};

    class SetChainParity : public Test::Base {
    public:
        SetChainParity() : Test::Base("Model::Compile::Legalize::Expression::SetChainParity") {}
        /// Whether \a shape at \a level posts the propagators of MiniModel,
        /// or of the binary chain at O0, and has the solutions of MiniModel.
        static bool
        same_chain(const SetChainShape& shape, ModelCompileLevel level) {
            SetChainSpace native, binary;
            shape.native(native, native.x);
            post_binary_chain(binary, binary.x, shape.operation, shape.tree);
            Gecode::Model model;
            const SetRefArray x = model.set_vars(5, IntSet::empty, IntSet(0, 1));
            shape.model(model, x);
            const std::unique_ptr<ModelSpace> root = model.compile(level).root();
            const unsigned int merged = PropagatorGroup::all.size(native);
            const unsigned int unmerged = PropagatorGroup::all.size(binary);
            const unsigned int posted = PropagatorGroup::all.size(*root);
            return check(merged < unmerged, "the binary chain posts more propagators") &&
                   check(posted == (level == ModelCompileLevel::Direct ? unmerged : merged),
                         "O0 posts the binary chain and O1-O3 the propagators of MiniModel") &&
                   check(chain_solutions(native) == chain_solutions(*root, x), "solutions match MiniModel");
        }
        bool
        run() override {
            const SetChainShape shapes[] = {
                {"disjoint union chain", post_disjoint_union_chain, post_disjoint_union_chain, SOT_DISJOINT_UNION,
                 ChainTree::LeftDeep},
                {"union chain", post_union_chain, post_union_chain, SOT_UNION, ChainTree::LeftDeep},
                {"intersection chain", post_intersection_chain, post_intersection_chain, SOT_INTERSECTION,
                 ChainTree::LeftDeep},
                {"union tree", post_union_tree, post_union_tree, SOT_UNION, ChainTree::Balanced},
                {"auxiliary union", post_auxiliary_union, post_auxiliary_union, SOT_UNION, ChainTree::LeftDeep},
            };
            for (const SetChainShape& shape : shapes)
                for (ModelCompileLevel level : compile_levels)
                    if (!check(same_chain(shape, level), shape.name))
                        return false;
            return true;
        }
    } set_chain_parity;

    /*
     * Unions x[4] = (x[0] | x[1]) | x[2] whose joining set t is observed
     * apart from the chain or crosses a rewrite barrier, posted natively
     * with t and with Model.
     */

    void
    post_kept_link(Space& home, const SetVarArray& x) {
        rel(home, post_binary(home, x[0], SOT_UNION, x[1]), SOT_UNION, x[2], SRT_EQ, x[4]);
    }
    void
    post_kept_link(Gecode::Model& model, const SetRefArray& x) {
        const SetRef link = model.keep(expr(model, x[0] | x[1]));
        rel(model, (link | x[2]) == x[4]);
    }

    void
    post_branched_link(Space& home, const SetVarArray& x) {
        const SetVar link = post_binary(home, x[0], SOT_UNION, x[1]);
        branch(home, link, SET_VAL_MIN_INC());
        rel(home, link, SOT_UNION, x[2], SRT_EQ, x[4]);
    }
    void
    post_branched_link(Gecode::Model& model, const SetRefArray& x) {
        const Gecode::Model::SetAux link = expr(model, x[0] | x[1]);
        branch(model, link, SET_VAL_MIN_INC());
        rel(model, (link | x[2]) == x[4]);
    }

    void
    post_shared_link(Space& home, const SetVarArray& x) {
        const SetVar link = post_binary(home, x[0], SOT_UNION, x[1]);
        rel(home, link, SRT_NQ, x[3]);
        rel(home, link, SOT_UNION, x[2], SRT_EQ, x[4]);
    }
    void
    post_shared_link(Gecode::Model& model, const SetRefArray& x) {
        const Gecode::Model::SetAux link = expr(model, x[0] | x[1]);
        rel(model, link, SRT_NQ, x[3]);
        rel(model, (link | x[2]) == x[4]);
    }

    void
    post_bounded_link(Space& home, const SetVarArray& x) {
        SetVar link(home, IntSet::empty, IntSet(0, 0));
        rel(home, x[0], SOT_UNION, x[1], SRT_EQ, link);
        rel(home, link, SOT_UNION, x[2], SRT_EQ, x[4]);
    }
    void
    post_bounded_link(Gecode::Model& model, const SetRefArray& x) {
        const Gecode::Model::SetAux link = model.set_aux(IntSet::empty, IntSet(0, 0));
        rel(model, x[0], SOT_UNION, x[1], SRT_EQ, link);
        rel(model, (link | x[2]) == x[4]);
    }

    void
    post_barrier_link(Space& home, const SetVarArray& x) {
        post_kept_link(home, x);
    }
    void
    post_barrier_link(Gecode::Model& model, const SetRefArray& x) {
        const Gecode::Model::SetAux link = expr(model, x[0] | x[1]);
        post(model, "barrier", {}, ModelPropagatorCallback([](ModelPropagatorContext&) {}));
        rel(model, (link | x[2]) == x[4]);
    }

    /// A union with an observed joining set, posted natively and with Model.
    struct SetLinkShape {
        const char* name;
        void (*native)(Space&, const SetVarArray&);
        void (*model)(Gecode::Model&, const SetRefArray&);
    };

    class SetChainLinks : public Test::Base {
    public:
        SetChainLinks() : Test::Base("Model::Compile::Legalize::Expression::SetChainParity::ObservedLinks") {}
        /// Whether \a shape at \a level posts the propagators and has the
        /// solutions of its native posting.
        static bool
        same_link(const SetLinkShape& shape, ModelCompileLevel level) {
            SetChainSpace native;
            shape.native(native, native.x);
            Gecode::Model model;
            const SetRefArray x = model.set_vars(5, IntSet::empty, IntSet(0, 1));
            shape.model(model, x);
            const std::unique_ptr<ModelSpace> root = model.compile(level).root();
            return check(PropagatorGroup::all.size(*root) == PropagatorGroup::all.size(native),
                         "the joining set keeps its binary operations") &&
                   check(chain_solutions(native) == chain_solutions(*root, x), "solutions match the native posting");
        }
        bool
        run() override {
            const SetLinkShape shapes[] = {
                {"kept link", post_kept_link, post_kept_link},
                {"branched link", post_branched_link, post_branched_link},
                {"shared link", post_shared_link, post_shared_link},
                {"bounded link", post_bounded_link, post_bounded_link},
                {"barrier link", post_barrier_link, post_barrier_link},
            };
            for (const SetLinkShape& shape : shapes)
                for (ModelCompileLevel level : compile_levels)
                    if (!check(same_link(shape, level), shape.name))
                        return false;
            return true;
        }
    } set_chain_links;
#endif

    /*
     * Connectives with shared operands. Lowering a shared operand once keeps
     * the correlation between its uses, so each shape fails or fixes its
     * result at the root, at least as the binary lowering did before
     * connectives were flattened.
     */

    /// What a connective shape with shared operands propagates to.
    enum class SharedOutcome { Failed, FixedTrue, FixedFalse };

    /**
     * A connective shape with shared operands on three integers in 0..2 and
     * four Booleans. Its posting returns the result that a fixing shape
     * fixes, and a Failed shape returns no result.
     */
    struct SharedShape {
        const char* name;
        BoolRef (*post)(Gecode::Model&, const IntRefArray&, const BoolRefArray&, const ModelExprPropLevels&);
        SharedOutcome outcome;
    };

    BoolRef
    post_relation_and_complement(Gecode::Model& model, const IntRefArray& x, const BoolRefArray&,
                                 const ModelExprPropLevels& levels) {
        const Gecode::Model::BoolExpr relation = (x[0] + x[1] + x[2] == 3);
        rel(model, relation && !relation, levels);
        return {};
    }

    BoolRef
    post_conjunction_implies_itself(Gecode::Model& model, const IntRefArray&, const BoolRefArray& b,
                                    const ModelExprPropLevels& levels) {
        const Gecode::Model::BoolExpr both = b[0] && b[1];
        return model.keep(expr(model, both >> both, levels));
    }

    BoolRef
    post_relation_implies_itself(Gecode::Model& model, const IntRefArray& x, const BoolRefArray&,
                                 const ModelExprPropLevels& levels) {
        const Gecode::Model::BoolExpr relation = (x[0] == 1);
        return model.keep(expr(model, relation >> relation, levels));
    }

    BoolRef
    post_negated_self_implication(Gecode::Model& model, const IntRefArray&, const BoolRefArray& b,
                                  const ModelExprPropLevels& levels) {
        const Gecode::Model::BoolExpr both = b[0] && b[1];
        rel(model, !(both >> both), levels);
        return {};
    }

    BoolRef
    post_disjunction_and_complement(Gecode::Model& model, const IntRefArray&, const BoolRefArray& b,
                                    const ModelExprPropLevels& levels) {
        const Gecode::Model::BoolExpr either = b[0] || b[1];
        rel(model, either && !either, levels);
        return {};
    }

    BoolRef
    post_negation_and_complement(Gecode::Model& model, const IntRefArray& x, const BoolRefArray&,
                                 const ModelExprPropLevels& levels) {
        const Gecode::Model::BoolExpr negation = !(x[0] + x[1] + x[2] == 3);
        rel(model, negation && !negation, levels);
        return {};
    }

    BoolRef
    post_nested_shared_conjunction(Gecode::Model& model, const IntRefArray&, const BoolRefArray& b,
                                   const ModelExprPropLevels& levels) {
        const Gecode::Model::BoolExpr both = b[0] && b[1];
        rel(model, (both || b[2]) && !both && !b[2], levels);
        return {};
    }

    BoolRef
    post_reified_relation_and_complement(Gecode::Model& model, const IntRefArray& x, const BoolRefArray&,
                                         const ModelExprPropLevels& levels) {
        const Gecode::Model::BoolExpr relation = (x[0] + x[1] == 4);
        return model.keep(expr(model, relation || !relation, levels));
    }

    BoolRef
    post_shared_negation_reused(Gecode::Model& model, const IntRefArray&, const BoolRefArray& b,
                                const ModelExprPropLevels& levels) {
        const Gecode::Model::BoolExpr neither = !(b[0] && b[1]);
        rel(model, (neither ^ b[2]) && (b[3] >> neither) && b[3], levels);
        return b[2];
    }

    /// Whether \a shape, compiled at \a level with \a ipl, reaches its outcome at the root.
    bool
    reaches_outcome(const SharedShape& shape, ModelCompileLevel level, IntPropLevel ipl) {
        Gecode::Model model;
        const IntRefArray x = model.int_vars(3, 0, 2);
        const BoolRefArray b = model.bool_vars(4, 0, 1);
        const BoolRef result = shape.post(model, x, b, ModelExprPropLevels(ipl));
        auto root = model.compile(level).root();
        const SpaceStatus status = root->status();
        if (shape.outcome == SharedOutcome::Failed)
            return check(status == SS_FAILED, "the shape fails at the root");
        const int value = shape.outcome == SharedOutcome::FixedTrue ? 1 : 0;
        return check(status != SS_FAILED && root->var(result).assigned() && root->var(result).val() == value,
                     "the shape fixes its result");
    }

    /// Whether \a shape reaches its outcome at O0 and O1 with every IntPropLevel.
    bool
    reaches_outcome_everywhere(const SharedShape& shape) {
        for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic})
            for (IntPropLevel ipl : {IPL_DEF, IPL_VAL, IPL_BND, IPL_DOM})
                if (!check(reaches_outcome(shape, level, ipl), shape.name))
                    return false;
        return true;
    }

    class SharedRelationComplement : public Test::Base {
    public:
        SharedRelationComplement() : Test::Base("Model::Compile::Legalize::Expression::SharedRelationComplement") {}
        bool
        run() override {
            return reaches_outcome_everywhere(
                {"relation and complement", post_relation_and_complement, SharedOutcome::Failed});
        }
    } shared_relation_complement;

    class SharedConnectivePolarities : public Test::Base {
    public:
        SharedConnectivePolarities() : Test::Base("Model::Compile::Legalize::Expression::SharedConnectivePolarities") {}
        bool
        run() override {
            return reaches_outcome_everywhere(
                {"conjunction implies itself", post_conjunction_implies_itself, SharedOutcome::FixedTrue});
        }
    } shared_connective_polarities;

    class SharedOperandStrength : public Test::Base {
    public:
        SharedOperandStrength() : Test::Base("Model::Compile::Legalize::Expression::SharedOperandStrength") {}
        bool
        run() override {
            const SharedShape shapes[] = {
                {"relation implies itself", post_relation_implies_itself, SharedOutcome::FixedTrue},
                {"negated self-implication", post_negated_self_implication, SharedOutcome::Failed},
                {"disjunction and complement", post_disjunction_and_complement, SharedOutcome::Failed},
                {"negation and complement", post_negation_and_complement, SharedOutcome::Failed},
                {"nested shared conjunction", post_nested_shared_conjunction, SharedOutcome::Failed},
                {"reified relation or complement", post_reified_relation_and_complement, SharedOutcome::FixedTrue},
                {"shared negation reused", post_shared_negation_reused, SharedOutcome::FixedFalse},
            };
            for (const SharedShape& shape : shapes)
                if (!reaches_outcome_everywhere(shape))
                    return false;
            return true;
        }
    } shared_operand_strength;

    /*
     * Connectives in which one shared operand occurs with both signs. Such
     * a connective is decided: a disjunction is true and a conjunction is
     * false, also when the operand occurs inside a nested connective.
     */

    /// The shared operands that the complementary shapes are posted with.
    Gecode::Model::BoolExpr
    shared_operand(int which, const IntRefArray& x, const BoolRefArray& b) {
        if (which == 0)
            return b[0] && b[1];
        return x[0] + x[1] + x[2] == 3;
    }

    /**
     * A connective shape with the shared operand \a s, posted with the
     * levels \a levels. It returns the result that it fixes.
     */
    struct ComplementaryShape {
        const char* name;
        BoolRef (*post)(Gecode::Model&, const Gecode::Model::BoolExpr& s, const BoolRefArray& b,
                        const ModelExprPropLevels& levels);
        SharedOutcome outcome;
    };

    BoolRef
    post_self_implication_or_literal(Gecode::Model& model, const Gecode::Model::BoolExpr& s, const BoolRefArray& b,
                                     const ModelExprPropLevels& levels) {
        return model.keep(expr(model, (s >> s) || b[2], levels));
    }

    BoolRef
    post_self_implication_and_literal(Gecode::Model& model, const Gecode::Model::BoolExpr& s, const BoolRefArray& b,
                                      const ModelExprPropLevels& levels) {
        rel(model, (s >> s) && b[2], levels);
        return b[2];
    }

    BoolRef
    post_negated_self_implication_or_literal(Gecode::Model& model, const Gecode::Model::BoolExpr& s,
                                             const BoolRefArray& b, const ModelExprPropLevels& levels) {
        rel(model, !(s >> s) || b[2], levels);
        return b[2];
    }

    BoolRef
    post_reified_self_implication_or_literal(Gecode::Model& model, const Gecode::Model::BoolExpr& s,
                                             const BoolRefArray& b, const ModelExprPropLevels& levels) {
        rel(model, (s >> s) || b[2], eqv(b[3]), levels);
        return b[3];
    }

    BoolRef
    post_complementary_conjunction(Gecode::Model& model, const Gecode::Model::BoolExpr& s, const BoolRefArray& b,
                                   const ModelExprPropLevels& levels) {
        return model.keep(expr(model, (s && !s) && b[2], levels));
    }

    BoolRef
    post_repeated_complementary_disjunction(Gecode::Model& model, const Gecode::Model::BoolExpr& s,
                                            const BoolRefArray& b, const ModelExprPropLevels& levels) {
        return model.keep(expr(model, b[2] || s || !s || b[2] || s, levels));
    }

    class SharedComplementaryLiterals : public Test::Base {
    public:
        SharedComplementaryLiterals()
            : Test::Base("Model::Compile::Legalize::Expression::SharedComplementaryLiterals") {}
        /// Whether \a shape, posted with shared operand \a which, reaches its outcome at the root.
        static bool
        reaches_outcome(const ComplementaryShape& shape, int which, ModelCompileLevel level, IntPropLevel ipl) {
            Gecode::Model model;
            const IntRefArray x = model.int_vars(3, 0, 2);
            const BoolRefArray b = model.bool_vars(4, 0, 1);
            const BoolRef result = shape.post(model, shared_operand(which, x, b), b, ModelExprPropLevels(ipl));
            auto root = model.compile(level).root();
            const int value = shape.outcome == SharedOutcome::FixedTrue ? 1 : 0;
            return check(root->status() != SS_FAILED && root->var(result).assigned() &&
                             root->var(result).val() == value,
                         "the shape fixes its result");
        }
        bool
        run() override {
            const ComplementaryShape shapes[] = {
                {"self-implication or literal", post_self_implication_or_literal, SharedOutcome::FixedTrue},
                {"self-implication and literal", post_self_implication_and_literal, SharedOutcome::FixedTrue},
                {"negated self-implication or literal", post_negated_self_implication_or_literal,
                 SharedOutcome::FixedTrue},
                {"reified self-implication or literal", post_reified_self_implication_or_literal,
                 SharedOutcome::FixedTrue},
                {"complementary conjunction", post_complementary_conjunction, SharedOutcome::FixedFalse},
                {"repeated complementary disjunction", post_repeated_complementary_disjunction,
                 SharedOutcome::FixedTrue},
            };
            for (const ComplementaryShape& shape : shapes)
                for (int which : {0, 1})
                    for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic})
                        for (IntPropLevel ipl : {IPL_DEF, IPL_VAL, IPL_BND, IPL_DOM})
                            if (!check(reaches_outcome(shape, which, level, ipl), shape.name))
                                return false;
            return true;
        }
    } shared_complementary_literals;

    /*
     * An objective whose condition is a disjunction decided by a shared
     * operand with both signs selects its first value at the root, so an
     * incumbent bound prunes that value.
     */
    class SharedComplementaryObjective : public Test::Base {
    public:
        SharedComplementaryObjective()
            : Test::Base("Model::Compile::Legalize::Expression::SharedComplementaryObjective") {}
        /// Whether the bound of an incumbent fixes the selected value, with shared operand \a which.
        static bool
        bound_fixes_selected_value(int which, ModelCompileLevel level) {
            Gecode::Model model;
            const IntRefArray x = model.int_vars(3, 0, 2);
            const BoolRefArray b = model.bool_vars(4, 0, 1);
            const Gecode::Model::BoolExpr s = shared_operand(which, x, b);
            minimize(model, ite((s >> s) || b[2], x[0], x[1]));
            auto root = model.compile(level).root();
            if (!check(root->status() != SS_FAILED, "the root is consistent"))
                return false;
            std::unique_ptr<ModelSpace> incumbent(root->clone());
            for (IntRef variable : x)
                rel(*incumbent, incumbent->var(variable), IRT_EQ, 1);
            for (BoolRef variable : b)
                rel(*incumbent, incumbent->var(variable), IRT_EQ, 0);
            if (!check(incumbent->status() != SS_FAILED, "the incumbent is a solution"))
                return false;
            root->constrain(*incumbent);
            return check(root->status() != SS_FAILED && root->var(x[0]).assigned() && root->var(x[0]).val() == 0,
                         "the bound fixes the selected value");
        }
        bool
        run() override {
            for (int which : {0, 1})
                for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic})
                    if (!bound_fixes_selected_value(which, level))
                        return false;
            return true;
        }
    } shared_complementary_objective;

    class AffineValues : public Test::Base {
    public:
        AffineValues() : Test::Base("Model::Compile::Legalize::Expression::Affine") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(7, 1, 1);
            BoolRef flag = model.bool_var(1, 1);
            Gecode::Model::IntExpr long_value = x[0] + x[1] + x[2] + x[3] + x[4] + x[5] + x[6];
            Gecode::Model::IntExpr copy = long_value;
            long_value = long_value - x[4] - x[5] - x[6];
            rel(model, long_value == 4, linear_levels(IPL_DOM, IPL_BND));
            rel(model, x[0] + x[1] + x[2] - x[2] == 2, linear_levels(IPL_DOM, IPL_BND));
            rel(model, Int::Limits::max * x[0] - Int::Limits::max * x[0] + x[0] == 1);
            rel(model, x[0] + x[1] + x[2] + x[3] + x[4] - x[0] - x[1] - x[2] - x[3] - x[4] == 0);
            rel(model, copy == 7, eqv(flag));
            rel(model, sum(IntArgs({2, -1, 3}), std::vector<Gecode::Model::IntExpr>{x[0], x[1], x[2]}) == 4);
            rel(model, sum(std::vector<Gecode::Model::BoolExpr>{flag, flag}) == 2);
            rel(model, sum(IntArgs({2, -1}), std::vector<Gecode::Model::BoolExpr>{flag, flag}) == 1);
            const std::size_t before_boolean_cancellation = model.int_var_count();
            rel(model, flag - flag == 0);
            if (model.int_var_count() != before_boolean_cancellation)
                return false;
            rel(model, x[0] + flag == 2);
            rel(model, as_int(flag) + x[0] == 2);
            rel(model, sum(x) == 7);
            auto auxiliary = model.int_auxs(2, 1, 1);
            rel(model, sum(auxiliary) == 2);
            rel(model, sum(std::vector<Gecode::Model::IntExpr>{}) == 0);
            const std::size_t operations = model.operation_count();
            IntAux alias = expr(model, x[0]);
            if (alias.id() != x[0].id() || model.operation_count() != operations)
                return false;
            IntAux leveled = expr(model, x[0] + x[1], linear_levels(IPL_VAL, IPL_BND));
            rel(model, leveled == 2);
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            IntRef kept = model.keep(expr(model, x[0] + x[1]));
            Matrix<IntArgs> matrix(IntArgs({1, 2, 3, 4}), 2);
            rel(model, Gecode::Model::IntExpr::sum(matrix.get_array()) == 10);
            rel(model, Gecode::Model::IntExpr::sum(static_cast<IntArgs>(matrix.row(0))) == 3);
            try {
                mult(model, x[0] + x[1], x[0], x[0]);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            auto direct = model.compile(ModelCompileLevel::Direct);
            ModelCompileOptions o0;
            o0.level = ModelCompileLevel::Direct;
            const auto levels = ModelSupport::linear_levels(model, o0);
            if (!check(std::ranges::count(levels, IPL_BND) > 0 && std::ranges::count(levels, IPL_DOM) > 0 &&
                           std::ranges::count(levels, IPL_VAL) > 0,
                       "the linears keep the bounds, domain and value levels") ||
                !check(direct.root()->status() != SS_FAILED, "the direct model is satisfiable") ||
                !check(model.compile(ModelCompileLevel::Advanced).root()->var(kept).val() == 2,
                       "the kept auxiliary has its value at O2"))
                return false;

            Gecode::Model objective;
            auto y = objective.int_vars(9, 1, 1);
            std::vector<Gecode::Model::IntExpr> terms(y.begin(), y.end());
            minimize(objective, sum(terms));
            if (objective.compile(ModelCompileLevel::Advanced).root()->status() == SS_FAILED)
                return false;

            Gecode::Model lex;
            auto z = lex.int_vars(6, 0, 1);
            std::vector<Gecode::Model::IntExpr> lex_terms(z.begin(), z.end());
            branch(lex, z, INT_VAR_NONE(), INT_VAL_MAX());
            minimize(lex, std::vector<Gecode::Model::IntExpr>{sum(lex_terms), z[0]});
            auto lex_compiled = lex.compile(ModelCompileLevel::Advanced);
            auto lex_root = lex_compiled.root();
            if (lex_root->status() == SS_FAILED)
                return false;
            DFS<ModelSpace> lex_search(lex_root.get());
            lex_root.reset();
            std::unique_ptr<ModelSpace> incumbent(lex_search.next());
            if (!incumbent)
                return false;
            int incumbent_total = 0;
            for (IntRef variable : z)
                incumbent_total += incumbent->var(variable).val();
            if (incumbent_total != 6)
                return false;
            auto constrained = lex_compiled.root();
            constrained->constrain(*incumbent);
            DFS<ModelSpace> constrained_search(constrained.get());
            constrained.reset();
            std::unique_ptr<ModelSpace> better(constrained_search.next());
            if (!better)
                return false;
            int better_total = 0;
            for (IntRef variable : z)
                better_total += better->var(variable).val();
            if (better_total >= incumbent_total)
                return false;

            Gecode::Model source;
            IntRef before = source.int_var(0, 1);
            Gecode::Model child(source);
            IntRef after = source.int_var(0, 1);
            rel(child, before == 0);
            try {
                rel(child, after + before == 0);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                rel(child, sum(IntArgs({1}), std::vector<Gecode::Model::IntExpr>{before, after}) == 0);
                return false;
            } catch (const Int::ArgumentSizeMismatch&) {
                // Expected
            }
            Gecode::Model foreign;
            IntRef unrelated = foreign.int_var(0, 1);
            try {
                minimize(child, unrelated + before);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                rel(child, unrelated - unrelated == 0);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            return true;
        }
    } affine_values;

    class CompositeExpressions : public Test::Base {
    public:
        CompositeExpressions() : Test::Base("Model::Compile::Legalize::Expression::Composite") {}
        bool
        run() override {
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model model;
                auto x = model.int_vars(3, 1, 3);
                auto b = model.bool_vars(2, 0, 1);
                rel(model, x[0] == 2);
                rel(model, x[1] == 3);
                rel(model, x[2] == 1);
                rel(model, b[0], IRT_EQ, 1);
                rel(model, b[1], IRT_EQ, 0);
                IntArgs constants({4, 7, 9});
                auto chosen = element(constants, x[0] - 1);
                auto flag = element(std::vector<Gecode::Model::BoolExpr>{b[1], b[0]}, x[0] - 1);
                auto value = ite(flag, abs(x[1] - chosen) + sqr(x[2]), max(x[0], x[1]) + sqrt(9));
                IntRef kept = model.keep(expr(model, value));
                rel(model, value == 5);
                rel(model, pow(x[2], 3) + nroot(Gecode::Model::IntExpr(8), 3) == 3);
                rel(model, (x[0] * x[1]) / x[0] % x[2] == 0);
                std::vector<Gecode::Model::IntExpr> entries{x[0], x[1], x[2]};
                rel(model,
                    min(entries) + max(entries) + element(std::vector<Gecode::Model::IntExpr>{x[2], x[1]}, x[0] - 1) ==
                        7);
                rel(model, min(x[0], x[1]) == 2);
                auto compiled = model.compile(level);
                auto root = compiled.root();
                if (root->status() == SS_FAILED || root->var(kept).val() != 5)
                    return false;
            }
            {
                Gecode::Model model;
                IntRef x = model.int_var(2, 2);
                IntRef y = model.int_var(3, 3);
                BoolRef flag = model.bool_var(1, 1);
                auto shared = abs(x - y);
                rel(model, (shared == 1) && (shared < 2));
                rel(model, shared * 2 == 2, eqv(flag));
                auto copied = model;
                IntRef later = model.int_var(0, 1);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
                const auto revision = Inspector::revision(copied);
                const auto operations = copied.operation_count();
                // NOLINTEND(clang-analyzer-deadcode.DeadStores)
                try {
                    rel(copied, abs(later - x) == 1);
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                if (Inspector::revision(copied) != revision || copied.operation_count() != operations ||
                    copied.compile(ModelCompileLevel::Basic).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model model;
                IntRef x = model.int_var(1, 1);
                auto shared = sqr(x);
                rel(model, shared + shared == 2);
                auto compiled = model.compile(ModelCompileLevel::Direct);
                if (compiled.operation_count() != 2 || compiled.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model model;
                IntRef x = model.int_var(2, 2);
                BoolRef b = model.bool_var(1, 1);
                const auto revision = Inspector::revision(model);
                try {
                    (void)expr(model, pow(x, -1));
                    return false;
                } catch (const Int::OutOfLimits&) {
                    // Expected
                }
                try {
                    (void)expr(model, min(std::vector<Gecode::Model::IntExpr>{}));
                    return false;
                } catch (const Int::TooFewArguments&) {
                    // Expected
                }
                if (Inspector::revision(model) != revision)
                    return false;
            }
            {
                Gecode::Model scalar;
                IntRef x = scalar.int_var(2, 2);
                minimize(scalar, sqr(x) + 1);
                if (scalar.compile(ModelCompileLevel::Basic).root()->status() == SS_FAILED)
                    return false;
                Gecode::Model lex;
                IntRef y = lex.int_var(3, 3);
                maximize(lex, std::vector<Gecode::Model::IntExpr>{abs(y - 5), max(y, Gecode::Model::IntExpr(1))});
                if (lex.compile(ModelCompileLevel::Basic).root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } composite_expressions;

    /// Array factories and dom() materialize constant and compound entries.
    class CompoundEntries : public Test::Base {
    public:
        CompoundEntries() : Test::Base("Model::Compile::Legalize::Expression::CompoundEntries") {}

        /// The integer results of the integer model for each solution.
        struct IntegerResults {
            IntRef high, low, chosen;
            BoolRef inside, picked;
        };
        /// Whether \a solution assigns the results as the factories define them.
        static bool
        integers_hold(const ModelSpace& solution, const IntRefArray& x, const IntegerResults& r) {
            const int x0 = solution.var(x[0]).val(), x1 = solution.var(x[1]).val(), x2 = solution.var(x[2]).val();
            const int entries[3] = {x0 + x1, 3, x2 * x2};
            const bool inside = x0 + x2 >= 1 && x0 + x2 <= 2;
            const bool choices[2] = {x0 == x1, !inside};
            return solution.var(r.high).val() == std::max({x0 + 1, 2 * x1, 1}) &&
                   solution.var(r.low).val() == std::min({x0 - x1, x2, 2}) &&
                   solution.var(r.chosen).val() == entries[x1] && solution.var(r.inside).val() == (inside ? 1 : 0) &&
                   solution.var(r.picked).val() == (choices[x2 % 2] ? 1 : 0);
        }
        static bool
        integers(ModelCompileLevel level) {
            using Expr = Gecode::Model::IntExpr;
            using Condition = Gecode::Model::BoolExpr;
            Gecode::Model model;
            auto x = model.int_vars(3, 0, 2);
            const IntegerResults r{model.int_var(-10, 10), model.int_var(-10, 10), model.int_var(-10, 10),
                                   model.bool_var(), model.bool_var()};
            rel(model, max(std::vector<Expr>{x[0] + 1, 2 * x[1], Expr(1)}) == r.high);
            rel(model, min(std::vector<Expr>{x[0] - x[1], x[2], Expr(2)}) == r.low);
            rel(model, element(std::vector<Expr>{x[0] + x[1], Expr(3), x[2] * x[2]}, x[1]) == r.chosen);
            rel(model, dom(x[0] + x[2], 1, 2) == r.inside);
            rel(model, element(std::vector<Condition>{Condition(x[0] == x[1]), !r.inside}, x[2] % 2) == r.picked);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, std::vector<IntRef>{r.high, r.low, r.chosen}, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, std::vector<BoolRef>{r.inside, r.picked}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            const CompiledModel compiled = model.compile(level);
            const std::unique_ptr<ModelSpace> root = compiled.root();
            DFS<ModelSpace> search(root.get());
            unsigned int count = 0;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                if (!check(integers_hold(*solution, x, r), "the integer results match their definitions"))
                    return false;
                ++count;
            }
            return check(count == 27, "every assignment of x has one solution");
        }
#ifdef GECODE_HAS_FLOAT_VARS
        static bool
        floats(ModelCompileLevel level) {
            using Expr = Gecode::Model::FloatExpr;
            Gecode::Model model;
            FloatRef f = model.float_var(1.5, 1.5);
            FloatRef high = model.float_var(-10.0, 10.0);
            FloatRef low = model.float_var(-10.0, 10.0);
            BoolRef inside = model.bool_var();
            BoolRef point = model.bool_var();
            rel(model, max(std::vector<Expr>{f + FloatVal(1.0), FloatVal(2.0) * f, Expr(FloatVal(0.5))}) == high);
            rel(model, min(std::vector<Expr>{f - FloatVal(1.0), sqr(f), Expr(FloatVal(1.0))}) == low);
            rel(model, dom(f + FloatVal(1.0), 2.0, 3.0) == inside);
            rel(model, dom(FloatVal(2.0) * f, FloatVal(0.0, 1.0)) == point);
            const std::unique_ptr<ModelSpace> root = model.compile(level).root();
            return check(root->status() != SS_FAILED, "the float model is satisfiable") &&
                   check(root->var(high).min() >= 2.99 && root->var(high).max() <= 3.01, "max over compounds") &&
                   check(root->var(low).min() >= 0.49 && root->var(low).max() <= 0.51, "min over compounds") &&
                   check(root->var(inside).val() == 1 && root->var(point).val() == 0, "dom over compounds");
        }
#endif
#ifdef GECODE_HAS_SET_VARS
        static bool
        sets(ModelCompileLevel level) {
            using Expr = Gecode::Model::SetExpr;
            Gecode::Model model;
            SetRef s = model.set_var(IntSet(0, 0), IntSet(0, 0));
            SetRef t = model.set_var(IntSet(3, 3), IntSet(3, 3));
            BoolRef compound = model.bool_var();
            BoolRef constant = model.bool_var();
            rel(model, dom(Expr(s) | t, SRT_SUB, IntSet(0, 2)) == compound);
            rel(model, dom(Expr(IntSet(1, 2)), SRT_SUB, IntSet(0, 2)) == constant);
            const std::unique_ptr<ModelSpace> root = model.compile(level).root();
            return check(root->status() != SS_FAILED, "the set model is satisfiable") &&
                   check(root->var(compound).val() == 0 && root->var(constant).val() == 1, "dom over set compounds");
        }
#endif
        bool
        run() override {
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                if (!integers(level))
                    return false;
#ifdef GECODE_HAS_FLOAT_VARS
                if (!floats(level))
                    return false;
#endif
#ifdef GECODE_HAS_SET_VARS
                if (!sets(level))
                    return false;
#endif
            }
            return true;
        }
    } compound_entries;

    class SharedExpressionGraphs : public Test::Base {
    public:
        SharedExpressionGraphs() : Test::Base("Model::Compile::Legalize::Expression::SharedGraphs") {}
        bool
        run() override {
            Gecode::Model source;
            auto before = source.int_var(1, 1);
            Gecode::Model earlier(source);
            auto later = source.int_var(1, 1);
            auto flag = source.bool_var(1, 1);
            Gecode::Model::IntExpr shared = before * later;
            Gecode::Model::BoolExpr booleans = flag;
            for (int i = 0; i < 32; ++i) {
                shared = shared * shared;
                booleans = booleans && booleans;
            }
            Gecode::Model::IntExpr mixed = shared;
            for (int i = 0; i < 24; ++i)
                mixed = ite((mixed == 1) && booleans, mixed, mixed);
#ifdef GECODE_HAS_SET_VARS
            Gecode::Model::SetExpr sets = source.set_var(IntSet(1, 1), IntSet(1, 1));
            for (int i = 0; i < 32; ++i)
                sets = sets | sets;
            sets = sets | singleton(mixed);
            for (int i = 0; i < 24; ++i) {
                mixed = ite(sets == sets, cardinality(sets), cardinality(sets));
                sets = singleton(mixed);
            }
#endif
            auto accepted = [&](Gecode::Model& model) {
                auto integer = model.keep(expr(model, shared));
                auto boolean = model.keep(expr(model, booleans));
                auto result = model.keep(expr(model, mixed));
                // NOLINTNEXTLINE(misc-redundant-expression): a self-relation is the case under test
                rel(model, shared == shared);
                // NOLINTNEXTLINE(misc-redundant-expression): a self-relation is the case under test
                rel(model, shared == shared);
                rel(model, booleans);
                rel(model, booleans);
#ifdef GECODE_HAS_SET_VARS
                (void)expr(model, sets);
                rel(model, sets == sets);
#endif
                auto root = model.compile(ModelCompileLevel::Basic).root();
                return root->status() != SS_FAILED && root->var(integer).val() == 1 && root->var(boolean).val() == 1 &&
                       root->var(result).val() == 1;
            };
            if (!accepted(source))
                return false;
            Gecode::Model child(source), grandchild(child);
            if (!accepted(child) || !accepted(grandchild))
                return false;

            Gecode::Model scalar(source), lex(source);
            minimize(scalar, shared);
            maximize(lex, std::vector<Gecode::Model::IntExpr>{mixed, shared, mixed});
            auto scalar_root = scalar.compile(ModelCompileLevel::Basic).root();
            auto lex_compiled = lex.compile(ModelCompileLevel::Basic);
            auto lex_root = lex_compiled.root();
            if (scalar_root->status() == SS_FAILED || scalar_root->objective_value() != 1 ||
                lex_root->status() == SS_FAILED || !lex_compiled.has_objective())
                return false;

            Gecode::Model unrelated;
            (void)unrelated.int_var(1, 1);
            (void)unrelated.bool_var(1, 1);
            for (Gecode::Model* model : {&earlier, &unrelated}) {
                const auto revision = Inspector::revision(*model);
                const auto operations = model->operation_count();
                const auto integers = model->int_var_count();
                const auto bools = model->bool_var_count();
#ifdef GECODE_HAS_SET_VARS
                const auto set_count = model->set_var_count();
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                const auto floats = model->float_var_count();
#endif
                auto rejected = [&](auto operation) {
                    try {
                        operation();
                        return false;
                    } catch (const ModelInvalidHandle&) {
                        // Expected
                    }
                    return Inspector::revision(*model) == revision && model->operation_count() == operations &&
                           model->int_var_count() == integers && model->bool_var_count() == bools
#ifdef GECODE_HAS_SET_VARS
                           && model->set_var_count() == set_count
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                           && model->float_var_count() == floats
#endif
                        ;
                };
                if (!rejected([&] { (void)expr(*model, shared); }) ||
                    // NOLINTNEXTLINE(misc-redundant-expression): a self-relation is the case under test
                    !rejected([&] { rel(*model, shared == shared); }) ||
                    !rejected([&] { (void)expr(*model, booleans); }) || !rejected([&] { rel(*model, booleans); }) ||
                    !rejected([&] { (void)expr(*model, mixed); }) || !rejected([&] { minimize(*model, mixed); }) ||
                    !rejected([&] { maximize(*model, std::vector<Gecode::Model::IntExpr>{shared, mixed, shared}); }))
                    return false;
#ifdef GECODE_HAS_SET_VARS
                if (!rejected([&] { (void)expr(*model, sets); }) || !rejected([&] { rel(*model, sets == sets); }))
                    return false;
#endif
            }
            return true;
        }
    } shared_expression_graphs;

    /// Links in a deep expression chain, far beyond what a recursive walk
    /// fits on a thread stack.
    constexpr int deep_chain_links = 200000;
    /// Rounds of the chain that alternates expression families.
    constexpr int alternating_rounds = 40000;

    /// The second operand of each chain link.
    enum class ChainLink {
        Leaf, ///< The next leaf, in rotation
        Self  ///< The chain itself, so each link shares its operand
    };

    /// Return \a chain extended by \a links applications of max.
    Gecode::Model::IntExpr
    extend_int_chain(Gecode::Model::IntExpr chain, const std::vector<IntRef>& leaves, int links, ChainLink link) {
        for (int i = 0; i < links; ++i)
            chain = max(chain, link == ChainLink::Leaf ? Gecode::Model::IntExpr(leaves[i % leaves.size()]) : chain);
        return chain;
    }
    /// Return \a chain extended by \a links conjunctions.
    Gecode::Model::BoolExpr
    extend_bool_chain(Gecode::Model::BoolExpr chain, const std::vector<BoolRef>& leaves, int links, ChainLink link) {
        for (int i = 0; i < links; ++i)
            chain = chain && (link == ChainLink::Leaf ? Gecode::Model::BoolExpr(leaves[i % leaves.size()]) : chain);
        return chain;
    }
#ifdef GECODE_HAS_SET_VARS
    /// Return \a chain extended by \a links unions.
    Gecode::Model::SetExpr
    extend_set_chain(Gecode::Model::SetExpr chain, const std::vector<SetRef>& leaves, int links, ChainLink link) {
        for (int i = 0; i < links; ++i)
            chain = chain | (link == ChainLink::Leaf ? Gecode::Model::SetExpr(leaves[i % leaves.size()]) : chain);
        return chain;
    }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    /// Return \a chain extended by \a links applications of max.
    Gecode::Model::FloatExpr
    extend_float_chain(Gecode::Model::FloatExpr chain, const std::vector<FloatRef>& leaves, int links, ChainLink link) {
        for (int i = 0; i < links; ++i)
            chain = max(chain, link == ChainLink::Leaf ? Gecode::Model::FloatExpr(leaves[i % leaves.size()]) : chain);
        return chain;
    }
#endif

    /// Integer leaves fixed to 0 to \a n-1.
    std::vector<IntRef>
    fixed_int_leaves(Gecode::Model& model, int n) {
        std::vector<IntRef> leaves;
        leaves.reserve(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            leaves.push_back(model.int_var(i, i));
        return leaves;
    }
    /// Boolean leaves fixed to true.
    std::vector<BoolRef>
    true_bool_leaves(Gecode::Model& model, int n) {
        std::vector<BoolRef> leaves;
        leaves.reserve(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            leaves.push_back(model.bool_var(1, 1));
        return leaves;
    }
#ifdef GECODE_HAS_SET_VARS
    /// Set leaves fixed to {0} to {n-1}.
    std::vector<SetRef>
    singleton_set_leaves(Gecode::Model& model, int n) {
        std::vector<SetRef> leaves;
        leaves.reserve(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            leaves.push_back(model.set_var(IntSet(i, i), IntSet(i, i)));
        return leaves;
    }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    /// Float leaves fixed to 0, 0.5, ..., (n-1)/2.
    std::vector<FloatRef>
    fixed_float_leaves(Gecode::Model& model, int n) {
        std::vector<FloatRef> leaves;
        leaves.reserve(static_cast<std::size_t>(n));
        for (int i = 0; i < n; ++i)
            leaves.push_back(model.float_var(0.5 * i, 0.5 * i));
        return leaves;
    }
#endif

    /// Whether \a model roots at O0 and at O1 with \a holds true of each root.
    template <class Holds>
    bool
    roots_at_o0_and_o1(const Gecode::Model& model, Holds holds) {
        for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
            auto root = model.compile(level).root();
            if (root->status() == SS_FAILED || !holds(*root))
                return false;
        }
        return true;
    }

    class DeepIntExpressionChain : public Test::Base {
    public:
        DeepIntExpressionChain() : Test::Base("Model::Compile::Legalize::Expression::DeepChains::Int") {}
        bool
        run() override {
            Gecode::Model model;
            const auto leaves = fixed_int_leaves(model, 7);
            const IntRef result = model.int_var(0, 10);
            rel(model, extend_int_chain(leaves[0], leaves, deep_chain_links, ChainLink::Leaf) == result);
            return roots_at_o0_and_o1(model, [&](ModelSpace& root) { return root.var(result).val() == 6; });
        }
    } deep_int_expression_chain;

    class DeepSumExpressionChain : public Test::Base {
    public:
        DeepSumExpressionChain() : Test::Base("Model::Compile::Legalize::Expression::DeepChains::Sum") {}
        /// Post one sum over every link, and a chain alternating sums and abs.
        bool
        run() override {
            Gecode::Model model;
            const auto leaves = fixed_int_leaves(model, 7);
            Gecode::Model::IntExpr linear = abs(leaves[0]), nested = abs(leaves[0]);
            int linear_value = 0, nested_value = 0;
            // Each link adds two nodes to each chain, so half the links reach the usual depth.
            for (int i = 0; i < deep_chain_links / 2; ++i) {
                const int k = i % static_cast<int>(leaves.size());
                linear = linear + abs(leaves[k]);
                linear_value += k;
                nested = abs(nested - leaves[k]);
                nested_value = std::abs(nested_value - k);
            }
            const IntRef linear_result = model.int_var(0, Int::Limits::max);
            const IntRef nested_result = model.int_var(0, Int::Limits::max);
            rel(model, linear == linear_result);
            rel(model, nested == nested_result);
            return roots_at_o0_and_o1(model, [&](ModelSpace& root) {
                return root.var(linear_result).val() == linear_value && root.var(nested_result).val() == nested_value;
            });
        }
    } deep_sum_expression_chain;

    class DeepBoolExpressionChain : public Test::Base {
    public:
        DeepBoolExpressionChain() : Test::Base("Model::Compile::Legalize::Expression::DeepChains::Bool") {}
        bool
        run() override {
            Gecode::Model model;
            const auto leaves = true_bool_leaves(model, 7);
            const BoolRef result = model.bool_var(0, 1);
            rel(model, extend_bool_chain(leaves[0], leaves, deep_chain_links, ChainLink::Leaf), eqv(result));
            return roots_at_o0_and_o1(model, [&](ModelSpace& root) { return root.var(result).val() == 1; });
        }
    } deep_bool_expression_chain;

#ifdef GECODE_HAS_SET_VARS
    class DeepSetExpressionChain : public Test::Base {
    public:
        DeepSetExpressionChain() : Test::Base("Model::Compile::Legalize::Expression::DeepChains::Set") {}
        bool
        run() override {
            Gecode::Model model;
            const auto leaves = singleton_set_leaves(model, 5);
            const SetRef result =
                model.keep(expr(model, extend_set_chain(leaves[0], leaves, deep_chain_links, ChainLink::Leaf)));
            return roots_at_o0_and_o1(model, [&](ModelSpace& root) {
                const SetVar value = root.var(result);
                return value.assigned() && value.glb_size() == 5 && value.glb_min() == 0 && value.glb_max() == 4;
            });
        }
    } deep_set_expression_chain;
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    class DeepFloatExpressionChain : public Test::Base {
    public:
        DeepFloatExpressionChain() : Test::Base("Model::Compile::Legalize::Expression::DeepChains::Float") {}
        bool
        run() override {
            Gecode::Model model;
            const auto leaves = fixed_float_leaves(model, 7);
            const FloatRef result = model.float_var(0.0, 10.0);
            rel(model, extend_float_chain(leaves[0], leaves, deep_chain_links, ChainLink::Leaf) == result);
            return roots_at_o0_and_o1(model, [&](ModelSpace& root) { return root.var(result).in(3.0); });
        }
    } deep_float_expression_chain;
#endif

    class DeepExpressionChainDestruction : public Test::Base {
    public:
        DeepExpressionChainDestruction()
            : Test::Base("Model::Compile::Legalize::Expression::DeepChains::Destruction") {}
        /// Destroy an unposted leaf chain, a doubling chain, and a chain whose
        /// first half outlives its second half.
        template <class Expression, class Leaf, class Extend>
        static void
        destroy_chains(const std::vector<Leaf>& leaves, Extend extend) {
            (void)extend(Expression(leaves[0]), leaves, deep_chain_links, ChainLink::Leaf);
            (void)extend(Expression(leaves[0]), leaves, deep_chain_links, ChainLink::Self);
            Expression middle = extend(Expression(leaves[0]), leaves, deep_chain_links / 2, ChainLink::Leaf);
            Expression tail = extend(middle, leaves, deep_chain_links / 2, ChainLink::Leaf);
            tail = Expression();
        }
        /// Add \a rounds rounds that nest integer, set, Boolean and float
        /// expressions in each other, and return the conjunction to post.
        static Gecode::Model::BoolExpr
        alternating_chain(Gecode::Model& model, int rounds) {
            const IntRef zero = model.int_var(0, 0);
            Gecode::Model::BoolExpr condition = model.bool_var(1, 1);
#ifdef GECODE_HAS_FLOAT_VARS
            const FloatRef half = model.float_var(0.5, 0.5);
            Gecode::Model::FloatExpr floating = half;
#endif
#ifdef GECODE_HAS_SET_VARS
            Gecode::Model::SetExpr set = model.set_var(IntSet(0, 0), IntSet(0, 0));
#endif
            Gecode::Model::IntExpr integer = zero;
            for (int i = 0; i < rounds; ++i) {
#ifdef GECODE_HAS_SET_VARS
                integer = cardinality(set);
                set = set | singleton(ite(condition, zero, integer));
#else
                integer = ite(condition, zero, max(integer, Gecode::Model::IntExpr(zero)));
#endif
                condition = condition && (integer >= 0);
#ifdef GECODE_HAS_FLOAT_VARS
                floating = max(floating, Gecode::Model::FloatExpr(half));
                condition = condition && (floating >= 0.0);
#endif
            }
            return condition;
        }
        bool
        run() override {
            Gecode::Model model;
            destroy_chains<Gecode::Model::IntExpr>(fixed_int_leaves(model, 7), extend_int_chain);
            destroy_chains<Gecode::Model::BoolExpr>(true_bool_leaves(model, 7), extend_bool_chain);
#ifdef GECODE_HAS_SET_VARS
            destroy_chains<Gecode::Model::SetExpr>(singleton_set_leaves(model, 5), extend_set_chain);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            destroy_chains<Gecode::Model::FloatExpr>(fixed_float_leaves(model, 7), extend_float_chain);
#endif
            (void)alternating_chain(model, alternating_rounds);
            Gecode::Model posted;
            rel(posted, alternating_chain(posted, alternating_rounds));
            return roots_at_o0_and_o1(posted, [](ModelSpace&) { return true; });
        }
    } deep_expression_chain_destruction;

    /// Erase the empty linears that a pass receives.
    void
    erase_empty_linears(ModelPassContext& context) {
        for (const auto& r : ModelIntLinear::records(context))
            if (ModelIntLinear::terms(context, r.index).empty() && r.record.right() == 0)
                context.erase(r.operation);
    }

    /**
     * Whether \a model roots with \a holds true of the root when a pass
     * before legalization edits it, so that compilation remaps the deep
     * expressions of \a model.
     */
    template <class Holds>
    bool
    roots_after_editing_pass(Gecode::Model& model, Holds holds) {
        linear(model, IntArgs(), std::vector<IntRef>(), IRT_EQ, 0);
        ModelCompileOptions options;
        model_add_pass(options, "test/erase-empty-linears", ModelPassPlacement::before("graph-legalization"),
                       erase_empty_linears);
        auto root = model.compile(options).root();
        return root->status() != SS_FAILED && holds(*root);
    }

    class DeepExpressionChainPass : public Test::Base {
    public:
        DeepExpressionChainPass() : Test::Base("Model::Compile::Legalize::Expression::DeepChains::Pass") {}
        bool
        run() override {
            Gecode::Model ints;
            const auto int_leaves = fixed_int_leaves(ints, 7);
            const IntRef int_result = ints.int_var(0, 10);
            rel(ints, extend_int_chain(int_leaves[0], int_leaves, deep_chain_links, ChainLink::Leaf) == int_result);
            Gecode::Model bools;
            const auto bool_leaves = true_bool_leaves(bools, 7);
            const BoolRef bool_result = bools.bool_var(0, 1);
            rel(bools, extend_bool_chain(bool_leaves[0], bool_leaves, deep_chain_links, ChainLink::Leaf),
                eqv(bool_result));
            return roots_after_editing_pass(ints, [&](ModelSpace& root) { return root.var(int_result).val() == 6; }) &&
                   roots_after_editing_pass(bools, [&](ModelSpace& root) { return root.var(bool_result).val() == 1; });
        }
    } deep_expression_chain_pass;

#ifdef GECODE_HAS_SET_VARS
    class DeepSetExpressionChainPass : public Test::Base {
    public:
        DeepSetExpressionChainPass() : Test::Base("Model::Compile::Legalize::Expression::DeepChains::Pass::Set") {}
        bool
        run() override {
            Gecode::Model model;
            const auto leaves = singleton_set_leaves(model, 5);
            const SetRef result =
                model.keep(expr(model, extend_set_chain(leaves[0], leaves, deep_chain_links, ChainLink::Leaf)));
            return roots_after_editing_pass(model, [&](ModelSpace& root) {
                const SetVar value = root.var(result);
                return value.assigned() && value.glb_size() == 5 && value.glb_min() == 0 && value.glb_max() == 4;
            });
        }
    } deep_set_expression_chain_pass;
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    class DeepFloatExpressionChainPass : public Test::Base {
    public:
        DeepFloatExpressionChainPass() : Test::Base("Model::Compile::Legalize::Expression::DeepChains::Pass::Float") {}
        bool
        run() override {
            Gecode::Model model;
            const auto leaves = fixed_float_leaves(model, 7);
            const FloatRef result = model.float_var(0.0, 10.0);
            rel(model, extend_float_chain(leaves[0], leaves, deep_chain_links, ChainLink::Leaf) == result);
            return roots_after_editing_pass(model, [&](ModelSpace& root) { return root.var(result).in(3.0); });
        }
    } deep_float_expression_chain_pass;
#endif

    class NativeComposite : public Space {
    public:
        IntVar x, y, z;
        BoolVar choice;
        NativeComposite(int lower, int upper, int divisor_min, int divisor_max)
            : x(*this, lower, upper), y(*this, divisor_min, divisor_max), z(*this, Int::Limits::min, Int::Limits::max),
              choice(*this, 0, 1) {
            IntVar product(*this, 0, 9), root(*this, 0, 3), quotient(*this, 0, 3), remainder(*this, 0, 2),
                index(*this, 0, 1), selected(*this, 4, 7), yes(*this, 0, 10), no(*this, 0, 10);
            mult(*this, x, y, product);
            nroot(*this, product, 2, root);
            div(*this, product, y, quotient);
            mod(*this, product, y, remainder);
            rel(*this, index == x - 2);
            element(*this, IntArgs({4, 7}), index, selected);
            rel(*this, yes == selected + root);
            rel(*this, no == quotient + remainder);
            ite(*this, choice, yes, no, z);
        }
        NativeComposite(NativeComposite& other) : Space(other) {
            x.update(*this, other.x);
            y.update(*this, other.y);
            z.update(*this, other.z);
            choice.update(*this, other.choice);
        }
        Space*
        copy() override {
            return new NativeComposite(*this);
        }
    };

    class CompositeNativeParity : public Test::Base {
    public:
        CompositeNativeParity() : Test::Base("Model::Compile::Legalize::Expression::CompositeNativeParity") {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic})
                for (const auto& shape : std::vector<std::tuple<int, int, int, int>>{
                         {2, 3, 2, 3}, {3, 3, 2, 3}, {4, 4, 2, 3}, {2, 2, 0, 0}}) {
                    const int lower = std::get<0>(shape), upper = std::get<1>(shape);
                    const int divisor_min = std::get<2>(shape);
                    const int divisor_max = std::get<3>(shape);
                    NativeComposite native(lower, upper, divisor_min, divisor_max);
                    Gecode::Model model;
                    IntRef x = model.int_var(lower, upper);
                    IntRef y = model.int_var(divisor_min, divisor_max);
                    BoolRef choice = model.bool_var(0, 1);
                    auto product = x * y;
                    auto yes = element(IntArgs({4, 7}), x - 2) + nroot(product, 2);
                    auto no = product / y + product % y;
                    IntRef result = model.keep(expr(model, ite(choice, yes, no)));
                    auto compiled = model.compile(level);
                    auto root = compiled.root();
                    const auto model_status = root->status();
                    const auto native_status = native.status();
                    if (model_status != native_status ||
                        (model_status != SS_FAILED &&
                         (root->var(result).min() != native.z.min() || root->var(result).max() != native.z.max())))
                        return false;
                    if (native_status == SS_FAILED)
                        continue;
                    std::unique_ptr<Space> native_clone(native.clone());
                    std::unique_ptr<Space> model_clone(root->clone());
                    if (native_clone->status() != model_clone->status())
                        return false;
                }
            return true;
        }
    } composite_native_parity;

    /// Domains of the two variables of an expression-bounds case
    struct BoundsDomains {
        int x_min, x_max, y_min, y_max;
    };

    /**
     * What posting one expression gives: rejection at the posting call, or
     * the solutions over x, y and the expression value, where an objective
     * contributes only its optimum.
     */
    struct BoundsOutcome {
        bool rejected = false;
        std::set<std::vector<int>> solutions;
        /// Whether the native linear, after MiniModel folded, rejected.
        bool native_linear = false;
        bool
        operator==(const BoundsOutcome& other) const {
            return rejected == other.rejected && solutions == other.solutions;
        }
    };

    /// Return the outcome of a MiniModel rejection with \a error.
    BoundsOutcome
    native_rejection(const Gecode::Exception& error) {
        return {true, {}, std::string_view(error.what()).starts_with("Int::linear:")};
    }

    class NativeBounds : public IntMinimizeSpace {
    public:
        IntVar x, y, z;
        explicit NativeBounds(const BoundsDomains& d) : x(*this, d.x_min, d.x_max), y(*this, d.y_min, d.y_max) {}
        NativeBounds(NativeBounds& other) : IntMinimizeSpace(other) {
            x.update(*this, other.x);
            y.update(*this, other.y);
            z.update(*this, other.z);
        }
        Space*
        copy() override {
            return new NativeBounds(*this);
        }
        IntVar
        cost() const override {
            return z;
        }
    };

    enum class BoundsUse { Materialize, Minimize };

    /**
     * Return the outcome of posting \a build over \a d with MiniModel. The
     * operands are LinIntExpr, which MiniModel never folds while building.
     */
    template <class Build>
    BoundsOutcome
    native_bounds(const BoundsDomains& d, BoundsUse use, Build build) {
        auto root = std::make_unique<NativeBounds>(d);
        try {
            root->z = expr(*root, build(LinIntExpr(root->x), LinIntExpr(root->y)));
        } catch (const Gecode::Exception& error) {
            return native_rejection(error);
        }
        BoundsOutcome outcome;
        if (use == BoundsUse::Minimize) {
            branch(*root, IntVarArgs({root->x, root->y}), INT_VAR_NONE(), INT_VAL_MIN());
            BAB<NativeBounds> search(root.get());
            std::unique_ptr<NativeBounds> best;
            while (std::unique_ptr<NativeBounds> solution{search.next()})
                best = std::move(solution);
            if (best)
                outcome.solutions.insert({best->z.val()});
            return outcome;
        }
        branch(*root, IntVarArgs({root->x, root->y, root->z}), INT_VAR_NONE(), INT_VAL_MIN());
        DFS<NativeBounds> search(root.get());
        while (std::unique_ptr<NativeBounds> solution{search.next()})
            outcome.solutions.insert({solution->x.val(), solution->y.val(), solution->z.val()});
        return outcome;
    }

    /**
     * Return the outcome of posting \a build over \a d with Model, compiled
     * at \a level. Only the posting call may reject.
     */
    template <class Build>
    BoundsOutcome
    model_bounds(const BoundsDomains& d, BoundsUse use, ModelCompileLevel level, Build build) {
        Gecode::Model model;
        const IntRef x = model.int_var(d.x_min, d.x_max), y = model.int_var(d.y_min, d.y_max);
        IntRef z;
        try {
            if (use == BoundsUse::Minimize)
                minimize(model, build(Gecode::Model::IntExpr(x), Gecode::Model::IntExpr(y)));
            else
                z = model.keep(expr(model, build(Gecode::Model::IntExpr(x), Gecode::Model::IntExpr(y))));
        } catch (const Gecode::Exception&) {
            return {true, {}};
        }
        BoundsOutcome outcome;
        if (use == BoundsUse::Minimize) {
            branch(model, {x, y}, INT_VAR_NONE(), INT_VAL_MIN());
            const std::unique_ptr<ModelSpace> root = model.compile(level).root();
            BAB<ModelSpace> search(root.get());
            std::unique_ptr<ModelSpace> best;
            while (std::unique_ptr<ModelSpace> solution{search.next()})
                best = std::move(solution);
            if (best)
                outcome.solutions.insert({best->objective_value()});
            return outcome;
        }
        branch(model, {x, y, z}, INT_VAR_NONE(), INT_VAL_MIN());
        const std::unique_ptr<ModelSpace> root = model.compile(level).root();
        DFS<ModelSpace> search(root.get());
        while (std::unique_ptr<ModelSpace> solution{search.next()})
            outcome.solutions.insert({solution->var(x).val(), solution->var(y).val(), solution->var(z).val()});
        return outcome;
    }

    /// Return the outcome of posting the relation \a relate builds over \a d with MiniModel.
    template <class Relate>
    BoundsOutcome
    native_relation(const BoundsDomains& d, Relate relate) {
        auto root = std::make_unique<NativeBounds>(d);
        root->z = root->x;
        try {
            const LinIntExpr x(root->x), y(root->y);
            rel(*root, relate(x, y));
        } catch (const Gecode::Exception& error) {
            return native_rejection(error);
        }
        branch(*root, IntVarArgs({root->x, root->y}), INT_VAR_NONE(), INT_VAL_MIN());
        BoundsOutcome outcome;
        DFS<NativeBounds> search(root.get());
        while (std::unique_ptr<NativeBounds> solution{search.next()})
            outcome.solutions.insert({solution->x.val(), solution->y.val()});
        return outcome;
    }

    /// Return the outcome of posting the relation \a relate builds over \a d with Model.
    template <class Relate>
    BoundsOutcome
    model_relation(const BoundsDomains& d, ModelCompileLevel level, Relate relate) {
        Gecode::Model model;
        const IntRef x = model.int_var(d.x_min, d.x_max), y = model.int_var(d.y_min, d.y_max);
        const Gecode::Model::IntExpr ex(x), ey(y);
        try {
            rel(model, relate(ex, ey));
        } catch (const Gecode::Exception&) {
            return {true, {}};
        }
        branch(model, {x, y}, INT_VAR_NONE(), INT_VAL_MIN());
        const std::unique_ptr<ModelSpace> root = model.compile(level).root();
        BoundsOutcome outcome;
        DFS<ModelSpace> search(root.get());
        while (std::unique_ptr<ModelSpace> solution{search.next()})
            outcome.solutions.insert({solution->var(x).val(), solution->var(y).val()});
        return outcome;
    }

    class ExpressionBoundsParity : public Test::Base {
        /**
         * Whether Model and MiniModel agree on \a build over \a d for every
         * use and compile level, reporting a mismatch under \a name.
         */
        template <class Build>
        bool
        agree(const char* name, const BoundsDomains& d, Build build) {
            for (BoundsUse use : {BoundsUse::Materialize, BoundsUse::Minimize}) {
                const BoundsOutcome native = native_bounds(d, use, build);
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                    BoundsOutcome model;
                    try {
                        model = model_bounds(d, use, level, build);
                    } catch (const std::exception& error) {
                        olog << ind(2) << name << ": compile rejected: " << error.what() << '\n';
                        return false;
                    }
                    if (model != native) {
                        olog << ind(2) << name << (use == BoundsUse::Minimize ? " (minimize)" : " (expr)") << ": Model "
                             << (model.rejected ? "rejects" : "accepts") << " with " << model.solutions.size()
                             << " solutions, MiniModel " << (native.rejected ? "rejects" : "accepts") << " with "
                             << native.solutions.size() << '\n';
                        return false;
                    }
                }
            }
            return true;
        }

        /**
         * Whether Model and MiniModel agree on the relation \a relate builds
         * over \a d at every compile level, reporting a mismatch under \a name.
         */
        template <class Relate>
        bool
        agree_relation(const char* name, const BoundsDomains& d, Relate relate) {
            const BoundsOutcome native = native_relation(d, relate);
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                BoundsOutcome model;
                try {
                    model = model_relation(d, level, relate);
                } catch (const std::exception& error) {
                    olog << ind(2) << name << ": compile rejected: " << error.what() << '\n';
                    return false;
                }
                if (model != native || native.solutions.empty()) {
                    olog << ind(2) << name << " (rel): Model " << (model.rejected ? "rejects" : "accepts") << " with "
                         << model.solutions.size() << " solutions, MiniModel "
                         << (native.rejected ? "rejects" : "accepts") << " with " << native.solutions.size() << '\n';
                    return false;
                }
            }
            return true;
        }

        /// Like agree, but MiniModel must also find a solution.
        template <class Build>
        bool
        agree_feasible(const char* name, const BoundsDomains& d, Build build) {
            for (BoundsUse use : {BoundsUse::Materialize, BoundsUse::Minimize})
                if (native_bounds(d, use, build).solutions.empty()) {
                    olog << ind(2) << name << ": MiniModel has no solution\n";
                    return false;
                }
            return agree(name, d, build);
        }

    public:
        ExpressionBoundsParity() : Test::Base("Model::Compile::Legalize::Expression::BoundsParity") {}
        bool
        run() override {
            constexpr int top = Int::Limits::max;
            const BoundsDomains high = {top - 2, top, 0, 2}, low = {-top, -top + 2, -2, 0};
            const BoundsDomains both_high = {top - 1, top, top - 1, top}, lowest = {-top, -top, 1, 1};
            const bool agreements[] = {
                agree("sum", high, [](const auto& x, const auto& y) { return x + y; }),
                agree("negated sum", low, [](const auto& x, const auto& y) { return x + y; }),
                agree("both high", both_high, [](const auto& x, const auto& y) { return x + y; }),
                agree("weighted", high, [](const auto& x, const auto& y) { return x - 2 * y + 1; }),
                agree("cancelling", high, [](const auto& x, const auto& y) { return x + y - top; }),
                agree("constant", high, [](const auto& x, const auto&) { return x + top + top; }),
                agree("abs", low, [](const auto& x, const auto& y) { return abs(x + y); }),
                agree("min", high, [](const auto& x, const auto& y) { return min(x + y, y + top - 1); }),
                agree("max", low, [](const auto& x, const auto& y) { return max(x + y, y - top + 1); }),
                agree("product", high, [](const auto& x, const auto& y) { return (x + y) * (y - 1); }),
                agree("square", {top - 1, top, 0, 1}, [](const auto& x, const auto& y) { return sqr(x - y); }),
                agree("abs constant", high, [](const auto& x, const auto&) { return abs(x + top + top); }),
                agree("abs cancelling", high, [](const auto& x, const auto&) { return abs(x + top + top - top); }),
                agree("min constant", high, [](const auto& x, const auto& y) { return min(x + top + top, y); }),
                agree("max constant", low, [](const auto& x, const auto& y) { return max(x - top - top, y); }),
                agree("product constant", high, [](const auto& x, const auto& y) { return (x + top + top) * y; }),
                agree("sum constant", high, [](const auto& x, const auto& y) { return abs(y) + (x + top + top); }),
                agree("sum cancelling", high,
                      [](const auto& x, const auto& y) { return abs(y) + (x + top + top) + (y - top); }),
                agree_feasible("nested sum", lowest, [](const auto& x, const auto& y) { return abs(y) + 2 * x + top; }),
                agree_feasible("nested sum constant", lowest,
                               [](const auto& x, const auto& y) { return abs(y) + (2 * x + top + top) - top; }),
                agree_relation(
                    "nested sum relation", lowest,
                    [](const auto& x, const auto& y) { return abs(y) + (2 * x + top + top) == y + top + top + 2 * x; }),
                agree_relation("shared sum on both sides", {0, 0, 1, 1},
                               [](const auto& x, const auto& y) {
                                   const auto s = abs(y) + top * x;
                                   const auto t = s + s;
                                   return t == t;
                               }),
                agree_relation("cancelling across sides", {0, 0, 1, 1},
                               [](const auto& x, const auto& y) {
                                   const auto s = abs(y) + top * x;
                                   return s + s + y == s + s + 1;
                               }),
                agree("zero times compound", {-2, 2, 1, 1},
                      [](const auto& x, const auto&) { return 0 * abs(2 * (x + top) - top - top); }),
                agree("zero times compound plus", {-2, 2, 1, 1},
                      [](const auto& x, const auto& y) { return y + 0 * abs(2 * (x + top) - top - top); }),
                agree("zero weight in sum", {-2, 2, 1, 1},
                      [](const auto& x, const auto& y) {
                          using Expr = std::decay_t<decltype(x)>;
                          const Expr wide = abs(2 * (x + top) - top - top);
                          if constexpr (std::is_same_v<Expr, LinIntExpr>)
                              return 0 * wide + 1 * y;
                          else
                              return sum(IntArgs({0, 1}), Gecode::Model::IntExprArgs({wide, y}));
                      }),
                agree("scaled constant", {-2, 2, 1, 1},
                      [](const auto& x, const auto& y) { return abs(y) + 2 * (x + top) - top - top; }),
                agree("scaled shared sum", {0, 0, 1, 1},
                      [](const auto& x, const auto& y) {
                          const auto s = abs(y) + x;
                          return top * (2 * s) - top * s;
                      }),
                agree("scaled flat constant", {-2, 2, 1, 1},
                      [](const auto& x, const auto&) { return 2 * (x + top) - x - top - top; }),
            };
            return std::ranges::all_of(agreements, std::identity());
        }
    } expression_bounds_parity;

    /**
     * Whether \a post, given integers x, y and z over \a min..\a max and
     * Booleans b0 and b1 of a fresh model, throws ModelLimitExceeded, leaves
     * the model unchanged, and lets it compile to a root at O0 and O1.
     * Failures are reported under \a name.
     */
    template <class Post>
    bool
    rejects_at_posting(const char* name, int min, int max, Post post) {
        Gecode::Model model;
        const IntRef x = model.int_var(min, max), y = model.int_var(min, max), z = model.int_var(min, max);
        const BoolRef b0 = model.bool_var(), b1 = model.bool_var();
        const std::size_t operations = model.operation_count();
        try {
            post(model, Gecode::Model::IntExpr(x), Gecode::Model::IntExpr(y), Gecode::Model::IntExpr(z), as_int(b0),
                 as_int(b1));
            olog << ind(2) << name << ": accepted\n";
            return false;
        } catch (const ModelLimitExceeded&) {
            // Expected
        }
        if (model.operation_count() != operations) {
            olog << ind(2) << name << ": rejection changed the model\n";
            return false;
        }
        for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic})
            if (model.compile(level).root()->status() == SS_FAILED)
                return false;
        return true;
    }

    /// Whether \a model compiles to a root with a solution at O0 and O1.
    bool
    solvable_at_o0_and_o1(const Gecode::Model& model) {
        for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
            const std::unique_ptr<ModelSpace> root = model.compile(level).root();
            DFS<ModelSpace> search(root.get());
            if (std::unique_ptr<ModelSpace>(search.next()) == nullptr)
                return false;
        }
        return true;
    }

    class ExpressionBoundsRejection : public Test::Base {
    public:
        ExpressionBoundsRejection() : Test::Base("Model::Compile::Legalize::Expression::BoundsParity::Rejection") {}
        bool
        run() override {
            using Expr = Gecode::Model::IntExpr;
            constexpr int top = Int::Limits::max;
            // Linears that MiniModel rejects when posting and that the native
            // linear propagators would otherwise reject at the root.
            const bool rejections[] = {
                rejects_at_posting(
                    "cached sum", 0, 0,
                    [](Gecode::Model& m, const Expr& x, const Expr&, const Expr&, const Expr&, const Expr&) {
                        const Expr s = abs(x) + top;
                        const Expr q = top * s, r = -top * s;
                        rel(m, abs(s) == top * q + top * r + top);
                    }),
                rejects_at_posting("precision", -top, top,
                                   [](Gecode::Model& m, const Expr& x, const Expr& y, const Expr& z, const Expr&,
                                      const Expr&) { rel(m, top * x + (top - 1) * y + (top - 2) * z == 0); }),
                rejects_at_posting("precision expr", -top, top,
                                   [](Gecode::Model& m, const Expr& x, const Expr& y, const Expr& z, const Expr&,
                                      const Expr&) { (void)expr(m, top * x + (top - 1) * y + (top - 2) * z); }),
                rejects_at_posting("precision operand", -top, top,
                                   [](Gecode::Model& m, const Expr& x, const Expr& y, const Expr& z, const Expr&,
                                      const Expr&) { (void)expr(m, abs(top * x + (top - 1) * y + (top - 2) * z)); }),
                rejects_at_posting("precision with auxiliaries", -top, top,
                                   [](Gecode::Model& m, const Expr& x, const Expr& y, const Expr& z, const Expr&,
                                      const Expr&) { rel(m, top * abs(x) - (top - 1) * abs(y) + (top - 2) * z == 0); }),
                rejects_at_posting("Boolean", 0, 1,
                                   [](Gecode::Model& m, const Expr&, const Expr&, const Expr&, const Expr& b0,
                                      const Expr& b1) { rel(m, top * b0 + top * b1 == 0); }),
                rejects_at_posting("Boolean expr", 0, 1,
                                   [](Gecode::Model& m, const Expr&, const Expr&, const Expr&, const Expr& b0,
                                      const Expr& b1) { (void)expr(m, top * b0 + top * b1); }),
                rejects_at_posting("Boolean and integer", 0, 1,
                                   [](Gecode::Model& m, const Expr& x, const Expr&, const Expr&, const Expr& b0,
                                      const Expr& b1) { rel(m, top * b0 + top * b1 + x == 0); }),
                rejects_at_posting("assigned merged coefficient", 1, 1,
                                   [](Gecode::Model& m, const Expr& x, const Expr& y, const Expr&, const Expr&,
                                      const Expr&) { rel(m, abs(x) - top * y - y == 0); }),
                rejects_at_posting("repeated variable", 0, 1,
                                   [](Gecode::Model& m, const Expr& x, const Expr&, const Expr&, const Expr&,
                                      const Expr&) { rel(m, top * x + top * x - top * x == 0); }),
            };
            if (!std::ranges::all_of(rejections, std::identity()))
                return false;
            // A Boolean linear with a wide right side posts as an integer linear.
            for (IntRelType relation : {IRT_LQ, IRT_GQ, IRT_EQ}) {
                Gecode::Model model;
                const BoolRef b0 = model.bool_var(), b1 = model.bool_var();
                const IntRef y = model.int_var(-top, top);
                const Gecode::Model::IntExpr difference = as_int(b0) - as_int(b1);
                if (relation == IRT_LQ)
                    rel(model, difference <= y);
                else if (relation == IRT_GQ)
                    rel(model, difference >= y);
                else
                    rel(model, difference == y);
                if (!solvable_at_o0_and_o1(model)) {
                    olog << ind(2) << "wide Boolean relation fails\n";
                    return false;
                }
            }
            return true;
        }
    } expression_bounds_rejection;

    /// Operators of the differential expression-bounds test
    enum class DiffOp { X, Y, Constant, Add, Subtract, Negate, Scale, Abs, Min, Max, Times };

    /**
     * A node of a differential test expression. Operands index earlier
     * nodes, so one node can be used several times; \a value is the constant
     * or the scale factor.
     */
    struct DiffNode {
        DiffOp op;
        int left = 0, right = 0, value = 0;
    };

    /// A differential test expression, rooted at its last node
    using DiffExpression = std::vector<DiffNode>;

    /// Return which nodes of \a nodes the root reaches.
    std::vector<bool>
    reachable_nodes(const DiffExpression& nodes) {
        std::vector<bool> reachable(nodes.size(), false);
        reachable.back() = true;
        for (std::size_t i = nodes.size(); i-- > 0;) {
            const DiffOp op = nodes[i].op;
            if (!reachable[i] || op == DiffOp::X || op == DiffOp::Y || op == DiffOp::Constant)
                continue;
            reachable[nodes[i].left] = true;
            if (op != DiffOp::Negate && op != DiffOp::Scale && op != DiffOp::Abs)
                reachable[nodes[i].right] = true;
        }
        return reachable;
    }

    /**
     * Return the values of the nodes of \a nodes over \a x and \a y, the
     * root last, sharing reused nodes. Nodes that the root does not reach
     * are zero, as Model rejects an integer overflow already while building.
     */
    template <class Expr>
    std::vector<Expr>
    build_expression(const DiffExpression& nodes, const Expr& x, const Expr& y) {
        const std::vector<bool> reachable = reachable_nodes(nodes);
        std::vector<Expr> values;
        values.reserve(nodes.size());
        for (std::size_t i = 0; i < nodes.size(); ++i) {
            const DiffNode& node = nodes[i];
            if (!reachable[i]) {
                values.push_back(Expr(0));
                continue;
            }
            switch (node.op) {
            case DiffOp::X:
                values.push_back(x);
                break;
            case DiffOp::Y:
                values.push_back(y);
                break;
            case DiffOp::Constant:
                values.push_back(Expr(node.value));
                break;
            case DiffOp::Add:
                values.push_back(values[node.left] + values[node.right]);
                break;
            case DiffOp::Subtract:
                values.push_back(values[node.left] - values[node.right]);
                break;
            case DiffOp::Negate:
                values.push_back(-values[node.left]);
                break;
            case DiffOp::Scale:
                values.push_back(node.value * values[node.left]);
                break;
            case DiffOp::Abs:
                values.push_back(abs(values[node.left]));
                break;
            case DiffOp::Min:
                values.push_back(min(values[node.left], values[node.right]));
                break;
            case DiffOp::Max:
                values.push_back(max(values[node.left], values[node.right]));
                break;
            case DiffOp::Times:
                values.push_back(values[node.left] * values[node.right]);
                break;
            }
        }
        return values;
    }

    /// Whether \a op is posted as a variable of the enclosing linear.
    bool
    nonlinear(DiffOp op) {
        return op == DiffOp::Abs || op == DiffOp::Min || op == DiffOp::Max || op == DiffOp::Times;
    }

    /// Saturation bound of the differential B3 predicate, 2^63.
    constexpr std::uint64_t diff_limit = std::uint64_t{1} << 63;

    std::uint64_t
    diff_add(std::uint64_t a, std::uint64_t b) {
        return a >= diff_limit - std::min(b, diff_limit) ? diff_limit : a + b;
    }

    std::uint64_t
    diff_multiply(std::uint64_t a, std::uint64_t b) {
        return (a != 0 && b > diff_limit / a) ? diff_limit : std::min(a * b, diff_limit);
    }

    /**
     * The raw coefficient sums of the views of one linear, keyed by -1 for
     * x, -2 for y and the node index for a nonlinear operand.
     */
    struct DiffLinear {
        std::map<int, std::pair<std::uint64_t, std::uint64_t>> views;
        std::uint64_t constant_positive = 0, constant_negative = 0;
    };

    /// Add \a multiplier to the \a negative or positive sum of view \a key of \a linear.
    void
    add_diff_view(DiffLinear& linear, int key, bool negative, std::uint64_t multiplier) {
        auto& view = linear.views[key];
        std::uint64_t& sum = negative ? view.second : view.first;
        sum = diff_add(sum, multiplier);
    }

    /**
     * Add node \a index of \a nodes to \a linear, reached by a path whose
     * multiplier has magnitude \a multiplier and is \a negative or not.
     */
    void
    collect_diff_linear(const DiffExpression& nodes, int index, bool negative, std::uint64_t multiplier,
                        DiffLinear& linear) {
        const DiffNode& node = nodes[index];
        switch (node.op) {
        case DiffOp::X:
            add_diff_view(linear, -1, negative, multiplier);
            break;
        case DiffOp::Y:
            add_diff_view(linear, -2, negative, multiplier);
            break;
        case DiffOp::Constant: {
            const bool down = negative != (node.value < 0);
            const auto magnitude =
                diff_multiply(multiplier, static_cast<std::uint64_t>(std::abs(static_cast<long long>(node.value))));
            (down ? linear.constant_negative : linear.constant_positive) =
                diff_add(down ? linear.constant_negative : linear.constant_positive, magnitude);
            break;
        }
        case DiffOp::Add:
            collect_diff_linear(nodes, node.left, negative, multiplier, linear);
            collect_diff_linear(nodes, node.right, negative, multiplier, linear);
            break;
        case DiffOp::Subtract:
            collect_diff_linear(nodes, node.left, negative, multiplier, linear);
            collect_diff_linear(nodes, node.right, !negative, multiplier, linear);
            break;
        case DiffOp::Negate:
            collect_diff_linear(nodes, node.left, !negative, multiplier, linear);
            break;
        case DiffOp::Scale:
            collect_diff_linear(
                nodes, node.left, negative != (node.value < 0),
                diff_multiply(multiplier, static_cast<std::uint64_t>(std::abs(static_cast<long long>(node.value)))),
                linear);
            break;
        default:
            add_diff_view(linear, index, negative, multiplier);
            break;
        }
    }

    /**
     * Whether \a linear, with an extra fresh result when \a fresh is set,
     * breaks one of the conservative B3 bounds of Model: an unassigned view
     * whose positive or negative raw coefficients sum beyond the integer
     * limit, an assigned view whose merged coefficient is beyond it, or a
     * magnitude sum beyond the long long range. The native
     * precision check can count one unassigned view twice, so the sum
     * includes the largest merged view once more. A constant beyond the
     * integer limits is rejected too, which MiniModel skips only when an
     * earlier operand has already failed the space.
     */
    bool
    breaks_b3(const DiffLinear& linear, bool fresh, const BoundsDomains& d) {
        const auto limit = static_cast<std::uint64_t>(Int::Limits::max);
        const auto x_magnitude = static_cast<std::uint64_t>(std::max(-d.x_min, d.x_max));
        const auto y_magnitude = static_cast<std::uint64_t>(std::max(-d.y_min, d.y_max));
        std::uint64_t size = fresh ? limit : 0;
        std::uint64_t largest = size;
        const std::uint64_t positive = linear.constant_positive, negative = linear.constant_negative;
        const std::uint64_t constant = positive > negative ? positive - negative : negative - positive;
        if (constant > limit)
            return true;
        size = diff_add(size, constant);
        for (const auto& [key, view] : linear.views) {
            const bool assigned = (key == -1 && d.x_min == d.x_max) || (key == -2 && d.y_min == d.y_max);
            const std::uint64_t merged = view.first > view.second ? view.first - view.second : view.second - view.first;
            if (assigned ? merged > limit : view.first > limit || view.second > limit)
                return true;
            const std::uint64_t magnitude = key == -1 ? x_magnitude : key == -2 ? y_magnitude : limit;
            size = diff_add(size, diff_multiply(diff_add(view.first, view.second), magnitude));
            if (!assigned)
                largest = std::max(largest, diff_multiply(merged, magnitude));
        }
        return diff_add(size, largest) > static_cast<std::uint64_t>(std::numeric_limits<long long>::max()) - 1;
    }

    /**
     * The uses of a differential test expression: the root materialized or
     * minimized, equal to y, or equal to a node that it shares.
     */
    enum class DiffUse { Materialize, Minimize, Relation, SharedRelation };

    /**
     * Return the node that the root of \a nodes, sample \a sample, equals in
     * a shared relation: the root itself or its first operand.
     */
    int
    shared_side(const DiffExpression& nodes, std::size_t sample) {
        const int root = static_cast<int>(nodes.size()) - 1;
        const DiffOp op = nodes[root].op;
        if (sample % 2 == 0 || op == DiffOp::X || op == DiffOp::Y || op == DiffOp::Constant)
            return root;
        return nodes[root].left;
    }

    /// Whether the root of \a nodes and node \a side are both constant.
    bool
    constant_relation(const DiffExpression& nodes, int side) {
        const int root = static_cast<int>(nodes.size()) - 1;
        DiffLinear linear;
        collect_diff_linear(nodes, root, false, 1, linear);
        collect_diff_linear(nodes, side, true, 1, linear);
        return linear.views.empty();
    }

    /**
     * Whether some linear that \a use of \a nodes posts breaks a B3 bound
     * over \a d: the top linear, minus y or node \a side for a relation, or
     * an operand of a nonlinear node that the root reaches.
     */
    bool
    posting_breaks_b3(const DiffExpression& nodes, DiffUse use, int side, const BoundsDomains& d) {
        const int root = static_cast<int>(nodes.size()) - 1;
        DiffLinear top;
        collect_diff_linear(nodes, root, false, 1, top);
        if (use == DiffUse::Relation)
            add_diff_view(top, -2, true, 1);
        if (use == DiffUse::SharedRelation)
            collect_diff_linear(nodes, side, true, 1, top);
        const bool relation = use == DiffUse::Relation || use == DiffUse::SharedRelation;
        if (breaks_b3(top, !relation, d))
            return true;
        const std::vector<bool> reachable = reachable_nodes(nodes);
        for (int i = 0; i <= root; ++i) {
            if (!reachable[i] || !nonlinear(nodes[i].op))
                continue;
            const int operands[] = {nodes[i].left, nodes[i].right};
            for (int j = 0; j < (nodes[i].op == DiffOp::Abs ? 1 : 2); ++j) {
                DiffLinear linear;
                collect_diff_linear(nodes, operands[j], false, 1, linear);
                if (breaks_b3(linear, true, d))
                    return true;
            }
        }
        return false;
    }

    /// Builds a differential test expression for MiniModel or Model.
    struct DiffBuild {
        const DiffExpression& nodes;
        template <class Expr>
        Expr
        operator()(const Expr& x, const Expr& y) const {
            return build_expression(nodes, x, y).back();
        }
    };

    /**
     * Builds the relation of a differential test expression to y, or to its
     * node \a side when that is not negative, sharing the nodes of both sides.
     */
    struct DiffRelation {
        const DiffExpression& nodes;
        int side;
        template <class Expr>
        auto
        operator()(const Expr& x, const Expr& y) const {
            const std::vector<Expr> values = build_expression(nodes, x, y);
            return values.back() == (side < 0 ? y : values[side]);
        }
    };

    /// Return a random operand among the \a size nodes, preferring recent ones so most samples nest.
    int
    random_operand(Gecode::Support::RandomGenerator& random, int size) {
        if (random(2) != 0)
            return size - 1 - random(std::min(size, 3));
        return random(size);
    }

    class ExpressionBoundsDifferential : public Test::Base {
        /// The cases where B3 fires and Model must reject.
        int b3_cases = 0;
        /// The cases compared.
        int cases = 0;

        /// Return a description of \a nodes for diagnostics.
        static std::string
        describe(const DiffExpression& nodes) {
            std::ostringstream out;
            for (std::size_t i = 0; i < nodes.size(); ++i)
                out << (i ? "; " : "") << i << '=' << static_cast<int>(nodes[i].op) << '(' << nodes[i].left << ','
                    << nodes[i].right << ',' << nodes[i].value << ')';
            return out.str();
        }

        /**
         * Whether Model agrees with MiniModel on \a nodes, sample \a sample,
         * over \a d for every use: the same rejection at posting unless B3 fires, when Model must
         * reject, and otherwise the same solutions at O0 and O1. Model need
         * not reject when only the native linear rejects after MiniModel
         * folded an operand, as Model does not fold it.
         */
        bool
        compare(const DiffExpression& nodes, std::size_t sample, const BoundsDomains& d) {
            const DiffBuild build{nodes};
            for (DiffUse use : {DiffUse::Materialize, DiffUse::Minimize, DiffUse::Relation, DiffUse::SharedRelation}) {
                ++cases;
                const int side = use == DiffUse::SharedRelation ? shared_side(nodes, sample) : -1;
                // Like the native rel, Model decides a relation between
                // constants even beyond the limits, where MiniModel rejects it.
                if (use == DiffUse::SharedRelation && constant_relation(nodes, side))
                    continue;
                const bool b3 = posting_breaks_b3(nodes, use, side, d);
                b3_cases += b3 ? 1 : 0;
                const bool relation = use == DiffUse::Relation || use == DiffUse::SharedRelation;
                const DiffRelation relate{nodes, side};
                const BoundsUse bounds_use = use == DiffUse::Minimize ? BoundsUse::Minimize : BoundsUse::Materialize;
                const BoundsOutcome native =
                    relation ? native_relation(d, relate) : native_bounds(d, bounds_use, build);
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                    BoundsOutcome model;
                    try {
                        model = relation ? model_relation(d, level, relate) : model_bounds(d, bounds_use, level, build);
                    } catch (const std::exception& error) {
                        olog << ind(2) << describe(nodes) << ": compile or root threw: " << error.what() << '\n';
                        return false;
                    }
                    if (b3 ? model.rejected : model == native || (native.native_linear && !model.rejected))
                        continue;
                    olog << ind(2) << describe(nodes) << " use " << static_cast<int>(use) << " over [" << d.x_min << ','
                         << d.x_max << "]x[" << d.y_min << ',' << d.y_max << "]: Model "
                         << (model.rejected ? "rejects" : "accepts") << " with " << model.solutions.size()
                         << ", MiniModel " << (native.rejected ? "rejects" : "accepts") << " with "
                         << native.solutions.size() << (b3 ? " (B3)" : "") << '\n';
                    return false;
                }
            }
            return true;
        }

    public:
        ExpressionBoundsDifferential()
            : Test::Base("Model::Compile::Legalize::Expression::BoundsParity::Differential") {}
        bool
        run() override {
            constexpr int top = Int::Limits::max;
            const std::pair<int, int> ranges[] = {{top - 1, top}, {-top, -top + 1}, {0, 2}, {1, 1}};
            const int constants[] = {0, 1, -1, top - 1, top, -top};
            const int factors[] = {1, 2, -1, top};
            const DiffOp unary[] = {DiffOp::Negate, DiffOp::Abs};
            const DiffOp binary[] = {DiffOp::Add, DiffOp::Subtract, DiffOp::Min, DiffOp::Max, DiffOp::Times};
            // The leaves, shared as the first nodes of every expression.
            DiffExpression leaves = {{DiffOp::X}, {DiffOp::Y}};
            for (int c : constants)
                leaves.push_back({DiffOp::Constant, 0, 0, c});
            const int leaf_count = static_cast<int>(leaves.size());
            std::vector<DiffExpression> expressions;
            // Every expression of at most one operator over the leaves.
            for (int a = 0; a < leaf_count; ++a) {
                expressions.push_back(leaves);
                expressions.back().push_back(leaves[a]);
                for (DiffOp op : unary) {
                    expressions.push_back(leaves);
                    expressions.back().push_back({op, a});
                }
                for (int k : factors) {
                    expressions.push_back(leaves);
                    expressions.back().push_back({DiffOp::Scale, a, 0, k});
                }
                for (int b = 0; b < leaf_count; ++b)
                    for (DiffOp op : binary) {
                        expressions.push_back(leaves);
                        expressions.back().push_back({op, a, b});
                    }
            }
            const std::size_t exhaustive = expressions.size();
            // Seeded samples of two to five operators that reuse nodes.
            Gecode::Support::RandomGenerator random(4680);
            for (int sample = 0; sample < 1500; ++sample) {
                DiffExpression nodes = leaves;
                const int operators = 2 + random(4);
                for (int i = 0; i < operators; ++i) {
                    const int size = static_cast<int>(nodes.size());
                    const int kind = random(4);
                    if (kind == 0) {
                        nodes.push_back({unary[random(2)], random_operand(random, size)});
                    } else if (kind == 1) {
                        nodes.push_back({DiffOp::Scale, random_operand(random, size), 0, factors[random(4)]});
                    } else {
                        const DiffOp op = binary[random(5)];
                        const int left = random_operand(random, size);
                        nodes.push_back({op, left, random_operand(random, size)});
                    }
                }
                expressions.push_back(std::move(nodes));
            }
            for (std::size_t i = 0; i < expressions.size(); ++i) {
                // Exhaustive cases cycle through the domain pairs; samples draw them.
                const std::size_t pair = i < exhaustive ? i % 16 : static_cast<std::size_t>(random(16));
                const auto [x_min, x_max] = ranges[pair % 4];
                const auto [y_min, y_max] = ranges[pair / 4];
                if (!compare(expressions[i], i, {x_min, x_max, y_min, y_max}))
                    return false;
            }
            // A sum s = abs(a) + k*b used twice, t = s + s, related to itself
            // and to s, so that coefficients cancel across the sides.
            for (int a = 0; a < 2; ++a)
                for (int b = 0; b < 2; ++b)
                    for (int k : {2, top}) {
                        DiffExpression nodes = leaves;
                        nodes.push_back({DiffOp::Abs, a});
                        nodes.push_back({DiffOp::Scale, b, 0, k});
                        nodes.push_back({DiffOp::Add, leaf_count, leaf_count + 1});
                        nodes.push_back({DiffOp::Add, leaf_count + 2, leaf_count + 2});
                        for (std::size_t pair = 0; pair < 16; ++pair)
                            for (std::size_t side = 0; side < 2; ++side) {
                                const auto [x_min, x_max] = ranges[pair % 4];
                                const auto [y_min, y_max] = ranges[pair / 4];
                                if (!compare(nodes, side, {x_min, x_max, y_min, y_max}))
                                    return false;
                            }
                    }
            olog << ind(2) << cases << " cases, " << b3_cases << " where B3 rejects\n";
            return b3_cases > 0;
        }
    } expression_bounds_differential;

}} // namespace Test::Model

// STATISTICS: test-model-compile
