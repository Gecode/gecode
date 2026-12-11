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
#include <gecode/model/expression-walk.hpp>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace {
        /// Append, within \a edit, an auxiliary set ranging over every set of
        /// the universe and return its index.
        std::uint32_t
        append_unconstrained_set(ModelDetail::StoreEdit& edit, ModelDetail::Store& s) {
            auto& sets = edit.family(s.sets);
            const std::uint32_t first = edit.reserve(sets.domains, 1);
            const std::uint32_t bound = edit.reserve(sets.bounds, 2);
            ModelDetail::BitPool* flags = edit.reserve_retention(s.set_retained, first, 1, false);
            sets.bounds.push_back(Set::Limits::min);
            sets.bounds.push_back(Set::Limits::max);
            sets.domains.push_back({bound, 0, 1, 0, Set::Limits::card});
            flags->push_back(false);
            return first;
        }
    } // namespace

    void
    ModelDetail::SetExpressionRecorder::validate(const Store& s, const Model::SetExpr& value, const char* where,
                                                 ExpressionNodeSet& seen) {
        ExpressionValidator{s, where, seen}.set(value);
    }

    void
    ModelDetail::ExpressionValidator::set(const Model::SetExpr& value) {
        if (!Access::node(value)) {
            construction_validate<SetFamily>(store, value.id(), where);
            return;
        }
        const auto* identity = Access::node(value).get();
        if (seen.find(identity) != nullptr)
            return;
        validate_deep_operands(ExpressionOperand(value));
        DepthScope scope(depth);
        const auto& node = *identity;
        using Kind = SetExpressionNode::Kind;
        switch (node.kind) {
        case Kind::Constant:
            Set::Limits::check(node.constant, where);
            break;
        case Kind::Singleton:
            materialized_integer(node.integer);
            break;
        case Kind::Complement:
            set(node.left);
            break;
        default:
            set(node.left);
            set(node.right);
            break;
        }
        seen.insert(identity, true);
    }

    Model::SetAux
    ModelDetail::SetExpressionRecorder::record(Model& model, SetExpressionRecord record,
                                               const Model::Reify* reification, const char* where) {
        Store& s = construction_store(Access::store(model), where);
        if (!record.levels.valid())
            throw ModelInvalidArgument(std::string(where) + ": unsupported propagation level");
        ExpressionNodeSet seen;
        validate(s, record.left, where, seen);
        if (record.use != SetExpressionUse::Materialize) {
            validate(s, record.right, where, seen);
            switch (record.relation) {
            case SRT_EQ:
            case SRT_NQ:
            case SRT_SUB:
            case SRT_SUP:
            case SRT_DISJOINT:
                break;
            default:
                throw ModelInvalidArgument(std::string(where) + ": unsupported relation");
            }
        }
        if (reification) {
            ReificationValidator::validate(s, *reification, where);
            record.control = handle_index(Access::control(*reification));
            record.mode = Access::mode(*reification);
            record.literal = Access::literal(*reification);
        }
        const bool materialize = record.use == SetExpressionUse::Materialize;
        if (materialize && !Access::node(record.left))
            return Access::make<Model::SetAux>(record.left.id());
        StoreEdit edit(s, where);
        auto& records = edit.family(s.sets).expressions;
        if (materialize)
            record.result = append_unconstrained_set(edit, s);
        const std::uint64_t result = make_handle(s.origin, record.result);
        const std::uint32_t index = edit.reserve(records, 1);
        records.push_back(std::move(record));
        (void)edit.append_operation(OperationKind::SetExpression, index);
        edit.commit();
        return materialize ? Access::make<Model::SetAux>(result) : Model::SetAux();
    }

    Model::SetAux
    ModelDetail::SetExpressionRecorder::materialize(Model& model, Model::SetExpr value,
                                                    const ModelExprPropLevels& levels) {
        return record(model,
                      {std::move(value),
                       {},
                       0,
                       0,
                       SetExpressionUse::Materialize,
                       SRT_EQ,
                       static_cast<unsigned char>(RM_EQV),
                       0,
                       levels},
                      nullptr, "expr(Model, SetExpr)");
    }
    void
    ModelDetail::SetExpressionRecorder::relation(Model& model, const Model::SetRelation& relation,
                                                 const Model::Reify* reification, const ModelExprPropLevels& levels) {
        (void)record(model,
                     {Access::left(relation), Access::right(relation), 0, 0,
                      reification ? SetExpressionUse::Reify : SetExpressionUse::Relation, Access::relation(relation),
                      static_cast<unsigned char>(RM_EQV), 0, levels},
                     reification, "rel(Model, SetExpr)");
    }
    Model::SetAux
    expr(Model& model, Model::SetExpr value, const ModelExprPropLevels& levels) {
        return ModelDetail::SetExpressionRecorder::materialize(model, std::move(value), levels);
    }
    void
    rel(Model& model, const Model::SetRelation& relation, const ModelExprPropLevels& levels) {
        ModelDetail::SetExpressionRecorder::relation(model, relation, nullptr, levels);
    }
    void
    rel(Model& model, const Model::SetRelation& relation, Model::Reify reification, const ModelExprPropLevels& levels) {
        ModelDetail::SetExpressionRecorder::relation(model, relation, &reification, levels);
    }
    void
    rel(Model& model, const Model::SetComparison& comparison, const ModelExprPropLevels& levels) {
        rel(model, static_cast<Model::SetRelation>(comparison), levels);
    }
    void
    rel(Model& model, const Model::SetComparison& comparison, Model::Reify reification,
        const ModelExprPropLevels& levels) {
        rel(model, static_cast<Model::SetRelation>(comparison), reification, levels);
    }

} // namespace Gecode

// STATISTICS: model-any
