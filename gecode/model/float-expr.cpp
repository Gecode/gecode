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
#include <gecode/model/expression-walk.hpp>

#include <algorithm>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace {
        /// A variable and its coefficient in a flat float expression.
        struct FloatIdTerm {
            std::uint64_t id;
            FloatVal coefficient;
        };

        /**
         * Sum the coefficients of each id in \a terms into the first entries,
         * in ascending id order, and return the number of distinct ids. Each
         * sum adds the coefficients in their original order.
         */
        std::size_t
        merge_coefficients(FloatIdTerm* terms, std::size_t n) {
            std::stable_sort(terms, terms + n, [](const FloatIdTerm& x, const FloatIdTerm& y) { return x.id < y.id; });
            std::size_t distinct = 0;
            for (std::size_t i = 0; i < n; ++i)
                if (distinct > 0 && terms[distinct - 1].id == terms[i].id)
                    terms[distinct - 1].coefficient = terms[distinct - 1].coefficient + terms[i].coefficient;
                else
                    terms[distinct++] = terms[i];
            return distinct;
        }
    } // namespace

    void
    ModelDetail::FloatExpressionRecorder::validate(const Store& s, const Model::FloatExpr& expression,
                                                   const char* where, ExpressionNodeSet& seen) {
        ExpressionValidator{s, where, seen}.floating(expression);
    }

    void
    ModelDetail::ExpressionValidator::floating(const Model::FloatExpr& expression) {
        if (!Access::valid(expression))
            throw Float::ArgumentSizeMismatch(where);
        if (!Access::compound(expression)) {
            Float::Limits::check(Access::constant(expression), where);
            const std::size_t n = Access::size(expression);
            Region region;
            FloatIdTerm* terms = region.alloc<FloatIdTerm>(static_cast<unsigned long>(n));
            for (std::size_t i = 0; i < n; ++i) {
                const auto& term = Access::term(expression, i);
                construction_validate<FloatFamily>(store, term.id, where);
                terms[i] = {term.id, term.coefficient};
            }
            const std::size_t distinct = merge_coefficients(terms, n);
            if (distinct > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(std::string(where) + ": too many terms");
            for (std::size_t i = 0; i < distinct; ++i)
                if (terms[i].coefficient != FloatVal(0.0))
                    Float::Limits::check(terms[i].coefficient, where);
            return;
        }
        const auto* identity = Access::spill(expression)->node.get();
        if (seen.find(identity) != nullptr)
            return;
        validate_deep_operands(ExpressionOperand(expression));
        DepthScope scope(depth);
        const auto& node = *identity;
        using Kind = FloatExpressionNode::Kind;
        if (node.inputs.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded(std::string(where) + ": too many operands");
        if (node.kind == Kind::Sum && node.inputs.size() != node.weights.size())
            throw Float::ArgumentSizeMismatch(where);
        if ((node.kind == Kind::Min || node.kind == Kind::Max) &&
            (node.inputs.empty() || (!node.array && node.inputs.size() != 2)))
            throw Float::TooFewArguments(where);
        if ((node.kind == Kind::Pow && node.parameter < 0) || (node.kind == Kind::NRoot && node.parameter <= 0))
            throw Float::OutOfLimits(where);
        for (const auto& input : node.inputs)
            floating(input);
        for (const auto& weight : node.weights)
            Float::Limits::check(weight, where);
        seen.insert(identity, true);
    }

    std::uint64_t
    ModelDetail::FloatExpressionRecorder::append(Store& s, FloatExpressionRecord record, bool materialize,
                                                 const char* location) {
        StoreEdit edit(s, location);
        auto& records = edit.family(s.floats).expressions;
        record.result = 0;
        if (materialize)
            record.result = edit.append_variables(edit.family(s.floats).domains, s.float_retained, 1,
                                                  FloatDomain{Float::Limits::min, Float::Limits::max}, false);
        const std::uint64_t result = make_handle(s.origin, record.result);
        const std::uint32_t index = edit.reserve(records, 1);
        records.push_back(std::move(record));
        (void)edit.append_operation(OperationKind::FloatExpression, index);
        edit.commit();
        return result;
    }

    Model::FloatAux
    ModelDetail::FloatExpressionRecorder::materialize(Model& model, Model::FloatExpr expression) {
        Store& s = construction_store(Access::store(model), "expr(Model,float)");
        ExpressionNodeSet seen;
        validate(s, expression, "expr(Model,float)", seen);
        if (expression.id() != 0)
            return Access::make<Model::FloatAux>(expression.id());
        return Access::make<Model::FloatAux>(append(s,
                                                    {std::move(expression),
                                                     {},
                                                     0,
                                                     0,
                                                     FloatExpressionUse::Materialize,
                                                     FRT_EQ,
                                                     static_cast<unsigned char>(RM_EQV),
                                                     0},
                                                    true, "expr(Model,float)"));
    }

    void
    ModelDetail::FloatExpressionRecorder::relation(Model& model, const Model::FloatRelation& relation,
                                                   const Model::Reify* reification) {
        Store& s = construction_store(Access::store(model), "rel(Model,float expression)");
        ExpressionNodeSet seen;
        validate(s, Access::left(relation), "rel(Model,float expression)", seen);
        validate(s, Access::right(relation), "rel(Model,float expression)", seen);
        validate_relation(Access::relation(relation), "rel(Model,float expression)");
        unsigned char mode = static_cast<unsigned char>(RM_EQV), literal = 0;
        std::uint32_t control = 0;
        if (reification) {
            ReificationValidator::validate(s, *reification, "rel(Model,float expression)");
            mode = Access::mode(*reification);
            literal = Access::literal(*reification);
            control = handle_index(Access::control(*reification));
        }
        (void)append(s,
                     {Access::left(relation), Access::right(relation), 0, control,
                      reification ? FloatExpressionUse::Reify : FloatExpressionUse::Relation,
                      Access::relation(relation), mode, literal},
                     false, "rel(Model,float expression)");
    }

    Model::FloatAux
    expr(Model& model, Model::FloatExpr value) {
        return ModelDetail::FloatExpressionRecorder::materialize(model, std::move(value));
    }
    void
    rel(Model& model, const Model::FloatRelation& relation) {
        ModelDetail::FloatExpressionRecorder::relation(model, relation, nullptr);
    }
    void
    rel(Model& model, const Model::FloatRelation& relation, Model::Reify reification) {
        ModelDetail::FloatExpressionRecorder::relation(model, relation, &reification);
    }
    void
    ModelDetail::post_float_domain(Model& model, const Model::FloatExpr& variable, BoolRef result,
                                   const FloatVal& value) {
        ModelDependencies dependencies;
        dependencies.booleans = {result};
        dependencies.floats = {variable};
        post(model, "float domain", dependencies,
             ModelPropagatorCallback([variable, result, value](ModelPropagatorContext& context) {
                 Gecode::dom(context.home(), context.var(variable), value, Reify(context.var(result), RM_EQV));
             }));
    }
    void
    ModelDetail::post_float_domain(Model& model, const Model::FloatExpr& variable, BoolRef result, FloatNum minimum,
                                   FloatNum maximum) {
        ModelDependencies dependencies;
        dependencies.booleans = {result};
        dependencies.floats = {variable};
        post(model, "float domain", dependencies,
             ModelPropagatorCallback([variable, result, minimum, maximum](ModelPropagatorContext& context) {
                 Gecode::dom(context.home(), context.var(variable), minimum, maximum,
                             Reify(context.var(result), RM_EQV));
             }));
    }

} // namespace Gecode

// STATISTICS: model-any
