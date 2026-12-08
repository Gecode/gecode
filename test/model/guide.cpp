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
 * Guide tests: the code of docs/model/README.md that no quickstart holds.
 * misc/model-guide-snippets.py checks the guide against the marked lines,
 * so edit both together. The tests sit outside namespace Test so that the
 * guide's unqualified Model and Options name the Gecode types.
 */

#include <gecode/model.hh>
#include <gecode/model/driver.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/print.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <sstream>
#include <string>
#include <utility>

namespace {

    using namespace Gecode;
    using Test::ModelSupport::solution_count;

    /// Ref and Aux handles: keeping an auxiliary makes it readable
    class Keep : public Test::Base {
    public:
        Keep() : Test::Base("Model::Guide::Keep") {}
        bool
        run() override {
            Model model;
            IntAux pair_sum = model.int_aux(3, 3);
            IntRef visible = model.keep(pair_sum);
            const ModelSolveResult result = solve(model.compile());
            return result.status().solution == ModelSolutionStatus::Found && result.solution().value(visible) == 3;
        }
    } keep;

    /// Open variable lists: the shortest route from node 0 to node 4
    class OpenRoute : public Test::Base {
    public:
        OpenRoute() : Test::Base("Model::Guide::OpenRoute") {}
        bool
        run() override {
            const DFA paths(5,
                            {{5, 0, 0},
                             {0, 1, 1},
                             {0, 2, 2},
                             {0, 4, 4},
                             {1, 2, 2},
                             {1, 4, 4},
                             {2, 1, 1},
                             {2, 3, 3},
                             {3, 2, 2},
                             {3, 4, 4}},
                            {4});
            Model model;
            const OpenIntRefList route = model.open_int_list(IntSet(0, 4), 5);
            extensional(model, route, paths);
            distinct(model, route);
            branch(model, route, INT_VAR_NONE(), INT_VAL_MIN());
            output(model, route);
            minimize(model, route.length());
            const ModelSolveResult result = solve_best(model.compile());
            return result.status().solution == ModelSolutionStatus::Found &&
                   result.status().end == Search::EndReason::Exhausted && result.solution().objective_value() == 2;
        }
    } open_route;

    /// Levels and passes: the listed pipeline is the compiled one
    class Pipeline : public Test::Base {
    public:
        Pipeline() : Test::Base("Model::Guide::Pipeline") {}
        bool
        run() override {
            Model model;
            IntRefArray x = model.int_vars(3, 0, 2);
            distinct(model, x);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            std::ostringstream out;
            ModelCompileOptions options(ModelCompileLevel::Advanced);
            options.enable_passes = {"distinct-clique"};
            options.disable_passes = {"cse"};
            for (const std::string& name : model_compile_pipeline(options))
                out << name << '\n';
            CompiledModel compiled = model.compile(options);
            std::string expected;
            for (const std::string& name : compiled.pass_names())
                expected += name + '\n';
            return out.str() == expected && expected.contains("\ndistinct-clique\n") && !expected.contains("\ncse\n");
        }
    } pipeline;

    /// Cost of the optional passes: lower caps keep the solutions
    class Caps : public Test::Base {
    public:
        Caps() : Test::Base("Model::Guide::Caps") {}
        bool
        run() override {
            Model model;
            IntRefArray x = model.int_vars(3, 0, 2);
            rel(model, x[0] != x[1]);
            rel(model, x[0] != x[2]);
            rel(model, x[1] != x[2]);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions options(ModelCompileLevel::Full);
            model_set_auto_table_candidate_limit(options, 64);
            model_set_auto_table_node_limit(options, 10000);
            model_set_distinct_clique_probe_factor(options, 4);
            model_set_lifted_cumulative_cover_check_limit(options, 50000);
            model_set_lifted_cumulative_proof_limit(options, 32);
            model_set_lifted_cumulative_proof_state_limit(options, 512);
            return solution_count(model.compile(options)) == 6;
        }
    } caps;

