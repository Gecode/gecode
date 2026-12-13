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
#ifndef GECODE_MODEL_POOL_HPP
#define GECODE_MODEL_POOL_HPP

#include <gecode/model.hh>
#include <gecode/support.hh>

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <span>
#include <type_traits>
#include <utility>
#include <vector>

namespace Gecode::ModelDetail {

    /// Return the capacity a pool of \a capacity grows to for \a required
    /// elements: twice the capacity, at least \a required, at most 2^32-1.
    inline std::size_t
    pool_growth(std::size_t capacity, std::size_t required) {
        const std::size_t limit = std::numeric_limits<std::uint32_t>::max();
        if (required > limit)
            throw ModelLimitExceeded("Model: storage pool limit exceeded");
        const std::size_t doubled = capacity > limit / 2 ? limit : capacity * 2;
        return doubled > required ? doubled : required;
    }

    /// A range of \a count elements from \a first in a Pool<T>.
    template <class T>
    struct Slice {
        std::uint32_t first = 0, count = 0;
    };

    /// Growable heap array with 32-bit size and a std::vector-like interface.
    /// Growth is strongly exception safe and may take arguments that alias it.
    template <class T>
    class Pool {
        T* _data;
        std::uint32_t _size;
        std::uint32_t _capacity;

        static constexpr bool trivial = std::is_trivially_copyable_v<T>;

        static T*
        allocate(std::size_t n) {
            return n == 0 ? nullptr : static_cast<T*>(heap.ralloc(n * sizeof(T)));
        }
        static void
        deallocate(T* p) noexcept {
            if (p != nullptr)
                heap.rfree(p);
        }
        static void
        destroy(T* first, T* last) noexcept {
            if (!std::is_trivially_destructible_v<T>)
                for (; first != last; ++first)
                    first->~T();
        }
        /// Construct [first,first+n) at \a target, moving when that cannot throw.
        static void
        relocate(T* first, std::size_t n, T* target) {
            if (n == 0)
                return;
            if constexpr (trivial) {
                std::memcpy(static_cast<void*>(target), first, n * sizeof(T));
            } else if constexpr (std::is_nothrow_move_constructible_v<T>) {
                std::uninitialized_move(first, first + n, target);
            } else {
                std::uninitialized_copy(first, first + n, target);
            }
        }
        /**
         * Grow to \a capacity elements, with new elements [_size,_size+added)
         * constructed into the new buffer by \a construct before the existing
         * elements move there.
         */
        template <class Construct>
        void
        grow(std::size_t capacity, std::size_t added, Construct construct) {
            T* next = allocate(capacity);
            try {
                construct(next + _size);
            } catch (...) {
                deallocate(next);
                throw;
            }
            try {
                relocate(_data, _size, next);
            } catch (...) {
                destroy(next + _size, next + _size + added);
                deallocate(next);
                throw;
            }
            destroy(_data, _data + _size);
            deallocate(_data);
            _data = next;
            _size = static_cast<std::uint32_t>(_size + added);
            _capacity = static_cast<std::uint32_t>(capacity);
        }
        /// Whether \a added more elements fit the current capacity.
        bool
        fits(std::size_t added) const noexcept {
            return added <= static_cast<std::size_t>(_capacity - _size);
        }
        /// Return the capacity to grow to for \a added more elements.
        std::size_t
        growth(std::size_t added) const {
            return pool_growth(_capacity, static_cast<std::size_t>(_size) + added);
        }
        /// Append an element constructed from \a args into grown storage.
        template <class... Args>
        T&
        grow_back(Args&&... args) {
            grow(growth(1), 1, [&](T* target) { ::new (static_cast<void*>(target)) T(std::forward<Args>(args)...); });
            return back();
        }

    public:
        using value_type = T;
        using iterator = T*;
        using const_iterator = const T*;

