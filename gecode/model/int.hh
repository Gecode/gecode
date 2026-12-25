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
#ifndef GECODE_MODEL_INT_HH
#define GECODE_MODEL_INT_HH

#include <gecode/model/core.hh>
#include <utility>

// Integer and Boolean expressions, constraints, and collection adapters.
namespace Gecode {

    /// \addtogroup TaskModelModelIntExpr
    /// @{

    /** The sum of two integer expressions. Adding terms one at a time copies
     * the sum so far; for many terms use sum(), or move it as in
     * e = std::move(e) + x.
     */
    GECODE_MODEL_EXPORT Model::IntExpr operator+(Model::IntExpr, Model::IntExpr);
    /// The difference of two integer expressions.
    GECODE_MODEL_EXPORT Model::IntExpr operator-(Model::IntExpr, Model::IntExpr);
    /// The negation of an integer expression.
    GECODE_MODEL_EXPORT Model::IntExpr operator-(Model::IntExpr);
    /// An integer expression times a constant.
    GECODE_MODEL_EXPORT Model::IntExpr operator*(int, Model::IntExpr);
    /// An integer expression times a constant.
    inline Model::IntExpr
    operator*(Model::IntExpr x, int n) {
        return n * std::move(x);
    }
    /// The product of two integer expressions.
    GECODE_MODEL_EXPORT Model::IntExpr operator*(Model::IntExpr, Model::IntExpr);
    /// The quotient of two integer expressions, as the div constraint.
    GECODE_MODEL_EXPORT Model::IntExpr operator/(Model::IntExpr, Model::IntExpr);
    /// The remainder of two integer expressions, as the mod constraint.
    GECODE_MODEL_EXPORT Model::IntExpr operator%(Model::IntExpr, Model::IntExpr);
    /// The absolute value of an integer expression.
    GECODE_MODEL_EXPORT Model::IntExpr abs(Model::IntExpr);
    /// The smaller of two integer expressions.
    GECODE_MODEL_EXPORT Model::IntExpr min(Model::IntExpr, Model::IntExpr);
    /// The larger of two integer expressions.
    GECODE_MODEL_EXPORT Model::IntExpr max(Model::IntExpr, Model::IntExpr);
    /// The smallest expression in an array.
    GECODE_MODEL_EXPORT Model::IntExpr min(const Model::IntExprArgs&);
    /// The largest expression in an array.
    GECODE_MODEL_EXPORT Model::IntExpr max(const Model::IntExprArgs&);
    /// The square of an integer expression.
    GECODE_MODEL_EXPORT Model::IntExpr sqr(Model::IntExpr);
    /// The square root of an integer expression, as the sqrt constraint.
    GECODE_MODEL_EXPORT Model::IntExpr sqrt(Model::IntExpr);
    /// An integer expression to a constant power, as the pow constraint.
    GECODE_MODEL_EXPORT Model::IntExpr pow(Model::IntExpr, int);
    /// A constant root of an integer expression, as the nroot constraint.
    GECODE_MODEL_EXPORT Model::IntExpr nroot(Model::IntExpr, int);
    /// The entry of an array at an index counted from 0.
    GECODE_MODEL_EXPORT Model::IntExpr element(const Model::IntExprArgs&, Model::IntExpr);
    /// The entry of a constant array at an index counted from 0.
    GECODE_MODEL_EXPORT Model::IntExpr element(const IntArgs&, Model::IntExpr);
    /// The entry of a Boolean array at an index counted from 0.
    GECODE_MODEL_EXPORT Model::BoolExpr element(const Model::BoolExprArgs&, Model::IntExpr);
    /// The first integer expression if the condition holds, else the second.
    GECODE_MODEL_EXPORT Model::IntExpr ite(Model::BoolExpr, Model::IntExpr, Model::IntExpr);
    /** Treat a BoolRef or BoolAux identity as an integer 0/1 term.
     * Rejects compositions; materialize them with expr(model, expression) first.
     * This factory does not post constraints or retain an auxiliary.
     */
    GECODE_MODEL_EXPORT Model::IntExpr as_int(Model::BoolExpr);
    /// The negation of a Boolean expression.
    GECODE_MODEL_EXPORT Model::BoolExpr operator!(Model::BoolExpr);
    /// The conjunction of two Boolean expressions.
    GECODE_MODEL_EXPORT Model::BoolExpr operator&&(Model::BoolExpr, Model::BoolExpr);
    /// The disjunction of two Boolean expressions.
    GECODE_MODEL_EXPORT Model::BoolExpr operator||(Model::BoolExpr, Model::BoolExpr);
    /// The exclusive or of two Boolean expressions.
    GECODE_MODEL_EXPORT Model::BoolExpr operator^(Model::BoolExpr, Model::BoolExpr);
    /// Whether two Boolean expressions are equal.
    GECODE_MODEL_EXPORT Model::BoolExpr operator==(Model::BoolExpr, Model::BoolExpr);
    /// Whether two Boolean expressions differ.
    GECODE_MODEL_EXPORT Model::BoolExpr operator!=(Model::BoolExpr, Model::BoolExpr);
    /// The implication from the first to the second Boolean expression.
    GECODE_MODEL_EXPORT Model::BoolExpr operator>>(Model::BoolExpr, Model::BoolExpr);
    /// The implication from the second to the first Boolean expression.
    GECODE_MODEL_EXPORT Model::BoolExpr operator<<(Model::BoolExpr, Model::BoolExpr);
    /// Whether an integer expression equals a constant.
    GECODE_MODEL_EXPORT Model::BoolExpr dom(Model::IntExpr, int);
    /// Whether an integer expression lies between two bounds, inclusive.
    GECODE_MODEL_EXPORT Model::BoolExpr dom(Model::IntExpr, int, int);
    /// Whether an integer expression lies in a set.
    GECODE_MODEL_EXPORT Model::BoolExpr dom(Model::IntExpr, const IntSet&);
    /// The sum, with the Boolean expression as_int().
    inline Model::IntExpr
    operator+(Model::IntExpr x, Model::BoolExpr y) {
        return std::move(x) + as_int(std::move(y));
    }
    /// The sum, with the Boolean expression as_int().
    inline Model::IntExpr
    operator+(Model::BoolExpr x, Model::IntExpr y) {
        return as_int(std::move(x)) + std::move(y);
    }
    /// The sum of two Boolean expressions as_int().
    inline Model::IntExpr
    operator+(Model::BoolExpr x, Model::BoolExpr y) {
        return as_int(std::move(x)) + as_int(std::move(y));
    }
    /// The difference, with the Boolean expression as_int().
    inline Model::IntExpr
    operator-(Model::IntExpr x, Model::BoolExpr y) {
        return std::move(x) - as_int(std::move(y));
    }
    /// The difference, with the Boolean expression as_int().
    inline Model::IntExpr
    operator-(Model::BoolExpr x, Model::IntExpr y) {
        return as_int(std::move(x)) - std::move(y);
    }
    /// The difference of two Boolean expressions as_int().
    inline Model::IntExpr
    operator-(Model::BoolExpr x, Model::BoolExpr y) {
        return as_int(std::move(x)) - as_int(std::move(y));
    }
    /// The negation of a Boolean expression as_int().
    inline Model::IntExpr
    operator-(Model::BoolExpr x) {
        return -as_int(std::move(x));
    }
    /// A Boolean expression as_int() times a constant.
    inline Model::IntExpr
    operator*(int n, Model::BoolExpr x) {
        return n * as_int(std::move(x));
    }
    /// A Boolean expression as_int() times a constant.
    inline Model::IntExpr
    operator*(Model::BoolExpr x, int n) {
        return n * as_int(std::move(x));
    }
    /// The sum of the expressions in an array.
    GECODE_MODEL_EXPORT Model::IntExpr sum(const Model::IntExprArgs&);
    /// The sum of the expressions in an array, weighted by the constants.
    GECODE_MODEL_EXPORT Model::IntExpr sum(const IntArgs&, const Model::IntExprArgs&);
    /// The number of Boolean expressions in an array that hold.
    GECODE_MODEL_EXPORT Model::IntExpr sum(const Model::BoolExprArgs&);
    /// The sum of the constants whose Boolean expressions hold.
    GECODE_MODEL_EXPORT Model::IntExpr sum(const IntArgs&, const Model::BoolExprArgs&);
    /// Post an integer expression and return an Aux identity for its value.
    [[nodiscard]] GECODE_MODEL_EXPORT Model::IntAux expr(Model&, Model::IntExpr, IntPropLevel ipl = IPL_DEF);
    /// Post a Boolean expression and return an Aux identity for its value.
    [[nodiscard]] GECODE_MODEL_EXPORT Model::BoolAux expr(Model&, Model::BoolExpr, IntPropLevel ipl = IPL_DEF);
    /// Post that a Boolean expression holds.
    GECODE_MODEL_EXPORT void rel(Model&, Model::BoolExpr, IntPropLevel ipl = IPL_DEF);
    /// Post that a Boolean expression holds, reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, Model::BoolExpr, Model::Reify, IntPropLevel ipl = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntArith
    /// @{

    /// Post x * y = z using integer identities or constants.
    GECODE_MODEL_EXPORT void mult(Model&, Model::IntExpr x, Model::IntExpr y, Model::IntExpr z,
                                  IntPropLevel ipl = IPL_DEF);

    /// Post |x| = y using integer identities or constants.
    GECODE_MODEL_EXPORT void abs(Model&, Model::IntExpr x, Model::IntExpr y, IntPropLevel ipl = IPL_DEF);

    /// Post x0 div x1 = x2 using integer identities or constants, as native div.
    GECODE_MODEL_EXPORT void div(Model&, Model::IntExpr x0, Model::IntExpr x1, Model::IntExpr x2,
                                 IntPropLevel ipl = IPL_DEF);
    /// Post x0 mod x1 = x2 using integer identities or constants, as native mod.
    GECODE_MODEL_EXPORT void mod(Model&, Model::IntExpr x0, Model::IntExpr x1, Model::IntExpr x2,
                                 IntPropLevel ipl = IPL_DEF);
    /// Post x0^2 = x1 using integer identities or constants.
    GECODE_MODEL_EXPORT void sqr(Model&, Model::IntExpr x0, Model::IntExpr x1, IntPropLevel ipl = IPL_DEF);
    /// Post floor(sqrt(x0)) = x1 using integer identities or constants.
    GECODE_MODEL_EXPORT void sqrt(Model&, Model::IntExpr x0, Model::IntExpr x1, IntPropLevel ipl = IPL_DEF);
    /// Post x0^n = x1 using integer identities or constants. Throws
    /// Int::OutOfLimits if n is negative.
    GECODE_MODEL_EXPORT void pow(Model&, Model::IntExpr x0, int n, Model::IntExpr x1, IntPropLevel ipl = IPL_DEF);
    /// Post floor(x0^(1/n)) = x1 using integer identities or constants.
    /// Throws Int::OutOfLimits unless n is positive.
    GECODE_MODEL_EXPORT void nroot(Model&, Model::IntExpr x0, int n, Model::IntExpr x1, IntPropLevel ipl = IPL_DEF);

