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
#include <gecode/model/print.hh>
#include <gecode/model/record-families.hpp>
#include <gecode/model/passes-internal.hpp>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <iterator>
#include <limits>
#include <ostream>
#include <string>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

/*
 * One format function per family in family_formats, checked against
 * OperationKind. Keyed families print their whole description; the
 * others print operands plus the payload that changes their meaning.
 */

namespace Gecode::ModelDetail { namespace {

    /// Elements of one list that print before the rest is summarized.
    constexpr std::size_t list_limit = 16;
    /// Fields of a generic description that one line prints.
    constexpr std::size_t field_limit = 32;
    /// Expression nodes that one record prints.
    constexpr std::size_t node_limit = 32;
    /// Characters of one output text that print.
    constexpr std::size_t text_limit = 60;

    /// The number of enumerators up to and including \a last.
    template <class E>
    constexpr std::size_t
    enum_count(E last) {
        return static_cast<std::size_t>(last) + 1;
    }

    /// The table position of the enumeration or integer \a value.
    template <class T>
    constexpr std::size_t
    code_of(T value) {
        if constexpr (std::is_enum_v<T>)
            return static_cast<std::size_t>(static_cast<std::underlying_type_t<T>>(value));
        else
            return static_cast<std::size_t>(value);
    }

    /// The name of \a value in \a names, or "?" outside the table.
    template <std::size_t n, class T>
    const char*
    name_of(const char* const (&names)[n], T value) {
        const std::size_t code = code_of(value);
        return code < n ? names[code] : "?";
    }

    /*
     * Name tables. Each is checked against the last enumerator of its
     * enumeration, so an added enumerator fails to compile until it is named.
     */
    constexpr const char* const int_relation_names[] = {"==", "!=", "<=", "<", ">=", ">"};
    static_assert(std::size(int_relation_names) == enum_count(IRT_GR));
#ifdef GECODE_HAS_FLOAT_VARS
    static_assert(static_cast<int>(FRT_EQ) == static_cast<int>(IRT_EQ) &&
                      static_cast<int>(FRT_LT) == static_cast<int>(IRT_LT) &&
                      static_cast<int>(FRT_GR) == static_cast<int>(IRT_GR),
                  "float relations share the integer relation names");
#endif
#ifdef GECODE_HAS_SET_VARS
    constexpr const char* const set_relation_names[] = {"==", "!=", "sub", "sup", "disj", "cmpl", "<=", "<", ">=", ">"};
    static_assert(std::size(set_relation_names) == enum_count(SRT_GR));
#endif
    constexpr const char* const reify_mode_names[] = {"eqv", "imp", "rimp"};
    static_assert(std::size(reify_mode_names) == enum_count(RM_RIMP));
    constexpr const char* const bool_operation_names[] = {"and", "or", "imp", "eqv", "xor"};
    static_assert(std::size(bool_operation_names) == enum_count(BOT_XOR));
    constexpr const char* const propagation_names[] = {"def", "val", "bnd", "dom"};
    /// Names of ExtensionalPropKind, indexed by its value.
    constexpr const char* const representation_names[] = {"auto", "dense", "sparse", "compressed"};
    static_assert(std::size(propagation_names) == enum_count(IPL_DOM));

    constexpr const char* const bool_relation_names[] = {
        "eq",      "ne",      "le",      "lt",     "ge",     "gt",     "eq-reif", "ne-reif", "le-reif",
        "lt-reif", "ge-reif", "gt-reif", "eq-imp", "ne-imp", "le-imp", "lt-imp",  "ge-imp",  "gt-imp"};
    static_assert(std::size(bool_relation_names) == enum_count(BoolRelationOpcode::GtImp));
    constexpr const char* const bool_connective_names[] = {"and",       "or",      "xor",    "not",    "left-imp",
                                                           "right-imp", "and-imp", "or-imp", "xor-imp"};
    static_assert(std::size(bool_connective_names) == enum_count(BoolConnectiveOpcode::XorImp));
    constexpr const char* const bool_aggregate_names[] = {"and", "or", "xor", "and-imp", "or-imp", "xor-imp"};
    static_assert(std::size(bool_aggregate_names) == enum_count(BoolAggregateOpcode::XorImp));
    constexpr const char* const raw_clause_names[] = {"direct", "reif", "imp"};
    static_assert(std::size(raw_clause_names) == enum_count(RawBoolClauseOpcode::Imp));
    constexpr const char* const branch_object_names[] = {"int-afc",     "bool-afc", "int-action",
                                                         "bool-action", "int-chb",  "bool-chb"};
    static_assert(std::size(branch_object_names) == enum_count(BranchObjectKind::BoolCHB));
    constexpr const char* const channel_names[] = {"bool2int", "channel"};
    static_assert(std::size(channel_names) == enum_count(BoolIntOpcode::Channel));
    constexpr const char* const array_channel_names[] = {"integer", "boolean"};
    static_assert(std::size(array_channel_names) == enum_count(ArrayChannelOpcode::Boolean));
    constexpr const char* const element_payload_names[] = {"constant-int", "constant-bool", "int-variables",
                                                           "bool-variables"};
    static_assert(std::size(element_payload_names) == enum_count(ModelElementPayloadKind::BoolVariables));
    constexpr const char* const table_opcode_names[] = {
        "table-int",      "table-int-reif", "table-int-imp",   "table-bool",  "table-bool-reif",
        "table-bool-imp", "member-int",     "member-int-reif", "member-bool", "member-bool-reif",
        "int-in",         "int-in-reif",    "int-in-imp"};
    static_assert(std::size(table_opcode_names) == enum_count(ModelDetail::TableOpcode::IntInImp));
    constexpr const char* const int_arithmetic_names[] = {"abs",    "plus", "minus", "times", "div", "mod",
                                                          "negate", "pow",  "nroot", "sqr",   "sqrt"};
    static_assert(std::size(int_arithmetic_names) == enum_count(ModelIntArithmeticOpcode::IntSqrt));
    constexpr const char* const int_factor_names[] = {"gcd", "divides", "product", "product-mod", "divmod"};
    static_assert(std::size(int_factor_names) == enum_count(ModelIntFactorOpcode::DivMod));
    constexpr const char* const extrema_names[] = {"min", "max", "argmin", "argmax", "argvalue"};
    static_assert(std::size(extrema_names) == enum_count(ModelExtremaOpcode::ArgValue));
    constexpr const char* const distance_names[] = {"inter-distance", "minimum-distance"};
    static_assert(std::size(distance_names) == enum_count(ModelDistanceOpcode::MinimumDistance));
    constexpr const char* const int_global_names[] = {
        "all-equal",          "nvalue",        "distinct-optional", "distinct-except",
        "sequence-int",       "sequence-bool", "precede",           "precede-optional",
        "seq-precede-chain",  "circuit",       "subcircuit",        "circuit-cost",
        "circuit-cost-array", "path",          "path-cost",         "path-cost-array",
        "not-all-equal"};
    static_assert(std::size(int_global_names) == enum_count(IntGlobalKind::NotAllEqual));
    constexpr const char* const count_global_names[] = {"count",      "among",    "gcc",
                                                        "gcc-bounds", "gcc-sets", "count-matches"};
    static_assert(std::size(count_global_names) == enum_count(CountGlobalKind::CountMatches));
    constexpr const char* const order_names[] = {
        "lex-less", "lex-less-equal", "increasing",        "decreasing",        "sort",      "argsort",
        "sort-by",  "task-order",     "strict-increasing", "strict-decreasing", "lex-equal", "lex-not-equal"};
    static_assert(std::size(order_names) == enum_count(OrderOpcode::LexNotEqual));
    constexpr const char* const array_update_names[] = {"write", "writes", "writes-seq"};
    static_assert(std::size(array_update_names) == enum_count(ArrayUpdateKind::WritesSeq));
    constexpr const char* const packing_names[] = {"bin-packing-load", "optional-bin-packing-load", "knapsack",
                                                   "rectangle-strict", "rectangle-nonstrict",       "multidimensional"};
    static_assert(std::size(packing_names) == enum_count(PackingKind::Multidimensional));
    constexpr const char* const cumulative_names[] = {
        "cumulative",       "optional-cumulative", "cumulatives",    "optional-cumulatives",
        "fixed-cumulative", "fixed-cumulatives",   "flexible-unary", "optional-flexible-unary"};
    static_assert(std::size(cumulative_names) == enum_count(CumulativeSchedulingKind::OptionalFlexibleUnary));
    constexpr const char* const span_names[] = {"span", "alternative"};
    static_assert(std::size(span_names) == enum_count(SpanSchedulingKind::Alternative));
    constexpr const char* const int_expression_use_names[] = {"materialize", "relation", "reify"};
    static_assert(std::size(int_expression_use_names) == enum_count(IntExpressionUse::Reify));
    constexpr const char* const bool_expression_use_names[] = {"post", "materialize", "reify"};
    static_assert(std::size(bool_expression_use_names) == enum_count(BoolExpressionUse::Reify));
    constexpr const char* const int_node_names[] = {"sum",
                                                    "times",
                                                    "div",
                                                    "mod",
                                                    "abs",
                                                    "min",
                                                    "max",
                                                    "sqr",
                                                    "sqrt",
                                                    "pow",
                                                    "nroot",
                                                    "element",
                                                    "element",
                                                    "ite"
#ifdef GECODE_HAS_SET_VARS
                                                    ,
                                                    "card",
                                                    "min",
                                                    "max"
#endif
    };
#ifdef GECODE_HAS_SET_VARS
    static_assert(std::size(int_node_names) == enum_count(IntExpressionNode::Kind::SetMax));
#else
    static_assert(std::size(int_node_names) == enum_count(IntExpressionNode::Kind::Ite));
#endif
    constexpr const char* const bool_binary_names[] = {"&&", "||", "^", "==", "!=", "->", "<-"};
    static_assert(std::size(bool_binary_names) ==
                  enum_count(BoolExpressionNode::Kind::ReverseImply) - code_of(BoolExpressionNode::Kind::And));
    constexpr const char* const level_names[] = {"O0", "O1", "O2", "O3"};
    static_assert(std::size(level_names) == enum_count(ModelCompileLevel::Full));
    constexpr const char* const sense_names[] = {"minimize", "maximize"};
    static_assert(std::size(sense_names) == enum_count(Sense::Maximize));
    constexpr const char* const output_names[] = {"text",
                                                  "int",
                                                  "bool",
                                                  "int-array",
                                                  "bool-array",
                                                  "set",
                                                  "set-array",
                                                  "int-grid",
                                                  "callback",
                                                  "open-int-list",
                                                  "open-bool-list"
#ifdef GECODE_HAS_FLOAT_VARS
                                                  ,
                                                  "float",
                                                  "float-array"
#endif
    };
#ifdef GECODE_HAS_FLOAT_VARS
    static_assert(std::size(output_names) == enum_count(ModelOutputKind::FloatArray));
#else
    static_assert(std::size(output_names) == enum_count(ModelOutputKind::OpenBoolList));
#endif

