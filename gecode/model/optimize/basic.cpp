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
#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/store.hpp>
#include <gecode/model/model-internal.hpp>
#include <gecode/model/passes-internal.hpp>
#include <gecode/model/record-families.hpp>
#include <gecode/model/expression-walk.hpp>

#include <cassert>
#include <compare>
#include <functional>
#include <limits>
#include <memory>
#include <optional>
#include <utility>

namespace Gecode {

    namespace ModelDetail { namespace {

        /// Walk deferred expressions before their compiler-owned materialization.
        struct ExpressionRemapper {
            using Mapping = std::function<std::uint64_t(ModelVariableType, std::uint64_t)>;
            Mapping mapping;
            bool rewrite;
            /// Current recursion depth of the walk
            unsigned depth = 0;
            PointerMap<IntExpressionNode, Model::IntExpr> integers;
            PointerMap<BoolExpressionNode, Model::BoolExpr> booleans;
#ifdef GECODE_HAS_SET_VARS
            PointerMap<SetExpressionNode, Model::SetExpr> sets;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            PointerMap<FloatExpressionNode, Model::FloatExpr> floats;
#endif
            ExpressionRemapper(Mapping f, bool r) : mapping(std::move(f)), rewrite(r) {}
            Model::IntExpr integer(Model::IntExpr);
            Model::BoolExpr boolean(Model::BoolExpr);
#ifdef GECODE_HAS_SET_VARS
            Model::SetExpr set(Model::SetExpr);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            Model::FloatExpr floating(Model::FloatExpr);
#endif
            /// Return \a type variable \a index of \a s after the mapping.
            std::uint32_t
            mapped(const Store& s, ModelVariableType type, std::uint32_t index) {
                return handle_index(mapping(type, local_handle(s, type, index)));
            }
            /// Return the control of \a r after the mapping when \a reified.
            template <class Record>
            std::uint32_t
            mapped_control(const Store& s, const Record& r, bool reified) {
                return reified && !r.literal ? mapped(s, ModelVariableType::Boolean, r.control) : r.control;
            }
            /// Remap binary expression record \a r of \a s, whose operands
            /// \a operand remaps and whose result has \a type.
            template <class Record, class Expr>
            void
            binary(const Store& s, Record& r, ModelVariableType type, Expr (ExpressionRemapper::*operand)(Expr)) {
                using Use = decltype(r.use);
                auto left = (this->*operand)(r.left), right = (this->*operand)(r.right);
                const auto result = r.use == Use::Materialize ? mapped(s, type, r.result) : r.result;
                const auto control = mapped_control(s, r, r.use == Use::Reify);
                if (rewrite) {
                    r.left = std::move(left);
                    r.right = std::move(right);
                    r.result = result;
                    r.control = control;
                }
            }
            /// Whether the compound \a operand is already remapped.
            bool remapped(ExpressionOperand operand);
            /// Remap the compound \a operand.
            void remap(ExpressionOperand operand);
            /// At the recursion limit, remap the operands below the compound
            /// \a operand iteratively.
            void remap_deep_operands(ExpressionOperand operand);
            void store(Store&);
        };

        bool
        ExpressionRemapper::remapped(ExpressionOperand operand) {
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

        void
        ExpressionRemapper::remap(ExpressionOperand operand) {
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

        void
        ExpressionRemapper::remap_deep_operands(ExpressionOperand operand) {
            if (depth < expression_recursion_limit)
                return;
            DepthReset reset(depth);
            post_order_operands(
                operand, OperandView::Structural, [&](ExpressionOperand child) { return remapped(child); },
                [&](ExpressionOperand child) { remap(child); });
        }

        Model::IntExpr
        ExpressionRemapper::integer(Model::IntExpr value) {
            if (Access::compound(value)) {
                const auto* source = Access::spill(value)->node.get();
                const auto* found = integers.find(source);
                if (found)
                    return *found;
                remap_deep_operands(ExpressionOperand(value));
                DepthScope scope(depth);
                auto node = rewrite ? std::make_shared<IntExpressionNode>(*source) : nullptr;
                for (std::size_t i = 0; i < source->inputs.size(); ++i) {
                    auto input = integer(source->inputs[i]);
                    if (rewrite)
                        node->inputs[i] = std::move(input);
                }
                auto condition = boolean(source->condition);
                if (rewrite)
                    node->condition = std::move(condition);
#ifdef GECODE_HAS_SET_VARS
                auto set_value = set(source->set);
                if (rewrite)
                    node->set = std::move(set_value);
#endif
                if (rewrite) {
                    Access::spill(value) = std::make_shared<IntExpressionStorage>(*Access::spill(value));
                    Access::spill(value)->node = std::move(node);
                }
                integers.insert(source, value);
                return value;
            }
            if (rewrite && Access::spill(value))
                Access::spill(value) = std::make_shared<IntExpressionStorage>(*Access::spill(value));
            for (std::uint32_t i = 0; i < Access::size(value); ++i) {
                auto term = Access::term(value, i);
                term.id = mapping(term.boolean ? ModelVariableType::Boolean : ModelVariableType::Integer, term.id);
                if (rewrite) {
                    if (Access::spill(value))
                        Access::spill(value)->terms[i] = term;
                    else
                        Access::terms(value)[i] = term;
                }
            }
            return value;
        }

        Model::BoolExpr
        ExpressionRemapper::boolean(Model::BoolExpr value) {
            if (value.id()) {
                const auto id = mapping(ModelVariableType::Boolean, value.id());
                if (rewrite)
                    Access::id(value) = id;
                return value;
            }
            if (!Access::node(value))
                return value;
            const auto* source = Access::node(value).get();
            const auto* found = booleans.find(source);
            if (found)
                return *found;
            remap_deep_operands(ExpressionOperand(value));
            DepthScope scope(depth);
            // Visit the operands identically in both modes; only a rewrite builds
            // a remapped copy of the node.
            using Kind = BoolExpressionNode::Kind;
            Model::BoolExpr remapped;
            switch (source->kind) {
            case Kind::Not: {
                auto operand = boolean(source->as<BoolNotNode>().operand);
                if (rewrite)
                    remapped = BoolExpressionBuilder::negation(std::move(operand));
                break;
            }
            case Kind::And:
            case Kind::Or:
            case Kind::Xor:
            case Kind::Equal:
            case Kind::NotEqual:
            case Kind::Imply:
            case Kind::ReverseImply: {
                const auto& binary = source->as<BoolBinaryNode>();
                auto left = boolean(binary.left);
                auto right = boolean(binary.right);
                if (rewrite)
                    remapped = BoolExpressionBuilder::binary(source->kind, std::move(left), std::move(right));
                break;
            }
            case Kind::Element: {
                const auto& element = source->as<BoolElementNode>();
                Pool<Model::BoolExpr> choices;
                if (rewrite)
                    choices.reserve(element.choices.size());
                for (const auto& choice : element.choices) {
                    auto mapped = boolean(choice);
                    if (rewrite)
                        choices.push_back(std::move(mapped));
                }
                auto index = integer(element.index);
                if (rewrite)
                    remapped = BoolExpressionBuilder::element(std::move(choices), std::move(index));
                break;
            }
            case Kind::IntRelation: {
                auto relation = source->as<BoolIntRelationNode>().relation;
                Access::left(relation) = integer(Access::left(relation));
                Access::right(relation) = integer(Access::right(relation));
                if (rewrite)
                    remapped = BoolExpressionBuilder::relation(relation);
                break;
            }
            case Kind::IntDomain: {
                const auto& domain = source->as<BoolIntDomainNode>();
                auto input = integer(domain.integer);
                if (rewrite)
                    remapped = BoolExpressionBuilder::domain(std::move(input), domain.domain);
                break;
            }
#ifdef GECODE_HAS_FLOAT_VARS
            case Kind::FloatRelation: {
                auto relation = source->as<BoolFloatRelationNode>().relation;
                Access::left(relation) = floating(Access::left(relation));
                Access::right(relation) = floating(Access::right(relation));
                if (rewrite)
                    remapped = BoolExpressionBuilder::float_relation(relation);
                break;
            }
            case Kind::FloatDomain: {
                const auto& domain = source->as<BoolFloatDomainNode>();
                auto input = floating(domain.floating);
                if (rewrite)
                    remapped = BoolExpressionBuilder::float_domain(std::move(input), domain.value);
                break;
            }
            case Kind::FloatRange: {
                const auto& range = source->as<BoolFloatRangeNode>();
                auto input = floating(range.floating);
                if (rewrite)
                    remapped = BoolExpressionBuilder::float_range(std::move(input), range.min, range.max);
                break;
            }
#endif
#ifdef GECODE_HAS_SET_VARS
            case Kind::SetRelation: {
                auto relation = source->as<BoolSetRelationNode>().relation;
                Access::left(relation) = set(Access::left(relation));
                Access::right(relation) = set(Access::right(relation));
                if (rewrite)
                    remapped = BoolExpressionBuilder::set_relation(relation);
                break;
            }
            case Kind::SetDomain: {
                const auto& domain = source->as<BoolSetDomainNode>();
                auto input = set(domain.set);
                if (rewrite)
                    remapped = BoolExpressionBuilder::set_domain(std::move(input), domain.relation, domain.domain);
                break;
            }
            case Kind::SetMixed: {
                const auto& mixed = source->as<BoolSetMixedNode>();
                auto integer_input = integer(mixed.integer);
                auto set_input = set(mixed.set);
                if (rewrite)
                    remapped = BoolExpressionBuilder::set_mixed(std::move(set_input), mixed.relation,
                                                                std::move(integer_input));
                break;
            }
#endif
            }
            if (rewrite)
                value = std::move(remapped);
            booleans.insert(source, value);
            return value;
        }

#ifdef GECODE_HAS_SET_VARS
        Model::SetExpr
        ExpressionRemapper::set(Model::SetExpr value) {
            if (value.id()) {
                const auto id = mapping(ModelVariableType::Set, value.id());
                if (rewrite)
                    Access::id(value) = id;
                return value;
            }
            if (!Access::node(value))
                return value;
            const auto* source = Access::node(value).get();
            const auto* found = sets.find(source);
            if (found)
                return *found;
            remap_deep_operands(ExpressionOperand(value));
            DepthScope scope(depth);
            auto left = set(source->left), right = set(source->right);
            auto input = integer(source->integer);
            if (rewrite) {
                auto node = std::make_shared<SetExpressionNode>(*source);
                node->left = std::move(left);
                node->right = std::move(right);
                node->integer = std::move(input);
                Access::node(value) = std::move(node);
            }
            sets.insert(source, value);
            return value;
        }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
        Model::FloatExpr
        ExpressionRemapper::floating(Model::FloatExpr value) {
            if (Access::compound(value)) {
                const auto* source = Access::spill(value)->node.get();
                const auto* found = floats.find(source);
                if (found)
                    return *found;
                remap_deep_operands(ExpressionOperand(value));
                DepthScope scope(depth);
                auto node = rewrite ? std::make_shared<FloatExpressionNode>(*source) : nullptr;
                for (std::size_t i = 0; i < source->inputs.size(); ++i) {
                    auto input = floating(source->inputs[i]);
                    if (rewrite)
                        node->inputs[i] = std::move(input);
                }
                if (rewrite) {
                    Access::spill(value) = std::make_shared<FloatExpressionStorage>(*Access::spill(value));
                    Access::spill(value)->node = std::move(node);
                }
                floats.insert(source, value);
                return value;
            }
            if (rewrite && Access::spill(value))
                Access::spill(value) = std::make_shared<FloatExpressionStorage>(*Access::spill(value));
            for (std::uint32_t i = 0; i < Access::size(value); ++i) {
                auto term = Access::term(value, i);
                term.id = mapping(ModelVariableType::Float, term.id);
                if (rewrite) {
                    if (Access::spill(value))
                        Access::spill(value)->terms[i] = term;
                    else
                        Access::terms(value)[i] = term;
                }
            }
            return value;
        }
#endif

        void
        ExpressionRemapper::store(Store& s) {
            // Records keep local indexes; the mapping translates their handles.
            for (const auto& operation : s.operations) {
                switch (operation.kind) {
                case OperationKind::IntExpression:
                    binary(s, s.core->int_expressions[operation.index], ModelVariableType::Integer,
                           &ExpressionRemapper::integer);
                    break;
                case OperationKind::BoolExpression: {
                    auto& r = s.core->bool_expressions[operation.index];
                    auto expression = boolean(r.expression);
                    const auto result = r.use == BoolExpressionUse::Materialize
                                            ? mapped(s, ModelVariableType::Boolean, r.result)
                                            : r.result;
                    const auto control = mapped_control(s, r, r.use == BoolExpressionUse::Reify);
                    if (rewrite) {
                        r.expression = std::move(expression);
                        r.result = result;
                        r.control = control;
                    }
                    break;
                }
#ifdef GECODE_HAS_FLOAT_VARS
                case OperationKind::FloatExpression:
                    binary(s, s.floats->expressions[operation.index], ModelVariableType::Float,
                           &ExpressionRemapper::floating);
                    break;
#endif
#ifdef GECODE_HAS_SET_VARS
                case OperationKind::SetExpression:
                    binary(s, s.sets->expressions[operation.index], ModelVariableType::Set, &ExpressionRemapper::set);
                    break;
#endif
                default:
                    break;
                }
            }
            if (s.objective.kind == ObjectiveKind::Pending) {
                const Pool<Model::IntExpr>& authored = *s.objective.expressions;
                auto pending = rewrite ? std::make_shared<Pool<Model::IntExpr>>(authored) : nullptr;
                for (std::size_t i = 0; i < authored.size(); ++i) {
                    auto input = integer(authored[i]);
                    if (rewrite)
                        (*pending)[i] = std::move(input);
                }
                if (rewrite)
                    s.objective.expressions = std::move(pending);
            }
        }

    }} // namespace ModelDetail

    namespace {

        using ModelDetail::append_span;
        using ModelDetail::cumulative_value_width;
        using ModelDetail::cumulative_variable_width;
        using ModelDetail::ensure_module;
        using ModelDetail::family_count;
        using ModelDetail::family_index;
        using ModelDetail::FamilyArray;
        using ModelDetail::for_each_family;
        using ModelDetail::handle_index;
        using ModelDetail::HandleMap;
        using ModelDetail::Operation;
        using ModelDetail::OperationKind;
        using ModelDetail::pass_local_index;
        using ModelDetail::Pool;
        using ModelDetail::Store;

        constexpr std::uint32_t absent = std::numeric_limits<std::uint32_t>::max();

        /// The family index of each variable type, or family_count for a type
        /// that the configuration disables.
        constexpr std::size_t int_family = family_index(ModelVariableType::Integer);
        constexpr std::size_t bool_family = family_index(ModelVariableType::Boolean);
        constexpr std::size_t float_family = family_index(ModelVariableType::Float);
        constexpr std::size_t set_family = family_index(ModelVariableType::Set);

        /// Alias classes of the variables of one family with their
        /// intersected bounds, of type \a Domain.
        template <class Domain>
        struct Representatives {
            Pool<std::uint32_t> parent;
            Pool<Domain> domain;

            explicit Representatives(const ModelDetail::Pool<Domain>& d)
                : parent(d.size()), domain(d.begin(), d.end()) {
                for (std::uint32_t i = 0; i < parent.size(); i++)
                    parent[i] = i;
            }
            std::uint32_t
            find(std::uint32_t i) {
                std::uint32_t root = i;
                while (parent[root] != root)
                    root = parent[root];
                while (parent[i] != i) {
                    const std::uint32_t next = parent[i];
                    parent[i] = root;
                    i = next;
                }
                return root;
            }
            /// Merge the class of \a member into the class of \a root, which
            /// keeps its representative, when their domains intersect.
            /// Return whether the classes merged.
            bool
            merge_into(std::uint32_t member, std::uint32_t root) {
                member = find(member);
                root = find(root);
                if (member == root)
                    return false;
                const auto minimum = std::max(domain[member].min, domain[root].min);
                const auto maximum = std::min(domain[member].max, domain[root].max);
                if (minimum > maximum)
                    return false;
                parent[member] = root;
                domain[root] = {minimum, maximum};
                return true;
            }
            /// Merge the classes of \a a and \a b under the smaller
            /// representative. Return whether the classes merged.
            bool
            unite(std::uint32_t a, std::uint32_t b) {
                a = find(a);
                b = find(b);
                return a < b ? merge_into(b, a) : merge_into(a, b);
            }
        };

        bool
        alias_equality(const ModelDetail::Store& s, const ModelDetail::Operation& operation, std::uint32_t& a,
                       std::uint32_t& b) {
            if (operation.kind != ModelDetail::OperationKind::Linear)
                return false;
            const auto& r = s.linears[operation.index];
            if (r.relation != std::to_underlying(IRT_EQ) || r.right != 0 || r.count != 2)
                return false;
            const auto& x = s.linear_terms[r.first];
            const auto& y = s.linear_terms[r.first + 1];
            if (!((x.coefficient == 1 && y.coefficient == -1) || (x.coefficient == -1 && y.coefficient == 1)))
                return false;
            a = x.variable;
            b = y.variable;
            return true;
        }

        /// Whether \a operation is an unreified equality between Booleans
        /// \a a and \a b.
        bool
        bool_alias_equality(const ModelDetail::Store& s, const ModelDetail::Operation& operation, std::uint32_t& a,
                            std::uint32_t& b) {
            if (operation.kind != ModelDetail::OperationKind::BoolRelation)
                return false;
            const auto& r = s.core->bool_relations[operation.index];
            if (r.opcode != ModelDetail::BoolRelationOpcode::Eq || r.terminals != 0)
                return false;
            a = r.left;
            b = r.right;
            return true;
        }

        struct GridKey {
            std::uint32_t first, stride, rows, columns;
            auto operator<=>(const GridKey& other) const = default;
        };

        /// How aliasing may merge an integer. Liveness retains every integer
        /// that is not free.
        enum class AliasRole : unsigned char {
            /// Merges with any integer that is not fixed.
            Free,
            /// Read by value at its own index, as output arrays and grids read
            /// their cells: it represents its class and absorbs only free
            /// integers.
            Pinned,
            /// Observed by identity, as by custom dependencies, branch functions
            /// and records that read variables by position: it never merges.
            Fixed,
        };

