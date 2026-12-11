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
#include <gecode/model.hh>
#include <gecode/model/store.hpp>
#include <gecode/model/model-internal.hpp>
#include <gecode/model/expression-walk.hpp>
#include <gecode/model/legalize-emitter.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>
#include <stdexcept>
#include <utility>

namespace Gecode::ModelDetail {

    /// The uses of each compound node within the expressions of a record.
    using NodeUses = PointerMap<void, int>;

    /**
     * Add to \a uses one use of \a root and, when \a root is first reached,
     * one use of each compound operand below it per edge into it.
     */
    static void
    count_uses(ExpressionOperand root, NodeUses& uses) {
        if (root.node() == nullptr)
            return;
        Region region;
        Support::DynamicStack<ExpressionOperand, Region> pending(region);
        pending.push(root);
        while (!pending.empty()) {
            const ExpressionOperand operand = pending.pop();
            if (int* count = uses.find(operand.node())) {
                ++*count;
                continue;
            }
            uses.insert(operand.node(), 1);
            for_each_operand(operand, OperandView::Structural, [&](ExpressionOperand child) { pending.push(child); });
        }
    }

    /// A Boolean operand of a connective, negated or not.
    struct SignedOperand {
        const Model::BoolExpr* expression;
        bool negated;
        /**
         * Whether the operand, or a negation removed above it, is shared,
         * so that the operand is lowered once to a Boolean and not inlined.
         */
        bool shared = false;
    };
    using SignedOperands = Support::DynamicStack<SignedOperand, Region>;

    /**
     * Return the n-ary connective, BOT_AND or BOT_OR, that the unshared
     * conjunction, disjunction or implication \a operand forms in negation
     * normal form, or nothing for another operand. \a operand has no outer
     * negation.
     */
    static std::optional<BoolOpType>
    connective_operation(SignedOperand operand) noexcept {
        const BoolExpressionNode* node = Access::node(*operand.expression).get();
        if (node == nullptr || operand.shared)
            return std::nullopt;
        using Kind = BoolExpressionNode::Kind;
        switch (node->kind) {
        case Kind::And:
            return operand.negated ? BOT_OR : BOT_AND;
        case Kind::Or:
        case Kind::Imply:
        case Kind::ReverseImply:
            return operand.negated ? BOT_AND : BOT_OR;
        default:
            return std::nullopt;
        }
    }

    /// Push the operands of the unshared connective \a operand onto \a pending, so that they pop in order.
    static void
    push_connective_operands(SignedOperands& pending, SignedOperand operand) {
        const auto& node = Access::node(*operand.expression)->as<BoolBinaryNode>();
        using Kind = BoolExpressionNode::Kind;
        pending.push({&node.right, node.kind == Kind::ReverseImply ? !operand.negated : operand.negated, false});
        pending.push({&node.left, node.kind == Kind::Imply ? !operand.negated : operand.negated, false});
    }

    /**
     * Return the integer relation that the negated unshared \a operand is,
     * whose complement lowers it, or null for another operand.
     */
    static const BoolIntRelationNode*
    complemented_relation_node(SignedOperand operand) noexcept {
        const BoolExpressionNode* node = Access::node(*operand.expression).get();
        if (node == nullptr || !operand.negated || operand.shared ||
            node->kind != BoolExpressionNode::Kind::IntRelation)
            return nullptr;
        return &node->as<BoolIntRelationNode>();
    }

    /// Return \a operand as an equivalence or nonequivalence, or null.
    static const BoolBinaryNode*
    equivalence_node(SignedOperand operand) noexcept {
        const BoolExpressionNode* node = Access::node(*operand.expression).get();
        if (node == nullptr)
            return nullptr;
        using Kind = BoolExpressionNode::Kind;
        switch (node->kind) {
        case Kind::Xor:
        case Kind::Equal:
        case Kind::NotEqual:
            return &node->as<BoolBinaryNode>();
        default:
            return nullptr;
        }
    }

    /// Return \a literals as an argument array.
    static Model::BoolExprArgs
    arguments(const Pool<Model::BoolRef>& literals) {
        Model::BoolExprArgs result(arg_size(literals.size()));
        for (int i = 0; i < result.size(); i++)
            result[i] = literals[static_cast<std::size_t>(i)];
        return result;
    }

    /// The literals of an n-ary conjunction or disjunction.
    struct ConnectiveLiterals {
        BoolOpType operation;
        Pool<Model::BoolRef> positive;
        Pool<Model::BoolRef> negative;
        /**
         * Whether a Boolean occurs with both signs, which makes a
         * disjunction true and a conjunction false.
         */
        bool complementary = false;
    };

    /// The sign of a literal.
    enum class Sign { Positive, Negative };

    /**
     * The signs with which the Booleans occur in one literal set, indexed
     * by the local index of each Boolean. Each set gets a new stamp, so
     * starting a set clears the marks of the previous one in constant time.
     */
    class LiteralSigns {
        struct Stamps {
            std::uint32_t positive = 0;
            std::uint32_t negative = 0;
        };
        Pool<Stamps> _stamps;
        std::uint32_t _set = 0;

        std::uint32_t&
        stamp(const Model::BoolRef& literal, Sign sign) {
            const std::uint32_t index = handle_index(literal.id());
            if (index >= _stamps.size())
                _stamps.resize(static_cast<std::size_t>(index) + 1);
            Stamps& stamps = _stamps[index];
            return sign == Sign::Positive ? stamps.positive : stamps.negative;
        }

    public:
        /// Start a new literal set without marks.
        void
        start() noexcept {
            if (++_set != 0)
                return;
            for (Stamps& stamps : _stamps)
                stamps = {};
            _set = 1;
        }
        /// Mark that \a literal occurs with \a sign, and return whether it did already.
        bool
        mark(const Model::BoolRef& literal, Sign sign) {
            std::uint32_t& marked = stamp(literal, sign);
            const bool repeated = marked == _set;
            marked = _set;
            return repeated;
        }
        /// Whether \a literal occurs with \a sign.
        bool
        occurs(const Model::BoolRef& literal, Sign sign) {
            return stamp(literal, sign) == _set;
        }
    };

#ifdef GECODE_HAS_SET_VARS
    /**
     * Return the relation r for which native rel(x, r, s) states \a relation
     * between {x} and s, with {x} on the left when \a singleton_left, for
     * the relations of set expressions. Native rel(x, r, s) states s r {x}
     * for the lexicographic orders, so they have none.
     */
    static std::optional<SetRelType>
    member_relation(SetRelType relation, bool singleton_left) noexcept {
        switch (relation) {
        case SRT_SUB:
            return singleton_left ? SRT_SUB : SRT_SUP;
        case SRT_SUP:
            return singleton_left ? SRT_SUP : SRT_SUB;
        case SRT_EQ:
        case SRT_NQ:
        case SRT_DISJOINT:
            return relation;
        default:
            return std::nullopt;
        }
    }

    /// Bounds on the cardinality of a set.
    struct CardinalityBounds {
        unsigned int min, max;
    };

    /**
     * Return the bounds that the cardinality of a set meets exactly when it
     * is in \a relation to \a c, or nothing for IRT_NQ and for an empty range.
     */
    static std::optional<CardinalityBounds>
    cardinality_bounds(IntRelType relation, std::int64_t c) noexcept {
        std::int64_t min = 0, max = Set::Limits::card;
        switch (relation) {
        case IRT_EQ:
            min = max = c;
            break;
        case IRT_LQ:
            max = c;
            break;
        case IRT_LT:
            max = c - 1;
            break;
        case IRT_GQ:
            min = c;
            break;
        case IRT_GR:
            min = c + 1;
            break;
        default:
            return std::nullopt;
        }
        min = std::max<std::int64_t>(min, 0);
        max = std::min<std::int64_t>(max, Set::Limits::card);
        if (min > max)
            return std::nullopt;
        return CardinalityBounds{static_cast<unsigned int>(min), static_cast<unsigned int>(max)};
    }
#endif