    /// Solving without the driver: a result reports the engine's effort
    class Statistics : public Test::Base {
    public:
        Statistics() : Test::Base("Model::Guide::Statistics") {}
        bool
        run() override {
            Model model;
            IntRefArray x = model.int_vars(3, 0, 2);
            distinct(model, x);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            minimize(model, x[0] - x[2]);
            CompiledModel compiled = model.compile();
            const ModelSolveResult result = solve_best(compiled);
            const Search::Statistics statistics = result.statistics();
            return statistics.node > 0 && statistics.node >= statistics.fail;
        }
    } statistics;

    /// The optimum of the assignment that post_assignment() states
    constexpr int assignment_optimum = 20;

    /// Post distinct \a x with branching and a weighted sum to minimize
    void
    post_assignment(Model& model, const IntRefArray& x) {
        distinct(model, x);
        branch(model, x, INT_VAR_NONE(), INT_VAL_MAX());
        minimize(model, x[0] + 2 * x[1] + 3 * x[2] + 4 * x[3] + 5 * x[4]);
    }

    /// Search options: a time limit ends solve_best early
    class TimeLimit : public Test::Base {
    public:
        TimeLimit() : Test::Base("Model::Guide::TimeLimit") {}
        bool
        run() override {
            Model model;
            IntRefArray x = model.int_vars(5, 0, 9);
            post_assignment(model, x);
            const CompiledModel compiled = model.compile();
            Search::TimeStop stop(1000);
            Search::Options options;
            options.stop = &stop;
            const ModelSolveResult result = solve_best(compiled, options);
            if (result.status().solution != ModelSolutionStatus::Found)
                return false;
            // A heavily loaded machine may hit the limit before the proof.
            return result.status().end == Search::EndReason::Limit ||
                   result.solution().objective_value() == assignment_optimum;
        }
    } time_limit;

    /// Search options: parallel search proves the same optimum
    class Threads : public Test::Base {
    public:
        Threads() : Test::Base("Model::Guide::Threads") {}
        bool
        run() override {
            Model model;
            IntRefArray x = model.int_vars(5, 0, 9);
            post_assignment(model, x);
            const CompiledModel compiled = model.compile();
            Search::Options options;
            options.threads = 4;
            const ModelSolveResult result = solve_best(compiled, options);
            return result.status().solution == ModelSolutionStatus::Found &&
                   result.status().end == Search::EndReason::Exhausted &&
                   result.solution().objective_value() == assignment_optimum;
        }
    } threads;

    /// Search options: restart-based search on a root
    class Restarts : public Test::Base {
    public:
        Restarts() : Test::Base("Model::Guide::Restarts") {}
        bool
        run() override {
            Model model;
            IntRefArray x = model.int_vars(5, 0, 9);
            post_assignment(model, x);
            const CompiledModel compiled = model.compile();
            Search::Options options;
            options.cutoff = Search::Cutoff::luby(100);
            std::unique_ptr<ModelSpace> root = compiled.root();
            RBS<ModelSpace, BAB> search(root.get(), options);
            std::unique_ptr<ModelSpace> best;
            while (std::unique_ptr<ModelSpace> solution{search.next()})
                best = std::move(solution);
            return best != nullptr && search.end_reason() == Search::EndReason::Exhausted &&
                   best->objective_value() == assignment_optimum;
        }
    } restarts;

    /// Search options: LNS with a script searched by RBS, without the driver
    class Neighbourhood : public Test::Base {
    public:
        Neighbourhood() : Test::Base("Model::Guide::Neighbourhood") {}
        bool
        run() override {
            Model model;
            IntRefArray x = model.int_vars(5, 0, 9);
            post_assignment(model, x);
            restart_relax(model, x);
            const CompiledModel compiled = model.compile();
            Options options("ModelGuideNeighbourhood");
            options.relax(0.5);
            ModelScript root(options, compiled);
            Search::NodeStop stop(10000);
            Search::Options search_options;
            search_options.cutoff = Search::Cutoff::constant(50);
            search_options.stop = &stop;
            RBS<ModelScript, BAB> search(&root, search_options);
            std::unique_ptr<ModelScript> best;
            while (std::unique_ptr<ModelScript> solution{search.next()})
                best = std::move(solution);
            return best != nullptr && search.statistics().restart > 0;
        }
    } neighbourhood;

