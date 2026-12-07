/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *     Guido Tack <tack@gecode.dev>
 *     Vincent Barichard <Vincent.Barichard@univ-angers.fr>
 *
 *  Copyright:
 *     Christian Schulte, 2002
 *     Guido Tack, 2004
 *     Vincent Barichard, 2012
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

#ifndef GECODE_FLOAT_HH
#define GECODE_FLOAT_HH

#include <cfenv>
#include <climits>
#include <cfloat>
#include <cmath>
#include <iostream>
#include <limits>

#include <functional>

#include <gecode/kernel.hh>
#include <gecode/int.hh>

/*
 * Configure linking
 *
 */
#if !defined(GECODE_STATIC_LIBS) && (defined(__CYGWIN__) || defined(__MINGW32__) || defined(_MSC_VER))

#ifdef GECODE_BUILD_FLOAT
#define GECODE_FLOAT_EXPORT __declspec(dllexport)
#else
#define GECODE_FLOAT_EXPORT __declspec(dllimport)
#endif

#else

#ifdef GECODE_GCC_HAS_CLASS_VISIBILITY
#define GECODE_FLOAT_EXPORT __attribute__((visibility("default")))
#else
#define GECODE_FLOAT_EXPORT
#endif

#endif

/*
 * Configure rounding control
 *
 */

// cl.exe on x86 and x64 sets the rounding mode with _control87. clang-cl
// defines __x86_64__ and uses <cfenv> like every other compiler.
#if defined(_MSC_VER) && !defined(__x86_64__) && (defined(_M_X64) || defined(_M_IX86))
#define GECODE_FLOAT_MODE_CONTROL87
#include <float.h>
#endif
// MSVC on x64, or on x86 with SSE, sets the direction in every operation.
#if defined(_MSC_VER) && (defined(_M_X64) || (defined(_M_IX86_FP) && (_M_IX86_FP > 0)))
#define GECODE_FLOAT_DIRECTED_PER_OPERATION
#endif

/**
 * \namespace Gecode::Float
 * \brief Floating point numbers
 *
 * The Gecode::Float namespace contains all functionality required
 * to program propagators and branchers for floating point numbers.
 * In addition, all propagators and branchers for floating point
 * numbers provided by %Gecode are contained as nested namespaces.
 *
 */

#include <gecode/float/exception.hpp>

#include <gecode/float/nextafter.hpp>

namespace Gecode {

    /**
     * \brief Floating point number base type
     *
     * This type defines the interval bounds used for representing floating
     * point values.
     * \ingroup TaskModelFloatVars
     */
    using FloatNum = double;

    /// Compare objective value \a x with \a y for direction \a s
    forceinline SpaceComparison
    compare_float(FloatNum x, FloatNum y, Sense s) {
        if (x == y)
            return SpaceComparison::Equivalent;
        return ((x < y) == (s == Sense::Minimize)) ? SpaceComparison::Better : SpaceComparison::Worse;
    }

    /// Return lower bound of \f$\pi/2\f$
    FloatNum pi_half_lower();
    /// Return upper bound of \f$\pi/2\f$
    FloatNum pi_half_upper();
    /// Return lower bound of \f$\pi\f$
    FloatNum pi_lower();
    /// Return upper bound of \f$\pi\f$
    FloatNum pi_upper();
    /// Return lower bound of \f$2\pi\f$
    FloatNum pi_twice_lower();
    /// Return upper bound of \f$2\pi\f$
    FloatNum pi_twice_upper();

    // Forward declaration
    class FloatVal;

} // namespace Gecode

#include <gecode/float/num.hpp>

namespace Gecode::Float {

    /**
     * \brief Floating-point rounding operations without state saving
     *
     * Rounds lower bounds toward \f$-\infty\f$ and upper bounds toward
     * \f$+\infty\f$ without requiring `-frounding-math`, `/fp:strict`, or
     * `#pragma STDC FENV_ACCESS`. Operands and results pass through barrier()
     * (an empty volatile `asm` register constraint on GCC/Clang, or a volatile
     * round-trip on other compilers) to prevent constant folding, result
     * sharing across directions, and reordering across mode changes. Assumes
     * IEEE binary64 arithmetic in SSE2 or AArch64 registers; x87 arithmetic
     * and `-ffast-math` are unsupported.
     *
     * Uses `std::fegetround`/`std::fesetround`, or `_control87` under
     * GECODE_FLOAT_MODE_CONTROL87 (MSVC on x86/x64, masking FP exceptions and
     * selecting 64-bit precision on x86 while active). Without
     * GECODE_FLOAT_DIRECTED_PER_OPERATION, operations assume upward rounding
     * between calls (computing lower bounds via negation, except sqrt_down()
     * and median() which switch temporarily); with it, each operation sets
     * its own direction. int_down() and int_up() use `std::floor` and
     * `std::ceil`. RoundingBase never changes the mode on construction; use
     * Rounding to save the caller's mode, enter upward mode when required,
     * and restore the saved mode on destruction.
     *
     * \ingroup TaskModelFloatVars
     */
    class RoundingBase {
    protected:
        /// \name Rounding mode control
        //@{
#ifdef GECODE_FLOAT_MODE_CONTROL87
        /// Floating-point control word, as returned by `_control87`
        using Mode = unsigned int;
#else
        /// Rounding mode, one of the `FE_*` values of `<cfenv>`
        using Mode = int;
#endif
        /// Return the current rounding mode
        static Mode current_mode();
        /// Restore mode \a m, as returned by current_mode()
        static void restore_mode(Mode m);
        /// Round toward \f$+\infty\f$
        static void upward();
        /// Round toward \f$-\infty\f$
        static void downward();
        /// Round to nearest
        static void to_nearest();
        /// Set the mode that the arithmetic operations expect between calls
        static void init();
        //@}

    private:
        /// Return \a x unchanged, hidden from the optimizer (see the class comment)
        static FloatNum barrier(FloatNum x);
        /// Return the midpoint of \a x and \a y, rounded to nearest and without overflow
        static FloatNum nearest_median(FloatNum x, FloatNum y);

    public:
        /// \name Arithmetic operations
        //@{
        /// Return lower bound of \a x plus \a y (domain: \f$ [-\infty;+\infty][-\infty;+\infty]\f$)
        FloatNum add_down(FloatNum x, FloatNum y);
        /// Return upper bound of \a x plus \a y (domain: \f$ [-\infty;+\infty] [-\infty;+\infty]\f$)
        FloatNum add_up(FloatNum x, FloatNum y);
        /// Return lower bound of \a x minus \a y (domain: \f$ [-\infty;+\infty] [-\infty;+\infty]\f$)
        FloatNum sub_down(FloatNum x, FloatNum y);
        /// Return upper bound of \a x minus \a y (domain: \f$ [-\infty;+\infty] [-\infty;+\infty]\f$)
        FloatNum sub_up(FloatNum x, FloatNum y);
        /// Return lower bound of \a x times \a y (domain: \f$ [-\infty;+\infty] [-\infty;+\infty]\f$)
        FloatNum mul_down(FloatNum x, FloatNum y);
        /// Return upper bound of \a x times \a y (domain: \f$ [-\infty;+\infty] [-\infty;+\infty]\f$)
        FloatNum mul_up(FloatNum x, FloatNum y);
        /// Return lower bound of \a x divided by \a y (domain: \f$ [-\infty;+\infty] ([-\infty;+\infty]-{0})   \f$)
        FloatNum div_down(FloatNum x, FloatNum y);
        /// Return upper bound of \a x divided \a y (domain: \f$ [-\infty;+\infty] ([-\infty;+\infty]-{0})\f$)
        FloatNum div_up(FloatNum x, FloatNum y);
        /// Return lower bound of square root of \a x (domain: \f$ ]0;+\infty]   \f$)
        FloatNum sqrt_down(FloatNum x);
        /// Return upper bound of square root of \a x (domain: \f$ ]0;+\infty]\f$)
        FloatNum sqrt_up(FloatNum x);
        //@}

        /// \name Miscellaneous operations
        //@{
        /// Return an overflow-safe median of \a l and \a u, where \a l <= \a u
        FloatNum median(FloatNum l, FloatNum u);
        /// Return next downward-rounded integer of \a x (domain: \f$ [-\infty;+\infty]\f$)
        FloatNum int_down(FloatNum x);
        /// Return next upward-rounded integer of \a x (domain: \f$ [-\infty;+\infty] \f$)
        FloatNum int_up(FloatNum x);
        //@}

#ifdef GECODE_HAS_MPFR
        /// \name Exponential functions
        //@{
        /// Return lower bound of exponential of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum exp_down(FloatNum x);
        /// Return upper bound of exponential of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum exp_up(FloatNum x);
        /// Return lower bound of logarithm of \a x (domain: \f$ ]0;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum log_down(FloatNum x);
        /// Return upper bound of logarithm of \a x (domain: \f$ ]0;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum log_up(FloatNum x);
        //@}

        /// \name Trigonometric functions
        //@{
        /// Return lower bound of sine of \a x (domain: \f$ [0;2\pi]\f$)
        GECODE_FLOAT_EXPORT FloatNum sin_down(FloatNum x);
        /// Return upper bound of sine of \a x (domain: \f$ [0;2\pi]\f$)
        GECODE_FLOAT_EXPORT FloatNum sin_up(FloatNum x);
        /// Return lower bound of cosine of \a x (domain: \f$ [0;2\pi]\f$)
        GECODE_FLOAT_EXPORT FloatNum cos_down(FloatNum x);
        /// Return upper bound of cosine of \a x (domain: \f$ [0;2\pi]\f$)
        GECODE_FLOAT_EXPORT FloatNum cos_up(FloatNum x);
        /// Return lower bound of tangent of \a x (domain: \f$ ]-\pi/2;\pi/2[\f$)
        GECODE_FLOAT_EXPORT FloatNum tan_down(FloatNum x);
        /// Return upper bound of tangent of \a x (domain: \f$ ]-\pi/2;\pi/2[\f$)
        GECODE_FLOAT_EXPORT FloatNum tan_up(FloatNum x);
        //@}

