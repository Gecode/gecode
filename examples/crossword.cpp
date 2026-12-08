/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2009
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

#include "scowl.hpp"

using namespace Gecode;

namespace {
    extern const int* grids[];
    extern const unsigned int n_grids;

    enum { MODEL_ELEMENT, MODEL_TUPLESET };

    enum {
        BRANCH_WORDS_AFC,
        BRANCH_LETTERS_AFC,
        BRANCH_LETTERS_AFC_ALL,
        BRANCH_WORDS_ACTION,
        BRANCH_LETTERS_ACTION,
        BRANCH_LETTERS_ACTION_ALL,
        BRANCH_WORDS_CHB,
        BRANCH_LETTERS_CHB,
        BRANCH_LETTERS_CHB_ALL
    };

    void
    print_words(const Space&, const Brancher&, unsigned int a, IntVar, int i, const int& n, std::ostream& os) {
        os << "allwords[" << i << "] " << ((a == 0) ? "<=" : ">") << " " << n;
    }

    IntVarValPrint
    print_letters(int w) {
        return [w](const Space&, const Brancher&, unsigned int a, IntVar, int i, const int& n, std::ostream& os) {
            os << "letters[" << i % w << "," << i / w << "] " << ((a == 0) ? "=" : "!=") << " " << static_cast<char>(n);
        };
    }
} // namespace

/**
 * \file
 * \brief %Example: %Crossword puzzle
 *
 *  Fill crossword grids with words, that is construct a crossword
 *  puzzle. For a recent paper on this classical problem, see:
 *  Crossword Puzzles as a Constraint Problem, Anbulagan and Adi Botea,
 *  CP 2008, pages 550-554, Springer Verlag.
 *
 *  Note that "Modeling and Programming with Gecode" uses this example
 *  as a case study.
 *
 * \ingroup Example
 */
