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
#ifndef GECODE_FLATZINC_MODEL_ROUTE_HH
#define GECODE_FLATZINC_MODEL_ROUTE_HH

#include <gecode/flatzinc.hh>
#include <gecode/model/driver.hh>
#include <gecode/flatzinc/blackbox.hh>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/flatzinc.hh>

namespace Gecode::FlatZinc {

    struct PredicateRow;

    /// Which spellings name a FlatZinc predicate table row
    enum class PredicateSpelling {
        /// The name and its gecode_ and fzn_ aliases
        Prefixed,
        /// Only the name itself
        Exact
    };

    /// The inclusive range of argument counts a predicate table row accepts
    struct PredicateArity {
        int min;
        int max;
    };

    /// Whether a FlatZinc predicate posts directly, reified (_reif) or implied
    /// by its control (_imp)
    enum class BoolForm { Direct, Reif, Imp };

    /// The shape of a FlatZinc element predicate's arguments
    enum class ElementShape {
        /// array_*_element: a one-based index
        OneBased,
        /// gecode_*_element: an explicit index offset argument
        Offset,
        /// gecode_*_element2d: two indexes with index sets
        TwoDimensional
    };

    /// The FlatZinc array update predicates
    enum class ArrayUpdate { Write, Writes, WritesSequence };

    /// How a gecode_product_mod predicate gives its modulus: as an integer
    /// literal (_fixed_fzn) or as a variable or literal operand (_var_fzn)
    enum class ModulusForm { Literal, Variable };

#ifdef GECODE_HAS_FLOAT_VARS
    /// The binary float operations of the FlatZinc float predicates
    enum class FloatOperation { Plus, Times, Div, Min, Max };

    /// The MPFR float functions of the FlatZinc float predicates
    enum class FloatFunction { Exp, Ln, Log10, Log2, Asin, Sin, Acos, Cos, Atan, Tan };
#endif

    /// The predicate table row that \a spelling names, or nullptr; a row's
    /// exact name shadows another row's derived alias
    const PredicateRow* find_predicate(const std::string& spelling);

    /// Throw AST::TypeError unless \a c has an argument count that \a row accepts
    void check_arity(const ConExpr& c, const PredicateRow& row);

    /// The integer set that the FlatZinc set literal \a node denotes
    IntSet int_set(AST::Node* node);

    /**
     * \brief The integer literals of the array \a node after \a offset
     *   leading zeros
     *
     * A non-array or non-integer element throws AST::TypeError(\a message), or
     * the AST's own error when \a message is empty.
     */
    IntArgs int_literals(AST::Node* node, int offset = 0, const std::string& message = std::string());

#ifdef GECODE_HAS_FLOAT_VARS
    /**
     * \brief The float literals of the array \a node after \a offset leading
     *   zeros
     *
     * A non-array or non-float element throws AST::TypeError(\a message), or
     * the AST's own error when \a message is empty.
     */
    FloatValArgs float_literals(AST::Node* node, int offset = 0, const std::string& message = std::string());
#endif

    struct ModelRouteRestart {
        std::vector<std::pair<IntRef, IntRef>> sol_int, last_int;
        std::vector<std::pair<BoolRef, BoolRef>> sol_bool, last_bool;
        std::vector<std::pair<std::pair<int, int>, IntRef>> uniform_int;
#ifdef GECODE_HAS_SET_VARS
        std::vector<std::pair<SetRef, SetRef>> sol_set, last_set;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        std::vector<std::pair<FloatRef, FloatRef>> sol_float, last_float;
        std::vector<std::pair<std::pair<FloatVal, FloatVal>, FloatRef>> uniform_float;
#endif
        IntRef status;
        BoolRef complete;
        bool has_status = false;
        bool has_complete = false;
    };

    /**
     * \brief Record the FlatZinc output items \a output_items as an output
     *   callback of \a model
     *
     * The variables of the output items are the dependencies of the callback,
     * each recorded once in the order of its first occurrence. An output item
     * naming no declaration of \a ints, \a bools, \a floats or \a sets, or
     * holding an unsupported expression, throws FlatZinc::Error. A null
     * \a output_items records a callback that prints nothing.
     */
    GECODE_FLATZINC_EXPORT void record_model_output(Model& model, const AST::Array* output_items,
                                                    const std::vector<IntRef>& ints, const std::vector<BoolRef>& bools
#ifdef GECODE_HAS_FLOAT_VARS
                                                    ,
                                                    const std::vector<FloatRef>& floats = {}
#endif
#ifdef GECODE_HAS_SET_VARS
                                                    ,
                                                    const std::vector<SetRef>& sets = {}
#endif
    );

