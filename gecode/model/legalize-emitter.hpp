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
#ifndef GECODE_MODEL_LEGALIZE_EMITTER_HPP
#define GECODE_MODEL_LEGALIZE_EMITTER_HPP

#include <gecode/model/compile-internal.hpp>
#include <gecode/model/legalize-internal.hpp>

#include <cassert>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <span>
#include <type_traits>

namespace Gecode::ModelDetail {

    /// Control index of a record without a control variable.
    inline constexpr std::uint32_t no_control = UINT32_MAX;

    /// Return the index of the next element appended to \a pool.
    template <class P>
    std::uint32_t
    next_index(const P& pool) noexcept {
        assert(pool.size() <= UINT32_MAX);
        return static_cast<std::uint32_t>(pool.size());
    }

    /**
     * Rebuilds the operation stream of a store for one legalizer and appends
     * records to the store in place. Only commit() replaces store data.
     * Appends may reallocate a pool, so read records by value.
     */
    class LegalizeEmitter {
    public:
        /// An emitter for \a s.
        explicit LegalizeEmitter(Store& s) noexcept : _store(s) {}
        LegalizeEmitter(const LegalizeEmitter&) = delete;
        LegalizeEmitter& operator=(const LegalizeEmitter&) = delete;

        /// Return the store that the emitter edits.
        Store&
        store() const noexcept {
            return _store;
        }

        /// Reserve exactly \a n operations in the rebuilt stream.
        void
        reserve_operations(std::size_t n) {
            _operations.reserve(n);
        }
        /// Append \a operation unchanged to the rebuilt stream.
        void
        keep(const Operation& operation) {
            _operations.push_back(operation);
        }
        /// Append \a operations unchanged to the rebuilt stream.
        void
        keep(std::span<const Operation> operations) {
            _operations.append(operations.begin(), operations.end());
        }
        /// Append the operation \a kind over record \a index with \a flags.
        void
        emit(std::uint32_t index, OperationKind kind, unsigned char flags = 0) {
            _operations.push_back({index, kind, flags});
        }
        /// Return the rebuilt stream so far.
        const Pool<Operation>&
        operations() const noexcept {
            return _operations;
        }

        /// Append a Boolean auxiliary over \a domain and return its index.
        std::uint32_t
        fresh_bool(const BoolDomain& domain = BoolDomain{0, 1}) {
            return append_auxiliary(_store.bool_domains, _store.bool_retained, domain);
        }
        /// Append an integer auxiliary over \a domain and return its index.
        std::uint32_t
        fresh_int(const IntDomain& domain) {
            return append_auxiliary(_store.int_domains, _store.int_retained, domain);
        }

        /// Append the linear sum(\a terms) \a relation \a right and return its index.
        std::uint32_t
        append_linear(std::span<const LinearTerm> terms, IntRelType relation, int right, unsigned char ipl) {
            const std::uint32_t first = next_index(_store.linear_terms);
            _store.linear_terms.append(terms.begin(), terms.end());
            const std::uint32_t index = next_index(_store.linears);
            _store.linears.push_back(
                {first, static_cast<std::uint32_t>(terms.size()), static_cast<unsigned char>(relation), ipl, right});
            return index;
        }
        std::uint32_t
        append_linear(std::initializer_list<LinearTerm> terms, IntRelType relation, int right, unsigned char ipl) {
            return append_linear(std::span<const LinearTerm>(terms.begin(), terms.size()), relation, right, ipl);
        }
        /// Append linear \a linear reified by \a control in \a mode; requires the core module.
        std::uint32_t
        append_reified(std::uint32_t linear, std::uint32_t control, ReifyMode mode) {
            Pool<ReifiedRecord>& reifications = _store.core->reifications;
            const std::uint32_t index = next_index(reifications);
            reifications.push_back({linear, control, static_cast<unsigned char>(mode), 0, {0, 0, 0, 0, 0, 0}});
            return index;
        }
        /// Append the Boolean linear sum(\a terms) \a relation \a right; requires the core module.
        std::uint32_t
        append_bool_linear(std::span<const BoolLinearTerm> terms, IntRelType relation, int right, unsigned char ipl) {
            CoreModule& core = *_store.core;
            const std::uint32_t first = next_index(core.bool_linear_terms);
            core.bool_linear_terms.append(terms.begin(), terms.end());
            const std::uint32_t index = next_index(core.bool_linears);
            core.bool_linears.push_back({first,
                                         static_cast<std::uint32_t>(terms.size()),
                                         0,
                                         static_cast<unsigned char>(relation),
                                         static_cast<unsigned char>(RM_EQV),
                                         0,
                                         ipl,
                                         0,
                                         0,
                                         {0, 0},
                                         right});
            return index;
        }
        std::uint32_t
        append_bool_linear(std::initializer_list<BoolLinearTerm> terms, IntRelType relation, int right,
                           unsigned char ipl) {
            return append_bool_linear(std::span<const BoolLinearTerm>(terms.begin(), terms.size()), relation, right,
                                      ipl);
        }
        /// Append the clause of \a positive or negated \a negative and return its index.
        std::uint32_t
        append_clause(std::initializer_list<std::uint32_t> positive, std::initializer_list<std::uint32_t> negative,
                      unsigned char ipl) {
            const std::uint32_t positive_first = next_index(_store.bool_variables);
            _store.bool_variables.append(positive.begin(), positive.end());
            const std::uint32_t negative_first = next_index(_store.bool_variables);
            _store.bool_variables.append(negative.begin(), negative.end());
            const std::uint32_t index = next_index(_store.clauses);
            _store.clauses.push_back({positive_first, negative_first, static_cast<std::uint32_t>(positive.size()),
                                      static_cast<std::uint32_t>(negative.size()), static_cast<unsigned char>(BOT_OR),
                                      1, ipl, 0, 0});
            return index;
        }

