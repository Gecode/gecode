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

#ifndef GECODE_INT_CUMULATIVES_END_AWARE_HPP
#define GECODE_INT_CUMULATIVES_END_AWARE_HPP

#include <gecode/int.hh>

#include <algorithm>

namespace Gecode::Int::Cumulatives {

    /**
     * \brief Post an end-aware cumulative over the horizon [\a first, \a last)
     *
     * A present task \f$i\f$ satisfies \f$s_i+d_i=e_i\f$ and \f$d_i\geq 0\f$.
     * A task that is present and a member is active: it lies inside the
     * horizon and adds its signed height \f$h_i\f$ on \f$[s_i,e_i)\f$. At
     * every time point of the horizon, idle ones included, the sum of active
     * heights lies in [\a lower, \a upper]. Decomposes onto two
     * cumulatives() calls with a zero-height task spanning the horizon.
     *
     * \exception Int::ArgumentSizeMismatch if the task arrays differ in size.
     * \exception Int::OutOfLimits if a scalar is out of limits, or the
     *            horizon is empty or longer than Int::Limits::max.
     */
    inline void
    post_end_aware(Home home, const IntVarArgs& start, const IntVarArgs& duration, const IntVarArgs& end,
                   const IntVarArgs& height, const BoolVarArgs& presence, const BoolVarArgs& membership, int first,
                   int last, int lower, int upper, IntPropLevel ipl = IPL_DEF) {
        const char* name = "Int::cumulative_end";
        const int n = start.size();
        if (duration.size() != n || end.size() != n || height.size() != n || presence.size() != n ||
            membership.size() != n)
            throw ArgumentSizeMismatch(name);
        Limits::check(first, name);
        Limits::check(last, name);
        Limits::check(lower, name);
        Limits::check(upper, name);
        const long long span = static_cast<long long>(last) - first;
        if (span <= 0 || span > Limits::max)
            throw OutOfLimits(name);
        GECODE_POST;
        // The horizon task makes every time point carry some profile value.
        if (lower > upper) {
            home.fail();
            return;
        }
        IntVarArgs s(n + 1), d(n + 1), e(n + 1), h(n + 1);
        const IntVar zero(home, 0, 0), origin(home, first, first);
        for (int i = 0; i < n; i++) {
            linear(home, IntArgs({1, 1, -1}), IntVarArgs({start[i], duration[i], end[i]}), IRT_EQ, 0,
                   Reify(presence[i], RM_IMP), ipl);
            rel(home, duration[i], IRT_GQ, 0, Reify(presence[i], RM_IMP), ipl);
            // An inactive task becomes an empty task at the horizon start.
            BoolVar active(home, 0, 1);
            rel(home, presence[i], BOT_AND, membership[i], active, ipl);
            s[i] = IntVar(home, first, last);
            d[i] = IntVar(home, 0, static_cast<int>(span));
            e[i] = IntVar(home, first, last);
            h[i] = IntVar(home, std::min(0, height[i].min()), std::max(0, height[i].max()));
            ite(home, active, start[i], origin, s[i], ipl);
            ite(home, active, duration[i], zero, d[i], ipl);
            ite(home, active, end[i], origin, e[i], ipl);
            ite(home, active, height[i], zero, h[i], ipl);
        }
        s[n] = origin;
        d[n] = IntVar(home, static_cast<int>(span), static_cast<int>(span));
        e[n] = IntVar(home, last, last);
        h[n] = zero;
        const IntArgs machine = IntArgs::create(n + 1, 0, 0);
        cumulatives(home, machine, s, d, e, h, IntArgs({upper}), true, ipl);
        cumulatives(home, machine, s, d, e, h, IntArgs({lower}), false, ipl);
    }

} // namespace Gecode::Int::Cumulatives

#endif

// STATISTICS: int-post
