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
#ifndef GECODE_MODEL_INTERNAL_HPP
#define GECODE_MODEL_INTERNAL_HPP

#include <gecode/model.hh>
#include <gecode/model/store.hpp>
#include <gecode/model/store-edit.hpp>
#include <gecode/model/identity.hpp>

#include <algorithm>
#include <cassert>
#include <limits>
#include <optional>
#include <span>
#include <string>
#include <utility>

namespace Gecode::ModelDetail {

    /// Releases expression operands iteratively, so that destroying a deep
    /// chain does not recurse once per link.
    struct ExpressionRelease {
        static void
        release(Model::IntExpr& expression) noexcept {
            release(Access::spill(expression));
        }
        static void
        release(Model::BoolExpr& expression) noexcept {
            release(Access::node(expression));
        }
#ifdef GECODE_HAS_SET_VARS
        static void
        release(Model::SetExpr& expression) noexcept {
            release(Access::node(expression));
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        static void
        release(Model::FloatExpr& expression) noexcept {
            release(Access::spill(expression));
        }
#endif
        template <class Expression>
        static void
        release(Pool<Expression>& expressions) noexcept {
            for (Expression& expression : expressions)
                release(expression);
        }
        template <class Owned>
        static void
        release(std::shared_ptr<Owned>& owner) noexcept {
            if (owner)
                release_owner(std::move(owner));
        }

    private:
        /// Drop \a owner, now or once the outermost release resumes.
        static void release_owner(std::shared_ptr<const void> owner) noexcept;
    };

    /// Base of the Boolean expression nodes; \a kind fixes the derived type,
    /// which make_shared destroys without a virtual destructor.
    struct BoolExpressionNode {
        enum class Kind : unsigned char {
            Not,
            And,
            Or,
            Xor,
            Equal,
            NotEqual,
            Imply,
            ReverseImply,
            IntRelation,
            IntDomain,
            Element,
#ifdef GECODE_HAS_FLOAT_VARS
            FloatRelation,
            FloatDomain,
            FloatRange,
#endif
#ifdef GECODE_HAS_SET_VARS
            SetRelation,
            SetDomain,
            SetMixed
#endif
        };
        const Kind kind;
        /// Return this node as \a Node, which must hold \a kind.
        template <class Node>
        const Node&
        as() const noexcept {
            assert(Node::holds(kind));
            return static_cast<const Node&>(*this);
        }

    protected:
        explicit BoolExpressionNode(Kind k) noexcept : kind(k) {}
    };

    struct BoolNotNode : BoolExpressionNode {
        Model::BoolExpr operand;
        explicit BoolNotNode(Model::BoolExpr x) : BoolExpressionNode(Kind::Not), operand(std::move(x)) {}
        ~BoolNotNode();
        static bool
        holds(Kind k) noexcept {
            return k == Kind::Not;
        }
    };
    /// A connective or comparison of two Boolean expressions.
    struct BoolBinaryNode : BoolExpressionNode {
        Model::BoolExpr left, right;
        BoolBinaryNode(Kind k, Model::BoolExpr l, Model::BoolExpr r)
            : BoolExpressionNode(k), left(std::move(l)), right(std::move(r)) {}
        ~BoolBinaryNode();
        static bool
        holds(Kind k) noexcept {
            return k >= Kind::And && k <= Kind::ReverseImply;
        }
    };
    /// The Boolean at position \a index of \a choices.
    struct BoolElementNode : BoolExpressionNode {
        Pool<Model::BoolExpr> choices;
        Model::IntExpr index;
        BoolElementNode(Pool<Model::BoolExpr> c, Model::IntExpr i)
            : BoolExpressionNode(Kind::Element), choices(std::move(c)), index(std::move(i)) {}
        ~BoolElementNode();
        static bool
        holds(Kind k) noexcept {
            return k == Kind::Element;
        }
    };
    struct BoolIntRelationNode : BoolExpressionNode {
        Model::IntRelation relation;
        explicit BoolIntRelationNode(Model::IntRelation r)
            : BoolExpressionNode(Kind::IntRelation), relation(std::move(r)) {}
        ~BoolIntRelationNode();
        static bool
        holds(Kind k) noexcept {
            return k == Kind::IntRelation;
        }
    };
    /// Whether \a integer takes a value in \a domain.
    struct BoolIntDomainNode : BoolExpressionNode {
        Model::IntExpr integer;
        IntSet domain;
        BoolIntDomainNode(Model::IntExpr x, IntSet d)
            : BoolExpressionNode(Kind::IntDomain), integer(std::move(x)), domain(std::move(d)) {}
        ~BoolIntDomainNode();
        static bool
        holds(Kind k) noexcept {
            return k == Kind::IntDomain;
        }
    };
#ifdef GECODE_HAS_FLOAT_VARS
    struct BoolFloatRelationNode : BoolExpressionNode {
        Model::FloatRelation relation;
        explicit BoolFloatRelationNode(Model::FloatRelation r)
            : BoolExpressionNode(Kind::FloatRelation), relation(std::move(r)) {}
        ~BoolFloatRelationNode();
        static bool
        holds(Kind k) noexcept {
            return k == Kind::FloatRelation;
        }
    };
    /// Whether \a floating takes a value in the interval \a value.
    struct BoolFloatDomainNode : BoolExpressionNode {
        Model::FloatExpr floating;
        FloatVal value;
        BoolFloatDomainNode(Model::FloatExpr x, const FloatVal& v)
            : BoolExpressionNode(Kind::FloatDomain), floating(std::move(x)), value(v) {}
        ~BoolFloatDomainNode();
        static bool
        holds(Kind k) noexcept {
            return k == Kind::FloatDomain;
        }
    };
    /// Whether \a floating takes a value between \a min and \a max.
    struct BoolFloatRangeNode : BoolExpressionNode {
        Model::FloatExpr floating;
        FloatNum min, max;
        BoolFloatRangeNode(Model::FloatExpr x, FloatNum l, FloatNum u)
            : BoolExpressionNode(Kind::FloatRange), floating(std::move(x)), min(l), max(u) {}
        ~BoolFloatRangeNode();
        static bool
        holds(Kind k) noexcept {
            return k == Kind::FloatRange;
        }
    };
#endif
#ifdef GECODE_HAS_SET_VARS
    struct BoolSetRelationNode : BoolExpressionNode {
        Model::SetRelation relation;
        explicit BoolSetRelationNode(Model::SetRelation r)
            : BoolExpressionNode(Kind::SetRelation), relation(std::move(r)) {}
        ~BoolSetRelationNode();
        static bool
        holds(Kind k) noexcept {
            return k == Kind::SetRelation;
        }
    };
    /// Whether \a set stands in \a relation to the constant \a domain.
    struct BoolSetDomainNode : BoolExpressionNode {
        Model::SetExpr set;
        SetRelType relation;
        IntSet domain;
        BoolSetDomainNode(Model::SetExpr x, SetRelType r, IntSet d)
            : BoolExpressionNode(Kind::SetDomain), set(std::move(x)), relation(r), domain(std::move(d)) {}
        ~BoolSetDomainNode();
        static bool
        holds(Kind k) noexcept {
            return k == Kind::SetDomain;
        }
    };
    /// Whether \a set stands in \a relation to the integer \a integer.
    struct BoolSetMixedNode : BoolExpressionNode {
        Model::SetExpr set;
        IntRelType relation;
        Model::IntExpr integer;
        BoolSetMixedNode(Model::SetExpr x, IntRelType r, Model::IntExpr y)
            : BoolExpressionNode(Kind::SetMixed), set(std::move(x)), relation(r), integer(std::move(y)) {}
        ~BoolSetMixedNode();
        static bool
        holds(Kind k) noexcept {
            return k == Kind::SetMixed;
        }
    };
#endif

