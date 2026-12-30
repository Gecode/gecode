/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Contributing authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2002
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

#include <gecode/int.hh>

#include <cstring>

namespace Gecode::Int {

    /*
     * Queries
     *
     */

    int
    IntVarImp::med() const {
        if (_holes == 0U) {
            unsigned int half = offset(_max, _min) >> 1;
            return _min + static_cast<int>(half);
        }
        unsigned int k = (size() - 1U) >> 1;
        if (small()) {
            std::uint64_t m;
            unsigned int off = 0U;
            unsigned int c0 = Support::popcount_64(_w.w[0]);
            if (k < c0) {
                m = _w.w[0];
            } else {
                k -= c0;
                m = _w.w[1];
                off = 64U;
            }
            while (k-- > 0U)
                m &= m - 1ULL;
            return _base + static_cast<int>(off + Support::count_trailing_zeros_64_nz(m));
        }
        const RangePair* p = _r.first;
        while (k >= p->width()) {
            k -= p->width();
            ++p;
        }
        return p->min + static_cast<int>(k);
    }

    bool
    IntVarImp::in_full(int n) const {
        assert((_holes != 0U) && !small());
        assert((n >= _min) && (n <= _max));
        const RangePair* p =
            Support::partition_point(_r.first, _r.first + _r.n, [n](const RangePair& r) { return r.max < n; });
        assert(p < _r.first + _r.n);
        return n >= p->min;
    }

    /*
     * Ranges-mode normalization
     *
     */

    InlineBits
    IntVarImp::ranges_to_bits(const RangePair* p, unsigned int n, int base) {
        InlineBits w = InlineBits{};
        for (unsigned int i = 0U; i < n; ++i)
            w.set_range(offset(p[i].min, base), offset(p[i].max, base));
        return w;
    }

    forceinline void
    IntVarImp::normalize_ranges(Space& home) {
        assert((_holes != 0U) || (_r.n == 1U));
        if (_r.n == 1U) {
            free_ranges(home);
            _holes = 0U;
            return;
        }
        if (small()) {
            InlineBits w = ranges_to_bits(_r.first, _r.n, _min);
            free_ranges(home);
            _base = _min;
            _w = w;
        }
    }

    /*
     * Scalar tell operations
     *
     */

    ModEvent
    IntVarImp::lq_full(Space& home, int n) {
        assert((n >= _min) && (n < _max));
        const int old_max = _max;
        if (_holes == 0U) {
            _max = n;
        } else if (small()) {
            _w.clear_above(offset(n, _base));
            _max = _base + static_cast<int>(_w.last());
            _holes = width() - _w.count();
        } else {
            RangePair* last = _r.first + (_r.n - 1U);
            if (n >= last->min) {
                _max = n;
                last->max = n;
            } else {
                const RangePair* it =
                    Support::partition_point(_r.first, _r.first + _r.n, [n](const RangePair& r) { return r.min <= n; });
                assert(it > _r.first);
                unsigned int k = static_cast<unsigned int>((it - _r.first) - 1);
                unsigned int h = 0U;
                for (unsigned int j = k; j + 1U < _r.n; ++j) {
                    h += offset(_r.first[j + 1U].min, _r.first[j].max) - 1U;
                }
                _holes -= h;
                _r.n = k + 1U;
                int nmax = (n < _r.first[k].max) ? n : _r.first[k].max;
                _max = nmax;
                _r.first[k].max = nmax;
            }
            normalize_ranges(home);
        }
        IntDelta d(_max + 1, old_max);
        return notify(home, assigned() ? ME_INT_VAL : ME_INT_BND, d);
    }

