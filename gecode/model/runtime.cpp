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
#include <gecode/model.hh>
#include <gecode/model/model-internal.hpp>
#include <gecode/model/lowering-internal.hpp>
#include <gecode/model/runtime-internal.hpp>

#include <algorithm>
#include <cassert>
#include <cmath>
#include <exception>
#include <limits>
#include <memory>
#include <optional>
#include <utility>
#include <variant>
#include <vector>

namespace Gecode {

    using ModelDetail::Access;
    using ModelDetail::declared_dependencies;
    using ModelDetail::dependency;
    using ModelDetail::family_variables;
    using ModelDetail::handle_index;
    using ModelDetail::lowered_index;
    using ModelDetail::qualified_function;
    using ModelDetail::retained_index;
    using ModelDetail::retained_positions;
    using ModelDetail::VariableFamily;

    namespace ModelDetail {
        int
        objective_bound(const ObjectiveRecord& objective, const Pool<IntDomain>& domains, bool upper) {
            WideSum bound(objective.constant);
            for (auto term : objective.terms) {
                const IntDomain& domain = domains[term.variable];
                const int value = upper ? (term.coefficient < 0 ? domain.min : domain.max)
                                        : (term.coefficient < 0 ? domain.max : domain.min);
                bound.add(static_cast<std::int64_t>(term.coefficient) * value);
            }
            return bound.clamped();
        }

        /// Whether a space keeps variables for an objective of \a kind.
        static bool
        has_objective_variables(ObjectiveKind kind) noexcept {
            return kind == ObjectiveKind::Integer || kind == ObjectiveKind::Lexicographic ||
                   kind == ObjectiveKind::Float;
        }

        /**
         * The objective variables of a ModelSpace, in its space memory.
         *
         * A space allocates them only for an objective with variables, so
         * spaces without one pay nothing on clone. Only the members of the
         * objective kind are used.
         */
        struct ObjectiveState {
            /// The scalar integer objective
            IntVar value;
            /// The lexicographic components
            IntVarArray components;
#ifdef GECODE_HAS_FLOAT_VARS
            /// The float objective
            FloatVar float_value;
            /// The float BAB step
            FloatNum float_step = 0.0;
            /// The float BAB step relative to the incumbent objective
            FloatNum float_rel_step = 0.0;
#endif

            /// Update from \a s of a space whose objective has \a kind.
            void
            update(Space& home, ObjectiveKind kind, ObjectiveState& s) {
                switch (kind) {
                case ObjectiveKind::Integer:
                    value.update(home, s.value);
                    return;
                case ObjectiveKind::Lexicographic:
                    components.update(home, s.components);
                    return;
                case ObjectiveKind::Float:
#ifdef GECODE_HAS_FLOAT_VARS
                    float_value.update(home, s.float_value);
                    float_step = s.float_step;
                    float_rel_step = s.float_rel_step;
#endif
                    return;
                default:
                    GECODE_NEVER;
                }
            }
        };

        /// The variable and value selections of one completion group
        struct CompletionGroup {
            TieBreak<IntVarBranch> int_variables;
            IntValBranch int_values;
            BoolVarBranch bool_variables;
            BoolValBranch bool_values;
#ifdef GECODE_HAS_SET_VARS
            TieBreak<SetVarBranch> set_variables;
            SetValBranch set_values;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            TieBreak<FloatVarBranch> float_variables;
            FloatValBranch float_values;
#endif
        };

        /// The completion groups of a root in registration order
        struct CompletionGroups {
            std::vector<CompletionGroup> groups;
        };

        /// The variables of one completion group, of one or two families
        struct CompletionVariables {
            IntVarArray ints;
            BoolVarArray bools;
#ifdef GECODE_HAS_SET_VARS
            SetVarArray sets;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            FloatVarArray floats;
#endif

            /// Update from \a s during cloning.
            void
            update(Space& home, CompletionVariables& s) {
                ints.update(home, s.ints);
                bools.update(home, s.bools);
#ifdef GECODE_HAS_SET_VARS
                sets.update(home, s.sets);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                floats.update(home, s.floats);
#endif
            }
            /// Whether every variable is assigned
            bool
            assigned() const {
                bool result = ints.assigned() && bools.assigned();
#ifdef GECODE_HAS_SET_VARS
                result = result && sets.assigned();
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                result = result && floats.assigned();
#endif
                return result;
            }
            /// Post the ordinary branchings of \a group over the variables in \a home.
            void
            branch(Space& home, const CompletionGroup& group) const {
                if (ints.size() > 0)
                    Gecode::branch(home, IntVarArgs(ints), group.int_variables, group.int_values);
                if (bools.size() > 0)
                    Gecode::branch(home, BoolVarArgs(bools), group.bool_variables, group.bool_values);
#ifdef GECODE_HAS_SET_VARS
                if (sets.size() > 0)
                    Gecode::branch(home, SetVarArgs(sets), group.set_variables, group.set_values);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                if (floats.size() > 0)
                    Gecode::branch(home, FloatVarArgs(floats), group.float_variables, group.float_values);
#endif
            }
        };

    } // namespace ModelDetail

    namespace {

        /**
         * Return the declaration index of \a list in \a space. Compilation
         * keeps every open list, so any list that the compiled model or one
         * of its ancestors issued resolves. \a where names the caller in
         * errors.
         */
        template <class Handle>
        std::uint32_t
        open_list_record(const ModelSpace& space, Handle list, const std::string& where) {
            const ModelDetail::RuntimeDescriptor& runtime = *Access::runtime(space);
            const std::uint32_t record = Access::record(list);
            bool issued = false;
            if (runtime.handles)
                for (const ModelDetail::OriginRange& range : runtime.handles->origins)
                    issued |= range.origin == Access::origin(list) && record >= range.open_list_first &&
                              record < range.open_list_end;
            if (!issued || record >= runtime.open_lists.size())
                throw ModelInvalidHandle(where + ": invalid or unrelated open list");
            return record;
        }

        /// Return the native list of \a list in \a space, as open_list_record.
        OpenIntVarList
        open_list(const ModelSpace& space, OpenIntRefList list, const std::string& where) {
            return Access::open_int_lists(space)[open_list_record(space, list, where)];
        }
        OpenBoolVarList
        open_list(const ModelSpace& space, OpenBoolRefList list, const std::string& where) {
            return Access::open_bool_lists(space)[open_list_record(space, list, where)];
        }

        int
        model_space_variable_count(std::size_t count, const char* family) {
            if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(std::string("ModelSpace: too many ") + family + " variables");
            return static_cast<int>(count);
        }

        /// Return the declared dependencies of the custom \a objective.
        ModelDetail::DependencySpans
        objective_dependencies(const ModelDetail::CustomObjective& objective) noexcept {
            return {{objective.integers.data(), objective.integers.size()},
                    {objective.booleans.data(), objective.booleans.size()}
#ifdef GECODE_HAS_FLOAT_VARS
                    ,
                    {objective.floats.data(), objective.floats.size()}
#endif
#ifdef GECODE_HAS_SET_VARS
                    ,
                    {objective.sets.data(), objective.sets.size()}
#endif
            };
        }