    struct BoolExpressionBuilder {
        static Model::BoolExpr negation(Model::BoolExpr);
        static Model::BoolExpr binary(BoolExpressionNode::Kind, Model::BoolExpr, Model::BoolExpr);
        static Model::BoolExpr relation(const Model::IntRelation&);
        static Model::BoolExpr domain(Model::IntExpr, const IntSet&);
        static Model::BoolExpr element(Pool<Model::BoolExpr>, Model::IntExpr);
#ifdef GECODE_HAS_FLOAT_VARS
        static Model::BoolExpr float_relation(const Model::FloatRelation&);
        static Model::BoolExpr float_domain(Model::FloatExpr, const FloatVal&);
        static Model::BoolExpr float_range(Model::FloatExpr, FloatNum, FloatNum);
#endif
#ifdef GECODE_HAS_SET_VARS
        static Model::BoolExpr set_relation(const Model::SetRelation&);
        static Model::BoolExpr set_domain(Model::SetExpr, SetRelType, const IntSet&);
        static Model::BoolExpr set_mixed(Model::SetExpr, IntRelType, Model::IntExpr);
#endif
        /// Return an expression owning a new \a Node built from \a args.
        template <class Node, class... Args>
        static Model::BoolExpr
        make(Args&&... args) {
            return Access::make<Model::BoolExpr>(std::make_shared<const Node>(std::forward<Args>(args)...));
        }
    };

    // Long affine terms and compound content share IntExpr's existing spill slot.
    struct IntExpressionNode {
        enum class Kind : unsigned char {
            Sum,
            Times,
            Div,
            Mod,
            Abs,
            Min,
            Max,
            Sqr,
            Sqrt,
            Pow,
            NRoot,
            IntElement,
            ConstantElement,
            Ite,
#ifdef GECODE_HAS_SET_VARS
            SetCardinality,
            SetMin,
            SetMax
#endif
        };
        Kind kind;
        Pool<Model::IntExpr> inputs;
        Pool<int> values;
        Pool<int> weights;
        Model::BoolExpr condition;
        int parameter;
#ifdef GECODE_HAS_SET_VARS
        Model::SetExpr set;
#endif
        IntExpressionNode(Kind k, Pool<Model::IntExpr> i, Pool<int> v, Pool<int> w, Model::BoolExpr c, int p)
            : kind(k), inputs(std::move(i)), values(std::move(v)), weights(std::move(w)), condition(std::move(c)),
              parameter(p) {}
        IntExpressionNode(const IntExpressionNode&) = default;
        IntExpressionNode& operator=(const IntExpressionNode&) = delete;
        ~IntExpressionNode();
    };
    struct IntExpressionStorage {
        Pool<Access::IntTerm> terms;
        std::shared_ptr<const IntExpressionNode> node;
    };
    struct IntExpressionBuilder {
        static Model::IntExpr make(IntExpressionNode::Kind, Pool<Model::IntExpr>, Pool<int> = {}, int = 0,
                                   Model::BoolExpr = {});
        static Model::IntExpr sum(Pool<Model::IntExpr>, Pool<int>);
#ifdef GECODE_HAS_SET_VARS
        static Model::IntExpr set_result(IntExpressionNode::Kind, Model::SetExpr);
#endif
    };
    /// The expression nodes already validated, keyed by node address.
    using ExpressionNodeSet = PointerMap<void, bool>;
    struct IntExpressionRecorder {
        static void validate(const Store&, const Model::IntExpr&, const char*, ExpressionNodeSet&);
        /// Validate an expression that legalization materializes, with its constant.
        static void validate_materialized(const Store&, const Model::IntExpr&, const char*, ExpressionNodeSet&);
        static std::uint64_t append(Store&, IntExpressionRecord, bool, const char*);
        static Model::IntAux materialize(Model&, Model::IntExpr, IntPropLevel);
        static void relation(Model&, const Model::IntRelation&, const Model::Reify*, IntPropLevel);
    };
    /// Lower deferred integer, Boolean, float and set expressions and a
    /// pending expression objective to typed records.
    struct ExpressionLegalizer {
        static void legalize(Model&);
    };

    struct BoolExpressionRecorder {
        static void validate(const Store&, const Model::BoolExpr&, const char*, ExpressionNodeSet&);
        static Model::BoolAux record(Model&, Model::BoolExpr, const Model::Reify*, BoolExpressionUse, IntPropLevel,
                                     const char*);
    };

#ifdef GECODE_HAS_SET_VARS
    struct SetExpressionNode {
        enum class Kind : unsigned char {
            Constant,
            Singleton,
            Complement,
            Intersection,
            Union,
            DisjointUnion,
            Difference
        };
        Kind kind;
        Model::SetExpr left, right;
        Model::IntExpr integer;
        IntSet constant;
        SetExpressionNode(Kind k, Model::SetExpr l, Model::SetExpr r, Model::IntExpr i, IntSet c)
            : kind(k), left(std::move(l)), right(std::move(r)), integer(std::move(i)), constant(std::move(c)) {}
        SetExpressionNode(const SetExpressionNode&) = default;
        SetExpressionNode& operator=(const SetExpressionNode&) = delete;
        ~SetExpressionNode();
    };
    struct SetExpressionBuilder {
        static Model::SetExpr constant(const IntSet&);
        static Model::SetExpr singleton(Model::IntExpr);
        static Model::SetExpr unary(SetExpressionNode::Kind, Model::SetExpr);
        static Model::SetExpr binary(SetExpressionNode::Kind, Model::SetExpr, Model::SetExpr);
    };
    struct SetExpressionRecorder {
        static void validate(const Store&, const Model::SetExpr&, const char*, ExpressionNodeSet&);
        static Model::SetAux record(Model&, SetExpressionRecord, const Model::Reify*, const char*);
        static void relation(Model&, const Model::SetRelation&, const Model::Reify*, IntPropLevel);
        static Model::SetAux materialize(Model&, Model::SetExpr, IntPropLevel);
    };
    // The post_set_* helpers serve legalization only, so their diagnostics
    // name Model::compile.
    void post_set_singleton(Model&, IntRef, SetRef);
    void post_set_algebra(Model&, SetRef, SetOpType, SetRef, SetRef);
    void post_set_extremum(Model&, SetRef, IntRef, bool minimum);
    void post_set_domain(Model&, SetRef, SetRelType, const IntSet&, BoolRef);
    void post_set_mixed(Model&, SetRef, IntRelType, IntRef, BoolRef);
#endif

