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
#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/model-internal.hpp>
#include <gecode/model/inspection-internal.hpp>
#include <gecode/model/records/global.hh>

#include <string>
#include <vector>

namespace Gecode {

    using ModelDetail::Access;
    using ModelDetail::AutomatonRecord;
    using ModelDetail::CostRegularRecord;
    using ModelDetail::DistanceRecord;
    using ModelDetail::DistinctRecord;
    using ModelDetail::DistinctTerm;
    using ModelDetail::Element2DRecord;
    using ModelDetail::ElementRecord;
    using ModelDetail::entry_store;
    using ModelDetail::ExtremaRecord;
    using ModelDetail::FlowRecord;
    using ModelDetail::inspector_payload;
    using ModelDetail::IntArithmeticRecord;
    using ModelDetail::IntFactorRecord;
    using ModelDetail::LookupModule;
    using ModelDetail::make_reification;
    using ModelDetail::pass_records;
    using ModelDetail::pass_store;
    using ModelDetail::PassView;
    using ModelDetail::Pool;
    using ModelDetail::RegularRecord;
    using ModelDetail::require_entry_record;
    using ModelDetail::stored;
    using ModelDetail::TableRecord;
    namespace DistanceFlag = ModelDetail::DistanceFlag;
    namespace ElementFlag = ModelDetail::ElementFlag;
    namespace ExtremaFlag = ModelDetail::ExtremaFlag;
    namespace FlowFlag = ModelDetail::FlowFlag;
    namespace IntArithmeticTerminal = ModelDetail::IntArithmeticTerminal;
    namespace IntFactorFlag = ModelDetail::IntFactorFlag;
    namespace TableFlag = ModelDetail::TableFlag;

    std::size_t
    CompiledModel::int_var_count() const noexcept {
        return _store ? _store->int_domains.size() : 0;
    }

    std::size_t
    CompiledModel::bool_var_count() const noexcept {
        return _store ? _store->bool_domains.size() : 0;
    }

#ifdef GECODE_HAS_SET_VARS
    std::size_t
    CompiledModel::set_var_count() const noexcept {
        return _store && _store->sets ? _store->sets->domains.size() : 0;
    }
#endif

    std::size_t
    CompiledModel::operation_count() const noexcept {
        return _store ? _store->operations.size() : 0;
    }

#ifdef GECODE_HAS_FLOAT_VARS
    std::size_t
    CompiledModel::float_var_count() const noexcept {
        return _store && _store->floats ? _store->floats->domains.size() : 0;
    }
#endif

    bool
    CompiledModel::has_objective() const noexcept {
        return _store && _store->objective.declared();
    }

    Sense
    CompiledModel::objective_sense() const {
        if (!has_objective())
            throw ModelInvalidState("CompiledModel::objective_sense: no objective");
        if (_store->objective.kind == ModelDetail::ObjectiveKind::Custom)
            throw ModelInvalidState("CompiledModel::objective_sense: custom objective has no scalar direction");
        return _store->objective.sense;
    }

    namespace {

        /// Builds the variable groups of a compiled store, listing each
        /// variable at most once per group.
        struct GroupLister {
            std::vector<ModelVariableGroup>& result;
            std::shared_ptr<const ModelDetail::HandleMap> handles;
            /// The generation of the last group that listed each variable.
            ModelDetail::FamilyArray<ModelDetail::Pool<std::uint32_t>> seen;
            std::uint32_t generation = 0;
            ModelDetail::FamilyArray<std::size_t> group_indexes{};

            void
            append(std::string name, ModelVariableType type, ModelVariableGroupSource source,
                   std::span<const std::uint32_t> variables) {
                ++generation;
                ModelVariableGroup group{std::move(name), type, source, {}};
                group.variables.reserve(variables.size());
                const std::size_t family = ModelDetail::family_index(type);
                if (family < ModelDetail::family_count) {
                    if (handles) {
                        Access::readback_owner(group) = handles;
                        Access::readback_index(group) = group_indexes[family];
                    }
                    ++group_indexes[family];
                    ModelDetail::Pool<std::uint32_t>& family_seen = seen[family];
                    for (std::uint32_t x : variables)
                        if (x < family_seen.size() && family_seen[x] != generation) {
                            family_seen[x] = generation;
                            group.variables.push_back(x);
                        }
                }
                result.push_back(std::move(group));
            }