        /// Make \a role pinned unless it is fixed.
        void
        pin(AliasRole& role) noexcept {
            role = std::max(role, AliasRole::Pinned);
        }

        struct BasicAnalysis {
            /// The variable count of each family.
            FamilyArray<std::size_t> counts;
            Representatives<ModelDetail::IntDomain> representatives;
            Representatives<ModelDetail::BoolDomain> bool_representatives;
            /// The alias role of each integer.
            Pool<AliasRole> roles;
            /// Booleans that never merge: output arrays and those observed as
            /// fixed integers are.
            Pool<unsigned char> bool_unaliasable;
            Pool<unsigned char> aliases;
            /// Whether a record checks domains at lowering that its declared
            /// domains fail, so aliases could repair them out of order.
            bool has_domain_check_barrier = false;
            /// Deduplicated affine integer output grids.
            Pool<GridKey> grids;

            BasicAnalysis(const ModelDetail::Store& s)
                : counts(ModelDetail::variable_counts(s)), representatives(s.int_domains),
                  bool_representatives(s.bool_domains), roles(counts[int_family], AliasRole::Free),
                  bool_unaliasable(counts[bool_family], 0), aliases(s.operations.size(), 0) {}
        };

        /**
         * Whether the declared domains of explicit-end cumulative or
         * cumulatives \a record fail a task check of its lowering: for
         * cumulative a representable start plus duration, as native requires,
         * and for cumulatives a nonnegative duration.
         */
        bool
        explicit_end_tasks_fail_checks(const ModelDetail::Store& s,
                                       const ModelDetail::CumulativeSchedulingRecord& record) {
            using ModelDetail::CumulativeSchedulingKind;
            if (!ModelDetail::has_explicit_ends(record) ||
                (record.kind != CumulativeSchedulingKind::Cumulative &&
                 record.kind != CumulativeSchedulingKind::OptionalCumulative &&
                 record.kind != CumulativeSchedulingKind::Cumulatives))
                return false;
            const auto& variables = s.scheduling->cumulative_variables;
            for (std::uint32_t i = 0; i < record.count; i++) {
                const auto& start = s.int_domains[variables[record.variable_first + i]];
                const auto& duration = s.int_domains[variables[record.variable_first + record.count + i]];
                if (record.kind == CumulativeSchedulingKind::Cumulatives) {
                    if (duration.min < 0)
                        return true;
                } else if (!Int::Limits::valid(static_cast<long long>(start.max) + duration.max)) {
                    return true;
                }
            }
            return false;
        }

        /// Whether the declared machine domains of cumulatives \a record fail
        /// the capacity index check of its lowering.
        bool
        machine_bounds_fail_checks(const ModelDetail::Store& s, const ModelDetail::CumulativeSchedulingRecord& record) {
            if (record.kind != ModelDetail::CumulativeSchedulingKind::Cumulatives &&
                record.kind != ModelDetail::CumulativeSchedulingKind::OptionalCumulatives)
                return false;
            // Explicit ends precede the resources and machines.
            const std::uint64_t machine_block = ModelDetail::has_explicit_ends(record) ? 4U : 3U;
            for (std::uint32_t i = 0; i < record.count; i++) {
                const auto machine =
                    s.scheduling->cumulative_variables[record.variable_first + machine_block * record.count + i];
                const auto& domain = s.int_domains[machine];
                if (domain.min < 0 || std::cmp_greater_equal(domain.max, record.capacity_count))
                    return true;
            }
            return false;
        }

        /// Mark the variables of Boolean automaton \a record of \a s in \a unaliasable.
        void
        mark_boolean_automaton(const ModelDetail::Store& s, const ModelDetail::AutomatonRecord& record,
                               Pool<unsigned char>& unaliasable) {
            if (record.boolean)
                for (std::uint32_t i = 0; i < record.variable_count; i++)
                    unaliasable[s.automata->variables[record.variable_first + i]] = 1;
        }

        /// Mark the variables of Boolean linear \a r unaliasable when its
        /// absolute coefficients sum beyond the integer limits, so merging its
        /// terms cannot make an out-of-limits coefficient.
        void
        mark_wide_bool_linear(const ModelDetail::CoreModule& core, const ModelDetail::BoolLinearRecord& r,
                              Pool<unsigned char>& unaliasable) {
            std::int64_t magnitude = 0;
            for (std::uint32_t i = 0; i < r.count; i++)
                magnitude += std::abs(static_cast<std::int64_t>(core.bool_linear_terms[r.first + i].coefficient));
            if (magnitude <= Int::Limits::max)
                return;
            for (std::uint32_t i = 0; i < r.count; i++)
                unaliasable[core.bool_linear_terms[r.first + i].variable] = 1;
        }

        /**
         * Mark the Booleans of \a s that keep their identity in
         * \a unaliasable: output arrays, and custom dependencies, branchings
         * with functions or symmetries and Boolean automata, as for fixed
         * integers.
         */
        void
        mark_unaliasable_booleans(const ModelDetail::Store& s, Pool<unsigned char>& unaliasable,
                                  const ModelDetail::HandleMap* previous) {
            constexpr ModelVariableType boolean = ModelVariableType::Boolean;
            if (s.output)
                for (const auto& segment : s.output->segments)
                    if (segment.kind == ModelOutputKind::BoolArray)
                        std::fill_n(unaliasable.begin() + segment.first, segment.columns, 1);
            if (s.custom) {
                for (std::uint32_t index : s.custom->bool_dependencies)
                    unaliasable[ModelDetail::pass_local_index(previous, boolean, index)] = 1;
                for (std::uint32_t record = 0; record < s.bool_branches.size(); record++)
                    if (ModelDetail::keeps_branch_variables<BoolVar>(s, record)) {
                        const auto& branch = s.bool_branches[record];
                        for (std::uint32_t i = 0; i < branch.count; i++)
                            unaliasable[s.bool_branch_variables[branch.first + i]] = 1;
                    }
            }
            if (s.objective.custom)
                for (std::uint32_t index : s.objective.custom->booleans)
                    unaliasable[ModelDetail::pass_local_index(previous, boolean, index)] = 1;
            for (const auto& operation : s.operations)
                if (operation.kind == ModelDetail::OperationKind::BoolLinear)
                    mark_wide_bool_linear(*s.core, s.core->bool_linears[operation.index], unaliasable);
            if (!s.automata)
                return;
            // Erased records of staged runs remain until reconstruction.
            if (previous) {
                for (const auto& operation : s.operations)
                    if (operation.kind == ModelDetail::OperationKind::Extensional)
                        mark_boolean_automaton(s, s.automata->records[operation.index], unaliasable);
            } else {
                for (const auto& record : s.automata->records)
                    mark_boolean_automaton(s, record, unaliasable);
            }
        }

        /// Fix the variables of linear \a r of \a s in \a roles when its
        /// absolute coefficients sum beyond the integer limits, so merging its
        /// terms cannot make an out-of-limits coefficient.
        void
        fix_wide_linear(const ModelDetail::Store& s, const ModelDetail::LinearRecord& r, Pool<AliasRole>& roles) {
            std::int64_t magnitude = 0;
            for (std::uint32_t i = 0; i < r.count; i++)
                magnitude += std::abs(static_cast<std::int64_t>(s.linear_terms[r.first + i].coefficient));
            if (magnitude <= Int::Limits::max)
                return;
            for (std::uint32_t i = 0; i < r.count; i++)
                roles[s.linear_terms[r.first + i].variable] = AliasRole::Fixed;
        }

        /// Fix the variables of affine objective \a objective in \a roles on
        /// the same condition as fix_wide_linear.
        void
        fix_wide_objective(const ModelDetail::ObjectiveRecord& objective, Pool<AliasRole>& roles) {
            std::int64_t magnitude = 0;
            for (const auto& term : objective.terms)
                magnitude += std::abs(static_cast<std::int64_t>(term.coefficient));
            if (magnitude <= Int::Limits::max)
                return;
            for (const auto& term : objective.terms)
                roles[term.variable] = AliasRole::Fixed;
        }

        /**
         * Merge the alias classes of integers \a a and \a b of \a analysis.
         * A fixed integer merges with nothing, and a pinned integer represents
         * its class, so a class holds at most one. Return whether the classes
         * merged.
         */
        bool
        merge_ints(BasicAnalysis& analysis, std::uint32_t a, std::uint32_t b) {
            Representatives<ModelDetail::IntDomain>& representatives = analysis.representatives;
            a = representatives.find(a);
            b = representatives.find(b);
            const AliasRole role_a = analysis.roles[a], role_b = analysis.roles[b];
            if (role_a == AliasRole::Fixed || role_b == AliasRole::Fixed ||
                (role_a == AliasRole::Pinned && role_b == AliasRole::Pinned))
                return false;
            if (role_a == AliasRole::Pinned)
                return representatives.merge_into(b, a);
            if (role_b == AliasRole::Pinned)
                return representatives.merge_into(a, b);
            return representatives.unite(a, b);
        }

        BasicAnalysis
        analyze_basic(const ModelDetail::Store& s, ModelCompileReport& report, bool do_aliasing,
                      const ModelDetail::HandleMap* previous = nullptr) {
            BasicAnalysis analysis(s);
            Pool<AliasRole>& roles = analysis.roles;
            Pool<unsigned char>& aliases = analysis.aliases;
            Pool<GridKey>& grids = analysis.grids;
            if (s.output) {
                for (const auto& segment : s.output->segments) {
                    if (segment.kind != ModelOutputKind::IntGrid || !segment.rows || !segment.columns)
                        continue;
                    if (segment.stride == ModelDetail::OutputStore::explicit_grid_stride) {
                        const auto& indexes = s.output->grid_indexes;
                        assert(indexes && segment.first <= indexes->rows.size() &&
                               segment.rows <= indexes->rows.size() - segment.first);
                        for (std::uint32_t row = 0; row < segment.rows; ++row) {
                            const auto first = indexes->rows[segment.first + row];
                            assert(first <= indexes->cells.size() && segment.columns <= indexes->cells.size() - first);
                            for (std::uint32_t col = 0; col < segment.columns; ++col) {
                                pin(roles[indexes->cells[first + col]]);
                            }
                        }
                        continue;
                    }
                    const GridKey grid = {segment.first, segment.stride, segment.rows, segment.columns};
                    if (grids.empty() || !(grids.back() == grid))
                        grids.push_back(grid);
                }
            }
            std::ranges::sort(grids);
            grids.truncate(static_cast<std::size_t>(std::ranges::unique(grids).begin() - grids.begin()));
            for (const GridKey& grid : grids)
                for (std::uint32_t row = 0; row < grid.rows; row++) {
                    auto* const first = roles.begin() + grid.first + row * grid.stride;
                    std::for_each(first, first + grid.columns, pin);
                }
            if (s.custom)
                for (std::uint32_t index : s.custom->int_dependencies)
                    roles[ModelDetail::pass_local_index(previous, ModelVariableType::Integer, index)] =
                        AliasRole::Fixed;
            if (s.objective.custom)
                for (std::uint32_t index : s.objective.custom->integers)
                    roles[ModelDetail::pass_local_index(previous, ModelVariableType::Integer, index)] =
                        AliasRole::Fixed;
            // Each root replaces a length variable by the native one of its list,
            // and open-list min and max read their results by identity.
            if (s.open_lists) {
                for (const auto& declaration : s.open_lists->declarations)
                    roles[ModelDetail::pass_local_index(previous, ModelVariableType::Integer, declaration.length)] =
                        AliasRole::Fixed;
                for (std::uint32_t index : s.open_lists->results)
                    roles[ModelDetail::pass_local_index(previous, ModelVariableType::Integer, index)] =
                        AliasRole::Fixed;
            }
            // Branch functions and symmetries see their variables by identity and position.
            if (s.custom)
                for (std::uint32_t record = 0; record < s.int_branches.size(); record++)
                    if (ModelDetail::keeps_branch_variables<IntVar>(s, record)) {
                        const auto& branch = s.int_branches[record];
                        for (std::uint32_t i = 0; i < branch.count; i++)
                            roles[s.int_branch_variables[branch.first + i]] = AliasRole::Fixed;
                    }
            if (previous) {
                // Edits have spliced the stream, but erased pool records remain until
                // reconstruction. Only surviving operations can impose barriers.
                for (const auto& operation : s.operations) {
                    if (operation.kind == ModelDetail::OperationKind::Packing) {
                        const auto& record = s.scheduling->packing.records[operation.index];
                        if (record.kind == ModelDetail::PackingKind::Multidimensional)
                            for (std::uint32_t i = 0; i < packing_variable_width(record); i++)
                                roles[s.scheduling->packing.variables[record.variable_first + i]] = AliasRole::Fixed;
                    } else if (operation.kind == ModelDetail::OperationKind::Extensional) {
                        const auto& record = s.automata->records[operation.index];
                        if (!record.boolean)
                            for (std::uint32_t i = 0; i < record.variable_count; i++)
                                roles[s.automata->variables[record.variable_first + i]] = AliasRole::Fixed;
                    } else if (operation.kind == ModelDetail::OperationKind::RawCostRegular ||
                               operation.kind == ModelDetail::OperationKind::CostRegular) {
                        const auto& record = s.automata->cost_regular_records[operation.index];
                        for (std::uint32_t i = 0; i <= record.variable_count; i++)
                            roles[s.automata->variables[record.variable_first + i]] = AliasRole::Fixed;
                    }
                }
            } else {
                if (s.scheduling)
                    for (const auto& record : s.scheduling->packing.records)
                        if (record.kind == ModelDetail::PackingKind::Multidimensional)
                            for (std::uint32_t i = 0; i < packing_variable_width(record); i++)
                                roles[s.scheduling->packing.variables[record.variable_first + i]] = AliasRole::Fixed;
                if (s.automata) {
                    for (const auto& record : s.automata->records)
                        if (!record.boolean)
                            for (std::uint32_t i = 0; i < record.variable_count; i++)
                                roles[s.automata->variables[record.variable_first + i]] = AliasRole::Fixed;
                    for (const auto& record : s.automata->cost_regular_records)
                        for (std::uint32_t i = 0; i <= record.variable_count; i++)
                            roles[s.automata->variables[record.variable_first + i]] = AliasRole::Fixed;
                }
            }
            if (s.output) {
                for (const auto& segment : s.output->segments) {
                    if (segment.kind == ModelOutputKind::IntArray) {
                        for (std::uint32_t row = 0; row < segment.rows; row++)
                            for (std::uint32_t col = 0; col < segment.columns; col++)
                                pin(roles[segment.first + row * segment.stride + col]);
                    }
                }
            }
            if (s.scheduling && !s.scheduling->cumulative_records.empty()) {
                for (const auto& operation : s.operations) {
                    if (operation.kind != ModelDetail::OperationKind::CumulativeScheduling)
                        continue;
                    const auto& record = s.scheduling->cumulative_records[operation.index];
                    // Aliases can repair domains that lowering rejects through
                    // earlier constraints, even when neither operand is checked.
                    if (explicit_end_tasks_fail_checks(s, record) || machine_bounds_fail_checks(s, record)) {
                        analysis.has_domain_check_barrier = true;
                        do_aliasing = false;
                        break;
                    }
                }
            }
            for (std::size_t i = 0; do_aliasing && i < s.operations.size(); i++) {
                const auto& operation = s.operations[i];
                if (operation.kind == ModelDetail::OperationKind::Linear)
                    fix_wide_linear(s, s.linears[operation.index], roles);
                else if (operation.kind == ModelDetail::OperationKind::Reified)
                    fix_wide_linear(s, s.linears[s.core->reifications[operation.index].linear], roles);
            }
            if (do_aliasing && s.objective.records)
                for (const auto& objective : *s.objective.records)
                    fix_wide_objective(objective, roles);
            if (do_aliasing)
                mark_unaliasable_booleans(s, analysis.bool_unaliasable, previous);
            const Pool<unsigned char>& bool_unaliasable = analysis.bool_unaliasable;
            for (std::size_t i = 0; do_aliasing && i < s.operations.size(); i++) {
                std::uint32_t a = 0, b = 0;
                if (alias_equality(s, s.operations[i], a, b)) {
                    if (!merge_ints(analysis, a, b))
                        continue;
                } else if (bool_alias_equality(s, s.operations[i], a, b)) {
                    if (bool_unaliasable[a] || bool_unaliasable[b] || !analysis.bool_representatives.unite(a, b))
                        continue;
                } else {
                    continue;
                }
                aliases[i] = 1;
                ++report.aliases;
            }

            return analysis;
        }

        /// Return the value that \a operation of \a s fixes its variable to
        /// when it is an unreified unary equality a*x == c with a dividing c.
        std::optional<int>
        fixed_value(const Store& s, const Operation& operation) noexcept {
            if (operation.kind != OperationKind::Linear)
                return std::nullopt;
            const ModelDetail::LinearRecord& r = s.linears[operation.index];
            if (r.count != 1 || r.relation != std::to_underlying(IRT_EQ))
                return std::nullopt;
            const int coefficient = s.linear_terms[r.first].coefficient;
            if (coefficient == 0 || r.right % coefficient != 0)
                return std::nullopt;
            return r.right / coefficient;
        }

        /// Whether the terms of a fixed variable move to the right side.
        enum class FoldChoice : unsigned char { Open, Move, Keep };