    struct NormalizedIntTerm {
        std::uint64_t id;
        std::uint32_t variable;
        int coefficient;
        bool boolean;
    };

    struct NormalizedIntExpr {
        Pool<NormalizedIntTerm> terms;
        std::int64_t constant;
    };

    // Two-word signed accumulator for exact cancellation before native checks.
    struct WideSum {
        std::uint64_t low;
        std::int64_t high;
        explicit WideSum(std::int64_t value = 0) noexcept
            : low(static_cast<std::uint64_t>(value)), high(value < 0 ? -1 : 0) {}
        void
        add(std::int64_t value) noexcept {
            const std::uint64_t before = low;
            low += static_cast<std::uint64_t>(value);
            high += (value < 0 ? -1 : 0) + (low < before ? 1 : 0);
        }
        void
        subtract(std::int64_t value) noexcept {
            const std::uint64_t operand = static_cast<std::uint64_t>(value);
            const std::uint64_t before = low;
            low -= operand;
            high -= (value < 0 ? -1 : 0) + (before < operand ? 1 : 0);
        }
        bool
        fits_int64() const noexcept {
            // A negative value has high == -1 and low holding its two's-complement
            // bits, so it fits when low is at least the bit pattern of INT64_MIN.
            constexpr auto max_low = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::max());
            constexpr auto min_low = static_cast<std::uint64_t>(std::numeric_limits<std::int64_t>::min());
            return (high == 0 && low <= max_low) || (high == -1 && low >= min_low);
        }
        std::int64_t
        value() const noexcept {
            if (high == 0)
                return static_cast<std::int64_t>(low);
            const std::uint64_t magnitude = ~low + 1;
            return magnitude == (static_cast<std::uint64_t>(1) << 63) ? std::numeric_limits<std::int64_t>::min()
                                                                      : -static_cast<std::int64_t>(magnitude);
        }
        bool
        within(int minimum, int maximum) const noexcept {
            return fits_int64() && value() >= minimum && value() <= maximum;
        }
        /// Return the value clamped to the integer limits, as Int::Linear::estimate does.
        int
        clamped() const noexcept {
            if (!fits_int64())
                return high < 0 ? Int::Limits::min : Int::Limits::max;
            return static_cast<int>(std::clamp<std::int64_t>(value(), Int::Limits::min, Int::Limits::max));
        }
    };

    /// Return \a a times \a b, throwing ModelLimitExceeded at \a location on overflow.
    inline std::int64_t
    checked_multiply(std::int64_t a, std::int64_t b, const char* location) {
        std::int64_t result;
#if defined(__GNUC__) || defined(__clang__)
        if (__builtin_mul_overflow(a, b, &result))
            throw ModelLimitExceeded(std::string(location) + ": integer overflow");
#else
        if (b != 0 && ((a > 0 && b > 0 && a > std::numeric_limits<std::int64_t>::max() / b) ||
                       (a > 0 && b < 0 && b < std::numeric_limits<std::int64_t>::min() / a) ||
                       (a < 0 && b > 0 && a < std::numeric_limits<std::int64_t>::min() / b) ||
                       (a < 0 && b < 0 && a < std::numeric_limits<std::int64_t>::max() / b)))
            throw ModelLimitExceeded(std::string(location) + ": integer overflow");
        result = a * b;
#endif
        return result;
    }

    /// Return \a a plus \a b, throwing ModelLimitExceeded at \a location on overflow.
    inline std::int64_t
    checked_add(std::int64_t a, std::int64_t b, const char* location) {
        if ((b > 0 && a > std::numeric_limits<std::int64_t>::max() - b) ||
            (b < 0 && a < std::numeric_limits<std::int64_t>::min() - b))
            throw ModelLimitExceeded(std::string(location) + ": integer overflow");
        return a + b;
    }

    /// The saturation value of IntExpr magnitudes, Int::Limits::max + 1.
    constexpr std::uint32_t magnitude_limit = static_cast<std::uint32_t>(Int::Limits::max) + 1;

    /// Return max(1, |\a value|), saturated at magnitude_limit.
    inline std::uint32_t
    saturated_magnitude(std::int64_t value) noexcept {
        const std::uint64_t absolute =
            value < 0 ? std::uint64_t{0} - static_cast<std::uint64_t>(value) : static_cast<std::uint64_t>(value);
        return static_cast<std::uint32_t>(std::clamp<std::uint64_t>(absolute, 1, magnitude_limit));
    }

    /// Return the magnitude of \a factor times an expression of \a magnitude.
    inline std::uint32_t
    scaled_magnitude(int factor, std::uint32_t magnitude) noexcept {
        if (factor == 0)
            return 1;
        const std::uint64_t absolute = saturated_magnitude(factor);
        return static_cast<std::uint32_t>(std::min<std::uint64_t>(absolute * magnitude, magnitude_limit));
    }

    /// Whether a checked linear also defines a fresh result variable.
    enum class LinearResult : unsigned char { None, Fresh };

    /// Throw unless the linear of \a left minus \a right (or \a result)
    /// posts as MiniModel would at \a where.
    void check_native_linear(const Store& store, const Model::IntExpr& left, const Model::IntExpr* right,
                             LinearResult result, const char* where);

    /**
     * Throw ModelLimitExceeded at \a where when MiniModel's fill would
     * reject an intermediate coefficient of \a left or \a right.
     */
    void check_magnitude(const Model::IntExpr& left, const Model::IntExpr* right, const char* where);

    struct IntNormalizer {
        static NormalizedIntExpr normalize(const Store& store, const Model::IntExpr& left, const Model::IntExpr* right,
                                           const char* where);
    };

    /// Give each Boolean term of \a expression an auxiliary integer view.
    void append_bool_views(StoreEdit& edit, Store& s, NormalizedIntExpr& expression);

    /// An integer operand that is either a variable or a constant.
    struct IntOperand {
        std::uint64_t id; ///< The variable identity, zero for a constant
        int value;        ///< The constant, zero for a variable
        bool constant;
    };

