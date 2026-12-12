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
 * Legalization tests: each legalizer rewrites its records into ones the
 * lowering accepts, and the compiled model keeps the solutions.
 */

#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/records/packing.hh>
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
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::Compiled;
    using ModelSupport::Inspector;
    using ModelSupport::rejects;
    using ModelSupport::solution_count;

    /*
     * Literal controls, which the semantic registrations do not post, and
     * constraints that a false implication discards.
     */
    class ReifiedRelations : public Test::Base {
    public:
        ReifiedRelations() : Test::Base("Model::Compile::Legalize::ReifiedRelations") {}
        bool
        run() override {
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
            linear(discarded, IntArgs({1, -1, 0, 2}), {discarded_x, discarded_x, discarded_x, discarded_x}, IRT_EQ, 0,
                   imp(false));
            CompiledModel compact = discarded.compile(ModelCompileLevel::Direct);
            if (compact.operation_count() != 0 || compact.report().lowered_int_vars != 1)
                return false;

            // Repeated and zero-coefficient terms keep the reified solutions.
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
            return solution_count(normalized.compile(ModelCompileLevel::Full)) ==
                   solution_count(normalized.compile(ModelCompileLevel::Direct));
        }
    } reified_relations;

    /// Boolean relations with literal controls
    class BoolRelations : public Test::Base {
    public:
        BoolRelations() : Test::Base("Model::Compile::Legalize::BoolRelations") {}
        bool
        run() override {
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
            return true;
        }
    } bool_relations;

    /// A FlatZinc Not, empty and singleton clauses, and malformed raw forms
    class BoolConnectives : public Test::Base {
    public:
        BoolConnectives() : Test::Base("Model::Compile::Legalize::BoolConnectives") {}
        bool
        run() override {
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
            return rejects<ModelInvalidArgument>(
                       raw,
                       [&] {
                           flatzinc_bool_connective(raw, raw_variables[0], static_cast<FlatZincBoolConnective>(255),
                                                    raw_variables[1], FlatZincBool::constant(true));
                       }) &&
                   rejects<ModelInvalidArgument>(
                       raw, [&] { flatzinc_bool_clause(raw, {raw_variables[0]}, {}, rimp(raw_variables[1])); });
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
                const CompiledModel compiled = model.compile(level);
                if (!check(PropagatorGroup::all.size(*compiled.root()) == 1,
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

            Gecode::Model typed;
            auto tb = typed.bool_vars(2);
            auto tx = typed.int_vars(2, 0, 1);
            const Twins typed_models = twins(typed, [&](Gecode::Model& m, Link how) {
                link(m, tb[0], tx[1], how);
                link(m, tb[1], tx[0], how);
                branch(m, tx, INT_VAR_NONE(), INT_VAL_MIN());
            });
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
                if (!check(solution_count(preserved_models.bool2int.compile(level)) == 1,
                           "the kept integer has one solution"))
                    return false;
            }
            if (!check(agree(preserved_models, {px, py}, {pb}), "a kept integer agrees with its channel twin"))
                return false;

            // Without liveness the Boolean survives its consumed channel, which
            // must not leave the integer a view of it. The objective keeps the
            // equality a linear.
            Gecode::Model consumed;
            IntRef cx = consumed.int_var(0, 3);
            flatzinc_bool2int(consumed, consumed.bool_aux(), cx, IPL_DOM);
            rel(consumed, cx == 1);
            minimize(consumed, cx);
            branch(consumed, {cx}, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions without_liveness;
            without_liveness.level = ModelCompileLevel::Full;
            without_liveness.disable_passes = {"liveness"};
            return check(solve(consumed.compile(without_liveness), {cx}, {}).solutions ==
                             std::vector<std::string>{"1,|"},
                         "a consumed channel leaves no view");
        }
    } bool_int_channel;

    class ArrayChannelConstraints : public Test::Base {
    public:
        ArrayChannelConstraints() : Test::Base("Model::Compile::Legalize::ArrayChannel") {}
        bool
        run() override {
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
            Gecode::Model bounded;
            IntRef high = bounded.int_var(Int::Limits::max, Int::Limits::max), zero = bounded.int_var(0, 0);
            channel(bounded, {high}, Int::Limits::max, {zero}, 0);
            if (bounded.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                return false;
            return rejects<Int::OutOfLimits>(bounded,
                                             [&] { channel(bounded, {high}, Int::Limits::max + 1, {zero}, 0); }) &&
                   rejects<Int::OutOfLimits>(bounded,
                                             [&] { channel(bounded, {high}, 0, {zero}, Int::Limits::min - 1); });
        }
    } array_channel_constraints;

    class CompactCumulativeLegalization : public Test::Base {
    public:
        CompactCumulativeLegalization() : Test::Base("Model::Compile::Legalize::CompactCumulative") {}
        bool
        run() override {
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
            } catch (const ModelLimitExceeded&) {
                // Expected
            }
            Gecode::Model invalid;
            const auto edge = invalid.int_var(Int::Limits::max, Int::Limits::max);
            const auto positive = invalid.int_var(1, 1), usage = invalid.int_var(1, 2);
            const auto cap = invalid.int_var(1, 4);
            return rejects<Int::OutOfLimits>(
                invalid, [&] { cumulative(invalid, cap, {edge, edge}, {positive, positive}, {usage, usage}); });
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
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full})
                for (bool is_optional : {false, true}) {
                    const Tasks tasks = record(is_optional);
                    if (!check(solved(tasks, tasks.model.compile(level)) == expected(is_optional),
                               "flexible unary solutions are the non-overlapping assignments"))
                        return false;
                }
            Gecode::Model negative;
            const auto start = negative.int_var(0, 1), duration = negative.int_var(-1, 1);
            return rejects<Int::OutOfLimits>(negative, [&] { gecode_schedule_unary(negative, {start}, {duration}); });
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
#ifdef GECODE_HAS_SET_VARS
        /// The solutions of a union selection from \a constants, or from set
        /// variables unless \a constant, in the offset form or as the shifted
        /// native form the FlatZinc route used to post.
        static std::set<std::vector<int>>
        set_selection(const std::vector<IntSet>& constants, bool constant, bool offset_form) {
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
        }
#endif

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
            const BoolRef edge = outside.bool_var();
            if (!rejects<ModelOutOfRange>(outside, [&] {
                    gecode_reachable(outside, IntArgs({1}), IntArgs({3}), 1, selected, {edge}, 1, false);
                }))
                return false;
#ifdef GECODE_HAS_SET_VARS
            const std::vector<IntSet> constants{IntSet({1}), IntSet(2, 3)};
            for (bool constant : {true, false}) {
                const auto offset_solutions = set_selection(constants, constant, true);
                if (!check(!offset_solutions.empty() && offset_solutions == set_selection(constants, constant, false),
                           "offset set selection equals the shifted native form"))
                    return false;
            }
            Gecode::Model negative;
            const SetRef selector = negative.set_var(IntSet::empty, IntSet(0, 3));
            const SetRef result = negative.set_var(IntSet::empty, IntSet(0, 3));
            return rejects<Int::OutOfLimits>(negative, [&] {
                gecode_array_set_element(negative, SOT_UNION, constants, -1, selector, result, IntSet(0, 3));
            });
#else
            return true;
#endif
        }
    } frontend_offsets;

    class RegularToDfaPass : public Test::Base {
    public:
        RegularToDfaPass() : Test::Base("Model::Compile::Legalize::RegularToDfa") {}
        bool
        run() override {
            Gecode::Model malformed;
            auto mx = malformed.int_vars(1, 1, 2);
            auto mc = malformed.int_var(-10, 10);
            return rejects<ModelInvalidArgument>(malformed,
                                                 [&] {
                                                     cost_regular(malformed, std::vector<IntRef>(mx.begin(), mx.end()),
                                                                  1, 2, IntArgs({1, 2}), 1, IntSet({1}),
                                                                  IntArgs({0, 1}), mc);
                                                 }) &&
                   rejects<ModelInvalidArgument>(malformed, [&] {
                       regular_nfa(malformed, std::vector<IntRef>(mx.begin(), mx.end()), 1, 2,
                                   {IntSet({1}), IntSet({2})}, 1, IntSet({1}));
                   });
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

    /// Count with literal controls, which the semantic registrations do not post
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
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full})
                for (auto mode : {RM_EQV, RM_IMP, RM_RIMP})
                    for (int result = 0; result <= 1; result++)
                        for (bool control : {false, true}) {
                            Native native(result, control ? 1 : 0, mode);
                            Gecode::Model model;
                            IntRef x = model.int_var(0, 0), value = model.int_var(0, 0);
                            IntRef n = model.int_var(result, result);
                            count(model, {x}, value, IRT_EQ, n,
                                  mode == RM_EQV   ? eqv(control)
                                  : mode == RM_IMP ? imp(control)
                                                   : rimp(control),
                                  IPL_DOM);
                            if ((model.compile(level).root()->status() != SS_FAILED) != (native.status() != SS_FAILED))
                                return false;
                        }
            // A control that is not the first Boolean keeps its index.
            Gecode::Model shifted;
            IntRef x = shifted.int_var(0, 0), value = shifted.int_var(0, 0);
            IntRef result = shifted.int_var(1, 1);
            (void)shifted.bool_var(0, 0);
            BoolRef control = shifted.bool_var(1, 1);
            count(shifted, {x}, value, IRT_EQ, result, eqv(control));
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full})
                if (shifted.compile(level).root()->status() == SS_FAILED)
                    return false;
            return true;
        }

    public:
        CountGlobalConstraints() : Test::Base("Model::Compile::Legalize::CountGlobal") {}
        bool
        run() override {
            if (!reification_truth_table())
                return false;
            // Values outside an open cover are unconstrained, also when empty.
            Gecode::Model open;
            IntRef outside = open.int_var(2, 2), none = open.int_var(0, 0);
            gecode_global_cardinality(open, {outside}, IntArgs({1}), {none});
            Gecode::Model bounded;
            IntRef outside_bound = bounded.int_var(2, 2);
            gecode_global_cardinality(bounded, {outside_bound}, IntArgs({1}), IntArgs({0}), IntArgs({0}));
            Gecode::Model empty_open;
            gecode_global_cardinality(empty_open, std::vector<IntRef>{}, IntArgs(), IntArgs(), IntArgs());
            for (const Gecode::Model* model : {&open, &bounded, &empty_open})
                if (model->compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            // A closed empty cover admits no value.
            Gecode::Model empty_closed;
            IntRef uncovered = empty_closed.int_var(0, 1);
            count(empty_closed, {uncovered}, std::vector<IntRef>{}, IntArgs(), IPL_DOM);
            if (empty_closed.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                return false;
            Gecode::Model limits;
            IntRef lv = limits.int_var(0, 1), lc = limits.int_var(0, 1);
            return rejects<Int::OutOfLimits>(limits, [&] { count(limits, {lv}, INT_MAX, IRT_EQ, 0); }) &&
                   rejects<Int::OutOfLimits>(limits, [&] { count(limits, {lv}, 0, IRT_EQ, INT_MAX); }) &&
                   rejects<Int::OutOfLimits>(limits, [&] { count(limits, {lv}, IntSet(0, 0), IRT_EQ, INT_MAX); }) &&
                   rejects<Int::OutOfLimits>(limits,
                                             [&] { count(limits, {lv}, IntSet(INT_MAX, INT_MAX), IRT_EQ, 0); }) &&
                   rejects<Int::OutOfLimits>(limits, [&] { count(limits, {lv}, {lc}, IntArgs({INT_MAX})); });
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

    /// Global constraints at the integer limits and with repeated variables
    class RoutedGlobalConstraints : public Test::Base {
        static constexpr ModelCompileLevel levels[] = {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                       ModelCompileLevel::Advanced, ModelCompileLevel::Full};
        /// Count matches whose offsets the native propagator cannot hold
        static bool
        count_matches_legalized() {
            for (auto level : levels) {
                Gecode::Model model;
                const IntRef x = model.int_var(-10, Int::Limits::max);
                const IntRef n = model.int_var(0, 2);
                count(model, {x, x}, IntArgs({Int::Limits::min, -9}), IRT_EQ, n);
                rel(model, x <= -8);
                branch(model, {x, n}, INT_VAR_NONE(), INT_VAL_MIN());
                if (!check(solution_count(model.compile(level)) == 3, "legalized count matches solutions"))
                    return false;
            }
            Gecode::Model impossible;
            const IntRef z = impossible.int_var(0, Int::Limits::max);
            const IntRef n = impossible.int_var(0, 2);
            count(impossible, {z, z}, IntArgs({Int::Limits::min, Int::Limits::min}), IRT_EQ, n);
            rel(impossible, z <= 1);
            branch(impossible, {z, n}, INT_VAR_NONE(), INT_VAL_MIN());
            return check(solution_count(impossible.compile(ModelCompileLevel::Direct)) == 2,
                         "impossible matches count zero");
        }
        static bool
        optional_distinct() {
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
            return check(mandatory.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED,
                         "a repeated mandatory variable fails");
        }

    public:
        RoutedGlobalConstraints() : Test::Base("Model::Compile::Legalize::RoutedGlobals") {}
        bool
        run() override {
            return count_matches_legalized() && optional_distinct();
        }
    } routed_global_constraints;

    /// Sequence bounds outside the window, repeated variables and remapped optional entries
    class SequencePrecedeConstraints : public Test::Base {
        static bool
        satisfiable(Gecode::Model& model) {
            return model.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED;
        }

    public:
        SequencePrecedeConstraints() : Test::Base("Model::Compile::Legalize::SequencePrecede") {}
        bool
        run() override {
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
            Gecode::Model optional_sliding;
            IntRef omitted = optional_sliding.int_var(1, 1), kept = optional_sliding.int_var(0, 0);
            BoolRef missing = optional_sliding.bool_var(0, 0), available = optional_sliding.bool_var(1, 1);
            const std::vector<Gecode::Model::OptionalIntExpr> entries{{omitted, missing}, {kept, available}};
            if (!rejects<ModelInvalidArgument>(optional_sliding,
                                               [&] { sequence(optional_sliding, entries, IntSet(1, 1), 3, 0, 0); }))
                return false;
            // The chain is bounded by the length, not by the upper bounds.
            Gecode::Model wide_chain;
            auto wc = wide_chain.int_vars(2, 0, Int::Limits::max);
            seq_precede_chain(wide_chain, std::vector<IntRef>{wc[0], wc[1]});
            if (!satisfiable(wide_chain))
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
            Gecode::Model aliases;
            IntRef repeated = aliases.int_var(1, 1);
            sequence(aliases, {repeated, repeated}, IntSet(1, 1), 2, 2, 2);
            return satisfiable(aliases);
        }
    } sequence_precede_constraints;

    class TableMemberBoundaries : public Test::Base {
    public:
        TableMemberBoundaries() : Test::Base("Model::Compile::Legalize::TableMember::Boundaries") {}
        bool
        run() override {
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
            // A zero-arity table holds exactly when it has the empty tuple.
            TupleSet none(0), empty_tuple(0);
            none.finalize();
            empty_tuple.add(IntArgs()).finalize();
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full})
                for (bool reverse : {false, true}) {
                    Gecode::Model both;
                    extensional(both, Gecode::Model::IntExprArgs(), reverse ? none : empty_tuple);
                    extensional(both, Gecode::Model::IntExprArgs(), reverse ? empty_tuple : none);
                    if (both.compile(level).root()->status() != SS_FAILED)
                        return false;
                }
            Gecode::Model reified_none;
            BoolRef holds = reified_none.bool_var();
            extensional(reified_none, Gecode::Model::IntExprArgs(), none, eqv(holds));
            const std::unique_ptr<ModelSpace> root = reified_none.compile(ModelCompileLevel::Direct).root();
            return root->status() != SS_FAILED && root->var(holds).assigned() && root->var(holds).val() == 0;
        }
    } table_member_boundaries;

    /// Domain constraints with literal controls and empty or full sets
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

            // An optional member may seek the value of its own entry.
            Gecode::Model own;
            IntRef x = own.int_var(0, 1);
            BoolRef present = own.bool_var(1, 1);
            member(own, std::vector<Gecode::Model::OptionalIntExpr>{{x, present}}, x, present);
            branch(own, {x}, INT_VAR_NONE(), INT_VAL_MIN());
            return solution_count(own.compile(ModelCompileLevel::Basic)) == 2;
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
                                    count_global_shape,    count_matches_shape,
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

    /// Extrema over absent entries and at the boundaries
    class ExtremaSelection : public Test::Base {
    public:
        ExtremaSelection() : Test::Base("Model::Compile::Legalize::Extrema::Selection") {}
        bool
        run() override {
            Gecode::Model absent_model;
            IntRef absent_value = absent_model.int_var(0, 1);
            BoolRef missing = absent_model.bool_var(0, 0);
            IntRef absent_result = absent_model.int_var(0, 1);
            min(absent_model, std::vector<Gecode::Model::OptionalIntExpr>{{absent_value, missing}}, absent_result);
            if (absent_model.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                return false;

            Gecode::Model boundaries;
            IntRef boundary_result = boundaries.int_var(0, 1);
            auto boundary_values = boundaries.int_vars(2, 0, 1);
            IntRef boundary_index = boundaries.int_var(0, 1);
            return rejects<Int::TooFewArguments>(boundaries,
                                                 [&] { min(boundaries, std::vector<IntRef>{}, boundary_result); }) &&
                   rejects<Int::OutOfLimits>(boundaries, [&] {
                       argval(boundaries, std::vector<IntRef>(boundary_values.begin(), boundary_values.end()),
                              Int::Limits::min, boundary_index, boundary_result);
                   });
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
                           [](ModelPassContext& context) { context.alias_int(ModelIntIndex(1), ModelIntIndex(3)); });
            return solves_at_every_level(m, options, opcode, a, y);
        }

        /// Check that the selector inside the array is rejected at posting.
        static bool
        rejects_selector_in_array(ModelExtremaOpcode opcode) {
            Gecode::Model m;
            auto x = m.int_vars(2, 0, 3);
            IntRef y = m.int_var(0, 3);
            return rejects<Int::ArgumentSame>(m, [&] { post(m, opcode, {x[0], y, x[1]}, y); });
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
                           [keep, other](ModelPassContext& context) {
                               context.alias_int(ModelIntIndex(keep), ModelIntIndex(other));
                           });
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
