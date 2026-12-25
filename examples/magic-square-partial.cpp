/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Contributing authors:
 *     Samuel Gagnon <samuel.gagnon92@gmail.com>
 *
 *  Copyright:
 *     Christian Schulte, 2001
 *     Samuel Gagnon, 2018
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

using namespace Gecode;

namespace {
    extern const int* specs[];
    extern const unsigned int n_examples;

    enum { BRANCH_SIZE, BRANCH_AFC_SIZE, BRANCH_CBS_MAX_SD };
} // namespace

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
magic_square_partial_model(const ModelSizeOptions& opt) {
    const int* spec = specs[opt.size()];
    const int n_filled = spec[1];
    const int n = spec[0];
    const int nn = n * n;
    const int sum = nn * (nn + 1) / (2 * n);

    Model model;
    auto x = model.int_vars(nn, 1, nn);
    auto m = model.matrix(x, n, n);

    for (int i = 0; i < n_filled; i++) {
        const int index = 3 * i + 2;
        rel(model, m(spec[index + 1] - 1, spec[index] - 1) == spec[index + 2]);
    }

    IntArgs coefficients(n);
    for (int i = 0; i < n; i++)
        coefficients[i] = 1;
    for (int i = 0; i < n; i++) {
        linear(model, coefficients, m.row(i), IRT_EQ, sum, opt.ipl());
        linear(model, coefficients, m.column(i), IRT_EQ, sum, opt.ipl());
    }

    Model::IntExprArgs diagonal1, diagonal2;
    for (int i = 0; i < n; i++) {
        diagonal1 << m(i, i);
        diagonal2 << m(n - i - 1, i);
    }
    linear(model, coefficients, diagonal1, IRT_EQ, sum, opt.ipl());
    linear(model, coefficients, diagonal2, IRT_EQ, sum, opt.ipl());
    distinct(model, x, opt.ipl());

    switch (opt.branching()) {
    case BRANCH_CBS_MAX_SD:
#ifdef GECODE_HAS_CBS
    {
        branch(model, "magic-square-partial CBS branch", {x}, ModelBrancherCallback([x](ModelBrancherContext& context) {
                   cbs_branch(context.home(), context.var(x));
               }));
    }
#endif
        [[fallthrough]];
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
    opt.size(0);
    opt.branching(BRANCH_SIZE);
    opt.branching(BRANCH_SIZE, "size");
    opt.branching(BRANCH_AFC_SIZE, "afc-size");
#ifdef GECODE_HAS_CBS
    opt.branching(BRANCH_CBS_MAX_SD, "maxSD");
#endif
    opt.parse(argc, argv);

    Model model = magic_square_partial_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

#include "magic-square-partial-instances.hpp"

// STATISTICS: example-any