        Pool() noexcept : _data(nullptr), _size(0), _capacity(0) {}
        /// A pool of \a n value-initialized elements.
        explicit Pool(std::size_t n) : Pool() {
            resize(n);
        }
        /// A pool of \a n copies of \a value.
        Pool(std::size_t n, const T& value) : Pool() {
            resize(n, value);
        }
        /// A pool holding a copy of the forward range [first,last).
        template <class Iterator, class = std::iterator_traits<Iterator>::iterator_category>
        Pool(Iterator first, Iterator last) : Pool() {
            append(first, last);
        }
        Pool(std::initializer_list<T> values) : Pool() {
            append(values.begin(), values.end());
        }
        Pool(const Pool& p) : Pool() {
            append(p.begin(), p.end());
        }
        Pool(Pool&& p) noexcept : _data(p._data), _size(p._size), _capacity(p._capacity) {
            p._data = nullptr;
            p._size = 0;
            p._capacity = 0;
        }
        Pool&
        operator=(const Pool& p) {
            if (this != &p) {
                Pool copy(p);
                swap(copy);
            }
            return *this;
        }
        Pool&
        operator=(Pool&& p) noexcept {
            Pool moved(std::move(p));
            swap(moved);
            return *this;
        }
        ~Pool() {
            destroy(_data, _data + _size);
            deallocate(_data);
        }
        void
        swap(Pool& p) noexcept {
            std::swap(_data, p._data);
            std::swap(_size, p._size);
            std::swap(_capacity, p._capacity);
        }

        std::size_t
        size() const noexcept {
            return _size;
        }
        std::size_t
        capacity() const noexcept {
            return _capacity;
        }
        bool
        empty() const noexcept {
            return _size == 0;
        }

        T&
        operator[](std::size_t i) noexcept {
            assert(i < _size);
            return _data[i];
        }
        const T&
        operator[](std::size_t i) const noexcept {
            assert(i < _size);
            return _data[i];
        }
        /// Return the elements of \a s.
        std::span<const T>
        operator[](Slice<T> s) const noexcept {
            assert(s.first <= _size && s.count <= _size - s.first);
            return std::span<const T>(_data + s.first, s.count);
        }
        T*
        data() noexcept {
            return _data;
        }
        const T*
        data() const noexcept {
            return _data;
        }
        T*
        begin() noexcept {
            return _data;
        }
        const T*
        begin() const noexcept {
            return _data;
        }
        T*
        end() noexcept {
            return _data + _size;
        }
        const T*
        end() const noexcept {
            return _data + _size;
        }
        std::reverse_iterator<T*>
        rbegin() noexcept {
            return std::reverse_iterator<T*>(end());
        }
        std::reverse_iterator<const T*>
        rbegin() const noexcept {
            return std::reverse_iterator<const T*>(end());
        }
        std::reverse_iterator<T*>
        rend() noexcept {
            return std::reverse_iterator<T*>(begin());
        }
        std::reverse_iterator<const T*>
        rend() const noexcept {
            return std::reverse_iterator<const T*>(begin());
        }
        T&
        front() noexcept {
            assert(_size > 0);
            return _data[0];
        }
        const T&
        front() const noexcept {
            assert(_size > 0);
            return _data[0];
        }
        T&
        back() noexcept {
            assert(_size > 0);
            return _data[_size - 1];
        }
        const T&
        back() const noexcept {
            assert(_size > 0);
            return _data[_size - 1];
        }

