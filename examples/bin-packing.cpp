/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2010
 *
 *  Bugfixes provided by:
 *     Florian Fontan <dev@florian-fontan.fr>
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

#include <algorithm>

using namespace Gecode;

// Instance data
namespace {

    // Instances
    extern const int* bpp[];
    // Instance names
    extern const char* name[];

    /// A wrapper class for instance data
    class Spec {
    protected:
        /// Raw instance data
        const int* data;
        /// Lower and upper bound
        int l, u;

    public:
        /// Whether a valid specification has been found
        bool
        valid() const {
            return data != nullptr;
        }
        /// Return maximal capacity of a bin
        int
        capacity() const {
            return data[0];
        }
        /// Return number of items
        int
        items() const {
            return data[1];
        }
        /// Return size of item \a i
        int
        size(int i) const {
            return data[i + 2];
        }

    protected:
        /// Find instance by name \a s
        static const int*
        find(const char* s) {
            for (int i = 0; name[i] != nullptr; i++)
                if (!strcmp(s, name[i]))
                    return bpp[i];
            return nullptr;
        }
        /// Compute lower bound
        int
        clower() const {
            /*
             * The lower bound is due to: S. Martello, P. Toth. Lower bounds
             * and reduction procedures for the bin packing problem.
             * Discrete and applied mathematics, 28(1):59-70, 1990.
             */
            const int c = capacity(), n = items();
            int l = 0;

            // Items in N1 are from 0 ... n1 - 1
            int n1 = 0;
            // Items in N2 are from n1 ... n12 - 1, we count elements in N1 and N2
            int n12 = 0;
            // Items in N3 are from n12 ... n3 - 1
            int n3 = 0;
            // Free space in N2
            int f2 = 0;
            // Total size of items in N3
            int s3 = 0;

            // Initialize n12 and f2
            for (; (n12 < n) && (size(n12) > c / 2); n12++)
                f2 += c - size(n12);

            // Initialize n3 and s3
            for (n3 = n12; n3 < n; n3++)
                s3 += size(n3);

            // Compute lower bounds
            for (int k = 0; k <= c / 2; k++) {
                // Make N1 larger by adding elements and N2 smaller
                for (; (n1 < n) && (size(n1) > c - k); n1++)
                    f2 -= c - size(n1);
                assert(n1 <= n12);
                // Make N3 smaller by removing elements
                for (; (size(n3 - 1) < k) && (n3 > n12); n3--)
                    s3 -= size(n3 - 1);
                // Overspill
                int o = (s3 > f2) ? ((s3 - f2 + c - 1) / c) : 0;
                l = std::max(l, n12 + o);
            }
            return l;
        }
        /// Compute upper bound
        int
        cupper() const {
            // Use a naive greedy algorithm
            const int c = capacity(), n = items();

            int* f = new int[n];
            for (int i = 0; i < n; i++)
                f[i] = c;

            int u = 0;
            for (int i = 0; i < n; i++) {
                const int item_size = size(i);
                int j = 0;
                // Skip bins with insufficient free space
                while ((j < n) && (f[j] < item_size))
                    j++;
                // Every instance item fits in an empty bin.
                assert(j < n);
                if (j > u) {
                    // A new bin is needed
                    u = j;
                    f[u] -= item_size;
                } else {
                    // The slack of the best-fit bin
                    int b = j++;
                    int s = f[b] - item_size;
                    while (j <= u) {
                        if ((f[j] >= item_size) && (f[j] - item_size < s)) {
                            b = j;
                            s = f[b] - item_size;
                        }
                        j++;
                    }
                    f[b] -= item_size;
                }
            }
            delete[] f;
            return u + 1;
        }

    public:
        /// Initialize
        Spec(const char* s) : data(find(s)), l(0), u(0) {
            if (valid()) {
                l = clower();
                u = cupper();
            }
        }
        /// Return sum of all item sizes
        int
        total() const {
            int t = 0;
            for (int i = 0; i < items(); i++)
                t += size(i);
            return t;
        }
        /// Return lower bound
        int
        lower() const {
            return l;
        }
        /// Return upper bound
        int
        upper() const {
            return u;
        }
    };

} // namespace

