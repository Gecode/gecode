/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2004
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

namespace Gecode::Iter::Ranges {

    /**
     * \brief %Range iterator for appending two range iterators
     *
     * The iterators are allowed to be adjacent but not to
     * overlap (in this case, use Gecode::Iter::Union).
     *
     * \ingroup FuncIterRanges
     */

    template <class I, class J>
    class Append : public MinMax {
    protected:
        /// First iterator
        I i;
        /// Iterator to be appended
        J j;

    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        Append() = default;
        /// Initialize with iterator \a i and \a j
        Append(I& i, J& j);
        /// Initialize with iterator \a i and \a j
        void init(I& i, J& j);
        //@}

        /// \name Iteration control
        //@{
        /// Move iterator to next range (if possible)
        void operator++();
        //@}
    };

    /**
     * \brief Range iterator for appending arbitrarily many iterators
     *
     * The iterators are allowed to be adjacent but not to
     * overlap (in this case, use Gecode::Iter::NaryUnion). The iterators in
     * the array are copied, never advanced, so copies of a NaryAppend iterate
     * independently.
     *
     * \ingroup FuncIterRanges
     */

    template <class I>
    class NaryAppend : public MinMax {
    protected:
        /// The array of iterators to be appended
        const I* r;
        /// Number of iterators
        int n;
        /// Number of current iterator being processed
        int active;
        /// Copy of the current iterator
        I c;
        /// Move to the first non-empty iterator from \a active on
        void skip_empty();

    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        NaryAppend() = default;
        /// Initialize with \a n iterators in \a r0
        NaryAppend(I* r0, int n);
        /// Initialize with \a n iterators in \a r0
        void init(I* r0, int n);
        //@}

        /// \name Iteration control
        //@{
        /// Move iterator to next range (if possible)
        void operator++();
        //@}
    };

    /*
     * Binary Append
     *
     */

    template <class I, class J>
    inline void
    Append<I, J>::operator++() {
        if (i()) {
            mi = i.min();
            ma = i.max();
            ++i;
            if (!i() && j() && (j.min() == ma + 1)) {
                ma = j.max();
                ++j;
            }
        } else if (j()) {
            mi = j.min();
            ma = j.max();
            ++j;
        } else {
            finish();
        }
    }

    template <class I, class J>
    forceinline
    Append<I, J>::Append(I& i0, J& j0)
        : i(i0), j(j0) {
        if (i() || j())
            operator++();
        else
            finish();
    }

    template <class I, class J>
    forceinline void
    Append<I, J>::init(I& i0, J& j0) {
        i = i0;
        j = j0;
        if (i() || j())
            operator++();
        else
            finish();
    }

    /*
     * Nary Append
     *
     */

    template <class I>
    forceinline void
    NaryAppend<I>::skip_empty() {
        while (active < n) {
            c = r[active];
            if (c())
                return;
            active++;
        }
    }

    template <class I>
    inline void
    NaryAppend<I>::operator++() {
        if (active >= n) {
            finish();
            return;
        }
        mi = c.min();
        ma = c.max();
        ++c;
        while (true) {
            if (!c()) {
                active++;
                skip_empty();
                if (active >= n)
                    return;
            }
            if (c.min() != ma + 1)
                return;
            ma = c.max();
            ++c;
        }
    }

    template <class I>
    inline NaryAppend<I>::NaryAppend(I* r0, int n0) : r(r0), n(n0), active(0) {
        skip_empty();
        operator++();
    }

    template <class I>
    inline void
    NaryAppend<I>::init(I* r0, int n0) {
        r = r0;
        n = n0;
        active = 0;
        skip_empty();
        operator++();
    }

} // namespace Gecode::Iter::Ranges

// STATISTICS: iter-any
