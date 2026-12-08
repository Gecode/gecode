/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2006
 *     Mikael Zayenz Lagerkvist, 2006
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

    /** \brief Board specifications
     *
     * \relates Domino
     */
    extern const int* specs[];
    /** \brief Number of board specifications
     *
     * \relates Domino
     */
    extern const unsigned int n_examples;

} // namespace

enum { PROP_ELEMENT, PROP_EXTENSIONAL };

/**
 * \file
 * \brief %Example: Solitaire domino
 *
 * The task is to place domino pieces on a board. Each piece covers two
 * fields and has two numbers. There are 28 pieces, from 0-0 to 6-6.
 * The board is set up with a number in each field that must match the
 * number of the domino piece placed on that field.
 *
 * \ingroup Example
 */
static Model
domino_model(const ModelSizeOptions& opt) {

    const int* spec = specs[opt.size()];
    const int width = spec[0];
    const int height = spec[1];
    spec += 2;

    Model model;
    auto x = model.int_vars((width + 1) * height, 0, 28);

    IntArgs board((width + 1) * height);
    for (int i = 0; i < width; i++)
        for (int j = 0; j < height; j++)
            board[j * (width + 1) + i] = spec[j * width + i];

    for (int i = 0; i < height; i++) {
        // The separator column makes sure that a field at the right border is not
        // adjacent to the first field in the next row
        board[i * (width + 1) + 8] = -1;
        rel(model, x[i * (width + 1) + 8] == 28);
    }

    auto p1 = model.int_vars(28, 0, (width + 1) * height - 1);
    auto p2 = model.int_vars(28, 0, (width + 1) * height - 1);

    if (opt.propagation() == PROP_ELEMENT) {
        int domino_count = 0;
        const int max_position = (width + 1) * height - 1;
        int possible_diffs_a[] = {1, width + 1};
        const IntSet possible_diffs(possible_diffs_a, 2);
        for (int i = 0; i <= 6; i++)
            for (int j = i; j <= 6; j++) {
                const IntRef first = p1[domino_count];
                const IntRef second = p2[domino_count];
                auto difference = model.int_aux(-max_position, max_position);
                auto diff = model.int_aux(1, width + 1);
                rel(model, difference == first - second);
                dom(model, diff, possible_diffs);
                abs(model, difference, diff, IPL_DOM);
                if (i == j)
                    rel(model, first < second);
                // A constant-board element needs a variable result fixed to the value.
                element(model, board, first, model.int_aux(i, i));
                element(model, board, second, model.int_aux(j, j));
                element(model, x, first, 0, domino_count);
                element(model, x, second, 0, domino_count);
                domino_count++;
            }
    } else {
        int domino_count = 0;
        for (int i = 0; i <= 6; i++)
            for (int j = i; j <= 6; j++) {
                TupleSet placements(2);
                for (int pos = 0; pos < (width + 1) * height; pos++) {
                    if ((pos + 1) % (width + 1) != 0) {
                        if (board[pos] == i && board[pos + 1] == j)
                            placements.add(IntArgs({pos, pos + 1}));
                        if (board[pos] == j && board[pos + 1] == i && i != j)
                            placements.add(IntArgs({pos + 1, pos}));
                    }
                    if (pos / (width + 1) < height - 1) {
                        if (board[pos] == i && board[pos + width + 1] == j)
                            placements.add(IntArgs({pos, pos + width + 1}));
                        if (board[pos] == j && board[pos + width + 1] == i && i != j)
                            placements.add(IntArgs({pos + width + 1, pos}));
                    }
                }
                placements.finalize();
                const IntRef first = p1[domino_count];
                const IntRef second = p2[domino_count];
                extensional(model, {first, second}, placements);
                element(model, x, first, 0, domino_count);
                element(model, x, second, 0, domino_count);
                domino_count++;
            }
    }

    std::vector<IntRef> ps;
    ps.reserve(56);
    for (int i = 0; i < 28; i++) {
        ps.push_back(p1[i]);
        ps.push_back(p2[i]);
    }
    branch(model, ps, INT_VAR_NONE(), INT_VAL_MIN());

    output_callback(model, "domino", {x}, [x, width, height](ModelOutputContext& context) {
        for (int h = 0; h < height; h++) {
            context.stream() << "\t";
            for (int w = 0; w < width; w++) {
                int val = context.var(x[h * (width + 1) + w]).min();
                char c = val < 10 ? static_cast<char>('0' + val) : static_cast<char>('A' + (val - 10));
                context.stream() << c;
            }
            context.stream() << '\n';
        }
        context.stream() << '\n';
    });
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("Domino");
    opt.size(0);
    opt.propagation(PROP_ELEMENT);
    opt.propagation(PROP_ELEMENT, "element");
    opt.propagation(PROP_EXTENSIONAL, "extensional");
    opt.parse(argc, argv);
    if (opt.size() >= n_examples) {
        std::cerr << "Error: size must be between 0 and " << n_examples - 1 << '\n';
        return 1;
    }

    Model model = domino_model(opt);
    run_model(opt, std::move(model));
    return 0;
}
namespace {

