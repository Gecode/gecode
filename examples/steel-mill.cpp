/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2008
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

#include <algorithm>
#include <gecode/model/driver.hh>

#include <cassert>
#include <fstream>
#include <vector>

using namespace Gecode;

/** \brief Order-specifications
 *
 * Used in the steel-mill example.
 *
 */
//@{
using order_t = int (*)[2];    ///< Type of the order-specification
extern const int order_weight; ///< Weight-position in order-array elements
extern const int order_color;  ///< Color-position in order-array elements
//@}

/** \brief Constants for CSPLib instance of the Steel Mill Slab Design Problem.
 *
 * Used in the steel-mill example.
 */
//@{
extern int csplib_capacities[];         ///< Capacities
extern unsigned int csplib_ncapacities; ///< Number of capacities
extern unsigned int csplib_maxcapacity; ///< Maximum capacity
extern int csplib_loss[];               ///< Loss for all sizes
extern int csplib_orders[][2];          ///< Orders
extern unsigned int csplib_ncolors;     ///< Number of colors
extern unsigned int csplib_norders;     ///< Number of orders
//@}

/** \brief %SteelMillOptions for examples with size option and an additional
 * optional file name parameter.
 *
 * Used in the steel-mill example.
 */
class SteelMillOptions : public Options {
private:
    unsigned int _size;    ///< Size value
    int* _capacities;      ///< Capacities
    int _ncapacities;      ///< Number of capacities
    int _maxcapacity;      ///< Maximum capacity
    int* _loss;            ///< Loss for all sizes
    order_t _orders;       ///< Orders
    int _ncolors;          ///< Number of colors
    unsigned int _norders; ///< Number of orders
    bool _valid;           ///< Whether parsing succeeded
public:
    /// Initialize options for example with name \a n
    SteelMillOptions(const char* n)
        : Options(n), _size(csplib_norders), _capacities(csplib_capacities), _ncapacities(csplib_ncapacities),
          _maxcapacity(csplib_maxcapacity), _loss(csplib_loss), _orders(&(csplib_orders[0])), _ncolors(csplib_ncolors),
          _norders(csplib_norders), _valid(true) {}
    /// Print help text
    void help() override;
    /// Parse options from arguments \a argv (number is \a argc)
    bool parse(int& argc, char* argv[]);

    /// Return size
    unsigned int
    size() const {
        return _size;
    }
    /// Return capacities
    int*
    capacities() const {
        return _capacities;
    }
    /// Return number of capacities
    int
    ncapacities() const {
        return _ncapacities;
    }
    /// Return maximum of capacities
    int
    max_capacity() const {
        return _maxcapacity;
    }
    /// Return loss values
    int*
    loss() const {
        return _loss;
    }
    /// Return orders
    order_t
    orders() const {
        return _orders;
    }
    /// Return number of colors
    int
    ncolors() const {
        return _ncolors;
    }
    /// Return number of orders
    int
    norders() const {
        return _norders;
    }
    /// Return whether parsing succeeded
    bool
    valid() const {
        return _valid;
    }
};

/// Sort orders by weight
class SortByWeight {
public:
    /// The orders
    order_t orders;
    /// Initialize orders
    SortByWeight(order_t _orders) : orders(_orders) {}
    /// Sort order
    bool
    operator()(int i, int j) {
        // Order i comes before order j if the weight of i is larger than
        // the weight of j.
        return (orders[i][order_weight] > orders[j][order_weight]) ||
               (orders[i][order_weight] == orders[j][order_weight] && i < j);
    }
};

/**
 * \file
 * \brief %Example: Steel-mill slab design problem
 *
 * This model solves the Steel Mill Slab Design Problem (Problem 38 in
 * <a href="http://csplib.org">CSPLib</a>). The model is from Gargani
 * and Refalo, "An efficient model and strategy for the steel mill
 * slab design problem.", CP 2007, except that a decomposition of the
 * packing constraint is used. The symmetry-breaking search is from
 * Van Hentenryck and Michel, "The Steel Mill Slab Design Problem
 * Revisited", CPAIOR 2008.
 *
 * The program accepts an optional argument for a data-file containing
 * an instance of the problem. The format for the data-file is the following:
 * <pre>
 * "number of slab capacities" "sequence of capacities in increasing order"
 * "number of colors"
 * "number of orders"
 * "size order 1" "color of order 1"
 * "size order 2" "color of order 2"
 * ...
 * </pre>
 * Hard instances are available from <a href=
 * "http://becool.info.ucl.ac.be/steelmillslab">
 * http://becool.info.ucl.ac.be/steelmillslab</a>.
 *
 * \ingroup Example
 *
 */
