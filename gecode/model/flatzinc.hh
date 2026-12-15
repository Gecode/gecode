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
#ifndef GECODE_MODEL_FLATZINC_HH
#define GECODE_MODEL_FLATZINC_HH

#include <gecode/model/int.hh>
#include <gecode/model/set.hh>
#include <gecode/model/float.hh>
#include <gecode/model/runtime.hh>
#include <gecode/model/record-kinds.hh>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <utility>
#include <vector>

/**
 * \defgroup TaskModelModelFlatZinc FlatZinc frontend support
 *
 * Internal contract between Model and the FlatZinc frontend
 * (gecode/flatzinc/model-route.hh); exported but not installed.
 *
 * It holds the operations that no general Model operation provides: Boolean
 * operations with constant operands (FlatZincBool), source arithmetic and
 * bool2int records, the offset graph and set constraints of the Gecode
 * MiniZinc library, unary tasks with variable durations, table-based regular
 * and var_perm_sym/var_sqr_sym symmetries, and SAT-method completion
 * branching. Predicate spelling stays with the frontend.
 *
 * Expression operands and array entries must be Ref or Aux identities;
 * compound expressions throw ModelInvalidArgument.
 */
namespace Gecode {
    /// \addtogroup TaskModelModelFlatZinc
    /// @{

    /**
     * A FlatZinc Boolean argument: a BoolRef or BoolAux identity, or one of
     * the constants false and true. FlatZinc allows a constant wherever a
     * Boolean variable may appear, which Model::BoolExpr cannot hold.
     */
    class FlatZincBool {
    public:
        /// The constant false, so that FlatZincBoolArgs can be sized.
        FlatZincBool() noexcept : _constant(true), _value(false) {}
        /// The Boolean \a variable.
        FlatZincBool(Model::BoolExpr variable) noexcept
            : _variable(std::move(variable)), _constant(false), _value(false) {}
        /// The Boolean \a variable.
        FlatZincBool(BoolRef variable) noexcept : FlatZincBool(Model::BoolExpr(variable)) {}
        /// The Boolean \a variable.
        FlatZincBool(BoolAux variable) noexcept : FlatZincBool(Model::BoolExpr(variable)) {}
        /// The constant \a value.
        static FlatZincBool
        constant(bool value) noexcept {
            FlatZincBool result;
            result._value = value;
            return result;
        }
        /// Whether this argument is a constant rather than a variable.
        bool
        is_constant() const noexcept {
            return _constant;
        }
        /// The value of a constant argument; false for a variable.
        bool
        value() const noexcept {
            return _value;
        }
        /// The variable of a variable argument; a default BoolExpr for a constant.
        const Model::BoolExpr&
        variable() const noexcept {
            return _variable;
        }

    private:
        Model::BoolExpr _variable;
        bool _constant;
        bool _value;
    };

    /// An array of FlatZinc Boolean arguments.
    using FlatZincBoolArgs = ArgArray<FlatZincBool>;

    /// Traits of FlatZincBoolArgs
    template <>
    class ArrayTraits<ArgArray<FlatZincBool>> {
    public:
        /// The type of the array itself
        using StorageType = FlatZincBoolArgs;
        /// The type of its entries
        using ValueType = FlatZincBool;
        /// The argument array type
        using ArgsType = FlatZincBoolArgs;
    };

    /**
     * The binary FlatZinc Boolean connectives `r <-> (x op y)`, and their
     * implied forms `r -> (x op y)`. LeftImp is `x <- y`, RightImp `x -> y`.
     */
    enum class FlatZincBoolConnective : unsigned char { And, Or, Xor, LeftImp, RightImp, AndImp, OrImp, XorImp };

    /** Post `x relation y`, as the FlatZinc bool_eq to bool_gt family.
     * An invalid relation throws ModelInvalidArgument.
     */
    GECODE_MODEL_EXPORT void flatzinc_bool_rel(Model&, const FlatZincBool& x, IntRelType relation,
                                               const FlatZincBool& y, IntPropLevel ipl = IPL_DEF);
    /** Post `x relation y` under \a reification, as the FlatZinc _reif and
     * _imp forms; the control may be a literal.
     */
    GECODE_MODEL_EXPORT void flatzinc_bool_rel(Model&, const FlatZincBool& x, IntRelType relation,
                                               const FlatZincBool& y, Model::Reify reification,
                                               IntPropLevel ipl = IPL_DEF);

