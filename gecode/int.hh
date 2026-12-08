/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *     Guido Tack <tack@gecode.dev>
 *
 *  Contributing authors:
 *     Stefano Gualandi <stefano.gualandi@gmail.com>
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *     David Rijsman <David.Rijsman@quintiq.com>
 *     Samuel Gagnon <samuel.gagnon92@gmail.com>
 *
 *  Copyright:
 *     Stefano Gualandi, 2013
 *     Mikael Zayenz Lagerkvist, 2006, 2026
 *     David Rijsman, 2009
 *     Christian Schulte, 2002
 *     Guido Tack, 2004
 *     Samuel Gagnon, 2018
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

#ifndef GECODE_INT_HH
#define GECODE_INT_HH

#include <climits>
#include <cfloat>

#ifdef GECODE_HAS_FAULT_INJECTION
#include <atomic>
#endif

#include <iostream>
#include <vector>
#include <unordered_map>
#include <unordered_set>
#include <functional>
#include <utility>
#include <initializer_list>

#include <gecode/kernel.hh>
#include <gecode/search.hh>
#include <gecode/iter.hh>

/*
 * Configure linking
 *
 */
#if !defined(GECODE_STATIC_LIBS) && (defined(__CYGWIN__) || defined(__MINGW32__) || defined(_MSC_VER))

#ifdef GECODE_BUILD_INT
#define GECODE_INT_EXPORT __declspec(dllexport)
#else
#define GECODE_INT_EXPORT __declspec(dllimport)
#endif

#else

#ifdef GECODE_GCC_HAS_CLASS_VISIBILITY
#define GECODE_INT_EXPORT __attribute__((visibility("default")))
#else
#define GECODE_INT_EXPORT
#endif

#endif

/**
 * \namespace Gecode::Int
 * \brief Finite domain integers
 *
 * The Gecode::Int namespace contains all functionality required
 * to program propagators and branchers for finite domain integers.
 * In addition, all propagators and branchers for finite domain
 * integers provided by %Gecode are contained as nested namespaces.
 *
 */

#include <gecode/int/exception.hpp>

/**
 * \brief Numerical limits for integer variables
 *
 * The integer limits are chosen such changing the sign is always possible
 * without overflow.
 * \ingroup TaskModelIntVars
 */
namespace Gecode::Int::Limits {
    /// Largest allowed integer value
    const int max = INT_MAX - 1;
    /// Smallest allowed integer value
    const int min = -max;
    /// Infinity for integers
    const int infinity = max + 1;
    /// Largest allowed long long integer value
    const long long int llmax = LLONG_MAX - 1;
    /// Smallest allowed long long integer value
    const long long int llmin = -llmax;
    /// Infinity for long long integers
    const long long int llinfinity = llmax + 1;
    /// Return whether \a n is in range
    bool valid(int n);
    /// Return whether \a n is in range
    bool valid(long long int n);
    /// Check whether \a n is in range, otherwise throw out of limits with information \a l
    void check(int n, const char* l);
    /// Check whether \a n is in range, otherwise throw out of limits with information \a l
    void check(long long int n, const char* l);
    /// Check whether \a n is in range and strictly positive, otherwise throw out of limits with information \a l
    void positive(int n, const char* l);
    /// Check whether \a n is in range and strictly positive, otherwise throw out of limits with information \a l
    void positive(long long int n, const char* l);
    /// Check whether \a n is in range and nonnegative, otherwise throw out of limits with information \a l
    void nonnegative(int n, const char* l);
    /// Check whether \a n is in integer range and nonnegative, otherwise throw out of limits exception with information \a l
    void nonnegative(long long int n, const char* l);
    /// Check whether adding \a n and \a m would overflow
    bool overflow_add(int n, int m);
    /// Check whether adding \a n and \a m would overflow
    bool overflow_add(long long int n, long long int m);
    /// Check whether subtracting \a m from \a n would overflow
    bool overflow_sub(int n, int m);
    /// Check whether subtracting \a m from \a n would overflow
    bool overflow_sub(long long int n, long long int m);
    /// Check whether multiplying \a n and \a m would overflow
    bool overflow_mul(int n, int m);
    /// Check whether multiplying \a n and \a m would overflow
    bool overflow_mul(long long int n, long long int m);
} // namespace Gecode::Int::Limits

#include <gecode/int/limits.hpp>

namespace Gecode {

    class IntSetRanges;

    template <class I>
    class IntSetInit;

    /**
     * \brief Integer sets
     *
     * Integer sets are the means to specify arbitrary sets
     * of integers to be used as domains for integer variables.
     * \ingroup TaskModelIntVars TaskModelSetVars
     */
    class IntSet : public SharedHandle {
        friend class IntSetRanges;
        template <class I>
        friend class IntSetInit;

    private:
        /// %Range (intervals) of integers
        class Range {
        public:
            int min, max;
        };
        class IntSetObject : public SharedHandle::Object {
        public:
            /// Size of set
            unsigned int size;
            /// Number of ranges
            int n;
            /// Array of ranges
            Range* r;
#ifdef GECODE_HAS_FAULT_INJECTION
            /// Number of live objects for fault-injection tests
            static std::atomic<int> fault_live_objects;
            /// Memory management for fault-injection accounting
            static void* operator new(size_t s);
            /// Memory management for fault-injection accounting
            static void operator delete(void* p);
#endif
            /// Allocate object with \a m elements
            GECODE_INT_EXPORT static IntSetObject* allocate(int m);
            /// Check whether \a n is included in the set
            GECODE_INT_EXPORT bool in(int n) const;
            /// Perform equality test on ranges
            GECODE_INT_EXPORT bool equal(const IntSetObject& so) const;
            /// Delete object
            GECODE_INT_EXPORT ~IntSetObject() override;
        };
        /// Sort ranges according to increasing minimum
        class MinInc;
        /// Normalize the first \a n elements of \a r
        GECODE_INT_EXPORT void normalize(Range* r, int n);
        /// Initialize as range with minimum \a n and maximum \a m
        GECODE_INT_EXPORT void init(int n, int m);
        /// Initialize with \a n integers from array \a r
        GECODE_INT_EXPORT void init(const int r[], int n);
        /// Initialize with \a n ranges from array \a r
        GECODE_INT_EXPORT void init(const int r[][2], int n);

    public:
#ifdef GECODE_HAS_FAULT_INJECTION
        /// Reset live object accounting for fault-injection tests
        GECODE_INT_EXPORT static void fault_reset_allocations();
        /// Return live object accounting for fault-injection tests
        GECODE_INT_EXPORT static int fault_live_allocations();
#endif
        /// \name Constructors and initialization
        //@{
        /// Initialize as empty set
        IntSet() = default;
        /** \brief Initialize as range with minimum \a n and maximum \a m
         *
         * Note that the set is empty if \a n is larger than \a m
         */
        explicit IntSet(int n, int m);
        /// Initialize with \a n integers from array \a r
        explicit IntSet(const int r[], int n);
        /** \brief Initialize with \a n ranges from array \a r
         *
         * For position \a i in the array \a r, the minimum is \a r[\a i][0]
         * and the maximum is \a r[\a i][1].
         */
        explicit IntSet(const int r[][2], int n);
        /// Initialize with range iterator \a i
        template <class I>
        explicit IntSet(I& i);
        /// Initialize with range iterator \a i
        template <class I>
        explicit IntSet(const I& i);
        /// Initialize with integers from list \a r
        GECODE_INT_EXPORT
        explicit IntSet(std::initializer_list<int> r);
        /** \brief Initialize with ranges from vector \a r
         *
         * The minimum is the first element and the maximum is the
         * second element.
         */
        GECODE_INT_EXPORT
        explicit IntSet(std::initializer_list<std::pair<int, int>> r);
        //@}

        /// \name Range access
        //@{
        /// Return number of ranges of the specification
        int ranges() const;
        /// Return minimum of range at position \a i
        int min(int i) const;
        /// Return maximum of range at position \a i
        int max(int i) const;
        /// Return width of range at position \a i
        unsigned int width(int i) const;
        //@}

        /// \name Entire set access
        //@{
        /// Return whether \a n is included in the set
        bool in(int n) const;
        /// Return size (cardinality) of set
        unsigned int size() const;
        /// Return width of set (distance between maximum and minimum)
        unsigned int width() const;
        /// Return minimum of entire set
        int min() const;
        /// Return maximum of entire set
        int max() const;
        //@}

        /// \name Equality tests
        //@{
        /// Return whether \a s is equal
        bool operator==(const IntSet& s) const;
        //@}

        /// \name Predefined value
        //@{
        /// Empty set
        GECODE_INT_EXPORT static const IntSet empty;
        //@}
    };

    /**
     * \brief Range iterator for integer sets
     *
     * \ingroup TaskModelIntVars TaskModelSetVars
     */
    class IntSetRanges {
    private:
        /// Current range
        const IntSet::Range* i;
        /// End range
        const IntSet::Range* e;

    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        IntSetRanges() = default;
        /// Initialize with ranges for set \a s
        IntSetRanges(const IntSet& s);
        /// Initialize with ranges for set \a s
        void init(const IntSet& s);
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
     * \brief Value iterator for integer sets
     *
     * \ingroup TaskModelIntVars TaskModelSetVars
     */
    class IntSetValues : public Iter::Ranges::ToValues<IntSetRanges> {
    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        IntSetValues() = default;
        /// Initialize with values for \a s
        IntSetValues(const IntSet& s);
        /// Initialize with values for \a s
        void init(const IntSet& s);
        //@}
    };

    /**
     * \brief Print integer set \a s
     * \relates Gecode::IntSet
     */
    template <class Char, class Traits>
    std::basic_ostream<Char, Traits>& operator<<(std::basic_ostream<Char, Traits>& os, const IntSet& s);

} // namespace Gecode

#include <gecode/int/int-set-1.hpp>

#include <gecode/int/var-imp.hpp>

namespace Gecode {

    namespace Int {
        class IntView;
    }

    /**
     * \brief Integer variables
     *
     * \ingroup TaskModelIntVars
     */
    class IntVar : public VarImpVar<Int::IntVarImp> {
        friend class IntVarArray;
        friend class IntVarArgs;

    private:
        using VarImpVar<Int::IntVarImp>::x;
        /**
         * \brief Initialize variable with range domain
         *
         * The variable is created with a domain ranging from \a min
         * to \a max. No exceptions are thrown.
         */
        void _init(Space& home, int min, int max);
        /**
         * \brief Initialize variable with arbitrary domain
         *
         * The variable is created with a domain described by \a d.
         * No exceptions are thrown.
         */
        void _init(Space& home, const IntSet& d);

    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        IntVar() = default;
        /// Initialize from integer variable \a y
        IntVar(const IntVar& y) = default;
        /// Initialize from integer view \a y
        IntVar(const Int::IntView& y);
        /**
         * \brief Initialize variable with range domain
         *
         * The variable is created with a domain ranging from \a min
         * to \a max. The following exceptions might be thrown:
         *  - If \a min is greater than \a max, an exception of type
         *    Gecode::Int::VariableEmptyDomain is thrown.
         *  - If \a min or \a max exceed the limits for integers as defined
         *    in Gecode::Int::Limits, an exception of type
         *    Gecode::Int::OutOfLimits is thrown.
         */
        GECODE_INT_EXPORT IntVar(Space& home, int min, int max);
        /**
         * \brief Initialize variable with arbitrary domain
         *
         * The variable is created with a domain described by \a d.
         * The following exceptions might be thrown:
         *  - If \a d is empty, an exception of type
         *    Gecode::Int::VariableEmptyDomain is thrown.
         *  - If \a d contains values that exceed the limits for integers
         *    as defined in Gecode::Int::Limits, an exception of type
         *    Gecode::Int::OutOfLimits is thrown.
         */
        GECODE_INT_EXPORT IntVar(Space& home, const IntSet& d);
        //@}

        /// \name Value access
        //@{
        /// Return minimum of domain
        int min() const;
        /// Return maximum of domain
        int max() const;
        /// Return median of domain (greatest element not greater than the median)
        int med() const;
        /**
         * \brief Return assigned value
         *
         * Throws an exception of type Int::ValOfUnassignedVar if variable
         * is not yet assigned.
         *
         */
        int val() const;

        /// Return size (cardinality) of domain
        unsigned int size() const;
        /// Return width of domain (distance between maximum and minimum)
        unsigned int width() const;
        /// Return regret of domain minimum (distance to next larger value)
        unsigned int regret_min() const;
        /// Return regret of domain maximum (distance to next smaller value)
        unsigned int regret_max() const;
        //@}

        /// \name Domain tests
        //@{
        /// Test whether domain is a range
        bool range() const;
        /// Test whether \a n is contained in domain
        bool in(int n) const;
        //@}

        /// Assignment operator
        IntVar& operator=(const IntVar&) = default;
    };

    /**
     * \brief Print integer variable \a x
     * \relates Gecode::IntVar
     */
    template <class Char, class Traits>
    std::basic_ostream<Char, Traits>& operator<<(std::basic_ostream<Char, Traits>& os, const IntVar& x);

    /**
     * \brief %Range iterator for integer variables
     * \ingroup TaskModelIntVars
     */
    class IntVarRanges : public Int::IntVarImpFwd {
    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        IntVarRanges();
        /// Initialize with ranges for integer variable \a x
        IntVarRanges(const IntVar& x);
        /// Initialize with ranges for integer variable \a x
        void init(const IntVar& x);
        //@}
    };

    /**
     * \brief Value iterator for integer variables
     * \ingroup TaskModelIntVars
     */
    class IntVarValues : public Int::IntVarImpValues {
    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        IntVarValues() = default;
        /// Initialize with values for \a x
        IntVarValues(const IntVar& x);
        /// Initialize with values \a x
        void init(const IntVar& x);
        //@}
    };

    namespace Int {
        class BoolView;
    }

    /**
     * \brief Boolean integer variables
     *
     * \ingroup TaskModelIntVars
     */
    class BoolVar : public VarImpVar<Int::BoolVarImp> {
        friend class BoolVarArray;
        friend class BoolVarArgs;

    private:
        using VarImpVar<Int::BoolVarImp>::x;
        /**
         * \brief Initialize Boolean variable with range domain
         *
         * The variable is created with a domain ranging from \a min
         * to \a max. No exceptions are thrown.
         */
        void _init(Space& home, int min, int max);

    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        BoolVar() = default;
        /// Initialize from Boolean variable \a y
        BoolVar(const BoolVar& y) = default;
        /// Initialize from Boolean view \a y
        BoolVar(const Int::BoolView& y);
        /**
         * \brief Initialize Boolean variable with range domain
         *
         * The variable is created with a domain ranging from \a min
         * to \a max. The following exceptions might be thrown:
         *  - If \a min is greater than \a max, an exception of type
         *    Gecode::Int::VariableEmptyDomain is thrown.
         *  - If \a min is less than 0 or \a max is greater than 1,
         *    an exception of type
         *    Gecode::Int::NotZeroOne is thrown.
         */
        GECODE_INT_EXPORT BoolVar(Space& home, int min, int max);
        //@}

        /// \name Value access
        //@{
        /// Return minimum of domain
        int min() const;
        /// Return maximum of domain
        int max() const;
        /// Return median of domain (greatest element not greater than the median)
        int med() const;
        /**
         * \brief Return assigned value
         *
         * Throws an exception of type Int::ValOfUnassignedVar if variable
         * is not yet assigned.
         *
         */
        int val() const;

        /// Return size (cardinality) of domain
        unsigned int size() const;
        /// Return width of domain (distance between maximum and minimum)
        unsigned int width() const;
        /// Return regret of domain minimum (distance to next larger value)
        unsigned int regret_min() const;
        /// Return regret of domain maximum (distance to next smaller value)
        unsigned int regret_max() const;
        //@}

        /// \name Domain tests
        //@{
        /// Test whether domain is a range
        bool range() const;
        /// Test whether \a n is contained in domain
        bool in(int n) const;
        //@}

        /// \name Boolean domain tests
        //@{
        /// Test whether domain is zero
        bool zero() const;
        /// Test whether domain is one
        bool one() const;
        /// Test whether domain is neither zero nor one
        bool none() const;
        //@}

        /// Assignment operator
        BoolVar& operator=(const BoolVar&) = default;
    };

    /**
     * \brief Print Boolean variable \a x
     * \relates Gecode::BoolVar
     */
    template <class Char, class Traits>
    std::basic_ostream<Char, Traits>& operator<<(std::basic_ostream<Char, Traits>& os, const BoolVar& x);

} // namespace Gecode

#include <gecode/int/view.hpp>
#include <gecode/int/propagator.hpp>

namespace Gecode {

    /**
     * \defgroup TaskModelIntArgs Argument arrays
     *
     * Argument arrays are just good enough for passing arguments
     * with automatic memory management.
     * \ingroup TaskModelInt
     */

    //@{
    /// Passing set arguments
    using IntSetArgs = ArgArray<IntSet>;

} // namespace Gecode

#include <gecode/int/array-traits.hpp>

namespace Gecode {

    /// Passing integer arguments
    class IntArgs : public ArgArray<int> {
    public:
        /// \name Constructors and initialization
        //@{
        /// Allocate empty array
        IntArgs();
        /// Allocate array with \a n elements
        explicit IntArgs(int n);
        /// Allocate array and copy elements from \a x
        IntArgs(const SharedArray<int>& x);
        /// Allocate array and copy elements from \a x
        IntArgs(const std::vector<int>& x);
        /// Allocate array and copy elements from \a x
        IntArgs(std::initializer_list<int> x);
        /// Allocate array and copy elements from \a first to \a last
        template <Kernel::ArgIterator InputIterator>
        IntArgs(InputIterator first, InputIterator last);
        /// Allocate array with \a n elements and initialize with elements from array \a e
        IntArgs(int n, const int* e);
        /// Initialize from primitive argument array \a a (copy elements)
        IntArgs(const ArgArray<int>& a);

        /// Allocate array with \a n elements such that for all \f$0\leq i<n: x_i=\text{start}+i\cdot\text{inc}\f$
        static IntArgs create(int n, int start, int inc = 1);
        //@}
    };

    /// \brief Passing integer variables
    class IntVarArgs : public VarArgArray<IntVar> {
    public:
        /// \name Constructors and initialization
        //@{
        /// Allocate empty array
        IntVarArgs() = default;
        /// Allocate array with \a n elements
        explicit IntVarArgs(int n);
        /// Initialize from variable argument array \a a (copy elements)
        IntVarArgs(const IntVarArgs& a) = default;
        /// Initialize from variable array \a a (copy elements)
        IntVarArgs(const VarArray<IntVar>& a);
        /// Initialize from \a a
        IntVarArgs(const std::vector<IntVar>& a);
        /// Initialize from \a a
        IntVarArgs(std::initializer_list<IntVar> a);
        /// Initialize from InputIterator \a first and \a last
        template <Kernel::ArgIterator InputIterator>
        IntVarArgs(InputIterator first, InputIterator last);
        /**
         * \brief Initialize array with \a n new variables
         *
         * The variables are created with a domain ranging from \a min
         * to \a max. The following exceptions might be thrown:
         *  - If \a min is greater than \a max, an exception of type
         *    Gecode::Int::VariableEmptyDomain is thrown.
         *  - If \a min or \a max exceed the limits for integers as defined
         *    in Gecode::Int::Limits, an exception of type
         *    Gecode::Int::OutOfLimits is thrown.
         */
        GECODE_INT_EXPORT
        IntVarArgs(Space& home, int n, int min, int max);
        /**
         * \brief Initialize array with \a n new variables
         *
         * The variables are created with a domain described by \a s.
         * The following exceptions might be thrown:
         *  - If \a s is empty, an exception of type
         *    Gecode::Int::VariableEmptyDomain is thrown.
         *  - If \a s contains values that exceed the limits for integers
         *    as defined in Gecode::Int::Limits, an exception of type
         *    Gecode::Int::OutOfLimits is thrown.
         */
        GECODE_INT_EXPORT
        IntVarArgs(Space& home, int n, const IntSet& s);
        /// Assignment operator
        IntVarArgs& operator=(const IntVarArgs&) = default;
        //@}
    };

    /** \brief Passing Boolean variables
     *
     * We could have used a simple typedef instead, but doxygen cannot
     * resolve some overloading then, leading to unusable documentation for
     * important parts of the library. As long as there is no fix for this,
     * we will keep this workaround.
     *
     */
    class BoolVarArgs : public VarArgArray<BoolVar> {
    public:
        /// \name Constructors and initialization
        //@{
        /// Allocate empty array
        BoolVarArgs() = default;
        /// Allocate array with \a n elements
        explicit BoolVarArgs(int n);
        /// Initialize from variable argument array \a a (copy elements)
        BoolVarArgs(const BoolVarArgs& a) = default;
        /// Initialize from variable array \a a (copy elements)
        BoolVarArgs(const VarArray<BoolVar>& a);
        /// Initialize from \a a
        BoolVarArgs(const std::vector<BoolVar>& a);
        /// Initialize from \a a
        BoolVarArgs(std::initializer_list<BoolVar> a);
        /// Initialize from InputIterator \a first and \a last
        template <Kernel::ArgIterator InputIterator>
        BoolVarArgs(InputIterator first, InputIterator last);
        /**
         * \brief Initialize array with \a n new variables
         *
         * The variables are created with a domain ranging from \a min
         * to \a max. The following exceptions might be thrown:
         *  - If \a min is greater than \a max, an exception of type
         *    Gecode::Int::VariableEmptyDomain is thrown.
         *  - If \a min is less than 0 or \a max is greater than 1,
         *    an exception of type
         *    Gecode::Int::NotZeroOne is thrown.
         */
        GECODE_INT_EXPORT
        BoolVarArgs(Space& home, int n, int min, int max);
        /// Assignment operator
        BoolVarArgs& operator=(const BoolVarArgs&) = default;
        //@}
    };
    //@}

    /**
     * \defgroup TaskModelIntVarArrays Variable arrays
     *
     * Variable arrays can store variables. They are typically used
     * for storing the variables being part of a solution (script). However,
     * they can also be used for temporary purposes (even though
     * memory is not reclaimed until the space it is created for
     * is deleted).
     * \ingroup TaskModelInt
     */

    /**
     * \brief Integer variable array
     * \ingroup TaskModelIntVarArrays
     */
    class IntVarArray : public VarArray<IntVar> {
    public:
        /// \name Creation and initialization
        //@{
        /// Default constructor (array of size 0)
        IntVarArray() = default;
        /// Allocate array for \a n integer variables (variables are uninitialized)
        IntVarArray(Space& home, int n);
        /// Initialize from integer variable array \a a (share elements)
        IntVarArray(const IntVarArray& a) = default;
        /// Initialize from integer variable argument array \a a (copy elements)
        IntVarArray(Space& home, const IntVarArgs& a);
        /**
         * \brief Initialize array with \a n new variables
         *
         * The variables are created with a domain ranging from \a min
         * to \a max. The following exceptions might be thrown:
         *  - If \a min is greater than \a max, an exception of type
         *    Gecode::Int::VariableEmptyDomain is thrown.
         *  - If \a min or \a max exceed the limits for integers as defined
         *    in Gecode::Int::Limits, an exception of type
         *    Gecode::Int::OutOfLimits is thrown.
         */
        GECODE_INT_EXPORT
        IntVarArray(Space& home, int n, int min, int max);
        /**
         * \brief Initialize array with \a n new variables
         *
         * The variables are created with a domain described by \a s.
         * The following exceptions might be thrown:
         *  - If \a s is empty, an exception of type
         *    Gecode::Int::VariableEmptyDomain is thrown.
         *  - If \a s contains values that exceed the limits for integers
         *    as defined in Gecode::Int::Limits, an exception of type
         *    Gecode::Int::OutOfLimits is thrown.
         */
        GECODE_INT_EXPORT
        IntVarArray(Space& home, int n, const IntSet& s);
        //@}

        /// Assignment operator
        IntVarArray& operator=(const IntVarArray&) = default;
    };

    /**
     * \brief Boolean variable array
     * \ingroup TaskModelIntVarArrays
     */
    class BoolVarArray : public VarArray<BoolVar> {
    public:
        /// \name Creation and initialization
        //@{
        /// Default constructor (array of size 0)
        BoolVarArray() = default;
        /// Allocate array for \a n Boolean variables (variables are uninitialized)
        BoolVarArray(Space& home, int n);
        /// Initialize from Boolean variable array \a a (share elements)
        BoolVarArray(const BoolVarArray& a) = default;
        /// Initialize from Boolean variable argument array \a a (copy elements)
        BoolVarArray(Space& home, const BoolVarArgs& a);
        /**
         * \brief Initialize array with \a n new variables
         *
         * The variables are created with a domain ranging from \a min
         * to \a max. The following exceptions might be thrown:
         *  - If \a min is greater than \a max, an exception of type
         *    Gecode::Int::VariableEmptyDomain is thrown.
         *  - If \a min is less than 0 or \a max is greater than 1,
         *    an exception of type
         *    Gecode::Int::NotZeroOne is thrown.
         */
        GECODE_INT_EXPORT
        BoolVarArray(Space& home, int n, int min, int max);
        //@}

        /// Assignment operator
        BoolVarArray& operator=(const BoolVarArray&) = default;
    };

    namespace Int {
        template <class Var>
        class OpenMaterialize;
    }

    template <class View>
    class OpenViewList;

    /**
     * \brief Space-local list of variables with an open length
     *
     * Append variables until the list is closed. The length() variable gives
     * the eventual length; propagation creates the positions required by its
     * minimum. known_length() counts the created positions, and operator[]
     * accesses them. get() creates positions through a requested
     * index and raises the minimum length to include it.
     *
     * Copies of a handle share the list. update() preserves this sharing
     * within each clone, with independent mutable state. Lists and appended
     * variables must be initialized and belong to the supplied space.
     *
     * OpenIntVarList and OpenBoolVarList supply variable factories. For other
     * types, pass a factory to OpenVarList<Var>. Constraint and branching
     * overloads depend on the variable type. Var must support default and copy
     * construction, assignment, assigned(), varimp(), and update().
     *
     * A list can be used in an ordinary Space:
     * \code
     * class Model : public Space {
     * public:
     *   OpenIntVarList x;
     *   Model() : x(*this,IntSet(0,2),3) {
     *     rel(*this,x.length(),IRT_GQ,1);
     *     distinct(*this,x);
     *     branch(*this,x);
     *   }
     *   Model(Model& s) : Space(s) {
     *     x.update(*this,s.x);
     *   }
     *   virtual Space* copy() {
     *     return new Model(*this);
     *   }
     * };
     * \endcode
     *
     * The open-route example (examples/open-route.cpp) introduces
     * construction, search, and printing. The common-pattern example
     * (examples/common-pattern.cpp) uses an open list for a pattern of
     * unknown length. It avoids allocating variables for the longest possible
     * pattern and marking an unused suffix with a termination symbol.
     *
     * \ingroup TaskModelInt
     */
    template <class Var>
    class OpenVarList : public LocalHandle {
        template <class View>
        friend class OpenViewList;
        friend class Int::OpenMaterialize<Var>;

    private:
        /// Space-local list implementation
        class Object;
        /// Construct a model handle for a source callback
        explicit OpenVarList(Object* source);

    public:
        /**
         * \brief Function creating the variable at position \a i in \a home
         *
         * The function object is shared between clones. It must be deterministic
         * and safe for concurrent calls. Captured data must be owned or shared
         * and must not be space-local. Returned variables must belong to \a home
         * and be initialized.
         *
         * Calls run inside Space::NoGPI. Posted propagators have space-local
         * information and zero AFC, so they do not affect AFC-based selection.
         * Identifiers and groups are available; group changes are local to the
         * space and copied on cloning. Use Space::UseGPI inside the callback for
         * postings that need global information and ordinary AFC. Nested
         * materialization enters its own NoGPI scope. Scopes restore the previous
         * setting on exit, including exceptions.
         */
        using Factory = std::function<Var(Space& home, int i)>;
        /**
         * \brief Function called after materializing position \a i
         *
         * Must be deterministic and safe for concurrent calls. Sharing, captured
         * data, and NoGPI scopes follow the Factory contract.
         * The arguments \a home and \a x refer to the current space. Both
         * materialize() and direct append() call the transition after the new
         * position is available through indexed access.
         */
        using Transition = std::function<void(Space& home, OpenVarList<Var> x, int i)>;
        /// Construct an uninitialized list
        OpenVarList() = default;
        /// Construct a list using \a create for each position
        OpenVarList(Space& home, Factory create, int max = Int::Limits::max);
        /// Construct a list using \a create and transition function \a t
        OpenVarList(Space& home, Factory create, Transition t, int max = Int::Limits::max);
        /// Update during cloning
        void update(Space& home, OpenVarList<Var>& s);
        /// Return the number of constructed positions (their values may be unassigned)
        int known_length() const;
        /// Return variable at position \a i, where 0 <= \a i < known_length()
        Var operator[](int i) const;
        /// Return the eventual-length variable
        IntVar length() const;
        /**
         * \brief Append variable \a y
         *
         * Raises the minimum length to include \a y, then calls the transition
         * if supplied (see Transition). Exceeding the maximum length fails the
         * space. Throws Int::ArgumentSame if \a y is an unassigned variable
         * already in the list.
         */
        void append(Space& home, Var y);
        /**
         * \brief Materialize the first \a n variables
         *
         * Raises the minimum length to at least \a n and creates the required
         * positions, including any further increase imposed by the transition.
         * Callbacks use the NoGPI scopes described in Factory.
         */
        void materialize(Space& home, int n);
        /**
         * \brief Require and return the variable at position \a i
         *
         * Calls materialize() with \a i+1.
         *
         * Returns an uninitialized variable if \a home is failed or
         * materialization fails. Throws Int::OutOfLimits for a negative index,
         * an index outside Int::Limits, or (in a nonfailed space) an index at
         * least length().max(). Check for failure before using the result,
         * for example with an integer list:
         * \code
         * IntVar y = x.get(home,i);
         * if (home.failed())
         *   return;
         * rel(home,y,IRT_NQ,0);
         * \endcode
         */
        Var get(Space& home, int i);
        /**
         * \brief Close the list at its materialized length
         *
         * Calls materialize() for the minimum length, then assigns length()
         * to known_length(). The contained variables need not be assigned.
         */
        void close(Space& home);
        /**
         * \brief Subscribe \a p to the addition of positions
         *
         * This reports construction of positions. Subscribe separately to the
         * length variable or contained variables for length or value changes.
         */
        void subscribe(Space& home, Propagator& p);
        /// Cancel the subscription of \a p to the addition of positions
        void cancel(Space& home, Propagator& p);
        /// Reschedule \a p for the addition of positions
        void reschedule(Space& home, Propagator& p);
    };

