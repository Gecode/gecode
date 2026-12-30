/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Contributing authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2002
 *     Guido Tack, 2004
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

#include <cmath>

namespace Gecode::Int {

    class IntVarImp;
    class BoolVarImp;

    /**
     * \brief Integer delta information for advisors
     *
     * Note that the same delta information is used for both
     * integer and Boolean variables and views.
     */
    class IntDelta : public Delta {
        friend class IntVarImp;
        friend class BoolVarImp;

    private:
        int _min; ///< Smallest value just pruned
        int _max; ///< Largest value just pruned
    public:
        /// Create integer delta as providing no information
        IntDelta();
        /// Create integer delta with \a min and \a max
        IntDelta(int min, int max);
        /// Create integer delta with \a min
        IntDelta(int min);

    private:
        /// Return minimum
        int min() const;
        /// Return maximum
        int max() const;
        /// Return width
        unsigned int width() const;
        /// Test whether any domain change has happened
        bool any() const;
    };

} // namespace Gecode::Int

#include <gecode/int/var-imp/delta.hpp>

namespace Gecode::Int {

    class IntVarImpFwd;
    class IntVarImpBwd;

    /**
     * \brief Inline fixed-width bitset for small integer domains
     *
     * Offsets are zero-based relative to \a IntVarImp::_base.
     */
    struct InlineBits {
        /// Number of 64-bit words in the inline bitset
        static constexpr unsigned int words = 2U;
        /// Number of addressable bit offsets
        static constexpr unsigned int bits = 64U * words;
        /// Bit storage
        std::uint64_t w[words];

        /// Return bitset with offsets in [\a lo, \a hi] set
        static InlineBits interval(unsigned int lo, unsigned int hi);
        /// Return bitset with those offsets in [\a lo, \a hi] set that exist
        static InlineBits clipped(long long int lo, long long int hi);
        /// Test whether offset \a o is set
        bool test(unsigned int o) const;
        /// Set offset \a o
        void set(unsigned int o);
        /// Clear offset \a o
        void clear(unsigned int o);
        /// Set offsets in [\a lo, \a hi]
        void set_range(unsigned int lo, unsigned int hi);
        /// Clear all offsets strictly below \a o
        void clear_below(unsigned int o);
        /// Clear all offsets strictly above \a o
        void clear_above(unsigned int o);
        /// Test whether no bit is set
        bool empty() const;
        /// Count number of set bits
        unsigned int count() const;
        /// Lowest set offset (requires non-empty)
        unsigned int first() const;
        /// Highest set offset (requires non-empty)
        unsigned int last() const;
        /// Smallest set offset >= \a o, or \a bits if none
        unsigned int next_set(unsigned int o) const;
        /// Largest set offset <= \a o, or \a bits if none
        unsigned int prev_set(unsigned int o) const;
        /// Test bitwise equality
        bool operator==(const InlineBits& b) const;
        /// Bitwise intersection
        InlineBits operator&(const InlineBits& b) const;
        /// Bitwise union
        InlineBits operator|(const InlineBits& b) const;
        /// Bitwise complement
        InlineBits operator~() const;
        /// Return bitset with \a d added to all offsets, without those that no longer exist
        InlineBits shifted(long long int d) const;
    };

    /**
     * \brief Integer variable implementation
     *
     * The mode is a function of the domain alone:
     * - \b bounds: \a _holes == 0; complete domain is [\a _min, \a _max].
     * - \b bits:   \a _holes > 0 and width <= \a inline_span; stored in
     *              \a _base and \a _w.
     * - \b ranges: \a _holes > 0 and width > \a inline_span; stored in
     *              \a _r with \a _lead free slots before \a _r.first.
     *
     * Within a mode, \a _base, \a _lead, and \a _r.cap depend on the update
     * history.
     *
     * \ingroup Other
     */
    class IntVarImp : public IntVarImpBase {
        friend class IntVarImpFwd;
        friend class IntVarImpBwd;
        friend class IntVarImpValues;

    protected:
        /// Maximum domain width admitted to inline bitset mode
        static constexpr unsigned int inline_span = InlineBits::bits;
        /// Free slots a clone keeps after its ranges, so a split need not grow
        static constexpr unsigned int clone_slack = 2U;

