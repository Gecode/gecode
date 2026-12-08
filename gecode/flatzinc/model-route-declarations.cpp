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

#include <algorithm>
#include <gecode/flatzinc/model-route-internal.hh>

namespace Gecode::FlatZinc {

    using namespace ModelRouteDetail;

    namespace {

        /// Whether \a candidate is an array of exactly the integer variables of
        /// \a target
        bool
        same_integer_variables(const AST::Array* target, AST::Node* candidate) {
            if ((candidate == nullptr) || !candidate->is_array())
                return false;
            AST::Array* expected = candidate->get_array();
            if (target->a.size() != expected->a.size())
                return false;
            for (std::size_t i = 0; i < target->a.size(); i++)
                if (!target->a[i]->is_int_var() || !expected->a[i]->is_int_var() ||
                    (target->a[i]->get_int_var() != expected->a[i]->get_int_var()))
                    return false;
            return true;
        }

        /// Whether \a a and \a b are the same declared variable
        bool
        same_variable(AST::Node* a, AST::Node* b) {
            return (a->is_int_var() && b->is_int_var() && a->get_int_var() == b->get_int_var()) ||
                   (a->is_bool_var() && b->is_bool_var() && a->get_bool_var() == b->get_bool_var())
#ifdef GECODE_HAS_SET_VARS
                   || (a->is_set_var() && b->is_set_var() && a->get_set_var() == b->get_set_var())
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                   || (a->is_float_var() && b->is_float_var() && a->get_float_var() == b->get_float_var())
#endif
                ;
        }

    } // namespace

    unsigned char
    ModelRoute::declaration_flags(const VarSpec& vs) {
        return (vs.introduced ? Introduced : 0) | (vs.func_dep ? FunctionallyDependent : 0);
    }

    AST::Call*
    ModelRoute::defines_var_call(const ConExpr& constraint) {
        AST::Array* annotations = dynamic_cast<AST::Array*>(constraint.ann);
        if (annotations == nullptr)
            return nullptr;
        AST::Call* definition = nullptr;
        for (AST::Node* node : annotations->a)
            if (node->is_call("defines_var")) {
                if (definition != nullptr)
                    throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                          "multiple defines_var annotations on " + constraint.id, constraint.ann);
                definition = dynamic_cast<AST::Call*>(node);
            }
        return definition;
    }

    void
    ModelRoute::init(int int_vars, int bool_vars, int set_vars, int float_vars) {
#ifndef GECODE_HAS_SET_VARS
        if (set_vars != 0)
            throw FlatZinc::Error("Model FlatZinc declaration", "set variables are not supported by this build");
#endif
#ifndef GECODE_HAS_FLOAT_VARS
        if (float_vars != 0)
            throw FlatZinc::Error("Model FlatZinc declaration", "float variables are not supported by this build");
#endif
        ints.reserve(int_vars);
        bools.reserve(bool_vars);
        int_declarations.reserve(int_vars);
        bool_declarations.reserve(bool_vars);
#ifdef GECODE_HAS_SET_VARS
        sets.reserve(set_vars);
        set_declarations.reserve(set_vars);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        floats.reserve(float_vars);
        float_declarations.reserve(float_vars);
#endif
    }

    void
    ModelRoute::new_int_var(IntVarSpec* vs) {
        const unsigned char flags = declaration_flags(*vs);
        if (vs->alias) {
            if ((vs->i < 0) || (static_cast<std::size_t>(vs->i) >= ints.size()))
                throw FlatZinc::Error("Model FlatZinc declaration", "invalid integer alias");
            ints.push_back(ints[vs->i]);
            int_declarations.push_back({flags});
            return;
        }
        int min = Int::Limits::min;
        int max = Int::Limits::max;
        bool empty_domain = false;
        if (vs->assigned) {
            min = max = vs->i;
        } else if (vs->domain()) {
            AST::SetLit* domain = vs->domain.some();
            if (domain->interval) {
                min = domain->min;
                max = domain->max;
                empty_domain = min > max;
            } else {
                empty_domain = domain->s.empty();
                if (!empty_domain) {
                    min = *std::ranges::min_element(domain->s);
                    max = *std::ranges::max_element(domain->s);
                }
            }
        }
        try {
            // An empty domain records a placeholder variable constrained to the
            // empty set, which fails the root when it is lowered.
            ints.push_back(empty_domain ? model.int_var(0, 0) : model.int_var(min, max));
            if (empty_domain) {
                dom(model, ints.back(), IntSet::empty);
            } else if (!vs->assigned && vs->domain() && !vs->domain.some()->interval) {
                AST::SetLit* domain = vs->domain.some();
                IntSet values(domain->s.data(), static_cast<int>(domain->s.size()));
                dom(model, ints.back(), values);
            }
            int_declarations.push_back({flags});
        } catch (std::exception& error) {
            throw FlatZinc::Error("Model FlatZinc declaration", model_message(error.what()));
        }
    }

    void
    ModelRoute::new_bool_var(BoolVarSpec* vs) {
        const unsigned char flags = declaration_flags(*vs);
        if (vs->alias) {
            if ((vs->i < 0) || (static_cast<std::size_t>(vs->i) >= bools.size()))
                throw FlatZinc::Error("Model FlatZinc declaration", "invalid Boolean alias");
            bools.push_back(bools[vs->i]);
            bool_declarations.push_back({flags});
            return;
        }
        const int min = vs->assigned ? vs->i : (vs->domain() ? std::min(1, std::max(0, vs->domain.some()->min)) : 0);
        const int max = vs->assigned ? vs->i : (vs->domain() ? std::max(0, std::min(1, vs->domain.some()->max)) : 1);
        try {
            bools.push_back(model.bool_var(min, max));
            bool_declarations.push_back({flags});
        } catch (std::exception& error) {
            throw FlatZinc::Error("Model FlatZinc declaration", model_message(error.what()));
        }
    }