    /// Private Model space carrying FlatZinc search-policy state.
    class ModelRouteSpace : public ModelDriverDetail::Space {
        BlackBoxContextHandle _black_box_context;
        int lns_percent;
        Rnd random;
        IntVarArray lns_variables;
        IntSharedArray lns_initial;

    public:
        struct RestartState;

    private:
        std::shared_ptr<RestartState> restart_state;
        IntVarArray restart_ints;
        BoolVarArray restart_bools;
#ifdef GECODE_HAS_SET_VARS
        SetVarArray restart_sets;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        FloatVarArray restart_floats;
#endif
        /// Pack the solution pairs \a sol and the targets of \a last into
        /// \a packed and record the last values of \a last; returns the next
        /// position
        template <class View, class Array, class Ref>
        int pack_restart(Array& packed, const std::vector<std::pair<Ref, Ref>>& sol,
                         const std::vector<std::pair<Ref, Ref>>& last);

    public:
        ModelRouteSpace(const CompiledModel& model, int lns_percent, const Rnd& random,
                        const std::vector<IntRef>& variables, const std::vector<int>& initial,
                        const ModelRouteRestart& restart);
        ModelRouteSpace(ModelRouteSpace&);
        Gecode::Space* copy() override;
        void spoke(SpokeContext& sc) override;
#ifdef GECODE_HAS_FLOAT_VARS
        using ModelSpace::float_rel_step;
        using ModelSpace::float_step;
#endif
        BlackBoxContextHandle&
        black_box_context() noexcept {
            return _black_box_context;
        }
        void print(std::ostream& out) const;
        using ModelSpace::compare;
        /// Print this and then \a other, for the variable comparator of Gist
        void compare(const Gecode::Space& other, std::ostream& out) const;
    };

    /// Private implementation of the model-backed FlatZinc route.
    class ModelRoute {
    private:
        struct Declaration {
            unsigned char flags;
        };
        enum DeclarationFlag : unsigned char {
            Introduced = 1U << 0,
            FunctionallyDependent = 1U << 1,
            Searched = 1U << 2
        };
        Model model;
        std::vector<IntRef> ints;
        std::vector<BoolRef> bools;
#ifdef GECODE_HAS_FLOAT_VARS
        std::vector<FloatRef> floats;
#endif
#ifdef GECODE_HAS_SET_VARS
        std::vector<SetRef> sets;
#endif
        std::vector<Declaration> int_declarations;
        std::vector<Declaration> bool_declarations;
#ifdef GECODE_HAS_SET_VARS
        std::vector<Declaration> set_declarations;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        std::vector<Declaration> float_declarations;
#endif
        ModelCompileOptions options;
        CompiledModel compiled;
        int objective_index = -1;
        bool objective_is_float = false;
        bool _literal_objective = false;
        bool has_lns = false;
        int lns_percent = 0;
        /// Driver generator for restart randomness and LNS relaxation
        Rnd restart_random;
        std::vector<IntRef> lns_variables;
        std::vector<int> lns_initial;
        ModelRouteRestart restart;
        bool compiled_ready = false;

    public:
        /// The rows of the shared predicate table that one family source owns
        struct PredicateRows {
            /// The first row
            const PredicateRow* rows;
            /// The number of rows
            std::size_t size;
        };

    private:
        friend const PredicateRow* find_predicate(const std::string&);
        /// The family segments that together form the shared predicate table
        static std::vector<PredicateRows> predicate_segments();
        /// The predicate rows of model-route-int.cpp
        static PredicateRows int_predicate_rows();
        /// The predicate rows of model-route-bool.cpp
        static PredicateRows bool_predicate_rows();
        /// The predicate rows of model-route-graph.cpp
        static PredicateRows graph_predicate_rows();
#ifdef GECODE_HAS_SET_VARS
        /// The predicate rows of model-route-set.cpp
        static PredicateRows set_predicate_rows();
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        /// The predicate rows of model-route-float.cpp
        static PredicateRows float_predicate_rows();
#endif
        /// The predicate rows of model-route-search.cpp
        static PredicateRows search_predicate_rows();