        /// Ensure capacity for \a n elements, allocating exactly \a n.
        void
        reserve(std::size_t n) {
            if (n <= _capacity)
                return;
            (void)pool_growth(0, n);
            grow(n, 0, [](T*) {});
        }
        template <class... Args>
        T&
        emplace_back(Args&&... args) {
            if (_size == _capacity)
                return grow_back(std::forward<Args>(args)...);
            T* element = ::new (static_cast<void*>(_data + _size)) T(std::forward<Args>(args)...);
            ++_size;
            return *element;
        }
        void
        push_back(const T& value) {
            emplace_back(value);
        }
        void
        push_back(T&& value) {
            emplace_back(std::move(value));
        }
        void
        pop_back() noexcept {
            assert(_size > 0);
            --_size;
            destroy(_data + _size, _data + _size + 1);
        }
        /// Append a copy of the forward range [first,last), which may lie
        /// within this pool, and return where it went.
        template <class Iterator>
        Slice<T>
        append(Iterator first, Iterator last) {
            const auto added = static_cast<std::size_t>(std::distance(first, last));
            const Slice<T> appended{_size, static_cast<std::uint32_t>(added)};
            if (added == 0)
                return appended;
            if (!fits(added)) {
                grow(growth(added), added, [&](T* target) { std::uninitialized_copy(first, last, target); });
            } else {
                std::uninitialized_copy(first, last, _data + _size);
                _size = static_cast<std::uint32_t>(_size + added);
            }
            return appended;
        }
        /// Append a copy of \a values, which may lie within this pool.
        Slice<T>
        append(std::span<const T> values) {
            return append(values.begin(), values.end());
        }
        /// Resize to \a n elements, value-initializing new ones.
        void
        resize(std::size_t n) {
            if (n <= _size) {
                truncate(n);
            } else if (!fits(n - _size)) {
                grow(growth(n - _size), n - _size,
                     [&](T* target) { std::uninitialized_value_construct(target, target + (n - _size)); });
            } else {
                std::uninitialized_value_construct(_data + _size, _data + n);
                _size = static_cast<std::uint32_t>(n);
            }
        }
        /// Resize to \a n elements, copying \a value into new ones.
        void
        resize(std::size_t n, const T& value) {
            if (n <= _size) {
                truncate(n);
            } else if (!fits(n - _size)) {
                grow(growth(n - _size), n - _size,
                     [&](T* target) { std::uninitialized_fill(target, target + (n - _size), value); });
            } else {
                std::uninitialized_fill(_data + _size, _data + n, value);
                _size = static_cast<std::uint32_t>(n);
            }
        }
        /// Replace the elements by \a n copies of \a value.
        void
        assign(std::size_t n, const T& value) {
            Pool replacement(n, value);
            swap(replacement);
        }
        /// Remove the elements from position \a n on, keeping the capacity.
        void
        truncate(std::size_t n) noexcept {
            assert(n <= _size);
            destroy(_data + n, _data + _size);
            _size = static_cast<std::uint32_t>(n);
        }
        /// Remove every element, keeping the capacity.
        void
        clear() noexcept {
            truncate(0);
        }
        /// Release the capacity beyond the size.
        void
        shrink_to_fit() {
            if (_capacity > _size)
                grow(_size, 0, [](T*) {});
        }
    };

    template <class T>
    inline void
    swap(Pool<T>& x, Pool<T>& y) noexcept {
        x.swap(y);
    }

    /// \name Element-wise comparison, as for std::vector
    //@{
    template <class T>
    inline bool
    operator==(const Pool<T>& x, const Pool<T>& y) {
        return x.size() == y.size() && std::equal(x.begin(), x.end(), y.begin());
    }
    /// Whether \a x precedes \a y lexicographically.
    template <class T>
    inline bool
    operator<(const Pool<T>& x, const Pool<T>& y) {
        return std::lexicographical_compare(x.begin(), x.end(), y.begin(), y.end());
    }
    //@}

    /**
     * Ensure room for \a extra more elements of \a p, as record appends do:
     * an empty pool starts at eight elements, a nonempty one doubles, and
     * either grows to the required size when that is larger.
     */
    template <class T>
    inline void
    prepare(Pool<T>& p, std::size_t extra) {
        const std::size_t required = p.size() + extra;
        if (required <= p.capacity())
            return;
        p.reserve(pool_growth(p.capacity() ? p.capacity() : 4, required));
    }

    /// Return a read-only view of \a p.
    template <class T>
    inline std::span<const T>
    view(const Pool<T>& p) noexcept {
        return std::span<const T>(p.data(), p.size());
    }
    /// Return a read-only view of \a v.
    template <class T>
    inline std::span<const T>
    view(const std::vector<T>& v) noexcept {
        return std::span<const T>(v.data(), v.size());
    }
    /// Return a read-only view of the argument array \a a.
    template <class T>
    inline std::span<const T>
    view(const ArgArrayBase<T>& a) noexcept {
        return std::span<const T>(a.begin(), static_cast<std::size_t>(a.size()));
    }

    /**
     * Flags with one bit each, allocated from the Gecode heap.
     *
     * The interface follows Pool. Growth writes every new flag explicitly and
     * leaves the flags unchanged when allocation fails.
     */
    class BitPool : private Support::RawBitSetBase {
        std::uint32_t _size;
        std::uint32_t _capacity;