#ifdef GECODE_HAS_SET_VARS
    void
    ModelRoute::new_set_var(SetVarSpec* vs) {
        const unsigned char flags = declaration_flags(*vs);
        if (vs->alias) {
            if (vs->i < 0 || static_cast<std::size_t>(vs->i) >= sets.size())
                throw FlatZinc::Error("Model FlatZinc declaration", "invalid set alias");
            sets.push_back(sets[vs->i]);
            set_declarations.push_back({flags});
            return;
        }
        try {
            if (vs->assigned) {
                if (!vs->upper_bound())
                    throw FlatZinc::Error("Model FlatZinc declaration", "assigned set has no value");
                IntSet value = int_set(vs->upper_bound.some());
                sets.push_back(model.set_var(value, value, value.size(), value.size()));
            } else if (vs->upper_bound()) {
                IntSet upper = int_set(vs->upper_bound.some());
                sets.push_back(model.set_var(IntSet::empty, upper, 0, upper.size()));
            } else {
                sets.push_back(model.set_var(IntSet::empty, IntSet(Set::Limits::min, Set::Limits::max)));
            }
            set_declarations.push_back({flags});
        } catch (const FlatZinc::Error&) {
            throw;
        } catch (const std::exception& error) {
            throw FlatZinc::Error("Model FlatZinc declaration", model_message(error.what()));
        }
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    void
    ModelRoute::new_float_var(FloatVarSpec* vs) {
        const unsigned char flags = declaration_flags(*vs);
        if (vs->alias) {
            if (vs->i < 0 || static_cast<std::size_t>(vs->i) >= floats.size())
                throw FlatZinc::Error("Model FlatZinc declaration", "invalid float alias");
            floats.push_back(floats[vs->i]);
            float_declarations.push_back({flags});
            return;
        }
        const double min = vs->domain() ? vs->domain.some().first : Float::Limits::min;
        const double max = vs->domain() ? vs->domain.some().second : Float::Limits::max;
        try {
            if (min > max) {
                floats.push_back(model.float_var(0.0, 0.0));
                rel(model, floats.back(), FRT_EQ, FloatVal(1.0));
            } else {
                floats.push_back(model.float_var(min, max));
            }
            float_declarations.push_back({flags});
        } catch (const std::exception& error) {
            throw FlatZinc::Error("Model FlatZinc declaration", model_message(error.what()));
        }
    }
#endif

    AST::Node*
    ModelRoute::defined_variable(const ConExpr& constraint, AST::Node* expected) const {
        AST::Call* definition = defines_var_call(constraint);
        if (definition == nullptr)
            return nullptr;
        AST::Node* target = definition->args;
        if ((target == nullptr) || (!target->is_int_var() && !target->is_bool_var()
#ifdef GECODE_HAS_SET_VARS
                                    && !target->is_set_var()
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                                    && !target->is_float_var()
#endif
                                        ))
            throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                  "defines_var requires one scalar variable on " + constraint.id, constraint.ann);
        if (!same_variable(target, expected))
            throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                  "defines_var target does not match the result of " + constraint.id, constraint.ann);
        return target;
    }

    void
    ModelRoute::check_defined_variable(const ConExpr& constraint, AST::Node* expected) const {
        (void)defined_variable(constraint, expected);
    }

    void
    ModelRoute::mark_defined_variable(const ConExpr& constraint, AST::Node* expected) {
        AST::Node* target = defined_variable(constraint, expected);
        if (target == nullptr)
            return;
        if (target->is_int_var()) {
            const int index = target->get_int_var();
            if (index < 0 || static_cast<std::size_t>(index) >= int_declarations.size())
                throw AST::TypeError("invalid integer defines_var target in " + constraint.id);
            int_declarations[index].flags |= FunctionallyDependent;
        } else if (target->is_bool_var()) {
            const int index = target->get_bool_var();
            if (index < 0 || static_cast<std::size_t>(index) >= bool_declarations.size())
                throw AST::TypeError("invalid Boolean defines_var target in " + constraint.id);
            bool_declarations[index].flags |= FunctionallyDependent;
        }
#ifdef GECODE_HAS_SET_VARS
        else if (target->is_set_var()) {
            const int index = target->get_set_var();
            if (index < 0 || static_cast<std::size_t>(index) >= set_declarations.size())
                throw AST::TypeError("invalid set defines_var target in " + constraint.id);
            set_declarations[index].flags |= FunctionallyDependent;
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        else {
            const int index = target->get_float_var();
            if (index < 0 || static_cast<std::size_t>(index) >= float_declarations.size())
                throw AST::TypeError("invalid float defines_var target in " + constraint.id);
            float_declarations[index].flags |= FunctionallyDependent;
        }
#endif
    }

    AST::Array*
    ModelRoute::defined_integer_array(const ConExpr& constraint, AST::Node* first, AST::Node* second) const {
        AST::Call* definition = defines_var_call(constraint);
        if (definition == nullptr)
            return nullptr;
        if ((definition->args == nullptr) || !definition->args->is_array())
            throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                  "defines_var requires an integer variable array on " + constraint.id, constraint.ann);
        AST::Array* target = definition->args->get_array();
        if (!same_integer_variables(target, first) && !same_integer_variables(target, second))
            throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                  "defines_var target does not match a result array of " + constraint.id,
                                  constraint.ann);
        for (AST::Node* node : target->a) {
            const int index = node->get_int_var();
            if (index < 0 || static_cast<std::size_t>(index) >= int_declarations.size())
                throw AST::TypeError("invalid integer defines_var target in " + constraint.id);
        }
        return target;
    }

    void
    ModelRoute::check_defined_integer_array(const ConExpr& constraint, AST::Node* first, AST::Node* second) const {
        (void)defined_integer_array(constraint, first, second);
    }

    void
    ModelRoute::mark_defined_integer_array(const ConExpr& constraint, AST::Node* first, AST::Node* second) {
        AST::Array* target = defined_integer_array(constraint, first, second);
        if (target == nullptr)
            return;
        for (AST::Node* node : target->a)
            int_declarations[node->get_int_var()].flags |= FunctionallyDependent;
    }

    AST::Node*
    ModelRoute::defined_argument(const ConExpr& constraint, AST::Node* arguments) const {
        AST::Call* definition = defines_var_call(constraint);
        if (definition == nullptr)
            return nullptr;
        AST::Node* target = definition->args;
        const std::vector<AST::Node*>& nodes = arguments->get_array()->a;
        if (target == nullptr ||
            std::ranges::none_of(nodes, [target](AST::Node* node) { return same_variable(target, node); }))
            throw FlatZinc::Error("Model FlatZinc constraint annotation",
                                  "defines_var target is not an argument of " + constraint.id, constraint.ann);
        check_defined_variable(constraint, target);
        return target;
    }

    void
    ModelRoute::objective(int variable, bool is_int, Sense sense) {
        if (!is_int) {
#ifdef GECODE_HAS_FLOAT_VARS
            if ((variable < 0) || static_cast<std::size_t>(variable) >= floats.size())
                throw FlatZinc::Error("Model FlatZinc solve", "invalid float objective variable");
            try {
                if (sense == Sense::Minimize)
                    Gecode::minimize(model, floats[variable]);
                else
                    Gecode::maximize(model, floats[variable]);
                objective_index = variable;
                objective_is_float = true;
            } catch (const std::exception& error) {
                throw FlatZinc::Error("Model FlatZinc solve", model_message(error.what()));
            }
#else
            throw FlatZinc::Error("Model FlatZinc solve", "float objectives are not supported by this build");
#endif
        } else {
            if ((variable < 0) || (static_cast<std::size_t>(variable) >= ints.size()))
                throw FlatZinc::Error("Model FlatZinc solve", "invalid integer objective variable");
            try {
                if (sense == Sense::Minimize)
                    Gecode::minimize(model, ints[variable]);
                else
                    Gecode::maximize(model, ints[variable]);
                objective_index = variable;
                objective_is_float = false;
            } catch (std::exception& error) {
                throw FlatZinc::Error("Model FlatZinc solve", model_message(error.what()));
            }
        }
    }

    void
    ModelRoute::objective_literal() {
        _literal_objective = true;
    }

    bool
    ModelRoute::literal_objective() const {
        return _literal_objective;
    }

    int
    ModelRoute::variable_count() const {
        return static_cast<int>(ints.size() + bools.size()
#ifdef GECODE_HAS_FLOAT_VARS
                                + floats.size()
#endif
#ifdef GECODE_HAS_SET_VARS
                                + sets.size()
#endif
        );
    }

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
