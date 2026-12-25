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

/*
 * Integer posting tests: integer relations, arithmetic, Boolean
 * clauses and order constraints.
 */

#include <gecode/model.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::Inspector;
    using ModelSupport::order_levels;
    using ModelSupport::rejects;
    using ModelSupport::solution_count;
    using ModelSupport::solutions;

    class IntegerMultiplication : public Test::Base {
    public:
        IntegerMultiplication() : Test::Base("Model::Posting::Arithmetic::Multiplication") {}
        bool
        run() override {
            Gecode::Model model;
            auto result = model.int_var(-9, 9);
            auto auxiliary = model.int_aux(-9, 9);
            mult(model, -3, auxiliary, result, IPL_DOM);
            mult(model, result, 1, -6);
            rel(model, auxiliary == 2);
            auto root = model.compile(ModelCompileLevel::Direct).root();
            return root->status() != SS_FAILED && root->var(result).assigned() && root->var(result).val() == -6 &&
                   rejects<ModelInvalidArgument>(model, [&] { mult(model, result + 1, auxiliary, result); }) &&
                   rejects<Int::OutOfLimits>(model, [&] { mult(model, Int::Limits::max + 1, auxiliary, result); });
        }
    } integer_multiplication;

    class IntegerArithmeticOperands : public Test::Base {
    public:
        IntegerArithmeticOperands() : Test::Base("Model::Posting::Arithmetic::Operands") {}
        bool
        run() override {
            Gecode::Model model;
            auto retained = model.int_var(2, 2);
            auto auxiliary = model.int_aux(4, 4);
            const Gecode::Model::IntExpr rejected[] = {
                abs(Gecode::Model::IntExpr(retained)),
                sum(IntArgs({1, 2}), std::vector<Gecode::Model::IntExpr>{retained})};
            for (const auto& expression : rejected) {
                for (unsigned int position = 0; position < 3; position++) {
                    Gecode::Model::IntExpr operands[] = {retained, 2, auxiliary};
                    operands[position] = expression;
                    if (!rejects<Exception>(model, [&] { mult(model, operands[0], operands[1], operands[2]); }))
                        return false;
                }
                for (unsigned int position = 0; position < 2; position++) {
                    Gecode::Model::IntExpr operands[] = {retained, 2};
                    operands[position] = expression;
                    if (!rejects<Exception>(model, [&] { abs(model, operands[0], operands[1]); }))
                        return false;
                }
            }
            Gecode::Model child = model;
            mult(child, retained, 2, auxiliary);
            abs(child, -4, auxiliary);
            auto readable = child.keep(auxiliary);
            auto root = child.compile(ModelCompileLevel::Direct).root();
            return root->status() == SS_SOLVED && root->var(retained).val() == 2 && root->var(readable).val() == 4;
        }
    } integer_arithmetic_operands;

    /**
     * The native-style arithmetic postings and the expression functions
     * resolve beside MiniModel and the driver, and fix the native results.
     */
    class IntegerArithmeticPostings : public Test::Base {
    public:
        IntegerArithmeticPostings() : Test::Base("Model::Posting::Arithmetic::Postings") {}
        bool
        run() override {
            Gecode::Model model;
            const IntRef x = model.int_var(7, 7);
            const auto two = model.int_aux(2, 2);
            const auto results = model.int_vars(8, -50, 50);
            div(model, x, 2, results[0]);
            mod(model, x, two, results[1], IPL_DOM);
            divmod(model, x, two, results[2], results[3]);
            sqr(model, -3, results[4]);
            sqrt(model, x, results[5], IPL_DOM);
            pow(model, two, 5, results[6]);
            nroot(model, 27, 3, results[7]);
            const BoolRef flag = model.bool_var(1, 1);
            const auto expressions = model.int_vars(6, -50, 50);
            rel(model, expressions[0] == x * two / 3 + x % two);
            rel(model, expressions[1] == abs(-x) + sqr(two));
            rel(model, expressions[2] == sqrt(x) + pow(two, 3) + nroot(x, 2));
            rel(model, expressions[3] == min(x, two) + max(x, two));
            const auto minus = model.int_aux(-1, -1);
            rel(model, expressions[4] == min({x, two, minus}) + max({x, two, minus}));
            rel(model, expressions[5] == ite(flag, x, two));
            const auto root = model.compile(ModelCompileLevel::Basic).root();
            if (root->status() != SS_SOLVED)
                return false;
            const int posted[] = {3, 1, 3, 1, 9, 2, 32, 3};
            for (int i = 0; i < 8; i++)
                if (root->var(results[i]).val() != posted[i])
                    return false;
            const int expressed[] = {5, 11, 12, 9, 6, 7};
            for (int i = 0; i < 6; i++)
                if (root->var(expressions[i]).val() != expressed[i])
                    return false;
            return rejects<Int::OutOfLimits>(model, [&] { pow(model, x, -1, results[0]); }) &&
                   rejects<Int::OutOfLimits>(model, [&] { nroot(model, x, 0, results[0]); });
        }
    } integer_arithmetic_postings;

    class IntegerAbsolute : public Test::Base {
    public:
        IntegerAbsolute() : Test::Base("Model::Posting::Arithmetic::Absolute") {}
        bool
        run() override {
            Gecode::Model model;
            auto input = model.int_aux(-3, 3);
            auto result = model.int_var(0, 3);
            auto auxiliary_result = model.int_aux(0, 3);
            abs(model, input, result, IPL_DOM);
            abs(model, -3, result);
            abs(model, input, 3);
            abs(model, result, auxiliary_result);
            rel(model, input == -3);
            rel(model, auxiliary_result == 3);
            auto root = model.compile(ModelCompileLevel::Direct).root();
            return root->status() != SS_FAILED && root->var(result).assigned() && root->var(result).val() == 3 &&
                   rejects<ModelInvalidArgument>(model, [&] { abs(model, input + 1, result); }) &&
                   rejects<ModelInvalidArgument>(model, [&] { abs(model, input, result + 1); }) &&
                   rejects<Int::OutOfLimits>(model, [&] { abs(model, Int::Limits::max + 1, result); });
        }
    } integer_absolute;

    /// A relation code that a posting does not document is rejected.
    class NativeRelationForms : public Test::Base {
    public:
        NativeRelationForms() : Test::Base("Model::Posting::Int::NativeRelationForms") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.bool_vars(2);
            const bool rejected = rejects<Int::UnknownRelation>(model, [&] { rel(model, x, IRT_EQ); });
#ifdef GECODE_HAS_SET_VARS
            auto a = model.set_var(IntSet(1, 1), IntSet(1, 1));
            auto b = model.set_var(IntSet(2, 2), IntSet(2, 2));
            return rejected && rejects<Set::UnknownRelation>(
                                   model, [&] { rel(model, Gecode::Model::SetExprArgs{a, b}, SRT_DISJOINT); });
#else
            return rejected;
#endif
        }
    } native_relation_forms;

    class CountGlobalSharedInputs : public Test::Base {
    public:
        CountGlobalSharedInputs() : Test::Base("Model::Posting::Int::CountGlobalSharedInputs") {}
        bool
        run() override {
            for (ModelCompileLevel level : order_levels) {
                Gecode::Model model;
                IntRef first = model.int_var(0, 1);
                IntRef second = model.int_var(0, 1);
                // A minimized community edge pair repeats both endpoint variables.
                count(model, {first, second, first, second}, IntSetArgs({IntSet(2, 2), IntSet(2, 2)}), IntArgs({0, 1}));
                branch(model, {first, second}, INT_VAR_NONE(), INT_VAL_MIN());
                if (solutions(model.compile(level).root().release()) != 2)
                    return false;
            }
            return true;
        }
    } count_global_shared_inputs;

    /// Native integer variables, each with domain min..max
    class NativeIntSpace : public Space {
    public:
        IntVarArray x;
        NativeIntSpace(int n, int min, int max) : x(*this, n, min, max) {}
        NativeIntSpace(NativeIntSpace& other) : Space(other) {
            x.update(*this, other.x);
        }
        Space*
        copy() override {
            return new NativeIntSpace(*this);
        }
    };

    /// Return the number of solutions of \a root over all its variables
    unsigned int
    native_solution_count(std::unique_ptr<NativeIntSpace> root) {
        branch(*root, root->x, INT_VAR_NONE(), INT_VAL_MIN());
        DFS<NativeIntSpace> search(root.get());
        unsigned int count = 0;
        while (std::unique_ptr<NativeIntSpace> solution{search.next()})
            ++count;
        return count;
    }

    /// Return the number of solutions of \a m over the variables \a x
    unsigned int
    model_solution_count(Gecode::Model& m, const IntRefArray& x, ModelCompileLevel level) {
        branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
        return solution_count(m.compile(level));
    }

    /**
     * Count with unsorted and repeated values and a cardinality set with a
     * hole gives the solutions of native count, and leaves a model unchanged
     * when it throws.
     */
    class IntNativeShapes : public Test::Base {
    public:
        IntNativeShapes() : Test::Base("Model::Posting::Int::NativeShapes") {}
        bool
        run() override {
            const IntArgs values({2, 0, 2});
            const IntSetArgs sets({IntSet({0, 2}), IntSet(0, 3), IntSet(0, 1)});
            for (ModelCompileLevel level : order_levels) {
                {
                    Gecode::Model m;
                    auto x = m.int_vars(3, 0, 3);
                    count(m, x, sets, values);
                    auto native = std::make_unique<NativeIntSpace>(3, 0, 3);
                    count(*native, native->x, sets, values);
                    if (!check(model_solution_count(m, x, level) == native_solution_count(std::move(native)),
                               "count(Model,cardinality sets) solutions"))
                        return false;
                }
                {
                    Gecode::Model m;
                    auto x = m.int_vars(6, 0, 3);
                    count(m, {x[0], x[1], x[2]}, {x[3], x[4], x[5]}, values);
                    auto native = std::make_unique<NativeIntSpace>(6, 0, 3);
                    count(*native, native->x.slice(0, 1, 3), native->x.slice(3, 1, 3), values);
                    if (!check(model_solution_count(m, x, level) == native_solution_count(std::move(native)),
                               "count(Model,cardinalities) solutions"))
                        return false;
                }
            }
            Gecode::Model m, foreign;
            auto x = m.int_vars(2, 0, 1);
            const IntRef own = m.int_var(0, 2), other = foreign.int_var(0, 2);
            return check(rejects<ModelInvalidHandle>(
                             m, [&] { count(m, x, Gecode::Model::IntExprArgs({own, other}), IntArgs({0, 0})); }),
                         "count(Model) foreign rollback") &&
                   check(rejects<Int::OutOfLimits>(
                             m, [&] { count(m, x, IntSetArgs({IntSet({0, 2})}), IntArgs({Int::Limits::max + 1})); }),
                         "count(Model) limit rollback");
        }
    } int_native_shapes;

    class AllDifferentExceptionSemantics : public Test::Base {
    public:
        AllDifferentExceptionSemantics() : Test::Base("Model::Posting::Int::AllDifferentExcept") {}
        bool
        run() override {
            {
                Gecode::Model model;
                auto x = model.int_vars(3, 0, 1);
                distinct(model, {x[0], x[1], x[2]}, IntSet());
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 0)
                    return false;
            }
            {
                Gecode::Model model;
                auto x = model.int_vars(3, 1, 2);
                distinct(model, {x[0], x[1], x[2]}, IntSet({1, 2}));
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                // Both exception values may repeat. Selecting either exception would
                // incorrectly remove witnesses from these eight assignments.
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 8)
                    return false;
            }
            // Auxiliary values and presences in a braced argument array.
            Gecode::Model model;
            auto x = model.int_aux(0, 0);
            auto y = model.int_var(0, 0);
            auto p = model.bool_aux(1, 1);
            auto q = model.bool_var();
            distinct(model, {{x, p}, {y, q}});
            branch(model, {q}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            return solutions(model.compile(ModelCompileLevel::Direct).root().release()) == 1 &&
                   rejects<ModelInvalidArgument>(model, [&] { distinct(model, {{x + 1, p}}); });
        }
    } all_different_exception_semantics;

    class LinearPosting : public Test::Base {
    public:
        LinearPosting() : Test::Base("Model::Posting::Int::Linear") {}
        bool
        run() override {
            {
                // A repeated term cancels: 2 x1 - x2 + x4 - x5 = 1 with x0 and x3 free.
                Gecode::Model model;
                auto x = model.int_vars(6, 0, 1);
                linear(model, IntArgs({1, 2, -1, 0, 1, -1, -1}), {x[0], x[1], x[2], x[3], x[4], x[5], x[0]}, IRT_EQ, 1);
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 16)
                    return false;
            }
            for (IntRelType relation : {IRT_EQ, IRT_NQ, IRT_LQ, IRT_LT, IRT_GQ, IRT_GR}) {
                Gecode::Model model;
                linear(model, IntArgs(), std::vector<IntRef>{}, relation, 0);
                std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Direct).root();
                const bool holds = (relation == IRT_EQ || relation == IRT_LQ || relation == IRT_GQ);
                if ((root->status() != SS_FAILED) != holds)
                    return false;
            }
            {
                Gecode::Model large;
                constexpr int count = 65536;
                auto variables = large.int_vars(count, 0, 1);
                IntArgs unit(count);
                for (int i = 0; i < count - 1; i++)
                    unit[i] = 1;
                unit[count - 1] = 0;
                linear(large, unit, variables, IRT_EQ, 0);
                branch(large, variables, INT_VAR_NONE(), INT_VAL_MIN());
                if (solutions(large.compile(ModelCompileLevel::Direct).root().release()) != 2 ||
                    solutions(large.compile(ModelCompileLevel::Basic).root().release()) != 2)
                    return false;
            }
            Gecode::Model invalid;
            IntRef variable = invalid.int_var(0, 1);
            Gecode::Model foreign;
            IntRef other = foreign.int_var(0, 1);
            if (!rejects<Exception>(invalid, [&] { linear(invalid, IntArgs({1, 1}), {variable}, IRT_EQ, 0); }) ||
                !rejects<Exception>(invalid, [&] { linear(invalid, IntArgs({1}), {other}, IRT_EQ, 0); }) ||
                !rejects<Exception>(invalid,
                                    [&] { linear(invalid, IntArgs({Int::Limits::max + 1}), {variable}, IRT_EQ, 0); }) ||
                !rejects<Exception>(
                    invalid,
                    [&] { linear(invalid, IntArgs({Int::Limits::max, 1}), {variable, variable}, IRT_EQ, 0); }) ||
                !rejects<Exception>(invalid,
                                    [&] { linear(invalid, IntArgs({1}), {variable}, IRT_EQ, Int::Limits::max + 1); }) ||
                !rejects<Exception>(
                    invalid, [&] { linear(invalid, IntArgs({1}), {variable}, static_cast<IntRelType>(99), 0); }) ||
                !rejects<Exception>(invalid, [&] {
                    linear(invalid, IntArgs({1}), {variable}, IRT_EQ, 0, static_cast<IntPropLevel>(16));
                }))
                return false;
            Gecode::Model copied(invalid);
            linear(copied, IntArgs({1}), {variable}, IRT_EQ, 0);
            return invalid.operation_count() == 0 && copied.operation_count() == 1;
        }
    } linear_posting;

    /// Each call must resolve to exactly one shape with MiniModel and the
    /// driver included; ambiguity fails to compile.
    [[maybe_unused]] void
    integer_rel_calls(Gecode::Model& model, Gecode::Model::Reify reification) {
        const auto x = model.int_vars(3, 0, 3);
        const IntAux aux = model.int_aux(0, 3);
        const BoolRef b = model.bool_var();
        rel(model, x[0], IRT_LQ, x[1]);
        rel(model, x[0], IRT_LQ, aux, IPL_DOM);
        rel(model, aux, IRT_NQ, 1);
        rel(model, x[0], IRT_EQ, 1, reification);
        rel(model, x[0], IRT_GR, x[1], reification, IPL_BND);
        rel(model, x[0] + 1 <= x[1]);
        rel(model, x, IRT_LQ, 2);
        rel(model, x, IRT_GQ, aux);
        rel(model, x, IRT_EQ, IPL_DOM);
        rel(model, b, IRT_EQ, 1);
        rel(model, b, IRT_EQ, b);
    }

    class SparseDomains : public Test::Base {
    public:
        SparseDomains() : Test::Base("Model::Posting::Int::SparseDomains") {}
        bool
        run() override {
            const IntSet domain({-3, 0, 1, 2, 7});
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                Gecode::Model model;
                std::vector<IntRef> variables{model.int_var(domain)};
                for (IntRef x : model.int_vars(2, domain))
                    variables.push_back(x);
                variables.push_back(model.keep(model.int_aux(domain)));
                for (IntAux x : model.int_auxs(2, domain))
                    variables.push_back(model.keep(x));
                const std::unique_ptr<ModelSpace> root = model.compile(level).root();
                if (root->status() == SS_FAILED)
                    return false;
                for (IntRef x : variables) {
                    IntVarRanges actual(root->var(x));
                    IntSetRanges expected(domain);
                    if (!Iter::Ranges::equal(actual, expected))
                        return false;
                }
            }
            Gecode::Model model;
            (void)model.int_vars(2, IntSet(1, 4));
            if (model.operation_count() != 0)
                return false;
            try {
                (void)model.int_auxs(0, IntSet::empty);
                return false;
            } catch (const Int::VariableEmptyDomain&) {
                // Expected
            }
            return model.int_var_count() == 2;
        }
    } sparse_domains;

    /// The number of solutions of \a left IRT_NQ \a right, given as indices
    /// into three free Boolean variables, compiled at \a level
    unsigned int
    bool_disequality_solutions(ModelCompileLevel level, const std::vector<int>& left, const std::vector<int>& right) {
        Gecode::Model m;
        const auto variables = m.bool_vars(3);
        std::vector<BoolRef> a, b;
        for (int i : left)
            a.push_back(variables[i]);
        for (int i : right)
            b.push_back(variables[i]);
        rel(m, a, IRT_NQ, b);
        branch(m, variables, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        return solution_count(m.compile(level));
    }

    class OrderBoolDisequality : public Test::Base {
    public:
        OrderBoolDisequality() : Base("Model::Posting::Order::BoolDisequality") {}
        bool
        run() override {
            for (auto level : order_levels)
                // Three free variables have eight assignments.
                if (!check(bool_disequality_solutions(level, {0, 1}, {1, 2}) == 6, "distinct arrays") ||
                    !check(bool_disequality_solutions(level, {0, 1}, {1, 0}) == 4, "repeated variables") ||
                    !check(bool_disequality_solutions(level, {0}, {0}) == 0, "identical arrays") ||
                    !check(bool_disequality_solutions(level, {0}, {1, 2}) == 8, "different sizes") ||
                    !check(bool_disequality_solutions(level, {}, {}) == 0, "empty arrays"))
                    return false;
            return true;
        }
    } order_bool_disequality;

    class OrderUnary : public Test::Base {
    public:
        OrderUnary() : Base("Model::Posting::Order::Unary") {}
        bool
        run() override {
            for (auto l : order_levels) {
                Gecode::Model m;
                auto a = m.int_vars(3, 0, 2);
                rel(m, Gecode::Model::IntExpr(a[0]) == 0);
                rel(m, Gecode::Model::IntExpr(a[1]) == 1);
                rel(m, Gecode::Model::IntExpr(a[2]) == 2);
                rel(m, {a[0], a[1], a[2]}, IRT_LQ);
                rel(m, {a[0], a[1], a[2]}, IRT_LQ);
                auto c = m.compile(l);
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } order_unary;

    class OrderSort : public Test::Base {
    public:
        OrderSort() : Base("Model::Posting::Order::Sort") {}
        bool
        run() override {
            for (auto l : order_levels) {
                Gecode::Model m;
                auto a = m.int_var(0, 0), b = m.int_var(1, 1), c = m.int_var(1, 1), y = m.int_var(0, 0);
                Gecode::sorted(m, {a, a}, {y, y});
                Gecode::sorted(m, {a, b}, {a, c});
                Gecode::sorted(m, {a, b}, {a, b});
                if (m.compile(l).root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } order_sort;

    /// Whether fixing two swapped variables to \a a and \a b under var_perm_sym
    /// at level \a l is feasible exactly when \a feasible
    bool
    swap_symmetry_agrees(ModelCompileLevel l, int a, int b, bool feasible) {
        Gecode::Model m;
        auto x = m.int_vars(2, 0, 1);
        rel(m, Gecode::Model::IntExpr(x[0]) == a);
        rel(m, Gecode::Model::IntExpr(x[1]) == b);
        var_perm_sym(m, {x[0], x[1]}, {0, 1, 1, 0}, 2);
        return (m.compile(l).root()->status() != SS_FAILED) == feasible;
    }

    /// var_perm_sym and var_sqr_sym break symmetries and lower at every level
    class OrderStaticSymmetryLowering : public Test::Base {
    public:
        OrderStaticSymmetryLowering() : Test::Base("Model::Posting::Order::StaticSymmetry::Lowering") {}
        bool
        run() override {
            for (auto l : order_levels) {
                if (!swap_symmetry_agrees(l, 0, 1, true) || !swap_symmetry_agrees(l, 1, 0, false))
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.int_vars(3, 0, 2);
                const auto r = Inspector::revision(m);
                var_perm_sym(m, {x[0], x[1], x[2]}, {0, 1, 2}, 1);
                if (Inspector::revision(m) != r || m.operation_count() != 0)
                    return false;
            }
            for (auto l : order_levels) {
                for (bool canonical : {true, false}) {
                    Gecode::Model m;
                    auto x = m.int_vars(4, 0, 3);
                    for (int i = 0; i < 4; i++)
                        rel(m, Gecode::Model::IntExpr(x[i]) == (canonical ? i : 3 - i));
                    var_sqr_sym(m, {x[0], x[1], x[2], x[3]}, 2);
                    auto c = m.compile(l);
                    if (((c.root()->status() != SS_FAILED) != canonical))
                        return false;
                }
                for (const std::vector<int>& action : {std::vector<int>{2, 0, 3, 1}, std::vector<int>{1, 0, 3, 2}}) {
                    Gecode::Model m;
                    auto x = m.int_vars(4, 0, 3);
                    for (int i = 0; i < 4; i++)
                        rel(m, Gecode::Model::IntExpr(x[i]) == action[i]);
                    var_sqr_sym(m, {x[0], x[1], x[2], x[3]}, 2);
                    if (m.compile(l).root()->status() != SS_FAILED)
                        return false;
                }
            }
            {
                Gecode::Model source;
                auto x = source.int_vars(2, 0, 1);
                Gecode::Model copy(source);
                var_perm_sym(copy, {x[0], x[0]}, {0, 1, 1, 0, 1, 0}, 3);
                auto c = copy.compile();
                auto root = c.root(), again = c.root();
                if (!root || !again || root->status() == SS_FAILED)
                    return false;
                std::unique_ptr<Space> clone(root->clone());
                if (!clone)
                    return false;
                Gecode::Model square(source);
                var_sqr_sym(square, {x[0], x[0], x[0], x[0]}, 2);
                auto sc = square.compile();
                auto sr = sc.root();
                if (!sr || !sc.root() || sr->status() == SS_FAILED)
                    return false;
                std::unique_ptr<Space> square_clone(sr->clone());
                if (!square_clone)
                    return false;
            }
            return true;
        }
    } order_static_symmetry_lowering;

    /// Invalid, empty, trivial and foreign symmetry postings leave the model unchanged
    class OrderStaticSymmetryRejection : public Test::Base {
    public:
        OrderStaticSymmetryRejection() : Test::Base("Model::Posting::Order::StaticSymmetry::Rejection") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto x = m.int_vars(3, 0, 2);
                if (!rejects<ModelInvalidArgument>(m, [&] { var_perm_sym(m, {x[0], x[1], x[2]}, {0, 0, 2}, 1); }) ||
                    !rejects<Int::ArgumentSizeMismatch>(m, [&] { var_perm_sym(m, {x[0], x[1], x[2]}, {0, 1}, 1); }) ||
                    !rejects<ModelInvalidArgument>(m, [&] { var_perm_sym(m, {x[0], x[1], x[2]}, {}, 0); }) ||
                    !rejects<Int::ArgumentSizeMismatch>(m, [&] { var_sqr_sym(m, {x[0], x[1], x[2]}, 2); }))
                    return false;
            }
            {
                Gecode::Model m;
                std::vector<IntRef> x;
                var_perm_sym(m, x, {}, 2);
                var_sqr_sym(m, x, 0);
                if (m.operation_count() != 0)
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.int_var(0, 0);
                const auto r = Inspector::revision(m);
                var_sqr_sym(m, {x}, 1);
                if (Inspector::revision(m) != r || m.operation_count() != 0)
                    return false;
            }
            Gecode::Model a, b;
            auto x = a.int_var(0, 1);
            return rejects<ModelInvalidHandle>(b, [&] { var_perm_sym(b, {x}, {0}, 1); }) &&
                   rejects<ModelInvalidHandle>(b, [&] { var_sqr_sym(b, {x}, 1); });
        }
    } order_static_symmetry_rejection;

    /// Static symmetry at size, under cse, interleaved and against flat lex
    class OrderStaticSymmetryBoundaries : public Test::Base {
    public:
        OrderStaticSymmetryBoundaries() : Test::Base("Model::Posting::Order::StaticSymmetry::Boundaries") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto x = m.int_vars(64, 0, 1);
                IntArgs p(128);
                for (int i = 0; i < 64; i++) {
                    p[i] = i;
                    p[64 + i] = (i + 1) % 64;
                }
                var_perm_sym(m, std::vector<IntRef>(x.begin(), x.end()), p, 2);
                if (m.compile().root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                (void)m.int_aux(0, 1);
                auto x = m.int_vars(2, 0, 1);
                var_perm_sym(m, {x[0], x[1]}, {0, 1, 1, 0}, 2);
                var_perm_sym(m, {x[0], x[1]}, {0, 1, 1, 0}, 2);
                if (m.compile(ModelCompileLevel::Advanced).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.int_vars(64, 0, 1);
                var_sqr_sym(m, std::vector<IntRef>(x.begin(), x.end()), 8);
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.int_vars(3, 0, 2);
                rel(m, {x[0], x[1]}, IRT_LQ);
                var_perm_sym(m, {x[0], x[1], x[2]}, {0, 1, 2, 1, 0, 2}, 2);
                rel(m, {x[1], x[2]}, IRT_GQ);
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            {
                for (int a = 0; a < 2; a++)
                    for (int b = 0; b < 2; b++)
                        for (int c = 0; c < 2; c++) {
                            Gecode::Model high;
                            auto x = high.int_vars(3, 0, 1);
                            rel(high, Gecode::Model::IntExpr(x[0]) == a);
                            rel(high, Gecode::Model::IntExpr(x[1]) == b);
                            rel(high, Gecode::Model::IntExpr(x[2]) == c);
                            var_perm_sym(high, {x[0], x[1], x[2]}, {0, 1, 2, 1, 0, 2, 1, 2, 0}, 3);
                            Gecode::Model flat;
                            auto y = flat.int_vars(3, 0, 1);
                            rel(flat, Gecode::Model::IntExpr(y[0]) == a);
                            rel(flat, Gecode::Model::IntExpr(y[1]) == b);
                            rel(flat, Gecode::Model::IntExpr(y[2]) == c);
                            rel(flat, {y[0], y[1], y[2]}, IRT_LQ, {y[1], y[0], y[2]});
                            rel(flat, {y[0], y[1], y[2]}, IRT_LQ, {y[1], y[2], y[0]});
                            rel(flat, {y[0], y[1], y[2]}, IRT_LQ, {y[2], y[0], y[1]});
                            rel(flat, {y[0], y[1], y[2]}, IRT_LQ, {y[0], y[2], y[1]});
                            rel(flat, {y[0], y[1], y[2]}, IRT_LQ, {y[2], y[1], y[0]});
                            if ((high.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED) !=
                                (flat.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED))
                                return false;
                        }
            }
            return true;
        }
    } order_static_symmetry_boundaries;

    class OrderValidation : public Test::Base {
    public:
        OrderValidation() : Base("Model::Posting::Order::Validation") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto a = m.int_vars(2, 0, 1), b = m.int_vars(1, 0, 1);
                const auto r = Inspector::revision(m);
                rel(m, {a[0], a[1]}, IRT_LQ, Gecode::Model::IntExprArgs{b[0]});
                if (Inspector::revision(m) == r || m.operation_count() != 1 || !rejects<Int::OutOfLimits>(m, [&] {
                        arg_sort(m, std::numeric_limits<int>::min(), {a[0]}, {a[1]});
                    }))
                    return false;
            }
            for (auto l : order_levels) {
                {
                    Gecode::Model m;
                    auto z = m.int_var(0, 0), o = m.int_var(1, 1);
                    rel(m, Gecode::Model::IntExprArgs(), IRT_LT, Gecode::Model::IntExprArgs{z});
                    rel(m, {z}, IRT_LT, {o, o});
                    rel(m, std::vector<IntRef>{}, IRT_LQ, std::vector<IntRef>{});
                    if (m.compile(l).root()->status() == SS_FAILED)
                        return false;
                }
                {
                    Gecode::Model m;
                    auto z = m.bool_var(0, 0), o = m.bool_var(1, 1);
                    rel(m, Gecode::Model::BoolExprArgs(), IRT_LT, Gecode::Model::BoolExprArgs{z});
                    rel(m, {z}, IRT_LT, {o, o});
                    rel(m, std::vector<BoolRef>{}, IRT_LQ, std::vector<BoolRef>{});
                    if (m.compile(l).root()->status() == SS_FAILED)
                        return false;
                }
            }
            {
                Gecode::Model source;
                auto a = source.int_vars(2, 0, 1);
                Gecode::Model copy(source), grandchild(copy);
                rel(grandchild, Gecode::Model::IntExprArgs{a[0]}, IRT_LQ, Gecode::Model::IntExprArgs{a[1]});
                if (grandchild.compile().root()->status() == SS_FAILED)
                    return false;
                auto late = source.int_var(0, 1);
                if (!rejects<ModelInvalidHandle>(copy, [&] { rel(copy, {late}, IRT_LQ); }))
                    return false;
            }
            {
                Gecode::Model m;
                auto a = m.int_vars(4096, 0, 1);
                rel(m, std::vector<IntRef>(a.begin(), a.end()), IRT_LQ);
                auto c = m.compile(ModelCompileLevel::Full);
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto a = m.bool_vars(3);
                rel(m, a[0], IRT_EQ, 0);
                rel(m, a[1], IRT_EQ, 1);
                rel(m, a[2], IRT_EQ, 1);
                rel(m, std::vector<BoolRef>(a.begin(), a.end()), IRT_LQ);
                if (m.compile().root()->status() == SS_FAILED)
                    return false;
            }
            for (auto l : order_levels) {
                Gecode::Model m;
                auto values = m.int_vars(3, 10, 30), keys = m.int_vars(3, 0, 2), result = m.int_vars(3, 10, 30);
                rel(m, Gecode::Model::IntExpr(values[0]) == 10);
                rel(m, Gecode::Model::IntExpr(values[1]) == 20);
                rel(m, Gecode::Model::IntExpr(values[2]) == 30);
                rel(m, Gecode::Model::IntExpr(keys[0]) == 2);
                rel(m, Gecode::Model::IntExpr(keys[1]) == 0);
                rel(m, Gecode::Model::IntExpr(keys[2]) == 1);
                const auto revision = Inspector::revision(m);
                const auto operations = m.operation_count();
                sort_by(m, {values[0], values[1], values[2]}, {keys[0], keys[1], keys[2]},
                        {result[0], result[1], result[2]});
                if (Inspector::revision(m) != revision + 1 || m.operation_count() != operations + 1 ||
                    m.compile(l).root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } order_validation;

    /// Return the domain 0..1 for every position
    IntSet
    unit_domain(int) {
        return IntSet(0, 1);
    }

    /// Return a variable with domain 0..1 for every position
    IntVar
    unit_factory(Space& home, int) {
        return IntVar(home, 0, 1);
    }

    class OpenListValidation : public Test::Base {
    public:
        OpenListValidation() : Base("Model::Posting::OpenList::Validation") {}
        bool
        run() override {
            Gecode::Model m;
            const IntRef x = m.int_var(0, 1);
            const OpenIntRefList list = m.open_int_list(IntSet(0, 1), 2);
            const ModelIntAction declared = action(m, {x});
            Gecode::Model other;
            const OpenIntRefList foreign = other.open_int_list(IntSet(0, 1), 2);
            const OpenBoolRefList bools = m.open_bool_list(2);
            const OpenBoolRefList foreign_bools = other.open_bool_list(2);
            const bool factories =
                check(rejects<Int::OutOfLimits>(m, [&] { (void)m.open_int_list(IntSet(0, 1), Int::Limits::max + 1); }),
                      "maximal length beyond the limits") &&
                check(rejects<Int::VariableEmptyDomain>(m, [&] { (void)m.open_int_list(IntSet(0, 1), -1); }),
                      "negative maximal length") &&
                check(rejects<ModelInvalidArgument>(
                          m, [&] { (void)m.open_int_list(IntSet(0, 1), OpenIntVarList::Transition(), 2); }),
                      "empty transition") &&
                check(rejects<Int::VariableEmptyDomain>(m, [&] { (void)m.open_int_list(-1); }),
                      "negative maximal length of a full-domain list") &&
                check(rejects<ModelInvalidArgument>(m, [&] { (void)m.open_int_list(OpenIntVarList::Domain(), 2); }),
                      "empty domain function") &&
                check(rejects<ModelInvalidArgument>(m,
                                                    [&] {
                                                        (void)m.open_int_list(OpenIntVarList::Domain(&unit_domain),
                                                                              OpenIntVarList::Transition(), 2);
                                                    }),
                      "empty transition of a domain function") &&
                check(rejects<ModelInvalidArgument>(m, [&] { (void)m.open_int_list(OpenIntVarList::Factory(), 2); }),
                      "empty factory") &&
                check(rejects<Int::OutOfLimits>(
                          m,
                          [&] { (void)m.open_int_list(OpenIntVarList::Factory(&unit_factory), Int::Limits::max + 1); }),
                      "maximal length of a factory list") &&
                check(rejects<Int::VariableEmptyDomain>(m, [&] { (void)m.open_bool_list(-1); }),
                      "negative maximal length of a Boolean list") &&
                check(
                    rejects<ModelInvalidArgument>(m, [&] { (void)m.open_bool_list(OpenBoolVarList::Transition(), 2); }),
                    "empty Boolean transition") &&
                check(rejects<ModelInvalidArgument>(m, [&] { (void)m.open_bool_list(OpenBoolVarList::Factory(), 2); }),
                      "empty Boolean factory");
            const bool arguments =
                check(rejects<ModelInvalidArgument>(m, [&] { rel(m, list, static_cast<IntRelType>(6)); }),
                      "unknown relation") &&
                check(rejects<ModelInvalidArgument>(m, [&] { rel(m, list, IRT_LT, static_cast<IntPropLevel>(16)); }),
                      "unknown propagation level") &&
                check(rejects<Int::OutOfLimits>(m, [&] { precede(m, list, Int::Limits::max + 1, 0); }),
                      "precedence value beyond the limits") &&
                check(rejects<Int::OutOfLimits>(m, [&] { precede(m, list, IntArgs({0, Int::Limits::min - 1})); }),
                      "precedence values beyond the limits") &&
                check(rejects<ModelInvalidHandle>(m, [&] { precede(m, foreign, IntArgs({0})); }),
                      "foreign list in a short precedence") &&
                check(rejects<Int::OutOfLimits>(m, [&] { sequence(m, list, IntSet(0, 0), 0, 0, 1); }),
                      "empty sequence window") &&
                check(
                    rejects<Int::OutOfLimits>(m, [&] { sequence(m, list, IntSet(0, Int::Limits::max + 1), 1, 0, 1); }),
                    "sequence values beyond the limits") &&
                check(rejects<Int::OutOfLimits>(m, [&] { sliding_sum(m, list, 0, 0, 1); }), "empty sliding window") &&
                check(rejects<Int::OutOfLimits>(m, [&] { sliding_sum(m, list, 1, 0, Int::Limits::max + 1); }),
                      "sliding-sum bound beyond the limits") &&
                check(rejects<ModelInvalidArgument>(m, [&] { min(m, list, x + 1); }), "compound minimum") &&
                check(rejects<ModelInvalidHandle>(m, [&] { max(m, list, other.int_var(0, 1)); }), "foreign maximum") &&
                check(rejects<ModelInvalidHandle>(m, [&] { max(m, foreign, x); }), "foreign list in max");
            const auto before_short = m.operation_count();
            precede(m, list, IntArgs({0}));
            const bool short_precedence = check(m.operation_count() == before_short, "short precedence posts nothing");
            const bool selectors =
                check(rejects<ModelInvalidArgument>(m, [&] { branch(m, list, INT_VAR_AFC_MAX(), INT_VAL_MIN()); }),
                      "AFC selection") &&
                check(rejects<ModelInvalidArgument>(m, [&] { branch(m, list, INT_VAR_ACTION_MIN(), INT_VAL_MIN()); }),
                      "action selection") &&
                check(rejects<ModelInvalidArgument>(m, [&] { branch(m, list, INT_VAR_CHB_SIZE_MAX(), INT_VAL_MIN()); }),
                      "CHB selection") &&
                check(
                    rejects<ModelInvalidArgument>(
                        m,
                        [&] { branch(m, list, tiebreak(INT_VAR_SIZE_MIN(), INT_VAR_AFC_SIZE_MIN()), INT_VAL_MIN()); }),
                    "tie-broken AFC selection") &&
                check(rejects<ModelInvalidArgument>(
                          m, [&] { branch(m, list, INT_VAR_ACTION_MAX(declared), INT_VAL_MIN()); }),
                      "declared action selection");
            const bool handles =
                check(rejects<ModelInvalidHandle>(m, [&] { distinct(m, foreign); }), "foreign list in distinct") &&
                check(rejects<ModelInvalidHandle>(m, [&] { extensional(m, OpenIntRefList(), DFA(REG(0))); }),
                      "default list in extensional") &&
                check(rejects<ModelInvalidHandle>(m, [&] { branch(m, foreign, INT_VAR_NONE(), INT_VAL_MIN()); }),
                      "foreign list in branch") &&
                check(rejects<ModelInvalidHandle>(m, [&] { output(m, OpenIntRefList()); }), "default list in output") &&
                check(rejects<ModelInvalidHandle>(m, [&] { extensional(m, OpenBoolRefList(), DFA(REG(0))); }),
                      "default Boolean list in extensional") &&
                check(rejects<ModelInvalidHandle>(m, [&] { branch(m, foreign_bools); }),
                      "foreign Boolean list in branch") &&
                check(rejects<ModelInvalidHandle>(m, [&] { output(m, OpenBoolRefList()); }),
                      "default Boolean list in output") &&
                check(rejects<ModelInvalidArgument>(m, [&] { branch(m, bools, BOOL_VAR_AFC_MAX(), BOOL_VAL_MIN()); }),
                      "Boolean AFC selection") &&
                check(rejects<ModelInvalidArgument>(m, [&] { branch(m, bools, BOOL_VAR_CHB_MIN(), BOOL_VAL_MIN()); }),
                      "Boolean CHB selection");
            // A Model copy accepts lists of its source made before the copy only.
            Gecode::Model copy(m);
            const OpenIntRefList late = m.open_int_list(IntSet(0, 1), 2);
            const bool ancestry =
                check(rejects<ModelInvalidHandle>(copy, [&] { distinct(copy, late); }), "list made after the copy");
            distinct(copy, list);
            return factories && arguments && short_precedence && selectors && handles && ancestry &&
                   copy.operation_count() == m.operation_count() + 1;
        }
    } open_list_validation;

}} // namespace Test::Model

// STATISTICS: test-model