    ModEvent
    IntVarImp::gq_full(Space& home, int n) {
        assert((n > _min) && (n <= _max));
        const int old_min = _min;
        if (_holes == 0U) {
            _min = n;
        } else if (small()) {
            _w.clear_below(offset(n, _base));
            _min = _base + static_cast<int>(_w.first());
            _holes = width() - _w.count();
        } else {
            if (n <= _r.first[0].max) {
                _min = n;
                _r.first[0].min = n;
            } else {
                const RangePair* it = Support::partition_point(_r.first + 1, _r.first + _r.n,
                                                               [n](const RangePair& r) { return r.max < n; });
                assert(it < _r.first + _r.n);
                unsigned int k = static_cast<unsigned int>(it - _r.first);
                unsigned int h = 0U;
                for (unsigned int j = 0U; j < k; ++j) {
                    h += offset(_r.first[j + 1U].min, _r.first[j].max) - 1U;
                }
                _holes -= h;
                drop_front(k);
                int nmin = (n > _r.first[0].min) ? n : _r.first[0].min;
                _min = nmin;
                _r.first[0].min = nmin;
            }
            normalize_ranges(home);
        }
        IntDelta d(old_min, _min - 1);
        return notify(home, assigned() ? ME_INT_VAL : ME_INT_BND, d);
    }

    ModEvent
    IntVarImp::eq_full(Space& home, int n) {
        assert((n >= _min) && (n <= _max) && !assigned());
        if (_holes != 0U) {
            if (small()) {
                if (!_w.test(offset(n, _base)))
                    return fail(home);
            } else {
                if (!in_full(n))
                    return fail(home);
                free_ranges(home);
            }
        }
        _min = n;
        _max = n;
        _holes = 0U;
        IntDelta d;
        return notify(home, ME_INT_VAL, d);
    }

    forceinline void
    IntVarImp::make_hole(Space& home, int rmin, int rmax) {
        assert((_holes == 0U) && (_min < rmin) && (rmin <= rmax) && (rmax < _max));
        if (small()) {
            InlineBits full = InlineBits::interval(0U, offset(_max, _min));
            InlineBits hole = InlineBits::interval(offset(rmin, _min), offset(rmax, _min));
            _base = _min;
            _w = full.and_not(hole);
        } else {
            RangePair* p = alloc_pairs(home, 2U);
            p[0] = RangePair(_min, rmin - 1);
            p[1] = RangePair(rmax + 1, _max);
            install_ranges(p, 2U, 2U);
        }
        _holes = range_width(rmin, rmax);
    }

    ModEvent
    IntVarImp::nq_full(Space& home, int n) {
        assert((n >= _min) && (n <= _max));
        if (_holes == 0U) {
            if (_min == _max)
                return fail(home);
            ModEvent me;
            if (n == _min) {
                _min = n + 1;
                me = assigned() ? ME_INT_VAL : ME_INT_BND;
            } else if (n == _max) {
                _max = n - 1;
                me = assigned() ? ME_INT_VAL : ME_INT_BND;
            } else {
                make_hole(home, n, n);
                me = ME_INT_DOM;
            }
            IntDelta d(n, n);
            return notify(home, me, d);
        }
        if (small()) {
            unsigned int o = offset(n, _base);
            if (!_w.test(o))
                return ME_INT_NONE;
            _w.clear(o);
            ModEvent me;
            if (n == _min) {
                // Bits outside the domain are clear, so the new minimum is the first bit
                unsigned int no = _w.first();
                _min = _base + static_cast<int>(no);
                _holes -= (no - o) - 1U;
                assert(_holes == width() - _w.count());
                me = assigned() ? ME_INT_VAL : ME_INT_BND;
            } else if (n == _max) {
                unsigned int po = _w.last();
                _max = _base + static_cast<int>(po);
                _holes -= (o - po) - 1U;
                assert(_holes == width() - _w.count());
                me = assigned() ? ME_INT_VAL : ME_INT_BND;
            } else {
                ++_holes;
                me = ME_INT_DOM;
            }
            IntDelta d(n, n);
            return notify(home, me, d);
        }
        return nq_ranges(home, n);
    }