    /// Search options: LNS through the driver's restart and relax options
    class DriverNeighbourhood : public Test::Base {
    public:
        DriverNeighbourhood() : Test::Base("Model::Guide::DriverNeighbourhood") {}
        bool
        run() override {
            const std::string stem =
                (std::filesystem::temp_directory_path() /
                 ("gecode-model-guide-" + std::to_string(Test::ModelSupport::Inspector::identity(Model()))))
                    .string();
            const std::string out = stem + ".out";
            const std::string log = stem + ".log";
            ModelOptions options("ModelGuideNeighbourhood");
            options.solutions(0);
            options.restart(RESTART_LUBY);
            options.relax(0.5);
            options.node(10000);
            options.out_file(out.c_str());
            options.log_file(log.c_str());
            Model model;
            IntRefArray x = model.int_vars(5, 0, 9);
            post_assignment(model, x);
            restart_relax(model, x);
            run_model(options, std::move(model));
            std::ifstream file(log);
            const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
            file.close();
            (void)std::remove(out.c_str());
            (void)std::remove(log.c_str());
            if (!text.contains("restarts:") || text.contains("restarts:     0\n")) {
                Test::olog << "log:\n" << text;
                return false;
            }
            return true;
        }
    } driver_neighbourhood;

    /// Debugging: print a model and the model it compiles to
    class Print : public Test::Base {
    public:
        Print() : Test::Base("Model::Guide::Print") {}
        bool
        run() override {
            std::ostringstream out;
            Model model;
            IntRefArray x = model.int_vars(2, 0, 2);
            rel(model, x[0] == x[1]);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            const CompiledModel compiled = model.compile();
            print(out, model);
            out << compiled;
            return out.str().contains("linear") && out.str().contains("branch-int");
        }
    } print_model;

    /// Debugging: a model has the same solutions at O0 as by default
    class Direct : public Test::Base {
    public:
        Direct() : Test::Base("Model::Guide::Direct") {}
        bool
        run() override {
            Model model;
            IntRefArray x = model.int_vars(3, 0, 2);
            rel(model, x[0] != x[1]);
            rel(model, x[1] != x[2]);
            rel(model, x[0] == x[2]);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            const CompiledModel direct = model.compile(ModelCompileOptions(ModelCompileLevel::Direct));
            const CompiledModel basic = model.compile();
            return solution_count(direct) == 6 && solution_count(basic) == 6;
        }
    } direct;

    /// Debugging: a root that fails before search
    class RootStatus : public Test::Base {
    public:
        RootStatus() : Test::Base("Model::Guide::RootStatus") {}
        bool
        run() override {
            std::ostringstream out;
            Model model;
            IntRefArray x = model.int_vars(2, 0, 2);
            rel(model, x[0] + x[1] > 4);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            const CompiledModel compiled = model.compile();
            std::unique_ptr<ModelSpace> root = compiled.root();
            if (root->status() == SS_FAILED)
                out << "the model fails before search\n";
            const ModelSolveResult result = solve(compiled);
            return !out.str().empty() && result.status().solution == ModelSolutionStatus::None &&
                   result.status().end == Search::EndReason::Exhausted;
        }
    } root_status;

