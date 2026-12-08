/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2003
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

namespace {

    void
    print_group(ModelOutputContext& context, Model::IntRefArray group) {
        int sum = 0, square_sum = 0;
        for (IntRef variable : group) {
            const int value = context.value(variable);
            sum += value;
            square_sum += value * value;
            context.stream() << value << ", ";
        }
        context.stream() << " = " << sum << ", " << square_sum;
    }

} // namespace

/**
 * \file
 * \brief %Example: partition numbers into two groups
 *
 * \ingroup Example
 */
static Model
partition_model(const ModelSizeOptions& opt) {
    const int n = opt.size();
    Model model;
    auto x = model.int_vars(n, 1, 2 * n);
    auto y = model.int_vars(n, 1, 2 * n);
    rel(model, x, IRT_LT);
    rel(model, y, IRT_LT);
    rel(model, x[0] < y[0]);

    std::vector<IntRef> xy(x.begin(), x.end());
    xy.insert(xy.end(), y.begin(), y.end());
    distinct(model, xy, opt.ipl());

    IntArgs coefficients(2 * n);
    for (int i = 0; i < n; i++) {
        coefficients[i] = 1;
        coefficients[n + i] = -1;
    }
    linear(model, coefficients, xy, IRT_EQ, 0);

    Model::IntExprArgs sx, sy;
    for (int i = 0; i < n; i++)
        sx << expr(model, sqr(x[i]));
    for (int i = 0; i < n; i++)
        sy << expr(model, sqr(y[i]));

    linear(model, coefficients, Model::IntExprArgs(sx) << sy, IRT_EQ, 0);

    // Redundant constraints
    const int group_sum = 2 * n * (2 * n + 1) / 4;
    const int square_sum = 2 * n * (2 * n + 1) * (4 * n + 1) / 12;
    rel(model, sum(x) == group_sum);
    rel(model, sum(y) == group_sum);
    rel(model, sum(sx) == square_sum);
    rel(model, sum(sy) == square_sum);
    branch(model, xy, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_MIN());

    output_callback(model, "partition", {xy}, [x, y](ModelOutputContext& context) {
        context.stream() << "\t";
        print_group(context, x);
        context.stream() << '\n' << "\t";
        print_group(context, y);
        context.stream() << '\n';
    });
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("Partition");
    opt.size(32);
    opt.ipl(IPL_BND);
    opt.parse(argc, argv);

    Model model = partition_model(opt);
    run_model(opt, std::move(model));
}

// STATISTICS: example-any
