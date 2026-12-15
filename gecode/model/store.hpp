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
#ifndef GECODE_MODEL_STORE_HPP
#define GECODE_MODEL_STORE_HPP

#include <gecode/model.hh>
#include <gecode/model/access.hpp>
#include <gecode/model/passes.hh>
#include <gecode/model/record-kinds.hh>
#include <gecode/model/pool.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <mutex>
#include <limits>
#include <optional>
#include <stdexcept>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>

namespace Gecode::ModelDetail {

    /// An enumerator of \a E stored in one byte.
    template <class E>
    class Packed {
        unsigned char _value = 0;

    public:
        constexpr Packed() noexcept = default;
        constexpr Packed(E value) noexcept : _value(static_cast<unsigned char>(value)) {}
        constexpr E
        get() const noexcept {
            return static_cast<E>(_value);
        }
    };

    /**
     * \name Selector codes of the branch records
     *
     * Branch records store native selection codes, shared by all families.
     * Selector state follows the state index: one BranchSelectorState per
     * variable selector with decay or generator, then one for the value.
     */
    //@{
    /// The most variable selectors of a tiebreak.
    constexpr unsigned int max_tiebreak_selectors = 4;

    /// The state that a selector keeps.
    enum class BranchStateKind : unsigned char { None, Decay, Seed };

    /// Return the state that variable selection \a selection keeps.
    constexpr BranchStateKind
    variable_selection_state(unsigned char selection) {
        switch (static_cast<IntVarBranch::Select>(selection)) {
        case IntVarBranch::SEL_RND:
            return BranchStateKind::Seed;
        case IntVarBranch::SEL_AFC_MIN:
        case IntVarBranch::SEL_AFC_MAX:
        case IntVarBranch::SEL_ACTION_MIN:
        case IntVarBranch::SEL_ACTION_MAX:
        case IntVarBranch::SEL_AFC_SIZE_MIN:
        case IntVarBranch::SEL_AFC_SIZE_MAX:
        case IntVarBranch::SEL_ACTION_SIZE_MIN:
        case IntVarBranch::SEL_ACTION_SIZE_MAX:
            return BranchStateKind::Decay;
        default:
            return BranchStateKind::None;
        }
    }
    /// Whether variable selection \a selection reads AFC, action or CHB.
    constexpr bool
    is_activity_selection(unsigned char selection) {
        switch (static_cast<IntVarBranch::Select>(selection)) {
        case IntVarBranch::SEL_AFC_MIN:
        case IntVarBranch::SEL_AFC_MAX:
        case IntVarBranch::SEL_ACTION_MIN:
        case IntVarBranch::SEL_ACTION_MAX:
        case IntVarBranch::SEL_CHB_MIN:
        case IntVarBranch::SEL_CHB_MAX:
        case IntVarBranch::SEL_AFC_SIZE_MIN:
        case IntVarBranch::SEL_AFC_SIZE_MAX:
        case IntVarBranch::SEL_ACTION_SIZE_MIN:
        case IntVarBranch::SEL_ACTION_SIZE_MAX:
        case IntVarBranch::SEL_CHB_SIZE_MIN:
        case IntVarBranch::SEL_CHB_SIZE_MAX:
            return true;
        default:
            return false;
        }
    }
    /// Whether variable selection \a selection selects by a merit function.
    constexpr bool
    is_merit_selection(unsigned char selection) {
        return selection == std::to_underlying(IntVarBranch::SEL_MERIT_MIN) ||
               selection == std::to_underlying(IntVarBranch::SEL_MERIT_MAX);
    }
    static_assert(std::to_underlying(BoolVarBranch::SEL_CHB_MAX) == std::to_underlying(IntVarBranch::SEL_CHB_MAX));
    static_assert(std::to_underlying(BoolVarBranch::SEL_MERIT_MIN) == std::to_underlying(IntVarBranch::SEL_MERIT_MIN));
    static_assert(std::to_underlying(BoolVarBranch::SEL_MERIT_MAX) == std::to_underlying(IntVarBranch::SEL_MERIT_MAX));
#ifdef GECODE_HAS_SET_VARS
    static_assert(std::to_underlying(SetVarBranch::SEL_CHB_SIZE_MAX) ==
                  std::to_underlying(IntVarBranch::SEL_CHB_SIZE_MAX));
    static_assert(std::to_underlying(SetVarBranch::SEL_MERIT_MIN) == std::to_underlying(IntVarBranch::SEL_MERIT_MIN));
    static_assert(std::to_underlying(SetVarBranch::SEL_MERIT_MAX) == std::to_underlying(IntVarBranch::SEL_MERIT_MAX));
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    static_assert(std::to_underlying(FloatVarBranch::SEL_CHB_SIZE_MAX) ==
                  std::to_underlying(IntVarBranch::SEL_CHB_SIZE_MAX));
    static_assert(std::to_underlying(FloatVarBranch::SEL_MERIT_MIN) == std::to_underlying(IntVarBranch::SEL_MERIT_MIN));
    static_assert(std::to_underlying(FloatVarBranch::SEL_MERIT_MAX) == std::to_underlying(IntVarBranch::SEL_MERIT_MAX));
#endif

    /// Value-selection flag of an assignment branch record.
    constexpr unsigned char assign_flag = 0x80;
    /// Whether value selection \a selection is an assignment.
    constexpr bool
    is_assignment(unsigned char selection) {
        return (selection & assign_flag) != 0;
    }
    /// Return the native code of value selection \a selection.
    constexpr unsigned char
    value_code(unsigned char selection) {
        return static_cast<unsigned char>(selection & ~assign_flag);
    }
    static_assert(std::to_underlying(BoolAssign::SEL_RND) == std::to_underlying(BoolValBranch::SEL_RND));
    static_assert(std::to_underlying(BoolAssign::SEL_VAL_COMMIT) == std::to_underlying(BoolValBranch::SEL_VAL_COMMIT));
#ifdef GECODE_HAS_SET_VARS
    static_assert(std::to_underlying(SetAssign::SEL_RND_INC) == std::to_underlying(SetValBranch::SEL_RND_INC));
    static_assert(std::to_underlying(SetAssign::SEL_RND_EXC) == std::to_underlying(SetValBranch::SEL_RND_EXC));
    static_assert(std::to_underlying(SetAssign::SEL_VAL_COMMIT) == std::to_underlying(SetValBranch::SEL_VAL_COMMIT));
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    static_assert(std::to_underlying(FloatAssign::SEL_RND) == std::to_underlying(FloatValBranch::SEL_SPLIT_RND));
    static_assert(std::to_underlying(FloatAssign::SEL_VAL_COMMIT) ==
                  std::to_underlying(FloatValBranch::SEL_VAL_COMMIT));
#endif
    //@}

    struct CompileDiagnostics {
        std::uint32_t distinct_cliques = 0;
        std::uint32_t replaced_disequalities = 0;
        std::uint32_t lifted_cumulative_groups = 0;
        std::uint32_t lifted_cumulative_covers = 0;
        std::uint32_t lifted_cumulative_proof_states = 0;
        std::uint32_t lifted_cumulative_max_proof_states = 0;
        std::uint32_t lifted_cumulative_cover_budget_exits = 0;
        std::uint32_t lifted_cumulative_proof_failures = 0;
        std::uint32_t lifted_cumulative_budget_rejections = 0;
        std::uint32_t lifted_cumulative_constraints = 0;
        std::uint16_t auto_table_candidates = 0;
        std::uint16_t auto_table_searches = 0;
        std::uint16_t auto_table_budget_exits = 0;
        std::uint16_t auto_table_discovery_attempts = 0;
        std::uint16_t auto_table_discovery_budget_exits = 0;
        std::uint32_t auto_table_discovery_work = 0;
        std::uint32_t auto_tables = 0;
        std::uint32_t auto_table_constraints = 0;
    };

