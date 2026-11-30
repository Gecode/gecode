/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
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

#include <cassert>
#include <concepts>
#include <memory>
#include <type_traits>

namespace Gecode {

    /// Cast \a p into pointer of type \a T
    template <class T>
    T ptr_cast(void* p);

    /**
     * \brief Cast \a from to a derived type that it is known to have
     *
     * Use down_cast where the dynamic type of an object passed through a
     * base-class pointer or reference is known, such as in Space::constrain,
     * Space::compare, Brancher::commit, or Propagator::advise. The caller is
     * responsible for the type being right; use \c dynamic_cast when the
     * dynamic type is unknown.
     *
     * Checks polymorphic casts with an assertion using \c dynamic_cast when
     * assertions are enabled, and otherwise uses \c static_cast (or
     * \c dynamic_cast when casting through a virtual base). \a To must be a
     * pointer for pointer arguments or an lvalue reference for reference
     * arguments, preserving const qualification (e.g.
     * <code>down_cast<const Model&>(other)</code>). Null pointers are returned
     * unchanged.
     *
     * \ingroup FuncSupport
     */
    template <class To, class From>
    [[nodiscard]] To down_cast(From* from) noexcept;
    /**
     * \brief Cast \a from to a derived type that it is known to have
     *
     * The reference form of down_cast(From*).
     *
     * \ingroup FuncSupport
     */
    template <class To, class From>
    [[nodiscard]] To down_cast(From& from) noexcept;

    template <class T>
    forceinline T
    ptr_cast(void* p) {
        return static_cast<T>(p);
    }

    template <class To, class From>
    forceinline To
    down_cast(From* from) noexcept {
        static_assert(std::is_pointer_v<To>, "down_cast of a pointer needs a pointer target type");
        static_assert(std::derived_from<std::remove_pointer_t<To>, From>,
                      "down_cast target type must be publicly derived from the source type");
        if constexpr (requires(From* f) { static_cast<To>(f); }) {
            if constexpr (std::is_polymorphic_v<From>)
                assert((from == nullptr) || (dynamic_cast<To>(from) == from));
            return static_cast<To>(from);
        } else {
            // Only dynamic_cast can cast through a virtual base
            To to = dynamic_cast<To>(from);
            assert((from == nullptr) || (to != nullptr));
            return to;
        }
    }

    template <class To, class From>
    forceinline To
    down_cast(From& from) noexcept {
        static_assert(std::is_lvalue_reference_v<To>, "down_cast of a reference needs a reference target type");
        return *down_cast<std::remove_reference_t<To>*>(std::addressof(from));
    }

} // namespace Gecode

// STATISTICS: support-any
