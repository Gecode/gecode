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
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace ModelDetail {

        EncodedVarBranch
        encode_int_var_branch(const TieBreak<IntVarBranch>& branches, LastConflictSupport support, const char* where) {
            return encode_var_branch(branches, "integer", support, where);
        }

        EncodedSelector
        encode_int_val_branch(const IntValBranch& branch, const char* where) {
            return encode_value_selector(branch, static_cast<unsigned char>(branch.select()), int_value_state,
                                         "integer", where);
        }

        EncodedVarBranch
        encode_bool_var_branch(const TieBreak<BoolVarBranch>& branches, LastConflictSupport support,
                               const char* where) {
            return encode_var_branch(branches, "Boolean", support, where);
        }

        EncodedSelector
        encode_bool_val_branch(const BoolValBranch& branch, const char* where) {
            return encode_value_selector(branch, static_cast<unsigned char>(branch.select()), bool_value_state,
                                         "Boolean", where);
        }

        void
        check_last_conflict_values(const TieBreak<IntVarBranch>& variables, const IntValBranch& values,
                                   const char* where) {
            if (variables.a.last_conflict() > 0 &&
                (values.select() == IntValBranch::SEL_VALUES_MIN || values.select() == IntValBranch::SEL_VALUES_MAX))
                throw UnsupportedLastConflict(where);
        }

    } // namespace ModelDetail

    using ModelDetail::EncodedSelector;
    using ModelDetail::EncodedVarBranch;

    namespace {
        /// Return the variable identity of branching operand \a variable.
        std::uint64_t
        branch_identity(const Model::IntExpr& variable, const char* where) {
            return ModelDetail::IntIdentity::extract(variable, where).id();
        }
        std::uint64_t
        branch_identity(const Model::BoolExpr& variable, const char* where) {
            return ModelDetail::BoolIdentity::extract(variable, where).id();
        }

        /// The branching operands of the integer or Boolean family of \a Var.
        template <class Var>
        using BranchExprArgs = std::conditional_t<std::is_same_v<Var, IntVar>, Model::IntExprArgs, Model::BoolExprArgs>;

        /// Return where a branching, with LDSB when \a symmetries, may use last-conflict selection.
        ModelDetail::LastConflictSupport
        last_conflict_support(const ModelSymmetries* symmetries) {
            return symmetries ? ModelDetail::LastConflictSupport::None : ModelDetail::LastConflictSupport::First;
        }

        /**
         * Record a branching over the identities \a variables of the family
         * of \a Var with \a functions, and with LDSB over \a symmetries when
         * given; no integer variable selectors mark the scalar native
         * assignment.
         */
        template <class Var>
        void
        record_branch(ModelDetail::Store& s, const BranchExprArgs<Var>& variables,
                      const EncodedVarBranch& variable_selection, const EncodedSelector& value_selection,
                      std::shared_ptr<const ModelDetail::BranchFunctions<Var>> functions,
                      const ModelSymmetries* symmetries, const char* where) {
            for (const auto& variable : variables) {
                const std::uint64_t id = branch_identity(variable, where);
                if constexpr (std::is_same_v<Var, IntVar>)
                    validate_int(s, id, where);
                else
                    validate_bool(s, id, where);
            }
            auto resolved = symmetries ? resolve_branch_symmetries(s, variables, *symmetries, where) : nullptr;
            const std::size_t size = static_cast<std::size_t>(variables.size());
            auto& members = ModelDetail::branch_variables<Var>(s);
            auto& records = ModelDetail::branch_records<Var>(s);
            ModelDetail::StoreEdit edit(s, where);
            const std::uint32_t state = append_branch_states(edit, s, variable_selection, value_selection);
            const std::uint32_t first = edit.reserve(members, size);
            for (const auto& variable : variables)
                members.push_back(handle_index(branch_identity(variable, where)));
            if (functions)
                for (const auto& merit : functions->merits)
                    ModelDetail::validate_merit_variables(s, merit.template target<ModelDetail::DeclaredMerit>(),
                                                          {members.data() + first, size}, where);
            const std::uint32_t record = edit.reserve(records, 1);
            record_branch_functions(edit, s, record, std::move(functions));
            record_branch_symmetries<Var>(edit, s, record, std::move(resolved));
            typename std::remove_reference_t<decltype(records)>::value_type r{};
            r.first = first;
            r.count = static_cast<std::uint32_t>(size);
            r.state_index = state;
            copy_selections(variable_selection, r.variable_selections);
            r.variable_count = variable_selection.count;
            r.value_selection = value_selection.selection;
            records.push_back(r);
            (void)edit.append_operation(std::is_same_v<Var, IntVar> ? ModelDetail::OperationKind::IntBranch
                                                                    : ModelDetail::OperationKind::BoolBranch,
                                        record);
            edit.commit();
        }

        /// Record a branching over \a Var, with LDSB over \a symmetries when given.
        template <class Var, class VarBranch, class ValBranch, class Filter, class Print>
        void
        record_branching(Model& model, const BranchExprArgs<Var>& variables,
                         const TieBreak<VarBranch>& variable_selection, const ValBranch& value_selection, Filter filter,
                         Print print, const ModelSymmetries* symmetries, const char* where) {
            ModelDetail::Store& s = construction_store(Access::store(model), where);
            EncodedVarBranch vars;
            EncodedSelector values;
            if constexpr (std::is_same_v<Var, IntVar>) {
                vars = ModelDetail::encode_int_var_branch(variable_selection, last_conflict_support(symmetries), where);
                ModelDetail::check_last_conflict_values(variable_selection, value_selection, where);
                ModelDetail::validate_declared_merits(s, variable_selection, vars.count, where);
                values = ModelDetail::encode_int_val_branch(value_selection, where);
            } else {
                vars =
                    ModelDetail::encode_bool_var_branch(variable_selection, last_conflict_support(symmetries), where);
                ModelDetail::validate_declared_merits(s, variable_selection, vars.count, where);
                values = ModelDetail::encode_bool_val_branch(value_selection, where);
            }
            record_branch<Var>(s, variables, vars, values,
                               make_branch_functions<Var>(variable_selection, vars.count, value_selection,
                                                          std::move(filter), std::move(print)),
                               symmetries, where);
        }

        /// Throw Int::LDSBBadValueSelection unless native LDSB accepts \a values.
        void
        validate_ldsb_values(const IntValBranch& values, const char* where) {
            switch (values.select()) {
            case IntValBranch::SEL_SPLIT_MIN:
            case IntValBranch::SEL_SPLIT_MAX:
            case IntValBranch::SEL_RANGE_MIN:
            case IntValBranch::SEL_RANGE_MAX:
            case IntValBranch::SEL_VALUES_MIN:
            case IntValBranch::SEL_VALUES_MAX:
                throw Int::LDSBBadValueSelection(where);
            case IntValBranch::SEL_VAL_COMMIT:
                if (values.commit())
                    throw Int::LDSBBadValueSelection(where);
                break;
            default:
                break;
            }
        }

        /// Throw UnsupportedLastConflict if any selection of \a vars uses last conflict, as native LDSB does first.
        template <class VarBranch>
        void
        reject_ldsb_last_conflict(const TieBreak<VarBranch>& vars, const char* where) {
            if (vars.a.last_conflict() > 0 || vars.b.last_conflict() > 0 || vars.c.last_conflict() > 0 ||
                vars.d.last_conflict() > 0)
                throw UnsupportedLastConflict(where);
        }

        /// Throw Int::LDSBBadValueSelection unless native LDSB accepts \a values.
        void
        validate_ldsb_values(const BoolValBranch& values, const char* where) {
            if (values.select() == BoolValBranch::SEL_VAL_COMMIT && values.commit())
                throw Int::LDSBBadValueSelection(where);
        }
    } // namespace

    void
    branch(Model& model, const Model::IntExprArgs& variables, const TieBreak<IntVarBranch>& variable_selection,
           const IntValBranch& value_selection, IntBranchFilter filter, IntVarValPrint print) {
        record_branching<IntVar>(model, variables, variable_selection, value_selection, std::move(filter),
                                 std::move(print), nullptr, "branch(Model,int)");
    }

    void
    branch(Model& model, const Model::IntExprArgs& variables, const TieBreak<IntVarBranch>& variable_selection,
           const IntValBranch& value_selection, const ModelSymmetries& symmetries, IntBranchFilter filter,
           IntVarValPrint print) {
        const char* where = "branch(Model,int,symmetries)";
        reject_ldsb_last_conflict(variable_selection, where);
        validate_ldsb_values(value_selection, where);
        record_branching<IntVar>(model, variables, variable_selection, value_selection, std::move(filter),
                                 std::move(print), &symmetries, where);
    }

    void
    assign(Model& model, const Model::IntExprArgs& variables, const TieBreak<IntVarBranch>& variable_selection,
           const IntAssign& value_selection, IntBranchFilter filter, IntVarValPrint print) {
        const char* where = "assign(Model,int)";
        ModelDetail::Store& s = construction_store(Access::store(model), where);
        const EncodedVarBranch vars =
            ModelDetail::encode_int_var_branch(variable_selection, ModelDetail::LastConflictSupport::None, where);
        ModelDetail::validate_declared_merits(s, variable_selection, vars.count, where);
        const EncodedSelector values =
            encode_assign(value_selection, ModelDetail::int_value_state, "integer assignment", where);
        record_branch<IntVar>(s, variables, vars, values,
                              make_branch_functions<IntVar>(variable_selection, vars.count, value_selection,
                                                            std::move(filter), std::move(print)),
                              nullptr, where);
    }

    void
    assign(Model& model, Model::IntExpr expression, const IntAssign& value_selection, IntVarValPrint print) {
        const char* where = "assign(Model,int)";
        const EncodedSelector values =
            encode_assign(value_selection, ModelDetail::int_value_state, "integer assignment", where);
        const IntRef variable = ModelDetail::IntIdentity::require(std::move(expression), where);
        ModelDetail::Store& s = construction_store(Access::store(model), where);
        record_branch<IntVar>(
            s, {variable}, EncodedVarBranch{}, values,
            make_branch_functions<IntVar>(TieBreak<IntVarBranch>(), 0, value_selection, nullptr, std::move(print)),
            nullptr, where);
    }

    void
    branch(Model& model, Model::IntExpr variable, const IntValBranch& value_selection, IntVarValPrint print) {
        branch(model, Model::IntExprArgs{std::move(variable)}, INT_VAR_NONE(), value_selection, nullptr,
               std::move(print));
    }

    void
    branch(Model& model, const Model::BoolExprArgs& variables, const TieBreak<BoolVarBranch>& variable_selection,
           const BoolValBranch& value_selection, BoolBranchFilter filter, BoolVarValPrint print) {
        record_branching<BoolVar>(model, variables, variable_selection, value_selection, std::move(filter),
                                  std::move(print), nullptr, "branch(Model,bool)");
    }

    void
    branch(Model& model, const Model::BoolExprArgs& variables, const TieBreak<BoolVarBranch>& variable_selection,
           const BoolValBranch& value_selection, const ModelSymmetries& symmetries, BoolBranchFilter filter,
           BoolVarValPrint print) {
        const char* where = "branch(Model,bool,symmetries)";
        reject_ldsb_last_conflict(variable_selection, where);
        validate_ldsb_values(value_selection, where);
        record_branching<BoolVar>(model, variables, variable_selection, value_selection, std::move(filter),
                                  std::move(print), &symmetries, where);
    }

    void
    branch(Model& model, Model::BoolExpr variable, const BoolValBranch& value_selection, BoolVarValPrint print) {
        branch(model, Model::BoolExprArgs{std::move(variable)}, BOOL_VAR_NONE(), value_selection, nullptr,
               std::move(print));
    }

    void
    assign(Model& model, const Model::BoolExprArgs& variables, const TieBreak<BoolVarBranch>& variable_selection,
           const BoolAssign& value_selection, BoolBranchFilter filter, BoolVarValPrint print) {
        const char* where = "assign(Model,bool)";
        ModelDetail::Store& s = construction_store(Access::store(model), where);
        const EncodedVarBranch vars =
            ModelDetail::encode_bool_var_branch(variable_selection, ModelDetail::LastConflictSupport::None, where);
        ModelDetail::validate_declared_merits(s, variable_selection, vars.count, where);
        const EncodedSelector values =
            encode_assign(value_selection, ModelDetail::bool_value_state, "Boolean assignment", where);
        record_branch<BoolVar>(s, variables, vars, values,
                               make_branch_functions<BoolVar>(variable_selection, vars.count, value_selection,
                                                              std::move(filter), std::move(print)),
                               nullptr, where);
    }

    void
    assign(Model& model, Model::BoolExpr variable, const BoolAssign& value_selection, BoolVarValPrint print) {
        assign(model, Model::BoolExprArgs{std::move(variable)}, BOOL_VAR_NONE(), value_selection, nullptr,
               std::move(print));
    }

} // namespace Gecode

// STATISTICS: model-any
