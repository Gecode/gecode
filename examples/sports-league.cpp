/*
 *  Main authors:
 *     Patrick Pekczynski <pekczynski@ps.uni-sb.de>
 *
 *  Contributing authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Patrick Pekczynski, 2004
 *     Christian Schulte, 2007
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
#include <sstream>
#include <vector>

using namespace Gecode;

namespace {
    class Play {
    public:
        int h = 0;
        int a = 0;
        int g = 0;
    };

    /// Feasible round robin schedule: the games of the first week are fixed, and
    /// those of each later week are the previous ones with the teams rotated
    class RRS {
        int teams;
        std::vector<Play> plays;
        int
        weeks() const {
            return teams - 1;
        }
        int
        periods() const {
            return teams / 2;
        }
        int
        gn(int h, int a) const {
            return teams * (h - 1) + a;
        }
        Play&
        play(int p, int w) {
            return plays[p * weeks() + w];
        }

    public:
        explicit RRS(int teams0) : teams(teams0), plays(periods() * weeks()) {
            play(0, 0) = {1, 2, 2};
            for (int p = 1; p < periods(); p++) {
                play(p, 0).h = p + 2;
                play(p, 0).a = teams - (p - 1);
                play(p, 0).g = gn(play(p, 0).h, play(p, 0).a);
            }
            for (int w = 1; w < weeks(); w++)
                for (int p = 0; p < periods(); p++) {
                    Play& previous = play(p, w - 1);
                    Play& current = play(p, w);
                    current.h = (previous.h == teams) ? 2 : (previous.h == 1) ? 1 : previous.h + 1;
                    current.a = (previous.a == teams) ? 2 : previous.a + 1;
                    if (current.h > current.a)
                        std::swap(current.h, current.a);
                    current.g = gn(current.h, current.a);
                }
        }
        void
        hag(int week, IntArgs& home, IntArgs& away, IntArgs& game) {
            for (int p = 0; p < periods(); p++) {
                home[p] = play(p, week).h;
                away[p] = play(p, week).a;
                game[p] = play(p, week).g;
            }
        }
    };

    /**
     * \file
     * \brief %Example: %Sports league scheduling
     *
     * -# There are \f$ t \f$ teams (\f$ t \f$  even).
     * -# The season lasts \f$ t - 1 \f$ weeks.
     * -# Each game between two different teams occurs exactly once.
     * -# Every team plays one game in each week of the season.
     * -# There are \f$ \displaystyle\frac{t}{2} \f$ periods and each week
     *    every period is scheduled for one game.
     * -# No team plays more than twice in the same period over
     *    the course of the season.
     *
     * See also problem 26 at http://www.csplib.org/.
     *
     * \ingroup Example
     */
    Model
    sports_league_model(const ModelSizeOptions& opt) {
        const int teams = opt.size();
        const int weeks = teams - 1;
        const int periods = teams / 2;
        Model model;
        auto home = model.int_vars(periods * teams, 1, weeks);
        auto away = model.int_vars(periods * teams, 2, weeks + 1);
        auto game = model.int_vars(weeks * periods, 2, teams * weeks);
        // Entry (w,p) is week w of period p.
        auto h = model.matrix(home, teams, periods);
        auto a = model.matrix(away, teams, periods);
        auto g = model.matrix(game, weeks, periods);

        RRS schedule(teams);
        for (int w = 0; w < weeks; w++) {
            IntArgs rh(periods), ra(periods), rg(periods);
            schedule.hag(w, rh, ra, rg);
            auto n = model.int_auxs(periods, 0, periods - 1);
            distinct(model, n, opt.ipl());
            for (int p = 0; p < periods; p++) {
                element(model, rh, n[p], h(w, p));
                element(model, ra, n[p], a(w, p));
                element(model, rg, n[p], g(w, p));
            }
        }

        for (int p = 0; p < periods; p++)
            for (int w = 0; w < teams; w++)
                rel(model, h(w, p) < a(w, p));

        // Break symmetries: order the home teams of the first week
        rel(model, h.column(0), IRT_LT);

        rel(model, h(0, 0) == 1);
        rel(model, a(0, 0) == 2);

        for (int w = 0; w < teams; w++) {
            std::vector<Model::IntExpr> column;
            column.reserve(teams);
            for (int p = 0; p < periods; p++) {
                column.emplace_back(h(w, p));
                column.emplace_back(a(w, p));
            }
            distinct(model, column, opt.ipl());
        }

        const IntArgs values = IntArgs::create(teams, 1);
        const IntSetArgs occurrences(std::vector<IntSet>(teams, IntSet(2, 2)));
        for (int p = 0; p < periods; p++) {
            std::vector<IntRef> row;
            row.reserve(2 * teams);
            for (int w = 0; w < teams; w++) {
                row.push_back(h(w, p));
                row.push_back(a(w, p));
            }
            count(model, row, occurrences, values, opt.ipl());
        }

        for (int p = 0; p < periods; p++)
            for (int w = 0; w < weeks; w++)
                rel(model, teams * h(w, p) + a(w, p) - g(w, p) == teams);
        distinct(model, game, opt.ipl());
        branch(model, game, INT_VAR_NONE(), INT_VAL_SPLIT_MIN());

        std::ostringstream header;
        header << "\t       ";
        for (int p = 0; p < periods; p++)
            header << "P[" << std::setw(2) << p << "] ";
        output_text(model, header.str() + "\n");
        ModelOutputFormat format;
        format.width = 2;
        for (int w = 0; w < weeks; w++) {
            std::ostringstream week;
            week << "\tW[" << std::setw(2) << w + 1 << "]: ";
            output_text(model, week.str());
            for (int p = 0; p < periods; p++) {
                output(model, h(w, p), format);
                output_text(model, "-");
                output(model, a(w, p), format);
                output_text(model, " ");
            }
            output_text(model, "\n");
        }
        return model;
    }
} // namespace

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("Sports League Scheduling");
    opt.ipl(IPL_DOM);
    opt.size(18);
    opt.parse(argc, argv);
    if (opt.size() < 5) {
        std::cerr << "No Solution for less than 5 teams!" << '\n';
        return 1;
    }
    if (opt.size() % 2 != 0) {
        std::cerr << "Number of teams has to be even!" << '\n';
        return 1;
    }
    Model model = sports_league_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
