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
#ifndef GECODE_MODEL_POSTING_INTERNAL_HPP
#define GECODE_MODEL_POSTING_INTERNAL_HPP

#include <gecode/model/model-internal.hpp>

#include <cassert>
#include <cstring>
#include <iterator>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

namespace Gecode::ModelDetail {

    /// Checks every reified posting performs before it changes the store.
    struct ReificationValidator {
        /**
         * Throw ModelInvalidArgument unless \a reification has a supported
         * mode and either a true/false literal or a Boolean control of \a s.
         */
        static void
        validate(const Store& s, const Model::Reify& reification, const char* location) {
            if (Access::mode(reification) > std::to_underlying(RM_RIMP))
                throw ModelInvalidArgument(std::string(location) + ": unsupported reification mode");
            if (Access::literal(reification) > 2)
                throw ModelInvalidArgument(std::string(location) + ": invalid reification literal");
            if (Access::literal(reification) == 0)
                construction_validate<BoolFamily>(s, Access::control(reification), location);
        }
        /// Validate \a reification against the construction store of \a model.
        static void
        validate(Model& model, const Model::Reify& reification, const char* location) {
            validate(construction_store(Access::store(model), location), reification, location);
        }
    };

    /**
     * Construction checks and recording helpers shared by the posting
     * sources. Each posting source makes them visible in namespace Gecode
     * with a using-directive. Element index checks and order recording are
     * here because the set posting reuses them.
     */
    namespace Posting {
        template <class Enum>
        std::make_unsigned_t<std::underlying_type_t<Enum>>
        enum_representation(const Enum& value) noexcept {
            std::underlying_type_t<Enum> raw;
            std::memcpy(&raw, &value, sizeof(raw));
            return static_cast<std::make_unsigned_t<std::underlying_type_t<Enum>>>(raw);
        }
        using ModelDetail::construction_store;

        /// Return a view of \a values when \a given, and no view otherwise.
        template <class T>
        std::optional<std::span<const T>>
        optional_view(bool given, const Pool<T>& values) {
            if (!given)
                return std::nullopt;
            return view(values);
        }
        using ModelDetail::handle_index;
        inline void
        validate_int(const ModelDetail::Store& s, std::uint64_t id, const char* location) {
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, id, location);
        }
        inline void
        validate_bool(const ModelDetail::Store& s, std::uint64_t id, const char* location) {
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, id, location);
        }
        /// Append the local indexes of \a handles to \a pool.
        template <class Handles>
        void
        append_indexes(ModelDetail::Pool<std::uint32_t>& pool, const Handles& handles) {
            for (const auto& handle : handles)
                pool.push_back(ModelDetail::handle_index(handle.id()));
        }
        /// Throw ModelInvalidArgument unless \a ipl is a valid propagation level.
        inline void
        validate_propagation_level(IntPropLevel ipl, const char* location) {
            if (!ModelDetail::valid_propagation_level(enum_representation(ipl)))
                throw ModelInvalidArgument(std::string(location) + ": unsupported propagation level");
        }
        /// Throw ModelInvalidArgument unless \a relation is an IntRelType.
        inline void
        validate_relation(IntRelType relation, const char* location) {
            if (enum_representation(relation) > static_cast<unsigned int>(IRT_GR))
                throw ModelInvalidArgument(std::string(location) + ": unsupported relation type");
        }
#ifdef GECODE_HAS_FLOAT_VARS
        /// Throw ModelInvalidArgument unless \a relation is a FloatRelType.
        inline void
        validate_relation(FloatRelType relation, const char* location) {
            if (enum_representation(relation) > static_cast<unsigned int>(FRT_GR))
                throw ModelInvalidArgument(std::string(location) + ": unsupported relation type");
        }
        inline void
        validate_float(const ModelDetail::Store& s, std::uint64_t id, const char* location) {
            ModelDetail::construction_validate<ModelDetail::FloatFamily>(s, id, location);
        }
#endif
#ifdef GECODE_HAS_SET_VARS
        inline void
        validate_set(const ModelDetail::Store& s, std::uint64_t id, const char* location) {
            ModelDetail::construction_validate<ModelDetail::SetFamily>(s, id, location);
        }