    /// Debugging: trace the domain changes of declared variables
    class Trace : public Test::Base {
    public:
        Trace() : Test::Base("Model::Guide::Trace") {}
        bool
        run() override {
            std::ostringstream out;
            Model model;
            IntRefArray x = model.int_vars(3, 0, 2);
            distinct(model, x);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            StdIntTracer tracer(out);
            trace(model, x, TE_PRUNE | TE_FIX, tracer);
            const ModelSolveResult result = solve(model.compile());
            return result.status().solution == ModelSolutionStatus::Found && !out.str().empty();
        }
    } trace_variables;

#if defined(GECODE_HAS_SET_VARS) && defined(GECODE_HAS_FLOAT_VARS)
    /// Printing models: the dump around aliasing that the guide shows
    /// (it counts only the variable families the build has)
    class DumpPass : public Test::Base {
    public:
        DumpPass() : Test::Base("Model::Guide::DumpPass") {}
        bool
        run() override {
            static const char expected[] = R"(
model before pass aliasing: 2 int, 0 bool, 0 float, 0 set, 2 operations
variables:
  i0..i1 in 0..2
operations:
  #0 linear [1*i0 -1*i1] == 0
  #1 branch-int [i0 i1] var=none val=min
objective: none
output: none
relax: none
model after pass aliasing: 1 int, 0 bool, 0 float, 0 set, 1 operations
variables:
  i0 in 0..2
operations:
  #0 branch-int [i0] var=none val=min
objective: none
output: none
relax: none
)";
            std::ostringstream out;
            Model model;
            IntRefArray x = model.int_vars(2, 0, 2);
            rel(model, x[0] == x[1]);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions options;
            model_dump_pass(options, "aliasing", out);
            CompiledModel compiled = model.compile(options);
            if (out.str() != expected + 1) {
                Test::olog << "dump:\n" << out.str();
                return false;
            }
            return !compiled.pass_names().empty();
        }
    } dump_pass;
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    /// Objectives: a float objective with a step finishes within the step
    class FloatStep : public Test::Base {
    public:
        FloatStep() : Test::Base("Model::Guide::FloatStep") {}
        bool
        run() override {
            Model model;
            FloatRef y = model.float_var(0.0, 1.0);
            branch(model, {y}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
            maximize(model, y, 0.01);
            // Without the step, the search crawls until this limit.
            Search::NodeStop stop(100000);
            Search::Options options;
            options.stop = &stop;
            const ModelSolveResult result = solve_best(model.compile(), options);
            return result.status().end == Search::EndReason::Exhausted &&
                   result.solution().float_objective_value().max() >= 0.99;
        }
    } float_step;

    /// Customizing the script: each solution lies apart from the last one
    class CustomScript : public Test::Base {
    public:
        CustomScript() : Test::Base("Model::Guide::CustomScript") {}
        bool
        run() override {
            const std::string stem =
                (std::filesystem::temp_directory_path() /
                 ("gecode-model-guide-" + std::to_string(Test::ModelSupport::Inspector::identity(Model()))))
                    .string();
            const std::string out = stem + ".out";
            const std::string log = stem + ".log";
            ModelOptions options("ModelGuideApart");
            options.solutions(0);
            options.out_file(out.c_str());
            options.log_file(log.c_str());
            Model model;
            IntRef n = model.int_var(0, 3);
            FloatRef x = model.float_var(0, 3);
            channel(model, n, x);
            branch(model, {n}, INT_VAR_NONE(), INT_VAL_MIN());
            // clang-format off
            // NOLINTBEGIN(modernize-use-equals-default)
            class Apart : public ModelScript {
                FloatRef x;
            public:
                Apart(const Options& o, const CompiledModel& m, const FloatRef& x0) : ModelScript(o, m), x(x0) {}
                Apart(Apart& other) : ModelScript(other), x(other.x) {}
                Gecode::Space* copy() override { return new Apart(*this); }
                void constrain(const Gecode::Space& best0) override {
                    ModelScript::constrain(best0);
                    const Apart& best = down_cast<const Apart&>(best0);
                    rel(*this, var(x) >= best.var(x).max() + 1);
                }
            };

            ModelScript::run<Apart, BAB>(options, std::move(model), x);
            // NOLINTEND(modernize-use-equals-default)
            // clang-format on
            std::ifstream file(log);
            const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
            file.close();
            (void)std::remove(out.c_str());
            (void)std::remove(log.c_str());
            return text.contains("solutions:    4");
        }
    } custom_script;
#endif

    /// Custom propagators and branchers: a brancher posted on the root
    class Brancher : public Test::Base {
    public:
        Brancher() : Test::Base("Model::Guide::Brancher") {}
        bool
        run() override {
            Model model;
            IntRefArray x = model.int_vars(3, 0, 2);
            distinct(model, x);
            branch(model, "brancher", {x}, [x](ModelBrancherContext& context) {
                branch(context.home(), context.var(x), INT_VAR_SIZE_MIN(), INT_VAL_MIN());
            });
            return solution_count(model.compile()) == 6;
        }
    } brancher;

} // namespace

// STATISTICS: test-model
