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
#ifndef GECODE_MODEL_RECORD_FAMILIES_HPP
#define GECODE_MODEL_RECORD_FAMILIES_HPP

#include <gecode/model/store.hpp>
#include <gecode/model/model-internal.hpp>
#include <gecode/model/record-kinds.hh>

#include <cstddef>
#include <cstdint>
#include <cstring>
#include <type_traits>

/*
 * One description per operation family names the fields of its record in a
 * fixed order and the role of each field. CSE keys, liveness, implication
 * incidences, auto-table incidences and signatures, and operand remapping
 * are visitors over these descriptions.
 *
 * A description calls these describer methods:
 *  - scalar(value) for an integer, enumeration, flag or float constant;
 *  - scalars(first,count) for a span of such constants in a payload pool;
 *  - integer, boolean, set and floating(field,bias) for a variable operand
 *    stored as index+bias, with bias defaulting to 0.
 * Descriptions over a non-const store pass mutable fields, which is how
 * remapping rewrites operands in place. Pool offsets are not fields: a
 * description reaches the pooled elements through them instead.
 *
 * A keyed family lists every field that decides record equality, so equal
 * description words mean equal records. It lists a field that decides how
 * later fields are read (flags, kinds, opcodes, terminals, literal, mode or
 * a count) before those fields. Other families list operands only and must
 * list all fields before they become keyed.
 */

namespace Gecode::ModelDetail {

    /// Which compilation runs see the operands of a family.
    enum class OperandScope : unsigned char {
        /// Constraint operands that every run observes.
        Constraint,
        /// Raw forms that mandatory legalization removes; only staged runs,
        /// which carry a previous handle map, may still contain them.
        EarlyForm,
        /// Branching operands.
        Branch,
        /// Operands owned outside the record pools.
        Opaque
    };

    /// Variable family of an operand.
    enum class OperandRole : unsigned char { Integer = 1, Boolean, Set, Float };

    /// Description of the records of operation family \a kind.
    template <OperationKind kind>
    struct RecordFamily;

