/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2009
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

using namespace Gecode;

class EFPAOptions : public ModelDriverOptions<Options> {
private:
    Driver::UnsignedIntOption _v, _q, _l, _d;
    Driver::StringOption _permutation;

public:
    EFPAOptions(const char* s, int v0 = 5, int q0 = 3, int lambda0 = 2, int d0 = 4)
        : ModelDriverOptions<Options>(s), _v("v", "number of sequences", v0), _q("q", "number of symbols", q0),
          _l("l", "sets of symbols per sequence (lambda)", lambda0), _d("d", "Hamming distance between sequences", d0),
          _permutation("permutation", "use permutation constraints if d=4", false) {
        add(_d);
        add(_l);
        add(_q);
        add(_v);
        add(_permutation);
        _permutation.add(true, "full");
        _permutation.add(false, "none");
        _symmetry.add(true, "true");
        _symmetry.add(false, "false");
    }
    int
    v() const {
        return _v.value();
    }
    int
    q() const {
        return _q.value();
    }
    int
    l() const {
        return _l.value();
    }
    int
    d() const {
        return _d.value();
    }
    bool
    permutation() const {
        return d() == 4 && _permutation.value();
    }
    bool
    symmetry() const {
        return _symmetry.value();
    }
};

/**
 * \file
 * \brief %Example: Equidistant Frequency Permutation Arrays
 *
 * This example solves instances of the equidistant frequency
 * permutation arrays problem.
 *
 * The model of the problem is mostly taken from "Modelling
 * Equidistant Frequency Permutation Arrays in Constraints", by Ian
 * P. Gent, Paul McKay, Peter Nightingale, and Sophie Huczynska. It
 * implements the non-Boolean model without SAC.
 *
 * \ingroup Example
 */
static Model
efpa_model(const EFPAOptions& opt) {

    const int v = opt.v(), q = opt.q(), l = opt.l(), d = opt.d();
    const int n = q * l, nseqpair = (v * (v - 1)) / 2;
    Model model;
    auto c = model.int_vars(n * v, 1, q);
    auto diff = model.bool_vars(n * nseqpair);
    auto at = model.matrix(c, n, v);
    auto difference = model.matrix(diff, n, nseqpair);

    IntArgs values(q);
    for (int i = q; i--;)
        values[i] = i + 1;
    const IntSetArgs occurrences(std::vector<IntSet>(q, IntSet(l, l)));
    for (int i = v; i--;)
        count(model, at.row(i), occurrences, values, opt.ipl());

    int nseqi = 0;
    for (int a = 0; a < v; ++a) {
        for (int b = a + 1; b < v; ++b) {
            for (int i = n; i--;) {
                rel(model, at(i, a) != at(i, b), eqv(difference(i, nseqi)));
            }
            ++nseqi;
        }
    }
    assert(nseqi == nseqpair);
    for (int i = nseqpair; i--;) {
        linear(model, IntArgs::create(n, 1, 0), difference.row(i), IRT_EQ, d);
    }

    if (opt.symmetry()) {
        const IntRelType row_less = d == 0 ? IRT_EQ : IRT_LT;
        for (int r = 0; r < v - 1; ++r)
            rel(model, at.row(r), row_less, at.row(r + 1));
        for (int i = 0; i < n - 1; ++i)
            rel(model, at.column(i), IRT_LQ, at.column(i + 1));
        int color = 1, ncolor = 0;
        for (int i = 0; i < n; ++i) {
            rel(model, at(i, 0) == color);
            if (++ncolor == l) {
                ncolor = 0;
                ++color;
            }
        }
    }

    if (opt.permutation()) {
        // Inverse indexing of the permutation for each cycle form.
        // Form 0 is ((1, 2)(3, 4)), form 1 is ((1, 2, 3, 4)).
        const int k[][4] = {{0, 1, 3, 2}, {1, 2, 3, 0}};
        assert(d == 4);
        for (int r1 = 0; r1 < v; ++r1) {
            for (int r2 = r1 + 1; r2 < v; ++r2) {
                const auto row1 = at.row(r1), row2 = at.row(r2);
                auto perm = model.int_auxs(d, 0, n - 1);
                // The cycle form of the permutation.
                BoolAux cform = model.bool_aux();
                // Values from row1 mapped into values in row2.
                auto mapped = model.int_auxs(2 * d, 1, q);
                for (int i = 0; i < 2; ++i)
                    for (int j = 0; j < d; ++j)
                        element(model, row1, perm[k[i][j]], mapped[i * d + j]);
                for (int i = 0; i < d; ++i) {
                    IntAux index = expr(model, cform * d + i);
                    IntAux value = model.int_aux(1, q);
                    element(model, mapped, index, value);
                    element(model, row2, perm[i], value);
                }
                // Rows r1 and r2 are equal exactly at the indices not in perm;
                // selected[i][j] holds when perm[i] is j.
                std::vector<BoolAuxArray> selected;
                for (int i = 0; i < d; ++i) {
                    selected.push_back(model.bool_auxs(n));
                    channel(model, selected.back(), perm[i]);
                }
                for (std::size_t j = 0; j < row1.size(); ++j)
                    rel(model, (!selected[0][j] && !selected[1][j] && !selected[2][j] && !selected[3][j]) ==
                                   Model::BoolExpr(row1[j] == row2[j]));
                // Derangements; cycle form 1 also separates the two pairs.
                rel(model, perm[0] != perm[1]);
                rel(model, perm[2] != perm[3]);
                rel(model, perm[0] != perm[2], eqv(cform));
                rel(model, perm[0] != perm[3], eqv(cform));
                rel(model, perm[1] != perm[2], eqv(cform));
                rel(model, perm[1] != perm[3], eqv(cform));
                // Symmetry breaking, with an extra order for cycle form 0.
                rel(model, perm[0] < perm[1]);
                rel(model, perm[0] < perm[2]);
                rel(model, perm[0] < perm[3]);
                rel(model, (!cform) >> (perm[2] < perm[3]));
            }
        }
    }

    branch(model, c, INT_VAR_NONE(), INT_VAL_MIN());
    ModelOutputFormat format;
    format.separator = ", ";
    format.row_separator = "}\n{";
    output_text(model, "{");
    output(model, at, format);
    output_text(model, "}\n\n");
    return model;
}

int
main(int argc, char* argv[]) {
    EFPAOptions opt("Equidistant Frequency Permutation Arrays");
    opt.ipl(IPL_DOM);
    opt.parse_strict(argc, argv);

    Model model = efpa_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
