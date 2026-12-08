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
#include <gecode/model/legalize-emitter.hpp>

#include <cstdint>
#include <span>
#include <utility>

#ifdef GECODE_HAS_SET_VARS

namespace Gecode::ModelDetail {

    namespace {

        /// The family that set-global limit messages name.
        constexpr const char* set_global_family = "set-global";

        /// Return \a a * \a b within the index limit.
        std::size_t
        checked_product(std::size_t a, std::size_t b, const char* what) {
            if (a && b > UINT32_MAX / a)
                index_exhausted(set_global_family, what);
            return a * b;
        }

        /// Append \a a \a relation \a b, reified by \a control unless it is no_control.
        void
        append_set_relation(LegalizeEmitter& out, std::uint32_t a, SetRelType relation, std::uint32_t b,
                            unsigned char ipl, std::uint32_t control = no_control) {
            SetModule& sets = *out.store().sets;
            out.room(sets.records.size(), 1, "set relation");
            const std::uint32_t index = next_index(sets.records);
            const bool controlled = control != no_control;
            sets.records.push_back({a, b, controlled ? control : 0U, 0, SetOpcode::Relation,
                                    static_cast<unsigned char>(relation), static_cast<unsigned char>(RM_EQV), ipl,
                                    static_cast<unsigned char>(controlled ? 1U : 0U), 0});
            emit_operation(out, index, OperationKind::Set);
        }

        /// Append a 0/1 integer channelled to Boolean \a b and return it.
        std::uint32_t
        append_channel(LegalizeEmitter& out, std::uint32_t b, unsigned char ipl) {
            const std::uint32_t integer = fresh_int(out, IntDomain{0, 1});
            CoreModule& core = *out.store().core;
            out.room(core.bool_ints.size(), 1, "channel");
            const std::uint32_t index = next_index(core.bool_ints);
            core.bool_ints.push_back({b, integer, static_cast<unsigned char>(BoolIntOpcode::Channel), 0, ipl, 0});
            emit_operation(out, index, OperationKind::Channel);
            return integer;
        }

        /// Append a fixed set variable over the literal set of \a r and return it.
        std::uint32_t
        append_fixed_set(LegalizeEmitter& out, const SetGlobalPools& raw, const SetGlobalRecord& r) {
            Store& s = out.store();
            SetModule& sets = *s.sets;
            const auto ranges = r.value_count / 2U;
            out.room(sets.bounds.size(), 2U * r.value_count, "set literal");
            out.room(sets.domains.size(), 1, "set variable");
            const std::uint32_t first = next_index(sets.bounds);
            sets.bounds.append(raw.values.begin() + r.value_first, raw.values.begin() + r.value_first + r.value_count);
            sets.bounds.append(raw.values.begin() + r.value_first, raw.values.begin() + r.value_first + r.value_count);
            std::uint64_t card64 = 0;
            for (std::uint32_t i = 0; i < ranges; i++)
                card64 += static_cast<std::uint64_t>(static_cast<std::int64_t>(raw.values[r.value_first + 2 * i + 1]) -
                                                     raw.values[r.value_first + 2 * i] + 1);
            if (card64 > Set::Limits::card)
                throw ModelLimitExceeded("Model::compile: set count literal cardinality exceeds limits");
            const auto card = static_cast<unsigned int>(card64);
            const std::uint32_t index =
                append_auxiliary(sets.domains, s.set_retained, SetDomain{first, ranges, ranges, card, card});
            compilation_check();
            return index;
        }

        /// Append the 0/1 indicator of \a set = \a value and return it.
        std::uint32_t
        append_set_indicator(LegalizeEmitter& out, std::uint32_t set, std::uint32_t value, unsigned char ipl) {
            const std::uint32_t b = fresh_bool(out);
            append_set_relation(out, set, SRT_EQ, value, ipl, b);
            return append_channel(out, b, ipl);
        }

        /// Append the 0/1 indicator of \a value in \a set and return it.
        std::uint32_t
        append_member_indicator(LegalizeEmitter& out, std::uint32_t set, int value, unsigned char ipl) {
            const std::uint32_t v = fresh_int(out, IntDomain{value, value});
            const std::uint32_t b = fresh_bool(out);
            SetModule& sets = *out.store().sets;
            out.room(sets.records.size(), 1, "membership");
            const std::uint32_t index = next_index(sets.records);
            sets.records.push_back({v, set, b, 0, SetOpcode::Member, static_cast<unsigned char>(SRT_SUB),
                                    static_cast<unsigned char>(RM_EQV), ipl, 1, 0});
            emit_operation(out, index, OperationKind::Set);
            return append_channel(out, b, ipl);
        }