    /// Variable selections, shared by every variable family.
    constexpr const char* const variable_selection_names[] = {
        "none",           "rnd",           "merit-min",       "merit-max",
        "degree-min",     "degree-max",    "afc-min",         "afc-max",
        "action-min",     "action-max",    "chb-min",         "chb-max",
        "min-min",        "min-max",       "max-min",         "max-max",
        "size-min",       "size-max",      "degree-size-min", "degree-size-max",
        "afc-size-min",   "afc-size-max",  "action-size-min", "action-size-max",
        "chb-size-min",   "chb-size-max",  "regret-min-min",  "regret-min-max",
        "regret-max-min", "regret-max-max"};
    static_assert(std::size(variable_selection_names) == enum_count(IntVarBranch::SEL_REGRET_MAX_MAX));
    static_assert(static_cast<int>(BoolVarBranch::SEL_CHB_MAX) == static_cast<int>(IntVarBranch::SEL_CHB_MAX),
                  "Boolean selections share the integer selection names");
#ifdef GECODE_HAS_SET_VARS
    static_assert(static_cast<int>(SetVarBranch::SEL_CHB_SIZE_MAX) == static_cast<int>(IntVarBranch::SEL_CHB_SIZE_MAX),
                  "set selections share the integer selection names");
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    static_assert(static_cast<int>(FloatVarBranch::SEL_CHB_SIZE_MAX) ==
                      static_cast<int>(IntVarBranch::SEL_CHB_SIZE_MAX),
                  "float selections share the integer selection names");
#endif
    constexpr const char* const int_value_names[] = {"min",          "med",          "max",         "rnd",
                                                     "split-min",    "split-max",    "range-min",   "range-max",
                                                     "val-commit",   "values-min",   "values-max",  "solution-min",
                                                     "solution-med", "solution-max", "solution-rnd"};
    static_assert(std::size(int_value_names) == enum_count(IntValBranch::SEL_SOLUTION_RND));
    constexpr const char* const int_assign_names[] = {"min", "med", "max", "rnd", "val-commit"};
    static_assert(std::size(int_assign_names) == enum_count(IntAssign::SEL_VAL_COMMIT));
    constexpr const char* const bool_value_names[] = {"min",          "max",          "rnd",         "val-commit",
                                                      "solution-min", "solution-max", "solution-rnd"};
    static_assert(std::size(bool_value_names) == enum_count(BoolValBranch::SEL_SOLUTION_RND));
    constexpr const char* const bool_assign_names[] = {"min", "max", "rnd", "val-commit"};
    static_assert(std::size(bool_assign_names) == enum_count(BoolAssign::SEL_VAL_COMMIT));

#ifdef GECODE_HAS_FLOAT_VARS
    constexpr const char* const float_value_names[] = {"split-min",         "split-max",          "split-rnd",
                                                       "val-commit",        "solution-split-min", "solution-split-max",
                                                       "solution-split-rnd"};
    static_assert(std::size(float_value_names) == enum_count(FloatValBranch::SEL_SOLUTION_SPLIT_RND));
    constexpr const char* const float_assign_names[] = {"min", "max", "rnd", "val-commit"};
    static_assert(std::size(float_assign_names) == enum_count(FloatAssign::SEL_VAL_COMMIT));
    constexpr const char* const float_arithmetic_names[] = {"plus",
                                                            "times",
                                                            "div",
                                                            "min",
                                                            "max",
                                                            "abs",
                                                            "sqr",
                                                            "sqrt",
                                                            "pow",
                                                            "nroot",
                                                            "ite"
#ifdef GECODE_HAS_MPFR
                                                            ,
                                                            "exp",
                                                            "ln",
                                                            "log",
                                                            "pow-base",
                                                            "asin",
                                                            "sin",
                                                            "acos",
                                                            "cos",
                                                            "atan",
                                                            "tan"
#endif
    };
#ifdef GECODE_HAS_MPFR
    static_assert(std::size(float_arithmetic_names) == enum_count(FloatArithmeticOpcode::Tan));
#else
    static_assert(std::size(float_arithmetic_names) == enum_count(FloatArithmeticOpcode::Ite));
#endif
    constexpr const char* const float_order_names[] = {"lex-less",   "lex-less-equal",
                                                       "increasing", "strict-increasing",
                                                       "decreasing", "strict-decreasing",
                                                       "sort",       "argsort",
                                                       "min",        "max",
                                                       "argmin",     "argmax"};
    static_assert(std::size(float_order_names) == enum_count(FloatOrderOpcode::ArgMaximum));
    constexpr const char* const float_array_names[] = {"element-constants", "element-variables", "element-optional",
                                                       "member-variables",  "member-optional",   "member-constants"};
    static_assert(std::size(float_array_names) == enum_count(FloatArrayOpcode::MemberConstants));
    constexpr const char* const piecewise_names[] = {"continuous", "non-continuous"};
    static_assert(std::size(piecewise_names) == enum_count(FloatPiecewiseKind::NonContinuous));
    constexpr const char* const conditional_names[] = {"literal", "variable", "optional-literal", "optional-variable"};
    static_assert(std::size(conditional_names) == enum_count(FloatConditionalKind::OptionalVariable));
    constexpr const char* const neuron_names[] = {"relu", "step", "linear", "softplus"};
    static_assert(std::size(neuron_names) == enum_count(ModelNeuronType::Softplus));
    constexpr const char* const float_expression_use_names[] = {"materialize", "relation", "reify"};
    static_assert(std::size(float_expression_use_names) == enum_count(FloatExpressionUse::Reify));
    constexpr const char* const float_node_names[] = {"sum",
                                                      "times",
                                                      "div",
                                                      "abs",
                                                      "min",
                                                      "max",
                                                      "sqr",
                                                      "sqrt",
                                                      "pow",
                                                      "nroot"
#ifdef GECODE_HAS_MPFR
                                                      ,
                                                      "exp",
                                                      "log",
                                                      "asin",
                                                      "sin",
                                                      "acos",
                                                      "cos",
                                                      "atan",
                                                      "tan"
#endif
    };
#ifdef GECODE_HAS_MPFR
    static_assert(std::size(float_node_names) == enum_count(FloatExpressionNode::Kind::Tan));
#else
    static_assert(std::size(float_node_names) == enum_count(FloatExpressionNode::Kind::NRoot));
#endif
#endif

#ifdef GECODE_HAS_SET_VARS
    constexpr const char* const set_value_names[] = {
        "min-inc",          "min-exc",          "med-inc",          "med-exc",          "max-inc",
        "max-exc",          "rnd-inc",          "rnd-exc",          "val-commit",       "solution-min-inc",
        "solution-min-exc", "solution-med-inc", "solution-med-exc", "solution-max-inc", "solution-max-exc",
        "solution-rnd-inc", "solution-rnd-exc"};
    static_assert(std::size(set_value_names) == enum_count(SetValBranch::SEL_SOLUTION_RND_EXC));
    constexpr const char* const set_assign_names[] = {"min-inc", "min-exc", "med-inc", "med-exc",   "max-inc",
                                                      "max-exc", "rnd-inc", "rnd-exc", "val-commit"};
    static_assert(std::size(set_assign_names) == enum_count(SetAssign::SEL_VAL_COMMIT));
    constexpr const char* const set_opcode_names[] = {"relation", "member",    "cardinality", "algebra",
                                                      "weights",  "singleton", "min",         "max",
                                                      "domain",   "mixed",     "convex-hull", "ite"};
    static_assert(std::size(set_opcode_names) == enum_count(SetOpcode::Ite));
    constexpr const char* const set_array_names[] = {"member",     "precede",      "element-var",    "element-const",
                                                     "select-var", "select-const", "union",          "intersect",
                                                     "convex",     "sequence",     "sequence-union", "atmost-one"};
    static_assert(std::size(set_array_names) == enum_count(SetArrayKind::AtmostOne));
    constexpr const char* const set_channel_names[] = {"sorted",   "int-set", "set-inverse",
                                                       "bool-set", "range",   "roots"};
    static_assert(std::size(set_channel_names) == enum_count(SetChannelKind::Roots));
    constexpr const char* const set_global_names[] = {
        "pairwise-distinct", "pairwise-equal", "pairwise-disjoint", "count", "gcc", "gcc-bounds", "sum-pred"};
    static_assert(std::size(set_global_names) == enum_count(SetGlobalKind::SumPred));
    constexpr const char* const set_expression_use_names[] = {"materialize", "relation", "reify"};
    static_assert(std::size(set_expression_use_names) == enum_count(SetExpressionUse::Reify));
    constexpr const char* const set_node_names[] = {"constant", "singleton", "compl", "&", "|", "+", "-"};
    static_assert(std::size(set_node_names) == enum_count(SetExpressionNode::Kind::Difference));
#endif

    /// \name Scalars
    //@{
#ifdef GECODE_HAS_FLOAT_VARS
    /// Write \a value as one number, or as an interval when it is not a point.
    void
    write_scalar(std::ostream& out, const FloatVal& value) {
        if (value.min() == value.max())
            out << value.min();
        else
            out << '[' << value.min() << ", " << value.max() << ']';
    }
#endif
    /// Write an enumeration as its value, a character type as a number.
    template <class T>
    void
    write_scalar(std::ostream& out, const T& value) {
        if constexpr (std::is_enum_v<T>)
            out << +static_cast<std::underlying_type_t<T>>(value);
        else if constexpr (std::is_same_v<T, bool>)
            out << (value ? 1 : 0);
        else if constexpr (std::is_integral_v<T>)
            out << +value;
        else
            out << value;
    }
    //@}

    /**
     * A bracketed list that prints at most list_limit elements and then the
     * total number of elements.
     */
    class ListWriter {
        std::ostream& out;
        std::size_t count = 0;

    public:
        /// Open the list on \a out.
        explicit ListWriter(std::ostream& out0) : out(out0) {
            out << '[';
        }
        /// Count one element and return whether it prints.
        bool
        next() {
            if (count++ >= list_limit)
                return false;
            if (count > 1)
                out << ' ';
            return true;
        }
        /// Close a list whose full length is known.
        void
        close(std::uint64_t total) {
            if (total > list_limit)
                out << " ... (" << total << " total)";
            out << ']';
        }
        /// Close a streamed list.
        void
        close() {
            close(count);
        }
    };

    /// Write the scalars \a first to \a first + \a count as a list.
    template <class T>
    void
    write_scalar_list(std::ostream& out, const T* first, std::size_t count) {
        ListWriter list(out);
        for (std::size_t i = 0; i < count && list.next(); i++)
            write_scalar(out, first[i]);
        list.close(count);
    }

    /// Write the propagation level \a level when it is not the default.
    void
    write_level(std::ostream& out, unsigned int level) {
        if (level == 0)
            return;
        out << " ipl=" << propagation_names[level & 3U];
        if (level & std::to_underlying(IPL_BASIC))
            out << "+basic";
        if (level & std::to_underlying(IPL_ADVANCED))
            out << "+advanced";
    }

    /// Write the ranges of \a set, such as {1..3 7}.
    void
    write_int_set(std::ostream& out, const IntSet& set) {
        out << '{';
        const int ranges = set.ranges();
        for (int i = 0; i < ranges; i++) {
            if (std::cmp_greater_equal(i, list_limit)) {
                out << " ... (" << ranges << " ranges)";
                break;
            }
            if (i > 0)
                out << ' ';
            out << set.min(i);
            if (set.max(i) != set.min(i))
                out << ".." << set.max(i);
        }
        out << '}';
    }

    /// Write the \a count ranges stored as pairs from \a pairs, such as {1..3 7}.
    void
    write_range_pairs(std::ostream& out, const int* pairs, std::size_t count) {
        out << '{';
        for (std::size_t i = 0; i < count; i++) {
            if (i >= list_limit) {
                out << " ... (" << count << " ranges)";
                break;
            }
            if (i > 0)
                out << ' ';
            out << pairs[2 * i];
            if (pairs[2 * i + 1] != pairs[2 * i])
                out << ".." << pairs[2 * i + 1];
        }
        out << '}';
    }

    /**
     * Write the reification control of an expression or reified record: a
     * Boolean variable for \a literal 0, or the constant \a literal - 1.
     */
    void
    write_control(std::ostream& out, unsigned int literal, std::uint32_t control) {
        if (literal == 0)
            out << 'b' << control;
        else
            out << literal - 1U;
    }

    /// The describer that writes one operation line.
    class LinePrinter {
        std::ostream& out;
        std::size_t shown = 0, hidden = 0;
        /// Count one field and return whether it prints.
        bool
        field() {
            if (shown >= field_limit) {
                ++hidden;
                return false;
            }
            ++shown;
            out << ' ';
            return true;
        }
        template <class F>
        void
        operand(char letter, const F& value, std::uint32_t bias) {
            if (field())
                out << letter << operand_index(value) - bias;
        }

    public:
        explicit LinePrinter(std::ostream& out0) : out(out0) {}
        /// The stream of the line, for custom formatters.
        std::ostream&
        stream() {
            return out;
        }
        /// Append the opcode or kind label \a name to the family name.
        void
        label(const char* name) {
            out << '.' << name;
        }
        /// \name Describer interface of RecordFamily
        //@{
        template <class T>
        void
        scalar(const T& value) {
            if (field())
                write_scalar(out, value);
        }
        template <class T>
        void
        scalars(const T* first, std::size_t count) {
            if (field())
                write_scalar_list(out, first, count);
        }
        template <class F>
        void
        integer(const F& value, std::uint32_t bias = 0) {
            operand('i', value, bias);
        }
        template <class F>
        void
        boolean(const F& value, std::uint32_t bias = 0) {
            operand('b', value, bias);
        }
        template <class F>
        void
        set(const F& value, std::uint32_t bias = 0) {
            operand('s', value, bias);
        }
        template <class F>
        void
        floating(const F& value, std::uint32_t bias = 0) {
            operand('f', value, bias);
        }
        //@}
        /// End the line, with the number of fields that did not print.
        void
        finish() {
            if (hidden > 0)
                out << " ... (" << hidden << " more fields)";
            out << '\n';
        }
    };

    /**
     * Writes expression trees in infix and call notation. A record prints at
     * most node_limit compound nodes, and an elided subtree prints as "...".
     */
    class ExpressionWriter {
        std::ostream& out;
        std::size_t budget = node_limit;
        /// Spend one node of the budget, or write "..." when it is spent.
        bool
        enter() {
            if (budget == 0) {
                out << "...";
                return false;
            }
            --budget;
            return true;
        }
        /// Write the term \a coefficient * \a letter \a index after \a first terms.
        void
        term(std::size_t first, std::int64_t coefficient, char letter, std::uint64_t index) {
            if (first > 0)
                out << (coefficient < 0 ? " - " : " + ");
            else if (coefficient < 0)
                out << '-';
            const std::uint64_t magnitude = coefficient < 0 ? 0U - static_cast<std::uint64_t>(coefficient)
                                                            : static_cast<std::uint64_t>(coefficient);
            if (magnitude != 1)
                out << magnitude << '*';
            out << letter << index;
        }

    public:
        explicit ExpressionWriter(std::ostream& out0) : out(out0) {}

        /// Write the affine sum of \a terms and \a constant.
        template <class Terms>
        void
        affine(const Terms& terms, std::int64_t constant) {
            std::size_t count = 0;
            for (const auto& t : terms) {
                if (count == list_limit) {
                    out << " + ... (" << terms.size() << " terms)";
                    count++;
                    break;
                }
                term(count++, t.coefficient, 'i', t.variable);
            }
            if (count == 0)
                out << constant;
            else if (constant > 0)
                out << " + " << constant;
            else if (constant < 0)
                out << " - " << 0U - static_cast<std::uint64_t>(constant);
        }

        /**
         * Write \a e as the operand of an infix operator or a weight. An affine
         * operand prints in parentheses unless it is one variable or a
         * constant, so that the operator keeps its precedence.
         */
        void
        integer_operand(const Model::IntExpr& e) {
            const bool wrap = !Access::compound(e) && Access::size(e) > 0 &&
                              (Access::size(e) > 1 || Access::constant(e) != 0 || Access::term(e, 0).coefficient != 1);
            if (wrap)
                out << '(';
            integer(e);
            if (wrap)
                out << ')';
        }

