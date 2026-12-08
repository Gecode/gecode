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
#include <gecode/model.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <climits>
#include <cstdint>

namespace Test::Model {

    using namespace Gecode;
    using namespace Gecode::ModelDetail;
    using ModelSupport::check;

    namespace {
        /// Whether require_index_room(size, add, "x", limit) throws.
        bool
        room_throws(std::size_t size, std::uint64_t add, std::uint64_t limit = UINT32_MAX) {
            try {
                require_index_room(size, add, "x", limit);
                return false;
            } catch (const ModelLimitExceeded&) {
                return true;
            }
        }

        /// Whether \a pool holds exactly \a expected.
        bool
        holds(const Pool<int>& pool, std::initializer_list<int> expected) {
            return pool.size() == expected.size() && std::equal(pool.begin(), pool.end(), expected.begin());
        }

        /// Whether adding \a count to \a sizes throws and leaves every size unchanged.
        bool
        sort_by_add_rejected(SortByLegalizationSizes sizes, std::uint32_t count) {
            const SortByLegalizationSizes before = sizes;
            try {
                sizes.add(count);
                return false;
            } catch (const ModelLimitExceeded&) {
                // Expected
            }
            return sizes.int_domains == before.int_domains && sizes.order_integers == before.order_integers &&
                   sizes.element_variables == before.element_variables &&
                   sizes.element_records == before.element_records && sizes.operations == before.operations;
        }
    } // namespace

    class LegalizeEmitterSpans : public Test::Base {
    public:
        LegalizeEmitterSpans() : Test::Base("Model::Compile::Legalize::Emitter::Spans") {}
        bool
        run() override {
            constexpr std::size_t max = UINT32_MAX;
            if (room_throws(max - 3, 3) || !room_throws(max - 2, 3) || room_throws(max, 0) || room_throws(0, max) ||
                !room_throws(0, UINT64_MAX))
                return false;
            // A limit below u32, as compact cumulatives use.
            if (room_throws(INT_MAX - 1, 1, INT_MAX) || !room_throws(INT_MAX, 1, INT_MAX))
                return false;
            constexpr std::size_t size = 10;
            if (!valid_span(0, 0, 0) || !valid_span(size, 0, size) || valid_span(size + 1, 0, size) ||
                valid_span(1, UINT64_MAX, size) || !valid_span(2, size - 2, size) || valid_span(2, size - 1, size))
                return false;
            // A full pool grows while it copies from itself.
            Pool<int> full;
            full.reserve(8);
            for (int i = 1; i <= 8; i++)
                full.push_back(i);
            if (full.capacity() != full.size() || next_index(full) != 8 ||
                LegalizeEmitter::copy_span(full, full, 2, 4) != 8 || !holds(full, {1, 2, 3, 4, 5, 6, 7, 8, 3, 4, 5, 6}))
                return false;
            // With spare capacity the copy stays in place.
            Pool<int> spare;
            spare.reserve(16);
            spare.append(full.begin(), full.begin() + 8);
            if (LegalizeEmitter::copy_span(spare, spare, 2, 4) != 8 ||
                !holds(spare, {1, 2, 3, 4, 5, 6, 7, 8, 3, 4, 5, 6}))
                return false;
            if (LegalizeEmitter::copy_span(spare, spare, 0, spare.size()) != 12 || spare.size() != 24 ||
                spare[12] != 1 || spare[23] != 6)
                return false;
            Pool<int> target = {9};
            return LegalizeEmitter::copy_span(target, full, 8, 2) == 1 && holds(target, {9, 3, 4});
        }
    } legalize_emitter_spans;

    /*
     * Size guards: legalizers that size their output from a record reject a
     * size that does not fit before they allocate. Public posting cannot reach
     * these limits at feasible sizes, so the tests call the guards directly.
     */
    class LegalizeSizeGuardsSortBy : public Test::Base {
    public:
        LegalizeSizeGuardsSortBy() : Test::Base("Model::Compile::Legalize::SizeGuards::SortBy") {}
        bool
        run() override {
            constexpr std::size_t u32 = UINT32_MAX;
            constexpr std::size_t imax = INT_MAX;
            SortByLegalizationSizes exact = {imax - 1, u32 - 2, u32 - 1, u32 - 1, u32 - 1};
            exact.add(1);
            if (!check(exact.int_domains == imax && exact.order_integers == u32 && exact.element_variables == u32 &&
                           exact.element_records == u32 && exact.operations == u32,
                       "a sort_by that exactly fills every limit is accepted"))
                return false;
            if (!check(sort_by_add_rejected({imax, 0, 0, 0, 0}, 1) && sort_by_add_rejected({0, u32 - 1, 0, 0, 0}, 1) &&
                           sort_by_add_rejected({0, 0, u32, 0, 0}, 1) && sort_by_add_rejected({0, 0, 0, u32, 0}, 1) &&
                           sort_by_add_rejected({0, 0, 0, 0, u32}, 1),
                       "a sort_by beyond any one limit is rejected without changing the sizes"))
                return false;
            SortByLegalizationSizes cumulative = {imax - 2, 0, 0, 0, 0};
            cumulative.add(1);
            return check(sort_by_add_rejected(cumulative, 2), "earlier additions count towards the limit");
        }
    } legalize_size_guards_sort_by;

} // namespace Test::Model

// STATISTICS: test-model