        /// The Introduced and FunctionallyDependent flags of \a vs
        static unsigned char declaration_flags(const VarSpec& vs);
        /// The defines_var annotation of \a constraint, or nullptr; more than
        /// one throws FlatZinc::Error
        static AST::Call* defines_var_call(const ConExpr& constraint);
        /**
         * \brief The target of the defines_var annotation of \a constraint, or
         *   nullptr when it has none
         *
         * Throws FlatZinc::Error unless the target is one scalar variable equal
         * to \a expected, the result of \a constraint.
         */
        AST::Node* defined_variable(const ConExpr& constraint, AST::Node* expected) const;
        /// Check the defines_var annotation of \a constraint against its result
        /// \a expected without marking the target functionally dependent
        void check_defined_variable(const ConExpr& constraint, AST::Node* expected) const;
        /// Check the defines_var annotation of \a constraint against its result
        /// \a expected and mark the target functionally dependent
        void mark_defined_variable(const ConExpr& constraint, AST::Node* expected);
        /**
         * \brief The integer array target of the defines_var annotation of
         *   \a constraint, or nullptr when it has none
         *
         * Throws FlatZinc::Error unless the target equals one of the result
         * arrays \a first and \a second of \a constraint.
         */
        AST::Array* defined_integer_array(const ConExpr& constraint, AST::Node* first, AST::Node* second) const;
        /// Check the defines_var annotation of \a constraint against its result
        /// arrays without marking the targets functionally dependent
        void check_defined_integer_array(const ConExpr& constraint, AST::Node* first,
                                         AST::Node* second = nullptr) const;
        /// Check the defines_var annotation of \a constraint against its result
        /// arrays and mark the targets functionally dependent
        void mark_defined_integer_array(const ConExpr& constraint, AST::Node* first, AST::Node* second = nullptr);
        /// The defines_var target of \a constraint, which must be a variable of
        /// the array \a arguments, or nullptr when it has none
        AST::Node* defined_argument(const ConExpr& constraint, AST::Node* arguments) const;