namespace {
    class SteelMillBranch : public Brancher {
    protected:
        ViewArray<Int::IntView> slab;
        ViewArray<Int::IntView> slab_load;
        IntSharedArray weight;
        mutable int start;

        class Choice : public Gecode::Choice {
        public:
            int pos;
            int val;
            Choice(const Brancher& b, unsigned int a, int pos0, int val0)
                : Gecode::Choice(b, a), pos(pos0), val(val0) {}
            void
            archive(Archive& e) const override {
                Gecode::Choice::archive(e);
                e << alternatives() << pos << val;
            }
        };

        SteelMillBranch(Home home, ViewArray<Int::IntView>& slab0, ViewArray<Int::IntView>& slabload0,
                        IntSharedArray& weight0)
            : Brancher(home), slab(slab0), slab_load(slabload0), weight(weight0), start(0) {
            home.notice(*this, AP_DISPOSE);
        }
        SteelMillBranch(Space& home, SteelMillBranch& b) : Brancher(home, b), weight(b.weight), start(b.start) {
            slab.update(home, b.slab);
            slab_load.update(home, b.slab_load);
        }

    public:
        bool
        status(const Space&) const override {
            for (int i = start; i < slab.size(); i++)
                if (!slab[i].assigned()) {
                    start = i;
                    return true;
                }
            return false;
        }
        Gecode::Choice*
        choice(Space&) override {
            assert(!slab[start].assigned());
            unsigned int size = static_cast<unsigned int>(slab.size());
            int best_weight = 0;
            int pos = start;
            for (int i = start; i < slab.size(); i++)
                if (!slab[i].assigned()) {
                    if ((slab[i].size() == size) && (weight[i] > best_weight)) {
                        best_weight = weight[i];
                        pos = i;
                    } else if (slab[i].size() < size) {
                        size = slab[i].size();
                        best_weight = weight[i];
                        pos = i;
                    }
                }
            const int val = slab[pos].min();
            int firstzero = 0;
            while ((firstzero < slab_load.size()) && (slab_load[firstzero].min() > 0))
                firstzero++;
            assert((pos < slab_load.size()) && (val < slab.size()));
            return new Choice(*this, (val < firstzero) ? 2 : 1, pos, val);
        }
        Choice*
        choice(const Space&, Archive& e) override {
            unsigned int alt;
            int pos, val;
            e >> alt >> pos >> val;
            return new Choice(*this, alt, pos, val);
        }
        ExecStatus
        commit(Space& home, const Gecode::Choice& choice0, unsigned int a) override {
            const Choice& c = down_cast<const Choice&>(choice0);
            if (a)
                return me_failed(slab[c.pos].nq(home, c.val)) ? ES_FAILED : ES_OK;
            return me_failed(slab[c.pos].eq(home, c.val)) ? ES_FAILED : ES_OK;
        }
        void
        print(const Space&, const Gecode::Choice& choice0, unsigned int a, std::ostream& os) const override {
            const Choice& c = down_cast<const Choice&>(choice0);
            os << "slab[" << c.pos << "] " << ((a == 0) ? "=" : "!=") << " " << c.val;
        }
        Actor*
        copy(Space& home) override {
            return new (home) SteelMillBranch(home, *this);
        }
        static void
        post(Home home, ViewArray<Int::IntView>& slab, ViewArray<Int::IntView>& slab_load, IntSharedArray& weight) {
            (void)new (home) SteelMillBranch(home, slab, slab_load, weight);
        }
        size_t
        dispose(Space& home) override {
            home.ignore(*this, AP_DISPOSE);
            weight.~IntSharedArray();
            (void)Brancher::dispose(home);
            return sizeof(*this);
        }
    };

    enum { SYMMETRY_NONE, SYMMETRY_BRANCHING, SYMMETRY_LDSB };