        /**
         * Move the terms of linear \a r over variables with \a values into its
         * right side. The terms of a variable move together, and stay when
         * their move would leave the integer limits. \a totals and \a choices
         * are per-variable scratch space, zero and Open before and after.
         */
        void
        fold_fixed_terms(Store& s, ModelDetail::LinearRecord& r, const Pool<std::optional<int>>& values,
                         Pool<std::int64_t>& totals, Pool<FoldChoice>& choices) {
            Region region;
            ModelDetail::LinearTerm* terms = region.alloc<ModelDetail::LinearTerm>(r.count);
            for (std::uint32_t i = 0; i < r.count; i++) {
                terms[i] = s.linear_terms[r.first + i];
                if (values[terms[i].variable])
                    totals[terms[i].variable] += terms[i].coefficient;
            }
            std::int64_t right = r.right;
            std::uint32_t kept = 0;
            for (std::uint32_t i = 0; i < r.count; i++) {
                const ModelDetail::LinearTerm term = terms[i];
                if (const std::optional<int> value = values[term.variable]) {
                    FoldChoice& choice = choices[term.variable];
                    if (choice == FoldChoice::Open) {
                        const std::int64_t total = totals[term.variable];
                        choice = FoldChoice::Keep;
                        if (Int::Limits::valid(static_cast<long long>(total))) {
                            const std::int64_t folded = right - total * *value;
                            if (Int::Limits::valid(static_cast<long long>(folded))) {
                                choice = FoldChoice::Move;
                                right = folded;
                            }
                        }
                    }
                    if (choice == FoldChoice::Move)
                        continue;
                }
                s.linear_terms[r.first + kept++] = term;
            }
            for (std::uint32_t i = 0; i < r.count; i++) {
                totals[terms[i].variable] = 0;
                choices[terms[i].variable] = FoldChoice::Open;
            }
            r.count = kept;
            r.right = static_cast<int>(right);
        }

        /**
         * Fold each integer that an unreified unary equality of \a s fixes
         * into the right side of the linear rows with several terms. The
         * equalities stay, so a value outside the domain still fails.
         */
        void
        fold_fixed_ints(Store& s) {
            Pool<std::optional<int>> values;
            for (const auto& operation : s.operations)
                if (const std::optional<int> value = fixed_value(s, operation)) {
                    if (values.empty())
                        values.resize(s.int_domains.size(), std::nullopt);
                    const std::uint32_t variable = s.linear_terms[s.linears[operation.index].first].variable;
                    if (!values[variable])
                        values[variable] = value;
                }
            if (values.empty())
                return;
            Pool<std::int64_t> totals(values.size(), 0);
            Pool<FoldChoice> choices(values.size(), FoldChoice::Open);
            for (const auto& operation : s.operations) {
                std::uint32_t linear;
                if (operation.kind == OperationKind::Linear)
                    linear = operation.index;
                else if (operation.kind == OperationKind::Reified)
                    linear = s.core->reifications[operation.index].linear;
                else
                    continue;
                // Unary rows keep their variable, so the fixing equalities stay.
                if (s.linears[linear].count > 1)
                    fold_fixed_terms(s, s.linears[linear], values, totals, choices);
            }
        }

        struct BasicRemapping {
            /// Whether each variable of each family survives.
            FamilyArray<Pool<unsigned char>> live;
#ifdef GECODE_HAS_FLOAT_VARS
            ModelDetail::Pool<ModelDetail::FloatDomain> float_domains;
#endif
            ModelDetail::Pool<ModelDetail::IntDomain> int_domains;
            ModelDetail::Pool<ModelDetail::BoolDomain> bool_domains;
        };

        /// Marks variables live in the live flags of each family. An integer
        /// or Boolean marks its alias representative. Copies mark the same
        /// flags, so hot callbacks hold one by value rather than through a
        /// reference.
        class LiveMarks {
        public:
            LiveMarks(FamilyArray<Pool<unsigned char>>& live0,
                      Representatives<ModelDetail::IntDomain>& representatives0,
                      Representatives<ModelDetail::BoolDomain>& bool_representatives0)
                : live(live0), representatives(representatives0), bool_representatives(bool_representatives0) {}
            /// Mark variable \a i of the family at index \a family live. A
            /// disabled family, at family_count, has no variables.
            template <std::size_t family>
            void
            mark(std::uint32_t i) const {
                if constexpr (family == int_family)
                    live[family][representatives.find(i)] = 1;
                else if constexpr (family == bool_family)
                    live[family][bool_representatives.find(i)] = 1;
                else if constexpr (family < family_count)
                    live[family][i] = 1;
            }
            /// Mark variable \a i of type \a type live.
            void
            mark(ModelVariableType type, std::uint32_t i) const {
                ModelDetail::visit_family(type,
                                          [this, i]<class F>(std::type_identity<F>) { mark<family_index<F>()>(i); });
            }

        private:
            FamilyArray<Pool<unsigned char>>& live;
            Representatives<ModelDetail::IntDomain>& representatives;
            Representatives<ModelDetail::BoolDomain>& bool_representatives;
        };

        /// Mark the variables of each family of \a s that it retains.
        template <class Marks>
        void
        mark_retained(const Marks& marks, const Store& s, const FamilyArray<std::size_t>& counts) {
            for_each_family([&]<class F>(std::type_identity<F>) {
                constexpr std::size_t family = family_index<F>();
                const std::size_t count = counts[family];
                if (const auto& retained = F::retained(s)) {
                    for (std::uint32_t i = 0; i < count; i++)
                        if ((*retained)[i])
                            marks.template mark<family>(i);
                } else {
                    for (std::uint32_t i = 0; i < count; i++)
                        marks.template mark<family>(i);
                }
            });
        }

        /**
         * Mark the variables of \a s with \a counts variables per family that
         * stay observable apart from its operations: retained, grouped and
         * deferred expression variables, custom dependencies, objectives,
         * relaxation, and output. Staged runs map authored indexes through
         * \a previous.
         */
        template <class Marks>
        void
        mark_roots(const Marks& marks, Store& s, const FamilyArray<std::size_t>& counts, const HandleMap* previous) {
            mark_retained(marks, s, counts);
            if (previous) {
                ModelDetail::ExpressionRemapper roots(
                    [&marks](ModelVariableType family, std::uint64_t id) {
                        marks.mark(family, handle_index(id));
                        return id;
                    },
                    false);
                roots.store(s);
            }
            if (s.variable_metadata)
                for (const auto& group : s.variable_metadata->groups)
                    for (std::uint32_t variable : group.variables)
                        marks.mark(group.type, variable);
            if (s.custom) {
                for (std::uint32_t index : s.custom->bool_dependencies)
                    marks.template mark<bool_family>(pass_local_index(previous, ModelVariableType::Boolean, index));
#ifdef GECODE_HAS_SET_VARS
                for (std::uint32_t index : s.custom->set_dependencies)
                    marks.template mark<set_family>(pass_local_index(previous, ModelVariableType::Set, index));
#endif
            }
            if (const auto& custom = s.objective.custom) {
                for (std::uint32_t index : custom->integers)
                    marks.template mark<int_family>(pass_local_index(previous, ModelVariableType::Integer, index));
                for (std::uint32_t index : custom->booleans)
                    marks.template mark<bool_family>(pass_local_index(previous, ModelVariableType::Boolean, index));
#ifdef GECODE_HAS_SET_VARS
                for (std::uint32_t index : custom->sets)
                    marks.template mark<set_family>(pass_local_index(previous, ModelVariableType::Set, index));
#endif
            }
            if (s.objective.records)
                for (const auto& objective : *s.objective.records)
                    for (const auto& term : objective.terms)
                        marks.template mark<int_family>(term.variable);
            if (s.restart_relaxation)
                for (std::uint32_t index : *s.restart_relaxation)
                    marks.template mark<int_family>(pass_local_index(previous, ModelVariableType::Integer, index));
#ifdef GECODE_HAS_FLOAT_VARS
            if (s.custom)
                for (std::uint32_t index : s.custom->float_dependencies)
                    marks.template mark<float_family>(pass_local_index(previous, ModelVariableType::Float, index));
            if (s.objective.custom)
                for (std::uint32_t index : s.objective.custom->floats)
                    marks.template mark<float_family>(pass_local_index(previous, ModelVariableType::Float, index));
            if (s.objective.kind == ModelDetail::ObjectiveKind::Float)
                marks.template mark<float_family>(s.objective.float_variable);
#endif
            if (s.output)
                for (const auto& segment : s.output->segments) {
                    if (segment.kind == ModelOutputKind::IntScalar || segment.kind == ModelOutputKind::IntArray) {
                        for (std::uint32_t row = 0; row < segment.rows; row++)
                            for (std::uint32_t col = 0; col < segment.columns; col++)
                                marks.template mark<int_family>(segment.first + row * segment.stride + col);
                    } else if (segment.kind == ModelOutputKind::BoolScalar ||
                               segment.kind == ModelOutputKind::BoolArray) {
                        for (std::uint32_t col = 0; col < segment.columns; col++)
                            marks.template mark<bool_family>(segment.first + col);
#ifdef GECODE_HAS_SET_VARS
                    } else if (segment.kind == ModelOutputKind::SetScalar ||
                               segment.kind == ModelOutputKind::SetArray) {
                        for (std::uint32_t col = 0; col < segment.columns; col++)
                            marks.template mark<set_family>(segment.first + col);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                    } else if (segment.kind == ModelOutputKind::FloatScalar ||
                               segment.kind == ModelOutputKind::FloatArray) {
                        for (std::uint32_t col = 0; col < segment.columns; col++)
                            marks.template mark<float_family>(segment.first + col);
#endif
                    }
                }
            if (s.output)
                for (const auto& callback : s.output->callback_records) {
                    for (unsigned int i = 0; i < callback.int_count; i++)
                        marks.template mark<int_family>(
                            pass_local_index(previous, ModelVariableType::Integer,
                                             s.output->callback_dependencies[callback.int_first + i]));
                    for (unsigned int i = 0; i < callback.bool_count; i++)
                        marks.template mark<bool_family>(
                            pass_local_index(previous, ModelVariableType::Boolean,
                                             s.output->callback_dependencies[callback.bool_first + i]));
#ifdef GECODE_HAS_FLOAT_VARS
                    for (unsigned int i = 0; i < callback.float_count; i++)
                        marks.template mark<float_family>(
                            pass_local_index(previous, ModelVariableType::Float,
                                             s.output->callback_dependencies[callback.float_first + i]));
#endif
#ifdef GECODE_HAS_SET_VARS
                    for (unsigned int i = 0; i < callback.set_count; i++)
                        marks.template mark<set_family>(pass_local_index(
                            previous, ModelVariableType::Set, s.output->callback_dependencies[callback.set_first + i]));
#endif
                }
        }

        /// Keep every variable of a family live except its requested
        /// \a removals, which must not be live already.
        void
        retain_unrequested(const ModelDetail::PassState& edits, Pool<unsigned char>& live,
                           const Pool<std::uint32_t>& removals) {
            for (auto index : removals)
                if (index >= live.size() || live[index])
                    edits.reject("auxiliary removal has a surviving consumer or retained value");
            std::ranges::fill(live, 1);
            for (auto index : removals)
                live[index] = 0;
        }

        /// Whether \a state requests the removal of an auxiliary.
        bool
        removes_auxiliaries(const ModelDetail::PassState& state) noexcept {
            return std::ranges::any_of(state.remove,
                                       [](const Pool<std::uint32_t>& removals) { return !removals.empty(); });
        }

        /// Number the \a live variables of the family at index \a family in
        /// order in \a map, and return how many there are.
        std::size_t
        number_live(HandleMap::LocalMap& map, std::size_t family, const Pool<unsigned char>& live) {
            const std::size_t first = map.first(family);
            std::uint32_t next = 0;
            for (std::uint32_t i = 0; i < live.size(); i++)
                if (live[i])
                    map.indexes[first + i] = next++;
            return next;
        }

        /**
         * Number the \a live alias representatives of the family at index
         * \a family in order in \a map, map every other variable to its
         * representative, and return the intersected domains of the
         * representatives.
         */
        template <class Domain>
        ModelDetail::Pool<Domain>
        number_representatives(HandleMap::LocalMap& map, std::size_t family, const Pool<unsigned char>& live,
                               Representatives<Domain>& representatives) {
            std::uint32_t* const indexes = map.indexes.data() + map.first(family);
            std::uint32_t next = 0;
            for (std::uint32_t i = 0; i < live.size(); i++)
                if (live[i] && representatives.find(i) == i)
                    indexes[i] = next++;
            ModelDetail::Pool<Domain> domains;
            domains.resize(next);
            // Every representative is numbered before its members look it up.
            for (std::uint32_t i = 0; i < live.size(); i++) {
                const std::uint32_t representative = representatives.find(i);
                if (representative != i)
                    indexes[i] = indexes[representative];
                else if (indexes[i] != absent)
                    domains[indexes[i]] = representatives.domain[i];
            }
            return domains;
        }

        /// Return the \a kept entries of \a source whose \a live flag is set.
        /// Filling a presized pool keeps its size out of the loop, where
        /// pushing would carry it through memory on every entry.
        template <class T>
        ModelDetail::Pool<T>
        live_entries(const ModelDetail::Pool<T>& source, const Pool<unsigned char>& live, std::size_t kept) {
            ModelDetail::Pool<T> result;
            result.resize(kept);
            T* next = result.data();
            for (std::size_t i = 0; i < source.size(); i++)
                if (live[i])
                    *next++ = source[i];
            assert(next == result.data() + kept);
            return result;
        }

        /// Return the retention flags \a retained of the family at index
        /// \a family moved to its \a kept lowered indexes in \a map.
        ModelDetail::BitPool
        remapped_retention(const ModelDetail::BitPool& retained, const HandleMap::LocalMap& map, std::size_t family,
                           std::size_t kept) {
            ModelDetail::BitPool result(kept, false);
            const std::size_t first = map.first(family), count = map.counts[family];
            for (std::uint32_t i = 0; i < count; i++)
                if (retained[i])
                    result.set(map.indexes[first + i], true);
            return result;
        }

        BasicRemapping
        remap_basic(ModelDetail::Store& s, ModelDetail::HandleMap& handles, ModelCompileReport& report,
                    BasicAnalysis& analysis, bool do_liveness, ModelDetail::PassState* edits = nullptr,
                    const ModelDetail::HandleMap* previous = nullptr) {
            Representatives<ModelDetail::IntDomain>& representatives = analysis.representatives;
            const Pool<unsigned char>& aliases = analysis.aliases;
            BasicRemapping remapping;
            for (std::size_t family = 0; family < family_count; family++)
                remapping.live[family].assign(analysis.counts[family], do_liveness ? 0 : 1);
            // Pinned and fixed integers are observed directly, so they stay live.
            if (do_liveness)
                for (std::uint32_t i = 0; i < analysis.roles.size(); i++)
                    remapping.live[int_family][i] = analysis.roles[i] != AliasRole::Free;
            LiveMarks marks(remapping.live, representatives, analysis.bool_representatives);
            mark_roots(marks, s, analysis.counts, previous);
            for (std::size_t oi = 0; oi < s.operations.size(); oi++) {
                if (aliases[oi])
                    continue;
                const auto& operation = s.operations[oi];
                switch (ModelDetail::operand_scope(operation.kind)) {
                case ModelDetail::OperandScope::EarlyForm:
                    // Only staged runs precede mandatory legalization.
                    if (!previous)
                        throw ModelInvalidState("Model::compile: raw record after legalization");
                    [[fallthrough]];
                case ModelDetail::OperandScope::Constraint:
                case ModelDetail::OperandScope::Branch:
                    ModelDetail::for_each_operand(
                        s, operation, [marks](std::uint32_t i) { marks.mark<int_family>(i); },
                        [marks](std::uint32_t i) { marks.mark<bool_family>(i); },
                        [marks](std::uint32_t i) { marks.mark<set_family>(i); },
                        [marks](std::uint32_t i) { marks.mark<float_family>(i); });
                    break;
                case ModelDetail::OperandScope::Opaque:
                    break;
                }
            }
            if (edits) {
                for (auto index : edits->remove[int_family])
                    if (representatives.find(index) != index)
                        edits->reject("cannot remove an aliased identity");
                for (std::size_t family = 0; family < family_count; family++)
                    retain_unrequested(*edits, remapping.live[family], edits->remove[family]);
            }
            handles.local = std::make_unique<HandleMap::LocalMap>();
            HandleMap::LocalMap& map = *handles.local;
            for (std::size_t family = 0; family < family_count; family++)
                map.counts[family] = static_cast<std::uint32_t>(analysis.counts[family]);
            map.indexes.resize(map.total_count(), absent);
            remapping.int_domains =
                number_representatives(map, int_family, remapping.live[int_family], representatives);
            remapping.bool_domains =
                number_representatives(map, bool_family, remapping.live[bool_family], analysis.bool_representatives);
            FamilyArray<std::size_t> kept{};
            for (std::size_t family = 0; family < family_count; family++)
                if (family == int_family)
                    kept[family] = remapping.int_domains.size();
                else if (family == bool_family)
                    kept[family] = remapping.bool_domains.size();
                else
                    kept[family] = number_live(map, family, remapping.live[family]);
#ifdef GECODE_HAS_FLOAT_VARS
            if (s.floats)
                remapping.float_domains =
                    live_entries(s.floats->domains, remapping.live[float_family], kept[float_family]);
#endif
            for_each_family([&]<class F>(std::type_identity<F>) {
                constexpr std::size_t family = family_index<F>();
                if (auto& retained = F::retained(s))
                    *retained = remapped_retention(*retained, map, family, kept[family]);
            });
            std::size_t removed = 0;
            for (std::size_t family = 0; family < family_count; family++)
                removed += analysis.counts[family] - kept[family];
            report.dead_variables = static_cast<std::uint32_t>(removed - report.aliases);

            return remapping;
        }

        // Each helper appends one unmapped record. BasicRebuild remaps it and
        // retains its operation, or removes that exact family tail when CSE
        // rejects the candidate.
        /// Append \a record to \a records and return its index.
        template <class Record>
        std::uint32_t
        append_record(ModelDetail::Pool<Record>& records, const Record& record) {
            assert(records.size() < std::numeric_limits<std::uint32_t>::max());
            const auto index = static_cast<std::uint32_t>(records.size());
            records.push_back(record);
            return index;
        }

#ifdef GECODE_HAS_SET_VARS
        /*
         * Set operation chains. Each binary operation of a chain such as
         * (a + b) + c is one Algebra record, and auxiliaries join them. When
         * nothing else observes a joining auxiliary, the records of the same
         * operation merge into one n-ary record over the operands, as
         * MiniModel posts.
         */

