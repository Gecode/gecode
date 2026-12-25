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
#include <gecode/model/lowering-internal.hpp>

#include <algorithm>
#include <memory>
#include <utility>

namespace Gecode::ModelDetail {

    namespace {

        /// The Boolean reifying a reified float relation or linear record.
        BoolVar
        float_control(Home home, const FloatReification& r, const BoolVarArray& booleans) {
            switch (r.form) {
            case FloatControl::Variable:
                return booleans[r.control];
            case FloatControl::True:
                return BoolVar(home, 1, 1);
            default:
                return BoolVar(home, 0, 0);
            }
        }

    } // namespace

    void
    lower_float_channel(Lowering& lowering, std::uint32_t index) {
        const IntFloatChannelRecord& r = lowering.store.floats->int_float_channels[index];
        Gecode::channel(lowering.home, lowering.ints[r.integer], lowering.floats[r.floating]);
    }

    void
    lower_float_relation(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const FloatVarArray& floats = lowering.floats;
        const FloatRelationRecord& r = lowering.store.floats->relations[index];
        if (r.reification.form == FloatControl::None) {
            if (r.constant_right)
                rel(home, floats[r.left], r.relation, r.constant);
            else
                rel(home, floats[r.left], r.relation, floats[r.right]);
            return;
        }
        const Reify reify(float_control(home, r.reification, lowering.bools), r.reification.mode);
        if (r.constant_right)
            rel(home, floats[r.left], r.relation, r.constant, reify);
        else
            rel(home, floats[r.left], r.relation, floats[r.right], reify);
    }

    void
    lower_float_linear(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const FloatModule& f = *lowering.store.floats;
        const FloatLinearRecord& r = f.linears[index];
        const bool reified = r.reification.form != FloatControl::None;
        const BoolVar control = reified ? float_control(home, r.reification, lowering.bools) : BoolVar();
        FloatValArgs a(static_cast<int>(r.count));
        FloatVarArgs x(static_cast<int>(r.count));
        for (std::uint32_t i = 0; i < r.count; i++) {
            const FloatTerm& t = f.terms[r.first + i];
            a[static_cast<int>(i)] = t.coefficient;
            x[static_cast<int>(i)] = lowering.floats[t.variable];
        }
        if (reified)
            linear(home, a, x, r.relation, r.constant, Reify(control, r.reification.mode));
        else
            linear(home, a, x, r.relation, r.constant);
    }

    void
    lower_float_arithmetic(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const FloatVarArray& floats = lowering.floats;
        const FloatArithmeticRecord& r = lowering.store.floats->arithmetic[index];
        const FloatVar x = floats[r.x], result = floats[r.result];
        switch (r.opcode) {
        case FloatArithmeticOpcode::Plus: {
            FloatValArgs a(3);
            FloatVarArgs terms(3);
            a[0] = 1.0;
            a[1] = 1.0;
            a[2] = -1.0;
            terms[0] = x;
            terms[1] = floats[r.y];
            terms[2] = result;
            linear(home, a, terms, FRT_EQ, 0.0);
            break;
        }
        case FloatArithmeticOpcode::Times:
            Gecode::mult(home, x, floats[r.y], result);
            break;
        case FloatArithmeticOpcode::Div:
            Gecode::div(home, x, floats[r.y], result);
            break;
        case FloatArithmeticOpcode::Min:
            Gecode::min(home, x, floats[r.y], result);
            break;
        case FloatArithmeticOpcode::Max:
            Gecode::max(home, x, floats[r.y], result);
            break;
        case FloatArithmeticOpcode::Abs:
            Gecode::abs(home, x, result);
            break;
        case FloatArithmeticOpcode::Sqr:
            Gecode::sqr(home, x, result);
            break;
        case FloatArithmeticOpcode::Sqrt:
            Gecode::sqrt(home, x, result);
            break;
        case FloatArithmeticOpcode::Pow:
            Gecode::pow(home, x, r.exponent, result);
            break;
        case FloatArithmeticOpcode::NRoot:
            Gecode::nroot(home, x, r.exponent, result);
            break;
        case FloatArithmeticOpcode::Ite:
            Gecode::ite(home, lowering.bools[r.condition], x, floats[r.y], result);
            break;
#ifdef GECODE_HAS_MPFR
        case FloatArithmeticOpcode::Exp:
            Gecode::exp(home, x, result);
            break;
        case FloatArithmeticOpcode::Ln:
            Gecode::log(home, x, result);
            break;
        case FloatArithmeticOpcode::Log:
            Gecode::log(home, r.base, x, result);
            break;
        case FloatArithmeticOpcode::PowBase:
            Gecode::pow(home, r.base, x, result);
            break;
        case FloatArithmeticOpcode::ASin:
            Gecode::asin(home, x, result);
            break;
        case FloatArithmeticOpcode::Sin:
            Gecode::sin(home, x, result);
            break;
        case FloatArithmeticOpcode::ACos:
            Gecode::acos(home, x, result);
            break;
        case FloatArithmeticOpcode::Cos:
            Gecode::cos(home, x, result);
            break;
        case FloatArithmeticOpcode::ATan:
            Gecode::atan(home, x, result);
            break;
        case FloatArithmeticOpcode::Tan:
            Gecode::tan(home, x, result);
            break;
#endif
        }
    }

