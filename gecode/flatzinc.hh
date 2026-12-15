/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Contributing authors:
 *     Gabriel Hjort Blindell <gabriel.hjort.blindell@gmail.com>
 *
 *  Copyright:
 *     Guido Tack, 2007-2012
 *     Gabriel Hjort Blindell, 2012
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment:
 *     http://www.gecode.dev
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
 *
 */

#ifndef GECODE_FLATZINC_HH
#define GECODE_FLATZINC_HH

#include <exception>
#include <iostream>
#include <string>
#include <vector>

#include <gecode/kernel.hh>
#include <gecode/int.hh>
#ifdef GECODE_HAS_SET_VARS
#include <gecode/set.hh>
#endif
#ifdef GECODE_HAS_FLOAT_VARS
#include <gecode/float.hh>
#endif

/*
 * Support for DLLs under Windows
 *
 */

#if !defined(GECODE_STATIC_LIBS) && (defined(__CYGWIN__) || defined(__MINGW32__) || defined(_MSC_VER))

#ifdef GECODE_BUILD_FLATZINC
#define GECODE_FLATZINC_EXPORT __declspec(dllexport)
#else
#define GECODE_FLATZINC_EXPORT __declspec(dllimport)
#endif

#else

#ifdef GECODE_GCC_HAS_CLASS_VISIBILITY

#define GECODE_FLATZINC_EXPORT __attribute__((visibility("default")))

#else

#define GECODE_FLATZINC_EXPORT

#endif
#endif

#include <gecode/driver.hh>

#include <gecode/model/core.hh>

#include <gecode/flatzinc/conexpr.hh>
#include <gecode/flatzinc/ast.hh>
#include <gecode/flatzinc/varspec.hh>

/**
 * \namespace Gecode::FlatZinc
 * \brief Interpreter for the %FlatZinc language
 *
 * The Gecode::FlatZinc namespace contains all functionality required
 * to parse and solve constraint models written in the %FlatZinc language.
 *
 */

namespace Gecode::FlatZinc {

    /**
     * \brief Output support class for %FlatZinc interpreter
     *
     */
    class GECODE_FLATZINC_EXPORT Printer {
    private:
        /// Names of integer variables
        std::vector<std::string> iv_names;
        /// Names of Boolean variables
        std::vector<std::string> bv_names;
#ifdef GECODE_HAS_FLOAT_VARS
        /// Names of float variables
        std::vector<std::string> fv_names;
#endif
#ifdef GECODE_HAS_SET_VARS
        /// Names of set variables
        std::vector<std::string> sv_names;
#endif
        AST::Array* _output;

    public:
        Printer() : _output(nullptr) {}
        void init(AST::Array* output);

        /// The parsed output items, or nullptr before init()
        const AST::Array*
        output() const {
            return _output;
        }

        ~Printer();

        void add_int_var_name(const std::string& n);
        const std::string&
        int_var_name(int i) const {
            return iv_names[i];
        }
        void add_bool_var_name(const std::string& n);
        const std::string&
        bool_var_name(int i) const {
            return bv_names[i];
        }
#ifdef GECODE_HAS_FLOAT_VARS
        void add_float_var_name(const std::string& n);
        const std::string&
        float_var_name(int i) const {
            return fv_names[i];
        }
#endif
#ifdef GECODE_HAS_SET_VARS
        void add_set_var_name(const std::string& n);
        const std::string&
        set_var_name(int i) const {
            return sv_names[i];
        }
#endif

        Printer(const Printer&) = delete;
        Printer& operator=(const Printer&) = delete;
    };

