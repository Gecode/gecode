/*
 *  Main authors:
 *     Håkan Kjellerstrand <hakank@bonetmail.com>
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Håkan Kjellerstrand, 2009
 *     Mikael Zayenz Lagerkvist, 2009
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

enum { BRANCH_WORDS, BRANCH_LETTERS };

/**
 * \file
 * \brief %Example: Word-square puzzle
 *
 *  From http://en.wikipedia.org/wiki/Word_square:
 *  A word square is a special case of acrostic. It consists of a set of words,
 *  all having the same number of letters as the total number of words (the
 *  "order" of the square); when the words are written out in a square grid
 *  horizontally, the same set of words can be read vertically.
 *
 * \ingroup Example
 */
static Model
word_square_model(const ModelDriverOptions<FileSizeOptions>& opt) {
    const int word_length = static_cast<int>(opt.size());
    Model model;
    std::vector<IntRef> letters(word_length * word_length);
    auto letter = [&](int row, int column) -> IntRef& { return letters[row * word_length + column]; };
    for (int i = 0; i < word_length; i++)
        for (int j = i; j < word_length; j++)
            letter(i, j) = letter(j, i) = model.int_var('a', 'z');

    const int word_count = dict.words(word_length);
    auto words = model.int_vars(word_length, 0, word_count - 1);
    distinct(model, words, opt.ipl());

    for (int i = 0; i < word_length; i++) {
        IntArgs word_to_letter(word_count);
        for (int word = 0; word < word_count; word++)
            word_to_letter[word] = dict.word(word_length, word)[i];
        for (int j = 0; j < word_length; j++)
            element(model, word_to_letter, words[j], letter(i, j), opt.ipl());
    }

    rel(model, words[0] < words[word_length - 1], opt.ipl());
    switch (opt.branching()) {
    case BRANCH_WORDS:
        branch(model, words, INT_VAR_SIZE_MIN(), INT_VAL_SPLIT_MIN());
        break;
    case BRANCH_LETTERS:
        branch(model, letters, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_MIN());
        break;
    default:
        GECODE_NEVER;
    }

    output_callback(model, "word-square", {letters}, [letters, word_length](ModelOutputContext& context) {
        for (int i = 0; i < word_length; i++) {
            context.stream() << "\t\t";
            for (int j = 0; j < word_length; j++) {
                const IntVar letter = context.var(letters[i * word_length + j]);
                if (letter.assigned())
                    context.stream() << static_cast<char>(letter.val());
                else
                    context.stream() << '.';
            }
            context.stream() << '\n';
        }
        context.stream() << '\n';
    });
    return model;
}

int
main(int argc, char* argv[]) {
    ModelDriverOptions<FileSizeOptions> opt("WordSquare");
    opt.size(6);
    opt.branching(BRANCH_LETTERS);
    opt.branching(BRANCH_WORDS, "words");
    opt.branching(BRANCH_LETTERS, "letters");
    opt.parse(argc, argv);
    dict.init(opt.file());
    if (opt.size() > static_cast<unsigned int>(dict.len())) {
        std::cerr << "Error: size must be between 0 and " << dict.len() << '\n';
        return 1;
    }

    Model model = word_square_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