#endif

        /**
         * Throw Int::OutOfLimits unless the \a count indices starting at
         * \a offset are integer values.
         */
        inline void
        validate_element_indices(int offset, std::size_t count, const char* location) {
            Int::Limits::check(offset, location);
            Int::Limits::check(static_cast<long long>(offset) + static_cast<long long>(count) - 1, location);
        }

        /**
         * Throw Int::OutOfLimits unless \a offset and the \a count selectors
         * of an integer element, which picks entry selector + \a offset, are
         * integer values.
         */
        inline void
        validate_element_selectors(int offset, std::size_t count, const char* location) {
            Int::Limits::check(offset, location);
            validate_element_indices(-offset, count, location);
        }

        /// The selector state index of a branching without state.
        constexpr std::uint32_t no_branch_state = std::numeric_limits<std::uint32_t>::max();

        /// The last selection code that native posting knows for the
        /// selector type \a Branch, and what it throws for any other code.
        template <class Branch>
        struct SelectorTraits;
        template <>
        struct SelectorTraits<IntVarBranch> {
            static constexpr IntVarBranch::Select last = IntVarBranch::SEL_REGRET_MAX_MAX;
            using Unknown = Int::UnknownBranching;
        };
        template <>
        struct SelectorTraits<IntValBranch> {
            static constexpr IntValBranch::Select last = IntValBranch::SEL_SOLUTION_RND;
            using Unknown = Int::UnknownBranching;
        };
        template <>
        struct SelectorTraits<IntAssign> {
            static constexpr IntAssign::Select last = IntAssign::SEL_VAL_COMMIT;
            using Unknown = Int::UnknownBranching;
        };
        template <>
        struct SelectorTraits<BoolVarBranch> {
            static constexpr BoolVarBranch::Select last = BoolVarBranch::SEL_CHB_MAX;
            using Unknown = Int::UnknownBranching;
        };
        template <>
        struct SelectorTraits<BoolValBranch> {
            static constexpr BoolValBranch::Select last = BoolValBranch::SEL_SOLUTION_RND;
            using Unknown = Int::UnknownBranching;
        };
        template <>
        struct SelectorTraits<BoolAssign> {
            static constexpr BoolAssign::Select last = BoolAssign::SEL_VAL_COMMIT;
            using Unknown = Int::UnknownBranching;
        };
#ifdef GECODE_HAS_SET_VARS
        template <>
        struct SelectorTraits<SetVarBranch> {
            static constexpr SetVarBranch::Select last = SetVarBranch::SEL_CHB_SIZE_MAX;
            using Unknown = Set::UnknownBranching;
        };
        template <>
        struct SelectorTraits<SetValBranch> {
            static constexpr SetValBranch::Select last = SetValBranch::SEL_SOLUTION_RND_EXC;
            using Unknown = Set::UnknownBranching;
        };
        template <>
        struct SelectorTraits<SetAssign> {
            static constexpr SetAssign::Select last = SetAssign::SEL_VAL_COMMIT;
            using Unknown = Set::UnknownBranching;
        };
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        template <>
        struct SelectorTraits<FloatVarBranch> {
            static constexpr FloatVarBranch::Select last = FloatVarBranch::SEL_CHB_SIZE_MAX;
            using Unknown = Float::UnknownBranching;
        };
        template <>
        struct SelectorTraits<FloatValBranch> {
            static constexpr FloatValBranch::Select last = FloatValBranch::SEL_SOLUTION_SPLIT_RND;
            using Unknown = Float::UnknownBranching;
        };
        template <>
        struct SelectorTraits<FloatAssign> {
            static constexpr FloatAssign::Select last = FloatAssign::SEL_VAL_COMMIT;
            using Unknown = Float::UnknownBranching;
        };
