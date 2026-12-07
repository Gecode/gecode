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

#include <gecode/driver.hh>

#include <gecode/int.hh>

using namespace Gecode;

/// Instance data
namespace {

    /// Instances
    extern const int* mbpp[];
    /// Instance names
    extern const char* name[];

    /// A wrapper class for instance data
    class Spec {
    protected:
        /// Raw instance data
        const int* data;
        /// Instance name
        const char* n;
        /// Find instance by name \a s
        static const int*
        find(const char* s) {
            for (int i = 0; name[i] != nullptr; i++)
                if (!strcmp(s, name[i]))
                    return mbpp[i];
            return nullptr;
        }

    public:
        /// Initialize
        Spec(const char* s) : data(find(s)), n(s) {}
        /// Whether a valid specification has been found
        bool
        valid() const {
            return data != nullptr;
        }
        /// Return dimension
        int
        dimension() const {
            return data[0];
        }
        /// Return instance name
        const char*
        iname() const {
            return n;
        }
        /// Return number of items
        int
        items() const {
            return data[1];
        }
        /// Return number of bins
        int
        bins() const {
            return data[2];
        }
        /// Return item size for item \a i in dimension \a k
        int
        size(int i, int k) const {
            return data[3 + i * dimension() + k];
        }
        /// Return maximal capacity of bin \a j
        int
        capacity(int j) const {
            return data[3 + items() * dimension() + j];
        }
    };

} // namespace

/**
 * \brief %Example: Multi-dimensional bin packing
 *
 * \ingroup Example
 *
 */
class MultiBinPacking : public Script {
protected:
    /// Specification
    const Spec spec;
    /// Bin for each item
    IntVarArray bin;
    /// Load for each bin
    IntVarArray load;

public:
    /// Model variants
    enum {
        MODEL_SINGLE, ///< Use single-dimensional bin-packing constraints
        MODEL_MULTI   ///< Use multi-dimensional bin-packing constraint
    };
    /// Branching to use for the model
    enum {
        BRANCH_DEGREE, ///< Use degree for branching
        BRANCH_AFC     ///< Use AFC for branching
    };
    /// Symmetry breaking to use for the model
    enum {
        SYMMETRY_NONE,        ///< Do not use symmetry breaking
        SYMMETRY_MAX_CONFLICT ///< Use a maximal conflict set of items
    };
    /// Actual model
    MultiBinPacking(const InstanceOptions& opt)
        : Script(opt), spec(opt.instance()), bin(*this, spec.items(), 0, spec.bins() - 1),
          load(*this, spec.bins() * spec.dimension(), 0, Int::Limits::max) {

        switch (opt.model()) {
        case MODEL_SINGLE: {
            // Constrain load variables in every dimension
            for (int k = 0; k < spec.dimension(); k++)
                for (int j = 0; j < spec.bins(); j++)
                    rel(*this, load[j * spec.dimension() + k] <= spec.capacity(k));

            // Post bin-packing constraint for each dimension
            for (int k = 0; k < spec.dimension(); k++) {
                IntVarArgs l(spec.bins());
                for (int j = 0; j < spec.bins(); j++)
                    l[j] = load[j * spec.dimension() + k];
                IntArgs s(spec.items());
                for (int i = 0; i < spec.items(); i++)
                    s[i] = spec.size(i, k);

                bin_packing(*this, l, bin, s);
            }
        } break;
        case MODEL_MULTI: {
            // Every bin has the same capacity for a given dimension
            IntArgs c(spec.dimension());
            for (int k = 0; k < spec.dimension(); k++)
                c[k] = spec.capacity(k);

            // Item size for each dimension
            IntArgs s(spec.items() * spec.dimension());
            for (int i = 0; i < spec.items(); i++)
                for (int k = 0; k < spec.dimension(); k++)
                    s[i * spec.dimension() + k] = spec.size(i, k);

            // Post multidimensional bin_packing constraint
            IntSet mc = bin_packing(*this, spec.dimension(), load, bin, s, c);

            // Symmetry breaking
            if (opt.symmetry() == SYMMETRY_MAX_CONFLICT) {
                // Use a maximal conflict set by assigning items to fixed bins
                IntVarArgs bc(mc.size());
                int j = 0;
                for (IntSetValues i(mc); i(); ++i)
                    bc[j++] = bin[i.val()];
                assign(*this, bc, INT_ASSIGN_MIN());
            }
        } break;
        }

        // Branching strategy
        switch (opt.branching()) {
        case BRANCH_DEGREE:
            branch(*this, bin, INT_VAR_DEGREE_SIZE_MAX(), INT_VAL_MIN());
            break;
        case BRANCH_AFC:
            branch(*this, bin, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_MIN());
            break;
        }
    }
    /// Constructor for cloning \a s
    MultiBinPacking(MultiBinPacking& s) : Script(s), spec(s.spec) {
        bin.update(*this, s.bin);
        load.update(*this, s.load);
    }
    /// Perform copying during cloning
    Space*
    copy() override {
        return new MultiBinPacking(*this);
    }
    /// Print solution
    void
    print(std::ostream& os) const override {
        os << "\tInstance: " << spec.iname() << '\n';
        if (bin.assigned()) {
            for (int j = 0; j < spec.bins(); j++) {
                os << "\tbin[" << j << "]: ";
                for (int i = 0; i < spec.items(); i++)
                    if (bin[i].val() == j)
                        os << i << " ";
                os << "\n\t\tloads: ";
                for (int k = 0; k < spec.dimension(); k++)
                    os << load[j * spec.dimension() + k] << " ";
                os << '\n';
            }
        } else {
            os << "\tbins: " << bin << '\n' << "\tload: " << load << '\n';
        }
    }
};

/** \brief Main-function
 *  \relates MultiBinPacking
 */
int
main(int argc, char* argv[]) {
    InstanceOptions opt("MultiBinPacking");
    opt.model(MultiBinPacking::MODEL_MULTI);
    opt.model(MultiBinPacking::MODEL_SINGLE, "single", "use single-dimensional bin-packing constraints");
    opt.model(MultiBinPacking::MODEL_MULTI, "multi", "use single-dimensional bin-packing constraints");
    opt.branching(MultiBinPacking::BRANCH_AFC);
    opt.branching(MultiBinPacking::BRANCH_DEGREE, "degree");
    opt.branching(MultiBinPacking::BRANCH_AFC, "afc");
    opt.decay(0.99);
    opt.symmetry(MultiBinPacking::SYMMETRY_MAX_CONFLICT);
    opt.symmetry(MultiBinPacking::SYMMETRY_NONE, "none");
    opt.symmetry(MultiBinPacking::SYMMETRY_MAX_CONFLICT, "max-conflict");
    opt.instance("6-18-6-20_1");
    opt.solutions(1);
    opt.parse(argc, argv);
    if (!Spec(opt.instance()).valid()) {
        std::cerr << "Error: unknown instance" << '\n';
        return 1;
    }
    Script::run<MultiBinPacking, DFS, InstanceOptions>(opt);
    return 0;
}

#include "examples/multi-bin-packing-instances.hpp"

// STATISTICS: example-any
