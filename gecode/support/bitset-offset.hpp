/*
 *  Main authors:
 *     Christopher Mears <chris.mears@monash.edu>
 *
 *  Contributing authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2007
 *     Christopher Mears, 2012
 *     Christian Schulte, 2007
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
#include <cmath>
#include <iostream>

namespace Gecode::Support {

    /// Bitsets with index offset.
    ///
    /// The valid range of indices for a \a BitSetOffset with \a s bits
    /// and an offset of \a o is [o, o+1, ..., o+s-1].
    template <class A>
    class BitSetOffset : public BitSetBase {
    protected:
        /// Allocator
        A& a;
        /// Offset
        int _offset;

    public:
        /// Bit set with space for \a s bits with offset of \a o
        BitSetOffset(A& a, unsigned int s, int o);
        /// Copy bit set \a bs
        BitSetOffset(A& a, const BitSetOffset& bs);
        /// Destructor
        ~BitSetOffset();

        // As for the ordinary bitset, most operations can be inherited
        // directly from BitSetBase.  We only modify the operations that
        // involve indices or the offset itself.

        /// Access value at bit \a i
        bool get(int i) const;
        /// Set bit \a i
        void set(int i);
        /// Clear bit \a i
        void clear(int i);
        /// Return position greater or equal \a i of next set bit (\a i is allowed to be equal to size)
        int next(int i) const;
        /// Resize bitset to \a n elements with specified offset.
        void resize(A& a, unsigned int n, int offset, bool set = false);

        /// Retrieve the minimum valid index (the offset).
        int offset() const;
        /// Retrieve the maximum valid index.
        int max_bit() const;
        /// Is the bit index valid for this bitset?
        bool valid(int i) const;
    };

    template <class A>
    forceinline
    BitSetOffset<A>::BitSetOffset(A& a0, unsigned int s, int o)
        : BitSetBase(a0, s), a(a0), _offset(o) {}

    template <class A>
    forceinline
    BitSetOffset<A>::BitSetOffset(A& a0, const BitSetOffset<A>& bs)
        : BitSetBase(a0, bs), a(a0), _offset(bs._offset) {}

    template <class A>
    forceinline BitSetOffset<A>::~BitSetOffset() {
        dispose(a);
    }

    template <class A>
    forceinline bool
    BitSetOffset<A>::get(int i) const {
        return BitSetBase::get(static_cast<unsigned int>(i) - static_cast<unsigned int>(_offset));
    }

    template <class A>
    forceinline void
    BitSetOffset<A>::set(int i) {
        BitSetBase::set(static_cast<unsigned int>(i) - static_cast<unsigned int>(_offset));
    }

    template <class A>
    forceinline void
    BitSetOffset<A>::clear(int i) {
        BitSetBase::clear(static_cast<unsigned int>(i) - static_cast<unsigned int>(_offset));
    }

    template <class A>
    forceinline int
    BitSetOffset<A>::next(int i) const {
        const unsigned int bit = static_cast<unsigned int>(i) - static_cast<unsigned int>(_offset);
        return static_cast<int>(static_cast<long long>(_offset) + BitSetBase::next(bit));
    }

    template <class A>
    void
    BitSetOffset<A>::resize(A& a, unsigned int n, int offset, bool set) {
        BitSetBase::resize(a, n, set);
        _offset = offset;
    }

    template <class A>
    forceinline int
    BitSetOffset<A>::offset() const {
        return _offset;
    }

    template <class A>
    forceinline int
    BitSetOffset<A>::max_bit() const {
        return static_cast<int>(static_cast<long long>(_offset) + size() - 1);
    }

    template <class A>
    forceinline bool
    BitSetOffset<A>::valid(int i) const {
        return i >= _offset && i <= max_bit();
    }

    template <class A, class Char, class Traits>
    std::basic_ostream<Char, Traits>&
    operator<<(std::basic_ostream<Char, Traits>& os, const BitSetOffset<A>& bs) {
        for (long long i = bs.offset(); i <= bs.max_bit(); i++)
            if (bs.get(static_cast<int>(i)))
                os << i << " ";
        return os;
    }

} // namespace Gecode::Support

// STATISTICS: support-any
