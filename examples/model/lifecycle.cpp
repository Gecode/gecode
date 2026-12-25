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
#include <gecode/model.hh>

#include <iostream>
#include <memory>
#include <vector>

using namespace Gecode;

namespace {
    void
    print_values(const char* label, const std::vector<int>& values) {
        std::cout << label << ":";
        for (int value : values)
            std::cout << " " << value;
        std::cout << '\n';
    }

    void
    print_first_solution(const char* label, const CompiledModel& compiled, const ModelBranchPlan& plan,
                         const ModelVariableGroup& cells) {
        std::unique_ptr<ModelSpace> root = compiled.root(plan);
        DFS<ModelSpace> search(root.get());
        if (std::unique_ptr<ModelSpace> solution{search.next()})
            print_values(label, solution->int_values(cells));
        else
            std::cout << label << ": no solution\n";
    }
} // namespace

int
main() {
    Model model;
    IntRefArray cells = model.int_vars(4, 0, 3);
    IntAux pair_sum = model.int_aux(3, 3);
    distinct(model, cells);
    rel(model, cells[0] + cells[1] == pair_sum);
    variable_group(model, "cells", {cells});
    branch(model, cells, INT_VAR_NONE(), INT_VAL_MIN());

    const CompiledModel compiled = model.compile();

    ModelSolutions range = solutions(compiled);
    for (const ModelSolution& solution : range)
        print_values("range", solution.values(cells));

    std::unique_ptr<ModelSpace> root = compiled.root();
    DFS<ModelSpace> search(root.get());
    while (std::unique_ptr<ModelSpace> solution{search.next()})
        print_values("solution", solution->values(cells));

    const ModelVariableGroup cell_group = compiled.variable_group("cells");
    print_first_solution("low-first", compiled, ModelBranchPlan({cell_group}, INT_VAR_SIZE_MIN(), INT_VAL_MIN()),
                         cell_group);
    print_first_solution("high-first", compiled, ModelBranchPlan({cell_group}, INT_VAR_SIZE_MIN(), INT_VAL_MAX()),
                         cell_group);
    return 0;
}
