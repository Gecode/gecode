/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2009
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

#ifndef GECODE_DRIVER_HH
#define GECODE_DRIVER_HH

#include <gecode/minimodel.hh>
#include <gecode/search.hh>
#include <gecode/instance.hh>
#ifdef GECODE_HAS_GIST
#include <gecode/gist.hh>
#endif

#include <memory>
#include <type_traits>

/*
 * Configure linking
 *
 */
#if !defined(GECODE_STATIC_LIBS) && (defined(__CYGWIN__) || defined(__MINGW32__) || defined(_MSC_VER))

#ifdef GECODE_BUILD_DRIVER
#define GECODE_DRIVER_EXPORT __declspec(dllexport)
#else
#define GECODE_DRIVER_EXPORT __declspec(dllimport)
#endif

#else

#ifdef GECODE_GCC_HAS_CLASS_VISIBILITY
#define GECODE_DRIVER_EXPORT __attribute__((visibility("default")))
#else
#define GECODE_DRIVER_EXPORT
#endif

#endif

/**
 * \namespace Gecode::Driver
 * \brief Script commandline driver
 *
 * The Gecode::Driver namespace contains support for passing common
 * commandline options and for scripts that use the commandline
 * options.
 *
 */

namespace Gecode {

    /**
     * \defgroup TaskDriverCmd Commandline options for running scripts
     * \ingroup TaskDriver
     */

    /**
     * \brief Different modes for executing scripts
     * \ingroup TaskDriverCmd
     */
    enum class ScriptMode {
        SM_SOLUTION,   ///< Print solution and some statistics
        SM_TIME,       ///< Measure average runtime
        SM_STATISTICS, ///< Print statistics for script
        SM_GIST,       ///< Run script in Gist
    };
    using enum ScriptMode;

    /**
     * \brief Different modes for restart-based search
     * \ingroup TaskDriverCmd
     */
    enum class RestartMode {
        RESTART_NONE,     ///< No restarts
        RESTART_CONSTANT, ///< Restart with constant sequence
        RESTART_LINEAR,   ///< Restart with linear sequence
        RESTART_LUBY,     ///< Restart with Luby sequence
        RESTART_GEOMETRIC ///< Restart with geometric sequence
    };
    using enum RestartMode;

    class BaseOptions;

    namespace Driver {
        /**
         * \brief Base class for options
         *
         */
        class GECODE_DRIVER_EXPORT BaseOption {
            friend class Gecode::BaseOptions;

        protected:
            const char* eopt; ///< String for option (excluding hyphen)
            const char* iopt; ///< String for option (including hyphen)
            const char* exp;  ///< Short explanation
            BaseOption* next; ///< Next option
            /// Check for option and return its argument
            char* argument(int argc, char* argv[]) const;

        public:
            /// Initialize for option \a o and explanation \a e
            BaseOption(const char* o, const char* e);
            /// Parse option at first position and return number of parsed arguments
            virtual int parse(int argc, char* argv[]) = 0;
            /// Print help text
            virtual void help() = 0;
            /// Destructor
            virtual ~BaseOption();
            /// Create heap-allocated copy of string \a s
            static char* strdup(const char* s);
            /// Create heap-allocated copy of string \a s with hyphen added
            static char* duplicate_option_flag(const char* s);
            /// Delete heap-allocated copy of string \a s
            static void strdel(const char* s);
        };

        /**
         * \brief Checked seed or complete state of an Rnd generator
         *
         * Option \a o takes a seed, \c time, or \c hw, and the state option of
         * the instance takes a complete state. Each may be given once, and not
         * together, so the replay state printed for \c time and \c hw is the
         * state that rnd() returns. Several instances need distinct state
         * option names.
         */
        class GECODE_DRIVER_EXPORT RandomOption : public BaseOption {
            Rnd initial;
            const char* sopt;  ///< State option name, without hyphen
            const char* siopt; ///< State option name, with hyphen
            bool seed_given = false;
            bool state_given = false;