    struct ExpressionLowering {
        Model& model;
        ModelExprPropLevels levels;
        PointerMap<IntExpressionNode, Model::IntExpr> integers;
        PointerMap<BoolExpressionNode, Model::BoolRef> booleans;
        /**
         * The uses of the compound nodes of the record being lowered. A
         * connective inlines only the Boolean operands counted once here.
         */
        NodeUses uses;
        /// The signs in the literal set of the connective being lowered.
        LiteralSigns signs;
#ifdef GECODE_HAS_FLOAT_VARS
        PointerMap<FloatExpressionNode, Model::FloatExpr> floats;
#endif
#ifdef GECODE_HAS_SET_VARS
        PointerMap<SetExpressionNode, SetRef> sets;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        /// The bounds of float nodes, valid until a variable domain narrows.
        PointerMap<FloatExpressionNode, FloatVal> bounds_memo;
#endif
        /// The recursion depth of the walk over expression nodes.
        unsigned depth = 0;

        /**
         * Forget the nodes lowered for an earlier record. Each map frees only
         * the slots it grew since the last reset, and an unused map costs
         * nothing.
         */
        void
        clear() {
            integers = {};
            booleans = {};
            uses = {};
#ifdef GECODE_HAS_FLOAT_VARS
            floats = {};
            bounds_memo = {};
#endif
#ifdef GECODE_HAS_SET_VARS
            sets = {};
#endif
        }

        /// Map \a node to \a value in \a memo unless it is mapped already.
        template <class Node, class Value>
        static void
        remember(PointerMap<Node, Value>& memo, const Node* node, const Value& value) {
            if (memo.find(node) == nullptr)
                memo.insert(node, value);
        }

        /// Whether the compound \a operand is already lowered.
        bool
        lowered(ExpressionOperand operand) {
            switch (operand.family) {
            case ExpressionFamily::Integer:
                return integers.find(static_cast<const IntExpressionNode*>(operand.node())) != nullptr;
            case ExpressionFamily::Boolean:
                return booleans.find(static_cast<const BoolExpressionNode*>(operand.node())) != nullptr;
#ifdef GECODE_HAS_SET_VARS
            case ExpressionFamily::Set:
                return sets.find(static_cast<const SetExpressionNode*>(operand.node())) != nullptr;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            case ExpressionFamily::Float:
                return floats.find(static_cast<const FloatExpressionNode*>(operand.node())) != nullptr;
#endif
            default:
                GECODE_NEVER;
                return false;
            }
        }

        /// Lower the expression \a operand.
        void
        lower(ExpressionOperand operand) {
            switch (operand.family) {
            case ExpressionFamily::Integer:
                (void)integer(operand.integer());
                break;
            case ExpressionFamily::Boolean:
                (void)boolean(operand.boolean());
                break;
#ifdef GECODE_HAS_SET_VARS
            case ExpressionFamily::Set:
                (void)set(operand.set());
                break;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            case ExpressionFamily::Float:
                (void)floating(operand.floating());
                break;
#endif
            default:
                GECODE_NEVER;
            }
        }

        /// At the recursion limit, lower the operands below the compound
        /// \a operand iteratively.
        void
        lower_deep_operands(ExpressionOperand operand) {
            if (depth < expression_recursion_limit)
                return;
            DepthReset reset(depth);
            // A sum is lowered with the linear that uses it, so only walk through it.
            PointerMap<IntExpressionNode, bool> sums;
            post_order_operands(
                operand, OperandView::Lowered,
                [&](ExpressionOperand child) { return lowered(child) || walked_sum(sums, child); },
                [&](ExpressionOperand child) { finish_deep_operand(sums, child); });
        }

        /// Whether \a operand is a sum in \a sums.
        static bool
        walked_sum(PointerMap<IntExpressionNode, bool>& sums, ExpressionOperand operand) {
            if (operand.family != ExpressionFamily::Integer)
                return false;
            const IntExpressionNode* node = sum_node(operand.integer());
            return node != nullptr && sums.find(node) != nullptr;
        }

        /// Add \a operand to \a sums when it is a sum, and otherwise lower it.
        void
        finish_deep_operand(PointerMap<IntExpressionNode, bool>& sums, ExpressionOperand operand) {
            const IntExpressionNode* node =
                operand.family == ExpressionFamily::Integer ? sum_node(operand.integer()) : nullptr;
            if (node != nullptr)
                sums.insert(node, true);
            else
                lower(operand);
        }

        Model::IntExpr
        integer(const Model::IntExpr& value, std::uint64_t desired = 0) {
            Model::IntExpr target(IntIdentity::from_id(desired));
            if (!Access::compound(value)) {
                if (!desired)
                    return value;
                rel(model, value == target, levels);
                return target;
            }
            const auto* node = Access::spill(value)->node.get();
            if (const Model::IntExpr* found = integers.find(node)) {
                if (!desired)
                    return *found;
                rel(model, *found == target, levels);
                return target;
            }
            lower_deep_operands(ExpressionOperand(value));
            DepthScope scope(depth);
            using Kind = IntExpressionNode::Kind;
            if (node->kind == Kind::Sum) {
                Model::IntExpr flat = flat_linear(value, nullptr);
                if (desired) {
                    rel(model, flat == target, levels);
                    flat = target;
                }
                remember(integers, node, flat);
                return flat;
            }
            const Model::IntExpr result =
                desired ? target : Model::IntExpr(model.int_aux(Int::Limits::min, Int::Limits::max));
            switch (node->kind) {
            case Kind::Sum:
                GECODE_NEVER;
                break;
            case Kind::Times:
            case Kind::Div:
            case Kind::Mod:
            case Kind::Sqr:
            case Kind::Sqrt:
            case Kind::Pow:
            case Kind::NRoot: {
                arithmetic(*node, result);
                break;
            }
            case Kind::Abs:
                abs(model, arithmetic_operand(node->inputs[0]), result, levels.abs);
                break;
            case Kind::Min:
            case Kind::Max: {
                const bool minimum = node->kind == Kind::Min;
                Model::IntExprArgs values(arg_size(node->inputs.size()));
                for (int i = 0; i < values.size(); i++)
                    values[i] = integer_variable(node->inputs[i]);
                const IntRef output = IntIdentity::require(result, "Model::compile");
                const IntPropLevel propagation = minimum ? (node->parameter ? levels.min : levels.min2)
                                                         : (node->parameter ? levels.max : levels.max2);
                if (node->parameter) {
                    if (minimum)
                        min(model, values, output, propagation);
                    else
                        max(model, values, output, propagation);
                } else {
                    if (minimum)
                        min(model, values[0], values[1], output, propagation);
                    else
                        max(model, values[0], values[1], output, propagation);
                }
                break;
            }
            case Kind::IntElement: {
                Model::IntExprArgs values(node->parameter);
                for (int i = 0; i < node->parameter; i++)
                    values[i] = integer_variable(node->inputs[i]);
                element(model, values, integer_variable(node->inputs.back()), 0,
                        IntIdentity::require(result, "Model::compile"), levels.element);
                break;
            }
            case Kind::ConstantElement: {
                IntArgs values(static_cast<int>(node->values.size()));
                for (int i = 0; i < values.size(); ++i)
                    values[i] = node->values[i];
                element(model, values, integer_variable(node->inputs[0]), 0,
                        IntIdentity::require(result, "Model::compile"), levels.element);
                break;
            }
            case Kind::Ite: {
                const BoolRef condition = boolean(node->condition);
                const IntRef yes = integer_variable(node->inputs[0]);
                const IntRef no = integer_variable(node->inputs[1]);
                const IntRef output = IntIdentity::require(result, "Model::compile");
                append_ite(condition, yes, no, output);
                break;
            }
#ifdef GECODE_HAS_SET_VARS
            case Kind::SetCardinality:
            case Kind::SetMin:
            case Kind::SetMax: {
                const SetRef input = set(node->set);
                const IntRef output = IntIdentity::require(result, "Model::compile");
                if (node->kind == Kind::SetCardinality)
                    cardinality(model, input, output);
                else
                    post_set_extremum(model, input, output, node->kind == Kind::SetMin);
                break;
            }
#endif
            }
            remember(integers, node, result);
            return result;
        }

