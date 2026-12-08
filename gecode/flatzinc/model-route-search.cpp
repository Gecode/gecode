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
#include <gecode/flatzinc/branch.hh>
#include <gecode/flatzinc/plugin-internal.hh>
#include <type_traits>
#include <utility>

namespace Gecode::FlatZinc {

    using namespace ModelRouteDetail;

    namespace {

        void
        flatten_annotations(AST::Array* annotations, std::vector<AST::Node*>& flattened) {
            for (AST::Node* annotation : annotations->a) {
                if (annotation->is_call("seq_search")) {
                    AST::Call* call = annotation->get_call();
                    if (call->args->is_array())
                        flatten_annotations(call->args->get_array(), flattened);
                    else
                        flattened.push_back(call->args);
                } else {
                    flattened.push_back(annotation);
                }
            }
        }

        bool
        model_int_var_selector(const TieBreak<IntVarBranch>& selector) {
            return (selector.a.select() != IntVarBranch::SEL_SIZE_MAX) &&
                   (selector.a.select() != IntVarBranch::SEL_MAX_MAX);
        }

        bool
        model_int_value_selector(const IntValBranch& selector) {
            return (selector.select() == IntValBranch::SEL_MIN) || (selector.select() == IntValBranch::SEL_MAX) ||
                   (selector.select() == IntValBranch::SEL_SPLIT_MIN) ||
                   (selector.select() == IntValBranch::SEL_SPLIT_MAX);
        }

        bool
        model_bool_value_selector(const BoolValBranch& selector) {
            return (selector.select() == BoolValBranch::SEL_MIN) || (selector.select() == BoolValBranch::SEL_MAX);
        }

        bool
        random_selector(const IntVarBranch& selector) {
            return selector.select() == IntVarBranch::SEL_RND;
        }
        bool
        random_selector(const BoolVarBranch& selector) {
            return selector.select() == BoolVarBranch::SEL_RND;
        }
        bool
        random_selector(const IntValBranch& selector) {
            return selector.select() == IntValBranch::SEL_RND;
        }
        bool
        random_selector(const BoolValBranch& selector) {
            return selector.select() == BoolValBranch::SEL_RND;
        }
        bool
        random_selector(const IntAssign& selector) {
            return selector.select() == IntAssign::SEL_RND;
        }
        bool
        random_selector(const TieBreak<IntVarBranch>& selector) {
            return random_selector(selector.a) || random_selector(selector.b);
        }

        IntVarBranch
        fresh_selector(const IntVarBranch& selector, Rnd random) {
            return selector.select() == IntVarBranch::SEL_RND ? INT_VAR_RND(random) : selector;
        }

        TieBreak<IntVarBranch>
        fresh_selector(TieBreak<IntVarBranch> selector, Rnd random) {
            selector.a = fresh_selector(selector.a, random);
            selector.b = fresh_selector(selector.b, random);
            return selector;
        }

        BoolVarBranch
        fresh_selector(const BoolVarBranch& selector, Rnd random) {
            return selector.select() == BoolVarBranch::SEL_RND ? BOOL_VAR_RND(random) : selector;
        }

        IntValBranch
        fresh_selector(const IntValBranch& selector, Rnd random) {
            return selector.select() == IntValBranch::SEL_RND ? INT_VAL_RND(random) : selector;
        }

        BoolValBranch
        fresh_selector(const BoolValBranch& selector, Rnd random) {
            return selector.select() == BoolValBranch::SEL_RND ? BOOL_VAL_RND(random) : selector;
        }

        IntAssign
        fresh_selector(const IntAssign& selector, Rnd random) {
            return selector.select() == IntAssign::SEL_RND ? INT_ASSIGN_RND(random) : selector;
        }

    } // namespace

    ModelRoute::PredicateRows
    ModelRoute::search_predicate_rows() {
        static const PredicateRow rows[] = {
            exact("gecode_on_restart_status", {1, 1}, &ModelRoute::post_restart_status),
            exact("gecode_on_restart_complete", {1, 1}, &ModelRoute::post_restart_complete),
            exact("gecode_on_restart_last_val_int", {2, 2},
                  &ModelRoute::post_restart_int<&ModelRouteRestart::last_int>),
            exact("gecode_on_restart_sol_int", {2, 2}, &ModelRoute::post_restart_int<&ModelRouteRestart::sol_int>),
            exact("gecode_on_restart_uniform_int", {3, 3}, &ModelRoute::post_restart_uniform_int),
            exact("gecode_on_restart_last_val_bool", {2, 2},
                  &ModelRoute::post_restart_bool<&ModelRouteRestart::last_bool>),
            exact("gecode_on_restart_sol_bool", {2, 2}, &ModelRoute::post_restart_bool<&ModelRouteRestart::sol_bool>),
#ifdef GECODE_HAS_SET_VARS
            exact("gecode_on_restart_last_val_set", {2, 2},
                  &ModelRoute::post_restart_set<&ModelRouteRestart::last_set>),
            exact("gecode_on_restart_sol_set", {2, 2}, &ModelRoute::post_restart_set<&ModelRouteRestart::sol_set>),
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            exact("gecode_on_restart_last_val_float", {2, 2},
                  &ModelRoute::post_restart_float<&ModelRouteRestart::last_float>),
            exact("gecode_on_restart_sol_float", {2, 2},
                  &ModelRoute::post_restart_float<&ModelRouteRestart::sol_float>),
            exact("gecode_on_restart_uniform_float", {3, 3}, &ModelRoute::post_restart_uniform_float),
#endif
        };
        return {rows, sizeof(rows) / sizeof(rows[0])};
    }

