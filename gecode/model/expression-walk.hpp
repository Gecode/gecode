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
#ifndef GECODE_MODEL_EXPRESSION_WALK_HPP
#define GECODE_MODEL_EXPRESSION_WALK_HPP

#include <gecode/model/model-internal.hpp>

#include <cassert>
#include <cstdint>
#include <utility>

namespace Gecode::ModelDetail {

    /*
     * Walks over integer, Boolean, set and float expression nodes recurse on
     * operand depth. A walk recurses up to expression_recursion_limit levels,
     * which covers ordinary expressions with their exact behaviour. Below
     * that it memoizes the remaining operands in an explicit post-order pass
     * and then continues, so loop-built chains of any depth fit on the stack.
     */

    /// Recursion depth at which an expression walk continues iteratively.
    constexpr unsigned expression_recursion_limit = 16;

    /// The variable family of an expression.
    enum class ExpressionFamily : unsigned char { Integer, Boolean, Set, Float };

    /// A borrowed integer, Boolean, set or float expression handle.
    struct ExpressionOperand {
        ExpressionFamily family = ExpressionFamily::Integer;
        const void* expression = nullptr;

        ExpressionOperand() noexcept = default;
        explicit ExpressionOperand(const Model::IntExpr& e) noexcept
            : family(ExpressionFamily::Integer), expression(&e) {}
        explicit ExpressionOperand(const Model::BoolExpr& e) noexcept
            : family(ExpressionFamily::Boolean), expression(&e) {}
#ifdef GECODE_HAS_SET_VARS
        explicit ExpressionOperand(const Model::SetExpr& e) noexcept : family(ExpressionFamily::Set), expression(&e) {}
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        explicit ExpressionOperand(const Model::FloatExpr& e) noexcept
            : family(ExpressionFamily::Float), expression(&e) {}
#endif

        const Model::IntExpr&
        integer() const noexcept {
            assert(family == ExpressionFamily::Integer);
            return *static_cast<const Model::IntExpr*>(expression);
        }
        const Model::BoolExpr&
        boolean() const noexcept {
            assert(family == ExpressionFamily::Boolean);
            return *static_cast<const Model::BoolExpr*>(expression);
        }
#ifdef GECODE_HAS_SET_VARS
        const Model::SetExpr&
        set() const noexcept {
            assert(family == ExpressionFamily::Set);
            return *static_cast<const Model::SetExpr*>(expression);
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        const Model::FloatExpr&
        floating() const noexcept {
            assert(family == ExpressionFamily::Float);
            return *static_cast<const Model::FloatExpr*>(expression);
        }
#endif
        /// Return the compound node of the expression, or nullptr for a leaf.
        const void*
        node() const noexcept {
            switch (family) {
            case ExpressionFamily::Integer:
                return Access::compound(integer()) ? Access::spill(integer())->node.get() : nullptr;
            case ExpressionFamily::Boolean:
                return Access::node(boolean()).get();
#ifdef GECODE_HAS_SET_VARS
            case ExpressionFamily::Set:
                return Access::node(set()).get();
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            case ExpressionFamily::Float:
                return Access::compound(floating()) ? Access::spill(floating())->node.get() : nullptr;
#endif
            default:
                GECODE_NEVER;
                return nullptr;
            }
        }
    };

    /// Which operands of a node a walk recurses into.
    enum class OperandView : unsigned char {
        /// Every operand that validation visits.
        Structural,
        /// The operands that legalization lowers: the compound side of a
        /// Boolean float relation counts only through float_affine.
        Lowered
    };

    /// Call \a visit with \a expression when it is compound.
    template <class Expression, class Visit>
    void
    visit_compound(const Expression& expression, Visit& visit) {
        const ExpressionOperand operand(expression);
        if (operand.node() != nullptr)
            visit(operand);
    }