    ModEvent
    IntVarImp::nq_ranges(Space& home, int n) {
        assert((_holes != 0U) && !small() && (n >= _min) && (n <= _max));
        unsigned int k;
        if (n <= _r.first[0].max) {
            k = 0U;
        } else if (n >= _r.first[_r.n - 1U].min) {
            k = _r.n - 1U;
        } else {
            const RangePair* it = Support::partition_point(_r.first + 1, _r.first + (_r.n - 1U),
                                                           [n](const RangePair& r) { return r.max < n; });
            k = static_cast<unsigned int>(it - _r.first);
        }
        RangePair& p = _r.first[k];
        if (n < p.min)
            return ME_INT_NONE;

        ModEvent me = ME_INT_DOM;
        if (p.min == p.max) {
            if (k == 0U) {
                unsigned int gap = offset(_r.first[1].min, n) - 1U;
                _holes -= gap;
                drop_front(1U);
                _min = _r.first[0].min;
                normalize_ranges(home);
                me = assigned() ? ME_INT_VAL : ME_INT_BND;
            } else if (k == _r.n - 1U) {
                unsigned int gap = offset(n, _r.first[k - 1U].max) - 1U;
                _holes -= gap;
                --_r.n;
                _max = _r.first[_r.n - 1U].max;
                normalize_ranges(home);
                me = assigned() ? ME_INT_VAL : ME_INT_BND;
            } else {
                std::memmove(&_r.first[k], &_r.first[k + 1U], (_r.n - k - 1U) * sizeof(RangePair));
                --_r.n;
                ++_holes;
            }
        } else if (n == p.min) {
            p.min = n + 1;
            if (k == 0U) {
                _min = n + 1;
                normalize_ranges(home);
                me = ME_INT_BND;
            } else {
                ++_holes;
            }
        } else if (n == p.max) {
            p.max = n - 1;
            if (k == _r.n - 1U) {
                _max = n - 1;
                normalize_ranges(home);
                me = ME_INT_BND;
            } else {
                ++_holes;
            }
        } else {
            split_range_at(home, k, n - 1, n + 1);
            ++_holes;
        }
        IntDelta d(n, n);
        return notify(home, me, d);
    }

    namespace {
        forceinline unsigned int
        grow_cap(unsigned int cap) {
            return (cap < 4U) ? 4U : (cap + ((cap + 1U) >> 1));
        }
    } // namespace

    void
    IntVarImp::split_range_at(Space& home, unsigned int k, int lo_max, int hi_min) {
        assert(k < _r.n);
        const int old_min = _r.first[k].min;
        const int old_max = _r.first[k].max;
        assert((old_min <= lo_max) && (hi_min <= old_max));
        if (_r.cap > _r.n) {
            std::memmove(&_r.first[k + 2U], &_r.first[k + 1U], (_r.n - k - 1U) * sizeof(RangePair));
            _r.first[k].max = lo_max;
            _r.first[k + 1U].min = hi_min;
            _r.first[k + 1U].max = old_max;
            ++_r.n;
        } else if (_lead > 0U) {
            --_lead;
            --_r.first;
            ++_r.cap;
            ++_r.n;
            std::memmove(&_r.first[0], &_r.first[1], k * sizeof(RangePair));
            _r.first[k].min = old_min;
            _r.first[k].max = lo_max;
            _r.first[k + 1U].min = hi_min;
            _r.first[k + 1U].max = old_max;
        } else {
            unsigned int ncap = grow_cap(_r.n);
            RangePair* np = alloc_pairs(home, ncap);
            std::memcpy(np, _r.first, k * sizeof(RangePair));
            np[k].min = old_min;
            np[k].max = lo_max;
            np[k + 1U].min = hi_min;
            np[k + 1U].max = old_max;
            std::memcpy(np + k + 2U, _r.first + k + 1U, (_r.n - k - 1U) * sizeof(RangePair));
            unsigned int n = _r.n + 1U;
            free_ranges(home);
            install_ranges(np, n, ncap);
        }
    }

