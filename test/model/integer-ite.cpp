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
#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/passes.hh>

#include "test/test.hh"

#include <memory>
#include <utility>
#include <vector>

namespace Test::Model {

    using namespace Gecode;

    namespace {
        ModelCompileOptions
        pipeline(ModelCompileLevel level, int mode) {
            ModelCompileOptions options;
            options.level = level;
            if (mode == 1)
                model_add_pass(options, "test/observe-integer-ite", ModelPassPlacement::before("normalization"),
                               [](ModelPassContext& context) {
                                   (void)context.int_domains();
                                   (void)context.bool_domains();
                               });
            else if (mode == 2)
                model_replace_pass(options, "lowering-preparation",
                                   [](ModelPassContext& context) { context.run_builtin(); });
            return options;
        }

        std::pair<unsigned int, unsigned int>
        actors(const Space& space) {
            unsigned int propagators = 0, branchers = 0;
            for (Propagators p(space, PropagatorGroup::all); p(); ++p)
                ++propagators;
            for (Branchers b(space, BrancherGroup::all); b(); ++b)
                ++branchers;
            return {propagators, branchers};
        }

        std::vector<int>
        domain(IntVar variable) {
            std::vector<int> values;
            for (IntVarValues i(variable); i(); ++i)
                values.push_back(i.val());
            return values;
        }

        class NativeIte : public Space {
        public:
            IntVar yes, no, result;
            BoolVar condition;
            NativeIte(IntPropLevel level)
                : yes(*this, 0, 2), no(*this, 3, 4), result(*this, Int::Limits::min, Int::Limits::max),
                  condition(*this, 0, 1) {
                ite(*this, condition, yes, no, result, level);
                IntVar constrained(*this, Int::Limits::min, Int::Limits::max);
                ite(*this, condition, yes, no, constrained, level);
                rel(*this, constrained, IRT_LQ, 3);
                branch(*this, condition, BOOL_VAL_MIN());
                branch(*this, IntVarArgs({yes, no}), INT_VAR_NONE(), INT_VAL_MIN());
            }
            NativeIte(NativeIte& source) : Space(source) {
                yes.update(*this, source.yes);
                no.update(*this, source.no);
                result.update(*this, source.result);
                condition.update(*this, source.condition);
            }
            Space*
            copy() override {
                return new NativeIte(*this);
            }
        };

        std::vector<std::vector<int>>
        solutions(ModelSpace* root, IntRef yes, IntRef no, IntRef result, BoolRef condition) {
            DFS<ModelSpace> search(root);
            std::vector<std::vector<int>> tuples;
            while (std::unique_ptr<ModelSpace> solution{search.next()})
                tuples.push_back({solution->var(condition).val(), solution->var(yes).val(), solution->var(no).val(),
                                  solution->var(result).val()});
            std::ranges::sort(tuples);
            return tuples;
        }

        std::vector<std::vector<int>>
        solutions(const CompiledModel& compiled, IntRef yes, IntRef no, IntRef result, BoolRef condition) {
            auto root = compiled.root();
            return solutions(root.get(), yes, no, result, condition);
        }
    } // namespace

