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

#ifndef GECODE_FLATZINC_MODEL_ROUTE_INTERNAL_HH
#define GECODE_FLATZINC_MODEL_ROUTE_INTERNAL_HH

#include <gecode/flatzinc/model-route.hh>

#include <string>
#include <vector>

// Helpers shared by the Model route family sources (model-route*.cpp).

namespace Gecode::FlatZinc::ModelRouteDetail {

    /// The Model route handler of a predicate table row
    using ModelHandler = void (ModelRoute::*)(const ConExpr&, IntPropLevel);

    /// A row posted under its name and its gecode_ and fzn_ aliases
    constexpr PredicateRow
    prefixed(const char* name, PredicateArity arity, ModelHandler model) {
        return {name, PredicateSpelling::Prefixed, arity, model};
    }

    /// A row posted under exactly its name
    constexpr PredicateRow
    exact(const char* name, PredicateArity arity, ModelHandler model) {
        return {name, PredicateSpelling::Exact, arity, model};
    }

    /// The integer literal or variable \a node of \a predicate as an expression
    Model::IntExpr int_expression(const std::vector<IntRef>& ints, AST::Node* node, const std::string& predicate);

    /// The integer variable \a node of \a predicate, or a fixed variable for a
    /// literal
    IntRef int_variable(Model& model, const std::vector<IntRef>& ints, AST::Node* node, const std::string& predicate);

    /// The Boolean variable \a node of \a predicate, or a fixed variable for a
    /// literal
    BoolRef bool_variable(Model& model, const std::vector<BoolRef>& bools, AST::Node* node,
                          const std::string& predicate);

#ifdef GECODE_HAS_FLOAT_VARS
    /// The float variable \a node of \a predicate, or a fixed variable for a
    /// literal
    FloatRef float_variable(Model& model, const std::vector<FloatRef>& floats, AST::Node* node,
                            const std::string& predicate);

    /// The float variables and literals of the array \a node of \a predicate
    std::vector<FloatRef> float_array(Model& model, const std::vector<FloatRef>& floats, AST::Node* node,
                                      const std::string& predicate);
#endif

    /// The Boolean variables and literals of the array \a node of \a predicate
    std::vector<BoolRef> bool_array(Model& model, const std::vector<BoolRef>& bools, AST::Node* node,
                                    const std::string& predicate);

    /// The integer variables and literals of the array \a node of \a predicate;
    /// with \a expected, any other node throws AST::TypeError naming it
    std::vector<IntRef> int_array(Model& model, const std::vector<IntRef>& ints, AST::Node* node,
                                  const std::string& predicate, const char* expected = nullptr);

    /// The integer set literals of the array \a node
    IntSetArgs int_set_array(AST::Node* node);

#ifdef GECODE_HAS_SET_VARS
    /// The set variable \a node; anything else throws AST::TypeError(\a message)
    SetRef set_variable(const std::vector<SetRef>& sets, AST::Node* node, const std::string& message,
                        const std::string& predicate);
#endif

    /// The Model library error \a message without the internal function name
    /// that leads it, such as "Model::compile: " or "cumulatives(Model,ends): "
    std::string model_message(const char* message);

    /// The reification of a predicate of \a form by \a control
    Model::Reify reification(BoolForm form, const FlatZincBool& control);

    /// The reification of a predicate of \a form by the Boolean literal or
    /// variable \a node
    Model::Reify bool_control(Model& model, const std::vector<BoolRef>& bools, BoolForm form, AST::Node* node,
                              const std::string& predicate);

} // namespace Gecode::FlatZinc::ModelRouteDetail

#endif

// STATISTICS: flatzinc-any