    void
    lower_float_array(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const FloatVarArray& floats = lowering.floats;
        const FloatModule& f = *lowering.store.floats;
        const FloatArrayRecord& r = f.arrays[index];
        BoolVarArgs active(static_cast<int>(r.count));
        for (int i = 0; i < active.size(); i++) {
            const std::uint32_t entry = r.first + static_cast<std::uint32_t>(i);
            active[i] = BoolVar(home, 0, 1);
            BoolVar equal(home, 0, 1);
            if (has_constants(r.opcode))
                rel(home, floats[r.result], FRT_EQ, f.array_constants[entry], Reify(equal, RM_EQV));
            else
                rel(home, floats[r.result], FRT_EQ, floats[f.array_variables[entry]], Reify(equal, RM_EQV));
            const bool optional = has_presences(r.opcode);
            const BoolVar present =
                optional ? lowering.bools[f.array_presences[r.presence_first + static_cast<std::uint32_t>(i)]]
                         : BoolVar();
            if (has_selector(r.opcode)) {
                BoolVar selected(home, 0, 1);
                rel(home, lowering.ints[r.selector], IRT_EQ, r.offset + i, Reify(selected, RM_EQV));
                if (optional)
                    rel(home, BOT_AND, BoolVarArgs({selected, equal, present}), active[i]);
                else
                    rel(home, BOT_AND, BoolVarArgs({selected, equal}), active[i]);
            } else if (optional) {
                rel(home, BOT_AND, BoolVarArgs({equal, present}), active[i]);
            } else {
                active[i] = equal;
            }
        }
        rel(home, BOT_OR, active, 1);
    }

    namespace {

        /**
         * Post that \a value equals the entry of \a x at \a index minus
         * \a offset, among the \a present entries when given, and that an
         * entry is selected: always, or exactly when \a required is given.
         */
        void
        post_float_select(Space& home, const FloatVarArgs& x, IntVar index, int offset, FloatVar value,
                          const BoolVarArgs* present, const BoolVar* required) {
            BoolVarArgs active(x.size());
            for (int i = 0; i < x.size(); i++) {
                BoolVar picked(home, 0, 1), equal(home, 0, 1);
                rel(home, index, IRT_EQ, offset + i, Reify(picked, RM_EQV));
                rel(home, value, FRT_EQ, x[i], Reify(equal, RM_EQV));
                active[i] = BoolVar(home, 0, 1);
                if (present)
                    rel(home, BOT_AND, BoolVarArgs({picked, equal, (*present)[i]}), active[i]);
                else
                    rel(home, picked, BOT_AND, equal, active[i]);
            }
            if (required)
                rel(home, BOT_OR, active, *required);
            else
                rel(home, BOT_OR, active, 1);
        }