    /**
     * \brief View interface to a space-local list with an open length
     *
     * Shares the model list and its later additions. Indexed access returns
     * views by value, which are valid across growth. Cloning preserves sharing
     * within the clone with independent mutable state.
     *
     * View must be constructible from its VarType. Int::MinusView is supported
     * through Int::IntView. The length view is always Int::IntView.
     * \ingroup TaskActor
     */
    template <class View>
    class OpenViewList : public LocalHandle {
    private:
        using Var = View::VarType;
        using Object = OpenVarList<Var>::Object;

    public:
        /// Construct an uninitialized list
        OpenViewList() = default;
        /// Share the source of the model list \a list
        explicit OpenViewList(const OpenVarList<Var>& list);
        /// Update during cloning
        void update(Space& home, OpenViewList<View>& s);
        /// Return the number of constructed positions
        int known_length() const;
        /// Return the view at constructed position \a i
        View operator[](int i) const;
        /// Return the eventual-length view
        Int::IntView length() const;
        /// Require and construct at least the first \a n positions
        void materialize(Space& home, int n);
        /// Subscribe \a p to construction of positions
        void subscribe(Space& home, Propagator& p);
        /// Cancel the subscription of \a p to construction of positions
        void cancel(Space& home, Propagator& p);
        /// Reschedule \a p for construction of positions
        void reschedule(Space& home, Propagator& p);
    };

    /**
     * \brief Open list of integer variables
     * \ingroup TaskModelInt
     */
    class OpenIntVarList : public OpenVarList<IntVar> {
    public:
        /**
         * \brief Function returning the domain for position \a i
         *
         * Must be deterministic and safe for concurrent calls. Sharing and
         * captured data follow the Factory contract.
         */
        using Domain = std::function<IntSet(int i)>;
        using OpenVarList<IntVar>::OpenVarList;
        /// Construct an uninitialized list
        GECODE_INT_EXPORT OpenIntVarList() = default;
        /// Share an integer list constructed through a variable factory
        OpenIntVarList(const OpenVarList<IntVar>& x);
        /// Construct a list with maximal length \a max and full domains
        GECODE_INT_EXPORT
        OpenIntVarList(Space& home, int max = Int::Limits::max);
        /// Construct a list using domain \a d for every position
        GECODE_INT_EXPORT
        OpenIntVarList(Space& home, const IntSet& d, int max = Int::Limits::max);
        /// Construct a list using domain \a d and transition function \a t
        GECODE_INT_EXPORT
        OpenIntVarList(Space& home, const IntSet& d, Transition t, int max = Int::Limits::max);
        /// Construct a list using \a d to create each position
        GECODE_INT_EXPORT
        OpenIntVarList(Space& home, Domain d, int max = Int::Limits::max);
        /// Construct a list using \a d and transition function \a t
        GECODE_INT_EXPORT
        OpenIntVarList(Space& home, Domain d, Transition t, int max = Int::Limits::max);

    private:
        /// Convert a position-dependent domain to a variable factory
        static Factory factory(Domain d);
    };

    /**
     * \brief Open list of Boolean variables
     * \ingroup TaskModelInt
     */
    class OpenBoolVarList : public OpenVarList<BoolVar> {
    public:
        using OpenVarList<BoolVar>::OpenVarList;
        /// Construct an uninitialized list
        GECODE_INT_EXPORT OpenBoolVarList() = default;
        /// Share a Boolean list constructed through a variable factory
        OpenBoolVarList(const OpenVarList<BoolVar>& x);
        /// Construct a list with maximal length \a max and domains 0..1
        GECODE_INT_EXPORT
        OpenBoolVarList(Space& home, int max = Int::Limits::max);
        /// Construct a list with domains 0..1 and transition function \a t
        GECODE_INT_EXPORT
        OpenBoolVarList(Space& home, Transition t, int max = Int::Limits::max);
    };

} // namespace Gecode

#include <gecode/int/int-set-2.hpp>

#include <gecode/int/array.hpp>

#include <gecode/int/open-var-list.hpp>

namespace Gecode {

    /**
     * \brief Mode for reification
     * \ingroup TaskModelInt
     */
    enum class ReifyMode {
        /**
         * \brief Equivalence for reification (default)
         *
         * For a constraint \f$c\f$ and a Boolean control variable \f$b\f$
         * defines that \f$b=1\Leftrightarrow c\f$ is propagated.
         */
        RM_EQV,
        /**
         * \brief Implication for reification
         *
         * For a constraint \f$c\f$ and a Boolean control variable \f$b\f$
         * defines that \f$b=1\Rightarrow c\f$ is propagated.
         */
        RM_IMP,
        /**
         * \brief Inverse implication for reification
         *
         * For a constraint \f$c\f$ and a Boolean control variable \f$b\f$
         * defines that \f$c\Rightarrow b=1\f$ is propagated.
         */
        RM_RIMP
    };
    using enum ReifyMode;

    /**
     * \brief Reification specification
     * \ingroup TaskModelInt
     */
    class Reify {
    protected:
        /// The Boolean control variable
        BoolVar x;
        /// The reification mode
        ReifyMode rm;

    public:
        /// Default constructor without proper initialization
        Reify();
        /// Construct reification specification
        Reify(BoolVar x, ReifyMode rm = RM_EQV);
        /// Return Boolean control variable
        BoolVar var() const;
        /// Return reification mode
        ReifyMode mode() const;
        /// Set Boolean control variable
        void var(BoolVar x);
        /// Set reification mode
        void mode(ReifyMode rm);
    };

    /**
     * \brief Use equivalence for reification
     * \ingroup TaskModelInt
     */
    Reify eqv(BoolVar x);

    /**
     * \brief Use implication for reification
     * \ingroup TaskModelInt
     */
    Reify imp(BoolVar x);

    /**
     * \brief Use reverse implication for reification
     * \ingroup TaskModelInt
     */
    Reify rimp(BoolVar x);

} // namespace Gecode

#include <gecode/int/reify.hpp>

namespace Gecode {

    /**
     * \brief Relation types for integers
     * \ingroup TaskModelInt
     */
    enum class IntRelType {
        IRT_EQ, ///< Equality (\f$=\f$)
        IRT_NQ, ///< Disequality (\f$\neq\f$)
        IRT_LQ, ///< Less or equal (\f$\leq\f$)
        IRT_LT, ///< Strictly less (\f$<\f$)
        IRT_GQ, ///< Greater or equal (\f$\geq\f$)
        IRT_GR  ///< Greater (\f$>\f$)
    };
    using enum IntRelType;

    /// Return swapped relation type of \a irt
    IntRelType swap(IntRelType irt);

    /// Return negated relation type of \a irt
    IntRelType neg(IntRelType irt);

} // namespace Gecode

#include <gecode/int/irt.hpp>

namespace Gecode {

    /**
     * \brief Operation types for Booleans
     * \ingroup TaskModelInt
     */
    enum class BoolOpType {
        BOT_AND, ///< Conjunction
        BOT_OR,  ///< Disjunction
        BOT_IMP, ///< Implication
        BOT_EQV, ///< Equivalence
        BOT_XOR  ///< Exclusive or
    };
    using enum BoolOpType;

    /**
     * \brief Propagation levels for integer propagators
     *
     * The descriptions are meant to be approximate. It is not
     * required that a propagator achieves full domain consistency or
     * full bounds consistency. It is more like: which level
     * of consistency comes closest to the level of propagation
     * the propagator implements.
     *
     * If in the description of a constraint below no propagation level
     * is mentioned, the propagation level for the constraint is domain
     * propagation and the implementation in fact enforces domain
     * consistency.
     *
     * \ingroup TaskModelInt
     */
    enum class IntPropLevel : unsigned int {
        /// Simple propagation levels
        IPL_DEF = 0, ///< Default level of propagation
        IPL_VAL = 1, ///< Value propagation
        IPL_BND = 2, ///< Bounds propagation
        IPL_DOM = 3, ///< Domain propagation
        /// Options: basic versus advanced propagation
        IPL_BASIC = 4,                                 ///< Use basic propagation algorithm
        IPL_ADVANCED = 8,                              ///< Use advanced propagation algorithm
        IPL_BASIC_ADVANCED = IPL_BASIC | IPL_ADVANCED, ///< Use both
        IPL_FULL = IPL_BASIC_ADVANCED                  ///< Use full propagation
    };
    using enum IntPropLevel;

    /// Combine propagation levels \a a and \a b
    constexpr IntPropLevel
    operator|(IntPropLevel a, IntPropLevel b) noexcept {
        return static_cast<IntPropLevel>(std::to_underlying(a) | std::to_underlying(b));
    }

    /// Intersect propagation levels \a a and \a b
    constexpr IntPropLevel
    operator&(IntPropLevel a, IntPropLevel b) noexcept {
        return static_cast<IntPropLevel>(std::to_underlying(a) & std::to_underlying(b));
    }

    /// Add propagation level \a b to \a a
    constexpr IntPropLevel&
    operator|=(IntPropLevel& a, IntPropLevel b) noexcept {
        return a = a | b;
    }

    /// Extract value, bounds, or domain propagation from propagation level
    IntPropLevel vbd(IntPropLevel ipl);

    /// Extract basic or advanced from propagation level
    IntPropLevel ba(IntPropLevel ipl);

} // namespace Gecode

#include <gecode/int/ipl.hpp>

namespace Gecode {

    /**
     * \brief Type of task for scheduling constraints
     *
     * \ingroup TaskModelInt
     */
    enum class TaskType {
        TT_FIXED_PROCESSING, //< Task with fixed processing time
        TT_FIXED_START,      //< Task with fixed start time
        TT_FIXED_END         //< Task with fixed end time
    };
    using enum TaskType;

    /**
     * \brief Argument arrays for passing task type arguments
     *
     * \ingroup TaskModelInt
     */
    using TaskTypeArgs = ArgArray<TaskType>;

    /// Traits of %TaskTypeArgs
    template <>
    class ArrayTraits<ArgArray<TaskType>> {
    public:
        using StorageType = TaskTypeArgs;
        using ValueType = TaskType;
        using ArgsType = TaskTypeArgs;
    };

    /**
     * \defgroup TaskModelIntDomain Domain constraints
     * \ingroup TaskModelInt
     *
     */

    //@{
    /// Propagates \f$x=n\f$
    GECODE_INT_EXPORT void dom(Home home, IntVar x, int n, IntPropLevel ipl = IPL_DEF);
    /// Propagates \f$ x_i=n\f$ for all \f$0\leq i<|x|\f$
    GECODE_INT_EXPORT void dom(Home home, const IntVarArgs& x, int n, IntPropLevel ipl = IPL_DEF);

    /// Propagates \f$ l\leq x\leq m\f$
    GECODE_INT_EXPORT void dom(Home home, IntVar x, int l, int m, IntPropLevel ipl = IPL_DEF);
    /// Propagates \f$ l\leq x_i\leq m\f$ for all \f$0\leq i<|x|\f$
    GECODE_INT_EXPORT void dom(Home home, const IntVarArgs& x, int l, int m, IntPropLevel ipl = IPL_DEF);

    /// Propagates \f$ x\in s \f$
    GECODE_INT_EXPORT void dom(Home home, IntVar x, const IntSet& s, IntPropLevel ipl = IPL_DEF);
    /// Propagates \f$ x_i\in s\f$ for all \f$0\leq i<|x|\f$
    GECODE_INT_EXPORT void dom(Home home, const IntVarArgs& x, const IntSet& s, IntPropLevel ipl = IPL_DEF);

    /// Post domain consistent propagator for \f$ (x=n) \equiv r\f$
    GECODE_INT_EXPORT void dom(Home home, IntVar x, int n, Reify r, IntPropLevel ipl = IPL_DEF);
    /// Post domain consistent propagator for \f$ (l\leq x \leq m) \equiv r\f$
    GECODE_INT_EXPORT void dom(Home home, IntVar x, int l, int m, Reify r, IntPropLevel ipl = IPL_DEF);
    /// Post domain consistent propagator for \f$ (x \in s) \equiv r\f$
    GECODE_INT_EXPORT void dom(Home home, IntVar x, const IntSet& s, Reify r, IntPropLevel ipl = IPL_DEF);

    /// Constrain domain of \a x according to domain of \a d
    GECODE_INT_EXPORT void dom(Home home, IntVar x, IntVar d, IntPropLevel ipl = IPL_DEF);
    /// Constrain domain of \a x according to domain of \a d
    GECODE_INT_EXPORT void dom(Home home, BoolVar x, BoolVar d, IntPropLevel ipl = IPL_DEF);
    /// Constrain domain of \f$ x_i \f$ according to domain of \f$ d_i \f$ for all \f$0\leq i<|x|\f$
    GECODE_INT_EXPORT void dom(Home home, const IntVarArgs& x, const IntVarArgs& d, IntPropLevel ipl = IPL_DEF);
    /// Constrain domain of \f$ x_i \f$ according to domain of \f$ d_i \f$ for all \f$0\leq i<|x|\f$
    GECODE_INT_EXPORT void dom(Home home, const BoolVarArgs& x, const BoolVarArgs& d, IntPropLevel ipl = IPL_DEF);
    //@}

    /**
     * \defgroup TaskModelIntRelInt Simple relation constraints over integer variables
     * \ingroup TaskModelInt
     */
    /** \brief Post propagator for \f$ x_0 \sim_{irt} x_1\f$
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, IntVar x0, IntRelType irt, IntVar x1, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ x_i \sim_{irt} y \f$ for all \f$0\leq i<|x|\f$
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, const IntVarArgs& x, IntRelType irt, IntVar y, IntPropLevel ipl = IPL_DEF);
    /** \brief Propagates \f$ x \sim_{irt} c\f$
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, IntVar x, IntRelType irt, int c, IntPropLevel ipl = IPL_DEF);
    /** \brief Propagates \f$ x_i \sim_{irt} c \f$ for all \f$0\leq i<|x|\f$
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, const IntVarArgs& x, IntRelType irt, int c, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ (x_0 \sim_{irt} x_1)\equiv r\f$
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, IntVar x0, IntRelType irt, IntVar x1, Reify r, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$(x \sim_{irt} c)\equiv r\f$
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, IntVar x, IntRelType irt, int c, Reify r, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for relation among elements in \a x.
     *
     * States that the elements of \a x are in the following relation:
     *  - if \a r = IRT_LT, \a r = IRT_LQ, \a r = IRT_GR, or \a r = IRT_GQ,
     *    then the elements of \a x are ordered with respect to \a r.
     *    Supports domain consistency (\a ipl = IPL_DOM, default).
     *  - if \a r = IRT_EQ, then all elements of \a x must be equal.
     *    Supports both bounds (\a ipl = IPL_BND) and
     *    domain consistency (\a ipl = IPL_DOM, default).
     *  - if \a r = IRT_NQ, then not all elements of \a x must be equal.
     *    Supports domain consistency (\a ipl = IPL_DOM, default).
     *
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, const IntVarArgs& x, IntRelType irt, IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Constrain consecutive materialized variables in \a x by \a irt
     *
     * The constraint applies to variables added after posting.
     *
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, OpenIntVarList x, IntRelType irt, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for relation between \a x and \a y.
     *
     * Note that for the inequality relations this corresponds to
     * the lexical order between \a x and \a y.
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     *
     * Note that the constraint is also defined if \a x and \a y are of
     * different size. That means that if \a x and \a y are of different
     * size, then if \a r = IRT_EQ the constraint is false and if
     * \a r = IRT_NQ the constraint is subsumed.
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, const IntVarArgs& x, IntRelType irt, const IntVarArgs& y,
                               IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for relation between \a x and \a y.
     *
     * Note that for the inequality relations this corresponds to
     * the lexical order between \a x and \a y.
     *
     * Supports domain consistency.
     *
     * Note that the constraint is also defined if \a x and \a y are of
     * different size. That means that if \a x and \a y are of different
     * size, then if \a r = IRT_EQ the constraint is false and if
     * \a r = IRT_NQ the constraint is subsumed.
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, const IntVarArgs& x, IntRelType irt, const IntArgs& y,
                               IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for relation between \a x and \a y.
     *
     * Note that for the inequality relations this corresponds to
     * the lexical order between \a x and \a y.
     *
     * Supports domain consistency.
     *
     * Note that the constraint is also defined if \a x and \a y are of
     * different size. That means that if \a x and \a y are of different
     * size, then if \a r = IRT_EQ the constraint is false and if
     * \a r = IRT_NQ the constraint is subsumed.
     * \ingroup TaskModelIntRelInt
     */
    GECODE_INT_EXPORT void rel(Home home, const IntArgs& x, IntRelType irt, const IntVarArgs& y,
                               IntPropLevel ipl = IPL_DEF);

    /**
     * \defgroup TaskModelIntRelBool Simple relation constraints over Boolean variables
     * \ingroup TaskModelInt
     */
    /** \brief Post domain consistent propagator for \f$ x_0 \sim_{irt} x_1\f$
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, BoolVar x0, IntRelType irt, BoolVar x1, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$(x_0 \sim_{irt} x_1)\equiv r\f$
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, BoolVar x0, IntRelType irt, BoolVar x1, Reify r, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ x_i \sim_{irt} y \f$ for all \f$0\leq i<|x|\f$
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, const BoolVarArgs& x, IntRelType irt, BoolVar y, IntPropLevel ipl = IPL_DEF);
    /**
     * \brief Propagates \f$ x \sim_{irt} n\f$
     *
     * Throws an exception of type Int::NotZeroOne, if \a n is neither
     * 0 or 1.
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, BoolVar x, IntRelType irt, int n, IntPropLevel ipl = IPL_DEF);
    /**
     * \brief Post domain consistent propagator for \f$(x \sim_{irt} n)\equiv r\f$
     *
     * Throws an exception of type Int::NotZeroOne, if \a n is neither
     * 0 or 1.
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, BoolVar x, IntRelType irt, int n, Reify r, IntPropLevel ipl = IPL_DEF);
    /**
     * \brief Propagates \f$ x_i \sim_{irt} n \f$ for all \f$0\leq i<|x|\f$
     *
     * Throws an exception of type Int::NotZeroOne, if \a n is neither
     * 0 or 1.
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, const BoolVarArgs& x, IntRelType irt, int n, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for relation between \a x and \a y.
     *
     * Note that for the inequality relations this corresponds to
     * the lexical order between \a x and \a y.
     *
     * Note that the constraint is also defined if \a x and \a y are of
     * different size. That means that if \a x and \a y are of different
     * size, then if \a r = IRT_EQ the constraint is false and if
     * \a r = IRT_NQ the constraint is subsumed.
     *
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, const BoolVarArgs& x, IntRelType irt, const BoolVarArgs& y,
                               IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for relation between \a x and \a y.
     *
     * Note that for the inequality relations this corresponds to
     * the lexical order between \a x and \a y.
     *
     * Note that the constraint is also defined if \a x and \a y are of
     * different size. That means that if \a x and \a y are of different
     * size, then if \a r = IRT_EQ the constraint is false and if
     * \a r = IRT_NQ the constraint is subsumed.
     *
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, const BoolVarArgs& x, IntRelType irt, const IntArgs& y,
                               IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for relation between \a x and \a y.
     *
     * Note that for the inequality relations this corresponds to
     * the lexical order between \a x and \a y.
     *
     * Note that the constraint is also defined if \a x and \a y are of
     * different size. That means that if \a x and \a y are of different
     * size, then if \a r = IRT_EQ the constraint is false and if
     * \a r = IRT_NQ the constraint is subsumed.
     *
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, const IntArgs& x, IntRelType irt, const BoolVarArgs& y,
                               IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for relation between elements in \a x.
     *
     * States that the elements of \a x are in the following relation:
     *  - if \a r = IRT_LT, \a r = IRT_LQ, \a r = IRT_GR, or \a r = IRT_GQ,
     *    then the elements of \a x are ordered with respect to \a r.
     *  - if \a r = IRT_EQ, then all elements of \a x must be equal.
     *  - if \a r = IRT_NQ, then not all elements of \a x must be equal.
     *
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, const BoolVarArgs& x, IntRelType irt, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for Boolean operation on \a x0 and \a x1
     *
     * Posts propagator for \f$ x_0 \diamond_{\mathit{o}} x_1 = x_2\f$
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, BoolVar x0, BoolOpType o, BoolVar x1, BoolVar x2, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for Boolean operation on \a x0 and \a x1
     *
     * Posts propagator for \f$ x_0 \diamond_{\mathit{o}} x_1 = n\f$
     *
     * Throws an exception of type Int::NotZeroOne, if \a n is neither
     * 0 or 1.
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, BoolVar x0, BoolOpType o, BoolVar x1, int n, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for Boolean operation on \a x
     *
     * Posts propagator for \f$ x_0 \diamond_{\mathit{o}} \cdots
     * \diamond_{\mathit{o}} x_{|x|-1}= y\f$
     *
     * Throws an exception of type Int::TooFewArguments, if \f$|x|<2\f$
     * and \a o is BOT_IMP, BOT_EQV, or BOT_XOR.
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, BoolOpType o, const BoolVarArgs& x, BoolVar y, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for Boolean operation on \a x
     *
     * Posts propagator for \f$ x_0 \diamond_{\mathit{o}} \cdots
     * \diamond_{\mathit{o}} x_{|x|-1}= n\f$
     *
     * Throws an exception of type Int::NotZeroOne, if \a n is neither
     * 0 or 1.
     *
     * Throws an exception of type Int::TooFewArguments, if \f$|x|<2\f$
     * and \a o is BOT_IMP, BOT_EQV, or BOT_XOR.
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void rel(Home home, BoolOpType o, const BoolVarArgs& x, int n, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for Boolean clause with positive variables \a x and negative variables \a y
     *
     * Posts propagator for \f$ x_0 \diamond_{\mathit{o}} \cdots
     * \diamond_{\mathit{o}} x_{|x|-1} \diamond_{\mathit{o}} \neg y_0
     * \diamond_{\mathit{o}} \cdots \diamond_{\mathit{o}} \neg y_{|y|-1}= z\f$
     *
     * Throws an exception of type Int::IllegalOperation, if \a o is different
     * from BOT_AND or BOT_OR.
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void clause(Home home, BoolOpType o, const BoolVarArgs& x, const BoolVarArgs& y, BoolVar z,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for Boolean clause with positive variables \a x and negative variables \a y
     *
     * Posts propagator for \f$ x_0 \diamond_{\mathit{o}} \cdots
     * \diamond_{\mathit{o}} x_{|x|-1} \diamond_{\mathit{o}} \neg y_0
     * \diamond_{\mathit{o}} \cdots \diamond_{\mathit{o}} \neg y_{|y|-1}= n\f$
     *
     * Throws an exception of type Int::NotZeroOne, if \a n is neither
     * 0 or 1.
     *
     * Throws an exception of type Int::IllegalOperation, if \a o is different
     * from BOT_AND or BOT_OR.
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void clause(Home home, BoolOpType o, const BoolVarArgs& x, const BoolVarArgs& y, int n,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for if-then-else constraint
     *
     * Posts propagator for \f$ z = b ? x : y \f$
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     *
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void ite(Home home, BoolVar b, IntVar x, IntVar y, IntVar z, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for if-then-else constraint
     *
     * Posts propagator for \f$ z = b ? x : y \f$
     *
     * \ingroup TaskModelIntRelBool
     */
    GECODE_INT_EXPORT void ite(Home home, BoolVar b, BoolVar x, BoolVar y, BoolVar z, IntPropLevel ipl = IPL_DEF);

    /**
     * \defgroup TaskModelIntPrecede Value precedence constraints over integer variables
     * \ingroup TaskModelInt
     */
    /** \brief Post propagator that \a s precedes \a t in \a x
     *
     * This constraint enforces that \f$x_0\neq t\f$ and
     * \f$x_j=t \to \bigvee_{0\leq i<j} x_i=s\f$ for \f$0\leq j<|x|\f$.
     * The propagator is domain consistent.
     * \ingroup TaskModelIntPrecede
     */
    GECODE_INT_EXPORT void precede(Home home, const IntVarArgs& x, int s, int t, IntPropLevel = IPL_DEF);

