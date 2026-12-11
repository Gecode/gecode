/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2005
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

#include <vector>

using namespace Gecode;

namespace {
    const int n_warehouses = 5;
    const int n_stores = 10;
    const int c_fixed = 30;

    const int capacity[n_warehouses] = {1, 4, 2, 1, 3};
    const int c_supply[n_stores][n_warehouses] = {
        {20, 24, 11, 25, 30}, {28, 27, 82, 83, 74}, {74, 97, 71, 96, 70}, {2, 55, 73, 69, 61},  {46, 96, 59, 83, 4},
        {42, 22, 29, 67, 59}, {1, 5, 73, 59, 56},   {10, 73, 13, 43, 96}, {93, 35, 63, 85, 46}, {47, 65, 55, 71, 95}};

    enum { MODEL_SUMCOST, MODEL_LEXCOST };

    /**
     * \file
     * \brief %Example: Locating warehouses
     *
     * A company needs to construct warehouses to supply stores with
     * goods. Each warehouse possibly to be constructed has a certain
     * capacity defining how many stores it can supply. Constructing a
     * warehouse incurs a fixed cost. Costs for transportation from
     * warehouses to stores depend on the locations of warehouses and
     * stores.
     *
     * Determine which warehouses should be constructed and which
     * warehouse should supply which store such that overall cost
     * (transportation cost plus construction cost) is smallest.
     *
     * Taken from:
     *   Pascal Van Hentenryck, The OPL Optimization Programming Language,
     *   The MIT Press, 1999.
     *
     * See also problem 34 at http://www.csplib.org/.
     *
     * Note that "Modeling and Programming with Gecode" uses this example
     * as a case study.
     *
     * \ingroup Example
     */
    Model
    warehouses_model(const ModelOptions& opt) {
        const bool lex = opt.model() == MODEL_LEXCOST;
        Model model;
        auto supplier = model.int_vars(n_stores, 0, n_warehouses - 1);
        auto open = model.bool_vars(n_warehouses);
        auto store_cost = model.int_vars(n_stores, 0, 97);

        for (int s = 0; s < n_stores; s++) {
            element(model, open, supplier[s], 1);
            element(model, IntArgs(n_warehouses, c_supply[s]), supplier[s], store_cost[s]);
        }

        IntArgs values(n_warehouses);
        IntSetArgs occurrences(n_warehouses);
        for (int w = 0; w < n_warehouses; w++) {
            values[w] = w;
            occurrences[w] = IntSet(0, capacity[w]);
        }
        count(model, supplier, occurrences, values, IPL_DOM);

        branch(model, store_cost, INT_VAR_REGRET_MIN_MAX(), INT_VAL_MIN());
        branch(model, supplier, INT_VAR_NONE(), INT_VAL_MIN());

        ModelOutputFormat format;
        format.separator = ", ";
        format.boolalpha = false;
        if (lex) {
            IntRef open_cost = model.int_var(0, n_warehouses);
            linear(model, open, IRT_EQ, open_cost);
            IntRef stores_cost = model.int_var(0, 970);
            linear(model, store_cost, IRT_EQ, stores_cost);
            minimize(model, {open_cost, stores_cost});
            output_text(model, "\tSupplier:        {");
            output(model, supplier, format);
            output_text(model, "}\n\tOpen warehouses: {");
            output(model, open, format);
            output_text(model, "}\n\tOpen cost:       ");
            output(model, open_cost);
            output_text(model, "\n\tStores cost:     ");
            output(model, stores_cost);
            output_text(model, "\n\n");
        } else {
            IntRef total = model.int_var(0, 1120);
            rel(model, total == c_fixed * sum(Model::BoolExprArgs(open)) + sum(store_cost));
            minimize(model, total);
            output_text(model, "\tSupplier:        {");
            output(model, supplier, format);
            output_text(model, "}\n\tOpen warehouses: {");
            output(model, open, format);
            output_text(model, "}\n\tStore cost:      {");
            output(model, store_cost, format);
            output_text(model, "}\n\tTotal cost:      ");
            output(model, total);
            output_text(model, "\n\n");
        }
        return model;
    }

} // namespace

int
main(int argc, char* argv[]) {
    ModelOptions opt("Warehouses");
    opt.model(MODEL_SUMCOST);
    opt.model(MODEL_SUMCOST, "sum", "use sum of costs");
    opt.model(MODEL_LEXCOST, "lex", "use lexicographic cost");
    opt.solutions(0);
    opt.iterations(10);
    opt.parse_strict(argc, argv);
    Model model = warehouses_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