        /// Grow to \a capacity flags, keeping the current ones.
        void
        grow(std::size_t capacity) {
            BitPool next;
            next.init(heap, static_cast<unsigned int>(capacity));
            next._capacity = static_cast<std::uint32_t>(capacity);
            if (_capacity > 0) {
                next.copy(_capacity, *this);
                next.RawBitSetBase::set(next._capacity);
            }
            next._size = _size;
            swap(next);
        }
        void
        write(std::size_t i, bool value) noexcept {
            if (value)
                RawBitSetBase::set(static_cast<unsigned int>(i));
            else
                RawBitSetBase::clear(static_cast<unsigned int>(i));
        }

    public:
        BitPool() noexcept : _size(0), _capacity(0) {}
        /// \a n flags, each \a value.
        BitPool(std::size_t n, bool value) : BitPool() {
            resize(n, value);
        }
        BitPool(const BitPool& b) : BitPool() {
            if (b._size == 0)
                return;
            init(heap, b._size);
            _capacity = b._size;
            copy(b._size, b);
            RawBitSetBase::set(_capacity);
            _size = b._size;
        }
        BitPool(BitPool&& b) noexcept : BitPool() {
            swap(b);
        }
        BitPool&
        operator=(const BitPool& b) {
            if (this != &b) {
                BitPool copied(b);
                swap(copied);
            }
            return *this;
        }
        BitPool&
        operator=(BitPool&& b) noexcept {
            BitPool moved(std::move(b));
            swap(moved);
            return *this;
        }
        ~BitPool() {
            if (_capacity > 0)
                dispose(heap, _capacity);
        }
        void
        swap(BitPool& b) noexcept {
            std::swap(data, b.data);
            std::swap(_size, b._size);
            std::swap(_capacity, b._capacity);
        }

        std::size_t
        size() const noexcept {
            return _size;
        }
        std::size_t
        capacity() const noexcept {
            return _capacity;
        }
        bool
        operator[](std::size_t i) const noexcept {
            assert(i < _size);
            return get(static_cast<unsigned int>(i));
        }
        void
        set(std::size_t i, bool value) noexcept {
            assert(i < _size);
            write(i, value);
        }
        /// Return the number of set flags.
        std::size_t
        ones() const noexcept {
            std::size_t count = 0;
            for (std::size_t i = 0; i < _size; ++i)
                count += get(static_cast<unsigned int>(i)) ? 1 : 0;
            return count;
        }

        /// Ensure capacity for \a n flags, allocating exactly \a n.
        void
        reserve(std::size_t n) {
            if (n <= _capacity)
                return;
            (void)pool_growth(0, n);
            grow(n);
        }
        void
        push_back(bool value) {
            if (_size == _capacity)
                grow(pool_growth(_capacity, static_cast<std::size_t>(_size) + 1));
            write(_size, value);
            ++_size;
        }
        /// Resize to \a n flags, setting new ones to \a value.
        void
        resize(std::size_t n, bool value) {
            if (n <= _size) {
                truncate(n);
                return;
            }
            if (n > _capacity)
                grow(pool_growth(_capacity, n));
            for (std::size_t i = _size; i < n; ++i)
                write(i, value);
            _size = static_cast<std::uint32_t>(n);
        }
        /// Remove the flags from position \a n on, keeping the capacity.
        void
        truncate(std::size_t n) noexcept {
            assert(n <= _size);
            _size = static_cast<std::uint32_t>(n);
        }
    };

    inline void
    swap(BitPool& x, BitPool& y) noexcept {
        x.swap(y);
    }

    /// Ensure room for \a extra more flags of \a b, as prepare does for pools.
    inline void
    prepare(BitPool& b, std::size_t extra) {
        const std::size_t required = b.size() + extra;
        if (required <= b.capacity())
            return;
        b.reserve(pool_growth(b.capacity() ? b.capacity() : 4, required));
    }

    /**
     * An optional \a T that its owner holds alone and copies by value.
     *
     * It holds record families that are allocated on first use, so their
     * owners stay rule-of-zero: copying copies the pointee, and moving
     * transfers it. The interface is the subset of std::unique_ptr that
     * record code uses, so fresh records can still be built in a
     * std::unique_ptr and installed by move or swap.
     */
    template <class T>
    class ValuePtr {
        std::unique_ptr<T> _p;

