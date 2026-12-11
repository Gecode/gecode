/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2014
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

#include "test/flatzinc.hh"

#include <exception>
#include <memory>
#include <cmath>
#include <iomanip>
#include <initializer_list>
#include <limits>
#include <utility>

namespace Test::FlatZinc {

    static_assert(std::is_base_of_v<std::exception, Gecode::FlatZinc::Error>,
                  "FlatZinc errors must be catchable as standard exceptions");
    static_assert(std::is_base_of_v<std::exception, Gecode::FlatZinc::AST::TypeError>,
                  "FlatZinc type errors must be catchable as standard exceptions");

    namespace {

        /// Verify that FlatZinc table conversion uses automatic representation.
        class TupleSetAutoRepresentation : public Base {
        public:
            TupleSetAutoRepresentation() : Base("FlatZinc::TupleSet::AutoRepresentation") {}

            bool
            run() override {
                using namespace Gecode;

                const int n = 4096;
                IntArgs tuples(2 * n);
                for (int i = 0; i < n; i++) {
                    tuples[2 * i] = i;
                    tuples[2 * i + 1] = n + i;
                }

                Gecode::FlatZinc::FlatZincSpace space;
                TupleSet ts = space.to_tuple_set(tuples, 2);
                return ts.finalized() && (ts.representation() == EPK_DENSE_COMPRESSED) && (ts.tuples() == n);
            }
        };

        TupleSetAutoRepresentation tuple_set_auto_representation;

#ifdef GECODE_HAS_FLOAT_VARS
        /// Verify that the float improvement cut prunes the incumbent value
        /// before the objective is assigned.
        class FloatCutExcludesIncumbent : public Base {
        private:
            /// Return the objective bound after constraining by an incumbent
            /// with objective 0.5
            static bool
            cut_bound(const std::string& source, Gecode::FloatNum& bound) {
                using Gecode::FlatZinc::FlatZincSpace;
                Gecode::FlatZinc::Printer p;
                std::stringstream ss(source);
                std::unique_ptr<FlatZincSpace> fg(Gecode::FlatZinc::parse(ss, p, olog));
                if (!fg || (fg->status() == Gecode::SS_FAILED))
                    return false;
                std::unique_ptr<FlatZincSpace> best(fg->clone());
                Gecode::rel(*best, best->fv[0], Gecode::FRT_EQ, 0.5);
                if (best->status() == Gecode::SS_FAILED)
                    return false;
                std::unique_ptr<FlatZincSpace> s(fg->clone());
                s->constrain(*best);
                if ((s->status() == Gecode::SS_FAILED) || s->fv[0].assigned())
                    return false;
                bound = source.contains("minimize") ? s->fv[0].max() : s->fv[0].min();
                return true;
            }

        public:
            FloatCutExcludesIncumbent() : Base("FlatZinc::Float::CutExcludesIncumbent") {}

            bool
            run() override {
                Gecode::FloatNum min_bound, max_bound;
                return cut_bound("var 0.0..1.0: x :: output_var;\nsolve minimize x;\n", min_bound) &&
                       cut_bound("var 0.0..1.0: x :: output_var;\nsolve maximize x;\n", max_bound) &&
                       (min_bound < 0.5) && (max_bound > 0.5);
            }
        };

        FloatCutExcludesIncumbent float_cut_excludes_incumbent;

        /// A float objective model for option validation
        const char* const step_model = "var 0.0..1.0: x :: output_var;\nsolve minimize x;\n";