    Model
    steel_mill_model(const SteelMillOptions& opt) {
        const unsigned int norders = opt.size(), nslabs = opt.size();
        Model model;
        auto slab = model.int_vars(norders, 0, nslabs - 1);
        auto slab_load = model.int_vars(nslabs, 0, 45);
        auto slab_cost = model.int_vars(nslabs, 0, Int::Limits::max);
        auto total_cost = model.int_var(0, Int::Limits::max);

        auto order_in_slab = model.bool_auxs(norders * nslabs);
        auto intslab = model.int_vars(norders * nslabs, 0, 1);
        for (std::size_t i = 0; i < order_in_slab.size(); i++)
            channel(model, order_in_slab[i], intslab[i]);
        for (unsigned int i = 0; i < norders; i++) {
            std::vector<Model::BoolExpr> tmp;
            tmp.reserve(nslabs);
            for (unsigned int j = 0; j < nslabs; j++)
                tmp.emplace_back(order_in_slab[j + i * nslabs]);
            channel(model, tmp, slab[i]);
        }
        for (unsigned int s = 0; s < nslabs; s++) {
            IntArgs coefficients(norders + 1);
            std::vector<IntRef> row;
            row.reserve(norders + 1);
            for (unsigned int i = 0; i < norders; i++) {
                coefficients[i] = opt.orders()[i][order_weight];
                row.push_back(intslab[s + i * nslabs]);
            }
            coefficients[norders] = -1;
            row.push_back(slab_load[s]);
            linear(model, coefficients, row, IRT_EQ, 0);
        }
        int totalweight = 0;
        for (unsigned int i = 0; i < norders; i++)
            totalweight += opt.orders()[i][order_weight];
        linear(model, IntArgs::create(nslabs, 1, 0), slab_load, IRT_EQ, totalweight);

        // Instance files may label colors from 1, so cover the largest label.
        int ncolors = opt.ncolors();
        for (unsigned int o = 0; o < norders; o++)
            ncolors = std::max(ncolors, opt.orders()[o][order_color] + 1);
        std::vector<int> color_order_count(ncolors, 0);
        for (unsigned int o = 0; o < norders; o++)
            color_order_count[opt.orders()[o][order_color]]++;
        auto no_color = model.bool_aux(0, 0);
        for (unsigned int s = 0; s < nslabs; s++) {
            std::vector<Model::BoolExpr> has_color;
            has_color.reserve(ncolors);
            for (int c = 0; c < ncolors; c++) {
                if (color_order_count[c] != 0) {
                    std::vector<Model::BoolExpr> hasc;
                    hasc.reserve(color_order_count[c]);
                    for (unsigned int o = 0; o < norders; o++)
                        if (opt.orders()[o][order_color] == c)
                            hasc.emplace_back(order_in_slab[s + o * nslabs]);
                    auto present = model.bool_aux();
                    rel(model, BOT_OR, hasc, present);
                    has_color.emplace_back(present);
                } else {
                    has_color.emplace_back(no_color);
                }
            }
            linear(model, IntArgs::create(ncolors, 1, 0), has_color, IRT_LQ, 2);
        }

        IntArgs loss(opt.max_capacity(), opt.loss());
        for (unsigned int s = 0; s < nslabs; s++)
            element(model, loss, slab_load[s], slab_cost[s]);
        IntArgs cost_coefficients = IntArgs::create(nslabs + 1, 1, 0);
        cost_coefficients[nslabs] = -1;
        linear(model, cost_coefficients, Model::IntExprArgs(slab_cost) << total_cost, IRT_EQ, 0);

        if (opt.symmetry() == SYMMETRY_BRANCHING) {
            IntArgs weights(norders);
            for (unsigned int i = 0; i < norders; i++)
                weights[i] = opt.orders()[i][order_weight];
            branch(model, "steel-mill branch", {Model::IntExprArgs(slab) << slab_load},
                   [slab, slab_load, weights](ModelBrancherContext& context) {
                       ViewArray<Int::IntView> slab_views(context.home(), context.var(slab));
                       ViewArray<Int::IntView> load_views(context.home(), context.var(slab_load));
                       IntSharedArray shared_weights(weights);
                       SteelMillBranch::post(context.home(), slab_views, load_views, shared_weights);
                   });
        } else if (opt.symmetry() == SYMMETRY_NONE) {
            branch(model, slab, INT_VAR_MAX_MIN(), INT_VAL_MIN());
        } else {
            std::vector<int> indices(norders);
            for (unsigned int i = 0; i < norders; i++)
                indices[i] = static_cast<int>(i);
            std::ranges::stable_sort(indices, [orders = opt.orders()](int i, int j) {
                return orders[i][order_weight] > orders[j][order_weight];
            });
            std::vector<IntRef> sorted;
            sorted.reserve(norders);
            for (int i : indices)
                sorted.push_back(slab[i]);
            branch(model, sorted, INT_VAR_SIZE_MIN(), INT_VAL_MIN(), {value_symmetry(IntArgs::create(nslabs, 0))});
        }

        minimize(model, total_cost);
        ModelOutputFormat format;
        format.separator = ", ";
        output_text(model, "What slab={");
        output(model, slab, format);
        output_text(model, "}\nSlab load={");
        output(model, slab_load, format);
        output_text(model, "}\nSlab cost={");
        output(model, slab_cost, format);
        output_text(model, "}\nTotal cost=");
        output(model, total_cost);
        output_text(model, "\n");
        output_callback(model, "steel-mill slab counts", {Model::IntExprArgs(slab_load) << slab_cost},
                        [slab_load, slab_cost](ModelOutputContext& context) {
                            int used = 0, costly = 0;
                            for (std::size_t i = 0; i < slab_load.size(); i++) {
                                const IntVar load = context.var(slab_load[i]);
                                const IntVar cost = context.var(slab_cost[i]);
                                if (!load.assigned() || !cost.assigned()) {
                                    context.stream() << '\n';
                                    return;
                                }
                                if (load.val() > 0)
                                    used++;
                                if (cost.val() > 0)
                                    costly++;
                            }
                            context.stream()
                                << "Number of slabs used=" << used << ", slabs with cost=" << costly << '\n'
                                << '\n';
                        });
        return model;
    }
} // namespace

