/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2006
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

#include <algorithm>
#include <iomanip>
#include <memory>
#include <sstream>
#include <vector>

using namespace Gecode;

namespace {
    using std::vector;
    struct Deal {
        vector<vector<int>> layout;
        vector<int> layer, pile;
    };

    Deal
    generate(int seed) {
        Deal deal;
        // The layout consists of 17 piles of 3 cards each
        deal.layout = vector<vector<int>>(17, vector<int>(3));
        // Deck without the Ace of Spades
        vector<int> deck(51);
        for (int i = 51; i--;)
            deck[i] = i + 1;
        Support::RandomGenerator rnd(seed + 1);
        std::shuffle(deck.begin(), deck.end(), rnd);

        // Place cards from deck
        int pos = 0;
        for (int i = 17; i--;)
            for (int j = 3; j--;)
                deal.layout[i][j] = deck[pos++];

        // Location-information for each card
        deal.layer = vector<int>(52);
        deal.pile = vector<int>(52);
        for (int i = 17; i--;) {
            for (int j = 3; j--;) {
                deal.layer[deal.layout[i][j]] = j;
                deal.pile[deal.layout[i][j]] = i;
            }
        }
        return deal;
    }

    std::string
    card(int val) {
        const char* suit = "SCHD";
        std::ostringstream o;
        o << std::setw(2) << (1 + (val % 13)) << suit[val / 13];
        return o.str();
    }
} // namespace

enum { SYMMETRY_NONE, SYMMETRY_CONDITIONAL };
enum { PROPAGATION_REIFIED, PROPAGATION_DFA, PROPAGATION_TUPLE_SET };

/**
 * \file
 * \brief %Example: Black hole patience
 *
 * This example solves instances of the black-hole patience game.
 *
 * The model of the problem is mostly taken from "Search in the
 * Patience Game 'Black Hole'", by Ian P. Gent, Chris Jefferson, Tom
 * Kelsey, Inês Lynce, Ian Miguel, Peter Nightingale, Barbara
 * M. Smith, and S. Armagan Tarim.
 *
 * The conditional symmetry identified in the above paper can be
 * eliminated (enabled by default).
 *
 * \ingroup Example
 */