    /// Traits shared by the descriptions of one kind of family.
    template <OperandScope scope0, bool keyed0, bool replayable0>
    struct FamilyTraits {
        static constexpr OperandScope scope = scope0;
        /// Whether CSE may merge records whose descriptions are equal.
        static constexpr bool keyed = keyed0;
        /// Whether auto-table may absorb the record into a table.
        static constexpr bool replayable = replayable0;
    };
    using ReplayableFamily = FamilyTraits<OperandScope::Constraint, true, true>;
    using KeyedFamily = FamilyTraits<OperandScope::Constraint, true, false>;
    using ConstraintFamily = FamilyTraits<OperandScope::Constraint, false, false>;
    using EarlyFormFamily = FamilyTraits<OperandScope::EarlyForm, false, false>;
    using BranchFamily = FamilyTraits<OperandScope::Branch, false, false>;
    struct OpaqueFamily : FamilyTraits<OperandScope::Opaque, false, false> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT&, std::uint32_t, Describer&) {}
    };

    /// The public pass view, the records(context) range of a family header,
    /// that yields the entry operations of a family.
    enum class PassView : unsigned char {
        IntLinear,
        Table,
        Element,
        Element2D,
        IntArithmetic,
        IntFactor,
        Extrema,
        Distance,
        Automaton,
        CostRegular,
        Flow,
        Distinct,
        ReifiedLinear,
        BoolLinear,
        BoolRelation,
        BoolConnective,
        BoolAggregate,
        Clause,
        RawClause,
        Channel,
        ArrayChannel,
        Ite,
        IntGlobal,
        CountGlobal,
        Order,
        Symmetry,
        ArrayUpdate,
        IntExpression,
        BoolExpression,
        Regular,
        RegularNfa,
        Reachability,
        Tree,
        WeightedTree,
        GraphPath,
        Steiner,
        Unary,
        Cumulative,
        Span,
        Packing,
        PackingAssign,
        OpenIntList,
        IntBranch,
        BoolBranch,
        CustomPropagator,
        CustomBrancher,
        BranchObject,
        Trace
#ifdef GECODE_HAS_FLOAT_VARS
        ,
        FloatBranch,
        FloatRelation,
        FloatLinear,
        FloatArithmetic,
        FloatArray,
        FloatOrder,
        FloatPiecewise,
        FloatConditional,
        FloatNeural,
        FloatChannel,
        FloatExpression
#endif
#ifdef GECODE_HAS_SET_VARS
        ,
        SetBranch,
        SetConstraint,
        SetGlobal,
        SetArray,
        SetChannel,
        SetExpression
#endif
        /// Not a view: one past the last view, read only by pass_view_count.
        ,
        End
    };
    /// The number of PassView values in this configuration.
    constexpr std::size_t pass_view_count = static_cast<std::size_t>(PassView::End);

    /**
     * The tag that every description inherits to name the public pass view
     * of its family. pass_view() reads the tag of every family, so a family
     * without a view does not compile.
     */
    template <PassView view0>
    struct PublicView {
        static_assert(view0 != PassView::End, "a public pass view tag must name a view");
        static constexpr PassView view = view0;
    };

    /// Return the index stored in operand field \a field.
    template <class F>
    forceinline std::uint32_t
    operand_index(const F& field) {
        return static_cast<std::uint32_t>(field);
    }
    template <class Var>
    forceinline std::uint32_t
    operand_index(ModelIndex<Var> field) {
        return field.value();
    }

    /// \name Operand spans of one role in a pool
    //@{
    template <class Describer, class Operands>
    forceinline void
    integer_span(Describer& d, Operands& pool, std::size_t first, std::size_t count) {
        for (std::size_t i = 0; i < count; i++)
            d.integer(pool[first + i]);
    }
    template <class Describer, class Operands>
    forceinline void
    boolean_span(Describer& d, Operands& pool, std::size_t first, std::size_t count) {
        for (std::size_t i = 0; i < count; i++)
            d.boolean(pool[first + i]);
    }
    template <class Describer, class Operands>
    forceinline void
    set_span(Describer& d, Operands& pool, std::size_t first, std::size_t count) {
        for (std::size_t i = 0; i < count; i++)
            d.set(pool[first + i]);
    }
    template <class Describer, class Operands>
    forceinline void
    float_span(Describer& d, Operands& pool, std::size_t first, std::size_t count) {
        for (std::size_t i = 0; i < count; i++)
            d.floating(pool[first + i]);
    }
    //@}

    template <class Describer, class Record, class StoreT>
    forceinline void
    describe_linear(StoreT& s, Record& r, Describer& d) {
        d.scalar(r.count);
        d.scalar(r.relation);
        d.scalar(r.ipl);
        d.scalar(r.right);
        for (std::uint32_t i = 0; i < r.count; i++) {
            auto& term = s.linear_terms[r.first + i];
            d.integer(term.variable);
            d.scalar(term.coefficient);
        }
    }

    template <>
    struct RecordFamily<OperationKind::Linear> : ReplayableFamily, PublicView<PassView::IntLinear> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            describe_linear(s, s.linears[index], d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Reified> : ReplayableFamily, PublicView<PassView::ReifiedLinear> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.core->reifications[index];
            d.scalar(r.mode);
            d.scalar(r.literal);
            if (r.literal)
                d.scalar(r.control);
            else
                d.boolean(r.control);
            describe_linear(s, s.linears[r.linear], d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::BoolLinear> : ReplayableFamily, PublicView<PassView::BoolLinear> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& core = *s.core;
            auto& r = core.bool_linears[index];
            d.scalar(r.count);
            d.scalar(r.relation);
            d.scalar(r.mode);
            d.scalar(r.literal);
            d.scalar(r.ipl);
            d.scalar(r.controlled);
            d.scalar(r.right_variable);
            if (!r.literal && r.controlled)
                d.boolean(r.control);
            else
                d.scalar(r.control);
            if (r.right_variable)
                d.integer(r.right);
            else
                d.scalar(r.right);
            for (std::uint32_t i = 0; i < r.count; i++) {
                auto& term = core.bool_linear_terms[r.first + i];
                d.boolean(term.variable);
                d.scalar(term.coefficient);
            }
        }
    };

    template <>
    struct RecordFamily<OperationKind::BoolRelation> : ReplayableFamily, PublicView<PassView::BoolRelation> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.core->bool_relations[index];
            d.scalar(r.opcode);
            d.scalar(r.terminals);
            d.scalar(r.mode);
            d.scalar(r.ipl);
            if (r.terminals & BoolRelationTerminal::left_literal)
                d.scalar(r.left);
            else
                d.boolean(r.left);
            if (r.terminals & BoolRelationTerminal::right_literal)
                d.scalar(r.right);
            else
                d.boolean(r.right);
            if (bool_relation_has_variable_control(r))
                d.boolean(r.control);
            else
                d.scalar(r.control);
        }
    };

    template <>
    struct RecordFamily<OperationKind::BoolConnective> : ReplayableFamily, PublicView<PassView::BoolConnective> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.core->connectives[index];
            d.scalar(r.opcode);
            d.scalar(r.terminals);
            d.scalar(r.ipl);
            if (r.terminals & BoolConnectiveTerminal::left_literal)
                d.scalar(r.left);
            else
                d.boolean(r.left);
            if (r.terminals & BoolConnectiveTerminal::right_literal)
                d.scalar(r.right);
            else
                d.boolean(r.right);
            if (r.terminals & BoolConnectiveTerminal::result_literal)
                d.scalar(r.result);
            else
                d.boolean(r.result);
        }
    };

    template <>
    struct RecordFamily<OperationKind::BoolAggregate> : ReplayableFamily, PublicView<PassView::BoolAggregate> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& core = *s.core;
            auto& r = core.aggregates[index];
            d.scalar(r.count);
            d.scalar(r.opcode);
            d.scalar(r.result_literal);
            d.scalar(r.ipl);
            if (r.result_literal)
                d.scalar(r.result);
            else
                d.boolean(r.result);
            boolean_span(d, core.bool_arrays, r.first, r.count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::RawBoolClause> : EarlyFormFamily, PublicView<PassView::RawClause> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& core = *s.core;
            auto& r = core.raw_clauses[index];
            for (std::uint32_t i = 0; i < r.positive_count + r.negative_count; i++) {
                auto& term = core.clause_terms[r.first + i];
                if (!term.literal)
                    d.boolean(term.value);
            }
            if (!r.control_literal)
                d.boolean(r.control);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Clause> : ReplayableFamily, PublicView<PassView::Clause> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.clauses[index];
            d.scalar(r.positive_count);
            d.scalar(r.negative_count);
            d.scalar(r.operation);
            d.scalar(r.value);
            d.scalar(r.ipl);
            d.scalar(r.opcode);
            if (clause_has_control(r))
                d.boolean(r.control);
            boolean_span(d, s.bool_variables, r.positive_first, r.positive_count);
            boolean_span(d, s.bool_variables, r.negative_first, r.negative_count);
        }
    };

    template <class Describer, class Record>
    forceinline void
    describe_bool_int(Record& r, Describer& d) {
        d.scalar(r.opcode);
        d.scalar(r.operands);
        d.scalar(r.ipl.get());
        if (r.operands & BoolIntOperand::bool_literal)
            d.scalar(r.boolean);
        else
            d.boolean(r.boolean);
        if (r.operands & BoolIntOperand::int_literal)
            d.scalar(r.integer);
        else
            d.integer(r.integer);
    }

    template <>
    struct RecordFamily<OperationKind::Bool2Int> : EarlyFormFamily, PublicView<PassView::Channel> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            describe_bool_int(s.core->bool_ints[index], d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Channel> : ReplayableFamily, PublicView<PassView::Channel> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            describe_bool_int(s.core->bool_ints[index], d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::ArrayChannel> : ReplayableFamily, PublicView<PassView::ArrayChannel> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& core = *s.core;
            auto& r = core.array_channels[index];
            d.scalar(r.count);
            d.scalar(r.opcode);
            d.scalar(r.first_offset);
            d.scalar(r.second_offset);
            d.scalar(r.ipl);
            if (r.opcode == ArrayChannelOpcode::Boolean) {
                boolean_span(d, core.bool_arrays, r.first, r.count);
                d.integer(r.second);
            } else {
                integer_span(d, core.int_arrays, r.first, r.count);
                integer_span(d, core.int_arrays, r.second, r.count);
            }
        }
    };

    template <>
    struct RecordFamily<OperationKind::Distinct> : ReplayableFamily, PublicView<PassView::Distinct> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.distincts[index];
            d.scalar(r.count);
            d.scalar(r.ipl);
            for (std::uint32_t i = 0; i < r.count; i++) {
                auto& term = s.distinct_terms[r.first + i];
                d.integer(term.variable);
                d.scalar(term.offset);
            }
        }
    };

    /// Whether element payload kind \a kind holds Booleans.
    inline bool
    boolean_element_payload(ModelElementPayloadKind kind) noexcept {
        return kind == ModelElementPayloadKind::ConstantBool || kind == ModelElementPayloadKind::BoolVariables;
    }

    template <class Describer, class Lookups>
    forceinline void
    describe_element_payload(Lookups& lookups, ModelElementPayloadKind kind, std::uint32_t first, std::uint32_t count,
                             Describer& d) {
        switch (kind) {
        case ModelElementPayloadKind::ConstantInt:
        case ModelElementPayloadKind::ConstantBool:
            d.scalars(lookups.element_constants.data() + first, count);
            break;
        case ModelElementPayloadKind::IntVariables:
            integer_span(d, lookups.variables, first, count);
            break;
        case ModelElementPayloadKind::BoolVariables:
            boolean_span(d, lookups.variables, first, count);
            break;
        }
    }

    template <>
    struct RecordFamily<OperationKind::Element> : ReplayableFamily, PublicView<PassView::Element> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& lookups = *s.lookups;
            auto& r = lookups.elements[index];
            d.scalar(r.payload_count);
            d.scalar(r.offset);
            d.scalar(r.payload_kind);
            d.scalar(r.ipl);
            d.scalar(r.flags);
            d.integer(r.selector);
            if (r.flags & ElementFlag::constant_result)
                d.scalar(r.result);
            else if (boolean_element_payload(r.payload_kind))
                d.boolean(r.result);
            else
                d.integer(r.result);
            describe_element_payload(lookups, r.payload_kind, r.payload_first, r.payload_count, d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Element2D> : ReplayableFamily, PublicView<PassView::Element2D> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& lookups = *s.lookups;
            auto& r = lookups.elements2d[index];
            d.scalar(r.payload_count);
            d.scalar(r.column_offset);
            d.scalar(r.width);
            d.scalar(r.row_offset);
            d.scalar(r.height);
            d.scalar(r.payload_kind);
            d.scalar(r.ipl);
            d.integer(r.column);
            d.integer(r.row);
            if (boolean_element_payload(r.payload_kind))
                d.boolean(r.result);
            else
                d.integer(r.result);
            describe_element_payload(lookups, r.payload_kind, r.payload_first, r.payload_count, d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Table> : ReplayableFamily, PublicView<PassView::Table> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& lookups = *s.lookups;
            auto& r = lookups.tables[index];
            d.scalar(r.variables.count);
            d.scalar(r.tuples.count);
            d.scalar(r.kind);
            d.scalar(r.mode.get());
            d.scalar(r.flags);
            d.scalar(r.opcode);
            d.scalar(r.ipl.get());
            d.scalar(r.representation.get());
            if (r.variable_type() == ModelVariableType::Boolean)
                boolean_span(d, lookups.variables, r.variables.first, r.variables.count);
            else
                integer_span(d, lookups.variables, r.variables.first, r.variables.count);
            d.scalars(lookups.tuples[r.tuples].data(), r.tuples.count);
            switch (r.kind) {
            case ModelTableKind::IntegerMember:
                d.integer(r.value);
                break;
            case ModelTableKind::BooleanMember:
                d.boolean(r.value);
                break;
            case ModelTableKind::IntegerTable:
            case ModelTableKind::BooleanTable:
            case ModelTableKind::IntegerDomain:
                d.scalar(r.value);
                break;
            }
            if ((r.flags & TableFlag::reified) && !(r.flags & TableFlag::control_literal))
                d.boolean(r.control);
            else
                d.scalar(r.control.value());
            if (r.flags & TableFlag::optional)
                boolean_span(d, lookups.table_presences, r.presence_first, r.variables.count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::IntArithmetic> : ReplayableFamily, PublicView<PassView::IntArithmetic> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.core->int_arithmetic[index];
            d.scalar(r.opcode);
            d.scalar(r.terminals);
            d.scalar(r.ipl);
            const unsigned int arity = model_int_arithmetic_arity(r.opcode);
            for (unsigned int i = 0; i < 3; i++)
                if (i < arity && !(r.terminals & IntArithmeticTerminal::constant(i)))
                    d.integer(r.operands[i]);
                else
                    d.scalar(r.operands[i]);
        }
    };

    template <>
    struct RecordFamily<OperationKind::IntIte> : ReplayableFamily, PublicView<PassView::Ite> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.core->ites[index];
            d.scalar(r.ipl);
            d.scalar(r.flags);
            d.boolean(r.condition);
            if (r.flags & IteFlag::boolean) {
                d.boolean(r.yes);
                d.boolean(r.no);
                d.boolean(r.result);
            } else {
                d.integer(r.yes);
                d.integer(r.no);
                d.integer(r.result);
            }
        }
    };

    template <>
    struct RecordFamily<OperationKind::IntFactor> : ReplayableFamily, PublicView<PassView::IntFactor> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& core = *s.core;
            auto& r = core.int_factors[index];
            d.scalar(r.opcode);
            d.scalar(r.flags);
            d.scalar(r.mode);
            d.scalar(r.ipl);
            d.scalar(r.count);
            integer_span(d, core.int_factor_variables, r.first, r.count);
            if (r.opcode == ModelIntFactorOpcode::ProductMod && !(r.flags & IntFactorFlag::constant_modulus))
                d.integer(r.modulus);
            else
                d.scalar(r.modulus);
            if (int_factor_has_result(r.opcode))
                d.integer(r.result);
            else
                d.scalar(r.result);
            if ((r.flags & IntFactorFlag::reified) && !(r.flags & IntFactorFlag::control_literal))
                d.boolean(r.control);
            else
                d.scalar(r.control);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Extrema> : ReplayableFamily, PublicView<PassView::Extrema> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& extrema = s.globals->extrema;
            auto& r = extrema.records[index];
            d.scalar(r.count);
            d.scalar(r.offset);
            d.scalar(r.opcode);
            d.scalar(r.kind);
            d.scalar(r.flags);
            d.scalar(r.ipl);
            const bool integer = r.kind == ModelExtremaKind::Integer;
            if (integer)
                integer_span(d, extrema.variables, r.first, r.count);
            else
                boolean_span(d, extrema.variables, r.first, r.count);
            if (r.flags & ExtremaFlag::optional)
                boolean_span(d, extrema.presences, r.first, r.count);
            bool selector = false, result = false;
            switch (r.opcode) {
            case ModelExtremaOpcode::Minimum:
            case ModelExtremaOpcode::Maximum:
                result = true;
                break;
            case ModelExtremaOpcode::ArgMinimum:
            case ModelExtremaOpcode::ArgMaximum:
                selector = true;
                break;
            case ModelExtremaOpcode::ArgValue:
                selector = result = true;
                break;
            }
            if (selector)
                d.integer(r.selector);
            else
                d.scalar(r.selector);
            if (!result)
                d.scalar(r.result);
            else if (integer)
                d.integer(r.result);
            else
                d.boolean(r.result);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Distance> : ConstraintFamily, PublicView<PassView::Distance> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& distances = s.globals->distances;
            auto& r = distances.records[index];
            integer_span(d, distances.variables, r.first, r.count);
            if (!(r.flags & DistanceFlag::constant_separation))
                d.integer(r.operand);
        }
    };

    template <class Describer, class Record, class StoreT>
    forceinline void
    describe_regular(StoreT& s, Record& r, Describer& d) {
        integer_span(d, s.automata->variables, r.variable_first, r.variable_count);
    }

    template <>
    struct RecordFamily<OperationKind::Regular> : EarlyFormFamily, PublicView<PassView::Regular> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            describe_regular(s, s.automata->regular_records[index], d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::RegularNfa> : EarlyFormFamily, PublicView<PassView::RegularNfa> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            describe_regular(s, s.automata->regular_records[index], d);
        }
    };

    // The total cost is also the last element of the variable span.
    template <class Describer, class StoreT>
    forceinline void
    describe_cost_regular(StoreT& s, std::uint32_t index, Describer& d) {
        auto& automata = *s.automata;
        auto& r = automata.cost_regular_records[index];
        integer_span(d, automata.variables, r.variable_first, r.variable_count + 1U);
        d.integer(r.total_cost);
    }

    template <>
    struct RecordFamily<OperationKind::RawCostRegular> : EarlyFormFamily, PublicView<PassView::CostRegular> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            describe_cost_regular(s, index, d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::CostRegular> : ConstraintFamily, PublicView<PassView::CostRegular> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            describe_cost_regular(s, index, d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Extensional> : ConstraintFamily, PublicView<PassView::Automaton> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& automata = *s.automata;
            auto& r = automata.records[index];
            if (r.boolean)
                boolean_span(d, automata.variables, r.variable_first, r.variable_count);
            else
                integer_span(d, automata.variables, r.variable_first, r.variable_count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::IntBranch> : BranchFamily, PublicView<PassView::IntBranch> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.int_branches[index];
            integer_span(d, s.int_branch_variables, r.first, r.count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::BoolBranch> : BranchFamily, PublicView<PassView::BoolBranch> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.bool_branches[index];
            boolean_span(d, s.bool_branch_variables, r.first, r.count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::IntGlobal> : ConstraintFamily, PublicView<PassView::IntGlobal> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& globals = s.globals->int_globals;
            auto& r = globals.records[index];
            if (r.kind == IntGlobalKind::SequenceBool)
                boolean_span(d, globals.variables, r.variable_first, r.variable_count);
            else
                integer_span(d, globals.variables, r.variable_first, r.variable_count);
            // Presence spans start at result-1 when result is nonzero.
            switch (r.kind) {
            case IntGlobalKind::NValue:
                d.integer(r.result);
                break;
            case IntGlobalKind::CircuitCost:
            case IntGlobalKind::PathCost:
                d.integer(r.result, 1);
                break;
            case IntGlobalKind::CircuitCostArray:
            case IntGlobalKind::PathCostArray:
                d.integer(r.result, 1);
                integer_span(d, globals.variables, static_cast<std::size_t>(r.variable_first) + r.variable_count,
                             r.variable_count);
                break;
            case IntGlobalKind::DistinctOptional:
                boolean_span(d, globals.presences, r.auxiliary_first, r.auxiliary_count);
                break;
            case IntGlobalKind::PrecedeOptional:
            case IntGlobalKind::SequenceInt:
            case IntGlobalKind::Circuit:
            case IntGlobalKind::Subcircuit:
                if (r.result)
                    boolean_span(d, globals.presences, r.result - 1, r.variable_count);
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
            if (is_path(r.kind))
                integer_span(d, globals.variables, path_ends_first(r), 2);
        }
    };

    template <>
    struct RecordFamily<OperationKind::CountGlobal> : ConstraintFamily, PublicView<PassView::CountGlobal> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& globals = s.globals->count_globals;
            auto& r = globals.records[index];
            integer_span(d, globals.variables, r.variable_first, r.variable_count);
            if (r.flags & CountGlobalFlag::optional)
                boolean_span(d, globals.presences, r.presence_first, r.variable_count);
            switch (r.kind) {
            case CountGlobalKind::Gcc:
                integer_span(d, globals.auxiliaries, r.auxiliary_first, r.auxiliary_count);
                break;
            case CountGlobalKind::Count:
                if (!(r.flags & CountGlobalFlag::constant_value))
                    d.integer(r.value);
                if (!(r.flags & CountGlobalFlag::constant_result))
                    d.integer(r.result);
                if (r.flags & CountGlobalFlag::reified)
                    d.boolean(r.auxiliary_first);
                break;
            case CountGlobalKind::Among:
            case CountGlobalKind::GccBounds:
            case CountGlobalKind::CountMatches:
                if (!(r.flags & CountGlobalFlag::constant_result))
                    d.integer(r.result);
                break;
            case CountGlobalKind::GccSets:
                // Cardinalities have no variable dependencies.
                break;
            }
        }
    };

    template <>
    struct RecordFamily<OperationKind::NetworkFlow> : EarlyFormFamily, PublicView<PassView::Flow> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& flows = s.graphs->flows;
            auto& r = flows.records[index];
            integer_span(d, flows.variables, r.arc_first, r.arc_count);
            if (r.flags & FlowFlag::cost)
                d.integer(r.cost);
        }
    };

    /// Describe the node selectors of \a r and the selectors of its \a edges.
    template <class Describer, class Graph, class Edges, class Record>
    forceinline void
    describe_graph_selectors(Graph& graph, Edges& edges, Record& r, Describer& d) {
        boolean_span(d, graph.nodes, r.node_first, r.node_count);
        for (std::uint32_t i = 0; i < r.edge_count; i++)
            d.boolean(edges[r.edge_first + i].selector);
    }

    /// Describe the rooted graph \a r of a Reachability or Tree record.
    template <class Describer, class Graph, class Record>
    forceinline void
    describe_rooted_graph(Graph& graph, Record& r, Describer& d) {
        describe_graph_selectors(graph, graph.edges, r, d);
        if (r.root_kind == GraphTerminalKind::Variable)
            d.integer(r.root);
    }

    template <>
    struct RecordFamily<OperationKind::Reachability> : ConstraintFamily, PublicView<PassView::Reachability> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& graph = *s.graphs;
            describe_rooted_graph(graph, graph.reachability[index], d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Tree> : EarlyFormFamily, PublicView<PassView::Tree> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& graph = *s.graphs;
            describe_rooted_graph(graph, graph.trees[index], d);
        }
    };

    template <>
    struct RecordFamily<OperationKind::WeightedTree> : EarlyFormFamily, PublicView<PassView::WeightedTree> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& graph = *s.graphs;
            auto& r = graph.weighted_trees[index];
            for (std::uint32_t i = 0; i < r.edge_count; i++)
                d.boolean(graph.weighted_edges[r.edge_first + i].selector);
            if (r.directed && !r.root_literal)
                d.integer(r.root);
            if (!r.cost_literal)
                d.integer(r.cost);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Path> : EarlyFormFamily, PublicView<PassView::GraphPath> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& graph = *s.graphs;
            auto& r = graph.paths[index];
            if (r.weighted)
                describe_graph_selectors(graph, graph.weighted_edges, r, d);
            else
                describe_graph_selectors(graph, graph.edges, r, d);
            if (!r.source_literal)
                d.integer(r.source);
            if (!r.sink_literal)
                d.integer(r.sink);
            if (r.weighted && !r.cost_literal)
                d.integer(r.cost);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Steiner> : EarlyFormFamily, PublicView<PassView::Steiner> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& graph = *s.graphs;
            auto& r = graph.steiners[index];
            describe_graph_selectors(graph, graph.weighted_edges, r, d);
            if (r.directed && !r.root_literal)
                d.integer(r.root);
            if (!r.cost_literal)
                d.integer(r.cost);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Packing> : KeyedFamily, PublicView<PassView::Packing> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& packing = s.scheduling->packing;
            auto& r = packing.records[index];
            d.scalar(r.kind);
            d.scalar(r.first_count);
            d.scalar(r.second_count);
            d.scalar(r.offset);
            d.scalar(r.ipl);
            d.scalar(r.flags);
            integer_span(d, packing.variables, r.variable_first, packing_variable_width(r));
            d.scalars(packing.values.data() + r.value_first, packing_value_width(r));
            boolean_span(d, packing.presences, r.presence_first, packing_presence_width(r));
        }
    };

    /// The producer reference of an assignment is remapped by its owner.
    template <>
    struct RecordFamily<OperationKind::PackingAssign> : OpaqueFamily, PublicView<PassView::PackingAssign> {};
    /// Open-list operations read positions that exist only at runtime.
    template <>
    struct RecordFamily<OperationKind::OpenIntList> : OpaqueFamily, PublicView<PassView::OpenIntList> {};

    template <>
    struct RecordFamily<OperationKind::ArrayUpdate> : EarlyFormFamily, PublicView<PassView::ArrayUpdate> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& updates = s.globals->array_updates;
            auto& r = updates.records[index];
            integer_span(d, updates.variables, r.variable_first,
                         2U * (static_cast<std::size_t>(r.input_count) + r.update_count));
        }
    };

    template <>
    struct RecordFamily<OperationKind::UnaryScheduling> : KeyedFamily, PublicView<PassView::Unary> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& scheduling = *s.scheduling;
            auto& r = scheduling.unary_records[index];
            d.scalar(r.count);
            d.scalar(r.optional);
            d.scalar(r.ipl);
            integer_span(d, scheduling.starts, r.first, r.count);
            d.scalars(scheduling.durations.data() + r.first, r.count);
            if (r.optional)
                boolean_span(d, scheduling.presences, r.presence_first, r.count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::CumulativeScheduling> : KeyedFamily, PublicView<PassView::Cumulative> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& scheduling = *s.scheduling;
            auto& r = scheduling.cumulative_records[index];
            d.scalar(r.kind);
            d.scalar(r.flags);
            d.scalar(r.count);
            d.scalar(r.capacity_count);
            d.scalar(r.upper);
            d.scalar(r.ipl);
            integer_span(d, scheduling.cumulative_variables, r.variable_first, cumulative_variable_width(r));
            d.scalars(scheduling.cumulative_values.data() + r.value_first, cumulative_value_width(r));
            if (has_capacity_variable(r))
                d.integer(r.capacity);
            else
                d.scalar(r.capacity);
            if (has_task_presences(r.kind))
                boolean_span(d, scheduling.presences, r.presence_first, r.count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::SpanScheduling> : EarlyFormFamily, PublicView<PassView::Span> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& scheduling = *s.scheduling;
            auto& r = scheduling.span_records[index];
            const std::size_t tasks = static_cast<std::size_t>(r.count) + 1U;
            integer_span(d, scheduling.span_variables, r.variable_first, 2U * tasks);
            boolean_span(d, scheduling.span_presences, r.presence_first, tasks);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Order> : KeyedFamily, PublicView<PassView::Order> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& orders = s.globals->orders;
            auto& r = orders.records[index];
            d.scalar(r.opcode);
            d.scalar(r.kind);
            d.scalar(r.flags);
            d.scalar(r.ipl);
            d.scalar(r.offset);
            d.scalar(r.second_duration);
            d.scalar(r.count);
            d.scalar(r.second_count);
            d.scalar(r.third_count);
            d.scalar(r.presence_count);
            switch (r.kind) {
            case OrderKind::Integer:
                integer_span(d, orders.integers, r.first, r.count);
                integer_span(d, orders.integers, r.second_first, r.second_count);
                integer_span(d, orders.integers, r.third_first, r.third_count);
                break;
            case OrderKind::Boolean:
                boolean_span(d, orders.booleans, r.first, r.count);
                boolean_span(d, orders.booleans, r.second_first, r.second_count);
                boolean_span(d, orders.booleans, r.third_first, r.third_count);
                break;
            case OrderKind::Set:
                set_span(d, orders.sets, r.first, r.count);
                set_span(d, orders.sets, r.second_first, r.second_count);
                set_span(d, orders.sets, r.third_first, r.third_count);
                break;
            }
            boolean_span(d, orders.presences, r.presence_first, r.presence_count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Symmetry> : EarlyFormFamily, PublicView<PassView::Symmetry> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& symmetries = s.globals->symmetries;
            auto& r = symmetries.records[index];
            integer_span(d, symmetries.variables, r.variable_first, r.variable_count);
        }
    };

    /// Expression records are remapped by ExpressionRemapper.
    template <>
    struct RecordFamily<OperationKind::BoolExpression> : OpaqueFamily, PublicView<PassView::BoolExpression> {};
    template <>
    struct RecordFamily<OperationKind::IntExpression> : OpaqueFamily, PublicView<PassView::IntExpression> {};
    /// Custom records declare their dependencies in the custom store.
    template <>
    struct RecordFamily<OperationKind::CustomPropagator> : OpaqueFamily, PublicView<PassView::CustomPropagator> {};
    template <>
    struct RecordFamily<OperationKind::CustomBrancher> : OpaqueFamily, PublicView<PassView::CustomBrancher> {};
    /// Branching object declarations keep their variables as custom dependencies.
    template <>
    struct RecordFamily<OperationKind::BranchObject> : OpaqueFamily, PublicView<PassView::BranchObject> {};
    /// Trace declarations keep their variables as custom dependencies.
    template <>
    struct RecordFamily<OperationKind::Trace> : OpaqueFamily, PublicView<PassView::Trace> {};

#ifdef GECODE_HAS_FLOAT_VARS
    template <>
    struct RecordFamily<OperationKind::FloatExpression> : OpaqueFamily, PublicView<PassView::FloatExpression> {};

    template <>
    struct RecordFamily<OperationKind::FloatChannel> : ConstraintFamily, PublicView<PassView::FloatChannel> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.floats->int_float_channels[index];
            d.integer(r.integer);
            d.floating(r.floating);
        }
    };

    template <>
    struct RecordFamily<OperationKind::FloatBranch> : BranchFamily, PublicView<PassView::FloatBranch> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& floats = *s.floats;
            auto& r = floats.branches[index];
            float_span(d, floats.branch_variables, r.first, r.count);
        }
    };

    /// Describe the reification of a float relation or linear record.
    template <class Describer, class Reification>
    forceinline void
    describe_float_reification(Reification& r, Describer& d) {
        d.scalar(r.form);
        d.scalar(r.mode);
        if (r.form == FloatControl::Variable)
            d.boolean(r.control);
    }

    template <>
    struct RecordFamily<OperationKind::FloatRelation> : KeyedFamily, PublicView<PassView::FloatRelation> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.floats->relations[index];
            d.scalar(r.relation);
            d.scalar(r.constant_right);
            describe_float_reification(r.reification, d);
            d.floating(r.left);
            if (r.constant_right)
                d.scalar(r.constant);
            else
                d.floating(r.right);
        }
    };

    template <>
    struct RecordFamily<OperationKind::FloatLinear> : KeyedFamily, PublicView<PassView::FloatLinear> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& floats = *s.floats;
            auto& r = floats.linears[index];
            d.scalar(r.relation);
            d.scalar(r.constant);
            d.scalar(r.count);
            describe_float_reification(r.reification, d);
            for (std::uint32_t i = 0; i < r.count; i++) {
                auto& term = floats.terms[r.first + i];
                d.floating(term.variable);
                d.scalar(term.coefficient);
            }
        }
    };

    template <>
    struct RecordFamily<OperationKind::FloatArithmetic> : KeyedFamily, PublicView<PassView::FloatArithmetic> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& r = s.floats->arithmetic[index];
            d.scalar(r.opcode);
            d.scalar(r.exponent);
            d.scalar(r.base);
            if (r.opcode == FloatArithmeticOpcode::Ite)
                d.boolean(r.condition);
            d.floating(r.x);
            if (has_second_operand(r.opcode))
                d.floating(r.y);
            d.floating(r.result);
        }
    };

    template <>
    struct RecordFamily<OperationKind::FloatArray> : KeyedFamily, PublicView<PassView::FloatArray> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& floats = *s.floats;
            auto& r = floats.arrays[index];
            d.scalar(r.opcode);
            d.scalar(r.count);
            d.scalar(r.offset);
            if (has_selector(r.opcode))
                d.integer(r.selector);
            d.floating(r.result);
            if (has_constants(r.opcode))
                d.scalars(floats.array_constants.data() + r.first, r.count);
            else
                float_span(d, floats.array_variables, r.first, r.count);
            if (has_presences(r.opcode))
                boolean_span(d, floats.array_presences, r.presence_first, r.count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::FloatOrder> : KeyedFamily, PublicView<PassView::FloatOrder> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& floats = *s.floats;
            auto& r = floats.orders[index];
            d.scalar(r.opcode);
            d.scalar(r.count);
            d.scalar(r.second_count);
            d.scalar(r.offset);
            d.scalar(r.optional);
            d.scalar(r.tiebreak);
            d.scalar(r.weak);
            float_span(d, floats.array_variables, r.first, r.count);
            switch (r.opcode) {
            case FloatOrderOpcode::LexLess:
            case FloatOrderOpcode::LexLessEqual:
            case FloatOrderOpcode::Sort:
                float_span(d, floats.array_variables, r.second_first, r.second_count);
                break;
            case FloatOrderOpcode::ArgSort:
                integer_span(d, floats.array_integers, r.second_first, r.second_count);
                break;
            case FloatOrderOpcode::Minimum:
            case FloatOrderOpcode::Maximum:
                d.floating(r.result);
                break;
            case FloatOrderOpcode::ArgMinimum:
            case FloatOrderOpcode::ArgMaximum:
                d.integer(r.result);
                if (r.weak)
                    d.boolean(r.result_presence);
                break;
            case FloatOrderOpcode::Increasing:
            case FloatOrderOpcode::StrictIncreasing:
            case FloatOrderOpcode::Decreasing:
            case FloatOrderOpcode::StrictDecreasing:
                break;
            }
            if (r.optional)
                boolean_span(d, floats.array_presences, r.presence_first, r.count);
        }
    };

    /// Piecewise, conditional and neural records are raw forms that
    /// mandatory legalization removes.
    template <>
    struct RecordFamily<OperationKind::FloatPiecewise> : KeyedFamily, PublicView<PassView::FloatPiecewise> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& floats = *s.floats;
            auto& q = floats.piecewise_records[index];
            d.scalar(q.kind);
            d.scalar(q.count);
            d.floating(q.x);
            d.floating(q.y);
            const std::size_t width = q.kind == FloatPiecewiseKind::Continuous ? 2U : 4U;
            d.scalars(floats.piecewise_values.data() + q.first, width * q.count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::FloatConditional> : KeyedFamily, PublicView<PassView::FloatConditional> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& floats = *s.floats;
            auto& q = floats.conditional_records[index];
            d.scalar(q.kind);
            d.scalar(q.count);
            const bool literal =
                q.kind == FloatConditionalKind::Literal || q.kind == FloatConditionalKind::OptionalLiteral;
            const bool optional =
                q.kind == FloatConditionalKind::OptionalLiteral || q.kind == FloatConditionalKind::OptionalVariable;
            d.floating(q.result);
            if (optional)
                d.boolean(q.result_presence);
            else
                d.scalar(q.result_presence);
            for (std::uint32_t i = 0; i < q.count; i++) {
                d.boolean(floats.conditional_controls[q.control_first + i]);
                if (literal)
                    d.scalar(floats.conditional_literals[q.branch_first + i]);
                else
                    d.floating(floats.conditional_branches[q.branch_first + i]);
                if (q.kind == FloatConditionalKind::OptionalVariable)
                    d.boolean(floats.conditional_presences[q.presence_first + i]);
                else if (q.kind == FloatConditionalKind::OptionalLiteral)
                    d.scalar(floats.conditional_presences[q.presence_first + i]);
            }
        }
    };

    template <>
    struct RecordFamily<OperationKind::FloatNeural> : KeyedFamily, PublicView<PassView::FloatNeural> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& floats = *s.floats;
            auto& q = floats.neural_records[index];
            d.scalar(q.input_count);
            d.scalar(q.output_count);
            d.scalar(q.node_count);
            d.scalar(q.edge_count);
            d.scalar(q.node_offset);
            d.scalar(q.edge_offset);
            d.scalar(q.activation);
            const std::size_t variables = static_cast<std::size_t>(q.input_count) + q.output_count;
            float_span(d, floats.neural_variables, q.variable_first, variables);
            d.scalars(floats.neural_values.data() + q.value_first,
                      3U * static_cast<std::size_t>(q.node_count) + q.edge_count);
            d.scalars(floats.neural_ids.data() + q.id_first, variables + q.edge_count + q.node_count);
        }
    };