            template <class Branch>
            void
            append_branches(const char* prefix, ModelVariableType type, const ModelDetail::Pool<Branch>& branches,
                            const ModelDetail::Pool<std::uint32_t>& variables) {
                for (std::size_t i = 0; i < branches.size(); i++)
                    append(prefix + std::to_string(i), type, ModelVariableGroupSource::Branch,
                           ModelDetail::inspector_payload(variables, branches[i].first, branches[i].count));
            }
        };

    } // namespace

    std::vector<ModelVariableGroup>
    CompiledModel::variable_groups() const {
        std::vector<ModelVariableGroup> result;
        if (!_store || (!_store->variable_metadata && _store->int_branches.empty() && _store->bool_branches.empty()
#ifdef GECODE_HAS_FLOAT_VARS
                        && (!_store->floats || _store->floats->branches.empty())
#endif
#ifdef GECODE_HAS_SET_VARS
                        && (!_store->sets || _store->sets->branches.empty())
#endif
                            ))
            return result;
        // Compilation lists the groups before it attaches the descriptor, and
        // its handle map caches them without an owner.
        GroupLister lister{result, _runtime ? _runtime->handles : nullptr};
        ModelDetail::for_each_family([&lister, this]<class F>(std::type_identity<F>) {
            lister.seen[ModelDetail::family_index<F>()].assign(F::count(*_store), 0);
        });
        if (_store->variable_metadata)
            for (const auto& group : _store->variable_metadata->groups)
                lister.append(group.name, group.type, ModelVariableGroupSource::Explicit,
                              {group.variables.data(), group.variables.size()});
        lister.append_branches("branch-int-", ModelVariableType::Integer, _store->int_branches,
                               _store->int_branch_variables);
        lister.append_branches("branch-bool-", ModelVariableType::Boolean, _store->bool_branches,
                               _store->bool_branch_variables);
#ifdef GECODE_HAS_FLOAT_VARS
        if (_store->floats)
            lister.append_branches("branch-float-", ModelVariableType::Float, _store->floats->branches,
                                   _store->floats->branch_variables);
#endif
#ifdef GECODE_HAS_SET_VARS
        if (_store->sets)
            lister.append_branches("branch-set-", ModelVariableType::Set, _store->sets->branches,
                                   _store->sets->branch_variables);
#endif
        return result;
    }

    ModelVariableGroup
    CompiledModel::variable_group(const std::string& name) const {
        for (ModelVariableGroup& group : variable_groups())
            if (group.source == ModelVariableGroupSource::Explicit && group.name == name)
                return std::move(group);
        throw ModelInvalidArgument("CompiledModel::variable_group: no group named '" + name + "'");
    }

    std::span<const ModelIntDomain>
    CompiledModel::int_domains() const noexcept {
        return _store ? std::span<const ModelIntDomain>(_store->int_domains.data(), _store->int_domains.size())
                      : std::span<const ModelIntDomain>();
    }

    std::span<const ModelBoolDomain>
    CompiledModel::bool_domains() const noexcept {
        return _store ? std::span<const ModelBoolDomain>(_store->bool_domains.data(), _store->bool_domains.size())
                      : std::span<const ModelBoolDomain>();
    }

    namespace {

        /// Return the arithmetic record that accessor storage \a record refers
        /// to, after checking that operand \a i is below its arity.
        const IntArithmeticRecord&
        arithmetic_operand_record(const void* record, unsigned int i) {
            const IntArithmeticRecord& r = stored<IntArithmeticRecord>(record);
            if (i >= model_int_arithmetic_arity(r.opcode))
                throw ModelOutOfRange("ModelIntArithmeticRecord: operand index out of range");
            return r;
        }