        /**
         * Return \a left minus \a right (or \a left alone) as one affine
         * expression, collected as posting validates it: nested sums, shared
         * or not, are flattened into it, and only other compound inputs get
         * auxiliaries.
         */
        Model::IntExpr
        flat_linear(const Model::IntExpr& left, const Model::IntExpr* right) {
            Model::IntExpr flat;
            WideSum constant;
            collect_linear(left, right, "Model::compile",
                           [&](const Model::IntExpr& input, std::int64_t positive, std::int64_t negative) {
                               append_scaled(flat, constant, integer(input), positive - negative);
                           });
            if (!constant.fits_int64())
                throw ModelLimitExceeded("Model::compile: integer overflow");
            Access::constant(flat) = constant.value();
            // Posting bounds the merged coefficients, not those of each path.
            if (Access::magnitude(flat) > static_cast<std::uint32_t>(Int::Limits::max))
                flat = merged_terms(flat);
            return flat;
        }

        /**
         * Return the lowered sides of the relation between \a left and
         * \a right. When either is a sum, return their difference and zero,
         * so that terms cancelling across the sides stay cancelled.
         */
        std::pair<Model::IntExpr, Model::IntExpr>
        relation_sides(const Model::IntExpr& left, const Model::IntExpr& right) {
            if (sum_node(left) == nullptr && sum_node(right) == nullptr)
                return {integer(left), integer(right)};
            for (const Model::IntExpr* side : {&left, &right})
                if (Access::compound(*side))
                    lower_deep_operands(ExpressionOperand(*side));
            DepthScope scope(depth);
            return {flat_linear(left, &right), Model::IntExpr(0)};
        }

        /// Return \a value with the coefficients of each variable merged.
        static Model::IntExpr
        merged_terms(const Model::IntExpr& value) {
            const std::size_t n = Access::size(value);
            Region region;
            Access::IntTerm* terms = region.alloc<Access::IntTerm>(static_cast<unsigned long>(n));
            for (std::size_t i = 0; i < n; ++i)
                terms[i] = Access::term(value, i);
            std::sort(terms, terms + n, [](const Access::IntTerm& a, const Access::IntTerm& b) {
                return a.boolean < b.boolean || (a.boolean == b.boolean && a.id < b.id);
            });
            Model::IntExpr result;
            Access::constant(result) = Access::constant(value);
            for (std::size_t i = 0; i < n;) {
                Access::IntTerm merged = terms[i];
                for (++i; i < n && terms[i].id == merged.id && terms[i].boolean == merged.boolean; ++i)
                    merged.coefficient = checked_add(merged.coefficient, terms[i].coefficient, "Model::compile");
                if (merged.coefficient != 0)
                    Access::append(result, merged);
            }
            return result;
        }

        /// Append \a value times \a multiplier to \a flat and \a constant.
        static void
        append_scaled(Model::IntExpr& flat, WideSum& constant, const Model::IntExpr& value, std::int64_t multiplier) {
            constant.add(checked_multiply(Access::constant(value), multiplier, "Model::compile"));
            for (std::size_t i = 0; i < Access::size(value); ++i) {
                Access::IntTerm term = Access::term(value, i);
                term.coefficient = checked_multiply(term.coefficient, multiplier, "Model::compile");
                Access::append(flat, term);
            }
        }

        void
        append_ite(BoolRef condition, IntRef yes, IntRef no, IntRef result) {
            Store& s = *Access::store(model);
            auto& records = ensure_module(s.core).ites;
            if (records.size() >= std::numeric_limits<std::uint32_t>::max() ||
                s.operations.size() >= std::numeric_limits<std::uint32_t>::max())
                throw ModelLimitExceeded("Model::compile: integer ite index exhausted");
            prepare(records, 1);
            prepare(s.operations, 1);
            const auto index = static_cast<std::uint32_t>(records.size());
            records.push_back({handle_index(condition.id()),
                               handle_index(yes.id()),
                               handle_index(no.id()),
                               handle_index(result.id()),
                               static_cast<unsigned char>(levels.ite),
                               0,
                               {0, 0}});
            s.operations.push_back({index, OperationKind::IntIte});
            compilation_check();
        }

        void
        arithmetic(const IntExpressionNode& node, const Model::IntExpr& result) {
            using Kind = IntExpressionNode::Kind;
            const Model::IntExpr left = arithmetic_operand(node.inputs[0]);
            if (node.kind == Kind::Sqr || node.kind == Kind::Sqrt) {
                const Model::IntExpr operands[3] = {left, result, 0};
                IntArithmeticRecorder::record(
                    model,
                    node.kind == Kind::Sqr ? ModelIntArithmeticOpcode::IntSqr : ModelIntArithmeticOpcode::IntSqrt,
                    operands, node.kind == Kind::Sqr ? levels.sqr : levels.sqrt, "Model::compile");
                return;
            }
            const Model::IntExpr right = (node.kind == Kind::Times || node.kind == Kind::Div || node.kind == Kind::Mod)
                                             ? arithmetic_operand(node.inputs[1])
                                             : Model::IntExpr(node.parameter);
            ModelIntArithmeticOpcode opcode = ModelIntArithmeticOpcode::IntTimes;
            switch (node.kind) {
            case Kind::Div:
                opcode = ModelIntArithmeticOpcode::IntDiv;
                break;
            case Kind::Mod:
                opcode = ModelIntArithmeticOpcode::IntMod;
                break;
            case Kind::Pow:
                opcode = ModelIntArithmeticOpcode::IntPow;
                break;
            case Kind::NRoot:
                opcode = ModelIntArithmeticOpcode::IntNRoot;
                break;
            default:
                break;
            }
            const Model::IntExpr operands[3] = {left, right, result};
            const IntPropLevel propagation = node.kind == Kind::Times ? levels.mult
                                             : node.kind == Kind::Div ? levels.div
                                             : node.kind == Kind::Mod ? levels.mod
                                             : node.kind == Kind::Pow ? levels.pow
                                                                      : levels.nroot;
            IntArithmeticRecorder::record(model, opcode, operands, propagation, "Model::compile");
        }

        Model::IntExpr
        arithmetic_operand(const Model::IntExpr& value) {
            Model::IntExpr lowered = integer(value);
            if (Access::size(lowered) == 0 ||
                (Access::size(lowered) == 1 && Access::constant(lowered) == 0 && !Access::term(lowered, 0).boolean &&
                 Access::term(lowered, 0).coefficient == 1))
                return lowered;
            return Model::IntExpr(IntIdentity::from_id(expr(model, lowered, levels).id()));
        }

