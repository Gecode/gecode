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
#include <gecode/model/legalize-emitter.hpp>

#include <cstdint>
#include <limits>
#include <utility>

namespace Gecode::ModelDetail {

    namespace {

        /// Whether the literal-controlled reified linear \a record still constrains anything.
        bool
        keeps_literal_reification(const ReifiedRecord& record) {
            const bool value = record.literal == 2;
            const ReifyMode mode = static_cast<ReifyMode>(record.mode);
            return (mode == RM_EQV) || (mode == RM_IMP && value) || (mode == RM_RIMP && !value);
        }

        /// Copy linear \a old_index of \a s to \a terms and \a linears, complemented if \a negate.
        std::uint32_t
        copy_linear(const Store& s, Pool<LinearTerm>& terms, Pool<LinearRecord>& linears, std::uint32_t old_index,
                    bool negate) {
            LinearRecord record = s.linears[old_index];
            if (negate)
                record.relation = static_cast<unsigned char>(complement(static_cast<IntRelType>(record.relation)));
            record.first = LegalizeEmitter::copy_span(terms, s.linear_terms, record.first, record.count);
            const std::uint32_t index = next_index(linears);
            linears.push_back(record);
            return index;
        }

    } // namespace

    /*
     * A reified linear whose control is a literal b becomes a plain linear:
     * the linear itself for EQV or IMP with b = 1, and its complemented
     * relation for EQV or RIMP with b = 0. IMP with b = 0 and RIMP with b = 1
     * hold trivially and are dropped.
     */
    void
    legalize_reification(Store& s) {
        LegalizeEmitter out(s);
        std::size_t retained_operations = 0, retained_linears = 0, retained_terms = 0, retained_reified = 0;
        for (const Operation& operation : s.operations) {
            std::uint32_t linear = 0;
            if (operation.kind == OperationKind::Linear) {
                linear = operation.index;
            } else if (operation.kind == OperationKind::Reified) {
                const ReifiedRecord& record = s.core->reifications[operation.index];
                if (record.literal && !keeps_literal_reification(record))
                    continue;
                linear = record.linear;
                retained_reified += record.literal == 0;
            } else {
                ++retained_operations;
                continue;
            }
            ++retained_linears;
            ++retained_operations;
            retained_terms += s.linears[linear].count;
        }

        Pool<LinearTerm> terms;
        Pool<LinearRecord> linears;
        Pool<ReifiedRecord> reifications;
        terms.reserve(retained_terms);
        linears.reserve(retained_linears);
        out.reserve_operations(retained_operations);
        reifications.reserve(retained_reified);
        for (const Operation& operation : s.operations) {
            if (operation.kind == OperationKind::Linear) {
                Operation kept = operation;
                kept.index = copy_linear(s, terms, linears, operation.index, false);
                out.keep(kept);
                continue;
            }
            if (operation.kind != OperationKind::Reified) {
                out.keep(operation);
                continue;
            }
            const ReifiedRecord& reified = s.core->reifications[operation.index];
            if (reified.literal == 0) {
                ReifiedRecord record = reified;
                record.linear = copy_linear(s, terms, linears, record.linear, false);
                Operation kept = operation;
                kept.index = next_index(reifications);
                reifications.push_back(record);
                out.keep(kept);
                continue;
            }
            const bool value = reified.literal == 2;
            const ReifyMode mode = static_cast<ReifyMode>(reified.mode);
            if (!keeps_literal_reification(reified))
                continue;
            const bool negate = (mode == RM_EQV && !value) || (mode == RM_RIMP && !value);
            out.emit(copy_linear(s, terms, linears, reified.linear, negate), OperationKind::Linear, operation.flags);
        }
        out.commit([&]() noexcept {
            s.linear_terms.swap(terms);
            s.linears.swap(linears);
            s.core->reifications.swap(reifications);
        });
    }

    namespace {

        /// Whether \a retained keeps \a variable; absent retention keeps all.
        bool
        is_retained(const ValuePtr<BitPool>& retained, std::uint32_t variable) {
            return !retained || (variable < retained->size() && (*retained)[variable]);
        }

