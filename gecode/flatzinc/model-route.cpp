/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment:
 *     http://www.gecode.dev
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
 *
 */

#include <gecode/flatzinc/model-route-internal.hh>
#include <unordered_map>
#include <string_view>
#include <utility>

namespace Gecode::FlatZinc {

    using namespace ModelRouteDetail;

    std::string
    ModelRouteDetail::model_message(const char* message) {
        const std::string_view text = message;
        const std::size_t separator = text.find(": ");
        if (separator == std::string_view::npos)
            return std::string(text);
        const std::string_view location = text.substr(0, separator);
        if (location.starts_with("Model::") || (location.contains("(Model") && location.ends_with(')')))
            return std::string(text.substr(separator + 2));
        return std::string(text);
    }

    ModelRoute::ModelRoute(ModelCompileOptions options0) : options(std::move(options0)) {
        try {
            (void)model_compile_pipeline(options);
        } catch (const ModelInvalidArgument& error) {
            throw FlatZinc::Error("Model FlatZinc options", model_message(error.what()));
        }
    }

    std::vector<std::string>
    ModelRoute::pipeline() const {
        return model_compile_pipeline(options);
    }

    const CompiledModel&
    ModelRoute::compiled_model() const {
        if (!compiled_ready)
            throw FlatZinc::Error("Model FlatZinc", "route was not compiled");
        return compiled;
    }

    IntSet
    int_set(AST::Node* node) {
        AST::SetLit* literal = node->get_set();
        if (literal->interval)
            return IntSet(literal->min, literal->max);
        return IntSet(literal->s.data(), static_cast<int>(literal->s.size()));
    }

    IntArgs
    int_literals(AST::Node* node, int offset, const std::string& message) {
        if (!message.empty() && !node->is_array())
            throw AST::TypeError(message);
        AST::Array* array = node->get_array();
        IntArgs result(static_cast<int>(array->a.size()) + offset);
        for (int i = 0; i < offset; i++)
            result[i] = 0;
        for (std::size_t i = 0; i < array->a.size(); i++) {
            AST::Node* value = array->a[i];
            if (!message.empty() && !value->is_int())
                throw AST::TypeError(message);
            result[static_cast<int>(i) + offset] = value->get_int();
        }
        return result;
    }

#ifdef GECODE_HAS_FLOAT_VARS
    FloatValArgs
    float_literals(AST::Node* node, int offset, const std::string& message) {
        if (!message.empty() && !node->is_array())
            throw AST::TypeError(message);
        AST::Array* array = node->get_array();
        FloatValArgs result(static_cast<int>(array->a.size()) + offset);
        for (int i = 0; i < offset; i++)
            result[i] = 0.0;
        for (std::size_t i = 0; i < array->a.size(); i++) {
            AST::Node* value = array->a[i];
            if (!message.empty() && !value->is_float())
                throw AST::TypeError(message);
            result[static_cast<int>(i) + offset] = value->get_float();
        }
        return result;
    }
#endif

    void
    check_arity(const ConExpr& c, const PredicateRow& row) {
        const std::size_t size = c.args == nullptr ? 0U : c.args->a.size();
        if (std::cmp_less(size, row.arity.min) || std::cmp_greater(size, row.arity.max))
            throw AST::TypeError("invalid arguments in " + c.id);
    }

    void
    ModelRoute::validate_run([[maybe_unused]] const FlatZincOptions& driver_options) const {
        if (!compiled_ready)
            throw FlatZinc::Error("Model FlatZinc", "route was not compiled");
#ifndef GECODE_HAS_GIST
        if (driver_options.mode() == SM_GIST)
            throw FlatZinc::Error("FlatZinc", "Gist mode is unavailable in this build");
#endif
    }

    namespace ModelRouteDetail {

        Model::IntExpr
        int_expression(const std::vector<IntRef>& ints, AST::Node* node, const std::string& predicate) {
            if (node->is_int_var()) {
                const int index = node->get_int_var();
                if ((index < 0) || (static_cast<std::size_t>(index) >= ints.size()))
                    throw AST::TypeError("invalid integer variable in " + predicate);
                return Model::IntExpr(ints[index]);
            }
            if (node->is_int())
                return Model::IntExpr(node->get_int());
            throw AST::TypeError("integer expression expected in " + predicate);
        }

        IntRef
        int_variable(Model& model, const std::vector<IntRef>& ints, AST::Node* node, const std::string& predicate) {
            if (node->is_int())
                return model.int_var(node->get_int(), node->get_int());
            if (node->is_int_var()) {
                const int index = node->get_int_var();
                if (index >= 0 && static_cast<std::size_t>(index) < ints.size())
                    return ints[index];
            }
            throw AST::TypeError("integer variable expected in " + predicate);
        }

        BoolRef
        bool_variable(Model& model, const std::vector<BoolRef>& bools, AST::Node* node, const std::string& predicate) {
            if (node->is_bool()) {
                const int value = node->get_bool() ? 1 : 0;
                return model.bool_var(value, value);
            }
            if (node->is_bool_var()) {
                const int index = node->get_bool_var();
                if (index >= 0 && static_cast<std::size_t>(index) < bools.size())
                    return bools[index];
            }
            throw AST::TypeError("Boolean variable expected in " + predicate);
        }

#ifdef GECODE_HAS_FLOAT_VARS
        FloatRef
        float_variable(Model& model, const std::vector<FloatRef>& floats, AST::Node* node,
                       const std::string& predicate) {
            if (node->is_float()) {
                const double value = node->get_float();
                return model.float_var(value, value);
            }
            if (node->is_float_var()) {
                const int index = node->get_float_var();
                if (index >= 0 && static_cast<std::size_t>(index) < floats.size())
                    return floats[index];
            }
            throw AST::TypeError("float variable expected in " + predicate);
        }