    void
    ModelRoute::post_restart_status(const ConExpr& c, IntPropLevel) {
        restart.status = int_variable(model, ints, c[0], c.id);
        restart.has_status = true;
    }

    void
    ModelRoute::post_restart_complete(const ConExpr& c, IntPropLevel) {
        restart.complete = bool_variable(model, bools, c[0], c.id);
        restart.has_complete = true;
    }

    template <std::vector<std::pair<IntRef, IntRef>> ModelRouteRestart::* list>
    void
    ModelRoute::post_restart_int(const ConExpr& c, IntPropLevel) {
        const IntRef first = int_variable(model, ints, c[0], c.id);
        (restart.*list).emplace_back(first, int_variable(model, ints, c[1], c.id));
    }

    template <std::vector<std::pair<BoolRef, BoolRef>> ModelRouteRestart::* list>
    void
    ModelRoute::post_restart_bool(const ConExpr& c, IntPropLevel) {
        const BoolRef first = bool_variable(model, bools, c[0], c.id);
        (restart.*list).emplace_back(first, bool_variable(model, bools, c[1], c.id));
    }

    void
    ModelRoute::post_restart_uniform_int(const ConExpr& c, IntPropLevel) {
        if (!c[0]->is_int() || !c[1]->is_int())
            throw AST::TypeError("integer bounds expected in " + c.id);
        const int low = c[0]->get_int(), high = c[1]->get_int();
        if (low > high)
            throw FlatZinc::Error("Model FlatZinc constraint", "gecode_on_restart_uniform_int requires low <= high");
        restart.uniform_int.push_back({{low, high}, int_variable(model, ints, c[2], c.id)});
    }

#ifdef GECODE_HAS_SET_VARS
    template <std::vector<std::pair<SetRef, SetRef>> ModelRouteRestart::* list>
    void
    ModelRoute::post_restart_set(const ConExpr& c, IntPropLevel) {
        const std::string message = "set variable expected in " + c.id;
        const SetRef first = set_variable(sets, c[0], message, c.id);
        (restart.*list).emplace_back(first, set_variable(sets, c[1], message, c.id));
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    template <std::vector<std::pair<FloatRef, FloatRef>> ModelRouteRestart::* list>
    void
    ModelRoute::post_restart_float(const ConExpr& c, IntPropLevel) {
        const FloatRef first = float_variable(model, floats, c[0], c.id);
        (restart.*list).emplace_back(first, float_variable(model, floats, c[1], c.id));
    }

    void
    ModelRoute::post_restart_uniform_float(const ConExpr& c, IntPropLevel) {
        double low, high;
        if (!c[0]->is_float(low) || !c[1]->is_float(high))
            throw AST::TypeError("float bounds expected in " + c.id);
        if (low > high)
            throw FlatZinc::Error("Model FlatZinc constraint", "gecode_on_restart_uniform_float requires low <= high");
        restart.uniform_float.push_back({{low, high}, float_variable(model, floats, c[2], c.id)});
    }
#endif

    /// The search state that the steps of create_branchers share
    struct ModelRoute::SearchPlan {
        /// The decay of the AFC and action selectors
        double decay;
        /// The generator that annotation selectors draw from
        Rnd random;
        /// The integer default search
        TieBreak<IntVarBranch> int_vars = INT_VAR_AFC_SIZE_MAX(decay);
        IntValBranch int_values = INT_VAL_MIN();
        bool int_supported = true;
        /// The relations that the two alternatives of integer choices print
        std::string int_left = "=", int_right = "!=";
        /// The Boolean default search
        BoolVarBranch bool_vars = BOOL_VAR_AFC_MAX(decay);
        BoolValBranch bool_values = BOOL_VAL_MIN();
        bool bool_supported = true;
        /// The relations that the two alternatives of Boolean choices print
        std::string bool_left = "=", bool_right = "!=";
#ifdef GECODE_HAS_SET_VARS
        /// The set default search
        SetVarBranch set_vars = SET_VAR_AFC_SIZE_MAX(decay);
        SetValBranch set_values = SET_VAL_MIN_INC();
        /// The relations that the two alternatives of set choices print
        std::string set_left = "in", set_right = "not in";
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        /// The float default search
        TieBreak<FloatVarBranch> float_vars = FLOAT_VAR_SIZE_MIN();
        FloatValBranch float_values = FLOAT_VAL_SPLIT_MIN();
#endif
        /// The number of posted branchings that draw random numbers
        unsigned int random_actions = 0;
        /// Where ignored and replaced annotations are reported
        AnnotationWarnings warnings;

        SearchPlan(double decay0, const Rnd& random0, const AnnotationWarnings& warnings0)
            : decay(decay0), random(random0), warnings(warnings0) {}
    };

    /// The variables that no search annotation covers
    struct ModelRoute::DefaultSearch {
        /// The unsearched variables of one family and their FlatZinc names
        template <class Ref>
        struct Family {
            std::vector<Ref> solution, auxiliary;
            std::vector<std::string> solution_names, auxiliary_names;

            /// Add the unsearched variables of \a refs except \a skipped, in
            /// reverse order and named by \a name. Introduced variables with
            /// a flag in \a excluded are left out.
            void
            partition(const std::vector<Declaration>& declarations, const std::vector<Ref>& refs, int skipped,
                      const Printer& printer, const std::string& (Printer::*name)(int) const,
                      unsigned char excluded = FunctionallyDependent) {
                for (std::size_t i = declarations.size(); i--;) {
                    const unsigned char flags = declarations[i].flags;
                    if ((flags & Searched) || std::cmp_equal(i, skipped))
                        continue;
                    if (!(flags & Introduced)) {
                        solution.push_back(refs[i]);
                        solution_names.push_back((printer.*name)(static_cast<int>(i)));
                    } else if (!(flags & excluded)) {
                        auxiliary.push_back(refs[i]);
                        auxiliary_names.push_back((printer.*name)(static_cast<int>(i)));
                    }
                }
            }
        };
        Family<IntRef> ints;
        Family<BoolRef> bools;
#ifdef GECODE_HAS_SET_VARS
        Family<SetRef> sets;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        Family<FloatRef> floats;
#endif
    };

    namespace {

        /// Whether \a node is the restart_none annotation
        bool
        is_restart_none(AST::Node* node) {
            if (node == nullptr)
                return false;
            AST::Atom* atom = dynamic_cast<AST::Atom*>(node);
            return (atom != nullptr && atom->id == "restart_none") || node->is_call("restart_none");
        }

        /// The search annotations of \a annotation, with nested arrays flattened
        std::vector<AST::Node*>
        search_annotations(AST::Node* annotation) {
            std::vector<AST::Node*> annotations;
            if (annotation == nullptr) {
                // The default search completes an absent search.
            } else if (annotation->is_array()) {
                flatten_annotations(annotation->get_array(), annotations);
            } else {
                annotations.push_back(annotation);
            }
            return annotations;
        }

        /// The function that prints the choices of a native Var branching
        template <class Var>
        using ChoicePrint =
            std::function<void(const Space&, const Brancher&, unsigned int, Var, int, const int&, std::ostream&)>;

        /// Print choices on the variables \a names as `name relation value`,
        /// with relation \a left for the first alternative and \a right for the second
        template <class Var>
        ChoicePrint<Var>
        relation_choice_print(std::vector<std::string> names, std::string left, std::string right) {
            return [names = std::move(names), left = std::move(left),
                    right = std::move(right)](const Space&, const Brancher&, unsigned int alternative, Var, int i,
                                              const int& value, std::ostream& out) {
                out << names[i] << ' ' << (alternative == 0 ? left : right) << ' ' << value;
            };
        }

        /// Print choices on graph witnesses, which FlatZinc cannot name, as
        /// relation_choice_print does with the names `native_aux_<i>`
        template <class Var>
        ChoicePrint<Var>
        witness_choice_print(std::string left, std::string right) {
            return [left = std::move(left), right = std::move(right)](const Space&, const Brancher&,
                                                                      unsigned int alternative, Var, int i,
                                                                      const int& value, std::ostream& out) {
                out << "native_aux_" << i << ' ' << (alternative == 0 ? left : right) << ' ' << value;
            };
        }

#ifdef GECODE_HAS_FLOAT_VARS
        /// Print float choices on the variables \a names as `name <=value` or
        /// `name >=value`, whatever relations the value selection names
        FloatVarValPrint
        float_choice_print(std::vector<std::string> names) {
            return [names = std::move(names)](const Space&, const Brancher&, unsigned int alternative, FloatVar, int i,
                                              const FloatNumBranch& value, std::ostream& out) {
                out << names[i] << ' ' << (((alternative == 0) == value.l) ? "<=" : ">=") << value.n;
            };
        }
#endif

        /// Post an integer or Boolean branching on \a handles, counting random
        /// selectors
        template <class Ref, class VarBranch, class ValBranch, class Print>
        void
        post_branch(Model& model, unsigned int& random_actions, const std::vector<Ref>& handles,
                    const VarBranch& variable_selection, const ValBranch& value_selection, bool model_supported,
                    const char* name, const Print& print) {
            if (handles.empty())
                return;
            const bool random_variables = random_selector(variable_selection);
            const bool random_values = random_selector(value_selection);
            if (random_variables || random_values)
                random_actions++;
            if (model_supported && !(random_variables && random_values)) {
                if constexpr (std::is_same_v<VarBranch, TieBreak<IntVarBranch>>)
                    if (variable_selection.b.select() == IntVarBranch::SEL_NONE) {
                        branch(model, handles, variable_selection.a, value_selection, nullptr, print);
                        return;
                    }
                branch(model, handles, variable_selection, value_selection, nullptr, print);
                return;
            }
            ModelDependencies dependencies;
            if constexpr (std::is_same_v<Ref, IntRef>)
                dependencies.integers = Model::IntExprArgs(handles);
            else
                dependencies.booleans = Model::BoolExprArgs(handles);
            branch(model, name, dependencies,
                   [variable_selection, value_selection, print](ModelBrancherContext& context) {
                       Rnd random;
                       if (random_selector(variable_selection) || random_selector(value_selection))
                           random = flatzinc_random(context);
                       if constexpr (std::is_same_v<Ref, IntRef>)
                           branch(context.home(), context.int_vars(), fresh_selector(variable_selection, random),
                                  fresh_selector(value_selection, random), nullptr, print);
                       else
                           branch(context.home(), context.bool_vars(), fresh_selector(variable_selection, random),
                                  fresh_selector(value_selection, random), nullptr, print);
                   });
        }

#ifdef GECODE_HAS_FLOAT_VARS
        /// Whether the float variable selection \a selector draws random numbers
        bool
        random_float_selector(const TieBreak<FloatVarBranch>& selector) {
            return (selector.a.select() == FloatVarBranch::SEL_RND) || (selector.b.select() == FloatVarBranch::SEL_RND);
        }
#endif

    } // namespace

    void
    ModelRoute::create_branchers(Printer& printer, AST::Node* annotation, FlatZincOptions& driver_options,
                                 FlatZincSpace::Meth method, bool ignore_unknown, std::ostream& errors) {
        if ((method != FlatZincSpace::SAT) && (objective_index < 0) && !_literal_objective)
            throw FlatZinc::Error("Model FlatZinc solve", "integer objective was not recorded");
        restart_random = driver_options.rnd();
        SearchPlan plan(driver_options.decay(), restart_random, AnnotationWarnings(errors, ignore_unknown));
        post_search_annotations(plan, search_annotations(annotation), driver_options);
        const DefaultSearch defaults = partition_default_search(method, printer);
        post_default_search(plan, defaults);
        post_auxiliary_search(plan, defaults, method);
        if (plan.random_actions)
            seed_flatzinc_random(model, restart_random);
        post_objective_branch(method, printer);
        compile_with_output(printer);
    }

    void
    ModelRoute::post_search_annotations(SearchPlan& plan, const std::vector<AST::Node*>& annotations,
                                        FlatZincOptions& driver_options) {
        const bool restart_none = std::ranges::any_of(annotations, is_restart_none);
        for (AST::Node* current : annotations) {
            AST::Call* call = dynamic_cast<AST::Call*>(current);
            if (call && (call->id == "int_search")) {
                post_int_search(plan, call);
            } else if (call && (call->id == "bool_search")) {
                post_bool_search(plan, call);
            } else if (call && (call->id == "float_search")) {
#ifdef GECODE_HAS_FLOAT_VARS
                post_float_search(plan, call);
#else
                (void)call->get_args(5)->a[0]->get_array();
                throw FlatZinc::Error("Model FlatZinc solve annotation", "float_search is not supported by this build");
#endif
            } else if (call && (call->id == "int_assign")) {
                post_int_assign(plan, call);
#ifdef GECODE_HAS_SET_VARS
            } else if (call && (call->id == "set_search")) {
                post_set_search(plan, call);
#endif
            } else if (call && select_default_search(plan, call)) {
                // The default search of a variable family changed.
            } else if (call && change_restart(driver_options, call)) {
                // The driver restart options changed.
            } else if (is_restart_none(current)) {
                driver_options.restart(RESTART_NONE);
            } else if (call && (call->id == "relax_and_reconstruct")) {
                record_lns(call);
            } else if (call && (call->id == "gecode_search")) {
                post_plugin_search(call);
            } else {
                plan.warnings.report_ignored(current);
            }
        }
        if (restart_none)
            driver_options.restart(RESTART_NONE);
    }

    template <class Literal, class Variable, class Ref>
    std::vector<Ref>
    ModelRoute::search_variables(AST::Call* call, AST::Node* variables, const std::vector<Ref>& refs,
                                 std::vector<Declaration>* declarations, const char* family,
                                 std::vector<std::string>* names) {
        std::vector<Ref> handles;
        for (AST::Node* node : variables->get_array()->a) {
            if (dynamic_cast<Literal*>(node) != nullptr)
                continue;
            auto* variable = dynamic_cast<Variable*>(node);
            if (variable == nullptr)
                throw AST::TypeError(std::string(family) + " variable expected in " + call->id);
            if ((variable->i < 0) || std::cmp_greater_equal(variable->i, refs.size()))
                throw AST::TypeError(std::string("invalid ") + family + " variable in " + call->id);
            handles.push_back(refs[variable->i]);
            if (names != nullptr)
                names->push_back(variable->n);
            if (declarations != nullptr)
                (*declarations)[variable->i].flags |= Searched;
        }
        return handles;
    }

    void
    ModelRoute::post_int_search(SearchPlan& plan, AST::Call* call) {
        AST::Array* arguments = call->get_args(4);
        std::string left, right;
        const TieBreak<IntVarBranch> vars =
            annotation_to_int_var_branch(arguments->a[1], plan.random, plan.decay, plan.warnings);
        const IntValBranch values =
            annotation_to_int_val_branch(arguments->a[2], left, right, plan.random, plan.warnings);
        std::vector<std::string> names;
        const std::vector<IntRef> handles = search_variables<AST::IntLit, AST::IntVar>(
            call, arguments->a[0], ints, &int_declarations, "integer", &names);
        post_branch(model, plan.random_actions, handles, vars, values,
                    model_int_var_selector(vars) && model_int_value_selector(values), "FlatZinc int_search",
                    relation_choice_print<IntVar>(std::move(names), left, right));
    }

    void
    ModelRoute::post_bool_search(SearchPlan& plan, AST::Call* call) {
        AST::Array* arguments = call->get_args(4);
        std::string left, right;
        const BoolVarBranch vars =
            annotation_to_bool_var_branch(arguments->a[1], plan.random, plan.decay, plan.warnings).a;
        const BoolValBranch values =
            annotation_to_bool_val_branch(arguments->a[2], left, right, plan.random, plan.warnings);
        std::vector<std::string> names;
        const std::vector<BoolRef> handles = search_variables<AST::BoolLit, AST::BoolVar>(
            call, arguments->a[0], bools, &bool_declarations, "Boolean", &names);
        post_branch(model, plan.random_actions, handles, vars, values, model_bool_value_selector(values),
                    "FlatZinc bool_search", relation_choice_print<BoolVar>(std::move(names), left, right));
    }

#ifdef GECODE_HAS_FLOAT_VARS
    void
    ModelRoute::post_float_search(SearchPlan& plan, AST::Call* call) {
        AST::Array* arguments = call->get_args(5);
        double precision;
        if (!arguments->a[1]->is_float(precision) && !arguments->a[1]->is_int())
            throw AST::TypeError("numeric precision expected in float_search");
        std::string left, right;
        const TieBreak<FloatVarBranch> vars =
            annotation_to_float_var_branch(arguments->a[2], plan.random, plan.decay, plan.warnings);
        const FloatValBranch values = annotation_to_float_val_branch(arguments->a[3], left, right, plan.warnings);
        std::vector<std::string> names;
        const std::vector<FloatRef> handles = search_variables<AST::FloatLit, AST::FloatVar>(
            call, arguments->a[0], floats, &float_declarations, "float", &names);
        if (random_float_selector(vars))
            plan.random_actions++;
        branch(model, handles, vars, values, nullptr, float_choice_print(std::move(names)));
    }
#endif

    void
    ModelRoute::post_int_assign(SearchPlan& plan, AST::Call* call) {
        AST::Array* arguments = call->get_args(2);
        const std::vector<IntRef> handles =
            search_variables<AST::IntLit, AST::IntVar>(call, arguments->a[0], ints, &int_declarations, "integer");
        const IntAssign selection = annotation_to_int_assign(arguments->a[1], plan.random, plan.warnings);
        if (handles.empty())
            return;
        if (random_selector(selection))
            plan.random_actions++;
        branch(model, "FlatZinc int_assign", {handles}, [selection](ModelBrancherContext& context) {
            Rnd random;
            if (random_selector(selection))
                random = flatzinc_random(context);
            assign(context.home(), context.int_vars(), fresh_selector(selection, random));
        });
    }

#ifdef GECODE_HAS_SET_VARS
    void
    ModelRoute::post_set_search(SearchPlan& plan, AST::Call* call) {
        AST::Array* arguments = call->get_args(4);
        std::vector<std::string> names;
        const std::vector<SetRef> handles =
            search_variables<AST::SetLit, AST::SetVar>(call, arguments->a[0], sets, &set_declarations, "set", &names);
        std::string left, right;
        SetVarBranch vars = annotation_to_set_var_branch(arguments->a[1], plan.random, plan.decay, plan.warnings);
        SetValBranch values = annotation_to_set_val_branch(arguments->a[2], left, right, plan.random, plan.warnings);
        if (vars.select() == SetVarBranch::SEL_RND)
            plan.random_actions++;
        branch(model, handles, vars, values, nullptr, relation_choice_print<SetVar>(std::move(names), left, right));
    }
#endif

    bool
    ModelRoute::select_default_search(SearchPlan& plan, AST::Call* call) {
        std::string left, right;
        if (call->id == "int_default_search") {
            AST::Array* arguments = call->get_args(2);
            plan.int_vars = annotation_to_int_var_branch(arguments->a[0], plan.random, plan.decay, plan.warnings);
            plan.int_values = annotation_to_int_val_branch(arguments->a[1], plan.int_left, plan.int_right, plan.random,
                                                           plan.warnings);
            plan.int_supported = model_int_var_selector(plan.int_vars) && model_int_value_selector(plan.int_values);
            return true;
        }
        if (call->id == "bool_default_search") {
            AST::Array* arguments = call->get_args(2);
            plan.bool_vars = annotation_to_bool_var_branch(arguments->a[0], plan.random, plan.decay, plan.warnings).a;
            plan.bool_values = annotation_to_bool_val_branch(arguments->a[1], plan.bool_left, plan.bool_right,
                                                             plan.random, plan.warnings);
            plan.bool_supported = model_bool_value_selector(plan.bool_values);
            return true;
        }
#ifdef GECODE_HAS_SET_VARS
        if (call->id == "set_default_search") {
            AST::Array* arguments = call->get_args(2);
            plan.set_vars = annotation_to_set_var_branch(arguments->a[0], plan.random, plan.decay, plan.warnings);
            plan.set_values = annotation_to_set_val_branch(arguments->a[1], plan.set_left, plan.set_right, plan.random,
                                                           plan.warnings);
            return true;
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        if (call->id == "float_default_search") {
            AST::Array* arguments = call->get_args(2);
            plan.float_vars = annotation_to_float_var_branch(arguments->a[0], plan.random, plan.decay, plan.warnings);
            plan.float_values = annotation_to_float_val_branch(arguments->a[1], left, right, plan.warnings);
            return true;
        }
#endif
        return false;
    }

    bool
    ModelRoute::change_restart(FlatZincOptions& driver_options, AST::Call* call) {
        if (call->id == "restart_geometric") {
            AST::Array* arguments = call->get_args(2);
            driver_options.restart(RESTART_GEOMETRIC);
            driver_options.restart_base(arguments->a[0]->get_float());
            driver_options.restart_scale(arguments->a[1]->get_int());
        } else if (call->id == "restart_luby") {
            driver_options.restart(RESTART_LUBY);
            driver_options.restart_scale(call->args->get_int());
        } else if (call->id == "restart_linear") {
            driver_options.restart(RESTART_LINEAR);
            driver_options.restart_scale(call->args->get_int());
        } else if (call->id == "restart_constant") {
            driver_options.restart(RESTART_CONSTANT);
            driver_options.restart_scale(call->args->get_int());
        } else {
            return false;
        }
        return true;
    }

    void
    ModelRoute::record_lns(AST::Call* call) {
        if (has_lns)
            throw FlatZinc::Error("FlatZinc", "Only one relax_and_reconstruct annotation allowed");
        has_lns = true;
        AST::Array* arguments = call->args->get_array()->a.size() == 2 ? call->get_args(2) : call->get_args(3);
        lns_percent = arguments->a[1]->get_int();
        lns_variables = search_variables<AST::IntLit, AST::IntVar>(call, arguments->a[0], ints, nullptr, "integer");
        lns_initial.clear();
        if (arguments->a.size() == 3) {
            const std::vector<AST::Node*>& variables = arguments->a[0]->get_array()->a;
            AST::Array* initial = arguments->a[2]->get_array();
            if (initial->a.size() != variables.size())
                throw FlatZinc::Error("Model FlatZinc solve annotation",
                                      "relax_and_reconstruct initial solution size does not match "
                                      "its variable array");
            // Literal entries have no variable, so their values are dropped
            lns_initial.reserve(lns_variables.size());
            for (std::size_t i = 0; i < variables.size(); i++)
                if (dynamic_cast<AST::IntLit*>(variables[i]) == nullptr)
                    lns_initial.push_back(initial->a[i]->get_int());
        }
    }

    void
    ModelRoute::post_plugin_search(AST::Call* call) {
#ifdef GECODE_HAS_QT
        auto prepared = prepare_branch_plugin(call->args, ints.size(), bools.size(),
#ifdef GECODE_HAS_SET_VARS
                                              sets.size(),
#else
                                              0,
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                                              floats.size());
#else
                                              0);
#endif
        std::vector<IntRef> int_dependencies;
        std::vector<BoolRef> bool_dependencies;
        for (int index : prepared->ints)
            int_dependencies.push_back(ints[index]);
        for (int index : prepared->bools)
            bool_dependencies.push_back(bools[index]);
#ifdef GECODE_HAS_SET_VARS
        std::vector<SetRef> set_dependencies;
        for (int index : prepared->sets)
            set_dependencies.push_back(sets[index]);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        std::vector<Model::FloatExpr> float_dependencies;
        for (int index : prepared->floats)
            float_dependencies.emplace_back(floats[index]);
#endif
        branch(model, "FlatZinc gecode_search",
               {int_dependencies, bool_dependencies
#ifdef GECODE_HAS_FLOAT_VARS
                ,
                float_dependencies
#endif
#ifdef GECODE_HAS_SET_VARS
                ,
                set_dependencies
#endif
               },
               [prepared](ModelBrancherContext& context) {
                   IntVarArgs plugin_ints(prepared->ints.size());
                   BoolVarArgs plugin_bools(prepared->bools.size());
                   for (int i = 0; i < plugin_ints.size(); i++)
                       plugin_ints[i] = context.int_var(i);
                   for (int i = 0; i < plugin_bools.size(); i++)
                       plugin_bools[i] = context.bool_var(i);
#ifdef GECODE_HAS_SET_VARS
                   SetVarArgs plugin_sets(prepared->sets.size());
                   for (int i = 0; i < plugin_sets.size(); i++)
                       plugin_sets[i] = context.set_var(i);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                   FloatVarArgs plugin_floats(prepared->floats.size());
                   for (int i = 0; i < plugin_floats.size(); i++)
                       plugin_floats[i] = context.float_var(i);
#endif
                   BranchContext native{context.home(), plugin_ints, plugin_bools
#ifdef GECODE_HAS_SET_VARS
                                        ,
                                        plugin_sets
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                                        ,
                                        plugin_floats
#endif
                   };
                   prepared->invoke(native);
               });
#else
        (void)call;
        throw FlatZinc::Error("FlatZinc", "Branching with plugins not supported (requires Qt support)");
#endif
    }

    ModelRoute::DefaultSearch
    ModelRoute::partition_default_search(FlatZincSpace::Meth method, const Printer& printer) const {
        DefaultSearch result;
        const bool optimizing = method != FlatZincSpace::SAT;
        result.ints.partition(int_declarations, ints, optimizing && !objective_is_float ? objective_index : -1, printer,
                              &Printer::int_var_name);
        result.bools.partition(bool_declarations, bools, -1, printer, &Printer::bool_var_name);
#ifdef GECODE_HAS_SET_VARS
        result.sets.partition(set_declarations, sets, -1, printer, &Printer::set_var_name);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        // Propagation need not assign a defined float, so search covers it.
        result.floats.partition(float_declarations, floats, optimizing && objective_is_float ? objective_index : -1,
                                printer, &Printer::float_var_name, 0);
#endif
        return result;
    }

    void
    ModelRoute::post_default_search(SearchPlan& plan, const DefaultSearch& defaults) {
        const std::vector<IntRef>& solution_ints = defaults.ints.solution;
        const std::vector<BoolRef>& solution_bools = defaults.bools.solution;
        if (!solution_ints.empty() && !solution_bools.empty()) {
            if (random_selector(plan.int_values))
                plan.random_actions++;
            branch(model, "FlatZinc mixed default search", {solution_ints, solution_bools},
                   [decay = plan.decay, values = plan.int_values](ModelBrancherContext& context) {
                       Rnd random;
                       if (random_selector(values))
                           random = flatzinc_random(context);
                       FlatZinc::branch(context.home(), context.int_vars(), context.bool_vars(),
                                        int_bool_var_afc_size_max(decay), fresh_selector(values, random));
                   });
        } else if (!solution_ints.empty()) {
            post_branch(model, plan.random_actions, solution_ints, plan.int_vars, plan.int_values, plan.int_supported,
                        "FlatZinc integer default search",
                        relation_choice_print<IntVar>(defaults.ints.solution_names, plan.int_left, plan.int_right));
        } else if (!solution_bools.empty()) {
            post_branch(model, plan.random_actions, solution_bools, plan.bool_vars, plan.bool_values,
                        plan.bool_supported, "FlatZinc Boolean default search",
                        relation_choice_print<BoolVar>(defaults.bools.solution_names, plan.bool_left, plan.bool_right));
        }
#ifdef GECODE_HAS_SET_VARS
        if (!defaults.sets.solution.empty()) {
            if (plan.set_vars.select() == SetVarBranch::SEL_RND)
                plan.random_actions++;
            branch(model, defaults.sets.solution, plan.set_vars, plan.set_values, nullptr,
                   relation_choice_print<SetVar>(defaults.sets.solution_names, plan.set_left, plan.set_right));
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        if (!defaults.floats.solution.empty()) {
            if (random_float_selector(plan.float_vars))
                plan.random_actions++;
            branch(model, defaults.floats.solution, plan.float_vars, plan.float_values, nullptr,
                   float_choice_print(defaults.floats.solution_names));
        }
#endif
    }

    void
    ModelRoute::post_auxiliary_search(SearchPlan& plan, const DefaultSearch& defaults, FlatZincSpace::Meth method) {
        const std::vector<IntRef>& auxiliary_ints = defaults.ints.auxiliary;
        const std::vector<BoolRef>& auxiliary_bools = defaults.bools.auxiliary;
        if (method != FlatZincSpace::SAT) {
            post_branch(model, plan.random_actions, auxiliary_ints, plan.int_vars, plan.int_values, plan.int_supported,
                        "FlatZinc integer auxiliary search",
                        relation_choice_print<IntVar>(defaults.ints.auxiliary_names, plan.int_left, plan.int_right));
            post_branch(
                model, plan.random_actions, auxiliary_bools, plan.bool_vars, plan.bool_values, plan.bool_supported,
                "FlatZinc Boolean auxiliary search",
                relation_choice_print<BoolVar>(defaults.bools.auxiliary_names, plan.bool_left, plan.bool_right));
        }
        const TieBreak<IntVarBranch> int_vars = plan.int_vars;
        const IntValBranch int_values = plan.int_values;
        const BoolVarBranch bool_vars = plan.bool_vars;
        const BoolValBranch bool_values = plan.bool_values;
        const bool random_defaults = random_selector(int_vars) || random_selector(int_values) ||
                                     random_selector(bool_vars) || random_selector(bool_values);
        const bool sat = (method == FlatZincSpace::SAT);
        // Without SAT, the callback below branches only on graph witnesses.
        const IntVarValPrint int_witness_print = witness_choice_print<IntVar>(plan.int_left, plan.int_right);
        const BoolVarValPrint bool_witness_print = witness_choice_print<BoolVar>(plan.bool_left, plan.bool_right);
        const bool has_auxiliary_brancher = flatzinc_auxiliary_completion(
            model, sat ? Model::IntExprArgs(auxiliary_ints) : Model::IntExprArgs(),
            sat ? Model::BoolExprArgs(auxiliary_bools) : Model::BoolExprArgs(),
            [int_vars, int_values, bool_vars, bool_values, sat, int_witness_print,
             bool_witness_print](ModelBrancherContext& context, std::size_t int_count, std::size_t bool_count) {
                IntVarArgs int_variables(static_cast<int>(int_count));
                BoolVarArgs bool_variables(static_cast<int>(bool_count));
                for (std::size_t i = 0; i < int_count; i++)
                    int_variables[static_cast<int>(i)] = context.int_var(i);
                for (std::size_t i = 0; i < bool_count; i++)
                    bool_variables[static_cast<int>(i)] = context.bool_var(i);
                Rnd random;
                if (random_selector(int_vars) || random_selector(int_values) || random_selector(bool_vars) ||
                    random_selector(bool_values))
                    random = flatzinc_random(context);
                if (sat) {
                    flatzinc_completion_branch(context, int_variables, bool_variables, fresh_selector(int_vars, random),
                                               fresh_selector(int_values, random), fresh_selector(bool_vars, random),
                                               fresh_selector(bool_values, random));
                } else {
                    branch(context.home(), int_variables, fresh_selector(int_vars, random),
                           fresh_selector(int_values, random), nullptr, int_witness_print);
                    branch(context.home(), bool_variables, fresh_selector(bool_vars, random),
                           fresh_selector(bool_values, random), nullptr, bool_witness_print);
                }
            });
        if (has_auxiliary_brancher && random_defaults)
            plan.random_actions++;
#ifdef GECODE_HAS_SET_VARS
        if (!defaults.sets.auxiliary.empty()) {
            if (plan.set_vars.select() == SetVarBranch::SEL_RND)
                plan.random_actions++;
            if (sat)
                flatzinc_completion_branch(model, Model::SetExprArgs(defaults.sets.auxiliary), plan.set_vars,
                                           plan.set_values);
            else
                branch(model, defaults.sets.auxiliary, plan.set_vars, plan.set_values, nullptr,
                       relation_choice_print<SetVar>(defaults.sets.auxiliary_names, plan.set_left, plan.set_right));
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        if (!defaults.floats.auxiliary.empty()) {
            if (random_float_selector(plan.float_vars))
                plan.random_actions++;
            if (sat)
                flatzinc_completion_branch(model, Model::FloatExprArgs(defaults.floats.auxiliary), plan.float_vars,
                                           plan.float_values);
            else
                branch(model, defaults.floats.auxiliary, plan.float_vars, plan.float_values, nullptr,
                       float_choice_print(defaults.floats.auxiliary_names));
        }
#endif
    }

    void
    ModelRoute::post_objective_branch(FlatZincSpace::Meth method, const Printer& printer) {
        if (objective_index < 0)
            return;
#ifdef GECODE_HAS_FLOAT_VARS
        if (objective_is_float) {
            branch(model, {floats[objective_index]}, TieBreak<FloatVarBranch>(FLOAT_VAR_NONE()),
                   method == FlatZincSpace::MIN ? FLOAT_VAL_SPLIT_MIN() : FLOAT_VAL_SPLIT_MAX(), nullptr,
                   float_choice_print({printer.float_var_name(objective_index)}));
            return;
        }
#endif
        branch(model, {ints[objective_index]}, INT_VAR_NONE(),
               method == FlatZincSpace::MIN ? INT_VAL_MIN() : INT_VAL_MAX(), nullptr,
               relation_choice_print<IntVar>({printer.int_var_name(objective_index)}, "=", "!="));
    }

    void
    ModelRoute::compile_with_output(const Printer& printer) {
        try {
            record_model_output(model, printer.output(), ints, bools
#ifdef GECODE_HAS_FLOAT_VARS
                                ,
                                floats
#endif
#ifdef GECODE_HAS_SET_VARS
                                ,
                                sets
#endif
            );
            compiled = std::move(model).compile(options);
            compiled_ready = true;
        } catch (std::exception& error) {
            throw FlatZinc::Error("Model FlatZinc compilation", model_message(error.what()));
        }
    }

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