        ModelDetail::ConfiguredBranchPlan
        configured_branch_plan(const ModelDetail::Records& store, const ModelBranchPlan& plan) {
            const char* where = "CompiledModel::root(plan)";
            // Encoding rejects the selectors that branch(Model&, ...) rejects.
            constexpr ModelDetail::LastConflictSupport first = ModelDetail::LastConflictSupport::First;
            const ModelDetail::EncodedVarBranch int_variables =
                ModelDetail::encode_int_var_branch(plan.int_variable_selection, first, where);
            ModelDetail::check_last_conflict_values(plan.int_variable_selection, plan.int_value_selection, where);
            (void)ModelDetail::encode_int_val_branch(plan.int_value_selection, where);
            ModelDetail::validate_declared_merits(store, plan.int_variable_selection, int_variables.count, where);
            const TieBreak<BoolVarBranch> bool_selection(plan.bool_variable_selection);
            const ModelDetail::EncodedVarBranch bool_variables =
                ModelDetail::encode_bool_var_branch(bool_selection, first, where);
            ModelDetail::validate_declared_merits(store, bool_selection, bool_variables.count, where);
            (void)ModelDetail::encode_bool_val_branch(plan.bool_value_selection, where);
            // Groups would share one handle with overlapping positions.
            if (plan.int_value_selection.solution_values() || plan.bool_value_selection.solution_values())
                throw ModelInvalidArgument(std::string(where) + ": solution-guided value selection is unsupported");
            ModelDetail::ConfiguredBranchPlan configured{ModelDetail::view(plan.groups), plan};
            ModelDetail::Pool<unsigned char> covered_ints(store.int_domains.size(), 0);
            ModelDetail::Pool<unsigned char> covered_bools(store.bool_domains.size(), 0);
            for (const ModelVariableGroup& group : configured.groups) {
                if (group.variables.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                    throw ModelLimitExceeded("CompiledModel::root(plan): group has too many variables");
                ModelDetail::Pool<unsigned char>* covered = nullptr;
                switch (group.type) {
                case ModelVariableType::Integer:
                    covered = &covered_ints;
                    break;
                case ModelVariableType::Boolean:
                    covered = &covered_bools;
                    break;
                default:
                    throw ModelInvalidArgument(
                        "CompiledModel::root(plan): only integer and Boolean groups are supported");
                }
                for (std::uint32_t variable : group.variables) {
                    if (variable >= covered->size())
                        throw ModelOutOfRange("CompiledModel::root(plan): group variable index out of range");
                    (*covered)[variable] = 1;
                }
                const std::span<const std::uint32_t> variables(group.variables.data(), group.variables.size());
                if (group.type == ModelVariableType::Integer)
                    ModelDetail::validate_merit_variables(store, plan.int_variable_selection, int_variables.count,
                                                          variables, where);
                else
                    ModelDetail::validate_merit_variables(store, bool_selection, bool_variables.count, variables,
                                                          where);
            }
            for (const ModelDetail::Operation& operation : store.operations) {
                switch (operation.kind) {
                case ModelDetail::OperationKind::CustomBrancher:
                    throw ModelInvalidArgument("CompiledModel::root(plan): custom branching is unsupported");
                case ModelDetail::OperationKind::IntBranch:
                    if (ModelDetail::is_assignment(store.int_branches[operation.index].value_selection))
                        throw ModelInvalidArgument("CompiledModel::root(plan): integer assignment is unsupported");
                    break;
                case ModelDetail::OperationKind::BoolBranch:
                    if (ModelDetail::is_assignment(store.bool_branches[operation.index].value_selection))
                        throw ModelInvalidArgument("CompiledModel::root(plan): Boolean assignment is unsupported");
                    break;
#ifdef GECODE_HAS_FLOAT_VARS
                case ModelDetail::OperationKind::FloatBranch:
                    throw ModelInvalidArgument("CompiledModel::root(plan): float branching is unsupported");
#endif
#ifdef GECODE_HAS_SET_VARS
                case ModelDetail::OperationKind::SetBranch:
                    throw ModelInvalidArgument("CompiledModel::root(plan): set branching is unsupported");
#endif
                default:
                    break;
                }
            }
            for (const ModelDetail::IntBranchRecord& branch : store.int_branches)
                for (std::uint32_t i = 0; i < branch.count; i++) {
                    const std::uint32_t variable = store.int_branch_variables[branch.first + i];
                    if (variable >= covered_ints.size() || !covered_ints[variable])
                        throw ModelInvalidArgument(
                            "CompiledModel::root(plan): integer branch variables are not fully covered");
                }
            for (const ModelDetail::BoolBranchRecord& branch : store.bool_branches)
                for (std::uint32_t i = 0; i < branch.count; i++) {
                    const std::uint32_t variable = store.bool_branch_variables[branch.first + i];
                    if (variable >= covered_bools.size() || !covered_bools[variable])
                        throw ModelInvalidArgument(
                            "CompiledModel::root(plan): Boolean branch variables are not fully covered");
                }
            return configured;
        }

        /// Return the handle of identity \a x, or throw the rejection of \a where.
        IntRef
        identity(const Model::IntExpr& x, const char* where) {
            return ModelDetail::IntIdentity::require(x, where);
        }

        BoolRef
        identity(const Model::BoolExpr& x, const char* where) {
            return ModelDetail::BoolIdentity::require(x, where);
        }

#ifdef GECODE_HAS_FLOAT_VARS
        FloatRef
        identity(const Model::FloatExpr& x, const char* where) {
            return Access::make<FloatRef>(ModelDetail::FloatIdentity::require(x, where));
        }
#endif

#ifdef GECODE_HAS_SET_VARS
        SetRef
        identity(const Model::SetExpr& x, const char* where) {
            return ModelDetail::SetIdentity::require(x, where);
        }
#endif

        /// Return the declared dependencies \a x of \a view as native variables.
        template <class Ref, class Expressions>
        VariableFamily<Ref>::VarArgs
        declared_collection(const ModelDependencyView& view, const Expressions& x) {
            const std::string where = qualified_function(view, "var");
            typename VariableFamily<Ref>::VarArgs variables(x.size());
            for (int i = 0; i < x.size(); i++)
                variables[i] = dependency<Ref>(view, "var", identity(x[i], where.c_str()));
            return variables;
        }

    } // namespace

    ModelDependencyView::ModelDependencyView(const ModelSpace& space, const ModelDetail::DependencySpans& dependencies,
                                             const char* owner) noexcept
        : _space(&space), _dependencies(dependencies), _owner(owner) {}

    ModelDependencyView::~ModelDependencyView() = default;

    IntVarArgs
    ModelDependencyView::int_vars() const {
        return declared_dependencies<IntRef>(*this, "int_vars");
    }

