/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2011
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
 * \brief %Example: Dominating Queens
 *
 * Place a number of queens on a n times n chessboard such that
 * each squares is either attacked or occupied by a queen.
 *
 * The model is taken from: C. Bessiere, E. Hebrard, B. Hnich,
 * Z. Kiziltan, and T. Walsh, Filtering Algorithms for the NValue
 * Constraint, Constraints, 11(4), 271-293, 2006.
 *
 * \ingroup Example
 */
static Model
dominating_queens_model(const ModelSizeOptions& opt) {
    const int n = static_cast<int>(opt.size());
    Model model;
    // Each field takes the fields that can attack it.
    std::vector<IntRef> b;
    b.reserve(static_cast<std::size_t>(n) * static_cast<std::size_t>(n));
    for (int field = 0; field < n * n; field++) {
        const int field_x = field % n;
        const int field_y = field / n;
        IntArgs attacked;
        for (int i = 0; i < n; i++)
            for (int j = 0; j < n; j++)
                if ((i == field_x) || (j == field_y) || (abs(i - field_x) == abs(j - field_y)))
                    attacked << j * n + i;
        b.push_back(model.int_var(IntSet(attacked)));
    }
    auto q = model.int_var(1, n);

    nvalues(model, b, IRT_LQ, q);

    // According to: P. R. J. Östergard and W. D. Weakley, Values of Domination
    // Numbers of the Queen's Graph, Electronic Journal of Combinatorics,
    // 8:1-19, 2001, for n <= 120, the minimal number of queens is either
    // ceil(n/2) or ceil(n/2 + 1).
    if (n <= 120)
        dom(model, q, IntSet((n + 1) / 2, (n + 1) / 2 + 1));

    branch(model, b, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
    // Try the easier solution first
    branch(model, q, INT_VAL_MAX());
    minimize(model, q);

    output_callback(model, "dominating-queens", {Model::IntExprArgs(b) << q}, [b, q, n](ModelOutputContext& context) {
        context.stream() << "\tNumber of Queens: " << context.var(q) << '\n';
        context.stream() << "\tBoard: {";
        bool assigned = true;
        for (std::size_t i = 0; i < b.size(); i++) {
            if (i != 0)
                context.stream() << ", ";
            const IntVar square = context.var(b[i]);
            assigned = assigned && square.assigned();
            context.stream() << square;
        }
        context.stream() << "}" << '\n';
        if (assigned) {
            std::vector<bool> placed(static_cast<std::size_t>(n * n), false);
            for (IntRef variable : b)
                placed[context.value(variable)] = true;
            for (int j = 0; j < n; j++) {
                context.stream() << "\t\t";
                for (int i = 0; i < n; i++)
                    context.stream() << (placed[j * n + i] ? 'Q' : '.') << ' ';
                context.stream() << '\n';
            }
        }
        context.stream() << '\n';
    });
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("DominatingQueens");
    opt.size(7);
    opt.solutions(0);
    opt.parse(argc, argv);

    Model model = dominating_queens_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