        const AutomatonRecord&
        automaton_record(const ModelPassContext& context, std::size_t index) {
            return entry_store(context, PassView::Automaton, index).automata->records[index];
        }

        const CostRegularRecord&
        cost_regular_record(const ModelPassContext& context, std::size_t index) {
            return entry_store(context, PassView::CostRegular, index).automata->cost_regular_records[index];
        }

        /// Return the number of transitions and costs of \a record. Posting
        /// requires positive states and symbols whose product is the length of
        /// an argument array, so the product fits.
        std::size_t
        cost_regular_size(const CostRegularRecord& record) {
            assert(record.states > 0 && record.symbols > 0);
            return static_cast<std::size_t>(record.states) * static_cast<std::size_t>(record.symbols);
        }

        template <class Record>
        std::span<const int>
        element_constants(const LookupModule* lookups, const Record& record) {
            if (record.payload_kind != ModelElementPayloadKind::ConstantInt &&
                record.payload_kind != ModelElementPayloadKind::ConstantBool)
                throw ModelInvalidArgument("ModelElement::constants: operation has a variable payload");
            return inspector_payload(lookups->element_constants, record.payload_first, record.payload_count);
        }

        template <class Record>
        std::span<const std::uint32_t>
        element_variables(const LookupModule* lookups, const Record& record) {
            if (record.payload_kind != ModelElementPayloadKind::IntVariables &&
                record.payload_kind != ModelElementPayloadKind::BoolVariables)
                throw ModelInvalidArgument("ModelElement::variables: operation has a constant payload");
            return inspector_payload(lookups->variables, record.payload_first, record.payload_count);
        }

        const TableRecord&
        table_record(const ModelPassContext& context, std::size_t index) {
            return entry_store(context, PassView::Table, index).lookups->tables[index];
        }

        const FlowRecord&
        flow_record(const ModelPassContext& context, std::size_t index) {
            return entry_store(context, PassView::Flow, index).graphs->flows.records[index];
        }

        const IntFactorRecord&
        int_factor_record(const ModelPassContext& context, std::size_t index) {
            return entry_store(context, PassView::IntFactor, index).core->int_factors[index];
        }

        const ExtremaRecord&
        extrema_record(const ModelPassContext& context, std::size_t index) {
            return entry_store(context, PassView::Extrema, index).globals->extrema.records[index];
        }

        const DistanceRecord&
        distance_record(const ModelPassContext& context, std::size_t index) {
            return entry_store(context, PassView::Distance, index).globals->distances.records[index];
        }

    } // namespace

    ModelPassRecords<ModelAutomatonRecord>
    ModelAutomaton::records(const ModelPassContext& context) {
        return pass_records<ModelAutomatonRecord>(context, PassView::Automaton);
    }

    std::span<const std::uint32_t>
    ModelAutomaton::variables(const ModelPassContext& context, std::size_t record) {
        const auto& entry = automaton_record(context, record);
        const auto& store = pass_store(context);
        return inspector_payload(store.automata->variables, entry.variable_first, entry.variable_count);
    }

    std::span<const DFA::Transition>
    ModelAutomaton::transitions(const ModelPassContext& context, std::size_t record) {
        const auto& entry = automaton_record(context, record);
        const auto& store = pass_store(context);
        return inspector_payload(store.automata->transitions, entry.transition_first, entry.transition_count);
    }

    ModelPassRecords<ModelCostRegularRecord>
    ModelAutomaton::cost_records(const ModelPassContext& context) {
        return pass_records<ModelCostRegularRecord>(context, PassView::CostRegular);
    }

    std::span<const int>
    ModelAutomaton::costs(const ModelPassContext& context, std::size_t record) {
        const auto& entry = cost_regular_record(context, record);
        const auto& store = pass_store(context);
        return inspector_payload(store.automata->regular_costs, entry.cost_first, cost_regular_size(entry));
    }

    std::span<const int>
    ModelAutomaton::cost_transitions(const ModelPassContext& context, std::size_t record) {
        const auto& entry = cost_regular_record(context, record);
        const auto& store = pass_store(context);
        return inspector_payload(store.automata->regular_transitions, entry.transition_first, cost_regular_size(entry));
    }