    BoolVarArgs
    ModelDependencyView::bool_vars() const {
        return declared_dependencies<BoolRef>(*this, "bool_vars");
    }

#ifdef GECODE_HAS_FLOAT_VARS
    FloatVarArgs
    ModelDependencyView::float_vars() const {
        return declared_dependencies<FloatRef>(*this, "float_vars");
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    SetVarArgs
    ModelDependencyView::set_vars() const {
        return declared_dependencies<SetRef>(*this, "set_vars");
    }
#endif

    IntVar
    ModelDependencyView::int_var(std::size_t position) const {
        return dependency<IntRef>(*this, "int_var", position);
    }

    BoolVar
    ModelDependencyView::bool_var(std::size_t position) const {
        return dependency<BoolRef>(*this, "bool_var", position);
    }

#ifdef GECODE_HAS_FLOAT_VARS
    FloatVar
    ModelDependencyView::float_var(std::size_t position) const {
        return dependency<FloatRef>(*this, "float_var", position);
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    SetVar
    ModelDependencyView::set_var(std::size_t position) const {
        return dependency<SetRef>(*this, "set_var", position);
    }
#endif

    IntVar
    ModelDependencyView::var(IntRef x) const {
        return dependency<IntRef>(*this, "var", x);
    }

    IntVar
    ModelDependencyView::var(Model::IntExpr x) const {
        return var(ModelDetail::IntIdentity::require(std::move(x), qualified_function(*this, "var").c_str()));
    }

    IntVarArgs
    ModelDependencyView::var(const Model::IntExprArgs& x) const {
        return declared_collection<IntRef>(*this, x);
    }

    OpenIntVarList
    ModelDependencyView::var(OpenIntRefList x) const {
        return open_list(*_space, x, qualified_function(*this, "var"));
    }

    OpenBoolVarList
    ModelDependencyView::var(OpenBoolRefList x) const {
        return open_list(*_space, x, qualified_function(*this, "var"));
    }

    BoolVar
    ModelDependencyView::var(BoolRef x) const {
        return dependency<BoolRef>(*this, "var", x);
    }

    BoolVar
    ModelDependencyView::var(Model::BoolExpr x) const {
        return var(ModelDetail::BoolIdentity::require(std::move(x), qualified_function(*this, "var").c_str()));
    }

    BoolVarArgs
    ModelDependencyView::var(const Model::BoolExprArgs& x) const {
        return declared_collection<BoolRef>(*this, x);
    }

#ifdef GECODE_HAS_FLOAT_VARS
    FloatVar
    ModelDependencyView::var(FloatRef x) const {
        return dependency<FloatRef>(*this, "var", x);
    }

    FloatVar
    ModelDependencyView::var(Model::FloatExpr x) const {
        return var(Access::make<FloatRef>(
            ModelDetail::FloatIdentity::require(std::move(x), qualified_function(*this, "var").c_str())));
    }

    FloatVarArgs
    ModelDependencyView::var(const Model::FloatExprArgs& x) const {
        return declared_collection<FloatRef>(*this, x);
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    SetVar
    ModelDependencyView::var(SetRef x) const {
        return dependency<SetRef>(*this, "var", x);
    }

    SetVar
    ModelDependencyView::var(Model::SetExpr x) const {
        return var(ModelDetail::SetIdentity::require(std::move(x), qualified_function(*this, "var").c_str()));
    }

    SetVarArgs
    ModelDependencyView::var(const Model::SetExprArgs& x) const {
        return declared_collection<SetRef>(*this, x);
    }
#endif

    ModelPropagatorContext::ModelPropagatorContext(ModelSpace& home,
                                                   const ModelDetail::DependencySpans& dependencies) noexcept
        : ModelDependencyView(home, dependencies, "ModelPropagatorContext"), _home(&home) {}

    Space&
    ModelPropagatorContext::home() const noexcept {
        return *_home;
    }

    ModelBrancherContext::ModelBrancherContext(ModelSpace& home, const ModelDetail::DependencySpans& dependencies,
                                               const Rnd* random) noexcept
        : ModelDependencyView(home, dependencies, "ModelBrancherContext"), _home(&home), _random(random) {}

    Space&
    ModelBrancherContext::home() const noexcept {
        return *_home;
    }

    ModelObjectiveReadContext::ModelObjectiveReadContext(const ModelSpace& space,
                                                         const ModelDetail::DependencySpans& dependencies,
                                                         const char* owner) noexcept
        : ModelDependencyView(space, dependencies, owner) {}

    ModelObjectivePruneContext::ModelObjectivePruneContext(ModelSpace& candidate,
                                                           const ModelDetail::DependencySpans& dependencies) noexcept
        : ModelObjectiveReadContext(candidate, dependencies, "ModelObjectivePruneContext"), _candidate(&candidate) {}

    Space&
    ModelObjectivePruneContext::home() const noexcept {
        return *_candidate;
    }

    std::unique_ptr<ModelSpace>
    CompiledModel::root() const {
        if (!_store)
            throw ModelInvalidState("CompiledModel::root: empty artifact");
        return Access::create<ModelSpace>(*_store, _runtime);
    }

    std::unique_ptr<ModelSpace>
    CompiledModel::root(const ModelBranchPlan& plan) const {
        if (!_store)
            throw ModelInvalidState("CompiledModel::root(plan): empty artifact");
        const ModelDetail::ConfiguredBranchPlan configured = configured_branch_plan(*_store, plan);
        return Access::create<ModelSpace>(*_store, _runtime, configured);
    }

    /// Return the native integer list of \a source with maximal length
    /// \a max in \a home.
    static OpenIntVarList
    make_int_list(Space& home, const ModelDetail::OpenIntListSource& source, int max) {
        const OpenIntVarList::Transition* transition = source.transition.get();
        if (const IntSet* domain = std::get_if<IntSet>(&source.positions))
            return transition ? OpenIntVarList(home, *domain, *transition, max) : OpenIntVarList(home, *domain, max);
        using DomainFunction = std::shared_ptr<const OpenIntVarList::Domain>;
        if (const DomainFunction* domain = std::get_if<DomainFunction>(&source.positions))
            return transition ? OpenIntVarList(home, **domain, *transition, max) : OpenIntVarList(home, **domain, max);
        const OpenIntVarList::Factory& factory =
            *std::get<std::shared_ptr<const OpenIntVarList::Factory>>(source.positions);
        return transition ? OpenIntVarList(home, factory, *transition, max) : OpenIntVarList(home, factory, max);
    }

    /// Return the native Boolean list of \a source with maximal length
    /// \a max in \a home.
    static OpenBoolVarList
    make_bool_list(Space& home, const ModelDetail::OpenBoolListSource& source, int max) {
        const OpenBoolVarList::Transition* transition = source.transition.get();
        if (source.factory)
            return transition ? OpenBoolVarList(home, *source.factory, *transition, max)
                              : OpenBoolVarList(home, *source.factory, max);
        return transition ? OpenBoolVarList(home, *transition, max) : OpenBoolVarList(home, max);
    }

    /**
     * Build the open lists of \a s in \a home into \a int_lists and
     * \a bool_lists by declaration, and put each length variable into its
     * slot of \a ints.
     */
    static void
    build_open_lists(Space& home, const ModelDetail::CompiledStore& s, const ModelDetail::RuntimeDescriptor& runtime,
                     IntVarArray& ints, OpenIntVarList*& int_lists, OpenBoolVarList*& bool_lists) {
        const std::size_t count = runtime.open_lists.size();
        if (count == 0)
            return;
        OpenIntVarList* built_ints = home.alloc<OpenIntVarList>(static_cast<unsigned long>(count));
        OpenBoolVarList* built_bools = home.alloc<OpenBoolVarList>(static_cast<unsigned long>(count));
        Region region;
        IntVar* lengths = region.alloc<IntVar>(static_cast<unsigned long>(count));
        for (std::size_t i = 0; i < count; i++) {
            const ModelDetail::OpenListDeclaration& declaration = s.open_lists->declarations[i];
            if (const auto* bools = std::get_if<ModelDetail::OpenBoolListSource>(&declaration.source)) {
                built_bools[i] = make_bool_list(home, *bools, declaration.max);
                lengths[i] = built_bools[i].length();
            } else {
                built_ints[i] =
                    make_int_list(home, std::get<ModelDetail::OpenIntListSource>(declaration.source), declaration.max);
                lengths[i] = built_ints[i].length();
            }
        }
        // Narrowing may create positions, and their transitions may read any
        // list or length, so every list and slot is in place first.
        int_lists = built_ints;
        bool_lists = built_bools;
        IntVar* compiled = region.alloc<IntVar>(static_cast<unsigned long>(count));
        for (std::size_t i = 0; i < count; i++) {
            const ModelDetail::OpenListDeclaration& declaration = s.open_lists->declarations[i];
            const std::uint32_t slot = runtime.handles
                                           ? lowered_index<ModelDetail::IntFamily>(*runtime.handles, declaration.length)
                                           : declaration.length;
            assert(std::cmp_less(slot, ints.size()));
            compiled[i] = ints[static_cast<int>(slot)];
            ints[static_cast<int>(slot)] = lengths[i];
        }
        for (std::size_t i = 0; i < count; i++)
            if (compiled[i].min() > 0 || compiled[i].max() < s.open_lists->declarations[i].max)
                dom(home, lengths[i], compiled[i].min(), compiled[i].max());
    }

    static IntVar
    materialize_objective(Space& home, const ModelDetail::ObjectiveRecord& objective,
                          const ModelDetail::Pool<ModelDetail::IntDomain>& domains, const IntVarArray& ints) {
        if (objective.terms.size() == 1 && objective.terms[0].coefficient == 1 && objective.constant == 0)
            return ints[objective.terms[0].variable];
        const int minimum = ModelDetail::objective_bound(objective, domains, false);
        const int maximum = ModelDetail::objective_bound(objective, domains, true);
        const int count = static_cast<int>(objective.terms.size());
        IntArgs coefficients(count + 1);
        IntVarArgs variables(count + 1);
        for (int i = 0; i < count; i++) {
            const auto& term = objective.terms[i];
            coefficients[i] = term.coefficient;
            variables[i] = ints[term.variable];
        }
        IntVar value(home, minimum, maximum);
        coefficients[count] = -1;
        variables[count] = value;
        linear(home, coefficients, variables, IRT_EQ, -static_cast<int>(objective.constant));
        return value;
    }

    namespace {
        /// Return one variable per interval of \a domains in \a home, with a
        /// single creation when every interval is the same.
        template <class VarArray, class Var, class Domain>
        VarArray
        interval_variables(Space& home, const ModelDetail::Pool<Domain>& domains, const char* noun) {
            const int count = model_space_variable_count(domains.size(), noun);
            if (domains.empty())
                return VarArray(home, 0);
            const Domain first = domains.front();
            if (std::all_of(domains.begin() + 1, domains.end(), [&first](const Domain& domain) {
                    return domain.min == first.min && domain.max == first.max;
                }))
                return VarArray(home, count, first.min, first.max);
            VarArray variables(home, count);
            for (int i = 0; i < count; i++)
                variables[i] =
                    Var(home, domains[static_cast<std::size_t>(i)].min, domains[static_cast<std::size_t>(i)].max);
            return variables;
        }
    } // namespace

    forceinline IntVarArray
    ModelDetail::IntFamily::variables(Space& home, const Records& r) {
        return interval_variables<IntVarArray, IntVar>(home, r.int_domains, noun);
    }

    forceinline BoolVarArray
    ModelDetail::BoolFamily::variables(Space& home, const Records& r) {
        return interval_variables<BoolVarArray, BoolVar>(home, r.bool_domains, noun);
    }

#ifdef GECODE_HAS_FLOAT_VARS
    forceinline FloatVarArray
    ModelDetail::FloatFamily::variables(Space& home, const Records& r) {
        FloatVarArray variables(home, model_space_variable_count(count(r), noun));
        for (int i = 0; i < variables.size(); i++) {
            const FloatDomain& domain = r.floats->domains[static_cast<std::size_t>(i)];
            variables[i] = FloatVar(home, domain.min, domain.max);
        }
        return variables;
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    forceinline SetVarArray
    ModelDetail::SetFamily::variables(Space& home, const Records& r) {
        SetVarArray variables(home, model_space_variable_count(count(r), noun));
        for (int i = 0; i < variables.size(); i++) {
            const SetDomain& domain = r.sets->domains[static_cast<std::size_t>(i)];
            const std::size_t upper_first = domain.first + 2 * static_cast<std::size_t>(domain.glb_ranges);
            variables[i] = SetVar(home, range_set(r.sets->bounds, domain.first, static_cast<int>(domain.glb_ranges)),
                                  range_set(r.sets->bounds, upper_first, static_cast<int>(domain.lub_ranges)),
                                  domain.card_min, domain.card_max);
        }
        return variables;
    }
#endif

    namespace {
        /// Return the variables of every family \a F of \a r, created in
        /// \a home in family order.
        template <class... F>
        ModelDetail::SpaceVariables
        space_variables(Space& home, const ModelDetail::Records& r, ModelDetail::FamilyList<F...>) {
            // Braced initialization evaluates the families in order.
            return ModelDetail::SpaceVariables{F::variables(home, r)...};
        }

        /// Update the variables \a to of every family \a F from \a from.
        /// Forced inline: otherwise LLVM turns each array's zero-fill into
        /// a bzero call, which slows small clones.
        template <class... F>
        forceinline void
        update_space_variables(Space& home, ModelDetail::SpaceVariables& to, ModelDetail::SpaceVariables& from,
                               ModelDetail::FamilyList<F...>) {
            (std::get<ModelDetail::family_index<F>()>(to).update(home, std::get<ModelDetail::family_index<F>()>(from)),
             ...);
        }
    } // namespace

    ModelSpace::ModelSpace(const ModelDetail::CompiledStore& s,
                           std::shared_ptr<const ModelDetail::RuntimeDescriptor> runtime)
        : ModelSpace(s, std::move(runtime), ModelLowering::Now) {}

    ModelSpace::ModelSpace(const ModelDetail::CompiledStore& s,
                           std::shared_ptr<const ModelDetail::RuntimeDescriptor> runtime, ModelLowering lowering)
        : _runtime(std::move(runtime)), _variables(space_variables(*this, s, ModelDetail::Families{})),
          _objective(nullptr), _open_int_lists(nullptr), _open_bool_lists(nullptr), _completion_variables(nullptr),
          _retained_only(false) {
        assert(_runtime->objective_kind == s.objective.kind &&
               _runtime->objective_kind != ModelDetail::ObjectiveKind::Pending);
        IntVarArray& ints = family_variables<ModelDetail::IntFamily>(*this);
        // Before any actor or the objective reads the length variables.
        build_open_lists(*this, s, *_runtime, ints, _open_int_lists, _open_bool_lists);
        if (ModelDetail::has_objective_variables(s.objective.kind))
            _objective = alloc<ModelDetail::ObjectiveState>(1);
#ifdef GECODE_HAS_FLOAT_VARS
        if (s.objective.kind == ModelDetail::ObjectiveKind::Float) {
            _objective->float_value = family_variables<ModelDetail::FloatFamily>(*this)[s.objective.float_variable];
            _objective->float_step = s.objective.float_step;
        }
#endif

        if (s.objective.kind == ModelDetail::ObjectiveKind::Integer)
            _objective->value = materialize_objective(*this, s.objective.records->front(), s.int_domains, ints);
        if (s.objective.kind == ModelDetail::ObjectiveKind::Lexicographic) {
            const std::size_t count = s.objective.records->size();
            IntVarArray components(*this, model_space_variable_count(count, "lex objective"));
            for (std::size_t i = 0; i < count; i++)
                components[static_cast<int>(i)] =
                    materialize_objective(*this, (*s.objective.records)[i], s.int_domains, ints);
            _objective->components = components;
        }

        if (lowering == ModelLowering::Now) {
            lower_store(s, nullptr);
            finish_retention();
        }
    }

    ModelSpace::ModelSpace(const ModelDetail::CompiledStore& s,
                           std::shared_ptr<const ModelDetail::RuntimeDescriptor> runtime,
                           const ModelDetail::ConfiguredBranchPlan& plan)
        : ModelSpace(s, std::move(runtime), ModelLowering::Deferred) {
        lower_store(s, &plan);
        finish_retention();
    }

    namespace {
        /// Return the store of \a compiled; throw ModelInvalidState if it is empty.
        const ModelDetail::CompiledStore&
        checked_store(const CompiledModel& compiled) {
            const ModelDetail::CompiledStore* s = Access::store(compiled).get();
            if (s == nullptr)
                throw ModelInvalidState("ModelSpace: empty compiled model");
            return *s;
        }
    } // namespace

    ModelSpace::ModelSpace(const CompiledModel& compiled, ModelLowering lowering)
        : ModelSpace(checked_store(compiled), Access::runtime(compiled), lowering) {}

    void
    ModelSpace::lower(const CompiledModel& compiled, const ModelBranchPlan* plan) {
        const ModelDetail::CompiledStore& s = checked_store(compiled);
        if (Access::runtime(compiled).get() != _runtime.get())
            throw ModelInvalidArgument("ModelSpace::lower: compiled model did not build this space");
        if (plan == nullptr) {
            lower_store(s, nullptr);
            return;
        }
        const ModelDetail::ConfiguredBranchPlan configured = configured_branch_plan(s, *plan);
        lower_store(s, &configured);
    }

    namespace {
        /**
         * Return the retention map of a family of \a compiled variables whose
         * \a retained flags are absent when every variable is retained.
         * Compilation aligns present flags with the variables.
         */
        ModelDetail::RetentionMap
        retention_map(const ModelDetail::ValuePtr<ModelDetail::BitPool>& retained, std::size_t compiled) {
            ModelDetail::RetentionMap map;
            if (!retained)
                return map;
            assert(retained->size() == compiled);
            if (retained->ones() == compiled)
                return map;
            map.positions = ModelDetail::Pool<std::uint32_t>(compiled, ModelDetail::RetentionMap::unretained);
            for (std::size_t i = 0; i < compiled; i++)
                if ((*retained)[i])
                    map.positions[i] = map.count++;
            return map;
        }

        /**
         * Return the retained positions of the integers that restart relaxation
         * of \a store selects, each once, in declaration order.
         *
         * restart_relax accepts only retained handles, and liveness and pass
         * remapping keep them retained.
         */
        ModelDetail::Pool<std::uint32_t>
        relaxation_positions(const ModelDetail::CompiledStore& store, const ModelDetail::HandleMap* handles,
                             const ModelDetail::RetentionMap& ints) {
            ModelDetail::Pool<std::uint32_t> positions;
            if (!store.restart_relaxation)
                return positions;
            const std::size_t compiled = store.int_domains.size();
            ModelDetail::BitPool selected(compiled, false);
            positions.reserve(store.restart_relaxation->size());
            for (std::uint32_t index : *store.restart_relaxation) {
                const std::uint32_t local = handles == nullptr ? ModelDetail::RetentionMap::unretained
                                                               : lowered_index<ModelDetail::IntFamily>(*handles, index);
                assert(local < compiled);
                const std::uint32_t position = ints.positions.empty() ? local : ints.positions[local];
                assert(position != ModelDetail::RetentionMap::unretained);
                if (selected[local])
                    continue;
                selected.set(local, true);
                positions.push_back(position);
            }
            positions.shrink_to_fit();
            return positions;
        }
    } // namespace

    std::shared_ptr<const ModelDetail::RuntimeDescriptor>
    ModelDetail::make_runtime_descriptor(const CompiledStore& store, std::shared_ptr<const HandleMap> handles) {
        auto runtime = std::make_shared<RuntimeDescriptor>();
        runtime->output = store.output;
        runtime->custom_objective = store.objective.custom;
        runtime->objective_declaration = store.objective.declaration;
        runtime->objective_kind = store.objective.kind;
        runtime->objective_sense = store.objective.sense;
        if (store.open_lists)
            for (const OpenListDeclaration& declaration : store.open_lists->declarations)
                runtime->open_lists.push_back(declaration.type());
        for_each_family([&runtime, &store]<class F>(std::type_identity<F>) {
            runtime->retention[family_index<F>()] = retention_map(F::retained(store), F::count(store));
        });
        runtime->relaxation = relaxation_positions(store, handles.get(), runtime->retention[family_index<IntFamily>()]);
        runtime->handles = std::move(handles);
        return runtime;
    }

    namespace {
        /// Keep the variables of \a variables that \a map retains, at their
        /// retained positions.
        template <class VarArray>
        void
        compact(Space& home, VarArray& variables, const ModelDetail::RetentionMap& map) {
            if (map.positions.empty())
                return;
            assert(map.positions.size() == static_cast<std::size_t>(variables.size()));
            VarArray retained(home, static_cast<int>(map.count));
            for (std::size_t i = 0; i < map.positions.size(); i++)
                if (map.positions[i] != ModelDetail::RetentionMap::unretained)
                    retained[static_cast<int>(map.positions[i])] = variables[static_cast<int>(i)];
            variables = retained;
        }
    } // namespace

    void
    ModelSpace::finish_retention() {
        if (_retained_only)
            return;
        ModelDetail::for_each_family([this]<class F>(std::type_identity<F>) {
            compact(*this, family_variables<F>(*this), _runtime->retention[ModelDetail::family_index<F>()]);
        });
        _retained_only = true;
    }

    namespace {
        /// Return the compiled integer that each restart relaxation selection
        /// of \a runtime names, in selection order.
        ModelDetail::Pool<std::uint32_t>
        relaxation_variables(const ModelDetail::RuntimeDescriptor& runtime) {
            const ModelDetail::RetentionMap& ints =
                runtime.retention[ModelDetail::family_index<ModelDetail::IntFamily>()];
            if (ints.positions.empty())
                return runtime.relaxation;
            ModelDetail::Pool<std::uint32_t> compiled_at(ints.count, ModelDetail::RetentionMap::unretained);
            for (std::size_t i = 0; i < ints.positions.size(); i++)
                if (ints.positions[i] != ModelDetail::RetentionMap::unretained)
                    compiled_at[ints.positions[i]] = static_cast<std::uint32_t>(i);
            ModelDetail::Pool<std::uint32_t> variables(runtime.relaxation.size(), 0);
            for (std::size_t i = 0; i < runtime.relaxation.size(); i++)
                variables[i] = compiled_at[runtime.relaxation[i]];
            return variables;
        }

        /**
         * Return, for each family of \a compiled variables, those that a
         * space of \a runtime reads after its root: the variables of declared
         * output, of a custom objective and of restart relaxation, which
         * selects the compiled integers \a relaxed.
         */
        ModelDetail::FamilyArray<ModelDetail::BitPool>
        post_root_reads(const ModelDetail::RuntimeDescriptor& runtime,
                        const ModelDetail::FamilyArray<std::size_t>& compiled,
                        const ModelDetail::Pool<std::uint32_t>& relaxed) {
            ModelDetail::FamilyArray<ModelDetail::BitPool> read;
            for (std::size_t family = 0; family < ModelDetail::family_count; family++)
                read[family] = ModelDetail::BitPool(compiled[family], false);
            if (runtime.output)
                ModelDetail::mark_output_reads(*runtime.output, runtime.handles.get(), read);
            if (runtime.custom_objective && runtime.handles)
                ModelDetail::mark_dependency_reads(*runtime.handles, objective_dependencies(*runtime.custom_objective),
                                                   read);
            ModelDetail::BitPool& ints = read[ModelDetail::family_index<ModelDetail::IntFamily>()];
            for (std::uint32_t variable : relaxed)
                ints.set(variable, true);
            return read;
        }

        /// Return \a map keeping only the variables that \a read flags.
        ModelDetail::RetentionMap
        narrowed_map(const ModelDetail::RetentionMap& map, const ModelDetail::BitPool& read) {
            const std::size_t compiled = read.size();
            ModelDetail::RetentionMap narrowed;
            narrowed.positions = ModelDetail::Pool<std::uint32_t>(compiled, ModelDetail::RetentionMap::unretained);
            for (std::size_t i = 0; i < compiled; i++)
                if (read[i] && (map.positions.empty() || map.positions[i] != ModelDetail::RetentionMap::unretained))
                    narrowed.positions[i] = narrowed.count++;
            if (narrowed.count == compiled)
                return {};
            return narrowed;
        }

        /// Return the positions of the compiled \a variables in a space that
        /// \a map retains, which keeps each of them.
        ModelDetail::Pool<std::uint32_t>
        space_positions(const ModelDetail::RetentionMap& map, const ModelDetail::Pool<std::uint32_t>& variables) {
            const ModelDetail::Pool<std::uint32_t>* positions = map.positions.empty() ? nullptr : &map.positions;
            ModelDetail::Pool<std::uint32_t> retained(variables.size(), 0);
            for (std::size_t i = 0; i < variables.size(); i++) {
                retained[i] = retained_index(positions, variables[i]);
                assert(retained[i] != ModelDetail::RetentionMap::unretained);
            }
            return retained;
        }
    } // namespace

    void
    ModelSpace::finish_output_retention() {
        if (_retained_only)
            return;
        ModelDetail::FamilyArray<std::size_t> compiled{};
        ModelDetail::for_each_family([this, &compiled]<class F>(std::type_identity<F>) {
            compiled[ModelDetail::family_index<F>()] = static_cast<std::size_t>(family_variables<F>(*this).size());
        });
        const ModelDetail::Pool<std::uint32_t> relaxed = relaxation_variables(*_runtime);
        const ModelDetail::FamilyArray<ModelDetail::BitPool> read = post_root_reads(*_runtime, compiled, relaxed);
        auto narrowed = std::make_shared<ModelDetail::RuntimeDescriptor>(*_runtime);
        for (std::size_t family = 0; family < ModelDetail::family_count; family++)
            narrowed->retention[family] = narrowed_map(_runtime->retention[family], read[family]);
        narrowed->relaxation =
            space_positions(narrowed->retention[ModelDetail::family_index<ModelDetail::IntFamily>()], relaxed);
        _runtime = std::move(narrowed);
        finish_retention();
    }

    ModelSpace::ModelSpace(ModelSpace& s)
        : Space(s), _runtime(s._runtime), _objective(nullptr), _branch_objects(s._branch_objects),
          _open_int_lists(nullptr), _open_bool_lists(nullptr), _completion(s._completion),
          _completion_variables(nullptr), _retained_only(s._retained_only) {
        if (const std::size_t count = _runtime->open_lists.size()) {
            _open_int_lists = alloc<OpenIntVarList>(static_cast<unsigned long>(count));
            _open_bool_lists = alloc<OpenBoolVarList>(static_cast<unsigned long>(count));
            for (std::size_t i = 0; i < count; i++)
                if (_runtime->open_lists[i] == ModelVariableType::Boolean)
                    _open_bool_lists[i].update(*this, s._open_bool_lists[i]);
                else
                    _open_int_lists[i].update(*this, s._open_int_lists[i]);
        }
        update_space_variables(*this, _variables, s._variables, ModelDetail::Families{});
        if (s._objective != nullptr) {
            _objective = alloc<ModelDetail::ObjectiveState>(1);
            _objective->update(*this, _runtime->objective_kind, *s._objective);
        }
        if (_completion) {
            const std::size_t count = _completion->groups.size();
            _completion_variables = alloc<ModelDetail::CompletionVariables>(static_cast<unsigned long>(count));
            for (std::size_t i = 0; i < count; i++)
                _completion_variables[i].update(*this, s._completion_variables[i]);
        }
    }

    Space*
    ModelSpace::copy() {
        return new ModelSpace(*this);
    }

    bool
    ModelSpace::compiled_empty(const CompiledModel& compiled) noexcept {
        return !Access::store(compiled);
    }

#ifdef GECODE_HAS_FLOAT_VARS
    namespace {
        void
        require_float_step(FloatNum step) {
            if (!std::isfinite(step) || step < 0.0)
                throw ModelInvalidArgument("run_model: float optimization step must be finite and nonnegative");
        }

        void
        require_float_rel_step(FloatNum rel_step) {
            // A relative step of 1 or more could let a better incumbent loosen the cut.
            if (!(rel_step >= 0.0 && rel_step < 1.0))
                throw ModelInvalidArgument("run_model: float optimization rel-step must be at least 0 and below 1");
        }

        /// Return the rounded sum of \a a and \a b and its exact error.
        std::pair<FloatNum, FloatNum>
        two_sum(FloatNum a, FloatNum b) {
            const FloatNum s = a + b;
            const FloatNum c = s - a;
            return {s, (a - (s - c)) + (b - c)};
        }

        /// Whether x + rel_step*|v| < v holds exactly, when rounding to nearest.
        bool
        below_relative_cut(FloatNum x, FloatNum rel_step, FloatNum v) {
            const FloatNum a = std::abs(v);
            const FloatNum p = rel_step * a;
            // With e the product error, sum x - v + p + e into a nonoverlapping
            // expansion; its largest nonzero component has the sign of the sum.
            const FloatNum terms[] = {x, -v, p, std::fma(rel_step, a, -p)};
            FloatNum expansion[4];
            std::size_t n = 0;
            for (FloatNum q : terms) {
                for (std::size_t i = 0; i < n; i++) {
                    const auto [sum, error] = two_sum(q, expansion[i]);
                    expansion[i] = error;
                    q = sum;
                }
                expansion[n++] = q;
            }
            for (std::size_t i = n; i-- > 0;)
                if (expansion[i] != 0.0)
                    return expansion[i] < 0.0;
            return false;
        }

        /// Return the largest float below v - max(step, rel_step*|v|), or
        /// minus infinity when there is none.
        FloatNum
        float_cut_below(FloatNum step, FloatNum rel_step, FloatNum v) {
            const FloatNum low = -std::numeric_limits<FloatNum>::infinity();
            // The predecessor of an endpoint rounded up lies below the endpoint.
            const FloatNum absolute = std::nextafter((FloatVal(v) - step).max(), low);
            // Rounding twice can leave a few floats between the upper bound and
            // the relative endpoint, which the exact test steps over.
            FloatNum relative = (FloatVal(v) - FloatVal(rel_step) * std::abs(v)).max();
            while (relative > low && !below_relative_cut(relative, rel_step, v))
                relative = std::nextafter(relative, low);
            return std::min(absolute, relative);
        }
    } // namespace

    void
    ModelSpace::check_float_step(const CompiledModel& compiled, FloatNum step) {
        const ModelDetail::CompiledStore* s = Access::store(compiled).get();
        if (s && s->objective.kind == ModelDetail::ObjectiveKind::Float)
            require_float_step(step);
    }

    void
    ModelSpace::check_float_rel_step(const CompiledModel& compiled, FloatNum rel_step) {
        const ModelDetail::CompiledStore* s = Access::store(compiled).get();
        if (s && s->objective.kind == ModelDetail::ObjectiveKind::Float)
            require_float_rel_step(rel_step);
    }

    void
    ModelSpace::float_step(FloatNum step) {
        if (_runtime->objective_kind != ModelDetail::ObjectiveKind::Float)
            return;
        require_float_step(step);
        _objective->float_step = step;
    }

    void
    ModelSpace::float_rel_step(FloatNum rel_step) {
        if (_runtime->objective_kind != ModelDetail::ObjectiveKind::Float)
            return;
        require_float_rel_step(rel_step);
        _objective->float_rel_step = rel_step;
    }
#endif

    bool
    ModelSpace::declares_objective() const {
        return _runtime->objective_kind != ModelDetail::ObjectiveKind::None;
    }

    bool
    ModelSpace::same_objective(const ModelSpace& other) const {
        const ModelDetail::RuntimeDescriptor& mine = *_runtime;
        const ModelDetail::RuntimeDescriptor& theirs = *other._runtime;
        if (mine.objective_declaration != theirs.objective_declaration ||
            mine.objective_kind != theirs.objective_kind || mine.objective_sense != theirs.objective_sense)
            return false;
        return mine.objective_kind != ModelDetail::ObjectiveKind::Lexicographic ||
               _objective->components.size() == other._objective->components.size();
    }

    void
    ModelSpace::constrain(const Space& best0) {
        const ModelSpace* best = down_cast<const ModelSpace*>(&best0);
        if (!same_objective(*best))
            throw ModelInvalidArgument(
                "ModelSpace::constrain: objective declaration, family, direction, or dimension mismatch");
        const bool minimizing = _runtime->objective_sense == Sense::Minimize;
        switch (_runtime->objective_kind) {
        case ModelDetail::ObjectiveKind::None:
            // As for a native Space, satisfaction search adds no incumbent bound.
            return;
        case ModelDetail::ObjectiveKind::Pending:
            GECODE_NEVER;
            return;
        case ModelDetail::ObjectiveKind::Custom: {
            const ModelDetail::CustomObjective& objective = *_runtime->custom_objective;
            ModelObjectivePruneContext candidate =
                Access::make<ModelObjectivePruneContext>(*this, objective_dependencies(objective));
            ModelObjectiveReadContext incumbent =
                Access::make<ModelObjectiveReadContext>(*best, objective_dependencies(objective));
            objective.prune(candidate, incumbent);
            return;
        }
        case ModelDetail::ObjectiveKind::Float: {
#ifdef GECODE_HAS_FLOAT_VARS
            const FloatVar& incumbent = best->_objective->float_value;
            if (!incumbent.assigned())
                throw ModelInvalidState("ModelSpace::constrain: incumbent float objective is not assigned");
            // Cut on the endpoint v that compare ranks: a candidate must improve
            // on v by more than d = max(step, rel_step*|v|). The limit is the
            // nearest float beyond v - d, or v + d when maximizing. A bound
            // update leaves an assigned objective alone unless it fails, so an
            // assigned objective whose ranked endpoint is beyond the limit fails
            // here.
            const FloatVar& value = _objective->float_value;
            const FloatNum v = minimizing ? incumbent.max() : incumbent.min();
            const FloatNum step = _objective->float_step, rel_step = _objective->float_rel_step;
            if (minimizing) {
                const FloatNum limit = float_cut_below(step, rel_step, v);
                if (limit < Float::Limits::min || (value.assigned() && value.max() > limit))
                    fail();
                else
                    rel(*this, value, FRT_LQ, limit);
            } else {
                const FloatNum limit = -float_cut_below(step, rel_step, -v);
                if (limit > Float::Limits::max || (value.assigned() && value.min() < limit))
                    fail();
                else
                    rel(*this, value, FRT_GQ, limit);
            }
#endif
            return;
        }
        case ModelDetail::ObjectiveKind::Lexicographic: {
            const IntVarArray& components = _objective->components;
            const IntVarArray& incumbent_components = best->_objective->components;
            IntVarArgs current(components.size());
            IntArgs incumbent(components.size());
            for (int i = 0; i < components.size(); i++) {
                if (!incumbent_components[i].assigned())
                    throw ModelInvalidState("ModelSpace::constrain: incumbent lex objective is not assigned");
                current[i] = components[i];
                incumbent[i] = incumbent_components[i].val();
            }
            rel(*this, current, minimizing ? IRT_LT : IRT_GR, incumbent);
            return;
        }
        case ModelDetail::ObjectiveKind::Integer: {
            const IntVar& incumbent = best->_objective->value;
            if (!incumbent.assigned())
                throw ModelInvalidState("ModelSpace::constrain: incumbent objective is not assigned");
            rel(*this, _objective->value, minimizing ? IRT_LT : IRT_GR, incumbent.val());
            return;
        }
        }
        GECODE_NEVER;
    }

    SpaceComparison
    ModelSpace::compare(const Space& other0) const {
        const ModelSpace* other = down_cast<const ModelSpace*>(&other0);
        if (!same_objective(*other) || !declares_objective())
            throw ModelInvalidArgument(
                "ModelSpace::compare: objective declaration, family, direction, or dimension mismatch");
        const Sense sense = _runtime->objective_sense;
        const bool minimizing = sense == Sense::Minimize;
        switch (_runtime->objective_kind) {
        case ModelDetail::ObjectiveKind::None:
        case ModelDetail::ObjectiveKind::Pending:
            break;
        case ModelDetail::ObjectiveKind::Custom: {
            const ModelDetail::CustomObjective& objective = *_runtime->custom_objective;
            ModelObjectiveReadContext candidate =
                Access::make<ModelObjectiveReadContext>(*this, objective_dependencies(objective));
            ModelObjectiveReadContext incumbent =
                Access::make<ModelObjectiveReadContext>(*other, objective_dependencies(objective));
            return objective.compare(candidate, incumbent);
        }
        case ModelDetail::ObjectiveKind::Float: {
#ifdef GECODE_HAS_FLOAT_VARS
            const FloatVar& mine = _objective->float_value;
            const FloatVar& theirs = other->_objective->float_value;
            if (!mine.assigned() || !theirs.assigned())
                throw ModelInvalidState("ModelSpace::compare: float objective is not assigned");
            if (_objective->float_step != other->_objective->float_step ||
                _objective->float_rel_step != other->_objective->float_rel_step)
                throw ModelInvalidArgument("ModelSpace::compare: float objectives use different steps");
            // Rank the bound that constrain cuts on.
            return minimizing ? compare_float(mine.max(), theirs.max(), sense)
                              : compare_float(mine.min(), theirs.min(), sense);
#else
            break;
#endif
        }
        case ModelDetail::ObjectiveKind::Lexicographic: {
            const IntVarArray& mine = _objective->components;
            const IntVarArray& theirs = other->_objective->components;
            for (int i = 0; i < mine.size(); i++) {
                if (!mine[i].assigned() || !theirs[i].assigned())
                    throw ModelInvalidState("ModelSpace::compare: lex objective prefix is not assigned");
                const SpaceComparison order = compare_int(mine[i].val(), theirs[i].val(), sense);
                if (order != SpaceComparison::Equivalent)
                    return order;
            }
            return SpaceComparison::Equivalent;
        }
        case ModelDetail::ObjectiveKind::Integer: {
            const IntVar& mine = _objective->value;
            const IntVar& theirs = other->_objective->value;
            if (!mine.assigned() || !theirs.assigned())
                throw ModelInvalidState("ModelSpace::compare: objective is not assigned");
            return compare_int(mine.val(), theirs.val(), sense);
        }
        }
        GECODE_NEVER;
        return SpaceComparison::Equivalent;
    }

    void
    ModelSpace::hub(HubContext& hc) {
        // Compiled roots have no asset hook that could reinstall branchers.
        if (hc.engine() == MetaEngine::Portfolio)
            return;
        Space::hub(hc);
    }

    namespace {
        /**
         * Stops a completion search when the caller's stop object would stop
         * the caller's statistics plus the work of the completion search. The
         * failures of the completion search count only once it has ended, as a
         * restart cutoff could otherwise stop the same completion every time.
         */
        class CompletionStop : public Search::Stop {
            const Search::Statistics& caller;
            const Search::Options& options;

        public:
            CompletionStop(const Search::Statistics& caller0, const Search::Options& options0)
                : caller(caller0), options(options0) {}
            bool
            stop(const Search::Statistics& s, const Search::Options&) override {
                Search::Statistics total = caller;
                total += s;
                total.fail = caller.fail;
                return options.stop->stop(total, options);
            }
        };
    } // namespace

    SolutionCheck
    ModelSpace::check_solution(Search::Statistics& stat, const Search::Options& options) {
        if (!_completion)
            return SolutionCheck::Accept;
        const std::vector<ModelDetail::CompletionGroup>& groups = _completion->groups;
        bool assigned = true;
        for (std::size_t i = 0; i < groups.size(); i++)
            assigned = assigned && _completion_variables[i].assigned();
        if (assigned)
            return SolutionCheck::Accept;
        std::unique_ptr<ModelSpace> trial(clone());
        for (std::size_t i = 0; i < groups.size(); i++)
            trial->_completion_variables[i].branch(*trial, groups[i]);
        // A trial accepts its solved spaces without searching again.
        trial->_completion = nullptr;
        trial->_completion_variables = nullptr;
        CompletionStop stop(stat, options);
        Search::Options o = options;
        o.clone = false;
        o.threads = 1;
        o.stop = options.stop ? &stop : nullptr;
        o.tracer = nullptr;
        // A worker control attaches to one engine only, the outer one.
        o.worker_control = Search::WorkerControl();
        DFS<Space> engine(trial.get(), o);
        (void)trial.release();
        const std::unique_ptr<Space> solution(engine.next());
        stat += engine.statistics();
        if (solution)
            return SolutionCheck::Accept;
        return engine.end_reason() == Search::EndReason::Limit ? SolutionCheck::Stopped : SolutionCheck::Reject;
    }

    namespace ModelDetail {
        namespace {
            /// Add the completion group \a group over \a variables to \a home.
            void
            add_completion_group(ModelSpace& home, CompletionGroup group, const CompletionVariables& variables) {
                std::shared_ptr<const CompletionGroups>& stored = Access::completion(home);
                CompletionVariables*& stored_variables = Access::completion_variables(home);
                auto groups =
                    stored ? std::make_shared<CompletionGroups>(*stored) : std::make_shared<CompletionGroups>();
                const std::size_t count = groups->groups.size();
                groups->groups.push_back(std::move(group));
                stored_variables =
                    count == 0 ? home.alloc<CompletionVariables>(1)
                               : home.realloc<CompletionVariables>(stored_variables, static_cast<unsigned long>(count),
                                                                   static_cast<unsigned long>(count + 1));
                stored_variables[count] = variables;
                stored = std::move(groups);
            }
        } // namespace

        void
        add_completion(ModelSpace& home, const IntVarArgs& ints, const BoolVarArgs& bools,
                       const TieBreak<IntVarBranch>& int_variables, const IntValBranch& int_values,
                       const BoolVarBranch& bool_variables, const BoolValBranch& bool_values) {
            CompletionGroup group;
            group.int_variables = int_variables;
            group.int_values = int_values;
            group.bool_variables = bool_variables;
            group.bool_values = bool_values;
            CompletionVariables variables;
            variables.ints = IntVarArray(home, ints);
            variables.bools = BoolVarArray(home, bools);
            add_completion_group(home, std::move(group), variables);
        }

#ifdef GECODE_HAS_SET_VARS
        void
        add_completion(ModelSpace& home, const SetVarArgs& sets, const TieBreak<SetVarBranch>& variables,
                       const SetValBranch& values) {
            CompletionGroup group;
            group.set_variables = variables;
            group.set_values = values;
            CompletionVariables group_variables;
            group_variables.sets = SetVarArray(home, sets);
            add_completion_group(home, std::move(group), group_variables);
        }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
        void
        add_completion(ModelSpace& home, const FloatVarArgs& floats, const TieBreak<FloatVarBranch>& variables,
                       const FloatValBranch& values) {
            CompletionGroup group;
            group.float_variables = variables;
            group.float_values = values;
            CompletionVariables group_variables;
            group_variables.floats = FloatVarArray(home, floats);
            add_completion_group(home, std::move(group), group_variables);
        }
#endif

        void
        require_assigned_objective(const ModelSpace& space, const char* function) {
            const ObjectiveState* objective = Access::objective(space);
            bool assigned = true;
            switch (Access::runtime(space)->objective_kind) {
            case ObjectiveKind::Integer:
                assigned = objective->value.assigned();
                break;
            case ObjectiveKind::Lexicographic:
                for (const IntVar& component : objective->components)
                    assigned = assigned && component.assigned();
                break;
            case ObjectiveKind::Float:
#ifdef GECODE_HAS_FLOAT_VARS
                assigned = objective->float_value.assigned();
#endif
                break;
            case ObjectiveKind::None:
            case ObjectiveKind::Pending:
            case ObjectiveKind::Custom:
                break;
            }
            if (!assigned)
                throw ModelInvalidState(std::string(function) + ": a solution leaves the objective unassigned");
        }
    } // namespace ModelDetail

    namespace {
        /// Return the scalar integer objective of \a space, or throw for \a function.
        int
        scalar_objective(const ModelSpace& space, const char* function) {
            if (Access::runtime(space)->objective_kind != ModelDetail::ObjectiveKind::Integer)
                throw ModelInvalidState(std::string(function) + ": no scalar integer objective");
            const IntVar& objective = Access::objective(space)->value;
            if (!objective.assigned())
                throw ModelInvalidState(std::string(function) + ": objective is not assigned");
            return objective.val();
        }

        /// Return the lexicographic objective of \a space, or throw for \a function.
        std::vector<int>
        lex_objective(const ModelSpace& space, const char* function) {
            if (Access::runtime(space)->objective_kind != ModelDetail::ObjectiveKind::Lexicographic)
                throw ModelInvalidState(std::string(function) + ": no lexicographic objective");
            const IntVarArray& components = Access::objective(space)->components;
            std::vector<int> values;
            values.reserve(static_cast<std::size_t>(components.size()));
            for (const IntVar& component : components) {
                if (!component.assigned())
                    throw ModelInvalidState(std::string(function) + ": objective component is not assigned");
                values.push_back(component.val());
            }
            return values;
        }

#ifdef GECODE_HAS_FLOAT_VARS
        /// Return the float objective of \a space, or throw for \a function.
        FloatVal
        float_objective(const ModelSpace& space, const char* function) {
            if (Access::runtime(space)->objective_kind != ModelDetail::ObjectiveKind::Float ||
                !Access::objective(space)->float_value.assigned())
                throw ModelInvalidState(std::string(function) + ": objective is not assigned");
            return Access::objective(space)->float_value.val();
        }
#endif
    } // namespace

    int
    ModelSpace::objective_value() const {
        return scalar_objective(*this, "ModelSpace::objective_value");
    }

    std::vector<int>
    ModelSpace::lex_objective_values() const {
        return lex_objective(*this, "ModelSpace::lex_objective_values");
    }

    namespace {
        /// Return the index of \a variable among the retained variables of
        /// \a space, or nothing for a handle the space cannot read.
        template <class Ref>
        std::optional<std::uint32_t>
        locate(const ModelSpace& space, Ref variable) noexcept {
            using Family = VariableFamily<Ref>;
            const auto& handles = Access::runtime(space)->handles;
            if (!variable.valid() || !handles || !ModelDetail::issued(handles->origins, Family::type, variable.id()))
                return std::nullopt;
            const auto& variables = family_variables<Family>(space);
            const ModelDetail::Pool<std::uint32_t>* retained = retained_positions<Family>(space);
            const std::uint32_t local = lowered_index<Family>(*handles, handle_index(variable.id()));
            if (local >= (retained ? retained->size() : static_cast<std::size_t>(variables.size())))
                return std::nullopt;
            const std::uint32_t position = retained_index(retained, local);
            if (position >= static_cast<std::uint32_t>(variables.size()))
                return std::nullopt;
            return position;
        }

        /// Throw the rejection of an unusable handle of family \a Ref for \a function.
        template <class Ref>
        [[noreturn]] void
        reject_handle(const char* function, const std::string& selection) {
            throw ModelInvalidHandle(std::string(function) + ": invalid " + VariableFamily<Ref>::noun + " handle" +
                                     selection);
        }

        /// Return the selection suffix of diagnostics about position \a i.
        std::string
        at_position(std::size_t i) {
            return " at selected position " + std::to_string(i);
        }

        /// Return the variable of \a variable in \a space, or throw for \a function.
        template <class Ref>
        VariableFamily<Ref>::Var
        retained_var(const ModelSpace& space, Ref variable, const char* function) {
            const std::optional<std::uint32_t> position = locate(space, variable);
            if (!position)
                reject_handle<Ref>(function, "");
            return family_variables<VariableFamily<Ref>>(space)[static_cast<int>(*position)];
        }

        /// Return the variables of \a variables in \a space, in order.
        template <class Ref>
        VariableFamily<Ref>::VarArgs
        retained_vars(const ModelSpace& space, const ArgArray<Ref>& variables) {
            typename VariableFamily<Ref>::VarArgs result(variables.size());
            for (int i = 0; i < variables.size(); i++) {
                const std::optional<std::uint32_t> position = locate(space, variables[i]);
                if (!position)
                    reject_handle<Ref>("ModelSpace::var", at_position(static_cast<std::size_t>(i)));
                result[i] = family_variables<VariableFamily<Ref>>(space)[static_cast<int>(*position)];
            }
            return result;
        }

        /// Return the value of \a variable at selected position \a i, or throw for \a function.
        template <class Ref>
        VariableFamily<Ref>::Value
        selected_value(const typename VariableFamily<Ref>::Var& variable, std::size_t i, const char* function) {
            using Family = VariableFamily<Ref>;
            if (!variable.assigned())
                throw ModelInvalidState(std::string(function) + ": " + Family::noun + " variable" + at_position(i) +
                                        " is not assigned");
            return Family::value(variable);
        }

        /// Return the value of \a variable in \a space, or throw for \a function.
        template <class Ref>
        VariableFamily<Ref>::Value
        assigned_value(const ModelSpace& space, Ref variable, const char* function) {
            using Family = VariableFamily<Ref>;
            const typename Family::Var x = retained_var(space, variable, function);
            if (!x.assigned())
                throw ModelInvalidState(std::string(function) + ": " + Family::noun + " variable is not assigned");
            return Family::value(x);
        }

        /// Copy the assigned values of authored \a variables in \a space, or throw for \a function.
        template <class Ref>
        std::vector<typename VariableFamily<Ref>::Value>
        read_values(const ModelSpace& space, const ArgArray<Ref>& variables, const char* function) {
            using Family = VariableFamily<Ref>;
            std::vector<typename Family::Value> result;
            result.reserve(static_cast<std::size_t>(variables.size()));
            for (int i = 0; i < variables.size(); i++) {
                const std::size_t selected = static_cast<std::size_t>(i);
                const std::optional<std::uint32_t> position = locate(space, variables[i]);
                if (!position)
                    reject_handle<Ref>(function, at_position(selected));
                result.push_back(selected_value<Ref>(family_variables<Family>(space)[static_cast<int>(*position)],
                                                     selected, function));
            }
            return result;
        }

        /// Throw unless \a group is a readable compiled group of \a space.
        template <class Ref>
        void
        require_readable_group(const ModelSpace& space, const ModelVariableGroup& group) {
            using Family = VariableFamily<Ref>;
            const std::string reader(Family::reader);
            const std::string noun(Family::noun);
            if (group.type != Family::type)
                throw ModelInvalidArgument(reader + ": group is not " + Family::article + " " + noun + " group");
            const ModelDetail::Pool<std::uint32_t>* retained = retained_positions<Family>(space);
            const std::size_t lowered_count =
                retained ? retained->size() : static_cast<std::size_t>(family_variables<Family>(space).size());
            for (std::size_t i = 0; i < group.variables.size(); i++)
                if (group.variables[i] >= lowered_count)
                    throw ModelOutOfRange(std::string(reader)
                                              .append(": ")
                                              .append(noun)
                                              .append(" group variable")
                                              .append(at_position(i))
                                              .append(" is out of range"));
            const auto& handles = Access::runtime(space)->handles;
            constexpr std::size_t family = ModelDetail::family_index(Family::type);
            const std::string uncompiled = reader + ": group is not a compiled " + noun + " group";
            if (!handles || Access::readback_owner(group).get() != handles.get() ||
                Access::readback_index(group) >= handles->groups[family].size())
                throw ModelInvalidArgument(uncompiled);
            const auto& authorized = handles->groups[family][Access::readback_index(group)];
            if (authorized.group.name != group.name || authorized.group.source != group.source ||
                authorized.group.variables != group.variables)
                throw ModelInvalidArgument(uncompiled);
            if (!authorized.readable)
                throw ModelInvalidArgument(reader + ": " + noun + " group contains an unretained auxiliary");
        }

        /// Copy the assigned values of the compiled \a group in \a space.
        template <class Ref>
        std::vector<typename VariableFamily<Ref>::Value>
        read_group_values(const ModelSpace& space, const ModelVariableGroup& group) {
            using Family = VariableFamily<Ref>;
            require_readable_group<Ref>(space, group);
            const auto& variables = family_variables<Family>(space);
            std::vector<typename Family::Value> result;
            result.reserve(group.variables.size());
            for (std::size_t i = 0; i < group.variables.size(); i++) {
                const std::uint32_t index = retained_index(retained_positions<Family>(space), group.variables[i]);
                if (index >= static_cast<std::uint32_t>(variables.size()))
                    throw ModelInvalidHandle(std::string(Family::reader) + ": " + Family::noun + " group variable" +
                                             at_position(i) + " is not retained");
                result.push_back(selected_value<Ref>(variables[static_cast<int>(index)], i, Family::reader));
            }
            return result;
        }
    } // namespace

    IntVar
    ModelSpace::var(IntRef x) const {
        return retained_var(*this, x, "ModelSpace::var");
    }

    BoolVar
    ModelSpace::var(BoolRef x) const {
        return retained_var(*this, x, "ModelSpace::var");
    }

    OpenIntVarList
    ModelSpace::var(OpenIntRefList x) const {
        return open_list(*this, x, "ModelSpace::var");
    }

    OpenBoolVarList
    ModelSpace::var(OpenBoolRefList x) const {
        return open_list(*this, x, "ModelSpace::var");
    }

    IntVarArgs
    ModelSpace::var(const Model::IntRefArgs& x) const {
        return retained_vars(*this, x);
    }

    BoolVarArgs
    ModelSpace::var(const Model::BoolRefArgs& x) const {
        return retained_vars(*this, x);
    }

    namespace {
        /// Return the object of declaration \a handle in \a objects.
        template <class Object>
        const Object&
        declared_object(const ModelDetail::BranchObjects* objects, ModelBranchObject<Object> handle) {
            const std::uint32_t record = ModelDetail::Access::record(handle);
            if (objects && record < objects->entries.size()) {
                const ModelDetail::BranchObjects::Entry& entry = objects->entries[record];
                const Object* object = std::get_if<Object>(&entry.object);
                if (entry.origin == ModelDetail::Access::origin(handle) && handle.valid() && object)
                    return *object;
            }
            throw ModelInvalidHandle("ModelSpace::object: invalid or unrelated declaration handle");
        }
    } // namespace

    const IntAFC&
    ModelSpace::object(ModelIntAFC handle) const {
        return declared_object(_branch_objects.get(), handle);
    }

    const BoolAFC&
    ModelSpace::object(ModelBoolAFC handle) const {
        return declared_object(_branch_objects.get(), handle);
    }

    const IntAction&
    ModelSpace::object(ModelIntAction handle) const {
        return declared_object(_branch_objects.get(), handle);
    }

    const BoolAction&
    ModelSpace::object(ModelBoolAction handle) const {
        return declared_object(_branch_objects.get(), handle);
    }

    const IntCHB&
    ModelSpace::object(ModelIntCHB handle) const {
        return declared_object(_branch_objects.get(), handle);
    }

    const BoolCHB&
    ModelSpace::object(ModelBoolCHB handle) const {
        return declared_object(_branch_objects.get(), handle);
    }

    namespace {
        /// Return the merit of \a x at position \a i that \a m reads in \a home.
        template <class Var>
        double
        declared_merit(const ModelDetail::DeclaredMerit& m, const Space& home, Var x, int i) {
            using ModelDetail::BranchObjectKind;
            const ModelSpace& space = down_cast<const ModelSpace&>(home);
            double merit = 0.0;
            switch (m.kind) {
            case BranchObjectKind::IntAFC:
                (void)space.object(Access::make<ModelIntAFC>(m.origin, m.record));
                merit = x.afc();
                break;
            case BranchObjectKind::BoolAFC:
                (void)space.object(Access::make<ModelBoolAFC>(m.origin, m.record));
                merit = x.afc();
                break;
            case BranchObjectKind::IntAction:
                merit = space.object(Access::make<ModelIntAction>(m.origin, m.record))[i];
                break;
            case BranchObjectKind::BoolAction:
                merit = space.object(Access::make<ModelBoolAction>(m.origin, m.record))[i];
                break;
            case BranchObjectKind::IntCHB:
                merit = space.object(Access::make<ModelIntCHB>(m.origin, m.record))[i];
                break;
            case BranchObjectKind::BoolCHB:
                merit = space.object(Access::make<ModelBoolCHB>(m.origin, m.record))[i];
                break;
            }
            return m.by_size ? merit / static_cast<double>(x.size()) : merit;
        }
    } // namespace

    double
    ModelDetail::DeclaredMerit::operator()(const Space& home, IntVar x, int i) const {
        return declared_merit(*this, home, x, i);
    }

    double
    ModelDetail::DeclaredMerit::operator()(const Space& home, BoolVar x, int i) const {
        return declared_merit(*this, home, x, i);
    }

    namespace {
        /// Return the integer merit that reads declaration \a h.
        template <class Object>
        IntBranchMerit
        declared_int_merit(ModelBranchObject<Object> h, bool by_size) {
            return ModelDetail::DeclaredMerit::make(h, by_size);
        }

        /// Return the Boolean merit that reads declaration \a h.
        template <class Object>
        BoolBranchMerit
        declared_bool_merit(ModelBranchObject<Object> h, bool by_size) {
            return ModelDetail::DeclaredMerit::make(h, by_size);
        }
    } // namespace

    IntVarBranch
    INT_VAR_AFC_MIN(ModelIntAFC h, BranchTbl tbl) {
        return INT_VAR_MERIT_MIN(declared_int_merit(h, false), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_AFC_MAX(ModelIntAFC h, BranchTbl tbl) {
        return INT_VAR_MERIT_MAX(declared_int_merit(h, false), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_AFC_SIZE_MIN(ModelIntAFC h, BranchTbl tbl) {
        return INT_VAR_MERIT_MIN(declared_int_merit(h, true), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_AFC_SIZE_MAX(ModelIntAFC h, BranchTbl tbl) {
        return INT_VAR_MERIT_MAX(declared_int_merit(h, true), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_ACTION_MIN(ModelIntAction h, BranchTbl tbl) {
        return INT_VAR_MERIT_MIN(declared_int_merit(h, false), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_ACTION_MAX(ModelIntAction h, BranchTbl tbl) {
        return INT_VAR_MERIT_MAX(declared_int_merit(h, false), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_ACTION_SIZE_MIN(ModelIntAction h, BranchTbl tbl) {
        return INT_VAR_MERIT_MIN(declared_int_merit(h, true), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_ACTION_SIZE_MAX(ModelIntAction h, BranchTbl tbl) {
        return INT_VAR_MERIT_MAX(declared_int_merit(h, true), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_CHB_MIN(ModelIntCHB h, BranchTbl tbl) {
        return INT_VAR_MERIT_MIN(declared_int_merit(h, false), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_CHB_MAX(ModelIntCHB h, BranchTbl tbl) {
        return INT_VAR_MERIT_MAX(declared_int_merit(h, false), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_CHB_SIZE_MIN(ModelIntCHB h, BranchTbl tbl) {
        return INT_VAR_MERIT_MIN(declared_int_merit(h, true), std::move(tbl));
    }

    IntVarBranch
    INT_VAR_CHB_SIZE_MAX(ModelIntCHB h, BranchTbl tbl) {
        return INT_VAR_MERIT_MAX(declared_int_merit(h, true), std::move(tbl));
    }

    BoolVarBranch
    BOOL_VAR_AFC_MIN(ModelBoolAFC h, BranchTbl tbl) {
        return BOOL_VAR_MERIT_MIN(declared_bool_merit(h, false), std::move(tbl));
    }

    BoolVarBranch
    BOOL_VAR_AFC_MAX(ModelBoolAFC h, BranchTbl tbl) {
        return BOOL_VAR_MERIT_MAX(declared_bool_merit(h, false), std::move(tbl));
    }

    BoolVarBranch
    BOOL_VAR_ACTION_MIN(ModelBoolAction h, BranchTbl tbl) {
        return BOOL_VAR_MERIT_MIN(declared_bool_merit(h, false), std::move(tbl));
    }

    BoolVarBranch
    BOOL_VAR_ACTION_MAX(ModelBoolAction h, BranchTbl tbl) {
        return BOOL_VAR_MERIT_MAX(declared_bool_merit(h, false), std::move(tbl));
    }

    BoolVarBranch
    BOOL_VAR_CHB_MIN(ModelBoolCHB h, BranchTbl tbl) {
        return BOOL_VAR_MERIT_MIN(declared_bool_merit(h, false), std::move(tbl));
    }

    BoolVarBranch
    BOOL_VAR_CHB_MAX(ModelBoolCHB h, BranchTbl tbl) {
        return BOOL_VAR_MERIT_MAX(declared_bool_merit(h, false), std::move(tbl));
    }

    IntVarArgs
    ModelSpace::restart_relaxation() const {
        assert(_retained_only);
        const ModelDetail::Pool<std::uint32_t>& positions = _runtime->relaxation;
        const IntVarArray& ints = family_variables<ModelDetail::IntFamily>(*this);
        IntVarArgs variables(static_cast<int>(positions.size()));
        for (std::size_t i = 0; i < positions.size(); i++)
            variables[static_cast<int>(i)] = ints[static_cast<int>(positions[i])];
        return variables;
    }

    std::vector<int>
    ModelSpace::values(const Model::IntRefArgs& x) const {
        return read_values(*this, x, "ModelSpace::values");
    }

    std::vector<int>
    ModelSpace::int_values(const ModelVariableGroup& group) const {
        return read_group_values<IntRef>(*this, group);
    }

    std::vector<unsigned char>
    ModelSpace::values(const Model::BoolRefArgs& x) const {
        return read_values(*this, x, "ModelSpace::values");
    }

    std::vector<unsigned char>
    ModelSpace::bool_values(const ModelVariableGroup& group) const {
        return read_group_values<BoolRef>(*this, group);
    }

#ifdef GECODE_HAS_FLOAT_VARS
    FloatVar
    ModelSpace::var(FloatRef x) const {
        return retained_var(*this, x, "ModelSpace::var");
    }

    FloatVarArgs
    ModelSpace::var(const Model::FloatRefArgs& x) const {
        return retained_vars(*this, x);
    }

    std::vector<FloatVal>
    ModelSpace::values(const Model::FloatRefArgs& x) const {
        return read_values(*this, x, "ModelSpace::values");
    }

    std::vector<FloatVal>
    ModelSpace::float_values(const ModelVariableGroup& group) const {
        return read_group_values<FloatRef>(*this, group);
    }

    FloatVal
    ModelSpace::float_objective_value() const {
        return float_objective(*this, "ModelSpace::float_objective_value");
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    SetVar
    ModelSpace::var(SetRef x) const {
        return retained_var(*this, x, "ModelSpace::var");
    }

    SetVarArgs
    ModelSpace::var(const Model::SetRefArgs& x) const {
        return retained_vars(*this, x);
    }

    std::vector<IntSet>
    ModelSpace::values(const Model::SetRefArgs& x) const {
        return read_values(*this, x, "ModelSpace::values");
    }

    std::vector<IntSet>
    ModelSpace::set_values(const ModelVariableGroup& group) const {
        return read_group_values<SetRef>(*this, group);
    }
#endif

    int
    ModelSolution::value(IntRef x) const {
        return assigned_value(*_space, x, "ModelSolution::value");
    }

    bool
    ModelSolution::value(BoolRef x) const {
        return assigned_value(*_space, x, "ModelSolution::value") != 0;
    }

    std::vector<int>
    ModelSolution::values(const Model::IntRefArgs& x) const {
        return read_values(*_space, x, "ModelSolution::values");
    }

    std::vector<unsigned char>
    ModelSolution::values(const Model::BoolRefArgs& x) const {
        return read_values(*_space, x, "ModelSolution::values");
    }

    int
    ModelSolution::objective_value() const {
        return scalar_objective(*_space, "ModelSolution::objective_value");
    }

    std::vector<int>
    ModelSolution::lex_objective_values() const {
        return lex_objective(*_space, "ModelSolution::lex_objective_values");
    }

#ifdef GECODE_HAS_FLOAT_VARS
    FloatVal
    ModelSolution::value(FloatRef x) const {
        return assigned_value(*_space, x, "ModelSolution::value");
    }

    std::vector<FloatVal>
    ModelSolution::values(const Model::FloatRefArgs& x) const {
        return read_values(*_space, x, "ModelSolution::values");
    }

    FloatVal
    ModelSolution::float_objective_value() const {
        return float_objective(*_space, "ModelSolution::float_objective_value");
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    IntSet
    ModelSolution::value(SetRef x) const {
        return assigned_value(*_space, x, "ModelSolution::value");
    }

    std::vector<IntSet>
    ModelSolution::values(const Model::SetRefArgs& x) const {
        return read_values(*_space, x, "ModelSolution::values");
    }
#endif

} // namespace Gecode

// STATISTICS: model-any