        /**
         * \brief Range (interval) of values in the domain
         */
        struct RangePair {
            int min;
            int max;
            RangePair();
            RangePair(int min0, int max0);
            unsigned int width() const;
        };

        /**
         * \brief Ranges mode: the ranges of the domain
         *
         * There are at least two ranges, in order, disjoint and not adjacent.
         * The first starts at \a _min and the last ends at \a _max. They lie in
         * a space array that starts \a _lead slots before \a first.
         */
        struct RangeArray {
            /// First range
            RangePair* first;
            /// Number of ranges
            unsigned int n;
            /// Number of slots from \a first to the end of the array
            unsigned int cap;
        };

        class RangeEditor;
        template <class I>
        class ValuesUpTo;

        /// Compute width of range [\a min, \a max] without signed overflow
        static unsigned int range_width(int min, int max);
        /// Offset of \a v from \a base <= \a v, without signed overflow
        static unsigned int offset(int v, int base);
        /// Bitset of the \a n ranges at \a p, relative to \a base
        static InlineBits ranges_to_bits(const RangePair* p, unsigned int n, int base);

        /// Smallest value of the domain, in every mode
        int _min;
        /// Largest value of the domain, in every mode
        int _max;
        /// Number of non-members in [\a _min, \a _max]; zero iff bounds mode
        unsigned int _holes;
        union {
            /**
             * \brief Bits mode: value represented by bit 0 of \a _w
             *
             * Invariant: \a _base <= \a _min and
             * \a _max <= \a _base + \a inline_span - 1.
             */
            int _base;
            /// Ranges mode: free slots before \a _r.first in the buffer
            unsigned int _lead;
        };
        union {
            /// Bits mode: inline bitset; bits outside [\a _min, \a _max] are clear
            InlineBits _w;
            /// Ranges mode: the ranges
            RangeArray _r;
        };

        /// Test whether the domain is at most \a inline_span wide (bits or bounds mode)
        bool small() const;
        /// Allocate a pair buffer from \a home (with failpoint check)
        static RangePair* alloc_pairs(Space& home, unsigned int cap);
        /// Free a pair buffer back to \a home
        static void free_pairs(Space& home, RangePair* p, unsigned int cap);
        /// Start of the space array holding the ranges
        RangePair* array_begin() const;
        /// Number of slots in the space array holding the ranges
        unsigned int array_cap() const;
        /// Free the space array holding the ranges
        void free_ranges(Space& home);
        /// Hold the ranges in the first \a n of the \a cap slots at \a p
        void install_ranges(RangePair* p, unsigned int n, unsigned int cap);
        /// Drop the first \a k ranges without moving the others
        void drop_front(unsigned int k);
        /// Remove [\a rmin, \a rmax] from the interior of a bounds domain wider than \a inline_span
        void split_bounds(Space& home, int rmin, int rmax);
        /// Split ranges-mode entry \a k into [old_min, \a lo_max] and [\a hi_min, old_max]
        void split_range_at(Space& home, unsigned int k, int lo_max, int hi_min);
        /// Return the value of bit 0 when a small domain is a bitset
        int small_base() const;
        /// Return current small domain as an InlineBits relative to small_base()
        InlineBits small_domain() const;
        /// Restrict a small domain to the values in \a keep, relative to small_base()
        GECODE_INT_EXPORT ModEvent small_tell(Space& home, InlineBits keep);
        /// Replace the domain by the result ranges built by \a e
        GECODE_INT_EXPORT ModEvent commit_edit(Space& home, RangeEditor& e);
        /// Hold the result ranges of \a e, at least two, in a space array
        void install_edit(Space& home, RangeEditor& e);
        /// Replace domain by a single interval [\a nmin, \a nmax] (subset)
        GECODE_INT_EXPORT ModEvent set_bounds(Space& home, int nmin, int nmax);
        /// Remove [\a rmin, \a rmax], which overlaps [\a _min, \a _max]
        ModEvent minus_range(Space& home, int rmin, int rmax);
        /// Remove [\a rmin, \a rmax], where \a _min < \a rmin <= \a rmax < \a _max
        GECODE_INT_EXPORT ModEvent minus_interior(Space& home, int rmin, int rmax);
        /// Remove \a n from a ranges-mode domain, or from the interior of a bounds domain wider than \a inline_span
        ModEvent nq_ranges(Space& home, int n);
        /// Restrict a ranges-mode domain to values at most \a n (\a _min <= \a n < \a _max)
        ModEvent lq_ranges(Space& home, int n);
        /// Restrict a ranges-mode domain to values at least \a n (\a _min < \a n <= \a _max)
        ModEvent gq_ranges(Space& home, int n);
        /// Notify that pruning [\a lo, \a hi] from a ranges-mode domain changed a bound
        ModEvent trimmed_ranges(Space& home, int lo, int hi);
        /// Do the same for a domain that is now a single range or at most \a inline_span wide, and leave ranges mode
        ModEvent leave_ranges(Space& home, int lo, int hi);
        /**
         * \name Notification after pruning [\a lo, \a hi]
         *
         * An empty interval means that arbitrary values were pruned. These are
         * functions of their own, so that a tell ends with a tail call and saves
         * no registers for the notification.
         */
        //@{
        /// Notify that a bound has changed
        ModEvent bounds_pruned(Space& home, int lo = 1, int hi = 0);
        /// Notify that only values between the bounds have been removed
        ModEvent interior_pruned(Space& home, int lo = 1, int hi = 0);
        /// Notify the observers of values between the bounds
        ModEvent notify_interior(Space& home, int lo, int hi);
        //@}