        IntRef
        integer_variable(const Model::IntExpr& value) {
            const Model::IntExpr lowered = arithmetic_operand(value);
            if (Access::size(lowered) == 0)
                return IntIdentity::from_id(expr(model, lowered, levels).id());
            return IntIdentity::require(lowered, "Model::compile");
        }

#ifdef GECODE_HAS_SET_VARS
        SetRef
        set(const Model::SetExpr& value, std::uint64_t desired = 0) {
            if (!Access::node(value)) {
                const SetRef identity = SetIdentity::from_id(value.id());
                if (!desired)
                    return identity;
                rel(model, identity, SRT_EQ, SetIdentity::from_id(desired));
                return SetIdentity::from_id(desired);
            }
            const auto* node = Access::node(value).get();
            if (const SetRef* found = sets.find(node)) {
                const SetRef known = *found;
                if (!desired)
                    return known;
                rel(model, known, SRT_EQ, SetIdentity::from_id(desired));
                return SetIdentity::from_id(desired);
            }
            lower_deep_operands(ExpressionOperand(value));
            DepthScope scope(depth);
            using Kind = SetExpressionNode::Kind;
            if (node->kind == Kind::Constant) {
                const SetRef fixed = SetIdentity::from_id(
                    model.set_aux(node->constant, node->constant, node->constant.size(), node->constant.size()).id());
                if (!desired) {
                    remember(sets, node, fixed);
                    return fixed;
                }
                const SetRef target = SetIdentity::from_id(desired);
                rel(model, fixed, SRT_EQ, target);
                remember(sets, node, target);
                return target;
            }
            const SetRef result = desired
                                      ? SetIdentity::from_id(desired)
                                      : SetIdentity::from_id(model.set_aux(Set::Limits::min, Set::Limits::max).id());
            switch (node->kind) {
            case Kind::Constant:
                GECODE_NEVER;
                break;
            case Kind::Singleton:
                post_set_singleton(model, integer_variable(node->integer), result);
                break;
            case Kind::Complement: {
                const SetRef universe = SetIdentity::from_id(model
                                                                 .set_aux(IntSet(Set::Limits::min, Set::Limits::max),
                                                                          IntSet(Set::Limits::min, Set::Limits::max),
                                                                          Set::Limits::card, Set::Limits::card)
                                                                 .id());
                post_set_algebra(model, universe, SOT_MINUS, set(node->left), result);
                break;
            }
            default: {
                const SetRef left = set(node->left);
                const SetRef right = set(node->right);
                const SetOpType operation = node->kind == Kind::Intersection    ? SOT_INTERSECTION
                                            : node->kind == Kind::Union         ? SOT_UNION
                                            : node->kind == Kind::DisjointUnion ? SOT_DISJOINT_UNION
                                                                                : SOT_MINUS;
                post_set_algebra(model, left, operation, right, result);
                break;
            }
            }
            remember(sets, node, result);
            return result;
        }

        /// Return \a value as a singleton node that is not lowered yet, or null.
        const SetExpressionNode*
        unlowered_singleton(const Model::SetExpr& value) {
            const SetExpressionNode* node = Access::node(value).get();
            if (node == nullptr || node->kind != SetExpressionNode::Kind::Singleton || sets.find(node) != nullptr)
                return nullptr;
            return node;
        }

        /**
         * Post \a left \a relation \a right, reified by \a reification when
         * given, as MiniModel does when a side is a singleton {x}: as a native
         * relation between x and the other side, with no set for {x}. Return
         * whether it posted.
         */
        bool
        post_singleton_relation(const Model::SetExpr& left, SetRelType relation, const Model::SetExpr& right,
                                const Model::Reify* reification) {
            const SetExpressionNode* singleton = unlowered_singleton(left);
            const bool singleton_left = singleton != nullptr;
            if (!singleton_left)
                singleton = unlowered_singleton(right);
            if (singleton == nullptr)
                return false;
            const std::optional<SetRelType> native = member_relation(relation, singleton_left);
            if (!native)
                return false;
            const IntRef element = integer_variable(singleton->integer);
            const SetRef other = set(singleton_left ? right : left);
            if (reification)
                rel(model, element, *native, other, *reification);
            else
                rel(model, element, *native, other);
            return true;
        }

        /// Return \a value as a set cardinality node, or null.
        static const IntExpressionNode*
        cardinality_node(const Model::IntExpr& value) noexcept {
            if (!Access::compound(value))
                return nullptr;
            const IntExpressionNode* node = Access::spill(value)->node.get();
            return node->kind == IntExpressionNode::Kind::SetCardinality ? node : nullptr;
        }

        /// Whether \a value is a constant.
        static bool
        is_constant(const Model::IntExpr& value) noexcept {
            return !Access::compound(value) && Access::size(value) == 0;
        }

        /**
         * Post \a left \a relation \a right as MiniModel does when a side is
         * the cardinality of a set and the other a constant: as bounds on the
         * cardinality of the set. Return whether it posted. A compound set is
         * lowered into an auxiliary with these bounds, so that no propagator
         * enforces them.
         */
        bool
        post_cardinality_bounds(const Model::IntExpr& left, IntRelType relation, const Model::IntExpr& right) {
            const IntExpressionNode* node = nullptr;
            std::int64_t c = 0;
            if (cardinality_node(left) != nullptr && is_constant(right)) {
                node = cardinality_node(left);
                c = Access::constant(right);
            } else if (cardinality_node(right) != nullptr && is_constant(left)) {
                node = cardinality_node(right);
                c = Access::constant(left);
                relation = swap(relation);
            } else {
                return false;
            }
            const std::optional<CardinalityBounds> bounds = cardinality_bounds(relation, c);
            if (!bounds)
                return false;
            const SetExpressionNode* operand = Access::node(node->set).get();
            if (operand != nullptr && operand->kind != SetExpressionNode::Kind::Constant &&
                sets.find(operand) == nullptr) {
                (void)set(node->set, model.set_aux(Set::Limits::min, Set::Limits::max, bounds->min, bounds->max).id());
                return true;
            }
            cardinality(model, set(node->set),
                        model.int_aux(static_cast<int>(bounds->min), static_cast<int>(bounds->max)));
            return true;
        }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
        /// At the recursion limit, bound the operands below the compound
        /// float \a operand iteratively.
        void
        bound_deep_operands(ExpressionOperand operand) {
            if (depth < expression_recursion_limit)
                return;
            DepthReset reset(depth);
            post_order_operands(
                operand, OperandView::Structural,
                [&](ExpressionOperand child) {
                    return bounds_memo.find(static_cast<const FloatExpressionNode*>(child.node())) != nullptr;
                },
                [&](ExpressionOperand child) { (void)float_bounds_unchecked(child.floating()); });
        }

        FloatVal
        float_bounds_unchecked(const Model::FloatExpr& value) {
            if (!Access::compound(value)) {
                FloatVal bounds = Access::constant(value);
                for (std::size_t i = 0; i < Access::size(value); ++i) {
                    const auto& term = Access::term(value, i);
                    const auto index = static_cast<std::uint32_t>(term.id);
                    const auto& domain = Access::store(model)->floats->domains[index];
                    bounds = bounds + term.coefficient * FloatVal(domain.min, domain.max);
                }
                Float::Limits::check(bounds, "float expression bounds");
                return bounds;
            }
            const auto* identity = Access::spill(value)->node.get();
            if (const FloatVal* known = bounds_memo.find(identity))
                return *known;
            bound_deep_operands(ExpressionOperand(value));
            DepthScope scope(depth);
            const auto& node = *identity;
            using Kind = FloatExpressionNode::Kind;
            if (node.kind == Kind::Sum) {
                FloatVal bounds(0.0);
                for (std::size_t i = 0; i < node.inputs.size(); ++i)
                    bounds = bounds + node.weights[i] * float_bounds_unchecked(node.inputs[i]);
                Float::Limits::check(bounds, "float expression bounds");
                bounds_memo.insert(identity, bounds);
                return bounds;
            }
            const FloatVal left = float_bounds_unchecked(node.inputs[0]);
            FloatVal bounds;
            switch (node.kind) {
            case Kind::Times:
                bounds = left * float_bounds_unchecked(node.inputs[1]);
                break;
            case Kind::Div: {
                const FloatVal right = float_bounds_unchecked(node.inputs[1]);
                bounds = right.zero_in() ? FloatVal(Float::Limits::min, Float::Limits::max) : left / right;
                break;
            }
            case Kind::Abs:
                bounds = Gecode::abs(left);
                break;
            case Kind::Min:
            case Kind::Max:
                bounds = left;
                for (std::size_t i = 1; i < node.inputs.size(); ++i)
                    bounds = node.kind == Kind::Min ? Gecode::min(bounds, float_bounds_unchecked(node.inputs[i]))
                                                    : Gecode::max(bounds, float_bounds_unchecked(node.inputs[i]));
                break;
            case Kind::Sqr:
                bounds = Gecode::sqr(left);
                break;
            case Kind::Sqrt:
                bounds = left.max() < 0.0 ? FloatVal(Float::Limits::min, Float::Limits::max)
                                          : Gecode::sqrt(FloatVal(std::max(0.0, left.min()), left.max()));
                break;
            case Kind::Pow:
                bounds = Gecode::pow(left, node.parameter);
                break;
            case Kind::NRoot:
                bounds = Gecode::nroot(left, node.parameter);
                break;
#ifdef GECODE_HAS_MPFR
            case Kind::Exp:
                bounds = Gecode::exp(left);
                break;
            case Kind::Log:
                bounds = Gecode::log(left);
                break;
            case Kind::ASin:
                bounds = Gecode::asin(left);
                break;
            case Kind::Sin:
                bounds = Gecode::sin(left);
                break;
            case Kind::ACos:
                bounds = Gecode::acos(left);
                break;
            case Kind::Cos:
                bounds = Gecode::cos(left);
                break;
            case Kind::ATan:
                bounds = Gecode::atan(left);
                break;
            case Kind::Tan:
                bounds = Gecode::tan(left);
                break;
#endif
            default:
                GECODE_NEVER;
            }
            Float::Limits::check(bounds, "float expression bounds");
            bounds_memo.insert(identity, bounds);
            return bounds;
        }

