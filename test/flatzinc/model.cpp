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

#include "test/test.hh"

#include <gecode/flatzinc.hh>
#include <gecode/model/driver.hh>
#include <gecode/model/records/set.hh>

// The branch-plugin tests prepare plugins through the FlatZinc internals.
#define GECODE_TEST_MODEL_SUPPORT_FLATZINC
#include "test/model/support.hh"

#include <algorithm>
#include <array>
#include <memory>
#include <optional>
#include <cstdlib>
#include <exception>
#include <functional>
#include <set>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::FlatZinc { namespace {

    const char* tracer = "predicate all_different_int(array [int] of var int: x);\n"
                         "var 1..3: x :: output_var;\n"
                         "var 1..3: y :: output_var;\n"
                         "var 1..3: z :: output_var;\n"
                         "var int: alias :: output_var = x;\n"
                         "var bool: b :: output_var;\n"
                         "constraint all_different_int([x,y,z]);\n"
                         "solve :: seq_search([\n"
                         "  int_search([x,y,z],input_order,indomain_min,complete),\n"
                         "  bool_search([b],input_order,indomain_min,complete)\n"
                         "]) satisfy;\n";

    const char* regular_tracer = "predicate gecode_regular(array[int] of var int: x, int: Q, int: S, "
                                 "array[int] of int: d, int: q0, set of int: F);\n"
                                 "array[1..3] of var 1..2: x :: output_array([1..3]);\n"
                                 "constraint gecode_regular(x,2,2,[1,2,2,1],1,{1}) :: domain;\n"
                                 "solve :: int_search(x,input_order,indomain_min,complete) satisfy;\n";

    /// Which statistics without_statistics keeps
    enum class KeptStatistics { None, Search };

    /// Whether \a line is a timing or propagation statistic, which can
    /// differ between equal runs
    bool
    varying_statistic(const std::string& line) {
        for (const char* name : {"initTime=", "solveTime=", "propagators=", "propagations="})
            if (line.starts_with(std::string("%%%mzn-stat: ") + name))
                return true;
        return false;
    }

    /// \a output without the pipeline line and the statistics, except the
    /// search statistics under KeptStatistics::Search
    std::string
    without_statistics(const std::string& output, KeptStatistics kept = KeptStatistics::None) {
        std::istringstream input(output);
        std::ostringstream normalized;
        std::string line;
        while (std::getline(input, line))
            if (!line.starts_with("%%%mzn-model-pipeline:") &&
                !(line.starts_with("%%%mzn-stat") && (kept == KeptStatistics::None || varying_statistic(line))))
                normalized << line << '\n';
        return normalized.str();
    }

    /// The solution blocks and the trailing status lines of a run
    struct SolutionLog {
        std::vector<std::string> solutions;
        std::string status;
    };

    /// The solutions and status of \a output, without statistics, the
    /// pipeline or blank lines
    SolutionLog
    solution_log(const std::string& output) {
        std::istringstream input(output);
        SolutionLog log;
        std::string block;
        std::string line;
        while (std::getline(input, line)) {
            if (line.empty() || line.starts_with("%%%mzn-stat") || line.starts_with("%%%mzn-model-pipeline:"))
                continue;
            if (line == "----------") {
                log.solutions.push_back(block);
                block.clear();
            } else {
                block += line + '\n';
            }
        }
        log.status = block;
        return log;
    }

    /// The text of \a log, keeping only the first and last solution and the
    /// solution count when there are more than two solutions
    std::string
    summary_text(const SolutionLog& log) {
        const std::string separator = "----------\n";
        std::string text;
        if (log.solutions.size() > 2) {
            text = log.solutions.front() + separator + "% " + std::to_string(log.solutions.size()) + " solutions\n" +
                   log.solutions.back() + separator;
        } else {
            for (const std::string& solution : log.solutions)
                text += solution + separator;
        }
        return text + log.status;
    }

    /// The summarized solutions and status of \a output, in output order
    std::string
    solution_summary(const std::string& output) {
        return summary_text(solution_log(output));
    }

    /// The summarized solutions and status of \a output, in sorted order
    std::string
    sorted_solution_summary(const std::string& output) {
        SolutionLog log = solution_log(output);
        std::ranges::sort(log.solutions);
        return summary_text(log);
    }

    /// All solutions of \a output in sorted order, then its status
    std::string
    canonical_solution_multiset(const std::string& output) {
        SolutionLog log = solution_log(output);
        std::ranges::sort(log.solutions);
        std::string text;
        for (const std::string& solution : log.solutions)
            text += solution + "----------\n";
        return text + log.status;
    }

    /// Whether \a output completes and its last solution starts with \a prefix
    bool
    has_last_solution_prefix(const std::string& output, const std::string& prefix) {
        const SolutionLog log = solution_log(output);
        return log.status == "==========\n" && !log.solutions.empty() && log.solutions.back().starts_with(prefix);
    }

    bool
    has_stat(const std::string& output, const char* name, unsigned int value) {
        return output.contains(std::string("%%%mzn-stat: ") + name + "=" + std::to_string(value) + "\n");
    }

    std::string
    relation_source(const char* predicate, const char* left, const char* right, const char* annotation = nullptr) {
        std::ostringstream source;
        source << "var 0..2: x :: output_var;\n"
               << "var 0..2: y :: output_var;\n"
               << "constraint " << predicate << "(" << left << "," << right << ")";
        if (annotation != nullptr)
            source << " :: " << annotation;
        source << ";\n"
               << "solve :: int_search([x,y],input_order,indomain_min,complete) "
                  "satisfy;\n";
        return source.str();
    }

    std::string
    linear_source(const char* predicate, const char* annotation = nullptr) {
        std::ostringstream source;
        source << "var 0..2: x :: output_var;\n"
               << "var 0..2: y :: output_var;\n"
               << "var 0..2: z :: output_var;\n"
               << "var int: alias :: output_var = x;\n"
               << "constraint " << predicate << "([1,-1,0,2,-2,1,-1,1],[x,y,z,x,x,alias,y,0],0)";
        if (annotation != nullptr)
            source << " :: " << annotation;
        source << ";\n"
               << "solve :: int_search([x,y,z],input_order,indomain_min,complete) "
                  "satisfy;\n";
        return source.str();
    }

    struct RunResult {
        std::string output;
        std::string repeated_output;
        std::string errors;
        std::vector<std::string> pipeline;
        std::vector<Gecode::ModelVariableGroup> variable_groups;
        std::uint32_t distinct_clique_min_size = 0;
        std::size_t compiled_set_vars = 0;
    };

#ifdef GECODE_HAS_QT
    // FlatZinc identifiers cannot contain paths. Use the built module directly
    // after parsing, so the test does not depend on Qt's ambient search path.
    void
    resolve_plugin_fixture(Gecode::FlatZinc::AST::Node* node) {
        using namespace Gecode::FlatZinc;
        if (auto* call = dynamic_cast<AST::Call*>(node)) {
            if (call->id == "myplugin")
                call->id = GECODE_TEST_BRANCH_PLUGIN;
            if (call->id == "incompatible_plugin")
                call->id = GECODE_TEST_INCOMPATIBLE_PLUGIN;
            resolve_plugin_fixture(call->args);
        } else if (auto* array = dynamic_cast<AST::Array*>(node)) {
            for (AST::Node* child : array->a)
                resolve_plugin_fixture(child);
        }
    }
#endif

    /// Parse the command line \a arguments into \a options
    void
    parse_options(Gecode::FlatZinc::FlatZincOptions& options, std::vector<std::string> arguments) {
        std::vector<char*> argv;
        argv.reserve(arguments.size());
        for (std::string& argument : arguments)
            argv.push_back(argument.data());
        int argc = static_cast<int>(argv.size());
        options.parse(argc, argv.data());
    }

    /// The Model route space that parsing \a source gives, or nullptr with
    /// the parse errors in \a errors
    std::unique_ptr<Gecode::FlatZinc::FlatZincSpace>
    parse_route(const char* source, Gecode::Rnd& random, Gecode::ModelCompileOptions compile_options,
                Gecode::FlatZinc::Printer& printer, std::ostream& errors) {
        auto target = std::make_unique<Gecode::FlatZinc::FlatZincSpace>(random);
        target->select_model_route(std::move(compile_options));
        std::istringstream input(source);
        std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> root(
            Gecode::FlatZinc::parse(input, printer, errors, target.get(), random));
        if (root)
            (void)target.release();
        return root;
    }

    RunResult
    run_route(const char* source, Gecode::ModelCompileLevel level, const std::vector<std::string>& solve_options = {},
              bool repeat = false, bool inspect_groups = false, const Gecode::ModelRewritePass& first_pass = nullptr) {
        using namespace Gecode;
        Gecode::FlatZinc::FlatZincOptions options("Gecode/FlatZinc");
        std::vector<std::string> arguments{"fzn-gecode", "-s"};
        arguments.insert(arguments.end(), solve_options.begin(), solve_options.end());
        arguments.insert(arguments.end(), {"--model-pipeline", "--model-optimization",
                                           "O" + std::to_string(static_cast<unsigned int>(level))});
        parse_options(options, arguments);

        // Seed like fzn-gecode, so restart randomness follows -r.
        Rnd random = options.rnd();
        auto compile_options = options.model_compile_options();
        if (first_pass)
            model_add_pass(compile_options, "test/first", ModelPassPlacement::before("graph-legalization"), first_pass);
        Gecode::FlatZinc::Printer printer;
        std::ostringstream errors;
        std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> root =
            parse_route(source, random, std::move(compile_options), printer, errors);
        if (!root)
            throw Gecode::FlatZinc::Error("test", errors.str());
#ifdef GECODE_HAS_QT
        resolve_plugin_fixture(root->solve_annotations());
#endif
        root->create_branchers(printer, root->solve_annotations(), options, false, errors);
        RunResult result;
        result.errors = errors.str();
        result.pipeline = root->model_pipeline();
        if (inspect_groups)
            result.variable_groups = root->model_compiled().variable_groups();
        result.distinct_clique_min_size =
            Gecode::ModelDetail::distinct_clique_settings(options.model_compile_options()).min_size;
#ifdef GECODE_HAS_SET_VARS
        result.compiled_set_vars = root->model_compiled().set_var_count();
#endif
        Support::Timer timer;
        timer.start();
        std::ostringstream output;
        root->run(output, printer, options, timer);
        result.output = output.str();
        if (repeat) {
            Support::Timer repeated_timer;
            repeated_timer.start();
            std::ostringstream repeated;
            root->run(repeated, printer, options, repeated_timer);
            result.repeated_output = repeated.str();
        }
        return result;
    }

    /// Compile \a source on the Model route with the driver options
    /// \a solve_options and keep only its CompiledModel.
    Gecode::CompiledModel
    compile_model_route(const char* source, const std::vector<std::string>& solve_options = {}) {
        Gecode::FlatZinc::FlatZincOptions options("Gecode/FlatZinc");
        std::vector<std::string> arguments{"fzn-gecode", "--model-optimization", "O0"};
        arguments.insert(arguments.end(), solve_options.begin(), solve_options.end());
        parse_options(options, arguments);
        Gecode::Rnd random(0);
        Gecode::FlatZinc::Printer printer;
        std::ostringstream errors;
        std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> root =
            parse_route(source, random, options.model_compile_options(), printer, errors);
        if (!root)
            throw std::runtime_error("Model route parse failed: " + errors.str());
        root->create_branchers(printer, root->solve_annotations(), options, false, errors);
        return root->model_compiled();
    }

    /// The solutions of \a root in search order
    std::vector<std::unique_ptr<Gecode::ModelSpace>>
    route_solutions(std::unique_ptr<Gecode::ModelSpace> root) {
        Gecode::DFS<Gecode::ModelSpace> search(root.get());
        root.reset();
        std::vector<std::unique_ptr<Gecode::ModelSpace>> result;
        while (Gecode::ModelSpace* solution = search.next())
            result.emplace_back(solution);
        return result;
    }

    /// Whether comparing \a a with \a b is rejected
    bool
    compare_rejected(const Gecode::ModelSpace& a, const Gecode::ModelSpace& b) {
        try {
            (void)a.compare(b);
        } catch (const Gecode::ModelInvalidArgument&) {
            return true;
        }
        return false;
    }

    /// Integer objectives of a FlatZinc model compare and cut on the Model route
    class ModelIntegerObjectiveComparison : public Base {
    public:
        ModelIntegerObjectiveComparison() : Base("FlatZinc::Model::Objective::IntegerComparison") {}
        bool
        run() override {
            using namespace Gecode;
            const CompiledModel minimizing =
                compile_model_route("var 1..3: x :: output_var;\n"
                                    "solve :: int_search([x], input_order, indomain_max, complete) minimize x;\n");
            const CompiledModel maximizing =
                compile_model_route("var 1..3: x :: output_var;\n"
                                    "solve :: int_search([x], input_order, indomain_min, complete) maximize x;\n");
            const auto low = route_solutions(minimizing.root());
            const auto high = route_solutions(maximizing.root());
            if (low.size() != 3 || high.size() != 3 || low[0]->objective_value() != 3 ||
                low[2]->objective_value() != 1 || high[2]->objective_value() != 3 ||
                low[2]->compare(*low[1]) != SpaceComparison::Better ||
                low[1]->compare(*low[2]) != SpaceComparison::Worse ||
                low[1]->compare(*low[1]) != SpaceComparison::Equivalent ||
                high[2]->compare(*high[1]) != SpaceComparison::Better || !compare_rejected(*low[0], *high[0]))
                return false;
            // The cut by the incumbent x = 2 leaves x = 1, and by x = 1 nothing.
            std::unique_ptr<ModelSpace> cut = minimizing.root();
            cut->constrain(*low[1]);
            const auto improved = route_solutions(std::move(cut));
            if (improved.size() != 1 || improved[0]->objective_value() != 1)
                return false;
            cut = minimizing.root();
            cut->constrain(*low[2]);
            if (cut->status() != SS_FAILED)
                return false;
            const CompiledModel satisfying = compile_model_route("var 1..1: x :: output_var;\nsolve satisfy;\n");
            const auto any = route_solutions(satisfying.root());
            return any.size() == 1 && compare_rejected(*any[0], *any[0]);
        }
    } model_integer_objective_comparison;

#ifdef GECODE_HAS_FLOAT_VARS
    /// Float objectives of a FlatZinc model compare and cut with their steps
    /// on the Model route
    class ModelFloatObjectiveComparison : public Base {
        /// A model whose float objective x equals k, searched from \a first
        static Gecode::CompiledModel
        model(const char* sense, const char* first) {
            const std::string source = std::string("var 0..20: k :: output_var;\n"
                                                   "var 0.0..20.0: x;\n"
                                                   "constraint int2float(k, x);\n"
                                                   "solve :: int_search([k], input_order, ") +
                                       first + ", complete) " + sense + " x;\n";
            return compile_model_route(source.c_str());
        }
        /// A root of \a compiled with the driver steps \a step and \a rel_step
        static std::unique_ptr<Gecode::ModelSpace>
        root(const Gecode::CompiledModel& compiled, Gecode::FloatNum step, Gecode::FloatNum rel_step) {
            Gecode::Options options("FlatZincModelFloatObjective");
            options.step(step);
            options.rel_step(rel_step);
            return std::make_unique<Gecode::ModelScript>(options, compiled);
        }
        /// The first objective found after the cut by \a incumbent, or none
        static std::optional<double>
        first_after(const Gecode::CompiledModel& compiled, Gecode::FloatNum step, Gecode::FloatNum rel_step,
                    const Gecode::ModelSpace& incumbent) {
            std::unique_ptr<Gecode::ModelSpace> cut = root(compiled, step, rel_step);
            cut->constrain(incumbent);
            const auto found = route_solutions(std::move(cut));
            if (found.empty())
                return std::nullopt;
            return found[0]->float_objective_value().med();
        }

    public:
        ModelFloatObjectiveComparison() : Base("FlatZinc::Model::Objective::FloatComparison") {}
        bool
        run() override {
            using namespace Gecode;
            const CompiledModel minimizing = model("minimize", "indomain_max");
            const CompiledModel maximizing = model("maximize", "indomain_min");
            // Objectives 20 down to 0, and 0 up to 20; index 10 has objective 10.
            const auto low = route_solutions(root(minimizing, 0.0, 0.0));
            const auto high = route_solutions(root(maximizing, 0.0, 0.0));
            if (low.size() != 21 || high.size() != 21 || low[10]->float_objective_value().med() != 10.0 ||
                high[10]->float_objective_value().med() != 10.0 ||
                low[11]->compare(*low[10]) != SpaceComparison::Better ||
                low[10]->compare(*low[11]) != SpaceComparison::Worse ||
                low[10]->compare(*low[10]) != SpaceComparison::Equivalent ||
                high[11]->compare(*high[10]) != SpaceComparison::Better || !compare_rejected(*low[10], *high[10]))
                return false;
            // A candidate must improve on 10 by more than max(step, rel_step*10).
            if (first_after(minimizing, 0.0, 0.0, *low[10]) != 9.0 ||
                first_after(minimizing, 1.0, 0.0, *low[10]) != 8.0 ||
                first_after(minimizing, 0.0, 0.5, *low[10]) != 4.0 ||
                first_after(minimizing, 1.0, 0.375, *low[10]) != 6.0 ||
                first_after(minimizing, 1.0, 0.05, *low[10]) != 8.0 ||
                first_after(maximizing, 0.0, 0.0, *high[10]) != 11.0 ||
                first_after(maximizing, 1.0, 0.0, *high[10]) != 12.0 ||
                first_after(maximizing, 0.0, 0.5, *high[10]) != 16.0 ||
                first_after(minimizing, 0.0, 0.0, *low[20]).has_value())
                return false;
            // Spaces with different steps do not compare.
            const auto stepped = route_solutions(root(minimizing, 1.0, 0.0));
            const auto relative = route_solutions(root(minimizing, 0.0, 0.5));
            return stepped.size() == 21 && relative.size() == 21 && compare_rejected(*low[10], *stepped[10]) &&
                   compare_rejected(*low[10], *relative[10]) && compare_rejected(*stepped[10], *relative[10]);
        }
    } model_float_objective_comparison;
#endif

    /// Whether every compilation level runs \a source with \a options to
    /// the solution summary \a expected and the error output \a errors
    bool
    matches_expected_at_all_levels(const std::string& source, const std::string& expected,
                                   const std::vector<std::string>& options = {"-a"}, const std::string& errors = "") {
        for (unsigned int level = 0; level < 4; level++) {
            try {
                const RunResult modeled =
                    run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level), options);
                const std::string summary = solution_summary(modeled.output);
                if (summary != expected || modeled.errors != errors) {
                    olog << "O" << level << " of " << source << " gave\n" << modeled.errors << summary;
                    return false;
                }
            } catch (const Gecode::FlatZinc::Error& error) {
                olog << "O" << level << " of " << source << " failed: " << error.to_string() << '\n';
                return false;
            }
        }
        return true;
    }

    bool
    route_options_fail(const std::vector<std::string>& options, const std::string& expected) {
        try {
            (void)run_route(tracer, Gecode::ModelCompileLevel::Basic, options);
        } catch (const Gecode::FlatZinc::Error& error) {
            return error.to_string().contains(expected);
        } catch (const Gecode::ModelInvalidArgument& error) {
            return std::string(error.what()).contains(expected);
        }
        return false;
    }

    class ModelCompiledVariableGroups : public Base {
    public:
        ModelCompiledVariableGroups() : Base("FlatZinc::Model::CompiledVariableGroups") {}
        bool
        run() override {
            const char* source = "var 0..1: x :: output_var;"
                                 "var 1..1: y :: output_var;"
                                 "var int: alias = x;"
                                 "solve::seq_search(["
                                 "int_search([alias,y,alias],input_order,indomain_min,complete),"
                                 "int_search([x],input_order,indomain_min,complete)]) satisfy;";
            const RunResult modeled = run_route(source, Gecode::ModelCompileLevel::Basic, {}, false, true);
            if (!modeled.errors.empty() || modeled.variable_groups.size() != 2U ||
                modeled.variable_groups[0].name != "branch-int-0" ||
                modeled.variable_groups[1].name != "branch-int-1" ||
                modeled.variable_groups[0].type != Gecode::ModelVariableType::Integer ||
                modeled.variable_groups[0].source != Gecode::ModelVariableGroupSource::Branch ||
                modeled.variable_groups[0].variables.size() != 2U || modeled.variable_groups[0].variables[0] != 0U ||
                modeled.variable_groups[0].variables[1] != 1U || modeled.variable_groups[1].variables.size() != 1U ||
                modeled.variable_groups[1].variables[0] != 0U)
                return false;
            return solution_summary(modeled.output) == "x = 0;\ny = 1;\n----------\n";
        }
    } model_compiled_variable_groups;

    class ModelOrderRoute : public Base {
    public:
        ModelOrderRoute() : Base("FlatZinc::Model::OrderRoute") {}
        bool
        run() override {
            const char* source = "predicate array_int_lq(array[int] of var int:a,array[int] of var int:b);\n"
                                 "predicate decreasing_int(array[int] of var int:a);\n"
                                 "predicate sort(array[int] of var int:a,array[int] of var int:b);\n"
                                 "var 2..2:x1; var 1..1:x2; var 0..0:x3;\n"
                                 "array[1..3] of var 0..2:y::output_array([1..3]);\n"
                                 "constraint decreasing_int([x1,x2,x3]);\n"
                                 "constraint sort([x1,x2,x3],y); constraint array_int_lq(y,[x1,x2,x3]);\n"
                                 "solve satisfy;\n";
            return matches_expected_at_all_levels(source, "y = array1d(1..3, [0, 1, 2]);\n----------\n==========\n");
        }
    } model_order_route;

    /// Solutions print the output variables declared after the defined pair
    /// p and q, which aliasing merges from O1 on.
    class ModelOutputRetention : public Base {
    public:
        ModelOutputRetention() : Base("FlatZinc::Model::OutputRetention") {}
        bool
        run() override {
            const char* source = "var 0..3:e::var_is_introduced;\n"
                                 "var 0..3:p::var_is_introduced::is_defined_var;\n"
                                 "var 0..3:q::var_is_introduced::is_defined_var;\n"
                                 "var 0..3:a::output_var;\n"
                                 "var 0..3:b;\n"
                                 "var 0..6:d::var_is_introduced::is_defined_var;\n"
                                 "array[1..3] of var int:y::output_array([1..3])=[d,b,a];\n"
                                 "constraint int_ne(e,a); constraint int_le(1,a);\n"
                                 "constraint int_lin_eq([1,-1],[p,q],0)::defines_var(p);\n"
                                 "constraint int_lin_eq([1,-1],[q,a],0)::defines_var(q);\n"
                                 "constraint int_plus(a,b,d)::defines_var(d);\n"
                                 "solve::int_search([a,b,e],input_order,indomain_min,complete) satisfy;\n";
            return matches_expected_at_all_levels(source, "a = 1;\ny = array1d(1..3, [1, 0, 1]);\n----------\n"
                                                          "% 36 solutions\n"
                                                          "a = 3;\ny = array1d(1..3, [6, 3, 3]);\n----------\n"
                                                          "==========\n");
        }
    } model_output_retention;

    bool
    model_route_fails(const std::string& source, const std::string& expected) {
        try {
            (void)run_route(source.c_str(), Gecode::ModelCompileLevel::Direct);
        } catch (const Gecode::FlatZinc::Error& error) {
            return error.to_string().contains(expected);
        }
        return false;
    }

    bool
    model_route_fails_at_all_levels(const std::string& source, const std::string& expected) {
        for (unsigned int level = 0; level < 4; level++) {
            try {
                (void)run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level));
            } catch (const Gecode::FlatZinc::Error& error) {
                if (error.to_string().contains(expected))
                    continue;
            } catch (const Gecode::ModelInvalidArgument& error) {
                if (std::string(error.what()).contains(expected))
                    continue;
            } catch (const std::invalid_argument& error) {
                if (std::string(error.what()).contains(expected))
                    continue;
            } catch (const Gecode::Exception& error) {
                if (std::string(error.what()).contains(expected))
                    continue;
            }
            return false;
        }
        return true;
    }

    class ModelWeightedTreeNegativeNodeCount : public Base {
    public:
        ModelWeightedTreeNegativeNodeCount() : Base("FlatZinc::Model::WeightedTreeNegativeNodeCount") {}
        bool
        run() override {
            return model_route_fails("predicate gecode_wst(int:N,int:E,array[int]of int:from,"
                                     "array[int]of int:to,array[int]of int:weight,"
                                     "array[int]of var bool:edges,var int:cost);"
                                     "constraint gecode_wst(-1,0,[],[],[],[],0);solve satisfy;",
                                     "gecode_wst: N must be in Gecode integer limits");
        }
    } model_weighted_tree_negative_node_count;

    /// Whether a rejected objective leaves its annotation to the caller, as
    /// the parser keeps owning it when minimize throws
    bool
    rejected_objective_keeps_annotation() {
        Gecode::Rnd random(0);
        Gecode::FlatZinc::FlatZincSpace space(random);
        space.select_model_route(Gecode::ModelCompileOptions());
        space.init(1, 0, 0, 0);
        // Like the parser, this test frees the annotation when minimize throws
        auto annotation = std::make_unique<Gecode::FlatZinc::AST::Array>(1);
        annotation->a[0] = new Gecode::FlatZinc::AST::Atom("a");
        try {
            space.minimize(7, true, annotation.get());
        } catch (const Gecode::FlatZinc::Error& error) {
            return error.to_string().contains("invalid integer objective variable");
        }
        return false;
    }

    /// Rejected input frees every value the parser holds (checked by ASan)
    class ModelParserErrorCleanup : public Base {
    public:
        ModelParserErrorCleanup() : Base("FlatZinc::Model::ParserErrorCleanup") {}
        bool
        run() override {
            const std::string prefix = "var 1..2:x;var 1..2:y;";
            // Each source stops at a string literal while the parser holds
            // values of a different kind.
            for (const char* rest : {
                     "predicate p(int:a,string:r);",
                     "array[1..2] of set of int:s=[{1},{2,3 \"z\"];",
                     "array[1..2] of float:f=[1.0,2.0 \"z\"];",
                     "constraint int_lin_le([1,2 \"z\"],[x,y],1);",
                     "array[1..2] of var int:a=[x,y \"z\"];",
                     "array[1..2] of var int:a::output_array([1..2])=[x,y] \"z\";",
                     "var 1..3:z::a(1,[2])::b \"z\";",
                     "var 0.0..1.0:z \"z\";",
                     "var 1..3:z=x \"z\";",
                 })
                if (!model_route_fails(prefix + rest + "solve satisfy;", "syntax error"))
                    return false;
            return model_route_fails(prefix + "var 1..3:z=1.5;solve satisfy;", "Invalid var int initializer") &&
                   rejected_objective_keeps_annotation();
        }
    } model_parser_error_cleanup;

    class ModelPathEndpointBoundary : public Base {
    public:
        ModelPathEndpointBoundary() : Base("FlatZinc::Model::PathEndpointBoundary") {}
        bool
        run() override {
            return model_route_fails("predicate gecode_dpath(int:N,int:E,array[int]of int:from,"
                                     "array[int]of int:to,var int:source,var int:sink,"
                                     "array[int]of var bool:nodes,array[int]of var bool:edges);"
                                     "constraint gecode_dpath(1,1,[" +
                                         std::to_string(Gecode::Int::Limits::min) +
                                         "],[1],1,1,[true],[false]);solve satisfy;",
                                     "gecode_dpath: endpoint outside 1..N");
        }
    } model_path_endpoint_boundary;

    unsigned int
    occurrences(const std::string& text, const std::string& needle) {
        unsigned int count = 0;
        std::string::size_type position = 0;
        while ((position = text.find(needle, position)) != std::string::npos) {
            count++;
            position += needle.size();
        }
        return count;
    }

    /// The parse errors and the FlatZinc error that parsing \a source reports
    std::string
    parse_errors(const char* source) {
        Gecode::Rnd random(0);
        Gecode::FlatZinc::Printer printer;
        std::ostringstream errors;
        try {
            (void)parse_route(source, random, Gecode::ModelCompileOptions(), printer, errors);
        } catch (Gecode::FlatZinc::Error& error) {
            errors << error.to_string();
        }
        return errors.str();
    }

    bool
    parse_fails_at(const char* source, const std::string& expected) {
        return parse_errors(source).contains(expected);
    }

    /// The warnings that creating the branchers of \a source writes, unless
    /// \a ignore_unknown
    std::string
    branching_warnings(const char* source, bool ignore_unknown) {
        Gecode::Rnd random(0);
        Gecode::FlatZinc::Printer printer;
        std::ostringstream errors;
        std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> root =
            parse_route(source, random, Gecode::ModelCompileOptions(), printer, errors);
        if (!root)
            return "parse failed: " + errors.str();
        Gecode::FlatZinc::FlatZincOptions options("Gecode/FlatZinc");
        root->create_branchers(printer, root->solve_annotations(), options, ignore_unknown, errors);
        return errors.str();
    }

    class ModelRoute : public Base {
    public:
        ModelRoute() : Base("FlatZinc::Model::Tracer", TestTags::check()) {}
        bool
        run() override {
            const std::string first = "alias = 1;\nb = false;\nx = 1;\ny = 2;\nz = 3;\n----------\n";
            const std::string all =
                first + "% 12 solutions\nalias = 3;\nb = true;\nx = 3;\ny = 2;\nz = 1;\n----------\n==========\n";
            for (unsigned int i = 0; i < 4; i++) {
                const Gecode::ModelCompileLevel level = static_cast<Gecode::ModelCompileLevel>(i);
                const RunResult model = run_route(tracer, level, {"-a"});
                Gecode::ModelCompileOptions options;
                options.level = level;
                if ((model.pipeline != Gecode::model_compile_pipeline(options)) ||
                    (solution_summary(model.output) != all))
                    return false;
            }
            const RunResult overridden =
                run_route(tracer, Gecode::ModelCompileLevel::Direct,
                          {"-a", "--model-enable-passes", "cse,liveness,cse", "--model-disable-passes", "aliasing",
                           "--model-distinct-clique-min-size", "5"});
            Gecode::ModelCompileOptions expected;
            expected.level = Gecode::ModelCompileLevel::Direct;
            expected.enable_passes = {"cse", "liveness"};
            expected.disable_passes = {"aliasing"};
            if (overridden.pipeline != Gecode::model_compile_pipeline(expected) ||
                overridden.distinct_clique_min_size != 5)
                return false;
            if (!route_options_fail({"--model-enable-passes", "unknown"}, "options: unknown built-in pass 'unknown'") ||
                !route_options_fail({"--model-enable-passes", "cse,,liveness"}, "empty pass name") ||
                !route_options_fail({"--model-enable-passes", "cse", "--model-disable-passes", "cse"},
                                    "both enabled and disabled") ||
                !route_options_fail({"--model-enable-passes", "cse", "--model-disable-passes", "normalization"},
                                    "requires disabled pass 'normalization'") ||
                !route_options_fail({"--model-disable-passes", "lowering-preparation"},
                                    "mandatory pass 'lowering-preparation'") ||
                !route_options_fail({"--model-distinct-clique-min-size", "1"},
                                    "-model-distinct-clique-min-size must be at least 2") ||
                !route_options_fail({"--model-distinct-clique-min-size", "-1"},
                                    "-model-distinct-clique-min-size must be at least 2"))
                return false;
            const std::vector<std::vector<std::string>> solution_options = {{}, {"-n", "0"}, {"-a"}, {"-n", "3"}};
            const std::string expected_summaries[] = {
                first, all, all, first + "% 3 solutions\nalias = 1;\nb = false;\nx = 1;\ny = 3;\nz = 2;\n----------\n"};
            for (unsigned int i = 0; i < solution_options.size(); i++) {
                const RunResult count_model = run_route(tracer, Gecode::ModelCompileLevel::Basic, solution_options[i]);
                if (solution_summary(count_model.output) != expected_summaries[i])
                    return false;
            }
            return true;
        }
    } model_route;

    class ModelInverseOffsets : public Base {
    public:
        ModelInverseOffsets() : Base("FlatZinc::Model::InverseOffsets") {}
        bool
        run() override {
            const char* source =
                "predicate inverse_offsets(array[int] of var int:f,int:foff,array[int] of var int:invf,int:invfoff);"
                "array[1..3] of var 5..7:x::output_array([1..3]);"
                "array[1..3] of var 9..11:y::output_array([1..3]);"
                "constraint inverse_offsets(x,5,y,9)::domain;"
                "constraint int_eq(x[1],6);constraint int_eq(x[2],7);constraint int_eq(x[3],5);"
                "solve::int_search(x,input_order,indomain_min,complete)satisfy;";
            const char* rejected =
                "predicate inverse_offsets(array[int] of var int:f,int:foff,array[int] of var int:invf,int:invfoff);"
                "array[1..2] of var 3..4:x;array[1..2] of var 7..8:y;"
                "constraint inverse_offsets(x,3,y,7);constraint int_eq(x[1],3);constraint int_eq(y[1],8);solve "
                "satisfy;";
            const char* aliases =
                "predicate inverse_offsets(array[int] of var int:f,int:foff,array[int] of var int:invf,int:invfoff);"
                "var 0..1:a;array[1..2] of var 0..1:y;constraint inverse_offsets([a,a],0,y,0);solve satisfy;";
            return matches_expected_at_all_levels(source, "x = array1d(1..3, [6, 7, 5]);\n"
                                                          "y = array1d(1..3, [11, 9, 10]);\n"
                                                          "----------\n"
                                                          "==========\n") &&
                   matches_expected_at_all_levels(rejected, "=====UNSATISFIABLE=====\n") &&
                   matches_expected_at_all_levels(aliases, "=====UNSATISFIABLE=====\n");
        }
    } model_inverse_offsets;

    class ModelPredicateAliases : public Base {
    public:
        ModelPredicateAliases() : Base("FlatZinc::Model::PredicateAliases") {}
        bool
        run() override {
            // Each fixture is its declarations followed by a predicate call; the
            // gecode_ and fzn_ spellings of a prefixed row both run to expected.
            struct Fixture {
                const char* declarations;
                const char* call;
                const char* expected;
            };
            const Fixture fixtures[] = {
                {"var 0..2:x::output_var;var 0..2:y::output_var;constraint ",
                 "int_eq(x,y);solve::int_search([x,y],input_order,indomain_min,complete)satisfy;",
                 "x = 0;\ny = 0;\n----------\n"
                 "% 3 solutions\n"
                 "x = 2;\ny = 2;\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..3:x::output_array([1..2]);constraint ",
                 "int_lin_eq([1,2],x,4);solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [0, 2]);\n----------\n"
                 "x = array1d(1..2, [2, 1]);\n----------\n"
                 "==========\n"},
                {"var bool:a::output_var;var bool:b::output_var;constraint ",
                 "bool_eq(a,b);solve::bool_search([a,b],input_order,indomain_min,complete)satisfy;",
                 "a = false;\nb = false;\n----------\n"
                 "a = true;\nb = true;\n----------\n"
                 "==========\n"},
                {"var 1..3:i::output_var;var 0..9:v::output_var;constraint ",
                 "array_int_element(i,[4,7,4],v);solve::int_search([i,v],input_order,indomain_min,complete)satisfy;",
                 "i = 1;\nv = 4;\n----------\n"
                 "% 3 solutions\n"
                 "i = 3;\nv = 4;\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..2:x::output_array([1..2]);var 0..2:c::output_var;constraint ",
                 "count_eq(x,1,c);solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "c = 0;\nx = array1d(1..2, [0, 0]);\n----------\n"
                 "% 9 solutions\n"
                 "c = 0;\nx = array1d(1..2, [2, 2]);\n----------\n"
                 "==========\n"},
                {"array[1..3]of var 1..3:x::output_array([1..3]);constraint ",
                 "all_different_int(x);solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [1, 2, 3]);\n----------\n"
                 "% 6 solutions\n"
                 "x = array1d(1..3, [3, 2, 1]);\n----------\n"
                 "==========\n"},
#ifdef GECODE_HAS_SET_VARS
                {"var set of 1..2:a::output_var;var set of 1..2:b::output_var;constraint ",
                 "set_eq(a,b);solve satisfy;",
                 "a = 1..2;\nb = 1..2;\n----------\n"
                 "% 4 solutions\n"
                 "a = {};\nb = {};\n----------\n"
                 "==========\n"},
                {"var set of 1..3:s::output_var;constraint ", "set_convex(s);solve satisfy;",
                 "s = 1..3;\n----------\n% 7 solutions\ns = {};\n----------\n==========\n"},
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                {"var 0.0..1.0:x;var 0.0..1.0:y::output_var;constraint float_eq(x,0.5);constraint ",
                 "float_eq(x,y);solve satisfy;", "y = 0.5;\n----------\n==========\n"},
                {"var 0.0..2.0:x::output_var;var 0.0..2.0:y;constraint float_eq(y,0.25);constraint ",
                 "float_lin_eq([1.0,1.0],[x,y],1.0);solve satisfy;", "x = 0.75;\n----------\n==========\n"},
                {"var 2.0..2.0:x;var 8.0..8.0:y::output_var;constraint ", "float_pow(x,3.0,y);solve satisfy;",
                 "y = 8.0;\n----------\n==========\n"},
#endif
            };
            for (const Fixture& fixture : fixtures)
                for (const char* prefix : {"gecode_", "fzn_"}) {
                    const std::string source = std::string(fixture.declarations) + prefix + fixture.call;
                    if (!matches_expected_at_all_levels(source, fixture.expected))
                        return false;
                }
            return true;
        }
    } model_predicate_aliases;

    class ModelPredicateSpellings : public Base {
    public:
        ModelPredicateSpellings() : Base("FlatZinc::Model::PredicateSpellings") {}
        bool
        run() override {
            const char* ite = "var bool:b::output_var;var 0..1:x::output_var;var 0..1:y::output_var;"
                              "var 0..1:z::output_var;constraint gecode_int_ite(b,x,y,z);"
                              "solve::int_search([x,y,z],input_order,indomain_min,complete)satisfy;";
            if (!matches_expected_at_all_levels(ite, "b = false;\nx = 0;\ny = 0;\nz = 0;\n----------\n"
                                                     "% 8 solutions\n"
                                                     "b = true;\nx = 1;\ny = 1;\nz = 1;\n----------\n"
                                                     "==========\n"))
                return false;
            // Unknown names and the derived spellings of exact rows are rejected.
            return model_route_fails_at_all_levels("var bool:b;var 0..1:x;var 0..1:y;var 0..1:z;"
                                                   "constraint gecode_unknown_ite(b,x,y,z);solve satisfy;",
                                                   "unsupported predicate gecode_unknown_ite") &&
                   model_route_fails("var bool:b;var 0..1:x;var 0..1:y;var 0..1:z;"
                                     "constraint fzn_gecode_int_ite(b,x,y,z);solve satisfy;",
                                     "unsupported predicate fzn_gecode_int_ite") &&
                   model_route_fails("array[1..2]of var 0..1:x;constraint fzn_all_equal(x);solve satisfy;",
                                     "unsupported predicate fzn_all_equal");
        }
    } model_predicate_spellings;

    class ModelPredicateArity : public Base {
    public:
        ModelPredicateArity() : Base("FlatZinc::Model::PredicateArity") {}
        bool
        run() override {
            for (const char* spelling : {"int_eq", "gecode_int_eq", "fzn_int_eq"}) {
                const std::string source = std::string("var 0..1:x;constraint ") + spelling + "(x);solve satisfy;";
                const std::string expected = std::string("invalid arguments in ") + spelling;
                if (!model_route_fails_at_all_levels(source, expected))
                    return false;
            }
            return model_route_fails_at_all_levels("var bool:b;constraint gecode_int_ite(b);solve satisfy;",
                                                   "invalid arguments in gecode_int_ite") &&
                   model_route_fails_at_all_levels("array[1..2]of var 0..1:x;constraint all_equal(x,x);solve satisfy;",
                                                   "invalid arguments in all_equal");
        }
    } model_predicate_arity;

    /// A FlatZinc source and the solution summary it runs to
    struct ExpectedRun {
        const char* source;
        const char* expected;
    };

    const char* const unsatisfiable = "=====UNSATISFIABLE=====\n";

    /// Whether \a output prints exactly \a solutions solutions and then
    /// reports a complete search
    bool
    completes_with(const std::string& output, std::size_t solutions) {
        const SolutionLog log = solution_log(output);
        return log.solutions.size() == solutions && log.status == (solutions == 0 ? unsatisfiable : "==========\n");
    }

    /// Whether every compilation level, with and without a no-op pass, runs
    /// \a source to the sorted solution summary \a expected
    bool
    check_graph_routes(const char* source, const std::string& expected) {
        // A no-op pass keeps graph auxiliaries readable after legalization.
        for (unsigned int level = 0; level < 4; level++)
            for (bool with_no_op_pass : {false, true}) {
                const RunResult modeled =
                    run_route(source, static_cast<Gecode::ModelCompileLevel>(level), {"-a"}, false, false,
                              with_no_op_pass ? Gecode::ModelRewritePass([](Gecode::ModelPassContext&) {})
                                              : Gecode::ModelRewritePass());
                const std::string summary = sorted_solution_summary(modeled.output);
                if (!modeled.errors.empty() || summary != expected) {
                    olog << "O" << level << " of " << source << " gave\n" << modeled.errors << summary;
                    return false;
                }
            }
        return true;
    }

    bool
    check_graph_optimum(const char* source, int cost) {
        for (unsigned int level = 0; level < 4; level++) {
            const RunResult result = run_route(source, static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
            const std::string output = without_statistics(result.output);
            const std::size_t objective = output.rfind("c = ");
            const std::string expected = "c = " + std::to_string(cost) + ";\n";
            if (!result.errors.empty() || !output.contains("==========\n") || objective == std::string::npos ||
                output.compare(objective, expected.size(), expected) != 0)
                return false;
        }
        return true;
    }

    class ModelGraphReachability : public Base {
    public:
        ModelGraphReachability() : Base("FlatZinc::Model::GraphReachability") {}
        bool
        run() override {
            // The original one-based MiniZinc compiler output, unchanged on both routes.
            const char* one_based = "predicate gecode_reachable(array [int] of int: from,array [int] of int: to,var "
                                    "int: root,array [int] of var bool: ns,array [int] of var bool: es);\n"
                                    "array [1..2] of int: X_INTRODUCED_5_ = [2,3];\n"
                                    "array [1..2] of int: X_INTRODUCED_6_ = [1,2];\n"
                                    "array [1..3] of var bool: ns:: output_array([1..3]) = [true,true,true];\n"
                                    "array [1..2] of var bool: es:: output_array([1..2]) = [true,true];\n"
                                    "constraint gecode_reachable(X_INTRODUCED_6_,X_INTRODUCED_5_,1,ns,es);\n"
                                    "solve  satisfy;\n";
            const char* sat[] = {
                "constraint gecode_reachable([2],[1],1,[true,true],[true]);solve satisfy;",
                "constraint gecode_dconnected([2],[1],[true,true],[true]);solve satisfy;",
                "constraint gecode_reachable([1,2,3],[2,3,1],1,[true,true,true],[true,true,true]);solve satisfy;"};
            const char* satisfied = "----------\n==========\n";
            const char* unsat[] = {
                "constraint gecode_dreachable([2],[1],1,[true,true],[true]);solve satisfy;",
                "constraint gecode_reachable([],[],1,[false,true],[]);solve satisfy;",
                "constraint gecode_dconnected([1,2],[3,3],[true,true,true],[true,true]);solve satisfy;",
                "constraint gecode_reachable([2,3],[3,2],1,[true,true,true],[true,true]);solve satisfy;",
                // Each disconnected node has several incoming alternatives. Ranks
                // must be completed to disprove this existential witness.
                // NOLINTNEXTLINE(bugprone-suspicious-missing-comma): one model split over three literals
                "constraint "
                "gecode_dreachable([2,3,4,5,2,4,3,5],[3,4,5,2,4,2,5,3],1,[true,true,true,true,true],[true,true,true,"
                "true,true,true,true,true]);solve satisfy;"};
            if (!check_graph_routes(one_based, "es = array1d(1..2, [true, true]);\n"
                                               "ns = array1d(1..3, [true, true, true]);\n----------\n==========\n"))
                return false;
            for (const char* source : sat)
                if (!check_graph_routes(source, satisfied))
                    return false;
            for (const char* source : unsat)
                if (!check_graph_routes(source, unsatisfiable))
                    return false;
            return check_graph_routes(
                       "array[1..3]of var bool:n::output_array([1..3]);array[1..3]of var "
                       "bool:e::output_array([1..3]);constraint gecode_connected([1,2,3],[2,3,1],n,e);solve satisfy;",
                       "e = array1d(1..3, [false, false, false]);\nn = array1d(1..3, [false, false, true]);\n"
                       "----------\n"
                       "% 10 solutions\n"
                       "e = array1d(1..3, [true, true, true]);\nn = array1d(1..3, [true, true, true]);\n"
                       "----------\n"
                       "==========\n") &&
                   check_graph_routes(
                       "var 1..3:r::output_var;constraint "
                       "gecode_reachable([1,2,3],[2,3,1],r,[true,true,true],[true,true,true]);solve satisfy;",
                       "r = 1;\n----------\n% 3 solutions\nr = 3;\n----------\n==========\n") &&
                   check_graph_routes(
                       "array[1..2]of var bool:n::output_array([1..2]);var bool:e::output_var;constraint "
                       "gecode_reachable([1],[2],1,n,[e]);constraint gecode_dconnected([1],[2],n,[e]);solve satisfy;",
                       "e = false;\nn = array1d(1..2, [true, false]);\n----------\n"
                       "e = true;\nn = array1d(1..2, [true, true]);\n----------\n"
                       "==========\n");
        }
    } model_graph_reachability;

    class ModelGraphTree : public Base {
    public:
        ModelGraphTree() : Base("FlatZinc::Model::GraphTree") {}
        bool
        run() override {
            const ExpectedRun sat[] = {
                {"constraint gecode_tree(1,0,[],[],1,[true],[]);solve satisfy;", "----------\n==========\n"},
                {"var 1..2:r::output_var;constraint gecode_dtree(2,1,[2],[1],r,[true,true],[true]);solve satisfy;",
                 "r = 2;\n----------\n==========\n"},
                {"var -10..10:c::output_var;constraint gecode_wst(3,2,[1,2],[2,3],[-3,2],[true,true],c);solve satisfy;",
                 "c = -1;\n----------\n==========\n"},
                {"var 1..3:r::output_var;var -10..10:c::output_var;constraint "
                 "gecode_dwst(3,2,[1,2],[2,3],[-3,2],r,[true,true],c);solve satisfy;",
                 "c = -1;\nr = 1;\n----------\n==========\n"}};
            const char* unsat[] = {
                "constraint gecode_tree(3,3,[1,2,3],[2,3,1],1,[true,true,true],[true,true,true]);solve satisfy;",
                "constraint gecode_dtree(2,1,[2],[1],1,[true,true],[true]);solve satisfy;",
                "constraint gecode_tree(2,2,[1,1],[2,2],1,[true,true],[true,true]);solve satisfy;",
                "constraint gecode_wst(3,1,[1],[2],[1],[true],1);solve satisfy;",
                "constraint gecode_wst(3,2,[1,2],[2,3],[-3,2],[true,true],0);solve satisfy;",
                "constraint gecode_dwst(3,2,[1,2],[2,3],[-3,2],1,[true,true],0);solve satisfy;",
                "constraint gecode_dwst(3,2,[1,2],[2,3],[-3,2],3,[true,true],-1);solve satisfy;"};
            for (const ExpectedRun& run : sat)
                if (!check_graph_routes(run.source, run.expected))
                    return false;
            for (const char* source : unsat)
                if (!check_graph_routes(source, unsatisfiable))
                    return false;
            return check_graph_routes(
                       "var 1..3:r::output_var;array[1..3]of var bool:e::output_array([1..3]);constraint "
                       "gecode_tree(3,3,[1,2,3],[2,3,1],r,[true,true,true],e);solve satisfy;",
                       "e = array1d(1..3, [false, true, true]);\nr = 1;\n----------\n"
                       "% 9 solutions\n"
                       "e = array1d(1..3, [true, true, false]);\nr = 3;\n----------\n"
                       "==========\n") &&
                   check_graph_optimum(
                       "var -10..10:c::output_var;array[1..3]of var bool:e::output_array([1..3]);constraint "
                       "gecode_wst(3,3,[1,1,2],[2,3,3],[-4,5,1],e,c);solve minimize c;",
                       -3);
        }
    } model_graph_tree;

    class ModelGraphPathSteiner : public Base {
    public:
        ModelGraphPathSteiner() : Base("FlatZinc::Model::GraphPathSteiner") {}
        bool
        run() override {
            const ExpectedRun sat[] = {
                {"constraint gecode_path(3,2,[2,3],[1,2],1,3,[true,true,true],[true,true]);solve satisfy;",
                 "----------\n==========\n"},
                {"var 1..3:s::output_var;constraint "
                 "gecode_dpath(3,2,[1,2],[2,3],s,3,[true,true,true],[true,true]);solve satisfy;",
                 "s = 1;\n----------\n==========\n"},
                {"constraint gecode_path(1,0,[],[],1,1,[true],[]);solve satisfy;", "----------\n==========\n"},
                {"constraint gecode_dpath(1,0,[],[],1,1,[true],[]);solve satisfy;", "----------\n==========\n"},
                {"var -10..10:c::output_var;constraint "
                 "gecode_bounded_path(3,2,[1,2],[2,3],[-3,2],1,3,[true,true,true],[true,true],c);solve satisfy;",
                 "c = -1;\n----------\n==========\n"},
                {"var 1..3:z::output_var;var -10..10:c::output_var;constraint "
                 "gecode_bounded_dpath(3,2,[1,2],[2,3],[-3,2],1,z,[true,true,true],[true,true],c);solve satisfy;",
                 "c = -1;\nz = 3;\n----------\n==========\n"},
                {"var -10..10:c::output_var;constraint "
                 "gecode_steiner(3,2,[1,2],[2,3],[-3,2],[true,true,true],[true,true],c);solve satisfy;",
                 "c = -1;\n----------\n==========\n"},
                {"var 1..3:r::output_var;var -10..10:c::output_var;constraint "
                 "gecode_dsteiner(3,2,[1,2],[2,3],[-3,2],r,[true,true,true],[true,true],c);solve satisfy;",
                 "c = -1;\nr = 1;\n----------\n==========\n"}};
            const char* unsat[] = {
                "constraint gecode_dpath(3,2,[2,3],[1,2],1,3,[true,true,true],[true,true]);solve satisfy;",
                "constraint gecode_path(4,3,[1,1,1],[2,3,4],2,3,[true,true,true,true],[true,true,true]);solve satisfy;",
                "constraint gecode_dpath(3,2,[1,1],[2,3],1,3,[true,true,true],[true,true]);solve satisfy;",
                "constraint gecode_dpath(4,3,[1,3,4],[2,4,3],1,2,[true,true,true,true],[true,true,true]);solve "
                "satisfy;",
                "constraint gecode_path(1,1,[1],[1],1,1,[true],[true]);solve satisfy;",
                "constraint gecode_bounded_path(3,2,[1,2],[2,3],[-3,2],1,3,[true,true,true],[true,true],0);solve "
                "satisfy;",
                "constraint gecode_bounded_dpath(3,2,[1,2],[2,3],[-3,2],1,3,[true,true,true],[true,true],0);solve "
                "satisfy;",
                "constraint gecode_steiner(3,2,[1,2],[2,3],[-3,2],[true,true,true],[true,true],0);solve satisfy;",
                "constraint gecode_dsteiner(3,2,[1,2],[2,3],[-3,2],1,[true,true,true],[true,true],0);solve satisfy;",
                "constraint gecode_dsteiner(3,2,[1,2],[2,3],[-3,2],3,[true,true,true],[true,true],-1);solve satisfy;"};
            for (const ExpectedRun& run : sat)
                if (!check_graph_routes(run.source, run.expected))
                    return false;
            for (const char* source : unsat)
                if (!check_graph_routes(source, unsatisfiable))
                    return false;
            return check_graph_optimum(
                "var -10..10:c::output_var;array[1..3]of var bool:e::output_array([1..3]);constraint "
                "gecode_dsteiner(3,3,[1,1,2],[2,3,3],[-4,5,1],1,[true,true,true],e,c);solve minimize c;",
                -3);
        }
    } model_graph_path_steiner;

    /// The integer and Boolean variables that the route records for
    /// \a source, before any legalization, and the set variables of its
    /// Direct compilation.
    struct RecordedVariables {
        std::size_t ints, bools, sets;
        bool
        operator==(const RecordedVariables& other) const {
            return ints == other.ints && bools == other.bools && sets == other.sets;
        }
    };
    RecordedVariables
    recorded_variables(const std::string& source) {
        RecordedVariables recorded{0, 0, 0};
        const RunResult result = run_route(source.c_str(), Gecode::ModelCompileLevel::Direct, {}, false, false,
                                           [&](Gecode::ModelPassContext& context) {
                                               recorded.ints = context.int_domains().size();
                                               recorded.bools = context.bool_domains().size();
                                           });
        recorded.sets = result.compiled_set_vars;
        return recorded;
    }

    class ModelRouteRecordsWithoutHelpers : public Base {
    public:
        ModelRouteRecordsWithoutHelpers() : Base("FlatZinc::Model::RouteRecordsWithoutHelpers") {}
        bool
        run() override {
            // Each declaration block with its constraint records exactly the
            // variables of the block alone: the legalization passes, not the
            // route, introduce the helpers.
            const std::pair<const char*, const char*> fixtures[] = {
                {"array[1..2]of var 0..2:s;array[1..2]of var 0..2:d;", "constraint gecode_schedule_unary(s,d);"},
                {"array[1..2]of var 0..2:s;array[1..2]of var 0..2:d;array[1..2]of var bool:q;",
                 "constraint gecode_schedule_unary_optional(s,d,q);"},
                {"array[1..3]of var bool:n;array[1..3]of var bool:e;",
                 "constraint gecode_dconnected([1,2,3],[2,3,1],n,e);"},
                {"var 1..3:r;array[1..3]of var bool:n;array[1..3]of var bool:e;",
                 "constraint gecode_reachable([1,2,3],[2,3,1],r,n,e);"},
                {"var 1..3:r;array[1..3]of var bool:n;array[1..3]of var bool:e;",
                 "constraint gecode_dtree(3,3,[1,2,3],[2,3,1],r,n,e);"},
                {"var 1..3:r;var -9..9:c;array[1..2]of var bool:e;",
                 "constraint gecode_dwst(3,2,[1,2],[2,3],[1,2],r,e,c);"},
                {"var 1..3:s;var 1..3:z;array[1..3]of var bool:n;array[1..2]of var bool:e;",
                 "constraint gecode_dpath(3,2,[1,2],[2,3],s,z,n,e);"},
                {"var 1..3:s;var 1..3:z;var -9..9:c;array[1..3]of var bool:n;array[1..2]of var bool:e;",
                 "constraint gecode_bounded_path(3,2,[1,2],[2,3],[1,2],s,z,n,e,c);"},
                {"var 1..3:r;var -9..9:c;array[1..3]of var bool:n;array[1..2]of var bool:e;",
                 "constraint gecode_dsteiner(3,2,[1,2],[2,3],[1,2],r,n,e,c);"},
#ifdef GECODE_HAS_SET_VARS
                {"var set of 1..2:s;var set of 1..3:z;", "constraint gecode_array_set_element_union(s,[{1},{2,3}],z);"},
                {"var set of 1..2:s;var set of 1..3:z;array[1..2]of var set of 1..3:x;",
                 "constraint gecode_array_set_element_intersect(s,x,z);"},
#endif
            };
            for (const auto& fixture : fixtures) {
                const std::string declarations = fixture.first;
                const std::string solve = "solve satisfy;";
                if (!(recorded_variables(std::string(declarations).append(fixture.second).append(solve)) ==
                      recorded_variables(declarations + solve))) {
                    olog << "route-created helper in: " << fixture.second << '\n';
                    return false;
                }
            }
            return true;
        }
    } model_route_records_without_helpers;

    class ModelCircuit : public Base {
    public:
        ModelCircuit() : Base("FlatZinc::Model::Circuit") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"predicate gecode_circuit(int:o,array[int] of var int:x);array[1..3] of var "
                 "4..6:x::output_array([1..3]);constraint gecode_circuit(4,x)::domain;constraint "
                 "int_eq(x[1],6);solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [6, 4, 5]);\n----------\n==========\n"},
                {"predicate gecode_circuit_cost(array[int] of int:c,array[int] of var int:x,var int:z);array[1..3] of "
                 "var 0..2:x::output_array([1..3]);var -20..50:z::output_var;constraint "
                 "gecode_circuit_cost([50,-2,7,4,50,-3,6,8,50],x,z);constraint "
                 "int_eq(x[1],1);solve::int_search(x,input_order,indomain_min,complete)minimize z;",
                 "x = array1d(1..3, [1, 2, 0]);\nz = 1;\n----------\n==========\n"},
                {"predicate gecode_circuit_cost_array(array[int]of int:c,array[int]of var int:x,array[int]of var "
                 "int:y,var int:z);array[1..3]of var 0..2:x::output_array([1..3]);array[1..3]of var "
                 "-20..50:y::output_array([1..3]);var -20..50:z::output_var;constraint "
                 "gecode_circuit_cost_array([50,-2,7,4,50,-3,6,8,50],x,y,z);solve::int_search(x,input_order,indomain_"
                 "min,complete)minimize z;",
                 "x = array1d(1..3, [1, 2, 0]);\ny = array1d(1..3, [-2, -3, 6]);\nz = 1;\n----------\n==========\n"}};
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            const char* model_sub =
                "predicate gecode_subcircuit(int:o,array[int] of var int:x);array[1..3] of var "
                "0..2:x::output_array([1..3]);constraint "
                "gecode_subcircuit(0,x);solve::int_search(x,input_order,indomain_min,complete)satisfy;";
            const char* table_sub = "predicate gecode_table_int(array[int] of var int:x,array[int] of "
                                    "int:t);array[1..3] of var 0..2:x::output_array([1..3]);constraint "
                                    "gecode_table_int(x,[0,1,2,1,0,2,2,1,0,0,2,1,1,2,0,2,0,1]);solve::int_search(x,"
                                    "input_order,indomain_min,complete)satisfy;";
            // The table lists the six subcircuits, as an independent oracle.
            const RunResult oracle = run_route(table_sub, Gecode::ModelCompileLevel::Direct, {"-a"});
            const RunResult native_sub = run_route(model_sub, Gecode::ModelCompileLevel::Direct, {"-a"});
            if (!has_stat(oracle.output, "solutions", 6) ||
                canonical_solution_multiset(native_sub.output) != canonical_solution_multiset(oracle.output) ||
                !check_graph_routes(model_sub, "x = array1d(1..3, [0, 1, 2]);\n----------\n"
                                               "% 6 solutions\n"
                                               "x = array1d(1..3, [2, 1, 0]);\n----------\n"
                                               "==========\n") ||
                !check_graph_routes("constraint gecode_subcircuit(0,[0,2,3,1]);solve satisfy;",
                                    "----------\n==========\n") ||
                !check_graph_routes("constraint gecode_subcircuit(0,[1,0,3,2]);solve satisfy;", unsatisfiable))
                return false;
            return model_route_fails_at_all_levels(
                       "predicate gecode_circuit(int:o);constraint gecode_circuit(0);solve satisfy;",
                       "invalid arguments in gecode_circuit") &&
                   model_route_fails_at_all_levels(
                       "predicate gecode_circuit_cost_array(array[int]of int:c,array[int]of var int:x,array[int]of var "
                       "int:y,var int:z);var 0..1:x;var int:z;constraint gecode_circuit_cost_array([1],[x],[],z);solve "
                       "satisfy;",
                       "Sizes of argument arrays mismatch") &&
                   model_route_fails_at_all_levels(
                       "predicate gecode_circuit_cost(array[int]of int:c,array[int]of var int:x,var int:z);var "
                       "0..1:x;var int:z;constraint gecode_circuit_cost([1],[x,x],z);solve satisfy;",
                       "Sizes of argument arrays mismatch") &&
                   matches_expected_at_all_levels(
                       "predicate gecode_circuit(int:o,array[int]of var int:x);var 0..1:x::output_var;"
                       "constraint gecode_circuit(0,[x])::defines_var(x);solve satisfy;",
                       "x = 0;\n----------\n==========\n") &&
                   model_route_fails("predicate fzn_circuit(array[int] of var int:x);array[1..3] of var "
                                     "0..2:x;constraint fzn_circuit(x);solve satisfy;",
                                     "unsupported predicate fzn_circuit") &&
                   model_route_fails("predicate fzn_subcircuit(array[int] of var int:x);array[1..3] of var "
                                     "0..2:x;constraint fzn_subcircuit(x);solve satisfy;",
                                     "unsupported predicate fzn_subcircuit");
        }
    } model_circuit;

    class ModelAllDifferentBounds : public Base {
    public:
        ModelAllDifferentBounds() : Base("FlatZinc::Model::AllDifferentBounds") {}
        /**
         * Test whether every level solves \a constraint over x and y in 1..2
         * and z in 1..3 without failure. Only bounds propagation fixes z to 3
         * before search tries z = 1.
         */
        static bool
        prunes_bounds(const std::string& constraint) {
            const std::string source = "predicate gecode_all_different_offset_fzn(array[int] of int:o,"
                                       "array[int] of var int:x);"
                                       "var 1..2:x::output_var;var 1..2:y::output_var;var 1..3:z::output_var;"
                                       "constraint " +
                                       constraint +
                                       ";solve::int_search([z,x,y],input_order,indomain_min,complete)satisfy;";
            for (unsigned int level = 0; level < 4; level++) {
                const RunResult modeled = run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level));
                if (!modeled.errors.empty() || !modeled.output.contains("z = 3;") ||
                    !has_stat(modeled.output, "failures", 0))
                    return false;
            }
            return true;
        }
        bool
        run() override {
            return prunes_bounds("fzn_all_different_int([x,y,z])") &&
                   prunes_bounds("gecode_all_different_offset_fzn([0,0,0],[x,y,z])");
        }
    } model_all_different_bounds;

    /// A variable repeated in all_different fails, unless the offsets of
    /// its occurrences differ
    class ModelAllDifferentRepeats : public Base {
    public:
        ModelAllDifferentRepeats() : Base("FlatZinc::Model::AllDifferentRepeats") {}
        bool
        run() override {
            const std::string offset = "predicate gecode_all_different_offset_fzn(array[int] of int:o,"
                                       "array[int] of var int:x);var 0..5:x::output_var;";
            return matches_expected_at_all_levels("var 0..5:x::output_var;constraint all_different_int([x,x]);"
                                                  "solve satisfy;",
                                                  unsatisfiable) &&
                   matches_expected_at_all_levels(offset + "constraint gecode_all_different_offset_fzn([0,1],[x,x]);"
                                                           "solve satisfy;",
                                                  "x = 0;\n----------\n% 6 solutions\nx = 5;\n----------\n"
                                                  "==========\n") &&
                   matches_expected_at_all_levels(
                       offset + "constraint gecode_all_different_offset_fzn([1,1],[x,x]);solve satisfy;",
                       unsatisfiable);
        }
    } model_all_different_repeats;

    /// A set element with a one-based selector removes the selector value
    /// of a set without 1 at every level, so search never fails.
    class ModelSetElementSelectorHoles : public Base {
    public:
        ModelSetElementSelectorHoles() : Base("FlatZinc::Model::SetElementSelectorHoles") {}
        bool
        run() override {
            const char* source = "var 1..3:i::output_var;var bool:b::output_var;var set of 1..3:s::output_var;"
                                 "constraint set_in(1,s);constraint array_set_element(i,[{1},{2},{1}],s);"
                                 "constraint int_eq_reif(i,2,b);"
                                 "solve::seq_search([bool_search([b],input_order,indomain_max,complete),"
                                 "int_search([i],input_order,indomain_min,complete)])satisfy;";
            for (unsigned int level = 0; level < 4; level++) {
                const RunResult modeled = run_route(source, static_cast<Gecode::ModelCompileLevel>(level));
                if (solution_summary(modeled.output) != "b = false;\ni = 1;\ns = 1..1;\n----------\n" ||
                    !has_stat(modeled.output, "failures", 0))
                    return false;
            }
            return true;
        }
    } model_set_element_selector_holes;

    /// A bool_not of two variables solves at every level.
    class ModelBoolNot : public Base {
    public:
        ModelBoolNot() : Base("FlatZinc::Model::BoolNot") {}
        bool
        run() override {
            const char* source = "var bool:a::output_var;var bool:b::output_var;"
                                 "constraint bool_not(a,b);solve satisfy;";
            for (unsigned int level = 0; level < 4; level++) {
                const RunResult modeled = run_route(source, static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                if (sorted_solution_summary(modeled.output) !=
                    "a = false;\nb = true;\n----------\na = true;\nb = false;\n----------\n==========\n")
                    return false;
            }
            return true;
        }
    } model_bool_not;

    /// A bool_eq of two defined variables solves at every level.
    class ModelBoolEqAlias : public Base {
    public:
        ModelBoolEqAlias() : Base("FlatZinc::Model::BoolEqAlias") {}
        bool
        run() override {
            const char* source = "var {0,1,3,4,6,8,11,15}:x0::output_var;var 0..15:x1::output_var;"
                                 "var bool:b1::var_is_introduced::is_defined_var;"
                                 "var bool:b2::var_is_introduced::is_defined_var;"
                                 "constraint bool_eq(b1,b2);"
                                 "constraint int_eq_reif(x0,6,b2)::defines_var(b2);"
                                 "constraint int_eq_reif(x1,7,b1)::defines_var(b1);solve satisfy;";
            return matches_expected_at_all_levels(source, "x0 = 0;\nx1 = 0;\n----------\n", {});
        }
    } model_bool_eq_alias;

    /// Cumulatives of fixed tasks and of tasks with variable durations that
    /// native cumulative rejects as too large still solve at every level.
    class ModelCumulativeWideTasks : public Base {
    public:
        ModelCumulativeWideTasks() : Base("FlatZinc::Model::CumulativeWideTasks") {}
        bool
        run() override {
            const char* fixed = "var {-2000000000,-1000000000,0,1000000000}:a::output_var;"
                                "var {-2000000000,-1000000000,0,1000000000}:b::output_var;"
                                "constraint gecode_cumulatives([a,b],[1000000000,1000000000],"
                                "[1000000000,1000000000],1000000000);"
                                "solve::int_search([a,b],input_order,indomain_min,complete)satisfy;";
            const char* flexible = "var {-2000000000,-1000000000,0,1000000000}:a::output_var;"
                                   "var {-2000000000,-1000000000,0,1000000000}:b::output_var;"
                                   "var 999999999..1000000000:p; var 999999999..1000000000:q;"
                                   "constraint gecode_cumulatives([a,b],[p,q],"
                                   "[1000000000,1000000000],2000000000);"
                                   "solve::int_search([a,b],input_order,indomain_min,complete)satisfy;";
            for (const char* source : {fixed, flexible})
                for (unsigned int level = 0; level < 4; level++) {
                    const RunResult modeled = run_route(source, static_cast<Gecode::ModelCompileLevel>(level));
                    if (!modeled.errors.empty() || !modeled.output.contains("----------"))
                        return false;
                }
            return true;
        }
    } model_cumulative_wide_tasks;

    class ModelAllDifferentExcept : public Base {
    public:
        ModelAllDifferentExcept() : Base("FlatZinc::Model::AllDifferentExcept") {}
        /**
         * Test whether every level runs all_different_except over \a items
         * and the set literal \a except to the sorted solution summary
         * \a expected.
         */
        static bool
        has_solutions(const std::vector<std::string>& items, const std::string& except, const std::string& expected) {
            std::string list;
            for (const auto& item : items)
                list += (list.empty() ? "" : ",") + item;
            const std::string source = "predicate fzn_all_different_except(array[int] of var int:x,set of int:s);"
                                       "var 0..2:x::output_var;var 0..2:y::output_var;"
                                       "constraint fzn_all_different_except([" +
                                       list + "]," + except +
                                       ");solve::int_search([x,y],input_order,indomain_min,complete)satisfy;";
            for (unsigned int level = 0; level < 4; level++) {
                const RunResult modeled =
                    run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                if (!modeled.errors.empty() || sorted_solution_summary(modeled.output) != expected)
                    return false;
            }
            return true;
        }
        bool
        run() override {
            // Repeated variables must take an excepted value.
            return has_solutions(
                       {"x", "x", "y"}, "{0}",
                       "x = 0;\ny = 0;\n----------\n% 3 solutions\nx = 0;\ny = 2;\n----------\n==========\n") &&
                   has_solutions(
                       {"x", "y", "x"}, "{0,2}",
                       "x = 0;\ny = 0;\n----------\n% 6 solutions\nx = 2;\ny = 2;\n----------\n==========\n") &&
                   has_solutions({"x", "x"}, "{}", unsatisfiable) &&
                   has_solutions(
                       {"x", "y"}, "{}",
                       "x = 0;\ny = 1;\n----------\n% 6 solutions\nx = 2;\ny = 1;\n----------\n==========\n") &&
                   has_solutions({"x", "y"}, "{1}",
                                 "x = 0;\ny = 1;\n----------\n% 7 solutions\nx = 2;\ny = 1;\n----------\n==========\n");
        }
    } model_all_different_except;

    class ModelExtrema : public Base {
    public:
        ModelExtrema() : Base("FlatZinc::Model::Extrema") {}
        bool
        run() override {
            const char* source = "var 0..2:x::output_var;var 0..2:y::output_var;"
                                 "var 4..6:i::output_var;var 0..2:m::output_var;"
                                 "constraint int_eq(x,2);constraint int_eq(y,1);"
                                 "constraint int_min(2,y,m);"
                                 "constraint gecode_minimum_arg_int_offset([x,1,y],4,i);"
                                 "solve::int_search([x,y,m,i],input_order,indomain_min,complete) satisfy;";
            return matches_expected_at_all_levels(source, "i = 5;\nm = 1;\nx = 2;\ny = 1;\n----------\n==========\n");
        }
    } model_extrema;

    class ModelBooleanRelations : public Base {
    public:
        ModelBooleanRelations() : Base("FlatZinc::Model::BooleanRelations") {}
        bool
        run() override {
            struct Case {
                const char* constraint;
                const char* expected;
            };
            const Case cases[] = {
                {"constraint bool_eq(x,y);", "c = false;\nx = false;\ny = false;\n----------\n"
                                             "% 4 solutions\n"
                                             "c = true;\nx = true;\ny = true;\n----------\n"
                                             "==========\n"},
                {"constraint bool_lt(x,true);", "c = false;\nx = false;\ny = false;\n----------\n"
                                                "% 4 solutions\n"
                                                "c = true;\nx = false;\ny = true;\n----------\n"
                                                "==========\n"},
                {"constraint bool_ge_reif(false,y,c);", "c = true;\nx = false;\ny = false;\n----------\n"
                                                        "% 4 solutions\n"
                                                        "c = false;\nx = true;\ny = true;\n----------\n"
                                                        "==========\n"},
                {"constraint bool_ne_reif(false,true,c);", "c = true;\nx = false;\ny = false;\n----------\n"
                                                           "% 4 solutions\n"
                                                           "c = true;\nx = true;\ny = true;\n----------\n"
                                                           "==========\n"},
                {"constraint bool_gt_imp(x,false,c);", "c = false;\nx = false;\ny = false;\n----------\n"
                                                       "% 6 solutions\n"
                                                       "c = true;\nx = true;\ny = true;\n----------\n"
                                                       "==========\n"}};
            for (const Case& test : cases) {
                const std::string source = std::string("var bool: x :: output_var; "
                                                       "var bool: y :: output_var; "
                                                       "var bool: c :: output_var; ") +
                                           test.constraint +
                                           " solve :: bool_search([x,y,c],input_order,indomain_min,complete) satisfy;";
                if (!matches_expected_at_all_levels(source, test.expected))
                    return false;
            }
            const char* aliases = "var bool: x :: output_var; var bool: y :: output_var; "
                                  "constraint bool_eq(x,y); "
                                  "constraint gecode_bool_eq(x,y); "
                                  "constraint fzn_bool_eq(x,y); "
                                  "solve :: bool_search([x,y],input_order,indomain_min,complete) "
                                  "satisfy;";
            // The three spellings record one canonical operation, which CSE
            // (from O2) merges.
            for (unsigned int level = 0; level < 4; level++) {
                const RunResult identity = run_route(aliases, static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                const bool cse = level >= 2;
                if (!identity.output.contains(cse ? " operations=2 " : " operations=4 ") ||
                    !identity.output.contains(cse ? " common_operations=2" : " common_operations=0") ||
                    solution_summary(identity.output) != "x = false;\ny = false;\n----------\n"
                                                         "x = true;\ny = true;\n----------\n"
                                                         "==========\n" ||
                    !identity.errors.empty())
                    return false;
            }
            return true;
        }
    } model_boolean_relations;

    class ModelBooleanLogic : public Base {
    public:
        ModelBooleanLogic() : Base("FlatZinc::Model::BooleanLogic") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"var bool:a::output_var;var bool:b::output_var;"
                 "var bool:r::output_var;constraint bool_and(a,b,r)::defines_var(r);"
                 "solve::bool_search([a,b,r],input_order,indomain_min,complete) satisfy;",
                 "a = false;\nb = false;\nr = false;\n----------\n"
                 "% 4 solutions\n"
                 "a = true;\nb = true;\nr = true;\n----------\n"
                 "==========\n"},
                {"var bool:b::output_var;var bool:r::output_var;"
                 "constraint bool_xor(true,b,r);"
                 "solve::bool_search([b,r],input_order,indomain_min,complete) satisfy;",
                 "b = false;\nr = true;\n----------\n"
                 "b = true;\nr = false;\n----------\n"
                 "==========\n"},
                {"var bool:a::output_var;var bool:r::output_var;"
                 "constraint bool_not(a,r);"
                 "solve::bool_search([a,r],input_order,indomain_min,complete) satisfy;",
                 "a = false;\nr = true;\n----------\n"
                 "a = true;\nr = false;\n----------\n"
                 "==========\n"},
                {"var bool:a::output_var;var bool:b::output_var;"
                 "var bool:r::output_var;constraint bool_left_imp(a,b,r);"
                 "solve::bool_search([a,b,r],input_order,indomain_min,complete) satisfy;",
                 "a = false;\nb = false;\nr = true;\n----------\n"
                 "% 4 solutions\n"
                 "a = true;\nb = true;\nr = true;\n----------\n"
                 "==========\n"},
                {"var bool:a::output_var;var bool:b::output_var;"
                 "var bool:r::output_var;constraint bool_right_imp(a,b,r);"
                 "solve::bool_search([a,b,r],input_order,indomain_min,complete) satisfy;",
                 "a = false;\nb = false;\nr = true;\n----------\n"
                 "% 4 solutions\n"
                 "a = true;\nb = true;\nr = true;\n----------\n"
                 "==========\n"},
                {"var bool:a::output_var;var bool:b::output_var;"
                 "var bool:c::output_var;constraint bool_and_imp(a,b,c);"
                 "solve::bool_search([a,b,c],input_order,indomain_min,complete) satisfy;",
                 "a = false;\nb = false;\nc = false;\n----------\n"
                 "% 5 solutions\n"
                 "a = true;\nb = true;\nc = true;\n----------\n"
                 "==========\n"},
                {"var bool:a::output_var;var bool:b::output_var;"
                 "var bool:c::output_var;constraint bool_or_imp(a,b,c);"
                 "solve::bool_search([a,b,c],input_order,indomain_min,complete) satisfy;",
                 "a = false;\nb = false;\nc = false;\n----------\n"
                 "% 7 solutions\n"
                 "a = true;\nb = true;\nc = true;\n----------\n"
                 "==========\n"},
                {"var bool:a::output_var;var bool:b::output_var;"
                 "var bool:c::output_var;constraint bool_xor_imp(a,b,c);"
                 "solve::bool_search([a,b,c],input_order,indomain_min,complete) satisfy;",
                 "a = false;\nb = false;\nc = false;\n----------\n"
                 "% 6 solutions\n"
                 "a = true;\nb = true;\nc = false;\n----------\n"
                 "==========\n"},
                {"constraint bool_clause([],[]);solve satisfy;", "=====UNSATISFIABLE=====\n"},
                {"var bool:a::output_var;constraint bool_clause([a],[]);"
                 "solve::bool_search([a],input_order,indomain_min,complete) satisfy;",
                 "a = true;\n----------\n==========\n"},
                {"var bool:a::output_var;var bool:b::output_var;"
                 "var bool:c::output_var;constraint bool_clause_reif([a,false],"
                 "[b,true],c);solve::bool_search([a,b,c],input_order,"
                 "indomain_min,complete) satisfy;",
                 "a = false;\nb = false;\nc = true;\n----------\n"
                 "% 4 solutions\n"
                 "a = true;\nb = true;\nc = true;\n----------\n"
                 "==========\n"},
                {"var bool:a::output_var;constraint bool_clause_imp([a],[],true);"
                 "solve::bool_search([a],input_order,indomain_min,complete) satisfy;",
                 "a = true;\n----------\n==========\n"},
                {"constraint bool_clause_reif([],[],false);solve satisfy;", "----------\n==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            const char* implication = "var bool:a::output_var;var bool:c::output_var;"
                                      "constraint bool_clause_imp([a],[],c);"
                                      "solve::bool_search([a,c],input_order,indomain_min,complete) satisfy;";
            for (unsigned int level = 0; level < 4; level++) {
                const RunResult modeled = run_route(implication, static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                if (!modeled.output.contains("a = true;\nc = false;") ||
                    !modeled.output.contains("%%%mzn-stat: solutions=3"))
                    return false;
            }
            return true;
        }
    } model_boolean_logic;

    class ModelSearchCompletion : public Base {
        /// How a random search run is compared with its expectations.
        enum class Expectation {
            Exact,  ///< The solution summary.
            Sorted, ///< The summary of the sorted solutions.
            Optimum ///< The prefix of the last solution.
        };

        static bool
        check_random_searches() {
            struct Case {
                const char* source;
                /// The expectations for the seeds 1, 17, and 31.
                std::array<const char*, 3> expected;
                Expectation expectation = Expectation::Exact;
            };
            const Case cases[] = {
                // Two nonempty annotations must continue the same stream.
                {"var 0..1: x :: output_var; var 0..1: y :: output_var; "
                 "solve :: seq_search(["
                 "int_search([x],input_order,indomain_random,complete),"
                 "int_search([y],input_order,indomain_random,complete)]) satisfy;",
                 {"x = 1;\ny = 0;\n----------\n"
                  "% 4 solutions\n"
                  "x = 0;\ny = 1;\n----------\n"
                  "==========\n",
                  "x = 1;\ny = 0;\n----------\n"
                  "% 4 solutions\n"
                  "x = 0;\ny = 1;\n----------\n"
                  "==========\n",
                  "x = 0;\ny = 1;\n----------\n"
                  "% 4 solutions\n"
                  "x = 1;\ny = 0;\n----------\n"
                  "==========\n"}},
                // Both built-in variable-selector record families.
                {"array[1..2] of var 0..1: x :: output_array([1..2]); "
                 "array[1..2] of var bool: b :: output_array([1..2]); "
                 "solve :: seq_search([int_search(x,random,indomain_min,complete),"
                 "bool_search(b,random,indomain_min,complete)]) satisfy;",
                 {"b = array1d(1..2, [false, false]);\nx = array1d(1..2, [0, 0]);\n----------\n"
                  "% 16 solutions\n"
                  "b = array1d(1..2, [true, true]);\nx = array1d(1..2, [1, 1]);\n----------\n"
                  "==========\n",
                  "b = array1d(1..2, [false, false]);\nx = array1d(1..2, [0, 0]);\n----------\n"
                  "% 16 solutions\n"
                  "b = array1d(1..2, [true, true]);\nx = array1d(1..2, [1, 1]);\n----------\n"
                  "==========\n",
                  "b = array1d(1..2, [false, false]);\nx = array1d(1..2, [0, 0]);\n----------\n"
                  "% 16 solutions\n"
                  "b = array1d(1..2, [true, true]);\nx = array1d(1..2, [1, 1]);\n----------\n"
                  "==========\n"}},
                // The callback path for Boolean random values, and combined selectors.
                {"array[1..2] of var 0..1: x :: output_array([1..2]); "
                 "array[1..2] of var bool: b :: output_array([1..2]); "
                 "solve :: seq_search([int_search(x,random,indomain_random,complete),"
                 "bool_search(b,random,indomain_random,complete)]) satisfy;",
                 {"b = array1d(1..2, [false, false]);\nx = array1d(1..2, [1, 1]);\n----------\n"
                  "% 16 solutions\n"
                  "b = array1d(1..2, [true, true]);\nx = array1d(1..2, [0, 0]);\n----------\n"
                  "==========\n",
                  "b = array1d(1..2, [false, true]);\nx = array1d(1..2, [1, 0]);\n----------\n"
                  "% 16 solutions\n"
                  "b = array1d(1..2, [true, false]);\nx = array1d(1..2, [0, 0]);\n----------\n"
                  "==========\n",
                  "b = array1d(1..2, [true, true]);\nx = array1d(1..2, [0, 1]);\n----------\n"
                  "% 16 solutions\n"
                  "b = array1d(1..2, [false, false]);\nx = array1d(1..2, [1, 0]);\n----------\n"
                  "==========\n"}},
                {"var bool: x :: output_var; var bool: y :: output_var; "
                 "solve :: seq_search([bool_search([x],input_order,indomain_random,complete),"
                 "bool_search([y],input_order,indomain_random,complete)]) satisfy;",
                 {"x = true;\ny = false;\n----------\n"
                  "% 4 solutions\n"
                  "x = false;\ny = true;\n----------\n"
                  "==========\n",
                  "x = true;\ny = false;\n----------\n"
                  "% 4 solutions\n"
                  "x = false;\ny = true;\n----------\n"
                  "==========\n",
                  "x = false;\ny = true;\n----------\n"
                  "% 4 solutions\n"
                  "x = true;\ny = false;\n----------\n"
                  "==========\n"}},
                {"var 0..4: x :: output_var; var 0..4: y :: output_var; "
                 "solve :: seq_search([int_assign([x],indomain_random),"
                 "int_assign([y],indomain_random)]) satisfy;",
                 {"x = 2;\ny = 1;\n----------\n==========\n", "x = 4;\ny = 0;\n----------\n==========\n",
                  "x = 0;\ny = 4;\n----------\n==========\n"}},
                {"var 0..1: x :: output_var; var 0..1: y :: output_var; "
                 "var bool: b :: output_var; solve :: seq_search(["
                 "int_search([x],input_order,indomain_random,complete),"
                 "int_default_search(input_order,indomain_random)]) satisfy;",
                 {"b = false;\nx = 1;\ny = 0;\n----------\n"
                  "% 8 solutions\n"
                  "b = true;\nx = 0;\ny = 1;\n----------\n"
                  "==========\n",
                  "b = false;\nx = 1;\ny = 0;\n----------\n"
                  "% 8 solutions\n"
                  "b = true;\nx = 0;\ny = 1;\n----------\n"
                  "==========\n",
                  "b = false;\nx = 0;\ny = 1;\n----------\n"
                  "% 8 solutions\n"
                  "b = false;\nx = 1;\ny = 0;\n----------\n"
                  "==========\n"}},
                // Random completion must consume the stream also after root cloning.
                {"var 0..2: x :: output_var; var 0..2: y :: output_var; "
                 "var 0..3: aux :: var_is_introduced; var bool: baux :: var_is_introduced; "
                 "solve :: seq_search([int_search([x,y],input_order,indomain_random,complete),"
                 "int_default_search(random,indomain_random),"
                 "bool_default_search(random,indomain_random)]) satisfy;",
                 {"x = 1;\ny = 1;\n----------\n"
                  "% 9 solutions\n"
                  "x = 0;\ny = 0;\n----------\n"
                  "==========\n",
                  "x = 2;\ny = 1;\n----------\n"
                  "% 9 solutions\n"
                  "x = 0;\ny = 0;\n----------\n"
                  "==========\n",
                  "x = 0;\ny = 1;\n----------\n"
                  "% 9 solutions\n"
                  "x = 1;\ny = 1;\n----------\n"
                  "==========\n"}},
                {"var 0..3: x :: output_var; var 0..3: aux :: var_is_introduced; "
                 "var bool: baux :: var_is_introduced; solve :: seq_search(["
                 "int_search([x],input_order,indomain_random,complete),"
                 "int_default_search(random,indomain_random),"
                 "bool_default_search(random,indomain_random)]) minimize x;",
                 {"x = 2;\n----------\n% 3 solutions\nx = 0;\n----------\n==========\n",
                  "x = 3;\n----------\n% 3 solutions\nx = 0;\n----------\n==========\n",
                  "x = 0;\n----------\n==========\n"}},
                // Rank-only native and Model graph decompositions search different
                // witnesses: preserve visible multiplicity and optimum, not order.
                {"var 0..1: x :: output_var; array[1..3] of var bool: e :: output_array([1..3]); "
                 "constraint gecode_reachable([1,2,3],[2,3,1],1,[true,true,true],e); "
                 "solve :: seq_search([int_search([x],input_order,indomain_random,complete),"
                 "bool_search(e,random,indomain_random,complete),"
                 "int_default_search(random,indomain_random)]) satisfy;",
                 {"e = array1d(1..3, [false, true, true]);\nx = 0;\n----------\n"
                  "% 8 solutions\n"
                  "e = array1d(1..3, [true, true, true]);\nx = 1;\n----------\n"
                  "==========\n",
                  "e = array1d(1..3, [false, true, true]);\nx = 0;\n----------\n"
                  "% 8 solutions\n"
                  "e = array1d(1..3, [true, true, true]);\nx = 1;\n----------\n"
                  "==========\n",
                  "e = array1d(1..3, [false, true, true]);\nx = 0;\n----------\n"
                  "% 8 solutions\n"
                  "e = array1d(1..3, [true, true, true]);\nx = 1;\n----------\n"
                  "==========\n"},
                 Expectation::Sorted},
                {"var -10..10: c :: output_var; array[1..3] of var bool: e :: output_array([1..3]); "
                 "constraint gecode_wst(3,3,[1,1,2],[2,3,3],[-4,5,1],e,c); "
                 "solve :: seq_search([bool_search(e,random,indomain_random,complete),"
                 "int_default_search(random,indomain_random)]) minimize c;",
                 {"c = -3;\n", "c = -3;\n", "c = -3;\n"},
                 Expectation::Optimum},
#ifdef GECODE_HAS_SET_VARS
                {"var 0..1: x :: output_var; "
                 "array[1..2] of var set of 1..1: s :: output_array([1..2]); "
                 "var set of 1..2: hidden :: var_is_introduced; "
                 "solve :: seq_search([int_search([x],input_order,indomain_random,complete),"
                 "set_search(s,random,indomain_min,complete),"
                 "set_default_search(random,indomain_min)]) satisfy;",
                 {"s = array1d(1..2, [1..1, 1..1]);\nx = 1;\n----------\n"
                  "% 8 solutions\n"
                  "s = array1d(1..2, [{}, {}]);\nx = 0;\n----------\n"
                  "==========\n",
                  "s = array1d(1..2, [1..1, 1..1]);\nx = 1;\n----------\n"
                  "% 8 solutions\n"
                  "s = array1d(1..2, [{}, {}]);\nx = 0;\n----------\n"
                  "==========\n",
                  "s = array1d(1..2, [1..1, 1..1]);\nx = 0;\n----------\n"
                  "% 8 solutions\n"
                  "s = array1d(1..2, [{}, {}]);\nx = 1;\n----------\n"
                  "==========\n"}},
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                {"var 0..1: x :: output_var; "
                 "array[1..2] of var 1.0..1.0000000000000004: f :: output_array([1..2]); "
                 "var 0.0..1.0: hidden :: var_is_introduced; "
                 "solve :: seq_search([int_search([x],input_order,indomain_random,complete),"
                 "float_search(f,0.0001,random,indomain_split,complete),"
                 "float_default_search(random,indomain_split)]) satisfy;",
                 {"f = array1d(1..2, [1.0, 1.0]);\nx = 1;\n----------\n"
                  "% 8 solutions\n"
                  "f = array1d(1..2, [1.0000000000000002, 1.0000000000000002]);\nx = 0;\n----------\n"
                  "==========\n",
                  "f = array1d(1..2, [1.0, 1.0]);\nx = 1;\n----------\n"
                  "% 8 solutions\n"
                  "f = array1d(1..2, [1.0000000000000002, 1.0000000000000002]);\nx = 0;\n----------\n"
                  "==========\n",
                  "f = array1d(1..2, [1.0, 1.0]);\nx = 0;\n----------\n"
                  "% 8 solutions\n"
                  "f = array1d(1..2, [1.0000000000000002, 1.0000000000000002]);\nx = 1;\n----------\n"
                  "==========\n"}},
#endif
            };
            const unsigned int seeds[] = {1U, 17U, 31U};
            for (unsigned int seed_index = 0; seed_index < 3; seed_index++) {
                const unsigned int seed = seeds[seed_index];
                const std::vector<std::string> options{"-a", "-r", std::to_string(seed)};
                for (const Case& test : cases) {
                    const std::string expected = test.expected[seed_index];
                    for (unsigned int level = 0; level < 4; level++) {
                        const RunResult modeled =
                            run_route(test.source, static_cast<Gecode::ModelCompileLevel>(level), options, true);
                        const std::string actual = test.expectation == Expectation::Sorted
                                                       ? sorted_solution_summary(modeled.output)
                                                       : solution_summary(modeled.output);
                        const bool matches = test.expectation == Expectation::Optimum
                                                 ? has_last_solution_prefix(modeled.output, expected)
                                                 : actual == expected;
                        if (!modeled.errors.empty() || !matches ||
                            without_statistics(modeled.repeated_output) != without_statistics(modeled.output)) {
                            olog << "Random search O" << level << ", seed " << seed << ": " << test.source
                                 << "\nModel:\n"
                                 << modeled.output << "Repeated:\n"
                                 << modeled.repeated_output << modeled.errors;
                            return false;
                        }
                    }
                }
            }
            return true;
        }

    public:
        ModelSearchCompletion() : Base("FlatZinc::Model::SearchCompletion") {}
        bool
        run() override {
            struct Case {
                const char* source;
                std::vector<std::string> options;
                const char* expected;
                const char* errors = "";
            };
            const Case cases[] = {{"var 0..1: x :: output_var; var bool: b :: output_var; "
                                   "solve satisfy;",
                                   {},
                                   "b = false;\nx = 0;\n----------\n"},
                                  {"var 0..1: x :: output_var; var 0..1: y :: output_var; "
                                   "var int: alias = x; var bool: b :: output_var; "
                                   "solve :: seq_search(["
                                   "int_search([1,alias],input_order,indomain_max,complete),"
                                   "seq_search([bool_search([true,b],input_order,indomain_min,complete)])"
                                   "]) satisfy;",
                                   {"-a"},
                                   "b = false;\nx = 1;\ny = 0;\n----------\n"
                                   "% 8 solutions\n"
                                   "b = true;\nx = 0;\ny = 1;\n----------\n"
                                   "==========\n"},
                                  {"var 0..1: x :: output_var; var 0..1: y :: output_var; "
                                   "solve :: int_assign([0,x],indomain_max) satisfy;",
                                   {},
                                   "x = 1;\ny = 0;\n----------\n"},
                                  {"var 0..1: x :: output_var; "
                                   "var 0..1: aux :: var_is_introduced; "
                                   "var 0..1: dependent :: is_defined_var :: var_is_introduced; "
                                   "var bool: baux :: var_is_introduced; "
                                   "var bool: bdependent :: is_defined_var :: var_is_introduced; "
                                   "solve satisfy;",
                                   {"-a"},
                                   "x = 0;\n----------\nx = 1;\n----------\n==========\n"},
                                  {"var 0..2: x :: output_var; var int: alias = x; "
                                   "var 0..1: aux :: var_is_introduced; solve minimize alias;",
                                   {},
                                   "x = 0;\n----------\n==========\n"},
                                  {"var 0..1: x :: output_var; var bool: b :: output_var; "
                                   "solve :: seq_search([unknown_search,"
                                   "int_default_search(input_order,indomain_max),"
                                   "bool_default_search(input_order,indomain_max)]) satisfy;",
                                   {},
                                   "b = true;\nx = 1;\n----------\n",
                                   "Warning, ignored search annotation: unknown_search\n"}};
            for (const Case& test : cases) {
                if (!matches_expected_at_all_levels(test.source, test.expected, test.options, test.errors))
                    return false;
            }
            const char* int_variable_selectors[] = {
                "action_max",   "action_min",       "action_size_max", "action_size_min", "afc_max",    "afc_min",
                "afc_size_max", "afc_size_min",     "anti_first_fail", "dom_w_deg",       "first_fail", "largest",
                "max_regret",   "most_constrained", "occurrence",      "random",          "smallest"};
            const char* bool_variable_selectors[] = {
                "action_max",   "action_size_max",  "afc_max",    "afc_min",    "afc_size_max",
                "afc_size_min", "anti_first_fail",  "dom_w_deg",  "first_fail", "largest",
                "max_regret",   "most_constrained", "occurrence", "random",     "smallest"};
            const std::string int_pair = "var 0..1: x :: output_var; var 0..1: y :: output_var; ";
            const std::string bool_pair = "var bool: x :: output_var; var bool: y :: output_var; ";
            const char* int_in_order = "x = 0;\ny = 0;\n----------\n"
                                       "% 4 solutions\n"
                                       "x = 1;\ny = 1;\n----------\n"
                                       "==========\n";
            const char* bool_in_order = "x = false;\ny = false;\n----------\n"
                                        "% 4 solutions\n"
                                        "x = true;\ny = true;\n----------\n"
                                        "==========\n";
            for (const char* selector : int_variable_selectors)
                if (!matches_expected_at_all_levels(int_pair + "solve :: int_search([x,y]," + selector +
                                                        ",indomain_min,complete) satisfy;",
                                                    int_in_order))
                    return false;
            for (const char* selector : bool_variable_selectors)
                if (!matches_expected_at_all_levels(bool_pair + "solve :: bool_search([x,y]," + selector +
                                                        ",indomain_min,complete) satisfy;",
                                                    bool_in_order))
                    return false;
            struct ValueCase {
                const char* selector;
                const char* int_expected;
                const char* bool_expected;
            };
            const ValueCase value_cases[] = {{"indomain", int_in_order, bool_in_order},
                                             {"indomain_median", int_in_order, bool_in_order},
                                             {"indomain_random",
                                              "x = 0;\ny = 1;\n----------\n"
                                              "% 4 solutions\n"
                                              "x = 1;\ny = 1;\n----------\n"
                                              "==========\n",
                                              "x = false;\ny = true;\n----------\n"
                                              "% 4 solutions\n"
                                              "x = true;\ny = true;\n----------\n"
                                              "==========\n"},
                                             {"indomain_reverse_split",
                                              "x = 1;\ny = 1;\n----------\n"
                                              "% 4 solutions\n"
                                              "x = 0;\ny = 0;\n----------\n"
                                              "==========\n",
                                              "x = true;\ny = true;\n----------\n"
                                              "% 4 solutions\n"
                                              "x = false;\ny = false;\n----------\n"
                                              "==========\n"},
                                             {"indomain_split", int_in_order, bool_in_order}};
            for (const ValueCase& test : value_cases)
                if (!matches_expected_at_all_levels(int_pair + "solve :: int_search([x,y],input_order," +
                                                        test.selector + ",complete) satisfy;",
                                                    test.int_expected) ||
                    !matches_expected_at_all_levels(bool_pair + "solve :: bool_search([x,y],input_order," +
                                                        test.selector + ",complete) satisfy;",
                                                    test.bool_expected))
                    return false;
            struct AssignCase {
                const char* selector;
                const char* expected;
            };
            const AssignCase assignments[] = {{"indomain_min", "x = 0;\ny = 0;\n----------\n==========\n"},
                                              {"indomain_max", "x = 1;\ny = 1;\n----------\n==========\n"},
                                              {"indomain_median", "x = 0;\ny = 0;\n----------\n==========\n"},
                                              {"indomain_random", "x = 0;\ny = 1;\n----------\n==========\n"}};
            for (const AssignCase& assignment : assignments)
                if (!matches_expected_at_all_levels(int_pair + "solve :: int_assign([x,y]," + assignment.selector +
                                                        ") satisfy;",
                                                    assignment.expected))
                    return false;
            const unsigned int width = 2048;
            std::ostringstream wide;
            for (unsigned int i = 0; i < width; i++)
                wide << "var 0..0: x" << i << ";\n";
            for (unsigned int i = 0; i < width; i++)
                wide << "var int: a" << i << " = x" << i << ";\n";
            wide << "solve satisfy;\n";
            const RunResult wide_result = run_route(wide.str().c_str(), Gecode::ModelCompileLevel::Direct);
            if (occurrences(wide_result.output, "----------\n") != 1)
                return false;
            const char* random = "var 0..9: x :: output_var; var 0..9: y :: output_var; "
                                 "solve :: int_search([x,y],random,indomain_random,complete) "
                                 "satisfy;";
            const RunResult repeated = run_route(random, Gecode::ModelCompileLevel::Direct, {}, true);
            const char* random_auxiliary = "var 0..9: aux :: var_is_introduced; "
                                           "solve :: int_default_search(random,indomain_random) satisfy;";
            const RunResult repeated_auxiliary =
                run_route(random_auxiliary, Gecode::ModelCompileLevel::Direct, {}, true);
            return without_statistics(repeated.output, KeptStatistics::Search) ==
                       without_statistics(repeated.repeated_output, KeptStatistics::Search) &&
                   without_statistics(repeated_auxiliary.output, KeptStatistics::Search) ==
                       without_statistics(repeated_auxiliary.repeated_output, KeptStatistics::Search) &&
                   check_random_searches();
        }
    } model_search_completion;

    class ModelSearchPolicies : public Base {
    public:
        ModelSearchPolicies() : Base("FlatZinc::Model::SearchPolicies") {}
        bool
        run() override {
            const char* binary = "var 0..1: x :: output_var; var 0..1: y :: output_var; "
                                 "constraint int_lin_ge([1,1],[x,y],1); "
                                 "constraint int_lin_ge([1,-1],[x,y],0); ";
            const char* queens = "predicate all_different_int(array[int] of var int: x); "
                                 "var 0..3: x0 :: output_var; var 0..3: x1 :: output_var; "
                                 "var 0..3: x2 :: output_var; var 0..3: x3 :: output_var; "
                                 "constraint all_different_int([x0,x1,x2,x3]); "
                                 "constraint int_lin_ne([1,-1],[x0,x1],-1); "
                                 "constraint int_lin_ne([1,-1],[x0,x1],1); "
                                 "constraint int_lin_ne([1,-1],[x0,x2],-2); "
                                 "constraint int_lin_ne([1,-1],[x0,x2],2); "
                                 "constraint int_lin_ne([1,-1],[x0,x3],-3); "
                                 "constraint int_lin_ne([1,-1],[x0,x3],3); "
                                 "constraint int_lin_ne([1,-1],[x1,x2],-1); "
                                 "constraint int_lin_ne([1,-1],[x1,x2],1); "
                                 "constraint int_lin_ne([1,-1],[x1,x3],-2); "
                                 "constraint int_lin_ne([1,-1],[x1,x3],2); "
                                 "constraint int_lin_ne([1,-1],[x2,x3],-1); "
                                 "constraint int_lin_ne([1,-1],[x2,x3],1); ";
            const char* queens_solution = "x0 = 1;\nx1 = 3;\nx2 = 0;\nx3 = 2;\n----------\n";
            struct Case {
                std::string source;
                std::vector<std::string> options;
                const char* expected;
                bool expect_restart;
                bool all_levels;
            };
            const Case cases[] = {
                {"var 0..1: x :: output_var; "
                 "solve :: int_search([x],input_order,indomain_max,complete) "
                 "satisfy;",
                 {"-f"},
                 "x = 1;\n----------\n",
                 false,
                 false},
                {std::string(binary) + "solve :: int_search([x,y],input_order,indomain_min,complete) "
                                       "minimize x;",
                 {"-restart", "luby", "-restart-scale", "1", "-restart-limit", "16"},
                 "x = 1;\ny = 0;\n----------\n==========\n",
                 true,
                 true},
                {std::string(binary) + "solve :: int_search([x,y],input_order,indomain_min,complete) "
                                       "satisfy;",
                 {"-restart", "constant", "-restart-scale", "1", "-restart-limit", "1", "-nogoods", "-nogoods-limit",
                  "8"},
                 "x = 1;\ny = 0;\n----------\n",
                 true,
                 true},
                {std::string(queens) + "solve :: seq_search([restart_geometric(1.5,1),"
                                       "int_search([x0,x1,x2,x3],input_order,indomain_min,complete)]) "
                                       "satisfy;",
                 {"-restart-limit", "16"},
                 queens_solution,
                 true,
                 false},
                {std::string(queens) + "solve :: seq_search([restart_luby(1),"
                                       "int_search([x0,x1,x2,x3],input_order,indomain_min,complete)]) "
                                       "satisfy;",
                 {"-restart-limit", "16"},
                 queens_solution,
                 true,
                 false},
                {std::string(queens) + "solve :: seq_search([restart_linear(1),"
                                       "int_search([x0,x1,x2,x3],input_order,indomain_min,complete)]) "
                                       "satisfy;",
                 {"-restart-limit", "16"},
                 queens_solution,
                 true,
                 false},
                {std::string(queens) + "solve :: seq_search([restart_constant(1),"
                                       "relax_and_reconstruct([x0,x1,x2,x3],100,[1,3,0,2]),"
                                       "int_search([x0,x1,x2,x3],input_order,indomain_min,complete)]) "
                                       "satisfy;",
                 {"-restart-limit", "16"},
                 queens_solution,
                 true,
                 true},
                // A literal in the LNS variables drops its initial value
                {"var 0..1: x :: output_var; "
                 "solve :: seq_search([restart_constant(1),relax_and_reconstruct([1,x],100,[1,0]),"
                 "int_search([x],input_order,indomain_min,complete)]) satisfy;",
                 {"-restart-limit", "16"},
                 "x = 0;\n----------\n",
                 false,
                 true},
                {std::string(queens) + "solve :: seq_search([restart_none,restart_constant(1),"
                                       "int_search([x0,x1,x2,x3],input_order,indomain_min,complete)]) "
                                       "satisfy;",
                 {"-restart", "constant", "-restart-scale", "1"},
                 queens_solution,
                 false,
                 true},
                {std::string(queens) + "solve :: seq_search([restart_constant(1),restart_none,"
                                       "int_search([x0,x1,x2,x3],input_order,indomain_min,complete)]) "
                                       "satisfy;",
                 {"-restart", "constant", "-restart-scale", "1"},
                 queens_solution,
                 false,
                 true}};
            for (const Case& test : cases) {
                const unsigned int levels = test.all_levels ? 4U : 1U;
                for (unsigned int level = 0; level < levels; level++) {
                    const RunResult modeled =
                        run_route(test.source.c_str(), static_cast<Gecode::ModelCompileLevel>(level), test.options);
                    if ((solution_summary(modeled.output) != test.expected) ||
                        (test.expect_restart == has_stat(modeled.output, "restarts", 0)) || !modeled.errors.empty())
                        return false;
                }
            }
            return model_route_fails("var 0..1: x; solve :: relax_and_reconstruct([x],50,[0,1]) "
                                     "satisfy;",
                                     "initial solution size does not match");
        }
    } model_search_policies;

    /// The AFC decay of the root of \a source compiled with -decay 0.5
    double
    default_search_decay(const char* source) {
        return compile_model_route(source, {"-decay", "0.5"}).root()->afc_decay();
    }

    class ModelDefaultSearchDecay : public Base {
    public:
        ModelDefaultSearchDecay() : Base("FlatZinc::Model::DefaultSearchDecay") {}
        bool
        run() override {
            return ModelSupport::check(default_search_decay("var 0..1: x :: output_var;\n"
                                                            "var bool: b :: output_var;\n"
                                                            "solve satisfy;\n") == 0.5,
                                       "the mixed default search uses -decay") &&
                   ModelSupport::check(default_search_decay("var 0..1: x :: output_var;\nsolve satisfy;\n") == 0.5,
                                       "the integer default search uses -decay") &&
                   ModelSupport::check(default_search_decay("var bool: b :: output_var;\nsolve satisfy;\n") == 0.5,
                                       "the Boolean default search uses -decay")
#ifdef GECODE_HAS_SET_VARS
                   && ModelSupport::check(default_search_decay("var set of 1..2: s :: output_var;\nsolve satisfy;\n") ==
                                              0.5,
                                          "the set default search uses -decay")
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                   // The float default search selects by size and posts no AFC
                   // selector.
                   &&
                   ModelSupport::check(default_search_decay("var 0.0..1.0: f :: output_var;\nsolve satisfy;\n") == 1.0,
                                       "the float default search keeps the default AFC decay")
#endif
                ;
        }
    } model_default_search_decay;

#ifdef GECODE_HAS_FLOAT_VARS
    /// Float declarations with \a annotation on which selecting the smallest
    /// domain branches on x first, while selecting by AFC over size branches
    /// on y first
    std::string
    selector_sensitive_floats(const std::string& annotation) {
        const std::string end = " :: " + annotation + ";\n";
        return "var 0.0..2.0: x" + end + "var 0.0..6.0: y" + end + "var 0.0..100.0: v" + end + "var 0.0..100.0: w" +
               end +
               "constraint float_lin_le([-2.0,-1.0],[x,y],-6.0);\n"
               "constraint float_lin_le([1.0,1.0],[y,v],100.0);\n"
               "constraint float_lin_le([1.0,1.0],[y,w],100.0);\n";
    }

    class ModelFloatDefaultSearch : public Base {
    public:
        ModelFloatDefaultSearch() : Base("FlatZinc::Model::FloatDefaultSearch") {}
        bool
        run() override {
            const std::string solution = selector_sensitive_floats("output_var") + "solve satisfy;\n";
            return ModelSupport::check(
                matches_expected_at_all_levels(
                    solution, "v = 0.0;\nw = 0.0;\nx = 0.0;\ny = 5.999999999999999;\n----------\n", {}),
                "the float default search selects the smallest domain");
        }
    } model_float_default_search;
#endif

    /// The text that the first two alternatives of the first choice of
    /// \a source print, or nothing when the root does not branch
    std::optional<std::pair<std::string, std::string>>
    first_choice_text(const char* source) {
        const Gecode::CompiledModel compiled = compile_model_route(source);
        std::unique_ptr<Gecode::ModelSpace> root = compiled.root();
        if (root->status() != Gecode::SS_BRANCH)
            return std::nullopt;
        std::unique_ptr<const Gecode::Choice> choice(root->choice());
        std::ostringstream left, right;
        root->Gecode::Space::print(*choice, 0, left);
        root->Gecode::Space::print(*choice, 1, right);
        return std::pair(left.str(), right.str());
    }

    /// Whether the first choice of \a source prints \a first and \a second
    /// for its first two alternatives
    bool
    first_choice_prints(const char* source, const std::string& first, const std::string& second) {
        return first_choice_text(source) == std::pair(first, second);
    }

    class ModelIntRelationNames : public Base {
    public:
        ModelIntRelationNames() : Base("FlatZinc::Model::IntRelationNames") {}
        bool
        run() override {
            return ModelSupport::check(first_choice_prints("var 1..4: x :: output_var;\n"
                                                           "solve :: int_search([x], input_order, "
                                                           "indomain_reverse_split, complete) satisfy;\n",
                                                           "x > 2", "x <= 2"),
                                       "int_search with indomain_reverse_split prints FlatZinc relations") &&
                   ModelSupport::check(first_choice_prints("var 1..4: x :: output_var;\n"
                                                           "solve :: int_search([x], input_order, indomain, "
                                                           "complete) satisfy;\n",
                                                           "x = 1", "x = 2"),
                                       "the native int_search fallback prints FlatZinc relations") &&
                   ModelSupport::check(
                       first_choice_prints("var 1..4: x :: output_var;\nsolve satisfy;\n", "x = 1", "x != 1"),
                       "the integer default search prints FlatZinc relations") &&
                   ModelSupport::check(first_choice_prints("var 1..4: x :: output_var;\n"
                                                           "solve :: int_default_search(input_order, "
                                                           "indomain_split) satisfy;\n",
                                                           "x <= 2", "x > 2"),
                                       "int_default_search prints FlatZinc relations") &&
                   ModelSupport::check(first_choice_prints("var 0..1: o :: output_var;\n"
                                                           "var 1..4: t :: var_is_introduced;\n"
                                                           "solve minimize o;\n",
                                                           "t = 1", "t != 1"),
                                       "the auxiliary integer search prints FlatZinc relations") &&
                   ModelSupport::check(
                       first_choice_prints("var 1..4: o :: output_var;\nsolve maximize o;\n", "o = 4", "o != 4"),
                       "the integer objective branching prints FlatZinc relations");
        }
    } model_int_relation_names;

    class ModelBoolRelationNames : public Base {
    public:
        ModelBoolRelationNames() : Base("FlatZinc::Model::BoolRelationNames") {}
        bool
        run() override {
            const auto random = first_choice_text("var bool: b :: output_var;\n"
                                                  "solve :: bool_search([b], input_order, indomain_random, "
                                                  "complete) satisfy;\n");
            return ModelSupport::check(first_choice_prints("var bool: b :: output_var;\n"
                                                           "solve :: bool_search([b], input_order, "
                                                           "indomain_reverse_split, complete) satisfy;\n",
                                                           "b > 1", "b <= 1"),
                                       "bool_search with indomain_reverse_split prints FlatZinc relations") &&
                   ModelSupport::check((random == std::pair<std::string, std::string>("b = 0", "b != 0")) ||
                                           (random == std::pair<std::string, std::string>("b = 1", "b != 1")),
                                       "the native bool_search fallback prints FlatZinc relations") &&
                   ModelSupport::check(
                       first_choice_prints("var bool: b :: output_var;\nsolve satisfy;\n", "b = 0", "b != 0"),
                       "the Boolean default search prints FlatZinc relations") &&
                   ModelSupport::check(first_choice_prints("var bool: b :: output_var;\n"
                                                           "solve :: bool_default_search(input_order, "
                                                           "indomain_split) satisfy;\n",
                                                           "b <= 0", "b > 0"),
                                       "bool_default_search prints FlatZinc relations") &&
                   ModelSupport::check(first_choice_prints("var 0..1: o :: output_var;\n"
                                                           "var bool: c :: var_is_introduced;\n"
                                                           "solve minimize o;\n",
                                                           "c = 0", "c != 0"),
                                       "the auxiliary Boolean search prints FlatZinc relations");
        }
    } model_bool_relation_names;

#ifdef GECODE_HAS_FLOAT_VARS
    class ModelFloatChoiceNames : public Base {
    public:
        ModelFloatChoiceNames() : Base("FlatZinc::Model::FloatChoiceNames") {}
        bool
        run() override {
            return ModelSupport::check(first_choice_prints("var 0.0..1.0: x :: output_var;\n"
                                                           "solve :: float_search([x], 0.001, input_order, "
                                                           "indomain_reverse_split, complete) satisfy;\n",
                                                           "x >=0.5", "x <=0.5"),
                                       "float_search with indomain_reverse_split prints FlatZinc bounds") &&
                   ModelSupport::check(
                       first_choice_prints("var 0.0..1.0: x :: output_var;\nsolve satisfy;\n", "x <=0.5", "x >=0.5"),
                       "the float default search prints FlatZinc bounds") &&
                   ModelSupport::check(first_choice_prints("var 0..1: o :: output_var;\n"
                                                           "var 0.0..1.0: t :: var_is_introduced;\n"
                                                           "solve :: float_default_search(input_order, "
                                                           "indomain_reverse_split) minimize o;\n",
                                                           "t >=0.5", "t <=0.5"),
                                       "the auxiliary float search prints FlatZinc bounds") &&
                   ModelSupport::check(
                       first_choice_prints("var 0.0..1.0: x :: output_var;\nsolve maximize x;\n", "x >=0.5", "x <=0.5"),
                       "the float objective branching prints FlatZinc bounds");
        }
    } model_float_choice_names;
#endif

#ifdef GECODE_HAS_SET_VARS

    class ModelSetRelationNames : public Base {
    public:
        ModelSetRelationNames() : Base("FlatZinc::Model::SetRelationNames") {}
        bool
        run() override {
            return ModelSupport::check(first_choice_prints("var set of 1..3: s :: output_var;\n"
                                                           "solve :: set_search([s], input_order, indomain_min, "
                                                           "complete) satisfy;\n",
                                                           "s in 1", "s not in 1"),
                                       "set_search with indomain_min prints FlatZinc relations") &&
                   ModelSupport::check(first_choice_prints("var set of 1..3: s :: output_var;\n"
                                                           "solve :: set_search([s], input_order, outdomain_min, "
                                                           "complete) satisfy;\n",
                                                           "s not in 1", "s in 1"),
                                       "set_search with outdomain_min prints FlatZinc relations") &&
                   ModelSupport::check(first_choice_prints("var set of 1..3: s :: output_var;\n"
                                                           "solve :: set_default_search(input_order, outdomain_min) "
                                                           "satisfy;\n",
                                                           "s not in 1", "s in 1"),
                                       "set_default_search prints FlatZinc relations") &&
                   ModelSupport::check(first_choice_prints("var 0..1: o :: output_var;\n"
                                                           "var set of 1..3: t :: var_is_introduced;\n"
                                                           "solve :: set_default_search(input_order, outdomain_min) "
                                                           "minimize o;\n",
                                                           "t not in 1", "t in 1"),
                                       "the auxiliary set search prints FlatZinc relations");
        }
    } model_set_relation_names;
#endif

    /// Return the values of x in the last solution that \a output prints
    std::string
    printed_lns_values(const std::string& output) {
        const std::string prefix = "x = array1d(1..8, [";
        const std::string::size_type begin = output.rfind(prefix);
        if (begin == std::string::npos)
            return {};
        std::string values;
        for (std::string::size_type i = begin + prefix.size(); (i < output.size()) && (output[i] != ']'); i++)
            if ((output[i] == '0') || (output[i] == '1'))
                values.push_back(output[i]);
        return values;
    }

    class ModelLnsSelection : public Base {
    public:
        ModelLnsSelection() : Base("FlatZinc::Model::LnsSelection") {}
        bool
        run() override {
            // The restarted solution shows which variables LNS fixed: they keep
            // the value 1, and indomain_min sets each relaxed variable to 0.
            const char* sources[] = {
                // The trap below x = 0 ends episode 0 at its cutoff without a
                // solution, so episode 1 restarts from the initial solution.
                "array [1..8] of var 0..1: x :: output_array([1..8]);"
                "var 0..1: a; var 0..1: b; var 0..1: c; var bool: z;"
                "constraint int_lin_eq_reif([1,1,1,1,1,1,1,1],x,0,z);"
                "constraint int_ne_imp(a,b,z); constraint int_ne_imp(b,c,z); constraint int_ne_imp(a,c,z);"
                "solve :: seq_search([restart_constant(1),relax_and_reconstruct(x,50,[1,1,1,1,1,1,1,1]),"
                "int_search(x,input_order,indomain_min,complete),"
                "int_search([a,b,c],input_order,indomain_min,complete)]) satisfy;",
                // Episode 0 finds t = 1 and x = 1, so episode 1 restarts from
                // that incumbent, and the cut t < 1 frees x.
                "array [1..8] of var 0..1: x :: output_array([1..8]); var 0..1: t :: output_var;"
                "constraint int_lin_le([1,-1],[t,x[1]],0); constraint int_lin_le([1,-1],[t,x[2]],0);"
                "constraint int_lin_le([1,-1],[t,x[3]],0); constraint int_lin_le([1,-1],[t,x[4]],0);"
                "constraint int_lin_le([1,-1],[t,x[5]],0); constraint int_lin_le([1,-1],[t,x[6]],0);"
                "constraint int_lin_le([1,-1],[t,x[7]],0); constraint int_lin_le([1,-1],[t,x[8]],0);"
                "solve :: seq_search([restart_constant(1),relax_and_reconstruct(x,50),"
                "int_search([t],input_order,indomain_max,complete),"
                "int_search(x,input_order,indomain_min,complete)]) minimize t;"};
            const std::vector<std::string> options{"-restart-limit", "4", "-r", "1"};
            for (const char* source : sources) {
                // The selection does not depend on the level, and O3 propagates
                // the trap fully, so episode 0 finds a solution
                const std::string modeled =
                    printed_lns_values(run_route(source, Gecode::ModelCompileLevel::Direct, options).output);
                // The selection reads differently reversed, so it tells the
                // iteration orders apart
                if (modeled != "10100100") {
                    olog << "LNS selection: " << modeled << '\n';
                    return false;
                }
            }
            return true;
        }
    } model_lns_selection;

    /// LNS leaves relaxed a variable that the incumbent does not assign
    class ModelLnsUnassignedIncumbent : public Base {
    public:
        ModelLnsUnassignedIncumbent() : Base("FlatZinc::Model::LnsUnassignedIncumbent") {}
        bool
        run() override {
            // No search assigns y, so the solution of episode 0 leaves it open
            const char* source = "var 0..2: x :: output_var; var 0..5: y :: var_is_introduced;"
                                 "solve :: int_search([x],input_order,indomain_min,complete) :: restart_constant(1) "
                                 ":: relax_and_reconstruct([y],100) satisfy;";
            try {
                const RunResult modeled =
                    run_route(source, Gecode::ModelCompileLevel::Direct, {"-a", "-restart-limit", "3"});
                return modeled.errors.empty() && solution_summary(modeled.output).starts_with("x = 0;\n");
            } catch (const Gecode::Exception& error) {
                olog << "LNS with an unassigned incumbent: " << error.what() << '\n';
                return false;
            }
        }
    } model_lns_unassigned_incumbent;

    class ModelOnRestart : public Base {
    public:
        ModelOnRestart() : Base("FlatZinc::Model::OnRestartValues") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"predicate gecode_on_restart_status(var int:s);"
                 "predicate gecode_on_restart_complete(var bool:c);"
                 "var 0..4:x::output_var;var 1..4:s::output_var;"
                 "var bool:c::output_var;constraint gecode_on_restart_status(s);"
                 "constraint gecode_on_restart_complete(c);"
                 "solve::seq_search([restart_constant(1),int_search([x],input_order,indomain_min,complete)]) satisfy;",
                 "c = false;\ns = 1;\nx = 0;\n----------\n"},
                {"predicate gecode_on_restart_last_val_int(var int:x,var int:y);"
                 "predicate gecode_on_restart_last_val_bool(var bool:x,var bool:y);"
                 "predicate gecode_on_restart_last_val_set(var set of int:x,var set of int:y);"
                 "predicate gecode_on_restart_last_val_float(var float:x,var float:y);"
                 "var 0..4:x;var 0..4:y::output_var;var bool:b;var bool:c::output_var;"
                 "var set of 0..1:u;var set of 0..1:v::output_var;"
                 "var 0.0..1.0:f;var 0.0..1.0:g::output_var;"
                 "constraint gecode_on_restart_last_val_int(x,y);"
                 "constraint gecode_on_restart_last_val_bool(b,c);"
                 "constraint gecode_on_restart_last_val_set(u,v);"
                 "constraint gecode_on_restart_last_val_float(f,g);"
                 "solve::seq_search([restart_constant(1),int_search([x],input_order,indomain_min,complete),"
                 "bool_search([b],input_order,indomain_min,complete),"
                 "set_search([u],input_order,indomain_min,complete),"
                 "float_search([f],0.01,input_order,indomain_split,complete)]) satisfy;",
                 "c = false;\ng = 0.0;\nv = {};\ny = 0;\n----------\n"},
                {"predicate gecode_on_restart_sol_int(var int:x,var int:y);"
                 "predicate gecode_on_restart_sol_bool(var bool:x,var bool:y);"
                 "predicate gecode_on_restart_sol_set(var set of int:x,var set of int:y);"
                 "predicate gecode_on_restart_sol_float(var float:x,var float:y);"
                 "var 0..4:x;var 0..4:y::output_var;var bool:b;var bool:c::output_var;"
                 "var set of 0..1:u;var set of 0..1:v::output_var;"
                 "var 0.0..1.0:f;var 0.0..1.0:g::output_var;"
                 "constraint gecode_on_restart_sol_int(x,y);constraint gecode_on_restart_sol_bool(b,c);"
                 "constraint gecode_on_restart_sol_set(u,v);constraint gecode_on_restart_sol_float(f,g);"
                 "solve::seq_search([restart_constant(1),int_search([x],input_order,indomain_min,complete),"
                 "bool_search([b],input_order,indomain_min,complete),"
                 "set_search([u],input_order,indomain_min,complete),"
                 "float_search([f],0.01,input_order,indomain_split,complete)]) satisfy;",
                 "c = false;\ng = 0.0;\nv = {};\ny = 0;\n----------\n"},
                {"predicate gecode_on_restart_uniform_int(int:l,int:h,var int:x);"
                 "predicate gecode_on_restart_uniform_float(float:l,float:h,var float:x);"
                 "var 0..4:x::output_var;var 0.0..1.0:f::output_var;"
                 "constraint gecode_on_restart_uniform_int(0,4,x);"
                 "constraint gecode_on_restart_uniform_float(0.0,1.0,f);"
                 "solve::seq_search([restart_constant(1),int_search([x],input_order,indomain_min,complete),"
                 "float_search([f],0.01,input_order,indomain_split,complete)]) satisfy;",
                 "f = 0.011271570354021685;\nx = 0;\n----------\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected, {"-restart-limit", "8", "-seed", "3"}))
                    return false;
            return model_route_fails("predicate gecode_on_restart_uniform_int(int:l,int:h,var int:x);"
                                     "var 0..1:x;constraint gecode_on_restart_uniform_int(2,1,x);solve satisfy;",
                                     "requires low <= high");
        }
    } model_on_restart;

    const char* const restart_lifetime_source = "predicate gecode_on_restart_last_val_int(var int:x,var int:y);"
                                                "predicate gecode_on_restart_complete(var bool:c);"
                                                "var 0..2:x;var 0..2:y::output_var;var bool:c::output_var;"
                                                "constraint gecode_on_restart_last_val_int(x,y);"
                                                "constraint gecode_on_restart_complete(c);"
                                                "solve::seq_search([restart_constant(1),"
                                                "int_search([x],input_order,indomain_min,complete)]) satisfy;";

    /// Whether one parser root runs the restart actors twice, each run on a
    /// fresh route root that the run releases
    bool
    restart_runs_repeat() {
        const RunResult result =
            run_route(restart_lifetime_source, Gecode::ModelCompileLevel::Direct, {"-restart-limit", "4"}, true);
        return result.errors.empty() && result.output.contains("----------\n") &&
               result.repeated_output.contains("----------\n");
    }

    /// Whether a clone of a compiled route root still searches with restarts
    /// after the root and the compiled model are released
    bool
    clone_restarts_without_root() {
        using namespace Gecode;
        CompiledModel compiled = compile_model_route(restart_lifetime_source);
        std::unique_ptr<ModelSpace> root = compiled.root();
        if (root->status() == SS_FAILED)
            return false;
        std::unique_ptr<ModelSpace> clone(root->clone());
        root.reset();
        compiled = CompiledModel();
        Search::Options options;
        options.cutoff = Search::Cutoff::constant(1);
        RBS<ModelSpace, DFS> search(clone.get(), options);
        unsigned int solutions = 0;
        while (solutions < 3 && std::unique_ptr<ModelSpace>(search.next()))
            ++solutions;
        return solutions == 3 && search.statistics().restart >= 2;
    }

    class ModelOnRestartLifetime : public Base {
    public:
        ModelOnRestartLifetime() : Base("FlatZinc::Model::OnRestartLifetime") {}
        bool
        run() override {
            // The route space that owns the restart state is private. These
            // checks run its restart actors and clone a public compiled root.
            return ModelSupport::check(restart_runs_repeat(), "restart runs of one parser root both find a solution") &&
                   ModelSupport::check(clone_restarts_without_root(),
                                       "a clone searches with restarts once its root is released");
        }
    } model_on_restart_lifetime;

    class ModelObjectives : public Base {
    public:
        ModelObjectives() : Base("FlatZinc::Model::IntegerObjectives") {}
        bool
        run() override {
            const ExpectedRun runs[] = {{"var 0..2: x :: output_var; "
                                         "solve :: int_search([],input_order,indomain_min,complete) minimize x;",
                                         "x = 0;\n----------\n==========\n"},
                                        {"var 0..2: x :: output_var; "
                                         "solve :: int_search([],input_order,indomain_min,complete) maximize x;",
                                         "x = 2;\n----------\n==========\n"}};
            for (const ExpectedRun& run : runs)
                for (Gecode::ModelCompileLevel level :
                     {Gecode::ModelCompileLevel::Direct, Gecode::ModelCompileLevel::Basic})
                    if (solution_summary(run_route(run.source, level).output) != run.expected)
                        return false;
            return true;
        }
    } model_objectives;

    class ModelLiteralObjectives : public Base {
    public:
        ModelLiteralObjectives() : Base("FlatZinc::Model::LiteralObjectives") {}
        bool
        run() override {
            const char* sources[] = {
                "var 0..1: x :: output_var; solve minimize 7;", "var 0..1: x :: output_var; solve maximize -3;",
                "var 0..1: x :: output_var; solve minimize 2.5;", "var 0..1: x :: output_var; solve maximize -4.25;"};
            for (const char* source : sources) {
                for (unsigned int level = 0; level < 4; level++) {
                    const RunResult modeled = run_route(source, static_cast<Gecode::ModelCompileLevel>(level));
                    if (solution_summary(modeled.output) != "x = 0;\n----------\n==========\n" ||
                        !modeled.output.contains("%%%mzn-stat: variables=1"))
                        return false;
                }
            }
            return true;
        }
    } model_literal_objectives;

    class ModelParserMetadata : public Base {
    public:
        ModelParserMetadata() : Base("FlatZinc::Model::ParserMetadata") {}
        bool
        run() override {
            const char* source = "predicate int_eq(var int: a,var int: b);"
                                 "var 0..1: x :: output_var;"
                                 "var 0..1: y :: is_defined_var :: var_is_introduced;"
                                 "constraint int_eq(y,x) :: mzn_constraint_name(\"named equality\");"
                                 "solve :: int_search([x],input_order,indomain_min,complete) satisfy;";
            const char* invalid = "predicate int_eq(var int: a,var int: b);"
                                  "constraint int_eq(true,1) :: "
                                  "mzn_constraint_name(\"bad equality\"); solve satisfy;";
            return matches_expected_at_all_levels(source, "x = 0;\n----------\nx = 1;\n----------\n==========\n") &&
                   parse_fails_at(invalid, "in constraint \"bad equality\"");
        }
    } model_parser_metadata;

    class ModelErrorMessages : public Base {
    public:
        ModelErrorMessages() : Base("FlatZinc::Model::ErrorMessages") {}
        bool
        run() override {
            // Posting passes a FlatZinc error on with its single prefix
            const std::string sort =
                parse_errors("constraint gecode_sort_permutation([1,2],[1],[1,2],1); solve satisfy;");
            if (sort != "Model FlatZinc constraint: sort arrays must have equal lengths") {
                olog << "sort size error: " << sort << '\n';
                return false;
            }
            // A Gecode exception names the FlatZinc predicate
            const std::string circuit =
                parse_errors("var 1..3: a; var 1..3: b; constraint gecode_circuit(-1,[a,b]); solve satisfy;");
            if (circuit != "Gecode: gecode_circuit: Number out of limits") {
                olog << "circuit offset error: " << circuit << '\n';
                return false;
            }
            // An out-of-range literal is the only error, without a syntax error
            const std::string literal = parse_errors("var 0..99999999999: x; solve satisfy;");
            if (!literal.contains("out of range") || (literal.find("Error") != literal.rfind("Error"))) {
                olog << "out-of-range literal errors: " << literal;
                return false;
            }
            return true;
        }
    } model_error_messages;

    class ModelSearchAnnotationWarnings : public Base {
    public:
        ModelSearchAnnotationWarnings() : Base("FlatZinc::Model::SearchAnnotationWarnings") {}
        bool
        run() override {
            const char* source = "var 0..1: x :: output_var;"
                                 "solve :: int_search([x],unknown_order,indomain_middle,complete) satisfy;";
            const std::string expected = "Warning, ignored search annotation: unknown_order\n"
                                         "Warning, replacing unsupported annotation indomain_middle with "
                                         "indomain_median\n";
            const std::string reported = branching_warnings(source, false);
            const std::string ignored = branching_warnings(source, true);
            if ((reported == expected) && (ignored == expected.substr(expected.find('\n') + 1)))
                return true;
            olog << "reported:\n" << reported << "ignored:\n" << ignored;
            return false;
        }
    } model_search_annotation_warnings;

    class ModelInformationalAnnotations : public Base {
    public:
        ModelInformationalAnnotations() : Base("FlatZinc::Model::InformationalAnnotations") {}
        bool
        run() override {
            // The shape MiniZinc emits with --keep-paths: every constraint
            // carries mzn_path, mixed with context and definition annotations.
            const char* source = "var 0..3: x :: output_var;"
                                 "var 0..3: y :: output_var;"
                                 "var bool: b :: is_defined_var :: var_is_introduced;"
                                 "var 0..6: z :: is_defined_var :: var_is_introduced :: output_var;"
                                 "constraint int_le(x,y) :: mzn_path(\"m.mzn|4|12|4|17|ca|int_le\")"
                                 " :: domain :: domain_change_constraint;"
                                 "constraint int_le_reif(y,2,b) :: mzn_path(\"m.mzn|5|12|5|17|ca\")"
                                 " :: defines_var(b) :: ctx_pos;"
                                 "constraint bool_clause([b],[]) :: mzn_path(\"m.mzn|5|1|5|20\")"
                                 " :: ctx_root;"
                                 "constraint int_plus(x,y,z) :: mzn_path(\"m.mzn|6|1|6|9\")"
                                 " :: defines_var(z) :: mzn_constraint_name(\"sum\") :: ctx_neg;"
                                 "solve :: int_search([x,y],input_order,indomain_min,complete) satisfy;";
            return matches_expected_at_all_levels(source, "x = 0;\ny = 0;\nz = 0;\n----------\n"
                                                          "% 6 solutions\n"
                                                          "x = 2;\ny = 2;\nz = 4;\n----------\n"
                                                          "==========\n") &&
                   matches_expected_at_all_levels(
                       "var 0..1: x :: output_var; constraint int_le(x,1) :: mzn_path(\"m.mzn|1\")"
                       " :: no_such_annotation; solve satisfy;",
                       "x = 0;\n----------\nx = 1;\n----------\n==========\n");
        }
    } model_informational_annotations;

    class ModelRestartSeed : public Base {
    public:
        ModelRestartSeed() : Base("FlatZinc::Model::RestartSeed") {}
        bool
        run() override {
            // No LNS: only on-restart randomness depends on the driver seed.
            const char* source = "predicate gecode_on_restart_uniform_int(int:l,int:h,var int:x);"
                                 "var 0..1000000:x::output_var;"
                                 "constraint gecode_on_restart_uniform_int(0,1000000,x);"
                                 "solve::seq_search([restart_constant(1),"
                                 "int_search([x],input_order,indomain_min,complete)]) satisfy;";
            const std::string first =
                solution_summary(run_route(source, Gecode::ModelCompileLevel::Direct, {"-r", "1"}).output);
            const std::string second =
                solution_summary(run_route(source, Gecode::ModelCompileLevel::Direct, {"-r", "2"}).output);
            return first == "x = 304789;\n----------\n" && second == "x = 428923;\n----------\n" &&
                   first == solution_summary(run_route(source, Gecode::ModelCompileLevel::Direct, {"-r", "1"}).output);
        }
    } model_restart_seed;

    class ModelRegular : public Base {
    public:
        ModelRegular() : Base("FlatZinc::Model::Regular") {}
        bool
        run() override {
            for (Gecode::ModelCompileLevel level :
                 {Gecode::ModelCompileLevel::Direct, Gecode::ModelCompileLevel::Basic}) {
                const RunResult modeled = run_route(regular_tracer, level, {"-a"});
                if (std::ranges::find(modeled.pipeline, "regular-to-dfa") == modeled.pipeline.end() ||
                    std::ranges::find(modeled.pipeline, "count-global-legalization") == modeled.pipeline.end() ||
                    solution_summary(modeled.output) != "x = array1d(1..3, [1, 1, 1]);\n----------\n"
                                                        "% 4 solutions\n"
                                                        "x = array1d(1..3, [2, 2, 1]);\n----------\n"
                                                        "==========\n")
                    return false;
            }
            const ExpectedRun extended_runs[] = {
                {"predicate gecode_regular(array[int] of var int:x,int:Q,int:S,array[int] of int:d,int:q0,set of "
                 "int:F);"
                 "array[1..2] of var 1..2:x::output_array([1..2]);"
                 "constraint gecode_regular(x,2,2,[1,2,2,1],1,{2});solve satisfy;",
                 "x = array1d(1..2, [2, 1]);\n----------\n"
                 "x = array1d(1..2, [1, 2]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_regular_nfa(array[int] of var int:x,int:Q,int:S,array[int] of set of "
                 "int:d,int:q0,set of int:F);"
                 "array[1..3] of var 1..2:x::output_array([1..3]);"
                 "constraint gecode_regular_nfa(x,2,2,[{1,2},{1},{2},{1}],1,{2});solve satisfy;",
                 "x = array1d(1..3, [1, 1, 1]);\n----------\n"
                 "% 4 solutions\n"
                 "x = array1d(1..3, [2, 2, 1]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_regular_nfa_set(array[int] of var int:x,int:Q,int:Smin,int:Smax,array[int] of set "
                 "of "
                 "int:d,int:q0,set of int:F);"
                 "array[1..2] of var 3..4:x::output_array([1..2]);"
                 "constraint gecode_regular_nfa_set(x,2,3,4,[{1,2},{1},{2},{1}],1,{2});solve satisfy;",
                 "x = array1d(1..2, [3, 3]);\n----------\n"
                 "x = array1d(1..2, [4, 3]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_cost_regular(array[int] of var int:x,int:Q,int:S,array[int] of int:d,int:q0,set of "
                 "int:F,array[int] of int:c,var int:C);"
                 "array[1..2] of var 1..2:x;var 0..20:C::output_var;"
                 "constraint gecode_cost_regular(x,2,2,[1,2,2,1],1,{2},[1,3,2,4],C);constraint int_eq(C,4);solve "
                 "satisfy;",
                 "C = 4;\n----------\n==========\n"},
                {"predicate gecode_regular_set(array[int] of var int:x,int:Q,int:Smin,int:Smax,array[int] of "
                 "int:d,int:q0,set of int:F);"
                 "array[1..2] of var 3..4:x::output_array([1..2]);"
                 "constraint gecode_regular_set(x,2,3,4,[1,2,2,1],1,{2});solve satisfy;",
                 "x = array1d(1..2, [4, 3]);\n----------\n"
                 "x = array1d(1..2, [3, 4]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_regular(array[int] of var int:x,int:Q,int:S,array[int] of int:d,int:q0,set of "
                 "int:F);"
                 "var 1..2:x::output_var;var 1..2:y::output_var;"
                 "constraint gecode_regular([x,y,x],2,2,[1,2,2,1],1,{1});"
                 "solve::int_search([x,y],input_order,indomain_min,complete)satisfy;",
                 "x = 1;\ny = 1;\n----------\nx = 2;\ny = 1;\n----------\n==========\n"},
            };
            for (const ExpectedRun& run : extended_runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            if (!model_route_fails("predicate gecode_regular_set(array[int] of var int:x,int:Q,"
                                   "int:Smin,int:Smax,array[int] of int:d,int:q0,set of int:F);"
                                   "var 3..4:x;constraint gecode_regular_set([x],2,3,4,[1],1,{2});"
                                   "solve satisfy;",
                                   "Sizes of argument arrays mismatch") ||
                !matches_expected_at_all_levels(
                    "predicate gecode_regular_set(array[int] of var int:x,int:Q,"
                    "int:Smin,int:Smax,array[int] of int:d,int:q0,set of int:F);"
                    "var 3..4:x::output_var;constraint gecode_regular_set([x],1,3,4,[1,1],1,{1})"
                    "::defines_var(x);solve satisfy;",
                    "x = 3;\n----------\nx = 4;\n----------\n==========\n") ||
                !model_route_fails("predicate mdd(array[int] of var int:x);var 1..2:x;"
                                   "constraint mdd([x]);solve satisfy;",
                                   "unsupported predicate mdd") ||
                !model_route_fails("predicate regular(array[int] of var int:x,string:r);var 1..2:x;"
                                   "constraint regular([x],\"1\");solve satisfy;",
                                   "syntax error, unexpected FZ_STRING, expecting ')'"))
                return false;
            try {
                (void)run_route(regular_tracer, Gecode::ModelCompileLevel::Direct,
                                {"--model-disable-passes", "regular-to-dfa"});
                return false;
            } catch (const Gecode::FlatZinc::Error& error) {
                return error.to_string().contains("retained regular operation requires pass 'regular-to-dfa'");
            }
        }
    } model_regular;

    class ModelCountGlobal : public Base {
    public:
        ModelCountGlobal() : Base("FlatZinc::Model::CountGlobal") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"predicate gecode_global_cardinality(array[int] of var int:x,array[int] of int:c,array[int] of var "
                 "int:n);var 2..2:x::output_var;var 0..0:n::output_var;constraint "
                 "gecode_global_cardinality([x],[1],[n]);solve satisfy;",
                 "n = 0;\nx = 2;\n----------\n==========\n"},
                {"predicate global_cardinality_low_up(array[int] of var int:x,array[int] of int:c,array[int] of "
                 "int:l,array[int] of int:u);var 2..2:x::output_var;constraint "
                 "global_cardinality_low_up([x],[1],[0],[0]);solve satisfy;",
                 "x = 2;\n----------\n==========\n"},
                {"predicate global_cardinality_low_up(array[int] of var int:x,array[int] of int:c,array[int] of "
                 "int:l,array[int] of int:u);array[1..2]of var -1..1:x::output_array([1..2]);constraint "
                 "global_cardinality_low_up(x,[0],[1],[1]);solve::int_search(x,input_order,indomain_min,complete)"
                 "satisfy;",
                 "x = array1d(1..2, [-1, 0]);\n----------\n"
                 "% 4 solutions\n"
                 "x = array1d(1..2, [1, 0]);\n----------\n"
                 "==========\n"},
                {"predicate global_cardinality_low_up(array[int] of var int:x,array[int] of int:c,array[int] of "
                 "int:l,array[int] of int:u);array[1..2]of var -2..2:x::output_array([1..2]);constraint "
                 "global_cardinality_low_up(x,[-1,1],[0,1],[1,1]);solve::int_search(x,input_order,indomain_min,"
                 "complete)"
                 "satisfy;",
                 "x = array1d(1..2, [-2, 1]);\n----------\n"
                 "% 8 solutions\n"
                 "x = array1d(1..2, [2, 1]);\n----------\n"
                 "==========\n"},
                {"predicate global_cardinality_low_up(array[int] of var int:x,array[int] of int:c,array[int] of "
                 "int:l,array[int] of int:u);array[1..0]of var 0..0:x;constraint "
                 "global_cardinality_low_up(x,[],[],[]);solve satisfy;",
                 "----------\n==========\n"},
                {"predicate gecode_global_cardinality(array[int] of var int:x,array[int] of int:c,array[int] of var "
                 "int:n);var 0..1:x::output_var;constraint gecode_global_cardinality([x],[1],[x]);solve satisfy;",
                 "x = 0;\n----------\nx = 1;\n----------\n==========\n"},
                {"predicate gecode_global_cardinality_closed(array[int] of var int:x,array[int] of int:c,array[int] of "
                 "var int:n);var 2..2:x::output_var;var 0..0:n::output_var;constraint "
                 "gecode_global_cardinality_closed([x],[1],[n]);solve satisfy;",
                 "=====UNSATISFIABLE=====\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            // A coupled weekly schedule: every day covers three shifts, while
            // employee workload and availability constraints connect all rows.
            std::ostringstream workforce;
            workforce << "predicate global_cardinality_low_up(array[int]of var int:x,"
                         "array[int]of int:c,array[int]of int:l,array[int]of int:u);";
            for (int day = 1; day <= 7; day++)
                workforce << "array[1..6]of var 0..3:d" << day << ';';
            for (int employee = 1; employee <= 6; employee++)
                workforce << "array[1..7]of var bool:w" << employee << ';';
            auto day_row = [&](int day) {
                workforce << '[';
                for (int employee = 1; employee <= 6; employee++) {
                    if (employee > 1)
                        workforce << ',';
                    workforce << 'd' << day << '[' << employee << ']';
                }
                workforce << ']';
            };
            for (int day = 1; day <= 7; day++) {
                workforce << "constraint global_cardinality_low_up(";
                day_row(day);
                workforce << ",[1,2,3],[1,1,1],[4,4,4]);";
            }
            for (int employee = 1; employee <= 6; employee++) {
                for (int day = 1; day <= 7; day++)
                    workforce << "constraint int_ne_reif(d" << day << '[' << employee << "],0,w" << employee << '['
                              << day << "]);";
                workforce << "constraint bool_lin_le([1,1,1,1,1,1,1],w" << employee
                          << ",5);constraint bool_lin_le([-1,-1,-1,-1,-1,-1,-1],w" << employee << ",-2);";
            }
            workforce << "constraint int_eq(d7[1],0);";
            workforce << "solve::seq_search([";
            for (int day = 1; day <= 7; day++) {
                if (day > 1)
                    workforce << ',';
                workforce << "int_search(";
                day_row(day);
                workforce << ",input_order,indomain_min,complete)";
            }
            workforce << "])satisfy;";
            // Search without failures shows the propagation strength.
            const RunResult workforce_model = run_route(workforce.str().c_str(), Gecode::ModelCompileLevel::Direct);
            return solution_summary(workforce_model.output) == "----------\n" &&
                   has_stat(workforce_model.output, "failures", 0);
        }
    } model_count_global;

    class ModelSequencePrecede : public Base {
    public:
        ModelSequencePrecede() : Base("FlatZinc::Model::SequencePrecede") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"predicate gecode_among_seq_int(array[int] of var int:x,set of int:s,int:q,int:l,int:u);var "
                 "0..1:x::output_var;constraint "
                 "gecode_among_seq_int([x,x],{1},2,0,2);solve::int_search([x],input_order,indomain_min,complete)"
                 "satisfy;",
                 "x = 0;\n----------\nx = 1;\n----------\n==========\n"},
                {"predicate gecode_among_seq_bool(array[int] of var bool:x,bool:v,int:q,int:l,int:u);var "
                 "bool:x::output_var;constraint "
                 "gecode_among_seq_bool([x,x],true,2,0,2);solve::bool_search([x],input_order,indomain_min,complete)"
                 "satisfy;",
                 "x = false;\n----------\nx = true;\n----------\n==========\n"},
                {"predicate gecode_precede(array[int] of var int:x,int:s,int:t);array[1..3] of var "
                 "1..2:x::output_array([1..3]);constraint "
                 "gecode_precede(x,1,2);solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [1, 1, 1]);\n----------\n"
                 "% 4 solutions\n"
                 "x = array1d(1..3, [1, 2, 2]);\n----------\n"
                 "==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return true;
        }
    } model_sequence_precede;

#ifdef GECODE_HAS_SET_VARS
    class ModelSetChannel : public Base {
    public:
        ModelSetChannel() : Base("FlatZinc::Model::SetChannel") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"predicate gecode_int_set_channel(array[int]of var int:x,int:xo,array[int]of var set of "
                 "int:y,int:yo);array[1..2]of var 1..2:x::output_array([1..2]);array[1..2]of var set of "
                 "1..2:y::output_array([1..2]);constraint "
                 "gecode_int_set_channel(x,1,y,1);solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [1, 1]);\ny = array1d(1..2, [1..2, {}]);\n----------\n"
                 "% 4 solutions\n"
                 "x = array1d(1..2, [2, 2]);\ny = array1d(1..2, [{}, 1..2]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_inverse_set(array[int]of var set of int:x,array[int]of var set of "
                 "int:y,int:xo,int:yo);array[1..1]of var set of 4..4:x::output_array([1..1]);array[1..1]of var set of "
                 "2..2:y::output_array([1..1]);constraint gecode_inverse_set(x,y,2,4);solve satisfy;",
                 "x = array1d(1..1, [4..4]);\ny = array1d(1..1, [2..2]);\n----------\n"
                 "x = array1d(1..1, [{}]);\ny = array1d(1..1, [{}]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_link_set_to_booleans(var set of int:s,array[int]of var bool:b,int:o);var set of "
                 "3..5:s::output_var;array[1..3]of var bool:b::output_array([1..3]);constraint "
                 "gecode_link_set_to_booleans(s,b,3);solve::bool_search(b,input_order,indomain_min,complete)satisfy;",
                 "b = array1d(1..3, [false, false, false]);\ns = {};\n----------\n"
                 "% 8 solutions\n"
                 "b = array1d(1..3, [true, true, true]);\ns = 3..5;\n----------\n"
                 "==========\n"},
                {"predicate gecode_precede_set(array[int]of var set of int:x,int:s,int:t);array[1..2]of var set of "
                 "1..2:x::output_array([1..2]);constraint gecode_precede_set(x,1,2);solve satisfy;",
                 "x = array1d(1..2, [1..2, 1..2]);\n----------\n"
                 "% 10 solutions\n"
                 "x = array1d(1..2, [{}, {}]);\n----------\n"
                 "==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            // Set literals stand for fixed set variables
            const ExpectedRun literals[] = {
                {"predicate gecode_int_set_channel(array[int]of var int:x,int:xo,array[int]of var set of "
                 "int:y,int:yo);array[1..2]of var 1..2:x::output_array([1..2]);var set of 1..2:s::output_var;"
                 "constraint gecode_int_set_channel(x,1,[{1},s],1);solve satisfy;",
                 "s = 2..2;\nx = array1d(1..2, [1, 2]);\n----------\n==========\n"},
                {"predicate gecode_inverse_set(array[int]of var set of int:x,array[int]of var set of "
                 "int:y,int:xo,int:yo);array[1..2]of var set of 1..2:y::output_array([1..2]);var set of "
                 "1..2:s::output_var;constraint gecode_inverse_set([{1},s],y,1,1);solve satisfy;",
                 "s = 1..2;\ny = array1d(1..2, [1..2, 2..2]);\n----------\n% 4 solutions\n"
                 "s = {};\ny = array1d(1..2, [1..1, {}]);\n----------\n==========\n"},
                {"predicate gecode_precede_set(array[int]of var set of int:x,int:s,int:t);var set of "
                 "1..3:s::output_var;constraint gecode_precede_set([{2},s],1,2);solve satisfy;",
                 unsatisfiable},
                {"predicate gecode_link_set_to_booleans(var set of int:s,array[int]of var bool:b,int:o);"
                 "array[1..2]of var bool:b::output_array([1..2]);constraint gecode_link_set_to_booleans({1},b,1);"
                 "solve satisfy;",
                 "b = array1d(1..2, [true, false]);\n----------\n==========\n"},
                // An empty channel has an empty set
                {"predicate gecode_set_channel_sorted(array[int]of var int:x,var set of int:s);var set of "
                 "1..3:s::output_var;constraint gecode_set_channel_sorted([],s);solve satisfy;",
                 "s = {};\n----------\n==========\n"},
            };
            for (const ExpectedRun& run : literals)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return matches_expected_at_all_levels(
                "predicate gecode_precede_set(array[int]of var set of int:x,int:s,int:t);"
                "var set of 1..2:x::output_var;constraint gecode_precede_set([x],1,2)::defines_var(x);solve satisfy;",
                "x = 1..2;\n----------\n% 3 solutions\nx = {};\n----------\n==========\n");
        }
    } model_set_channel;
#endif

    class ModelNetworkFlow : public Base {
    public:
        ModelNetworkFlow() : Base("FlatZinc::Model::NetworkFlow") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"predicate network_flow(array[int] of int:a,array[int] of int:b,array[int] of var int:f);"
                 "array[1..3] of var 0..2:f::output_array([1..3]);"
                 "constraint network_flow([1,2,1,3,2,3],[2,0,-2],f)::domain;"
                 "solve::int_search(f,input_order,indomain_min,complete)satisfy;",
                 "f = array1d(1..3, [0, 2, 0]);\n----------\n"
                 "% 3 solutions\n"
                 "f = array1d(1..3, [2, 0, 2]);\n----------\n"
                 "==========\n"},
                {"predicate network_flow_cost(array[int] of int:a,array[int] of int:b,array[int] of int:w,array[int] "
                 "of "
                 "var int:f,var int:c);"
                 "array[1..2] of var 0..3:f::output_array([1..2]);var -20..20:c::output_var;"
                 "constraint network_flow_cost([1,2,1,2],[3,-3],[-2,5],f,c);"
                 "solve::int_search(f,input_order,indomain_min,complete)minimize c;",
                 "c = 15;\nf = array1d(1..2, [0, 3]);\n----------\n"
                 "% 4 solutions\n"
                 "c = -6;\nf = array1d(1..2, [3, 0]);\n----------\n"
                 "==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return model_route_fails_at_all_levels(
                       "predicate network_flow(array[int] of int:a,array[int] of int:b,array[int] of var int:f);var "
                       "0..1:f;constraint network_flow([0,2],[0,0],[f]);solve satisfy;",
                       "arc endpoint out of range") &&
                   model_route_fails_at_all_levels(
                       "predicate network_flow(array[int] of int:a,array[int] of int:b,array[int] of var int:f);var "
                       "0..1:f;constraint network_flow([1],[0,0],[f]);solve satisfy;",
                       "Sizes of argument arrays mismatch") &&
                   model_route_fails_at_all_levels(
                       "predicate network_flow_cost(array[int]of int:a,array[int]of int:b,array[int]of "
                       "int:w,array[int]of var int:f,var int:c);array[1..2]of var 0..1:f;var int:c;constraint "
                       "network_flow_cost([1,2,1,2],[0,0],[7],f,c);solve satisfy;",
                       "Sizes of argument arrays mismatch") &&
                   model_route_fails_at_all_levels(
                       "predicate network_flow_cost(array[int]of int:a,array[int]of int:b,array[int]of "
                       "int:w,array[int]of var int:f);constraint network_flow_cost([],[],[],[]);solve satisfy;",
                       "invalid arguments in network_flow_cost");
        }
    } model_network_flow;

    const ExpectedRun scheduling_runs[] = {
        {"predicate gecode_schedule_unary(array[int]of var int:s,array[int]of int:d);"
         "array[1..2]of var 0..3:s::output_array([1..2]);constraint int_eq(s[1],0);constraint int_eq(s[2],2);"
         "constraint gecode_schedule_unary(s,[2,1]);solve satisfy;",
         "s = array1d(1..2, [0, 2]);\n----------\n"},
        {"predicate gecode_schedule_unary_optional(array[int]of var int:s,array[int]of int:d,array[int]of var "
         "bool:q);"
         "array[1..2]of var 0..2:s::output_array([1..2]);constraint int_eq(s[1],0);constraint int_eq(s[2],0);"
         "constraint gecode_schedule_unary_optional(s,[2,2],[true,false]);solve satisfy;",
         "s = array1d(1..2, [0, 0]);\n----------\n"},
        {"predicate gecode_schedule_cumulative_optional(array[int]of var int:s,array[int]of int:d,array[int]of "
         "int:r,array[int]of var bool:q,int:c);"
         "array[1..2]of var 0..2:s::output_array([1..2]);constraint int_eq(s[1],0);constraint int_eq(s[2],0);"
         "constraint gecode_schedule_cumulative_optional(s,[2,2],[1,1],[true,false],1);solve satisfy;",
         "s = array1d(1..2, [0, 0]);\n----------\n"},
        {"predicate cumulatives(array[int]of var int:s,array[int]of var int:d,array[int]of var int:r,var int:c);"
         "array[1..2]of var 0..3:s::output_array([1..2]);array[1..2]of var 1..2:d;array[1..2]of var 1..1:r;var "
         "1..1:c;"
         "constraint int_eq(s[1],0);constraint int_eq(s[2],2);constraint cumulatives(s,d,r,c);solve satisfy;",
         "s = array1d(1..2, [0, 2]);\n----------\n"},
        {"predicate cumulatives(array[int]of var int:s,array[int]of var int:d,array[int]of var "
         "int:r,array[int]of var int:m,array[int]of int:c,bool:u);"
         "array[1..2]of var 0..3:s::output_array([1..2]);array[1..2]of var 1..2:d;array[1..2]of var "
         "1..1:r;array[1..2]of var 0..0:m;"
         "constraint int_eq(s[1],0);constraint int_eq(s[2],2);constraint cumulatives(s,d,r,m,[1],true);solve "
         "satisfy;",
         "s = array1d(1..2, [0, 2]);\n----------\n"},
        {"predicate gecode_span_optional(var int:s0,var bool:m0,var int:d0,array[int]of var int:s,array[int]of "
         "var bool:m,array[int]of var int:d);"
         "var 2..2:s0::output_var;var 7..7:d0::output_var;"
         "constraint gecode_span_optional(s0,true,d0,[2,5],[true,true],[1,4]);solve satisfy;",
         "d0 = 7;\ns0 = 2;\n----------\n"},
        {"predicate gecode_alternative_optional(var int:s0,var bool:m0,var int:d0,array[int]of var "
         "int:s,array[int]of var bool:m,array[int]of var int:d);"
         "var 6..6:s0::output_var;var 4..4:d0::output_var;"
         "constraint gecode_alternative_optional(s0,true,d0,[1,6],[false,true],[2,4]);solve satisfy;",
         "d0 = 4;\ns0 = 6;\n----------\n"},
        {"predicate gecode_schedule_unary(array[int]of var int:s,array[int]of var int:d);"
         "array[1..2]of var 0..2:s::output_array([1..2]);array[1..2]of var 0..2:d::output_array([1..2]);"
         "constraint int_eq(s[1],1);constraint int_eq(s[2],0);constraint int_eq(d[1],0);constraint "
         "int_eq(d[2],2);"
         "constraint gecode_schedule_unary(s,d);solve satisfy;",
         "d = array1d(1..2, [0, 2]);\ns = array1d(1..2, [1, 0]);\n----------\n"},
        {"predicate gecode_schedule_unary_optional(array[int]of var int:s,array[int]of var int:d,array[int]of "
         "var bool:q);"
         "array[1..2]of var 0..2:s::output_array([1..2]);array[1..2]of var 0..2:d::output_array([1..2]);"
         "constraint int_eq(s[1],1);constraint int_eq(s[2],0);constraint int_eq(d[1],2);constraint "
         "int_eq(d[2],2);"
         "constraint gecode_schedule_unary_optional(s,d,[false,true]);solve satisfy;",
         "d = array1d(1..2, [2, 2]);\ns = array1d(1..2, [1, 0]);\n----------\n"},
    };

    const char* const cumulatives_declaration = "predicate cumulatives(array[int]of var int:s,array[int]of var int:d,"
                                                "array[int]of var int:r,var int:c);";

    class ModelScheduling : public Base {
        bool
        check_cumulative(const std::string& source, const std::string& expected, unsigned int solutions,
                         bool all_levels = false) {
            for (unsigned int level = 0; level < (all_levels ? 4U : 1U); level++) {
                const RunResult result =
                    run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                std::string actual = canonical_solution_multiset(result.output);
                std::string oracle = canonical_solution_multiset(expected);
                while (!actual.empty() && actual.back() == '\n')
                    actual.pop_back();
                while (!oracle.empty() && oracle.back() == '\n')
                    oracle.pop_back();
                if (!result.errors.empty() || !has_stat(result.output, "solutions", solutions) || actual != oracle) {
                    olog << "cumulative mismatch: O" << level << '\n' << source << '\n' << result.output;
                    return false;
                }
            }
            return true;
        }

        /// Whether every scheduling source prints as expected at every level
        bool
        sources_match_expected() {
            for (const ExpectedRun& run : scheduling_runs)
                if (!matches_expected_at_all_levels(run.source, run.expected, {}))
                    return false;
            return true;
        }

        /// Whether cumulatives with fixed tasks and with variable durations,
        /// demands and capacity find the oracle's solutions
        bool
        cumulatives_match_oracle() {
            bool correct = true;
            for (const char* predicate : {"cumulatives", "gecode_cumulatives"}) {
                const std::string declaration = std::string("predicate ") + predicate +
                                                "(array[int]of var int:s,array[int]of var int:d,"
                                                "array[int]of var int:r,var int:c);";
                const std::string start = "var 0..1:s::output_var;constraint ";
                const std::string expected = "s = 0;\n----------\ns = 1;\n----------\n==========\n";
                for (const char* arguments : {"([s],[0],[2],1)", "([s,0],[0,0],[2,3],1)", "([s,0],[0,1],[2,0],1)"})
                    correct &= check_cumulative(declaration + start + predicate + arguments + ";solve satisfy;",
                                                expected, 2, std::string(arguments) == "([s],[0],[2],1)");
                correct &= check_cumulative(declaration + start + predicate + "([s],[1],[2],1);solve satisfy;",
                                            "=====UNSATISFIABLE=====\n", 0);
                correct &= check_cumulative(declaration + "var 1..2:c::output_var;constraint " + predicate +
                                                "([],[],[],c);solve satisfy;",
                                            "c = 1;\n----------\nc = 2;\n----------\n==========\n", 2);
            }
            std::ostringstream projected;
            for (int duration = 0; duration <= 1; duration++)
                for (int demand = 1; demand <= 2; demand++)
                    for (int capacity = 1; capacity <= 2; capacity++)
                        if (duration == 0 || demand <= capacity)
                            projected << "values = array1d(1..3, [" << duration << ", " << demand << ", " << capacity
                                      << "]);\n----------\n";
            projected << "==========\n";
            correct &= check_cumulative(std::string(cumulatives_declaration) +
                                            "var 0..1:d;var 1..2:r;var 1..2:c;"
                                            "array[1..3]of var int:values::output_array([1..3])=[d,r,c];"
                                            "constraint cumulatives([0],[d],[r],c);"
                                            "solve::int_search([d,r,c],input_order,indomain_min,complete)satisfy;",
                                        projected.str(), 7);
            correct &= check_cumulative(std::string(cumulatives_declaration) +
                                            "var 0..1:d;var 1..2:c;"
                                            "array[1..2]of var int:values::output_array([1..2])=[d,c];"
                                            "constraint cumulatives([0,0],[d,1],[2,0],c);"
                                            "solve::int_search([d,c],input_order,indomain_min,complete)satisfy;",
                                        "values = array1d(1..2, [0, 1]);\n----------\n"
                                        "values = array1d(1..2, [0, 2]);\n----------\n"
                                        "values = array1d(1..2, [1, 2]);\n----------\n==========\n",
                                        3);
            return correct;
        }

        /// Whether two overlapping cumulative tasks find the enumerated solutions
        bool
        compact_cumulatives_match_oracle() {
            std::ostringstream compact_expected;
            unsigned int compact_solutions = 0;
            for (int s0 = 0; s0 <= 1; s0++)
                for (int s1 = 0; s1 <= 1; s1++)
                    for (int u0 = 1; u0 <= 2; u0++)
                        for (int u1 = 1; u1 <= 2; u1++)
                            for (int cap = 1; cap <= 3; cap++) {
                                if ((s0 == s1 ? u0 + u1 : std::max(u0, u1)) > cap)
                                    continue;
                                compact_expected << "values = array1d(1..5, [" << s0 << ", " << s1 << ", " << u0 << ", "
                                                 << u1 << ", " << cap << "]);\n----------\n";
                                ++compact_solutions;
                            }
            compact_expected << "==========\n";
            return check_cumulative(std::string(cumulatives_declaration) +
                                        "var 0..1:s0;var 0..1:s1;var 1..2:u0;var 1..2:u1;var 1..3:c;"
                                        "array[1..5]of var int:values::output_array([1..5])=[s0,s1,u0,u1,c];"
                                        "constraint cumulatives([s0,s1],[1,1],[u0,u1],c);"
                                        "solve::int_search(values,input_order,indomain_min,complete)satisfy;",
                                    compact_expected.str(), compact_solutions, true);
        }

        /// Whether optional cumulative tasks find the oracle's solutions
        bool
        optional_cumulative_matches_oracle() {
            const std::string optional_declaration =
                "predicate gecode_schedule_cumulative_optional(array[int]of var int:s,"
                "array[int]of int:d,array[int]of int:r,array[int]of var bool:q,int:c);";
            bool correct = true;
            correct &= check_cumulative(optional_declaration +
                                            "var bool:q::output_var;constraint "
                                            "gecode_schedule_cumulative_optional([0],[0],[2],[q],1);solve satisfy;",
                                        "q = false;\n----------\nq = true;\n----------\n==========\n", 2, true);
            correct &= check_cumulative(optional_declaration +
                                            "var bool:q::output_var;constraint "
                                            "gecode_schedule_cumulative_optional([0],[1],[2],[q],1);solve satisfy;",
                                        "q = false;\n----------\n==========\n", 1);
            std::ostringstream optional_expected;
            for (bool first : {false, true})
                for (bool last : {false, true})
                    for (int start = 0; start <= 1; start++)
                        optional_expected << "q = array1d(1..3, [" << (first ? "true" : "false") << ", false, "
                                          << (last ? "true" : "false") << "]);\ns = " << start << ";\n----------\n";
            optional_expected << "==========\n";
            correct &= check_cumulative(optional_declaration +
                                            "var 0..1:s::output_var;array[1..3]of var bool:q::output_array([1..3]);"
                                            "constraint gecode_schedule_cumulative_optional([s,0,1],[0,1,1],"
                                            "[2,2,0],q,1);solve satisfy;",
                                        optional_expected.str(), 8, true);
            return correct;
        }

        /// Whether multi-machine cumulatives reject machine domains outside
        /// the capacity indexes and solve the valid ones
        bool
        machine_cumulatives_match_oracle() {
            const std::string full_declaration = "predicate gecode_cumulatives(array[int]of var int:s,"
                                                 "array[int]of var int:d,array[int]of var int:r,"
                                                 "array[int]of var int:m,array[int]of int:c,bool:u);";
            const std::string full_call = "constraint gecode_cumulatives([0],[1],[1],[m],[1,1],true);";
            bool correct =
                check_cumulative(full_declaration +
                                     "predicate gecode_int_element(var int:i,int:o,array[int]of int:x,var int:y);"
                                     "var 0..2:m::output_var;"
                                     "constraint gecode_int_element(m,0,[1,1],1);" +
                                     full_call + "solve satisfy;",
                                 "m = 0;\n----------\nm = 1;\n----------\n==========\n", 2, true);
            for (bool failed : {false, true}) {
                const std::string failure = failed ? "var 0..0:z;constraint int_eq(z,1);" : "";
                for (const char* bounds : {"-1..1", "0..2", "-1..-1", "2..2"}) {
                    const std::string source = std::string(full_declaration)
                                                   .append("var ")
                                                   .append(bounds)
                                                   .append(":m;")
                                                   .append(failure)
                                                   .append(full_call)
                                                   .append("solve satisfy;");
                    if (!model_route_fails_at_all_levels(source, "machine domain outside capacity indices"))
                        return false;
                }
                if (failed)
                    correct &= check_cumulative(std::string(full_declaration)
                                                    .append("var 0..1:m::output_var;")
                                                    .append(failure)
                                                    .append(full_call)
                                                    .append("solve satisfy;"),
                                                "=====UNSATISFIABLE=====\n", 0, true);
            }
            return correct;
        }

        /// Whether malformed scheduling arguments fail with their messages
        bool
        malformed_arguments_fail() {
            const std::string malformed_arity = "predicate gecode_schedule_unary(array[int]of var int:s);"
                                                "constraint gecode_schedule_unary([]);solve satisfy;";
            const std::string malformed_size =
                "predicate gecode_schedule_unary(array[int]of var int:s,array[int]of int:d);"
                "var 0..1:s;constraint gecode_schedule_unary([s],[1,2]);solve satisfy;";
            const std::string negative_duration =
                "predicate gecode_schedule_unary(array[int]of var int:s,array[int]of var int:d);"
                "var 0..1:s;var -1..1:d;constraint gecode_schedule_unary([s],[d]);solve satisfy;";
            const std::string malformed_optional_cumulative =
                "predicate gecode_schedule_cumulative_optional(array[int]of var int:s,array[int]of int:d,array[int]of "
                "int:r,array[int]of var bool:q,int:c);"
                "var 0..1:s;constraint gecode_schedule_cumulative_optional([s],[1],[1],[],1);solve satisfy;";
            const std::string malformed_span =
                "predicate gecode_span_optional(var int:s0,var bool:q0,var int:d0,array[int]of var int:s,array[int]of "
                "var bool:q,array[int]of var int:d);"
                "var 0..1:s0;var 0..1:d0;var 0..1:s;var 0..1:d;"
                "constraint gecode_span_optional(s0,true,d0,[s],[],[d]);solve satisfy;";
            return model_route_fails_at_all_levels(malformed_arity, "invalid arguments in gecode_schedule_unary") &&
                   model_route_fails_at_all_levels(malformed_size, "Sizes of argument arrays mismatch") &&
                   model_route_fails_at_all_levels(negative_duration, "gecode_schedule_unary") &&
                   model_route_fails_at_all_levels(malformed_optional_cumulative,
                                                   "Sizes of argument arrays mismatch") &&
                   model_route_fails_at_all_levels(malformed_span, "Sizes of argument arrays mismatch");
        }

        /// Whether the mandatory scheduling legalizations refuse to be disabled
        bool
        mandatory_passes_cannot_be_disabled() {
            for (unsigned int level = 0; level < 4; level++) {
                const std::pair<const char*, const char*> disabled[] = {
                    {"optional-cumulatives-legalization", scheduling_runs[8].source},
                    {"alternative-span-legalization", scheduling_runs[5].source}};
                for (const auto& probe : disabled) {
                    const char* pass = probe.first;
                    try {
                        (void)run_route(probe.second, static_cast<Gecode::ModelCompileLevel>(level),
                                        {"--model-disable-passes", pass});
                    } catch (const Gecode::FlatZinc::Error& error) {
                        if (error.to_string().contains(std::string("mandatory pass '") + pass + "' cannot be disabled"))
                            continue;
                    }
                    return false;
                }
            }
            return true;
        }

    public:
        ModelScheduling() : Base("FlatZinc::Model::Scheduling") {}
        bool
        run() override {
            using ModelSupport::check;
            return check(sources_match_expected(), "scheduling sources match their expectations") &&
                   check(cumulatives_match_oracle(), "cumulatives match the oracle") &&
                   check(compact_cumulatives_match_oracle(), "overlapping cumulatives match the oracle") &&
                   check(optional_cumulative_matches_oracle(), "optional cumulatives match the oracle") &&
                   check(machine_cumulatives_match_oracle(), "multi-machine cumulatives match the oracle") &&
                   check(malformed_arguments_fail(), "malformed scheduling arguments fail") &&
                   check(mandatory_passes_cannot_be_disabled(), "mandatory scheduling passes cannot be disabled");
        }
    } model_scheduling;

    class ModelPacking : public Base {
    public:
        ModelPacking() : Base("FlatZinc::Model::Packing") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"predicate gecode_bin_packing_load(array[int]of var int:l,array[int]of var int:b,array[int]of "
                 "int:w,int:o);"
                 "array[1..2]of var 0..5:l::output_array([3..4]);array[1..2]of var 3..4:b::output_array([1..2]);"
                 "constraint "
                 "gecode_bin_packing_load(l,b,[2,3],3);solve::int_search([l[1],l[2],b[1],b[2]],input_order,indomain_"
                 "min,"
                 "complete)satisfy;",
                 "b = array1d(1..2, [4, 4]);\nl = array1d(3..4, [0, 5]);\n----------\n"
                 "% 4 solutions\n"
                 "b = array1d(1..2, [3, 3]);\nl = array1d(3..4, [5, 0]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_knapsack(array[int]of int:w,array[int]of int:p,array[int]of var int:x,var "
                 "int:tw,var "
                 "int:tp);"
                 "array[1..2]of var -2..2:x::output_array([1..2]);var -5..16:tw::output_var;var -5..22:tp::output_var;"
                 "constraint "
                 "gecode_knapsack([3,5],[4,7],x,tw,tp);solve::int_search([x[1],x[2],tw,tp],input_order,indomain_min,"
                 "complete)satisfy;",
                 "tp = 0;\ntw = 0;\nx = array1d(1..2, [0, 0]);\n----------\n"
                 "% 9 solutions\n"
                 "tp = 22;\ntw = 16;\nx = array1d(1..2, [2, 2]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_nooverlap(array[int]of var int:x,array[int]of var int:w,array[int]of var "
                 "int:y,array[int]of var int:h);"
                 "array[1..2]of var 0..2:x::output_array([1..2]);array[1..2]of var 0..2:y::output_array([1..2]);"
                 "constraint int_eq(x[1],0);constraint int_eq(x[2],2);constraint int_eq(y[1],0);constraint "
                 "int_eq(y[2],0);"
                 "constraint gecode_nooverlap(x,[2,1],y,[1,1]);solve satisfy;",
                 "x = array1d(1..2, [0, 2]);\ny = array1d(1..2, [0, 0]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_nooverlap(array[int]of var int:x,array[int]of var int:w,array[int]of var "
                 "int:y,array[int]of var int:h);"
                 "constraint gecode_nooverlap([],[],[],[]);solve satisfy;",
                 "----------\n==========\n"},
                {"predicate gecode_nooverlap(array[int]of var int:x,array[int]of var int:w,array[int]of var "
                 "int:y,array[int]of var int:h);"
                 "array[1..2]of var 0..0:x;array[1..2]of var 0..0:y;"
                 "constraint gecode_nooverlap(x,[0,1],y,[1,1]);solve satisfy;",
                 "----------\n==========\n"},
                {"predicate gecode_nooverlap(array[int]of var int:x,array[int]of var int:w,array[int]of var "
                 "int:y,array[int]of var int:h,bool:strict);"
                 "array[1..2]of var 0..0:x;array[1..2]of var 0..0:y;"
                 "constraint gecode_nooverlap(x,[0,1],y,[1,1],false);solve satisfy;",
                 "----------\n==========\n"},
                {"predicate gecode_nooverlap(array[int]of var int:x,array[int]of var int:w,array[int]of var "
                 "int:y,array[int]of var int:h);"
                 "array[1..2]of var 0..3:x::output_array([1..2]);array[1..2]of var 2..2:w;"
                 "array[1..2]of var 0..2:y::output_array([1..2]);array[1..2]of var 1..1:h;"
                 "constraint gecode_nooverlap(x,w,y,h);"
                 "solve::int_search([x[1],x[2],y[1],y[2]],input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [0, 0]);\ny = array1d(1..2, [0, 1]);\n----------\n"
                 "% 114 solutions\n"
                 "x = array1d(1..2, [3, 3]);\ny = array1d(1..2, [2, 1]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_nooverlap(array[int]of var int:x,array[int]of var int:w,array[int]of var "
                 "int:y,array[int]of var int:h);"
                 "var int:x::output_var;constraint int_eq(x,0);"
                 "constraint gecode_nooverlap([x],[1],[0],[1]);solve satisfy;",
                 "x = 0;\n----------\n==========\n"},
                {"predicate gecode_nooverlap(array[int]of var int:x,array[int]of var int:w,array[int]of var "
                 "int:y,array[int]of var int:h);"
                 "var int:x::output_var;var int:w::output_var;constraint int_eq(x,2147483645);"
                 "constraint int_eq(w,1);constraint gecode_nooverlap([x],[w],[0],[1]);solve satisfy;",
                 "w = 1;\nx = 2147483645;\n----------\n==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            const char* filter = "\n"
                                 "predicate gecode_nooverlap(array [int] of var int: x,array [int] of var int: w,"
                                 "array [int] of var int: y,array [int] of var int: h);\n"
                                 "predicate array_int_maximum(var int: m,array [int] of var int: x);\n"
                                 "array [1..2] of int: X_INTRODUCED_42_ = [1,-1];\n"
                                 "array [1..5] of int: X_INTRODUCED_50_ = [1,1,1,1,1];\n"
                                 "array [1..6] of int: X_INTRODUCED_53_ = [1,1,1,1,1,1];\n"
                                 "var 0..100: X_INTRODUCED_17_; var 0..100: X_INTRODUCED_18_; "
                                 "var 0..100: X_INTRODUCED_19_;\n"
                                 "var 0..100: X_INTRODUCED_20_; var 0..100: X_INTRODUCED_21_; "
                                 "var 0..100: X_INTRODUCED_22_;\n"
                                 "var 0..100: X_INTRODUCED_23_; var 0..100: X_INTRODUCED_24_; "
                                 "var 0..100: X_INTRODUCED_25_;\n"
                                 "var 0..100: X_INTRODUCED_26_; var 0..100: X_INTRODUCED_27_;\n"
                                 "var 1..3: X_INTRODUCED_28_; var 1..3: X_INTRODUCED_29_; "
                                 "var 1..3: X_INTRODUCED_30_;\n"
                                 "var 1..3: X_INTRODUCED_31_; var 1..2: X_INTRODUCED_32_; "
                                 "var 1..3: X_INTRODUCED_33_;\n"
                                 "var 1..3: X_INTRODUCED_34_; var 1..2: X_INTRODUCED_35_; "
                                 "var 1..2: X_INTRODUCED_36_;\n"
                                 "var 1..2: X_INTRODUCED_37_; var 1..2: X_INTRODUCED_38_;\n"
                                 "var 0..1000: objective:: output_var;\n"
                                 "var 1..101: X_INTRODUCED_56_ ::var_is_introduced :: is_defined_var;\n"
                                 "var 1..101: X_INTRODUCED_57_ ::var_is_introduced :: is_defined_var;\n"
                                 "var 1..101: X_INTRODUCED_58_ ::var_is_introduced :: is_defined_var;\n"
                                 "array [1..11] of var int: t:: output_array([1..11]) = [X_INTRODUCED_17_,"
                                 "X_INTRODUCED_18_,X_INTRODUCED_19_,X_INTRODUCED_20_,X_INTRODUCED_21_,"
                                 "X_INTRODUCED_22_,X_INTRODUCED_23_,X_INTRODUCED_24_,X_INTRODUCED_25_,"
                                 "X_INTRODUCED_26_,X_INTRODUCED_27_];\n"
                                 "array [1..11] of var int: r:: output_array([1..11]) = [X_INTRODUCED_28_,"
                                 "X_INTRODUCED_29_,X_INTRODUCED_30_,X_INTRODUCED_31_,X_INTRODUCED_32_,"
                                 "X_INTRODUCED_33_,X_INTRODUCED_34_,X_INTRODUCED_35_,X_INTRODUCED_36_,"
                                 "X_INTRODUCED_37_,X_INTRODUCED_38_];\n"
                                 "array [1..5] of var int: X_INTRODUCED_51_ ::var_is_introduced = [X_INTRODUCED_32_,"
                                 "X_INTRODUCED_35_,X_INTRODUCED_36_,X_INTRODUCED_37_,X_INTRODUCED_38_];\n"
                                 "array [1..5] of var int: X_INTRODUCED_52_ ::var_is_introduced = [X_INTRODUCED_21_,"
                                 "X_INTRODUCED_24_,X_INTRODUCED_25_,X_INTRODUCED_26_,X_INTRODUCED_27_];\n"
                                 "array [1..6] of var int: X_INTRODUCED_54_ ::var_is_introduced = [X_INTRODUCED_28_,"
                                 "X_INTRODUCED_29_,X_INTRODUCED_30_,X_INTRODUCED_31_,X_INTRODUCED_33_,"
                                 "X_INTRODUCED_34_];\n"
                                 "array [1..6] of var int: X_INTRODUCED_55_ ::var_is_introduced = [X_INTRODUCED_17_,"
                                 "X_INTRODUCED_18_,X_INTRODUCED_19_,X_INTRODUCED_20_,X_INTRODUCED_22_,"
                                 "X_INTRODUCED_23_];\n"
                                 "array [1..3] of var int: X_INTRODUCED_59_ ::var_is_introduced = [X_INTRODUCED_56_,"
                                 "X_INTRODUCED_57_,X_INTRODUCED_58_];\n"
                                 "constraint int_lin_le(X_INTRODUCED_42_,[X_INTRODUCED_17_,X_INTRODUCED_22_],-1);\n"
                                 "constraint int_lin_le(X_INTRODUCED_42_,[X_INTRODUCED_18_,X_INTRODUCED_22_],-1);\n"
                                 "constraint int_lin_le(X_INTRODUCED_42_,[X_INTRODUCED_19_,X_INTRODUCED_23_],-1);\n"
                                 "constraint int_lin_le(X_INTRODUCED_42_,[X_INTRODUCED_20_,X_INTRODUCED_24_],-1);\n"
                                 "constraint int_lin_le(X_INTRODUCED_42_,[X_INTRODUCED_21_,X_INTRODUCED_25_],-1);\n"
                                 "constraint int_lin_le(X_INTRODUCED_42_,[X_INTRODUCED_22_,X_INTRODUCED_26_],-1);\n"
                                 "constraint int_lin_le(X_INTRODUCED_42_,[X_INTRODUCED_23_,X_INTRODUCED_27_],-1);\n"
                                 "constraint int_lin_le(X_INTRODUCED_42_,[X_INTRODUCED_26_,X_INTRODUCED_27_],-1);\n"
                                 "constraint gecode_nooverlap(X_INTRODUCED_52_,X_INTRODUCED_50_,X_INTRODUCED_51_,"
                                 "X_INTRODUCED_50_);\n"
                                 "constraint gecode_nooverlap(X_INTRODUCED_55_,X_INTRODUCED_53_,X_INTRODUCED_54_,"
                                 "X_INTRODUCED_53_);\n"
                                 "constraint array_int_maximum(objective,X_INTRODUCED_59_);\n"
                                 "constraint int_lin_eq([1,-1],[X_INTRODUCED_24_,X_INTRODUCED_56_],"
                                 "-1)::defines_var(X_INTRODUCED_56_);\n"
                                 "constraint int_lin_eq([1,-1],[X_INTRODUCED_25_,X_INTRODUCED_57_],"
                                 "-1)::defines_var(X_INTRODUCED_57_);\n"
                                 "constraint int_lin_eq([1,-1],[X_INTRODUCED_27_,X_INTRODUCED_58_],"
                                 "-1)::defines_var(X_INTRODUCED_58_);\n"
                                 "solve::seq_search([int_search(t,smallest,indomain_min,complete),int_search(r,"
                                 "input_order,indomain_min,complete)]) minimize objective;\n";
            for (unsigned int level = 0; level < 4; level++) {
                const RunResult modeled = run_route(filter, static_cast<Gecode::ModelCompileLevel>(level));
                if (solution_summary(modeled.output) != "objective = 4;\n"
                                                        "r = array1d(1..11, [1, 2, 3, 1, 1, 2, 3, 1, 1, 2, 1]);\n"
                                                        "t = array1d(1..11, [0, 0, 0, 1, 0, 1, 1, 2, 1, 2, 3]);\n"
                                                        "----------\n"
                                                        "==========\n")
                    return false;
            }
            const char* projection_bounds[] = {"array[1..2]of var 0..10:x;array[1..2]of var 0..10:y;",
                                               "var -2147483645..0:x1;var 0..2147483644:x2;"
                                               "array[1..2]of var 0..10:y;array[1..2]of var int:x=[x1,x2];",
                                               "array[1..2]of var 0..10:x;var -2147483645..0:y1;"
                                               "var 0..2147483644:y2;array[1..2]of var int:y=[y1,y2];"};
            for (const char* projection_bound : projection_bounds) {
                const std::string source = std::string("predicate gecode_nooverlap(array[int]of var int:x,array[int]of "
                                                       "var int:w,array[int]of var int:y,array[int]of var int:h);") +
                                           projection_bound +
                                           "constraint gecode_nooverlap(x,[1,1],y,[1,1]);solve satisfy;";
                for (unsigned int level = 0; level < 4; level++) {
                    const auto modeled = run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level));
                    if (solution_summary(modeled.output) != "----------\n")
                        return false;
                }
            }
            const std::string malformed_load =
                "predicate gecode_bin_packing_load(array[int]of var int:l,array[int]of var int:b,array[int]of "
                "int:w,int:o);"
                "var 0..2:l;var 0..1:b;constraint gecode_bin_packing_load([l],[b],[1,2],0);solve satisfy;";
            const std::string malformed_arity = "predicate gecode_nooverlap(array[int]of var int:x);"
                                                "constraint gecode_nooverlap([]);solve satisfy;";
            const std::string malformed_knapsack =
                "predicate gecode_knapsack(array[int]of int:w,array[int]of int:p,array[int]of var int:x,var int:tw,var "
                "int:tp);"
                "var 0..2:x;var int:tw;var int:tp;constraint gecode_knapsack([1],[1,2],[x],tw,tp);solve satisfy;";
            const std::string malformed_rectangle =
                "predicate gecode_nooverlap(array[int]of var int:x,array[int]of var int:w,array[int]of var "
                "int:y,array[int]of var int:h);"
                "var 0..1:x;constraint gecode_nooverlap([x],[1],[],[1]);solve satisfy;";
            const std::string nonliteral_mode =
                "predicate gecode_nooverlap(array[int]of var int:x,array[int]of var int:w,array[int]of var "
                "int:y,array[int]of var int:h,var bool:strict);"
                "var bool:strict;constraint gecode_nooverlap([],[],[],[],strict);solve satisfy;";
            if (!model_route_fails_at_all_levels(malformed_arity, "invalid arguments in gecode_nooverlap") ||
                !model_route_fails_at_all_levels(malformed_load, "Sizes of argument arrays mismatch") ||
                !model_route_fails_at_all_levels(malformed_knapsack, "Sizes of argument arrays mismatch") ||
                !model_route_fails_at_all_levels(malformed_rectangle, "Sizes of argument arrays mismatch") ||
                !model_route_fails_at_all_levels(nonliteral_mode, "Boolean strictness expected in gecode_nooverlap"))
                return false;
            for (unsigned int level = 0; level < 4; level++) {
                try {
                    (void)run_route(runs[5].source, static_cast<Gecode::ModelCompileLevel>(level),
                                    {"--model-disable-passes", "packing-legalization"});
                } catch (const Gecode::FlatZinc::Error& error) {
                    if (error.to_string().contains("mandatory pass 'packing-legalization' cannot be disabled"))
                        continue;
                }
                return false;
            }
            return true;
        }
    } model_packing;

    class ModelArrayUpdate : public Base {
    public:
        ModelArrayUpdate() : Base("FlatZinc::Model::ArrayUpdate") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"predicate fzn_write(array[int]of var int:I,var int:i,var int:v,array[int]of var int:O);"
                 "array[1..3]of var 1..9:o::output_array([1..3]);constraint fzn_write([1,2,3],2,9,o);solve satisfy;",
                 "o = array1d(1..3, [1, 9, 3]);\n----------\n==========\n"},
                {"predicate fzn_write(array[int]of var int:I,var int:i,var int:v,array[int]of var int:O);"
                 "array[1..2]of var 1..2:o::output_array([1..2]);constraint fzn_write([1,2],99,9,o);solve satisfy;",
                 "o = array1d(1..2, [1, 2]);\n----------\n==========\n"},
                {"predicate fzn_writes(array[int]of var int:I,array[int]of var int:P,array[int]of var "
                 "int:V,array[int]of var int:O);"
                 "array[1..2]of var 0..9:o::output_array([1..2]);constraint fzn_writes([0,0],[1,1],[4,5],o);solve "
                 "satisfy;",
                 "=====UNSATISFIABLE=====\n"},
                {"predicate fzn_writes_seq(array[int]of var int:I,array[int]of var int:P,array[int]of var "
                 "int:V,array[int]of var int:O);"
                 "array[1..2]of var 0..9:o::output_array([1..2]);constraint fzn_writes_seq([0,0],[1,1],[4,5],o);solve "
                 "satisfy;",
                 "o = array1d(1..2, [5, 0]);\n----------\n==========\n"},
                {"predicate fzn_write(array[int]of var int:I,var int:i,var int:v,array[int]of var int:O);"
                 "constraint fzn_write([],99,9,[]);solve satisfy;",
                 "----------\n==========\n"},
                {"predicate gecode_write_offset(array[int]of var int:I,int:o,var int:i,var int:v,array[int]of var "
                 "int:O);array[1..2]of var 0..9:o::output_array([0..1]);"
                 "constraint gecode_write_offset([5,6],0,0,9,o);solve satisfy;",
                 "o = array1d(0..1, [9, 6]);\n----------\n==========\n"},
                {"predicate gecode_writes_offset(array[int]of var int:I,int:o,array[int]of var int:P,array[int]of var "
                 "int:V,array[int]of var int:O);array[1..2]of var 0..9:o::output_array([0..1]);"
                 "constraint gecode_writes_offset([5,6],0,[1],[9],o);solve satisfy;",
                 "o = array1d(0..1, [5, 9]);\n----------\n==========\n"},
                {"predicate gecode_writes_seq_offset(array[int]of var int:I,int:o,array[int]of var int:P,array[int]of "
                 "var int:V,array[int]of var int:O);array[1..2]of var 0..9:o::output_array([0..1]);"
                 "constraint gecode_writes_seq_offset([5,6],0,[0,0],[8,9],o);solve satisfy;",
                 "o = array1d(0..1, [9, 6]);\n----------\n==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return true;
        }
    } model_array_update;

    class ModelParameters : public Base {
    public:
        ModelParameters() : Base("FlatZinc::Model::Parameters") {}
        bool
        run() override {
            std::string source = "int:i=3;bool:b=true;array[1..2]of int:ia=[4,5];"
                                 "array[1..2]of bool:ba=[false,true];"
                                 "set of int:s=2..4;array[1..2]of set of int:sa=[1..2,{7}];"
                                 "float:f=1.5;array[1..2]of float:fa=[2.5,3.5];"
                                 "var int:x::output_var=i;var bool:y::output_var=b;"
                                 "array[1..2]of var 4..5:xo::output_array([2..3]);"
                                 "array[1..2]of var bool:bo::output_array([7..8]);";
#ifdef GECODE_HAS_SET_VARS
            source += "var set of int:xs::output_var=s;";
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            source += "var float:xf::output_var=f;"
                      "array[1..2]of var float:xfa::output_array([9..10]);";
#endif
            source += "constraint array_int_element(1,ia,xo[1]);"
                      "constraint array_int_element(2,ia,xo[2]);"
                      "constraint array_bool_element(1,ba,bo[1]);"
                      "constraint array_bool_element(2,ba,bo[2]);";
#ifdef GECODE_HAS_FLOAT_VARS
            source += "constraint array_float_minimum(xfa[1],fa);"
                      "constraint array_float_maximum(xfa[2],fa);";
#endif
            source += "solve::parameter_values(ia,ba,sa,fa)satisfy;";
            std::string expected = "bo = array1d(7..8, [false, true]);\nx = 3;\n";
#ifdef GECODE_HAS_FLOAT_VARS
            expected += "xf = 1.5;\nxfa = array1d(9..10, [2.5, 3.5]);\n";
#endif
            expected += "xo = array1d(2..3, [4, 5]);\n";
#ifdef GECODE_HAS_SET_VARS
            expected += "xs = 2..4;\n";
#endif
            expected += "y = true;\n----------\n";
            return matches_expected_at_all_levels(
                source, expected, {},
                "Warning, ignored search annotation: parameter_values("
                "[[i(4), i(5)], [b(false), b(true)], [s(), s()], [f(2.5), f(3.5)]])\n");
        }
    } model_parameters;

    class ModelIntegerArithmetic : public Base {
    public:
        ModelIntegerArithmetic() : Base("FlatZinc::Model::IntegerArithmetic") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"var -3..3:x::output_var;var 0..3:z::output_var;constraint "
                 "int_abs(x,z);solve::int_search([x,z],input_order,indomain_min,complete)satisfy;",
                 "x = -3;\nz = 3;\n----------\n"
                 "% 7 solutions\n"
                 "x = 3;\nz = 3;\n----------\n"
                 "==========\n"},
                {"var -2..2:x::output_var;var -2..2:y::output_var;var -4..4:z::output_var;constraint "
                 "int_plus(x,y,z);solve::int_search([x,y,z],input_order,indomain_min,complete)satisfy;",
                 "x = -2;\ny = -2;\nz = -4;\n----------\n"
                 "% 25 solutions\n"
                 "x = 2;\ny = 2;\nz = 4;\n----------\n"
                 "==========\n"},
                {"var -2..2:x::output_var;var -2..2:y::output_var;var -4..4:z::output_var;constraint "
                 "int_minus(x,y,z);solve::int_search([x,y,z],input_order,indomain_min,complete)satisfy;",
                 "x = -2;\ny = -2;\nz = 0;\n----------\n"
                 "% 25 solutions\n"
                 "x = 2;\ny = 2;\nz = 0;\n----------\n"
                 "==========\n"},
                {"var -2..2:x::output_var;var -2..2:y::output_var;var -4..4:z::output_var;constraint "
                 "int_times(x,y,z);solve::int_search([x,y,z],input_order,indomain_min,complete)satisfy;",
                 "x = -2;\ny = -2;\nz = 4;\n----------\n"
                 "% 25 solutions\n"
                 "x = 2;\ny = 2;\nz = 4;\n----------\n"
                 "==========\n"},
                {"var -7..7:x::output_var;var 2..3:y::output_var;var -3..3:z::output_var;constraint "
                 "int_div(x,y,z);solve::int_search([x,y,z],input_order,indomain_min,complete)satisfy;",
                 "x = -7;\ny = 2;\nz = -3;\n----------\n"
                 "% 30 solutions\n"
                 "x = 7;\ny = 3;\nz = 2;\n----------\n"
                 "==========\n"},
                {"var -7..7:x::output_var;var 2..3:y::output_var;var -2..2:z::output_var;constraint "
                 "int_mod(x,y,z);solve::int_search([x,y,z],input_order,indomain_min,complete)satisfy;",
                 "x = -7;\ny = 2;\nz = -1;\n----------\n"
                 "% 30 solutions\n"
                 "x = 7;\ny = 3;\nz = 1;\n----------\n"
                 "==========\n"},
                {"var -3..3:x::output_var;var -3..3:z::output_var;constraint "
                 "int_negate(x,z);solve::int_search([x,z],input_order,indomain_min,complete)satisfy;",
                 "x = -3;\nz = 3;\n----------\n"
                 "% 7 solutions\n"
                 "x = 3;\nz = -3;\n----------\n"
                 "==========\n"},
                {"var -3..3:x::output_var;var 0..9:z::output_var;constraint "
                 "gecode_int_pow(x,2,z);solve::int_search([x,z],input_order,indomain_min,complete)satisfy;",
                 "x = -3;\nz = 9;\n----------\n"
                 "% 7 solutions\n"
                 "x = 3;\nz = 9;\n----------\n"
                 "==========\n"},
                {"constraint int_plus(1,2,3);solve satisfy;", "----------\n==========\n"},
                {"constraint int_plus(1,2,4);solve satisfy;", "=====UNSATISFIABLE=====\n"},
                {"constraint int_div(-7,4,-1);constraint int_mod(-7,4,-3);solve satisfy;", "----------\n==========\n"},
                {"constraint int_div(1,0,0);solve satisfy;", "=====UNSATISFIABLE=====\n"},
                {"var 1..1:x::output_var;constraint "
                 "int_div(x,x,x);solve::int_search([x],input_order,indomain_min,complete)satisfy;",
                 "x = 1;\n----------\n==========\n"},
                {"var 0..2:x::output_var;constraint "
                 "int_mod(x,x,x);solve::int_search([x],input_order,indomain_min,complete)satisfy;",
                 "=====UNSATISFIABLE=====\n"},
                {"constraint gecode_int_pow(3,2,9);solve satisfy;", "----------\n==========\n"},
                {"constraint gecode_int_pow(3,2,8);solve satisfy;", "=====UNSATISFIABLE=====\n"},
                {"constraint gecode_int_pow(32767,2,1073676289);solve satisfy;", "----------\n==========\n"},
                {"constraint gecode_int_pow(32768,2,0);solve satisfy;", "=====UNSATISFIABLE=====\n"},
                {"constraint gecode_int_pow(-3,3,-27);solve satisfy;", "----------\n==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return model_route_fails("var 0..2:x;var 0..2:e;var 0..4:z;constraint gecode_int_pow(x,e,z);solve satisfy;",
                                     "integer exponent expected");
        }
    } model_integer_arithmetic;

    class ModelNativePredicates : public Base {
    public:
        ModelNativePredicates() : Base("FlatZinc::Model::NativePredicates") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                // Propagation annotations
                {"array[1..2]of var 0..4:x::output_array([1..2]);"
                 "constraint int_lin_eq([1,2],x,4)::gecode_basic_propagation;"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [0, 2]);\n----------\n"
                 "% 3 solutions\n"
                 "x = array1d(1..2, [4, 0]);\n----------\n"
                 "==========\n"},
                {"array[1..3]of var 1..3:x::output_array([1..3]);"
                 "constraint gecode_all_different_int(x)::gecode_advanced_propagation;"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [1, 2, 3]);\n----------\n"
                 "% 6 solutions\n"
                 "x = array1d(1..3, [3, 2, 1]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..4:x::output_array([1..2]);"
                 "constraint int_lin_eq([1,2],x,4)::gecode_full_propagation;"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [0, 2]);\n----------\n"
                 "% 3 solutions\n"
                 "x = array1d(1..2, [4, 0]);\n----------\n"
                 "==========\n"},
                // Integer factors
                {"var 0..3:x::output_var;var 0..3:y::output_var;var 0..3:g::output_var;"
                 "constraint gecode_gcd_int(x,y,g);"
                 "solve::int_search([x,y,g],input_order,indomain_min,complete)satisfy;",
                 "g = 0;\nx = 0;\ny = 0;\n----------\n"
                 "% 16 solutions\n"
                 "g = 3;\nx = 3;\ny = 3;\n----------\n"
                 "==========\n"},
                {"var 1..3:x::output_var;var 1..3:y::output_var;var bool:b::output_var;"
                 "constraint gecode_gcd_int_reif(x,y,1,b);"
                 "solve::seq_search([int_search([x,y],input_order,indomain_min,complete),"
                 "bool_search([b],input_order,indomain_min,complete)])satisfy;",
                 "b = true;\nx = 1;\ny = 1;\n----------\n"
                 "% 9 solutions\n"
                 "b = false;\nx = 3;\ny = 3;\n----------\n"
                 "==========\n"},
                {"var -2..2:d::output_var;var -3..3:n::output_var;"
                 "constraint gecode_divides_int(d,n);"
                 "solve::int_search([d,n],input_order,indomain_min,complete)satisfy;",
                 "d = -2;\nn = -2;\n----------\n"
                 "% 21 solutions\n"
                 "d = 2;\nn = 2;\n----------\n"
                 "==========\n"},
                {"var 0..2:d::output_var;var 0..3:n::output_var;var bool:b::output_var;"
                 "constraint gecode_divides_int_imp(d,n,b);"
                 "solve::seq_search([int_search([d,n],input_order,indomain_min,complete),"
                 "bool_search([b],input_order,indomain_min,complete)])satisfy;",
                 "b = false;\nd = 0;\nn = 0;\n----------\n"
                 "% 19 solutions\n"
                 "b = false;\nd = 2;\nn = 3;\n----------\n"
                 "==========\n"},
                {"array[1..2]of var -2..2:x::output_array([1..2]);var -4..4:p::output_var;"
                 "constraint gecode_product_int(x,p);"
                 "solve::int_search([x[1],x[2],p],input_order,indomain_min,complete)satisfy;",
                 "p = 4;\nx = array1d(1..2, [-2, -2]);\n----------\n"
                 "% 25 solutions\n"
                 "p = 4;\nx = array1d(1..2, [2, 2]);\n----------\n"
                 "==========\n"},
                {"var -1..2:p::output_var;var bool:b::output_var;"
                 "constraint gecode_product_int_reif([],p,b);"
                 "solve::seq_search([int_search([p],input_order,indomain_min,complete),"
                 "bool_search([b],input_order,indomain_min,complete)])satisfy;",
                 "b = false;\np = -1;\n----------\n"
                 "% 4 solutions\n"
                 "b = false;\np = 2;\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..3:x::output_array([1..2]);var 0..2:r::output_var;"
                 "constraint gecode_product_mod_fixed_fzn(x,3,r);"
                 "solve::int_search([x[1],x[2],r],input_order,indomain_min,complete)satisfy;",
                 "r = 0;\nx = array1d(1..2, [0, 0]);\n----------\n"
                 "% 16 solutions\n"
                 "r = 0;\nx = array1d(1..2, [3, 3]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..2:x::output_array([1..2]);var 2..3:m::output_var;var bool:b::output_var;"
                 "constraint gecode_product_mod_var_fzn_reif(x,m,1,b);"
                 "solve::seq_search([int_search([x[1],x[2],m],input_order,indomain_min,complete),"
                 "bool_search([b],input_order,indomain_min,complete)])satisfy;",
                 "b = false;\nm = 2;\nx = array1d(1..2, [0, 0]);\n----------\n"
                 "% 18 solutions\n"
                 "b = true;\nm = 3;\nx = array1d(1..2, [2, 2]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..2:x::output_array([1..2]);var bool:b::output_var;"
                 "constraint gecode_product_mod_var_fzn_imp(x,2,0,b);"
                 "solve::seq_search([int_search(x,input_order,indomain_min,complete),"
                 "bool_search([b],input_order,indomain_min,complete)])satisfy;",
                 "b = false;\nx = array1d(1..2, [0, 0]);\n----------\n"
                 "% 17 solutions\n"
                 "b = true;\nx = array1d(1..2, [2, 2]);\n----------\n"
                 "==========\n"},
                {"var -9..9:x::output_var;var -3..3:y::output_var;"
                 "constraint gecode_int_nroot(x,3,y);"
                 "solve::int_search([x,y],input_order,indomain_min,complete)satisfy;",
                 "x = -9;\ny = -3;\n----------\n"
                 "% 19 solutions\n"
                 "x = 9;\ny = 2;\n----------\n"
                 "==========\n"},
                // Distances
                {"array[1..3]of var 0..4:x::output_array([1..3]);"
                 "constraint gecode_inter_distance_fzn(x,2);"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [0, 2, 4]);\n----------\n"
                 "% 6 solutions\n"
                 "x = array1d(1..3, [4, 2, 0]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..3:x::output_array([1..2]);var 0..3:d::output_var;"
                 "constraint gecode_inter_distance_fzn(x,d);"
                 "solve::int_search([x[1],x[2],d],input_order,indomain_min,complete)satisfy;",
                 "d = 0;\nx = array1d(1..2, [0, 0]);\n----------\n"
                 "% 36 solutions\n"
                 "d = 0;\nx = array1d(1..2, [3, 3]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..2:s::output_array([1..2]);var 0..9:r::output_var;"
                 "constraint gecode_minimum_distance_fzn(s,3,[0,2,4,2,0,3,4,3,0],r);"
                 "solve::int_search([s[1],s[2],r],input_order,indomain_min,complete)satisfy;",
                 "r = 0;\ns = array1d(1..2, [0, 0]);\n----------\n"
                 "% 9 solutions\n"
                 "r = 0;\ns = array1d(1..2, [2, 2]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..2:s::output_array([1..2]);var 0..9:r::output_var;"
                 "constraint gecode_minimum_distance_fzn(s,3,[0,2,4,2,0,3,4,3,0],r)::gecode_decomposed_propagation;"
                 "solve::int_search([s[1],s[2],r],input_order,indomain_min,complete)satisfy;",
                 "r = 0;\ns = array1d(1..2, [0, 0]);\n----------\n"
                 "% 9 solutions\n"
                 "r = 0;\ns = array1d(1..2, [2, 2]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..2:s::output_array([1..2]);var 0..9:r::output_var;"
                 "constraint gecode_minimum_distance_required_fzn(s,3,[0,2,4,2,0,3,4,3,0],r,[0,3,3,0]);"
                 "solve::int_search([s[1],s[2],r],input_order,indomain_min,complete)satisfy;",
                 "r = 4;\ns = array1d(1..2, [0, 2]);\n----------\n"
                 "% 4 solutions\n"
                 "r = 3;\ns = array1d(1..2, [2, 1]);\n----------\n"
                 "==========\n"},
                // Nondeterministic automaton
                {"array[1..3]of var 0..1:x::output_array([1..3]);"
                 "constraint gecode_regular_nfa_int_fzn(x,2,0,2,[{1},{1,2},{},{2}],1,{2});"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [0, 0, 1]);\n----------\n"
                 "% 4 solutions\n"
                 "x = array1d(1..3, [1, 1, 1]);\n----------\n"
                 "==========\n"},
                // Array disequality and not all equal
                {"array[1..2]of var 0..1:x::output_array([1..2]);array[1..2]of var 0..1:y::output_array([1..2]);"
                 "constraint gecode_array_int_ne(x,y);"
                 "solve::int_search([x[1],x[2],y[1],y[2]],input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [0, 0]);\ny = array1d(1..2, [0, 1]);\n----------\n"
                 "% 12 solutions\n"
                 "x = array1d(1..2, [1, 1]);\ny = array1d(1..2, [1, 0]);\n----------\n"
                 "==========\n"},
                {"var 0..1:a::output_var;var 0..1:b::output_var;var 0..1:c::output_var;"
                 "constraint gecode_array_int_ne([a],[b,c]);"
                 "solve::int_search([a,b,c],input_order,indomain_min,complete)satisfy;",
                 "a = 0;\nb = 0;\nc = 0;\n----------\n"
                 "% 8 solutions\n"
                 "a = 1;\nb = 1;\nc = 1;\n----------\n"
                 "==========\n"},
                {"array[1..2]of var bool:x::output_array([1..2]);array[1..2]of var bool:y::output_array([1..2]);"
                 "constraint gecode_array_bool_ne(x,y);"
                 "solve::bool_search([x[1],x[2],y[1],y[2]],input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [false, false]);\ny = array1d(1..2, [false, true]);\n----------\n"
                 "% 12 solutions\n"
                 "x = array1d(1..2, [true, true]);\ny = array1d(1..2, [true, false]);\n----------\n"
                 "==========\n"},
                {"var bool:a::output_var;var bool:b::output_var;"
                 "constraint gecode_array_bool_ne([a,b],[b,a]);"
                 "solve::bool_search([a,b],input_order,indomain_min,complete)satisfy;",
                 "a = false;\nb = true;\n----------\n"
                 "a = true;\nb = false;\n----------\n"
                 "==========\n"},
                {"array[1..3]of var 0..1:x::output_array([1..3]);"
                 "constraint gecode_not_all_equal_int(x);"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [0, 0, 1]);\n----------\n"
                 "% 6 solutions\n"
                 "x = array1d(1..3, [1, 1, 0]);\n----------\n"
                 "==========\n"},
                // Channels, counts, and positions
                {"array[1..3]of var bool:x::output_array([1..3]);var 0..5:v::output_var;"
                 "constraint gecode_bool_int_channel(x,v,2);"
                 "solve::seq_search([int_search([v],input_order,indomain_min,complete),"
                 "bool_search(x,input_order,indomain_min,complete)])satisfy;",
                 "v = 2;\nx = array1d(1..3, [true, false, false]);\n----------\n"
                 "% 3 solutions\n"
                 "v = 4;\nx = array1d(1..3, [false, false, true]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..1:x::output_array([1..2]);var 0..1:v::output_var;var 0..2:c::output_var;"
                 "constraint gecode_count_int_fzn(x,v,4,c);"
                 "solve::int_search([x[1],x[2],v,c],input_order,indomain_min,complete)satisfy;",
                 "c = 1;\nv = 1;\nx = array1d(1..2, [0, 0]);\n----------\n"
                 "% 8 solutions\n"
                 "c = 2;\nv = 0;\nx = array1d(1..2, [1, 1]);\n----------\n"
                 "==========\n"},
                {"array[1..3]of var 0..1:x::output_array([1..3]);var 1..3:i::output_var;"
                 "constraint gecode_arg_min_int(x,1,i,false);"
                 "solve::int_search([x[1],x[2],x[3],i],input_order,indomain_min,complete)satisfy;",
                 "i = 1;\nx = array1d(1..3, [0, 0, 0]);\n----------\n"
                 "% 15 solutions\n"
                 "i = 3;\nx = array1d(1..3, [1, 1, 1]);\n----------\n"
                 "==========\n"},
                {"array[1..3]of var 0..1:x::output_array([1..3]);var 0..2:i::output_var;"
                 "constraint gecode_arg_max_int(x,0,i,true);"
                 "solve::int_search([x[1],x[2],x[3],i],input_order,indomain_min,complete)satisfy;",
                 "i = 0;\nx = array1d(1..3, [0, 0, 0]);\n----------\n"
                 "% 8 solutions\n"
                 "i = 0;\nx = array1d(1..3, [1, 1, 1]);\n----------\n"
                 "==========\n"},
                {"var 1..2:x::output_var;constraint gecode_arg_min_int([x,x],1,x,false);"
                 "solve::int_search([x],input_order,indomain_min,complete)satisfy;",
                 "x = 1;\n----------\nx = 2;\n----------\n==========\n"},
                {"array[1..3]of var bool:x::output_array([1..3]);var 1..3:i::output_var;"
                 "constraint gecode_arg_max_bool(x,1,i,false);"
                 "solve::seq_search([int_search([i],input_order,indomain_min,complete),"
                 "bool_search(x,input_order,indomain_min,complete)])satisfy;",
                 "i = 1;\nx = array1d(1..3, [false, false, false]);\n----------\n"
                 "% 15 solutions\n"
                 "i = 3;\nx = array1d(1..3, [true, true, true]);\n----------\n"
                 "==========\n"},
                {"array[1..3]of var 0..2:x::output_array([1..3]);"
                 "constraint gecode_all_different_offset_fzn([0,1,2],x);"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [0, 0, 0]);\n----------\n"
                 "% 14 solutions\n"
                 "x = array1d(1..3, [2, 2, 2]);\n----------\n"
                 "==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return true;
        }
    } model_native_predicates;

    class ModelRoutedGlobals : public Base {
    public:
        ModelRoutedGlobals() : Base("FlatZinc::Model::RoutedGlobals") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                // Matching counts within the native limits
                {"array[1..3]of var 0..2:x::output_array([1..3]);var 0..3:n::output_var;"
                 "constraint gecode_count_matches_fzn(x,[0,1,2],1,n);"
                 "solve::int_search([x[1],x[2],x[3],n],input_order,indomain_min,complete)satisfy;",
                 "n = 1;\nx = array1d(1..3, [0, 0, 0]);\n----------\n"
                 "% 27 solutions\n"
                 "n = 1;\nx = array1d(1..3, [2, 2, 2]);\n----------\n"
                 "==========\n"},
                {"array[1..3]of var 0..2:x::output_array([1..3]);"
                 "constraint gecode_count_matches_fzn(x,[1,1,2],3,1);"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [0, 0, 0]);\n----------\n"
                 "% 20 solutions\n"
                 "x = array1d(1..3, [2, 2, 2]);\n----------\n"
                 "==========\n"},
                {"var 0..2:z::output_var;var 0..2:n::output_var;"
                 "constraint gecode_count_matches_fzn([z,z],[1,2],5,n);"
                 "solve::int_search([z,n],input_order,indomain_min,complete)satisfy;",
                 "n = 0;\nz = 0;\n----------\n"
                 "% 5 solutions\n"
                 "n = 1;\nz = 2;\n----------\n"
                 "==========\n"},
                // Matching counts whose offsets overflow the native limits
                {"var -10..2147483646:x::output_var;var 0..2:n::output_var;"
                 "constraint gecode_count_matches_fzn([x,x],[-2147483646,-9],1,n);"
                 "constraint int_le(x,-8);"
                 "solve::int_search([x,n],input_order,indomain_min,complete)satisfy;",
                 "n = 0;\nx = -10;\n----------\n"
                 "% 3 solutions\n"
                 "n = 0;\nx = -8;\n----------\n"
                 "==========\n"},
                {"var 0..2:z::output_var;var -2147483646..10:y::output_var;var 0..2:n::output_var;"
                 "constraint gecode_count_matches_fzn([z,y],[2147483646,1],4,n);"
                 "constraint int_ge(y,0);"
                 "solve::int_search([z,y,n],input_order,indomain_min,complete)satisfy;",
                 "n = 1;\ny = 0;\nz = 0;\n----------\n"
                 "% 63 solutions\n"
                 "n = 2;\ny = 10;\nz = 2;\n----------\n"
                 "==========\n"},
                // Sorting with a permutation
                {"array[1..3]of var 0..2:x::output_array([1..3]);array[1..3]of var 0..2:y::output_array([1..3]);"
                 "array[1..3]of var 1..3:p::output_array([1..3]);"
                 "constraint gecode_sort_permutation(x,y,p,1);"
                 "solve::int_search([x[1],x[2],x[3],y[1],y[2],y[3],p[1],p[2],p[3]],"
                 "input_order,indomain_min,complete)satisfy;",
                 "p = array1d(1..3, [1, 2, 3]);\n"
                 "x = array1d(1..3, [0, 0, 0]);\n"
                 "y = array1d(1..3, [0, 0, 0]);\n"
                 "----------\n"
                 "% 60 solutions\n"
                 "p = array1d(1..3, [3, 2, 1]);\n"
                 "x = array1d(1..3, [2, 2, 2]);\n"
                 "y = array1d(1..3, [2, 2, 2]);\n"
                 "----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..1:x::output_array([1..2]);array[1..2]of var 0..1:y::output_array([1..2]);"
                 "array[1..2]of var 0..1:p::output_array([1..2]);"
                 "constraint gecode_sort_permutation(x,y,p,0);"
                 "solve::int_search([x[1],x[2],y[1],y[2],p[1],p[2]],input_order,indomain_min,complete)satisfy;",
                 "p = array1d(1..2, [0, 1]);\n"
                 "x = array1d(1..2, [0, 0]);\n"
                 "y = array1d(1..2, [0, 0]);\n"
                 "----------\n"
                 "% 6 solutions\n"
                 "p = array1d(1..2, [1, 0]);\n"
                 "x = array1d(1..2, [1, 1]);\n"
                 "y = array1d(1..2, [1, 1]);\n"
                 "----------\n"
                 "==========\n"},
                // Conditionals
                {"var bool:b::output_var;var 0..2:y::output_var;var 0..3:z::output_var;"
                 "constraint gecode_int_ite(b,3,y,z);"
                 "solve::seq_search([bool_search([b],input_order,indomain_min,complete),"
                 "int_search([y,z],input_order,indomain_min,complete)])satisfy;",
                 "b = false;\ny = 0;\nz = 0;\n----------\n"
                 "% 6 solutions\n"
                 "b = true;\ny = 2;\nz = 3;\n----------\n"
                 "==========\n"},
                {"var bool:b::output_var;var bool:x::output_var;var bool:y::output_var;var bool:z::output_var;"
                 "constraint gecode_bool_ite(b,x,y,z);"
                 "solve::bool_search([b,x,y,z],input_order,indomain_min,complete)satisfy;",
                 "b = false;\nx = false;\ny = false;\nz = false;\n----------\n"
                 "% 8 solutions\n"
                 "b = true;\nx = true;\ny = true;\nz = true;\n----------\n"
                 "==========\n"},
#ifdef GECODE_HAS_SET_VARS
                {"var bool:b::output_var;var set of 1..2:x::output_var;var set of 1..2:y::output_var;"
                 "var set of 1..2:z::output_var;constraint gecode_set_ite(b,x,y,z);"
                 "solve::seq_search([bool_search([b],input_order,indomain_min,complete),"
                 "set_search([x,y],input_order,indomain_min,complete)])satisfy;",
                 "b = false;\nx = 1..2;\ny = 1..2;\nz = 1..2;\n----------\n"
                 "% 32 solutions\n"
                 "b = true;\nx = {};\ny = {};\nz = {};\n----------\n"
                 "==========\n"},
#endif
                // Optional and excepted all-different
                {"array[1..3]of var 0..2:x::output_array([1..3]);array[1..3]of var bool:p::output_array([1..3]);"
                 "constraint gecode_all_different_optional(x,p);"
                 "solve::seq_search([bool_search(p,input_order,indomain_min,complete),"
                 "int_search(x,input_order,indomain_min,complete)])satisfy;",
                 "p = array1d(1..3, [false, false, false]);\nx = array1d(1..3, [0, 0, 0]);\n----------\n"
                 "% 168 solutions\n"
                 "p = array1d(1..3, [true, true, true]);\nx = array1d(1..3, [2, 1, 0]);\n----------\n"
                 "==========\n"},
                {"var 0..2:a::output_var;var 0..2:b::output_var;array[1..3]of var bool:p::output_array([1..3]);"
                 "constraint gecode_all_different_optional([a,a,b],p);"
                 "solve::seq_search([bool_search(p,input_order,indomain_min,complete),"
                 "int_search([a,b],input_order,indomain_min,complete)])satisfy;",
                 "a = 0;\nb = 0;\np = array1d(1..3, [false, false, false]);\n----------\n"
                 "% 48 solutions\n"
                 "a = 2;\nb = 1;\np = array1d(1..3, [true, false, true]);\n----------\n"
                 "==========\n"},
                {"var 0..0:a::output_var;var 0..0:b::output_var;var 0..2:c::output_var;var bool:q::output_var;"
                 "constraint gecode_all_different_optional([a,b,c],[true,true,q]);"
                 "solve::int_search([c],input_order,indomain_min,complete)satisfy;",
                 "=====UNSATISFIABLE=====\n"},
                {"array[1..3]of var 0..2:x::output_array([1..3]);"
                 "constraint gecode_all_different_except(x,0);"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [0, 0, 0]);\n----------\n"
                 "% 13 solutions\n"
                 "x = array1d(1..3, [2, 1, 0]);\n----------\n"
                 "==========\n"},
                {"array[1..3]of var 0..2:x::output_array([1..3]);"
                 "constraint gecode_all_different_except(x,2);"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [0, 1, 2]);\n----------\n"
                 "% 13 solutions\n"
                 "x = array1d(1..3, [2, 2, 2]);\n----------\n"
                 "==========\n"},
#ifdef GECODE_HAS_FLOAT_VARS
                // Float conditionals, implications, extrema and powers
                {"var bool:b::output_var;var 1.0..1.0:x;var 2.0..2.0:y;var 0.0..3.0:z::output_var;"
                 "constraint gecode_float_ite(b,x,y,z);"
                 "solve::bool_search([b],input_order,indomain_min,complete)satisfy;",
                 "b = false;\nz = 2.0;\n----------\n"
                 "b = true;\nz = 1.0;\n----------\n"
                 "==========\n"},
                {"var 1.0..1.0:x;var 2.0..2.0:y;var bool:b::output_var;var bool:c::output_var;"
                 "var bool:d::output_var;var bool:e::output_var;var bool:f::output_var;"
                 "constraint gecode_float_rel_imp_fzn(x,1,y,b);constraint gecode_float_rel_imp_fzn(x,3,y,c);"
                 "constraint gecode_float_rel_imp_fzn(x,4,y,d);constraint gecode_float_rel_imp_fzn(x,5,y,e);"
                 "constraint gecode_float_rel_imp_fzn(x,6,y,f);"
                 "solve::bool_search([b,c,d,e,f],input_order,indomain_min,complete)satisfy;",
                 "b = false;\nc = false;\nd = false;\ne = false;\nf = false;\n----------\n"
                 "% 4 solutions\n"
                 "b = false;\nc = true;\nd = true;\ne = false;\nf = false;\n----------\n"
                 "==========\n"},
                {"var 1.0..1.0:a;var 2.0..2.0:b;var 0.0..5.0:m::output_var;var 0.0..5.0:n::output_var;"
                 "constraint gecode_float_array_min([a,b],m);constraint gecode_float_array_max([a,b],n);"
                 "solve satisfy;",
                 "m = 1.0;\nn = 2.0;\n----------\n==========\n"},
                {"var 2.0..2.0:x;var 0.0..10.0:y::output_var;var 0.0..10.0:z::output_var;"
                 "constraint gecode_float_pow(x,3,y);constraint gecode_float_pow(x,2,z);"
                 "solve satisfy;",
                 "y = 8.0;\nz = 4.0;\n----------\n==========\n"},
#ifdef GECODE_HAS_MPFR
                {"var 3.0..3.0:e;var 0.0..10.0:y::output_var;"
                 "constraint gecode_float_pow_base(2.0,e,y);solve satisfy;",
                 "y = 8.0;\n----------\n==========\n"},
#endif
#endif
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return true;
        }
    } model_routed_globals;

    /// An argument sort over the variables v0, v1, ..., where position i of
    /// the sorted array is variable x_vars[i].
    struct ArgSortFixture {
        std::vector<int> x_vars;
        int low, high;
        int offset;
        int p_low, p_high;
    };

    std::string
    arg_sort_source(const ArgSortFixture& f) {
        const int variables = *std::ranges::max_element(f.x_vars) + 1;
        const std::string n = std::to_string(f.x_vars.size());
        std::ostringstream source;
        std::ostringstream x, p;
        for (int v = 0; v < variables; v++)
            source << "var " << f.low << ".." << f.high << ":v" << v << ";";
        for (std::size_t i = 0; i < f.x_vars.size(); i++) {
            source << "var " << f.p_low << ".." << f.p_high << ":p" << i << ";";
            x << (i ? "," : "") << 'v' << f.x_vars[i];
            p << (i ? "," : "") << 'p' << i;
        }
        source << "array[1.." << n << "]of var int:x::output_array([1.." << n << "])=[" << x.str() << "];"
               << "array[1.." << n << "]of var int:p::output_array([1.." << n << "])=[" << p.str() << "];"
               << "constraint gecode_arg_sort_int_offset(x," << f.offset << ",p);"
               << "solve::int_search([";
        for (int v = 0; v < variables; v++)
            source << 'v' << v << ',';
        source << p.str() << "],input_order,indomain_min,complete)satisfy;";
        return source.str();
    }

    /// Whether \a p is the argument sort of \a x by MiniZinc's definition:
    /// all_different(p) and, for neighbours, x[p[j]] <= x[p[j+1]] with
    /// p[j] < p[j+1] when the values are equal. Indexing x outside its index
    /// set is undefined, which fails the constraint. Only neighbours index x,
    /// so a single value leaves p free; fzn_arg_sort_int.mzn therefore posts
    /// the native predicate only for two or more values.
    bool
    minizinc_arg_sort(const std::vector<int>& x, int offset, const std::vector<int>& p) {
        const int n = static_cast<int>(x.size());
        for (int i = 0; i < n; i++)
            for (int j = 0; j < i; j++)
                if (p[i] == p[j])
                    return false;
        for (int j = 0; j + 1 < n; j++) {
            if (p[j] < offset || p[j] >= offset + n || p[j + 1] < offset || p[j + 1] >= offset + n)
                return false;
            const int first = x[p[j] - offset], second = x[p[j + 1] - offset];
            if (first > second || (first == second && p[j] >= p[j + 1]))
                return false;
        }
        return true;
    }

    /// Advance \a values to the next assignment over low..high, returning
    /// false after the last one.
    bool
    next_assignment(std::vector<int>& values, int low, int high) {
        for (int& value : values) {
            if (value < high) {
                value++;
                return true;
            }
            value = low;
        }
        return false;
    }

    /// The solutions of fixture \a f by MiniZinc's definition, as x then p.
    std::set<std::vector<int>>
    expected_arg_sorts(const ArgSortFixture& f) {
        const std::size_t n = f.x_vars.size();
        std::vector<int> v(*std::ranges::max_element(f.x_vars) + 1, f.low);
        std::set<std::vector<int>> solutions;
        do {
            std::vector<int> x(n);
            for (std::size_t i = 0; i < n; i++)
                x[i] = v[f.x_vars[i]];
            std::vector<int> p(n, f.p_low);
            do {
                if (minizinc_arg_sort(x, f.offset, p)) {
                    std::vector<int> solution = x;
                    solution.insert(solution.end(), p.begin(), p.end());
                    solutions.insert(solution);
                }
            } while (next_assignment(p, f.p_low, f.p_high));
        } while (next_assignment(v, f.low, f.high));
        return solutions;
    }

    /// The values of the output arrays x and p in each solution of \a output.
    std::set<std::vector<int>>
    reported_arg_sorts(const std::string& output) {
        std::set<std::vector<int>> solutions;
        std::vector<int> x, p;
        std::istringstream input(output);
        std::string line;
        while (std::getline(input, line)) {
            if (line == "----------") {
                x.insert(x.end(), p.begin(), p.end());
                solutions.insert(x);
                x.clear();
                p.clear();
                continue;
            }
            if (!line.starts_with("x = ") && !line.starts_with("p = "))
                continue;
            std::vector<int>& values = line[0] == 'x' ? x : p;
            std::istringstream elements(line.substr(line.find('[') + 1));
            int value;
            while (elements >> value) {
                values.push_back(value);
                elements.ignore(1);
            }
        }
        return solutions;
    }

    class ModelArgSort : public Base {
    public:
        ModelArgSort() : Base("FlatZinc::Model::ArgSort") {}
        bool
        run() override {
            // Duplicates, a permutation domain wider than the index set,
            // shared values, and zero, positive and negative offsets
            const ArgSortFixture fixtures[] = {
                {{0, 1, 2}, 1, 2, 1, 0, 4},
                {{0, 1, 2, 3}, 0, 1, 0, 0, 3},
                {{0, 1, 2}, 0, 2, -1, -2, 2},
                {{0, 0, 1}, 1, 2, 3, 2, 6},
            };
            for (const ArgSortFixture& f : fixtures) {
                const std::string source = arg_sort_source(f);
                const auto expected = expected_arg_sorts(f);
                for (unsigned int level = 0; level < 4; level++) {
                    const RunResult modeled =
                        run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                    if (!modeled.errors.empty() || reported_arg_sorts(modeled.output) != expected ||
                        !completes_with(modeled.output, expected.size())) {
                        olog << "O" << level << ": arg_sort differs from the MiniZinc definition: " << source << '\n';
                        return false;
                    }
                }
            }
            const char* mismatch = "constraint gecode_arg_sort_int_offset([1,2],1,[1]);solve satisfy;";
            return model_route_fails_at_all_levels(mismatch, "Sizes of argument arrays mismatch");
        }
    } model_arg_sort;

    /// A strictly increasing chain whose elements are the variables v0, v1,
    /// ... over low..high, or integer literals.
    struct StrictChainFixture {
        std::vector<std::string> elements;
        int variables;
        int low, high;
    };

    std::string
    strict_chain_source(const StrictChainFixture& f) {
        const std::string n = std::to_string(f.variables);
        std::ostringstream source, v, x;
        for (int i = 0; i < f.variables; i++) {
            source << "var " << f.low << ".." << f.high << ":v" << i << ";";
            v << (i ? "," : "") << 'v' << i;
        }
        for (std::size_t i = 0; i < f.elements.size(); i++)
            x << (i ? "," : "") << f.elements[i];
        source << "array[1.." << n << "]of var int:v::output_array([1.." << n << "])=[" << v.str() << "];"
               << "constraint gecode_strictly_increasing_int([" << x.str() << "]);"
               << "solve::int_search(v,input_order,indomain_min,complete)satisfy;";
        return source.str();
    }

    /// The solutions of fixture \a f by MiniZinc's definition, which requires
    /// each element to be less than its successor.
    std::set<std::vector<int>>
    expected_strict_chains(const StrictChainFixture& f) {
        std::vector<int> v(f.variables, f.low);
        std::set<std::vector<int>> solutions;
        do {
            std::vector<int> x;
            x.reserve(f.elements.size());
            for (const std::string& element : f.elements)
                x.push_back(element.starts_with('v') ? v[std::stoi(element.substr(1))] : std::stoi(element));
            if (std::ranges::adjacent_find(x, std::greater_equal<>()) == x.end())
                solutions.insert(v);
        } while (next_assignment(v, f.low, f.high));
        return solutions;
    }

    /// The values of the output array v in each solution of \a output.
    std::set<std::vector<int>>
    reported_v_arrays(const std::string& output) {
        std::set<std::vector<int>> solutions;
        std::istringstream input(output);
        std::string line;
        while (std::getline(input, line)) {
            if (!line.starts_with("v = "))
                continue;
            std::vector<int> values;
            std::istringstream elements(line.substr(line.find('[') + 1));
            int value;
            while (elements >> value) {
                values.push_back(value);
                elements.ignore(1);
            }
            solutions.insert(values);
        }
        return solutions;
    }

    class ModelStrictlyIncreasing : public Base {
    public:
        ModelStrictlyIncreasing() : Base("FlatZinc::Model::StrictlyIncreasing") {}
        bool
        run() override {
            // Empty and single chains, an order that differs from the variable
            // order, a literal, a repeated variable, and negative values
            const StrictChainFixture fixtures[] = {
                {{}, 1, 0, 1},
                {{"v0"}, 1, 0, 2},
                {{"v0", "v1", "v2"}, 3, 1, 4},
                {{"v2", "v0", "v1"}, 3, 0, 3},
                {{"v0", "2", "v1"}, 2, 0, 4},
                {{"v0", "v1", "v0"}, 2, 0, 3},
                {{"v0", "v1", "v2", "v3"}, 4, -2, 2},
            };
            for (const StrictChainFixture& f : fixtures) {
                const std::string source = strict_chain_source(f);
                const auto expected = expected_strict_chains(f);
                for (unsigned int level = 0; level < 4; level++) {
                    const RunResult modeled =
                        run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                    if (!modeled.errors.empty() || reported_v_arrays(modeled.output) != expected ||
                        !completes_with(modeled.output, expected.size())) {
                        olog << "O" << level << ": strictly_increasing differs from the MiniZinc definition: " << source
                             << '\n';
                        return false;
                    }
                }
            }
            return true;
        }
    } model_strictly_increasing;

    /// A precedence chain over the variables v0, v1, ... over low..high:
    /// value_precede_chain over \a order, or seq_precede_chain without one.
    struct PrecedeChainFixture {
        std::optional<std::vector<int>> order;
        int variables;
        int low, high;
    };

    /// Post the integer relation \a relation between each variable of
    /// fixture \a f and \a value.
    void
    post_on_each(std::ostringstream& source, const PrecedeChainFixture& f, const char* relation, int value) {
        for (int i = 0; i < f.variables; i++)
            source << "constraint " << relation << "(v" << i << ',' << value << ");";
    }

    /// The FlatZinc that fzn_value_precede_chain_int.mzn and
    /// fzn_seq_precede_chain_int.mzn emit for fixture \a f, which has values
    /// of at least 0 for seq_precede_chain.
    std::string
    precede_chain_source(const PrecedeChainFixture& f) {
        const std::string n = std::to_string(f.variables);
        std::ostringstream source, v;
        source << "predicate gecode_precede(array[int] of var int:x,int:s,int:t);";
        for (int i = 0; i < f.variables; i++) {
            source << "var " << f.low << ".." << f.high << ":v" << i << ";";
            v << (i ? "," : "") << 'v' << i;
        }
        source << "array[1.." << n << "]of var int:v::output_array([1.." << n << "])=[" << v.str() << "];";
        std::vector<int> chain;
        if (f.order) {
            chain = *f.order;
        } else {
            const int length = std::min(f.high, f.variables);
            if (f.high > length)
                post_on_each(source, f, "int_le", length);
            for (int value = 1; value <= length; value++)
                chain.push_back(value);
        }
        for (std::size_t i = 0; i + 1 < chain.size(); i++) {
            const int before = chain[i], after = chain[i + 1];
            if (after < f.low || after > f.high)
                continue;
            if (before == after || before < f.low || before > f.high)
                post_on_each(source, f, "int_ne", after);
            else
                source << "constraint gecode_precede(v," << before << ',' << after << ");";
        }
        source << "solve::int_search(v,input_order,indomain_min,complete)satisfy;";
        return source.str();
    }

    /// Whether \a x satisfies fixture \a f by MiniZinc's standard definitions.
    /// value_precede_chain maps each value to the sum of its one-based
    /// positions in the order, or 0, which must lie in 0..length(order) and
    /// satisfy seq_precede_chain. seq_precede_chain allows each positive
    /// value at most one above the largest earlier value, and is false when
    /// no value is at least 0.
    bool
    minizinc_precede_chain(const PrecedeChainFixture& f, std::vector<int> x) {
        if (f.order) {
            const std::vector<int>& order = *f.order;
            if (order.empty())
                return true;
            for (int& value : x) {
                std::size_t position = 0;
                for (std::size_t i = 0; i < order.size(); i++)
                    if (order[i] == value)
                        position += i + 1;
                if (position > order.size())
                    return false;
                value = static_cast<int>(position);
            }
        } else if (f.high < 0) {
            return false;
        }
        int largest = 0;
        for (int value : x) {
            if (value > largest + 1)
                return false;
            largest = std::max(largest, value);
        }
        return true;
    }

    /// The solutions of fixture \a f by MiniZinc's standard definitions.
    std::set<std::vector<int>>
    expected_precede_chains(const PrecedeChainFixture& f) {
        std::vector<int> v(f.variables, f.low);
        std::set<std::vector<int>> solutions;
        do {
            if (minizinc_precede_chain(f, v))
                solutions.insert(v);
        } while (next_assignment(v, f.low, f.high));
        return solutions;
    }

    class ModelPrecedeChain : public Base {
    public:
        ModelPrecedeChain() : Base("FlatZinc::Model::PrecedeChain") {}
        bool
        run() override {
            // value_precede_chain with the identity order, a permutation,
            // negative values, repeated values, and values outside the domain;
            // seq_precede_chain with an upper bound above the number of
            // variables
            const PrecedeChainFixture fixtures[] = {
                {std::vector<int>{1, 2, 3}, 3, 1, 3},
                {std::vector<int>{3, 1, 2}, 3, 0, 3},
                {std::vector<int>{-1, 0, 1}, 3, -1, 2},
                {std::vector<int>{1, 2, 1}, 3, 0, 3},
                {std::vector<int>{1, 1, 2}, 3, 0, 3},
                {std::vector<int>{1, 2, 3, 2}, 4, 0, 3},
                {std::vector<int>{1, 5, 2}, 3, 0, 3},
                {std::vector<int>{1, 2, 5}, 3, 0, 3},
                {std::nullopt, 3, 0, 3},
                {std::nullopt, 3, -1, 5},
            };
            for (const PrecedeChainFixture& f : fixtures) {
                const std::string source = precede_chain_source(f);
                const auto expected = expected_precede_chains(f);
                for (unsigned int level = 0; level < 4; level++) {
                    const RunResult modeled =
                        run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                    if (!modeled.errors.empty() || reported_v_arrays(modeled.output) != expected ||
                        !completes_with(modeled.output, expected.size())) {
                        olog << "O" << level << ": precedence chain differs from the MiniZinc definition: " << source
                             << '\n';
                        return false;
                    }
                }
            }
            return true;
        }
    } model_precede_chain;

    /// A DFA with states 1..states over the symbols first..last, with the
    /// target of each state and symbol in row-major order, where 0 rejects.
    /// Its input is the variables v0, v1, ... over low..high, or integer
    /// literals.
    struct RegularSymbolSetFixture {
        int states, first, last;
        std::vector<int> transitions;
        int initial;
        std::vector<int> finals;
        std::vector<std::string> elements;
        int variables;
        int low, high;
    };

    /// The FlatZinc that fzn_regular_set.mzn emits for fixture \a f.
    std::string
    regular_symbol_set_source(const RegularSymbolSetFixture& f) {
        const std::string n = std::to_string(f.variables);
        std::ostringstream source, v, x, d, finals;
        source << "predicate gecode_regular_set(array[int] of var int:x,int:Q,int:Smin,int:Smax,"
                  "array[int] of int:d,int:q0,set of int:F);";
        for (int i = 0; i < f.variables; i++) {
            source << "var " << f.low << ".." << f.high << ":v" << i << ";";
            v << (i ? "," : "") << 'v' << i;
        }
        for (std::size_t i = 0; i < f.elements.size(); i++)
            x << (i ? "," : "") << f.elements[i];
        for (std::size_t i = 0; i < f.transitions.size(); i++)
            d << (i ? "," : "") << f.transitions[i];
        for (std::size_t i = 0; i < f.finals.size(); i++)
            finals << (i ? "," : "") << f.finals[i];
        source << "array[1.." << n << "]of var int:v::output_array([1.." << n << "])=[" << v.str() << "];"
               << "constraint gecode_regular_set([" << x.str() << "]," << f.states << ',' << f.first << ',' << f.last
               << ",[" << d.str() << "]," << f.initial << ",{" << finals.str() << "});"
               << "solve::int_search(v,input_order,indomain_min,complete)satisfy;";
        return source.str();
    }

    /// Whether the DFA of fixture \a f accepts \a input by MiniZinc's standard
    /// definition: every symbol lies in first..last, every transition leads
    /// to a state, and the last state is final.
    bool
    minizinc_regular_accepts(const RegularSymbolSetFixture& f, const std::vector<int>& input) {
        const int symbols = f.last - f.first + 1;
        int state = f.initial;
        for (int symbol : input) {
            if (symbol < f.first || symbol > f.last)
                return false;
            state = f.transitions[(state - 1) * symbols + symbol - f.first];
            if (state == 0)
                return false;
        }
        return std::ranges::find(f.finals, state) != f.finals.end();
    }

    /// The solutions of fixture \a f by MiniZinc's standard definition.
    std::set<std::vector<int>>
    expected_regular_symbol_sets(const RegularSymbolSetFixture& f) {
        std::vector<int> v(f.variables, f.low);
        std::set<std::vector<int>> solutions;
        do {
            std::vector<int> input;
            input.reserve(f.elements.size());
            for (const std::string& element : f.elements)
                input.push_back(element.starts_with('v') ? v[std::stoi(element.substr(1))] : std::stoi(element));
            if (minizinc_regular_accepts(f, input))
                solutions.insert(v);
        } while (next_assignment(v, f.low, f.high));
        return solutions;
    }

    class ModelRegularSymbolSet : public Base {
    public:
        ModelRegularSymbolSet() : Base("FlatZinc::Model::RegularSymbolSet") {}
        bool
        run() override {
            // Symbol sets that start above 1, at a negative value, and that
            // hold a single symbol; variables that take values outside the
            // symbols; rejecting transitions; a literal and a repeated
            // variable; and no final states
            const RegularSymbolSetFixture fixtures[] = {
                {2, 3, 4, {1, 2, 2, 1}, 1, {2}, {"v0", "v1", "v2"}, 3, 2, 5},
                {3, -1, 0, {2, 1, 3, 0, 3, 3}, 1, {1, 3}, {"v0", "v1", "v2"}, 3, -2, 1},
                {3, 3, 5, {1, 2, 0, 3, 0, 1, 2, 2, 2}, 1, {2, 3}, {"v0", "4", "v1", "v0"}, 2, 2, 6},
                {1, 7, 7, {1}, 1, {1}, {"v0", "v1"}, 2, 6, 8},
                {2, 3, 4, {1, 2, 2, 1}, 1, {}, {"v0", "v1"}, 2, 3, 4},
            };
            for (const RegularSymbolSetFixture& f : fixtures) {
                const std::string source = regular_symbol_set_source(f);
                const auto expected = expected_regular_symbol_sets(f);
                for (unsigned int level = 0; level < 4; level++) {
                    const RunResult modeled =
                        run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                    if (!modeled.errors.empty() || reported_v_arrays(modeled.output) != expected ||
                        !completes_with(modeled.output, expected.size())) {
                        olog << "O" << level << ": regular symbol set differs from the MiniZinc definition: " << source
                             << '\n';
                        return false;
                    }
                }
            }
            return true;
        }
    } model_regular_symbol_set;

#ifdef GECODE_HAS_SET_VARS
    /// The image t of a roots fixture: a variable, a literal, or s itself.
    enum class RootsImage { Variable, Literal, Positions };

    /// A gecode_roots constraint over the variables v0, v1, ... over
    /// low..high, or integer literals, whose positions count from the offset.
    /// The positions s and a variable image t range over their upper bounds;
    /// a literal image is the literal set of its upper bound.
    struct RootsFixture {
        std::vector<std::string> elements;
        int variables;
        int low, high;
        int offset;
        /// The image bound is unused when the image is the positions.
        std::vector<int> positions_bound, image_bound;
        RootsImage image;
    };

    /// A solution of a roots fixture: the variables, s and t.
    using RootsSolution = std::vector<std::vector<int>>;

    std::string
    set_literal(const std::vector<int>& elements) {
        std::ostringstream literal;
        literal << '{';
        for (std::size_t i = 0; i < elements.size(); i++)
            literal << (i ? "," : "") << elements[i];
        literal << '}';
        return literal.str();
    }

    /// The FlatZinc that fzn_roots.mzn emits for fixture \a f.
    std::string
    roots_source(const RootsFixture& f) {
        std::ostringstream source, v, x;
        source << "predicate gecode_roots(array[int] of var int:x,int:xoff,var set of int:s,var set of int:t);";
        for (int i = 0; i < f.variables; i++) {
            source << "var " << f.low << ".." << f.high << ":v" << i << ";";
            v << (i ? "," : "") << 'v' << i;
        }
        for (std::size_t i = 0; i < f.elements.size(); i++)
            x << (i ? "," : "") << f.elements[i];
        const std::string n = std::to_string(f.variables);
        source << "array[1.." << n << "]of var int:v::output_array([1.." << n << "])=[" << v.str() << "];"
               << "var set of " << set_literal(f.positions_bound) << ":s::output_var;";
        if (f.image == RootsImage::Variable)
            source << "var set of " << set_literal(f.image_bound) << ":t::output_var;";
        const std::string t = f.image == RootsImage::Variable  ? "t"
                              : f.image == RootsImage::Literal ? set_literal(f.image_bound)
                                                               : "s";
        source << "constraint gecode_roots([" << x.str() << "]," << f.offset << ",s," << t << ")"
               << (f.image == RootsImage::Positions ? "" : "::defines_var(s)") << ";"
               << "solve::seq_search([int_search(v,input_order,indomain_min,complete),set_search(["
               << (f.image == RootsImage::Variable ? "s,t" : "s") << "],input_order,indomain_min,complete)])satisfy;";
        return source.str();
    }

    /// The subsets of \a elements.
    std::vector<std::vector<int>>
    subsets(const std::vector<int>& elements) {
        std::vector<std::vector<int>> all;
        for (unsigned int mask = 0; mask < (1U << elements.size()); mask++) {
            std::vector<int> subset;
            for (std::size_t i = 0; i < elements.size(); i++)
                if (mask & (1U << i))
                    subset.push_back(elements[i]);
            all.push_back(subset);
        }
        return all;
    }

    /// The solutions of fixture \a f by MiniZinc's standard definition: s
    /// holds a position exactly when the element there is in t, and positions
    /// outside the elements are undefined and therefore not in s.
    std::set<RootsSolution>
    expected_roots(const RootsFixture& f) {
        std::vector<int> v(f.variables, f.low);
        const std::vector<std::vector<int>> images = f.image == RootsImage::Literal
                                                         ? std::vector<std::vector<int>>{f.image_bound}
                                                     : f.image == RootsImage::Variable ? subsets(f.image_bound)
                                                                                       : subsets(f.positions_bound);
        std::set<RootsSolution> solutions;
        do {
            for (const std::vector<int>& t : images) {
                std::vector<int> s;
                for (std::size_t i = 0; i < f.elements.size(); i++) {
                    const std::string& e = f.elements[i];
                    const int value = e.starts_with('v') ? v[std::stoi(e.substr(1))] : std::stoi(e);
                    if (std::ranges::find(t, value) != t.end())
                        s.push_back(f.offset + static_cast<int>(i));
                }
                std::ranges::sort(s);
                if (std::ranges::includes(f.positions_bound, s) && (f.image != RootsImage::Positions || s == t))
                    solutions.insert({v, s, f.image == RootsImage::Variable ? t : std::vector<int>{}});
            }
        } while (next_assignment(v, f.low, f.high));
        return solutions;
    }

    /// The elements of a set printed as {a,b,...} or a..b.
    std::vector<int>
    printed_set(const std::string& text) {
        std::vector<int> elements;
        if (const std::size_t dots = text.find(".."); dots != std::string::npos) {
            for (int e = std::stoi(text.substr(0, dots)); e <= std::stoi(text.substr(dots + 2)); e++)
                elements.push_back(e);
            return elements;
        }
        std::istringstream input(text.substr(1));
        int element;
        while (input >> element) {
            elements.push_back(element);
            input.ignore(1);
        }
        return elements;
    }

    /// The variables, s and t of each solution in \a output.
    std::set<RootsSolution>
    reported_roots(const std::string& output) {
        std::set<RootsSolution> solutions;
        RootsSolution solution(3);
        std::istringstream input(output);
        std::string line;
        while (std::getline(input, line)) {
            if (line == "----------") {
                solutions.insert(solution);
                solution.assign(3, {});
            } else if (line.starts_with("v = ")) {
                std::istringstream elements(line.substr(line.find('[') + 1));
                int value;
                while (elements >> value) {
                    solution[0].push_back(value);
                    elements.ignore(1);
                }
            } else if (line.starts_with("s = ") || line.starts_with("t = ")) {
                solution[line[0] == 's' ? 1 : 2] = printed_set(line.substr(4, line.size() - 5));
            }
        }
        return solutions;
    }

    /// Whether the Model route records \a source as one roots channel whose
    /// positions count from \a offset.
    bool
    records_roots(const std::string& source, int offset) {
        bool recorded = false;
        (void)run_route(source.c_str(), Gecode::ModelCompileLevel::Direct, {}, false, false,
                        [&](Gecode::ModelPassContext& context) {
                            const auto channels = Gecode::ModelSetChannel::records(context);
                            recorded = channels.size() == 1U &&
                                       (*channels.begin()).record.kind() == Gecode::ModelSetChannelKind::Roots &&
                                       (*channels.begin()).record.first_offset() == offset;
                        });
        return recorded;
    }

    class ModelRoots : public Base {
    public:
        ModelRoots() : Base("FlatZinc::Model::Roots") {}
        bool
        run() override {
            // Values above the image bound, an image bound of only 0 with
            // elements fixed to 0, a negative offset with a repeated variable and a
            // literal, a literal image, no elements, an empty image bound,
            // positions bounded beyond the elements, and the image being the
            // positions themselves, with zero and nonzero offsets
            const RootsFixture fixtures[] = {
                {{"v0", "v1", "v2"}, 3, 0, 4, 1, {1, 2, 3}, {1, 2}, RootsImage::Variable},
                {{"0", "v0"}, 1, 0, 0, 0, {0, 1}, {0}, RootsImage::Variable},
                {{"v0", "3", "v0"}, 1, 0, 3, -2, {-2, -1, 0}, {1, 3}, RootsImage::Variable},
                {{"v0", "v1"}, 2, 0, 3, 3, {3, 4}, {2}, RootsImage::Literal},
                {{}, 0, 0, 0, 1, {}, {0, 1}, RootsImage::Variable},
                {{"v0", "v1"}, 2, 0, 2, 1, {1, 2}, {}, RootsImage::Variable},
                {{"v0", "v1"}, 2, 1, 2, 1, {0, 1, 2, 3}, {1}, RootsImage::Variable},
                {{"v0", "v1", "v2"}, 3, 0, 2, 0, {0, 1, 2}, {}, RootsImage::Positions},
                {{"v0", "v1", "v2"}, 3, 0, 3, 1, {1, 2, 3}, {}, RootsImage::Positions},
            };
            for (const RootsFixture& f : fixtures) {
                const std::string source = roots_source(f);
                const auto expected = expected_roots(f);
                if (!records_roots(source, f.offset)) {
                    olog << "roots is not recorded as a roots channel: " << source << '\n';
                    return false;
                }
                for (unsigned int level = 0; level < 4; level++) {
                    const RunResult modeled =
                        run_route(source.c_str(), static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                    if (!modeled.errors.empty() || reported_roots(modeled.output) != expected ||
                        !completes_with(modeled.output, expected.size())) {
                        olog << "O" << level << ": roots differs from the MiniZinc definition: " << source << '\n';
                        return false;
                    }
                }
            }
            return true;
        }
    } model_roots;
#endif

    class ModelExplicitEndPredicates : public Base {
    public:
        ModelExplicitEndPredicates() : Base("FlatZinc::Model::ExplicitEndPredicates") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                // Scheduling with explicit ends, which are not tied to s+p
                {"array[1..2]of var 0..1:s::output_array([1..2]);array[1..2]of var 0..1:p::output_array([1..2]);"
                 "array[1..2]of var 0..2:e::output_array([1..2]);"
                 "constraint gecode_unary_flex(s,p,e);"
                 "solve::int_search([s[1],s[2],p[1],p[2],e[1],e[2]],input_order,indomain_min,complete)satisfy;",
                 "e = array1d(1..2, [0, 0]);\n"
                 "p = array1d(1..2, [0, 0]);\n"
                 "s = array1d(1..2, [0, 0]);\n"
                 "----------\n"
                 "% 36 solutions\n"
                 "e = array1d(1..2, [2, 1]);\n"
                 "p = array1d(1..2, [1, 0]);\n"
                 "s = array1d(1..2, [1, 1]);\n"
                 "----------\n"
                 "==========\n"},
                {"var 0..2:s::output_var;array[1..2]of var 1..2:p::output_array([1..2]);"
                 "array[1..2]of var 1..4:e::output_array([1..2]);"
                 "constraint int_plus(s,p[1],e[1]);constraint int_plus(s,p[2],e[2]);"
                 "constraint gecode_unary_flex([s,s],p,e);"
                 "solve::int_search([s,p[1],p[2],e[1],e[2]],input_order,indomain_min,complete)satisfy;",
                 "=====UNSATISFIABLE=====\n"},
                {"array[1..2]of var 0..1:s::output_array([1..2]);array[1..2]of var bool:o::output_array([1..2]);"
                 "constraint gecode_unary_flex_optional(s,[1,2],[1,3],o);"
                 "solve::seq_search([int_search(s,input_order,indomain_min,complete),"
                 "bool_search(o,input_order,indomain_min,complete)])satisfy;",
                 "o = array1d(1..2, [false, false]);\ns = array1d(1..2, [0, 0]);\n----------\n"
                 "% 11 solutions\n"
                 "o = array1d(1..2, [false, true]);\ns = array1d(1..2, [1, 1]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..1:s::output_array([1..2]);array[1..2]of var 0..2:p::output_array([1..2]);"
                 "array[1..2]of var 0..3:e::output_array([1..2]);var 1..2:c::output_var;"
                 "constraint int_plus(s[1],p[1],e[1]);constraint int_plus(s[2],p[2],e[2]);"
                 "constraint gecode_cumulative_flex(s,p,e,[1,2],c);"
                 "solve::int_search([s[1],s[2],p[1],p[2],c],input_order,indomain_min,complete)satisfy;",
                 "c = 2;\n"
                 "e = array1d(1..2, [0, 0]);\n"
                 "p = array1d(1..2, [0, 0]);\n"
                 "s = array1d(1..2, [0, 0]);\n"
                 "----------\n"
                 "% 22 solutions\n"
                 "c = 2;\n"
                 "e = array1d(1..2, [3, 1]);\n"
                 "p = array1d(1..2, [2, 0]);\n"
                 "s = array1d(1..2, [1, 1]);\n"
                 "----------\n"
                 "==========\n"},
                {"array[1..3]of var 0..1:s::output_array([1..3]);array[1..3]of var bool:o::output_array([1..3]);"
                 "array[1..2]of var 1..2:e::output_array([1..2]);var 1..2:c::output_var;"
                 "constraint int_plus(s[1],1,e[1]);constraint int_plus(s[2],1,e[2]);"
                 "constraint gecode_cumulative_flex_optional(s,[1,1,0],[e[1],e[2],s[3]],[1,1,3],c,o);"
                 "solve::seq_search([int_search([s[1],s[2],s[3],c],input_order,indomain_min,complete),"
                 "bool_search(o,input_order,indomain_min,complete)])satisfy;",
                 "c = 1;\n"
                 "e = array1d(1..2, [1, 1]);\n"
                 "o = array1d(1..3, [false, false, false]);\n"
                 "s = array1d(1..3, [0, 0, 0]);\n"
                 "----------\n"
                 "% 60 solutions\n"
                 "c = 2;\n"
                 "e = array1d(1..2, [2, 2]);\n"
                 "o = array1d(1..3, [true, true, false]);\n"
                 "s = array1d(1..3, [1, 1, 1]);\n"
                 "----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..1:s::output_array([1..2]);array[1..2]of var 1..2:p::output_array([1..2]);"
                 "array[1..2]of var 1..3:e::output_array([1..2]);array[1..2]of var 0..1:m::output_array([1..2]);"
                 "array[1..2]of var 1..2:r::output_array([1..2]);"
                 "constraint int_plus(s[1],p[1],e[1]);constraint int_plus(s[2],p[2],e[2]);"
                 "constraint gecode_cumulatives_flex(s,p,e,r,m,[2,1],true);"
                 "solve::int_search([s[1],s[2],p[1],p[2],m[1],m[2],r[1],r[2]],input_order,indomain_min,complete)"
                 "satisfy;",
                 "e = array1d(1..2, [1, 1]);\n"
                 "m = array1d(1..2, [0, 0]);\n"
                 "p = array1d(1..2, [1, 1]);\n"
                 "r = array1d(1..2, [1, 1]);\n"
                 "s = array1d(1..2, [0, 0]);\n"
                 "----------\n"
                 "% 96 solutions\n"
                 "e = array1d(1..2, [3, 3]);\n"
                 "m = array1d(1..2, [1, 0]);\n"
                 "p = array1d(1..2, [2, 2]);\n"
                 "r = array1d(1..2, [1, 2]);\n"
                 "s = array1d(1..2, [1, 1]);\n"
                 "----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..2:s::output_array([1..2]);array[1..2]of var 1..4:e::output_array([1..2]);"
                 "constraint int_plus(s[1],2,e[1]);constraint int_plus(s[2],2,e[2]);"
                 "constraint gecode_cumulatives_flex(s,[2,2],e,[1,1],[0,0],[1],true);"
                 "solve::int_search(s,input_order,indomain_min,complete)satisfy;",
                 "e = array1d(1..2, [2, 4]);\ns = array1d(1..2, [0, 2]);\n----------\n"
                 "e = array1d(1..2, [4, 2]);\ns = array1d(1..2, [2, 0]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..2:s::output_array([1..2]);array[1..2]of var 1..4:e::output_array([1..2]);"
                 "constraint int_plus(s[1],2,e[1]);constraint int_plus(s[2],2,e[2]);"
                 "constraint cumulatives(s,[2,2],e,[1,1],[0,0],[1],true);"
                 "solve::int_search(s,input_order,indomain_min,complete)satisfy;",
                 "e = array1d(1..2, [2, 4]);\ns = array1d(1..2, [0, 2]);\n----------\n"
                 "e = array1d(1..2, [4, 2]);\ns = array1d(1..2, [2, 0]);\n----------\n"
                 "==========\n"},
                // Earlier constraints repair the domains that the posters check
                {"var -1..1:d::output_var;constraint int_le(0,d);"
                 "constraint gecode_cumulatives_flex([0],[d],[1],[1],[0],[1],true);"
                 "solve::int_search([d],input_order,indomain_min,complete)satisfy;",
                 "d = 0;\n----------\nd = 1;\n----------\n==========\n"},
                {"var 0..2147483646:s::output_var;var 0..2:e::output_var;constraint int_le(s,0);"
                 "constraint gecode_cumulatives_flex([s],[1],[e],[1],[0],[1],true);"
                 "solve::int_search([s,e],input_order,indomain_min,complete)satisfy;",
                 "e = 0;\ns = 0;\n----------\n"
                 "% 3 solutions\n"
                 "e = 2;\ns = 0;\n----------\n"
                 "==========\n"},
                {"var 0..2147483646:s::output_var;var 0..2:e::output_var;constraint int_le(s,0);"
                 "constraint gecode_cumulative_flex([s],[2],[e],[1],1);"
                 "solve::int_search([s,e],input_order,indomain_min,complete)satisfy;",
                 "e = 0;\ns = 0;\n----------\n"
                 "% 3 solutions\n"
                 "e = 2;\ns = 0;\n----------\n"
                 "==========\n"},
                {"var 0..2147483646:s::output_var;var 0..2:e::output_var;var bool:o::output_var;"
                 "constraint int_le(s,0);constraint gecode_cumulative_flex_optional([s],[2],[e],[1],1,[o]);"
                 "solve::seq_search([int_search([s,e],input_order,indomain_min,complete),"
                 "bool_search([o],input_order,indomain_min,complete)])satisfy;",
                 "e = 0;\no = false;\ns = 0;\n----------\n"
                 "% 6 solutions\n"
                 "e = 2;\no = true;\ns = 0;\n----------\n"
                 "==========\n"},
                // Explicit ends are the task ends, so start plus duration may
                // exceed the integer limit while the end relation is pending
                {"array[1..2]of var 2147483645..2147483646:s::output_array([1..2]);"
                 "array[1..2]of var 0..2:p::output_array([1..2]);"
                 "array[1..2]of var 2147483645..2147483646:e::output_array([1..2]);"
                 "constraint gecode_cumulatives_flex(s,p,e,[1,1],[0,0],[2],true);"
                 "constraint int_plus(s[1],p[1],e[1]);constraint int_plus(s[2],p[2],e[2]);"
                 "solve::int_search([s[1],s[2],p[1],p[2]],input_order,indomain_min,complete)satisfy;",
                 "e = array1d(1..2, [2147483645, 2147483645]);\n"
                 "p = array1d(1..2, [0, 0]);\n"
                 "s = array1d(1..2, [2147483645, 2147483645]);\n"
                 "----------\n"
                 "% 9 solutions\n"
                 "e = array1d(1..2, [2147483646, 2147483646]);\n"
                 "p = array1d(1..2, [0, 0]);\n"
                 "s = array1d(1..2, [2147483646, 2147483646]);\n"
                 "----------\n"
                 "==========\n"},
                // FlatZinc posts constraints by arity, so the alias comes first
                {"var -1..1:d::output_var;var 0..1:z::output_var;"
                 "constraint gecode_cumulatives_flex([0],[d],[1],[1],[0],[1],true);constraint int_eq(d,z);"
                 "solve::int_search([d,z],input_order,indomain_min,complete)satisfy;",
                 "d = 0;\nz = 0;\n----------\nd = 1;\nz = 1;\n----------\n==========\n"},
                // Rectangles
                {"array[1..2]of var 0..1:x::output_array([1..2]);array[1..2]of var 0..1:y::output_array([1..2]);"
                 "constraint gecode_nooverlap_fzn(x,[2,1],y,[1,1]);"
                 "solve::int_search([x[1],x[2],y[1],y[2]],input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [0, 0]);\ny = array1d(1..2, [0, 1]);\n----------\n"
                 "% 10 solutions\n"
                 "x = array1d(1..2, [1, 1]);\ny = array1d(1..2, [1, 0]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..1:x::output_array([1..2]);array[1..2]of var 0..1:y::output_array([1..2]);"
                 "constraint gecode_nooverlap_fzn(x,[0,1],y,[1,1],false);"
                 "solve::int_search([x[1],x[2],y[1],y[2]],input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [0, 0]);\ny = array1d(1..2, [0, 0]);\n----------\n"
                 "% 16 solutions\n"
                 "x = array1d(1..2, [1, 1]);\ny = array1d(1..2, [1, 1]);\n----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..1:x::output_array([1..2]);array[1..2]of var 0..1:y::output_array([1..2]);"
                 "array[1..2]of var 0..1:w::output_array([1..2]);"
                 "constraint gecode_nooverlap_fzn(x,w,y,[1,1]);"
                 "solve::int_search([x[1],x[2],y[1],y[2],w[1],w[2]],input_order,indomain_min,complete)satisfy;",
                 "w = array1d(1..2, [0, 0]);\n"
                 "x = array1d(1..2, [0, 0]);\n"
                 "y = array1d(1..2, [0, 0]);\n"
                 "----------\n"
                 "% 60 solutions\n"
                 "w = array1d(1..2, [1, 0]);\n"
                 "x = array1d(1..2, [1, 1]);\n"
                 "y = array1d(1..2, [1, 1]);\n"
                 "----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..1:x::output_array([1..2]);array[1..2]of var 0..1:y::output_array([1..2]);"
                 "array[1..2]of var bool:o::output_array([1..2]);"
                 "constraint gecode_nooverlap_optional(x,[2,1],y,[1,2],o);"
                 "solve::seq_search([int_search([x[1],x[2],y[1],y[2]],input_order,indomain_min,complete),"
                 "bool_search(o,input_order,indomain_min,complete)])satisfy;",
                 "o = array1d(1..2, [false, false]);\n"
                 "x = array1d(1..2, [0, 0]);\n"
                 "y = array1d(1..2, [0, 0]);\n"
                 "----------\n"
                 "% 55 solutions\n"
                 "o = array1d(1..2, [true, false]);\n"
                 "x = array1d(1..2, [1, 1]);\n"
                 "y = array1d(1..2, [1, 1]);\n"
                 "----------\n"
                 "==========\n"},
                {"array[1..2]of var 0..1:x::output_array([1..2]);array[1..2]of var 0..1:y::output_array([1..2]);"
                 "array[1..2]of var 0..1:w::output_array([1..2]);array[1..2]of var 0..2:xe::output_array([1..2]);"
                 "array[1..2]of var 1..2:ye::output_array([1..2]);array[1..2]of var bool:o::output_array([1..2]);"
                 "constraint int_plus(y[1],1,ye[1]);constraint int_plus(y[2],1,ye[2]);"
                 "constraint gecode_nooverlap_flex_optional(x,w,xe,y,[1,1],ye,o);"
                 "solve::seq_search([int_search([x[1],x[2],y[1],y[2],w[1],w[2],xe[1],xe[2]],"
                 "input_order,indomain_min,complete),"
                 "bool_search(o,input_order,indomain_min,complete)])satisfy;",
                 "o = array1d(1..2, [false, false]);\n"
                 "w = array1d(1..2, [0, 0]);\n"
                 "x = array1d(1..2, [0, 0]);\n"
                 "xe = array1d(1..2, [0, 0]);\n"
                 "y = array1d(1..2, [0, 0]);\n"
                 "ye = array1d(1..2, [1, 1]);\n"
                 "----------\n"
                 "% 2232 solutions\n"
                 "o = array1d(1..2, [true, false]);\n"
                 "w = array1d(1..2, [1, 1]);\n"
                 "x = array1d(1..2, [1, 1]);\n"
                 "xe = array1d(1..2, [2, 2]);\n"
                 "y = array1d(1..2, [1, 1]);\n"
                 "ye = array1d(1..2, [2, 2]);\n"
                 "----------\n"
                 "==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            const char* failures[][2] = {
                {"var -1..0:m;constraint gecode_cumulatives_flex([0],[1],[1],[1],[m],[1],true);solve satisfy;",
                 "machine domain outside capacity indices"},
                {"var -1..1:d;constraint gecode_cumulatives_flex([0],[d],[1],[1],[0],[1],true);solve satisfy;",
                 "instantiation: Number out of limits"},
                {"constraint gecode_cumulatives_flex([0],[1],[1],[1],[0],[],true);solve satisfy;", "cumulatives"},
                {"constraint gecode_cumulative_flex([0],[1],[1,2],[1],1);solve satisfy;",
                 "Sizes of argument arrays mismatch"},
            };
            for (const auto& failure : failures)
                if (!model_route_fails_at_all_levels(failure[0], failure[1])) {
                    olog << "explicit-end failure mismatch: " << failure[0] << '\n';
                    return false;
                }
            return true;
        }
    } model_explicit_end_predicates;

#ifdef GECODE_HAS_FLOAT_VARS
    class ModelFloatAlgebraic : public Base {
    public:
        ModelFloatAlgebraic() : Base("FlatZinc::Model::FloatAlgebraic") {}
        bool
        run() override {
            const char* rejection = "literal base or non-negative integer literal exponent expected in float_pow";
            const char* literals = "constraint float_sqrt(9.0,3.0);"
                                   "constraint float_pow(2.0,3.0,8.0);"
                                   "constraint fzn_float_pow(1.0,2147483647.0,1.0);"
                                   "solve satisfy;";
            if (!matches_expected_at_all_levels(literals, "----------\n", {}))
                return false;
            const ExpectedRun witnesses[] = {
                {"var 0.0..9.0:x::output_var;constraint float_sqrt(x,2.0);solve satisfy;", "x = 4.0;\n----------\n"},
#ifdef GECODE_HAS_MPFR
                {"var 0.0..3.0:x::output_var;constraint float_pow(x,3.0,8.0);solve satisfy;", "x = 2.0;\n----------\n"},
#endif
            };
            for (const ExpectedRun& witness : witnesses)
                if (!matches_expected_at_all_levels(witness.source, witness.expected, {}))
                    return false;
#ifdef GECODE_HAS_MPFR
            const char* mpfr_literals = "constraint float_exp(0.0,1.0);constraint float_ln(1.0,0.0);"
                                        "constraint float_log10(1.0,0.0);constraint float_log2(1.0,0.0);"
                                        "constraint float_pow(4.0,0.5,2.0);"
                                        "constraint float_asin(0.0,0.0);constraint float_sin(0.0,0.0);"
                                        "constraint float_acos(1.0,0.0);constraint float_cos(0.0,1.0);"
                                        "constraint float_atan(0.0,0.0);constraint float_tan(0.0,0.0);"
                                        "solve satisfy;";
            if (!matches_expected_at_all_levels(mpfr_literals, "----------\n", {}) ||
                !matches_expected_at_all_levels(
                    "var 0.4..0.6:e::output_var;constraint float_pow(4.0,e,2.0);solve satisfy;",
                    "e = 0.4999999999999999;\n----------\n", {}))
                return false;
#else
            const char* rejected_literals[] = {"constraint float_pow(4.0,0.5,2.0);solve satisfy;",
                                               "constraint float_pow(2.0,-1.0,0.5);solve satisfy;",
                                               "constraint float_pow(1.0,2147483648.0,1.0);solve satisfy;"};
            for (const char* source : rejected_literals)
                if (!model_route_fails(source, rejection))
                    return false;
#endif
            return model_route_fails("var 1.0..2.0:x;var 0.0..3.0:e;constraint float_pow(x,e,4.0);solve satisfy;",
                                     rejection);
        }
    } model_float_algebraic;

    class ModelFloatSurface : public Base {
    public:
        ModelFloatSurface() : Base("FlatZinc::Model::FloatSurface") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"var 0.0..2.0:x::output_var;var 0.0..2.0:y;var bool:b;"
                 "constraint float_eq_reif(x,y,b)::defines_var(b);"
                 "constraint float_le(x,1.0);solve satisfy;",
                 "x = 0.0;\n----------\n"},
                {"array[1..2] of float:c=[1.0,-1.0];"
                 "array[1..2] of var 0.0..2.0:x;var bool:b::output_var;"
                 "constraint float_lin_lt_reif(c,x,1.0,b)::defines_var(b);solve satisfy;",
                 "b = false;\n----------\n"},
                {"var 0..2:i;var 0.0..2.0:x::output_var;var 0.0..4.0:y::output_var;"
                 "constraint int2float(i,x)::defines_var(x);"
                 "constraint float_times(x,2.0,y)::defines_var(y);solve satisfy;",
                 "x = 0.0;\ny = 0.0;\n----------\n"},
                {"var -2.0..2.0:x;var 0.0..2.0:y::output_var;"
                 "constraint float_abs(x,y)::defines_var(y);solve satisfy;",
                 "y = 0.0;\n----------\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected, {"-n", "1"}))
                    return false;
            return true;
        }
    } model_float_surface;

    class FloatPiecewiseMalformed : public Base {
    public:
        FloatPiecewiseMalformed() : Base("FlatZinc::Float::PiecewiseMalformed") {}
        bool
        run() override {
            try {
                (void)run_route("var float:x;var float:y;constraint "
                                "gecode_piecewise_linear_non_continuous(x,y,[0.0,1.0],[1.0],"
                                "[0.0,1.0],[1.0,2.0]);solve satisfy;",
                                Gecode::ModelCompileLevel::Direct);
            } catch (const Gecode::Float::ArgumentSizeMismatch&) {
                return true;
            } catch (const Gecode::FlatZinc::Error& error) {
                return error.to_string().contains("Sizes of argument arrays mismatch");
            }
            return false;
        }
    } float_piecewise_malformed;
#endif

    /// The value of relation operand \a operand when x and y take \a x and \a y
    long long
    relation_operand(const std::string& operand, int x, int y) {
        if (operand == "x")
            return x;
        if (operand == "y")
            return y;
        return std::stoll(operand);
    }

    /// Whether \a l and \a r satisfy the relation that ends the name of
    /// \a predicate, such as int_le or int_lin_le
    bool
    relation_holds(const std::string& predicate, long long l, long long r) {
        if (predicate.ends_with("eq"))
            return l == r;
        if (predicate.ends_with("ne"))
            return l != r;
        if (predicate.ends_with("ge"))
            return l >= r;
        if (predicate.ends_with("gt"))
            return l > r;
        if (predicate.ends_with("le"))
            return l <= r;
        return l < r;
    }

    /// The summary of linear_source(\a predicate) by the definition of the
    /// predicate, in search order. Its row sums to 2x - 2y.
    std::string
    expected_linear(const std::string& predicate) {
        SolutionLog log;
        for (int x = 0; x <= 2; x++)
            for (int y = 0; y <= 2; y++)
                for (int z = 0; z <= 2; z++)
                    if (relation_holds(predicate, 2 * x - 2 * y, 0))
                        log.solutions.push_back("alias = " + std::to_string(x) + ";\nx = " + std::to_string(x) +
                                                ";\ny = " + std::to_string(y) + ";\nz = " + std::to_string(z) + ";\n");
        log.status = log.solutions.empty() ? "=====UNSATISFIABLE=====\n" : "==========\n";
        return summary_text(log);
    }

    /// The summary of relation_source(\a predicate, \a left, \a right) by
    /// the definition of the predicate, in search order
    std::string
    expected_relation(const std::string& predicate, const std::string& left, const std::string& right) {
        SolutionLog log;
        for (int x = 0; x <= 2; x++)
            for (int y = 0; y <= 2; y++) {
                const long long l = relation_operand(left, x, y);
                const long long r = relation_operand(right, x, y);
                if (relation_holds(predicate, l, r))
                    log.solutions.push_back("x = " + std::to_string(x) + ";\ny = " + std::to_string(y) + ";\n");
            }
        log.status = log.solutions.empty() ? "=====UNSATISFIABLE=====\n" : "==========\n";
        return summary_text(log);
    }

    class ModelRelations : public Base {
        /// Whether relation_source(\a predicate, \a left, \a right,
        /// \a annotation) finds the solutions that the definition of the
        /// predicate allows
        static bool
        agrees(const char* predicate, const std::string& left, const std::string& right,
               const char* annotation = nullptr) {
            return matches_expected_at_all_levels(relation_source(predicate, left.c_str(), right.c_str(), annotation),
                                                  expected_relation(predicate, left, right));
        }

    public:
        ModelRelations() : Base("FlatZinc::Model::IntScalarRelations", TestTags::check()) {}
        bool
        run() override {
            const char* predicates[] = {"int_eq", "int_ne", "int_ge", "int_gt", "int_le", "int_lt"};
            const char* operands[][2] = {{"x", "y"}, {"x", "1"}, {"1", "y"}, {"1", "1"}};
            for (const char* predicate : predicates) {
                for (const auto& operand : operands)
                    if (!agrees(predicate, operand[0], operand[1]))
                        return false;
            }

            const std::string minimum = std::to_string(Gecode::Int::Limits::min);
            const std::string maximum = std::to_string(Gecode::Int::Limits::max);
            const std::string* true_left[] = {&minimum, &minimum, &maximum, &maximum, &minimum, &minimum};
            const std::string* true_right[] = {&minimum, &maximum, &minimum, &minimum, &maximum, &maximum};
            const std::string* false_left[] = {&minimum, &minimum, &minimum, &minimum, &maximum, &maximum};
            const std::string* false_right[] = {&maximum, &minimum, &maximum, &maximum, &minimum, &minimum};
            for (unsigned int i = 0; i < 6; i++) {
                if (!agrees(predicates[i], *true_left[i], *true_right[i]) ||
                    !agrees(predicates[i], *false_left[i], *false_right[i]))
                    return false;
            }

            for (const char* annotation : {"val", "domain", "bounds"})
                if (!agrees("int_ne", "x", "y", annotation))
                    return false;

            return matches_expected_at_all_levels(
                       "var 0..1: x :: output_var; var bool: b :: output_var; "
                       "constraint int_eq_reif(x,0,b); "
                       "solve :: seq_search([int_search([x],input_order,indomain_min,complete),"
                       "bool_search([b],input_order,indomain_min,complete)]) satisfy;",
                       "b = true;\nx = 0;\n----------\nb = false;\nx = 1;\n----------\n==========\n") &&
                   matches_expected_at_all_levels(
                       "var 0..2: x :: output_var; "
                       "constraint int_lt_imp(x,1,false); "
                       "solve :: int_search([x],input_order,indomain_min,complete) satisfy;",
                       "x = 0;\n----------\n% 3 solutions\nx = 2;\n----------\n==========\n") &&
                   matches_expected_at_all_levels(
                       "var 0..1: x :: output_var; constraint int_eq(x,0) :: defines_var(x); "
                       "solve :: int_search([x],input_order,indomain_min,complete) satisfy;",
                       "x = 0;\n----------\n==========\n");
        }
    } model_relations;

    class ModelDefinesVar : public Base {
    public:
        ModelDefinesVar() : Base("FlatZinc::Model::DefinesVar") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"var 0..1:x::output_var;var bool:r::var_is_introduced;"
                 "var bool:o::output_var;"
                 "constraint int_ne_reif(x,0,r)::defines_var(r);"
                 "constraint bool_eq(r,o);solve satisfy;",
                 "o = false;\nx = 0;\n----------\no = true;\nx = 1;\n----------\n==========\n"},
                {"var bool:x::output_var;var bool:r::var_is_introduced;"
                 "var bool:o::output_var;"
                 "constraint bool_ne_reif(x,false,r)::defines_var(r);"
                 "constraint bool_eq(r,o);solve satisfy;",
                 "o = false;\nx = false;\n----------\n"
                 "o = true;\nx = true;\n----------\n"
                 "==========\n"},
                {"var bool:a::output_var;var bool:b::output_var;"
                 "var bool:r::var_is_introduced;"
                 "var bool:o::output_var;constraint bool_and(a,b,r)::defines_var(r);"
                 "constraint bool_eq(r,o);solve satisfy;",
                 "a = false;\nb = false;\no = false;\n----------\n"
                 "% 4 solutions\n"
                 "a = true;\nb = true;\no = true;\n----------\n"
                 "==========\n"},
                {"var -2..2:x::output_var;var 0..2:r::var_is_introduced;"
                 "var 0..2:o::output_var;"
                 "constraint int_abs(x,r)::defines_var(r);constraint int_eq(r,o);"
                 "solve satisfy;",
                 "o = 0;\nx = 0;\n----------\n"
                 "% 5 solutions\n"
                 "o = 2;\nx = 2;\n----------\n"
                 "==========\n"},
                {"var 0..2:x::output_var;var 0..2:r::var_is_introduced;"
                 "var 0..2:o::output_var;constraint int_min(x,1,r)::defines_var(r);"
                 "constraint int_eq(r,o);solve satisfy;",
                 "o = 0;\nx = 0;\n----------\n"
                 "% 3 solutions\n"
                 "o = 1;\nx = 2;\n----------\n"
                 "==========\n"},
                {"var 1..2:x::output_var;var 4..5:r::var_is_introduced;"
                 "var 4..5:o::output_var;"
                 "constraint array_int_element(x,[4,5],r)::defines_var(r);"
                 "constraint int_eq(r,o);solve satisfy;",
                 "o = 4;\nx = 1;\n----------\no = 5;\nx = 2;\n----------\n==========\n"},
                {"var 0..1:x::output_var;var bool:r::var_is_introduced;"
                 "var bool:o::output_var;"
                 "constraint int_lin_ne_reif([1],[x],0,r)::defines_var(r);"
                 "constraint bool_eq(r,o);solve satisfy;",
                 "o = false;\nx = 0;\n----------\no = true;\nx = 1;\n----------\n==========\n"},
                {"var bool:r::var_is_introduced;"
                 "constraint int_ne_reif(0,0,r)::defines_var(r);"
                 "constraint bool_eq(r,true);solve satisfy;",
                 "=====UNSATISFIABLE=====\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return parse_fails_at("var 0..1:x;var bool:r;constraint int_ne_reif(x,0,r)"
                                  "::defines_var([r]);solve satisfy;",
                                  "defines_var requires one scalar variable") &&
                   parse_fails_at("var 0..1:x;var bool:r;var bool:q;"
                                  "constraint int_ne_reif(x,0,r)::defines_var(q);solve satisfy;",
                                  "defines_var target does not match") &&
                   parse_fails_at("var 0..1:x;var bool:r;constraint int_ne_reif(x,0,r)"
                                  "::defines_var(r)::defines_var(r);solve satisfy;",
                                  "multiple defines_var annotations");
        }
    } model_defines_var;

    class ModelIgnoredAnnotations : public Base {
    public:
        ModelIgnoredAnnotations() : Base("FlatZinc::Model::IgnoredAnnotations") {}
        bool
        run() override {
            // A user annotation and defines_var on calls whose postings do not
            // interpret it are ignored.
            const std::string source = "array [1..3] of var 1..3: q :: output_array([1..3]);"
                                       "var 1..3: a :: output_var;"
                                       "var bool: b :: output_var;"
                                       "var bool: c :: output_var;"
#ifdef GECODE_HAS_SET_VARS
                                       "var set of 1..2: s :: output_var;"
                                       "var set of 1..2: t :: output_var;"
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                                       "var 0.0..1.0: f :: output_var;"
                                       "var 0.0..1.0: g :: output_var;"
#endif
                                       "constraint all_different_int(q) :: defines_var(a) :: my_ann;"
                                       "constraint int_eq(a,q[2]) :: defines_var(a);"
                                       "constraint int_lin_le([1,-1],[q[1],q[3]],-1) :: my_ann;"
                                       "constraint bool_eq(b,c) :: defines_var(c) :: my_ann(1,\"x\");"
#ifdef GECODE_HAS_SET_VARS
                                       "constraint set_eq(s,t) :: defines_var(t);"
                                       "constraint set_subset(s,{1}) :: my_ann;"
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                                       "constraint float_eq(f,g) :: defines_var(g) :: my_ann;"
                                       "constraint float_le(f,0.0) :: domain;"
#endif
                                       "solve satisfy;";
            // FlatZinc requires set and float variables, so the expectation
            // covers both
            return matches_expected_at_all_levels(source, "a = 3;\n"
                                                          "b = false;\n"
                                                          "c = false;\n"
                                                          "f = 0.0;\n"
                                                          "g = 0.0;\n"
                                                          "q = array1d(1..3, [1, 3, 2]);\n"
                                                          "s = 1..1;\n"
                                                          "t = 1..1;\n"
                                                          "----------\n"
                                                          "% 12 solutions\n"
                                                          "a = 2;\n"
                                                          "b = true;\n"
                                                          "c = true;\n"
                                                          "f = 0.0;\n"
                                                          "g = 0.0;\n"
                                                          "q = array1d(1..3, [1, 2, 3]);\n"
                                                          "s = {};\n"
                                                          "t = {};\n"
                                                          "----------\n"
                                                          "==========\n");
        }
    } model_ignored_annotations;

    class ModelBool2Int : public Base {
    public:
        ModelBool2Int() : Base("FlatZinc::Model::Bool2Int") {}
        bool
        run() override {
            const char* two_solutions = "var bool: b :: output_var; var 0..1: x :: output_var; "
                                        "constraint bool2int(b,x); constraint int_le(x,1); "
                                        "solve :: seq_search([int_search([x],input_order,indomain_min,complete),"
                                        "bool_search([b],input_order,indomain_min,complete)]) satisfy;";
            // Dependency-closed projection of the first rank block in
            // 2020 soccer-computational xIGData_22_12_22_5.  Names, domains,
            // coefficients, and constraints are retained from that artifact.
            const int score_min[22] = {12, 12, 12, 12, 18, 12, 12, 12, 26, 22, 12,
                                       22, 12, 23, 16, 21, 18, 22, 12, 28, 12, 25};
            std::ostringstream soccer_source;
            for (unsigned int i = 0; i < 22; i++)
                soccer_source << "var " << score_min[i] << ".." << score_min[i] + 90 << ":X_INTRODUCED_" << 661 + i
                              << "_;";
            soccer_source << "var 3..22:X_INTRODUCED_727_::output_var;";
            for (unsigned int i = 0; i < 21; i++) {
                const unsigned int boolean = 1175 + 2 * i, integer = boolean + 1;
                soccer_source << "var bool:X_INTRODUCED_" << boolean << "_::is_defined_var;var 0..1:X_INTRODUCED_"
                              << integer << "_::is_defined_var;";
            }
            for (unsigned int i = 0; i < 21; i++) {
                const unsigned int boolean = 2729 + 2 * i, integer = boolean + 1;
                soccer_source << "var bool:X_INTRODUCED_" << boolean << "_::is_defined_var;var 0..1:X_INTRODUCED_"
                              << integer << "_::is_defined_var;";
            }
            for (unsigned int i = 0; i < 21; i++) {
                const unsigned int boolean = 1175 + 2 * i, integer = boolean + 1;
                soccer_source << "constraint int_lin_le_reif([-1,1],"
                              << "[X_INTRODUCED_" << 662 + i << "_,X_INTRODUCED_661_],0,"
                              << "X_INTRODUCED_" << boolean << "_)::defines_var("
                              << "X_INTRODUCED_" << boolean << "_);constraint bool2int("
                              << "X_INTRODUCED_" << boolean << "_,X_INTRODUCED_" << integer
                              << "_)::defines_var(X_INTRODUCED_" << integer << "_);";
            }
            for (unsigned int i = 0; i < 21; i++) {
                const unsigned int boolean = 2729 + 2 * i, integer = boolean + 1;
                soccer_source << "constraint int_lin_le_reif([-1,1],"
                              << "[X_INTRODUCED_" << 662 + i << "_,X_INTRODUCED_661_],-1,"
                              << "X_INTRODUCED_" << boolean << "_)::defines_var("
                              << "X_INTRODUCED_" << boolean << "_);constraint bool2int("
                              << "X_INTRODUCED_" << boolean << "_,X_INTRODUCED_" << integer
                              << "_)::defines_var(X_INTRODUCED_" << integer << "_);";
            }
            soccer_source << "constraint int_lin_le([1,1,1,1,1,1,1,1,1,1,"
                             "1,1,1,1,1,1,1,1,1,1,1],[";
            for (unsigned int i = 0; i < 21; i++) {
                if (i)
                    soccer_source << ',';
                soccer_source << "X_INTRODUCED_" << 2730 + 2 * i << '_';
            }
            soccer_source << "],2);";
            soccer_source << "constraint int_lin_eq([1";
            for (unsigned int i = 0; i < 21; i++)
                soccer_source << ",-1";
            soccer_source << "],[X_INTRODUCED_727_";
            for (unsigned int i = 0; i < 21; i++)
                soccer_source << ",X_INTRODUCED_" << 1176 + 2 * i << "_";
            soccer_source << "],1)::defines_var(X_INTRODUCED_727_);solve::"
                             "seq_search([int_search([X_INTRODUCED_727_],first_fail,"
                             "indomain_split,complete),int_search([";
            for (unsigned int i = 0; i < 22; i++) {
                if (i)
                    soccer_source << ',';
                soccer_source << "X_INTRODUCED_" << 661 + i << '_';
            }
            soccer_source << "],first_fail,indomain_split,complete)]) satisfy;";
            const std::string soccer = soccer_source.str();
            const RunResult soccer_model = run_route(soccer.c_str(), Gecode::ModelCompileLevel::Direct);
            if (solution_summary(soccer_model.output) != "X_INTRODUCED_727_ = 3;\n----------\n")
                return false;
            if (!matches_expected_at_all_levels(
                    two_solutions, "b = false;\nx = 0;\n----------\nb = true;\nx = 1;\n----------\n==========\n") ||
                !matches_expected_at_all_levels(
                    "var bool: a :: output_var; var bool: b :: output_var; "
                    "var 0..1: x; var 0..1: y; constraint bool2int(a,x); "
                    "constraint bool2int(b,y); constraint int_lin_eq([1,1],[x,y],1); "
                    "solve :: bool_search([a,b],input_order,indomain_min,complete) satisfy;",
                    "a = false;\nb = true;\n----------\na = true;\nb = false;\n----------\n==========\n") ||
                !matches_expected_at_all_levels("var bool: b :: output_var; var 0..1: x; "
                                                "var 0..1: y :: output_var; constraint bool2int(b,x); "
                                                "constraint int_lin_le([1,1],[x,y],1); solve satisfy;",
                                                "b = false;\ny = 0;\n----------\n"
                                                "% 3 solutions\n"
                                                "b = false;\ny = 1;\n----------\n"
                                                "==========\n") ||
                !matches_expected_at_all_levels(
                    "var bool: b :: output_var; var 0..1: x; var bool: r :: output_var; "
                    "constraint bool2int(b,x); constraint int_lin_eq_reif([1],[x],1,r); "
                    "solve satisfy;",
                    "b = false;\nr = false;\n----------\nb = true;\nr = true;\n----------\n==========\n") ||
                !matches_expected_at_all_levels("var 0..2: x :: output_var; constraint bool2int(true,x); "
                                                "solve :: int_search([x],input_order,indomain_min,complete) satisfy;",
                                                "x = 1;\n----------\n==========\n") ||
                !matches_expected_at_all_levels("var bool: b :: output_var; constraint bool2int(b,0); "
                                                "solve :: bool_search([b],input_order,indomain_min,complete) satisfy;",
                                                "b = false;\n----------\n==========\n") ||
                !matches_expected_at_all_levels("constraint bool2int(true,1); solve satisfy;",
                                                "----------\n==========\n") ||
                !matches_expected_at_all_levels("constraint bool2int(true,0); solve satisfy;", unsatisfiable) ||
                !matches_expected_at_all_levels(std::string("constraint bool2int(false,") +
                                                    std::to_string(Gecode::Int::Limits::min) + "); solve satisfy;",
                                                unsatisfiable))
                return false;
            try {
                (void)run_route(two_solutions, Gecode::ModelCompileLevel::Direct,
                                {"--model-disable-passes", "bool2int-to-channel"});
                return false;
            } catch (const Gecode::FlatZinc::Error& error) {
                return error.to_string().contains("retained bool2int operation requires pass "
                                                  "'bool2int-to-channel'");
            }
        }
    } model_bool2int;

    class ModelLinearRelations : public Base {
    public:
        ModelLinearRelations() : Base("FlatZinc::Model::IntLinearRelations") {}
        bool
        run() override {
            const char* predicates[] = {"int_lin_eq", "int_lin_ne", "int_lin_le",
                                        "int_lin_lt", "int_lin_ge", "int_lin_gt"};
            for (const char* predicate : predicates)
                if (!matches_expected_at_all_levels(linear_source(predicate), expected_linear(predicate)))
                    return false;
            for (const char* annotation : {"val", "domain", "bounds"})
                if (!matches_expected_at_all_levels(linear_source("int_lin_ne", annotation),
                                                    expected_linear("int_lin_ne")))
                    return false;
            if (!matches_expected_at_all_levels("var 0..2:x::output_var; var int:a::output_var=x; "
                                                "var 0..2:y::output_var; var bool:b::output_var; "
                                                "constraint int_lin_eq_reif([1,2,-1,0],[x,a,1,y],2,b)"
                                                "::domain; solve::seq_search([int_search([x,y],input_order,"
                                                "indomain_min,complete),bool_search([b],input_order,"
                                                "indomain_min,complete)]) satisfy;",
                                                "a = 0;\nb = false;\nx = 0;\ny = 0;\n----------\n"
                                                "% 9 solutions\n"
                                                "a = 2;\nb = false;\nx = 2;\ny = 2;\n----------\n"
                                                "==========\n") ||
                !matches_expected_at_all_levels("var 0..2:x::output_var; var int:a=x; "
                                                "var 0..2:y::output_var; var bool:b::output_var; "
                                                "constraint int_lin_lt_imp([2,-1,1,0],[x,a,-1,y],1,b)"
                                                "::bounds; solve::seq_search([int_search([x,y],input_order,"
                                                "indomain_min,complete),bool_search([b],input_order,"
                                                "indomain_min,complete)]) satisfy;",
                                                "b = false;\nx = 0;\ny = 0;\n----------\n"
                                                "% 15 solutions\n"
                                                "b = false;\nx = 2;\ny = 2;\n----------\n"
                                                "==========\n"))
                return false;
            if (!matches_expected_at_all_levels("var 0..1:x::output_var;var 0..1:y::output_var;"
                                                "constraint int_lin_eq([1,-1],[x,y],0)::defines_var(x);"
                                                "solve::int_search([x,y],input_order,indomain_min,complete)"
                                                " satisfy;",
                                                "x = 0;\ny = 0;\n----------\nx = 1;\ny = 1;\n----------\n==========\n"))
                return false;
            return parse_fails_at("var 0..1: x; constraint int_lin_eq([1,1],[x],0); "
                                  "solve :: int_search([x],input_order,indomain_min,complete) satisfy;",
                                  "Sizes of argument arrays mismatch") &&
                   parse_fails_at("var 0..1: x; var bool: b; "
                                  "constraint int_lin_eq([1],[b],0); "
                                  "solve :: int_search([x],input_order,indomain_min,complete) satisfy;",
                                  "pure integer variable array expected") &&
                   parse_fails_at("var 0..1:x;var 0..1:y;constraint int_lin_eq([1],[x],0)"
                                  "::defines_var(y);solve satisfy;",
                                  "zero net coefficient") &&
                   parse_fails_at("var 0..1:x;constraint int_lin_eq([1,-1],[x,x],0)"
                                  "::defines_var(x);solve satisfy;",
                                  "zero net coefficient") &&
                   parse_fails_at("var 0..1:x;constraint int_lin_eq([1],[x],0)"
                                  "::defines_var([x]);solve satisfy;",
                                  "requires an integer result") &&
                   matches_expected_at_all_levels("var 0..1:x::output_var;constraint int_lin_ne([1],[x],0)"
                                                  "::defines_var(x);solve satisfy;",
                                                  "x = 1;\n----------\n==========\n");
        }
    } model_linear_relations;

    class ModelElements : public Base {
    public:
        ModelElements() : Base("FlatZinc::Model::Elements") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"var 1..3:s::output_var; var 1..3:r::output_var; "
                 "constraint array_int_element(s,[1,2,3],r); "
                 "solve::int_search([s,r],input_order,indomain_min,complete)satisfy;",
                 "r = 1;\ns = 1;\n----------\n"
                 "% 3 solutions\n"
                 "r = 3;\ns = 3;\n----------\n"
                 "==========\n"},
                {"var 1..3:s::output_var; var 1..3:r::output_var; "
                 "var 1..3:a; var 1..3:b; var 1..3:c; "
                 "constraint array_var_int_element(s,[a,b,c],r); "
                 "solve::int_search([s,r,a,b,c],input_order,indomain_min,complete)satisfy;",
                 "r = 1;\ns = 1;\n----------\n"
                 "% 81 solutions\n"
                 "r = 3;\ns = 3;\n----------\n"
                 "==========\n"},
                {"var 4..6:s::output_var; var 1..3:r::output_var; "
                 "constraint gecode_int_element(s,4,[1,2,3],r); "
                 "solve::int_search([s,r],input_order,indomain_min,complete)satisfy;",
                 "r = 1;\ns = 4;\n----------\n"
                 "% 3 solutions\n"
                 "r = 3;\ns = 6;\n----------\n"
                 "==========\n"},
                {"var 4..6:s::output_var; var 1..3:r::output_var; "
                 "var 1..3:a; var 1..3:b; var 1..3:c; "
                 "constraint gecode_var_int_element(s,4,[a,b,c],r); "
                 "solve::int_search([s,r,a,b,c],input_order,indomain_min,complete)satisfy;",
                 "r = 1;\ns = 4;\n----------\n"
                 "% 81 solutions\n"
                 "r = 3;\ns = 6;\n----------\n"
                 "==========\n"},
                {"var 4..5:row::output_var; var 7..8:col::output_var; "
                 "var 1..4:r::output_var; "
                 "constraint gecode_int_element2d(row,col,[1,2,3,4],4..5,7..8,r); "
                 "solve::int_search([row,col,r],input_order,indomain_min,complete)satisfy;",
                 "col = 7;\nr = 1;\nrow = 4;\n----------\n"
                 "% 4 solutions\n"
                 "col = 8;\nr = 4;\nrow = 5;\n----------\n"
                 "==========\n"},
                {"var 1..3:s::output_var; var bool:r::output_var; "
                 "constraint array_bool_element(s,[false,true,false],r); "
                 "solve::seq_search([int_search([s],input_order,indomain_min,complete),"
                 "bool_search([r],input_order,indomain_min,complete)])satisfy;",
                 "r = false;\ns = 1;\n----------\n"
                 "% 3 solutions\n"
                 "r = false;\ns = 3;\n----------\n"
                 "==========\n"},
                {"var 1..3:s::output_var; var bool:r::output_var; "
                 "var bool:a; var bool:b; var bool:c; "
                 "constraint array_var_bool_element(s,[a,b,c],r); "
                 "solve::seq_search([int_search([s],input_order,indomain_min,complete),"
                 "bool_search([r,a,b,c],input_order,indomain_min,complete)])satisfy;",
                 "r = false;\ns = 1;\n----------\n"
                 "% 24 solutions\n"
                 "r = true;\ns = 3;\n----------\n"
                 "==========\n"},
                {"var 4..6:s::output_var; var bool:r::output_var; "
                 "constraint gecode_bool_element(s,4,[false,true,false],r); "
                 "solve::seq_search([int_search([s],input_order,indomain_min,complete),"
                 "bool_search([r],input_order,indomain_min,complete)])satisfy;",
                 "r = false;\ns = 4;\n----------\n"
                 "% 3 solutions\n"
                 "r = false;\ns = 6;\n----------\n"
                 "==========\n"},
                {"var 4..6:s::output_var; var bool:r::output_var; "
                 "var bool:a; var bool:b; var bool:c; "
                 "constraint gecode_var_bool_element(s,4,[a,b,c],r); "
                 "solve::seq_search([int_search([s],input_order,indomain_min,complete),"
                 "bool_search([r,a,b,c],input_order,indomain_min,complete)])satisfy;",
                 "r = false;\ns = 4;\n----------\n"
                 "% 24 solutions\n"
                 "r = true;\ns = 6;\n----------\n"
                 "==========\n"},
                {"var 4..5:row::output_var; var 7..8:col::output_var; "
                 "var bool:r::output_var; "
                 "constraint gecode_bool_element2d(row,col,[false,true,true,false],"
                 "4..5,7..8,r); "
                 "solve::seq_search([int_search([row,col],input_order,indomain_min,complete),"
                 "bool_search([r],input_order,indomain_min,complete)])satisfy;",
                 "col = 7;\nr = false;\nrow = 4;\n----------\n"
                 "% 4 solutions\n"
                 "col = 8;\nr = false;\nrow = 5;\n----------\n"
                 "==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return true;
        }
    } model_elements;

    class ModelTableMember : public Base {
    public:
        ModelTableMember() : Base("FlatZinc::Model::TableMember") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"var 0..2:x::output_var;var 0..2:y::output_var;"
                 "var int:a=x;constraint gecode_table_int([x,a],[0,0,0,0,2,2]);"
                 "solve::int_search([x,y],input_order,indomain_min,complete)satisfy;",
                 "x = 0;\ny = 0;\n----------\n"
                 "% 6 solutions\n"
                 "x = 2;\ny = 2;\n----------\n"
                 "==========\n"},
                {"var 0..2:x::output_var;var bool:c::output_var;"
                 "constraint gecode_table_int_reif([x],[1],c);"
                 "solve::seq_search([int_search([x],input_order,indomain_min,complete),"
                 "bool_search([c],input_order,indomain_min,complete)])satisfy;",
                 "c = false;\nx = 0;\n----------\n"
                 "% 3 solutions\n"
                 "c = false;\nx = 2;\n----------\n"
                 "==========\n"},
                {"var 0..2:x::output_var;var bool:c::output_var;"
                 "constraint gecode_table_int_imp([x],[1],c);"
                 "solve::seq_search([int_search([x],input_order,indomain_min,complete),"
                 "bool_search([c],input_order,indomain_min,complete)])satisfy;",
                 "c = false;\nx = 0;\n----------\n"
                 "% 4 solutions\n"
                 "c = false;\nx = 2;\n----------\n"
                 "==========\n"},
                {"var bool:x::output_var;var bool:y::output_var;"
                 "constraint gecode_table_bool([x,y],[true,false,false,true]);"
                 "solve::bool_search([x,y],input_order,indomain_min,complete)satisfy;",
                 "x = false;\ny = true;\n----------\n"
                 "x = true;\ny = false;\n----------\n"
                 "==========\n"},
                {"var bool:x::output_var;var bool:c::output_var;"
                 "constraint gecode_table_bool_reif([x],[true],c);"
                 "solve::bool_search([x,c],input_order,indomain_min,complete)satisfy;",
                 "c = false;\nx = false;\n----------\n"
                 "c = true;\nx = true;\n----------\n"
                 "==========\n"},
                {"var bool:x::output_var;var bool:y::output_var;var bool:c=true;"
                 "constraint gecode_table_bool_imp([x,y],[true,false],c);"
                 "solve::bool_search([x,y],input_order,indomain_min,complete)satisfy;",
                 "x = true;\ny = false;\n----------\n==========\n"},
                {"var 0..2:x::output_var;var 0..2:y::output_var;var 2..2:z;"
                 "constraint member_int([x,y],z);"
                 "solve::int_search([x,y],input_order,indomain_min,complete)satisfy;",
                 "x = 0;\ny = 2;\n----------\n"
                 "% 5 solutions\n"
                 "x = 2;\ny = 2;\n----------\n"
                 "==========\n"},
                {"var 0..2:x::output_var;var int:a=x;var 1..1:z;var bool:c::output_var;"
                 "constraint gecode_member_int_reif([x,a],z,c);"
                 "solve::seq_search([int_search([x],input_order,indomain_min,complete),"
                 "bool_search([c],input_order,indomain_min,complete)])satisfy;",
                 "c = false;\nx = 0;\n----------\n"
                 "% 3 solutions\n"
                 "c = false;\nx = 2;\n----------\n"
                 "==========\n"},
                {"var bool:x::output_var;var bool:y::output_var;var bool:z=true;"
                 "constraint member_bool([x,y],z);"
                 "solve::bool_search([x,y],input_order,indomain_min,complete)satisfy;",
                 "x = false;\ny = true;\n----------\n"
                 "% 3 solutions\n"
                 "x = true;\ny = true;\n----------\n"
                 "==========\n"},
                {"var bool:x::output_var;var bool:y::output_var;var bool:z=true;"
                 "var bool:c::output_var;constraint gecode_member_bool_reif([x,y],z,c);"
                 "solve::bool_search([x,y,c],input_order,indomain_min,complete)satisfy;",
                 "c = false;\nx = false;\ny = false;\n----------\n"
                 "% 4 solutions\n"
                 "c = true;\nx = true;\ny = true;\n----------\n"
                 "==========\n"},
                {"var 0..4:x::output_var;constraint int_in(x,1..3);"
                 "solve::int_search([x],input_order,indomain_min,complete)satisfy;",
                 "x = 1;\n----------\n% 3 solutions\nx = 3;\n----------\n==========\n"},
                {"var {0,2,4}:x::output_var;solve::int_search([x],input_order,indomain_min,complete)satisfy;",
                 "x = 0;\n----------\n% 3 solutions\nx = 4;\n----------\n==========\n"},
                {"var 0..4:x::output_var;var bool:c::output_var;"
                 "constraint int_in_reif(x,{1,3},c);"
                 "solve::seq_search([int_search([x],input_order,indomain_min,complete),"
                 "bool_search([c],input_order,indomain_min,complete)])satisfy;",
                 "c = false;\nx = 0;\n----------\n"
                 "% 5 solutions\n"
                 "c = false;\nx = 4;\n----------\n"
                 "==========\n"},
                {"var 0..4:x::output_var;var bool:c::output_var;"
                 "constraint int_in_imp(x,{1,3},c);"
                 "solve::seq_search([int_search([x],input_order,indomain_min,complete),"
                 "bool_search([c],input_order,indomain_min,complete)])satisfy;",
                 "c = false;\nx = 0;\n----------\n"
                 "% 7 solutions\n"
                 "c = false;\nx = 4;\n----------\n"
                 "==========\n"},
                {"var 0..4:x::output_var;var int:a=x;constraint set_in(a,1..3);"
                 "solve::int_search([x],input_order,indomain_min,complete)satisfy;",
                 "x = 1;\n----------\n% 3 solutions\nx = 3;\n----------\n==========\n"},
                {"var 0..4:x::output_var;var bool:c::output_var;"
                 "constraint set_in_reif(x,{1,3},c);"
                 "solve::seq_search([int_search([x],input_order,indomain_min,complete),"
                 "bool_search([c],input_order,indomain_min,complete)])satisfy;",
                 "c = false;\nx = 0;\n----------\n"
                 "% 5 solutions\n"
                 "c = false;\nx = 4;\n----------\n"
                 "==========\n"},
                {"var 0..4:x::output_var;var bool:c::output_var;"
                 "constraint set_in_imp(x,{1,3},c);"
                 "solve::seq_search([int_search([x],input_order,indomain_min,complete),"
                 "bool_search([c],input_order,indomain_min,complete)])satisfy;",
                 "c = false;\nx = 0;\n----------\n"
                 "% 7 solutions\n"
                 "c = false;\nx = 4;\n----------\n"
                 "==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            const ExpectedRun edge_runs[] = {
                {"var 0..0:x;constraint gecode_table_int([x],[]);solve satisfy;", "=====UNSATISFIABLE=====\n"},
                {"var 0..0:x;constraint member_int([],x);solve satisfy;", "=====UNSATISFIABLE=====\n"},
                {"var 0..0:x;var bool:b=false;constraint gecode_member_int_reif([],x,b);solve satisfy;",
                 "----------\n==========\n"},
                {"var bool:x;constraint member_bool([x,x],x);solve satisfy;", "----------\n==========\n"},
            };
            for (const ExpectedRun& run : edge_runs)
                if (solution_summary(run_route(run.source, Gecode::ModelCompileLevel::Basic, {"-a"}).output) !=
                    run.expected)
                    return false;
            if (!model_route_fails("var 0..1:x;constraint gecode_table_int([x,x],[0]);solve satisfy;",
                                   "Sizes of argument arrays mismatch"))
                return false;
            return model_route_fails("var 0..1:x;var 0..1:y;"
                                     "constraint gecode_table_int([x],[0])::defines_var(y);"
                                     "solve satisfy;",
                                     "defines_var target is not an argument");
        }
    } model_table_member;

    /// Tables choose their tuple-set representation automatically. The
    /// payload store has no public view.
    class ModelTableRepresentation : public Base {
    public:
        ModelTableRepresentation() : Base("FlatZinc::Model::TableRepresentation") {}
        bool
        run() override {
            // A table too large for a dense layout chooses a compressed one
            const int n = 4096;
            std::ostringstream source;
            source << "var 0.." << n - 1 << ":x;var " << n << ".." << 2 * n - 1 << ":y;"
                   << "constraint gecode_table_int([x,y],[";
            for (int i = 0; i < n; i++)
                source << (i == 0 ? "" : ",") << i << ',' << n + i;
            source << "]);solve satisfy;";
            const Gecode::CompiledModel compiled = compile_model_route(source.str().c_str());
            const auto& payloads = ModelSupport::Inspector::store(compiled).artifact.payloads;
            if (!ModelSupport::check(payloads && payloads->tuple_sets.size() == 1, "one tuple set is prepared"))
                return false;
            const Gecode::TupleSet& tuples = payloads->tuple_sets[0];
            return ModelSupport::check(tuples.tuples() == n, "the tuple set holds every row") &&
                   ModelSupport::check(tuples.representation() == Gecode::EPK_DENSE_COMPRESSED,
                                       "the large table is compressed");
        }
    } model_table_representation;

    class ModelBranchPlugin : public Base {
    public:
        ModelBranchPlugin() : Base("FlatZinc::Model::BranchPlugin", TestTags::check()) {}
        bool
        run() override {
#ifdef GECODE_HAS_QT
            std::string source = "var 0..1:before::output_var;var 0..1:after::output_var;"
                                 "var 0..1:x::output_var;var int:alias::output_var=x;"
                                 "var bool:b::output_var;";
            std::string variables = "[x,[alias,x],b,b";
#ifdef GECODE_HAS_SET_VARS
            source += "var set of 1..1:s::output_var;var set of int:sa=s;";
            variables += ",s,sa,s";
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            source += "var 1.0..1.0:f::output_var;var float:fa=f;";
            variables += ",f,fa,f";
#endif
            variables += "]";
            source += "solve::seq_search(["
                      "int_search([before],input_order,indomain_min,complete),"
                      "gecode_search(myplugin(" +
                      variables +
                      ")),"
                      "int_search([after],input_order,indomain_min,complete)])satisfy;";
            // FlatZinc requires set and float variables, so the expectation
            // covers both
            const std::string expected = "after = 0;\nalias = 1;\nb = true;\nbefore = 0;\nf = 1.0;\ns = 1..1;\nx = 1;\n"
                                         "----------\n"
                                         "% 32 solutions\n"
                                         "after = 1;\nalias = 0;\nb = false;\nbefore = 1;\nf = 1.0;\ns = {};\nx = 0;\n"
                                         "----------\n"
                                         "==========\n";
            for (auto level : {Gecode::ModelCompileLevel::Direct, Gecode::ModelCompileLevel::Full}) {
                const auto modeled = run_route(source.c_str(), level, {"-a"}, true);
                if (solution_summary(modeled.output) != expected ||
                    solution_summary(modeled.repeated_output) != expected) {
                    olog << "Plugin mismatch:\n" << modeled.output << "\nRepeated:\n" << modeled.repeated_output;
                    return false;
                }
            }
            // Descending plugin branching must differ from default completion.
            std::string ordinary = source;
            const auto begin = ordinary.find("gecode_search(");
            const auto end = ordinary.find(",int_search([after]", begin);
            ordinary.erase(begin, end - begin + 1);
            if (solution_summary(run_route(ordinary.c_str(), Gecode::ModelCompileLevel::Direct, {"-a"}).output) ==
                expected)
                return false;
            const char* optimization = "var 0..2:x::output_var;solve::gecode_search(myplugin([x]))minimize x;";
            for (auto level : {Gecode::ModelCompileLevel::Direct, Gecode::ModelCompileLevel::Full})
                if (solution_summary(run_route(optimization, level, {"-a"}).output) !=
                    "x = 2;\n----------\n% 3 solutions\nx = 0;\n----------\n==========\n")
                    return false;
#else
            try {
                run_route("solve::gecode_search(myplugin([]))satisfy;", Gecode::ModelCompileLevel::Direct);
                return false;
            } catch (const Gecode::FlatZinc::Error& error) {
                if (error.to_string().find("requires Qt support") == std::string::npos)
                    return false;
            }
#endif
            return true;
        }
    } model_branch_plugin;

#ifdef GECODE_HAS_QT
    class ModelBranchPluginLifetime : public Base {
    public:
        ModelBranchPluginLifetime() : Base("FlatZinc::Model::BranchPlugin::Lifetime") {}
        bool
        run() override {
            using namespace Gecode;
            using namespace Gecode::FlatZinc;
            CompiledModel parsed;
            {
                Rnd random(0);
                FlatZincOptions options("test");
                ModelCompileOptions compile_options;
                compile_options.level = ModelCompileLevel::Full;
                Printer printer;
                std::ostringstream errors;
                std::unique_ptr<FlatZincSpace> root = parse_route(
                    "var 0..2:x;solve::gecode_search(myplugin([x]))satisfy;", random, compile_options, printer, errors);
                if (!root)
                    return false;
                resolve_plugin_fixture(root->solve_annotations());
                root->create_branchers(printer, root->solve_annotations(), options, false, errors);
                parsed = root->model_compiled();
            }
            auto first = parsed.root();
            auto second = parsed.root();
            if (first->status() != SS_BRANCH)
                return false;
            std::unique_ptr<ModelSpace> clone(first->clone());
            parsed = CompiledModel();
            first.reset();
            for (ModelSpace* root : {clone.get(), second.get()}) {
                DFS<ModelSpace> search(root);
                int count = 0;
                while (std::unique_ptr<ModelSpace> solution{search.next()})
                    count++;
                if (count != 3)
                    return false;
            }

            // Count posting and mutate the borrowed AST around the actual module.
            // This checks the shared invocation boundary without test state in it.
            struct ObservedPlugin : BranchPlugin {
                BranchPlugin* loaded;
                int posts = 0;
                explicit ObservedPlugin(BranchPlugin* loaded0) : loaded(loaded0) {}
                void
                branch(BranchContext& context, AST::Call* call) override {
                    if (call->args->get_array()->a[0]->get_int_var() != 0)
                        throw AST::TypeError("invocation argument was contaminated");
                    posts++;
                    loaded->branch(context, call);
                    static_cast<AST::IntVar*>(call->args->get_array()->a[0])->i = 99;
                }
            };
            std::shared_ptr<const PreparedBranchPlugin> prepared;
            {
                auto arguments = std::make_unique<AST::Array>(1);
                arguments->a[0] = new AST::IntVar(0, "x");
                AST::Call call(GECODE_TEST_BRANCH_PLUGIN, arguments.release());
                prepared = prepare_branch_plugin(&call, 1, 0, 0, 0);
            }
            ObservedPlugin observed(prepared->plugin);
            std::const_pointer_cast<PreparedBranchPlugin>(prepared)->plugin = &observed;
            Model model;
            IntRef x = model.int_var(0, 2);
            // An unused auxiliary: only the declared plugin dependency is live.
            static_cast<void>(model.int_aux(0, 100));
            branch(model, "loaded plugin", {{x}}, ModelBrancherCallback([prepared](ModelBrancherContext& context) {
                       IntVarArgs ints(1);
                       ints[0] = context.int_var(0);
                       BoolVarArgs bools;
#ifdef GECODE_HAS_SET_VARS
                       SetVarArgs sets;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                       FloatVarArgs floats;
#endif
                       BranchContext native{context.home(), ints, bools
#ifdef GECODE_HAS_SET_VARS
                                            ,
                                            sets
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                                            ,
                                            floats
#endif
                       };
                       prepared->invoke(native);
                   }));
            minimize(model, x);
            auto compiled = model.compile(ModelCompileLevel::Full);
            if (observed.posts != 0 || compiled.int_var_count() != 1)
                return false;
            auto root = compiled.root();
            auto repeat = compiled.root();
            if (observed.posts != 2 || root->status() != SS_BRANCH)
                return false;
            std::unique_ptr<ModelSpace> stable(root->clone());
            compiled = CompiledModel();
            root.reset();
            repeat.reset();
            prepared.reset();
            BAB<ModelSpace> search(stable.get());
            std::vector<int> values;
            while (std::unique_ptr<ModelSpace> solution{search.next()})
                values.push_back(solution->var(x).val());
            return observed.posts == 2 && values == std::vector<int>({2, 1, 0});
        }
    } model_branch_plugin_lifetime;

    class ModelBranchPluginErrors : public Base {
    public:
        ModelBranchPluginErrors() : Base("FlatZinc::Model::BranchPlugin::Errors") {}
        bool
        run() override {
            using namespace Gecode;
            using namespace Gecode::FlatZinc;
            for (const auto& control : std::vector<std::pair<std::string, std::string>>{
                     {"[]", "plugin call expected"},
                     {"nonexistent_model384_plugin([])", "Error loading plugin"},
                     {"incompatible_plugin([])", "requires BranchPlugin interface 2.0"},
                     {"myplugin([1])", "myplugin expects an array of variables"}}) {
                try {
                    const std::string source = "solve::gecode_search(" + control.first + ")satisfy;";
                    run_route(source.c_str(), ModelCompileLevel::Direct);
                    return false;
                } catch (const Error& error) {
                    if (!error.to_string().contains(control.second))
                        return false;
                } catch (const AST::TypeError& error) {
                    if (!std::string(error.what()).contains(control.second))
                        return false;
                } catch (const std::exception& error) {
                    try {
                        std::rethrow_if_nested(error);
                    } catch (const Error& nested) {
                        if (nested.to_string().contains(control.second))
                            continue;
                    }
                    if (!std::string(error.what()).contains(control.second)) {
                        olog << control.first << ": " << error.what();
                        return false;
                    }
                }
            }
            for (int family = 0; family < 4; family++) {
                auto arguments = std::make_unique<AST::Array>(1);
                switch (family) {
                case 0:
                    arguments->a[0] = new AST::IntVar(-1);
                    break;
                case 1:
                    arguments->a[0] = new AST::BoolVar(1);
                    break;
                case 2:
                    arguments->a[0] = new AST::SetVar(1);
                    break;
                case 3:
                    arguments->a[0] = new AST::FloatVar(1);
                    break;
                }
                AST::Call call(GECODE_TEST_BRANCH_PLUGIN, arguments.release());
                try {
                    prepare_branch_plugin(&call, 1, 1, 1, 1);
                    return false;
                } catch (const Error& error) {
                    if (!error.to_string().contains("plugin"))
                        return false;
                }
            }
            std::shared_ptr<const PreparedBranchPlugin> prepared;
            {
                auto nested = std::make_unique<AST::Array>(8);
                nested->a[0] = new AST::IntVar(2, "repeated");
                nested->a[1] = new AST::BoolVar(1, "flag");
                nested->a[2] = new AST::IntLit(42);
                nested->a[3] = new AST::BoolLit(true);
                nested->a[4] = new AST::FloatLit(0.5);
                nested->a[5] = new AST::SetLit(std::vector<int>{-1, 3});
                nested->a[6] = new AST::String("text");
                nested->a[7] = new AST::Atom("rule");
                auto arguments = std::make_unique<AST::Array>(3);
                arguments->a[0] = new AST::IntVar(2, "named");
                arguments->a[1] = new AST::Call("policy", nested.release());
                arguments->a[2] = new AST::ArrayAccess(new AST::IntVar(2), new AST::IntLit(1));
                AST::Call call(GECODE_TEST_BRANCH_PLUGIN, arguments.release());
                prepared = prepare_branch_plugin(&call, 3, 2, 0, 0);
            }
            auto* arguments = prepared->call->args->get_array();
            auto* nested = arguments->a[1]->get_call()->args->get_array();
            auto* access = dynamic_cast<AST::ArrayAccess*>(arguments->a[2]);
            return !(prepared->ints != std::vector<int>{2} || prepared->bools != std::vector<int>{1} ||
                     arguments->a[0]->get_int_var() != 0 || arguments->a[0]->get_var_name() != "named" ||
                     arguments->a[1]->get_call()->id != "policy" || nested->a[0]->get_int_var() != 0 ||
                     nested->a[1]->get_bool_var() != 0 || nested->a[2]->get_int() != 42 || !nested->a[3]->get_bool() ||
                     nested->a[4]->get_float() != 0.5 || nested->a[5]->get_set()->s != std::vector<int>({-1, 3}) ||
                     nested->a[6]->get_string() != "text" || nested->a[7]->get_atom()->id != "rule" || !access ||
                     access->a->get_int_var() != 0 || access->idx->get_int() != 1);
        }
    } model_branch_plugin_errors;
#endif

    class ModelDefinedVariableContextAnnotations : public Base {
    public:
        ModelDefinedVariableContextAnnotations() : Base("FlatZinc::Model::DefinedVariableContextAnnotations") {}
        bool
        run() override {
            const char* source = "var -2..2:x::output_var;var 0..2:y::output_var;"
                                 "var -2..2:z::output_var;"
                                 "constraint int_abs(x,y)::ctx_pos::defines_var(y);"
                                 "constraint int_lin_eq([1,1,-1],[x,y,z],0)"
                                 "::ctx_neg::defines_var(z);"
                                 "solve::int_search([x,y,z],input_order,indomain_min,complete)"
                                 "satisfy;";
            return matches_expected_at_all_levels(source, "x = -2;\ny = 2;\nz = 0;\n----------\n"
                                                          "% 4 solutions\n"
                                                          "x = 1;\ny = 1;\nz = 2;\n----------\n"
                                                          "==========\n");
        }
    } model_defined_variable_context_annotations;

    class ModelCorpusConstraintAnnotations : public Base {
    public:
        ModelCorpusConstraintAnnotations() : Base("FlatZinc::Model::CorpusConstraintAnnotations") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"var bool:a::output_var;var bool:b::output_var;"
                 "constraint array_bool_xor([a,b])::defines_var(a);"
                 "solve::bool_search([a,b],input_order,indomain_min,complete)satisfy;",
                 "a = false;\nb = true;\n----------\n"
                 "a = true;\nb = false;\n----------\n"
                 "==========\n"},
                {"predicate fzn_all_different_int(array[int]of var int:x);"
                 "array[1..2]of var 1..2:x::output_array([1..2]);"
                 "constraint fzn_all_different_int(x)::domain;"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [1, 2]);\n----------\n"
                 "x = array1d(1..2, [2, 1]);\n----------\n"
                 "==========\n"},
                {"var 1..3:x::output_var;var 1..3:y::output_var;"
                 "constraint all_different_int([1,x,y]);"
                 "solve::int_search([x,y],input_order,indomain_min,complete)satisfy;",
                 "x = 2;\ny = 3;\n----------\nx = 3;\ny = 2;\n----------\n==========\n"},
                {"var 1..3:x::output_var;constraint all_different_int([1,1,x]);"
                 "solve satisfy;",
                 "=====UNSATISFIABLE=====\n"},
                {"predicate gecode_bin_packing_load(array[int]of var int:l,"
                 "array[int]of var int:b,array[int]of int:w,int:o);"
                 "array[1..2]of var 0..5:l::output_array([1..2]);"
                 "array[1..2]of var 1..2:b;"
                 "constraint gecode_bin_packing_load(l,b,[2,3],1)::defines_var(l);"
                 "solve::int_search(b,input_order,indomain_min,complete)satisfy;",
                 "l = array1d(1..2, [5, 0]);\n----------\n"
                 "% 4 solutions\n"
                 "l = array1d(1..2, [0, 5]);\n----------\n"
                 "==========\n"},
                {"var 1..2:a::output_var;var 1..2:b::output_var;"
                 "constraint gecode_table_int([a,b],[1,2,2,1])::defines_var(b);"
                 "solve::int_search([a,b],input_order,indomain_min,complete)satisfy;",
                 "a = 1;\nb = 2;\n----------\na = 2;\nb = 1;\n----------\n==========\n"},
                {"var 1..2:n::output_var;array[1..2]of var 1..2:x;"
                 "constraint fzn_nvalue(n,x)::defines_var(n);"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "n = 1;\n----------\n% 4 solutions\nn = 1;\n----------\n==========\n"},
                {"predicate inverse_offsets(array[int]of var int:f,int:fo,"
                 "array[int]of var int:i,int:io);"
                 "array[1..2]of var 1..2:x;"
                 "array[1..2]of var 1..2:y::output_array([1..2]);"
                 "constraint inverse_offsets(x,1,y,1)::defines_var(y);"
                 "solve::int_search(x,input_order,indomain_min,complete)satisfy;",
                 "y = array1d(1..2, [1, 2]);\n----------\n"
                 "y = array1d(1..2, [2, 1]);\n----------\n"
                 "==========\n"},
            };
            for (unsigned int index = 0; index < 8; index++)
                for (unsigned int level = 0; level < 4; level++) {
                    const RunResult modeled =
                        run_route(runs[index].source, static_cast<Gecode::ModelCompileLevel>(level), {"-a"});
                    // auto-table can change the enumeration order for
                    // inverse_offsets, so compare its sorted solutions
                    const std::string actual =
                        index == 7 ? sorted_solution_summary(modeled.output) : solution_summary(modeled.output);
                    if (actual != runs[index].expected || !modeled.errors.empty())
                        return false;
                }
            const std::string one = "x = 1;\n----------\n==========\n";
            const std::string duplicate = "x = 1;\n----------\nx = 1;\n----------\n==========\n";
            const std::string changed = "x = 2;\n----------\n==========\n";
            return !(canonical_solution_multiset(one) == canonical_solution_multiset(duplicate) ||
                     canonical_solution_multiset(one) == canonical_solution_multiset(changed));
        }
    } model_corpus_constraint_annotations;

#ifndef GECODE_HAS_GIST
    class ModelGistUnavailable : public Base {
    public:
        ModelGistUnavailable() : Base("FlatZinc::Model::GistUnavailable") {}
        bool
        run() override {
            try {
                (void)run_route("var 1..1:x;solve satisfy;", Gecode::ModelCompileLevel::Direct, {"-mode", "gist"});
            } catch (const Gecode::FlatZinc::Error& error) {
                return error.to_string().contains("Gist mode is unavailable in this build");
            }
            return false;
        }
    } model_gist_unavailable;
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    class ModelFloatFrontendSearch : public Base {
    public:
        ModelFloatFrontendSearch() : Base("FlatZinc::Model::FloatFrontendSearch") {}
        bool
        run() override {
            const char* declarations = "var 0.5..0.5: x :: output_var;"
                                       "var float: alias :: output_var = x;"
                                       "array[1..2] of var float: a :: output_array([1..2])=[x,alias];"
                                       "solve :: float_search([x],0.0001,input_order,indomain_split,complete) satisfy;";
            if (solution_summary(run_route(declarations, Gecode::ModelCompileLevel::Basic, {"-a"}).output) !=
                "a = array1d(1..2, [0.5, 0.5]);\nalias = 0.5;\nx = 0.5;\n----------\n==========\n")
                return false;

            const char* empty_domains[] = {"var 2.0..1.0: x; solve satisfy;",
                                           "array[1..2] of var 2.0..1.0: x; solve satisfy;"};
            for (const char* source : empty_domains)
                if (!matches_expected_at_all_levels(source, unsatisfiable, {}))
                    return false;

            const char* variable_selectors[] = {"input_order", "first_fail", "anti_first_fail",  "smallest",
                                                "largest",     "occurrence", "most_constrained", "random",
                                                "afc_min",     "afc_max",    "afc_size_min",     "afc_size_max",
                                                "action_min",  "action_max", "action_size_min",  "action_size_max"};
            for (std::size_t i = 0; i < sizeof(variable_selectors) / sizeof(variable_selectors[0]); i++) {
                std::string source = "array[1..2] of var 0.25..0.25: x :: output_array([1..2]);"
                                     "solve :: float_search(x,0.0001," +
                                     std::string(variable_selectors[i]) + "," +
                                     (i % 2 ? "indomain_reverse_split" : "indomain_split") + ",complete) satisfy;";
                const RunResult route = run_route(source.c_str(), Gecode::ModelCompileLevel::Direct, {"-n", "1"});
                if (solution_summary(route.output) != "x = array1d(1..2, [0.25, 0.25]);\n----------\n")
                    return false;
            }

            const char* defaults = "array[1..2] of var 0.75..0.75: x :: output_array([1..2]);"
                                   "solve :: float_default_search(afc_size_max,"
                                   "indomain_reverse_split) satisfy;";
            if (solution_summary(run_route(defaults, Gecode::ModelCompileLevel::Direct).output) !=
                "x = array1d(1..2, [0.75, 0.75]);\n----------\n")
                return false;

            const char* objective = "var 0.0..1.0: x :: output_var; solve minimize x;";
            const RunResult objective_model =
                run_route(objective, Gecode::ModelCompileLevel::Basic, {"-step", "0.1", "-n", "1"});
            if (!objective_model.output.contains("x = 0.0;"))
                return false;
            const char* array_objective = "array[1..2] of var 0.0..1.0: x :: output_array([1..2]);"
                                          "solve maximize x[2];";
            const RunResult array_objective_model =
                run_route(array_objective, Gecode::ModelCompileLevel::Basic, {"-step", "0.1", "-n", "1"});
            if (!array_objective_model.output.contains(", 0.9999999999999999])"))
                return false;

            for (bool minimize : {false, true}) {
                const std::string source = "var 0..2: i; var 0.0..2.0: f :: output_var;"
                                           "constraint int2float(i,f);"
                                           "solve :: int_search([i],input_order," +
                                           std::string(minimize ? "indomain_max" : "indomain_min") + ",complete) " +
                                           (minimize ? "minimize" : "maximize") + " f;";
                const char* steps[] = {nullptr, "0", "1"};
                for (const char* step : steps) {
                    const bool skip_middle = step && std::string(step) == "1";
                    const std::string expected = std::string(minimize ? "f = 2.0;\n" : "f = 0.0;\n") + "----------\n" +
                                                 (skip_middle ? "" : "f = 1.0;\n----------\n") +
                                                 (minimize ? "f = 0.0;\n" : "f = 2.0;\n") + "----------\n==========\n";
                    for (const char* distance : {"1", "8"}) {
                        std::vector<std::string> options = {"-a", "-c-d", distance};
                        if (step) {
                            options.emplace_back("-step");
                            options.emplace_back(step);
                        }
                        const RunResult route = run_route(source.c_str(), Gecode::ModelCompileLevel::Basic, options);
                        if (!without_statistics(route.output).starts_with(expected) ||
                            !has_stat(route.output, "solutions", skip_middle ? 2 : 3) || !route.errors.empty())
                            return false;
                    }
                }
            }

            const char* auxiliary = "var 0.5..0.5: hidden :: var_is_introduced; solve satisfy;";
            if (solution_summary(run_route(auxiliary, Gecode::ModelCompileLevel::Direct, {"-a"}).output) !=
                "----------\n==========\n")
                return false;

            const char* random = "array[1..2] of var 0.0..1.0: x :: output_array([1..2]);"
                                 "solve :: float_search(x,0.0001,random,indomain_split,complete) satisfy;";
            const RunResult repeated =
                run_route(random, Gecode::ModelCompileLevel::Direct, {"-n", "1", "-time", "1000"}, true);
            if (without_statistics(repeated.output) != without_statistics(repeated.repeated_output))
                return false;

            const char* empty = "solve :: seq_search([float_search([],0.0001,input_order,"
                                "indomain_split,complete),float_default_search(input_order,"
                                "indomain_split)]) satisfy;";
            return run_route(empty, Gecode::ModelCompileLevel::Direct).output.contains("----------\n");
        }
    } model_float_frontend_search;
#endif

#ifdef GECODE_HAS_SET_VARS
    class ModelSetFrontendSearch : public Base {
    public:
        ModelSetFrontendSearch() : Base("FlatZinc::Model::SetFrontendSearch") {}
        bool
        run() override {
            const char* declarations = "var set of 1..3: x :: output_var;"
                                       "var set of int: alias :: output_var = x;"
                                       "array[1..2] of var set of int: a :: output_array([1..2]) = "
                                       "[x,alias];"
                                       "solve :: set_search([x],input_order,indomain_min,complete) "
                                       "satisfy;";
            if (solution_summary(run_route(declarations, Gecode::ModelCompileLevel::Basic, {"-a"}).output) !=
                "a = array1d(1..2, [1..3, 1..3]);\nalias = 1..3;\nx = 1..3;\n----------\n"
                "% 8 solutions\n"
                "a = array1d(1..2, [{}, {}]);\nalias = {};\nx = {};\n----------\n"
                "==========\n")
                return false;

            const char* variable_selectors[] = {"input_order",    "first_fail", "anti_first_fail", "smallest",
                                                "largest",        "afc_min",    "afc_max",         "afc_size_min",
                                                "afc_size_max",   "action_min", "action_max",      "action_size_min",
                                                "action_size_max"};
            const char* value_selectors[] = {"indomain_min", "indomain_max", "outdomain_min", "outdomain_max"};
            for (std::size_t i = 0; i < sizeof(variable_selectors) / sizeof(variable_selectors[0]); i++) {
                std::string source = "array[1..2] of var set of 1..3: x :: output_array([1..2]);"
                                     "solve :: set_search(x," +
                                     std::string(variable_selectors[i]) + "," + value_selectors[i % 4] +
                                     ",complete) satisfy;";
                // The indomain selectors include every value first, and the
                // outdomain selectors exclude every value first
                const char* expected = i % 4 < 2 ? "x = array1d(1..2, [1..3, 1..3]);\n----------\n"
                                                 : "x = array1d(1..2, [{}, {}]);\n----------\n";
                const RunResult model = run_route(source.c_str(), Gecode::ModelCompileLevel::Direct, {"-n", "1"});
                if (solution_summary(model.output) != expected)
                    return false;
            }

            const char* defaults = "array[1..2] of var set of 1..3: x :: output_array([1..2]);"
                                   "solve :: set_default_search(afc_size_max,outdomain_max) satisfy;";
            const RunResult default_model = run_route(defaults, Gecode::ModelCompileLevel::Direct, {"-n", "1"});
            if (solution_summary(default_model.output) != "x = array1d(1..2, [{}, {}]);\n----------\n")
                return false;

            const char* auxiliary = "var set of 1..2: hidden :: var_is_introduced; solve satisfy;";
            if (solution_summary(run_route(auxiliary, Gecode::ModelCompileLevel::Direct, {"-a"}).output) !=
                "----------\n==========\n")
                return false;

            const ExpectedRun hidden_cases[] = {{"var set of 1..2: a :: var_is_introduced;"
                                                 "var set of 1..2: b :: var_is_introduced;"
                                                 "var set of 1..2: c :: var_is_introduced;"
                                                 "constraint set_card(a,1);constraint set_card(b,1);"
                                                 "constraint set_card(c,1);constraint set_ne(a,b);"
                                                 "constraint set_ne(a,c);constraint set_ne(b,c);solve satisfy;",
                                                 unsatisfiable},
                                                {"var set of 1..2: a :: var_is_introduced;"
                                                 "var set of 1..2: b :: var_is_introduced;"
                                                 "var set of 1..2: c :: var_is_introduced;"
                                                 "constraint set_card(a,1);constraint set_card(b,1);"
                                                 "constraint set_card(c,1);constraint set_ne(a,b);"
                                                 "constraint set_ne(a,c);solve satisfy;",
                                                 "----------\n"}};
            for (const ExpectedRun& run : hidden_cases)
                if (!matches_expected_at_all_levels(run.source, run.expected, {"-n", "1"}))
                    return false;

            const char* random = "array[1..3] of var set of 1..3: x :: output_array([1..3]);"
                                 "solve :: set_search(x,random,indomain_min,complete) satisfy;";
            const RunResult repeated = run_route(random, Gecode::ModelCompileLevel::Direct, {"-n", "1"}, true);
            if (without_statistics(repeated.output) != without_statistics(repeated.repeated_output))
                return false;

            const char* empty = "solve :: seq_search([set_search([],input_order,indomain_min,complete),"
                                "set_default_search(input_order,indomain_min)]) satisfy;";
            const RunResult empty_model = run_route(empty, Gecode::ModelCompileLevel::Direct);
            return empty_model.output.contains("----------\n");
        }
    } model_set_frontend_search;

    class ModelSetSurface : public Base {
    public:
        ModelSetSurface() : Base("FlatZinc::Model::SetSurface") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"var set of 1..3:a::output_var={1,2};var set of 1..3:b={2,3};"
                 "var set of 1..3:u::output_var;var set of 1..3:i;var set of 1..3:d;"
                 "var set of 1..3:s;var 0..3:c::output_var;var bool:r::output_var;"
                 "constraint set_union(a,b,u)::defines_var(u);"
                 "constraint set_intersect(a,b,i)::defines_var(i);"
                 "constraint set_diff(a,b,d)::defines_var(d);"
                 "constraint set_symdiff(a,b,s)::defines_var(s);"
                 "constraint set_card(u,c)::defines_var(c);"
                 "constraint set_in_reif(1,u,r)::defines_var(r);"
                 "constraint set_subset(a,u);constraint set_superset(u,a);"
                 "constraint set_lt_reif(a,u,true);constraint disjoint(d,b);solve satisfy;",
                 "a = 1..2;\nc = 3;\nr = true;\nu = 1..3;\n----------\n==========\n"},
                {"predicate gecode_array_set_element_union(var set of int:q,array[int]of var set of int:x,var set of "
                 "int:z);"
                 "predicate gecode_array_set_element_intersect(var set of int:q,array[int]of var set of int:x,var set "
                 "of int:z);"
                 "predicate gecode_array_set_element_intersect_in(var set of int:q,array[int]of var set of int:x,var "
                 "set of int:z,set of int:u);"
                 "predicate gecode_array_set_element_partition(var set of int:q,array[int]of var set of int:x,var set "
                 "of int:z);"
                 "array[1..3]of var set of 1..3:x=[{1},{2},{3}];"
                 "var 1..3:k=2;var set of 1..3:e::output_var;var set of 1..3:u={1,2,3};"
                 "var set of 1..3:q={1,3};"
                 "var set of 1..3:uv::output_var={1,3};var set of 1..3:ul::output_var={1,3};"
                 "var set of 1..3:iv::output_var={};var set of 1..3:il::output_var={};"
                 "var set of 1..3:iiv::output_var={};var set of 1..3:iil::output_var={};"
                 "var set of 1..3:pv::output_var={1,3};var set of 1..3:pl::output_var={1,3};"
                 "constraint array_var_set_element(k,x,e)::defines_var(e);"
                 "constraint array_set_union(x,u)::defines_var(u);"
                 "constraint array_set_partition(x,{1,2,3});constraint array_set_seq(x);"
                 "constraint array_set_seq_union(x,u)::defines_var(u);constraint set_convex(u);"
                 "constraint gecode_array_set_element_union(q,x,uv)::defines_var(uv);"
                 "constraint gecode_array_set_element_union(q,[{1},{2},{3}],ul)::defines_var(ul);"
                 "constraint gecode_array_set_element_intersect(q,x,iv)::defines_var(iv);"
                 "constraint gecode_array_set_element_intersect(q,[{1},{2},{3}],il)::defines_var(il);"
                 "constraint gecode_array_set_element_intersect_in(q,x,iiv,{1,2,3})::defines_var(iiv);"
                 "constraint gecode_array_set_element_intersect_in(q,[{1},{2},{3}],iil,{1,2,3})::defines_var(iil);"
                 "constraint gecode_array_set_element_partition(q,x,pv)::defines_var(pv);"
                 "constraint gecode_array_set_element_partition(q,[{1},{2},{3}],pl)::defines_var(pl);"
                 "solve::set_search(x,input_order,indomain_min,complete)satisfy;",
                 "e = 2..2;\niil = {};\niiv = {};\nil = {};\niv = {};\n"
                 "pl = {1, 3};\npv = {1, 3};\nul = {1, 3};\nuv = {1, 3};\n----------\n==========\n"},
                {"predicate gecode_range(array[int]of var int:x,int:o,var set of int:s,var set of int:t);"
                 "predicate gecode_set_weights(array[int]of int:v,array[int]of int:w,var set of int:s,var int:t);"
                 "array[1..2]of var 1..2:x=[2,1];var set of 1..2:d={1,2};"
                 "var set of 1..2:image::output_var;var set of 1..3:selected={1,3};"
                 "var 0..9:total::output_var;constraint gecode_range(x,1,d,image)::defines_var(image);"
                 "constraint gecode_set_weights([1,2,3],[2,3,4],selected,total)::defines_var(total);"
                 "solve satisfy;",
                 "image = 1..2;\ntotal = 6;\n----------\n==========\n"},
                {"predicate gecode_array_set_element_union(var set of int:q,array[int]of var set of int:x,var set of "
                 "int:z);"
                 "var set of 0..1:q={0,1};var set of 1..2:z;"
                 "constraint gecode_array_set_element_union(q,[{1},{2}],z)::defines_var(z);"
                 "solve satisfy;",
                 unsatisfiable}};
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return true;
        }
    } model_set_surface;

    class ModelSetDisjoint : public Base {
    public:
        ModelSetDisjoint() : Base("FlatZinc::Model::SetDisjoint") {}
        bool
        run() override {
            if (!matches_expected_at_all_levels("predicate fzn_disjoint(var set of int:s,var set of int:t);"
                                                "var set of 1..2:s::output_var;var set of 1..2:t::output_var;"
                                                "constraint fzn_disjoint(s,t);"
                                                "solve::set_search([s,t],input_order,indomain_min,complete)satisfy;",
                                                "s = 1..2;\nt = {};\n----------\n"
                                                "% 9 solutions\n"
                                                "s = {};\nt = {};\n----------\n"
                                                "==========\n"))
                return false;
            return matches_expected_at_all_levels("predicate fzn_disjoint(var set of int:s,var set of int:t);"
                                                  "var set of 1..2:s::output_var;var set of 1..2:t::output_var;"
                                                  "constraint fzn_disjoint(s,t)::defines_var(t);solve satisfy;",
                                                  "s = {};\nt = 1..2;\n----------\n"
                                                  "% 9 solutions\n"
                                                  "s = {};\nt = {};\n----------\n"
                                                  "==========\n");
        }
    } model_set_disjoint;

    class ModelSetPredicates : public Base {
    public:
        ModelSetPredicates() : Base("FlatZinc::Model::SetPredicates") {}
        bool
        run() override {
            const ExpectedRun runs[] = {
                {"predicate gecode_set_rel_imp_fzn(var set of int:x,int:r,var set of int:y,var bool:b);"
                 "var set of 1..2:x::output_var;var set of 1..2:y::output_var;var bool:b::output_var;"
                 "constraint gecode_set_rel_imp_fzn(x,3,y,b)::defines_var(b);"
                 "constraint gecode_set_rel_imp_fzn(y,7,{1},true);"
                 "solve::seq_search([bool_search([b],input_order,indomain_min,complete),"
                 "set_search([x,y],input_order,indomain_min,complete)])satisfy;",
                 "b = false;\nx = 1..2;\ny = 1..1;\n----------\n"
                 "% 17 solutions\n"
                 "b = true;\nx = {};\ny = {};\n----------\n"
                 "==========\n"},
                {"predicate gecode_set_ite(var bool:b,var set of int:x,var set of int:y,var set of int:z);"
                 "var bool:b::output_var;var set of 1..2:x::output_var;var set of 1..2:y::output_var={2};"
                 "var set of 1..2:z::output_var;var set of 1..2:w::output_var;"
                 "constraint gecode_set_ite(b,x,y,z)::defines_var(z);"
                 "constraint gecode_set_ite(true,{1},y,w)::defines_var(w);"
                 "solve::seq_search([bool_search([b],input_order,indomain_min,complete),"
                 "set_search([x,z,w],input_order,indomain_min,complete)])satisfy;",
                 "b = false;\nw = 1..1;\nx = 1..2;\ny = 2..2;\nz = 2..2;\n----------\n"
                 "% 8 solutions\n"
                 "b = true;\nw = 1..1;\nx = {};\ny = 2..2;\nz = {};\n----------\n"
                 "==========\n"},
                {"predicate gecode_set_convex_hull(var set of int:x,var set of int:hull);"
                 "var set of 1..4:x::output_var;var set of 1..4:h::output_var;"
                 "constraint gecode_set_convex_hull(x,h);"
                 "solve::set_search([x,h],input_order,indomain_min,complete)satisfy;",
                 "h = 1..4;\nx = 1..4;\n----------\n"
                 "% 16 solutions\n"
                 "h = {};\nx = {};\n----------\n"
                 "==========\n"},
                {"predicate gecode_set_atmost_one(array[int]of var set of int:x,int:c);"
                 "array[1..3]of var set of 1..3:x::output_array([1..3]);"
                 "constraint gecode_set_atmost_one(x,2);"
                 "solve::set_search(x,input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..3, [1..2, {1, 3}, 2..3]);\n----------\n"
                 "% 6 solutions\n"
                 "x = array1d(1..3, [2..3, {1, 3}, 1..2]);\n----------\n"
                 "==========\n"},
                {"predicate gecode_set_atmost_one(array[int]of var set of int:x,int:c);"
                 "var set of 1..3:p::output_var;var set of 1..3:q::output_var;"
                 "var set of 1..3:s::output_var;var set of 1..2:e::output_var;"
                 "constraint gecode_set_atmost_one([p,q],1);constraint gecode_set_atmost_one([s],2);"
                 "constraint gecode_set_atmost_one([e],0);"
                 "solve::set_search([p,q,s,e],input_order,indomain_min,complete)satisfy;",
                 "e = {};\np = 1..1;\nq = 1..1;\ns = 1..2;\n----------\n"
                 "% 27 solutions\n"
                 "e = {};\np = 3..3;\nq = 3..3;\ns = 2..3;\n----------\n"
                 "==========\n"},
                {"predicate gecode_set_channel_sorted(array[int]of var int:x,var set of int:y);"
                 "array[1..2]of var 1..3:x::output_array([1..2]);var set of 1..3:y::output_var;"
                 "constraint gecode_set_channel_sorted(x,y);"
                 "solve::seq_search([int_search(x,input_order,indomain_min,complete),"
                 "set_search([y],input_order,indomain_min,complete)])satisfy;",
                 "x = array1d(1..2, [1, 2]);\ny = 1..2;\n----------\n"
                 "% 3 solutions\n"
                 "x = array1d(1..2, [2, 3]);\ny = 2..3;\n----------\n"
                 "==========\n"},
                {"predicate gecode_array_set_intersect(array[int]of var set of int:x,var set of int:y);"
                 "array[1..2]of var set of 1..2:x::output_array([1..2]);var set of 1..2:y::output_var;"
                 "constraint gecode_array_set_intersect(x,y)::defines_var(y);"
                 "solve::set_search([x[1],x[2],y],input_order,indomain_min,complete)satisfy;",
                 "x = array1d(1..2, [1..2, 1..2]);\ny = 1..2;\n----------\n"
                 "% 16 solutions\n"
                 "x = array1d(1..2, [{}, {}]);\ny = {};\n----------\n"
                 "==========\n"},
                {"predicate gecode_array_set_intersect(array[int]of var set of int:x,var set of int:y);"
                 "var set of int:y::output_var;constraint gecode_array_set_intersect([],y)::defines_var(y);"
                 "solve satisfy;",
                 "y = -1073741822..1073741822;\n----------\n==========\n"},
                {"predicate gecode_set_element2d(array[int]of var set of int:x,var int:c,int:w,"
                 "var int:r,int:h,var set of int:z);"
                 "var set of 1..1:a::output_var;var set of 1..1:b::output_var;"
                 "var 0..2:c::output_var;var 0..2:r::output_var;"
                 "var 0..2:k::output_var;var 0..2:l::output_var;"
                 "var set of 1..2:z::output_var;var set of 1..2:v::output_var;"
                 "constraint gecode_set_element2d([{1},{2},{1,2},{}],c,2,r,2,z)::defines_var(z);"
                 "constraint gecode_set_element2d([a,b,{1},{2}],k,2,l,2,v)::defines_var(v);"
                 "solve::seq_search([int_search([c,r,k,l],input_order,indomain_min,complete),"
                 "set_search([a,b,z,v],input_order,indomain_min,complete)])satisfy;",
                 "a = 1..1;\nb = 1..1;\nc = 0;\nk = 0;\nl = 0;\nr = 0;\nv = 1..1;\nz = 1..1;\n----------\n"
                 "% 64 solutions\n"
                 "a = {};\nb = {};\nc = 1;\nk = 1;\nl = 1;\nr = 1;\nv = 2..2;\nz = {};\n----------\n"
                 "==========\n"},
                {"predicate gecode_set_min(var set of int:s,var int:x);"
                 "predicate gecode_set_max(var set of int:s,var int:x);"
                 "var set of 1..3:s::output_var;var 0..4:m::output_var;var 0..4:n::output_var;"
                 "constraint gecode_set_min(s,m)::defines_var(m);constraint gecode_set_max(s,n)::defines_var(n);"
                 "solve::seq_search([set_search([s],input_order,indomain_min,complete),"
                 "int_search([m,n],input_order,indomain_min,complete)])satisfy;",
                 "m = 1;\nn = 3;\ns = 1..3;\n----------\n"
                 "% 7 solutions\n"
                 "m = 3;\nn = 3;\ns = 3..3;\n----------\n"
                 "==========\n"},
                {"predicate gecode_set_min_reif(var set of int:s,var int:x,var bool:b);"
                 "predicate gecode_set_max_imp(var set of int:s,var int:x,var bool:b);"
                 "var set of 1..2:s::output_var;var 0..3:m::output_var;var 0..3:n::output_var;"
                 "var bool:b::output_var;var bool:c::output_var;"
                 "constraint gecode_set_min_reif(s,m,b)::defines_var(b);"
                 "constraint gecode_set_max_imp(s,n,c)::defines_var(n);"
                 "solve::seq_search([set_search([s],input_order,indomain_min,complete),"
                 "int_search([m,n],input_order,indomain_min,complete),"
                 "bool_search([b,c],input_order,indomain_min,complete)])satisfy;",
                 "b = false;\nc = false;\nm = 0;\nn = 0;\ns = 1..2;\n----------\n"
                 "% 76 solutions\n"
                 "b = false;\nc = false;\nm = 3;\nn = 3;\ns = {};\n----------\n"
                 "==========\n"},
                {"predicate gecode_set_max_reif(var set of int:s,var int:x,var bool:b);"
                 "predicate gecode_set_min_imp(var set of int:s,var int:x,var bool:b);"
                 "var set of 1..2:s::output_var;var 0..3:m::output_var;var 0..3:n::output_var;"
                 "var bool:b::output_var;var bool:c::output_var;var bool:e::output_var;"
                 "constraint gecode_set_max_reif(s,m,b)::defines_var(b);"
                 "constraint gecode_set_min_imp(s,n,c)::defines_var(n);"
                 "constraint gecode_set_max_reif({},m,e)::defines_var(e);"
                 "solve::seq_search([set_search([s],input_order,indomain_min,complete),"
                 "int_search([m,n],input_order,indomain_min,complete),"
                 "bool_search([b,c,e],input_order,indomain_min,complete)])satisfy;",
                 "b = false;\nc = false;\ne = false;\nm = 0;\nn = 0;\ns = 1..2;\n----------\n"
                 "% 76 solutions\n"
                 "b = false;\nc = false;\ne = false;\nm = 3;\nn = 3;\ns = {};\n----------\n"
                 "==========\n"},
                {"predicate gecode_set_min(var set of int:s,var int:x);"
                 "var 0..3:m::output_var;constraint gecode_set_min({},m);"
                 "solve::int_search([m],input_order,indomain_min,complete)satisfy;",
                 "=====UNSATISFIABLE=====\n"},
                {"predicate gecode_array_set_seq(array[int]of var set of int:x);"
                 "predicate gecode_array_set_seq_union(array[int]of var set of int:x,var set of int:y);"
                 "var set of 1..2:u::output_var;"
                 "constraint gecode_array_set_seq([]);constraint gecode_array_set_seq_union([],u);"
                 "solve::set_search([u],input_order,indomain_min,complete)satisfy;",
                 "u = {};\n----------\n==========\n"},
            };
            for (const ExpectedRun& run : runs)
                if (!matches_expected_at_all_levels(run.source, run.expected))
                    return false;
            return model_route_fails("predicate gecode_set_atmost_one(array[int]of var set of int:x,int:c);"
                                     "var set of 1..2:s;constraint gecode_set_atmost_one([s],-1);solve satisfy;",
                                     "set cardinality must be nonnegative") &&
                   model_route_fails("predicate gecode_set_element2d(array[int]of var set of int:x,var int:c,int:w,"
                                     "var int:r,int:h,var set of int:z);"
                                     "var 0..1:c;var 0..1:r;var set of 1..2:z;"
                                     "constraint gecode_set_element2d([{1},{2},{1}],c,2,r,2,z);solve satisfy;",
                                     "invalid set matrix dimensions") &&
                   model_route_fails(
                       "predicate gecode_set_rel_imp_fzn(var set of int:x,int:r,var set of int:y,var bool:b);"
                       "var set of 1..2:x;var set of 1..2:y;var bool:b;"
                       "constraint gecode_set_rel_imp_fzn(x,11,y,b);solve satisfy;",
                       "invalid set relation");
        }
    } model_set_predicates;
#endif

    class ModelOutputDependencies : public Base {
    public:
        ModelOutputDependencies() : Base("FlatZinc::Model::OutputDependencies") {}
        bool
        run() override {
            using namespace Gecode;
            using ModelSupport::check;
            // The route numbers the integers a, b, c as 0, 1, 2 and the Booleans
            // p, q as 0, 1. The output names b, p, b and a; c and q are unused.
            const char* source = "var 7..7: a;\n"
                                 "var 9..9: b;\n"
                                 "var 11..11: c;\n"
                                 "array[1..1] of var int: first :: output_array([1..1]) = [b];\n"
                                 "var bool: p :: output_var = true;\n"
                                 "var bool: q = false;\n"
                                 "array[1..2] of var int: rest :: output_array([1..2]) = [b,a];\n"
                                 "solve satisfy;\n";
            const CompiledModel compiled = compile_model_route(source);
            const auto segments = compiled.output_segments();
            if (!check(segments.size() == 1 && segments[0].kind == ModelOutputKind::Callback,
                       "the output is one callback segment") ||
                !check(compiled.int_var_count() == 3 && compiled.bool_var_count() == 2,
                       "every declaration is a compiled variable") ||
                !check(compiled.report().dead_variables == 0, "no output dependency is dead"))
                return false;
            // Each variable once, in first-occurrence order, integers first
            const auto dependencies = compiled.output_callback_dependencies(0);
            const std::vector<std::uint32_t> expected_dependencies = {1, 0, 0};
            if (!check(std::ranges::equal(dependencies, expected_dependencies),
                       "the callback depends on b, a and p, each once"))
                return false;
            std::ostringstream rendered;
            compiled.render(rendered, *compiled.root());
            const std::string expected = "first = array1d(1..1, [9]);\np = true;\nrest = array1d(1..2, [9, 7]);\n";
            const std::string printed = solution_summary(run_route(source, ModelCompileLevel::Direct).output);
            return check(rendered.str() == expected, "the root renders the output items in order") &&
                   check(printed == expected + "----------\n", "the route prints the same output");
        }
    } model_output_dependencies;

    class ModelOutputLifetime : public Base {
    public:
        ModelOutputLifetime() : Base("FlatZinc::Model::OutputLifetime") {}
        bool
        run() override {
            using namespace Gecode;
            const char* source = "var 1..1: scalar :: output_var;\n"
                                 "array[1..2] of var 1..2: values :: output_array([1..2]) = "
                                 "[2,scalar];\n"
                                 "solve satisfy;\n";
            const CompiledModel compiled = compile_model_route(source);

            std::ostringstream rendered;
            std::unique_ptr<ModelSpace> root = compiled.root();
            compiled.render(rendered, *root);
            const std::string expected = "scalar = 1;\nvalues = array1d(1..2, [2, 1]);\n";
            return rendered.str() == expected &&
                   solution_summary(run_route(source, ModelCompileLevel::Direct).output) == expected + "----------\n";
        }
    } model_output_lifetime;

    class ModelBlackboxPublicRoot : public Base {
    public:
        ModelBlackboxPublicRoot() : Base("FlatZinc::Model::BlackboxPublicRoot") {}
        bool
        run() override {
            const char* source = "predicate gecode_blackbox(array[int] of var int: i, "
                                 "array[int] of var float: f, array[int] of var int: o, "
                                 "array[int] of var float: g);\n"
                                 "var 1..1: y :: output_var;\n"
                                 "constraint gecode_blackbox([], [], [y], []) :: "
                                 "blackbox_exec(\"unused\", []);\nsolve satisfy;\n";
            const Gecode::CompiledModel compiled = compile_model_route(source);
            try {
                (void)compiled.root();
            } catch (const Gecode::FlatZinc::Error& error) {
                return error.to_string().contains("gecode_blackbox requires a FlatZinc Model route space");
            }
            return false;
        }
    } model_blackbox_public_root;

#if defined(_WIN32) || defined(GECODE_HAS_POSIX_BLACKBOX_EXEC)
    class ModelBlackboxRepeatedRoot : public Base {
    public:
        ModelBlackboxRepeatedRoot() : Base("FlatZinc::Model::BlackboxRepeatedRoot") {}
        bool
        run() override {
            const char* executable = std::getenv("GECODE_TEST_BLACKBOX_EXEC");
            if (executable == nullptr)
                return true;
            std::string target(executable), quoted("\"");
            for (char character : target) {
                if (character == '\\' || character == '\"')
                    quoted += '\\';
                quoted += character;
            }
            quoted += '\"';
            const std::string source = "predicate gecode_blackbox(array[int] of var int: i, "
                                       "array[int] of var float: f, array[int] of var int: o, "
                                       "array[int] of var float: g);\n"
                                       "var 1..1: y :: output_var;\n"
                                       "constraint gecode_blackbox([], [], [y], []) :: blackbox_exec(" +
                                       quoted + ", [\"normal\"]);\nsolve satisfy;\n";
            const RunResult result = run_route(source.c_str(), Gecode::ModelCompileLevel::Direct, {}, true);
            const std::string first = without_statistics(result.output);
            const std::string second = without_statistics(result.repeated_output);
            return first == second && first.starts_with("y = 1;\n----------\n");
        }
    } model_blackbox_repeated_root;
#endif

}} // namespace Test::FlatZinc

// STATISTICS: test-flatzinc
