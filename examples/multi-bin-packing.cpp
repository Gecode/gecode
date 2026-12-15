/*
 *  Main authors:
 *     Stefano Gualandi <stefano.gualandi@gmail.com>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Stefano Gualandi, 2013
 *     Christian Schulte, 2014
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

#include <cstring>

using namespace Gecode;

namespace {
    extern const int* mbpp[];
    extern const char* name[];

    class Spec {
    protected:
        const int* data;
        const char* n;

    public:
        explicit Spec(const char* s) : data(nullptr), n(s) {
            for (int i = 0; name[i] != nullptr; i++)
                if (!std::strcmp(s, name[i])) {
                    data = mbpp[i];
                    break;
                }
        }
        bool
        valid() const {
            return data != nullptr;
        }
        int
        dimension() const {
            return data[0];
        }
        const char*
        iname() const {
            return n;
        }
        int
        items() const {
            return data[1];
        }
        int
        bins() const {
            return data[2];
        }
        int
        size(int i, int k) const {
            return data[3 + i * dimension() + k];
        }
        int
        capacity(int k) const {
            return data[3 + items() * dimension() + k];
        }
    };

    enum { MODEL_SINGLE, MODEL_MULTI };
    enum { BRANCH_DEGREE, BRANCH_AFC };
    enum { SYMMETRY_NONE, SYMMETRY_MAX_CONFLICT };

    /**
     * \file
     * \brief %Example: Multi-dimensional bin packing
     *
     * \ingroup Example
     */
    Model
    multi_bin_packing_model(const InstanceOptions& opt) {
        const Spec spec(opt.instance());
        if (!spec.valid())
            throw Exception("MultiBinPacking", "unknown instance");
        Model model;
        auto bin = model.int_vars(spec.items(), 0, spec.bins() - 1);
        auto load = model.int_vars(spec.bins() * spec.dimension(), 0, Int::Limits::max);

        if (opt.model() == MODEL_SINGLE) {
            // Column k holds the dimension-k load of every bin.
            auto loads = model.matrix(load, spec.dimension(), spec.bins());
            for (int k = 0; k < spec.dimension(); k++) {
                IntArgs sizes(spec.items());
                for (int j = 0; j < spec.bins(); j++)
                    rel(model, loads(k, j) <= spec.capacity(k));
                for (int i = 0; i < spec.items(); i++)
                    sizes[i] = spec.size(i, k);
                bin_packing(model, loads.column(k), bin, sizes);
            }
        } else {
            IntArgs capacities(spec.dimension());
            IntArgs sizes(spec.items() * spec.dimension());
            for (int k = 0; k < spec.dimension(); k++)
                capacities[k] = spec.capacity(k);
            for (int i = 0; i < spec.items(); i++)
                for (int k = 0; k < spec.dimension(); k++)
                    sizes[i * spec.dimension() + k] = spec.size(i, k);
            auto conflicts = bin_packing(model, spec.dimension(), load, bin, sizes, capacities);
            if (opt.symmetry() == SYMMETRY_MAX_CONFLICT)
                assign(model, conflicts, INT_ASSIGN_MIN());
        }

        if (opt.branching() == BRANCH_DEGREE)
            branch(model, bin, INT_VAR_DEGREE_SIZE_MAX(), INT_VAL_MIN());
        else
            branch(model, bin, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_MIN());

        const int items = spec.items();
        const int bins = spec.bins();
        const int dimensions = spec.dimension();
        const std::string instance_name = spec.iname();
        output_callback(model, "multi-bin-packing", {Model::IntExprArgs(bin) << load},
                        [bin, load, items, bins, dimensions, instance_name](ModelOutputContext& context) {
                            std::ostream& os = context.stream();
                            os << "\tInstance: " << instance_name << '\n';
                            const IntVarArgs bin_vars = context.var(bin);
                            const IntVarArgs load_vars = context.var(load);
                            if (!bin_vars.assigned()) {
                                os << "\tbins: " << bin_vars << '\n' << "\tload: " << load_vars << '\n';
                                return;
                            }
                            for (int j = 0; j < bins; j++) {
                                os << "\tbin[" << j << "]: ";
                                for (int i = 0; i < items; i++)
                                    if (bin_vars[i].val() == j)
                                        os << i << " ";
                                os << "\n\t\tloads: ";
                                for (int k = 0; k < dimensions; k++)
                                    os << load_vars[j * dimensions + k] << " ";
                                os << '\n';
                            }
                        });
        return model;
    }
} // namespace

int
main(int argc, char* argv[]) {
    ModelDriverOptions<InstanceOptions> opt("MultiBinPacking");
    opt.model(MODEL_MULTI);
    opt.model(MODEL_SINGLE, "single", "use single-dimensional bin-packing constraints");
    opt.model(MODEL_MULTI, "multi", "use single-dimensional bin-packing constraints");
    opt.branching(BRANCH_AFC);
    opt.branching(BRANCH_DEGREE, "degree");
    opt.branching(BRANCH_AFC, "afc");
    opt.decay(0.99);
    opt.symmetry(SYMMETRY_MAX_CONFLICT);
    opt.symmetry(SYMMETRY_NONE, "none");
    opt.symmetry(SYMMETRY_MAX_CONFLICT, "max-conflict");
    opt.instance("6-18-6-20_1");
    opt.solutions(1);
    opt.parse(argc, argv);
    if (!Spec(opt.instance()).valid()) {
        std::cerr << "Error: unknown instance" << '\n';
        return 1;
    }
    Model model = multi_bin_packing_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

#include "multi-bin-packing-instances.hpp"

// STATISTICS: example-any
