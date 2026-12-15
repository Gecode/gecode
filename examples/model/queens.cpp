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
queens(const ModelSizeOptions& options) {
    const int n = static_cast<int>(options.size());
    Model model;
    auto queens = model.int_vars(n, 0, n - 1);
    std::vector<Model::IntExpr> rising, falling;
    for (int column = 0; column < n; column++) {
        rising.push_back(queens[column] + column);
        falling.push_back(queens[column] - column);
    }
    distinct(model, queens);
    distinct(model, rising);
    distinct(model, falling);
    branch(model, queens, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
    output_text(model, "queens: ");
    output(model, queens);
    output_text(model, "\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions options("ModelQueens");
    options.size(8);
    options.solutions(1);
    options.parse(argc, argv);

    Model model = queens(options);
    run_model(options, std::move(model));
}