#endif

        /// Throw what native posting throws unless it knows the selection
        /// code of \a branch, before any narrowing of the code.
        template <class Branch>
        void
        check_selector_code(const Branch& branch, const char* where) {
            const auto code = std::to_underlying(branch.select());
            if (code < 0 || code > std::to_underlying(SelectorTraits<Branch>::last))
                throw typename SelectorTraits<Branch>::Unknown(where);
        }

        /**
         * Encode the native variable selector \a branch of \a family, which
         * must carry no prebuilt AFC, action or CHB object. A merit selector
         * needs a merit function.
         */
        template <class VarBranch>
        ModelDetail::EncodedSelector
        encode_var_selector(const VarBranch& branch, const char* family, const char* where) {
            check_selector_code(branch, where);
            const auto selection = static_cast<unsigned char>(branch.select());
            if (branch.afc() || branch.action() || branch.chb())
                throw ModelInvalidArgument(std::string(where) + ": prebuilt " + family +
                                           " selector state is unsupported");
            if (ModelDetail::is_merit_selection(selection) && !branch.merit())
                throw ModelInvalidArgument(std::string(where) + ": " + family +
                                           " merit selector without a merit function");
            ModelDetail::EncodedSelector encoded;
            encoded.selection = selection;
            encoded.state_kind = ModelDetail::variable_selection_state(selection);
            if (encoded.state_kind == ModelDetail::BranchStateKind::Decay)
                encoded.decay = branch.decay();
            else if (encoded.state_kind == ModelDetail::BranchStateKind::Seed)
                encoded.random = branch.rnd();
            return encoded;
        }

        /**
         * Encode the selectors of \a branches that native posting uses: a
         * selector without choice or with a generator ends the tiebreak.
         * Throw UnsupportedLastConflict for last-conflict selection beyond
         * \a support, as native posting does.
         */
        template <class VarBranch>
        ModelDetail::EncodedVarBranch
        encode_var_branch(const TieBreak<VarBranch>& branches, const char* family,
                          ModelDetail::LastConflictSupport support, const char* where) {
            check_last_conflict_tie_break(branches, where);
            if (support == ModelDetail::LastConflictSupport::None && branches.a.last_conflict() > 0)
                throw UnsupportedLastConflict(where);
            const VarBranch* selectors[] = {&branches.a, &branches.b, &branches.c, &branches.d};
            static_assert(std::size(selectors) == ModelDetail::max_tiebreak_selectors);
            ModelDetail::EncodedVarBranch encoded;
            for (const VarBranch* selector : selectors) {
                if (encoded.count > 0 && selector->select() == VarBranch::SEL_NONE)
                    break;
                encoded.selectors[encoded.count++] = encode_var_selector(*selector, family, where);
                if (selector->select() == VarBranch::SEL_NONE || selector->select() == VarBranch::SEL_RND)
                    break;
            }
            return encoded;
        }

        /**
         * Encode the native value selector \a branch of \a family with
         * selection code \a selection; \a state classifies the code. A
         * value selector with functions needs a value function.
         */
        template <class ValBranch>
        ModelDetail::EncodedSelector
        encode_value_selector(const ValBranch& branch, unsigned char selection,
                              ModelDetail::BranchStateKind (*state)(unsigned char), const char* family,
                              const char* where) {
            check_selector_code(branch, where);
            if (branch.select() == ValBranch::SEL_VAL_COMMIT && !branch.val())
                throw ModelInvalidArgument(std::string(where) + ": " + family +
                                           " value selector without a value function");
            ModelDetail::EncodedSelector encoded;
            encoded.selection = selection;
            encoded.state_kind = state(selection);
            if (encoded.state_kind == ModelDetail::BranchStateKind::Seed)
                encoded.random = branch.rnd();
            return encoded;
        }

        /// Encode the native assignment \a assign of \a family, whose value
        /// selection codes \a state classifies.
        template <class Assign>
        ModelDetail::EncodedSelector
        encode_assign(const Assign& assign, ModelDetail::BranchStateKind (*state)(unsigned char), const char* family,
                      const char* where) {
            const auto selection =
                static_cast<unsigned char>(ModelDetail::assign_flag | std::to_underlying(assign.select()));
            return encode_value_selector(assign, selection, state, family, where);
        }

        /// Return the number of selector states that \a variables and \a value keep.
        inline unsigned int
        branch_state_count(const ModelDetail::EncodedVarBranch& variables, const ModelDetail::EncodedSelector& value) {
            unsigned int count = value.state_kind != ModelDetail::BranchStateKind::None;
            for (unsigned int i = 0; i < variables.count; i++)
                count += variables.selectors[i].state_kind != ModelDetail::BranchStateKind::None;
            return count;
        }

        /**
         * Append the selector states of \a variables, then of \a value, within
         * \a edit and return the index of the first, or no_branch_state when
         * no selector keeps one.
         */
        inline std::uint32_t
        append_branch_states(ModelDetail::StoreEdit& edit, ModelDetail::Store& s,
                             const ModelDetail::EncodedVarBranch& variables,
                             const ModelDetail::EncodedSelector& value) {
            const unsigned int count = branch_state_count(variables, value);
            if (count == 0)
                return no_branch_state;
            auto& states = edit.family(s.branch_states).selectors;
            const std::uint32_t first = edit.reserve(states, count);
            for (unsigned int i = 0; i <= variables.count; i++) {
                const ModelDetail::EncodedSelector& selector = i < variables.count ? variables.selectors[i] : value;
                if (selector.state_kind != ModelDetail::BranchStateKind::None)
                    states.push_back({selector.decay, selector.random});
            }
            return first;
        }

        /// Return the solution values of \a value, or an uninitialized handle.
        template <class Var, class ValBranch>
        ModelDetail::SolutionValuesOf<Var>::Type
        solution_values_of(const ValBranch& value) {
            if constexpr (requires { value.solution_values(); })
                return value.solution_values();
            else
                return {};
        }

        /**
         * Return the functions of a branching with the first \a count
         * selectors of \a variables, \a value, \a filter and \a print, or
         * null when none carries one. They include the last-conflict size
         * of the first selector and the solution values of \a value.
         * Selectors that native tiebreak truncation drops contribute
         * nothing.
         */
        template <class Var, class VarBranch, class ValBranch>
        std::shared_ptr<const ModelDetail::BranchFunctions<Var>>
        make_branch_functions(const TieBreak<VarBranch>& variables, unsigned int count, const ValBranch& value,
                              typename BranchTraits<Var>::Filter filter, ModelDetail::BranchPrint<Var> print) {
            const VarBranch* selectors[] = {&variables.a, &variables.b, &variables.c, &variables.d};
            static_assert(std::size(selectors) == ModelDetail::max_tiebreak_selectors);
            const int last_conflict = count > 0 ? variables.a.last_conflict() : 0;
            typename ModelDetail::SolutionValuesOf<Var>::Type solution_values = solution_values_of<Var>(value);
            bool carried = value.val() || value.commit() || filter || print || last_conflict > 0 ||
                           static_cast<bool>(solution_values);
            for (unsigned int i = 0; i < count; i++)
                carried = carried || selectors[i]->merit() || selectors[i]->tbl();
            if (!carried)
                return nullptr;
            auto functions = std::make_shared<ModelDetail::BranchFunctions<Var>>();
            for (unsigned int i = 0; i < count; i++) {
                functions->merits[i] = selectors[i]->merit();
                functions->tbls[i] = selectors[i]->tbl();
            }
            functions->value = value.val();
            functions->commit = value.commit();
            functions->filter = std::move(filter);
            functions->print = std::move(print);
            functions->last_conflict = last_conflict;
            functions->solution_values = std::move(solution_values);
            return functions;
        }

        /**
         * Store \a entry, when given, for branch record \a record in the
         * per-record \a pool within \a edit. The pool grows to the record,
         * leaving earlier records without an entry.
         */
        template <class Entry>
        void
        record_branch_entry(ModelDetail::StoreEdit& edit, Pool<std::shared_ptr<const Entry>>& pool,
                            std::uint32_t record, std::shared_ptr<const Entry> entry) {
            assert(entry);
            assert(pool.size() <= record);
            (void)edit.reserve(pool, record + 1 - pool.size());
            pool.resize(record, nullptr);
            pool.push_back(std::move(entry));
        }

        /// Store \a functions, when given, for branch record \a record of
        /// the family of \a Var within \a edit.
        template <class Var>
        void
        record_branch_functions(ModelDetail::StoreEdit& edit, ModelDetail::Store& s, std::uint32_t record,
                                std::shared_ptr<const ModelDetail::BranchFunctions<Var>> functions) {
            if (functions)
                record_branch_entry(edit, ModelDetail::branch_function_pool<Var>(edit.family(s.custom)), record,
                                    std::move(functions));
        }

        /// Store \a symmetries, when given, for branch record \a record of
        /// the family of \a Var within \a edit.
        template <class Var>
        void
        record_branch_symmetries(ModelDetail::StoreEdit& edit, ModelDetail::Store& s, std::uint32_t record,
                                 std::shared_ptr<const ModelDetail::BranchSymmetries> symmetries) {
            if (symmetries)
                record_branch_entry(edit, ModelDetail::branch_symmetry_pool<Var>(edit.family(s.custom)), record,
                                    std::move(symmetries));
        }

        /**
         * Return the symmetries \a symmetries of a branching over
         * \a variables of \a s, resolved to branch positions (in
         * branch-symmetry.cpp). Throws Int::LDSBUnbranchedVariable for a
         * variable outside \a variables, as native posting does.
         */
        std::shared_ptr<const ModelDetail::BranchSymmetries>
        resolve_branch_symmetries(const ModelDetail::Store& s, const Model::IntExprArgs& variables,
                                  const ModelSymmetries& symmetries, const char* where);
        std::shared_ptr<const ModelDetail::BranchSymmetries>
        resolve_branch_symmetries(const ModelDetail::Store& s, const Model::BoolExprArgs& variables,
                                  const ModelSymmetries& symmetries, const char* where);
