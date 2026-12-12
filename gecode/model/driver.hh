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

#ifndef GECODE_MODEL_DRIVER_HH
#define GECODE_MODEL_DRIVER_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/print.hh>
#include <gecode/driver.hh>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

namespace Gecode {

    /// \addtogroup TaskModelModelDriver
    /// @{

    /**
     * Driver options with model compilation settings. \c -model-print and
     * \c -model-dump-pass make run_model() inspect the model instead of
     * searching it.
     */
    template <class Base>
    class ModelDriverOptions : public Base {
        Driver::StringOption _model_optimization;
        Driver::StringValueOption _model_enable_passes;
        Driver::StringValueOption _model_disable_passes;
        Driver::IntOption _model_distinct_clique_min_size;
        Driver::BoolOption _model_print;
        Driver::StringValueOption _model_dump_pass;

        static std::vector<std::string>
        pass_names(const char* value) {
            std::vector<std::string> result;
            if (value == nullptr)
                return result;
            const std::string names(value);
            std::string::size_type begin = 0;
            for (;;) {
                const std::string::size_type end = names.find(',', begin);
                result.push_back(names.substr(begin, end - begin));
                if (end == std::string::npos)
                    return result;
                begin = end + 1;
            }
        }

    public:
        /**
         * Initialize options for the script \a name. The \a args go to the
         * \a Base constructor, such as the reader spec of InstanceOptions.
         */
        template <class... Args>
        explicit ModelDriverOptions(const char* name, Args&&... args)
            : Base(name, std::forward<Args>(args)...),
              _model_optimization("model-optimization", "model compilation optimization level",
                                  static_cast<int>(ModelCompileLevel::Basic)),
              _model_enable_passes("model-enable-passes", "comma-separated built-in model passes to enable"),
              _model_disable_passes("model-disable-passes", "comma-separated built-in model passes to disable"),
              _model_distinct_clique_min_size("model-distinct-clique-min-size",
                                              "minimum clique size for the distinct-clique pass", 3),
              _model_print("model-print", "print the compiled model instead of searching", false),
              _model_dump_pass("model-dump-pass", "print the model before and after this compile pass "
                                                  "instead of searching") {
            _model_optimization.add(static_cast<int>(ModelCompileLevel::Direct), "O0", "direct lowering");
            _model_optimization.add(static_cast<int>(ModelCompileLevel::Basic), "O1", "conservative optimization");
            _model_optimization.add(static_cast<int>(ModelCompileLevel::Advanced), "O2", "advanced optimization");
            _model_optimization.add(static_cast<int>(ModelCompileLevel::Full), "O3", "all validated built-in rewrites");
            this->add(_model_optimization);
            this->add(_model_enable_passes);
            this->add(_model_disable_passes);
            this->add(_model_distinct_clique_min_size);
            this->add(_model_print);
            this->add(_model_dump_pass);
        }
        /// Return the optimization level of \c -model-optimization
        ModelCompileLevel
        model_compile_level() const noexcept {
            return static_cast<ModelCompileLevel>(_model_optimization.value());
        }
        /// Set the optimization level to \a level
        void
        model_compile_level(ModelCompileLevel level) {
            _model_optimization.value(static_cast<int>(level));
        }
        /// Whether \c -model-print asks to print the compiled model.
        bool
        model_print() const noexcept {
            return _model_print.value();
        }
        /// The pass that \c -model-dump-pass names, or null without the option.
        const char*
        model_dump_key() const noexcept {
            return _model_dump_pass.value();
        }
        /// Whether the options ask for model inspection instead of search.
        bool
        model_inspection() const noexcept {
            return model_print() || model_dump_key() != nullptr;
        }
        /**
         * \brief Parse the options in \a argv
         *
         * Exits with an error message if model_compile_options() throws
         * ModelInvalidArgument.
         */
        void
        parse(int& argc, char* argv[]) {
            Base::parse(argc, argv);
            check_model_compile_options();
        }
        /// Parse as Base::parse_strict() does, then check as parse() does
        void
        parse_strict(int& argc, char* argv[]) {
            Base::parse_strict(argc, argv);
            check_model_compile_options();
        }
        /**
         * Return the compile options that these options select, without a
         * dump; inspect_model() adds the dump that \c -model-dump-pass names.
         * \exception ModelInvalidArgument if the pass selection, the clique
         * size or the dump pass is invalid.
         */
        ModelCompileOptions
        model_compile_options() const {
            ModelCompileOptions options;
            options.level = model_compile_level();
            options.enable_passes = pass_names(_model_enable_passes.value());
            options.disable_passes = pass_names(_model_disable_passes.value());
            // Negative sizes become 0, which model_set_distinct_clique_min_size() rejects.
            model_set_distinct_clique_min_size(
                options, static_cast<unsigned int>(std::max(_model_distinct_clique_min_size.value(), 0)));
            // Resolving the pipeline checks the options and writes nothing.
            ModelCompileOptions checked = options;
            if (model_dump_key() != nullptr)
                Gecode::model_dump_pass(checked, model_dump_key(), std::cout);
            (void)model_compile_pipeline(checked);
            return options;
        }

