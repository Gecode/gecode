/*
 *  Main authors:
 *     Patrick Pekczynski <pekczynski@ps.uni-sb.de>
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Patrick Pekczynski, 2004
 *     Mikael Zayenz Lagerkvist, 2006
 *     Christian Schulte, 2007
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

#include <cstdlib>
#include <vector>

using namespace Gecode;

class LangfordNumberOptions : public ModelDriverOptions<Options> {
public:
    int k, n;
    LangfordNumberOptions(const char* s, int k0, int n0) : ModelDriverOptions<Options>(s), k(k0), n(n0) {}
    void
    parse(int& argc, char* argv[]) {
        ModelDriverOptions<Options>::parse(argc, argv);
        if (argc < 3)
            return;
        n = atoi(argv[1]);
        k = atoi(argv[2]);
    }
    void
    help() override {
        ModelDriverOptions<Options>::help();
        std::cerr << "\t(unsigned int) default: " << n << '\n'
                  << "\t\tparameter n" << '\n'
                  << "\t(unsigned int) default: " << k << '\n'
                  << "\t\tparameter k" << '\n';
    }
};

enum { PROP_REIFIED, PROP_EXTENSIONAL, PROP_EXTENSIONAL_CHANNEL };

/**
 * \file
 * \brief %Example: Langford's number problem
 *
 * See problem 24 at http://www.csplib.org/.
 *
 * \ingroup Example
 */
static Model
langford_number_model(const LangfordNumberOptions& opt) {

    const int k = opt.k, n = opt.n;
    Model model;
    auto y = model.int_vars(k * n, 1, n);
    switch (opt.propagation()) {
    case PROP_REIFIED: {
        auto pv = model.int_auxs(k * n, 0, k * n - 1);
        for (int i = 0; i < n; i++)
            for (int j = 0; j < k - 1; j++)
                rel(model, pv[j * n + i] + i + 2 == pv[(j + 1) * n + i]);
        distinct(model, pv, opt.ipl());
        for (int i = 0; i < n; i++)
            for (int j = 0; j < k; j++)
                element(model, y, pv[j * n + i], i + 1);
        break;
    }
    case PROP_EXTENSIONAL: {
        IntArgs a(n - 1);
        for (int v = 2; v <= n; v++)
            a[v - 2] = v;
        for (int v = 1; v <= n; v++) {
            if (v > 1)
                a[v - 2] = v - 1;
            REG ra(a), rv(v);
            extensional(model, y, *ra + rv + (ra(v, v) + rv)(k - 1, k - 1) + *ra);
        }
        break;
    }
    case PROP_EXTENSIONAL_CHANNEL: {
        auto bv = model.bool_auxs(k * n * n);
        for (int i = 0; i < n * k; i++) {
            std::vector<Model::BoolExpr> column;
            column.reserve(n);
            for (int v = 0; v < n; v++)
                column.emplace_back(bv[i + n * k * v]);
            channel(model, column, y[i], 1);
        }
        REG r0(0), r1(1);
        for (int v = 1; v <= n; v++) {
            std::vector<Model::BoolExpr> row;
            row.reserve(k * n);
            for (int i = 0; i < k * n; i++)
                row.emplace_back(bv[(v - 1) * n * k + i]);
            // Two occurrences of v are v numbers apart. For v=3 and k=2 this is
            // 0*100010* over the projection of the sequence on v.
            DFA automaton(*r0 + r1 + (r0(v, v) + r1)(k - 1, k - 1) + *r0);
            extensional(model, row, automaton);
        }
        break;
    }
    }
    rel(model, y[0] < y[n * k - 1]);
    branch(model, y, INT_VAR_SIZE_MIN(), INT_VAL_MAX());
    ModelOutputFormat format;
    format.separator = ", ";
    output_text(model, "\t{");
    output(model, y, format);
    output_text(model, "}\n");
    return model;
}

int
main(int argc, char* argv[]) {
    LangfordNumberOptions opt("Langford Numbers", 3, 9);
    opt.ipl(IPL_DOM);
    opt.propagation(PROP_EXTENSIONAL_CHANNEL);
    opt.propagation(PROP_REIFIED, "reified");
    opt.propagation(PROP_EXTENSIONAL, "extensional");
    opt.propagation(PROP_EXTENSIONAL_CHANNEL, "extensional-channel");
    opt.parse(argc, argv);
    if (opt.k < 1) {
        std::cerr << "k must be at least 1!" << '\n';
        return 1;
    }
    if (opt.k > opt.n) {
        std::cerr << "n must be at least k!" << '\n';
        return 1;
    }

    Model model = langford_number_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
