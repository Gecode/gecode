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
     * \brief %Example: Archimedean spiral
     *
     * The Archimedean Spiral is a spiral where all points
     * corresponding to the locations over time of a point moving
     * away from a fixed point with a constant speed along a line
     * which rotates with constant angular velocity.  It is defined
     * by the polar equation:
     *   \f[ r = a+b\theta \f]
     *
     * To get cartesian coordinates, it can be solved for \f$x\f$
     * and \f$y\f$ in terms of \f$r\f$ and \f$\theta\f$.
     * By setting \f$a=1\f$ and \f$b=1\f$, it yields to the equation:
     *
     * \f[ r = \theta \f] with \f[ x=r\operatorname{cos}(\theta),
     * \quad y=r\operatorname{sin}(\theta) \f]
     *
     * The tuple \f$(r,\theta)\f$ is related to the position for
     * \f$x\f$ and \f$y\f$ on the curve.  \f$r\f$ and \f$\theta\f$
     * are positive numbers.
     *
     * To get reasonable interval starting * sizes, \f$x\f$ and
     * \f$y\f$ are restricted to \f$[-20;20]\f$.
     *
     * \ingroup Example
     */
    Model
    archimedean_spiral(const ModelOptions& opt) {
        (void)opt;
        Model model;
        auto f = model.float_vars(4, -20, 20);
        FloatRef theta = f[0], x = f[1], y = f[2], r = f[3];

        auto cosine = model.float_var(-1, 1);
        auto sine = model.float_var(-1, 1);
        cos(model, theta, cosine);
        sin(model, theta, sine);
        mult(model, r, cosine, x);
        mult(model, r, sine, y);
        rel(model, theta, FRT_GQ, 0.0);
        rel(model, theta, FRT_LQ, 6 * FloatVal::pi());
        rel(model, r, FRT_GQ, 0.0);
        rel(model, r, FRT_EQ, theta);
        branch(model, {theta}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
        maximize(model, theta);
        ModelDependencies dependencies;
        dependencies.floats = {x, y};
        output_callback(model, "archimedean-spiral", dependencies, [](ModelOutputContext& context) {
            context.stream() << "XY " << context.float_med(0) << " " << context.float_med(1) << '\n';
        });
        return model;
    }
} // namespace

int
main(int argc, char* argv[]) {
    ModelOptions opt("ArchimedeanSpiral");
    opt.solutions(0);
    opt.step(0.1);
    opt.parse_strict(argc, argv);
    Model model = archimedean_spiral(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