        /// Marks set variables with the interface of LiveMarks and ignores the
        /// other families.
        class SetMarks {
        public:
            explicit SetMarks(Pool<unsigned char>& marked0) : marked(marked0) {}
            template <std::size_t family>
            void
            mark(std::uint32_t i) const {
                if constexpr (family == set_family)
                    marked[i] = 1;
            }
            void
            mark(ModelVariableType type, std::uint32_t i) const {
                if (type == ModelVariableType::Set)
                    marked[i] = 1;
            }

        private:
            Pool<unsigned char>& marked;
        };

        /// Whether \a r is a union, disjoint union or intersection Algebra record.
        bool
        is_associative_algebra(const ModelDetail::SetRecord& r) noexcept {
            return r.opcode == ModelDetail::SetOpcode::Algebra &&
                   (r.relation == std::to_underlying(SOT_UNION) ||
                    r.relation == std::to_underlying(SOT_DISJOINT_UNION) ||
                    r.relation == std::to_underlying(SOT_INTERSECTION));
        }

        /// Whether operation \a operation of \a s is an associative Algebra record.
        bool
        is_associative_algebra(const Store& s, const Operation& operation) noexcept {
            return operation.kind == OperationKind::Set && is_associative_algebra(s.sets->records[operation.index]);
        }

        /// Whether set \a i of \a m has the domain of a fresh auxiliary, which
        /// constrains nothing.
        bool
        has_free_domain(const ModelDetail::SetModule& m, std::uint32_t i) noexcept {
            const ModelDetail::SetDomain& d = m.domains[i];
            return d.glb_ranges == 0 && d.lub_ranges == 1 && m.bounds[d.first] == Set::Limits::min &&
                   m.bounds[d.first + 1] == Set::Limits::max && d.card_min == 0 && d.card_max == Set::Limits::card;
        }

        /// The associative Algebra records around each set of a store.
        struct SetChainLinks {
            /// An operation whose record has the set as its result, or absent.
            Pool<std::uint32_t> producer;
            /// An operation whose record has the set as an operand, or absent.
            Pool<std::uint32_t> consumer;
            /// The occurrences of the set in all operations.
            Pool<std::uint32_t> uses;
            /// Whether the set stays observable apart from the operations.
            Pool<unsigned char> rooted;
            /// The number of rewrite barriers before each operation.
            Pool<std::uint32_t> segment;
        };

        /// Return the chain links of the sets of \a s; staged runs map
        /// authored indexes through \a previous.
        SetChainLinks
        link_set_chains(Store& s, const HandleMap* previous) {
            const std::size_t count = s.sets->domains.size();
            SetChainLinks links{Pool<std::uint32_t>(count, absent), Pool<std::uint32_t>(count, absent),
                                Pool<std::uint32_t>(count, 0), Pool<unsigned char>(count, 0),
                                Pool<std::uint32_t>(s.operations.size(), 0)};
            mark_roots(SetMarks(links.rooted), s, ModelDetail::variable_counts(s), previous);
            std::uint32_t segment = 0;
            for (std::uint32_t oi = 0; oi < s.operations.size(); oi++) {
                const Operation& operation = s.operations[oi];
                links.segment[oi] = segment;
                if (ModelDetail::is_rewrite_barrier(s, operation))
                    ++segment;
                if (ModelDetail::operand_scope(operation.kind) == ModelDetail::OperandScope::Opaque)
                    continue;
                ModelDetail::for_each_operand(
                    s, operation, [](std::uint32_t) {}, [](std::uint32_t) {},
                    [&links](std::uint32_t i) { ++links.uses[i]; }, [](std::uint32_t) {});
                if (!is_associative_algebra(s, operation))
                    continue;
                // Algebra records keep their result set in control.
                const ModelDetail::SetRecord& r = s.sets->records[operation.index];
                links.producer[r.control] = oi;
                links.consumer[r.left] = oi;
                links.consumer[r.right] = oi;
            }
            return links;
        }

        /**
         * Whether set \a i of \a s only joins the record that produces it to
         * one consumer record of the same operation with no rewrite barrier
         * between them, so that the consumer absorbs the producer.
         */
        bool
        is_chain_link(const Store& s, const SetChainLinks& links, std::uint32_t i) {
            const std::uint32_t producer = links.producer[i], consumer = links.consumer[i];
            // Two uses are the result of the producer and one operand of the consumer.
            if (links.rooted[i] || links.uses[i] != 2 || producer == absent || consumer == absent ||
                producer == consumer || links.segment[producer] != links.segment[consumer])
                return false;
            const auto& records = s.sets->records;
            return records[s.operations[producer].index].relation == records[s.operations[consumer].index].relation &&
                   has_free_domain(*s.sets, i);
        }

        /**
         * Collect in \a leaves, in order, the operands of the chain of \a s
         * that ends at operation \a root, flag the operations it absorbs in
         * \a absorbed, and return whether there are any. \a pending is
         * scratch space, so that long chains need no recursion.
         */
        bool
        collect_chain(const Store& s, const SetChainLinks& links, std::uint32_t root, Pool<std::uint32_t>& leaves,
                      Pool<std::uint32_t>& pending, Pool<unsigned char>& absorbed) {
            leaves.clear();
            const ModelDetail::SetRecord& last = s.sets->records[s.operations[root].index];
            pending.push_back(last.right);
            pending.push_back(last.left);
            bool absorbs = false;
            while (!pending.empty()) {
                const std::uint32_t set = pending.back();
                pending.pop_back();
                if (!is_chain_link(s, links, set)) {
                    leaves.push_back(set);
                    continue;
                }
                const std::uint32_t producer = links.producer[set];
                const ModelDetail::SetRecord& link = s.sets->records[s.operations[producer].index];
                absorbed[producer] = 1;
                absorbs = true;
                pending.push_back(link.right);
                pending.push_back(link.left);
            }
            return absorbs;
        }

        /// Append to \a m the n-ary record of the operation of Algebra record
        /// \a last over \a leaves, and return its index.
        std::uint32_t
        append_chain_record(ModelDetail::SetModule& m, const ModelDetail::SetRecord& last,
                            const Pool<std::uint32_t>& leaves) {
            // A merge adds records and operands, so it checks the index limits.
            if (leaves.size() > std::numeric_limits<std::uint32_t>::max() - m.array_sets.size() ||
                m.array_records.size() >= std::numeric_limits<std::uint32_t>::max())
                throw ModelLimitExceeded("Model::compile: set array index exhausted");
            const bool intersection = last.relation == std::to_underlying(SOT_INTERSECTION);
            ModelDetail::SetArrayRecord record{};
            record.kind = intersection ? ModelDetail::SetArrayKind::Intersect : ModelDetail::SetArrayKind::Union;
            // An Intersect record keeps SOT_UNION; a Union record tells a disjoint union apart.
            record.op = intersection ? std::to_underlying(SOT_UNION) : last.relation;
            record.first = static_cast<std::uint32_t>(m.array_sets.size());
            record.count = static_cast<std::uint32_t>(leaves.size());
            record.result = last.control;
            record.ipl = last.ipl;
            record.flags = ModelDetail::SetArrayFlag::set_result;
            m.array_sets.append(leaves.begin(), leaves.end());
            return append_record(m.array_records, record);
        }

        /**
         * Merge each chain of union, disjoint union or intersection Algebra
         * records of \a s into one Union or Intersect record over its
         * operands, at the position of its last record. A chain joins its
         * records through sets that is_chain_link() accepts. Staged runs map
         * authored indexes through \a previous.
         */
        void
        merge_set_chains(Store& s, const HandleMap* previous) {
            if (!s.sets || std::ranges::none_of(s.operations, [&s](const Operation& operation) {
                    return is_associative_algebra(s, operation);
                }))
                return;
            const SetChainLinks links = link_set_chains(s, previous);
            const std::size_t count = s.operations.size();
            Pool<std::uint32_t> merged(count, absent);
            Pool<unsigned char> absorbed(count, 0);
            Pool<std::uint32_t> leaves, pending;
            bool merges = false;
            for (std::uint32_t oi = 0; oi < count; oi++) {
                if (!is_associative_algebra(s, s.operations[oi]))
                    continue;
                const ModelDetail::SetRecord& last = s.sets->records[s.operations[oi].index];
                if (is_chain_link(s, links, last.control) || !collect_chain(s, links, oi, leaves, pending, absorbed))
                    continue;
                merged[oi] = append_chain_record(*s.sets, last, leaves);
                merges = true;
            }
            if (!merges)
                return;
            Pool<Operation> operations;
            operations.reserve(count);
            for (std::uint32_t oi = 0; oi < count; oi++)
                if (merged[oi] != absent)
                    operations.push_back({merged[oi], OperationKind::SetArray, s.operations[oi].flags});
                else if (!absorbed[oi])
                    operations.push_back(s.operations[oi]);
            s.operations.swap(operations);
        }
#endif

        /// Apply the store rewrites of normalization to \a s; staged runs map
        /// authored indexes through \a previous.
        void
        normalize(Store& s, const HandleMap* previous) {
            fold_fixed_ints(s);
#ifdef GECODE_HAS_SET_VARS
            merge_set_chains(s, previous);
#else
            (void)previous;
#endif
        }

        /// Source integer range [first,end) at \a offset among the grid cells.
        struct GridSpan {
            std::uint32_t first, end, offset;
        };

        /// Return the entry of \a mapping for source variable \a i of the
        /// family at index \a family, which a disabled family has none of.
        template <std::size_t family>
        std::uint32_t
        mapped_variable(const HandleMap::LocalMap& mapping, std::uint32_t i) {
            if constexpr (family < family_count) {
                return mapping.indexes[mapping.first(family) + i];
            } else {
                GECODE_NEVER;
                return absent;
            }
        }

        /// Return \a source with its layouts remapped through the
        /// pre-compaction \a mapping, where \a grid_keys are its affine grids.
        std::shared_ptr<ModelDetail::OutputStore>
        remapped_output(const ModelDetail::OutputStore& source, const ModelDetail::HandleMap::LocalMap& mapping,
                        const Pool<GridKey>& grid_keys) {
            auto output = std::make_shared<ModelDetail::OutputStore>(source);
            struct GridPlan {
                GridKey key;
                std::uint32_t first, stride;
            };
            Pool<GridPlan> grids;
            grids.reserve(grid_keys.size());
            for (const GridKey& key : grid_keys)
                grids.push_back({key, 0, 0});
            bool has_explicit = false;
            for (GridPlan& grid : grids) {
                grid.first = mapped_variable<int_family>(mapping, grid.key.first);
                grid.stride = grid.key.rows > 1
                                  ? mapped_variable<int_family>(mapping, grid.key.first + grid.key.stride) - grid.first
                                  : grid.key.stride;
                bool affine = true;
                // Every cell is live and represents its own alias class, so
                // matching row endpoints also proves contiguous mapped columns.
                for (std::uint32_t row = 0; affine && row < grid.key.rows; row++) {
                    const std::uint32_t source = grid.key.first + row * grid.key.stride;
                    const std::uint64_t expected =
                        static_cast<std::uint64_t>(grid.first) + static_cast<std::uint64_t>(row) * grid.stride;
                    affine = mapped_variable<int_family>(mapping, source) == expected &&
                             mapped_variable<int_family>(mapping, source + grid.key.columns - 1) ==
                                 expected + grid.key.columns - 1;
                }
                if (!affine) {
                    grid.stride = ModelDetail::OutputStore::explicit_grid_stride;
                    has_explicit = true;
                }
            }
            std::shared_ptr<ModelDetail::GridIndexStore> grid_indexes;
            Pool<GridSpan> explicit_spans;
            if (has_explicit) {
                grid_indexes = std::make_shared<ModelDetail::GridIndexStore>();
                for (const GridPlan& grid : grids)
                    if (grid.stride == ModelDetail::OutputStore::explicit_grid_stride)
                        for (std::uint32_t row = 0; row < grid.key.rows; row++) {
                            const std::uint32_t first = grid.key.first + row * grid.key.stride;
                            explicit_spans.push_back({first, first + grid.key.columns, 0});
                        }
                std::ranges::sort(explicit_spans, [](const GridSpan& a, const GridSpan& b) {
                    return a.first < b.first || (a.first == b.first && a.end < b.end);
                });
                std::size_t merged = 0;
                for (const GridSpan& span : explicit_spans) {
                    if (merged && span.first <= explicit_spans[merged - 1].end)
                        explicit_spans[merged - 1].end = std::max(explicit_spans[merged - 1].end, span.end);
                    else
                        explicit_spans[merged++] = span;
                }
                explicit_spans.resize(merged);
                std::size_t cells = 0;
                for (GridSpan& span : explicit_spans) {
                    span.offset = static_cast<std::uint32_t>(cells);
                    cells += span.end - span.first;
                }
                grid_indexes->cells.reserve(cells);
                for (const GridSpan& span : explicit_spans)
                    for (std::uint32_t source = span.first; source < span.end; source++)
                        grid_indexes->cells.push_back(mapped_variable<int_family>(mapping, source));
                std::size_t rows = 0;
                for (const GridPlan& grid : grids)
                    if (grid.stride == ModelDetail::OutputStore::explicit_grid_stride)
                        rows += grid.key.rows;
                grid_indexes->rows.reserve(rows);
                for (GridPlan& grid : grids) {
                    if (grid.stride != ModelDetail::OutputStore::explicit_grid_stride)
                        continue;
                    grid.first = static_cast<std::uint32_t>(grid_indexes->rows.size());
                    for (std::uint32_t row = 0; row < grid.key.rows; row++) {
                        const std::uint32_t source = grid.key.first + row * grid.key.stride;
                        auto* const span = std::ranges::upper_bound(explicit_spans, source, {}, &GridSpan::end);
                        assert(span != explicit_spans.end() && source >= span->first &&
                               grid.key.columns <= span->end - source);
                        grid_indexes->rows.push_back(span->offset + source - span->first);
                    }
                }
            }
            for (auto& segment : output->segments) {
                if (segment.kind == ModelOutputKind::IntScalar ||
                    (segment.kind == ModelOutputKind::IntArray && segment.columns)) {
                    const std::uint32_t first = mapped_variable<int_family>(mapping, segment.first);
                    if (segment.rows > 1)
                        segment.stride = mapped_variable<int_family>(mapping, segment.first + segment.stride) - first;
                    segment.first = first;
                } else if (segment.kind == ModelOutputKind::IntGrid) {
                    if (segment.size() == 0) {
                        segment.first = segment.stride = 0;
                        continue;
                    }
                    if (segment.stride == ModelDetail::OutputStore::explicit_grid_stride) {
                        const auto& old = source.grid_indexes;
                        if (!grid_indexes)
                            grid_indexes = std::make_shared<ModelDetail::GridIndexStore>();
                        const auto first = segment.first;
                        segment.first = static_cast<std::uint32_t>(grid_indexes->rows.size());
                        for (std::uint32_t row = 0; row < segment.rows; ++row) {
                            grid_indexes->rows.push_back(static_cast<std::uint32_t>(grid_indexes->cells.size()));
                            const auto cells = old->rows[first + row];
                            for (std::uint32_t col = 0; col < segment.columns; ++col)
                                grid_indexes->cells.push_back(
                                    mapped_variable<int_family>(mapping, old->cells[cells + col]));
                        }
                        continue;
                    }
                    const GridKey key = {segment.first, segment.stride, segment.rows, segment.columns};
                    auto* const grid = std::ranges::lower_bound(grids, key, {}, &GridPlan::key);
                    assert(grid != grids.end() && grid->key == key);
                    segment.first = grid->first;
                    segment.stride = grid->stride;
                } else if (segment.kind == ModelOutputKind::BoolScalar ||
                           (segment.kind == ModelOutputKind::BoolArray && segment.columns)) {
                    segment.first = mapped_variable<bool_family>(mapping, segment.first);
#ifdef GECODE_HAS_FLOAT_VARS
                } else if (segment.kind == ModelOutputKind::FloatScalar ||
                           (segment.kind == ModelOutputKind::FloatArray && segment.columns)) {
                    segment.first = mapped_variable<float_family>(mapping, segment.first);
#endif
#ifdef GECODE_HAS_SET_VARS
                } else if (segment.kind == ModelOutputKind::SetScalar ||
                           (segment.kind == ModelOutputKind::SetArray && segment.columns)) {
                    segment.first = mapped_variable<set_family>(mapping, segment.first);
#endif
                }
            }
            output->grid_indexes = std::move(grid_indexes);
            return output;
        }

        /**
         * Open-addressing table of the retained operations that CSE may match.
         * Slots store the low bits of key hashes, which are compared before
         * any key. The table and its occupied-slot list live in a region; a
         * barrier clears both.
         */
        class CseTable {
        public:
            enum class Outcome { Duplicate, Empty, Exhausted };
            /// Outcome of probing for a candidate and its empty slot, if any.
            struct Probe {
                Outcome outcome;
                std::size_t slot;
            };

            /// Initialize for at most \a candidates insertions.
            CseTable(Region& region, std::size_t candidates) : capacity(candidates ? 8 : 0), used(0) {
                while (capacity < candidates * 2 && capacity <= std::numeric_limits<std::size_t>::max() / 2)
                    capacity *= 2;
                slots = region.alloc<Slot>(static_cast<unsigned long>(capacity));
                // Entries below used are written before they are read.
                occupied = static_cast<std::size_t*>(region.ralloc(candidates * sizeof(std::size_t)));
            }
            /// Probe for a retained operation with \a hash for which \a matches
            /// holds, stopping at the first empty slot.
            template <class Matches>
            Probe
            find(std::size_t hash, Matches matches) const {
                const std::uint32_t stored = static_cast<std::uint32_t>(hash);
                std::size_t slot = hash & (capacity - 1);
                for (std::size_t probes = 0; probes < capacity; probes++, slot = (slot + 1) & (capacity - 1)) {
                    if (slots[slot].operation == 0)
                        return {Outcome::Empty, slot};
                    if (slots[slot].hash == stored && matches(slots[slot].operation - 1))
                        return {Outcome::Duplicate, slot};
                }
                return {Outcome::Exhausted, capacity};
            }
            /// Store \a operation with \a hash in the empty \a slot.
            void
            insert(std::size_t slot, std::size_t hash, std::uint32_t operation) {
                slots[slot] = {static_cast<std::uint32_t>(hash), operation + 1};
                occupied[used++] = slot;
            }
            /// Forget every stored operation.
            void
            clear() {
                for (std::size_t i = 0; i < used; i++)
                    slots[occupied[i]].operation = 0;
                used = 0;
            }

