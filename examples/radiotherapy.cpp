/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Contributing authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2009
 *     Mikael Zayenz Lagerkvist, 2009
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
#include <vector>

using namespace Gecode;

class RadiotherapyData {
private:
    int
    incr_sum(int row) {
        int sum = intensity[row * n];
        for (int i = 1; i < n; i++)
            sum += std::max(intensity[row * n + i] - intensity[row * n + i - 1], 0);
        return sum;
    }

public:
    const int m;
    const int n;
    const int* intensity;
    int bt_min;
    int bt_max;
    int ints_sum;

    RadiotherapyData(int m0, int n0, const int* intensity0) : m(m0), n(n0), intensity(intensity0) {
        bt_max = 0;
        ints_sum = 0;
        for (int i = 0; i < m * n; i++) {
            bt_max = std::max(bt_max, intensity[i]);
            ints_sum += intensity[i];
        }
        bt_min = 0;
        for (int i = 0; i < m; i++)
            bt_min = std::max(bt_min, incr_sum(i));
    }
};

namespace {
    extern RadiotherapyData rds[];
    extern const unsigned int rds_n;

    /// Solves each row of q on its own by a nested search, and fails if a row has
    /// no solution
    class NestedSearch : public Brancher {
    private:
        bool done;
        struct Idx {
            int idx;
            int weight;
            bool
            operator<(const Idx& rhs) const {
                return weight > rhs.weight;
            }
        };
        SharedArray<Idx> index;
        SharedArray<IntRef> q;
        const RadiotherapyData* rd;

        class Choice : public Gecode::Choice {
        public:
            bool fail;
            Choice(const Brancher& b, bool fail0) : Gecode::Choice(b, 1), fail(fail0) {}
            void
            archive(Archive& e) const override {
                Gecode::Choice::archive(e);
                e.put(fail);
            }
        };

        NestedSearch(Space& home, Model::IntRefArray q0, const RadiotherapyData& rd0)
            : Brancher(home), done(false), rd(&rd0) {
            q.init(q0.size());
            for (int i = 0; i < q.size(); i++)
                q[i] = q0[i];
            // As a heuristic, try the potentially cheapest rows first. Rows that
            // fail gain weight and move forward.
            index.init(rd->m + 1);
            for (int i = rd->m; i--;) {
                index[i].idx = i;
                index[i].weight = 0;
                for (int j = rd->n; j--;)
                    index[i].weight += rd->intensity[i * rd->n + j] == 0;
            }
            Support::quicksort(&(index[0]), rd->m);
            for (int i = rd->m; i--;)
                index[i].weight = 0;
            index[rd->m].idx = 10;
            home.notice(*this, AP_DISPOSE);
        }

        NestedSearch(Space& home, NestedSearch& b)
            : Brancher(home, b), done(b.done), index(b.index), q(b.q), rd(b.rd) {}

        IntVarArgs
        get_row(ModelSpace& row, int i) {
            IntVarArgs result(rd->n * rd->bt_max);
            for (int j = 0; j < rd->n; j++)
                for (int b = 0; b < rd->bt_max; b++)
                    result[j * rd->bt_max + b] = row.var(q[i * rd->n * rd->bt_max + j * rd->bt_max + b]);
            return result;
        }

    public:
        bool
        status(const Space&) const override {
            return !done;
        }

        Gecode::Choice*
        choice(Space& home) override {
            done = true;
            std::cout << "*";
            bool fail = false;
            for (int i = 0; i < rd->m; i++) {
                ModelSpace* row = down_cast<ModelSpace&>(home).clone();
                branch(*row, get_row(*row, index[i].idx), INT_VAR_NONE(), INT_VAL_SPLIT_MIN());
                Search::Options options;
                options.clone = false;
                if (Space* solution = dfs(row, options)) {
                    delete solution;
                    std::cerr << index[i].idx;
                } else {
                    fail = true;
                    index[i].weight += 1;
                    if (i && index[i] < index[i - 1])
                        std::swap(index[i], index[i - 1]);
                    break;
                }
            }
            return new Choice(*this, fail);
        }

        Choice*
        choice(const Space&, Archive& e) override {
            bool fail;
            e >> fail;
            return new Choice(*this, fail);
        }

        ExecStatus
        commit(Space&, const Gecode::Choice& choice, unsigned int) override {
            return down_cast<const Choice&>(choice).fail ? ES_FAILED : ES_OK;
        }