    /**
     * \brief %Options for running %FlatZinc models
     *
     */
    class FlatZincOptions : public Gecode::BaseOptions {
    protected:
        /// \name Search options
        //@{
        Gecode::Driver::IntOption _solutions;            ///< How many solutions
        Gecode::Driver::BoolOption _all_solutions;       ///< Return all solutions
        Gecode::Driver::DoubleOption _threads;           ///< How many threads to use
        Gecode::Driver::BoolOption _free;                ///< Use free search
        Gecode::Driver::DoubleOption _decay;             ///< Decay option
        Gecode::Driver::UnsignedIntOption _c_d;          ///< Copy recomputation distance
        Gecode::Driver::UnsignedIntOption _a_d;          ///< Adaptive recomputation distance
        Gecode::Driver::UnsignedLongLongIntOption _node; ///< Cutoff for number of nodes
        Gecode::Driver::UnsignedLongLongIntOption _fail; ///< Cutoff for number of failures
        Gecode::Driver::DoubleOption _time;              ///< Cutoff for time
        Gecode::Driver::DoubleOption _time_limit; ///< Cutoff for time (for compatibility with flatzinc command line)
        Gecode::Driver::RandomOption _seed;       ///< Random seed or state
        Gecode::Driver::EnumOption<RestartMode> _restart;   ///< Restart method option
        Gecode::Driver::DoubleOption _r_base;               ///< Restart base
        Gecode::Driver::UnsignedIntOption _r_scale;         ///< Restart scale factor
        Gecode::Driver::UnsignedLongLongIntOption _r_limit; ///< Cutoff for number of restarts
        Gecode::Driver::BoolOption _nogoods;                ///< Whether to use no-goods
        Gecode::Driver::UnsignedIntOption _nogoods_limit;   ///< Depth limit for extracting no-goods
        Gecode::Driver::BoolOption _interrupt;              ///< Whether to catch SIGINT
        Gecode::Driver::DoubleOption _step;                 ///< Step option
        Gecode::Driver::DoubleOption _rel_step;             ///< Relative step option
        //@}

        /// \name Execution options
        //@{
        Gecode::Driver::EnumOption<Gecode::ScriptMode> _mode;      ///< Script mode to run
        Gecode::Driver::BoolOption _stat;                          ///< Emit statistics
        Gecode::Driver::StringValueOption _output;                 ///< Output file
        Gecode::Driver::StringOption _model_optimization;          ///< Model level
        Gecode::Driver::StringValueOption _model_enable_passes;    ///< Passes to enable
        Gecode::Driver::StringValueOption _model_disable_passes;   ///< Passes to disable
        Gecode::Driver::IntOption _model_distinct_clique_min_size; ///< Clique threshold
        Gecode::Driver::BoolOption _model_pipeline;                ///< Print pipeline

#ifdef GECODE_HAS_CPPROFILER
        Gecode::Driver::ProfilerOption _profiler; ///< Use this execution id for the CP-profiler
#endif

