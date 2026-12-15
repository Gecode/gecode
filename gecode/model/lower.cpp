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
#include <gecode/model/lowering-internal.hpp>
#include <gecode/model/runtime-internal.hpp>

#include <cassert>
#include <limits>
#include <type_traits>
#include <utility>

namespace Gecode::ModelDetail { namespace {
    void lower_operation(Lowering& lowering, const Operation& operation);
    void post_branch_plan(Lowering& lowering, const ConfiguredBranchPlan& plan);
    void complete_graph_witnesses(Lowering& lowering);
}} // namespace Gecode::ModelDetail

namespace Gecode {

    void
    ModelSpace::lower_store(const ModelDetail::CompiledStore& s, const ModelDetail::ConfiguredBranchPlan* plan) {
        // Custom contexts resolve dependencies among all compiled variables.
        assert(!_retained_only);
        const Rnd* shared_random = nullptr;
        if (s.branch_states && s.branch_states->shared_random)
            shared_random = &*s.branch_states->shared_random;
        ModelDetail::Lowering lowering(*this, s, shared_random);
        // The plan replaces every recorded integer and Boolean branching and
        // takes the position of the first one. Open-list branchings stay.
        bool plan_posted = false;
        for (const ModelDetail::Operation& operation : s.operations) {
            const bool replaced = plan && (operation.kind == ModelDetail::OperationKind::IntBranch ||
                                           operation.kind == ModelDetail::OperationKind::BoolBranch);
            if (!replaced) {
                ModelDetail::lower_operation(lowering, operation);
                // Later post callbacks may read the declared objects.
                if (!_branch_objects && lowering.branch_objects)
                    _branch_objects = lowering.branch_objects;
            } else if (!plan_posted) {
                ModelDetail::post_branch_plan(lowering, *plan);
                plan_posted = true;
            }
        }
        if (plan && !plan_posted)
            ModelDetail::post_branch_plan(lowering, *plan);
        ModelDetail::complete_graph_witnesses(lowering);
        // Branch filters may read the branch objects during root propagation.
        _branch_objects = std::move(lowering.branch_objects);
        if (lowering.has_root_only && Space::status() != SS_FAILED)
            lowering.root_only.kill(*this);
    }

} // namespace Gecode

namespace Gecode::ModelDetail {

    // Branch recorders store the state that a selector needs, and passes
    // cannot edit branchings.
    IntAssign
    decode_int_assign(unsigned char selection) {
        switch (static_cast<IntAssign::Select>(value_code(selection))) {
        case IntAssign::SEL_MIN:
            return INT_ASSIGN_MIN();
        case IntAssign::SEL_MED:
            return INT_ASSIGN_MED();
        case IntAssign::SEL_MAX:
            return INT_ASSIGN_MAX();
        default:
            GECODE_NEVER;
            return INT_ASSIGN_MIN();
        }
    }

    namespace {

        template <class Var>
        void lower_branch(Lowering& lowering, std::uint32_t index);
        void lower_custom_propagator(Lowering& lowering, std::uint32_t index);
        void lower_custom_brancher(Lowering& lowering, std::uint32_t index);
        void lower_branch_object(Lowering& lowering, std::uint32_t index);
        void lower_trace(Lowering& lowering, std::uint32_t index);
        void lower_open_int_list(Lowering& lowering, std::uint32_t index);