        private:
            /// A zero operation marks an empty slot; others store one more than
            /// the retained operation.
            struct Slot {
                std::uint32_t hash;
                std::uint32_t operation;
            };
            Slot* slots;
            std::size_t capacity;
            std::size_t* occupied;
            std::size_t used;
        };

        /**
         * Sort the terms of pool[first,end) by variable, merge repeated
         * variables and drop zero coefficients, shrinking the pool. Return the
         * merged term count.
         */
        template <class Term>
        std::uint32_t
        merge_terms(ModelDetail::Pool<Term>& pool, std::size_t first) {
            // Rows posted in canonical order need no sort.
            bool canonical = true;
            for (std::size_t i = first; canonical && i < pool.size(); i++) {
                Int::Limits::check(pool[i].coefficient, "Model::compile");
                canonical = pool[i].coefficient != 0 && (i == first || pool[i - 1].variable < pool[i].variable);
            }
            if (canonical)
                return static_cast<std::uint32_t>(pool.size() - first);
            std::sort(pool.begin() + first, pool.end(),
                      [](const Term& a, const Term& b) { return a.variable < b.variable; });
            std::size_t merged = first;
            for (std::size_t i = first; i < pool.size();) {
                const std::uint32_t variable = pool[i].variable;
                long long coefficient = 0;
                do {
                    coefficient += pool[i++].coefficient;
                } while (i < pool.size() && pool[i].variable == variable);
                Int::Limits::check(coefficient, "Model::compile");
                if (coefficient != 0)
                    pool[merged++] = {variable, static_cast<int>(coefficient)};
            }
            pool.truncate(merged);
            return static_cast<std::uint32_t>(merged - first);
        }

        /// Removes repeated variables from appended branch spans.
        class RepeatFilter {
        public:
            /// Initialize for variables below \a variables.
            RepeatFilter(Region& region, std::size_t variables)
                : seen(region.alloc<std::uint32_t>(static_cast<unsigned long>(variables))), size(variables),
                  generation(0) {}
            /// Keep the first occurrence of each variable in pool[first,end),
            /// shrinking the pool, and return the kept count. Capacity that
            /// removed repeats leave unused is released, so a branch over aliased
            /// variables does not retain its source span.
            std::uint32_t
            keep_first(ModelDetail::Pool<std::uint32_t>& pool, std::size_t first) {
                if (++generation == 0) {
                    std::fill(seen, seen + size, 0);
                    ++generation;
                }
                std::size_t kept = first;
                for (std::size_t i = first; i < pool.size(); i++) {
                    const std::uint32_t variable = pool[i];
                    if (seen[variable] == generation)
                        continue;
                    seen[variable] = generation;
                    pool[kept++] = variable;
                }
                pool.truncate(kept);
                if (pool.capacity() / 2 > kept)
                    pool.shrink_to_fit();
                return static_cast<std::uint32_t>(kept - first);
            }

        private:
            std::uint32_t* seen;
            std::size_t size;
            std::uint32_t generation;
        };

        /// Record pools of the source store that Basic reconstruction copies
        /// from. Only staged runs, which preserve the map, also take the
        /// expression, early-form, automaton and set-global pools.
        struct SourcePools {
            decltype(Store::operations) operations;
            decltype(Store::linear_terms) linear_terms;
            decltype(Store::linears) linears;
            decltype(Store::core) core;
            decltype(Store::distinct_terms) distinct_terms;
            decltype(Store::distincts) distincts;
            decltype(Store::bool_variables) bool_variables;
            decltype(Store::clauses) clauses;
            decltype(Store::int_branch_variables) int_branch_variables;
            decltype(Store::int_branches) int_branches;
            decltype(Store::bool_branch_variables) bool_branch_variables;
            decltype(Store::bool_branches) bool_branches;
            decltype(Store::lookups) lookups;
            decltype(Store::globals) globals;
            decltype(Store::graphs) graphs;
            decltype(Store::scheduling) scheduling;
            decltype(Store::automata) automata;
#ifdef GECODE_HAS_FLOAT_VARS
            decltype(Store::floats) floats;
#endif
#ifdef GECODE_HAS_SET_VARS
            decltype(Store::sets) sets;
#endif
        };

        /**
         * Basic reconstruction of one store. It takes the source pools, then
         * copies each surviving operation in posting order into fresh pools,
         * remapping its operands through the handle map and, under CSE,
         * dropping it when a retained operation has the same key. The steps
         * run in the order reconstruct_basic calls them.
         *
         * Each copy appends the record with its source operands, remaps them
         * in place and retains the operation, or truncates exactly what it
         * appended when CSE rejects it. A copy never appends more than its
         * source record holds, so no target index outgrows its source.
         */
        class BasicRebuild {
        public:
            BasicRebuild(Store& s0, HandleMap::LocalMap& mapping0, ModelCompileReport& report0,
                         const BasicRemapping& remapping, bool cse0, bool normalization0, bool preserve_map0)
                : s(s0), mapping(mapping0), report(report0), cse(cse0), normalization(normalization0),
                  preserve_map(preserve_map0), table(region, cse0 ? keyed_operations(s0.operations) : 0),
                  stored_key(heap), int_branch_repeats(region, remapping.int_domains.size()),
                  bool_branch_repeats(region, remapping.bool_domains.size())
#ifdef GECODE_HAS_FLOAT_VARS
                  ,
                  float_branch_repeats(region, s0.floats ? s0.floats->domains.size() : 0)
#endif
#ifdef GECODE_HAS_SET_VARS
                  ,
                  set_branch_repeats(region, s0.sets ? s0.sets->domains.size() : 0)
#endif
            {
            }

            /// Rewrite expression operands to handles of their mapped variables
            /// in the origin of the store, before the expression pools move.
            void
            rewrite_expression_handles() {
                ModelDetail::ExpressionRemapper expressions(
                    [&](ModelVariableType family, std::uint64_t id) {
                        const std::uint32_t mapped = mapping.lowered(family, handle_index(id));
                        if (mapped == absent)
                            throw ModelInvalidState("Model::compile: removed expression operand");
                        return ModelDetail::make_handle(s.origin, mapped);
                    },
                    true);
                expressions.store(s);
                s.origin_first = {};
            }

            /// Move the source pools out of the store, leaving them empty.
            void
            capture_source_pools() {
                using std::exchange;
                source.operations = exchange(s.operations, {});
                source.linear_terms = exchange(s.linear_terms, {});
                source.linears = exchange(s.linears, {});
                source.core = exchange(s.core, {});
                source.distinct_terms = exchange(s.distinct_terms, {});
                source.distincts = exchange(s.distincts, {});
                source.bool_variables = exchange(s.bool_variables, {});
                source.clauses = exchange(s.clauses, {});
                source.int_branch_variables = exchange(s.int_branch_variables, {});
                source.int_branches = exchange(s.int_branches, {});
                source.bool_branch_variables = exchange(s.bool_branch_variables, {});
                source.bool_branches = exchange(s.bool_branches, {});
                source.lookups = exchange(s.lookups, {});
                source.globals = exchange(s.globals, {});
                source.graphs = exchange(s.graphs, {});
                source.scheduling = exchange(s.scheduling, {});
#ifdef GECODE_HAS_FLOAT_VARS
                source.floats = exchange(s.floats, {});
#endif
#ifdef GECODE_HAS_SET_VARS
                source.sets = exchange(s.sets, {});
#endif
                if (preserve_map)
                    source.automata = exchange(s.automata, {});
                else
                    restore_source_indexed_families();
                packing_producers.assign(source.scheduling ? source.scheduling->packing.records.size() : 0, absent);
            }

            /**
             * Without a preserved map, the array-update, symmetry, expression
             * and set-global records keep their source indexes: move them back
             * into the target modules. Automaton records stay in the store.
             */
            void
            restore_source_indexed_families() {
                if (source.core) {
                    auto& core = ensure_module(s.core);
                    core.int_expressions = std::move(source.core->int_expressions);
                    core.bool_expressions = std::move(source.core->bool_expressions);
                }
                if (source.globals) {
                    auto& globals = ensure_module(s.globals);
                    globals.array_updates = std::move(source.globals->array_updates);
                    globals.symmetries = std::move(source.globals->symmetries);
                }
#ifdef GECODE_HAS_FLOAT_VARS
                if (source.floats)
                    ensure_module(s.floats).expressions = std::move(source.floats->expressions);
#endif
#ifdef GECODE_HAS_SET_VARS
                if (source.sets) {
                    auto& sets = ensure_module(s.sets);
                    sets.expressions = std::move(source.sets->expressions);
                    sets.globals = std::move(source.sets->globals);
                }
#endif
            }

            /// Install the live domains of \a remapping.
            void
            install_remapped_domains(BasicRemapping& remapping) {
                s.int_domains = std::move(remapping.int_domains);
                s.bool_domains = std::move(remapping.bool_domains);
#ifdef GECODE_HAS_FLOAT_VARS
                if (source.floats)
                    ensure_module(s.floats).domains = std::move(remapping.float_domains);
#endif
#ifdef GECODE_HAS_SET_VARS
                auto& sets = ensure_module(s.sets);
                if (source.sets)
                    for (std::uint32_t i = 0; i < source.sets->domains.size(); i++) {
                        if (!remapping.live[set_family][i])
                            continue;
                        const auto& old = source.sets->domains[i];
                        auto domain = old;
                        domain.first = static_cast<std::uint32_t>(sets.bounds.size());
                        const auto count = 2U * (domain.glb_ranges + domain.lub_ranges);
                        sets.bounds.append(source.sets->bounds.begin() + old.first,
                                           source.sets->bounds.begin() + old.first + count);
                        sets.domains.push_back(domain);
                    }
#endif
            }

            /// Keep the \a views whose endpoints both survive, one per integer.
            void
            remap_bool2int_views(ModelDetail::Pool<ModelDetail::Bool2IntView>& views) {
                std::size_t kept = 0;
                for (const auto& view : views) {
                    const std::uint32_t integer = map<int_family>(view.integer);
                    const std::uint32_t boolean = map<bool_family>(view.boolean);
                    if (integer != absent && boolean != absent)
                        views[kept++] = {integer, boolean};
                }
                views.truncate(kept);
                std::ranges::sort(views, [](const ModelDetail::Bool2IntView& a, const ModelDetail::Bool2IntView& b) {
                    return a.integer < b.integer || (a.integer == b.integer && a.boolean < b.boolean);
                });
                views.truncate(std::ranges::unique(
                                   views, [](const ModelDetail::Bool2IntView& a,
                                             const ModelDetail::Bool2IntView& b) { return a.integer == b.integer; })
                                   .begin() -
                               views.begin());
            }

            /// Copy the source operations that are not \a aliases in posting order.
            void
            copy_operations(const Pool<unsigned char>& aliases) {
                for (std::size_t oi = 0; oi < source.operations.size(); oi++) {
                    const Operation& operation = source.operations[oi];
                    if (preserve_map)
                        source_flags = operation.flags;
                    if (aliases[oi])
                        continue;
                    // CSE never merges an operation with one retained before a barrier.
                    if (ModelDetail::is_rewrite_barrier(source.scheduling.get(), operation))
                        table.clear();
                    copy_operation(operation);
                }
            }

            /// Rebuild the graph pools after the stream that refers to them.
            void
            rebuild_graph_records() {
                using K = OperationKind;
                if (!source.graphs || !source.graphs->has_graph_records())
                    return;
                const auto& from = *source.graphs;
                auto& g = ensure_module(s.graphs);
                auto rooted = [&](K kind, const auto& records, auto& copies) {
                    rebuild_records(kind, records, [&](const auto& old) {
                        auto record = old;
                        record.node_first = append_span(g.nodes, from.nodes, old.node_first, old.node_count);
                        record.edge_first = append_span(g.edges, from.edges, old.edge_first, old.edge_count);
                        copies.push_back(record);
                        return remap_record(kind, copies.size() - 1);
                    });
                };
                rooted(K::Reachability, from.reachability, g.reachability);
                rooted(K::Tree, from.trees, g.trees);
                rebuild_records(K::WeightedTree, from.weighted_trees, [&](const auto& old) {
                    auto record = old;
                    record.edge_first =
                        append_span(g.weighted_edges, from.weighted_edges, old.edge_first, old.edge_count);
                    g.weighted_trees.push_back(record);
                    return remap_record(K::WeightedTree, g.weighted_trees.size() - 1);
                });
                rebuild_records(K::Path, from.paths, [&](const auto& old) {
                    auto record = old;
                    record.node_first = append_span(g.nodes, from.nodes, old.node_first, old.node_count);
                    record.edge_first = old.weighted ? append_span(g.weighted_edges, from.weighted_edges,
                                                                   old.edge_first, old.edge_count)
                                                     : append_span(g.edges, from.edges, old.edge_first, old.edge_count);
                    g.paths.push_back(record);
                    return remap_record(K::Path, g.paths.size() - 1);
                });
                rebuild_records(K::Steiner, from.steiners, [&](const auto& old) {
                    auto record = old;
                    record.node_first = append_span(g.nodes, from.nodes, old.node_first, old.node_count);
                    record.edge_first =
                        append_span(g.weighted_edges, from.weighted_edges, old.edge_first, old.edge_count);
                    g.steiners.push_back(record);
                    return remap_record(K::Steiner, g.steiners.size() - 1);
                });
            }

            /// Without a preserved map, network-flow and automaton records keep
            /// their source indexes: copy their pools whole and remap operands.
            void
            remap_verbatim_records() {
                if (preserve_map)
                    return;
                if (source.graphs && !source.graphs->flows.records.empty()) {
                    auto& flows = ensure_module(s.graphs).flows;
                    flows = source.graphs->flows;
                    for (std::size_t i = 0; i < flows.records.size(); i++)
                        (void)remap_record(OperationKind::NetworkFlow, i);
                }
                if (s.automata) {
                    s.automata = std::make_shared<ModelDetail::AutomatonStore>(*s.automata);
                    for (std::size_t i = 0; i < s.automata->records.size(); i++)
                        (void)remap_record(OperationKind::Extensional, i);
                    for (std::size_t i = 0; i < s.automata->cost_regular_records.size(); i++)
                        (void)remap_record(OperationKind::CostRegular, i);
                }
            }

            /// Remap the variables of the integer and float objectives.
            void
            remap_objectives() {
                if (s.objective.records) {
                    auto objectives =
                        std::make_shared<ModelDetail::Pool<ModelDetail::ObjectiveRecord>>(*s.objective.records);
                    for (auto& objective : *objectives)
                        for (auto& term : objective.terms)
                            term.variable = map<int_family>(term.variable);
                    s.objective.records = std::move(objectives);
                }
#ifdef GECODE_HAS_FLOAT_VARS
                if (s.objective.kind == ModelDetail::ObjectiveKind::Float)
                    s.objective.float_variable = map<float_family>(s.objective.float_variable);
#endif
            }

            /// Remap the output layouts, where \a grids are the affine grids.
            void
            remap_output(const Pool<GridKey>& grids) {
                if (s.output)
                    s.output = remapped_output(*s.output, mapping, grids);
            }

            /// Remap variable groups, dropping members that did not survive.
            void
            remap_variable_metadata() {
                if (!s.variable_metadata)
                    return;
                auto old = std::move(s.variable_metadata);
                std::unique_ptr<ModelDetail::VariableMetadataStore> metadata =
                    std::make_unique<ModelDetail::VariableMetadataStore>();
                for (auto& group : old->groups) {
                    ModelDetail::VariableGroupRecord mapped{std::move(group.name), group.type, {}, group.readable};
                    mapped.variables.reserve(group.variables.size());
                    auto append = [&](std::uint32_t variable) {
                        if (variable != absent)
                            mapped.variables.push_back(variable);
                    };
                    for (std::uint32_t variable : group.variables)
                        append(mapping.lowered(group.type, variable));
                    metadata->groups.push_back(std::move(mapped));
                }
                s.variable_metadata = std::move(metadata);
            }

            /// Without a preserved map, drop the trailing removed integers and
            /// Booleans from the handle map.
            void
            compact_handle_map() {
                const std::size_t int_count = mapping.counts[int_family];
                const std::size_t bool_count = mapping.counts[bool_family];
                std::size_t mapped_int_count = int_count;
                while (mapped_int_count && mapping.indexes[mapped_int_count - 1] == absent)
                    --mapped_int_count;
                std::size_t mapped_bool_count = bool_count;
                while (mapped_bool_count && mapping.indexes[int_count + mapped_bool_count - 1] == absent)
                    --mapped_bool_count;
                if (preserve_map || (mapped_int_count == int_count && mapped_bool_count == bool_count))
                    return;
                ModelDetail::Pool<std::uint32_t> compact;
                const std::size_t suffix_first = int_count + bool_count;
                compact.reserve(mapped_int_count + mapped_bool_count + mapping.indexes.size() - suffix_first);
                compact.append(mapping.indexes.begin(), mapping.indexes.begin() + mapped_int_count);
                compact.append(mapping.indexes.begin() + int_count,
                               mapping.indexes.begin() + int_count + mapped_bool_count);
                compact.append(mapping.indexes.begin() + suffix_first, mapping.indexes.end());
                mapping.indexes.swap(compact);
                mapping.counts[int_family] = static_cast<std::uint32_t>(mapped_int_count);
                mapping.counts[bool_family] = static_cast<std::uint32_t>(mapped_bool_count);
            }

            /// Report the lowered variable and operation counts.
            void
            record_lowered_counts() {
                report.lowered_int_vars = static_cast<std::uint32_t>(s.int_domains.size());
                report.lowered_bool_vars = static_cast<std::uint32_t>(s.bool_domains.size());
                report.lowered_operations = static_cast<std::uint32_t>(s.operations.size());
            }