        // Predicate handlers; post_constraint has checked the argument count.
        template <IntRelType irt, BoolForm form>
        void post_int_relation(const ConExpr& c, IntPropLevel ipl);
        template <IntRelType irt, BoolForm form>
        void post_int_linear(const ConExpr& c, IntPropLevel ipl);
        template <IntRelType irt, BoolForm form>
        void post_bool_linear(const ConExpr& c, IntPropLevel ipl);
        template <IntRelType irt, BoolForm form>
        void post_bool_relation(const ConExpr& c, IntPropLevel ipl);
        void post_bool_not(const ConExpr& c, IntPropLevel ipl);
        template <FlatZincBoolConnective connective>
        void post_bool_connective(const ConExpr& c, IntPropLevel ipl);
        template <BoolForm form>
        void post_bool_clause(const ConExpr& c, IntPropLevel ipl);
        template <BoolOpType operation, bool implied>
        void post_bool_aggregate(const ConExpr& c, IntPropLevel ipl);
        template <ModelIntArithmeticOpcode opcode>
        void post_int_arithmetic(const ConExpr& c, IntPropLevel ipl);
        template <BoolForm form>
        void post_gcd(const ConExpr& c, IntPropLevel ipl);
        template <BoolForm form>
        void post_divides(const ConExpr& c, IntPropLevel ipl);
        template <BoolForm form>
        void post_product(const ConExpr& c, IntPropLevel ipl);
        template <ModulusForm modulus_form, BoolForm form>
        void post_product_mod(const ConExpr& c, IntPropLevel ipl);
        void post_int_nroot(const ConExpr& c, IntPropLevel ipl);
        template <bool minimum>
        void post_int_extremum(const ConExpr& c, IntPropLevel ipl);
        template <bool minimum>
        void post_array_int_extremum(const ConExpr& c, IntPropLevel ipl);
        template <bool minimum, bool boolean>
        void post_arg_extremum(const ConExpr& c, IntPropLevel ipl);
        template <bool boolean, ElementShape shape>
        void post_element(const ConExpr& c, IntPropLevel ipl);
        template <bool boolean, BoolForm form>
        void post_table(const ConExpr& c, IntPropLevel ipl);
        template <bool boolean, BoolForm form>
        void post_member(const ConExpr& c, IntPropLevel ipl);
        template <bool boolean, IntRelType irt>
        void post_lex(const ConExpr& c, IntPropLevel ipl);
        template <bool boolean, IntRelType irt>
        void post_monotone(const ConExpr& c, IntPropLevel ipl);
        void post_sort(const ConExpr& c, IntPropLevel ipl);
        void post_sort_permutation(const ConExpr& c, IntPropLevel ipl);
        void post_arg_sort(const ConExpr& c, IntPropLevel ipl);
        void post_int_ite(const ConExpr& c, IntPropLevel ipl);
        void post_bool_ite(const ConExpr& c, IntPropLevel ipl);
        template <BoolForm form>
        void post_int_domain(const ConExpr& c, IntPropLevel ipl);
        template <BoolForm form>
        void post_count(const ConExpr& c, IntPropLevel ipl);
        void post_count_relation(const ConExpr& c, IntPropLevel ipl);
        void post_count_matches(const ConExpr& c, IntPropLevel ipl);
        void post_bool_int_channel(const ConExpr& c, IntPropLevel ipl);
        void post_bool2int(const ConExpr& c, IntPropLevel ipl);
        void post_among(const ConExpr& c, IntPropLevel ipl);
        void post_int_sequence(const ConExpr& c, IntPropLevel ipl);
        void post_bool_sequence(const ConExpr& c, IntPropLevel ipl);
        void post_precede(const ConExpr& c, IntPropLevel ipl);
        template <IntRelType irt>
        void post_count_bound(const ConExpr& c, IntPropLevel ipl);
        template <bool closed>
        void post_global_cardinality(const ConExpr& c, IntPropLevel ipl);
        template <bool closed>
        void post_global_cardinality_bounds(const ConExpr& c, IntPropLevel ipl);
        void post_all_different(const ConExpr& c, IntPropLevel ipl);
        void post_all_different_offset(const ConExpr& c, IntPropLevel ipl);
        void post_all_different_except(const ConExpr& c, IntPropLevel ipl);
        void post_all_different_except_value(const ConExpr& c, IntPropLevel ipl);
        void post_all_different_optional(const ConExpr& c, IntPropLevel ipl);
        void post_all_equal(const ConExpr& c, IntPropLevel ipl);
        void post_nvalue(const ConExpr& c, IntPropLevel ipl);
        void post_inter_distance(const ConExpr& c, IntPropLevel ipl);
        void post_minimum_distance(const ConExpr& c, IntPropLevel ipl);
        template <bool cost>
        void post_network_flow(const ConExpr& c, IntPropLevel ipl);
        void post_cost_regular(const ConExpr& c, IntPropLevel ipl);
        void post_regular(const ConExpr& c, IntPropLevel ipl);
        void post_regular_nfa(const ConExpr& c, IntPropLevel ipl);
        void post_regular_nfa_set(const ConExpr& c, IntPropLevel ipl);
        void post_regular_nfa_symbol_count(const ConExpr& c, IntPropLevel ipl);
        void post_regular_set(const ConExpr& c, IntPropLevel ipl);
        template <bool connected, bool directed>
        void post_graph_reachability(const ConExpr& c, IntPropLevel ipl);
        template <bool weighted, bool directed>
        void post_graph_tree(const ConExpr& c, IntPropLevel ipl);
        template <bool bounded, bool directed>
        void post_graph_path(const ConExpr& c, IntPropLevel ipl);
        template <bool directed>
        void post_graph_steiner(const ConExpr& c, IntPropLevel ipl);
        template <bool sub>
        void post_circuit(const ConExpr& c, IntPropLevel ipl);
        void post_circuit_cost(const ConExpr& c, IntPropLevel ipl);
        void post_circuit_cost_array(const ConExpr& c, IntPropLevel ipl);
        void post_inverse_offsets(const ConExpr& c, IntPropLevel ipl);
        template <ArrayUpdate update>
        void post_array_update(const ConExpr& c, IntPropLevel ipl);
        void post_knapsack(const ConExpr& c, IntPropLevel ipl);
        void post_bin_packing_load(const ConExpr& c, IntPropLevel ipl);
        void post_nooverlap(const ConExpr& c, IntPropLevel ipl);
        void post_nooverlap_optional(const ConExpr& c, IntPropLevel ipl);
        void post_nooverlap_flex(const ConExpr& c, IntPropLevel ipl);
        template <bool is_alternative>
        void post_optional_span(const ConExpr& c, IntPropLevel ipl);
        void post_optional_cumulative(const ConExpr& c, IntPropLevel ipl);
        void post_cumulatives(const ConExpr& c, IntPropLevel ipl);
        void post_cumulative_end(const ConExpr& c, IntPropLevel ipl);
        template <bool optional>
        void post_unary_schedule(const ConExpr& c, IntPropLevel ipl);
        template <bool optional>
        void post_unary_flex(const ConExpr& c, IntPropLevel ipl);
        template <bool optional>
        void post_cumulative_flex(const ConExpr& c, IntPropLevel ipl);
        void post_blackbox(const ConExpr& c, IntPropLevel ipl);
        void post_blackbox_bounds(const ConExpr& c, IntPropLevel ipl);
        void post_restart_status(const ConExpr& c, IntPropLevel ipl);
        void post_restart_complete(const ConExpr& c, IntPropLevel ipl);
        template <std::vector<std::pair<IntRef, IntRef>> ModelRouteRestart::* list>
        void post_restart_int(const ConExpr& c, IntPropLevel ipl);
        template <std::vector<std::pair<BoolRef, BoolRef>> ModelRouteRestart::* list>
        void post_restart_bool(const ConExpr& c, IntPropLevel ipl);
        void post_restart_uniform_int(const ConExpr& c, IntPropLevel ipl);
#ifdef GECODE_HAS_SET_VARS
        template <std::vector<std::pair<SetRef, SetRef>> ModelRouteRestart::* list>
        void post_restart_set(const ConExpr& c, IntPropLevel ipl);
        template <SetRelType srt>
        void post_set_relation(const ConExpr& c, IntPropLevel ipl);
        template <SetRelType srt>
        void post_set_relation_reified(const ConExpr& c, IntPropLevel ipl);
        template <BoolForm form>
        void post_set_member(const ConExpr& c, IntPropLevel ipl);
        void post_set_cardinality(const ConExpr& c, IntPropLevel ipl);
        template <SetOpType sot>
        void post_set_operation(const ConExpr& c, IntPropLevel ipl);
        void post_set_symmetric_difference(const ConExpr& c, IntPropLevel ipl);
        void post_set_element(const ConExpr& c, IntPropLevel ipl);
        template <SetOpType sot>
        void post_set_element_operation(const ConExpr& c, IntPropLevel ipl);
        void post_set_element_intersect_in(const ConExpr& c, IntPropLevel ipl);
        void post_set_union_array(const ConExpr& c, IntPropLevel ipl);
        void post_set_intersect_array(const ConExpr& c, IntPropLevel ipl);
        void post_set_partition(const ConExpr& c, IntPropLevel ipl);
        void post_set_sequence(const ConExpr& c, IntPropLevel ipl);
        void post_set_sequence_union(const ConExpr& c, IntPropLevel ipl);
        void post_set_convex(const ConExpr& c, IntPropLevel ipl);
        void post_set_convex_hull(const ConExpr& c, IntPropLevel ipl);
        void post_set_atmost_one(const ConExpr& c, IntPropLevel ipl);
        void post_set_channel_sorted(const ConExpr& c, IntPropLevel ipl);
        void post_set_element2d(const ConExpr& c, IntPropLevel ipl);
        template <bool minimum, BoolForm form>
        void post_set_extremum(const ConExpr& c, IntPropLevel ipl);
        void post_set_relation_implied(const ConExpr& c, IntPropLevel ipl);
        void post_set_ite(const ConExpr& c, IntPropLevel ipl);
        void post_set_range(const ConExpr& c, IntPropLevel ipl);
        void post_set_roots(const ConExpr& c, IntPropLevel ipl);
        void post_set_weights(const ConExpr& c, IntPropLevel ipl);
        void post_int_set_channel(const ConExpr& c, IntPropLevel ipl);
        void post_inverse_set(const ConExpr& c, IntPropLevel ipl);
        void post_link_set_to_booleans(const ConExpr& c, IntPropLevel ipl);
        void post_set_precede(const ConExpr& c, IntPropLevel ipl);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        template <std::vector<std::pair<FloatRef, FloatRef>> ModelRouteRestart::* list>
        void post_restart_float(const ConExpr& c, IntPropLevel ipl);
        void post_restart_uniform_float(const ConExpr& c, IntPropLevel ipl);
        template <FloatRelType frt>
        void post_float_relation(const ConExpr& c, IntPropLevel ipl);
        template <FloatRelType frt>
        void post_float_relation_reified(const ConExpr& c, IntPropLevel ipl);
        void post_float_relation_imp(const ConExpr& c, IntPropLevel ipl);
        void post_float_ite(const ConExpr& c, IntPropLevel ipl);
        template <FloatRelType frt>
        void post_float_linear(const ConExpr& c, IntPropLevel ipl);
        template <FloatRelType frt>
        void post_float_linear_reified(const ConExpr& c, IntPropLevel ipl);
        template <FloatOperation operation>
        void post_float_operation(const ConExpr& c, IntPropLevel ipl);
        void post_float_abs(const ConExpr& c, IntPropLevel ipl);
        void post_int2float(const ConExpr& c, IntPropLevel ipl);
        void post_float_sqrt(const ConExpr& c, IntPropLevel ipl);
        void post_float_pow(const ConExpr& c, IntPropLevel ipl);
        void post_gecode_float_pow(const ConExpr& c, IntPropLevel ipl);
        void post_neural_net(const ConExpr& c, IntPropLevel ipl);
        void post_piecewise_linear(const ConExpr& c, IntPropLevel ipl);
        void post_piecewise_linear_non_continuous(const ConExpr& c, IntPropLevel ipl);
        template <bool literal>
        void post_float_if_then_else(const ConExpr& c, IntPropLevel ipl);
#ifdef GECODE_HAS_MPFR
        template <FloatFunction function>
        void post_float_function(const ConExpr& c, IntPropLevel ipl);
        void post_float_pow_base(const ConExpr& c, IntPropLevel ipl);
#endif
        template <FloatRelType frt>
        void post_float_lex(const ConExpr& c, IntPropLevel ipl);
        template <FloatRelType frt>
        void post_float_monotone(const ConExpr& c, IntPropLevel ipl);
        template <bool minimum>
        void post_float_array_extremum(const ConExpr& c, IntPropLevel ipl);
        template <FloatOperation operation>
        void post_gecode_float_array_extremum(const ConExpr& c, IntPropLevel ipl);
        template <bool minimum>
        void post_float_arg_extremum(const ConExpr& c, IntPropLevel ipl);
        void post_float_arg_sort(const ConExpr& c, IntPropLevel ipl);
#endif
        /// \name Steps of create_branchers
        //@{
        struct SearchPlan;
        struct DefaultSearch;
        /// Post the search annotations \a annotations and apply their driver
        /// option changes to \a driver_options
        void post_search_annotations(SearchPlan& plan, const std::vector<AST::Node*>& annotations,
                                     FlatZincOptions& driver_options);
        /// The variables of the array \a variables of the search annotation
        /// \a call, skipping literals and marked searched in \a declarations
        template <class Literal, class Variable, class Ref>
        static std::vector<Ref> search_variables(AST::Call* call, AST::Node* variables, const std::vector<Ref>& refs,
                                                 std::vector<Declaration>* declarations, const char* family,
                                                 std::vector<std::string>* names = nullptr);
        void post_int_search(SearchPlan& plan, AST::Call* call);
        void post_bool_search(SearchPlan& plan, AST::Call* call);
#ifdef GECODE_HAS_FLOAT_VARS
        void post_float_search(SearchPlan& plan, AST::Call* call);
#endif
        void post_int_assign(SearchPlan& plan, AST::Call* call);
#ifdef GECODE_HAS_SET_VARS
        void post_set_search(SearchPlan& plan, AST::Call* call);
#endif
        /// Change the default search of \a plan if \a call is a
        /// *_default_search annotation, and return whether it was one
        static bool select_default_search(SearchPlan& plan, AST::Call* call);
        /// Change the restart options of \a driver_options if \a call is a
        /// restart annotation with arguments, and return whether it was one
        static bool change_restart(FlatZincOptions& driver_options, AST::Call* call);
        /// Record the relax_and_reconstruct annotation \a call
        void record_lns(AST::Call* call);
        /// Post the gecode_search plugin annotation \a call
        void post_plugin_search(AST::Call* call);
        /// Partition the variables that no annotation searches into solution
        /// and auxiliary variables, named as in \a printer
        DefaultSearch partition_default_search(FlatZincSpace::Meth method, const Printer& printer) const;
        /// Post the default search over the solution variables of \a defaults
        void post_default_search(SearchPlan& plan, const DefaultSearch& defaults);
        /// Post the completion search over the auxiliary variables of \a defaults
        void post_auxiliary_search(SearchPlan& plan, const DefaultSearch& defaults, FlatZincSpace::Meth method);
        /// Post the final branching on the objective variable, if any, named
        /// as in \a printer
        void post_objective_branch(FlatZincSpace::Meth method, const Printer& printer);
        /// Record the output items of \a printer and compile the model
        void compile_with_output(const Printer& printer);
        //@}
    public:
        explicit ModelRoute(ModelCompileOptions options);