        /// A negative step would let the cut admit solutions that are not better
        FlatZincErrorTest float_negative_step("FlatZinc::Float::NegativeStep", step_model, {"-step", "-1"},
                                              "step must be finite and nonnegative");
        /// Verify that an infinite step is rejected.
        FlatZincErrorTest float_infinite_step("Float::InfiniteStep", step_model, {"-step", "inf"},
                                              "step must be finite and nonnegative");
        /// Verify that a relative step of 1 or more is rejected.
        FlatZincErrorTest float_rel_step_one("Float::RelStepOne", step_model, {"-rel-step", "1"},
                                             "rel-step must be at least 0 and below 1");
        /// Verify that a negative relative step is rejected.
        FlatZincErrorTest float_rel_step_negative("Float::RelStepNegative", step_model, {"-rel-step", "-0.1"},
                                                  "rel-step must be at least 0 and below 1");
        /// Verify that a relative step that is not a number is rejected.
        FlatZincErrorTest float_rel_step_nan("Float::RelStepNaN", step_model, {"-rel-step", "nan"},
                                             "rel-step must be at least 0 and below 1");

        /// Minimize over a domain of a few ulps, searching from the largest values
        const char* const few_ulps_model =
            "var 1.0..1.0000000000000009: x :: output_var;\n"
            "solve :: float_search([x], 0.0, input_order, indomain_reverse_split, complete) minimize x;\n";

        /// Return whether \a output reports more than one solution and optimality
        bool
        several_solutions(const std::string& output) {
            std::string::size_type first = output.find("----------");
            return (first != std::string::npos) && (output.find("----------", first + 1) != std::string::npos) &&
                   (output.contains("=========="));
        }

        /// Verify that a relative step skips improvements of a few ulps.
        FlatZincTest float_rel_step("Float::RelStep", few_ulps_model,
                                    "x = 1.0000000000000007;\n----------\n==========\n", true, {"-rel-step", "1e-6"});
        /// Verify that both steps at 0, the default, keep exact optimization.
        FlatZincTest float_step_zero_exact("Float::StepZeroExact", few_ulps_model, "", true, {}, several_solutions);

        /// Optimize a float copy of an integer that improves in steps of 1:
        /// improvements must exceed 1000 for the relative step 1e-3.
        FlatZincTest float_rel_step_chain_min("Float::RelStepChainMin",
                                              "var 1000000..1001000: y :: output_var;\n"
                                              "var 0.0..2000000.0: x;\n"
                                              "constraint int2float(y, x);\n"
                                              "solve :: int_search([y], input_order, indomain_max, complete) "
                                              "minimize x;\n",
                                              "y = 1001000;\n----------\n==========\n", true, {"-rel-step", "1e-3"});
        /// Verify the chain for a negative objective that is maximized.
        FlatZincTest float_rel_step_chain_max("Float::RelStepChainMax",
                                              "var -1001000..-1000000: y :: output_var;\n"
                                              "var -2000000.0..0.0: x;\n"
                                              "constraint int2float(y, x);\n"
                                              "solve :: int_search([y], input_order, indomain_min, complete) "
                                              "maximize x;\n",
                                              "y = -1001000;\n----------\n==========\n", true, {"-rel-step", "1e-3"});
#endif

        /// Verify integer objective comparison for FlatZinc spaces.
        class IntegerObjectiveComparison : public Base {
        private:
            static std::unique_ptr<Gecode::FlatZinc::FlatZincSpace>
            model(const char* source) {
                Gecode::FlatZinc::Printer p;
                std::stringstream ss(source);
                return std::unique_ptr<Gecode::FlatZinc::FlatZincSpace>(Gecode::FlatZinc::parse(ss, p, olog));
            }

        public:
            IntegerObjectiveComparison() : Base("FlatZinc::IntegerObjectiveComparison") {}

