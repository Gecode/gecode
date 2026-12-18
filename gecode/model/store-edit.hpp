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
#ifndef GECODE_MODEL_STORE_EDIT_HPP
#define GECODE_MODEL_STORE_EDIT_HPP

#include <gecode/model/store.hpp>

#ifdef GECODE_HAS_FAULT_INJECTION
#include <gecode/support/failpoint.hpp>
#endif

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>

namespace Gecode::ModelDetail {

    /// Check the model-construction fault-injection point when enabled.
    forceinline void
    construction_check() {
#ifdef GECODE_HAS_FAULT_INJECTION
        Support::FailPoint::check(Support::FailPoint::Phase::ModelConstruction);
#endif
    }

    /// Throw ModelLimitExceeded: the indexes of \a location are exhausted.
    [[noreturn]] void construction_index_exhausted(const char* location);

    /**
     * One all-or-nothing structural edit. Reserve every pool first, write
     * within the reservation, then commit(); destruction without commit()
     * restores the store. Writes that cannot be undone follow commit().
     */
    class StoreEdit {
    public:
        StoreEdit(Store& s, const char* location) noexcept
            : _store(s), _location(location), _entries(0), _committed(false) {}
        StoreEdit(const StoreEdit&) = delete;
        StoreEdit& operator=(const StoreEdit&) = delete;
        ~StoreEdit() {
            if (!_committed)
                rollback();
        }

        /// Return the family in \a slot, allocating it on first use.
        template <class Family>
        Family&
        family(ValuePtr<Family>& slot) {
            // Comparing get() lets the static analyzer see that the slot is empty.
            if (slot.get() == nullptr) {
                construction_check();
                std::unique_ptr<Family> created(new Family);
                push(&slot, 0, &release<Family>);
                slot.swap(created);
            }
            return *slot;
        }
        /**
         * Return the family in \a slot for writing: allocated on first use,
         * or copied when another model shares it.
         */
        template <class Family>
        Family&
        family(std::shared_ptr<Family>& slot) {
            if (slot && slot.use_count() == 1)
                return *slot;
            construction_check();
            std::shared_ptr<Family> written = slot ? std::make_shared<Family>(*slot) : std::make_shared<Family>();
            push(&slot, 0, &restore<Family>);
            assert(!_previous);
            _previous = std::move(slot);
            slot = std::move(written);
            return *slot;
        }

        /**
         * Reserve \a n more elements of \a pool, a Pool or BitPool, and
         * return the index of the first; reserving none has no effect. Throw
         * ModelLimitExceeded when the indexes would exceed 32 bits.
         */
        template <class Elements>
        std::uint32_t
        reserve(Elements& pool, std::size_t n) {
            const std::size_t size = pool.size();
            if (n == 0)
                return static_cast<std::uint32_t>(size);
            if (n > std::numeric_limits<std::uint32_t>::max() - size)
                construction_index_exhausted(_location);
            if (!registered(&pool))
                push(&pool, static_cast<std::uint32_t>(size), &truncate<Elements>);
            construction_check();
            prepare(pool, n);
            return static_cast<std::uint32_t>(size);
        }

        /**
         * Reserve \a n retention flags of \a retained for the variables from
         * \a first on and return them, or return null when \a retain holds and
         * the absent flags already retain every variable. The flags are
         * created, with every earlier variable retained, on first use.
         */
        BitPool*
        reserve_retention(ValuePtr<BitPool>& retained, std::size_t first, std::size_t n, bool retain) {
            if (retain && !retained)
                return nullptr;
            if (!retained) {
                construction_check();
                std::unique_ptr<BitPool> created = std::make_unique<BitPool>(first, true);
                push(&retained, 0, &release<BitPool>);
                retained.swap(created);
            }
            (void)reserve(*retained, n);
            return retained.get();
        }

        /**
         * Append \a n variables with \a domain to \a domains, retained when
         * \a retain holds, and return the index of the first.
         */
        template <class Domain>
        std::uint32_t
        append_variables(Pool<Domain>& domains, ValuePtr<BitPool>& retained, std::size_t n, const Domain& domain,
                         bool retain) {
            const std::uint32_t first = reserve(domains, n);
            BitPool* flags = reserve_retention(retained, first, n, retain);
            domains.resize(first + n, domain);
            if (flags)
                flags->resize(first + n, retain);
            return first;
        }

        /// Append the operation of \a kind on \a record and return its index.
        std::uint32_t
        append_operation(OperationKind kind, std::size_t record) {
            const std::uint32_t index = reserve(_store.operations, 1);
            _store.operations.push_back({static_cast<std::uint32_t>(record), kind});
            return index;
        }

        /// Keep every effect of the edit and add one structural revision.
        void
        commit() {
            construction_check();
            ++_store.revision;
            _committed = true;
        }

    private:
        using Undo = void (*)(StoreEdit&, void*, std::uint32_t) noexcept;
        /// One registered effect: \a undo reverses it on \a target.
        struct Entry {
            void* target;
            std::uint32_t mark;
            Undo undo;
        };
        /// The most effects one posting call registers, with headroom.
        static constexpr unsigned int capacity = 16;

        Store& _store;
        const char* _location;
        Entry _undo[capacity];
        unsigned int _entries;
        bool _committed;
        /// The shared family a copy replaced, put back on rollback.
        std::shared_ptr<void> _previous;

        /// Undo every registered effect, newest first.
        void
        rollback() noexcept {
            while (_entries > 0) {
                const Entry& entry = _undo[--_entries];
                entry.undo(*this, entry.target, entry.mark);
            }
        }
        /// Register \a undo of an effect on \a target.
        void
        push(void* target, std::uint32_t mark, Undo undo) noexcept {
            assert(_entries < capacity);
            _undo[_entries++] = {target, mark, undo};
        }
        /// Whether an effect on \a target is registered.
        bool
        registered(const void* target) const noexcept {
            for (unsigned int i = _entries; i > 0; --i)
                if (_undo[i - 1].target == target)
                    return true;
            return false;
        }

        template <class Elements>
        static void
        truncate(StoreEdit&, void* pool, std::uint32_t mark) noexcept {
            static_cast<Elements*>(pool)->truncate(mark);
        }
        template <class Family>
        static void
        release(StoreEdit&, void* slot, std::uint32_t) noexcept {
            static_cast<ValuePtr<Family>*>(slot)->reset();
        }
        template <class Family>
        static void
        restore(StoreEdit& edit, void* slot, std::uint32_t) noexcept {
            *static_cast<std::shared_ptr<Family>*>(slot) = std::static_pointer_cast<Family>(edit._previous);
            edit._previous.reset();
        }
    };

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
