/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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

#include <algorithm>
#include <stdexcept>
#include <utility>

using namespace Gecode;

namespace {
    std::pair<int, int>
    score(const ModelObjectiveReadContext& solution) {
        IntVar x = solution.int_var(0), y = solution.int_var(1);
        if (!x.assigned() || !y.assigned())
            throw std::invalid_argument("custom objective needs assigned coordinates");
        return {std::max(x.val(), y.val()), x.val() + y.val()};
    }
} // namespace

int
main(int argc, char* argv[]) {
    ModelOptions options("CustomOptimization");
    options.solutions(0);
    options.parse(argc, argv);

    Model model;
    IntRef x = model.int_var(0, 6), y = model.int_var(0, 6);
    rel(model, x + y >= 7);
    branch(model, {x, y}, INT_VAR_NONE(), INT_VAL_MAX());
    custom_objective(
        model, {x, y},
        [](ModelObjectivePruneContext& candidate, const ModelObjectiveReadContext& incumbent) {
            const auto bound = score(incumbent);
            Space& home = candidate.home();
            IntVar peak(home, 0, 6), total(home, 0, 12);
            IntVar x = candidate.int_var(0), y = candidate.int_var(1);
            max(home, x, y, peak);
            linear(home, IntVarArgs({x, y}), IRT_EQ, total);
            rel(home, IntVarArgs({peak, total}), IRT_LT, IntArgs({bound.first, bound.second}));
        },
        [](const ModelObjectiveReadContext& candidate, const ModelObjectiveReadContext& incumbent) {
            const auto left = score(candidate), right = score(incumbent);
            if (left < right)
                return SpaceComparison::Better;
            if (right < left)
                return SpaceComparison::Worse;
            return SpaceComparison::Equivalent;
        });
    output_text(model, "x=");
    output(model, x);
    output_text(model, " y=");
    output(model, y);
    output_text(model, "\n");
    run_model(options, std::move(model));
}