        /// Post \a operation through the lowering function of its kind. Kinds
        /// that legalization rewrites never get here: pass readiness rejects a
        /// user pass that leaves one behind.
        void
        lower_operation(Lowering& lowering, const Operation& operation) {
            const std::uint32_t index = operation.index;
            switch (operation.kind) {
            case OperationKind::Linear:
                lower_linear(lowering, index);
                break;
            case OperationKind::Reified:
                lower_reified(lowering, index);
                break;
            case OperationKind::IntArithmetic:
                lower_int_arithmetic(lowering, index);
                break;
            case OperationKind::IntIte:
                lower_int_ite(lowering, index);
                break;
            case OperationKind::IntFactor:
                lower_int_factor(lowering, index);
                break;
            case OperationKind::Channel:
                lower_channel(lowering, index);
                break;
            case OperationKind::ArrayChannel:
                lower_array_channel(lowering, index);
                break;
            case OperationKind::Distinct:
                lower_distinct(lowering, index);
                break;
            case OperationKind::IntGlobal:
                lower_int_global(lowering, index);
                break;
            case OperationKind::CountGlobal:
                lower_count_global(lowering, index);
                break;
            case OperationKind::Order:
                lower_order(lowering, index);
                break;
            case OperationKind::Extrema:
                lower_extrema(lowering, index);
                break;
            case OperationKind::Distance:
                lower_distance(lowering, index);
                break;
            case OperationKind::BoolLinear:
                lower_bool_linear(lowering, index);
                break;
            case OperationKind::BoolRelation:
                lower_bool_relation(lowering, index);
                break;
            case OperationKind::BoolConnective:
                lower_bool_connective(lowering, index);
                break;
            case OperationKind::BoolAggregate:
                lower_bool_aggregate(lowering, index);
                break;
            case OperationKind::Clause:
                lower_clause(lowering, index);
                break;
            case OperationKind::Element:
                lower_element(lowering, index);
                break;
            case OperationKind::Element2D:
                lower_element2d(lowering, index);
                break;
            case OperationKind::Table:
                lower_table(lowering, index);
                break;
            case OperationKind::Extensional:
                lower_extensional(lowering, index);
                break;
            case OperationKind::CostRegular:
                lower_cost_regular(lowering, index);
                break;
            case OperationKind::CumulativeScheduling:
                lower_cumulative_scheduling(lowering, index);
                break;
            case OperationKind::UnaryScheduling:
                lower_unary_scheduling(lowering, index);
                break;
            case OperationKind::Packing:
                lower_packing(lowering, index);
                break;
            case OperationKind::PackingAssign:
                lower_packing_assign(lowering, index);
                break;
            case OperationKind::IntBranch:
                lower_branch<IntVar>(lowering, index);
                break;
            case OperationKind::BoolBranch:
                lower_branch<BoolVar>(lowering, index);
                break;
            case OperationKind::CustomPropagator:
                lower_custom_propagator(lowering, index);
                break;
            case OperationKind::CustomBrancher:
                lower_custom_brancher(lowering, index);
                break;
            case OperationKind::BranchObject:
                lower_branch_object(lowering, index);
                break;
            case OperationKind::Trace:
                lower_trace(lowering, index);
                break;
            case OperationKind::OpenIntList:
                lower_open_int_list(lowering, index);
                break;
#ifdef GECODE_HAS_FLOAT_VARS
            case OperationKind::FloatChannel:
                lower_float_channel(lowering, index);
                break;
            case OperationKind::FloatRelation:
                lower_float_relation(lowering, index);
                break;
            case OperationKind::FloatLinear:
                lower_float_linear(lowering, index);
                break;
            case OperationKind::FloatArithmetic:
                lower_float_arithmetic(lowering, index);
                break;
            case OperationKind::FloatArray:
                lower_float_array(lowering, index);
                break;
            case OperationKind::FloatOrder:
                lower_float_order(lowering, index);
                break;
            case OperationKind::FloatBranch:
                lower_float_branch(lowering, index);
                break;
#endif
#ifdef GECODE_HAS_SET_VARS
            case OperationKind::Set:
                lower_set(lowering, index);
                break;
            case OperationKind::SetArray:
                lower_set_array(lowering, index);
                break;
            case OperationKind::SetChannel:
                lower_set_channel(lowering, index);
                break;
            case OperationKind::SetBranch:
                lower_set_branch(lowering, index);
                break;
#endif
            case OperationKind::IntExpression:
            case OperationKind::BoolExpression:
            case OperationKind::Symmetry:
            case OperationKind::SpanScheduling:
            case OperationKind::ArrayUpdate:
            case OperationKind::RawBoolClause:
            case OperationKind::Bool2Int:
            case OperationKind::Regular:
            case OperationKind::RegularNfa:
            case OperationKind::RawCostRegular:
            case OperationKind::NetworkFlow:
            case OperationKind::Reachability:
            case OperationKind::Tree:
            case OperationKind::WeightedTree:
            case OperationKind::Path:
            case OperationKind::Steiner:
#ifdef GECODE_HAS_FLOAT_VARS
            case OperationKind::FloatExpression:
            case OperationKind::FloatPiecewise:
            case OperationKind::FloatConditional:
            case OperationKind::FloatNeural:
#endif
#ifdef GECODE_HAS_SET_VARS
            case OperationKind::SetExpression:
            case OperationKind::SetGlobal:
#endif
            case OperationKind::End:
                GECODE_NEVER;
            }
        }

