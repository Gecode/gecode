/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2001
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

#include <string>
#include <string_view>
#include <vector>

using namespace Gecode;

enum { BRANCH_NONE, BRANCH_INVERSE, BRANCH_SIZE };

namespace {
    /// Post that the letters of \a word sum to \a total
    void
    word_sum(Model& model, Model::IntRefArray letters, std::string_view word, int total, IntPropLevel ipl) {
        Model::IntExprArgs variables;
        for (char letter : word)
            variables << letters[letter - 'a'];
        linear(model, IntArgs::create(variables.size(), 1, 0), variables, IRT_EQ, total, ipl);
    }
} // namespace

/**
 * \file
 * \brief %Example: %Alpha puzzle
 *
 * Well-known cryptoarithmetic puzzle of unknown origin.
 *
 * \ingroup Example
 */
static Model
alpha_model(const ModelOptions& opt) {
    Model model;
    auto letters = model.int_vars(26, 1, 26);
    word_sum(model, letters, "ballet", 45, opt.ipl());
    word_sum(model, letters, "cello", 43, opt.ipl());
    word_sum(model, letters, "concert", 74, opt.ipl());
    word_sum(model, letters, "flute", 30, opt.ipl());
    word_sum(model, letters, "fugue", 50, opt.ipl());
    word_sum(model, letters, "glee", 66, opt.ipl());
    word_sum(model, letters, "jazz", 58, opt.ipl());
    word_sum(model, letters, "lyre", 47, opt.ipl());
    word_sum(model, letters, "oboe", 53, opt.ipl());
    word_sum(model, letters, "opera", 65, opt.ipl());
    word_sum(model, letters, "polka", 59, opt.ipl());
    word_sum(model, letters, "quartet", 50, opt.ipl());
    word_sum(model, letters, "saxophone", 134, opt.ipl());
    word_sum(model, letters, "scale", 51, opt.ipl());
    word_sum(model, letters, "solo", 37, opt.ipl());
    word_sum(model, letters, "song", 61, opt.ipl());
    word_sum(model, letters, "soprano", 82, opt.ipl());
    word_sum(model, letters, "theme", 72, opt.ipl());
    word_sum(model, letters, "violin", 100, opt.ipl());
    word_sum(model, letters, "waltz", 34, opt.ipl());

    distinct(model, letters, opt.ipl());
    switch (opt.branching()) {
    case BRANCH_NONE:
        branch(model, letters, INT_VAR_NONE(), INT_VAL_MIN());
        break;
    case BRANCH_INVERSE: {
        std::vector<IntRef> inverse;
        inverse.reserve(letters.size());
        for (std::size_t i = letters.size(); i-- > 0;)
            inverse.push_back(letters[i]);
        branch(model, inverse, INT_VAR_NONE(), INT_VAL_MIN());
        break;
    }
    case BRANCH_SIZE:
        branch(model, letters, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
        break;
    }

    output_text(model, "\t");
    for (int i = 0; i < 26; i++) {
        output_text(model, std::string(1, static_cast<char>('a' + i)) + "=");
        output(model, letters[i]);
        output_text(model, i + 1 < 26 ? ", " : "\n");
        if ((i + 1) % 8 == 0)
            output_text(model, "\n\t");
    }
    output_text(model, "\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelOptions opt("Alpha");
    opt.solutions(0);
    opt.iterations(10);
    opt.branching(BRANCH_NONE);
    opt.branching(BRANCH_NONE, "none");
    opt.branching(BRANCH_INVERSE, "inverse");
    opt.branching(BRANCH_SIZE, "size");
    opt.parse_strict(argc, argv);

    Model model = alpha_model(opt);
    run_model(opt, std::move(model));
}

// STATISTICS: example-any
