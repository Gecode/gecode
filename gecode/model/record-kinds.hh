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
#ifndef GECODE_MODEL_RECORD_KINDS_HH
#define GECODE_MODEL_RECORD_KINDS_HH

#include <gecode/model/core.hh>

// The kinds and opcodes that compiled records carry.

namespace Gecode {

    /**
     * The operation of a ModelIntArithmeticRecord, over its operands x0, x1
     * and, for three operands, x2.
     * \ingroup TaskModelModelIntRecords
     */
    enum class ModelIntArithmeticOpcode : unsigned char {
        IntAbs,    ///< |x0| = x1
        IntPlus,   ///< x0 + x1 = x2
        IntMinus,  ///< x0 - x1 = x2
        IntTimes,  ///< x0 * x1 = x2
        IntDiv,    ///< x0 div x1 = x2
        IntMod,    ///< x0 mod x1 = x2
        IntNegate, ///< -x0 = x1
        IntPow,    ///< x0 to the power of the constant x1 is x2
        IntNRoot,  ///< The constant x1-th root of x0, rounded down, is x2
        IntSqr,    ///< x0 * x0 = x1
        IntSqrt    ///< The square root of x0, rounded down, is x1
    };

    /// The number of operands, including the result, of \a opcode.
    /// \ingroup TaskModelModelIntRecords
    inline unsigned int
    model_int_arithmetic_arity(ModelIntArithmeticOpcode opcode) noexcept {
        return opcode == ModelIntArithmeticOpcode::IntAbs || opcode == ModelIntArithmeticOpcode::IntNegate ||
                       opcode == ModelIntArithmeticOpcode::IntSqr || opcode == ModelIntArithmeticOpcode::IntSqrt
                   ? 2
                   : 3;
    }

    /// The native integer factor constraint of a ModelIntFactorRecord.
    /// \ingroup TaskModelModelIntRecords
    enum class ModelIntFactorOpcode : unsigned char {
        Gcd,        ///< gcd()
        Divides,    ///< divides()
        Product,    ///< product()
        ProductMod, ///< product_mod()
        DivMod      ///< divmod()
    };

    /// The constraint of a ModelExtremaRecord.
    /// \ingroup TaskModelModelIntRecords
    enum class ModelExtremaOpcode : unsigned char {
        Minimum,    ///< min()
        Maximum,    ///< max()
        ArgMinimum, ///< argmin()
        ArgMaximum, ///< argmax()
        ArgValue    ///< argval()
    };

    /// The variable type of a ModelExtremaRecord.
    /// \ingroup TaskModelModelIntRecords
    enum class ModelExtremaKind : unsigned char {
        Integer, ///< Integer variables
        Boolean  ///< Boolean variables
    };

    /**
     * The connective of a ModelBoolConnectiveRecord with operands x and y
     * and result r.
     *
     * And, Or and Xor are r = (x op y), Not is r = not x, LeftImp is
     * r = (y -> x) and RightImp is r = (x -> y). AndImp, OrImp and XorImp
     * are r -> (x op y).
     */
    enum class ModelBoolConnectiveOpcode : unsigned char {
        And,
        Or,
        Xor,
        Not,
        LeftImp,
        RightImp,
        AndImp,
        OrImp,
        XorImp
    };

    /**
     * The aggregate of a ModelBoolAggregateRecord over variables x with
     * result r: And, Or and Xor are r = op(x), and AndImp, OrImp and XorImp
     * are r -> op(x).
     */
    enum class ModelBoolAggregateOpcode : unsigned char { And, Or, Xor, AndImp, OrImp, XorImp };

    /**
     * How a ModelRawClauseRecord holds: Direct holds its disjunction, Reif
     * makes its control equal to it, and Imp makes the control imply it.
     */
    enum class ModelRawClauseOpcode : unsigned char { Direct, Reif, Imp };

    /// The operation of a ModelOpenIntListRecord.
    enum class ModelOpenIntListUse : unsigned char {
        Distinct,    ///< distinct over the list
        Extensional, ///< extensional over the list
        Branch,      ///< A branching over the list
        Rel,         ///< rel between consecutive positions
        Precede,     ///< precede over the list
        Sequence,    ///< sequence over the list
        SlidingSum,  ///< sliding_sum over the list
        Min,         ///< min of the list
        Max          ///< max of the list
    };