    // Variable-only posting boundaries use this checked extraction.
    struct IntIdentity {
        static IntRef
        from_id(std::uint64_t id) noexcept {
            return Access::make<IntRef>(id);
        }
        /// The first term of \a expression, read inline on hot posting paths.
        static const Access::IntTerm&
        first_term(const Model::IntExpr& expression) noexcept {
            return Access::spill(expression) ? Access::spill(expression)->terms[0] : Access::terms(expression)[0];
        }
        /// Whether \a expression is one unit integer term without a constant.
        /// The term's id may still be default or foreign.
        static bool
        is_plain(const Model::IntExpr& expression) noexcept {
            return Access::valid(expression) && Access::size(expression) == 1 && Access::constant(expression) == 0 &&
                   !first_term(expression).boolean && first_term(expression).coefficient == 1;
        }
        /// Whether every entry of \a expressions is plain.
        static bool
        all_plain(const Model::IntExprArgs& expressions) noexcept {
            for (const Model::IntExpr& expression : expressions)
                if (!is_plain(expression))
                    return false;
            return true;
        }
        static IntRef
        require(Model::IntExpr expression, const char* where, bool suggest_materialization = false) {
            if (!Access::valid(expression))
                throw Int::ArgumentSizeMismatch(where);
            if (Access::size(expression) == 1 && Access::term(expression, 0).id == 0)
                throw ModelInvalidHandle(std::string(where) +
                                         ": invalid integer operand; supply an initialized IntRef or IntAux");
            if (!is_plain(expression))
                throw ModelInvalidArgument(
                    std::string(where) + ": integer operand requires an IntRef or IntAux identity" +
                    (suggest_materialization ? "; use expr(model, expression) first"
                                             : "; constants and compound expressions are rejected"));
            return from_id(Access::term(expression, 0).id);
        }
        static Pool<IntRef>
        require(const Model::IntExprArgs& expressions, const char* where) {
            Pool<IntRef> variables;
            variables.reserve(static_cast<std::size_t>(expressions.size()));
            for (const Model::IntExpr& expression : expressions)
                variables.push_back(require(expression, where));
            return variables;
        }
        /// Return the handle of a plain \a expression. A default id is returned
        /// unchanged, so recorder validation reports it as for IntRef.
        static IntRef
        extract(const Model::IntExpr& expression, const char* where) {
            if (!is_plain(expression))
                (void)require(expression, where); // throws the precise rejection
            return from_id(first_term(expression).id);
        }
        /// Return the handles of plain \a expressions, as extract does.
        static Pool<IntRef>
        extract(const Model::IntExprArgs& expressions, const char* where) {
            Pool<IntRef> variables;
            variables.reserve(static_cast<std::size_t>(expressions.size()));
            for (const Model::IntExpr& expression : expressions)
                variables.push_back(extract(expression, where));
            return variables;
        }
        /// Return a variable handle, as extract does, or a checked constant.
        static IntOperand
        operand(const Model::IntExpr& expression, const char* where) {
            if (Access::valid(expression) && Access::size(expression) == 0 && !Access::compound(expression)) {
                const long long value = Access::constant(expression);
                Int::Limits::check(value, where);
                return {0, static_cast<int>(value), true};
            }
            return {extract(expression, where).id(), 0, false};
        }
    };

    struct BoolIdentity {
        static BoolRef
        require(Model::BoolExpr expression, const char* where, bool suggest_materialization = false) {
            if (Access::node(expression))
                throw ModelInvalidArgument(std::string(where) +
                                           ": compound Boolean operand requires a BoolRef or BoolAux identity" +
                                           (suggest_materialization ? "; use expr(model, expression) first" : ""));
            if (expression.id() == 0)
                throw ModelInvalidHandle(std::string(where) +
                                         ": invalid Boolean operand; supply an initialized BoolRef or BoolAux");
            return Access::make<BoolRef>(expression.id());
        }
        static Pool<BoolRef>
        require(const Model::BoolExprArgs& expressions, const char* where) {
            Pool<BoolRef> variables;
            variables.reserve(static_cast<std::size_t>(expressions.size()));
            for (const Model::BoolExpr& expression : expressions)
                variables.push_back(require(expression, where));
            return variables;
        }
        /// Return the handle of a non-compound \a expression. A default id is
        /// returned unchanged, so recorder validation reports it as for BoolRef.
        static BoolRef
        extract(const Model::BoolExpr& expression, const char* where) {
            if (Access::node(expression))
                throw ModelInvalidArgument(std::string(where) +
                                           ": compound Boolean operand requires a BoolRef or BoolAux identity");
            return Access::make<BoolRef>(expression.id());
        }
        /// Return the handles of non-compound \a expressions, as extract does.
        static Pool<BoolRef>
        extract(const Model::BoolExprArgs& expressions, const char* where) {
            Pool<BoolRef> variables;
            variables.reserve(static_cast<std::size_t>(expressions.size()));
            for (const Model::BoolExpr& expression : expressions)
                variables.push_back(extract(expression, where));
            return variables;
        }
    };

#ifdef GECODE_HAS_FLOAT_VARS
    struct FloatExpressionNode {
        enum class Kind : unsigned char {
            Sum,
            Times,
            Div,
            Abs,
            Min,
            Max,
            Sqr,
            Sqrt,
            Pow,
            NRoot,
#ifdef GECODE_HAS_MPFR
            Exp,
            Log,
            ASin,
            Sin,
            ACos,
            Cos,
            ATan,
            Tan,
#endif
        };
        Kind kind;
        Pool<Model::FloatExpr> inputs;
        Pool<FloatVal> weights;
        int parameter;
        bool array;
        FloatExpressionNode(Kind k, Pool<Model::FloatExpr> i, Pool<FloatVal> w, int p, bool a)
            : kind(k), inputs(std::move(i)), weights(std::move(w)), parameter(p), array(a) {}
        FloatExpressionNode(const FloatExpressionNode&) = default;
        FloatExpressionNode& operator=(const FloatExpressionNode&) = delete;
        ~FloatExpressionNode();
    };
    struct FloatExpressionStorage {
        Pool<Access::FloatTerm> terms;
        std::shared_ptr<const FloatExpressionNode> node;
    };
    struct FloatExpressionBuilder {
        static Model::FloatExpr make(FloatExpressionNode::Kind, Pool<Model::FloatExpr>, int = 0, bool = false);
        static Model::FloatExpr sum(Pool<Model::FloatExpr>, Pool<FloatVal>);
    };
    struct FloatExpressionRecorder {
        static void validate(const Store&, const Model::FloatExpr&, const char*, ExpressionNodeSet&);
        static std::uint64_t append(Store&, FloatExpressionRecord, bool, const char*);
        static Model::FloatAux materialize(Model&, Model::FloatExpr);
        static void relation(Model&, const Model::FloatRelation&, const Model::Reify*);
    };
    struct FloatPiecewiseRecorder {
        static void record(Model&, const Model::FloatExpr&, const Model::FloatExpr&, const FloatValArgs&,
                           const FloatValArgs&, const FloatValArgs*, const FloatValArgs*, FloatPiecewiseKind,
                           const char*);
    };
    struct FloatNeuralRecorder {
        static void record(Model&, const Model::FloatExprArgs&, const IntArgs&, const Model::FloatExprArgs&,
                           const IntArgs&, const FloatValArgs&, const FloatValArgs&, const IntArgs&, const IntArgs&,
                           ModelNeuronType, int, int);
    };
    /// Post that \a result holds when the variable lies in the interval.
    void post_float_domain(Model&, const Model::FloatExpr&, BoolRef, const FloatVal&);
    /// Post that \a result holds when the variable lies in [min,max].
    void post_float_domain(Model&, const Model::FloatExpr&, BoolRef, FloatNum, FloatNum);
    struct FloatIdentity {
        static std::uint64_t
        require(Model::FloatExpr expression, const char* where, bool suggest_materialization = false,
                const char* operand_suffix = "") {
            if (!Access::valid(expression))
                throw Float::ArgumentSizeMismatch(where);
            if (!Access::compound(expression) && Access::size(expression) == 1 && Access::term(expression, 0).id == 0)
                throw ModelInvalidHandle(std::string(where) + operand_suffix +
                                         ": invalid float operand; supply an initialized FloatRef or FloatAux");
            if (Access::size(expression) != 1 || Access::compound(expression) ||
                !(Access::constant(expression) == FloatVal(0.0)) ||
                !(Access::term(expression, 0).coefficient == FloatVal(1.0)) || Access::term(expression, 0).id == 0)
                throw ModelInvalidArgument(
                    std::string(where) + operand_suffix + ": float operand requires a FloatRef or FloatAux identity" +
                    (suggest_materialization ? "; use expr(model, expression) first"
                                             : "; constants and compound expressions are rejected"));
            return Access::term(expression, 0).id;
        }
    };
#endif

#ifdef GECODE_HAS_SET_VARS
    struct SetIdentity {
        static SetRef
        from_id(std::uint64_t id) {
            return Access::make<SetRef>(id);
        }
        static SetRef
        require(Model::SetExpr expression, const char* where, bool suggest_materialization = false) {
            if (Access::node(expression))
                throw ModelInvalidArgument(std::string(where) + ": set operand requires a SetRef or SetAux identity" +
                                           (suggest_materialization
                                                ? "; use expr(model, expression) first"
                                                : "; constants and compound expressions are rejected"));
            if (expression.id() == 0)
                throw ModelInvalidHandle(std::string(where) +
                                         ": invalid set operand; supply an initialized SetRef or SetAux");
            return Access::make<SetRef>(expression.id());
        }
        /// Return the handle of a non-compound \a expression. A default id is
        /// returned unchanged, so recorder validation reports it as for SetRef.
        static SetRef
        extract(const Model::SetExpr& expression, const char* where) {
            if (Access::node(expression))
                (void)require(expression, where); // throws the precise rejection
            return from_id(expression.id());
        }
        /// Return the handles of non-compound \a expressions, as extract does.
        static Pool<SetRef>
        extract(const Model::SetExprArgs& expressions, const char* where) {
            Pool<SetRef> variables;
            variables.reserve(static_cast<std::size_t>(expressions.size()));
            for (const Model::SetExpr& expression : expressions)
                variables.push_back(extract(expression, where));
            return variables;
        }
    };
#endif

