/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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

    /// Number of graph nodes and maximal route length
    const int node_count = 5;

    /// Route branching: assign the current prefix before extending it
    constexpr int BRANCH_INCREMENTAL = 0;
    /// Choose the complete route length first
    constexpr int BRANCH_LENGTH = 1;

    /**
     * \file
     * \brief %Example: simple routes of unknown length
     *
     * Find all simple routes from node 0 to node 4 in this directed graph:
     *   0 -> 1, 2, 4
     *   1 -> 2, 4
     *   2 -> 1, 3
     *   3 -> 2, 4
     *
     * The graph contains cycles, but distinct node variables exclude revisits.
     * A simple route uses at most five nodes, which bounds the list length
     * without excluding any routes. The route is an open list: each root
     * creates its node variables, in route order and including source and
     * destination, as propagation and search need them.
     *
     * \ingroup Example
     */
    Model
    open_route_model(const Options& opt) {
        Model model;
        const OpenIntRefList route = model.open_int_list(IntSet(0, node_count - 1), node_count);
        // State 5 consumes the source node. Transitions along graph arcs consume
        // their destination node; only node 4 is an accepting state.
        const DFA paths(5,
                        {{5, 0, 0},
                         {0, 1, 1},
                         {0, 2, 2},
                         {0, 4, 4},
                         {1, 2, 2},
                         {1, 4, 4},
                         {2, 1, 1},
                         {2, 3, 3},
                         {3, 2, 2},
                         {3, 4, 4}},
                        {4});
        extensional(model, route, paths);
        distinct(model, route);

        // Branching on the length first selects a length before assigning nodes.
        if (opt.branching() == BRANCH_LENGTH)
            branch(model, route.length(), INT_VAL_MIN());
        branch(model, route, INT_VAR_NONE(), INT_VAL_MIN());

        ModelOutputFormat arrows;
        arrows.separator = " -> ";
        output_text(model, "\t");
        output(model, route, arrows);
        output_text(model, " (length ");
        output(model, route.length());
        output_text(model, ")\n");
        return model;
    }

} // namespace

int
main(int argc, char* argv[]) {
    ModelOptions opt("OpenRoute");
    opt.solutions(0);
    opt.branching(BRANCH_INCREMENTAL);
    opt.branching(BRANCH_INCREMENTAL, "incremental", "Assign the current prefix before extending the route");
    opt.branching(BRANCH_LENGTH, "length", "Choose the complete route length first");
    opt.parse_strict(argc, argv);
    run_model(opt, open_route_model(opt));
    return 0;
}

// STATISTICS: example-any