#endif

#ifdef GECODE_HAS_SET_VARS
    template <>
    struct RecordFamily<OperationKind::SetExpression> : OpaqueFamily, PublicView<PassView::SetExpression> {};

    template <>
    struct RecordFamily<OperationKind::SetBranch> : BranchFamily, PublicView<PassView::SetBranch> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& sets = *s.sets;
            auto& r = sets.branches[index];
            set_span(d, sets.branch_variables, r.first, r.count);
        }
    };

    template <>
    struct RecordFamily<OperationKind::Set> : KeyedFamily, PublicView<PassView::SetConstraint> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& sets = *s.sets;
            auto& r = sets.records[index];
            d.scalar(r.opcode);
            d.scalar(r.relation);
            d.scalar(r.mode);
            d.scalar(r.ipl);
            d.scalar(r.flags);
            d.scalar(r.literal);
            // The auxiliary of an Ite record is its condition.
            if (r.opcode == SetOpcode::Ite)
                d.boolean(r.auxiliary);
            else
                d.scalar(r.auxiliary);
            auto reification = [&]() {
                if ((r.flags & SetFlag::reified) && !r.literal)
                    d.boolean(r.control);
                else
                    d.scalar(r.control);
            };
            switch (r.opcode) {
            case SetOpcode::Relation:
            case SetOpcode::ConvexHull:
                d.set(r.left);
                d.set(r.right);
                reification();
                break;
            case SetOpcode::Member:
                d.integer(r.left);
                d.set(r.right);
                reification();
                break;
            case SetOpcode::Cardinality:
            case SetOpcode::Singleton:
            case SetOpcode::Minimum:
            case SetOpcode::Maximum:
            case SetOpcode::Mixed:
                d.set(r.left);
                d.integer(r.right);
                reification();
                break;
            case SetOpcode::Algebra:
            case SetOpcode::Ite:
                // Control is the result set.
                d.set(r.left);
                d.set(r.right);
                d.set(r.control);
                break;
            case SetOpcode::Weights:
                // Control addresses auxiliary values and weights.
                d.set(r.left);
                d.integer(r.right);
                d.scalars(sets.values.data() + r.control, r.auxiliary);
                d.scalars(sets.weights.data() + r.control, r.auxiliary);
                break;
            case SetOpcode::Domain:
                // Right addresses auxiliary ranges.
                d.set(r.left);
                d.scalars(sets.bounds.data() + r.right, 2U * static_cast<std::size_t>(r.auxiliary));
                reification();
                break;
            }
        }
    };

    template <>
    struct RecordFamily<OperationKind::SetGlobal> : EarlyFormFamily, PublicView<PassView::SetGlobal> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& globals = s.sets->globals;
            auto& r = globals.records[index];
            set_span(d, globals.sets, r.set_first, r.set_count);
            integer_span(d, globals.integers, r.int_first, r.int_count);
            if ((r.flags & SetGlobalFlag::reified) && !(r.flags & SetGlobalFlag::control_literal_value))
                d.boolean(r.control);
        }
    };

    template <>
    struct RecordFamily<OperationKind::SetArray> : KeyedFamily, PublicView<PassView::SetArray> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& sets = *s.sets;
            auto& r = sets.array_records[index];
            d.scalar(r.kind);
            d.scalar(r.op);
            d.scalar(r.ipl);
            d.scalar(r.flags);
            d.scalar(r.count);
            d.scalar(r.literal_count);
            d.scalar(r.presence_count);
            d.scalar(r.width);
            d.scalar(r.height);
            d.scalar(r.offset);
            d.scalar(r.offset2);
            d.scalar(r.b);
            set_span(d, sets.array_sets, r.first, r.count);
            boolean_span(d, sets.array_presences, r.presence_first, r.presence_count);
            for (std::uint32_t i = 0; i < r.literal_count; i++) {
                auto& literal = sets.array_literals[r.literal_first + i];
                d.scalar(literal.lub_ranges);
                d.scalars(sets.array_bounds.data() + literal.first, 2U * static_cast<std::size_t>(literal.lub_ranges));
            }
            // Selections address a universe of b ranges at a.
            if (r.kind == SetArrayKind::SelectVar || r.kind == SetArrayKind::SelectConst)
                d.scalars(sets.array_bounds.data() + r.a, 2U * static_cast<std::size_t>(r.b));
            else
                d.scalar(r.a);
            if (r.flags & SetArrayFlag::set_selector)
                d.set(r.selector);
            else if (r.flags & SetArrayFlag::int_selector)
                d.integer(r.selector);
            else
                d.scalar(r.selector);
            if (r.flags & SetArrayFlag::set_result)
                d.set(r.result);
            else
                d.scalar(r.result);
            if (r.flags & SetArrayFlag::row_selector)
                d.integer(r.selector2);
            else
                d.scalar(r.selector2);
        }
    };

    template <>
    struct RecordFamily<OperationKind::SetChannel> : KeyedFamily, PublicView<PassView::SetChannel> {
        template <class StoreT, class Describer>
        forceinline static void
        describe(StoreT& s, std::uint32_t index, Describer& d) {
            auto& sets = *s.sets;
            auto& r = sets.channel_records[index];
            d.scalar(r.kind);
            d.scalar(r.ipl);
            d.scalar(r.first_count);
            d.scalar(r.second_count);
            d.scalar(r.first_offset);
            d.scalar(r.second_offset);
            bool selector = false, result = false;
            switch (r.kind) {
            case SetChannelKind::BoolSet:
                boolean_span(d, sets.channel_bools, r.first, r.first_count);
                selector = true;
                break;
            case SetChannelKind::SetInverse:
                set_span(d, sets.channel_sets, r.first, r.first_count);
                break;
            case SetChannelKind::Sorted:
                integer_span(d, sets.channel_ints, r.first, r.first_count);
                selector = true;
                break;
            case SetChannelKind::IntSet:
                integer_span(d, sets.channel_ints, r.first, r.first_count);
                break;
            case SetChannelKind::Roots:
                d.scalar(r.sizing);
                [[fallthrough]];
            case SetChannelKind::Range:
                integer_span(d, sets.channel_ints, r.first, r.first_count);
                selector = result = true;
                break;
            }
            set_span(d, sets.channel_sets, r.second, r.second_count);
            if (selector)
                d.set(r.selector);
            else
                d.scalar(r.selector);
            if (result)
                d.set(r.result);
            else
                d.scalar(r.result);
        }
    };
