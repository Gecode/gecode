/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Contributing authors:
 *     Gabriel Hjort Blindell <gabriel.hjort.blindell@gmail.com>
 *     Nathan Tran <kieron.qtran@gmail.com>
 *
 *  Copyright:
 *     Guido Tack, 2007-2012
 *     Gabriel Hjort Blindell, 2012
 *     Nathan Tran, 2025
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
#include <gecode/flatzinc.hh>
#include <gecode/flatzinc/blackbox.hh>
#include <gecode/flatzinc/plugin.hh>
#include <gecode/flatzinc/plugin-internal.hh>
#ifdef GECODE_HAS_QT
#include <QPluginLoader>
#include <QLibrary>
#include <gecode/flatzinc/variable-slots.hh>
#endif
#include <gecode/flatzinc/model-route.hh>

#include <gecode/search.hh>

#include <cmath>
#include <cstdlib>
#include <memory>
#include <utility>
#include <vector>
#include <string>

namespace Gecode::FlatZinc {

    // Default random number generator
    Rnd defrnd(0);

    namespace {
        /// The comma-separated names in \a value, or none when it is nullptr
        std::vector<std::string>
        comma_separated_names(const char* value) {
            std::vector<std::string> result;
            if (value == nullptr)
                return result;
            const std::string input(value);
            std::string::size_type begin = 0;
            for (;;) {
                const std::string::size_type end = input.find(',', begin);
                result.push_back(input.substr(begin, end - begin));
                if (end == std::string::npos)
                    return result;
                begin = end + 1;
            }
        }
    } // namespace

    ModelCompileOptions
    FlatZincOptions::model_compile_options() const {
        ModelCompileOptions options;
        options.level = static_cast<ModelCompileLevel>(_model_optimization.value());
        options.enable_passes = comma_separated_names(_model_enable_passes.value());
        options.disable_passes = comma_separated_names(_model_disable_passes.value());
        if (_model_distinct_clique_min_size.value() < 2)
            throw FlatZinc::Error("Model FlatZinc options", "-model-distinct-clique-min-size must be at least 2");
        model_set_distinct_clique_min_size(options, static_cast<unsigned int>(_model_distinct_clique_min_size.value()));
        return options;
    }

    void
    AnnotationWarnings::report_ignored(AST::Node* ann) const {
        if (ignore_unknown)
            return;
        out << "Warning, ignored search annotation: ";
        ann->print(out);
        out << '\n' << std::flush;
    }

    void
    AnnotationWarnings::report_replaced(const char* unsupported, const char* replacement) const {
        out << "Warning, replacing unsupported annotation " << unsupported << " with " << replacement << '\n'
            << std::flush;
    }

    TieBreak<IntVarBranch>
    annotation_to_int_var_branch(AST::Node* ann, const Rnd& rnd, double decay, const AnnotationWarnings& warnings) {
        if (AST::Atom* s = dynamic_cast<AST::Atom*>(ann)) {
            if (s->id == "input_order")
                return TieBreak<IntVarBranch>(INT_VAR_NONE());
            if (s->id == "first_fail")
                return TieBreak<IntVarBranch>(INT_VAR_SIZE_MIN());
            if (s->id == "anti_first_fail")
                return TieBreak<IntVarBranch>(INT_VAR_SIZE_MAX());
            if (s->id == "smallest")
                return TieBreak<IntVarBranch>(INT_VAR_MIN_MIN());
            if (s->id == "largest")
                return TieBreak<IntVarBranch>(INT_VAR_MAX_MAX());
            if (s->id == "occurrence")
                return TieBreak<IntVarBranch>(INT_VAR_DEGREE_MAX());
            if (s->id == "max_regret")
                return TieBreak<IntVarBranch>(INT_VAR_REGRET_MIN_MAX());
            if (s->id == "most_constrained")
                return TieBreak<IntVarBranch>(INT_VAR_SIZE_MIN(), INT_VAR_DEGREE_MAX());
            if (s->id == "random") {
                return TieBreak<IntVarBranch>(INT_VAR_RND(rnd));
            }
            if (s->id == "dom_w_deg") {
                return TieBreak<IntVarBranch>(INT_VAR_AFC_SIZE_MAX(decay));
            }
            if (s->id == "afc_min")
                return TieBreak<IntVarBranch>(INT_VAR_AFC_MIN(decay));
            if (s->id == "afc_max")
                return TieBreak<IntVarBranch>(INT_VAR_AFC_MAX(decay));
            if (s->id == "afc_size_min")
                return TieBreak<IntVarBranch>(INT_VAR_AFC_SIZE_MIN(decay));
            if (s->id == "afc_size_max") {
                return TieBreak<IntVarBranch>(INT_VAR_AFC_SIZE_MAX(decay));
            }
            if (s->id == "action_min")
                return TieBreak<IntVarBranch>(INT_VAR_ACTION_MIN(decay));
            if (s->id == "action_max")
                return TieBreak<IntVarBranch>(INT_VAR_ACTION_MAX(decay));
            if (s->id == "action_size_min")
                return TieBreak<IntVarBranch>(INT_VAR_ACTION_SIZE_MIN(decay));
            if (s->id == "action_size_max")
                return TieBreak<IntVarBranch>(INT_VAR_ACTION_SIZE_MAX(decay));
        }
        warnings.report_ignored(ann);
        return TieBreak<IntVarBranch>(INT_VAR_NONE());
    }