    namespace {
        /// Return regular record \a record after checking that an entry
        /// operation of \a view uses it.
        const RegularRecord&
        regular_record(const ModelPassContext& context, PassView view, std::size_t record) {
            return entry_store(context, view, record).automata->regular_records[record];
        }

        std::span<const std::uint32_t>
        regular_variables(const ModelPassContext& context, PassView view, std::size_t record) {
            const RegularRecord& r = regular_record(context, view, record);
            return inspector_payload(pass_store(context).automata->variables, r.variable_first, r.variable_count);
        }

        std::span<const int>
        regular_transitions(const ModelPassContext& context, PassView view, std::size_t record) {
            const RegularRecord& r = regular_record(context, view, record);
            return inspector_payload(pass_store(context).automata->regular_transitions, r.transition_first,
                                     r.transition_count);
        }

        std::span<const int>
        regular_finals(const ModelPassContext& context, PassView view, std::size_t record) {
            const RegularRecord& r = regular_record(context, view, record);
            return inspector_payload(pass_store(context).automata->regular_finals, r.final_first, r.final_count);
        }
    } // namespace

    ModelPassRecords<ModelRegularRecord>
    ModelRegular::records(const ModelPassContext& context) {
        return pass_records<ModelRegularRecord>(context, PassView::Regular);
    }

    std::span<const std::uint32_t>
    ModelRegular::variables(const ModelPassContext& context, std::size_t record) {
        return regular_variables(context, PassView::Regular, record);
    }

    std::span<const int>
    ModelRegular::transitions(const ModelPassContext& context, std::size_t record) {
        return regular_transitions(context, PassView::Regular, record);
    }

    std::span<const int>
    ModelRegular::finals(const ModelPassContext& context, std::size_t record) {
        return regular_finals(context, PassView::Regular, record);
    }

    ModelPassRecords<ModelRegularRecord>
    ModelRegularNfa::records(const ModelPassContext& context) {
        return pass_records<ModelRegularRecord>(context, PassView::RegularNfa);
    }

    std::span<const std::uint32_t>
    ModelRegularNfa::variables(const ModelPassContext& context, std::size_t record) {
        return regular_variables(context, PassView::RegularNfa, record);
    }

    std::span<const int>
    ModelRegularNfa::transitions(const ModelPassContext& context, std::size_t record) {
        return regular_transitions(context, PassView::RegularNfa, record);
    }

    std::span<const int>
    ModelRegularNfa::finals(const ModelPassContext& context, std::size_t record) {
        return regular_finals(context, PassView::RegularNfa, record);
    }

    ModelPassRecords<ModelElementRecord>
    ModelElement::records(const ModelPassContext& context) {
        return pass_records<ModelElementRecord>(context, PassView::Element);
    }

    ModelPassRecords<ModelElement2DRecord>
    ModelElement::records2d(const ModelPassContext& context) {
        return pass_records<ModelElement2DRecord>(context, PassView::Element2D);
    }

    std::span<const int>
    ModelElement::constants(const ModelPassContext& context, std::size_t record) {
        const auto* lookups = entry_store(context, PassView::Element, record).lookups.get();
        const auto& entry = lookups->elements[record];
        return element_constants(lookups, entry);
    }

    std::span<const int>
    ModelElement::constants2d(const ModelPassContext& context, std::size_t record) {
        const auto* lookups = entry_store(context, PassView::Element2D, record).lookups.get();
        const auto& entry = lookups->elements2d[record];
        return element_constants(lookups, entry);
    }

    std::span<const std::uint32_t>
    ModelElement::variables(const ModelPassContext& context, std::size_t record) {
        const auto* lookups = entry_store(context, PassView::Element, record).lookups.get();
        const auto& entry = lookups->elements[record];
        return element_variables(lookups, entry);
    }