    /**
     * \brief Constrain \a s to precede \a t in the eventual sequence \a x
     *
     * Every occurrence of \a t requires an earlier occurrence of \a s;
     * neither value is required to occur. The constraint applies to variables
     * added after posting. The propagation level \a ipl is ignored.
     *
     * \ingroup TaskModelIntPrecede
     */
    GECODE_INT_EXPORT void precede(Home home, OpenIntVarList x, int s, int t, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator that successive values in \a c precede each other in \a x
     *
     * This constraint enforces that \f$x_0\neq c_k\f$ for \f$0<k<|c|\f$ and
     * \f$x_j=c_{k} \to \bigvee_{0\leq i<j} x_i=c_{k-1}\f$ for \f$0\leq j<|x|\f$
     * and \f$0< k<|c|\f$.
     * \ingroup TaskModelIntPrecede
     */
    GECODE_INT_EXPORT void precede(Home home, const IntVarArgs& x, const IntArgs& c, IntPropLevel = IPL_DEF);

    /**
     * \brief Constrain successive values in \a c to precede each other in \a x
     *
     * The constraint applies to variables added after posting.
     *
     * \ingroup TaskModelIntPrecede
     */
    GECODE_INT_EXPORT void precede(Home home, OpenIntVarList x, const IntArgs& c, IntPropLevel ipl = IPL_DEF);

    /**
     * \defgroup TaskModelIntMember Membership constraints
     * \ingroup TaskModelInt
     */
    //@{
    /// Post domain consistent propagator for \f$y\in \{x_0,\ldots,x_{|x|-1}\}\f$
    GECODE_INT_EXPORT void member(Home home, const IntVarArgs& x, IntVar y, IntPropLevel ipl = IPL_DEF);
    /// Post domain consistent propagator for \f$y\in \{x_0,\ldots,x_{|x|-1}\}\f$
    GECODE_INT_EXPORT void member(Home home, const BoolVarArgs& x, BoolVar y, IntPropLevel ipl = IPL_DEF);
    /// Post domain consistent propagator for \f$\left(y\in \{x_0,\ldots,x_{|x|-1}\}\right)\equiv r\f$
    GECODE_INT_EXPORT void member(Home home, const IntVarArgs& x, IntVar y, Reify r, IntPropLevel ipl = IPL_DEF);
    /// Post domain consistent propagator for \f$\left(y\in \{x_0,\ldots,x_{|x|-1}\}\right)\equiv r\f$
    GECODE_INT_EXPORT void member(Home home, const BoolVarArgs& x, BoolVar y, Reify r, IntPropLevel ipl = IPL_DEF);
    //@}

    /**
     * \defgroup TaskModelIntElement Element constraints
     * \ingroup TaskModelInt
     */

    //@{
    /// Arrays of integers that can be shared among several element constraints
    using IntSharedArray = SharedArray<int>;
    /** \brief Post domain consistent propagator for \f$ n_{x_0}=x_1\f$
     *
     *  Throws an exception of type Int::OutOfLimits, if
     *  the integers in \a n exceed the limits in Int::Limits.
     */
    GECODE_INT_EXPORT void element(Home home, IntSharedArray n, IntVar x0, IntVar x1, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ n_{x_0+offset}=x_1\f$
     *
     *  Throws an exception of type Int::OutOfLimits, if
     *  the integers in \a n exceed the limits in Int::Limits.
     */
    GECODE_INT_EXPORT void element(Home home, IntSharedArray n, IntVar x0, int offset, IntVar x1,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ n_{x_0}=x_1\f$
     *
     *  Throws an exception of type Int::OutOfLimits, if
     *  the integers in \a n exceed the limits in Int::Limits.
     */
    GECODE_INT_EXPORT void element(Home home, IntSharedArray n, IntVar x0, BoolVar x1, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ n_{x_0+offset}=x_1\f$
     *
     *  Throws an exception of type Int::OutOfLimits, if
     *  the integers in \a n exceed the limits in Int::Limits.
     */
    GECODE_INT_EXPORT void element(Home home, IntSharedArray n, IntVar x0, int offset, BoolVar x1,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ n_{x_0}=x_1\f$
     *
     *  Throws an exception of type Int::OutOfLimits, if
     *  the integers in \a n exceed the limits in Int::Limits.
     */
    GECODE_INT_EXPORT void element(Home home, IntSharedArray n, IntVar x0, int x1, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ n_{x_0+offset}=x_1\f$
     *
     *  Throws an exception of type Int::OutOfLimits, if
     *  the integers in \a n exceed the limits in Int::Limits.
     */
    GECODE_INT_EXPORT void element(Home home, IntSharedArray n, IntVar x0, int offset, int x1,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ x_{y_0}=y_1\f$
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     */
    GECODE_INT_EXPORT void element(Home home, const IntVarArgs& x, IntVar y0, IntVar y1, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ x_{y_0+offset}=y_1\f$
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     */
    GECODE_INT_EXPORT void element(Home home, const IntVarArgs& x, IntVar y0, int offset, IntVar y1,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ x_{y_0}=y_1\f$
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     */
    GECODE_INT_EXPORT void element(Home home, const IntVarArgs& x, IntVar y0, int y1, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ x_{y_0+offset}=y_1\f$
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     */
    GECODE_INT_EXPORT void element(Home home, const IntVarArgs& x, IntVar y0, int offset, int y1,
                                   IntPropLevel ipl = IPL_DEF);
    /// Post domain consistent propagator for \f$ x_{y_0}=y_1\f$
    GECODE_INT_EXPORT void element(Home home, const BoolVarArgs& x, IntVar y0, BoolVar y1, IntPropLevel ipl = IPL_DEF);
    /// Post domain consistent propagator for \f$ x_{y_0+offset}=y_1\f$
    GECODE_INT_EXPORT void element(Home home, const BoolVarArgs& x, IntVar y0, int offset, BoolVar y1,
                                   IntPropLevel ipl = IPL_DEF);
    /// Post domain consistent propagator for \f$ x_{y_0}=y_1\f$
    GECODE_INT_EXPORT void element(Home home, const BoolVarArgs& x, IntVar y0, int y1, IntPropLevel ipl = IPL_DEF);
    /// Post domain consistent propagator for \f$ x_{y_0+offset}=y_1\f$
    GECODE_INT_EXPORT void element(Home home, const BoolVarArgs& x, IntVar y0, int offset, int y1,
                                   IntPropLevel ipl = IPL_DEF);

    /** \brief Post domain consistent propagator for \f$ a_{x+w\cdot y}=z\f$
     *
     * If \a a is regarded as a two-dimensional array in row-major
     * order of width \a w and height \a h, then \a z is constrained
     * to be the element in column \a x and row \a y.
     *
     * Throws an exception of type Int::OutOfLimits, if
     * the integers in \a n exceed the limits in Int::Limits.
     *
     * Throws an exception of type Int::TooFewArguments, if \a a is empty.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a w or
     * \a h is not positive or \f$ w\cdot h\neq|a|\f$.
     */
    GECODE_INT_EXPORT void element(Home home, const IntSharedArray& a, IntVar x, int w, IntVar y, int h, IntVar z,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ a_{x+xoff+w\cdot (y+yoff)}=z\f$
     *
     * If \a a is regarded as a two-dimensional array in row-major
     * order of width \a w and height \a h, then \a z is constrained
     * to be the element in column \a x and row \a y, offset by
     * xoff and yoff.
     *
     * Throws an exception of type Int::OutOfLimits, if
     * the integers in \a n exceed the limits in Int::Limits.
     *
     * Throws an exception of type Int::TooFewArguments, if \a a is empty.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a w or
     * \a h is not positive or \f$ w\cdot h\neq|a|\f$.
     */
    GECODE_INT_EXPORT void element(Home home, const IntSharedArray& a, IntVar x, int xoff, int w, IntVar y, int yoff,
                                   int h, IntVar z, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ a_{x+w\cdot y}=z\f$
     *
     * If \a a is regarded as a two-dimensional array in row-major
     * order of width \a w and height \a h, then \a z is constrained
     * to be the element in column \a x and row \a y.
     *
     * Throws an exception of type Int::OutOfLimits, if
     * the integers in \a n exceed the limits in Int::Limits.
     *
     * Throws an exception of type Int::TooFewArguments, if \a a is empty.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a w or
     * \a h is not positive or \f$ w\cdot h\neq|a|\f$.
     */
    GECODE_INT_EXPORT void element(Home home, const IntSharedArray& a, IntVar x, int w, IntVar y, int h, BoolVar z,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ a_{x+xoff+w\cdot (y+yoff)}=z\f$
     *
     * If \a a is regarded as a two-dimensional array in row-major
     * order of width \a w and height \a h, then \a z is constrained
     * to be the element in column \a x and row \a y, offset by
     * xoff and yoff.
     *
     * Throws an exception of type Int::OutOfLimits, if
     * the integers in \a n exceed the limits in Int::Limits.
     *
     * Throws an exception of type Int::TooFewArguments, if \a a is empty.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a w or
     * \a h is not positive or \f$ w\cdot h\neq|a|\f$.
     */
    GECODE_INT_EXPORT void element(Home home, const IntSharedArray& a, IntVar x, int xoff, int w, IntVar y, int yoff,
                                   int h, BoolVar z, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ a_{x+w\cdot y}=z\f$
     *
     * If \a a is regarded as a two-dimensional array in row-major
     * order of width \a w and height \a h, then \a z is constrained
     * to be the element in column \a x and row \a y.
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     *
     * Throws an exception of type Int::OutOfLimits, if
     * the integers in \a n exceed the limits in Int::Limits.
     *
     * Throws an exception of type Int::TooFewArguments, if \a a is empty.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a w or
     * \a h is not positive or \f$ w\cdot h\neq|a|\f$.
     */
    GECODE_INT_EXPORT void element(Home home, const IntVarArgs& a, IntVar x, int w, IntVar y, int h, IntVar z,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ a_{x+xoff+w\cdot (y+yoff)}=z\f$
     *
     * If \a a is regarded as a two-dimensional array in row-major
     * order of width \a w and height \a h, then \a z is constrained
     * to be the element in column \a x and row \a y, offset by
     * xoff and yoff.
     *
     * Supports both bounds (\a ipl = IPL_BND) and
     * domain consistency (\a ipl = IPL_DOM, default).
     *
     * Throws an exception of type Int::OutOfLimits, if
     * the integers in \a n exceed the limits in Int::Limits.
     *
     * Throws an exception of type Int::TooFewArguments, if \a a is empty.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a w or
     * \a h is not positive or \f$ w\cdot h\neq|a|\f$.
     */
    GECODE_INT_EXPORT void element(Home home, const IntVarArgs& a, IntVar x, int xoff, int w, IntVar y, int yoff, int h,
                                   IntVar z, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ a_{x+w\cdot y}=z\f$
     *
     * If \a a is regarded as a two-dimensional array in row-major
     * order of width \a w and height \a h, then \a z is constrained
     * to be the element in column \a x and row \a y.
     *
     * Throws an exception of type Int::OutOfLimits, if
     * the integers in \a n exceed the limits in Int::Limits.
     *
     * Throws an exception of type Int::TooFewArguments, if \a a is empty.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a w or
     * \a h is not positive or \f$ w\cdot h\neq|a|\f$.
     */
    GECODE_INT_EXPORT void element(Home home, const BoolVarArgs& a, IntVar x, int w, IntVar y, int h, BoolVar z,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for \f$ a_{x+xoff+w\cdot (y+yoff)}=z\f$
     *
     * If \a a is regarded as a two-dimensional array in row-major
     * order of width \a w and height \a h, then \a z is constrained
     * to be the element in column \a x and row \a y, offset by
     * xoff and yoff.
     *
     * Throws an exception of type Int::OutOfLimits, if
     * the integers in \a n exceed the limits in Int::Limits.
     *
     * Throws an exception of type Int::TooFewArguments, if \a a is empty.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a w or
     * \a h is not positive or \f$ w\cdot h\neq|a|\f$.
     */
    GECODE_INT_EXPORT void element(Home home, const BoolVarArgs& a, IntVar x, int xoff, int w, IntVar y, int yoff,
                                   int h, BoolVar z, IntPropLevel ipl = IPL_DEF);
    //@}

    /**
     * \defgroup TaskModelIntInterDistance Inter-distance constraint
     * \ingroup TaskModelInt
     */
    //@{
    /** \brief Post bounds-consistent propagator for \f$|x_i-x_j|\geq p\f$ for all \f$0\leq i\neq j<|x|\f$
     *
     * Domains with holes are treated as intervals between their bounds.
     *
     * - \a IPL_BASIC checks interval feasibility in \f$O(n\log n)\f$ time
     *   and linear temporary space, where \f$n=|x|\f$.
     * - \a IPL_ADVANCED and \a IPL_BASIC_ADVANCED first perform
     *   the basic check, then schedule quadratic bounds(Z) filtering at
     *   a higher cost. This filtering uses quadratic temporary space.
     *
     * The default, \a IPL_DEF, uses both stages. The value/bounds/domain part
     * of \a ipl does not affect these algorithms.
     *
     * A zero distance, or fewer than two variables, imposes no restriction.
     * A distance of one is propagated as a bounds-consistent distinct constraint.
     *
     * The propagator uses algorithms taken from:
     *
     * Claude-Guy Quimper, Alejandro Lopez-Ortiz, and Gilles Pesant,
     * A Quadratic Propagator for the Inter-Distance Constraint,
     * AAAI, pages 123-128, 2006.
     *
     * and
     *
     * M. R. Garey, D. S. Johnson, B. B. Simons, and R. E. Tarjan,
     * Scheduling Unit-Time Tasks with Arbitrary Release Times and Deadlines,
     * SIAM Journal on Computing 10(2), pages 256-269, 1981.
     *
     * Throws Int::OutOfLimits if \a p is negative or exceeds Int::Limits::max.
     * Throws Int::ArgumentSame if \a p is positive and \a x contains the same
     * unassigned variable multiply.
     */
    GECODE_INT_EXPORT void inter_distance(Home home, const IntVarArgs& x, int p, IntPropLevel ipl = IPL_DEF);
    /** \brief Post inter-distance constraint with variable separation
     *
     * Constrains \f$p\geq0\f$ and \f$|x_i-x_j|\geq p\f$ for all
     * \f$0\leq i\neq j<|x|\f$.
     *
     * Uses the same algorithm options as the fixed-distance overload.
     * The basic stage additionally tightens \a p's upper bound by binary
     * search using the linear-space feasibility checker. Its time bound
     * is \f$O(n\log n\log(1+\max(p)))\f$. The advanced stage provides
     * bounds(Z) consistency for \a x using the minimum of \a p, giving
     * bounds(Z) consistency for the whole constraint.
     *
     * The variable-distance algorithm is taken from:
     *
     * Claude-Guy Quimper, Alejandro Lopez-Ortiz, and Gilles Pesant,
     * A Quadratic Propagator for the Inter-Distance Constraint,
     * Constraint Programming Letters 3, pages 21-35, 2008, Section 5.
     *
     * Fewer than two variables only constrain \a p to be nonnegative.
     * With at least two variables, throws Int::ArgumentSame if \a p is the
     * same unassigned variable as a member of \a x, or if \a p can be positive
     * and \a x contains the same unassigned variable multiply.
     */
    GECODE_INT_EXPORT void inter_distance(Home home, const IntVarArgs& x, IntVar p, IntPropLevel ipl = IPL_DEF);
    //@}

    /**
     * \defgroup TaskModelIntDistinct Distinct constraints
     * \ingroup TaskModelInt
     */

    //@{
    /** \brief Post propagator for \f$ x_i\neq x_j\f$ for all \f$0\leq i\neq j<|x|\f$
     *
     * Supports value (\a ipl = IPL_VAL, default), bounds (\a ipl = IPL_BND),
     * and domain consistency (\a ipl = IPL_DOM).
     *
     * Throws an exception of type Int::ArgumentSame, if \a x contains
     * the same unassigned variable multiply.
     */
    GECODE_INT_EXPORT void distinct(Home home, const IntVarArgs& x, IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Constrain all materialized variables in \a x to be distinct
     *
     * The constraint is value consistent and applies to variables added
     * after posting. The propagation level \a ipl is ignored.
     *
     * \ingroup TaskModelIntDistinct
     */
    GECODE_INT_EXPORT void distinct(Home home, OpenIntVarList x, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ x_i+n_i\neq x_j+n_j\f$ for all \f$0\leq i\neq j<|x|\f$
     *
     * \li Supports value (\a ipl = IPL_VAL, default), bounds (\a ipl = IPL_BND),
     *     and domain consistency (\a ipl = IPL_DOM).
     * \li Throws an exception of type Int::OutOfLimits, if
     *     the integers in \a n exceed the limits in Int::Limits
     *     or if the sum of \a n and \a x exceed the limits.
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a n are of different size.
     * \li Throws an exception of type Int::ArgumentSame, if \a x contains
     *     the same unassigned variable multiply.
     */
    GECODE_INT_EXPORT void distinct(Home home, const IntArgs& n, const IntVarArgs& x, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ b_i=1\wedge b_j=1\to x_i\neq x_j\f$ for all \f$0\leq i\neq j<|x|\f$
     *
     * \li Supports value (\a ipl = IPL_VAL, default), bounds (\a ipl = IPL_BND),
     *     and domain consistency (\a ipl = IPL_DOM).
     * \li Throws an exception of type Int::OutOfLimits, if
     *     the variable domains in \a x are too large (it must hold that
     *     one of the values \f$(\max_{i=0,\ldots,|x|-1} \max(x_i))+|x|\f$
     *     and \f$(\min_{i=0,\ldots,|x|-1} \min(x_i))-|x|\f$
     *     does not exceed the limits in Int::Limits.
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a b and \a x are of different size.
     * \li Throws an exception of type Int::ArgumentSame, if \a x
     *     contains the same unassigned variable multiply.
     */
    GECODE_INT_EXPORT void distinct(Home home, const BoolVarArgs& b, const IntVarArgs& x, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ x_i=c\vee x_j=c\vee x_i\neq x_j\f$ for all \f$0\leq i\neq j<|x|\f$
     *
     * \li Supports value (\a ipl = IPL_VAL, default), bounds (\a ipl = IPL_BND),
     *     and domain consistency (\a ipl = IPL_DOM).
     * \li Throws an exception of type Int::OutOfLimits, if
     *     the variable domains in \a x are too large (it must hold that
     *     one of the values \f$(\max_{i=0,\ldots,|x|-1} \max(x_i))+|x|\f$
     *     and \f$(\min_{i=0,\ldots,|x|-1} \min(x_i))-|x|\f$
     *     does not exceed the limits in Int::Limits.
     * \li Throws an exception of type Int::ArgumentSame, if \a x
     *     contains the same unassigned variable multiply.
     */
    GECODE_INT_EXPORT void distinct(Home home, const IntVarArgs& x, int c, IntPropLevel ipl = IPL_DEF);
    //@}

    /**
     * \defgroup TaskModelIntChannel Channel constraints
     * \ingroup TaskModelInt
     */

    //@{
    /** \brief Post propagator for \f$ x_i = j\leftrightarrow y_j=i\f$ for all \f$0\leq i<|x|\f$
     *
     * \li Supports domain consistency (\a ipl = IPL_DOM) and value
     *     propagation (all other values for \a ipl, default).
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a y are of different size.
     * \li Throws an exception of type Int::ArgumentSame, if \a x or
     *     \a y contain the same unassigned variable multiply. Note that a
     *     variable can occur in both \a x and \a y, but not more than
     *     once in either \a x or \a y.
     */
    GECODE_INT_EXPORT void channel(Home home, const IntVarArgs& x, const IntVarArgs& y, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$ x_i - \mathit{xoff} = j\leftrightarrow y_j - \mathit{yoff} = i\f$ for all \f$0\leq i<|x|\f$
     *
     * \li Supports domain consistency (\a ipl = IPL_DOM) and value
     *     propagation (all other values for \a ipl, default).
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a y are of different size.
     * \li Throws an exception of type Int::ArgumentSame, if \a x or
     *     \a y contain the same unassigned variable multiply. Note that a
     *     variable can occur in both \a x and \a y, but not more than
     *     once in either \a x or \a y.
     * \li Throws an exception of type Int::OutOfLimits, if \a xoff or
     *     \a yoff are negative.
     */
    GECODE_INT_EXPORT void channel(Home home, const IntVarArgs& x, int xoff, const IntVarArgs& y, int yoff,
                                   IntPropLevel ipl = IPL_DEF);

    /// Post domain consistent propagator for channeling a Boolean and an integer variable \f$ x_0 = x_1\f$
    GECODE_INT_EXPORT void channel(Home home, BoolVar x0, IntVar x1, IntPropLevel ipl = IPL_DEF);
    /// Post domain consistent propagator for channeling an integer and a Boolean variable \f$ x_0 = x_1\f$
    void channel(Home home, IntVar x0, BoolVar x1, IntPropLevel ipl = IPL_DEF);
    /** \brief Post domain consistent propagator for channeling Boolean and integer variables \f$ x_i = 1\leftrightarrow y=i+o\f$
     *
     * Throws an exception of type Int::ArgumentSame, if \a x
     * contains the same unassigned variable multiply.
     */
    GECODE_INT_EXPORT void channel(Home home, const BoolVarArgs& x, IntVar y, int o = 0, IntPropLevel ipl = IPL_DEF);
    //@}

} // namespace Gecode

#include <gecode/int/channel.hpp>

namespace Gecode {

    /**
     * \defgroup TaskModelIntSorted Sorted constraints
     *
     * All sorted constraints support bounds consistency only.
     *
     * \ingroup TaskModelInt
     */
    //@{
    /**
     * \brief Post propagator that \a y is \a x sorted in increasing order
     *
     * Might throw the following exceptions:
     *  - Int::ArgumentSizeMismatch, if \a x and \a y differ in size.
     *  - Int::ArgumentSame, if \a x or \a y contain
     *             shared unassigned variables.
     */
    GECODE_INT_EXPORT void sorted(Home home, const IntVarArgs& x, const IntVarArgs& y, IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Post propagator that \a y is \a x sorted in increasing order
     *
     * The values in \a z describe the sorting permutation, that is
     * \f$\forall i\in\{0,\dots,|x|-1\}: x_i=y_{z_i} \f$.
     *
     * Might throw the following exceptions:
     *  - Int::ArgumentSizeMismatch, if \a x and \a y differ in size.
     *  - Int::ArgumentSame, if \a x or \a y contain
     *             shared unassigned variables.
     */
    GECODE_INT_EXPORT void sorted(Home home, const IntVarArgs& x, const IntVarArgs& y, const IntVarArgs& z,
                                  IntPropLevel ipl = IPL_DEF);
    //@}

    /**
     * \defgroup TaskModelIntCount Counting constraints
     * \ingroup TaskModelInt
     *
     *  \note
     *    Domain consistency on the extended cardinality variables of
     *    the Global Cardinality Propagator is only obtained if they are bounds
     *    consistent, otherwise the problem of enforcing domain consistency
     *    on the cardinality variables is NP-complete as proved by
     *    Qumiper et. al. in
     *    ''Improved Algorithms for the Global Cardinality Constraint''.
     */

    //@{
    /** \brief Post propagator for \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=n\}\sim_{irt} m\f$
     *
     * Performs domain propagation but is not domain consistent.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, int n, IntRelType irt, int m,
                                 IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i\in y\}\sim_{irt} m\f$
     *
     * Performs domain propagation but is not domain consistent.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, const IntSet& y, IntRelType irt, int m,
                                 IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=y\}\sim_{irt} m\f$
     *
     * Performs domain propagation (\a ipl = IPL_DOM, default)
     * and slightly less domain propagation (all other values for \a ipl),
     * where \a y is not pruned. Note that in both cases propagation
     * is not domain consistent.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, IntVar y, IntRelType irt, int m,
                                 IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=y_i\}\sim_{irt} m\f$
     *
     * Performs domain propagation but is not domain consistent.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a x and \a y are of different size.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, const IntArgs& y, IntRelType irt, int m,
                                 IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=n\}\sim_{irt} z\f$
     *
     * Performs domain propagation but is not domain consistent.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, int n, IntRelType irt, IntVar z,
                                 IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i\in y\}\sim_{irt} z\f$
     *
     * Performs domain propagation but is not domain consistent.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, const IntSet& y, IntRelType irt, IntVar z,
                                 IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=y\}\sim_{irt} z\f$
     *
     * Performs domain propagation (\a ipl = IPL_DOM, default)
     * and slightly less domain propagation (all other values for \a ipl),
     * where \a y is not pruned. Note that in both cases propagation
     * is not domain consistent.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, IntVar y, IntRelType irt, IntVar z,
                                 IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=y_i\}\sim_{irt} z\f$
     *
     * Performs domain propagation but is not domain consistent.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a x and \a y are of different size.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, const IntArgs& y, IntRelType irt, IntVar z,
                                 IntPropLevel ipl = IPL_DEF);

    /** \brief Posts a global count (cardinality) constraint
     *
     * Posts the constraint that
     * \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=j\}=c_j\f$ and
     * \f$ \bigcup_i \{x_i\} \subseteq \{0,\ldots,|c|-1\}\f$
     * (no other value occurs).
     *
     * Supports value (\a ipl = IPL_VAL, default), bounds (\a ipl = IPL_BND),
     * and domain consistency (\a ipl = IPL_DOM).
     *
     * Throws an exception of type Int::ArgumentSame, if \a x contains
     * the same unassigned variable multiply.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, const IntVarArgs& c, IntPropLevel ipl = IPL_DEF);

    /** \brief Posts a global count (cardinality) constraint
     *
     * Posts the constraint that
     * \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=j\}\in c_j\f$ and
     * \f$ \bigcup_i \{x_i\} \subseteq \{0,\ldots,|c|-1\}\f$
     * (no other value occurs).
     *
     * Supports value (\a ipl = IPL_VAL, default), bounds (\a ipl = IPL_BND),
     * and domain consistency (\a ipl = IPL_DOM).
     *
     * Throws an exception of type Int::ArgumentSame, if \a x contains
     * the same unassigned variable multiply.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, const IntSetArgs& c, IntPropLevel ipl = IPL_DEF);

    /** \brief Posts a global count (cardinality) constraint
     *
     * Posts the constraint that
     * \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=v_j\}=c_j\f$ and
     * \f$ \bigcup_i \{x_i\} \subseteq \bigcup_j \{v_j\}\f$
     * (no other value occurs).
     *
     * Supports value (\a ipl = IPL_VAL, default), bounds (\a ipl = IPL_BND),
     * and domain consistency (\a ipl = IPL_DOM).
     *
     * Throws an exception of type Int::ArgumentSame, if \a x contains
     * the same unassigned variable multiply.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a c and \a v are of different size.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, const IntVarArgs& c, const IntArgs& v,
                                 IntPropLevel ipl = IPL_DEF);

    /** \brief Posts a global count (cardinality) constraint
     *
     * Posts the constraint that
     * \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=v_j\}\in c_j\f$ and
     * \f$ \bigcup_i \{x_i\} \subseteq \bigcup_j \{v_j\}\f$
     * (no other value occurs).
     *
     * Supports value (\a ipl = IPL_VAL, default), bounds (\a ipl = IPL_BND),
     * and domain consistency (\a ipl = IPL_DOM).
     *
     * Throws an exception of type Int::ArgumentSame, if \a x contains
     * the same unassigned variable multiply.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a c and \a v are of different size.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, const IntSetArgs& c, const IntArgs& v,
                                 IntPropLevel ipl = IPL_DEF);

    /** \brief Posts a global count (cardinality) constraint
     *
     * Posts the constraint that
     * \f$\#\{i\in\{0,\ldots,|x|-1\}\;|\;x_i=v_j\}\in c\f$ and
     * \f$ \bigcup_i \{x_i\} \subseteq \bigcup_j \{v_j\}\f$
     * (no other value occurs).
     *
     * Supports value (\a ipl = IPL_VAL, default), bounds (\a ipl = IPL_BND),
     * and domain consistency (\a ipl = IPL_DOM).
     *
     * Throws an exception of type Int::ArgumentSame, if \a x contains
     * the same unassigned variable multiply.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a c and \a v are of different size.
     */
    GECODE_INT_EXPORT void count(Home home, const IntVarArgs& x, const IntSet& c, const IntArgs& v,
                                 IntPropLevel ipl = IPL_DEF);

    //@}

    /**
     * \defgroup TaskModelIntNValues Number of values constraints
     * \ingroup TaskModelInt
     *
     * The number of values constraints perform propagation
     * following: C. Bessiere, E. Hebrard, B. Hnich, Z. Kiziltan,
     * and T. Walsh, Filtering Algorithms for the NValue
     * Constraint, Constraints, 11(4), 271-293, 2006.
     */

    //@{
    /** \brief Post propagator for \f$\#\{x_0,\ldots,x_{|x|-1}\}\sim_{irt} y\f$
     *
     */
    GECODE_INT_EXPORT void nvalues(Home home, const IntVarArgs& x, IntRelType irt, int y, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\#\{x_0,\ldots,x_{|x|-1}\}\sim_{irt} y\f$
     *
     */
    GECODE_INT_EXPORT void nvalues(Home home, const IntVarArgs& x, IntRelType irt, IntVar y,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\#\{x_0,\ldots,x_{|x|-1}\}\sim_{irt} y\f$
     *
     */
    GECODE_INT_EXPORT void nvalues(Home home, const BoolVarArgs& x, IntRelType irt, int y, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\#\{x_0,\ldots,x_{|x|-1}\}\sim_{irt} y\f$
     *
     */
    GECODE_INT_EXPORT void nvalues(Home home, const BoolVarArgs& x, IntRelType irt, IntVar y,
                                   IntPropLevel ipl = IPL_DEF);
    //@}

    /**
     * \defgroup TaskModelIntSequence Sequence constraints
     * \ingroup TaskModelInt
     */

    //@{
    /** \brief Post propagator for \f$\operatorname{sequence}(x,s,q,l,u)\f$
     *
     * Posts a domain consistent propagator for the constraint
     * \f$\bigwedge_{i=0}^{|x|-q}
     *      \operatorname{among}(\langle x_i,\ldots,x_{i+q-1}\rangle,s,l,u)\f$
     * where the among constraint is defined as
     * \f$l\leq\#\{j\in\{i,\ldots,i+q-1\}\;|\;x_j\in s\} \leq u\f$.
     *
     * Throws the following exceptions:
     *  - Of type Int::TooFewArguments, if \f$|x|=0\f$.
     *  - Of type Int::ArgumentSame, if \a x contains
     *    the same unassigned variable multiply.
     *  - Of type Int::OutOfRange, if \f$q < 1 \vee q > |x|\f$.
     */
    GECODE_INT_EXPORT void sequence(Home home, const IntVarArgs& x, const IntSet& s, int q, int l, int u,
                                    IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$\operatorname{sequence}(x,s,q,l,u)\f$
     *
     * Posts a domain consistent propagator for the constraint
     * \f$\bigwedge_{i=0}^{|x|-q}
     *      \operatorname{among}(\langle x_i,\ldots,x_{i+q-1}\rangle,s,l,u)\f$
     * where the among constraint is defined as
     * \f$l\leq\#\{j\in\{i,\ldots,i+q-1\}\;|\;x_j\in s\} \leq u\f$.
     *
     * Throws the following exceptions:
     *  - Of type Int::TooFewArguments, if \f$|x|=0\f$.
     *  - Of type Int::ArgumentSame, if \a x contains
     *    the same unassigned variable multiply.
     *  - Of type Int::OutOfRange, if \f$q < 1 \vee q > |x|\f$.
     */
    GECODE_INT_EXPORT void sequence(Home home, const BoolVarArgs& x, const IntSet& s, int q, int l, int u,
                                    IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Post a sliding sequence constraint on \a x
     *
     * Each complete window of size \a q, including windows completed after
     * posting, contains between \a l and \a u values from \a s. A list shorter
     * than \a q has no complete windows and satisfies the constraint.
     * Domain filtering is enforced for each window separately; \a ipl is ignored.
     *
     * \ingroup TaskModelIntSequence
     */
    GECODE_INT_EXPORT void sequence(Home home, OpenIntVarList x, const IntSet& s, int q, int l, int u,
                                    IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Constrain the sum of every complete window in \a x
     *
     * Each complete window of size \a q, including windows completed after
     * posting, has a sum between \a l and \a u. A list shorter than \a q has no
     * complete windows and satisfies the constraint.
     * Unequal bounds use bounds propagation. For equality, \a ipl selects
     * bounds or domain propagation; the default is domain propagation for
     * windows of size at most two and bounds propagation for larger windows.
     *
     * \ingroup TaskModelIntSequence
     */
    GECODE_INT_EXPORT void sliding_sum(Home home, OpenIntVarList x, int q, int l, int u, IntPropLevel ipl = IPL_DEF);

    //@}

    /**
     * \defgroup TaskModelIntExt Extensional constraints
     * \ingroup TaskModelInt
     *
     * Extensional constraints support different ways of how the
     * extensionally defined relation between the variables is defined.
     * Examples include specification by a %DFA or a table.
     *
     * A %DFA can be defined by a regular expression, for regular expressions
     * see the module MiniModel.
     */

    /**
     * \brief Finite automaton with deterministic construction by default
     *
     * The constructors and init() require deterministic transitions.
     * Use nfa() to retain nondeterministic transitions without determinization
     * or minimization. Every transition consumes one symbol; epsilon
     * transitions are not supported.
     *
     * After initialization, the start state is always zero.
     * The final states are contiguous ranging from the first to the
     * last final state.
     *
     * \ingroup TaskModelIntExt
     */
    class DFA : public SharedHandle {
    private:
        /// Implementation of DFA
        class DFAI;
        /// Test whether DFA is equal to \a d
        GECODE_INT_EXPORT
        bool equal(const DFA& d) const;

    public:
        /// Specification of a %DFA transition
        class Transition {
        public:
            int i_state; ///< input state
            int symbol;  ///< symbol
            int o_state; ///< output state
            /// Default constructor
            Transition();
            /// Initialize members
            Transition(int i_state0, int symbol0, int o_state0);
        };
        /// Iterator for %DFA transitions (sorted by symbols)
        class Transitions {
        private:
            /// Current transition
            const Transition* c_trans;
            /// End of transitions
            const Transition* e_trans;

        public:
            /// Initialize to all transitions of DFA \a d
            Transitions(const DFA& d);
            /// Initialize to transitions of DFA \a d for symbol \a n
            Transitions(const DFA& d, int n);
            /// Test whether iterator still at a transition
            bool operator()() const;
            /// Move iterator to next transition
            void operator++();
            /// Return in-state of current transition
            int i_state() const;
            /// Return symbol of current transition
            int symbol() const;
            /// Return out-state of current transition
            int o_state() const;
        };
        /// Iterator for %DFA symbols
        class Symbols {
        private:
            /// Current transition
            const Transition* c_trans;
            /// End of transitions
            const Transition* e_trans;

        public:
            /// Initialize to symbols of DFA \a d
            Symbols(const DFA& d);
            /// Test whether iterator still at a symbol
            bool operator()() const;
            /// Move iterator to next symbol
            void operator++();
            /// Return current symbol
            int val() const;
        };
        /**
         * \brief Initialize DFA
         *
         * - Start state is given by \a s.
         * - %Transitions are described by \a t, where the last element
         *   must have -1 as value for \c i_state.
         * - Final states are given by \a f, where the last final element
         *   must be -1.
         * - Minimizes the DFA, if \a minimize is true.
         * - Note that the transitions must be deterministic.
         */
        GECODE_INT_EXPORT
        void init(int s, Transition t[], int f[], bool minimize = true);

        friend class Transitions;
        /// Initialize for DFA accepting the empty word
        DFA() = default;
        /**
         * \brief Initialize DFA
         *
         * - Start state is given by \a s.
         * - %Transitions are described by \a t, where the last element
         *   must have -1 as value for \c i_state.
         * - Final states are given by \a f, where the last final element
         *   must be -1.
         * - Minimizes the DFA, if \a minimize is true.
         * - Note that the transitions must be deterministic.
         */
        GECODE_INT_EXPORT
        DFA(int s, Transition t[], int f[], bool minimize = true);
        /**
         * \brief Initialize DFA
         *
         * - Start state is given by \a s.
         * - %Transitions are described by \a t.
         * - Final states are given by \a f.
         * - Minimizes the DFA, if \a minimize is true.
         * - Note that the transitions must be deterministic.
         */
        GECODE_INT_EXPORT
        DFA(int s, std::initializer_list<Transition> t, std::initializer_list<int> f, bool minimize = true);
        /**
         * \brief Construct a nondeterministic finite automaton
         *
         * Start state is \a s. The last transition in \a t must have -1 as
         * its input state, and the last final state in \a f must be -1.
         * Multiple transitions may share an input state and symbol.
         * Every transition consumes one symbol; epsilon transitions are not
         * supported. Unreachable states are removed, but the automaton is
         * neither determinized nor minimized.
         */
        GECODE_INT_EXPORT
        static DFA nfa(int s, Transition t[], int f[]);
        /**
         * \brief Construct a nondeterministic finite automaton from lists
         *
         * Start state is \a s, transitions are \a t, and final states are
         * \a f. No sentinel elements are needed. As for the array overload,
         * nondeterminism is retained and epsilon transitions are not supported.
         */
        GECODE_INT_EXPORT
        static DFA nfa(int s, std::initializer_list<Transition> t, std::initializer_list<int> f);
        /// Initialize by DFA \a d (DFA is shared)
        DFA(const DFA& d) = default;
        /// Test whether DFA is equal to \a d
        GECODE_INT_EXPORT
        bool operator==(const DFA& d) const;
        /// Return the number of states
        int n_states() const;
        /// Return the number of transitions
        int n_transitions() const;
        /// Return the number of symbols
        unsigned int n_symbols() const;
        /// Return maximal degree (in-degree and out-degree) of any state
        unsigned int max_degree() const;
        /// Return the number of the first final state
        int final_fst() const;
        /// Return the number of the last final state
        int final_lst() const;
        /// Return smallest symbol in DFA
        int symbol_min() const;
        /// Return largest symbol in DFA
        int symbol_max() const;
        /// Return hash key
        std::size_t hash() const;
    };

} // namespace Gecode

#include <gecode/int/extensional/dfa.hpp>

namespace Gecode::Int::Extensional {

    class TupleSetAccess;

} // namespace Gecode::Int::Extensional

namespace Gecode {

    /**
     * \brief Support representation selection for extensional tuple sets
     *
     * The selector controls which support representation is materialized by
     * TupleSet::finalize(ExtensionalPropKind). Tuple-set posting dispatches to
     * the propagator for the concrete representation stored in the tuple set.
     * During finalization, EPK_AUTO selects dense or compressed support
     * according to the normal size and density policy; it never selects sparse
     * support.
     *
     * \ingroup TaskModelIntExt
     */
    enum class ExtensionalPropKind {
        EPK_AUTO,            ///< Select dense or compressed representation automatically
        EPK_DENSE,           ///< Use dense support representation
        EPK_SPARSE,          ///< Use sparse support representation
        EPK_DENSE_COMPRESSED ///< Use compressed dense support representation
    };
    /// Select dense or compressed representation automatically
    static constexpr ExtensionalPropKind EPK_AUTO = ExtensionalPropKind::EPK_AUTO;
    /// Use dense support representation
    static constexpr ExtensionalPropKind EPK_DENSE = ExtensionalPropKind::EPK_DENSE;
    /// Use sparse support representation
    static constexpr ExtensionalPropKind EPK_SPARSE = ExtensionalPropKind::EPK_SPARSE;
    /// Use compressed dense support representation
    static constexpr ExtensionalPropKind EPK_DENSE_COMPRESSED = ExtensionalPropKind::EPK_DENSE_COMPRESSED;

    /** \brief Class representing a set of tuples.
     *
     * A TupleSet is used for storing an extensional representation of a
     * constraint. After a TupleSet is finalized, no more tuples may be
     * added to it.
     *
     * \ingroup TaskModelIntExt
     */
    class TupleSet : public SharedHandle {
        friend class Int::Extensional::TupleSetAccess;

    public:
        /** \brief Type of a tuple
         *
         * The arity of the tuple is left implicit.
         */
        using Tuple = int*;
        /// Import bit set data type
        using BitSetData = Gecode::Support::BitSetData;
        /// Compressed support data for one tuple-word block
        class CSupportWord {
        public:
            unsigned int widx; ///< Word index in tuple-word array
            BitSetData bits;   ///< Support bits in that word
        };
        /// Range information
        class Range {
        public:
            /// Minimum value
            int min;
            /// Maximum value
            int max;
            /// Begin of supports
            BitSetData* s;
            /// Return the width
            unsigned int width() const;
            /**
             * \brief Return the dense supports for value \a n
             *
             * Returns \c nullptr if the tuple set does not use the dense
             * representation.
             */
            const BitSetData* supports(unsigned int n_words, int n) const;
        };

    protected:
        /// Data about values in the table
        class ValueData {
        public:
            /// Number of ranges
            unsigned int n;
            /// Ranges
            Range* r;
            /// Base support id for each range (sparse and compressed only)
            unsigned int* base;
            /// Find start range for value \a k
            unsigned int start(int k) const;
        };
        /**
         * \brief Data stored for a Table
         *
         */
        class GECODE_VTABLE_EXPORT Data : public SharedHandle::Object {
        protected:
            /// Initial number of free tuples
            static const int n_initial_free = 1024;

        public:
            /// Tuple set lifecycle state and finalized representation
            enum class State { TS_BUILDING, TS_FAILED, TS_DENSE, TS_SPARSE, TS_DENSE_COMPRESSED };
            using enum State;

            /// Arity
            int arity;
            /// Number of words for support
            unsigned int n_words;
            /// Number of Tuples
            int n_tuples;
            /// Number of free tuple entries of arity
            int n_free;
            /// Smallest value
            int min;
            /// Largest value
            int max;
            /// Hash key
            std::size_t key;
            /// Tuple data
            int* td;
            /// Value data
            ValueData* vd;
            /// Pointer to all ranges
            Range* range;
            /// Pointer to all range support ids
            unsigned int* range_base;
            /// Pointer to all support data
            BitSetData* support;
            /// Tuple set lifecycle state and finalized representation
            State state;
            /// Number of sparse support values
            unsigned int sparse_n_vals;
            /// Sparse support offsets (size sparse_n_vals+1)
            unsigned int* sparse_offsets;
            /// Sparse support tuple ids (size arity*n_tuples)
            unsigned int* sparse_tuples;
            /// Tuple cell to sparse support id map (size arity*n_tuples)
            unsigned int* sparse_tv;
            /// Compressed support offsets (size n_vals+1)
            unsigned int* compressed_offsets;
            /// Compressed support words (size compressed_n_entries)
            CSupportWord* compressed_words;
            /// Number of compressed support entries
            unsigned int compressed_n_entries;

            /// Return newly added tuple
            Tuple add();
            /// Return tuple with number \a i
            Tuple get(int i) const;
            /// Set bit \a i in bitset data \a d
            static void set(BitSetData* d, unsigned int i);
            /// Get bit \a i in bitset data \a d
            static bool get(const BitSetData* d, unsigned int i);
            /// Map tuple address to index
            unsigned int tuple_to_index(Tuple t) const;
            /// Return first range for position \a i
            const Range* fst(int i) const;
            /// Return last range for position \a i
            const Range* lst(int i) const;
            /// Finalize datastructure (disallows additions of more Tuples)
            GECODE_INT_EXPORT
            void finalize();
            /// Finalize datastructure (disallows additions of more Tuples)
            GECODE_INT_EXPORT
            void finalize(ExtensionalPropKind epk);
            /// Resize tuple data
            GECODE_INT_EXPORT
            void resize();
            /// Release partially or fully constructed support data
            void clear_support();
            /// Select the state for an empty finalized tuple set
            State empty_state(ExtensionalPropKind epk) const;
            /// Select the finalized state for the computed table layout
            State select_state(ExtensionalPropKind epk, bool dense_possible, bool sparse_possible,
                               bool compressed_possible, bool support_bits_sparse,
                               unsigned long long dense_bytes) const;
            /// Is datastructure finalized
            bool finalized() const;
            /// Has finalization failed
            bool failed() const;
            /// Is datastructure no longer mutable
            bool terminal() const;

            /// Initialize as empty tuple set with arity \a a
            Data(int a);
            /// Delete implementation
            GECODE_INT_EXPORT
            ~Data() override;
        };

        /// Get data (must be initialized and finalized)
        Data& data() const;
        /// Get raw data (must be initialized)
        Data& raw() const;
        /// Add tuple \a t to tuple set
        GECODE_INT_EXPORT
        void _add(const IntArgs& t);
        /// Test whether tuple set is equal to \a t
        GECODE_INT_EXPORT
        bool equal(const TupleSet& t) const;

    public:
        /// \name Initialization
        //@{
        /// Construct an uninitialized tuple set
        TupleSet() = default;
        /// Initialize for a tuple set with arity \a a
        GECODE_INT_EXPORT
        TupleSet(int a);
        /// Initialize an uninitialized tuple set
        GECODE_INT_EXPORT
        void init(int a);
        /// Initialize by TupleSet \a t (tuple set is shared)
        GECODE_INT_EXPORT
        TupleSet(const TupleSet& t) = default;
        /// Assignment operator
        GECODE_INT_EXPORT
        TupleSet& operator=(const TupleSet& t);
        /// Initialize with DFA \a dfa for arity \a a using dense supports
        GECODE_INT_EXPORT
        TupleSet(int a, const DFA& dfa);
        /// Initialize with DFA \a dfa for arity \a a and representation \a epk
        GECODE_INT_EXPORT
        TupleSet(int a, const DFA& dfa, ExtensionalPropKind epk);
        /// Test whether tuple set has been initialized
        operator bool() const;
        /// Test whether tuple set is equal to \a t
        bool operator==(const TupleSet& t) const;
        /**
         * \brief Test whether tuple set is different from \a t
         *
         * Kept although C++20 rewrites \c != from \c ==: without it, the
         * reversed \c == candidates make \c true \c != \c t ambiguous,
         * because the implicit \c int constructor competes with the
         * implicit \c bool conversion.
         */
        bool operator!=(const TupleSet& t) const;
        //@}

        /// \name Addition and finalization
        //@{
        /// Add tuple \a t to tuple set
        TupleSet& add(const IntArgs& t);
        /// Is tuple set successfully finalized
        bool finalized() const;
        /**
         * \brief Has tuple-set finalization failed
         *
         * A failed tuple set is terminal: no tuples can be added and
         * finalization cannot be attempted again.
         */
        bool failed() const;
        /// Finalize tuple set with dense support data
        void finalize();
        /// Finalize tuple set with representation \a epk
        /**
         * Explicit representation selection materializes only the selected
         * support representation. EPK_AUTO selects dense or compressed support
         * according to the normal size and density policy and never selects
         * sparse support. Tuple-set posting uses the selected concrete
         * representation.
         * If finalization throws, the tuple set is terminal and failed().
         */
        void finalize(ExtensionalPropKind epk);
        //@}

        /// \name Tuple access
        //@{
        /// Arity of tuple set
        int arity() const;
        /// Number of tuples
        int tuples() const;
        /// Return number of required bit set words
        unsigned int words() const;
        /// Get tuple \a i
        Tuple operator[](int i) const;
        /// Return minimal value in all tuples
        int min() const;
        /// Return maximal value in all tuples
        int max() const;
        /// Return hash key
        std::size_t hash() const;
        /// Return materialized tuple-set representation
        ExtensionalPropKind representation() const;

    private:
        /// Return number of sparse support values
        unsigned int sparse_values() const;
        /// Return tuple-value sparse ids (size tuples()*arity())
        const unsigned int* sparse_tuple_value_ids() const;
        /// Return sparse support offsets (size sparse_values()+1)
        const unsigned int* sparse_support_offsets() const;
        /// Return support id for position/value, false if absent
        bool support_id(int p, int n, unsigned int& gid) const;
        /// Return sparse support tuple id range for position/value, false if absent
        bool sparse_support(int p, int n, const unsigned int*& b, const unsigned int*& e, unsigned int& gid) const;
        /// Return compressed support words for position/value, false if absent
        bool dense_compressed_support(int p, int n, const CSupportWord*& b, const CSupportWord*& e) const;

    public:
        //@}

        /// \name Range access and iteration
        //@{
        /// Return first range for position \a i
        const Range* fst(int i) const;
        /// Return last range for position \a i
        const Range* lst(int i) const;
        /// Iterator over ranges
        class Ranges {
        protected:
            /// Current range
            const Range* c;
            /// Last range
            const Range* l;

        public:
            /// \name Constructors and initialization
            //@{
            /// Initialize for column \a i
            Ranges(const TupleSet& ts, int i);
            //@}

            /// \name Iteration control
            //@{
            /// Test whether iterator is still at a range
            bool operator()() const;
            /// Move iterator to next range (if possible)
            void operator++();
            //@}

            /// \name %Range access
            //@{
            /// Return smallest value of range
            int min() const;
            /// Return largest value of range
            int max() const;
            /// Return width of range (distance between minimum and maximum)
            unsigned int width() const;
            //@}
        };
        //@}
    };

    namespace Int::Extensional {

        /// Internal access to finalized tuple-set support representations
        class TupleSetAccess {
        public:
            /// Return number of sparse support values
            static unsigned int sparse_values(const TupleSet& ts);
            /// Return tuple-value sparse ids
            static const unsigned int* sparse_tuple_value_ids(const TupleSet& ts);
            /// Return sparse support offsets
            static const unsigned int* sparse_support_offsets(const TupleSet& ts);
            /// Return support id for position/value
            static bool support_id(const TupleSet& ts, int p, int n, unsigned int& gid);
            /// Return sparse support tuple id range for position/value
            static bool sparse_support(const TupleSet& ts, int p, int n, const unsigned int*& b, const unsigned int*& e,
                                       unsigned int& gid);
            /// Return compressed support words for position/value
            static bool dense_compressed_support(const TupleSet& ts, int p, int n, const TupleSet::CSupportWord*& b,
                                                 const TupleSet::CSupportWord*& e);
        };

    } // namespace Int::Extensional

} // namespace Gecode

#include <gecode/int/extensional/tuple-set.hpp>

namespace Gecode {

    /**
     * \brief Post domain consistent propagator for extensional constraint described by a DFA
     *
     * The elements of \a x must be a word of the language described by
     * the automaton \a d, which may be constructed with DFA::nfa().
     *
     * Throws an exception of type Int::ArgumentSame, if \a x contains
     * the same unassigned variable multiply. If shared occurrences of variables
     * are required, unshare should be used.
     *
     * \ingroup TaskModelIntExt
     */
    GECODE_INT_EXPORT void extensional(Home home, const IntVarArgs& x, const DFA& d, IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Post domain consistent propagator for extensional constraint described by a DFA
     *
     * The elements of \a x must be a word of the language described by
     * the automaton \a d, which may be constructed with DFA::nfa().
     *
     * Throws an exception of type Int::ArgumentSame, if \a x contains
     * the same unassigned variable multiply. If shared occurrences of variables
     * are required, unshare should be used.
     *
     * \ingroup TaskModelIntExt
     */
    GECODE_INT_EXPORT void extensional(Home home, const BoolVarArgs& x, const DFA& d, IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Post an open regular-language constraint
     *
     * While \a x is open, its materialized prefix must have a continuation
     * accepted by \a d within the maximum length of \a x. Future variable domains
     * and holes in the length domain are not used to filter these continuations.
     * Once its length equals its materialized size, the complete list must be
     * accepted by \a d.
     *
     * \ingroup TaskModelIntExt
     */
    GECODE_INT_EXPORT void extensional(Home home, OpenIntVarList x, const DFA& d, IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Post an open regular-language constraint on Boolean variables
     *
     * As for integer lists, the materialized prefix must have an accepted
     * continuation within its maximum length while open, and the complete
     * list must be accepted when closed.
     *
     * \ingroup TaskModelIntExt
     */
    GECODE_INT_EXPORT void extensional(Home home, OpenBoolVarList x, const DFA& d, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$x\in t\f$.
     *
     * \li Supports domain consistency (\a ipl = IPL_DOM, default) only.
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a t are of different size.
     * \li Throws an exception of type Int::NotYetFinalized, if the tuple
     *     set \a t has not been finalized.
     *
     * \ingroup TaskModelIntExt
     */
    void extensional(Home home, const IntVarArgs& x, const TupleSet& t, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$x\in t\f$ or \f$x\not\in t\f$.
     *
     * \li If \a pos is true, it posts a propagator for \f$x\in t\f$
     *     and otherwise for \f$x\not\in t\f$.
     * \li Supports domain consistency (\a ipl = IPL_DOM, default) only.
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a t are of different size.
     * \li Throws an exception of type Int::NotYetFinalized, if the tuple
     *     set \a t has not been finalized.
     *
     * \ingroup TaskModelIntExt
     */
    GECODE_INT_EXPORT void extensional(Home home, const IntVarArgs& x, const TupleSet& t, bool pos,
                                       IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$(x\in t)\equiv r\f$.
     *
     * \li Supports domain consistency (\a ipl = IPL_DOM, default) only.
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a t are of different size.
     * \li Throws an exception of type Int::NotYetFinalized, if the tuple
     *     set \a t has not been finalized.
     *
     * \ingroup TaskModelIntExt
     */
    void extensional(Home home, const IntVarArgs& x, const TupleSet& t, Reify r, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$(x\in t)\equiv r\f$ or \f$(x\not\in t)\equiv r\f$.
     *
     * \li If \a pos is true, it posts a propagator for \f$(x\in t)\equiv r\f$
     *     and otherwise for \f$(x\not\in t)\equiv r\f$.
     * \li Supports domain consistency (\a ipl = IPL_DOM, default) only.
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a t are of different size.
     * \li Throws an exception of type Int::NotYetFinalized, if the tuple
     *     set \a t has not been finalized.
     *
     * \ingroup TaskModelIntExt
     */
    GECODE_INT_EXPORT void extensional(Home home, const IntVarArgs& x, const TupleSet& t, bool pos, Reify r,
                                       IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$x\in t\f$.
     *
     * \li Supports domain consistency (\a ipl = IPL_DOM, default) only.
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a t are of different size.
     * \li Throws an exception of type Int::NotYetFinalized, if the tuple
     *     set \a t has not been finalized.
     *
     * \ingroup TaskModelIntExt
     */
    void extensional(Home home, const BoolVarArgs& x, const TupleSet& t, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$x\in t\f$ or \f$x\not\in t\f$.
     *
     * \li If \a pos is true, it posts a propagator for \f$x\in t\f$
     *     and otherwise for \f$x\not\in t\f$.
     * \li Supports domain consistency (\a ipl = IPL_DOM, default) only.
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a t are of different size.
     * \li Throws an exception of type Int::NotYetFinalized, if the tuple
     *     set \a t has not been finalized.
     *
     * \ingroup TaskModelIntExt
     */
    GECODE_INT_EXPORT void extensional(Home home, const BoolVarArgs& x, const TupleSet& t, bool pos,
                                       IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$(x\in t)\equiv r\f$.
     *
     * \li Supports domain consistency (\a ipl = IPL_DOM, default) only.
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a t are of different size.
     * \li Throws an exception of type Int::NotYetFinalized, if the tuple
     *     set \a t has not been finalized.
     *
     * \ingroup TaskModelIntExt
     */
    void extensional(Home home, const BoolVarArgs& x, const TupleSet& t, Reify r, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$(x\in t)\equiv r\f$ or \f$(x\not\in t)\equiv r\f$.
     *
     * \li If \a pos is true, it posts a propagator for \f$(x\in t)\equiv r\f$
     *     and otherwise for \f$(x\not\in t)\equiv r\f$.
     * \li Supports domain consistency (\a ipl = IPL_DOM, default) only.
     * \li Throws an exception of type Int::ArgumentSizeMismatch, if
     *     \a x and \a t are of different size.
     * \li Throws an exception of type Int::NotYetFinalized, if the tuple
     *     set \a t has not been finalized.
     *
     * \ingroup TaskModelIntExt
     */
    GECODE_INT_EXPORT void extensional(Home home, const BoolVarArgs& x, const TupleSet& t, bool pos, Reify r,
                                       IntPropLevel ipl = IPL_DEF);

} // namespace Gecode

#include <gecode/int/extensional.hpp>

namespace Gecode {

    /**
     * \defgroup TaskModelIntMinDistance Minimum distance constraints
     * \ingroup TaskModelInt
     */
    //@{
    /** \brief Shared distances between indexed sites
     *
     * Distances are nonnegative, symmetric, and zero on the diagonal.
     * No triangle inequality is required. Site indices range from zero to
     * size()-1. Matrix entries or a callable are shared across propagators,
     * clones, and search threads.
     */
    class IntDistance : public SharedHandle {
    protected:
        /// Shared matrix or callable
        class Data : public SharedHandle::Object {
        public:
            const int n;                                 ///< Number of sites
            const IntSharedArray matrix;                 ///< Row-major matrix, empty for a callable
            const std::function<int(int, int)> function; ///< Computed distance
            Data(int n, const IntArgs& matrix);
            Data(int n, std::function<int(int, int)> function);
            ~Data() override;
        };

    public:
        /** \brief Copy and validate an \a n by \a n row-major distance matrix
         *
         * Throws Int::OutOfLimits for invalid sizes or distances,
         * Int::ArgumentSizeMismatch for a wrong number of entries, and
         * Int::IllegalOperation for asymmetry or a nonzero diagonal.
         */
        GECODE_INT_EXPORT IntDistance(int n, const IntArgs& matrix);
        /** \brief Compute distances on demand for \a n sites
         *
         * The callable must return a stable, symmetric, nonnegative distance
         * within Int::Limits, and zero for equal indices. It must own or share
         * its captured data, be safe for concurrent calls, and not depend on a
         * Space. Construction does not evaluate it or materialize a matrix.
         * Results are checked for range and a zero diagonal when evaluated;
         * symmetry is the caller's responsibility.
         * Throws Int::OutOfLimits for an invalid site count and InvalidFunction
         * for an empty callable.
         */
        GECODE_INT_EXPORT IntDistance(int n, std::function<int(int, int)> function);
        /// Number of sites
        int size() const;
        /// Distance between valid indices \a a and \a b
        int operator()(int a, int b) const;
    };

    /// Organization of forward-bound minimum-distance propagation
    enum class MinDistancePropKind {
        MDP_DECOMPOSED, ///< One propagator per selected-position pair
        MDP_SINGLE      ///< One propagator with advisors and cached pair maxima
    };
    /// One propagator per selected-position pair
    static constexpr MinDistancePropKind MDP_DECOMPOSED = MinDistancePropKind::MDP_DECOMPOSED;
    /// One propagator with advisors and cached pair maxima
    static constexpr MinDistancePropKind MDP_SINGLE = MinDistancePropKind::MDP_SINGLE;

    /** \brief Post \f$z=\min_{i<j}d(x_i,x_j)\f$
     *
     * The default organization is MDP_SINGLE.
     * Uses forward pruning from assigned endpoints and pairwise upper bounds
     * on \a z. Both organizations implement the same filtering. MDP_DECOMPOSED
     * retains separate actors and failure counts; MDP_SINGLE retains one
     * actor, linear advisor state, and a quadratic array of pair witnesses.
     * This is incomplete propagation, not full bounds or domain consistency.
     *
     * The forward-bound and conflict-matching algorithms follow
     * M. Z. Lagerkvist, Propagation Algorithms for the Minimum-Distance
     * Constraint over Selected Points, ModRef 2026.
     *
     * A separate greedy conflict-matching upper bound is enabled by default.
     * IPL_BASIC disables it; IPL_ADVANCED and IPL_BASIC_ADVANCED enable it
     * together with forward propagation. The matching certificate is weakly
     * monotonic and may miss pruning. It uses integer thresholds and O(d.size())
     * temporary storage, without constructing a graph or distance-level array.
     *
     * Domains in \a x are restricted to valid site indices; repeated sites
     * and repeated variables are permitted. Post distinctness separately when
     * needed. Throws Int::TooFewArguments if fewer than two positions are
     * given, and Int::IllegalOperation for an unknown organization.
     */
    GECODE_INT_EXPORT void minimum_distance(Home home, const IntVarArgs& x, IntVar z, const IntDistance& d,
                                            IntPropLevel ipl = IPL_DEF, MinDistancePropKind kind = MDP_SINGLE);
    /** \brief Post the minimum-distance relation with pair requirements
     *
     * In addition, requires \f$d(x_i,x_j)\geq r_{ij}\f$. The \a r matrix is
     * row-major, symmetric, nonnegative, zero on its diagonal, and has
     * x.size() squared entries. Requirements are inclusive. Positions are
     * labelled: ordering them is only a valid symmetry break if requirements
     * are invariant under the corresponding permutations.
     *
     * Has the same propagation and argument requirements as the other
     * overload. Throws Int::ArgumentSizeMismatch for a wrong matrix size,
     * Int::OutOfLimits for invalid requirements, and Int::IllegalOperation
     * for asymmetry or a nonzero diagonal.
     */
    GECODE_INT_EXPORT void minimum_distance(Home home, const IntVarArgs& x, IntVar z, const IntDistance& d,
                                            const IntArgs& r, IntPropLevel ipl = IPL_DEF,
                                            MinDistancePropKind kind = MDP_SINGLE);
    //@}

} // namespace Gecode

#include <gecode/int/min-distance.hpp>

namespace Gecode {

    /**
     * \defgroup TaskModelIntArith Arithmetic constraints
     * \ingroup TaskModelInt
     */

    //@{
    /** \brief Post propagator for \f$ \min\{x_0,x_1\}=x_2\f$
     *
     * Supports both bounds consistency (\a ipl = IPL_BND, default)
     * and domain consistency (\a ipl = IPL_DOM).
     */
    GECODE_INT_EXPORT void min(Home home, IntVar x0, IntVar x1, IntVar x2, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ \min x=y\f$
     *
     * Supports both bounds consistency (\a ipl = IPL_BND, default)
     * and domain consistency (\a ipl = IPL_DOM).
     *
     * If \a x is empty, an exception of type Int::TooFewArguments is thrown.
     */
    GECODE_INT_EXPORT void min(Home home, const IntVarArgs& x, IntVar y, IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Constrain \a y to the minimum of the eventual sequence \a x
     *
     * The eventual sequence must be nonempty. Bounds are enforced as positions
     * appear; at least one variable must equal \a y when the list closes.
     *
     * \ingroup TaskModelIntArith
     */
    GECODE_INT_EXPORT void min(Home home, OpenIntVarList x, IntVar y, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ \max\{x_0,x_1\}=x_2\f$
     *
     * Supports both bounds consistency (\a ipl = IPL_BND, default)
     * and domain consistency (\a ipl = IPL_DOM).
     */
    GECODE_INT_EXPORT void max(Home home, IntVar x0, IntVar x1, IntVar x2, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ \max x=y\f$
     *
     * Supports both bounds consistency (\a ipl = IPL_BND, default)
     * and domain consistency (\a ipl = IPL_DOM).
     *
     * If \a x is empty, an exception of type Int::TooFewArguments is thrown.
     */
    GECODE_INT_EXPORT void max(Home home, const IntVarArgs& x, IntVar y, IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Constrain \a y to the maximum of the eventual sequence \a x
     *
     * The eventual sequence must be nonempty. Bounds are enforced as positions
     * appear; at least one variable must equal \a y when the list closes.
     *
     * \ingroup TaskModelIntArith
     */
    GECODE_INT_EXPORT void max(Home home, OpenIntVarList x, IntVar y, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$ \operatorname{argmin}(x)=y\f$
     *
     * In case of ties, the smallest value for \a y is chosen
     * (provided \a tiebreak is true).
     *
     * If \a x is empty, an exception of type Int::TooFewArguments is thrown.
     * If \a y occurs in \a x, an exception of type Int::ArgumentSame
     * is thrown.
     */
    GECODE_INT_EXPORT void argmin(Home home, const IntVarArgs& x, IntVar y, bool tiebreak = true,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ \operatorname{argmin}(x)+o=y\f$
     *
     * In case of ties, the smallest value for \a y is chosen
     * (provided \a tiebreak is true).
     *
     * If \a x is empty, an exception of type Int::TooFewArguments is thrown.
     * If \a y occurs in \a x, an exception of type Int::ArgumentSame
     * is thrown.
     */
    GECODE_INT_EXPORT void argmin(Home home, const IntVarArgs& x, int o, IntVar y, bool tiebreak = true,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ \operatorname{argmax}(x)=y\f$
     *
     * In case of ties, the smallest value for \a y is chosen
     * (provided \a tiebreak is true).
     *
     * If \a x is empty, an exception of type Int::TooFewArguments is thrown.
     * If \a y occurs in \a x, an exception of type Int::ArgumentSame
     * is thrown.
     */
    GECODE_INT_EXPORT void argmax(Home home, const IntVarArgs& x, IntVar y, bool tiebreak = true,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ \operatorname{argmax}(x)+o=y\f$
     *
     * In case of ties, the smallest value for \a y is chosen
     * (provided \a tiebreak is true).
     *
     * If \a x is empty, an exception of type Int::TooFewArguments is thrown.
     * If \a y occurs in \a x, an exception of type Int::ArgumentSame
     * is thrown.
     */
    GECODE_INT_EXPORT void argmax(Home home, const IntVarArgs& x, int o, IntVar y, bool tiebreak = true,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ \operatorname{argmin}(x)=y\f$
     *
     * In case of ties, the smallest value for \a y is chosen
     * (provided \a tiebreak is true).
     *
     * If \a x is empty, an exception of type Int::TooFewArguments is thrown.
     * If \a y occurs in \a x, an exception of type Int::ArgumentSame
     * is thrown.
     */
    GECODE_INT_EXPORT void argmin(Home home, const BoolVarArgs& x, IntVar y, bool tiebreak = true,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ \operatorname{argmin}(x)-o=y\f$
     *
     * In case of ties, the smallest value for \a y is chosen
     * (provided \a tiebreak is true).
     *
     * If \a x is empty, an exception of type Int::TooFewArguments is thrown.
     * If \a y occurs in \a x, an exception of type Int::ArgumentSame
     * is thrown.
     */
    GECODE_INT_EXPORT void argmin(Home home, const BoolVarArgs& x, int o, IntVar y, bool tiebreak = true,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ \operatorname{argmax}(x)=y\f$
     *
     * In case of ties, the smallest value for \a y is chosen
     * (provided \a tiebreak is true).
     *
     * If \a x is empty, an exception of type Int::TooFewArguments is thrown.
     * If \a y occurs in \a x, an exception of type Int::ArgumentSame
     * is thrown.
     */
    GECODE_INT_EXPORT void argmax(Home home, const BoolVarArgs& x, IntVar y, bool tiebreak = true,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$ \operatorname{argmax}(x)-o=y\f$
     *
     * In case of ties, the smallest value for \a y is chosen
     * (provided \a tiebreak is true).
     *
     * If \a x is empty, an exception of type Int::TooFewArguments is thrown.
     * If \a y occurs in \a x, an exception of type Int::ArgumentSame
     * is thrown.
     */
    GECODE_INT_EXPORT void argmax(Home home, const BoolVarArgs& x, int o, IntVar y, bool tiebreak = true,
                                  IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$ |x_0|=x_1\f$
     *
     * Supports both bounds consistency (\a ipl = IPL_BND, default)
     * and domain consistency (\a ipl = IPL_DOM).
     */
    GECODE_INT_EXPORT void abs(Home home, IntVar x0, IntVar x1, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$x_0\cdot x_1=x_2\f$
     *
     * Supports both bounds consistency (\a ipl = IPL_BND, default)
     * and domain consistency (\a ipl = IPL_DOM).
     */
    GECODE_INT_EXPORT void mult(Home home, IntVar x0, IntVar x1, IntVar x2, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$\gcd(x_0,x_1)=x_2\f$
     *
     * The greatest common divisor is nonnegative, with
     * \f$\gcd(0,0)=0\f$. Negative operands are interpreted by absolute
     * value. Uses sound bounds and algebraic propagation; bounds consistency
     * is not guaranteed. The propagation level \a ipl is currently ignored.
     */
    GECODE_INT_EXPORT void gcd(Home home, IntVar x0, IntVar x1, IntVar x2, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for
     * \f$(\gcd(x_0,x_1)=x_2)\leftrightarrow r\f$
     *
     * Supports all reification modes. The greatest common divisor is
     * nonnegative, with \f$\gcd(0,0)=0\f$. Uses conservative algebraic
     * entailment and disentailment tests. The propagation level \a ipl is
     * currently ignored.
     */
    GECODE_INT_EXPORT void gcd(Home home, IntVar x0, IntVar x1, IntVar x2, Reify r, IntPropLevel ipl = IPL_DEF);

    /** \brief Reify whether \a divisor divides \a dividend
     *
     * Divisibility means that an integer \f$k\f$ exists such that
     * \f$dividend=divisor\cdot k\f$. Consequently, zero divides zero, but
     * zero does not divide a nonzero integer. Supports all reification modes.
     * Uses bounds and conservative algebraic propagation; bounds consistency
     * is not guaranteed. The propagation level \a ipl is currently ignored.
     */
    GECODE_INT_EXPORT void divides(Home home, IntVar divisor, IntVar dividend, Reify r, IntPropLevel ipl = IPL_DEF);

    /** \brief Constrain \a y to the exact product of the variables in \a x
     *
     * The product of an empty array is one.
     * Uses bounds and algebraic propagation, without guaranteeing bounds
     * consistency. The propagation level \a ipl is currently ignored.
     * \ingroup TaskModelInt
     */
    GECODE_INT_EXPORT void product(Home home, const IntVarArgs& x, IntVar y, IntPropLevel ipl = IPL_DEF);

    /** \brief Reify whether \a y is the exact product of the variables in \a x
     *
     * The product of an empty array is one.
     * Supports all reification modes using conservative algebraic tests.
     * The propagation level \a ipl is currently ignored.
     * \ingroup TaskModelInt
     */
    GECODE_INT_EXPORT void product(Home home, const IntVarArgs& x, IntVar y, Reify r, IntPropLevel ipl = IPL_DEF);

    /** \brief Constrain \a y to the product of \a x modulo \a m
     *
     * The modulus \a m must be positive. The result uses the canonical
     * Euclidean residue in the range zero through \a m minus one. The product
     * of an empty array is one.
     * Unlike mod(), a negative product still has a nonnegative residue.
     * Uses bounds and algebraic propagation, without guaranteeing bounds
     * consistency. The propagation level \a ipl is currently ignored.
     * Throws Int::OutOfLimits if \a m is nonpositive or exceeds Int::Limits::max.
     * \ingroup TaskModelInt
     */
    GECODE_INT_EXPORT void product_mod(Home home, const IntVarArgs& x, int m, IntVar y, IntPropLevel ipl = IPL_DEF);

    /** \brief Reify whether \a y is the product of \a x modulo \a m
     *
     * The modulus \a m must be positive. The result uses the canonical
     * Euclidean residue in the range zero through \a m minus one. The product
     * of an empty array is one.
     * Supports all reification modes using conservative algebraic tests,
     * without guaranteeing bounds consistency; \a ipl is currently ignored.
     * Throws Int::OutOfLimits if \a m is nonpositive or exceeds Int::Limits::max,
     * even for an inactive implication.
     * \ingroup TaskModelInt
     */
    GECODE_INT_EXPORT void product_mod(Home home, const IntVarArgs& x, int m, IntVar y, Reify r,
                                       IntPropLevel ipl = IPL_DEF);

    /** \brief Constrain \a y to the product of \a x modulo \a m
     *
     * The variable modulus \a m is constrained to be positive and \a y uses
     * the canonical Euclidean residue, so that \f$0\leq y<m\f$. The product
     * of an empty array is one.
     * Uses bounds and algebraic propagation, without guaranteeing bounds
     * consistency. The propagation level \a ipl is currently ignored.
     * \ingroup TaskModelInt
     */
    GECODE_INT_EXPORT void product_mod(Home home, const IntVarArgs& x, IntVar m, IntVar y, IntPropLevel ipl = IPL_DEF);

    /** \brief Reify whether \a y is the product of \a x modulo \a m
     *
     * The reified proposition includes \f$m>0\f$, the canonical range
     * \f$0\leq y<m\f$, and congruence with the product. The product of an
     * empty array is one.
     * Supports all reification modes using conservative algebraic tests,
     * without guaranteeing bounds consistency; \a ipl is currently ignored.
     * An inactive implication does not constrain the modulus or result.
     * \ingroup TaskModelInt
     */
    GECODE_INT_EXPORT void product_mod(Home home, const IntVarArgs& x, IntVar m, IntVar y, Reify r,
                                       IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$x_0\ \mathrm{div}\ x_1=x_2 \land x_0\ \mathrm{mod}\ x_1 = x_3\f$
     *
     * Supports bounds consistency (\a ipl = IPL_BND, default).
     */
    GECODE_INT_EXPORT void divmod(Home home, IntVar x0, IntVar x1, IntVar x2, IntVar x3, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$x_0\ \mathrm{div}\ x_1=x_2\f$
     *
     * Supports bounds consistency (\a ipl = IPL_BND, default).
     */
    GECODE_INT_EXPORT void div(Home home, IntVar x0, IntVar x1, IntVar x2, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$x_0\ \mathrm{mod}\ x_1=x_2\f$
     *
     * Supports bounds consistency (\a ipl = IPL_BND, default).
     */
    GECODE_INT_EXPORT void mod(Home home, IntVar x0, IntVar x1, IntVar x2, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$x_0^2=x_1\f$
     *
     * Supports both bounds consistency (\a ipl = IPL_BND, default)
     * and domain consistency (\a ipl = IPL_DOM).
     */
    GECODE_INT_EXPORT void sqr(Home home, IntVar x0, IntVar x1, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$\lfloor\sqrt{x_0}\rfloor=x_1\f$
     *
     * Supports both bounds consistency (\a ipl = IPL_BND, default)
     * and domain consistency (\a ipl = IPL_DOM).
     */
    GECODE_INT_EXPORT void sqrt(Home home, IntVar x0, IntVar x1, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$x_0^n=x_1\f$
     *
     * Supports both bounds consistency (\a ipl = IPL_BND, default)
     * and domain consistency (\a ipl = IPL_DOM).
     *
     * Throws an exception of type Int::OutOfLimits, if \a n is
     * negative.
     */
    GECODE_INT_EXPORT void pow(Home home, IntVar x0, int n, IntVar x1, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagator for \f$\lfloor\sqrt[n]{x_0}\rfloor=x_1\f$
     *
     * Supports both bounds consistency (\a ipl = IPL_BND, default)
     * and domain consistency (\a ipl = IPL_DOM).
     *
     * Throws an exception of type Int::OutOfLimits, if \a n is
     * not strictly positive.
     */
    GECODE_INT_EXPORT void nroot(Home home, IntVar x0, int n, IntVar x1, IntPropLevel ipl = IPL_DEF);

    //@}

    /**
     * \defgroup TaskModelIntLI Linear constraints over integer variables
     * \ingroup TaskModelInt
     *
     * All variants for linear constraints over integer variables share
     * the following properties:
     *  - Bounds consistency (over the real numbers) is supported for
     *    all constraints (actually, for disequlities always domain consistency
     *    is used as it is cheaper). Domain consistency is supported for all
     *    non-reified constraint. As bounds consistency for inequalities
     *    coincides with domain consistency, the only
     *    real variation is for linear equations. Domain consistent
     *    linear equations have exponential complexity, so use with care!
     *  - If the integer propagation level IPL_DEF is used as argument
     *    (hence, default propagation) and the linear constraint is sufficiently
     *    simple (two variables with unit coefficients), the domain
     *    consistent propagation is used.
     *  - Variables occurring multiply in the argument arrays are replaced
     *    by a single occurrence: for example, \f$ax+bx\f$ becomes
     *    \f$(a+b)x\f$.
     *  - If in the above simplification the value for \f$(a+b)\f$ (or for
     *    \f$a\f$ and \f$b\f$) exceeds the limits for integers as
     *    defined in Int::Limits, an exception of type
     *    Int::OutOfLimits is thrown.
     *  - Assume the constraint
     *    \f$\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{irt} c\f$.
     *    If  \f$|c|+\sum_{i=0}^{|x|-1}a_i\cdot x_i\f$ exceeds the maximal
     *    available precision (at least \f$2^{48}\f$), an exception of
     *    type Int::OutOfLimits is thrown.
     *  - In all other cases, the created propagators are accurate (that
     *    is, they will not silently overflow during propagation).
     */
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}x_i\sim_{irt} c\f$
     * \ingroup TaskModelIntLI
     */
    GECODE_INT_EXPORT void linear(Home home, const IntVarArgs& x, IntRelType irt, int c, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}x_i\sim_{irt} y\f$
     * \ingroup TaskModelIntLI
     */
    GECODE_INT_EXPORT void linear(Home home, const IntVarArgs& x, IntRelType irt, IntVar y, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}x_i\sim_{irt} c\right)\equiv r\f$
     * \ingroup TaskModelIntLI
     */
    GECODE_INT_EXPORT void linear(Home home, const IntVarArgs& x, IntRelType irt, int c, Reify r,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}x_i\sim_{irt} y\right)\equiv r\f$
     * \ingroup TaskModelIntLI
     */
    GECODE_INT_EXPORT void linear(Home home, const IntVarArgs& x, IntRelType irt, IntVar y, Reify r,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{irt} c\f$
     *
     *  Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a a and \a x are of different size.
     * \ingroup TaskModelIntLI
     */
    GECODE_INT_EXPORT void linear(Home home, const IntArgs& a, const IntVarArgs& x, IntRelType irt, int c,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{irt} y\f$
     *
     *  Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a a and \a x are of different size.
     * \ingroup TaskModelIntLI
     */
    GECODE_INT_EXPORT void linear(Home home, const IntArgs& a, const IntVarArgs& x, IntRelType irt, IntVar y,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{irt} c\right)\equiv r\f$
     *
     *  Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a a and \a x are of different size.
     * \ingroup TaskModelIntLI
     */
    GECODE_INT_EXPORT void linear(Home home, const IntArgs& a, const IntVarArgs& x, IntRelType irt, int c, Reify r,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{irt} y\right)\equiv r\f$
     *
     *  Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a a and \a x are of different size.
     * \ingroup TaskModelIntLI
     */
    GECODE_INT_EXPORT void linear(Home home, const IntArgs& a, const IntVarArgs& x, IntRelType irt, IntVar y, Reify r,
                                  IntPropLevel ipl = IPL_DEF);

    /**
     * \defgroup TaskModelIntLB Linear constraints over Boolean variables
     * \ingroup TaskModelInt
     *
     * All variants for linear constraints over Boolean variables share
     * the following properties:
     *  - Bounds consistency (over the real numbers) is supported for
     *    all constraints (actually, for disequlities always domain consistency
     *    is used as it is cheaper).
     *  - Variables occurring multiply in the argument arrays are replaced
     *    by a single occurrence: for example, \f$ax+bx\f$ becomes
     *    \f$(a+b)x\f$.
     *  - If in the above simplification the value for \f$(a+b)\f$ (or for
     *    \f$a\f$ and \f$b\f$) exceeds the limits for integers as
     *    defined in Int::Limits, an exception of type
     *    Int::OutOfLimits is thrown.
     *  - Assume the constraint
     *    \f$\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{irt} c\f$.
     *    If  \f$|c|+\sum_{i=0}^{|x|-1}a_i\cdot x_i\f$ exceeds the limits
     *    for integers as defined in Int::Limits, an exception of
     *    type Int::OutOfLimits is thrown.
     *  - In all other cases, the created propagators are accurate (that
     *    is, they will not silently overflow during propagation).
     */
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}x_i\sim_{irt} c\f$
     * \ingroup TaskModelIntLB
     */
    GECODE_INT_EXPORT void linear(Home home, const BoolVarArgs& x, IntRelType irt, int c, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}x_i\sim_{irt} c\right)\equiv r\f$
     * \ingroup TaskModelIntLB
     */
    GECODE_INT_EXPORT void linear(Home home, const BoolVarArgs& x, IntRelType irt, int c, Reify r,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}x_i\sim_{irt} y\f$
     * \ingroup TaskModelIntLB
     */
    GECODE_INT_EXPORT void linear(Home home, const BoolVarArgs& x, IntRelType irt, IntVar y,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}x_i\sim_{irt} y\right)\equiv r\f$
     * \ingroup TaskModelIntLB
     */
    GECODE_INT_EXPORT void linear(Home home, const BoolVarArgs& x, IntRelType irt, IntVar y, Reify r,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{irt} c\f$
     *
     *  Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a a and \a x are of different size.
     * \ingroup TaskModelIntLB
     */
    GECODE_INT_EXPORT void linear(Home home, const IntArgs& a, const BoolVarArgs& x, IntRelType irt, int c,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{irt} c\right)\equiv r\f$
     *
     *  Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a a and \a x are of different size.
     * \ingroup TaskModelIntLB
     */
    GECODE_INT_EXPORT void linear(Home home, const IntArgs& a, const BoolVarArgs& x, IntRelType irt, int c, Reify r,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{irt} y\f$
     *
     *  Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a a and \a x are of different size.
     * \ingroup TaskModelIntLB
     */
    GECODE_INT_EXPORT void linear(Home home, const IntArgs& a, const BoolVarArgs& x, IntRelType irt, IntVar y,
                                  IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{irt} y\right)\equiv r\f$
     *
     *  Throws an exception of type Int::ArgumentSizeMismatch, if
     *  \a a and \a x are of different size.
     * \ingroup TaskModelIntLB
     */
    GECODE_INT_EXPORT void linear(Home home, const IntArgs& a, const BoolVarArgs& x, IntRelType irt, IntVar y, Reify r,
                                  IntPropLevel ipl = IPL_DEF);

    /**
     * \defgroup TaskModelIntBinPacking Bin packing constraints
     * \ingroup TaskModelInt
     *
     */
    /** \brief Post propagator for bin packing
     *
     * The variables in \a l are the loads for each bin, whereas the
     * variables in \a b define for each item into which bin it is packed.
     * The integer values \a s define the size of the items.
     *
     * It is propagated that for each \f$j\f$ with \f$0\leq j<|l|\f$ the
     * constraint \f$l_j=\sum_{0\leq i<|b|\wedge b_i=j}s_i\f$ holds and that
     * for each \f$i\f$ with \f$0\leq i<|b|\f$ the constraint
     * \f$0\leq b_i<|l|\f$ holds.
     *
     * Basic and knapsack propagation are based on:
     *   Paul Shaw. A Constraint for Bin Packing. CP 2004.
     * The lower-bound phase uses dual-feasible functions described in:
     *   Tardivo et al. CP for Bin Packing with Multi-Core and GPUs. CP 2024.
     * The propagation level \a ipl controls the amount of filtering:
     *  - \a IPL_BASIC performs basic load and item filtering only.
     *  - \a IPL_ADVANCED performs basic filtering, knapsack filtering using
     *    NoSum, and a small DFF portfolio (CCM1 and MT). It is the default
     *    (\a IPL_DEF).
     *  - \a IPL_FULL performs all of the above and the complete DFF portfolio.
     *
     * Throws the following exceptions:
     *  - Of type Int::ArgumentSizeMismatch if \a b and \a s are not of
     *    the same size.
     *  - Of type Int::ArgumentSame if \a l and \a b share unassigned variables.
     *  - Of type Int::OutOfLimits if \a s contains a negative number.
     *
     * \ingroup TaskModelIntBinPacking
     */
    GECODE_INT_EXPORT void bin_packing(Home home, const IntVarArgs& l, const IntVarArgs& b, const IntArgs& s,
                                       IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for multi-dimensional bin packing
     *
     * In the following \a n refers to the number of items and \a m
     * refers to the number of bins.
     *
     * The multi-dimensional bin-packing constraint enforces that
     * all items are packed into bins
     * \f$b_i\in\{0,\ldots,m-1\}\f$ for \f$0\leq i<n\f$
     * and that the load of each bin corresponds to the items
     * packed into it for each dimension \f$l_{j\cdot
     * d + k} = \sum_{\{i\in\{0,\ldots,n-1\}|
     * b_{j\cdot d+k}=i}\}s_{i\cdot d+k}\f$
     * for \f$0\leq j<m\f$, \f$0\leq k<d\f$
     * Furthermore, the load variables must satisfy the capacity
     * constraints \f$l_{j\cdot d + k} \leq
     * c_k\f$ for \f$0\leq j<m\f$, \f$0\leq k<d\f$.
     *
     * The constraint is implemented by the decomposition
     * introduced in: Stefano Gualandi and Michele Lombardi. A
     * simple and effective decomposition for the multidimensional
     * bin_packing constraint. CP 2013, pages 356--364.
     *
     * Posting the constraint returns a maximal set containing conflicting
     * items that require pairwise different bins.
     *
     * Note that posting the constraint has exponential complexity in the
     * number of items due to the Bron-Kerbosch algorithm used for finding
     * the maximal conflict item sets.
     *
     * The propagation level \a ipl controls the filtering performed by each
     * per-dimension bin-packing propagator:
     *  - \a IPL_BASIC performs basic load and item filtering only.
     *  - \a IPL_ADVANCED performs basic filtering, knapsack filtering using
     *    NoSum, and a small DFF portfolio (CCM1 and MT). It is the default
     *    (\a IPL_DEF).
     *  - \a IPL_FULL performs all of the above and the complete DFF portfolio.
     *
     * Throws the following exceptions:
     *  - Of type Int::ArgumentSizeMismatch if any of the following properties
     *    is violated: \f$|b|=n\f$, \f$|l|=m\cdot d\f$, \f$|s|=n\cdot d\f$,
     *    and \f$|c|=d\f$.
     *  - Of type Int::ArgumentSame if \a l and \a b share unassigned variables.
     *  - Of type Int::OutOfLimits if \a d is less than one or exceeds
     *    Int::Limits::max, or if \a s or \a c contains a negative number.
     *
     * \ingroup TaskModelIntBinPacking
     */
    GECODE_INT_EXPORT IntSet bin_packing(Home home, int d, const IntVarArgs& l, const IntVarArgs& b, const IntArgs& s,
                                         const IntArgs& c, IntPropLevel ipl = IPL_DEF);

    /**
     * \defgroup TaskModelIntGeoPacking Geometrical packing constraints
     * \ingroup TaskModelInt
     *
     * Constraints for modeling geometrical packing problems.
     */
    /** \brief Post propagator for rectangle packing
     *
     * Propagate that no two rectangles as described by the coordinates
     * \a x, and \a y, widths \a w, and heights \a h overlap.
     *
     * Throws the following exceptions:
     *  - Of type Int::ArgumentSizeMismatch if \a x, \a w, \a y, or \a h
     *    are not of the same size.
     *  - Of type Int::OutOfLimits if \a w or \a h contain a negative number.
     *
     * \ingroup TaskModelIntGeoPacking
     */
    GECODE_INT_EXPORT void no_overlap(Home home, const IntVarArgs& x, const IntArgs& w, const IntVarArgs& y,
                                      const IntArgs& h, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for rectangle packing
     *
     * Propagate that no two rectangles as described by the coordinates
     * \a x, and \a y, widths \a w, and heights \a h overlap. The rectangles
     * can be optional, as described by the Boolean variables \a o.
     *
     * Throws the following exceptions:
     *  - Of type Int::ArgumentSizeMismatch if \a x, \a w, \a y, \a h, or \a o
     *    are not of the same size.
     *  - Of type Int::OutOfLimits if \a w or \a h contain a negative number.
     *
     * \ingroup TaskModelIntGeoPacking
     */
    GECODE_INT_EXPORT void no_overlap(Home home, const IntVarArgs& x, const IntArgs& w, const IntVarArgs& y,
                                      const IntArgs& h, const BoolVarArgs& o, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for rectangle packing
     *
     * Propagate that no two rectangles as described by the start coordinates
     * \a x0 and \a y0, widths \a w and heights \a h, and end coordinates
     * \a x1 and \a y1 overlap.
     *
     * Note that the relations \f$x0_i+w_i=x1_i\f$ and \f$y0_i+h_i=y1_i\f$ are
     * not propagated (for \f$0\leq i<|x0|\f$). That is, additional constraints
     * must be posted to enforce that relation.
     *
     * Throws the following exceptions:
     *  - Of type Int::ArgumentSizeMismatch if \a x0, \a x1, \a w,
     *    \a y0, \a y1, or \a h are not of the same size.
     *
     * \ingroup TaskModelIntGeoPacking
     */
    GECODE_INT_EXPORT void no_overlap(Home home, const IntVarArgs& x0, const IntVarArgs& w, const IntVarArgs& x1,
                                      const IntVarArgs& y0, const IntVarArgs& h, const IntVarArgs& y1,
                                      IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator for rectangle packing
     *
     * Propagate that no two rectangles as described by the start coordinates
     * \a x0 and \a y0, widths \a w and heights \a h, and end coordinates
     * \a x1 and \a y1 overlap. The rectangles can be optional, as described
     * by the Boolean variables \a o.
     *
     * Note that the relations \f$x0_i+w_i=x1_i\f$ and \f$y0_i+h_i=y1_i\f$ are
     * not propagated (for \f$0\leq i<|x0|\f$). That is, additional constraints
     * must be posted to enforce that relation.
     *
     * Throws the following exceptions:
     *  - Of type Int::ArgumentSizeMismatch if \a x0, \a x1, \a w,
     *    \a y0, \a y1, or \a h are not of the same size.
     *
     * \ingroup TaskModelIntGeoPacking
     */
    GECODE_INT_EXPORT void no_overlap(Home home, const IntVarArgs& x0, const IntVarArgs& w, const IntVarArgs& x1,
                                      const IntVarArgs& y0, const IntVarArgs& h, const IntVarArgs& y1,
                                      const BoolVarArgs& o, IntPropLevel ipl = IPL_DEF);

    /**
     * \defgroup TaskModelIntScheduling Scheduling constraints
     * \ingroup TaskModelInt
     */
    //@{

    /** \brief Post propagators for ordering two tasks
     *
     * Order two tasks with start times \f$s_0\f$ and \f$s_1\f$ with
     * processing times \f$p_0\f$ and \f$p_1\f$ according to Boolean variable
     * \a b (if \a b is zero \f$s_0\f$ starts before \f$s_1\f$).
     *
     * Throws an exception of Int::OutOfLimits, if the durations or
     * the sum of durations and start times are too large.
     *
     */
    GECODE_INT_EXPORT void order(Home home, IntVar s0, int p0, IntVar s1, int p1, BoolVar b,
                                 IntPropLevel ipl = IPL_DEF);

    /**
     * \brief Post propagators for the cumulatives constraint
     *
     * This function creates propagators for the cumulatives constraint
     * presented in <em>"A new multi-resource cumulatives constraint
     * with negative heights"</em>, Nicolas Beldiceanu and Mats
     * Carlsson, Principles and Practice of Constraint Programming 2002.
     *
     * The constraint models a set of machines and a set of tasks that
     * should be assigned to the machines. The machines have a positive
     * resource limit and the tasks each have a resource usage that can
     * be either positive, negative, or zero. The constraint is enforced
     * over each point in time for a machine where there is at least one
     * task assigned.
     *
     * The propagator does not enforce \f$s_i+p_i=e_i\f$, this constraint
     * has to be posted in addition to ensure consistency of the task bounds.
     *
     * The limit for a machine is either the maximum amount available at
     * any given time (\a at_most = true), or else the least amount to
     * be used (\a at_most = false).
     *
     * \param home current space
     * \param m \f$ m_i \f$ is the machine assigned to task \f$ i \f$
     * \param s \f$ s_i \f$ is the start time assigned to task \f$ i \f$
     * \param p \f$ p_i \f$ is the processing time of task \f$ i \f$
     * \param e \f$ e_i \f$ is the end time assigned to task \f$ i \f$
     * \param u \f$ u_i \f$ is the amount of
     *               resources consumed by task \f$ i \f$
     * \param c \f$ c_r \f$ is the capacity, the amount of resource available
     *              for machine \f$ r \f$
     * \param at_most \a at_most tells if the amount of resources used
     *                for a machine should be less than the limit (\a at_most
     *                = true) or greater than the limit (\a at_most = false)
     * \param ipl Supports value-consistency only (\a ipl = IPL_VAL, default).
     *
     * \exception Int::ArgumentSizeMismatch thrown if the sizes
     *            of the arguments representing tasks does not match.
     * \exception Int::OutOfLimits thrown if any numerical argument is
     *            larger than Int::Limits::max or less than
     *            Int::Limits::min.
     */
    GECODE_INT_EXPORT void cumulatives(Home home, const IntVarArgs& m, const IntVarArgs& s, const IntVarArgs& p,
                                       const IntVarArgs& e, const IntVarArgs& u, const IntArgs& c, bool at_most,
                                       IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagators for the cumulatives constraint.
     *
     * \copydoc cumulatives()
     */
    GECODE_INT_EXPORT void cumulatives(Home home, const IntArgs& m, const IntVarArgs& s, const IntVarArgs& p,
                                       const IntVarArgs& e, const IntVarArgs& u, const IntArgs& c, bool at_most,
                                       IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagators for the cumulatives constraint.
     *
     * \copydoc cumulatives()
     */
    GECODE_INT_EXPORT void cumulatives(Home home, const IntVarArgs& m, const IntVarArgs& s, const IntArgs& p,
                                       const IntVarArgs& e, const IntVarArgs& u, const IntArgs& c, bool at_most,
                                       IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagators for the cumulatives constraint.
     *
     * \copydoc cumulatives()
     */
    GECODE_INT_EXPORT void cumulatives(Home home, const IntArgs& m, const IntVarArgs& s, const IntArgs& p,
                                       const IntVarArgs& e, const IntVarArgs& u, const IntArgs& c, bool at_most,
                                       IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagators for the cumulatives constraint.
     *
     * \copydoc cumulatives()
     */
    GECODE_INT_EXPORT void cumulatives(Home home, const IntVarArgs& m, const IntVarArgs& s, const IntVarArgs& p,
                                       const IntVarArgs& e, const IntArgs& u, const IntArgs& c, bool at_most,
                                       IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagators for the cumulatives constraint.
     *
     * \copydoc cumulatives()
     */
    GECODE_INT_EXPORT void cumulatives(Home home, const IntArgs& m, const IntVarArgs& s, const IntVarArgs& p,
                                       const IntVarArgs& e, const IntArgs& u, const IntArgs& c, bool at_most,
                                       IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagators for the cumulatives constraint.
     *
     * \copydoc cumulatives()
     */
    GECODE_INT_EXPORT void cumulatives(Home home, const IntVarArgs& m, const IntVarArgs& s, const IntArgs& p,
                                       const IntVarArgs& e, const IntArgs& u, const IntArgs& c, bool at_most,
                                       IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagators for the cumulatives constraint.
     *
     * \copydoc cumulatives()
     */
    GECODE_INT_EXPORT void cumulatives(Home home, const IntArgs& m, const IntVarArgs& s, const IntArgs& p,
                                       const IntVarArgs& e, const IntArgs& u, const IntArgs& c, bool at_most,
                                       IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling tasks on unary resources
     *
     * Schedule tasks with start times \a s and processing times \a p
     * on a unary resource. The propagator uses the algorithms from:
     *   Petr Vilím, Global Constraints in Scheduling, PhD thesis,
     *   Charles University, Prague, Czech Republic, 2007.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking,
     *    detectable precedence propagation, not-first-not-last propagation,
     *    and edge finding.
     *  - If both flags are combined (default), all the above listed propagation
     *    is performed.
     *
     * Posting the constraint might throw the following exceptions:
     *  - Throws an exception of type Int::ArgumentSizeMismatch, if \a s
     *    and \a p are of different size.
     *  - Throws an exception of type Int::ArgumentSame, if \a s contains
     *    the same unassigned variable multiply.
     *  - Throws an exception of type Int::OutOfLimits, if \a p contains
     *    an integer that is negative or that could generate
     *    an overflow.
     */
    GECODE_INT_EXPORT void unary(Home home, const IntVarArgs& s, const IntArgs& p, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling optional tasks on unary resources
     *
     * Schedule optional tasks with start times \a s, processing times \a p,
     * and whether a task is mandatory \a m (a task is mandatory if the
     * Boolean variable is 1) on a unary resource. The propagator uses the
     * algorithms from:
     *   Petr Vilím, Global Constraints in Scheduling, PhD thesis,
     *   Charles University, Prague, Czech Republic, 2007.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking,
     *    detectable precedence propagation, not-first-not-last propagation,
     *    and edge finding.
     *  - If both flags are combined (default), all the above listed propagation
     *    is performed.
     *
     * Posting the constraint might throw the following exceptions:
     *  - Throws an exception of type Int::ArgumentSizeMismatch, if \a s,
     *    \a p, or \a m are of different size.
     *  - Throws an exception of type Int::ArgumentSame, if \a s contains
     *    the same unassigned variable multiply.
     *  - Throws an exception of type Int::OutOfLimits, if \a p contains
     *    an integer that is negative or that could generate
     *    an overflow.
     */
    GECODE_INT_EXPORT void unary(Home home, const IntVarArgs& s, const IntArgs& p, const BoolVarArgs& m,
                                 IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling tasks on unary resources
     *
     * Schedule tasks with flexible times \a flex and fixed times \a fix
     * on a unary resource. For each
     * task, it depends on \a t how the flexible and fix times are interpreted:
     *  - If <code>t[i]</code> is <code>TT_FIXED_PROCESSING</code>, then
     *    <code>flex[i]</code> is the start time and <code>fix[i]</code> is the
     *    processing time.
     *  - If <code>t[i]</code> is <code>TT_FIXED_START</code>, then
     *    <code>flex[i]</code> is the end time and <code>fix[i]</code> is the
     *    start time.
     *  - If <code>t[i]</code> is <code>TT_FIXED_END</code>, then
     *    <code>flex[i]</code> is the start time and <code>fix[i]</code> is the
     *    end time.
     *
     * The propagator uses the algorithms from:
     *   Petr Vilím, Global Constraints in Scheduling, PhD thesis,
     *   Charles University, Prague, Czech Republic, 2007.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking,
     *    detectable precedence propagation, not-first-not-last propagation,
     *    and edge finding.
     *  - If both flags are combined (default), all the above listed propagation
     *    is performed.
     *
     * Posting the constraint might throw the following exceptions:
     *  - Throws an exception of type Int::ArgumentSizeMismatch, if \a s
     *    and \a p are of different size.
     *  - Throws an exception of type Int::OutOfLimits, if \a p contains
     *    an integer that is negative for a task with type
     *    <code>TT_FIXED_PROCESSING</code> or that could generate an overflow.
     */
    GECODE_INT_EXPORT void unary(Home home, const TaskTypeArgs& t, const IntVarArgs& flex, const IntArgs& fix,
                                 IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling optional tasks on unary resources
     *
     * Schedule optional tasks with flexible times \a flex, fixed times \a fix,
     * and whether a task is mandatory \a m (a task is mandatory if the
     * Boolean variable is 1) on a unary resource. For each
     * task, it depends on \a t how the flexible and fix times are interpreted:
     *  - If <code>t[i]</code> is <code>TT_FIXED_PROCESSING</code>, then
     *    <code>flex[i]</code> is the start time and <code>fix[i]</code> is the
     *    processing time.
     *  - If <code>t[i]</code> is <code>TT_FIXED_START</code>, then
     *    <code>flex[i]</code> is the end time and <code>fix[i]</code> is the
     *    start time.
     *  - If <code>t[i]</code> is <code>TT_FIXED_END</code>, then
     *    <code>flex[i]</code> is the start time and <code>fix[i]</code> is the
     *    end time.
     *
     * The propagator uses the
     * algorithms from:
     *   Petr Vilím, Global Constraints in Scheduling, PhD thesis,
     *   Charles University, Prague, Czech Republic, 2007.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking,
     *    detectable precedence propagation, not-first-not-last propagation,
     *    and edge finding.
     *  - If both flags are combined (default), all the above listed propagation
     *    is performed.
     *
     * Posting the constraint might throw the following exceptions:
     *  - Throws an exception of type Int::ArgumentSizeMismatch, if \a s,
     *    \a p, or \a m are of different size.
     *  - Throws an exception of type Int::OutOfLimits, if \a p contains
     *    an integer that is negative for a task with type
     *    <code>TT_FIXED_PROCESSING</code> or that could generate an overflow.
     */
    GECODE_INT_EXPORT void unary(Home home, const TaskTypeArgs& t, const IntVarArgs& flex, const IntArgs& fix,
                                 const BoolVarArgs& m, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling tasks on unary resources
     *
     * Schedule tasks with start times \a s, processing times \a p, and
     * end times \a e
     * on a unary resource. The propagator uses the algorithms from:
     *   Petr Vilím, Global Constraints in Scheduling, PhD thesis,
     *   Charles University, Prague, Czech Republic, 2007.
     *
     * The propagator does not enforce \f$s_i+p_i=e_i\f$, this constraint
     * has to be posted in addition to ensure consistency of the task bounds.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking,
     *    detectable precedence propagation, not-first-not-last propagation,
     *    and edge finding.
     *  - If both flags are combined (default), all the above listed propagation
     *    is performed.
     *
     * The processing times are constrained to be non-negative.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a s
     * and \a p are of different size.
     */
    GECODE_INT_EXPORT void unary(Home home, const IntVarArgs& s, const IntVarArgs& p, const IntVarArgs& e,
                                 IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling optional tasks on unary resources
     *
     * Schedule optional tasks with start times \a s, processing times \a p,
     * end times \a e,
     * and whether a task is mandatory \a m (a task is mandatory if the
     * Boolean variable is 1) on a unary resource. The propagator uses the
     * algorithms from:
     *   Petr Vilím, Global Constraints in Scheduling, PhD thesis,
     *   Charles University, Prague, Czech Republic, 2007.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking,
     *    detectable precedence propagation, not-first-not-last propagation,
     *    and edge finding.
     *  - If both flags are combined, all the above listed propagation is
     *    performed (default).
     *
     * The propagator does not enforce \f$s_i+p_i=e_i\f$, this constraint
     * has to be posted in addition to ensure consistency of the task bounds.
     *
     * The processing times are constrained to be non-negative.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a s,
     * \a p, or \a m are of different size.
     */
    GECODE_INT_EXPORT void unary(Home home, const IntVarArgs& s, const IntVarArgs& p, const IntVarArgs& e,
                                 const BoolVarArgs& m, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling tasks on cumulative resources
     *
     * Schedule tasks with flexible times \a flex, fixed times \a fix, and
     * use capacity \a u on a cumulative resource with capacity \a c. For each
     * task, it depends on \a t how the flexible and fix times are interpreted:
     *  - If <code>t[i]</code> is <code>TT_FIXED_PROCESSING</code>, then
     *    <code>flex[i]</code> is the start time and <code>fix[i]</code> is the
     *    processing time.
     *  - If <code>t[i]</code> is <code>TT_FIXED_START</code>, then
     *    <code>flex[i]</code> is the end time and <code>fix[i]</code> is the
     *    start time.
     *  - If <code>t[i]</code> is <code>TT_FIXED_END</code>, then
     *    <code>flex[i]</code> is the start time and <code>fix[i]</code> is the
     *    end time.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking,
     *    edge finding, and bounded knapsack-augmented overload checking for
     *    fixed-processing tasks.
     *  - If both flags are combined, all the above listed propagation is
     *    performed.
     *
     * The knapsack check runs for 4 to 64 participating tasks when the
     * current capacity upper bound is between 2 and 127. Each task must have
     * a fixed processing time. Each demand must be positive and at most that
     * bound, with at least one demand above 1.
     * Outside these limits, only the knapsack check is skipped.
     *
     * The propagator uses algorithms taken from:
     *
     * Petr Vilím, Max Energy Filtering Algorithm for Discrete Cumulative
     * Resources, in W. J. van Hoeve and J. N. Hooker, editors, CPAIOR, volume
     * 5547 of LNCS, pages 294-308. Springer, 2009.
     *
     * and
     *
     * Petr Vilím, Edge finding filtering algorithm for discrete cumulative
     * resources in O(kn log n). In I. P. Gent, editor, CP, volume 5732 of LNCS,
     * pages 802-816. Springer, 2009.
     *
     * and
     *
     * Samuel Cloutier and Claude-Guy Quimper, Augmenting the Cumulative
     * Overload Check with Integral Resource Usage Reasoning, CP, 2026.
     *
     *  - Throws an exception of type Int::ArgumentSizeMismatch, if \a t, \a s
     *    \a p, or \a u are of different size.
     *  - Throws an exception of type Int::OutOfLimits, if \a p, \a u, or \a c
     *    contain an integer that is not nonnegative, or that could generate
     *    an overflow.
     */
    GECODE_INT_EXPORT void cumulative(Home home, int c, const TaskTypeArgs& t, const IntVarArgs& flex,
                                      const IntArgs& fix, const IntArgs& u, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling tasks on cumulative resources
     *
     * \copydoc cumulative(Home,int,const TaskTypeArgs&,const IntVarArgs&,const IntArgs&,const IntArgs&,IntPropLevel)
     */
    GECODE_INT_EXPORT void cumulative(Home home, IntVar c, const TaskTypeArgs& t, const IntVarArgs& flex,
                                      const IntArgs& fix, const IntArgs& u, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling optional tasks on cumulative resources
     *
     * Schedule tasks with flexible times \a flex, fixed times \a fix,
     * use capacity \a u, and whether a task is mandatory \a m (a task is
     * mandatory if the Boolean variable is 1) on a cumulative resource with
     * capacity \a c. For each
     * task, it depends on \a t how the flexible and fix times are interpreted:
     *  - If <code>t[i]</code> is <code>TT_FIXED_PROCESSING</code>, then
     *    <code>flex[i]</code> is the start time and <code>fix[i]</code> is the
     *    processing time.
     *  - If <code>t[i]</code> is <code>TT_FIXED_START</code>, then
     *    <code>flex[i]</code> is the end time and <code>fix[i]</code> is the
     *    start time.
     *  - If <code>t[i]</code> is <code>TT_FIXED_END</code>, then
     *    <code>flex[i]</code> is the start time and <code>fix[i]</code> is the
     *    end time.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking,
     *    edge finding, and bounded knapsack-augmented overload checking for
     *    fixed-processing tasks.
     *  - If both flags are combined, all the above listed propagation is
     *    performed.
     *
     * The knapsack check considers only currently mandatory tasks. It runs
     * for 4 to 64 such tasks when the current capacity upper bound is between
     * 2 and 127. Each task must have a fixed processing time. Each demand must
     * be positive and at most that bound, with at least one demand above 1.
     * Outside these limits, only the knapsack check is skipped.
     *
     * The propagator uses algorithms taken from:
     *
     * Petr Vilím, Max Energy Filtering Algorithm for Discrete Cumulative
     * Resources, in W. J. van Hoeve and J. N. Hooker, editors, CPAIOR, volume
     * 5547 of LNCS, pages 294-308. Springer, 2009.
     *
     * and
     *
     * Petr Vilím, Edge finding filtering algorithm for discrete cumulative
     * resources in O(kn log n). In I. P. Gent, editor, CP, volume 5732 of LNCS,
     * pages 802-816. Springer, 2009.
     *
     * and
     *
     * Samuel Cloutier and Claude-Guy Quimper, Augmenting the Cumulative
     * Overload Check with Integral Resource Usage Reasoning, CP, 2026.
     *
     *  - Throws an exception of type Int::ArgumentSizeMismatch, if \a t, \a s
     *    \a p, or \a u are of different size.
     *  - Throws an exception of type Int::OutOfLimits, if \a p, \a u, or \a c
     *    contain an integer that is not nonnegative, or that could generate
     *    an overflow.
     */
    GECODE_INT_EXPORT void cumulative(Home home, int c, const TaskTypeArgs& t, const IntVarArgs& flex,
                                      const IntArgs& fix, const IntArgs& u, const BoolVarArgs& m,
                                      IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling optional tasks on cumulative resources
     * \copydoc cumulative(Home,int,const TaskTypeArgs&,const IntVarArgs&,const IntArgs&,const IntArgs&,const BoolVarArgs&,IntPropLevel)
     */
    GECODE_INT_EXPORT void cumulative(Home home, IntVar c, const TaskTypeArgs& t, const IntVarArgs& flex,
                                      const IntArgs& fix, const IntArgs& u, const BoolVarArgs& m,
                                      IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling tasks on cumulative resources
     *
     * Schedule tasks with start times \a s, processing times \a p, and
     * use capacity \a u on a cumulative resource with capacity \a c.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking,
     *    edge finding, and bounded knapsack-augmented overload checking for
     *    fixed-processing tasks.
     *  - If both flags are combined, all the above listed propagation is
     *    performed.
     *
     * The knapsack check runs for 4 to 64 participating tasks when the
     * current capacity upper bound is between 2 and 127. Each task must have
     * a fixed processing time. Each demand must be positive and at most that
     * bound, with at least one demand above 1.
     * Outside these limits, only the knapsack check is skipped.
     *
     * The propagator uses algorithms taken from:
     *
     * Petr Vilím, Max Energy Filtering Algorithm for Discrete Cumulative
     * Resources, in W. J. van Hoeve and J. N. Hooker, editors, CPAIOR, volume
     * 5547 of LNCS, pages 294-308. Springer, 2009.
     *
     * and
     *
     * Petr Vilím, Edge finding filtering algorithm for discrete cumulative
     * resources in O(kn log n). In I. P. Gent, editor, CP, volume 5732 of LNCS,
     * pages 802-816. Springer, 2009.
     *
     * and
     *
     * Samuel Cloutier and Claude-Guy Quimper, Augmenting the Cumulative
     * Overload Check with Integral Resource Usage Reasoning, CP, 2026.
     *
     *  - Throws an exception of type Int::ArgumentSizeMismatch, if \a s
     *    \a p, or \a u are of different size.
     *  - Throws an exception of type Int::OutOfLimits, if \a p, \a u, or \a c
     *    contain an integer that is not nonnegative, or that could generate
     *    an overflow.
     */
    GECODE_INT_EXPORT void cumulative(Home home, int c, const IntVarArgs& s, const IntArgs& p, const IntArgs& u,
                                      IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling tasks on cumulative resources
     * \copydoc cumulative(Home,int,const IntVarArgs&,const IntArgs&,const IntArgs&,IntPropLevel)
     */
    GECODE_INT_EXPORT void cumulative(Home home, IntVar c, const IntVarArgs& s, const IntArgs& p, const IntArgs& u,
                                      IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling optional tasks on cumulative resources
     *
     * Schedule optional tasks with start times \a s, processing times \a p,
     * used capacity \a u, and whether a task is mandatory \a m (a task is
     * mandatory if the Boolean variable is 1) on a cumulative resource
     * with capacity \a c.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking,
     *    edge finding, and bounded knapsack-augmented overload checking for
     *    fixed-processing tasks.
     *  - If both flags are combined, all the above listed propagation is
     *    performed.
     *
     * The knapsack check considers only currently mandatory tasks. It runs
     * for 4 to 64 such tasks when the current capacity upper bound is between
     * 2 and 127. Each task must have a fixed processing time. Each demand must
     * be positive and at most that bound, with at least one demand above 1.
     * Outside these limits, only the knapsack check is skipped.
     *
     * The propagator uses algorithms taken from:
     *
     * Petr Vilím, Max Energy Filtering Algorithm for Discrete Cumulative
     * Resources, in W. J. van Hoeve and J. N. Hooker, editors, CPAIOR, volume
     * 5547 of LNCS, pages 294-308. Springer, 2009.
     *
     * and
     *
     * Petr Vilím, Edge finding filtering algorithm for discrete cumulative
     * resources in O(kn log n). In I. P. Gent, editor, CP, volume 5732 of LNCS,
     * pages 802-816. Springer, 2009.
     *
     * and
     *
     * Samuel Cloutier and Claude-Guy Quimper, Augmenting the Cumulative
     * Overload Check with Integral Resource Usage Reasoning, CP, 2026.
     *
     *  - Throws an exception of type Int::ArgumentSizeMismatch, if \a s,
     *    \a p, \a u, or \a m are of different size.
     *  - Throws an exception of type Int::OutOfLimits, if \a p, \a u, or \a c
     *    contain an integer that is not nonnegative, or that could generate
     *    an overflow.
     */
    GECODE_INT_EXPORT void cumulative(Home home, int c, const IntVarArgs& s, const IntArgs& p, const IntArgs& u,
                                      const BoolVarArgs& m, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling optional tasks on cumulative resources
     * \copydoc cumulative(Home,int,const IntVarArgs&,const IntArgs&,const IntArgs&,const BoolVarArgs&,IntPropLevel)
     */
    GECODE_INT_EXPORT void cumulative(Home home, IntVar c, const IntVarArgs& s, const IntArgs& p, const IntArgs& u,
                                      const BoolVarArgs& m, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling tasks on cumulative resources
     *
     * Schedule tasks with start times \a s, processing times \a p,
     * end times \a e, and
     * use capacity \a u on a cumulative resource with capacity \a c.
     *
     * The propagator does not enforce \f$s_i+p_i=e_i\f$, this constraint
     * has to be posted in addition to ensure consistency of the task bounds.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking
     *    and edge finding.
     *  - If both flags are combined, all the above listed propagation is
     *    performed.
     *
     * The propagator uses algorithms taken from:
     *
     * Petr Vilím, Max Energy Filtering Algorithm for Discrete Cumulative
     * Resources, in W. J. van Hoeve and J. N. Hooker, editors, CPAIOR, volume
     * 5547 of LNCS, pages 294-308. Springer, 2009.
     *
     * and
     *
     * Petr Vilím, Edge finding filtering algorithm for discrete cumulative
     * resources in O(kn log n). In I. P. Gent, editor, CP, volume 5732 of LNCS,
     * pages 802-816. Springer, 2009.
     *
     *  - Throws an exception of type Int::ArgumentSizeMismatch, if \a s
     *    \a p, or \a u are of different size.
     *  - Throws an exception of type Int::OutOfLimits, if \a u or \a c
     *    contain an integer that is not nonnegative, or that could generate
     *    an overflow.
     */
    GECODE_INT_EXPORT void cumulative(Home home, int c, const IntVarArgs& s, const IntVarArgs& p, const IntVarArgs& e,
                                      const IntArgs& u, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling tasks on cumulative resources
     * \copydoc cumulative(Home,int,const IntVarArgs&,const IntVarArgs&,const IntVarArgs&,const IntArgs&,IntPropLevel)
     */
    GECODE_INT_EXPORT void cumulative(Home home, IntVar c, const IntVarArgs& s, const IntVarArgs& p,
                                      const IntVarArgs& e, const IntArgs& u, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling optional tasks on cumulative resources
     *
     * Schedule optional tasks with start times \a s, processing times \a p,
     * end times \a e,
     * used capacity \a u, and whether a task is mandatory \a m (a task is
     * mandatory if the Boolean variable is 1) on a cumulative resource
     * with capacity \a c.
     *
     * The propagator does not enforce \f$s_i+p_i=e_i\f$, this constraint
     * has to be posted in addition to ensure consistency of the task bounds.
     *
     * The propagator performs propagation that depends on the integer
     * propagation level \a ipl as follows:
     *  - If \a IPL_BASIC is set, the propagator performs overload checking
     *    and time-tabling propagation.
     *  - If \a IPL_ADVANCED is set, the propagator performs overload checking
     *    and edge finding.
     *  - If both flags are combined, all the above listed propagation is
     *    performed.
     *
     * The propagator uses algorithms taken from:
     *
     * Petr Vilím, Max Energy Filtering Algorithm for Discrete Cumulative
     * Resources, in W. J. van Hoeve and J. N. Hooker, editors, CPAIOR, volume
     * 5547 of LNCS, pages 294-308. Springer, 2009.
     *
     * and
     *
     * Petr Vilím, Edge finding filtering algorithm for discrete cumulative
     * resources in O(kn log n). In I. P. Gent, editor, CP, volume 5732 of LNCS,
     * pages 802-816. Springer, 2009.
     *
     *  - Throws an exception of type Int::ArgumentSizeMismatch, if \a s,
     *    \a p, \a u, or \a m are of different size.
     *  - Throws an exception of type Int::OutOfLimits, if \a u or \a c
     *    contain an integer that is not nonnegative, or that could generate
     *    an overflow.
     */
    GECODE_INT_EXPORT void cumulative(Home home, int c, const IntVarArgs& s, const IntVarArgs& p, const IntVarArgs& e,
                                      const IntArgs& u, const BoolVarArgs& m, IntPropLevel ipl = IPL_DEF);

    /** \brief Post propagators for scheduling optional tasks on cumulative resources
     * \copydoc cumulative(Home,int,const IntVarArgs&,const IntVarArgs&,const IntVarArgs&,const IntArgs&,const BoolVarArgs&,IntPropLevel)
     */
    GECODE_INT_EXPORT void cumulative(Home home, IntVar c, const IntVarArgs& s, const IntVarArgs& p,
                                      const IntVarArgs& e, const IntArgs& u, const BoolVarArgs& m,
                                      IntPropLevel ipl = IPL_DEF);
    //@}

    /**
     * \defgroup TaskModelIntGraph Graph constraints
     * \ingroup TaskModelInt
     */
    //@{
    /** \brief Post propagator such that \a x forms a circuit
     *
     * \a x forms a circuit if the graph with edges \f$i\to j\f$ where
     * \f$x_i=j\f$ has a single cycle covering all nodes.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     */
    GECODE_INT_EXPORT void circuit(Home home, const IntVarArgs& x, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a circuit
     *
     * \a x forms a circuit if the graph with edges \f$i\to j\f$ where
     * \f$x_{i-\text{offset}}=j\f$ has a single cycle covering all nodes.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     *  - Int::OutOfLimits, if \a offset is negative.
     */
    GECODE_INT_EXPORT void circuit(Home home, int offset, const IntVarArgs& x, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a circuit with costs \a y and \a z
     *
     * \a x forms a circuit if the graph with edges \f$i\to j\f$ where
     * \f$x_i=j\f$ has a single cycle covering all nodes.
     * The integer array
     * \a c gives the costs of all possible edges where \f$c_{i*|x|+j}\f$ is
     * the cost of the edge \f$i\to j\f$. The variable \a z is the cost of
     * the entire circuit. The variables \a y define the cost
     * of the edge in \a x: that is, if \f$x_i=j\f$ then \f$y_i=c_{i*n+j}\f$.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x for circuit.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     *  - Int::ArgumentSizeMismatch, if \a x and \a y do not have the same
     *    size or if \f$|x|\times|x|\neq|c|\f$.
     */
    GECODE_INT_EXPORT void circuit(Home home, const IntArgs& c, const IntVarArgs& x, const IntVarArgs& y, IntVar z,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a circuit with costs \a y and \a z
     *
     * \a x forms a circuit if the graph with edges \f$i\to j\f$ where
     * \f$x_{i-\text{offset}}=j\f$ has a single cycle covering all nodes.
     * The integer array
     * \a c gives the costs of all possible edges where \f$c_{i*|x|+j}\f$ is
     * the cost of the edge \f$i\to j\f$. The variable \a z is the cost of
     * the entire circuit. The variables \a y define the cost
     * of the edge in \a x: that is, if \f$x_i=j\f$ then \f$y_i=c_{i*n+j}\f$.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x for circuit.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     *  - Int::ArgumentSizeMismatch, if \a x and \a y do not have the same
     *    size or if \f$|x|\times|x|\neq|c|\f$.
     *  - Int::OutOfLimits, if \a offset is negative.
     */
    GECODE_INT_EXPORT void circuit(Home home, const IntArgs& c, int offset, const IntVarArgs& x, const IntVarArgs& y,
                                   IntVar z, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a circuit with cost \a z
     *
     * \a x forms a circuit if the graph with edges \f$i\to j\f$ where
     * \f$x_i=j\f$ has a single cycle covering all nodes. The integer array
     * \a c gives the costs of all possible edges where \f$c_{i*|x|+j}\f$ is
     * the cost of the edge \f$i\to j\f$. The variable \a z is the cost of
     * the entire circuit.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x for circuit.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     *  - Int::ArgumentSizeMismatch, if \f$|x|\times|x|\neq|c|\f$.
     */
    GECODE_INT_EXPORT void circuit(Home home, const IntArgs& c, const IntVarArgs& x, IntVar z,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a circuit with cost \a z
     *
     * \a x forms a circuit if the graph with edges \f$i\to j\f$ where
     * \f$x_{i-\text{offset}}=j\f$ has a single cycle covering all nodes.
     * The integer array
     * \a c gives the costs of all possible edges where \f$c_{i*|x|+j}\f$ is
     * the cost of the edge \f$i\to j\f$. The variable \a z is the cost of
     * the entire circuit.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x for circuit.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     *  - Int::ArgumentSizeMismatch, if \f$|x|\times|x|\neq|c|\f$.
     *  - Int::OutOfLimits, if \a offset is negative.
     */
    GECODE_INT_EXPORT void circuit(Home home, const IntArgs& c, int offset, const IntVarArgs& x, IntVar z,
                                   IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a Hamiltonian path
     *
     * \a x forms a Hamiltonian path if the graph with edges \f$i\to j\f$
     * where \f$x_i=j\f$ visits all nodes exactly once. The path starts at
     * node \a s and the successor of the last node \a e is equal to \f$|x|\f$.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     */
    GECODE_INT_EXPORT void path(Home home, const IntVarArgs& x, IntVar s, IntVar e, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a Hamiltonian path
     *
     * \a x forms a Hamiltonian path if the graph with edges \f$i\to j\f$
     * where \f$x_{i-\text{offset}}=j\f$ visits all nodes exactly once.
     * The path starts at node \a s and the successor of the last node \a e
     * is equal to \f$|x|+\text{offset}\f$.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     *  - Int::OutOfLimits, if \a offset is negative.
     */
    GECODE_INT_EXPORT void path(Home home, int offset, const IntVarArgs& x, IntVar s, IntVar e,
                                IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a Hamiltonian path with costs \a y and \a z
     *
     * \a x forms a Hamiltonian path if the graph with edges \f$i\to j\f$
     * where \f$x_i=j\f$ visits all nodes exactly once. The path starts at node
     * \a s and the successor of
     * the last node \a e is equal to \f$|x|\f$. The integer array
     * \a c gives the costs of all possible edges where \f$c_{i*|x|+j}\f$ is
     * the cost of the edge \f$i\to j\f$. The variable \a z is the cost of
     * the entire path. The variables \a y define the cost
     * of the edge in \a x: that is, if \f$x_i=j\f$ then \f$y_i=c_{i*n+j}\f$.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x for circuit.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     *  - Int::ArgumentSizeMismacth, if \a x and \a y do not have the same
     *    size or if \f$|x|\times|x|\neq|c|\f$.
     */
    GECODE_INT_EXPORT void path(Home home, const IntArgs& c, const IntVarArgs& x, IntVar s, IntVar e,
                                const IntVarArgs& y, IntVar z, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a Hamiltonian path with costs \a y and \a z
     *
     * \a x forms a Hamiltonian path if the graph with edges \f$i\to j\f$
     * where \f$x_{i-\text{offset}}=j\f$ visits all nodes exactly once.
     * The path starts at node \a s and the successor of
     * the last node \a e is equal to \f$|x|+\text{offset}\f$.
     * The integer array
     * \a c gives the costs of all possible edges where \f$c_{i*|x|+j}\f$ is
     * the cost of the edge \f$i\to j\f$. The variable \a z is the cost of
     * the entire path. The variables \a y define the cost
     * of the edge in \a x: that is, if \f$x_i=j\f$ then \f$y_i=c_{i*n+j}\f$.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x for circuit.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     *  - Int::ArgumentSizeMismacth, if \a x and \a y do not have the same
     *    size or if \f$|x|\times|x|\neq|c|\f$.
     *  - Int::OutOfLimits, if \a offset is negative.
     */
    GECODE_INT_EXPORT void path(Home home, const IntArgs& c, int offset, const IntVarArgs& x, IntVar s, IntVar e,
                                const IntVarArgs& y, IntVar z, IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a Hamiltonian path with cost \a z
     *
     * \a x forms a Hamiltonian path if the graph with edges \f$i\to j\f$
     * where \f$x_i=j\f$ visits all nodes exactly once. The path starts at node
     * \a s and the successor of
     * the last node \a e is equal to \f$|x|\f$. The integer array
     * \a c gives the costs of all possible edges where \f$c_{i*|x|+j}\f$ is
     * the cost of the edge \f$i\to j\f$. The variable \a z is the cost of
     * the entire path.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x for circuit.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     *  - Int::ArgumentSizeMismacth, if \f$|x|\times|x|\neq|c|\f$.
     */
    GECODE_INT_EXPORT void path(Home home, const IntArgs& c, const IntVarArgs& x, IntVar s, IntVar e, IntVar z,
                                IntPropLevel ipl = IPL_DEF);
    /** \brief Post propagator such that \a x forms a Hamiltonian path with cost \a z
     *
     * \a x forms a Hamiltonian path if the graph with edges \f$i\to j\f$
     * where \f$x_{i-\text{offset}}=j\f$ visits all nodes exactly once.
     * The path starts at node \a s and the successor of
     * the last node \a e is equal to \f$|x|+\text{offset}\f$.
     * The integer array
     * \a c gives the costs of all possible edges where \f$c_{i*|x|+j}\f$ is
     * the cost of the edge \f$i\to j\f$. The variable \a z is the cost of
     * the entire circuit.
     *
     * Supports domain (\a ipl = IPL_DOM) and value propagation (all
     * other values for \a ipl), where this refers to whether value or
     * domain consistent distinct in enforced on \a x for circuit.
     *
     * Throws the following exceptions:
     *  - Int::ArgumentSame, if \a x contains the same unassigned variable
     *    multiply.
     *  - Int::TooFewArguments, if \a x has no elements.
     *  - Int::ArgumentSizeMismacth, if \f$|x|\times|x|\neq|c|\f$.
     *  - Int::OutOfLimits, if \a offset is negative.
     */
    GECODE_INT_EXPORT void path(Home home, const IntArgs& c, int offset, const IntVarArgs& x, IntVar s, IntVar e,
                                IntVar z, IntPropLevel ipl = IPL_DEF);
    //@}

    /**
     * \defgroup TaskModelIntExec Synchronized execution
     * \ingroup TaskModelInt
     *
     * Synchronized execution executes a function or a static member function
     * when a certain event happens.
     */
    //@{
    /// Execute \a c when \a x becomes assigned
    GECODE_INT_EXPORT void wait(Home home, IntVar x, std::function<void(Space& home)> c, IntPropLevel ipl = IPL_DEF);
    /// Execute \a c when \a x becomes assigned
    GECODE_INT_EXPORT void wait(Home home, BoolVar x, std::function<void(Space& home)> c, IntPropLevel ipl = IPL_DEF);
    /// Execute \a c when all variables in \a x become assigned
    GECODE_INT_EXPORT void wait(Home home, const IntVarArgs& x, std::function<void(Space& home)> c,
                                IntPropLevel ipl = IPL_DEF);
    /// Execute \a c when all variables in \a x become assigned
    GECODE_INT_EXPORT void wait(Home home, const BoolVarArgs& x, std::function<void(Space& home)> c,
                                IntPropLevel ipl = IPL_DEF);
    /// Execute \a t (then) when \a x is assigned one, and \a e (else) otherwise
    GECODE_INT_EXPORT void when(Home home, BoolVar x, std::function<void(Space& home)> t,
                                std::function<void(Space& home)> e, IntPropLevel ipl = IPL_DEF);
    /// Execute \a t (then) when \a x is assigned one
    GECODE_INT_EXPORT void when(Home home, BoolVar x, std::function<void(Space& home)> t, IntPropLevel ipl = IPL_DEF);
    //@}

    /**
     * \defgroup TaskModelIntUnshare Unsharing variables
     * \ingroup TaskModelInt
     *
     * Unsharing replaces multiple occurrences of the same variable by
     * fresh yet equal (enforced through propagators for equality)
     * variables: after unsharing a variable appears at most once. Note
     * that this is only done for not yet assigned variables (as all
     * propagators can handle multiple occurrences of the same variable
     * provided it is already assigned).
     *
     * Unsharing is useful for constraints that only accept variable
     * arrays without multiple occurrences of the same variable, for
     * example extensional.
     *
     */
    //@{
    /**
     * \brief Replace multiple variable occurrences in \a x by fresh variables
     *
     * Supports domain consistency (\a ipl = IPL_DOM, default) and
     * bounds consistency (\a ipl = IPL_BND).
     *
     */
    GECODE_INT_EXPORT void unshare(Home home, IntVarArgs& x, IntPropLevel ipl = IPL_DEF);
    /// Replace multiple variable occurrences in \a x by fresh variables
    GECODE_INT_EXPORT void unshare(Home home, BoolVarArgs& x, IntPropLevel ipl = IPL_DEF);
    //@}

} // namespace Gecode

namespace Gecode {

    /**
     * \defgroup TaskModelIntBranch Branching
     * \ingroup TaskModelInt
     */

    /**
     * \brief Branch filter function type for integer variables
     *
     * The variable \a x is considered for selection and \a i refers to the
     * variable's position in the original array passed to the brancher.
     *
     * \ingroup TaskModelIntBranch
     */
    using IntBranchFilter = std::function<bool(const Space& home, IntVar x, int i)>;
    /**
     * \brief Branch filter function type for Boolean variables
     *
     * The variable \a x is considered for selection and \a i refers to the
     * variable's position in the original array passed to the brancher.
     *
     * \ingroup TaskModelIntBranch
     */
    using BoolBranchFilter = std::function<bool(const Space& home, BoolVar x, int i)>;

    /**
     * \brief Branch merit function type for integer variables
     *
     * The function must return a merit value for the variable
     * \a x. The integer \a i refers to the variable's position
     * in the original array passed to the brancher.
     *
     * \ingroup TaskModelIntBranch
     */
    using IntBranchMerit = std::function<double(const Space& home, IntVar x, int i)>;
    /**
     * \brief Branch merit function type for Boolean variables
     *
     * The function must return a merit value for the variable
     * \a x. The integer \a i refers to the variable's position
     * in the original array passed to the brancher.
     *
     * \ingroup TaskModelIntBranch
     */
    using BoolBranchMerit = std::function<double(const Space& home, BoolVar x, int i)>;

    /**
     * \brief Branch value function type for integer variables
     *
     * Returns a value for the variable \a x that is to be used in the
     * corresponding branch commit function. The integer \a i refers
     * to the variable's position in the original array passed to the
     * brancher.
     *
     * \ingroup TaskModelIntBranch
     */
    using IntBranchVal = std::function<int(const Space& home, IntVar x, int i)>;
    /**
     * \brief Branch value function type for Boolean variables
     *
     * Returns a value for the variable \a x that is to be used in the
     * corresponding branch commit function. The integer \a i refers
     * to the variable's position in the original array passed to the
     * brancher.
     *
     * \ingroup TaskModelIntBranch
     */
    using BoolBranchVal = std::function<int(const Space& home, BoolVar x, int i)>;

    /**
     * \brief Branch commit function type for integer variables
     *
     * The function must post a constraint on the variable \a x which
     * corresponds to the alternative \a a. The integer \a i refers
     * to the variable's position in the original array passed to the
     * brancher. The value \a n is the value
     * computed by the corresponding branch value function.
     *
     * \ingroup TaskModelIntBranch
     */
    using IntBranchCommit = std::function<void(Space& home, unsigned int a, IntVar x, int i, int n)>;
    /**
     * \brief Branch commit function type for Boolean variables
     *
     * The function must post a constraint on the variable \a x which
     * corresponds to the alternative \a a.  The integer \a i refers
     * to the variable's position in the original array passed to the
     * brancher. The value \a n is the value
     * computed by the corresponding branch value function.
     *
     * \ingroup TaskModelIntBranch
     */
    using BoolBranchCommit = std::function<void(Space& home, unsigned int a, BoolVar x, int i, int n)>;

} // namespace Gecode

#include <gecode/int/branch/traits.hpp>

namespace Gecode {

    /**
     * \brief Recording AFC information for integer variables
     *
     * \ingroup TaskModelIntBranch
     */
    class IntAFC : public AFC {
    public:
        /**
         * \brief Construct as not yet initialized
         *
         * The only member functions that can be used on a constructed but not
         * yet initialized AFC storage is init or the assignment operator.
         *
         */
        IntAFC() = default;
        /**
         * \brief Initialize for integer variables \a x and decay factor \a d
         *
         * If several AFC objects are created for a space or its clones,
         * the AFC values are shared between spaces. If the values should
         * not be shared, \a share should be false.
         */
        IntAFC(Home home, const IntVarArgs& x, double d = 1.0, bool share = true);
        /**
         * \brief Initialize for integer variables \a x with decay factor \a d
         *
         * This member function can only be used once and only if the
         * AFC storage has been constructed with the default constructor.
         *
         * If several AFC objects are created for a space or its clones,
         * the AFC values are shared between spaces. If the values should
         * not be shared, \a share should be false.
         */
        void init(Home home, const IntVarArgs& x, double d = 1.0, bool share = true);
    };

    /**
     * \brief Recording AFC information for Boolean variables
     *
     * \ingroup TaskModelIntBranch
     */
    class BoolAFC : public AFC {
    public:
        /**
         * \brief Construct as not yet initialized
         *
         * The only member functions that can be used on a constructed but not
         * yet initialized AFC storage is init or the assignment operator.
         *
         */
        BoolAFC() = default;
        /**
         * \brief Initialize for Boolean variables \a x and decay factor \a d
         *
         * If several AFC objects are created for a space or its clones,
         * the AFC values are shared between spaces. If the values should
         * not be shared, \a share should be false.
         */
        BoolAFC(Home home, const BoolVarArgs& x, double d = 1.0, bool share = true);
        /**
         * \brief Initialize for Boolean variables \a x with decay factor \a d
         *
         * This member function can only be used once and only if the
         * AFC storage has been constructed with the default constructor.
         *
         * If several AFC objects are created for a space or its clones,
         * the AFC values are shared between spaces. If the values should
         * not be shared, \a share should be false.
         */
        void init(Home home, const BoolVarArgs& x, double d = 1.0, bool share = true);
    };

} // namespace Gecode

#include <gecode/int/branch/afc.hpp>

namespace Gecode {

    /**
     * \brief Recording actions for integer variables
     *
     * \ingroup TaskModelIntBranch
     */
    class IntAction : public Action {
    public:
        /**
         * \brief Construct as not yet initialized
         *
         * The only member functions that can be used on a constructed but not
         * yet initialized action storage is init or the assignment operator.
         *
         */
        IntAction() = default;
        /// Copy constructor
        IntAction(const IntAction& a) = default;
        /// Assignment operator
        IntAction& operator=(const IntAction& a);
        /**
         * \brief Initialize for integer variables \a x with decay factor \a d
         *
         * Counts propagation if \a p is true and failure if \a f is true.
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         */
        GECODE_INT_EXPORT
        IntAction(Home home, const IntVarArgs& x, double d = 1.0, bool p = true, bool f = true,
                  const IntBranchMerit& bm = nullptr);
        /**
         * \brief Initialize for integer variables \a x with decay factor \a d
         *
         * Counts propagation if \a p is true and failure if \a f is true.
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         *
         * This member function can only be used once and only if the
         * action storage has been constructed with the default constructor.
         *
         */
        GECODE_INT_EXPORT void init(Home home, const IntVarArgs& x, double d = 1.0, bool p = true, bool f = true,
                                    const IntBranchMerit& bm = nullptr);
    };

    /**
     * \brief Recording actions for Boolean variables
     *
     * \ingroup TaskModelIntBranch
     */
    class BoolAction : public Action {
    public:
        /**
         * \brief Construct as not yet initialized
         *
         * The only member functions that can be used on a constructed but not
         * yet initialized action storage is init or the assignment operator.
         *
         */
        BoolAction() = default;
        /// Copy constructor
        BoolAction(const BoolAction& a) = default;
        /// Assignment operator
        BoolAction& operator=(const BoolAction& a);
        /**
         * \brief Initialize for Boolean variables \a x with decay factor \a d
         *
         * Counts propagation if \a p is true and failure if \a f is true.
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         */
        GECODE_INT_EXPORT
        BoolAction(Home home, const BoolVarArgs& x, double d = 1.0, bool p = true, bool f = true,
                   const BoolBranchMerit& bm = nullptr);
        /**
         * \brief Initialize for Boolean variables \a x with decay factor \a d
         *
         * Counts propagation if \a p is true and failure if \a f is true.
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         *
         * This member function can only be used once and only if the
         * action storage has been constructed with the default constructor.
         *
         */
        GECODE_INT_EXPORT void init(Home home, const BoolVarArgs& x, double d = 1.0, bool p = true, bool f = true,
                                    const BoolBranchMerit& bm = nullptr);
    };

} // namespace Gecode

#include <gecode/int/branch/action.hpp>

namespace Gecode {

    /**
     * \brief Recording CHB for integer variables
     *
     * \ingroup TaskModelIntBranch
     */
    class IntCHB : public CHB {
    public:
        /**
         * \brief Construct as not yet initialized
         *
         * The only member functions that can be used on a constructed but not
         * yet initialized CHB storage is init or the assignment operator.
         *
         */
        IntCHB() = default;
        /// Copy constructor
        IntCHB(const IntCHB& chb) = default;
        /// Assignment operator
        IntCHB& operator=(const IntCHB& chb);
        /**
         * \brief Initialize for integer variables \a x
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         *
         */
        GECODE_INT_EXPORT
        IntCHB(Home home, const IntVarArgs& x, const IntBranchMerit& bm = nullptr);
        /**
         * \brief Initialize for integer variables \a x
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         *
         * This member function can only be used once and only if the
         * action storage has been constructed with the default constructor.
         *
         */
        GECODE_INT_EXPORT void init(Home home, const IntVarArgs& x, const IntBranchMerit& bm = nullptr);
    };

    /**
     * \brief Recording CHB for Boolean variables
     *
     * \ingroup TaskModelIntBranch
     */
    class BoolCHB : public CHB {
    public:
        /**
         * \brief Construct as not yet initialized
         *
         * The only member functions that can be used on a constructed but not
         * yet initialized action storage is init or the assignment operator.
         *
         */
        BoolCHB() = default;
        /// Copy constructor
        BoolCHB(const BoolCHB& chb) = default;
        /// Assignment operator
        BoolCHB& operator=(const BoolCHB& chb);
        /**
         * \brief Initialize for Boolean variables \a x
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         *
         */
        GECODE_INT_EXPORT
        BoolCHB(Home home, const BoolVarArgs& x, const BoolBranchMerit& bm = nullptr);
        /**
         * \brief Initialize for Boolean variables \a x
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         *
         * This member function can only be used once and only if the
         * action storage has been constructed with the default constructor.
         *
         */
        GECODE_INT_EXPORT void init(Home home, const BoolVarArgs& x, const BoolBranchMerit& bm = nullptr);
    };

} // namespace Gecode

#include <gecode/int/branch/chb.hpp>

namespace Gecode {

    /**
     * \brief Stored solution values for solution-guided value selection
     *
     * Holds one value per variable position for INT_VAL_SOLUTION and
     * BOOL_VAL_SOLUTION. Empty until update() stores values from assigned
     * variables, typically a solution. A restart-based search can update it
     * from Space::hub():
     * \code
     * void hub(HubContext& hc) override {
     *   if ((hc.engine() == MetaEngine::Restart) && (hc.event() == MetaEvent::Solution))
     *     sv.update(down_cast<const Model&>(*hc.last()).x);
     *   Space::hub(hc);
     * }
     * \endcode
     *
     * Copies share the stored values across clones and threads. Updates are
     * serialized and reads take no lock: a concurrent reader may see a mix of
     * old and new values, which only affects which value is tried first.
     *
     * \ingroup TaskModelIntBranch
     */
    class IntSolutionValues : public SharedHandle {
    protected:
        class Storage;
        /// Return object of correct type
        Storage& object() const;

    public:
        /// Construct as not yet initialized; only assignment may be used
        IntSolutionValues();
        /// Create handle for \a n positions with no stored values
        GECODE_INT_EXPORT explicit IntSolutionValues(int n);
        /**
         * \brief Store the values of the assigned integer variables \a x
         *
         * Throws Int::ArgumentSizeMismatch if sizes differ or
         * Int::ValOfUnassignedVar if a variable is unassigned, leaving stored
         * values unchanged.
         */
        GECODE_INT_EXPORT void update(const IntVarArgs& x);
        /**
         * \brief Store the values of the assigned Boolean variables \a x
         *
         * Throws Int::ArgumentSizeMismatch if sizes differ or
         * Int::ValOfUnassignedVar if a variable is unassigned, leaving stored
         * values unchanged.
         */
        GECODE_INT_EXPORT void update(const BoolVarArgs& x);
        /// Whether no values have been stored yet
        bool empty() const;
        /// Return number of positions
        int size() const;
        /// Return stored value at position \a i
        int operator[](int i) const;
    };

} // namespace Gecode

#include <gecode/int/branch/solution-values.hpp>

namespace Gecode {

    /// Function type for printing branching alternatives for integer variables
    using IntVarValPrint = std::function<void(const Space& home, const Brancher& b, unsigned int a, IntVar x, int i,
                                              const int& n, std::ostream& o)>;

    /// Function type for printing branching alternatives for Boolean variables
    using BoolVarValPrint = std::function<void(const Space& home, const Brancher& b, unsigned int a, BoolVar x, int i,
                                               const int& n, std::ostream& o)>;

} // namespace Gecode

namespace Gecode {

    /**
     * \brief Which integer variable to select for branching
     *
     * \ingroup TaskModelIntBranch
     */
    class IntVarBranch : public VarBranch<IntVar> {
    public:
        /// Which variable selection
        enum class Select {
            SEL_NONE = 0,        ///< First unassigned
            SEL_RND,             ///< Random (uniform, for tie breaking)
            SEL_MERIT_MIN,       ///< With least merit
            SEL_MERIT_MAX,       ///< With highest merit
            SEL_DEGREE_MIN,      ///< With smallest degree
            SEL_DEGREE_MAX,      ///< With largest degree
            SEL_AFC_MIN,         ///< With smallest accumulated failure count
            SEL_AFC_MAX,         ///< With largest accumulated failure count
            SEL_ACTION_MIN,      ///< With lowest action
            SEL_ACTION_MAX,      ///< With highest action
            SEL_CHB_MIN,         ///< With lowest CHB Q-score
            SEL_CHB_MAX,         ///< With highest CHB Q-score
            SEL_MIN_MIN,         ///< With smallest min
            SEL_MIN_MAX,         ///< With largest min
            SEL_MAX_MIN,         ///< With smallest max
            SEL_MAX_MAX,         ///< With largest max
            SEL_SIZE_MIN,        ///< With smallest domain size
            SEL_SIZE_MAX,        ///< With largest domain size
            SEL_DEGREE_SIZE_MIN, ///< With smallest degree divided by domain size
            SEL_DEGREE_SIZE_MAX, ///< With largest degree divided by domain size
            SEL_AFC_SIZE_MIN,    ///< With smallest accumulated failure count divided by domain size
            SEL_AFC_SIZE_MAX,    ///< With largest accumulated failure count divided by domain size
            SEL_ACTION_SIZE_MIN, ///< With smallest action divided by domain size
            SEL_ACTION_SIZE_MAX, ///< With largest action divided by domain size
            SEL_CHB_SIZE_MIN,    ///< With smallest CHB Q-score divided by domain size
            SEL_CHB_SIZE_MAX,    ///< With largest CHB Q-score divided by domain size
            /** \brief With smallest min-regret
             *
             * The min-regret of a variable is the difference between the
             * smallest and second-smallest value still in the domain.
             */
            SEL_REGRET_MIN_MIN,
            /** \brief With largest min-regret
             *
             * The min-regret of a variable is the difference between the
             * smallest and second-smallest value still in the domain.
             */
            SEL_REGRET_MIN_MAX,
            /** \brief With smallest max-regret
             *
             * The max-regret of a variable is the difference between the
             * largest and second-largest value still in the domain.
             */
            SEL_REGRET_MAX_MIN,
            /** \brief With largest max-regret
             *
             * The max-regret of a variable is the difference between the
             * largest and second-largest value still in the domain.
             */
            SEL_REGRET_MAX_MAX
        };
        using enum Select;

    protected:
        /// Which variable to select
        Select s;

    public:
        /// Initialize with strategy SEL_NONE
        IntVarBranch();
        /// Initialize with random number generator \a r
        IntVarBranch(const Rnd& r);
        /// Initialize with selection strategy \a s and tie-break limit function \a t
        IntVarBranch(Select s, BranchTbl t);
        /// Initialize with selection strategy \a s, decay factor \a d, and tie-break limit function \a t
        IntVarBranch(Select s, double d, BranchTbl t);
        /// Initialize with selection strategy \a s, AFC \a a, and tie-break limit function \a t
        IntVarBranch(Select s, const IntAFC& a, BranchTbl t);
        /// Initialize with selection strategy \a s, action \a a, and tie-break limit function \a t
        IntVarBranch(Select s, const IntAction& a, BranchTbl t);
        /// Initialize with selection strategy \a s, CHB \a c, and tie-break limit function \a t
        IntVarBranch(Select s, const IntCHB& c, BranchTbl t);
        /// Initialize with selection strategy \a s, branch merit function \a mf, and tie-break limit function \a t
        IntVarBranch(Select s, IntBranchMerit mf, BranchTbl t);
        /// Return selection strategy
        Select select() const;
        /// Expand AFC, action, and CHB
        void expand(Home home, const IntVarArgs& x);
    };

    /**
     * \brief Which Boolean variable to select for branching
     *
     * \ingroup TaskModelIntBranch
     */
    class BoolVarBranch : public VarBranch<BoolVar> {
    public:
        /// Which variable selection
        enum class Select {
            SEL_NONE = 0,   ///< First unassigned
            SEL_RND,        ///< Random (uniform, for tie breaking)
            SEL_MERIT_MIN,  ///< With least merit
            SEL_MERIT_MAX,  ///< With highest merit
            SEL_DEGREE_MIN, ///< With smallest degree
            SEL_DEGREE_MAX, ///< With largest degree
            SEL_AFC_MIN,    ///< With smallest accumulated failure count
            SEL_AFC_MAX,    ///< With largest accumulated failure count
            SEL_ACTION_MIN, ///< With lowest action
            SEL_ACTION_MAX, ///< With highest action
            SEL_CHB_MIN,    ///< With lowest CHB
            SEL_CHB_MAX     ///< With highest CHB
        };
        using enum Select;

    protected:
        /// Which variable to select
        Select s;

    public:
        /// Initialize with strategy SEL_NONE
        BoolVarBranch();
        /// Initialize with random number generator \a r
        BoolVarBranch(const Rnd& r);
        /// Initialize with selection strategy \a s and tie-break limit function \a t
        BoolVarBranch(Select s, BranchTbl t);
        /// Initialize with selection strategy \a s, decay factor \a d, and tie-break limit function \a t
        BoolVarBranch(Select s, double d, BranchTbl t);
        /// Initialize with selection strategy \a s, AFC \a a, and tie-break limit function \a t
        BoolVarBranch(Select s, const BoolAFC& a, BranchTbl t);
        /// Initialize with selection strategy \a s, action \a a, and tie-break limit function \a t
        BoolVarBranch(Select s, const BoolAction& a, BranchTbl t);
        /// Initialize with selection strategy \a s, CHB \a c, and tie-break limit function \a t
        BoolVarBranch(Select s, const BoolCHB& c, BranchTbl t);
        /// Initialize with selection strategy \a s, branch merit function \a mf, and tie-break limit function \a t
        BoolVarBranch(Select s, BoolBranchMerit mf, BranchTbl t);
        /// Return selection strategy
        Select select() const;
        /// Expand decay factor into AFC or action
        void expand(Home home, const BoolVarArgs& x);
    };

    /**
     * \defgroup TaskModelIntBranchVar Variable selection for integer and Boolean variables
     * \ingroup TaskModelIntBranch
     */
    //@{
    /// Select first unassigned variable
    IntVarBranch INT_VAR_NONE();
    /// Select random variable (uniform distribution, for tie breaking)
    IntVarBranch INT_VAR_RND(const Rnd& r);
    /// Select variable with least merit according to branch merit function \a bm
    IntVarBranch INT_VAR_MERIT_MIN(IntBranchMerit bm, BranchTbl tbl = nullptr);
    /// Select variable with highest merit according to branch merit function \a bm
    IntVarBranch INT_VAR_MERIT_MAX(IntBranchMerit bm, BranchTbl tbl = nullptr);
    /// Select variable with smallest degree
    IntVarBranch INT_VAR_DEGREE_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest degree
    IntVarBranch INT_VAR_DEGREE_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest accumulated failure count with decay factor \a d
    IntVarBranch INT_VAR_AFC_MIN(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with smallest accumulated failure count
    IntVarBranch INT_VAR_AFC_MIN(const IntAFC& a, BranchTbl tbl = nullptr);
    /// Select variable with largest accumulated failure count with decay factor \a d
    IntVarBranch INT_VAR_AFC_MAX(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with largest accumulated failure count
    IntVarBranch INT_VAR_AFC_MAX(const IntAFC& a, BranchTbl tbl = nullptr);
    /// Select variable with lowest action with decay factor \a d
    IntVarBranch INT_VAR_ACTION_MIN(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with lowest action
    IntVarBranch INT_VAR_ACTION_MIN(const IntAction& a, BranchTbl tbl = nullptr);
    /// Select variable with highest action with decay factor \a d
    IntVarBranch INT_VAR_ACTION_MAX(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with highest action
    IntVarBranch INT_VAR_ACTION_MAX(const IntAction& a, BranchTbl tbl = nullptr);
    /// Select variable with lowest CHB Q-score
    IntVarBranch INT_VAR_CHB_MIN(const IntCHB& c, BranchTbl tbl = nullptr);
    /// Select variable with lowest CHB Q-score
    IntVarBranch INT_VAR_CHB_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest CHB Q-score
    IntVarBranch INT_VAR_CHB_MAX(const IntCHB& c, BranchTbl tbl = nullptr);
    /// Select variable with largest CHB Q-score
    IntVarBranch INT_VAR_CHB_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest min
    IntVarBranch INT_VAR_MIN_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest min
    IntVarBranch INT_VAR_MIN_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest max
    IntVarBranch INT_VAR_MAX_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest max
    IntVarBranch INT_VAR_MAX_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest domain size
    IntVarBranch INT_VAR_SIZE_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest domain size
    IntVarBranch INT_VAR_SIZE_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest degree divided by domain size
    IntVarBranch INT_VAR_DEGREE_SIZE_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest degree divided by domain size
    IntVarBranch INT_VAR_DEGREE_SIZE_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest accumulated failure count divided by domain size with decay factor \a d
    IntVarBranch INT_VAR_AFC_SIZE_MIN(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with smallest accumulated failure count divided by domain size
    IntVarBranch INT_VAR_AFC_SIZE_MIN(const IntAFC& a, BranchTbl tbl = nullptr);
    /// Select variable with largest accumulated failure count divided by domain size with decay factor \a d
    IntVarBranch INT_VAR_AFC_SIZE_MAX(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with largest accumulated failure count divided by domain size
    IntVarBranch INT_VAR_AFC_SIZE_MAX(const IntAFC& a, BranchTbl tbl = nullptr);
    /// Select variable with smallest action divided by domain size with decay factor \a d
    IntVarBranch INT_VAR_ACTION_SIZE_MIN(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with smallest action divided by domain size
    IntVarBranch INT_VAR_ACTION_SIZE_MIN(const IntAction& a, BranchTbl tbl = nullptr);
    /// Select variable with largest action divided by domain size with decay factor \a d
    IntVarBranch INT_VAR_ACTION_SIZE_MAX(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with largest action divided by domain size
    IntVarBranch INT_VAR_ACTION_SIZE_MAX(const IntAction& a, BranchTbl tbl = nullptr);
    /// Select variable with smallest CHB Q-score divided by domain size
    IntVarBranch INT_VAR_CHB_SIZE_MIN(const IntCHB& c, BranchTbl tbl = nullptr);
    /// Select variable with smallest CHB Q-score divided by domain size
    IntVarBranch INT_VAR_CHB_SIZE_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest CHB Q-score divided by domain size
    IntVarBranch INT_VAR_CHB_SIZE_MAX(const IntCHB& c, BranchTbl tbl = nullptr);
    /// Select variable with largest CHB Q-score divided by domain size
    IntVarBranch INT_VAR_CHB_SIZE_MAX(BranchTbl tbl = nullptr);
    /** \brief Select variable with smallest min-regret
     *
     * The min-regret of a variable is the difference between the
     * smallest and second-smallest value still in the domain.
     */
    IntVarBranch INT_VAR_REGRET_MIN_MIN(BranchTbl tbl = nullptr);
    /** \brief Select variable with largest min-regret
     *
     * The min-regret of a variable is the difference between the
     * smallest and second-smallest value still in the domain.
     */
    IntVarBranch INT_VAR_REGRET_MIN_MAX(BranchTbl tbl = nullptr);
    /** \brief Select variable with smallest max-regret
     *
     * The max-regret of a variable is the difference between the
     * largest and second-largest value still in the domain.
     */
    IntVarBranch INT_VAR_REGRET_MAX_MIN(BranchTbl tbl = nullptr);
    /** \brief Select variable with largest max-regret
     *
     * The max-regret of a variable is the difference between the
     * largest and second-largest value still in the domain.
     */
    IntVarBranch INT_VAR_REGRET_MAX_MAX(BranchTbl tbl = nullptr);
    /**
     * \brief Select the variable that failed most recently, otherwise as
     *        \a vars
     *
     * Keeps up to \a k variables whose alternatives failed most recently,
     * selecting the most recent one that is unassigned and passes the branch
     * filter, or falling back to \a vars. Value selection is unchanged. Throws
     * IllegalConflictSetSize if \a k is less than 1.
     *
     * Each branch() call has its own conflict set, shared across clones,
     * threads, portfolio assets, and restarts. Learns only from engines that
     * report failures (see Choice::alternative_failed()), so with LDS it
     * selects as \a vars does. Choices record their variable, so recomputation
     * and archives commit as before. With BAB, which stored nodes fail
     * unreported under a new bound depends on the recomputation distances, and
     * so can the search.
     *
     * Supported only by branch(), as the only or first selection of a
     * tie-break, and not with INT_VALUES_MIN or INT_VALUES_MAX. Other uses
     * (including assign(), symmetry breaking, and open lists) throw
     * UnsupportedLastConflict.
     *
     * Based on:
     *   Christophe Lecoutre, Lakhdar Saïs, Sébastien Tabary, Vincent Vidal.
     *   Reasoning from last conflict(s) in constraint programming.
     *   Artificial Intelligence 173(18), 2009.
     */
    IntVarBranch INT_VAR_LAST_CONFLICT(int k, const IntVarBranch& vars);

    /// Select first unassigned variable
    BoolVarBranch BOOL_VAR_NONE();
    /// Select random variable (uniform distribution, for tie breaking)
    BoolVarBranch BOOL_VAR_RND(const Rnd& r);
    /// Select variable with least merit according to branch merit function \a bm
    BoolVarBranch BOOL_VAR_MERIT_MIN(BoolBranchMerit bm, BranchTbl tbl = nullptr);
    /// Select variable with highest merit according to branch merit function \a bm
    BoolVarBranch BOOL_VAR_MERIT_MAX(BoolBranchMerit bm, BranchTbl tbl = nullptr);
    /// Select variable with smallest degree
    BoolVarBranch BOOL_VAR_DEGREE_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest degree
    BoolVarBranch BOOL_VAR_DEGREE_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest accumulated failure count with decay factor \a d
    BoolVarBranch BOOL_VAR_AFC_MIN(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with smallest accumulated failure count
    BoolVarBranch BOOL_VAR_AFC_MIN(const BoolAFC& a, BranchTbl tbl = nullptr);
    /// Select variable with largest accumulated failure count with decay factor \a d
    BoolVarBranch BOOL_VAR_AFC_MAX(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with largest accumulated failure count
    BoolVarBranch BOOL_VAR_AFC_MAX(const BoolAFC& a, BranchTbl tbl = nullptr);
    /// Select variable with lowest action with decay factor \a d
    BoolVarBranch BOOL_VAR_ACTION_MIN(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with lowest action
    BoolVarBranch BOOL_VAR_ACTION_MIN(const BoolAction& a, BranchTbl tbl = nullptr);
    /// Select variable with highest action with decay factor \a d
    BoolVarBranch BOOL_VAR_ACTION_MAX(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with highest action
    BoolVarBranch BOOL_VAR_ACTION_MAX(const BoolAction& a, BranchTbl tbl = nullptr);
    /// Select variable with lowest CHB Q-score
    BoolVarBranch BOOL_VAR_CHB_MIN(const BoolCHB& c, BranchTbl tbl = nullptr);
    /// Select variable with lowest CHB Q-score
    BoolVarBranch BOOL_VAR_CHB_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest CHB Q-score
    BoolVarBranch BOOL_VAR_CHB_MAX(const BoolCHB& c, BranchTbl tbl = nullptr);
    /// Select variable with largest CHB Q-score
    BoolVarBranch BOOL_VAR_CHB_MAX(BranchTbl tbl = nullptr);
    /**
     * \brief Select the variable that failed most recently, otherwise as
     *        \a vars
     *
     * As INT_VAR_LAST_CONFLICT, with any Boolean value selection.
     */
    BoolVarBranch BOOL_VAR_LAST_CONFLICT(int k, const BoolVarBranch& vars);
    //@}

} // namespace Gecode

#include <gecode/int/branch/var.hpp>

namespace Gecode {

    /**
     * \brief Which values to select for branching first
     *
     * \ingroup TaskModelIntBranch
     */
    class IntValBranch : public ValBranch<IntVar> {
    public:
        /// Which value selection
        enum class Select {
            SEL_MIN,       ///< Select smallest value
            SEL_MED,       ///< Select greatest value not greater than the median
            SEL_MAX,       ///< Select largest value
            SEL_RND,       ///< Select random value
            SEL_SPLIT_MIN, ///< Select values not greater than mean of smallest and largest value
            SEL_SPLIT_MAX, ///< Select values greater than mean of smallest and largest value
            SEL_RANGE_MIN, ///< Select the smallest range of the variable domain if it has several ranges, otherwise select values not greater than mean of smallest and largest value
            SEL_RANGE_MAX, ///< Select the largest range of the variable domain if it has several ranges, otherwise select values greater than mean of smallest and largest value
            SEL_VAL_COMMIT,   ///< Select value according to user-defined functions
            SEL_VALUES_MIN,   ///< Select all values starting from smallest
            SEL_VALUES_MAX,   ///< Select all values starting from largest
            SEL_SOLUTION_MIN, ///< Select stored solution value, otherwise smallest value
            SEL_SOLUTION_MED, ///< Select stored solution value, otherwise greatest value not greater than the median
            SEL_SOLUTION_MAX, ///< Select stored solution value, otherwise largest value
            SEL_SOLUTION_RND  ///< Select stored solution value, otherwise random value
        };
        using enum Select;

    protected:
        /// Which value to select
        Select s;
        /// Stored solution values (only for solution-guided selection)
        IntSolutionValues sv;

    public:
        /// Initialize with selection strategy \a s
        IntValBranch(Select s = SEL_MIN);
        /// Initialize with random number generator \a r
        IntValBranch(const Rnd& r);
        /// Initialize with value function \a f and commit function \a c
        IntValBranch(IntBranchVal v, IntBranchCommit c);
        /// Initialize with solution values \a v and \a fallback (see INT_VAL_SOLUTION)
        IntValBranch(const IntSolutionValues& v, const IntValBranch& fallback);
        /// Return selection strategy
        Select select() const;
        /// Return stored solution values (uninitialized if not solution-guided)
        const IntSolutionValues& solution_values() const;
    };

    /**
     * \brief Which values to select for branching first
     *
     * \ingroup TaskModelIntBranch
     */
    class BoolValBranch : public ValBranch<BoolVar> {
    public:
        /// Which value selection
        enum class Select {
            SEL_MIN,          ///< Select smallest value
            SEL_MAX,          ///< Select largest value
            SEL_RND,          ///< Select random value
            SEL_VAL_COMMIT,   ///< Select value according to user-defined functions
            SEL_SOLUTION_MIN, ///< Select stored solution value, otherwise smallest value
            SEL_SOLUTION_MAX, ///< Select stored solution value, otherwise largest value
            SEL_SOLUTION_RND  ///< Select stored solution value, otherwise random value
        };
        using enum Select;

    protected:
        /// Which value to select
        Select s;
        /// Stored solution values (only for solution-guided selection)
        IntSolutionValues sv;

    public:
        /// Initialize with selection strategy \a s
        BoolValBranch(Select s = SEL_MIN);
        /// Initialize with random number generator \a r
        BoolValBranch(const Rnd& r);
        /// Initialize with value function \a f and commit function \a c
        BoolValBranch(BoolBranchVal v, BoolBranchCommit c);
        /// Initialize with solution values \a v and \a fallback (see BOOL_VAL_SOLUTION)
        BoolValBranch(const IntSolutionValues& v, const BoolValBranch& fallback);
        /// Return selection strategy
        Select select() const;
        /// Return stored solution values (uninitialized if not solution-guided)
        const IntSolutionValues& solution_values() const;
    };

    /**
     * \defgroup TaskModelIntBranchVal Value selection for integer and Boolean variables
     * \ingroup TaskModelIntBranch
     */
    //@{
    /// Select smallest value
    IntValBranch INT_VAL_MIN();
    /// Select greatest value not greater than the median
    IntValBranch INT_VAL_MED();
    /// Select largest value
    IntValBranch INT_VAL_MAX();
    /// Select random value
    IntValBranch INT_VAL_RND(const Rnd& r);
    /// Select values not greater than mean of smallest and largest value
    IntValBranch INT_VAL_SPLIT_MIN();
    /// Select values greater than mean of smallest and largest value
    IntValBranch INT_VAL_SPLIT_MAX();
    /// Select the smallest range of the variable domain if it has several ranges, otherwise select values not greater than mean of smallest and largest value
    IntValBranch INT_VAL_RANGE_MIN();
    /// Select the largest range of the variable domain if it has several ranges, otherwise select values greater than mean of smallest and largest value
    IntValBranch INT_VAL_RANGE_MAX();
    /**
     * \brief Select value as defined by the value function \a v and commit function \a c
     * Uses a commit function as default that posts the constraints that
     * a variable \a x must be equal to a value \a n for the first alternative
     * and that \a x must be different from \a n for the second alternative.
     */
    IntValBranch INT_VAL(IntBranchVal v, IntBranchCommit c = nullptr);
    /// Try all values starting from smallest
    IntValBranch INT_VALUES_MIN();
    /// Try all values starting from largest
    IntValBranch INT_VALUES_MAX();
    /**
     * \brief Select the value stored in \a v, otherwise as \a fallback
     *
     * Selects the value stored at the variable's position \a i in \a v, or
     * falls back to \a fallback when \a v is empty, \a i is at least
     * v.size(), or the stored value is not in the domain. The first
     * alternative assigns the selected value and the second removes it.
     * Choices record their value, so later updates to \a v affect neither
     * recomputation nor no-goods.
     *
     * \a fallback must be INT_VAL_MIN, INT_VAL_MED, INT_VAL_MAX, or
     * INT_VAL_RND; others throw UnsupportedFallback. An uninitialized
     * \a v throws UninitializedSolutionValues.
     *
     * Based on solution-based phase saving:
     *   Emir Demirović, Geoffrey Chu, Peter J. Stuckey. Solution-based phase
     *   saving for CP: A value-selection heuristic to simulate local search
     *   behavior in complete solvers. CP 2018.
     * which follows:
     *   J. Christopher Beck. Solution-guided multi-point constructive search
     *   for job shop scheduling. JAIR 29, 2007.
     */
    IntValBranch INT_VAL_SOLUTION(const IntSolutionValues& v, const IntValBranch& fallback = INT_VAL_MIN());

    /// Select smallest value
    BoolValBranch BOOL_VAL_MIN();
    /// Select largest value
    BoolValBranch BOOL_VAL_MAX();
    /// Select random value
    BoolValBranch BOOL_VAL_RND(const Rnd& r);
    /**
     * \brief Select value as defined by the value function \a v and commit function \a c
     * Uses a commit function as default that posts the constraints that
     * a variable \a x must be equal to a value \a n for the first alternative
     * and that \a x must be different from \a n for the second alternative.
     */
    BoolValBranch BOOL_VAL(BoolBranchVal v, BoolBranchCommit c = nullptr);
    /**
     * \brief Select the value stored in \a v, otherwise as \a fallback
     *
     * As INT_VAL_SOLUTION, with BOOL_VAL_MIN, BOOL_VAL_MAX, or BOOL_VAL_RND
     * as fallback.
     */
    BoolValBranch BOOL_VAL_SOLUTION(const IntSolutionValues& v, const BoolValBranch& fallback = BOOL_VAL_MIN());
    //@}

} // namespace Gecode

#include <gecode/int/branch/val.hpp>

namespace Gecode {

    /**
     * \brief Which values to select for assignment
     *
     * \ingroup TaskModelIntBranch
     */
    class IntAssign : public ValBranch<IntVar> {
    public:
        /// Which value selection
        enum class Select {
            SEL_MIN,       ///< Select smallest value
            SEL_MED,       ///< Select greatest value not greater than the median
            SEL_MAX,       ///< Select largest value
            SEL_RND,       ///< Select random value
            SEL_VAL_COMMIT ///< Select value according to user-defined functions
        };
        using enum Select;

    protected:
        /// Which value to select
        Select s;

    public:
        /// Initialize with selection strategy \a s
        IntAssign(Select s = SEL_MIN);
        /// Initialize with random number generator \a r
        IntAssign(const Rnd& r);
        /// Initialize with value function \a f and commit function \a c
        IntAssign(IntBranchVal v, IntBranchCommit c);
        /// Return selection strategy
        Select select() const;
    };

    /**
     * \brief Which values to select for assignment
     *
     * \ingroup TaskModelIntBranch
     */
    class BoolAssign : public ValBranch<BoolVar> {
    public:
        /// Which value selection
        enum class Select {
            SEL_MIN,       ///< Select smallest value
            SEL_MAX,       ///< Select largest value
            SEL_RND,       ///< Select random value
            SEL_VAL_COMMIT ///< Select value according to user-defined functions
        };
        using enum Select;

    protected:
        /// Which value to select
        Select s;

    public:
        /// Initialize with selection strategy \a s
        BoolAssign(Select s = SEL_MIN);
        /// Initialize with random number generator \a r
        BoolAssign(const Rnd& r);
        /// Initialize with value function \a f and commit function \a c
        BoolAssign(BoolBranchVal v, BoolBranchCommit c);
        /// Return selection strategy
        Select select() const;
    };

    /**
     * \defgroup TaskModelIntBranchAssign Value selection for assigning integer variables
     * \ingroup TaskModelIntBranch
     */
    //@{
    /// Select smallest value
    IntAssign INT_ASSIGN_MIN();
    /// Select greatest value not greater than the median
    IntAssign INT_ASSIGN_MED();
    /// Select largest value
    IntAssign INT_ASSIGN_MAX();
    /// Select random value
    IntAssign INT_ASSIGN_RND(const Rnd& r);
    /**
     * \brief Select value as defined by the value function \a v and commit function \a c
     *
     * Uses a commit function as default that posts the constraint that
     * a variable \a x must be equal to the value \a n.
     */
    IntAssign INT_ASSIGN(IntBranchVal v, IntBranchCommit c = nullptr);

    /// Select smallest value
    BoolAssign BOOL_ASSIGN_MIN();
    /// Select largest value
    BoolAssign BOOL_ASSIGN_MAX();
    /// Select random value
    BoolAssign BOOL_ASSIGN_RND(const Rnd& r);
    /**
     * \brief Select value as defined by the value function \a v and commit function \a c
     *
     * Uses a commit function as default that posts the constraint that
     * a variable \a x must be equal to the value \a n.
     */
    BoolAssign BOOL_ASSIGN(BoolBranchVal v, BoolBranchCommit c = nullptr);
    //@}

} // namespace Gecode

#include <gecode/int/branch/assign.hpp>

namespace Gecode {

    /**
     * \brief Branch over \a x with variable selection \a vars and value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, const IntVarArgs& x, IntVarBranch vars, const IntValBranch& vals,
                                  IntBranchFilter bf = nullptr, IntVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with tie-breaking variable selection \a vars and value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, const IntVarArgs& x, TieBreak<IntVarBranch> vars, const IntValBranch& vals,
                                  IntBranchFilter bf = nullptr, IntVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, IntVar x, const IntValBranch& vals, IntVarValPrint vvp = nullptr);
    /**
     * \brief Branch over the eventual integer list \a x
     *
     * Selects the first unassigned materialized variable and its minimum
     * value. Once all materialized variables are assigned, tries closing the
     * list before extending it by one position.
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, OpenIntVarList x);
    /**
     * \brief Branch over the eventual Boolean list \a x
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, OpenBoolVarList x);
    /**
     * \brief Branch over an open integer list with standard selectors
     *
     * Selectors consider all materialized positions accepted by the filter.
     * Once no unassigned variable is accepted, the brancher tries closing at
     * known_length() before requiring another position and resuming
     * value selection. Filters and callbacks receive the position in the list.
     * Variables rejected by the filter may be unassigned in a solution.
     * Without a practical bound on list length, search can be very expensive.
     *
     * To decide the length before list values, post an ordinary brancher on
     * x.length() before the list brancher, for example:
     * \code
     * branch(home,x.length(),INT_VAL_MIN());
     * branch(home,x,INT_VAR_SIZE_MIN(),INT_VAL_MIN());
     * \endcode
     * Branchers run in posting order. Once the length is assigned, propagation
     * materializes that many positions before the list brancher selects values.
     *
     * Action and CHB selection require the complete list to be materialized
     * when posting; otherwise Int::UnknownBranching is thrown.
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, OpenIntVarList x, IntVarBranch vars, const IntValBranch& vals,
                                  IntBranchFilter bf = nullptr, IntVarValPrint vvp = nullptr);
    /// Branch over an open integer list with tie-breaking selectors
    GECODE_INT_EXPORT void branch(Home home, OpenIntVarList x, const TieBreak<IntVarBranch>& vars,
                                  const IntValBranch& vals, IntBranchFilter bf = nullptr, IntVarValPrint vvp = nullptr);
    /**
     * \brief Branch over an open Boolean list with standard selectors
     *
     * The incremental branching, filter, and Action/CHB restrictions are as
     * for integers.
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, OpenBoolVarList x, BoolVarBranch vars, const BoolValBranch& vals,
                                  BoolBranchFilter bf = nullptr, BoolVarValPrint vvp = nullptr);
    /// Branch over an open Boolean list with tie-breaking selectors
    GECODE_INT_EXPORT void branch(Home home, OpenBoolVarList x, const TieBreak<BoolVarBranch>& vars,
                                  const BoolValBranch& vals, BoolBranchFilter bf = nullptr,
                                  BoolVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with variable selection \a vars and value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, const BoolVarArgs& x, BoolVarBranch vars, const BoolValBranch& vals,
                                  BoolBranchFilter bf = nullptr, BoolVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with tie-breaking variable selection \a vars and value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, const BoolVarArgs& x, TieBreak<BoolVarBranch> vars,
                                  const BoolValBranch& vals, BoolBranchFilter bf = nullptr,
                                  BoolVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, BoolVar x, const BoolValBranch& vals, BoolVarValPrint vvp = nullptr);

    /**
     * \brief Assign all \a x with variable selection \a vars with value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void assign(Home home, const IntVarArgs& x, IntVarBranch vars, const IntAssign& vals,
                                  IntBranchFilter bf = nullptr, IntVarValPrint vvp = nullptr);
    /**
     * \brief Assign all \a x with tie-breaking variable selection \a vars and value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void assign(Home home, const IntVarArgs& x, TieBreak<IntVarBranch> vars, const IntAssign& vals,
                                  IntBranchFilter bf = nullptr, IntVarValPrint vvp = nullptr);
    /**
     * \brief Assign \a x with value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void assign(Home home, IntVar x, const IntAssign& vals, IntVarValPrint vvp = nullptr);
    /**
     * \brief Assign all \a x with variable selection \a vars with value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void assign(Home home, const BoolVarArgs& x, BoolVarBranch vars, const BoolAssign& vals,
                                  BoolBranchFilter bf = nullptr, BoolVarValPrint vvp = nullptr);
    /**
     * \brief Assign all \a x with tie-breaking variable selection \a vars and value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void assign(Home home, const BoolVarArgs& x, TieBreak<BoolVarBranch> vars, const BoolAssign& vals,
                                  BoolBranchFilter bf = nullptr, BoolVarValPrint vvp = nullptr);
    /**
     * \brief Assign \a x with value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void assign(Home home, BoolVar x, const BoolAssign& vals, BoolVarValPrint vvp = nullptr);

} // namespace Gecode

namespace Gecode {

    /**
     * \brief Branch over \a x with value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    void branch(Home home, const IntVarArgs& x, const IntValBranch& vals, IntBranchFilter bf = nullptr,
                IntVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    void branch(Home home, const BoolVarArgs& x, const BoolValBranch& vals, BoolBranchFilter bf = nullptr,
                BoolVarValPrint vvp = nullptr);

    /**
     * \brief Assign all \a x with value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    void assign(Home home, const IntVarArgs& x, const IntAssign& vals, IntBranchFilter bf = nullptr,
                IntVarValPrint vvp = nullptr);
    /**
     * \brief Assign all \a x with value selection \a vals
     *
     * \ingroup TaskModelIntBranch
     */
    void assign(Home home, const BoolVarArgs& x, const BoolAssign& vals, BoolBranchFilter bf = nullptr,
                BoolVarValPrint vvp = nullptr);

} // namespace Gecode

#include <gecode/int/branch.hpp>

namespace Gecode {

    /** Print DFA \a d
     * \relates Gecode::DFA
     */
    template <class Char, class Traits>
    std::basic_ostream<Char, Traits>& operator<<(std::basic_ostream<Char, Traits>& os, const DFA& d);

    /** Print TupleSet \a ts
     * \relates Gecode::TupleSet
     */
    template <class Char, class Traits>
    std::basic_ostream<Char, Traits>& operator<<(std::basic_ostream<Char, Traits>& os, const TupleSet& ts);

} // namespace Gecode

// LDSB-related declarations.
namespace Gecode {

    namespace Int::LDSB {
        class SymmetryObject;
    } // namespace Int::LDSB

    /**
     * \brief A reference-counted pointer to a SymmetryObject
     *
     * \ingroup TaskModelIntBranch
     */
    class GECODE_INT_EXPORT SymmetryHandle {
    public:
        /// Symmetry object that this handle refers to.
        Int::LDSB::SymmetryObject* ref;
        /// Increment counter
        void increment();
        /// Decrement counter
        void decrement();

        /// Default constructor
        SymmetryHandle();
        /// Initialies with a SymmetryObject
        SymmetryHandle(Int::LDSB::SymmetryObject* o);
        /// Copy constructor
        SymmetryHandle(const SymmetryHandle& h);
        /// Assignment operator
        SymmetryHandle& operator=(const SymmetryHandle& h);
        /// Destructor
        ~SymmetryHandle();
    };
    class Symmetries;
    /// Traits of %Symmetries
    template <>
    class ArrayTraits<ArgArray<SymmetryHandle>> {
    public:
        using StorageType = Symmetries;
        using ValueType = SymmetryHandle;
        using ArgsType = Symmetries;
    };

    /**
     * \defgroup TaskModelIntBranchSymm Symmetry declarations
     *
     * \ingroup TaskModelIntBranch
     */
    //@{
    /// Collection of symmetries
    class Symmetries : public ArgArray<SymmetryHandle> {};
    // If this is instead a typedef, strange things happen with the
    // overloading of the "branch" function.

    /// Variables in \a x are interchangeable
    GECODE_INT_EXPORT SymmetryHandle variable_symmetry(const IntVarArgs& x);
    /// Variables in \a x are interchangeable
    GECODE_INT_EXPORT SymmetryHandle variable_symmetry(const BoolVarArgs& x);
    /// Specified variables in \a x are interchangeable
    GECODE_INT_EXPORT SymmetryHandle variable_symmetry(const IntVarArgs& x, const IntArgs& indices);
    /// Values in \a v are interchangeable
    GECODE_INT_EXPORT SymmetryHandle value_symmetry(const IntArgs& v);
    /// Values in \a v are interchangeable
    GECODE_INT_EXPORT SymmetryHandle value_symmetry(const IntSet& v);
    /// All values in the domain of the given variable are interchangeable
    GECODE_INT_EXPORT SymmetryHandle value_symmetry(IntVar vars);
    /**
     * \brief Variable sequences in \a x of size \a ss are interchangeable
     *
     * The size of \a x must be a multiple of \a ss.
     */
    GECODE_INT_EXPORT
    SymmetryHandle variable_sequence_symmetry(const IntVarArgs& x, int ss);
    /**
     * \brief Variable sequences in \a x of size \a ss are interchangeable
     *
     * The size of \a x must be a multiple of \a ss.
     */
    GECODE_INT_EXPORT
    SymmetryHandle variable_sequence_symmetry(const BoolVarArgs& x, int ss);
    /**
     * \brief Value sequences in \a v of size \a ss are interchangeable
     *
     * The size of \a v must be a multiple of \a ss.
     */
    GECODE_INT_EXPORT
    SymmetryHandle value_sequence_symmetry(const IntArgs& v, int ss);

    /**
     * \brief The values from \a lower to \a upper (inclusive) can be reflected
     *
     * Throws Int::OutOfLimits if the range holds more than INT_MAX values.
     */
    GECODE_INT_EXPORT SymmetryHandle values_reflect(int lower, int upper);
    /// Reflect the bounds of \a x, with the same range limit as values_reflect(int,int)
    GECODE_INT_EXPORT SymmetryHandle values_reflect(IntVar x);
    //@}

    /**
     * \brief Branch over \a x with variable selection \a vars and value
     * selection \a vals with symmetry breaking
     *
     * Throws LDSBBadValueSelection exception if \a vals is any of
     * SEL_SPLIT_MIN, SEL_SPLIT_MAX, SEL_RANGE_MIN, SEL_RANGE_MAX,
     * SEL_VALUES_MIN, and SEL_VALUES_MAX, or if \a vals is
     * SEL_VAL_COMMIT with a custom commit function.
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, const IntVarArgs& x, IntVarBranch vars, const IntValBranch& vals,
                                  const Symmetries& syms, IntBranchFilter bf = nullptr, IntVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with tie-breaking variable selection \a
     * vars and value selection \a vals with symmetry breaking
     *
     * Throws LDSBBadValueSelection exception if \a vals is any of
     * SEL_SPLIT_MIN, SEL_SPLIT_MAX, SEL_RANGE_MIN, SEL_RANGE_MAX,
     * SEL_VALUES_MIN, and SEL_VALUES_MAX, or if \a vals is
     * SEL_VAL_COMMIT with a custom commit function.
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, const IntVarArgs& x, TieBreak<IntVarBranch> vars, const IntValBranch& vals,
                                  const Symmetries& syms, IntBranchFilter bf = nullptr, IntVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with variable selection \a vars and value
     * selection \a vals with symmetry breaking
     *
     * Throws LDSBBadValueSelection exception if \a vals is any of
     * SEL_SPLIT_MIN, SEL_SPLIT_MAX, SEL_RANGE_MIN, SEL_RANGE_MAX,
     * SEL_VALUES_MIN, and SEL_VALUES_MAX, or if \a vals is
     * SEL_VAL_COMMIT with a custom commit function.
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, const BoolVarArgs& x, BoolVarBranch vars, const BoolValBranch& vals,
                                  const Symmetries& syms, BoolBranchFilter bf = nullptr, BoolVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with tie-breaking variable selection \a
     * vars and value selection \a vals with symmetry breaking
     *
     * Throws LDSBBadValueSelection exception if \a vals is any of
     * SEL_SPLIT_MIN, SEL_SPLIT_MAX, SEL_RANGE_MIN, SEL_RANGE_MAX,
     * SEL_VALUES_MIN, and SEL_VALUES_MAX, or if \a vals is
     * SEL_VAL_COMMIT with a custom commit function.
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void branch(Home home, const BoolVarArgs& x, TieBreak<BoolVarBranch> vars,
                                  const BoolValBranch& vals, const Symmetries& syms, BoolBranchFilter bf = nullptr,
                                  BoolVarValPrint vvp = nullptr);

#ifdef GECODE_HAS_CBS

    /**
     * \brief Branch over \a x using counting-based search
     *
     * Branches on the <variable, value> pair that has the highest solution
     * density across all active propagators. Computing solution density is
     * currently supported for the following propagators:
     *
     *   - Gecode::Int::Distinct::Val
     *   - Gecode::Int::Distinct::Bnd
     *   - Gecode::Int::Distinct::Dom
     *   - More to come...
     *
     * If the space does not contain any of the preceding propagators, this
     * brancher won't be able to make any branching choices. For more details,
     * please see the documentation in MPG, section ?.
     *
     * To use this brancher, Gecode needs to be compiled with --enable-cbs.
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void cbs_branch(Home home, const IntVarArgs& x);

    /**
     * \brief Branch over \a x using counting-based search
     *
     * Branches on the <variable, value> pair that has the highest solution
     * density across all active propagators. Computing solution density is
     * currently supported for the following propagators:
     *
     *   - Gecode::Int::Distinct::Val
     *   - Gecode::Int::Distinct::Bnd
     *   - Gecode::Int::Distinct::Dom
     *   - More to come...
     *
     * If the space does not contain any of the preceding propagators, this
     * brancher won't be able to make any branching choices. For more details,
     * please see the documentation in MPG, section ?.
     *
     * To use this brancher, Gecode needs to be compiled with --enable-cbs.
     *
     * \ingroup TaskModelIntBranch
     */
    GECODE_INT_EXPORT void cbs_branch(Home home, const BoolVarArgs& x);

#endif

} // namespace Gecode

namespace Gecode {

    /*
     * \brief Relaxed assignment of variables in \a x from values in \a sx
     *
     * The variables in \a x are assigned values from the assigned variables
     * in the solution \a sx with a relaxation probability \a p. That is,
     * if \f$p=0.1\f$ approximately 10% of the variables in \a x will be
     * assigned a value from \a sx.
     *
     * The random numbers are generated from a copy of the generator \a r,
     * so the caller's generator does not advance: successive relaxations
     * need distinct generators, for example Rnd::split(). At least
     * one variable will not be assigned: in case the relaxation attempt
     * would suggest that all variables should be assigned, a single
     * variable will be selected randomly to remain unassigned.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a x and
     * \a sx are of different size.
     *
     * Throws an exception of type Int::OutOfLimits, if \a p is not between
     * \a 0.0 and \a 1.0.
     *
     * \ingroup TaskModelInt
     */
    GECODE_INT_EXPORT void relax(Home home, const IntVarArgs& x, const IntVarArgs& sx, const Rnd& r, double p);

    /*
     * \brief Relaxed assignment of variables in \a x from values in \a sx
     *
     * The variables in \a x are assigned values from the assigned variables
     * in the solution \a sx with a relaxation probability \a p. That is,
     * if \f$p=0.1\f$ approximately 10% of the variables in \a x will be
     * assigned a value from \a sx.
     *
     * The random numbers are generated from a copy of the generator \a r,
     * so the caller's generator does not advance: successive relaxations
     * need distinct generators, for example Rnd::split(). At least
     * one variable will not be assigned: in case the relaxation attempt
     * would suggest that all variables should be assigned, a single
     * variable will be selected randomly to remain unassigned.
     *
     * Throws an exception of type Int::ArgumentSizeMismatch, if \a x and
     * \a sx are of different size.
     *
     * Throws an exception of type Int::OutOfLimits, if \a p is not between
     * \a 0.0 and \a 1.0.
     *
     * \ingroup TaskModelInt
     */
    GECODE_INT_EXPORT void relax(Home home, const BoolVarArgs& x, const BoolVarArgs& sx, const Rnd& r, double p);

} // namespace Gecode

#include <gecode/int/trace/int-trace-view.hpp>
#include <gecode/int/trace/bool-trace-view.hpp>

namespace Gecode {

    /**
     * \defgroup TaskIntTrace Tracing for integer and Boolean variables
     * \ingroup TaskTrace
     */

    /**
     * \brief Trace delta information for integer variables
     * \ingroup TaskIntTrace
     */
    class IntTraceDelta : public Iter::Ranges::Diff<Iter::Ranges::RangeList, Int::ViewRanges<Int::IntView>> {
    protected:
        /// Iterator over the new values
        Int::ViewRanges<Int::IntView> rn;
        /// Iterator over the old values
        Iter::Ranges::RangeList ro;

    public:
        /// \name Constructors and initialization
        //@{
        /// Initialize with old trace view \a o, new view \a n, and delta \a d
        IntTraceDelta(Int::IntTraceView o, Int::IntView n, const Delta& d);
        //@}
    };

    /**
     * \brief Trace delta information for Boolean variables
     * \ingroup TaskIntTrace
     */
    class BoolTraceDelta {
    protected:
        /// Delta information
        int delta;

    public:
        /// \name Constructors and initialization
        //@{
        /// Initialize with old trace view \a o, new view \a n, and delta \a d
        BoolTraceDelta(Int::BoolTraceView o, Int::BoolView n, const Delta& d);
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

} // namespace Gecode

#include <gecode/int/trace/int-delta.hpp>
#include <gecode/int/trace/bool-delta.hpp>

#include <gecode/int/trace/traits.hpp>

namespace Gecode {

    /**
     * \brief Tracer for integer variables
     * \ingroup TaskIntTrace
     */
    using IntTracer = ViewTracer<Int::IntView>;
    /**
     * \brief Trace recorder for integer variables
     * \ingroup TaskIntTrace
     */
    using IntTraceRecorder = ViewTraceRecorder<Int::IntView>;

    /**
     * \brief Standard integer variable tracer
     * \ingroup TaskIntTrace
     */
    class GECODE_INT_EXPORT StdIntTracer : public IntTracer {
    protected:
        /// Output stream to use
        std::ostream& os;

    public:
        /// Initialize with output stream \a os0 and events \ e
        StdIntTracer(std::ostream& os0 = std::cerr);
        /// Print init information
        void init(const Space& home, const IntTraceRecorder& t) override;
        /// Print prune information
        void prune(const Space& home, const IntTraceRecorder& t, const ViewTraceInfo& vti, int i,
                   IntTraceDelta& d) override;
        /// Print fixpoint information
        void fix(const Space& home, const IntTraceRecorder& t) override;
        /// Print failure information
        void fail(const Space& home, const IntTraceRecorder& t) override;
        /// Print that trace recorder is done
        void done(const Space& home, const IntTraceRecorder& t) override;
        /// Default tracer (printing to std::cerr)
        static StdIntTracer def;
    };

    /**
     * \brief Tracer for Boolean variables
     * \ingroup TaskIntTrace
     */
    using BoolTracer = ViewTracer<Int::BoolView>;
    /**
     * \brief Trace recorder for Boolean variables
     * \ingroup TaskIntTrace
     */
    using BoolTraceRecorder = ViewTraceRecorder<Int::BoolView>;

    /**
     * \brief Standard Boolean variable tracer
     * \ingroup TaskIntTrace
     */
    class GECODE_INT_EXPORT StdBoolTracer : public BoolTracer {
    protected:
        /// Output stream to use
        std::ostream& os;

    public:
        /// Initialize with output stream \a os0
        StdBoolTracer(std::ostream& os0 = std::cerr);
        /// Print init information
        void init(const Space& home, const BoolTraceRecorder& t) override;
        /// Print prune information
        void prune(const Space& home, const BoolTraceRecorder& t, const ViewTraceInfo& vti, int i,
                   BoolTraceDelta& d) override;
        /// Print fixpoint information
        void fix(const Space& home, const BoolTraceRecorder& t) override;
        /// Print failure information
        void fail(const Space& home, const BoolTraceRecorder& t) override;
        /// Print that trace recorder is done
        void done(const Space& home, const BoolTraceRecorder& t) override;
        /// Default tracer (printing to std::cerr)
        static StdBoolTracer def;
    };

    /**
     * \brief Create a tracer for integer variables
     * \ingroup TaskIntTrace
     */
    GECODE_INT_EXPORT void trace(Home home, const IntVarArgs& x, const TraceFilter& tf,
                                 int te = (TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE),
                                 IntTracer& t = StdIntTracer::def);
    /**
     * \brief Create a tracer for integer variables
     * \ingroup TaskIntTrace
     */
    void trace(Home home, const IntVarArgs& x, int te = (TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE),
               IntTracer& t = StdIntTracer::def);

    /**
     * \brief Create a tracer for Boolean Variables
     * \ingroup TaskIntTrace
     */
    GECODE_INT_EXPORT void trace(Home home, const BoolVarArgs& x, const TraceFilter& tf,
                                 int te = (TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE),
                                 BoolTracer& t = StdBoolTracer::def);
    /**
     * \brief Create a tracer for Boolean Variables
     * \ingroup TaskIntTrace
     */
    void trace(Home home, const BoolVarArgs& x, int te = (TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE),
               BoolTracer& t = StdBoolTracer::def);

} // namespace Gecode

#include <gecode/int/trace.hpp>

#endif

// IFDEF: GECODE_HAS_INT_VARS
// STATISTICS: int-post
