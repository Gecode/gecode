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
#include <gecode/model/lowering-internal.hpp>

#include <algorithm>
#include <limits>
#include <memory>
#include <type_traits>
#include <utility>

namespace Gecode::ModelDetail {

    void
    lower_set(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const IntVarArray& ints = lowering.ints;
        const SetVarArray& sets = lowering.sets;
        const SetModule& m = *lowering.store.sets;
        const SetRecord& r = m.records[index];
        const bool reified = (r.flags & SetFlag::reified) != 0;
        BoolVar control;
        if (reified)
            control = r.literal ? BoolVar(home, r.literal == 2, r.literal == 2) : lowering.bools[r.control];
        const ReifyMode mode = static_cast<ReifyMode>(r.mode);
        switch (r.opcode) {
        case SetOpcode::Relation: {
            const SetRelType relation = static_cast<SetRelType>(r.relation);
            if (reified)
                Gecode::rel(home, sets[r.left], relation, sets[r.right], Reify(control, mode));
            else
                Gecode::rel(home, sets[r.left], relation, sets[r.right]);
            break;
        }
        case SetOpcode::Member: {
            const SetRelType relation = static_cast<SetRelType>(r.relation);
            if (reified)
                Gecode::rel(home, ints[r.left], relation, sets[r.right], Reify(control, mode));
            else
                Gecode::rel(home, ints[r.left], relation, sets[r.right]);
            break;
        }
        case SetOpcode::Cardinality:
            if (reified)
                Gecode::cardinality(home, sets[r.left], ints[r.right], Reify(control, mode));
            else
                Gecode::cardinality(home, sets[r.left], ints[r.right]);
            break;
        case SetOpcode::Algebra:
            // Control is the result set.
            if (r.relation != symmetric_difference_relation) {
                Gecode::rel(home, sets[r.left], static_cast<SetOpType>(r.relation), sets[r.right], SRT_EQ,
                            sets[r.control]);
            } else {
                SetVar xy(home, IntSet::empty, IntSet(Set::Limits::min, Set::Limits::max));
                SetVar yx(home, IntSet::empty, IntSet(Set::Limits::min, Set::Limits::max));
                Gecode::rel(home, sets[r.left], SOT_MINUS, sets[r.right], SRT_EQ, xy);
                Gecode::rel(home, sets[r.right], SOT_MINUS, sets[r.left], SRT_EQ, yx);
                Gecode::rel(home, xy, SOT_UNION, yx, SRT_EQ, sets[r.control]);
            }
            break;
        case SetOpcode::Weights: {
            // Control addresses the auxiliary values and weights.
            IntSharedArray values(static_cast<int>(r.auxiliary));
            IntSharedArray weights(static_cast<int>(r.auxiliary));
            for (std::uint32_t i = 0; i < r.auxiliary; i++) {
                values[static_cast<int>(i)] = m.values[r.control + i];
                weights[static_cast<int>(i)] = m.weights[r.control + i];
            }
            Gecode::weights(home, values, weights, sets[r.left], ints[r.right]);
            break;
        }
        case SetOpcode::Singleton:
            Gecode::rel(home, ints[r.right], SRT_EQ, sets[r.left]);
            break;
        case SetOpcode::Minimum:
            if (reified)
                Gecode::min(home, sets[r.left], ints[r.right], Reify(control, mode));
            else
                Gecode::min(home, sets[r.left], ints[r.right]);
            break;
        case SetOpcode::Maximum:
            if (reified)
                Gecode::max(home, sets[r.left], ints[r.right], Reify(control, mode));
            else
                Gecode::max(home, sets[r.left], ints[r.right]);
            break;
        case SetOpcode::Domain: {
            // Right addresses the auxiliary ranges.
            const IntSet domain = r.auxiliary ? IntSet(reinterpret_cast<const int (*)[2]>(m.bounds.data() + r.right),
                                                       static_cast<int>(r.auxiliary))
                                              : IntSet::empty;
            Gecode::dom(home, sets[r.left], static_cast<SetRelType>(r.relation), domain, Reify(control, mode));
            break;
        }
        case SetOpcode::Mixed:
            Gecode::rel(home, sets[r.left], static_cast<IntRelType>(r.relation), ints[r.right], Reify(control, mode));
            break;
        case SetOpcode::ConvexHull:
            Gecode::convex(home, sets[r.left], sets[r.right]);
            break;
        case SetOpcode::Ite:
            // Auxiliary is the condition and control the result set.
            Gecode::ite(home, lowering.bools[r.auxiliary], sets[r.left], sets[r.right], sets[r.control]);
            break;
        }
    }

