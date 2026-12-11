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

#include <algorithm>
#include <exception>
#include <memory>

namespace Test::FlatZinc {

    static_assert(std::is_base_of_v<std::exception, Gecode::FlatZinc::Error>,
                  "FlatZinc errors must be catchable as standard exceptions");
    static_assert(std::is_base_of_v<std::exception, Gecode::FlatZinc::AST::TypeError>,
                  "FlatZinc type errors must be catchable as standard exceptions");

    namespace {

        bool
        nested_message_contains(const std::exception& error, const std::string& expected) {
            if (std::string(error.what()).contains(expected))
                return true;
            try {
                std::rethrow_if_nested(error);
            } catch (const Gecode::FlatZinc::Error& nested) {
                return nested.to_string().contains(expected);
            } catch (const Gecode::Exception& nested) {
                return std::string(nested.what()).contains(expected);
            } catch (const std::exception& nested) {
                return nested_message_contains(nested, expected);
            } catch (...) {
                return false;
            }
            return false;
        }

#ifdef GECODE_HAS_FLOAT_VARS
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

    namespace {
        /// The Model optimization levels every instance test runs at
        constexpr const char* instance_levels[] = {"O0", "O1", "O2", "O3"};

        /// Whether the options \a arguments choose a Model optimization level
        bool
        chooses_level(const std::vector<std::string>& arguments) {
            return std::ranges::any_of(arguments, [](const std::string& argument) {
                return argument == "-model-optimization" || argument == "--model-optimization";
            });
        }
    } // namespace

    bool
    FlatZincTest::run() {
        if (chooses_level(_cmdline_opt))
            return run_at(nullptr);
        for (const char* level : instance_levels)
            if (!run_at(level)) {
                if (opt.log)
                    olog << "FlatZinc test failed at Model level " << level << "\n";
                return false;
            }
        return true;
    }

    bool
    FlatZincTest::run_at(const char* level) {
        using namespace Gecode;
        Support::Timer t_total;
        t_total.start();
        Gecode::FlatZinc::FlatZincOptions fznopt("Gecode/FlatZinc");
        std::vector<std::string> arguments{"fzn-gecode"};
        if (level) {
            arguments.emplace_back("-model-optimization");
            arguments.emplace_back(level);
        }
        arguments.insert(arguments.end(), _cmdline_opt.begin(), _cmdline_opt.end());
        if (arguments.size() > 1) {
            int argc = static_cast<int>(arguments.size());
            std::vector<char*> argv(argc);
            for (int i = 0; i < argc; ++i)
                argv[i] = arguments[i].data();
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
            std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> target =
                std::make_unique<Gecode::FlatZinc::FlatZincSpace>(random);
            target->select_model_route(fznopt.model_compile_options());
            std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> fg(
                Gecode::FlatZinc::parse(ss, p, olog, target.get(), random));
            if (fg)
                (void)target.release();

            if (fg) {
                fg->create_branchers(p, fg->solve_annotations(), fznopt, false, olog);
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
            Rnd random(0);
            std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> target =
                std::make_unique<Gecode::FlatZinc::FlatZincSpace>(random);
            target->select_model_route(fznopt.model_compile_options());
            std::unique_ptr<Gecode::FlatZinc::FlatZincSpace> fg(
                Gecode::FlatZinc::parse(ss, p, olog, target.get(), random));
            if (fg)
                (void)target.release();
            if (fg) {
                fg->create_branchers(p, fg->solve_annotations(), fznopt, false, olog);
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
        } catch (const std::exception& e) {
            if (opt.log)
                olog << ind(2) << "Expected Model error : " << e.what() << '\n';
            return (!os.str().contains("----------")) &&
                   (_expected_message.empty() || nested_message_contains(e, _expected_message));
        }
        return false;
    }

} // namespace Test::FlatZinc

// STATISTICS: test-flatzinc