    ModEvent
    IntVarImp::minus_interior(Space& home, int rmin, int rmax) {
        assert((_min < rmin) && (rmin <= rmax) && (rmax < _max));
        if (_holes == 0U) {
            make_hole(home, rmin, rmax);
            IntDelta d;
            return notify(home, ME_INT_DOM, d);
        }
        if (small()) {
            InlineBits m = InlineBits::interval(offset(rmin, _base), offset(rmax, _base));
            InlineBits removed = _w & m;
            if (removed.empty())
                return ME_INT_NONE;
            _w = _w.and_not(m);
            _holes += removed.count();
            IntDelta d;
            return notify(home, ME_INT_DOM, d);
        }
        const RangePair* it =
            Support::partition_point(_r.first, _r.first + _r.n, [rmin](const RangePair& r) { return r.max < rmin; });
        unsigned int k = static_cast<unsigned int>(it - _r.first);
        assert(k < _r.n);
        if (_r.first[k].min > rmax)
            return ME_INT_NONE;
        if ((_r.first[k].min < rmin) && (rmax < _r.first[k].max)) {
            split_range_at(home, k, rmin - 1, rmax + 1);
            _holes += range_width(rmin, rmax);
            IntDelta d;
            return notify(home, ME_INT_DOM, d);
        }
        unsigned int removed = 0U;
        unsigned int j = k;
        if (_r.first[j].min < rmin) {
            removed += range_width(rmin, _r.first[j].max);
            _r.first[j].max = rmin - 1;
            ++j;
        }
        unsigned int first_del = j;
        while ((j < _r.n) && (_r.first[j].max <= rmax)) {
            removed += _r.first[j].width();
            ++j;
        }
        unsigned int last_del = j;
        if ((j < _r.n) && (_r.first[j].min <= rmax)) {
            removed += range_width(_r.first[j].min, rmax);
            _r.first[j].min = rmax + 1;
        }
        if (last_del > first_del) {
            std::memmove(&_r.first[first_del], &_r.first[last_del], (_r.n - last_del) * sizeof(RangePair));
            _r.n -= (last_del - first_del);
        }
        assert((removed > 0U) && (_r.n >= 2U));
        _holes += removed;
        IntDelta d;
        return notify(home, ME_INT_DOM, d);
    }

    /*
     * Generic tell commits
     *
     */

    ModEvent
    IntVarImp::small_tell(Space& home, InlineBits res, int base) {
        assert(small());
        assert(base == small_base());
        assert(res.and_not(small_domain()).empty());
        assert(!(res == small_domain()));
        if (res.empty())
            return fail(home);
        unsigned int min_o = offset(_min, base);
        unsigned int max_o = offset(_max, base);
        unsigned int lo = res.test(min_o) ? min_o : res.first();
        unsigned int hi = res.test(max_o) ? max_o : res.last();
        const ModEvent me = (lo == hi) ? ME_INT_VAL : ((lo != min_o) || (hi != max_o)) ? ME_INT_BND : ME_INT_DOM;
        unsigned int nh = (hi - lo + 1U) - res.count();
        _min = base + static_cast<int>(lo);
        _max = base + static_cast<int>(hi);
        _holes = nh;
        if (nh != 0U) {
            _base = base;
            _w = res;
        }
        IntDelta d;
        return notify(home, me, d);
    }

    ModEvent
    IntVarImp::set_bounds(Space& home, int nmin, int nmax) {
        assert((nmin <= nmax) && (nmin >= _min) && (nmax <= _max));
        if ((_holes == 0U) && (nmin == _min) && (nmax == _max))
            return ME_INT_NONE;
        assert((nmin > _min) || (nmax < _max));
        if ((_holes != 0U) && !small())
            free_ranges(home);
        ModEvent me = (nmin == nmax) ? ME_INT_VAL : ME_INT_BND;
        _min = nmin;
        _max = nmax;
        _holes = 0U;
        IntDelta d;
        return notify(home, me, d);
    }

    void
    IntVarImp::RangeEditor::make_room(Space& home) {
        assert(written == ((out == Out::Domain) ? read_pos : cap));
        if ((out == Out::Domain) && (end < cap)) {
            // Move the unread ranges into the free slots at the end of the array
            unsigned int unread = end - read_pos;
            std::memmove(dst + (cap - unread), dst + read_pos, unread * sizeof(RangePair));
            read_pos = cap - unread;
            end = cap;
            return;
        }
        // Continue writing in a larger space array; reading is unaffected
        unsigned int ncap = grow_cap(cap);
        RangePair* np = alloc_pairs(home, ncap);
        std::memcpy(np, dst, written * sizeof(RangePair));
        if (out == Out::Space)
            free_pairs(home, dst, cap);
        dst = np;
        cap = ncap;
        out = Out::Space;
    }

