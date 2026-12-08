/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2004
 *
 *  Bugfixes provided by:
 *     Olof Sivertsson <olsi0767@student.uu.se>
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

#include <string>

using namespace Gecode;

class BIBDOptions : public ModelOptions {
public:
    int v, k, lambda;
    int b, r;

    void
    derive() {
        b = (v * (v - 1) * lambda) / (k * (k - 1));
        r = (lambda * (v - 1)) / (k - 1);
    }

    BIBDOptions(const char* s, int v0, int k0, int lambda0) : ModelOptions(s), v(v0), k(k0), lambda(lambda0) {
        derive();
    }

    void
    parse(int& argc, char* argv[]) {
        ModelOptions::parse(argc, argv);
        if (argc < 4)
            return;
        v = atoi(argv[1]);
        k = atoi(argv[2]);
        lambda = atoi(argv[3]);
        derive();
    }

    void
    help() override {
        ModelOptions::help();
        std::cerr << "\t(unsigned int) default: " << v << '\n'
                  << "\t\tparameter v" << '\n'
                  << "\t(unsigned int) default: " << k << '\n'
                  << "\t\tparameter k" << '\n'
                  << "\t(unsigned int) default: " << lambda << '\n'
                  << "\t\tparameter lambda" << '\n';
    }
};

enum { SYMMETRY_NONE, SYMMETRY_LEX, SYMMETRY_LDSB };

/**
 * \file
 * \brief %Example: Balanced incomplete block design (%BIBD)
 *
 * See problem 28 at http://www.csplib.org/.
 *
 * \ingroup Example
 */
static Model
bibd(const BIBDOptions& opt) {
    Model model;
    auto p = model.bool_vars(opt.v * opt.b);
    auto m = model.matrix(p, opt.b, opt.v);

    for (int i = 0; i < opt.v; i++)
        linear(model, IntArgs::create(opt.b, 1, 0), m.row(i), IRT_EQ, opt.r);

    for (int j = 0; j < opt.b; j++)
        linear(model, IntArgs::create(opt.v, 1, 0), m.column(j), IRT_EQ, opt.k);

    for (int i1 = 0; i1 < opt.v; i1++)
        for (int i2 = i1 + 1; i2 < opt.v; i2++) {
            auto products = model.bool_vars(opt.b);
            for (int j = 0; j < opt.b; j++)
                rel(model, m(j, i1), BOT_AND, m(j, i2), products[j]);
            linear(model, IntArgs::create(opt.b, 1, 0), products, IRT_EQ, opt.lambda);
        }

    if (opt.symmetry() == SYMMETRY_LDSB) {
        branch(model, p, BOOL_VAR_NONE(), BOOL_VAL_MIN(), {rows_interchange(m), columns_interchange(m)});
    } else {
        if (opt.symmetry() == SYMMETRY_LEX) {
            for (int i = 1; i < opt.v; i++)
                rel(model, m.row(i), IRT_LQ, m.row(i - 1));
            for (int j = 1; j < opt.b; j++)
                rel(model, m.column(j), IRT_LQ, m.column(j - 1));
        }
        branch(model, p, BOOL_VAR_NONE(), BOOL_VAL_MIN());
    }

    ModelOutputFormat numeric;
    numeric.boolalpha = false;
    output_text(model, "\tBIBD(" + std::to_string(opt.v) + "," + std::to_string(opt.k) + "," +
                           std::to_string(opt.lambda) + ")\n");
    for (int i = 0; i < opt.v; i++) {
        output_text(model, "\t\t");
        for (int j = 0; j < opt.b; j++) {
            output(model, m(j, i), numeric);
            output_text(model, " ");
        }
        output_text(model, "\n");
    }
    output_text(model, "\n");
    return model;
}

int
main(int argc, char* argv[]) {
    BIBDOptions opt("BIBD", 7, 3, 60);
    opt.symmetry(SYMMETRY_LEX);
    opt.symmetry(SYMMETRY_NONE, "none");
    opt.symmetry(SYMMETRY_LEX, "lex");
    opt.symmetry(SYMMETRY_LDSB, "ldsb");
    opt.parse(argc, argv);

    Model model = bibd(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