    // These aliases make the storage types and enums public API: only append
    // enumerators; a storage-only change needs a separate ModelDetail type.
    using IntDomain = ModelIntDomain;
    using BoolDomain = ModelBoolDomain;
#ifdef GECODE_HAS_FLOAT_VARS
    using FloatDomain = ModelFloatDomain;
    struct FloatTerm {
        std::uint32_t variable;
        FloatVal coefficient;
    };
    using FloatArithmeticOpcode = ModelFloatArithmeticOpcode;
    using FloatOrderOpcode = ModelFloatOrderOpcode;
    using FloatPiecewiseKind = ModelFloatPiecewiseKind;
    using FloatConditionalKind = ModelFloatConditionalKind;
    struct FloatPiecewiseRecord {
        std::uint32_t first, count, x, y;
        FloatPiecewiseKind kind;
        unsigned char padding[3];
    };
    struct FloatConditionalRecord {
        std::uint32_t control_first, branch_first, presence_first, count;
        std::uint32_t result, result_presence;
        FloatConditionalKind kind;
        unsigned char padding[3];
    };
    struct FloatNeuralRecord {
        std::uint32_t variable_first, input_count, output_count;
        std::uint32_t id_first, value_first, node_count, edge_count;
        int node_offset, edge_offset;
        ModelNeuronType activation;
        unsigned char padding[3];
    };
    struct FloatBranchRecord {
        std::uint32_t first, count, state_index;
        unsigned char variable_selections[max_tiebreak_selectors];
        unsigned char variable_count, value_selection, completion;
        // Whether the user retained every member; marked at compile entry.
        unsigned char readable;
    };
    static_assert(sizeof(FloatBranchRecord) == 20, "float branch records must remain compact");
    /// Return the state that float value selection \a selection keeps.
    constexpr BranchStateKind
    float_value_state(unsigned char selection) {
        const unsigned char code = value_code(selection);
        return code == std::to_underlying(FloatValBranch::SEL_SPLIT_RND) ||
                       code == std::to_underlying(FloatValBranch::SEL_SOLUTION_SPLIT_RND)
                   ? BranchStateKind::Seed
                   : BranchStateKind::None;
    }
    /// Whether \a select follows stored solution values.
    constexpr bool
    is_solution_selection(FloatValBranch::Select select) {
        return select >= FloatValBranch::SEL_SOLUTION_SPLIT_MIN;
    }
    /// Return the fallback of the solution-guided selection \a select.
    constexpr FloatValBranch::Select
    solution_fallback(FloatValBranch::Select select) {
        return static_cast<FloatValBranch::Select>(std::to_underlying(select) -
                                                   std::to_underlying(FloatValBranch::SEL_SOLUTION_SPLIT_MIN));
    }
    /// How a float relation or linear record is reified.
    enum class FloatControl : unsigned char {
        /// Not reified.
        None,
        /// Reified by the Boolean variable at FloatReification::control.
        Variable,
        /// Reified by a constant Boolean.
        False,
        True
    };
    struct FloatReification {
        /// Boolean local index, read only when form is Variable.
        std::uint32_t control = 0;
        FloatControl form = FloatControl::None;
        ReifyMode mode = RM_EQV;
    };
    /// left relation right, or left relation constant when constant_right.
    struct FloatRelationRecord {
        FloatVal constant;
        std::uint32_t left, right;
        FloatReification reification;
        FloatRelType relation;
        bool constant_right;
    };
    /// The terms span of the float term pool, in relation to constant.
    struct FloatLinearRecord {
        FloatVal constant;
        std::uint32_t first, count;
        FloatReification reification;
        FloatRelType relation;
    };
    /// result = x opcode y, or result = opcode(x) for a unary opcode. Pow and
    /// NRoot read exponent; Log and PowBase read base. Ite is
    /// result = (condition ? x : y), with condition a Boolean local index.
    struct FloatArithmeticRecord {
        FloatNum base;
        std::uint32_t x, y, result;
        int exponent;
        FloatArithmeticOpcode opcode;
        std::uint32_t condition = 0;
    };
    /// Whether float arithmetic \a opcode reads its second operand y.
    forceinline bool
    has_second_operand(FloatArithmeticOpcode opcode) noexcept {
        return opcode <= FloatArithmeticOpcode::Max || opcode == FloatArithmeticOpcode::Ite;
    }
    using FloatArrayOpcode = ModelFloatArrayOpcode;
    /// Whether the record selects its entry by an integer selector.
    forceinline bool
    has_selector(FloatArrayOpcode opcode) noexcept {
        return opcode <= FloatArrayOpcode::ElementOptional;
    }
    /// Whether the entries are constants rather than float variables.
    forceinline bool
    has_constants(FloatArrayOpcode opcode) noexcept {
        return opcode == FloatArrayOpcode::ElementConstants || opcode == FloatArrayOpcode::MemberConstants;
    }
    /// Whether each entry has a presence literal.
    forceinline bool
    has_presences(FloatArrayOpcode opcode) noexcept {
        return opcode == FloatArrayOpcode::ElementOptional || opcode == FloatArrayOpcode::MemberOptional;
    }
    /**
     * Float element or membership: result is an entry of the count entries
     * at first, in the constant pool or the variable pool by opcode. Element
     * opcodes select entry selector-offset.
     */
    struct FloatArrayRecord {
        std::uint32_t first, count, selector, result, presence_first;
        int offset;
        FloatArrayOpcode opcode;
    };
    /// Float ordering, sorting and extrema over count variables at first;
    /// Lex, Sort and ArgSort use second_count entries at second_first.
    struct FloatOrderRecord {
        std::uint32_t first, count, second_first, second_count;
        std::uint32_t result, result_presence, presence_first;
        int offset;
        FloatOrderOpcode opcode;
        bool optional, tiebreak, weak;
    };
    enum class IntFloatChannelOpcode : unsigned char { Channel };
    struct IntFloatChannelRecord {
        std::uint32_t integer, floating;
        IntFloatChannelOpcode opcode;
        unsigned char padding[3];
    };
    using FloatExpressionUse = ModelFloatExpressionUse;
    struct FloatExpressionRecord {
        Model::FloatExpr left, right;
        /// Local indexes of the Materialize result and non-literal Reify control
        std::uint32_t result, control;
        FloatExpressionUse use;
        FloatRelType relation;
        unsigned char mode, literal;
    };
    /// Float variable domains and record pools, one pool per operation kind.
    struct FloatModule {
        Pool<FloatDomain> domains;
        Pool<FloatTerm> terms;
        Pool<FloatRelationRecord> relations;
        Pool<FloatLinearRecord> linears;
        Pool<FloatArithmeticRecord> arithmetic;
        Pool<FloatArrayRecord> arrays;
        Pool<FloatOrderRecord> orders;
        Pool<std::uint32_t> array_variables, array_integers, array_presences;
        Pool<FloatVal> array_constants;
        Pool<FloatVal> piecewise_values, conditional_literals;
        Pool<FloatVal> neural_values;
        Pool<std::uint32_t> conditional_controls, conditional_branches, conditional_presences, neural_variables,
            branch_variables;
        Pool<int> neural_ids;
        Pool<FloatPiecewiseRecord> piecewise_records;
        Pool<FloatConditionalRecord> conditional_records;
        Pool<FloatNeuralRecord> neural_records;
        Pool<IntFloatChannelRecord> int_float_channels;
        Pool<FloatBranchRecord> branches;
        Pool<FloatExpressionRecord> expressions;
    };
#endif
#ifdef GECODE_HAS_SET_VARS
    struct SetDomain {
        std::uint32_t first, glb_ranges, lub_ranges, card_min, card_max;
    };
    /**
     * The operation of a SetRecord. Ite keeps its result set in control and
     * its Boolean condition in auxiliary.
     */
    using SetOpcode = ModelSetOpcode;
    /// The kind of a SetArrayRecord. A Union record whose op is SOT_DISJOINT_UNION
    /// is a disjoint union; AtmostOne keeps its cardinality in a.
    using SetArrayKind = ModelSetArrayKind;
    using SetChannelKind = ModelSetChannelKind;
    using RootsSizing = ModelRootsSizing;
    struct SetChannelRecord {
        std::uint32_t first, first_count, second, second_count, selector, result;
        int first_offset, second_offset;
        SetChannelKind kind;
        unsigned char ipl;
        /// Native for every kind but Roots.
        RootsSizing sizing;
        unsigned char padding;
    };
    /// Bits of SetArrayRecord::flags.
    namespace SetArrayFlag {
        /// The selector is a set variable.
        constexpr unsigned char set_selector = 1;
        /// The result is a set variable.
        constexpr unsigned char set_result = 2;
        /// The selector is an integer variable.
        constexpr unsigned char int_selector = 4;
        /// A matrix element: selector2 is the integer row selector.
        constexpr unsigned char row_selector = 8;
        /// Each set has a presence literal in the presence pool.
        constexpr unsigned char optional = 16;
    } // namespace SetArrayFlag
    struct SetArrayRecord {
        std::uint32_t first, count, literal_first, literal_count, presence_first, presence_count, selector, selector2,
            result, width, height;
        int offset, offset2, a, b;
        SetArrayKind kind;
        /// flags holds SetArrayFlag bits.
        unsigned char op, ipl, flags;
    };
    /// The relation of a SetOpcode::Algebra record that posts the symmetric
    /// difference, which has no SetOpType.
    constexpr unsigned char symmetric_difference_relation = 255;
    /// Bits of SetRecord::flags.
    namespace SetFlag {
        /// The relation is reified by control or by literal.
        constexpr unsigned char reified = 1;
    } // namespace SetFlag
    struct SetRecord {
        std::uint32_t left, right, control, auxiliary;
        SetOpcode opcode;
        /// flags holds SetFlag bits.
        unsigned char relation, mode, ipl, flags, literal;
    };
    struct SetBranchRecord {
        std::uint32_t first, count, state_index;
        unsigned char variable_selections[max_tiebreak_selectors];
        unsigned char variable_count, value_selection, completion;
        // Whether the user retained every member; marked at compile entry.
        unsigned char readable;
    };
    static_assert(sizeof(SetBranchRecord) == 20, "set branch records must remain compact");
    /// Return the state that set value selection \a selection keeps.
    constexpr BranchStateKind
    set_value_state(unsigned char selection) {
        const unsigned char code = value_code(selection);
        return code == std::to_underlying(SetValBranch::SEL_RND_INC) ||
                       code == std::to_underlying(SetValBranch::SEL_RND_EXC) ||
                       code == std::to_underlying(SetValBranch::SEL_SOLUTION_RND_INC) ||
                       code == std::to_underlying(SetValBranch::SEL_SOLUTION_RND_EXC)
                   ? BranchStateKind::Seed
                   : BranchStateKind::None;
    }
    /// Whether \a select follows stored solution values.
    constexpr bool
    is_solution_selection(SetValBranch::Select select) {
        return select >= SetValBranch::SEL_SOLUTION_MIN_INC;
    }
    /// Return the fallback of the solution-guided selection \a select.
    constexpr SetValBranch::Select
    solution_fallback(SetValBranch::Select select) {
        return static_cast<SetValBranch::Select>(std::to_underlying(select) -
                                                 std::to_underlying(SetValBranch::SEL_SOLUTION_MIN_INC));
    }
    using SetGlobalKind = ModelSetGlobalKind;
    /// Bits of SetGlobalRecord::flags.
    namespace SetGlobalFlag {
        /// The global is reified by control or by literal.
        constexpr unsigned char reified = 1;
        /// The reification is a literal, not a control variable.
        constexpr unsigned char control_literal = 2;
        /// A count compares against constant sets.
        constexpr unsigned char constant_sets = 4;
        /// A count has a constant result.
        constexpr unsigned char constant_result = 8;
        /// A cardinality global is closed over its cover values.
        constexpr unsigned char closed = 16;
        /// The value of a literal reification, 1 for false and 2 for true, in
        /// the two bits from control_literal_value_shift; 0 without a literal.
        constexpr unsigned char control_literal_value = 96;
        constexpr unsigned int control_literal_value_shift = 5;
    } // namespace SetGlobalFlag
    struct SetGlobalRecord {
        std::uint32_t set_first, set_count, int_first, int_count;
        std::uint32_t value_first, value_count, bound_first, bound_count;
        std::uint32_t control;
        SetGlobalKind kind;
        /// flags holds SetGlobalFlag bits.
        unsigned char relation, mode, flags, ipl;
    };
    static_assert(sizeof(SetGlobalRecord) == 44, "set-global records must remain compact");
    /// The pools of set-global records; set-global-legalization drops them.
    struct SetGlobalPools {
        Pool<std::uint32_t> sets, integers;
        Pool<int> values, bounds;
        Pool<SetGlobalRecord> records;
    };
    using SetExpressionUse = ModelSetExpressionUse;
    struct SetExpressionRecord {
        Model::SetExpr left, right;
        /// Local indexes of the Materialize result and non-literal Reify control
        std::uint32_t result, control;
        SetExpressionUse use;
        SetRelType relation;
        unsigned char mode, literal;
        IntPropLevel ipl;
    };
    /// Set variable domains and record pools.
    struct SetModule {
        Pool<int> bounds, values, weights, array_bounds;
        Pool<std::uint32_t> array_sets, array_presences, channel_ints, channel_bools, channel_sets, branch_variables;
        Pool<SetDomain> domains, array_literals;
        Pool<SetRecord> records;
        Pool<SetArrayRecord> array_records;
        Pool<SetChannelRecord> channel_records;
        Pool<SetBranchRecord> branches;
        SetGlobalPools globals;
        Pool<SetExpressionRecord> expressions;
    };
#endif

    /// One term coefficient*variable of an integer linear record.
    struct LinearTerm {
        std::uint32_t variable;
        int coefficient;
    };
    static_assert(sizeof(LinearTerm) == 8, "linear terms must remain compact");

    struct LinearRecord {
        std::uint32_t first;
        std::uint32_t count;
        unsigned char relation;
        unsigned char ipl;
        int right;
    };

    struct ReifiedRecord {
        std::uint32_t linear;
        std::uint32_t control;
        unsigned char mode;
        unsigned char literal;
        unsigned char padding[6];
    };

    struct BoolLinearTerm {
        std::uint32_t variable;
        int coefficient;
    };

    struct BoolLinearRecord {
        std::uint32_t first;
        std::uint32_t count;
        std::uint32_t control;
        unsigned char relation;
        unsigned char mode;
        unsigned char literal;
        unsigned char ipl;
        unsigned char controlled;
        unsigned char right_variable;
        unsigned char padding[2];
        int right;
    };
    static_assert(sizeof(BoolLinearRecord) == 24, "Boolean linear records must remain compact");

    /// A network_flow or network_flow_cost record.
    struct FlowRecord {
        std::uint32_t arc_first, arc_count, balance_first, balance_count;
        std::uint32_t weight_first, cost;
        unsigned char flags, ipl;
        unsigned char padding[2];
    };
    static_assert(sizeof(FlowRecord) == 28, "network-flow records must remain compact");

    /// Bits of FlowRecord::flags.
    namespace FlowFlag {
        /// The arcs have weights and the record has a cost variable.
        constexpr unsigned char cost = 1;
    } // namespace FlowFlag