        /// Return the hull of the bounds of the nonempty \a x.
        FloatVal
        bounds_hull(const FloatVarArgs& x) {
            FloatNum lo = x[0].min(), hi = x[0].max();
            for (int i = 1; i < x.size(); i++) {
                lo = std::min(lo, x[i].min());
                hi = std::max(hi, x[i].max());
            }
            return {lo, hi};
        }

        /// Return a new float variable spanning the bounds of \a x.
        FloatVar
        float_hull(Space& home, const FloatVarArgs& x) {
            const FloatVal hull = bounds_hull(x);
            return FloatVar(home, hull.min(), hull.max());
        }

        /// Post lexicographic order record \a r of \a a against its second
        /// variables.
        void
        post_float_lex(Lowering& lowering, const FloatOrderRecord& r, const FloatVarArgs& a) {
            const FloatModule& f = *lowering.store.floats;
            FloatVarArgs b(static_cast<int>(r.second_count));
            for (int i = 0; i < b.size(); i++)
                b[i] = lowering.floats[f.array_variables[r.second_first + static_cast<std::uint32_t>(i)]];
            post_lex(lowering.home, a, b,
                     r.opcode == FloatOrderOpcode::LexLess ? LexOrder::Strict : LexOrder::NonStrict, FRT_LT, FRT_EQ,
                     IPL_DEF);
        }

        /**
         * Post monotone order record \a r over \a a. An optional record
         * carries the last present value forward and compares each present
         * value with it.
         */
        void
        post_float_monotone(Space& home, const FloatOrderRecord& r, const FloatVarArgs& a, const BoolVarArgs& present) {
            const bool up = r.opcode == FloatOrderOpcode::Increasing || r.opcode == FloatOrderOpcode::StrictIncreasing;
            const bool strict =
                r.opcode == FloatOrderOpcode::StrictIncreasing || r.opcode == FloatOrderOpcode::StrictDecreasing;
            const FloatRelType t = up ? (strict ? FRT_LT : FRT_LQ) : (strict ? FRT_GR : FRT_GQ);
            if (!r.optional) {
                for (int i = 1; i < a.size(); i++)
                    rel(home, a[i - 1], t, a[i]);
                return;
            }
            if (!a.size())
                return;
            const FloatVal hull = bounds_hull(a);
            const FloatNum lo = hull.min(), hi = hull.max();
            FloatVarArgs carried(a.size());
            BoolVarArgs seen(a.size());
            for (int i = 0; i < a.size(); i++) {
                carried[i] = FloatVar(home, lo, hi);
                seen[i] = BoolVar(home, 0, 1);
                BoolVar absent(home, 0, 1);
                rel(home, present[i], IRT_EQ, 0, Reify(absent, RM_EQV));
                rel(home, carried[i], FRT_EQ, a[i], Reify(present[i], RM_IMP));
                if (i) {
                    rel(home, carried[i], FRT_EQ, carried[i - 1], Reify(absent, RM_IMP));
                    rel(home, BOT_OR, BoolVarArgs({seen[i - 1], present[i]}), seen[i]);
                    BoolVar compare(home, 0, 1);
                    rel(home, seen[i - 1], BOT_AND, present[i], compare);
                    rel(home, carried[i - 1], t, a[i], Reify(compare, RM_IMP));
                } else {
                    rel(home, carried[i], FRT_EQ, lo, Reify(absent, RM_IMP));
                    rel(home, seen[i], IRT_EQ, present[i]);
                }
            }
        }

