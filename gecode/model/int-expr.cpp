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
#include <gecode/model/posting-internal.hpp>
#include <gecode/model/expression-walk.hpp>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <optional>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    Model::IntAux
    expr(Model& model, Model::IntExpr expression, const ModelExprPropLevels& levels) {
        if (!levels.valid())
            throw ModelInvalidArgument("expr(Model): unsupported propagation level");
        if (Access::compound(expression))
            return ModelDetail::IntExpressionRecorder::materialize(model, std::move(expression), levels);
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "expr(Model)");
        ModelDetail::NormalizedIntExpr normalized =
            ModelDetail::IntNormalizer::normalize(s, expression, nullptr, "expr(Model)");
        ModelDetail::check_native_linear(s, expression, nullptr, ModelDetail::LinearResult::Fresh, "expr(Model)");
        if (normalized.terms.size() == 1 && !normalized.terms[0].boolean && normalized.terms[0].coefficient == 1 &&
            normalized.constant == 0)
            return Access::make<Model::IntAux>(normalized.terms[0].id);
        if (normalized.terms.size() >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("expr(Model): too many affine terms");

        ModelDetail::WideSum lower(normalized.constant), upper(normalized.constant);
        for (const auto& term : normalized.terms) {
            const int min = term.boolean ? 0 : s.int_domains[term.variable].min;
            const int max = term.boolean ? 1 : s.int_domains[term.variable].max;
            if (term.coefficient >= 0) {
                lower.add(static_cast<std::int64_t>(term.coefficient) * min);
                upper.add(static_cast<std::int64_t>(term.coefficient) * max);
            } else {
                lower.add(static_cast<std::int64_t>(term.coefficient) * max);
                upper.add(static_cast<std::int64_t>(term.coefficient) * min);
            }
        }
        // Like MiniModel, clamp the bounds and leave the excess to the linear.
        ModelDetail::StoreEdit edit(s, "expr(Model)");
        ModelDetail::append_bool_views(edit, s, normalized);
        const std::uint32_t result = edit.append_variables(
            s.int_domains, s.int_retained, 1, ModelDetail::IntDomain{lower.clamped(), upper.clamped()}, false);
        if (!normalized.terms.empty()) {
            const std::uint32_t first = edit.reserve(s.linear_terms, normalized.terms.size() + 1);
            for (const auto& term : normalized.terms)
                s.linear_terms.push_back({term.variable, term.coefficient});
            s.linear_terms.push_back({result, -1});
            const std::uint32_t linear = edit.reserve(s.linears, 1);
            s.linears.push_back(
                {first, static_cast<std::uint32_t>(normalized.terms.size() + 1), static_cast<unsigned char>(IRT_EQ),
                 static_cast<unsigned char>(normalized.terms.size() <= 2 ? levels.linear2 : levels.linear),
                 static_cast<int>(-normalized.constant)});
            (void)edit.append_operation(ModelDetail::OperationKind::Linear, linear);
        }
        edit.commit();
        return Access::make<Model::IntAux>(ModelDetail::make_handle(s.origin, result));
    }

    void
    ModelDetail::IntExpressionRecorder::validate(const Store& s, const Model::IntExpr& expression, const char* where,
                                                 ExpressionNodeSet& seen) {
        ExpressionValidator{s, where, seen}.integer(expression);
    }

    void
    ModelDetail::IntExpressionRecorder::validate_materialized(const Store& s, const Model::IntExpr& expression,
                                                              const char* where, ExpressionNodeSet& seen) {
        ExpressionValidator{s, where, seen}.materialized_integer(expression);
    }

    void
    ModelDetail::ExpressionValidator::materialized_integer(const Model::IntExpr& expression) {
        integer(expression);
        if (Access::compound(expression)) {
            const IntExpressionNode* root = sum_node(expression);
            if (root == nullptr || checked_sums.find(root) != nullptr)
                return;
            checked_sums.insert(root, true);
        }
        check_native_linear(store, expression, nullptr, LinearResult::Fresh, where);
    }

    void
    ModelDetail::ExpressionValidator::integer_relation(const Model::IntRelation& relation) {
        integer(Access::left(relation));
        integer(Access::right(relation));
        check_native_linear(store, Access::left(relation), &Access::right(relation), LinearResult::None, where);
    }

    namespace {
        /**
         * A view of a checked linear, a variable or a compound operand, with
         * the sums of its positive and of its negative raw coefficients.
         */
        struct LinearOccurrence {
            /// The compound operand, or null for a variable.
            const void* node;
            std::uint64_t id;
            bool boolean;
            std::int64_t positive;
            std::int64_t negative;
            /// The largest magnitude of the view.
            int magnitude;
            bool assigned;
        };
        using LinearOccurrences = Support::DynamicStack<LinearOccurrence, Region>;

        bool
        occurrence_less(const LinearOccurrence& a, const LinearOccurrence& b) {
            const auto x = reinterpret_cast<std::uintptr_t>(a.node), y = reinterpret_cast<std::uintptr_t>(b.node);
            return x < y || (x == y && (a.boolean < b.boolean || (a.boolean == b.boolean && a.id < b.id)));
        }

        /// Return \a a plus \a b, both nonnegative, saturated at the int64 maximum.
        std::int64_t
        saturated_sum(std::int64_t a, std::int64_t b) {
            return a > std::numeric_limits<std::int64_t>::max() - b ? std::numeric_limits<std::int64_t>::max() : a + b;
        }

        /// Return \a a times \a b, both nonnegative, saturated at the int64 maximum.
        std::int64_t
        saturated_product(std::int64_t a, std::int64_t b) {
            return b != 0 && a > std::numeric_limits<std::int64_t>::max() / b ? std::numeric_limits<std::int64_t>::max()
                                                                              : a * b;
        }

        /// The raw occurrences of a checked linear and the bounds they give.
        struct LinearBounds {
            const ModelDetail::Store& store;
            const char* where;
            LinearOccurrences occurrences;
            ModelDetail::WideSum constant;
            /// The sum over occurrences of coefficient times largest magnitude,
            /// saturated at the int64 maximum.
            std::int64_t size = 0;
            /// The sums of all positive and of all negative raw coefficients.
            std::int64_t positive = 0, negative = 0;
            /// The sum of the raw coefficient magnitudes of Boolean views.
            std::int64_t boolean = 0;
            bool has_boolean = false;
            /// Whether an integer variable or compound operand occurs.
            bool has_integer = false;
            /// Whether the occurrences are sorted by view.
            bool sorted = false;

            LinearBounds(const ModelDetail::Store& s, const char* location, Region& region)
                : store(s), where(location), occurrences(region) {}

            /**
             * Add an occurrence of a view of largest \a magnitude. Like the
             * native linear, the per-view check only bounds the merged
             * coefficient of an \a assigned view.
             */
            void
            add(const void* node, std::uint64_t id, bool is_boolean, std::int64_t up, std::int64_t down, int magnitude,
                bool assigned) {
                using ModelDetail::checked_add;
                occurrences.push({node, id, is_boolean, up, down, magnitude, assigned});
                positive = checked_add(positive, up, where);
                negative = checked_add(negative, down, where);
                const std::int64_t both = checked_add(up, down, where);
                size = saturated_sum(size, saturated_product(both, magnitude));
                if (is_boolean) {
                    has_boolean = true;
                    boolean = checked_add(boolean, both, where);
                } else {
                    has_integer = true;
                }
            }

            /// Add \a input, reached by paths of multipliers summing to
            /// \a up and to minus \a down.
            void
            leaf(const Model::IntExpr& input, std::int64_t up, std::int64_t down) {
                if (Access::compound(input)) {
                    add(Access::spill(input)->node.get(), 0, false, up, down, Int::Limits::max, false);
                    return;
                }
                constant.add(ModelDetail::checked_multiply(Access::constant(input), up - down, where));
                for (std::size_t i = 0; i < Access::size(input); ++i) {
                    const auto& term = Access::term(input, i);
                    const bool positive_term = term.coefficient > 0;
                    const std::int64_t coefficient =
                        positive_term ? term.coefficient : ModelDetail::checked_multiply(term.coefficient, -1, where);
                    const std::int64_t term_up =
                        ModelDetail::checked_multiply(positive_term ? up : down, coefficient, where);
                    const std::int64_t term_down =
                        ModelDetail::checked_multiply(positive_term ? down : up, coefficient, where);
                    const std::uint32_t index = ModelDetail::handle_index(term.id);
                    if (term.boolean) {
                        const ModelDetail::BoolDomain& domain = store.bool_domains[index];
                        add(nullptr, term.id, true, term_up, term_down, 1, domain.min == domain.max);
                    } else {
                        const ModelDetail::IntDomain& domain = store.int_domains[index];
                        add(nullptr, term.id, false, term_up, term_down, std::max(-domain.min, domain.max),
                            domain.min == domain.max);
                    }
                }
            }

            /// Call \a visit with each view, its raw coefficient sums and its largest magnitude.
            template <class Visit>
            void
            views(Visit visit) {
                if (occurrences.empty())
                    return;
                LinearOccurrence* const first = &occurrences[0];
                LinearOccurrence* const last = first + occurrences.entries();
                if (!sorted)
                    std::sort(first, last, occurrence_less);
                sorted = true;
                for (const LinearOccurrence* group = first; group != last;) {
                    std::int64_t up = 0, down = 0;
                    const LinearOccurrence* next = group;
                    for (; next != last && !occurrence_less(*group, *next); ++next) {
                        up = ModelDetail::checked_add(up, next->positive, where);
                        down = ModelDetail::checked_add(down, next->negative, where);
                    }
                    visit(*group, up, down);
                    group = next;
                }
            }

            /**
             * Throw unless every unassigned view has raw coefficient sums
             * and every assigned view a merged coefficient within the limits.
             */
            void
            check_views() {
                if (positive <= Int::Limits::max && negative <= Int::Limits::max)
                    return;
                views([this](const LinearOccurrence& view, std::int64_t up, std::int64_t down) {
                    const bool within = view.assigned ? std::max(up, down) - std::min(up, down) <= Int::Limits::max
                                                      : up <= Int::Limits::max && down <= Int::Limits::max;
                    if (!within)
                        throw ModelLimitExceeded(std::string(where) + ": coefficient outside Gecode integer limits");
                });
            }

            /// Return the largest coefficient times magnitude of an unassigned view, after merging.
            std::int64_t
            largest_view() {
                std::int64_t largest = 0;
                views([&largest](const LinearOccurrence& view, std::int64_t up, std::int64_t down) {
                    if (!view.assigned)
                        largest = std::max(largest,
                                           saturated_product(std::max(up, down) - std::min(up, down), view.magnitude));
                });
                return largest;
            }
        };

        /**
         * Whether the affine \a left minus \a right (or \a left alone) passes
         * every check of check_native_linear by plain totals. Its raw
         * coefficients sum within the limits, so those of every view do, and
         * its magnitude sum is within half the range, so counting a view twice
         * stays within it. Otherwise the full check decides.
         */
        bool
        small_affine(const ModelDetail::Store& store, const Model::IntExpr& left, const Model::IntExpr* right,
                     ModelDetail::LinearResult result) {
            constexpr std::int64_t limit = Int::Limits::max;
            constexpr std::int64_t half_range = (std::numeric_limits<std::int64_t>::max() - 1) / 2;
            std::int64_t positive = 0, negative = 0, size = 0, boolean = 0, constant = 0;
            bool has_integer = result == ModelDetail::LinearResult::Fresh;
            for (int side = 0; side < (right == nullptr ? 1 : 2); ++side) {
                const Model::IntExpr& expression = side == 0 ? left : *right;
                if (Access::compound(expression) || Access::magnitude(expression) > limit)
                    return false;
                const std::int64_t c = Access::constant(expression);
                if (c < -limit || c > limit)
                    return false;
                constant += side == 0 ? c : -c;
                for (std::size_t i = 0; i < Access::size(expression); ++i) {
                    const auto& term = Access::term(expression, i);
                    if (term.coefficient < -limit || term.coefficient > limit)
                        return false;
                    const std::int64_t a = term.coefficient < 0 ? -term.coefficient : term.coefficient;
                    std::int64_t& total = (term.coefficient > 0) == (side == 0) ? positive : negative;
                    total += a;
                    if (total > limit)
                        return false;
                    std::int64_t magnitude = 1;
                    if (term.boolean) {
                        boolean += a;
                    } else {
                        const ModelDetail::IntDomain& domain = store.int_domains[ModelDetail::handle_index(term.id)];
                        magnitude = std::max(-domain.min, domain.max);
                        has_integer = true;
                    }
                    size += a * magnitude;
                    if (size > half_range)
                        return false;
                }
            }
            if (constant < 0)
                constant = -constant;
            if (constant > limit)
                return false;
            size += constant + (result == ModelDetail::LinearResult::Fresh ? limit : 0);
            if (size > half_range)
                return false;
            return boolean == 0 || (has_integer ? boolean : boolean + constant) <= limit / 2;
        }
    } // namespace

    void
    ModelDetail::check_magnitude(const Model::IntExpr& left, const Model::IntExpr* right, const char* where) {
        const std::uint32_t magnitude =
            std::max(Access::magnitude(left), right == nullptr ? std::uint32_t{1} : Access::magnitude(*right));
        if (magnitude > static_cast<std::uint32_t>(Int::Limits::max))
            throw ModelLimitExceeded(std::string(where) + ": coefficient outside Gecode integer limits");
    }

    void
    ModelDetail::check_native_linear(const Store& store, const Model::IntExpr& left, const Model::IntExpr* right,
                                     LinearResult result, const char* where) {
        if (small_affine(store, left, right, result))
            return;
        Region region;
        LinearBounds bounds(store, where, region);
        collect_linear(left, right, where, [&](const Model::IntExpr& input, std::int64_t up, std::int64_t down) {
            bounds.leaf(input, up, down);
        });
        if (!bounds.constant.within(Int::Limits::min, Int::Limits::max))
            throw Int::OutOfLimits(where);
        check_magnitude(left, right, where);
        // Conservative bounds under which no native linear overflows.
        const std::int64_t constant = bounds.constant.value() < 0 ? -bounds.constant.value() : bounds.constant.value();
        std::int64_t size = saturated_sum(bounds.size, constant);
        if (result == LinearResult::Fresh)
            size = saturated_sum(size, Int::Limits::max);
        constexpr std::int64_t size_limit = std::numeric_limits<std::int64_t>::max() - 1;
        if (size > size_limit)
            throw ModelLimitExceeded(std::string(where) + ": linear outside Gecode integer limits");
        bounds.check_views();
        // The native precision check can count one unassigned view twice,
        // which only matters when the sum is beyond half the range.
        if (size > size_limit / 2) {
            std::int64_t largest = bounds.largest_view();
            if (result == LinearResult::Fresh)
                largest = std::max<std::int64_t>(largest, Int::Limits::max);
            if (saturated_sum(size, largest) > size_limit)
                throw ModelLimitExceeded(std::string(where) + ": linear outside Gecode integer limits");
        }
        if (bounds.has_boolean) {
            const bool integer_part = bounds.has_integer || result == LinearResult::Fresh;
            const std::int64_t boolean = integer_part ? bounds.boolean : checked_add(bounds.boolean, constant, where);
            if (boolean > Int::Limits::max / 2)
                throw ModelLimitExceeded(std::string(where) + ": Boolean linear outside Gecode integer limits");
        }
    }

    void
    ModelDetail::ExpressionValidator::validate(ExpressionOperand operand) {
        switch (operand.family) {
        case ExpressionFamily::Integer:
            integer(operand.integer());
            break;
        case ExpressionFamily::Boolean:
            boolean(operand.boolean());
            break;
#ifdef GECODE_HAS_SET_VARS
        case ExpressionFamily::Set:
            set(operand.set());
            break;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        case ExpressionFamily::Float:
            floating(operand.floating());
            break;
#endif
        default:
            GECODE_NEVER;
        }
    }

    void
    ModelDetail::ExpressionValidator::validate_deep_operands(ExpressionOperand operand) {
        if (depth < expression_recursion_limit)
            return;
        DepthReset reset(depth);
        post_order_operands(
            operand, OperandView::Structural,
            [&](ExpressionOperand child) { return seen.find(child.node()) != nullptr; },
            [&](ExpressionOperand child) { validate(child); });
    }

    void
    ModelDetail::ExpressionValidator::integer(const Model::IntExpr& expression) {
        if (!Access::valid(expression))
            throw Int::ArgumentSizeMismatch(where);
        if (!Access::compound(expression)) {
            (void)IntNormalizer::normalize(store, expression, nullptr, where);
            return;
        }
        const auto* identity = Access::spill(expression)->node.get();
        if (seen.find(identity) != nullptr)
            return;
        validate_deep_operands(ExpressionOperand(expression));
        DepthScope scope(depth);
        const auto& node = *identity;
        using Kind = IntExpressionNode::Kind;
        const auto limit = static_cast<std::size_t>(std::numeric_limits<int>::max());
        if (node.inputs.size() > limit || node.values.size() > limit || node.weights.size() > limit)
            throw ModelLimitExceeded(std::string(where) + ": too many operands");
        switch (node.kind) {
        case Kind::Sum:
            if (node.inputs.size() != node.weights.size())
                throw Int::ArgumentSizeMismatch(where);
            break;
        case Kind::Min:
        case Kind::Max:
            if (node.inputs.empty() || (!node.parameter && node.inputs.size() != 2))
                throw Int::TooFewArguments(where);
            break;
        case Kind::Times:
        case Kind::Div:
        case Kind::Mod:
            if (node.inputs.size() != 2)
                throw Int::ArgumentSizeMismatch(where);
            break;
        case Kind::Abs:
        case Kind::Sqr:
        case Kind::Sqrt:
            if (node.inputs.size() != 1)
                throw Int::ArgumentSizeMismatch(where);
            break;
        case Kind::IntElement:
            if (node.parameter <= 0 || static_cast<std::size_t>(node.parameter) + 1 != node.inputs.size())
                throw Int::TooFewArguments(where);
            break;
        case Kind::ConstantElement:
            if (node.values.empty())
                throw Int::TooFewArguments(where);
            if (node.inputs.size() != 1)
                throw Int::ArgumentSizeMismatch(where);
            for (int value : node.values)
                Int::Limits::check(value, where);
            break;
        case Kind::Pow:
            if (node.inputs.size() != 1)
                throw Int::ArgumentSizeMismatch(where);
            if (node.parameter < 0)
                throw Int::OutOfLimits(where);
            break;
        case Kind::NRoot:
            if (node.inputs.size() != 1)
                throw Int::ArgumentSizeMismatch(where);
            if (node.parameter <= 0)
                throw Int::OutOfLimits(where);
            break;
        case Kind::Ite:
            if (node.inputs.size() != 2)
                throw Int::ArgumentSizeMismatch(where);
            boolean(node.condition);
            break;
#ifdef GECODE_HAS_SET_VARS
        case Kind::SetCardinality:
        case Kind::SetMin:
        case Kind::SetMax:
            set(node.set);
            break;
#endif
        default:
            break;
        }
        for (const auto& input : node.inputs)
            if (node.kind == Kind::Sum)
                integer(input);
            else
                materialized_integer(input);
        seen.insert(identity, true);
    }

    std::uint64_t
    ModelDetail::IntExpressionRecorder::append(Store& s, IntExpressionRecord record, bool materialize,
                                               const char* location) {
        StoreEdit edit(s, location);
        auto& records = edit.family(s.core).int_expressions;
        record.result = 0;
        if (materialize)
            record.result = edit.append_variables(s.int_domains, s.int_retained, 1,
                                                  IntDomain{Int::Limits::min, Int::Limits::max}, false);
        const std::uint64_t result = make_handle(s.origin, record.result);
        const std::uint32_t index = edit.reserve(records, 1);
        records.push_back(std::move(record));
        (void)edit.append_operation(OperationKind::IntExpression, index);
        edit.commit();
        return result;
    }

    Model::IntAux
    ModelDetail::IntExpressionRecorder::materialize(Model& model, Model::IntExpr expression,
                                                    const ModelExprPropLevels& levels) {
        Store& s = construction_store(Access::store(model), "expr(Model)");
        if (!levels.valid())
            throw ModelInvalidArgument("expr(Model): unsupported propagation level");
        ExpressionNodeSet seen;
        validate_materialized(s, expression, "expr(Model)", seen);
        const std::uint64_t result = append(s,
                                            {std::move(expression),
                                             {},
                                             0,
                                             0,
                                             IntExpressionUse::Materialize,
                                             IRT_EQ,
                                             static_cast<unsigned char>(RM_EQV),
                                             0,
                                             levels},
                                            true, "expr(Model)");
        return Access::make<Model::IntAux>(result);
    }

    void
    ModelDetail::IntExpressionRecorder::relation(Model& model, const Model::IntRelation& relation,
                                                 const Model::Reify* reification, const ModelExprPropLevels& levels) {
        Store& s = construction_store(Access::store(model), "rel(Model, compound)");
        if (!levels.valid())
            throw ModelInvalidArgument("rel(Model, compound): unsupported propagation level");
        ExpressionNodeSet seen;
        ExpressionValidator{s, "rel(Model, compound)", seen}.integer_relation(relation);
        validate_relation(Access::relation(relation), "rel(Model, compound)");
        unsigned char mode = static_cast<unsigned char>(RM_EQV), literal = 0;
        std::uint32_t control = 0;
        if (reification) {
            ReificationValidator::validate(s, *reification, "rel(Model, compound)");
            mode = Access::mode(*reification);
            literal = Access::literal(*reification);
            control = handle_index(Access::control(*reification));
        }
        (void)append(s,
                     {Access::left(relation), Access::right(relation), 0, control,
                      reification ? IntExpressionUse::Reify : IntExpressionUse::Relation, Access::relation(relation),
                      mode, literal, levels},
                     false, "rel(Model, compound)");
    }

    void
    ModelDetail::BoolExpressionRecorder::validate(const Store& s, const Model::BoolExpr& value, const char* where,
                                                  ExpressionNodeSet& seen) {
        ExpressionValidator{s, where, seen}.boolean(value);
    }

    void
    ModelDetail::ExpressionValidator::boolean(const Model::BoolExpr& value) {
        if (!Access::node(value)) {
            construction_validate<BoolFamily>(store, value.id(), where);
            return;
        }
        const auto* identity = Access::node(value).get();
        if (seen.find(identity) != nullptr)
            return;
        validate_deep_operands(ExpressionOperand(value));
        DepthScope scope(depth);
        using Kind = BoolExpressionNode::Kind;
        const auto& node = *identity;
        switch (node.kind) {
        case Kind::Not:
            boolean(node.as<BoolNotNode>().operand);
            break;
        case Kind::And:
        case Kind::Or:
        case Kind::Xor:
        case Kind::Equal:
        case Kind::NotEqual:
        case Kind::Imply:
        case Kind::ReverseImply: {
            const auto& binary = node.as<BoolBinaryNode>();
            boolean(binary.left);
            boolean(binary.right);
            break;
        }
        case Kind::IntRelation: {
            const auto& relation = node.as<BoolIntRelationNode>().relation;
            integer_relation(relation);
            validate_relation(Access::relation(relation), where);
            break;
        }
        case Kind::IntDomain:
            materialized_integer(node.as<BoolIntDomainNode>().integer);
            break;
        case Kind::Element: {
            const auto& element = node.as<BoolElementNode>();
            if (element.choices.empty())
                throw Int::TooFewArguments(where);
            for (const auto& choice : element.choices)
                boolean(choice);
            materialized_integer(element.index);
            break;
        }
#ifdef GECODE_HAS_FLOAT_VARS
        case Kind::FloatRelation: {
            const auto& relation = node.as<BoolFloatRelationNode>().relation;
            floating(Access::left(relation));
            floating(Access::right(relation));
            break;
        }
        case Kind::FloatDomain: {
            const auto& domain = node.as<BoolFloatDomainNode>();
            floating(domain.floating);
            Float::Limits::check(domain.value, where);
            break;
        }
        case Kind::FloatRange: {
            const auto& range = node.as<BoolFloatRangeNode>();
            floating(range.floating);
            Float::Limits::check(range.min, where);
            Float::Limits::check(range.max, where);
            break;
        }
#endif
#ifdef GECODE_HAS_SET_VARS
        case Kind::SetRelation: {
            const auto& relation = node.as<BoolSetRelationNode>().relation;
            set(Access::left(relation));
            set(Access::right(relation));
            switch (Access::relation(relation)) {
            case SRT_EQ:
            case SRT_NQ:
            case SRT_SUB:
            case SRT_SUP:
            case SRT_DISJOINT:
                break;
            default:
                throw ModelInvalidArgument(std::string(where) + ": unsupported set relation");
            }
            break;
        }
        case Kind::SetDomain: {
            const auto& domain = node.as<BoolSetDomainNode>();
            set(domain.set);
            Set::Limits::check(domain.domain, where);
            switch (domain.relation) {
            case SRT_EQ:
            case SRT_NQ:
            case SRT_SUB:
            case SRT_SUP:
            case SRT_DISJOINT:
            case SRT_COMPLEMENT:
            case SRT_LQ:
            case SRT_LT:
            case SRT_GQ:
            case SRT_GR:
                break;
            default:
                throw ModelInvalidArgument(std::string(where) + ": unsupported set domain relation");
            }
            break;
        }
        case Kind::SetMixed: {
            const auto& mixed = node.as<BoolSetMixedNode>();
            set(mixed.set);
            materialized_integer(mixed.integer);
            validate_relation(mixed.relation, where);
            break;
        }
#endif
        }
        seen.insert(identity, true);
    }

    Model::BoolAux
    ModelDetail::BoolExpressionRecorder::record(Model& model, Model::BoolExpr expression,
                                                const Model::Reify* reification, BoolExpressionUse use,
                                                const ModelExprPropLevels& levels, const char* where) {
        const bool materialize = use == BoolExpressionUse::Materialize;
        if (!levels.valid())
            throw ModelInvalidArgument(std::string(where) + ": unsupported propagation level");
        Store& s = construction_store(Access::store(model), where);
        ExpressionNodeSet seen;
        validate(s, expression, where, seen);
        if (reification)
            ReificationValidator::validate(s, *reification, where);
        if (materialize && !Access::node(expression))
            return Access::make<Model::BoolAux>(expression.id());
        StoreEdit edit(s, where);
        auto& records = edit.family(s.core).bool_expressions;
        std::uint32_t result = 0;
        if (materialize)
            result = edit.append_variables(s.bool_domains, s.bool_retained, 1, BoolDomain{0, 1}, false);
        const std::uint32_t index = edit.reserve(records, 1);
        records.push_back(
            {std::move(expression), reification ? handle_index(Access::control(*reification)) : 0, result, use,
             static_cast<unsigned char>(reification ? Access::mode(*reification) : std::to_underlying(RM_EQV)),
             static_cast<unsigned char>(reification ? Access::literal(*reification) : 0), levels});
        (void)edit.append_operation(OperationKind::BoolExpression, index);
        edit.commit();
        return materialize ? Access::make<Model::BoolAux>(make_handle(s.origin, result)) : Model::BoolAux();
    }

    Model::BoolAux
    expr(Model& model, Model::BoolExpr expression, const ModelExprPropLevels& levels) {
        return ModelDetail::BoolExpressionRecorder::record(model, std::move(expression), nullptr,
                                                           ModelDetail::BoolExpressionUse::Materialize, levels,
                                                           "expr(Model, BoolExpr)");
    }
    void
    rel(Model& model, Model::BoolExpr expression, const ModelExprPropLevels& levels) {
        (void)ModelDetail::BoolExpressionRecorder::record(model, std::move(expression), nullptr,
                                                          ModelDetail::BoolExpressionUse::Post, levels,
                                                          "rel(Model, BoolExpr)");
    }
    void
    rel(Model& model, Model::BoolExpr expression, Model::Reify reification, const ModelExprPropLevels& levels) {
        (void)ModelDetail::BoolExpressionRecorder::record(model, std::move(expression), &reification,
                                                          ModelDetail::BoolExpressionUse::Reify, levels,
                                                          "rel(Model, BoolExpr)");
    }

    void
    rel(Model& model, const Model::IntRelation& relation) {
        rel(model, relation, IPL_DEF);
    }

    void
    rel(Model& model, const Model::IntRelation& relation, IntPropLevel ipl) {
        rel(model, relation, ModelExprPropLevels(ipl));
    }

    namespace {

        /// A validated relation between affine integer expressions, normalized
        /// to one linear record.
        struct AffineRelation {
            ModelDetail::NormalizedIntExpr normalized;
            IntRelType relation;
            int right;
            IntPropLevel ipl;
        };

        /// Throw unless both sides of the scalar \a relation are variables of \a s.
        void
        validate_scalar(const ModelDetail::Store& s, const Model::IntRelation& relation) {
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, Access::terms(Access::left(relation))[0].id,
                                                                       "rel(Model)");
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, Access::terms(Access::right(relation))[0].id,
                                                                       "rel(Model)");
        }

        /// Return \a relation between non-compound expressions, validated
        /// against \a s and normalized.
        AffineRelation
        validated_affine(const ModelDetail::Store& s, const Model::IntRelation& relation,
                         const ModelExprPropLevels& levels) {
            AffineRelation affine;
            affine.normalized = ModelDetail::IntNormalizer::normalize(s, Access::left(relation),
                                                                      &Access::right(relation), "rel(Model)");
            const std::size_t count = affine.normalized.terms.size();
            affine.ipl = count <= 2 ? levels.linear2 : levels.linear;
            affine.relation = Access::relation(relation);
            if (count == 0) {
                const std::int64_t left = Access::constant(Access::left(relation));
                const std::int64_t right = Access::constant(Access::right(relation));
                bool holds;
                switch (Access::relation(relation)) {
                case IRT_EQ:
                    holds = left == right;
                    break;
                case IRT_NQ:
                    holds = left != right;
                    break;
                case IRT_LQ:
                    holds = left <= right;
                    break;
                case IRT_LT:
                    holds = left < right;
                    break;
                case IRT_GQ:
                    holds = left >= right;
                    break;
                case IRT_GR:
                    holds = left > right;
                    break;
                default:
                    throw ModelInvalidArgument("rel(Model): unsupported relation type");
                }
                affine.relation = IRT_EQ;
                affine.right = holds ? 0 : 1;
            } else {
                ModelDetail::WideSum right;
                right.subtract(affine.normalized.constant);
                if (!right.within(Int::Limits::min, Int::Limits::max))
                    throw Int::OutOfLimits("rel(Model)");
                affine.right = static_cast<int>(right.value());
            }
            return affine;
        }

        /// Append the linear of the scalar \a relation within \a edit and
        /// return its record.
        std::uint32_t
        append_scalar(ModelDetail::StoreEdit& edit, ModelDetail::Store& s, const Model::IntRelation& relation,
                      IntPropLevel ipl) {
            const std::uint32_t first = edit.reserve(s.linear_terms, 2);
            s.linear_terms.push_back({ModelDetail::handle_index(Access::terms(Access::left(relation))[0].id), 1});
            s.linear_terms.push_back({ModelDetail::handle_index(Access::terms(Access::right(relation))[0].id), -1});
            const std::uint32_t linear = edit.reserve(s.linears, 1);
            s.linears.push_back(
                {first, 2, static_cast<unsigned char>(Access::relation(relation)), static_cast<unsigned char>(ipl), 0});
            return linear;
        }

        /// Append \a affine with views of its Boolean terms within \a edit and
        /// return its linear record.
        std::uint32_t
        append_affine(ModelDetail::StoreEdit& edit, ModelDetail::Store& s, AffineRelation& affine) {
            ModelDetail::append_bool_views(edit, s, affine.normalized);
            const auto& terms = affine.normalized.terms;
            const std::uint32_t first = edit.reserve(s.linear_terms, terms.size());
            for (const auto& term : terms)
                s.linear_terms.push_back({term.variable, term.coefficient});
            const std::uint32_t linear = edit.reserve(s.linears, 1);
            s.linears.push_back({first, static_cast<std::uint32_t>(terms.size()),
                                 static_cast<unsigned char>(affine.relation), static_cast<unsigned char>(affine.ipl),
                                 affine.right});
            return linear;
        }

        /// A relation over Booleans recorded as one Boolean linear record.
        struct BooleanSum {
            ModelDetail::Pool<ModelDetail::BoolLinearTerm> terms;
            IntRelType relation;
            /// The integer variable when right_variable, a constant otherwise
            int right;
            bool right_variable;
        };

        /**
         * Return \a affine as a sum of at least two Booleans in relation to a
         * constant, or to one integer of coefficient 1 or -1 when the constant
         * is zero. MiniModel posts such a relation as one Boolean linear, where
         * integer views of the Booleans would need a channel each. The bounds
         * of the sum and the right side stay within the integer limits, as the
         * native Boolean linear requires.
         */
        std::optional<BooleanSum>
        boolean_sum(const ModelDetail::Store& s, const AffineRelation& affine) {
            const ModelDetail::NormalizedIntTerm* integer = nullptr;
            std::size_t booleans = 0;
            std::int64_t bound = 1;
            for (const auto& term : affine.normalized.terms) {
                if (term.boolean) {
                    booleans++;
                    bound += std::abs(static_cast<std::int64_t>(term.coefficient));
                } else if (integer == nullptr) {
                    integer = &term;
                } else {
                    return std::nullopt;
                }
            }
            if (booleans < 2)
                return std::nullopt;
            if (integer != nullptr) {
                if (affine.right != 0 || std::abs(integer->coefficient) != 1)
                    return std::nullopt;
                const ModelDetail::IntDomain& domain = s.int_domains[integer->variable];
                bound += std::max(-static_cast<std::int64_t>(domain.min), static_cast<std::int64_t>(domain.max));
            } else {
                bound += std::abs(static_cast<std::int64_t>(affine.right));
            }
            if (bound > Int::Limits::max)
                return std::nullopt;
            // sum(a*b) + x r 0 is sum(-a*b) swap(r) x, and sum(a*b) - x r 0 is sum(a*b) r x.
            const int sign = integer != nullptr ? -integer->coefficient : 1;
            BooleanSum sum{{},
                           sign == 1 ? affine.relation : swap(affine.relation),
                           integer != nullptr ? static_cast<int>(integer->variable) : affine.right,
                           integer != nullptr};
            sum.terms.reserve(booleans);
            for (const auto& term : affine.normalized.terms)
                if (term.boolean)
                    sum.terms.push_back({term.variable, sign * term.coefficient});
            return sum;
        }

        /// Append \a sum with its operation within \a edit, under
        /// \a reification when it is given.
        void
        append_boolean_sum(ModelDetail::StoreEdit& edit, ModelDetail::Store& s, const BooleanSum& sum, IntPropLevel ipl,
                           const Model::Reify* reification) {
            const unsigned char mode =
                reification != nullptr ? Access::mode(*reification) : static_cast<unsigned char>(RM_EQV);
            const unsigned char literal = reification != nullptr ? Access::literal(*reification) : 0;
            const std::uint32_t control =
                reification != nullptr && literal == 0 ? ModelDetail::handle_index(Access::control(*reification)) : 0;
            ModelDetail::BoolLinearRecorder::append(
                edit, s, std::span<const ModelDetail::BoolLinearTerm>(sum.terms.data(), sum.terms.size()),
                {0,
                 0,
                 control,
                 static_cast<unsigned char>(sum.relation),
                 mode,
                 literal,
                 static_cast<unsigned char>(ipl),
                 static_cast<unsigned char>(reification != nullptr),
                 static_cast<unsigned char>(sum.right_variable),
                 {0, 0},
                 sum.right});
        }

        /**
         * Return \a relation between non-compound expressions, validated
         * against \a s. Only a relation that is not scalar is normalized.
         */
        AffineRelation
        validated_relation(const ModelDetail::Store& s, const Model::IntRelation& relation,
                           const ModelExprPropLevels& levels, const char* where) {
            if (Access::scalar(relation)) {
                validate_scalar(s, relation);
                return {};
            }
            AffineRelation affine = validated_affine(s, relation, levels);
            // Like the native rel, a relation between constants is decided
            // here, even at the limits, and posts no linear.
            if (Access::size(Access::left(relation)) == 0 && Access::size(Access::right(relation)) == 0)
                ModelDetail::check_magnitude(Access::left(relation), &Access::right(relation), where);
            else
                ModelDetail::check_native_linear(s, Access::left(relation), &Access::right(relation),
                                                 ModelDetail::LinearResult::None, where);
            return affine;
        }

        /// Append the linear of \a relation, validated as \a affine, within
        /// \a edit and return its record.
        std::uint32_t
        append_relation(ModelDetail::StoreEdit& edit, ModelDetail::Store& s, const Model::IntRelation& relation,
                        AffineRelation& affine, const ModelExprPropLevels& levels) {
            return Access::scalar(relation) ? append_scalar(edit, s, relation, levels.linear2)
                                            : append_affine(edit, s, affine);
        }

        /**
         * Record \a relation between non-compound expressions as one linear,
         * under \a reification when it is given.
         */
        void
        record_relation(Model& model, const Model::IntRelation& relation, const ModelExprPropLevels& levels,
                        const Model::Reify* reification, const char* where) {
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
            if (reification)
                ModelDetail::ReificationValidator::validate(s, *reification, where);
            AffineRelation affine = validated_relation(s, relation, levels, where);
            ModelDetail::StoreEdit edit(s, where);
            if (const std::optional<BooleanSum> sum = boolean_sum(s, affine)) {
                append_boolean_sum(edit, s, *sum, affine.ipl, reification);
                edit.commit();
                return;
            }
            const std::uint32_t linear = append_relation(edit, s, relation, affine, levels);
            if (!reification) {
                (void)edit.append_operation(ModelDetail::OperationKind::Linear, linear);
            } else {
                auto& reifications = edit.family(s.core).reifications;
                const std::uint32_t record = edit.reserve(reifications, 1);
                reifications.push_back(
                    {linear,
                     Access::literal(*reification) ? 0 : ModelDetail::handle_index(Access::control(*reification)),
                     Access::mode(*reification),
                     Access::literal(*reification),
                     {0, 0, 0, 0, 0, 0}});
                (void)edit.append_operation(ModelDetail::OperationKind::Reified, record);
            }
            edit.commit();
        }

        /// Record each of \a relations, between non-compound expressions, as
        /// one linear in a single edit.
        void
        record_relations(Model& model, std::span<const Model::IntRelation> relations, IntPropLevel ipl,
                         const char* where) {
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
            const ModelExprPropLevels levels = ModelExprPropLevels(ipl);
            if (!levels.valid())
                throw ModelInvalidArgument(std::string(where) + ": unsupported propagation level");
            if (relations.empty())
                return;
            ModelDetail::Pool<AffineRelation> affine;
            affine.reserve(relations.size());
            for (const Model::IntRelation& relation : relations)
                affine.push_back(validated_relation(s, relation, levels, where));
            ModelDetail::StoreEdit edit(s, where);
            for (std::size_t i = 0; i < relations.size(); i++)
                if (const std::optional<BooleanSum> sum = boolean_sum(s, affine[i]))
                    append_boolean_sum(edit, s, *sum, affine[i].ipl, nullptr);
                else
                    (void)edit.append_operation(ModelDetail::OperationKind::Linear,
                                                append_relation(edit, s, relations[i], affine[i], levels));
            edit.commit();
        }

        /// Return x \a irt y on the identities of \a x and \a y.
        Model::IntRelation
        identity_relation(const Model::IntExpr& x, IntRelType irt, const Model::IntExpr& y, const char* where) {
            validate_relation(irt, where);
            return Access::make<Model::IntRelation>(ModelDetail::IntIdentity::require(x, where), irt,
                                                    ModelDetail::IntIdentity::require(y, where));
        }

        /// Return x \a irt \a c on the identity of \a x.
        Model::IntRelation
        constant_relation(const Model::IntExpr& x, IntRelType irt, int c, const char* where) {
            validate_relation(irt, where);
            Int::Limits::check(c, where);
            return Access::make<Model::IntRelation>(Model::IntExpr(ModelDetail::IntIdentity::require(x, where)), irt,
                                                    Model::IntExpr(c));
        }

    } // namespace

    void
    rel(Model& model, const Model::IntRelation& relation, const ModelExprPropLevels& levels) {
        validate_relation(Access::relation(relation), "rel(Model)");
        if (!levels.valid())
            throw ModelInvalidArgument("rel(Model): unsupported propagation level");
        if (Access::compound(Access::left(relation)) || Access::compound(Access::right(relation))) {
            ModelDetail::IntExpressionRecorder::relation(model, relation, nullptr, levels);
            return;
        }
        record_relation(model, relation, levels, nullptr, "rel(Model)");
    }

    void
    rel(Model& model, const Model::IntRelation& relation, Model::Reify reification, IntPropLevel ipl) {
        if (Access::compound(Access::left(relation)) || Access::compound(Access::right(relation))) {
            ModelDetail::IntExpressionRecorder::relation(model, relation, &reification, ModelExprPropLevels(ipl));
            return;
        }
        validate_relation(Access::relation(relation), "rel(Model)");
        const ModelExprPropLevels levels = ModelExprPropLevels(ipl);
        if (!levels.valid())
            throw ModelInvalidArgument("rel(Model): unsupported propagation level");
        record_relation(model, relation, levels, &reification, "rel(Model, Model::Reify)");
    }

    void
    rel(Model& model, const Model::IntExpr& x, IntRelType irt, const Model::IntExpr& y, IntPropLevel ipl) {
        rel(model, identity_relation(x, irt, y, "rel(Model,int)"), ipl);
    }

    void
    rel(Model& model, const Model::IntExpr& x, IntRelType irt, const Model::IntExpr& y, Model::Reify reification,
        IntPropLevel ipl) {
        rel(model, identity_relation(x, irt, y, "rel(Model,int,reif)"), reification, ipl);
    }

    void
    rel(Model& model, const Model::IntExpr& x, IntRelType irt, int c, IntPropLevel ipl) {
        rel(model, constant_relation(x, irt, c, "rel(Model,int literal)"), ipl);
    }

    void
    rel(Model& model, const Model::IntExpr& x, IntRelType irt, int c, Model::Reify reification, IntPropLevel ipl) {
        rel(model, constant_relation(x, irt, c, "rel(Model,int literal,reif)"), reification, ipl);
    }

    void
    rel(Model& model, const Model::IntExprArgs& x, IntRelType irt, int c, IntPropLevel ipl) {
        const char* where = "rel(Model,int-array,int literal)";
        validate_relation(irt, where);
        Int::Limits::check(c, where);
        ModelDetail::Pool<Model::IntRelation> relations;
        relations.reserve(static_cast<std::size_t>(x.size()));
        for (const Model::IntExpr& entry : x)
            relations.push_back(constant_relation(entry, irt, c, where));
        record_relations(model, ModelDetail::view(relations), ipl, where);
    }

    void
    rel(Model& model, const Model::IntExprArgs& x, IntRelType irt, const Model::IntExpr& y, IntPropLevel ipl) {
        const char* where = "rel(Model,int-array,int)";
        validate_relation(irt, where);
        const IntRef right = ModelDetail::IntIdentity::require(y, where);
        // Validate y here, as record_relations returns early for an empty x.
        ModelDetail::construction_validate<ModelDetail::IntFamily>(
            ModelDetail::construction_store(Access::store(model), where), right.id(), where);
        ModelDetail::Pool<Model::IntRelation> relations;
        relations.reserve(static_cast<std::size_t>(x.size()));
        for (const Model::IntExpr& entry : x)
            relations.push_back(identity_relation(entry, irt, right, where));
        record_relations(model, ModelDetail::view(relations), ipl, where);
    }

    Model::Reify
    eqv(BoolRef control) {
        return Access::make<Model::Reify>(control.id(), RM_EQV, 0);
    }
    Model::Reify
    imp(BoolRef control) {
        return Access::make<Model::Reify>(control.id(), RM_IMP, 0);
    }
    Model::Reify
    rimp(BoolRef control) {
        return Access::make<Model::Reify>(control.id(), RM_RIMP, 0);
    }
    Model::Reify
    eqv(Model::BoolExpr control) {
        return eqv(ModelDetail::BoolIdentity::require(std::move(control), "eqv: control"));
    }
    Model::Reify
    imp(Model::BoolExpr control) {
        return imp(ModelDetail::BoolIdentity::require(std::move(control), "imp: control"));
    }
    Model::Reify
    rimp(Model::BoolExpr control) {
        return rimp(ModelDetail::BoolIdentity::require(std::move(control), "rimp: control"));
    }
    Model::Reify
    eqv(bool control) {
        return Access::make<Model::Reify>(0, RM_EQV, control ? 2 : 1);
    }
    Model::Reify
    imp(bool control) {
        return Access::make<Model::Reify>(0, RM_IMP, control ? 2 : 1);
    }
    Model::Reify
    rimp(bool control) {
        return Access::make<Model::Reify>(0, RM_RIMP, control ? 2 : 1);
    }

} // namespace Gecode

// STATISTICS: model-any