            bool
            run() override {
                using namespace Gecode;
                std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> one = model("var 1..1: x; solve minimize x;\n");
                std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> two = model("var 2..2: x; solve minimize x;\n");
                std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> high = model("var 2..2: x; solve maximize x;\n");
                std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> low = model("var 1..1: x; solve maximize x;\n");
                if (!one || !two || !high || !low || (one->compare(*two) != SpaceComparison::Better) ||
                    (two->compare(*one) != SpaceComparison::Worse) ||
                    (one->compare(*one) != SpaceComparison::Equivalent) ||
                    (high->compare(*low) != SpaceComparison::Better))
                    return false;
                try {
                    (void)one->compare(*high);
                    return false;
                } catch (const SpaceIncompatibleObjectives&) {
                    // Expected
                }
                // The objectives sit at different indices: constrain must read the
                // incumbent's own objective, as compare does.
                std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> late =
                    model("var 100..100: y; var 50..50: x; solve minimize x;\n");
                std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> early =
                    model("var 9..9: x; var 100..100: y; solve minimize x;\n");
                if (!late || !early || (late->opt_var() == early->opt_var()) ||
                    (late->compare(*early) != SpaceComparison::Worse))
                    return false;
                late->constrain(*early);
                if (late->status() != SS_FAILED)
                    return false;
                std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> sat = model("var 1..1: x; solve satisfy;\n");
                if (!sat)
                    return false;
                try {
                    (void)sat->compare(*sat);
                    return false;
                } catch (const SpaceNoComparison&) {
                    // Expected
                }
                return true;
            }
        };

        IntegerObjectiveComparison integer_objective_comparison;

#ifdef GECODE_HAS_FLOAT_VARS
        /// Verify float objective comparison and its interval-valued cuts.
        class FloatObjectiveComparison : public Base {
        private:
            static std::unique_ptr<Gecode::FlatZinc::FlatZincSpace>
            model(const Gecode::FloatVal& v, bool minimize, Gecode::FloatNum step = 0.0,
                  Gecode::FloatNum rel_step = 0.0) {
                std::stringstream source;
                source << std::showpoint << std::setprecision(std::numeric_limits<double>::max_digits10)
                       << "var float: x = " << v.min() << "; solve " << (minimize ? "minimize" : "maximize") << " x;\n";
                Gecode::FlatZinc::Printer p;
                std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> result(Gecode::FlatZinc::parse(source, p, olog));
                if (result) {
                    result->fv[result->opt_var()] = Gecode::FloatVar(*result, v.min(), v.max());
                    result->step = step;
                    result->rel_step = rel_step;
                }
                return result;
            }

            static bool
            admitted(const Gecode::FloatVal& candidate, const Gecode::FlatZinc::FlatZincSpace& incumbent, bool minimize,
                     Gecode::FloatNum step, Gecode::FloatNum rel_step = 0.0) {
                std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> c = model(candidate, minimize, step, rel_step);
                c->constrain(incumbent);
                return c->status() != Gecode::SS_FAILED;
            }

        public:
            FloatObjectiveComparison() : Base("FlatZinc::FloatObjectiveComparison") {}