    namespace {

        /// Return the universe of set array record \a r: its b ranges at a.
        IntSet
        set_array_universe(const SetModule& m, const SetArrayRecord& r) {
            return range_set(m.array_bounds, static_cast<std::size_t>(r.a), r.b);
        }

        /// Return a new integer variable holding integer variable \a i of the
        /// lowering minus \a offset.
        IntVar
        zero_based(Lowering& lowering, unsigned int i, int offset) {
            Space& home = lowering.home;
            IntVar q(home, Int::Limits::min, Int::Limits::max);
            IntVarArgs v(2);
            v[0] = lowering.ints[i];
            v[1] = q;
            IntArgs a(2);
            a[0] = 1;
            a[1] = -1;
            linear(home, a, v, IRT_EQ, offset);
            return q;
        }

        /// Return the empty constant set, the padding entry of constant sets.
        IntSet
        empty_entry(Space&, const IntSetArgs&) {
            return IntSet::empty;
        }

        /// Return a new empty set variable, the padding entry of set variables.
        SetVar
        empty_entry(Space& home, const SetVarArgs&) {
            return SetVar(home, IntSet::empty, IntSet::empty);
        }

        /// Return \a x after \a count empty entries. Empty set variable entries
        /// share one variable.
        template <class Sets>
        Sets
        pad_front(Space& home, const Sets& x, int count) {
            const typename Sets::value_type empty = empty_entry(home, x);
            Sets padded(count + x.size());
            for (int i = 0; i < count; i++)
                padded[i] = empty;
            for (int i = 0; i < x.size(); i++)
                padded[count + i] = x[i];
            return padded;
        }

        /// Post set element \a r over \a x. A positive offset k <= |x| pads x
        /// with k empty sets so the selector keeps its holes; other nonzero
        /// offsets go through a shifted copy.
        template <class Sets>
        void
        post_set_element(Lowering& lowering, const SetArrayRecord& r, const Sets& x) {
            Space& home = lowering.home;
            const IntVarArray& ints = lowering.ints;
            const SetVar& result = lowering.sets[r.result];
            if (r.flags & SetArrayFlag::row_selector) {
                const IntVar column = r.offset == 0 ? ints[r.selector] : zero_based(lowering, r.selector, r.offset);
                const IntVar row = r.offset2 == 0 ? ints[r.selector2] : zero_based(lowering, r.selector2, r.offset2);
                Gecode::element(home, x, column, static_cast<int>(r.width), row, static_cast<int>(r.height), result);
                return;
            }
            if ((r.offset > 0) && (r.offset <= x.size())) {
                rel(home, ints[r.selector], IRT_GQ, r.offset);
                Gecode::element(home, pad_front(home, x, r.offset), ints[r.selector], result);
                return;
            }
            const IntVar index = r.offset == 0 ? ints[r.selector] : zero_based(lowering, r.selector, r.offset);
            Gecode::element(home, x, index, result);
        }

        SetVar zero_based_positions(Space& home, SetVar positions, int offset, int n);