        /// Build bitmask from range iterator clipped to [\a _min, \a _max]
        template <class I>
        InlineBits mask_r(I& i, int base) const;
        /// Build bitmask from value iterator clipped to [\a _min, \a _max]
        template <class I>
        InlineBits mask_v(I& i, int base) const;

        /**
         * \name Tells on domains wider than \a inline_span
         *
         * Value iterator tells use these on the runs of consecutive values.
         */
        //@{
        /// Replace the domain by the ranges of \a i
        template <class I>
        ModEvent narrow_r_large(Space& home, I& i, bool depends);
        /// Intersect the domain with the ranges of \a i
        template <class I>
        ModEvent inter_r_large(Space& home, I& i);
        /// Remove [\a rmin, \a rmax] and then the ranges of \a i
        template <class I>
        ModEvent minus_r_large(Space& home, I& i, int rmin, int rmax, bool depends);
        //@}

        /// Constructor for cloning \a x
        IntVarImp(Space& home, IntVarImp& x);

    public:
        /// Initialize with range domain
        IntVarImp(Space& home, int min, int max);
        /// Initialize with domain specified by \a d
        IntVarImp(Space& home, const IntSet& d);

        /// \name Value access
        //@{
        /// Return minimum of domain
        int min() const;
        /// Return maximum of domain
        int max() const;
        /// Return assigned value (only if assigned)
        int val() const;
        /// Return median of domain (greatest element not greater than the median)
        GECODE_INT_EXPORT int med() const;

        /// Return size (cardinality) of domain
        unsigned int size() const;
        /// Return width of domain (distance between maximum and minimum)
        unsigned int width() const;
        /// Return regret of domain minimum (distance to next larger value)
        unsigned int regret_min() const;
        /// Return regret of domain maximum (distance to next smaller value)
        unsigned int regret_max() const;
        //@}

    private:
        /// Test whether \a n is contained in a ranges-mode domain
        GECODE_INT_EXPORT bool in_full(int n) const;

    public:
        /// \name Domain tests
        //@{
        /// Test whether domain is a range
        bool range() const;
        /// Test whether variable is assigned
        bool assigned() const;

        /// Test whether \a n is contained in domain
        bool in(int n) const;
        /// Test whether \a n is contained in domain
        bool in(long long int n) const;
        /// Return values as offsets from \a base (see Gecode::Int::domain_bits)
        InlineBits domain_bits(long long int base) const;
        //@}

    private:
        /// \name Domain update by value (full domain)
        //@{
        /// Restrict domain values to be less or equal than \a n
        GECODE_INT_EXPORT ModEvent lq_full(Space& home, int n);
        /// Restrict domain values to be greater or equal than \a n
        GECODE_INT_EXPORT ModEvent gq_full(Space& home, int n);
        /// Restrict domain values to be equal to \a n
        GECODE_INT_EXPORT ModEvent eq_full(Space& home, int n);
        /// Restrict domain values to be different from \a n
        GECODE_INT_EXPORT ModEvent nq_full(Space& home, int n);
        //@}
    public:
        /// \name Domain update by value
        //@{
        /// Restrict domain values to be less or equal than \a n
        ModEvent lq(Space& home, int n);
        /// Restrict domain values to be less or equal than \a n
        ModEvent lq(Space& home, long long int n);