        /// \name Inverse trigonometric functions
        //@{
        /// Return lower bound of arcsine of \a x (domain: \f$ [-1;1]\f$)
        GECODE_FLOAT_EXPORT FloatNum asin_down(FloatNum x);
        /// Return upper bound of arcsine of \a x (domain: \f$ [-1;1]\f$)
        GECODE_FLOAT_EXPORT FloatNum asin_up(FloatNum x);
        /// Return lower bound of arccosine of \a x (domain: \f$ [-1;1]\f$)
        GECODE_FLOAT_EXPORT FloatNum acos_down(FloatNum x);
        /// Return upper bound of arccossine of \a x (domain: \f$ [-1;1]\f$)
        GECODE_FLOAT_EXPORT FloatNum acos_up(FloatNum x);
        /// Return lower bound of arctangent of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum atan_down(FloatNum x);
        /// Return upper bound of arctangent of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum atan_up(FloatNum x);
        //@}

        /// \name Hyperbolic functions
        //@{
        /// Return lower bound of hyperbolic sine of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum sinh_down(FloatNum x);
        /// Return upper bound of hyperbolic sine of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum sinh_up(FloatNum x);
        /// Return lower bound of hyperbolic cosine of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum cosh_down(FloatNum x);
        /// Return upper bound of hyperbolic cosine of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum cosh_up(FloatNum x);
        /// Return lower bound of hyperbolic tangent of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum tanh_down(FloatNum x);
        /// Return upper bound of hyperbolic tangent of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum tanh_up(FloatNum x);
        //@}

        /// \name Inverse hyperbolic functions
        //@{
        /// Return lower bound of hyperbolic arcsine of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum asinh_down(FloatNum x);
        /// Return upper bound of hyperbolic arcsine of \a x (domain: \f$ [-\infty;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum asinh_up(FloatNum x);
        /// Return lower bound of hyperbolic arccosine of \a x (domain: \f$ [1;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum acosh_down(FloatNum x);
        /// Return upper bound of hyperbolic arccosine of \a x (domain: \f$ [1;+\infty]\f$)
        GECODE_FLOAT_EXPORT FloatNum acosh_up(FloatNum x);
        /// Return lower bound of hyperbolic arctangent of \a x (domain: \f$ [-1;1]\f$)
        GECODE_FLOAT_EXPORT FloatNum atanh_down(FloatNum x);
        /// Return upper bound of hyperbolic arctangent of \a x (domain: \f$ [-1;1]\f$)
        GECODE_FLOAT_EXPORT FloatNum atanh_up(FloatNum x);
        //@}
#endif
    };

    /**
     * \brief Scope of floating point rounding operations
     *
     * Saves the caller's rounding mode and initializes the rounding
     * operations on construction, and restores the saved mode on destruction,
     * also when an operation throws. Nested scopes restore the enclosing
     * scope's mode. A copy would restore the mode a second time, so a scope
     * cannot be copied.
     * \ingroup TaskModelFloatVars
     */
    class Rounding : public RoundingBase {
    private:
        /// The caller's rounding mode
        Mode saved;

    public:
        /// Save the caller's mode and initialize the rounding operations
        Rounding();
        /// Restore the caller's mode
        ~Rounding();
        /// A scope cannot be copied
        Rounding(const Rounding&) = delete;
        /// A scope cannot be assigned
        Rounding& operator=(const Rounding&) = delete;
    };

} // namespace Gecode::Float

#include <gecode/float/rounding.hpp>
#include <gecode/float/interval.hpp>

namespace Gecode::Float {

