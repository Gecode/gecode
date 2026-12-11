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
 * Linked user pass tests: selection, ordering, readiness, delegation and
 * failure of passes that the tests link next to the built-in passes.
 */

#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/records/automaton.hh>
#include <gecode/model/records/element.hh>
#include <gecode/model/records/table.hh>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/records/flow.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/passes.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <cstdint>
#include <functional>
#include <memory>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::Inspector;

    /// Return whether \a call throws \a Exception.
    template <class Exception>
    bool
    throws(const std::function<void()>& call) {
        try {
            call();
        } catch (const Exception&) {
            return true;
        }
        return false;
    }

    ModelRewritePass
    even_equality_pass() {
        return [](ModelPassContext& context) {
            const auto count = ModelSupport::int_linears(context).size();
            for (std::size_t i = 0; i < count; ++i) {
                const auto row = ModelSupport::int_linears(context)[i];
                const auto token = row.operation;
                const auto relation = row.relation;
                const auto right = row.right;
                const auto level = row.ipl;
                std::vector<ModelIntTerm> terms;
                for (const auto& term : row.terms)
                    terms.push_back(term);
                if (relation != IRT_EQ)
                    continue;
                if (terms.empty() && right == 0) {
                    context.erase(token);
                } else if (terms.size() == 1 && terms[0].coefficient() == 2 && right % 2 == 0) {
                    const auto x = context.int_expr(terms[0].variable());
                    context.replace(token, [=](Gecode::Model& builder) { rel(builder, x == right / 2, level); });
                }
            }
        };
    }

    class UserPassRewrite : public Test::Base {
    public:
        UserPassRewrite() : Test::Base("Model::Pass::ExactRewrite") {}
        bool
        run() override {
            Gecode::Model model;
            const auto variables = model.int_vars(2, 0, 4);
            rel(model, 2 * variables[0] == 4, IPL_DOM);
            linear(model, IntArgs(), std::vector<IntRef>(), IRT_EQ, 0);
            branch(model, variables, INT_VAR_NONE(), INT_VAL_MIN());
            for (bool replace : {false, true}) {
                ModelCompileOptions options;
                if (replace) {
                    options.enable_passes = {"cse"};
                    model_replace_pass(options, "cse", even_equality_pass());
                } else {
                    model_add_pass(options, "test/even-equality", ModelPassPlacement::before("aliasing"),
                                   even_equality_pass());
                }
                const auto artifact = model.compile(options);
                if (!check(artifact.pass_names() == model_compile_pipeline(options),
                           "the artifact reports the effective pipeline") ||
                    !check(artifact.operation_count() == 2, "the rewrite keeps two operations") ||
                    !check(std::ranges::count(ModelSupport::linear_levels(model, options), IPL_DOM) > 0,
                           "the rewritten linear keeps its propagation level"))
                    return false;
                auto root = artifact.root();
                DFS<ModelSpace> search(root.get());
                int solutions = 0;
                while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                    if (solution->var(variables[0]).val() != 2 || solution->var(variables[1]).val() != solutions)
                        return false;
                    ++solutions;
                }
                if (solutions != 5)
                    return false;
            }
            return model.operation_count() == 3;
        }
    } user_pass_rewrite;

    class UserPassOrder : public Test::Base {
    public:
        UserPassOrder() : Test::Base("Model::Pass::SelectionOrder") {}
        bool
        run() override {
            ModelCompileOptions options;
            std::vector<std::string> events;
            const std::size_t added_passes = 80;
            for (std::size_t i = 0; i < added_passes; ++i) {
                const auto key = "test/" + std::to_string(i);
                model_add_pass(options, key,
                               i % 2 ? ModelPassPlacement::after("cse") : ModelPassPlacement::before("cse"),
                               [&, key](ModelPassContext&) { events.push_back(key); });
            }
            auto independent = options;
            model_replace_pass(options, "test/2", [&](ModelPassContext&) { events.emplace_back("test/2"); });
            options.disable_passes = {"test/4"};
            const auto pipeline = model_compile_pipeline(options);
            auto selected = pipeline;
            selected.erase(
                std::ranges::remove_if(selected, [](const auto& key) { return key.compare(0, 5, "test/") != 0; })
                    .begin(),
                selected.end());
            auto artifact = Gecode::Model().compile(options);
            if (!check(selected.size() == added_passes - 1,
                       "the pipeline selects every added pass except the disabled one") ||
                !check(events == selected, "added passes run in pipeline order") ||
                !check(artifact.pass_names() == pipeline, "the artifact reports the effective pipeline") ||
                !check(model_compile_pipeline(independent).size() == pipeline.size() + 1,
                       "disabling a pass removes exactly that pass"))
                return false;
            const auto registered = model_compile_pipeline(options);
            const auto none = [](ModelPassContext&) {};
            const std::vector<std::pair<const char*, std::function<void()>>> registrations{
                {"a duplicate key is rejected",
                 [&] { model_add_pass(options, "test/2", ModelPassPlacement::before("cse"), none); }},
                {"replacing an unknown pass is rejected", [&] { model_replace_pass(options, "missing", none); }},
                {"replacing a user pass twice is rejected", [&] { model_replace_pass(options, "test/2", none); }},
                {"an empty key is rejected",
                 [&] { model_add_pass(options, "", ModelPassPlacement::before("cse"), none); }},
                {"a built-in key is rejected",
                 [&] { model_add_pass(options, "cse", ModelPassPlacement::before("cse"), none); }},
                {"a user anchor is rejected",
                 [&] { model_add_pass(options, "bad", ModelPassPlacement::before("test/0"), none); }},
                {"an anchor after lowering is rejected",
                 [&] { model_add_pass(options, "bad", ModelPassPlacement::after("lowering-preparation"), none); }},
                {"an empty callback is rejected",
                 [&] { model_add_pass(options, "bad", ModelPassPlacement::before("cse"), {}); }},
                {"an empty replacement is rejected", [&] { model_replace_pass(options, "aliasing", {}); }}};
            for (const auto& [label, registration] : registrations)
                if (!check(throws<ModelInvalidArgument>(registration), label))
                    return false;
            events.clear();
            (void)Gecode::Model().compile(options);
            if (!check(model_compile_pipeline(options) == registered,
                       "rejected registrations leave the pipeline unchanged") ||
                !check(events == selected, "rejected registrations leave the added passes unchanged"))
                return false;
            events.clear();
            const std::vector<std::pair<const char*, std::function<void(ModelCompileOptions&)>>> selections{
                {"enabling an unknown pass is rejected",
                 [](ModelCompileOptions& bad) { bad.enable_passes = {"missing"}; }},
                {"enabling and disabling a pass is rejected",
                 [](ModelCompileOptions& bad) {
                     bad.enable_passes = {"test/4"};
                     bad.disable_passes = {"test/4"};
                 }},
                {"disabling a mandatory pass is rejected",
                 [](ModelCompileOptions& bad) { bad.disable_passes = {"lowering-preparation"}; }}};
            for (const auto& [label, select] : selections) {
                auto bad = options;
                select(bad);
                if (!check(throws<ModelInvalidArgument>([&] { (void)Gecode::Model().compile(bad); }), label))
                    return false;
            }
            return check(events.empty(), "rejected selections run no pass");
        }
    } user_pass_order;

    class UserPassExplicitEnds : public Test::Base {
    public:
        UserPassExplicitEnds() : Test::Base("Model::Pass::ExplicitEndReadiness") {}
        bool
        run() override {
            // Explicit ends are not start+duration, so the readiness checks of a
            // user pass must not add the extreme start to a negative duration.
            for (int pass = 0; pass < 2; pass++) {
                Gecode::Model model;
                const IntRef start = model.int_var(Int::Limits::min, Int::Limits::min);
                const IntRef duration = model.int_var(-1, 1);
                const IntRef end = model.int_var(0, 0);
                unary(model, {start}, {duration}, {end});
                ModelCompileOptions options;
                if (pass)
                    model_add_pass(options, "test/no-op", ModelPassPlacement::before("cse"), [](ModelPassContext&) {});
                try {
                    CompiledModel compiled = model.compile(options);
                    if (!check(compiled.root()->status() != SS_FAILED, "explicit-end unary has a root"))
                        return false;
                } catch (const Gecode::Exception& error) {
                    olog << "pass " << pass << ": " << error.what() << '\n';
                    return check(false, "explicit-end unary compiles");
                }
            }
            return true;
        }
    } user_pass_explicit_ends;