    /// The pools of network-flow records.
    struct FlowPools {
        Pool<int> from, to, balances, weights;
        Pool<std::uint32_t> variables;
        Pool<FlowRecord> records;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return from.empty() && to.empty() && balances.empty() && weights.empty() && variables.empty() &&
                   records.empty();
        }
    };

    /// An edge between node indexes, present when its Boolean selector is.
    struct GraphEdge {
        std::uint32_t from, to, selector;
    };
    static_assert(sizeof(GraphEdge) == 12, "graph edges must remain compact");
    /// A GraphEdge with an integer weight.
    struct WeightedGraphEdge {
        std::uint32_t from, to;
        int weight;
        std::uint32_t selector;
    };
    static_assert(sizeof(WeightedGraphEdge) == 16, "weighted graph edges must remain compact");
    /// How a graph root, source or sink is given; Free is for roots only.
    using GraphTerminalKind = ModelGraphTerminalKind;
    /*
     * In the graph records, edge endpoints and literal terminals are
     * zero-based node indexes. A variable terminal x holds node x - offset,
     * which graph legalization normalizes when the offset is not zero.
     */
    /// A Reachability or Tree record: selected nodes, the GraphEdge span of
    /// its edges and its root.
    struct GraphRecord {
        std::uint32_t node_first, node_count, edge_first, edge_count, root;
        int offset;
        unsigned char directed;
        GraphTerminalKind root_kind;
        unsigned char ipl, padding;
    };
    static_assert(sizeof(GraphRecord) == 28, "graph records must remain compact");
    /// A weighted spanning tree over the WeightedGraphEdge span of its edges.
    struct WeightedTreeRecord {
        std::uint32_t node_count, edge_first, edge_count, root, cost;
        int literal_cost, offset;
        unsigned char directed, root_literal, cost_literal, ipl;
    };
    static_assert(sizeof(WeightedTreeRecord) == 32, "weighted tree records must remain compact");

    /// A path; its edges are WeightedGraphEdge when weighted, else GraphEdge.
    struct PathRecord {
        std::uint32_t node_first, node_count, edge_first, edge_count;
        std::uint32_t source, sink, cost;
        int literal_cost, offset;
        unsigned char directed, weighted, source_literal, sink_literal;
        unsigned char cost_literal, ipl, padding[2];
    };
    static_assert(sizeof(PathRecord) == 44, "path records must remain compact");

    /// A Steiner tree over the WeightedGraphEdge span of its edges.
    struct SteinerRecord {
        std::uint32_t node_first, node_count, edge_first, edge_count, root, cost;
        int literal_cost, offset;
        unsigned char directed, root_literal, cost_literal, ipl;
    };
    static_assert(sizeof(SteinerRecord) == 36, "Steiner records must remain compact");

    using PackingKind = ModelPackingKind;
    /// Bits of PackingRecord::flags; only rectangle records set them.
    namespace PackingFlag {
        /// Widths and heights are constants in the value pool, not variables.
        constexpr unsigned char fixed_sizes = 1;
        /// Each rectangle has a presence literal in the presence pool.
        constexpr unsigned char optional = 2;
        /// End variables follow the width and height variables.
        constexpr unsigned char explicit_ends = 4;
        /// A rectangle is present exactly when its sizes are positive, as
        /// nonstrict legalization derives them, so redundant cumulatives hold.
        constexpr unsigned char size_derived_presence = 8;
        constexpr unsigned char all = fixed_sizes | optional | explicit_ends | size_derived_presence;
    } // namespace PackingFlag
    /// Rectangles keep offset and second_count zero. Multidimensional
    /// records store their dimension count in offset.
    struct PackingRecord {
        std::uint32_t variable_first, value_first, presence_first;
        std::uint32_t first_count, second_count;
        int offset;
        PackingKind kind;
        unsigned char ipl;
        /// PackingFlag bits.
        unsigned char flags = 0;
        unsigned char padding = 0;
    };
    static_assert(sizeof(PackingRecord) == 28, "packing records must remain compact");
    struct PackingAssignRecord {
        std::uint32_t producer;
        unsigned char selection, padding[3];
    };
    /// The pools of packing and packing-assignment records.
    struct PackingPools {
        Pool<std::uint32_t> variables, presences;
        Pool<int> values;
        Pool<PackingRecord> records;
        Pool<PackingAssignRecord> assignments;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return variables.empty() && presences.empty() && values.empty() && records.empty() && assignments.empty();
        }
    };

    using ArrayUpdateKind = ModelArrayUpdateKind;
    struct ArrayUpdateRecord {
        std::uint32_t variable_first, input_count, update_count;
        int offset;
        ArrayUpdateKind kind;
        unsigned char ipl, padding[2];
    };
    static_assert(sizeof(ArrayUpdateRecord) == 20, "array update records must remain compact");
    /// The pools of array-update records.
    struct ArrayUpdatePools {
        Pool<std::uint32_t> variables;
        Pool<ArrayUpdateRecord> records;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return variables.empty() && records.empty();
        }
    };

    struct UnarySchedulingRecord {
        std::uint32_t first, presence_first, count;
        unsigned char optional, ipl, padding[2];
    };
    static_assert(sizeof(UnarySchedulingRecord) == 16, "unary scheduling records must remain compact");

    /// Cumulative records: variables are starts and durations, then ends with
    /// explicit_ends and resources and machines for Cumulatives; task_types
    /// records hold flexible times, with fixed times and types as values.
    using CumulativeSchedulingKind = ModelCumulativeKind;
    /// Bits of CumulativeSchedulingRecord::flags.
    namespace CumulativeSchedulingFlag {
        /// End variables follow the duration variables.
        constexpr unsigned char explicit_ends = 1;
        /// The tasks are native typed tasks.
        constexpr unsigned char task_types = 2;
        constexpr unsigned char all = explicit_ends | task_types;
    } // namespace CumulativeSchedulingFlag
    struct CumulativeSchedulingRecord {
        std::uint32_t variable_first, value_first, presence_first;
        std::uint32_t count, capacity_count, capacity;
        CumulativeSchedulingKind kind;
        unsigned char upper, ipl;
        /// CumulativeSchedulingFlag bits.
        unsigned char flags;
    };
    static_assert(sizeof(CumulativeSchedulingRecord) == 28, "cumulative scheduling records must remain compact");

    using SpanSchedulingKind = ModelSpanKind;
    struct SpanSchedulingRecord {
        std::uint32_t variable_first, presence_first, count;
        SpanSchedulingKind kind;
        unsigned char ipl, padding[2];
    };
    static_assert(sizeof(SpanSchedulingRecord) == 16, "span scheduling records must remain compact");

    /// Scheduling and packing pools; unary and cumulative tasks share presences.
    struct SchedulingModule {
        Pool<std::uint32_t> starts, presences;
        Pool<int> durations;
        Pool<UnarySchedulingRecord> unary_records;
        Pool<std::uint32_t> cumulative_variables;
        Pool<int> cumulative_values;
        Pool<CumulativeSchedulingRecord> cumulative_records;
        Pool<std::uint32_t> span_variables, span_presences;
        Pool<SpanSchedulingRecord> span_records;
        PackingPools packing;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return starts.empty() && presences.empty() && cumulative_variables.empty() && span_variables.empty() &&
                   span_presences.empty() && durations.empty() && cumulative_values.empty() && unary_records.empty() &&
                   cumulative_records.empty() && span_records.empty() && packing.empty();
        }
    };

    using BoolIntOpcode = ModelChannelOpcode;

    /// Bits of BoolIntRecord::operands.
    namespace BoolIntOperand {
        /// The Boolean operand is a 0/1 constant, not a variable.
        constexpr unsigned char bool_literal = 1;
        /// The integer operand is a constant, not a variable.
        constexpr unsigned char int_literal = 2;
    } // namespace BoolIntOperand
    struct BoolIntRecord {
        /// The Boolean variable, or the 0/1 literal with bool_literal.
        std::uint32_t boolean = 0;
        /// The integer variable, or the constant with int_literal.
        std::uint32_t integer = 0;
        BoolIntOpcode opcode = BoolIntOpcode::Bool2Int;
        /// BoolIntOperand bits.
        unsigned char operands = 0;
        Packed<IntPropLevel> ipl = IPL_DEF;
        unsigned char padding = 0;
        /// Return the Boolean operand
        ModelBoolOperand
        bool_operand() const noexcept {
            return (operands & BoolIntOperand::bool_literal) ? ModelBoolOperand(boolean != 0)
                                                             : ModelBoolOperand(ModelBoolIndex(boolean));
        }
        /// Return the integer operand
        ModelIntOperand
        int_operand() const noexcept {
            return (operands & BoolIntOperand::int_literal) ? ModelIntOperand(static_cast<std::int32_t>(integer))
                                                            : ModelIntOperand(ModelIntIndex(integer));
        }
    };
    static_assert(sizeof(BoolIntRecord) == 12, "Boolean-integer records must remain compact");
    static_assert(std::is_trivially_copyable_v<BoolIntRecord>);

    struct Bool2IntView {
        std::uint32_t integer;
        std::uint32_t boolean;
    };
    static_assert(sizeof(Bool2IntView) == 8, "bool2int view records must remain compact");

    using ArrayChannelOpcode = ModelArrayChannelOpcode;

    struct ArrayChannelRecord {
        std::uint32_t first;
        std::uint32_t second;
        std::uint32_t count;
        int first_offset;
        int second_offset;
        ArrayChannelOpcode opcode;
        unsigned char ipl;
        unsigned char padding[2];
    };
    static_assert(sizeof(ArrayChannelRecord) == 24, "array channel records must remain compact");

    /// Direct, EQV and IMP forms of each Boolean relation, in IntRelType order.
    enum class BoolRelationOpcode : unsigned char {
        Eq,
        Ne,
        Le,
        Lt,
        Ge,
        Gt,
        EqReif,
        NeReif,
        LeReif,
        LtReif,
        GeReif,
        GtReif,
        EqImp,
        NeImp,
        LeImp,
        LtImp,
        GeImp,
        GtImp
    };
    /// Relations per form of BoolRelationOpcode.
    constexpr unsigned char bool_relation_form_size = 6;

    /// The BoolRelationOpcode of \a relation in direct form, or under
    /// reification with \a mode.
    inline BoolRelationOpcode
    bool_relation_opcode(IntRelType relation, bool reified, ReifyMode mode) noexcept {
        const unsigned char form = !reified ? 0 : (mode == RM_IMP ? 2 : 1);
        return static_cast<BoolRelationOpcode>(form * bool_relation_form_size + static_cast<unsigned char>(relation));
    }

    /// The IntRelType of Boolean relation \a opcode.
    inline IntRelType
    bool_relation_type(BoolRelationOpcode opcode) noexcept {
        return static_cast<IntRelType>(static_cast<unsigned char>(opcode) % bool_relation_form_size);
    }

    /// Bits of BoolRelationRecord::terminals.
    namespace BoolRelationTerminal {
        /// The left operand is a 0/1 constant, not a variable.
        constexpr unsigned char left_literal = 1;
        /// The right operand is a 0/1 constant, not a variable.
        constexpr unsigned char right_literal = 2;
        /// The control of a reified relation is a 0/1 constant.
        constexpr unsigned char control_literal = 4;
    } // namespace BoolRelationTerminal
    struct BoolRelationRecord {
        std::uint32_t left;
        std::uint32_t right;
        std::uint32_t control;
        BoolRelationOpcode opcode;
        /// BoolRelationTerminal bits.
        unsigned char terminals;
        unsigned char mode;
        unsigned char ipl;
    };
    static_assert(sizeof(BoolRelationRecord) == 16, "Boolean relation records must remain compact");

    /// Whether Boolean relation \a r is reified or half-reified.
    inline bool
    bool_relation_is_reified(const BoolRelationRecord& r) noexcept {
        return r.opcode >= BoolRelationOpcode::EqReif;
    }

    /// Whether Boolean relation \a r has a variable control operand.
    inline bool
    bool_relation_has_variable_control(const BoolRelationRecord& r) noexcept {
        return bool_relation_is_reified(r) && !(r.terminals & BoolRelationTerminal::control_literal);
    }

    using BoolExpressionUse = ModelBoolExpressionUse;
    struct BoolExpressionRecord {
        Model::BoolExpr expression;
        /// The local index of the Boolean control of a non-literal Reify
        std::uint32_t control;
        /// The local index of the Boolean result of Materialize
        std::uint32_t result;
        BoolExpressionUse use;
        unsigned char mode;
        unsigned char literal;
        IntPropLevel ipl;
    };

    using IntExpressionUse = ModelIntExpressionUse;
    struct IntExpressionRecord {
        Model::IntExpr left, right;
        /// Local indexes of the Materialize result and non-literal Reify control
        std::uint32_t result, control;
        IntExpressionUse use;
        IntRelType relation;
        unsigned char mode, literal;
        IntPropLevel ipl;
    };
    struct DistinctTerm {
        std::uint32_t variable;
        int offset;
    };

    struct DistinctRecord {
        std::uint32_t first;
        std::uint32_t count;
        unsigned char ipl;
        unsigned char padding;
    };

    using IntGlobalKind = ModelIntGlobalKind;

    struct IntGlobalRecord {
        std::uint32_t variable_first;
        std::uint32_t auxiliary_first;
        std::uint32_t variable_count;
        std::uint32_t auxiliary_count;
        std::uint32_t result;
        IntGlobalKind kind;
        unsigned char ipl;
        unsigned char padding[2];
    };

    /// Whether \a kind is a native Hamiltonian path.
    constexpr bool
    is_path(IntGlobalKind kind) noexcept {
        return kind == IntGlobalKind::Path || kind == IntGlobalKind::PathCost || kind == IntGlobalKind::PathCostArray;
    }

    /// Whether \a kind stores edge cost variables after its variables x.
    constexpr bool
    has_edge_costs(IntGlobalKind kind) noexcept {
        return kind == IntGlobalKind::CircuitCostArray || kind == IntGlobalKind::PathCostArray;
    }

    /**
     * Whether \a kind is a circuit or path with a cost matrix after its
     * offset. Its result holds the total cost variable plus one.
     */
    constexpr bool
    has_cost_matrix(IntGlobalKind kind) noexcept {
        return kind == IntGlobalKind::CircuitCost || kind == IntGlobalKind::PathCost || has_edge_costs(kind);
    }

    /**
     * The index in the variables pool of the start variable of path \a r,
     * which the end variable follows. They come after x and the edge costs.
     */
    inline std::size_t
    path_ends_first(const IntGlobalRecord& r) noexcept {
        return r.variable_first + (has_edge_costs(r.kind) ? 2U : 1U) * static_cast<std::size_t>(r.variable_count);
    }

    /**
     * The number of variables integer global \a r stores from
     * variable_first: x, then any edge costs, then the start and end of a
     * path.
     */
    inline std::size_t
    int_global_variable_count(const IntGlobalRecord& r) noexcept {
        return path_ends_first(r) - r.variable_first + (is_path(r.kind) ? 2U : 0U);
    }

    /// The pools of integer-global records.
    struct IntGlobalPools {
        Pool<std::uint32_t> variables;
        Pool<std::uint32_t> presences;
        Pool<int> exceptions;
        Pool<IntGlobalRecord> records;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return variables.empty() && presences.empty() && exceptions.empty() && records.empty();
        }
    };

    /**
     * Kinds of CountGlobalRecord. CountMatches reads y from auxiliary_first in
     * the values pool. Gcc, GccBounds and GccSets keep cardinalities and cover
     * values in the auxiliaries and values pools; GccSets is always closed.
     */
    using CountGlobalKind = ModelCountGlobalKind;
    /// Bits of CountGlobalRecord::flags, plus the reification mode and literal
    /// in two bits each from their shifts.
    namespace CountGlobalFlag {
        /// The counted value is the constant in value.
        constexpr unsigned char constant_value = 1;
        /// The result is the constant in result.
        constexpr unsigned char constant_result = 2;
        /// A count is reified; auxiliary_first holds its control.
        constexpr unsigned char reified = 4;
        /// A cardinality global is closed over its cover values.
        constexpr unsigned char closed = 16;
        /// Each variable has a presence literal in the presence pool.
        constexpr unsigned char optional = 32;
        constexpr unsigned int reification_mode_shift = 3;
        constexpr unsigned int reification_literal_shift = 6;
        // Only counts are reified and only cardinality kinds are closed.
        static_assert((closed & (3U << reification_mode_shift)) != 0,
                      "closed shares a bit with the reification mode of disjoint kinds");
    } // namespace CountGlobalFlag
    struct CountGlobalRecord {
        std::uint32_t variable_first, variable_count;
        std::uint32_t presence_first;
        std::uint32_t auxiliary_first, auxiliary_count;
        std::uint32_t value, result;
        CountGlobalKind kind;
        /// flags holds CountGlobalFlag bits.
        unsigned char relation, flags, ipl;
    };
    /// The pools of counting-global records.
    struct CountGlobalPools {
        Pool<std::uint32_t> variables;
        Pool<std::uint32_t> presences;
        Pool<std::uint32_t> auxiliaries;
        Pool<int> values;
        Pool<int> bounds;
        Pool<IntSet> sets;
        Pool<CountGlobalRecord> records;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return variables.empty() && presences.empty() && auxiliaries.empty() && values.empty() && bounds.empty() &&
                   sets.empty() && records.empty();
        }
    };

    /// ClauseRecord::value of a clause that equals its control variable.
    constexpr unsigned char clause_control_value = 2;
    /**
     * A native clause: operation over the positive variables and the
     * negations of the negative variables equals value, or the Boolean
     * control when value is clause_control_value.
     */
    struct ClauseRecord {
        std::uint32_t positive_first;
        std::uint32_t negative_first;
        std::uint32_t positive_count;
        std::uint32_t negative_count;
        unsigned char operation;
        unsigned char value;
        unsigned char ipl;
        unsigned char opcode;
        /// The control variable, zero unless value is clause_control_value.
        std::uint32_t control;
    };
    /// Whether clause \a r equals its control variable.
    inline bool
    clause_has_control(const ClauseRecord& r) noexcept {
        return r.value == clause_control_value;
    }

    using BoolConnectiveOpcode = ModelBoolConnectiveOpcode;

    /// Bits of BoolConnectiveRecord::terminals.
    namespace BoolConnectiveTerminal {
        /// The left operand is a 0/1 constant, not a variable.
        constexpr unsigned char left_literal = 1;
        /// The right operand is a 0/1 constant, not a variable.
        constexpr unsigned char right_literal = 2;
        /// The result is a 0/1 constant, not a variable.
        constexpr unsigned char result_literal = 4;
    } // namespace BoolConnectiveTerminal
    struct BoolConnectiveRecord {
        std::uint32_t left;
        std::uint32_t right;
        std::uint32_t result;
        BoolConnectiveOpcode opcode;
        /// BoolConnectiveTerminal bits.
        unsigned char terminals;
        unsigned char ipl;
        unsigned char padding;
    };
    static_assert(sizeof(BoolConnectiveRecord) == 16, "Boolean connective records must remain compact");

    /**
     * Whether connective \a r needs boolean-legalization: a literal operand,
     * Not, and the AndImp, OrImp and XorImp opcodes have no native form.
     */
    inline bool
    bool_connective_needs_rewrite(const BoolConnectiveRecord& r) noexcept {
        return (r.terminals & (BoolConnectiveTerminal::left_literal | BoolConnectiveTerminal::right_literal)) != 0 ||
               r.opcode == BoolConnectiveOpcode::Not || r.opcode >= BoolConnectiveOpcode::AndImp;
    }

    using BoolAggregateOpcode = ModelBoolAggregateOpcode;

    struct BoolAggregateRecord {
        std::uint32_t first;
        std::uint32_t count;
        std::uint32_t result;
        BoolAggregateOpcode opcode;
        unsigned char result_literal;
        unsigned char ipl;
        unsigned char padding;
    };
    static_assert(sizeof(BoolAggregateRecord) == 16, "Boolean aggregate records must remain compact");

    struct BoolClauseTerm {
        std::uint32_t value;
        unsigned char literal;
        unsigned char padding[3];
    };

    /// Whether a raw clause holds directly, equals its control, or is
    /// implied by its control.
    using RawBoolClauseOpcode = ModelRawClauseOpcode;

    struct RawBoolClauseRecord {
        std::uint32_t first;
        std::uint32_t positive_count;
        std::uint32_t negative_count;
        std::uint32_t control;
        RawBoolClauseOpcode opcode;
        /// 0 for a variable control, 1 or 2 for the literal 0 or 1, 3 for none.
        unsigned char control_literal;
        unsigned char ipl;
        unsigned char padding;
    };
    static_assert(sizeof(RawBoolClauseRecord) == 20, "raw Boolean clause records must remain compact");

    /// A Boolean branching.
    struct BoolBranchRecord {
        std::uint32_t first;
        std::uint32_t count;
        std::uint32_t state_index;
        unsigned char variable_selections[max_tiebreak_selectors];
        unsigned char variable_count;
        unsigned char value_selection;
        // Whether the user retained every member; marked at compile entry.
        unsigned char readable;
    };
    static_assert(sizeof(BoolBranchRecord) == 20, "Boolean branch records must remain compact");
    /// Return the state that Boolean value selection \a selection keeps.
    constexpr BranchStateKind
    bool_value_state(unsigned char selection) {
        const unsigned char code = value_code(selection);
        return code == std::to_underlying(BoolValBranch::SEL_RND) ||
                       code == std::to_underlying(BoolValBranch::SEL_SOLUTION_RND)
                   ? BranchStateKind::Seed
                   : BranchStateKind::None;
    }
    /// Whether \a select follows stored solution values.
    constexpr bool
    is_solution_selection(BoolValBranch::Select select) {
        return select >= BoolValBranch::SEL_SOLUTION_MIN;
    }
    /// Return the fallback of the solution-guided selection \a select.
    constexpr BoolValBranch::Select
    solution_fallback(BoolValBranch::Select select) {
        switch (select) {
        case BoolValBranch::SEL_SOLUTION_MIN:
            return BoolValBranch::SEL_MIN;
        case BoolValBranch::SEL_SOLUTION_MAX:
            return BoolValBranch::SEL_MAX;
        default:
            return BoolValBranch::SEL_RND;
        }
    }

    /// An integer branching; an assignment with no variable selector posts
    /// the scalar native assign overload.
    struct IntBranchRecord {
        std::uint32_t first;
        std::uint32_t count;
        std::uint32_t state_index;
        unsigned char variable_selections[max_tiebreak_selectors];
        // The flag shares the selector count byte to keep the record compact.
        unsigned char variable_count : 7;
        // Whether the user retained every member; marked at compile entry.
        unsigned char readable : 1;
        unsigned char value_selection;
    };
    static_assert(sizeof(IntBranchRecord) == 20, "integer branch records must remain compact");
    /// Return the state that integer value selection \a selection keeps; the
    /// integer assignment codes differ from the branching codes.
    constexpr BranchStateKind
    int_value_state(unsigned char selection) {
        if (is_assignment(selection))
            return value_code(selection) == std::to_underlying(IntAssign::SEL_RND) ? BranchStateKind::Seed
                                                                                   : BranchStateKind::None;
        return selection == std::to_underlying(IntValBranch::SEL_RND) ||
                       selection == std::to_underlying(IntValBranch::SEL_SOLUTION_RND)
                   ? BranchStateKind::Seed
                   : BranchStateKind::None;
    }
    /// Whether \a select follows stored solution values.
    constexpr bool
    is_solution_selection(IntValBranch::Select select) {
        return select >= IntValBranch::SEL_SOLUTION_MIN;
    }
    /// Return the fallback of the solution-guided selection \a select.
    constexpr IntValBranch::Select
    solution_fallback(IntValBranch::Select select) {
        switch (select) {
        case IntValBranch::SEL_SOLUTION_MIN:
            return IntValBranch::SEL_MIN;
        case IntValBranch::SEL_SOLUTION_MED:
            return IntValBranch::SEL_MED;
        case IntValBranch::SEL_SOLUTION_MAX:
            return IntValBranch::SEL_MAX;
        default:
            return IntValBranch::SEL_RND;
        }
    }

    /// The decay or generator of one selector, as its selection code says.
    struct BranchSelectorState {
        double decay;
        Rnd random;
    };

    struct BranchStateStore {
        Pool<BranchSelectorState> selectors;
        /// The generator that each root copies for the brancher contexts of
        /// its custom branchers, when one was requested.
        std::optional<Rnd> shared_random;
    };

    struct ObjectiveTerm {
        std::uint32_t variable;
        int coefficient;
    };

    struct ObjectiveRecord {
        Pool<ObjectiveTerm> terms;
        std::int64_t constant;
    };

    /// The local indexes of the declared dependencies of a custom objective.
    struct CustomObjective {
        Pool<std::uint32_t> integers;
        Pool<std::uint32_t> booleans;
#ifdef GECODE_HAS_FLOAT_VARS
        Pool<std::uint32_t> floats;
#endif
#ifdef GECODE_HAS_SET_VARS
        Pool<std::uint32_t> sets;
#endif
        const ModelObjectivePruneCallback prune;
        const ModelObjectiveCompareCallback compare;

        CustomObjective(Pool<std::uint32_t> integers0, Pool<std::uint32_t> booleans0,
#ifdef GECODE_HAS_FLOAT_VARS
                        Pool<std::uint32_t> floats0,
#endif
#ifdef GECODE_HAS_SET_VARS
                        Pool<std::uint32_t> sets0,
#endif
                        ModelObjectivePruneCallback prune0, ModelObjectiveCompareCallback compare0)
            : integers(std::move(integers0)), booleans(std::move(booleans0)),
#ifdef GECODE_HAS_FLOAT_VARS
              floats(std::move(floats0)),
#endif
#ifdef GECODE_HAS_SET_VARS
              sets(std::move(sets0)),
#endif
              prune(std::move(prune0)), compare(std::move(compare0)) {
        }
    };

    /// The kind of a model objective.
    enum class ObjectiveKind : unsigned char {
        None,
        /// Authored integer expressions, until expression legalization.
        Pending,
        /// One affine integer record.
        Integer,
        /// Affine integer records in lexicographic order.
        Lexicographic,
        /// One float variable.
        Float,
        /// Callbacks over declared dependencies.
        Custom
    };

    /**
     * The objective of a model; only the payload of \a kind is set. Its
     * declaration origin identifies the posting call, so related models
     * compare solutions and unrelated ones do not.
     */
    struct Objective {
        ObjectiveKind kind = ObjectiveKind::None;
        /// The direction of every kind except Custom.
        Sense sense = Sense::Minimize;
        /// The origin of the declaring model, zero without an objective.
        std::uint32_t declaration = 0;
        /// The float variable index of a Float objective.
        std::uint32_t float_variable = 0;
#ifdef GECODE_HAS_FLOAT_VARS
        /// The improvement step of a Float objective.
        FloatNum float_step = 0.0;
#endif
        /// The authored expressions of a Pending objective.
        std::shared_ptr<const Pool<Model::IntExpr>> expressions;
        /// The kind that a Pending objective declares: Integer or Lexicographic.
        ObjectiveKind pending_kind = ObjectiveKind::None;
        /// The records of an Integer (exactly one) or Lexicographic objective.
        std::shared_ptr<const Pool<ObjectiveRecord>> records;
        /// The dependencies and callbacks of a Custom objective.
        std::shared_ptr<const CustomObjective> custom;

        /// Whether a model declares this objective.
        bool
        declared() const noexcept {
            return kind != ObjectiveKind::None;
        }
        /// Whether \a other is this declaration with the same payload.
        bool operator==(const Objective& other) const = default;
    };

    struct RegularRecord {
        std::uint32_t variable_first;
        std::uint32_t variable_count;
        std::uint32_t transition_first;
        std::uint32_t transition_count;
        std::uint32_t final_first;
        std::uint32_t final_count;
        int states;
        int symbols;
        int symbol_min;
        int initial;
        unsigned char ipl;
        unsigned char padding[3];
    };

    /**
     * An extensional-automaton record for integer or Boolean variables. The
     * transitions are those of the posted DFA, or of an NFA from DFA::nfa or
     * regular_nfa, which keeps its nondeterministic transitions.
     */
    struct AutomatonRecord {
        std::uint32_t variable_first;
        std::uint32_t variable_count;
        std::uint32_t transition_first;
        std::uint32_t transition_count;
        /// Accepted final states are [final_first, final_end).
        int final_first;
        int final_end;
        unsigned char ipl;
        unsigned char boolean;
        unsigned char padding[2];
    };
    static_assert(sizeof(AutomatonRecord) == 28, "automaton records must remain compact");

    /// A weighted regular record.
    struct CostRegularRecord {
        std::uint32_t variable_first, variable_count;
        std::uint32_t transition_first, cost_first, final_first, final_count;
        std::uint32_t total_cost;
        int states, symbols, initial;
        unsigned char ipl;
        unsigned char padding[3];
    };
    static_assert(sizeof(CostRegularRecord) == 44, "cost-regular records must remain compact");

    struct AutomatonStore {
        Pool<std::uint32_t> variables;
        Pool<DFA::Transition> transitions;
        Pool<AutomatonRecord> records;
        Pool<int> regular_transitions;
        Pool<int> regular_costs;
        Pool<int> regular_finals;
        Pool<RegularRecord> regular_records;
        Pool<CostRegularRecord> cost_regular_records;
    };

    /// Bits of IntIteRecord::flags.
    namespace IteFlag {
        /// The branches and the result are Boolean variables.
        constexpr unsigned char boolean = 1;
    } // namespace IteFlag
    /// result = condition ? yes : no, over integers or, with
    /// IteFlag::Boolean, over Booleans.
    struct IntIteRecord {
        std::uint32_t condition, yes, no, result;
        unsigned char ipl;
        /// flags holds IteFlag bits.
        unsigned char flags;
        unsigned char padding[2];
    };

    /// A minimum, maximum, arg-extremum or arg-value record.
    struct ExtremaRecord {
        std::uint32_t first, count, result, selector;
        int offset;
        ModelExtremaOpcode opcode;
        ModelExtremaKind kind;
        unsigned char flags, ipl;
    };
    static_assert(sizeof(ExtremaRecord) == 24, "extrema records must remain compact");

    /// Bits of ExtremaRecord::flags.
    namespace ExtremaFlag {
        /// Each variable has a presence literal in the presence pool.
        constexpr unsigned char optional = 1;
        /// An arg-extremum selects the first of several extremal positions.
        constexpr unsigned char tiebreak = 2;
    } // namespace ExtremaFlag
    /// The pools of extrema records; presences parallel the variables.
    struct ExtremaPools {
        Pool<std::uint32_t> variables, presences;
        Pool<ExtremaRecord> records;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return variables.empty() && presences.empty() && records.empty();
        }
    };

    /// An inter_distance or minimum_distance record.
    struct DistanceRecord {
        /// Positions in the variable pool
        std::uint32_t first, count;
        /// Separation variable or constant, or the minimum-distance variable
        std::uint32_t operand;
        std::uint32_t metric;            ///< IntDistance index of MinimumDistance
        std::uint32_t requirement_first; ///< Row-major matrix with Requirements
        ModelDistanceOpcode opcode;
        unsigned char flags;        ///< DistanceFlag bits
        unsigned char ipl;          ///< Propagation level
        unsigned char organization; ///< MinDistancePropKind of MinimumDistance
    };
    static_assert(sizeof(DistanceRecord) == 24, "distance records must remain compact");

    /// Bits of DistanceRecord::flags.
    namespace DistanceFlag {
        /// The separation is the constant in operand, not a variable.
        constexpr unsigned char constant_separation = 1;
        /// The record has a pair requirement matrix in the requirement pool.
        constexpr unsigned char requirements = 2;
    } // namespace DistanceFlag
    /// The pools of distance records; each MinimumDistance owns one metric.
    struct DistancePools {
        Pool<std::uint32_t> variables;
        Pool<int> requirements;
        Pool<IntDistance> metrics;
        Pool<DistanceRecord> records;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return variables.empty() && requirements.empty() && metrics.empty() && records.empty();
        }
    };

    using OrderKind = ModelOrderKind;
    using OrderOpcode = ModelOrderOpcode;
    /// Bits of OrderRecord::flags.
    namespace OrderFlag {
        /// Each variable has a presence literal in the presence pool.
        constexpr unsigned char optional = 1;
    } // namespace OrderFlag
    struct OrderRecord {
        std::uint32_t first, count, second_first, second_count, third_first, third_count;
        std::uint32_t presence_first, presence_count;
        int offset;
        OrderOpcode opcode;
        OrderKind kind;
        /// flags holds OrderFlag bits.
        unsigned char flags, ipl;
        int second_duration;
    };
    /// The pools of order records.
    struct OrderPools {
        Pool<std::uint32_t> integers, booleans, sets, presences;
        Pool<OrderRecord> records;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return integers.empty() && booleans.empty() && sets.empty() && presences.empty() && records.empty();
        }
    };

    struct SymmetryRecord {
        std::uint32_t variable_first, variable_count;
        std::uint32_t permutation_first, rows, width;
        unsigned char square, ipl;
    };
    /// The pools of symmetry records.
    struct SymmetryPools {
        Pool<std::uint32_t> variables, permutations;
        Pool<SymmetryRecord> records;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return variables.empty() && permutations.empty() && records.empty();
        }
    };

    /// An integer arithmetic record over model_int_arithmetic_arity operands.
    struct IntArithmeticRecord {
        std::uint32_t operands[3];
        ModelIntArithmeticOpcode opcode;
        /// terminals holds IntArithmeticTerminal bits.
        unsigned char terminals;
        unsigned char ipl;
        unsigned char padding;
    };
    static_assert(sizeof(IntArithmeticRecord) == 16, "integer arithmetic records must remain compact");

    /// Bits of IntArithmeticRecord::terminals.
    namespace IntArithmeticTerminal {
        /// The bit marking operand \a operand as a constant, not a variable.
        constexpr unsigned char
        constant(unsigned int operand) noexcept {
            return static_cast<unsigned char>(1U << operand);
        }
    } // namespace IntArithmeticTerminal

    /// A gcd, divides, product, product_mod or divmod record.
    struct IntFactorRecord {
        /// Factors in the factor pool
        std::uint32_t first, count;
        std::uint32_t modulus; ///< ProductMod modulus variable or constant
        std::uint32_t result;  ///< Result, unless int_factor_has_result fails
        std::uint32_t control; ///< Control variable when reified by one
        ModelIntFactorOpcode opcode;
        unsigned char flags; ///< IntFactorFlag bits
        unsigned char mode;  ///< ReifyMode when reified
        unsigned char ipl;   ///< Propagation level
    };
    static_assert(sizeof(IntFactorRecord) == 24, "integer factor records must remain compact");

    /// Whether records of \a opcode have a result variable.
    constexpr bool
    int_factor_has_result(ModelIntFactorOpcode opcode) noexcept {
        return opcode != ModelIntFactorOpcode::Divides && opcode != ModelIntFactorOpcode::DivMod;
    }

    /// Bits of IntFactorRecord::flags.
    namespace IntFactorFlag {
        /// The modulus is the positive constant in modulus, not a variable.
        constexpr unsigned char constant_modulus = 1;
        /// The record is reified by control or by literal.
        constexpr unsigned char reified = 2;
        /// The reification is the literal false.
        constexpr unsigned char false_control = 4;
        /// The reification is the literal true.
        constexpr unsigned char true_control = 8;
        /// The reification is a literal of either value, not a control
        /// variable.
        constexpr unsigned char control_literal = false_control | true_control;
    } // namespace IntFactorFlag

    /// Integer and Boolean record pools beside the inline pools of Records.
    struct CoreModule {
        Pool<ReifiedRecord> reifications;
        Pool<BoolLinearTerm> bool_linear_terms;
        Pool<BoolLinearRecord> bool_linears;
        Pool<BoolIntRecord> bool_ints;
        /// The integer arrays of array channels.
        Pool<std::uint32_t> int_arrays;
        /// The Boolean arrays of aggregates and Boolean array channels.
        Pool<std::uint32_t> bool_arrays;
        Pool<ArrayChannelRecord> array_channels;
        Pool<BoolRelationRecord> bool_relations;
        Pool<BoolConnectiveRecord> connectives;
        Pool<BoolAggregateRecord> aggregates;
        Pool<BoolClauseTerm> clause_terms;
        Pool<RawBoolClauseRecord> raw_clauses;
        Pool<IntArithmeticRecord> int_arithmetic;
        Pool<IntIteRecord> ites;
        /// The factors of the integer factor records.
        Pool<std::uint32_t> int_factor_variables;
        Pool<IntFactorRecord> int_factors;
        Pool<IntExpressionRecord> int_expressions;
        Pool<BoolExpressionRecord> bool_expressions;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return reifications.empty() && bool_linear_terms.empty() && bool_linears.empty() && bool_ints.empty() &&
                   int_arrays.empty() && bool_arrays.empty() && array_channels.empty() && bool_relations.empty() &&
                   connectives.empty() && aggregates.empty() && clause_terms.empty() && raw_clauses.empty() &&
                   int_arithmetic.empty() && ites.empty() && int_factor_variables.empty() && int_factors.empty() &&
                   int_expressions.empty() && bool_expressions.empty();
        }
    };

    /// Integer-global record pools, one set per family.
    struct IntGlobalModule {
        IntGlobalPools int_globals;
        CountGlobalPools count_globals;
        ExtremaPools extrema;
        DistancePools distances;
        OrderPools orders;
        SymmetryPools symmetries;
        ArrayUpdatePools array_updates;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return int_globals.empty() && count_globals.empty() && extrema.empty() && distances.empty() &&
                   orders.empty() && symmetries.empty() && array_updates.empty();
        }
    };

    /// A one-dimensional element record.
    struct ElementRecord {
        std::uint32_t payload_first;
        std::uint32_t payload_count;
        std::uint32_t selector;
        std::uint32_t result;
        int offset;
        ModelElementPayloadKind payload_kind;
        unsigned char ipl;
        /// flags holds ElementFlag bits.
        unsigned char flags;
        unsigned char padding;
    };
    static_assert(sizeof(ElementRecord) == 24, "element records must remain compact");

    /// A two-dimensional element record.
    struct Element2DRecord {
        std::uint32_t payload_first;
        std::uint32_t payload_count;
        std::uint32_t column;
        std::uint32_t row;
        std::uint32_t result;
        int column_offset;
        std::uint32_t width;
        int row_offset;
        std::uint32_t height;
        ModelElementPayloadKind payload_kind;
        unsigned char ipl;
        unsigned char padding[2];
    };
    static_assert(sizeof(Element2DRecord) == 40, "two-dimensional element records must remain compact");

    /// Bits of ElementRecord::flags.
    namespace ElementFlag {
        /// The result is the constant in result, not a variable.
        constexpr unsigned char constant_result = 1;
    } // namespace ElementFlag
    /** The operation of a table, member or domain record: direct, reified
     * (Reif, also with RM_RIMP) or half-reified (Imp) forms. Optional records
     * store an Imp table opcode or a direct member opcode.
     */
    enum class TableOpcode : unsigned char {
        TableInt,       ///< Integer extensional constraint
        TableIntReif,   ///< Reified integer extensional constraint
        TableIntImp,    ///< Half-reified integer extensional constraint
        TableBool,      ///< Boolean extensional constraint
        TableBoolReif,  ///< Reified Boolean extensional constraint
        TableBoolImp,   ///< Half-reified Boolean extensional constraint
        MemberInt,      ///< Integer member
        MemberIntReif,  ///< Reified integer member
        MemberBool,     ///< Boolean member
        MemberBoolReif, ///< Reified Boolean member
        IntIn,          ///< Integer domain
        IntInReif,      ///< Reified integer domain
        IntInImp        ///< Half-reified integer domain
    };
    /// A table, member or domain record.
    struct TableRecord {
        /// The variables, of the family of variable_type().
        Slice<std::uint32_t> variables;
        /// The tuples row by row, or the range pairs of a domain.
        Slice<int> tuples;
        std::uint32_t presence_first = 0;
        /// The value of member records, of the family of variable_type().
        std::uint32_t value = 0;
        /// The control variable, unless reified by a literal.
        ModelBoolIndex control;
        TableOpcode opcode = TableOpcode::TableInt;
        ModelTableKind kind = ModelTableKind::IntegerTable;
        Packed<ReifyMode> mode = RM_EQV;
        /// TableFlag bits.
        unsigned char flags = 0;
        Packed<IntPropLevel> ipl = IPL_DEF;
        /// The representation that finalizes the tuples: the user's for
        /// posted tables, EPK_AUTO for all other records.
        Packed<ExtensionalPropKind> representation = EPK_AUTO;
        unsigned char padding[2] = {};
        /// Return the family of the variables and the value
        ModelVariableType
        variable_type() const noexcept {
            return kind == ModelTableKind::BooleanTable || kind == ModelTableKind::BooleanMember
                       ? ModelVariableType::Boolean
                       : ModelVariableType::Integer;
        }
        /// Return the integer variables in \a pool
        ModelIntIndexes
        int_variables(const Pool<std::uint32_t>& pool) const noexcept {
            assert(variable_type() == ModelVariableType::Integer);
            return ModelIntIndexes(pool[variables]);
        }
        /// Return the Boolean variables in \a pool
        ModelBoolIndexes
        bool_variables(const Pool<std::uint32_t>& pool) const noexcept {
            assert(variable_type() == ModelVariableType::Boolean);
            return ModelBoolIndexes(pool[variables]);
        }
        /// Return the value of an integer member record
        ModelIntIndex
        int_value() const noexcept {
            assert(variable_type() == ModelVariableType::Integer);
            return ModelIntIndex(value);
        }
        /// Return the value of a Boolean member record
        ModelBoolIndex
        bool_value() const noexcept {
            assert(variable_type() == ModelVariableType::Boolean);
            return ModelBoolIndex(value);
        }
        /// Return the presences of an optional record
        Slice<std::uint32_t>
        presences() const noexcept {
            return {presence_first, variables.count};
        }
    };
    static_assert(sizeof(TableRecord) == 36, "table records must remain compact");
    static_assert(std::is_trivially_copyable_v<TableRecord>);

    /// Bits of TableRecord::flags.
    namespace TableFlag {
        /// Each variable has a presence literal in the presence pool.
        constexpr unsigned char optional = 1;
        /// The record is reified by control or by literal.
        constexpr unsigned char reified = 2;
        /// The reification is the literal false.
        constexpr unsigned char false_control = 4;
        /// The reification is the literal true.
        constexpr unsigned char true_control = 8;
        /// The reification is a literal of either value, not a control
        /// variable.
        constexpr unsigned char control_literal = false_control | true_control;
    } // namespace TableFlag

    /**
     * The element and table module. Element payloads and tables share
     * variables, whose family each record kind selects.
     */
    struct LookupModule {
        Pool<std::uint32_t> variables;
        Pool<int> element_constants;
        Pool<ElementRecord> elements;
        Pool<Element2DRecord> elements2d;
        Pool<std::uint32_t> table_presences;
        Pool<int> tuples;
        Pool<TableRecord> tables;
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return variables.empty() && element_constants.empty() && elements.empty() && elements2d.empty() &&
                   table_presences.empty() && tuples.empty() && tables.empty();
        }
    };

    /// Graph record pools; the rooted-graph, tree, path and Steiner families
    /// share nodes and edges.
    struct GraphModule {
        /// The Boolean node selectors of graph records.
        Pool<std::uint32_t> nodes;
        /// The edges of Reachability, Tree and unweighted Path records.
        Pool<GraphEdge> edges;
        /// The edges of WeightedTree, Steiner and weighted Path records.
        Pool<WeightedGraphEdge> weighted_edges;
        Pool<GraphRecord> reachability;
        Pool<GraphRecord> trees;
        Pool<WeightedTreeRecord> weighted_trees;
        Pool<PathRecord> paths;
        Pool<SteinerRecord> steiners;
        FlowPools flows;
        /// Whether the module has a graph record other than a network flow.
        bool
        has_graph_records() const noexcept {
            return !reachability.empty() || !trees.empty() || !weighted_trees.empty() || !paths.empty() ||
                   !steiners.empty();
        }
        /// Whether every pool is empty
        bool
        empty() const noexcept {
            return nodes.empty() && edges.empty() && weighted_edges.empty() && reachability.empty() && trees.empty() &&
                   weighted_trees.empty() && paths.empty() && steiners.empty() && flows.empty();
        }
    };

    /**
     * Throw ModelLimitExceeded "Model::compile: <family> <what> index
     * exhausted", or without \a family "Model::compile: <what> index
     * exhausted".
     */
    [[noreturn]] inline void
    index_exhausted(const char* family, const char* what) {
        std::string message("Model::compile: ");
        if (family != nullptr)
            message.append(family).append(" ");
        message.append(what).append(" index exhausted");
        throw ModelLimitExceeded(message);
    }

    /// Throw as index_exhausted(nullptr, \a what) unless \a size + \a add stays within \a limit.
    inline void
    require_index_room(std::size_t size, std::uint64_t add, const char* what, std::uint64_t limit = UINT32_MAX) {
        if (size > limit || add > limit - size)
            index_exhausted(nullptr, what);
    }

    struct CustomCallback;

    struct CustomRecord {
        std::uint32_t int_first;
        std::uint32_t bool_first;
        std::uint32_t int_count;
        std::uint32_t bool_count;
#ifdef GECODE_HAS_FLOAT_VARS
        std::uint32_t float_first;
        std::uint32_t float_count;
#endif
#ifdef GECODE_HAS_SET_VARS
        std::uint32_t set_first;
        std::uint32_t set_count;
#endif
    };

    /// The print function of a branching over \a Var.
    template <class Var>
    using BranchPrint = VarValPrint<Var, typename BranchTraits<Var>::ValType>;

    /// The solution-values handle of value selections over \a Var.
    template <class Var>
    struct SolutionValuesOf;
    template <>
    struct SolutionValuesOf<IntVar> {
        using Type = IntSolutionValues;
    };
    template <>
    struct SolutionValuesOf<BoolVar> {
        using Type = IntSolutionValues;
    };