    private:
        /// Exit with an error message if model_compile_options() throws
        void
        check_model_compile_options() const {
            try {
                (void)model_compile_options();
            } catch (const ModelInvalidArgument& error) {
                std::cerr << "Invalid model compilation options: " << error.what() << '\n' << std::flush;
                std::exit(EXIT_FAILURE);
            }
        }
    };

    /// Options with model settings
    using ModelOptions = ModelDriverOptions<Options>;
    /// Options with a size and model settings
    using ModelSizeOptions = ModelDriverOptions<SizeOptions>;

    /// Whether restart search starts a new search after finding a solution.
    enum class ModelSolutionRestart {
        Restart, ///< Restart after a solution
        Continue ///< Continue the search after a solution
    };
    /// @}

    /// Implementation details of the Model script driver
    namespace ModelDriverDetail {

        /// Points a thread-local slot at a value for one scope; scopes nest.
        template <class T>
        class ScopedCurrent {
            T*& slot;
            T* previous;

        public:
            /// Point \a slot0 at \a value until destruction
            ScopedCurrent(T*& slot0, T& value) : slot(slot0), previous(slot0) {
                slot = &value;
            }
            /// Restore the previous value
            ~ScopedCurrent() {
                slot = previous;
            }
            /// Not copyable
            ScopedCurrent(const ScopedCurrent&) = delete;
            /// Not assignable
            ScopedCurrent& operator=(const ScopedCurrent&) = delete;
        };

        /// The model of the ModelScript under construction on this thread.
        inline thread_local const CompiledModel* constructed_model = nullptr;

        /// Makes a model current for one ModelScript construction.
        using Construction = ScopedCurrent<const CompiledModel>;

        /// Script adapter space; as for a native Script, it posts no tracer.
        class Space : public ModelSpace {
            static const CompiledModel&
            checked(const CompiledModel& model) {
                if (compiled_empty(model))
                    throw ModelInvalidState("run_model: empty compiled model");
                // NOLINTNEXTLINE(bugprone-return-const-ref-from-parameter): used only in the caller's expression
                return model;
            }
            static const CompiledModel&
            constructed() {
                assert(constructed_model != nullptr);
                return *constructed_model;
            }

        protected:
            /**
             * Create the variables of \a model and lower its operations as
             * \a lowering says, see ModelSpace(const CompiledModel&, ModelLowering).
             */
            explicit Space(const CompiledModel& model, ModelLowering lowering = ModelLowering::Now)
                : ModelSpace(checked(model), lowering) {}

        public:
            /// Reject \a model and \a options before the driver, which exits on errors.
            static void
            check_run(const CompiledModel& model, const Options& options) {
                (void)checked(model);
#ifdef GECODE_HAS_FLOAT_VARS
                check_float_step(model, options.step());
                check_float_rel_step(model, options.rel_step());
#else
                (void)options;
#endif
            }
            /// Create the space of the model that a Construction makes current.
            explicit Space(const Options& options) : Space(constructed(), ModelLowering::Deferred) {
#ifdef GECODE_HAS_FLOAT_VARS
                check_float_step(constructed(), options.step());
                // The default step 0 keeps the step the objective declares.
                if (options.step() > 0.0)
                    float_step(options.step());
                float_rel_step(options.rel_step());
#else
                (void)options;
#endif
                lower(constructed());
                finish_retention();
            }
            /// Constructor for cloning \a other
            // NOLINTNEXTLINE(modernize-use-equals-default)
            Space(Space& other) : ModelSpace(other) {}
        };

        /// The Script driver base of ModelScript
        using Base = Driver::ScriptBase<Space>;

        /// The model and run arguments of one ModelScript::run.
        template <class... Args>
        struct RunArguments {
            /// The compiled model
            const CompiledModel& model;
            /// The extra script constructor arguments
            std::tuple<const Args&...> args;
        };

        /**
         * The space type that ModelScript::run hands to the driver.
         *
         * The driver constructs it from the options alone, so the run makes
         * its arguments current on the calling thread; engines only clone.
         */
        template <class Script, class Opt, class... Args>
        class RunScript final : public Script {
            template <std::size_t... I>
            RunScript(const Opt& options, const RunArguments<Args...>& run, std::index_sequence<I...>)
                : Script(options, run.model, std::get<I>(run.args)...) {}
            static const RunArguments<Args...>&
            arguments() {
                assert(current != nullptr);
                return *current;
            }