        public:
            /// Initialize seed option \a o with explanation \a e, seed \a v, and state option \a s
            RandomOption(const char* o, const char* e, uint64_t v, const char* s = "state");
            /// Seed the initial generator with \a v
            void value(uint64_t v);
            /// Construct an independent generator at the configured initial state.
            Rnd rnd() const;
            int parse(int argc, char* argv[]) override;
            void help() override;
            /// Destructor
            ~RandomOption() override;
        };

        /**
         * \brief String-valued option
         *
         */
        class GECODE_DRIVER_EXPORT StringValueOption : public BaseOption {
        protected:
            const char* cur; ///< Current value
        public:
            /// Initialize for option \a o and explanation \a e and default value \a v
            StringValueOption(const char* o, const char* e, const char* v = nullptr);
            /// Set default value to \a v
            void value(const char* v);
            /// Return current option value
            const char* value() const;
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
            /// Print help text
            void help() override;
            /// Destructor
            ~StringValueOption() override;
        };

        /**
         * \brief String-valued option that may be given several times
         *
         * The values are joined by commas, in the order given.
         */
        class GECODE_DRIVER_EXPORT StringListOption : public StringValueOption {
        public:
            /// Initialize for option \a o and explanation \a e
            StringListOption(const char* o, const char* e);
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
        };

        /**
         * \brief String-valued option (integer value defined by strings)
         *
         */
        class GECODE_DRIVER_EXPORT StringOption : public BaseOption {
        protected:
            /// Option value
            class Value {
            public:
                int val;          ///< Value for an option value
                const char* opt;  ///< String for option value
                const char* help; ///< Optional help text
                Value* next;      ///< Next option value
            };
            int cur;    ///< Current value
            Value* fst; ///< First option value
            Value* lst; ///< Last option value
        public:
            /// Initialize for option \a o and explanation \a e and default value \a v
            StringOption(const char* o, const char* e, int v = 0);
            /// Set default value to \a v
            void value(int v);
            /// Return current option value
            int value() const;
            /// Add option value for value \a v, string \a o, and help text \a h
            void add(int v, const char* o, const char* h = nullptr);
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
            /// Print help text
            void help() override;
            /// Destructor
            ~StringOption() override;
        };

        /**
         * \brief String-valued option whose values are enumerators of \a E
         *
         * Each value of \a E must fit in an int.
         */
        template <class E>
            requires std::is_enum_v<E>
        class EnumOption : public StringOption {
        public:
            /// Initialize for option \a o and explanation \a e and default value \a v
            EnumOption(const char* o, const char* e, E v);
            /// Set default value to \a v
            void value(E v);
            /// Return current option value
            E value() const;
            /// Add option value for value \a v, string \a o, and help text \a h
            void add(E v, const char* o, const char* h = nullptr);
        };

        /**
         * \brief Integer option
         *
         */
        class GECODE_DRIVER_EXPORT IntOption : public BaseOption {
        protected:
            int cur; ///< Current value
        public:
            /// Initialize for option \a o and explanation \a e and default value \a v
            IntOption(const char* o, const char* e, int v = 0);
            /// Set default value to \a v
            void value(int v);
            /// Return current option value
            int value() const;
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
            /// Print help text
            void help() override;
        };

        /**
         * \brief Unsigned integer option
         *
         */
        class GECODE_DRIVER_EXPORT UnsignedIntOption : public BaseOption {
        protected:
            unsigned int cur; ///< Current value
        public:
            /// Initialize for option \a o and explanation \a e and default value \a v
            UnsignedIntOption(const char* o, const char* e, unsigned int v = 0);
            /// Set default value to \a v
            void value(unsigned int v);
            /// Return current option value
            unsigned int value() const;
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
            /// Print help text
            void help() override;
        };

        /**
         * \brief Unsigned long long integer option
         *
         */
        class GECODE_DRIVER_EXPORT UnsignedLongLongIntOption : public BaseOption {
        protected:
            unsigned long long int cur; ///< Current value
        public:
            /// Initialize for option \a o and explanation \a e and default value \a v
            UnsignedLongLongIntOption(const char* o, const char* e, unsigned long long int v = 0);
            /// Set default value to \a v
            void value(unsigned long long int v);
            /// Return current option value
            unsigned long long int value() const;
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
            /// Print help text
            void help() override;
        };

