/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2003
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

#include <climits>

namespace Gecode::Int::Distinct {

    /**
     * \brief Matching of views to values for domains as bitsets
     *
     * Views and values are numbers less than InlineBits::bits.
     */
    class BitMatching {
    public:
        /// Domain of each view
        InlineBits dom[InlineBits::bits];
        /// Value matched to each view
        unsigned int val[InlineBits::bits];
        /// View matched to each value in \a matched
        unsigned int view[InlineBits::bits];
        /// Values matched to a view
        InlineBits matched = InlineBits{};
        /// Match view \a i, possibly by rematching views to values in \a open
        bool match(unsigned int i, InlineBits& open);
    };

    inline bool
    BitMatching::match(unsigned int i, InlineBits& open) {
        unsigned int v;
        const InlineBits free = dom[i] & ~matched;
        if (!free.empty()) {
            v = free.first();
            matched.set(v);
        } else {
            do {
                const InlineBits d = dom[i] & open;
                if (d.empty())
                    return false;
                v = d.first();
                open.clear(v);
            } while (!match(view[v], open));
        }
        val[i] = v;
        view[v] = i;
        return true;
    }

    /*
     * The propagation controller
     *
     */

    template <class View>
    ExecStatus
    DomCtrl<View>::propagate_bits(Space& home, ViewArray<View>& x, int min, bool& assigned) {
        const unsigned int n = static_cast<unsigned int>(x.size());
        if (n > InlineBits::bits)
            return ES_FAILED;
        BitMatching m;
        InlineBits all = InlineBits{};
        for (unsigned int i = 0U; i < n; i++) {
            m.dom[i] = domain_bits(x[static_cast<int>(i)], min);
            all = all | m.dom[i];
        }
        for (unsigned int i = 0U; i < n; i++) {
            InlineBits open = m.matched;
            if (!m.match(i, open))
                return ES_FAILED;
        }

        // Values with an alternating path to an unmatched value can be used by any view
        InlineBits any = all & ~m.matched;
        for (bool more = true; more;) {
            more = false;
            for (unsigned int i = 0U; i < n; i++)
                if (!any.test(m.val[i]) && !(m.dom[i] & any).empty()) {
                    any.set(m.val[i]);
                    more = true;
                }
        }
        const InlineBits rest = all & ~any;
        if (rest.empty())
            return ES_OK;

        // Compute the values with an alternating path from each view matched to one of the rest
        InlineBits path[InlineBits::bits];
        // An assigned view does not extend the path of any other view
        unsigned int todo[InlineBits::bits];
        unsigned int n_todo = 0U;
        for (unsigned int i = 0U; i < n; i++)
            if (rest.test(m.val[i])) {
                path[i] = m.dom[i];
                if (!x[static_cast<int>(i)].assigned())
                    todo[n_todo++] = i;
            }
        for (unsigned int k = 0U; k < n_todo; k++)
            for (unsigned int j = 0U; j < n_todo; j++)
                if (path[todo[j]].test(m.val[todo[k]]))
                    path[todo[j]] = path[todo[j]] | path[todo[k]];

        // Views matched to one of the rest keep the values that are on a cycle with their value
        for (unsigned int i = 0U; i < n; i++) {
            InlineBits prune = m.dom[i] & rest;
            if (rest.test(m.val[i]))
                for (InlineBits d = prune; !d.empty();) {
                    const unsigned int v = d.first();
                    d.clear(v);
                    if (path[m.view[v]].test(m.val[i]))
                        prune.clear(v);
                }
            View& xi = x[static_cast<int>(i)];
            if (!prune.empty()) {
                IntVarImpFwd r(prune, min);
                GECODE_ME_CHECK(xi.minus_r(home, r, false));
            }
            if (xi.assigned())
                assigned = true;
        }
        return ES_OK;
    }

    template <class View>
    ExecStatus
    DomCtrl<View>::propagate(Space& home, ViewArray<View>& x, bool& assigned) {
        assigned = false;
        if (g) {
            g.purge();
            if (!g.sync())
                return ES_FAILED;
        } else {
            int min = x[0].min();
            int max = x[0].max();
            for (int i = 1; i < x.size(); i++) {
                min = std::min(min, x[i].min());
                max = std::max(max, x[i].max());
            }
            if (static_cast<long long int>(max) - min < InlineBits::bits)
                return propagate_bits(home, x, min, assigned);
            GECODE_ES_CHECK(g.init(home, x));
        }
        if (!g.mark())
            return ES_OK;
        return g.prune(home, assigned);
    }

} // namespace Gecode::Int::Distinct

// STATISTICS: int-prop
