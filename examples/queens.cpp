/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2001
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

enum { PROP_BINARY, PROP_MIXED, PROP_DISTINCT };

/**
 * \file
 * \brief %Example: n-%Queens puzzle
 *
 * Place n queens on an n times n chessboard such that they do not
 * attack each other.
 *
 * \ingroup Example
 */
static Model
queens_model(const ModelSizeOptions& opt) {
    const int n = static_cast<int>(opt.size());
    Model model;
    auto q = model.int_vars(n, 0, n - 1);
    switch (opt.propagation()) {
    case PROP_BINARY:
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++) {
                rel(model, q[i] != q[j]);
                rel(model, q[i] + i != q[j] + j);
                rel(model, q[i] - i != q[j] - j);
            }
        break;
    case PROP_MIXED:
        for (int i = 0; i < n; i++)
            for (int j = i + 1; j < n; j++) {
                rel(model, q[i] + i != q[j] + j);
                rel(model, q[i] - i != q[j] - j);
            }
        distinct(model, q, opt.ipl());
        break;
    case PROP_DISTINCT:
        distinct(model, q.map_indexed([](IntRef row, int column) { return row + column; }), opt.ipl());
        distinct(model, q.map_indexed([](IntRef row, int column) { return row - column; }), opt.ipl());
        distinct(model, q, opt.ipl());
        break;
    }
    branch(model, q, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
    output_text(model, "queens\t");
    for (int i = 0; i < n; i++) {
        output(model, q[i]);
        output_text(model, (i + 1) % 10 == 0 ? ", \n\t" : ", ");
    }
    output_text(model, "\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("Queens");
    opt.iterations(500);
    opt.size(100);
    opt.propagation(PROP_DISTINCT);
    opt.propagation(PROP_BINARY, "binary", "only binary disequality constraints");
    opt.propagation(PROP_MIXED, "mixed", "single distinct and binary disequality constraints");
    opt.propagation(PROP_DISTINCT, "distinct", "three distinct constraints");
    opt.parse(argc, argv);

    Model model = queens_model(opt);
    run_model(opt, std::move(model));
}

// STATISTICS: example-any