#ifdef GECODE_HAS_SET_VARS
        std::shared_ptr<const ModelDetail::BranchSymmetries>
        resolve_branch_symmetries(const ModelDetail::Store& s, const Model::SetExprArgs& variables,
                                  const ModelSymmetries& symmetries, const char* where);
#endif

        /// Copy the selection codes of \a variables to \a selections.
        inline void
        copy_selections(const ModelDetail::EncodedVarBranch& variables,
                        unsigned char (&selections)[ModelDetail::max_tiebreak_selectors]) {
            for (unsigned int i = 0; i < ModelDetail::max_tiebreak_selectors; i++)
                selections[i] = i < variables.count ? variables.selectors[i].selection : 0;
        }

        /**
         * Record a branching over the nonempty \a variables, whose identities
         * \a identity returns, into the branch pools of \a family. It is a
         * completion branching when \a completion holds, and uses LDSB over
         * \a symmetries when given.
         */
        template <class Var, class Family, class Exprs, class Expr>
        void
        record_family_branch(ModelDetail::Store& s, Family& family, ModelDetail::OperationKind kind,
                             const Exprs& variables, std::uint64_t (*identity)(const Expr&, const char*),
                             const ModelDetail::EncodedVarBranch& variable_selection,
                             const ModelDetail::EncodedSelector& value_selection,
                             std::shared_ptr<const ModelDetail::BranchFunctions<Var>> functions, bool completion,
                             const std::shared_ptr<const ModelDetail::BranchSymmetries>& symmetries,
                             const char* where) {
            if (completion && functions)
                throw ModelInvalidArgument(std::string(where) + ": completion branching with functions is unsupported");
            assert(!completion || !symmetries);
            const std::size_t size = static_cast<std::size_t>(variables.size());
            ModelDetail::StoreEdit edit(s, where);
            const std::uint32_t state = append_branch_states(edit, s, variable_selection, value_selection);
            const std::uint32_t first = edit.reserve(family.branch_variables, size);
            for (const Expr& variable : variables)
                family.branch_variables.push_back(handle_index(identity(variable, where)));
            const std::uint32_t record = edit.reserve(family.branches, 1);
            record_branch_functions(edit, s, record, std::move(functions));
#ifdef GECODE_HAS_SET_VARS
            if constexpr (std::is_same_v<Var, SetVar>)
                record_branch_symmetries<Var>(edit, s, record, symmetries);
#endif
            typename std::remove_reference_t<decltype(family.branches)>::value_type r{};
            r.first = first;
            r.count = static_cast<std::uint32_t>(size);
            r.state_index = state;
            copy_selections(variable_selection, r.variable_selections);
            r.variable_count = variable_selection.count;
            r.value_selection = value_selection.selection;
            r.completion = static_cast<unsigned char>(completion);
            family.branches.push_back(r);
            (void)edit.append_operation(kind, record);
            edit.commit();
        }

        /// Record an integer global constraint of \a kind (in int-global.cpp).
        void record_int_global(std::unique_ptr<ModelDetail::Store>& model_store, ModelDetail::IntGlobalKind kind,
                               std::span<const IntRef> x, std::span<const BoolRef> presences, std::span<const int> data,
                               IntRef result, IntPropLevel p, const char* location);

        template <class Variables>
        void
        check_order_width(const Variables& x, const Variables& y, const char* where) {
            if (x.size() != y.size())
                throw Int::ArgumentSizeMismatch(where);
            if (x.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(std::string(where) + ": array too large");
        }

        template <class V>
        void
        record_order(Model& m, std::span<const V> a, std::span<const V> b, std::span<const BoolRef> presence,
                     ModelDetail::OrderOpcode opcode, ModelDetail::OrderKind kind, int offset, IntPropLevel p,
                     const char* where, int second_duration = 0) {
            if (a.size() > static_cast<std::size_t>(INT_MAX) || b.size() > static_cast<std::size_t>(INT_MAX) ||
                presence.size() > static_cast<std::size_t>(INT_MAX))
                throw ModelLimitExceeded(std::string(where) + ": array too large");
            ModelDetail::Store& s = construction_store(Access::store(m), where);
            validate_propagation_level(p, where);
            for (const auto& v : a) {
                if constexpr (std::is_same_v<V, IntRef>)
                    validate_int(s, v.id(), where);
                else if constexpr (std::is_same_v<V, BoolRef>)
                    validate_bool(s, v.id(), where);
#ifdef GECODE_HAS_SET_VARS
                else
                    validate_set(s, v.id(), where);
#endif
            }
            for (const auto& v : b) {
                if constexpr (std::is_same_v<V, IntRef>)
                    validate_int(s, v.id(), where);
                else if constexpr (std::is_same_v<V, BoolRef>)
                    validate_bool(s, v.id(), where);
#ifdef GECODE_HAS_SET_VARS
                else
                    validate_set(s, v.id(), where);
#endif
            }
            for (const auto& v : presence)
                validate_bool(s, v.id(), where);
            if (opcode == ModelDetail::OrderOpcode::TaskOrder) {
                Int::Limits::nonnegative(offset, where);
                Int::Limits::nonnegative(second_duration, where);
                Int::Limits::check(static_cast<long long>(s.int_domains[handle_index(a[0].id())].max) + offset, where);
                Int::Limits::check(static_cast<long long>(s.int_domains[handle_index(a[1].id())].max) + second_duration,
                                   where);
            }
            ModelDetail::StoreEdit edit(s, where);
            auto& orders = edit.family(s.globals).orders;
            auto& pool = kind == ModelDetail::OrderKind::Integer   ? orders.integers
                         : kind == ModelDetail::OrderKind::Boolean ? orders.booleans
                                                                   : orders.sets;
            const std::uint32_t first = edit.reserve(pool, a.size() + b.size());
            for (const auto& v : a)
                pool.push_back(handle_index(v.id()));
            for (const auto& v : b)
                pool.push_back(handle_index(v.id()));
            const std::uint32_t presences = edit.reserve(orders.presences, presence.size());
            for (const auto& v : presence)
                orders.presences.push_back(handle_index(v.id()));
            const std::uint32_t record = edit.reserve(orders.records, 1);
            const auto second = static_cast<std::uint32_t>(first + a.size());
            orders.records.push_back({first, static_cast<std::uint32_t>(a.size()), second,
                                      static_cast<std::uint32_t>(b.size()), static_cast<std::uint32_t>(pool.size()), 0,
                                      presences, static_cast<std::uint32_t>(presence.size()), offset, opcode, kind,
                                      static_cast<unsigned char>(presence.empty() ? 0 : 1),
                                      static_cast<unsigned char>(p), second_duration});
            (void)edit.append_operation(ModelDetail::OperationKind::Order, record);
            edit.commit();
        }
    } // namespace Posting

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
