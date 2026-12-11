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
 * Integer posting tests: integer relations, arithmetic, Boolean
 * clauses and order constraints.
 */

#include <gecode/model.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/records/table.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <cmath>
#include <iterator>
#include <memory>
#include <limits>
#include <sstream>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::Compiled;
    using ModelSupport::Inspector;
    using ModelSupport::order_levels;
    using ModelSupport::solution_count;
    using ModelSupport::solutions;

    /// Return the bit mask of the constant operands of \a record.
    unsigned int
    constant_operands(const ModelIntArithmeticRecord& record) {
        unsigned int mask = 0;
        for (unsigned int i = 0; i < model_int_arithmetic_arity(record.opcode()); i++)
            if (record.constant(i))
                mask |= 1U << i;
        return mask;
    }

    class DirectLinear : public Space {
        IntVarArray variables;

    public:
        DirectLinear(const IntArgs& coefficients, IntRelType relation, int right, IntPropLevel ipl)
            : variables(*this, 6, 0, 1) {
            IntVarArgs terms(
                {variables[0], variables[1], variables[2], variables[3], variables[4], variables[5], variables[0]});
            linear(*this, coefficients, terms, relation, right, ipl);
            branch(*this, variables, INT_VAR_NONE(), INT_VAL_MIN());
        }
        DirectLinear(DirectLinear& space) : Space(space) {
            variables.update(*this, space.variables);
        }
        Space*
        copy() override {
            return new DirectLinear(*this);
        }
    };

    class DirectWideLinear : public Space {
        IntVarArray variables;

    public:
        explicit DirectWideLinear(int count) : variables(*this, count, 0, 1) {
            IntArgs coefficients(count);
            for (int i = 0; i < count - 1; i++)
                coefficients[i] = 1;
            coefficients[count - 1] = 0;
            linear(*this, coefficients, variables, IRT_EQ, 0);
            branch(*this, variables, INT_VAR_NONE(), INT_VAL_MIN());
        }
        DirectWideLinear(DirectWideLinear& space) : Space(space) {
            variables.update(*this, space.variables);
        }
        Space*
        copy() override {
            return new DirectWideLinear(*this);
        }
    };

    class DirectMultiplication : public Space {
    public:
        IntVarArray values;
        explicit DirectMultiplication(IntPropLevel ipl) : values(*this, 3, -2, 2) {
            mult(*this, values[0], values[1], values[2], ipl);
            branch(*this, values, INT_VAR_NONE(), INT_VAL_MIN());
        }
        DirectMultiplication(DirectMultiplication& space) : Space(space) {
            values.update(*this, space.values);
        }
        Space*
        copy() override {
            return new DirectMultiplication(*this);
        }
    };

    class IntegerMultiplication : public Test::Base {
    public:
        IntegerMultiplication() : Test::Base("Model::Posting::Arithmetic::Multiplication") {}
        bool
        run() override {
            for (IntPropLevel ipl : {IPL_DEF, IPL_BND, IPL_DOM}) {
                std::set<std::vector<int>> native;
                DFS<DirectMultiplication> direct(std::make_unique<DirectMultiplication>(ipl).get());
                while (std::unique_ptr<DirectMultiplication> solution{direct.next()})
                    native.insert({solution->values[0].val(), solution->values[1].val(), solution->values[2].val()});

                Gecode::Model model;
                auto values = model.int_vars(3, -2, 2);
                mult(model, values[0], values[1], values[2], ipl);
                branch(model, values, INT_VAR_NONE(), INT_VAL_MIN());
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                    auto compiled = model.compile(level);
                    std::set<std::vector<int>> actual;
                    DFS<ModelSpace> search(compiled.root().get());
                    while (std::unique_ptr<ModelSpace> solution{search.next()})
                        actual.insert({solution->var(values[0]).val(), solution->var(values[1]).val(),
                                       solution->var(values[2]).val()});
                    if (actual != native)
                        return false;
                }
            }
            {
                Gecode::Model model;
                auto result = model.int_var(-9, 9);
                auto auxiliary = model.int_aux(-9, 9);
                mult(model, -3, auxiliary, result, IPL_DOM);
                mult(model, result, 1, -6);
                rel(model, auxiliary == 2);
                auto compiled = model.compile(ModelCompileLevel::Direct);
                auto records = Compiled::IntArithmetic::records(compiled);
                if (records.size() != 2 || constant_operands(records[0]) != 1 || records[0].ipl() != IPL_DOM ||
                    constant_operands(records[1]) != 6)
                    return false;
                auto root = compiled.root();
                if (root->status() == SS_FAILED || !root->var(result).assigned() || root->var(result).val() != -6)
                    return false;
                // Read after the expected exception, which the analyzer does not model
                // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
                const auto count = model.operation_count();
                const auto revision = Inspector::revision(model);
                // NOLINTEND(clang-analyzer-deadcode.DeadStores)
                try {
                    mult(model, result + 1, auxiliary, result);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    mult(model, Int::Limits::max + 1, auxiliary, result);
                    return false;
                } catch (const Int::OutOfLimits&) {
                    // Expected
                }
                if (model.operation_count() != count || Inspector::revision(model) != revision)
                    return false;
            }
            return true;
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
            // Read after the expected exception, which the analyzer does not model
            // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
            const auto revision = Inspector::revision(model);
            const auto operations = model.operation_count();
            const auto variables = model.int_var_count();
            // NOLINTEND(clang-analyzer-deadcode.DeadStores)
            for (const auto& expression : rejected) {
                for (unsigned int position = 0; position < 3; position++) {
                    Gecode::Model::IntExpr operands[] = {retained, 2, auxiliary};
                    operands[position] = expression;
                    try {
                        mult(model, operands[0], operands[1], operands[2]);
                        return false;
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    } catch (const Int::ArgumentSizeMismatch&) {
                        // Expected
                    }
                    if (Inspector::revision(model) != revision || model.operation_count() != operations ||
                        model.int_var_count() != variables)
                        return false;
                }
                for (unsigned int position = 0; position < 2; position++) {
                    Gecode::Model::IntExpr operands[] = {retained, 2};
                    operands[position] = expression;
                    try {
                        abs(model, operands[0], operands[1]);
                        return false;
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    } catch (const Int::ArgumentSizeMismatch&) {
                        // Expected
                    }
                    if (Inspector::revision(model) != revision || model.operation_count() != operations ||
                        model.int_var_count() != variables)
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
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            const auto operations = model.operation_count();
            try {
                pow(model, x, -1, results[0]);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            try {
                nroot(model, x, 0, results[0]);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            return model.operation_count() == operations;
        }
    } integer_arithmetic_postings;

    class DirectAbsolute : public Space {
    public:
        IntVar input, result;
        BoolVar exceeds_one;
        explicit DirectAbsolute(IntPropLevel ipl) : input(*this, -2, 2), result(*this, 0, 2), exceeds_one(*this, 0, 1) {
            abs(*this, input, result, ipl);
            rel(*this, result, IRT_GR, 1, Reify(exceeds_one, RM_EQV));
            branch(*this, IntVarArgs({input, result}), INT_VAR_NONE(), INT_VAL_MIN());
            branch(*this, exceeds_one, BOOL_VAL_MIN());
        }
        DirectAbsolute(DirectAbsolute& space) : Space(space) {
            input.update(*this, space.input);
            result.update(*this, space.result);
            exceeds_one.update(*this, space.exceeds_one);
        }
        Space*
        copy() override {
            return new DirectAbsolute(*this);
        }
    };

    class IntegerAbsolute : public Test::Base {
    public:
        IntegerAbsolute() : Test::Base("Model::Posting::Arithmetic::Absolute") {}
        bool
        run() override {
            for (IntPropLevel ipl : {IPL_DEF, IPL_BND, IPL_DOM}) {
                std::set<std::vector<int>> native;
                DFS<DirectAbsolute> direct(std::make_unique<DirectAbsolute>(ipl).get());
                while (std::unique_ptr<DirectAbsolute> solution{direct.next()})
                    native.insert({solution->input.val(), solution->result.val(), solution->exceeds_one.val()});

                Gecode::Model model;
                auto input = model.int_var(-2, 2);
                auto result = model.int_var(0, 2);
                auto exceeds_one = model.bool_var();
                abs(model, input, result, ipl);
                rel(model, result > 1, eqv(exceeds_one));
                branch(model, std::vector<IntRef>{input, result}, INT_VAR_NONE(), INT_VAL_MIN());
                branch(model, std::vector<BoolRef>{exceeds_one}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                    auto compiled = model.compile(level);
                    std::set<std::vector<int>> actual;
                    DFS<ModelSpace> search(compiled.root().get());
                    while (std::unique_ptr<ModelSpace> solution{search.next()})
                        actual.insert({solution->var(input).val(), solution->var(result).val(),
                                       solution->var(exceeds_one).val()});
                    if (actual != native)
                        return false;
                }
            }
            {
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
                auto compiled = model.compile(ModelCompileLevel::Direct);
                auto records = Compiled::IntArithmetic::records(compiled);
                if (records.size() != 4 || records[0].ipl() != IPL_DOM || constant_operands(records[0]) != 0 ||
                    constant_operands(records[1]) != 1 || constant_operands(records[2]) != 2 ||
                    constant_operands(records[3]) != 0)
                    return false;
                auto root = compiled.root();
                if (root->status() == SS_FAILED || !root->var(result).assigned() || root->var(result).val() != 3)
                    return false;
                // Read after the expected exception, which the analyzer does not model
                // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
                const auto count = model.operation_count();
                const auto revision = Inspector::revision(model);
                // NOLINTEND(clang-analyzer-deadcode.DeadStores)
                try {
                    abs(model, input + 1, result);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    abs(model, input, result + 1);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    abs(model, Int::Limits::max + 1, result);
                    return false;
                } catch (const Int::OutOfLimits&) {
                    // Expected
                }
                if (model.operation_count() != count || Inspector::revision(model) != revision)
                    return false;
            }
            return true;
        }
    } integer_absolute;

    class GlobalEqualityAndNValue : public Test::Base {
    public:
        GlobalEqualityAndNValue() : Test::Base("Model::Posting::Int::GlobalEqualityAndNValue") {}
        bool
        run() override {
            {
                Gecode::Model model;
                auto x = model.int_vars(3, 0, 1);
                rel(model, {x[0], x[1], x[2]}, IRT_EQ);
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 2)
                    return false;
            }
            {
                Gecode::Model model;
                auto x = model.int_vars(2, 0, 1);
                IntRef n = model.int_var(2, 2);
                nvalues(model, {x[0], x[1]}, IRT_EQ, n);
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 2)
                    return false;
            }
            {
                Gecode::Model model;
                auto x = model.int_vars(2, 0, 1);
                distinct(model, IntArgs({0, -1}), {x[0], x[1]});
                rel(model, x[0] == 0);
                rel(model, x[1] == 1);
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 0)
                    return false;
            }
            return true;
        }
    } global_equality_and_n_value;

    /// Native relation codes that the earlier Model spellings did not expose.
    class NativeRelationForms : public Test::Base {
    public:
        NativeRelationForms() : Test::Base("Model::Posting::Int::NativeRelationForms") {}
        bool
        run() override {
            {
                Gecode::Model model;
                auto x = model.int_vars(2, 0, 1);
                IntRef n = model.int_var(1, 1);
                nvalues(model, {x[0], x[1]}, IRT_GR, n);
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 2)
                    return false;
            }
            {
                Gecode::Model model;
                auto x = model.int_vars(3, 0, 2);
                IntRef n = model.int_var(2, 2);
                count(model, {x[0], x[1], x[2]}, IntSet(1, 2), IRT_GQ, n);
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 20)
                    return false;
            }
            {
                Gecode::Model model;
                auto x = model.bool_vars(2), y = model.bool_vars(2);
                rel(model, x, IRT_GR, y);
                rel(model, x, IRT_GQ);
                branch(model, x, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                branch(model, y, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                // x is one of 00, 10, 11 and strictly greater than y.
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 5)
                    return false;
                try {
                    rel(model, x, IRT_EQ);
                    return false;
                } catch (const Int::UnknownRelation&) {
                    // Expected
                }
            }
#ifdef GECODE_HAS_SET_VARS
            {
                Gecode::Model model;
                auto a = model.set_var(IntSet(1, 1), IntSet(1, 1));
                auto b = model.set_var(IntSet(2, 2), IntSet(2, 2));
                auto c = model.set_var(IntSet::empty, IntSet(1, 3));
                rel(model, a, SOT_DISJOINT_UNION, b, SRT_SUB, c);
                branch(model, std::vector<SetRef>{c}, SET_VAR_NONE(), SET_VAL_MIN_INC());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 2)
                    return false;
                try {
                    rel(model, Gecode::Model::SetExprArgs{a, b}, SRT_DISJOINT);
                    return false;
                } catch (const Set::UnknownRelation&) {
                    // Expected
                }
            }
