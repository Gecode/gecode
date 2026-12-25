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
#include <gecode/model.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/print.hh>
#include <gecode/search.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <cstddef>
#include <initializer_list>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::ModelPrint {

    using namespace Gecode;
    using ModelSupport::Inspector;
    using ModelSupport::solution_count;

    /// Return the text that print() writes for \a model.
    template <class M>
    static std::string
    printed(const M& model) {
        std::ostringstream out;
        print(out, model);
        return out.str();
    }

    /// Check that \a text contains each of \a parts, and log it otherwise.
    static bool
    contains_all(const std::string& text, std::initializer_list<const char*> parts) {
        for (const char* part : parts)
            if (!text.contains(part)) {
                olog << ind(2) << "missing \"" << part << "\" in:\n" << text;
                return false;
            }
        return true;
    }

    /*
     * Builders whose models differ only in the constant c, so that their
     * printed texts must differ in it.
     */
    static void
    constant_regular(Gecode::Model& m, int c) {
        const auto x = m.int_vars(2, 1, 2);
        regular(m, {x[0], x[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet(c, c));
    }
    static void
    constant_table(Gecode::Model& m, int c) {
        const auto x = m.int_vars(2, 0, 3);
        TupleSet tuples(2);
        tuples.add(IntArgs({0, c})).add(IntArgs({2, 2})).finalize();
        extensional(m, {x[0], x[1]}, tuples);
    }
    static void
    constant_weighted_tree(Gecode::Model& m, int c) {
        const auto e = m.bool_vars(1);
        const IntRef w = m.int_var(0, 9);
        weighted_spanning_tree(m, 2, IntArgs({0}), IntArgs({1}), IntArgs({c}), {e[0]}, w);
    }

    /// Models that differ only in one constant print differently.
    class PrintConstants : public Test::Base {
    public:
        PrintConstants() : Test::Base("Model::Print::Constants") {}
        bool
        run() override {
            for (void (*build)(Gecode::Model&, int) : {constant_regular, constant_table, constant_weighted_tree}) {
                Gecode::Model first, second;
                build(first, 1);
                build(second, 2);
                if (printed(first) == printed(second)) {
                    olog << ind(2) << "constant not printed in:\n" << printed(first);
                    return false;
                }
            }
            return true;
        }
    } print_constants;

    /// Return whether \a text has the heading and the sections of a model.
    static bool
    has_model_sections(const std::string& text) {
        return contains_all(text,
                            {"model: ", "\nvariables:", "\noperations:", "\nobjective:", "\noutput:", "\nrelax:"});
    }

    /// Heading, variables, objective, output and relaxation sections.
    class Sections : public Test::Base {
    public:
        Sections() : Test::Base("Model::Print::Sections") {}
        bool
        run() override {
            if (!has_model_sections(printed(Gecode::Model())))
                return false;
            Gecode::Model m;
            const auto x = m.int_vars(3, 0, 3);
            const IntRef y = m.int_var(-2, 9);
            const BoolRef b = m.bool_var();
            dom(m, y, IntSet(IntArgs({-2, 4, 9})));
            rel(m, x[0] + x[1] == b);
            minimize(m, x[0] + 2 * x[1]);
            output_text(m, "v=\t");
            output(m, y);
            restart_relax(m, {x[0]});
#ifdef GECODE_HAS_SET_VARS
            const SetRef set = m.set_var(IntSet(1, 1), IntSet(1, 4), 2, 3);
            output(m, set);
#endif
            const std::string text = printed(m);
#ifdef GECODE_HAS_SET_VARS
            if (!contains_all(text, {"{1}..{1..4} card 2..3"}))
                return false;
#endif
            if (!has_model_sections(text) || text.contains(": none\n")) {
                olog << ind(2) << "empty section in:\n" << text;
                return false;
            }
            const CompiledModel compiled = m.compile(ModelCompileLevel::Direct);
            return contains_all(printed(compiled), {"compiled model ", "\npasses:", "\nviews:", "\nobjective:"});
        }
    } sections;

    /// Lexicographic, float and custom objectives.
    class Objectives : public Test::Base {
    public:
        Objectives() : Test::Base("Model::Print::Objectives") {}
        bool
        run() override {
            Gecode::Model lex;
            const auto x = lex.int_vars(2, 0, 3);
            maximize(lex, std::vector<Gecode::Model::IntExpr>{x[0], x[1] + 1});
            if (!contains_all(printed(lex), {"\nobjective: maximize lex i0, i1 + 1\n"}))
                return false;
            Gecode::Model custom;
            const IntRef c = custom.int_var(0, 3);
            ModelDependencies dependencies;
            dependencies.integers = {c};
            custom_objective(
                custom, dependencies, [](ModelObjectivePruneContext&, const ModelObjectiveReadContext&) {},
                [](const ModelObjectiveReadContext&, const ModelObjectiveReadContext&) {
                    return SpaceComparison::Equivalent;
                });
            if (!contains_all(printed(custom), {"\nobjective: custom deps=[i0]\n"}))
                return false;
#ifdef GECODE_HAS_FLOAT_VARS
            Gecode::Model floating;
            const FloatRef f = floating.float_var(0, 1);
            minimize(floating, f);
            if (!contains_all(printed(floating), {"\n  f0 in [0, 1]\n", "\nobjective: minimize f0\n"}))
                // NOLINTNEXTLINE(readability-simplify-boolean-expr): the checks above depend on the configuration
                return false;
#endif
            return true;
        }
    } objectives;

    /// Affine operands of products and quotients keep their parentheses.
    class Precedence : public Test::Base {
    public:
        Precedence() : Test::Base("Model::Print::Precedence") {}
        bool
        run() override {
            Gecode::Model m;
            const auto x = m.int_vars(3, 1, 4);
            // Only the printed definitions are checked, not their handles.
            static_cast<void>(expr(m, (x[0] + x[1]) * x[2]));
            static_cast<void>(expr(m, x[0] / (x[1] + x[2])));
            static_cast<void>(expr(m, (x[0] + 1) * x[1]));
            static_cast<void>(expr(m, x[0] % (2 * x[1])));
            if (!contains_all(printed(m), {"i3 = ((i0 + i1) * i2)\n", "i4 = (i0 / (i1 + i2))\n",
                                           "i5 = ((i0 + 1) * i1)\n", "i6 = (i0 % (2*i1))\n"}))
                return false;
#ifdef GECODE_HAS_FLOAT_VARS
            Gecode::Model floating;
            const FloatRef f = floating.float_var(1, 2), g = floating.float_var(1, 2), h = floating.float_var(1, 2);
            static_cast<void>(expr(floating, (f + g) * h));
            static_cast<void>(expr(floating, f / (g + h)));
            if (!contains_all(printed(floating), {"f3 = ((f0 + f1) * f2)\n", "f4 = (f0 / (f1 + f2))\n"}))
                // NOLINTNEXTLINE(readability-simplify-boolean-expr): the checks above depend on the configuration
                return false;
#endif
            return true;
        }
    } precedence;

    /// Branchings print their functions, last conflicts, assignments and
    /// symmetries.
    class PrintBranch : public Test::Base {
    public:
        PrintBranch() : Test::Base("Model::Print::Branch") {}
        bool
        run() override {
            Gecode::Model m;
            const auto x = m.int_vars(4, 0, 3);
            const auto b = m.bool_vars(2);
            const IntSolutionValues sv(4);
            branch(m, x, INT_VAR_MERIT_MAX([](const Space&, IntVar v, int) { return static_cast<double>(v.size()); }),
                   INT_VAL([](const Space&, IntVar v, int) { return v.min(); }), nullptr,
                   [](const Space&, const Brancher&, unsigned int, IntVar, int, const int&, std::ostream&) {});
            branch(m, x, INT_VAR_LAST_CONFLICT(2, INT_VAR_SIZE_MIN()), INT_VAL_SOLUTION(sv, INT_VAL_MIN()));
            assign(m, b, BOOL_VAR_DEGREE_MAX(), BOOL_ASSIGN_MAX());
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN(),
                   {variable_symmetry(Gecode::Model::IntExprArgs({x[2], x[0]})), variable_sequence_symmetry(x, 2),
                    values_reflect(x[0]), value_symmetry(IntSet({0, 2})),
                    value_sequence_symmetry(IntArgs({0, 1, 1, 0}), 2)});
            return contains_all(printed(m), {"functions=", "lc=", "assign=", "symmetries="});
        }
    } print_branch;

    /// Long lists, expression trees and output text are truncated.
    class Truncation : public Test::Base {
    public:
        Truncation() : Test::Base("Model::Print::Truncation") {}
        bool
        run() override {
            Gecode::Model m;
            const auto x = m.int_vars(40, 0, 3);
            Gecode::Model::IntExpr product = x[0];
            for (int i = 1; i < 400; i++)
                product = product * x[i % 40];
            static_cast<void>(expr(m, product)); // only the definition is printed
            TupleSet tuples(2);
            for (int i = 0; i < 23; ++i)
                tuples.add(IntArgs({i, i}));
            tuples.finalize();
            extensional(m, {x[0], x[1]}, tuples);
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN(),
                   {value_sequence_symmetry(IntArgs::create(1000, 0, 1), 500), variable_symmetry(x)});
            output(m, m.matrix(x, 8, 5));
            output_text(m, std::string(500, 'z'));
            const std::string text = printed(m);
            if (!contains_all(text, {"(23 total)", "(40 total)", "(1000 total)"}))
                return false;
            std::istringstream lines(text);
            std::string line;
            while (std::getline(lines, line))
                if (line.size() > 1000) {
                    olog << ind(2) << "line of " << line.size() << " characters\n";
                    return false;
                }
            return true;
        }
    } truncation;

    /// Build a model that holds every callback kind and counts their calls.
    static void
    post_callbacks(Gecode::Model& m, const std::shared_ptr<unsigned int>& calls) {
        const IntRef x = m.int_var(0, 3);
        const BoolRef b = m.bool_var();
        post(m, "watch", {{x}, {b}}, ModelPropagatorCallback([calls](ModelPropagatorContext&) { ++*calls; }));
        branch(m, "pick", {{x}}, ModelBrancherCallback([calls](ModelBrancherContext&) { ++*calls; }));
        ModelDependencies dependencies;
        dependencies.integers = {x};
        custom_objective(
            m, dependencies, [calls](ModelObjectivePruneContext&, const ModelObjectiveReadContext&) { ++*calls; },
            [calls](const ModelObjectiveReadContext&, const ModelObjectiveReadContext&) {
                ++*calls;
                return SpaceComparison::Equivalent;
            });
        output_callback(m, "show", {{x}, {b}}, [calls](ModelOutputContext&) { ++*calls; });
    }

    /// Printing runs no callback and leaves the model unchanged.
    class Immutable : public Test::Base {
    public:
        Immutable() : Test::Base("Model::Print::Immutable") {}
        bool
        run() override {
            const auto calls = std::make_shared<unsigned int>(0);
            Gecode::Model m;
            post_callbacks(m, calls);
            const auto x = m.int_vars(2, 0, 3);
            rel(m, x[0] * x[1] <= 2);
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
            const auto revision = Inspector::revision(m);
            const auto identity = Inspector::identity(m);
            const auto operations = ModelDetail::Access::store(m)->operations.size();
            const std::string first = printed(m);
            if (printed(m) != first || Inspector::revision(m) != revision || Inspector::identity(m) != identity ||
                ModelDetail::Access::store(m)->operations.size() != operations || *calls != 0)
                return false;
            if (!contains_all(first, {"custom-propagator \"watch\" deps=[i0 b0]", "custom-brancher \"pick\" deps=[i0]",
                                      "objective: custom deps=[i0]", "callback \"show\" deps=[i0 b0]"}))
                return false;
            const CompiledModel compiled = m.compile(ModelCompileLevel::Basic);
            const unsigned int after_compile = *calls;
            const std::string text = printed(compiled);
            return printed(compiled) == text && *calls == after_compile && Inspector::revision(m) == revision;
        }
    } immutable;

    /// Empty, moved-from and consumed models cannot print.
    class InvalidState : public Test::Base {
    public:
        InvalidState() : Test::Base("Model::Print::InvalidState") {}
        /// Return whether printing \a model throws ModelInvalidState.
        template <class M>
        static bool
        rejects(const M& model) {
            try {
                printed(model);
            } catch (const ModelInvalidState&) {
                return true;
            }
            return false;
        }
        bool
        run() override {
            Gecode::Model moved;
            static_cast<void>(moved.int_var(0, 1)); // a nonempty model
            Gecode::Model target(std::move(moved));
            Gecode::Model consumed;
            static_cast<void>(consumed.int_var(0, 1)); // a nonempty model
            const CompiledModel compiled = std::move(consumed).compile();
            // The test checks the moved-from state.
            // NOLINTNEXTLINE(bugprone-use-after-move)
            return rejects(moved) && rejects(consumed) && rejects(CompiledModel()) && !rejects(target) &&
                   !rejects(compiled);
        }
    } invalid_state;

    /// The dumps that compiling \a model with \a options writes.
    static std::string
    dumped(const Gecode::Model& model, ModelCompileOptions options, const std::string& key) {
        std::ostringstream out;
        model_dump_pass(options, key, out);
        (void)model.compile(options);
        return out.str();
    }

    /// Return the number of times \a part occurs in \a text.
    static std::size_t
    occurrences(const std::string& text, const std::string& part) {
        std::size_t count = 0;
        for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size()))
            count++;
        return count;
    }

    /// The two dumps of one pass, split at their headings.
    struct DumpParts {
        std::string before, after;
    };

    /**
     * Split \a text into the dumps before and after pass \a key. Return
     * false, logging \a text, unless \a text is exactly the before dump
     * followed by the after dump, each with one heading.
     */
    static bool
    split_dump(const std::string& text, const std::string& key, DumpParts& parts) {
        const std::string before = "model before pass " + key + ": ";
        const std::string after = "model after pass " + key + ": ";
        const std::size_t middle = text.find(after);
        if (!text.starts_with(before) || middle == std::string::npos || occurrences(text, before) != 1 ||
            occurrences(text, after) != 1 || occurrences(text, "model before pass ") != 1 ||
            occurrences(text, "model after pass ") != 1) {
            olog << ind(2) << "no single dump around " << key << " in:\n" << text;
            return false;
        }
        parts.before = text.substr(0, middle);
        parts.after = text.substr(middle);
        return true;
    }

    /// A small model with an equality for aliasing and a raw expression.
    static Gecode::Model
    dump_model() {
        Gecode::Model m;
        const auto x = m.int_vars(3, 0, 3);
        rel(m, x[0] == x[1]);
        rel(m, x[0] * x[2] <= 4);
        branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
        return m;
    }

    /// Compile options at \a level.
    static ModelCompileOptions
    at_level(ModelCompileLevel level) {
        ModelCompileOptions options;
        options.level = level;
        return options;
    }

    /// The dumps around expression legalization show the raw expression
    /// before and its legalized records after.
    class DumpLegalization : public Test::Base {
    public:
        DumpLegalization() : Test::Base("Model::Print::Dump::Legalization") {}
        bool
        run() override {
            const Gecode::Model m = dump_model();
            DumpParts parts;
            if (!split_dump(dumped(m, at_level(ModelCompileLevel::Direct), "expression-legalization"),
                            "expression-legalization", parts))
                return false;
            if (!contains_all(parts.before, {"int-expr", "3 int, 0 bool, "}) ||
                !contains_all(parts.after, {"int-arithmetic.times"}) || parts.after.contains("int-expr")) {
                olog << ind(2) << "after:\n" << parts.after;
                return false;
            }
            return true;
        }
    } dump_legalization;

    /// A dump at a fused Basic pass shows that pass alone and keeps the
    /// solutions of the compiled model.
    class DumpBasic : public Test::Base {
    public:
        DumpBasic() : Test::Base("Model::Print::Dump::Basic") {}
        bool
        run() override {
            const Gecode::Model m = dump_model();
            const ModelCompileOptions options = at_level(ModelCompileLevel::Basic);
            DumpParts parts;
            if (!split_dump(dumped(m, options, "aliasing"), "aliasing", parts))
                return false;
            // Normalization has run before the dump; aliasing then merges the
            // equal pair, which removes their equality.
            const char* equality = "linear [1*i0 -1*i1] == 0";
            if (!contains_all(parts.before, {equality}) || parts.after.contains(equality) ||
                occurrences(parts.after, "\n  #") >= occurrences(parts.before, "\n  #")) {
                olog << ind(2) << "aliasing did not remove the equality:\n" << parts.after;
                return false;
            }
            std::ostringstream out;
            ModelCompileOptions dumping = options;
            model_dump_pass(dumping, "aliasing", out);
            const unsigned int with_dump = solution_count(m.compile(dumping));
            const unsigned int without_dump = solution_count(m.compile(options));
            if (with_dump != without_dump || with_dump == 0) {
                olog << ind(2) << with_dump << " solutions with the dump, " << without_dump << " without\n";
                return false;
            }
            for (const char* key : {"normalization", "liveness"}) {
                if (!split_dump(dumped(m, options, key), key, parts))
                    return false;
            }
            return true;
        }
    } dump_basic;

    /// A registered local pass and a replaced built-in are dump points.
    class DumpLocalPass : public Test::Base {
    public:
        DumpLocalPass() : Test::Base("Model::Print::Dump::LocalPass") {}
        bool
        run() override {
            const Gecode::Model m = dump_model();
            unsigned int calls = 0;
            ModelCompileOptions local = at_level(ModelCompileLevel::Basic);
            model_add_pass(local, "test/probe", ModelPassPlacement::after("aliasing"),
                           [&calls](ModelPassContext&) { calls++; });
            DumpParts parts;
            if (!split_dump(dumped(m, local, "test/probe"), "test/probe", parts) || calls != 1 ||
                parts.before.substr(parts.before.find(':')) != parts.after.substr(parts.after.find(':')))
                return false;
            ModelCompileOptions replaced = at_level(ModelCompileLevel::Basic);
            model_replace_pass(replaced, "aliasing", [](ModelPassContext& context) { context.run_builtin(); });
            if (!split_dump(dumped(m, replaced, "aliasing"), "aliasing", parts))
                return false;
            std::ostringstream out;
            model_dump_pass(replaced, "aliasing", out);
            return solution_count(m.compile(replaced)) == solution_count(m.compile(ModelCompileLevel::Basic));
        }
    } dump_local_pass;

    /// Unknown and disabled dump passes are rejected before the model is
    /// taken, and the dump request belongs to the options.
    class DumpOptions : public Test::Base {
    public:
        DumpOptions() : Test::Base("Model::Print::Dump::Options") {}
        /// Return whether compiling \a m with a dump of \a key in \a options
        /// throws ModelInvalidArgument, from both compile overloads and from
        /// model_compile_pipeline, while \a m stays intact and nothing is
        /// written.
        static bool
        rejects(Gecode::Model& m, ModelCompileOptions options, const std::string& key) {
            std::ostringstream out;
            model_dump_pass(options, key, out);
            unsigned int thrown = 0;
            try {
                (void)model_compile_pipeline(options);
            } catch (const ModelInvalidArgument&) {
                thrown++;
            }
            try {
                (void)m.compile(options);
            } catch (const ModelInvalidArgument&) {
                thrown++;
            }
            try {
                (void)std::move(m).compile(options);
            } catch (const ModelInvalidArgument&) {
                thrown++;
            }
            // The test checks the moved-from state.
            // NOLINTNEXTLINE(bugprone-use-after-move)
            return thrown == 3 && out.str().empty() && printed(m).starts_with("model: 3 int");
        }
        bool
        run() override {
            Gecode::Model m = dump_model();
            ModelCompileOptions local = at_level(ModelCompileLevel::Basic);
            model_add_pass(local, "test/probe", ModelPassPlacement::after("aliasing"), [](ModelPassContext&) {});
            local.disable_passes = {"test/probe"};
            if (!rejects(m, at_level(ModelCompileLevel::Basic), "no-such-pass") ||
                !rejects(m, at_level(ModelCompileLevel::Basic), "cse") || !rejects(m, local, "test/probe"))
                return false;
            ModelCompileOptions options;
            if (!ModelSupport::rejects<ModelInvalidArgument>(m, [&] { model_dump_pass(options, "", std::cout); }))
                return false;
            // A later request replaces an earlier one, and copies keep it.
            std::ostringstream first, second;
            model_dump_pass(options, "aliasing", first);
            model_dump_pass(options, "liveness", second);
            const ModelCompileOptions copy = options;
            (void)std::move(m).compile(copy);
            DumpParts parts;
            return first.str().empty() && split_dump(second.str(), "liveness", parts);
        }
    } dump_options;

    /// Return the domain 0..1 for every position
    static IntSet
    unit_position_domain(int) {
        return IntSet(0, 1);
    }

    /// Return a Boolean variable for every position
    static BoolVar
    bool_position(Space& home, int) {
        return BoolVar(home, 0, 1);
    }

    /// Labels of the open-list constructor forms, postings and outputs
    class OpenListLabels : public Test::Base {
    public:
        OpenListLabels() : Test::Base("Model::Print::OpenListLabels") {}
        bool
        run() override {
            Gecode::Model m;
            const OpenIntRefList x = m.open_int_list(IntSet(0, 2), 3);
            (void)m.open_int_list(4);
            (void)m.open_int_list(OpenIntVarList::Domain(&unit_position_domain), 2);
            (void)m.open_int_list([](Space& home, int) { return IntVar(home, 0, 1); }, 2);
            const OpenBoolRefList b = m.open_bool_list(3);
            (void)m.open_bool_list(OpenBoolVarList::Factory(&bool_position), [](Space&, OpenBoolVarList, int) {}, 2);
            const IntRef y = m.int_var(0, 2);
            rel(m, x, IRT_LQ);
            precede(m, x, 0, 1);
            precede(m, x, IntArgs({0, 1, 2}), IPL_DOM);
            sequence(m, x, IntSet(1, 2), 2, 0, 1);
            sliding_sum(m, x, 2, 1, 3);
            min(m, x, y);
            max(m, x, y);
            branch(m, x);
            extensional(m, b, DFA(0, {{0, 0, 0}, {0, 1, 0}}, {0}));
            branch(m, b, BOOL_VAR_NONE(), BOOL_VAL_MAX());
            output(m, b);
            return contains_all(printed(m),
                                {" 4 open-int-list, 2 open-bool-list", "\n  list2 domain-function", "\n  list3 factory",
                                 "\n  list5 bool factory", " transition\n", "list0 rel", "list0 precede",
                                 "list0 sequence", "list0 sliding-sum", "list0 min", "list0 max", "list0 branch",
                                 "list4 extensional", "list4 branch", "open-bool-list list4"});
        }
    } open_list_labels;

} // namespace Test::ModelPrint

// STATISTICS: test-model-print