        FloatVal
        float_bounds(const Model::FloatExpr& value) {
            try {
                return float_bounds_unchecked(value);
            } catch (const std::runtime_error&) {
                return FloatVal(Float::Limits::min, Float::Limits::max);
            } catch (const Float::OutOfLimits&) {
                return FloatVal(Float::Limits::min, Float::Limits::max);
            }
        }

        Model::FloatExpr
        float_result(const FloatVal& bounds, std::uint64_t desired) {
            if (!desired)
                return Access::make<Model::FloatExpr>(model.float_aux(bounds.min(), bounds.max()).id());
            auto& domain = Access::store(model)->floats->domains[static_cast<std::uint32_t>(desired)];
            const FloatNum minimum = std::max(domain.min, bounds.min());
            const FloatNum maximum = std::min(domain.max, bounds.max());
            if (minimum <= maximum && (minimum != domain.min || maximum != domain.max)) {
                domain.min = minimum;
                domain.max = maximum;
                // Memoized bounds may depend on the narrowed domain.
                bounds_memo = {};
            }
            return Access::make<Model::FloatExpr>(desired);
        }

        Model::FloatExpr
        float_affine(const Model::FloatExpr& value) {
            if (!Access::compound(value))
                return value;
            const auto& node = *Access::spill(value)->node;
            if (node.kind != FloatExpressionNode::Kind::Sum)
                return floating(value);
            Model::FloatExpr result;
            for (std::size_t i = 0; i < node.inputs.size(); ++i) {
                const auto& input = node.inputs[i];
                result = std::move(result) + node.weights[i] * (Access::compound(input) ? floating(input) : input);
            }
            return result;
        }

        void
        float_relation(const Model::FloatExpr& left, FloatRelType relation, const Model::FloatExpr& right,
                       const Model::Reify* reification = nullptr) {
            if (relation == FRT_EQ && !reification) {
                if (Access::compound(left) && right.id() != 0) {
                    (void)floating(left, right.id());
                    return;
                }
                if (Access::compound(right) && left.id() != 0) {
                    (void)floating(right, left.id());
                    return;
                }
            }
            if (Access::compound(left) || Access::compound(right)) {
                float_relation(float_affine(left), relation, float_affine(right), reification);
                return;
            }
            const std::size_t n = Access::size(left) + Access::size(right);
            Region region;
            Access::FloatTerm* terms = region.alloc<Access::FloatTerm>(static_cast<unsigned long>(n));
            copy_terms(terms, left, false);
            copy_terms(terms + Access::size(left), right, true);
            // The terms of one variable keep their order, so their sum rounds the same.
            std::stable_sort(terms, terms + n,
                             [](const Access::FloatTerm& a, const Access::FloatTerm& b) { return a.id < b.id; });
            std::size_t merged = 0;
            for (std::size_t i = 0; i < n;) {
                Access::FloatTerm sum = terms[i];
                for (++i; i < n && terms[i].id == sum.id; ++i)
                    sum.coefficient = sum.coefficient + terms[i].coefficient;
                terms[merged++] = sum;
            }
            const FloatVal constant = Access::constant(right) - Access::constant(left);
            Float::Limits::check(constant, "float expression legalization");
            std::size_t surviving = 0;
            for (std::size_t i = 0; i < merged; ++i)
                if (!(terms[i].coefficient == FloatVal(0.0)))
                    ++surviving;
            Model::FloatExprArgs variables(arg_size(surviving));
            FloatValArgs coefficients(variables.size());
            int next = 0;
            for (std::size_t i = 0; i < merged; ++i) {
                if (terms[i].coefficient == FloatVal(0.0))
                    continue;
                Float::Limits::check(terms[i].coefficient, "float expression legalization");
                variables[next] = Access::make<Model::FloatExpr>(terms[i].id);
                coefficients[next++] = terms[i].coefficient;
            }
            if (reification)
                linear(model, coefficients, variables, relation, constant, *reification);
            else
                linear(model, coefficients, variables, relation, constant);
        }

        /// Copy the terms of \a value to \a terms, negated when \a negate.
        static void
        copy_terms(Access::FloatTerm* terms, const Model::FloatExpr& value, bool negate) {
            for (std::size_t i = 0; i < Access::size(value); ++i) {
                const Access::FloatTerm& term = Access::term(value, i);
                terms[i] = {term.id, negate ? -term.coefficient : term.coefficient};
            }
        }

        Model::FloatExpr
        floating(const Model::FloatExpr& value, std::uint64_t desired = 0) {
            if (!Access::compound(value)) {
                if (!desired && value.id() != 0)
                    return value;
                const FloatVal bounds = float_bounds(value);
                const Model::FloatExpr result = float_result(bounds, desired);
                if (value.id() != result.id())
                    float_relation(value, FRT_EQ, result);
                return result;
            }
            const auto* node = Access::spill(value)->node.get();
            if (const Model::FloatExpr* found = floats.find(node)) {
                if (!desired)
                    return *found;
                // A copy, as relating may lower nodes and move the map's slots.
                const Model::FloatExpr known = *found;
                const Model::FloatExpr result = Access::make<Model::FloatExpr>(desired);
                float_relation(known, FRT_EQ, result);
                return result;
            }
            lower_deep_operands(ExpressionOperand(value));
            DepthScope scope(depth);
            const FloatVal bounds = float_bounds(value);
            const Model::FloatExpr result = float_result(bounds, desired);
            using Kind = FloatExpressionNode::Kind;
            if (node->kind == Kind::Sum) {
                Model::FloatExpr total;
                for (std::size_t i = 0; i < node->inputs.size(); ++i)
                    total = std::move(total) + node->weights[i] * floating(node->inputs[i]);
                float_relation(total, FRT_EQ, result);
            } else if (node->kind == Kind::Min || node->kind == Kind::Max) {
                Model::FloatExprArgs inputs(arg_size(node->inputs.size()));
                for (int i = 0; i < inputs.size(); i++)
                    inputs[i] = floating(node->inputs[i]);
                if (node->array) {
                    if (node->kind == Kind::Min)
                        min(model, inputs, result);
                    else
                        max(model, inputs, result);
                } else if (node->kind == Kind::Min) {
                    min(model, inputs[0], inputs[1], result);
                } else {
                    max(model, inputs[0], inputs[1], result);
                }
            } else {
                const Model::FloatExpr a = floating(node->inputs[0]);
                switch (node->kind) {
                case Kind::Times:
                    mult(model, a, floating(node->inputs[1]), result);
                    break;
                case Kind::Div:
                    div(model, a, floating(node->inputs[1]), result);
                    break;
                case Kind::Abs:
                    abs(model, a, result);
                    break;
                case Kind::Sqr:
                    sqr(model, a, result);
                    break;
                case Kind::Sqrt:
                    sqrt(model, a, result);
                    break;
                case Kind::Pow:
                    pow(model, a, node->parameter, result);
                    break;
                case Kind::NRoot:
                    nroot(model, a, node->parameter, result);
                    break;
#ifdef GECODE_HAS_MPFR
                case Kind::Exp:
                    exp(model, a, result);
                    break;
                case Kind::Log:
                    log(model, a, result);
                    break;
                case Kind::ASin:
                    asin(model, a, result);
                    break;
                case Kind::Sin:
                    sin(model, a, result);
                    break;
                case Kind::ACos:
                    acos(model, a, result);
                    break;
                case Kind::Cos:
                    cos(model, a, result);
                    break;
                case Kind::ATan:
                    atan(model, a, result);
                    break;
                case Kind::Tan:
                    tan(model, a, result);
                    break;
#endif
                default:
                    GECODE_NEVER;
                }
            }
            remember(floats, node, result);
            return result;
        }
#endif