        private:
            /// The store being rebuilt; its pools are the target of every copy.
            Store& s;
            /// Source-to-target indexes, family after family.
            HandleMap::LocalMap& mapping;
            ModelCompileReport& report;
            const bool cse, normalization, preserve_map;
            SourcePools source;
            /// Owns the CSE table and the branch repeat filters.
            Region region;
            CseTable table;
            /// The key of retained operation stored_key_operation, if any.
            ModelDetail::KeyWords stored_key;
            std::uint32_t stored_key_operation = absent;
            /// Source tuple spans, as first tuple and count, of copied tables.
            ModelDetail::SequenceSet<std::uint32_t> table_payload_spans;
            /// Target offset of the copy of each of table_payload_spans, or
            /// absent once the only table copied with it is dropped.
            Pool<std::uint32_t> table_payload_targets;
            /// Target index of each copied multidimensional packing record.
            Pool<std::uint32_t> packing_producers;
            RepeatFilter int_branch_repeats, bool_branch_repeats;
#ifdef GECODE_HAS_FLOAT_VARS
            RepeatFilter float_branch_repeats;
#endif
#ifdef GECODE_HAS_SET_VARS
            RepeatFilter set_branch_repeats;
#endif
            /// Pass-visible flags of the source operation being copied.
            unsigned char source_flags = 0;

            /// Return the number of \a operations that CSE may match.
            static std::size_t
            keyed_operations(const ModelDetail::Pool<Operation>& operations) {
                std::size_t keyed = 0;
                for (const auto& operation : operations)
                    if (ModelDetail::keyed(operation.kind))
                        ++keyed;
                return keyed;
            }

            /// Return the target index of source variable \a i of the family
            /// at index \a family.
            template <std::size_t family>
            std::uint32_t
            map(std::uint32_t i) const {
                return mapped_variable<family>(mapping, i);
            }

            /// Remap the source operands of the copied record of \a copied.
            void
            remap(Operation copied) {
                ModelDetail::remap_operands(
                    s, copied, [this](std::uint32_t i) { return map<int_family>(i); },
                    [this](std::uint32_t i) { return map<bool_family>(i); },
                    [this](std::uint32_t i) { return map<set_family>(i); },
                    [this](std::uint32_t i) { return map<float_family>(i); });
            }

            /// Remap the copied record \a index of family \a kind; return \a index.
            std::uint32_t
            remap_record(OperationKind kind, std::size_t index) {
                const Operation copied{static_cast<std::uint32_t>(index), kind};
                remap(copied);
                return copied.index;
            }

            /// Append every source record of \a records with \a append. Staged
            /// runs point their operations of \a kind at the appended records.
            template <class Records, class Append>
            void
            rebuild_records(OperationKind kind, const Records& records, Append append) {
                if (preserve_map) {
                    for (auto& operation : s.operations)
                        if (operation.kind == kind)
                            operation.index = append(records[operation.index]);
                } else {
                    for (const auto& record : records)
                        (void)append(record);
                }
            }

            /// Append \a operation to the stream and return its position.
            std::uint32_t
            push_operation(Operation operation) {
                assert(s.operations.size() < std::numeric_limits<std::uint32_t>::max());
                s.operations.push_back(operation);
                return static_cast<std::uint32_t>(s.operations.size() - 1);
            }

            /// Append \a candidate unless CSE finds a retained operation with the
            /// same key; return whether it was appended.
            bool
            retain(Operation candidate) {
                if (preserve_map)
                    candidate.flags = source_flags;
                if (!cse || !ModelDetail::keyed(candidate.kind) ||
                    (candidate.kind == OperationKind::Packing && s.scheduling->packing.records[candidate.index].kind ==
                                                                     ModelDetail::PackingKind::Multidimensional)) {
                    (void)push_operation(candidate);
                    return true;
                }
                const std::size_t hash = ModelDetail::key_hash(s, candidate);
                const auto probe = table.find(hash, [&](std::uint32_t retained) {
                    const auto& operation = s.operations[retained];
                    if (operation.kind != candidate.kind)
                        return false;
                    // Retained records do not change, so a run of duplicates writes
                    // the key of their retained operation once.
                    if (retained != stored_key_operation) {
                        ModelDetail::write_key(s, operation, stored_key);
                        stored_key_operation = retained;
                    }
                    return ModelDetail::has_key(s, candidate, stored_key);
                });
                if (probe.outcome == CseTable::Outcome::Duplicate) {
                    ++report.common_operations;
                    return false;
                }
                const std::uint32_t retained = push_operation(candidate);
                if (probe.outcome == CseTable::Outcome::Empty)
                    table.insert(probe.slot, hash, retained);
                return true;
            }

            /// Copy source \a operation according to its family.
            void
            copy_operation(const Operation& operation) {
                using K = OperationKind;
                switch (operation.kind) {
                case K::CumulativeScheduling:
                    copy_cumulative(operation);
                    return;
                case K::UnaryScheduling:
                    copy_unary(operation);
                    return;
                case K::SpanScheduling:
                    copy_span(operation);
                    return;
                case K::Packing:
                    copy_packing(operation);
                    return;
                case K::PackingAssign:
                    copy_packing_assignment(operation);
                    return;
                case K::Order:
                    copy_order(operation);
                    return;
                case K::Linear:
                    copy_linear(operation);
                    return;
                case K::Reified:
                    copy_reified(operation);
                    return;
                case K::BoolLinear:
                    copy_bool_linear(operation);
                    return;
                case K::BoolRelation:
                    copy_flat(operation, ensure_module(s.core).bool_relations, source.core->bool_relations);
                    return;
                case K::BoolConnective:
                    copy_flat(operation, ensure_module(s.core).connectives, source.core->connectives);
                    return;
                case K::BoolAggregate:
                    copy_bool_aggregate(operation);
                    return;
                case K::RawBoolClause:
                    copy_raw_clause(operation);
                    return;
                case K::Clause:
                    copy_clause(operation);
                    return;
                case K::Bool2Int:
                case K::Channel:
                    copy_flat(operation, ensure_module(s.core).bool_ints, source.core->bool_ints);
                    return;
                case K::ArrayChannel:
                    copy_array_channel(operation);
                    return;
                case K::Distinct:
                    copy_distinct(operation);
                    return;
                case K::Element:
                    copy_element(operation, source.lookups->elements, &ModelDetail::LookupModule::elements);
                    return;
                case K::Element2D:
                    copy_element(operation, source.lookups->elements2d, &ModelDetail::LookupModule::elements2d);
                    return;
                case K::Table:
                    copy_table(operation);
                    return;
                case K::IntBranch:
                    copy_int_branch(operation);
                    return;
                case K::BoolBranch:
                    copy_bool_branch(operation);
                    return;
                case K::IntArithmetic:
                    copy_flat(operation, ensure_module(s.core).int_arithmetic, source.core->int_arithmetic);
                    return;
                case K::IntIte:
                    copy_flat(operation, ensure_module(s.core).ites, source.core->ites);
                    return;
                case K::IntFactor:
                    copy_int_factor(operation);
                    return;
                case K::Extrema:
                    copy_extrema(operation);
                    return;
                case K::Distance:
                    copy_distance(operation);
                    return;
                case K::IntGlobal:
                    copy_int_global(operation);
                    return;
                case K::CountGlobal:
                    copy_count_global(operation);
                    return;
                case K::Regular:
                case K::RegularNfa:
                case K::RawCostRegular:
                case K::CostRegular:
                case K::Extensional:
                    copy_automaton(operation);
                    return;
                case K::NetworkFlow:
                    copy_network_flow(operation);
                    return;
                case K::ArrayUpdate:
                    copy_array_update(operation);
                    return;
                case K::Symmetry:
                    copy_symmetry(operation);
                    return;
                case K::IntExpression:
                    copy_expression(operation, ensure_module(s.core).int_expressions, source.core->int_expressions);
                    return;
                case K::BoolExpression:
                    copy_expression(operation, ensure_module(s.core).bool_expressions, source.core->bool_expressions);
                    return;
#ifdef GECODE_HAS_FLOAT_VARS
                case K::FloatExpression:
                    copy_expression(operation, ensure_module(s.floats).expressions, source.floats->expressions);
                    return;
                case K::FloatRelation:
                    copy_flat(operation, s.floats->relations, source.floats->relations);
                    return;
                case K::FloatLinear:
                    copy_float_linear(operation);
                    return;
                case K::FloatArithmetic:
                    copy_flat(operation, s.floats->arithmetic, source.floats->arithmetic);
                    return;
                case K::FloatArray:
                    copy_float_array(operation);
                    return;
                case K::FloatOrder:
                    copy_float_order(operation);
                    return;
                case K::FloatPiecewise:
                    copy_float_piecewise(operation);
                    return;
                case K::FloatConditional:
                    copy_float_conditional(operation);
                    return;
                case K::FloatNeural:
                    copy_float_neural(operation);
                    return;
                case K::FloatChannel:
                    copy_flat(operation, s.floats->int_float_channels, source.floats->int_float_channels);
                    return;
                case K::FloatBranch:
                    copy_float_branch(operation);
                    return;
#endif
#ifdef GECODE_HAS_SET_VARS
                case K::SetExpression:
                    copy_expression(operation, ensure_module(s.sets).expressions, source.sets->expressions);
                    return;
                case K::Set:
                    copy_set(operation);
                    return;
                case K::SetArray:
                    copy_set_array(operation);
                    return;
                case K::SetChannel:
                    copy_set_channel(operation);
                    return;
                case K::SetGlobal:
                    copy_set_global(operation);
                    return;
                case K::SetBranch:
                    copy_set_branch(operation);
                    return;
#endif
                case K::CustomPropagator:
                case K::CustomBrancher:
                case K::BranchObject:
                case K::Trace:
                case K::OpenIntList:
                    // These records stay in place; copy_operations has cleared CSE.
                    (void)retain(operation);
                    return;
                case K::Reachability:
                case K::Tree:
                case K::WeightedTree:
                case K::Path:
                case K::Steiner:
                    // Graph records keep their source index until
                    // rebuild_graph_records. Like the opaque automaton records of an
                    // ordinary run, CSE matches nothing across these verbatim copies.
                    table.clear();
                    (void)retain(operation);
                    return;
                case K::End:
                    break;
                }
                GECODE_NEVER;
            }

            void
            copy_cumulative(const Operation& operation) {
                const auto& from = *source.scheduling;
                const auto& old = from.cumulative_records[operation.index];
                auto& target = ensure_module(s.scheduling);
                auto record = old;
                record.variable_first = append_span(target.cumulative_variables, from.cumulative_variables,
                                                    old.variable_first, cumulative_variable_width(old));
                record.value_first = append_span(target.cumulative_values, from.cumulative_values, old.value_first,
                                                 cumulative_value_width(old));
                record.presence_first = static_cast<std::uint32_t>(target.presences.size());
                if (ModelDetail::has_task_presences(old.kind))
                    append_span(target.presences, from.presences, old.presence_first, old.count);
                const Operation copied{static_cast<std::uint32_t>(target.cumulative_records.size()), operation.kind};
                target.cumulative_records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.cumulative_records.pop_back();
                    target.cumulative_variables.resize(record.variable_first);
                    target.cumulative_values.resize(record.value_first);
                    target.presences.resize(record.presence_first);
                }
            }

            void
            copy_unary(const Operation& operation) {
                const auto& from = *source.scheduling;
                const auto& old = from.unary_records[operation.index];
                auto& target = ensure_module(s.scheduling);
                auto record = old;
                record.first = append_span(target.starts, from.starts, old.first, old.count);
                append_span(target.durations, from.durations, old.first, old.count);
                record.presence_first = static_cast<std::uint32_t>(target.presences.size());
                if (old.optional)
                    append_span(target.presences, from.presences, old.presence_first, old.count);
                const Operation copied{static_cast<std::uint32_t>(target.unary_records.size()), operation.kind};
                target.unary_records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.unary_records.pop_back();
                    target.starts.resize(record.first);
                    target.durations.resize(record.first);
                    target.presences.resize(record.presence_first);
                }
            }

            void
            copy_span(const Operation& operation) {
                const auto& from = *source.scheduling;
                auto& target = ensure_module(s.scheduling);
                auto record = from.span_records[operation.index];
                const std::size_t tasks = static_cast<std::size_t>(record.count) + 1U;
                record.variable_first =
                    append_span(target.span_variables, from.span_variables, record.variable_first, 2U * tasks);
                record.presence_first =
                    append_span(target.span_presences, from.span_presences, record.presence_first, tasks);
                const Operation copied{static_cast<std::uint32_t>(target.span_records.size()), operation.kind};
                target.span_records.push_back(record);
                remap(copied);
                (void)retain(copied);
            }

            void
            copy_packing(const Operation& operation) {
                const auto& from = source.scheduling->packing;
                const auto& old = from.records[operation.index];
                auto& target = ensure_module(s.scheduling).packing;
                auto record = old;
                record.variable_first =
                    append_span(target.variables, from.variables, old.variable_first, packing_variable_width(old));
                record.value_first = append_span(target.values, from.values, old.value_first, packing_value_width(old));
                record.presence_first =
                    append_span(target.presences, from.presences, old.presence_first, packing_presence_width(old));
                const Operation copied{static_cast<std::uint32_t>(target.records.size()), operation.kind};
                target.records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.records.pop_back();
                    target.variables.resize(record.variable_first);
                    target.values.resize(record.value_first);
                    target.presences.resize(record.presence_first);
                } else if (old.kind == ModelDetail::PackingKind::Multidimensional) {
                    packing_producers[operation.index] = copied.index;
                }
            }

            void
            copy_packing_assignment(const Operation& operation) {
                auto record = source.scheduling->packing.assignments[operation.index];
                record.producer = packing_producers[record.producer];
                if (record.producer == absent)
                    throw ModelInvalidState("Model::compile: missing packing producer");
                const auto index = static_cast<std::uint32_t>(s.scheduling->packing.assignments.size());
                s.scheduling->packing.assignments.push_back(record);
                (void)retain({index, operation.kind});
            }

            void
            copy_order(const Operation& operation) {
                const auto& from = source.globals->orders;
                auto& target = ensure_module(s.globals).orders;
                const auto& old = from.records[operation.index];
                auto record = old;
                const auto& values = record.kind == ModelDetail::OrderKind::Integer   ? from.integers
                                     : record.kind == ModelDetail::OrderKind::Boolean ? from.booleans
                                                                                      : from.sets;
                auto& pool = record.kind == ModelDetail::OrderKind::Integer   ? target.integers
                             : record.kind == ModelDetail::OrderKind::Boolean ? target.booleans
                                                                              : target.sets;
                record.first = append_span(pool, values, old.first, old.count);
                record.second_first = append_span(pool, values, old.second_first, old.second_count);
                record.third_first = append_span(pool, values, old.third_first, old.third_count);
                record.presence_first =
                    append_span(target.presences, from.presences, old.presence_first, old.presence_count);
                const Operation copied{static_cast<std::uint32_t>(target.records.size()), operation.kind};
                target.records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.records.pop_back();
                    pool.resize(record.first);
                    target.presences.resize(record.presence_first);
                }
            }

            /// Whether the copied \a count source \a terms from \a first are
            /// merged: always under normalization, and in a staged run with
            /// aliases for rows that were canonical, since aliasing can break
            /// their order.
            template <class Term>
            bool
            merges_terms(const ModelDetail::Pool<Term>& terms, std::size_t first, std::size_t count) const {
                if (normalization)
                    return true;
                if (!preserve_map || !report.aliases)
                    return false;
                for (std::size_t i = first; i < first + count; ++i)
                    if (terms[i].coefficient == 0 || (i > first && terms[i - 1].variable >= terms[i].variable))
                        return false;
                return true;
            }

            /// Copy \a operation, whose record in \a from has no payload, into \a to.
            template <class Record>
            void
            copy_flat(const Operation& operation, ModelDetail::Pool<Record>& to,
                      const ModelDetail::Pool<Record>& from) {
                const Operation copied{append_record(to, from[operation.index]), operation.kind};
                remap(copied);
                if (!retain(copied))
                    to.pop_back();
            }

            void
            copy_linear(const Operation& operation) {
                const auto& r = source.linears[operation.index];
                const std::uint32_t first = append_span(s.linear_terms, source.linear_terms, r.first, r.count);
                const Operation copied{static_cast<std::uint32_t>(s.linears.size()), operation.kind};
                s.linears.push_back({first, r.count, r.relation, r.ipl, r.right});
                remap(copied);
                if (merges_terms(source.linear_terms, r.first, r.count))
                    s.linears.back().count = merge_terms(s.linear_terms, first);
                if (!retain(copied)) {
                    s.linears.pop_back();
                    s.linear_terms.resize(first);
                }
            }

            void
            copy_reified(const Operation& operation) {
                const auto& old = source.core->reifications[operation.index];
                const auto& r = source.linears[old.linear];
                ModelDetail::CoreModule& core = ensure_module(s.core);
                const std::uint32_t first = append_span(s.linear_terms, source.linear_terms, r.first, r.count);
                const std::uint32_t linear = static_cast<std::uint32_t>(s.linears.size());
                s.linears.push_back({first, r.count, r.relation, r.ipl, r.right});
                const Operation copied{static_cast<std::uint32_t>(core.reifications.size()), operation.kind};
                core.reifications.push_back({linear, old.control, old.mode, old.literal, {0, 0, 0, 0, 0, 0}});
                remap(copied);
                if (merges_terms(source.linear_terms, r.first, r.count))
                    s.linears[linear].count = merge_terms(s.linear_terms, first);
                if (!retain(copied)) {
                    core.reifications.pop_back();
                    s.linears.pop_back();
                    s.linear_terms.resize(first);
                }
            }