    /**
     * The form of a ModelChannelRecord. Channel is native channel(b,x).
     * Bool2Int is bool2int: it may have constant operands, and
     * legalization turns it into a Channel or into a view of the Boolean.
     */
    enum class ModelChannelOpcode : unsigned char { Bool2Int, Channel };

    /**
     * The native channel of a ModelArrayChannelRecord. Integer is
     * channel(x,xoff,y,yoff) over two integer arrays, with zero offsets for
     * channel(x,y). Boolean is channel(x,y,offset) over a Boolean array x and
     * the integer y.
     */
    enum class ModelArrayChannelOpcode : unsigned char { Integer, Boolean };

    /// The native distance constraint of a ModelDistanceRecord.
    enum class ModelDistanceOpcode : unsigned char { InterDistance, MinimumDistance };

    /**
     * Typed payload stored by an element operation. Boolean payloads have
     * a Boolean result and integer payloads an integer result.
     * \ingroup TaskModelModelIntRecords
     */
    enum class ModelElementPayloadKind : unsigned char {
        ConstantInt,  ///< Integer constants
        ConstantBool, ///< Boolean constants
        IntVariables, ///< Integer variables
        BoolVariables ///< Boolean variables
    };

    /**
     * How a ModelIntExpressionRecord uses its expressions: Materialize makes
     * result() equal to the left expression, Relation posts the left
     * expression relation() the right one, and Reify reifies that relation by
     * reification().
     */
    enum class ModelIntExpressionUse : unsigned char { Materialize, Relation, Reify };

    /**
     * How a ModelBoolExpressionRecord uses its expression: Post requires it
     * to hold, Materialize makes result() equal to it, and Reify reifies it
     * by reification().
     */
    enum class ModelBoolExpressionUse : unsigned char { Post, Materialize, Reify };

    /**
     * The constraint of a ModelIntGlobalRecord over its variables x.
     *
     * AllEqual and NotAllEqual relate all of x, NValue makes the number of
     * distinct values of x equal to the result, DistinctOptional makes the
     * present entries distinct, and DistinctExcept makes x distinct except
     * for the excepted values. SequenceInt and SequenceBool are native
     * sequence, Precede and PrecedeOptional native precede, SeqPrecedeChain
     * the MiniZinc seq_precede_chain, Circuit and Subcircuit native circuit
     * and subcircuit, and CircuitCost and CircuitCostArray native circuit
     * with a cost matrix, without and with edge cost variables. Path,
     * PathCost and PathCostArray are the corresponding native Hamiltonian
     * paths.
     */
    enum class ModelIntGlobalKind : unsigned char {
        AllEqual,
        NValue,
        DistinctOptional,
        DistinctExcept,
        SequenceInt,
        SequenceBool,
        Precede,
        PrecedeOptional,
        SeqPrecedeChain,
        Circuit,
        Subcircuit,
        CircuitCost,
        CircuitCostArray,
        Path,
        PathCost,
        PathCostArray,
        NotAllEqual
    };

    /**
     * The constraint of a ModelCountGlobalRecord over its variables x.
     *
     * Count counts the entries of x equal to value(), Among those in a set
     * of values, and CountMatches the positions where x equals the
     * parallel values; each relates the count to result(). Gcc, GccBounds
     * and GccSets are global cardinality over cover values, with
     * cardinality variables, with low and up bounds, and with cardinality
     * sets.
     */
    enum class ModelCountGlobalKind : unsigned char { Count, Among, Gcc, GccBounds, GccSets, CountMatches };

