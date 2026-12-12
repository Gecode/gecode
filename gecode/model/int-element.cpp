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
        /// Whether \a kind is a Boolean payload, which needs a Boolean result.
        bool
        element_boolean(ModelElementPayloadKind kind) noexcept {
            return kind == ModelElementPayloadKind::ConstantBool || kind == ModelElementPayloadKind::BoolVariables;
        }

        void
        validate_element_payload(const ModelDetail::Store& s, ModelElementPayloadKind kind, const IntArgs* constants,
                                 std::span<const std::uint64_t> variables, const char* location) {
            const bool constant =
                kind == ModelElementPayloadKind::ConstantInt || kind == ModelElementPayloadKind::ConstantBool;
            // Callers choose the kind from the payload they pass.
            assert(constant == (constants != nullptr));
            const std::size_t count = constant ? static_cast<std::size_t>(constants->size()) : variables.size();
            if (count == 0)
                throw Int::ArgumentSizeMismatch(location);
            if (count > std::numeric_limits<std::uint32_t>::max())
                throw ModelLimitExceeded(std::string(location) + ": too many payload values");
            if (constant) {
                for (int value : *constants) {
                    Int::Limits::check(value, location);
                    if (kind == ModelElementPayloadKind::ConstantBool && value != 0 && value != 1)
                        throw ModelInvalidArgument(std::string(location) + ": Boolean constants must be 0 or 1");
                }
            } else if (kind == ModelElementPayloadKind::IntVariables) {
                for (std::uint64_t variable : variables)
                    ModelDetail::construction_validate<ModelDetail::IntFamily>(s, variable, location);
            } else {
                for (std::uint64_t variable : variables)
                    ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, variable, location);
            }
        }

        /**
         * Append the payload, \a constants when given and otherwise
         * \a variables, to \a lookups within \a edit and return the index
         * of its first entry.
         */
        std::uint32_t
        append_element_payload(ModelDetail::StoreEdit& edit, ModelDetail::LookupModule& lookups,
                               const IntArgs* constants, std::span<const std::uint64_t> variables) {
            if (constants) {
                const std::uint32_t first = edit.reserve(lookups.element_constants, constants->size());
                for (int value : *constants)
                    lookups.element_constants.push_back(value);
                return first;
            }
            const std::uint32_t first = edit.reserve(lookups.variables, variables.size());
            for (std::uint64_t variable : variables)
                lookups.variables.push_back(ModelDetail::handle_index(variable));
            return first;
        }

    } // namespace

    void
    ModelDetail::ElementRecorder::one_dimensional(Model& model, ModelElementPayloadKind kind, const IntArgs* constants,
                                                  std::span<const std::uint64_t> variables, IntRef selector, int offset,
                                                  std::uint64_t result, bool bool_result, IntPropLevel ipl,
                                                  bool result_constant) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "element(Model)");
        if (kind > ModelElementPayloadKind::BoolVariables || element_boolean(kind) != bool_result)
            throw ModelInvalidArgument("element(Model): payload kind does not match the result");
        validate_propagation_level(ipl, "element(Model)");
        ModelDetail::construction_validate<ModelDetail::IntFamily>(s, selector.id(), "element(Model)");
        if (result_constant) {
            Int::Limits::check(static_cast<std::int32_t>(result), "element(Model)");
            if (bool_result && result > 1)
                throw ModelInvalidArgument("element(Model): Boolean result must be 0 or 1");
        } else if (bool_result) {
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, result, "element(Model)");
        } else {
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, result, "element(Model)");
        }
        validate_element_payload(s, kind, constants, variables, "element(Model)");
        const bool constant =
            kind == ModelElementPayloadKind::ConstantInt || kind == ModelElementPayloadKind::ConstantBool;
        const std::size_t count = constant ? constants->size() : variables.size();
        validate_element_selectors(offset, count, "element(Model)");
        ModelDetail::StoreEdit edit(s, "element(Model)");
        auto& lookups = edit.family(s.lookups);
        const std::uint32_t first = append_element_payload(edit, lookups, constant ? constants : nullptr, variables);
        const std::uint32_t record = edit.reserve(lookups.elements, 1);
        lookups.elements.push_back(
            {first, static_cast<std::uint32_t>(count), ModelDetail::handle_index(selector.id()),
             result_constant ? static_cast<std::uint32_t>(result) : ModelDetail::handle_index(result), offset, kind,
             static_cast<unsigned char>(ipl), static_cast<unsigned char>(result_constant), 0});
        (void)edit.append_operation(ModelDetail::OperationKind::Element, record);
        edit.commit();
    }

    void
    ModelDetail::ElementRecorder::two_dimensional(Model& model, ModelElementPayloadKind kind, const IntArgs* constants,
                                                  std::span<const std::uint64_t> variables, IntRef column,
                                                  int column_offset, unsigned int width, IntRef row, int row_offset,
                                                  unsigned int height, std::uint64_t result, bool bool_result,
                                                  IntPropLevel ipl) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "element(Model,2d)");
        if (kind > ModelElementPayloadKind::BoolVariables || element_boolean(kind) != bool_result)
            throw ModelInvalidArgument("element(Model,2d): payload kind does not match the result");
        validate_propagation_level(ipl, "element(Model,2d)");
        ModelDetail::construction_validate<ModelDetail::IntFamily>(s, column.id(), "element(Model,2d)");
        ModelDetail::construction_validate<ModelDetail::IntFamily>(s, row.id(), "element(Model,2d)");
        if (bool_result)
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, result, "element(Model,2d)");
        else
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, result, "element(Model,2d)");
        validate_element_payload(s, kind, constants, variables, "element(Model,2d)");
        if (!width || !height || width > static_cast<unsigned int>(std::numeric_limits<int>::max()) ||
            height > static_cast<unsigned int>(std::numeric_limits<int>::max()))
            throw ModelInvalidArgument("element(Model,2d): invalid dimensions");
        const std::size_t count = constants ? constants->size() : variables.size();
        if (static_cast<std::uint64_t>(width) * height != count)
            throw Int::ArgumentSizeMismatch("element(Model,2d)");
        validate_element_selectors(column_offset, width, "element(Model,2d)");
        validate_element_selectors(row_offset, height, "element(Model,2d)");
        ModelDetail::StoreEdit edit(s, "element(Model,2d)");
        auto& lookups = edit.family(s.lookups);
        const std::uint32_t first = append_element_payload(edit, lookups, constants, variables);
        const std::uint32_t record = edit.reserve(lookups.elements2d, 1);
        lookups.elements2d.push_back({first,
                                      static_cast<std::uint32_t>(count),
                                      ModelDetail::handle_index(column.id()),
                                      ModelDetail::handle_index(row.id()),
                                      ModelDetail::handle_index(result),
                                      column_offset,
                                      width,
                                      row_offset,
                                      height,
                                      kind,
                                      static_cast<unsigned char>(ipl),
                                      {0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::Element2D, record);
        edit.commit();
    }

    namespace {
        template <class Var>
        ModelDetail::Pool<std::uint64_t>
        element_ids(const ModelDetail::Pool<Var>& variables) {
            ModelDetail::Pool<std::uint64_t> ids;
            ids.reserve(variables.size());
            for (Var variable : variables)
                ids.push_back(variable.id());
            return ids;
        }
        ModelDetail::Pool<std::uint64_t>
        element_ids(const Model::IntExprArgs& variables, const char* where) {
            return element_ids(ModelDetail::IntIdentity::extract(variables, where));
        }
        ModelDetail::Pool<std::uint64_t>
        element_ids(const Model::BoolExprArgs& variables, const char* where) {
            return element_ids(ModelDetail::BoolIdentity::extract(variables, where));
        }
        IntRef
        element_index(const Model::IntExpr& index) {
            return ModelDetail::IntIdentity::require(index, "element(Model): index", true);
        }
    } // namespace

    void
    element(Model& m, const IntArgs& a, const Model::IntExpr& x, int o, Model::IntExpr z, IntPropLevel p) {
        const IntRef result = ModelDetail::IntIdentity::require(std::move(z), "element(Model): result", true);
        ModelDetail::ElementRecorder::one_dimensional(m, ModelElementPayloadKind::ConstantInt, &a, {}, element_index(x),
                                                      o, result.id(), false, p);
    }
    void
    element(Model& m, const IntArgs& a, const Model::IntExpr& x, int o, Model::BoolExpr z, IntPropLevel p) {
        const BoolRef result = ModelDetail::BoolIdentity::require(std::move(z), "element(Model): result", true);
        ModelDetail::ElementRecorder::one_dimensional(m, ModelElementPayloadKind::ConstantBool, &a, {},
                                                      element_index(x), o, result.id(), true, p);
    }
    void
    element(Model& m, const Model::IntExprArgs& a, const Model::IntExpr& x, int o, Model::IntExpr z, IntPropLevel p) {
        const IntRef result = ModelDetail::IntIdentity::require(std::move(z), "element(Model): result", true);
        ModelDetail::ElementRecorder::one_dimensional(m, ModelElementPayloadKind::IntVariables, nullptr,
                                                      ModelDetail::view(element_ids(a, "element(Model)")),
                                                      element_index(x), o, result.id(), false, p);
    }
    void
    element(Model& m, const Model::IntExprArgs& a, const Model::IntExpr& x, int o, int z, IntPropLevel p) {
        Int::Limits::check(z, "element(Model)");
        ModelDetail::ElementRecorder::one_dimensional(
            m, ModelElementPayloadKind::IntVariables, nullptr, ModelDetail::view(element_ids(a, "element(Model)")),
            element_index(x), o, static_cast<std::uint32_t>(z), false, p, true);
    }
    void
    element(Model& m, const Model::BoolExprArgs& a, const Model::IntExpr& x, int o, Model::BoolExpr z, IntPropLevel p) {
        const BoolRef result = ModelDetail::BoolIdentity::require(std::move(z), "element(Model): result", true);
        ModelDetail::ElementRecorder::one_dimensional(m, ModelElementPayloadKind::BoolVariables, nullptr,
                                                      ModelDetail::view(element_ids(a, "element(Model)")),
                                                      element_index(x), o, result.id(), true, p);
    }
    void
    element(Model& m, const Model::BoolExprArgs& a, const Model::IntExpr& x, int o, int z, IntPropLevel p) {
        ModelDetail::ElementRecorder::one_dimensional(
            m, ModelElementPayloadKind::BoolVariables, nullptr, ModelDetail::view(element_ids(a, "element(Model)")),
            element_index(x), o, static_cast<std::uint32_t>(z), true, p, true);
    }

    void
    element(Model& m, const IntArgs& a, Model::IntExpr x, int xo, unsigned int w, Model::IntExpr y, int yo,
            unsigned int h, Model::IntExpr z, IntPropLevel p) {
        const char* where = "element(Model,2d)";
        const IntRef column = ModelDetail::IntIdentity::require(std::move(x), where);
        const IntRef row = ModelDetail::IntIdentity::require(std::move(y), where);
        const IntRef result = ModelDetail::IntIdentity::require(std::move(z), where);
        ModelDetail::ElementRecorder::two_dimensional(m, ModelElementPayloadKind::ConstantInt, &a, {}, column, xo, w,
                                                      row, yo, h, result.id(), false, p);
    }
    void
    element(Model& m, const IntArgs& a, Model::IntExpr x, int xo, unsigned int w, Model::IntExpr y, int yo,
            unsigned int h, Model::BoolExpr z, IntPropLevel p) {
        const char* where = "element(Model,2d)";
        const IntRef column = ModelDetail::IntIdentity::require(std::move(x), where);
        const IntRef row = ModelDetail::IntIdentity::require(std::move(y), where);
        const BoolRef result = ModelDetail::BoolIdentity::require(std::move(z), where);
        ModelDetail::ElementRecorder::two_dimensional(m, ModelElementPayloadKind::ConstantBool, &a, {}, column, xo, w,
                                                      row, yo, h, result.id(), true, p);
    }
    void
    element(Model& m, const Model::IntExprArgs& a, Model::IntExpr x, int xo, unsigned int w, Model::IntExpr y, int yo,
            unsigned int h, Model::IntExpr z, IntPropLevel p) {
        const char* where = "element(Model,2d)";
        const IntRef column = ModelDetail::IntIdentity::require(std::move(x), where);
        const IntRef row = ModelDetail::IntIdentity::require(std::move(y), where);
        const IntRef result = ModelDetail::IntIdentity::require(std::move(z), where);
        ModelDetail::ElementRecorder::two_dimensional(m, ModelElementPayloadKind::IntVariables, nullptr,
                                                      ModelDetail::view(element_ids(a, where)), column, xo, w, row, yo,
                                                      h, result.id(), false, p);
    }
    void
    element(Model& m, const Model::BoolExprArgs& a, Model::IntExpr x, int xo, unsigned int w, Model::IntExpr y, int yo,
            unsigned int h, Model::BoolExpr z, IntPropLevel p) {
        const char* where = "element(Model,2d)";
        const IntRef column = ModelDetail::IntIdentity::require(std::move(x), where);
        const IntRef row = ModelDetail::IntIdentity::require(std::move(y), where);
        const BoolRef result = ModelDetail::BoolIdentity::require(std::move(z), where);
        ModelDetail::ElementRecorder::two_dimensional(m, ModelElementPayloadKind::BoolVariables, nullptr,
                                                      ModelDetail::view(element_ids(a, where)), column, xo, w, row, yo,
                                                      h, result.id(), true, p);
    }

} // namespace Gecode

// STATISTICS: model-any
