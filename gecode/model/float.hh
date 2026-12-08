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
#ifndef GECODE_MODEL_FLOAT_HH
#define GECODE_MODEL_FLOAT_HH

#include <gecode/model/int.hh>
#include <utility>

// Float expressions, constraints, and integer channeling.
namespace Gecode {

#ifdef GECODE_HAS_FLOAT_VARS
    /// \addtogroup TaskModelModelFloatExpr
    /// @{

    /// The sum of two float expressions.
    GECODE_MODEL_EXPORT Model::FloatExpr operator+(Model::FloatExpr, Model::FloatExpr);
    /// The difference of two float expressions.
    GECODE_MODEL_EXPORT Model::FloatExpr operator-(Model::FloatExpr, Model::FloatExpr);
    /// The negation of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr operator-(Model::FloatExpr);
    /// A float expression scaled by a constant.
    GECODE_MODEL_EXPORT Model::FloatExpr operator*(const FloatVal&, Model::FloatExpr);
    /// A float expression scaled by a constant.
    GECODE_MODEL_EXPORT Model::FloatExpr operator*(Model::FloatExpr, const FloatVal&);
    /// The product of two float expressions.
    GECODE_MODEL_EXPORT Model::FloatExpr operator*(Model::FloatExpr, Model::FloatExpr);
    /// The quotient of two float expressions.
    GECODE_MODEL_EXPORT Model::FloatExpr operator/(Model::FloatExpr, Model::FloatExpr);
    ///@{
    /// The operation applied to a float expression and a constant.
#define GECODE_MODEL_FLOAT_CONSTANT(OP)                                                                                \
    inline Model::FloatExpr OP(Model::FloatExpr x, const FloatVal& c) {                                                \
        return OP(std::move(x), Model::FloatExpr(c));                                                                  \
    }                                                                                                                  \
    inline Model::FloatExpr OP(const FloatVal& c, Model::FloatExpr x) {                                                \
        return OP(Model::FloatExpr(c), std::move(x));                                                                  \
    }
    GECODE_MODEL_FLOAT_CONSTANT(operator+)
    GECODE_MODEL_FLOAT_CONSTANT(operator-)
    GECODE_MODEL_FLOAT_CONSTANT(operator/)
    ///@}
    /// The sum of the expressions in an array.
    GECODE_MODEL_EXPORT Model::FloatExpr sum(const Model::FloatExprArgs&);
    /// The sum of the expressions in an array, each scaled by its weight.
    GECODE_MODEL_EXPORT Model::FloatExpr sum(const FloatValArgs&, const Model::FloatExprArgs&);
    /// The absolute value of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr abs(Model::FloatExpr);
    /// The lesser of two float expressions.
    GECODE_MODEL_EXPORT Model::FloatExpr min(Model::FloatExpr, Model::FloatExpr);
    /// The greater of two float expressions.
    GECODE_MODEL_EXPORT Model::FloatExpr max(Model::FloatExpr, Model::FloatExpr);
    ///@{
    /// The operation applied to a float expression and a constant.
    GECODE_MODEL_FLOAT_CONSTANT(min)
    GECODE_MODEL_FLOAT_CONSTANT(max)
#undef GECODE_MODEL_FLOAT_CONSTANT
    ///@}
    /// The least of the expressions in an array.
    GECODE_MODEL_EXPORT Model::FloatExpr min(const Model::FloatExprArgs&);
    /// The greatest of the expressions in an array.
    GECODE_MODEL_EXPORT Model::FloatExpr max(const Model::FloatExprArgs&);
    /// The square of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr sqr(Model::FloatExpr);
    /// The square root of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr sqrt(Model::FloatExpr);
    /// A float expression raised to a constant power.
    GECODE_MODEL_EXPORT Model::FloatExpr pow(Model::FloatExpr, int);
    /// The root of a float expression of a constant degree.
    GECODE_MODEL_EXPORT Model::FloatExpr nroot(Model::FloatExpr, int);
    ///@{
    /// The relation ==, !=, <, <=, > or >= between two float expressions, or
    /// between a float expression and a constant on either side.
#define GECODE_MODEL_FLOAT_RELATION(OP)                                                                                \
    GECODE_MODEL_EXPORT Model::FloatRelation operator OP(Model::FloatExpr, Model::FloatExpr);                          \
    GECODE_MODEL_EXPORT Model::FloatRelation operator OP(Model::FloatExpr, const FloatVal&);                           \
    GECODE_MODEL_EXPORT Model::FloatRelation operator OP(const FloatVal&, Model::FloatExpr);
    GECODE_MODEL_FLOAT_RELATION(==)
    GECODE_MODEL_FLOAT_RELATION(!=)
    GECODE_MODEL_FLOAT_RELATION(<)
    GECODE_MODEL_FLOAT_RELATION(<=)
    GECODE_MODEL_FLOAT_RELATION(>)
    GECODE_MODEL_FLOAT_RELATION(>=)
#undef GECODE_MODEL_FLOAT_RELATION
    ///@}
    /// Whether a float expression takes a value in the constant interval.
    GECODE_MODEL_EXPORT Model::BoolExpr dom(Model::FloatExpr, const FloatVal&);
    /// Whether a float expression takes a value between the two constants.
    GECODE_MODEL_EXPORT Model::BoolExpr dom(Model::FloatExpr, FloatNum, FloatNum);
    /// Post a float expression and return an Aux identity for its value.
    [[nodiscard]] GECODE_MODEL_EXPORT Model::FloatAux expr(Model&, Model::FloatExpr);
    /// Post a float relation; either side may be a compound expression.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::FloatRelation&);
    /// Post a float relation reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::FloatRelation&, Model::Reify);
    /// @}

