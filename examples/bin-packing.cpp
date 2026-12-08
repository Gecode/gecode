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

#include <gecode/model/driver.hh>

#include <algorithm>
#include <cassert>
#include <climits>
#include <cstring>
#include <vector>

using namespace Gecode;

namespace {
    extern const int* bpp[];
    extern const char* name[];

    class Spec {
    protected:
        const int* data;
        int l, u;

        static const int*
        find(const char* s) {
            for (int i = 0; name[i] != nullptr; i++)
                if (!strcmp(s, name[i]))
                    return bpp[i];
            return nullptr;
        }
        /// The lower bound is due to: S. Martello, P. Toth. Lower bounds and
        /// reduction procedures for the bin packing problem. Discrete and applied
        /// mathematics, 28(1):59-70, 1990.
        int
        clower() const {
            const int c = capacity(), n = items();
            int l0 = 0, n1 = 0, n12 = 0, n3 = 0, f2 = 0, s3 = 0;
            for (; (n12 < n) && (size(n12) > c / 2); n12++)
                f2 += c - size(n12);
            for (n3 = n12; n3 < n; n3++)
                s3 += size(n3);
            for (int k = 0; k <= c / 2; k++) {
                for (; (n1 < n) && (size(n1) > c - k); n1++)
                    f2 -= c - size(n1);
                assert(n1 <= n12);
                for (; (n3 > n12) && (size(n3 - 1) < k); n3--)
                    s3 -= size(n3 - 1);
                const int o = (s3 > f2) ? ((s3 - f2 + c - 1) / c) : 0;
                l0 = std::max(l0, n12 + o);
            }
            return l0;
        }
        int
        cupper() const {
            const int c = capacity(), n = items();
            std::vector<int> f(static_cast<std::size_t>(n), c);
            int u0 = 0;
            for (int i = 0; i < n; i++) {
                int j = 0;
                while (f[j] < size(i))
                    j++;
                if (j > u0) {
                    u0 = j;
                    f[u0] -= size(i);
                } else {
                    int b = j++, s = f[b] - size(i);
                    while (j <= u0) {
                        if ((f[j] >= size(i)) && (f[j] - size(i) < s)) {
                            b = j;
                            s = f[b] - size(i);
                        }
                        j++;
                    }
                    f[b] -= size(i);
                }
            }
            return u0 + 1;
        }

    public:
        explicit Spec(const char* s) : data(find(s)), l(0), u(0) {
            if (valid()) {
                l = clower();
                u = cupper();
            }
        }
        bool
        valid() const {
            return data != nullptr;
        }
        int
        capacity() const {
            return data[0];
        }
        int
        items() const {
            return data[1];
        }
        int
        size(int i) const {
            return data[i + 2];
        }
        int
        total() const {
            int t = 0;
            for (int i = 0; i < items(); i++)
                t += size(i);
            return t;
        }
        int
        lower() const {
            return l;
        }
        int
        upper() const {
            return u;
        }
    };
} // namespace

/**
 * \brief Custom brancher implementing CDBF
 *
 * This class implements complete decreasing best fit branching (CDBF)
 * from: Ian Gent and Toby Walsh. From approximate to optimal solutions:
 * Constructing pruning and propagation rules. IJCAI 1997.
 *
 * Additional domination rules are taken from: Paul Shaw. A Constraint
 * for Bin Packing. CP 2004
 */
class CDBF : public Brancher {
protected:
    ViewArray<Int::IntView> load;
    ViewArray<Int::IntView> bin;
    IntSharedArray size;
    mutable int item;