        /**
         * Post the selection of set array record \a r over \a x, which are
         * set variables or constant sets. An offset k selects x[i - k] for i in
         * the selector. For k <= |x| it is posted as the native selection over
         * k empty sets in front of \a x with the selector disjoint from 0..k-1,
         * otherwise over a zero-based copy of the selector.
         */
        template <class Sets>
        void
        post_set_select(Lowering& lowering, const SetArrayRecord& r, const Sets& x) {
            Space& home = lowering.home;
            const SetVar& selector = lowering.sets[r.selector];
            const SetVar& result = lowering.sets[r.result];
            const IntSet universe = set_array_universe(*lowering.store.sets, r);
            const auto op = static_cast<SetOpType>(r.op);
            if (r.offset == 0) {
                Gecode::element(home, op, x, selector, result, universe);
                return;
            }
            if (r.offset > x.size()) {
                const SetVar positions = zero_based_positions(home, selector, r.offset, x.size());
                Gecode::element(home, op, x, positions, result, universe);
                return;
            }
            dom(home, selector, SRT_DISJOINT, IntSet(0, r.offset - 1));
            Gecode::element(home, op, pad_front(home, x, r.offset), selector, result, universe);
        }

        /// Post optional set array record \a r over the sets \a x, of which
        /// only the present ones take part.
        void
        post_optional_set_array(Lowering& lowering, const SetArrayRecord& r, const SetVarArgs& x) {
            Space& home = lowering.home;
            const SetModule& m = *lowering.store.sets;
            BoolVarArgs present(static_cast<int>(r.count));
            for (int i = 0; i < present.size(); i++)
                present[i] = lowering.bools[m.array_presences[r.presence_first + static_cast<std::uint32_t>(i)]];
            if (r.kind == SetArrayKind::Member) {
                BoolVarArgs active(static_cast<int>(r.count));
                for (int i = 0; i < active.size(); i++) {
                    BoolVar equal(home, 0, 1);
                    rel(home, x[i], SRT_EQ, lowering.sets[r.selector], Reify(equal, RM_EQV));
                    active[i] = BoolVar(home, 0, 1);
                    rel(home, BOT_AND, BoolVarArgs({present[i], equal}), active[i]);
                }
                rel(home, BOT_OR, active, 1);
                return;
            }
            if (r.kind == SetArrayKind::Precede) {
                BoolVar seen(home, 0, 0);
                for (int i = 0; i < present.size(); i++) {
                    BoolVar has_before(home, 0, 1), has_after(home, 0, 1), not_before(home, 0, 1),
                        not_after(home, 0, 1), active_before(home, 0, 1), active_after(home, 0, 1);
                    dom(home, x[i], SRT_SUP, r.a, Reify(has_before, RM_EQV));
                    dom(home, x[i], SRT_SUP, r.b, Reify(has_after, RM_EQV));
                    rel(home, has_before, IRT_NQ, not_before);
                    rel(home, has_after, IRT_NQ, not_after);
                    rel(home, BOT_AND, BoolVarArgs({present[i], has_before, not_after}), active_before);
                    rel(home, BOT_AND, BoolVarArgs({present[i], has_after, not_before}), active_after);
                    rel(home, active_after, IRT_LQ, seen);
                    BoolVar next(home, 0, 1);
                    rel(home, BOT_OR, BoolVarArgs({seen, active_before}), next);
                    seen = next;
                }
                return;
            }
            // Only member and precede postings record optional sets.
            GECODE_NEVER;
        }

        /**
         * Post that each set of \a x has \a cardinality elements and that any
         * two share at most one. Native atmost_one ignores the cardinality for
         * fewer than two sets and requires a cardinality above one, where the
         * intersection bound holds anyway.
         */
        void
        post_atmost_one(Space& home, const SetVarArgs& x, unsigned int cardinality) {
            if ((x.size() < 2) || (cardinality <= 1)) {
                for (auto xi : x)
                    Gecode::cardinality(home, xi, cardinality, cardinality);
                return;
            }
            Gecode::atmost_one(home, x, cardinality);
        }

    } // namespace