        public:
            /// The arguments of the run in progress on this thread.
            static inline thread_local const RunArguments<Args...>* current = nullptr;
            /// Construct the script from \a options and the current arguments
            explicit RunScript(const Opt& options)
                : RunScript(options, arguments(), std::index_sequence_for<Args...>{}) {}
            /// Constructor for cloning \a other
            // NOLINTNEXTLINE(modernize-use-equals-default)
            RunScript(RunScript& other) : Script(other) {}
            /// Copy during cloning
            // Keep the return type of Script::copy, which may name the adapter Space.
            decltype(std::declval<Script&>().copy())
            copy() override {
                return new RunScript(*this);
            }
        };

    } // namespace ModelDriverDetail

    /// \addtogroup TaskModelModelDriver
    /// @{

    /**
     * Driver script for a compiled model; run_model() runs it directly.
     *
     * Subclass it, with a clone constructor and copy(), to customize a run,
     * or construct it directly and search it with any engine. Hooks:
     *  - constrain(best): call ModelScript::constrain(best) first; it posts
     *    the cut of a declared objective.
     *  - spoke(sc): ModelScript::spoke(sc) applies restart_relax(); recorded
     *    branchers stay, and branchers posted here run after them.
     *  - hub(hc) and print(out), as for a native Script.
     * Data held by reference is shared by all clones and must stay read-only.
     */
    class ModelScript : public ModelDriverDetail::Base {
        ModelSolutionRestart solution_restart;
        Rnd relax_random;
        double relax_probability;

        ModelScript(const ModelDriverDetail::Construction&, const Options& options,
                    ModelSolutionRestart solution_restart0)
            : ModelDriverDetail::Base(options), solution_restart(solution_restart0),
              relax_probability(options.relax()) {
            if (relax_probability > 0.0 && restart_relaxation().size() != 0)
                relax_random = options.rnd();
        }

    public:
        /// Compare as ModelSpace::compare(const Space&) does
        using ModelSpace::compare;
        /**
         * Create a script for \a model with the float steps, relaxation and
         * seed of \a options. \a solution_restart decides whether restart
         * search starts a new search after a solution.
         *
         * Throws ModelInvalidState for an empty compiled model, and
         * ModelInvalidArgument for float steps a float objective cannot use.
         */
        ModelScript(const Options& options, const CompiledModel& model,
                    ModelSolutionRestart solution_restart = ModelSolutionRestart::Restart)
            // The temporary lives until the delegated constructor finishes, so
            // the model stays current while the adapter space is built.
            : ModelScript(ModelDriverDetail::Construction(ModelDriverDetail::constructed_model, model), options,
                          solution_restart) {}
        /// Constructor for cloning \a other
        // NOLINTNEXTLINE(modernize-use-equals-default)
        ModelScript(ModelScript& other)
            : ModelDriverDetail::Base(other), solution_restart(other.solution_restart),
              relax_random(other.relax_random), relax_probability(other.relax_probability) {}
        /// Copy during cloning
        Gecode::Space*
        copy() override {
            return new ModelScript(*this);
        }
        /// Apply the restart relaxation in restart episodes after the first
        void
        spoke(SpokeContext& sc) override {
            if (!(relax_probability > 0.0) || sc.engine() != MetaEngine::Restart || sc.episode() == 0 ||
                sc.last() == nullptr)
                return;
            // Compilation lists each resolved variable once, even after alias
            // rewrites, so every variable gets one sampled choice.
            const IntVarArgs selected = restart_relaxation();
            if (selected.size() == 0)
                return;
            const ModelScript& last = down_cast<const ModelScript&>(*sc.last());
            const IntVarArgs incumbent = last.restart_relaxation();
            // A solution may leave variables unassigned; those stay relaxed.
            IntVarArgs current, values;
            for (int i = 0; i < selected.size(); i++)
                if (incumbent[i].assigned()) {
                    current << selected[i];
                    values << incumbent[i];
                }
            // Relaxation keeps one variable free, so it restricts nothing
            // unless at least two take part.
            if (current.size() < 2)
                return;
            Gecode::relax(*this, current, values, relax_random.split(sc), relax_probability);
            sc.coverage(SpokeCoverage::Partial);
        }
        /**
         * \brief Run the ModelSpace hub hook, except in portfolio search
         *
         * Continues after a solution for ModelSolutionRestart::Continue.
         */
        void
        hub(HubContext& hc) override {
            if (hc.engine() == MetaEngine::Portfolio)
                return;
            // The engine has constrained the hub by the last solution; the
            // default hook posts the no-goods.
            ModelSpace::hub(hc);
            if (hc.event() == MetaEvent::Solution && solution_restart == ModelSolutionRestart::Continue)
                hc.decision(MetaDecision::Continue);
        }
        /// Print the output declarations of the model to \a out
        void
        print(std::ostream& out) const override {
            render(out);
        }
        /// Print this solution and \a other to \a out, for Gist
        void
        compare(const Gecode::Space& other, std::ostream& out) const override {
            out << "first:\n";
            render(out);
            out << "\nsecond:\n";
            down_cast<const ModelScript&>(other).render(out);
        }
        /**
         * Run \a model with Script and Engine, as Script::run does.
         *
         * Every space the driver creates is Script(options, model, args...),
         * where Script derives from ModelScript. The arguments are passed by
         * reference and stay valid for the whole run, so a script may keep
         * references to them. Throws as run_model() does.
         */
        template <class Script, template <class> class Engine, class Opt, class... Args>
        static void run(const Opt& options, const CompiledModel& model, const Args&... args);
        /**
         * Compile \a model with model-aware \a options and run it as above, or
         * only inspect it (see inspect_model()).
         */
        template <class Script, template <class> class Engine, class Opt, class... Args>
        static void run(const Opt& options, Model model, const Args&... args);
    };