/** \brief Main-function
 *  \relates SteelMill
 */
int
main(int argc, char* argv[]) {
    ModelDriverOptions<SteelMillOptions> opt("Steel Mill Slab design");
    opt.symmetry(SYMMETRY_BRANCHING);
    opt.symmetry(SYMMETRY_NONE, "none");
    opt.symmetry(SYMMETRY_BRANCHING, "branching");
    opt.symmetry(SYMMETRY_LDSB, "ldsb");
    opt.solutions(0);
    opt.parse(argc, argv);
    if (!opt.valid())
        return 1;
    Model model = steel_mill_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

void
SteelMillOptions::help() {
    Options::help();
    std::cerr << "\t(string), optional" << '\n'
              << "\t\tBenchmark to load." << '\n'
              << "\t\tIf none is given, the standard CSPLib instance is used." << '\n';
    std::cerr << "\t(unsigned int), optional" << '\n'
              << "\t\tNumber of orders to use, in the interval [0..norders]." << '\n'
              << "\t\tIf none is given, all orders are used." << '\n';
}

bool
SteelMillOptions::parse(int& argc, char* argv[]) {
    Options::parse(argc, argv);
    // Check number of arguments
    if (argc >= 4) {
        std::cerr << "Too many arguments given, max two allowed (given={";
        for (int i = 1; i < argc; ++i) {
            std::cerr << "\"" << argv[i] << "\"";
            if (i < argc - 1)
                std::cerr << ",";
        }
        std::cerr << "})." << '\n';
        _valid = false;
        return false;
    }
    // Parse options
    while (argc >= 2) {
        bool issize = true;
        for (int i = strlen(argv[argc - 1]); i-- && issize;)
            issize &= (isdigit(argv[argc - 1][i]) != 0);
        if (issize) {
            _size = atoi(argv[argc - 1]);
        } else {
            std::ifstream instance(argv[argc - 1]);
            if (instance.fail()) {
                std::cerr << "Argument \"" << argv[argc - 1] << "\" is neither an integer nor a readable file" << '\n';
                _valid = false;
                return false;
            }
            // Read file instance
            instance >> _ncapacities;
            _capacities = new int[_ncapacities];
            _maxcapacity = -1;
            for (int i = 0; i < _ncapacities; ++i) {
                instance >> _capacities[i];
                _maxcapacity = std::max(_maxcapacity, _capacities[i]);
            }
            instance >> _ncolors >> _norders;
            _orders = new int[_norders][2];
            for (unsigned int i = 0; i < _norders; ++i) {
                instance >> _orders[i][order_weight] >> _orders[i][order_color];
            }
        }

        --argc;
    }
    // Compute loss
    {
        _loss = new int[_maxcapacity + 1];
        _loss[0] = 0;
        int currcap = 0;
        for (int c = 1; c < _maxcapacity; ++c) {
            if (c > _capacities[currcap])
                ++currcap;
            _loss[c] = _capacities[currcap] - c;
        }
    }
    // Set size, if none given
    if (_size == 0) {
        _size = _norders;
    }
    // Check size reasonability
    if (_size == 0 || _size > _norders) {
        std::cerr << "Size must be between 1 and " << _norders << '\n';
        _valid = false;
        return false;
    }
    return true;
}

#include "steel-mill-instances.hpp"

// STATISTICS: example-any
