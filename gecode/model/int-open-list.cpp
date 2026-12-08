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
#include <gecode/model/posting-internal.hpp>

#include <memory>
#include <string>
#include <type_traits>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace {

        /// Throw Int::OutOfLimits or Int::VariableEmptyDomain unless \a max
        /// is a maximal length that the native lists accept.
        void
        validate_max_length(int max, const char* where) {
            Int::Limits::check(max, where);
            if (max < 0)
                throw Int::VariableEmptyDomain(where);
        }

        /// Return \a f as an immutable shared callback, or throw
        /// ModelInvalidArgument naming \a what if \a f is empty.
        template <class Function>
        std::shared_ptr<const Function>
        share_callback(Function f, const char* what, const char* where) {
            if (!f)
                throw ModelInvalidArgument(std::string(where) + ": empty " + what);
            return std::make_shared<const Function>(std::move(f));
        }

        /**
         * Record an open list of \a Handle with \a source and maximal length
         * \a max. The length variable and the declaration are added in one
         * edit.
         */
        template <class Handle>
        Handle
        record_open_list(std::unique_ptr<ModelDetail::Store>& model_store, ModelDetail::OpenListSource source, int max,
                         const char* where) {
            ModelDetail::Store& s = construction_store(model_store, where);
            validate_max_length(max, where);
            ModelDetail::StoreEdit edit(s, where);
            const std::uint32_t length =
                edit.append_variables(s.int_domains, s.int_retained, 1, ModelDetail::IntDomain{0, max}, true);
            auto& declarations = edit.family(s.open_lists).declarations;
            const std::uint32_t record = edit.reserve(declarations, 1);
            declarations.push_back({std::move(source), length, max});
            edit.commit();
            return Access::make<Handle>(s.origin, record, ModelDetail::int_ref(s, length));
        }

        /// Record an open integer list whose positions come from
        /// \a positions, with \a transition, which may be null.
        Model::OpenIntRefList
        record_int_list(std::unique_ptr<ModelDetail::Store>& model_store, ModelDetail::OpenIntPositions positions,
                        std::shared_ptr<const OpenIntVarList::Transition> transition, int max) {
            return record_open_list<OpenIntRefList>(
                model_store, ModelDetail::OpenIntListSource{std::move(positions), std::move(transition)}, max,
                "Model::open_int_list");
        }

        /// Record an open Boolean list with \a factory and \a transition,
        /// which may be null.
        Model::OpenBoolRefList
        record_bool_list(std::unique_ptr<ModelDetail::Store>& model_store,
                         std::shared_ptr<const OpenBoolVarList::Factory> factory,
                         std::shared_ptr<const OpenBoolVarList::Transition> transition, int max) {
            return record_open_list<OpenBoolRefList>(
                model_store, ModelDetail::OpenBoolListSource{std::move(factory), std::move(transition)}, max,
                "Model::open_bool_list");
        }

        /// Return the declaration index of \a list, which \a s or one of
        /// its ancestors must have issued; else throw ModelInvalidHandle.
        template <class Handle>
        std::uint32_t
        validate_open_list(const ModelDetail::Store& s, Handle list, const char* where) {
            const std::uint32_t record = Access::record(list);
            bool accepted = Access::origin(list) == s.origin && record >= s.open_list_origin_first;
            for (const auto& range : s.ancestry)
                accepted |= range.origin == Access::origin(list) && record >= range.open_list_first &&
                            record < range.open_list_end;
            if (!accepted || !s.open_lists || record >= s.open_lists->declarations.size())
                throw ModelInvalidHandle(std::string(where) + ": invalid or unrelated open list");
            return record;
        }

        /// The variable type of the positions of the lists of \a Handle.
        template <class Handle>
        constexpr ModelVariableType list_type =
            std::is_same_v<Handle, OpenBoolRefList> ? ModelVariableType::Boolean : ModelVariableType::Integer;

        /// Append \a value to \a pool within \a edit and return its index.
        template <class T>
        std::uint32_t
        append_payload(ModelDetail::StoreEdit& edit, ModelDetail::Pool<T>& pool, T value) {
            const std::uint32_t index = edit.reserve(pool, 1);
            pool.push_back(std::move(value));
            return index;
        }

        /**
         * Record the operation \a use over the list \a x in one edit. The
         * payload is the result of \a payload, called with the edit and the
         * open-list store to append any pool entry.
         */
        template <class Handle, class Payload>
        void
        record_operation(Model& model, Handle x, ModelOpenIntListUse use, IntPropLevel ipl, const char* where,
                         Payload payload) {
            ModelDetail::Store& s = construction_store(Access::store(model), where);
            const std::uint32_t list = validate_open_list(s, x, where);
            validate_propagation_level(ipl, where);
            ModelDetail::StoreEdit edit(s, where);
            ModelDetail::OpenListStore& lists = edit.family(s.open_lists);
            const std::uint32_t value = payload(edit, lists);
            const std::uint32_t record = edit.reserve(lists.records, 1);
            lists.records.push_back({list, value, use, list_type<Handle>, static_cast<unsigned char>(ipl)});
            (void)edit.append_operation(ModelDetail::OperationKind::OpenIntList, record);
            edit.commit();
        }

        /// Record the operation \a use with the plain \a payload over the
        /// list \a x.
        template <class Handle>
        void
        record_operation(Model& model, Handle x, ModelOpenIntListUse use, std::uint32_t payload, IntPropLevel ipl,
                         const char* where) {
            record_operation(model, x, use, ipl, where,
                             [payload](ModelDetail::StoreEdit&, ModelDetail::OpenListStore&) { return payload; });
        }

        /**
         * Throw ModelInvalidArgument if one of the first \a count selectors
         * of \a branches reads AFC, action or CHB, directly or through a
         * declared branching object.
         */
        template <class VarBranch>
        void
        reject_activity_selectors(const TieBreak<VarBranch>& branches, unsigned int count, const char* where) {
            const VarBranch* selectors[] = {&branches.a, &branches.b, &branches.c, &branches.d};
            for (unsigned int i = 0; i < count && i < ModelDetail::max_tiebreak_selectors; i++)
                if (ModelDetail::is_activity_selection(static_cast<unsigned char>(selectors[i]->select())) ||
                    selectors[i]->merit().template target<ModelDetail::DeclaredMerit>() != nullptr)
                    throw ModelInvalidArgument(std::string(where) +
                                               ": AFC, action and CHB selection are unsupported for open lists");
        }

        /// Return the branchings over lists of \a Var in \a lists.
        template <class Var>
        ModelDetail::Pool<ModelDetail::OpenListBranch<Var>>&
        list_branches(ModelDetail::OpenListStore& lists) noexcept {
            if constexpr (std::is_same_v<Var, BoolVar>)
                return lists.bool_branches;
            else
                return lists.branches;
        }

        /// Record a branching over the positions of the list \a x.
        template <class Var, class Handle, class VarBranch, class ValBranch>
        void
        record_branch(Model& model, Handle x, const TieBreak<VarBranch>& variable_selection,
                      const ValBranch& value_selection, typename BranchTraits<Var>::Filter filter,
                      ModelDetail::BranchPrint<Var> print, const char* where) {
            ModelDetail::Store& s = construction_store(Access::store(model), where);
            (void)validate_open_list(s, x, where);
            ModelDetail::EncodedVarBranch vars;
            ModelDetail::EncodedSelector values;
            if constexpr (std::is_same_v<Var, BoolVar>) {
                vars = ModelDetail::encode_bool_var_branch(variable_selection, ModelDetail::LastConflictSupport::None,
                                                           where);
                values = ModelDetail::encode_bool_val_branch(value_selection, where);
            } else {
                vars = ModelDetail::encode_int_var_branch(variable_selection, ModelDetail::LastConflictSupport::None,
                                                          where);
                values = ModelDetail::encode_int_val_branch(value_selection, where);
            }
            reject_activity_selectors(variable_selection, vars.count, where);
            auto functions = make_branch_functions<Var>(variable_selection, vars.count, value_selection,
                                                        std::move(filter), std::move(print));
            record_operation(model, x, ModelOpenIntListUse::Branch, IPL_DEF, where,
                             [&](ModelDetail::StoreEdit& edit, ModelDetail::OpenListStore& lists) {
                                 ModelDetail::OpenListBranch<Var> b{};
                                 b.state_index = append_branch_states(edit, s, vars, values);
                                 copy_selections(vars, b.variable_selections);
                                 b.variable_count = vars.count;
                                 b.value_selection = values.selection;
                                 b.functions = std::move(functions);
                                 return append_payload(edit, list_branches<Var>(lists), std::move(b));
                             });
        }

        /// Record min or max, as \a use says, of \a x with result \a y.
        void
        record_extremum(Model& model, OpenIntRefList x, const Model::IntExpr& y, ModelOpenIntListUse use,
                        IntPropLevel ipl, const char* where) {
            const IntRef result = ModelDetail::IntIdentity::require(y, where, true);
            validate_int(construction_store(Access::store(model), where), result.id(), where);
            const std::uint32_t index = ModelDetail::handle_index(result.id());
            record_operation(model, x, use, ipl, where,
                             [index](ModelDetail::StoreEdit& edit, ModelDetail::OpenListStore& lists) {
                                 return append_payload(edit, lists.results, index);
                             });
        }

        /// Record the output of the created positions of \a x as \a kind.
        template <class Handle>
        void
        record_output(Model& model, Handle x, ModelOutputKind kind, const ModelOutputFormat& format) {
            const char* where = "output(Model,open)";
            ModelDetail::Store& s = construction_store(Access::store(model), where);
            const std::uint32_t list = validate_open_list(s, x, where);
            ModelOutputSegment segment(list, 0, 0, 0, kind, format);
            ModelDetail::StoreEdit edit(s, where);
            ModelDetail::OutputStore& output = edit.family(s.output);
            (void)edit.reserve(output.segments, 1);
            output.segments.push_back(std::move(segment));
            edit.commit();
        }

    } // namespace

    Model::OpenIntRefList
    Model::open_int_list(const IntSet& d, int max) {
        return record_int_list(_store, d, nullptr, max);
    }

    Model::OpenIntRefList
    Model::open_int_list(const IntSet& d, OpenIntVarList::Transition t, int max) {
        return record_int_list(_store, d, share_callback(std::move(t), "transition", "Model::open_int_list"), max);
    }

    Model::OpenIntRefList
    Model::open_int_list(int max) {
        return record_int_list(_store, IntSet(Int::Limits::min, Int::Limits::max), nullptr, max);
    }

    Model::OpenIntRefList
    Model::open_int_list(OpenIntVarList::Domain d, int max) {
        return record_int_list(_store, share_callback(std::move(d), "domain function", "Model::open_int_list"), nullptr,
                               max);
    }

    Model::OpenIntRefList
    Model::open_int_list(OpenIntVarList::Domain d, OpenIntVarList::Transition t, int max) {
        const char* where = "Model::open_int_list";
        return record_int_list(_store, share_callback(std::move(d), "domain function", where),
                               share_callback(std::move(t), "transition", where), max);
    }

    Model::OpenIntRefList
    Model::open_int_list(OpenIntVarList::Factory f, int max) {
        return record_int_list(_store, share_callback(std::move(f), "factory", "Model::open_int_list"), nullptr, max);
    }

    Model::OpenIntRefList
    Model::open_int_list(OpenIntVarList::Factory f, OpenIntVarList::Transition t, int max) {
        const char* where = "Model::open_int_list";
        return record_int_list(_store, share_callback(std::move(f), "factory", where),
                               share_callback(std::move(t), "transition", where), max);
    }

    Model::OpenBoolRefList
    Model::open_bool_list(int max) {
        return record_bool_list(_store, nullptr, nullptr, max);
    }

    Model::OpenBoolRefList
    Model::open_bool_list(OpenBoolVarList::Transition t, int max) {
        return record_bool_list(_store, nullptr, share_callback(std::move(t), "transition", "Model::open_bool_list"),
                                max);
    }

    Model::OpenBoolRefList
    Model::open_bool_list(OpenBoolVarList::Factory f, int max) {
        return record_bool_list(_store, share_callback(std::move(f), "factory", "Model::open_bool_list"), nullptr, max);
    }

    Model::OpenBoolRefList
    Model::open_bool_list(OpenBoolVarList::Factory f, OpenBoolVarList::Transition t, int max) {
        const char* where = "Model::open_bool_list";
        return record_bool_list(_store, share_callback(std::move(f), "factory", where),
                                share_callback(std::move(t), "transition", where), max);
    }

    void
    distinct(Model& model, OpenIntRefList x, IntPropLevel ipl) {
        record_operation(model, x, ModelOpenIntListUse::Distinct, 0, ipl, "distinct(Model,open)");
    }

    void
    rel(Model& model, OpenIntRefList x, IntRelType irt, IntPropLevel ipl) {
        const char* where = "rel(Model,open)";
        validate_relation(irt, where);
        record_operation(model, x, ModelOpenIntListUse::Rel, static_cast<std::uint32_t>(irt), ipl, where);
    }

    void
    precede(Model& model, OpenIntRefList x, int s, int t, IntPropLevel ipl) {
        const char* where = "precede(Model,open)";
        Int::Limits::check(s, where);
        Int::Limits::check(t, where);
        record_operation(model, x, ModelOpenIntListUse::Precede, ipl, where,
                         [s, t](ModelDetail::StoreEdit& edit, ModelDetail::OpenListStore& lists) {
                             return append_payload(edit, lists.precedences, IntArgs({s, t}));
                         });
    }

    void
    precede(Model& model, OpenIntRefList x, const IntArgs& c, IntPropLevel ipl) {
        const char* where = "precede(Model,open)";
        ModelDetail::Store& s = construction_store(Access::store(model), where);
        (void)validate_open_list(s, x, where);
        validate_propagation_level(ipl, where);
        // As native posting, fewer than two values post nothing.
        if (c.size() < 2)
            return;
        for (int value : c)
            Int::Limits::check(value, where);
        record_operation(model, x, ModelOpenIntListUse::Precede, ipl, where,
                         [&c](ModelDetail::StoreEdit& edit, ModelDetail::OpenListStore& lists) {
                             return append_payload(edit, lists.precedences, c);
                         });
    }

    void
    sequence(Model& model, OpenIntRefList x, const IntSet& s, int q, int l, int u, IntPropLevel ipl) {
        const char* where = "sequence(Model,open)";
        Int::Limits::check(s.min(), where);
        Int::Limits::check(s.max(), where);
        Int::Limits::check(q, where);
        Int::Limits::check(l, where);
        Int::Limits::check(u, where);
        if (q < 1)
            throw Int::OutOfLimits(where);
        record_operation(model, x, ModelOpenIntListUse::Sequence, ipl, where,
                         [&](ModelDetail::StoreEdit& edit, ModelDetail::OpenListStore& lists) {
                             return append_payload(edit, lists.sequences, ModelDetail::OpenListSequence{s, {q, l, u}});
                         });
    }

    void
    sliding_sum(Model& model, OpenIntRefList x, int q, int l, int u, IntPropLevel ipl) {
        const char* where = "sliding_sum(Model,open)";
        Int::Limits::check(q, where);
        Int::Limits::check(l, where);
        Int::Limits::check(u, where);
        if (q < 1)
            throw Int::OutOfLimits(where);
        record_operation(model, x, ModelOpenIntListUse::SlidingSum, ipl, where,
                         [&](ModelDetail::StoreEdit& edit, ModelDetail::OpenListStore& lists) {
                             return append_payload(edit, lists.sliding_sums, ModelDetail::OpenListWindow{q, l, u});
                         });
    }

    void
    min(Model& model, OpenIntRefList x, const Model::IntExpr& y, IntPropLevel ipl) {
        record_extremum(model, x, y, ModelOpenIntListUse::Min, ipl, "min(Model,open)");
    }

    void
    max(Model& model, OpenIntRefList x, const Model::IntExpr& y, IntPropLevel ipl) {
        record_extremum(model, x, y, ModelOpenIntListUse::Max, ipl, "max(Model,open)");
    }

    void
    extensional(Model& model, OpenIntRefList x, const DFA& dfa, IntPropLevel ipl) {
        record_operation(model, x, ModelOpenIntListUse::Extensional, ipl, "extensional(Model,open)",
                         [&dfa](ModelDetail::StoreEdit& edit, ModelDetail::OpenListStore& lists) {
                             return append_payload(edit, lists.automata, dfa);
                         });
    }

    void
    extensional(Model& model, OpenBoolRefList x, const DFA& dfa, IntPropLevel ipl) {
        record_operation(model, x, ModelOpenIntListUse::Extensional, ipl, "extensional(Model,open)",
                         [&dfa](ModelDetail::StoreEdit& edit, ModelDetail::OpenListStore& lists) {
                             return append_payload(edit, lists.automata, dfa);
                         });
    }

    void
    branch(Model& model, OpenIntRefList x, const TieBreak<IntVarBranch>& variable_selection,
           const IntValBranch& value_selection, IntBranchFilter filter, IntVarValPrint print) {
        record_branch<IntVar>(model, x, variable_selection, value_selection, std::move(filter), std::move(print),
                              "branch(Model,open)");
    }

    void
    branch(Model& model, OpenIntRefList x) {
        branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
    }

    void
    branch(Model& model, OpenBoolRefList x, const TieBreak<BoolVarBranch>& variable_selection,
           const BoolValBranch& value_selection, BoolBranchFilter filter, BoolVarValPrint print) {
        record_branch<BoolVar>(model, x, variable_selection, value_selection, std::move(filter), std::move(print),
                               "branch(Model,open)");
    }

    void
    branch(Model& model, OpenBoolRefList x) {
        branch(model, x, BOOL_VAR_NONE(), BOOL_VAL_MIN());
    }

    void
    output(Model& model, OpenIntRefList x, const ModelOutputFormat& format) {
        record_output(model, x, ModelOutputKind::OpenIntList, format);
    }

    void
    output(Model& model, OpenBoolRefList x, const ModelOutputFormat& format) {
        record_output(model, x, ModelOutputKind::OpenBoolList, format);
    }

} // namespace Gecode

// STATISTICS: model-any