    /// The values and presences of optional entries as parallel arrays.
    template <class Value>
    struct ParallelPresence {
        Pool<Value> values;
        Pool<BoolRef> presences;
    };
    /// Split optional entries \a x as the family's extract does for each
    /// value and BoolIdentity::extract does for each presence.
    template <class Identity, class Value, class Entries>
    ParallelPresence<Value>
    split_optional(const Entries& x, const char* where) {
        ParallelPresence<Value> result;
        result.values.reserve(static_cast<std::size_t>(x.size()));
        result.presences.reserve(static_cast<std::size_t>(x.size()));
        for (const auto& entry : x) {
            result.values.push_back(Identity::extract(entry.value, where));
            result.presences.push_back(BoolIdentity::extract(entry.present, where));
        }
        return result;
    }
    inline ParallelPresence<IntRef>
    parallel_presence(const Model::OptionalIntExprArgs& x, const char* where) {
        return split_optional<IntIdentity, IntRef>(x, where);
    }
    inline ParallelPresence<BoolRef>
    parallel_presence(const Model::OptionalBoolExprArgs& x, const char* where) {
        return split_optional<BoolIdentity, BoolRef>(x, where);
    }
#ifdef GECODE_HAS_SET_VARS
    inline ParallelPresence<SetRef>
    parallel_presence(const Model::OptionalSetExprArgs& x, const char* where) {
        return split_optional<SetIdentity, SetRef>(x, where);
    }
#endif

    /// One encoded selector: its native selection code and the state it keeps.
    struct EncodedSelector {
        unsigned char selection = 0;
        BranchStateKind state_kind = BranchStateKind::None;
        double decay = 1.0;
        Rnd random;
    };

    /// The variable selectors of a tiebreak that native posting uses, in order.
    struct EncodedVarBranch {
        EncodedSelector selectors[max_tiebreak_selectors];
        unsigned char count = 0;
    };

    /// Which selector of a tiebreak may use last-conflict selection.
    enum class LastConflictSupport : unsigned char {
        /// The first, as native branch() allows.
        First,
        /// None, as native assign(), LDSB and open lists.
        None
    };

    /// The selector encoders name the public operation \a where in errors.
    EncodedVarBranch encode_int_var_branch(const TieBreak<IntVarBranch>&, LastConflictSupport, const char* where);
    EncodedSelector encode_int_val_branch(const IntValBranch&, const char* where);
    EncodedVarBranch encode_bool_var_branch(const TieBreak<BoolVarBranch>&, LastConflictSupport, const char* where);
    EncodedSelector encode_bool_val_branch(const BoolValBranch&, const char* where);
    /// Throw UnsupportedLastConflict if \a variables use last-conflict
    /// selection with \a values trying all values, as natively.
    void check_last_conflict_values(const TieBreak<IntVarBranch>& variables, const IntValBranch& values,
                                    const char* where);

    /// The merit of a selector reading declared object \a record of \a origin.
    struct DeclaredMerit {
        /// \name The declaration
        //@{
        /// The origin and record of the declaration
        std::uint32_t origin, record;
        //@}
        /// The kind of the declared object
        BranchObjectKind kind;
        /// Whether to divide by the domain size
        bool by_size;
        /// Return the merit reading the declaration of \a h.
        template <class Object>
        static DeclaredMerit
        make(ModelBranchObject<Object> h, bool by_size) noexcept {
            return {h._origin, h._record, kind_of<Object>(), by_size};
        }
        /// Return the merit of \a x at position \a i in \a home
        double operator()(const Space& home, IntVar x, int i) const;
        /// Return the merit of \a x at position \a i in \a home
        double operator()(const Space& home, BoolVar x, int i) const;