        /// Post the native branching of \a branch_record on \a list.
        template <class List, class Var, class VarBranch, class ValBranch>
        void
        lower_open_list_branch(Lowering& lowering, const List& list, const OpenListBranch<Var>& branch_record) {
            static const BranchFunctions<Var> none;
            const BranchFunctions<Var>& functions = branch_record.functions ? *branch_record.functions : none;
            BranchStateCursor states(lowering.store.branch_states.get(), branch_record.state_index, lowering.random);
            const TieBreak<VarBranch> selectors = decode_var_branch<VarBranch>(
                branch_record.variable_selections, branch_record.variable_count, states, functions);
            const auto select = static_cast<ValBranch::Select>(branch_record.value_selection);
            BranchStateKind state;
            if constexpr (std::is_same_v<Var, BoolVar>)
                state = bool_value_state(branch_record.value_selection);
            else
                state = int_value_state(branch_record.value_selection);
            const ValBranch values = decode_value_selector<ValBranch>(select, state, states, functions);
            branch(lowering.home, list, selectors, values, functions.filter, functions.print);
        }

        /// Return the variable of the authored integer \a index.
        IntVar
        authored_int(const Lowering& lowering, std::uint32_t index) {
            const auto& runtime = Access::runtime(lowering.home);
            const std::uint32_t local =
                runtime && runtime->handles ? lowered_index<IntFamily>(*runtime->handles, index) : index;
            assert(std::cmp_less(local, lowering.ints.size()));
            return lowering.ints[static_cast<int>(local)];
        }

        /// Return the variable of the authored Boolean \a index.
        BoolVar
        authored_bool(const Lowering& lowering, std::uint32_t index) {
            const auto& runtime = Access::runtime(lowering.home);
            const std::uint32_t local =
                runtime && runtime->handles ? lowered_index<BoolFamily>(*runtime->handles, index) : index;
            assert(std::cmp_less(local, lowering.bools.size()));
            return lowering.bools[static_cast<int>(local)];
        }

        /// Make a solution need an assignment of the graph witnesses, which
        /// no branching of the model has to cover.
        void
        complete_graph_witnesses(Lowering& lowering) {
            if (!lowering.store.custom)
                return;
            const CustomStore& custom = *lowering.store.custom;
            const CustomRecord& witnesses = custom.graph_witnesses;
            if (witnesses.int_count == 0 && witnesses.bool_count == 0)
                return;
            IntVarArgs ints(static_cast<int>(witnesses.int_count));
            for (int i = 0; i < ints.size(); i++)
                ints[i] = authored_int(lowering, custom.int_dependencies[witnesses.int_first + i]);
            BoolVarArgs bools(static_cast<int>(witnesses.bool_count));
            for (int i = 0; i < bools.size(); i++)
                bools[i] = authored_bool(lowering, custom.bool_dependencies[witnesses.bool_first + i]);
            add_completion(lowering.home, ints, bools, INT_VAR_NONE(), INT_VAL_MIN(), BOOL_VAR_NONE(), BOOL_VAL_MIN());
        }

        /// Post the open Boolean-list operation \a record.
        void
        lower_open_bool_list(Lowering& lowering, const OpenListRecord& record) {
            const OpenListStore& lists = *lowering.store.open_lists;
            const OpenBoolVarList list = Access::open_bool_lists(lowering.home)[record.list];
            switch (record.use) {
            case ModelOpenIntListUse::Extensional:
                extensional(lowering.home, list, lists.automata[record.payload], static_cast<IntPropLevel>(record.ipl));
                return;
            case ModelOpenIntListUse::Branch:
                lower_open_list_branch<OpenBoolVarList, BoolVar, BoolVarBranch, BoolValBranch>(
                    lowering, list, lists.bool_branches[record.payload]);
                return;
            default:
                break;
            }
            GECODE_NEVER;
        }

