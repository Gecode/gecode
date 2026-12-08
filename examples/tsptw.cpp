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

#include <algorithm>
#include <string>
#include <utility>

using namespace Gecode;

/// Instances for TSPTW
namespace {

    /// Built-in TSPTW instance
    class Builtin {
    public:
        /// Number of nodes, node 0 is the depot
        int n;
        /// Travel times
        const int* d;
        /// Ready and due time for each node
        const int* w;
    };

    /// Instance rbg010a (Ascheuer)
    const int pa_n = 11;
    const int pa_d[pa_n * pa_n] = {0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  0,  71, 0,  85, 85, 85, 96, 85, 85, 97, 85,
                                   77, 50, 65, 0,  77, 77, 62, 77, 77, 62, 77, 74, 64, 74, 88, 0,  88, 80, 88, 88, 82,
                                   88, 87, 44, 54, 68, 68, 0,  60, 68, 68, 62, 68, 67, 51, 75, 51, 51, 51, 0,  51, 51,
                                   80, 51, 65, 53, 64, 78, 78, 78, 68, 0,  78, 69, 78, 76, 51, 67, 69, 69, 69, 75, 69,
                                   0,  75, 69, 63, 43, 61, 71, 71, 71, 43, 71, 71, 0,  71, 68, 53, 64, 78, 78, 78, 68,
                                   78, 78, 69, 0,  80, 42, 66, 52, 52, 52, 70, 52, 52, 70, 52, 0};
    const int pa_w[2 * pa_n] = {0,    9396, 0,    865,  399,  1299, 550,  1450, 685,  1585, 819,
                                1719, 1208, 2108, 1412, 2312, 1701, 2330, 2413, 3313, 3798, 4698};

    /// Instance n20w20.001 (Dumas et al.)
    const int pb_n = 21;
    const int pb_d[pb_n * pb_n] = {
        0,  19, 17, 34, 7,  20, 10, 17, 28, 15, 23, 29, 23, 29, 21, 20, 9,  16, 21, 13, 12, 19, 0,  10, 41, 26, 3,  27,
        25, 15, 17, 17, 14, 18, 48, 17, 6,  21, 14, 17, 13, 31, 17, 10, 0,  47, 23, 13, 26, 15, 25, 22, 26, 24, 27, 44,
        7,  5,  23, 21, 25, 18, 29, 34, 41, 47, 0,  36, 39, 25, 51, 36, 24, 27, 38, 25, 44, 54, 45, 25, 28, 26, 28, 27,
        7,  26, 23, 36, 0,  27, 11, 17, 35, 22, 30, 36, 30, 22, 25, 26, 14, 23, 28, 20, 10, 20, 3,  13, 39, 27, 0,  26,
        27, 12, 15, 14, 11, 15, 49, 20, 9,  20, 11, 14, 11, 30, 10, 27, 26, 25, 11, 26, 0,  26, 31, 14, 23, 32, 22, 25,
        31, 28, 6,  17, 21, 15, 4,  17, 25, 15, 51, 17, 27, 26, 0,  39, 31, 38, 38, 38, 34, 13, 20, 26, 31, 36, 28, 27,
        28, 15, 25, 36, 35, 12, 31, 39, 0,  17, 9,  2,  11, 56, 32, 21, 24, 13, 11, 15, 35, 15, 17, 22, 24, 22, 15, 14,
        31, 17, 0,  9,  18, 8,  39, 29, 21, 8,  4,  7,  4,  18, 23, 17, 26, 27, 30, 14, 23, 38, 9,  9,  0,  11, 2,  48,
        33, 23, 17, 7,  2,  10, 27, 29, 14, 24, 38, 36, 11, 32, 38, 2,  18, 11, 0,  13, 57, 31, 20, 25, 14, 13, 17, 36,
        23, 18, 27, 25, 30, 15, 22, 38, 11, 8,  2,  13, 0,  47, 34, 24, 16, 7,  2,  10, 26, 29, 48, 44, 44, 22, 49, 25,
        34, 56, 39, 48, 57, 47, 0,  46, 48, 31, 42, 46, 40, 21, 21, 17, 7,  54, 25, 20, 31, 13, 32, 29, 33, 31, 34, 46,
        0,  11, 29, 28, 32, 25, 33, 20, 6,  5,  45, 26, 9,  28, 20, 21, 21, 23, 20, 24, 48, 11, 0,  23, 19, 22, 17, 32,
        9,  21, 23, 25, 14, 20, 6,  26, 24, 8,  17, 25, 16, 31, 29, 23, 0,  11, 15, 9,  10, 16, 14, 21, 28, 23, 11, 17,
        31, 13, 4,  7,  14, 7,  42, 28, 19, 11, 0,  5,  3,  21, 21, 17, 25, 26, 28, 14, 21, 36, 11, 7,  2,  13, 2,  46,
        32, 22, 15, 5,  0,  8,  25, 13, 13, 18, 28, 20, 11, 15, 28, 15, 4,  10, 17, 10, 40, 25, 17, 9,  3,  8,  0,  19,
        12, 31, 29, 27, 10, 30, 4,  27, 35, 18, 27, 36, 26, 21, 33, 32, 10, 21, 25, 19, 0};
    const int pb_w[2 * pb_n] = {0,   408, 62,  68,  181, 205, 306, 324, 214, 217, 51, 61, 102, 129,
                                175, 186, 250, 263, 3,   23,  21,  49,  79,  90,  78, 96, 140, 154,
                                354, 386, 42,  63,  2,   13,  24,  42,  20,  33,  9,  21, 275, 300};