    private:
        template <class Object>
        static constexpr BranchObjectKind
        kind_of() noexcept {
            if constexpr (std::is_same_v<Object, IntAFC>)
                return BranchObjectKind::IntAFC;
            else if constexpr (std::is_same_v<Object, BoolAFC>)
                return BranchObjectKind::BoolAFC;
            else if constexpr (std::is_same_v<Object, IntAction>)
                return BranchObjectKind::IntAction;
            else if constexpr (std::is_same_v<Object, BoolAction>)
                return BranchObjectKind::BoolAction;
            else if constexpr (std::is_same_v<Object, IntCHB>)
                return BranchObjectKind::IntCHB;
            else
                return BranchObjectKind::BoolCHB;
        }
    };

    /// Throw ModelInvalidHandle unless each declared object read by the first
    /// \a count selectors of \a branches is declared in \a s.
    template <class VarBranch>
    void
    validate_declared_merits(const Records& s, const TieBreak<VarBranch>& branches, unsigned int count,
                             const char* where) {
        const VarBranch* selectors[] = {&branches.a, &branches.b, &branches.c, &branches.d};
        for (unsigned int i = 0; i < count && i < max_tiebreak_selectors; i++) {
            const auto merit = selectors[i]->merit();
            const DeclaredMerit* declared = merit.template target<DeclaredMerit>();
            if (declared == nullptr)
                continue;
            if (!s.custom || declared->record >= s.custom->branch_objects.size() ||
                s.custom->branch_objects[declared->record].origin != declared->origin ||
                s.custom->branch_objects[declared->record].kind != declared->kind)
                throw ModelInvalidHandle(std::string(where) + ": invalid or unrelated branching object declaration");
        }
    }

    /// Throw ModelInvalidArgument unless the action or CHB object that the
    /// validated \a merit reads by position is declared over \a variables.
    inline void
    validate_merit_variables(const Records& s, const DeclaredMerit* merit, std::span<const std::uint32_t> variables,
                             const char* where) {
        if (merit == nullptr || merit->kind == BranchObjectKind::IntAFC || merit->kind == BranchObjectKind::BoolAFC)
            return;
        const BranchObjectRecord& r = s.custom->branch_objects[merit->record];
        const Pool<std::uint32_t>& declared =
            is_bool_branch_object(r.kind) ? s.custom->bool_dependencies : s.custom->int_dependencies;
        if (!std::ranges::equal(variables, std::span<const std::uint32_t>(declared.data() + r.first, r.count)))
            throw ModelInvalidArgument(std::string(where) +
                                       ": action or CHB selection over other variables than its declaration");
    }

    /// Validate, as above, the merits of the first \a count selectors of \a branches.
    template <class VarBranch>
    void
    validate_merit_variables(const Records& s, const TieBreak<VarBranch>& branches, unsigned int count,
                             std::span<const std::uint32_t> variables, const char* where) {
        const VarBranch* selectors[] = {&branches.a, &branches.b, &branches.c, &branches.d};
        for (unsigned int i = 0; i < count && i < max_tiebreak_selectors; i++) {
            const auto merit = selectors[i]->merit();
            validate_merit_variables(s, merit.template target<DeclaredMerit>(), variables, where);
        }
    }

    /// A validated per-root branch plan that lowering posts during root(plan);
    /// its groups index compiled variables.
    struct ConfiguredBranchPlan {
        std::span<const ModelVariableGroup> groups;
        const ModelBranchPlan& selectors;
    };

    Store& construction_store_slow(std::unique_ptr<Store>&, const char*);
    const Store& construction_store_slow(const std::unique_ptr<Store>&, const char*);
    void construction_validate_slow(const Store&, ModelVariableType, std::uint64_t, const char*);

    /// Return the construction store or diagnose a consumed model.
    forceinline Store&
    construction_store(std::unique_ptr<Store>& store, const char* location) {
        return store ? *store : construction_store_slow(store, location);
    }
    /// Return the construction store or diagnose a consumed model.
    forceinline const Store&
    construction_store(const std::unique_ptr<Store>& store, const char* location) {
        return store ? *store : construction_store_slow(store, location);
    }
    /// Validate a handle of family \a F against the construction store.
    template <class F>
    forceinline void
    construction_validate(const Store& store, std::uint64_t id, const char* location) {
        const std::uint32_t origin = handle_origin(id);
        const std::uint32_t index = handle_index(id);
        if ((id == 0) || (origin != store.origin) || (index < store.origin_first[family_index<F>()]) ||
            (index >= F::count(store)))
            construction_validate_slow(store, F::type, id, location);
    }
#ifdef GECODE_HAS_SET_VARS
    // Set domain offsets address a flat pool of paired range endpoints.
    inline std::size_t
    checked_set_bound_growth(std::size_t stored, std::size_t glb_ranges, std::size_t lub_ranges, std::size_t count,
                             const char* where) {
        const std::size_t limit = std::numeric_limits<std::uint32_t>::max();
        if (stored > limit || glb_ranges > limit / 2 || lub_ranges > limit / 2 - glb_ranges)
            throw ModelLimitExceeded(std::string(where) + ": set bound index exhausted");
        const std::size_t endpoints = 2 * (glb_ranges + lub_ranges);
        if (endpoints && count > (limit - stored) / endpoints)
            throw ModelLimitExceeded(std::string(where) + ": set bound index exhausted");
        return endpoints * count;
    }
#endif

    struct ElementRecorder {
        static void one_dimensional(Model&, ModelElementPayloadKind, const IntArgs*, std::span<const std::uint64_t>,
                                    IntRef selector, int offset, std::uint64_t result, bool bool_result, IntPropLevel,
                                    bool result_constant = false);
        static void two_dimensional(Model&, ModelElementPayloadKind, const IntArgs*, std::span<const std::uint64_t>,
                                    IntRef column, int column_offset, unsigned int width, IntRef row, int row_offset,
                                    unsigned int height, std::uint64_t result, bool bool_result, IntPropLevel);
    };

    struct TableRecorder {
        static void record(Model&, ModelDetail::TableOpcode, ModelTableKind, std::span<const std::uint64_t>,
                           std::span<const std::uint64_t>, const TupleSet*, std::uint64_t, const Model::Reify*,
                           IntPropLevel, const char* where);
        static void domain(Model&, ModelDetail::TableOpcode, IntRef, const IntSet&, const Model::Reify*, IntPropLevel,
                           const char* where);
        /// Append, within \a edit, unconditional records restricting the \a n
        /// integers from index \a first to the nonempty \a domain.
        static void append_domains(StoreEdit& edit, Store& s, std::uint32_t first, std::size_t n, const IntSet& domain);
    };