    void
    lower_set_array(Lowering& lowering, std::uint32_t index) {
        Space& home = lowering.home;
        const SetVarArray& sets = lowering.sets;
        const SetModule& m = *lowering.store.sets;
        const SetArrayRecord& r = m.array_records[index];
        if ((r.count == 0) && (r.kind == SetArrayKind::Member)) {
            home.fail();
            return;
        }
        SetVarArgs x(static_cast<int>(r.count));
        for (std::uint32_t i = 0; i < r.count; i++)
            x[static_cast<int>(i)] = sets[m.array_sets[r.first + i]];
        IntSetArgs c(static_cast<int>(r.literal_count));
        for (std::uint32_t i = 0; i < r.literal_count; i++) {
            const SetDomain& d = m.array_literals[r.literal_first + i];
            c[static_cast<int>(i)] = range_set(m.array_bounds, d.first, static_cast<int>(d.lub_ranges));
        }
        if (r.flags & SetArrayFlag::optional) {
            post_optional_set_array(lowering, r, x);
            return;
        }
        switch (r.kind) {
        case SetArrayKind::Member: {
            BoolVarArgs bs(static_cast<int>(r.count));
            for (int i = 0; i < bs.size(); i++) {
                bs[i] = BoolVar(home, 0, 1);
                rel(home, x[i], SRT_EQ, sets[r.selector], Reify(bs[i], RM_EQV));
            }
            rel(home, BOT_OR, bs, 1);
            break;
        }
        case SetArrayKind::Precede:
            Gecode::precede(home, x, r.a, r.b);
            break;
        case SetArrayKind::ElementVar:
            post_set_element(lowering, r, x);
            break;
        case SetArrayKind::ElementConst:
            post_set_element(lowering, r, c);
            break;
        case SetArrayKind::SelectVar:
            post_set_select(lowering, r, x);
            break;
        case SetArrayKind::SelectConst:
            post_set_select(lowering, r, c);
            break;
        case SetArrayKind::Union:
        case SetArrayKind::Intersect: {
            if (r.count == 0) {
                // The intersection of no sets is the universe.
                dom(home, sets[r.result], SRT_EQ,
                    r.kind == SetArrayKind::Union ? IntSet::empty : IntSet(Set::Limits::min, Set::Limits::max));
                break;
            }
            Gecode::rel(home, r.kind == SetArrayKind::Union ? static_cast<SetOpType>(r.op) : SOT_INTERSECTION, x,
                        sets[r.result]);
            break;
        }
        case SetArrayKind::Convex:
            Gecode::convex(home, x[0]);
            break;
        case SetArrayKind::Sequence:
            Gecode::sequence(home, x);
            break;
        case SetArrayKind::SequenceUnion:
            Gecode::sequence(home, x, sets[r.selector]);
            break;
        case SetArrayKind::AtmostOne:
            post_atmost_one(home, x, static_cast<unsigned int>(r.a));
            break;
        }
    }

    namespace {

        /// Return a set of the positions 0 to \a n - 1 that holds i exactly
        /// when \a positions holds i + \a offset, and \a positions itself for
        /// a zero offset.
        SetVar
        zero_based_positions(Space& home, SetVar positions, int offset, int n) {
            if (offset == 0)
                return positions;
            dom(home, positions, SRT_SUB, IntSet(offset, offset + n - 1));
            BoolVarArgs bits(n);
            for (int i = 0; i < n; i++) {
                bits[i] = BoolVar(home, 0, 1);
                dom(home, positions, SRT_SUP, offset + i, Reify(bits[i], RM_EQV));
            }
            SetVar zero_based(home, IntSet::empty, IntSet(0, n - 1));
            Gecode::channel(home, bits, zero_based);
            return zero_based;
        }

        /// Post that \a selected is the union of the integers \a iv at the
        /// positions it holds, which start at the first offset of \a r.
        void
        post_range_channel(Lowering& lowering, const SetChannelRecord& r, const IntVarArgs& iv) {
            Space& home = lowering.home;
            const SetVarArray& sets = lowering.sets;
            if (iv.size() == 0) {
                dom(home, sets[r.selector], SRT_EQ, IntSet::empty);
                dom(home, sets[r.result], SRT_EQ, IntSet::empty);
                return;
            }
            element(home, SOT_UNION, iv, zero_based_positions(home, sets[r.selector], r.first_offset, iv.size()),
                    sets[r.result]);
        }