            bool
            run() override {
                using namespace Gecode;
                using Gecode::FlatZinc::FlatZincSpace;
                const FloatNum next = std::nextafter(1.0, 2.0);
                std::unique_ptr<FlatZincSpace> m9 = model(9.5, true, 1.0);
                std::unique_ptr<FlatZincSpace> m10 = model(10.0, true, 1.0);
                std::unique_ptr<FlatZincSpace> m10b = model(10.0, true, 1.0);
                std::unique_ptr<FlatZincSpace> x11 = model(10.5, false, 1.0);
                std::unique_ptr<FlatZincSpace> x10 = model(10.0, false, 1.0);
                std::unique_ptr<FlatZincSpace> x10b = model(10.0, false, 1.0);
                std::unique_ptr<FlatZincSpace> adjacent = model(FloatVal(1.0, next), true);
                std::unique_ptr<FlatZincSpace> adjacent_key = model(1.0, true);
                std::unique_ptr<FlatZincSpace> adjacent_max = model(FloatVal(1.0, next), false);
                std::unique_ptr<FlatZincSpace> adjacent_max_key = model(next, false);
                if (!m9 || !m10 || !m10b || !x11 || !x10 || !x10b || !adjacent || !adjacent_key || !adjacent_max ||
                    !adjacent_max_key || (m9->compare(*m10) != SpaceComparison::Better) ||
                    (m10->compare(*m9) != SpaceComparison::Worse) ||
                    (m10->compare(*m10b) != SpaceComparison::Equivalent) ||
                    (x11->compare(*x10) != SpaceComparison::Better) || (x10->compare(*x11) != SpaceComparison::Worse) ||
                    (x10->compare(*x10b) != SpaceComparison::Equivalent) ||
                    (adjacent->compare(*adjacent_key) != SpaceComparison::Equivalent) ||
                    (adjacent_max->compare(*adjacent_max_key) != SpaceComparison::Equivalent))
                    return false;

                const FloatVal probes[] = {FloatVal(8.4), FloatVal(8.5), FloatVal(8.9), FloatVal(9.0)};
                for (const FloatVal& probe : probes) {
                    if (admitted(probe, *m10, true, 1.0) != admitted(probe, *m10b, true, 1.0))
                        return false;
                    if (admitted(probe, *m9, true, 1.0) && !admitted(probe, *m10, true, 1.0))
                        return false;
                }
                const FloatVal max_probes[] = {FloatVal(11.0), FloatVal(11.1), FloatVal(11.5), FloatVal(11.6)};
                for (const FloatVal& max_probe : max_probes) {
                    if (admitted(max_probe, *x10, false, 1.0) != admitted(max_probe, *x10b, false, 1.0))
                        return false;
                    if (admitted(max_probe, *x11, false, 1.0) && !admitted(max_probe, *x10, false, 1.0))
                        return false;
                }
                std::unique_ptr<FlatZincSpace> zero = model(10.0, true);
                if (admitted(FloatVal(10.0), *zero, true, 0.0) || !admitted(FloatVal(9.0), *zero, true, 0.0) ||
                    admitted(FloatVal(11.0), *x10, false, 1.0) || !admitted(FloatVal(11.1), *x10, false, 1.0))
                    return false;
                // Neither 1 - 0.1 nor 0.5 + 0.1 is a float. The float nearest to
                // each on the improving side improves by more than the step and
                // must be admitted; its neighbour towards the incumbent must not.
                const FloatVal below = FloatVal(1.0) - 0.1;
                const FloatVal above = FloatVal(0.5) + 0.1;
                std::unique_ptr<FlatZincSpace> m1 = model(1.0, true, 0.1);
                std::unique_ptr<FlatZincSpace> x05 = model(0.5, false, 0.1);
                if (!m1 || !x05 || !(below.min() < below.max()) || !(above.min() < above.max()) ||
                    !admitted(below.min(), *m1, true, 0.1) || admitted(below.max(), *m1, true, 0.1) ||
                    !admitted(above.max(), *x05, false, 0.1) || admitted(above.min(), *x05, false, 0.1))
                    return false;
                // The relative step 0.5 cuts at -0.5 -/+ 0.25 for a negative
                // incumbent, and next to an incumbent at 0.
                std::unique_ptr<FlatZincSpace> rm = model(-0.5, true, 0.0, 0.5);
                std::unique_ptr<FlatZincSpace> rx = model(-0.5, false, 0.0, 0.5);
                std::unique_ptr<FlatZincSpace> r0 = model(0.0, true, 0.0, 0.5);
                if (!rm || !rx || !r0 || !admitted(std::nextafter(-0.75, -1.0), *rm, true, 0.0, 0.5) ||
                    admitted(-0.75, *rm, true, 0.0, 0.5) ||
                    !admitted(std::nextafter(-0.25, 0.0), *rx, false, 0.0, 0.5) ||
                    admitted(-0.25, *rx, false, 0.0, 0.5) ||
                    !admitted(std::nextafter(0.0, -1.0), *r0, true, 0.0, 0.5) || admitted(0.0, *r0, true, 0.0, 0.5))
                    return false;

                FloatVal before = m9->fv[m9->opt_var()].val();
                FloatVal before_other = m10->fv[m10->opt_var()].val();
                (void)m9->compare(*m10);
                if ((m9->fv[m9->opt_var()].val().min() != before.min()) ||
                    (m9->fv[m9->opt_var()].val().max() != before.max()) ||
                    (m10->fv[m10->opt_var()].val().min() != before_other.min()) ||
                    (m10->fv[m10->opt_var()].val().max() != before_other.max()))
                    return false;
                std::unique_ptr<FlatZincSpace> different_step = model(10.0, true, 0.0);
                try {
                    (void)m10->compare(*different_step);
                    return false;
                } catch (const SpaceIncompatibleObjectives&) {
                    // Expected
                }
                std::unique_ptr<FlatZincSpace> different_rel_step = model(10.0, true, 1.0, 0.5);
                try {
                    (void)m10->compare(*different_rel_step);
                    return false;
                } catch (const SpaceIncompatibleObjectives&) {
                    // Expected
                }
                try {
                    (void)m10->compare(*x10);
                    return false;
                } catch (const SpaceIncompatibleObjectives&) {
                    // Expected
                }
                return true;
            }
        };