        /**
         * \brief Double option
         *
         */
        class GECODE_DRIVER_EXPORT DoubleOption : public BaseOption {
        protected:
            double cur; ///< Current value
        public:
            /// Initialize for option \a o and explanation \a e and default value \a v
            DoubleOption(const char* o, const char* e, double v = 0);
            /// Set default value to \a v
            void value(double v);
            /// Return current option value
            double value() const;
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
            /// Print help text
            void help() override;
        };

        /**
         * \brief Boolean option
         *
         */
        class GECODE_DRIVER_EXPORT BoolOption : public BaseOption {
        protected:
            bool cur; ///< Current value
        public:
            /// Initialize for option \a o and explanation \a e and default value \a v
            BoolOption(const char* o, const char* e, bool v = false);
            /// Set default value to \a v
            void value(bool v);
            /// Return current option value
            bool value() const;
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
            /// Print help text
            void help() override;
        };

        /**
         * \brief Integer propagation level option
         *
         */
        class GECODE_DRIVER_EXPORT IplOption : public BaseOption {
        protected:
            IntPropLevel cur; ///< Current value
        public:
            /// Initialize with default value \a ipl
            IplOption(IntPropLevel ipl = IPL_DEF);
            /// Set default level to \a l
            void value(IntPropLevel l);
            /// Return current option value
            IntPropLevel value() const;
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
            /// Print help text
            void help() override;
        };

        /**
         * \brief Trace flag option
         *
         */
        class GECODE_DRIVER_EXPORT TraceOption : public BaseOption {
        protected:
            int cur; ///< Current value
        public:
            /// Initialize with no tracing
            TraceOption(int f = 0);
            /// Set default trace flags to \a f
            void value(int f);
            /// Return current option value
            int value() const;
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
            /// Print help text
            void help() override;
        };

        /**
         * \brief Profiler option
         *
         */
        class GECODE_DRIVER_EXPORT ProfilerOption : public BaseOption {
        protected:
            unsigned int cur_port; ///< Current port
            int cur_execution_id;  ///< Current execution ID
        public:
            /// Initialize for option \a o and explanation \a e and default value \a i
            ProfilerOption(const char* o, const char* e, unsigned int p = 0, int i = -1);
            /// Set default port to \a p
            void port(unsigned int p);
            /// Return current port
            unsigned int port() const;
            /// Set default execution ID to \a i
            void execution_id(int i);
            /// Return current execution ID
            int execution_id() const;
            /// Parse option at first position and return number of parsed arguments
            int parse(int argc, char* argv[]) override;
            /// Print help text
            void help() override;
        };
    } // namespace Driver

    /**
     * \brief Base class for script options
     * \ingroup TaskDriverCmd
     */
    class GECODE_DRIVER_EXPORT BaseOptions {
    protected:
        Driver::BaseOption* fst; ///< First registered option
        Driver::BaseOption* lst; ///< Last registered option
        const char* _name;       ///< Script name
    public:
        /// Initialize options for script with name \a s
        BaseOptions(const char* s);
        /// Print help text
        virtual void help();

        /// Add new option \a o
        void add(Driver::BaseOption& o);
        /**
         * \brief Parse options from arguments \a argv (number is \a argc)
         *
         * The options are parsed from position one onwards until no more options
         * are detected. After parsing, the parsed arguments have been removed.
         *
         * Strict parsing will become the default in a future major release.
         * Use parse_permissive() to explicitly retain partial parsing.
         *
         */
        void parse(int& argc, char* argv[]);

        /**
         * \brief Parse options, optionally rejecting unrecognised arguments
         *
         * With \a strict set to false, this behaves like the two-argument
         * overload. With \a strict set to true, any remaining argument causes
         * an error message and help text to be printed, followed by exit with
         * failure. Use strict parsing when no positional arguments or further
         * parsing are expected. SizeOptions and InstanceOptions accept their
         * size or instance as the only remaining argument. Help options are
         * handled as in the two-argument overload.
         */
        void parse(int& argc, char* argv[], bool strict);

        /// Parse options with strict checking (equivalent to parse() with \c true)
        void parse_strict(int& argc, char* argv[]);
        /// Parse options partially (equivalent to parse() with \c false)
        void parse_permissive(int& argc, char* argv[]);