    IntValBranch
    annotation_to_int_val_branch(AST::Node* ann, std::string& r0, std::string& r1, const Rnd& rnd,
                                 const AnnotationWarnings& warnings) {
        if (AST::Atom* s = dynamic_cast<AST::Atom*>(ann)) {
            if (s->id == "indomain_min") {
                r0 = "=";
                r1 = "!=";
                return INT_VAL_MIN();
            }
            if (s->id == "indomain_max") {
                r0 = "=";
                r1 = "!=";
                return INT_VAL_MAX();
            }
            if (s->id == "indomain_median") {
                r0 = "=";
                r1 = "!=";
                return INT_VAL_MED();
            }
            if (s->id == "indomain_split") {
                r0 = "<=";
                r1 = ">";
                return INT_VAL_SPLIT_MIN();
            }
            if (s->id == "indomain_reverse_split") {
                r0 = ">";
                r1 = "<=";
                return INT_VAL_SPLIT_MAX();
            }
            if (s->id == "indomain_random") {
                r0 = "=";
                r1 = "!=";
                return INT_VAL_RND(rnd);
            }
            if (s->id == "indomain") {
                r0 = "=";
                r1 = "=";
                return INT_VALUES_MIN();
            }
            if (s->id == "indomain_middle") {
                warnings.report_replaced("indomain_middle", "indomain_median");
                r0 = "=";
                r1 = "!=";
                return INT_VAL_MED();
            }
            if (s->id == "indomain_interval") {
                warnings.report_replaced("indomain_interval", "indomain_split");
                r0 = "<=";
                r1 = ">";
                return INT_VAL_SPLIT_MIN();
            }
        }
        warnings.report_ignored(ann);
        r0 = "=";
        r1 = "!=";
        return INT_VAL_MIN();
    }

    IntAssign
    annotation_to_int_assign(AST::Node* ann, const Rnd& rnd, const AnnotationWarnings& warnings) {
        if (AST::Atom* s = dynamic_cast<AST::Atom*>(ann)) {
            if (s->id == "indomain_min")
                return INT_ASSIGN_MIN();
            if (s->id == "indomain_max")
                return INT_ASSIGN_MAX();
            if (s->id == "indomain_median")
                return INT_ASSIGN_MED();
            if (s->id == "indomain_random") {
                return INT_ASSIGN_RND(rnd);
            }
        }
        warnings.report_ignored(ann);
        return INT_ASSIGN_MIN();
    }

    TieBreak<BoolVarBranch>
    annotation_to_bool_var_branch(AST::Node* ann, const Rnd& rnd, double decay, const AnnotationWarnings& warnings) {
        if (AST::Atom* s = dynamic_cast<AST::Atom*>(ann)) {
            if ((s->id == "input_order") || (s->id == "first_fail") || (s->id == "anti_first_fail") ||
                (s->id == "smallest") || (s->id == "largest") || (s->id == "max_regret"))
                return TieBreak<BoolVarBranch>(BOOL_VAR_NONE());
            if ((s->id == "occurrence") || (s->id == "most_constrained"))
                return TieBreak<BoolVarBranch>(BOOL_VAR_DEGREE_MAX());
            if (s->id == "random")
                return TieBreak<BoolVarBranch>(BOOL_VAR_RND(rnd));
            if ((s->id == "afc_min") || (s->id == "afc_size_min"))
                return TieBreak<BoolVarBranch>(BOOL_VAR_AFC_MIN(decay));
            if ((s->id == "afc_max") || (s->id == "afc_size_max") || (s->id == "dom_w_deg"))
                return TieBreak<BoolVarBranch>(BOOL_VAR_AFC_MAX(decay));
            if ((s->id == "action_min") && (s->id == "action_size_min"))
                return TieBreak<BoolVarBranch>(BOOL_VAR_ACTION_MIN(decay));
            if ((s->id == "action_max") || (s->id == "action_size_max"))
                return TieBreak<BoolVarBranch>(BOOL_VAR_ACTION_MAX(decay));
        }
        warnings.report_ignored(ann);
        return TieBreak<BoolVarBranch>(BOOL_VAR_NONE());
    }

