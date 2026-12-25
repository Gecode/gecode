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
#ifndef GECODE_MODEL_ACCESS_HPP
#define GECODE_MODEL_ACCESS_HPP

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

#include <memory>
#include <utility>

namespace Gecode::ModelDetail {

    /// The single friend of the public Model types: private construction and
    /// member access for the library and its tests. Not installed.
    struct Access {
        /// Private term types of the affine expression fast paths.
        using IntTerm = Model::IntExpr::Term;
#ifdef GECODE_HAS_FLOAT_VARS
        using FloatTerm = Model::FloatExpr::Term;
#endif

        /// Return a \a T built by one of its private constructors.
        template <class T, class... Args>
        static T
        make(Args&&... args) {
            return T(std::forward<Args>(args)...);
        }
        /// Return a heap \a T built by one of its private constructors.
        template <class T, class... Args>
        static std::unique_ptr<T>
        create(Args&&... args) {
            return std::unique_ptr<T>(new T(std::forward<Args>(args)...));
        }

        /// The store of a model or compiled model, null once consumed or empty.
        template <class T>
        static auto&
        store(T& x) noexcept {
            return x._store;
        }

        /// Compiled artifacts and spaces.
        template <class T>
        static auto&
        runtime(T& x) noexcept {
            return x._runtime;
        }
        template <class T>
        static auto&
        pass_mask(T& x) noexcept {
            return x._pass_mask;
        }
        template <class T>
        static auto&
        level(T& x) noexcept {
            return x._level;
        }
        template <class T>
        static auto&
        report(T& x) noexcept {
            return x._report;
        }

        /// Registered local passes and built-in pass settings of compile options.
        template <class T>
        static auto&
        passes(T& x) noexcept {
            return x._passes;
        }

        /// Lowered variables of a ModelSpace, one array per family, and
        /// whether it keeps only the retained ones.
        template <class T>
        static auto&
        variables(T& x) noexcept {
            return x._variables;
        }
        template <class T>
        static auto&
        retained_only(T& x) noexcept {
            return x._retained_only;
        }
        /// The objective variables of a ModelSpace, or null without any.
        template <class T>
        static auto&
        objective(T& x) noexcept {
            return x._objective;
        }
        /// The native integer open lists of a ModelSpace.
        template <class T>
        static auto&
        open_int_lists(T& x) noexcept {
            return x._open_int_lists;
        }
        /// The native Boolean open lists of a ModelSpace.
        template <class T>
        static auto&
        open_bool_lists(T& x) noexcept {
            return x._open_bool_lists;
        }
        /// The completion groups of a ModelSpace and their variables.
        template <class T>
        static auto&
        completion(T& x) noexcept {
            return x._completion;
        }
        template <class T>
        static auto&
        completion_variables(T& x) noexcept {
            return x._completion_variables;
        }

        /// Handle ranges and matrices.
        template <class T>
        static auto&
        origin(T& x) noexcept {
            return x._origin;
        }
        template <class T>
        static auto&
        first(T& x) noexcept {
            return x._first;
        }
        template <class T>
        static auto&
        stride(T& x) noexcept {
            return x._stride;
        }
        template <class T>
        static auto&
        columns(T& x) noexcept {
            return x._columns;
        }
        template <class T>
        static auto&
        rows(T& x) noexcept {
            return x._rows;
        }
        template <class T>
        static auto&
        record(T& x) noexcept {
            return x._record;
        }

        /// Expressions and relations.
        template <class T>
        static auto&
        id(T& x) noexcept {
            return x._id;
        }
        template <class T>
        static auto&
        node(T& x) noexcept {
            return x._node;
        }
        template <class T>
        static auto&
        terms(T& x) noexcept {
            return x._terms;
        }
        template <class T>
        static auto&
        spill(T& x) noexcept {
            return x._spill;
        }
        template <class T>
        static auto&
        constant(T& x) noexcept {
            return x._constant;
        }
        template <class T>
        static auto&
        size(T& x) noexcept {
            return x._size;
        }
        template <class T>
        static bool
        valid(const T& x) noexcept {
            return x._valid;
        }
        template <class T>
        static void
        set_valid(T& x, bool value) noexcept {
            x._valid = value;
        }
        static std::uint32_t
        magnitude(const Model::IntExpr& x) noexcept {
            return x._magnitude;
        }
        static void
        set_magnitude(Model::IntExpr& x, std::uint32_t value) noexcept {
            x._magnitude = value;
        }
        template <class T>
        static auto&
        left(T& x) noexcept {
            return x._left;
        }
        template <class T>
        static auto&
        right(T& x) noexcept {
            return x._right;
        }
        template <class T>
        static auto&
        relation(T& x) noexcept {
            return x._relation;
        }
        template <class T>
        static auto&
        scalar(T& x) noexcept {
            return x._scalar;
        }
        static const IntTerm&
        term(const Model::IntExpr& expression, std::size_t i) noexcept {
            return expression.term(i);
        }
        static void
        append(Model::IntExpr& expression, const IntTerm& term) {
            expression.append(term);
        }
#ifdef GECODE_HAS_FLOAT_VARS
        static const FloatTerm&
        term(const Model::FloatExpr& expression, std::size_t i) noexcept {
            return expression.term(i);
        }
        static void
        append(Model::FloatExpr& expression, const FloatTerm& term) {
            expression.append(term);
        }
#endif
        template <class Expr>
        static void
        detach(Expr& expression) {
            expression.detach();
        }
        template <class Expr>
        static bool
        compound(const Expr& expression) noexcept {
            return expression.compound();
        }

        /// Reification controls.
        template <class T>
        static auto&
        control(T& x) noexcept {
            return x._control;
        }
        template <class T>
        static auto&
        mode(T& x) noexcept {
            return x._mode;
        }
        template <class T>
        static auto&
        literal(T& x) noexcept {
            return x._literal;
        }

        /// Compiled readback groups and output.
        template <class T>
        static auto&
        readback_owner(T& x) noexcept {
            return x._readback_owner;
        }
        template <class T>
        static auto&
        readback_index(T& x) noexcept {
            return x._readback_index;
        }
        template <class T>
        static auto&
        format(T& x) noexcept {
            return x._format;
        }

        /// Callback and pass contexts.
        template <class T>
        static auto&
        context(T& x) noexcept {
            return x._context;
        }
        template <class T>
        static auto&
        space(T& x) noexcept {
            return x._space;
        }
        template <class T>
        static auto&
        dependencies(T& x) noexcept {
            return x._dependencies;
        }
        template <class T>
        static auto&
        owner(T& x) noexcept {
            return x._owner;
        }
        template <class T>
        static auto&
        lookup(T& x) noexcept {
            return x._lookup;
        }
        template <class T>
        static auto&
        random(T& x) noexcept {
            return x._random;
        }
        /// The ModelSpace of a callback context.
        template <class T>
        static auto&
        home(T& x) noexcept {
            return x._home;
        }
        template <class T>
        static auto&
        state(T& x) noexcept {
            return x._state;
        }
        template <class T>
        static auto&
        invocation(T& x) noexcept {
            return x._invocation;
        }
        template <class T>
        static auto&
        ordinal(T& x) noexcept {
            return x._ordinal;
        }
        template <class T>
        static auto&
        anchor(T& x) noexcept {
            return x._anchor;
        }
        template <class T>
        static auto&
        before(T& x) noexcept {
            return x._before;
        }
    };

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
