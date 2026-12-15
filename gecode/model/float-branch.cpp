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
        /// The identity of float variable \a x.
        std::uint64_t
        float_branch_identity(const Model::FloatExpr& x, const char* where) {
            return ModelDetail::FloatIdentity::require(x, where);
        }

        /**
         * Record a float branching over the nonempty identities \a variables
         * with \a functions, as a completion branching when \a completion
         * holds.
         */
        void
        record_float_branch(ModelDetail::Store& s, const Model::FloatExprArgs& variables,
                            const EncodedVarBranch& variable_selection, const EncodedSelector& value_selection,
                            std::shared_ptr<const ModelDetail::BranchFunctions<FloatVar>> functions, bool completion,
                            const char* where) {
            for (const Model::FloatExpr& variable : variables)
                validate_float(s, float_branch_identity(variable, where), where);
            // Only a model with float variables accepts float handles.
            assert(s.floats);
            record_family_branch(s, *s.floats, ModelDetail::OperationKind::FloatBranch, variables,
                                 &float_branch_identity, variable_selection, value_selection, std::move(functions),
                                 completion, nullptr, where);
        }
    } // namespace

    void
    ModelDetail::FloatBranchRecorder::record(Model& model, const Model::FloatExprArgs& variables,
                                             const TieBreak<FloatVarBranch>& variable_selection,
                                             const FloatValBranch& value_selection, FloatBranchFilter filter,
                                             FloatVarValPrint print, bool completion, const char* where) {
        ModelDetail::Store& s = construction_store(Access::store(model), where);
        const EncodedVarBranch vars =
            encode_var_branch(variable_selection, "float", ModelDetail::LastConflictSupport::First, where);
        const EncodedSelector values = encode_value_selector(
            value_selection, static_cast<unsigned char>(value_selection.select()), float_value_state, "float", where);
        if (variables.size() == 0)
            return;
        record_float_branch(s, variables, vars, values,
                            make_branch_functions<FloatVar>(variable_selection, vars.count, value_selection,
                                                            std::move(filter), std::move(print)),
                            completion, where);
    }

    void
    branch(Model& model, const Model::FloatExprArgs& variables, const TieBreak<FloatVarBranch>& variable_selection,
           const FloatValBranch& value_selection, FloatBranchFilter filter, FloatVarValPrint print) {
        ModelDetail::FloatBranchRecorder::record(model, variables, variable_selection, value_selection,
                                                 std::move(filter), std::move(print), false, "branch(Model,float)");
    }

    void
    branch(Model& model, Model::FloatExpr variable, const FloatValBranch& value_selection, FloatVarValPrint print) {
        branch(model, Model::FloatExprArgs{std::move(variable)}, FLOAT_VAR_NONE(), value_selection, nullptr,
               std::move(print));
    }

    void
    assign(Model& model, const Model::FloatExprArgs& variables, const TieBreak<FloatVarBranch>& variable_selection,
           const FloatAssign& value_selection, FloatBranchFilter filter, FloatVarValPrint print) {
        const char* where = "assign(Model,float)";
        ModelDetail::Store& s = construction_store(Access::store(model), where);
        const EncodedVarBranch vars =
            encode_var_branch(variable_selection, "float", ModelDetail::LastConflictSupport::None, where);
        const EncodedSelector values =
            encode_assign(value_selection, ModelDetail::float_value_state, "float assignment", where);
        if (variables.size() == 0)
            return;
        record_float_branch(s, variables, vars, values,
                            make_branch_functions<FloatVar>(variable_selection, vars.count, value_selection,
                                                            std::move(filter), std::move(print)),
                            false, where);
    }

    void
    assign(Model& model, Model::FloatExpr variable, const FloatAssign& value_selection, FloatVarValPrint print) {
        assign(model, Model::FloatExprArgs{std::move(variable)}, FLOAT_VAR_NONE(), value_selection, nullptr,
               std::move(print));
    }

} // namespace Gecode

// STATISTICS: model-any
