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

using namespace Gecode;

enum { MODEL_SINGLE, MODEL_CARRY };

/**
 * \file
 * \brief %Example: DONALD+GERALD=ROBERT puzzle
 *
 * Well-known cryptoarithmetic puzzle of unknown origin.
 *
 * \ingroup Example
 */
static Model
donald_model(const ModelOptions& opt) {
    Model model;
    auto letters = model.int_vars(10, 0, 9);
    rel(model, letters[0] != 0);
    rel(model, letters[5] != 0);
    rel(model, letters[7] != 0);
    distinct(model, letters, opt.ipl());

    switch (opt.model()) {
    case MODEL_SINGLE:
        linear(model, IntArgs({100002, 0, 1000, 200, 20, 100000, 9900, -99010, -1000, -1}), letters, IRT_EQ, 0,
               opt.ipl());
        break;
    case MODEL_CARRY: {
        auto carry = model.int_vars(5, 0, 1);
        linear(model, IntArgs({2, -1, -10}), {letters[0], letters[9], carry[0]}, IRT_EQ, 0, opt.ipl());
        linear(model, IntArgs({1, 2, -1, -10}), {carry[0], letters[4], letters[7], carry[1]}, IRT_EQ, 0, opt.ipl());
        linear(model, IntArgs({1, 2, -1, -10}), {carry[1], letters[3], letters[6], carry[2]}, IRT_EQ, 0, opt.ipl());
        linear(model, IntArgs({1, 1, 1, -1, -10}), {carry[2], letters[2], letters[7], letters[8], carry[3]}, IRT_EQ, 0,
               opt.ipl());
        linear(model, IntArgs({1, 1, -10}), {carry[3], letters[6], carry[4]}, IRT_EQ, 0, opt.ipl());
        linear(model, IntArgs({1, 1, 1, -1}), {carry[4], letters[0], letters[5], letters[7]}, IRT_EQ, 0, opt.ipl());
        break;
    }
    default:
        GECODE_NEVER;
    }

    branch(model, letters, INT_VAR_SIZE_MIN(), INT_VAL_MAX());
    ModelOutputFormat format;
    format.separator = ", ";
    output_text(model, "\t{");
    output(model, letters, format);
    output_text(model, "}\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelOptions opt("Donald+Gerald=Robert");
    opt.model(MODEL_SINGLE);
    opt.model(MODEL_SINGLE, "single", "use single linear equation");
    opt.model(MODEL_CARRY, "carry", "use carry");
    opt.solutions(0);
    opt.iterations(1500);
    opt.parse_strict(argc, argv);

    Model model = donald_model(opt);
    run_model(opt, std::move(model));
}

// STATISTICS: example-any