    /** Post `r <-> not x`, as FlatZinc bool_not. */
    GECODE_MODEL_EXPORT void flatzinc_bool_not(Model&, const FlatZincBool& x, const FlatZincBool& r,
                                               IntPropLevel ipl = IPL_DEF);
    /** Post the \a connective of \a x and \a y with result \a r, as FlatZinc
     * bool_and to bool_xor_imp.
     */
    GECODE_MODEL_EXPORT void flatzinc_bool_connective(Model&, const FlatZincBool& x, FlatZincBoolConnective connective,
                                                      const FlatZincBool& y, const FlatZincBool& r,
                                                      IntPropLevel ipl = IPL_DEF);

    /** Post the clause `or(positive) \/ or(not negative)`, as FlatZinc
     * bool_clause.
     */
    GECODE_MODEL_EXPORT void flatzinc_bool_clause(Model&, const FlatZincBoolArgs& positive,
                                                  const FlatZincBoolArgs& negative, IntPropLevel ipl = IPL_DEF);
    /** Post the clause of \a positive and \a negative under \a reification,
     * as FlatZinc bool_clause_reif and bool_clause_imp. RM_RIMP throws
     * ModelInvalidArgument.
     */
    GECODE_MODEL_EXPORT void flatzinc_bool_clause(Model&, const FlatZincBoolArgs& positive,
                                                  const FlatZincBoolArgs& negative, Model::Reify reification,
                                                  IntPropLevel ipl = IPL_DEF);

    /** Post `control -> (operation of variables)`, as FlatZinc
     * array_bool_and_imp, array_bool_or_imp and array_bool_xor_imp. The
     * direct forms are `rel(model, operation, variables, result)`.
     * \a operation must be BOT_AND, BOT_OR or BOT_XOR, otherwise
     * Int::UnknownOperation is thrown.
     */
    GECODE_MODEL_EXPORT void flatzinc_array_bool_imp(Model&, BoolOpType operation, const Model::BoolExprArgs& variables,
                                                     const FlatZincBool& control, IntPropLevel ipl = IPL_DEF);

    /** Post `x == bool2int(b)`, as FlatZinc bool2int. Unlike
     * `channel(model, b, x)`, legalization may lower \a x to a view of \a b.
     * \a x may be an integer constant.
     */
    GECODE_MODEL_EXPORT void flatzinc_bool2int(Model&, const FlatZincBool& b, const Model::IntExpr& x,
                                               IntPropLevel ipl = IPL_DEF);

    /** Post the integer arithmetic \a opcode over \a x, \a y and \a z, as
     * FlatZinc int_plus, int_minus, int_negate, int_div, int_mod and
     * gecode_int_pow; `mult` and `abs` are the general forms of IntTimes and
     * IntAbs. Operands may be integer constants; \a z is ignored when
     * `model_int_arithmetic_arity(opcode)` is 2. IntPow and IntNRoot need a
     * constant exponent \a y, at least 0 for IntPow and 1 for IntNRoot.
     */
    GECODE_MODEL_EXPORT void flatzinc_int_arithmetic(Model&, ModelIntArithmeticOpcode opcode, Model::IntExpr x,
                                                     Model::IntExpr y, Model::IntExpr z = Model::IntExpr(0),
                                                     IntPropLevel ipl = IPL_DEF);

    /// Post that every value v >= 2 is preceded by v - 1 in x.
    GECODE_MODEL_EXPORT void seq_precede_chain(Model&, const Model::IntExprArgs&, IntPropLevel = IPL_DEF);

    /**
     * Post that x is accepted by the automaton with states 1 to \a states,
     * symbols 1 to \a symbols, the \a initial state and the \a finals, whose
     * \a states by \a symbols matrix \a transitions holds in row-major order
     * the target state, or 0 when the transition rejects.
     */
    GECODE_MODEL_EXPORT void regular(Model&, const Model::IntExprArgs&, int states, int symbols,
                                     const IntArgs& transitions, int initial, const IntSet& finals,
                                     IntPropLevel ipl = IPL_DEF);
    /** Post that x is accepted by the NFA over states 1..states and symbols
     * 1..symbols, with one target set per state and symbol in row-major order.
     */
    GECODE_MODEL_EXPORT void regular_nfa(Model&, const Model::IntExprArgs&, int states, int symbols,
                                         const IntSetArgs& transitions, int initial, const IntSet& finals,
                                         IntPropLevel ipl = IPL_DEF);
    /// The regular_nfa over the symbols symbol_min..symbol_max.
    GECODE_MODEL_EXPORT void regular_nfa(Model&, const Model::IntExprArgs&, int states, int symbol_min, int symbol_max,
                                         const IntSetArgs& transitions, int initial, const IntSet& finals,
                                         IntPropLevel ipl = IPL_DEF);