    /// The instances
    const Builtin instances[] = {{pa_n, pa_d, pa_w}, {pb_n, pb_d, pb_w}};
    /// Number of instances
    const unsigned int n_instances = sizeof(instances) / sizeof(Builtin);

    /**
     * \brief Reader spec for TSPTW files
     *
     * The format of López-Ibáñez and Blum's collection: the number of nodes
     * (including the depot), the travel time matrix, and the ready and due
     * time of each node. See Instance::Spec for the spec language.
     *
     * \relates TSPTW
     */
    const char* instance_spec = R"(format tsptw

comment "#"
n: 2..1000
dist[n][n]: 0..gecode.int_max / 2 / n

type time = 0..gecode.int_max / 2
repeat n as nodes {
  each node
  ready: time
  due: time
}

check node.ready <= node.due "the time window of a node is invalid"
check nodes[0].ready == 0 "the depot (node 0) must open at time 0"
)";

    /// TSPTW instance
    class Problem {
    public:
        /// Number of nodes, node 0 is the depot (0 if invalid)
        int n;
        /// Travel times
        IntSharedArray d;
        /// Ready and due time for each node
        IntSharedArray w;
        /**
         * \brief Initialize from the instance in \a opt
         *
         * A number selects a built-in instance, anything else is a file.
         * Throws Instance::Error if the file cannot be read.
         */
        Problem(const InstanceOptions& opt) : n(0) {
            unsigned int b;
            if (opt.builtin(b)) {
                if (b >= n_instances)
                    return;
                n = instances[b].n;
                d = IntSharedArray(IntArgs(n * n, instances[b].d));
                w = IntSharedArray(IntArgs(2 * n, instances[b].w));
            } else if (opt.is_file()) {
                // The spec has checked the data
                Instance::Data data = opt.data();
                int m = static_cast<int>(data.integer("n"));
                IntArgs ready = data.ints("ready"), due = data.ints("due");
                IntArgs win(2 * m);
                for (int i = 0; i < m; i++) {
                    win[2 * i] = ready[i];
                    win[2 * i + 1] = due[i];
                }
                d = IntSharedArray(data.ints("dist"));
                w = IntSharedArray(win);
                n = m;
            }
        }
        /// Whether an instance was found
        bool
        valid() const {
            return n > 0;
        }
    };

    /// Search engines
    enum { SEARCH_BAB, SEARCH_ASTAR, SEARCH_CABS };

    /// Retained tour variables, for output and search guidance
    struct Tour {
        /// Customer at each position of the tour
        Model::IntRefArray customers;
        /// Travel time to each position, and back to the depot
        Model::IntRefArray travel;
        /// Start of service at each position
        Model::IntRefArray service;
        /// Total travel time
        IntRef total;
    };

    /**
     * \file
     * \brief %Example: Travelling salesperson with time windows
     *
     * Starting and ending at the depot, visit every customer once such that
     * service at each customer starts within its time window (waiting is
     * allowed). Minimize the total travel time. The instances are from
     * <a href="https://lopez-ibanez.eu/tsptw-instances">López-Ibáñez and
     * Blum's collection</a>. The instance is either the number of a built-in
     * instance or a file from that collection.
     *
     * The tour is built from the depot one customer at a time. With the
     * experimental heuristic search engines, the minimal total travel time
     * is the bound. CABS also uses dominance: a partial tour dominates
     * another if it has visited the same customers, ends at the same
     * customer, and is neither later nor more expensive.
     *
     * \ingroup Example
     */
    Model
    tsptw_model(const InstanceOptions& opt, const Problem& p, Tour& tour) {
        const int n = p.n;
        Model model;
        auto x = model.int_vars(n - 1, 1, n - 1);
        auto pos = model.int_auxs(n - 1, 0, n - 2);
        auto c = model.int_vars(n, 0, Int::Limits::max);
        auto t = model.int_vars(n - 1, 0, p.w[1]);
        auto total = model.int_var(0, Int::Limits::max);
        tour = {x, c, t, total};

        IntArgs d(n * n), from(n), to(n), ready(n), due(n);
        for (int i = 0; i < n * n; i++)
            d[i] = p.d[i];
        for (int i = 0; i < n; i++) {
            from[i] = p.d[i];
            to[i] = p.d[i * n];
            ready[i] = p.w[2 * i];
            due[i] = p.w[2 * i + 1];
        }
        channel(model, x, 1, pos, 0, opt.ipl());
        // Shortest travel times between customers (not via the depot), as
        // the travel times need not be metric
        IntArgs s(d);
        for (int k = 1; k < n; k++)
            for (int i = 0; i < n; i++)
                for (int j = 0; j < n; j++)
                    s[i * n + j] = std::min(s[i * n + j], s[i * n + k] + s[k * n + j]);
        // Customer j precedes k if j cannot be served after k
        for (int j = 1; j < n; j++)
            for (int k = 1; k < n; k++)
                if ((j != k) && (ready[k] + s[k * n + j] > due[j]))
                    rel(model, pos[j - 1] < pos[k - 1]);
        element(model, from, x[0], 0, c[0]);
        rel(model, t[0] == max(element(ready, x[0]), c[0]));
        // Travel time between consecutive customers
        TupleSet legs(3);
        for (int j = 1; j < n; j++)
            for (int k = 1; k < n; k++)
                if (j != k)
                    legs.add({j, k, d[j * n + k]});
        legs.finalize();
        for (int i = 1; i < n - 1; i++) {
            extensional(model, {x[i - 1], x[i], c[i]}, legs);
            rel(model, t[i] == max(element(ready, x[i]), t[i - 1] + c[i]));
        }
        for (int i = 0; i < n - 1; i++)
            rel(model, t[i] <= element(due, x[i]));
        element(model, to, x[n - 2], 0, c[n - 1]);
        rel(model, t[n - 2] + c[n - 1] <= due[0]);
        linear(model, c, IRT_EQ, total);
        // Assign the next customer on every alternative: CABS prefix dominance
        // does not account for value exclusions on the unassigned suffix.
        branch(model, x, INT_VAR_NONE(), INT_VALUES_MIN());
        minimize(model, total);

        output_callback(model, "tsptw", {Model::IntExprArgs(x) << total}, [x, total](ModelOutputContext& context) {
            context.stream() << "\tTour: 0";
            for (IntRef customer : x)
                context.stream() << " -> " << context.var(customer);
            context.stream() << " -> 0" << '\n' << "\tTravel time: " << context.var(total) << '\n';
        });
        return model;
    }