        void
        integer(const Model::IntExpr& e) {
            if (!Access::compound(e)) {
                const std::uint32_t size = Access::size(e);
                for (std::uint32_t i = 0; i < size; i++) {
                    if (i == list_limit) {
                        out << " + ... (" << size << " terms)";
                        break;
                    }
                    const auto& t = Access::term(e, i);
                    term(i, t.coefficient, t.boolean ? 'b' : 'i', handle_index(t.id));
                }
                const std::int64_t constant = Access::constant(e);
                if (size == 0)
                    out << constant;
                else if (constant > 0)
                    out << " + " << constant;
                else if (constant < 0)
                    out << " - " << 0U - static_cast<std::uint64_t>(constant);
                return;
            }
            if (!enter())
                return;
            const IntExpressionNode& n = *Access::spill(e)->node;
            using Kind = IntExpressionNode::Kind;
            const char* name = name_of(int_node_names, n.kind);
            switch (n.kind) {
            case Kind::Sum:
                out << "sum(";
                for (std::size_t i = 0; i < n.inputs.size(); i++) {
                    if (i == list_limit) {
                        out << ", ... (" << n.inputs.size() << " total)";
                        break;
                    }
                    if (i > 0)
                        out << ", ";
                    if (i < n.weights.size() && n.weights[i] != 1) {
                        out << n.weights[i] << '*';
                        integer_operand(n.inputs[i]);
                    } else {
                        integer(n.inputs[i]);
                    }
                }
                out << ')';
                return;
            case Kind::Times:
            case Kind::Div:
            case Kind::Mod:
                if (n.inputs.size() == 2) {
                    static constexpr const char* const symbols[] = {" * ", " / ", " % "};
                    out << '(';
                    integer_operand(n.inputs[0]);
                    out << symbols[code_of(n.kind) - code_of(Kind::Times)];
                    integer_operand(n.inputs[1]);
                    out << ')';
                    return;
                }
                break;
            case Kind::Pow:
            case Kind::NRoot:
                out << name << '(';
                inputs(n.inputs, 0, n.inputs.size());
                out << ", " << n.parameter << ')';
                return;
            case Kind::IntElement: {
                if (n.inputs.empty())
                    break;
                out << "element([";
                inputs(n.inputs, 0, n.inputs.size() - 1);
                out << "], ";
                integer(n.inputs[n.inputs.size() - 1]);
                out << ')';
                return;
            }
            case Kind::ConstantElement:
                if (n.inputs.empty())
                    break;
                out << "element(";
                write_scalar_list(out, n.values.data(), n.values.size());
                out << ", ";
                integer(n.inputs[0]);
                out << ')';
                return;
            case Kind::Ite:
                if (n.inputs.size() != 2)
                    break;
                out << "ite(";
                boolean(n.condition);
                out << ", ";
                integer(n.inputs[0]);
                out << ", ";
                integer(n.inputs[1]);
                out << ')';
                return;
#ifdef GECODE_HAS_SET_VARS
            case Kind::SetCardinality:
            case Kind::SetMin:
            case Kind::SetMax:
                out << name << '(';
                set(n.set);
                out << ')';
                return;
#endif
            case Kind::Abs:
            case Kind::Min:
            case Kind::Max:
            case Kind::Sqr:
            case Kind::Sqrt:
                break;
            }
            out << name << '(';
            inputs(n.inputs, 0, n.inputs.size());
            out << ')';
        }

        /// Write the integer expressions \a first to \a end of \a pool.
        void
        inputs(const Pool<Model::IntExpr>& pool, std::size_t first, std::size_t end) {
            for (std::size_t i = first; i < end; i++) {
                if (i - first == list_limit) {
                    out << ", ... (" << end - first << " total)";
                    return;
                }
                if (i > first)
                    out << ", ";
                integer(pool[i]);
            }
        }

        void
        boolean(const Model::BoolExpr& e) {
            if (e.id()) {
                out << 'b' << handle_index(e.id());
                return;
            }
            if (!Access::node(e)) {
                out << "none";
                return;
            }
            if (!enter())
                return;
            const BoolExpressionNode& n = *Access::node(e);
            using Kind = BoolExpressionNode::Kind;
            switch (n.kind) {
            case Kind::Not:
                out << '!';
                boolean(n.as<BoolNotNode>().operand);
                return;
            case Kind::And:
            case Kind::Or:
            case Kind::Xor:
            case Kind::Equal:
            case Kind::NotEqual:
            case Kind::Imply:
            case Kind::ReverseImply: {
                const auto& binary = n.as<BoolBinaryNode>();
                out << '(';
                boolean(binary.left);
                out << ' ' << bool_binary_names[code_of(n.kind) - code_of(Kind::And)] << ' ';
                boolean(binary.right);
                out << ')';
                return;
            }
            case Kind::IntRelation: {
                const Model::IntRelation& relation = n.as<BoolIntRelationNode>().relation;
                int_relation(Access::left(relation), Access::relation(relation), Access::right(relation));
                return;
            }
            case Kind::IntDomain: {
                const auto& domain = n.as<BoolIntDomainNode>();
                out << "dom(";
                integer(domain.integer);
                out << ", ";
                write_int_set(out, domain.domain);
                out << ')';
                return;
            }
            case Kind::Element: {
                const auto& element = n.as<BoolElementNode>();
                out << "element([";
                for (std::size_t i = 0; i < element.choices.size(); i++) {
                    if (i == list_limit) {
                        out << ", ... (" << element.choices.size() << " total)";
                        break;
                    }
                    if (i > 0)
                        out << ", ";
                    boolean(element.choices[i]);
                }
                out << "], ";
                integer(element.index);
                out << ')';
                return;
            }
#ifdef GECODE_HAS_FLOAT_VARS
            case Kind::FloatRelation: {
                const Model::FloatRelation& relation = n.as<BoolFloatRelationNode>().relation;
                float_relation(Access::left(relation), Access::relation(relation), Access::right(relation));
                return;
            }
            case Kind::FloatDomain: {
                const auto& domain = n.as<BoolFloatDomainNode>();
                out << "dom(";
                floating(domain.floating);
                out << ", ";
                write_scalar(out, domain.value);
                out << ')';
                return;
            }
            case Kind::FloatRange: {
                const auto& range = n.as<BoolFloatRangeNode>();
                out << "dom(";
                floating(range.floating);
                out << ", " << range.min << ", " << range.max << ')';
                return;
            }
#endif
#ifdef GECODE_HAS_SET_VARS
            case Kind::SetRelation: {
                const Model::SetRelation& relation = n.as<BoolSetRelationNode>().relation;
                set_relation(Access::left(relation), Access::relation(relation), Access::right(relation));
                return;
            }
            case Kind::SetDomain: {
                const auto& domain = n.as<BoolSetDomainNode>();
                out << '(';
                set(domain.set);
                out << ' ' << name_of(set_relation_names, domain.relation) << ' ';
                write_int_set(out, domain.domain);
                out << ')';
                return;
            }
            case Kind::SetMixed: {
                const auto& mixed = n.as<BoolSetMixedNode>();
                out << '(';
                set(mixed.set);
                out << ' ' << name_of(int_relation_names, mixed.relation) << ' ';
                integer(mixed.integer);
                out << ')';
                return;
            }
#endif
            }
        }

        /// Write the relation \a left \a relation \a right in parentheses.
        void
        int_relation(const Model::IntExpr& left, IntRelType relation, const Model::IntExpr& right) {
            out << '(';
            integer(left);
            out << ' ' << name_of(int_relation_names, relation) << ' ';
            integer(right);
            out << ')';
        }

#ifdef GECODE_HAS_SET_VARS
        void
        set(const Model::SetExpr& e) {
            if (e.id()) {
                out << 's' << handle_index(e.id());
                return;
            }
            if (!Access::node(e)) {
                out << "none";
                return;
            }
            if (!enter())
                return;
            const SetExpressionNode& n = *Access::node(e);
            using Kind = SetExpressionNode::Kind;
            switch (n.kind) {
            case Kind::Constant:
                write_int_set(out, n.constant);
                return;
            case Kind::Singleton:
                out << '{';
                integer(n.integer);
                out << '}';
                return;
            case Kind::Complement:
                out << "compl(";
                set(n.left);
                out << ')';
                return;
            case Kind::Intersection:
            case Kind::Union:
            case Kind::DisjointUnion:
            case Kind::Difference:
                out << '(';
                set(n.left);
                out << ' ' << name_of(set_node_names, n.kind) << ' ';
                set(n.right);
                out << ')';
                return;
            }
        }

        /// Write the relation \a left \a relation \a right in parentheses.
        void
        set_relation(const Model::SetExpr& left, SetRelType relation, const Model::SetExpr& right) {
            out << '(';
            set(left);
            out << ' ' << name_of(set_relation_names, relation) << ' ';
            set(right);
            out << ')';
        }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
        /// Write \a e as an operand, in parentheses as integer_operand() does.
        void
        floating_operand(const Model::FloatExpr& e) {
            bool wrap = false;
            if (!Access::compound(e) && Access::size(e) > 0) {
                const FloatVal& constant = Access::constant(e);
                const FloatVal& coefficient = Access::term(e, 0).coefficient;
                wrap = Access::size(e) > 1 || constant.min() != 0.0 || constant.max() != 0.0 ||
                       coefficient.min() != 1.0 || coefficient.max() != 1.0;
            }
            if (wrap)
                out << '(';
            floating(e);
            if (wrap)
                out << ')';
        }

        void
        floating(const Model::FloatExpr& e) {
            if (!Access::compound(e)) {
                const std::uint32_t size = Access::size(e);
                for (std::uint32_t i = 0; i < size; i++) {
                    if (i == list_limit) {
                        out << " + ... (" << size << " terms)";
                        break;
                    }
                    const auto& t = Access::term(e, i);
                    if (i > 0)
                        out << " + ";
                    if (t.coefficient.min() != 1.0 || t.coefficient.max() != 1.0) {
                        write_scalar(out, t.coefficient);
                        out << '*';
                    }
                    out << 'f' << handle_index(t.id);
                }
                const FloatVal& constant = Access::constant(e);
                const bool zero = constant.min() == 0.0 && constant.max() == 0.0;
                if (size == 0) {
                    write_scalar(out, constant);
                } else if (!zero) {
                    out << " + ";
                    write_scalar(out, constant);
                }
                return;
            }
            if (!enter())
                return;
            const FloatExpressionNode& n = *Access::spill(e)->node;
            using Kind = FloatExpressionNode::Kind;
            switch (n.kind) {
            case Kind::Sum:
                out << "sum(";
                for (std::size_t i = 0; i < n.inputs.size(); i++) {
                    if (i == list_limit) {
                        out << ", ... (" << n.inputs.size() << " total)";
                        break;
                    }
                    if (i > 0)
                        out << ", ";
                    if (i < n.weights.size()) {
                        write_scalar(out, n.weights[i]);
                        out << '*';
                        floating_operand(n.inputs[i]);
                    } else {
                        floating(n.inputs[i]);
                    }
                }
                out << ')';
                return;
            case Kind::Times:
            case Kind::Div:
                if (n.inputs.size() == 2) {
                    out << '(';
                    floating_operand(n.inputs[0]);
                    out << (n.kind == Kind::Times ? " * " : " / ");
                    floating_operand(n.inputs[1]);
                    out << ')';
                    return;
                }
                break;
            default:
                break;
            }
            out << name_of(float_node_names, n.kind) << '(';
            for (std::size_t i = 0; i < n.inputs.size(); i++) {
                if (i == list_limit) {
                    out << ", ... (" << n.inputs.size() << " total)";
                    break;
                }
                if (i > 0)
                    out << ", ";
                floating(n.inputs[i]);
            }
            if (n.kind == Kind::Pow || n.kind == Kind::NRoot)
                out << ", " << n.parameter;
            out << ')';
        }

        /// Write the relation \a left \a relation \a right in parentheses.
        void
        float_relation(const Model::FloatExpr& left, FloatRelType relation, const Model::FloatExpr& right) {
            out << '(';
            floating(left);
            out << ' ' << name_of(int_relation_names, relation) << ' ';
            floating(right);
            out << ')';
        }
#endif
    };

    /// Write \a count local indexes of \a pool from \a first to \a list.
    void
    add_indexes(ListWriter& list, std::ostream& out, char letter, const Pool<std::uint32_t>& pool, std::size_t first,
                std::size_t count) {
        for (std::size_t i = 0; i < count; i++)
            if (list.next())
                out << letter << pool[first + i];
    }

    /// Write the dependencies that \a record declares in the pools of \a s.
    void
    write_custom_dependencies(std::ostream& out, const CustomStore& s, const CustomRecord& record) {
        out << " deps=";
        ListWriter list(out);
        add_indexes(list, out, 'i', s.int_dependencies, record.int_first, record.int_count);
        add_indexes(list, out, 'b', s.bool_dependencies, record.bool_first, record.bool_count);
#ifdef GECODE_HAS_FLOAT_VARS
        add_indexes(list, out, 'f', s.float_dependencies, record.float_first, record.float_count);
#endif
#ifdef GECODE_HAS_SET_VARS
        add_indexes(list, out, 's', s.set_dependencies, record.set_first, record.set_count);
#endif
        list.close();
    }

    /// Write the dependencies of output callback \a record of \a s.
    void
    write_output_dependencies(std::ostream& out, const OutputStore& s, const OutputCallbackRecord& record) {
        out << " deps=";
        ListWriter list(out);
        const auto& pool = s.callback_dependencies;
        add_indexes(list, out, 'i', pool, record.int_first, record.int_count);
        add_indexes(list, out, 'b', pool, record.bool_first, record.bool_count);
#ifdef GECODE_HAS_FLOAT_VARS
        add_indexes(list, out, 'f', pool, record.float_first, record.float_count);
#endif
#ifdef GECODE_HAS_SET_VARS
        add_indexes(list, out, 's', pool, record.set_first, record.set_count);
#endif
        list.close();
    }