    /// \addtogroup TaskModelModelFloatRel
    /// @{

    /// Native relation between two float identities.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::FloatExpr&, FloatRelType, const Model::FloatExpr&);
    /// Native relation between a float identity and a constant.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::FloatExpr&, FloatRelType, const FloatVal&);
    /// Native relation between two float identities, reified by the control.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::FloatExpr&, FloatRelType, const Model::FloatExpr&, Model::Reify);
    /// Native relation between a float identity and a constant, reified by
    /// the control.
    GECODE_MODEL_EXPORT void rel(Model&, const Model::FloatExpr&, FloatRelType, const FloatVal&, Model::Reify);
    /// Native linear relation: the sum of each coefficient times its float
    /// identity stands in the relation to the constant.
    GECODE_MODEL_EXPORT void linear(Model&, const FloatValArgs&, const Model::FloatExprArgs&, FloatRelType,
                                    const FloatVal&);
    /// Native linear relation, reified by the control.
    GECODE_MODEL_EXPORT void linear(Model&, const FloatValArgs&, const Model::FloatExprArgs&, FloatRelType,
                                    const FloatVal&, Model::Reify);
    /// Native channel: the integer and the float identity take the same value.
    GECODE_MODEL_EXPORT void channel(Model&, Model::IntExpr, const Model::FloatExpr&);
    /// @}

    /// \addtogroup TaskModelModelFloatArith
    /// @{