    /** Post x <=lex x permuted by each of \a rows permutations of the
     * positions of x, given row-major in the array.
     */
    GECODE_MODEL_EXPORT void var_perm_sym(Model&, const Model::IntExprArgs&, const IntArgs&, unsigned int rows,
                                          IntPropLevel = IPL_DEF);
    /** Post x <=lex its image under each of the seven non-identity
     * symmetries of the square, where x is a \a dimension by \a dimension
     * matrix.
     */
    GECODE_MODEL_EXPORT void var_sqr_sym(Model&, const Model::IntExprArgs&, unsigned int dimension,
                                         IntPropLevel = IPL_DEF);

    /** \name Graph constraints with node numbers counted from an offset
     *
     * Edge endpoints and literal roots, sources and sinks number the nodes
     * \a offset to `offset + n - 1`, and a variable root, source or sink takes
     * those numbers as values. As in the general forms in
     * `<gecode/model/int.hh>`, which use offset zero, a root, source, sink,
     * cost or weight may also be an int. Graph legalization relates a
     * variable terminal to its node index when the offset is not zero.
     */
    ///@{
    /// Post `reachable`, or `dreachable` when \a directed.
    GECODE_MODEL_EXPORT void gecode_reachable(Model&, const IntArgs& from, const IntArgs& to,
                                              const Model::IntExpr& root, const Model::BoolExprArgs& nodes,
                                              const Model::BoolExprArgs& edges, int offset, bool directed,
                                              IntPropLevel ipl = IPL_DEF);
    /** Post FlatZinc gecode_connected, or gecode_dconnected when \a directed:
     * the selected nodes and edges are reachable from some selected root.
     */
    GECODE_MODEL_EXPORT void gecode_connected(Model&, const IntArgs& from, const IntArgs& to,
                                              const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges,
                                              int offset, bool directed, IntPropLevel ipl = IPL_DEF);
    /// Post `tree`, or `dtree` when \a directed.
    GECODE_MODEL_EXPORT void gecode_tree(Model&, const IntArgs& from, const IntArgs& to, const Model::IntExpr& root,
                                         const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges, int offset,
                                         bool directed, IntPropLevel ipl = IPL_DEF);
    /// Post `weighted_spanning_tree` over \a n nodes.
    GECODE_MODEL_EXPORT void gecode_wst(Model&, unsigned n, const IntArgs& from, const IntArgs& to,
                                        const IntArgs& weights, const Model::BoolExprArgs& edges,
                                        const Model::IntExpr& weight, int offset, IntPropLevel ipl = IPL_DEF);
    /// Post `d_weighted_spanning_tree` over \a n nodes.
    GECODE_MODEL_EXPORT void gecode_dwst(Model&, unsigned n, const IntArgs& from, const IntArgs& to,
                                         const IntArgs& weights, const Model::IntExpr& root,
                                         const Model::BoolExprArgs& edges, const Model::IntExpr& weight, int offset,
                                         IntPropLevel ipl = IPL_DEF);
    /// Post `graph_path`, or `dpath` when \a directed.
    GECODE_MODEL_EXPORT void gecode_path(Model&, const IntArgs& from, const IntArgs& to, const Model::IntExpr& source,
                                         const Model::IntExpr& sink, const Model::BoolExprArgs& nodes,
                                         const Model::BoolExprArgs& edges, int offset, bool directed,
                                         IntPropLevel ipl = IPL_DEF);
    /// Post `bounded_path`, or `bounded_dpath` when \a directed.
    GECODE_MODEL_EXPORT void gecode_bounded_path(Model&, const IntArgs& from, const IntArgs& to, const IntArgs& weights,
                                                 const Model::IntExpr& source, const Model::IntExpr& sink,
                                                 const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges,
                                                 const Model::IntExpr& cost, int offset, bool directed,
                                                 IntPropLevel ipl = IPL_DEF);
    /// Post `steiner`.
    GECODE_MODEL_EXPORT void gecode_steiner(Model&, const IntArgs& from, const IntArgs& to, const IntArgs& weights,
                                            const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges,
                                            const Model::IntExpr& cost, int offset, IntPropLevel ipl = IPL_DEF);
    /// Post `dsteiner`.
    GECODE_MODEL_EXPORT void gecode_dsteiner(Model&, const IntArgs& from, const IntArgs& to, const IntArgs& weights,
                                             const Model::IntExpr& root, const Model::BoolExprArgs& nodes,
                                             const Model::BoolExprArgs& edges, const Model::IntExpr& cost, int offset,
                                             IntPropLevel ipl = IPL_DEF);
    ///@}