    struct BoolIntRecorder {
        static void record(Model&, BoolIntOpcode, std::uint64_t boolean, std::uint64_t integer, unsigned char operands,
                           IntPropLevel);
    };
    struct ArrayChannelRecorder {
        /// Record channel(x,xoff,y,yoff) over the integer arrays \a x and \a y.
        static void record(Model&, std::span<const IntRef> x, int xoff, std::span<const IntRef> y, int yoff,
                           IntPropLevel);
    };
    struct BoolRelationRecorder {
        static void record(Model&, BoolRelationOpcode, std::uint64_t left, std::uint64_t right, std::uint64_t control,
                           unsigned char terminals, ReifyMode, IntPropLevel);
    };

    struct BoolLinearRecorder {
        static void record(Model&, const IntArgs&, std::span<const BoolRef>, IntRelType, int, IntRef, bool, BoolRef,
                           unsigned char, unsigned char, bool, IntPropLevel);
        /// Append, within \a edit of \a s, \a record over the validated
        /// \a terms with its operation; append sets its first and count.
        static void append(StoreEdit& edit, Store& s, std::span<const BoolLinearTerm> terms, BoolLinearRecord record);
    };

    struct BoolLogicRecorder {
        static void connective(Model&, BoolConnectiveOpcode, std::uint64_t left, std::uint64_t right,
                               std::uint64_t result, unsigned char terminals, IntPropLevel);
        static void clause(Model&, RawBoolClauseOpcode, std::span<const std::uint64_t> positive,
                           std::span<const unsigned char> positive_literals, std::span<const std::uint64_t> negative,
                           std::span<const unsigned char> negative_literals, std::uint64_t control,
                           unsigned char control_literal, IntPropLevel);
    };

    struct BoolAggregateRecorder {
        static void record(Model&, std::span<const BoolRef>, std::uint64_t, unsigned char, BoolAggregateOpcode,
                           IntPropLevel);
    };

    struct IntArithmeticRecorder {
        static void record(Model&, ModelIntArithmeticOpcode, const std::uint64_t operands[3], unsigned char terminals,
                           IntPropLevel, const char* where);
        static void record(Model&, ModelIntArithmeticOpcode, const Model::IntExpr expressions[3], IntPropLevel,
                           const char* where);
    };

    struct ExtremaRecorder {
        static void record(Model&, ModelExtremaOpcode, ModelExtremaKind, std::span<const std::uint64_t> variables,
                           std::span<const std::uint64_t> presences, std::uint64_t result, std::uint64_t selector,
                           int offset, bool tiebreak, IntPropLevel, const char* where);
    };

    struct FlowRecorder {
        static void record(Model&, const IntArgs&, const IntArgs&, const IntArgs&, const IntArgs*,
                           std::span<const IntRef>, const IntRef*, IntPropLevel);
    };
#ifdef GECODE_HAS_FLOAT_VARS
    struct FloatBranchRecorder {
        static void record(Model&, const Model::FloatExprArgs&, const TieBreak<FloatVarBranch>&, const FloatValBranch&,
                           FloatBranchFilter, FloatVarValPrint, bool completion, const char* where);
    };
#endif
#ifdef GECODE_HAS_SET_VARS
    struct SetBranchRecorder {
        static void record(Model&, const Model::SetExprArgs&, const TieBreak<SetVarBranch>&, const SetValBranch&,
                           SetBranchFilter, SetVarValPrint, bool completion, const ModelSymmetries* symmetries,
                           const char* where);
    };
#endif

    struct CustomCallback {
        const std::string name;

        explicit CustomCallback(std::string name0) : name(std::move(name0)) {}
        virtual ~CustomCallback() = default;
        // Each callback overrides the post of its operation kind, and posting
        // stores propagator callbacks only in CustomPropagator operations and
        // brancher callbacks only in CustomBrancher operations.
        virtual void
        post(ModelPropagatorContext&) const {
            GECODE_NEVER;
        }
        virtual void
        post(ModelBrancherContext&) const {
            GECODE_NEVER;
        }
    };

    // FlatZinc completion also needs witnesses created by graph legalization.
    struct GraphAuxiliaryCallback final : CustomCallback {
        const std::function<void(ModelBrancherContext&, std::size_t, std::size_t)> callback;
        const std::size_t int_count;
        const std::size_t bool_count;

        GraphAuxiliaryCallback(std::string name,
                               std::function<void(ModelBrancherContext&, std::size_t, std::size_t)> callback0,
                               std::size_t int_count0, std::size_t bool_count0)
            : CustomCallback(std::move(name)), callback(std::move(callback0)), int_count(int_count0),
              bool_count(bool_count0) {}
        void
        post(ModelBrancherContext& context) const override {
            callback(context, int_count, bool_count);
        }
    };

    struct OutputCallback {
        const std::string name;
        const ModelOutputCallback callback;

        OutputCallback(std::string name0, ModelOutputCallback callback0)
            : name(std::move(name0)), callback(std::move(callback0)) {}
    };

    /// Return the lower or \a upper bound of \a objective over \a domains,
    /// clamped to the integer limits.
    int objective_bound(const ObjectiveRecord& objective, const Pool<IntDomain>& domains, bool upper);