        /// Restrict domain values to be greater or equal than \a n
        ModEvent gq(Space& home, int n);
        /// Restrict domain values to be greater or equal than \a n
        ModEvent gq(Space& home, long long int n);

        /// Restrict domain values to be different from \a n
        ModEvent nq(Space& home, int n);
        /// Restrict domain values to be different from \a n
        ModEvent nq(Space& home, long long int n);

        /// Restrict domain values to be equal to \a n
        ModEvent eq(Space& home, int n);
        /// Restrict domain values to be equal to \a n
        ModEvent eq(Space& home, long long int n);
        //@}

        /**
         * \name Domain update by iterator
         *
         * Variable domains can be both updated by range and value iterators.
         * Value iterators do not need to be strict in that the same value
         * is allowed to occur more than once in the iterated sequence.
         *
         * The argument \a depends must be true if the iterator passed as
         * argument depends on the variable implementation on which the
         * operation is invoked. In this case, the variable implementation
         * is only updated after the operation has finished reading the
         * iterator. Otherwise, the domain buffer may be updated in place
         * while following the iterator. The intersection operations ignore
         * \a depends and always finish reading the iterator first. How far
         * the iterator has advanced afterwards is unspecified.
         *
         */
        //@{
        /// Replace domain by ranges described by \a i (subset of domain)
        template <class I>
        ModEvent narrow_r(Space& home, I& i, bool depends = true);
        /// Intersect domain with ranges described by \a i
        template <class I>
        ModEvent inter_r(Space& home, I& i, bool depends = true);
        /// Remove from domain the ranges described by \a i
        template <class I>
        ModEvent minus_r(Space& home, I& i, bool depends = true);
        /// Replace domain by values described by \a i (subset of domain)
        template <class I>
        ModEvent narrow_v(Space& home, I& i, bool depends = true);
        /// Intersect domain with values described by \a i
        template <class I>
        ModEvent inter_v(Space& home, I& i, bool depends = true);
        /// Remove from domain the values described by \a i
        template <class I>
        ModEvent minus_v(Space& home, I& i, bool depends = true);
        //@}

        /// \name Dependencies
        //@{
        /**
         * \brief Subscribe propagator \a p with propagation condition \a pc to variable
         *
         * In case \a schedule is false, the propagator is just subscribed but
         * not scheduled for execution (this must be used when creating
         * subscriptions during propagation).
         *
         */
        GECODE_INT_EXPORT void subscribe(Space& home, Propagator& p, PropCond pc, bool schedule = true);
        /// Re-schedule propagator \a p
        GECODE_INT_EXPORT void reschedule(Space& home, Propagator& p, PropCond pc);
        /** \brief Subscribe advisor \a a to variable
         *
         * The advisor \a a is only subscribed if \a assigned is false.
         *
         * If \a fail is true, the advisor \a a is also run when a variable
         * operation triggers failure. This feature is undocumented.
         *
         */
        GECODE_INT_EXPORT void subscribe(Space& home, Advisor& a, bool fail);
        //@}

        /// \name Variable implementation-dependent propagator support
        //@{
        /// Translate modification event \a me to modification event delta for view
        static ModEventDelta med(ModEvent me);
        //@}

    private:
        /// Return copy of not-yet copied variable
        GECODE_INT_EXPORT IntVarImp* perform_copy(Space& home);

    public:
        /// \name Cloning
        //@{
        /// Return copy of this variable
        IntVarImp* copy(Space& home);
        //@}

        /// \name Delta information for advisors
        //@{
        /// Return minimum value just pruned
        static int min(const Delta& d);
        /// Return maximum value just pruned
        static int max(const Delta& d);
        /// Return width of values just pruned
        static unsigned int width(const Delta& d);
        /// Test whether arbitrary values got pruned
        static bool any(const Delta& d);
        //@}
    };

#if !defined(GECODE_HAS_CBS) && (SIZE_MAX > 0xffffffffULL)
    static_assert(sizeof(IntVarImp) == 64U, "IntVarImp must stay 64 bytes on 64-bit without CBS");
#endif

