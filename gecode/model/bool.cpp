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
#include <gecode/model/posting-internal.hpp>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace {
        /// Validate \a relation and return its opcode, directly or under
        /// \a reification.
        ModelDetail::BoolRelationOpcode
        validated_bool_relation_opcode(IntRelType relation, const Model::Reify* reification, const char* location) {
            validate_relation(relation, location);
            return ModelDetail::bool_relation_opcode(relation, reification != nullptr,
                                                     reification ? static_cast<ReifyMode>(Access::mode(*reification))
                                                                 : RM_EQV);
        }
    } // namespace

    void
    ModelDetail::BoolRelationRecorder::record(Model& model, BoolRelationOpcode opcode, std::uint64_t left,
                                              std::uint64_t right, std::uint64_t control, unsigned char terminals,
                                              ReifyMode mode, IntPropLevel ipl) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "rel(Model, BoolVar)");
        // Callers derive the opcode, terminal mask and mode from validated input.
        assert(opcode <= BoolRelationOpcode::GtImp);
        assert((terminals & ~7U) == 0);
        assert(mode <= RM_RIMP);
        auto validate_terminal = [&](std::uint64_t value, unsigned char bit) {
            if (terminals & bit) {
                if (value > 1)
                    throw ModelInvalidArgument("rel(Model, BoolVar): invalid Boolean literal");
            } else {
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, value, "rel(Model, BoolVar)");
            }
        };
        validate_terminal(left, 1);
        validate_terminal(right, 2);
        const bool reified = opcode >= BoolRelationOpcode::EqReif;
        assert(reified || (terminals & 4U) == 0);
        if (reified)
            validate_terminal(control, 4);
        validate_propagation_level(ipl, "rel(Model, BoolVar)");

        ModelDetail::StoreEdit edit(s, "rel(Model, BoolVar)");
        auto& records = edit.family(s.core).bool_relations;
        const std::uint32_t record = edit.reserve(records, 1);
        records.push_back(
            {(terminals & 1U) ? static_cast<std::uint32_t>(left) : ModelDetail::handle_index(left),
             (terminals & 2U) ? static_cast<std::uint32_t>(right) : ModelDetail::handle_index(right),
             reified ? ((terminals & 4U) ? static_cast<std::uint32_t>(control) : ModelDetail::handle_index(control))
                     : 0,
             opcode, terminals, static_cast<unsigned char>(mode), static_cast<unsigned char>(ipl)});
        (void)edit.append_operation(ModelDetail::OperationKind::BoolRelation, record);
        edit.commit();
    }

    namespace {
        /// The identity of a Boolean relation operand in \a role.
        BoolRef
        bool_relation_operand(Model::BoolExpr operand, const char* role) {
            return ModelDetail::BoolIdentity::require(std::move(operand), role, true);
        }
    } // namespace

    void
    rel(Model& model, Model::BoolExpr left, IntRelType relation, Model::BoolExpr right, IntPropLevel ipl) {
        ModelDetail::BoolRelationRecorder::record(
            model, validated_bool_relation_opcode(relation, nullptr, "rel(Model, BoolVar)"),
            bool_relation_operand(std::move(left), "rel(Model,bool): left").id(),
            bool_relation_operand(std::move(right), "rel(Model,bool): right").id(), 0, 0, RM_EQV, ipl);
    }

    void
    rel(Model& model, Model::BoolExpr left, IntRelType relation, int right, IntPropLevel ipl) {
        ModelDetail::BoolRelationRecorder::record(
            model, validated_bool_relation_opcode(relation, nullptr, "rel(Model, BoolVar)"),
            bool_relation_operand(std::move(left), "rel(Model,bool): left").id(), static_cast<std::uint64_t>(right), 0,
            2, RM_EQV, ipl);
    }

    void
    rel(Model& model, Model::BoolExpr left, IntRelType relation, Model::BoolExpr right, Model::Reify reification,
        IntPropLevel ipl) {
        const BoolRef first = bool_relation_operand(std::move(left), "rel(Model,bool): left");
        const BoolRef second = bool_relation_operand(std::move(right), "rel(Model,bool): right");
        ModelDetail::ReificationValidator::validate(model, reification, "rel(Model, BoolVar, Model::Reify)");
        ModelDetail::BoolRelationRecorder::record(
            model, validated_bool_relation_opcode(relation, &reification, "rel(Model, BoolVar, Model::Reify)"),
            first.id(), second.id(),
            Access::literal(reification) ? static_cast<std::uint64_t>(Access::literal(reification) - 1)
                                         : Access::control(reification),
            static_cast<unsigned char>(Access::literal(reification) ? 4 : 0),
            static_cast<ReifyMode>(Access::mode(reification)), ipl);
    }

    void
    rel(Model& model, Model::BoolExpr left, IntRelType relation, int right, Model::Reify reification,
        IntPropLevel ipl) {
        const BoolRef first = bool_relation_operand(std::move(left), "rel(Model,bool): left");
        ModelDetail::ReificationValidator::validate(model, reification, "rel(Model, BoolVar, Model::Reify)");
        ModelDetail::BoolRelationRecorder::record(
            model, validated_bool_relation_opcode(relation, &reification, "rel(Model, BoolVar, Model::Reify)"),
            first.id(), static_cast<std::uint64_t>(right),
            Access::literal(reification) ? static_cast<std::uint64_t>(Access::literal(reification) - 1)
                                         : Access::control(reification),
            static_cast<unsigned char>(2 | (Access::literal(reification) ? 4 : 0)),
            static_cast<ReifyMode>(Access::mode(reification)), ipl);
    }

    namespace {
        ModelDetail::BoolConnectiveOpcode
        bool_connective_opcode(BoolOpType operation, const char* location) {
            switch (operation) {
            case BOT_AND:
                return ModelDetail::BoolConnectiveOpcode::And;
            case BOT_OR:
                return ModelDetail::BoolConnectiveOpcode::Or;
            case BOT_XOR:
                return ModelDetail::BoolConnectiveOpcode::Xor;
            case BOT_IMP:
                return ModelDetail::BoolConnectiveOpcode::RightImp;
            default:
                throw Int::IllegalOperation(location);
            }
        }
    } // namespace

    void
    ModelDetail::BoolLogicRecorder::connective(Model& model, BoolConnectiveOpcode opcode, std::uint64_t left,
                                               std::uint64_t right, std::uint64_t result, unsigned char terminals,
                                               IntPropLevel ipl) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "rel(Model, BoolOpType)");
        // Callers derive the opcode and terminal mask from validated input.
        assert(opcode <= BoolConnectiveOpcode::XorImp);
        assert((terminals & ~7U) == 0);
        auto validate = [&](std::uint64_t value, unsigned char bit) {
            if (terminals & bit) {
                if (value > 1)
                    throw Int::NotZeroOne("rel(Model, BoolOpType)");
            } else {
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, value, "rel(Model, BoolOpType)");
            }
        };
        validate(left, 1);
        validate(right, 2);
        validate(result, 4);
        validate_propagation_level(ipl, "rel(Model, BoolOpType)");

        ModelDetail::StoreEdit edit(s, "rel(Model, BoolOpType)");
        auto& connectives = edit.family(s.core).connectives;
        const std::uint32_t record = edit.reserve(connectives, 1);
        connectives.push_back(
            {(terminals & 1U) ? static_cast<std::uint32_t>(left) : ModelDetail::handle_index(left),
             (terminals & 2U) ? static_cast<std::uint32_t>(right) : ModelDetail::handle_index(right),
             (terminals & 4U) ? static_cast<std::uint32_t>(result) : ModelDetail::handle_index(result), opcode,
             terminals, static_cast<unsigned char>(ipl), 0});
        (void)edit.append_operation(ModelDetail::OperationKind::BoolConnective, record);
        edit.commit();
    }

    void
    ModelDetail::BoolLogicRecorder::clause(Model& model, RawBoolClauseOpcode opcode,
                                           std::span<const std::uint64_t> positive,
                                           std::span<const unsigned char> positive_literals,
                                           std::span<const std::uint64_t> negative,
                                           std::span<const unsigned char> negative_literals, std::uint64_t control,
                                           unsigned char control_literal, IntPropLevel ipl) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "clause(Model)");
        // Callers build the opcode, literal flags and control flag themselves.
        assert(opcode <= RawBoolClauseOpcode::Imp);
        assert(positive.size() == positive_literals.size());
        assert(negative.size() == negative_literals.size());
        const bool controlled = opcode != RawBoolClauseOpcode::Direct;
        assert(controlled ? control_literal <= 2 : control_literal == 3);
        auto validate = [&](std::uint64_t value, unsigned char literal) {
            assert(literal <= 1);
            if (literal) {
                if (value > 1)
                    throw Int::NotZeroOne("clause(Model)");
            } else {
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, value, "clause(Model)");
            }
        };
        for (std::size_t i = 0; i < positive.size(); i++)
            validate(positive[i], positive_literals[i]);
        for (std::size_t i = 0; i < negative.size(); i++)
            validate(negative[i], negative_literals[i]);
        if (controlled) {
            if (control_literal == 0)
                ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, control, "clause(Model)");
            else if (control > 1)
                throw Int::NotZeroOne("clause(Model)");
        }
        validate_propagation_level(ipl, "clause(Model)");
        ModelDetail::StoreEdit edit(s, "clause(Model)");
        auto& core = edit.family(s.core);
        const std::uint32_t first = edit.reserve(core.clause_terms, positive.size() + negative.size());
        for (std::size_t i = 0; i < positive.size(); i++)
            core.clause_terms.push_back({positive_literals[i] ? static_cast<std::uint32_t>(positive[i])
                                                              : ModelDetail::handle_index(positive[i]),
                                         positive_literals[i],
                                         {0, 0, 0}});
        for (std::size_t i = 0; i < negative.size(); i++)
            core.clause_terms.push_back({negative_literals[i] ? static_cast<std::uint32_t>(negative[i])
                                                              : ModelDetail::handle_index(negative[i]),
                                         negative_literals[i],
                                         {0, 0, 0}});
        const std::uint32_t record = edit.reserve(core.raw_clauses, 1);
        core.raw_clauses.push_back(
            {first, static_cast<std::uint32_t>(positive.size()), static_cast<std::uint32_t>(negative.size()),
             !controlled ? 0
                         : (control_literal ? static_cast<std::uint32_t>(control) : ModelDetail::handle_index(control)),
             opcode, control_literal, static_cast<unsigned char>(ipl), 0});
        (void)edit.append_operation(ModelDetail::OperationKind::RawBoolClause, record);
        edit.commit();
    }

    void
    rel(Model& model, const Model::BoolExpr& left, BoolOpType operation, const Model::BoolExpr& right,
        const Model::BoolExpr& result, IntPropLevel ipl) {
        // The connectives have no equivalence; it is the reified equality
        if (operation == BOT_EQV) {
            rel(model, left, IRT_EQ, right, eqv(bool_relation_operand(result, "rel(Model,bool): result")), ipl);
            return;
        }
        ModelDetail::BoolLogicRecorder::connective(model, bool_connective_opcode(operation, "rel(Model, BoolOpType)"),
                                                   bool_relation_operand(left, "rel(Model,bool): left").id(),
                                                   bool_relation_operand(right, "rel(Model,bool): right").id(),
                                                   bool_relation_operand(result, "rel(Model,bool): result").id(), 0,
                                                   ipl);
    }

    void
    rel(Model& model, const Model::BoolExpr& left, BoolOpType operation, const Model::BoolExpr& right, int result,
        IntPropLevel ipl) {
        // A constant equivalence is an equality or a disequality
        if (operation == BOT_EQV) {
            if ((result != 0) && (result != 1))
                throw Int::NotZeroOne("rel(Model, BoolOpType)");
            rel(model, left, result == 1 ? IRT_EQ : IRT_NQ, right, ipl);
            return;
        }
        ModelDetail::BoolLogicRecorder::connective(model, bool_connective_opcode(operation, "rel(Model, BoolOpType)"),
                                                   bool_relation_operand(left, "rel(Model,bool): left").id(),
                                                   bool_relation_operand(right, "rel(Model,bool): right").id(),
                                                   static_cast<std::uint64_t>(result), 4, ipl);
    }

    void
    clause(Model& model, BoolOpType operation, const Model::BoolExprArgs& positive_literals,
           const Model::BoolExprArgs& negative_literals, int value, IntPropLevel ipl) {
        const auto positive = ModelDetail::BoolIdentity::extract(positive_literals, "clause(Model)");
        const auto negative = ModelDetail::BoolIdentity::extract(negative_literals, "clause(Model)");
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "clause(Model)");
        if ((operation != BOT_AND) && (operation != BOT_OR))
            throw Int::IllegalOperation("clause(Model)");
        if ((value != 0) && (value != 1))
            throw Int::NotZeroOne("clause(Model)");
        validate_propagation_level(ipl, "clause(Model)");
        if (positive.size() > std::numeric_limits<std::uint32_t>::max() ||
            negative.size() > std::numeric_limits<std::uint32_t>::max())
            throw ModelLimitExceeded("clause(Model): too many arguments");
        for (BoolRef variable : positive)
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, variable.id(), "clause(Model)");
        for (BoolRef variable : negative)
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, variable.id(), "clause(Model)");
        ModelDetail::StoreEdit edit(s, "clause(Model)");
        const std::uint32_t first = edit.reserve(s.bool_variables, positive.size() + negative.size());
        for (BoolRef variable : positive)
            s.bool_variables.push_back(ModelDetail::handle_index(variable.id()));
        for (BoolRef variable : negative)
            s.bool_variables.push_back(ModelDetail::handle_index(variable.id()));
        const std::uint32_t record = edit.reserve(s.clauses, 1);
        s.clauses.push_back({first, static_cast<std::uint32_t>(first + positive.size()),
                             static_cast<std::uint32_t>(positive.size()), static_cast<std::uint32_t>(negative.size()),
                             static_cast<unsigned char>(operation), static_cast<unsigned char>(value),
                             static_cast<unsigned char>(ipl), 0, 0});
        (void)edit.append_operation(ModelDetail::OperationKind::Clause, record);
        edit.commit();
    }

    void
    ModelDetail::BoolAggregateRecorder::record(Model& model, std::span<const BoolRef> variables, std::uint64_t result,
                                               unsigned char result_literal, BoolAggregateOpcode opcode,
                                               IntPropLevel ipl) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "rel(Model, BoolVar array)");
        // Callers map the public operation to the opcode.
        assert(opcode <= BoolAggregateOpcode::XorImp);
        validate_propagation_level(ipl, "rel(Model, BoolVar array)");
        if (result_literal) {
            if (result > 1)
                throw Int::NotZeroOne("rel(Model, BoolVar array)");
        } else {
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, result, "rel(Model, BoolVar array)");
        }
        if (variables.size() > std::numeric_limits<std::uint32_t>::max())
            throw ModelLimitExceeded("rel(Model, BoolVar array): too many arguments");
        const std::size_t n = variables.size();
        Region region;
        std::uint32_t* staged = region.alloc<std::uint32_t>(static_cast<unsigned long>(n));
        for (std::size_t i = 0; i < n; i++) {
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, variables[i].id(),
                                                                        "rel(Model, BoolVar array)");
            staged[i] = ModelDetail::handle_index(variables[i].id());
        }
        ModelDetail::StoreEdit edit(s, "rel(Model, BoolVar array)");
        auto& core = edit.family(s.core);
        const std::uint32_t first = edit.reserve(core.bool_arrays, n);
        core.bool_arrays.append(staged, staged + n);
        const std::uint32_t record = edit.reserve(core.aggregates, 1);
        core.aggregates.push_back(
            {first, static_cast<std::uint32_t>(n),
             result_literal ? static_cast<std::uint32_t>(result) : ModelDetail::handle_index(result), opcode,
             result_literal, static_cast<unsigned char>(ipl), 0});
        (void)edit.append_operation(ModelDetail::OperationKind::BoolAggregate, record);
        edit.commit();
    }

    namespace {
        /// Aggregate opcode of an AND, OR or XOR collection relation.
        ModelDetail::BoolAggregateOpcode
        aggregate_opcode(BoolOpType operation) {
            switch (operation) {
            case BOT_AND:
                return ModelDetail::BoolAggregateOpcode::And;
            case BOT_OR:
                return ModelDetail::BoolAggregateOpcode::Or;
            case BOT_XOR:
                return ModelDetail::BoolAggregateOpcode::Xor;
            default:
                throw Int::UnknownOperation("rel(Model, BoolVar array)");
            }
        }
    } // namespace

    void
    rel(Model& model, BoolOpType operation, const Model::BoolExprArgs& variables, const Model::BoolExpr& result,
        IntPropLevel ipl) {
        const char* where = "rel(Model, BoolVar array)";
        const auto identities = ModelDetail::BoolIdentity::extract(variables, where);
        const BoolRef target = ModelDetail::BoolIdentity::extract(result, where);
        ModelDetail::BoolAggregateRecorder::record(model, ModelDetail::view(identities), target.id(), 0,
                                                   aggregate_opcode(operation), ipl);
    }

    void
    rel(Model& model, BoolOpType operation, const Model::BoolExprArgs& variables, int result, IntPropLevel ipl) {
        const char* where = "rel(Model, BoolVar array)";
        if (result < 0 || result > 1)
            throw Int::NotZeroOne(where);
        const auto identities = ModelDetail::BoolIdentity::extract(variables, where);
        ModelDetail::BoolAggregateRecorder::record(model, ModelDetail::view(identities),
                                                   static_cast<std::uint64_t>(result), 1, aggregate_opcode(operation),
                                                   ipl);
    }

} // namespace Gecode

// STATISTICS: model-any