        std::vector<FloatRef>
        float_array(Model& model, const std::vector<FloatRef>& floats, AST::Node* node, const std::string& predicate) {
            AST::Array* array = node->get_array();
            std::vector<FloatRef> result;
            result.reserve(array->a.size());
            for (AST::Node* element : array->a)
                result.push_back(float_variable(model, floats, element, predicate));
            return result;
        }
#endif

        std::vector<BoolRef>
        bool_array(Model& model, const std::vector<BoolRef>& bools, AST::Node* node, const std::string& predicate) {
            AST::Array* array = node->get_array();
            std::vector<BoolRef> result;
            result.reserve(array->a.size());
            for (AST::Node* element : array->a)
                result.push_back(bool_variable(model, bools, element, predicate));
            return result;
        }

        std::vector<IntRef>
        int_array(Model& model, const std::vector<IntRef>& ints, AST::Node* node, const std::string& predicate,
                  const char* expected) {
            if (expected != nullptr && !node->is_array())
                throw AST::TypeError(expected + (" expected in " + predicate));
            AST::Array* array = node->get_array();
            std::vector<IntRef> result;
            result.reserve(array->a.size());
            for (AST::Node* element : array->a) {
                if (expected != nullptr && !element->is_int() && !element->is_int_var())
                    throw AST::TypeError(expected + (" expected in " + predicate));
                result.push_back(int_variable(model, ints, element, predicate));
            }
            return result;
        }

        IntSetArgs
        int_set_array(AST::Node* node) {
            AST::Array* array = node->get_array();
            IntSetArgs result(static_cast<int>(array->a.size()));
            for (int i = 0; i < result.size(); i++)
                result[i] = int_set(array->a[static_cast<std::size_t>(i)]);
            return result;
        }

#ifdef GECODE_HAS_SET_VARS
        SetRef
        set_variable(const std::vector<SetRef>& sets, AST::Node* node, const std::string& message,
                     const std::string& predicate) {
            if (!node->is_set_var())
                throw AST::TypeError(message);
            const int index = node->get_set_var();
            if (index < 0 || static_cast<std::size_t>(index) >= sets.size())
                throw AST::TypeError("invalid set variable in " + predicate);
            return sets[index];
        }
#endif

        Model::Reify
        reification(BoolForm form, const FlatZincBool& control) {
            if (control.is_constant())
                return form == BoolForm::Imp ? imp(control.value()) : eqv(control.value());
            return form == BoolForm::Imp ? imp(control.variable()) : eqv(control.variable());
        }

        Model::Reify
        bool_control(Model& model, const std::vector<BoolRef>& bools, BoolForm form, AST::Node* node,
                     const std::string& predicate) {
            if (node->is_bool())
                return reification(form, FlatZincBool::constant(node->get_bool()));
            return reification(form, bool_variable(model, bools, node, predicate));
        }

    } // namespace ModelRouteDetail

    namespace {
        using PredicateIndex = std::unordered_map<std::string, const PredicateRow*>;

        /// The lookup index over the exact names and derived aliases of the
        /// rows of every family segment in \a segments
        PredicateIndex
        predicate_index(const std::vector<ModelRoute::PredicateRows>& segments) {
            PredicateIndex index;
            for (const ModelRoute::PredicateRows& segment : segments)
                for (std::size_t i = 0; i < segment.size; i++)
                    index.emplace(segment.rows[i].name, &segment.rows[i]);
            // Exact names come first, so they shadow derived aliases.
            for (const ModelRoute::PredicateRows& segment : segments)
                for (std::size_t i = 0; i < segment.size; i++)
                    if (segment.rows[i].spelling == PredicateSpelling::Prefixed)
                        for (const char* prefix : {"gecode_", "fzn_"})
                            index.emplace(std::string(prefix) + segment.rows[i].name, &segment.rows[i]);
            return index;
        }
    } // namespace

    std::vector<ModelRoute::PredicateRows>
    ModelRoute::predicate_segments() {
        return {int_predicate_rows(),   bool_predicate_rows(), graph_predicate_rows(),
#ifdef GECODE_HAS_SET_VARS
                set_predicate_rows(),
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                float_predicate_rows(),
#endif
                search_predicate_rows()};
    }

    const PredicateRow*
    find_predicate(const std::string& spelling) {
        static const PredicateIndex index = predicate_index(ModelRoute::predicate_segments());
        const PredicateIndex::const_iterator row = index.find(spelling);
        return row == index.end() ? nullptr : row->second;
    }

    void
    ModelRoute::post_constraint(const ConExpr& constraint, IntPropLevel ipl) {
        const PredicateRow* row = find_predicate(constraint.id);
        if (row == nullptr)
            throw FlatZinc::Error("Model FlatZinc predicate", "unsupported predicate " + constraint.id, constraint.ann);
        check_arity(constraint, *row);
        (this->*row->model)(constraint, ipl);
    }

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