    public:
        using element_type = T;

        ValuePtr() noexcept = default;
        ValuePtr(std::nullptr_t) noexcept {}
        explicit ValuePtr(T* p) noexcept : _p(p) {}
        ValuePtr(std::unique_ptr<T>&& p) noexcept : _p(std::move(p)) {}
        ValuePtr(const ValuePtr& p) : _p(p._p ? new T(*p._p) : nullptr) {}
        ValuePtr(ValuePtr&&) noexcept = default;
        ValuePtr&
        operator=(const ValuePtr& p) {
            ValuePtr copy(p);
            swap(copy);
            return *this;
        }
        ValuePtr& operator=(ValuePtr&&) noexcept = default;
        void
        swap(ValuePtr& p) noexcept {
            _p.swap(p._p);
        }
        /// Exchange the pointee with the freshly built or emptied \a p.
        void
        swap(std::unique_ptr<T>& p) noexcept {
            _p.swap(p);
        }

        T*
        get() const noexcept {
            return _p.get();
        }
        void
        reset(T* p = nullptr) noexcept {
            _p.reset(p);
        }
        T&
        operator*() const noexcept {
            assert(_p);
            return *_p;
        }
        T*
        operator->() const noexcept {
            assert(_p);
            return _p.get();
        }
        explicit
        operator bool() const noexcept {
            return _p != nullptr;
        }
        friend bool
        operator==(const ValuePtr& p, std::nullptr_t) noexcept {
            return !p;
        }
        friend bool
        operator!=(const ValuePtr& p, std::nullptr_t) noexcept {
            return static_cast<bool>(p);
        }
    };

    template <class T>
    inline void
    swap(ValuePtr<T>& x, ValuePtr<T>& y) noexcept {
        x.swap(y);
    }

    /**
     * A map from node addresses to \a V, for memoizing walks over shared
     * expression nodes. Open addressing keeps the load at most one half.
     */
    template <class K, class V>
    class PointerMap {
        struct Slot {
            const K* key;
            V value;
        };
        Pool<Slot> _slots;
        std::size_t _entries = 0;

        std::size_t
        home(const K* key) const noexcept {
            auto hash = reinterpret_cast<std::uintptr_t>(key);
            hash ^= hash >> 17;
            hash *= static_cast<std::uintptr_t>(0x9e3779b97f4a7c15ULL);
            return static_cast<std::size_t>(hash >> 7) & (_slots.size() - 1);
        }
        Slot*
        slot(const K* key) noexcept {
            std::size_t i = home(key);
            while (_slots[i].key != nullptr && _slots[i].key != key)
                i = (i + 1) & (_slots.size() - 1);
            return &_slots[i];
        }
        // The parameter avoids the name slots, which Qt defines as a macro.
        void
        rehash(std::size_t capacity) {
            Pool<Slot> previous(capacity);
            previous.swap(_slots);
            for (Slot& entry : previous)
                if (entry.key != nullptr)
                    *slot(entry.key) = std::move(entry);
        }

    public:
        /// Return the value of \a key, or null when \a key is absent.
        V*
        find(const K* key) noexcept {
            if (_entries == 0)
                return nullptr;
            Slot* entry = slot(key);
            return entry->key == nullptr ? nullptr : &entry->value;
        }
        /// Map the absent \a key to \a value.
        void
        insert(const K* key, V value) {
            assert(key != nullptr);
            if (2 * (_entries + 1) > _slots.size())
                rehash(_slots.empty() ? 16 : 2 * _slots.size());
            Slot* entry = slot(key);
            assert(entry->key == nullptr);
            entry->key = key;
            entry->value = std::move(value);
            ++_entries;
        }
    };

    /**
     * The distinct sequences of \a T added so far, numbered densely in the
     * order of their first insertion, for lookups keyed by sequences.
     *
     * Elements of all sequences share one pool and \a T must be an integral
     * or enumeration type. Open addressing keeps the load at most one half.
     * A sequence argument may lie within this set.
     */
    template <class T>
    class SequenceSet {
        struct Entry {
            std::uint32_t first, count;
            std::size_t hash;
        };
        Pool<T> _elements;
        Pool<Entry> _entries;
        /// The entry number plus one in each occupied slot, zero in a free one.
        Pool<std::uint32_t> _slots;

