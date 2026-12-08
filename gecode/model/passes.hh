/*
 *  Main authors:
 *     The Gecode team
 *
 *  Copyright:
 *     The Gecode team, 2026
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
#ifndef GECODE_MODEL_PASSES_HH
#define GECODE_MODEL_PASSES_HH

#include <gecode/model/runtime.hh>

#include <iosfwd>
#include <optional>
#include <string>

namespace Gecode {

    /// An entry operation belonging to one compilation-pass invocation.
    /// \ingroup TaskModelModelPasses
    class ModelPassOperation {
        friend struct ModelDetail::Access;
        std::uint64_t _invocation = 0;
        std::size_t _ordinal = 0;
        ModelPassOperation(std::uint64_t invocation, std::size_t ordinal)
            : _invocation(invocation), _ordinal(ordinal) {}

    public:
        /// Construct a token that names no operation
        ModelPassOperation() = default;
    };

    /// Placement relative to a canonical built-in slot.
    /// \ingroup TaskModelModelPasses
    class GECODE_MODEL_EXPORT ModelPassPlacement {
        friend struct ModelDetail::Access;
        std::string _anchor;
        bool _before;
        ModelPassPlacement(std::string anchor, bool before) : _anchor(std::move(anchor)), _before(before) {}

    public:
        /// Place a pass before the built-in pass \a builtin_key
        static ModelPassPlacement before(const std::string& builtin_key);
        /// Place a pass after the built-in pass \a builtin_key
        static ModelPassPlacement after(const std::string& builtin_key);
    };

    /// The reification of a record, as a pass reads it.
    /// \ingroup TaskModelModelPasses
    struct ModelReification {
        /// The Boolean control, when a variable reifies the record.
        std::optional<std::uint32_t> control;
        /// The reification mode, RM_EQV when the record is not reified.
        ReifyMode mode = RM_EQV;
        /// The constant control, when a literal reifies the record.
        std::optional<bool> literal;
        /// Test whether the record is reified, by a variable or a literal.
        bool
        reified() const noexcept {
            return control || literal;
        }
    };

#ifdef GECODE_HAS_SET_VARS
    /// The declared domain of a set variable, as a pass reads it.
    /// \ingroup TaskModelModelPasses
    struct ModelSetDomain {
        /// \name Bounds
        //@{
        /// The greatest lower and least upper bound.
        IntSet glb, lub;
        //@}
        /// \name Cardinality
        //@{
        /// The cardinality bounds, clamped to the sizes of glb and lub.
        unsigned int card_min, card_max;
        //@}
    };
#endif

    /** Typed inspection and edits during one compile-time callback.
     * Views, spans and Expr adapters are borrowed for this invocation and stay valid
     * until the callback returns: replacement builders post into a separate
     * staging model, and edits are applied after the callback. Operation tokens
     * keep their entry membership until return. Structural acceptance does not
     * prove a rewrite's semantic equivalence.
     * \ingroup TaskModelModelPasses
     */
    class GECODE_MODEL_EXPORT ModelPassContext {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        ModelDetail::PassState* _state;
        explicit ModelPassContext(ModelDetail::PassState& state) : _state(&state) {}
        /// One element of a ModelPassRecords range.
        struct ViewEntry {
            const void* record;
            std::size_t index;
            ModelPassOperation operation;
        };
        /**
         * Return the element at \a position of the public view that \a view
         * names.
         * \exception ModelOutOfRange if \a position is not below the view size.
         */
        ViewEntry view_entry(unsigned char view, std::size_t position) const;

    public:
        /// Not copyable
        ModelPassContext(const ModelPassContext&) = delete;
        /// Not assignable
        ModelPassContext& operator=(const ModelPassContext&) = delete;
        /// The bounds of the integer variables, by local index.
        std::span<const ModelIntDomain> int_domains() const;
        /// The bounds of the Boolean variables, by local index.
        std::span<const ModelBoolDomain> bool_domains() const;
        /**
         * Return the domain of integer \a local_index: its bounds intersected
         * with every unconditional integer domain record over it in the entry
         * stream. A domain record (ModelTableKind::IntegerDomain) is
         * unconditional when it is not reified, or when it is reified by the
         * literal true with a mode other than RM_RIMP.
         * \exception ModelOutOfRange if \a local_index is out of range.
         */
        IntSet int_domain(std::uint32_t local_index) const;
#ifdef GECODE_HAS_SET_VARS
        /// The number of set variables.
        std::size_t set_var_count() const;
        /**
         * Return the declared domain of set \a local_index. Set domain
         * records over it do not restrict it.
         * \exception ModelOutOfRange if \a local_index is out of range.
         */
        ModelSetDomain set_domain(std::uint32_t local_index) const;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        /// The bounds of the float variables, by local index.
        std::span<const ModelFloatDomain> float_domains() const;
#endif
        /**
         * Call \a visit with the type and local index of each variable operand
         * of \a operation, once per stored occurrence. Custom actors, branching
         * objects and traces report their declared dependencies.
         * \exception ModelInvalidArgument for a foreign token, an expression,
         * a packing assignment or an open integer list.
         */
        void for_each_operand(ModelPassOperation operation,
                              const std::function<void(ModelVariableType, std::uint32_t)>& visit) const;
        /// \name Expressions for replacement builders
        //@{
        /**
         * \brief Return the variable at \a local_index, or the variable that
         * an authored handle names after earlier passes, as an expression
         */
        Model::IntExpr int_expr(std::uint32_t local_index) const;
        Model::IntExpr int_expr(IntRef) const;
        Model::IntExpr int_expr(IntAux) const;
        Model::BoolExpr bool_expr(std::uint32_t local_index) const;
        Model::BoolExpr bool_expr(BoolRef) const;
        Model::BoolExpr bool_expr(BoolAux) const;
#ifdef GECODE_HAS_SET_VARS
        Model::SetExpr set_expr(std::uint32_t local_index) const;
        Model::SetExpr set_expr(SetRef) const;
        Model::SetExpr set_expr(SetAux) const;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        Model::FloatExpr float_expr(std::uint32_t local_index) const;
        Model::FloatExpr float_expr(FloatRef) const;
        Model::FloatExpr float_expr(FloatAux) const;
#endif
        //@}
        /**
         * Erase an entry operation.
         * \exception ModelInvalidArgument for a branching, custom actor,
         * branching object, trace, packing assignment or open integer list,
         * whose order and declarations are kept.
         */
        void erase(ModelPassOperation);
        /**
         * Replace an entry operation by the operations that \a builder posts.
         *
         * The builder runs immediately on the staging model shared by this
         * invocation's replacements; it must not use this context. It may post
         * constraints and create auxiliaries. Retained variables, changed
         * retention, output, objective, search and variable-group declarations,
         * branchers, custom actors, and moving or replacing the model are
         * rejected with ModelInvalidArgument, as are the operations that
         * erase() rejects. A builder failure aborts the compilation even when
         * the callback catches it.
         */
        void replace(ModelPassOperation, const std::function<void(Model&)>& builder);
        /// Merge integer \a other_index into \a keep_index
        void alias_int(std::uint32_t keep_index, std::uint32_t other_index);
        /// \name Removing auxiliary variables
        //@{
        /// Remove the auxiliary variable at \a local_index
        void remove_int_aux(std::uint32_t local_index);
        void remove_bool_aux(std::uint32_t local_index);
#ifdef GECODE_HAS_SET_VARS
        void remove_set_aux(std::uint32_t local_index);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        void remove_float_aux(std::uint32_t local_index);
#endif
        //@}
        /// Run the built-in pass that this callback replaces
        void run_builtin();
    };

    /// One active entry operation of a record family.
    /// \ingroup TaskModelModelPasses
    template <class Record>
    struct ModelPassRecord {
        /// The accessor of the operation's record.
        Record record;
        /// The record index that the family's payload accessors take.
        std::size_t index;
        /// The token that ModelPassContext::erase and replace take.
        ModelPassOperation operation;
    };

    /**
     * Range over the active entry operations of one record family.
     *
     * A family's records(context) returns this range. It yields the entry
     * operations of the family in operation order, fixed when the context is
     * first inspected. The position of an element and its record index differ
     * in general. Elements are built on access and borrow the store, like
     * the other context views.
     *
     * Payload accessors of a family take a record index from this range and
     * throw ModelInvalidArgument for any other index.
     * \ingroup TaskModelModelPasses
     */
    template <class Record>
    class ModelPassRecords {
        friend struct ModelDetail::Access;
        const ModelPassContext* _context;
        unsigned char _view;
        std::size_t _size;
        ModelPassRecords(const ModelPassContext& context, unsigned char view, std::size_t size) noexcept
            : _context(&context), _view(view), _size(size) {}
        /// Return the element at \a position of \a view in \a context.
        static ModelPassRecord<Record>
        element(const ModelPassContext* context, unsigned char view, std::size_t position) {
            const ModelPassContext::ViewEntry entry = context->view_entry(view, position);
            return {Record(entry.record), entry.index, entry.operation};
        }

    public:
        /// Input iterator over the elements of a range.
        class const_iterator {
            const ModelPassContext* _context = nullptr;
            unsigned char _view = 0;
            std::size_t _position = 0;

        public:
            /// Iterator category
            using iterator_category = std::input_iterator_tag;
            /// Value type
            using value_type = ModelPassRecord<Record>;
            /// Difference type
            using difference_type = std::ptrdiff_t;
            /// Reference type: elements are returned by value
            using reference = ModelPassRecord<Record>;
            /// No pointer type: elements are returned by value
            using pointer = void;
            /// Construct a singular iterator
            const_iterator() = default;
            /// Construct an iterator; use begin() and end() instead
            const_iterator(const ModelPassContext* context, unsigned char view, std::size_t position) noexcept
                : _context(context), _view(view), _position(position) {}
            /// Return the element at the current position
            ModelPassRecord<Record>
            operator*() const {
                return element(_context, _view, _position);
            }
            /// Move to the next element
            const_iterator&
            operator++() noexcept {
                ++_position;
                return *this;
            }
            /// Move to the next element and return the previous position
            const_iterator
            operator++(int) noexcept {
                const_iterator old = *this;
                ++*this;
                return old;
            }
            /// Test whether two iterators are at the same position
            bool
            operator==(const const_iterator& other) const noexcept {
                return _context == other._context && _view == other._view && _position == other._position;
            }
        };
        /// Return the number of elements
        std::size_t
        size() const noexcept {
            return _size;
        }
        /// Test whether there are no elements
        bool
        empty() const noexcept {
            return _size == 0;
        }
        /**
         * Return the element at \a position.
         * \exception ModelOutOfRange if \a position is not below size().
         */
        ModelPassRecord<Record>
        operator[](std::size_t position) const {
            return element(_context, _view, position);
        }
        /// Return an iterator to the first element
        const_iterator
        begin() const noexcept {
            return {_context, _view, 0};
        }
        /// Return an iterator past the last element
        const_iterator
        end() const noexcept {
            return {_context, _view, _size};
        }
    };

    /// \addtogroup TaskModelModelPasses
    /// @{

    /// A local compilation pass
    using ModelRewritePass = std::function<void(ModelPassContext&)>;
    /// Register the local pass \a key at \a placement in \a options
    GECODE_MODEL_EXPORT void model_add_pass(ModelCompileOptions&, const std::string& key, ModelPassPlacement,
                                            ModelRewritePass);
    /// Replace the built-in or local pass \a target_key in \a options
    GECODE_MODEL_EXPORT void model_replace_pass(ModelCompileOptions&, const std::string& target_key, ModelRewritePass);

    /**
     * Write the model to \a out in the print() format just before and after
     * pass \a key. A dump splits the fused Basic passes at \a key, so
     * numbering may differ from an undumped compilation; solutions do not.
     * \a out must outlive every compilation with these options.
     * \exception ModelInvalidArgument if \a key is empty or names no step of
     * the selected pipeline (thrown when compiling).
     */
    GECODE_MODEL_EXPORT void model_dump_pass(ModelCompileOptions& options, const std::string& key, std::ostream& out);

    /**
     * Set the minimum clique arity that the built-in `distinct-clique` pass
     * replaces by one `distinct` (default 3). The setting only affects
     * compilations that select the pass.
     * \exception ModelInvalidArgument if \a size is less than 2.
     */
    GECODE_MODEL_EXPORT void model_set_distinct_clique_min_size(ModelCompileOptions&, unsigned int size);

    /**
     * \name Work caps of optional passes
     *
     * Each cap bounds extra optimization work. A pass that reaches a cap
     * rewrites less but keeps the solutions. The settings only affect
     * compilations that select the pass.
     */
    //@{
    /**
     * Set the most candidates that `auto-table` searches (default 256).
     * \exception ModelInvalidArgument if \a candidates is 0.
     */
    GECODE_MODEL_EXPORT void model_set_auto_table_candidate_limit(ModelCompileOptions&, unsigned int candidates);
    /**
     * Set the most search nodes of one `auto-table` candidate search
     * (default 100000).
     * \exception ModelInvalidArgument if \a nodes is 0.
     */
    GECODE_MODEL_EXPORT void model_set_auto_table_node_limit(ModelCompileOptions&, unsigned long long nodes);
    /**
     * Set the adjacency probes that `distinct-clique` spends per edge of a
     * component that is not a clique (default 16, at least 64 per component).
     * \exception ModelInvalidArgument if \a probes is 0.
     */
    GECODE_MODEL_EXPORT void model_set_distinct_clique_probe_factor(ModelCompileOptions&, unsigned int probes);
    /**
     * Set the most cover checks of `lifted-cumulative` (default 250000).
     * \exception ModelInvalidArgument if \a checks is 0.
     */
    GECODE_MODEL_EXPORT void model_set_lifted_cumulative_cover_check_limit(ModelCompileOptions&, unsigned int checks);
    /**
     * Set the most lifting proofs of `lifted-cumulative` (default 128).
     * \exception ModelInvalidArgument if \a proofs is 0.
     */
    GECODE_MODEL_EXPORT void model_set_lifted_cumulative_proof_limit(ModelCompileOptions&, unsigned int proofs);
    /**
     * Set the most states of one `lifted-cumulative` lifting proof
     * (default 2048).
     * \exception ModelInvalidArgument if \a states is 0.
     */
    GECODE_MODEL_EXPORT void model_set_lifted_cumulative_proof_state_limit(ModelCompileOptions&, unsigned int states);
    //@}
    /// @}
} // namespace Gecode

#endif

// STATISTICS: model-any