    /// Range iterator for ranges of integer variable implementation
    class IntVarImpFwd {
    private:
        int _min;
        int _max;
        /// Value of bit 0 of \a _b.cur in bits mode; initialized so copies are defined
        int _base = 0;
        enum class Kind : unsigned char { Ranges, Bits } _kind;
        union {
            struct {
                const IntVarImp::RangePair* p;
                unsigned int left;
            } _r;
            struct {
                std::uint64_t cur;
                std::uint64_t next;
            } _b;
        };
        /// Extract the lowest contiguous 1-run from non-zero \a m at \a base
        void extract_bits(std::uint64_t m, int base);
        /// Advance to the next run in bits mode
        void next_bits();

    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        IntVarImpFwd() = default;
        /// Initialize with ranges from variable implementation \a x
        IntVarImpFwd(const IntVarImp* x);
        /// Initialize with ranges of the values with offsets \a b from \a base
        IntVarImpFwd(const InlineBits& b, int base);
        /// Initialize with ranges from variable implementation \a x
        void init(const IntVarImp* x);
        //@}

        /// \name Iteration control
        //@{
        /// Test whether iterator is still at a range or done
        bool operator()() const;
        /// Move iterator to next range (if possible)
        void operator++();
        //@}

        /// \name Range access
        //@{
        /// Return smallest value of range
        int min() const;
        /// Return largest value of range
        int max() const;
        /// Return width of range (distance between minimum and maximum)
        unsigned int width() const;
        //@}
    };

    /**
     * \brief Backward iterator for ranges of integer variable implementations
     *
     * Note that this iterator is not a range iterator as the ranges
     * are not iterated in increasing but in decreasing order.
     */
    class IntVarImpBwd {
    private:
        int _min;
        int _max;
        /// Value of bit 0 of \a _b.cur in bits mode; initialized so copies are defined
        int _base = 0;
        enum class Kind : unsigned char { Ranges, Bits } _kind;
        union {
            struct {
                /// One past the next pair to read, so it never precedes the array
                const IntVarImp::RangePair* p;
                unsigned int left;
            } _r;
            struct {
                std::uint64_t cur;
                std::uint64_t next;
            } _b;
        };
        /// Extract the highest contiguous 1-run from non-zero \a m at \a base
        void extract_bits(std::uint64_t m, int base);
        /// Advance to the previous run in bits mode
        void prev_bits();

    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        IntVarImpBwd() = default;
        /// Initialize with ranges from variable implementation \a x
        IntVarImpBwd(const IntVarImp* x);
        /// Initialize with ranges from variable implementation \a x
        void init(const IntVarImp* x);
        //@}

        /// \name Iteration control
        //@{
        /// Test whether iterator is still at a range or done
        bool operator()() const;
        /// Move iterator to previous range (if possible)
        void operator++();
        //@}

        /// \name Range access
        //@{
        /// Return smallest value of range
        int min() const;
        /// Return largest value of range
        int max() const;
        /// Return width of range (distance between minimum and maximum)
        unsigned int width() const;
        //@}
    };

    /// Value iterator for integer variable implementations
    class IntVarImpValues {
    private:
        /// Current value; the iterator is done when it exceeds \a _limit
        int _v;
        /// Last value of the current range, or \a _v in bits mode
        int _limit;
        /// Value of bit 0 of \a _b.cur in bits mode
        int _base;
        union {
            struct {
                const IntVarImp::RangePair* p;
                unsigned int left;
            } _r;
            struct {
                std::uint64_t cur;
                std::uint64_t next;
            } _b;
        };
        enum class Kind : unsigned char { Ranges, Bits } _kind;
        /// Move to the next member in bits mode
        void next_bit();

    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        IntVarImpValues() = default;
        /// Initialize with values from variable implementation \a x
        IntVarImpValues(const IntVarImp* x);
        /// Initialize with values from variable implementation \a x
        void init(const IntVarImp* x);
        //@}