/** \brief Custom brancher implementing CDBF
 *
 * This class implements complete decreasing best fit branching (CDBF)
 * from: Ian Gent and Toby Walsh. From approximate to optimal solutions:
 * Constructing pruning and propagation rules. IJCAI 1997.
 *
 * Additional domination rules are taken from: Paul Shaw. A Constraint
 * for Bin Packing. CP 2004
 *
 * \relates BinPacking
 */
class CDBF : public Brancher {
protected:
    /// Views for the loads
    ViewArray<Int::IntView> load;
    /// Views for the bins
    ViewArray<Int::IntView> bin;
    /// Array of sizes (shared)
    IntSharedArray size;
    /// Next view to branch on
    mutable int item;
    /// %Choice
    class Choice : public Gecode::Choice {
    public:
        /// Item
        int item;
        /// Bins with same slack
        int* same;
        /// Number of bins with same slack
        int n_same;
        /** Initialize choice for brancher \a b, alternatives \a a,
         *  item \a i and same bins \a s.
         */
        Choice(const Brancher& b, unsigned int a, int i, const int* s, int n_s)
            : Gecode::Choice(b, a), item(i), same(heap.alloc<int>(n_s)), n_same(n_s) {
            for (int k = n_same; k--;)
                same[k] = s[k];
        }
        /// Archive into \a e
        void
        archive(Archive& e) const override {
            Gecode::Choice::archive(e);
            e << alternatives() << item << n_same;
            for (int i = n_same; i--;)
                e << same[i];
        }
        /// Destructor
        ~Choice() override {
            heap.free<int>(same, n_same);
        }
    };

public:
    /// Construct brancher
    CDBF(Home home, ViewArray<Int::IntView>& l, ViewArray<Int::IntView>& b, IntSharedArray& s)
        : Brancher(home), load(l), bin(b), size(s), item(0) {
        home.notice(*this, AP_DISPOSE);
    }
    /// Brancher post function
    static void
    post(Home home, ViewArray<Int::IntView>& l, ViewArray<Int::IntView>& b, IntSharedArray& s) {
        (void)new (home) CDBF(home, l, b, s);
    }
    /// Copy constructor
    CDBF(Space& home, CDBF& cdbf) : Brancher(home, cdbf), size(cdbf.size), item(cdbf.item) {
        load.update(home, cdbf.load);
        bin.update(home, cdbf.bin);
    }
    /// Copy brancher
    Actor*
    copy(Space& home) override {
        return new (home) CDBF(home, *this);
    }
    /// Delete brancher and return its size
    size_t
    dispose(Space& home) override {
        home.ignore(*this, AP_DISPOSE);
        size.~IntSharedArray();
        (void)Brancher::dispose(home);
        return sizeof(*this);
    }
    /// Check status of brancher, return true if alternatives left
    bool
    status(const Space&) const override {
        for (int i = item; i < bin.size(); i++)
            if (!bin[i].assigned()) {
                item = i;
                return true;
            }
        return false;
    }
    /// Return choice
    Gecode::Choice*
    choice(Space&) override {
        assert(!bin[item].assigned());

        int n = bin.size(), m = load.size();

        Region region;

        // Free space in bins
        int* free = region.alloc<int>(m);

        for (int j = m; j--;)
            free[j] = load[j].max();
        for (int i = n; i--;)
            if (bin[i].assigned())
                free[bin[i].val()] -= size[i];

        // Equivalent bins with same free space
        int* same = region.alloc<int>(m + 1);
        unsigned int n_same = 0;
        unsigned int n_possible = 0;

        // Initialize such that failure is guaranteed (pack into bin -1)
        same[n_same++] = -1;

        // Find a best-fit bin for item
        int slack = INT_MAX;
        for (Int::ViewValues<Int::IntView> j(bin[item]); j(); ++j)
            if (size[item] <= free[j.val()]) {
                // Item still can fit into the bin
                n_possible++;
                if (free[j.val()] - size[item] < slack) {
                    // A new, better fit
                    slack = free[j.val()] - size[item];
                    same[0] = j.val();
                    n_same = 1;
                } else if (free[j.val()] - size[item] == slack) {
                    // An equivalent bin, remember it
                    same[n_same++] = j.val();
                }
            }
        /*
         * Domination rules:
         *  - if the item fits the bin exactly, just assign
         *  - if all possible bins are equivalent, just assign
         *
         * Also catches failure: if no possible bin was found, commit
         * the item into bin -1.
         */
        if ((slack == 0) || (n_same == n_possible) || (slack == INT_MAX))
            return new Choice(*this, 1, item, same, 1);
        return new Choice(*this, 2, item, same, n_same);
    }
    /// Return choice
    const Gecode::Choice*
    choice(const Space&, Archive& e) override {
        int alt, item, n_same;
        e >> alt >> item >> n_same;
        Region re;
        int* same = re.alloc<int>(n_same);
        for (int i = n_same; i--;)
            e >> same[i];
        return new Choice(*this, alt, item, same, n_same);
    }
    /// Perform commit for choice \a _c and alternative \a a
    ExecStatus
    commit(Space& home, const Gecode::Choice& _c, unsigned int a) override {
        const Choice& c = down_cast<const Choice&>(_c);
        // This catches also the case that the choice has a single aternative only
        if (a == 0) {
            GECODE_ME_CHECK(bin[c.item].eq(home, c.same[0]));
        } else {
            Iter::Values::Array same(c.same, c.n_same);

            GECODE_ME_CHECK(bin[c.item].minus_v(home, same));

            for (int i = c.item + 1; (i < bin.size()) && (size[i] == size[c.item]); i++) {
                same.reset();
                GECODE_ME_CHECK(bin[i].minus_v(home, same));
            }
        }
        return ES_OK;
    }
    /// Print explanation
    void
    print(const Space&, const Gecode::Choice& _c, unsigned int a, std::ostream& o) const override {
        const Choice& c = down_cast<const Choice&>(_c);
        if (a == 0) {
            o << "bin[" << c.item << "] = " << c.same[0];
        } else {
            o << "bin[" << c.item;
            for (int i = c.item + 1; (i < bin.size()) && (size[i] == size[c.item]); i++)
                o << "," << i;
            o << "] != ";
            for (int i = 0; i < c.n_same - 1; i++)
                o << c.same[i] << ",";
            o << c.same[c.n_same - 1];
        }
    }
};