        /**
         * The variable groups of a store, with each Boolean group followed by
         * a same-named integer group of the integers that its members'
         * Bool2Int records lower to. prepare() builds the new groups and
         * install() replaces the old ones without allocating.
         */
        class LoweredIntegerGroups {
        public:
            /// Build the rebuilt groups of \a s.
            void
            prepare(const Store& s) {
                if (!s.variable_metadata)
                    return;
                const std::uint32_t absent = std::numeric_limits<std::uint32_t>::max();
                Pool<std::uint32_t> lowered(s.bool_domains.size(), absent);
                for (const Operation& operation : s.operations) {
                    if (operation.kind != OperationKind::Bool2Int)
                        continue;
                    const BoolIntRecord& record = s.core->bool_ints[operation.index];
                    if ((record.operands & 3U) == 0 && record.boolean < lowered.size() &&
                        lowered[record.boolean] == absent)
                        lowered[record.boolean] = record.integer;
                }
                const Pool<VariableGroupRecord>& old = s.variable_metadata->groups;
                _groups.reserve(old.size() * 2U);
                for (const VariableGroupRecord& group : old) {
                    if (group.type != ModelVariableType::Boolean)
                        continue;
                    // The lowered integers are readable when the Booleans are and
                    // the user retained every lowered integer.
                    VariableGroupRecord booleans{group.name, ModelVariableType::Boolean, {}, group.readable};
                    VariableGroupRecord integers{group.name, ModelVariableType::Integer, {}, group.readable};
                    for (std::uint32_t variable : group.variables) {
                        const std::uint32_t mapped = variable < lowered.size() ? lowered[variable] : absent;
                        booleans.variables.push_back(variable);
                        if (mapped != absent) {
                            integers.variables.push_back(mapped);
                            integers.readable = integers.readable && is_retained(s.int_retained, mapped);
                        }
                    }
                    const bool has_integers = !integers.variables.empty();
                    _rebuilt.push_back(std::move(booleans));
                    if (has_integers)
                        _rebuilt.push_back(std::move(integers));
                    _counts.push_back(has_integers ? 2 : 1);
                }
                _prepared = true;
            }

            /// Replace the groups of \a s by the rebuilt ones.
            void
            // NOLINTNEXTLINE(bugprone-exception-escape): prepare() reserved _groups, so appends never allocate
            install(Store& s) noexcept {
                if (!_prepared)
                    return;
                std::size_t rebuilt = 0, count = 0;
                // _groups has room for every group, so the appends do not allocate.
                for (VariableGroupRecord& group : s.variable_metadata->groups) {
                    if (group.type != ModelVariableType::Boolean) {
                        _groups.push_back(std::move(group));
                        continue;
                    }
                    for (unsigned char i = 0; i < _counts[count]; i++)
                        _groups.push_back(std::move(_rebuilt[rebuilt++]));
                    count++;
                }
                s.variable_metadata->groups.swap(_groups);
            }

        private:
            Pool<VariableGroupRecord> _groups;
            /// The rebuilt groups of each Boolean group, in order.
            Pool<VariableGroupRecord> _rebuilt;
            /// How many rebuilt groups each Boolean group has.
            Pool<unsigned char> _counts;
            bool _prepared = false;
        };

    } // namespace

    /*
     * Each Bool2Int record x = b becomes a channel record between b and x,
     * and one over two equal literals is dropped. A Bool2Int over two
     * variables also records x as a view of b for lowering.
     */
    void
    legalize_bool2int(Store& s, Pool<Bool2IntView>& views) {
        if (!s.core)
            return;
        const bool needed = std::ranges::any_of(
            s.operations, [](const Operation& operation) { return operation.kind == OperationKind::Bool2Int; });
        if (!needed)
            return;
        LoweredIntegerGroups groups;
        groups.prepare(s);
        LegalizeEmitter out(s);
        std::size_t retained_operations = 0, retained_records = 0;
        for (const Operation& operation : s.operations) {
            if (operation.kind != OperationKind::Bool2Int && operation.kind != OperationKind::Channel) {
                ++retained_operations;
                continue;
            }
            const BoolIntRecord& record = s.core->bool_ints[operation.index];
            const bool both_literals = (record.operands & 3U) == 3U;
            // Both literals are stored as 32-bit patterns, so compare the patterns.
            const bool equal = record.boolean == record.integer;
            if (operation.kind == OperationKind::Bool2Int && both_literals && equal)
                continue;
            ++retained_operations;
            ++retained_records;
        }
        Pool<BoolIntRecord> records;
        out.reserve_operations(retained_operations);
        records.reserve(retained_records);
        for (const Operation& operation : s.operations) {
            if (operation.kind != OperationKind::Bool2Int && operation.kind != OperationKind::Channel) {
                out.keep(operation);
                continue;
            }
            BoolIntRecord record = s.core->bool_ints[operation.index];
            const bool both_literals = (record.operands & 3U) == 3U;
            // Both literals are stored as 32-bit patterns, so compare the patterns.
            const bool equal = record.boolean == record.integer;
            if (operation.kind == OperationKind::Bool2Int && both_literals && equal)
                continue;
            if (operation.kind == OperationKind::Bool2Int && (record.operands & 3U) == 0)
                views.push_back({record.integer, record.boolean});
            record.opcode = static_cast<unsigned char>(BoolIntOpcode::Channel);
            out.emit(next_index(records), OperationKind::Channel, operation.flags);
            records.push_back(record);
        }
        std::ranges::sort(views, [](const Bool2IntView& a, const Bool2IntView& b) {
            return a.integer < b.integer || (a.integer == b.integer && a.boolean < b.boolean);
        });
        views.truncate(std::ranges::unique(
                           views, [](const Bool2IntView& a, const Bool2IntView& b) { return a.integer == b.integer; })
                           .begin() -
                       views.begin());
        out.commit([&]() noexcept {
            groups.install(s);
            s.core->bool_ints.swap(records);
        });
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
