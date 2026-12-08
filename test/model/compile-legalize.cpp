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
 * Legalization tests: each legalizer rewrites its records into ones the
 * lowering accepts, and the compiled model keeps the solutions.
 */

#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/records/automaton.hh>
#include <gecode/model/records/element.hh>
#include <gecode/model/records/table.hh>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/records/flow.hh>
#include <gecode/model/records/global.hh>
#include <gecode/model/records/graph.hh>
#include <gecode/model/records/linear.hh>
#include <gecode/model/records/boolean.hh>
#include <gecode/model/records/packing.hh>
#include <gecode/model/records/scheduling.hh>
#include <gecode/model/records/set.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/passes.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <climits>
#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <sstream>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::Compiled;
    using ModelSupport::Inspector;
    using ModelSupport::solution_count;

    class IntegerArithmeticLegalization : public Test::Base {
    public:
        IntegerArithmeticLegalization() : Test::Base("Model::Compile::Legalize::IntegerArithmetic") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(3, -4, 4);
            flatzinc_int_arithmetic(model, ModelIntArithmeticOpcode::IntPlus, x[0], 2, x[2]);
            flatzinc_int_arithmetic(model, ModelIntArithmeticOpcode::IntMinus, 3, x[1], x[2]);
            flatzinc_int_arithmetic(model, ModelIntArithmeticOpcode::IntNegate, x[0], -2);
            mult(model, x[0], x[1], x[2]);
            CompiledModel direct = model.compile(ModelCompileLevel::Direct);
            auto records = Compiled::IntArithmetic::records(direct);
            if (records.size() != 1 || records[0].opcode() != ModelIntArithmeticOpcode::IntTimes)
                return false;
            const auto names = direct.pass_names();
            if (std::ranges::find(names, "integer-arithmetic-legalization") == names.end())
                return false;
            ModelCompileOptions disabled;
            disabled.level = ModelCompileLevel::Direct;
            disabled.disable_passes = {"integer-arithmetic-legalization"};
            try {
                (void)model.compile(disabled);
                return false;
            } catch (const ModelInvalidArgument& error) {
                if (!std::string(error.what())
                         .contains("retained integer arithmetic operation requires pass "
                                   "'integer-arithmetic-legalization'"))
                    return false;
            }
            Gecode::Model repeated;
            auto y = repeated.int_vars(3, -2, 2);
            mult(repeated, y[0], y[1], y[2]);
            mult(repeated, y[0], y[1], y[2]);
            CompiledModel cse = repeated.compile(ModelCompileLevel::Advanced);
            if (cse.operation_count() != 1 || cse.report().common_operations != 1)
                return false;
            Gecode::Model wide;
            auto w = wide.int_vars(3, -2, 2);
            for (unsigned int i = 0; i < 10000; i++)
                mult(wide, w[0], w[1], w[2]);
            CompiledModel bounded = wide.compile(ModelCompileLevel::Direct);
            return bounded.operation_count() == 10000;
        }
    } integer_arithmetic_legalization;

    class ReifiedRelations : public Test::Base {
    public:
        ReifiedRelations() : Test::Base("Model::Compile::Legalize::ReifiedRelations") {}
        bool
        run() override {
            Gecode::Model live;
            auto live_x = live.int_vars(2, 0, 2);
            BoolRef live_b = live.bool_var();
            linear(live, IntArgs({1, 1}), live_x, IRT_EQ, 2, eqv(live_b));
            CompiledModel live_compiled = live.compile(ModelCompileLevel::Basic);
            if (live_compiled.int_var_count() != 2 || live_compiled.bool_var_count() != 1)
                return false;

            Gecode::Model overflow;
            IntRef overflow_x = overflow.int_var(0, 1);
            BoolRef overflow_b = overflow.bool_var();
            try {
                linear(overflow, IntArgs({Int::Limits::max, Int::Limits::max}), {overflow_x, overflow_x}, IRT_EQ, 0,
                       eqv(overflow_b));
                return false;
            } catch (const Int::OutOfLimits&) {
                if (overflow.operation_count() != 0)
                    return false;
            }

            Gecode::Model levels;
            auto permutation = levels.int_vars(3, 0, 2);
            BoolRef level_control = levels.bool_var();
            rel(levels, permutation[0] != permutation[1]);
            rel(levels, permutation[0] != permutation[2]);
            rel(levels, permutation[1] != permutation[2]);
            rel(levels, permutation[0] == 0, eqv(level_control));
            rel(levels, permutation[0] == 2, imp(false));
            branch(levels, permutation, INT_VAR_NONE(), INT_VAL_MIN());
            branch(levels, {level_control}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full})
                if (solution_count(levels.compile(level)) != 6)
                    return false;

            struct LiteralCase {
                ReifyMode mode;
                bool value;
                unsigned int expected;
            };
            for (const LiteralCase test :
                 {LiteralCase{RM_EQV, true, 1}, LiteralCase{RM_EQV, false, 2}, LiteralCase{RM_IMP, true, 1},
                  LiteralCase{RM_IMP, false, 3}, LiteralCase{RM_RIMP, true, 3}, LiteralCase{RM_RIMP, false, 2}}) {
                Gecode::Model model;
                IntRef x = model.int_var(0, 2);
                const Gecode::Model::Reify r =
                    test.mode == RM_EQV ? eqv(test.value) : (test.mode == RM_IMP ? imp(test.value) : rimp(test.value));
                rel(model, x == 1, r);
                branch(model, {x}, INT_VAR_NONE(), INT_VAL_MIN());
                if (solution_count(model.compile(ModelCompileLevel::Full)) != test.expected)
                    return false;
            }

            Gecode::Model discarded;
            IntRef discarded_x = discarded.int_var(0, 1);
            for (unsigned int i = 0; i < 512; i++)
                linear(discarded, IntArgs({1, -1, 0, 2}), {discarded_x, discarded_x, discarded_x, discarded_x}, IRT_EQ,
                       0, imp(false));
            CompiledModel compact = discarded.compile(ModelCompileLevel::Direct);
            if (compact.report().input_operations != 512 || compact.operation_count() != 0 ||
                compact.report().lowered_int_vars != 1)
                return false;

            Gecode::Model parent;
            IntRef x = parent.int_var(0, 2);
            BoolRef b = parent.bool_var();
            Gecode::Model child(parent);
            Gecode::Model unrelated;
            try {
                rel(child, x == 1, eqv(unrelated.bool_var()));
                return false;
            } catch (const ModelInvalidHandle&) {
                if (child.operation_count() != 0)
                    return false;
            }
            rel(child, x == 1, eqv(b));
            rel(child, x == 1, eqv(b));
            branch(child, {x}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel compiled = child.compile(ModelCompileLevel::Advanced);
            if (compiled.report().common_operations != 1 || solution_count(compiled) != 3 ||
                solution_count(compiled) != 3)
                return false;

            Gecode::Model normalized;
            auto nx = normalized.int_vars(2, 0, 2);
            auto nb = normalized.bool_vars(2);
            linear(normalized, IntArgs({1, 2}), {nx[0], nx[1]}, IRT_EQ, 2, eqv(nb[0]), IPL_DOM);
            linear(normalized, IntArgs({0, 2, 2, -1}), {nx[0], nx[1], nx[0], nx[0]}, IRT_EQ, 2, eqv(nb[0]), IPL_DOM);
            linear(normalized, IntArgs({1, 2}), {nx[0], nx[1]}, IRT_EQ, 2, imp(nb[0]), IPL_DOM);
            linear(normalized, IntArgs({1, 2}), {nx[0], nx[1]}, IRT_EQ, 2, eqv(nb[1]), IPL_DOM);
            linear(normalized, IntArgs({1, 2}), {nx[0], nx[1]}, IRT_LQ, 2, eqv(nb[0]), IPL_DOM);
            linear(normalized, IntArgs({1, 2}), {nx[0], nx[1]}, IRT_EQ, 2, eqv(nb[0]), IPL_BND);
            linear(normalized, IntArgs({1, 2}), {nx[0], nx[1]}, IRT_EQ, 2, eqv(true), IPL_DOM);
            branch(normalized, nx, INT_VAR_NONE(), INT_VAL_MIN());
            branch(normalized, nb, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            const unsigned int direct_solutions = solution_count(normalized.compile(ModelCompileLevel::Direct));
            CompiledModel optimized = normalized.compile(ModelCompileLevel::Full);
            if (optimized.report().common_operations != 1 || solution_count(optimized) != direct_solutions)
                return false;

            Gecode::Model linear_parent;
            auto px = linear_parent.int_vars(2, 0, 2);
            BoolRef pb = linear_parent.bool_var();
            Gecode::Model linear_child(linear_parent);
            linear(linear_child, IntArgs({1, 1}), px, IRT_EQ, 2, eqv(pb));
            try {
                Gecode::Model other;
                linear(linear_child, IntArgs({1}), {other.int_var(0, 1)}, IRT_EQ, 0, eqv(pb));
                return false;
            } catch (const ModelInvalidHandle&) {
                if (linear_child.operation_count() != 1)
                    return false;
            }

            ModelCompileOptions disabled;
            disabled.level = ModelCompileLevel::Direct;
            disabled.disable_passes = {"reification-legalization"};
            const auto disabled_names = model_compile_pipeline(disabled);
            if (std::ranges::find(disabled_names, "reification-legalization") != disabled_names.end())
                return false;
            Gecode::Model literal;
            IntRef y = literal.int_var(0, 1);
            rel(literal, y == 0, eqv(true));
            try {
                (void)literal.compile(disabled);
                return false;
            } catch (const ModelInvalidArgument& error) {
                return std::string(error.what())
                    .contains("retained literal reification requires pass "
                              "'reification-legalization'");
            }
        }
    } reified_relations;

    class BoolRelations : public Test::Base {
    public:
        BoolRelations() : Test::Base("Model::Compile::Legalize::BoolRelations") {}
        bool
        run() override {
            struct RelationCase {
                IntRelType relation;
                unsigned int direct, eqv_count, imp_count, rimp_count;
            };
            const RelationCase cases[] = {{IRT_EQ, 2, 4, 6, 6}, {IRT_NQ, 2, 4, 6, 6}, {IRT_LQ, 3, 4, 7, 5},
                                          {IRT_LT, 1, 4, 5, 7}, {IRT_GQ, 3, 4, 7, 5}, {IRT_GR, 1, 4, 5, 7}};
            for (const RelationCase& test : cases) {
                Gecode::Model direct;
                auto variables = direct.bool_vars(2);
                rel(direct, variables[0], test.relation, variables[1], IPL_DOM);
                branch(direct, variables, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                for (unsigned int level = 0; level < 4; level++)
                    if (solution_count(direct.compile(static_cast<ModelCompileLevel>(level))) != test.direct)
                        return false;
                for (const auto& mode : {std::pair<ReifyMode, unsigned int>{RM_EQV, test.eqv_count},
                                         {RM_IMP, test.imp_count},
                                         {RM_RIMP, test.rimp_count}}) {
                    Gecode::Model model;
                    auto operands = model.bool_vars(2);
                    BoolRef control = model.bool_var();
                    const Gecode::Model::Reify reification =
                        mode.first == RM_EQV ? eqv(control) : (mode.first == RM_IMP ? imp(control) : rimp(control));
                    rel(model, operands[0], test.relation, operands[1], reification, IPL_DOM);
                    branch(model, operands, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                    branch(model, {control}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                    for (unsigned int level = 0; level < 4; level++)
                        if (solution_count(model.compile(static_cast<ModelCompileLevel>(level))) != mode.second)
                            return false;
                }
            }

            struct LiteralCase {
                ReifyMode mode;
                bool value;
                unsigned int count;
            };
            for (const LiteralCase& test :
                 {LiteralCase{RM_EQV, true, 1}, LiteralCase{RM_EQV, false, 1}, LiteralCase{RM_IMP, true, 1},
                  LiteralCase{RM_IMP, false, 2}, LiteralCase{RM_RIMP, true, 2}, LiteralCase{RM_RIMP, false, 1}}) {
                Gecode::Model model;
                BoolRef value = model.bool_var();
                const Gecode::Model::Reify reification =
                    test.mode == RM_EQV ? eqv(test.value) : (test.mode == RM_IMP ? imp(test.value) : rimp(test.value));
                rel(model, value, IRT_EQ, 1, reification);
                branch(model, {value}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                for (unsigned int level = 0; level < 4; level++)
                    if (solution_count(model.compile(static_cast<ModelCompileLevel>(level))) != test.count)
                        return false;
            }

            Gecode::Model parent;
            auto operands = parent.bool_vars(2);
            BoolRef control = parent.bool_var();
            Gecode::Model child(parent);
            rel(child, operands[0], IRT_LQ, operands[1], eqv(control));
            rel(child, operands[0], IRT_LQ, operands[1], eqv(control));
            rel(child, operands[1], IRT_GQ, operands[0], eqv(control));
            branch(child, operands, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            branch(child, {control}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            CompiledModel compiled = child.compile(ModelCompileLevel::Advanced);
            if (compiled.bool_var_count() != 3 || compiled.report().common_operations != 1 ||
                solution_count(compiled) != 4 || solution_count(compiled) != 4)
                return false;
            try {
                Gecode::Model unrelated;
                rel(child, operands[0], IRT_EQ, unrelated.bool_var());
                return false;
            } catch (const ModelInvalidHandle&) {
                return child.operation_count() == 5;
            }
        }
    } bool_relations;

    class BoolConnectives : public Test::Base {
    public:
        BoolConnectives() : Test::Base("Model::Compile::Legalize::BoolConnectives") {}
        bool
        run() override {
            struct ConnectiveCase {
                BoolOpType operation;
                unsigned int true_count;
            };
            for (const ConnectiveCase& test : {ConnectiveCase{BOT_AND, 1}, ConnectiveCase{BOT_OR, 3},
                                               ConnectiveCase{BOT_XOR, 2}, ConnectiveCase{BOT_IMP, 3}}) {
                Gecode::Model model;
                auto operands = model.bool_vars(2);
                BoolRef result = model.bool_var();
                rel(model, operands[0], test.operation, operands[1], result, IPL_DOM);
                branch(model, operands, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                branch(model, {result}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                for (unsigned int level = 0; level < 4; level++)
                    if (solution_count(model.compile(static_cast<ModelCompileLevel>(level))) != 4)
                        return false;

                Gecode::Model fixed;
                auto values = fixed.bool_vars(2);
                rel(fixed, values[0], test.operation, values[1], 1);
                branch(fixed, values, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                for (unsigned int level = 0; level < 4; level++)
                    if (solution_count(fixed.compile(static_cast<ModelCompileLevel>(level))) != test.true_count)
                        return false;
            }

            // As legacy FlatZinc, a Not of two variables is one native propagator.
            Gecode::Model negation;
            auto negated = negation.bool_vars(2);
            flatzinc_bool_not(negation, negated[0], negated[1]);
            branch(negation, negated, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            for (unsigned int level = 0; level < 4; level++) {
                const CompiledModel compiled = negation.compile(static_cast<ModelCompileLevel>(level));
                if (!check(PropagatorGroup::all.size(*compiled.root()) == 1, "a Not posts one propagator") ||
                    solution_count(compiled) != 2)
                    return false;
            }

            Gecode::Model empty_true;
            clause(empty_true, BOT_OR, {}, {}, 1);
            if (solution_count(empty_true.compile(ModelCompileLevel::Direct)) != 0)
                return false;
            Gecode::Model empty_false;
            clause(empty_false, BOT_OR, {}, {}, 0);
            if (solution_count(empty_false.compile(ModelCompileLevel::Direct)) != 1)
                return false;
            Gecode::Model singleton;
            BoolRef value = singleton.bool_var();
            clause(singleton, BOT_OR, {value}, {}, 1);
            branch(singleton, {value}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            if (solution_count(singleton.compile(ModelCompileLevel::Direct)) != 1)
                return false;

            Gecode::Model raw;
            auto raw_variables = raw.bool_vars(2);
            flatzinc_bool_connective(raw, FlatZincBool::constant(false), FlatZincBoolConnective::And, raw_variables[0],
                                     raw_variables[1]);
            ModelCompileOptions disabled;
            disabled.level = ModelCompileLevel::Direct;
            disabled.disable_passes = {"boolean-legalization"};
            try {
                (void)raw.compile(disabled);
                return false;
            } catch (const ModelInvalidArgument& error) {
                if (!std::string(error.what())
                         .contains("retained raw Boolean operation requires pass "
                                   "'boolean-legalization'"))
                    return false;
            }
            try {
                flatzinc_bool_connective(raw, raw_variables[0], static_cast<FlatZincBoolConnective>(255),
                                         raw_variables[1], FlatZincBool::constant(true));
                return false;
            } catch (const ModelInvalidArgument& error) {
                if (std::string(error.what()) != "flatzinc_bool_connective(Model): unknown connective")
                    return false;
            }
            try {
                flatzinc_bool_clause(raw, {raw_variables[0]}, {}, rimp(raw_variables[1]));
                return false;
            } catch (const ModelInvalidArgument& error) {
                if (std::string(error.what()) != "clause(Model): reverse implication is not supported")
                    return false;
            }

            Gecode::Model parent;
            auto operands = parent.bool_vars(2);
            BoolRef result = parent.bool_var();
            Gecode::Model child(parent);
            rel(child, operands[0], BOT_AND, operands[1], result);
            rel(child, operands[0], BOT_AND, operands[1], result);
            branch(child, operands, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            branch(child, {result}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            CompiledModel compiled = child.compile(ModelCompileLevel::Advanced);
            return compiled.bool_var_count() == 3 && compiled.report().common_operations == 1 &&
                   solution_count(compiled) == 4 && solution_count(compiled) == 4;
        }
    } bool_connectives;

    /**
     * A raw clause equivalent to a variable lowers to one native reified
     * clause. Every equivalence and implication over up to two positive and
     * two negative terms, drawn from two variables, the control and both
     * constants, keeps the solutions of its predicate.
     */
    class ReifiedClause : public Test::Base {
        static constexpr ModelCompileLevel levels[] = {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                       ModelCompileLevel::Advanced, ModelCompileLevel::Full};
        /// A clause term: a variable or a constant.
        enum class Term { First, Second, Control, True, False };
        static constexpr Term terms[] = {Term::First, Term::Second, Term::Control, Term::True, Term::False};
        /// The term lists of length at most two.
        static std::vector<std::vector<Term>>
        term_lists() {
            std::vector<std::vector<Term>> lists{{}};
            for (Term a : terms) {
                lists.push_back({a});
                for (Term b : terms)
                    lists.push_back({a, b});
            }
            return lists;
        }
        /// The value of \a term under the assignment \a values.
        static bool
        term_value(Term term, const std::vector<int>& values) {
            switch (term) {
            case Term::First:
                return values[0] != 0;
            case Term::Second:
                return values[1] != 0;
            case Term::Control:
                return values[2] != 0;
            case Term::True:
                return true;
            case Term::False:
                return false;
            }
            GECODE_NEVER;
            return false;
        }
        /// The FlatZinc argument of \a term over the first, second and control variable.
        static FlatZincBool
        clause_argument(Term term, const std::vector<BoolRef>& variables) {
            switch (term) {
            case Term::First:
                return variables[0];
            case Term::Second:
                return variables[1];
            case Term::Control:
                return variables[2];
            case Term::True:
                return FlatZincBool::constant(true);
            case Term::False:
                return FlatZincBool::constant(false);
            }
            GECODE_NEVER;
            return FlatZincBool();
        }
        /// The assignments of the three variables that satisfy the posting.
        static std::set<std::vector<int>>
        expected_solutions(const std::vector<Term>& positive, const std::vector<Term>& negative, ReifyMode mode) {
            std::set<std::vector<int>> solutions;
            for (int bits = 0; bits < 8; bits++) {
                const std::vector<int> values{bits & 1, (bits >> 1) & 1, (bits >> 2) & 1};
                bool disjunction = false;
                for (Term term : positive)
                    disjunction = disjunction || term_value(term, values);
                for (Term term : negative)
                    disjunction = disjunction || !term_value(term, values);
                const bool control = values[2] != 0;
                if (mode == RM_EQV ? control == disjunction : !control || disjunction)
                    solutions.insert(values);
            }
            return solutions;
        }
        /// The assignments of \a variables that \a compiled accepts.
        static std::set<std::vector<int>>
        actual_solutions(const CompiledModel& compiled, const std::vector<BoolRef>& variables) {
            std::set<std::vector<int>> solutions;
            const std::unique_ptr<ModelSpace> root = compiled.root();
            DFS<ModelSpace> search(root.get());
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                std::vector<int> values;
                values.reserve(variables.size());
                for (BoolRef variable : variables)
                    values.push_back(solution->var(variable).val());
                solutions.insert(values);
            }
            return solutions;
        }
        /// Whether the clause of \a positive and \a negative keeps its solutions.
        static bool
        keeps_solutions(const std::vector<Term>& positive, const std::vector<Term>& negative, ReifyMode mode) {
            Gecode::Model model;
            const std::vector<BoolRef> variables{model.bool_var(), model.bool_var(), model.bool_var()};
            FlatZincBoolArgs positive_args, negative_args;
            for (Term term : positive)
                positive_args << clause_argument(term, variables);
            for (Term term : negative)
                negative_args << clause_argument(term, variables);
            const Gecode::Model::Reify reification = mode == RM_EQV ? eqv(variables[2]) : imp(variables[2]);
            flatzinc_bool_clause(model, positive_args, negative_args, reification);
            branch(model, variables, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            const std::set<std::vector<int>> expected = expected_solutions(positive, negative, mode);
            for (ModelCompileLevel level : levels)
                if (actual_solutions(model.compile(level), variables) != expected)
                    return false;
            return true;
        }
        /// Whether a clause equivalent to a control posts one propagator.
        static bool
        posts_one_propagator() {
            Gecode::Model model;
            const auto x = model.bool_vars(4);
            const BoolRef control = model.bool_var();
            flatzinc_bool_clause(model, {x[0], x[1], x[2]}, {x[3]}, eqv(control));
            branch(model, x, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            branch(model, {control}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            for (ModelCompileLevel level : levels) {
                ModelCompileOptions options;
                options.level = level;
                std::size_t controlled = 0;
                const CompiledModel compiled =
                    ModelSupport::compile_observed(model, options, [&](ModelPassContext& context) {
                        for (const auto& r : ModelClause::records(context))
                            controlled += r.record.controlled();
                    });
                if (!check(controlled == 1, "one controlled clause reaches lowering") ||
                    !check(PropagatorGroup::all.size(*compiled.root()) == 1,
                           "the reified clause posts one propagator") ||
                    !check(solution_count(compiled) == 16, "every assignment of x decides the control"))
                    return false;
            }
            return true;
        }

    public:
        ReifiedClause() : Test::Base("Model::Compile::Legalize::ReifiedClause") {}
        bool
        run() override {
            if (!posts_one_propagator())
                return false;
            const std::vector<std::vector<Term>> lists = term_lists();
            for (ReifyMode mode : {RM_EQV, RM_IMP})
                for (const std::vector<Term>& positive : lists)
                    for (const std::vector<Term>& negative : lists)
                        if (!keeps_solutions(positive, negative, mode)) {
                            olog << "Reified clause lost solutions: " << (mode == RM_EQV ? "eqv" : "imp") << ", "
                                 << positive.size() << " positive and " << negative.size() << " negative terms\n";
                            return false;
                        }
            return true;
        }
    } reified_clause;

    /**
     * Boolean-integer channels: flatzinc_bool2int may make the integer a view
     * of the Boolean, while channel never does. Each case posts the same model
     * once with each and compares the solutions, which shows that the view
     * specialization keeps the meaning of the integer posting.
     */
    class BoolIntChannel : public Test::Base {
        struct Result {
            std::vector<std::string> solutions;
            Search::Statistics statistics;
        };
        static Result
        solve(const CompiledModel& artifact, const std::vector<IntRef>& integers,
              const std::vector<BoolRef>& booleans) {
            DFS<ModelSpace> search(artifact.root().get());
            Result result;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                std::ostringstream signature;
                for (const auto& variable : integers)
                    signature << solution->var(variable).val() << ',';
                signature << '|';
                for (const auto& variable : booleans)
                    signature << solution->var(variable).val() << ',';
                result.solutions.push_back(signature.str());
            }
            result.statistics = search.statistics();
            std::ranges::sort(result.solutions);
            return result;
        }
        /// How a case links a Boolean to an integer
        enum class Link { Bool2Int, Channel };
        static void
        link(Gecode::Model& model, BoolRef b, IntRef x, Link how) {
            if (how == Link::Bool2Int)
                flatzinc_bool2int(model, b, x, IPL_DOM);
            else
                channel(model, b, x, IPL_DOM);
        }
        /// A model posted with flatzinc_bool2int and its channel twin
        struct Twins {
            Gecode::Model bool2int, channel;
        };
        /// Return two copies of \a base that \a post completes, one per link
        static Twins
        twins(const Gecode::Model& base, const std::function<void(Gecode::Model&, Link)>& post) {
            Twins models{Gecode::Model(base), Gecode::Model(base)};
            post(models.bool2int, Link::Bool2Int);
            post(models.channel, Link::Channel);
            return models;
        }
        /// Return whether \a models have the same solutions at O0 to O3
        static bool
        agree(const Twins& models, const std::vector<IntRef>& integers, const std::vector<BoolRef>& booleans) {
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full})
                if (solve(models.bool2int.compile(level), integers, booleans).solutions !=
                    solve(models.channel.compile(level), integers, booleans).solutions)
                    return false;
            return true;
        }
        /// Return the pending relation \a left \a irt \a right
        static Gecode::Model::IntRelation
        relate(const Gecode::Model::IntExpr& left, IntRelType irt, const Gecode::Model::IntExpr& right) {
            switch (irt) {
            case IRT_EQ:
                return left == right;
            case IRT_NQ:
                return left != right;
            case IRT_LQ:
                return left <= right;
            case IRT_LT:
                return left < right;
            case IRT_GQ:
                return left >= right;
            default:
                return left > right;
            }
        }
        /// How a linear case is reified
        enum class Reification { None, Eqv, Imp };
        /// Post bool2int over two pairs and relate their sum to a constant or
        /// a variable for each coefficient pair, relation and reification
        static bool
        linear_cases_agree() {
            const std::pair<int, int> coefficient_cases[] = {
                {1, 1}, {-2, 3}, {Int::Limits::max / 2, -Int::Limits::max / 2}};
            const IntRelType relations[] = {IRT_EQ, IRT_NQ, IRT_LQ, IRT_LT, IRT_GQ, IRT_GR};
            for (const auto coefficients : coefficient_cases)
                for (const auto relation : relations)
                    for (const bool variable_right : {false, true})
                        for (const auto reification : {Reification::None, Reification::Eqv, Reification::Imp}) {
                            Gecode::Model base;
                            auto bb = base.bool_vars(2);
                            auto xx = base.int_vars(2, 0, 1);
                            BoolRef control = base.bool_var();
                            std::vector<IntRef> integers = {xx[0], xx[1]};
                            Gecode::Model::IntExpr right = 1;
                            if (variable_right) {
                                integers.push_back(base.int_var(0, 1));
                                right = integers.back();
                            }
                            const Twins models = twins(base, [&](Gecode::Model& m, Link how) {
                                for (unsigned int i = 2; i-- > 0;)
                                    link(m, bb[i], xx[i], how);
                                const auto sum =
                                    relate(coefficients.first * xx[0] + coefficients.second * xx[1], relation, right);
                                if (reification == Reification::None)
                                    rel(m, sum);
                                else
                                    rel(m, sum, reification == Reification::Eqv ? eqv(control) : imp(control));
                                branch(m, integers, INT_VAR_NONE(), INT_VAL_MIN());
                                branch(m, {control}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                            });
                            if (!agree(models, integers, {bb[0], bb[1], control}))
                                return false;
                        }
            return true;
        }

    public:
        BoolIntChannel() : Test::Base("Model::Compile::Legalize::BoolIntChannel") {}
        bool
        run() override {
            Gecode::Model model;
            BoolRef b = model.bool_var();
            IntRef x = model.int_var(0, 1);
            channel(model, b, x, IPL_DOM);
            rel(model, x >= 0);
            minimize(model, x);
            output(model, b);
            output(model, x);
            branch(model, {x}, INT_VAR_NONE(), INT_VAL_MIN());
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                CompiledModel compiled = model.compile(level);
                if (!compiled.has_objective() || solution_count(compiled) != 2 || solution_count(compiled) != 2)
                    return false;
            }

            Gecode::Model shape;
            auto sb = shape.bool_vars(4);
            auto sx = shape.int_vars(4, 0, 1);
            const std::vector<IntRef> shape_integers(sx.begin(), sx.end());
            const Twins shapes = twins(shape, [&](Gecode::Model& m, Link how) {
                for (unsigned int i = 4; i-- > 0;)
                    link(m, sb[i], sx[i], how);
                rel(m, sx[0] + sx[1] + sx[2] + sx[3] == 2);
                branch(m, sx, INT_VAR_NONE(), INT_VAL_MIN());
            });
            const Result specialized = solve(shapes.bool2int.compile(ModelCompileLevel::Direct), shape_integers, {});
            const Result integer = solve(shapes.channel.compile(ModelCompileLevel::Direct), shape_integers, {});
            if (!check(specialized.solutions == integer.solutions, "the view keeps the solutions") ||
                !check(specialized.statistics.node == integer.statistics.node &&
                           specialized.statistics.fail == integer.statistics.fail &&
                           specialized.statistics.depth == integer.statistics.depth,
                       "the view keeps the search shape") ||
                !check(specialized.statistics.propagate < integer.statistics.propagate,
                       "the view saves propagation at O0") ||
                !check(agree(shapes, shape_integers, {}), "the shape agrees with its channel twin at every level"))
                return false;

            Gecode::Model mixed;
            auto mb = mixed.bool_vars(2);
            auto mx = mixed.int_vars(2, 0, 1);
            IntRef my = mixed.int_var(0, 1);
            const Twins mixed_models = twins(mixed, [&](Gecode::Model& m, Link how) {
                for (unsigned int i = 0; i < 2; i++)
                    link(m, mb[i], mx[i], how);
                rel(m, mx[0] + mx[1] + my <= 1);
                branch(m, {mx[0], mx[1], my}, INT_VAR_NONE(), INT_VAL_MIN());
            });
            if (!check(agree(mixed_models, {mx[0], mx[1], my}, {mb[0], mb[1]}),
                       "a mixed sum agrees with its channel twin"))
                return false;

            Gecode::Model reified;
            auto rb = reified.bool_vars(2);
            auto rx = reified.int_vars(2, 0, 1);
            BoolRef control = reified.bool_var();
            const Twins reified_models = twins(reified, [&](Gecode::Model& m, Link how) {
                for (unsigned int i = 0; i < 2; i++)
                    link(m, rb[i], rx[i], how);
                rel(m, rx[0] + rx[1] == 1, eqv(control));
                branch(m, rx, INT_VAR_NONE(), INT_VAL_MIN());
                branch(m, {control}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            });
            Gecode::Model reified_shape;
            auto rsb = reified_shape.bool_vars(4);
            auto rsx = reified_shape.int_vars(4, 0, 1);
            BoolRef reified_shape_control = reified_shape.bool_var();
            const std::vector<IntRef> reified_shape_integers(rsx.begin(), rsx.end());
            const Twins reified_shapes = twins(reified_shape, [&](Gecode::Model& m, Link how) {
                for (unsigned int i = 4; i-- > 0;)
                    link(m, rsb[i], rsx[i], how);
                rel(m, rsx[0] + rsx[1] + rsx[2] + rsx[3] <= 2, eqv(reified_shape_control));
                branch(m, rsx, INT_VAR_NONE(), INT_VAL_MIN());
            });
            const Result reified_view =
                solve(reified_shapes.bool2int.compile(ModelCompileLevel::Direct), reified_shape_integers, {});
            const Result reified_integer =
                solve(reified_shapes.channel.compile(ModelCompileLevel::Direct), reified_shape_integers, {});
            if (!check(agree(reified_models, {rx[0], rx[1]}, {rb[0], rb[1], control}),
                       "a reified sum agrees with its channel twin") ||
                !check(reified_view.solutions == reified_integer.solutions &&
                           reified_view.statistics.node == reified_integer.statistics.node &&
                           reified_view.statistics.propagate < reified_integer.statistics.propagate,
                       "the view saves propagation in a reified sum at O0") ||
                !check(linear_cases_agree(), "every linear relation agrees with its channel twin"))
                return false;

            Gecode::Model duplicate;
            BoolRef db = duplicate.bool_var();
            IntRef dx = duplicate.int_var(0, 1);
            channel(duplicate, db, dx);
            channel(duplicate, db, dx);
            branch(duplicate, {dx}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel common = duplicate.compile(ModelCompileLevel::Advanced);
            if (common.report().common_operations != 1 || solution_count(common) != 2)
                return false;

            Gecode::Model typed;
            auto tb = typed.bool_vars(2);
            auto tx = typed.int_vars(2, 0, 1);
            const Twins typed_models = twins(typed, [&](Gecode::Model& m, Link how) {
                link(m, tb[0], tx[1], how);
                link(m, tb[1], tx[0], how);
                branch(m, tx, INT_VAR_NONE(), INT_VAL_MIN());
            });
            CompiledModel separate = typed_models.channel.compile(ModelCompileLevel::Advanced);
            if (separate.report().common_operations != 0 || solution_count(separate) != 4)
                return false;
            if (!check(agree(typed_models, std::vector<IntRef>(tx.begin(), tx.end()),
                             std::vector<BoolRef>(tb.begin(), tb.end())),
                       "crossed links agree with their channel twin"))
                return false;

            Gecode::Model preserved;
            BoolRef pb = preserved.bool_var();
            IntRef px = preserved.int_var(0, 1);
            IntRef py = preserved.int_var(0, 1);
            const Twins preserved_models = twins(preserved, [&](Gecode::Model& m, Link how) {
                link(m, pb, px, how);
                rel(m, px == py);
                rel(m, 2 * py <= 1);
                branch(m, {pb}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            });
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                CompiledModel compiled = preserved_models.bool2int.compile(level);
                if (!check(ModelSupport::printed_section(compiled, "views") == std::vector<std::string>{"i0 = b0"},
                           "a kept integer becomes one view of its Boolean") ||
                    !check(solution_count(compiled) == 1, "the kept integer has one solution"))
                    return false;
            }
            if (!check(agree(preserved_models, {px, py}, {pb}), "a kept integer agrees with its channel twin"))
                return false;

            ModelCompileOptions disabled;
            disabled.level = ModelCompileLevel::Direct;
            disabled.disable_passes = {"bool2int-to-channel"};
            if (solution_count(model.compile(disabled)) != 2)
                return false;

            Gecode::Model literals;
            for (unsigned int i = 0; i < 1024; i++)
                flatzinc_bool2int(literals, FlatZincBool::constant(true), 1);
            CompiledModel compact = literals.compile(ModelCompileLevel::Direct);
            if (compact.report().input_operations != 1024 || compact.operation_count() != 0 ||
                compact.report().lowered_int_vars != 0 || compact.report().lowered_bool_vars != 0)
                return false;

            Gecode::Model unrelated;
            try {
                channel(model, unrelated.bool_var(), x);
                return false;
            } catch (const ModelInvalidHandle&) {
                return model.operation_count() == 3;
            }
        }
    } bool_int_channel;

    class ArrayChannelConstraints : public Test::Base {
        static bool
        satisfiable(Gecode::Model& m, ModelCompileLevel l) {
            return m.compile(l).root()->status() != SS_FAILED;
        }

    public:
        ArrayChannelConstraints() : Test::Base("Model::Compile::Legalize::ArrayChannel") {}
        bool
        run() override {
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                Gecode::Model inverse;
                auto x = inverse.int_vars(3, 5, 7);
                auto y = inverse.int_vars(3, 9, 11);
                channel(inverse, {x[0], x[1], x[2]}, 5, {y[0], y[1], y[2]}, 9, IPL_DOM);
                rel(inverse, x[0] == 6);
                rel(inverse, x[1] == 7);
                rel(inverse, x[2] == 5);
                rel(inverse, y[0] == 11);
                rel(inverse, y[1] == 9);
                rel(inverse, y[2] == 10);
                if (!satisfiable(inverse, level))
                    return false;
                Gecode::Model presence;
                auto b = presence.bool_vars(3);
                auto value = presence.int_var(4, 6);
                channel(presence, {b[0], b[1], b[2]}, value, 4, IPL_DOM);
                rel(presence, b[0], IRT_EQ, 0);
                rel(presence, b[1], IRT_EQ, 0);
                rel(presence, b[2], IRT_EQ, 1);
                rel(presence, value == 6);
                if (!satisfiable(presence, level))
                    return false;
            }
            Gecode::Model duplicate;
            auto dx = duplicate.int_vars(2, 0, 1);
            auto dy = duplicate.int_vars(2, 0, 1);
            channel(duplicate, {dx[0], dx[1]}, {dy[0], dy[1]});
            channel(duplicate, {dx[0], dx[1]}, {dy[0], dy[1]});
            CompiledModel common = duplicate.compile(ModelCompileLevel::Advanced);
            if (common.report().common_operations != 1)
                return false;
            if (common.root()->status() == SS_FAILED)
                return false;
            Gecode::Model typed;
            auto tb = typed.bool_vars(2);
            auto ti = typed.int_vars(2, 0, 1);
            (void)typed.int_aux(0, 1);
            channel(typed, {tb[0], tb[1]}, ti[0]);
            channel(typed, tb[0], ti[1]);
            CompiledModel distinct = typed.compile(ModelCompileLevel::Basic);
            if (distinct.root()->status() == SS_FAILED || distinct.bool_var_count() != 2 ||
                distinct.int_var_count() != 2)
                return false;
            Gecode::Model bad;
            auto bx = bad.int_vars(2, 0, 1);
            auto by = bad.int_vars(1, 0, 1);
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            const auto revision = Inspector::revision(bad);
            try {
                channel(bad, {bx[0], bx[1]}, {by[0]});
                return false;
            } catch (const Int::ArgumentSizeMismatch&) {
                // Expected
            }
            if (Inspector::revision(bad) != revision || bad.operation_count() != 0)
                return false;
            Gecode::Model aliases;
            IntRef repeated = aliases.int_var(0, 1);
            auto ay = aliases.int_vars(2, 0, 1);
            channel(aliases, {repeated, repeated}, {ay[0], ay[1]});
            branch(aliases, {repeated, ay[0], ay[1]}, INT_VAR_NONE(), INT_VAL_MIN());
            if (solution_count(aliases.compile(ModelCompileLevel::Direct)) != 0)
                return false;
            Gecode::Model bool_alias;
            BoolRef bit = bool_alias.bool_var();
            IntRef selected = bool_alias.int_var(0, 1);
            channel(bool_alias, {bit, bit}, selected);
            branch(bool_alias, {selected}, INT_VAR_NONE(), INT_VAL_MIN());
            if (solution_count(bool_alias.compile(ModelCompileLevel::Basic)) != 0)
                return false;
            Gecode::Model negative;
            auto nx = negative.int_vars(2, -2, -1);
            auto ny = negative.int_vars(2, 3, 4);
            channel(negative, {nx[0], nx[1]}, -2, {ny[0], ny[1]}, 3);
            rel(negative, nx[0] == -2);
            rel(negative, nx[1] == -1);
            rel(negative, ny[0] == 3);
            rel(negative, ny[1] == 4);
            branch(negative, {nx[0], nx[1], ny[0], ny[1]}, INT_VAR_NONE(), INT_VAL_MIN());
            Gecode::Model normalized;
            auto zx = normalized.int_vars(2, 0, 1);
            auto zy = normalized.int_vars(2, 0, 1);
            channel(normalized, {zx[0], zx[1]}, {zy[0], zy[1]});
            rel(normalized, zx[0] == 0);
            rel(normalized, zx[1] == 1);
            rel(normalized, zy[0] == 0);
            rel(normalized, zy[1] == 1);
            branch(normalized, {zx[0], zx[1], zy[0], zy[1]}, INT_VAR_NONE(), INT_VAL_MIN());
            if (solution_count(negative.compile(ModelCompileLevel::Full)) !=
                solution_count(normalized.compile(ModelCompileLevel::Direct)))
                return false;
            Gecode::Model negative_bool;
            auto nb = negative_bool.bool_vars(2);
            auto nv = negative_bool.int_var(-2, -1);
            channel(negative_bool, {nb[0], nb[1]}, nv, -2);
            rel(negative_bool, nb[0], IRT_EQ, 0);
            rel(negative_bool, nb[1], IRT_EQ, 1);
            rel(negative_bool, nv == -1);
            if (!satisfiable(negative_bool, ModelCompileLevel::Basic))
                return false;
            Gecode::Model limits;
            auto lx = limits.int_vars(1, 0, 0);
            auto ly = limits.int_vars(1, 0, 0);
            const auto limit_revision = Inspector::revision(limits);
            try {
                channel(limits, {lx[0]}, Int::Limits::max + 1, {ly[0]}, 0);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            try {
                channel(limits, {lx[0]}, 0, {ly[0]}, Int::Limits::min - 1);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            if (Inspector::revision(limits) != limit_revision || limits.operation_count() != 0)
                return false;
            Gecode::Model bounded;
            IntRef high = bounded.int_var(Int::Limits::max, Int::Limits::max), zero = bounded.int_var(0, 0);
            channel(bounded, {high}, Int::Limits::max, {zero}, 0);
            if (!satisfiable(bounded, ModelCompileLevel::Direct))
                return false;
            Gecode::Model scaled;
            auto sx = scaled.int_vars(32, 0, 31);
            auto sy = scaled.int_vars(32, 0, 31);
            std::vector<IntRef> vx(sx.begin(), sx.end()), vy(sy.begin(), sy.end());
            for (int i = 0; i < 512; i++)
                channel(scaled, vx, vy);
            return scaled.compile(ModelCompileLevel::Direct).operation_count() == 512;
        }
    } array_channel_constraints;

    class CompactCumulativeLegalization : public Test::Base {
        static Gecode::Model
        record(int n, int horizon, bool fixed_capacity = false, bool fixed_demand = false) {
            Gecode::Model model;
            const auto starts = model.int_vars(n, 0, horizon), durations = model.int_vars(n, 1, 1);
            const auto demands = model.int_vars(n, 1, fixed_demand ? 1 : 2);
            const auto capacity = model.int_var(1, fixed_capacity ? 1 : 4);
            cumulative(model, capacity, std::vector<IntRef>(starts.begin(), starts.end()),
                       std::vector<IntRef>(durations.begin(), durations.end()),
                       std::vector<IntRef>(demands.begin(), demands.end()));
            return model;
        }
        /// The records of a compile right before lowering preparation
        struct Primitives {
            std::size_t linears = 0, reified = 0, connectives = 0, terms = 0;
            bool equivalences = true, conjunctions = true, cumulative = false;
        };
        static Primitives
        primitives(const ModelPassContext& context) {
            Primitives found;
            for (const auto& linear : ModelSupport::int_linears(context)) {
                ++found.linears;
                found.terms += linear.terms.size();
            }
            for (const auto& reified : ModelReifiedLinear::records(context)) {
                ++found.reified;
                found.terms += ModelReifiedLinear::terms(context, reified.index).size();
                found.equivalences = found.equivalences && reified.record.reification().mode == RM_EQV &&
                                     !reified.record.reification().literal;
            }
            for (const auto& connective : ModelBoolConnective::records(context)) {
                ++found.connectives;
                found.conjunctions = found.conjunctions &&
                                     connective.record.opcode() == ModelBoolConnectiveOpcode::And &&
                                     !connective.record.constant_left() && !connective.record.constant_right() &&
                                     !connective.record.constant_result();
            }
            found.cumulative = !ModelCumulative::records(context).empty();
            return found;
        }
        /// Return the number of printed operations of \a compiled in family \a family
        static std::size_t
        printed_operations(const CompiledModel& compiled, std::string_view family) {
            std::size_t count = 0;
            for (const auto& line : ModelSupport::printed_section(compiled, "operations")) {
                std::istringstream fields(line);
                std::string index, name;
                fields >> index >> name;
                count += name == family;
            }
            return count;
        }
        /**
         * Return whether compiling the \a n tasks of \a model with \a options
         * gives the compact primitives: 4n^2 linears, equivalence-reified
         * linears, conjunctions without constants and ites, with 5n^2+n linear
         * terms in all, no cumulative, and no retained auxiliary.
         */
        static bool
        compact_primitives(const Gecode::Model& model, const ModelCompileOptions& options, int n) {
            Primitives found;
            const CompiledModel compiled = ModelSupport::compile_observed(
                model, options, [&](ModelPassContext& context) { found = primitives(context); });
            const auto size = static_cast<std::size_t>(n);
            const std::size_t operations = 4 * size * size;
            const std::size_t ites = printed_operations(compiled, "ite");
            const auto root = compiled.root();
            // Root retention has no public view: the retained arrays of the
            // root show that the compiled model keeps only the inputs.
            return check(compiled.operation_count() == operations, "the compact form has 4n^2 operations") &&
                   check(found.linears + found.reified + found.connectives + ites == operations,
                         "every operation is a linear, reified linear, conjunction or ite") &&
                   check(found.terms == (5 * size * size) + size, "the linears have 5n^2+n terms") &&
                   check(found.equivalences, "every reified linear is an equivalence on a variable") &&
                   check(found.conjunctions, "every connective is a conjunction of variables") &&
                   check(!found.cumulative, "no cumulative is left") &&
                   check(Inspector::retained_ints(*root).size() == 3 * n + 1, "only the input integers are kept") &&
                   check(Inspector::retained_bools(*root).size() == 0, "no Boolean is kept");
        }

    public:
        CompactCumulativeLegalization() : Test::Base("Model::Compile::Legalize::CompactCumulative") {}
        bool
        run() override {
            ModelCompileOptions o0;
            o0.level = ModelCompileLevel::Direct;
            for (int n : {2, 3, 5}) {
                const auto compiled = record(n, 8).compile(o0);
                if (compiled.int_var_count() != 3 * n + 1 + n * n + n + 1 ||
                    compiled.bool_var_count() != 3 * n * n - 2 * n || !compact_primitives(record(n, 8), o0, n))
                    return false;
            }
            auto model = record(2, 4);
            const auto small = model.compile(ModelCompileLevel::Direct);
            auto small_root = small.root();
            const auto small_before = PropagatorGroup::all.size(*small_root);
            if (small_root->status() == SS_FAILED)
                return false;
            const auto small_after = PropagatorGroup::all.size(*small_root);
            // Primitive inspection above precedes every wide root construction.
            for (int horizon : {1000000000, Int::Limits::max - 1}) {
                const auto wide = record(2, horizon).compile(ModelCompileLevel::Direct);
                if (!compact_primitives(record(2, horizon), o0, 2) || wide.int_var_count() != small.int_var_count() ||
                    wide.bool_var_count() != small.bool_var_count() ||
                    wide.operation_count() != small.operation_count())
                    return false;
                for (int repeat = 0; repeat < 2; repeat++) {
                    auto root = wide.root();
                    if (PropagatorGroup::all.size(*root) != small_before || root->status() == SS_FAILED ||
                        PropagatorGroup::all.size(*root) != small_after)
                        return false;
                }
            }
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full}) {
                ModelCompileOptions options;
                options.level = level;
                const auto names = model_compile_pipeline(options);
                const auto compact = std::ranges::find(names, "compact-cumulative-legalization");
                const auto table = std::ranges::find(names, "auto-table");
                const auto normalization = std::ranges::find(names, "normalization");
                if (compact == names.end() || (table != names.end() && table >= compact) ||
                    (normalization != names.end() && compact >= normalization))
                    return false;
                options.disable_passes = {"compact-cumulative-legalization"};
                if (Gecode::Model().compile(options).operation_count() != 0 ||
                    record(1, 4).compile(options).operation_count() != 1 ||
                    record(2, 4, true).compile(options).operation_count() != 1 ||
                    record(2, 4, false, true).compile(options).operation_count() != 1)
                    return false;
                try {
                    (void)model.compile(options);
                    return false;
                } catch (const ModelInvalidArgument& error) {
                    if (!std::string(error.what()).contains("compact-cumulative-legalization"))
                        return false;
                }
            }
            ModelCompileOptions missing;
            missing.level = ModelCompileLevel::Direct;
            model_replace_pass(missing, "compact-cumulative-legalization", [](ModelPassContext&) {});
            if (record(2, 4, true).compile(missing).operation_count() != 1)
                return false;
            try {
                (void)model.compile(missing);
                return false;
            } catch (const ModelInvalidState& error) {
                if (!std::string(error.what()).contains("compact-cumulative-legalization"))
                    return false;
            }
            bool before = false, after = false, delegated = false;
            ModelCompileOptions extension;
            extension.level = ModelCompileLevel::Direct;
            model_add_pass(extension, "test/before-compact",
                           ModelPassPlacement::before("compact-cumulative-legalization"),
                           [&](ModelPassContext& context) {
                               before = context.int_domains().size() == 7 && context.bool_domains().empty();
                           });
            model_replace_pass(extension, "compact-cumulative-legalization", [&](ModelPassContext& context) {
                delegated = true;
                context.run_builtin();
            });
            model_add_pass(extension, "test/after-compact",
                           ModelPassPlacement::after("compact-cumulative-legalization"),
                           [&](ModelPassContext& context) {
                               after = context.int_domains().size() == 14 && context.bool_domains().size() == 8;
                           });
            const auto extended = model.compile(extension);
            if (!before || !after || !delegated || !compact_primitives(model, extension, 2) ||
                extended.root()->status() == SS_FAILED)
                return false;

            // A modest payload with repeated identities still exceeds the native
            // Boolean-array limit after quadratic expansion. Reject before allocation.
            Gecode::Model too_many;
            const auto start = too_many.int_var(0, 1), duration = too_many.int_var(1, 1);
            const auto demand = too_many.int_var(1, 2), capacity = too_many.int_var(1, 4);
            cumulative(too_many, capacity, std::vector<IntRef>(26756, start), std::vector<IntRef>(26756, duration),
                       std::vector<IntRef>(26756, demand));
            try {
                (void)too_many.compile(ModelCompileLevel::Direct);
                return false;
            } catch (const ModelLimitExceeded& error) {
                if (!std::string(error.what()).contains("Boolean variable index exhausted"))
                    return false;
            }
            Gecode::Model invalid;
            const auto edge = invalid.int_var(Int::Limits::max, Int::Limits::max);
            const auto positive = invalid.int_var(1, 1), usage = invalid.int_var(1, 2);
            const auto cap = invalid.int_var(1, 4);
            try {
                cumulative(invalid, cap, {edge, edge}, {positive, positive}, {usage, usage});
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            return true;
        }
    } compact_cumulative_legalization;

    /// The values of the solutions of \a compiled, read by \a values.
    template <class Values>
    std::set<std::vector<int>>
    solution_values(const CompiledModel& compiled, Values values) {
        std::set<std::vector<int>> solutions;
        DFS<ModelSpace> search(compiled.root().get());
        while (std::unique_ptr<ModelSpace> solution{search.next()})
            solutions.insert(values(*solution));
        return solutions;
    }

    class FlexibleUnaryLegalization : public Test::Base {
        /// Two tasks with starts and durations in 0..2 on one unary resource.
        struct Tasks {
            Gecode::Model model;
            std::vector<IntRef> starts, durations;
            std::vector<BoolRef> present;
        };
        static Tasks
        record(bool optional) {
            Tasks tasks;
            for (int i = 0; i < 2; i++) {
                tasks.starts.push_back(tasks.model.int_var(0, 2));
                tasks.durations.push_back(tasks.model.int_var(0, 2));
                if (optional)
                    tasks.present.push_back(tasks.model.bool_var());
            }
            if (optional)
                gecode_schedule_unary(tasks.model, tasks.starts, tasks.durations, tasks.present);
            else
                gecode_schedule_unary(tasks.model, tasks.starts, tasks.durations);
            std::vector<IntRef> searched = tasks.starts;
            searched.insert(searched.end(), tasks.durations.begin(), tasks.durations.end());
            branch(tasks.model, searched, INT_VAR_NONE(), INT_VAL_MIN());
            if (optional)
                branch(tasks.model, tasks.present, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            return tasks;
        }
        /// The assignments of start, duration and presence of both tasks in
        /// which no two present tasks of positive duration overlap.
        static std::set<std::vector<int>>
        expected(bool optional) {
            std::set<std::vector<int>> out;
            for (int s0 = 0; s0 <= 2; s0++)
                for (int d0 = 0; d0 <= 2; d0++)
                    for (int s1 = 0; s1 <= 2; s1++)
                        for (int d1 = 0; d1 <= 2; d1++)
                            for (int p0 = optional ? 0 : 1; p0 <= 1; p0++)
                                for (int p1 = optional ? 0 : 1; p1 <= 1; p1++) {
                                    const bool overlap = p0 && p1 && d0 > 0 && d1 > 0 && s0 < s1 + d1 && s1 < s0 + d0;
                                    if (!overlap)
                                        out.insert({s0, d0, s1, d1, p0, p1});
                                }
            return out;
        }
        /// Return whether the flexible unary of \a model reaches lowering as one
        /// cumulative of the \a optional kind, with unit demands and capacity
        /// when required
        static bool
        lowers_as_unit_cumulative(const Gecode::Model& model, const ModelCompileOptions& options, bool optional) {
            bool one_row = false, unit = true;
            (void)ModelSupport::compile_observed(model, options, [&](ModelPassContext& context) {
                const auto rows = ModelCumulative::records(context);
                const auto kind = optional ? ModelCumulativeKind::Cumulatives : ModelCumulativeKind::Cumulative;
                one_row = rows.size() == 1 && rows[0].record.kind() == kind;
                if (!one_row || optional)
                    return;
                // The starts and durations, then one demand per task.
                const auto variables = ModelCumulative::variables(context, rows[0].index);
                const auto domains = context.int_domains();
                unit = variables.size() == 6 && !rows[0].record.constant_capacity();
                for (std::size_t i = 4; unit && i < variables.size(); i++)
                    unit = domains[variables[i]].min == 1 && domains[variables[i]].max == 1;
                const auto capacity = domains[rows[0].record.capacity()];
                unit = unit && capacity.min == 1 && capacity.max == 1;
            });
            return check(one_row, "flexible unary lowers as one unit cumulative row") &&
                   check(unit, "required flexible unary uses unit demands and capacity");
        }
        static std::set<std::vector<int>>
        solved(const Tasks& tasks, const CompiledModel& compiled) {
            return solution_values(compiled, [&](const ModelSpace& solution) {
                std::vector<int> values;
                for (int i = 0; i < 2; i++) {
                    values.push_back(solution.var(tasks.starts[i]).val());
                    values.push_back(solution.var(tasks.durations[i]).val());
                }
                for (int i = 0; i < 2; i++)
                    values.push_back(tasks.present.empty() ? 1 : solution.var(tasks.present[i]).val());
                return values;
            });
        }

    public:
        FlexibleUnaryLegalization() : Test::Base("Model::Compile::Legalize::FlexibleUnary") {}
        bool
        run() override {
            const char* pass = "flexible-unary-legalization";
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full}) {
                ModelCompileOptions options;
                options.level = level;
                const auto names = model_compile_pipeline(options);
                const auto flexible = std::ranges::find(names, pass);
                const auto span = std::ranges::find(names, "alternative-span-legalization");
                const auto optional = std::ranges::find(names, "optional-cumulatives-legalization");
                const auto compact = std::ranges::find(names, "compact-cumulative-legalization");
                if (!check(flexible != names.end() && span < flexible && flexible < optional && flexible < compact,
                           "every preset runs flexible-unary-legalization before "
                           "its cumulative consumers"))
                    return false;
                for (bool is_optional : {false, true}) {
                    const Tasks tasks = record(is_optional);
                    const CompiledModel compiled = tasks.model.compile(options);
                    if (!check(solved(tasks, compiled) == expected(is_optional),
                               "flexible unary solutions are the non-overlapping "
                               "assignments"))
                        return false;
                    if (level == ModelCompileLevel::Direct &&
                        !lowers_as_unit_cumulative(tasks.model, options, is_optional))
                        return false;
                }
                options.disable_passes = {pass};
                try {
                    (void)record(false).model.compile(options);
                    return check(false, "a retained flexible unary rejects disabling");
                } catch (const ModelInvalidArgument& error) {
                    if (!check(std::string(error.what())
                                   .contains(std::string("retained flexible unary operation "
                                                         "requires pass '") +
                                             pass + "'"),
                               "the rejection names the retained operation and pass"))
                        return false;
                }
                Gecode::Model fixed;
                const auto starts = fixed.int_vars(2, 0, 2);
                unary(fixed, starts, IntArgs({1, 2}));
                if (!check(fixed.compile(options).operation_count() == 1,
                           "disabling is accepted without a flexible unary"))
                    return false;
            }
            Gecode::Model negative;
            const auto start = negative.int_var(0, 1), duration = negative.int_var(-1, 1);
            try {
                gecode_schedule_unary(negative, {start}, {duration});
                return check(false, "a negative duration is rejected at posting");
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            return true;
        }
    } flexible_unary_legalization;

    class FrontendOffsets : public Test::Base {
        /// The node, edge and terminal values of the solutions of a graph
        /// over three nodes, with its terminals shifted by \a offset.
        struct Graph {
            Gecode::Model model;
            std::vector<BoolRef> nodes, edges;
            std::vector<IntRef> terminals;
        };
        static Graph
        graph(int offset, int terminals) {
            Graph g;
            for (int i = 0; i < 3; i++) {
                g.nodes.push_back(g.model.bool_var());
                g.edges.push_back(g.model.bool_var());
            }
            for (int i = 0; i < terminals; i++)
                g.terminals.push_back(g.model.int_var(offset, offset + 2));
            return g;
        }
        /// Return the offsets of the graph records of \a model as the first
        /// legalization receives them, each family in record order
        static std::vector<int>
        graph_offsets(const Gecode::Model& model) {
            std::vector<int> offsets;
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Direct;
            (void)ModelSupport::compile_observed(
                model, options,
                [&](ModelPassContext& context) {
                    for (const auto& r : ModelReachability::records(context))
                        offsets.push_back(r.record.offset());
                    for (const auto& r : ModelTree::records(context))
                        offsets.push_back(r.record.offset());
                    for (const auto& r : ModelWeightedTree::records(context))
                        offsets.push_back(r.record.offset());
                    for (const auto& r : ModelGraphPath::records(context))
                        offsets.push_back(r.record.offset());
                    for (const auto& r : ModelSteiner::records(context))
                        offsets.push_back(r.record.offset());
                },
                ModelPassPlacement::before("graph-legalization"));
            return offsets;
        }
#ifdef GECODE_HAS_SET_VARS
        /// Return the offsets of the set selection records of \a model as the
        /// first legalization receives them
        static std::vector<int>
        set_select_offsets(const Gecode::Model& model) {
            std::vector<int> offsets;
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Direct;
            (void)ModelSupport::compile_observed(
                model, options,
                [&](ModelPassContext& context) {
                    for (const auto& r : ModelSetArray::records(context))
                        if (r.record.kind() == ModelSetArrayKind::SelectVar ||
                            r.record.kind() == ModelSetArrayKind::SelectConst)
                            offsets.push_back(r.record.offset());
                },
                ModelPassPlacement::before("graph-legalization"));
            return offsets;
        }
#endif
        static std::set<std::vector<int>>
        solved(Graph& g, int offset, ModelCompileLevel level) {
            branch(g.model, g.nodes, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            branch(g.model, g.edges, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            branch(g.model, g.terminals, INT_VAR_NONE(), INT_VAL_MIN());
            return solution_values(g.model.compile(level), [&](const ModelSpace& solution) {
                std::vector<int> values;
                values.reserve(g.nodes.size());
                for (const auto& x : g.nodes)
                    values.push_back(solution.var(x).val());
                for (const auto& x : g.edges)
                    values.push_back(solution.var(x).val());
                for (const auto& x : g.terminals)
                    values.push_back(solution.var(x).val() - offset);
                return values;
            });
        }

    public:
        FrontendOffsets() : Test::Base("Model::Compile::Legalize::FrontendOffsets") {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Full}) {
                Graph shifted = graph(1, 1), native = graph(0, 1);
                gecode_reachable(shifted.model, IntArgs({1, 2, 3}), IntArgs({2, 3, 1}), shifted.terminals[0],
                                 shifted.nodes, shifted.edges, 1, true);
                dreachable(native.model, IntArgs({0, 1, 2}), IntArgs({1, 2, 0}), native.terminals[0], native.nodes,
                           native.edges);
                if (!check(graph_offsets(shifted.model) == std::vector<int>({1}),
                           "an offset reachability record carries its offset"))
                    return false;
                const auto reachable = solved(shifted, 1, level);
                if (!check(!reachable.empty() && reachable == solved(native, 0, level),
                           "offset reachability equals the zero-based form"))
                    return false;
                Graph path_shifted = graph(1, 2), path_native = graph(0, 2);
                gecode_path(path_shifted.model, IntArgs({1, 2, 1}), IntArgs({2, 3, 3}), path_shifted.terminals[0],
                            path_shifted.terminals[1], path_shifted.nodes, path_shifted.edges, 1, false);
                graph_path(path_native.model, IntArgs({0, 1, 0}), IntArgs({1, 2, 2}), path_native.terminals[0],
                           path_native.terminals[1], path_native.nodes, path_native.edges);
                const auto paths = solved(path_shifted, 1, level);
                if (!check(!paths.empty() && paths == solved(path_native, 0, level),
                           "offset paths equal the zero-based form"))
                    return false;
            }
            Gecode::Model outside;
            const auto selected = outside.bool_vars(2);
            try {
                gecode_reachable(outside, IntArgs({1}), IntArgs({3}), 1, selected, {outside.bool_var()}, 1, false);
                return check(false, "an endpoint beyond the offset nodes is rejected");
            } catch (const ModelOutOfRange&) {
                // Expected
            }
#ifdef GECODE_HAS_SET_VARS
            const std::vector<IntSet> constants{IntSet({1}), IntSet(2, 3)};
            for (bool constant : {true, false}) {
                auto select = [&](bool offset_form) {
                    Gecode::Model m;
                    std::vector<SetRef> sets;
                    sets.reserve(2);
                    for (int i = 0; i < 2; i++)
                        sets.push_back(m.set_var(IntSet::empty, IntSet(0, 1)));
                    const auto selector = m.set_var(IntSet::empty, IntSet(0, 3));
                    const auto result = m.set_var(IntSet::empty, IntSet(0, 3));
                    const IntSet universe(0, 3);
                    if (offset_form) {
                        if (constant)
                            gecode_array_set_element(m, SOT_UNION, constants, 1, selector, result, universe);
                        else
                            gecode_array_set_element(m, SOT_UNION, sets, 1, selector, result, universe);
                    } else {
                        // The selection the FlatZinc route used to post.
                        rel(m, selector, SRT_DISJOINT, m.set_var(IntSet(0, 0), IntSet(0, 0)));
                        if (constant) {
                            std::vector<IntSet> front{IntSet::empty};
                            front.insert(front.end(), constants.begin(), constants.end());
                            element(m, SOT_UNION, front, selector, result, universe);
                        } else {
                            std::vector<SetRef> front{m.set_var(IntSet::empty, IntSet::empty)};
                            front.insert(front.end(), sets.begin(), sets.end());
                            element(m, SOT_UNION, front, selector, result, universe);
                        }
                    }
                    if (offset_form && !check(set_select_offsets(m) == std::vector<int>({1}),
                                              "an offset set selection record carries its offset"))
                        return std::set<std::vector<int>>();
                    std::vector<SetRef> searched = sets;
                    searched.push_back(selector);
                    searched.push_back(result);
                    branch(m, searched, SET_VAR_NONE(), SET_VAL_MIN_INC());
                    return solution_values(m.compile(ModelCompileLevel::Direct), [&](const ModelSpace& solution) {
                        std::vector<int> values;
                        for (const auto& x : searched) {
                            for (SetVarGlbValues v(solution.var(x)); v(); ++v)
                                values.push_back(v.val());
                            values.push_back(-1);
                        }
                        return values;
                    });
                };
                const auto offset_solutions = select(true);
                if (!check(!offset_solutions.empty() && offset_solutions == select(false),
                           "offset set selection equals the shifted native form"))
                    return false;
            }
            Gecode::Model negative;
            try {
                gecode_array_set_element(negative, SOT_UNION, constants, -1,
                                         negative.set_var(IntSet::empty, IntSet(0, 3)),
                                         negative.set_var(IntSet::empty, IntSet(0, 3)), IntSet(0, 3));
                return check(false, "a negative set selection offset is rejected");
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
#endif
            return true;
        }
    } frontend_offsets;

    class RegularToDfaPass : public Test::Base {
    public:
        RegularToDfaPass() : Test::Base("Model::Compile::Legalize::RegularToDfa") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(3, 1, 2);
            IntArgs transitions({1, 2, 2, 1});
            regular(model, std::vector<IntRef>(x.begin(), x.end()), 2, 2, transitions, 1, IntSet({1}), IPL_DOM);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel direct = model.compile(ModelCompileLevel::Direct);
            CompiledModel basic = model.compile(ModelCompileLevel::Basic);
            const auto records = Compiled::Automaton::records(direct);
            if (records.size() != 1 || records[0].ipl() != IPL_DOM)
                return false;
            for (const auto& names : {direct.pass_names(), basic.pass_names()})
                if (std::ranges::find(names, "regular-to-dfa") == names.end())
                    return false;

            Gecode::Model nfa;
            auto nx = nfa.int_vars(2, 1, 2);
            regular_nfa(nfa, std::vector<IntRef>(nx.begin(), nx.end()), 2, 2,
                        {IntSet({1, 2}), IntSet({1}), IntSet({2}), IntSet({1})}, 1, IntSet({2}));
            CompiledModel legalized = nfa.compile(ModelCompileLevel::Direct);
            if (Compiled::Automaton::records(legalized).size() != 1)
                return false;
            Gecode::Model weighted;
            auto wx = weighted.int_vars(2, 1, 2);
            auto cost = weighted.int_var(0, 20);
            cost_regular(weighted, std::vector<IntRef>(wx.begin(), wx.end()), 2, 2, IntArgs({1, 2, 2, 1}), 1,
                         IntSet({2}), IntArgs({1, 3, 2, 4}), cost);
            CompiledModel weighted_direct = weighted.compile(ModelCompileLevel::Direct);
            const auto weighted_records = Compiled::Automaton::cost_records(weighted_direct);
            const auto weighted_costs = Compiled::Automaton::costs(weighted_direct, 0);
            if (weighted_records.size() != 1 || weighted_records[0].states() != 2 ||
                weighted_records[0].symbols() != 2 || weighted_costs.size() != 4 || weighted_costs[3] != 4)
                return false;
            Gecode::Model malformed;
            auto mx = malformed.int_vars(1, 1, 2);
            auto mc = malformed.int_var(-10, 10);
            try {
                cost_regular(malformed, std::vector<IntRef>(mx.begin(), mx.end()), 1, 2, IntArgs({1, 2}), 1,
                             IntSet({1}), IntArgs({0, 1}), mc);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            try {
                regular_nfa(malformed, std::vector<IntRef>(mx.begin(), mx.end()), 1, 2, {IntSet({1}), IntSet({2})}, 1,
                            IntSet({1}));
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (malformed.operation_count() != 0)
                return false;

            ModelCompileOptions disabled;
            disabled.level = ModelCompileLevel::Direct;
            disabled.disable_passes = {"regular-to-dfa"};
            const auto disabled_names = model_compile_pipeline(disabled);
            if (std::ranges::find(disabled_names, "regular-to-dfa") != disabled_names.end())
                return false;
            // Raw cost-regular operations also need the DFA rewrite.
            auto rejects_disabled = [&](const Gecode::Model& retained) {
                try {
                    (void)retained.compile(disabled);
                    return false;
                } catch (const ModelInvalidArgument& error) {
                    return std::string(error.what())
                        .contains("retained regular operation requires pass 'regular-to-dfa'");
                }
            };
            if (!rejects_disabled(model) || !rejects_disabled(weighted))
                return false;
            return Gecode::Model().compile(disabled).pass_names() == disabled_names;
        }
    } regular_to_dfa_pass;

    /// Whether \a a and \a b hold the same costs.
    bool
    same_costs(std::span<const int> a, std::span<const int> b) {
        return std::ranges::equal(a, b);
    }

    /*
     * A compile through a const reference shares the automata of the model
     * with the compile store, so regular-to-dfa must copy them before it
     * edits them. Whether the stores share them is a memory property; the
     * printed source model shows that the compiles leave it unchanged.
     */
    class RegularToDfaSharedAutomata : public Test::Base {
    public:
        RegularToDfaSharedAutomata() : Test::Base("Model::Compile::Legalize::RegularToDfaSharedAutomata") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(3, 1, 2);
            auto c1 = model.int_var(0, 20), c2 = model.int_var(0, 20);
            cost_regular(model, {x[0], x[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet({2}), IntArgs({1, 3, 2, 4}), c1);
            regular(model, {x[0], x[1], x[2]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet({1}), IPL_DOM);
            regular_nfa(model, {x[1], x[2]}, 2, 2, {IntSet({1, 2}), IntSet({1}), IntSet({2}), IntSet({1})}, 1,
                        IntSet({2}));
            cost_regular(model, {x[1], x[2]}, 2, 2, IntArgs({2, 1, 1, 2}), 1, IntSet({1, 2}), IntArgs({0, 1, 1, 0}),
                         c2);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            std::ostringstream before;
            print(before, model);
            CompiledModel first = model.compile(ModelCompileLevel::Direct);
            CompiledModel second = model.compile(ModelCompileLevel::Direct);
            Gecode::Model copy(model);
            CompiledModel moved = std::move(copy).compile(ModelCompileLevel::Direct);
            std::ostringstream after;
            print(after, model);
            if (!check(after.str() == before.str(), "source automata unchanged"))
                return false;
            for (const CompiledModel* artifact : {&first, &second, &moved})
                if (!check(
                        Compiled::Automaton::records(*artifact).size() == 2 &&
                            Compiled::Automaton::cost_records(*artifact).size() == 2 &&
                            same_costs(Compiled::Automaton::costs(*artifact, 1), Compiled::Automaton::costs(first, 1)),
                        "compiled automata"))
                    return false;
            return check(solution_count(first) == solution_count(moved), "solution count");
        }
    } regular_to_dfa_shared_automata;

    class CountGlobalConstraints : public Test::Base {
        class Native : public Space {
        public:
            Native(int result_value, int control_value, ReifyMode mode) {
                IntVar x(*this, 0, 0), value(*this, 0, 0);
                IntVar actual(*this, 0, 1), result(*this, result_value, result_value);
                BoolVar predicate(*this, 0, 1), control(*this, control_value, control_value);
                count(*this, IntVarArgs({x}), value, IRT_EQ, actual);
                rel(*this, actual, IRT_EQ, result, Reify(predicate, RM_EQV));
                if (mode == RM_EQV)
                    rel(*this, predicate, BOT_EQV, control, 1);
                else if (mode == RM_IMP)
                    rel(*this, control, BOT_IMP, predicate, 1);
                else
                    rel(*this, predicate, BOT_IMP, control, 1);
            }
            /// Constructor for cloning \a source
            // NOLINTNEXTLINE(modernize-use-equals-default)
            Native(Native& source) : Space(source) {}
            Space*
            copy() override {
                return new Native(*this);
            }
        };

        static bool
        reification_truth_table() {
            bool correct = true;
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full})
                for (auto mode : {RM_EQV, RM_IMP, RM_RIMP})
                    for (int result = 0; result <= 1; result++)
                        for (int control = 0; control <= 1; control++) {
                            Native native(result, control, mode);
                            const bool expected = native.status() != SS_FAILED;
                            for (bool literal : {false, true}) {
                                Gecode::Model model;
                                IntRef x = model.int_var(0, 0), value = model.int_var(0, 0);
                                IntRef n = model.int_var(result, result);
                                BoolRef b = literal ? BoolRef() : model.bool_var(control, control);
                                const Gecode::Model::Reify q = literal ? (mode == RM_EQV   ? eqv(control != 0)
                                                                          : mode == RM_IMP ? imp(control != 0)
                                                                                           : rimp(control != 0))
                                                                       : (mode == RM_EQV   ? eqv(b)
                                                                          : mode == RM_IMP ? imp(b)
                                                                                           : rimp(b));
                                try {
                                    count(model, {x}, value, IRT_EQ, n, q, IPL_DOM);
                                    if ((model.compile(level).root()->status() != SS_FAILED) == expected)
                                        continue;
                                    olog << "count truth mismatch";
                                } catch (const ModelInvalidArgument& error) {
                                    olog << "count rejected control: " << error.what();
                                }
                                olog << " level=" << static_cast<int>(level) << " mode=" << std::to_underlying(mode)
                                     << " result=" << result << " control=" << control << " literal=" << literal
                                     << '\n';
                                correct = false;
                            }
                        }
            Gecode::Model shifted;
            IntRef x = shifted.int_var(0, 0), value = shifted.int_var(0, 0);
            IntRef result = shifted.int_var(1, 1);
            (void)shifted.bool_var(0, 0);
            BoolRef control = shifted.bool_var(1, 1);
            count(shifted, {x}, value, IRT_EQ, result, eqv(control));
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full})
                if (shifted.compile(level).root()->status() == SS_FAILED) {
                    olog << "count lost nonzero control index level=" << static_cast<int>(level) << '\n';
                    correct = false;
                }
            return correct;
        }
        static bool
        satisfiable(Gecode::Model& model) {
            return model.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED;
        }
        /// A global cardinality record with bounds as lowering preparation
        /// receives it
        struct BoundsRow {
            ModelCountGlobalKind kind;
            bool constant_value, constant_result, reified, closed, optional;
            IntPropLevel ipl;
            std::vector<int> values, bounds;
        };
        static std::vector<BoundsRow>
        bounds_rows(const Gecode::Model& model) {
            std::vector<BoundsRow> rows;
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Direct;
            (void)ModelSupport::compile_observed(model, options, [&](ModelPassContext& context) {
                for (const auto& r : ModelCountGlobal::records(context)) {
                    const auto values = ModelCountGlobal::values(context, r.index);
                    const auto bounds = ModelCountGlobal::bounds(context, r.index);
                    rows.push_back({r.record.kind(), r.record.constant_value(), r.record.constant_result(),
                                    r.record.reification().reified(), r.record.closed(), r.record.optional(),
                                    r.record.ipl(), std::vector<int>(values.begin(), values.end()),
                                    std::vector<int>(bounds.begin(), bounds.end())});
                }
            });
            return rows;
        }
        /// Return whether global cardinality over two fixed variables in
        /// minimum..maximum fails exactly when the bounds are violated
        static bool
        open_bounds_hold(int minimum, int maximum, const IntArgs& cover, const IntArgs& lower, const IntArgs& upper,
                         std::size_t expected_operations) {
            for (int left = minimum; left <= maximum; left++)
                for (int right = minimum; right <= maximum; right++) {
                    Gecode::Model candidate;
                    auto variables = candidate.int_vars(2, minimum, maximum);
                    rel(candidate, variables[0] == left);
                    rel(candidate, variables[1] == right);
                    gecode_global_cardinality(candidate, {variables[0], variables[1]}, cover, lower, upper, IPL_DOM);
                    CompiledModel compiled = candidate.compile(ModelCompileLevel::Direct);
                    bool expected = true;
                    for (int c = 0; c < cover.size(); c++) {
                        const int occurrences = (left == cover[c]) + (right == cover[c]);
                        expected = expected && occurrences >= lower[c] && occurrences <= upper[c];
                    }
                    if ((compiled.root()->status() != SS_FAILED) != expected ||
                        compiled.operation_count() != expected_operations + 2 || compiled.bool_var_count() != 0)
                        return false;
                }
            return true;
        }

    public:
        CountGlobalConstraints() : Test::Base("Model::Compile::Legalize::CountGlobal") {}
        bool
        run() override {
            if (!reification_truth_table())
                return false;
            Gecode::Model direct;
            auto x = direct.int_vars(3, 1, 2);
            IntRef value = direct.int_var(1, 1), result = direct.int_var(2, 2);
            rel(direct, x[0] == 1);
            rel(direct, x[1] == 1);
            rel(direct, x[2] == 2);
            count(direct, {x[0], x[1], x[2]}, value, IRT_EQ, result);
            IntRef members = direct.int_var(2, 2);
            count(direct, {x[0], x[1], x[2]}, IntSet(1, 1), IRT_EQ, members);
            if (!satisfiable(direct))
                return false;
            Gecode::Model negative;
            IntRef minus_one = negative.int_var(-1, -1);
            count(negative, {minus_one}, -1, IRT_EQ, 1);
            count(negative, {minus_one}, IntSet(-1, -1), IRT_EQ, 1);
            if (!satisfiable(negative))
                return false;
            for (ReifyMode mode : {RM_EQV, RM_IMP}) {
                Gecode::Model guarded;
                auto y = guarded.int_vars(2, 0, 1);
                IntRef zero = guarded.int_var(0, 0), two = guarded.int_var(2, 2);
                BoolRef control = guarded.bool_var(0, 0);
                rel(guarded, y[0] == 1);
                rel(guarded, y[1] == 1);
                count(guarded, {y[0], y[1]}, zero, IRT_EQ, two, mode == RM_IMP ? imp(control) : eqv(control));
                if (!satisfiable(guarded))
                    return false;
            }
            Gecode::Model open;
            IntRef outside = open.int_var(2, 2), none = open.int_var(0, 0);
            gecode_global_cardinality(open, {outside}, IntArgs({1}), {none});
            if (!satisfiable(open))
                return false;
            Gecode::Model bounded;
            IntRef outside_bound = bounded.int_var(2, 2);
            gecode_global_cardinality(bounded, {outside_bound}, IntArgs({1}), IntArgs({0}), IntArgs({0}));
            if (!satisfiable(bounded))
                return false;
            Gecode::Model augmented;
            auto ax = augmented.int_vars(3, -1, 2);
            gecode_global_cardinality(augmented, {ax[0], ax[1], ax[2]}, IntArgs({1}), IntArgs({0}), IntArgs({3}),
                                      IPL_DOM);
            CompiledModel augmented_artifact = augmented.compile(ModelCompileLevel::Direct);
            if (augmented_artifact.operation_count() != 1 || augmented_artifact.int_var_count() != 3 ||
                augmented_artifact.bool_var_count() != 0 || augmented_artifact.root()->status() == SS_FAILED)
                return false;
            Gecode::Model workforce_shape;
            for (int day = 0; day < 7; day++) {
                auto assignments = workforce_shape.int_vars(6, 0, 3);
                gecode_global_cardinality(workforce_shape, std::vector<IntRef>(assignments.begin(), assignments.end()),
                                          IntArgs({1, 2, 3}), IntArgs({1, 1, 1}), IntArgs({4, 4, 4}), IPL_DOM);
            }
            CompiledModel workforce_artifact = workforce_shape.compile(ModelCompileLevel::Direct);
            const auto workforce_rows = bounds_rows(workforce_shape);
            if (!check(workforce_rows.size() == 7 && workforce_artifact.operation_count() == 7 &&
                           workforce_artifact.bool_var_count() == 0,
                       "each day keeps one global cardinality and no Boolean"))
                return false;
            for (const auto& row : workforce_rows)
                if (!check(row.kind == ModelCountGlobalKind::GccBounds && row.constant_value && row.constant_result &&
                               !row.reified && row.closed && !row.optional,
                           "a day closes its global cardinality with bounds") ||
                    !check(row.ipl == IPL_DOM, "a day keeps its propagation level") ||
                    !check(row.values == std::vector<int>({0, 1, 2, 3}) &&
                               row.bounds == std::vector<int>({0, 6, 1, 4, 1, 4, 1, 4}),
                           "the uncovered value 0 joins the cover with bounds 0..6"))
                    return false;
            Gecode::Model fallback;
            IntRef fx = fallback.int_var(-1000000, 1000000);
            gecode_global_cardinality(fallback, {fx}, IntArgs({-1, 1}), IntArgs({0, 0}), IntArgs({1, 1}), IPL_DOM);
            CompiledModel fallback_artifact = fallback.compile(ModelCompileLevel::Direct);
            if (fallback_artifact.operation_count() != 2 || fallback_artifact.int_var_count() != 3 ||
                fallback_artifact.bool_var_count() != 0 || fallback_artifact.root()->status() == SS_FAILED)
                return false;
            if (!open_bounds_hold(-1, 1, IntArgs({0}), IntArgs({1}), IntArgs({1}), 1) ||
                !open_bounds_hold(-2, 2, IntArgs({-1, 1}), IntArgs({0, 1}), IntArgs({1, 1}), 2))
                return false;
            Gecode::Model empty_open;
            gecode_global_cardinality(empty_open, std::vector<IntRef>{}, IntArgs(), IntArgs(), IntArgs());
            if (empty_open.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                return false;
            for (int left = -2; left <= 2; left++)
                for (int right = -2; right <= 2; right++) {
                    Gecode::Model candidate;
                    auto variables = candidate.int_vars(2, -2, 2);
                    rel(candidate, variables[0] == left);
                    rel(candidate, variables[1] == right);
                    count(candidate, {variables[0], variables[1]}, IntSetArgs({IntSet(0, 1), IntSet(1, 1)}),
                          IntArgs({-1, 1}));
                    const bool expected = (left == -1 || left == 1) && (right == -1 || right == 1) &&
                                          ((left == -1) + (right == -1) <= 1) && ((left == 1) + (right == 1) == 1);
                    if ((candidate.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED) != expected)
                        return false;
                }
            Gecode::Model closed;
            IntRef rejected = closed.int_var(2, 2), closed_count = closed.int_var(0, 0);
            count(closed, {rejected}, {closed_count}, IntArgs({1}));
            if (satisfiable(closed))
                return false;
            Gecode::Model optional;
            IntRef absent = optional.int_var(9, 9), kept = optional.int_var(1, 1), one = optional.int_var(1, 1);
            BoolRef no = optional.bool_var(0, 0), yes = optional.bool_var(1, 1);
            count(optional, {{absent, no}, {kept, yes}}, {one}, IntArgs({1}));
            if (!satisfiable(optional))
                return false;
            Gecode::Model among;
            auto among_x = among.int_vars(2, 0, 2);
            BoolRef present = among.bool_var();
            IntRef plain_count = among.int_var(0, 2), optional_count = among.int_var(0, 2);
            count(among, {among_x[0], among_x[1]}, IntSet(1, 2), IRT_EQ, plain_count);
            count(among, {{among_x[0], present}, {among_x[1], present}}, IntSet(1, 2), IRT_EQ, optional_count);
            // Observe the records as posted, before legalization rewrites them
            // Kind, optional and constant value of each record
            std::vector<std::tuple<ModelCountGlobalKind, bool, bool>> among_rows;
            ModelCompileOptions among_options;
            among_options.level = ModelCompileLevel::Direct;
            (void)ModelSupport::compile_observed(
                among, among_options,
                [&](ModelPassContext& context) {
                    for (const auto& r : ModelCountGlobal::records(context))
                        among_rows.emplace_back(r.record.kind(), r.record.optional(), r.record.constant_value());
                },
                ModelPassPlacement::before("graph-legalization"));
            const auto among_kind = ModelCountGlobalKind::Among;
            if (!check(among_rows.size() == 2 && among_rows[0] == std::tuple(among_kind, false, true) &&
                           among_rows[1] == std::tuple(among_kind, true, true),
                       "optional among reports a constant value like the plain one"))
                return false;
            Gecode::Model inspected;
            auto z = inspected.int_vars(2, 0, 2);
            IntRef count_one = inspected.int_var(0, 2);
            count(inspected, {z[0], z[1]}, {count_one}, IntArgs({1}));
            CompiledModel artifact = inspected.compile(ModelCompileLevel::Direct);
            if (artifact.root()->status() == SS_FAILED)
                return false;
            Gecode::Model limits;
            // Read after the expected exceptions, which the analyzer does not model
            // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
            IntRef lv = limits.int_var(0, 1), lc = limits.int_var(0, 1);
            const std::size_t limit_operations = limits.operation_count();
            const std::uint64_t limit_revision = Inspector::revision(limits);
            // NOLINTEND(clang-analyzer-deadcode.DeadStores)
            try {
                count(limits, {lv}, INT_MAX, IRT_EQ, 0);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            try {
                count(limits, {lv}, 0, IRT_EQ, INT_MAX);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            try {
                count(limits, {lv}, IntSet(0, 0), IRT_EQ, INT_MAX);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            try {
                count(limits, {lv}, IntSet(INT_MAX, INT_MAX), IRT_EQ, 0);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            try {
                count(limits, {lv}, {lc}, IntArgs({INT_MAX}));
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            if (limits.operation_count() != limit_operations || Inspector::revision(limits) != limit_revision)
                return false;
            Gecode::Model scaled;
            auto q = scaled.int_vars(4, 0, 3);
            IntRef qcount = scaled.int_var(0, 4);
            for (unsigned int i = 0; i < 1024; i++)
                count(scaled, {q[0], q[1], q[2], q[3]}, {qcount}, IntArgs({1}));
            CompiledModel compact = scaled.compile(ModelCompileLevel::Direct);
            return compact.operation_count() == 1024;
        }
    } count_global_constraints;

    /*
     * Size guards: legalizers that size their output from a record reject a
     * size that does not fit before they allocate. The width helpers are
     * internal, so these tests reach them through the test support header.
     */
    class CountGlobalWidth : public Test::Base {
    public:
        CountGlobalWidth() : Test::Base("Model::Compile::Legalize::SizeGuards::CountGlobalWidth") {}
        bool
        run() override {
            if (!check(ModelDetail::count_global_width(static_cast<std::uint32_t>(INT_MAX)) == INT_MAX,
                       "the largest native width is accepted"))
                return false;
            try {
                (void)ModelDetail::count_global_width(static_cast<std::uint32_t>(INT_MAX) + 1U);
                return check(false, "a width beyond the native limit is rejected");
            } catch (const ModelLimitExceeded&) {
                return true;
            }
        }
    } count_global_width;

    /// Native and legalized forms of the globals FlatZinc routes through Model
    class RoutedGlobalConstraints : public Test::Base {
        static constexpr ModelCompileLevel levels[] = {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                       ModelCompileLevel::Advanced, ModelCompileLevel::Full};
        /// The records of each family that reach lowering preparation
        struct Families {
            std::vector<ModelCountGlobalKind> count_globals;
            std::size_t reified_linears = 0, bool_linears = 0, int_globals = 0, clauses = 0;
        };
        static Families
        families(const Gecode::Model& model, ModelCompileLevel level) {
            Families found;
            ModelCompileOptions options;
            options.level = level;
            (void)ModelSupport::compile_observed(model, options, [&](ModelPassContext& context) {
                for (const auto& r : ModelCountGlobal::records(context))
                    found.count_globals.push_back(r.record.kind());
                found.reified_linears = ModelReifiedLinear::records(context).size();
                found.bool_linears = ModelBoolLinear::records(context).size();
                found.int_globals = ModelIntGlobal::records(context).size();
                found.clauses = ModelClause::records(context).size();
            });
            return found;
        }
        static bool
        count_matches_native() {
            for (IntRelType irt : {IRT_EQ, IRT_LQ, IRT_GR}) {
                unsigned int expected = 0;
                for (int v = 0; v < 27; v++)
                    for (int n = 0; n <= 3; n++) {
                        const int matches = (v % 3 == 0) + ((v / 3) % 3 == 1) + ((v / 9) == 2);
                        expected += irt == IRT_EQ ? matches == n : irt == IRT_LQ ? matches <= n : matches > n;
                    }
                for (auto level : levels) {
                    Gecode::Model model;
                    const auto x = model.int_vars(3, 0, 2);
                    const IntRef n = model.int_var(0, 3);
                    count(model, {x[0], x[1], x[2]}, IntArgs({0, 1, 2}), irt, n);
                    branch(model, {x[0], x[1], x[2], n}, INT_VAR_NONE(), INT_VAL_MIN());
                    CompiledModel compiled = model.compile(level);
                    if (!check(families(model, level).count_globals.size() == 1,
                               "count matches stays a native count") ||
                        !check(solution_count(compiled) == expected, "count matches solution count"))
                        return false;
                }
            }
            Gecode::Model constant;
            const auto x = constant.int_vars(3, 0, 2);
            count(constant, {x[0], x[1], x[2]}, IntArgs({1, 1, 2}), IRT_GQ, 1);
            if (!check(families(constant, ModelCompileLevel::Direct).count_globals ==
                           std::vector<ModelCountGlobalKind>{ModelCountGlobalKind::CountMatches},
                       "constant count matches records its kind"))
                return false;
            Gecode::Model sized;
            const auto y = sized.int_vars(2, 0, 2);
            try {
                count(sized, {y[0], y[1]}, IntArgs({1}), IRT_EQ, 1);
                return check(false, "count matches rejects unequal sizes");
            } catch (const Int::ArgumentSizeMismatch&) {
                // Expected
            }
            return true;
        }
        static bool
        count_matches_legalized() {
            for (auto level : levels) {
                Gecode::Model model;
                const IntRef x = model.int_var(-10, Int::Limits::max);
                const IntRef n = model.int_var(0, 2);
                count(model, {x, x}, IntArgs({Int::Limits::min, -9}), IRT_EQ, n);
                rel(model, x <= -8);
                branch(model, {x, n}, INT_VAR_NONE(), INT_VAL_MIN());
                CompiledModel compiled = model.compile(level);
                if (level == ModelCompileLevel::Direct) {
                    const Families found = families(model, level);
                    if (!check(found.count_globals.empty(), "overflowing count matches is legalized") ||
                        !check(found.reified_linears == 1, "only a possible match is reified") ||
                        !check(found.bool_linears == 1, "matches are counted by a Boolean sum"))
                        return false;
                }
                if (!check(solution_count(compiled) == 3, "legalized count matches solutions"))
                    return false;
            }
            Gecode::Model impossible;
            const IntRef z = impossible.int_var(0, Int::Limits::max);
            const IntRef n = impossible.int_var(0, 2);
            count(impossible, {z, z}, IntArgs({Int::Limits::min, Int::Limits::min}), IRT_EQ, n);
            rel(impossible, z <= 1);
            branch(impossible, {z, n}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel compiled = impossible.compile(ModelCompileLevel::Direct);
            return check(families(impossible, ModelCompileLevel::Direct).reified_linears == 0 &&
                             solution_count(compiled) == 2,
                         "impossible matches count zero");
        }
        static unsigned int
        sorted_solutions() {
            unsigned int n = 0;
            for (int a = 0; a < 27 * 27 * 27; a++) {
                const int x[3] = {a % 3, (a / 3) % 3, (a / 9) % 3};
                const int y[3] = {(a / 27) % 3, (a / 81) % 3, (a / 243) % 3};
                const int z[3] = {(a / 729) % 3, (a / 2187) % 3, (a / 6561) % 3};
                if (y[0] > y[1] || y[1] > y[2] || z[0] == z[1] || z[0] == z[2] || z[1] == z[2])
                    continue;
                n += x[0] == y[z[0]] && x[1] == y[z[1]] && x[2] == y[z[2]];
            }
            return n;
        }
        static bool
        sorted_permutation() {
            const unsigned int expected = sorted_solutions();
            for (auto level : levels) {
                Gecode::Model model;
                const auto x = model.int_vars(3, 0, 2);
                const auto y = model.int_vars(3, 0, 2);
                const auto z = model.int_vars(3, 0, 2);
                sorted(model, {x[0], x[1], x[2]}, {y[0], y[1], y[2]}, {z[0], z[1], z[2]});
                branch(model, {x[0], x[1], x[2], y[0], y[1], y[2], z[0], z[1], z[2]}, INT_VAR_NONE(), INT_VAL_MIN());
                CompiledModel compiled = model.compile(level);
                if (!check(solution_count(compiled) == expected, "sorted permutation solutions"))
                    return false;
            }
            Gecode::Model sized;
            const auto w = sized.int_vars(5, 0, 2);
            try {
                sorted(sized, {w[0], w[1]}, {w[2], w[3]}, {w[4]});
                return check(false, "sorted rejects unequal sizes");
            } catch (const Int::ArgumentSizeMismatch&) {
                // Expected
            }
            return true;
        }
        static bool
        conditionals() {
            for (auto level : levels) {
                Gecode::Model ints;
                const BoolRef b = ints.bool_var(0, 1);
                const auto y = ints.int_vars(2, 0, 1);
                const IntRef r = ints.int_var(0, 1);
                ite(ints, b, y[0], y[1], r);
                branch(ints, {b}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                branch(ints, {y[0], y[1], r}, INT_VAR_NONE(), INT_VAL_MIN());
                Gecode::Model bools;
                const auto c = bools.bool_vars(4, 0, 1);
                ite(bools, c[0], c[1], c[2], c[3]);
                branch(bools, {c[0], c[1], c[2], c[3]}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                CompiledModel int_compiled = ints.compile(level);
                CompiledModel bool_compiled = bools.compile(level);
                if (!check(solution_count(int_compiled) == 8, "integer ite solutions") ||
                    !check(solution_count(bool_compiled) == 8, "Boolean ite solutions"))
                    return false;
            }
#ifdef GECODE_HAS_FLOAT_VARS
            for (int condition = 0; condition <= 1; condition++) {
                Gecode::Model floats;
                const BoolRef b = floats.bool_var(condition, condition);
                const FloatRef x = floats.float_var(1.0, 1.0);
                const FloatRef y = floats.float_var(2.0, 2.0);
                const FloatRef z = floats.float_var(1.5, 3.0);
                ite(floats, b, x, y, z);
                if (!check((floats.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED) ==
                               (condition == 1),
                           "float ite selects its branch"))
                    return false;
            }
#endif
            return true;
        }
        static bool
        optional_distinct() {
            unsigned int expected = 0;
            for (int v = 0; v < 9 * 8; v++) {
                const int a = v % 3, b = (v / 3) % 3, p0 = (v / 9) % 2, p1 = (v / 18) % 2, p2 = (v / 36) % 2;
                expected += !(p0 && p1) && !((p0 || p1) && p2 && a == b);
            }
            for (auto level : levels) {
                Gecode::Model model;
                const IntRef a = model.int_var(0, 2), b = model.int_var(0, 2);
                const auto p = model.bool_vars(3, 0, 1);
                distinct(model, {{a, p[0]}, {a, p[1]}, {b, p[2]}});
                branch(model, {p[0], p[1], p[2]}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                branch(model, {a, b}, INT_VAR_NONE(), INT_VAL_MIN());
                CompiledModel compiled = model.compile(level);
                const Families found = families(model, level);
                if (!check(found.int_globals == 1 && found.clauses == 0 && found.reified_linears == 0,
                           "optional distinct lowers natively without pairwise clauses") ||
                    !check(solution_count(compiled) == expected, "optional distinct solutions"))
                    return false;
            }
            for (auto level : levels) {
                // Different variables fixed to one value collide when both are
                // certainly present, before the spare-value check could throw.
                Gecode::Model fixed;
                const IntRef x = fixed.int_var(0, 0), y = fixed.int_var(0, 0);
                const IntRef z = fixed.int_var(Int::Limits::min, Int::Limits::max);
                const BoolRef yes = fixed.bool_var(1, 1), b = fixed.bool_var(0, 1);
                distinct(fixed, {{x, yes}, {y, yes}, {z, b}});
                try {
                    if (!check(fixed.compile(level).root()->status() == SS_FAILED,
                               "equal present values fail directly"))
                        return false;
                } catch (const Int::OutOfLimits&) {
                    return check(false, "equal present values fail before the limits check");
                }
            }
            Gecode::Model mandatory;
            const IntRef a = mandatory.int_var(0, 2);
            const BoolRef yes = mandatory.bool_var(1, 1);
            distinct(mandatory, {{a, yes}, {a, yes}});
            if (!check(mandatory.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED,
                       "a repeated mandatory variable fails"))
                return false;
            Gecode::Model full;
            const auto x = full.int_vars(3, 0, 2);
            const auto q = full.bool_vars(3, 1, 1);
            distinct(full, {{x[0], q[0]}, {x[1], q[1]}, {x[2], q[2]}});
            branch(full, {x[0], x[1], x[2]}, INT_VAR_NONE(), INT_VAL_MIN());
            return check(solution_count(full.compile(ModelCompileLevel::Direct)) == 6,
                         "mandatory optional distinct without spare values");
        }

    public:
        RoutedGlobalConstraints() : Test::Base("Model::Compile::Legalize::RoutedGlobals") {}
        bool
        run() override {
            return count_matches_native() && count_matches_legalized() && sorted_permutation() && conditionals() &&
                   optional_distinct();
        }
    } routed_global_constraints;

    class SequencePrecedeConstraints : public Test::Base {
        static bool
        satisfiable(Gecode::Model& model) {
            return model.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED;
        }

    public:
        SequencePrecedeConstraints() : Test::Base("Model::Compile::Legalize::SequencePrecede") {}
        bool
        run() override {
            Gecode::Model sliding;
            auto x = sliding.int_vars(4, 0, 1);
            rel(sliding, x[0] == 1);
            rel(sliding, x[1] == 0);
            rel(sliding, x[2] == 1);
            rel(sliding, x[3] == 0);
            sequence(sliding, {x[0], x[1], x[2], x[3]}, IntSet(1, 1), 2, 1, 1);
            if (!satisfiable(sliding))
                return false;
            Gecode::Model normalized_low;
            auto nl = normalized_low.int_vars(2, 0, 1);
            rel(normalized_low, nl[0] == 0);
            rel(normalized_low, nl[1] == 0);
            sequence(normalized_low, {nl[0], nl[1]}, IntSet(1, 1), 2, -1, 1);
            if (!satisfiable(normalized_low))
                return false;
            Gecode::Model normalized_up;
            auto nu = normalized_up.int_vars(2, 0, 1);
            rel(normalized_up, nu[0] == 1);
            rel(normalized_up, nu[1] == 1);
            sequence(normalized_up, {nu[0], nu[1]}, IntSet(1, 1), 2, 1, 3);
            if (!satisfiable(normalized_up))
                return false;
            Gecode::Model contradiction;
            auto nc = contradiction.int_vars(2, 0, 1);
            sequence(contradiction, {nc[0], nc[1]}, IntSet(1, 1), 2, 2, 1);
            if (satisfiable(contradiction))
                return false;
            Gecode::Model rejected;
            auto y = rejected.int_vars(3, 0, 1);
            rel(rejected, y[0] == 1);
            rel(rejected, y[1] == 1);
            rel(rejected, y[2] == 0);
            sequence(rejected, {y[0], y[1], y[2]}, IntSet(1, 1), 2, 0, 1);
            if (satisfiable(rejected))
                return false;
            Gecode::Model boolean;
            auto b = boolean.bool_vars(3);
            rel(boolean, b[0], IRT_EQ, 1);
            rel(boolean, b[1], IRT_EQ, 0);
            rel(boolean, b[2], IRT_EQ, 1);
            sequence(boolean, {b[0], b[1], b[2]}, IntSet(1, 1), 3, 2, 2);
            if (!satisfiable(boolean))
                return false;
            Gecode::Model order;
            auto z = order.int_vars(3, 1, 2);
            rel(order, z[0] == 1);
            rel(order, z[1] == 2);
            rel(order, z[2] == 2);
            precede(order, {z[0], z[1], z[2]}, 1, 2);
            if (!satisfiable(order))
                return false;
            Gecode::Model wrong;
            auto w = wrong.int_vars(2, 1, 2);
            rel(wrong, w[0] == 2);
            rel(wrong, w[1] == 1);
            precede(wrong, {w[0], w[1]}, 1, 2);
            if (satisfiable(wrong))
                return false;
            Gecode::Model optional;
            IntRef absent = optional.int_var(2, 2), present = optional.int_var(1, 1);
            BoolRef no = optional.bool_var(0, 0), yes = optional.bool_var(1, 1);
            precede(optional, std::vector<Gecode::Model::OptionalIntExpr>{{absent, no}, {present, yes}}, 1, 2);
            if (!satisfiable(optional))
                return false;
            Gecode::Model optional_sliding;
            IntRef omitted = optional_sliding.int_var(1, 1), kept = optional_sliding.int_var(0, 0);
            BoolRef missing = optional_sliding.bool_var(0, 0), available = optional_sliding.bool_var(1, 1);
            sequence(optional_sliding,
                     std::vector<Gecode::Model::OptionalIntExpr>{{omitted, missing}, {kept, available}}, IntSet(1, 1),
                     2, 0, 0);
            if (!satisfiable(optional_sliding))
                return false;
            try {
                sequence(optional_sliding,
                         std::vector<Gecode::Model::OptionalIntExpr>{{omitted, missing}, {kept, available}},
                         IntSet(1, 1), 3, 0, 0);
                return false;
            } catch (const ModelInvalidArgument& e) {
                if (!check(std::string(e.what()) == "sequence(Model,optional): invalid window width",
                           "an optional sequence names its overload"))
                    return false;
            }
            Gecode::Model boolean_limit;
            auto bl = boolean_limit.bool_vars(2);
            try {
                sequence(boolean_limit, {bl[0], bl[1]}, IntSet(Int::Limits::min - 1, Int::Limits::min - 1), 2, 0, 1);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            if (boolean_limit.operation_count() != 0)
                return false;
            Gecode::Model explicit_chain;
            auto ec = explicit_chain.int_vars(3, 1, 3);
            rel(explicit_chain, ec[0] == 1);
            rel(explicit_chain, ec[1] == 2);
            rel(explicit_chain, ec[2] == 3);
            precede(explicit_chain, std::vector<IntRef>{ec[0], ec[1], ec[2]}, IntArgs({1, 2, 3}));
            seq_precede_chain(explicit_chain, std::vector<IntRef>{ec[0], ec[1], ec[2]});
            if (!satisfiable(explicit_chain))
                return false;
            // The chain is bounded by the length, not by the upper bounds.
            Gecode::Model wide_chain;
            auto wc = wide_chain.int_vars(2, 0, Int::Limits::max);
            seq_precede_chain(wide_chain, std::vector<IntRef>{wc[0], wc[1]});
            if (!satisfiable(wide_chain))
                return false;
            Gecode::Model optional_chain;
            auto oc = optional_chain.int_vars(3, 1, 3);
            auto op = optional_chain.bool_vars(3);
            rel(optional_chain, oc[0] == 3);
            rel(optional_chain, oc[1] == 1);
            rel(optional_chain, oc[2] == 2);
            rel(optional_chain, op[0], IRT_EQ, 0);
            rel(optional_chain, op[1], IRT_EQ, 1);
            rel(optional_chain, op[2], IRT_EQ, 1);
            precede(optional_chain,
                    std::vector<Gecode::Model::OptionalIntExpr>{{oc[0], op[0]}, {oc[1], op[1]}, {oc[2], op[2]}},
                    IntArgs({1, 2, 3}));
            if (!satisfiable(optional_chain))
                return false;
            // A value beyond the limits rejects the whole chain.
            if (!ModelSupport::rejects<Int::OutOfLimits>(optional_chain, [&] {
                    precede(optional_chain, std::vector<Gecode::Model::OptionalIntExpr>{{oc[0], op[0]}, {oc[1], op[1]}},
                            IntArgs({1, 2, Int::Limits::max + 1}));
                }))
                return false;
            for (ModelCompileLevel level : {ModelCompileLevel::Basic, ModelCompileLevel::Advanced}) {
                Gecode::Model remapped_sequence;
                auto rv = remapped_sequence.int_vars(5, 0, 1);
                auto rp = remapped_sequence.bool_vars(5);
                const int values[5] = {1, 1, 0, 0, 0}, presence[5] = {0, 1, 1, 1, 1};
                std::vector<Gecode::Model::OptionalIntExpr> optional_values;
                for (int i = 0; i < 5; i++) {
                    rel(remapped_sequence, rv[i] == values[i]);
                    rel(remapped_sequence, rp[i], IRT_EQ, presence[i]);
                    optional_values.push_back({rv[i], rp[i]});
                }
                sequence(remapped_sequence, optional_values, IntSet(1, 1), 5, 1, 1);
                CompiledModel sequence_artifact = remapped_sequence.compile(level);
                if (sequence_artifact.root()->status() == SS_FAILED)
                    return false;

                Gecode::Model remapped_chain;
                auto cv = remapped_chain.int_vars(5, 1, 4);
                auto cp = remapped_chain.bool_vars(5);
                const int chain_values[5] = {4, 1, 2, 3, 4}, chain_presence[5] = {0, 1, 1, 1, 1};
                std::vector<Gecode::Model::OptionalIntExpr> chain_entries;
                for (int i = 0; i < 5; i++) {
                    rel(remapped_chain, cv[i] == chain_values[i]);
                    rel(remapped_chain, cp[i], IRT_EQ, chain_presence[i]);
                    chain_entries.push_back({cv[i], cp[i]});
                }
                precede(remapped_chain, chain_entries, IntArgs({1, 2, 3, 4}));
                CompiledModel chain_artifact = remapped_chain.compile(level);
                if (chain_artifact.root()->status() == SS_FAILED)
                    return false;
            }
            Gecode::Model inspected;
            auto ix = inspected.int_vars(2, 0, 1);
            sequence(inspected, {ix[0], ix[1]}, IntSet(1, 1), 2, -1, 3, IPL_DOM);
            CompiledModel artifact = inspected.compile(ModelCompileLevel::Direct);
            if (artifact.root()->status() == SS_FAILED)
                return false;
            Gecode::Model aliases;
            IntRef repeated = aliases.int_var(1, 1);
            sequence(aliases, {repeated, repeated}, IntSet(1, 1), 2, 2, 2);
            if (!satisfiable(aliases))
                return false;
            Gecode::Model limits;
            auto q = limits.int_vars(2, 0, 1);
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            const auto revision = Inspector::revision(limits);
            try {
                sequence(limits, {q[0], q[1]}, IntSet(1, 1), 0, 0, 0);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (Inspector::revision(limits) != revision)
                return false;
            Gecode::Model scaled;
            auto v = scaled.int_vars(8, 0, 2);
            for (int i = 0; i < 512; i++)
                precede(scaled, {v[0], v[1], v[2], v[3], v[4], v[5], v[6], v[7]}, 1, 2);
            return scaled.compile(ModelCompileLevel::Direct).operation_count() == 512;
        }
    } sequence_precede_constraints;

    class CircuitConstraints : public Test::Base {
        static bool
        sat(Gecode::Model& m, ModelCompileLevel l = ModelCompileLevel::Direct) {
            return m.compile(l).root()->status() != SS_FAILED;
        }

    public:
        CircuitConstraints() : Test::Base("Model::Compile::Legalize::Circuit") {}
        bool
        run() override {
            Gecode::Model required;
            auto x = required.int_vars(3, 4, 6);
            rel(required, x[0] == 6);
            rel(required, x[1] == 4);
            rel(required, x[2] == 5);
            circuit(required, 4, {x[0], x[1], x[2]});
            if (!sat(required))
                return false;
            Gecode::Model disconnected;
            auto d = disconnected.int_vars(4, 0, 3);
            rel(disconnected, d[0] == 1);
            rel(disconnected, d[1] == 0);
            rel(disconnected, d[2] == 3);
            rel(disconnected, d[3] == 2);
            subcircuit(disconnected, {d[0], d[1], d[2], d[3]});
            if (sat(disconnected))
                return false;
            Gecode::Model sub;
            auto s = sub.int_vars(4, 0, 3);
            rel(sub, s[0] == 1);
            rel(sub, s[1] == 0);
            rel(sub, s[2] == 2);
            rel(sub, s[3] == 3);
            subcircuit(sub, {s[0], s[1], s[2], s[3]});
            if (!sat(sub))
                return false;
            Gecode::Model fixed;
            auto fx = fixed.int_vars(4, 0, 3);
            for (int i = 0; i < 4; i++)
                rel(fixed, fx[i] == i);
            subcircuit(fixed, {fx[0], fx[1], fx[2], fx[3]});
            if (!sat(fixed))
                return false;
            Gecode::Model optional;
            auto ov = optional.int_vars(3, 0, 2);
            auto op = optional.bool_vars(3);
            rel(optional, ov[0] == 1);
            rel(optional, ov[1] == 0);
            rel(optional, ov[2] == 2);
            rel(optional, op[0], IRT_EQ, 1);
            rel(optional, op[1], IRT_EQ, 1);
            rel(optional, op[2], IRT_EQ, 0);
            circuit(optional,
                    std::vector<Gecode::Model::OptionalIntExpr>{{ov[0], op[0]}, {ov[1], op[1]}, {ov[2], op[2]}});
            if (!sat(optional))
                return false;
            Gecode::Model wrong_optional;
            auto wv = wrong_optional.int_vars(2, 0, 1);
            auto wp = wrong_optional.bool_vars(2);
            rel(wrong_optional, wv[0] == 1);
            rel(wrong_optional, wv[1] == 0);
            rel(wrong_optional, wp[0], IRT_EQ, 0);
            rel(wrong_optional, wp[1], IRT_EQ, 1);
            circuit(wrong_optional, std::vector<Gecode::Model::OptionalIntExpr>{{wv[0], wp[0]}, {wv[1], wp[1]}});
            if (sat(wrong_optional))
                return false;
            Gecode::Model cost;
            auto cx = cost.int_vars(3, 0, 2);
            auto cy = cost.int_vars(3, 0, 9);
            IntRef total = cost.int_var(0, 30);
            rel(cost, cx[0] == 2);
            rel(cost, cx[1] == 0);
            rel(cost, cx[2] == 1);
            circuit(cost, IntArgs({9, 2, 3, 4, 9, 5, 6, 7, 9}), 0, {cx[0], cx[1], cx[2]}, {cy[0], cy[1], cy[2]}, total);
            rel(cost, total == 14);
            CompiledModel artifact = cost.compile(ModelCompileLevel::Basic);
            if (artifact.root()->status() == SS_FAILED)
                return false;
            Gecode::Model common;
            auto q = common.int_vars(3, 0, 2);
            circuit(common, {q[0], q[1], q[2]});
            circuit(common, {q[0], q[1], q[2]});
            CompiledModel cse = common.compile(ModelCompileLevel::Basic);
            if (cse.operation_count() != 2 || cse.root()->status() == SS_FAILED)
                return false;
            Gecode::Model scaled;
            auto wide = scaled.int_vars(128, 0, 127);
            subcircuit(scaled, std::vector<IntRef>(wide.begin(), wide.end()));
            return scaled.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED;
        }
    } circuit_constraints;

    class ElementShape : public Test::Base {
    public:
        enum Shape { Constant1D, Variable1D, Constant2D, Variable2D } shape;
        ElementShape(const char* name, Shape shape0) : Test::Base(name), shape(shape0) {}

        bool
        run() override {
            Gecode::Model model;
            ModelElementPayloadKind kind = ModelElementPayloadKind::ConstantInt;
            std::size_t payload_size = 0;
            const char* expected_output = nullptr;
            if (shape == Constant1D) {
                IntRef selector = model.int_var(5, 5);
                IntRef result = model.int_var(0, 20);
                (void)model.int_aux(0, 1);
                IntArgs values({7, 11, 13});
                element(model, values, selector, -4, result);
                element(model, values, selector, -4, result);
                output(model, result);
                branch(model, {selector}, INT_VAR_NONE(), INT_VAL_MIN());
                payload_size = 3;
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                expected_output = "11";
            } else if (shape == Variable1D) {
                IntRef selector = model.int_var(6, 6);
                std::vector<BoolRef> values = {model.bool_var(0, 0), model.bool_var(1, 1), model.bool_var(0, 0)};
                BoolRef result = model.bool_var();
                (void)model.bool_aux();
                element(model, values, selector, -5, result);
                element(model, values, selector, -5, result);
                output(model, result);
                branch(model, {selector}, INT_VAR_NONE(), INT_VAL_MIN());
                branch(model, values, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                kind = ModelElementPayloadKind::BoolVariables;
                payload_size = 3;
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                expected_output = "true";
            } else if (shape == Constant2D) {
                IntRef column = model.int_var(11, 11);
                IntRef row = model.int_var(21, 21);
                IntRef result = model.int_var(0, 20);
                (void)model.int_aux(0, 1);
                IntArgs values({2, 3, 5, 7, 11, 13});
                element(model, values, column, -10, 3, row, -20, 2, result);
                element(model, values, column, -10, 3, row, -20, 2, result);
                output(model, result);
                branch(model, {column, row}, INT_VAR_NONE(), INT_VAL_MIN());
                payload_size = 6;
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                expected_output = "11";
            } else {
                IntRef column = model.int_var(12, 12);
                IntRef row = model.int_var(20, 20);
                std::vector<IntRef> values = {model.int_var(2, 2), model.int_var(3, 3),   model.int_var(5, 5),
                                              model.int_var(7, 7), model.int_var(11, 11), model.int_var(13, 13)};
                IntRef result = model.int_var(0, 20);
                (void)model.int_aux(0, 1);
                element(model, values, column, -10, 3, row, -20, 2, result);
                element(model, values, column, -10, 3, row, -20, 2, result);
                output(model, result);
                branch(model, {column, row}, INT_VAR_NONE(), INT_VAL_MIN());
                branch(model, values, INT_VAR_NONE(), INT_VAL_MIN());
                kind = ModelElementPayloadKind::IntVariables;
                payload_size = 6;
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                expected_output = "5";
            }

            for (unsigned int level = 0; level < 4; level++) {
                ModelCompileOptions options;
                options.level = static_cast<ModelCompileLevel>(level);
                options.disable_passes = {"auto-table"};
                CompiledModel compiled = model.compile(options);
                const bool cse = level >= 2;
                if ((compiled.report().common_operations != (cse ? 1U : 0U)) ||
                    ((level == 0) ? compiled.report().dead_variables != 0 : compiled.report().dead_variables == 0))
                    return false;
                if (shape == Constant1D || shape == Variable1D) {
                    const auto records = Compiled::Element::records(compiled);
                    if (records.size() != (cse ? 1U : 2U) || records[0].payload_kind() != kind)
                        return false;
                    if ((kind == ModelElementPayloadKind::ConstantInt
                             ? Compiled::Element::constants(compiled, 0).size()
                             : Compiled::Element::variables(compiled, 0).size()) != payload_size)
                        return false;
                } else {
                    const auto records = Compiled::Element::records2d(compiled);
                    if (records.size() != (cse ? 1U : 2U) || records[0].payload_kind() != kind ||
                        records[0].width() != 3 || records[0].height() != 2)
                        return false;
                    if ((kind == ModelElementPayloadKind::ConstantInt
                             ? Compiled::Element::constants2d(compiled, 0).size()
                             : Compiled::Element::variables2d(compiled, 0).size()) != payload_size)
                        return false;
                }
                std::unique_ptr<ModelSpace> root = compiled.root();
                const SpaceStatus status = root->status();
                std::unique_ptr<ModelSpace> clone(root->clone());
                if (status == SS_FAILED || clone->status() != status)
                    return false;
                DFS<ModelSpace> search(compiled.root().get());
                unsigned int solutions = 0;
                std::unique_ptr<ModelSpace> first;
                while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                    if (!first)
                        first.reset(solution->clone());
                    ++solutions;
                }
                if (solutions != 1 || !first)
                    return false;
                std::ostringstream rendered;
                compiled.render(rendered, *first);
                if (rendered.str() != expected_output)
                    return false;
            }
            return true;
        }
    } element_constant1_d("Model::Compile::Legalize::Element::Constant1D", ElementShape::Constant1D),
        element_variable1_d("Model::Compile::Legalize::Element::Variable1D", ElementShape::Variable1D),
        element_constant2_d("Model::Compile::Legalize::Element::Constant2D", ElementShape::Constant2D),
        element_variable2_d("Model::Compile::Legalize::Element::Variable2D", ElementShape::Variable2D);

    class TableMemberShape : public Test::Base {
    public:
        TableMemberShape() : Test::Base("Model::Compile::Legalize::TableMember::Shape") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(2, 0, 2);
            TupleSet ti(2);
            ti.add(IntArgs({0, 1})).add(IntArgs({2, 2}));
            ti.finalize();
            extensional(model, std::vector<IntRef>(x.begin(), x.end()), ti);
            extensional(model, std::vector<IntRef>(x.begin(), x.end()), ti);
            auto b = model.bool_vars(2);
            BoolRef control = model.bool_var(1, 1);
            TupleSet tb(2);
            tb.add(IntArgs({1, 0}));
            tb.finalize();
            extensional(model, std::vector<BoolRef>(b.begin(), b.end()), tb, imp(control));
            IntRef y = model.int_var(2, 2);
            member(model, std::vector<IntRef>(x.begin(), x.end()), y);
            std::vector<Gecode::Model::OptionalBoolExpr> optional = {{b[0], control}, {b[1], control}};
            member(model, optional, b[0], control);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            CompiledModel direct = model.compile(ModelCompileLevel::Direct);
            CompiledModel basic = model.compile(ModelCompileLevel::Basic);
            CompiledModel advanced = model.compile(ModelCompileLevel::Advanced);
            const auto records = Compiled::Table::records(basic);
            const unsigned int direct_solutions = solution_count(direct);
            const unsigned int basic_solutions = solution_count(basic);
            Gecode::Model scaled;
            auto sx = scaled.int_vars(2, 0, 2);
            for (unsigned int i = 0; i < 1024; i++)
                extensional(scaled, std::vector<IntRef>(sx.begin(), sx.end()), ti);
            CompiledModel bounded = scaled.compile(ModelCompileLevel::Direct);
            const bool okay =
                records.size() == 5 && Compiled::Table::records(advanced).size() == 4 &&
                advanced.report().common_operations >= 1 && Compiled::Table::variables(basic, 0).size() == 2 &&
                Compiled::Table::tuples(basic, 0).size() == 4 && Compiled::Table::presences(basic, 4).size() == 2 &&
                Compiled::Table::opcode(records[0]) == ModelDetail::TableOpcode::TableInt &&
                Compiled::Table::opcode(records[1]) == ModelDetail::TableOpcode::TableInt &&
                Compiled::Table::opcode(records[2]) == ModelDetail::TableOpcode::TableBoolImp &&
                direct_solutions != 0 && direct_solutions == basic_solutions &&
                Compiled::Table::records(bounded).size() == 1024;
            return okay;
        }
    } table_member_shape;

    class TableMemberBoundaries : public Test::Base {
    public:
        TableMemberBoundaries() : Test::Base("Model::Compile::Legalize::TableMember::Boundaries") {}
        bool
        run() override {
            // TupleSet normalizes duplicates before the compact row is recorded.
            TupleSet duplicate(1);
            duplicate.add(IntArgs({1})).add(IntArgs({1})).add(IntArgs({2}));
            duplicate.finalize();
            Gecode::Model model;
            IntRef alias = model.int_var(1, 2);
            BoolRef t = model.bool_var(1, 1);
            extensional(model, {alias}, duplicate);
            extensional(model, {alias}, duplicate, eqv(t));
            extensional(model, {alias}, duplicate, imp(t));
            member(model, {alias, alias}, alias);
            member(model, {alias}, alias, eqv(t));
            member(model, {alias}, alias, imp(t));
            BoolRef bit = model.bool_var();
            TupleSet bits(1);
            bits.add(IntArgs({0})).add(IntArgs({1}));
            bits.finalize();
            extensional(model, {bit}, bits);
            extensional(model, {bit}, bits, eqv(t));
            extensional(model, {bit}, bits, imp(t));
            member(model, {bit, bit}, bit);
            member(model, {bit}, bit, eqv(t));
            member(model, {bit}, bit, imp(t));
            std::vector<Gecode::Model::OptionalIntExpr> oi = {{alias, t}};
            std::vector<Gecode::Model::OptionalBoolExpr> ob = {{bit, t}};
            extensional(model, oi, duplicate, t);
            extensional(model, ob, bits, t);
            member(model, oi, alias, t);
            member(model, ob, bit, t);
            CompiledModel direct = model.compile(ModelCompileLevel::Direct);
            const auto r = Compiled::Table::records(direct);
            const ModelDetail::TableOpcode expected[] = {
                ModelDetail::TableOpcode::TableInt,       ModelDetail::TableOpcode::TableIntReif,
                ModelDetail::TableOpcode::TableIntImp,    ModelDetail::TableOpcode::MemberInt,
                ModelDetail::TableOpcode::MemberIntReif,  ModelDetail::TableOpcode::MemberIntReif,
                ModelDetail::TableOpcode::TableBool,      ModelDetail::TableOpcode::TableBoolReif,
                ModelDetail::TableOpcode::TableBoolImp,   ModelDetail::TableOpcode::MemberBool,
                ModelDetail::TableOpcode::MemberBoolReif, ModelDetail::TableOpcode::MemberBoolReif,
                ModelDetail::TableOpcode::TableIntImp,    ModelDetail::TableOpcode::TableBoolImp,
                ModelDetail::TableOpcode::MemberInt,      ModelDetail::TableOpcode::MemberBool};
            if (r.size() != sizeof(expected) / sizeof(expected[0]))
                return false;
            for (std::size_t i = 0; i < r.size(); i++)
                if (Compiled::Table::opcode(r[i]) != expected[i])
                    return false;
            if (Compiled::Table::tuples(direct, 0).size() != 2 || Compiled::Table::variables(direct, 3).size() != 2 ||
                Compiled::Table::presences(direct, 12).size() != 1 || direct.bool_var_count() != 2 ||
                solution_count(direct) == 0)
                return false;

            // Empty and singleton shapes retain native semantics.
            Gecode::Model empty_member;
            IntRef y = empty_member.int_var(0, 0);
            member(empty_member, {}, y);
            if (solution_count(empty_member.compile(ModelCompileLevel::Direct)) != 0)
                return false;
            Gecode::Model reified_empty;
            IntRef ry = reified_empty.int_var(0, 0);
            BoolRef false_result = reified_empty.bool_var(0, 0);
            member(reified_empty, {}, ry, eqv(false_result));
            if (solution_count(reified_empty.compile(ModelCompileLevel::Direct)) != 1)
                return false;
            Gecode::Model singleton;
            IntRef one = singleton.int_var(1, 1);
            member(singleton, {one}, one);
            if (solution_count(singleton.compile(ModelCompileLevel::Direct)) != 1)
                return false;
            Gecode::Model absent_member;
            IntRef absent = absent_member.int_var(1, 1);
            IntRef present = absent_member.int_var(2, 2);
            IntRef sought = absent_member.int_var(1, 1);
            BoolRef no = absent_member.bool_var(0, 0), yes = absent_member.bool_var(1, 1);
            member(absent_member, std::vector<Gecode::Model::OptionalIntExpr>{{absent, no}, {present, yes}}, sought,
                   yes);
            if (solution_count(absent_member.compile(ModelCompileLevel::Direct)) != 0)
                return false;
            Gecode::Model absent_table;
            IntRef free = absent_table.int_var(0, 1);
            BoolRef missing = absent_table.bool_var(0, 0), enabled = absent_table.bool_var(1, 1);
            TupleSet only_zero(1);
            only_zero.add(IntArgs({0}));
            only_zero.finalize();
            extensional(absent_table, std::vector<Gecode::Model::OptionalIntExpr>{{free, missing}}, only_zero, enabled);
            branch(absent_table, {free}, INT_VAR_NONE(), INT_VAL_MIN());
            if (solution_count(absent_table.compile(ModelCompileLevel::Direct)) != 2)
                return false;

            // Shape and integer-limit failures occur before mutation.
            Gecode::Model malformed;
            auto mx = malformed.int_vars(2, 0, 1);
            TupleSet unary(1);
            unary.add(IntArgs({0}));
            unary.finalize();
            try {
                extensional(malformed, {mx[0], mx[1]}, unary);
                return false;
            } catch (const Int::ArgumentSizeMismatch&) {
                // Expected
            }
            if (malformed.operation_count() != 0)
                return false;
            try {
                TupleSet too_large(1);
                too_large.add(IntArgs({INT_MAX}));
                too_large.finalize();
                extensional(malformed, {mx[0]}, too_large);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            try {
                TupleSet not_boolean(1);
                not_boolean.add(IntArgs({2}));
                not_boolean.finalize();
                BoolRef mb = malformed.bool_var();
                extensional(malformed, {mb}, not_boolean);
                return false;
            } catch (const Int::NotZeroOne&) {
                // Expected
            }

            // Equal rows CSE; differing tuples, modes, and source opcodes do not.
            Gecode::Model cse;
            IntRef cx = cse.int_var(0, 2);
            BoolRef cb = cse.bool_var();
            TupleSet a(1);
            a.add(IntArgs({0}));
            a.finalize();
            TupleSet b(1);
            b.add(IntArgs({1}));
            b.finalize();
            extensional(cse, {cx}, a);
            extensional(cse, {cx}, a);
            extensional(cse, {cx}, b);
            extensional(cse, {cx}, a, eqv(cb));
            extensional(cse, {cx}, a, imp(cb));
            CompiledModel optimized = cse.compile(ModelCompileLevel::Advanced);
            return Compiled::Table::records(optimized).size() == 4 && optimized.report().common_operations == 1;
        }
    } table_member_boundaries;

    class IntegerDomainMembership : public Test::Base {
        static unsigned int
        controlled(unsigned int form) {
            Gecode::Model m;
            IntRef x = m.int_var(0, 4);
            BoolRef b = m.bool_var();
            const IntSet sparse({0, 2, 4});
            switch (form) {
            case 0:
                dom(m, x, sparse);
                break;
            case 1:
                dom(m, x, sparse, eqv(b));
                break;
            case 2:
                dom(m, x, sparse, imp(b));
                break;
            case 3:
                dom(m, x, sparse, eqv(true));
                break;
            case 4:
                dom(m, x, sparse, eqv(false));
                break;
            case 5:
                dom(m, x, sparse, imp(true));
                break;
            case 6:
                dom(m, x, sparse, imp(false));
                break;
            case 7:
                dom(m, x, sparse, rimp(true));
                break;
            default:
                dom(m, x, sparse, rimp(false));
                break;
            }
            branch(m, {x}, INT_VAR_NONE(), INT_VAL_MIN());
            if (form == 1 || form == 2)
                branch(m, {b}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            return solution_count(m.compile(ModelCompileLevel::Direct));
        }

    public:
        IntegerDomainMembership() : Test::Base("Model::Compile::Legalize::DomainMembership") {}
        bool
        run() override {
            const unsigned int expected_solutions[] = {3, 5, 8, 3, 2, 3, 5, 5, 2};
            for (unsigned int i = 0; i < 9; i++)
                if (controlled(i) != expected_solutions[i])
                    return false;
            Gecode::Model empty_case;
            IntRef ex = empty_case.int_var(-1, 1);
            dom(empty_case, ex, IntSet());
            if (solution_count(empty_case.compile(ModelCompileLevel::Direct)) != 0)
                return false;
            Gecode::Model wide_case;
            IntRef wx = wide_case.int_var(-1, 1);
            dom(wide_case, wx, IntSet(Int::Limits::min, Int::Limits::max));
            branch(wide_case, {wx}, INT_VAR_NONE(), INT_VAL_MIN());
            if (solution_count(wide_case.compile(ModelCompileLevel::Direct)) != 3)
                return false;

            Gecode::Model model;
            IntRef x = model.int_var(Int::Limits::min, Int::Limits::max);
            IntRef alias = x;
            BoolRef variable = model.bool_var(), yes = model.bool_var(1, 1), no = model.bool_var(0, 0);
            const IntSet interval(-4, 4), sparse({-4, 0, 4}), empty, wide(Int::Limits::min, Int::Limits::max);
            dom(model, alias, interval);
            dom(model, x, sparse, eqv(variable));
            dom(model, x, wide, imp(variable));
            dom(model, x, sparse, eqv(true));
            dom(model, x, sparse, eqv(false));
            dom(model, x, empty, imp(false));
            dom(model, x, wide, imp(true));
            // FlatZinc set_in spells the same operations.
            dom(model, x, interval);
            dom(model, x, sparse, eqv(yes));
            dom(model, x, wide, imp(no));
            CompiledModel direct = model.compile(ModelCompileLevel::Direct);
            const auto records = Compiled::Table::records(direct);
            const ModelDetail::TableOpcode expected[] = {
                ModelDetail::TableOpcode::IntIn,     ModelDetail::TableOpcode::IntInReif,
                ModelDetail::TableOpcode::IntInImp,  ModelDetail::TableOpcode::IntInReif,
                ModelDetail::TableOpcode::IntInReif, ModelDetail::TableOpcode::IntInImp,
                ModelDetail::TableOpcode::IntInImp,  ModelDetail::TableOpcode::IntIn,
                ModelDetail::TableOpcode::IntInReif, ModelDetail::TableOpcode::IntInImp};
            if (records.size() != sizeof(expected) / sizeof(expected[0]))
                return false;
            for (std::size_t i = 0; i < records.size(); i++)
                if (Compiled::Table::opcode(records[i]) != expected[i] ||
                    records[i].kind() != ModelTableKind::IntegerDomain ||
                    Compiled::Table::variables(direct, i).size() != 1)
                    return false;
            if (Compiled::Table::tuples(direct, 0).size() != 2 || Compiled::Table::tuples(direct, 1).size() != 6 ||
                !Compiled::Table::tuples(direct, 5).empty() || Compiled::Table::tuples(direct, 6).size() != 2)
                return false;

            // Equal rows merge, while mode and domain remain distinct.
            Gecode::Model cse;
            IntRef cx = cse.int_var(-4, 4);
            BoolRef cb = cse.bool_var();
            dom(cse, cx, sparse);
            dom(cse, cx, sparse);
            dom(cse, cx, interval);
            dom(cse, cx, sparse, eqv(cb));
            dom(cse, cx, sparse, imp(cb));
            CompiledModel optimized = cse.compile(ModelCompileLevel::Advanced);
            if (Compiled::Table::records(optimized).size() != 4 || optimized.report().common_operations != 1 ||
                optimized.int_var_count() != 1 || optimized.bool_var_count() != 1)
                return false;

            // Validation is complete before the model is mutated.
            Gecode::Model left, right;
            // Read after the expected exception, which the analyzer does not model
            // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
            IntRef lx = left.int_var(0, 1), rx = right.int_var(0, 1);
            const std::uint64_t revision = Inspector::revision(left);
            // NOLINTEND(clang-analyzer-deadcode.DeadStores)
            try {
                dom(left, rx, sparse);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                dom(left, lx, sparse, static_cast<IntPropLevel>(255));
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (left.operation_count() != 0 || Inspector::revision(left) != revision)
                return false;

            // The model-070 terminal remains accepted by its integer owning family.
            BoolRef present = left.bool_var(1, 1);
            member(left, std::vector<Gecode::Model::OptionalIntExpr>{{lx, present}}, lx, present);
            branch(left, {lx}, INT_VAR_NONE(), INT_VAL_MIN());
            return solution_count(left.compile(ModelCompileLevel::Basic)) == 2;
        }
    } integer_domain_membership;

    /**
     * Legalizers keep the variables they create out of the retained set. Each
     * shape declares only Refs and posts one constraint that a legalizer
     * rewrites with new variables. Aliasing can merge user variables, so the
     * expectation is stated on the root: every retained slot holds the
     * variable of a user Ref.
     */
    class LegalizerAuxiliaryRetention : public Test::Base {
        /// A model whose variables are all Refs, needing one legalizer
        struct RefOnlyShape {
            const char* legalizer;
            Gecode::Model model;
            std::vector<IntRef> ints;
            std::vector<BoolRef> bools;
#ifdef GECODE_HAS_FLOAT_VARS
            std::vector<FloatRef> floats;
#endif
#ifdef GECODE_HAS_SET_VARS
            std::vector<SetRef> sets;
#endif
            explicit RefOnlyShape(const char* legalizer0) : legalizer(legalizer0) {}
            IntRef
            int_var(int min, int max) {
                ints.push_back(model.int_var(min, max));
                return ints.back();
            }
            BoolRef
            bool_var() {
                bools.push_back(model.bool_var());
                return bools.back();
            }
#ifdef GECODE_HAS_FLOAT_VARS
            FloatRef
            float_var(double min, double max) {
                floats.push_back(model.float_var(min, max));
                return floats.back();
            }
#endif
#ifdef GECODE_HAS_SET_VARS
            SetRef
            set_var(const IntSet& lub) {
                sets.push_back(model.set_var(IntSet::empty, lub));
                return sets.back();
            }
#endif
        };

        static RefOnlyShape
        sort_by_shape() {
            RefOnlyShape shape("sort-by");
            const IntRef x0 = shape.int_var(0, 2), x1 = shape.int_var(0, 2);
            const IntRef k0 = shape.int_var(0, 1), k1 = shape.int_var(0, 1);
            const IntRef y0 = shape.int_var(0, 2), y1 = shape.int_var(0, 2);
            sort_by(shape.model, {x0, x1}, {k0, k1}, {y0, y1});
            return shape;
        }
        static RefOnlyShape
        array_update_shape() {
            RefOnlyShape shape("array-update");
            const IntRef input = shape.int_var(0, 2), position = shape.int_var(0, 1);
            const IntRef value = shape.int_var(0, 2), result = shape.int_var(0, 2);
            write(shape.model, {input}, position, value, {result});
            return shape;
        }
        static RefOnlyShape
        span_shape() {
            RefOnlyShape shape("alternative-span");
            const IntRef start = shape.int_var(0, 2), duration = shape.int_var(1, 2);
            const IntRef child = shape.int_var(0, 2), child_duration = shape.int_var(1, 2);
            const BoolRef present = shape.bool_var(), child_present = shape.bool_var();
            span(shape.model, {start, present}, duration, {{child, child_present}}, {child_duration});
            return shape;
        }
        static RefOnlyShape
        int_global_shape() {
            RefOnlyShape shape("all-different");
            const IntRef x0 = shape.int_var(0, 3), x1 = shape.int_var(0, 3);
            const IntRef x2 = shape.int_var(0, 3);
            distinct(shape.model, {x0, x1, x2}, IntSet({0, 1}));
            return shape;
        }
        static RefOnlyShape
        count_global_shape() {
            RefOnlyShape shape("count-global");
            const IntRef x0 = shape.int_var(0, 2), x1 = shape.int_var(0, 2);
            const IntRef value = shape.int_var(0, 2), n = shape.int_var(0, 2);
            const BoolRef control = shape.bool_var();
            count(shape.model, {x0, x1}, value, IRT_EQ, n, eqv(control));
            return shape;
        }
        static RefOnlyShape
        count_matches_shape() {
            RefOnlyShape shape("count-matches");
            const IntRef x = shape.int_var(-10, Int::Limits::max);
            const IntRef n = shape.int_var(0, 2);
            count(shape.model, {x, x}, IntArgs({Int::Limits::min, -9}), IRT_EQ, n);
            return shape;
        }
#ifdef GECODE_HAS_SET_VARS
        static RefOnlyShape
        set_global_shape() {
            RefOnlyShape shape("set-global");
            const SetRef s0 = shape.set_var(IntSet(1, 3)), s1 = shape.set_var(IntSet(1, 3));
            count(shape.model, {s0, s1}, IntSet(1, 2), IRT_EQ, 1);
            return shape;
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        static RefOnlyShape
        float_piecewise_shape() {
            RefOnlyShape shape("float-piecewise");
            const FloatRef x = shape.float_var(0, 2), y = shape.float_var(0, 4);
            FloatValArgs xs(3);
            xs[0] = 0;
            xs[1] = 1;
            xs[2] = 2;
            FloatValArgs ys(3);
            ys[0] = 0;
            ys[1] = 1;
            ys[2] = 4;
            piecewise_linear(shape.model, x, y, xs, ys);
            return shape;
        }
        static RefOnlyShape
        float_neural_shape() {
            RefOnlyShape shape("float-neural");
            const FloatRef x = shape.float_var(-1, 1), y = shape.float_var(-1, 1);
            FloatValArgs bias(2);
            bias[0] = 0;
            bias[1] = 0;
            FloatValArgs weights(1);
            weights[0] = 1;
            neural_net(shape.model, {x}, IntArgs({0}), {y}, IntArgs({1}), bias, weights, IntArgs({0}), IntArgs({0, 0}),
                       ModelNeuronType::Relu);
            return shape;
        }
#endif
        static RefOnlyShape
        flexible_unary_shape() {
            RefOnlyShape shape("flexible-unary");
            const IntRef s0 = shape.int_var(0, 3), s1 = shape.int_var(0, 3);
            const IntRef d0 = shape.int_var(1, 2), d1 = shape.int_var(1, 2);
            gecode_schedule_unary(shape.model, {s0, s1}, {d0, d1});
            return shape;
        }
        static RefOnlyShape
        optional_cumulatives_shape() {
            RefOnlyShape shape("optional-cumulatives");
            const IntRef start = shape.int_var(0, 2), duration = shape.int_var(1, 2);
            const IntRef demand = shape.int_var(1, 1), machine = shape.int_var(0, 0);
            const BoolRef present = shape.bool_var();
            cumulatives(shape.model, {machine}, {start}, {duration}, {demand}, IntArgs({1}), true, {present});
            return shape;
        }
        static RefOnlyShape
        compact_cumulative_shape() {
            RefOnlyShape shape("compact-cumulative");
            const IntRef s0 = shape.int_var(0, 4), s1 = shape.int_var(0, 4);
            const IntRef d0 = shape.int_var(1, 1), d1 = shape.int_var(1, 1);
            const IntRef u0 = shape.int_var(1, 2), u1 = shape.int_var(1, 2);
            const IntRef capacity = shape.int_var(1, 4);
            cumulative(shape.model, capacity, {s0, s1}, {d0, d1}, {u0, u1});
            return shape;
        }
        static RefOnlyShape
        packing_shape() {
            RefOnlyShape shape("packing");
            const IntRef load = shape.int_var(0, 2), bin = shape.int_var(0, 1);
            const BoolRef present = shape.bool_var();
            bin_packing(shape.model, {load}, {bin}, IntArgs({1}), {present});
            return shape;
        }
        static RefOnlyShape
        graph_tree_shape() {
            RefOnlyShape shape("graph-tree");
            const BoolRef n0 = shape.bool_var(), n1 = shape.bool_var();
            const BoolRef edge = shape.bool_var();
            tree(shape.model, IntArgs({0}), IntArgs({1}), 0, {n0, n1}, {edge});
            return shape;
        }
        static RefOnlyShape
        graph_reachable_shape() {
            RefOnlyShape shape("graph-reachable");
            const BoolRef n0 = shape.bool_var(), n1 = shape.bool_var();
            const BoolRef edge = shape.bool_var();
            reachable(shape.model, IntArgs({0}), IntArgs({1}), 0, {n0, n1}, {edge});
            return shape;
        }

        /// Whether every slot of \a slots in \a root holds the variable of a
        /// Ref in \a refs. The slots come from the Inspector, since no public
        /// view shows which variables the root keeps.
        template <class VarArray, class Ref>
        static bool
        holds_only(const ModelSpace& root, const VarArray& slots, const std::vector<Ref>& refs) {
            for (int i = 0; i < slots.size(); i++) {
                const bool user = std::any_of(refs.begin(), refs.end(), [&](const Ref& ref) {
                    return root.var(ref).varimp() == slots[i].varimp();
                });
                if (!user)
                    return false;
            }
            return true;
        }
        /// Return the number of variables compiled into \a compiled
        static std::size_t
        compiled_variables(const CompiledModel& compiled) {
            std::size_t n = compiled.int_var_count() + compiled.bool_var_count();
#ifdef GECODE_HAS_FLOAT_VARS
            n += compiled.float_var_count();
#endif
#ifdef GECODE_HAS_SET_VARS
            n += compiled.set_var_count();
#endif
            return n;
        }
        /// Return the number of variables that \a root keeps
        static std::size_t
        retained_variables(const ModelSpace& root) {
            std::size_t n = static_cast<std::size_t>(Inspector::retained_ints(root).size()) +
                            static_cast<std::size_t>(Inspector::retained_bools(root).size());
#ifdef GECODE_HAS_FLOAT_VARS
            n += static_cast<std::size_t>(Inspector::retained_floats(root).size());
#endif
#ifdef GECODE_HAS_SET_VARS
            n += static_cast<std::size_t>(Inspector::retained_sets(root).size());
#endif
            return n;
        }
        /// Whether the root of \a shape compiled at \a level retains only its
        /// Refs, while its legalizer leaves more variables compiled than kept
        bool
        retains_only_refs(const RefOnlyShape& shape, ModelCompileLevel level) {
            const CompiledModel compiled = shape.model.compile(level);
            const std::unique_ptr<ModelSpace> root = compiled.root();
            const std::string where = std::string(shape.legalizer) + " at O" + std::to_string(static_cast<int>(level));
            bool user_slots = holds_only(*root, Inspector::retained_ints(*root), shape.ints) &&
                              holds_only(*root, Inspector::retained_bools(*root), shape.bools);
#ifdef GECODE_HAS_FLOAT_VARS
            user_slots = user_slots && holds_only(*root, Inspector::retained_floats(*root), shape.floats);
#endif
#ifdef GECODE_HAS_SET_VARS
            user_slots = user_slots && holds_only(*root, Inspector::retained_sets(*root), shape.sets);
#endif
            return check(user_slots, (where + ": every retained slot holds a user Ref").c_str()) &&
                   check(compiled_variables(compiled) > retained_variables(*root),
                         (where + ": the legalizer creates variables").c_str());
        }

    public:
        LegalizerAuxiliaryRetention() : Test::Base("Model::Compile::Legalize::AuxiliaryRetention") {}
        bool
        run() override {
            using Shape = RefOnlyShape (*)();
            const Shape shapes[] = {sort_by_shape,         array_update_shape,         span_shape,
                                    int_global_shape,      count_global_shape,         count_matches_shape,
#ifdef GECODE_HAS_SET_VARS
                                    set_global_shape,
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                                    float_piecewise_shape, float_neural_shape,
#endif
                                    flexible_unary_shape,  optional_cumulatives_shape, compact_cumulative_shape,
                                    packing_shape,         graph_tree_shape,           graph_reachable_shape};
            bool retained_only = true;
            for (Shape shape : shapes)
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic})
                    if (!retains_only_refs(shape(), level))
                        retained_only = false;
            return retained_only;
        }
    } legalizer_auxiliary_retention;

    class ExtremaSelection : public Test::Base {
        static std::vector<int>
        indexes(const CompiledModel& c, IntRef index) {
            DFS<ModelSpace> search(c.root().get());
            std::vector<int> values;
            while (std::unique_ptr<ModelSpace> solution{search.next()})
                values.push_back(solution->var(index).val());
            std::ranges::sort(values);
            return values;
        }

    public:
        ExtremaSelection() : Test::Base("Model::Compile::Legalize::Extrema::Selection") {}
        bool
        run() override {
            Gecode::Model strong;
            auto x = strong.int_vars(3, 1, 2);
            rel(strong, x[0] == 2);
            rel(strong, x[1] == 1);
            rel(strong, x[2] == 1);
            IntRef strong_index = strong.int_var(5, 7);
            argmin(strong, std::vector<IntRef>(x.begin(), x.end()), 5, strong_index, true);
            branch(strong, {strong_index}, INT_VAR_NONE(), INT_VAL_MIN());
            if (indexes(strong.compile(ModelCompileLevel::Direct), strong_index) != std::vector<int>({6}))
                return false;

            Gecode::Model weak;
            auto y = weak.int_vars(3, 1, 2);
            rel(weak, y[0] == 2);
            rel(weak, y[1] == 1);
            rel(weak, y[2] == 1);
            IntRef weak_index = weak.int_var(5, 7);
            argmin(weak, std::vector<IntRef>(y.begin(), y.end()), 5, weak_index, false);
            branch(weak, {weak_index}, INT_VAR_NONE(), INT_VAL_MIN());
            if (indexes(weak.compile(ModelCompileLevel::Basic), weak_index) != std::vector<int>({6, 7}))
                return false;

            Gecode::Model boolean;
            std::vector<BoolRef> bits = {boolean.bool_var(1, 1), boolean.bool_var(0, 0), boolean.bool_var(1, 1)};
            BoolRef smallest = boolean.bool_var(0, 0), largest = boolean.bool_var(1, 1);
            IntRef maximum_index = boolean.int_var(3, 5);
            min(boolean, bits, smallest);
            max(boolean, bits, largest);
            argmax(boolean, bits, 3, maximum_index, true);
            branch(boolean, {maximum_index}, INT_VAR_NONE(), INT_VAL_MIN());
            if (indexes(boolean.compile(ModelCompileLevel::Direct), maximum_index) != std::vector<int>({3}))
                return false;

            Gecode::Model negative;
            auto negative_values = negative.int_vars(2, 7, 8);
            rel(negative, negative_values[0] == 7);
            rel(negative, negative_values[1] == 8);
            IntRef negative_index = negative.int_var(2, 2);
            IntRef selected = negative.int_var(7, 7);
            argval(negative, std::vector<IntRef>(negative_values.begin(), negative_values.end()), -2, negative_index,
                   selected);
            if (indexes(negative.compile(ModelCompileLevel::Direct), negative_index) != std::vector<int>({2}))
                return false;

            Gecode::Model optional;
            IntRef absent = optional.int_var(-9, -9), kept = optional.int_var(4, 4);
            BoolRef no = optional.bool_var(0, 0), yes = optional.bool_var(1, 1);
            IntRef result = optional.int_var(4, 4), index = optional.int_var(11, 12);
            std::vector<Gecode::Model::OptionalIntExpr> values = {{absent, no}, {kept, yes}};
            min(optional, values, result);
            argmin(optional, values, 11, index, true);
            argval(optional, values, -11, index, result);
            CompiledModel guarded = optional.compile(ModelCompileLevel::Advanced);
            if (indexes(guarded, index) != std::vector<int>({12}) || Compiled::Extrema::records(guarded).size() != 3 ||
                Compiled::Extrema::presences(guarded, 0).size() != 2)
                return false;

            Gecode::Model absent_model;
            IntRef absent_value = absent_model.int_var(0, 1);
            BoolRef missing = absent_model.bool_var(0, 0);
            IntRef absent_result = absent_model.int_var(0, 1);
            min(absent_model, std::vector<Gecode::Model::OptionalIntExpr>{{absent_value, missing}}, absent_result);
            if (absent_model.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                return false;

            Gecode::Model boundaries;
            IntRef boundary_result = boundaries.int_var(0, 1);
            try {
                min(boundaries, std::vector<IntRef>{}, boundary_result);
                return false;
            } catch (const Int::TooFewArguments&) {
                // Expected
            }
            auto boundary_values = boundaries.int_vars(2, 0, 1);
            IntRef boundary_index = boundaries.int_var(0, 1);
            try {
                argval(boundaries, std::vector<IntRef>(boundary_values.begin(), boundary_values.end()),
                       Int::Limits::max, boundary_index, boundary_result);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            if (boundaries.operation_count() != 0)
                return false;

            Gecode::Model repeated;
            auto z = repeated.int_vars(2, 0, 1);
            IntRef minimum = repeated.int_var(0, 1);
            min(repeated, std::vector<IntRef>(z.begin(), z.end()), minimum);
            min(repeated, std::vector<IntRef>(z.begin(), z.end()), minimum);
            ModelCompileOptions cse_options;
            cse_options.level = ModelCompileLevel::Full;
            cse_options.disable_passes = {"auto-table"};
            CompiledModel cse = repeated.compile(cse_options);
            if (Compiled::Extrema::records(cse).size() != 1 || Compiled::Extrema::variables(cse, 0).size() != 2 ||
                cse.report().common_operations != 1)
                return false;

            // Plain extrema carry no tie break, so user-pass readiness accepts them.
            Gecode::Model passes;
            auto values_with_pass = passes.int_vars(2, 0, 3);
            std::vector<IntRef> plain(values_with_pass.begin(), values_with_pass.end());
            std::vector<BoolRef> flags = {passes.bool_var(0, 1), passes.bool_var(0, 1)};
            BoolRef present = passes.bool_var(0, 1);
            std::vector<Gecode::Model::OptionalIntExpr> guarded_values = {{values_with_pass[0], present},
                                                                          {values_with_pass[1], passes.bool_var(1, 1)}};
            min(passes, plain, passes.int_var(0, 3));
            max(passes, plain, passes.int_var(0, 3));
            min(passes, flags, passes.bool_var(0, 1));
            max(passes, flags, passes.bool_var(0, 1));
            min(passes, guarded_values, passes.int_var(0, 3));
            max(passes, guarded_values, passes.int_var(0, 3));
            ModelCompileOptions pass_options;
            pass_options.level = ModelCompileLevel::Advanced;
            model_add_pass(pass_options, "test/extrema-readiness", ModelPassPlacement::before("cse"), [](auto&) {});
            CompiledModel with_pass = passes.compile(pass_options);
            if (Compiled::Extrema::records(with_pass).size() != 6)
                return false;
            for (std::size_t i = 0; i < Compiled::Extrema::records(with_pass).size(); i++)
                if (Compiled::Extrema::records(with_pass)[i].tiebreak())
                    return false;

            Gecode::Model scaled;
            auto q = scaled.int_vars(2, 0, 1);
            IntRef m = scaled.int_var(0, 1);
            for (unsigned int i = 0; i < 1024; i++)
                min(scaled, std::vector<IntRef>(q.begin(), q.end()), m);
            CompiledModel bounded = scaled.compile(ModelCompileLevel::Direct);
            return Compiled::Extrema::records(bounded).size() == 1024;
        }
    } extrema_selection;

    /// Integer argmin and argmax whose selector becomes an array element.
    class ExtremaSharedVariables : public Test::Base {
        static constexpr int offset = 1;
        using Tuples = std::vector<std::vector<int>>;

        /// Post \a opcode over \a values with selector \a index.
        static void
        post(Gecode::Model& m, ModelExtremaOpcode opcode, const std::vector<IntRef>& values, IntRef index) {
            if (opcode == ModelExtremaOpcode::ArgMinimum)
                argmin(m, values, offset, index);
            else
                argmax(m, values, offset, index);
        }

        /// Return the tuples (a0,a1,a2,y) with y-offset the first extremum
        /// position of a over 0..3 and y equal to a1.
        static Tuples
        expected(ModelExtremaOpcode opcode) {
            Tuples tuples;
            for (int a0 = 0; a0 < 4; a0++)
                for (int a1 = 0; a1 < 4; a1++)
                    for (int a2 = 0; a2 < 4; a2++) {
                        const int a[3] = {a0, a1, a2};
                        int best = 0;
                        for (int i = 1; i < 3; i++)
                            if (opcode == ModelExtremaOpcode::ArgMinimum ? a[i] < a[best] : a[i] > a[best])
                                best = i;
                        if (best + offset == a1)
                            tuples.push_back({a0, a1, a2, a1});
                    }
            return tuples;
        }

        static Tuples
        solutions(const CompiledModel& compiled, const std::vector<IntRef>& a, IntRef y) {
            auto root = compiled.root();
            DFS<ModelSpace> search(root.get());
            Tuples tuples;
            while (std::unique_ptr<ModelSpace> s{search.next()})
                tuples.push_back({s->var(a[0]).val(), s->var(a[1]).val(), s->var(a[2]).val(), s->var(y).val()});
            std::ranges::sort(tuples);
            return tuples;
        }

        /// Check that \a m has the expected solutions at every level under
        /// \a options with each level filled in.
        static bool
        solves_at_every_level(const Gecode::Model& m, ModelCompileOptions options, ModelExtremaOpcode opcode,
                              const std::vector<IntRef>& a, IntRef y) {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full}) {
                options.level = level;
                if (solutions(m.compile(options), a, y) != expected(opcode)) {
                    olog << "shared extrema: wrong solutions at level " << static_cast<int>(level) << '\n';
                    return false;
                }
            }
            return true;
        }

        /// Check that the selector equal to an array element solves alike.
        static bool
        equal_selector(ModelExtremaOpcode opcode) {
            Gecode::Model m;
            auto x = m.int_vars(3, 0, 3);
            const std::vector<IntRef> a(x.begin(), x.end());
            IntRef y = m.int_var(0, 3);
            post(m, opcode, a, y);
            rel(m, y == a[1]);
            branch(m, {a[0], a[1], a[2], y}, INT_VAR_NONE(), INT_VAL_MIN());
            return solves_at_every_level(m, ModelCompileOptions(), opcode, a, y);
        }

        /// Check that a user pass aliasing the selector to an array element
        /// solves alike.
        static bool
        aliased_selector(ModelExtremaOpcode opcode) {
            Gecode::Model m;
            auto x = m.int_vars(3, 0, 3);
            const std::vector<IntRef> a(x.begin(), x.end());
            IntRef y = m.int_var(0, 3);
            post(m, opcode, a, y);
            branch(m, {a[0], a[1], a[2], y}, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions options;
            model_add_pass(options, "test/alias-extrema-selector", ModelPassPlacement::before("normalization"),
                           [](ModelPassContext& context) { context.alias_int(1, 3); });
            return solves_at_every_level(m, options, opcode, a, y);
        }

        /// Check that the selector inside the array is rejected at posting.
        static bool
        rejects_selector_in_array(ModelExtremaOpcode opcode) {
            Gecode::Model m;
            auto x = m.int_vars(2, 0, 3);
            IntRef y = m.int_var(0, 3);
            try {
                post(m, opcode, {x[0], y, x[1]}, y);
                return false;
            } catch (const Int::ArgumentSame&) {
                // Expected
            }
            return m.operation_count() == 0;
        }

        /// Check that the optional form still accepts its selector inside
        /// the array.
        static bool
        accepts_optional_selector_in_array() {
            Gecode::Model m;
            IntRef x = m.int_var(0, 3), y = m.int_var(0, 3);
            BoolRef yes = m.bool_var(1, 1);
            const std::vector<Gecode::Model::OptionalIntExpr> values = {{x, yes}, {y, yes}};
            argmin(m, values, offset, y);
            argmax(m, values, offset, y);
            return m.operation_count() == 2 && m.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED;
        }

    public:
        ExtremaSharedVariables() : Test::Base("Model::Compile::Legalize::Extrema::SharedVariables") {}
        bool
        run() override {
            try {
                for (auto opcode : {ModelExtremaOpcode::ArgMinimum, ModelExtremaOpcode::ArgMaximum})
                    if (!equal_selector(opcode) || !aliased_selector(opcode) || !rejects_selector_in_array(opcode))
                        return false;
                return accepts_optional_selector_in_array();
            } catch (const std::exception& error) {
                olog << error.what() << '\n';
                return false;
            }
        }
    } extrema_shared_variables;

    /// Distinct lowerings whose variables repeat after aliasing.
    class DistinctSharedVariables : public Test::Base {
        using Tuple = std::vector<int>;
        using Tuples = std::vector<Tuple>;
        using Predicate = std::function<bool(const Tuple&)>;
        static constexpr int max_value = 2;

        /// Return the tuples of \a n values in 0..max_value satisfying
        /// \a holds, in lexicographic order.
        static Tuples
        expected(int n, const Predicate& holds) {
            Tuples tuples;
            Tuple t(n, 0);
            while (true) {
                if (holds(t))
                    tuples.push_back(t);
                int i = n - 1;
                while (i >= 0 && t[i] == max_value)
                    t[i--] = 0;
                if (i < 0)
                    return tuples;
                t[i]++;
            }
        }

        static Tuples
        solutions(const CompiledModel& compiled, const std::vector<IntRef>& x) {
            auto root = compiled.root();
            DFS<ModelSpace> search(root.get());
            Tuples tuples;
            while (std::unique_ptr<ModelSpace> s{search.next()}) {
                Tuple t;
                for (IntRef v : x)
                    t.push_back(s->var(v).val());
                tuples.push_back(t);
            }
            std::ranges::sort(tuples);
            return tuples;
        }

        /// Check that \a m has the solutions \a expected over \a x at every
        /// level under \a options with each level filled in.
        static bool
        solves_at_every_level(const Gecode::Model& m, ModelCompileOptions options, const std::vector<IntRef>& x,
                              const Tuples& expected, const char* shape) {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full}) {
                options.level = level;
                if (solutions(m.compile(options), x) != expected) {
                    olog << shape << ": wrong solutions at level " << static_cast<int>(level) << '\n';
                    return false;
                }
            }
            return true;
        }

        /// Return options with a user pass aliasing integer variables
        /// \a keep and \a other.
        static ModelCompileOptions
        aliasing(std::uint32_t keep, std::uint32_t other) {
            ModelCompileOptions options;
            model_add_pass(options, "test/alias-distinct-terms", ModelPassPlacement::before("normalization"),
                           [keep, other](ModelPassContext& context) { context.alias_int(keep, other); });
            return options;
        }

        /// Return \a n integer variables over 0..max_value.
        static std::vector<IntRef>
        variables(Gecode::Model& m, int n) {
            auto x = m.int_vars(n, 0, max_value);
            return std::vector<IntRef>(x.begin(), x.end());
        }

        /// Check distinct with \a offsets whose first two variables a user
        /// pass aliases.
        static bool
        user_aliased_distinct(const IntArgs& offsets) {
            Gecode::Model m;
            const auto x = variables(m, 3);
            distinct(m, offsets, x);
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
            const Tuples tuples = expected(3, [&offsets](const Tuple& t) {
                if (t[0] != t[1])
                    return false;
                for (int i = 0; i < 3; i++)
                    for (int j = i + 1; j < 3; j++)
                        if (t[i] + offsets[i] == t[j] + offsets[j])
                            return false;
                return true;
            });
            return solves_at_every_level(m, aliasing(0, 1), x, tuples, "aliased distinct");
        }

        /// Check all_different_except over 0 whose first two variables are
        /// equal, by Basic aliasing or by a user pass.
        static bool
        aliased_distinct_except(bool user_pass) {
            Gecode::Model m;
            const auto x = variables(m, 3);
            distinct(m, x, IntSet({0}));
            if (!user_pass)
                rel(m, x[0] == x[1]);
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
            const Tuples tuples = expected(3, [](const Tuple& t) {
                if (t[0] != t[1])
                    return false;
                for (int i = 0; i < 3; i++)
                    for (int j = i + 1; j < 3; j++)
                        if (t[i] != 0 && t[i] == t[j])
                            return false;
                return true;
            });
            return solves_at_every_level(m, user_pass ? aliasing(0, 1) : ModelCompileOptions(), x, tuples,
                                         "aliased all_different_except");
        }

        /// Check all_different_except over 0 that repeats a variable spanning
        /// the whole integer range, so the repeat must take the exception.
        static bool
        full_range_distinct_except() {
            Gecode::Model m;
            const IntRef x = m.int_var(Int::Limits::min, Int::Limits::max);
            distinct(m, std::vector<IntRef>{x, x}, IntSet({0}));
            branch(m, std::vector<IntRef>{x}, INT_VAR_NONE(), INT_VAL_MIN());
            return solves_at_every_level(m, ModelCompileOptions(), {x}, {{0}}, "full-range all_different_except");
        }

        /// Whether \a q is the stable sorting permutation of \a a.
        static bool
        sorts_stably(const Tuple& a, const Tuple& q) {
            const int n = static_cast<int>(a.size());
            Tuple used(n, 0);
            for (int i = 0; i < n; i++) {
                if (q[i] < 0 || q[i] >= n || used[q[i]]++)
                    return false;
                if (i > 0 && (a[q[i - 1]] > a[q[i]] || (a[q[i - 1]] == a[q[i]] && q[i - 1] > q[i])))
                    return false;
            }
            return true;
        }

        /// Check integer arg_sort whose first two permutation entries are
        /// equal, by Basic aliasing or by a user pass.
        static bool
        aliased_arg_sort(bool user_pass) {
            Gecode::Model m;
            const auto a = variables(m, 3), q = variables(m, 3);
            arg_sort(m, a, q);
            if (!user_pass)
                rel(m, q[0] == q[1]);
            std::vector<IntRef> x(a);
            x.insert(x.end(), q.begin(), q.end());
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
            const Tuples tuples = expected(6, [](const Tuple& t) {
                return t[3] == t[4] && sorts_stably(Tuple(t.begin(), t.begin() + 3), Tuple(t.begin() + 3, t.end()));
            });
            return solves_at_every_level(m, user_pass ? aliasing(3, 4) : ModelCompileOptions(), x, tuples,
                                         "aliased arg_sort");
        }

#ifdef GECODE_HAS_FLOAT_VARS
        /// Check float arg_sort over fixed values whose first two
        /// permutation entries are equal, by Basic aliasing or by a user pass.
        static bool
        aliased_float_arg_sort(bool user_pass) {
            Gecode::Model m;
            const Tuple values = {2, 0, 1};
            std::vector<FloatRef> a;
            for (int v : values)
                a.push_back(m.float_var(v, v));
            const auto q = variables(m, 3);
            arg_sort(m, a, q);
            if (!user_pass)
                rel(m, q[0] == q[1]);
            branch(m, q, INT_VAR_NONE(), INT_VAL_MIN());
            const Tuples tuples =
                expected(3, [&values](const Tuple& t) { return t[0] == t[1] && sorts_stably(values, t); });
            return solves_at_every_level(m, user_pass ? aliasing(0, 1) : ModelCompileOptions(), q, tuples,
                                         "aliased float arg_sort");
        }
#endif
    public:
        DistinctSharedVariables() : Test::Base("Model::Compile::Legalize::DistinctSharedVariables") {}
        bool
        run() override {
            try {
                if (!user_aliased_distinct(IntArgs({0, 0, 0})) || !user_aliased_distinct(IntArgs({0, 1, 0})) ||
                    !full_range_distinct_except())
                    return false;
                for (bool user_pass : {false, true}) {
                    if (!aliased_distinct_except(user_pass) || !aliased_arg_sort(user_pass))
                        return false;
#ifdef GECODE_HAS_FLOAT_VARS
                    if (!aliased_float_arg_sort(user_pass))
                        return false;
#endif
                }
                return true;
            } catch (const std::exception& error) {
                olog << error.what() << '\n';
                return false;
            }
        }
    } distinct_shared_variables;

    class NoOverlapLowering : public Test::Base {
        /// A rectangle packing record as lowering preparation receives it,
        /// with the number of end equalities x + w - e = 0 beside it
        struct RectangleRow {
            std::size_t variables, values;
            bool explicit_ends;
        };
        struct Rectangles {
            std::vector<RectangleRow> rows;
            std::size_t end_equalities = 0;
        };
        static Rectangles
        rectangles(const Gecode::Model& model) {
            Rectangles found;
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Direct;
            (void)ModelSupport::compile_observed(model, options, [&](ModelPassContext& context) {
                for (const auto& r : ModelPacking::records(context))
                    if (r.record.kind() == ModelPackingKind::RectangleStrict ||
                        r.record.kind() == ModelPackingKind::RectangleNonstrict)
                        found.rows.push_back({ModelPacking::variables(context, r.index).size(),
                                              ModelPacking::values(context, r.index).size(), r.record.explicit_ends()});
                for (const auto& linear : ModelSupport::int_linears(context)) {
                    if (linear.relation != IRT_EQ || linear.right != 0 || linear.terms.size() != 3)
                        continue;
                    std::vector<int> coefficients;
                    for (const auto& term : linear.terms)
                        coefficients.push_back(term.coefficient());
                    found.end_equalities += coefficients == std::vector<int>({1, 1, -1});
                }
            });
            return found;
        }
        /// Return whether \a model keeps one rectangle record over its eight
        /// variables, with no constants and no end equalities
        static bool
        plain_rectangles(const Gecode::Model& model) {
            const Rectangles found = rectangles(model);
            return found.rows.size() == 1 && found.rows[0].variables == 8U && found.rows[0].values == 0 &&
                   !found.rows[0].explicit_ends && found.end_equalities == 0;
        }

    public:
        NoOverlapLowering() : Test::Base("Model::Compile::Legalize::NoOverlap") {}
        bool
        run() override {
            Gecode::Model fixed;
            auto fx = fixed.int_vars(2, 0, 3), fy = fixed.int_vars(2, 0, 2);
            auto fw = fixed.int_vars(2, 2, 2), fh = fixed.int_vars(2, 1, 1);
            no_overlap(fixed, std::vector<IntRef>{fx[0], fx[1]}, std::vector<IntRef>{fw[0], fw[1]},
                       std::vector<IntRef>{fy[0], fy[1]}, std::vector<IntRef>{fh[0], fh[1]});
            Gecode::Model variable;
            auto vx = variable.int_vars(2, 0, 3), vy = variable.int_vars(2, 0, 2), vw = variable.int_vars(2, 1, 2),
                 vh = variable.int_vars(2, 1, 2);
            no_overlap(variable, std::vector<IntRef>{vx[0], vx[1]}, std::vector<IntRef>{vw[0], vw[1]},
                       std::vector<IntRef>{vy[0], vy[1]}, std::vector<IntRef>{vh[0], vh[1]});
            return check(plain_rectangles(fixed), "fixed sizes keep one plain rectangle record") &&
                   check(plain_rectangles(variable), "variable sizes keep one plain rectangle record");
        }
    } no_overlap_lowering;

}} // namespace Test::Model

// STATISTICS: test-model-compile