        /// Return name of script
        const char* name() const;
        /// Set name of script
        void name(const char*);

        /// Destructor
        virtual ~BaseOptions();
    };

    /**
     * \brief %Options for scripts
     * \ingroup TaskDriverCmd
     */
    class GECODE_DRIVER_EXPORT Options : public BaseOptions {
    protected:
        /// \name Model options
        //@{
        Driver::StringOption _model;       ///< General model options
        Driver::StringOption _symmetry;    ///< General symmetry options
        Driver::StringOption _propagation; ///< Propagation options
        Driver::IplOption _ipl;            ///< Integer propagation level
        Driver::StringOption _branching;   ///< Branching options
        Driver::DoubleOption _decay;       ///< Decay option
        Driver::RandomOption _seed;        ///< Seed or complete random state
        Driver::DoubleOption _step;        ///< Step option
        Driver::DoubleOption _rel_step;    ///< Relative step option
        //@}

        /// \name Search options
        //@{
        Driver::StringOption _search;                 ///< Search options
        Driver::UnsignedLongLongIntOption _solutions; ///< How many solutions
        Driver::DoubleOption _threads;                ///< How many threads to use
        Driver::UnsignedIntOption _c_d;               ///< Copy recomputation distance
        Driver::UnsignedIntOption _a_d;               ///< Adaptive recomputation distance
        Driver::UnsignedIntOption _d_l;               ///< Discrepancy limit for LDS
        Driver::UnsignedLongLongIntOption _node;      ///< Cutoff for number of nodes
        Driver::UnsignedLongLongIntOption _fail;      ///< Cutoff for number of failures
        Driver::DoubleOption _time;                   ///< Cutoff for time
        Driver::UnsignedIntOption _assets;            ///< Number of assets in a portfolio
        Driver::UnsignedIntOption _slice;             ///< Size of a portfolio slice
        Driver::EnumOption<RestartMode> _restart;     ///< Restart method option
        Driver::DoubleOption _r_base;                 ///< Restart base
        Driver::UnsignedIntOption _r_scale;           ///< Restart scale factor
        Driver::UnsignedLongLongIntOption _r_limit;   ///< Cutoff for number of restarts
        Driver::BoolOption _nogoods;                  ///< Whether to use no-goods
        Driver::UnsignedIntOption _nogoods_limit;     ///< Limit for no-good extraction
        Driver::DoubleOption _relax;                  ///< Probability to relax variable
        Driver::BoolOption _interrupt;                ///< Whether to catch SIGINT
#ifdef GECODE_HAS_EXPERIMENTAL
        /// Guidance for heuristic search
        const Search::HeuristicGuidance* _guidance;
#endif
        //@}

        /// \name Execution options
        //@{
        Driver::EnumOption<ScriptMode> _mode;  ///< Script mode to run
        Driver::UnsignedIntOption _samples;    ///< How many samples
        Driver::UnsignedIntOption _iterations; ///< How many iterations per sample
        Driver::BoolOption _print_last;        ///< Print only last solution found
        Driver::StringValueOption _out_file;   ///< Where to print solutions
        Driver::StringValueOption _log_file;   ///< Where to print statistics
        Driver::TraceOption _trace;            ///< Trace flags for tracing

#ifdef GECODE_HAS_CPPROFILER
        Driver::ProfilerOption _profiler; ///< Options for the CP Profiler
#endif

        //@}

    public:
        /// Initialize options for script with name \a s
        Options(const char* s);

        /// \name Model options
        //@{
        /// Set default model value
        void model(int v);
        /// Add model option value for value \a v, string \a o, and help \a h
        void model(int v, const char* o, const char* h = nullptr);
        /// Return model value
        int model() const;

        /// Set default symmetry value
        void symmetry(int v);
        /// Add symmetry option value for value \a v, string \a o, and help \a h
        void symmetry(int v, const char* o, const char* h = nullptr);
        /// Return symmetry value
        int symmetry() const;

        /// Set default propagation value
        void propagation(int v);
        /// Add propagation option value for value \a v, string \a o, and help \a h
        void propagation(int v, const char* o, const char* h = nullptr);
        /// Return propagation value
        int propagation() const;