        std::vector<std::string> pipeline() const;
        const CompiledModel& compiled_model() const;
        void init(int int_vars, int bool_vars, int set_vars, int float_vars);
        void new_int_var(IntVarSpec* vs);
        void new_bool_var(BoolVarSpec* vs);
#ifdef GECODE_HAS_SET_VARS
        void new_set_var(SetVarSpec* vs);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        void new_float_var(FloatVarSpec* vs);
#endif
        void post_constraint(const ConExpr& constraint, IntPropLevel ipl);
        void create_branchers(Printer& p, AST::Node* annotation, FlatZincOptions& options, FlatZincSpace::Meth method,
                              bool ignore_unknown, std::ostream& errors);
        void objective(int variable, bool is_int, Sense sense);
        void objective_literal();
        bool literal_objective() const;

        void validate_run(const FlatZincOptions& options) const;
        void print_pipeline(std::ostream& out) const;
        std::unique_ptr<ModelRouteSpace> root() const;
        /// The number of FlatZinc variable declarations of every type
        int variable_count() const;
    };

    /// One row of the FlatZinc predicate table
    struct PredicateRow {
        /// The base name
        const char* name;
        /// Which spellings of \a name the row accepts
        PredicateSpelling spelling;
        /// The argument counts the row accepts
        PredicateArity arity;
        /// The Model route handler
        void (ModelRoute::*model)(const ConExpr&, IntPropLevel);
    };