#ifdef GECODE_HAS_SET_VARS
    template <>
    struct SolutionValuesOf<SetVar> {
        using Type = SetSolutionValues;
    };
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    template <>
    struct SolutionValuesOf<FloatVar> {
        using Type = FloatSolutionValues;
    };
#endif

    /**
     * The functions of one branching over \a Var, as native posting takes
     * them; an empty function is absent. Entry k belongs to variable
     * selector k.
     */
    template <class Var>
    struct BranchFunctions {
        BranchTraits<Var>::Merit merits[max_tiebreak_selectors];
        BranchTbl tbls[max_tiebreak_selectors];
        BranchTraits<Var>::Val value;
        BranchTraits<Var>::Commit commit;
        BranchTraits<Var>::Filter filter;
        BranchPrint<Var> print;
        /// Conflict-set size of last-conflict selection by selector 0, or 0.
        int last_conflict = 0;
        /// Values of a solution-guided value selection, or uninitialized.
        SolutionValuesOf<Var>::Type solution_values;

        /// Whether something here sees the variables at their posted positions.
        bool
        positional() const noexcept {
            for (unsigned int i = 0; i < max_tiebreak_selectors; i++)
                if (merits[i] || tbls[i])
                    return true;
            return value || commit || filter || print || static_cast<bool>(solution_values);
        }
    };

    /**
     * The functions of the branch records of one family by record index. A
     * null or missing entry means a record without functions, so the pool
     * grows only when a record with functions is appended.
     */
    template <class Var>
    using BranchFunctionPool = Pool<std::shared_ptr<const BranchFunctions<Var>>>;

    /// The kind of one stored LDSB symmetry.
    enum class BranchSymmetryKind : unsigned char { Variables, VariableSequences, Values, ValueSequences };

    /// The LDSB symmetries of one branch record, in posting order, each owning
    /// \a count entries from \a first.
    struct BranchSymmetries {
        struct Symmetry {
            std::uint32_t first;
            std::uint32_t count;
            std::uint32_t sequence_size;
            BranchSymmetryKind kind;
        };
        Pool<Symmetry> symmetries;
        Pool<int> entries;
    };

    /// The symmetries of the branch records of one family, indexed as a
    /// BranchFunctionPool is.
    using BranchSymmetryPool = Pool<std::shared_ptr<const BranchSymmetries>>;

    /// The native branching object that a declaration creates.
    enum class BranchObjectKind : unsigned char { IntAFC, BoolAFC, IntAction, BoolAction, IntCHB, BoolCHB };

    /// Return whether \a kind declares an object over Boolean variables.
    constexpr bool
    is_bool_branch_object(BranchObjectKind kind) noexcept {
        return kind == BranchObjectKind::BoolAFC || kind == BranchObjectKind::BoolAction ||
               kind == BranchObjectKind::BoolCHB;
    }

    /**
     * One declared AFC, action or CHB object. Its variables are the integer
     * or Boolean custom dependencies from \a first, so passes treat them as
     * they treat custom dependencies. Handles carry the issuing \a origin.
     */
    struct BranchObjectRecord {
        std::uint32_t origin;
        std::uint32_t first;
        std::uint32_t count;
        BranchObjectKind kind;
        double decay;
    };

    /// The variables of one trace declaration, or none for a general trace.
    enum class TraceKind : unsigned char {
        General,
        Integer,
        Boolean
#ifdef GECODE_HAS_FLOAT_VARS
        ,
        Float
#endif
#ifdef GECODE_HAS_SET_VARS
        ,
        Set
#endif
    };

    /**
     * One trace declaration. The traced variables are the custom
     * dependencies of the family of \a kind from \a first, so passes treat
     * them as they treat custom dependencies. The model borrows \a tracer,
     * whose dynamic type is the native tracer of \a kind.
     */
    struct TraceRecord {
        TracerBase* tracer;
        std::uint32_t first;
        std::uint32_t count;
        int events;
        TraceKind kind;
    };

    struct CustomStore {
        // Declared dependencies are local indexes, addressed by CustomRecord.
        Pool<std::uint32_t> int_dependencies;
        Pool<std::uint32_t> bool_dependencies;
#ifdef GECODE_HAS_FLOAT_VARS
        Pool<std::uint32_t> float_dependencies;
#endif
#ifdef GECODE_HAS_SET_VARS
        Pool<std::uint32_t> set_dependencies;
#endif
        Pool<std::shared_ptr<const CustomCallback>> callbacks;
        Pool<CustomRecord> records;
        Pool<BranchObjectRecord> branch_objects;
        Pool<TraceRecord> traces;
        /// The dependencies that graph legalization adds for its auxiliaries,
        /// which roots complete existentially.
        CustomRecord graph_witnesses{};
        // The integer pool also holds the functions of integer assignments.
        BranchFunctionPool<IntVar> int_branch_functions;
        BranchFunctionPool<BoolVar> bool_branch_functions;
#ifdef GECODE_HAS_FLOAT_VARS
        BranchFunctionPool<FloatVar> float_branch_functions;
#endif
#ifdef GECODE_HAS_SET_VARS
        BranchFunctionPool<SetVar> set_branch_functions;
#endif
        BranchSymmetryPool int_branch_symmetries;
        BranchSymmetryPool bool_branch_symmetries;
#ifdef GECODE_HAS_SET_VARS
        BranchSymmetryPool set_branch_symmetries;
#endif
    };

    /**
     * Return the custom dependency pool that holds the variables of a
     * \a kind trace in \a custom, or nullptr for a general trace.
     */
    inline const Pool<std::uint32_t>*
    trace_dependencies(const CustomStore& custom, TraceKind kind) noexcept {
        switch (kind) {
        case TraceKind::Integer:
            return &custom.int_dependencies;
        case TraceKind::Boolean:
            return &custom.bool_dependencies;
#ifdef GECODE_HAS_FLOAT_VARS
        case TraceKind::Float:
            return &custom.float_dependencies;
#endif
#ifdef GECODE_HAS_SET_VARS
        case TraceKind::Set:
            return &custom.set_dependencies;
#endif
        case TraceKind::General:
            break;
        }
        return nullptr;
    }

    /// Return the branch function pool of the family of \a Var in \a custom.
    template <class Var, class Custom>
    auto&
    branch_function_pool(Custom& custom) noexcept {
        if constexpr (std::is_same_v<Var, IntVar>)
            return custom.int_branch_functions;
        else if constexpr (std::is_same_v<Var, BoolVar>)
            return custom.bool_branch_functions;
#ifdef GECODE_HAS_FLOAT_VARS
        else if constexpr (std::is_same_v<Var, FloatVar>)
            return custom.float_branch_functions;
#endif
#ifdef GECODE_HAS_SET_VARS
        else if constexpr (std::is_same_v<Var, SetVar>)
            return custom.set_branch_functions;
#endif
    }

    /// Return the branch symmetry pool of the family of \a Var in \a custom.
    template <class Var, class Custom>
    auto&
    branch_symmetry_pool(Custom& custom) noexcept {
        if constexpr (std::is_same_v<Var, IntVar>)
            return custom.int_branch_symmetries;
        else if constexpr (std::is_same_v<Var, BoolVar>)
            return custom.bool_branch_symmetries;
#ifdef GECODE_HAS_SET_VARS
        else if constexpr (std::is_same_v<Var, SetVar>)
            return custom.set_branch_symmetries;
#endif
    }

    struct OutputCallback;

    struct OutputCallbackRecord {
        std::uint32_t int_first;
        std::uint32_t bool_first;
        std::uint32_t int_count;
        std::uint32_t bool_count;
#ifdef GECODE_HAS_FLOAT_VARS
        std::uint32_t float_first;
        std::uint32_t float_count;
#endif
#ifdef GECODE_HAS_SET_VARS
        std::uint32_t set_first;
        std::uint32_t set_count;
#endif
    };

    struct GridIndexStore {
        Pool<std::uint32_t> cells;
        Pool<std::uint32_t> rows;
    };

    struct OutputStore {
        // A nonempty IntGrid with this stride addresses GridIndexStore::rows.
        static constexpr std::uint32_t explicit_grid_stride = 0;
        Pool<char> text;
        /// Local indexes of declared dependencies, addressed by callback records
        Pool<std::uint32_t> callback_dependencies;
        std::shared_ptr<const GridIndexStore> grid_indexes;
        Pool<ModelOutputSegment> segments;
        Pool<std::shared_ptr<const OutputCallback>> callbacks;
        Pool<OutputCallbackRecord> callback_records;
    };

    /// How an open integer list creates the variable at each position.
    using OpenIntPositions = std::variant<IntSet, std::shared_ptr<const OpenIntVarList::Domain>,
                                          std::shared_ptr<const OpenIntVarList::Factory>>;

    /// The positions and the transition, or null, of an open integer list.
    struct OpenIntListSource {
        OpenIntPositions positions;
        std::shared_ptr<const OpenIntVarList::Transition> transition;
    };

    /// The factory and the transition of an open Boolean list; a null
    /// factory creates variables with domain 0..1.
    struct OpenBoolListSource {
        std::shared_ptr<const OpenBoolVarList::Factory> factory;
        std::shared_ptr<const OpenBoolVarList::Transition> transition;
    };

    /// The source of the positions of an open integer or Boolean list.
    using OpenListSource = std::variant<OpenIntListSource, OpenBoolListSource>;

    /**
     * One open integer or Boolean list. Its length variable is an authored
     * integer index, resolved through the handle map as custom dependencies
     * are.
     */
    struct OpenListDeclaration {
        OpenListSource source;
        std::uint32_t length;
        int max;
        /// The variable type of the positions, Integer or Boolean.
        ModelVariableType
        type() const noexcept {
            return std::holds_alternative<OpenBoolListSource>(source) ? ModelVariableType::Boolean
                                                                      : ModelVariableType::Integer;
        }
    };

    /// The selectors and functions of one open-list branching over \a Var.
    template <class Var>
    struct OpenListBranch {
        std::uint32_t state_index;
        unsigned char variable_selections[max_tiebreak_selectors];
        unsigned char variable_count;
        unsigned char value_selection;
        std::shared_ptr<const BranchFunctions<Var>> functions;
    };

    /// The window size and bounds of sequence and sliding_sum.
    struct OpenListWindow {
        int width, lower, upper;
    };

    /// The values and the window of one sequence.
    struct OpenListSequence {
        IntSet values;
        OpenListWindow window;
    };

    /**
     * One constraint or branching over the open list \a list of variable
     * type \a type. The payload is the relation for Rel, and else indexes
     * the pool of its use: automata, branches or bool_branches by type,
     * precedences, sequences, sliding_sums, and results for Min and Max.
     */
    struct OpenListRecord {
        std::uint32_t list;
        std::uint32_t payload;
        ModelOpenIntListUse use;
        ModelVariableType type;
        unsigned char ipl;
    };

    /// The open lists and the operations over them.
    struct OpenListStore {
        Pool<OpenListDeclaration> declarations;
        Pool<OpenListRecord> records;
        Pool<DFA> automata;
        Pool<OpenListBranch<IntVar>> branches;
        Pool<OpenListBranch<BoolVar>> bool_branches;
        /// The values of each precede, in order
        Pool<IntArgs> precedences;
        Pool<OpenListSequence> sequences;
        Pool<OpenListWindow> sliding_sums;
        /// The authored integer index of each min or max result
        Pool<std::uint32_t> results;

    private:
    };

    enum class OperationKind : unsigned char {
        Linear,
        BoolLinear,
        BoolRelation,
        BoolExpression,
        IntExpression,
#ifdef GECODE_HAS_FLOAT_VARS
        FloatExpression,
#endif
        BoolConnective,
        BoolAggregate,
        RawBoolClause,
        Distinct,
        Clause,
        Reified,
        Bool2Int,
        Channel,
        ArrayChannel,
        Regular,
        RegularNfa,
        RawCostRegular,
        CostRegular,
        Extensional,
        IntBranch,
        BoolBranch,
        Element,
        Element2D,
        Table,
        IntArithmetic,
        IntIte,
        IntFactor,
        Extrema,
        Distance,
        IntGlobal,
        CountGlobal,
        NetworkFlow,
        Reachability,
        Tree,
        WeightedTree,
        Path,
        Steiner,
        Packing,
        PackingAssign,
        ArrayUpdate,
        UnaryScheduling,
        CumulativeScheduling,
        SpanScheduling,
        Order,
        Symmetry,
        CustomPropagator,
        CustomBrancher,
        BranchObject,
        Trace,
        OpenIntList
#ifdef GECODE_HAS_FLOAT_VARS
        ,
        FloatRelation,
        FloatLinear,
        FloatArithmetic,
        FloatArray,
        FloatOrder,
        FloatPiecewise,
        FloatConditional,
        FloatNeural,
        FloatChannel,
        FloatBranch
#endif
#ifdef GECODE_HAS_SET_VARS
        ,
        Set,
        SetGlobal,
        SetArray,
        SetChannel,
        SetBranch,
        SetExpression
#endif
        /// Not an operation kind: one past the last kind, so that a kind
        /// appended before it counts. Only operation_kind_count reads it, and
        /// exhaustive switches route it to their unreachable path.
        ,
        End
    };

    /// The number of operation kinds in this configuration.
    constexpr std::size_t operation_kind_count = static_cast<std::size_t>(OperationKind::End);

    /// Bits of Operation::flags.
    namespace OperationFlag {
        /// Graph legalization produced the operation; auto-table excludes it.
        /// Legalization clears the bit before optimization.
        constexpr unsigned char graph_generated = 1;
    } // namespace OperationFlag

    struct Operation {
        std::uint32_t index;
        OperationKind kind;
        /// OperationFlag bits; operations derived from another copy them.
        unsigned char flags = 0;
        unsigned char padding[2] = {};
    };
    static_assert(sizeof(Operation) == 8);

    struct VariableGroupRecord {
        std::string name;
        ModelVariableType type;
        Pool<std::uint32_t> variables;
        // Whether the user retained every member; marked at compile entry.
        bool readable;
    };

    struct VariableMetadataStore {
        Pool<VariableGroupRecord> groups;
    };

    /// Whether \a level is a valid IntPropLevel bit pattern.
    inline bool
    valid_propagation_level(unsigned int level) noexcept {
        return level <= static_cast<unsigned int>(IPL_FULL | IPL_DOM);
    }

    /**
     * The canonical records of a model. A module in a ValuePtr is allocated
     * on first use and copied with its owner; one in a std::shared_ptr is
     * shared and copied on write.
     */
    struct Records {
        Pool<IntDomain> int_domains;
        // Absent means every authored integer is retained.
        ValuePtr<BitPool> int_retained;
        Pool<BoolDomain> bool_domains;
        // Absent means every authored Boolean is retained.
        ValuePtr<BitPool> bool_retained;
#ifdef GECODE_HAS_FLOAT_VARS
        ValuePtr<FloatModule> floats;
        // Absent means every authored float is retained.
        ValuePtr<BitPool> float_retained;
#endif
#ifdef GECODE_HAS_SET_VARS
        ValuePtr<SetModule> sets;
        // Absent means every authored set is retained.
        ValuePtr<BitPool> set_retained;
#endif
        Pool<LinearTerm> linear_terms;
        Pool<LinearRecord> linears;
        ValuePtr<CoreModule> core;
        Pool<DistinctTerm> distinct_terms;
        Pool<DistinctRecord> distincts;
        Pool<std::uint32_t> bool_variables;
        Pool<ClauseRecord> clauses;
        Pool<std::uint32_t> int_branch_variables;
        Pool<IntBranchRecord> int_branches;
        Pool<std::uint32_t> bool_branch_variables;
        Pool<BoolBranchRecord> bool_branches;
        ValuePtr<BranchStateStore> branch_states;
        std::shared_ptr<AutomatonStore> automata;
        ValuePtr<LookupModule> lookups;
        ValuePtr<IntGlobalModule> globals;
        ValuePtr<GraphModule> graphs;
        ValuePtr<SchedulingModule> scheduling;
        std::shared_ptr<CustomStore> custom;
        std::shared_ptr<OutputStore> output;
        ValuePtr<OpenListStore> open_lists;
        Objective objective;
        /// Local indexes of the integers that restart relaxation selects
        std::shared_ptr<const Pool<std::uint32_t>> restart_relaxation;
        ValuePtr<VariableMetadataStore> variable_metadata;
        Pool<Operation> operations;
    };

    /**
     * \name Variable families
     *
     * One descriptor per variable family. Families lists the enabled ones in
     * an order that differs from ModelVariableType; use family_index.
     */
    //@{
    /// The integer variable family.
    struct IntFamily {
        using Ref = IntRef;
        using Var = IntVar;
        using VarArray = IntVarArray;
        using VarArgs = IntVarArgs;
        using Value = int;
        static constexpr ModelVariableType type = ModelVariableType::Integer;
        static constexpr const char* article = "an";
        static constexpr const char* noun = "integer";
        static constexpr const char* reader = "ModelSpace::int_values";
        static std::size_t
        count(const Records& r) noexcept {
            return r.int_domains.size();
        }
        static ValuePtr<BitPool>&
        retained(Records& r) noexcept {
            return r.int_retained;
        }
        static const ValuePtr<BitPool>&
        retained(const Records& r) noexcept {
            return r.int_retained;
        }
        static std::span<const std::uint32_t>
        declared(const DependencySpans& dependencies) noexcept {
            return dependencies.integers;
        }
        static Value
        value(const Var& variable) {
            return variable.val();
        }
        /// Create the variables of the family of \a r in \a home (defined
        /// in runtime.cpp, the only caller, so construction inlines it).
        static inline VarArray variables(Space& home, const Records& r);
    };

    /// The Boolean variable family.
    struct BoolFamily {
        using Ref = BoolRef;
        using Var = BoolVar;
        using VarArray = BoolVarArray;
        using VarArgs = BoolVarArgs;
        using Value = unsigned char;
        static constexpr ModelVariableType type = ModelVariableType::Boolean;
        static constexpr const char* article = "a";
        static constexpr const char* noun = "Boolean";
        static constexpr const char* reader = "ModelSpace::bool_values";
        static std::size_t
        count(const Records& r) noexcept {
            return r.bool_domains.size();
        }
        static ValuePtr<BitPool>&
        retained(Records& r) noexcept {
            return r.bool_retained;
        }
        static const ValuePtr<BitPool>&
        retained(const Records& r) noexcept {
            return r.bool_retained;
        }
        static std::span<const std::uint32_t>
        declared(const DependencySpans& dependencies) noexcept {
            return dependencies.booleans;
        }
        static Value
        value(const Var& variable) {
            return static_cast<unsigned char>(variable.val());
        }
        /// Create the variables of the family of \a r in \a home (defined
        /// in runtime.cpp, the only caller, so construction inlines it).
        static inline VarArray variables(Space& home, const Records& r);
    };

