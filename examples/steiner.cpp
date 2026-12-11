/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2004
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

using namespace Gecode;

namespace {
    enum { MODEL_NONE, MODEL_MATCHING, MODEL_SEQ };
}

/**
 * \file
 * \brief %Example: %Steiner triples
 *
 * See also problem 044 at http://www.csplib.org/.
 *
 * \ingroup Example
 */
static Model
steiner(const ModelSizeOptions& opt) {
    const int n = opt.size(), count = (n * (n - 1)) / 6;
    Model model;
    auto triple_array = model.set_vars(count, IntSet::empty, IntSet(1, n), 3, 3);
    std::vector<SetRef> triples;
    triples.reserve(triple_array.size());
    for (auto triple : triple_array)
        triples.push_back(triple);
    for (int i = 0; i < count; i++)
        for (int j = i + 1; j < count; j++) {
            SetRef x = triples[i];
            SetRef y = triples[j];
            auto atmost_one = model.set_aux(IntSet::empty, IntSet(1, n), 0, 1);
            rel(model, (x & y) == atmost_one);
            auto xi = model.int_auxs(3, 1, n);
            auto yi = model.int_auxs(3, 1, n);
            if (opt.model() == MODEL_NONE) {
                for (IntAux value : xi)
                    rel(model, singleton(value) <= x);
                for (IntAux value : yi)
                    rel(model, singleton(value) <= y);
            } else if (opt.model() == MODEL_MATCHING) {
                channel_sorted(model, xi, x);
                channel_sorted(model, yi, y);
            } else {
                Model::SetExprArgs xs, ys;
                for (IntAux value : xi)
                    xs << expr(model, singleton(value));
                for (IntAux value : yi)
                    ys << expr(model, singleton(value));
                sequence(model, xs, x);
                sequence(model, ys, y);
            }
            rel(model, xi[0] < xi[1]);
            rel(model, xi[1] < xi[2]);
            rel(model, xi[0] < xi[2]);
            rel(model, yi[0] < yi[1]);
            rel(model, yi[1] < yi[2]);
            rel(model, yi[0] < yi[2]);
            linear(model, IntArgs({(n + 1) * (n + 1), n + 1, 1, -(n + 1) * (n + 1), -(n + 1), -1}),
                   {xi[0], xi[1], xi[2], yi[0], yi[1], yi[2]}, IRT_LT, 0);
        }
    branch(model, triples, SET_VAR_NONE(), SET_VAL_MIN_INC());
    for (std::size_t i = 0; i < triples.size(); i++) {
        output_text(model, "\t[" + std::to_string(i) + "] = ");
        output(model, triples[i]);
        output_text(model, "\n");
    }
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("Steiner");
    opt.model(MODEL_NONE);
    opt.model(MODEL_NONE, "rel", "Use simple relation constraints");
    opt.model(MODEL_MATCHING, "matching", "Use matching constraints");
    opt.model(MODEL_SEQ, "sequence", "Use sequence constraints");
    opt.size(9);
    opt.iterations(20);
    opt.parse(argc, argv);

    Model model = steiner(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
