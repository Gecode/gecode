/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment.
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
 */
#ifndef GECODE_MODEL_IDENTITY_HPP
#define GECODE_MODEL_IDENTITY_HPP

#include <gecode/model/store.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace Gecode::ModelDetail {

    /*
     * A handle carries the identity (origin) of the model that issued it in
     * its upper 32 bits and the local index of its variable in the lower 32
     * bits. Handles exist only at API boundaries: recorders validate them and
     * records store the local indexes.
     */

    /**
     * The origin under which compilation issues the variables it adds. No
     * model draws it, so a model that keeps issuing handles after compiling
     * as an lvalue cannot address them.
     */
    constexpr std::uint32_t compilation_origin = std::numeric_limits<std::uint32_t>::max();

    /// Return the handle of local \a index issued by the model \a origin.
    forceinline std::uint64_t
    make_handle(std::uint32_t origin, std::uint32_t index) noexcept {
        return (static_cast<std::uint64_t>(origin) << 32) | index;
    }
    /// Return the origin of the model that issued handle \a id.
    forceinline std::uint32_t
    handle_origin(std::uint64_t id) noexcept {
        return static_cast<std::uint32_t>(id >> 32);
    }
    /// Return the local index that handle \a id addresses.
    forceinline std::uint32_t
    handle_index(std::uint64_t id) noexcept {
        return static_cast<std::uint32_t>(id);
    }

    /// Return the indexes of family \a type that \a range issued, or an
    /// empty span when the configuration disables that family.
    inline IndexSpan
    family_span(const OriginRange& range, ModelVariableType type) noexcept {
        const std::size_t family = family_index(type);
        return family < family_count ? range.families[family] : IndexSpan{0, 0};
    }

    /// Return the range of the handles that \a s issued itself.
    inline OriginRange
    own_origin_range(const Store& s) noexcept {
        OriginRange range{s.origin,
                          {},
                          s.packing_origin_first,
                          static_cast<std::uint32_t>(s.scheduling ? s.scheduling->packing.records.size() : 0),
                          s.open_list_origin_first,
                          static_cast<std::uint32_t>(s.open_lists ? s.open_lists->declarations.size() : 0)};
        for_each_family([&range, &s]<class F>(std::type_identity<F>) {
            constexpr std::size_t family = family_index<F>();
            range.families[family] = {s.origin_first[family], static_cast<std::uint32_t>(F::count(s))};
        });
        return range;
    }

    /// Whether \a range issued any handle.
    inline bool
    has_handles(const OriginRange& range) noexcept {
        return range.packing_first != range.packing_end || range.open_list_first != range.open_list_end ||
               !std::ranges::all_of(range.families, &IndexSpan::empty);
    }

    /**
     * Make \a origin issue the handles that \a s adds from now on. The
     * handles that \a s issued so far stay accepted through its ancestry.
     */
    inline void
    rebase_origin(Store& s, std::uint32_t origin) {
        const OriginRange issued_so_far = own_origin_range(s);
        if (has_handles(issued_so_far)) {
            s.ancestry.reserve(s.ancestry.size() + 1);
            s.ancestry.push_back(issued_so_far);
        }
        s.origin = origin;
        for (std::size_t family = 0; family < family_count; family++)
            s.origin_first[family] = issued_so_far.families[family].end;
        s.packing_origin_first = issued_so_far.packing_end;
        s.open_list_origin_first = issued_so_far.open_list_end;
    }

    /// Whether one of \a origins issued handle \a id of family \a type.
    inline bool
    issued(const Pool<OriginRange>& origins, ModelVariableType type, std::uint64_t id) noexcept {
        for (const OriginRange& range : origins)
            if (range.origin == handle_origin(id) && family_span(range, type).contains(handle_index(id)))
                return true;
        return false;
    }

    /// Whether one of \a origins is the origin of handle \a id, which then
    /// either issued \a id or issued it after \a origins were captured.
    inline bool
    knows_origin(const Pool<OriginRange>& origins, std::uint64_t id) noexcept {
        return std::ranges::any_of(
            origins, [origin = handle_origin(id)](const OriginRange& range) { return range.origin == origin; });
    }

    /// Whether \a s or one of its ancestors issued handle \a id of \a type.
    inline bool
    accepts(const Store& s, ModelVariableType type, std::uint64_t id) noexcept {
        return (handle_origin(id) == s.origin && family_span(own_origin_range(s), type).contains(handle_index(id))) ||
               issued(s.ancestry, type, id);
    }

    /// Return the handle that addresses local \a index of family \a type in
    /// \a s: the handle of the ancestor that issued it, or else of \a s.
    inline std::uint64_t
    local_handle(const Store& s, ModelVariableType type, std::uint32_t index) noexcept {
        if (index < family_span(own_origin_range(s), type).first)
            for (const OriginRange& range : s.ancestry)
                if (family_span(range, type).contains(index))
                    return make_handle(range.origin, index);
        return make_handle(s.origin, index);
    }

    /// Return the integer handle of local \a index in \a s.
    inline IntRef
    int_ref(const Store& s, std::uint32_t index) noexcept {
        return Access::make<IntRef>(local_handle(s, ModelVariableType::Integer, index));
    }
    /// Return the Boolean handle of local \a index in \a s.
    inline BoolRef
    bool_ref(const Store& s, std::uint32_t index) noexcept {
        return Access::make<BoolRef>(local_handle(s, ModelVariableType::Boolean, index));
    }

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