#ifdef GECODE_HAS_FLOAT_VARS
    /// The float variable family.
    struct FloatFamily {
        using Ref = FloatRef;
        using Var = FloatVar;
        using VarArray = FloatVarArray;
        using VarArgs = FloatVarArgs;
        using Value = FloatVal;
        static constexpr ModelVariableType type = ModelVariableType::Float;
        static constexpr const char* article = "a";
        static constexpr const char* noun = "float";
        static constexpr const char* reader = "ModelSpace::float_values";
        static std::size_t
        count(const Records& r) noexcept {
            return r.floats ? r.floats->domains.size() : 0;
        }
        static ValuePtr<BitPool>&
        retained(Records& r) noexcept {
            return r.float_retained;
        }
        static const ValuePtr<BitPool>&
        retained(const Records& r) noexcept {
            return r.float_retained;
        }
        static std::span<const std::uint32_t>
        declared(const DependencySpans& dependencies) noexcept {
            return dependencies.floats;
        }
        static Value
        value(const Var& variable) {
            return variable.val();
        }
        /// Create the variables of the family of \a r in \a home (defined
        /// in runtime.cpp, the only caller, so construction inlines it).
        static inline VarArray variables(Space& home, const Records& r);
    };
#endif

#ifdef GECODE_HAS_SET_VARS
    /// The set variable family.
    struct SetFamily {
        using Ref = SetRef;
        using Var = SetVar;
        using VarArray = SetVarArray;
        using VarArgs = SetVarArgs;
        using Value = IntSet;
        static constexpr ModelVariableType type = ModelVariableType::Set;
        static constexpr const char* article = "a";
        static constexpr const char* noun = "set";
        static constexpr const char* reader = "ModelSpace::set_values";
        static std::size_t
        count(const Records& r) noexcept {
            return r.sets ? r.sets->domains.size() : 0;
        }
        static ValuePtr<BitPool>&
        retained(Records& r) noexcept {
            return r.set_retained;
        }
        static const ValuePtr<BitPool>&
        retained(const Records& r) noexcept {
            return r.set_retained;
        }
        static std::span<const std::uint32_t>
        declared(const DependencySpans& dependencies) noexcept {
            return dependencies.sets;
        }
        static Value
        value(const Var& variable) {
            SetVarGlbRanges ranges(variable);
            return IntSet(ranges);
        }
        /// Create the variables of the family of \a r in \a home (defined
        /// in runtime.cpp, the only caller, so construction inlines it).
        static inline VarArray variables(Space& home, const Records& r);
    };