        FloatObjectiveComparison float_objective_comparison;
#endif

        /// Verify that statistics do not override an explicit Gist mode.
        class GistStatisticsMode : public Base {
        private:
            static Gecode::ScriptMode
            mode(std::vector<std::string> args) {
                Gecode::FlatZinc::FlatZincOptions opt("Gecode/FlatZinc");
                std::string cmd("fzn-gecode");
                int argc = static_cast<int>(args.size()) + 1;
                std::vector<char*> argv(argc);
                argv[0] = const_cast<char*>(cmd.data());
                for (int i = 1; i < argc; i++)
                    argv[i] = const_cast<char*>(args[i - 1].data());
                opt.parse(argc, argv.data());
                return opt.mode();
            }

        public:
            GistStatisticsMode() : Base("FlatZinc::Options::GistStatisticsMode", TestTags::check()) {}

            bool
            run() override {
                return (mode({"-s"}) == Gecode::SM_STATISTICS) && (mode({"-mode", "gist", "-s"}) == Gecode::SM_GIST) &&
                       (mode({"-s", "-mode", "gist"}) == Gecode::SM_GIST);
            }
        };

        GistStatisticsMode gist_statistics_mode;

        /// Rejected input frees every value the parser holds (checked by LeakSanitizer)
        class ParserErrorCleanup : public Base {
        private:
            /// Test that parsing \a source fails with an error containing \a message
            static bool
            fails_with(const std::string& source, const std::string& message) {
                Gecode::FlatZinc::Printer p;
                std::stringstream ss(source);
                std::ostringstream err;
                std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> fg(Gecode::FlatZinc::parse(ss, p, err));
                if ((fg == nullptr) && err.str().contains(message))
                    return true;
                if (opt.log)
                    olog << ind(2) << "Expected \"" << message << "\" for: " << source << '\n' << err.str();
                return false;
            }

        public:
            ParserErrorCleanup() : Base("FlatZinc::ParserErrorCleanup") {}