#endif
            return true;
        }
    } native_relation_forms;

    class CountGlobalSharedInputs : public Test::Base {
    public:
        CountGlobalSharedInputs() : Test::Base("Model::Posting::Int::CountGlobalSharedInputs") {}
        bool
        run() override {
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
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

    /// Whether the root of \a m has the domains of the native \a root
    bool
    same_root_domains(Gecode::Model& m, const IntRefArray& x, NativeIntSpace& root, ModelCompileLevel level) {
        const std::unique_ptr<ModelSpace> model_root = m.compile(level).root();
        const SpaceStatus model_status = model_root->status();
        if (model_status != root.status())
            return false;
        if (model_status == SS_FAILED)
            return true;
        for (int i = 0; i < root.x.size(); i++) {
            IntVarRanges expected(root.x[i]), actual(model_root->var(x[i]));
            if (!Iter::Ranges::equal(expected, actual))
                return false;
        }
        return true;
    }

    /**
     * Native-shaped integer posting functions take a propagation level
     * where native Gecode does, give the solutions of their native
     * counterparts, and leave a model unchanged when they throw.
     */
    class IntNativeShapes : public Test::Base {
    public:
        IntNativeShapes() : Test::Base("Model::Posting::Int::NativeShapes") {}
        bool
        run() override {
            return cardinality_solutions() && cardinality_fixpoints() && cardinality_rollback();
        }

    private:
        static constexpr ModelCompileLevel levels[] = {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                       ModelCompileLevel::Advanced, ModelCompileLevel::Full};

        /// Unsorted and repeated values, and a cardinality set with a hole.
        bool
        cardinality_solutions() {
            const IntArgs values({2, 0, 2});
            const IntSetArgs sets({IntSet({0, 2}), IntSet(0, 3), IntSet(0, 1)});
            for (ModelCompileLevel level : levels) {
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
            return true;
        }

        /// Closed count propagates as the native global cardinality does.
        bool
        cardinality_fixpoints() {
            const IntArgs values({0, 1, 2, 3});
            const IntSetArgs once({IntSet(1, 1), IntSet(1, 1), IntSet(1, 1), IntSet(1, 1)});
            for (ModelCompileLevel level : levels)
                for (IntPropLevel ipl : {IPL_BND, IPL_DOM})
                    for (bool sets : {false, true}) {
                        Gecode::Model m;
                        auto x = m.int_vars(4, 0, 3);
                        rel(m, x[0] <= 1);
                        rel(m, x[1] <= 1);
                        auto native = std::make_unique<NativeIntSpace>(4, 0, 3);
                        rel(*native, native->x[0], IRT_LQ, 1);
                        rel(*native, native->x[1], IRT_LQ, 1);
                        if (sets) {
                            count(m, x, once, values, ipl);
                            count(*native, native->x, once, values, ipl);
                        } else {
                            auto c = m.int_vars(4, 1, 1);
                            count(m, x, c, values, ipl);
                            IntVarArgs native_c(*native, 4, 1, 1);
                            count(*native, native->x, native_c, values, ipl);
                        }
                        if (!check(same_root_domains(m, x, *native, level), "count(Model) root domains") ||
                            !check(native->x[2].min() == 2, "native count prunes x2"))
                            return false;
                    }
            return true;
        }

        /// A count that throws leaves the model unchanged.
        bool
        cardinality_rollback() {
            {
                Gecode::Model m, foreign;
                auto x = m.int_vars(2, 0, 1);
                const IntRef own = m.int_var(0, 2), other = foreign.int_var(0, 2);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
                const std::size_t operations = m.operation_count();
                const std::size_t ints = m.int_var_count();
                // NOLINTEND(clang-analyzer-deadcode.DeadStores)
                try {
                    count(m, x, Gecode::Model::IntExprArgs({own, other}), IntArgs({0, 0}));
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                if (!check(m.operation_count() == operations && m.int_var_count() == ints,
                           "count(Model) foreign rollback"))
                    return false;
            }
            Gecode::Model m;
            auto x = m.int_vars(2, 0, 2);
            const std::size_t operations = m.operation_count();
            const std::size_t ints = m.int_var_count();
            try {
                count(m, x, IntSetArgs({IntSet({0, 2})}), IntArgs({Int::Limits::max + 1}));
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            return check(m.operation_count() == operations && m.int_var_count() == ints, "count(Model) limit rollback");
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
                auto x = model.int_vars(3, 0, 1);
                distinct(model, {x[0], x[1], x[2]}, IntSet({0}));
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 4)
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
            {
                for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                    Gecode::Model model;
                    auto x = model.int_vars(4, 0, 3);
                    distinct(model, {x[0], x[1], x[2], x[3]}, IntSet({0, 2, 3}));
                    ModelCompileOptions membership;
                    membership.level = level;
                    if (level == ModelCompileLevel::Full)
                        membership.disable_passes = {"auto-table"};
                    CompiledModel compiled = model.compile(membership);
                    // One shared membership control per input, then one reified
                    // disequality and one guard clause per pair.
                    if (Compiled::Table::records(compiled).size() != 4 || compiled.operation_count() != 4 + 2 * 6 ||
                        compiled.bool_var_count() != 4 + 6)
                        return false;
                    for (const auto& record : Compiled::Table::records(compiled))
                        if (record.kind() != ModelTableKind::IntegerDomain ||
                            Compiled::Table::opcode(record) != ModelDetail::TableOpcode::IntInReif ||
                            record.reification().mode != RM_EQV || !record.reification().reified())
                            return false;
                }
            }
            {
                Gecode::Model model;
                auto x = model.int_vars(2, 0, 0);
                auto p = model.bool_vars(2);
                distinct(model, std::vector<Gecode::Model::OptionalIntExpr>{{x[0], p[0]}, {x[1], p[1]}});
                branch(model, p, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 3)
                    return false;
            }
            {
                // Auxiliary values and presences in a braced argument array.
                Gecode::Model model;
                auto x = model.int_aux(0, 0);
                auto y = model.int_var(0, 0);
                auto p = model.bool_aux(1, 1);
                auto q = model.bool_var();
                distinct(model, {{x, p}, {y, q}});
                branch(model, {q}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 1)
                    return false;
                try {
                    distinct(model, {{x + 1, p}});
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
            }
            {
                Gecode::Model model;
                auto x = model.int_vars(4, 0, 0);
                auto p = model.bool_vars(4);
                distinct(model, std::vector<Gecode::Model::OptionalIntExpr>{
                                    {x[0], p[0]}, {x[1], p[1]}, {x[2], p[2]}, {x[3], p[3]}});
                CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
                // Optional distinct stays one native operation without pairwise
                // reified disequalities.
                if (!Compiled::Table::records(compiled).empty() || compiled.operation_count() != 1 ||
                    compiled.bool_var_count() != 4)
                    return false;
            }
            return true;
        }
    } all_different_exception_semantics;

    class LinearPosting : public Test::Base {
    public:
        LinearPosting() : Test::Base("Model::Posting::Int::Linear") {}
        bool
        run() override {
            const IntArgs coefficients({1, 2, -1, 0, 1, -1, -1});
            const IntRelType relations[] = {IRT_EQ, IRT_NQ, IRT_LQ, IRT_LT, IRT_GQ, IRT_GR};
            const IntPropLevel levels[] = {IPL_DEF, IPL_VAL, IPL_BND, IPL_DOM};
            for (IntRelType relation : relations)
                for (IntPropLevel level : levels) {
                    const unsigned int direct = solutions(new DirectLinear(coefficients, relation, 1, level));
                    Gecode::Model model;
                    auto x = model.int_vars(6, 0, 1);
                    std::vector<IntRef> terms{x[0], x[1], x[2], x[3], x[4], x[5], x[0]};
                    linear(model, coefficients, terms, relation, 1, level);
                    branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                    for (ModelCompileLevel compile_level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic})
                        if (solutions(model.compile(compile_level).root().release()) != direct)
                            return false;
                }

            for (IntRelType relation : relations) {
                Gecode::Model model;
                linear(model, IntArgs(), std::vector<IntRef>{}, relation, 0);
                std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Direct).root();
                const bool holds = (relation == IRT_EQ || relation == IRT_LQ || relation == IRT_GQ);
                if ((root->status() != SS_FAILED) != holds)
                    return false;
            }

            Gecode::Model canonical;
            auto c = canonical.int_vars(3, 0, 2);
            linear(canonical, IntArgs({1, 0, 2, -1}), {c[0], c[2], c[1], c[0]}, IRT_LQ, 2);
            linear(canonical, IntArgs({2, 0}), {c[1], c[2]}, IRT_LQ, 2);
            branch(canonical, c, INT_VAR_NONE(), INT_VAL_MIN());
            if (canonical.compile(ModelCompileLevel::Direct).operation_count() != 3 ||
                canonical.compile(ModelCompileLevel::Basic).operation_count() != 3 ||
                canonical.compile(ModelCompileLevel::Advanced).operation_count() != 2)
                return false;

            Gecode::Model large;
            constexpr std::size_t count = 65536;
            auto variables = large.int_vars(count, 0, 1);
            IntArgs unit(static_cast<int>(count));
            for (std::size_t i = 0; i < count - 1; i++)
                unit[static_cast<int>(i)] = 1;
            unit[static_cast<int>(count - 1)] = 0;
            linear(large, unit, variables, IRT_EQ, 0);
            branch(large, variables, INT_VAR_NONE(), INT_VAL_MIN());
            const unsigned int direct = solutions(new DirectWideLinear(static_cast<int>(count)));
            if (direct != 2 || solutions(large.compile(ModelCompileLevel::Direct).root().release()) != direct ||
                solutions(large.compile(ModelCompileLevel::Basic).root().release()) != direct)
                return false;

            auto rejects = [](auto&& action) {
                try {
                    action();
                    return false;
                } catch (const Exception&) {
                    return true;
                }
            };
            Gecode::Model invalid;
            IntRef variable = invalid.int_var(0, 1);
            Gecode::Model foreign;
            IntRef other = foreign.int_var(0, 1);
            if (!rejects([&] { linear(invalid, IntArgs({1, 1}), {variable}, IRT_EQ, 0); }) ||
                !rejects([&] { linear(invalid, IntArgs({1}), {other}, IRT_EQ, 0); }) ||
                !rejects([&] { linear(invalid, IntArgs({Int::Limits::max + 1}), {variable}, IRT_EQ, 0); }) ||
                !rejects([&] { linear(invalid, IntArgs({Int::Limits::max, 1}), {variable, variable}, IRT_EQ, 0); }) ||
                !rejects([&] { linear(invalid, IntArgs({1}), {variable}, IRT_EQ, Int::Limits::max + 1); }) ||
                !rejects([&] { linear(invalid, IntArgs({1}), {variable}, static_cast<IntRelType>(99), 0); }) ||
                !rejects([&] { linear(invalid, IntArgs({1}), {variable}, IRT_EQ, 0, static_cast<IntPropLevel>(16)); }))
                return false;
            if (invalid.operation_count() != 0 || Inspector::revision(invalid) != 1)
                return false;
            Gecode::Model copied(invalid);
            linear(copied, IntArgs({1}), {variable}, IRT_EQ, 0);
            return copied.operation_count() == 1;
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

    class BoolClause : public Test::Base {
    public:
        BoolClause() : Test::Base("Model::Posting::Bool::Clause") {}
        bool
        run() override {
            Gecode::Model model;
            auto b = model.bool_vars(3);
            clause(model, BOT_OR, {b[0], b[1]}, {b[2]}, 1);
            branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MAX());
            CompiledModel compiled = std::move(model).compile(ModelCompileLevel::Direct);
            DFS<ModelSpace> search(compiled.root().get());
            unsigned int solutions = 0;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                if (!solution->var(b[0]).assigned() || !solution->var(b[1]).assigned() ||
                    !solution->var(b[2]).assigned())
                    return false;
                ++solutions;
            }
            return solutions == 7;
        }
    } bool_clause;

    class OrderLex : public Test::Base {
    public:
        OrderLex() : Base("Model::Posting::Order::Lex") {}
        bool
        run() override {
            for (auto l : order_levels) {
                Gecode::Model m;
                auto a = m.int_vars(2, 0, 2), b = m.int_vars(2, 0, 2);
                rel(m, Gecode::Model::IntExpr(a[0]) == 0);
                rel(m, Gecode::Model::IntExpr(a[1]) == 1);
                rel(m, Gecode::Model::IntExpr(b[0]) == 0);
                rel(m, Gecode::Model::IntExpr(b[1]) == 2);
                rel(m, {a[0], a[1]}, IRT_LT, {b[0], b[1]});
                auto c = m.compile(l);
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } order_lex;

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

    class OrderOptional : public Test::Base {
    public:
        OrderOptional() : Base("Model::Posting::Order::Optional") {}
        bool
        run() override {
            for (auto l : order_levels) {
                Gecode::Model m;
                auto a = m.int_var(2, 2), b = m.int_var(1, 1);
                auto yes = m.bool_var(1, 1), no = m.bool_var(0, 0);
                rel(m, std::vector<Gecode::Model::OptionalIntExpr>{{a, yes}, {b, no}}, IRT_LQ);
                if (m.compile(l).root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } order_optional;

    class OrderSort : public Test::Base {
    public:
        OrderSort() : Base("Model::Posting::Order::Sort") {}
        bool
        run() override {
            for (auto l : order_levels) {
                {
                    Gecode::Model m;
                    auto a = m.int_vars(3, 0, 2), b = m.int_vars(3, 0, 2);
                    rel(m, Gecode::Model::IntExpr(a[0]) == 2);
                    rel(m, Gecode::Model::IntExpr(a[1]) == 0);
                    rel(m, Gecode::Model::IntExpr(a[2]) == 1);
                    Gecode::sorted(m, {a[0], a[1], a[2]}, {b[0], b[1], b[2]});
                    if (m.compile(l).root()->status() == SS_FAILED)
                        return false;
                }
                {
                    Gecode::Model m;
                    auto a = m.int_var(0, 0), b = m.int_var(1, 1), c = m.int_var(1, 1), y = m.int_var(0, 0);
                    Gecode::sorted(m, {a, a}, {y, y});
                    Gecode::sorted(m, {a, b}, {a, c});
                    Gecode::sorted(m, {a, b}, {a, b});
                    if (m.compile(l).root()->status() == SS_FAILED)
                        return false;
                }
            }
            return true;
        }
    } order_sort;

    class OrderArgSort : public Test::Base {
    public:
        OrderArgSort() : Base("Model::Posting::Order::ArgSort") {}
        bool
        run() override {
            for (auto l : order_levels) {
                Gecode::Model m;
                auto a = m.int_vars(3, 0, 2), q = m.int_vars(3, 1, 3);
                rel(m, Gecode::Model::IntExpr(a[0]) == 1);
                rel(m, Gecode::Model::IntExpr(a[1]) == 1);
                rel(m, Gecode::Model::IntExpr(a[2]) == 0);
                arg_sort(m, 1, {a[0], a[1], a[2]}, {q[0], q[1], q[2]});
                if (m.compile(l).root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } order_arg_sort;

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
                Gecode::Model m;
                auto x = m.int_vars(4, 0, 3);
                var_perm_sym(m, {x[0], x[1], x[2], x[3]}, {0, 1, 2, 3, 1, 0, 2, 3}, 2);
                if (m.operation_count() != 1)
                    return false;
                auto c = m.compile(l);
                const auto names = c.pass_names();
                if (c.report().input_operations != 1 ||
                    std::ranges::find(names, "static-symmetry-legalization") == names.end())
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
            {
                Gecode::Model m;
                auto x = m.int_vars(3, 0, 2);
                var_perm_sym(m, {x[0], x[1], x[2]}, {0, 1, 2, 0, 1, 2}, 2);
                auto c = m.compile(ModelCompileLevel::Direct);
                if (c.report().input_operations != 1 || c.report().lowered_operations != 0)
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
                Gecode::Model m;
                auto x = m.int_vars(4, 0, 3);
                var_perm_sym(m, {x[0], x[1], x[2], x[3]}, {0, 1, 2, 3, 1, 0, 2, 3, 1, 2, 0, 3}, 3);
                auto c = m.compile(ModelCompileLevel::Direct);
                if (c.report().input_operations != 1 || c.report().lowered_operations != 4)
                    return false;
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
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto r = Inspector::revision(m);
                try {
                    var_perm_sym(m, {x[0], x[1], x[2]}, {0, 0, 2}, 1);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                if (Inspector::revision(m) != r || m.operation_count() != 0)
                    return false;
                try {
                    var_perm_sym(m, {x[0], x[1], x[2]}, {0, 1}, 1);
                    return false;
                } catch (const Int::ArgumentSizeMismatch&) {
                    // Expected
                }
                if (Inspector::revision(m) != r || m.operation_count() != 0)
                    return false;
                try {
                    var_perm_sym(m, {x[0], x[1], x[2]}, {}, 0);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                if (Inspector::revision(m) != r || m.operation_count() != 0)
                    return false;
                try {
                    var_sqr_sym(m, {x[0], x[1], x[2]}, 2);
                    return false;
                } catch (const Int::ArgumentSizeMismatch&) {
                    // Expected
                }
                if (Inspector::revision(m) != r || m.operation_count() != 0)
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
            {
                Gecode::Model a, b;
                auto x = a.int_var(0, 1);
                const auto r = Inspector::revision(b);
                try {
                    var_perm_sym(b, {x}, {0}, 1);
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                try {
                    var_sqr_sym(b, {x}, 1);
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                if (Inspector::revision(b) != r || b.operation_count() != 0)
                    return false;
            }
            {
                Gecode::Model m;
                ModelCompileOptions options;
                options.disable_passes = {"static-symmetry-legalization"};
                try {
                    static_cast<void>(m.compile(options)); // throws
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
            }
            return true;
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
                if (m.operation_count() != 1)
                    return false;
                auto c = m.compile();
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                (void)m.int_aux(0, 1);
                auto x = m.int_vars(2, 0, 1);
                var_perm_sym(m, {x[0], x[1]}, {0, 1, 1, 0}, 2);
                var_perm_sym(m, {x[0], x[1]}, {0, 1, 1, 0}, 2);
                auto c = m.compile(ModelCompileLevel::Advanced);
                if (c.report().input_int_vars != 3 || c.report().input_operations != 2 || c.int_var_count() != 2 ||
                    c.operation_count() != 1 || c.report().common_operations != 1 || c.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.int_vars(64, 0, 1);
                var_sqr_sym(m, std::vector<IntRef>(x.begin(), x.end()), 8);
                if (m.operation_count() != 1)
                    return false;
                auto c = m.compile(ModelCompileLevel::Direct);
                if (c.report().input_int_vars != 64 || c.report().input_operations != 1 ||
                    c.report().lowered_operations != 7 || c.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.int_vars(3, 0, 2);
                rel(m, {x[0], x[1]}, IRT_LQ);
                var_perm_sym(m, {x[0], x[1], x[2]}, {0, 1, 2, 1, 0, 2}, 2);
                rel(m, {x[1], x[2]}, IRT_GQ);
                auto c = m.compile(ModelCompileLevel::Direct);
                if (c.report().input_operations != 3 || c.report().lowered_operations != 3 ||
                    c.root()->status() == SS_FAILED)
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
                if (Inspector::revision(m) == r || m.operation_count() != 1)
                    return false;
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto r2 = Inspector::revision(m);
                try {
                    arg_sort(m, std::numeric_limits<int>::min(), {a[0]}, {a[1]});
                    return false;
                } catch (const ModelLimitExceeded&) {
                    // Expected
                }
                if (Inspector::revision(m) != r2 || m.operation_count() != 1)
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
                try {
                    rel(copy, {late}, IRT_LQ);
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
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
            for (auto l : order_levels) {
                Gecode::Model m;
                auto values = m.int_vars(3, 0, 2), keys = m.int_vars(3, 0, 2), result = m.int_vars(3, 0, 2);
                sort_by(m, {values[0], values[1], values[2]}, {keys[0], keys[1], keys[2]},
                        {result[0], result[1], result[2]});
                ModelCompileOptions legalization;
                legalization.level = l;
                if (l == ModelCompileLevel::Full)
                    legalization.disable_passes = {"auto-table"};
                auto c = m.compile(legalization);
                const auto& r = c.report();
                if (r.input_int_vars != 9 || r.input_bool_vars != 0 || r.input_operations != 1 ||
                    r.lowered_int_vars != 12 || r.lowered_operations != 4)
                    return false;
            }
            return true;
        }
    } order_validation;

    /// Rejections of open-list factories and postings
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
        /// Whether \a post throws \a Exception and leaves \a m unchanged
        template <class Exception, class Post>
        static bool
        rejects(const Gecode::Model& m, Post post) {
            const auto revision = Inspector::revision(m);
            const auto count = m.operation_count();
            try {
                post();
            } catch (const Exception&) {
                return Inspector::revision(m) == revision && m.operation_count() == count;
            }
            return false;
        }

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
