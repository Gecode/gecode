/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2001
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

#include <algorithm>
#include <vector>

using namespace Gecode;

enum { PROP_COUNT, PROP_GCC };

/**
 * \file
 * \brief %Example: Magic sequence
 *
 * Find a magic sequence of length \f$n\f$. A magic sequence of
 * length \f$n\f$ is a sequence \f[x_0,x_1, \ldots, x_{n-1}\f]
 * of integers such that for every \f$i=0,\ldots,n-1\f$:
 *  - \f$x_i\f$ is an integer between \f$0\f$ and \f$n-1\f$.
 *  - the number \f$i\f$ occurs exactly \f$x_i\f$ times in the sequence.
 *
 * See problem 19 at http://www.csplib.org/.
 *
 * Note that "Modeling and Programming with Gecode" uses this example
 * as a case study.
 *
 * \ingroup Example
 */
static Model
magic_sequence_model(const ModelSizeOptions& opt) {
    const int n = opt.size();
    Model model;
    auto s = model.int_vars(n, 0, n - 1);

    switch (opt.propagation()) {
    case PROP_COUNT:
        for (int i = n; i--;)
            count(model, s, i, IRT_EQ, s[i]);
        linear(model, IntArgs::create(n, 1, 0), s, IRT_EQ, n);
        break;
    case PROP_GCC:
        count(model, s, s, IntArgs::create(n, 0, 1), opt.ipl());
        break;
    }
    linear(model, IntArgs::create(n, -1, 1), s, IRT_EQ, 0);
    branch(model, s, INT_VAR_NONE(), INT_VAL_MAX());

    ModelOutputFormat format;
    format.separator = ", ";
    auto row = model.matrix(s, n, 1);
    output_text(model, "\t");
    for (int begin = 0; begin < n; begin += 20) {
        const int end = std::min(begin + 20, n);
        output(model, row.slice(begin, end, 0, 1), format);
        output_text(model, end - begin == 20 ? ", \n\t" : ", ");
    }
    output_text(model, "\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("MagicSequence");
    opt.solutions(0);
    opt.iterations(4);
    opt.size(500);
    opt.propagation(PROP_COUNT);
    opt.propagation(PROP_COUNT, "count");
    opt.propagation(PROP_GCC, "gcc");
    opt.parse(argc, argv);

    Model model = magic_sequence_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
