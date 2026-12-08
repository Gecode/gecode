/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Contributing authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2007
 *     Mikael Lagerkivst, 2007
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

#include <vector>

using namespace Gecode;

#include "kakuro-instances.hpp"

namespace {

    /** \brief Class for solutions of a distinct-linear constraint problem. */
    class DistinctLinear : public Space {
    protected:
        /// The variables
        IntVarArray x;

    public:
        /// The actual problem
        DistinctLinear(int n, int s) : x(*this, n, 1, 9) {
            distinct(*this, x);
            linear(*this, x, IRT_EQ, s);
            branch(*this, x, INT_VAR_NONE(), INT_VAL_SPLIT_MIN());
        }
        /// Constructor for cloning \a s
        DistinctLinear(DistinctLinear& s) : Space(s) {
            x.update(*this, s.x);
        }
        /// Perform copying during cloning
        Space*
        copy() override {
            return new DistinctLinear(*this);
        }
        /// Return a solution
        IntArgs
        solution() const {
            IntArgs s(x.size());
            for (int i = 0; i < x.size(); i++)
                s[i] = x[i].val();
            return s;
        }
    };

    /** \brief Generate tuple set for \a n distinct variables with sum \a c */
    TupleSet
    generate(int n, int c) {
        // Setup search engine that enumerates all solutions
        DistinctLinear* e = new DistinctLinear(n, c);
        DFS<DistinctLinear> d(e);
        delete e;
        TupleSet ts(n);
        while (DistinctLinear* s = d.next()) {
            ts.add(s->solution());
            delete s;
        }
        ts.finalize(EPK_AUTO);
        return ts;
    }

    /** \brief Class to remember already computed specifications */
    class Cache {
    private:
        /// Cache entry
        class Entry {
        public:
            int n;       ///< Number of variables
            int c;       ///< Sum of variables
            TupleSet ts; ///< The previously computed tuple set
            Entry* next; ///< The next cache entry
        };
        Entry* cache; ///< Where all entries start
    public:
        /// Initialize cache as empty
        Cache() : cache(nullptr) {}
        /// Return possibly cached Data for \a n distinct variables with sum \a c
        TupleSet
        get(int n, int c) {
            for (Entry* e = cache; e != nullptr; e = e->next)
                if ((e->n == n) && (e->c == c))
                    return e->ts;
            {
                Entry* e = new Entry;
                e->n = n;
                e->c = c;
                e->ts = generate(n, c);
                e->next = cache;
                cache = e;
            }
            return cache->ts;
        }
        /// Delete cache entries
        ~Cache() {
            Entry* e = cache;
            while (e != nullptr) {
                Entry* d = e;
                e = e->next;
                delete d;
            }
        }
    };

} // namespace

/**
 * \file
 * \brief %Example: %Kakuro
 *
 * Another puzzle in the style of Sudoku.
 *
 * Note that "Modeling and Programming with Gecode" uses this example
 * as a case study.
 *
 * \ingroup Example
 */
enum {
    MODEL_DECOMPOSE, ///< Decompose constraints
    MODEL_COMBINE,   ///< Combine distinct and linear constraint
};

/** \brief Main-function
 *  \relates Kakuro
 */
static Model
kakuro_model(const ModelSizeOptions& opt) {

    const int w = examples[opt.size()][0];
    const int h = examples[opt.size()][1];
    Model model;
    IntRef black = model.int_var(0, 0);
    std::vector<IntRef> f(static_cast<std::size_t>(w * h), black);
    std::vector<bool> initialized(static_cast<std::size_t>(w * h), false);

    // Only if a field is actually used in a constraint, create a fresh variable
    // for it
    auto init = [&model, &f, &initialized](int i) {
        if (!initialized[i]) {
            f[i] = model.int_var(1, 9);
            initialized[i] = true;
        }
        return f[i];
    };

    Cache cache;
    auto distinct_linear = [&model, &cache, &opt](const std::vector<IntRef>& x, int c) {
        int n = static_cast<int>(x.size());
        std::vector<Model::IntExpr> expressions;
        expressions.reserve(x.size());
        for (IntRef variable : x)
            expressions.emplace_back(variable);
        if (opt.model() == MODEL_DECOMPOSE) {
            if (n < 8)
                linear(model, IntArgs::create(n, 1, 0), x, IRT_EQ, c, opt.ipl());
            else if (n == 8)
                rel(model, x, IRT_NQ, 9 * (9 + 1) / 2 - c);
            distinct(model, expressions, opt.ipl());
        } else {
            switch (n) {
            case 0:
                return;
            case 1:
                rel(model, x[0], IRT_EQ, c);
                return;
            case 8:
                // Prune the single missing digit
                rel(model, x, IRT_NQ, 9 * (9 + 1) / 2 - c);
                break;
            case 9:
                break;
            default:
                // These sums have a unique decomposition
                if (c == n * (n + 1) / 2) {
                    // 1 + ... + n
                    rel(model, x, IRT_LQ, n);
                } else if (c == n * (n + 1) / 2 + 1) {
                    // 1 + ... + n-1 + n+1
                    rel(model, x, IRT_LQ, n + 1);
                    rel(model, x, IRT_NQ, n);
                } else if (c == 9 * (9 + 1) / 2 - (9 - n) * (9 - n + 1) / 2) {
                    // (9-n+1) + (9-n+2) + ... + 9
                    rel(model, x, IRT_GQ, 9 - n + 1);
                } else if (c == 9 * (9 + 1) / 2 - (9 - n) * (9 - n + 1) / 2 + 1) {
                    // (9-n) + (9-n+2) + ... + 9
                    rel(model, x, IRT_GQ, 9 - n);
                    rel(model, x, IRT_NQ, 9 - n + 1);
                } else {
                    extensional(model, x, cache.get(n, c));
                    return;
                }
            }
            distinct(model, expressions, opt.ipl());
        }
    };

    const int* k = &examples[opt.size()][2];
    while (*k >= 0) {
        int x = *k++;
        int y = *k++;
        int n = *k++;
        int s = *k++;
        std::vector<IntRef> col(static_cast<std::size_t>(n), black);
        for (int i = n; i--;)
            col[i] = init((y + i + 1) * w + x);
        distinct_linear(col, s);
    }
    k++;
    while (*k >= 0) {
        int x = *k++;
        int y = *k++;
        int n = *k++;
        int s = *k++;
        std::vector<IntRef> row(static_cast<std::size_t>(n), black);
        for (int i = n; i--;)
            row[i] = init(y * w + x + i + 1);
        distinct_linear(row, s);
    }
    branch(model, f, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_SPLIT_MIN());
    output_callback(model, "kakuro", {f}, [f, w, h](ModelOutputContext& context) {
        for (int y = 0; y < h; y++) {
            context.stream() << '\t';
            for (int x = 0; x < w; x++) {
                const IntVar field = context.var(f[y * w + x]);
                if (field.min() == 0)
                    context.stream() << ". ";
                else
                    context.stream() << field << ' ';
            }
            context.stream() << '\n';
        }
    });
    return model;
}

int
main(int argc, char* argv[]) {
    ModelSizeOptions opt("Kakuro");
    opt.model(MODEL_COMBINE);
    opt.model(MODEL_DECOMPOSE, "decompose", "decompose distinct and linear constraints");
    opt.model(MODEL_COMBINE, "combine", "combine distinct and linear constraints");
    opt.ipl(IPL_DOM);
    opt.parse(argc, argv);
    if (opt.size() >= n_examples) {
        std::cerr << "Error: size must be between 0 and " << n_examples - 1 << '\n';
        return 1;
    }
    Model model = kakuro_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