    BoolValBranch
    annotation_to_bool_val_branch(AST::Node* ann, std::string& r0, std::string& r1, const Rnd& rnd,
                                  const AnnotationWarnings& warnings) {
        if (AST::Atom* s = dynamic_cast<AST::Atom*>(ann)) {
            if (s->id == "indomain_min") {
                r0 = "=";
                r1 = "!=";
                return BOOL_VAL_MIN();
            }
            if (s->id == "indomain_max") {
                r0 = "=";
                r1 = "!=";
                return BOOL_VAL_MAX();
            }
            if (s->id == "indomain_median") {
                r0 = "=";
                r1 = "!=";
                return BOOL_VAL_MIN();
            }
            if (s->id == "indomain_split") {
                r0 = "<=";
                r1 = ">";
                return BOOL_VAL_MIN();
            }
            if (s->id == "indomain_reverse_split") {
                r0 = ">";
                r1 = "<=";
                return BOOL_VAL_MAX();
            }
            if (s->id == "indomain_random") {
                r0 = "=";
                r1 = "!=";
                return BOOL_VAL_RND(rnd);
            }
            if (s->id == "indomain") {
                r0 = "=";
                r1 = "=";
                return BOOL_VAL_MIN();
            }
            if (s->id == "indomain_middle") {
                warnings.report_replaced("indomain_middle", "indomain_median");
                r0 = "=";
                r1 = "!=";
                return BOOL_VAL_MIN();
            }
            if (s->id == "indomain_interval") {
                warnings.report_replaced("indomain_interval", "indomain_split");
                r0 = "<=";
                r1 = ">";
                return BOOL_VAL_MIN();
            }
        }
        warnings.report_ignored(ann);
        r0 = "=";
        r1 = "!=";
        return BOOL_VAL_MIN();
    }

#ifdef GECODE_HAS_SET_VARS
    SetVarBranch
    annotation_to_set_var_branch(AST::Node* ann, const Rnd& rnd, double decay, const AnnotationWarnings& warnings) {
        if (AST::Atom* s = dynamic_cast<AST::Atom*>(ann)) {
            if (s->id == "input_order")
                return SET_VAR_NONE();
            if (s->id == "first_fail")
                return SET_VAR_SIZE_MIN();
            if (s->id == "anti_first_fail")
                return SET_VAR_SIZE_MAX();
            if (s->id == "smallest")
                return SET_VAR_MIN_MIN();
            if (s->id == "largest")
                return SET_VAR_MAX_MAX();
            if (s->id == "afc_min")
                return SET_VAR_AFC_MIN(decay);
            if (s->id == "afc_max")
                return SET_VAR_AFC_MAX(decay);
            if (s->id == "afc_size_min")
                return SET_VAR_AFC_SIZE_MIN(decay);
            if (s->id == "afc_size_max")
                return SET_VAR_AFC_SIZE_MAX(decay);
            if (s->id == "action_min")
                return SET_VAR_ACTION_MIN(decay);
            if (s->id == "action_max")
                return SET_VAR_ACTION_MAX(decay);
            if (s->id == "action_size_min")
                return SET_VAR_ACTION_SIZE_MIN(decay);
            if (s->id == "action_size_max")
                return SET_VAR_ACTION_SIZE_MAX(decay);
            if (s->id == "random") {
                return SET_VAR_RND(rnd);
            }
        }
        warnings.report_ignored(ann);
        return SET_VAR_NONE();
    }