static Model
black_hole_model(const ModelSizeOptions& opt) {

    const auto deal = std::make_shared<const Deal>(generate(opt.size()));
    Model model;
    auto x = model.int_vars(52, 0, 51);
    auto y = model.int_vars(52, 0, 51);
    rel(model, x[0] == 0);
    channel(model, x, 0, y, 0, opt.ipl());

    // The placement rules: the absolute value of the difference between two
    // consecutive cards is 1 or 12
    if (opt.propagation() == PROPAGATION_REIFIED) {
        IntArgs modulo_table(52);
        for (int i = 0; i < 52; ++i)
            modulo_table[i] = i % 13;
        for (int i = 0; i < 51; ++i) {
            IntRef first = x[i];
            IntRef second = x[i + 1];
            auto first_rank = element(modulo_table, first);
            auto second_rank = element(modulo_table, second);
            auto distance = model.int_aux(IntSet({1, 12}));
            rel(model, abs(first_rank - second_rank) == distance, IPL_DOM);
        }
    } else if (opt.propagation() == PROPAGATION_DFA) {
        REG expression;
        for (int r = 13; r--;)
            for (int s1 = 4; s1--;)
                for (int s2 = 4; s2--;)
                    for (int i = -1; i <= 1; i += 2) {
                        REG r1 = REG(r + 13 * s1);
                        REG r2 = REG((r + i + 52 + 13 * s2) % 52);
                        REG pair = r1 + r2;
                        expression |= pair;
                    }
        DFA table(expression);
        for (int i = 51; i--;)
            extensional(model, {x[i], x[i + 1]}, table);
    } else {
        TupleSet ts(2);
        for (int r = 13; r--;)
            for (int s1 = 4; s1--;)
                for (int s2 = 4; s2--;)
                    for (int i = -1; i <= 1; i += 2)
                        ts.add({r + 13 * s1, (r + i + 52 + 13 * s2) % 52});
        ts.finalize(EPK_AUTO);
        for (int i = 51; i--;) {
            IntRef first = x[i];
            IntRef second = x[i + 1];
            extensional(model, {first, second}, ts);
        }
    }

    // A card must be played before the one under it
    for (int i = 17; i--;)
        for (int j = 2; j--;) {
            IntRef above = y[deal->layout[i][j]];
            IntRef below = y[deal->layout[i][j + 1]];
            rel(model, above < below);
        }

    // Two cards with the same rank but different suits are symmetric with
    // respect to their placement in the black hole if changing their order
    // does not affect any other card. This depends on the current layout.
    if (opt.symmetry() == SYMMETRY_CONDITIONAL) {
        // Position of the card at the given layer of the pile holding card.
        auto pile_position = [&y, &deal](int card, int layer) { return y[deal->layout[deal->pile[card]][layer]]; };
        for (int r = 13; r--;)
            for (int s1 = 4; s1--;)
                for (int s2 = s1; s2--;) {
                    int c1 = 13 * s1 + r, c2 = 13 * s2 + r;
                    if (c1 == 0 || c2 == 0)
                        continue;
                    if (deal->pile[c1] == deal->pile[c2])
                        continue;
                    int o1 = c1, o2 = c2;
                    if (deal->pile[c1] > deal->pile[c2] && deal->layer[c2] >= deal->layer[c1])
                        std::swap(o1, o2);
                    const IntRef y1 = y[o1];
                    const IntRef y2 = y[o2];
                    std::vector<BoolAux> conditions;
                    conditions.reserve(deal->layer[o1]);
                    for (int i = 0; i < deal->layer[o1]; ++i)
                        conditions.push_back(expr(model, pile_position(o1, i) < y2));
                    for (int i = 0; i < deal->layer[o2]; ++i)
                        conditions.push_back(expr(model, pile_position(o2, i) < y1));
                    for (int i = deal->layer[o1] + 1; i < 3; ++i)
                        conditions.push_back(expr(model, y2 < pile_position(o1, i)));
                    for (int i = deal->layer[o2] + 1; i < 3; ++i)
                        conditions.push_back(expr(model, y1 < pile_position(o2, i)));
                    BoolAux symmetric = model.bool_aux();
                    rel(model, BOT_AND, conditions, symmetric);
                    rel(model, !symmetric || (y1 < y2));
                }
    }

    branch(model, x, INT_VAR_NONE(), INT_VAL([deal](const Space&, IntVar x, int) {
               int v = -1;
               int w = 4;
               for (IntVarValues vals(x); vals(); ++vals)
                   if (deal->layer[vals.val()] < w) {
                       v = vals.val();
                       w = deal->layer[vals.val()];
                       if (w == 0)
                           break;
                   }
               assert(v >= 1 && v < 52);
               return v;
           }));

    std::ostringstream layout;
    layout << "Layout:" << '\n';
    for (int i = 0; i < 17; i++) {
        for (int j = 0; j < 3; j++)
            layout << card(deal->layout[i][j]) << " ";
        if ((i + 1) % 3 == 0)
            layout << '\n';
        else
            layout << "  \t";
    }
    layout << '\n' << '\n' << "Solution:" << '\n';
    output_text(model, layout.str());
    output_callback(model, "black-hole", {x}, [x](ModelOutputContext& context) {
        for (std::size_t i = 0; i < x.size(); ++i) {
            const IntVar position = context.var(x[i]);
            if (position.assigned())
                context.stream() << card(position.val()) << " ";
            else
                context.stream() << "   ";
            if ((i + 1) % 13 == 0)
                context.stream() << '\n';
        }
        context.stream() << '\n' << '\n';
    });
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("Black Hole patience");
    opt.symmetry(SYMMETRY_CONDITIONAL);
    opt.symmetry(SYMMETRY_NONE, "none", "no symmetry breaking");
    opt.symmetry(SYMMETRY_CONDITIONAL, "conditional", "break conditional symmetries");
    opt.propagation(PROPAGATION_TUPLE_SET);
    opt.propagation(PROPAGATION_REIFIED, "reified", "use reified propagation");
    opt.propagation(PROPAGATION_DFA, "dfa", "use DFA-based extensional propagation");
    opt.propagation(PROPAGATION_TUPLE_SET, "tuple-set", "use TupleSet-based extensional propagation");
    opt.ipl(IPL_DOM);
    opt.parse(argc, argv);
    Model model = black_hole_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