        /**
         * Append count(\a indicators) relation \a result for \a r, where
         * \a result is a value when \a literal. A reified count counts into
         * a fresh integer and reifies the linear over it.
         */
        void
        append_set_count(LegalizeEmitter& out, std::span<const std::uint32_t> indicators, const SetGlobalRecord& r,
                         std::uint32_t result, bool literal) {
            Store& s = out.store();
            CountGlobalPools& counts = s.globals->count_globals;
            out.room(counts.variables.size(), indicators.size(), "count variable");
            out.room(counts.records.size(), 1, "count record");
            const std::uint32_t first = next_index(counts.variables);
            counts.variables.append(indicators.begin(), indicators.end());
            const bool controlled = (r.flags & SetGlobalFlag::reified) != 0;
            const std::uint32_t actual =
                controlled ? fresh_int(out, IntDomain{0, static_cast<int>(indicators.size())}) : result;
            const auto flags = static_cast<unsigned char>(
                CountGlobalFlag::constant_value | (!controlled && literal ? CountGlobalFlag::constant_result : 0U));
            const std::uint32_t count = next_index(counts.records);
            counts.records.push_back(
                {first, static_cast<std::uint32_t>(indicators.size()), 0, 0, 0, 1U, actual, CountGlobalKind::Count,
                 static_cast<unsigned char>(controlled ? std::to_underlying(IRT_EQ) : r.relation), flags, r.ipl});
            emit_operation(out, count, OperationKind::CountGlobal);
            if (!controlled)
                return;
            out.room(s.linear_terms.size(), literal ? 1U : 2U, "reified count term");
            out.room(s.linears.size(), 1, "reified count linear");
            out.room(s.core->reifications.size(), 1, "reified count record");
            const auto relation = static_cast<IntRelType>(r.relation);
            const std::uint32_t linear =
                literal ? out.append_linear({{actual, 1}}, relation, static_cast<int>(result), r.ipl)
                        : out.append_linear({{actual, 1}, {result, -1}}, relation, 0, r.ipl);
            const auto terminal = static_cast<unsigned char>((r.flags & SetGlobalFlag::control_literal_value) >>
                                                             SetGlobalFlag::control_literal_value_shift);
            std::uint32_t control = r.control;
            if (terminal) {
                out.room(s.bool_domains.size(), 1, "Boolean terminal");
                const unsigned char value = terminal == 2U ? 1U : 0U;
                control = out.fresh_bool(BoolDomain{value, value});
                compilation_check();
            }
            const std::uint32_t reified = out.append_reified(linear, control, static_cast<ReifyMode>(r.mode));
            emit_operation(out, reified, OperationKind::Reified);
        }

    } // namespace

