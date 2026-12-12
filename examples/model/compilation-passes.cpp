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
#include <gecode/model/int.hh>
#include <gecode/model/runtime.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/records/linear.hh>

#include <iostream>
#include <memory>
#include <vector>

using namespace Gecode;

namespace {
    /*
     * Rewrite the equality 2*x = c with an even c to x = c/2, keeping its
     * propagation level, and erase the empty equality 0 = 0. Both edits keep
     * the solutions of the model.
     */
    void
    halve_even_equalities(ModelPassContext& context) {
        for (const auto& row : ModelIntLinear::records(context)) {
            const ModelRecordView<ModelIntTerm> terms = ModelIntLinear::terms(context, row.index);
            const int right = row.record.right();
            if (row.record.relation() != IRT_EQ)
                continue;
            if (terms.empty() && right == 0) {
                context.erase(row.operation);
            } else if (terms.size() == 1 && terms[0].coefficient() == 2 && right % 2 == 0) {
                const Model::IntExpr x = context.int_expr(terms[0].variable());
                const int value = right / 2;
                const IntPropLevel ipl = row.record.ipl();
                context.replace(row.operation, [x, value, ipl](Model& builder) { rel(builder, x == value, ipl); });
            }
        }
    }

    void
    print_solutions(const char* label, const CompiledModel& compiled, const IntRefArray& values) {
        std::cout << label << ": " << compiled.operation_count() << " operations, solutions";
        std::unique_ptr<ModelSpace> root = compiled.root();
        DFS<ModelSpace> search(root.get());
        while (std::unique_ptr<ModelSpace> solution{search.next()}) {
            const std::vector<int> assignment = solution->values(values);
            std::cout << " (" << assignment[0] << "," << assignment[1] << ")";
        }
        std::cout << '\n';
    }
} // namespace

int
main() {
    Model model;
    IntRefArray values = model.int_vars(2, 0, 4);
    rel(model, 2 * values[0] == 4, IPL_DOM);
    // An empty sum: the trivial equality 0 = 0.
    linear(model, IntArgs(), std::vector<IntRef>(), IRT_EQ, 0);
    branch(model, values, INT_VAR_NONE(), INT_VAL_MIN());

    print_solutions("no pass", model.compile(), values);

    ModelCompileOptions added;
    model_add_pass(added, "example/halve-even-equalities", ModelPassPlacement::before("aliasing"),
                   halve_even_equalities);
    print_solutions("added pass", model.compile(added), values);

    // Basic does not select cse, so enable it before replacing it.
    ModelCompileOptions replaced;
    replaced.enable_passes = {"cse"};
    model_replace_pass(replaced, "cse", halve_even_equalities);
    print_solutions("replaced cse", model.compile(replaced), values);
    return 0;
}
