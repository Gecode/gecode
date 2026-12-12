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
 * Driver tests: the Model driver adapter, printing, restarts, assets
 * and constrain.
 */

#include <gecode/model.hh>
#include <gecode/model/driver.hh>
#include <gecode/minimodel.hh>
#include <gecode/driver.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <cstdio>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <memory>
#include <limits>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::Inspector;

    /// Return the contents of the file at \a path
    std::string
    read_file(const std::string& path) {
        std::ifstream file(path);
        return std::string(std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>());
    }

    /// Temporary output and log files of one test, removed on destruction
    class DriverFiles {
        static std::string
        stem(const std::string& name) {
            return (std::filesystem::temp_directory_path() /
                    ("gecode-model-driver-" + name + "-" + std::to_string(Inspector::identity(Gecode::Model()))))
                .string();
        }

    public:
        const std::string out;
        const std::string log;
        explicit DriverFiles(const std::string& name) : out(stem(name) + ".out"), log(stem(name) + ".log") {}
        ~DriverFiles() {
            (void)std::remove(out.c_str());
            (void)std::remove(log.c_str());
        }
        DriverFiles(const DriverFiles&) = delete;
        DriverFiles& operator=(const DriverFiles&) = delete;
        /// Direct the solution output and the log of \a options to the files
        void
        attach(Gecode::Options& options) const {
            options.out_file(out.c_str());
            options.log_file(log.c_str());
        }
    };

    /// Pairwise disequalities over \a n variables, with a branching
    Gecode::Model
    disequality_clique(int n) {
        Gecode::Model model;
        const auto x = model.int_vars(n, 0, n);
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++)
                rel(model, x[i] != x[j]);
        branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
        return model;
    }

    class DriverAdapter : public Test::Base {
        static Gecode::Model
        satisfaction_model(const ModelOptions&) {
            Gecode::Model model;
            IntRef x = model.int_var(0, 2);
            branch(model, {x}, INT_VAR_NONE(), INT_VAL_MIN());
            output_text(model, "s=");
            output(model, x);
            return model;
        }
        static Gecode::Model
        optimization_model() {
            Gecode::Model model;
            IntRef x = model.int_var(0, 3);
            branch(model, {x}, INT_VAR_NONE(), INT_VAL_MAX());
            minimize(model, x);
            output_text(model, "o=");
            output(model, x);
            return model;
        }

    public:
        DriverAdapter() : Test::Base("Model::Runtime::Driver::Adapter") {}
        bool
        run() override {
            const DriverFiles files("adapter");
            ModelOptions satisfaction("ModelDriverSatisfaction");
            satisfaction.solutions(1);
            char program[] = "model-driver";
            char option[] = "-model-optimization";
            char level[] = "O0";
            char enable_option[] = "-model-enable-passes";
            char enabled[] = "cse,liveness,cse";
            char disable_option[] = "-model-disable-passes";
            char disabled[] = "aliasing";
            char threshold_option[] = "-model-distinct-clique-min-size";
            char threshold[] = "5";
            char* arguments[] = {program,  option,           level,    enable_option, enabled, disable_option,
                                 disabled, threshold_option, threshold};
            int argument_count = 9;
            satisfaction.parse(argument_count, arguments);
            const ModelCompileOptions driver_compile_options = satisfaction.model_compile_options();
            if (argument_count != 1 || satisfaction.model_compile_level() != ModelCompileLevel::Direct ||
                driver_compile_options.enable_passes != std::vector<std::string>({"cse", "liveness", "cse"}) ||
                driver_compile_options.disable_passes != std::vector<std::string>({"aliasing"}))
                return false;
            // The parsed minimum size shows as which cliques the pass merges:
            // 4 variables stay apart, 5 merge, where the default of 3 merges both.
            ModelCompileOptions with_cliques = driver_compile_options;
            with_cliques.enable_passes.emplace_back("distinct-clique");
            const ModelCompileReport four = disequality_clique(4).compile(with_cliques).report();
            const ModelCompileReport five = disequality_clique(5).compile(with_cliques).report();
            if (!check(four.lowered_operations == four.input_operations &&
                           five.lowered_operations < five.input_operations,
                       "the parsed distinct-clique minimum size is 5"))
                return false;
            // parse() exits on invalid options, so check the call it makes.
            ModelOptions negative("ModelDriverNegativeClique");
            char negative_threshold[] = "-1";
            char* negative_arguments[] = {program, threshold_option, negative_threshold};
            int negative_count = 3;
            negative.Gecode::Options::parse(negative_count, negative_arguments);
            try {
                (void)negative.model_compile_options();
                return check(false, "a negative distinct-clique minimum size is rejected");
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            files.attach(satisfaction);
            Gecode::Model satisfaction_instance = satisfaction_model(satisfaction);
            run_model(satisfaction, std::move(satisfaction_instance));
            const std::string satisfaction_output = read_file(files.out);
            if (!satisfaction_output.contains("s=0"))
                return false;

            Gecode::Options optimization("ModelDriverOptimization");
            optimization.solutions(0);
            optimization.print_last(true);
            files.attach(optimization);
            run_model(optimization, optimization_model().compile());
            const std::string optimization_output = read_file(files.out);
            if (!optimization_output.contains("o=0"))
                return false;

            Gecode::Options restart("ModelDriverRestart");
            restart.solutions(2);
            restart.restart(RESTART_CONSTANT);
            restart.restart_scale(100);
            restart.nogoods(true);
            files.attach(restart);
            Gecode::Model restart_model;
            IntRef value = restart_model.int_var(0, 2);
            branch(restart_model, {value}, INT_VAR_NONE(), INT_VAL_MIN());
            output_text(restart_model, "value=");
            output(restart_model, value);
            const CompiledModel restart_compiled = restart_model.compile();
            run_model(restart, restart_compiled);
            const std::string restarting_log = read_file(files.log);
            const std::string restarting_output = read_file(files.out);
            run_model(restart, restart_compiled, ModelSolutionRestart::Continue);
            const std::string continuing_log = read_file(files.log);
            const std::string continuing_output = read_file(files.out);
            if (!restarting_log.contains("restarts:     1") || !continuing_log.contains("restarts:     0") ||
                !restarting_log.contains("solutions:    2") || !continuing_log.contains("solutions:    2") ||
                !restarting_output.contains("value=0") || !restarting_output.contains("value=1") ||
                restarting_output != continuing_output)
                return false;

            const CompiledModel objective_compiled = optimization_model().compile();
            run_model(restart, objective_compiled);
            const std::string objective_restarting_log = read_file(files.log);
            const std::string objective_restarting_output = read_file(files.out);
            run_model(restart, objective_compiled, ModelSolutionRestart::Continue);
            const std::string objective_continuing_log = read_file(files.log);
            const std::string objective_continuing_output = read_file(files.out);
            return objective_restarting_log.contains("restarts:     1") &&
                   objective_continuing_log.contains("restarts:     0") &&
                   objective_restarting_output.contains("o=3") && objective_restarting_output.contains("o=2") &&
                   objective_restarting_output == objective_continuing_output;
        }
    } driver_adapter;

    /// The inspection flags compile, write the requested text and skip search.
    class DriverPrint : public Test::Base {
        static Gecode::Model
        model() {
            Gecode::Model m;
            const auto x = m.int_vars(2, 0, 2);
            rel(m, x[0] == x[1]);
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
            output_text(m, "solution=");
            output(m, x[0]);
            return m;
        }
        /// The entry point that runs the model.
        enum class Runner { RunModel, ModelScript };
        /// Run \a model with the flags \a flags and return the output written.
        static std::string
        inspect(std::vector<std::string> flags, const DriverFiles& files, Runner runner = Runner::RunModel) {
            ModelOptions options("ModelDriverPrint");
            std::vector<char*> arguments;
            char program[] = "model-driver";
            arguments.push_back(program);
            for (std::string& flag : flags)
                arguments.push_back(flag.data());
            int count = static_cast<int>(arguments.size());
            options.parse(count, arguments.data());
            options.out_file(files.out.c_str());
            if (runner == Runner::RunModel)
                run_model(options, model());
            else
                ModelScript::run<ModelScript, DFS>(options, model());
            return read_file(files.out);
        }

    public:
        DriverPrint() : Test::Base("Model::Runtime::Driver::Print") {}
        bool
        run() override {
            const DriverFiles files("print");
            const std::string printed = inspect({"-model-print", "-model-optimization", "O0"}, files);
            const std::string dumped = inspect({"-model-dump-pass", "aliasing"}, files);
            const std::string both = inspect({"-model-print", "-model-dump-pass", "aliasing"}, files);
            const std::string custom = inspect({"-model-print"}, files, Runner::ModelScript);
            if (!printed.starts_with("compiled model O0") || printed.contains("solution=0") ||
                !dumped.starts_with("model before pass aliasing") || !dumped.contains("model after pass aliasing") ||
                dumped.contains("compiled model") || dumped.contains("solution=0") ||
                !both.contains("model after pass aliasing") ||
                both.find("compiled model") < both.find("model after pass aliasing") ||
                !custom.starts_with("compiled model O1") || custom.contains("solution=0")) {
                olog << ind(2) << "printed:\n" << printed << "dumped:\n" << dumped;
                olog << "both:\n" << both << "custom:\n" << custom;
                return false;
            }
            // parse() exits on invalid options, so check the call it makes.
            ModelOptions invalid("ModelDriverPrint");
            char program[] = "model-driver";
            char flag[] = "-model-dump-pass";
            char key[] = "cse";
            char* arguments[] = {program, flag, key};
            int count = 3;
            invalid.Gecode::Options::parse(count, arguments);
            try {
                (void)invalid.model_compile_options();
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            return invalid.model_inspection() && !invalid.model_print();
        }
    } driver_print;

    class DriverRestartRelax : public Test::Base {
    public:
        DriverRestartRelax() : Test::Base("Model::Runtime::Driver::RestartRelax") {}
        bool
        run() override {
            Gecode::Model first;
            auto first_vars = first.int_vars(2, 0, 4);
            branch(first, first_vars, INT_VAR_NONE(), INT_VAL_MAX());
            minimize(first, first_vars[0] + first_vars[1]);
            output_text(first, "first=");
            output(first, first_vars[0]);
            output_text(first, ",");
            output(first, first_vars[1]);

            Gecode::Model second;
            auto second_vars = second.int_vars(2, 0, 4);
            branch(second, second_vars, INT_VAR_NONE(), INT_VAL_MAX());
            minimize(second, second_vars[0] + second_vars[1]);
            output_text(second, "second=");
            output(second, second_vars[0]);
            restart_relax(second, {second_vars[1], second_vars[0]});
            restart_relax(first, {first_vars[0], first_vars[1]});
            const CompiledModel compiled = first.compile(ModelCompileLevel::Full);
            const CompiledModel other = second.compile(ModelCompileLevel::Full);

            const DriverFiles files("relax");
            Gecode::Options options("ModelDriverRestartRelax");
            options.solutions(0);
            options.restart(RESTART_CONSTANT);
            options.restart_scale(2);
            options.seed(7);
            options.relax(0.7);
            options.node(100);
            options.threads(1);
            files.attach(options);
            run_model(options, compiled);
            const std::string initial = read_file(files.out);
            const std::string initial_log = read_file(files.log);
            run_model(options, other);
            run_model(options, compiled);
            const std::string repeated = read_file(files.out);
            const std::string repeated_log = read_file(files.log);
            const auto statistics = initial_log.find("solutions:");
            const auto repeated_statistics = repeated_log.find("solutions:");
            if (initial.empty() || initial != repeated || statistics == std::string::npos ||
                repeated_statistics == std::string::npos ||
                initial_log.substr(statistics) != repeated_log.substr(repeated_statistics) ||
                initial_log.contains("restarts:     0") || !initial_log.contains("restarts:"))
                return false;

            options.relax(0);
            options.node(0);
            run_model(options, compiled);
            const std::string complete = read_file(files.out);
            const std::string complete_log = read_file(files.log);
            return complete.contains("first=0,0") && complete_log.contains("restarts:");
        }
    } driver_restart_relax;

    /// Restart relaxation skips variables a solution leaves unassigned, and a
    /// relaxation that cannot restrict the search still proves optimality.
    class DriverRestartRelaxPartial : public Test::Base {
    public:
        DriverRestartRelaxPartial() : Test::Base("Model::Runtime::Driver::RestartRelaxPartial") {}
        bool
        run() override {
            const DriverFiles files("relax-partial");
            Gecode::Options options("ModelDriverRestartRelaxPartial");
            options.solutions(0);
            options.restart(RESTART_CONSTANT);
            options.restart_scale(2);
            options.seed(7);
            options.relax(0.7);
            options.threads(1);
            options.time(2000);
            files.attach(options);
            {
                // x[2] is never branched on, so solutions leave it unassigned.
                Gecode::Model model;
                auto x = model.int_vars(3, 0, 4);
                branch(model, {x[0], x[1]}, INT_VAR_NONE(), INT_VAL_MAX());
                minimize(model, x[0] + x[1]);
                restart_relax(model, x);
                run_model(options, model.compile(ModelCompileLevel::Full));
                const std::string log = read_file(files.log);
                if (!log.contains("solutions:") || log.contains("stopped") || log.contains("without exhausting"))
                    return false;
            }
            {
                // One relaxed variable is never fixed, so the episodes are
                // complete and the search proves optimality. Every solution
                // is optimal, and only search proves it.
                Gecode::Model model;
                auto x = model.int_vars(3, 0, 2);
                distinct(model, x);
                branch(model, x, INT_VAR_NONE(), INT_VAL_MAX());
                minimize(model, x[0] + x[1] + x[2]);
                restart_relax(model, {x[0]});
                run_model(options, model.compile(ModelCompileLevel::Full));
                const std::string log = read_file(files.log);
                if (!log.contains("solutions:") || log.contains("stopped") || log.contains("without exhausting"))
                    return false;
            }
            return true;
        }
    } driver_restart_relax_partial;

#ifdef GECODE_HAS_FLOAT_VARS

    class DriverFloatStep : public Test::Base {
        /// The model, whose objective declares \a step
        static Gecode::Model
        model(bool minimize_objective, FloatNum step = 0.0) {
            Gecode::Model result;
            FloatRef value = result.float_var(0.0, 2.0);
            branch(result, std::vector<FloatRef>{value}, FLOAT_VAR_NONE(),
                   minimize_objective ? FLOAT_VAL_SPLIT_MAX() : FLOAT_VAL_SPLIT_MIN());
            if (minimize_objective)
                minimize(result, value, step);
            else
                maximize(result, value, step);
            ModelDependencies dependencies;
            dependencies.floats = {value};
            output_callback(result, "float-step", dependencies, [](ModelOutputContext& context) {
                context.stream() << "value=" << context.float_value(0).med() << '\n';
            });
            return result;
        }
        static std::vector<double>
        values(const std::string& path) {
            std::ifstream file(path);
            std::vector<double> result;
            std::string line;
            while (std::getline(file, line))
                if (line.starts_with("value="))
                    result.push_back(std::stod(line.substr(6)));
            return result;
        }
        /// Return the gain between the first two solutions run_model() writes
        /// to \a files with option \a step, or 0 without two solutions.
        static double
        improvement(const CompiledModel& compiled, double step, const DriverFiles& files, bool minimize_objective) {
            Gecode::Options options("ModelDriverFloatStep");
            options.solutions(2);
            options.step(step);
            options.out_file(files.out.c_str());
            run_model(options, compiled);
            const std::vector<double> found = values(files.out);
            if (found.size() != 2)
                return 0.0;
            return minimize_objective ? found[0] - found[1] : found[1] - found[0];
        }

    public:
        DriverFloatStep() : Test::Base("Model::Runtime::Driver::FloatStep") {}
        bool
        run() override {
            const DriverFiles files("float-step");
            for (bool minimize_objective : {false, true}) {
                const CompiledModel compiled = model(minimize_objective).compile();
                double previous_improvement = 0.0;
                for (double step : {0.25, 0.75}) {
                    const double gain = improvement(compiled, step, files, minimize_objective);
                    if (gain < step - 0.01 || gain <= previous_improvement + 0.01)
                        return false;
                    previous_improvement = gain;
                }
                // The default -step 0 keeps the declared step; a positive one replaces it.
                const CompiledModel declared = model(minimize_objective, 0.75).compile();
                const double kept = improvement(declared, 0.0, files, minimize_objective);
                const double replaced = improvement(declared, 0.25, files, minimize_objective);
                if (kept < 0.74 || replaced < 0.24 || replaced > 0.5)
                    return false;
                for (double invalid :
                     {-1.0, std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()}) {
                    Gecode::Options options("ModelDriverFloatStep");
                    options.step(invalid);
                    try {
                        run_model(options, compiled);
                        return false;
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                }
            }
            return true;
        }
    } driver_float_step;
#endif

    /// Returns the search statistics of a driver log, without runtime and propagations.
    std::string
    driver_search_summary(const std::string& log) {
        std::istringstream lines(log);
        std::string result;
        std::string line;
        while (std::getline(lines, line))
            for (const char* key : {"solutions:", "nodes:", "failures:", "restarts:", "no-goods:", "peak depth:"})
                if (line.contains(key))
                    result += line + '\n';
        return result;
    }

    /// A ModelScript subclass constrains the next solution as a native Script does.
    class DriverConstrain : public Test::Base {
        /// The handles that the cut reads.
        struct Pair {
            IntRef x;
            IntRef y;
        };

        static Gecode::Model
        model(Pair& pair, bool maximize_y) {
            Gecode::Model result;
            auto v = result.int_vars(2, 0, 9);
            pair = {v[0], v[1]};
            branch(result, v, INT_VAR_NONE(), INT_VAL_MIN());
            if (maximize_y)
                maximize(result, v[1]);
            output_text(result, "x=");
            output(result, v[0]);
            output_text(result, " y=");
            output(result, v[1]);
            output_text(result, "\n");
            return result;
        }

        /// Requires the next solution to move right by two or up by three.
        class CutScript : public ModelScript {
            Pair pair;

        public:
            CutScript(const Gecode::Options& options, const CompiledModel& compiled, const Pair& pair0)
                : ModelScript(options, compiled), pair(pair0) {}
            // NOLINTNEXTLINE(modernize-use-equals-default)
            CutScript(CutScript& other) : ModelScript(other), pair(other.pair) {}
            Gecode::Space*
            copy() override {
                return new CutScript(*this);
            }
            void
            constrain(const Gecode::Space& best0) override {
                ModelScript::constrain(best0);
                const CutScript& best = down_cast<const CutScript&>(best0);
                rel(*this, (var(pair.x) >= best.var(pair.x).val() + 2) || (var(pair.y) >= best.var(pair.y).val() + 3));
            }
        };

        /// The native script with the same variables, branching, cut and output; subclasses copy.
        template <class Script>
        class NativeCut : public Script {
        protected:
            IntVarArray v;

        public:
            explicit NativeCut(const Gecode::Options& options) : Script(options), v(*this, 2, 0, 9) {
                branch(*this, v, INT_VAR_NONE(), INT_VAL_MIN());
            }
            NativeCut(NativeCut& other) : Script(other) {
                v.update(*this, other.v);
            }
            void
            constrain(const Gecode::Space& best0) override {
                Script::constrain(best0);
                const NativeCut& best = down_cast<const NativeCut&>(best0);
                rel(*this, (v[0] >= best.v[0].val() + 2) || (v[1] >= best.v[1].val() + 3));
            }
            void
            print(std::ostream& out) const override {
                out << "x=" << v[0] << " y=" << v[1] << '\n';
            }
        };

        class NativeSatisfyCut : public NativeCut<Gecode::Script> {
        public:
            explicit NativeSatisfyCut(const Gecode::Options& options) : NativeCut(options) {}
            // NOLINTNEXTLINE(modernize-use-equals-default)
            NativeSatisfyCut(NativeSatisfyCut& other) : NativeCut(other) {}
            Gecode::Space*
            copy() override {
                return new NativeSatisfyCut(*this);
            }
        };

        class NativeMaximizeCut : public NativeCut<IntMaximizeScript> {
        public:
            explicit NativeMaximizeCut(const Gecode::Options& options) : NativeCut(options) {}
            // NOLINTNEXTLINE(modernize-use-equals-default)
            NativeMaximizeCut(NativeMaximizeCut& other) : NativeCut(other) {}
            Gecode::Space*
            copy() override {
                return new NativeMaximizeCut(*this);
            }
            IntVar
            cost() const override {
                return v[1];
            }
        };

        /// Whether the model and native runs print the same solutions and statistics.
        template <class Native>
        static bool
        agrees(Gecode::Options& options, bool maximize_y, const DriverFiles& files) {
            Pair pair;
            Gecode::Model instance = model(pair, maximize_y);
            ModelScript::run<CutScript, BAB>(options, instance.compile(), pair);
            const std::string model_output = read_file(files.out);
            const std::string model_summary = driver_search_summary(read_file(files.log));
            Gecode::Script::run<Native, BAB, Gecode::Options>(options);
            const std::string native_output = read_file(files.out);
            const std::string native_summary = driver_search_summary(read_file(files.log));
            if (model_output == native_output && model_summary == native_summary)
                return true;
            olog << ind(2) << "model:\n"
                 << model_output << model_summary << "native:\n"
                 << native_output << native_summary;
            return false;
        }

    public:
        DriverConstrain() : Test::Base("Model::Runtime::Driver::Constrain") {}
        bool
        run() override {
            const DriverFiles files("constrain");
            Gecode::Options options("ModelDriverConstrain");
            options.solutions(0);
            files.attach(options);
            bool ok =
                agrees<NativeSatisfyCut>(options, false, files) && read_file(files.log).contains("solutions:    20") &&
                agrees<NativeMaximizeCut>(options, true, files) && read_file(files.log).contains("solutions:    4");
            options.restart(RESTART_CONSTANT);
            options.restart_scale(2);
            ok = ok && agrees<NativeSatisfyCut>(options, false, files) &&
                 !read_file(files.log).contains("restarts:     0");
            options.restart(RESTART_NONE);
            options.mode(SM_TIME);
            options.samples(2);
            options.iterations(1);
            if (ok) {
                Pair pair;
                Gecode::Model instance = model(pair, false);
                ModelScript::run<CutScript, BAB>(options, instance.compile(), pair);
                ok = read_file(files.log).contains("runtime:");
            }
            return ok;
        }
    } driver_constrain;

    /// A ModelScript subclass posts asset-specific branching as a native Script does.
    class DriverAssetSetup : public Test::Base {
        /// Options with a setting that the asset setup reads.
        class AssetOptions : public ModelOptions {
        public:
            unsigned int first_maximal_asset = 0;
            explicit AssetOptions(const char* name) : ModelOptions(name) {}
        };

        /// Branches on the values in increasing or decreasing order, by asset.
        static void
        branch_asset(Gecode::Space& home, const IntVarArgs& x, const SpokeContext& sc, const AssetOptions& options) {
            if (sc.engine() != MetaEngine::Portfolio)
                return;
            if (sc.asset() == options.first_maximal_asset)
                branch(home, x, INT_VAR_NONE(), INT_VAL_MAX());
            else
                branch(home, x, INT_VAR_NONE(), INT_VAL_MIN());
        }

        class AssetScript : public ModelScript {
            const AssetOptions& options;
            const IntRefArray& cells;

        public:
            AssetScript(const AssetOptions& options0, const CompiledModel& compiled, const IntRefArray& cells0)
                : ModelScript(options0, compiled), options(options0), cells(cells0) {}
            // NOLINTNEXTLINE(modernize-use-equals-default)
            AssetScript(AssetScript& other) : ModelScript(other), options(other.options), cells(other.cells) {}
            Gecode::Space*
            copy() override {
                return new AssetScript(*this);
            }
            void
            spoke(SpokeContext& sc) override {
                ModelScript::spoke(sc);
                IntVarArgs x(static_cast<int>(cells.size()));
                for (std::size_t i = 0; i < cells.size(); i++)
                    x[static_cast<int>(i)] = var(cells[i]);
                branch_asset(*this, x, sc, options);
            }
        };

        class NativeAsset : public Gecode::Script {
            const AssetOptions& options;
            IntVarArray v;

        public:
            explicit NativeAsset(const AssetOptions& options0)
                : Script(options0), options(options0), v(*this, 3, 0, 2) {
                distinct(*this, v);
            }
            NativeAsset(NativeAsset& other) : Script(other), options(other.options) {
                v.update(*this, other.v);
            }
            Gecode::Space*
            copy() override {
                return new NativeAsset(*this);
            }
            void
            spoke(SpokeContext& sc) override {
                branch_asset(*this, v, sc, options);
            }
            void
            print(std::ostream& out) const override {
                out << "v=" << v[0] << ' ' << v[1] << ' ' << v[2] << '\n';
            }
        };

    public:
        DriverAssetSetup() : Test::Base("Model::Runtime::Driver::AssetSetup") {}
        bool
        run() override {
            const DriverFiles files("asset");
            Gecode::Model model;
            IntRefArray cells = model.int_vars(3, 0, 2);
            distinct(model, cells);
            output_text(model, "v=");
            output(model, cells[0]);
            output_text(model, " ");
            output(model, cells[1]);
            output_text(model, " ");
            output(model, cells[2]);
            output_text(model, "\n");
            bool ok = true;
            for (unsigned int first_maximal_asset : {0U, 1U}) {
                AssetOptions options("ModelDriverAssetSetup");
                options.first_maximal_asset = first_maximal_asset;
                options.solutions(1);
                options.assets(2);
                options.threads(1);
                files.attach(options);
                ModelScript::run<AssetScript, DFS>(options, model, cells);
                const std::string model_output = read_file(files.out);
                const std::string model_summary = driver_search_summary(read_file(files.log));
                Gecode::Script::run<NativeAsset, DFS, AssetOptions>(options);
                const std::string native_output = read_file(files.out);
                const std::string native_summary = driver_search_summary(read_file(files.log));
                if (model_output != native_output || model_summary != native_summary || model_output.contains('[') ||
                    !model_summary.contains("solutions:    1")) {
                    olog << ind(2) << "model:\n"
                         << model_output << model_summary << "native:\n"
                         << native_output << native_summary;
                    return false;
                }
            }
            return true;
        }
    } driver_asset_setup;

    /// A ModelScript subclass relaxes restarts from the incumbent as a native Script does.
    class DriverRestartSpoke : public Test::Base {
        static constexpr int items = 10;
        static constexpr int capacity = 20;
        static constexpr unsigned int restart_scale = 8;
        static constexpr unsigned int node_limit = 600;

        static IntArgs
        weights() {
            IntArgs w(items);
            for (int i = 0; i < items; i++)
                w[i] = 2 + ((7 * i + 3) % 9);
            return w;
        }
        static IntArgs
        values() {
            IntArgs v(items);
            for (int i = 0; i < items; i++)
                v[i] = 1 + ((5 * i + 2) % 11);
            return v;
        }

        /// The handles that the spoke reads.
        struct Knapsack {
            BoolRefArray take;
            IntRef value;
        };

        static Gecode::Model
        model(Knapsack& knapsack) {
            Gecode::Model result;
            knapsack.take = result.bool_vars(items);
            knapsack.value = result.int_var(0, 1000);
            linear(result, weights(), knapsack.take, IRT_LQ, capacity);
            linear(result, values(), knapsack.take, IRT_EQ, knapsack.value);
            branch(result, knapsack.take, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            maximize(result, knapsack.value);
            output_text(result, "value=");
            output(result, knapsack.value);
            output_text(result, "\n");
            return result;
        }

        /// On a restart with an incumbent, relaxes each item choice with probability \a p and fixes the rest.
        template <class Script>
        static void
        relax_taken(Script& home, const Rnd& rnd, double p, SpokeContext& sc) {
            if (sc.engine() != MetaEngine::Restart || sc.last() == nullptr)
                return;
            const Script& incumbent = down_cast<const Script&>(*sc.last());
            relax(home, home.taken(), incumbent.taken(), rnd.split(sc), p);
            sc.coverage(SpokeCoverage::Partial);
        }

        class RelaxScript : public ModelScript {
            const Knapsack& knapsack;
            Rnd rnd;
            double p;

        public:
            RelaxScript(const Gecode::Options& options, const CompiledModel& compiled, const Knapsack& knapsack0)
                : ModelScript(options, compiled), knapsack(knapsack0), rnd(options.rnd()), p(options.relax()) {}
            // NOLINTNEXTLINE(modernize-use-equals-default)
            RelaxScript(RelaxScript& other)
                : ModelScript(other), knapsack(other.knapsack), rnd(other.rnd), p(other.p) {}
            Gecode::Space*
            copy() override {
                return new RelaxScript(*this);
            }
            void
            spoke(SpokeContext& sc) override {
                ModelScript::spoke(sc);
                relax_taken(*this, rnd, p, sc);
            }
            BoolVarArgs
            taken() const {
                return var(knapsack.take);
            }
            int
            value() const {
                return var(knapsack.value).val();
            }
        };

        class NativeRelax : public IntMaximizeScript {
            BoolVarArray take;
            IntVar total;
            Rnd rnd;
            double p;

        public:
            explicit NativeRelax(const Gecode::Options& options)
                : IntMaximizeScript(options), take(*this, items, 0, 1), total(*this, 0, 1000), rnd(options.rnd()),
                  p(options.relax()) {
                linear(*this, weights(), take, IRT_LQ, capacity);
                linear(*this, values(), take, IRT_EQ, total);
                branch(*this, take, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            }
            NativeRelax(NativeRelax& other) : IntMaximizeScript(other), rnd(other.rnd), p(other.p) {
                take.update(*this, other.take);
                total.update(*this, other.total);
            }
            Gecode::Space*
            copy() override {
                return new NativeRelax(*this);
            }
            IntVar
            cost() const override {
                return total;
            }
            void
            spoke(SpokeContext& sc) override {
                relax_taken(*this, rnd, p, sc);
            }
            BoolVarArgs
            taken() const {
                return take;
            }
            void
            print(std::ostream& out) const override {
                out << "value=" << total << '\n';
            }
            int
            value() const {
                return total.val();
            }
        };

        /// The solutions and search shape of a run.
        struct Shape {
            std::vector<int> values;
            unsigned long int nodes = 0;
            unsigned long int failures = 0;
            unsigned long int restarts = 0;
            bool operator==(const Shape&) const = default;
        };

        /// Searches \a root with native restart-based BAB under a node limit.
        template <class Script>
        static Shape
        search_rbs(Script& root) {
            Search::Options so;
            so.cutoff = Search::Cutoff::constant(restart_scale);
            const std::unique_ptr<Search::Stop> stop(Search::Stop::node(node_limit));
            so.stop = stop.get();
            RBS<Script, BAB> engine(&root, so);
            Shape shape;
            while (const std::unique_ptr<Script> solution{engine.next()})
                shape.values.push_back(solution->value());
            const Search::Statistics statistics = engine.statistics();
            shape.nodes = statistics.node;
            shape.failures = statistics.fail;
            shape.restarts = statistics.restart;
            return shape;
        }

        static void
        log_shape(const char* label, const Shape& shape) {
            olog << ind(2) << label << ": nodes=" << shape.nodes << " failures=" << shape.failures
                 << " restarts=" << shape.restarts << " values=";
            for (int v : shape.values)
                olog << v << ' ';
            olog << '\n';
        }

        /// Whether direct RBS searches of both scripts, without a driver run, agree.
        static bool
        direct_agrees(const Gecode::Options& options, const CompiledModel& compiled, const Knapsack& knapsack) {
            RelaxScript model_root(options, compiled, knapsack);
            NativeRelax native_root(options);
            const Shape model_shape = search_rbs(model_root);
            const Shape native_shape = search_rbs(native_root);
            if (model_shape == native_shape && model_shape.restarts > 0 && model_shape.values.size() > 1)
                return true;
            log_shape("model", model_shape);
            log_shape("native", native_shape);
            return false;
        }

    public:
        DriverRestartSpoke() : Test::Base("Model::Runtime::Driver::RestartSpoke") {}
        bool
        run() override {
            Knapsack knapsack;
            const CompiledModel compiled = model(knapsack).compile();
            Gecode::Options options("ModelDriverRestartSpoke");
            options.relax(0.5);
            options.seed(3);
            return direct_agrees(options, compiled, knapsack);
        }
    } driver_restart_spoke;

}} // namespace Test::Model

// STATISTICS: test-model-runtime