#ifdef GECODE_HAS_EXPERIMENTAL
    /// Return the number of positions of \a tour assigned from the start in \a home
    int
    prefix(const ModelSpace& home, const Tour& tour) {
        int k = 0;
        while (std::cmp_less(k, tour.customers.size()) && home.var(tour.customers[k]).assigned())
            k++;
        return k;
    }

    /// Store the customers in the first \a k positions of \a tour in \a home in \a v
    void
    visited(const ModelSpace& home, const Tour& tour, int k, Support::BitSet<Region>& v) {
        for (int i = 0; i < k; i++)
            v.set(static_cast<unsigned int>(home.var(tour.customers[i]).val()));
    }

    /// Whether the first \a k positions of \a a and \a b visit the same customers
    bool
    same_visited(const ModelSpace& a, const ModelSpace& b, const Tour& tour, int k) {
        Region r;
        Support::BitSet<Region> v(r, static_cast<unsigned int>(tour.customers.size() + 1));
        visited(a, tour, k, v);
        // Both prefixes visit k different customers, so inclusion is equality
        for (int i = 0; i < k; i++)
            if (!v.get(static_cast<unsigned int>(b.var(tour.customers[i]).val())))
                return false;
        return true;
    }

    /// Return the travel time of the first \a k (assigned) positions of \a tour in \a home
    int
    prefix_cost(const ModelSpace& home, const Tour& tour, int k) {
        int s = 0;
        for (int i = 0; i < k; i++)
            s += home.var(tour.travel[i]).val();
        return s;
    }

    /// Whether the partial tour of \a a dominates the one of \a b
    bool
    dominates(const ModelSpace& a, const ModelSpace& b, const Tour& tour) {
        int k = prefix(a, tour);
        if ((k == 0) || (k != prefix(b, tour)) ||
            (a.var(tour.customers[k - 1]).val() != b.var(tour.customers[k - 1]).val()))
            return false;
        return (a.var(tour.service[k - 1]).val() <= b.var(tour.service[k - 1]).val()) &&
               (prefix_cost(a, tour, k) <= prefix_cost(b, tour, k)) && same_visited(a, b, tour, k);
    }

    /// Return a key for dominance of the partial tour in \a home
    std::size_t
    dominance_key(const ModelSpace& home, const Tour& tour) {
        int k = prefix(home, tour);
        Region r;
        unsigned int n = static_cast<unsigned int>(tour.customers.size() + 1);
        Support::BitSet<Region> v(r, n);
        visited(home, tour, k, v);
        // The customers in increasing order, so that equal sets hash equally
        std::size_t h = 0;
        for (unsigned int i = v.next(0); i < n; i = v.next(i + 1))
            cmb_hash(h, i);
        cmb_hash(h, k > 0 ? home.var(tour.customers[k - 1]).val() : 0);
        return h;
    }