        //@}
    public:
        /// Constructor
        FlatZincOptions(const char* s)
            : Gecode::BaseOptions(s), _solutions("n", "number of solutions (0 = all, negative = one/best)", -1),
              _all_solutions("a", "return all solutions (equal to -n 0)"),
              _threads("p", "number of threads (0 = #processing units)", Gecode::Search::Config::threads),
              _free("f", "free search (accepted; search annotations are still followed)"),
              _decay("decay", "decay factor", 0.99),
              _c_d("c-d", "recomputation commit distance", Gecode::Search::Config::c_d),
              _a_d("a-d", "recomputation adaption distance", Gecode::Search::Config::a_d),
              _node("node", "node cutoff (0 = none, solution mode)"),
              _fail("fail", "failure cutoff (0 = none, solution mode)"),
              _time("time", "time (in ms) cutoff (0 = none, solution mode)"),
              _time_limit("t", "time (in ms) cutoff (0 = none, solution mode)"), _seed("r", "random seed", 0),
              _restart("restart", "restart sequence type", RESTART_NONE),
              _r_base("restart-base", "base for geometric restart sequence", 1.5),
              _r_scale("restart-scale", "scale factor for restart sequence", 250),
              _r_limit("restart-limit", "restart cutoff (0 = none, solution mode)"),
              _nogoods("nogoods", "whether to use no-goods from restarts", false),
              _nogoods_limit("nogoods-limit", "depth limit for no-good extraction", Search::Config::nogoods_limit),
              _interrupt("interrupt", "whether to catch Ctrl-C (true) or not (false)", true),
              _step("step", "step distance for float optimization", 0.0),
              _rel_step("rel-step", "step for float optimization relative to the objective (0 = none)", 0.0),
              _mode("mode", "how to execute script (stat also emits statistics, as -s)", Gecode::SM_SOLUTION),
              _stat("s", "emit statistics"), _output("o", "file to send output to"),
              _model_optimization("model-optimization", "model compilation optimization level", 1),
              _model_enable_passes("model-enable-passes", "comma-separated built-in model passes to enable"),
              _model_disable_passes("model-disable-passes", "comma-separated built-in model passes to disable"),
              _model_distinct_clique_min_size("model-distinct-clique-min-size",
                                              "minimum clique size for the distinct-clique pass", 3),
              _model_pipeline("model-pipeline", "print the effective model pipeline", false)

#ifdef GECODE_HAS_CPPROFILER
              ,
              _profiler("cp-profiler", "use this execution id and port (comma separated) with CP-profiler")
#endif
        {
            _mode.add(Gecode::SM_SOLUTION, "solution");
            _mode.add(Gecode::SM_STATISTICS, "stat");
            _mode.add(Gecode::SM_GIST, "gist");
            _restart.add(RESTART_NONE, "none");
            _restart.add(RESTART_CONSTANT, "constant");
            _restart.add(RESTART_LINEAR, "linear");
            _restart.add(RESTART_LUBY, "luby");
            _restart.add(RESTART_GEOMETRIC, "geometric");
            _model_optimization.add(0, "O0", "direct lowering");
            _model_optimization.add(1, "O1", "conservative optimization");
            _model_optimization.add(2, "O2", "advanced optimization");
            _model_optimization.add(3, "O3", "all validated built-in rewrites");

            add(_solutions);
            add(_threads);
            add(_c_d);
            add(_a_d);
            add(_all_solutions);
            add(_free);
            add(_decay);
            add(_node);
            add(_fail);
            add(_time);
            add(_time_limit);
            add(_interrupt);
            add(_seed);
            add(_step);
            add(_rel_step);
            add(_restart);
            add(_r_base);
            add(_r_scale);
            add(_r_limit);
            add(_nogoods);
            add(_nogoods_limit);
            add(_mode);
            add(_stat);
            add(_output);
            add(_model_optimization);
            add(_model_enable_passes);
            add(_model_disable_passes);
            add(_model_distinct_clique_min_size);
            add(_model_pipeline);
#ifdef GECODE_HAS_CPPROFILER
            add(_profiler);
#endif
        }

        void
        parse(int& argc, char* argv[]) {
            Gecode::BaseOptions::parse(argc, argv);
            if (_all_solutions.value() && _solutions.value() < 0) {
                _solutions.value(0);
            }
            if (_time_limit.value()) {
                _time.value(_time_limit.value());
            }
            if (_stat.value() && (mode() == Gecode::SM_SOLUTION))
                _mode.value(Gecode::SM_STATISTICS);
        }

        void
        help() override {
            std::cerr << "Gecode FlatZinc interpreter" << '\n'
                      << " - FlatZinc text interface" << '\n'
                      << '\n'
                      << std::flush;
            Gecode::BaseOptions::help();
        }

        int
        solutions() const {
            return _solutions.value();
        }
        bool
        all_solutions() const {
            return _all_solutions.value();
        }
        double
        threads() const {
            return _threads.value();
        }
        bool
        free() const {
            return _free.value();
        }
        unsigned int
        c_d() const {
            return _c_d.value();
        }
        unsigned int
        a_d() const {
            return _a_d.value();
        }
        unsigned long long int
        node() const {
            return _node.value();
        }
        unsigned long long int
        fail() const {
            return _fail.value();
        }
        double
        time() const {
            return _time.value();
        }
        Rnd
        rnd() const {
            return _seed.rnd();
        }
        double
        step() const {
            return _step.value();
        }
        double
        rel_step() const {
            return _rel_step.value();
        }
        const char*
        output() const {
            return _output.value();
        }
        int
        model_optimization() const {
            return _model_optimization.value();
        }
        bool
        model_pipeline() const {
            return _model_pipeline.value();
        }
        /// The Model compilation options that the model-* options select
        GECODE_FLATZINC_EXPORT
        Gecode::ModelCompileOptions model_compile_options() const;