    std::span<const std::uint32_t>
    ModelElement::variables2d(const ModelPassContext& context, std::size_t record) {
        const auto* lookups = entry_store(context, PassView::Element2D, record).lookups.get();
        const auto& entry = lookups->elements2d[record];
        return element_variables(lookups, entry);
    }

    ModelPassRecords<ModelIntArithmeticRecord>
    ModelIntArithmetic::records(const ModelPassContext& context) {
        return pass_records<ModelIntArithmeticRecord>(context, PassView::IntArithmetic);
    }

    ModelPassRecords<ModelIntFactorRecord>
    ModelIntFactor::records(const ModelPassContext& context) {
        return pass_records<ModelIntFactorRecord>(context, PassView::IntFactor);
    }

    std::span<const std::uint32_t>
    ModelIntFactor::factors(const ModelPassContext& context, std::size_t index) {
        const auto& record = int_factor_record(context, index);
        const auto& store = pass_store(context);
        return inspector_payload(store.core->int_factor_variables, record.first, record.count);
    }

    ModelPassRecords<ModelExtremaRecord>
    ModelExtrema::records(const ModelPassContext& context) {
        return pass_records<ModelExtremaRecord>(context, PassView::Extrema);
    }

    std::span<const std::uint32_t>
    ModelExtrema::variables(const ModelPassContext& context, std::size_t index) {
        const auto& record = extrema_record(context, index);
        const auto& store = pass_store(context);
        return inspector_payload(store.globals->extrema.variables, record.first, record.count);
    }

    std::span<const std::uint32_t>
    ModelExtrema::presences(const ModelPassContext& context, std::size_t index) {
        const auto& record = extrema_record(context, index);
        const auto& store = pass_store(context);
        return (record.flags & ExtremaFlag::optional)
                   ? inspector_payload(store.globals->extrema.presences, record.first, record.count)
                   : std::span<const std::uint32_t>();
    }

    ModelPassRecords<ModelDistanceRecord>
    ModelDistance::records(const ModelPassContext& context) {
        return pass_records<ModelDistanceRecord>(context, PassView::Distance);
    }

    std::span<const std::uint32_t>
    ModelDistance::variables(const ModelPassContext& context, std::size_t record) {
        const DistanceRecord& r = distance_record(context, record);
        return inspector_payload(pass_store(context).globals->distances.variables, r.first, r.count);
    }

    std::span<const int>
    ModelDistance::requirements(const ModelPassContext& context, std::size_t record) {
        const DistanceRecord& r = distance_record(context, record);
        if (!(r.flags & DistanceFlag::requirements))
            return {};
        return inspector_payload(pass_store(context).globals->distances.requirements, r.requirement_first,
                                 static_cast<std::size_t>(r.count) * r.count);
    }

    const IntDistance&
    ModelDistance::distance(const ModelPassContext& context, std::size_t record) {
        const DistanceRecord& r = distance_record(context, record);
        if (r.opcode != ModelDistanceOpcode::MinimumDistance)
            throw ModelOutOfRange("ModelDistance::distance: record has no metric");
        return pass_store(context).globals->distances.metrics[r.metric];
    }

    ModelPassRecords<ModelTableRecord>
    ModelTable::records(const ModelPassContext& context) {
        return pass_records<ModelTableRecord>(context, PassView::Table);
    }

    std::span<const std::uint32_t>
    ModelTable::variables(const ModelPassContext& context, std::size_t index) {
        const auto& record = table_record(context, index);
        const auto& store = pass_store(context);
        return inspector_payload(store.lookups->variables, record.variable_first, record.variable_count);
    }

    std::span<const std::uint32_t>
    ModelTable::presences(const ModelPassContext& context, std::size_t index) {
        const auto& record = table_record(context, index);
        const auto& store = pass_store(context);
        return (record.flags & TableFlag::optional)
                   ? inspector_payload(store.lookups->table_presences, record.presence_first, record.variable_count)
                   : std::span<const std::uint32_t>();
    }

    std::span<const int>
    ModelTable::tuples(const ModelPassContext& context, std::size_t index) {
        const auto& record = table_record(context, index);
        const auto& store = pass_store(context);
        return inspector_payload(store.lookups->tuples, record.tuple_first, record.tuple_count);
    }

