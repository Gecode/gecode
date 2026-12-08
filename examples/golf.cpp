/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Contributing authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2004
 *     Mikael Lagerkivst, 2017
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

#include <string>

using namespace Gecode;

class GolfOptions : public ModelOptions {
protected:
    Driver::IntOption _w;
    Driver::IntOption _g;
    Driver::IntOption _s;

public:
    GolfOptions()
        : ModelOptions("Golf"), _w("w", "number of weeks", 9), _g("g", "number of groups", 8),
          _s("s", "number of players per group", 4) {
        add(_w);
        add(_g);
        add(_s);
    }
    int
    w() const {
        return _w.value();
    }
    int
    g() const {
        return _g.value();
    }
    int
    s() const {
        return _s.value();
    }
};

namespace {
    enum { MODEL_PLAIN, MODEL_SYMMETRY };
    enum { PROP_SET, PROP_INT, PROP_MIXED };
} // namespace

/**
 * \file
 * \brief %Example: %Golf tournament
 *
 * Schedule a golf tournament. This is problem 010 from csplib.
 *
 * Note that "Modeling and Programming with Gecode" uses this example
 * as a case study.
 *
 * \ingroup Example
 */
static Model
golf(const GolfOptions& opt) {
    const int g = opt.g(), s = opt.s(), w = opt.w(), player_count = g * s;
    Model model;
    auto groups = model.set_vars(g * w, IntSet::empty, IntSet(0, player_count - 1), s, s);
    auto schedule = model.matrix(groups, g, w);

    // Groups in one week must be disjoint
    auto all_players = model.set_aux(IntSet(0, player_count - 1), IntSet(0, player_count - 1));
    for (int week = 0; week < w; week++)
        rel(model, set_disjoint_union(schedule.row(week)) == all_players);

    if (opt.propagation() == PROP_SET || opt.propagation() == PROP_MIXED)
        for (std::size_t i = 0; i + 1 < groups.size(); i++)
            for (std::size_t j = i + 1; j < groups.size(); j++)
                rel(model, cardinality(groups[i] & groups[j]) <= 1);

    if (opt.propagation() == PROP_INT || opt.propagation() == PROP_MIXED) {
        // Unique identifiers for the pairs (p1,p2) of players, where p1<p2
        TupleSet tuples(3);
        int pair_count = 0;
        for (int p1 = 0; p1 < player_count - 1; p1++)
            for (int p2 = p1 + 1; p2 < player_count; p2++)
                tuples.add({p1, p2, pair_count++});
        tuples.finalize(EPK_AUTO);
        Model::IntExprArgs pairs;
        for (SetRef group : groups) {
            auto members = model.int_auxs(s, 0, player_count - 1);
            // The members are increasing, so every pair is in the tuple set
            channel_sorted(model, members, group);
            for (int p1 = 0; p1 < s - 1; p1++)
                for (int p2 = p1 + 1; p2 < s; p2++) {
                    auto pair = model.int_aux(0, pair_count);
                    extensional(model, {members[p1], members[p2], pair}, tuples);
                    pairs << pair;
                }
        }
        distinct(model, pairs, opt.ipl());
    }

    // Redundant constraints and static symmetry breaking from "Solving Kirkman's
    // Schoolgirl Problem in a Few Seconds", Nicolas Barnier, Pascal Brisset,
    // Constraints, 10, 7-21, 2005
    if (opt.model() == MODEL_SYMMETRY) {
        // In each week, one player plays in only one group
        for (int week = 0; week < w; week++)
            for (int player = 0; player < player_count; player++) {
                Model::BoolExprArgs present(g);
                for (int i = 0; i < g; i++)
                    present[i] = expr(model, singleton(player) <= schedule(i, week));
                linear(model, present, IRT_EQ, 1);
            }

        // Order the groups of each week
        for (int week = 0; week < w; week++) {
            Model::IntExprArgs minima(g);
            for (int i = 0; i < g; i++)
                minima[i] = expr(model, min(schedule(i, week)));
            rel(model, minima, IRT_LT);
        }

        // Order the weeks by their first group without player 0
        Model::IntExprArgs week_minima(w);
        for (int week = 0; week < w; week++)
            week_minima[week] = expr(model, min(schedule(0, week) - IntSet(0, 0)));
        rel(model, week_minima, IRT_LT);

        // Value symmetry of player numbers
        precede(model, groups, IntArgs::create(g * w, 0));
    }

    branch(model, groups, SET_VAR_MIN_MIN(), SET_VAL_MIN_INC());
    output_text(model, "Tournament plan\n");
    for (int week = 0; week < w; week++) {
        output_text(model, "Week " + std::to_string(week) + ": \n    {");
        for (int i = 0; i < g; i++) {
            if (i)
                output_text(model, ", ");
            output(model, groups[week * g + i]);
        }
        output_text(model, "}\n");
    }
    return model;
}

int
main(int argc, char* argv[]) {
    GolfOptions opt;
    opt.model(MODEL_PLAIN);
    opt.model(MODEL_PLAIN, "none", "no symmetry breaking");
    opt.model(MODEL_SYMMETRY, "symmetry", "static symmetry breaking");
    opt.propagation(PROP_SET);
    opt.propagation(PROP_SET, "set", "Use set intersection cardinality for pair play constraints");
    opt.propagation(PROP_INT, "int", "Use integer distinct for pair play constraints");
    opt.propagation(PROP_MIXED, "mixed",
                    "Use set intersection cardinality and integer distinct for pair play constraints");
    opt.ipl(IPL_DOM);
    opt.solutions(1);
    opt.parse_strict(argc, argv);

    Model model = golf(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