        /// Set default integer propagation level
        void ipl(IntPropLevel i);
        /// Return integer propagation level
        IntPropLevel ipl() const;

        /// Set default branching value
        void branching(int v);
        /// Add branching option value for value \a v, string \a o, and help \a h
        void branching(int v, const char* o, const char* h = nullptr);
        /// Return branching value
        int branching() const;

        /// Set default decay factor
        void decay(double d);
        /// Return decay factor
        double decay() const;

        /// Set default seed value
        void seed(uint64_t s);
        /// Independent generator initialized from the seed or full-state option
        Rnd rnd() const;

        /// Set default step value
        void step(double s);
        /// Return step value
        double step() const;

        /**
         * \brief Set default relative step value
         *
         * Float optimization scripts require each new solution to improve on
         * the best cost by more than the larger of step() and \a s times the
         * magnitude of that cost (see FloatMinimizeSpace). With a nonzero
         * step, an exhausted search proves only that no solution improves by
         * more than that amount. Must be at least 0 and below 1.
         */
        void rel_step(double s);
        /// Return relative step value
        double rel_step() const;
        //@}

        /// \name Search options
        //@{
        /// Set default search value
        void search(int v);
        /// Add search option value for value \a v, string \a o, and help \a h
        void search(int v, const char* o, const char* h = nullptr);
        /// Return search value
        int search() const;

        /// Set default number of solutions to search for
        void solutions(unsigned long long int n);
        /// Return number of solutions to search for
        unsigned long long int solutions() const;

        /// Set number of parallel threads
        void threads(double n);
        /// Return number of parallel threads
        double threads() const;

        /// Set default copy recomputation distance
        void c_d(unsigned int d);
        /// Return copy recomputation distance
        unsigned int c_d() const;

        /// Set default adaptive recomputation distance
        void a_d(unsigned int d);
        /// Return adaptive recomputation distance
        unsigned int a_d() const;

        /// Set default discrepancy limit for LDS
        void d_l(unsigned int d);
        /// Return discrepancy limit for LDS
        unsigned int d_l() const;

        /// Set default node cutoff
        void node(unsigned long long int n);
        /// Return node cutoff
        unsigned long long int node() const;

        /// Set default failure cutoff
        void fail(unsigned long long int n);
        /// Return failure cutoff
        unsigned long long int fail() const;

        /// Set default time cutoff
        void time(double t);
        /// Return time cutoff
        double time() const;

        /// Set default number of assets in a portfolio
        void assets(unsigned int n);
        /// Return slice size in a portfolio
        unsigned int assets() const;

        /// Set default slice size in a portfolio
        void slice(unsigned int n);
        /// Return slice size in a portfolio
        unsigned int slice() const;

        /// Set default restart mode
        void restart(RestartMode r);
        /// Return restart mode
        RestartMode restart() const;

        /// Set default restart base
        void restart_base(double n);
        /// Return restart base
        double restart_base() const;

        /// Set default restart scale factor
        void restart_scale(unsigned int n);
        /// Return restart scale factor
        unsigned int restart_scale() const;

        /// Set default restart cutoff
        void restart_limit(unsigned long long int n);
        /// Return restart cutoff
        unsigned long long int restart_limit() const;

        /// Set default nogoods posting behavior
        void nogoods(bool b);
        /// Return whether nogoods are used
        bool nogoods() const;

        /// Set default nogoods depth limit
        void nogoods_limit(unsigned int l);
        /// Return depth limit for nogoods
        unsigned int nogoods_limit() const;

        /// Set default relax probability
        void relax(double d);
        /// Return default relax probability
        double relax() const;

        /// Set default interrupt behavior
        void interrupt(bool b);
        /// Return interrupt behavior
        bool interrupt() const;
        //@}

        /// \name Execution options
        //@{
        /// Set default mode
        void mode(ScriptMode sm);
        /// Return mode
        ScriptMode mode() const;

        /// Set default number of samples
        void samples(unsigned int s);
        /// Return number of samples
        unsigned int samples() const;

        /// Set default number of iterations
        void iterations(unsigned int i);
        /// Return number of iterations
        unsigned int iterations() const;

