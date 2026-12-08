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
#include <gecode/model/runtime-internal.hpp>
#include <gecode/model/flatzinc.hh>
#include <utility>

/*
 * The FlatZinc frontend functions translate their typed arguments into the
 * operand encodings of the internal recorders, which validate and record.
 */
namespace Gecode {

    using ModelDetail::Access;

    namespace {
        /// A FlatZinc Boolean as a recorder operand: a 0/1 value or an identity.
        struct BoolOperand {
            std::uint64_t value;
            bool literal;
        };

        BoolOperand
        bool_operand(const FlatZincBool& x, const char* where) {
            if (x.is_constant())
                return {x.value() ? 1U : 0U, true};
            return {ModelDetail::BoolIdentity::extract(x.variable(), where).id(), false};
        }

        /// The 0/1 value of a literal \a reification, or its control identity.
        std::uint64_t
        reification_control(const Model::Reify& reification) {
            return Access::literal(reification) ? static_cast<std::uint64_t>(Access::literal(reification) - 1)
                                                : Access::control(reification);
        }

        ModelDetail::BoolConnectiveOpcode
        connective_opcode(FlatZincBoolConnective connective) {
            using Opcode = ModelDetail::BoolConnectiveOpcode;
            switch (connective) {
            case FlatZincBoolConnective::And:
                return Opcode::And;
            case FlatZincBoolConnective::Or:
                return Opcode::Or;
            case FlatZincBoolConnective::Xor:
                return Opcode::Xor;
            case FlatZincBoolConnective::LeftImp:
                return Opcode::LeftImp;
            case FlatZincBoolConnective::RightImp:
                return Opcode::RightImp;
            case FlatZincBoolConnective::AndImp:
                return Opcode::AndImp;
            case FlatZincBoolConnective::OrImp:
                return Opcode::OrImp;
            case FlatZincBoolConnective::XorImp:
                return Opcode::XorImp;
            }
            throw ModelInvalidArgument("flatzinc_bool_connective(Model): unknown connective");
        }

        /// The values and literal flags of the clause terms \a terms.
        struct ClauseTerms {
            ModelDetail::Pool<std::uint64_t> values;
            ModelDetail::Pool<unsigned char> literals;
        };

        ClauseTerms
        clause_terms(const FlatZincBoolArgs& terms) {
            ClauseTerms result;
            result.values.reserve(static_cast<std::size_t>(terms.size()));
            result.literals.reserve(static_cast<std::size_t>(terms.size()));
            for (const FlatZincBool& term : terms) {
                const BoolOperand operand = bool_operand(term, "clause(Model)");
                result.values.push_back(operand.value);
                result.literals.push_back(operand.literal ? 1 : 0);
            }
            return result;
        }

        /// Record the raw clause of \a positive and \a negative with \a opcode.
        void
        record_clause(Model& model, ModelDetail::RawBoolClauseOpcode opcode, const FlatZincBoolArgs& positive,
                      const FlatZincBoolArgs& negative, std::uint64_t control, unsigned char control_literal,
                      IntPropLevel ipl) {
            const ClauseTerms first = clause_terms(positive);
            const ClauseTerms second = clause_terms(negative);
            ModelDetail::BoolLogicRecorder::clause(model, opcode, ModelDetail::view(first.values),
                                                   ModelDetail::view(first.literals), ModelDetail::view(second.values),
                                                   ModelDetail::view(second.literals), control, control_literal, ipl);
        }
    } // namespace

    void
    flatzinc_bool_rel(Model& model, const FlatZincBool& x, IntRelType relation, const FlatZincBool& y,
                      IntPropLevel ipl) {
        const char* where = "rel(Model, BoolVar)";
        ModelDetail::Posting::validate_relation(relation, where);
        const BoolOperand left = bool_operand(x, where);
        const BoolOperand right = bool_operand(y, where);
        ModelDetail::BoolRelationRecorder::record(
            model, ModelDetail::bool_relation_opcode(relation, false, RM_EQV), left.value, right.value, 0,
            static_cast<unsigned char>((left.literal ? 1 : 0) | (right.literal ? 2 : 0)), RM_EQV, ipl);
    }