    /**
     * The order constraint of a ModelOrderRecord over its first, second and
     * third arrays.
     *
     * LexLess, LexLessEqual, LexEqual and LexNotEqual relate the first and
     * the second array lexicographically. Increasing, Decreasing,
     * StrictIncreasing and StrictDecreasing order the first array. Sort
     * makes the second array the first in increasing order, with the
     * permutation as third array when it is not empty. ArgSort makes the
     * second array the permutation that sorts the first, shifted by the
     * offset, and SortBy makes the third array the second sorted by the keys
     * of the first. TaskOrder orders two tasks by a Boolean decision, as
     * native order does.
     */
    enum class ModelOrderOpcode : unsigned char {
        LexLess,
        LexLessEqual,
        Increasing,
        Decreasing,
        Sort,
        ArgSort,
        SortBy,
        TaskOrder,
        StrictIncreasing,
        StrictDecreasing,
        LexEqual,
        LexNotEqual
    };

    /// The variable type of the arrays of a ModelOrderRecord.
    enum class ModelOrderKind : unsigned char { Integer, Boolean, Set };

    /**
     * The array update of a ModelArrayUpdateRecord, as MiniZinc array
     * update: Write sets one position, Writes several distinct positions,
     * and WritesSeq several positions in sequence, the last write winning.
     */
    enum class ModelArrayUpdateKind : unsigned char { Write, Writes, WritesSeq };

    /// How the root of a ModelRootedGraphRecord is given.
    enum class ModelGraphTerminalKind : unsigned char {
        /// An integer variable whose value is the node plus the offset.
        Variable,
        /// A zero-based node index.
        Literal,
        /// No fixed root: any selected node.
        Free
    };

    /**
     * The constraint of a ModelPackingRecord.
     *
     * BinPackingLoad is bin_packing with loads, and OptionalBinPackingLoad
     * its form over present items. Knapsack is knapsack. RectangleStrict is
     * no_overlap and RectangleNonstrict diffn_nonstrict. Multidimensional is
     * the multidimensional bin_packing.
     */
    enum class ModelPackingKind : unsigned char {
        BinPackingLoad,
        OptionalBinPackingLoad,
        Knapsack,
        RectangleStrict,
        RectangleNonstrict,
        Multidimensional
    };

    /**
     * The resource of a ModelCumulativeRecord.
     *
     * Cumulative and Cumulatives are native cumulative and cumulatives,
     * FixedCumulative and FixedCumulatives their forms with constant task
     * data, and the Optional kinds their forms with a presence per task.
     * FlexibleUnary is a unary resource over tasks with variable durations,
     * which flexible-unary-legalization rewrites to cumulatives.
     */
    enum class ModelCumulativeKind : unsigned char {
        Cumulative,
        OptionalCumulative,
        Cumulatives,
        OptionalCumulatives,
        FixedCumulative,
        FixedCumulatives,
        FlexibleUnary,
        OptionalFlexibleUnary
    };

    /**
     * The constraint of a ModelSpanRecord between a master task and its
     * children: native span or alternative.
     */
    enum class ModelSpanKind : unsigned char { Span, Alternative };

    /// The constraint family of a table, member or domain record.
    /// \ingroup TaskModelModelIntRecords
    enum class ModelTableKind : unsigned char {
        IntegerTable,  ///< Extensional constraint on integer variables
        BooleanTable,  ///< Extensional constraint on Boolean variables
        IntegerMember, ///< Member on integer variables
        BooleanMember, ///< Member on Boolean variables
        IntegerDomain  ///< Domain constraint on integer variables
    };

#ifdef GECODE_HAS_SET_VARS
    /**
     * The constraint of a ModelSetConstraintRecord.
     *
     * - Relation: set left() set_relation() set right().
     * - Member: integer left() set_relation() set right(), where left()
     *   stands for the singleton {left()}.
     * - Cardinality, Minimum and Maximum: integer right() is the
     *   cardinality, least or greatest element of set left().
     * - Algebra: set result() is left() set_operation() right(), or their
     *   symmetric difference when symmetric_difference().
     * - Weights: integer right() is the sum of the weights of the elements
     *   of set left(), read through ModelSetConstraint.
     * - Singleton: set left() is {right()} for integer right().
     * - Domain: set left() set_relation() the constant domain.
     * - Mixed: every element of set left() int_relation() integer right().
     * - ConvexHull: set right() is the convex hull of set left().
     * - Ite: set result() is left() when Boolean condition() holds and
     *   right() otherwise.
     *
     * Relation, Member, Cardinality, Minimum, Maximum, Domain and Mixed may
     * be reified.
     * \ingroup TaskModelModelSetRecords
     */
    enum class ModelSetOpcode : unsigned char {
        Relation,
        Member,
        Cardinality,
        Algebra,
        Weights,
        Singleton,
        Minimum,
        Maximum,
        Domain,
        Mixed,
        ConvexHull,
        Ite
    };