    /** \name Open global cardinality
     *
     * Post FlatZinc gecode_global_cardinality and global_cardinality_low_up:
     * \a cover[i] occurs \a counts[i] times, or between \a low[i] and
     * \a up[i] times, in \a x, which may also take values outside the
     * cover. The cover is strictly increasing, otherwise Int::ArgumentSame
     * is thrown. The closed forms are the native `count` in
     * `<gecode/model/int.hh>`. IPL_DEF posts bounds propagation.
     */
    ///@{
    /// Open global cardinality with count variables.
    GECODE_MODEL_EXPORT void gecode_global_cardinality(Model&, const Model::IntExprArgs& x, const IntArgs& cover,
                                                       const Model::IntExprArgs& counts, IntPropLevel ipl = IPL_DEF);
    /// Open global cardinality with occurrence bounds.
    GECODE_MODEL_EXPORT void gecode_global_cardinality(Model&, const Model::IntExprArgs& x, const IntArgs& cover,
                                                       const IntArgs& low, const IntArgs& up,
                                                       IntPropLevel ipl = IPL_DEF);
    /// Open global cardinality over the present entries of \a x.
    GECODE_MODEL_EXPORT void gecode_global_cardinality(Model&, const Model::OptionalIntExprArgs& x,
                                                       const IntArgs& cover, const Model::IntExprArgs& counts,
                                                       IntPropLevel ipl = IPL_DEF);
    /// Open global cardinality over the present entries of \a x.
    GECODE_MODEL_EXPORT void gecode_global_cardinality(Model&, const Model::OptionalIntExprArgs& x,
                                                       const IntArgs& cover, const IntArgs& low, const IntArgs& up,
                                                       IntPropLevel ipl = IPL_DEF);
    ///@}

    /** Post FlatZinc gecode_schedule_unary over tasks with variable
     * \a durations: no two tasks with positive durations overlap. The native
     * forms are `unary` in the general header, with fixed durations, task
     * types or end variables. flexible-unary-legalization posts this one as
     * a unit-resource `cumulative`.
     */
    GECODE_MODEL_EXPORT void gecode_schedule_unary(Model&, const Model::IntExprArgs& starts,
                                                   const Model::IntExprArgs& durations, IntPropLevel ipl = IPL_DEF);
    /** Post FlatZinc gecode_schedule_unary_optional over the tasks that are
     * \a present, as the required form does. flexible-unary-legalization
     * posts it as a unit-resource optional `cumulatives`.
     */
    GECODE_MODEL_EXPORT void gecode_schedule_unary(Model&, const Model::IntExprArgs& starts,
                                                   const Model::IntExprArgs& durations,
                                                   const Model::BoolExprArgs& present, IntPropLevel ipl = IPL_DEF);

    /**
     * Called by graph auxiliary completion with a brancher context whose
     * first \a int_count integer and \a bool_count Boolean variables are the
     * given auxiliaries followed by the witnesses that graph legalization
     * created.
     */
    using FlatZincAuxiliaryCallback =
        std::function<void(ModelBrancherContext&, std::size_t int_count, std::size_t bool_count)>;

    /**
     * Record a brancher that completes the search over \a integers,
     * \a booleans and the witnesses of graph constraints, which FlatZinc
     * cannot name. Returns whether a brancher was recorded: none is when
     * there are no auxiliaries and the model has no graph constraint.
     * An empty \a callback throws ModelInvalidArgument when one is needed.
     */
    GECODE_MODEL_EXPORT bool flatzinc_auxiliary_completion(Model&, const Model::IntExprArgs& integers,
                                                           const Model::BoolExprArgs& booleans,
                                                           FlatZincAuxiliaryCallback callback);
    /**
     * Make \a ints and \a bools of the root of \a context SAT-method
     * completion variables, searched with the given selections, as the set
     * overload of flatzinc_completion_branch does.
     */
    GECODE_MODEL_EXPORT void
    flatzinc_completion_branch(ModelBrancherContext& context, const IntVarArgs& ints, const BoolVarArgs& bools,
                               const TieBreak<IntVarBranch>& int_variables, const IntValBranch& int_values,
                               const BoolVarBranch& bool_variables, const BoolValBranch& bool_values);