#ifdef GECODE_HAS_SET_VARS
    class UserPassSetPredicates : public Test::Base {
    public:
        UserPassSetPredicates() : Test::Base("Model::Pass::SetPredicateReadiness") {}
        bool
        run() override {
            // A user pass sees the set predicate records before lowering and must
            // accept exactly what plain compilation accepts.
            for (int pass = 0; pass < 2; pass++)
                for (bool failed : {false, true}) {
                    Gecode::Model model;
                    const IntSet universe(Set::Limits::min, Set::Limits::max);
                    const auto b = model.bool_var(0, 1);
                    auto s = model.set_vars(8, IntSet::empty, IntSet(1, 3));
                    const auto q = model.set_var(IntSet::empty, universe);
                    const auto u = model.set_var(failed ? IntSet(1, 1) : IntSet::empty, IntSet(1, 2));
                    const auto x = model.int_var(0, 4);
                    atmost_one(model, {s[0]}, 2);
                    atmost_one(model, {s[1], s[2]}, 1);
                    convex(model, s[3], s[4]);
                    min(model, s[5], x, eqv(b));
                    max(model, s[5], x, imp(b));
                    ite(model, b, s[5], s[6], s[7]);
                    rel(model, SOT_INTERSECTION, Gecode::Model::SetExprArgs(), q);
                    sequence(model, {}, u);
                    ModelCompileOptions options;
                    if (pass)
                        model_add_pass(options, "test/no-op", ModelPassPlacement::before("cse"),
                                       [](ModelPassContext&) {});
                    try {
                        CompiledModel compiled = model.compile(options);
                        if (!check((compiled.root()->status() == SS_FAILED) == failed, "set predicates compile"))
                            return false;
                    } catch (const Gecode::Exception& error) {
                        olog << "pass " << pass << ": " << error.what() << '\n';
                        return check(false, "set predicates compile");
                    }
                }
            return true;
        }
    } user_pass_set_predicates;