        /// Set whether to print only last solution found
        void print_last(bool p);
        /// Return whether to print only last solution found
        bool print_last() const;

        /// Set default output file name for solutions
        void out_file(const char* f);
        /// Get file name for solutions
        const char* out_file() const;

        /// Set default output file name for Gecode stats
        void log_file(const char* f);
        /// Get file name for Gecode stats
        const char* log_file() const;

        /// Set trace flags
        void trace(int f);
        /// Return trace flags
        int trace() const;

#ifdef GECODE_HAS_CPPROFILER
        /// Set profiler execution identifier
        void profiler_id(int i);
        /// Return profiler execution id
        int profiler_id() const;
        /// Set profiler port
        void profiler_port(unsigned int p);
        /// Return profiler execution id
        unsigned int profiler_port() const;
#endif
        //@}

#ifdef GECODE_HAS_EXPERIMENTAL
        /// \name Heuristic search options
        //@{
        /// Set guidance for heuristic search (not copied)
        void guidance(const Search::HeuristicGuidance* g);
        /// Return guidance for heuristic search
        const Search::HeuristicGuidance* guidance() const;
        //@}
#endif

#ifdef GECODE_HAS_GIST
        /// Helper class storing Gist inspectors
        class I_ {
        private:
            /// The double click inspectors
            Support::DynamicArray<Gist::Inspector*, Heap> _click;
            /// Number of double click inspectors
            unsigned int n_click;
            /// The solution inspectors
            Support::DynamicArray<Gist::Inspector*, Heap> _solution;
            /// Number of solution inspectors
            unsigned int n_solution;
            /// The move inspectors
            Support::DynamicArray<Gist::Inspector*, Heap> _move;
            /// Number of move inspectors
            unsigned int n_move;
            /// The comparators
            Support::DynamicArray<Gist::Comparator*, Heap> _compare;
            /// Number of comparators
            unsigned int n_compare;

        public:
            /// Constructor
            I_();
            /// Add inspector that reacts on node double clicks
            void click(Gist::Inspector* i);
            /// Add inspector that reacts on each new solution that is found
            void solution(Gist::Inspector* i);
            /// Add inspector that reacts on each move of the cursor
            void move(Gist::Inspector* i);
            /// Add comparator
            void compare(Gist::Comparator* i);

            /// Return click inspector number \a i, or nullptr if it does not exist
            Gist::Inspector* click(unsigned int i) const;
            /// Return solution inspector number \a i, or nullptr if it does not exist
            Gist::Inspector* solution(unsigned int i) const;
            /// Return move inspector number \a i, or nullptr if it does not exist
            Gist::Inspector* move(unsigned int i) const;
            /// Return comparator number \a i, or nullptr if it does not exist
            Gist::Comparator* compare(unsigned int i) const;
        } inspect;
#endif
    };

} // namespace Gecode

namespace Gecode {

    /**
     * \brief %Options for scripts with additional size parameter
     * \ingroup TaskDriverCmd
     */
    class GECODE_DRIVER_EXPORT SizeOptions : public Options {
    protected:
        unsigned int _size; ///< Size value
    public:
        /// Initialize options for script with name \a s
        SizeOptions(const char* s);
        /// Print help text
        void help() override;
        /// Parse options from arguments \a argv (number is \a argc)
        void parse(int& argc, char* argv[]);
        /**
         * \brief Parse options, optionally rejecting unrecognised arguments
         *
         * With \a strict set to true, the only argument that may remain after
         * the options is the size, which must be a decimal number. Any other
         * argument causes an error message and help text to be printed,
         * followed by exit with failure.
         */
        void parse(int& argc, char* argv[], bool strict);
        /// Parse options with strict checking (equivalent to parse() with \c true)
        void parse_strict(int& argc, char* argv[]);
        /// Parse options partially (equivalent to parse() with \c false)
        void parse_permissive(int& argc, char* argv[]);

        /// Set default size
        void size(unsigned int s);
        /// Return size
        unsigned int size() const;
    };