    SetValBranch
    annotation_to_set_val_branch(AST::Node* ann, std::string& r0, std::string& r1, const Rnd& rnd,
                                 const AnnotationWarnings& warnings) {
        (void)rnd;
        if (AST::Atom* s = dynamic_cast<AST::Atom*>(ann)) {
            if (s->id == "indomain_min") {
                r0 = "in";
                r1 = "not in";
                return SET_VAL_MIN_INC();
            }
            if (s->id == "indomain_max") {
                r0 = "in";
                r1 = "not in";
                return SET_VAL_MAX_INC();
            }
            if (s->id == "outdomain_min") {
                r1 = "in";
                r0 = "not in";
                return SET_VAL_MIN_EXC();
            }
            if (s->id == "outdomain_max") {
                r1 = "in";
                r0 = "not in";
                return SET_VAL_MAX_EXC();
            }
        }
        warnings.report_ignored(ann);
        r0 = "in";
        r1 = "not in";
        return SET_VAL_MIN_INC();
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    TieBreak<FloatVarBranch>
    annotation_to_float_var_branch(AST::Node* ann, const Rnd& rnd, double decay, const AnnotationWarnings& warnings) {
        if (AST::Atom* s = dynamic_cast<AST::Atom*>(ann)) {
            if (s->id == "input_order")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_NONE());
            if (s->id == "first_fail")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_SIZE_MIN());
            if (s->id == "anti_first_fail")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_SIZE_MAX());
            if (s->id == "smallest")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_MIN_MIN());
            if (s->id == "largest")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_MAX_MAX());
            if (s->id == "occurrence")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_DEGREE_MAX());
            if (s->id == "most_constrained")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_SIZE_MIN(), FLOAT_VAR_DEGREE_MAX());
            if (s->id == "random") {
                return TieBreak<FloatVarBranch>(FLOAT_VAR_RND(rnd));
            }
            if (s->id == "afc_min")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_AFC_MIN(decay));
            if (s->id == "afc_max")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_AFC_MAX(decay));
            if (s->id == "afc_size_min")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_AFC_SIZE_MIN(decay));
            if (s->id == "afc_size_max")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_AFC_SIZE_MAX(decay));
            if (s->id == "action_min")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_ACTION_MIN(decay));
            if (s->id == "action_max")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_ACTION_MAX(decay));
            if (s->id == "action_size_min")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_ACTION_SIZE_MIN(decay));
            if (s->id == "action_size_max")
                return TieBreak<FloatVarBranch>(FLOAT_VAR_ACTION_SIZE_MAX(decay));
        }
        warnings.report_ignored(ann);
        return TieBreak<FloatVarBranch>(FLOAT_VAR_NONE());
    }

    FloatValBranch
    annotation_to_float_val_branch(AST::Node* ann, std::string& r0, std::string& r1,
                                   const AnnotationWarnings& warnings) {
        if (AST::Atom* s = dynamic_cast<AST::Atom*>(ann)) {
            if (s->id == "indomain_split") {
                r0 = "<=";
                r1 = ">";
                return FLOAT_VAL_SPLIT_MIN();
            }
            if (s->id == "indomain_reverse_split") {
                r1 = "<=";
                r0 = ">";
                return FLOAT_VAL_SPLIT_MAX();
            }
        }
        warnings.report_ignored(ann);
        r0 = "<=";
        r1 = ">";
        return FLOAT_VAL_SPLIT_MIN();
    }

#endif

    /// Parse-time state of a root FlatZincSpace; clones have none
    class FlatZincSpaceInitData {
    public:
        /// The Model route, created with default options on first use
        std::unique_ptr<ModelRoute> model;
    };

    namespace {
        /// The Model route in \a data, created with default compile options if none was selected
        ModelRoute&
        model_route(FlatZincSpaceInitData* data) {
            if (data == nullptr)
                throw FlatZinc::Error("Model FlatZinc", "only the parsed root has a route");
            if (!data->model)
                data->model = std::make_unique<ModelRoute>(ModelCompileOptions());
            return *data->model;
        }
    } // namespace

    FlatZincSpace::FlatZincSpace(FlatZincSpace& f)
        : Space(f), _init_data(nullptr), _opt_var(f._opt_var), _opt_var_is_int(f._opt_var_is_int), _method(f._method),
          _solve_annotations(nullptr) {}

    FlatZincSpace::FlatZincSpace(Rnd&)
        : _init_data(new FlatZincSpaceInitData), _opt_var(-1), _opt_var_is_int(true), _method(SAT),
          _solve_annotations(nullptr) {}

    void
    FlatZincSpace::select_model_route(ModelCompileOptions options) {
        if ((_init_data == nullptr) || _init_data->model)
            throw FlatZinc::Error("Model FlatZinc", "compile options must be selected once, before parsing");
        _init_data->model = std::make_unique<ModelRoute>(std::move(options));
    }

    std::vector<std::string>
    FlatZincSpace::model_pipeline() const {
        if (_init_data == nullptr)
            return {};
        return model_route(_init_data).pipeline();
    }

    const CompiledModel&
    FlatZincSpace::model_compiled() const {
        return model_route(_init_data).compiled_model();
    }

    void
    FlatZincSpace::init(int int_vars, int bool_vars, int set_vars, int float_vars) {
        model_route(_init_data).init(int_vars, bool_vars, set_vars, float_vars);
    }

    void
    FlatZincSpace::new_int_var(IntVarSpec* vs) {
        model_route(_init_data).new_int_var(vs);
    }

    void
    FlatZincSpace::new_bool_var(BoolVarSpec* vs) {
        model_route(_init_data).new_bool_var(vs);
    }

#ifdef GECODE_HAS_SET_VARS
    void
    FlatZincSpace::new_set_var(SetVarSpec* vs) {
        model_route(_init_data).new_set_var(vs);
    }