    /*
     * Every set global over sets s is rewritten:
     * - pairwise distinct or disjoint: s[i] != s[j] or s[i] || s[j] for
     *   every pair i < j; pairwise equal: s[0] = s[i] for every i > 0.
     * - count of s[i] = v, for a set variable or literal v: count(b) relation
     *   result over 0/1 channels of b[i] <-> s[i] = v.
     * - gcc and gcc bounds: per value c, count(b) = card[c], or
     *   low[c] <= count(b) <= up[c], over 0/1 channels of b[i] <-> c in s[i];
     *   a closed cover adds s[i] subset of the cover.
     * - sum_pred(i, s) = total: total = sums[i] as an element over the
     *   precomputed sums of the sets.
     * A reified count counts into a fresh a and reifies the linear
     * a relation result.
     */
    void
    legalize_set_globals(Store& s) {
        if (!s.sets || s.sets->globals.records.empty())
            return;
        const auto& raw = s.sets->globals;
        LegalizeEmitter out(s, set_global_family);
        // The set globals are dropped at commit: every one is rewritten below.
        SetModule& sets = *s.sets;
        ensure_module(s.core);
        ensure_module(s.globals);
        LookupModule& lookups = ensure_module(s.lookups);
        out.reserve_operations(s.operations.size());
        // Scratch for the indicators of one count and the ranges of one closed cover.
        Pool<std::uint32_t> indicators;
        Pool<int> ranges;
        for (const auto& operation : s.operations) {
            if (operation.kind != OperationKind::SetGlobal) {
                out.keep(operation);
                continue;
            }
            assert(operation.index < raw.records.size());
            const auto& r = raw.records[operation.index];
            if (r.kind == SetGlobalKind::PairwiseDistinct || r.kind == SetGlobalKind::PairwiseDisjoint) {
                auto relation = r.kind == SetGlobalKind::PairwiseDistinct ? SRT_NQ : SRT_DISJOINT;
                // Check the quadratic expansions before emitting any of them.
                if (r.set_count > 1)
                    out.room(sets.records.size(), checked_product(r.set_count, r.set_count - 1, "pairwise") / 2,
                             "set relation");
                for (std::uint32_t i = 0; i < r.set_count; i++)
                    for (std::uint32_t j = i + 1; j < r.set_count; j++)
                        append_set_relation(out, raw.sets[r.set_first + i], relation, raw.sets[r.set_first + j], r.ipl);
                continue;
            }
            if (r.kind == SetGlobalKind::PairwiseEqual) {
                for (std::uint32_t i = 1; i < r.set_count; i++)
                    append_set_relation(out, raw.sets[r.set_first], SRT_EQ, raw.sets[r.set_first + i], r.ipl);
                continue;
            }
            if (r.kind == SetGlobalKind::Count) {
                const bool literal_set = (r.flags & SetGlobalFlag::constant_sets) != 0;
                const std::uint32_t width = r.set_count - (literal_set ? 0U : 1U);
                const auto value = literal_set ? append_fixed_set(out, raw, r) : raw.sets[r.set_first + width];
                indicators.clear();
                for (std::uint32_t i = 0; i < width; i++)
                    indicators.push_back(append_set_indicator(out, raw.sets[r.set_first + i], value, r.ipl));
                const bool literal_result = (r.flags & SetGlobalFlag::constant_result) != 0;
                append_set_count(out, indicators, r,
                                 literal_result ? static_cast<std::uint32_t>(raw.bounds[r.bound_first])
                                                : raw.integers[r.int_first],
                                 literal_result);
                continue;
            }
            if (r.kind == SetGlobalKind::Gcc || r.kind == SetGlobalKind::GccBounds) {
                out.room(sets.records.size(), checked_product(r.set_count, r.value_count, "GCC indicator"),
                         "membership");
                for (std::uint32_t c = 0; c < r.value_count; c++) {
                    indicators.clear();
                    for (std::uint32_t i = 0; i < r.set_count; i++)
                        indicators.push_back(append_member_indicator(out, raw.sets[r.set_first + i],
                                                                     raw.values[r.value_first + c], r.ipl));
                    if (r.kind == SetGlobalKind::Gcc) {
                        append_set_count(out, indicators, r, raw.integers[r.int_first + c], false);
                    } else {
                        auto lo = r;
                        lo.relation = static_cast<unsigned char>(IRT_GQ);
                        append_set_count(out, indicators, lo,
                                         static_cast<std::uint32_t>(raw.bounds[r.bound_first + 2 * c]), true);
                        auto up = r;
                        up.relation = static_cast<unsigned char>(IRT_LQ);
                        append_set_count(out, indicators, up,
                                         static_cast<std::uint32_t>(raw.bounds[r.bound_first + 2 * c + 1]), true);
                    }
                }
                if (r.flags & SetGlobalFlag::closed) {
                    ranges.clear();
                    for (std::uint32_t c = 0; c < r.value_count; c++) {
                        ranges.push_back(raw.values[r.value_first + c]);
                        ranges.push_back(raw.values[r.value_first + c]);
                    }
                    out.room(sets.bounds.size(), 2U * ranges.size(), "closed cover");
                    out.room(sets.domains.size(), 1, "closed cover set variable");
                    const std::uint32_t first = next_index(sets.bounds);
                    sets.bounds.append(ranges.begin(), ranges.end());
                    sets.bounds.append(ranges.begin(), ranges.end());
                    const std::uint32_t fixed =
                        append_auxiliary(sets.domains, s.set_retained,
                                         SetDomain{first, r.value_count, r.value_count, r.value_count, r.value_count});
                    compilation_check();
                    for (std::uint32_t i = 0; i < r.set_count; i++)
                        append_set_relation(out, raw.sets[r.set_first + i], SRT_SUB, fixed, r.ipl);
                }
                continue;
            }
            if (r.kind == SetGlobalKind::SumPred) {
                out.room(lookups.element_constants.size(), r.value_count, "sum_pred value");
                out.room(lookups.elements.size(), 1, "sum_pred record");
                const std::uint32_t first = next_index(lookups.element_constants);
                lookups.element_constants.append(raw.values.begin() + r.value_first,
                                                 raw.values.begin() + r.value_first + r.value_count);
                const std::uint32_t element = next_index(lookups.elements);
                lookups.elements.push_back({first, r.value_count, raw.integers[r.int_first],
                                            raw.integers[r.int_first + 1], 0, ModelElementPayloadKind::ConstantInt,
                                            r.ipl, 0, 0});
                emit_operation(out, element, OperationKind::Element);
                continue;
            }
            GECODE_NEVER;
        }
        compilation_check();
        out.commit([&]() noexcept { sets.globals = SetGlobalPools(); });
    }

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
