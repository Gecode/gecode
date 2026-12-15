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
    using ModelDetail::EncodedSelector;
    using ModelDetail::EncodedVarBranch;

    namespace {
        /// The identity of set variable \a x.
        std::uint64_t
        set_branch_identity(const Model::SetExpr& x, const char* where) {
            return ModelDetail::SetIdentity::extract(x, where).id();
        }

        /**
         * Record a set branching over the nonempty identities \a variables
         * with \a functions, as a completion branching when \a completion
         * holds, and with LDSB over \a symmetries when given.
         */
        void
        record_set_branch(ModelDetail::Store& s, const Model::SetExprArgs& variables,
                          const EncodedVarBranch& variable_selection, const EncodedSelector& value_selection,
                          std::shared_ptr<const ModelDetail::BranchFunctions<SetVar>> functions, bool completion,
                          const ModelSymmetries* symmetries, const char* where) {
            for (const Model::SetExpr& variable : variables)
                validate_set(s, set_branch_identity(variable, where), where);
            // Only a model with set variables accepts set handles.
            assert(s.sets);
            const auto resolved = symmetries ? resolve_branch_symmetries(s, variables, *symmetries, where) : nullptr;
            record_family_branch(s, *s.sets, ModelDetail::OperationKind::SetBranch, variables, &set_branch_identity,
                                 variable_selection, value_selection, std::move(functions), completion, resolved,
                                 where);
        }
    } // namespace

    void
    ModelDetail::SetBranchRecorder::record(Model& model, const Model::SetExprArgs& variables,
                                           const TieBreak<SetVarBranch>& variable_selection,
                                           const SetValBranch& value_selection, SetBranchFilter filter,
                                           SetVarValPrint print, bool completion, const ModelSymmetries* symmetries,
                                           const char* where) {
        ModelDetail::Store& s = construction_store(Access::store(model), where);
        const EncodedVarBranch vars = encode_var_branch(
            variable_selection, "set",
            symmetries ? ModelDetail::LastConflictSupport::None : ModelDetail::LastConflictSupport::First, where);
        const EncodedSelector values = encode_value_selector(
            value_selection, static_cast<unsigned char>(value_selection.select()), set_value_state, "set", where);
        // Native LDSB rejects solution-guided selection.
        if (symmetries && ModelDetail::is_solution_selection(value_selection.select()))
            throw Int::LDSBBadValueSelection(where);
        // Native LDSB rejects a variable symmetry over an empty branching.
        if (variables.size() == 0) {
            if (symmetries)
                (void)resolve_branch_symmetries(s, variables, *symmetries, where);
            return;
        }
        record_set_branch(s, variables, vars, values,
                          make_branch_functions<SetVar>(variable_selection, vars.count, value_selection,
                                                        std::move(filter), std::move(print)),
                          completion, symmetries, where);
    }

    void
    branch(Model& model, const Model::SetExprArgs& variables, const TieBreak<SetVarBranch>& variable_selection,
           const SetValBranch& value_selection, SetBranchFilter filter, SetVarValPrint print) {
        ModelDetail::SetBranchRecorder::record(model, variables, variable_selection, value_selection, std::move(filter),
                                               std::move(print), false, nullptr, "branch(Model,set)");
    }

    void
    branch(Model& model, const Model::SetExprArgs& variables, const TieBreak<SetVarBranch>& variable_selection,
           const SetValBranch& value_selection, const ModelSymmetries& symmetries, SetBranchFilter filter,
           SetVarValPrint print) {
        ModelDetail::SetBranchRecorder::record(model, variables, variable_selection, value_selection, std::move(filter),
                                               std::move(print), false, &symmetries, "branch(Model,set,symmetries)");
    }

    void
    branch(Model& model, Model::SetExpr variable, const SetValBranch& value_selection, SetVarValPrint print) {
        branch(model, Model::SetExprArgs{std::move(variable)}, SET_VAR_NONE(), value_selection, nullptr,
               std::move(print));
    }

    void
    assign(Model& model, const Model::SetExprArgs& variables, const TieBreak<SetVarBranch>& variable_selection,
           const SetAssign& value_selection, SetBranchFilter filter, SetVarValPrint print) {
        const char* where = "assign(Model,set)";
        ModelDetail::Store& s = construction_store(Access::store(model), where);
        const EncodedVarBranch vars =
            encode_var_branch(variable_selection, "set", ModelDetail::LastConflictSupport::None, where);
        const EncodedSelector values =
            encode_assign(value_selection, ModelDetail::set_value_state, "set assignment", where);
        if (variables.size() == 0)
            return;
        record_set_branch(s, variables, vars, values,
                          make_branch_functions<SetVar>(variable_selection, vars.count, value_selection,
                                                        std::move(filter), std::move(print)),
                          false, nullptr, where);
    }

    void
    assign(Model& model, Model::SetExpr variable, const SetAssign& value_selection, SetVarValPrint print) {
        assign(model, Model::SetExprArgs{std::move(variable)}, SET_VAR_NONE(), value_selection, nullptr,
               std::move(print));
    }

} // namespace Gecode

// STATISTICS: model-any
