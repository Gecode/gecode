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
#include <algorithm>
#include <gecode/model/posting-internal.hpp>
#include <span>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace {

        /// Coefficients that weight every one of \a n terms by one.
        IntArgs
        unit_weights(int n) {
            return IntArgs::create(n, 1, 0);
        }

        /**
         * Return the terms of sum(coefficients[i]*variables[i]) relation right
         * after validating the linear against \a s. Every entry of \a variables
         * must be plain (see IntIdentity::is_plain); default and foreign handles
         * are reported by construction validation.
         */
        ModelDetail::Pool<ModelDetail::LinearTerm>
        validated_linear(const ModelDetail::Store& s, const IntArgs& coefficients, const Model::IntExprArgs& variables,
                         IntRelType relation, int right, IntPropLevel ipl) {
            if (coefficients.size() != variables.size())
                throw Int::ArgumentSizeMismatch("linear(Model)");
            validate_relation(relation, "linear(Model)");
            validate_propagation_level(ipl, "linear(Model)");
            Int::Limits::check(right, "linear(Model)");

            ModelDetail::Pool<ModelDetail::LinearTerm> staged;
            staged.reserve(static_cast<std::size_t>(variables.size()));
            for (int i = 0; i < variables.size(); i++) {
                const std::uint64_t variable = ModelDetail::IntIdentity::first_term(variables[i]).id;
                ModelDetail::construction_validate<ModelDetail::IntFamily>(s, variable, "linear(Model)");
                Int::Limits::check(coefficients[i], "linear(Model)");
                staged.push_back({ModelDetail::handle_index(variable), coefficients[i]});
            }
            const std::size_t n = staged.size();
            Region region;
            ModelDetail::LinearTerm* combined = region.alloc<ModelDetail::LinearTerm>(static_cast<unsigned long>(n));
            std::ranges::copy(staged, combined);
            std::sort(combined, combined + n, [](const ModelDetail::LinearTerm& a, const ModelDetail::LinearTerm& b) {
                return a.variable < b.variable;
            });
            for (std::size_t i = 0; i < n;) {
                long long coefficient = 0;
                const std::uint32_t variable = combined[i].variable;
                do {
                    coefficient += combined[i++].coefficient;
                } while ((i < n) && (combined[i].variable == variable));
                Int::Limits::check(coefficient, "linear(Model)");
            }
            return staged;
        }

        /// Append the linear of \a terms within \a edit and return its record.
        std::uint32_t
        append_linear(ModelDetail::StoreEdit& edit, ModelDetail::Store& s,
                      const ModelDetail::Pool<ModelDetail::LinearTerm>& terms, IntRelType relation, int right,
                      IntPropLevel ipl) {
            const std::uint32_t first = edit.reserve(s.linear_terms, terms.size());
            s.linear_terms.append(terms.begin(), terms.end());
            const std::uint32_t linear = edit.reserve(s.linears, 1);
            s.linears.push_back({first, static_cast<std::uint32_t>(terms.size()), static_cast<unsigned char>(relation),
                                 static_cast<unsigned char>(ipl), right});
            return linear;
        }

        /// Record sum(coefficients[i]*variables[i]) relation right directly,
        /// without normalizing the terms.
        void
        record_linear(Model& model, const IntArgs& coefficients, const Model::IntExprArgs& variables,
                      IntRelType relation, int right, IntPropLevel ipl) {
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "linear(Model)");
            const auto terms = validated_linear(s, coefficients, variables, relation, right, ipl);
            ModelDetail::StoreEdit edit(s, "linear(Model)");
            const std::uint32_t linear = append_linear(edit, s, terms, relation, right, ipl);
            (void)edit.append_operation(ModelDetail::OperationKind::Linear, linear);
            edit.commit();
        }

        /// Record the direct linear of record_linear under \a reification.
        void
        record_reified_linear(Model& model, const IntArgs& coefficients, const Model::IntExprArgs& variables,
                              IntRelType relation, int right, Model::Reify reification, IntPropLevel ipl) {
            const char* where = "linear(Model, Model::Reify)";
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), where);
            ModelDetail::ReificationValidator::validate(s, reification, where);
            const auto terms = validated_linear(s, coefficients, variables, relation, right, ipl);
            ModelDetail::StoreEdit edit(s, where);
            const std::uint32_t linear = append_linear(edit, s, terms, relation, right, ipl);
            auto& reifications = edit.family(s.core).reifications;
            const std::uint32_t record = edit.reserve(reifications, 1);
            reifications.push_back(
                {linear,
                 Access::literal(reification) ? 0 : ModelDetail::handle_index(Access::control(reification)),
                 Access::mode(reification),
                 Access::literal(reification),
                 {0, 0, 0, 0, 0, 0}});
            (void)edit.append_operation(ModelDetail::OperationKind::Reified, record);
            edit.commit();
        }

    } // namespace

    /*
     * Integer linear: plain identity terms take the direct record, any other
     * affine terms are normalized through rel(IntRelation). An identity
     * right-hand side becomes one more term with coefficient -1.
     */

    void
    linear(Model& model, const IntArgs& coefficients, const Model::IntExprArgs& terms, IntRelType relation, int right,
           IntPropLevel ipl) {
        if (ModelDetail::IntIdentity::all_plain(terms)) {
            record_linear(model, coefficients, terms, relation, right, ipl);
            return;
        }
        rel(model, Access::make<Model::IntRelation>(sum(coefficients, terms), relation, right), ipl);
    }

    void
    linear(Model& model, const IntArgs& coefficients, const Model::IntExprArgs& terms, IntRelType relation, int right,
           Model::Reify reification, IntPropLevel ipl) {
        if (ModelDetail::IntIdentity::all_plain(terms)) {
            record_reified_linear(model, coefficients, terms, relation, right, reification, ipl);
            return;
        }
        rel(model, Access::make<Model::IntRelation>(sum(coefficients, terms), relation, right), reification, ipl);
    }

    void
    linear(Model& model, const IntArgs& coefficients, const Model::IntExprArgs& terms, IntRelType relation,
           Model::IntExpr right, IntPropLevel ipl) {
        const IntRef rhs = ModelDetail::IntIdentity::require(std::move(right), "linear(Model): right-hand side", true);
        linear(model, coefficients + (-1), terms + Model::IntExpr(rhs), relation, 0, ipl);
    }

    void
    linear(Model& model, const IntArgs& coefficients, const Model::IntExprArgs& terms, IntRelType relation,
           Model::IntExpr right, Model::Reify reification, IntPropLevel ipl) {
        const IntRef rhs = ModelDetail::IntIdentity::require(std::move(right), "linear(Model): right-hand side", true);
        linear(model, coefficients + (-1), terms + Model::IntExpr(rhs), relation, 0, reification, ipl);
    }

    void
    linear(Model& model, const Model::IntExprArgs& terms, IntRelType relation, int right, IntPropLevel ipl) {
        linear(model, unit_weights(terms.size()), terms, relation, right, ipl);
    }

    void
    linear(Model& model, const Model::IntExprArgs& terms, IntRelType relation, int right, Model::Reify reification,
           IntPropLevel ipl) {
        linear(model, unit_weights(terms.size()), terms, relation, right, reification, ipl);
    }

    void
    linear(Model& model, const Model::IntExprArgs& terms, IntRelType relation, Model::IntExpr right, IntPropLevel ipl) {
        linear(model, unit_weights(terms.size()), terms, relation, std::move(right), ipl);
    }

    void
    linear(Model& model, const Model::IntExprArgs& terms, IntRelType relation, Model::IntExpr right,
           Model::Reify reification, IntPropLevel ipl) {
        linear(model, unit_weights(terms.size()), terms, relation, std::move(right), reification, ipl);
    }

    void
    ModelDetail::BoolLinearRecorder::record(Model& model, const IntArgs& coefficients,
                                            std::span<const BoolRef> variables, IntRelType relation, int right,
                                            IntRef right_var, bool right_variable, BoolRef control, unsigned char mode,
                                            unsigned char literal, bool controlled, IntPropLevel ipl) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "linear(Model, BoolVar)");
        if (coefficients.size() != static_cast<int>(variables.size()))
            throw Int::ArgumentSizeMismatch("linear(Model, BoolVar)");
        if (variables.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("linear(Model, BoolVar): too many arguments");
        validate_relation(relation, "linear(Model, BoolVar)");
        validate_propagation_level(ipl, "linear(Model, BoolVar)");
        // Callers pass the mode of a validated reification.
        assert(mode <= std::to_underlying(RM_RIMP));
        if (right_variable)
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, right_var.id(), "linear(Model, BoolVar)");
        else
            Int::Limits::check(right, "linear(Model, BoolVar)");
        Region region;
        ModelDetail::BoolLinearTerm* staged =
            region.alloc<ModelDetail::BoolLinearTerm>(static_cast<unsigned long>(variables.size()));
        for (std::size_t i = 0; i < variables.size(); i++) {
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, variables[i].id(), "linear(Model, BoolVar)");
            const int coefficient = coefficients[static_cast<int>(i)];
            Int::Limits::check(coefficient, "linear(Model, BoolVar)");
            staged[i] = {ModelDetail::handle_index(variables[i].id()), coefficient};
        }
        if (controlled && !literal)
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, control.id(), "linear(Model, BoolVar)");
        if (right_variable &&
            ModelDetail::handle_index(right_var.id()) > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("linear(Model, BoolVar): right-hand variable index exhausted");
        ModelDetail::StoreEdit edit(s, "linear(Model, BoolVar)");
        append(edit, s, std::span<const ModelDetail::BoolLinearTerm>(staged, variables.size()),
               {0,
                0,
                controlled && !literal ? ModelDetail::handle_index(control.id()) : 0,
                static_cast<unsigned char>(relation),
                mode,
                literal,
                static_cast<unsigned char>(ipl),
                static_cast<unsigned char>(controlled),
                static_cast<unsigned char>(right_variable),
                {0, 0},
                right_variable ? static_cast<int>(ModelDetail::handle_index(right_var.id())) : right});
        edit.commit();
    }

    void
    ModelDetail::BoolLinearRecorder::append(StoreEdit& edit, Store& s, std::span<const BoolLinearTerm> terms,
                                            BoolLinearRecord record) {
        auto& core = edit.family(s.core);
        record.first = edit.reserve(core.bool_linear_terms, terms.size());
        record.count = static_cast<std::uint32_t>(terms.size());
        core.bool_linear_terms.append(terms.data(), terms.data() + terms.size());
        const std::uint32_t index = edit.reserve(core.bool_linears, 1);
        core.bool_linears.push_back(record);
        (void)edit.append_operation(OperationKind::BoolLinear, index);
    }

    /*
     * Boolean linear: every term is a BoolRef/BoolAux identity, and an
     * identity right-hand side is stored in the record itself.
     */

    void
    linear(Model& model, const IntArgs& coefficients, const Model::BoolExprArgs& terms, IntRelType relation, int right,
           IntPropLevel ipl) {
        ModelDetail::BoolLinearRecorder::record(
            model, coefficients, ModelDetail::view(ModelDetail::BoolIdentity::extract(terms, "linear(Model, BoolVar)")),
            relation, right, IntRef(), false, BoolRef(), 0, 0, false, ipl);
    }

    void
    linear(Model& model, const IntArgs& coefficients, const Model::BoolExprArgs& terms, IntRelType relation, int right,
           Model::Reify reification, IntPropLevel ipl) {
        const auto variables = ModelDetail::BoolIdentity::extract(terms, "linear(Model, BoolVar)");
        ModelDetail::ReificationValidator::validate(model, reification, "linear(Model, BoolVar)");
        ModelDetail::BoolLinearRecorder::record(model, coefficients, ModelDetail::view(variables), relation, right,
                                                IntRef(), false, Access::make<BoolRef>(Access::control(reification)),
                                                Access::mode(reification), Access::literal(reification), true, ipl);
    }

    void
    linear(Model& model, const IntArgs& coefficients, const Model::BoolExprArgs& terms, IntRelType relation,
           Model::IntExpr right, IntPropLevel ipl) {
        const IntRef rhs = ModelDetail::IntIdentity::require(std::move(right), "linear(Model): right-hand side", true);
        ModelDetail::BoolLinearRecorder::record(
            model, coefficients, ModelDetail::view(ModelDetail::BoolIdentity::extract(terms, "linear(Model, BoolVar)")),
            relation, 0, rhs, true, BoolRef(), 0, 0, false, ipl);
    }

    void
    linear(Model& model, const IntArgs& coefficients, const Model::BoolExprArgs& terms, IntRelType relation,
           Model::IntExpr right, Model::Reify reification, IntPropLevel ipl) {
        const IntRef rhs = ModelDetail::IntIdentity::require(std::move(right), "linear(Model): right-hand side", true);
        const auto variables = ModelDetail::BoolIdentity::extract(terms, "linear(Model, BoolVar)");
        ModelDetail::ReificationValidator::validate(model, reification, "linear(Model, BoolVar)");
        ModelDetail::BoolLinearRecorder::record(model, coefficients, ModelDetail::view(variables), relation, 0, rhs,
                                                true, Access::make<BoolRef>(Access::control(reification)),
                                                Access::mode(reification), Access::literal(reification), true, ipl);
    }

    void
    linear(Model& model, const Model::BoolExprArgs& terms, IntRelType relation, int right, IntPropLevel ipl) {
        linear(model, unit_weights(terms.size()), terms, relation, right, ipl);
    }

    void
    linear(Model& model, const Model::BoolExprArgs& terms, IntRelType relation, int right, Model::Reify reification,
           IntPropLevel ipl) {
        linear(model, unit_weights(terms.size()), terms, relation, right, reification, ipl);
    }

    void
    linear(Model& model, const Model::BoolExprArgs& terms, IntRelType relation, Model::IntExpr right,
           IntPropLevel ipl) {
        linear(model, unit_weights(terms.size()), terms, relation, std::move(right), ipl);
    }

    void
    linear(Model& model, const Model::BoolExprArgs& terms, IntRelType relation, Model::IntExpr right,
           Model::Reify reification, IntPropLevel ipl) {
        linear(model, unit_weights(terms.size()), terms, relation, std::move(right), reification, ipl);
    }

} // namespace Gecode

// STATISTICS: model-any
