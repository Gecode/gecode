/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Contributing authors:
 *     Guido Tack <tack@gecode.dev>
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2003
 *     Guido Tack, 2004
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

    /*
     * Inline fixed-width bitset (128 bits = 2 x 64-bit words)
     *
     */

    forceinline InlineBits
    InlineBits::interval(unsigned int lo, unsigned int hi) {
        assert((lo <= hi) && (hi < bits));
        InlineBits r;
        if (hi < 64U) {
            r.w[0] = (~0ULL << lo) & (~0ULL >> (63U - hi));
            r.w[1] = 0ULL;
        } else if (lo >= 64U) {
            r.w[0] = 0ULL;
            r.w[1] = (~0ULL << (lo - 64U)) & (~0ULL >> (127U - hi));
        } else {
            r.w[0] = ~0ULL << lo;
            r.w[1] = ~0ULL >> (127U - hi);
        }
        return r;
    }

    forceinline InlineBits
    InlineBits::clipped(long long int lo, long long int hi) {
        lo = std::max(lo, 0LL);
        hi = std::min(hi, bits - 1LL);
        return (lo <= hi) ? interval(static_cast<unsigned int>(lo), static_cast<unsigned int>(hi)) : InlineBits{};
    }

    forceinline bool
    InlineBits::test(unsigned int o) const {
        assert(o < bits);
        return ((w[o >> 6] >> (o & 63U)) & 1ULL) != 0ULL;
    }

    forceinline void
    InlineBits::set(unsigned int o) {
        assert(o < bits);
        w[o >> 6] |= 1ULL << (o & 63U);
    }

    forceinline void
    InlineBits::clear(unsigned int o) {
        assert(o < bits);
        w[o >> 6] &= ~(1ULL << (o & 63U));
    }

    forceinline void
    InlineBits::set_range(unsigned int lo, unsigned int hi) {
        InlineBits m = interval(lo, hi);
        w[0] |= m.w[0];
        w[1] |= m.w[1];
    }

    forceinline void
    InlineBits::clear_below(unsigned int o) {
        assert(o < bits);
        if (o < 64U) {
            w[0] &= ~0ULL << o;
        } else {
            w[0] = 0ULL;
            w[1] &= ~0ULL << (o - 64U);
        }
    }

    forceinline void
    InlineBits::clear_above(unsigned int o) {
        assert(o < bits);
        if (o < 64U) {
            w[0] &= ~0ULL >> (63U - o);
            w[1] = 0ULL;
        } else {
            w[1] &= ~0ULL >> (127U - o);
        }
    }

    forceinline bool
    InlineBits::empty() const {
        return (w[0] | w[1]) == 0ULL;
    }

    forceinline unsigned int
    InlineBits::count() const {
        return Support::popcount_64(w[0]) + Support::popcount_64(w[1]);
    }

    forceinline unsigned int
    InlineBits::first() const {
        assert(!empty());
        if (w[0] != 0ULL)
            return Support::count_trailing_zeros_64_nz(w[0]);
        return 64U + Support::count_trailing_zeros_64_nz(w[1]);
    }

    forceinline unsigned int
    InlineBits::last() const {
        assert(!empty());
        if (w[1] != 0ULL)
            return 127U - Support::count_leading_zeros_64_nz(w[1]);
        return 63U - Support::count_leading_zeros_64_nz(w[0]);
    }

    forceinline unsigned int
    InlineBits::next_set(unsigned int o) const {
        assert(o < bits);
        if (o < 64U) {
            std::uint64_t m = w[0] & (~0ULL << o);
            if (m != 0ULL)
                return Support::count_trailing_zeros_64_nz(m);
            o = 64U;
        }
        std::uint64_t m = w[1] & (~0ULL << (o - 64U));
        return (m != 0ULL) ? (64U + Support::count_trailing_zeros_64_nz(m)) : bits;
    }

    forceinline unsigned int
    InlineBits::prev_set(unsigned int o) const {
        assert(o < bits);
        if (o >= 64U) {
            std::uint64_t m = w[1] & (~0ULL >> (127U - o));
            if (m != 0ULL)
                return 127U - Support::count_leading_zeros_64_nz(m);
            o = 63U;
        }
        std::uint64_t m = w[0] & (~0ULL >> (63U - o));
        return (m != 0ULL) ? (63U - Support::count_leading_zeros_64_nz(m)) : bits;
    }

    forceinline bool
    InlineBits::operator==(const InlineBits& b) const {
        return ((w[0] ^ b.w[0]) | (w[1] ^ b.w[1])) == 0ULL;
    }

    forceinline InlineBits
    InlineBits::operator&(const InlineBits& b) const {
        InlineBits r;
        r.w[0] = w[0] & b.w[0];
        r.w[1] = w[1] & b.w[1];
        return r;
    }

    forceinline InlineBits
    InlineBits::operator|(const InlineBits& b) const {
        InlineBits r;
        r.w[0] = w[0] | b.w[0];
        r.w[1] = w[1] | b.w[1];
        return r;
    }

    forceinline InlineBits
    InlineBits::operator~() const {
        InlineBits r;
        r.w[0] = ~w[0];
        r.w[1] = ~w[1];
        return r;
    }

    forceinline InlineBits
    InlineBits::shifted(long long int d) const {
        InlineBits r = InlineBits{};
        if ((d >= 0) && (d < 64)) {
            r.w[0] = w[0] << d;
            // Two shifts, as a shift by 64 is undefined
            r.w[1] = (w[1] << d) | ((w[0] >> 1) >> (63 - d));
        } else if ((d >= 64) && (d < 128)) {
            r.w[1] = w[0] << (d - 64);
        } else if ((d < 0) && (d > -64)) {
            r.w[0] = (w[0] >> -d) | ((w[1] << 1) << (63 + d));
            r.w[1] = w[1] >> -d;
        } else if ((d <= -64) && (d > -128)) {
            r.w[0] = w[1] >> (-d - 64);
        }
        return r;
    }

    /*
     * RangePair and internal helpers
     *
     */

    forceinline
    // NOLINTNEXTLINE(modernize-use-equals-default)
    IntVarImp::RangePair::RangePair() {}
    forceinline
    IntVarImp::RangePair::RangePair(int min0, int max0)
        : min(min0), max(max0) {}
    forceinline unsigned int
    IntVarImp::RangePair::width() const {
        return range_width(min, max);
    }

    forceinline unsigned int
    IntVarImp::range_width(int min, int max) {
        assert(min <= max);
        return offset(max, min) + 1U;
    }

    forceinline unsigned int
    IntVarImp::offset(int v, int base) {
        assert(base <= v);
        return static_cast<unsigned int>(v) - static_cast<unsigned int>(base);
    }

    forceinline bool
    IntVarImp::small() const {
        return offset(_max, _min) < inline_span;
    }

    forceinline IntVarImp::RangePair*
    IntVarImp::alloc_pairs(Space& home, unsigned int cap) {
        assert(cap > 0U);
#ifdef GECODE_HAS_FAULT_INJECTION
        Support::FailPoint::check(Support::FailPoint::Phase::IntVarPairBuffer);
#endif
        return home.alloc<RangePair>(cap);
    }

    forceinline void
    IntVarImp::free_pairs(Space& home, RangePair* p, unsigned int cap) {
        assert(cap > 0U);
        home.free<RangePair>(p, cap);
    }

    forceinline IntVarImp::RangePair*
    IntVarImp::array_begin() const {
        return _r.first - _lead;
    }

    forceinline unsigned int
    IntVarImp::array_cap() const {
        return _lead + _r.cap;
    }

    forceinline void
    IntVarImp::free_ranges(Space& home) {
        free_pairs(home, array_begin(), array_cap());
    }

    forceinline void
    IntVarImp::install_ranges(RangePair* p, unsigned int n, unsigned int cap) {
        assert(n <= cap);
        _lead = 0U;
        _r.first = p;
        _r.n = n;
        _r.cap = cap;
    }

    forceinline void
    IntVarImp::drop_front(unsigned int k) {
        assert(k < _r.n);
        _lead += k;
        _r.first += k;
        _r.n -= k;
        _r.cap -= k;
    }

    forceinline int
    IntVarImp::small_base() const {
        return (_holes == 0U) ? _min : _base;
    }

    forceinline InlineBits
    IntVarImp::small_domain() const {
        if (_holes == 0U)
            return InlineBits::interval(0U, offset(_max, _min));
        return _w;
    }

    /*
     * Creation of new variable implementations
     *
     */

    /*
     * The constructors accept an empty domain: IntVar checks the arguments
     * after construction and throws VariableEmptyDomain.
     */

    forceinline
    IntVarImp::IntVarImp(Space& home, int min, int max)
        : IntVarImpBase(home), _min(min), _max(max), _holes(0U) {}

    forceinline
    IntVarImp::IntVarImp(Space& home, const IntSet& d)
        : IntVarImpBase(home), _min(d.min()), _max(d.max()), _holes(0U) {
        if (d.ranges() > 1) {
            _holes = width() - d.size();
            if (small()) {
                _base = _min;
                _w = InlineBits{};
                for (IntSetRanges r(d); r(); ++r)
                    _w.set_range(offset(r.min(), _base), offset(r.max(), _base));
            } else {
                unsigned int n = static_cast<unsigned int>(d.ranges());
                RangePair* p = alloc_pairs(home, n);
                unsigned int i = 0U;
                for (IntSetRanges r(d); r(); ++r)
                    p[i++] = RangePair(r.min(), r.max());
                install_ranges(p, n, n);
            }
        }
    }

    /*
     * Operations on integer variable implementations
     *
     */

    forceinline int
    IntVarImp::min() const {
        return _min;
    }
    forceinline int
    IntVarImp::max() const {
        return _max;
    }
    forceinline int
    IntVarImp::val() const {
        assert(assigned());
        return _min;
    }
    forceinline unsigned int
    IntVarImp::width() const {
        return range_width(_min, _max);
    }
    forceinline unsigned int
    IntVarImp::size() const {
        return width() - _holes;
    }

    forceinline bool
    IntVarImp::range() const {
        return _holes == 0U;
    }
    forceinline bool
    IntVarImp::assigned() const {
        return _min == _max;
    }

    forceinline unsigned int
    IntVarImp::regret_min() const {
        if (_holes == 0U)
            return (_min == _max) ? 0U : 1U;
        if (small()) {
            unsigned int o = offset(_min, _base);
            return _w.next_set(o + 1U) - o;
        }
        if (_r.first[0].min < _r.first[0].max)
            return 1U;
        return offset(_r.first[1].min, _r.first[0].min);
    }
    forceinline unsigned int
    IntVarImp::regret_max() const {
        if (_holes == 0U)
            return (_min == _max) ? 0U : 1U;
        if (small()) {
            unsigned int o = offset(_max, _base);
            return o - _w.prev_set(o - 1U);
        }
        const RangePair& last = _r.first[_r.n - 1U];
        if (last.min < last.max)
            return 1U;
        return offset(last.max, _r.first[_r.n - 2U].max);
    }

    /*
     * Membership tests
     *
     */

    forceinline bool
    IntVarImp::in(int n) const {
        if ((n < _min) || (n > _max))
            return false;
        if (_holes == 0U)
            return true;
        if (small())
            return _w.test(offset(n, _base));
        return in_full(n);
    }
    forceinline bool
    IntVarImp::in(long long int n) const {
        if ((n < _min) || (n > _max))
            return false;
        return in(static_cast<int>(n));
    }
    forceinline InlineBits
    IntVarImp::domain_bits(long long int base) const {
        if (_holes == 0U)
            return InlineBits::clipped(_min - base, _max - base);
        if (small())
            return _w.shifted(_base - base);
        InlineBits b = InlineBits{};
        const RangePair* end = _r.first + _r.n;
        for (const RangePair* p = _r.first; (p < end) && (p->min < base + InlineBits::bits); ++p)
            b = b | InlineBits::clipped(p->min - base, p->max - base);
        return b;
    }

    /*
     * Support for delta information
     *
     */
    forceinline int
    IntVarImp::min(const Delta& d) {
        return static_cast<const IntDelta&>(d).min();
    }
    forceinline int
    IntVarImp::max(const Delta& d) {
        return static_cast<const IntDelta&>(d).max();
    }
    forceinline unsigned int
    IntVarImp::width(const Delta& d) {
        return static_cast<const IntDelta&>(d).width();
    }
    forceinline bool
    IntVarImp::any(const Delta& d) {
        return static_cast<const IntDelta&>(d).any();
    }

    /*
     * Scalar tell operations (inlined bounds checks)
     *
     */

    forceinline ModEvent
    IntVarImp::gq(Space& home, int n) {
        if (n <= _min)
            return ME_INT_NONE;
        if (n > _max)
            return fail(home);
        ModEvent me = gq_full(home, n);
        GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL) | (me == ME_INT_BND));
        return me;
    }
    forceinline ModEvent
    IntVarImp::gq(Space& home, long long int n) {
        if (n <= _min)
            return ME_INT_NONE;
        if (n > _max)
            return fail(home);
        ModEvent me = gq_full(home, static_cast<int>(n));
        GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL) | (me == ME_INT_BND));
        return me;
    }

    forceinline ModEvent
    IntVarImp::lq(Space& home, int n) {
        if (n >= _max)
            return ME_INT_NONE;
        if (n < _min)
            return fail(home);
        ModEvent me = lq_full(home, n);
        GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL) | (me == ME_INT_BND));
        return me;
    }
    forceinline ModEvent
    IntVarImp::lq(Space& home, long long int n) {
        if (n >= _max)
            return ME_INT_NONE;
        if (n < _min)
            return fail(home);
        ModEvent me = lq_full(home, static_cast<int>(n));
        GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL) | (me == ME_INT_BND));
        return me;
    }

    forceinline ModEvent
    IntVarImp::eq(Space& home, int n) {
        if ((n < _min) || (n > _max))
            return fail(home);
        if ((n == _min) && (n == _max))
            return ME_INT_NONE;
        ModEvent me = eq_full(home, n);
        GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL));
        return me;
    }
    forceinline ModEvent
    IntVarImp::eq(Space& home, long long int n) {
        if ((n < _min) || (n > _max))
            return fail(home);
        int v = static_cast<int>(n);
        if ((v == _min) && (v == _max))
            return ME_INT_NONE;
        ModEvent me = eq_full(home, v);
        GECODE_ASSUME((me == ME_INT_FAILED) | (me == ME_INT_VAL));
        return me;
    }

    forceinline ModEvent
    IntVarImp::nq(Space& home, int n) {
        if ((n < _min) || (n > _max))
            return ME_INT_NONE;
        return nq_full(home, n);
    }
    forceinline ModEvent
    IntVarImp::nq(Space& home, long long int n) {
        if ((n < _min) || (n > _max))
            return ME_INT_NONE;
        return nq_full(home, static_cast<int>(n));
    }

    /*
     * Forward range iterator
     *
     */

    forceinline
    IntVarImpFwd::IntVarImpFwd(const IntVarImp* x) {
        init(x);
    }
    forceinline
    IntVarImpFwd::IntVarImpFwd(const InlineBits& b, int base)
        : _base(base), _kind(Kind::Bits), _b{b.w[0], b.w[1]} {
        next_bits();
    }
    forceinline void
    IntVarImpFwd::init(const IntVarImp* x) {
        if (x->_holes == 0U) {
            _min = x->_min;
            _max = x->_max;
            _r.left = 0U;
            _kind = Kind::Ranges;
        } else if (x->small()) {
            _kind = Kind::Bits;
            int base = x->_base;
            std::uint64_t m = x->_w.w[0];
            _b.next = x->_w.w[1];
            if (m == 0ULL) [[unlikely]] {
                m = _b.next;
                _b.next = 0ULL;
                base += 64;
            }
            _base = base;
            extract_bits(m, base);
        } else {
            const IntVarImp::RangePair* p = x->_r.first;
            _min = p->min;
            _max = p->max;
            _r.p = p + 1;
            _r.left = x->_r.n - 1U;
            _kind = Kind::Ranges;
        }
    }

    forceinline bool
    IntVarImpFwd::operator()() const {
        return _min <= _max;
    }

    forceinline void
    IntVarImpFwd::extract_bits(std::uint64_t m, int base) {
        assert(m != 0ULL);
        // Adding the lowest set bit carries across the lowest contiguous 1-run
        // into the 0-bit after it, which becomes the lowest set bit of t
        std::uint64_t t = m + (m & (~m + 1ULL));
        _min = base + static_cast<int>(Support::count_trailing_zeros_64_nz(m));
        if (t == 0ULL) [[unlikely]] {
            // The run reaches bit 63 and continues with the low 1-bits of _b.next
            std::uint64_t next = _b.next;
            unsigned int ext = static_cast<unsigned int>(std::countr_one(next));
            _max = base + static_cast<int>(63U + ext);
            _base = base + 64;
            _b.cur = next & (next + 1ULL);
            _b.next = 0ULL;
            return;
        }
        _max = base + static_cast<int>(Support::count_trailing_zeros_64_nz(t)) - 1;
        _b.cur = m & t;
    }

    forceinline void
    IntVarImpFwd::next_bits() {
        std::uint64_t m = _b.cur;
        int base = _base;
        if (m == 0ULL) [[unlikely]] {
            m = _b.next;
            if (m == 0ULL) {
                _min = 1;
                _max = 0;
                return;
            }
            _b.next = 0ULL;
            base += 64;
            _base = base;
        }
        extract_bits(m, base);
    }

    forceinline void
    IntVarImpFwd::operator++() {
        if (_kind == Kind::Bits) {
            next_bits();
            return;
        }
        if (_r.left == 0U) {
            _min = 1;
            _max = 0;
            return;
        }
        _min = _r.p->min;
        _max = _r.p->max;
        ++_r.p;
        --_r.left;
    }

    forceinline int
    IntVarImpFwd::min() const {
        return _min;
    }
    forceinline int
    IntVarImpFwd::max() const {
        return _max;
    }
    forceinline unsigned int
    IntVarImpFwd::width() const {
        return IntVarImp::range_width(_min, _max);
    }

    /*
     * Backward range iterator
     *
     */

    forceinline
    IntVarImpBwd::IntVarImpBwd(const IntVarImp* x) {
        init(x);
    }
    forceinline void
    IntVarImpBwd::init(const IntVarImp* x) {
        if (x->_holes == 0U) {
            _min = x->_min;
            _max = x->_max;
            _r.left = 0U;
            _kind = Kind::Ranges;
        } else if (x->small()) {
            _kind = Kind::Bits;
            int base = x->_base;
            unsigned int hi = IntVarImp::offset(x->_max, base);
            if (hi < 64U) {
                std::uint64_t m = x->_w.w[0];
                std::uint64_t inv = (~0ULL >> (63U - hi)) & ~m;
                assert(inv != 0ULL);
                unsigned int cz = Support::count_leading_zeros_64_nz(inv);
                _min = base + static_cast<int>(64U - cz);
                _max = x->_max;
                _base = base;
                _b.cur = m & (~0ULL >> cz);
                _b.next = 0ULL;
                return;
            }
            // The maximum is in the high word, so start there
            assert(x->_w.w[1] != 0ULL);
            base += 64;
            _base = base;
            _b.next = x->_w.w[0];
            extract_bits(x->_w.w[1], base);
        } else {
            const IntVarImp::RangePair* p = x->_r.first + (x->_r.n - 1U);
            _min = p->min;
            _max = p->max;
            _r.p = p;
            _r.left = x->_r.n - 1U;
            _kind = Kind::Ranges;
        }
    }

    forceinline bool
    IntVarImpBwd::operator()() const {
        return _min <= _max;
    }

    forceinline void
    IntVarImpBwd::extract_bits(std::uint64_t m, int base) {
        assert(m != 0ULL);
        // Mask off bits above hi and invert m to find the highest 0-bit below hi;
        // inv == 0 iff the run reaches bit 0 and may continue into bit 63 of _b.next.
        unsigned int lz = Support::count_leading_zeros_64_nz(m);
        unsigned int hi = 63U - lz;
        std::uint64_t inv = (~0ULL >> lz) & ~m;
        if (inv != 0ULL) {
            unsigned int cz = Support::count_leading_zeros_64_nz(inv);
            _min = base + static_cast<int>(64U - cz);
            _max = base + static_cast<int>(hi);
            _b.cur = m & (~0ULL >> cz);
            return;
        }
        std::uint64_t next = _b.next;
        if ((next >> 63) != 0ULL) [[unlikely]] {
            base -= 64;
            hi += 64U;
            std::uint64_t inv0 = ~next;
            unsigned int lo = 0U;
            std::uint64_t rem = 0ULL;
            if (inv0 != 0ULL) {
                unsigned int cz = Support::count_leading_zeros_64_nz(inv0);
                lo = 64U - cz;
                rem = next & (~0ULL >> cz);
            }
            _min = base + static_cast<int>(lo);
            _max = base + static_cast<int>(hi);
            _base = base;
            _b.cur = rem;
            _b.next = 0ULL;
            return;
        }
        _min = base;
        _max = base + static_cast<int>(hi);
        _b.cur = 0ULL;
    }

    forceinline void
    IntVarImpBwd::prev_bits() {
        std::uint64_t m = _b.cur;
        int base = _base;
        if (m == 0ULL) [[unlikely]] {
            m = _b.next;
            if (m == 0ULL) {
                _min = 1;
                _max = 0;
                return;
            }
            _b.next = 0ULL;
            base -= 64;
            _base = base;
        }
        extract_bits(m, base);
    }

    forceinline void
    IntVarImpBwd::operator++() {
        if (_kind == Kind::Bits) {
            prev_bits();
            return;
        }
        if (_r.left == 0U) {
            _min = 1;
            _max = 0;
            return;
        }
        --_r.p;
        _min = _r.p->min;
        _max = _r.p->max;
        --_r.left;
    }

    forceinline int
    IntVarImpBwd::min() const {
        return _min;
    }
    forceinline int
    IntVarImpBwd::max() const {
        return _max;
    }
    forceinline unsigned int
    IntVarImpBwd::width() const {
        return IntVarImp::range_width(_min, _max);
    }

    /*
     * Forward value iterator
     *
     */

    forceinline
    IntVarImpValues::IntVarImpValues(const IntVarImp* x) {
        init(x);
    }
    forceinline void
    IntVarImpValues::init(const IntVarImp* x) {
        if (x->_holes == 0U) {
            _v = x->_min;
            _limit = x->_max;
            _r.left = 0U;
            _kind = Kind::Ranges;
        } else if (x->small()) {
            // Each member is a range of its own
            _kind = Kind::Bits;
            if (x->_w.w[0] != 0ULL) {
                _b.cur = x->_w.w[0];
                _b.next = x->_w.w[1];
                _base = x->_base;
            } else {
                _b.cur = x->_w.w[1];
                _b.next = 0ULL;
                _base = x->_base + 64;
            }
            _v = x->_min;
            _limit = x->_min;
        } else {
            const IntVarImp::RangePair* p = x->_r.first;
            _v = p->min;
            _limit = p->max;
            _r.p = p + 1;
            _r.left = x->_r.n - 1U;
            _kind = Kind::Ranges;
        }
    }

    forceinline bool
    IntVarImpValues::operator()() const {
        return _v <= _limit;
    }

    forceinline void
    IntVarImpValues::operator++() {
        if (_kind == Kind::Bits) {
            next_bit();
            return;
        }
        ++_v;
        if ((_v > _limit) && (_r.left != 0U)) {
            _v = _r.p->min;
            _limit = _r.p->max;
            ++_r.p;
            --_r.left;
        }
    }

    forceinline void
    IntVarImpValues::next_bit() {
        std::uint64_t m = _b.cur & (_b.cur - 1ULL);
        if (m == 0ULL) {
            if (_b.next == 0ULL) {
                // Done: _v passes _limit
                ++_v;
                return;
            }
            m = _b.next;
            _b.next = 0ULL;
            _base += 64;
        }
        _b.cur = m;
        _v = _base + static_cast<int>(Support::count_trailing_zeros_64_nz(m));
        _limit = _v;
    }

    forceinline int
    IntVarImpValues::val() const {
        return _v;
    }

    /*
     * Iterator-based domain operations
     *
     */

    /**
     * \brief Builds the result ranges of a large iterator tell
     *
     * A tell reads the current ranges in order with next() and writes the
     * result ranges in order with push(). Where the result goes:
     *  - \b Domain: when the iterator does not depend on the variable and the
     *    domain has at least \a in_place_min ranges, the result overwrites
     *    the range array from its first slot. A write never passes the read
     *    position: when one would, the unread ranges move into the free slots
     *    at the end of the array, or, when there are none, writing continues
     *    in a heap array while reading continues in the domain.
     *  - \b Stack: otherwise the result goes to a small stack buffer, which
     *    spills into a heap array when it fills.
     *
     * The result does not spill into space memory, as that is rarely reused:
     * each tell on a domain with many ranges would make the space grow.
     *
     * commit_edit() installs the result. Until then the domain is unchanged,
     * except that in \b Domain mode its ranges already read are overwritten. If
     * allocation fails during such an edit, the variable is left inconsistent
     * and the space must be discarded.
     */
    class IntVarImp::RangeEditor {
    public:
        /// Where the result ranges are written
        enum class Out : unsigned char {
            Domain, ///< Over the domain's own range array
            Stack,  ///< Into \a stack
            Heap    ///< Into an array allocated from the heap
        };
        /// Capacity of the stack buffer
        static constexpr unsigned int stack_cap = 64U;
        /// Fewest ranges for writing in place; a shorter array goes through the
        /// stack, so that a result with more ranges does not grow it repeatedly
        static constexpr unsigned int in_place_min = 17U;
        /// Stack buffer
        RangePair stack[stack_cap];
        /// The domain as one range, when it has no range array
        RangePair single;
        /// Ranges being read
        const RangePair* src;
        /// Index of the next range to read
        unsigned int read_pos;
        /// One past the last range to read
        unsigned int end;
        /// Array the result is written to
        RangePair* dst;
        /// Number of result ranges written
        unsigned int written;
        /// Capacity of \a dst
        unsigned int cap;
        /// Number of values in the result ranges written
        unsigned int values;
        /// Where \a dst is
        Out out;
        // Invariant: written <= cap, and in domain mode also
        // written <= read_pos <= end <= cap

        /// Free the heap array
        ~RangeEditor();
        /// Prepare to read the domain of \a x; write in place if \a in_place
        void init_read(IntVarImp& x, bool in_place);
        /// Prepare to write a new domain for \a x; write in place if \a in_place
        void init_write(IntVarImp& x, bool in_place);
        /// Test whether a range is left to read
        bool more() const;
        /// Read the next range
        RangePair next();
        /// Write the range [\a lo, \a hi], which follows the previous one
        void push(int lo, int hi);
        /// Write all ranges left to read
        void push_rest();
        /// Make room for one more result range
        GECODE_INT_EXPORT void make_room();
    };

    forceinline IntVarImp::RangeEditor::~RangeEditor() {
        if (out == Out::Heap) [[unlikely]]
            heap.rfree(dst);
    }

    forceinline void
    IntVarImp::RangeEditor::init_read(IntVarImp& x, bool in_place) {
        written = 0U;
        values = 0U;
        if (x._holes == 0U) {
            single = RangePair(x._min, x._max);
            src = &single;
            read_pos = 0U;
            end = 1U;
            dst = stack;
            cap = stack_cap;
            out = Out::Stack;
        } else if (in_place && (x._r.n >= in_place_min)) {
            dst = x.array_begin();
            src = dst;
            read_pos = x._lead;
            end = x._lead + x._r.n;
            cap = x.array_cap();
            out = Out::Domain;
        } else {
            src = x._r.first;
            read_pos = 0U;
            end = x._r.n;
            dst = stack;
            cap = stack_cap;
            out = Out::Stack;
        }
    }

    forceinline void
    IntVarImp::RangeEditor::init_write(IntVarImp& x, bool in_place) {
        written = 0U;
        values = 0U;
        if ((x._holes != 0U) && in_place && (x._r.n >= in_place_min)) {
            dst = x.array_begin();
            cap = x.array_cap();
            out = Out::Domain;
        } else {
            dst = stack;
            cap = stack_cap;
            out = Out::Stack;
        }
        // Nothing to read: with the read position at the end of the array,
        // push() makes room exactly when the array is full
        src = dst;
        read_pos = cap;
        end = cap;
    }

    forceinline bool
    IntVarImp::RangeEditor::more() const {
        return read_pos < end;
    }

    forceinline IntVarImp::RangePair
    IntVarImp::RangeEditor::next() {
        assert(more());
        return src[read_pos++];
    }

    forceinline void
    IntVarImp::RangeEditor::push(int lo, int hi) {
        assert(lo <= hi);
        assert((written == 0U) ||
               (static_cast<long long int>(dst[written - 1U].max) + 1LL < static_cast<long long int>(lo)));
        if (written == ((out == Out::Domain) ? read_pos : cap)) [[unlikely]]
            make_room();
        dst[written].min = lo;
        dst[written].max = hi;
        ++written;
        values += range_width(lo, hi);
    }

    forceinline void
    IntVarImp::RangeEditor::push_rest() {
        if ((out == Out::Domain) && (written == read_pos)) {
            // The unread ranges are already in place
            for (; read_pos < end; ++read_pos, ++written)
                values += src[read_pos].width();
            return;
        }
        while (more()) {
            RangePair p = next();
            push(p.min, p.max);
        }
    }

    template <class I>
    forceinline InlineBits
    IntVarImp::mask_r(I& i, int base) const {
        InlineBits m = InlineBits{};
        while (i() && (i.max() < _min))
            ++i;
        while (i() && (i.min() <= _max)) {
            int lo = (i.min() < _min) ? _min : i.min();
            int hi = (i.max() > _max) ? _max : i.max();
            m.set_range(offset(lo, base), offset(hi, base));
            if (i.max() >= _max)
                break;
            ++i;
        }
        return m;
    }

    template <class I>
    forceinline InlineBits
    IntVarImp::mask_v(I& i, int base) const {
        InlineBits m = InlineBits{};
        while (i() && (i.val() < _min))
            ++i;
        // The values are increasing, so collect one word after the other in a
        // register: setting bits in memory waits for the previous store
        for (unsigned int k = 0U; k < InlineBits::words; k++) {
            std::uint64_t w = 0ULL;
            for (; i() && (i.val() <= _max); ++i) {
                unsigned int o = offset(i.val(), base);
                if (o >= 64U * (k + 1U))
                    break;
                w |= 1ULL << (o & 63U);
            }
            m.w[k] = w;
        }
        return m;
    }

    template <class I>
    ModEvent
    IntVarImp::narrow_r_large(Space& home, I& i, bool depends) {
        if (!i())
            return fail(home);
        int lo = i.min();
        int hi = i.max();
        ++i;
        if (!i())
            return set_bounds(home, lo, hi);
        RangeEditor e;
        e.init_write(*this, !depends);
        e.push(lo, hi);
        do {
            e.push(i.min(), i.max());
            ++i;
        } while (i());
        return commit_edit(home, e);
    }

    template <class I>
    ModEvent
    IntVarImp::inter_r_large(Space& home, I& i) {
        while (i() && (i.max() < _min))
            ++i;
        if (!i() || (i.min() > _max))
            return fail(home);
        if ((i.min() <= _min) && (i.max() >= _max))
            return ME_INT_NONE;
        RangeEditor e;
        e.init_read(*this, false);
        RangePair s = e.next();
        for (;;) {
            if (i.max() < s.min) {
                ++i;
                if (!i())
                    break;
            } else if (s.max < i.min()) {
                if (!e.more())
                    break;
                s = e.next();
            } else {
                e.push((s.min > i.min()) ? s.min : i.min(), (s.max < i.max()) ? s.max : i.max());
                if (i.max() <= s.max) {
                    ++i;
                    if (!i())
                        break;
                } else {
                    if (!e.more())
                        break;
                    s = e.next();
                }
            }
        }
        return commit_edit(home, e);
    }

    template <class I>
    ModEvent
    IntVarImp::minus_r_large(Space& home, I& i, int rmin, int rmax, bool depends) {
        RangeEditor e;
        e.init_read(*this, !depends);
        // The current domain range, without the values removed so far
        RangePair s = e.next();
        for (;;) {
            if (rmax < s.min) {
                if (!i())
                    break;
                rmin = i.min();
                rmax = i.max();
                ++i;
            } else if (s.max < rmin) {
                e.push(s.min, s.max);
                if (!e.more())
                    return commit_edit(home, e);
                s = e.next();
            } else {
                if (s.min < rmin)
                    e.push(s.min, rmin - 1);
                if (rmax < s.max) {
                    s.min = rmax + 1;
                } else {
                    if (!e.more())
                        return commit_edit(home, e);
                    s = e.next();
                }
            }
        }
        e.push(s.min, s.max);
        e.push_rest();
        return commit_edit(home, e);
    }

    template <class I>
    forceinline ModEvent
    IntVarImp::narrow_r(Space& home, I& i, bool depends) {
        if (small()) {
            const InlineBits keep = mask_r(i, small_base());
            assert((keep & small_domain()) == keep);
            return small_tell(home, keep);
        }
        return narrow_r_large(home, i, depends);
    }

    template <class I>
    forceinline ModEvent
    IntVarImp::inter_r(Space& home, I& i, bool) {
        if (small())
            return small_tell(home, mask_r(i, small_base()));
        return inter_r_large(home, i);
    }

    forceinline ModEvent
    IntVarImp::minus_range(Space& home, int rmin, int rmax) {
        assert((rmin <= _max) && (rmax >= _min));
        if (rmin <= _min)
            return (rmax >= _max) ? fail(home) : gq_full(home, rmax + 1);
        if (rmax >= _max)
            return lq_full(home, rmin - 1);
        return minus_interior(home, rmin, rmax);
    }

    template <class I>
    forceinline ModEvent
    IntVarImp::minus_r(Space& home, I& i, bool depends) {
        while (i() && (i.max() < _min))
            ++i;
        if (!i() || (i.min() > _max))
            return ME_INT_NONE;
        int rmin = i.min();
        int rmax = i.max();
        ++i;
        if (!i() || (i.min() > _max))
            return minus_range(home, rmin, rmax);
        // Another range follows within the domain, so rmax < _max
        if (small()) {
            int base = small_base();
            InlineBits m = mask_r(i, base);
            int lo = (rmin < _min) ? _min : rmin;
            int hi = (rmax > _max) ? _max : rmax;
            m.set_range(offset(lo, base), offset(hi, base));
            return small_tell(home, ~m);
        }
        return minus_r_large(home, i, rmin, rmax, depends);
    }

    /**
     * \brief Values of a value iterator up to a bound
     *
     * Lets Iter::Values::ToRanges stop at the domain maximum instead of
     * reading a long run of values to its end.
     */
    template <class I>
    class IntVarImp::ValuesUpTo {
    private:
        /// The values
        I& i;
        /// The bound
        int last;

    public:
        /// Initialize with the values of \a i0 up to \a last0
        ValuesUpTo(I& i0, int last0);
        /// Test whether a value is left
        bool operator()() const;
        /// Move to the next value
        void operator++();
        /// The current value
        int val() const;
    };

    template <class I>
    forceinline
    IntVarImp::ValuesUpTo<I>::ValuesUpTo(I& i0, int last0)
        : i(i0), last(last0) {}

    template <class I>
    forceinline bool
    IntVarImp::ValuesUpTo<I>::operator()() const {
        return i() && (i.val() <= last);
    }

    template <class I>
    forceinline void
    IntVarImp::ValuesUpTo<I>::operator++() {
        ++i;
    }

    template <class I>
    forceinline int
    IntVarImp::ValuesUpTo<I>::val() const {
        return i.val();
    }

    template <class I>
    forceinline ModEvent
    IntVarImp::narrow_v(Space& home, I& i, bool depends) {
        if (small()) {
            const InlineBits keep = mask_v(i, small_base());
            assert((keep & small_domain()) == keep);
            return small_tell(home, keep);
        }
        Iter::Values::ToRanges<I> r(i);
        return narrow_r_large(home, r, depends);
    }

    template <class I>
    forceinline ModEvent
    IntVarImp::inter_v(Space& home, I& i, bool) {
        if (small())
            return small_tell(home, mask_v(i, small_base()));
        ValuesUpTo<I> in_domain(i, _max);
        Iter::Values::ToRanges<ValuesUpTo<I>> r(in_domain);
        return inter_r_large(home, r);
    }

    template <class I>
    forceinline ModEvent
    IntVarImp::minus_v(Space& home, I& i, bool depends) {
        while (i() && (i.val() < _min))
            ++i;
        if (!i() || (i.val() > _max))
            return ME_INT_NONE;
        int v0 = i.val();
        do {
            ++i;
        } while (i() && (i.val() == v0));
        if (!i() || (i.val() > _max))
            return nq_full(home, v0);
        if (small()) {
            int base = small_base();
            InlineBits m = mask_v(i, base);
            m.set(offset(v0, base));
            return small_tell(home, ~m);
        }
        // Extend v0 to a run [v0, v1], scanning no further than the domain
        int v1 = v0;
        while (i() && (v1 < _max) && (i.val() <= v1 + 1)) {
            v1 = i.val();
            ++i;
        }
        if (!i() || (v1 == _max) || (i.val() > _max))
            return minus_range(home, v0, v1);
        ValuesUpTo<I> in_domain(i, _max);
        Iter::Values::ToRanges<ValuesUpTo<I>> r(in_domain);
        return minus_r_large(home, r, v0, v1, depends);
    }

    /*
     * Copying a variable
     *
     */

    forceinline IntVarImp*
    IntVarImp::copy(Space& home) {
        return copied() ? static_cast<IntVarImp*>(forward()) : perform_copy(home);
    }

    forceinline ModEventDelta
    IntVarImp::med(ModEvent me) {
        return IntVarImpBase::med(me);
    }

} // namespace Gecode::Int

// STATISTICS: int-var