    /// Native x * y = z.
    GECODE_MODEL_EXPORT void mult(Model&, const Model::FloatExpr&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native x / y = z.
    GECODE_MODEL_EXPORT void div(Model&, const Model::FloatExpr&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native min(x, y) = z.
    GECODE_MODEL_EXPORT void min(Model&, const Model::FloatExpr&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native max(x, y) = z.
    GECODE_MODEL_EXPORT void max(Model&, const Model::FloatExpr&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native |x| = y.
    GECODE_MODEL_EXPORT void abs(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native x * x = y.
    GECODE_MODEL_EXPORT void sqr(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native sqrt(x) = y.
    GECODE_MODEL_EXPORT void sqrt(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native x to the constant power equals z.
    GECODE_MODEL_EXPORT void pow(Model&, const Model::FloatExpr&, int, const Model::FloatExpr&);
    /// Native root of x of the constant degree equals z.
    GECODE_MODEL_EXPORT void nroot(Model&, const Model::FloatExpr&, int, const Model::FloatExpr&);
    /** Piecewise linear y = f(x): the point (x, y) lies on a segment
     * joining two consecutive points, whose x and y coordinates are given in
     * the two constant arrays. A vertical segment admits every y between its
     * ends.
     */
    GECODE_MODEL_EXPORT void piecewise_linear(Model&, const Model::FloatExpr&, const Model::FloatExpr&,
                                              const FloatValArgs&, const FloatValArgs&);
    /** Piecewise linear y = f(x) over separate segments: segment i runs from
     * x start i and y start i to x end i and y end i, given in the argument
     * order x starts, x ends, y starts, y ends. The point (x, y) lies on one
     * segment. A vertical segment admits only its y start.
     */
    GECODE_MODEL_EXPORT void piecewise_linear_non_continuous(Model&, const Model::FloatExpr&, const Model::FloatExpr&,
                                                             const FloatValArgs&, const FloatValArgs&,
                                                             const FloatValArgs&, const FloatValArgs&);
    /// Native z = (b ? x : y) over a BoolRef/BoolAux and FloatRef/FloatAux identities.
    GECODE_MODEL_EXPORT void ite(Model&, const Model::BoolExpr& b, const Model::FloatExpr& x, const Model::FloatExpr& y,
                                 const Model::FloatExpr& z);
    /** Multi-way conditional: the result equals values[i] for the first i
     * whose control is true. No true control leaves the result unconstrained.
     */
    GECODE_MODEL_EXPORT void ite(Model&, const Model::BoolExprArgs&, const FloatValArgs&, const Model::FloatExpr&);
    /// Multi-way conditional over float identities, as for constant values.
    GECODE_MODEL_EXPORT void ite(Model&, const Model::BoolExprArgs&, const Model::FloatExprArgs&,
                                 const Model::FloatExpr&);
    /// Multi-way conditional over optional values: for the first true
    /// control, the result takes the presence of that value and, when
    /// present, its value.
    GECODE_MODEL_EXPORT void ite(Model&, const Model::BoolExprArgs&, const Model::OptionalFloatValArgs&,
                                 const Model::OptionalFloatExpr&);
    /// Multi-way conditional over optional floats, as for optional values.
    GECODE_MODEL_EXPORT void ite(Model&, const Model::BoolExprArgs&, const Model::OptionalFloatExprArgs&,
                                 const Model::OptionalFloatExpr&);
    /// Activation function of a neuron in neural_net()
    enum class ModelNeuronType : unsigned char {
        Relu,    ///< Rectified linear unit
        Step,    ///< Step function
        Linear,  ///< Identity
        Softplus ///< Smooth approximation of the rectifier
    };
    /**
     * Feed-forward neural network. The arguments are, in order: the inputs
     * and their node ids, the outputs and their node ids, the bias of each
     * node, the weight of each edge, the parent node of each edge, and the
     * first edge of each node. Nodes are numbered from \a node_offset and
     * edges from \a edge_offset. A node owns the edges from its first edge
     * up to the first edge of the next node, and each edge contributes its
     * weight times the value of its parent. Every non-input node takes the
     * activation of its bias plus these contributions. Throws
     * ModelInvalidArgument if the edges form a cycle or an input is declared
     * with a float limit as a bound.
     */
    GECODE_MODEL_EXPORT void neural_net(Model&, const Model::FloatExprArgs&, const IntArgs&,
                                        const Model::FloatExprArgs&, const IntArgs&, const FloatValArgs&,
                                        const FloatValArgs&, const IntArgs&, const IntArgs&,
                                        ModelNeuronType = ModelNeuronType::Relu, int node_offset = 0,
                                        int edge_offset = 0);
    /// @}
#ifdef GECODE_HAS_MPFR
    /// \addtogroup TaskModelModelFloatExpr
    /// @{

    /// The exponential of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr exp(Model::FloatExpr);
    /// The natural logarithm of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr log(Model::FloatExpr);
    /// The arcsine of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr asin(Model::FloatExpr);
    /// The sine of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr sin(Model::FloatExpr);
    /// The arccosine of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr acos(Model::FloatExpr);
    /// The cosine of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr cos(Model::FloatExpr);
    /// The arctangent of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr atan(Model::FloatExpr);
    /// The tangent of a float expression.
    GECODE_MODEL_EXPORT Model::FloatExpr tan(Model::FloatExpr);
    /// @}

    /// \addtogroup TaskModelModelFloatArith
    /// @{

    /// Native exp(x) = y.
    GECODE_MODEL_EXPORT void exp(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native ln(x) = y.
    GECODE_MODEL_EXPORT void log(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native logarithm of x to the constant base equals y.
    GECODE_MODEL_EXPORT void log(Model&, FloatNum, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native logarithm of x to base 10 equals y.
    GECODE_MODEL_EXPORT void log10(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native logarithm of x to base 2 equals y.
    GECODE_MODEL_EXPORT void log2(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native constant base to the power x equals y.
    GECODE_MODEL_EXPORT void pow(Model&, FloatNum, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native asin(x) = y.
    GECODE_MODEL_EXPORT void asin(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native sin(x) = y.
    GECODE_MODEL_EXPORT void sin(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native acos(x) = y.
    GECODE_MODEL_EXPORT void acos(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native cos(x) = y.
    GECODE_MODEL_EXPORT void cos(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native atan(x) = y.
    GECODE_MODEL_EXPORT void atan(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// Native tan(x) = y.
    GECODE_MODEL_EXPORT void tan(Model&, const Model::FloatExpr&, const Model::FloatExpr&);
    /// @}
#endif
    /// \addtogroup TaskModelModelFloatArray
    /// @{

    /// The result equals the constant at the index, with positions numbered
    /// from the offset.
    GECODE_MODEL_EXPORT void element(Model&, const FloatValArgs&, Model::IntExpr, int, const Model::FloatExpr&);
    /// The result equals the constant at the index, numbered from 0.
    inline void
    element(Model& m, const FloatValArgs& a, Model::IntExpr i, const Model::FloatExpr& z) {
        element(m, a, std::move(i), 0, z);
    }
    /// The result equals the float identity at the index, with positions
    /// numbered from the offset.
    GECODE_MODEL_EXPORT void element(Model&, const Model::FloatExprArgs&, Model::IntExpr, int, const Model::FloatExpr&);
    /// The result equals the float identity at the index, numbered from 0.
    inline void
    element(Model& m, const Model::FloatExprArgs& a, Model::IntExpr i, const Model::FloatExpr& z) {
        element(m, a, std::move(i), 0, z);
    }
    /// The result equals the optional float at the index, which is present,
    /// with positions numbered from the offset.
    GECODE_MODEL_EXPORT void element(Model&, const Model::OptionalFloatExprArgs&, Model::IntExpr, int,
                                     const Model::FloatExpr&);
    /// The result equals some float identity of the array.
    GECODE_MODEL_EXPORT void member(Model&, const Model::FloatExprArgs&, const Model::FloatExpr&);
    /// The result equals some constant of the array.
    GECODE_MODEL_EXPORT void member(Model&, const FloatValArgs&, const Model::FloatExpr&);
    /// The result equals some present entry of the array.
    GECODE_MODEL_EXPORT void member(Model&, const Model::OptionalFloatExprArgs&, const Model::FloatExpr&);
    ///@{
    /** Monotone order of an array of FloatRef/FloatAux identities, or of the
     * present entries of optional floats: FRT_LQ, FRT_LT, FRT_GQ or FRT_GR.
     * Other relations throw Float::UnknownRelation.
     */
    GECODE_MODEL_EXPORT void rel(Model&, const Model::FloatExprArgs&, FloatRelType);
    GECODE_MODEL_EXPORT void rel(Model&, const Model::OptionalFloatExprArgs&, FloatRelType);
    ///@}
    /** Lexicographic order of two arrays of FloatRef/FloatAux identities:
     * FRT_LT, FRT_LQ, FRT_GR or FRT_GQ. Other relations throw
     * Float::UnknownRelation.
     */
    GECODE_MODEL_EXPORT void rel(Model&, const Model::FloatExprArgs&, FloatRelType, const Model::FloatExprArgs&);
    /// The second array holds the entries of the first in sorted order,
    /// least first.
    GECODE_MODEL_EXPORT void sorted(Model&, const Model::FloatExprArgs&, const Model::FloatExprArgs&);
    /// Stable permutation of \a values, with positions numbered from \a offset.
    GECODE_MODEL_EXPORT void arg_sort(Model&, int offset, const Model::FloatExprArgs& values,
                                      const Model::IntExprArgs& permutation);
    /// Stable permutation of \a values, with positions numbered from 0.
    inline void
    arg_sort(Model& model, const Model::FloatExprArgs& values, const Model::IntExprArgs& permutation) {
        arg_sort(model, 0, values, permutation);
    }
    /// Native minimum of an array of float identities.
    GECODE_MODEL_EXPORT void min(Model&, const Model::FloatExprArgs&, const Model::FloatExpr&);
    /// Native maximum of an array of float identities.
    GECODE_MODEL_EXPORT void max(Model&, const Model::FloatExprArgs&, const Model::FloatExpr&);
    /// The minimum of the present entries; some entry is present.
    GECODE_MODEL_EXPORT void min(Model&, const Model::OptionalFloatExprArgs&, const Model::FloatExpr&);
    /// The maximum of the present entries; some entry is present.
    GECODE_MODEL_EXPORT void max(Model&, const Model::OptionalFloatExprArgs&, const Model::FloatExpr&);
    /// The position of a least entry, numbered from the offset; with the
    /// tie-break flag, the first such position.
    GECODE_MODEL_EXPORT void argmin(Model&, const Model::FloatExprArgs&, int, Model::IntExpr, bool = true);
    /// The position of a greatest entry, numbered from the offset; with the
    /// tie-break flag, the first such position.
    GECODE_MODEL_EXPORT void argmax(Model&, const Model::FloatExprArgs&, int, Model::IntExpr, bool = true);
    /// The position of a least present entry, as for float identities; with
    /// no present entry, the first position.
    GECODE_MODEL_EXPORT void argmin(Model&, const Model::OptionalFloatExprArgs&, int, const Model::IntExpr&,
                                    bool = true);
    /// The position of a greatest present entry, as for float identities;
    /// with no present entry, the first position.
    GECODE_MODEL_EXPORT void argmax(Model&, const Model::OptionalFloatExprArgs&, int, const Model::IntExpr&,
                                    bool = true);
    /// The position of a least present entry, as for float identities; the
    /// result is present exactly when some entry is.
    GECODE_MODEL_EXPORT void argmin(Model&, const Model::OptionalFloatExprArgs&, int, const Model::OptionalIntExpr&,
                                    bool = true);
    /// The position of a greatest present entry, as for float identities;
    /// the result is present exactly when some entry is.
    GECODE_MODEL_EXPORT void argmax(Model&, const Model::OptionalFloatExprArgs&, int, const Model::OptionalIntExpr&,
                                    bool = true);
    /// @}
#endif

} // namespace Gecode

#endif

// STATISTICS: model-any