        /**
         * Post sorting record \a r of \a a: Sort into its second variables,
         * ArgSort into the permutation of its second integers, which breaks
         * ties by position.
         */
        void
        post_float_sort(Lowering& lowering, const FloatOrderRecord& r, const FloatVarArgs& a) {
            Space& home = lowering.home;
            const FloatModule& f = *lowering.store.floats;
            const int offset = r.offset;
            IntVarArgs permutation(static_cast<int>(r.count));
            if (r.opcode == FloatOrderOpcode::ArgSort) {
                for (std::uint32_t i = 0; i < r.count; i++)
                    permutation[static_cast<int>(i)] = lowering.ints[f.array_integers[r.second_first + i]];
                // Aliasing can repeat a permutation variable, so the record fails.
                if (same(permutation)) {
                    home.fail();
                    return;
                }
            } else {
                for (int i = 0; i < permutation.size(); i++)
                    permutation[i] = IntVar(home, offset, offset + permutation.size() - 1);
            }
            if (permutation.size()) {
                dom(home, permutation, offset, offset + permutation.size() - 1);
                distinct(home, permutation);
            }
            FloatVarArgs sorted_values(static_cast<int>(r.count));
            for (int i = 0; i < sorted_values.size(); i++) {
                if (r.opcode == FloatOrderOpcode::Sort)
                    sorted_values[i] =
                        lowering.floats[f.array_variables[r.second_first + static_cast<std::uint32_t>(i)]];
                else
                    sorted_values[i] = float_hull(home, a);
                post_float_select(home, a, permutation[i], offset, sorted_values[i], nullptr, nullptr);
            }
            for (int i = 1; i < sorted_values.size(); i++) {
                rel(home, sorted_values[i - 1], FRT_LQ, sorted_values[i]);
                BoolVar equal(home, 0, 1);
                rel(home, sorted_values[i - 1], FRT_EQ, sorted_values[i], Reify(equal, RM_EQV));
                rel(home, permutation[i - 1], IRT_LT, permutation[i], Reify(equal, RM_IMP));
            }
        }

        /// Post minimum or maximum record \a r of the present values of \a a.
        void
        post_float_extremum(Lowering& lowering, const FloatOrderRecord& r, const FloatVarArgs& a,
                            const BoolVarArgs& present) {
            Space& home = lowering.home;
            FloatVar result = lowering.floats[r.result];
            if (!r.optional) {
                if (r.opcode == FloatOrderOpcode::Minimum)
                    Gecode::min(home, a, result);
                else
                    Gecode::max(home, a, result);
                return;
            }
            BoolVarArgs matches(a.size());
            const FloatRelType weak = r.opcode == FloatOrderOpcode::Minimum ? FRT_LQ : FRT_GQ;
            for (int i = 0; i < a.size(); i++) {
                rel(home, result, weak, a[i], Reify(present[i], RM_IMP));
                BoolVar equal(home, 0, 1);
                rel(home, result, FRT_EQ, a[i], Reify(equal, RM_EQV));
                matches[i] = BoolVar(home, 0, 1);
                rel(home, present[i], BOT_AND, equal, matches[i]);
            }
            rel(home, BOT_OR, matches, 1);
        }

        /**
         * Post argument minimum or maximum record \a r of \a a into its
         * integer result. A weak optional record has a result presence, which
         * holds when some value is present; otherwise an empty selection
         * takes the first position.
         */
        void
        post_float_arg_extremum(Lowering& lowering, const FloatOrderRecord& r, const FloatVarArgs& a,
                                const BoolVarArgs& present) {
            Space& home = lowering.home;
            const int offset = r.offset;
            IntVar index = lowering.ints[r.result];
            if (!r.count) {
                rel(home, lowering.bools[r.result_presence], IRT_EQ, 0);
                return;
            }
            // With a weak result, the index of an absent result is free.
            if (!r.weak)
                dom(home, index, offset, offset + static_cast<int>(r.count) - 1);
            FloatVar selected = float_hull(home, a);
            if (r.optional) {
                BoolVar some(home, 0, 1);
                rel(home, BOT_OR, present, some);
                if (r.weak) {
                    rel(home, lowering.bools[r.result_presence], IRT_EQ, some);
                } else {
                    BoolVar absent(home, 0, 1);
                    rel(home, some, IRT_EQ, 0, Reify(absent, RM_EQV));
                    rel(home, index, IRT_EQ, offset, Reify(absent, RM_IMP));
                }
                post_float_select(home, a, index, offset, selected, &present, &some);
            } else {
                post_float_select(home, a, index, offset, selected, nullptr, nullptr);
            }
            const FloatRelType weak = r.opcode == FloatOrderOpcode::ArgMinimum ? FRT_LQ : FRT_GQ,
                               strict = r.opcode == FloatOrderOpcode::ArgMinimum ? FRT_LT : FRT_GR;
            for (int i = 0; i < a.size(); i++) {
                if (r.optional)
                    rel(home, selected, weak, a[i], Reify(present[i], RM_IMP));
                else
                    rel(home, selected, weak, a[i]);
                if (r.tiebreak) {
                    BoolVar earlier(home, 0, 1);
                    rel(home, index, IRT_GR, offset + i, Reify(earlier, RM_EQV));
                    if (r.optional) {
                        BoolVar active(home, 0, 1);
                        rel(home, present[i], BOT_AND, earlier, active);
                        rel(home, selected, strict, a[i], Reify(active, RM_IMP));
                    } else {
                        rel(home, selected, strict, a[i], Reify(earlier, RM_IMP));
                    }
                }
            }
        }

    } // namespace