    /**
     * The constraint of a ModelSetGlobalRecord, an early form that
     * set-global-legalization rewrites.
     *
     * PairwiseDistinct, PairwiseEqual and PairwiseDisjoint relate all sets.
     * Count is count over the sets, Gcc and GccBounds are
     * global_cardinality with count variables and with occurrence bounds,
     * and SumPred is sum_pred.
     * \ingroup TaskModelModelSetRecords
     */
    enum class ModelSetGlobalKind : unsigned char {
        PairwiseDistinct,
        PairwiseEqual,
        PairwiseDisjoint,
        Count,
        Gcc,
        GccBounds,
        SumPred
    };

    /**
     * The constraint of a ModelSetArrayRecord over its sets x.
     *
     * - Member: set selector() equals one of x.
     * - Precede: precede(x, before(), after()).
     * - ElementVar and ElementConst: set result() is the entry of x, or of
     *   the constant sets, at integer selector() minus offset(). A matrix()
     *   element is row-major, width() by height(), with the row at integer
     *   row_selector() minus row_offset().
     * - SelectVar and SelectConst: set result() is the operation() of the
     *   entries of x, or of the constant sets, at the elements of set
     *   selector() minus offset(), within the universe.
     * - Union and Intersect: set result() is the union, disjoint union when
     *   operation() is SOT_DISJOINT_UNION, or intersection of x.
     * - Convex: the one set of x is convex.
     * - Sequence and SequenceUnion: sequence(x), the latter with union set
     *   selector().
     * - AtmostOne: each set of x has cardinality() elements and any two
     *   share at most one.
     *
     * Member and Precede may be optional(), when only the present sets of
     * x take part.
     * \ingroup TaskModelModelSetRecords
     */
    enum class ModelSetArrayKind : unsigned char {
        Member,
        Precede,
        ElementVar,
        ElementConst,
        SelectVar,
        SelectConst,
        Union,
        Intersect,
        Convex,
        Sequence,
        SequenceUnion,
        AtmostOne
    };

    /**
     * The channel of a ModelSetChannelRecord between its first and second
     * arrays x and y.
     *
     * - Sorted: the integers x are the sorted elements of set selector().
     * - IntSet: integer x[i] is j exactly when set y[j] holds i.
     * - SetInverse: set x[i] holds j exactly when set y[j] holds i.
     * - BoolSet: Boolean x[i] holds exactly when set selector() holds i.
     * - Range: set result() is range(x, selector()).
     * - Roots: set selector() holds the positions of the integers x[i]
     *   that set result() holds.
     *
     * Index i of x counts from first_offset() and index j of y from
     * second_offset().
     * \ingroup TaskModelModelSetRecords
     */
    enum class ModelSetChannelKind : unsigned char { Sorted, IntSet, SetInverse, BoolSet, Range, Roots };

    /**
     * How a Roots record treats integers above the largest value result()
     * can hold. Native, from roots(Model&, ...), restricts the integers to
     * 0..max(lub(result())) as MiniModel roots does. Exact, from
     * gecode_roots(Model&, ...), keeps such integers outside result() as
     * MiniZinc roots does.
     * \ingroup TaskModelModelSetRecords
     */
    enum class ModelRootsSizing : unsigned char { Native, Exact };