#else
    void
    FlatZincSpace::new_set_var(SetVarSpec*) {
        throw FlatZinc::Error("Gecode", "set variables not supported");
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    void
    FlatZincSpace::new_float_var(FloatVarSpec* vs) {
        model_route(_init_data).new_float_var(vs);
    }
#else
    void
    FlatZincSpace::new_float_var(FloatVarSpec*) {
        throw FlatZinc::Error("Gecode", "float variables not supported");
    }
#endif

    namespace {
        struct ConExprOrder {
            bool
            operator()(ConExpr* ce0, ConExpr* ce1) {
                return ce0->args->a.size() < ce1->args->a.size();
            }
        };

        /// The message of \a error, located at the FlatZinc \a predicate
        /// rather than at the Gecode function that threw it
        std::string
        predicate_message(const Gecode::Exception& error, const std::string& predicate) {
            const std::string message = error.what();
            const std::size_t separator = message.find(": ");
            return predicate + ": " + (separator == std::string::npos ? message : message.substr(separator + 2));
        }

    } // namespace

    void
    FlatZincSpace::post_constraints(std::vector<ConExpr*>& ces) {
        ConExprOrder ceo;
        // The order compares argument counts, not the pointers.
        // NOLINTNEXTLINE(bugprone-nondeterministic-pointer-iteration-order)
        std::ranges::sort(ces, ceo);

        ModelRoute& route = model_route(_init_data);
        for (auto& con : ces) {
            const ConExpr& ce = *con;
            try {
                route.post_constraint(ce, annotation_to_int_prop_level(ce.ann));
            } catch (const FlatZinc::Error&) {
                // Already a complete message
                throw;
            } catch (Gecode::Exception& e) {
                throw FlatZinc::Error("Gecode", predicate_message(e, ce.id), ce.ann);
            } catch (std::exception& e) {
                throw FlatZinc::Error("Model FlatZinc", e.what(), ce.ann);
            }
            delete con;
            con = nullptr;
        }
    }

    void
    FlatZincSpace::create_branchers(Printer& p, AST::Node* ann, FlatZincOptions& opt, bool ignore_unknown,
                                    std::ostream& err) {
        model_route(_init_data).create_branchers(p, ann, opt, _method, ignore_unknown, err);
    }

    AST::Array*
    FlatZincSpace::solve_annotations() const {
        return _solve_annotations;
    }

    void
    FlatZincSpace::solve(AST::Array* ann) {
        _method = SAT;
        _solve_annotations = ann;
    }

    void
    FlatZincSpace::minimize(int var, bool is_int, AST::Array* ann) {
        model_route(_init_data).objective(var, is_int, Sense::Minimize);
        _method = MIN;
        _opt_var = var;
        _opt_var_is_int = is_int;
        _solve_annotations = ann;
    }

    void
    FlatZincSpace::maximize(int var, bool is_int, AST::Array* ann) {
        model_route(_init_data).objective(var, is_int, Sense::Maximize);
        _method = MAX;
        _opt_var = var;
        _opt_var_is_int = is_int;
        _solve_annotations = ann;
    }

    void
    FlatZincSpace::objective_literal(bool minimize, AST::Array* ann) {
        model_route(_init_data).objective_literal();
        _method = minimize ? MIN : MAX;
        _opt_var = -1;
        _opt_var_is_int = true;
        _solve_annotations = ann;
    }

    FlatZincSpace::~FlatZincSpace() {
        delete _init_data;
        delete _solve_annotations;
    }

    class FlatZincStop : public Search::Stop {
    protected:
        std::unique_ptr<Search::Stop> stop_object;
        BlackBoxContextHandle black_box_context;

    public:
        FlatZincStop(Search::Stop* stop_object0, const BlackBoxContextHandle& black_box_context0)
            : stop_object(stop_object0), black_box_context(black_box_context0) {}
        bool
        stop(const Search::Statistics& s, const Search::Options& o) override {
            return black_box_context.failed() || ((stop_object != nullptr) && stop_object->stop(s, o));
        }
    };

    class InterruptHandlerGuard {
    protected:
        bool installed;

    public:
        explicit InterruptHandlerGuard(bool install) : installed(install) {
            if (installed)
                Driver::CombinedStop::install_ctrl_handler(true);
        }
        ~InterruptHandlerGuard() {
            if (installed)
                Driver::CombinedStop::install_ctrl_handler(false);
        }
    };

    /// Search \a root of \a route with \a Engine under \a Meta and print its solutions on \a out
    template <template <class> class Engine, template <class, template <class> class> class Meta>
    static void
    run_flat_zinc_search_impl(std::unique_ptr<ModelRouteSpace> root, const ModelRoute& route, std::ostream& out,
                              const FlatZincOptions& opt, Support::Timer& t_total, FlatZincSpace::Meth method,
                              SearchTracer* tracer, bool constant_objective) {
        BlackBoxContextHandle black_box_context = root->black_box_context();
        StatusStatistics sstat;
        unsigned int n_p = 0;
        Support::Timer t_solve;
        t_solve.start();
        if (root->status(sstat) != SS_FAILED)
            n_p = PropagatorGroup::all.size(*root);
        black_box_context.rethrow();

        Search::Options o;
        std::unique_ptr<Search::Stop> stop(
            Driver::CombinedStop::create(opt.node(), opt.fail(), opt.time(), opt.restart_limit(), true));
        if (black_box_context)
            stop = std::make_unique<FlatZincStop>(stop.release(), black_box_context);
        o.stop = stop.get();
        o.tracer = tracer;
        o.c_d = opt.c_d();
        o.a_d = opt.a_d();
        o.threads = opt.threads();
        o.nogoods_limit = opt.nogoods() ? opt.nogoods_limit() : 0;
        o.clone = false;
        if (opt.restart() != RESTART_NONE)
            o.cutoff = new Search::CutoffAppend(new Search::CutoffConstant(0), 1, Driver::create_cutoff(opt));

        int no_of_solutions = opt.solutions();
        if (no_of_solutions < 0)
            no_of_solutions = (method == FlatZincSpace::SAT) ? 1 : 0;
        const bool print_all = (method == FlatZincSpace::SAT) || opt.all_solutions() || (no_of_solutions != 0);
        int find_sol = no_of_solutions;
        bool solution_limit_reached = false;
        // An exhausted search, or a solution of a constant objective, is a proof
        bool proof = false;
        Search::Statistics stat;
        std::unique_ptr<ModelRouteSpace> sol;
        {
            InterruptHandlerGuard interrupt_handler(opt.interrupt());
            Meta<ModelRouteSpace, Engine> se(root.release(), o);
            while (ModelRouteSpace* next = se.next()) {
                std::unique_ptr<ModelRouteSpace> next_sol(next);
                if (black_box_context.failed())
                    break;
                sol = std::move(next_sol);
                if (print_all) {
                    sol->print(out);
                    out << "----------" << '\n' << std::flush;
                }
                if (--find_sol == 0) {
                    solution_limit_reached = true;
                    break;
                }
                // Any solution of a constant objective is optimal
                if (constant_objective) {
                    proof = true;
                    break;
                }
            }
            if (!proof)
                proof = se.end_reason() == Search::EndReason::Exhausted;
            if (opt.mode() == SM_STATISTICS)
                stat = se.statistics();
        }
        if (black_box_context.failed()) {
            sol.reset();
            black_box_context.rethrow();
        }
        if (sol && !print_all) {
            sol->print(out);
            out << "----------" << '\n' << std::flush;
        }
        if (!solution_limit_reached) {
            if (proof) {
                out << (sol ? "==========" : "=====UNSATISFIABLE=====") << '\n' << std::flush;
            } else if (!sol) {
                out << "=====UNKNOWN=====" << '\n' << std::flush;
            }
        }
        if (opt.mode() == SM_STATISTICS) {
            const double total_time = t_total.stop() / 1000.0;
            const double solve_time = t_solve.stop() / 1000.0;
            out << '\n'
                << "%%%mzn-stat: initTime=" << total_time - solve_time << '\n'
                << "%%%mzn-stat: solveTime=" << solve_time << '\n'
                << "%%%mzn-stat: solutions=" << std::abs(no_of_solutions - find_sol) << '\n'
                << "%%%mzn-stat: variables=" << route.variable_count() << '\n'
                << "%%%mzn-stat: propagators=" << n_p << '\n'
                << "%%%mzn-stat: propagations=" << sstat.propagate + stat.propagate << '\n'
                << "%%%mzn-stat: nodes=" << stat.node << '\n'
                << "%%%mzn-stat: failures=" << stat.fail << '\n'
                << "%%%mzn-stat: restarts=" << stat.restart << '\n'
                << "%%%mzn-stat: peakDepth=" << stat.depth << '\n'
                << "%%%mzn-stat-end" << '\n'
                << '\n'
                << std::flush;
        }
    }

#ifdef GECODE_HAS_QT
    namespace {
        /// Copy plugin arguments, mapping declarations to compact slots when given VariableSlots.
        class PluginCallCopy {
            VariableSlots* declaration_slots;

            int
            index(VariableFamily family, int source) {
                if (!declaration_slots)
                    return source;
#ifndef GECODE_HAS_SET_VARS
                if (family == VariableFamily::Set)
                    throw AST::TypeError("plugin set variables require set support");
#endif
#ifndef GECODE_HAS_FLOAT_VARS
                if (family == VariableFamily::Float)
                    throw AST::TypeError("plugin float variables require float support");
#endif
                const int slot = declaration_slots->slot(family, source);
                if (slot < 0) {
                    static const char* names[] = {"integer", "Boolean", "set", "float"};
                    throw AST::TypeError(std::string("invalid ") + names[static_cast<int>(family)] +
                                         " variable in gecode_search plugin call");
                }
                return slot;
            }

        public:
            explicit PluginCallCopy(VariableSlots* declaration_slots0 = nullptr)
                : declaration_slots(declaration_slots0) {}

            std::unique_ptr<AST::Node>
            copy(AST::Node* node) {
                if (!node)
                    throw AST::TypeError("missing argument in gecode_search plugin call");
                if (auto* v = dynamic_cast<AST::IntVar*>(node))
                    return std::make_unique<AST::IntVar>(index(VariableFamily::Int, v->i), v->n);
                if (auto* v = dynamic_cast<AST::BoolVar*>(node))
                    return std::make_unique<AST::BoolVar>(index(VariableFamily::Bool, v->i), v->n);
                if (auto* v = dynamic_cast<AST::SetVar*>(node))
                    return std::make_unique<AST::SetVar>(index(VariableFamily::Set, v->i), v->n);
                if (auto* v = dynamic_cast<AST::FloatVar*>(node))
                    return std::make_unique<AST::FloatVar>(index(VariableFamily::Float, v->i), v->n);
                if (auto* a = dynamic_cast<AST::Array*>(node)) {
                    auto result = std::make_unique<AST::Array>(a->a.size());
                    for (std::size_t i = 0; i < a->a.size(); i++)
                        result->a[i] = copy(a->a[i]).release();
                    return result;
                }
                if (auto* c = dynamic_cast<AST::Call*>(node)) {
                    auto arguments = copy(c->args);
                    auto result = std::make_unique<AST::Call>(c->id, arguments.get());
                    (void)arguments.release();
                    return result;
                }
                if (auto* a = dynamic_cast<AST::ArrayAccess*>(node)) {
                    auto array = copy(a->a);
                    auto subscript = copy(a->idx);
                    auto result = std::make_unique<AST::ArrayAccess>(array.get(), subscript.get());
                    (void)array.release();
                    (void)subscript.release();
                    return result;
                }
                if (auto* v = dynamic_cast<AST::IntLit*>(node))
                    return std::make_unique<AST::IntLit>(v->i);
                if (auto* v = dynamic_cast<AST::BoolLit*>(node))
                    return std::make_unique<AST::BoolLit>(v->b);
                if (auto* v = dynamic_cast<AST::FloatLit*>(node))
                    return std::make_unique<AST::FloatLit>(v->d);
                if (auto* v = dynamic_cast<AST::SetLit*>(node)) {
                    if (v->interval)
                        return std::make_unique<AST::SetLit>(v->min, v->max);
                    return std::make_unique<AST::SetLit>(v->s);
                }
                if (auto* v = dynamic_cast<AST::String*>(node))
                    return std::make_unique<AST::String>(v->s);
                if (auto* v = dynamic_cast<AST::Atom*>(node))
                    return std::make_unique<AST::Atom>(v->id);
                throw AST::TypeError("unsupported argument in gecode_search plugin call");
            }
        };
    } // namespace

    std::shared_ptr<const PreparedBranchPlugin>
    prepare_branch_plugin(AST::Node* annotation, std::size_t ints, std::size_t bools, std::size_t sets,
                          std::size_t floats) {
        auto* call = dynamic_cast<AST::Call*>(annotation);
        if (!call || call->id.empty())
            throw FlatZinc::Error("FlatZinc plugin", "plugin call expected in gecode_search");
        auto prepared = std::make_shared<PreparedBranchPlugin>();
        VariableSlots declaration_slots(ints, bools, sets, floats);
        PluginCallCopy copier(&declaration_slots);
        std::unique_ptr<AST::Node> owned;
        try {
            owned = copier.copy(call);
        } catch (const AST::TypeError& error) {
            throw FlatZinc::Error("FlatZinc plugin", error.what());
        }
        prepared->call.reset(static_cast<AST::Call*>(owned.release()));
        prepared->ints = declaration_slots.sources(VariableFamily::Int);
        prepared->bools = declaration_slots.sources(VariableFamily::Bool);
        prepared->sets = declaration_slots.sources(VariableFamily::Set);
        prepared->floats = declaration_slots.sources(VariableFamily::Float);
        QPluginLoader loader(QString::fromStdString(call->id));
        // Actors and native callbacks can outlive every parser and model owner.
        loader.setLoadHints(QLibrary::PreventUnloadHint);
        QObject* instance = loader.instance();
        if (!instance)
            throw FlatZinc::Error("FlatZinc",
                                  "Error loading plugin " + call->id + ": " + loader.errorString().toStdString());
        prepared->plugin = qobject_cast<BranchPlugin*>(instance);
        if (!prepared->plugin)
            throw FlatZinc::Error("FlatZinc",
                                  "Error loading plugin " + call->id + ": requires BranchPlugin interface 2.0");
        return prepared;
    }

    void
    PreparedBranchPlugin::invoke(BranchContext& context) const {
        PluginCallCopy copier;
        auto invocation = copier.copy(call.get());
        try {
            plugin->branch(context, static_cast<AST::Call*>(invocation.get()));
        } catch (const AST::TypeError& error) {
            throw FlatZinc::Error("FlatZinc plugin " + call->id, error.what());
        }
    }
#endif

    void
    FlatZincSpace::run(std::ostream& out, const Printer&, const FlatZincOptions& opt, Support::Timer& t_total) {
        ModelRoute& route = model_route(_init_data);
        route.validate_run(opt);
        if (opt.model_pipeline())
            route.print_pipeline(out);
        std::unique_ptr<ModelRouteSpace> root = route.root();
#ifdef GECODE_HAS_FLOAT_VARS
        // A negative step can admit solutions no better than the incumbent,
        // and a relative step of 1 or more can let a better incumbent loosen
        // the cut.
        if (!(std::isfinite(opt.step()) && (opt.step() >= 0.0)))
            throw FlatZinc::Error("FlatZinc", "step must be finite and nonnegative");
        if (!((opt.rel_step() >= 0.0) && (opt.rel_step() < 1.0)))
            throw FlatZinc::Error("FlatZinc", "rel-step must be at least 0 and below 1");
        root->float_step(opt.step());
        root->float_rel_step(opt.rel_step());
#endif
        const bool literal_objective = route.literal_objective();
#ifdef GECODE_HAS_GIST
        if (opt.mode() == SM_GIST) {
            Gist::Print<ModelRouteSpace> pi("Gecode/FlatZinc");
            Gist::VarComparator<ModelRouteSpace> pc("Gecode/FlatZinc");
            Gist::Options gist_options;
            gist_options.inspect.click(&pi);
            gist_options.inspect.compare(&pc);
            gist_options.c_d = opt.c_d();
            gist_options.a_d = opt.a_d();
            if ((_method == SAT) || literal_objective)
                Driver::GistEngine<DFS<ModelRouteSpace>>::explore(root.get(), gist_options);
            else
                Driver::GistEngine<BAB<ModelRouteSpace>>::explore(root.get(), gist_options);
            root->black_box_context().rethrow();
            return;
        }
#endif
        std::unique_ptr<SearchTracer> tracer;
#ifdef GECODE_HAS_CPPROFILER
        if (opt.profiler_port()) {
            CPProfilerSearchTracer::GetInfo* get_info = nullptr;
            if (opt.profiler_info())
                get_info = new Driver::SpaceGetInfo<ModelRouteSpace>;
            tracer =
                std::make_unique<CPProfilerSearchTracer>(opt.profiler_id(), opt.name(), opt.profiler_port(), get_info);
        }
#endif
        const bool restarts = opt.restart() != RESTART_NONE;
        if ((_method == SAT) || literal_objective) {
            if (restarts)
                run_flat_zinc_search_impl<DFS, RBS>(std::move(root), route, out, opt, t_total, _method, tracer.get(),
                                                    literal_objective);
            else
                run_flat_zinc_search_impl<DFS, Driver::EngineToMeta>(std::move(root), route, out, opt, t_total, _method,
                                                                     tracer.get(), literal_objective);
        } else {
            if (restarts)
                run_flat_zinc_search_impl<BAB, RBS>(std::move(root), route, out, opt, t_total, _method, tracer.get(),
                                                    false);
            else
                run_flat_zinc_search_impl<BAB, Driver::EngineToMeta>(std::move(root), route, out, opt, t_total, _method,
                                                                     tracer.get(), false);
        }
    }

    Space*
    FlatZincSpace::copy() {
        return new FlatZincSpace(*this);
    }

    FlatZincSpace::Meth
    FlatZincSpace::method() const {
        return _method;
    }

    int
    FlatZincSpace::opt_var() const {
        return _opt_var;
    }

    bool
    FlatZincSpace::opt_var_is_int() const {
        return _opt_var_is_int;
    }

    IntPropLevel
    FlatZincSpace::annotation_to_int_prop_level(AST::Node* ann) {
        IntPropLevel ipl = IPL_DEF;
        if (ann) {
            if (ann->has_atom("val") || ann->has_atom("value_propagation"))
                ipl = IPL_VAL;
            else if (ann->has_atom("domain") || ann->has_atom("domain_propagation"))
                ipl = IPL_DOM;
            else if (ann->has_atom("bounds") || ann->has_atom("bounds_propagation") || ann->has_atom("boundsR") ||
                     ann->has_atom("boundsD") || ann->has_atom("boundsZ"))
                ipl = IPL_BND;
            if (ann->has_atom("gecode_full_propagation")) {
                ipl |= IPL_FULL;
            } else {
                if (ann->has_atom("gecode_basic_propagation"))
                    ipl |= IPL_BASIC;
                if (ann->has_atom("gecode_advanced_propagation"))
                    ipl |= IPL_ADVANCED;
            }
        }
        return ipl;
    }

    void
    Printer::init(AST::Array* output) {
        _output = output;
    }

    void
    Printer::add_int_var_name(const std::string& n) {
        iv_names.push_back(n);
    }
    void
    Printer::add_bool_var_name(const std::string& n) {
        bv_names.push_back(n);
    }
#ifdef GECODE_HAS_FLOAT_VARS
    void
    Printer::add_float_var_name(const std::string& n) {
        fv_names.push_back(n);
    }
#endif
#ifdef GECODE_HAS_SET_VARS
    void
    Printer::add_set_var_name(const std::string& n) {
        sv_names.push_back(n);
    }
#endif

    Printer::~Printer() {
        delete _output;
    }

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
