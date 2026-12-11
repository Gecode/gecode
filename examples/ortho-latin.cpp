/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2004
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

#include <gecode/model/driver.hh>

using namespace Gecode;

/**
 * \file
 * \brief %Example: Orthogonal latin squares
 *
 * \ingroup Example
 */
static Model
ortho_latin_model(const ModelSizeOptions& opt) {
    const int n = opt.size();
    const int nn = n * n;
    Model model;
    auto x1 = model.int_vars(nn, 1, n);
    auto x2 = model.int_vars(nn, 1, n);
    auto m1 = model.matrix(x1, n, n);
    auto m2 = model.matrix(x2, n, n);
    auto z = model.int_auxs(nn, 0, nn - 1);

    distinct(model, z, opt.ipl());
    IntArgs mod(nn);
    IntArgs div(nn);
    for (int i = 0; i < n; i++)
        for (int j = 0; j < n; j++) {
            mod[i * n + j] = j + 1;
            div[i * n + j] = i + 1;
        }
    for (int i = nn; i--;) {
        element(model, div, z[i], x2[i]);
        element(model, mod, z[i], x1[i]);
    }

    for (int i = 0; i < n; i++) {
        distinct(model, m1.row(i), opt.ipl());
        distinct(model, m2.row(i), opt.ipl());
    }
    for (int j = 0; j < n; j++) {
        distinct(model, m1.column(j), opt.ipl());
        distinct(model, m2.column(j), opt.ipl());
    }

    for (int i = 1; i < n; i++)
        rel(model, m2.row(i), IRT_LQ, m1.row(i - 1));

    branch(model, z, INT_VAR_SIZE_MIN(), INT_VAL_SPLIT_MIN());

    ModelOutputFormat format;
    format.separator = "  ";
    format.row_separator = "  \n\t";
    format.width = 2;
    for (auto matrix : {m1, m2}) {
        output_text(model, "\t");
        output(model, matrix, format);
        output_text(model, "  \n\n");
    }
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("OrthoLatinSquare");
    opt.size(7);
    opt.ipl(IPL_DOM);
    opt.parse(argc, argv);

    Model model = ortho_latin_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