            void
            copy_bool_linear(const Operation& operation) {
                const auto& from = *source.core;
                const auto& old = from.bool_linears[operation.index];
                auto& target = ensure_module(s.core);
                auto record = old;
                record.first = append_span(target.bool_linear_terms, from.bool_linear_terms, old.first, old.count);
                const Operation copied{static_cast<std::uint32_t>(target.bool_linears.size()), operation.kind};
                target.bool_linears.push_back(record);
                remap(copied);
                if (merges_terms(from.bool_linear_terms, old.first, old.count))
                    target.bool_linears.back().count = merge_terms(target.bool_linear_terms, record.first);
                if (!retain(copied)) {
                    target.bool_linears.pop_back();
                    target.bool_linear_terms.resize(record.first);
                }
            }

            void
            copy_bool_aggregate(const Operation& operation) {
                auto record = source.core->aggregates[operation.index];
                auto& core = ensure_module(s.core);
                auto& variables = core.bool_arrays;
                record.first = append_span(variables, source.core->bool_arrays, record.first, record.count);
                const Operation copied{static_cast<std::uint32_t>(core.aggregates.size()), operation.kind};
                core.aggregates.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    core.aggregates.pop_back();
                    variables.resize(record.first);
                }
            }

            void
            copy_raw_clause(const Operation& operation) {
                auto& core = ensure_module(s.core);
                auto record = source.core->raw_clauses[operation.index];
                record.first = append_span(core.clause_terms, source.core->clause_terms, record.first,
                                           static_cast<std::size_t>(record.positive_count) + record.negative_count);
                const Operation copied{static_cast<std::uint32_t>(core.raw_clauses.size()), operation.kind};
                core.raw_clauses.push_back(record);
                remap(copied);
                (void)retain(copied);
            }

            void
            copy_clause(const Operation& operation) {
                const auto& r = source.clauses[operation.index];
                const std::uint32_t positive =
                    append_span(s.bool_variables, source.bool_variables, r.positive_first, r.positive_count);
                const std::uint32_t negative =
                    append_span(s.bool_variables, source.bool_variables, r.negative_first, r.negative_count);
                const Operation copied{static_cast<std::uint32_t>(s.clauses.size()), operation.kind};
                s.clauses.push_back({positive, negative, r.positive_count, r.negative_count, r.operation, r.value,
                                     r.ipl, r.opcode, r.control});
                remap(copied);
                if (!retain(copied)) {
                    s.clauses.pop_back();
                    s.bool_variables.resize(positive);
                }
            }

            void
            copy_array_channel(const Operation& operation) {
                const auto& from = *source.core;
                const auto& old = from.array_channels[operation.index];
                auto& target = ensure_module(s.core);
                auto record = old;
                const bool boolean = old.opcode == ModelDetail::ArrayChannelOpcode::Boolean;
                if (boolean) {
                    record.first = append_span(target.bool_arrays, from.bool_arrays, old.first, old.count);
                } else {
                    record.first = append_span(target.int_arrays, from.int_arrays, old.first, old.count);
                    record.second = append_span(target.int_arrays, from.int_arrays, old.second, old.count);
                }
                const Operation copied{static_cast<std::uint32_t>(target.array_channels.size()), operation.kind};
                target.array_channels.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.array_channels.pop_back();
                    if (boolean)
                        target.bool_arrays.resize(record.first);
                    else
                        target.int_arrays.resize(record.first);
                }
            }

            void
            copy_distinct(const Operation& operation) {
                const auto& r = source.distincts[operation.index];
                const std::uint32_t first = append_span(s.distinct_terms, source.distinct_terms, r.first, r.count);
                const Operation copied{static_cast<std::uint32_t>(s.distincts.size()), operation.kind};
                s.distincts.push_back({first, r.count, r.ipl, 0});
                remap(copied);
                if (!retain(copied)) {
                    s.distincts.pop_back();
                    s.distinct_terms.resize(first);
                }
            }

            /// Copy element \a operation from \a sources into the target records
            /// that \a records selects.
            template <class Record>
            void
            copy_element(const Operation& operation, const ModelDetail::Pool<Record>& sources,
                         ModelDetail::Pool<Record> ModelDetail::LookupModule::* records) {
                const auto& from = *source.lookups;
                const auto& old = sources[operation.index];
                auto& target = ensure_module(s.lookups);
                auto& copies = target.*records;
                const bool constant = old.payload_kind == ModelElementPayloadKind::ConstantInt ||
                                      old.payload_kind == ModelElementPayloadKind::ConstantBool;
                const std::size_t first = constant ? target.element_constants.size() : target.variables.size();
                auto record = old;
                record.payload_first =
                    constant ? append_span(target.element_constants, from.element_constants, old.payload_first,
                                           old.payload_count)
                             : append_span(target.variables, from.variables, old.payload_first, old.payload_count);
                const Operation copied{static_cast<std::uint32_t>(copies.size()), operation.kind};
                copies.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    copies.pop_back();
                    if (constant)
                        target.element_constants.resize(first);
                    else
                        target.variables.resize(first);
                }
            }

            /// Copy table \a operation; records that share a source tuple span
            /// share its copy.
            void
            copy_table(const Operation& operation) {
                const auto& from = *source.lookups;
                const auto& old = from.tables[operation.index];
                auto& target = ensure_module(s.lookups);
                const std::size_t tuples_end = target.tuples.size();
                const auto [span, new_span] = table_payload_spans.insert({old.tuple_first, old.tuple_count});
                if (new_span)
                    table_payload_targets.push_back(absent);
                const bool new_payload = table_payload_targets[span] == absent;
                if (new_payload) {
                    table_payload_targets[span] =
                        append_span(target.tuples, from.tuples, old.tuple_first, old.tuple_count);
                }
                const std::uint32_t tuple_first = table_payload_targets[span];
                auto record = old;
                record.variable_first =
                    append_span(target.variables, from.variables, old.variable_first, old.variable_count);
                record.presence_first = static_cast<std::uint32_t>(target.table_presences.size());
                if (old.flags & 1U)
                    append_span(target.table_presences, from.table_presences, old.presence_first, old.variable_count);
                record.tuple_first = tuple_first;
                const Operation copied{static_cast<std::uint32_t>(target.tables.size()), operation.kind};
                target.tables.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.tables.pop_back();
                    target.variables.resize(record.variable_first);
                    target.table_presences.resize(record.presence_first);
                    if (new_payload) {
                        table_payload_targets[span] = absent;
                        target.tuples.resize(tuples_end);
                    }
                }
            }

            void
            copy_int_branch(const Operation& operation) {
                const auto& r = source.int_branches[operation.index];
                auto record = r;
                record.first = append_span(s.int_branch_variables, source.int_branch_variables, r.first, r.count);
                const Operation copied{static_cast<std::uint32_t>(s.int_branches.size()), operation.kind};
                s.int_branches.push_back(record);
                remap(copied);
                // Functions and symmetries see the variables at their posted positions.
                if (!ModelDetail::keeps_branch_variables<IntVar>(s, operation.index))
                    s.int_branches.back().count = int_branch_repeats.keep_first(s.int_branch_variables, record.first);
                (void)retain(copied);
            }

            void
            copy_bool_branch(const Operation& operation) {
                const auto& r = source.bool_branches[operation.index];
                auto record = r;
                record.first = append_span(s.bool_branch_variables, source.bool_branch_variables, r.first, r.count);
                const Operation copied{static_cast<std::uint32_t>(s.bool_branches.size()), operation.kind};
                s.bool_branches.push_back(record);
                remap(copied);
                // Functions and symmetries see the variables at their posted positions.
                if (!ModelDetail::keeps_branch_variables<BoolVar>(s, operation.index))
                    s.bool_branches.back().count =
                        bool_branch_repeats.keep_first(s.bool_branch_variables, record.first);
                (void)retain(copied);
            }

            void
            copy_int_factor(const Operation& operation) {
                const auto& from = *source.core;
                const auto& old = from.int_factors[operation.index];
                auto& target = ensure_module(s.core);
                auto record = old;
                record.first =
                    append_span(target.int_factor_variables, from.int_factor_variables, old.first, old.count);
                const Operation copied{append_record(target.int_factors, record), operation.kind};
                remap(copied);
                if (!retain(copied)) {
                    target.int_factors.pop_back();
                    target.int_factor_variables.resize(record.first);
                }
            }

            void
            copy_extrema(const Operation& operation) {
                const auto& from = source.globals->extrema;
                const auto& old = from.records[operation.index];
                auto& target = ensure_module(s.globals).extrema;
                auto record = old;
                record.first = append_span(target.variables, from.variables, old.first, old.count);
                // Presences parallel the variables, as zeros when not optional.
                if (old.flags & 1U)
                    append_span(target.presences, from.presences, old.first, old.count);
                else
                    target.presences.resize(target.presences.size() + old.count, 0U);
                const Operation copied{static_cast<std::uint32_t>(target.records.size()), operation.kind};
                target.records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.records.pop_back();
                    target.variables.resize(record.first);
                    target.presences.resize(record.first);
                }
            }

            void
            copy_distance(const Operation& operation) {
                using ModelDetail::DistanceFlag::requirements;
                const auto& from = source.globals->distances;
                const auto& old = from.records[operation.index];
                auto& target = ensure_module(s.globals).distances;
                const bool minimum = old.opcode == ModelDistanceOpcode::MinimumDistance;
                const bool has_requirements = (old.flags & requirements) != 0;
                const std::size_t entries = has_requirements ? static_cast<std::size_t>(old.count) * old.count : 0;
                auto record = old;
                record.first = append_span(target.variables, from.variables, old.first, old.count);
                if (has_requirements)
                    record.requirement_first =
                        append_span(target.requirements, from.requirements, old.requirement_first, entries);
                if (minimum) {
                    record.metric = static_cast<std::uint32_t>(target.metrics.size());
                    target.metrics.push_back(from.metrics[old.metric]);
                }
                const Operation copied{append_record(target.records, record), operation.kind};
                remap(copied);
                if (!retain(copied)) {
                    target.records.pop_back();
                    target.variables.resize(record.first);
                    if (has_requirements)
                        target.requirements.resize(record.requirement_first);
                    if (minimum)
                        target.metrics.pop_back();
                }
            }

            void
            copy_int_global(const Operation& operation) {
                using Kind = ModelDetail::IntGlobalKind;
                const auto& from = source.globals->int_globals;
                const auto& old = from.records[operation.index];
                auto& target = ensure_module(s.globals).int_globals;
                const bool payload = old.kind == Kind::DistinctExcept || old.kind == Kind::SequenceInt ||
                                     old.kind == Kind::SequenceBool || old.kind == Kind::Precede ||
                                     old.kind == Kind::PrecedeOptional || old.kind == Kind::SeqPrecedeChain ||
                                     old.kind == Kind::Circuit || old.kind == Kind::Subcircuit ||
                                     old.kind == Kind::CircuitCost || old.kind == Kind::CircuitCostArray ||
                                     ModelDetail::is_path(old.kind);
                // Presence spans start at result-1 when result is nonzero.
                const bool presence_span = (old.kind == Kind::PrecedeOptional || old.kind == Kind::SequenceInt ||
                                            old.kind == Kind::Circuit || old.kind == Kind::Subcircuit) &&
                                           old.result;
                auto record = old;
                const std::uint32_t presence_first = static_cast<std::uint32_t>(target.presences.size());
                record.variable_first = append_span(target.variables, from.variables, old.variable_first,
                                                    ModelDetail::int_global_variable_count(old));
                if (payload)
                    record.auxiliary_first =
                        append_span(target.exceptions, from.exceptions, old.auxiliary_first, old.auxiliary_count);
                else
                    record.auxiliary_first = presence_first;
                if (old.kind == Kind::DistinctOptional)
                    append_span(target.presences, from.presences, old.auxiliary_first, old.auxiliary_count);
                if (presence_span) {
                    append_span(target.presences, from.presences, old.result - 1, old.variable_count);
                    record.result = presence_first + 1;
                }
                const Operation copied{static_cast<std::uint32_t>(target.records.size()), operation.kind};
                target.records.push_back(record);
                remap(copied);
                (void)retain(copied);
            }

            void
            copy_count_global(const Operation& operation) {
                const auto& from = source.globals->count_globals;
                const auto& old = from.records[operation.index];
                auto& target = ensure_module(s.globals).count_globals;
                auto record = old;
                record.variable_first =
                    append_span(target.variables, from.variables, old.variable_first, old.variable_count);
                record.presence_first = static_cast<std::uint32_t>(target.presences.size());
                if (old.flags & 32U)
                    append_span(target.presences, from.presences, old.presence_first, old.variable_count);
                switch (old.kind) {
                case ModelDetail::CountGlobalKind::Gcc:
                    record.auxiliary_first =
                        append_span(target.auxiliaries, from.auxiliaries, old.auxiliary_first, old.auxiliary_count);
                    record.result = append_span(target.values, from.values, old.result, old.auxiliary_count);
                    break;
                case ModelDetail::CountGlobalKind::Among:
                case ModelDetail::CountGlobalKind::CountMatches:
                    record.auxiliary_first =
                        append_span(target.values, from.values, old.auxiliary_first, old.auxiliary_count);
                    break;
                case ModelDetail::CountGlobalKind::GccBounds:
                    record.auxiliary_first =
                        append_span(target.values, from.values, old.auxiliary_first, old.auxiliary_count);
                    record.value = append_span(target.bounds, from.bounds, old.value,
                                               2 * static_cast<std::size_t>(old.auxiliary_count));
                    break;
                case ModelDetail::CountGlobalKind::GccSets:
                    record.auxiliary_first =
                        append_span(target.sets, from.sets, old.auxiliary_first, old.auxiliary_count);
                    record.value = append_span(target.values, from.values, old.value, old.auxiliary_count);
                    break;
                case ModelDetail::CountGlobalKind::Count:
                    // Every payload field is an operand or a constant.
                    break;
                }
                const Operation copied{static_cast<std::uint32_t>(target.records.size()), operation.kind};
                target.records.push_back(record);
                remap(copied);
                (void)retain(copied);
            }

            /// Copy automaton \a operation. Ordinary runs keep automaton records
            /// at their source index and remap them in remap_verbatim_records.
            void
            copy_automaton(const Operation& operation) {
                if (!preserve_map) {
                    table.clear();
                    (void)retain(operation);
                    return;
                }
                const auto& from = *source.automata;
                if (!s.automata)
                    s.automata = std::make_shared<ModelDetail::AutomatonStore>();
                auto& target = *s.automata;
                std::uint32_t index = 0;
                if (operation.kind == OperationKind::Extensional) {
                    auto record = from.records[operation.index];
                    record.variable_first =
                        append_span(target.variables, from.variables, record.variable_first, record.variable_count);
                    record.transition_first = append_span(target.transitions, from.transitions, record.transition_first,
                                                          record.transition_count);
                    index = static_cast<std::uint32_t>(target.records.size());
                    target.records.push_back(record);
                } else if (operation.kind == OperationKind::Regular || operation.kind == OperationKind::RegularNfa) {
                    auto record = from.regular_records[operation.index];
                    record.variable_first =
                        append_span(target.variables, from.variables, record.variable_first, record.variable_count);
                    record.transition_first = append_span(target.regular_transitions, from.regular_transitions,
                                                          record.transition_first, record.transition_count);
                    record.final_first =
                        append_span(target.regular_finals, from.regular_finals, record.final_first, record.final_count);
                    index = static_cast<std::uint32_t>(target.regular_records.size());
                    target.regular_records.push_back(record);
                } else {
                    auto record = from.cost_regular_records[operation.index];
                    const auto count = static_cast<std::uint32_t>(record.states) * record.symbols;
                    record.variable_first = append_span(target.variables, from.variables, record.variable_first,
                                                        static_cast<std::size_t>(record.variable_count) + 1U);
                    record.transition_first = append_span(target.regular_transitions, from.regular_transitions,
                                                          record.transition_first, count);
                    record.cost_first = append_span(target.regular_costs, from.regular_costs, record.cost_first, count);
                    record.final_first =
                        append_span(target.regular_finals, from.regular_finals, record.final_first, record.final_count);
                    index = static_cast<std::uint32_t>(target.cost_regular_records.size());
                    target.cost_regular_records.push_back(record);
                }
                const Operation copied{index, operation.kind};
                remap(copied);
                (void)retain(copied);
            }

            /// Copy network-flow \a operation. Ordinary runs keep flow records at
            /// their source index and remap them in remap_verbatim_records.
            void
            copy_network_flow(const Operation& operation) {
                if (!preserve_map) {
                    (void)retain(operation);
                    return;
                }
                const auto& from = source.graphs->flows;
                auto& target = ensure_module(s.graphs).flows;
                auto record = from.records[operation.index];
                const auto arc_first = record.arc_first;
                const auto weight_first = record.weight_first;
                record.arc_first = append_span(target.variables, from.variables, arc_first, record.arc_count);
                append_span(target.from, from.from, arc_first, record.arc_count);
                append_span(target.to, from.to, arc_first, record.arc_count);
                record.balance_first =
                    append_span(target.balances, from.balances, record.balance_first, record.balance_count);
                record.weight_first = static_cast<std::uint32_t>(target.weights.size());
                if (record.flags & 1U)
                    append_span(target.weights, from.weights, weight_first, record.arc_count);
                const Operation copied{static_cast<std::uint32_t>(target.records.size()), operation.kind};
                target.records.push_back(record);
                remap(copied);
                (void)retain(copied);
            }

            void
            copy_array_update(const Operation& operation) {
                const auto& from = source.globals->array_updates;
                auto& target = ensure_module(s.globals).array_updates;
                auto record = from.records[operation.index];
                record.variable_first =
                    append_span(target.variables, from.variables, record.variable_first,
                                2U * (static_cast<std::size_t>(record.input_count) + record.update_count));
                const Operation copied{static_cast<std::uint32_t>(target.records.size()), operation.kind};
                target.records.push_back(record);
                remap(copied);
                (void)retain(copied);
            }

            void
            copy_symmetry(const Operation& operation) {
                const auto& from = source.globals->symmetries;
                auto& target = ensure_module(s.globals).symmetries;
                auto record = from.records[operation.index];
                const auto permutation_first = record.permutation_first;
                record.variable_first =
                    append_span(target.variables, from.variables, record.variable_first, record.variable_count);
                record.permutation_first = static_cast<std::uint32_t>(target.permutations.size());
                if (!record.square)
                    append_span(target.permutations, from.permutations, permutation_first,
                                static_cast<std::size_t>(record.rows) * record.width);
                const Operation copied{static_cast<std::uint32_t>(target.records.size()), operation.kind};
                target.records.push_back(record);
                remap(copied);
                (void)retain(copied);
            }

            /// Copy expression \a operation of \a from into \a to; its operands
            /// were rewritten by rewrite_expression_handles.
            template <class Record>
            void
            copy_expression(const Operation& operation, ModelDetail::Pool<Record>& to,
                            const ModelDetail::Pool<Record>& from) {
                const auto index = static_cast<std::uint32_t>(to.size());
                to.push_back(from[operation.index]);
                (void)retain({index, operation.kind});
            }