        Gecode::ScriptMode
        mode() const {
            return _mode.value();
        }

        double
        decay() const {
            return _decay.value();
        }
        RestartMode
        restart() const {
            return _restart.value();
        }
        void
        restart(RestartMode rm) {
            _restart.value(rm);
        }
        double
        restart_base() const {
            return _r_base.value();
        }
        void
        restart_base(double d) {
            _r_base.value(d);
        }
        unsigned int
        restart_scale() const {
            return _r_scale.value();
        }
        void
        restart_scale(int i) {
            _r_scale.value(i);
        }
        unsigned long long int
        restart_limit() const {
            return _r_limit.value();
        }
        bool
        nogoods() const {
            return _nogoods.value();
        }
        unsigned int
        nogoods_limit() const {
            return _nogoods_limit.value();
        }
        bool
        interrupt() const {
            return _interrupt.value();
        }

#ifdef GECODE_HAS_CPPROFILER

        int
        profiler_id() const {
            return _profiler.execution_id();
        }
        unsigned int
        profiler_port() const {
            return _profiler.port();
        }
        bool
        profiler_info() const {
            return true;
        }

#endif

        void
        all_solutions(bool b) {
            _all_solutions.value(b);
        }
    };

    /// Default random number generator, initialized with seed 0
    GECODE_FLATZINC_EXPORT
    extern Rnd defrnd;

    class FlatZincSpaceInitData;

    /**
     * \brief A space that can be initialized with a %FlatZinc model
     *
     * Parsing records the model; create_branchers() compiles it with the
     * Model route, and run() searches the compiled model. The parsed space
     * itself never propagates.
     */
    class GECODE_FLATZINC_EXPORT FlatZincSpace : public Space {
    public:
        enum class Meth {
            SAT, //< Solve as satisfaction problem
            MIN, //< Solve as minimization problem
            MAX  //< Solve as maximization problem
        };
        using enum Meth;

    protected:
        /// Initialisation data (only used while parsing and running the root)
        FlatZincSpaceInitData* _init_data;

        /// Index of the variable to optimize
        int _opt_var;
        /// Whether variable to optimize is integer (or float)
        bool _opt_var_is_int;

        /// Whether to solve as satisfaction or optimization problem
        Meth _method;

        /// Annotations on the solve item
        AST::Array* _solve_annotations;

        /// Copy constructor
        FlatZincSpace(FlatZincSpace&);

    public:
        /// Construct empty space; random choices use the seed in the run options
        FlatZincSpace(Rnd& random = defrnd);

        /// Compile the model with \a options instead of the defaults; call before parsing
        void select_model_route(ModelCompileOptions options);
        /// Effective built-in compilation pipeline for the model route.
        std::vector<std::string> model_pipeline() const;
        /// Return the compiled Model route after create_branchers().
        const CompiledModel& model_compiled() const;

        /// Destructor
        ~FlatZincSpace() override;

        /// Initialize space with given number of variables
        void init(int int_vars, int bool_vars, int set_vars, int float_vars);

        /// Create new integer variable from specification
        void new_int_var(IntVarSpec* vs);
        /// Create new Boolean variable from specification
        void new_bool_var(BoolVarSpec* vs);
        /// Create new set variable from specification
        void new_set_var(SetVarSpec* vs);
        /// Create new float variable from specification
        void new_float_var(FloatVarSpec* vs);

        /// Post a constraint specified by \a ce
        void post_constraints(std::vector<ConExpr*>& ces);

        /// Post the solve item
        void solve(AST::Array* annotation);
        /// Post that integer variable \a var should be minimized
        void minimize(int var, bool is_int, AST::Array* annotation);
        /// Post that integer variable \a var should be maximized
        void maximize(int var, bool is_int, AST::Array* annotation);
        /// Post a parser-private literal objective
        void objective_literal(bool minimize, AST::Array* annotation);

