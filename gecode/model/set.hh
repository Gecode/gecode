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
#ifndef GECODE_MODEL_SET_HH
#define GECODE_MODEL_SET_HH

#include <gecode/model/int.hh>

// Set expressions, constraints, and integer/Boolean channeling.
namespace Gecode {

#ifdef GECODE_HAS_SET_VARS
    /// \addtogroup TaskModelModelSetExpr
    /// @{

    /// The singleton set of an integer expression.
    GECODE_MODEL_EXPORT Model::SetExpr singleton(Model::IntExpr);
    /// Singleton of the constant \a n, unambiguous next to MiniModel's singleton.
    inline Model::SetExpr
    singleton(int n) {
        return singleton(Model::IntExpr(n));
    }
    /// The complement of a set expression.
    GECODE_MODEL_EXPORT Model::SetExpr operator-(Model::SetExpr);
    /// The intersection of two set expressions.
    GECODE_MODEL_EXPORT Model::SetExpr operator&(Model::SetExpr, Model::SetExpr);
    /// The union of two set expressions.
    GECODE_MODEL_EXPORT Model::SetExpr operator|(Model::SetExpr, Model::SetExpr);
    /// The disjoint union of two set expressions.
    GECODE_MODEL_EXPORT Model::SetExpr operator+(Model::SetExpr, Model::SetExpr);
    /// The difference of two set expressions.
    GECODE_MODEL_EXPORT Model::SetExpr operator-(Model::SetExpr, Model::SetExpr);
    /// The intersection of the expressions in an array; of none, the set of
    /// all values within Set::Limits.
    GECODE_MODEL_EXPORT Model::SetExpr inter(const Model::SetExprArgs&);
    /// The union of the expressions in an array; of none, the empty set.
    GECODE_MODEL_EXPORT Model::SetExpr set_union(const Model::SetExprArgs&);
    /// The disjoint union of the expressions in an array; of none, the empty
    /// set.
    GECODE_MODEL_EXPORT Model::SetExpr set_disjoint_union(const Model::SetExprArgs&);
    /// The cardinality of a set expression.
    GECODE_MODEL_EXPORT Model::IntExpr cardinality(Model::SetExpr);
    /// The least element of a set expression.
    GECODE_MODEL_EXPORT Model::IntExpr min(Model::SetExpr);
    /// The greatest element of a set expression.
    GECODE_MODEL_EXPORT Model::IntExpr max(Model::SetExpr);
    /// The relation that two set expressions are equal.
    GECODE_MODEL_EXPORT Model::SetRelation operator==(Model::SetExpr, Model::SetExpr);
    /// The relation that two set expressions differ.
    GECODE_MODEL_EXPORT Model::SetRelation operator!=(Model::SetExpr, Model::SetExpr);
    /// The relation that two set expressions are disjoint.
    GECODE_MODEL_EXPORT Model::SetRelation operator||(Model::SetExpr, Model::SetExpr);
    /// The relation that the first set expression is a subset of the second.
    GECODE_MODEL_EXPORT Model::SetComparison operator<=(Model::SetExpr, Model::SetExpr);
    /// The relation that the first set expression is a superset of the second.
    GECODE_MODEL_EXPORT Model::SetComparison operator>=(Model::SetExpr, Model::SetExpr);
    /// The chain a <= b <= c: the comparison holds and its right side is a
    /// subset of the last expression.
    GECODE_MODEL_EXPORT Model::BoolExpr operator<=(Model::SetComparison, Model::SetExpr);
    /// The chain a >= b >= c: the comparison holds and its right side is a
    /// superset of the last expression.
    GECODE_MODEL_EXPORT Model::BoolExpr operator>=(Model::SetComparison, Model::SetExpr);
    ///@{
    /// A relation ==, !=, <, <=, > or >= between a set expression and an
    /// integer expression, written with either on the left.
#define GECODE_MODEL_SET_MIXED(OP)                                                                                     \
    GECODE_MODEL_EXPORT Model::BoolExpr operator OP(Model::SetExpr, Model::IntExpr);                                   \
    GECODE_MODEL_EXPORT Model::BoolExpr operator OP(Model::IntExpr, Model::SetExpr)
    GECODE_MODEL_SET_MIXED(==);
    GECODE_MODEL_SET_MIXED(!=);
    GECODE_MODEL_SET_MIXED(<);
    GECODE_MODEL_SET_MIXED(<=);
    GECODE_MODEL_SET_MIXED(>);
    GECODE_MODEL_SET_MIXED(>=);
#undef GECODE_MODEL_SET_MIXED
    ///@}
    /// Whether a set expression stands in the set relation to a constant set.
    GECODE_MODEL_EXPORT Model::BoolExpr dom(Model::SetExpr, SetRelType, const IntSet&);
    /// Post a set expression and return an Aux identity for its value.
    [[nodiscard]] GECODE_MODEL_EXPORT Model::SetAux expr(Model&, Model::SetExpr,
                                                         const ModelExprPropLevels& levels = ModelExprPropLevels::def);
    /// Post a set relation; either side may be a compound expression.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::SetRelation&,
                                 const ModelExprPropLevels& levels = ModelExprPropLevels::def);
    /// Post a set relation reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::SetRelation&, Model::Reify,
                                 const ModelExprPropLevels& levels = ModelExprPropLevels::def);
    /// Post a subset or superset comparison.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::SetComparison&,
                                 const ModelExprPropLevels& levels = ModelExprPropLevels::def);
    /// Post a subset or superset comparison reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::SetComparison&, Model::Reify,
                                 const ModelExprPropLevels& levels = ModelExprPropLevels::def);
    /// @}

    /// \addtogroup TaskModelModelSetArray
    /// @{

    /** Relation over an array of SetRef/SetAux identities: SRT_EQ for all
     * equal, SRT_LQ for increasing and SRT_GQ for decreasing in the native set
     * order. Other relations throw Set::UnknownRelation.
     */
    GECODE_MODEL_EXPORT void rel(Model&, const Model::SetExprArgs&, SetRelType);
    /** Lexicographic order of two arrays of SetRef/SetAux identities in the
     * native set order: SRT_LT, SRT_LQ, SRT_GR or SRT_GQ. Other relations throw
     * Set::UnknownRelation.
     */
    GECODE_MODEL_EXPORT void rel(Model&, const Model::SetExprArgs&, SetRelType, const Model::SetExprArgs&);
    /// Pairwise distinct sets, decomposed into x[i] != x[j].
    GECODE_MODEL_EXPORT void distinct(Model&, const Model::SetExprArgs&);
    /// Post that the sets are pairwise disjoint.
    GECODE_MODEL_EXPORT void disjoint(Model&, const Model::SetExprArgs&);
    /** Post that the second integer is the sum of the coefficients of the
     * elements of the constant set that the first integer selects, counting
     * the sets from 0. Elements index the coefficients from 0.
     */
    GECODE_MODEL_EXPORT void sum_pred(Model&, const Model::IntExpr&, const IntSetArgs&, const IntArgs&,
                                      const Model::IntExpr&);
    /** Post that the number of sets of the array equal to the given set
     * stands in the integer relation to the integer. The count and its
     * relation are posted as integer constraints at the propagation level.
     */
    GECODE_MODEL_EXPORT void count(Model&, const Model::SetExprArgs&, const Model::SetExpr&, IntRelType, Model::IntExpr,
                                   IntPropLevel = IPL_DEF);
    /// The count of sets equal to the given set, reified by the control.
    GECODE_MODEL_EXPORT void count(Model&, const Model::SetExprArgs&, const Model::SetExpr&, IntRelType, Model::IntExpr,
                                   Model::Reify, IntPropLevel = IPL_DEF);
    /// Post that the number of sets of the array equal to the constant set
    /// stands in the integer relation to the constant.
    GECODE_MODEL_EXPORT void count(Model&, const Model::SetExprArgs&, const IntSet&, IntRelType, int,
                                   IntPropLevel = IPL_DEF);
    /// The count of sets equal to the constant set, reified by the control.
    GECODE_MODEL_EXPORT void count(Model&, const Model::SetExprArgs&, const IntSet&, IntRelType, int, Model::Reify,
                                   IntPropLevel = IPL_DEF);
    /** Post that the i-th count is the number of sets that contain the i-th
     * cover value. The cover is strictly increasing. When \a closed, every
     * set is a subset of the cover. The counts are posted as integer
     * constraints at the propagation level.
     */
    GECODE_MODEL_EXPORT void global_cardinality(Model&, const Model::SetExprArgs&, const IntArgs&,
                                                const Model::IntExprArgs&, bool closed = false, IntPropLevel = IPL_DEF);
    /** Post that the number of sets that contain the i-th cover value lies
     * between the i-th lower and upper bound. The cover is strictly
     * increasing. When \a closed, every set is a subset of the cover.
     */
    GECODE_MODEL_EXPORT void global_cardinality(Model&, const Model::SetExprArgs&, const IntArgs&, const IntArgs&,
                                                const IntArgs&, bool closed = false, IntPropLevel = IPL_DEF);
    /// Post that the set equals one of the sets of the array.
    GECODE_MODEL_EXPORT void member(Model&, const Model::SetExprArgs&, Model::SetExpr);
    /// Post that the set equals one of the present sets of the array.
    GECODE_MODEL_EXPORT void member(Model&, const Model::OptionalSetExprArgs&, Model::SetExpr);
    /// Native set value precedence of the first value over the second.
    GECODE_MODEL_EXPORT void precede(Model&, const Model::SetExprArgs&, int, int);
    /// Native set value precedence of each value over the next.
    GECODE_MODEL_EXPORT void precede(Model&, const Model::SetExprArgs&, const IntArgs&);
    /// Value precedence of the first value over the second among the
    /// present sets.
    GECODE_MODEL_EXPORT void precede(Model&, const Model::OptionalSetExprArgs&, int, int);
    /// Value precedence of each value over the next among the present sets.
    GECODE_MODEL_EXPORT void precede(Model&, const Model::OptionalSetExprArgs&, const IntArgs&);
    /** Native element: the result is the set of the array at the index minus
     * the offset. An empty array throws Set::TooFewArguments.
     */
    GECODE_MODEL_EXPORT void element(Model&, const Model::SetExprArgs&, Model::IntExpr, int, Model::SetExpr);
    /** Native element over constant sets: the result is the set at the index
     * minus the offset. An empty array throws Set::TooFewArguments.
     */
    GECODE_MODEL_EXPORT void element(Model&, const IntSetArgs&, Model::IntExpr, int, Model::SetExpr);
    /** Native matrix element: the result is the set at column c-co and row
     * r-ro of the row-major w by h matrix x. The column lies in co..co+w-1
     * and the row in ro..ro+h-1. Throws ModelInvalidArgument unless w and h
     * are positive and w*h is the size of x, and Int::OutOfLimits when a
     * range exceeds the integer limits.
     */
    GECODE_MODEL_EXPORT void element(Model&, const Model::SetExprArgs&, Model::IntExpr, int, std::uint32_t,
                                     Model::IntExpr, int, std::uint32_t, Model::SetExpr);
    /// Native matrix element over constant sets, as the variable form.
    GECODE_MODEL_EXPORT void element(Model&, const IntSetArgs&, Model::IntExpr, int, std::uint32_t, Model::IntExpr, int,
                                     std::uint32_t, Model::SetExpr);
    /** Native set-operation element: z is the combination with operation op
     * (SOT_UNION, SOT_INTERSECTION or SOT_DISJOINT_UNION) of the entries of x
     * selected by s; u is the universe for SOT_INTERSECTION. Other
     * operations throw ModelInvalidArgument.
     */
    GECODE_MODEL_EXPORT void element(Model&, SetOpType, const Model::SetExprArgs&, Model::SetExpr, Model::SetExpr,
                                     const IntSet& = IntSet(Set::Limits::min, Set::Limits::max));
    /// Native set-operation element over constant sets, as the variable form.
    GECODE_MODEL_EXPORT void element(Model&, SetOpType, const IntSetArgs&, Model::SetExpr, Model::SetExpr,
                                     const IntSet& = IntSet(Set::Limits::min, Set::Limits::max));
    /** Native set-operation relation: z is the union (SOT_UNION), the
     * disjoint union (SOT_DISJOINT_UNION) or the intersection
     * (SOT_INTERSECTION) of all entries of x. Other operations throw
     * ModelInvalidArgument. The entries of x are SetRef/SetAux identities;
     * a constant or compound z is materialized as by expr().
     */
    GECODE_MODEL_EXPORT void rel(Model&, SetOpType, const Model::SetExprArgs&, Model::SetExpr);
    /** Each set of x has c elements and any two share at most one. Posting
     * throws Set::OutOfLimits when c exceeds Set::Limits::card.
     */
    GECODE_MODEL_EXPORT void atmost_one(Model&, const Model::SetExprArgs& x, unsigned int c);
    /// Native sequence; an empty x throws Set::TooFewArguments.
    GECODE_MODEL_EXPORT void sequence(Model&, const Model::SetExprArgs&);
    /// Native sequence with union y; an empty x makes y empty.
    GECODE_MODEL_EXPORT void sequence(Model&, const Model::SetExprArgs&, Model::SetExpr);
    /// @}

    /// \addtogroup TaskModelModelSetRel
    /// @{

    /** Native set operation relation (x op y) r z on SetRef/SetAux identities,
     * for SOT_UNION, SOT_DISJOINT_UNION, SOT_INTERSECTION and SOT_MINUS.
     */
    GECODE_MODEL_EXPORT void rel(Model&, Model::SetExpr x, SetOpType op, Model::SetExpr y, SetRelType r,
                                 Model::SetExpr z);
    /// Post that the first set stands in the set relation to the second.
    GECODE_MODEL_EXPORT void rel(Model&, Model::SetExpr, SetRelType, Model::SetExpr);
    /// Post the set relation between two sets, reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, Model::SetExpr, SetRelType, Model::SetExpr, Model::Reify);
    /** Native relation x r s between an integer and a set, where x stands
     * for the singleton {x}: SRT_SUB posts that s contains x. Every set
     * relation is accepted; other values throw Set::UnknownRelation. A
     * constant or compound x or s is materialized as by expr().
     */
    GECODE_MODEL_EXPORT void rel(Model&, Model::IntExpr x, SetRelType r, Model::SetExpr s);
    /// The relation x r s between an integer and a set, reified by the
    /// control. Operands are materialized as in the unreified form.
    GECODE_MODEL_EXPORT void rel(Model&, Model::IntExpr x, SetRelType r, Model::SetExpr s, Model::Reify);
    /// Post that the integer is the cardinality of the set.
    GECODE_MODEL_EXPORT void cardinality(Model&, Model::SetExpr, Model::IntExpr);
    /// Native set minimum: x is the least element of s, so s is not empty.
    GECODE_MODEL_EXPORT void min(Model&, Model::SetExpr s, Model::IntExpr x);
    /// That x is the least element of s, reified by the control; the
    /// proposition is false when s is empty.
    GECODE_MODEL_EXPORT void min(Model&, Model::SetExpr s, Model::IntExpr x, Model::Reify);
    /// Native set maximum: x is the greatest element of s, so s is not empty.
    GECODE_MODEL_EXPORT void max(Model&, Model::SetExpr s, Model::IntExpr x);
    /// That x is the greatest element of s, reified by the control; the
    /// proposition is false when s is empty.
    GECODE_MODEL_EXPORT void max(Model&, Model::SetExpr s, Model::IntExpr x, Model::Reify);
    /// Native set if-then-else: z equals x when b holds and y otherwise.
    GECODE_MODEL_EXPORT void ite(Model&, Model::BoolExpr b, Model::SetExpr x, Model::SetExpr y, Model::SetExpr z);
    /// Post that the third set is the symmetric difference of the first two.
    GECODE_MODEL_EXPORT void set_symmetric_difference(Model&, Model::SetExpr, Model::SetExpr, Model::SetExpr);
    /// Native convexity: the set holds every integer between its elements.
    GECODE_MODEL_EXPORT void convex(Model&, Model::SetExpr);
    /// Native convex hull: hull is the convex hull of x.
    GECODE_MODEL_EXPORT void convex(Model&, Model::SetExpr x, Model::SetExpr hull);
    /// @}

    /// \addtogroup TaskModelModelSetChannel
    /// @{

    /// Native weights: y is the sum of weights of the elements of x.
    GECODE_MODEL_EXPORT void weights(Model&, const IntArgs& elements, const IntArgs& weights, Model::SetExpr x,
                                     Model::IntExpr y);
    /// Native sorted channel: the integers are the elements of the set in
    /// increasing order.
    GECODE_MODEL_EXPORT void channel_sorted(Model&, const Model::IntExprArgs&, Model::SetExpr);
    /// Native channel: integer x[i] is j exactly when set y[j] contains i.
    /// The native channel takes no propagation level.
    GECODE_MODEL_EXPORT void channel(Model&, const Model::IntExprArgs&, const Model::SetExprArgs&,
                                     IntPropLevel = IPL_DEF);
    /// Native channel: set x[i] contains j exactly when set y[j] contains i.
    GECODE_MODEL_EXPORT void channel(Model&, const Model::SetExprArgs&, const Model::SetExprArgs&);
    /// Native channel: Boolean x[i] holds exactly when the set contains i.
    GECODE_MODEL_EXPORT void channel(Model&, const Model::BoolExprArgs&, Model::SetExpr);
    /// Native range: the second set holds the values x[i] for the positions
    /// i in the first set.
    GECODE_MODEL_EXPORT void range(Model&, const Model::IntExprArgs&, Model::SetExpr, Model::SetExpr);
    /// Native roots: the first set holds the positions i whose value x[i]
    /// the second set contains.
    GECODE_MODEL_EXPORT void roots(Model&, const Model::IntExprArgs&, Model::SetExpr, Model::SetExpr);
    /// @}
#endif

} // namespace Gecode

#endif

// STATISTICS: model-any
