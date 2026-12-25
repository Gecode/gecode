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
#include <algorithm>
#include <gecode/model/lowering-internal.hpp>

#include <cstdlib>
#include <functional>
#include <limits>
#include <optional>
#include <type_traits>
#include <utility>

namespace Gecode::ModelDetail {

    namespace {

        /**
         * Post linear \a record, reified by \a reify if given, over the
         * Booleans that the bool2int \a views give its terms, and return
         * whether it did. This needs a view for every term, or for all but
         * one term of coefficient 1 or -1 that becomes the right side,
         * which must be zero. The coefficient
         * magnitudes and the right side must also sum to less than the
         * integer limit, so that the Boolean linear cannot overflow.
         */
        bool
        post_boolean_view_linear(Lowering& lowering, const LinearRecord& record, const Pool<Bool2IntView>& views,
                                 const std::optional<Reify>& reify) {
            const CompiledStore& s = lowering.store;
            if (record.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded("ModelSpace: linear has too many arguments");
            std::uint32_t integer_term = record.count;
            Pool<std::uint32_t> boolean_views(record.count);
            for (std::uint32_t i = 0; i < record.count; i++) {
                const auto variable = s.linear_terms[record.first + i].variable;
                const auto* const view = std::ranges::lower_bound(views, variable, {}, &Bool2IntView::integer);
                if (view == views.end() || view->integer != variable) {
                    if (integer_term != record.count) {
                        integer_term = record.count + 1;
                        break;
                    }
                    integer_term = i;
                    continue;
                }
                boolean_views[i] = view->boolean;
            }
            const bool all_boolean = integer_term == record.count;
            const int integer_coefficient =
                integer_term < record.count ? s.linear_terms[record.first + integer_term].coefficient : 0;
            bool boolean_with_right = integer_term < record.count && record.right == 0 &&
                                      (integer_coefficient == -1 || integer_coefficient == 1);
            // Negating the Boolean coefficients must not overflow.
            if (boolean_with_right && integer_coefficient == 1)
                for (std::uint32_t i = 0; i < record.count; i++)
                    if (i != integer_term &&
                        s.linear_terms[record.first + i].coefficient == std::numeric_limits<int>::min()) {
                        boolean_with_right = false;
                        break;
                    }
            if (!all_boolean && !boolean_with_right)
                return false;
            // The Boolean linear checks its bounds with the right side, so
            // near the limits post the integer linear instead.
            long long int bound = 1;
            for (std::uint32_t i = 0; i < record.count; i++)
                if (i != integer_term)
                    bound += std::abs(static_cast<long long int>(s.linear_terms[record.first + i].coefficient));
            if (boolean_with_right) {
                const IntVar& right = lowering.ints[s.linear_terms[record.first + integer_term].variable];
                bound += std::max(-static_cast<long long int>(right.min()), static_cast<long long int>(right.max()));
            } else {
                bound += std::abs(static_cast<long long int>(record.right));
            }
            if (bound > Int::Limits::max)
                return false;
            const int count = static_cast<int>(record.count - (boolean_with_right ? 1U : 0U));
            IntArgs coefficients(count);
            BoolVarArgs variables(count);
            int q = 0;
            const int sign = boolean_with_right ? -integer_coefficient : 1;
            for (std::uint32_t i = 0; i < record.count; i++) {
                if (i == integer_term)
                    continue;
                coefficients[q] = sign * s.linear_terms[record.first + i].coefficient;
                variables[q++] = lowering.bools[boolean_views[i]];
            }
            IntRelType relation = static_cast<IntRelType>(record.relation);
            if (boolean_with_right && sign == -1)
                relation = inverse_relation(relation);
            const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
            if (boolean_with_right) {
                const IntVar& right = lowering.ints[s.linear_terms[record.first + integer_term].variable];
                if (reify)
                    linear(lowering.home, coefficients, variables, relation, right, *reify, ipl);
                else
                    linear(lowering.home, coefficients, variables, relation, right, ipl);
            } else if (reify) {
                linear(lowering.home, coefficients, variables, relation, record.right, *reify, ipl);
            } else {
                linear(lowering.home, coefficients, variables, relation, record.right, ipl);
            }
            return true;
        }

        /// The two variables of a unit difference row \a x - \a y \a irt 0.
        struct UnitDifference {
            std::uint32_t x, y;
        };

        /**
         * Return the unit difference that linear \a record states, if it has
         * two terms with coefficients 1 and -1 and a zero right side. Native
         * binary relations then post it more strongly than linear does.
         */
        std::optional<UnitDifference>
        unit_difference(const CompiledStore& s, const LinearRecord& record) {
            if ((record.count != 2) || (record.right != 0))
                return std::nullopt;
            const LinearTerm& first = s.linear_terms[record.first];
            const LinearTerm& second = s.linear_terms[record.first + 1];
            if ((first.coefficient == 1) && (second.coefficient == -1))
                return UnitDifference{first.variable, second.variable};
            if ((first.coefficient == -1) && (second.coefficient == 1))
                return UnitDifference{second.variable, first.variable};
            return std::nullopt;
        }

    } // namespace