    /**
     * \brief Test whether \a x is a subset of \a y
     * \relates Gecode::FloatVal
     */
    bool subset(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Test whether \a x is a proper subset of \a y
     * \relates Gecode::FloatVal
     */
    bool proper_subset(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Test whether \a x and \a y overlap
     * \relates Gecode::FloatVal
     */
    bool overlap(const FloatVal& x, const FloatVal& y);

    /**
     * \brief Return intersection of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal intersect(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Return hull of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal hull(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Return hull of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal hull(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Return hull of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal hull(const FloatNum& x, const FloatVal& y);
    /**
     * \brief Return hull of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal hull(const FloatNum& x, const FloatNum& y);

} // namespace Gecode::Float

namespace Gecode {

    /**
     * \brief Float value type
     *
     * \ingroup TaskModelFloatVars
     */
    class FloatVal {
        friend FloatVal operator+(const FloatVal& x);
        friend FloatVal operator-(const FloatVal& x);
        friend FloatVal operator+(const FloatVal& x, const FloatVal& y);
        friend FloatVal operator+(const FloatVal& x, const FloatNum& y);
        friend FloatVal operator+(const FloatNum& x, const FloatVal& y);
        friend FloatVal operator-(const FloatVal& x, const FloatVal& y);
        friend FloatVal operator-(const FloatVal& x, const FloatNum& y);
        friend FloatVal operator-(const FloatNum& x, const FloatVal& y);
        friend FloatVal operator*(const FloatVal& x, const FloatVal& y);
        friend FloatVal operator*(const FloatVal& x, const FloatNum& y);
        friend FloatVal operator*(const FloatNum& x, const FloatVal& y);
        friend FloatVal operator/(const FloatVal& x, const FloatVal& y);
        friend FloatVal operator/(const FloatVal& x, const FloatNum& y);
        friend FloatVal operator/(const FloatNum& x, const FloatVal& y);

        friend bool operator<(const FloatVal& x, const FloatVal& y);
        friend bool operator<(const FloatVal& x, const FloatNum& y);
        friend bool operator<(const FloatNum& x, const FloatVal& y);
        friend bool operator<=(const FloatVal& x, const FloatVal& y);
        friend bool operator<=(const FloatVal& x, const FloatNum& y);
        friend bool operator<=(const FloatNum& x, const FloatVal& y);
        friend bool operator>(const FloatVal& x, const FloatVal& y);
        friend bool operator>(const FloatVal& x, const FloatNum& y);
        friend bool operator>(const FloatNum& x, const FloatVal& y);
        friend bool operator>=(const FloatVal& x, const FloatVal& y);
        friend bool operator>=(const FloatVal& x, const FloatNum& y);
        friend bool operator>=(const FloatNum& x, const FloatVal& y);
        friend bool operator==(const FloatVal& x, const FloatVal& y);
        friend bool operator==(const FloatVal& x, const FloatNum& y);
        friend bool operator==(const FloatNum& x, const FloatVal& y);
        friend bool operator!=(const FloatVal& x, const FloatVal& y);
        friend bool operator!=(const FloatVal& x, const FloatNum& y);
        friend bool operator!=(const FloatNum& x, const FloatVal& y);

        template <class Char, class Traits>
        friend std::basic_ostream<Char, Traits>& operator<<(std::basic_ostream<Char, Traits>& os, const FloatVal& x);

        friend FloatVal abs(const FloatVal& x);
        friend FloatVal sqrt(const FloatVal& x);
        friend FloatVal sqr(const FloatVal& x);
        friend FloatVal pow(const FloatVal& x, int n);
        friend FloatVal nroot(const FloatVal& x, int n);

        friend FloatVal max(const FloatVal& x, const FloatVal& y);
        friend FloatVal max(const FloatVal& x, const FloatNum& y);
        friend FloatVal max(const FloatNum& x, const FloatVal& y);
        friend FloatVal min(const FloatVal& x, const FloatVal& y);
        friend FloatVal min(const FloatVal& x, const FloatNum& y);
        friend FloatVal min(const FloatNum& x, const FloatVal& y);

#ifdef GECODE_HAS_MPFR
        friend FloatVal exp(const FloatVal& x);
        friend FloatVal log(const FloatVal& x);
        friend FloatVal fmod(const FloatVal& x, const FloatVal& y);
        friend FloatVal fmod(const FloatVal& x, const FloatNum& y);
        friend FloatVal fmod(const FloatNum& x, const FloatVal& y);
        friend FloatVal sin(const FloatVal& x);
        friend FloatVal cos(const FloatVal& x);
        friend FloatVal tan(const FloatVal& x);
        friend FloatVal asin(const FloatVal& x);
        friend FloatVal acos(const FloatVal& x);
        friend FloatVal atan(const FloatVal& x);
        friend FloatVal sinh(const FloatVal& x);
        friend FloatVal cosh(const FloatVal& x);
        friend FloatVal tanh(const FloatVal& x);
        friend FloatVal asinh(const FloatVal& x);
        friend FloatVal acosh(const FloatVal& x);
        friend FloatVal atanh(const FloatVal& x);
#endif

        friend bool Float::subset(const FloatVal& x, const FloatVal& y);
        friend bool Float::proper_subset(const FloatVal& x, const FloatVal& y);
        friend bool Float::overlap(const FloatVal& x, const FloatVal& y);
        friend FloatVal Float::intersect(const FloatVal& x, const FloatVal& y);
        friend FloatVal Float::hull(const FloatVal& x, const FloatVal& y);
        friend FloatVal Float::hull(const FloatVal& x, const FloatNum& y);
        friend FloatVal Float::hull(const FloatNum& x, const FloatVal& y);
        friend FloatVal Float::hull(const FloatNum& x, const FloatNum& y);

    protected:
        /// Implementation type for float value
        using FloatValImpType = Float::Interval;
        /// Implementation of float value
        FloatValImpType x;
        /// Initialize from implementation \a i
        explicit FloatVal(const FloatValImpType& i);

    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        FloatVal() = default;
        /// Initialize with float number \a n
        FloatVal(const FloatNum& n);
        /// Initialize with lower bound \a l and upper bound \a u
        FloatVal(const FloatNum& l, const FloatNum& u);
        /// Copy constructor
        FloatVal(const FloatVal& v) = default;

        /// Assignment operator
        FloatVal& operator=(const FloatNum& n);
        /// Assignment operator
        FloatVal& operator=(const FloatVal& v) = default;

        /// Assign lower bound \a l and upper bound \a u
        void assign(FloatNum const& l, FloatNum const& u);
        //@}

        /// \name Value access
        //@{
        /// Return lower bound
        FloatNum min() const;
        /// Return upper bound
        FloatNum max() const;
        /// Return size of float value (distance between maximum and minimum)
        FloatNum size() const;
        /// Return median of float value
        FloatNum med() const;
        //@}

        /// \name Value tests
        //@{
        /// Test whether float is tight
        bool tight() const;
        /// Test whether float is a singleton
        bool singleton() const;
        /// Test whether \a n is included
        bool in(FloatNum n) const;
        /// Test whether zero is included
        bool zero_in() const;
        //@}

        /// \name Float value construction
        //@{
        /// Return hull of \a x and \a y
        static FloatVal hull(FloatNum x, FloatNum y);
        /// Return \f$\pi/2\f$
        static FloatVal pi_half();
        /// Return lower bound of \f$\pi\f$
        static FloatVal pi();
        /// Return \f$2\pi\f$
        static FloatVal pi_twice();
        //@}

        /// \name Update operators
        //@{
        /// Increment by \a n
        FloatVal& operator+=(const FloatNum& n);
        /// Subtract by \a n
        FloatVal& operator-=(const FloatNum& n);
        /// Multiply by \a n
        FloatVal& operator*=(const FloatNum& n);
        /// Divide by \a n
        FloatVal& operator/=(const FloatNum& n);
        /// Increment by \a v
        FloatVal& operator+=(const FloatVal& v);
        /// Subtract by \a v
        FloatVal& operator-=(const FloatVal& v);
        /// Multiply by \a v
        FloatVal& operator*=(const FloatVal& v);
        /// Divide by \a v
        FloatVal& operator/=(const FloatVal& v);
        //@}
    };

    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator+(const FloatVal& x);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator-(const FloatVal& x);

    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator+(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator+(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator+(const FloatNum& x, const FloatVal& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator-(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator-(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator-(const FloatNum& x, const FloatVal& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator*(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator*(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator*(const FloatNum& x, const FloatVal& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator/(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator/(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Arithmetic operator
     * \relates Gecode::FloatVal
     */
    FloatVal operator/(const FloatNum& x, const FloatVal& y);

    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator<(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator<(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator<(const FloatNum& x, const FloatVal& y);

    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator<=(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator<=(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator<=(const FloatNum& x, const FloatVal& y);

    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator>(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator>(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator>(const FloatNum& x, const FloatVal& y);

    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator>=(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator>=(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator>=(const FloatNum& x, const FloatVal& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator==(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator==(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator==(const FloatNum& x, const FloatVal& y);

    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator!=(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator!=(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Comparison operator
     * \relates Gecode::FloatVal
     */
    bool operator!=(const FloatNum& x, const FloatVal& y);

    /**
     * \brief Print float value \a x
     * \relates Gecode::FloatVal
     */
    template <class Char, class Traits>
    std::basic_ostream<Char, Traits>& operator<<(std::basic_ostream<Char, Traits>& os, const FloatVal& x);

    /**
     * \brief Return absolute value of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal abs(const FloatVal& x);
    /**
     * \brief Return square root of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal sqrt(const FloatVal& x);
    /**
     * \brief Return square of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal sqr(const FloatVal& x);
    /**
     * \brief Return \a n -th power of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal pow(const FloatVal& x, int n);
    /**
     * \brief Return \a n -th root of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal nroot(const FloatVal& x, int n);

    /**
     * \brief Return maximum of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal max(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Return maximum of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal max(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Return maximum of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal max(const FloatNum& x, const FloatVal& y);
    /**
     * \brief Return minimum of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal min(const FloatVal& x, const FloatVal& y);
    /**
     * \brief Return minimum of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal min(const FloatVal& x, const FloatNum& y);
    /**
     * \brief Return minimum of \a x and \a y
     * \relates Gecode::FloatVal
     */
    FloatVal min(const FloatNum& x, const FloatVal& y);

#ifdef GECODE_HAS_MPFR
    /* transcendental functions: exp, log */
    /**
     * \brief Return exponential of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal exp(const FloatVal& x);
    /**
     * \brief Return logarithm of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal log(const FloatVal& x);

    /**
     * \brief Trigonometric function argument reduction
     * \relates Gecode::FloatVal
     */
    FloatVal fmod(const FloatVal& x, const FloatVal& y);
    /**
     * \brief  Trigonometric function argument reduction
     * \relates Gecode::FloatVal
     */
    FloatVal fmod(const FloatVal& x, const FloatNum& y);
    /**
     * \brief  Trigonometric function argument reduction
     * \relates Gecode::FloatVal
     */
    FloatVal fmod(const FloatNum& x, const FloatVal& y);

    /**
     * \brief Return sine of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal sin(const FloatVal& x);
    /**
     * \brief  Return cosine of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal cos(const FloatVal& x);
    /**
     * \brief  Return tangent of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal tan(const FloatVal& x);
    /**
     * \brief  Return arcsine of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal asin(const FloatVal& x);
    /**
     * \brief  Return arccosine of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal acos(const FloatVal& x);
    /**
     * \brief  Return arctangent of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal atan(const FloatVal& x);

    /**
     * \brief  Return hyperbolic of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal sinh(const FloatVal& x);
    /**
     * \brief  Return hyperbolic of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal cosh(const FloatVal& x);
    /**
     * \brief  Return hyperbolic of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal tanh(const FloatVal& x);
    /**
     * \brief  Return hyperbolic of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal asinh(const FloatVal& x);
    /**
     * \brief  Return hyperbolic of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal acosh(const FloatVal& x);
    /**
     * \brief  Return hyperbolic of \a x
     * \relates Gecode::FloatVal
     */
    FloatVal atanh(const FloatVal& x);

#endif

} // namespace Gecode

#include <gecode/float/val.hpp>

/**
 * \brief Numerical limits for floating point variables
 *
 * \ingroup TaskModelFloatVars
 */
namespace Gecode::Float::Limits {
    /// Largest allowed float value
    const FloatNum max = std::numeric_limits<FloatNum>::max();
    /// Smallest allowed float value
    const FloatNum min = -max;
    /// Return whether float \a n is a valid number
    bool valid(const FloatVal& n);
    /// Check whether float \a n is a valid number, otherwise throw out of limits exception with information \a l
    void check(const FloatVal& n, const char* l);
} // namespace Gecode::Float::Limits

#include <gecode/float/limits.hpp>

#include <gecode/float/var-imp.hpp>

namespace Gecode {

    namespace Float {
        class FloatView;
    }

    /**
     * \brief Float variables
     *
     * \ingroup TaskModelFloatVars
     */
    class FloatVar : public VarImpVar<Float::FloatVarImp> {
        friend class FloatVarArray;
        friend class FloatVarArgs;

    private:
        using VarImpVar<Float::FloatVarImp>::x;
        /**
         * \brief Initialize variable with range domain
         *
         * The variable is created with a domain ranging from \a min
         * to \a max. No exceptions are thrown.
         */
        void _init(Space& home, FloatNum min, FloatNum max);

    public:
        /// \name Constructors and initialization
        //@{
        /// Default constructor
        FloatVar() = default;
        /// Initialize from float variable \a y
        FloatVar(const FloatVar& y) = default;
        /// Initialize from float view \a y
        FloatVar(const Float::FloatView& y);
        /**
         * \brief Initialize variable with range domain
         *
         * The variable is created with a domain ranging from \a min
         * to \a max. The following exceptions might be thrown:
         *  - If \a min is greater than \a max, an exception of type
         *    Gecode::Float::VariableEmptyDomain is thrown.
         *  - If \a min or \a max exceed the limits for floats as defined
         *    in Gecode::Float::Limits, an exception of type
         *    Gecode::Float::OutOfLimits is thrown.
         */
        GECODE_FLOAT_EXPORT FloatVar(Space& home, FloatNum min, FloatNum max);
        //@}

        /// \name Value access
        //@{
        /// Return domain
        FloatVal domain() const;
        /// Return minimum of domain
        FloatNum min() const;
        /// Return maximum of domain
        FloatNum max() const;
        /// Return median of domain
        FloatNum med() const;
        /// Return size of domain (distance between maximum and minimum)
        FloatNum size() const;
        /**
         * \brief Return assigned value
         *
         * Throws an exception of type Float::ValOfUnassignedVar if variable
         * is not yet assigned.
         *
         */
        FloatVal val() const;

        //@}

        /// \name Domain tests
        //@{
        /// Test whether \a n is contained in domain
        bool in(const FloatVal& n) const;
        //@}

        /// Assignment operator
        FloatVar& operator=(const FloatVar&) = default;
    };

    /**
     * \brief Print float variable \a x
     * \relates Gecode::FloatVar
     */
    template <class Char, class Traits>
    std::basic_ostream<Char, Traits>& operator<<(std::basic_ostream<Char, Traits>& os, const FloatVar& x);
} // namespace Gecode

#include <gecode/float/view.hpp>
#include <gecode/float/array-traits.hpp>

namespace Gecode {

    /// Passing float arguments
    class FloatValArgs : public ArgArray<FloatVal> {
    public:
        /// \name Constructors and initialization
        //@{
        /// Allocate empty array
        FloatValArgs();
        /// Allocate array with \a n elements
        explicit FloatValArgs(int n);
        /// Allocate array and copy elements from \a x
        FloatValArgs(const SharedArray<FloatVal>& x);
        /// Allocate array and copy elements from \a x
        FloatValArgs(const std::vector<FloatVal>& x);
        /// Allocate array and copy elements from \a x
        FloatValArgs(std::initializer_list<FloatVal> x);
        /// Allocate array and copy elements from \a first to \a last
        template <Kernel::ArgIterator InputIterator>
        FloatValArgs(InputIterator first, InputIterator last);
        /// Allocate array with \a n elements and initialize with elements from array \a e
        FloatValArgs(int n, const FloatVal* e);
        /// Initialize from primitive argument array \a a (copy elements)
        FloatValArgs(const ArgArray<FloatVal>& a);

        /// Allocate array with \a n elements such that for all \f$0\leq i<n: x_i=\text{start}+i\cdot\text{inc}\f$
        GECODE_FLOAT_EXPORT
        static FloatValArgs create(int n, FloatVal start, int inc = 1);
        //@}
    };

    /// \brief Passing float variables
    class FloatVarArgs : public VarArgArray<FloatVar> {
    public:
        /// \name Constructors and initialization
        //@{
        /// Allocate empty array
        FloatVarArgs() = default;
        /// Allocate array with \a n elements
        explicit FloatVarArgs(int n);
        /// Initialize from variable argument array \a a (copy elements)
        FloatVarArgs(const FloatVarArgs& a) = default;
        /// Initialize from variable array \a a (copy elements)
        FloatVarArgs(const VarArray<FloatVar>& a);
        /// Initialize from vector \a a
        FloatVarArgs(const std::vector<FloatVar>& a);
        /// Initialize from list \a a
        FloatVarArgs(std::initializer_list<FloatVar> a);
        /// Initialize from InputIterator \a first and \a last
        template <Kernel::ArgIterator InputIterator>
        FloatVarArgs(InputIterator first, InputIterator last);
        /**
         * \brief Initialize array with \a n new variables
         *
         * The variables are created with a domain ranging from \a min
         * to \a max. The following exceptions might be thrown:
         *  - If \a min is greater than \a max, an exception of type
         *    Gecode::Float::VariableEmptyDomain is thrown.
         *  - If \a min or \a max exceed the limits for floats as defined
         *    in Gecode::Float::Limits, an exception of type
         *    Gecode::Float::OutOfLimits is thrown.
         */
        GECODE_FLOAT_EXPORT
        FloatVarArgs(Space& home, int n, FloatNum min, FloatNum max);
        /// Assignment operator
        FloatVarArgs& operator=(const FloatVarArgs&) = default;
        //@}
    };
    //@}

    /**
     * \defgroup TaskModelFloatVarArrays Variable arrays
     *
     * Variable arrays can store variables. They are typically used
     * for storing the variables being part of a solution (script). However,
     * they can also be used for temporary purposes (even though
     * memory is not reclaimed until the space it is created for
     * is deleted).
     * \ingroup TaskModelFloat
     */

    /**
     * \brief Float variable array
     * \ingroup TaskModelFloatVarArrays
     */
    class FloatVarArray : public VarArray<FloatVar> {
    public:
        /// \name Creation and initialization
        //@{
        /// Default constructor (array of size 0)
        FloatVarArray() = default;
        /// Allocate array for \a n float variables (variables are uninitialized)
        FloatVarArray(Space& home, int n);
        /// Initialize from float variable array \a a (share elements)
        FloatVarArray(const FloatVarArray& a) = default;
        /// Initialize from float variable argument array \a a (copy elements)
        FloatVarArray(Space& home, const FloatVarArgs& a);
        /**
         * \brief Initialize array with \a n new variables
         *
         * The variables are created with a domain ranging from \a min
         * to \a max. The following exceptions might be thrown:
         *  - If \a min is greater than \a max, an exception of type
         *    Gecode::Float::VariableEmptyDomain is thrown.
         *  - If \a min or \a max exceed the limits for floats as defined
         *    in Gecode::Float::Limits, an exception of type
         *    Gecode::Float::OutOfLimits is thrown.
         */
        GECODE_FLOAT_EXPORT
        FloatVarArray(Space& home, int n, FloatNum min, FloatNum max);
        /// Assignment operator
        FloatVarArray& operator=(const FloatVarArray&) = default;
        //@}
    };

} // namespace Gecode

#include <gecode/float/array.hpp>

namespace Gecode {

    /**
     * \brief Relation types for floats
     * \ingroup TaskModelFloat
     */
    enum class FloatRelType {
        FRT_EQ, ///< Equality (\f$=\f$)
        FRT_NQ, ///< Disequality (\f$\neq\f$)
        FRT_LQ, ///< Less or equal (\f$\leq\f$)
        FRT_LT, ///< Strictly less (\f$<\f$)
        FRT_GQ, ///< Greater or equal (\f$\geq\f$)
        FRT_GR  ///< Greater (\f$>\f$)
    };
    using enum FloatRelType;

    /**
     * \defgroup TaskModelFloatDomain Domain constraints
     * \ingroup TaskModelFloat
     *
     */

    //@{
    /// Propagates \f$x=n\f$
    GECODE_FLOAT_EXPORT void dom(Home home, FloatVar x, const FloatVal& n);
    /// Propagates \f$ x_i=n\f$ for all \f$0\leq i<|x|\f$
    GECODE_FLOAT_EXPORT void dom(Home home, const FloatVarArgs& x, const FloatVal& n);
    /// Propagates \f$ l\leq x\leq u\f$
    GECODE_FLOAT_EXPORT void dom(Home home, FloatVar x, FloatNum l, FloatNum m);
    /// Propagates \f$ l\leq x_i\leq u\f$ for all \f$0\leq i<|x|\f$
    GECODE_FLOAT_EXPORT void dom(Home home, const FloatVarArgs& x, FloatNum l, FloatNum u);
    /// Post domain consistent propagator for \f$ (x=n) \equiv r\f$
    GECODE_FLOAT_EXPORT void dom(Home home, FloatVar x, const FloatVal& n, Reify r);
    /// Post domain consistent propagator for \f$ (l\leq x \leq u) \equiv r\f$
    GECODE_FLOAT_EXPORT void dom(Home home, FloatVar x, FloatNum l, FloatNum u, Reify r);
    /// Constrain domain of \a x according to domain of \a d
    GECODE_FLOAT_EXPORT void dom(Home home, FloatVar x, FloatVar d);
    /// Constrain domain of \f$ x_i \f$ according to domain of \f$ d_i \f$ for all \f$0\leq i<|x|\f$
    GECODE_FLOAT_EXPORT void dom(Home home, const FloatVarArgs& x, const FloatVarArgs& d);
    //@}

    /**
     * \defgroup TaskModelFloatRelFloat Simple relation constraints over float variables
     * \ingroup TaskModelFloat
     */
    /** \brief Post propagator for \f$ x_0 \sim_{frt} x_1\f$
     *
     * \ingroup TaskModelFloatRelFloat
     */
    GECODE_FLOAT_EXPORT void rel(Home home, FloatVar x0, FloatRelType frt, FloatVar x1);
    /** \brief Propagates \f$ x \sim_{frt} c\f$
     * \ingroup TaskModelFloatRelFloat
     */
    GECODE_FLOAT_EXPORT void rel(Home home, FloatVar x, FloatRelType frt, const FloatVal& c);
    /** \brief Post propagator for \f$(x \sim_{frt} c)\equiv r\f$
     * \ingroup TaskModelFloatRelFloat
     */
    GECODE_FLOAT_EXPORT void rel(Home home, FloatVar x, FloatRelType frt, const FloatVal& c, Reify r);
    /** \brief Post propagator for \f$(x_0 \sim_{frt} x_1)\equiv r\f$
     * \ingroup TaskModelFloatRelFloat
     */
    GECODE_FLOAT_EXPORT void rel(Home home, FloatVar x0, FloatRelType frt, FloatVar x1, Reify r);
    /** \brief Propagates \f$ x_i \sim_{frt} c \f$ for all \f$0\leq i<|x|\f$
     * \ingroup TaskModelFloatRelFloat
     */
    GECODE_FLOAT_EXPORT void rel(Home home, const FloatVarArgs& x, FloatRelType frt, const FloatVal& c);
    /** \brief Propagates \f$ x_i \sim_{frt} y \f$ for all \f$0\leq i<|x|\f$
     * \ingroup TaskModelFloatRelFloat
     */
    GECODE_FLOAT_EXPORT void rel(Home home, const FloatVarArgs& x, FloatRelType frt, FloatVar y);
    /** \brief Post propagator for if-then-else constraint
     *
     * Posts propagator for \f$ z = b ? x : y \f$
     *
     * \ingroup TaskModelFloatRelFloat
     */
    GECODE_FLOAT_EXPORT void ite(Home home, BoolVar b, FloatVar x, FloatVar y, FloatVar z);

} // namespace Gecode

namespace Gecode {

    /**
     * \defgroup TaskModelFloatArith Arithmetic constraints
     * \ingroup TaskModelFloat
     */

    //@{
    /** \brief Post propagator for \f$ \min\{x_0,x_1\}=x_2\f$
     */
    GECODE_FLOAT_EXPORT void min(Home home, FloatVar x0, FloatVar x1, FloatVar x2);
    /** \brief Post propagator for \f$ \min x=y\f$
     * If \a x is empty, an exception of type Float::TooFewArguments is thrown.
     */
    GECODE_FLOAT_EXPORT void min(Home home, const FloatVarArgs& x, FloatVar y);
    /** \brief Post propagator for \f$ \max\{x_0,x_1\}=x_2\f$
     */
    GECODE_FLOAT_EXPORT void max(Home home, FloatVar x0, FloatVar x1, FloatVar x2);
    /** \brief Post propagator for \f$ \max x=y\f$
     * If \a x is empty, an exception of type Float::TooFewArguments is thrown.
     */
    GECODE_FLOAT_EXPORT void max(Home home, const FloatVarArgs& x, FloatVar y);

    /** \brief Post propagator for \f$ |x_0|=x_1\f$
     */
    GECODE_FLOAT_EXPORT void abs(Home home, FloatVar x0, FloatVar x1);

    /** \brief Post propagator for \f$x_0\cdot x_1=x_2\f$
     */
    GECODE_FLOAT_EXPORT void mult(Home home, FloatVar x0, FloatVar x1, FloatVar x2);

    /** \brief Post propagator for \f$x_0\cdot x_0=x_1\f$
     */
    GECODE_FLOAT_EXPORT void sqr(Home home, FloatVar x0, FloatVar x1);

    /** \brief Post propagator for \f$\sqrt{x_0}=x_1\f$
     */
    GECODE_FLOAT_EXPORT void sqrt(Home home, FloatVar x0, FloatVar x1);

    /** \brief Post propagator for \f${x_0}^{n}=x_1\f$ for \f$n\geq 0\f$
     */
    GECODE_FLOAT_EXPORT void pow(Home home, FloatVar x0, int n, FloatVar x1);

    /** \brief Post propagator for \f${x_0}^{1/n}=x_1\f$ for \f$n\geq 0\f$
     */
    GECODE_FLOAT_EXPORT void nroot(Home home, FloatVar x0, int n, FloatVar x1);

    /** \brief Post propagator for \f$x_0\ \mathrm{div}\ x_1=x_2\f$
     */
    GECODE_FLOAT_EXPORT void div(Home home, FloatVar x0, FloatVar x1, FloatVar x2);
#ifdef GECODE_HAS_MPFR
    /** \brief Post propagator for \f$ \mathrm{exp}(x_0)=x_1\f$
     */
    GECODE_FLOAT_EXPORT void exp(Home home, FloatVar x0, FloatVar x1);
    /** \brief Post propagator for \f$ \mathrm{log}_e(x_0)=x_1\f$
     */
    GECODE_FLOAT_EXPORT void log(Home home, FloatVar x0, FloatVar x1);
    /** \brief Post propagator for \f$ \mathit{base}^{x_0}=x_1\f$
     */
    GECODE_FLOAT_EXPORT void pow(Home home, FloatNum base, FloatVar x0, FloatVar x1);
    /** \brief Post propagator for \f$ \mathrm{log}_{\mathit{base}}(x_0)=x_1\f$
     */
    GECODE_FLOAT_EXPORT void log(Home home, FloatNum base, FloatVar x0, FloatVar x1);
    /** \brief Post propagator for \f$ \mathrm{asin}(x_0)=x_1\f$
     */
    GECODE_FLOAT_EXPORT void asin(Home home, FloatVar x0, FloatVar x1);
    /** \brief Post propagator for \f$ \mathrm{sin}(x_0)=x_1\f$
     */
    GECODE_FLOAT_EXPORT void sin(Home home, FloatVar x0, FloatVar x1);
    /** \brief Post propagator for \f$ \mathrm{acos}(x_0)=x_1\f$
     */
    GECODE_FLOAT_EXPORT void acos(Home home, FloatVar x0, FloatVar x1);
    /** \brief Post propagator for \f$ \mathrm{cos}(x_0)=x_1\f$
     */
    GECODE_FLOAT_EXPORT void cos(Home home, FloatVar x0, FloatVar x1);
    /** \brief Post propagator for \f$ \mathrm{atan}(x_0)=x_1\f$
     */
    GECODE_FLOAT_EXPORT void atan(Home home, FloatVar x0, FloatVar x1);
    /** \brief Post propagator for \f$ \mathrm{tan}(x_0)=x_1\f$
     */
    GECODE_FLOAT_EXPORT void tan(Home home, FloatVar x0, FloatVar x1);
    //@}
#endif

    /**
     * \defgroup TaskModelFloatLI Linear constraints over float variables
     * \ingroup TaskModelFloat
     */
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}x_i\sim_{frt} c\f$
     *
     * \li Throws an exception of type Float::OutOfLimits, if the variables,
     *     coefficients, or \a c exceed the limits as defined in Float::Limits.
     * \li Throws an exception of type Float::ValueMixedSign, if a
     *     coefficient has mixed signs (that is, the lower bound is strictly
     *     negative and the upper bound is strictly positive).
     *
     * \ingroup TaskModelFloatLI
     */
    GECODE_FLOAT_EXPORT void linear(Home home, const FloatVarArgs& x, FloatRelType frt, const FloatVal& c);
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}x_i\sim_{frt} y\f$
     * \ingroup TaskModelFloatLI
     *
     * \li Throws an exception of type Float::OutOfLimits, if the variables,
     *     coefficients, or \a c exceed the limits as defined in Float::Limits.
     * \li Throws an exception of type Float::ValueMixedSign, if a
     *     coefficient has mixed signs (that is, the lower bound is strictly
     *     negative and the upper bound is strictly positive).
     *
     */
    GECODE_FLOAT_EXPORT void linear(Home home, const FloatVarArgs& x, FloatRelType frt, FloatVar y);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}x_i\sim_{frt} c\right)\equiv r\f$
     *
     * \li Throws an exception of type Float::OutOfLimits, if the variables,
     *     coefficients, or \a c exceed the limits as defined in Float::Limits.
     * \li Throws an exception of type Float::ValueMixedSign, if a
     *     coefficient has mixed signs (that is, the lower bound is strictly
     *     negative and the upper bound is strictly positive).
     *
     * \ingroup TaskModelFloatLI
     */
    GECODE_FLOAT_EXPORT void linear(Home home, const FloatVarArgs& x, FloatRelType frt, const FloatVal& c, Reify r);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}x_i\sim_{frt} y\right)\equiv r\f$
     *
     * \li Throws an exception of type Float::OutOfLimits, if the variables,
     *     coefficients, or \a c exceed the limits as defined in Float::Limits.
     * \li Throws an exception of type Float::ValueMixedSign, if a
     *     coefficient has mixed signs (that is, the lower bound is strictly
     *     negative and the upper bound is strictly positive).
     *
     * \ingroup TaskModelFloatLI
     */
    GECODE_FLOAT_EXPORT void linear(Home home, const FloatVarArgs& x, FloatRelType frt, FloatVar y, Reify r);
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{frt} c\f$
     *
     * \li Throws an exception of type Float::ArgumentSizeMismatch, if
     *     \a a and \a x are of different size.
     * \li Throws an exception of type Float::OutOfLimits, if the variables,
     *     coefficients, or \a c exceed the limits as defined in Float::Limits.
     * \li Throws an exception of type Float::ValueMixedSign, if a
     *     coefficient has mixed signs (that is, the lower bound is strictly
     *     negative and the upper bound is strictly positive).
     *
     * \ingroup TaskModelFloatLI
     */
    GECODE_FLOAT_EXPORT void linear(Home home, const FloatValArgs& a, const FloatVarArgs& x, FloatRelType frt,
                                    const FloatVal& c);
    /** \brief Post propagator for \f$\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{frt} y\f$
     *
     *
     * \li Throws an exception of type Float::ArgumentSizeMismatch, if
     *     \a a and \a x are of different size.
     * \li Throws an exception of type Float::OutOfLimits, if the variables,
     *     coefficients, or \a c exceed the limits as defined in Float::Limits.
     * \li Throws an exception of type Float::ValueMixedSign, if a
     *     coefficient has mixed signs (that is, the lower bound is strictly
     *     negative and the upper bound is strictly positive).
     *
     * \ingroup TaskModelFloatLI
     */
    GECODE_FLOAT_EXPORT void linear(Home home, const FloatValArgs& a, const FloatVarArgs& x, FloatRelType frt,
                                    FloatVar y);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{frt} c\right)\equiv r\f$
     *
     *
     * \li Throws an exception of type Float::ArgumentSizeMismatch, if
     *     \a a and \a x are of different size.
     * \li Throws an exception of type Float::OutOfLimits, if the variables,
     *     coefficients, or \a c exceed the limits as defined in Float::Limits.
     * \li Throws an exception of type Float::ValueMixedSign, if a
     *     coefficient has mixed signs (that is, the lower bound is strictly
     *     negative and the upper bound is strictly positive).
     *
     * \ingroup TaskModelFloatLI
     */
    GECODE_FLOAT_EXPORT void linear(Home home, const FloatValArgs& a, const FloatVarArgs& x, FloatRelType frt,
                                    const FloatVal& c, Reify r);
    /** \brief Post propagator for \f$\left(\sum_{i=0}^{|x|-1}a_i\cdot x_i\sim_{frt} y\right)\equiv r\f$
     *
     *
     * \li Throws an exception of type Float::ArgumentSizeMismatch, if
     *     \a a and \a x are of different size.
     * \li Throws an exception of type Float::OutOfLimits, if the variables,
     *     coefficients, or \a c exceed the limits as defined in Float::Limits.
     * \li Throws an exception of type Float::ValueMixedSign, if a
     *     coefficient has mixed signs (that is, the lower bound is strictly
     *     negative and the upper bound is strictly positive).
     *
     * \ingroup TaskModelFloatLI
     */
    GECODE_FLOAT_EXPORT void linear(Home home, const FloatValArgs& a, const FloatVarArgs& x, FloatRelType frt,
                                    FloatVar y, Reify r);

    /**
     * \defgroup TaskModelFloatChannel Channel constraints
     * \ingroup TaskModelFloat
     */
    //@{
    /// Post propagator for channeling a float and an integer variable \f$ x_0 = x_1\f$
    GECODE_FLOAT_EXPORT void channel(Home home, FloatVar x0, IntVar x1);
    /// Post propagator for channeling a float and an integer variable \f$ x_0 = x_1\f$
    void channel(Home home, IntVar x0, FloatVar x1);
    /// Post propagator for channeling a float and a Boolean variable \f$ x_0 = x_1\f$
    GECODE_FLOAT_EXPORT void channel(Home home, FloatVar x0, BoolVar x1);
    /// Post propagator for channeling a float and a Boolean variable \f$ x_0 = x_1\f$
    void channel(Home home, BoolVar x0, FloatVar x1);
    //@}

} // namespace Gecode

#include <gecode/float/channel.hpp>

namespace Gecode {

    /**
     * \defgroup TaskModelFloatExec Synchronized execution
     * \ingroup TaskModelFloat
     *
     * Synchronized execution executes a function or a static member function
     * when a certain event happens.
     */
    //@{
    /// Execute \a c when \a x becomes assigned
    GECODE_FLOAT_EXPORT void wait(Home home, FloatVar x, std::function<void(Space& home)> c);
    /// Execute \a c when all variables in \a x become assigned
    GECODE_FLOAT_EXPORT void wait(Home home, const FloatVarArgs& x, std::function<void(Space& home)> c);
    //@}

} // namespace Gecode

namespace Gecode {

    /**
     * \defgroup TaskModelFloatBranch Branching on float variables
     * \ingroup TaskModelFloat
     */

    /**
     * \brief Branch filter function type for float variables
     *
     * The variable \a x is considered for selection and \a i refers to the
     * variable's position in the original array passed to the brancher.
     *
     * \ingroup TaskModelFloatBranch
     */
    using FloatBranchFilter = std::function<bool(const Space& home, FloatVar x, int i)>;

    /**
     * \brief Branch merit function type for float variables
     *
     * The function must return a merit value for the variable
     * \a x.
     * The value \a i refers to the variable's position in the original array
     * passed to the brancher.
     *
     * \ingroup TaskModelFloatBranch
     */
    using FloatBranchMerit = std::function<double(const Space& home, FloatVar x, int i)>;

    /**
     * \brief Value description class for branching
     *
     * \ingroup TaskModelFloatBranch
     */
    class FloatNumBranch {
    public:
        /// The middle value for branching
        FloatNum n;
        /// Whether to try the lower or upper half first
        bool l;
    };

    /**
     * \brief Branch value function type for float variables
     *
     * Returns a value for the variable \a x that is to be used in the
     * corresponding branch commit function. The integer \a i refers
     * to the variable's position in the original array passed to the
     * brancher.
     *
     * \ingroup TaskModelFloatBranch
     */
    using FloatBranchVal = std::function<FloatNumBranch(const Space& home, FloatVar x, int i)>;

    /**
     * \brief Branch commit function type for float variables
     *
     * The function must post a constraint on the variable \a x which
     * corresponds to the alternative \a a.  The integer \a i refers
     * to the variable's position in the original array passed to the
     * brancher. The value \a nl is the value description
     * computed by the corresponding branch value function.
     *
     * \ingroup TaskModelFloatBranch
     */
    using FloatBranchCommit = std::function<void(Space& home, unsigned int a, FloatVar x, int i, FloatNumBranch nl)>;

} // namespace Gecode

#include <gecode/float/branch/traits.hpp>

namespace Gecode {

    /**
     * \brief Recording AFC information for float variables
     *
     * \ingroup TaskModelFloatBranch
     */
    class FloatAFC : public AFC {
    public:
        /**
         * \brief Construct as not yet initialized
         *
         * The only member functions that can be used on a constructed but not
         * yet initialized AFC storage is init or the assignment operator.
         *
         */
        FloatAFC() = default;
        /**
         * \brief Initialize for float variables \a x and decay factor \a d
         *
         * If several AFC objects are created for a space or its clones,
         * the AFC values are shared between spaces. If the values should
         * not be shared, \a share should be false.
         */
        FloatAFC(Home home, const FloatVarArgs& x, double d = 1.0, bool share = true);
        /**
         * \brief Initialize for float variables \a x with decay factor \a d
         *
         * This member function can only be used once and only if the
         * AFC storage has been constructed with the default constructor.
         *
         * If several AFC objects are created for a space or its clones,
         * the AFC values are shared between spaces. If the values should
         * not be shared, \a share should be false.
         */
        void init(Home home, const FloatVarArgs& x, double d = 1.0, bool share = true);
    };

} // namespace Gecode

#include <gecode/float/branch/afc.hpp>

namespace Gecode {

    /**
     * \brief Recording actions for float variables
     *
     * \ingroup TaskModelFloatBranch
     */
    class FloatAction : public Action {
    public:
        /**
         * \brief Construct as not yet initialized
         *
         * The only member functions that can be used on a constructed but not
         * yet initialized action storage is init or the assignment operator.
         *
         */
        FloatAction() = default;
        /// Copy constructor
        FloatAction(const FloatAction& a) = default;
        /// Assignment operator
        FloatAction& operator=(const FloatAction& a);
        /**
         * \brief Initialize for float variables \a x with decay factor \a d
         *
         * Counts propagation if \a p is true and failure if \a f is true.
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         *
         */
        GECODE_FLOAT_EXPORT
        FloatAction(Home home, const FloatVarArgs& x, double d = 1.0, bool p = true, bool f = true,
                    const FloatBranchMerit& bm = nullptr);
        /**
         * \brief Initialize for float variables \a x with decay factor \a d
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
        GECODE_FLOAT_EXPORT void init(Home home, const FloatVarArgs& x, double d = 1.0, bool p = true, bool f = true,
                                      const FloatBranchMerit& bm = nullptr);
    };

} // namespace Gecode

#include <gecode/float/branch/action.hpp>

namespace Gecode {

    /**
     * \brief Recording CHB for float variables
     *
     * \ingroup TaskModelFloatBranch
     */
    class FloatCHB : public CHB {
    public:
        /**
         * \brief Construct as not yet initialized
         *
         * The only member functions that can be used on a constructed but not
         * yet initialized CHB storage is init or the assignment operator.
         *
         */
        FloatCHB() = default;
        /// Copy constructor
        FloatCHB(const FloatCHB& chb) = default;
        /// Assignment operator
        FloatCHB& operator=(const FloatCHB& chb);
        /**
         * \brief Initialize for float variables \a x
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         *
         */
        GECODE_FLOAT_EXPORT
        FloatCHB(Home home, const FloatVarArgs& x, const FloatBranchMerit& bm = nullptr);
        /**
         * \brief Initialize for float variables \a x
         *
         * If the branch merit function \a bm is different from nullptr, the
         * action for each variable is initialized with the merit returned
         * by \a bm.
         *
         * This member function can only be used once and only if the
         * action storage has been constructed with the default constructor.
         *
         */
        GECODE_FLOAT_EXPORT void init(Home home, const FloatVarArgs& x, const FloatBranchMerit& bm = nullptr);
    };

} // namespace Gecode

#include <gecode/float/branch/chb.hpp>

namespace Gecode {

    /// Function type for explaining branching alternatives for float variables
    using FloatVarValPrint = std::function<void(const Space& home, const Brancher& b, unsigned int a, FloatVar x, int i,
                                                const FloatNumBranch& n, std::ostream& o)>;

} // namespace Gecode

namespace Gecode {

    /**
     * \brief Which variable to select for branching
     *
     * \ingroup TaskModelFloatBranch
     */
    class FloatVarBranch : public VarBranch<FloatVar> {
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
            SEL_CHB_SIZE_MAX     ///< With largest CHB Q-score divided by domain size
        };
        using enum Select;

    protected:
        /// Which variable to select
        Select s;

    public:
        /// Initialize with strategy SEL_NONE
        FloatVarBranch();
        /// Initialize with random number generator \a r
        FloatVarBranch(const Rnd& r);
        /// Initialize with selection strategy \a s and tie-break limit function \a t
        FloatVarBranch(Select s, BranchTbl t);
        /// Initialize with selection strategy \a s, decay factor \a d, and tie-break limit function \a t
        FloatVarBranch(Select s, double, BranchTbl t);
        /// Initialize with selection strategy \a s, AFC \a a, and tie-break limit function \a t
        FloatVarBranch(Select s, const FloatAFC& a, BranchTbl t);
        /// Initialize with selection strategy \a s, action \a a, and tie-break limit function \a t
        FloatVarBranch(Select s, const FloatAction& a, BranchTbl t);
        /// Initialize with selection strategy \a s, CHB \a c, and tie-break limit function \a t
        FloatVarBranch(Select s, const FloatCHB& c, BranchTbl t);
        /// Initialize with selection strategy \a s, branch merit function \a mf, and tie-break limit function \a t
        FloatVarBranch(Select s, FloatBranchMerit mf, BranchTbl t);
        /// Return selection strategy
        Select select() const;
        /// Expand AFC, action, and CHB
        void expand(Home home, const FloatVarArgs& x);
    };

    /**
     * \defgroup TaskModelFloatBranchVar Variable selection for float variables
     * \ingroup TaskModelFloatBranch
     */
    //@{
    /// Select first unassigned variable
    FloatVarBranch FLOAT_VAR_NONE();
    /// Select random variable (uniform distribution, for tie breaking)
    FloatVarBranch FLOAT_VAR_RND(const Rnd& r);
    /// Select variable with least merit according to branch merit function \a bm
    FloatVarBranch FLOAT_VAR_MERIT_MIN(FloatBranchMerit bm, BranchTbl tbl = nullptr);
    /// Select variable with highest merit according to branch merit function \a bm
    FloatVarBranch FLOAT_VAR_MERIT_MAX(FloatBranchMerit bm, BranchTbl tbl = nullptr);
    /// Select variable with smallest degree
    FloatVarBranch FLOAT_VAR_DEGREE_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest degree
    FloatVarBranch FLOAT_VAR_DEGREE_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest accumulated failure count with decay factor \a d
    FloatVarBranch FLOAT_VAR_AFC_MIN(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with smallest accumulated failure count
    FloatVarBranch FLOAT_VAR_AFC_MIN(const FloatAFC& a, BranchTbl tbl = nullptr);
    /// Select variable with largest accumulated failure count with decay factor \a d
    FloatVarBranch FLOAT_VAR_AFC_MAX(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with largest accumulated failure count
    FloatVarBranch FLOAT_VAR_AFC_MAX(const FloatAFC& a, BranchTbl tbl = nullptr);
    /// Select variable with lowest action with decay factor \a d
    FloatVarBranch FLOAT_VAR_ACTION_MIN(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with lowest action
    FloatVarBranch FLOAT_VAR_ACTION_MIN(const FloatAction& a, BranchTbl tbl = nullptr);
    /// Select variable with highest action with decay factor \a d
    FloatVarBranch FLOAT_VAR_ACTION_MAX(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with highest action
    FloatVarBranch FLOAT_VAR_ACTION_MAX(const FloatAction& a, BranchTbl tbl = nullptr);
    /// Select variable with lowest CHB Q-score
    FloatVarBranch FLOAT_VAR_CHB_MIN(BranchTbl tbl = nullptr);
    /// Select variable with lowest CHB Q-score
    FloatVarBranch FLOAT_VAR_CHB_MIN(const FloatCHB& c, BranchTbl tbl = nullptr);
    /// Select variable with highest CHB Q-score
    FloatVarBranch FLOAT_VAR_CHB_MAX(BranchTbl tbl = nullptr);
    /// Select variable with highest CHB Q-score
    FloatVarBranch FLOAT_VAR_CHB_MAX(const FloatCHB& c, BranchTbl tbl = nullptr);
    /// Select variable with smallest min
    FloatVarBranch FLOAT_VAR_MIN_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest min
    FloatVarBranch FLOAT_VAR_MIN_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest max
    FloatVarBranch FLOAT_VAR_MAX_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest max
    FloatVarBranch FLOAT_VAR_MAX_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest domain size
    FloatVarBranch FLOAT_VAR_SIZE_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest domain size
    FloatVarBranch FLOAT_VAR_SIZE_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smallest degree divided by domain size
    FloatVarBranch FLOAT_VAR_DEGREE_SIZE_MIN(BranchTbl tbl = nullptr);
    /// Select variable with largest degree divided by domain size
    FloatVarBranch FLOAT_VAR_DEGREE_SIZE_MAX(BranchTbl tbl = nullptr);
    /// Select variable with smalllest accumulated failure count  divided by domain size with decay factor \a d
    FloatVarBranch FLOAT_VAR_AFC_SIZE_MIN(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with smallest accumulated failure count divided by domain size
    FloatVarBranch FLOAT_VAR_AFC_SIZE_MIN(const FloatAFC& a, BranchTbl tbl = nullptr);
    /// Select variable with largest accumulated failure count  divided by domain size with decay factor \a d
    FloatVarBranch FLOAT_VAR_AFC_SIZE_MAX(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with largest accumulated failure count divided by domain size
    FloatVarBranch FLOAT_VAR_AFC_SIZE_MAX(const FloatAFC& a, BranchTbl tbl = nullptr);
    /// Select variable with smallest action divided by domain size with decay factor \a d
    FloatVarBranch FLOAT_VAR_ACTION_SIZE_MIN(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with smallest action divided by domain size
    FloatVarBranch FLOAT_VAR_ACTION_SIZE_MIN(const FloatAction& a, BranchTbl tbl = nullptr);
    /// Select variable with largest action divided by domain size with decay factor \a d
    FloatVarBranch FLOAT_VAR_ACTION_SIZE_MAX(double d = 1.0, BranchTbl tbl = nullptr);
    /// Select variable with largest action divided by domain size
    FloatVarBranch FLOAT_VAR_ACTION_SIZE_MAX(const FloatAction& a, BranchTbl tbl = nullptr);
    /// Select variable with smallest CHB Q-score divided by domain size
    FloatVarBranch FLOAT_VAR_CHB_SIZE_MIN(BranchTbl tbl = nullptr);
    /// Select variable with smallest CHB Q-score divided by domain size
    FloatVarBranch FLOAT_VAR_CHB_SIZE_MIN(const FloatCHB& c, BranchTbl tbl = nullptr);
    /// Select variable with largest CHB Q-score divided by domain size
    FloatVarBranch FLOAT_VAR_CHB_SIZE_MAX(BranchTbl tbl = nullptr);
    /// Select variable with largest CHB Q-score divided by domain size
    FloatVarBranch FLOAT_VAR_CHB_SIZE_MAX(const FloatCHB& c, BranchTbl tbl = nullptr);
    /**
     * \brief Select the variable that failed most recently, otherwise as
     *        \a vars
     *
     * As INT_VAR_LAST_CONFLICT, with any float value selection.
     */
    FloatVarBranch FLOAT_VAR_LAST_CONFLICT(int k, const FloatVarBranch& vars);
    //@}

} // namespace Gecode

#include <gecode/float/branch/var.hpp>

namespace Gecode {

    /**
     * \brief Stored solution values for solution-guided value selection
     *
     * Holds one value per variable position for FLOAT_VAL_SOLUTION. Empty
     * until update() stores values, typically from a solution, and updated as
     * IntSolutionValues is.
     *
     * Copies share the stored values across clones and threads. Updates are
     * serialized and reads take no lock.
     *
     * \ingroup TaskModelFloatBranch
     */
    class FloatSolutionValues : public SharedHandle {
    protected:
        class Storage;
        /// Return object of correct type
        Storage& object() const;

    public:
        /// Construct as not yet initialized; only assignment may be used
        FloatSolutionValues();
        /// Create handle for \a n positions with no stored values
        GECODE_FLOAT_EXPORT explicit FloatSolutionValues(int n);
        /**
         * \brief Store the medians of \a x
         *
         * Throws Float::ArgumentSizeMismatch if sizes differ, leaving stored
         * values unchanged.
         */
        GECODE_FLOAT_EXPORT void update(const FloatVarArgs& x);
        /// Whether no values have been stored yet
        bool empty() const;
        /// Return number of positions
        int size() const;
        /// Return stored value at position \a i
        FloatNum operator[](int i) const;
    };

} // namespace Gecode

#include <gecode/float/branch/solution-values.hpp>

namespace Gecode {

    /**
     * \brief Which values to select for branching first
     *
     * \ingroup TaskModelFloatBranch
     */
    class FloatValBranch : public ValBranch<FloatVar> {
    public:
        /// Which value selection
        enum class Select {
            SEL_SPLIT_MIN, ///< Select values not greater than mean of smallest and largest value
            SEL_SPLIT_MAX, ///< Select values greater than mean of smallest and largest value
            SEL_SPLIT_RND, ///< Select values randomly which are not greater or not smaller than mean of largest and smallest value
            SEL_VAL_COMMIT,         ///< Select value according to user-defined functions
            SEL_SOLUTION_SPLIT_MIN, ///< Follow stored solution value, otherwise as SEL_SPLIT_MIN
            SEL_SOLUTION_SPLIT_MAX, ///< Follow stored solution value, otherwise as SEL_SPLIT_MAX
            SEL_SOLUTION_SPLIT_RND  ///< Follow stored solution value, otherwise as SEL_SPLIT_RND
        };
        using enum Select;

    protected:
        /// Which value to select
        Select s;
        /// Stored solution values for solution-guided selection
        FloatSolutionValues sv;

    public:
        /// Initialize with selection strategy \a s
        FloatValBranch(Select s = SEL_SPLIT_MIN);
        /// Initialize with random number generator \a r
        FloatValBranch(const Rnd& r);
        /// Initialize with value function \a f and commit function \a c
        FloatValBranch(FloatBranchVal v, FloatBranchCommit c);
        /// Initialize to follow \a v, otherwise as \a fallback
        FloatValBranch(const FloatSolutionValues& v, const FloatValBranch& fallback);
        /// Return selection strategy
        Select select() const;
        /// Return stored solution values
        const FloatSolutionValues& solution_values() const;
    };

    /**
     * \defgroup TaskModelFloatBranchVal Value selection for float variables
     * \ingroup TaskModelFloatBranch
     */
    //@{
    /// Select values not greater than mean of smallest and largest value
    FloatValBranch FLOAT_VAL_SPLIT_MIN();
    /// Select values greater than mean of smallest and largest value
    FloatValBranch FLOAT_VAL_SPLIT_MAX();
    /// Select values randomly which are not greater or not smaller than mean of largest and smallest value
    FloatValBranch FLOAT_VAL_SPLIT_RND(const Rnd& r);
    /**
     * Select value as defined by the value function \a v and commit function \a c
     * The default commit function posts the constraint that the float variable
     * \a x must be less or equal than the value \a n for the first
     * alternative and that \a x must be greater or equal than \a n otherwise.
     */
    FloatValBranch FLOAT_VAL(FloatBranchVal v, FloatBranchCommit c = nullptr);
    /**
     * \brief Follow the value stored in \a v, otherwise as \a fallback
     *
     * Splits at the median and tries first the half containing the value
     * stored at the variable's position \a i in \a v. Falls back to
     * \a fallback when \a v is empty, \a i is at least v.size(), or the
     * stored value is outside the domain.
     *
     * \a fallback must be FLOAT_VAL_SPLIT_MIN, FLOAT_VAL_SPLIT_MAX, or
     * FLOAT_VAL_SPLIT_RND; others throw UnsupportedFallback. An uninitialized
     * \a v throws UninitializedSolutionValues.
     */
    FloatValBranch FLOAT_VAL_SOLUTION(const FloatSolutionValues& v,
                                      const FloatValBranch& fallback = FLOAT_VAL_SPLIT_MIN());
    //@}

} // namespace Gecode

#include <gecode/float/branch/val.hpp>

namespace Gecode {

    /**
     * \brief Which values to select for assignment
     *
     * \ingroup TaskModelFloatBranch
     */
    class FloatAssign : public ValBranch<FloatVar> {
    public:
        /// Which value selection
        enum class Select {
            SEL_MIN,       ///< Select median value of the lower part
            SEL_MAX,       ///< Select median value of the upper part
            SEL_RND,       ///< Select median value of a randomly chosen part
            SEL_VAL_COMMIT ///< Select value according to user-defined functions
        };
        using enum Select;

    protected:
        /// Which value to select
        Select s;

    public:
        /// Initialize with selection strategy \a s
        FloatAssign(Select s = SEL_MIN);
        /// Initialize with random number generator \a r
        FloatAssign(const Rnd& r);
        /// Initialize with value function \a f and commit function \a c
        FloatAssign(FloatBranchVal v, FloatBranchCommit c);
        /// Return selection strategy
        Select select() const;
    };

    /**
     * \defgroup TaskModelFloatBranchAssign Value selection for assigning float variables
     * \ingroup TaskModelFloatBranch
     */
    //@{
    /// Select median value of the lower part
    FloatAssign FLOAT_ASSIGN_MIN();
    /// Select median value of the upper part
    FloatAssign FLOAT_ASSIGN_MAX();
    /// Select median value of a randomly chosen part
    FloatAssign FLOAT_ASSIGN_RND(const Rnd& r);
    /**
     * Select value as defined by the value function \a v and commit function \a c
     * The default commit function posts the constraint that the float variable
     * \a x must be less or equal than the value \a n.
     */
    FloatAssign FLOAT_ASSIGN(FloatBranchVal v, FloatBranchCommit c = nullptr);
    //@}

} // namespace Gecode

#include <gecode/float/branch/assign.hpp>

namespace Gecode {

    /**
     * \brief Branch over \a x with variable selection \a vars and value selection \a vals
     *
     * \ingroup TaskModelFloatBranch
     */
    GECODE_FLOAT_EXPORT void branch(Home home, const FloatVarArgs& x, FloatVarBranch vars, const FloatValBranch& vals,
                                    FloatBranchFilter bf = nullptr, FloatVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with tie-breaking variable selection \a vars and value selection \a vals
     *
     * \ingroup TaskModelFloatBranch
     */
    GECODE_FLOAT_EXPORT void branch(Home home, const FloatVarArgs& x, TieBreak<FloatVarBranch> vars,
                                    const FloatValBranch& vals, FloatBranchFilter bf = nullptr,
                                    FloatVarValPrint vvp = nullptr);
    /**
     * \brief Branch over \a x with value selection \a vals
     *
     * \ingroup TaskModelFloatBranch
     */
    GECODE_FLOAT_EXPORT void branch(Home home, FloatVar x, const FloatValBranch& vals, FloatVarValPrint vvp = nullptr);

    /**
     * \brief Assign all \a x with variable selection \a vars and value selection \a vals
     *
     * \ingroup TaskModelFloatBranch
     */
    GECODE_FLOAT_EXPORT void assign(Home home, const FloatVarArgs& x, FloatVarBranch vars, const FloatAssign& vals,
                                    FloatBranchFilter bf = nullptr, FloatVarValPrint vvp = nullptr);
    /**
     * \brief Assign all \a x with tie-breaking variable selection \a vars and value selection \a vals
     *
     * \ingroup TaskModelFloatBranch
     */
    GECODE_FLOAT_EXPORT void assign(Home home, const FloatVarArgs& x, TieBreak<FloatVarBranch> vars,
                                    const FloatAssign& vals, FloatBranchFilter bf = nullptr,
                                    FloatVarValPrint vvp = nullptr);
    /**
     * \brief Assign \a x with value selection \a vals
     *
     * \ingroup TaskModelFloatBranch
     */
    GECODE_FLOAT_EXPORT void assign(Home home, FloatVar x, const FloatAssign& vals, FloatVarValPrint vvp = nullptr);

} // namespace Gecode

namespace Gecode {

    /**
     * \brief Branch over \a x with value selection \a vals
     *
     * \ingroup TaskModelFloatBranch
     */
    void branch(Home home, const FloatVarArgs& x, const FloatValBranch& vals, FloatBranchFilter bf = nullptr,
                FloatVarValPrint vvp = nullptr);
    /**
     * \brief Assign all \a x with value selection \a vals
     *
     * \ingroup TaskModelFloatBranch
     */
    void assign(Home home, const FloatVarArgs& x, const FloatAssign& vals, FloatBranchFilter bf = nullptr,
                FloatVarValPrint vvp = nullptr);

} // namespace Gecode

#include <gecode/float/branch.hpp>

namespace Gecode {

    /*
     * \brief Relaxed assignment of variables in \a x from values in \a sx
     *
     * The variables in \a x are assigned values from the assigned variables
     * in the solution \a sx with a relaxation probability \a p. That is,
     * if \f$p=0.1\f$ approximately 10% of the variables in \a x will be
     * assigned a value from \a sx.
     *
     * The random numbers are generated from the generator \a r. At least
     * one variable will not be assigned: in case the relaxation attempt
     * would suggest that all variables should be assigned, a single
     * variable will be selected randomly to remain unassigned.
     *
     * Throws an exception of type Float::ArgumentSizeMismatch, if \a x and
     * \a sx are of different size.
     *
     * Throws an exception of type Float::OutOfLimits, if \a p is not between
     * \a 0.0 and \a 1.0.
     *
     * \ingroup TaskModeFloat
     */
    GECODE_FLOAT_EXPORT void relax(Home home, const FloatVarArgs& x, const FloatVarArgs& sx, const Rnd& r, double p);

} // namespace Gecode

#include <gecode/float/trace/trace-view.hpp>

namespace Gecode {

    /**
     * \defgroup TaskFloatTrace Tracing for float variables
     * \ingroup TaskTrace
     */

    /**
     * \brief Trace delta information for float variables
     * \ingroup TaskFloatTrace
     */
    class FloatTraceDelta {
    protected:
        /// New view
        Float::FloatView n;
        /// Delta information
        const Delta& d;

    public:
        /// \name Constructor
        //@{
        /// Initialize with old trace view \a o, new view \a n, and delta \a d
        FloatTraceDelta(Float::FloatTraceView o, Float::FloatView n, const Delta& d);
        //@}
        /// \name Access
        //@{
        /// Return minimum
        FloatNum min() const;
        /// Return maximum
        FloatNum max() const;
        //@}
    };

} // namespace Gecode

#include <gecode/float/trace/delta.hpp>

#include <gecode/float/trace/traits.hpp>

namespace Gecode {

    /**
     * \brief Tracer for float variables
     * \ingroup TaskFloatTrace
     */
    using FloatTracer = ViewTracer<Float::FloatView>;
    /**
     * \brief Trace recorder for float variables
     * \ingroup TaskFloatTrace
     */
    using FloatTraceRecorder = ViewTraceRecorder<Float::FloatView>;

    /**
     * \brief Standard float variable tracer
     * \ingroup TaskFloatTrace
     */
    class GECODE_FLOAT_EXPORT StdFloatTracer : public FloatTracer {
    protected:
        /// Output stream to use
        std::ostream& os;

    public:
        /// Initialize with output stream \a os0
        StdFloatTracer(std::ostream& os0 = std::cerr);
        /// Print init information
        void init(const Space& home, const FloatTraceRecorder& t) override;
        /// Print prune information
        void prune(const Space& home, const FloatTraceRecorder& t, const ViewTraceInfo& vti, int i,
                   FloatTraceDelta& d) override;
        /// Print fixpoint information
        void fix(const Space& home, const FloatTraceRecorder& t) override;
        /// Print failure information
        void fail(const Space& home, const FloatTraceRecorder& t) override;
        /// Print that trace recorder is done
        void done(const Space& home, const FloatTraceRecorder& t) override;
        /// Default tracer (printing to std::cerr)
        static StdFloatTracer def;
    };

    /**
     * \brief Create a tracer for float variables
     * \ingroup TaskFloatTrace
     */
    GECODE_FLOAT_EXPORT void trace(Home home, const FloatVarArgs& x, const TraceFilter& tf,
                                   int te = (TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE),
                                   FloatTracer& t = StdFloatTracer::def);
    /**
     * \brief Create a tracer for float variables
     * \ingroup TaskFloatTrace
     */
    void trace(Home home, const FloatVarArgs& x, int te = (TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE),
               FloatTracer& t = StdFloatTracer::def);

} // namespace Gecode

#include <gecode/float/trace.hpp>

#endif

// IFDEF: GECODE_HAS_FLOAT_VARS
// STATISTICS: float-post