            bool
            run() override {
                const std::string prefix = "var 1..2:x;var 1..2:y;array[1..2] of int:t=[1,2];";
                // Each source stops at a string literal while the parser holds
                // values of a different kind.
                if (!fails_with("predicate p(int:a,string:r);solve satisfy;", "syntax error"))
                    return false;
                for (const char* rest : {
                         "var 1..3 \"z\";",
                         "var 0.0..1.0 \"z\";",
                         "array[1..2] of set of int:s=[{1},{2,3 \"z\"];",
                         "array[1..2] of float:f=[1.0,2.0 \"z\"];",
                         "array[1..2] of var 1..2:a=[x,y \"z\"];",
                         "array[1..2] of var set of 1..2:a=[{1},{2} \"z\"];",
                         "constraint int_lin_le([1,2 \"z\"],[x,y],1);",
                         "constraint int_lin_le(t,[x,y] \"z\";",
                         "constraint int_le(x,y[1 \"z\"]);",
                         "constraint int_le(x,y[t \"z\"]);",
                         "var 1..3:z::a(1,[2] \"z\";",
                         "var int:z=x \"z\";",
                         "var bool:z=true \"z\";",
                         "var float:z=1.0 \"z\";",
                         "var set of int:z={1} \"z\";",
                     })
                    if (!fails_with(prefix + rest + "solve satisfy;", "syntax error"))
                        return false;
                // Semantic errors, after which array declarations must still
                // free their initializers
                const std::string arrays = "array[1..2] of var 1..2:ia=[x,y];array[1..2] of var bool:ba=[true,false];"
                                           "array[1..2] of var float:fa=[1.0,2.0];"
                                           "array[1..2] of var set of 1..2:sa=[{1},{2}];";
                const std::string size_mismatch = "Initializer size does not match array dimension";
                for (const auto& [rest, message] : std::initializer_list<std::pair<const char*, std::string>>{
                         {"var 1..3:z=1.5;", "Invalid var int initializer"},
                         {"var 0.0..1.0:z=1;", "Invalid var float initializer"},
                         {"array[1..3] of var 1..2:a=[x,y];", size_mismatch},
                         {"array[1..3] of var bool:a=[true,false];", size_mismatch},
                         {"array[1..3] of var float:a=[1.0,2.0];", size_mismatch},
                         {"array[1..3] of var set of 1..2:a=[{1},{2}];", size_mismatch},
                         {"array[0..1] of var 1..2:a=[x,y];", "Arrays must start at 1"},
                         {"array[0..1] of var bool:a=[true,false];", "Arrays must start at 1"},
                         {"array[0..1] of var float:a=[1.0,2.0];", "Arrays must start at 1"},
                         {"array[0..1] of var set of 1..2:a=[{1},{2}];", "Arrays must start at 1"},
                     }) {
                    std::string source = prefix;
                    source += rest;
                    source += arrays;
                    source += "solve satisfy;";
                    if (!fails_with(source, message))
                        return false;
                }
                return true;
            }
        };

        ParserErrorCleanup parser_error_cleanup;

#ifndef GECODE_HAS_GIST
        /// Verify that unavailable Gist mode is rejected instead of running search.
        FlatZincErrorTest gist_unavailable(TestTags::check(), "Options::GistUnavailable",
                                           "var 1..1: x :: output_var;\nsolve satisfy;\n", {"-mode", "gist", "-s"},
                                           "Gist mode is unavailable in this build");
#endif

    } // namespace

    FlatZincTest::FlatZincTest(const std::string& name, const std::string& source, const std::string& expected,
                               bool all_solutions, std::vector<std::string> cmdline_opt, OutputCheck check,
                               BeforeRun before)
        : FlatZincTest(TestTags::standard(), name, source, expected, all_solutions, std::move(cmdline_opt),
                       std::move(check), std::move(before)) {}

    FlatZincTest::FlatZincTest(TestTags tags, const std::string& name, const std::string& source,
                               const std::string& expected, bool all_solutions, std::vector<std::string> cmdline_opt,
                               OutputCheck check, BeforeRun before)
        : Base("FlatZinc::" + name, tags), _name(name), _source(source), _expected(expected),
          _all_solutions(all_solutions), _cmdline_opt(std::move(cmdline_opt)), _check(std::move(check)),
          _before(std::move(before)) {}

    FlatZincErrorTest::FlatZincErrorTest(const std::string& name, const std::string& source,
                                         std::vector<std::string> cmdline_opt, std::string expected_message)
        : FlatZincErrorTest(TestTags::standard(), name, source, std::move(cmdline_opt), std::move(expected_message)) {}

