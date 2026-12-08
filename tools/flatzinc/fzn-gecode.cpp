/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2007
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

#include <iostream>
#include <fstream>
#include <exception>
#include <memory>
#include <gecode/flatzinc.hh>

using namespace std;
using namespace Gecode;

namespace {
    void
    print_nested_error(const std::exception& error) {
        std::cerr << error.what();
        try {
            std::rethrow_if_nested(error);
        } catch (const FlatZinc::Error& nested) {
            std::cerr << ": " << nested.to_string();
        } catch (const Gecode::Exception& nested) {
            std::cerr << ": " << nested.what();
        } catch (const std::exception& nested) {
            std::cerr << ": ";
            print_nested_error(nested);
        } catch (...) {
            // Ignored: a nested exception of an unknown type adds no message
        }
    }
} // namespace

int
main(int argc, char** argv) {

    Support::Timer t_total;
    t_total.start();
    FlatZinc::FlatZincOptions opt("Gecode/FlatZinc");
    opt.parse(argc, argv);

    if (argc != 2) {
        cerr << "Usage: " << argv[0] << " [options] <file>" << '\n' << std::flush;
        cerr << "       " << argv[0] << " -help for more information" << '\n' << std::flush;
        exit(EXIT_FAILURE);
    }

    const char* filename = argv[1];
    opt.name(filename);

    FlatZinc::Printer p;
    FlatZinc::FlatZincSpace* fg = nullptr;
    Rnd rnd = opt.rnd();
    try {
        fg = new FlatZinc::FlatZincSpace(rnd);
        fg->select_model_route(opt.model_compile_options());
        std::unique_ptr<FlatZinc::FlatZincSpace> parse_target(fg);
        if (!strcmp(filename, "-")) {
            fg = FlatZinc::parse(cin, p, std::cerr, fg, rnd);
        } else {
            fg = FlatZinc::parse(filename, p, std::cerr, fg, rnd);
        }
        if ((fg != nullptr) && parse_target)
            (void)parse_target.release();

        if (fg) {
            fg->create_branchers(p, fg->solve_annotations(), opt, false, std::cerr);
            if (opt.output()) {
                std::ofstream os(opt.output());
                if (!os.good()) {
                    std::cerr << "Could not open file " << opt.output() << " for output." << '\n' << std::flush;
                    exit(EXIT_FAILURE);
                }
                fg->run(os, p, opt, t_total);
                os.close();
            } else {
                fg->run(std::cout, p, opt, t_total);
            }
        } else {
            exit(EXIT_FAILURE);
        }
        delete fg;
    } catch (FlatZinc::Error& e) {
        std::cerr << "Error: " << e.to_string() << '\n' << std::flush;
        return 1;
    } catch (const std::exception& e) {
        std::cerr << "Error: ";
        print_nested_error(e);
        std::cerr << '\n' << std::flush;
        return 1;
    }

    return 0;
}

// STATISTICS: flatzinc-any