    void
    flatzinc_bool_rel(Model& model, const FlatZincBool& x, IntRelType relation, const FlatZincBool& y,
                      Model::Reify reification, IntPropLevel ipl) {
        const char* where = "rel(Model, BoolVar, Model::Reify)";
        ModelDetail::Posting::validate_relation(relation, where);
        ModelDetail::ReificationValidator::validate(model, reification, where);
        const BoolOperand left = bool_operand(x, where);
        const BoolOperand right = bool_operand(y, where);
        const ReifyMode mode = static_cast<ReifyMode>(Access::mode(reification));
        ModelDetail::BoolRelationRecorder::record(model, ModelDetail::bool_relation_opcode(relation, true, mode),
                                                  left.value, right.value, reification_control(reification),
                                                  static_cast<unsigned char>((left.literal ? 1 : 0) |
                                                                             (right.literal ? 2 : 0) |
                                                                             (Access::literal(reification) ? 4 : 0)),
                                                  mode, ipl);
    }

    void
    flatzinc_bool_not(Model& model, const FlatZincBool& x, const FlatZincBool& r, IntPropLevel ipl) {
        const char* where = "rel(Model, BoolOpType)";
        const BoolOperand operand = bool_operand(x, where);
        const BoolOperand result = bool_operand(r, where);
        // Not has no right operand; the recorder reads it as the literal 1.
        ModelDetail::BoolLogicRecorder::connective(
            model, ModelDetail::BoolConnectiveOpcode::Not, operand.value, 1, result.value,
            static_cast<unsigned char>((operand.literal ? 1 : 0) | 2 | (result.literal ? 4 : 0)), ipl);
    }

    void
    flatzinc_bool_connective(Model& model, const FlatZincBool& x, FlatZincBoolConnective connective,
                             const FlatZincBool& y, const FlatZincBool& r, IntPropLevel ipl) {
        const char* where = "rel(Model, BoolOpType)";
        const BoolOperand left = bool_operand(x, where);
        const BoolOperand right = bool_operand(y, where);
        const BoolOperand result = bool_operand(r, where);
        ModelDetail::BoolLogicRecorder::connective(
            model, connective_opcode(connective), left.value, right.value, result.value,
            static_cast<unsigned char>((left.literal ? 1 : 0) | (right.literal ? 2 : 0) | (result.literal ? 4 : 0)),
            ipl);
    }

    void
    flatzinc_bool_clause(Model& model, const FlatZincBoolArgs& positive, const FlatZincBoolArgs& negative,
                         IntPropLevel ipl) {
        // Control literal 3 marks a clause without a control.
        record_clause(model, ModelDetail::RawBoolClauseOpcode::Direct, positive, negative, 0, 3, ipl);
    }

    void
    flatzinc_bool_clause(Model& model, const FlatZincBoolArgs& positive, const FlatZincBoolArgs& negative,
                         Model::Reify reification, IntPropLevel ipl) {
        const char* where = "clause(Model)";
        ModelDetail::ReificationValidator::validate(model, reification, where);
        const ReifyMode mode = static_cast<ReifyMode>(Access::mode(reification));
        if (mode == RM_RIMP)
            throw ModelInvalidArgument("clause(Model): reverse implication is not supported");
        record_clause(model,
                      mode == RM_IMP ? ModelDetail::RawBoolClauseOpcode::Imp : ModelDetail::RawBoolClauseOpcode::Reif,
                      positive, negative, reification_control(reification), Access::literal(reification), ipl);
    }

    void
    flatzinc_array_bool_imp(Model& model, BoolOpType operation, const Model::BoolExprArgs& variables,
                            const FlatZincBool& control, IntPropLevel ipl) {
        const char* where = "rel(Model, BoolVar array)";
        ModelDetail::BoolAggregateOpcode opcode;
        switch (operation) {
        case BOT_AND:
            opcode = ModelDetail::BoolAggregateOpcode::AndImp;
            break;
        case BOT_OR:
            opcode = ModelDetail::BoolAggregateOpcode::OrImp;
            break;
        case BOT_XOR:
            opcode = ModelDetail::BoolAggregateOpcode::XorImp;
            break;
        default:
            throw Int::UnknownOperation(where);
        }
        const BoolOperand result = bool_operand(control, where);
        ModelDetail::BoolAggregateRecorder::record(
            model, ModelDetail::view(ModelDetail::BoolIdentity::extract(variables, where)), result.value,
            result.literal ? 1 : 0, opcode, ipl);
    }