        /// Post the channel between the Booleans \a bv and the set selector of
        /// \a r, whose first element is the first offset.
        void
        post_bool_set_channel(Lowering& lowering, const SetChannelRecord& r, BoolVarArgs& bv, IntPropLevel p) {
            Space& home = lowering.home;
            const SetVar& selector = lowering.sets[r.selector];
            if (bv.size() == 0) {
                dom(home, selector, SRT_EQ, IntSet::empty);
                return;
            }
            unshare(home, bv, p);
            if (r.first_offset == 0) {
                Gecode::channel(home, bv, selector);
                return;
            }
            IntSet allowed(r.first_offset, r.first_offset + bv.size() - 1);
            dom(home, selector, SRT_SUB, allowed);
            for (int i = 0; i < bv.size(); i++)
                dom(home, selector, SRT_SUP, r.first_offset + i, Reify(bv[i], RM_EQV));
        }

        /// Post that integer \a iv[i] takes position j exactly when set
        /// \a sv[j] contains i, with the first and second offsets of \a r.
        /// Zero offsets post the native channel.
        void
        post_int_set_channel(Lowering& lowering, const SetChannelRecord& r, IntVarArgs& iv, const SetVarArgs& sv,
                             IntPropLevel p) {
            Space& home = lowering.home;
            if (r.first_offset == 0 && r.second_offset == 0) {
                Gecode::channel(home, iv, sv);
                return;
            }
            if (sv.size() == 0) {
                if (iv.size())
                    home.fail();
                return;
            }
            if (iv.size() == 0) {
                for (auto si : sv)
                    dom(home, si, SRT_EQ, IntSet::empty);
                return;
            }
            dom(home, iv, IntSet(r.second_offset, r.second_offset + sv.size() - 1), p);
            IntSet indexes(r.first_offset, r.first_offset + iv.size() - 1);
            for (auto si : sv)
                dom(home, si, SRT_SUB, indexes);
            for (int i = 0; i < iv.size(); i++)
                for (int j = 0; j < sv.size(); j++) {
                    BoolVar b(home, 0, 1);
                    rel(home, iv[i], IRT_EQ, r.second_offset + j, Reify(b, RM_EQV), p);
                    dom(home, sv[j], SRT_SUP, r.first_offset + i, Reify(b, RM_EQV));
                }
        }

        /// Post that set \a av[i] contains j exactly when set \a sv[j]
        /// contains i, with the first and second offsets of \a r. Zero
        /// offsets post the native channel.
        void
        post_set_inverse_channel(Lowering& lowering, const SetChannelRecord& r, const SetVarArgs& av,
                                 const SetVarArgs& sv) {
            Space& home = lowering.home;
            if (r.first_offset == 0 && r.second_offset == 0) {
                Gecode::channel(home, av, sv);
                return;
            }
            if (av.size() == 0) {
                for (auto si : sv)
                    dom(home, si, SRT_EQ, IntSet::empty);
                return;
            }
            if (sv.size() == 0) {
                for (auto ai : av)
                    dom(home, ai, SRT_EQ, IntSet::empty);
                return;
            }
            IntSet yd(r.second_offset, r.second_offset + sv.size() - 1),
                xd(r.first_offset, r.first_offset + av.size() - 1);
            for (auto ai : av)
                dom(home, ai, SRT_SUB, yd);
            for (auto si : sv)
                dom(home, si, SRT_SUB, xd);
            for (int i = 0; i < av.size(); i++)
                for (int j = 0; j < sv.size(); j++) {
                    BoolVar b(home, 0, 1);
                    dom(home, av[i], SRT_SUP, r.second_offset + j, Reify(b, RM_EQV));
                    dom(home, sv[j], SRT_SUP, r.first_offset + i, Reify(b, RM_EQV));
                }
        }

        /// Post native roots for \a r: the integers \a iv lie in
        /// 0..max(lub(result)), as in MiniModel roots.
        void
        post_native_roots_channel(Lowering& lowering, const SetChannelRecord& r, const IntVarArgs& iv) {
            Space& home = lowering.home;
            const SetVarArray& sets = lowering.sets;
            if (iv.size() == 0) {
                dom(home, sets[r.selector], SRT_EQ, IntSet::empty);
                return;
            }
            if (sets[r.result].lub_max() < 0) {
                home.fail();
                return;
            }
            SetVarArgs inverse(home, sets[r.result].lub_max() + 1, IntSet::empty, 0, iv.size() - 1);
            Gecode::channel(home, iv, inverse);
            element(home, SOT_UNION, inverse, sets[r.result], sets[r.selector]);
        }