    class IntegerItePipelines : public Test::Base {
    public:
        IntegerItePipelines() : Test::Base("Model::Posting::Arithmetic::IfThenElse::Pipelines") {}
        bool
        run() override {
            try {
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic})
                    for (int mode : {1, 2, 0}) {
                        auto options = pipeline(level, mode);
                        Gecode::Model witness;
                        const auto x = witness.int_var(0, 0);
                        const Gecode::Model::BoolExpr p = x == 0;
                        rel(witness, p);
                        maximize(witness, ite(p, 0, 1));
                        const auto compiled = witness.compile(options);
                        auto root = compiled.root();
                        BAB<ModelSpace> search(root.get());
                        std::unique_ptr<ModelSpace> best(search.next());
                        std::unique_ptr<ModelSpace> extra(search.next());
                        if (!best || best->objective_value() != 0 || extra)
                            return false;

                        for (int truth = 0; truth < 2; truth++) {
                            Gecode::Model live;
                            (void)live.int_aux(0, 7);
                            (void)live.bool_aux();
                            const auto left = live.int_aux(2, 2), right = live.int_aux(5, 5);
                            const auto control = live.bool_aux(truth, truth);
                            const auto kept = live.keep(expr(live, ite(control, left, right)));
                            const auto artifact = live.compile(options);
                            auto current = artifact.root();
                            if (current->status() != SS_SOLVED || current->var(kept).val() != (truth ? 2 : 5))
                                return false;
                        }

                        Gecode::Model source;
                        (void)source.int_aux(0, 7);
                        (void)source.bool_aux();
                        const auto yes = source.int_aux(0, 2), no = source.int_aux(3, 4);
                        const auto yes_alias = source.int_var(0, 2);
                        const auto no_alias = source.int_var(3, 4);
                        rel(source, yes == yes_alias);
                        rel(source, no == no_alias);
                        const auto condition = source.keep(source.bool_aux());
                        const auto result = source.keep(expr(source, ite(condition, yes, no)));
                        rel(source, ite(condition, yes, no) <= 3);
                        branch(source, {condition}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                        branch(source, {yes_alias, no_alias}, INT_VAR_NONE(), INT_VAL_MIN());
                        const auto expected = solutions(source.compile(ModelCompileLevel::Direct), yes_alias, no_alias,
                                                        result, condition);
                        if (expected.size() != 9)
                            return false;
                        Gecode::Model copied = source;
                        auto alias_options = options;
                        if (mode)
                            model_add_pass(alias_options, "test/remap-integer-ite",
                                           ModelPassPlacement::before("normalization"), [](ModelPassContext& context) {
                                               context.alias_int(3, 1);
                                               context.alias_int(4, 2);
                                               context.remove_int_aux(0);
                                               context.remove_bool_aux(0);
                                           });
                        for (const auto* model : {&source, &copied}) {
                            const auto artifact = model->compile(alias_options);
                            auto current = artifact.root();
                            if (current->status() != SS_BRANCH)
                                return false;
                            std::unique_ptr<ModelSpace> clone(current->clone());
                            if (domain(current->var(result)) != domain(clone->var(result)) ||
                                solutions(clone.get(), yes_alias, no_alias, result, condition) != expected ||
                                solutions(artifact, yes_alias, no_alias, result, condition) != expected)
                                return false;
                        }
                    }
            } catch (const std::exception& error) {
                olog << error.what() << '\n';
                return false;
            }
            return true;
        }
    } integer_ite_pipelines;

    class IntegerIteNativeParity : public Test::Base {
    public:
        IntegerIteNativeParity() : Test::Base("Model::Posting::Arithmetic::IfThenElse::NativeParity") {}
        bool
        run() override {
            Gecode::Model plain;
            const auto unused = plain.int_var(0, 2);
            (void)ite(Gecode::Model::BoolExpr(unused == 0), unused, 0);
            if (plain.operation_count() != 0)
                return false;
            for (auto propagation : {IPL_BND, IPL_DOM}) {
                NativeIte native(propagation);
                if (native.status() != SS_BRANCH)
                    return false;
                DFS<NativeIte> search(&native);
                std::vector<std::vector<int>> expected;
                while (std::unique_ptr<NativeIte> solution{search.next()})
                    expected.push_back(
                        {solution->condition.val(), solution->yes.val(), solution->no.val(), solution->result.val()});
                std::ranges::sort(expected);
                Gecode::Model model;
                const auto yes = model.int_var(0, 2), no = model.int_var(3, 4);
                const auto condition = model.bool_var();
                auto levels = ModelExprPropLevels::def;
                levels.ite = propagation;
                const auto result = model.keep(expr(model, ite(condition, yes, no), levels));
                rel(model, ite(condition, yes, no) <= 3, levels);
                branch(model, {condition}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                branch(model, {yes, no}, INT_VAR_NONE(), INT_VAL_MIN());
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                    const auto compiled = model.compile(level);
                    auto root = compiled.root();
                    if (root->status() != SS_BRANCH || domain(root->var(yes)) != domain(native.yes) ||
                        domain(root->var(no)) != domain(native.no) ||
                        domain(root->var(result)) != domain(native.result) ||
                        root->var(condition).min() != native.condition.min() ||
                        root->var(condition).max() != native.condition.max() ||
                        solutions(compiled, yes, no, result, condition) != expected)
                        return false;
                    if (level == ModelCompileLevel::Direct && actors(*root) != actors(native))
                        return false;
                    olog << "ite IPL=" << std::to_underlying(propagation) << " level=" << static_cast<int>(level)
                         << " solutions=" << expected.size() << " actors=" << actors(*root).first << ','
                         << actors(*root).second << '\n';
                }
            }
            return true;
        }
    } integer_ite_native_parity;

} // namespace Test::Model

// STATISTICS: test-model
