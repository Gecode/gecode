/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2008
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

#include <bit>
#include <climits>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace Gecode::Support {

    /**
     * \brief Unsigned integer for pointer encodings
     *
     * Prefer uintptr_t for pointer round trips. If unavailable, use the
     * unsigned counterpart of ptrdiff_t and require room for every pointer
     * bit. Unsigned arithmetic keeps tag masks and shifts well-defined.
     * Tagging assumes alignment leaves the low pointer bits unused.
     */
#ifdef UINTPTR_MAX
    using uptrint_t = std::uintptr_t;
#else
    using uptrint_t = std::make_unsigned_t<ptrdiff_t>;
    static_assert(std::numeric_limits<uptrint_t>::digits >= sizeof(void*) * CHAR_BIT,
                  "Pointer encoding requires a pointer-wide integer");
#endif

    /// Count leading zeros in a non-zero 64-bit value
    forceinline unsigned int
    count_leading_zeros_64_nz(std::uint64_t value) {
        assert(value != 0U);
#if defined(__GNUC__) || defined(__clang__)
        return static_cast<unsigned int>(__builtin_clzll(value));
#else
        return static_cast<unsigned int>(std::countl_zero(value));
#endif
    }

    /// Count trailing zeros in a non-zero 64-bit value
    forceinline unsigned int
    count_trailing_zeros_64_nz(std::uint64_t value) {
        assert(value != 0U);
#if defined(__GNUC__) || defined(__clang__)
        return static_cast<unsigned int>(__builtin_ctzll(value));
#else
        return static_cast<unsigned int>(std::countr_zero(value));
#endif
    }

    /// Count set bits in a 64-bit value: zero gives 0, all ones gives 64
    forceinline unsigned int
    popcount_64(std::uint64_t value) {
        return static_cast<unsigned int>(std::popcount(value));
    }

    /// Description of integer types
    enum class IntType {
        IT_CHAR = 0,  ///< char integer type
        IT_SHORT = 1, ///< short integer type
        IT_INT = 2    ///< integer type
    };
    using enum IntType;

    /// Return type required to represent \a n
    IntType u_type(unsigned int n);
    /// Return type required to represent \a n
    IntType s_type(signed int n);

    /// Traits to for information about integer types
    template <class IntType>
    class IntTypeTraits {};

    /// Traits for signed char
    template <>
    class IntTypeTraits<signed char> {
    public:
        /// Corresponding unsigned type
        using utype = unsigned char;
        /// Corresponding signed type
        using stype = signed char;
        /// Minimal value
        static const signed char min = SCHAR_MIN;
        /// Maximal value
        static const signed char max = SCHAR_MAX;
        /// Description of type
        static const IntType description = IT_CHAR;
    };
    /// Traits for unsigned char
    template <>
    class IntTypeTraits<unsigned char> {
    public:
        /// Corresponding unsigned type
        using utype = unsigned char;
        /// Corresponding signed type
        using stype = signed char;
        /// Minimal value
        static const unsigned char min = 0;
        /// Maximal value
        static const unsigned char max = UCHAR_MAX;
        /// Description of type
        static const IntType description = IT_CHAR;
    };
    /// Traits for signed short int
    template <>
    class IntTypeTraits<signed short int> {
    public:
        /// Corresponding unsigned type
        using utype = unsigned short int;
        /// Corresponding signed type
        using stype = signed short int;
        /// Minimal value
        static const signed short int min = SHRT_MIN;
        /// Maximal value
        static const signed short int max = SHRT_MAX;
        /// Description of type
        static const IntType description = IT_SHORT;
    };
    /// Traits for unsigned short int
    template <>
    class IntTypeTraits<unsigned short int> {
    public:
        /// Corresponding unsigned type
        using utype = unsigned short int;
        /// Corresponding signed type
        using stype = signed short int;
        /// Minimal value
        static const unsigned short int min = 0;
        /// Maximal value
        static const unsigned short int max = USHRT_MAX;
        /// Description of type
        static const IntType description = IT_SHORT;
    };
    /// Traits for signed integer
    template <>
    class IntTypeTraits<signed int> {
    public:
        /// Corresponding unsigned type
        using utype = unsigned int;
        /// Corresponding signed type
        using stype = signed int;
        /// Minimal value
        static const signed int min = INT_MIN;
        /// Maximal value
        static const signed int max = INT_MAX;
        /// Description of type
        static const IntType description = IT_INT;
    };
    /// Traits for unsigned integer
    template <>
    class IntTypeTraits<unsigned int> {
    public:
        /// Corresponding unsigned type
        using utype = unsigned int;
        /// Corresponding signed type
        using stype = signed int;
        /// Minimal value
        static const unsigned int min = 0;
        /// Maximal value
        static const unsigned int max = UINT_MAX;
        /// Description of type
        static const IntType description = IT_INT;
    };

    forceinline IntType
    u_type(unsigned int n) {
        if (n < UCHAR_MAX)
            return IT_CHAR;
        if (n < USHRT_MAX)
            return IT_SHORT;
        return IT_INT;
    }

    forceinline IntType
    s_type(int n) {
        if ((n > SCHAR_MIN) && (n < SCHAR_MAX))
            return IT_CHAR;
        if ((n > SHRT_MIN) && (n < SHRT_MAX))
            return IT_SHORT;
        return IT_INT;
    }

} // namespace Gecode::Support

// STATISTICS: support-any