#endif

    class UserPassDelegation : public Test::Base {
    public:
        UserPassDelegation() : Test::Base("Model::Pass::Delegation") {}
        bool
        run() override {
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Full;
            const auto names = model_compile_pipeline(options);
            if (!check(!names.empty(), "the full pipeline has passes to delegate"))
                return false;
            std::vector<std::string> calls;
            for (const auto& key : names)
                model_replace_pass(options, key, [&, key](ModelPassContext& context) {
                    calls.push_back(key);
                    context.run_builtin();
                });
            Gecode::Model model;
            const auto x = model.int_vars(2, 0, 2);
            rel(model, x[0] + x[1] == 2);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            const auto artifact = model.compile(options);
            if (!check(calls == names, "every replaced pass delegates once, in order") ||
                !check(artifact.pass_names() == names, "the artifact reports the delegated pipeline"))
                return false;
            auto root = artifact.root();
            DFS<ModelSpace> search(root.get());
            unsigned int count = 0;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                if (!check(solution->var(x[0]).val() + solution->var(x[1]).val() == 2,
                           "a delegated solution satisfies the sum"))
                    return false;
                ++count;
            }
            if (!check(count == 3, "delegation keeps all three solutions") ||
                !check(calls == names, "search does not rerun the passes"))
                return false;
            for (unsigned int misuse = 0; misuse < 3; ++misuse) {
                ModelCompileOptions invalid;
                auto callback = [misuse](ModelPassContext& context) {
                    if (misuse == 0) {
                        context.run_builtin();
                        context.run_builtin();
                    } else if (misuse == 1) {
                        (void)context.int_domains();
                        context.run_builtin();
                    } else {
                        context.run_builtin();
                    }
                };
                if (misuse == 2)
                    model_add_pass(invalid, "test/no-original", ModelPassPlacement::before("aliasing"), callback);
                else
                    model_replace_pass(invalid, "aliasing", callback);
                try {
                    (void)model.compile(invalid);
                    olog << "misuse " << misuse << ": ";
                    return check(false, "misused delegation is rejected");
                } catch (const ModelInvalidState&) {
                    // Expected
                }
            }
            ModelCompileOptions optional;
            int optional_calls = 0;
            model_replace_pass(optional, "cse", [&](ModelPassContext&) { ++optional_calls; });
            (void)model.compile(optional);
            if (!check(optional_calls == 0, "replacing a disabled pass does not run it"))
                return false;
            optional.enable_passes = {"cse"};
            (void)model.compile(optional);
            return check(optional_calls == 1, "an enabled replacement runs once");
        }
    } user_pass_delegation;

    class UserPassMapping : public Test::Base {
    public:
        UserPassMapping() : Test::Base("Model::Pass::MappingAndEntryStream") {}
        bool
        run() override {
            Gecode::Model parent;
            const auto removed = parent.int_aux(0, 1);
            const auto x = parent.int_var(0, 2);
            Gecode::Model model(parent);
            const auto second_removed = model.int_aux(0, 1);
            const auto y = model.int_var(1, 3);
            Gecode::Model foreign;
            const auto foreign_value = foreign.int_var(0, 1);
            rel(model, x == y);
            rel(model, 2 * x == 2, IPL_DOM);
            linear(model, IntArgs(), std::vector<IntRef>(), IRT_EQ, 0);
            branch(model, std::vector<IntRef>{x, y}, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Direct;
            model_add_pass(options, "test/first-compaction", ModelPassPlacement::before("graph-legalization"),
                           [&](ModelPassContext& context) { context.remove_int_aux(0); });
            model_add_pass(options, "test/second-compaction", ModelPassPlacement::after("graph-legalization"),
                           [&](ModelPassContext& context) {
                               (void)context.int_expr(x);
                               (void)context.int_expr(second_removed);
                               try {
                                   (void)context.int_expr(foreign_value);
                                   throw std::logic_error("foreign identity accepted");
                               } catch (const ModelInvalidArgument&) {
                                   // Expected
                               }
                               try {
                                   (void)context.int_expr(static_cast<std::uint32_t>(context.int_domains().size()));
                                   throw std::logic_error("out-of-range local index accepted");
                               } catch (const ModelOutOfRange&) {
                                   // Expected
                               }
                               context.remove_int_aux(1);
                               context.alias_int(0, 2);
                           });
            ModelPassOperation old_token;
            std::size_t entry_ancestry = 0;
            model_add_pass(options, "test/reverse-edits", ModelPassPlacement::before("normalization"),
                           [&](ModelPassContext& context) {
                               const auto rows = ModelSupport::int_linears(context);
                               if (rows.size() != 3)
                                   throw std::logic_error("unexpected entry rows");
                               old_token = rows[0].operation;
                               entry_ancestry = Inspector::pass_ancestry(context);
                               const auto domains = context.int_domains();
                               const auto terms = rows[1].terms;
                               const auto first_domain = domains[0];
                               const auto term = terms[0];
                               const auto local = context.int_expr(x);
                               context.erase(rows[2].operation);
                               context.replace(rows[1].operation,
                                               [=](Gecode::Model& builder) { rel(builder, local == 1, IPL_DOM); });
                               context.replace(rows[0].operation, [=](Gecode::Model& builder) {
                                   linear(builder, IntArgs(), std::vector<IntRef>(), IRT_EQ, 0);
                                   rel(builder, local >= 1);
                               });
                               if (ModelSupport::int_linears(context).size() != 3 ||
                                   ModelSupport::int_linears(context)[1].right != 2)
                                   throw std::logic_error("replacement changed entry membership");
                               if (domains[0].min != first_domain.min || domains[0].max != first_domain.max ||
                                   terms.size() != 1 || terms[0].variable() != term.variable() ||
                                   terms[0].coefficient() != term.coefficient())
                                   throw std::logic_error("replacement invalidated callback views");
                               try {
                                   context.erase(rows[1].operation);
                                   throw std::logic_error("duplicate edit accepted");
                               } catch (const ModelInvalidState&) {
                                   // Expected
                               }
                           });
            model_add_pass(options, "test/old-identities", ModelPassPlacement::before("lowering-preparation"),
                           [&](ModelPassContext& context) {
                               const auto rows = ModelSupport::int_linears(context);
                               if (rows.size() != 3 || !rows[0].terms.empty() || rows[1].relation != IRT_GQ ||
                                   rows[1].right != 1 || rows[2].relation != IRT_EQ || rows[2].right != 1)
                                   throw std::logic_error("replacement spans were not installed in original order");
                               if (Inspector::pass_ancestry(context) > entry_ancestry + 1)
                                   throw std::logic_error("one invocation added several ancestry entries");
                               try {
                                   (void)context.int_expr(removed);
                                   throw std::logic_error("removed identity accepted");
                               } catch (const ModelInvalidArgument&) {
                                   // Expected
                               }
                               try {
                                   (void)context.int_expr(second_removed);
                                   throw std::logic_error("removed identity accepted");
                               } catch (const ModelInvalidArgument&) {
                                   // Expected
                               }
                               try {
                                   context.erase(old_token);
                                   throw std::logic_error("old token accepted");
                               } catch (const ModelInvalidArgument&) {
                                   // Expected
                               }
                           });
            const auto artifact = model.compile(options);
            auto root = artifact.root();
            return root->status() != SS_FAILED && root->var(x).val() == 1 && root->var(y).val() == 1 &&
                   artifact.int_var_count() == 1 && model.int_var_count() == 4 && parent.int_var_count() == 2;
        }
    } user_pass_mapping;

    class UserPassFailureAndLifetime : public Test::Base {
    public:
        UserPassFailureAndLifetime() : Test::Base("Model::Pass::FailureAndLifetime") {}
        bool
        run() override {
            Gecode::Model model;
            const auto x = model.int_var(0, 2);
            const auto spare = model.int_aux(0, 1);
            rel(model, 2 * x == 2);
            const auto identity = Inspector::identity(model);
            const auto operations = model.operation_count();
            // Copying the builder and compiling it as an lvalue only read it.
            for (unsigned int use = 0; use < 2; ++use) {
                ModelCompileOptions options;
                model_add_pass(options, "test/builder-copy", ModelPassPlacement::before("aliasing"),
                               [use](ModelPassContext& context) {
                                   const auto row = ModelSupport::int_linears(context)[0];
                                   const auto value = context.int_expr(row.terms[0].variable());
                                   context.replace(row.operation, [=](Gecode::Model& builder) {
                                       rel(builder, value == 1);
                                       if (use == 0) {
                                           // The test copies on purpose.
                                           // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
                                           Gecode::Model copy(builder);
                                       }
                                       if (use == 1) {
                                           (void)builder.compile();
                                       }
                                   });
                               });
                const auto compiled = model.compile(options);
                if (compiled.root()->var(x).val() != 1 || Inspector::identity(model) != identity ||
                    model.operation_count() != operations)
                    return false;
            }
            using Rows = ModelPassRecords<ModelIntLinearRecord>;
            using Misuse = std::function<void(Gecode::Model&, const Rows&)>;
            // The rows deliberately move from and reuse the builder.
            // NOLINTBEGIN(bugprone-use-after-move)
            const std::vector<std::pair<const char*, Misuse>> misuses{
                {"a retained variable", [](Gecode::Model& builder, const Rows&) { (void)builder.int_var(0, 1); }},
                {"moving the builder",
                 [](Gecode::Model& builder, const Rows&) { Gecode::Model moved(std::move(builder)); }},
                {"move-assigning from the builder",
                 [](Gecode::Model& builder, const Rows&) {
                     Gecode::Model other;
                     other = std::move(builder);
                 }},
                {"compiling the builder as an rvalue",
                 [](Gecode::Model& builder, const Rows&) { (void)std::move(builder).compile(); }},
                {"reading the context", [](Gecode::Model&, const Rows& rows) { (void)rows[0]; }},
                {"retaining an auxiliary",
                 [](Gecode::Model& builder, const Rows&) { (void)builder.keep(builder.int_aux(0, 1)); }},
                {"an output", [](Gecode::Model& builder, const Rows&) { output_text(builder, "forbidden"); }},
                {"an objective", [&](Gecode::Model& builder, const Rows&) { minimize(builder, x); }},
                {"a branching",
                 [](Gecode::Model& builder, const Rows&) {
                     branch(builder, {builder.int_aux(0, 1)}, INT_VAR_NONE(), INT_VAL_MIN());
                 }},
                {"a custom propagator",
                 [](Gecode::Model& builder, const Rows&) {
                     post(builder, "forbidden", {}, ModelPropagatorCallback([](ModelPropagatorContext&) {}));
                 }},
                {"a variable group",
                 [&](Gecode::Model& builder, const Rows&) { variable_group(builder, "forbidden", {{x}}); }},
                {"replacing the builder",
                 [](Gecode::Model& builder, const Rows&) {
                     Gecode::Model other;
                     builder = std::move(other);
                 }},
                {"retaining an authored auxiliary",
                 [&](Gecode::Model& builder, const Rows&) { (void)builder.keep(spare); }}};
            // NOLINTEND(bugprone-use-after-move)
            for (const auto& [label, misuse] : misuses) {
                ModelCompileOptions options;
                model_add_pass(options, "test/forbidden-builder", ModelPassPlacement::before("aliasing"),
                               [&misuse](ModelPassContext& context) {
                                   const auto rows = ModelIntLinear::records(context);
                                   try {
                                       context.replace(rows[0].operation,
                                                       [&](Gecode::Model& builder) { misuse(builder, rows); });
                                   } catch (const ModelInvalidState&) {
                                       // Expected
                                   } catch (const ModelInvalidArgument&) {
                                       // Expected
                                   }
                               });
                bool rejected = false;
                try {
                    (void)model.compile(options);
                } catch (const ModelInvalidState&) {
                    rejected = true;
                } catch (const ModelInvalidArgument&) {
                    rejected = true;
                }
                if (!rejected || Inspector::identity(model) != identity || model.operation_count() != operations) {
                    olog << "builder misuse not rejected cleanly: ";
                    return check(false, label);
                }
            }
            ModelCompileOptions semantic;
            model_add_pass(semantic, "test/unsound-but-structural", ModelPassPlacement::before("aliasing"),
                           [](ModelPassContext& context) {
                               const auto row = ModelSupport::int_linears(context)[0];
                               const auto value = context.int_expr(row.terms[0].variable());
                               context.replace(row.operation,
                                               [=](Gecode::Model& builder) { rel(builder, value == 9); });
                           });
            if (model.compile(semantic).root()->status() != SS_FAILED)
                return false;
            std::weak_ptr<int> lifetime;
            std::unique_ptr<CompiledModel> saved;
            int calls = 0;
            {
                auto capture = std::make_shared<int>(0);
                lifetime = capture;
                ModelCompileOptions options;
                model_add_pass(options, "test/lifetime", ModelPassPlacement::before("aliasing"),
                               [capture, &calls](ModelPassContext&) {
                                   ++*capture;
                                   ++calls;
                               });
                auto copied = options;
                // The test copies on purpose.
                // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
                Gecode::Model copy(model);
                saved = std::make_unique<CompiledModel>(copy.compile(copied));
                (void)model.compile(options);
                Gecode::Model consumed(model);
                (void)std::move(consumed).compile(options);
                // The test checks the moved-from state.
                // NOLINTNEXTLINE(bugprone-use-after-move)
                if (Inspector::identity(consumed) != 0 || calls != 3)
                    return false;
            }
            if (!lifetime.expired())
                return false;
            auto root = saved->root();
            if (root->status() == SS_FAILED)
                return false;
            std::unique_ptr<Space> clone(root->clone());
            return calls == 3 && root->status() != SS_FAILED && clone->status() != SS_FAILED;
        }
    } user_pass_failure_and_lifetime;

    /// A builder auxiliary is rejected outside the invocation that created it.
    class UserPassOrigins : public Test::Base {
        /// Return whether \a call throws \a Exception.
        template <class Exception, class Call>
        static bool
        rejects(Call call) {
            try {
                call();
            } catch (const Exception&) {
                return true;
            }
            return false;
        }

        /// Return whether reading \a aux back from \a root rejects it as a
        /// handle not from this model rather than as one that is not retained.
        static bool
        reads_back_invalid(const ModelSpace& root, const IntAux& aux) {
            try {
                (void)root.var(ModelDetail::Access::make<IntRef>(aux.id()));
            } catch (const ModelInvalidHandle& error) {
                return std::string(error.what()).contains("integer handle is not from this model");
            }
            return false;
        }

    public:
        UserPassOrigins() : Test::Base("Model::Pass::Origins") {}
        bool
        run() override {
            Gecode::Model model;
            const IntRef x = model.int_var(0, 2);
            rel(model, 2 * x == 2);
            IntAux half;
            bool context_rejects = false, builder_rejects = false;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(
                options, "test/build", ModelPassPlacement::before("normalization"), [&](ModelPassContext& context) {
                    const auto value = context.int_expr(x);
                    context.replace(ModelIntLinear::records(context)[0].operation, [&](Gecode::Model& builder) {
                        half = builder.int_aux(0, 2);
                        rel(builder, half == 1);
                        rel(builder, value == half);
                    });
                });
            model_add_pass(
                options, "test/later", ModelPassPlacement::before("lowering-preparation"),
                [&](ModelPassContext& context) {
                    context_rejects = rejects<ModelInvalidArgument>([&]() { (void)context.int_expr(half); });
                    context.replace(ModelIntLinear::records(context)[0].operation, [&](Gecode::Model& builder) {
                        builder_rejects = rejects<ModelInvalidHandle>([&]() { rel(builder, half == 1); });
                        rel(builder, x == 1);
                    });
                });
            const CompiledModel compiled = model.compile(options);
            const auto root = compiled.root();
            return check(context_rejects, "a later context accepted a builder auxiliary") &&
                   check(builder_rejects, "a later builder accepted a builder auxiliary") &&
                   check(rejects<ModelInvalidHandle>([&]() { rel(model, half == 1); }),
                         "the authored model accepted a builder auxiliary") &&
                   check(reads_back_invalid(*root, half), "compiled readback accepted a builder auxiliary") &&
                   check(root->status() != SS_FAILED && root->var(x).assigned() && root->var(x).val() == 1,
                         "the edits changed the solution");
        }
    } user_pass_origins;

    class UserPassTypedEarly : public Test::Base {
    public:
        UserPassTypedEarly() : Test::Base("Model::Pass::TypedEarlyForms") {}
        bool
        run() override {
            Gecode::Model model;
            (void)model.int_aux(0, 1);
            const auto x = model.int_vars(3, 0, 2);
            const auto cost = model.int_var(0, 2);
            flatzinc_int_arithmetic(model, ModelIntArithmeticOpcode::IntPlus, x[0], x[1], x[2], IPL_DOM);
            element(model, IntArgs({0, 1, 2}), x[0], x[1], IPL_DOM);
            regular(model, {x[1]}, 1, 2, IntArgs({1, 1}), 1, IntSet(1, 1));
            regular(model, {x[1]}, 1, 2, IntArgs({1, 1}), 1, IntSet(1, 1));
            cost_regular(model, {x[0]}, 1, 2, IntArgs({1, 1}), 1, IntSet(1, 1), IntArgs({0, 0}), cost);
            network_flow(model, IntArgs({1}), IntArgs({2}), IntArgs({1, -1}), std::vector<IntRef>{x[0]});
            TupleSet tuples(1);
            tuples.add(IntArgs({2}));
            tuples.finalize();
            extensional(model, std::vector<IntRef>{x[2]}, tuples);
            extensional(model, std::vector<IntRef>{x[2]}, tuples);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions options;
            int weighted = 0, arithmetic = 0, elements = 0, automata = 0, tables = 0, flows = 0;
            model_add_pass(options, "test/remove-before-raw", ModelPassPlacement::before("graph-legalization"),
                           [](ModelPassContext& context) { context.remove_int_aux(0); });
            model_add_pass(options, "test/raw-cost", ModelPassPlacement::before("regular-to-dfa"),
                           [&](ModelPassContext& context) {
                               const auto rows = ModelAutomaton::cost_records(context);
                               if (rows.size() != 1 || ModelAutomaton::costs(context, rows[0].index).size() != 2)
                                   throw std::logic_error("raw weighted inspector mismatch");
                               ++weighted;
                           });
            model_add_pass(
                options, "test/raw-plus", ModelPassPlacement::before("integer-arithmetic-legalization"),
                [&](ModelPassContext& context) {
                    const auto records = ModelIntArithmetic::records(context);
                    if (records.size() != 1 || records[0].record.opcode() != ModelIntArithmeticOpcode::IntPlus)
                        throw std::logic_error("raw arithmetic inspector mismatch");
                    const auto row = records[0].record;
                    const auto left = context.int_expr(row.operand(0));
                    const auto right = context.int_expr(row.operand(1));
                    const auto result = context.int_expr(row.operand(2));
                    const IntPropLevel ipl = row.ipl();
                    context.replace(records[0].operation,
                                    [=](Gecode::Model& builder) { rel(builder, left + right == result, ipl); });
                    ++arithmetic;
                });
            model_add_pass(
                options, "test/typed-element", ModelPassPlacement::before("regular-to-dfa"),
                [&](ModelPassContext& context) {
                    const auto element = ModelElement::records(context)[0];
                    const auto row = element.record;
                    if (ModelElement::constants(context, element.index).size() != 3)
                        throw std::logic_error("element payload mismatch");
                    try {
                        (void)ModelElement::variables(context, element.index);
                        throw std::logic_error("constant element payload read as variables");
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                    const auto selector = context.int_expr(row.selector()), result = context.int_expr(row.result());
                    const IntPropLevel ipl = row.ipl();
                    context.replace(element.operation,
                                    [=](Gecode::Model& builder) { rel(builder, selector == result, ipl); });
                    ++elements;
                    const auto tables_seen = ModelTable::records(context);
                    if (tables_seen.size() != 2 || ModelTable::tuples(context, tables_seen[0].index).size() != 1)
                        throw std::logic_error("table payload mismatch");
                    context.erase(tables_seen[1].operation);
                    ++tables;
                });
            model_add_pass(options, "test/typed-flow", ModelPassPlacement::before("network-flow-legalization"),
                           [&](ModelPassContext& context) {
                               const auto rows = ModelFlow::records(context);
                               if (rows.size() != 1 || ModelFlow::variables(context, rows[0].index).size() != 1)
                                   throw std::logic_error("flow payload mismatch");
                               ++flows;
                           });
            model_add_pass(options, "test/typed-automaton", ModelPassPlacement::after("regular-to-dfa"),
                           [&](ModelPassContext& context) {
                               const auto rows = ModelAutomaton::records(context);
                               if (rows.size() != 2 || ModelAutomaton::variables(context, rows[0].index).size() != 1)
                                   throw std::logic_error("automaton payload mismatch");
                               context.erase(rows[1].operation);
                               ++automata;
                           });
            auto root = model.compile(options).root();
            return root->status() != SS_FAILED && root->var(x[0]).val() == 1 && root->var(x[1]).val() == 1 &&
                   root->var(x[2]).val() == 2 && root->var(cost).val() == 0 && weighted == 1 && arithmetic == 1 &&
                   elements == 1 && automata == 1 && tables == 1 && flows == 1;
        }
    } user_pass_typed_early;

    /// for_each_operand rejects an operation whose operands are opaque.
    class UserPassOpaqueOperands : public Test::Base {
        /// Return whether for_each_operand rejects the first operation of
        /// \a kind in \a model.
        static bool
        rejects_operands(const Gecode::Model& model, ModelDetail::OperationKind kind) {
            bool rejected = false;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(options, "test/opaque-operands", ModelPassPlacement::before("graph-legalization"),
                           [&rejected, kind](ModelPassContext& context) {
                               const ModelPassOperation operation = Inspector::entry_operation(context, kind);
                               rejected = throws<ModelInvalidArgument>([&] {
                                   context.for_each_operand(operation, [](ModelVariableType, std::uint32_t) {});
                               });
                           });
            (void)model.compile(options);
            return rejected;
        }

    public:
        UserPassOpaqueOperands() : Test::Base("Model::Pass::OpaqueOperands") {}
        bool
        run() override {
            Gecode::Model expression;
            const auto x = expression.int_vars(3, 0, 2);
            rel(expression, x[0] * x[1] == x[2]);
            Gecode::Model list;
            distinct(list, list.open_int_list(IntSet(0, 2), 3));
            return check(rejects_operands(expression, ModelDetail::OperationKind::IntExpression),
                         "expression operands visited") &&
                   check(rejects_operands(list, ModelDetail::OperationKind::OpenIntList),
                         "open integer list operands visited");
        }
    } user_pass_opaque_operands;

    /// Built-in pass boundaries that user passes rely on.
    class UserPassStages : public Test::Base {
        /// Replace the first linear by an expression constraint.
        static void
        emit_expression(ModelPassContext& context) {
            const auto row = ModelSupport::int_linears(context)[0];
            const auto value = context.int_expr(row.terms[0].variable());
            context.replace(row.operation, [=](Gecode::Model& builder) { rel(builder, abs(value) == value); });
        }

        /// A replacement of normalization must normalize.
        static bool
        normalization_required() {
            Gecode::Model model;
            const auto x = model.int_vars(2, 0, 2);
            linear(model, IntArgs({1, -1}), std::vector<IntRef>{x[1], x[0]}, IRT_EQ, 0);
            linear(model, IntArgs({1, -1}), std::vector<IntRef>{x[1], x[0]}, IRT_EQ, 0);
            ModelCompileOptions invalid;
            model_replace_pass(invalid, "normalization", [](ModelPassContext&) {});
            try {
                (void)model.compile(invalid);
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            Gecode::Model unrelated;
            const auto separate = unrelated.int_vars(4, 0, 2);
            linear(unrelated, IntArgs({1, -1}), std::vector<IntRef>{separate[1], separate[0]}, IRT_EQ, 0);
            auto early_alias = invalid;
            model_add_pass(early_alias, "test/alias-unrelated", ModelPassPlacement::before("graph-legalization"),
                           [](ModelPassContext& context) { context.alias_int(2, 3); });
            try {
                (void)unrelated.compile(early_alias);
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            return true;
        }

        /// Passes after normalization see normalized linears.
        static bool
        normalization_boundary() {
            Gecode::Model model;
            const auto x = model.int_vars(2, 0, 2);
            linear(model, IntArgs({1, -1}), std::vector<IntRef>{x[1], x[0]}, IRT_EQ, 0);
            linear(model, IntArgs({1, -1}), std::vector<IntRef>{x[1], x[0]}, IRT_EQ, 0);
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Advanced;
            options.disable_passes = {"liveness"};
            model_replace_pass(options, "aliasing", [](ModelPassContext&) {});
            model_replace_pass(options, "cse", [](ModelPassContext&) {});
            int boundaries = 0;
            model_add_pass(options, "test/after-normalization", ModelPassPlacement::after("normalization"),
                           [&](ModelPassContext& context) {
                               const auto rows = ModelSupport::int_linears(context);
                               if (rows.size() != 2 || rows[0].terms[0].variable() != 0 ||
                                   rows[0].terms[1].variable() != 1)
                                   throw std::logic_error("normalization boundary mismatch");
                               ++boundaries;
                           });
            const auto artifact = model.compile(options);
            return artifact.int_var_count() == 2 && artifact.operation_count() == 2 && boundaries == 1;
        }

        /// Legalizer output does not depend on how cse is selected.
        static bool
        cse_independent() {
            Gecode::Model updates;
            const auto input = updates.int_var(0, 0), position = updates.int_var(0, 0);
            const auto value = updates.int_var(1, 1), result = updates.int_var(1, 1);
            write(updates, {input}, position, value, {result});
            write(updates, {input}, position, value, {result});
            enum class CseChoice { Original, Replaced, Disabled };
            std::vector<std::size_t> helpers;
            for (CseChoice choice : {CseChoice::Original, CseChoice::Replaced, CseChoice::Disabled}) {
                ModelCompileOptions selected;
                selected.level = ModelCompileLevel::Advanced;
                if (choice == CseChoice::Replaced)
                    model_replace_pass(selected, "cse", [](ModelPassContext&) {});
                if (choice == CseChoice::Disabled)
                    selected.disable_passes = {"cse"};
                model_add_pass(selected, "test/early-cse", ModelPassPlacement::after("array-update-legalization"),
                               [&](ModelPassContext& context) { helpers.push_back(context.bool_domains().size()); });
                if (updates.compile(selected).root()->status() == SS_FAILED)
                    return false;
            }
            return helpers.size() == 3 && helpers[0] && helpers[1] == helpers[0] && helpers[2] == helpers[0];
        }

        /// Expression legalization runs between float-neural and reification legalization.
        static bool
        expression_slot() {
            Gecode::Model expressions;
            const auto b = expressions.bool_var();
            rel(expressions, !Gecode::Model::BoolExpr(b));
            ModelCompileOptions policy;
            std::size_t pending = 0, materialized = 0;
            model_add_pass(policy, "test/before-expression", ModelPassPlacement::after("float-neural-legalization"),
                           [&](ModelPassContext& context) { pending = context.bool_domains().size(); });
            model_add_pass(policy, "test/after-expression", ModelPassPlacement::before("reification-legalization"),
                           [&](ModelPassContext& context) { materialized = context.bool_domains().size(); });
            std::size_t legalized = 0;
            model_add_pass(policy, "test/after-expression-legalization",
                           ModelPassPlacement::after("expression-legalization"),
                           [&](ModelPassContext& context) { legalized = context.bool_domains().size(); });
            auto root = expressions.compile(policy).root();
            return root->status() != SS_FAILED && root->var(b).val() == 0 && pending == 1 && legalized > pending &&
                   materialized == legalized;
        }

        /// A replacement must legalize the expressions itself or delegate.
        static bool
        expression_replacement() {
            Gecode::Model expressions;
            const auto b = expressions.bool_var();
            rel(expressions, !Gecode::Model::BoolExpr(b));
            ModelCompileOptions skipped;
            model_replace_pass(skipped, "expression-legalization", [](ModelPassContext&) {});
            try {
                (void)expressions.compile(skipped);
                return false;
            } catch (const ModelInvalidState& error) {
                if (!std::string(error.what()).contains("expression-legalization"))
                    return false;
            }
            ModelCompileOptions delegated;
            model_replace_pass(delegated, "expression-legalization",
                               [](ModelPassContext& context) { context.run_builtin(); });
            auto root = expressions.compile(delegated).root();
            if (root->status() == SS_FAILED || root->var(b).val() != 0)
                return false;
            Gecode::Model objective;
            const auto z = objective.int_var(-2, 2);
            minimize(objective, abs(Gecode::Model::IntExpr(z)));
            try {
                (void)objective.compile(skipped);
                return false;
            } catch (const ModelInvalidState& error) {
                if (!std::string(error.what()).contains("expression-legalization"))
                    return false;
            }
            return objective.compile(delegated).root()->status() != SS_FAILED;
        }

        /// A pass may emit expressions only before they are materialized.
        static bool
        expressions_before_materialization() {
            Gecode::Model late;
            const auto y = late.int_vars(2, 0, 2);
            rel(late, y[0] == 1);
            ModelCompileOptions early_emit;
            model_add_pass(early_emit, "test/emit-before-materialization",
                           ModelPassPlacement::after("float-neural-legalization"), emit_expression);
            if (late.compile(early_emit).root()->status() == SS_FAILED)
                return false;
            ModelCompileOptions late_emit;
            model_add_pass(late_emit, "test/emit-after-materialization",
                           ModelPassPlacement::before("reification-legalization"), emit_expression);
            try {
                (void)late.compile(late_emit);
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            return true;
        }

    public:
        UserPassStages() : Test::Base("Model::Pass::StageBoundaries") {}
        bool
        run() override {
            return check(normalization_required(), "a replacement skipped normalization") &&
                   check(normalization_boundary(), "the normalization boundary differs") &&
                   check(cse_independent(), "legalizer output depends on the cse selection") &&
                   check(expression_slot(), "expression legalization ran outside its slot") &&
                   check(expression_replacement(), "an expression replacement was not enforced") &&
                   check(expressions_before_materialization(), "a late expression was accepted");
        }
    } user_pass_stages;

    class UserPassReadiness : public Test::Base {
    public:
        UserPassReadiness() : Test::Base("Model::Pass::LoweringReadiness") {}
        bool
        run() override {
            Gecode::Model model;
            const auto x = model.int_vars(2, 0, 2);
            rel(model, x[0] == 1);
            ModelCompileOptions late;
            model_add_pass(late, "test/late-expression", ModelPassPlacement::before("lowering-preparation"),
                           [](ModelPassContext& context) {
                               const auto row = ModelSupport::int_linears(context)[0];
                               const auto value = context.int_expr(row.terms[0].variable());
                               context.replace(row.operation,
                                               [=](Gecode::Model& builder) { rel(builder, abs(value) == value); });
                           });
            try {
                (void)model.compile(late);
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            Gecode::Model shared;
            const auto boundary = shared.int_vars(4, 1, 4);
            TupleSet opposite(2);
            opposite.add(IntArgs({0, 1}));
            opposite.add(IntArgs({1, 0}));
            opposite.finalize();
            for (unsigned int i = 0; i < 4; i += 2) {
                const auto ranks = shared.int_auxs(2, 0, 1);
                element(shared, IntArgs({0, 1, 0, 1}), boundary[i], -1, Gecode::Model::IntExpr(ranks[0]));
                element(shared, IntArgs({0, 1, 0, 1}), boundary[i + 1], -1, Gecode::Model::IntExpr(ranks[1]));
                extensional(shared, std::vector<Gecode::Model::IntExpr>{ranks[0], ranks[1]}, opposite);
            }
            output(shared, boundary);
            ModelCompileOptions shared_options;
            shared_options.level = ModelCompileLevel::Full;
            model_add_pass(shared_options, "test/after-auto-table", ModelPassPlacement::after("auto-table"),
                           [](ModelPassContext& context) {
                               if (ModelTable::records(context).size() != 2 || !ModelElement::records(context).empty())
                                   throw std::logic_error("auto-table left consumed family records");
                           });
            auto missing = shared_options;
            bool shared_payload = false;
            model_replace_pass(missing, "lowering-preparation", [&](ModelPassContext& context) {
                const auto rows = ModelTable::records(context);
                shared_payload = rows.size() == 2 && ModelTable::tuples(context, rows[0].index).data() ==
                                                         ModelTable::tuples(context, rows[1].index).data();
            });
            try {
                (void)shared.compile(missing);
                return false;
            } catch (const ModelInvalidState& error) {
                if (!shared_payload || !std::string(error.what()).contains("lowering-preparation"))
                    return false;
            }
            auto delegated = shared_options;
            model_replace_pass(delegated, "lowering-preparation",
                               [](ModelPassContext& context) { context.run_builtin(); });
            auto root = shared.compile(delegated).root();
            if (root->status() == SS_FAILED)
                return false;
            for (auto variable : boundary)
                if (root->var(variable).min() != 1 || root->var(variable).max() != 4)
                    return false;
            Gecode::Model raw;
            const auto vars = raw.int_vars(3, 0, 2);
            flatzinc_int_arithmetic(raw, ModelIntArithmeticOpcode::IntPlus, vars[0], vars[1], vars[2], IPL_DOM);
            ModelCompileOptions required;
            model_replace_pass(required, "integer-arithmetic-legalization", [](ModelPassContext&) {});
            try {
                (void)raw.compile(required);
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            Gecode::Model distinct_values;
            const auto values = distinct_values.int_vars(3, 0, 3);
            distinct(distinct_values, std::vector<IntRef>(values.begin(), values.end()), IntSet({0, 1}));
            ModelCompileOptions missing_distinct;
            model_replace_pass(missing_distinct, "integer-global-legalization", [](ModelPassContext&) {});
            try {
                (void)distinct_values.compile(missing_distinct);
                return false;
            } catch (const ModelInvalidState& error) {
                if (!std::string(error.what()).contains("integer-global-legalization"))
                    return false;
            }
            Gecode::Model ordered;
            const auto input = ordered.int_vars(2, 0, 2), keys = ordered.int_vars(2, 0, 1);
            const auto sorted = ordered.int_vars(2, 0, 2);
            rel(ordered, input[0] == 2);
            rel(ordered, input[1] == 1);
            rel(ordered, keys[0] == 1);
            rel(ordered, keys[1] == 0);
            Gecode::Model late_ordered(ordered);
            sort_by(ordered, {input[0], input[1]}, {keys[0], keys[1]}, {sorted[0], sorted[1]});
            branch(ordered, sorted, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions missing_sort;
            missing_sort.level = ModelCompileLevel::Direct;
            model_replace_pass(missing_sort, "sort-by-legalization", [](ModelPassContext&) {});
            try {
                (void)ordered.compile(missing_sort);
                return false;
            } catch (const ModelInvalidState& error) {
                const std::string message = error.what();
                if (!message.contains("sort-by-legalization") || !message.contains("operation "))
                    return false;
            }
            ModelCompileOptions delegated_sort;
            delegated_sort.level = ModelCompileLevel::Direct;
            model_replace_pass(delegated_sort, "sort-by-legalization",
                               [](ModelPassContext& context) { context.run_builtin(); });
            auto sorted_root = ordered.compile(delegated_sort).root();
            DFS<ModelSpace> sorted_search(sorted_root.get());
            std::vector<std::pair<int, int>> sorted_values;
            while (std::unique_ptr<ModelSpace> solution{sorted_search.next()})
                sorted_values.emplace_back(solution->var(sorted[0]).val(), solution->var(sorted[1]).val());
            if (sorted_values != std::vector<std::pair<int, int>>{{1, 2}})
                return false;
            ModelCompileOptions late_sort;
            late_sort.level = ModelCompileLevel::Direct;
            model_add_pass(late_sort, "test/late-sort-by", ModelPassPlacement::before("lowering-preparation"),
                           [&](ModelPassContext& context) {
                               std::vector<Gecode::Model::IntExpr> values, order, result;
                               for (unsigned int i = 0; i < 2; ++i) {
                                   values.push_back(context.int_expr(input[i]));
                                   order.push_back(context.int_expr(keys[i]));
                                   result.push_back(context.int_expr(sorted[i]));
                               }
                               context.replace(
                                   ModelSupport::int_linears(context)[0].operation,
                                   [=](Gecode::Model& builder) { sort_by(builder, values, order, result); });
                           });
            try {
                (void)late_ordered.compile(late_sort);
                return false;
            } catch (const ModelInvalidState& error) {
                const std::string message = error.what();
                if (!message.contains("test/late-sort-by") || !message.contains("operation "))
                    return false;
            }
            return true;
        }
    } user_pass_readiness;

    /// Edits after a delegated lowering-preparation renumber the extensional
    /// records, and every root still posts each record with its own payload.
    class LoweringPreparationEdits : public Test::Base {
    public:
        LoweringPreparationEdits() : Test::Base("Model::Pass::LoweringPreparationEdits") {}

        /**
         * Return whether x = 0 and y = 1 after posting \a zero on x and
         * \a one on y, when a lowering-preparation replacement runs the
         * built-in and then reposts both records in the opposite order.
         */
        template <class Family, class Payload>
        static bool
        reordered_payloads(const Payload& zero, const Payload& one) {
            Gecode::Model model;
            const auto x = model.int_vars(2, 0, 1);
            extensional(model, {x[0]}, zero);
            extensional(model, {x[1]}, one);
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Direct;
            model_replace_pass(options, "lowering-preparation", [&](ModelPassContext& context) {
                context.run_builtin();
                const auto records = Family::records(context);
                const auto first = records[0], second = records[1];
                const auto a = context.int_expr(Family::variables(context, first.index)[0]);
                const auto b = context.int_expr(Family::variables(context, second.index)[0]);
                context.erase(first.operation);
                context.replace(second.operation, [=](Gecode::Model& builder) {
                    extensional(builder, {b}, one);
                    extensional(builder, {a}, zero);
                });
            });
            const auto root = model.compile(options).root();
            return root->status() == SS_SOLVED && root->var(x[0]).val() == 0 && root->var(x[1]).val() == 1;
        }

        /// Return whether a table that replaces x = 1 after a delegated
        /// lowering-preparation without payloads is prepared and posted.
        static bool
        first_payload_after_preparation(const TupleSet& one) {
            Gecode::Model model;
            const IntRef x = model.int_var(0, 1);
            rel(model, x == 1);
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Direct;
            model_replace_pass(options, "lowering-preparation", [&](ModelPassContext& context) {
                context.run_builtin();
                const auto row = ModelSupport::int_linears(context)[0];
                const auto variable = context.int_expr(row.terms[0].variable());
                context.replace(row.operation, [=](Gecode::Model& builder) { extensional(builder, {variable}, one); });
            });
            const auto root = model.compile(options).root();
            return root->status() == SS_SOLVED && root->var(x).val() == 1;
        }

        bool
        run() override {
            TupleSet zero(1), one(1);
            zero.add({0}).finalize();
            one.add({1}).finalize();
            return check(first_payload_after_preparation(one), "a first table after preparation is prepared") &&
                   check(reordered_payloads<ModelTable>(zero, one), "reordered tables keep their tuples") &&
                   check(reordered_payloads<ModelAutomaton>(DFA(0, {{0, 0, 0}}, {0}), DFA(0, {{0, 1, 0}}, {0})),
                         "reordered automata keep their DFAs");
        }
    } lowering_preparation_edits;

    class UserPassNoOpEquivalence : public Test::Base {
        /// Return whether \a expected and \a actual have equal domain views.
        template <class View>
        static bool
        same_domains(const View& expected, const View& actual) {
            if (expected.size() != actual.size())
                return false;
            for (std::size_t i = 0; i < expected.size(); ++i)
                if (expected[i].min != actual[i].min || expected[i].max != actual[i].max)
                    return false;
            return true;
        }
        /// Return the values of \a integers and \a boolean in every solution.
        static std::set<std::vector<int>>
        solutions(const CompiledModel& artifact, const std::vector<IntRef>& integers, BoolRef boolean) {
            std::set<std::vector<int>> values;
            auto root = artifact.root();
            DFS<ModelSpace> search(root.get());
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                std::vector<int> row;
                row.reserve(integers.size());
                for (auto variable : integers)
                    row.push_back(solution->var(variable).val());
                row.push_back(solution->var(boolean).val());
                values.insert(row);
            }
            return values;
        }
        /// Compare the logical view of two artifacts compiled from one model.
        bool
        same_view(const CompiledModel& expected, const CompiledModel& actual, const std::vector<IntRef>& integers,
                  BoolRef boolean) {
            const auto& before = expected.report();
            const auto& after = actual.report();
            if (!check(before.input_int_vars == after.input_int_vars &&
                           before.input_bool_vars == after.input_bool_vars &&
                           before.input_operations == after.input_operations &&
                           before.lowered_int_vars == after.lowered_int_vars &&
                           before.lowered_bool_vars == after.lowered_bool_vars &&
                           before.lowered_operations == after.lowered_operations && before.aliases == after.aliases &&
                           before.dead_variables == after.dead_variables &&
                           before.common_operations == after.common_operations,
                       "a no-op pass keeps the compile report") ||
                !check(expected.int_var_count() == actual.int_var_count() &&
                           expected.bool_var_count() == actual.bool_var_count() &&
                           expected.operation_count() == actual.operation_count(),
                       "a no-op pass keeps the compiled counts") ||
                !check(same_domains(expected.int_domains(), actual.int_domains()) &&
                           same_domains(expected.bool_domains(), actual.bool_domains()),
                       "a no-op pass keeps the domains"))
                return false;
            const auto expected_groups = expected.variable_groups();
            const auto actual_groups = actual.variable_groups();
            if (!check(expected_groups.size() == actual_groups.size(), "a no-op pass keeps the groups"))
                return false;
            for (std::size_t i = 0; i < expected_groups.size(); ++i)
                if (!check(expected_groups[i].name == actual_groups[i].name &&
                               expected_groups[i].type == actual_groups[i].type &&
                               expected_groups[i].source == actual_groups[i].source &&
                               expected_groups[i].variables == actual_groups[i].variables,
                           "a no-op pass keeps each group"))
                    return false;
            auto expected_root = expected.root(), actual_root = actual.root();
            for (auto variable : integers)
                if (!check(expected_root->var(variable).min() == actual_root->var(variable).min() &&
                               expected_root->var(variable).max() == actual_root->var(variable).max(),
                           "a no-op pass keeps root readback"))
                    return false;
            const auto expected_solutions = solutions(expected, integers, boolean);
            return check(!expected_solutions.empty() && expected_solutions == solutions(actual, integers, boolean),
                         "a no-op pass keeps the solutions");
        }

    public:
        UserPassNoOpEquivalence() : Test::Base("Model::Pass::NoOpEquivalence") {}
        bool
        run() override {
            // Output variables are aliasing barriers, so the alias stays unprinted.
            Gecode::Model model;
            const auto x = model.int_vars(4, 0, 3);
            const auto b = model.bool_var();
            (void)model.int_aux(0, 5);
            const auto kept = model.keep(model.int_aux(0, 6));
            rel(model, x[0] == x[1]);
            for (unsigned int i = 0; i < 2; ++i)
                linear(model, IntArgs({1, 1}), std::vector<IntRef>{x[2], x[3]}, IRT_LQ, 4);
            rel(model, kept == x[2] + x[3]);
            const auto materialized = model.keep(expr(model, x[2] + 2 * x[3]));
            rel(model, x[3] >= 2, eqv(b));
            variable_group(model, "decisions", {{x[0], x[2]}});
            output(model, x[3]);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            const std::vector<IntRef> readback{x[0], x[1], x[2], x[3], kept, materialized};
            for (auto level : {ModelCompileLevel::Basic, ModelCompileLevel::Advanced}) {
                ModelCompileOptions plain;
                plain.level = level;
                const auto expected = model.compile(plain);
                const auto& report = expected.report();
                if (!check(report.aliases > 0 && report.dead_variables > 0 &&
                               (level == ModelCompileLevel::Basic || report.common_operations > 0),
                           "the model exercises every selected Basic stage"))
                    return false;
                // After normalization the remaining Basic stages run as a split span.
                // Before graph legalization the pass observes the entry identities.
                for (bool split : {true, false}) {
                    ModelCompileOptions options;
                    options.level = level;
                    model_add_pass(options, "test/no-op",
                                   split ? ModelPassPlacement::after("normalization")
                                         : ModelPassPlacement::before("graph-legalization"),
                                   [](ModelPassContext&) {});
                    if (!same_view(expected, model.compile(options), readback, b))
                        return false;
                }
            }
            return true;
        }
    } user_pass_no_op_equivalence;

    /// A space that holds the fixed variables that fill solution values
    class ValueSpace : public Space {
    public:
        ValueSpace() = default;
        ValueSpace(ValueSpace& s) = default;
        Space*
        copy() override {
            return new ValueSpace(*this);
        }
    };

    /// A no-op pass keeps last-conflict and solution-guided branchings.
    class UserPassLastConflictSolution : public Test::Base {
        /// Return the solutions of \a artifact in order, then its node count.
        static std::vector<std::vector<int>>
        trace(const CompiledModel& artifact, const Gecode::Model::IntRefArray& x,
              const Gecode::Model::BoolRefArray& b) {
            std::vector<std::vector<int>> rows;
            auto root = artifact.root();
            DFS<ModelSpace> search(root.get());
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                std::vector<int> row;
                for (const IntVar& v : solution->var(x))
                    row.push_back(v.val());
                for (const BoolVar& v : solution->var(b))
                    row.push_back(v.val());
                rows.push_back(std::move(row));
            }
            rows.push_back({static_cast<int>(search.statistics().node)});
            return rows;
        }

    public:
        UserPassLastConflictSolution() : Test::Base("Model::Pass::LastConflictSolution") {}
        bool
        run() override {
            ValueSpace home;
            IntSolutionValues int_values(3);
            int_values.update(IntVarArgs({IntVar(home, 2, 2), IntVar(home, 0, 0), IntVar(home, 1, 1)}));
            IntSolutionValues bool_values(2);
            bool_values.update(BoolVarArgs({BoolVar(home, 1, 1), BoolVar(home, 0, 0)}));
            Gecode::Model model;
            const auto x = model.int_vars(3, 0, 3);
            const auto b = model.bool_vars(2);
            distinct(model, x);
            rel(model, b[0] == (x[0] > x[1]));
            branch(model, x, INT_VAR_LAST_CONFLICT(2, INT_VAR_SIZE_MIN()), INT_VAL_SOLUTION(int_values, INT_VAL_MIN()));
            branch(model, b, BOOL_VAR_LAST_CONFLICT(1, BOOL_VAR_NONE()),
                   BOOL_VAL_SOLUTION(bool_values, BOOL_VAL_MIN()));
            ModelCompileOptions options;
            model_add_pass(options, "test/no-op", ModelPassPlacement::after("normalization"), [](ModelPassContext&) {});
            const auto expected = trace(model.compile(ModelCompileLevel::Basic), x, b);
            return check(expected.size() > 1, "the model has solutions") &&
                   check(trace(model.compile(options), x, b) == expected,
                         "a no-op pass keeps last-conflict and solution-guided search");
        }
    } user_pass_last_conflict_solution;

    class UserPassDisabledLegalization : public Test::Base {
    public:
        UserPassDisabledLegalization() : Test::Base("Model::Pass::DisabledLegalization") {}
        bool
        run() override {
            Gecode::Model literal;
            const auto y = literal.int_var(0, 1);
            rel(literal, y == 0, eqv(true));
            auto failure = [&](const ModelCompileOptions& options) -> std::string {
                try {
                    (void)literal.compile(options);
                } catch (const ModelInvalidArgument& error) {
                    return error.what();
                } catch (const std::exception& error) {
                    return std::string("unexpected: ") + error.what();
                }
                return "";
            };
            ModelCompileOptions disabled;
            disabled.level = ModelCompileLevel::Direct;
            disabled.disable_passes = {"reification-legalization"};
            const auto expected = failure(disabled);
            if (!check(expected.contains("requires pass 'reification-legalization'"),
                       "a disabled required legalization is rejected"))
                return false;
            for (bool before : {true, false}) {
                auto options = disabled;
                model_add_pass(options, "test/no-op",
                               before ? ModelPassPlacement::before("reification-legalization")
                                      : ModelPassPlacement::after("reification-legalization"),
                               [](ModelPassContext&) {});
                if (!check(failure(options) == expected, "a no-op pass keeps the disabled-legalization error"))
                    return false;
            }
            return true;
        }
    } user_pass_disabled_legalization;

    class UserPassConsumerRoots : public Test::Base {
    public:
        UserPassConsumerRoots() : Test::Base("Model::Pass::ConsumerRoots") {}
        bool
        run() override {
            for (unsigned int root = 0; root < 5; ++root) {
                Gecode::Model model;
                const auto auxiliary = model.int_aux(0, 1);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto retained = model.int_var(0, 1);
                if (root == 0)
                    rel(model, Gecode::Model::IntExpr(auxiliary) == 0);
                if (root == 1)
                    branch(model, {auxiliary}, INT_VAR_NONE(), INT_VAL_MIN());
                if (root == 2)
                    post(model, "root", {{auxiliary}}, ModelPropagatorCallback([](ModelPropagatorContext&) {}));
                if (root == 3)
                    minimize(model, Gecode::Model::IntExpr(auxiliary));
                ModelCompileOptions options;
                model_add_pass(options, "test/root-removal", ModelPassPlacement::before("graph-legalization"),
                               [root](ModelPassContext& context) { context.remove_int_aux(root == 4 ? 1 : 0); });
                try {
                    (void)model.compile(options);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                (void)retained;
            }
            for (unsigned int family = 0; family < 3; ++family) {
                Gecode::Model automaton;
                const auto auxiliary = automaton.int_aux(0, 0);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto retained = automaton.int_var(0, 0);
                if (family == 0) {
                    DFA::Transition transitions[] = {{0, 0, 0}, {-1, 0, 0}};
                    int finals[] = {0, -1};
                    extensional(automaton, std::vector<Gecode::Model::IntExpr>{auxiliary}, DFA(0, transitions, finals));
                } else {
                    const auto cost = automaton.int_aux(0, 0);
                    cost_regular(automaton, {auxiliary}, 1, 1, IntArgs({1}), 1, IntSet(1, 1), IntArgs({0}),
                                 Gecode::Model::IntExpr(cost));
                }
                const auto placement = family == 1 ? ModelPassPlacement::before("regular-to-dfa")
                                                   : ModelPassPlacement::after("regular-to-dfa");
                ModelCompileOptions surviving;
                surviving.level = ModelCompileLevel::Direct;
                model_add_pass(surviving, "test/automaton-root", placement,
                               [](ModelPassContext& context) { context.remove_int_aux(0); });
                try {
                    (void)automaton.compile(surviving);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                for (bool alias : {false, true}) {
                    ModelCompileOptions erased;
                    erased.level = ModelCompileLevel::Direct;
                    model_add_pass(erased, "test/erased-automaton-root", placement,
                                   [family, alias](ModelPassContext& context) {
                                       context.erase(family == 0 ? ModelAutomaton::records(context)[0].operation
                                                                 : ModelAutomaton::cost_records(context)[0].operation);
                                       if (alias)
                                           context.alias_int(1, 0);
                                       else
                                           context.remove_int_aux(0);
                                       if (family)
                                           context.remove_int_aux(2);
                                   });
                    const auto artifact = automaton.compile(erased);
                    auto root = artifact.root();
                    if (artifact.operation_count() != 0 || artifact.int_var_count() != 1 ||
                        root->status() == SS_FAILED || root->var(retained).val() != 0 ||
                        automaton.operation_count() != 1 || automaton.int_var_count() != (family ? 3 : 2))
                        return false;
                }
            }
            Gecode::Model parent;
            (void)parent.int_aux(0, 1);
            const auto values = parent.int_vars(4, 0, 4);
            (void)parent.bool_aux();
            const auto boolean = parent.bool_var(1, 1);
            Gecode::Model model(parent);
            (void)model.int_aux(0, 1);
            for (unsigned int i = 0; i < values.size(); ++i)
                rel(model, values[i] == static_cast<int>(i + 1));
            output(model, model.matrix(values, 2, 2));
            output_text(model, "/");
            output_callback(model, "readback", {{values[3]}, {boolean}}, [](ModelOutputContext& context) {
                context.stream() << context.int_value(0) << context.bool_value(0);
            });
            int posts = 0;
            post(model, "observer", {{values[0]}, {boolean}},
                 ModelPropagatorCallback([&](ModelPropagatorContext& context) {
                     if (context.int_var(0).min() != 1 || context.bool_var(0).min() != 1)
                         throw std::logic_error("mapped custom dependency mismatch");
                     ++posts;
                 }));
            ModelCompileOptions options;
            options.level = ModelCompileLevel::Full;
            model_add_pass(options, "test/root-first-compaction", ModelPassPlacement::before("graph-legalization"),
                           [](ModelPassContext& context) {
                               context.remove_int_aux(0);
                               context.remove_bool_aux(0);
                           });
            model_add_pass(options, "test/root-second-compaction", ModelPassPlacement::after("graph-legalization"),
                           [](ModelPassContext& context) { context.remove_int_aux(4); });
            const auto artifact = model.compile(options);
            auto root = artifact.root();
            if (root->status() == SS_FAILED || posts != 1 || root->var(values[3]).val() != 4)
                return false;
            std::ostringstream rendered;
            artifact.render(rendered, *root);
            if (rendered.str() != "1 2\n3 4/41" || model.int_var_count() != 6 || parent.int_var_count() != 5)
                return false;
            for (bool barrier : {false, true}) {
                Gecode::Model aliases;
                const auto first = aliases.int_var(0, barrier ? 1 : 0);
                (void)aliases.int_var(barrier ? 0 : 1, 1);
                if (barrier)
                    post(aliases, "barrier", {std::vector<IntRef>{first}},
                         ModelPropagatorCallback([](ModelPropagatorContext&) {}));
                ModelCompileOptions rejected;
                model_add_pass(rejected, "test/invalid-alias", ModelPassPlacement::before("aliasing"),
                               [](ModelPassContext& context) { context.alias_int(0, 1); });
                try {
                    (void)aliases.compile(rejected);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
            }
            Gecode::Model graph;
            (void)graph.int_aux(0, 1);
            const auto nodes = graph.bool_vars(2, 1, 1), edges = graph.bool_vars(1, 1, 1);
            reachable(graph, IntArgs({0}), IntArgs({1}), 0, {nodes[0], nodes[1]}, {edges[0]});
            const auto independent = graph.int_vars(2, 0, 1);
            const auto sum = graph.int_var(0, 2);
            rel(graph, independent[0] + independent[1] == sum);
            rel(graph, sum == 1);
            output(graph, independent);
            const auto ordinary = graph.compile(ModelCompileLevel::Full);
            ModelCompileOptions compacted;
            compacted.level = ModelCompileLevel::Full;
            model_add_pass(compacted, "test/graph-mark-compaction", ModelPassPlacement::after("graph-legalization"),
                           [](ModelPassContext& context) { context.remove_int_aux(0); });
            const auto edited = graph.compile(compacted);
            return edited.root()->status() != SS_FAILED && diagnostics(ordinary).auto_tables == 1 &&
                   diagnostics(edited).auto_tables == 1;
        }
    } user_pass_consumer_roots;

    class UserPassFeatureFamilies : public Test::Base {
    public:
        UserPassFeatureFamilies() : Test::Base("Model::Pass::FeatureFamilies") {}
        bool
        run() override {
            Gecode::Model model;
            const auto unused = model.bool_aux();
            const auto b = model.bool_var();
            const auto live = model.bool_aux();
            const auto x = model.int_var(0, 2);
            rel(model, x == 1);
            rel(model, b, IRT_EQ, 0);
            rel(model, Gecode::Model::BoolExpr(live) == !Gecode::Model::BoolExpr(b));
#ifdef GECODE_HAS_FLOAT_VARS
            const auto unused_float = model.float_aux(0, 1);
            const auto f = model.float_var(1, 1);
            const auto live_float = model.float_aux(1, 1);
            rel(model, abs(Gecode::Model::FloatExpr(f)) == Gecode::Model::FloatExpr(live_float));
#endif
#ifdef GECODE_HAS_SET_VARS
            const auto unused_set = model.set_aux(1, 1);
            const auto s = model.set_var(IntSet(1, 1), IntSet(1, 1), 1, 1);
            const auto live_set = model.set_aux(IntSet(1, 1), IntSet(1, 1), 1, 1);
            rel(model,
                (Gecode::Model::SetExpr(s) | Gecode::Model::SetExpr(IntSet())) == Gecode::Model::SetExpr(live_set));
#endif
            ModelCompileOptions options;
            model_add_pass(options, "test/family-compaction", ModelPassPlacement::before("graph-legalization"),
                           [&](ModelPassContext& context) {
                               context.remove_bool_aux(0);
#ifdef GECODE_HAS_FLOAT_VARS
                               context.remove_float_aux(0);
#endif
#ifdef GECODE_HAS_SET_VARS
                               context.remove_set_aux(0);
#endif
                           });
            model_add_pass(
                options, "test/family-adapters", ModelPassPlacement::after("graph-legalization"),
                [&](ModelPassContext& context) {
                    try {
                        (void)context.bool_expr(unused);
                        throw std::logic_error("removed Boolean accepted");
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                    const auto integer = context.int_expr(x);
                    const auto boolean = context.bool_expr(b), auxiliary = context.bool_expr(live);
#ifdef GECODE_HAS_FLOAT_VARS
                    try {
                        (void)context.float_expr(unused_float);
                        throw std::logic_error("removed float accepted");
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                    const auto floating = context.float_expr(f), float_auxiliary = context.float_expr(live_float);
#endif
#ifdef GECODE_HAS_SET_VARS
                    try {
                        (void)context.set_expr(unused_set);
                        throw std::logic_error("removed set accepted");
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                    const auto set = context.set_expr(s), set_auxiliary = context.set_expr(live_set);
#endif
                    context.replace(ModelSupport::int_linears(context)[0].operation, [=](Gecode::Model& builder) {
                        rel(builder, integer == 1);
                        rel(builder, boolean || auxiliary);
#ifdef GECODE_HAS_FLOAT_VARS
                        rel(builder, floating == float_auxiliary);
#endif
#ifdef GECODE_HAS_SET_VARS
                        rel(builder, set == set_auxiliary);
#endif
                    });
                });
            auto root = model.compile(options).root();
            if (root->status() == SS_FAILED || root->var(x).val() != 1 || root->var(b).val() != 0)
                return false;
#ifdef GECODE_HAS_FLOAT_VARS
            if (root->var(f).min() != 1 || root->var(f).max() != 1)
                return false;
#endif
#ifdef GECODE_HAS_SET_VARS
            if (root->var(s).glb_size() != 1 || root->var(s).lub_size() != 1)
                return false;
#endif
            return true;
        }
    } user_pass_feature_families;

    /// A user pass cannot alias the length of an open list
    class UserPassOpenListLength : public Test::Base {
    public:
        UserPassOpenListLength() : Test::Base("Model::Pass::OpenListLength") {}
        bool
        run() override {
            Gecode::Model model;
            const OpenIntRefList list = model.open_int_list(IntSet(0, 2), 2);
            const IntRef other = model.int_var(0, 2);
            distinct(model, list);
            rel(model, other == list.length());
            int rejected = 0;
            for (const bool length_first : {true, false}) {
                ModelCompileOptions options(ModelCompileLevel::Basic);
                model_add_pass(options, "test/alias-length", ModelPassPlacement::before("aliasing"),
                               [length_first](ModelPassContext& context) {
                                   if (length_first)
                                       context.alias_int(0, 1);
                                   else
                                       context.alias_int(1, 0);
                               });
                try {
                    (void)model.compile(options);
                } catch (const ModelInvalidArgument&) {
                    rejected++;
                }
            }
            const std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Full).root();
            return rejected == 2 && root->status() != SS_FAILED &&
                   root->var(list.length()).varimp() == root->var(list).length().varimp();
        }
    } user_pass_open_list_length;

    /// A user pass cannot alias the result of an open-list minimum
    class UserPassOpenListResult : public Test::Base {
    public:
        UserPassOpenListResult() : Test::Base("Model::Pass::OpenListResult") {}
        bool
        run() override {
            Gecode::Model model;
            const OpenIntRefList list = model.open_int_list(IntSet(0, 2), 2);
            const IntRef result = model.int_var(0, 2);
            const IntRef other = model.int_var(0, 2);
            min(model, list, result);
            rel(model, other == result);
            rel(model, list.length() == 2);
            int rejected = 0;
            for (const bool result_first : {true, false}) {
                ModelCompileOptions options(ModelCompileLevel::Basic);
                model_add_pass(options, "test/alias-result", ModelPassPlacement::before("aliasing"),
                               [result_first](ModelPassContext& context) {
                                   if (result_first)
                                       context.alias_int(1, 2);
                                   else
                                       context.alias_int(2, 1);
                               });
                try {
                    (void)model.compile(options);
                } catch (const ModelInvalidArgument&) {
                    rejected++;
                }
            }
            const std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Full).root();
            root->var(list).materialize(*root, 2);
            if (root->status() == SS_FAILED)
                return false;
            rel(*root, root->var(list)[0], IRT_EQ, 2);
            rel(*root, root->var(list)[1], IRT_EQ, 1);
            return rejected == 2 && root->status() != SS_FAILED && root->var(result).assigned() &&
                   root->var(result).val() == 1 && root->var(other).assigned() && root->var(other).val() == 1;
        }
    } user_pass_open_list_result;

}} // namespace Test::Model

// STATISTICS: test-model