#endif

    /**
     * Call \a f with the description of \a kind and return its result. This
     * is the one per-kind switch for operand roles: an unlisted kind triggers
     * -Wswitch and fails the assertion, and a listed kind without a
     * description does not compile. The switch and the descriptions are
     * inlined into each visitor, which keeps visitor state in registers as a
     * hand-written switch per visitor would.
     */
    template <class F>
    forceinline decltype(auto)
    with_family(OperationKind kind, F&& f) {
        using K = OperationKind;
        switch (kind) {
        case K::Linear:
            return std::forward<F>(f)(RecordFamily<K::Linear>{});
        case K::BoolLinear:
            return std::forward<F>(f)(RecordFamily<K::BoolLinear>{});
        case K::BoolRelation:
            return std::forward<F>(f)(RecordFamily<K::BoolRelation>{});
        case K::BoolExpression:
            return std::forward<F>(f)(RecordFamily<K::BoolExpression>{});
        case K::IntExpression:
            return std::forward<F>(f)(RecordFamily<K::IntExpression>{});
#ifdef GECODE_HAS_FLOAT_VARS
        case K::FloatExpression:
            return std::forward<F>(f)(RecordFamily<K::FloatExpression>{});
#endif
        case K::BoolConnective:
            return std::forward<F>(f)(RecordFamily<K::BoolConnective>{});
        case K::BoolAggregate:
            return std::forward<F>(f)(RecordFamily<K::BoolAggregate>{});
        case K::RawBoolClause:
            return std::forward<F>(f)(RecordFamily<K::RawBoolClause>{});
        case K::Distinct:
            return std::forward<F>(f)(RecordFamily<K::Distinct>{});
        case K::Clause:
            return std::forward<F>(f)(RecordFamily<K::Clause>{});
        case K::Reified:
            return std::forward<F>(f)(RecordFamily<K::Reified>{});
        case K::Bool2Int:
            return std::forward<F>(f)(RecordFamily<K::Bool2Int>{});
        case K::Channel:
            return std::forward<F>(f)(RecordFamily<K::Channel>{});
        case K::ArrayChannel:
            return std::forward<F>(f)(RecordFamily<K::ArrayChannel>{});
        case K::Regular:
            return std::forward<F>(f)(RecordFamily<K::Regular>{});
        case K::RegularNfa:
            return std::forward<F>(f)(RecordFamily<K::RegularNfa>{});
        case K::RawCostRegular:
            return std::forward<F>(f)(RecordFamily<K::RawCostRegular>{});
        case K::CostRegular:
            return std::forward<F>(f)(RecordFamily<K::CostRegular>{});
        case K::Extensional:
            return std::forward<F>(f)(RecordFamily<K::Extensional>{});
        case K::IntBranch:
            return std::forward<F>(f)(RecordFamily<K::IntBranch>{});
        case K::BoolBranch:
            return std::forward<F>(f)(RecordFamily<K::BoolBranch>{});
        case K::Element:
            return std::forward<F>(f)(RecordFamily<K::Element>{});
        case K::Element2D:
            return std::forward<F>(f)(RecordFamily<K::Element2D>{});
        case K::Table:
            return std::forward<F>(f)(RecordFamily<K::Table>{});
        case K::IntArithmetic:
            return std::forward<F>(f)(RecordFamily<K::IntArithmetic>{});
        case K::IntIte:
            return std::forward<F>(f)(RecordFamily<K::IntIte>{});
        case K::IntFactor:
            return std::forward<F>(f)(RecordFamily<K::IntFactor>{});
        case K::Extrema:
            return std::forward<F>(f)(RecordFamily<K::Extrema>{});
        case K::Distance:
            return std::forward<F>(f)(RecordFamily<K::Distance>{});
        case K::IntGlobal:
            return std::forward<F>(f)(RecordFamily<K::IntGlobal>{});
        case K::CountGlobal:
            return std::forward<F>(f)(RecordFamily<K::CountGlobal>{});
        case K::NetworkFlow:
            return std::forward<F>(f)(RecordFamily<K::NetworkFlow>{});
        case K::Reachability:
            return std::forward<F>(f)(RecordFamily<K::Reachability>{});
        case K::Tree:
            return std::forward<F>(f)(RecordFamily<K::Tree>{});
        case K::WeightedTree:
            return std::forward<F>(f)(RecordFamily<K::WeightedTree>{});
        case K::Path:
            return std::forward<F>(f)(RecordFamily<K::Path>{});
        case K::Steiner:
            return std::forward<F>(f)(RecordFamily<K::Steiner>{});
        case K::Packing:
            return std::forward<F>(f)(RecordFamily<K::Packing>{});
        case K::PackingAssign:
            return std::forward<F>(f)(RecordFamily<K::PackingAssign>{});
        case K::OpenIntList:
            return std::forward<F>(f)(RecordFamily<K::OpenIntList>{});
        case K::ArrayUpdate:
            return std::forward<F>(f)(RecordFamily<K::ArrayUpdate>{});
        case K::UnaryScheduling:
            return std::forward<F>(f)(RecordFamily<K::UnaryScheduling>{});
        case K::CumulativeScheduling:
            return std::forward<F>(f)(RecordFamily<K::CumulativeScheduling>{});
        case K::SpanScheduling:
            return std::forward<F>(f)(RecordFamily<K::SpanScheduling>{});
        case K::Order:
            return std::forward<F>(f)(RecordFamily<K::Order>{});
        case K::Symmetry:
            return std::forward<F>(f)(RecordFamily<K::Symmetry>{});
        case K::CustomPropagator:
            return std::forward<F>(f)(RecordFamily<K::CustomPropagator>{});
        case K::CustomBrancher:
            return std::forward<F>(f)(RecordFamily<K::CustomBrancher>{});
        case K::BranchObject:
            return std::forward<F>(f)(RecordFamily<K::BranchObject>{});
        case K::Trace:
            return std::forward<F>(f)(RecordFamily<K::Trace>{});
#ifdef GECODE_HAS_FLOAT_VARS
        case K::FloatRelation:
            return std::forward<F>(f)(RecordFamily<K::FloatRelation>{});
        case K::FloatLinear:
            return std::forward<F>(f)(RecordFamily<K::FloatLinear>{});
        case K::FloatArithmetic:
            return std::forward<F>(f)(RecordFamily<K::FloatArithmetic>{});
        case K::FloatArray:
            return std::forward<F>(f)(RecordFamily<K::FloatArray>{});
        case K::FloatOrder:
            return std::forward<F>(f)(RecordFamily<K::FloatOrder>{});
        case K::FloatPiecewise:
            return std::forward<F>(f)(RecordFamily<K::FloatPiecewise>{});
        case K::FloatConditional:
            return std::forward<F>(f)(RecordFamily<K::FloatConditional>{});
        case K::FloatNeural:
            return std::forward<F>(f)(RecordFamily<K::FloatNeural>{});
        case K::FloatChannel:
            return std::forward<F>(f)(RecordFamily<K::FloatChannel>{});
        case K::FloatBranch:
            return std::forward<F>(f)(RecordFamily<K::FloatBranch>{});
#endif
#ifdef GECODE_HAS_SET_VARS
        case K::Set:
            return std::forward<F>(f)(RecordFamily<K::Set>{});
        case K::SetGlobal:
            return std::forward<F>(f)(RecordFamily<K::SetGlobal>{});
        case K::SetArray:
            return std::forward<F>(f)(RecordFamily<K::SetArray>{});
        case K::SetChannel:
            return std::forward<F>(f)(RecordFamily<K::SetChannel>{});
        case K::SetBranch:
            return std::forward<F>(f)(RecordFamily<K::SetBranch>{});
        case K::SetExpression:
            return std::forward<F>(f)(RecordFamily<K::SetExpression>{});
#endif
        case K::End:
            break;
        }
        GECODE_NEVER;
        // Unreachable; the call only gives the deduced return type a value.
        return std::forward<F>(f)(RecordFamily<K::Linear>{});
    }

    inline OperandScope
    operand_scope(OperationKind kind) {
        return with_family(kind, [](auto family) { return decltype(family)::scope; });
    }
    inline bool
    keyed(OperationKind kind) {
        return with_family(kind, [](auto family) { return decltype(family)::keyed; });
    }
    inline bool
    replayable(OperationKind kind) {
        return with_family(kind, [](auto family) { return decltype(family)::replayable; });
    }
    /// Return the public pass view of \a kind.
    inline PassView
    pass_view(OperationKind kind) {
        return with_family(kind, [](auto family) { return decltype(family)::view; });
    }

    /// Call that describes one record with the description it receives.
    template <class StoreT, class Describer>
    struct RecordDescription {
        StoreT& s;
        std::uint32_t index;
        Describer& d;
        template <class Family>
        forceinline void
        operator()(Family) const {
            Family::describe(s, index, d);
        }
    };

    /// Describe the record of \a op in \a s to \a d.
    template <class StoreT, class Describer>
    forceinline void
    describe(StoreT& s, Operation op, Describer& d) {
        with_family(op.kind, RecordDescription<StoreT, Describer>{s, op.index, d});
    }

    /// Describer that passes each operand, without its bias, to the sink of
    /// its role and ignores scalars.
    template <class Int, class Bool, class Set, class Float>
    class OperandVisitor {
        Int& integers;
        Bool& booleans;
        Set& sets;
        Float& floats;

    public:
        OperandVisitor(Int& i, Bool& b, Set& s, Float& f) : integers(i), booleans(b), sets(s), floats(f) {}
        template <class T>
        forceinline void
        scalar(const T&) {}
        template <class T>
        forceinline void
        scalars(const T*, std::size_t) {}
        template <class F>
        forceinline void
        integer(const F& field, std::uint32_t bias = 0) {
            integers(operand_index(field) - bias);
        }
        template <class F>
        forceinline void
        boolean(const F& field, std::uint32_t bias = 0) {
            booleans(operand_index(field) - bias);
        }
        template <class F>
        forceinline void
        set(const F& field, std::uint32_t bias = 0) {
            sets(operand_index(field) - bias);
        }
        template <class F>
        forceinline void
        floating(const F& field, std::uint32_t bias = 0) {
            floats(operand_index(field) - bias);
        }
    };

    /// Pass every operand of \a op to the sink of its role.
    template <class Int, class Bool, class Set, class Float>
    void
    for_each_operand(const Store& s, Operation op, Int integer, Bool boolean, Set set, Float floating) {
        OperandVisitor<Int, Bool, Set, Float> visitor(integer, boolean, set, floating);
        describe(s, op, visitor);
    }

    /// Describer that rewrites each operand field as map(field-bias)+bias.
    template <class Int, class Bool, class Set, class Float>
    class OperandRemapper {
        Int& integers;
        Bool& booleans;
        Set& sets;
        Float& floats;
        template <class F, class Map>
        forceinline static void
        rewrite(F& field, std::uint32_t bias, Map& map) {
            field = static_cast<F>(map(operand_index(field) - bias) + bias);
        }

    public:
        OperandRemapper(Int& i, Bool& b, Set& s, Float& f) : integers(i), booleans(b), sets(s), floats(f) {}
        template <class T>
        forceinline void
        scalar(const T&) {}
        template <class T>
        forceinline void
        scalars(const T*, std::size_t) {}
        template <class F>
        forceinline void
        integer(F& field, std::uint32_t bias = 0) {
            rewrite(field, bias, integers);
        }
        template <class F>
        forceinline void
        boolean(F& field, std::uint32_t bias = 0) {
            rewrite(field, bias, booleans);
        }
        template <class F>
        forceinline void
        set(F& field, std::uint32_t bias = 0) {
            rewrite(field, bias, sets);
        }
        template <class F>
        forceinline void
        floating(F& field, std::uint32_t bias = 0) {
            rewrite(field, bias, floats);
        }
    };

    /**
     * Rewrite the operands of \a op in \a s through the maps of their roles.
     * Every operand span must belong to \a op alone.
     */
    template <class Int, class Bool, class Set, class Float>
    void
    remap_operands(Store& s, Operation op, Int integer, Bool boolean, Set set, Float floating) {
        OperandRemapper<Int, Bool, Set, Float> remapper(integer, boolean, set, floating);
        describe(s, op, remapper);
    }

    /**
     * Describer that passes the description as 64-bit words to \a put.
     * Operand words are (role<<32)|number(role,index); float constants are
     * written as bit patterns, so differing constants never compare equal.
     */
    template <class Put, class Number>
    class KeyWriter {
        Put& put;
        Number& number;
        template <class F>
        forceinline void
        operand(OperandRole role, const F& field, std::uint32_t bias) {
            put((static_cast<std::uint64_t>(role) << 32) |
                static_cast<std::uint64_t>(number(role, operand_index(field) - bias)));
        }

    public:
        KeyWriter(Put& p, Number& n) : put(p), number(n) {}
        template <class T>
        forceinline void
        scalar(const T& value) {
            if constexpr (std::is_enum_v<T>)
                put(static_cast<std::uint64_t>(static_cast<std::underlying_type_t<T>>(value)));
            else
                put(static_cast<std::uint64_t>(value));
        }
        forceinline void
        scalar(double value) {
            std::uint64_t bits;
            static_assert(sizeof(bits) == sizeof(value), "doubles must have 64 bits");
            std::memcpy(&bits, &value, sizeof(bits));
            put(bits);
        }
#ifdef GECODE_HAS_FLOAT_VARS
        forceinline void
        scalar(const FloatVal& value) {
            scalar(value.min());
            scalar(value.max());
        }
#endif
        template <class T>
        forceinline void
        scalars(const T* first, std::size_t count) {
            for (std::size_t i = 0; i < count; i++)
                scalar(first[i]);
        }
        template <class F>
        forceinline void
        integer(const F& field, std::uint32_t bias = 0) {
            operand(OperandRole::Integer, field, bias);
        }
        template <class F>
        forceinline void
        boolean(const F& field, std::uint32_t bias = 0) {
            operand(OperandRole::Boolean, field, bias);
        }
        template <class F>
        forceinline void
        set(const F& field, std::uint32_t bias = 0) {
            operand(OperandRole::Set, field, bias);
        }
        template <class F>
        forceinline void
        floating(const F& field, std::uint32_t bias = 0) {
            operand(OperandRole::Float, field, bias);
        }
    };

    /// Words of a CSE key.
    using KeyWords = Support::DynamicStack<std::uint64_t, Heap>;

    /// Numbers operands by their store indexes.
    struct StoreIndex {
        std::uint32_t
        operator()(OperandRole, std::uint32_t variable) const {
            return variable;
        }
    };

    /// Return the hash of the CSE key of \a op, seeded by its kind.
    inline std::size_t
    key_hash(const Store& s, Operation op) {
        std::size_t hash = static_cast<unsigned char>(op.kind) + 1;
        auto mix = [&](std::uint64_t word) { hash = mix_hash(hash, static_cast<std::size_t>(word)); };
        StoreIndex index;
        KeyWriter<decltype(mix), StoreIndex> writer(mix, index);
        describe(s, op, writer);
        return hash;
    }

    /// Replace \a key by the CSE key of \a op.
    inline void
    write_key(const Store& s, Operation op, KeyWords& key) {
        while (!key.empty())
            (void)key.pop();
        auto put = [&](std::uint64_t word) { key.push(word); };
        StoreIndex index;
        KeyWriter<decltype(put), StoreIndex> writer(put, index);
        describe(s, op, writer);
    }

    /// Whether the CSE key of \a op equals \a key; the key of \a op is
    /// matched word by word rather than written.
    inline bool
    has_key(const Store& s, Operation op, const KeyWords& key) {
        int position = 0;
        bool equal = true;
        auto match = [&](std::uint64_t word) {
            equal = equal && position < key.entries() && key[position] == word;
            ++position;
        };
        StoreIndex index;
        KeyWriter<decltype(match), StoreIndex> matcher(match, index);
        describe(s, op, matcher);
        return equal && position == key.entries();
    }

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