    /// Reports the search annotations that are ignored or replaced
    class AnnotationWarnings {
    public:
        /// Report to \a out, staying silent about unknown annotations if
        /// \a ignore_unknown
        AnnotationWarnings(std::ostream& out, bool ignore_unknown) : out(out), ignore_unknown(ignore_unknown) {}
        /// Report that the unknown annotation \a ann is ignored
        void report_ignored(AST::Node* ann) const;
        /// Report that the unsupported annotation \a unsupported is replaced
        /// by \a replacement
        void report_replaced(const char* unsupported, const char* replacement) const;

    private:
        std::ostream& out;
        bool ignore_unknown;
    };

    /*
     * The search annotation translations of flatzinc.cpp, shared with the
     * Model route. \a r0 and \a r1 receive the printed names of the
     * value selection's alternatives.
     */
    TieBreak<IntVarBranch> annotation_to_int_var_branch(AST::Node* ann, const Rnd& rnd, double decay,
                                                        const AnnotationWarnings& warnings);
    IntValBranch annotation_to_int_val_branch(AST::Node* ann, std::string& r0, std::string& r1, const Rnd& rnd,
                                              const AnnotationWarnings& warnings);
    IntAssign annotation_to_int_assign(AST::Node* ann, const Rnd& rnd, const AnnotationWarnings& warnings);
    TieBreak<BoolVarBranch> annotation_to_bool_var_branch(AST::Node* ann, const Rnd& rnd, double decay,
                                                          const AnnotationWarnings& warnings);
    BoolValBranch annotation_to_bool_val_branch(AST::Node* ann, std::string& r0, std::string& r1, const Rnd& rnd,
                                                const AnnotationWarnings& warnings);
#ifdef GECODE_HAS_SET_VARS
    SetVarBranch annotation_to_set_var_branch(AST::Node* ann, const Rnd& rnd, double decay,
                                              const AnnotationWarnings& warnings);
    SetValBranch annotation_to_set_val_branch(AST::Node* ann, std::string& r0, std::string& r1, const Rnd& rnd,
                                              const AnnotationWarnings& warnings);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    TieBreak<FloatVarBranch> annotation_to_float_var_branch(AST::Node* ann, const Rnd& rnd, double decay,
                                                            const AnnotationWarnings& warnings);
    FloatValBranch annotation_to_float_val_branch(AST::Node* ann, std::string& r0, std::string& r1,
                                                  const AnnotationWarnings& warnings);
#endif

} // namespace Gecode::FlatZinc

#endif

// STATISTICS: flatzinc-any