    /**
     * Compile \a model with \a options and write what the inspection options
     * ask for to the solution output stream of \a options, without search.
     *
     * With \c -model-dump-pass, compilation writes the model before and after
     * the named pass (see model_dump_pass()); with \c -model-print, the
     * compiled model follows (see print()). The text is for people, and its
     * format is unstable.
     */
    template <class Base>
    inline void
    inspect_model(const ModelDriverOptions<Base>& options, Model model) {
        std::ofstream file;
        std::ostream& out = ModelDriverDetail::Base::select_ostream(options.out_file(), file);
        ModelCompileOptions compile_options = options.model_compile_options();
        if (options.model_dump_key() != nullptr)
            model_dump_pass(compile_options, options.model_dump_key(), out);
        const CompiledModel compiled = std::move(model).compile(compile_options);
        if (options.model_print())
            Gecode::print(out, compiled);
    }

    template <class Script, template <class> class Engine, class Opt, class... Args>
    void
    ModelScript::run(const Opt& options, const CompiledModel& model, const Args&... args) {
        static_assert(std::is_base_of_v<ModelScript, Script>, "Script must derive from ModelScript");
        using Root = ModelDriverDetail::RunScript<Script, Opt, Args...>;
        using Arguments = ModelDriverDetail::RunArguments<Args...>;
        ModelDriverDetail::Space::check_run(model, options);
        const Arguments arguments{model, std::tie(args...)};
        const ModelDriverDetail::ScopedCurrent<const Arguments> scope(Root::current, arguments);
        ModelDriverDetail::Base::run<Root, Engine, Opt>(options);
    }

    template <class Script, template <class> class Engine, class Opt, class... Args>
    void
    ModelScript::run(const Opt& options, Model model, const Args&... args) {
        static_assert(std::is_base_of_v<ModelScript, Script>, "Script must derive from ModelScript");
        if (options.model_inspection()) {
            inspect_model(options, std::move(model));
            return;
        }
        run<Script, Engine>(options, std::move(model).compile(options.model_compile_options()), args...);
    }

    /**
     * Run \a model through the Script driver, with BAB for an objective and
     * DFS otherwise. A positive Options::step() replaces a declared float
     * step. Throws ModelInvalidState for an empty model and
     * ModelInvalidArgument for an invalid float step or relative step.
     */
    inline void
    run_model(const Options& options, const CompiledModel& model,
              ModelSolutionRestart solution_restart = ModelSolutionRestart::Restart) {
        if (model.has_objective())
            ModelScript::run<ModelScript, BAB>(options, model, solution_restart);
        else
            ModelScript::run<ModelScript, DFS>(options, model, solution_restart);
    }

    /**
     * Compile a model at the optimization selected by model-aware options and
     * run it, or only inspect it (see inspect_model()) when
     * ModelDriverOptions::model_inspection() holds.
     */
    template <class Base>
    inline void
    run_model(const ModelDriverOptions<Base>& options, Model model,
              ModelSolutionRestart solution_restart = ModelSolutionRestart::Restart) {
        if (options.model_inspection()) {
            inspect_model(options, std::move(model));
            return;
        }
        run_model(static_cast<const Options&>(options), std::move(model).compile(options.model_compile_options()),
                  solution_restart);
    }
    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
