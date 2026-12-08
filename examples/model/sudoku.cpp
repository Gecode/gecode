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

using namespace Gecode;

static Model
sudoku(const ModelOptions&) {
    static const char puzzle[] = "530070000600195000098000060800060003400803001700020006060000280000419005000080079";
    Model model;
    auto cells = model.int_vars(81, 1, 9);
    auto grid = model.matrix(cells, 9, 9);
    for (int i = 0; i < 9; i++) {
        distinct(model, grid.row(i), IPL_DOM);
        distinct(model, grid.column(i), IPL_DOM);
    }
    for (int row = 0; row < 9; row += 3)
        for (int column = 0; column < 9; column += 3)
            distinct(model, grid.slice(column, column + 3, row, row + 3), IPL_DOM);
    for (int i = 0; i < 81; i++)
        if (puzzle[i] != '0')
            rel(model, cells[i] == puzzle[i] - '0');
    branch(model, cells, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
    ModelOutputFormat format;
    format.row_indent = 2;
    output_text(model, "  ");
    output(model, grid, format);
    output_text(model, "\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelOptions options("ModelSudoku");
    options.solutions(1);
    options.parse(argc, argv);

    Model model = sudoku(options);
    run_model(options, std::move(model));
}