        /// Run the search
        void run(std::ostream& out, const Printer& p, const FlatZincOptions& opt, Gecode::Support::Timer& t_total);

        /// Return whether to solve a satisfaction or optimization problem
        Meth method() const;

        /// Return index of variable used for optimization
        int opt_var() const;
        /// Return whether variable used for optimization is integer (or float)
        bool opt_var_is_int() const;

        /**
         * \brief Create branchers corresponding to the solve item annotations
         *
         * If \a ignore_unknown is true, unknown solve item annotations will be
         * ignored, otherwise a warning is written to \a err.
         *
         * Random branchers use the seed or complete state configured in \a opt.
         *
         */
        void create_branchers(Printer& p, AST::Node* ann, FlatZincOptions& opt, bool ignore_unknown,
                              std::ostream& err = std::cerr);

        /// Return the solve item annotations
        AST::Array* solve_annotations() const;

        /// Copy function
        Gecode::Space* copy() override;

        /// Convert \a ann to integer propagation level
        IntPropLevel annotation_to_int_prop_level(AST::Node* ann);
    };

    /// %Exception class for %FlatZinc errors
    class GECODE_VTABLE_EXPORT Error : public std::exception {
    private:
        const std::string msg;

    public:
        Error(const std::string& where, const std::string& what) : msg(where + ": " + what) {}
        Error(const std::string& where, const std::string& what, AST::Array* const ann)
            : msg(make_message(where, what, ann)) {}
        const std::string&
        to_string() const {
            return msg;
        }
        /// Return the message
        const char*
        what() const noexcept override {
            return msg.c_str();
        }

    private:
        static std::string
        make_message(const std::string& where, const std::string& what, AST::Array* const ann) {
            std::ostringstream result;
            result << where << ": " << what;

            std::vector<std::string> names = get_constraint_names(ann);
            if (names.size() > 1) {
                result << " in constraints ";
                for (unsigned int i = 0; i < names.size(); ++i) {
                    result << '\"' << names[i] << '\"';
                    if (i < names.size() - 1) {
                        result << ",";
                    }
                    result << " ";
                }
            } else if (names.size() == 1) {
                result << " in constraint " << '\"' << names[0] << '\"';
            }

            return result.str();
        }
        static std::vector<std::string>
        get_constraint_names(AST::Array* const ann) {
            std::vector<std::string> result;
            if (ann) {
                for (const auto& i : ann->a) {
                    if (i->is_array()) {
                        auto nested_result = get_constraint_names(i->get_array());
                        result.insert(result.end(), nested_result.begin(), nested_result.end());
                    } else if (i->is_call("mzn_constraint_name")) {
                        result.emplace_back(i->get_call()->args->get_string());
                    }
                }
            }
            return result;
        }
    };

    /**
     * \brief Parse FlatZinc file \a file_name into \a fzs and return it.
     *
     * Creates a new empty FlatZincSpace if \a fzs is nullptr.
     * The caller owns the returned space. On failure or exception, only a space
     * created by the parser is deleted; a supplied space remains caller-owned.
     * A supplied space may then be partially initialized and should be
     * deleted rather than reused.
     */
    GECODE_FLATZINC_EXPORT
    FlatZincSpace* parse(const std::string& file_name, Printer& p, std::ostream& err = std::cerr,
                         FlatZincSpace* fzs = nullptr, Rnd& rnd = defrnd);

    /**
     * \brief Parse FlatZinc from \a is into \a fzs and return it.
     *
     * Creates a new empty FlatZincSpace if \a fzs is nullptr.
     * The caller owns the returned space. On failure or exception, only a space
     * created by the parser is deleted; a supplied space remains caller-owned.
     * A supplied space may then be partially initialized and should be
     * deleted rather than reused.
     */
    GECODE_FLATZINC_EXPORT
    FlatZincSpace* parse(std::istream& is, Printer& p, std::ostream& err = std::cerr, FlatZincSpace* fzs = nullptr,
                         Rnd& rnd = defrnd);

} // namespace Gecode::FlatZinc

#endif

// STATISTICS: flatzinc-any