        /// Post that \a result is the equivalence or nonequivalence \a node.
        void
        equivalence(const BoolBinaryNode& node, const Model::BoolRef& result) {
            using Kind = BoolExpressionNode::Kind;
            const Model::BoolRef left = boolean(node.left);
            const Model::BoolRef right = boolean(node.right);
            switch (node.kind) {
            case Kind::Xor:
                rel(model, left, BOT_XOR, right, result, levels.linear2);
                break;
            case Kind::Equal:
                rel(model, left, IRT_EQ, right, eqv(result), levels.linear2);
                break;
            case Kind::NotEqual:
                rel(model, left, IRT_NQ, right, eqv(result), levels.linear2);
                break;
            default:
                GECODE_NEVER;
            }
        }

        /// Post that \a result is the integer relation \a node, or its complement if \a complemented.
        void
        int_relation(const BoolIntRelationNode& node, bool complemented, const Model::BoolRef& result) {
            const auto& relation = node.relation;
            const auto [left, right] = relation_sides(Access::left(relation), Access::right(relation));
            const auto normalized = IntNormalizer::normalize(*Access::store(model), left, &right, "Model::compile");
            const IntPropLevel propagation = normalized.terms.size() <= 2 ? levels.linear2 : levels.linear;
            const IntRelType type = complemented ? complement(Access::relation(relation)) : Access::relation(relation);
            rel(model, Access::make<Model::IntRelation>(left, type, right), eqv(result), propagation);
        }

        /// Whether \a node has other uses in the record, is not counted, or is lowered already.
        bool
        is_shared(const BoolExpressionNode& node) {
            const int* count = uses.find(&node);
            return count == nullptr || *count > 1 || booleans.find(&node) != nullptr;
        }

        /// Return \a operand without its negations, negated when they are odd in number.
        SignedOperand
        without_negations(SignedOperand operand) {
            for (;;) {
                const BoolExpressionNode* node = Access::node(*operand.expression).get();
                if (node == nullptr)
                    return operand;
                operand.shared = operand.shared || is_shared(*node);
                if (node->kind != BoolExpressionNode::Kind::Not)
                    return operand;
                operand = {&node->as<BoolNotNode>().operand, !operand.negated, operand.shared};
            }
        }

        /**
         * Return the operand that \a expression stands for, without its
         * negations. The node of \a expression is lowered once by its
         * caller. A shared negation still makes its operand shared: its
         * other uses remove the negation and refer to the operand's Boolean,
         * which must be the one that this negation is lowered from.
         */
        SignedOperand
        root_operand(const Model::BoolExpr& expression) {
            const BoolExpressionNode* node = Access::node(expression).get();
            if (node == nullptr || node->kind != BoolExpressionNode::Kind::Not)
                return {&expression, false};
            return without_negations({&node->as<BoolNotNode>().operand, true, is_shared(*node)});
        }

        /// Return a new Boolean that is the complement of the integer relation \a node.
        Model::BoolRef
        complemented_relation(const BoolIntRelationNode& node) {
            const Model::BoolRef result = Access::make<Model::BoolRef>(model.bool_aux().id());
            int_relation(node, true, result);
            return result;
        }

        /**
         * Add \a operand, which is inlined into no connective, to
         * \a literals. A negated unshared integer relation adds its
         * complement, as in MiniModel. Another operand adds a literal of its
         * one Boolean, so that all uses of a shared operand agree.
         */
        void
        add_literal(SignedOperand operand, ConnectiveLiterals& literals) {
            if (const BoolIntRelationNode* relation = complemented_relation_node(operand))
                literals.positive.push_back(complemented_relation(*relation));
            else if (operand.negated)
                literals.negative.push_back(boolean(*operand.expression));
            else
                literals.positive.push_back(boolean(*operand.expression));
        }

        /// Remove from \a literals, which have \a sign, each literal that occurs earlier in the set.
        void
        remove_repeated(Pool<Model::BoolRef>& literals, Sign sign) {
            std::size_t kept = 0;
            for (const Model::BoolRef& literal : literals)
                if (!signs.mark(literal, sign))
                    literals[kept++] = literal;
            literals.truncate(kept);
        }

        /**
         * Remove the repeated literals of \a literals and record whether a
         * Boolean occurs in them with both signs. The marks are taken after
         * all literals are lowered, as lowering one can collect another set.
         */
        void
        remove_repeated(ConnectiveLiterals& literals) {
            signs.start();
            remove_repeated(literals.positive, Sign::Positive);
            remove_repeated(literals.negative, Sign::Negative);
            literals.complementary = std::ranges::any_of(literals.negative, [&](const Model::BoolRef& literal) {
                return signs.occurs(literal, Sign::Positive);
            });
        }

        /**
         * Collect the literals of the connective \a root into \a literals,
         * each Boolean at most once per sign.
         *
         * Unshared nested operands that form the same connective in negation
         * normal form are inlined into it, as in MiniModel; each is reached
         * once. The walk needs no recursion. All operands are lowered even
         * when the set turns out complementary, so that the constraints that
         * define them are kept.
         */
        void
        collect_literals(SignedOperand root, ConnectiveLiterals& literals) {
            Region region;
            SignedOperands pending(region);
            push_connective_operands(pending, root);
            while (!pending.empty()) {
                const SignedOperand operand = without_negations(pending.pop());
                if (connective_operation(operand) == literals.operation)
                    push_connective_operands(pending, operand);
                else
                    add_literal(operand, literals);
            }
            remove_repeated(literals);
        }

        /// Return the connective \a operation of \a literals as one Boolean.
        Model::BoolRef
        combined(BoolOpType operation, const Pool<Model::BoolRef>& literals) {
            if (literals.size() == 1)
                return literals[0];
            const Model::BoolRef result = Access::make<Model::BoolRef>(model.bool_aux().id());
            rel(model, operation, arguments(literals), result, levels.linear2);
            return result;
        }

        /**
         * Post that \a result is the connective of \a literals, or the value
         * that complementary literals decide.
         *
         * Model has no clause with a Boolean result, so negative literals
         * are combined by the dual connective first: a disjunction is
         * and(negative) -> or(positive), and a conjunction is
         * and(positive) > or(negative).
         */
        void
        post_connective(const ConnectiveLiterals& literals, const Model::BoolRef& result) {
            const BoolOpType operation = literals.operation;
            if (literals.complementary) {
                rel(model, result, IRT_EQ, operation == BOT_OR ? 1 : 0, levels.linear2);
                return;
            }
            if (literals.negative.empty()) {
                rel(model, operation, arguments(literals.positive), result, levels.linear2);
                return;
            }
            const Model::BoolRef negative = combined(operation == BOT_AND ? BOT_OR : BOT_AND, literals.negative);
            if (literals.positive.empty()) {
                rel(model, negative, IRT_NQ, result, levels.linear2);
                return;
            }
            const Model::BoolRef positive = combined(operation, literals.positive);
            if (operation == BOT_OR)
                rel(model, negative, BOT_IMP, positive, result, levels.linear2);
            else
                rel(model, positive, IRT_GR, negative, eqv(result), levels.linear2);
        }