    /// Return \a count as a native controlled-count width, rejecting counts
    /// above INT_MAX.
    inline int
    count_global_width(std::uint32_t count) {
        if (count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("Model::compile: controlled count has too many variables");
        return static_cast<int>(count);
    }

    void compilation_check();
    /// Return a model origin that no other store or pass invocation uses.
    std::uint32_t fresh_origin();
    std::uint32_t cumulative_variable_width(const CumulativeSchedulingRecord&);
    /// Whether a cumulative record of \a kind has a presence per task.
    inline bool
    has_task_presences(CumulativeSchedulingKind kind) noexcept {
        switch (kind) {
        case CumulativeSchedulingKind::OptionalCumulative:
        case CumulativeSchedulingKind::OptionalCumulatives:
        case CumulativeSchedulingKind::OptionalFlexibleUnary:
            return true;
        case CumulativeSchedulingKind::Cumulative:
        case CumulativeSchedulingKind::Cumulatives:
        case CumulativeSchedulingKind::FixedCumulative:
        case CumulativeSchedulingKind::FixedCumulatives:
        case CumulativeSchedulingKind::FlexibleUnary:
            return false;
        }
        return false;
    }
    std::uint32_t cumulative_value_width(const CumulativeSchedulingRecord&);
    /// Whether cumulative record \a r has explicit end variables.
    inline bool
    has_explicit_ends(const CumulativeSchedulingRecord& r) noexcept {
        return (r.flags & CumulativeSchedulingFlag::explicit_ends) != 0;
    }
    /// Whether cumulative record \a r has native typed tasks.
    inline bool
    has_task_types(const CumulativeSchedulingRecord& r) noexcept {
        return (r.flags & CumulativeSchedulingFlag::task_types) != 0;
    }
    /// Whether the capacity of cumulative record \a r is the index of an
    /// integer variable rather than a constant.
    inline bool
    has_capacity_variable(const CumulativeSchedulingRecord& r) noexcept {
        return r.kind == CumulativeSchedulingKind::Cumulative ||
               (r.kind == CumulativeSchedulingKind::OptionalCumulative && (has_explicit_ends(r) || has_task_types(r)));
    }
    bool rectangle_kind(PackingKind) noexcept;
    std::uint32_t packing_variable_width(const PackingRecord&);
    std::uint32_t packing_value_width(const PackingRecord&);
    std::uint32_t packing_presence_width(const PackingRecord&);
    /// Combine \a value into \a hash.
    inline std::size_t
    mix_hash(std::size_t hash, std::size_t value) noexcept {
        return hash ^ (value + static_cast<std::size_t>(0x9e3779b9U) + (hash << 6) + (hash >> 2));
    }
    void legalize_reification(Store&);
    /// Lower Bool2Int records to channels, adding to \a views the integers
    /// that lowering posts as views of their Booleans.
    void legalize_bool2int(Store&, Pool<Bool2IntView>& views);
    void legalize_boolean(Store&);
    void regular_to_dfa(Store&);
    void legalize_integer_arithmetic(Store&);
    void legalize_count_globals(Store&);
    /// Whether count-matches record \a r leaves the integer limits and so
    /// needs count-matches-legalization.
    bool count_matches_needs_rewrite(const Store& s, const CountGlobalRecord& r);
    void legalize_count_matches(Store&);
    void legalize_set_globals(Store&);
    void legalize_network_flows(Store&);
#ifdef GECODE_HAS_FLOAT_VARS
    void legalize_float_piecewise(Store&);
    void legalize_float_neural(Store&);
#endif
    void legalize_span_scheduling(Store&);
    /// Whether \a record is a FlexibleUnary or OptionalFlexibleUnary whose
    /// ends derive from its starts and durations, which
    /// flexible-unary-legalization rewrites. Records with explicit ends
    /// lower directly.
    bool is_derived_end_unary(const CumulativeSchedulingRecord& record);
    void legalize_flexible_unary(Store&);
    void legalize_optional_cumulatives(Store&);
    bool needs_compact_cumulative(const SchedulingModule&, const CumulativeSchedulingRecord&, const Pool<IntDomain>&);
    void legalize_compact_cumulative(Store&);
    void legalize_packing(Store&);
    void legalize_array_updates(Store&);
    void legalize_static_symmetry(Store&);
    void legalize_sort_by(Store&);

    forceinline bool
    is_graph_generated(const Operation& operation) noexcept {
        return (operation.flags & OperationFlag::graph_generated) != 0;
    }
    forceinline void
    mark_graph_generated(Operation& operation) noexcept {
        operation.flags |= OperationFlag::graph_generated;
    }
    forceinline void
    clear_graph_generated(Operation& operation) noexcept {
        operation.flags &= static_cast<unsigned char>(~OperationFlag::graph_generated);
    }
    struct ModelLegalizer {
        static void graphs(std::unique_ptr<Store>&);
    };

    /// Record \a callback as a custom operation of \a kind over the
    /// validated \a dependencies of \a s; \a location names diagnostics.
    void record_custom(Store& s, const ModelDependencies& dependencies, std::shared_ptr<const CustomCallback> callback,
                       OperationKind kind, const char* location);

    struct BasicStageOptions {
        bool normalization = false;
        bool aliasing = false;
        bool liveness = false;
        bool cse = false;
    };
    struct BasicStageResult {
        std::unique_ptr<HandleMap::LocalMap> mapping;
        ModelCompileReport report;
    };

    /// Work caps of the auto-table pass.
    struct AutoTableSettings {
        /// Most candidates that discovery admits.
        std::uint32_t candidates = 256;
        /// Most search nodes of one candidate enumeration.
        unsigned long long nodes = 100000;
    };
    /// Settings of the distinct-clique pass (see passes.hh).
    struct DistinctCliqueSettings {
        /// Minimum clique arity that the pass replaces.
        std::uint32_t min_size = 3;
        /// Adjacency probes per edge of an incomplete component.
        std::uint32_t probes_per_edge = 16;
    };
    /// Work caps of the lifted-cumulative pass.
    struct LiftedCumulativeSettings {
        /// Cover checks in the whole pass.
        std::uint32_t cover_checks = 250000;
        /// Lifting proofs in the whole pass.
        std::uint32_t proofs = 128;
        /// States one lifting proof admits.
        std::uint32_t proof_states = 2048;
    };

    /// Optimization passes, each named by its registry key and implemented
    /// in its own source under gecode/model/optimize/.
    struct ModelOptimizer {
        static void auto_table(std::unique_ptr<Store>&, CompileDiagnostics&, const AutoTableSettings&,
                               const HandleMap* = nullptr);
        static void implication_chain(Store&, const HandleMap* = nullptr);
        /// Fused normalization, \a aliasing, \a liveness and \a cse. The
        /// Bool2Int \a views, when given, follow the remapped variables.
        static void basic(Store&, HandleMap&, ModelCompileReport&, Pool<Bool2IntView>* views, bool aliasing,
                          bool liveness, bool cse);
        static BasicStageResult basic_stage(Store&, BasicStageOptions, Pool<Bool2IntView>* views,
                                            const HandleMap* previous = nullptr);
        static void distinct_clique(Store&, CompileDiagnostics&, const DistinctCliqueSettings&);
        static void lifted_cumulative(Store&, CompileDiagnostics&, const LiftedCumulativeSettings&);
        /// Return the tuple sets, DFAs and constant arrays that lowering
        /// posts for \a s, or null when \a s has none.
        static ValuePtr<LoweringPayloads> lowering_preparation(const Store& s);
    };

    /**
     * Whether \a operation is a rewrite barrier: custom callbacks, ordered
     * packing consumers and open-list operations observe posting order, so
     * rewrites never move or merge operations across them.
     */
    inline bool
    is_rewrite_barrier(const SchedulingModule* scheduling, const Operation& operation) {
        switch (operation.kind) {
        case OperationKind::CustomPropagator:
        case OperationKind::CustomBrancher:
        case OperationKind::PackingAssign:
        case OperationKind::OpenIntList:
        case OperationKind::Trace:
            return true;
        case OperationKind::Packing:
            return scheduling->packing.records[operation.index].kind == PackingKind::Multidimensional;
        default:
            return false;
        }
    }
    /// Whether \a operation of \a s is a rewrite barrier.
    inline bool
    is_rewrite_barrier(const Store& s, const Operation& operation) {
        return is_rewrite_barrier(s.scheduling.get(), operation);
    }

    /// Append source[first,first+count) to \a target; return its offset there.
    template <class T>
    std::uint32_t
    append_span(Pool<T>& target, const Pool<T>& source, std::size_t first, std::size_t count) {
        const auto offset = static_cast<std::uint32_t>(target.size());
        target.append(source.begin() + first, source.begin() + first + count);
        return offset;
    }
} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