#ifdef GECODE_HAS_FLOAT_VARS

            void
            copy_float_linear(const Operation& operation) {
                const auto& from = *source.floats;
                const auto& old = from.linears[operation.index];
                auto& target = *s.floats;
                auto record = old;
                record.first = append_span(target.terms, from.terms, old.first, old.count);
                const Operation copied{static_cast<std::uint32_t>(target.linears.size()), operation.kind};
                target.linears.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.linears.pop_back();
                    target.terms.resize(record.first);
                }
            }

            void
            copy_float_array(const Operation& operation) {
                const auto& from = *source.floats;
                const auto& old = from.arrays[operation.index];
                auto& target = *s.floats;
                auto record = old;
                const auto variables = target.array_variables.size();
                const auto constants = target.array_constants.size();
                const auto presences = target.array_presences.size();
                record.first = ModelDetail::has_constants(old.opcode)
                                   ? append_span(target.array_constants, from.array_constants, old.first, old.count)
                                   : append_span(target.array_variables, from.array_variables, old.first, old.count);
                record.presence_first = static_cast<std::uint32_t>(presences);
                if (ModelDetail::has_presences(old.opcode))
                    append_span(target.array_presences, from.array_presences, old.presence_first, old.count);
                const Operation copied{static_cast<std::uint32_t>(target.arrays.size()), operation.kind};
                target.arrays.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.arrays.pop_back();
                    target.array_variables.resize(variables);
                    target.array_constants.resize(constants);
                    target.array_presences.resize(presences);
                }
            }

            void
            copy_float_order(const Operation& operation) {
                using ModelDetail::FloatOrderOpcode;
                const auto& from = *source.floats;
                const auto& old = from.orders[operation.index];
                auto& target = *s.floats;
                auto record = old;
                const auto variables = target.array_variables.size();
                const auto integers = target.array_integers.size();
                const auto presences = target.array_presences.size();
                record.first = append_span(target.array_variables, from.array_variables, old.first, old.count);
                switch (old.opcode) {
                case FloatOrderOpcode::LexLess:
                case FloatOrderOpcode::LexLessEqual:
                case FloatOrderOpcode::Sort:
                    record.second_first =
                        append_span(target.array_variables, from.array_variables, old.second_first, old.second_count);
                    break;
                case FloatOrderOpcode::ArgSort:
                    record.second_first =
                        append_span(target.array_integers, from.array_integers, old.second_first, old.second_count);
                    break;
                default:
                    break;
                }
                record.presence_first = static_cast<std::uint32_t>(presences);
                if (old.optional)
                    append_span(target.array_presences, from.array_presences, old.presence_first, old.count);
                const Operation copied{static_cast<std::uint32_t>(target.orders.size()), operation.kind};
                target.orders.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.orders.pop_back();
                    target.array_variables.resize(variables);
                    target.array_integers.resize(integers);
                    target.array_presences.resize(presences);
                }
            }

            void
            copy_float_piecewise(const Operation& operation) {
                const auto& from = *source.floats;
                auto& target = *s.floats;
                auto record = from.piecewise_records[operation.index];
                const auto values = target.piecewise_values.size();
                const auto width = record.kind == ModelDetail::FloatPiecewiseKind::Continuous ? 2U : 4U;
                record.first =
                    append_span(target.piecewise_values, from.piecewise_values, record.first, width * record.count);
                const Operation copied{static_cast<std::uint32_t>(target.piecewise_records.size()), operation.kind};
                target.piecewise_records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.piecewise_records.pop_back();
                    target.piecewise_values.resize(values);
                }
            }

            void
            copy_float_conditional(const Operation& operation) {
                using ModelDetail::FloatConditionalKind;
                const auto& from = *source.floats;
                auto& target = *s.floats;
                const auto& old = from.conditional_records[operation.index];
                auto record = old;
                const auto controls = target.conditional_controls.size();
                const auto literals = target.conditional_literals.size();
                const auto branches = target.conditional_branches.size();
                const auto presences = target.conditional_presences.size();
                const bool literal =
                    old.kind == FloatConditionalKind::Literal || old.kind == FloatConditionalKind::OptionalLiteral;
                record.control_first =
                    append_span(target.conditional_controls, from.conditional_controls, old.control_first, old.count);
                record.branch_first = literal ? append_span(target.conditional_literals, from.conditional_literals,
                                                            old.branch_first, old.count)
                                              : append_span(target.conditional_branches, from.conditional_branches,
                                                            old.branch_first, old.count);
                record.presence_first = static_cast<std::uint32_t>(presences);
                if (old.kind == FloatConditionalKind::OptionalVariable ||
                    old.kind == FloatConditionalKind::OptionalLiteral)
                    append_span(target.conditional_presences, from.conditional_presences, old.presence_first,
                                old.count);
                const Operation copied{static_cast<std::uint32_t>(target.conditional_records.size()), operation.kind};
                target.conditional_records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.conditional_records.pop_back();
                    target.conditional_controls.resize(controls);
                    target.conditional_literals.resize(literals);
                    target.conditional_branches.resize(branches);
                    target.conditional_presences.resize(presences);
                }
            }

            void
            copy_float_neural(const Operation& operation) {
                const auto& from = *source.floats;
                auto& target = *s.floats;
                auto record = from.neural_records[operation.index];
                const auto neural_variables = target.neural_variables.size();
                const auto neural_values = target.neural_values.size();
                const auto neural_ids = target.neural_ids.size();
                const std::size_t variables = static_cast<std::size_t>(record.input_count) + record.output_count;
                record.variable_first =
                    append_span(target.neural_variables, from.neural_variables, record.variable_first, variables);
                record.value_first = append_span(target.neural_values, from.neural_values, record.value_first,
                                                 3U * static_cast<std::size_t>(record.node_count) + record.edge_count);
                record.id_first = append_span(target.neural_ids, from.neural_ids, record.id_first,
                                              variables + record.edge_count + record.node_count);
                const Operation copied{static_cast<std::uint32_t>(target.neural_records.size()), operation.kind};
                target.neural_records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.neural_records.pop_back();
                    target.neural_variables.resize(neural_variables);
                    target.neural_values.resize(neural_values);
                    target.neural_ids.resize(neural_ids);
                }
            }

            void
            copy_float_branch(const Operation& operation) {
                const auto& r = source.floats->branches[operation.index];
                auto record = r;
                record.first =
                    append_span(s.floats->branch_variables, source.floats->branch_variables, r.first, r.count);
                const Operation copied{static_cast<std::uint32_t>(s.floats->branches.size()), operation.kind};
                s.floats->branches.push_back(record);
                remap(copied);
                // Functions see the variables at their posted positions.
                const auto* functions = ModelDetail::branch_functions<FloatVar>(s, operation.index);
                if (!(functions && functions->positional()))
                    s.floats->branches.back().count =
                        float_branch_repeats.keep_first(s.floats->branch_variables, record.first);
                (void)retain(copied);
            }
#endif

#ifdef GECODE_HAS_SET_VARS
            void
            copy_set(const Operation& operation) {
                const auto& from = *source.sets;
                auto& target = *s.sets;
                auto record = from.records[operation.index];
                const auto values = target.values.size();
                const auto weights = target.weights.size();
                const auto bounds = target.bounds.size();
                if (record.opcode == ModelDetail::SetOpcode::Weights) {
                    const auto first = record.control;
                    record.control = append_span(target.values, from.values, first, record.auxiliary);
                    append_span(target.weights, from.weights, first, record.auxiliary);
                } else if (record.opcode == ModelDetail::SetOpcode::Domain) {
                    record.right = append_span(target.bounds, from.bounds, record.right,
                                               2 * static_cast<std::size_t>(record.auxiliary));
                }
                const Operation copied{static_cast<std::uint32_t>(target.records.size()), operation.kind};
                target.records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.records.pop_back();
                    target.values.resize(values);
                    target.weights.resize(weights);
                    target.bounds.resize(bounds);
                }
            }

            void
            copy_set_array(const Operation& operation) {
                const auto& from = *source.sets;
                auto& target = *s.sets;
                const auto records = target.array_records.size();
                const auto sets = target.array_sets.size();
                const auto presences = target.array_presences.size();
                const auto literals = target.array_literals.size();
                const auto bounds = target.array_bounds.size();
                const auto& old = from.array_records[operation.index];
                auto record = old;
                record.first = append_span(target.array_sets, from.array_sets, old.first, old.count);
                record.presence_first =
                    append_span(target.array_presences, from.array_presences, old.presence_first, old.presence_count);
                record.literal_first = static_cast<std::uint32_t>(literals);
                for (std::uint32_t i = 0; i < record.literal_count; i++) {
                    auto literal = from.array_literals[old.literal_first + i];
                    literal.first = append_span(target.array_bounds, from.array_bounds, literal.first,
                                                2 * static_cast<std::size_t>(literal.lub_ranges));
                    target.array_literals.push_back(literal);
                }
                if (record.kind == ModelDetail::SetArrayKind::SelectVar ||
                    record.kind == ModelDetail::SetArrayKind::SelectConst)
                    record.a = static_cast<int>(append_span(target.array_bounds, from.array_bounds,
                                                            static_cast<std::size_t>(old.a),
                                                            2 * static_cast<std::size_t>(old.b)));
                const Operation copied{static_cast<std::uint32_t>(records), operation.kind};
                target.array_records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.array_records.resize(records);
                    target.array_sets.resize(sets);
                    target.array_presences.resize(presences);
                    target.array_literals.resize(literals);
                    target.array_bounds.resize(bounds);
                }
            }

            void
            copy_set_channel(const Operation& operation) {
                const auto& from = *source.sets;
                auto& target = *s.sets;
                const auto& old = from.channel_records[operation.index];
                auto record = old;
                const auto ints = target.channel_ints.size();
                const auto bools = target.channel_bools.size();
                const auto sets = target.channel_sets.size();
                const auto records = target.channel_records.size();
                if (record.kind == ModelDetail::SetChannelKind::BoolSet)
                    record.first = append_span(target.channel_bools, from.channel_bools, old.first, old.first_count);
                else if (record.kind == ModelDetail::SetChannelKind::SetInverse)
                    record.first = append_span(target.channel_sets, from.channel_sets, old.first, old.first_count);
                else
                    record.first = append_span(target.channel_ints, from.channel_ints, old.first, old.first_count);
                record.second = append_span(target.channel_sets, from.channel_sets, old.second, old.second_count);
                const Operation copied{static_cast<std::uint32_t>(records), operation.kind};
                target.channel_records.push_back(record);
                remap(copied);
                if (!retain(copied)) {
                    target.channel_records.resize(records);
                    target.channel_ints.resize(ints);
                    target.channel_bools.resize(bools);
                    target.channel_sets.resize(sets);
                }
            }

            void
            copy_set_global(const Operation& operation) {
                const auto& from = source.sets->globals;
                auto& target = ensure_module(s.sets).globals;
                const auto& old = from.records[operation.index];
                auto record = old;
                record.set_first = append_span(target.sets, from.sets, old.set_first, old.set_count);
                record.int_first = append_span(target.integers, from.integers, old.int_first, old.int_count);
                record.value_first = append_span(target.values, from.values, old.value_first, old.value_count);
                record.bound_first = append_span(target.bounds, from.bounds, old.bound_first, old.bound_count);
                const Operation copied{static_cast<std::uint32_t>(target.records.size()), operation.kind};
                target.records.push_back(record);
                remap(copied);
                (void)retain(copied);
            }

            void
            copy_set_branch(const Operation& operation) {
                const auto& r = source.sets->branches[operation.index];
                auto record = r;
                record.first = append_span(s.sets->branch_variables, source.sets->branch_variables, r.first, r.count);
                const Operation copied{static_cast<std::uint32_t>(s.sets->branches.size()), operation.kind};
                s.sets->branches.push_back(record);
                remap(copied);
                // Functions and symmetries see the variables at their posted positions.
                if (!ModelDetail::keeps_branch_variables<SetVar>(s, operation.index))
                    s.sets->branches.back().count =
                        set_branch_repeats.keep_first(s.sets->branch_variables, record.first);
                (void)retain(copied);
            }
#endif
        };

        /**
         * Rebuild \a s from the results of Basic analysis and remapping. The
         * operations keep their posting order; \a cse drops duplicates and
         * \a normalization merges linear terms. Staged runs \a preserve_map:
         * they keep every record family in the stream and an uncompacted map.
         */
        void
        reconstruct_basic(Store& s, HandleMap& handles, ModelCompileReport& report,
                          ModelDetail::Pool<ModelDetail::Bool2IntView>* views, const BasicAnalysis& analysis,
                          BasicRemapping& remapping, bool cse, bool normalization, bool preserve_map) {
            BasicRebuild rebuild(s, *handles.local, report, remapping, cse, normalization, preserve_map);
            if (preserve_map)
                rebuild.rewrite_expression_handles();
            rebuild.capture_source_pools();
            rebuild.install_remapped_domains(remapping);
            if (views)
                rebuild.remap_bool2int_views(*views);
            rebuild.copy_operations(analysis.aliases);
            rebuild.rebuild_graph_records();
            rebuild.remap_verbatim_records();
            rebuild.remap_objectives();
            rebuild.remap_output(analysis.grids);
            rebuild.remap_variable_metadata();
            rebuild.compact_handle_map();
            rebuild.record_lowered_counts();
            assert(handles.local->total_count() == handles.local->indexes.size());
        }

    } // namespace

    void
    ModelDetail::ModelOptimizer::basic(Store& s, HandleMap& handles, ModelCompileReport& report,
                                       Pool<Bool2IntView>* views, bool aliasing, bool liveness, bool cse) {
        normalize(s, nullptr);
        BasicAnalysis analysis = analyze_basic(s, report, aliasing);
        BasicRemapping remapping = remap_basic(s, handles, report, analysis, liveness);
        reconstruct_basic(s, handles, report, views, analysis, remapping, cse, true, false);
    }

    ModelDetail::BasicStageResult
    ModelDetail::ModelOptimizer::basic_stage(Store& s, BasicStageOptions stages, Pool<Bool2IntView>* views,
                                             const HandleMap* previous) {
        align_pass_retention(s);
        if (stages.normalization)
            normalize(s, previous);
        HandleMap handles;
        ModelCompileReport report;
        auto analysis = analyze_basic(s, report, stages.aliasing, previous);
        auto remapping = remap_basic(s, handles, report, analysis, stages.liveness, nullptr, previous);
        // Aliasing repairs canonical rows without normalizing unrelated raw rows.
        reconstruct_basic(s, handles, report, views, analysis, remapping, stages.cse, stages.normalization, true);
        return {std::move(handles.local), report};
    }

    bool
    ModelDetail::has_pass_edits(const PassState& state) noexcept {
        return !state.edits.empty() || !state.aliases.empty() || removes_auxiliaries(state);
    }

    namespace {
        /// Append the equality of integers \a a and \a b to \a s.
        void
        append_equality(ModelDetail::Store& s, std::uint32_t a, std::uint32_t b) {
            ModelDetail::require_index_room(s.linear_terms.size(), 2, "alias equality term");
            ModelDetail::require_index_room(s.linears.size(), 1, "alias equality record");
            ModelDetail::require_index_room(s.operations.size(), 1, "alias equality operation");
            const auto first = static_cast<std::uint32_t>(s.linear_terms.size());
            s.linear_terms.push_back({std::min(a, b), 1});
            s.linear_terms.push_back({std::max(a, b), -1});
            const auto index = static_cast<std::uint32_t>(s.linears.size());
            s.linears.push_back(
                {first, 2, std::to_underlying(IRT_EQ), static_cast<unsigned char>(std::to_underlying(IPL_DEF)), 0});
            s.operations.push_back({index, ModelDetail::OperationKind::Linear});
        }
    } // namespace

    void
    ModelDetail::commit_pass_edits(PassState& state) {
        if (!has_pass_edits(state))
            return;
        auto& s = *state.owned;
        align_pass_retention(s);
        if (!state.edits.empty()) {
            Pool<Operation> operations;
            operations.reserve(s.operations.size());
            for (std::size_t i = 0; i < state.entry_count; ++i) {
                const PassEdit& edit = state.edits[i];
                if (edit.kind == PassEdit::Kind::Keep)
                    operations.push_back(s.operations[i]);
                else if (edit.kind == PassEdit::Kind::Replace)
                    operations.append(s.operations.begin() + edit.first, s.operations.begin() + edit.end);
            }
            s.operations.swap(operations);
        }
        ModelCompileReport report;
        auto analysis = analyze_basic(s, report, false, &state.handles);
        for (const auto& alias : state.aliases) {
            if (analysis.representatives.find(alias.keep) == analysis.representatives.find(alias.other))
                continue;
            if (!analysis.has_domain_check_barrier && merge_ints(analysis, alias.keep, alias.other)) {
                ++report.aliases;
            } else {
                // The variables cannot merge, or have no common value.
                append_equality(s, alias.keep, alias.other);
                analysis.aliases.push_back(0);
            }
        }
        HandleMap step;
        const bool removing = removes_auxiliaries(state);
        auto remapping = remap_basic(s, step, report, analysis, removing, removing ? &state : nullptr, &state.handles);
        reconstruct_basic(s, step, report, &state.bool2int_views, analysis, remapping, false, false, true);
        compose_pass_map(state.handles, std::move(step.local));
    }

} // namespace Gecode

// STATISTICS: model-any