        /**
         * Post that \a result is the negations, conjunctions, disjunctions
         * and implications rooted at \a expression, as one n-ary connective.
         */
        void
        connective(const Model::BoolExpr& expression, const Model::BoolRef& result) {
            const SignedOperand root = root_operand(expression);
            if (const std::optional<BoolOpType> operation = connective_operation(root)) {
                ConnectiveLiterals literals{*operation, {}, {}};
                collect_literals(root, literals);
                post_connective(literals, result);
            } else if (const BoolIntRelationNode* relation = complemented_relation_node(root)) {
                int_relation(*relation, true, result);
            } else {
                rel(model, boolean(*root.expression), root.negated ? IRT_NQ : IRT_EQ, result, levels.linear2);
            }
        }

        /**
         * Post that \a control is the complement of \a operand, an unshared
         * integer or float relation, as MiniModel does. Return whether it
         * posted.
         */
        bool
        post_complemented_relation(SignedOperand operand, const Model::BoolRef& control) {
            const BoolExpressionNode* node = Access::node(*operand.expression).get();
            if (node == nullptr || operand.shared)
                return false;
            switch (node->kind) {
            case BoolExpressionNode::Kind::IntRelation:
                int_relation(node->as<BoolIntRelationNode>(), true, control);
                return true;
#ifdef GECODE_HAS_FLOAT_VARS
            case BoolExpressionNode::Kind::FloatRelation: {
                const auto& relation = node->as<BoolFloatRelationNode>().relation;
                const Model::Reify reification = eqv(control);
                float_relation(Access::left(relation), complement(Access::relation(relation)), Access::right(relation),
                               &reification);
                return true;
            }
#endif
            default:
                return false;
            }
        }

        /**
         * Post the equivalence or nonequivalence \a node, negated if
         * \a negated, by lowering one side into the Boolean of the other, as
         * MiniModel does: b == (x < y) posts one relation reified by b. A
         * nonequivalence complements an unshared integer or float relation.
         */
        void
        post_equivalence(const BoolBinaryNode& node, bool negated) {
            SignedOperand target = without_negations({&node.left, false});
            SignedOperand defined = without_negations({&node.right, false});
            if (Access::node(*target.expression) && !Access::node(*defined.expression))
                std::swap(target, defined);
            // Whether the sides take opposite values: each negation flips it.
            const bool opposite =
                ((node.kind != BoolExpressionNode::Kind::Equal) != negated) != (target.negated != defined.negated);
            const Model::BoolRef control = boolean(*target.expression);
            if (!opposite)
                (void)boolean(*defined.expression, control.id());
            else if (!post_complemented_relation(defined, control))
                rel(model, boolean(*defined.expression), IRT_NQ, control, levels.linear2);
        }

        /// Post \a expression, with a connective at its root as one clause.
        void
        post(const Model::BoolExpr& expression) {
            const SignedOperand root = root_operand(expression);
            if (const BoolBinaryNode* equivalence = equivalence_node(root)) {
                post_equivalence(*equivalence, root.negated);
                return;
            }
            const std::optional<BoolOpType> operation = connective_operation(root);
            if (!operation) {
                rel(model, boolean(expression), IRT_EQ, 1, levels.linear2);
                return;
            }
            ConnectiveLiterals literals{*operation, {}, {}};
            collect_literals(root, literals);
            // A complementary disjunction holds. The clause of a complementary
            // conjunction fails, as it requires a Boolean and its negation.
            if (literals.complementary && *operation == BOT_OR)
                return;
            clause(model, *operation, arguments(literals.positive), arguments(literals.negative), 1, levels.linear2);
        }

        Model::BoolRef
        boolean(const Model::BoolExpr& expression, std::uint64_t desired = 0) {
            auto ref = [](std::uint64_t id) { return Access::make<Model::BoolRef>(id); };
            if (!Access::node(expression)) {
                const Model::BoolRef identity = ref(expression.id());
                if (!desired)
                    return identity;
                rel(model, identity, IRT_EQ, ref(desired), levels.linear2);
                return ref(desired);
            }
            const auto* node = Access::node(expression).get();
            if (const Model::BoolRef* found = booleans.find(node)) {
                const Model::BoolRef known = *found;
                if (!desired)
                    return known;
                rel(model, known, IRT_EQ, ref(desired), levels.linear2);
                return ref(desired);
            }
            lower_deep_operands(ExpressionOperand(expression));
            DepthScope scope(depth);
            const Model::BoolRef result = desired ? ref(desired) : ref(model.bool_aux().id());
            using Kind = BoolExpressionNode::Kind;
            switch (node->kind) {
#ifdef GECODE_HAS_FLOAT_VARS
            case Kind::FloatRelation: {
                const auto& relation = node->as<BoolFloatRelationNode>().relation;
                const Model::Reify reification = eqv(result);
                float_relation(Access::left(relation), Access::relation(relation), Access::right(relation),
                               &reification);
                break;
            }
            case Kind::FloatDomain: {
                const auto& domain = node->as<BoolFloatDomainNode>();
                post_float_domain(model, floating(domain.floating), result, domain.value);
                break;
            }
            case Kind::FloatRange: {
                const auto& range = node->as<BoolFloatRangeNode>();
                post_float_domain(model, floating(range.floating), result, range.min, range.max);
                break;
            }
#endif
#ifdef GECODE_HAS_SET_VARS
            case Kind::SetRelation: {
                const auto& relation = node->as<BoolSetRelationNode>().relation;
                const Model::Reify reification = eqv(result);
                if (!post_singleton_relation(Access::left(relation), Access::relation(relation),
                                             Access::right(relation), &reification))
                    rel(model, set(Access::left(relation)), Access::relation(relation), set(Access::right(relation)),
                        reification);
                break;
            }
            case Kind::SetDomain: {
                const auto& domain = node->as<BoolSetDomainNode>();
                post_set_domain(model, set(domain.set), domain.relation, domain.domain, result);
                break;
            }
            case Kind::SetMixed: {
                const auto& mixed = node->as<BoolSetMixedNode>();
                post_set_mixed(model, set(mixed.set), mixed.relation, integer_variable(mixed.integer), result);
                break;
            }
#endif
            case Kind::IntRelation:
                int_relation(node->as<BoolIntRelationNode>(), false, result);
                break;
            case Kind::IntDomain: {
                const auto& domain = node->as<BoolIntDomainNode>();
                dom(model, integer_variable(domain.integer), domain.domain, eqv(result), levels.linear2);
                break;
            }
            case Kind::Element: {
                const auto& indexed = node->as<BoolElementNode>();
                const IntRef index = integer_variable(indexed.index);
                Model::BoolExprArgs choices(arg_size(indexed.choices.size()));
                for (int i = 0; i < choices.size(); i++)
                    choices[i] = boolean(indexed.choices[i]);
                element(model, choices, index, 0, result, levels.element);
                break;
            }
            case Kind::Not:
            case Kind::And:
            case Kind::Or:
            case Kind::Imply:
            case Kind::ReverseImply:
                connective(expression, result);
                break;
            case Kind::Xor:
            case Kind::Equal:
            case Kind::NotEqual:
                equivalence(node->as<BoolBinaryNode>(), result);
                break;
            }
            remember(booleans, node, result);
            return result;
        }
    };

    /// Return the reification that expression \a record of \a s declares.
    template <class Record>
    static Model::Reify
    recorded_reification(const Store& s, const Record& record) {
        if (record.literal != 0) {
            const bool value = record.literal == 2;
            return record.mode == std::to_underlying(RM_EQV)   ? eqv(value)
                   : record.mode == std::to_underlying(RM_IMP) ? imp(value)
                                                               : rimp(value);
        }
        const BoolRef control = bool_ref(s, record.control);
        return record.mode == std::to_underlying(RM_EQV)   ? eqv(control)
               : record.mode == std::to_underlying(RM_IMP) ? imp(control)
                                                           : rimp(control);
    }

