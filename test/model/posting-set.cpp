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
 * Set posting tests.
 */

#include <gecode/kernel.hh>

#ifdef GECODE_HAS_SET_VARS

#include <gecode/model.hh>
#include <gecode/model/records/element.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <iomanip>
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
    using ModelSupport::order_levels;
    using ModelSupport::solution_count;

    /// Set bound growth checks its arithmetic directly at the uint32_t limit.
    class SetBoundGrowth : public Test::Base {
    public:
        SetBoundGrowth() : Test::Base("Model::Posting::Set::BoundGrowth") {}
        bool
        run() override {
            const std::size_t limit = std::numeric_limits<std::uint32_t>::max();
            const char* where = "Model::set_vars";
            if (ModelDetail::checked_set_bound_growth(0, 1, 1, 3, where) != 12 ||
                ModelDetail::checked_set_bound_growth(limit - 4, 1, 1, 1, where) != 4 ||
                ModelDetail::checked_set_bound_growth(0, limit / 2, 0, 1, where) != limit - 1 ||
                ModelDetail::checked_set_bound_growth(limit, 0, 0, 2, where) != 0)
                return false;
            const std::size_t rejected[][4] = {
                {0, limit / 2 + 1, 0, 1}, {0, 0, limit / 2 + 1, 1},
                {0, limit / 2, 1, 1},     {0, 1, 1, limit / 4 + 1},
                {4, 1, 1, limit / 4},     {0, 1, 0, std::numeric_limits<std::size_t>::max()},
                {limit, 0, 1, 1},         {std::numeric_limits<std::size_t>::max(), 1, 1, 1}};
            for (const auto& sizes : rejected) {
                try {
                    (void)ModelDetail::checked_set_bound_growth(sizes[0], sizes[1], sizes[2], sizes[3], where);
                    return false;
                } catch (const ModelLimitExceeded&) {
                    // Expected
                }
            }
            Gecode::Model model;
            const IntSet fixed({{1, 1}, {3, 3}});
            auto retained = model.set_vars(2, fixed, fixed, 2, 2);
            auto auxiliary = model.set_auxs(2, fixed, fixed, 2, 2);
            const auto variables = model.set_var_count();
            const auto operations = model.operation_count();
            for (bool is_retained : {false, true}) {
                if (!ModelSupport::rejects<Set::VariableEmptyDomain>(
                        model,
                        [&] {
                            if (is_retained)
                                (void)model.set_vars(0, IntSet(1, 2), IntSet(), 9, 1);
                            else
                                (void)model.set_auxs(0, IntSet(1, 2), IntSet(), 9, 1);
                        }) ||
                    !ModelSupport::rejects<ModelLimitExceeded>(model, [&] {
                        if (is_retained)
                            (void)model.set_vars(limit / 8, fixed, fixed, 2, 2);
                        else
                            (void)model.set_auxs(limit / 8, fixed, fixed, 2, 2);
                    }))
                    return false;
            }
            if (model.set_var_count() != variables || model.operation_count() != operations)
                return false;
            Gecode::Model copy = model;
            auto readable = copy.keep(auxiliary[1]);
            auto root = copy.compile(ModelCompileLevel::Direct).root();
            return root->status() == SS_SOLVED && root->var(retained[1]).glb_size() == 2 &&
                   root->var(readable).glb_size() == 2;
        }
    } set_bound_growth;

    class OrderSet : public Test::Base {
    public:
        OrderSet() : Base("Model::Posting::Set::Order") {}
        bool
        run() override {
            for (auto l : order_levels) {
                Gecode::Model m;
                auto a = m.set_var(IntSet(1, 1), IntSet(1, 1)), b = m.set_var(IntSet(1, 2), IntSet(1, 2));
                rel(m, {a}, SRT_LT, {b, b});
                rel(m, Gecode::Model::SetExprArgs(), SRT_LT, Gecode::Model::SetExprArgs{a});
                rel(m, std::vector<SetRef>{}, SRT_LQ, std::vector<SetRef>{});
                auto c = m.compile(l);
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } order_set;

    /// Set auxiliaries as operands of set postings and branchings
    class AuxiliarySetFamily : public Test::Base {
    public:
        AuxiliarySetFamily() : Test::Base("Model::Posting::Set::Aux") {}
        bool
        run() override {
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model model;
                SetRef retained = model.set_var(IntSet(1, 1), IntSet(1, 1), 1, 1);
                SetAux auxiliary = model.set_aux(IntSet(1, 1), IntSet(1, 1), 1, 1);
                IntAux member_value = model.int_aux(1, 1);
                BoolAux control = model.bool_aux(1, 1);
                SetRef promoted = model.keep(auxiliary);
                SetRef decision = model.set_var(IntSet::empty, IntSet(3, 3), 0, 1);
                rel(model, retained, SRT_EQ, auxiliary, eqv(control));
                rel(model, member_value, SRT_SUB, auxiliary, eqv(control));
                cardinality(model, auxiliary, member_value);
                gecode_link_set_to_booleans(model, auxiliary, std::vector<Gecode::Model::BoolExpr>{control}, 1);
                branch(model, std::vector<Gecode::Model::SetExpr>{decision, auxiliary}, SET_VAR_NONE(),
                       SET_VAL_MIN_INC());
                CompiledModel compiled = model.compile(level);
                if (compiled.root()->var(promoted).glb_size() != 1 || solution_count(compiled) != 2)
                    return false;
            }
            return true;
        }
    } auxiliary_set_family;

    /// Set variable domains and rejected postings leave the model unchanged
    class SetCoreVariables : public Test::Base {
    public:
        SetCoreVariables() : Test::Base("Model::Posting::Set::Core::Variables") {}
        bool
        run() override {
            {
                IntSet fragmented_glb({{1, 1}, {5, 5}, {9, 9}});
                IntSet fragmented_lub({{0, 2}, {4, 6}, {8, 10}});
                Gecode::Model valid;
                if (!valid.set_var(fragmented_glb, fragmented_lub).valid())
                    return false;
            }
            struct Domain {
                IntSet glb, lub;
                unsigned int min_card, max_card;
            };
            const unsigned int card = Set::Limits::card;
            const Domain empty[] = {{IntSet({{1, 1}, {4, 6}, {9, 9}}), IntSet({{0, 2}, {4, 4}, {6, 10}}), 0, card},
                                    {IntSet(1, 2), IntSet(2, 3), 0, card},
                                    {IntSet(), IntSet(1, 2), 3, 3},
                                    {IntSet(1, 1), IntSet(1, 2), 0, 0},
                                    {IntSet(), IntSet(1, 2), 2, 1}};
            const Domain outside[] = {{IntSet(Set::Limits::min - 1, Set::Limits::min - 1),
                                       IntSet(Set::Limits::min - 1, Set::Limits::min - 1), 0, card},
                                      {IntSet(Set::Limits::max + 1, Set::Limits::max + 1),
                                       IntSet(Set::Limits::max + 1, Set::Limits::max + 1), 0, card},
                                      {IntSet(), IntSet(1, 2), 0, card + 1U}};
            Gecode::Model m;
            SetRef a = m.set_var(IntSet(), IntSet(), 0, 0);
            SetRef extreme = m.set_var(IntSet(Set::Limits::min, Set::Limits::min),
                                       IntSet(Set::Limits::min, Set::Limits::max), 1, Set::Limits::card);
            if (!a.valid() || !extreme.valid())
                return false;
            for (const Domain& d : empty)
                if (!ModelSupport::rejects<Set::VariableEmptyDomain>(
                        m, [&] { (void)m.set_var(d.glb, d.lub, d.min_card, d.max_card); }))
                    return false;
            for (const Domain& d : outside)
                if (!ModelSupport::rejects<Exception>(m,
                                                      [&] { (void)m.set_var(d.glb, d.lub, d.min_card, d.max_card); }))
                    return false;
            if (!ModelSupport::rejects<ModelInvalidArgument>(m, [&] { rel(m, a, static_cast<SetRelType>(255), a); }) ||
                m.operation_count() != 0)
                return false;
            Gecode::Model zero;
            if (!ModelSupport::rejects<Set::OutOfLimits>(zero, [&] {
                    (void)zero.set_vars(0, IntSet(Set::Limits::min - 1, Set::Limits::min - 1), IntSet(), 9, 1);
                }))
                return false;
            return zero.set_var_count() == 0;
        }
    } set_core_variables;

    /// Set postings across copies, levels, rendering and cloning
    class SetCoreCompilation : public Test::Base {
    public:
        SetCoreCompilation() : Test::Base("Model::Posting::Set::Core::Compilation") {}
        bool
        run() override {
            {
                Gecode::Model source;
                SetRef ancestral = source.set_var(IntSet(1, 1), IntSet(1, 2), 1, 2);
                Gecode::Model copy(source), grandchild(copy);
                SetRef own = grandchild.set_var(IntSet(1, 2), IntSet(1, 2), 2, 2);
                rel(grandchild, ancestral, SRT_SUB, own);
                if (grandchild.compile().root()->status() == SS_FAILED)
                    return false;
                SetRef late = source.set_var(1, 2);
                if (!ModelSupport::rejects<ModelInvalidHandle>(copy, [&] { rel(copy, late, SRT_EQ, ancestral); }))
                    return false;
            }
            for (ModelCompileLevel level :
                 {ModelCompileLevel::Basic, ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                Gecode::Model m;
                SetRef set = m.set_var(IntSet(1, 1), IntSet(1, 2), 1, 2);
                IntRef live_int = m.int_var(1, 1);
                (void)m.int_auxs(2, 0, 1);
                BoolRef live_bool = m.bool_var(1, 1);
                (void)m.bool_vars(2);
                rel(m, live_int, SRT_SUB, set, eqv(live_bool));
                output(m, set);
                CompiledModel compiled = m.compile(level);
                std::unique_ptr<ModelSpace> root = compiled.root();
                SetVar runtime_set = root->var(set);
                if (root->status() == SS_FAILED || runtime_set.glb_size() != 1 || !root->var(live_bool).assigned())
                    return false;
            }
            for (ModelCompileLevel level : order_levels) {
                Gecode::Model m;
                SetRef a = m.set_var(IntSet(1, 1), IntSet(1, 3), 1, 2);
                SetRef b = m.set_var(IntSet(1, 2), IntSet(1, 3), 2, 2);
                IntRef x = m.int_var(2, 2), card = m.int_var(2, 2);
                BoolRef q = m.bool_var(1, 1);
                rel(m, a, SRT_SUB, b);
                rel(m, x, SRT_SUB, b, eqv(q));
                cardinality(m, b, card);
                rel(m, a, SRT_SUB, b);
                output(m, b);
                CompiledModel c = m.compile(level);
                // Advanced and Full merge the duplicate subset relation.
                if (level == ModelCompileLevel::Full && c.operation_count() != 3)
                    return false;
                std::unique_ptr<ModelSpace> root = c.root();
                if (root->status() == SS_FAILED)
                    return false;
                std::ostringstream out;
                c.render(out, *root);
                if (out.str().empty())
                    return false;
                std::unique_ptr<Space> clone(root->clone());
                if (clone->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } set_core_compilation;

    class NativeSetExpression : public Space {
        SetVar a, b, c;
        IntVar count;

    public:
        NativeSetExpression()
            : a(*this, IntSet(1, 2), IntSet(1, 2)), b(*this, IntSet(2, 3), IntSet(2, 3)),
              c(*this, IntSet(3, 3), IntSet(3, 3)), count(*this, 2, 2) {
            Gecode::rel(*this, Gecode::cardinality((Gecode::SetExpr(a) | b) - c) == count);
        }
        NativeSetExpression(NativeSetExpression& other) : Space(other) {
            a.update(*this, other.a);
            b.update(*this, other.b);
            c.update(*this, other.c);
            count.update(*this, other.count);
        }
        Space*
        copy() override {
            return new NativeSetExpression(*this);
        }
    };

    class SetExpressions : public Test::Base {
    public:
        SetExpressions() : Test::Base("Model::Posting::Set::Expressions") {}
        bool
        run() override {
            for (ModelCompileLevel level : order_levels) {
                NativeSetExpression native;
                Gecode::Model model;
                auto a = model.set_var(IntSet(1, 2), IntSet(1, 2));
                auto b = model.set_var(IntSet(2, 3), IntSet(2, 3));
                auto c = model.set_var(IntSet(3, 3), IntSet(3, 3));
                auto count = model.int_var(2, 2);
                const Gecode::Model::SetExpr shared = a | b;
                rel(model, cardinality(shared - c) == count);
                rel(model, min(shared) == 1);
                rel(model, max(shared) == 3);
                rel(model, singleton(count - 1) <= a);
                rel(model, singleton(2) <= b);
                // NOLINTNEXTLINE(bugprone-chained-comparison): set expressions chain relations on purpose
                rel(model, (a <= shared <=
                            inter(std::vector<Gecode::Model::SetExpr>{shared, Gecode::Model::SetExpr(IntSet(1, 3))})));
                rel(model, set_union(std::vector<Gecode::Model::SetExpr>{a, b}) == shared);
                rel(model, set_disjoint_union(std::vector<Gecode::Model::SetExpr>{a, c}) ==
                               Gecode::Model::SetExpr(IntSet(1, 3)));
                rel(model, inter(std::vector<Gecode::Model::SetExpr>{}) ==
                               Gecode::Model::SetExpr(IntSet(Set::Limits::min, Set::Limits::max)));
                rel(model, set_union(std::vector<Gecode::Model::SetExpr>{}) == Gecode::Model::SetExpr(IntSet::empty));
                rel(model,
                    set_disjoint_union(std::vector<Gecode::Model::SetExpr>{}) == Gecode::Model::SetExpr(IntSet::empty));
                auto result = expr(model, -Gecode::Model::SetExpr(IntSet(1, 1)) & Gecode::Model::SetExpr(IntSet(2, 2)));
                rel(model, result == Gecode::Model::SetExpr(IntSet(2, 2)));
                auto compiled = model.compile(level);
                auto root = compiled.root();
                if ((native.status() == SS_FAILED) != (root->status() == SS_FAILED) || root->status() == SS_FAILED ||
                    root->var(count).val() != 2)
                    return false;
                std::unique_ptr<Space> clone(root->clone());
                if (clone->status() == SS_FAILED)
                    return false;

                Gecode::Model overlap;
                auto same = overlap.set_var(IntSet(1, 1), IntSet(1, 1));
                rel(overlap, (Gecode::Model::SetExpr(same) + same) == Gecode::Model::SetExpr(IntSet(1, 1)));
                if (overlap.compile(level).root()->status() != SS_FAILED)
                    return false;

                Gecode::Model missing;
                auto fixed = missing.set_var(IntSet(2, 3), IntSet(2, 3));
                rel(missing, singleton(1) <= fixed);
                if (missing.compile(level).root()->status() != SS_FAILED)
                    return false;

                Gecode::Model aliased;
                auto twice = aliased.set_var(IntSet(1, 1), IntSet(1, 1));
                distinct(aliased, {twice, twice});
                if (aliased.compile(level).root()->status() != SS_FAILED)
                    return false;
            }
            return true;
        }
    } set_expressions;

    class NativeMixedSetRelations : public Space {
        SetVar set;
        IntVar integer;

    public:
        BoolVarArray results;
        NativeMixedSetRelations()
            : set(*this, IntSet(2, 3), IntSet(2, 3)), integer(*this, 2, 2), results(*this, 12, 0, 1) {
            const IntRelType relations[] = {IRT_EQ, IRT_NQ, IRT_LT, IRT_LQ, IRT_GR, IRT_GQ};
            for (int i = 0; i < 6; ++i) {
                Gecode::rel(*this, set, relations[i], integer, Reify(results[i], RM_EQV));
                Gecode::rel(*this, integer, relations[i], set, Reify(results[i + 6], RM_EQV));
            }
        }
        NativeMixedSetRelations(NativeMixedSetRelations& other) : Space(other) {
            set.update(*this, other.set);
            integer.update(*this, other.integer);
            results.update(*this, other.results);
        }
        Space*
        copy() override {
            return new NativeMixedSetRelations(*this);
        }
    };

    class SetBooleanExpressions : public Test::Base {
    public:
        SetBooleanExpressions() : Test::Base("Model::Posting::Set::BooleanExpressions") {}
        bool
        run() override {
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model model;
                auto set = model.set_var(IntSet(2, 3), IntSet(2, 3));
                auto integer = model.int_var(2, 2);
                auto true_control = model.bool_var(1, 1);
                auto false_control = model.bool_var(0, 0);
                auto controls = model.bool_vars(12);
                rel(model, set == integer, eqv(controls[0]));
                rel(model, set != integer, eqv(controls[1]));
                rel(model, set < integer, eqv(controls[2]));
                rel(model, set <= integer, eqv(controls[3]));
                rel(model, set > integer, eqv(controls[4]));
                rel(model, set >= integer, eqv(controls[5]));
                rel(model, integer == set, eqv(controls[6]));
                rel(model, integer != set, eqv(controls[7]));
                rel(model, integer < set, eqv(controls[8]));
                rel(model, integer <= set, eqv(controls[9]));
                rel(model, integer > set, eqv(controls[10]));
                rel(model, integer >= set, eqv(controls[11]));
                rel(model, dom(set, SRT_SUP, IntSet(2, 2)) && !(set <= Gecode::Model::SetExpr(IntSet(2, 2))));
                auto subset = model.set_var(IntSet(2, 2), IntSet(2, 2));
                rel(model, subset <= set);
                rel(model, subset <= set, eqv(true_control));
                rel(model, subset <= set, imp(false_control));
                rel(model, subset <= set, rimp(true_control));
                rel(model, subset || Gecode::Model::SetExpr(IntSet(4, 4)));
                auto root = model.compile(level).root();
                NativeMixedSetRelations native;
                if (root->status() == SS_FAILED || native.status() == SS_FAILED)
                    return false;
                for (int i = 0; i < 12; ++i)
                    if (root->var(controls[i]).val() != native.results[i].val())
                        return false;

                Gecode::Model empty;
                auto x = empty.int_var(2, 2);
                auto no = empty.bool_var(0, 0);
                rel(empty, Gecode::Model::SetExpr(IntSet::empty) == x, eqv(no));
                rel(empty, x <= Gecode::Model::SetExpr(IntSet::empty), eqv(no));
                if (empty.compile(level).root()->status() == SS_FAILED)
                    return false;

                Gecode::Model broken_chain;
                auto first = broken_chain.set_var(IntSet(2, 2), IntSet(2, 2));
                auto middle = broken_chain.set_var(IntSet(1, 1), IntSet(1, 1));
                auto last = broken_chain.set_var(IntSet(1, 2), IntSet(1, 2));
                // NOLINTNEXTLINE(bugprone-chained-comparison): set expressions chain relations on purpose
                rel(broken_chain, first <= middle <= last);
                if (broken_chain.compile(level).root()->status() != SS_FAILED)
                    return false;

                Gecode::Model reverse_implication;
                auto left = reverse_implication.set_var(IntSet(1, 1), IntSet(1, 1));
                auto right = reverse_implication.set_var(IntSet(1, 2), IntSet(1, 2));
                auto no_control = reverse_implication.bool_var(0, 0);
                rel(reverse_implication, left <= right, rimp(no_control));
                if (reverse_implication.compile(level).root()->status() != SS_FAILED)
                    return false;
            }

            Gecode::Model source;
            auto earlier = source.set_var(IntSet(1, 1), IntSet(1, 1));
            Gecode::Model copied(source);
            auto later = source.set_var(IntSet(2, 2), IntSet(2, 2));
            if (!ModelSupport::rejects<ModelInvalidHandle>(copied, [&] { rel(copied, earlier == later); }))
                return false;
            rel(copied, earlier == Gecode::Model::SetExpr(IntSet(1, 1)));
            return copied.compile().root()->status() != SS_FAILED;
        }
    } set_boolean_expressions;

    /// Set count over a copied model and at size
    class SetCardinality : public Test::Base {
    public:
        SetCardinality() : Test::Base("Model::Posting::Set::AlgebraCardinality::Cardinality") {}
        bool
        run() override {
            {
                Gecode::Model source;
                auto a = source.set_var(IntSet(1, 1), IntSet(1, 1));
                Gecode::Model copy(source);
                auto n = copy.int_var(1, 1);
                count(copy, {a}, a, IRT_EQ, n);
                if (copy.compile().root()->status() == SS_FAILED)
                    return false;
            }
            Gecode::Model m;
            auto a = m.set_vars(4096, IntSet(1, 1), IntSet(1, 1), 1, 1);
            std::vector<SetRef> x(a.begin(), a.end());
            auto n = m.int_var(4096, 4096);
            count(m, x, x[0], IRT_EQ, n);
            return m.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED;
        }
    } set_cardinality;

    /// member and precede over empty, misordered, optional, copied and large set arrays
    class SetArraysMemberPrecede : public Test::Base {
    public:
        SetArraysMemberPrecede() : Test::Base("Model::Posting::Set::Arrays::MemberPrecede") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto y = m.set_var(IntSet::empty, IntSet::empty);
                member(m, std::vector<SetRef>{}, y);
                if (m.compile().root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto before = m.set_var(IntSet(1, 1), IntSet(1, 1)), after = m.set_var(IntSet(2, 2), IntSet(2, 2));
                precede(m, {after, before}, 1, 2);
                if (m.compile().root()->status() != SS_FAILED)
                    return false;
            }
            {
                // A value beyond the limits rejects the whole chain.
                Gecode::Model m;
                auto a = m.set_var(IntSet::empty, IntSet(1, 2)), b = m.set_var(IntSet::empty, IntSet(1, 2));
                auto yes = m.bool_var(1, 1);
                const IntArgs chain({1, 2, Set::Limits::max + 1});
                if (!ModelSupport::rejects<Set::OutOfLimits>(m, [&] { precede(m, {a, b}, chain); }) ||
                    !ModelSupport::rejects<Set::OutOfLimits>(
                        m, [&] { precede(m, std::vector<Gecode::Model::OptionalSetExpr>{{a, yes}, {b, yes}}, chain); }))
                    return false;
            }
            {
                Gecode::Model source;
                auto a = source.set_var(IntSet(1, 1), IntSet(1, 1));
                Gecode::Model copy(source);
                member(copy, {a}, a);
                auto c = copy.compile();
                auto root = c.root();
                if (root->status() == SS_FAILED)
                    return false;
                std::unique_ptr<Space> clone(root->clone());
                if (clone->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto a = m.set_var(IntSet(1, 1), IntSet(1, 1)), b = m.set_var(IntSet(2, 2), IntSet(2, 2));
                auto no = m.bool_var(0, 0), yes = m.bool_var(1, 1);
                member(m, std::vector<Gecode::Model::OptionalSetExpr>{{a, no}, {b, yes}}, b);
                precede(m, std::vector<Gecode::Model::OptionalSetExpr>{{b, no}, {a, yes}, {b, yes}}, 1, 2);
                auto c = m.compile(ModelCompileLevel::Direct);
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            for (ModelCompileLevel level : order_levels) {
                Gecode::Model m;
                auto both = m.set_var(IntSet(1, 2), IntSet(1, 2)), neither = m.set_var(IntSet::empty, IntSet::empty),
                     only1 = m.set_var(IntSet(1, 1), IntSet(1, 1)), only2 = m.set_var(IntSet(2, 2), IntSet(2, 2));
                auto yes = m.bool_var(1, 1), no = m.bool_var(0, 0);
                precede(m,
                        std::vector<Gecode::Model::OptionalSetExpr>{
                            {both, yes}, {neither, yes}, {only2, no}, {only1, yes}, {only2, yes}},
                        1, 2);
                precede(m, std::vector<Gecode::Model::OptionalSetExpr>{{both, yes}, {neither, yes}}, 1, 2);
                precede(m, std::vector<Gecode::Model::OptionalSetExpr>{{only2, no}}, 1, 2);
                precede(m, std::vector<Gecode::Model::OptionalSetExpr>{{both, yes}}, 1, 1);
                if (m.compile(level).root()->status() == SS_FAILED)
                    return false;
            }
            Gecode::Model m;
            auto x = m.set_vars(4096, IntSet(1, 1), IntSet(1, 1), 1, 1);
            std::vector<SetRef> a(x.begin(), x.end());
            member(m, a, a[0]);
            return m.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED;
        }
    } set_arrays_member_precede;

    /// Set array operations over empty operands, with search, rejection and cse
    class SetArraysElement : public Test::Base {
    public:
        SetArraysElement() : Test::Base("Model::Posting::Set::Arrays::Element") {}
        bool
        run() override {
            for (ModelCompileLevel level : order_levels) {
                Gecode::Model m;
                auto a = m.set_var(IntSet(1, 1), IntSet(1, 6), 2, 2), b = m.set_var(IntSet(3, 3), IntSet(1, 6), 2, 2),
                     c = m.set_var(IntSet(5, 5), IntSet(1, 6), 2, 2);
                rel(m, SOT_DISJOINT_UNION, {a, b, c}, m.set_aux(IntSet(1, 6), IntSet(1, 6)));
                branch(m, std::vector<SetRef>{a, b, c}, SET_VAR_DEGREE_SIZE_MAX(), SET_VAL_MIN_INC());
                auto compiled = m.compile(level);
                if (compiled.root()->status() != SS_BRANCH)
                    return false;
                DFS<ModelSpace> search(compiled.root().get());
                std::unique_ptr<ModelSpace> solution(search.next());
                if (!solution || solution->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto z = m.set_var(IntSet::empty, IntSet::empty);
                rel(m, SOT_UNION, Gecode::Model::SetExprArgs(), z);
                rel(m, SOT_DISJOINT_UNION, Gecode::Model::SetExprArgs(), m.set_aux(IntSet::empty, IntSet::empty));
                if (m.operation_count() == 0 || m.compile().root()->status() == SS_FAILED)
                    return false;
                Gecode::Model impossible;
                auto q = impossible.set_var(IntSet::empty, IntSet::empty);
                rel(impossible, SOT_INTERSECTION, Gecode::Model::SetExprArgs(), q);
                member(impossible, std::vector<Gecode::Model::OptionalSetExpr>{}, q);
                if (impossible.compile().root()->status() != SS_FAILED)
                    return false;
                Gecode::Model bad;
                if (!ModelSupport::rejects<Set::TooFewArguments>(bad, [&] { sequence(bad, {}); }))
                    return false;
            }
            {
                Gecode::Model m;
                auto a = m.set_var(1, 2), s = m.set_var(0, 0), z = m.set_var(1, 2);
                if (!ModelSupport::rejects<ModelInvalidArgument>(
                        m, [&] { element(m, SOT_MINUS, {a}, s, z, IntSet(1, 2)); }) ||
                    !ModelSupport::rejects<ModelInvalidArgument>(m, [&] { rel(m, SOT_MINUS, {a}, z); }))
                    return false;
            }
            Gecode::Model m;
            auto a = m.set_var(IntSet(1, 1), IntSet(1, 1)), s = m.set_var(IntSet(0, 0), IntSet(0, 0)),
                 z = m.set_var(IntSet(1, 1), IntSet(1, 1));
            for (int repeat = 0; repeat < 2; repeat++) {
                element(m, SOT_UNION, {a}, s, z, IntSet(1, 3));
                element(m, SOT_INTERSECTION, IntSetArgs{IntSet(1, 1)}, s, z, IntSet(1, 3));
            }
            return m.compile(ModelCompileLevel::Advanced).operation_count() == 2;
        }
    } set_arrays_element;

    /// Set element over {1}, {2}, {1} with a result containing 1, for
    /// selector offsets around one
    class SetArraysElementOffsets : public Test::Base {
    public:
        SetArraysElementOffsets() : Test::Base("Model::Posting::Set::Arrays::ElementOffsets") {}
        /**
         * Test whether the element with \a offset over constant sets, or set
         * variables unless \a literal, keeps its two solutions at \a level.
         * A positive offset also removes the selector value of {2}.
         */
        static bool
        selects(ModelCompileLevel level, int offset, bool literal) {
            const IntSet entries[] = {IntSet(1, 1), IntSet(2, 2), IntSet(1, 1)};
            Gecode::Model m;
            auto i = m.int_var(offset - 1, offset + 3);
            auto z = m.set_var(IntSet(1, 1), IntSet(1, 2));
            if (literal) {
                element(m, std::vector<IntSet>(entries, entries + 3), i, offset, z);
            } else {
                std::vector<SetRef> x;
                for (const IntSet& entry : entries)
                    x.push_back(m.set_var(entry, entry));
                element(m, x, i, offset, z);
            }
            branch(m, std::vector<IntRef>{i}, INT_VAR_NONE(), INT_VAL_MIN());
            branch(m, std::vector<SetRef>{z}, SET_VAR_NONE(), SET_VAL_MIN_INC());
            const CompiledModel compiled = m.compile(level);
            const std::unique_ptr<ModelSpace> root = compiled.root();
            if (!check(root->status() != SS_FAILED, "set element offset status"))
                return false;
            if (!check((offset <= 0) || !root->var(i).in(offset + 1), "set element selector hole"))
                return false;
            return check(solution_count(compiled) == 2, "set element offset solutions");
        }
        bool
        run() override {
            for (ModelCompileLevel level : order_levels)
                for (int offset : {-1, 0, 1, 2})
                    for (bool literal : {false, true})
                        if (!selects(level, offset, literal))
                            return false;
            return true;
        }
    } set_arrays_element_offsets;

    /// Native integer, Boolean and set variables for comparing solution counts
    class NativeSetSpace : public Space {
    public:
        IntVarArray x;
        BoolVarArray b;
        SetVarArray s;
        NativeSetSpace(int ints, int bools, int sets, const IntSet& lub)
            : x(*this, ints, 0, 3), b(*this, bools, 0, 1), s(*this, sets, IntSet::empty, lub) {}
        NativeSetSpace(NativeSetSpace& other) : Space(other) {
            x.update(*this, other.x);
            b.update(*this, other.b);
            s.update(*this, other.s);
        }
        Space*
        copy() override {
            return new NativeSetSpace(*this);
        }
    };

    /// Return the number of solutions of \a root over all its variables
    unsigned int
    native_solution_count(std::unique_ptr<NativeSetSpace> root) {
        branch(*root, root->x, INT_VAR_NONE(), INT_VAL_MIN());
        branch(*root, root->b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        branch(*root, root->s, SET_VAR_NONE(), SET_VAL_MIN_INC());
        DFS<NativeSetSpace> search(root.get());
        unsigned int count = 0;
        while (std::unique_ptr<NativeSetSpace> solution{search.next()})
            ++count;
        return count;
    }

    /// Model variables matching a NativeSetSpace, branched in the same order
    struct ModelSetVariables {
        std::vector<IntRef> x;
        std::vector<BoolRef> b;
        std::vector<SetRef> s;
        ModelSetVariables(Gecode::Model& m, int ints, int bools, int sets, const IntSet& lub) {
            for (int i = 0; i < ints; i++)
                x.push_back(m.int_var(0, 3));
            for (int i = 0; i < bools; i++)
                b.push_back(m.bool_var());
            for (int i = 0; i < sets; i++)
                s.push_back(m.set_var(IntSet::empty, lub));
        }
        void
        branch_all(Gecode::Model& m) const {
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
            branch(m, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            branch(m, s, SET_VAR_NONE(), SET_VAL_MIN_INC());
        }
    };

    /// Integer-set relations and set operations with constant, compound and
    /// foreign operands.
    class NativeShapes : public Test::Base {
    public:
        NativeShapes() : Test::Base("Model::Posting::Set::NativeShapes") {}
        bool
        run() override {
            const IntSet lub(0, 2);
            {
                Gecode::Model m;
                ModelSetVariables v(m, 1, 0, 1, IntSet(0, 4));
                rel(m, 3, SRT_SUB, v.s[0]);
                rel(m, v.x[0] + 1, SRT_EQ, v.s[0]);
                v.branch_all(m);
                if (!check(solution_count(m.compile()) == 1, "rel(Model,int,set) with constant and compound"))
                    return false;
            }
            {
                Gecode::Model m;
                Gecode::Model foreign;
                const SetRef unrelated = foreign.set_var(IntSet::empty, lub);
                if (!ModelSupport::rejects<ModelInvalidHandle>(m, [&] { rel(m, 1, SRT_SUB, unrelated); }) ||
                    !check(m.operation_count() == 0 && m.int_var_count() == 0,
                           "a rejected rel(Model,int,set) materializes nothing"))
                    return false;
            }
            {
                Gecode::Model m;
                ModelSetVariables v(m, 1, 0, 1, lub);
                if (!ModelSupport::rejects<Set::UnknownRelation>(
                        m, [&] { rel(m, v.x[0], static_cast<SetRelType>(std::to_underlying(SRT_GR) + 1), v.s[0]); }))
                    return false;
            }
            Gecode::Model m;
            ModelSetVariables v(m, 0, 0, 3, lub);
            rel(m, SOT_UNION, {v.s[0]}, v.s[1] | v.s[2]);
            v.branch_all(m);
            auto native = std::make_unique<NativeSetSpace>(0, 0, 3, lub);
            rel(*native, native->s[1], SOT_UNION, native->s[2], SRT_EQ, native->s[0]);
            return check(solution_count(m.compile()) == native_solution_count(std::move(native)),
                         "rel(Model,set operation) with a compound result");
        }
    } native_shapes;

    /// Native integer and set variables for the channel strength test
    class NativeChannelSpace : public Space {
    public:
        IntVarArray x;
        SetVarArray s, t;
        NativeChannelSpace()
            : x(*this, 3, 0, 2), s(*this, 3, IntSet::empty, IntSet(0, 2)), t(*this, 3, IntSet::empty, IntSet(0, 2)) {}
        NativeChannelSpace(NativeChannelSpace& other) : Space(other) {
            x.update(*this, other.x);
            s.update(*this, other.s);
            t.update(*this, other.t);
        }
        Space*
        copy() override {
            return new NativeChannelSpace(*this);
        }
    };

    /// Whether \a x and \a y have the same bounds
    bool
    same_domain(const SetVar& x, const SetVar& y) {
        return x.glb_size() == y.glb_size() && x.lub_size() == y.lub_size() &&
               (x.glb_size() == 0 || (x.glb_min() == y.glb_min() && x.glb_max() == y.glb_max())) &&
               (x.lub_size() == 0 || (x.lub_min() == y.lub_min() && x.lub_max() == y.lub_max()));
    }

    /// The zero-offset channels prune the root like the native channels.
    class SetChannelStrength : public Test::Base {
    public:
        SetChannelStrength() : Test::Base("Model::Posting::Set::ChannelStrength") {}
        bool
        run() override {
            NativeChannelSpace native;
            rel(native, native.x[0], IRT_NQ, 1);
            rel(native, native.x[2], IRT_EQ, 1);
            dom(native, native.s[1], SRT_SUP, IntSet(1, 1));
            dom(native, native.t[0], SRT_SUP, IntSet(2, 2));
            dom(native, native.s[2], SRT_SUB, IntSet(0, 1));
            channel(native, native.x, native.s);
            channel(native, native.s, native.t);
            if (native.status() == SS_FAILED)
                return false;
            for (ModelCompileLevel level : order_levels) {
                Gecode::Model m;
                auto x = m.int_vars(3, 0, 2);
                auto s = m.set_vars(3, IntSet::empty, IntSet(0, 2));
                auto t = m.set_vars(3, IntSet::empty, IntSet(0, 2));
                rel(m, x[0] != 1);
                rel(m, x[2] == 1);
                rel(m, dom(s[1], SRT_SUP, IntSet(1, 1)) && dom(t[0], SRT_SUP, IntSet(2, 2)) &&
                           dom(s[2], SRT_SUB, IntSet(0, 1)));
                channel(m, {x[0], x[1], x[2]}, {s[0], s[1], s[2]});
                channel(m, {s[0], s[1], s[2]}, {t[0], t[1], t[2]});
                auto root = m.compile(level).root();
                if (root->status() == SS_FAILED)
                    return false;
                for (int i = 0; i < 3; i++)
                    if (root->var(x[i]).size() != native.x[i].size() || root->var(x[i]).min() != native.x[i].min() ||
                        root->var(x[i]).max() != native.x[i].max() || !same_domain(root->var(s[i]), native.s[i]) ||
                        !same_domain(root->var(t[i]), native.t[i]))
                        return check(false, "set channel root domains");
            }
            return true;
        }
    } set_channel_strength;

    class SetChannels : public Test::Base {
    public:
        SetChannels() : Test::Base("Model::Posting::Set::Channels") {}
        bool
        run() override {
            {
                Gecode::Model m;
                gecode_int_set_channel(m, {}, 0, {}, 0);
                if (m.compile().root()->status() == SS_FAILED)
                    return false;
                Gecode::Model bad;
                auto x = bad.int_var(0, 0);
                gecode_int_set_channel(bad, {x}, 0, {}, 0);
                if (bad.compile().root()->status() != SS_FAILED)
                    return false;
                Gecode::Model emptyx;
                auto y = emptyx.set_var(IntSet::empty, IntSet::empty);
                gecode_int_set_channel(emptyx, {}, 0, {y}, 0);
                if (emptyx.compile().root()->status() == SS_FAILED)
                    return false;
                Gecode::Model roots_empty;
                auto r = roots_empty.int_var(0, 1);
                roots(roots_empty, {r}, roots_empty.set_var(IntSet::empty, IntSet(0, 0)),
                      roots_empty.set_var(IntSet::empty, IntSet::empty));
                if (roots_empty.compile().root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto empty = m.set_var(IntSet::empty, IntSet::empty);
                if (!ModelSupport::rejects<ModelInvalidArgument>(m, [&] { channel_sorted(m, {}, empty); }))
                    return false;
            }
            {
                Gecode::Model source;
                auto x = source.int_var(3, 3);
                auto s = source.set_var(IntSet(3, 3), IntSet(3, 3));
                Gecode::Model copy(source);
                channel_sorted(copy, {x}, s);
                channel_sorted(copy, {x}, s);
                auto c = copy.compile(ModelCompileLevel::Advanced);
                auto root = c.root();
                if (c.operation_count() != 1 || root->status() == SS_FAILED)
                    return false;
                std::unique_ptr<Space> clone(root->clone());
                if (clone->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } set_channels;

    class SetPredicates : public Test::Base {
    public:
        SetPredicates() : Test::Base("Model::Posting::Set::Predicates") {}
        bool
        run() override {
            for (auto level : order_levels) {
                for (bool nonempty : {false, true}) {
                    // The union of no sets is empty.
                    Gecode::Model m;
                    const IntSet glb = nonempty ? IntSet(1, 1) : IntSet::empty;
                    auto u = m.set_var(glb, IntSet(1, 2));
                    sequence(m, {}, u);
                    if (!check((m.compile(level).root()->status() == SS_FAILED) == nonempty, "empty sequence union"))
                        return false;
                }
                {
                    // The intersection of no sets is the whole universe.
                    Gecode::Model m;
                    const IntSet universe(Set::Limits::min, Set::Limits::max);
                    auto q = m.set_var(IntSet::empty, universe);
                    rel(m, SOT_INTERSECTION, Gecode::Model::SetExprArgs(), q);
                    if (!check(m.compile(level).root()->status() != SS_FAILED, "empty intersection"))
                        return false;
                }
            }
            {
                Gecode::Model m;
                auto x = m.set_var(IntSet::empty, IntSet(1, 2));
                if (!ModelSupport::rejects<Set::OutOfLimits>(m, [&] { atmost_one(m, {x}, Set::Limits::card + 1); }))
                    return false;
            }
            {
                // Repeated records share one operation.
                Gecode::Model m;
                auto b = m.bool_var(0, 1);
                auto s = m.set_var(IntSet::empty, IntSet(1, 3));
                auto t = m.set_var(IntSet::empty, IntSet(1, 3));
                auto z = m.set_var(IntSet::empty, IntSet(1, 3));
                auto x = m.int_var(0, 4);
                for (int repeat = 0; repeat < 2; repeat++) {
                    atmost_one(m, {s, t}, 2);
                    convex(m, s, t);
                    min(m, s, x, eqv(b));
                    ite(m, b, s, t, z);
                }
                auto c = m.compile(ModelCompileLevel::Advanced);
                if (!check(c.operation_count() == 4, "set predicate CSE"))
                    return false;
                auto root = c.root();
                if (root->status() == SS_FAILED)
                    return false;
                std::unique_ptr<Space> clone(root->clone());
                if (clone->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } set_predicates;

}} // namespace Test::Model

#endif

// STATISTICS: test-model