    /// Call \a visit with each compound operand of \a node, in walk order.
    template <class Visit>
    void
    for_each_operand(const IntExpressionNode& node, Visit& visit) {
        using Kind = IntExpressionNode::Kind;
        switch (node.kind) {
        case Kind::Ite:
            visit_compound(node.condition, visit);
            break;
#ifdef GECODE_HAS_SET_VARS
        case Kind::SetCardinality:
        case Kind::SetMin:
        case Kind::SetMax:
            visit_compound(node.set, visit);
            break;
#endif
        default:
            break;
        }
        for (const auto& input : node.inputs)
            visit_compound(input, visit);
    }

#ifdef GECODE_HAS_FLOAT_VARS
    /// Call \a visit with the compound operands of the float relation side
    /// \a side that float_affine lowers.
    template <class Visit>
    void
    for_each_lowered_float_side(const Model::FloatExpr& side, Visit& visit) {
        if (!Access::compound(side))
            return;
        const auto& node = *Access::spill(side)->node;
        if (node.kind != FloatExpressionNode::Kind::Sum) {
            visit(ExpressionOperand(side));
            return;
        }
        for (const auto& input : node.inputs)
            visit_compound(input, visit);
    }
#endif

    /// Call \a visit with each compound operand of \a node, in walk order.
    template <class Visit>
    void
    for_each_operand(const BoolExpressionNode& node, OperandView view, Visit& visit) {
        using Kind = BoolExpressionNode::Kind;
        switch (node.kind) {
        case Kind::Not:
            visit_compound(node.as<BoolNotNode>().operand, visit);
            break;
        case Kind::And:
        case Kind::Or:
        case Kind::Xor:
        case Kind::Equal:
        case Kind::NotEqual:
        case Kind::Imply:
        case Kind::ReverseImply: {
            const auto& binary = node.as<BoolBinaryNode>();
            visit_compound(binary.left, visit);
            visit_compound(binary.right, visit);
            break;
        }
        case Kind::IntRelation: {
            const auto& relation = node.as<BoolIntRelationNode>().relation;
            visit_compound(Access::left(relation), visit);
            visit_compound(Access::right(relation), visit);
            break;
        }
        case Kind::IntDomain:
            visit_compound(node.as<BoolIntDomainNode>().integer, visit);
            break;
        case Kind::Element: {
            const auto& element = node.as<BoolElementNode>();
            for (const auto& choice : element.choices)
                visit_compound(choice, visit);
            visit_compound(element.index, visit);
            break;
        }
#ifdef GECODE_HAS_FLOAT_VARS
        case Kind::FloatRelation: {
            const auto& relation = node.as<BoolFloatRelationNode>().relation;
            if (view == OperandView::Lowered) {
                for_each_lowered_float_side(Access::left(relation), visit);
                for_each_lowered_float_side(Access::right(relation), visit);
            } else {
                visit_compound(Access::left(relation), visit);
                visit_compound(Access::right(relation), visit);
            }
            break;
        }
        case Kind::FloatDomain:
            visit_compound(node.as<BoolFloatDomainNode>().floating, visit);
            break;
        case Kind::FloatRange:
            visit_compound(node.as<BoolFloatRangeNode>().floating, visit);
            break;
#endif
#ifdef GECODE_HAS_SET_VARS
        case Kind::SetRelation: {
            const auto& relation = node.as<BoolSetRelationNode>().relation;
            visit_compound(Access::left(relation), visit);
            visit_compound(Access::right(relation), visit);
            break;
        }
        case Kind::SetDomain:
            visit_compound(node.as<BoolSetDomainNode>().set, visit);
            break;
        case Kind::SetMixed: {
            const auto& mixed = node.as<BoolSetMixedNode>();
            visit_compound(mixed.set, visit);
            visit_compound(mixed.integer, visit);
            break;
        }
#endif
        }
    }

#ifdef GECODE_HAS_SET_VARS
    /// Call \a visit with each compound operand of \a node, in walk order.
    template <class Visit>
    void
    for_each_operand(const SetExpressionNode& node, Visit& visit) {
        using Kind = SetExpressionNode::Kind;
        switch (node.kind) {
        case Kind::Constant:
            break;
        case Kind::Singleton:
            visit_compound(node.integer, visit);
            break;
        case Kind::Complement:
            visit_compound(node.left, visit);
            break;
        default:
            visit_compound(node.left, visit);
            visit_compound(node.right, visit);
            break;
        }
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    /// Call \a visit with each compound operand of \a node, in walk order.
    template <class Visit>
    void
    for_each_operand(const FloatExpressionNode& node, Visit& visit) {
        for (const auto& input : node.inputs)
            visit_compound(input, visit);
    }
#endif

    /// Call \a visit with each compound operand of the compound \a operand,
    /// in the order the walks recurse into them.
    template <class Visit>
    void
    for_each_operand(ExpressionOperand operand, OperandView view, Visit visit) {
        switch (operand.family) {
        case ExpressionFamily::Integer:
            for_each_operand(*Access::spill(operand.integer())->node, visit);
            break;
        case ExpressionFamily::Boolean:
            for_each_operand(*Access::node(operand.boolean()), view, visit);
            break;
#ifdef GECODE_HAS_SET_VARS
        case ExpressionFamily::Set:
            for_each_operand(*Access::node(operand.set()), visit);
            break;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        case ExpressionFamily::Float:
            for_each_operand(*Access::spill(operand.floating())->node, visit);
            break;
#endif
        default:
            GECODE_NEVER;
        }
    }

    /// A pending operand of post_order_operands.
    struct OperandFrame {
        ExpressionOperand operand;
        /// Whether the operands of \a operand are already pushed.
        bool expanded = false;
    };
    using OperandFrames = Support::DynamicStack<OperandFrame, Region>;

    /// Push the compound operands of \a operand onto \a frames, reversed so
    /// that they pop in walk order.
    inline void
    push_operands(OperandFrames& frames, ExpressionOperand operand, OperandView view) {
        const int first = frames.entries();
        for_each_operand(operand, view, [&](ExpressionOperand child) { frames.push({child, false}); });
        for (int i = first, j = frames.entries() - 1; i < j; ++i, --j)
            std::swap(frames[i], frames[j]);
    }

    /**
     * Call \a finish on each compound operand below the compound \a root
     * for which \a done is false, operands before the nodes that use them.
     *
     * \a finish must make \a done true for its operand. The pending work
     * lives in a Region, so stack use does not grow with depth. \a root
     * itself is not finished.
     */
    template <class Done, class Finish>
    void
    post_order_operands(ExpressionOperand root, OperandView view, Done done, Finish finish) {
        Region region;
        OperandFrames frames(region);
        push_operands(frames, root, view);
        while (!frames.empty()) {
            const OperandFrame frame = frames.pop();
            if (done(frame.operand))
                continue;
            if (frame.expanded) {
                finish(frame.operand);
                continue;
            }
            frames.push({frame.operand, true});
            push_operands(frames, frame.operand, view);
        }
    }

    /// Return the node of \a expression when it is a sum, otherwise null.
    inline const IntExpressionNode*
    sum_node(const Model::IntExpr& expression) noexcept {
        if (!Access::compound(expression))
            return nullptr;
        const IntExpressionNode* node = Access::spill(expression)->node.get();
        return node->kind == IntExpressionNode::Kind::Sum ? node : nullptr;
    }

    /// A sum within the region that collect_linear walks.
    struct SumUse {
        const IntExpressionNode* node;
        /// The sums of the positive and of the negative path multipliers
        /// collected from the uses visited so far.
        std::int64_t positive;
        std::int64_t negative;
        /// The uses within the region not yet visited.
        int uses;
    };

    /**
     * Add the path multipliers \a positive and \a negative, scaled by
     * \a weight, to \a to_positive and \a to_negative.
     */
    inline void
    add_scaled_use(std::int64_t positive, std::int64_t negative, int weight, std::int64_t& to_positive,
                   std::int64_t& to_negative, const char* where) {
        if (weight < 0)
            std::swap(positive, negative);
        const std::int64_t magnitude = weight < 0 ? -static_cast<std::int64_t>(weight) : weight;
        to_positive = checked_add(to_positive, checked_multiply(positive, magnitude, where), where);
        to_negative = checked_add(to_negative, checked_multiply(negative, magnitude, where), where);
    }

    /**
     * Walk the linear of \a left minus \a right (or \a left alone) as
     * MiniModel fills it, with nested sums flattened. Call \a leaf with
     * each other input, the sum of the positive path multipliers that reach
     * it, and the sum of the magnitudes of the negative ones.
     *
     * A nested sum is visited once, after all its uses within the region, so
     * shared sums cost no more than their edges. The walk needs no recursion.
     */
    template <class Leaf>
    void
    collect_linear(const Model::IntExpr& left, const Model::IntExpr* right, const char* where, Leaf leaf) {
        const IntExpressionNode* const roots[2] = {sum_node(left), right == nullptr ? nullptr : sum_node(*right)};
        if (roots[0] == nullptr)
            leaf(left, 1, 0);
        if (right != nullptr && roots[1] == nullptr)
            leaf(*right, 0, 1);
        if (roots[0] == nullptr && roots[1] == nullptr)
            return;
        Region region;
        Support::DynamicStack<SumUse, Region> sums(region);
        Support::DynamicStack<int, Region> pending(region);
        PointerMap<IntExpressionNode, int> index;
        for (int side = 0; side < 2; ++side) {
            if (roots[side] == nullptr)
                continue;
            const int* known = index.find(roots[side]);
            const int i = known != nullptr ? *known : sums.entries();
            if (known == nullptr) {
                index.insert(roots[side], i);
                pending.push(i);
                sums.push({roots[side], 0, 0, 0});
            }
            ++(side == 0 ? sums[i].positive : sums[i].negative);
        }
        const int root_count = sums.entries();
        // Collect the nested sums and count their uses within the region.
        while (!pending.empty()) {
            const IntExpressionNode& node = *sums[pending.pop()].node;
            for (const auto& input : node.inputs) {
                const IntExpressionNode* child = sum_node(input);
                if (child == nullptr)
                    continue;
                if (int* known = index.find(child)) {
                    ++sums[*known].uses;
                } else {
                    index.insert(child, sums.entries());
                    pending.push(sums.entries());
                    sums.push({child, 0, 0, 1});
                }
            }
        }
        // Visit each sum once all its uses have added to its multipliers.
        for (int i = 0; i < root_count; ++i)
            if (sums[i].uses == 0)
                pending.push(i);
        while (!pending.empty()) {
            const SumUse use = sums[pending.pop()];
            for (std::size_t i = 0; i < use.node->inputs.size(); ++i) {
                const Model::IntExpr& input = use.node->inputs[i];
                const IntExpressionNode* child = sum_node(input);
                int* known = child == nullptr ? nullptr : index.find(child);
                if (known == nullptr) {
                    std::int64_t positive = 0, negative = 0;
                    add_scaled_use(use.positive, use.negative, use.node->weights[i], positive, negative, where);
                    leaf(input, positive, negative);
                    continue;
                }
                SumUse& nested = sums[*known];
                add_scaled_use(use.positive, use.negative, use.node->weights[i], nested.positive, nested.negative,
                               where);
                if (--nested.uses == 0)
                    pending.push(*known);
            }
        }
    }

    /// Counts one level of a recursive expression walk.
    class DepthScope {
        unsigned& depth;

    public:
        explicit DepthScope(unsigned& d) noexcept : depth(d) {
            ++depth;
        }
        ~DepthScope() {
            --depth;
        }
        DepthScope(const DepthScope&) = delete;
        DepthScope& operator=(const DepthScope&) = delete;
    };

    /// Restarts the depth of a walk for an iterative pass and restores it.
    class DepthReset {
        unsigned& depth;
        unsigned saved;

    public:
        explicit DepthReset(unsigned& d) noexcept : depth(d), saved(d) {
            depth = 0;
        }
        ~DepthReset() {
            depth = saved;
        }
        DepthReset(const DepthReset&) = delete;
        DepthReset& operator=(const DepthReset&) = delete;
    };

    /**
     * Validates integer, Boolean, set and float expressions for posting or
     * compilation, reporting misuse at \a where.
     *
     * \a seen holds the nodes already validated, so a node shared within or
     * across the expressions given to one validator is validated once.
     */
    struct ExpressionValidator {
        const Store& store;
        const char* where;
        ExpressionNodeSet& seen;
        unsigned depth = 0;

        /// The sums whose linear is already checked.
        PointerMap<IntExpressionNode, bool> checked_sums;

        void integer(const Model::IntExpr&);
        /// Validate \a expression, which legalization posts as a linear.
        void materialized_integer(const Model::IntExpr&);
        /// Validate both sides of \a relation and the linear of their difference.
        void integer_relation(const Model::IntRelation&);
        void boolean(const Model::BoolExpr&);
#ifdef GECODE_HAS_SET_VARS
        void set(const Model::SetExpr&);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        void floating(const Model::FloatExpr&);
#endif
        /// Validate the expression \a operand.
        void validate(ExpressionOperand operand);
        /// At the recursion limit, validate the operands below the compound
        /// \a operand iteratively.
        void validate_deep_operands(ExpressionOperand operand);
    };

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