    /**
     * Seed the random stream that each root of \a model shares among the
     * brancher contexts of its custom branchers. Every root starts from a
     * copy of \a random.
     */
    GECODE_MODEL_EXPORT void seed_flatzinc_random(Model&, const Rnd& random);
    /**
     * The shared random stream of the root of \a context. Throws
     * ModelInvalidState unless the model was seeded with seed_flatzinc_random.
     */
    GECODE_MODEL_EXPORT Rnd flatzinc_random(const ModelBrancherContext& context);

#ifdef GECODE_HAS_SET_VARS
    /** Offset integer-set channel: `x[i] == j + yo` exactly when `i + xo`
     * belongs to `y[j]`. The general form is `channel(model, x, y)`.
     */
    GECODE_MODEL_EXPORT void gecode_int_set_channel(Model&, const Model::IntExprArgs& x, int xo,
                                                    const Model::SetExprArgs& y, int yo, IntPropLevel = IPL_DEF);

    /** Offset set inverse: `j + yo` belongs to `x[i]` exactly when `i + xo`
     * belongs to `y[j]`. The general form is `channel(model, x, y)` on sets.
     */
    GECODE_MODEL_EXPORT void gecode_inverse_set(Model&, const Model::SetExprArgs& x, const Model::SetExprArgs& y,
                                                int xo, int yo, IntPropLevel = IPL_DEF);

    /** Offset Boolean-set link: `b[i]` holds exactly when `i + offset` belongs
     * to `s`. The general form is `channel(model, b, s)`.
     */
    GECODE_MODEL_EXPORT void gecode_link_set_to_booleans(Model&, Model::SetExpr s, const Model::BoolExprArgs& b,
                                                         int offset, IntPropLevel = IPL_DEF);

    /** Offset range: `t` is the set of values `x[i - offset]` for `i` in `s`.
     * The general form is `range(model, x, s, t)`.
     */
    GECODE_MODEL_EXPORT void gecode_range(Model&, const Model::IntExprArgs& x, int offset, Model::SetExpr s,
                                          Model::SetExpr t, IntPropLevel = IPL_DEF);

    /** MiniZinc roots: `s` is the set of positions `i + offset` for which
     * `t` holds `x[i]`. Unlike `roots(model, x, s, t)`, values of `x` above
     * the upper bound of `t` are kept; `x` and `t` take no negative values.
     */
    GECODE_MODEL_EXPORT void gecode_roots(Model&, const Model::IntExprArgs& x, int offset, Model::SetExpr s,
                                          Model::SetExpr t, IntPropLevel = IPL_DEF);

    /** Offset set selection: `result` is the combination with \a operation
     * of the sets `x[i - offset]` for `i` in `selector`, as FlatZinc
     * gecode_array_set_element_union, _intersect, _intersect_in and
     * _partition. \a offset must be nonnegative; \a selector contains no
     * value below it. The general form is
     * `element(model, operation, x, selector, result, universe)`.
     */
    GECODE_MODEL_EXPORT void gecode_array_set_element(Model&, SetOpType operation, const Model::SetExprArgs& x,
                                                      int offset, Model::SetExpr selector, Model::SetExpr result,
                                                      const IntSet& universe, IntPropLevel ipl = IPL_DEF);
    /// Offset set selection over constant sets \a x, as the variable form.
    GECODE_MODEL_EXPORT void gecode_array_set_element(Model&, SetOpType operation, const IntSetArgs& x, int offset,
                                                      Model::SetExpr selector, Model::SetExpr result,
                                                      const IntSet& universe, IntPropLevel ipl = IPL_DEF);

    /** Record the SAT-method completion branching over \a variables. Unlike
     * `branch(model, ...)`, the outer search does not branch on them: a
     * solved space is a solution only if an inner search with the given
     * selections can assign them (see ModelSpace::check_solution).
     */
    GECODE_MODEL_EXPORT void flatzinc_completion_branch(Model&, const Model::SetExprArgs& variables,
                                                        const TieBreak<SetVarBranch>& variable_selection,
                                                        const SetValBranch& value_selection);
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    /** Post `x + y = z`, as FlatZinc float_plus. The general form is
     * `linear(model, {1,1,-1}, {x,y,z}, FRT_EQ, 0)`.
     */
    GECODE_MODEL_EXPORT void flatzinc_float_plus(Model&, const Model::FloatExpr& x, const Model::FloatExpr& y,
                                                 const Model::FloatExpr& z);
    /** Record the SAT-method completion branching over float \a variables,
     * as the set overload does.
     */
    GECODE_MODEL_EXPORT void flatzinc_completion_branch(Model&, const Model::FloatExprArgs& variables,
                                                        const TieBreak<FloatVarBranch>& variable_selection,
                                                        const FloatValBranch& value_selection);
#endif
    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
