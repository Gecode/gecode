/*
 *  Main authors:
 *     Vincent Barichard <Vincent.Barichard@univ-angers.fr>
 *
 *  Copyright:
 *     Vincent Barichard, 2012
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

namespace {
    /**
     * \file
     * \brief %Example: Folium of Descartes
     *
     * The folium of Descartes is a curve defined by the equation:
     * \f[
     * x^3 + y^3 - 3axy = 0
     * \f]
     *
     * A technique to solve it, is to write \f$y=px\f$ and solve for
     * \f$x\f$ and \f$y\f$ in terms of \f$p\f$.  By setting
     * \f$a=1\f$, it yields to the paramatric equation:
     *
     * \f[
     * x^3 + y^3 - 3xy = 0
     * \f]
     * \f[
     * x=\frac{3p}{1+p^3},\quad y=\frac{3p^2}{1+p^3}
     * \f]
     *
     * The parameter \f$p\f$ is related to the position on the curve
     * and is constrained to get different solutions for \f$x\f$ and
     * \f$y\f$. To get reasonable interval starting sizes, \f$p\f$
     * and \f$y\f$ are restricted to \f$[-20;20]\f$ and \f$x\f$ is
     * restricted to \f$[-1;2]\f$.
     *
     * \ingroup Example
     */
    Model
    descartes_folium(const ModelOptions& opt) {
        Model model;
        auto f = model.float_vars(3, -20, 20);
        FloatRef p = f[0], x = f[1], y = f[2];

        if (opt.trace() != 0)
            trace(model, f, opt.trace());

        rel(model, 3 * p / (FloatVal(1) + pow(p, 3)) == x);
        rel(model, 3 * sqr(p) / (FloatVal(1) + pow(p, 3)) == y);
        rel(model, pow(x, 3) + pow(y, 3) == 3 * x * y);
        rel(model, x == FloatVal(-1, 2));
        branch(model, {p}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
        maximize(model, p);
        ModelDependencies dependencies;
        dependencies.floats = {x, y};
        output_callback(model, "descartes-folium", dependencies, [](ModelOutputContext& context) {
            context.stream() << "XY " << context.float_med(0) << " " << context.float_med(1) << '\n';
        });
        return model;
    }
} // namespace

int
main(int argc, char* argv[]) {
    ModelOptions opt("DescartesFolium");
    opt.solutions(0);
    opt.step(0.1);
    opt.parse_strict(argc, argv);
    Model model = descartes_folium(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