    /** \name Native integer factor constraints
     *
     * Every operand is an IntRef/IntAux identity.
     */
    ///@{
    /// Post gcd(x0,x1) = x2, where gcd(0,0) = 0 and the gcd is nonnegative.
    GECODE_MODEL_EXPORT void gcd(Model&, const Model::IntExpr& x0, const Model::IntExpr& x1, const Model::IntExpr& x2,
                                 IntPropLevel ipl = IPL_DEF);
    /// Post (gcd(x0,x1) = x2) reified by the control.
    GECODE_MODEL_EXPORT void gcd(Model&, const Model::IntExpr& x0, const Model::IntExpr& x1, const Model::IntExpr& x2,
                                 Model::Reify, IntPropLevel ipl = IPL_DEF);
    /** Post whether \a divisor divides \a dividend, reified by the control;
     * zero divides only zero. Use eqv(true) for the plain constraint.
     */
    GECODE_MODEL_EXPORT void divides(Model&, const Model::IntExpr& divisor, const Model::IntExpr& dividend,
                                     Model::Reify, IntPropLevel ipl = IPL_DEF);
    /// Post x0 div x1 = x2 and x0 mod x1 = x3 with the single native divmod.
    GECODE_MODEL_EXPORT void divmod(Model&, const Model::IntExpr& x0, const Model::IntExpr& x1,
                                    const Model::IntExpr& x2, const Model::IntExpr& x3, IntPropLevel ipl = IPL_DEF);
    /// Post that y is the product of x; the empty product is 1.
    GECODE_MODEL_EXPORT void product(Model&, const Model::IntExprArgs& x, const Model::IntExpr& y,
                                     IntPropLevel ipl = IPL_DEF);
    /// Post that y is the product of x, reified by the control.
    GECODE_MODEL_EXPORT void product(Model&, const Model::IntExprArgs& x, const Model::IntExpr& y, Model::Reify,
                                     IntPropLevel ipl = IPL_DEF);
    /** Post that y is the Euclidean residue of the product of x modulo m,
     * so 0 <= y < m; the empty product is 1. Throws Int::OutOfLimits unless
     * m is positive, also when reified.
     */
    GECODE_MODEL_EXPORT void product_mod(Model&, const Model::IntExprArgs& x, int m, const Model::IntExpr& y,
                                         IntPropLevel ipl = IPL_DEF);
    /// The reified product_mod with a constant modulus.
    GECODE_MODEL_EXPORT void product_mod(Model&, const Model::IntExprArgs& x, int m, const Model::IntExpr& y,
                                         Model::Reify, IntPropLevel ipl = IPL_DEF);
    /// The product_mod with a variable modulus m, which it constrains to m > 0.
    GECODE_MODEL_EXPORT void product_mod(Model&, const Model::IntExprArgs& x, const Model::IntExpr& m,
                                         const Model::IntExpr& y, IntPropLevel ipl = IPL_DEF);
    /** The reified product_mod with a variable modulus. The reified
     * proposition includes m > 0, so an inactive implication leaves m free.
     */
    GECODE_MODEL_EXPORT void product_mod(Model&, const Model::IntExprArgs& x, const Model::IntExpr& m,
                                         const Model::IntExpr& y, Model::Reify, IntPropLevel ipl = IPL_DEF);
    ///@}

    /// @}

    /// \addtogroup TaskModelModelIntExpr
    /// @{

    /// The relation that two integer expressions are equal.
    GECODE_MODEL_EXPORT Model::IntRelation operator==(const Model::IntExpr&, const Model::IntExpr&);
    /// The relation that two integer expressions differ.
    GECODE_MODEL_EXPORT Model::IntRelation operator!=(const Model::IntExpr&, const Model::IntExpr&);
    /// The relation that the first integer expression is at most the second.
    GECODE_MODEL_EXPORT Model::IntRelation operator<=(const Model::IntExpr&, const Model::IntExpr&);
    /// The relation that the first integer expression is below the second.
    GECODE_MODEL_EXPORT Model::IntRelation operator<(const Model::IntExpr&, const Model::IntExpr&);
    /// The relation that the first integer expression is at least the second.
    GECODE_MODEL_EXPORT Model::IntRelation operator>=(const Model::IntExpr&, const Model::IntExpr&);
    /// The relation that the first integer expression is above the second.
    GECODE_MODEL_EXPORT Model::IntRelation operator>(const Model::IntExpr&, const Model::IntExpr&);
    /// The relation that two IntRef identities are equal.
    GECODE_MODEL_EXPORT Model::IntRelation operator==(IntRef, IntRef);
    /// The relation that two IntRef identities differ.
    GECODE_MODEL_EXPORT Model::IntRelation operator!=(IntRef, IntRef);
    /// The relation that the first IntRef is at most the second.
    GECODE_MODEL_EXPORT Model::IntRelation operator<=(IntRef, IntRef);
    /// The relation that the first IntRef is below the second.
    GECODE_MODEL_EXPORT Model::IntRelation operator<(IntRef, IntRef);
    /// The relation that the first IntRef is at least the second.
    GECODE_MODEL_EXPORT Model::IntRelation operator>=(IntRef, IntRef);
    /// The relation that the first IntRef is above the second.
    GECODE_MODEL_EXPORT Model::IntRelation operator>(IntRef, IntRef);

    ///@{
    /// The relations ==, !=, <, <=, > and >= between a Boolean expression
    /// as_int() and an int or an integer expression.
#define GECODE_MODEL_BOOL_NUMERIC_DECL(OP)                                                                             \
    GECODE_MODEL_EXPORT Model::IntRelation operator OP(Model::BoolExpr, int);                                          \
    GECODE_MODEL_EXPORT Model::IntRelation operator OP(int, Model::BoolExpr);                                          \
    GECODE_MODEL_EXPORT Model::IntRelation operator OP(Model::BoolExpr, const Model::IntExpr&);                        \
    GECODE_MODEL_EXPORT Model::IntRelation operator OP(const Model::IntExpr&, Model::BoolExpr)
    GECODE_MODEL_BOOL_NUMERIC_DECL(==);
    GECODE_MODEL_BOOL_NUMERIC_DECL(!=);
    GECODE_MODEL_BOOL_NUMERIC_DECL(<);
    GECODE_MODEL_BOOL_NUMERIC_DECL(<=);
    GECODE_MODEL_BOOL_NUMERIC_DECL(>);
    GECODE_MODEL_BOOL_NUMERIC_DECL(>=);
#undef GECODE_MODEL_BOOL_NUMERIC_DECL
    ///@}

    /// Post an integer relation; either side may be a compound expression.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntRelation&);
    /// Post an integer relation with one propagation level for every part.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntRelation&, IntPropLevel);
    /// Post an integer relation reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntRelation&, Model::Reify, IntPropLevel ipl = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntRel
    /// @{