        /// Post the open-list operation \a index on the lists of the space.
        void
        lower_open_int_list(Lowering& lowering, std::uint32_t index) {
            ModelSpace& home = lowering.home;
            const OpenListStore& lists = *lowering.store.open_lists;
            const OpenListRecord& record = lists.records[index];
            if (record.type == ModelVariableType::Boolean) {
                lower_open_bool_list(lowering, record);
                return;
            }
            const OpenIntVarList list = Access::open_int_lists(home)[record.list];
            const auto ipl = static_cast<IntPropLevel>(record.ipl);
            switch (record.use) {
            case ModelOpenIntListUse::Distinct:
                distinct(home, list, ipl);
                return;
            case ModelOpenIntListUse::Extensional:
                extensional(home, list, lists.automata[record.payload], ipl);
                return;
            case ModelOpenIntListUse::Branch:
                lower_open_list_branch<OpenIntVarList, IntVar, IntVarBranch, IntValBranch>(
                    lowering, list, lists.branches[record.payload]);
                return;
            case ModelOpenIntListUse::Rel:
                rel(home, list, static_cast<IntRelType>(record.payload), ipl);
                return;
            case ModelOpenIntListUse::Precede:
                precede(home, list, lists.precedences[record.payload], ipl);
                return;
            case ModelOpenIntListUse::Sequence: {
                const OpenListSequence& sequence_record = lists.sequences[record.payload];
                const OpenListWindow& w = sequence_record.window;
                sequence(home, list, sequence_record.values, w.width, w.lower, w.upper, ipl);
                return;
            }
            case ModelOpenIntListUse::SlidingSum: {
                const OpenListWindow& w = lists.sliding_sums[record.payload];
                sliding_sum(home, list, w.width, w.lower, w.upper, ipl);
                return;
            }
            case ModelOpenIntListUse::Min:
                min(home, list, authored_int(lowering, lists.results[record.payload]), ipl);
                return;
            case ModelOpenIntListUse::Max:
                max(home, list, authored_int(lowering, lists.results[record.payload]), ipl);
                return;
            }
            GECODE_NEVER;
        }

        /// Post the branchings of the configured \a plan.
        void
        post_branch_plan(Lowering& lowering, const ConfiguredBranchPlan& plan) {
            ModelSpace& home = lowering.home;
            const ModelBranchPlan& selectors = plan.selectors;
            for (const ModelVariableGroup& group : plan.groups) {
                if (group.variables.empty())
                    continue;
                if (group.type == ModelVariableType::Integer) {
                    IntVarArgs variables(static_cast<int>(group.variables.size()));
                    for (int i = 0; i < variables.size(); i++)
                        variables[i] = lowering.ints[group.variables[static_cast<std::size_t>(i)]];
                    branch(home, variables, selectors.int_variable_selection, selectors.int_value_selection);
                } else {
                    BoolVarArgs variables(static_cast<int>(group.variables.size()));
                    for (int i = 0; i < variables.size(); i++)
                        variables[i] = lowering.bools[group.variables[static_cast<std::size_t>(i)]];
                    branch(home, variables, selectors.bool_variable_selection, selectors.bool_value_selection);
                }
            }
        }