    /** \name Puzzle specifications
     *
     * \relates Domino
     */
    //@{

    /// %Example 0
    const int domino0[] = { // width*height of the board
        8, 7,
        // the board itself
        2, 1, 0, 3, 0, 4, 5, 5, 6, 2, 0, 6, 3, 1, 4, 0, 3, 2, 3, 6, 2, 5, 4, 3, 5, 4, 5, 1, 1, 2, 1, 2, 0, 0, 1, 5, 0,
        5, 4, 4, 4, 6, 2, 1, 3, 6, 6, 1, 4, 2, 0, 6, 5, 3, 3, 6};

    /// %Example 1
    const int domino1[] = { // width*height of the board
        8, 7,
        // the board itself
        5, 1, 2, 4, 6, 2, 0, 5, 6, 6, 4, 3, 5, 0, 1, 5, 2, 0, 4, 0, 4, 0, 5, 0, 6, 1, 3, 6, 3, 5, 4, 3, 3, 1, 0, 1, 2,
        2, 1, 4, 3, 6, 6, 2, 4, 0, 5, 4, 1, 3, 6, 1, 2, 3, 5, 2};

    /// %Example 2
    const int domino2[] = { // width*height of the board
        8, 7,
        // the board itself
        4, 4, 5, 4, 0, 3, 6, 5, 1, 6, 0, 1, 5, 3, 4, 1, 2, 6, 2, 2, 5, 3, 6, 0, 1, 3, 0, 6, 4, 4, 2, 3, 3, 5, 5, 2, 4,
        2, 2, 1, 2, 1, 3, 3, 5, 6, 6, 1, 5, 1, 6, 0, 0, 0, 4, 0};

    /// %Example 3
    const int domino3[] = { // width*height of the board
        8, 7,
        // the board itself
        3, 0, 2, 3, 3, 4, 4, 3, 6, 5, 3, 4, 2, 0, 2, 1, 6, 5, 1, 2, 3, 0, 2, 0, 4, 5, 4, 1, 6, 6, 2, 5, 4, 3, 6, 1, 0,
        4, 5, 5, 1, 3, 2, 5, 6, 0, 0, 1, 0, 5, 4, 6, 2, 1, 6, 1};

    /// %Example 4
    const int domino4[] = { // width*height of the board
        8, 7,
        // the board itself
        4, 1, 5, 2, 4, 4, 6, 2, 2, 5, 6, 1, 4, 6, 0, 2, 6, 5, 1, 1, 0, 1, 4, 3, 6, 2, 1, 1, 3, 2, 0, 6, 3, 6, 3, 3, 5,
        5, 0, 5, 3, 0, 1, 0, 0, 5, 4, 3, 3, 2, 4, 5, 4, 2, 6, 0};

    /// %Example 5
    const int domino5[] = { // width*height of the board
        8, 7,
        // the board itself
        4, 1, 2, 1, 0, 2, 4, 4, 5, 5, 6, 6, 0, 4, 6, 3, 6, 0, 5, 1, 1, 0, 5, 3, 3, 4, 2, 2, 0, 3, 1, 2, 3, 6, 5, 6, 1,
        2, 3, 2, 2, 5, 0, 6, 6, 3, 3, 5, 4, 1, 0, 0, 4, 1, 4, 5};

    /// List of specifications
    const int* specs[] = {domino0, domino1, domino2, domino3, domino4, domino5};
    /// Number of specifications
    const unsigned n_examples = sizeof(specs) / sizeof(int*);
    //@}

} // namespace

// STATISTICS: example-any