    /// Keep in \a out, unchanged, the operations posted to its store from \a first on.
    static void
    keep_appended(LegalizeEmitter& out, std::size_t first) {
        const Pool<Operation>& live = out.store().operations;
        out.keep(std::span<const Operation>(live.data() + first, live.size() - first));
    }

    /// Whether \a kind is the operation of an expression record.
    static bool
    is_expression(OperationKind kind) noexcept {
        switch (kind) {
        case OperationKind::BoolExpression:
        case OperationKind::IntExpression:
#ifdef GECODE_HAS_FLOAT_VARS
        case OperationKind::FloatExpression:
#endif
#ifdef GECODE_HAS_SET_VARS
        case OperationKind::SetExpression:
#endif
            return true;
        default:
            return false;
        }
    }

    /// Lower the expression record of \a operation by posting to the model of \a lower.
    static void
    lower_expression(ExpressionLowering& lower, const Operation& operation) {
        Model& model = lower.model;
        const Store& s = *Access::store(model);
        lower.clear();
        switch (operation.kind) {
        case OperationKind::BoolExpression: {
            const auto& record = s.core->bool_expressions[operation.index];
            lower.levels = record.levels;
            count_uses(ExpressionOperand(record.expression), lower.uses);
            switch (record.use) {
            case BoolExpressionUse::Post:
                lower.post(record.expression);
                break;
            case BoolExpressionUse::Materialize:
                (void)lower.boolean(record.expression, local_handle(s, ModelVariableType::Boolean, record.result));
                break;
            case BoolExpressionUse::Reify:
                rel(model, lower.boolean(record.expression), IRT_EQ, 1, recorded_reification(s, record),
                    record.levels.linear2);
                break;
            }
            break;
        }
        case OperationKind::IntExpression: {
            const auto& record = s.core->int_expressions[operation.index];
            lower.levels = record.levels;
            count_uses(ExpressionOperand(record.left), lower.uses);
            count_uses(ExpressionOperand(record.right), lower.uses);
            if (record.use == IntExpressionUse::Materialize) {
                (void)lower.integer(record.left, local_handle(s, ModelVariableType::Integer, record.result));
            } else {
#ifdef GECODE_HAS_SET_VARS
                if (record.use == IntExpressionUse::Relation &&
                    lower.post_cardinality_bounds(record.left, record.relation, record.right))
                    break;
#endif
                const auto [left, right] = lower.relation_sides(record.left, record.right);
                const Model::IntRelation relation = Access::make<Model::IntRelation>(left, record.relation, right);
                if (record.use == IntExpressionUse::Relation) {
                    rel(model, relation, record.levels);
                } else {
                    rel(model, relation, recorded_reification(s, record), record.levels.linear2);
                }
            }
            break;
        }
#ifdef GECODE_HAS_FLOAT_VARS
        case OperationKind::FloatExpression: {
            const auto& record = s.floats->expressions[operation.index];
            if (record.use == FloatExpressionUse::Materialize) {
                (void)lower.floating(record.left, local_handle(s, ModelVariableType::Float, record.result));
            } else if (record.use == FloatExpressionUse::Relation) {
                lower.float_relation(record.left, record.relation, record.right);
            } else {
                const Model::Reify reification = recorded_reification(s, record);
                lower.float_relation(record.left, record.relation, record.right, &reification);
            }
            break;
        }
#endif
#ifdef GECODE_HAS_SET_VARS
        case OperationKind::SetExpression: {
            const auto& record = s.sets->expressions[operation.index];
            lower.levels = record.levels;
            count_uses(ExpressionOperand(record.left), lower.uses);
            count_uses(ExpressionOperand(record.right), lower.uses);
            if (record.use == SetExpressionUse::Relation && record.relation == SRT_EQ) {
                if (record.left.id() != 0 && record.right.id() == 0) {
                    (void)lower.set(record.right, record.left.id());
                } else {
                    const SetRef right = lower.set(record.right);
                    (void)lower.set(record.left, right.id());
                }
                break;
            }
            if (record.use != SetExpressionUse::Materialize) {
                const std::optional<Model::Reify> reification = record.use == SetExpressionUse::Reify
                                                                    ? std::optional(recorded_reification(s, record))
                                                                    : std::nullopt;
                if (lower.post_singleton_relation(record.left, record.relation, record.right,
                                                  reification ? &*reification : nullptr))
                    break;
            }
            const SetRef left = lower.set(record.left, record.use == SetExpressionUse::Materialize
                                                           ? local_handle(s, ModelVariableType::Set, record.result)
                                                           : 0);
            if (record.use != SetExpressionUse::Materialize) {
                const SetRef right = lower.set(record.right);
                if (record.use == SetExpressionUse::Relation)
                    rel(model, left, record.relation, right);
                else
                    rel(model, left, record.relation, right, recorded_reification(s, record));
            }
            break;
        }
#endif
        default:
            GECODE_NEVER;
        }
    }

    /// Lower the pending objective of \a model by posting its expressions.
    static void
    lower_pending_objective(Model& model) {
        Store& s = *Access::store(model);
        // Objectives use default propagation levels and their own cache.
        ExpressionLowering objective_lower{model, ModelExprPropLevels::def, {}, {}};
        const Objective pending = std::exchange(s.objective, Objective());
        for (const Model::IntExpr& expression : *pending.expressions)
            count_uses(ExpressionOperand(expression), objective_lower.uses);
        Model::IntExprArgs expressions(arg_size(pending.expressions->size()));
        for (int i = 0; i < expressions.size(); i++)
            expressions[i] = objective_lower.integer((*pending.expressions)[i]);
        const bool minimizing = pending.sense == Sense::Minimize;
        if (expressions.size() == 1) {
            if (minimizing)
                minimize(model, expressions[0]);
            else
                maximize(model, expressions[0]);
        } else if (minimizing) {
            minimize(model, expressions);
        } else {
            maximize(model, expressions);
        }
        // Lowering changes the objective records, not the authored declaration.
        s.objective.declaration = pending.declaration;
    }

    /// Reset the expression pools of \a s that legalization consumed.
    static void
    clear_expression_pools(Store& s) noexcept {
        if (s.core) {
            s.core->bool_expressions = Pool<BoolExpressionRecord>();
            s.core->int_expressions = Pool<IntExpressionRecord>();
        }
#ifdef GECODE_HAS_FLOAT_VARS
        if (s.floats)
            s.floats->expressions = Pool<FloatExpressionRecord>();
#endif
#ifdef GECODE_HAS_SET_VARS
        if (s.sets)
            s.sets->expressions = Pool<SetExpressionRecord>();
#endif
    }

    /*
     * Replace each expression record by the flat records that posting its
     * nodes produces. A compound node becomes an auxiliary, or the
     * materialized result, defined by its operator over its operands. Nested
     * Boolean connectives form one n-ary connective, or one clause, with
     * their unshared operands inlined. A node used more than once in a
     * record is lowered once. A pending objective lowers the same way.
     */
    void
    ExpressionLegalizer::legalize(Model& model) {
        Store& s = *Access::store(model);
        if (!has_expression_records(s) && s.objective.kind != ObjectiveKind::Pending)
            return;
        const std::uint64_t authored_revision = s.revision;
        const std::size_t authored = s.operations.size();
        LegalizeEmitter out(s);
        out.reserve_operations(authored);
        ExpressionLowering lower{model, ModelExprPropLevels::def, {}, {}};
        for (std::size_t i = 0; i < authored; i++) {
            // By value: posting may reallocate the stream.
            const Operation operation = s.operations[i];
            if (!is_expression(operation.kind)) {
                out.keep(operation);
                continue;
            }
            const std::size_t first = s.operations.size();
            lower_expression(lower, operation);
            keep_appended(out, first);
        }
        if (s.objective.kind == ObjectiveKind::Pending) {
            const std::size_t first = s.operations.size();
            lower_pending_objective(model);
            keep_appended(out, first);
        }
        out.commit([&s]() noexcept { clear_expression_pools(s); });
        s.revision = authored_revision;
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