        /**
         * Post branch record \a index of the integer or Boolean family of
         * \a Var. The branch recorders write a scalar integer assignment with
         * no variable selector and every other branching with at least one.
         * Auto-table may remove the variable of a scalar assignment.
         */
        template <class Var>
        void
        lower_branch(Lowering& lowering, std::uint32_t index) {
            constexpr bool integer = std::is_same_v<Var, IntVar>;
            using VarArgs = std::conditional_t<integer, IntVarArgs, BoolVarArgs>;
            using VarBranch = std::conditional_t<integer, IntVarBranch, BoolVarBranch>;
            using ValBranch = std::conditional_t<integer, IntValBranch, BoolValBranch>;
            using Assign = std::conditional_t<integer, IntAssign, BoolAssign>;
            ModelSpace& home = lowering.home;
            const CompiledStore& s = lowering.store;
            const auto& record = branch_records<Var>(s)[index];
            if (record.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(integer ? "ModelSpace: integer branch has too many arguments"
                                                 : "ModelSpace: Boolean branch has too many arguments");
            const int count = static_cast<int>(record.count);
            const auto& members = branch_variables<Var>(s);
            VarArgs variables(count);
            for (int i = 0; i < count; i++)
                if constexpr (integer)
                    variables[i] = lowering.ints[members[record.first + i]];
                else
                    variables[i] = lowering.bools[members[record.first + i]];
            const BranchFunctions<Var>& functions = lowered_branch_functions<Var>(s, index);
            BranchStateCursor states(s.branch_states.get(), record.state_index, lowering.random);
            // The variable selectors come before the value selector.
            const TieBreak<VarBranch> selectors =
                decode_var_branch<VarBranch>(record.variable_selections, record.variable_count, states, functions);
            const BranchStateKind value_state =
                integer ? int_value_state(record.value_selection) : bool_value_state(record.value_selection);
            if (is_assignment(record.value_selection)) {
                assert(!branch_symmetries<Var>(s, index));
                const Assign values = decode_value_selector<Assign>(
                    static_cast<Assign::Select>(value_code(record.value_selection)), value_state, states, functions);
                if (integer && record.variable_count == 0) {
                    assert(count <= 1);
                    if (count == 1)
                        assign(home, variables[0], values, functions.print);
                } else {
                    assign(home, variables, selectors, values, functions.filter, functions.print);
                }
                return;
            }
            const auto select = static_cast<ValBranch::Select>(record.value_selection);
            const ValBranch values = decode_value_selector<ValBranch>(select, value_state, states, functions);
            if (const BranchSymmetries* symmetries = branch_symmetries<Var>(s, index))
                branch(home, variables, selectors, values, native_symmetries(*symmetries, variables), functions.filter,
                       functions.print);
            else
                branch(home, variables, selectors, values, functions.filter, functions.print);
        }

        /// Return the declared dependencies of custom record \a index.
        DependencySpans
        custom_dependencies(const CustomStore& custom, std::uint32_t index) noexcept {
            return dependency_spans(custom.records[index], custom.int_dependencies, custom.bool_dependencies
#ifdef GECODE_HAS_FLOAT_VARS
                                    ,
                                    custom.float_dependencies
#endif
#ifdef GECODE_HAS_SET_VARS
                                    ,
                                    custom.set_dependencies
#endif
            );
        }

        void
        lower_custom_propagator(Lowering& lowering, std::uint32_t index) {
            const CustomStore& custom = *lowering.store.custom;
            ModelPropagatorContext context =
                Access::make<ModelPropagatorContext>(lowering.home, custom_dependencies(custom, index));
            custom.callbacks[index]->post(context);
        }

        void
        lower_custom_brancher(Lowering& lowering, std::uint32_t index) {
            const CustomStore& custom = *lowering.store.custom;
            ModelBrancherContext context =
                Access::make<ModelBrancherContext>(lowering.home, custom_dependencies(custom, index), lowering.random);
            custom.callbacks[index]->post(context);
        }

        /// Return the variables of declaration \a record, resolved in \a home.
        template <class Args>
        Args
        branch_object_variables(Lowering& lowering, const CustomStore& custom, const BranchObjectRecord& record) {
            const int count = static_cast<int>(record.count);
            DependencySpans spans{};
            if constexpr (std::is_same_v<Args, BoolVarArgs>)
                spans.booleans = {custom.bool_dependencies.data() + record.first, record.count};
            else
                spans.integers = {custom.int_dependencies.data() + record.first, record.count};
            ModelPropagatorContext context = Access::make<ModelPropagatorContext>(lowering.home, spans);
            Args variables(count);
            for (int i = 0; i < count; i++)
                if constexpr (std::is_same_v<Args, BoolVarArgs>)
                    variables[i] = context.bool_var(static_cast<std::size_t>(i));
                else
                    variables[i] = context.int_var(static_cast<std::size_t>(i));
            return variables;
        }

        void
        lower_branch_object(Lowering& lowering, std::uint32_t index) {
            const CustomStore& custom = *lowering.store.custom;
            const BranchObjectRecord& record = custom.branch_objects[index];
            if (!lowering.branch_objects) {
                lowering.branch_objects = std::make_shared<BranchObjects>();
                lowering.branch_objects->entries.resize(custom.branch_objects.size());
            }
            BranchObjects::Entry& entry = lowering.branch_objects->entries[index];
            ModelSpace& home = lowering.home;
            switch (record.kind) {
            case BranchObjectKind::IntAFC:
                entry.object.emplace<IntAFC>(home, branch_object_variables<IntVarArgs>(lowering, custom, record),
                                             record.decay);
                break;
            case BranchObjectKind::BoolAFC:
                entry.object.emplace<BoolAFC>(home, branch_object_variables<BoolVarArgs>(lowering, custom, record),
                                              record.decay);
                break;
            case BranchObjectKind::IntAction:
                entry.object.emplace<IntAction>(home, branch_object_variables<IntVarArgs>(lowering, custom, record),
                                                record.decay);
                break;
            case BranchObjectKind::BoolAction:
                entry.object.emplace<BoolAction>(home, branch_object_variables<BoolVarArgs>(lowering, custom, record),
                                                 record.decay);
                break;
            case BranchObjectKind::IntCHB:
                entry.object.emplace<IntCHB>(home, branch_object_variables<IntVarArgs>(lowering, custom, record));
                break;
            case BranchObjectKind::BoolCHB:
                entry.object.emplace<BoolCHB>(home, branch_object_variables<BoolVarArgs>(lowering, custom, record));
                break;
            }
            entry.origin = record.origin;
        }

        /// Return a context that resolves the variables of \a record, which
        /// are custom dependencies of its family.
        ModelPropagatorContext
        trace_context(Lowering& lowering, const CustomStore& custom, const TraceRecord& record) {
            DependencySpans spans{};
            switch (record.kind) {
            case TraceKind::Integer:
                spans.integers = {custom.int_dependencies.data() + record.first, record.count};
                break;
            case TraceKind::Boolean:
                spans.booleans = {custom.bool_dependencies.data() + record.first, record.count};
                break;
#ifdef GECODE_HAS_FLOAT_VARS
            case TraceKind::Float:
                spans.floats = {custom.float_dependencies.data() + record.first, record.count};
                break;
#endif
#ifdef GECODE_HAS_SET_VARS
            case TraceKind::Set:
                spans.sets = {custom.set_dependencies.data() + record.first, record.count};
                break;
#endif
            case TraceKind::General:
                break;
            }
            return Access::make<ModelPropagatorContext>(lowering.home, spans);
        }

        void
        lower_trace(Lowering& lowering, std::uint32_t index) {
            const CustomStore& custom = *lowering.store.custom;
            const TraceRecord& record = custom.traces[index];
            const ModelPropagatorContext context = trace_context(lowering, custom, record);
            Space& home = lowering.home;
            // The kind of the record fixes the dynamic type of its tracer.
            switch (record.kind) {
            case TraceKind::Integer:
                Gecode::trace(home, context.int_vars(), record.events, static_cast<IntTracer&>(*record.tracer));
                break;
            case TraceKind::Boolean:
                Gecode::trace(home, context.bool_vars(), record.events, static_cast<BoolTracer&>(*record.tracer));
                break;
#ifdef GECODE_HAS_FLOAT_VARS
            case TraceKind::Float:
                Gecode::trace(home, context.float_vars(), record.events, static_cast<FloatTracer&>(*record.tracer));
                break;
#endif
#ifdef GECODE_HAS_SET_VARS
            case TraceKind::Set:
                Gecode::trace(home, context.set_vars(), record.events, static_cast<SetTracer&>(*record.tracer));
                break;
#endif
            case TraceKind::General:
                Gecode::trace(home, record.events, static_cast<Tracer&>(*record.tracer));
                break;
            }
        }

    } // namespace

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