    ModelPassRecords<ModelFlowRecord>
    ModelFlow::records(const ModelPassContext& context) {
        return pass_records<ModelFlowRecord>(context, PassView::Flow);
    }

    std::span<const int>
    ModelFlow::from(const ModelPassContext& context, std::size_t index) {
        const auto& record = flow_record(context, index);
        const auto& store = pass_store(context);
        return inspector_payload(store.graphs->flows.from, record.arc_first, record.arc_count);
    }

    std::span<const int>
    ModelFlow::to(const ModelPassContext& context, std::size_t index) {
        const auto& record = flow_record(context, index);
        const auto& store = pass_store(context);
        return inspector_payload(store.graphs->flows.to, record.arc_first, record.arc_count);
    }

    std::span<const std::uint32_t>
    ModelFlow::variables(const ModelPassContext& context, std::size_t index) {
        const auto& record = flow_record(context, index);
        const auto& store = pass_store(context);
        return inspector_payload(store.graphs->flows.variables, record.arc_first, record.arc_count);
    }

    std::span<const int>
    ModelFlow::balances(const ModelPassContext& context, std::size_t index) {
        const auto& record = flow_record(context, index);
        const auto& store = pass_store(context);
        return inspector_payload(store.graphs->flows.balances, record.balance_first, record.balance_count);
    }

    std::span<const int>
    ModelFlow::weights(const ModelPassContext& context, std::size_t index) {
        const auto& record = flow_record(context, index);
        const auto& store = pass_store(context);
        return (record.flags & FlowFlag::cost)
                   ? inspector_payload(store.graphs->flows.weights, record.weight_first, record.arc_count)
                   : std::span<const int>();
    }

    std::uint32_t
    ModelFlow::cost(const ModelPassContext& context, std::size_t index) {
        const auto& record = flow_record(context, index);
        const auto& store = pass_store(context);
        if (!(record.flags & FlowFlag::cost))
            throw ModelInvalidState("ModelFlow: record has no cost");
        return record.cost;
    }

    int
    ModelAutomatonRecord::final_first() const noexcept {
        return stored<AutomatonRecord>(_record).final_first;
    }

    int
    ModelAutomatonRecord::final_end() const noexcept {
        return stored<AutomatonRecord>(_record).final_end;
    }

    bool
    ModelAutomatonRecord::boolean() const noexcept {
        return stored<AutomatonRecord>(_record).boolean != 0;
    }