    /// Write the dependencies of the custom objective \a objective.
    void
    write_objective_dependencies(std::ostream& out, const CustomObjective& objective) {
        out << " deps=";
        ListWriter list(out);
        add_indexes(list, out, 'i', objective.integers, 0, objective.integers.size());
        add_indexes(list, out, 'b', objective.booleans, 0, objective.booleans.size());
#ifdef GECODE_HAS_FLOAT_VARS
        add_indexes(list, out, 'f', objective.floats, 0, objective.floats.size());
#endif
#ifdef GECODE_HAS_SET_VARS
        add_indexes(list, out, 's', objective.sets, 0, objective.sets.size());
#endif
        list.close();
    }

    /// A formatter of the record at an index of one family.
    using FormatFunction = void (*)(const Records&, std::uint32_t, LinePrinter&);

    /// A summary that prints nothing.
    void
    no_summary(const Records&, std::uint32_t, LinePrinter&) {}

    /// Print \a summary and the description of a non-opaque family.
    template <OperationKind kind, FormatFunction summary>
    void
    format_described(const Records& r, std::uint32_t index, LinePrinter& p) {
        static_assert(RecordFamily<kind>::scope != OperandScope::Opaque, "opaque families have their own formatter");
        summary(r, index, p);
        RecordFamily<kind>::describe(r, index, p);
    }

    /// \name Labels and summaries
    //@{
    void
    bool_relation_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(bool_relation_names, r.core->bool_relations[i].opcode));
    }
    void
    bool_connective_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(bool_connective_names, r.core->connectives[i].opcode));
    }
    void
    bool_aggregate_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(bool_aggregate_names, r.core->aggregates[i].opcode));
    }
    void
    clause_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(bool_operation_names, r.clauses[i].operation));
    }
    void
    channel_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(channel_names, r.core->bool_ints[i].opcode));
    }
    void
    array_channel_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(array_channel_names, r.core->array_channels[i].opcode));
    }
    void
    element_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(element_payload_names, r.lookups->elements[i].payload_kind));
    }
    void
    element2d_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(element_payload_names, r.lookups->elements2d[i].payload_kind));
    }
    void
    int_arithmetic_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(int_arithmetic_names, r.core->int_arithmetic[i].opcode));
    }
    void
    int_factor_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(int_factor_names, r.core->int_factors[i].opcode));
    }
    void
    extrema_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(extrema_names, r.globals->extrema.records[i].opcode));
    }
    void
    packing_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(packing_names, r.scheduling->packing.records[i].kind));
    }
    void
    cumulative_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(cumulative_names, r.scheduling->cumulative_records[i].kind));
    }
    void
    order_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(order_names, r.globals->orders.records[i].opcode));
    }
#ifdef GECODE_HAS_FLOAT_VARS
    void
    float_relation_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(int_relation_names, r.floats->relations[i].relation));
    }
    void
    float_linear_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(int_relation_names, r.floats->linears[i].relation));
    }
    void
    float_arithmetic_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(float_arithmetic_names, r.floats->arithmetic[i].opcode));
    }
    void
    float_array_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(float_array_names, r.floats->arrays[i].opcode));
    }
    void
    float_order_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(float_order_names, r.floats->orders[i].opcode));
    }
    void
    piecewise_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(piecewise_names, r.floats->piecewise_records[i].kind));
    }
    void
    conditional_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(conditional_names, r.floats->conditional_records[i].kind));
    }
    void
    neural_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(neuron_names, r.floats->neural_records[i].activation));
    }
#endif
#ifdef GECODE_HAS_SET_VARS
    void
    set_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(set_opcode_names, r.sets->records[i].opcode));
    }
    void
    set_array_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(set_array_names, r.sets->array_records[i].kind));
    }
    void
    set_channel_label(const Records& r, std::uint32_t i, LinePrinter& p) {
        p.label(name_of(set_channel_names, r.sets->channel_records[i].kind));
    }