        static std::size_t
        hash(const T* first, std::size_t count) noexcept {
            std::size_t h = count;
            for (std::size_t i = 0; i < count; i++)
                cmb_hash(h, first[i]);
            return h;
        }
        std::size_t
        home(std::size_t hash) const noexcept {
            const std::uint64_t mixed = static_cast<std::uint64_t>(hash) * 0x9e3779b97f4a7c15ULL;
            return static_cast<std::size_t>(mixed ^ (mixed >> 32)) & (_slots.size() - 1);
        }
        bool
        holds(const Entry& entry, std::size_t h, const T* first, std::size_t count) const noexcept {
            return entry.hash == h && entry.count == count &&
                   std::equal(first, first + count, _elements.begin() + entry.first);
        }
        /// Return the slot of [first,first+count), or the free slot it would take.
        std::size_t
        slot(std::size_t h, const T* first, std::size_t count) const {
            std::size_t i = home(h);
            while (_slots[i] != 0 && !holds(_entries[_slots[i] - 1], h, first, count))
                i = (i + 1) & (_slots.size() - 1);
            return i;
        }
        // The parameter avoids the name slots, which Qt defines as a macro.
        void
        rehash(std::size_t capacity) {
            Pool<std::uint32_t> previous(capacity);
            previous.swap(_slots);
            for (std::uint32_t i = 0; i < _entries.size(); i++) {
                std::size_t j = home(_entries[i].hash);
                while (_slots[j] != 0)
                    j = (j + 1) & (_slots.size() - 1);
                _slots[j] = i + 1;
            }
        }

    public:
        /// The number find returns for a sequence that is not in the set.
        static constexpr std::uint32_t absent = std::numeric_limits<std::uint32_t>::max();

        /// Return the number of distinct sequences.
        std::size_t
        size() const noexcept {
            return _entries.size();
        }
        /// Return the number of [first,first+count), or absent.
        std::uint32_t
        find(const T* first, std::size_t count) const {
            if (_entries.empty())
                return absent;
            const std::uint32_t entry = _slots[slot(hash(first, count), first, count)];
            return entry == 0 ? absent : entry - 1;
        }
        /// Return the number of \a sequence, or absent.
        template <class Sequence>
        std::uint32_t
        find(const Sequence& sequence) const {
            return find(std::data(sequence), std::size(sequence));
        }
        std::uint32_t
        find(std::initializer_list<T> sequence) const {
            return find(sequence.begin(), sequence.size());
        }
        /**
         * Add [first,first+count) unless the set holds it already. Return its
         * number and whether it was added.
         */
        std::pair<std::uint32_t, bool>
        insert(const T* first, std::size_t count) {
            if (2 * (_entries.size() + 1) > _slots.size())
                rehash(_slots.empty() ? 16 : 2 * _slots.size());
            const std::size_t h = hash(first, count);
            const std::size_t i = slot(h, first, count);
            if (_slots[i] != 0)
                return {_slots[i] - 1, false};
            if (_entries.size() >= absent)
                throw ModelLimitExceeded("Model: sequence set limit exceeded");
            const auto entry = static_cast<std::uint32_t>(_entries.size());
            _entries.push_back({static_cast<std::uint32_t>(_elements.size()), static_cast<std::uint32_t>(count), h});
            try {
                _elements.append(first, first + count);
            } catch (...) {
                _entries.pop_back();
                throw;
            }
            _slots[i] = entry + 1;
            return {entry, true};
        }
        /// Add \a sequence as insert(first,count) does.
        template <class Sequence>
        std::pair<std::uint32_t, bool>
        insert(const Sequence& sequence) {
            return insert(std::data(sequence), std::size(sequence));
        }
        std::pair<std::uint32_t, bool>
        insert(std::initializer_list<T> sequence) {
            return insert(sequence.begin(), sequence.size());
        }
        /// Return sequence number \a i.
        std::span<const T>
        operator[](std::uint32_t i) const noexcept {
            assert(i < _entries.size());
            return std::span<const T>(_elements.data() + _entries[i].first, _entries[i].count);
        }
    };

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