    IntPropLevel
    ModelAutomatonRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<AutomatonRecord>(_record).ipl);
    }

    std::uint32_t
    ModelCostRegularRecord::total_cost() const noexcept {
        return stored<CostRegularRecord>(_record).total_cost;
    }

    int
    ModelCostRegularRecord::states() const noexcept {
        return stored<CostRegularRecord>(_record).states;
    }

    int
    ModelCostRegularRecord::symbols() const noexcept {
        return stored<CostRegularRecord>(_record).symbols;
    }

    int
    ModelCostRegularRecord::initial() const noexcept {
        return stored<CostRegularRecord>(_record).initial;
    }

    IntPropLevel
    ModelCostRegularRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<CostRegularRecord>(_record).ipl);
    }

    int
    ModelRegularRecord::states() const noexcept {
        return stored<RegularRecord>(_record).states;
    }

    int
    ModelRegularRecord::symbols() const noexcept {
        return stored<RegularRecord>(_record).symbols;
    }

    int
    ModelRegularRecord::symbol_min() const noexcept {
        return stored<RegularRecord>(_record).symbol_min;
    }

    int
    ModelRegularRecord::initial() const noexcept {
        return stored<RegularRecord>(_record).initial;
    }

    IntPropLevel
    ModelRegularRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<RegularRecord>(_record).ipl);
    }

    ModelElementPayloadKind
    ModelElementRecord::payload_kind() const noexcept {
        return stored<ElementRecord>(_record).payload_kind;
    }

    std::uint32_t
    ModelElementRecord::selector() const noexcept {
        return stored<ElementRecord>(_record).selector;
    }

    std::uint32_t
    ModelElementRecord::result() const noexcept {
        return stored<ElementRecord>(_record).result;
    }

    int
    ModelElementRecord::offset() const noexcept {
        return stored<ElementRecord>(_record).offset;
    }

    bool
    ModelElementRecord::constant_result() const noexcept {
        return (stored<ElementRecord>(_record).flags & ElementFlag::constant_result) != 0;
    }

    IntPropLevel
    ModelElementRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ElementRecord>(_record).ipl);
    }

    ModelElementPayloadKind
    ModelElement2DRecord::payload_kind() const noexcept {
        return stored<Element2DRecord>(_record).payload_kind;
    }

    std::uint32_t
    ModelElement2DRecord::column() const noexcept {
        return stored<Element2DRecord>(_record).column;
    }

    std::uint32_t
    ModelElement2DRecord::row() const noexcept {
        return stored<Element2DRecord>(_record).row;
    }

    std::uint32_t
    ModelElement2DRecord::result() const noexcept {
        return stored<Element2DRecord>(_record).result;
    }

    int
    ModelElement2DRecord::column_offset() const noexcept {
        return stored<Element2DRecord>(_record).column_offset;
    }

    std::uint32_t
    ModelElement2DRecord::width() const noexcept {
        return stored<Element2DRecord>(_record).width;
    }

    int
    ModelElement2DRecord::row_offset() const noexcept {
        return stored<Element2DRecord>(_record).row_offset;
    }

    std::uint32_t
    ModelElement2DRecord::height() const noexcept {
        return stored<Element2DRecord>(_record).height;
    }

    IntPropLevel
    ModelElement2DRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<Element2DRecord>(_record).ipl);
    }

    ModelTableKind
    ModelTableRecord::kind() const noexcept {
        return stored<TableRecord>(_record).kind;
    }

    std::uint32_t
    ModelTableRecord::value() const noexcept {
        return stored<TableRecord>(_record).value;
    }

    ModelReification
    ModelTableRecord::reification() const noexcept {
        const auto& r = stored<TableRecord>(_record);
        const unsigned int literal = (r.flags & TableFlag::false_control)  ? 1
                                     : (r.flags & TableFlag::true_control) ? 2
                                                                           : 0;
        return make_reification((r.flags & TableFlag::reified) != 0, r.control, r.mode, literal);
    }

    IntPropLevel
    ModelTableRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<TableRecord>(_record).ipl);
    }

    bool
    ModelTableRecord::optional() const noexcept {
        return (stored<TableRecord>(_record).flags & TableFlag::optional) != 0;
    }

    bool
    ModelFlowRecord::weighted() const noexcept {
        return (stored<FlowRecord>(_record).flags & FlowFlag::cost) != 0;
    }

    IntPropLevel
    ModelFlowRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<FlowRecord>(_record).ipl);
    }

    ModelIntArithmeticOpcode
    ModelIntArithmeticRecord::opcode() const noexcept {
        return stored<IntArithmeticRecord>(_record).opcode;
    }

    std::uint32_t
    ModelIntArithmeticRecord::operand(unsigned int i) const {
        return arithmetic_operand_record(_record, i).operands[i];
    }

    bool
    ModelIntArithmeticRecord::constant(unsigned int i) const {
        return (arithmetic_operand_record(_record, i).terminals & IntArithmeticTerminal::constant(i)) != 0;
    }

    IntPropLevel
    ModelIntArithmeticRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<IntArithmeticRecord>(_record).ipl);
    }

    ModelIntFactorOpcode
    ModelIntFactorRecord::opcode() const noexcept {
        return stored<IntFactorRecord>(_record).opcode;
    }

    std::uint32_t
    ModelIntFactorRecord::result() const noexcept {
        return stored<IntFactorRecord>(_record).result;
    }

    std::uint32_t
    ModelIntFactorRecord::modulus() const noexcept {
        return stored<IntFactorRecord>(_record).modulus;
    }

    ModelReification
    ModelIntFactorRecord::reification() const noexcept {
        const auto& r = stored<IntFactorRecord>(_record);
        const unsigned int literal = (r.flags & IntFactorFlag::false_control)  ? 1
                                     : (r.flags & IntFactorFlag::true_control) ? 2
                                                                               : 0;
        return make_reification((r.flags & IntFactorFlag::reified) != 0, r.control, r.mode, literal);
    }

    IntPropLevel
    ModelIntFactorRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<IntFactorRecord>(_record).ipl);
    }

    bool
    ModelIntFactorRecord::constant_modulus() const noexcept {
        return (stored<IntFactorRecord>(_record).flags & IntFactorFlag::constant_modulus) != 0;
    }

    ModelExtremaOpcode
    ModelExtremaRecord::opcode() const noexcept {
        return stored<ExtremaRecord>(_record).opcode;
    }

    ModelExtremaKind
    ModelExtremaRecord::kind() const noexcept {
        return stored<ExtremaRecord>(_record).kind;
    }

    std::uint32_t
    ModelExtremaRecord::result() const noexcept {
        return stored<ExtremaRecord>(_record).result;
    }

    std::uint32_t
    ModelExtremaRecord::selector() const noexcept {
        return stored<ExtremaRecord>(_record).selector;
    }

    int
    ModelExtremaRecord::offset() const noexcept {
        return stored<ExtremaRecord>(_record).offset;
    }

    bool
    ModelExtremaRecord::optional() const noexcept {
        return (stored<ExtremaRecord>(_record).flags & ExtremaFlag::optional) != 0;
    }

    bool
    ModelExtremaRecord::tiebreak() const noexcept {
        return (stored<ExtremaRecord>(_record).flags & ExtremaFlag::tiebreak) != 0;
    }

    IntPropLevel
    ModelExtremaRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<ExtremaRecord>(_record).ipl);
    }

    ModelDistanceOpcode
    ModelDistanceRecord::opcode() const noexcept {
        return stored<DistanceRecord>(_record).opcode;
    }

    std::uint32_t
    ModelDistanceRecord::operand() const noexcept {
        return stored<DistanceRecord>(_record).operand;
    }

    bool
    ModelDistanceRecord::constant_separation() const noexcept {
        return (stored<DistanceRecord>(_record).flags & DistanceFlag::constant_separation) != 0;
    }

    bool
    ModelDistanceRecord::has_requirements() const noexcept {
        return (stored<DistanceRecord>(_record).flags & DistanceFlag::requirements) != 0;
    }

    MinDistancePropKind
    ModelDistanceRecord::organization() const noexcept {
        return static_cast<MinDistancePropKind>(stored<DistanceRecord>(_record).organization);
    }

    IntPropLevel
    ModelDistanceRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<DistanceRecord>(_record).ipl);
    }

    ModelPassRecords<ModelDistinctRecord>
    ModelDistinct::records(const ModelPassContext& context) {
        return pass_records<ModelDistinctRecord>(context, PassView::Distinct);
    }

    ModelRecordView<ModelDistinctTerm>
    ModelDistinct::terms(const ModelPassContext& context, std::size_t record) {
        require_entry_record(context, PassView::Distinct, record);
        const ModelDetail::Store& s = pass_store(context);
        const DistinctRecord& r = s.distincts[record];
        return Access::make<ModelRecordView<ModelDistinctTerm>>(
            static_cast<const void*>(s.distinct_terms.data() + r.first), static_cast<std::size_t>(r.count),
            sizeof(DistinctTerm));
    }

    std::uint32_t
    ModelDistinctTerm::variable() const noexcept {
        return stored<DistinctTerm>(_record).variable;
    }

    int
    ModelDistinctTerm::offset() const noexcept {
        return stored<DistinctTerm>(_record).offset;
    }

    IntPropLevel
    ModelDistinctRecord::ipl() const noexcept {
        return static_cast<IntPropLevel>(stored<DistinctRecord>(_record).ipl);
    }

} // namespace Gecode

// STATISTICS: model-any