        /**
         * Append source[first, first + \a count) to \a target and return its
         * offset there. \a target may be \a source.
         */
        template <class T>
        static std::uint32_t
        copy_span(Pool<T>& target, const Pool<T>& source, std::uint64_t first, std::uint64_t count) {
            assert(valid_span(first, count, source.size()));
            return append_span(target, source, static_cast<std::size_t>(first), static_cast<std::size_t>(count));
        }

        /// Install the rebuilt operation stream.
        void
        commit() noexcept {
            assert(!_committed);
            _store.operations.swap(_operations);
            _committed = true;
        }
        /// Run \a install, which replaces rebuilt family pools, then install the stream.
        template <class Install>
        void
        commit(Install install) noexcept {
            static_assert(std::is_nothrow_invocable_v<Install&>, "commit installs without throwing");
            install();
            commit();
        }

    private:
        Store& _store;
        Pool<Operation> _operations;
        bool _committed = false;
    };

    /// Append operation \a kind over record \a index to the stream of \a out.
    inline void
    emit_operation(LegalizeEmitter& out, std::uint32_t index, OperationKind kind) {
        out.emit(index, kind);
        compilation_check();
    }

    /// Append \a operation, which may carry a remapped record index, to the stream of \a out.
    inline void
    keep_operation(LegalizeEmitter& out, const Operation& operation) {
        out.keep(operation);
        compilation_check();
    }

    /// Append a Boolean auxiliary over \a domain and return its index.
    inline std::uint32_t
    fresh_bool(LegalizeEmitter& out, const BoolDomain& domain = BoolDomain{0, 1}) {
        const std::uint32_t index = out.fresh_bool(domain);
        compilation_check();
        return index;
    }

    /// Append an integer auxiliary over \a domain and return its index.
    inline std::uint32_t
    fresh_int(LegalizeEmitter& out, const IntDomain& domain) {
        const std::uint32_t index = out.fresh_int(domain);
        compilation_check();
        return index;
    }

    /// Append the linear sum(\a terms) \a relation \a right and its operation.
    inline void
    emit_linear(LegalizeEmitter& out, std::span<const LinearTerm> terms, IntRelType relation, int right,
                unsigned char ipl) {
        out.emit(out.append_linear(terms, relation, right, ipl), OperationKind::Linear);
        compilation_check();
    }

    /// Append the linear sum(\a terms) \a relation \a right reified by
    /// \a control in \a mode, and its operation.
    inline void
    emit_reified(LegalizeEmitter& out, std::span<const LinearTerm> terms, IntRelType relation, int right,
                 unsigned char ipl, std::uint32_t control, ReifyMode mode) {
        const std::uint32_t linear = out.append_linear(terms, relation, right, ipl);
        out.emit(out.append_reified(linear, control, mode), OperationKind::Reified);
        compilation_check();
    }

    /// Append the clause of \a positive or negated \a negative and its operation.
    inline void
    emit_clause(LegalizeEmitter& out, std::initializer_list<std::uint32_t> positive,
                std::initializer_list<std::uint32_t> negative, unsigned char ipl) {
        out.emit(out.append_clause(positive, negative, ipl), OperationKind::Clause);
        compilation_check();
    }

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