    void
    lower_float_order(Lowering& lowering, std::uint32_t index) {
        const FloatModule& f = *lowering.store.floats;
        const FloatOrderRecord& r = f.orders[index];
        FloatVarArgs a(static_cast<int>(r.count));
        for (std::uint32_t i = 0; i < r.count; i++)
            a[static_cast<int>(i)] = lowering.floats[f.array_variables[r.first + i]];
        BoolVarArgs present;
        if (r.optional) {
            present = BoolVarArgs(static_cast<int>(r.count));
            for (std::uint32_t i = 0; i < r.count; i++)
                present[static_cast<int>(i)] = lowering.bools[f.array_presences[r.presence_first + i]];
        }
        switch (r.opcode) {
        case FloatOrderOpcode::LexLess:
        case FloatOrderOpcode::LexLessEqual:
            post_float_lex(lowering, r, a);
            break;
        case FloatOrderOpcode::Increasing:
        case FloatOrderOpcode::StrictIncreasing:
        case FloatOrderOpcode::Decreasing:
        case FloatOrderOpcode::StrictDecreasing:
            post_float_monotone(lowering.home, r, a, present);
            break;
        case FloatOrderOpcode::Sort:
        case FloatOrderOpcode::ArgSort:
            post_float_sort(lowering, r, a);
            break;
        case FloatOrderOpcode::Minimum:
        case FloatOrderOpcode::Maximum:
            post_float_extremum(lowering, r, a, present);
            break;
        case FloatOrderOpcode::ArgMinimum:
        case FloatOrderOpcode::ArgMaximum:
            post_float_arg_extremum(lowering, r, a, present);
            break;
        }
    }

    void
    lower_float_branch(Lowering& lowering, std::uint32_t index) {
        const FloatModule& f = *lowering.store.floats;
        const FloatBranchRecord& record = f.branches[index];
        FloatVarArgs variables(static_cast<int>(record.count));
        for (int i = 0; i < variables.size(); i++)
            variables[i] = lowering.floats[f.branch_variables[record.first + i]];
        const BranchFunctions<FloatVar>& functions = lowered_branch_functions<FloatVar>(lowering.store, index);
        BranchStateCursor states(lowering.store.branch_states.get(), record.state_index, lowering.random);
        // The variable selectors come before the value selector.
        const TieBreak<FloatVarBranch> vars =
            decode_var_branch<FloatVarBranch>(record.variable_selections, record.variable_count, states, functions);
        if (is_assignment(record.value_selection)) {
            assert(!record.completion);
            const FloatAssign values =
                decode_value_selector<FloatAssign>(static_cast<FloatAssign::Select>(value_code(record.value_selection)),
                                                   float_value_state(record.value_selection), states, functions);
            assign(lowering.home, variables, vars, values, functions.filter, functions.print);
            return;
        }
        const FloatValBranch vals =
            decode_value_selector<FloatValBranch>(static_cast<FloatValBranch::Select>(record.value_selection),
                                                  float_value_state(record.value_selection), states, functions);
        if (record.completion)
            add_completion(lowering.home, variables, vars, vals);
        else
            branch(lowering.home, variables, vars, vals, functions.filter, functions.print);
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