#endif
    //@}

    /// \name Custom formatters
    //@{
    /// Write the terms, relation and right side of linear record \a l.
    void
    write_linear(const Records& r, const LinearRecord& l, std::ostream& out) {
        out << ' ';
        ListWriter list(out);
        for (std::uint32_t i = 0; i < l.count && list.next(); i++) {
            const LinearTerm& t = r.linear_terms[l.first + i];
            out << t.coefficient << "*i" << t.variable;
        }
        list.close(l.count);
        out << ' ' << name_of(int_relation_names, l.relation) << ' ' << l.right;
        write_level(out, l.ipl);
    }

    void
    format_linear(const Records& r, std::uint32_t i, LinePrinter& p) {
        write_linear(r, r.linears[i], p.stream());
    }

    void
    format_reified(const Records& r, std::uint32_t i, LinePrinter& p) {
        const ReifiedRecord& reified = r.core->reifications[i];
        std::ostream& out = p.stream();
        p.label(name_of(reify_mode_names, reified.mode));
        out << ' ';
        write_control(out, reified.literal, reified.control);
        write_linear(r, r.linears[reified.linear], out);
    }

    void
    format_distinct(const Records& r, std::uint32_t i, LinePrinter& p) {
        const DistinctRecord& d = r.distincts[i];
        std::ostream& out = p.stream();
        out << ' ';
        ListWriter list(out);
        for (std::uint32_t j = 0; j < d.count && list.next(); j++) {
            const DistinctTerm& t = r.distinct_terms[d.first + j];
            out << 'i' << t.variable;
            if (t.offset > 0)
                out << '+' << t.offset;
            else if (t.offset < 0)
                out << t.offset;
        }
        list.close(d.count);
        write_level(out, d.ipl);
    }

    /// Write \a count local indexes of \a pool from \a first as a list.
    void
    write_operands(std::ostream& out, char letter, const Pool<std::uint32_t>& pool, std::size_t first,
                   std::size_t count) {
        out << ' ';
        ListWriter list(out);
        add_indexes(list, out, letter, pool, first, count);
        list.close();
    }

    /// Write " name=" and \a count local indexes of \a pool from \a first.
    void
    write_indexes(std::ostream& out, const char* name, char letter, const Pool<std::uint32_t>& pool, std::size_t first,
                  std::size_t count) {
        out << ' ' << name << '=';
        ListWriter list(out);
        add_indexes(list, out, letter, pool, first, count);
        list.close();
    }

    /// Write " name=" and \a count values of \a pool from \a first.
    template <class T>
    void
    write_values(std::ostream& out, const char* name, const Pool<T>& pool, std::size_t first, std::size_t count) {
        out << ' ' << name << '=';
        write_scalar_list(out, pool.data() + first, count);
    }

    /**
     * Write " name=" and an integer operand: the constant \a value when
     * \a literal, else the integer variable with local index \a value.
     */
    void
    write_int_term(std::ostream& out, const char* name, bool literal, std::uint32_t value) {
        out << ' ' << name << '=';
        if (literal)
            out << static_cast<std::int32_t>(value);
        else
            out << 'i' << value;
    }

    /// Write the reification mode \a mode and the control as write_control().
    void
    write_reification(std::ostream& out, unsigned int mode, unsigned int literal, std::uint32_t control) {
        out << ' ' << name_of(reify_mode_names, mode) << ' ';
        write_control(out, literal, control);
    }

    /// Write " name=" and the \a count terms of a raw clause from \a first.
    void
    write_clause_terms(std::ostream& out, const char* name, const CoreModule& core, std::uint32_t first,
                       std::uint32_t count) {
        out << ' ' << name << '=';
        ListWriter list(out);
        for (std::uint32_t j = 0; j < count && list.next(); j++) {
            const BoolClauseTerm& t = core.clause_terms[first + j];
            if (!t.literal)
                out << 'b';
            out << t.value;
        }
        list.close(count);
    }

    void
    format_raw_clause(const Records& r, std::uint32_t i, LinePrinter& p) {
        const CoreModule& core = *r.core;
        const RawBoolClauseRecord& c = core.raw_clauses[i];
        std::ostream& out = p.stream();
        p.label(name_of(raw_clause_names, c.opcode));
        write_clause_terms(out, "pos", core, c.first, c.positive_count);
        write_clause_terms(out, "neg", core, c.first + c.positive_count, c.negative_count);
        // A control literal 3 marks a direct clause, which has no control.
        if (c.control_literal != 3) {
            out << " control=";
            if (c.control_literal == 0)
                out << 'b';
            out << c.control;
        }
        write_level(out, c.ipl);
    }

    void
    format_bool2int(const Records& r, std::uint32_t i, LinePrinter& p) {
        const BoolIntRecord& c = r.core->bool_ints[i];
        std::ostream& out = p.stream();
        p.label(name_of(channel_names, c.opcode));
        out << ' ';
        if (!(c.operands & BoolIntOperand::bool_literal))
            out << 'b';
        out << c.boolean;
        write_int_term(out, "value", c.operands & BoolIntOperand::int_literal, c.integer);
        write_level(out, std::to_underlying(c.ipl.get()));
    }

    /// Write the variables, states, symbols, initial and final states of \a a.
    void
    write_regular_header(std::ostream& out, const AutomatonStore& automata, const RegularRecord& a) {
        write_operands(out, 'i', automata.variables, a.variable_first, a.variable_count);
        out << " states=" << a.states << " symbols=" << a.symbol_min << ".."
            << static_cast<long long>(a.symbol_min) + a.symbols - 1 << " initial=" << a.initial;
        write_values(out, "finals", automata.regular_finals, a.final_first, a.final_count);
    }

    void
    format_regular(const Records& r, std::uint32_t i, LinePrinter& p) {
        const AutomatonStore& automata = *r.automata;
        const RegularRecord& a = automata.regular_records[i];
        std::ostream& out = p.stream();
        write_regular_header(out, automata, a);
        write_values(out, "transitions", automata.regular_transitions, a.transition_first, a.transition_count);
        write_level(out, a.ipl);
    }

    /// Print a nondeterministic regular record, whose transition cells each
    /// hold their target count followed by their targets.
    void
    format_regular_nfa(const Records& r, std::uint32_t i, LinePrinter& p) {
        const AutomatonStore& automata = *r.automata;
        const RegularRecord& a = automata.regular_records[i];
        const Pool<int>& cells = automata.regular_transitions;
        std::ostream& out = p.stream();
        write_regular_header(out, automata, a);
        out << " transitions=";
        ListWriter list(out);
        std::size_t at = a.transition_first;
        const std::size_t end = at + a.transition_count;
        while (at < end) {
            const std::size_t targets = static_cast<std::size_t>(cells[at++]);
            const bool shown = list.next();
            if (shown)
                out << '{';
            for (std::size_t t = 0; t < targets && at < end; t++, at++) {
                if (!shown || t > list_limit)
                    continue;
                if (t > 0)
                    out << ' ';
                if (t == list_limit)
                    out << "...";
                else
                    out << cells[at];
            }
            if (shown)
                out << '}';
        }
        list.close();
        write_level(out, a.ipl);
    }

    void
    format_cost_regular(const Records& r, std::uint32_t i, LinePrinter& p) {
        const AutomatonStore& automata = *r.automata;
        const CostRegularRecord& c = automata.cost_regular_records[i];
        const std::size_t cells = static_cast<std::size_t>(c.states) * static_cast<std::size_t>(c.symbols);
        std::ostream& out = p.stream();
        write_operands(out, 'i', automata.variables, c.variable_first, c.variable_count);
        out << " states=" << c.states << " symbols=" << c.symbols << " initial=" << c.initial;
        write_values(out, "finals", automata.regular_finals, c.final_first, c.final_count);
        write_values(out, "transitions", automata.regular_transitions, c.transition_first, cells);
        write_values(out, "costs", automata.regular_costs, c.cost_first, cells);
        out << " cost=i" << c.total_cost;
        write_level(out, c.ipl);
    }

    void
    format_extensional(const Records& r, std::uint32_t i, LinePrinter& p) {
        const AutomatonStore& automata = *r.automata;
        const AutomatonRecord& a = automata.records[i];
        std::ostream& out = p.stream();
        write_operands(out, a.boolean ? 'b' : 'i', automata.variables, a.variable_first, a.variable_count);
        out << " transitions=";
        ListWriter list(out);
        for (std::uint32_t j = 0; j < a.transition_count && list.next(); j++) {
            const DFA::Transition& t = automata.transitions[a.transition_first + j];
            out << t.i_state << ':' << t.symbol << "->" << t.o_state;
        }
        list.close(a.transition_count);
        out << " finals=";
        if (a.final_end <= a.final_first)
            out << "{}";
        else if (a.final_end - 1 == a.final_first)
            out << a.final_first;
        else
            out << a.final_first << ".." << a.final_end - 1;
        write_level(out, a.ipl);
    }

    constexpr const char* const distance_organization_names[] = {"decomposed", "single"};
    static_assert(std::size(distance_organization_names) == enum_count(MinDistancePropKind::MDP_SINGLE));

    /**
     * Print a distance record. The distance function of a minimum distance
     * may be a callback, so only its number of sites prints.
     */
    void
    format_distance(const Records& r, std::uint32_t i, LinePrinter& p) {
        const DistancePools& d = r.globals->distances;
        const DistanceRecord& c = d.records[i];
        std::ostream& out = p.stream();
        p.label(name_of(distance_names, c.opcode));
        write_operands(out, 'i', d.variables, c.first, c.count);
        switch (c.opcode) {
        case ModelDistanceOpcode::InterDistance:
            write_int_term(out, "separation", c.flags & DistanceFlag::constant_separation, c.operand);
            break;
        case ModelDistanceOpcode::MinimumDistance:
            out << " min=i" << c.operand;
            if (c.metric < d.metrics.size())
                out << " sites=" << d.metrics[c.metric].size();
            out << " organization=" << name_of(distance_organization_names, c.organization);
            if (c.flags & DistanceFlag::requirements)
                write_values(out, "requirements", d.requirements, c.requirement_first,
                             static_cast<std::size_t>(c.count) * c.count);
            break;
        }
        write_level(out, c.ipl);
    }

    /**
     * Write the constant data of integer global \a c from \a data: the
     * excepted values of a distinct, the window, bounds and values of a
     * sequence, the chain of a precede, and the offset and cost matrix of a
     * circuit or path.
     */
    void
    write_int_global_data(std::ostream& out, const Pool<int>& data, const IntGlobalRecord& c) {
        const std::size_t first = c.auxiliary_first, count = c.auxiliary_count;
        switch (c.kind) {
        case IntGlobalKind::DistinctExcept:
            write_values(out, "except", data, first, count);
            return;
        case IntGlobalKind::SequenceInt:
        case IntGlobalKind::SequenceBool:
            if (count < 3)
                break;
            out << " window=" << data[first] << " bounds=" << data[first + 1] << ".." << data[first + 2];
            write_values(out, "values", data, first + 3, count - 3);
            return;
        case IntGlobalKind::Precede:
        case IntGlobalKind::PrecedeOptional:
            write_values(out, "chain", data, first, count);
            return;
        case IntGlobalKind::Circuit:
        case IntGlobalKind::Subcircuit:
        case IntGlobalKind::CircuitCost:
        case IntGlobalKind::CircuitCostArray:
        case IntGlobalKind::Path:
        case IntGlobalKind::PathCost:
        case IntGlobalKind::PathCostArray:
            if (count < 1)
                break;
            out << " offset=" << data[first];
            if (has_cost_matrix(c.kind))
                write_values(out, "matrix", data, first + 1, count - 1);
            return;
        case IntGlobalKind::DistinctOptional:
            // The auxiliary span of DistinctOptional holds its presences.
            return;
        case IntGlobalKind::AllEqual:
        case IntGlobalKind::NValue:
        case IntGlobalKind::SeqPrecedeChain:
        case IntGlobalKind::NotAllEqual:
            break;
        }
        if (count > 0)
            write_values(out, "values", data, first, count);
    }

    void
    format_int_global(const Records& r, std::uint32_t i, LinePrinter& p) {
        const IntGlobalPools& g = r.globals->int_globals;
        const IntGlobalRecord& c = g.records[i];
        std::ostream& out = p.stream();
        p.label(name_of(int_global_names, c.kind));
        write_operands(out, c.kind == IntGlobalKind::SequenceBool ? 'b' : 'i', g.variables, c.variable_first,
                       c.variable_count);
        // Presence spans and cost variables sit at result-1 when result is set.
        switch (c.kind) {
        case IntGlobalKind::NValue:
            out << " result=i" << c.result;
            break;
        case IntGlobalKind::CircuitCost:
        case IntGlobalKind::PathCost:
            out << " cost=i" << c.result - 1U;
            break;
        case IntGlobalKind::CircuitCostArray:
        case IntGlobalKind::PathCostArray:
            out << " cost=i" << c.result - 1U;
            write_indexes(out, "edges", 'i', g.variables, static_cast<std::size_t>(c.variable_first) + c.variable_count,
                          c.variable_count);
            break;
        case IntGlobalKind::DistinctOptional:
            write_indexes(out, "presences", 'b', g.presences, c.auxiliary_first, c.auxiliary_count);
            break;
        case IntGlobalKind::PrecedeOptional:
        case IntGlobalKind::SequenceInt:
        case IntGlobalKind::Circuit:
        case IntGlobalKind::Subcircuit:
            if (c.result != 0)
                write_indexes(out, "presences", 'b', g.presences, c.result - 1U, c.variable_count);
            break;
        case IntGlobalKind::AllEqual:
        case IntGlobalKind::DistinctExcept:
        case IntGlobalKind::SequenceBool:
        case IntGlobalKind::Precede:
        case IntGlobalKind::SeqPrecedeChain:
        case IntGlobalKind::Path:
        case IntGlobalKind::NotAllEqual:
            break;
        }
        if (is_path(c.kind)) {
            const std::size_t ends = path_ends_first(c);
            out << " start=i" << g.variables[ends] << " end=i" << g.variables[ends + 1];
        }
        write_int_global_data(out, g.exceptions, c);
        write_level(out, c.ipl);
    }

    /// Write the relation and the constant or variable result of count \a c.
    void
    write_count_result(std::ostream& out, const CountGlobalRecord& c) {
        out << ' ' << name_of(int_relation_names, c.relation) << ' ';
        if (c.flags & CountGlobalFlag::constant_result)
            out << static_cast<std::int32_t>(c.result);
        else
            out << 'i' << c.result;
    }

    void
    format_count_global(const Records& r, std::uint32_t i, LinePrinter& p) {
        const CountGlobalPools& g = r.globals->count_globals;
        const CountGlobalRecord& c = g.records[i];
        std::ostream& out = p.stream();
        p.label(name_of(count_global_names, c.kind));
        write_operands(out, 'i', g.variables, c.variable_first, c.variable_count);
        if (c.flags & CountGlobalFlag::optional)
            write_indexes(out, "presences", 'b', g.presences, c.presence_first, c.variable_count);
        bool cardinality = false;
        switch (c.kind) {
        case CountGlobalKind::Count:
            write_int_term(out, "value", c.flags & CountGlobalFlag::constant_value, c.value);
            write_count_result(out, c);
            if (c.flags & CountGlobalFlag::reified)
                write_reification(out, (c.flags >> CountGlobalFlag::reification_mode_shift) & 3U,
                                  (c.flags >> CountGlobalFlag::reification_literal_shift) & 3U, c.auxiliary_first);
            break;
        case CountGlobalKind::Among:
        case CountGlobalKind::CountMatches:
            write_values(out, "values", g.values, c.auxiliary_first, c.auxiliary_count);
            write_count_result(out, c);
            break;
        case CountGlobalKind::Gcc:
            cardinality = true;
            write_values(out, "values", g.values, c.result, c.auxiliary_count);
            write_indexes(out, "cards", 'i', g.auxiliaries, c.auxiliary_first, c.auxiliary_count);
            break;
        case CountGlobalKind::GccBounds: {
            cardinality = true;
            write_values(out, "values", g.values, c.auxiliary_first, c.auxiliary_count);
            out << " bounds=";
            ListWriter list(out);
            for (std::uint32_t j = 0; j < c.auxiliary_count && list.next(); j++)
                out << g.bounds[c.value + 2U * j] << ".." << g.bounds[c.value + 2U * j + 1U];
            list.close(c.auxiliary_count);
            break;
        }
        case CountGlobalKind::GccSets: {
            cardinality = true;
            write_values(out, "values", g.values, c.value, c.auxiliary_count);
            out << " sets=";
            ListWriter list(out);
            for (std::uint32_t j = 0; j < c.auxiliary_count && list.next(); j++)
                write_int_set(out, g.sets[c.auxiliary_first + j]);
            list.close(c.auxiliary_count);
            break;
        }
        }
        if (cardinality && (c.flags & CountGlobalFlag::closed))
            out << " closed";
        write_level(out, c.ipl);
    }

    void
    format_network_flow(const Records& r, std::uint32_t i, LinePrinter& p) {
        const FlowPools& f = r.graphs->flows;
        const FlowRecord& c = f.records[i];
        std::ostream& out = p.stream();
        out << " arcs=";
        ListWriter list(out);
        for (std::uint32_t j = 0; j < c.arc_count && list.next(); j++)
            out << f.from[c.arc_first + j] << "->" << f.to[c.arc_first + j] << ":i" << f.variables[c.arc_first + j];
        list.close(c.arc_count);
        write_values(out, "balances", f.balances, c.balance_first, c.balance_count);
        if (c.flags & FlowFlag::cost) {
            write_values(out, "weights", f.weights, c.weight_first, c.arc_count);
            out << " cost=i" << c.cost;
        }
        write_level(out, c.ipl);
    }

    /// Write edge \a e as its endpoints and its selector.
    void
    write_edge(std::ostream& out, const GraphEdge& e, bool directed) {
        out << e.from << (directed ? "->" : "-") << e.to << ":b" << e.selector;
    }
    /// Write edge \a e as its endpoints, its weight and its selector.
    void
    write_edge(std::ostream& out, const WeightedGraphEdge& e, bool directed) {
        out << e.from << (directed ? "->" : "-") << e.to << '(' << e.weight << "):b" << e.selector;
    }
    /// Write the \a count edges of \a edges from \a first.
    template <class Edge>
    void
    write_edges(std::ostream& out, const Pool<Edge>& edges, std::uint32_t first, std::uint32_t count, bool directed) {
        out << " edges=";
        ListWriter list(out);
        for (std::uint32_t j = 0; j < count && list.next(); j++)
            write_edge(out, edges[first + j], directed);
        list.close(count);
    }
    /// Write a graph cost: the constant \a literal_cost or variable \a cost.
    void
    write_graph_cost(std::ostream& out, bool literal, int literal_cost, std::uint32_t cost) {
        out << " cost=";
        if (literal)
            out << literal_cost;
        else
            out << 'i' << cost;
    }
    /// Write whether a graph is directed and its terminal offset.
    void
    write_graph_shape(std::ostream& out, bool directed, int offset) {
        if (directed)
            out << " directed";
        if (offset != 0)
            out << " offset=" << offset;
    }

    /// Print the nodes, edges and root of a Reachability or Tree record.
    void
    write_rooted_graph(const GraphModule& graph, const GraphRecord& g, std::ostream& out) {
        write_indexes(out, "nodes", 'b', graph.nodes, g.node_first, g.node_count);
        write_edges(out, graph.edges, g.edge_first, g.edge_count, g.directed);
        switch (g.root_kind) {
        case GraphTerminalKind::Variable:
            out << " root=i" << g.root;
            break;
        case GraphTerminalKind::Literal:
            out << " root=" << g.root;
            break;
        case GraphTerminalKind::Free:
            out << " root=free";
            break;
        }
        write_graph_shape(out, g.directed, g.offset);
        write_level(out, g.ipl);
    }

    void
    format_reachability(const Records& r, std::uint32_t i, LinePrinter& p) {
        write_rooted_graph(*r.graphs, r.graphs->reachability[i], p.stream());
    }

    void
    format_tree(const Records& r, std::uint32_t i, LinePrinter& p) {
        write_rooted_graph(*r.graphs, r.graphs->trees[i], p.stream());
    }

    void
    format_weighted_tree(const Records& r, std::uint32_t i, LinePrinter& p) {
        const GraphModule& graph = *r.graphs;
        const WeightedTreeRecord& g = graph.weighted_trees[i];
        std::ostream& out = p.stream();
        out << " nodes=" << g.node_count;
        write_edges(out, graph.weighted_edges, g.edge_first, g.edge_count, g.directed);
        if (g.directed)
            write_int_term(out, "root", g.root_literal, g.root);
        write_graph_cost(out, g.cost_literal, g.literal_cost, g.cost);
        write_graph_shape(out, g.directed, g.offset);
        write_level(out, g.ipl);
    }

    void
    format_path(const Records& r, std::uint32_t i, LinePrinter& p) {
        const GraphModule& graph = *r.graphs;
        const PathRecord& g = graph.paths[i];
        std::ostream& out = p.stream();
        write_indexes(out, "nodes", 'b', graph.nodes, g.node_first, g.node_count);
        if (g.weighted)
            write_edges(out, graph.weighted_edges, g.edge_first, g.edge_count, g.directed);
        else
            write_edges(out, graph.edges, g.edge_first, g.edge_count, g.directed);
        write_int_term(out, "source", g.source_literal, g.source);
        write_int_term(out, "sink", g.sink_literal, g.sink);
        if (g.weighted)
            write_graph_cost(out, g.cost_literal, g.literal_cost, g.cost);
        write_graph_shape(out, g.directed, g.offset);
        write_level(out, g.ipl);
    }

    void
    format_steiner(const Records& r, std::uint32_t i, LinePrinter& p) {
        const GraphModule& graph = *r.graphs;
        const SteinerRecord& g = graph.steiners[i];
        std::ostream& out = p.stream();
        write_indexes(out, "nodes", 'b', graph.nodes, g.node_first, g.node_count);
        write_edges(out, graph.weighted_edges, g.edge_first, g.edge_count, g.directed);
        if (g.directed)
            write_int_term(out, "root", g.root_literal, g.root);
        write_graph_cost(out, g.cost_literal, g.literal_cost, g.cost);
        write_graph_shape(out, g.directed, g.offset);
        write_level(out, g.ipl);
    }

    /// Print an array update: inputs, positions, values, then outputs.
    void
    format_array_update(const Records& r, std::uint32_t i, LinePrinter& p) {
        const ArrayUpdatePools& u = r.globals->array_updates;
        const ArrayUpdateRecord& c = u.records[i];
        const std::size_t n = c.input_count, m = c.update_count, first = c.variable_first;
        std::ostream& out = p.stream();
        p.label(name_of(array_update_names, c.kind));
        write_operands(out, 'i', u.variables, first, n);
        write_indexes(out, "positions", 'i', u.variables, first + n, m);
        write_indexes(out, "values", 'i', u.variables, first + n + m, m);
        out << " ->";
        write_operands(out, 'i', u.variables, first + n + 2 * m, n);
        out << " offset=" << c.offset;
        write_level(out, c.ipl);
    }

    /// Write task \a task of span \a c as its start, duration and presence;
    /// task 0 is the main task, whose start and duration precede the children.
    void
    write_span_task(std::ostream& out, const SchedulingModule& s, const SpanSchedulingRecord& c, std::size_t task) {
        const std::size_t start = task == 0 ? c.variable_first : c.variable_first + 1 + task;
        const std::size_t duration = task == 0 ? start + 1 : start + c.count;
        out << "(i" << s.span_variables[start] << " i" << s.span_variables[duration] << " b"
            << s.span_presences[c.presence_first + task] << ')';
    }

    void
    format_span(const Records& r, std::uint32_t i, LinePrinter& p) {
        const SchedulingModule& s = *r.scheduling;
        const SpanSchedulingRecord& c = s.span_records[i];
        std::ostream& out = p.stream();
        p.label(name_of(span_names, c.kind));
        out << " main=";
        write_span_task(out, s, c, 0);
        out << " tasks=";
        ListWriter list(out);
        for (std::size_t t = 1; t <= c.count && list.next(); t++)
            write_span_task(out, s, c, t);
        list.close(c.count);
        write_level(out, c.ipl);
    }

    void
    format_symmetry(const Records& r, std::uint32_t i, LinePrinter& p) {
        const SymmetryPools& y = r.globals->symmetries;
        const SymmetryRecord& c = y.records[i];
        std::ostream& out = p.stream();
        write_operands(out, 'i', y.variables, c.variable_first, c.variable_count);
        out << " rows=" << c.rows << " width=" << c.width;
        if (c.square)
            out << " square";
        else
            write_values(out, "permutations", y.permutations, c.permutation_first,
                         static_cast<std::size_t>(c.rows) * c.width);
        write_level(out, c.ipl);
    }

    void
    format_table(const Records& r, std::uint32_t i, LinePrinter& p) {
        const LookupModule& lookups = *r.lookups;
        const TableRecord& t = lookups.tables[i];
        std::ostream& out = p.stream();
        p.label(name_of(table_opcode_names, t.opcode));
        const bool boolean = t.variable_type() == ModelVariableType::Boolean;
        write_operands(out, boolean ? 'b' : 'i', lookups.variables, t.variables.first, t.variables.count);
        const std::span<const int> tuples = lookups.tuples[t.tuples];
        switch (t.kind) {
        case ModelTableKind::IntegerDomain:
            out << " in ";
            write_range_pairs(out, tuples.data(), tuples.size() / 2U);
            break;
        case ModelTableKind::IntegerTable:
        case ModelTableKind::BooleanTable: {
            const std::size_t arity = t.variables.count;
            const std::size_t rows = arity == 0 ? 0 : tuples.size() / arity;
            out << " tuples=";
            ListWriter list(out);
            for (std::size_t row = 0; row < rows && list.next(); row++) {
                out << '(';
                for (std::size_t k = 0; k < arity && k <= list_limit; k++) {
                    if (k > 0)
                        out << ' ';
                    if (k == list_limit)
                        out << "...";
                    else
                        out << tuples[row * arity + k];
                }
                out << ')';
            }
            list.close(rows);
            if (t.representation.get() != EPK_AUTO)
                out << " representation=" << name_of(representation_names, t.representation.get());
            break;
        }
        case ModelTableKind::IntegerMember:
            out << " value=i" << t.value;
            break;
        case ModelTableKind::BooleanMember:
            out << " value=b" << t.value;
            break;
        }
        if (t.flags & TableFlag::reified) {
            out << ' ' << name_of(reify_mode_names, t.mode.get()) << ' ';
            if (t.flags & TableFlag::false_control)
                out << 0;
            else if (t.flags & TableFlag::true_control)
                out << 1;
            else
                out << 'b' << t.control.value();
        }
        if (t.flags & TableFlag::optional)
            write_indexes(out, "presences", 'b', lookups.table_presences, t.presence_first, t.variables.count);
        write_level(out, std::to_underlying(t.ipl.get()));
    }

    /**
     * Write the selector state of \a kind at \a state of \a states, if the
     * selector keeps one, and advance \a state past it.
     */
    void
    write_selector_state(std::ostream& out, const ValuePtr<BranchStateStore>& states, std::uint32_t& state,
                         BranchStateKind kind) {
        if (kind == BranchStateKind::None)
            return;
        const std::uint32_t index = state;
        if (state != std::numeric_limits<std::uint32_t>::max())
            state++;
        if (!states || index >= states->selectors.size())
            return;
        if (kind == BranchStateKind::Seed)
            out << " rnd=" << states->selectors[index].random.state();
        else
            out << " decay=" << states->selectors[index].decay;
    }

    /**
     * Write the \a count variable selections of a branch and the state they
     * keep from \a state on, and advance \a state past it.
     */
    void
    write_selections(std::ostream& out, const Records& r, std::uint32_t& state,
                     const unsigned char (&selections)[max_tiebreak_selectors], unsigned int count) {
        count = std::min(count, max_tiebreak_selectors);
        for (unsigned int j = 0; j < count; j++)
            out << (j == 0 ? " var=" : ",") << name_of(variable_selection_names, selections[j]);
        for (unsigned int j = 0; j < count; j++)
            write_selector_state(out, r.branch_states, state, variable_selection_state(selections[j]));
    }

    /// Write the last-conflict size and the kinds of function that
    /// \a functions carries for \a count variable selections, if any.
    template <class Var>
    void
    write_branch_functions(std::ostream& out, const BranchFunctions<Var>* functions, unsigned int count) {
        if (!functions)
            return;
        if (functions->last_conflict > 0)
            out << " lc=" << functions->last_conflict;
        bool merit = false;
        bool tbl = false;
        for (unsigned int j = 0; j < std::min(count, max_tiebreak_selectors); j++) {
            merit = merit || functions->merits[j];
            tbl = tbl || functions->tbls[j];
        }
        const bool present[] = {merit,
                                tbl,
                                static_cast<bool>(functions->value),
                                static_cast<bool>(functions->commit),
                                static_cast<bool>(functions->filter),
                                static_cast<bool>(functions->print),
                                static_cast<bool>(functions->solution_values)};
        const char* const names[] = {"merit", "tbl", "value", "commit", "filter", "print", "solution"};
        const char* separator = " functions=";
        for (std::size_t k = 0; k < std::size(names); k++)
            if (present[k]) {
                out << separator << names[k];
                separator = ",";
            }
    }

    /**
     * Write the LDSB symmetries \a symmetries, if any, of a branching whose
     * positions name the \a letter operands of \a pool from \a first.
     */
    void
    write_branch_symmetries(std::ostream& out, const BranchSymmetries* symmetries, char letter,
                            const Pool<std::uint32_t>& pool, std::size_t first) {
        if (!symmetries)
            return;
        out << " symmetries=";
        if (symmetries->symmetries.empty())
            out << "none";
        const char* separator = "";
        for (const BranchSymmetries::Symmetry& symmetry : symmetries->symmetries) {
            const int* entries = symmetries->entries.data() + symmetry.first;
            out << separator;
            separator = ",";
            switch (symmetry.kind) {
            case BranchSymmetryKind::Variables:
            case BranchSymmetryKind::VariableSequences:
                if (symmetry.kind == BranchSymmetryKind::Variables)
                    out << "variables[";
                else
                    out << "variable-sequences/" << symmetry.sequence_size << '[';
                for (std::uint32_t k = 0; k < symmetry.count; k++)
                    out << (k == 0 ? "" : " ") << letter << pool[first + static_cast<std::size_t>(entries[k])];
                out << ']';
                break;
            case BranchSymmetryKind::Values:
                out << "values{";
                for (std::uint32_t k = 0; k < symmetry.count; k += 2) {
                    out << (k == 0 ? "" : ",") << entries[k];
                    if (entries[k + 1] != entries[k])
                        out << ".." << entries[k + 1];
                }
                out << '}';
                break;
            case BranchSymmetryKind::ValueSequences:
                out << "value-sequences/" << symmetry.sequence_size << '[';
                for (std::uint32_t k = 0; k < symmetry.count; k++)
                    out << (k == 0 ? "" : " ") << entries[k];
                out << ']';
                break;
            }
        }
    }

    void
    format_int_branch(const Records& r, std::uint32_t i, LinePrinter& p) {
        const IntBranchRecord& b = r.int_branches[i];
        std::ostream& out = p.stream();
        write_operands(out, 'i', r.int_branch_variables, b.first, b.count);
        std::uint32_t state = b.state_index;
        write_selections(out, r, state, b.variable_selections, b.variable_count);
        if (is_assignment(b.value_selection))
            out << " assign=" << name_of(int_assign_names, value_code(b.value_selection));
        else
            out << " val=" << name_of(int_value_names, b.value_selection);
        write_selector_state(out, r.branch_states, state, int_value_state(b.value_selection));
        write_branch_functions(out, branch_functions<IntVar>(r, i), b.variable_count);
        write_branch_symmetries(out, branch_symmetries<IntVar>(r, i), 'i', r.int_branch_variables, b.first);
    }

    void
    format_bool_branch(const Records& r, std::uint32_t i, LinePrinter& p) {
        const BoolBranchRecord& b = r.bool_branches[i];
        std::ostream& out = p.stream();
        write_operands(out, 'b', r.bool_branch_variables, b.first, b.count);
        std::uint32_t state = b.state_index;
        write_selections(out, r, state, b.variable_selections, b.variable_count);
        if (is_assignment(b.value_selection))
            out << " assign=" << name_of(bool_assign_names, value_code(b.value_selection));
        else
            out << " val=" << name_of(bool_value_names, b.value_selection);
        write_selector_state(out, r.branch_states, state, bool_value_state(b.value_selection));
        write_branch_functions(out, branch_functions<BoolVar>(r, i), b.variable_count);
        write_branch_symmetries(out, branch_symmetries<BoolVar>(r, i), 'b', r.bool_branch_variables, b.first);
    }

    void
    format_packing_assign(const Records& r, std::uint32_t i, LinePrinter& p) {
        const PackingAssignRecord& a = r.scheduling->packing.assignments[i];
        p.stream() << " producer=packing[" << a.producer << "] assign=" << name_of(int_assign_names, a.selection);
    }

    /// The operation names of ModelOpenIntListUse.
    constexpr const char* const open_list_use_names[] = {"distinct", "extensional", "branch", "rel", "precede",
                                                         "sequence", "sliding-sum", "min",    "max"};
    static_assert(std::size(open_list_use_names) == enum_count(ModelOpenIntListUse::Max));

    /// Write the window \a w of a sequence or sliding sum.
    void
    write_open_list_window(std::ostream& out, const OpenListWindow& w) {
        out << " q=" << w.width << " l=" << w.lower << " u=" << w.upper;
    }

    void
    format_open_int_list(const Records& r, std::uint32_t i, LinePrinter& p) {
        const OpenListStore& lists = *r.open_lists;
        const OpenListRecord& o = lists.records[i];
        std::ostream& out = p.stream();
        out << " list" << o.list << ' ' << name_of(open_list_use_names, o.use);
        switch (o.use) {
        case ModelOpenIntListUse::Distinct:
            break;
        case ModelOpenIntListUse::Extensional: {
            const DFA& dfa = lists.automata[o.payload];
            out << " states=" << dfa.n_states() << " transitions=" << dfa.n_transitions();
            break;
        }
        case ModelOpenIntListUse::Branch:
            if (o.type == ModelVariableType::Boolean) {
                const OpenListBranch<BoolVar>& b = lists.bool_branches[o.payload];
                std::uint32_t state = b.state_index;
                write_selections(out, r, state, b.variable_selections, b.variable_count);
                out << " val=" << name_of(bool_value_names, b.value_selection);
                write_selector_state(out, r.branch_states, state, bool_value_state(b.value_selection));
                write_branch_functions(out, b.functions.get(), b.variable_count);
            } else {
                const OpenListBranch<IntVar>& b = lists.branches[o.payload];
                std::uint32_t state = b.state_index;
                write_selections(out, r, state, b.variable_selections, b.variable_count);
                out << " val=" << name_of(int_value_names, b.value_selection);
                write_selector_state(out, r.branch_states, state, int_value_state(b.value_selection));
                write_branch_functions(out, b.functions.get(), b.variable_count);
            }
            break;
        case ModelOpenIntListUse::Rel:
            out << ' ' << name_of(int_relation_names, o.payload);
            break;
        case ModelOpenIntListUse::Precede: {
            const IntArgs& values = lists.precedences[o.payload];
            out << " values=[";
            for (int k = 0; k < values.size(); k++)
                out << (k == 0 ? "" : " ") << values[k];
            out << ']';
            break;
        }
        case ModelOpenIntListUse::Sequence:
            out << " values=";
            write_int_set(out, lists.sequences[o.payload].values);
            write_open_list_window(out, lists.sequences[o.payload].window);
            break;
        case ModelOpenIntListUse::SlidingSum:
            write_open_list_window(out, lists.sliding_sums[o.payload]);
            break;
        case ModelOpenIntListUse::Min:
        case ModelOpenIntListUse::Max:
            out << " result=i" << lists.results[o.payload];
            break;
        }
        write_level(out, o.ipl);
    }

    /// Write the name and dependencies of custom record \a i.
    void
    write_custom(const Records& r, std::uint32_t i, std::ostream& out) {
        const CustomStore& custom = *r.custom;
        out << " \"" << custom.callbacks[i]->name << '"';
        write_custom_dependencies(out, custom, custom.records[i]);
    }

    void
    format_custom(const Records& r, std::uint32_t i, LinePrinter& p) {
        write_custom(r, i, p.stream());
    }

    void
    format_branch_object(const Records& r, std::uint32_t i, LinePrinter& p) {
        const CustomStore& custom = *r.custom;
        const BranchObjectRecord& b = custom.branch_objects[i];
        std::ostream& out = p.stream();
        p.label(name_of(branch_object_names, b.kind));
        if (is_bool_branch_object(b.kind))
            write_operands(out, 'b', custom.bool_dependencies, b.first, b.count);
        else
            write_operands(out, 'i', custom.int_dependencies, b.first, b.count);
        if (b.kind != BranchObjectKind::IntCHB && b.kind != BranchObjectKind::BoolCHB)
            out << " decay=" << b.decay;
    }

    /// The print label of one trace kind and the letter of its variables.
    struct TraceName {
        const char* label;
        char letter;
    };

    /// Return the print name of a \a kind trace.
    TraceName
    trace_name(TraceKind kind) noexcept {
        switch (kind) {
        case TraceKind::Integer:
            return {"int", 'i'};
        case TraceKind::Boolean:
            return {"bool", 'b'};
#ifdef GECODE_HAS_FLOAT_VARS
        case TraceKind::Float:
            return {"float", 'f'};
#endif
#ifdef GECODE_HAS_SET_VARS
        case TraceKind::Set:
            return {"set", 's'};
#endif
        case TraceKind::General:
            break;
        }
        return {"general", ' '};
    }

    void
    format_trace(const Records& r, std::uint32_t i, LinePrinter& p) {
        const CustomStore& custom = *r.custom;
        const TraceRecord& t = custom.traces[i];
        const TraceName name = trace_name(t.kind);
        std::ostream& out = p.stream();
        p.label(name.label);
        if (const Pool<std::uint32_t>* traced = trace_dependencies(custom, t.kind))
            write_operands(out, name.letter, *traced, t.first, t.count);
        out << " events=" << t.events;
    }

    void
    format_bool_expression(const Records& r, std::uint32_t i, LinePrinter& p) {
        const BoolExpressionRecord& e = r.core->bool_expressions[i];
        std::ostream& out = p.stream();
        ExpressionWriter writer(out);
        p.label(name_of(bool_expression_use_names, e.use));
        out << ' ';
        switch (e.use) {
        case BoolExpressionUse::Post:
            writer.boolean(e.expression);
            break;
        case BoolExpressionUse::Materialize:
            out << 'b' << e.result << " = ";
            writer.boolean(e.expression);
            break;
        case BoolExpressionUse::Reify:
            writer.boolean(e.expression);
            out << ' ' << name_of(reify_mode_names, e.mode) << ' ';
            write_control(out, e.literal, e.control);
            break;
        }
    }

    void
    format_int_expression(const Records& r, std::uint32_t i, LinePrinter& p) {
        const IntExpressionRecord& e = r.core->int_expressions[i];
        std::ostream& out = p.stream();
        ExpressionWriter writer(out);
        p.label(name_of(int_expression_use_names, e.use));
        out << ' ';
        switch (e.use) {
        case IntExpressionUse::Materialize:
            out << 'i' << e.result << " = ";
            writer.integer(e.left);
            break;
        case IntExpressionUse::Relation:
            writer.int_relation(e.left, e.relation, e.right);
            break;
        case IntExpressionUse::Reify:
            writer.int_relation(e.left, e.relation, e.right);
            out << ' ' << name_of(reify_mode_names, e.mode) << ' ';
            write_control(out, e.literal, e.control);
            break;
        }
    }