        /// \name Iteration control
        //@{
        /// Test whether iterator is still at a value or done
        bool operator()() const;
        /// Move iterator to next value (if possible)
        void operator++();
        //@}

        /// \name Value access
        //@{
        /// Return current value
        int val() const;
        //@}
    };

} // namespace Gecode::Int

#include <gecode/int/var-imp/int.hpp>

namespace Gecode {

    class IntVar;
    class BoolVar;
} // namespace Gecode

namespace Gecode::Int {

    /// Type for status of a Boolean variable
    using BoolStatus = unsigned int;

    /**
     * \brief Boolean variable implementation
     *
     * \ingroup Other
     */
    class BoolVarImp : public BoolVarImpBase {
        friend class ::Gecode::BoolVar;

    private:
        /**
         * \brief Domain information
         *
         * - The bit at position 0 corresponds to the minimum
         * - The bit at position 1 corresponds to the maximum
         * - Interpreted as an unsigned, that is: 0 represents
         *   a variable assigned to 0, 3 represents a variable
         *   assigned to 1, and 2 represents an unassigned variable.
         * - No other values are possible.
         */

        GECODE_INT_EXPORT static BoolVarImp s_one;
        GECODE_INT_EXPORT static BoolVarImp s_zero;

        /// Constructor for cloning \a x
        BoolVarImp(Space& home, BoolVarImp& x);
        /// Initialize static instance assigned to \a n
        BoolVarImp(int n);

    public:
        /// Initialize with range domain
        BoolVarImp(Space& home, int min, int max);

        /// \name Domain status access
        //@{
        /// How many bits does the status have
        static const int status_bits = 2;
        /// Status of domain assigned to zero
        static const BoolStatus zero_status = 0;
        /// Status of domain assigned to one
        static const BoolStatus one_status = 3;
        /// Status of domain not yet assigned
        static const BoolStatus unassigned_status = 2;
        /// Return current domain status
        BoolStatus status() const;
        //@}

        /// \name Value access
        //@{
        /// Return minimum of domain
        int min() const;
        /// Return maximum of domain
        int max() const;
        /// Return assigned value (only if assigned)
        int val() const;
        /// Return median of domain (greatest element not greater than the median)
        int med() const;

        /// Return size (cardinality) of domain
        unsigned int size() const;
        /// Return width of domain (distance between maximum and minimum)
        unsigned int width() const;
        /// Return regret of domain minimum (distance to next larger value)
        unsigned int regret_min() const;
        /// Return regret of domain maximum (distance to next smaller value)
        unsigned int regret_max() const;
        //@}

        /// \name Boolean domain tests
        //@{
        /// Test whether variable is assigned to zero
        bool zero() const;
        /// Test whether variable is assigned to one
        bool one() const;
        /// Test whether variable is not yet assigned
        bool none() const;
        //@}

        /// \name Domain tests
        //@{
        /// Test whether domain is a range
        bool range() const;
        /// Test whether variable is assigned
        bool assigned() const;

        /// Test whether \a n is contained in domain
        bool in(int n) const;
        /// Test whether \a n is contained in domain
        bool in(long long int n) const;
        //@}

        /// \name Domain update by value
        //@{
        /// Restrict domain values to be less or equal than \a n
        ModEvent lq(Space& home, int n);
        /// Restrict domain values to be less or equal than \a n
        ModEvent lq(Space& home, long long int n);

        /// Restrict domain values to be greater or equal than \a n
        ModEvent gq(Space& home, int n);
        /// Restrict domain values to be greater or equal than \a n
        ModEvent gq(Space& home, long long int n);

        /// Restrict domain values to be different from \a n
        ModEvent nq(Space& home, int n);
        /// Restrict domain values to be different from \a n
        ModEvent nq(Space& home, long long int n);

        /// Restrict domain values to be equal to \a n
        ModEvent eq(Space& home, int n);
        /// Restrict domain values to be equal to \a n
        ModEvent eq(Space& home, long long int n);
        //@}

