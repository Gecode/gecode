/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2011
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

class SchurOptions : public ModelOptions {
public:
    int c, n;
    SchurOptions(const char* s, int c0, int n0) : ModelOptions(s), c(c0), n(n0) {}
    void
    parse(int& argc, char* argv[]) {
        ModelOptions::parse(argc, argv);
        if (argc < 3)
            return;
        c = atoi(argv[1]);
        n = atoi(argv[2]);
    }
    void
    help() override {
        ModelOptions::help();
        std::cerr << "\t(unsigned int) default: " << c << '\n'
                  << "\t\tparameter c (number of boxes)" << '\n'
                  << "\t(unsigned int) default: " << n << '\n'
                  << "\t\tparameter n (number of balls)" << '\n';
    }
};

/**
 * \file
 * \brief %Example: Schur's lemma
 *
 * Put \f$n\f$ balls labeled \f${1,\ldots,n}\f$ into \f$c\f$ boxes such
 * that for any triple of balls \f$\langle x, y, z\rangle\f$ with
 * \f$x+y = z\f$, not all are in the same box.
 *
 * This problem has a solution for \f$c=3\f$ if \f$n < 14\f$.
 *
 * See also problem 15 at http://www.csplib.org/.
 *
 * \ingroup Example
 */
static Model
schurs_lemma_model(const SchurOptions& opt) {
    Model model;
    auto box = model.int_vars(opt.n, 1, opt.c);

    for (int i = 1; i <= opt.n; i++)
        for (int j = 1; i + j <= opt.n; j++)
            rel(model, {box[i - 1], box[j - 1], box[i + j - 1]}, IRT_NQ);
    precede(model, box, IntArgs::create(opt.c, 1));
    branch(model, box, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_MIN());

    ModelOutputFormat format;
    format.separator = ", ";
    output_text(model, "\t{");
    output(model, box, format);
    output_text(model, "}\n");
    return model;
}

int
main(int argc, char* argv[]) {
    SchurOptions opt("Schur's Lemma", 3, 13);
    opt.parse(argc, argv);

    Model model = schurs_lemma_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
