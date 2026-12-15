/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *     Guido Tack <tack@gecode.dev>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2005
 *     Guido Tack, 2005
 *     Christian Schulte, 2005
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
 */

#include <gecode/model/driver.hh>

#include <cctype>
#include <cmath>
#include <optional>
#include <string>

using namespace Gecode;

#include "sudoku-instances.hh"

/**
 * \file
 * \brief %Example: Solving %Sudoku puzzles using integer constraints
 *
 * The instance is either the number of a built-in instance or a file in
 * the format of the scaled sudoku corpus: a line such as
 * <tt># size=6 box=3x2</tt>, then the rows of the grid with \c . for
 * blank cells and the symbols \c 1-9, \c A-Z, and \c 0 for the values 1
 * to 36.
 *
 * \ingroup Example
 */
static Model
sudoku_model(const InstanceOptions& opt, const SudokuInstance& si) {
    const int nn = si.nn;
    Model model;
    auto x = model.int_vars(nn * nn, 1, nn);
    auto m = model.matrix(x, nn, nn);
    for (int i = 0; i < nn; i++) {
        distinct(model, m.row(i), opt.ipl());
        distinct(model, m.column(i), opt.ipl());
    }
    for (int i = 0; i < nn; i += si.bw)
        for (int j = 0; j < nn; j += si.bh)
            distinct(model, m.slice(i, i + si.bw, j, j + si.bh), opt.ipl());
    for (int i = 0; i < nn; i++)
        for (int j = 0; j < nn; j++)
            if (int value = si.givens[j * nn + i])
                rel(model, m(i, j) == value);

    branch(model, x, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_MIN());
    output_callback(model, "sudoku", {x}, [x, nn](ModelOutputContext& context) {
        context.stream() << "  ";
        for (std::size_t i = 0; i < x.size(); i++) {
            const IntVar value = context.var(x[i]);
            if (value.assigned()) {
                print_value(context.stream(), value.val());
                context.stream() << " ";
            } else {
                context.stream() << ". ";
            }
            if ((i + 1) % nn == 0)
                context.stream() << '\n' << "  ";
        }
        context.stream() << '\n';
    });
    return model;
}

/// Return the instance in \a opt, or nothing after reporting why there is none
static std::optional<SudokuInstance>
read_instance(const InstanceOptions& opt) {
    try {
        SudokuInstance si(opt);
        if (si.valid())
            return si;
        std::cerr << "Error: instance must be a number between 0 and " << n_examples - 1 << " or a file" << '\n';
    } catch (const Instance::Error& e) {
        std::cerr << e.what() << '\n';
    }
    return std::nullopt;
}

int
main(int argc, char* argv[]) {
    ModelDriverOptions<InstanceOptions> opt("Sudoku", instance_spec);
    opt.instance("0");
    opt.ipl(IPL_DOM);
    opt.solutions(1);
    opt.parse(argc, argv);
    const std::optional<SudokuInstance> si = read_instance(opt);
    if (!si)
        return 1;

    run_model(opt, sudoku_model(opt, *si));
    return 0;
}

// STATISTICS: example-any