        /// Post MiniZinc roots for \a r through the integer-set channel, sized to
        /// lub(result) plus one free value so no integer value is removed.
        /// Negative values are unsupported.
        void
        post_exact_roots_channel(Lowering& lowering, const SetChannelRecord& r, const IntVarArgs& iv, IntPropLevel p) {
            Space& home = lowering.home;
            const SetVar selector = lowering.sets[r.selector], result = lowering.sets[r.result];
            if (iv.size() == 0 || result.lub_size() == 0) {
                dom(home, selector, SRT_EQ, IntSet::empty);
                return;
            }
            const int free_value = result.lub_max() + 1;
            IntVarArgs values(iv.size());
            for (int i = 0; i < iv.size(); i++) {
                if (iv[i].max() < free_value) {
                    values[i] = iv[i];
                    continue;
                }
                values[i] = IntVar(home, std::min(iv[i].min(), free_value), free_value);
                Gecode::min(home, iv[i], IntVar(home, free_value, free_value), values[i], p);
            }
            SetVar positions = zero_based_positions(home, selector, r.first_offset, iv.size());
            if (positions.varimp() == result.varimp()) {
                // The union element misses solutions when its selector is its result
                SetVar copy(home, IntSet::empty, IntSet(0, iv.size() - 1));
                rel(home, copy, SRT_EQ, positions);
                positions = copy;
            }
            SetVarArgs inverse(home, free_value + 1, IntSet::empty, 0, iv.size() - 1);
            Gecode::channel(home, values, inverse);
            element(home, SOT_UNION, inverse, result, positions);
        }

    } // namespace

    void
    lower_set_channel(Lowering& lowering, std::uint32_t index) {
        const SetModule& m = *lowering.store.sets;
        const SetChannelRecord& r = m.channel_records[index];
        const auto p = static_cast<IntPropLevel>(r.ipl);
        IntVarArgs iv(static_cast<int>(r.first_count));
        BoolVarArgs bv(static_cast<int>(r.first_count));
        SetVarArgs av(static_cast<int>(r.first_count)), sv(static_cast<int>(r.second_count));
        if (r.kind == SetChannelKind::BoolSet)
            for (int i = 0; i < bv.size(); i++)
                bv[i] = lowering.bools[m.channel_bools[r.first + static_cast<std::uint32_t>(i)]];
        else if (r.kind == SetChannelKind::SetInverse)
            for (int i = 0; i < av.size(); i++)
                av[i] = lowering.sets[m.channel_sets[r.first + static_cast<std::uint32_t>(i)]];
        else
            for (int i = 0; i < iv.size(); i++)
                iv[i] = lowering.ints[m.channel_ints[r.first + static_cast<std::uint32_t>(i)]];
        for (int i = 0; i < sv.size(); i++)
            sv[i] = lowering.sets[m.channel_sets[r.second + static_cast<std::uint32_t>(i)]];
        switch (r.kind) {
        case SetChannelKind::Sorted:
            Gecode::channel_sorted(lowering.home, iv, lowering.sets[r.selector]);
            break;
        case SetChannelKind::BoolSet:
            post_bool_set_channel(lowering, r, bv, p);
            break;
        case SetChannelKind::IntSet:
            post_int_set_channel(lowering, r, iv, sv, p);
            break;
        case SetChannelKind::SetInverse:
            post_set_inverse_channel(lowering, r, av, sv);
            break;
        case SetChannelKind::Range:
            post_range_channel(lowering, r, iv);
            break;
        case SetChannelKind::Roots:
            if (r.sizing == RootsSizing::Native)
                post_native_roots_channel(lowering, r, iv);
            else
                post_exact_roots_channel(lowering, r, iv, p);
            break;
        }
    }