    FlatZincErrorTest::FlatZincErrorTest(TestTags tags, const std::string& name, const std::string& source,
                                         std::vector<std::string> cmdline_opt, std::string expected_message)
        : FlatZincTest(tags, name, source, "", false, std::move(cmdline_opt)),
          _expected_message(std::move(expected_message)) {}

    bool
    FlatZincTest::run() {
        using namespace Gecode;
        Support::Timer t_total;
        t_total.start();
        Gecode::FlatZinc::FlatZincOptions fznopt("Gecode/FlatZinc");
        if (!_cmdline_opt.empty()) {
            std::string cmd("fzn-gecode");
            int argc = static_cast<int>(_cmdline_opt.size()) + 1;
            std::vector<char*> argv(argc);
            argv[0] = const_cast<char*>(cmd.data());
            for (int i = 1; i < argc; ++i) {
                argv[i] = const_cast<char*>(_cmdline_opt[i - 1].data());
            }
            fznopt.parse(argc, argv.data());
        }
        fznopt.all_solutions(_all_solutions);
        Gecode::FlatZinc::Printer p;
        try {
            if (_before) {
                _before();
            }
            std::stringstream ss(_source);
            Rnd random = fznopt.rnd();
            std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> fg(Gecode::FlatZinc::parse(ss, p, olog, nullptr, random));

            if (fg) {
                fg->create_branchers(p, fg->solve_annotations(), fznopt, false, olog);
                fg->shrink_arrays(p);
                std::ostringstream os;
                fg->run(os, p, fznopt, t_total);

                const std::string output = os.str();
                fg.reset();
                if (_check ? _check(output) : (_expected == output)) {
                    return true;
                }
                if (opt.log)
                    olog << "FlatZinc produced the following output:\n" << output << "\n";
                return false;
            }
            if (opt.log)
                olog << "Could not parse input\n";
            return false;

        } catch (Gecode::FlatZinc::Error& e) {
            if (opt.log)
                olog << ind(2) << "FlatZinc error : " << e.to_string() << '\n';
            return false;
        }
        return true;
    }

    bool
    FlatZincErrorTest::run() {
        using namespace Gecode;
        Support::Timer t_total;
        t_total.start();
        Gecode::FlatZinc::FlatZincOptions fznopt("Gecode/FlatZinc");
        if (!_cmdline_opt.empty()) {
            std::string cmd("fzn-gecode");
            int argc = static_cast<int>(_cmdline_opt.size()) + 1;
            std::vector<char*> argv(argc);
            argv[0] = const_cast<char*>(cmd.data());
            for (int i = 1; i < argc; ++i) {
                argv[i] = const_cast<char*>(_cmdline_opt[i - 1].data());
            }
            fznopt.parse(argc, argv.data());
        }
        Gecode::FlatZinc::Printer p;
        std::ostringstream os;
        try {
            std::stringstream ss(_source);
            std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> fg(Gecode::FlatZinc::parse(ss, p, olog));
            if (fg) {
                fg->create_branchers(p, fg->solve_annotations(), fznopt, false, olog);
                fg->shrink_arrays(p);
                fg->run(os, p, fznopt, t_total);
            }
            return false;
        } catch (Gecode::FlatZinc::Error& e) {
            const std::string& message = e.to_string();
            if (opt.log)
                olog << ind(2) << "Expected FlatZinc error : " << message << '\n';
            return (!os.str().contains("----------")) &&
                   (_expected_message.empty() || (message.contains(_expected_message)));
        } catch (Gecode::Exception& e) {
            const std::string message = e.what();
            if (opt.log)
                olog << ind(2) << "Expected Gecode exception : " << message << '\n';
            return (!os.str().contains("----------")) &&
                   (_expected_message.empty() || (message.contains(_expected_message)));
        }
        return false;
    }

} // namespace Test::FlatZinc

// STATISTICS: test-flatzinc
