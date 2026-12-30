/*
 *  Main authors:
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

namespace Gecode::Int {

    template <class View>
    inline InlineBits
    domain_bits(const View& x, long long int base) {
        InlineBits b = InlineBits{};
        for (ViewRanges<View> i(x); i() && (i.min() < base + InlineBits::bits); ++i)
            b = b | InlineBits::clipped(i.min() - base, i.max() - base);
        return b;
    }
    forceinline InlineBits
    domain_bits(const IntView& x, long long int base) {
        return x.varimp()->domain_bits(base);
    }
    forceinline InlineBits
    domain_bits(const OffsetView& x, long long int base) {
        return domain_bits(x.base(), base - x.offset());
    }

    template <class VX, class VY>
    inline bool
    overlap(const VX& x, const VY& y) {
        // Common values are between min and max
        const long long int min = std::max<long long int>(x.min(), y.min());
        const long long int max = std::min<long long int>(x.max(), y.max());
        if (max - min < InlineBits::bits)
            return !(domain_bits(x, min) & domain_bits(y, min)).empty();
        ViewRanges<VX> rx(x);
        ViewRanges<VY> ry(y);
        return !Iter::Ranges::disjoint(rx, ry);
    }

    template <class View, class Views>
    inline ModEvent
    inter_union(Space& home, View y, int n, Views x) {
        if (y.width() <= InlineBits::bits) {
            const int min = y.min();
            const InlineBits d = domain_bits(y, min);
            InlineBits u = InlineBits{};
            for (int i = 0; i < n; i++) {
                u = u | domain_bits(x(i), min);
                if ((d & ~u).empty())
                    return ME_INT_NONE;
            }
            IntVarImpFwd r(u, min);
            return y.inter_r(home, r, false);
        }
        using Ranges = ViewRanges<decltype(x(0))>;
        Region region;
        Ranges* r = region.alloc<Ranges>(n);
        for (int i = 0; i < n; i++)
            r[i].init(x(i));
        Iter::Ranges::NaryUnion u(region, r, n);
        return y.inter_r(home, u, false);
    }

} // namespace Gecode::Int

// STATISTICS: int-var
