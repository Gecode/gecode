/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2001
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

#include <gecode/model/driver.hh>

#include <vector>

using namespace Gecode;

enum { MODEL_SINGLE, MODEL_CARRY };

/// Print a branching alternative with the name of its letter.
static void
print_letter(const Space&, const Brancher&, unsigned int a, IntVar, int i, const int& n, std::ostream& o) {
    static const char name[8] = {'s', 'e', 'n', 'd', 'm', 'o', 'r', 'y'};
    o << name[i] << ((a == 0) ? " = " : " != ") << n;
}

/**
 * \file
 * \brief %Example: SEND+MORE=MONEY puzzle
 *
 * Well-known cryptoarithmetic puzzle.
 * Henry Dudeney, Strand Magazine, July 1924.
 *
 * \ingroup Example
 */
static Model
money_model(const ModelOptions& opt) {
    Model model;
    auto letters = model.int_vars(8, 0, 9);
    if (opt.trace() != 0) {
        trace(model, letters, opt.trace());
        trace(model, opt.trace());
    }
    rel(model, letters[0] != 0);
    rel(model, letters[4] != 0);
    distinct(model, letters, opt.ipl());

    switch (opt.model()) {
    case MODEL_SINGLE:
        linear(model, IntArgs({1000, 91, -90, 1, -9000, -900, 10, -1}), letters, IRT_EQ, 0, opt.ipl());
        break;
    case MODEL_CARRY: {
        auto carry = model.int_vars(4, 0, 1);
        linear(model, IntArgs({1, 1, -1, -10}), {letters[3], letters[1], letters[7], carry[0]}, IRT_EQ, 0, opt.ipl());
        linear(model, IntArgs({1, 1, 1, -1, -10}), {carry[0], letters[2], letters[6], letters[1], carry[1]}, IRT_EQ, 0,
               opt.ipl());
        linear(model, IntArgs({1, 1, 1, -1, -10}), {carry[1], letters[1], letters[5], letters[2], carry[2]}, IRT_EQ, 0,
               opt.ipl());
        linear(model, IntArgs({1, 1, 1, -1, -10}), {carry[2], letters[0], letters[4], letters[5], carry[3]}, IRT_EQ, 0,
               opt.ipl());
        rel(model, carry[3] == letters[4], opt.ipl());
        break;
    }
    default:
        GECODE_NEVER;
    }

    branch(model, letters, INT_VAR_SIZE_MIN(), INT_VAL_MIN(), nullptr, print_letter);

    ModelOutputFormat format;
    format.separator = ", ";
    output_text(model, "\t{");
    output(model, letters, format);
    output_text(model, "}\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelOptions opt("SEND+MORE=MONEY");
    opt.model(MODEL_SINGLE);
    opt.model(MODEL_SINGLE, "single", "use single linear equation");
    opt.model(MODEL_CARRY, "carry", "use carry");
    opt.solutions(0);
    opt.iterations(20000);
    opt.parse_strict(argc, argv);
    Model model = money_model(opt);
    run_model(opt, std::move(model));
}

// STATISTICS: example-any
