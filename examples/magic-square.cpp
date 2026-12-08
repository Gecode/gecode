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

enum { BRANCH_SIZE, BRANCH_AFC_SIZE };

/**
 * \file
 * \brief %Example: Magic squares
 *
 * Compute magic squares of arbitrary size
 *
 * See problem 19 at http://www.csplib.org/.
 *
 * \ingroup Example
 */
static Model
magic_square_model(const ModelSizeOptions& opt) {
    const int n = opt.size();
    const int nn = n * n;
    const int sum = nn * (nn + 1) / (2 * n);

    Model model;
    auto x = model.int_vars(nn, 1, nn);
    auto m = model.matrix(x, n, n);
    for (int i = n; i--;) {
        linear(model, m.row(i), IRT_EQ, sum, opt.ipl());
        linear(model, m.column(i), IRT_EQ, sum, opt.ipl());
    }
    // Both diagonals must have the magic sum
    Model::IntExprArgs diagonal1(n), diagonal2(n);
    for (int i = n; i--;) {
        diagonal1[i] = m(i, i);
        diagonal2[i] = m(n - i - 1, i);
    }
    linear(model, diagonal1, IRT_EQ, sum, opt.ipl());
    linear(model, diagonal2, IRT_EQ, sum, opt.ipl());

    distinct(model, x, opt.ipl());
    rel(model, m(0, 0) > m(0, n - 1));
    rel(model, m(0, 0) > m(n - 1, 0));

    switch (opt.branching()) {
    case BRANCH_SIZE:
        branch(model, x, INT_VAR_SIZE_MIN(), INT_VAL_SPLIT_MIN());
        break;
    case BRANCH_AFC_SIZE:
        branch(model, x, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_SPLIT_MIN());
        break;
    }

    ModelOutputFormat format;
    format.row_separator = "  ";
    format.width = 2;
    for (int i = 0; i < n; i++) {
        output_text(model, "\t");
        output(model, m.column(i), format);
        output_text(model, "  \n");
    }
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("MagicSquare");
    opt.iterations(1);
    opt.size(7);
    opt.branching(BRANCH_SIZE);
    opt.branching(BRANCH_SIZE, "size");
    opt.branching(BRANCH_AFC_SIZE, "afc-size");
    opt.parse(argc, argv);

    Model model = magic_square_model(opt);
    run_model(opt, std::move(model));
}

// STATISTICS: example-any