    forceinline void
    IntVarImp::install_edit(Space& home, RangeEditor& e) {
        using Out = RangeEditor::Out;
        const unsigned int k = e.written;
        const bool had_ranges = (_holes != 0U);
        switch (e.out) {
        case Out::Domain:
            install_ranges(e.dst, k, e.cap);
            break;
        case Out::Space:
            if (had_ranges)
                free_ranges(home);
            install_ranges(e.dst, k, e.cap);
            break;
        case Out::Stack:
            if (had_ranges && (k <= array_cap())) {
                install_ranges(array_begin(), k, array_cap());
            } else {
                // Allocate first, so a failure leaves the domain intact
                RangePair* p = alloc_pairs(home, k);
                if (had_ranges)
                    free_ranges(home);
                install_ranges(p, k, k);
            }
            std::memcpy(_r.first, e.dst, k * sizeof(RangePair));
            break;
        }
    }

    ModEvent
    IntVarImp::commit_edit(Space& home, RangeEditor& e) {
        using Out = RangeEditor::Out;
        const unsigned int k = e.written;
        if (k == 0U)
            return fail(home);
        assert(!small());
        // Every tell gives a subset of the domain, so equal size means unchanged
        assert(e.values <= size());
        if (e.values == size()) {
            // An in-place result may have moved to the array's start
            if (e.out == Out::Domain) {
                install_ranges(e.dst, k, e.cap);
            } else if (e.out == Out::Space) {
                free_pairs(home, e.dst, e.cap);
            }
            return ME_INT_NONE;
        }
        const int nmin = e.dst[0].min;
        const int nmax = e.dst[k - 1U].max;
        const ModEvent me = (nmin == nmax) ? ME_INT_VAL : ((nmin != _min) || (nmax != _max)) ? ME_INT_BND : ME_INT_DOM;
        const unsigned int holes = range_width(nmin, nmax) - e.values;
        if ((k == 1U) || (offset(nmax, nmin) < inline_span)) {
            // Bounds or bits mode: no range array is kept
            InlineBits bits = (k > 1U) ? ranges_to_bits(e.dst, k, nmin) : InlineBits{};
            if (e.out == Out::Space)
                free_pairs(home, e.dst, e.cap);
            if (_holes != 0U)
                free_ranges(home);
            if (k > 1U) {
                _base = nmin;
                _w = bits;
            }
        } else {
            install_edit(home, e);
        }
        _min = nmin;
        _max = nmax;
        _holes = holes;
        IntDelta d;
        return notify(home, me, d);
    }

    /*
     * Copying variables
     *
     */

    forceinline
    IntVarImp::IntVarImp(Space& home, IntVarImp& x)
        : IntVarImpBase(home, x), _min(x._min), _max(x._max), _holes(x._holes) {
        if (_holes != 0U) {
            if (small()) {
                _base = x._base;
                _w = x._w;
            } else {
                RangePair* p = alloc_pairs(home, x._r.n + clone_slack);
                std::memcpy(p, x._r.first, x._r.n * sizeof(RangePair));
                install_ranges(p, x._r.n, x._r.n + clone_slack);
            }
        }
    }

    IntVarImp IntVarImp::s_assigned[IntVarImp::assigned_n];

    IntVarImp*
    IntVarImp::perform_copy(Space& home) {
        return new (home) IntVarImp(home, *this);
    }

    /*
     * Dependencies
     *
     */
    void
    IntVarImp::subscribe(Space& home, Propagator& p, PropCond pc, bool schedule) {
        IntVarImpBase::subscribe(home, p, pc, _min == _max, schedule);
    }

    void
    IntVarImp::reschedule(Space& home, Propagator& p, PropCond pc) {
        IntVarImpBase::reschedule(home, p, pc, _min == _max);
    }

    void
    IntVarImp::subscribe(Space& home, Advisor& a, bool fail) {
        IntVarImpBase::subscribe(home, a, _min == _max, fail);
    }

} // namespace Gecode::Int

// STATISTICS: int-var