    void
    lower_set_order(Lowering& lowering, const OrderRecord& r) {
        Space& home = lowering.home;
        const OrderPools& o = lowering.store.globals->orders;
        SetVarArgs x(static_cast<int>(r.count)), y(static_cast<int>(r.second_count));
        for (int i = 0; i < x.size(); i++)
            x[i] = lowering.sets[o.sets[r.first + static_cast<std::uint32_t>(i)]];
        if (r.opcode == OrderOpcode::Increasing || r.opcode == OrderOpcode::Decreasing) {
            const SetRelType relation = r.opcode == OrderOpcode::Increasing ? SRT_LQ : SRT_GQ;
            for (int i = 1; i < x.size(); i++)
                rel(home, x[i - 1], relation, x[i]);
            return;
        }
        for (int i = 0; i < y.size(); i++)
            y[i] = lowering.sets[o.sets[r.second_first + static_cast<std::uint32_t>(i)]];
        post_lex(home, x, y, r.opcode == OrderOpcode::LexLess ? LexOrder::Strict : LexOrder::NonStrict, SRT_LT, SRT_EQ,
                 static_cast<IntPropLevel>(r.ipl));
    }

    namespace {

        /// Decode the set value selection or assignment \a selection;
        /// \a states holds its generator and \a functions its value and
        /// commit functions.
        template <class ValBranch>
        ValBranch
        decode_set_value_selector(unsigned char selection, BranchStateCursor& states,
                                  const BranchFunctions<SetVar>& functions) {
            const auto select = static_cast<ValBranch::Select>(value_code(selection));
            if constexpr (std::is_same_v<ValBranch, SetValBranch>) {
                if (is_solution_selection(select)) {
                    assert(functions.solution_values);
                    const auto fallback = static_cast<unsigned char>(solution_fallback(select));
                    return SetValBranch(functions.solution_values,
                                        decode_set_value_selector<SetValBranch>(fallback, states, functions));
                }
            }
            if (select == ValBranch::SEL_VAL_COMMIT)
                return ValBranch(functions.value, functions.commit);
            if (set_value_state(selection) == BranchStateKind::Seed)
                return ValBranch(select, states.generator());
            return ValBranch(select);
        }

    } // namespace

    void
    lower_set_branch(Lowering& lowering, std::uint32_t index) {
        const SetModule& m = *lowering.store.sets;
        const SetBranchRecord& record = m.branches[index];
        if (record.count > static_cast<std::uint32_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("ModelSpace: set branch has too many arguments");
        SetVarArgs variables(static_cast<int>(record.count));
        for (int i = 0; i < variables.size(); i++)
            variables[i] = lowering.sets[m.branch_variables[record.first + i]];
        const BranchFunctions<SetVar>& functions = lowered_branch_functions<SetVar>(lowering.store, index);
        BranchStateCursor states(lowering.store.branch_states.get(), record.state_index, lowering.random);
        // The variable selectors come before the value selector.
        TieBreak<SetVarBranch> variable_selection =
            decode_var_branch<SetVarBranch>(record.variable_selections, record.variable_count, states, functions);
        if (is_assignment(record.value_selection)) {
            assert(!record.completion && !branch_symmetries<SetVar>(lowering.store, index));
            const SetAssign values = decode_set_value_selector<SetAssign>(record.value_selection, states, functions);
            assign(lowering.home, variables, variable_selection, values, functions.filter, functions.print);
            return;
        }
        SetValBranch value_selection =
            decode_set_value_selector<SetValBranch>(record.value_selection, states, functions);
        const BranchSymmetries* symmetries = branch_symmetries<SetVar>(lowering.store, index);
        assert(!record.completion || !symmetries);
        if (record.completion)
            add_completion(lowering.home, variables, variable_selection, value_selection);
        else if (symmetries)
            branch(lowering.home, variables, variable_selection, value_selection,
                   native_symmetries(*symmetries, variables), functions.filter, functions.print);
        else
            branch(lowering.home, variables, variable_selection, value_selection, functions.filter, functions.print);
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
