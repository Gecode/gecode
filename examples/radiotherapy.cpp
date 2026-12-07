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

#include <gecode/driver.hh>
#include <gecode/int.hh>
#include <gecode/minimodel.hh>

using namespace Gecode;

/// Instance data for radio therapy problem
class RadiotherapyData {
private:
    /// Compute incremental sum
    int
    incr_sum(int row) {
        int sum = intensity[row * n];
        for (int i = 1; i < n; i++)
            sum += std::max(intensity[row * n + i] - intensity[row * n + i - 1], 0);
        return sum;
    }

public:
    const int m;          ///< Height of intensity matrix
    const int n;          ///< Width of intensity matrix
    const int* intensity; ///< Intensity matrix

    int bt_min;   ///< Minimal beam time (computed from other parameters)
    int bt_max;   ///< Maximal beam time (computed from other parameters)
    int ints_sum; ///< Sum of all intensities

    /// Construct instance data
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
} // namespace

/**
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
 *
 */

class Radiotherapy : public IntMinimizeScript {
private:
    /// Instance data
    const RadiotherapyData rd;

    /// Total beam-on time
    IntVar beamtime;
    /// Number of shape matrices
    IntVar k;
    /// n[b] is the number of shape matrices with associated beam-on time b
    IntVarArray n;
    /// Q[i,j,b] is the number of shape matrices with associated beam-on time b that expose cell (i,j)
    IntVarArray q;

    /// Cost to be minimized
    IntVar _cost;

public:
    /// The actual problem
    Radiotherapy(const SizeOptions& opt) : IntMinimizeScript(opt), rd(rds[opt.size()]) {

        // Initialize variables
        beamtime = IntVar(*this, rd.bt_min, rd.ints_sum);
        k = IntVar(*this, 0, rd.m * rd.n);
        n = IntVarArray(*this, rd.bt_max, 0, rd.m * rd.n);
        q = IntVarArray(*this, rd.m * rd.n * rd.bt_max, 0, rd.m * rd.n);

        IntArgs coeffs(rd.bt_max);
        for (int i = 0; i < rd.bt_max; i++)
            coeffs[i] = i + 1;
        linear(*this, coeffs, n, IRT_EQ, beamtime);
        linear(*this, n, IRT_EQ, k);

        for (int i = 0; i < rd.m; i++) {
            for (int j = 0; j < rd.n; j++) {
                IntVarArgs qs(rd.bt_max);
                for (int b = 0; b < rd.bt_max; b++)
                    qs[b] = q[i * rd.n * rd.bt_max + j * rd.bt_max + b];
                linear(*this, coeffs, qs, IRT_EQ, rd.intensity[i * rd.n + j], IPL_DOM);
            }
        }

        for (int i = 0; i < rd.m; i++) {
            for (int b = 0; b < rd.bt_max; b++) {
                IntVarArgs qs(rd.n);
                for (int j = 0; j < rd.n; j++)
                    qs[j] = q[i * rd.n * rd.bt_max + j * rd.bt_max + b];
                incr_sum(n[b], qs, rd.m * rd.n);
            }
        }

        _cost = IntVar(*this, 0, (rd.m * rd.n + 1) * (rd.ints_sum + 1));
        rel(*this, _cost == beamtime * (rd.m * rd.n + 1) + k);

        // First branch over beamtime and N
        IntVarArgs ba({beamtime});
        branch(*this, ba, INT_VAR_NONE(), INT_VAL_MIN());
        branch(*this, n, INT_VAR_NONE(), INT_VAL_SPLIT_MIN());

        // Then perform a nested search over q
        NestedSearch::post(*this);
    }

    /// Post incremental sum constraint
    void
    incr_sum(IntVar& x, IntVarArgs& y, int mn) {
        IntVarArgs s(*this, y.size() - 1, 0, mn);
        IntVarArgs t(y.size());
        t[0] = y[0];
        for (int i = 1; i < y.size(); i++) {
            rel(*this, s[i - 1] >= y[i] - y[i - 1]);
            t[i] = s[i - 1];
        }
        linear(*this, t, IRT_LQ, x);
    }

    /// Constructor for cloning \a s
    Radiotherapy(Radiotherapy& s) : IntMinimizeScript(s), rd(s.rd) {
        beamtime.update(*this, s.beamtime);
        n.update(*this, s.n);
        k.update(*this, s.k);
        _cost.update(*this, s._cost);
        q.update(*this, s.q);
    }

    /// Perform copying during cloning
    Space*
    copy() override {
        return new Radiotherapy(*this);
    }

    /// Cost to be minimized
    IntVar
    cost() const override {
        return _cost;
    }

    /// Print solution
    void
    print(std::ostream& os) const override {
        os << '\n' << "B / K = " << beamtime << " / " << k << ",\nN = " << n << '\n';
    }

