/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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

static Model
golomb_ruler(const ModelSizeOptions& options) {
    const int n = static_cast<int>(options.size());
    Model model;
    const int maximum = (n < 31) ? (1 << (n - 1)) - 1 : Int::Limits::max;
    auto marks = model.int_vars(n, 0, maximum);
    rel(model, marks[0] == 0);
    for (int i = 0; i < n - 1; i++)
        rel(model, marks[i] < marks[i + 1]);

    std::vector<Model::IntExpr> differences;
    differences.reserve(static_cast<std::size_t>((n * n - n) / 2));
    for (int i = 0; i < n - 1; i++)
        for (int j = i + 1; j < n; j++) {
            IntAux difference = model.int_aux(0, maximum);
            rel(model, difference == marks[j] - marks[i]);
            differences.emplace_back(difference);
        }
    distinct(model, differences, options.ipl());
    branch(model, marks, INT_VAR_NONE(), INT_VAL_MIN());
    minimize(model, marks[n - 1]);
    output_text(model, "marks: ");
    output(model, marks);
    output_text(model, "\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions options("ModelGolombRuler");
    options.size(6);
    options.solutions(0);
    options.parse(argc, argv);
    if (options.size() == 0)
        return 0;

    Model model = golomb_ruler(options);
    run_model(options, std::move(model));
}