    /// Native x irt y on the IntRef/IntAux identities x and y.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntExpr& x, IntRelType irt, const Model::IntExpr& y,
                                 IntPropLevel ipl = IPL_DEF);
    /// Native x irt y reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntExpr& x, IntRelType irt, const Model::IntExpr& y, Model::Reify,
                                 IntPropLevel ipl = IPL_DEF);
    /// Native x irt c on the IntRef/IntAux identity x.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntExpr& x, IntRelType irt, int c, IntPropLevel ipl = IPL_DEF);
    /// Native x irt c reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntExpr& x, IntRelType irt, int c, Model::Reify,
                                 IntPropLevel ipl = IPL_DEF);
    /// Native x[i] irt c for every IntRef/IntAux identity x[i].
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntExprArgs& x, IntRelType irt, int c,
                                 IntPropLevel ipl = IPL_DEF);
    /// Native x[i] irt y for every IntRef/IntAux identity x[i].
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntExprArgs& x, IntRelType irt, const Model::IntExpr& y,
                                 IntPropLevel ipl = IPL_DEF);
    /// Native all-equal, not-all-equal, or order on IntRef/IntAux identities.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntExprArgs&, IntRelType, IntPropLevel ipl = IPL_DEF);
    /// Native positional equality, array disequality, or lexicographic order.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::IntExprArgs&, IntRelType, const Model::IntExprArgs&,
                                 IntPropLevel ipl = IPL_DEF);
    /// Native rel: consecutive positions of the open list \a x satisfy
    /// \a irt.
    GECODE_MODEL_EXPORT void rel(Model&, OpenIntRefList x, IntRelType irt, IntPropLevel ipl = IPL_DEF);
    /** Native x irt y on BoolRef/BoolAux identities. Post a composed Boolean
     * expression with rel(model, expression) instead.
     */
    GECODE_MODEL_EXPORT void rel(Model&, Model::BoolExpr, IntRelType, Model::BoolExpr, IntPropLevel ipl = IPL_DEF);
    /// Native x irt c on a BoolRef/BoolAux identity.
    GECODE_MODEL_EXPORT void rel(Model&, Model::BoolExpr, IntRelType, int, IntPropLevel ipl = IPL_DEF);
    /// Native x irt y on BoolRef/BoolAux identities, reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, Model::BoolExpr, IntRelType, Model::BoolExpr, Model::Reify,
                                 IntPropLevel ipl = IPL_DEF);
    /// Native x irt c on a BoolRef/BoolAux identity, reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, Model::BoolExpr, IntRelType, int, Model::Reify, IntPropLevel ipl = IPL_DEF);
    /** Native monotone order on BoolRef/BoolAux identities: IRT_LQ for an
     * increasing and IRT_GQ for a decreasing array. Other relations throw
     * Int::UnknownRelation.
     */
    GECODE_MODEL_EXPORT void rel(Model&, const Model::BoolExprArgs&, IntRelType, IntPropLevel ipl = IPL_DEF);
    /** Native lexicographic order on BoolRef/BoolAux identities: IRT_LT,
     * IRT_LQ, IRT_GR or IRT_GQ, or native array disequality: IRT_NQ, which
     * arrays of different sizes satisfy. Other relations throw
     * Int::UnknownRelation.
     */
    GECODE_MODEL_EXPORT void rel(Model&, const Model::BoolExprArgs&, IntRelType, const Model::BoolExprArgs&,
                                 IntPropLevel ipl = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntSched
    /// @{

    /** Order the tasks (s0, p0) and (s1, p1), each a start identity and a
     * duration, by the decision b: as native order, the first task comes
     * first when b is false.
     */
    GECODE_MODEL_EXPORT void order(Model&, Model::IntExpr, int, Model::IntExpr, int, Model::BoolExpr,
                                   IntPropLevel = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntRel
    /// @{

    /** Order the present entries: IRT_LQ for increasing and IRT_GQ for
     * decreasing. Other relations throw Int::UnknownRelation.
     */
    GECODE_MODEL_EXPORT void rel(Model&, const Model::OptionalIntExprArgs&, IntRelType, IntPropLevel ipl = IPL_DEF);
    /// Order the present Boolean entries, as for integer entries.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::OptionalBoolExprArgs&, IntRelType, IntPropLevel ipl = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntElement
    /// @{

    /// Native sorted: the second array is the first in increasing order.
    GECODE_MODEL_EXPORT void sorted(Model&, const Model::IntExprArgs&, const Model::IntExprArgs&,
                                    IntPropLevel = IPL_DEF);
    /** Native sorted with the permutation z: y is x in increasing order and
     * x[i] = y[z[i]]. The three arrays have equal sizes and hold IntRef/IntAux
     * identities, as natively.
     */
    GECODE_MODEL_EXPORT void sorted(Model&, const Model::IntExprArgs& x, const Model::IntExprArgs& y,
                                    const Model::IntExprArgs& z, IntPropLevel = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntRel
    /// @{

    /// Native z = (b ? x : y) over IntRef/IntAux identities.
    GECODE_MODEL_EXPORT void ite(Model&, const Model::BoolExpr& b, Model::IntExpr x, Model::IntExpr y, Model::IntExpr z,
                                 IntPropLevel = IPL_DEF);
    /// Native z = (b ? x : y) over BoolRef/BoolAux identities.
    GECODE_MODEL_EXPORT void ite(Model&, const Model::BoolExpr& b, const Model::BoolExpr& x, const Model::BoolExpr& y,
                                 const Model::BoolExpr& z, IntPropLevel = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntElement
    /// @{

    /** Post that \a permutation lists the positions of \a values, numbered
     * from \a offset, in nondecreasing order of value, ties in position order.
     */
    GECODE_MODEL_EXPORT void arg_sort(Model&, int offset, const Model::IntExprArgs& values,
                                      const Model::IntExprArgs& permutation, IntPropLevel = IPL_DEF);
    /// The arg_sort with positions numbered from 0.
    inline void
    arg_sort(Model& model, const Model::IntExprArgs& values, const Model::IntExprArgs& permutation,
             IntPropLevel ipl = IPL_DEF) {
        arg_sort(model, 0, values, permutation, ipl);
    }
    /** Post that \a result is \a values in nondecreasing order of \a keys,
     * ties in position order.
     */
    GECODE_MODEL_EXPORT void sort_by(Model&, const Model::IntExprArgs& values, const Model::IntExprArgs& keys,
                                     const Model::IntExprArgs& result, IntPropLevel = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntSched
    /// @{

    /// Bin packing as native bin_packing: item i, of weight \a weights[i], is
    /// in bin \a bins[i], and \a loads[j] is the weight in bin \a offset + j.
    GECODE_MODEL_EXPORT void bin_packing(Model&, const Model::IntExprArgs& loads, int offset,
                                         const Model::IntExprArgs& bins, const IntArgs& weights,
                                         IntPropLevel = IPL_DEF);
    /// Bin packing of the present items, with bins numbered from \a offset.
    GECODE_MODEL_EXPORT void bin_packing(Model&, const Model::IntExprArgs& loads, int offset,
                                         const Model::IntExprArgs& bins, const IntArgs& weights,
                                         const Model::BoolExprArgs& presences, IntPropLevel = IPL_DEF);
    /// Bin packing with bins numbered from 0.
    inline void
    bin_packing(Model& model, const Model::IntExprArgs& loads, const Model::IntExprArgs& bins, const IntArgs& weights,
                IntPropLevel ipl = IPL_DEF) {
        bin_packing(model, loads, 0, bins, weights, ipl);
    }
    /// Bin packing of the present items, with bins numbered from 0.
    inline void
    bin_packing(Model& model, const Model::IntExprArgs& loads, const Model::IntExprArgs& bins, const IntArgs& weights,
                const Model::BoolExprArgs& presences, IntPropLevel ipl = IPL_DEF) {
        bin_packing(model, loads, 0, bins, weights, presences, ipl);
    }
    /**
     * Native multidimensional bin packing with \a loads per bin, \a sizes per
     * item and \a capacities per dimension. Returns the conflicting items for
     * assign(), computed by each root on the domains it reaches here.
     */
    GECODE_MODEL_EXPORT ModelBinPackingConflicts bin_packing(Model&, int dimensions, const Model::IntExprArgs& loads,
                                                             const Model::IntExprArgs& bins, const IntArgs& sizes,
                                                             const IntArgs& capacities, IntPropLevel = IPL_DEF);
    /** Post that the \a counts are nonnegative, that \a total_weight is the
     * sum of \a weights[i] * \a counts[i] and \a total_profit the sum of
     * \a profits[i] * \a counts[i], and that both totals are nonnegative.
     */
    GECODE_MODEL_EXPORT void knapsack(Model&, const IntArgs& weights, const IntArgs& profits,
                                      const Model::IntExprArgs& counts, const Model::IntExpr& total_weight,
                                      const Model::IntExpr& total_profit, IntPropLevel = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntElement
    /// @{

    /** Array write (a, i, v, o): o equals a, except that position i, counted
     * from \a offset, holds v. With i outside a, o equals a.
     */
    GECODE_MODEL_EXPORT void write(Model&, int offset, const Model::IntExprArgs&, const Model::IntExpr&,
                                   const Model::IntExpr&, const Model::IntExprArgs&, IntPropLevel = IPL_DEF);
    /** Array writes (a, i, v, o): o equals a, except that each position i[k],
     * counted from \a offset, holds v[k]. Every position lies within a.
     */
    GECODE_MODEL_EXPORT void writes(Model&, int offset, const Model::IntExprArgs&, const Model::IntExprArgs&,
                                    const Model::IntExprArgs&, const Model::IntExprArgs&, IntPropLevel = IPL_DEF);
    /** Sequential array writes (a, i, v, o): o is a after writing v[k] at
     * position i[k], counted from \a offset, for each k in order, so a later
     * write to a position wins. Every position lies within a.
     */
    GECODE_MODEL_EXPORT void writes_seq(Model&, int offset, const Model::IntExprArgs&, const Model::IntExprArgs&,
                                        const Model::IntExprArgs&, const Model::IntExprArgs&, IntPropLevel = IPL_DEF);
    /// Array write with positions numbered from 0.
    inline void
    write(Model& model, const Model::IntExprArgs& a, const Model::IntExpr& i, const Model::IntExpr& v,
          const Model::IntExprArgs& o, IntPropLevel ipl = IPL_DEF) {
        write(model, 0, a, i, v, o, ipl);
    }
    /// Array writes with positions numbered from 0.
    inline void
    writes(Model& model, const Model::IntExprArgs& a, const Model::IntExprArgs& i, const Model::IntExprArgs& v,
           const Model::IntExprArgs& o, IntPropLevel ipl = IPL_DEF) {
        writes(model, 0, a, i, v, o, ipl);
    }
    /// Sequential array writes with positions numbered from 0.
    inline void
    writes_seq(Model& model, const Model::IntExprArgs& a, const Model::IntExprArgs& i, const Model::IntExprArgs& v,
               const Model::IntExprArgs& o, IntPropLevel ipl = IPL_DEF) {
        writes_seq(model, 0, a, i, v, o, ipl);
    }
    /// @}

    /// \addtogroup TaskModelModelIntSched
    /// @{

    /** Native no_overlap of the rectangles at (x[i], y[i]) with widths \a w
     * and heights \a h.
     */
    GECODE_MODEL_EXPORT void no_overlap(Model&, const Model::IntExprArgs& x, const IntArgs& w,
                                        const Model::IntExprArgs& y, const IntArgs& h, IntPropLevel = IPL_DEF);
    /// Native no_overlap of the present rectangles.
    GECODE_MODEL_EXPORT void no_overlap(Model&, const Model::IntExprArgs& x, const IntArgs& w,
                                        const Model::IntExprArgs& y, const IntArgs& h,
                                        const Model::BoolExprArgs& present, IntPropLevel = IPL_DEF);
    /// Native no_overlap of rectangles with variable widths and heights.
    GECODE_MODEL_EXPORT void no_overlap(Model&, const Model::IntExprArgs& x, const Model::IntExprArgs& w,
                                        const Model::IntExprArgs& y, const Model::IntExprArgs& h,
                                        IntPropLevel = IPL_DEF);
    /// Native no_overlap of present rectangles with variable sizes.
    GECODE_MODEL_EXPORT void no_overlap(Model&, const Model::IntExprArgs& x, const Model::IntExprArgs& w,
                                        const Model::IntExprArgs& y, const Model::IntExprArgs& h,
                                        const Model::BoolExprArgs& present, IntPropLevel = IPL_DEF);
    /// Optional rectangles with explicit ends \a xe and \a ye; like the
    /// native overload, x+w=xe and y+h=ye are not enforced.
    GECODE_MODEL_EXPORT void no_overlap(Model&, const Model::IntExprArgs& x, const Model::IntExprArgs& w,
                                        const Model::IntExprArgs& xe, const Model::IntExprArgs& y,
                                        const Model::IntExprArgs& h, const Model::IntExprArgs& ye,
                                        const Model::BoolExprArgs& present, IntPropLevel = IPL_DEF);
    /** As no_overlap, except that only rectangles with positive width and
     * height must not overlap.
     */
    GECODE_MODEL_EXPORT void diffn_nonstrict(Model&, const Model::IntExprArgs& x, const IntArgs& w,
                                             const Model::IntExprArgs& y, const IntArgs& h, IntPropLevel = IPL_DEF);
    /// The diffn_nonstrict of the present rectangles.
    GECODE_MODEL_EXPORT void diffn_nonstrict(Model&, const Model::IntExprArgs& x, const IntArgs& w,
                                             const Model::IntExprArgs& y, const IntArgs& h,
                                             const Model::BoolExprArgs& present, IntPropLevel = IPL_DEF);
    /// The diffn_nonstrict of rectangles with variable widths and heights.
    GECODE_MODEL_EXPORT void diffn_nonstrict(Model&, const Model::IntExprArgs& x, const Model::IntExprArgs& w,
                                             const Model::IntExprArgs& y, const Model::IntExprArgs& h,
                                             IntPropLevel = IPL_DEF);
    /// The diffn_nonstrict of present rectangles with variable sizes.
    GECODE_MODEL_EXPORT void diffn_nonstrict(Model&, const Model::IntExprArgs& x, const Model::IntExprArgs& w,
                                             const Model::IntExprArgs& y, const Model::IntExprArgs& h,
                                             const Model::BoolExprArgs& present, IntPropLevel = IPL_DEF);
    /// Native unary: the tasks with \a starts and \a durations do not overlap.
    GECODE_MODEL_EXPORT void unary(Model&, const Model::IntExprArgs& starts, const IntArgs& durations,
                                   IntPropLevel = IPL_DEF);
    /// Native unary over the present tasks.
    GECODE_MODEL_EXPORT void unary(Model&, const Model::IntExprArgs& starts, const IntArgs& durations,
                                   const Model::BoolExprArgs& present, IntPropLevel = IPL_DEF);
    /**
     * \name Scheduling typed tasks
     *
     * Native unary and cumulative with task types: \a types[i] says how
     * \a flex[i] and \a fix[i] relate, as TaskType does.
     */
    ///@{
    /// Typed tasks on a unary resource.
    GECODE_MODEL_EXPORT void unary(Model&, const TaskTypeArgs& types, const Model::IntExprArgs& flex,
                                   const IntArgs& fix, IntPropLevel = IPL_DEF);
    /// Optional typed tasks on a unary resource.
    GECODE_MODEL_EXPORT void unary(Model&, const TaskTypeArgs& types, const Model::IntExprArgs& flex,
                                   const IntArgs& fix, const Model::BoolExprArgs& present, IntPropLevel = IPL_DEF);
    /// Typed tasks with \a resources on a resource of \a capacity.
    GECODE_MODEL_EXPORT void cumulative(Model&, const Model::IntExpr& capacity, const TaskTypeArgs& types,
                                        const Model::IntExprArgs& flex, const IntArgs& fix, const IntArgs& resources,
                                        IntPropLevel = IPL_DEF);
    /// Optional typed tasks with \a resources on a resource of \a capacity.
    GECODE_MODEL_EXPORT void cumulative(Model&, const Model::IntExpr& capacity, const TaskTypeArgs& types,
                                        const Model::IntExprArgs& flex, const IntArgs& fix, const IntArgs& resources,
                                        const Model::BoolExprArgs& present, IntPropLevel = IPL_DEF);
    ///@}
    /**
     * \name Cumulative scheduling
     *
     * Arguments follow native cumulative and cumulatives, with presences
     * last; \a at_most says whether machine usage is at most its capacity.
     */
    ///@{
    /// Tasks with variable durations and \a resources. As in cumulatives, a
    /// task of duration 0 uses no capacity.
    GECODE_MODEL_EXPORT void cumulative(Model&, const Model::IntExpr& capacity, const Model::IntExprArgs& starts,
                                        const Model::IntExprArgs& durations, const Model::IntExprArgs& resources,
                                        IntPropLevel = IPL_DEF);
    /// Tasks with constant durations and \a resources.
    GECODE_MODEL_EXPORT void cumulative(Model&, const Model::IntExpr& capacity, const Model::IntExprArgs& starts,
                                        const IntArgs& durations, const IntArgs& resources, IntPropLevel = IPL_DEF);
    /// Optional tasks with constant durations and \a resources.
    GECODE_MODEL_EXPORT void cumulative(Model&, const Model::IntExpr& capacity, const Model::IntExprArgs& starts,
                                        const IntArgs& durations, const IntArgs& resources,
                                        const Model::BoolExprArgs& present, IntPropLevel = IPL_DEF);
    /// Tasks with variable durations and \a resources on \a machines.
    GECODE_MODEL_EXPORT void cumulatives(Model&, const Model::IntExprArgs& machines, const Model::IntExprArgs& starts,
                                         const Model::IntExprArgs& durations, const Model::IntExprArgs& resources,
                                         const IntArgs& capacities, bool at_most, IntPropLevel = IPL_DEF);
    /// Optional tasks with variable durations and \a resources on
    /// \a machines.
    GECODE_MODEL_EXPORT void cumulatives(Model&, const Model::IntExprArgs& machines, const Model::IntExprArgs& starts,
                                         const Model::IntExprArgs& durations, const Model::IntExprArgs& resources,
                                         const IntArgs& capacities, bool at_most, const Model::BoolExprArgs& present,
                                         IntPropLevel = IPL_DEF);
    /// Tasks with constant durations and \a resources on constant
    /// \a machines.
    GECODE_MODEL_EXPORT void cumulatives(Model&, const IntArgs& machines, const Model::IntExprArgs& starts,
                                         const IntArgs& durations, const IntArgs& resources, const IntArgs& capacities,
                                         bool at_most, IntPropLevel = IPL_DEF);
    ///@}
    /**
     * \name Scheduling with explicit end variables
     *
     * Native unary, cumulative and cumulatives with ends; like them, start
     * plus duration equals end is not enforced.
     */
    ///@{
    /// Tasks on a unary resource.
    GECODE_MODEL_EXPORT void unary(Model&, const Model::IntExprArgs& starts, const Model::IntExprArgs& durations,
                                   const Model::IntExprArgs& ends, IntPropLevel = IPL_DEF);
    /// Optional tasks on a unary resource.
    GECODE_MODEL_EXPORT void unary(Model&, const Model::IntExprArgs& starts, const Model::IntExprArgs& durations,
                                   const Model::IntExprArgs& ends, const Model::BoolExprArgs& present,
                                   IntPropLevel = IPL_DEF);
    /// Tasks with \a resources on a resource of \a capacity.
    GECODE_MODEL_EXPORT void cumulative(Model&, const Model::IntExpr& capacity, const Model::IntExprArgs& starts,
                                        const Model::IntExprArgs& durations, const Model::IntExprArgs& ends,
                                        const IntArgs& resources, IntPropLevel = IPL_DEF);
    /// Optional tasks with \a resources on a resource of \a capacity.
    GECODE_MODEL_EXPORT void cumulative(Model&, const Model::IntExpr& capacity, const Model::IntExprArgs& starts,
                                        const Model::IntExprArgs& durations, const Model::IntExprArgs& ends,
                                        const IntArgs& resources, const Model::BoolExprArgs& present,
                                        IntPropLevel = IPL_DEF);
    /**
     * Tasks with \a resources on \a machines, with one capacity per machine
     * in \a capacities and \a at_most as for cumulatives.
     */
    GECODE_MODEL_EXPORT void cumulatives(Model&, const Model::IntExprArgs& machines, const Model::IntExprArgs& starts,
                                         const Model::IntExprArgs& durations, const Model::IntExprArgs& ends,
                                         const Model::IntExprArgs& resources, const IntArgs& capacities, bool at_most,
                                         IntPropLevel = IPL_DEF);
    ///@}
    /// Post that the optional \a master spans the present \a children and is
    /// present exactly when one of them is; absent, its duration is zero.
    GECODE_MODEL_EXPORT void span(Model&, const Model::OptionalIntExpr& master, const Model::IntExpr& duration,
                                  const Model::OptionalIntExprArgs& children, const Model::IntExprArgs& durations,
                                  IntPropLevel = IPL_DEF);
    /// Post that the optional \a master coincides with its one present child,
    /// if any; absent, its duration is zero.
    GECODE_MODEL_EXPORT void alternative(Model&, const Model::OptionalIntExpr& master, const Model::IntExpr& duration,
                                         const Model::OptionalIntExprArgs& children,
                                         const Model::IntExprArgs& durations, IntPropLevel = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntLinear
    /// @{

    /**
     * Post the integer linear sum(a[i] * x[i]) irt c. Each term x[i] is an
     * identity or an affine expression. An IntExpr right-hand side must be an
     * IntRef or IntAux identity; use an int for a constant one.
     */
    GECODE_MODEL_EXPORT void linear(Model&, const IntArgs&, const Model::IntExprArgs&, IntRelType, int,
                                    IntPropLevel ipl = IPL_DEF);
    /// Post sum(a[i] * x[i]) irt c, reified by the control.
    GECODE_MODEL_EXPORT void linear(Model&, const IntArgs&, const Model::IntExprArgs&, IntRelType, int, Model::Reify,
                                    IntPropLevel ipl = IPL_DEF);
    /// Post sum(a[i] * x[i]) irt y.
    GECODE_MODEL_EXPORT void linear(Model&, const IntArgs&, const Model::IntExprArgs&, IntRelType, Model::IntExpr,
                                    IntPropLevel ipl = IPL_DEF);
    /// Post sum(a[i] * x[i]) irt y, reified by the control.
    GECODE_MODEL_EXPORT void linear(Model&, const IntArgs&, const Model::IntExprArgs&, IntRelType, Model::IntExpr,
                                    Model::Reify, IntPropLevel ipl = IPL_DEF);
    /// Post sum(x[i]) irt c.
    GECODE_MODEL_EXPORT void linear(Model&, const Model::IntExprArgs&, IntRelType, int, IntPropLevel ipl = IPL_DEF);
    /// Post sum(x[i]) irt c, reified by the control.
    GECODE_MODEL_EXPORT void linear(Model&, const Model::IntExprArgs&, IntRelType, int, Model::Reify,
                                    IntPropLevel ipl = IPL_DEF);
    /// Post sum(x[i]) irt y.
    GECODE_MODEL_EXPORT void linear(Model&, const Model::IntExprArgs&, IntRelType, Model::IntExpr,
                                    IntPropLevel ipl = IPL_DEF);
    /// Post sum(x[i]) irt y, reified by the control.
    GECODE_MODEL_EXPORT void linear(Model&, const Model::IntExprArgs&, IntRelType, Model::IntExpr, Model::Reify,
                                    IntPropLevel ipl = IPL_DEF);
    /**
     * Post the Boolean linear sum(a[i] * x[i]) irt c over BoolRef/BoolAux
     * identities x[i]. An IntExpr right-hand side must be an IntRef or IntAux
     * identity; use an int for a constant one.
     */
    GECODE_MODEL_EXPORT void linear(Model&, const IntArgs&, const Model::BoolExprArgs&, IntRelType, int,
                                    IntPropLevel ipl = IPL_DEF);
    /// Post sum(a[i] * x[i]) irt c, reified by the control.
    GECODE_MODEL_EXPORT void linear(Model&, const IntArgs&, const Model::BoolExprArgs&, IntRelType, int, Model::Reify,
                                    IntPropLevel ipl = IPL_DEF);
    /// Post sum(a[i] * x[i]) irt y.
    GECODE_MODEL_EXPORT void linear(Model&, const IntArgs&, const Model::BoolExprArgs&, IntRelType, Model::IntExpr,
                                    IntPropLevel ipl = IPL_DEF);
    /// Post sum(a[i] * x[i]) irt y, reified by the control.
    GECODE_MODEL_EXPORT void linear(Model&, const IntArgs&, const Model::BoolExprArgs&, IntRelType, Model::IntExpr,
                                    Model::Reify, IntPropLevel ipl = IPL_DEF);
    /// Post sum(x[i]) irt c.
    GECODE_MODEL_EXPORT void linear(Model&, const Model::BoolExprArgs&, IntRelType, int, IntPropLevel ipl = IPL_DEF);
    /// Post sum(x[i]) irt c, reified by the control.
    GECODE_MODEL_EXPORT void linear(Model&, const Model::BoolExprArgs&, IntRelType, int, Model::Reify,
                                    IntPropLevel ipl = IPL_DEF);
    /// Post sum(x[i]) irt y.
    GECODE_MODEL_EXPORT void linear(Model&, const Model::BoolExprArgs&, IntRelType, Model::IntExpr,
                                    IntPropLevel ipl = IPL_DEF);
    /// Post sum(x[i]) irt y, reified by the control.
    GECODE_MODEL_EXPORT void linear(Model&, const Model::BoolExprArgs&, IntRelType, Model::IntExpr, Model::Reify,
                                    IntPropLevel ipl = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntCount
    /// @{

    /// All-different over x + constant terms of IntRef/IntAux identities.
    GECODE_MODEL_EXPORT void distinct(Model&, const Model::IntExprArgs&, IntPropLevel ipl = IPL_DEF);
    /// Native all-different over x[i] + n[i] on IntRef/IntAux identities.
    GECODE_MODEL_EXPORT void distinct(Model&, const IntArgs& n, const Model::IntExprArgs& x,
                                      IntPropLevel ipl = IPL_DEF);
    /// All present entries are pairwise different. As in native distinct,
    /// creating a root throws Int::OutOfLimits when no spare values fit.
    GECODE_MODEL_EXPORT void distinct(Model&, const Model::OptionalIntExprArgs&, IntPropLevel ipl = IPL_DEF);
    /// Native all-different over the positions of the open list \a x.
    GECODE_MODEL_EXPORT void distinct(Model&, OpenIntRefList x, IntPropLevel ipl = IPL_DEF);
    /**
     * Post that every two entries differ unless they take a value in
     * \a excepted. A variable listed twice must thus take an excepted value.
     * As in native distinct, creating a root throws Int::OutOfLimits when no
     * spare values fit.
     */
    GECODE_MODEL_EXPORT void distinct(Model&, const Model::IntExprArgs& x, const IntSet& excepted,
                                      IntPropLevel ipl = IPL_DEF);
    /** \name Native distance constraints
     *
     * Positions are IntRef/IntAux identities.
     */
    ///@{
    /** Post |x[i] - x[j]| >= p for all i != j, and p >= 0. The separation
     * p is an IntRef/IntAux identity or an int.
     */
    GECODE_MODEL_EXPORT void inter_distance(Model&, const Model::IntExprArgs& x, const Model::IntExpr& p,
                                            IntPropLevel ipl = IPL_DEF);
    /** Post z = min over i < j of d(x[i],x[j]), where x holds site indexes
     * of d, using the native organization \a kind. Throws
     * Int::TooFewArguments for fewer than two positions.
     */
    GECODE_MODEL_EXPORT void minimum_distance(Model&, const Model::IntExprArgs& x, const Model::IntExpr& z,
                                              const IntDistance& d, IntPropLevel ipl = IPL_DEF,
                                              MinDistancePropKind kind = MDP_SINGLE);
    /** The minimum_distance that also requires d(x[i],x[j]) >= r[i*n+j],
     * where r is a row-major, symmetric, nonnegative n by n matrix with a
     * zero diagonal and n = x.size().
     */
    GECODE_MODEL_EXPORT void minimum_distance(Model&, const Model::IntExprArgs& x, const Model::IntExpr& z,
                                              const IntDistance& d, const IntArgs& r, IntPropLevel ipl = IPL_DEF,
                                              MinDistancePropKind kind = MDP_SINGLE);
    ///@}
    /// Native number of distinct values in x, related to y by the relation.
    GECODE_MODEL_EXPORT void nvalues(Model&, const Model::IntExprArgs& x, IntRelType, Model::IntExpr y,
                                     IntPropLevel ipl = IPL_DEF);
    /** Native count of the entries of x equal to value, related to result.
     * The value and the result are each an IntRef/IntAux identity or an int.
     */
    GECODE_MODEL_EXPORT void count(Model&, const Model::IntExprArgs& x, const Model::IntExpr& value, IntRelType,
                                   const Model::IntExpr& result, IntPropLevel = IPL_DEF);
    /// The count of the entries of x equal to value, reified by the control.
    GECODE_MODEL_EXPORT void count(Model&, const Model::IntExprArgs& x, const Model::IntExpr& value, IntRelType,
                                   const Model::IntExpr& result, Model::Reify, IntPropLevel = IPL_DEF);
    /** Native count of the entries of x that take a value in y. The result
     * is an IntRef/IntAux identity or an int.
     */
    GECODE_MODEL_EXPORT void count(Model&, const Model::IntExprArgs& x, const IntSet& y, IntRelType,
                                   const Model::IntExpr& result, IntPropLevel = IPL_DEF);
    /** The number of positions i with x[i] = y[i], related to result as
     * native count does. The result is an IntRef/IntAux identity or an int.
     * Throws Int::ArgumentSizeMismatch when x and y differ in size.
     */
    GECODE_MODEL_EXPORT void count(Model&, const Model::IntExprArgs& x, const IntArgs& y, IntRelType,
                                   const Model::IntExpr& result, IntPropLevel = IPL_DEF);
    /** Native count with one cardinality set per value: the number of
     * entries equal to j lies in the j-th set, and every entry takes a value
     * from 0 to the number of sets minus one.
     */
    GECODE_MODEL_EXPORT void count(Model&, const Model::IntExprArgs& x, const IntSetArgs&, IntPropLevel = IPL_DEF);
    /** Native global cardinality: v[i] occurs c[i] times in x, and x takes
     * no value outside v. The cardinalities of a value repeated in v are
     * equal. Throws Int::ArgumentSizeMismatch when c and v differ in size.
     */
    GECODE_MODEL_EXPORT void count(Model&, const Model::IntExprArgs& x, const Model::IntExprArgs& c, const IntArgs& v,
                                   IntPropLevel = IPL_DEF);
    /** Native global cardinality: the number of occurrences of v[i] in x
     * lies in c[i], and x takes no value outside v. Throws
     * Int::ArgumentSizeMismatch when c and v differ in size.
     */
    GECODE_MODEL_EXPORT void count(Model&, const Model::IntExprArgs& x, const IntSetArgs& c, const IntArgs& v,
                                   IntPropLevel = IPL_DEF);
    /** Count over the present entries. The value and the result are
     * IntRef/IntAux identities.
     */
    GECODE_MODEL_EXPORT void count(Model&, const Model::OptionalIntExprArgs&, const Model::IntExpr& value, IntRelType,
                                   const Model::IntExpr& result, IntPropLevel = IPL_DEF);
    /// The count of the present entries that take a value in the set; the
    /// result is an IntRef/IntAux identity.
    GECODE_MODEL_EXPORT void count(Model&, const Model::OptionalIntExprArgs&, const IntSet&, IntRelType,
                                   const Model::IntExpr& result, IntPropLevel = IPL_DEF);
    /// Global cardinality over the present entries, as for an IntExprArgs.
    GECODE_MODEL_EXPORT void count(Model&, const Model::OptionalIntExprArgs& x, const Model::IntExprArgs& c,
                                   const IntArgs& v, IntPropLevel = IPL_DEF);
    /// Global cardinality over the present entries, as for an IntExprArgs.
    GECODE_MODEL_EXPORT void count(Model&, const Model::OptionalIntExprArgs& x, const IntSetArgs& c, const IntArgs& v,
                                   IntPropLevel = IPL_DEF);
    /** Native sequence(x, s, q, l, u): every q consecutive entries of x hold
     * between l and u values in s.
     */
    GECODE_MODEL_EXPORT void sequence(Model&, const Model::IntExprArgs&, const IntSet&, int, int, int,
                                      IntPropLevel = IPL_DEF);
    /// Native sequence over BoolRef/BoolAux identities.
    GECODE_MODEL_EXPORT void sequence(Model&, const Model::BoolExprArgs&, const IntSet&, int, int, int,
                                      IntPropLevel = IPL_DEF);
    /// The sequence over the present entries; an absent entry is not in s.
    GECODE_MODEL_EXPORT void sequence(Model&, const Model::OptionalIntExprArgs&, const IntSet&, int, int, int,
                                      IntPropLevel = IPL_DEF);
    /// Native sequence: every complete window of size \a q of the open list
    /// \a x holds between \a l and \a u values in \a s.
    GECODE_MODEL_EXPORT void sequence(Model&, OpenIntRefList x, const IntSet& s, int q, int l, int u,
                                      IntPropLevel ipl = IPL_DEF);
    /// Native sliding_sum: every complete window of size \a q of the open
    /// list \a x sums to between \a l and \a u.
    GECODE_MODEL_EXPORT void sliding_sum(Model&, OpenIntRefList x, int q, int l, int u, IntPropLevel ipl = IPL_DEF);
    /// Native precede(x, s, t): if t occurs in x, s occurs before it.
    GECODE_MODEL_EXPORT void precede(Model&, const Model::IntExprArgs&, int, int, IntPropLevel = IPL_DEF);
    /// Native precede: each value c[i] precedes c[i + 1] in x.
    GECODE_MODEL_EXPORT void precede(Model&, const Model::IntExprArgs&, const IntArgs&, IntPropLevel = IPL_DEF);
    /// The precede of s before t over the present entries.
    GECODE_MODEL_EXPORT void precede(Model&, const Model::OptionalIntExprArgs&, int, int, IntPropLevel = IPL_DEF);
    /// The precede of the chain c over the present entries.
    GECODE_MODEL_EXPORT void precede(Model&, const Model::OptionalIntExprArgs&, const IntArgs&, IntPropLevel = IPL_DEF);
    /// Native precede: if \a t occurs in the open list \a x, \a s occurs
    /// before it.
    GECODE_MODEL_EXPORT void precede(Model&, OpenIntRefList x, int s, int t, IntPropLevel ipl = IPL_DEF);
    /// Native precede: each value c[i] precedes c[i + 1] in the open list
    /// \a x.
    GECODE_MODEL_EXPORT void precede(Model&, OpenIntRefList x, const IntArgs& c, IntPropLevel ipl = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntGraph
    /// @{

    /// Native circuit over successors numbered from \a offset.
    GECODE_MODEL_EXPORT void circuit(Model&, int offset, const Model::IntExprArgs&, IntPropLevel = IPL_DEF);
    /// Circuit through the present nodes, numbered from \a offset.
    GECODE_MODEL_EXPORT void circuit(Model&, int offset, const Model::OptionalIntExprArgs&, IntPropLevel = IPL_DEF);
    /// Subcircuit over successors numbered from \a offset.
    GECODE_MODEL_EXPORT void subcircuit(Model&, int offset, const Model::IntExprArgs&, IntPropLevel = IPL_DEF);
    /// Subcircuit through the present nodes, numbered from \a offset.
    GECODE_MODEL_EXPORT void subcircuit(Model&, int offset, const Model::OptionalIntExprArgs&, IntPropLevel = IPL_DEF);
    /// Native circuit over successors numbered from 0.
    inline void
    circuit(Model& model, const Model::IntExprArgs& x, IntPropLevel ipl = IPL_DEF) {
        circuit(model, 0, x, ipl);
    }
    /// Circuit through the present nodes, numbered from 0.
    inline void
    circuit(Model& model, const Model::OptionalIntExprArgs& x, IntPropLevel ipl = IPL_DEF) {
        circuit(model, 0, x, ipl);
    }
    /// Subcircuit over successors numbered from 0.
    inline void
    subcircuit(Model& model, const Model::IntExprArgs& x, IntPropLevel ipl = IPL_DEF) {
        subcircuit(model, 0, x, ipl);
    }
    /// Subcircuit through the present nodes, numbered from 0.
    inline void
    subcircuit(Model& model, const Model::OptionalIntExprArgs& x, IntPropLevel ipl = IPL_DEF) {
        subcircuit(model, 0, x, ipl);
    }
    /** Native circuit with cost matrix \a costs, where costs[i*n+j] is the
     * cost of the edge from i to j, and total cost \a total.
     */
    GECODE_MODEL_EXPORT void circuit(Model&, const IntArgs& costs, int offset, const Model::IntExprArgs& successors,
                                     Model::IntExpr total, IntPropLevel = IPL_DEF);
    /// Native circuit that also relates each edge cost variable.
    GECODE_MODEL_EXPORT void circuit(Model&, const IntArgs& costs, int offset, const Model::IntExprArgs& successors,
                                     const Model::IntExprArgs& edge_costs, Model::IntExpr total,
                                     IntPropLevel = IPL_DEF);
    /// Native circuit with costs over successors numbered from 0.
    inline void
    circuit(Model& model, const IntArgs& costs, const Model::IntExprArgs& successors, Model::IntExpr total,
            IntPropLevel ipl = IPL_DEF) {
        circuit(model, costs, 0, successors, std::move(total), ipl);
    }
    /// Native circuit with edge costs over successors numbered from 0.
    inline void
    circuit(Model& model, const IntArgs& costs, const Model::IntExprArgs& successors,
            const Model::IntExprArgs& edge_costs, Model::IntExpr total, IntPropLevel ipl = IPL_DEF) {
        circuit(model, costs, 0, successors, edge_costs, std::move(total), ipl);
    }
    /**
     * Native Hamiltonian path over successors numbered from \a offset. It
     * starts at node \a start, and the successor of its last node \a end is
     * the number of nodes plus \a offset.
     */
    GECODE_MODEL_EXPORT void path(Model&, int offset, const Model::IntExprArgs& successors, const Model::IntExpr& start,
                                  const Model::IntExpr& end, IntPropLevel = IPL_DEF);
    /// Native Hamiltonian path over successors numbered from 0.
    inline void
    path(Model& model, const Model::IntExprArgs& successors, const Model::IntExpr& start, const Model::IntExpr& end,
         IntPropLevel ipl = IPL_DEF) {
        path(model, 0, successors, start, end, ipl);
    }
    /// Native Hamiltonian path with cost matrix \a costs and path cost \a total.
    GECODE_MODEL_EXPORT void path(Model&, const IntArgs& costs, int offset, const Model::IntExprArgs& successors,
                                  const Model::IntExpr& start, const Model::IntExpr& end, Model::IntExpr total,
                                  IntPropLevel = IPL_DEF);
    /// Native Hamiltonian path that also relates each edge cost variable.
    GECODE_MODEL_EXPORT void path(Model&, const IntArgs& costs, int offset, const Model::IntExprArgs& successors,
                                  const Model::IntExpr& start, const Model::IntExpr& end,
                                  const Model::IntExprArgs& edge_costs, Model::IntExpr total, IntPropLevel = IPL_DEF);
    /// Native Hamiltonian path with costs over successors numbered from 0.
    inline void
    path(Model& model, const IntArgs& costs, const Model::IntExprArgs& successors, const Model::IntExpr& start,
         const Model::IntExpr& end, Model::IntExpr total, IntPropLevel ipl = IPL_DEF) {
        path(model, costs, 0, successors, start, end, std::move(total), ipl);
    }
    /// Native Hamiltonian path with edge costs over successors numbered from 0.
    inline void
    path(Model& model, const IntArgs& costs, const Model::IntExprArgs& successors, const Model::IntExpr& start,
         const Model::IntExpr& end, const Model::IntExprArgs& edge_costs, Model::IntExpr total,
         IntPropLevel ipl = IPL_DEF) {
        path(model, costs, 0, successors, start, end, edge_costs, std::move(total), ipl);
    }
    /** Post that every selected node is reachable from \a root along selected
     * arcs. In this and the following graph constraints nodes are numbered
     * from 0, and arc or edge i joins from[i] to to[i].
     */
    GECODE_MODEL_EXPORT void dreachable(Model&, const IntArgs& from, const IntArgs& to, const Model::IntExpr& root,
                                        const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges,
                                        IntPropLevel = IPL_DEF);
    /// Post that every selected node is reachable from \a root along selected edges.
    GECODE_MODEL_EXPORT void reachable(Model&, const IntArgs& from, const IntArgs& to, const Model::IntExpr& root,
                                       const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges,
                                       IntPropLevel = IPL_DEF);
    /// Post that the selected nodes and arcs form a tree directed away from \a root.
    GECODE_MODEL_EXPORT void dtree(Model&, const IntArgs& from, const IntArgs& to, const Model::IntExpr& root,
                                   const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges,
                                   IntPropLevel = IPL_DEF);
    /// Post that the selected nodes and edges form a tree containing \a root.
    GECODE_MODEL_EXPORT void tree(Model&, const IntArgs& from, const IntArgs& to, const Model::IntExpr& root,
                                  const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges,
                                  IntPropLevel = IPL_DEF);
    /** Post that the selected arcs form a tree over all \a nodes directed away
     * from \a root, of total weight \a weight.
     */
    GECODE_MODEL_EXPORT void d_weighted_spanning_tree(Model&, unsigned nodes, const IntArgs& from, const IntArgs& to,
                                                      const IntArgs& weights, const Model::IntExpr& root,
                                                      const Model::BoolExprArgs& edges, const Model::IntExpr& weight,
                                                      IntPropLevel = IPL_DEF);
    /// Post that the selected edges form a spanning tree over all \a nodes, of
    /// total weight \a weight.
    GECODE_MODEL_EXPORT void weighted_spanning_tree(Model&, unsigned nodes, const IntArgs& from, const IntArgs& to,
                                                    const IntArgs& weights, const Model::BoolExprArgs& edges,
                                                    const Model::IntExpr& weight, IntPropLevel = IPL_DEF);
    /// Post that the selected nodes and arcs form a path from \a source to \a sink.
    GECODE_MODEL_EXPORT void dpath(Model&, const IntArgs& from, const IntArgs& to, const Model::IntExpr& source,
                                   const Model::IntExpr& sink, const Model::BoolExprArgs& nodes,
                                   const Model::BoolExprArgs& edges, IntPropLevel = IPL_DEF);
    /// Post that the selected nodes and edges form a path from \a source to \a sink.
    GECODE_MODEL_EXPORT void graph_path(Model&, const IntArgs& from, const IntArgs& to, const Model::IntExpr& source,
                                        const Model::IntExpr& sink, const Model::BoolExprArgs& nodes,
                                        const Model::BoolExprArgs& edges, IntPropLevel = IPL_DEF);
    /// The dpath whose selected arcs have total weight \a cost.
    GECODE_MODEL_EXPORT void bounded_dpath(Model&, const IntArgs& from, const IntArgs& to, const IntArgs& weights,
                                           const Model::IntExpr& source, const Model::IntExpr& sink,
                                           const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges,
                                           const Model::IntExpr& cost, IntPropLevel = IPL_DEF);
    /// The graph_path whose selected edges have total weight \a cost.
    GECODE_MODEL_EXPORT void bounded_path(Model&, const IntArgs& from, const IntArgs& to, const IntArgs& weights,
                                          const Model::IntExpr& source, const Model::IntExpr& sink,
                                          const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges,
                                          const Model::IntExpr& cost, IntPropLevel = IPL_DEF);
    /** Post that the selected nodes and arcs form a tree directed away from
     * \a root, of total weight \a cost.
     */
    GECODE_MODEL_EXPORT void dsteiner(Model&, const IntArgs& from, const IntArgs& to, const IntArgs& weights,
                                      const Model::IntExpr& root, const Model::BoolExprArgs& nodes,
                                      const Model::BoolExprArgs& edges, const Model::IntExpr& cost,
                                      IntPropLevel = IPL_DEF);
    /// Post that the selected nodes and edges form a tree of total weight \a cost.
    GECODE_MODEL_EXPORT void steiner(Model&, const IntArgs& from, const IntArgs& to, const IntArgs& weights,
                                     const Model::BoolExprArgs& nodes, const Model::BoolExprArgs& edges,
                                     const Model::IntExpr& cost, IntPropLevel = IPL_DEF);
    /**
     * Post MiniZinc network_flow: arc i carries \a flow[i] from \a from[i] to
     * \a to[i], and node k, numbered from 1, has net outflow \a balance[k-1].
     * \exception ModelOutOfRange if an arc endpoint is not a node.
     */
    GECODE_MODEL_EXPORT void network_flow(Model&, const IntArgs& from, const IntArgs& to, const IntArgs& balance,
                                          const Model::IntExprArgs& flow, IntPropLevel ipl = IPL_DEF);
    /// Post network_flow() and \a total_cost = sum(\a weight[i] * \a flow[i]).
    GECODE_MODEL_EXPORT void network_flow_cost(Model&, const IntArgs& from, const IntArgs& to, const IntArgs& balance,
                                               const IntArgs& weight, const Model::IntExprArgs& flow,
                                               const Model::IntExpr& total_cost, IntPropLevel ipl = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntRel
    /// @{

    /** Native clause: the operation applied to the \a positive and the negated
     * \a negative BoolRef/BoolAux identities equals \a value.
     */
    GECODE_MODEL_EXPORT void clause(Model&, BoolOpType, const Model::BoolExprArgs& positive,
                                    const Model::BoolExprArgs& negative, int value, IntPropLevel ipl = IPL_DEF);
    /// Native x op y = z on BoolRef/BoolAux identities.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::BoolExpr&, BoolOpType, const Model::BoolExpr&,
                                 const Model::BoolExpr&, IntPropLevel ipl = IPL_DEF);
    /// Native x op y = n on BoolRef/BoolAux identities.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::BoolExpr&, BoolOpType, const Model::BoolExpr&, int,
                                 IntPropLevel ipl = IPL_DEF);
    /** Combine BoolRef/BoolAux identities with AND, OR or XOR into a result.
     * Other operations throw Int::UnknownOperation.
     */
    GECODE_MODEL_EXPORT void rel(Model&, BoolOpType, const Model::BoolExprArgs&, const Model::BoolExpr&,
                                 IntPropLevel ipl = IPL_DEF);
    /// Combine BoolRef/BoolAux identities with AND, OR or XOR into 0 or 1.
    GECODE_MODEL_EXPORT void rel(Model&, BoolOpType, const Model::BoolExprArgs&, int, IntPropLevel ipl = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntElement
    /// @{

    /// Native channel: a Boolean and an integer identity are equal.
    GECODE_MODEL_EXPORT void channel(Model&, Model::BoolExpr, const Model::IntExpr&, IntPropLevel ipl = IPL_DEF);
    /// Native channel: x[i] = j exactly when y[j] = i.
    GECODE_MODEL_EXPORT void channel(Model&, const Model::IntExprArgs&, const Model::IntExprArgs&,
                                     IntPropLevel ipl = IPL_DEF);
    /// Native channel with offsets: x[i] - xoff = j exactly when y[j] - yoff = i.
    GECODE_MODEL_EXPORT void channel(Model&, const Model::IntExprArgs&, int, const Model::IntExprArgs&, int,
                                     IntPropLevel ipl = IPL_DEF);
    /// Native channel: x[i] holds exactly when y = i + \a offset.
    GECODE_MODEL_EXPORT void channel(Model&, const Model::BoolExprArgs&, const Model::IntExpr&, int offset = 0,
                                     IntPropLevel ipl = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntExt
    /// @{

    /** Native extensional: x is accepted by the automaton, which may be an
     * NFA from DFA::nfa; its nondeterministic transitions are kept and
     * lowered unchanged.
     */
    GECODE_MODEL_EXPORT void extensional(Model&, const Model::IntExprArgs&, const DFA&, IntPropLevel ipl = IPL_DEF);
    /// Native extensional on Boolean identities; the automaton may be an NFA
    /// from DFA::nfa.
    GECODE_MODEL_EXPORT void extensional(Model&, const Model::BoolExprArgs&, const DFA&, IntPropLevel ipl = IPL_DEF);
    /// Native extensional: the positions of the open list \a x form a word
    /// that the automaton accepts.
    GECODE_MODEL_EXPORT void extensional(Model&, OpenIntRefList x, const DFA&, IntPropLevel ipl = IPL_DEF);
    /// Native extensional over the positions of the open Boolean list \a x.
    GECODE_MODEL_EXPORT void extensional(Model&, OpenBoolRefList x, const DFA&, IntPropLevel ipl = IPL_DEF);
    /**
     * Post that x is accepted by the automaton with states and symbols from
     * 1, whose row-major \a transitions hold the target or 0, and that
     * \a total_cost sums the \a costs of the transitions taken.
     */
    GECODE_MODEL_EXPORT void cost_regular(Model&, const Model::IntExprArgs&, int states, int symbols,
                                          const IntArgs& transitions, int initial, const IntSet& finals,
                                          const IntArgs& costs, const Model::IntExpr& total_cost,
                                          IntPropLevel ipl = IPL_DEF);
    /** Native extensional: x is a tuple of the set. Like every extensional
     * below, roots post the representation the set was finalized with.
     */
    GECODE_MODEL_EXPORT void extensional(Model&, const Model::IntExprArgs&, const TupleSet&, IntPropLevel = IPL_DEF);
    /// Native extensional, reified by the control.
    GECODE_MODEL_EXPORT void extensional(Model&, const Model::IntExprArgs&, const TupleSet&, Model::Reify,
                                         IntPropLevel = IPL_DEF);
    /// Native extensional on BoolRef/BoolAux identities.
    GECODE_MODEL_EXPORT void extensional(Model&, const Model::BoolExprArgs&, const TupleSet&, IntPropLevel = IPL_DEF);
    /// Native extensional on BoolRef/BoolAux identities, reified by the control.
    GECODE_MODEL_EXPORT void extensional(Model&, const Model::BoolExprArgs&, const TupleSet&, Model::Reify,
                                         IntPropLevel = IPL_DEF);
    /// When the guard holds and every entry is present, the values form a
    /// tuple of the table.
    GECODE_MODEL_EXPORT void extensional(Model&, const Model::OptionalIntExprArgs&, const TupleSet&,
                                         Model::BoolExpr guard, IntPropLevel = IPL_DEF);
    /// The optional extensional over Boolean entries.
    GECODE_MODEL_EXPORT void extensional(Model&, const Model::OptionalBoolExprArgs&, const TupleSet&,
                                         Model::BoolExpr guard, IntPropLevel = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntRel
    /// @{

    /// Native member: y equals an entry of x.
    GECODE_MODEL_EXPORT void member(Model&, const Model::IntExprArgs&, const Model::IntExpr&, IntPropLevel = IPL_DEF);
    /// Native member, reified by the control.
    GECODE_MODEL_EXPORT void member(Model&, const Model::IntExprArgs&, const Model::IntExpr&, Model::Reify,
                                    IntPropLevel = IPL_DEF);
    /// Native member on BoolRef/BoolAux identities.
    GECODE_MODEL_EXPORT void member(Model&, const Model::BoolExprArgs&, Model::BoolExpr, IntPropLevel = IPL_DEF);
    /// Native member on BoolRef/BoolAux identities, reified by the control.
    GECODE_MODEL_EXPORT void member(Model&, const Model::BoolExprArgs&, Model::BoolExpr, Model::Reify,
                                    IntPropLevel = IPL_DEF);
    /// When the guard holds, the selected identity equals a present entry.
    GECODE_MODEL_EXPORT void member(Model&, const Model::OptionalIntExprArgs&, const Model::IntExpr& selected,
                                    Model::BoolExpr guard, IntPropLevel = IPL_DEF);
    /// The optional member over Boolean entries.
    GECODE_MODEL_EXPORT void member(Model&, const Model::OptionalBoolExprArgs&, const Model::BoolExpr& selected,
                                    Model::BoolExpr guard, IntPropLevel = IPL_DEF);
    /// Native dom: x lies in the set.
    GECODE_MODEL_EXPORT void dom(Model&, Model::IntExpr, const IntSet&, IntPropLevel = IPL_DEF);
    /// Native dom, reified by the control.
    GECODE_MODEL_EXPORT void dom(Model&, Model::IntExpr, const IntSet&, Model::Reify, IntPropLevel = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntElement
    /// @{

    /** Native element: result = values[index + offset]. The index, the result
     * and the entries of a variable payload are identities; the
     * expression-returning element factories accept composed indexes.
     */
    GECODE_MODEL_EXPORT void element(Model&, const IntArgs&, const Model::IntExpr& index, int offset,
                                     Model::IntExpr result, IntPropLevel ipl = IPL_DEF);
    /// Native element on constants with a Boolean result.
    GECODE_MODEL_EXPORT void element(Model&, const IntArgs&, const Model::IntExpr& index, int offset,
                                     Model::BoolExpr result, IntPropLevel ipl = IPL_DEF);
    /// Native element on integer variables.
    GECODE_MODEL_EXPORT void element(Model&, const Model::IntExprArgs&, const Model::IntExpr& index, int offset,
                                     Model::IntExpr result, IntPropLevel ipl = IPL_DEF);
    /// Native element on integer variables with a constant result.
    GECODE_MODEL_EXPORT void element(Model&, const Model::IntExprArgs&, const Model::IntExpr& index, int offset,
                                     int result, IntPropLevel ipl = IPL_DEF);
    /// Native element on Boolean variables.
    GECODE_MODEL_EXPORT void element(Model&, const Model::BoolExprArgs&, const Model::IntExpr& index, int offset,
                                     Model::BoolExpr result, IntPropLevel ipl = IPL_DEF);
    /// Native element on Boolean variables with a constant result.
    GECODE_MODEL_EXPORT void element(Model&, const Model::BoolExprArgs&, const Model::IntExpr& index, int offset,
                                     int result, IntPropLevel ipl = IPL_DEF);
    /// The element with the index counted from 0.
    inline void
    element(Model& model, const IntArgs& values, const Model::IntExpr& index, Model::IntExpr result,
            IntPropLevel ipl = IPL_DEF) {
        element(model, values, index, 0, std::move(result), ipl);
    }
    /// The element with the index counted from 0.
    inline void
    element(Model& model, const IntArgs& values, const Model::IntExpr& index, Model::BoolExpr result,
            IntPropLevel ipl = IPL_DEF) {
        element(model, values, index, 0, std::move(result), ipl);
    }
    /// The element with the index counted from 0.
    inline void
    element(Model& model, const Model::IntExprArgs& variables, const Model::IntExpr& index, Model::IntExpr result,
            IntPropLevel ipl = IPL_DEF) {
        element(model, variables, index, 0, std::move(result), ipl);
    }
    /// The element with the index counted from 0.
    inline void
    element(Model& model, const Model::IntExprArgs& variables, const Model::IntExpr& index, int result,
            IntPropLevel ipl = IPL_DEF) {
        element(model, variables, index, 0, result, ipl);
    }
    /// The element with the index counted from 0.
    inline void
    element(Model& model, const Model::BoolExprArgs& variables, const Model::IntExpr& index, Model::BoolExpr result,
            IntPropLevel ipl = IPL_DEF) {
        element(model, variables, index, 0, std::move(result), ipl);
    }
    /// The element with the index counted from 0.
    inline void
    element(Model& model, const Model::BoolExprArgs& variables, const Model::IntExpr& index, int result,
            IntPropLevel ipl = IPL_DEF) {
        element(model, variables, index, 0, result, ipl);
    }
    /** Native two-dimensional element: result is the entry at column
     * column + column_offset and row row + row_offset of the row-major
     * width by height array.
     */
    GECODE_MODEL_EXPORT void element(Model&, const IntArgs&, Model::IntExpr column, int column_offset,
                                     unsigned int width, Model::IntExpr row, int row_offset, unsigned int height,
                                     Model::IntExpr result, IntPropLevel ipl = IPL_DEF);
    /// The two-dimensional element on constants with a Boolean result.
    GECODE_MODEL_EXPORT void element(Model&, const IntArgs&, Model::IntExpr column, int column_offset,
                                     unsigned int width, Model::IntExpr row, int row_offset, unsigned int height,
                                     Model::BoolExpr result, IntPropLevel ipl = IPL_DEF);
    /// The two-dimensional element on integer variables.
    GECODE_MODEL_EXPORT void element(Model&, const Model::IntExprArgs&, Model::IntExpr column, int column_offset,
                                     unsigned int width, Model::IntExpr row, int row_offset, unsigned int height,
                                     Model::IntExpr result, IntPropLevel ipl = IPL_DEF);
    /// The two-dimensional element on Boolean variables.
    GECODE_MODEL_EXPORT void element(Model&, const Model::BoolExprArgs&, Model::IntExpr column, int column_offset,
                                     unsigned int width, Model::IntExpr row, int row_offset, unsigned int height,
                                     Model::BoolExpr result, IntPropLevel ipl = IPL_DEF);
    /// @}

    /// \addtogroup TaskModelModelIntArith
    /// @{

    /// Native min(x, y) = z on IntRef/IntAux identities, as min(model, {x, y}, z).
    GECODE_MODEL_EXPORT void min(Model&, Model::IntExpr, Model::IntExpr, const Model::IntExpr&, IntPropLevel = IPL_DEF);
    /// Native max(x, y) = z on IntRef/IntAux identities, as max(model, {x, y}, z).
    GECODE_MODEL_EXPORT void max(Model&, Model::IntExpr, Model::IntExpr, const Model::IntExpr&, IntPropLevel = IPL_DEF);
    /** Native min(x) = y on IntRef/IntAux identities; rel(model, min(x) == y)
     * also takes constants and compound expressions. Throws
     * Int::TooFewArguments if x is empty.
     */
    GECODE_MODEL_EXPORT void min(Model&, const Model::IntExprArgs&, const Model::IntExpr&, IntPropLevel = IPL_DEF);
    /** Native max(x) = y on IntRef/IntAux identities; rel(model, max(x) == y)
     * also takes constants and compound expressions. Throws
     * Int::TooFewArguments if x is empty.
     */
    GECODE_MODEL_EXPORT void max(Model&, const Model::IntExprArgs&, const Model::IntExpr&, IntPropLevel = IPL_DEF);
    /// Post min(x) = y on BoolRef/BoolAux identities.
    GECODE_MODEL_EXPORT void min(Model&, const Model::BoolExprArgs&, Model::BoolExpr, IntPropLevel = IPL_DEF);
    /// Post max(x) = y on BoolRef/BoolAux identities.
    GECODE_MODEL_EXPORT void max(Model&, const Model::BoolExprArgs&, Model::BoolExpr, IntPropLevel = IPL_DEF);
    /// Native min: \a y, an IntRef or IntAux identity, is the minimum of the
    /// eventual open list \a x.
    GECODE_MODEL_EXPORT void min(Model&, OpenIntRefList x, const Model::IntExpr& y, IntPropLevel ipl = IPL_DEF);
    /// Native max: \a y, an IntRef or IntAux identity, is the maximum of the
    /// eventual open list \a x.
    GECODE_MODEL_EXPORT void max(Model&, OpenIntRefList x, const Model::IntExpr& y, IntPropLevel ipl = IPL_DEF);
    /** Native argmin: the position of a minimal entry of x plus offset is y,
     * the first such position when tiebreak holds. Throws Int::OutOfLimits
     * for a negative offset.
     */
    GECODE_MODEL_EXPORT void argmin(Model&, const Model::IntExprArgs&, int, const Model::IntExpr&, bool = true,
                                    IntPropLevel = IPL_DEF);
    /** Native argmax: the position of a maximal entry of x plus offset is y,
     * the first such position when tiebreak holds. Throws Int::OutOfLimits
     * for a negative offset.
     */
    GECODE_MODEL_EXPORT void argmax(Model&, const Model::IntExprArgs&, int, const Model::IntExpr&, bool = true,
                                    IntPropLevel = IPL_DEF);
    /// The argmin over BoolRef/BoolAux identities.
    GECODE_MODEL_EXPORT void argmin(Model&, const Model::BoolExprArgs&, int, const Model::IntExpr&, bool = true,
                                    IntPropLevel = IPL_DEF);
    /// The argmax over BoolRef/BoolAux identities.
    GECODE_MODEL_EXPORT void argmax(Model&, const Model::BoolExprArgs&, int, const Model::IntExpr&, bool = true,
                                    IntPropLevel = IPL_DEF);
    /// The result is the entry at position index + offset, as in element.
    GECODE_MODEL_EXPORT void argval(Model&, const Model::IntExprArgs&, int, const Model::IntExpr&,
                                    const Model::IntExpr&, IntPropLevel = IPL_DEF);
    /// The result is the entry at position index + offset, as in element.
    GECODE_MODEL_EXPORT void argval(Model&, const Model::BoolExprArgs&, int, const Model::IntExpr&, Model::BoolExpr,
                                    IntPropLevel = IPL_DEF);
    /// Extrema over the present entries; results are identities.
    GECODE_MODEL_EXPORT void min(Model&, const Model::OptionalIntExprArgs&, const Model::IntExpr&,
                                 IntPropLevel = IPL_DEF);
    /// The maximum of the present entries.
    GECODE_MODEL_EXPORT void max(Model&, const Model::OptionalIntExprArgs&, const Model::IntExpr&,
                                 IntPropLevel = IPL_DEF);
    /// The minimum of the present Boolean entries.
    GECODE_MODEL_EXPORT void min(Model&, const Model::OptionalBoolExprArgs&, const Model::BoolExpr&,
                                 IntPropLevel = IPL_DEF);
    /// The maximum of the present Boolean entries.
    GECODE_MODEL_EXPORT void max(Model&, const Model::OptionalBoolExprArgs&, const Model::BoolExpr&,
                                 IntPropLevel = IPL_DEF);
    /// The argmin over the present entries.
    GECODE_MODEL_EXPORT void argmin(Model&, const Model::OptionalIntExprArgs&, int, const Model::IntExpr&, bool = true,
                                    IntPropLevel = IPL_DEF);
    /// The argmax over the present entries.
    GECODE_MODEL_EXPORT void argmax(Model&, const Model::OptionalIntExprArgs&, int, const Model::IntExpr&, bool = true,
                                    IntPropLevel = IPL_DEF);
    /// The argmin over the present Boolean entries.
    GECODE_MODEL_EXPORT void argmin(Model&, const Model::OptionalBoolExprArgs&, int, const Model::IntExpr&, bool = true,
                                    IntPropLevel = IPL_DEF);
    /// The argmax over the present Boolean entries.
    GECODE_MODEL_EXPORT void argmax(Model&, const Model::OptionalBoolExprArgs&, int, const Model::IntExpr&, bool = true,
                                    IntPropLevel = IPL_DEF);
    /// As argval, and the selected position must also be present.
    GECODE_MODEL_EXPORT void argval(Model&, const Model::OptionalIntExprArgs&, int, const Model::IntExpr&,
                                    const Model::IntExpr&, IntPropLevel = IPL_DEF);
    /// As argval, and the selected position must also be present.
    GECODE_MODEL_EXPORT void argval(Model&, const Model::OptionalBoolExprArgs&, int, const Model::IntExpr&,
                                    const Model::BoolExpr&, IntPropLevel = IPL_DEF);
    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