    /**
     * \brief %Options for scripts with additional instance parameter
     *
     * The instance is given as the last command line argument. It is either
     * the name of an instance built into the script, or an instance file.
     * A script that reads instance files gives the reader spec for its file
     * format (see Instance::Spec) to the constructor, for example
     * \code
     * const char* dimacs = R"(
     *   comment "c"
     *   line "p cnf {vars:int} {clauses:int}"
     *   repeat clauses { list clause: int until 0 }
     * )";
     * InstanceOptions opt("SAT", dimacs);
     * opt.parse(argc, argv);
     * Instance::Data d = opt.data();
     * \endcode
     * The option \c -spec then reads instance files with the spec in another
     * file instead, and \c -param gives a value to one of the spec's
     * parameters as \c name=value (for example \c instance=3 to select an
     * instance in a file with several instances). For several parameters,
     * \c -param is given several times, or the pairs are separated by commas
     * as in <tt>-param a=1,b=2</tt>. A script may rely
     * on the checks in its own spec, so a replacement spec must define the
     * same data and is responsible for the same checks.
     *
     * Reading an instance reports errors by throwing Instance::Error; the
     * command line itself is parsed as for all options. The driver library
     * requires the instance library.
     *
     * \ingroup TaskDriverCmd
     */
    class GECODE_DRIVER_EXPORT InstanceOptions : public Options {
    protected:
        const char* _inst;                             ///< Instance string
        const char* _spec;                             ///< Reader spec for instance files
        Driver::StringValueOption _spec_file;          ///< File with a reader spec
        Driver::StringListOption _param;               ///< Parameters for the spec
        mutable std::unique_ptr<Instance::Data> _data; ///< Data read, or null
        /// Forget the data read
        void forget() const;

    public:
        /// Initialize options for script with name \a s
        InstanceOptions(const char* s);
        /**
         * \brief Initialize options for script \a s that reads instance files
         *
         * Instance files are read with the reader spec \a spec. Only scripts
         * created with this constructor accept the options \c -spec and
         * \c -param.
         */
        InstanceOptions(const char* s, const char* spec);
        /// Print help text
        void help() override;
        /// Parse options from arguments \a argv (number is \a argc)
        void parse(int& argc, char* argv[]);
        /**
         * \brief Parse options, optionally rejecting unrecognised arguments
         *
         * With \a strict set to true, the only argument that may remain after
         * the options is the instance. An argument that starts with a hyphen
         * is an unrecognised option rather than an instance. Any other
         * remaining argument causes an error message and help text to be
         * printed, followed by exit with failure.
         */
        void parse(int& argc, char* argv[], bool strict);
        /// Parse options with strict checking (equivalent to parse() with \c true)
        void parse_strict(int& argc, char* argv[]);
        /// Parse options partially (equivalent to parse() with \c false)
        void parse_permissive(int& argc, char* argv[]);

        /// Set default instance name
        void instance(const char* s);
        /// Return instance name
        const char* instance() const;
        /**
         * \brief Test whether the instance is the number of a built-in instance
         *
         * Returns true and sets \a i to the number if the instance is a
         * non-negative decimal number of at most nine digits (so that it
         * cannot overflow). Otherwise returns false and leaves \a i
         * unchanged. Whether there is a built-in instance with that number is
         * up to the script.
         */
        bool builtin(unsigned int& i) const;

        /// Set the reader spec for instance files
        void spec(const char* s);
        /// Return the reader spec for instance files (may be null)
        const char* spec() const;
        /// Set the file with a reader spec that replaces spec()
        void spec_file(const char* f);
        /// Return the file with a reader spec (may be null)
        const char* spec_file() const;
        /// Set the spec parameters (\c name=value, separated by commas)
        void param(const char* p);
        /// Return the spec parameters (may be null)
        const char* param() const;
        /// Test whether the instance names a readable file
        bool is_file() const;
        /**
         * \brief Read the instance file
         *
         * The file is read once; later calls return the same data. Throws
         * Instance::Error if there is no spec, if the file cannot be read, or
         * if it does not match the spec.
         */
        Instance::Data data() const;
        /// Destructor
        ~InstanceOptions() override;
    };

} // namespace Gecode

#include <gecode/driver/options.hpp>

namespace Gecode::Driver {