static Model
crossword_model(const ModelDriverOptions<FileSizeOptions>& opt) {

    const int w = grids[opt.size()][0];
    const int h = grids[opt.size()][1];
    const int* g = &grids[opt.size()][2];
    Model model;
    auto letter_array = model.int_vars(w * h, 'a', 'z');
    std::vector<IntRef> letters(letter_array.begin(), letter_array.end());
    auto letter = [&](int x, int y) -> IntRef& { return letters[y * w + x]; };

    IntRef black = model.int_var(0, 0);
    for (int n = *g++; n--;) {
        const int x = *g++, y = *g++;
        letter(x, y) = black;
    }

    std::vector<IntRef> allwords;
    switch (opt.model()) {
    case MODEL_ELEMENT:
        while (int word_length = *g++) {
            const int word_count = dict.words(word_length);
            const int puzzle_words = *g++;
            if (puzzle_words > word_count) {
                rel(model, model.int_var(0, 0) == 1);
                g += 3 * puzzle_words;
                continue;
            }
            auto word_array = model.int_vars(puzzle_words, 0, word_count - 1);
            allwords.insert(allwords.end(), word_array.begin(), word_array.end());
            distinct(model, word_array, opt.ipl());
            for (int d = 0; d < word_length; d++) {
                IntArgs word_to_letter(word_count);
                for (int i = 0; i < word_count; i++)
                    word_to_letter[i] = dict.word(word_length, i)[d];
                for (int i = 0; i < puzzle_words; i++) {
                    const int x = g[3 * i], y = g[3 * i + 1];
                    const bool horizontal = (g[3 * i + 2] == 0);
                    element(model, word_to_letter, word_array[i], horizontal ? letter(x + d, y) : letter(x, y + d),
                            opt.ipl());
                }
            }
            g += 3 * puzzle_words;
        }
        break;
    case MODEL_TUPLESET:
        while (int word_length = *g++) {
            const int word_count = dict.words(word_length);
            const int puzzle_words = *g++;
            if (puzzle_words > word_count) {
                rel(model, model.int_var(0, 0) == 1);
                g += 3 * puzzle_words;
                continue;
            }
            TupleSet tuples(word_length + 1);
            IntArgs tuple(word_length + 1);
            for (int i = 0; i < word_count; i++) {
                for (int d = 0; d < word_length; d++)
                    tuple[d] = dict.word(word_length, i)[d];
                tuple[word_length] = i;
                tuples.add(tuple);
            }
            tuples.finalize(EPK_AUTO);
            auto word_array = model.int_vars(puzzle_words, 0, word_count - 1);
            allwords.insert(allwords.end(), word_array.begin(), word_array.end());
            distinct(model, word_array, opt.ipl());
            for (int i = 0; i < puzzle_words; i++) {
                const int x = *g++, y = *g++;
                const bool horizontal = (*g++ == 0);
                std::vector<IntRef> word;
                word.reserve(word_length + 1);
                for (int d = 0; d < word_length; d++)
                    word.push_back(horizontal ? letter(x + d, y) : letter(x, y + d));
                word.push_back(word_array[i]);
                extensional(model, word, tuples, opt.ipl());
            }
        }
        break;
    default:
        GECODE_NEVER;
    }

    const int branching = opt.branching();
    const double decay = opt.decay();
    switch (branching) {
    case BRANCH_WORDS_AFC:
        branch(model, allwords, INT_VAR_AFC_SIZE_MAX(decay), INT_VAL_SPLIT_MIN(), nullptr, print_words);
        break;
    case BRANCH_LETTERS_AFC:
    case BRANCH_LETTERS_AFC_ALL:
        branch(model, letters, INT_VAR_AFC_SIZE_MAX(decay),
               branching == BRANCH_LETTERS_AFC ? INT_VAL_MIN() : INT_VALUES_MIN(), nullptr, print_letters(w));
        break;
    case BRANCH_WORDS_ACTION:
        branch(model, allwords, INT_VAR_ACTION_SIZE_MAX(decay), INT_VAL_SPLIT_MIN(), nullptr, print_words);
        break;
    case BRANCH_LETTERS_ACTION:
    case BRANCH_LETTERS_ACTION_ALL:
        branch(model, letters, INT_VAR_ACTION_SIZE_MAX(decay),
               branching == BRANCH_LETTERS_ACTION ? INT_VAL_MIN() : INT_VALUES_MIN(), nullptr, print_letters(w));
        break;
    case BRANCH_WORDS_CHB:
        branch(model, allwords, INT_VAR_CHB_SIZE_MAX(), INT_VAL_SPLIT_MIN(), nullptr, print_words);
        break;
    case BRANCH_LETTERS_CHB:
    case BRANCH_LETTERS_CHB_ALL:
        branch(model, letters, INT_VAR_CHB_SIZE_MAX(),
               branching == BRANCH_LETTERS_CHB ? INT_VAL_MIN() : INT_VALUES_MIN(), nullptr, print_letters(w));
        break;
    default:
        GECODE_NEVER;
    }

    output_callback(model, "crossword", {letters}, [letters, w, h](ModelOutputContext& context) {
        for (int y = 0; y < h; y++) {
            context.stream() << '\t';
            for (int x = 0; x < w; x++) {
                const IntVar letter = context.var(letters[y * w + x]);
                if (!letter.assigned())
                    context.stream() << '?';
                else
                    context.stream() << (letter.val() == 0 ? '*' : static_cast<char>(letter.val()));
            }
            context.stream() << '\n';
        }
        context.stream() << '\n' << '\n';
    });
    return model;
}

int
main(int argc, char* argv[]) {
    ModelDriverOptions<FileSizeOptions> opt("Crossword");
    opt.size(10);
    opt.ipl(IPL_VAL);
    opt.model(MODEL_ELEMENT);
    opt.model(MODEL_ELEMENT, "element");
    opt.model(MODEL_TUPLESET, "tuple-set");
    opt.branching(BRANCH_LETTERS_AFC);
    opt.branching(BRANCH_WORDS_AFC, "words-afc");
    opt.branching(BRANCH_LETTERS_AFC, "letters-afc");
    opt.branching(BRANCH_LETTERS_AFC_ALL, "letters-afc-all");
    opt.branching(BRANCH_WORDS_ACTION, "words-action");
    opt.branching(BRANCH_LETTERS_ACTION, "letters-action");
    opt.branching(BRANCH_LETTERS_ACTION_ALL, "letters-action-all");
    opt.branching(BRANCH_WORDS_CHB, "words-chb");
    opt.branching(BRANCH_LETTERS_CHB, "letters-chb");
    opt.branching(BRANCH_LETTERS_CHB_ALL, "letters-chb-all");
    opt.parse(argc, argv);
    dict.init(opt.file());
    if (opt.size() >= n_grids) {
        std::cerr << "Error: size must be between 0 and " << n_grids - 1 << '\n';
        return 1;
    }

    Model model = crossword_model(opt);
    run_model(opt, std::move(model), ModelSolutionRestart::Continue);
    return 0;
}

#include "crossword-instances.hpp"

// STATISTICS: example-any
