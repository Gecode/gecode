/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2006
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

#include <cctype>
#include <cmath>
#include <cstring>
#include <vector>

using namespace Gecode;

namespace {
    // Square matrices of characters: a digit or letter is the number of mines next to
    // that field, and a dot is a field with an unknown number (or a mine)
    const char* specs[] = {"..2.3."
                           "2....."
                           "..24.3"
                           "1.34.."
                           ".....3"
                           ".3.3..",
                           ".2.211.."
                           "..4.2..2"
                           "2..2..3."
                           "2.22.3.3"
                           "..1...4."
                           "1...2..3"
                           ".2.22.3."
                           "1.1..1.1",
                           "1..2.2.2.."
                           ".32...4..1"
                           "...13...4."
                           "3.1...3..."
                           ".21.1..3.2"
                           ".3.2..2.1."
                           "2..32..2.."
                           ".3...32..3"
                           "..3.33...."
                           ".2.2...22.",
                           "2...3.1."
                           ".5.4...1"
                           "..5..4.."
                           "2...4.5."
                           ".2.4...2"
                           "..5..4.."
                           "2...5.4."
                           ".3.3...2",
                           "0.0.1..11."
                           "1.2.2.22.."
                           "......2..2"
                           ".23.11...."
                           "0......2.1"
                           "...22.1..."
                           ".....3.32."
                           ".5.2...3.1"
                           ".3.1..3..."
                           ".2...12..0",
                           ".21.2.2..."
                           ".4..3...53"
                           "...4.44..3"
                           "4.4..5.6.."
                           "..45....54"
                           "34....55.."
                           "..4.4..5.5"
                           "2..33.6..."
                           "36...3..4."
                           "...4.2.21.",
                           ".32..1.."
                           "....1..3"
                           "3..2...4"
                           ".5...5.."
                           "..6...5."
                           "3...5..4"
                           "2..5...."
                           "..2..34.",
                           ".1.....3."
                           "...343..."
                           "244...443"
                           "...4.4..."
                           ".4.4.3.6."
                           "...4.3..."
                           "123...133"
                           "...322..."
                           ".2.....3.",
                           "......."
                           ".23435."
                           ".1...3."
                           "...5..."
                           ".1...3."
                           ".12234."
                           ".......",
                           "2...2...2"
                           ".4.4.3.4."
                           "..4...1.."
                           ".4.3.3.4."
                           "2.......2"
                           ".5.4.5.4."
                           "..3...3.."
                           ".4.3.5.6."
                           "2...1...2"};
    const unsigned int n_examples = sizeof(specs) / sizeof(char*);

    int
    spec_size(const char* s) {
        return static_cast<int>(std::sqrt(static_cast<float>(std::strlen(s))));
    }

    int
    mine_field(const char* s, int n, int i, int j) {
        char c = s[i * n + j];
        if (!std::isalnum(c))
            return -1;
        if (std::isdigit(c))
            return c - '0';
        if (std::islower(c))
            c = static_cast<char>(std::toupper(c));
        int result = (c - 'A') + 10;
        return result > n ? 0 : result;
    }
} // namespace

/**
 * \file
 * \brief %Example: Minesweeper
 *
 * This is the classical MineSweeper game.
 *
 * The instances are taken from
 *   http://www.janko.at/Raetsel/Minesweeper/index.htm
 *
 * \ingroup Example
 */
static Model
minesweeper_model(const ModelSizeOptions& opt) {
    const char* spec = specs[opt.size()];
    const int size = spec_size(spec);
    Model model;
    auto b = model.bool_vars(size * size);
    for (int h = 0; h < size; h++)
        for (int w = 0; w < size; w++) {
            int value = mine_field(spec, size, h, w);
            if (value != -1) {
                rel(model, b[h * size + w], IRT_EQ, 0);
                std::vector<BoolRef> around;
                for (int ix = std::max(0, w - 1); ix <= w + 1 && ix < size; ix++)
                    for (int iy = std::max(0, h - 1); iy <= h + 1 && iy < size; iy++)
                        if (ix != w || iy != h)
                            around.push_back(b[iy * size + ix]);
                linear(model, IntArgs::create(static_cast<int>(around.size()), 1, 0), around, IRT_EQ, value);
            }
        }
    branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MAX());
    output_callback(model, "minesweeper", {{}, b}, [spec, size, b](ModelOutputContext& context) {
        for (int h = 0; h < size; h++) {
            context.stream() << '\t';
            for (int w = 0; w < size; w++) {
                int value = mine_field(spec, size, h, w);
                if (value != -1)
                    context.stream() << value << " ";
                else if (context.value(b[h * size + w]) == 1)
                    context.stream() << "* ";
                else
                    context.stream() << ". ";
            }
            context.stream() << '\n';
        }
        context.stream() << '\n';
    });
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("MineSweeper");
    opt.size(0);
    opt.parse(argc, argv);
    if (opt.size() >= n_examples) {
        std::cerr << "Error: size must be between 0 and " << n_examples - 1 << '\n';
        return 1;
    }

    Model model = minesweeper_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