    /**
     * \brief Parametric base-class for scripts
     *
     * All scripts must inherit from this class
     *  - adds printing and comparison for Gist to scripts
     *  - run allows to execute scripts
     */
    template <class BaseSpace>
    class ScriptBase : public BaseSpace {
    public:
        using BaseSpace::compare;
        /// Constructor
        ScriptBase(const Options& opt);
        /// Constructor used for cloning
        ScriptBase(ScriptBase& e);
        /// Print a solution to \a os
        virtual void print(std::ostream& os) const;
        /// Compare with \a s
        virtual void compare(const Space& home, std::ostream& os) const;
        /// Choose output stream according to \a sn
        static std::ostream& select_ostream(const char* sn, std::ofstream& ofs);
        /** Run script with search engine \a Engine and options \a opt
         *
         * In the solution and stat modes, search can be aborted by sending
         * SIGINT to the process (i.e., pressing Ctrl-C on the command
         * line).
         *
         * In case \a s is different from nullptr, the search engine uses
         * \a s as root of the search tree.
         */
        template <class Script, template <class> class Engine, class Options>
        static void run(const Options& opt, Script* s = nullptr);

    private:
        template <class Script, template <class> class Engine, class Options,
                  template <class, template <class> class> class Meta>
        static void run_meta(const Options& opt, Script* s);
    };

#ifdef GECODE_HAS_FLOAT_VARS

    /// Class to extract the step and relative step option values
    template <class BaseSpace>
    class ExtractStepOption : public BaseSpace {
    public:
        /// Constructor that extracts the step and relative step values
        ExtractStepOption(const Options& opt) : BaseSpace(opt.step(), opt.rel_step()) {}
        /// Constructor used for cloning
        ExtractStepOption(BaseSpace& e) : BaseSpace(e) {}
    };

#endif

    /// Class to ignore the step option value
    template <class BaseSpace>
    class IgnoreStepOption : public BaseSpace {
    public:
        /// Constructor
        IgnoreStepOption(const Options&) {}
        /// Constructor used for cloning
        IgnoreStepOption(BaseSpace& e) : BaseSpace(e) {}
    };

} // namespace Gecode::Driver

#include <gecode/driver/script.hpp>

namespace Gecode {

    /**
     * \defgroup TaskDriverScript Script classes
     * \ingroup TaskDriver
     */

    /**
     * \brief Base-class for scripts
     * \ingroup TaskDriverScript
     */
    using Script = Driver::ScriptBase<Driver::IgnoreStepOption<Space>>;

    /**
     * \brief Base-class for scripts for finding solution of lowest integer cost
     * \ingroup TaskDriverScript
     */
    using IntMinimizeScript = Driver::ScriptBase<Driver::IgnoreStepOption<IntMinimizeSpace>>;
    /**
     * \brief Base-class for scripts for finding solution of highest integer cost
     * \ingroup TaskDriverScript
     */
    using IntMaximizeScript = Driver::ScriptBase<Driver::IgnoreStepOption<IntMaximizeSpace>>;

    /**
     * \brief Base-class for scripts for finding solution of lexically lowest integer costs
     * \ingroup TaskDriverScript
     */
    using IntLexMinimizeScript = Driver::ScriptBase<Driver::IgnoreStepOption<IntLexMinimizeSpace>>;
    /**
     * \brief Base-class for scripts for finding solution of lexically highest integer costs
     * \ingroup TaskDriverScript
     */
    using IntLexMaximizeScript = Driver::ScriptBase<Driver::IgnoreStepOption<IntLexMaximizeSpace>>;

#ifdef GECODE_HAS_FLOAT_VARS

    /**
     * \brief Base-class for scripts for finding solution of lowest float cost
     * \ingroup TaskDriverScript
     */
    using FloatMinimizeScript = Driver::ScriptBase<Driver::ExtractStepOption<FloatMinimizeSpace>>;
    /**
     * \brief Base-class for scripts for finding solution of highest float cost
     * \ingroup TaskDriverScript
     */
    using FloatMaximizeScript = Driver::ScriptBase<Driver::ExtractStepOption<FloatMaximizeSpace>>;

#endif

} // namespace Gecode

#endif

// STATISTICS: driver-any
