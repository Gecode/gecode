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
    /// The point coordinates, which the constrain step reads.
    struct Coordinates {
        FloatRef x;
        FloatRef y;
    };

    /**
     * \file
     * \brief %Example: Cartesian Heart
     *
     * There are many mathematical curves that produce heart shapes.
     * With a good solving effort, coordinates of a filled heart shape
     * can be computed by solving the cartesian equation:
     *
     * \f[
     * x^2+2\left(y-p\times\operatorname{abs}(x)^{\frac{1}{q}}\right)^2 = 1
     * \f]
     *
     * By setting \f$p=0.5\f$ and \f$q=2\f$, it yields to the equation:
     *
     * \f[
     * x^2+2\left(y-\frac{\operatorname{abs}(x)^{\frac{1}{2}}}{2}\right)^2 = 1
     * \f]
     *
     * To get reasonable interval starting sizes, \f$x\f$ and \f$y\f$
     * are restricted to \f$[-20;20]\f$.
     *
     * \ingroup Example
     */
    Model
    cartesian_heart(const ModelOptions& opt, Coordinates& coordinates) {
        (void)opt;
        Model model;
        auto f = model.float_vars(2, -20, 20);
        FloatRef x = f[0], y = f[1];
        coordinates = {x, y};

        int q = 2;
        FloatNum p = 0.5;
        rel(model, sqr(x) + 2 * sqr(y - p * nroot(abs(x), q)) == 1);
        branch(model, {x}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
        branch(model, {y}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
        ModelDependencies dependencies;
        dependencies.floats = {x, y};
        output_callback(model, "cartesian-heart", dependencies, [](ModelOutputContext& context) {
            context.stream() << "XY " << context.float_med(0) << " " << context.float_med(1) << '\n';
        });
        return model;
    }

    /// Requires each next point to lie apart from the previous one.
    class CartesianHeart : public ModelScript {
        Coordinates xy;
        FloatNum step;

    public:
        CartesianHeart(const Options& options, const CompiledModel& model, const Coordinates& coordinates)
            : ModelScript(options, model), xy(coordinates), step(options.step()) {}
        /// Constructor for cloning \a other
        // NOLINTNEXTLINE(modernize-use-equals-default)
        CartesianHeart(CartesianHeart& other) : ModelScript(other), xy(other.xy), step(other.step) {}
        Gecode::Space*
        copy() override {
            return new CartesianHeart(*this);
        }
        void
        constrain(const Gecode::Space& best0) override {
            ModelScript::constrain(best0);
            const CartesianHeart& best = down_cast<const CartesianHeart&>(best0);
            rel(*this, (var(xy.x) >= (best.var(xy.x).max() + step)) || (var(xy.y) >= (best.var(xy.y).max() + step)) ||
                           (var(xy.y) <= (best.var(xy.y).min() - step)));
        }
    };
} // namespace

int
main(int argc, char* argv[]) {
    ModelOptions opt("CartesianHeart");
    opt.solutions(0);
    opt.step(0.01);
    opt.parse_strict(argc, argv);
    if ((opt.threads() != 1.0) || (opt.assets() > 0)) {
        // The diversity cut in constrain is not an objective order, so no
        // compare can rank solutions for parallel or portfolio search.
        std::cerr << "CartesianHeart: only sequential BAB is supported "
                  << "(use -threads 1 and -assets 0)" << '\n';
        return EXIT_FAILURE;
    }
    Coordinates xy;
    Model model = cartesian_heart(opt, xy);
    // Without an objective, run_model would choose DFS, which never constrains.
    ModelScript::run<CartesianHeart, BAB>(opt, std::move(model), xy);
    return 0;
}

// STATISTICS: example-any