        /**
         * \name Domain update by iterator
         *
         * Variable domains can be both updated by range and value iterators.
         * Value iterators do not need to be strict in that the same value
         * is allowed to occur more than once in the iterated sequence.
         *
         * The argument \a depends must be true, if the iterator
         * passed as argument depends on the variable implementation
         * on which the operation is invoked. In this case, the variable
         * implementation is only updated after the operation has finished
         * reading the iterator. Otherwise, the domain might be updated
         * concurrently while following the iterator. How far the iterator has
         * advanced afterwards is unspecified.
         *
         */
        //@{
        /// Replace domain by ranges described by \a i
        template <class I>
        ModEvent narrow_r(Space& home, I& i, bool depends = true);
        /// Intersect domain with ranges described by \a i
        template <class I>
        ModEvent inter_r(Space& home, I& i, bool depends = true);
        /// Remove from domain the ranges described by \a i
        template <class I>
        ModEvent minus_r(Space& home, I& i, bool depends = true);
        /// Replace domain by values described by \a i
        template <class I>
        ModEvent narrow_v(Space& home, I& i, bool depends = true);
        /// Intersect domain with values described by \a i
        template <class I>
        ModEvent inter_v(Space& home, I& i, bool depends = true);
        /// Remove from domain the values described by \a i
        template <class I>
        ModEvent minus_v(Space& home, I& i, bool depends = true);
        //@}

        /// \name Boolean update operations
        //@{
        /// Assign variable to zero
        ModEvent zero(Space& home);
        /// Assign variable to one
        ModEvent one(Space& home);
        /// Assign unassigned variable to zero
        GECODE_INT_EXPORT ModEvent zero_none(Space& home);
        /// Assign unassigned variable to one
        GECODE_INT_EXPORT ModEvent one_none(Space& home);
        //@}

        /// \name Dependencies
        //@{
        /**
         * \brief Subscribe propagator \a p to variable with propagation condition \a pc
         *
         * In case \a schedule is false, the propagator is just subscribed but
         * not scheduled for execution (this must be used when creating
         * subscriptions during propagation).
         *
         * The propagation condition \a pc can be a propagation condition
         * for integer variables, which will be mapped to PC_BOOL_VAL.
         */
        GECODE_INT_EXPORT void subscribe(Space& home, Propagator& p, PropCond pc, bool schedule = true);
        /**
         * \brief Cancel subscription of propagator \a p with propagation condition \a pc
         *
         * The propagation condition \a pc can be a propagation condition
         * for integer variables, which will be mapped to PC_BOOL_VAL.
         */
        void cancel(Space& home, Propagator& p, PropCond pc);
        /** \brief Subscribe advisor \a a to variable
         *
         * The advisor \a a is only subscribed if \a assigned is false.
         *
         * If \a fail is true, the advisor \a a is also run when a variable
         * operation triggers failure. This feature is undocumented.
         *
         */
        GECODE_INT_EXPORT void subscribe(Space& home, Advisor& a, bool fail);
        /// Cancel subscription of advisor \a a
        void cancel(Space& home, Advisor& a, bool fail);
        //@}

        /// \name Variable implementation-dependent propagator support
        //@{
        /**
         * \brief Schedule propagator \a p with modification event \a me
         *
         * The modification event \a me can be a modification event for
         * integer variables, however \a me will be ignored if it is not
         * ME_INT_VAL (or ME_BOOL_VAL).
         */
        static void schedule(Space& home, Propagator& p, ModEvent me);
        /// Re-schedule propagator \a p
        GECODE_INT_EXPORT void reschedule(Space& home, Propagator& p, PropCond pc);
        /// Translate modification event \a me to modification event delta for view
        static ModEventDelta med(ModEvent me);
        //@}

        /// \name Support for delta information for advisors
        //@{
        /// Return modification event
        static ModEvent modevent(const Delta& d);
        /// Return minimum value just pruned
        static int min(const Delta& d);
        /// Return maximum value just pruned
        static int max(const Delta& d);
        /// Return width of values just pruned
        static unsigned int width(const Delta& d);
        /// Test whether arbitrary values got pruned
        static bool any(const Delta& d);
        /// Test whether a variable has been assigned to zero
        static bool zero(const Delta& d);
        /// Test whether a variable has been assigned to one
        static bool one(const Delta& d);
        //@}

        /// \name Cloning
        //@{
        /// Return copy of this variable
        BoolVarImp* copy(Space& home);
        //@}
    };

} // namespace Gecode::Int

#include <gecode/int/var-imp/bool.hpp>

// STATISTICS: int-var