#endif

    /// A list of variable families.
    template <class... F>
    struct FamilyList {};

    /// The enabled variable families, in family index order.
    using Families = FamilyList<IntFamily, BoolFamily
#ifdef GECODE_HAS_FLOAT_VARS
                                ,
                                FloatFamily
#endif
#ifdef GECODE_HAS_SET_VARS
                                ,
                                SetFamily
#endif
                                >;

    /// The native variable arrays of the families of a list (unevaluated).
    template <class... F>
    std::tuple<typename F::VarArray...> family_var_arrays(FamilyList<F...>);

    static_assert(std::is_same_v<SpaceVariables, decltype(family_var_arrays(Families{}))>,
                  "SpaceVariables must hold the native arrays of Families in order");

    /// Return the number of families in a list.
    template <class... F>
    consteval std::size_t
    family_list_size(FamilyList<F...>) noexcept {
        return sizeof...(F);
    }

    /// The number of enabled variable families.
    inline constexpr std::size_t family_count = family_list_size(Families{});

    /// Return the position of family \a G in a list.
    template <class G, class... F>
    consteval std::size_t
    family_position(FamilyList<F...>) noexcept {
        constexpr bool matches[] = {std::is_same_v<G, F>...};
        std::size_t position = 0;
        while (position < sizeof...(F) && !matches[position])
            position++;
        return position;
    }

    /// Return the position of the family of type \a type in a list, or the
    /// size of the list when it has none.
    template <class... F>
    constexpr std::size_t
    family_position(ModelVariableType type, FamilyList<F...>) noexcept {
        constexpr ModelVariableType types[] = {F::type...};
        std::size_t position = 0;
        while (position < sizeof...(F) && types[position] != type)
            position++;
        return position;
    }

    /// Return the index of the enabled family \a F.
    template <class F>
    consteval std::size_t
    family_index() noexcept {
        constexpr std::size_t index = family_position<F>(Families{});
        static_assert(index < family_count, "not an enabled variable family");
        return index;
    }

    /// Return the index of the family of type \a type, or family_count when
    /// the configuration disables that family.
    constexpr std::size_t
    family_index(ModelVariableType type) noexcept {
        return family_position(type, Families{});
    }

    /// One \a T per enabled family, indexed by family index.
    template <class T>
    using FamilyArray = std::array<T, family_count>;

    /// Call \a fn with std::type_identity<F> for each family F of a list.
    template <class Fn, class... F>
    constexpr void
    for_each_family_of(FamilyList<F...>, Fn& fn) {
        (fn(std::type_identity<F>{}), ...);
    }

    /// Call \a fn with std::type_identity<F> for each enabled family F, in
    /// family index order.
    template <class Fn>
    constexpr void
    for_each_family(Fn fn) {
        for_each_family_of(Families{}, fn);
    }

    /// Call \a fn with std::type_identity<F> for the family F of a list
    /// whose type is \a type, if any.
    template <class Fn, class... F>
    constexpr void
    visit_family_of(ModelVariableType type, FamilyList<F...>, Fn& fn) {
        static_cast<void>(((type == F::type && (fn(std::type_identity<F>{}), true)) || ...));
    }

    /// Call \a fn with std::type_identity<F> for the enabled family F of
    /// type \a type. Nothing happens when the configuration disables it.
    template <class Fn>
    constexpr void
    visit_family(ModelVariableType type, Fn fn) {
        visit_family_of(type, Families{}, fn);
    }

    /// Return the number of variables of type \a type in \a r, or zero when
    /// the configuration disables that family.
    inline std::size_t
    variable_count(const Records& r, ModelVariableType type) noexcept {
        std::size_t count = 0;
        visit_family(type, [&count, &r]<class F>(std::type_identity<F>) { count = F::count(r); });
        return count;
    }

    /// Return the variable count of each family of \a r.
    inline FamilyArray<std::size_t>
    variable_counts(const Records& r) noexcept {
        FamilyArray<std::size_t> counts{};
        for_each_family([&counts, &r]<class F>(std::type_identity<F>) { counts[family_index<F>()] = F::count(r); });
        return counts;
    }
    //@}

    /// The local indexes [first,end) of one family that one origin issued.
    struct IndexSpan {
        std::uint32_t first, end;
        bool
        contains(std::uint32_t index) const noexcept {
            return index >= first && index < end;
        }
        bool
        empty() const noexcept {
            return first == end;
        }
    };

    /// The handles that one origin issued: an index span per family and the
    /// packing and open-list records.
    struct OriginRange {
        std::uint32_t origin;
        FamilyArray<IndexSpan> families;
        std::uint32_t packing_first, packing_end;
        std::uint32_t open_list_first, open_list_end;
    };
    static_assert(sizeof(OriginRange) == sizeof(std::uint32_t) * (5 + 2 * family_count));

    /// The handles a compilation resolves: the origins it accepts, the map
    /// from authored to lowered local indexes, and the compiled groups.
    struct HandleMap {
        /// A compiled variable group and whether readback may read it.
        struct GroupReadback {
            ModelVariableGroup group;
            bool readable;
        };
        /// The lowered index of each authored local index, family after
        /// family in family index order, or absent for a removed variable.
        struct LocalMap {
            /// The entry of a removed variable.
            static constexpr std::uint32_t absent = std::numeric_limits<std::uint32_t>::max();
            Pool<std::uint32_t> indexes;
            /// The number of entries of each family.
            FamilyArray<std::uint32_t> counts{};

            /// Return the sum of the family counts.
            std::size_t
            total_count() const noexcept {
                std::size_t total = 0;
                for (std::uint32_t count : counts)
                    total += count;
                return total;
            }
            /// Return the position of the first entry of family \a family.
            std::size_t
            first(std::size_t family) const noexcept {
                std::size_t position = 0;
                for (std::size_t j = 0; j < family; j++)
                    position += counts[j];
                return position;
            }
            /// Return the lowered index of authored \a index of family
            /// \a family, or absent when the map has none.
            std::uint32_t
            lowered(std::size_t family, std::uint32_t index) const noexcept {
                return index < counts[family] ? indexes[first(family) + index] : absent;
            }
            /// Return the lowered index of authored \a index of type \a type,
            /// or absent when the map has none or the family is disabled.
            std::uint32_t
            lowered(ModelVariableType type, std::uint32_t index) const noexcept {
                const std::size_t family = family_index(type);
                return family < family_count ? lowered(family, index) : absent;
            }
        };
        Pool<OriginRange> origins;
        std::unique_ptr<LocalMap> local;
        /// The compiled groups of each family, in listing order.
        FamilyArray<Pool<GroupReadback>> groups;
    };

    /// Return the branch records of the integer or Boolean family of \a Var in \a r.
    template <class Var, class R>
    auto&
    branch_records(R& r) noexcept {
        if constexpr (std::is_same_v<Var, IntVar>)
            return r.int_branches;
        else
            return r.bool_branches;
    }

    /// Return the branch variables of the integer or Boolean family of \a Var in \a r.
    template <class Var, class R>
    auto&
    branch_variables(R& r) noexcept {
        if constexpr (std::is_same_v<Var, IntVar>)
            return r.int_branch_variables;
        else
            return r.bool_branch_variables;
    }

    /// Return the functions of branch record \a record of the family of
    /// \a Var in \a r, or null when it has none.
    template <class Var>
    const BranchFunctions<Var>*
    branch_functions(const Records& r, std::uint32_t record) noexcept {
        if (!r.custom)
            return nullptr;
        const BranchFunctionPool<Var>& pool = branch_function_pool<Var>(*r.custom);
        return record < pool.size() ? pool[record].get() : nullptr;
    }

    /// Return the symmetries of branch record \a record of the family of
    /// \a Var in \a r, or null when it posts no LDSB.
    template <class Var>
    const BranchSymmetries*
    branch_symmetries(const Records& r, std::uint32_t record) noexcept {
        if (!r.custom)
            return nullptr;
        const BranchSymmetryPool& pool = branch_symmetry_pool<Var>(*r.custom);
        return record < pool.size() ? pool[record].get() : nullptr;
    }

    /// Return whether branch record \a record of the family of \a Var in
    /// \a r must keep its variables at their posted positions, because
    /// functions or symmetries see them there.
    template <class Var>
    bool
    keeps_branch_variables(const Records& r, std::uint32_t record) noexcept {
        const BranchFunctions<Var>* functions = branch_functions<Var>(r, record);
        return (functions && functions->positional()) || branch_symmetries<Var>(r, record);
    }

    /// Return the module in \a slot, allocating an empty one when absent.
    template <class Module>
    inline Module&
    ensure_module(ValuePtr<Module>& slot) {
        if (!slot)
            slot.reset(new Module);
        return *slot;
    }

    /// Release \a slot if its module holds nothing.
    template <class Module>
    void
    release_if_empty(ValuePtr<Module>& slot) noexcept {
        if (slot && slot->empty())
            slot.reset();
    }

    /// Release the record modules of \a r that compilation has emptied.
    inline void
    release_unused_modules(Records& r) noexcept {
        release_if_empty(r.core);
        release_if_empty(r.lookups);
        release_if_empty(r.globals);
        release_if_empty(r.graphs);
        release_if_empty(r.scheduling);
    }

    /// Whether \a r has expression records that expression-legalization lowers.
    inline bool
    has_expression_records(const Records& r) noexcept {
        return (r.core && (!r.core->int_expressions.empty() || !r.core->bool_expressions.empty()))
#ifdef GECODE_HAS_FLOAT_VARS
               || (r.floats && !r.floats->expressions.empty())
#endif
#ifdef GECODE_HAS_SET_VARS
               || (r.sets && !r.sets->expressions.empty())
#endif
            ;
    }

    /**
     * The prepared payloads that the copies of one store share, by content,
     * so that compiling copies of a model posts the same handles. Recording
     * a finalized tuple set or a DFA adds the caller's handle, so roots post
     * the payload that the user built. The functions are safe for
     * concurrent compilations.
     */
    class PayloadCache {
        std::mutex _mutex;
        /// The rows of the tables
        SequenceSet<int> _rows;
        /// The tuple sets, keyed by rows, arity and representation
        SequenceSet<std::uint32_t> _table_keys;
        Pool<TupleSet> _tuple_sets;
        /// The DFAs, keyed by final states and transitions
        SequenceSet<int> _automaton_keys;
        Pool<DFA> _automata;
        /// The constant arrays, keyed by values
        SequenceSet<int> _array_keys;
        Pool<IntSharedArray> _arrays;

    public:
        /// A payload handle and its number in the cache
        template <class Payload>
        struct Entry {
            std::uint32_t number;
            Payload payload;
        };
        /// Return the tuple set of table \a r of \a lookups, built on first use.
        Entry<TupleSet> tuple_set(const LookupModule& lookups, const TableRecord& r);
        /// Record \a tuples as the tuple set of table \a r of \a lookups.
        void add(const LookupModule& lookups, const TableRecord& r, const TupleSet& tuples);
        /// Return the DFA of automaton \a r of \a automata, built on first use.
        Entry<DFA> dfa(const AutomatonStore& automata, const AutomatonRecord& r);
        /// Record \a dfa as the DFA of automaton \a r of \a automata.
        void add(const AutomatonStore& automata, const AutomatonRecord& r, const DFA& dfa);
        /// Return the array of the \a count constants at \a first.
        Entry<IntSharedArray> array(const int* first, std::size_t count);
    };

    /// The records of a model under construction with the identity that
    /// resolves its handles.
    struct Store : Records {
        std::uint32_t origin;
        /// The first local index of each family that origin issues
        FamilyArray<std::uint32_t> origin_first{};
        std::uint32_t packing_origin_first = 0;
        std::uint32_t open_list_origin_first = 0;
        std::uint64_t revision = 0;
        Pool<OriginRange> ancestry;
        /// The prepared payloads, shared with every copy of this store
        std::shared_ptr<PayloadCache> payload_cache = std::make_shared<PayloadCache>();

        explicit Store(std::uint32_t origin0) : origin(origin0) {}
    };

    /**
     * The tuple sets, DFAs and constant arrays that lowering-preparation
     * takes from the payload cache, so that every root posts the records
     * with shared immutable payloads. Records with equal payloads share one.
     */
    struct LoweringPayloads {
        static constexpr std::uint32_t no_payload = std::numeric_limits<std::uint32_t>::max();
        /// Finalized tuple sets, distinct by arity and tuples.
        Pool<TupleSet> tuple_sets;
        /// The tuple set of each table record, or no_payload for a record
        /// without tuple rows.
        Pool<std::uint32_t> table_payloads;
        /// DFAs, distinct by transitions and final states.
        Pool<DFA> automata;
        /// The DFA of each automaton record.
        Pool<std::uint32_t> automaton_payloads;
        /// Constant arrays, distinct by values.
        Pool<IntSharedArray> arrays;
        /// The array of each element and 2D element record, or no_payload for
        /// a record with variable payloads.
        Pool<std::uint32_t> element_payloads, element2d_payloads;
        /// The value and weight arrays of each set weights record.
        Pool<std::uint32_t> weight_value_payloads, weight_payloads;

        /// Return the entry of \a record in \a payloads, or no_payload.
        static std::uint32_t
        payload(const Pool<std::uint32_t>& payloads, std::size_t record) noexcept {
            return record < payloads.size() ? payloads[record] : no_payload;
        }
        /// Return the tuple set index of table record \a record, or no_payload.
        std::uint32_t
        table_payload(std::size_t record) const noexcept {
            return payload(table_payloads, record);
        }
        /// Return the DFA index of automaton record \a record, or no_payload.
        std::uint32_t
        automaton_payload(std::size_t record) const noexcept {
            return payload(automaton_payloads, record);
        }
    };

    /// Lazy compile-extension metadata; ordinary compilations own none.
    struct PassMetadata {
        Pool<std::string> names;
    };

    /**
     * What compilation derives beside the records: diagnostics for
     * inspection and the lowering inputs that are not records. The compile
     * pipeline owns it while it runs and seals it into the artifact.
     */
    struct ArtifactState {
        CompileDiagnostics diagnostics;
        /// Integers lowered as views of Booleans, one per integer, in order.
        Pool<Bool2IntView> bool2int_views;
        /// Absent unless the records hold a table, automaton or constant array.
        ValuePtr<LoweringPayloads> payloads;
        /// Absent unless the compilation registers or replaces passes.
        ValuePtr<PassMetadata> pass_metadata;
    };

    /**
     * The records of a compiled model with the state compilation derived
     * for them. The construction identity is not kept: the handle map of
     * the artifact resolves authored handles.
     */
    struct CompiledStore : Records {
        ArtifactState artifact;

        CompiledStore(Records&& records, ArtifactState&& artifact0)
            : Records(std::move(records)), artifact(std::move(artifact0)) {}
    };

    /**
     * Where the compiled variables of one family sit in a space once it
     * keeps only the retained ones. Without positions the family keeps
     * every compiled variable at its compiled index.
     */
    struct RetentionMap {
        /// The position of a variable that a space does not keep
        static constexpr std::uint32_t unretained = std::numeric_limits<std::uint32_t>::max();
        /// The retained position of each compiled variable, or unretained
        Pool<std::uint32_t> positions;
        /// The number of retained variables when positions are present
        std::uint32_t count = 0;
    };

    /// The immutable runtime state shared by every copy and space of one
    /// compiled model.
    struct RuntimeDescriptor {
        /// Resolves authored handles; absent when the model issued none
        std::shared_ptr<const HandleMap> handles;
        /// The output declarations, absent without output
        std::shared_ptr<const OutputStore> output;
        std::shared_ptr<const CustomObjective> custom_objective;
        /// The objective declaration identity, zero without an objective
        std::uint32_t objective_declaration = 0;
        ObjectiveKind objective_kind = ObjectiveKind::None;
        Sense objective_sense = Sense::Minimize;
        /// The variable type of each open list that each space builds
        Pool<ModelVariableType> open_lists;
        /// The retention map of each family
        FamilyArray<RetentionMap> retention;
        /// Retained integer positions that restart relaxation selects, each
        /// once, in declaration order
        Pool<std::uint32_t> relaxation;
    };

    /// Return the runtime descriptor of \a store resolved through \a handles.
    std::shared_ptr<const RuntimeDescriptor> make_runtime_descriptor(const CompiledStore& store,
                                                                     std::shared_ptr<const HandleMap> handles);

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