/// Post branching (assumes that \a s is sorted)
static void
cdbf(Home home, const IntVarArgs& l, const IntVarArgs& b, const IntArgs& s) {
    if (b.size() != s.size())
        throw Int::ArgumentSizeMismatch("cdbf");
    ViewArray<Int::IntView> load(home, l);
    ViewArray<Int::IntView> bin(home, b);
    IntSharedArray size(s);
    CDBF::post(home, load, bin, size);
}

/**
 * \brief %Example: Bin packing
 *
 * \ingroup Example
 *
 */
class BinPacking : public IntMinimizeScript {
protected:
    /// Specification
    const Spec spec;
    /// Load for each bin
    IntVarArray load;
    /// Bin for each item
    IntVarArray bin;
    /// Number of bins
    IntVar bins;

public:
    /// Model variants
    enum {
        MODEL_NAIVE,  ///< Use naive model
        MODEL_PACKING ///< Use bin packing constraint
    };
    /// Branching to use for model
    enum {
        BRANCH_NAIVE, ///< Use naive branching
        BRANCH_CDBF,  ///< Use CDBF
    };
    /// Actual model
    BinPacking(const InstanceOptions& opt)
        : IntMinimizeScript(opt), spec(opt.instance()), load(*this, spec.upper(), 0, spec.capacity()),
          bin(*this, spec.items(), 0, spec.upper() - 1), bins(*this, spec.lower(), spec.upper()) {
        // Number of items
        int n = bin.size();
        // Number of bins
        int m = load.size();

        // Size of all items
        int s = 0;
        for (int i = 0; i < n; i++)
            s += spec.size(i);

        // Array of sizes
        IntArgs sizes(n);
        for (int i = 0; i < n; i++)
            sizes[i] = spec.size(i);

        switch (opt.model()) {
        case MODEL_NAIVE: {
            // All loads must add up to all item sizes
            linear(*this, load, IRT_EQ, s);

            // Load must be equal to packed items
            BoolVarArgs _x(*this, n * m, 0, 1);
            Matrix<BoolVarArgs> x(_x, n, m);

            for (int i = 0; i < n; i++)
                channel(*this, x.col(i), bin[i]);

            for (int j = 0; j < m; j++)
                linear(*this, sizes, x.row(j), IRT_EQ, load[j]);
        } break;
        case MODEL_PACKING:
            bin_packing(*this, load, bin, sizes);
            break;
        }

        // Break symmetries, only if not using CBDF
        if (opt.branching() != BRANCH_CDBF)
            for (int i = 1; i < n; i++)
                if (spec.size(i - 1) == spec.size(i))
                    rel(*this, bin[i - 1] <= bin[i]);

        // Pack items that require a bin for sure! (wlog)
        {
            int i = 0;
            // These items all need a bin due to their own size
            for (; (i < n) && (i < m) && (spec.size(i) * 2 > spec.capacity()); i++)
                rel(*this, bin[i] == i);
            // Check if the next item cannot fit to position i-1
            if ((i < n) && (i < m) && (i > 0) && (spec.size(i - 1) + spec.size(i) > spec.capacity()))
                rel(*this, bin[i] == i);
        }

        // All excess bins must be empty
        for (int j = spec.lower() + 1; j <= spec.upper(); j++)
            rel(*this, (bins < j) == (load[j - 1] == 0));

        branch(*this, bins, INT_VAL_MIN());
        switch (opt.branching()) {
        case BRANCH_NAIVE:
            branch(*this, bin, INT_VAR_NONE(), INT_VAL_MIN());
            break;
        case BRANCH_CDBF:
            cdbf(*this, load, bin, sizes);
            break;
        }
    }
    /// Return cost
    IntVar
    cost() const override {
        return bins;
    }
    /// Constructor for cloning \a s
    BinPacking(BinPacking& s) : IntMinimizeScript(s), spec(s.spec) {
        load.update(*this, s.load);
        bin.update(*this, s.bin);
        bins.update(*this, s.bins);
    }
    /// Copy during cloning
    Space*
    copy() override {
        return new BinPacking(*this);
    }
    /// Print solution
    void
    print(std::ostream& os) const override {
        int n = bin.size();
        int m = load.size();
        os << "Bins used: " << bins << " (from " << m << " bins)." << '\n';
        for (int j = 0; j < m; j++) {
            bool fst = true;
            os << "\t[" << j << "]={";
            for (int i = 0; i < n; i++)
                if (bin[i].assigned() && (bin[i].val() == j)) {
                    if (fst) {
                        fst = false;
                    } else {
                        os << ",";
                    }
                    os << i;
                }
            os << "} #" << load[j] << '\n';
        }
        if (!bin.assigned()) {
            os << '\n' << "Unpacked items:" << '\n';
            for (int i = 0; i < n; i++)
                if (!bin[i].assigned())
                    os << "\t[" << i << "] = " << bin[i] << '\n';
        }
    }
};

/** \brief Main-function
 *  \relates BinPacking
 */
int
main(int argc, char* argv[]) {
    InstanceOptions opt("BinPacking");
    opt.model(BinPacking::MODEL_PACKING);
    opt.model(BinPacking::MODEL_NAIVE, "naive", "use naive model (decomposition)");
    opt.model(BinPacking::MODEL_PACKING, "packing", "use bin packing constraint");
    opt.branching(BinPacking::BRANCH_CDBF);
    opt.branching(BinPacking::BRANCH_NAIVE, "naive");
    opt.branching(BinPacking::BRANCH_CDBF, "cdbf");
    opt.instance(name[0]);
    opt.solutions(0);
    opt.parse(argc, argv);
    if (!Spec(opt.instance()).valid()) {
        std::cerr << "Error: unknown instance" << '\n';
        return 1;
    }
    IntMinimizeScript::run<BinPacking, BAB, InstanceOptions>(opt);
    return 0;
}

#include "examples/bin-packing-instances.hpp"

// STATISTICS: example-any