    void
    lower_linear(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const IntVarArray& ints = lowering.ints;
        const CompiledStore& s = lowering.store;
        const LinearRecord& record = s.linears[index];
        const Pool<Bool2IntView>& views = s.artifact.bool2int_views;
        if (!views.empty() && post_boolean_view_linear(lowering, record, views, std::nullopt))
            return;
        const IntRelType relation = static_cast<IntRelType>(record.relation);
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        if (const auto difference = unit_difference(s, record)) {
            rel(home, ints[difference->x], relation, ints[difference->y], ipl);
            return;
        }
        if (record.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: linear has too many arguments");
        const int count = static_cast<int>(record.count);
        IntArgs coefficients(count);
        IntVarArgs variables(count);
        for (int i = 0; i < count; i++) {
            const LinearTerm& term = s.linear_terms[record.first + i];
            coefficients[i] = term.coefficient;
            variables[i] = ints[term.variable];
        }
        linear(home, coefficients, variables, relation, record.right, ipl);
    }

    void
    lower_reified(Lowering& lowering, std::uint32_t index) {
        const CompiledStore& s = lowering.store;
        const ReifiedRecord& reified = s.core->reifications[index];
        const LinearRecord& record = s.linears[reified.linear];
        const Reify reify(lowering.bools[reified.control], static_cast<ReifyMode>(reified.mode));
        const Pool<Bool2IntView>& views = s.artifact.bool2int_views;
        if (!views.empty() && post_boolean_view_linear(lowering, record, views, reify))
            return;
        const IntRelType relation = static_cast<IntRelType>(record.relation);
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        if (const auto difference = unit_difference(s, record)) {
            rel(lowering.home, lowering.ints[difference->x], relation, lowering.ints[difference->y], reify, ipl);
            return;
        }
        if (record.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: reified linear has too many arguments");
        const int count = static_cast<int>(record.count);
        IntArgs coefficients(count);
        IntVarArgs variables(count);
        for (int i = 0; i < count; i++) {
            const LinearTerm& term = s.linear_terms[record.first + i];
            coefficients[i] = term.coefficient;
            variables[i] = lowering.ints[term.variable];
        }
        linear(lowering.home, coefficients, variables, relation, record.right, reify, ipl);
    }

    void
    lower_int_arithmetic(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const IntArithmeticRecord& r = lowering.store.core->int_arithmetic[index];
        IntVar x[3];
        const unsigned int arity = model_int_arithmetic_arity(r.opcode);
        for (unsigned int i = 0; i < arity; i++)
            x[i] =
                (r.terminals & IntArithmeticTerminal::constant(i))
                    ? IntVar(home, static_cast<std::int32_t>(r.operands[i]), static_cast<std::int32_t>(r.operands[i]))
                    : lowering.ints[r.operands[i]];
        const IntPropLevel p = static_cast<IntPropLevel>(r.ipl);
        auto post_linear = [&](int a, int b, int c) {
            linear(home, IntArgs({a, b, c}), IntVarArgs({x[0], x[1], x[2]}), IRT_EQ, 0, p);
        };
        switch (r.opcode) {
        case ModelIntArithmeticOpcode::IntAbs:
            abs(home, x[0], x[1], p);
            break;
        case ModelIntArithmeticOpcode::IntPlus:
            post_linear(1, 1, -1);
            break;
        case ModelIntArithmeticOpcode::IntMinus:
            post_linear(1, -1, -1);
            break;
        case ModelIntArithmeticOpcode::IntTimes:
            mult(home, x[0], x[1], x[2], p);
            break;
        case ModelIntArithmeticOpcode::IntDiv: {
            IntVarArgs v({x[0], x[1], x[2]});
            unshare(home, v);
            div(home, v[0], v[1], v[2], p);
            break;
        }
        case ModelIntArithmeticOpcode::IntMod: {
            IntVarArgs v({x[0], x[1], x[2]});
            unshare(home, v);
            mod(home, v[0], v[1], v[2], p);
            break;
        }
        case ModelIntArithmeticOpcode::IntNegate:
            linear(home, IntArgs({1, 1}), IntVarArgs({x[0], x[1]}), IRT_EQ, 0, p);
            break;
        case ModelIntArithmeticOpcode::IntPow:
            pow(home, x[0], static_cast<std::int32_t>(r.operands[1]), x[2], p);
            break;
        case ModelIntArithmeticOpcode::IntNRoot:
            nroot(home, x[0], static_cast<std::int32_t>(r.operands[1]), x[2], p);
            break;
        case ModelIntArithmeticOpcode::IntSqr:
            sqr(home, x[0], x[1], p);
            break;
        case ModelIntArithmeticOpcode::IntSqrt:
            sqrt(home, x[0], x[1], p);
            break;
        }
    }

    void
    lower_int_ite(Lowering& lowering, std::uint32_t index) {
        const IntIteRecord& r = lowering.store.core->ites[index];
        const BoolVarArray& bools = lowering.bools;
        if (r.flags & IteFlag::boolean) {
            Gecode::ite(lowering.home, bools[r.condition], bools[r.yes], bools[r.no], bools[r.result],
                        static_cast<IntPropLevel>(r.ipl));
            return;
        }
        const IntVarArray& ints = lowering.ints;
        Gecode::ite(lowering.home, bools[r.condition], ints[r.yes], ints[r.no], ints[r.result],
                    static_cast<IntPropLevel>(r.ipl));
    }

    namespace {

        /// Return the reification of the reified integer factor record \a r.
        /// A literal control becomes a fixed BoolVar, as the native posting
        /// of a constant control does.
        Reify
        int_factor_reification(const Lowering& lowering, const IntFactorRecord& r) {
            const ReifyMode mode = static_cast<ReifyMode>(r.mode);
            if (!(r.flags & IntFactorFlag::control_literal))
                return Reify(lowering.bools[r.control], mode);
            const int value = (r.flags & IntFactorFlag::true_control) ? 1 : 0;
            return Reify(BoolVar(lowering.home, value, value), mode);
        }

    } // namespace

    void
    lower_int_factor(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const CoreModule& core = *lowering.store.core;
        const IntFactorRecord& r = core.int_factors[index];
        if (r.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: integer factor has too many arguments");
        const int count = static_cast<int>(r.count);
        IntVarArgs x(count);
        for (int i = 0; i < count; i++)
            x[i] = lowering.ints[core.int_factor_variables[r.first + i]];
        const IntPropLevel p = static_cast<IntPropLevel>(r.ipl);
        const bool reified = (r.flags & IntFactorFlag::reified) != 0;
        switch (r.opcode) {
        case ModelIntFactorOpcode::Gcd: {
            const IntVar result = lowering.ints[r.result];
            if (reified)
                gcd(home, x[0], x[1], result, int_factor_reification(lowering, r), p);
            else
                gcd(home, x[0], x[1], result, p);
            break;
        }
        case ModelIntFactorOpcode::Divides:
            divides(home, x[0], x[1], int_factor_reification(lowering, r), p);
            break;
        case ModelIntFactorOpcode::Product: {
            const IntVar result = lowering.ints[r.result];
            if (reified)
                product(home, x, result, int_factor_reification(lowering, r), p);
            else
                product(home, x, result, p);
            break;
        }
        case ModelIntFactorOpcode::ProductMod: {
            const IntVar result = lowering.ints[r.result];
            if (r.flags & IntFactorFlag::constant_modulus) {
                const int modulus = static_cast<int>(r.modulus);
                if (reified)
                    product_mod(home, x, modulus, result, int_factor_reification(lowering, r), p);
                else
                    product_mod(home, x, modulus, result, p);
            } else {
                const IntVar modulus = lowering.ints[r.modulus];
                if (reified)
                    product_mod(home, x, modulus, result, int_factor_reification(lowering, r), p);
                else
                    product_mod(home, x, modulus, result, p);
            }
            break;
        }
        case ModelIntFactorOpcode::DivMod:
            // Native divmod rejects repeated variables, which aliasing may create.
            unshare(home, x);
            divmod(home, x[0], x[1], x[2], x[3], p);
            break;
        }
    }

    void
    lower_channel(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const BoolIntRecord& record = lowering.store.core->bool_ints[index];
        const bool bool_literal = (record.operands & BoolIntOperand::bool_literal) != 0;
        const bool int_literal = (record.operands & BoolIntOperand::int_literal) != 0;
        const int integer = int_literal ? static_cast<std::int32_t>(record.integer) : 0;
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        if (!bool_literal && !int_literal)
            channel(home, lowering.bools[record.boolean], lowering.ints[record.integer], ipl);
        else if (!bool_literal)
            rel(home, lowering.bools[record.boolean], IRT_EQ, integer, ipl);
        else if (!int_literal)
            rel(home, lowering.ints[record.integer], IRT_EQ, static_cast<int>(record.boolean), ipl);
        else if (record.boolean != record.integer) // both literals: compare the stored 32-bit patterns
            home.fail();
    }

    namespace {

        /// Return the values x[i] - \a offset as new variables over [0,|x|-1].
        IntVarArgs
        shifted_to_zero(Space& home, const IntVarArgs& x, int offset, IntPropLevel ipl) {
            IntVarArgs shifted(x.size());
            for (int i = 0; i < x.size(); i++) {
                shifted[i] = IntVar(home, 0, x.size() - 1);
                linear(home, IntArgs({1, -1}), IntVarArgs({x[i], shifted[i]}), IRT_EQ, offset, ipl);
            }
            return shifted;
        }

    } // namespace

    void
    lower_array_channel(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const IntVarArray& ints = lowering.ints;
        const CoreModule& core = *lowering.store.core;
        const ArrayChannelRecord& r = core.array_channels[index];
        const IntPropLevel p = static_cast<IntPropLevel>(r.ipl);
        const int n = static_cast<int>(r.count);
        if (r.opcode == ArrayChannelOpcode::Boolean) {
            BoolVarArgs x(n);
            for (std::uint32_t i = 0; i < r.count; i++)
                x[i] = lowering.bools[core.bool_arrays[r.first + i]];
            unshare(home, x, p);
            channel(home, x, ints[r.second], r.first_offset, p);
            return;
        }
        IntVarArgs xy(2 * n);
        for (std::uint32_t i = 0; i < r.count; i++) {
            xy[i] = ints[core.int_arrays[r.first + i]];
            xy[r.count + i] = ints[core.int_arrays[r.second + i]];
        }
        unshare(home, xy, p);
        IntVarArgs x = xy.slice(0, 1, r.count), y = xy.slice(r.count);
        int xoff = r.first_offset, yoff = r.second_offset;
        // Native channel rejects negative offsets, so such an array is
        // replaced by copies shifted to count from 0.
        if (xoff < 0) {
            x = shifted_to_zero(home, x, xoff, p);
            xoff = 0;
        }
        if (yoff < 0) {
            y = shifted_to_zero(home, y, yoff, p);
            yoff = 0;
        }
        channel(home, x, xoff, y, yoff, p);
    }

    namespace {

        /**
         * Return the positions of \a x, allocated in \a region, sorted by
         * variable, then by \a offsets when given, then by position. With
         * \a present, only positions whose presence is fixed to true are
         * kept. \a n receives their number.
         */
        template <class VarArgs>
        int*
        sorted_by_var(Region& region, const VarArgs& x, int& n, const IntArgs* offsets = nullptr,
                      const BoolVarArgs* present = nullptr) {
            int* order = region.alloc<int>(x.size());
            n = 0;
            for (int i = 0; i < x.size(); i++)
                if (!present || (*present)[i].one())
                    order[n++] = i;
            std::sort(order, order + n, [&](int a, int b) {
                if (x[a].varimp() != x[b].varimp())
                    return std::less<>()(x[a].varimp(), x[b].varimp());
                if (offsets && (*offsets)[a] != (*offsets)[b])
                    return (*offsets)[a] < (*offsets)[b];
                return a < b;
            });
            return order;
        }

        /// Whether sorted positions \a order[i - 1] and \a order[i] of \a x hold the same variable.
        template <class VarArgs>
        bool
        same_var(const VarArgs& x, const int* order, int i) {
            return x[order[i - 1]].varimp() == x[order[i]].varimp();
        }

        /// Whether some variable occurs twice in \a x with equal offsets in
        /// \a offsets, so that distinct over them fails.
        bool
        repeats_with_equal_offset(const IntArgs& offsets, const IntVarArgs& x) {
            Region region;
            int n;
            const int* order = sorted_by_var(region, x, n, &offsets);
            for (int i = 1; i < n; i++)
                if (same_var(x, order, i) && offsets[order[i - 1]] == offsets[order[i]])
                    return true;
            return false;
        }

    } // namespace

    void
    lower_distinct(Lowering& lowering, std::uint32_t index) {
        const CompiledStore& s = lowering.store;
        const DistinctRecord& record = s.distincts[index];
        if (record.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: distinct has too many arguments");
        const int count = static_cast<int>(record.count);
        IntArgs offsets(count);
        IntVarArgs variables(count);
        for (int i = 0; i < count; i++) {
            const DistinctTerm& term = s.distinct_terms[record.first + i];
            offsets[i] = term.offset;
            variables[i] = lowering.ints[term.variable];
        }
        // Aliasing can repeat a variable. With equal offsets the record fails;
        // otherwise the repeat never conflicts with itself, but native
        // distinct rejects it, so it is unshared.
        if (repeats_with_equal_offset(offsets, variables)) {
            lowering.home.fail();
            return;
        }
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        unshare(lowering.home, variables, ipl);
        distinct(lowering.home, offsets, variables, ipl);
    }

    namespace {

        /// Replace each entry of \a x that repeats an earlier variable by a
        /// fresh copy equal to it.
        template <class VarArgs>
        void
        unshare_later(Space& home, VarArgs& x, IntPropLevel ipl) {
            Region region;
            int n;
            const int* order = sorted_by_var(region, x, n);
            bool* repeat = region.alloc<bool>(n);
            for (int i = 0; i < n; i++)
                repeat[i] = false;
            for (int i = 1; i < n; i++)
                repeat[order[i]] = same_var(x, order, i);
            using Var = std::remove_cvref_t<decltype(x[0])>;
            for (int i = 0; i < n; i++)
                if (repeat[i]) {
                    const Var original = x[i];
                    x[i] = Var(home, original.min(), original.max());
                    rel(home, x[i], IRT_EQ, original, ipl);
                }
        }

        /**
         * Post sequence global \a record over \a variables, or for a Boolean
         * sequence over its Boolean variables. A nonzero result marks optional
         * variables whose presences start at result-1.
         */
        void
        post_sequence(Lowering& lowering, const IntGlobalRecord& record, const IntVarArgs& variables,
                      IntPropLevel ipl) {
            Space& home = lowering.home;
            const IntGlobalPools& g = lowering.store.globals->int_globals;
            const int count = variables.size();
            const int q = g.exceptions[record.auxiliary_first];
            const int l = std::max(0, g.exceptions[record.auxiliary_first + 1]);
            const int u = std::min(q, g.exceptions[record.auxiliary_first + 2]);
            IntArgs cover(static_cast<int>(record.auxiliary_count) - 3);
            for (int i = 0; i < cover.size(); i++)
                cover[i] = g.exceptions[record.auxiliary_first + 3 + i];
            IntSet set(cover);
            if (u < l) {
                home.fail();
                return;
            }
            if (record.kind == IntGlobalKind::SequenceBool) {
                BoolVarArgs bx(count);
                for (int i = 0; i < count; i++)
                    bx[i] = lowering.bools[g.variables[record.variable_first + i]];
                unshare_later(home, bx, ipl);
                Gecode::sequence(home, bx, set, q, l, u, ipl);
            } else if (!record.result) {
                IntVarArgs unshared(variables);
                unshare_later(home, unshared, ipl);
                Gecode::sequence(home, unshared, set, q, l, u, ipl);
            } else {
                // A position counts when it is present and its value is in the set.
                BoolVarArgs active(count);
                for (int i = 0; i < count; i++) {
                    BoolVar member(home, 0, 1);
                    active[i] = BoolVar(home, 0, 1);
                    dom(home, variables[i], set, Reify(member, RM_EQV), ipl);
                    rel(home, lowering.bools[g.presences[record.result - 1 + i]], BOT_AND, member, active[i], ipl);
                }
                Gecode::sequence(home, active, IntSet(1, 1), q, l, u, ipl);
            }
        }

        /// Post optional precedence global \a record over \a variables, whose
        /// presences start at result-1, for each adjacent pair of its chain.
        void
        post_optional_precede(Lowering& lowering, const IntGlobalRecord& record, const IntVarArgs& variables,
                              IntPropLevel ipl) {
            Space& home = lowering.home;
            const IntGlobalPools& g = lowering.store.globals->int_globals;
            for (std::uint32_t k = 0; k + 1 < record.auxiliary_count; k++) {
                const int sv = g.exceptions[record.auxiliary_first + k];
                const int tv = g.exceptions[record.auxiliary_first + k + 1];
                BoolVar seen(home, 0, 0);
                for (int i = 0; i < variables.size(); i++) {
                    BoolVar is_s(home, 0, 1), is_t(home, 0, 1), active_s(home, 0, 1), active_t(home, 0, 1),
                        next(home, 0, 1);
                    rel(home, variables[i], IRT_EQ, sv, Reify(is_s, RM_EQV), ipl);
                    rel(home, variables[i], IRT_EQ, tv, Reify(is_t, RM_EQV), ipl);
                    BoolVar present = lowering.bools[g.presences[record.result - 1 + i]];
                    rel(home, present, BOT_AND, is_s, active_s, ipl);
                    rel(home, present, BOT_AND, is_t, active_t, ipl);
                    rel(home, active_t, IRT_LQ, seen, ipl);
                    rel(home, seen, BOT_OR, active_s, next, ipl);
                    seen = next;
                }
            }
        }

        /**
         * Post the subcircuit decomposition over the successors \a sx, which
         * start at \a offset: the active nodes are those with a successor
         * other than themselves, optionally the presences that start at
         * result-1, and they form one path ordered from a root.
         */
        void
        post_subcircuit_decomposition(Lowering& lowering, const IntGlobalRecord& record, const IntVarArgs& sx,
                                      int offset, IntPropLevel ipl) {
            Space& home = lowering.home;
            const IntGlobalPools& g = lowering.store.globals->int_globals;
            const int count = sx.size();
            const long long last = static_cast<long long>(offset) + count - 1;
            Int::Limits::check(last, "Model subcircuit");
            dom(home, sx, offset, static_cast<int>(last), ipl);
            distinct(home, sx, ipl);
            BoolVarArgs active(count);
            IntVarArgs order(count);
            BoolVar none(home, 1, 1);
            IntVar root(home, -1, count - 1);
            for (int i = 0; i < count; i++) {
                active[i] = record.result ? lowering.bools[g.presences[record.result - 1 + i]] : BoolVar(home, 0, 1);
                rel(home, sx[i], IRT_NQ, offset + i, Reify(active[i], RM_EQV), ipl);
                order[i] = IntVar(home, 0, count - 1);
                BoolVar isroot(home, 0, 1), candidate(home, 0, 1), inactive(home, 0, 1), nextnone(home, 0, 1);
                rel(home, root, IRT_EQ, i, Reify(isroot, RM_EQV), ipl);
                rel(home, none, BOT_AND, active[i], candidate, ipl);
                rel(home, isroot, IRT_EQ, candidate, ipl);
                rel(home, active[i], IRT_EQ, 0, Reify(inactive, RM_EQV), ipl);
                rel(home, none, BOT_AND, inactive, nextnone, ipl);
                none = nextnone;
                rel(home, order[i], IRT_EQ, 0, Reify(isroot, RM_IMP), ipl);
            }
            rel(home, root, IRT_EQ, -1, Reify(none, RM_EQV), ipl);
            for (int i = 0; i < count; i++)
                for (int j = 0; j < count; j++) {
                    if (j == i || !sx[i].in(offset + j))
                        continue;
                    BoolVar edge(home, 0, 1), notroot(home, 0, 1), progressing(home, 0, 1), guard(home, 0, 1);
                    rel(home, sx[i], IRT_EQ, offset + j, Reify(edge, RM_EQV), ipl);
                    rel(home, root, IRT_NQ, j, Reify(notroot, RM_EQV), ipl);
                    rel(home, edge, BOT_AND, notroot, progressing, ipl);
                    rel(home, progressing, BOT_AND, active[i], guard, ipl);
                    linear(home, IntArgs({1, -1}), IntVarArgs({order[j], order[i]}), IRT_EQ, 1, Reify(guard, RM_IMP),
                           ipl);
                }
        }

        /// Post circuit global \a record over its successors \a variables,
        /// with costs, or as a subcircuit.
        void
        post_circuit(Lowering& lowering, const IntGlobalRecord& record, const IntVarArgs& variables, IntPropLevel ipl) {
            Space& home = lowering.home;
            const IntGlobalPools& g = lowering.store.globals->int_globals;
            const int count = variables.size();
            const int offset = g.exceptions[record.auxiliary_first];
            IntVarArgs sx(variables);
            unshare(home, sx, ipl);
            if (record.kind == IntGlobalKind::CircuitCost || record.kind == IntGlobalKind::CircuitCostArray) {
                IntArgs costs(static_cast<int>(record.auxiliary_count) - 1);
                for (int i = 0; i < costs.size(); i++)
                    costs[i] = g.exceptions[record.auxiliary_first + 1 + i];
                // The result holds the total cost variable plus one.
                const IntVar total = lowering.ints[record.result - 1];
                if (record.kind == IntGlobalKind::CircuitCostArray) {
                    IntVarArgs edge(count);
                    for (int i = 0; i < count; i++)
                        edge[i] = lowering.ints[g.variables[record.variable_first + record.variable_count + i]];
                    Gecode::circuit(home, costs, offset, sx, edge, total, ipl);
                } else {
                    Gecode::circuit(home, costs, offset, sx, total, ipl);
                }
            } else if (record.kind == IntGlobalKind::Circuit && !record.result) {
                Gecode::circuit(home, offset, sx, ipl);
            } else {
                post_subcircuit_decomposition(lowering, record, sx, offset, ipl);
            }
        }

        /// Post path global \a record over its successors \a variables, with
        /// costs when it has them.
        void
        post_path(Lowering& lowering, const IntGlobalRecord& record, const IntVarArgs& variables, IntPropLevel ipl) {
            Space& home = lowering.home;
            const IntGlobalPools& g = lowering.store.globals->int_globals;
            const int count = variables.size();
            const int offset = g.exceptions[record.auxiliary_first];
            const std::size_t ends = path_ends_first(record);
            const IntVar start = lowering.ints[g.variables[ends]];
            const IntVar end = lowering.ints[g.variables[ends + 1]];
            IntVarArgs sx(variables);
            unshare(home, sx, ipl);
            if (record.kind == IntGlobalKind::Path) {
                Gecode::path(home, offset, sx, start, end, ipl);
                return;
            }
            IntArgs costs(static_cast<int>(record.auxiliary_count) - 1);
            for (int i = 0; i < costs.size(); i++)
                costs[i] = g.exceptions[record.auxiliary_first + 1 + i];
            // The result holds the total cost variable plus one.
            const IntVar total = lowering.ints[record.result - 1];
            if (record.kind == IntGlobalKind::PathCostArray) {
                IntVarArgs edge(count);
                for (int i = 0; i < count; i++)
                    edge[i] = lowering.ints[g.variables[record.variable_first + record.variable_count + i]];
                Gecode::path(home, costs, offset, sx, start, end, edge, total, ipl);
            } else {
                Gecode::path(home, costs, offset, sx, start, end, total, ipl);
            }
        }

        /**
         * Post distinct(x,c) over \a x, where a variable may occur more than
         * once. As in MiniZinc, a repeated variable must take the exception
         * \a c. It is fixed to \a c and left out, so native distinct sees
         * pairwise distinct variables and needs no spare values for the
         * copies that unsharing would add.
         */
        void
        post_distinct_except(Space& home, const IntVarArgs& x, int c, IntPropLevel ipl) {
            Region region;
            int n;
            const int* order = sorted_by_var(region, x, n);
            bool* repeated = region.alloc<bool>(n);
            for (int i = 0; i < n; i++)
                repeated[i] = false;
            for (int i = 1; i < n; i++)
                if (same_var(x, order, i))
                    repeated[order[i - 1]] = repeated[order[i]] = true;
            IntVarArgs unique;
            for (int i = 0; i < n; i++)
                if (repeated[i])
                    rel(home, x[i], IRT_EQ, c);
                else
                    unique << x[i];
            distinct(home, unique, c, ipl);
        }

        /// Whether a variable of \a x repeats among the entries whose presence
        /// in \a b is fixed to true, so that two present entries collide.
        bool
        repeats_among_present(const BoolVarArgs& b, const IntVarArgs& x) {
            Region region;
            int n;
            const int* order = sorted_by_var(region, x, n, nullptr, &b);
            for (int i = 1; i < n; i++)
                if (same_var(x, order, i))
                    return true;
            return false;
        }

        /// Whether two entries of \a x whose presence in \a b is fixed to true
        /// are assigned the same value, so that two present entries collide.
        bool
        equal_values_among_present(const BoolVarArgs& b, const IntVarArgs& x) {
            Region region;
            int* values = region.alloc<int>(x.size());
            int n = 0;
            for (int i = 0; i < x.size(); i++)
                if (b[i].one() && x[i].assigned())
                    values[n++] = x[i].val();
            std::sort(values, values + n);
            for (int i = 1; i < n; i++)
                if (values[i - 1] == values[i])
                    return true;
            return false;
        }

        /**
         * Post that the entries of \a x whose presence in \a b is true are
         * pairwise distinct. Two certainly present copies of a variable, or
         * two certainly present entries assigned the same value, fail
         * directly. When every remaining entry is certainly present, plain
         * distinct runs on them. Otherwise native optional distinct runs on
         * unshared variables; it needs a value outside the active domains
         * for each entry and reports OutOfLimits without one.
         */
        void
        post_optional_distinct(Space& home, const BoolVarArgs& b, const IntVarArgs& x, IntPropLevel ipl) {
            if (repeats_among_present(b, x) || equal_values_among_present(b, x)) {
                home.fail();
                return;
            }
            int m = 0;
            bool mandatory = true;
            for (int i = 0; i < x.size(); i++)
                if (!b[i].zero()) {
                    m++;
                    mandatory = mandatory && b[i].one();
                }
            if (m < 2)
                return;
            if (mandatory) {
                IntVarArgs present;
                for (int i = 0; i < x.size(); i++)
                    if (b[i].one())
                        present << x[i];
                distinct(home, present, ipl);
                return;
            }
            IntVarArgs y(x);
            unshare(home, y, ipl);
            distinct(home, b, y, ipl);
        }

        /**
         * Post that the entries of \a x outside the \a count sorted values
         * \a excepted are pairwise distinct. Without exceptions a repeated
         * variable fails. With several, an entry is present for optional
         * distinct exactly when it takes no excepted value.
         */
        void
        post_distinct_except(Space& home, const IntVarArgs& x, const int* excepted, std::uint32_t count,
                             IntPropLevel ipl) {
            if (count == 1) {
                post_distinct_except(home, x, *excepted, ipl);
            } else if (count == 0) {
                Region region;
                int n;
                const int* order = sorted_by_var(region, x, n);
                for (int i = 1; i < n; i++)
                    if (same_var(x, order, i)) {
                        home.fail();
                        return;
                    }
                distinct(home, x, ipl);
            } else {
                IntSet values(excepted, static_cast<int>(count));
                IntSetRanges ranges(values);
                Iter::Ranges::Compl<Int::Limits::min, Int::Limits::max, IntSetRanges> outside(ranges);
                const IntSet kept(outside);
                BoolVarArgs present(home, x.size(), 0, 1);
                for (int i = 0; i < x.size(); i++)
                    dom(home, x[i], kept, present[i]);
                post_optional_distinct(home, present, x, ipl);
            }
        }

    } // namespace

    void
    lower_int_global(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const IntGlobalPools& g = lowering.store.globals->int_globals;
        const IntGlobalRecord& record = g.records[index];
        const int count = static_cast<int>(record.variable_count);
        IntVarArgs variables(count);
        if (record.kind != IntGlobalKind::SequenceBool)
            for (int i = 0; i < count; i++)
                variables[i] = lowering.ints[g.variables[record.variable_first + i]];
        const IntPropLevel ipl = static_cast<IntPropLevel>(record.ipl);
        switch (record.kind) {
        case IntGlobalKind::AllEqual:
            rel(home, variables, IRT_EQ, ipl);
            break;
        case IntGlobalKind::NotAllEqual:
            rel(home, variables, IRT_NQ, ipl);
            break;
        case IntGlobalKind::NValue:
            nvalues(home, variables, IRT_EQ, lowering.ints[record.result], ipl);
            break;
        case IntGlobalKind::DistinctExcept:
            post_distinct_except(home, variables, g.exceptions.data() + record.auxiliary_first, record.auxiliary_count,
                                 ipl);
            break;
        case IntGlobalKind::DistinctOptional: {
            BoolVarArgs presences(count);
            for (int i = 0; i < count; i++)
                presences[i] = lowering.bools[g.presences[record.auxiliary_first + i]];
            post_optional_distinct(home, presences, variables, ipl);
            break;
        }
        case IntGlobalKind::SequenceInt:
        case IntGlobalKind::SequenceBool:
            post_sequence(lowering, record, variables, ipl);
            break;
        case IntGlobalKind::Precede:
            if (record.auxiliary_count == 2) {
                Gecode::precede(home, variables, g.exceptions[record.auxiliary_first],
                                g.exceptions[record.auxiliary_first + 1], ipl);
            } else {
                IntArgs chain(static_cast<int>(record.auxiliary_count));
                for (int i = 0; i < chain.size(); i++)
                    chain[i] = g.exceptions[record.auxiliary_first + i];
                Gecode::precede(home, variables, chain, ipl);
            }
            break;
        case IntGlobalKind::PrecedeOptional:
            post_optional_precede(lowering, record, variables, ipl);
            break;
        case IntGlobalKind::SeqPrecedeChain: {
            int maximum = 0;
            for (int i = 0; i < count; i++)
                maximum = std::max(maximum, variables[i].max());
            // A value v needs 1 to v - 1 at earlier positions, so no value
            // above count occurs.
            if (maximum > count) {
                for (int i = 0; i < count; i++)
                    rel(home, variables[i], IRT_LQ, count, ipl);
                maximum = count;
            }
            for (std::int64_t value = 2; value <= maximum; value++)
                Gecode::precede(home, variables, static_cast<int>(value - 1), static_cast<int>(value), ipl);
            break;
        }
        case IntGlobalKind::Circuit:
        case IntGlobalKind::Subcircuit:
        case IntGlobalKind::CircuitCost:
        case IntGlobalKind::CircuitCostArray:
            post_circuit(lowering, record, variables, ipl);
            break;
        case IntGlobalKind::Path:
        case IntGlobalKind::PathCost:
        case IntGlobalKind::PathCostArray:
            post_path(lowering, record, variables, ipl);
            break;
        }
    }

    namespace {

        /// Return the counting operand \a field: the constant itself when
        /// \a constant, otherwise its integer variable.
        IntVar
        count_operand(Lowering& lowering, bool constant, std::uint32_t field) {
            if (constant)
                return IntVar(lowering.home, static_cast<std::int32_t>(field), static_cast<std::int32_t>(field));
            return lowering.ints[field];
        }

        /// More values than this do not close an open cover, to bound memory.
        constexpr unsigned int max_added_values = 1U << 20U;

        /**
         * Append to \a cover the other values that \a x can take, so that
         * native count over it leaves them free. Return false, with \a cover
         * unchanged, if they are too many.
         */
        bool
        close_cover(const IntVarArgs& x, IntArgs& cover) {
            Region region;
            IntVarRanges* domains = region.alloc<IntVarRanges>(x.size());
            for (int i = 0; i < x.size(); i++)
                domains[i].init(x[i]);
            Iter::Ranges::NaryUnion values(region, domains, x.size());
            const IntSet listed(cover);
            IntSetRanges listed_ranges(listed);
            Iter::Ranges::Diff<Iter::Ranges::NaryUnion, IntSetRanges> others(values, listed_ranges);
            IntArgs added;
            for (; others(); ++others) {
                if (others.width() > max_added_values - static_cast<unsigned int>(added.size()))
                    return false;
                for (int value = others.min(); value <= others.max(); value++)
                    added << value;
            }
            cover << added;
            return true;
        }

    } // namespace

    void
    lower_count_global(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const CountGlobalPools& c = lowering.store.globals->count_globals;
        const CountGlobalRecord& r = c.records[index];
        // Counting legalization rewrites reified and optional rows into plain
        // records, and only cardinality postings record a closed cover.
        assert(!(r.flags & (CountGlobalFlag::reified | CountGlobalFlag::optional)));
        assert(!(r.flags & CountGlobalFlag::closed) || r.kind == CountGlobalKind::Gcc ||
               r.kind == CountGlobalKind::GccBounds || r.kind == CountGlobalKind::GccSets);
        if (r.variable_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()) ||
            r.auxiliary_count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: count/global-cardinality has too many arguments");
        IntVarArgs x(static_cast<int>(r.variable_count));
        for (int i = 0; i < x.size(); i++)
            x[i] = lowering.ints[c.variables[r.variable_first + i]];
        const auto p = static_cast<IntPropLevel>(r.ipl);
        const bool constant_result = (r.flags & CountGlobalFlag::constant_result) != 0;
        if (r.kind == CountGlobalKind::CountMatches) {
            // Offset views accept repeated variables, so x stays shared.
            // Legalization has removed offsets that the views cannot hold.
            IntArgs y(x.size());
            for (int i = 0; i < y.size(); i++)
                y[i] = c.values[r.auxiliary_first + i];
            const IntVar result = count_operand(lowering, constant_result, r.result);
            count(home, x, y, static_cast<IntRelType>(r.relation), result, p);
            return;
        }
        unshare(home, x, p);
        switch (r.kind) {
        case CountGlobalKind::Count: {
            const IntVar value = count_operand(lowering, (r.flags & CountGlobalFlag::constant_value) != 0, r.value);
            const IntVar result = count_operand(lowering, constant_result, r.result);
            count(home, x, value, static_cast<IntRelType>(r.relation), result, p);
            break;
        }
        case CountGlobalKind::Among: {
            IntArgs values(static_cast<int>(r.auxiliary_count));
            for (int i = 0; i < values.size(); i++)
                values[i] = c.values[r.auxiliary_first + i];
            IntSet set(values);
            const IntVar result = count_operand(lowering, constant_result, r.result);
            count(home, x, set, static_cast<IntRelType>(r.relation), result, p);
            break;
        }
        case CountGlobalKind::CountMatches:
            break;
        case CountGlobalKind::GccSets: {
            IntSetArgs cardinalities(static_cast<int>(r.auxiliary_count));
            IntArgs cover(cardinalities.size());
            for (int i = 0; i < cardinalities.size(); i++) {
                cardinalities[i] = c.sets[r.auxiliary_first + i];
                cover[i] = c.values[r.value + i];
            }
            count(home, x, cardinalities, cover, p);
            break;
        }
        case CountGlobalKind::Gcc:
        case CountGlobalKind::GccBounds: {
            IntArgs cover(static_cast<int>(r.auxiliary_count));
            // A Gcc record keeps its cover values at result.
            const std::uint32_t cover_first = r.kind == CountGlobalKind::Gcc ? r.result : r.auxiliary_first;
            for (int i = 0; i < cover.size(); i++)
                cover[i] = c.values[cover_first + i];
            const int listed = cover.size();
            const bool closed = (r.flags & CountGlobalFlag::closed) || close_cover(x, cover);
            if (r.kind == CountGlobalKind::Gcc) {
                IntVarArgs cardinalities(listed);
                for (int i = 0; i < listed; i++)
                    cardinalities[i] = lowering.ints[c.auxiliaries[r.auxiliary_first + i]];
                if (!closed) {
                    for (int i = 0; i < listed; i++)
                        count(home, x, cover[i], IRT_EQ, cardinalities[i], p);
                    break;
                }
                while (cardinalities.size() < cover.size())
                    cardinalities << IntVar(home, 0, x.size());
                if (vbd(p) == IPL_DOM && cardinalities.size() > 0) {
                    // Domain propagation needs cardinalities distinct from x.
                    IntVarArgs all = x + cardinalities;
                    unshare(home, all);
                    x = all.slice(0, 1, x.size());
                    cardinalities = all.slice(x.size());
                }
                count(home, x, cardinalities, cover, p);
            } else {
                // A GccBounds record keeps its bounds at value.
                IntSetArgs bounds(listed);
                for (int i = 0; i < listed; i++)
                    bounds[i] = IntSet(c.bounds[r.value + 2 * i], c.bounds[r.value + 2 * i + 1]);
                if (!closed) {
                    for (int i = 0; i < listed; i++)
                        count(home, x, cover[i], IRT_EQ, IntVar(home, bounds[i]), p);
                    break;
                }
                while (bounds.size() < cover.size())
                    bounds << IntSet(0, x.size());
                count(home, x, bounds, cover, p);
            }
            break;
        }
        }
    }

    namespace {

        /// Post the monotone relation \a t between every pair of present
        /// variables of optional order record \a r over \a a. When every
        /// variable is certainly present, the native relation runs on them.
        template <class VarArgs>
        void
        post_optional_monotone(Lowering& lowering, const OrderRecord& r, const VarArgs& a, IntRelType t,
                               IntPropLevel p) {
            Space& home = lowering.home;
            const OrderPools& o = lowering.store.globals->orders;
            bool mandatory = true;
            for (std::uint32_t i = 0; i < r.count; i++)
                mandatory = mandatory && lowering.bools[o.presences[r.presence_first + i]].one();
            if (mandatory) {
                rel(home, a, t, p);
                return;
            }
            for (std::uint32_t i = 0; i < r.count; i++)
                for (std::uint32_t j = i + 1; j < r.count; j++) {
                    BoolVar both(home, 0, 1);
                    rel(home, lowering.bools[o.presences[r.presence_first + i]], BOT_AND,
                        lowering.bools[o.presences[r.presence_first + j]], both, p);
                    rel(home, a[static_cast<int>(i)], t, a[static_cast<int>(j)], Reify(both, RM_IMP), p);
                }
        }

        /// Post monotone order record \a r over \a a with relation \a t.
        template <class VarArgs>
        void
        post_monotone(Lowering& lowering, const OrderRecord& r, const VarArgs& a, IntRelType t, IntPropLevel p) {
            if (r.flags & OrderFlag::optional)
                post_optional_monotone(lowering, r, a, t, p);
            else
                rel(lowering.home, a, t, p);
        }

        /// Return the integer variables of order record \a r from \a first.
        IntVarArgs
        order_ints(const Lowering& lowering, std::uint32_t first, std::uint32_t count) {
            const OrderPools& o = lowering.store.globals->orders;
            IntVarArgs x(static_cast<int>(count));
            for (std::uint32_t i = 0; i < count; i++)
                x[static_cast<int>(i)] = lowering.ints[o.integers[first + i]];
            return x;
        }

        /// Post sorting record \a r of \a a into its second variables, with
        /// the permutation in its third variables when it has them.
        void
        post_sorted(Lowering& lowering, const OrderRecord& r, const IntVarArgs& a, IntPropLevel p) {
            Space& home = lowering.home;
            const IntVarArgs b = order_ints(lowering, r.second_first, r.second_count);
            const IntVarArgs c = order_ints(lowering, r.third_first, r.third_count);
            const int n = static_cast<int>(r.count), m = static_cast<int>(r.second_count),
                      k = static_cast<int>(r.third_count);
            // Native sorted rejects shared variables, so unshare all blocks together.
            IntVarArgs all(n + m + k);
            for (int i = 0; i < n; i++)
                all[i] = a[i];
            for (int i = 0; i < m; i++)
                all[n + i] = b[i];
            for (int i = 0; i < k; i++)
                all[n + m + i] = c[i];
            unshare(home, all);
            IntVarArgs sorted_a(n), sorted_b(m), permutation(k);
            for (int i = 0; i < n; i++)
                sorted_a[i] = all[i];
            for (int i = 0; i < m; i++)
                sorted_b[i] = all[n + i];
            for (int i = 0; i < k; i++)
                permutation[i] = all[n + m + i];
            if (k)
                sorted(home, sorted_a, sorted_b, permutation, p);
            else
                sorted(home, sorted_a, sorted_b, p);
        }

        /// Post argument sorting record \a r of \a a into its second
        /// variables, the permutation.
        ///
        /// Native sorted yields the sorted values and the position of each
        /// value among them, which is the inverse of the permutation. Native
        /// sorted leaves the order of equal values open, so equal neighbours
        /// in the sorted values must keep their positions in \a a.
        void
        post_arg_sort(Lowering& lowering, const OrderRecord& r, const IntVarArgs& a, IntPropLevel p) {
            Space& home = lowering.home;
            const int n = static_cast<int>(r.count);
            if (!n)
                return;
            IntVarArgs q = order_ints(lowering, r.second_first, r.count);
            // Aliasing can repeat a permutation variable, so the record fails.
            if (same(q)) {
                home.fail();
                return;
            }
            // Native sorted rejects shared variables.
            IntVarArgs values = a;
            unshare(home, values);
            int low = Int::Limits::max, high = Int::Limits::min;
            for (const IntVar& v : values) {
                low = std::min(low, v.min());
                high = std::max(high, v.max());
            }
            IntVarArgs sorted_values(home, n, low, high), positions(home, n, 0, n - 1);
            sorted(home, values, sorted_values, positions, p);
            // Native channel takes no negative offset, so shift the
            // permutation to count from 0 instead.
            if (r.offset < 0) {
                for (int i = 0; i < n; i++) {
                    IntVar shifted(home, 0, n - 1);
                    linear(home, IntArgs({1, -1}), IntVarArgs({shifted, q[i]}), IRT_EQ, -r.offset, p);
                    q[i] = shifted;
                }
                channel(home, q, 0, positions, 0, p);
            } else {
                channel(home, q, r.offset, positions, 0, p);
            }
            for (int i = 1; i < n; i++) {
                BoolVar tie(home, 0, 1);
                rel(home, sorted_values[i - 1], IRT_EQ, sorted_values[i], Reify(tie, RM_EQV), p);
                rel(home, q[i - 1], IRT_LT, q[i], Reify(tie, RM_IMP), p);
            }
        }

        /// Post integer order record \a r.
        void
        lower_int_order(Lowering& lowering, const OrderRecord& r) {
            Space& home = lowering.home;
            const OrderPools& o = lowering.store.globals->orders;
            const IntPropLevel p = static_cast<IntPropLevel>(r.ipl);
            const IntVarArgs a = order_ints(lowering, r.first, r.count);
            switch (r.opcode) {
            case OrderOpcode::TaskOrder:
                order(home, a[0], r.offset, a[1], r.second_duration, lowering.bools[o.presences[r.presence_first]], p);
                break;
            case OrderOpcode::LexLess:
            case OrderOpcode::LexLessEqual:
            case OrderOpcode::LexEqual:
            case OrderOpcode::LexNotEqual: {
                const IntVarArgs b = order_ints(lowering, r.second_first, r.second_count);
                const IntRelType relation = r.opcode == OrderOpcode::LexLess        ? IRT_LT
                                            : r.opcode == OrderOpcode::LexLessEqual ? IRT_LQ
                                            : r.opcode == OrderOpcode::LexEqual     ? IRT_EQ
                                                                                    : IRT_NQ;
                rel(home, a, relation, b, p);
                break;
            }
            case OrderOpcode::Sort:
                post_sorted(lowering, r, a, p);
                break;
            case OrderOpcode::ArgSort:
                post_arg_sort(lowering, r, a, p);
                break;
            case OrderOpcode::SortBy:
                // sort-by-legalization rewrites every sort_by record.
                GECODE_NEVER;
                break;
            case OrderOpcode::Increasing:
                post_monotone(lowering, r, a, IRT_LQ, p);
                break;
            case OrderOpcode::StrictIncreasing:
                post_monotone(lowering, r, a, IRT_LT, p);
                break;
            case OrderOpcode::StrictDecreasing:
                post_monotone(lowering, r, a, IRT_GR, p);
                break;
            case OrderOpcode::Decreasing:
                post_monotone(lowering, r, a, IRT_GQ, p);
                break;
            }
        }

        /// Post Boolean order record \a r.
        void
        lower_bool_order(Lowering& lowering, const OrderRecord& r) {
            const OrderPools& o = lowering.store.globals->orders;
            const IntPropLevel p = static_cast<IntPropLevel>(r.ipl);
            BoolVarArgs a(static_cast<int>(r.count));
            for (std::uint32_t i = 0; i < r.count; i++)
                a[static_cast<int>(i)] = lowering.bools[o.booleans[r.first + i]];
            if (r.opcode == OrderOpcode::LexLess || r.opcode == OrderOpcode::LexLessEqual ||
                r.opcode == OrderOpcode::LexNotEqual) {
                BoolVarArgs b(static_cast<int>(r.second_count));
                for (std::uint32_t i = 0; i < r.second_count; i++)
                    b[static_cast<int>(i)] = lowering.bools[o.booleans[r.second_first + i]];
                const IntRelType relation = r.opcode == OrderOpcode::LexLess        ? IRT_LT
                                            : r.opcode == OrderOpcode::LexLessEqual ? IRT_LQ
                                                                                    : IRT_NQ;
                rel(lowering.home, a, relation, b, p);
                return;
            }
            post_monotone(lowering, r, a, r.opcode == OrderOpcode::Increasing ? IRT_LQ : IRT_GQ, p);
        }

    } // namespace

    void
    lower_order(Lowering& lowering, std::uint32_t index) {
        const OrderRecord& r = lowering.store.globals->orders.records[index];
        switch (r.kind) {
        case OrderKind::Integer:
            lower_int_order(lowering, r);
            break;
        case OrderKind::Boolean:
            lower_bool_order(lowering, r);
            break;
        case OrderKind::Set:
#ifdef GECODE_HAS_SET_VARS
            lower_set_order(lowering, r);
#endif
            break;
        }
    }

    namespace {

        /**
         * Post optional extremum record \a r of the present variables among
         * \a a, whose value is \a selected; an argument extremum or value also
         * selects a present position.
         */
        template <class VarArgs, class Var>
        void
        post_optional_extrema(Lowering& lowering, const ExtremaRecord& r, const VarArgs& a, Var selected,
                              const BoolVarArgs& present, IntPropLevel p) {
            Space& home = lowering.home;
            const bool argument =
                r.opcode == ModelExtremaOpcode::ArgMinimum || r.opcode == ModelExtremaOpcode::ArgMaximum;
            if (argument || r.opcode == ModelExtremaOpcode::ArgValue) {
                const int element_offset = r.opcode == ModelExtremaOpcode::ArgValue ? r.offset : -r.offset;
                element(home, a, lowering.ints[r.selector], element_offset, selected, p);
                element(home, present, lowering.ints[r.selector], element_offset, 1, p);
            }
            if (r.opcode == ModelExtremaOpcode::ArgValue)
                return;
            BoolVarArgs matches(a.size());
            const IntRelType weak =
                r.opcode == ModelExtremaOpcode::Minimum || r.opcode == ModelExtremaOpcode::ArgMinimum ? IRT_LQ : IRT_GQ;
            const IntRelType strict = weak == IRT_LQ ? IRT_LT : IRT_GR;
            const bool tiebreak = argument && (r.flags & ExtremaFlag::tiebreak);
            for (int i = 0; i < a.size(); i++) {
                matches[i] = BoolVar(home, 0, 1);
                rel(home, selected, weak, a[i], Reify(present[i], RM_IMP), p);
                BoolVar equal(home, 0, 1);
                rel(home, selected, IRT_EQ, a[i], Reify(equal, RM_EQV), p);
                rel(home, present[i], BOT_AND, equal, matches[i], p);
                if (tiebreak) {
                    BoolVar earlier(home, 0, 1), active(home, 0, 1);
                    rel(home, lowering.ints[r.selector], IRT_GR, r.offset + i, Reify(earlier, RM_EQV), p);
                    rel(home, present[i], BOT_AND, earlier, active, p);
                    rel(home, selected, strict, a[i], Reify(active, RM_IMP), p);
                }
            }
            rel(home, BOT_OR, matches, 1, p);
        }

        /**
         * Return \a selector, or a copy equal to it when it is also an element
         * of \a a. Native argmin and argmax reject a selector inside their
         * array, which aliasing or a user pass can create.
         */
        IntVar
        unshared_selector(Space& home, const IntVarArgs& a, IntVar selector) {
            if (!same(a, selector))
                return selector;
            IntVar copy(home, selector.min(), selector.max());
            rel(home, copy, IRT_EQ, selector, IPL_DOM);
            return copy;
        }

        /// Post integer extremum record \a r over \a a.
        void
        post_int_extrema(Lowering& lowering, const ExtremaRecord& r, const IntVarArgs& a, const BoolVarArgs& present,
                         IntPropLevel p) {
            Space& home = lowering.home;
            const IntVarArray& ints = lowering.ints;
            const bool tiebreak = (r.flags & ExtremaFlag::tiebreak) != 0;
            if (r.flags & ExtremaFlag::optional) {
                const IntVar selected =
                    (r.opcode == ModelExtremaOpcode::ArgMinimum || r.opcode == ModelExtremaOpcode::ArgMaximum)
                        ? IntVar(home, Int::Limits::min, Int::Limits::max)
                        : ints[r.result];
                post_optional_extrema(lowering, r, a, selected, present, p);
                return;
            }
            switch (r.opcode) {
            case ModelExtremaOpcode::Minimum:
                min(home, a, ints[r.result], p);
                break;
            case ModelExtremaOpcode::Maximum:
                max(home, a, ints[r.result], p);
                break;
            case ModelExtremaOpcode::ArgMinimum:
                argmin(home, a, r.offset, unshared_selector(home, a, ints[r.selector]), tiebreak, p);
                break;
            case ModelExtremaOpcode::ArgMaximum:
                argmax(home, a, r.offset, unshared_selector(home, a, ints[r.selector]), tiebreak, p);
                break;
            case ModelExtremaOpcode::ArgValue:
                element(home, a, ints[r.selector], r.offset, ints[r.result], p);
                break;
            }
        }

        /// Post Boolean extremum record \a r over \a a.
        void
        post_bool_extrema(Lowering& lowering, const ExtremaRecord& r, const BoolVarArgs& a, const BoolVarArgs& present,
                          IntPropLevel p) {
            Space& home = lowering.home;
            const IntVarArray& ints = lowering.ints;
            const BoolVarArray& bools = lowering.bools;
            const bool tiebreak = (r.flags & ExtremaFlag::tiebreak) != 0;
            if (r.flags & ExtremaFlag::optional) {
                const BoolVar selected =
                    (r.opcode == ModelExtremaOpcode::ArgMinimum || r.opcode == ModelExtremaOpcode::ArgMaximum)
                        ? BoolVar(home, 0, 1)
                        : bools[r.result];
                post_optional_extrema(lowering, r, a, selected, present, p);
                return;
            }
            switch (r.opcode) {
            case ModelExtremaOpcode::Minimum:
                rel(home, BOT_AND, a, bools[r.result], p);
                break;
            case ModelExtremaOpcode::Maximum:
                rel(home, BOT_OR, a, bools[r.result], p);
                break;
            case ModelExtremaOpcode::ArgMinimum:
                argmin(home, a, r.offset, ints[r.selector], tiebreak, p);
                break;
            case ModelExtremaOpcode::ArgMaximum:
                argmax(home, a, r.offset, ints[r.selector], tiebreak, p);
                break;
            case ModelExtremaOpcode::ArgValue:
                element(home, a, ints[r.selector], r.offset, bools[r.result], p);
                break;
            }
        }

    } // namespace

    void
    lower_extrema(Lowering& lowering, std::uint32_t index) {
        const ExtremaPools& e = lowering.store.globals->extrema;
        const ExtremaRecord& r = e.records[index];
        const int n = static_cast<int>(r.count);
        const IntPropLevel p = static_cast<IntPropLevel>(r.ipl);
        BoolVarArgs present;
        if (r.flags & ExtremaFlag::optional) {
            present = BoolVarArgs(n);
            for (int i = 0; i < n; i++)
                present[i] = lowering.bools[e.presences[r.first + i]];
            rel(lowering.home, BOT_OR, present, 1, p);
        }
        if (r.kind == ModelExtremaKind::Integer) {
            IntVarArgs a(n);
            for (int i = 0; i < n; i++)
                a[i] = lowering.ints[e.variables[r.first + i]];
            post_int_extrema(lowering, r, a, present, p);
        } else {
            BoolVarArgs a(n);
            for (int i = 0; i < n; i++)
                a[i] = lowering.bools[e.variables[r.first + i]];
            post_bool_extrema(lowering, r, a, present, p);
        }
    }

    namespace {

        /**
         * Post inter-distance \a r over \a x. A repeated unassigned variable
         * makes every positive separation unsatisfiable, so a constant one
         * fails and a variable one becomes zero. A separation variable inside
         * \a x is unshared, as native rejects that alias.
         */
        void
        post_inter_distance(Lowering& lowering, const DistanceRecord& r, IntVarArgs& x, IntPropLevel ipl) {
            Space& home = lowering.home;
            if (r.flags & DistanceFlag::constant_separation) {
                const int p = static_cast<int>(r.operand);
                if ((p < 0) || ((p > 0) && same(x))) {
                    home.fail();
                    return;
                }
                inter_distance(home, x, p, ipl);
                return;
            }
            IntVar p = lowering.ints[r.operand];
            if ((x.size() > 1) && same(x)) {
                rel(home, p, IRT_EQ, 0);
                return;
            }
            if ((x.size() > 1) && same(x, p)) {
                x << p;
                unshare(home, x);
                inter_distance(home, x.slice(0, 1, x.size() - 1), x[x.size() - 1], ipl);
                return;
            }
            inter_distance(home, x, p, ipl);
        }

    } // namespace

    void
    lower_distance(Lowering& lowering, std::uint32_t index) {
        const DistancePools& d = lowering.store.globals->distances;
        const DistanceRecord& r = d.records[index];
        const int n = static_cast<int>(r.count);
        const IntPropLevel ipl = static_cast<IntPropLevel>(r.ipl);
        IntVarArgs x(n);
        for (int i = 0; i < n; i++)
            x[i] = lowering.ints[d.variables[r.first + i]];
        switch (r.opcode) {
        case ModelDistanceOpcode::InterDistance:
            post_inter_distance(lowering, r, x, ipl);
            break;
        case ModelDistanceOpcode::MinimumDistance: {
            const IntVar z = lowering.ints[r.operand];
            const IntDistance& metric = d.metrics[r.metric];
            const MinDistancePropKind kind = static_cast<MinDistancePropKind>(r.organization);
            if (r.flags & DistanceFlag::requirements) {
                IntArgs requirements(n * n, &d.requirements[r.requirement_first]);
                minimum_distance(lowering.home, x, z, metric, requirements, ipl, kind);
            } else {
                minimum_distance(lowering.home, x, z, metric, ipl, kind);
            }
            break;
        }
        }
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