#ifdef GECODE_HAS_FLOAT_VARS
    void
    format_float_expression(const Records& r, std::uint32_t i, LinePrinter& p) {
        const FloatExpressionRecord& e = r.floats->expressions[i];
        std::ostream& out = p.stream();
        ExpressionWriter writer(out);
        p.label(name_of(float_expression_use_names, e.use));
        out << ' ';
        switch (e.use) {
        case FloatExpressionUse::Materialize:
            out << 'f' << e.result << " = ";
            writer.floating(e.left);
            break;
        case FloatExpressionUse::Relation:
            writer.float_relation(e.left, e.relation, e.right);
            break;
        case FloatExpressionUse::Reify:
            writer.float_relation(e.left, e.relation, e.right);
            out << ' ' << name_of(reify_mode_names, e.mode) << ' ';
            write_control(out, e.literal, e.control);
            break;
        }
    }

    void
    format_float_branch(const Records& r, std::uint32_t i, LinePrinter& p) {
        const FloatModule& floats = *r.floats;
        const FloatBranchRecord& b = floats.branches[i];
        std::ostream& out = p.stream();
        write_operands(out, 'f', floats.branch_variables, b.first, b.count);
        std::uint32_t state = b.state_index;
        write_selections(out, r, state, b.variable_selections, b.variable_count);
        if (is_assignment(b.value_selection))
            out << " assign=" << name_of(float_assign_names, value_code(b.value_selection));
        else
            out << " val=" << name_of(float_value_names, b.value_selection);
        write_selector_state(out, r.branch_states, state, float_value_state(b.value_selection));
        write_branch_functions(out, branch_functions<FloatVar>(r, i), b.variable_count);
        if (b.completion)
            out << " completion";
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    void
    format_set_expression(const Records& r, std::uint32_t i, LinePrinter& p) {
        const SetExpressionRecord& e = r.sets->expressions[i];
        std::ostream& out = p.stream();
        ExpressionWriter writer(out);
        p.label(name_of(set_expression_use_names, e.use));
        out << ' ';
        switch (e.use) {
        case SetExpressionUse::Materialize:
            out << 's' << e.result << " = ";
            writer.set(e.left);
            break;
        case SetExpressionUse::Relation:
            writer.set_relation(e.left, e.relation, e.right);
            break;
        case SetExpressionUse::Reify:
            writer.set_relation(e.left, e.relation, e.right);
            out << ' ' << name_of(reify_mode_names, e.mode) << ' ';
            write_control(out, e.literal, e.control);
            break;
        }
    }

    void
    format_set_global(const Records& r, std::uint32_t i, LinePrinter& p) {
        const SetGlobalPools& g = r.sets->globals;
        const SetGlobalRecord& c = g.records[i];
        std::ostream& out = p.stream();
        p.label(name_of(set_global_names, c.kind));
        if (c.kind == SetGlobalKind::Count) {
            // A variable count value is the last set, its result the integer.
            const bool constant = c.flags & SetGlobalFlag::constant_sets;
            const std::uint32_t sets = constant || c.set_count == 0 ? c.set_count : c.set_count - 1U;
            write_operands(out, 's', g.sets, c.set_first, sets);
            out << " value=";
            if (constant)
                write_range_pairs(out, g.values.data() + c.value_first, c.value_count / 2U);
            else if (sets < c.set_count)
                out << 's' << g.sets[c.set_first + sets];
            out << ' ' << name_of(int_relation_names, c.relation) << ' ';
            if (c.flags & SetGlobalFlag::constant_result) {
                if (c.bound_count > 0)
                    out << g.bounds[c.bound_first];
            } else if (c.int_count > 0) {
                out << 'i' << g.integers[c.int_first];
            }
        } else {
            write_operands(out, 's', g.sets, c.set_first, c.set_count);
            if (c.int_count > 0)
                write_indexes(out, "ints", 'i', g.integers, c.int_first, c.int_count);
            if (c.value_count > 0)
                write_values(out, "values", g.values, c.value_first, c.value_count);
            if (c.bound_count > 0)
                write_values(out, "bounds", g.bounds, c.bound_first, c.bound_count);
        }
        if (c.flags & SetGlobalFlag::reified)
            write_reification(out, c.mode,
                              (c.flags & SetGlobalFlag::control_literal)
                                  ? (c.flags & SetGlobalFlag::control_literal_value) >>
                                        SetGlobalFlag::control_literal_value_shift
                                  : 0U,
                              c.control);
        if (c.flags & SetGlobalFlag::closed)
            out << " closed";
        write_level(out, c.ipl);
    }

    void
    format_set_branch(const Records& r, std::uint32_t i, LinePrinter& p) {
        const SetModule& sets = *r.sets;
        const SetBranchRecord& b = sets.branches[i];
        std::ostream& out = p.stream();
        write_operands(out, 's', sets.branch_variables, b.first, b.count);
        std::uint32_t state = b.state_index;
        write_selections(out, r, state, b.variable_selections, b.variable_count);
        if (is_assignment(b.value_selection))
            out << " assign=" << name_of(set_assign_names, value_code(b.value_selection));
        else
            out << " val=" << name_of(set_value_names, b.value_selection);
        write_selector_state(out, r.branch_states, state, set_value_state(b.value_selection));
        write_branch_functions(out, branch_functions<SetVar>(r, i), b.variable_count);
        write_branch_symmetries(out, branch_symmetries<SetVar>(r, i), 's', sets.branch_variables, b.first);
        if (b.completion)
            out << " completion";
    }
#endif
    //@}

    /// The name and formatter of the records of one operation kind.
    struct FamilyFormat {
        OperationKind kind;
        const char* name;
        FormatFunction format;
    };

    using K = OperationKind;

    /// The format of every family, in OperationKind order.
    constexpr FamilyFormat family_formats[] = {
        {K::Linear, "linear", format_linear},
        {K::BoolLinear, "bool-linear", format_described<K::BoolLinear, no_summary>},
        {K::BoolRelation, "bool-relation", format_described<K::BoolRelation, bool_relation_label>},
        {K::BoolExpression, "bool-expr", format_bool_expression},
        {K::IntExpression, "int-expr", format_int_expression},
#ifdef GECODE_HAS_FLOAT_VARS
        {K::FloatExpression, "float-expr", format_float_expression},
#endif
        {K::BoolConnective, "bool-connective", format_described<K::BoolConnective, bool_connective_label>},
        {K::BoolAggregate, "bool-aggregate", format_described<K::BoolAggregate, bool_aggregate_label>},
        {K::RawBoolClause, "raw-clause", format_raw_clause},
        {K::Distinct, "distinct", format_distinct},
        {K::Clause, "clause", format_described<K::Clause, clause_label>},
        {K::Reified, "reified", format_reified},
        {K::Bool2Int, "bool2int", format_bool2int},
        {K::Channel, "channel", format_described<K::Channel, channel_label>},
        {K::ArrayChannel, "array-channel", format_described<K::ArrayChannel, array_channel_label>},
        {K::Regular, "regular", format_regular},
        {K::RegularNfa, "regular-nfa", format_regular_nfa},
        {K::RawCostRegular, "raw-cost-regular", format_cost_regular},
        {K::CostRegular, "cost-regular", format_cost_regular},
        {K::Extensional, "extensional", format_extensional},
        {K::IntBranch, "branch-int", format_int_branch},
        {K::BoolBranch, "branch-bool", format_bool_branch},
        {K::Element, "element", format_described<K::Element, element_label>},
        {K::Element2D, "element2d", format_described<K::Element2D, element2d_label>},
        {K::Table, "table", format_table},
        {K::IntArithmetic, "int-arithmetic", format_described<K::IntArithmetic, int_arithmetic_label>},
        {K::IntIte, "ite", format_described<K::IntIte, no_summary>},
        {K::IntFactor, "int-factor", format_described<K::IntFactor, int_factor_label>},
        {K::Extrema, "extrema", format_described<K::Extrema, extrema_label>},
        {K::Distance, "distance", format_distance},
        {K::IntGlobal, "int-global", format_int_global},
        {K::CountGlobal, "count-global", format_count_global},
        {K::NetworkFlow, "network-flow", format_network_flow},
        {K::Reachability, "reachability", format_reachability},
        {K::Tree, "tree", format_tree},
        {K::WeightedTree, "weighted-tree", format_weighted_tree},
        {K::Path, "path", format_path},
        {K::Steiner, "steiner", format_steiner},
        {K::Packing, "packing", format_described<K::Packing, packing_label>},
        {K::PackingAssign, "packing-assign", format_packing_assign},
        {K::ArrayUpdate, "array-update", format_array_update},
        {K::UnaryScheduling, "unary", format_described<K::UnaryScheduling, no_summary>},
        {K::CumulativeScheduling, "cumulative", format_described<K::CumulativeScheduling, cumulative_label>},
        {K::SpanScheduling, "span", format_span},
        {K::Order, "order", format_described<K::Order, order_label>},
        {K::Symmetry, "symmetry", format_symmetry},
        {K::CustomPropagator, "custom-propagator", format_custom},
        {K::CustomBrancher, "custom-brancher", format_custom},
        {K::BranchObject, "branch-object", format_branch_object},
        {K::Trace, "trace", format_trace},
        {K::OpenIntList, "open-int-list", format_open_int_list},
#ifdef GECODE_HAS_FLOAT_VARS
        {K::FloatRelation, "float-relation", format_described<K::FloatRelation, float_relation_label>},
        {K::FloatLinear, "float-linear", format_described<K::FloatLinear, float_linear_label>},
        {K::FloatArithmetic, "float-arithmetic", format_described<K::FloatArithmetic, float_arithmetic_label>},
        {K::FloatArray, "float-array", format_described<K::FloatArray, float_array_label>},
        {K::FloatOrder, "float-order", format_described<K::FloatOrder, float_order_label>},
        {K::FloatPiecewise, "float-piecewise", format_described<K::FloatPiecewise, piecewise_label>},
        {K::FloatConditional, "float-conditional", format_described<K::FloatConditional, conditional_label>},
        {K::FloatNeural, "float-neural", format_described<K::FloatNeural, neural_label>},
        {K::FloatChannel, "float-channel", format_described<K::FloatChannel, no_summary>},
        {K::FloatBranch, "branch-float", format_float_branch},
#endif
#ifdef GECODE_HAS_SET_VARS
        {K::Set, "set", format_described<K::Set, set_label>},
        {K::SetGlobal, "set-global", format_set_global},
        {K::SetArray, "set-array", format_described<K::SetArray, set_array_label>},
        {K::SetChannel, "set-channel", format_described<K::SetChannel, set_channel_label>},
        {K::SetBranch, "branch-set", format_set_branch},
        {K::SetExpression, "set-expr", format_set_expression},
#endif
    };

    /// Whether family_formats has one named row per kind, in kind order. The
    /// format field is not tested: GCC's UBSan cannot fold a null test of a
    /// function pointer.
    constexpr bool
    covers_every_kind() {
        if (std::size(family_formats) != operation_kind_count)
            return false;
        for (std::size_t i = 0; i < std::size(family_formats); i++)
            if (static_cast<std::size_t>(family_formats[i].kind) != i || family_formats[i].name == nullptr)
                return false;
        return true;
    }
    static_assert(covers_every_kind(), "every operation kind needs a family format, in kind order");

    /// \name Sections
    //@{
    /// Whether variable \a i is retained under the retention bits \a bits.
    bool
    retained(const ValuePtr<BitPool>& bits, std::size_t i) {
        return !bits || (i < bits->size() && (*bits)[i]);
    }

    /**
     * Write one line per run of consecutive variables of \a domains whose
     * domains \a same considers equal and whose retention agrees, with the
     * domain written by \a write.
     */
    template <class Domains, class Same, class Write>
    void
    write_variable_runs(std::ostream& out, char letter, const Domains& domains, const ValuePtr<BitPool>& bits,
                        Same same, Write write) {
        const std::size_t n = domains.size();
        std::size_t first = 0;
        while (first < n) {
            const bool kept = retained(bits, first);
            std::size_t last = first;
            while (last + 1 < n && retained(bits, last + 1) == kept && same(domains[first], domains[last + 1]))
                ++last;
            out << "  " << letter << first;
            if (last > first)
                out << ".." << letter << last;
            out << " in ";
            write(domains[first]);
            if (!kept)
                out << " aux";
            out << '\n';
            first = last + 1;
        }
    }

#ifdef GECODE_HAS_SET_VARS
    /// Whether the set domains \a a and \a b of \a sets are equal.
    bool
    same_set_domain(const SetModule& sets, const SetDomain& a, const SetDomain& b) {
        if (a.glb_ranges != b.glb_ranges || a.lub_ranges != b.lub_ranges || a.card_min != b.card_min ||
            a.card_max != b.card_max)
            return false;
        const std::size_t ints = 2U * (static_cast<std::size_t>(a.glb_ranges) + a.lub_ranges);
        for (std::size_t i = 0; i < ints; i++)
            if (sets.bounds[a.first + i] != sets.bounds[b.first + i])
                return false;
        return true;
    }
#endif

    /// Write open-list declaration \a declaration with index \a i.
    void
    write_open_list_declaration(std::ostream& out, std::size_t i, const OpenListDeclaration& declaration) {
        out << "  list" << i;
        bool transition = false;
        if (const auto* source = std::get_if<OpenBoolListSource>(&declaration.source)) {
            out << " bool" << (source->factory ? " factory" : "");
            transition = source->transition != nullptr;
        } else {
            const auto& int_source = std::get<OpenIntListSource>(declaration.source);
            if (const auto* domain = std::get_if<IntSet>(&int_source.positions)) {
                out << " in ";
                write_int_set(out, *domain);
            } else if (std::holds_alternative<std::shared_ptr<const OpenIntVarList::Domain>>(int_source.positions)) {
                out << " domain-function";
            } else {
                out << " factory";
            }
            transition = int_source.transition != nullptr;
        }
        out << " max " << declaration.max;
        if (transition)
            out << " transition";
        out << '\n';
    }

    void
    write_variables(std::ostream& out, const Records& r) {
        std::size_t count = r.int_domains.size() + r.bool_domains.size();
#ifdef GECODE_HAS_FLOAT_VARS
        if (r.floats)
            count += r.floats->domains.size();
#endif
#ifdef GECODE_HAS_SET_VARS
        if (r.sets)
            count += r.sets->domains.size();
#endif
        if (count == 0) {
            out << "variables: none\n";
            return;
        }
        out << "variables:\n";
        write_variable_runs(
            out, 'i', r.int_domains, r.int_retained,
            [](const IntDomain& a, const IntDomain& b) { return a.min == b.min && a.max == b.max; },
            [&out](const IntDomain& d) { out << d.min << ".." << d.max; });
        write_variable_runs(
            out, 'b', r.bool_domains, r.bool_retained,
            [](const BoolDomain& a, const BoolDomain& b) { return a.min == b.min && a.max == b.max; },
            [&out](const BoolDomain& d) { out << +d.min << ".." << +d.max; });
#ifdef GECODE_HAS_FLOAT_VARS
        if (r.floats)
            write_variable_runs(
                out, 'f', r.floats->domains, r.float_retained,
                [](const FloatDomain& a, const FloatDomain& b) { return a.min == b.min && a.max == b.max; },
                [&out](const FloatDomain& d) { out << '[' << d.min << ", " << d.max << ']'; });
#endif
#ifdef GECODE_HAS_SET_VARS
        if (r.sets) {
            const SetModule& sets = *r.sets;
            write_variable_runs(
                out, 's', sets.domains, r.set_retained,
                [&sets](const SetDomain& a, const SetDomain& b) { return same_set_domain(sets, a, b); },
                [&out, &sets](const SetDomain& d) {
                    write_range_pairs(out, sets.bounds.data() + d.first, d.glb_ranges);
                    out << "..";
                    write_range_pairs(out, sets.bounds.data() + d.first + 2U * d.glb_ranges, d.lub_ranges);
                    out << " card " << d.card_min << ".." << d.card_max;
                });
        }
#endif
        if (r.open_lists)
            for (std::size_t i = 0; i < r.open_lists->declarations.size(); i++) {
                write_open_list_declaration(out, i, r.open_lists->declarations[i]);
            }
    }

    void
    write_operations(std::ostream& out, const Records& r) {
        if (r.operations.empty()) {
            out << "operations: none\n";
            return;
        }
        out << "operations:\n";
        for (std::size_t k = 0; k < r.operations.size(); k++) {
            const Operation& op = r.operations[k];
            const FamilyFormat& family = family_formats[code_of(op.kind)];
            out << "  #" << k << ' ' << family.name;
            LinePrinter line(out);
            family.format(r, op.index, line);
            line.finish();
        }
    }

    void
    write_objective(std::ostream& out, const Records& r) {
        const Objective& objective = r.objective;
        out << "objective: ";
        const char* sense = name_of(sense_names, objective.sense);
        switch (objective.kind) {
        case ObjectiveKind::None:
            out << "none";
            break;
        case ObjectiveKind::Pending: {
            out << sense << " pending ";
            ExpressionWriter writer(out);
            const auto& expressions = *objective.expressions;
            for (std::size_t i = 0; i < expressions.size(); i++) {
                if (i == list_limit) {
                    out << ", ... (" << expressions.size() << " total)";
                    break;
                }
                if (i > 0)
                    out << ", ";
                writer.integer(expressions[i]);
            }
            break;
        }
        case ObjectiveKind::Integer:
        case ObjectiveKind::Lexicographic: {
            out << sense;
            if (objective.kind == ObjectiveKind::Lexicographic)
                out << " lex";
            const auto& records = *objective.records;
            ExpressionWriter writer(out);
            for (std::size_t i = 0; i < records.size(); i++) {
                if (i == list_limit) {
                    out << ", ... (" << records.size() << " total)";
                    break;
                }
                out << (i > 0 ? ", " : " ");
                writer.affine(records[i].terms, records[i].constant);
            }
            break;
        }
        case ObjectiveKind::Float:
            out << sense << " f" << objective.float_variable;
#ifdef GECODE_HAS_FLOAT_VARS
            if (objective.float_step > 0.0)
                out << " step " << objective.float_step;
#endif
            break;
        case ObjectiveKind::Custom:
            out << "custom";
            write_objective_dependencies(out, *objective.custom);
            break;
        }
        out << '\n';
    }

    /// Write the text \a first to \a first + \a count, quoted and truncated.
    void
    write_text(std::ostream& out, const char* first, std::size_t count) {
        out << '"';
        for (std::size_t i = 0; i < count && i < text_limit; i++)
            switch (first[i]) {
            case '\n':
                out << "\\n";
                break;
            case '\t':
                out << "\\t";
                break;
            case '"':
                out << "\\\"";
                break;
            case '\\':
                out << "\\\\";
                break;
            default:
                out << first[i];
                break;
            }
        out << '"';
        if (count > text_limit)
            out << " ... (" << count << " characters)";
    }

    /// The family letter of the variables of output kind \a kind.
    char
    output_letter(ModelOutputKind kind) {
        switch (kind) {
        case ModelOutputKind::BoolScalar:
        case ModelOutputKind::BoolArray:
            return 'b';
        case ModelOutputKind::SetScalar:
        case ModelOutputKind::SetArray:
            return 's';
#ifdef GECODE_HAS_FLOAT_VARS
        case ModelOutputKind::FloatScalar:
        case ModelOutputKind::FloatArray:
            return 'f';
#endif
        default:
            return 'i';
        }
    }

    void
    write_segment(std::ostream& out, const OutputStore& output, const ModelOutputSegment& segment) {
        out << "  " << name_of(output_names, segment.kind);
        switch (segment.kind) {
        case ModelOutputKind::Text:
            out << ' ';
            write_text(out, output.text.data() + segment.first, segment.columns);
            return;
        case ModelOutputKind::Callback:
            out << " \"" << output.callbacks[segment.first]->name << '"';
            write_output_dependencies(out, output, output.callback_records[segment.first]);
            return;
        case ModelOutputKind::OpenIntList:
        case ModelOutputKind::OpenBoolList:
            out << " list" << segment.first;
            return;
        case ModelOutputKind::IntScalar:
        case ModelOutputKind::BoolScalar:
        case ModelOutputKind::SetScalar:
#ifdef GECODE_HAS_FLOAT_VARS
        case ModelOutputKind::FloatScalar:
#endif
            out << ' ' << output_letter(segment.kind) << segment.first;
            return;
        default:
            break;
        }
        const bool grid = segment.kind == ModelOutputKind::IntGrid &&
                          segment.stride == OutputStore::explicit_grid_stride && segment.rows != 0 &&
                          segment.columns != 0 && output.grid_indexes;
        const char letter = output_letter(segment.kind);
        out << ' ' << segment.rows << 'x' << segment.columns << ' ';
        ListWriter list(out);
        const auto total = static_cast<std::uint64_t>(segment.rows) * segment.columns;
        for (std::uint64_t i = 0; i < total && list.next(); i++) {
            const auto row = i / segment.columns;
            const auto column = i % segment.columns;
            const auto index = grid
                                   ? output.grid_indexes->cells[output.grid_indexes->rows[segment.first + row] + column]
                                   : segment.first + row * segment.stride + column;
            out << letter << index;
        }
        list.close(total);
    }

    void
    write_output(std::ostream& out, const Records& r) {
        if (!r.output || r.output->segments.empty()) {
            out << "output: none\n";
            return;
        }
        out << "output:\n";
        for (const ModelOutputSegment& segment : r.output->segments) {
            write_segment(out, *r.output, segment);
            out << '\n';
        }
    }

    void
    write_relaxation(std::ostream& out, const Records& r) {
        out << "relax: ";
        if (!r.restart_relaxation) {
            out << "none\n";
            return;
        }
        ListWriter list(out);
        add_indexes(list, out, 'i', *r.restart_relaxation, 0, r.restart_relaxation->size());
        list.close();
        out << '\n';
    }

    /// Write the variable and operation counts of \a r, ending the heading.
    void
    write_counts(std::ostream& out, const Records& r) {
        out << ": " << r.int_domains.size() << " int, " << r.bool_domains.size() << " bool, ";
#ifdef GECODE_HAS_FLOAT_VARS
        out << (r.floats ? r.floats->domains.size() : 0U) << " float, ";
#endif
#ifdef GECODE_HAS_SET_VARS
        out << (r.sets ? r.sets->domains.size() : 0U) << " set, ";
#endif
        if (r.open_lists) {
            std::size_t bool_lists = 0;
            for (const OpenListDeclaration& declaration : r.open_lists->declarations)
                bool_lists += declaration.type() == ModelVariableType::Boolean ? 1U : 0U;
            const std::size_t int_lists = r.open_lists->declarations.size() - bool_lists;
            if (int_lists > 0)
                out << int_lists << " open-int-list, ";
            if (bool_lists > 0)
                out << bool_lists << " open-bool-list, ";
        }
        out << r.operations.size() << " operations\n";
    }

    /// Write the sections of \a r, with the Boolean views \a views if any.
    void
    write_records(std::ostream& out, const Records& r, const Pool<Bool2IntView>* views) {
        write_variables(out, r);
        if (views && !views->empty()) {
            out << "views:\n";
            for (const Bool2IntView& view : *views)
                out << "  i" << view.integer << " = b" << view.boolean << '\n';
        }
        write_operations(out, r);
        write_objective(out, r);
        write_output(out, r);
        write_relaxation(out, r);
    }
    //@}

}} // namespace Gecode::ModelDetail

namespace Gecode {

    void
    print(std::ostream& out, const Model& model) {
        using namespace ModelDetail;
        const Store& s = construction_store(Access::store(model), "print(Model)");
        out << "model";
        write_counts(out, s);
        write_records(out, s, nullptr);
    }

    void
    print(std::ostream& out, const CompiledModel& model) {
        using namespace ModelDetail;
        const auto& store = Access::store(model);
        if (!store)
            throw ModelInvalidState("print(CompiledModel): empty compiled model");
        out << "compiled model " << name_of(level_names, model.level());
        write_counts(out, *store);
        out << "passes:";
        const std::vector<std::string> passes = model.pass_names();
        if (passes.empty())
            out << " none";
        for (const std::string& pass : passes)
            out << ' ' << pass;
        out << '\n';
        write_records(out, *store, &store->artifact.bool2int_views);
    }

    void
    ModelDetail::print_pass_dump(std::ostream& out, const Records& r, const Pool<Bool2IntView>& views, DumpPhase phase,
                                 const std::string& key) {
        out << "model " << (phase == DumpPhase::Before ? "before" : "after") << " pass " << key;
        write_counts(out, r);
        write_records(out, r, &views);
    }

} // namespace Gecode

// STATISTICS: model-any
