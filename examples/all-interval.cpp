/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2006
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

#include <vector>

using namespace Gecode;

/**
 * \file
 * \brief %Example: All-interval series
 *
 * An all-interval series of length \f$n\f$ is a sequence
 * \f[
 * (x_0,x_1,\ldots,x_{n-1})
 * \f]
 * where each \f$x_i\f$ is an integer between \f$0\f$ and \f$n-1\f$
 * such that the following conditions hold:
 *  - the \f$x_i\f$ are a permutation of \f$\{0,1,\ldots,n-1\}\f$
 *    (that is, they are pairwise distinct and take values from
 *    \f$\{0,1,\ldots,n-1\}\f$).
 *  - the differences between adjacent values \f$(d_1,d_2,\ldots,d_{n-1})\f$
 *    with \f$d_i=\operatorname{abs}(x_i-x_{i-1})\f$ form a permutation of
 *    \f$\{1,2,\ldots,n-1\}\f$.
 *
 * See also problem 7 at http://www.csplib.org/.
 *
 * \ingroup Example
 */
static Model
all_interval_model(const ModelSizeOptions& opt) {
    const int n = opt.size();
    Model model;
    auto x = model.int_vars(n, 0, n - 1);
    auto d = model.int_vars(n - 1, 1, n - 1);

    for (int i = 0; i < n - 1; i++)
        rel(model, d[i] == abs(x[i + 1] - x[i]), opt.ipl());

    distinct(model, x, opt.ipl());
    distinct(model, d, opt.ipl());
    rel(model, x[0] < x[1]);
    rel(model, d[0] > d[n - 2]);
    branch(model, x, INT_VAR_SIZE_MIN(), INT_VAL_SPLIT_MIN());

    output_text(model, "\tx[" + std::to_string(n) + "] = {");
    for (int i = 0; i < n - 1; i++) {
        output(model, x[i]);
        output_text(model, "(");
        output(model, d[i]);
        output_text(model, "),");
    }
    output(model, x[n - 1]);
    output_text(model, "}\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("AllInterval");
    opt.size(1000);
    opt.iterations(5);
    opt.ipl(IPL_BND);
    opt.parse(argc, argv);
    if (opt.size() < 2) {
        std::cerr << "size must be at least 2!" << '\n';
        return -1;
    }

    Model model = all_interval_model(opt);
    run_model(opt, std::move(model));
}

// STATISTICS: example-any