    void
    flatzinc_bool2int(Model& model, const FlatZincBool& b, const Model::IntExpr& x, IntPropLevel ipl) {
        const char* where = "channel(Model)";
        const BoolOperand boolean = bool_operand(b, where);
        const ModelDetail::IntOperand integer = ModelDetail::IntIdentity::operand(x, where);
        ModelDetail::BoolIntRecorder::record(
            model, ModelDetail::BoolIntOpcode::Bool2Int, boolean.value,
            integer.constant ? static_cast<std::uint64_t>(static_cast<std::int64_t>(integer.value)) : integer.id,
            static_cast<unsigned char>((boolean.literal ? ModelDetail::BoolIntOperand::bool_literal : 0) |
                                       (integer.constant ? ModelDetail::BoolIntOperand::int_literal : 0)),
            ipl);
    }

    void
    flatzinc_int_arithmetic(Model& model, ModelIntArithmeticOpcode opcode, Model::IntExpr x, Model::IntExpr y,
                            Model::IntExpr z, IntPropLevel ipl) {
        const Model::IntExpr operands[3] = {std::move(x), std::move(y), std::move(z)};
        ModelDetail::IntArithmeticRecorder::record(model, opcode, operands, ipl, "flatzinc_int_arithmetic(Model)");
    }

    bool
    flatzinc_auxiliary_completion(Model& model, const Model::IntExprArgs& integers, const Model::BoolExprArgs& booleans,
                                  FlatZincAuxiliaryCallback callback) {
        const char* where = "Model graph auxiliary completion";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        const bool graphs = s.graphs && s.graphs->has_graph_records();
        if (!graphs && integers.size() == 0 && booleans.size() == 0)
            return false;
        if (!callback)
            throw ModelInvalidArgument(std::string(where) + ": empty callback");
        auto stored = std::make_shared<ModelDetail::GraphAuxiliaryCallback>(
            "FlatZinc graph auxiliary completion", std::move(callback), static_cast<std::size_t>(integers.size()),
            static_cast<std::size_t>(booleans.size()));
        ModelDetail::record_custom(s, ModelDependencies{integers, booleans}, std::move(stored),
                                   ModelDetail::OperationKind::CustomBrancher, where);
        return true;
    }

    void
    flatzinc_completion_branch(ModelBrancherContext& context, const IntVarArgs& ints, const BoolVarArgs& bools,
                               const TieBreak<IntVarBranch>& int_variables, const IntValBranch& int_values,
                               const BoolVarBranch& bool_variables, const BoolValBranch& bool_values) {
        ModelDetail::add_completion(*Access::home(context), ints, bools, int_variables, int_values, bool_variables,
                                    bool_values);
    }

    void
    seed_flatzinc_random(Model& model, const Rnd& random) {
        const char* where = "Model FlatZinc random seed";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
        ModelDetail::StoreEdit edit(s, where);
        auto& states = edit.family(s.branch_states);
        edit.commit();
        states.shared_random = random;
    }

    Rnd
    flatzinc_random(const ModelBrancherContext& context) {
        if (!Access::random(context))
            throw ModelInvalidState("flatzinc_random(Model): model was not seeded with seed_flatzinc_random");
        return *Access::random(context);
    }

#ifdef GECODE_HAS_SET_VARS
    void
    flatzinc_completion_branch(Model& model, const Model::SetExprArgs& variables,
                               const TieBreak<SetVarBranch>& variable_selection, const SetValBranch& value_selection) {
        ModelDetail::SetBranchRecorder::record(model, variables, variable_selection, value_selection, nullptr, nullptr,
                                               true, nullptr, "flatzinc_completion_branch(Model,set)");
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    void
    flatzinc_completion_branch(Model& model, const Model::FloatExprArgs& variables,
                               const TieBreak<FloatVarBranch>& variable_selection,
                               const FloatValBranch& value_selection) {
        ModelDetail::FloatBranchRecorder::record(model, variables, variable_selection, value_selection, nullptr,
                                                 nullptr, true, "flatzinc_completion_branch(Model,float)");
    }
#endif

} // namespace Gecode

// STATISTICS: model-any