#endif

    /// Run \a model with the search engine that \a opt selects
    void
    run_search(ModelDriverOptions<InstanceOptions>& opt, Model model, [[maybe_unused]] const Tour& tour) {
        switch (opt.search()) {
        case SEARCH_BAB:
            run_model(opt, std::move(model));
            break;
#ifdef GECODE_HAS_EXPERIMENTAL
        case SEARCH_ASTAR:
        case SEARCH_CABS: {
            Search::HeuristicGuidance g(Sense::Minimize, [&tour](const Space& s) -> std::int64_t {
                return down_cast<const ModelSpace&>(s).var(tour.total).min();
            });
            g.dominates = [&tour](const Space& a, const Space& b) {
                return dominates(down_cast<const ModelSpace&>(a), down_cast<const ModelSpace&>(b), tour);
            };
            g.dominance_key = [&tour](const Space& s) { return dominance_key(down_cast<const ModelSpace&>(s), tour); };
            opt.guidance(&g);
            if (opt.search() == SEARCH_ASTAR)
                ModelScript::run<ModelScript, AStar>(opt, std::move(model));
            else
                ModelScript::run<ModelScript, CABS>(opt, std::move(model));
            // The guidance lives only in this block
            opt.guidance(nullptr);
        } break;
#endif
        }
    }

} // namespace

int
main(int argc, char* argv[]) {
    ModelDriverOptions<InstanceOptions> opt("TSPTW", instance_spec);
    opt.instance("0");
    opt.solutions(0);
    opt.search(SEARCH_BAB);
    opt.search(SEARCH_BAB, "bab", "branch and bound");
#ifdef GECODE_HAS_EXPERIMENTAL
    opt.search(SEARCH_ASTAR, "astar", "A*");
    opt.search(SEARCH_CABS, "cabs", "complete anytime beam search");
#endif
    opt.parse(argc, argv);
    try {
        const Problem p(opt);
        if (!p.valid()) {
            std::cerr << "Error: instance must be a number between 0 and " << n_instances - 1 << " or a file" << '\n';
            return 1;
        }
        Tour tour;
        run_search(opt, tsptw_model(opt, p, tour), tour);
    } catch (const Instance::Error& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    return 0;
}

// STATISTICS: example-any