    /// Nested search on the q variables
    class NestedSearch : public Brancher {
    private:
        /// Flag that the brancher is done after one commit
        bool done;
        /// Mapping of index to weight
        struct Idx {
            int idx;    ///< Index
            int weight; ///< Weight
            /// Sort order (higher weights go first)
            bool
            operator<(const Idx& rhs) const {
                return weight > rhs.weight;
            }
        };
        /// Weighted ordering of rows
        SharedArray<Idx> index;
        /// Choice that only signals failure or success
        class Choice : public Gecode::Choice {
        public:
            /// Whether brancher should fail
            bool fail;
            /// Initialize choice for brancher \a b
            Choice(const Brancher& b, bool fail0) : Gecode::Choice(b, 1), fail(fail0) {}
            /// Archive into \a e
            void
            archive(Archive& e) const override {
                Gecode::Choice::archive(e);
                e.put(fail);
            }
        };
        /// Construct brancher
        NestedSearch(Space& home) : Brancher(home), done(false) {
            Radiotherapy& rt = down_cast<Radiotherapy&>(home);
            // Set up ordering of rows.  As a heuristic, pre-order the rows
            // with the potentially cheapest ones first.
            index.init(rt.rd.m + 1);
            for (int i = rt.rd.m; i--;) {
                index[i].idx = i;
                index[i].weight = 0;
                for (int j = rt.rd.n; j--;)
                    index[i].weight += rt.rd.intensity[i * rt.rd.n + j] == 0;
            }
            Support::quicksort(&(index[0]), rt.rd.m);
            for (int i = rt.rd.m; i--;)
                index[i].weight = 0;
            index[rt.rd.m].idx = 10;
            // A shared object must be disposed properly
            home.notice(*this, AP_DISPOSE);
        }
        /// Copy constructor
        NestedSearch(Space& home, NestedSearch& b) : Brancher(home, b), done(b.done), index(b.index) {}

    public:
        bool
        status(const Space&) const override {
            return !done;
        }

        IntVarArgs
        get_row(Radiotherapy* row, int i) {
            IntVarArgs ri(row->rd.n * row->rd.bt_max);
            for (int j = 0; j < row->rd.n; j++) {
                for (int b = 0; b < row->rd.bt_max; b++) {
                    ri[j * row->rd.bt_max + b] = row->q[i * row->rd.n * row->rd.bt_max + j * row->rd.bt_max + b];
                }
            }
            return ri;
        }
        /// Return choice
        Gecode::Choice*
        choice(Space& home) override {
            done = true;
            Radiotherapy& rt = down_cast<Radiotherapy&>(home);

            std::cout << "*";

            // Perform nested search for each row
            bool fail = false;
            for (int i = 0; i < rt.rd.m; i++) {
                // Create fresh clone for row i
                Radiotherapy* row = rt.clone();

                // Branch over row i
                branch(*row, get_row(row, index[i].idx), INT_VAR_NONE(), INT_VAL_SPLIT_MIN());
                Search::Options o;
                o.clone = false;
                if (Radiotherapy* new_sol = dfs(row, o)) {
                    // Found a solution for row i, so try to find one for i+1
                    delete new_sol;
                    std::cerr << index[i].idx;
                } else {
                    // Found no solution for row i, so back to search the N variables
                    fail = true;
                    index[i].weight += 1;
                    if (i && index[i] < index[i - 1])
                        std::swap(index[i], index[i - 1]);
                    break;
                }
            }

            return new Choice(*this, fail);
        }
        /// Return choice
        Choice*
        choice(const Space&, Archive& e) override {
            bool fail;
            e >> fail;
            return new Choice(*this, fail);
        }
        /// Perform commit for choice \a _c and alternative \a a
        ExecStatus
        commit(Space&, const Gecode::Choice& _c, unsigned int) override {
            return down_cast<const Choice&>(_c).fail ? ES_FAILED : ES_OK;
        }
        /// Print explanation
        void
        print(const Space&, const Gecode::Choice& _c, unsigned int, std::ostream& o) const override {
            const Choice& c = down_cast<const Choice&>(_c);
            o << (c.fail ? "fail" : "ok");
        }
        /// Copy brancher
        Actor*
        copy(Space& home) override {
            return new (home) NestedSearch(home, *this);
        }
        /// Post brancher
        static void
        post(Home home) {
            (void)new (home) NestedSearch(home);
        }
        /// Dispose member function
        size_t
        dispose(Space& home) override {
            home.ignore(*this, AP_DISPOSE);
            // Periodic scaling of weights
            if (!--index[index.size() - 1].idx) {
                index[index.size() - 1].idx = 10;
                for (int i = index.size() - 1; i--;)
                    index[i].weight *= 0.9;
            }
            (void)Brancher::dispose(home);
            index.~SharedArray<Idx>();
            return sizeof(*this);
        }
    };
};

/** \brief Main-function
 *  \relates Radiotherapy
 */
int
main(int argc, char* argv[]) {
    SizeOptions opt("Radiotherapy");
    opt.solutions(0);
    opt.size(0);
    opt.parse(argc, argv);

    if (opt.size() >= rds_n) {
        std::cerr << "Error: size must be between 0 and " << rds_n - 1 << '\n';
        return 1;
    }

    IntMinimizeScript::run<Radiotherapy, BAB, SizeOptions>(opt);
    return 0;
}

#include "examples/radiotherapy-instances.hpp"

// STATISTICS: example-any