    /**
     * How a ModelSetExpressionRecord uses its expressions: Materialize makes
     * result() equal to the left expression, Relation posts the left
     * expression relation() the right one, and Reify reifies that relation by
     * reification().
     * \ingroup TaskModelModelSetRecords
     */
    enum class ModelSetExpressionUse : unsigned char { Materialize, Relation, Reify };
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    /**
     * The constraint of a ModelFloatArithmeticRecord over its floats.
     *
     * - Plus, Times, Div, Min and Max: result() is x() op y().
     * - Abs, Sqr and Sqrt: result() is op(x()).
     * - Pow and NRoot: result() is the exponent()-th power and root of x().
     * - Ite: result() is x() when Boolean condition() holds and y()
     *   otherwise.
     * - Exp, Ln, the trigonometric functions and their inverses: result()
     *   is op(x()), with MPFR only.
     * - Log and PowBase: result() is the base()-logarithm of x() and base()
     *   raised to x(), with MPFR only.
     * \ingroup TaskModelModelFloatRecords
     */
    enum class ModelFloatArithmeticOpcode : unsigned char {
        Plus,
        Times,
        Div,
        Min,
        Max,
        Abs,
        Sqr,
        Sqrt,
        Pow,
        NRoot,
        Ite
#ifdef GECODE_HAS_MPFR
        ,
        Exp,
        Ln,
        Log,
        PowBase,
        ASin,
        Sin,
        ACos,
        Cos,
        ATan,
        Tan
#endif
    };

    /**
     * The constraint of a ModelFloatArrayRecord over its entries.
     *
     * - ElementConstants, ElementVariables and ElementOptional: float
     *   result() is the entry at integer selector() minus offset(); the
     *   optional entry must be present.
     * - MemberConstants, MemberVariables and MemberOptional: float result()
     *   equals one of the entries, or one of the present entries.
     * \ingroup TaskModelModelFloatRecords
     */
    enum class ModelFloatArrayOpcode : unsigned char {
        ElementConstants,
        ElementVariables,
        ElementOptional,
        MemberVariables,
        MemberOptional,
        MemberConstants
    };

    /**
     * The constraint of a ModelFloatOrderRecord over its first floats x and
     * its second array y.
     *
     * - LexLess and LexLessEqual: x is lexicographically less than, or less
     *   than or equal to, the floats y.
     * - Increasing, StrictIncreasing, Decreasing and StrictDecreasing: x is
     *   monotone.
     * - Sort: the floats y are x sorted.
     * - ArgSort: the integers y are the stable sorting permutation of x,
     *   numbered from offset().
     * - Minimum and Maximum: float result() is the least and greatest of x.
     * - ArgMinimum and ArgMaximum: integer result() is the position of the
     *   least and greatest of x, numbered from offset(), the first one when
     *   tiebreak(). A weak() result is present by result_presence() only
     *   when an entry is.
     *
     * An optional() record orders, sorts or compares only the present
     * entries of x.
     * \ingroup TaskModelModelFloatRecords
     */
    enum class ModelFloatOrderOpcode : unsigned char {
        LexLess,
        LexLessEqual,
        Increasing,
        StrictIncreasing,
        Decreasing,
        StrictDecreasing,
        Sort,
        ArgSort,
        Minimum,
        Maximum,
        ArgMinimum,
        ArgMaximum
    };

    /// Whether a piecewise linear function is continuous, given by its
    /// breakpoints, or given by separate segments.
    /// \ingroup TaskModelModelFloatRecords
    enum class ModelFloatPiecewiseKind : unsigned char { Continuous, NonContinuous };

    /**
     * The branches of a ModelFloatConditionalRecord: constants for Literal
     * and OptionalLiteral, floats otherwise. An Optional result and branch
     * have a presence.
     * \ingroup TaskModelModelFloatRecords
     */
    enum class ModelFloatConditionalKind : unsigned char { Literal, Variable, OptionalLiteral, OptionalVariable };

    /**
     * How a ModelFloatExpressionRecord uses its expressions: Materialize
     * makes result() equal to the left expression, Relation posts the left
     * expression relation() the right one, and Reify reifies that relation
     * by control() in mode().
     * \ingroup TaskModelModelFloatRecords
     */
    enum class ModelFloatExpressionUse : unsigned char { Materialize, Relation, Reify };
#endif

} // namespace Gecode

#endif

// STATISTICS: model-any