    class Choice : public Gecode::Choice {
    public:
        int item;
        int* same;
        int n_same;
        Choice(const Brancher& b, unsigned int a, int i, const int* s, int n_s)
            : Gecode::Choice(b, a), item(i), same(heap.alloc<int>(n_s)), n_same(n_s) {
            for (int k = n_same; k--;)
                same[k] = s[k];
        }
        void
        archive(Archive& e) const override {
            Gecode::Choice::archive(e);
            e << alternatives() << item << n_same;
            for (int i = n_same; i--;)
                e << same[i];
        }
        ~Choice() override {
            heap.free<int>(same, n_same);
        }
    };

public:
    CDBF(Home home, ViewArray<Int::IntView>& l, ViewArray<Int::IntView>& b, IntSharedArray& s)
        : Brancher(home), load(l), bin(b), size(s), item(0) {
        home.notice(*this, AP_DISPOSE);
    }
    static void
    post(Home home, ViewArray<Int::IntView>& l, ViewArray<Int::IntView>& b, IntSharedArray& s) {
        (void)new (home) CDBF(home, l, b, s);
    }
    CDBF(Space& home, CDBF& cdbf) : Brancher(home, cdbf), size(cdbf.size), item(cdbf.item) {
        load.update(home, cdbf.load);
        bin.update(home, cdbf.bin);
    }
    Actor*
    copy(Space& home) override {
        return new (home) CDBF(home, *this);
    }
    size_t
    dispose(Space& home) override {
        home.ignore(*this, AP_DISPOSE);
        size.~IntSharedArray();
        (void)Brancher::dispose(home);
        return sizeof(*this);
    }
    bool
    status(const Space&) const override {
        for (int i = item; i < bin.size(); i++)
            if (!bin[i].assigned()) {
                item = i;
                return true;
            }
        return false;
    }
    Gecode::Choice*
    choice(Space&) override {
        assert(!bin[item].assigned());
        const int n = bin.size(), m = load.size();
        Region region;
        int* free = region.alloc<int>(m);
        for (int j = m; j--;)
            free[j] = load[j].max();
        for (int i = n; i--;)
            if (bin[i].assigned())
                free[bin[i].val()] -= size[i];
        int* same = region.alloc<int>(m + 1);
        unsigned int n_same = 0, n_possible = 0;
        same[n_same++] = -1;
        int slack = INT_MAX;
        for (Int::ViewValues<Int::IntView> j(bin[item]); j(); ++j)
            if (size[item] <= free[j.val()]) {
                n_possible++;
                if (free[j.val()] - size[item] < slack) {
                    slack = free[j.val()] - size[item];
                    same[0] = j.val();
                    n_same = 1;
                } else if (free[j.val()] - size[item] == slack) {
                    same[n_same++] = j.val();
                }
            }
        // Domination rules:
        //  - if the item fits the bin exactly, just assign
        //  - if all possible bins are equivalent, just assign
        // Also catches failure: if no possible bin was found, commit the item
        // into bin -1.
        if ((slack == 0) || (n_same == n_possible) || (slack == INT_MAX))
            return new Choice(*this, 1, item, same, 1);
        return new Choice(*this, 2, item, same, static_cast<int>(n_same));
    }
    const Gecode::Choice*
    choice(const Space&, Archive& e) override {
        int alt, item0, n_same;
        e >> alt >> item0 >> n_same;
        Region region;
        int* same = region.alloc<int>(n_same);
        for (int i = n_same; i--;)
            e >> same[i];
        return new Choice(*this, alt, item0, same, n_same);
    }
    ExecStatus
    commit(Space& home, const Gecode::Choice& choice0, unsigned int a) override {
        const Choice& c = down_cast<const Choice&>(choice0);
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
    void
    print(const Space&, const Gecode::Choice& choice0, unsigned int a, std::ostream& o) const override {
        const Choice& c = down_cast<const Choice&>(choice0);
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

namespace {
    enum { MODEL_NAIVE, MODEL_PACKING };
    enum { BRANCH_NAIVE, BRANCH_CDBF };

    /**
     * \file
     * \brief %Example: Bin packing
     *
     * \ingroup Example
     */
    Model
    bin_packing_model(const InstanceOptions& opt) {
        const Spec spec(opt.instance());
        Model model;
        auto load = model.int_vars(spec.upper(), 0, spec.capacity());
        auto bin = model.int_vars(spec.items(), 0, spec.upper() - 1);
        auto bins = model.int_var(spec.lower(), spec.upper());
        const int n = spec.items(), m = spec.upper();
        IntArgs sizes(n);
        for (int i = 0; i < n; i++)
            sizes[i] = spec.size(i);

        if (opt.model() == MODEL_NAIVE) {
            IntArgs unit_loads(m);
            for (int j = 0; j < m; j++)
                unit_loads[j] = 1;
            linear(model, unit_loads, load, IRT_EQ, spec.total());
            auto x = model.bool_auxs(n * m);
            for (int i = 0; i < n; i++) {
                Model::BoolExprArgs column;
                for (int j = 0; j < m; j++)
                    column << x[j * n + i];
                channel(model, column, bin[i]);
            }
            for (int j = 0; j < m; j++) {
                Model::BoolExprArgs row;
                for (int i = 0; i < n; i++)
                    row << x[j * n + i];
                linear(model, sizes, row, IRT_EQ, load[j]);
            }
        } else {
            bin_packing(model, load, bin, sizes);
        }

        // Break symmetries, only if not using CDBF
        if (opt.branching() != BRANCH_CDBF)
            for (int i = 1; i < n; i++)
                if (spec.size(i - 1) == spec.size(i))
                    rel(model, bin[i - 1] <= bin[i]);
        // Pack items that require a bin for sure (wlog)
        int i = 0;
        for (; (i < n) && (i < m) && (spec.size(i) * 2 > spec.capacity()); i++)
            rel(model, bin[i] == i);
        if ((i < n) && (i < m) && (i > 0) && (spec.size(i - 1) + spec.size(i) > spec.capacity()))
            rel(model, bin[i] == i);

        // All excess bins must be empty
        for (int j = spec.lower() + 1; j <= spec.upper(); j++) {
            auto used = model.bool_aux();
            auto empty = model.bool_aux();
            rel(model, bins < j, eqv(used));
            rel(model, load[j - 1] == 0, eqv(empty));
            rel(model, used, BOT_EQV, empty, 1);
        }

        branch(model, bins, INT_VAL_MIN());
        if (opt.branching() == BRANCH_NAIVE) {
            branch(model, bin, INT_VAR_NONE(), INT_VAL_MIN());
        } else {
            branch(model, "bin-packing CDBF", {Model::IntExprArgs(load) << bin},
                   [load, bin, sizes](ModelBrancherContext& context) {
                       ViewArray<Int::IntView> load_views(context.home(), context.var(load));
                       ViewArray<Int::IntView> bin_views(context.home(), context.var(bin));
                       IntSharedArray shared_sizes(sizes);
                       CDBF::post(context.home(), load_views, bin_views, shared_sizes);
                   });
        }

        minimize(model, bins);
        output_callback(model, "bin-packing", {Model::IntExprArgs(bin) << load << bins},
                        [n, m, bin, load, bins](ModelOutputContext& context) {
                            std::ostream& os = context.stream();
                            os << "Bins used: " << context.var(bins) << " (from " << m << " bins)." << '\n';
                            for (int j = 0; j < m; j++) {
                                bool first = true;
                                os << "\t[" << j << "]={";
                                for (int i0 = 0; i0 < n; i0++) {
                                    const IntVar item = context.var(bin[i0]);
                                    if (item.assigned() && item.val() == j) {
                                        if (!first)
                                            os << ",";
                                        first = false;
                                        os << i0;
                                    }
                                }
                                os << "} #" << context.var(load[j]) << '\n';
                            }
                            bool header = false;
                            for (int i0 = 0; i0 < n; i0++) {
                                const IntVar item = context.var(bin[i0]);
                                if (item.assigned())
                                    continue;
                                if (!header)
                                    os << '\n' << "Unpacked items:" << '\n';
                                header = true;
                                os << "\t[" << i0 << "] = " << item << '\n';
                            }
                        });
        return model;
    }
} // namespace

int
main(int argc, char* argv[]) {
    ModelDriverOptions<InstanceOptions> opt("BinPacking");
    opt.model(MODEL_PACKING);
    opt.model(MODEL_NAIVE, "naive", "use naive model (decomposition)");
    opt.model(MODEL_PACKING, "packing", "use bin packing constraint");
    opt.branching(BRANCH_CDBF);
    opt.branching(BRANCH_NAIVE, "naive");
    opt.branching(BRANCH_CDBF, "cdbf");
    opt.instance(name[0]);
    opt.solutions(0);
    opt.parse(argc, argv);
    if (!Spec(opt.instance()).valid()) {
        std::cerr << "Error: unknown instance" << '\n';
        return 1;
    }
    Model model = bin_packing_model(opt);
    run_model(opt, std::move(model));
    return 0;
}
#include "bin-packing-instances.hpp"

// STATISTICS: example-any