        void
        print(const Space&, const Gecode::Choice& choice, unsigned int, std::ostream& out) const override {
            out << (down_cast<const Choice&>(choice).fail ? "fail" : "ok");
        }

        Actor*
        copy(Space& home) override {
            return new (home) NestedSearch(home, *this);
        }

        static void
        post(Home home, Model::IntRefArray q, const RadiotherapyData& rd) {
            (void)new (home) NestedSearch(home, q, rd);
        }

        size_t
        dispose(Space& home) override {
            home.ignore(*this, AP_DISPOSE);
            if (!--index[index.size() - 1].idx) {
                index[index.size() - 1].idx = 10;
                for (int i = index.size() - 1; i--;)
                    index[i].weight *= 0.9;
            }
            q.~SharedArray<IntRef>();
            (void)Brancher::dispose(home);
            index.~SharedArray<Idx>();
            return sizeof(*this);
        }
    };

    void
    incr_sum(Model& model, IntRef x, Model::IntRefMatrix y, int mn) {
        auto s = model.int_auxs(y.size() - 1, 0, mn);
        for (std::size_t i = 1; i < y.size(); i++) {
            rel(model, s[i - 1] >= y[i] - y[i - 1]);
        }
        rel(model, y[0] + sum(s) <= x);
    }

    /**
     * \file
     * \brief %Example: %Radiotherapy
     *
     * Implementation of the model for cancer radiation treatment planning
     * from the paper
     *
     *   Davaatseren Baatar, Natashia Boland, Sebastian Brand, Peter J. Stuckey.
     *   Minimum Cardinality Matrix Decomposition into Consecutive-Ones Matrices:
     *   CP and IP Approaches. CPAIOR 2007
     *
     * \ingroup Example
     */
    Model
    radiotherapy_model(const ModelSizeOptions& opt) {
        const RadiotherapyData& rd = rds[opt.size()];
        Model model;
        auto beamtime = model.int_var(rd.bt_min, rd.ints_sum);
        auto k = model.int_var(0, rd.m * rd.n);
        auto n = model.int_vars(rd.bt_max, 0, rd.m * rd.n);
        auto q = model.int_vars(rd.m * rd.n * rd.bt_max, 0, rd.m * rd.n);

        IntArgs coefficients(rd.bt_max);
        for (int i = 0; i < rd.bt_max; i++)
            coefficients[i] = i + 1;
        linear(model, coefficients, n, IRT_EQ, beamtime);
        linear(model, n, IRT_EQ, k);

        // Row i*n+j holds the beam times of cell (i,j), one column per beam time.
        auto cells = model.matrix(q, rd.bt_max, rd.m * rd.n);
        for (int i = 0; i < rd.m; i++)
            for (int j = 0; j < rd.n; j++)
                linear(model, coefficients, cells.row(i * rd.n + j), IRT_EQ, rd.intensity[i * rd.n + j], IPL_DOM);

        for (int i = 0; i < rd.m; i++)
            for (int b = 0; b < rd.bt_max; b++)
                incr_sum(model, n[b], cells.slice(b, b + 1, i * rd.n, (i + 1) * rd.n), rd.m * rd.n);

        auto cost = model.int_aux(0, (rd.m * rd.n + 1) * (rd.ints_sum + 1));
        rel(model, cost == beamtime * (rd.m * rd.n + 1) + k);
        branch(model, {beamtime}, INT_VAR_NONE(), INT_VAL_MIN());
        branch(model, n, INT_VAR_NONE(), INT_VAL_SPLIT_MIN());

        branch(model, "radiotherapy nested row pricing", {q},
               ModelBrancherCallback(
                   [q, &rd](ModelBrancherContext& context) { NestedSearch::post(context.home(), q, rd); }));

        minimize(model, cost);
        ModelOutputFormat format;
        format.separator = ", ";
        output_text(model, "\nB / K = ");
        output(model, beamtime);
        output_text(model, " / ");
        output(model, k);
        output_text(model, ",\nN = {");
        output(model, n, format);
        output_text(model, "}\n");
        return model;
    }
} // namespace

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("Radiotherapy");
    opt.solutions(0);
    opt.size(0);
    opt.parse(argc, argv);
    if (opt.size() >= rds_n) {
        std::cerr << "Error: size must be between 0 and " << rds_n - 1 << '\n';
        return 1;
    }
    Model model = radiotherapy_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

#include "radiotherapy-instances.hpp"
// STATISTICS: example-any
