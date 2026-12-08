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
#include <gecode/model/posting-internal.hpp>
#include <algorithm>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    namespace {
        /// The end variables of rectangles along the x and y axes, borrowed
        /// from the caller.
        struct RectangleEnds {
            std::span<const IntRef> x;
            std::span<const IntRef> y;
        };

        void
        record_bin_packing(Model& model, std::span<const IntRef> loads, std::span<const IntRef> bins,
                           const IntArgs& weights, std::optional<std::span<const BoolRef>> presences, int offset,
                           IntPropLevel ipl) {
            const char* where = presences ? "binpacking(Model,optional)" : "binpacking(Model)";
            auto& s = construction_store(Access::store(model), where);
            const std::size_t n = bins.size();
            if (std::cmp_not_equal(n, weights.size()) || (presences && presences->size() != n))
                throw Int::ArgumentSizeMismatch(where);
            if (n > UINT32_MAX || loads.size() > UINT32_MAX || loads.size() > UINT32_MAX - n)
                throw ModelLimitExceeded(std::string(where) + ": too many entries");
            validate_propagation_level(ipl, where);
            if (!loads.empty())
                Int::Limits::check(static_cast<long long>(offset) + static_cast<long long>(loads.size() - 1U), where);
            for (auto x : loads)
                validate_int(s, x.id(), where);
            for (std::size_t i = 0; i < n; i++) {
                validate_int(s, bins[i].id(), where);
                Int::Limits::nonnegative(weights[static_cast<int>(i)], where);
                if (presences)
                    validate_bool(s, (*presences)[i].id(), where);
            }
            ModelDetail::StoreEdit edit(s, where);
            auto& packing = edit.family(s.scheduling).packing;
            const std::uint32_t variable_first = edit.reserve(packing.variables, loads.size() + n);
            for (auto x : loads)
                packing.variables.push_back(handle_index(x.id()));
            for (auto x : bins)
                packing.variables.push_back(handle_index(x.id()));
            const std::uint32_t value_first = edit.reserve(packing.values, n);
            for (int x : weights)
                packing.values.push_back(x);
            const std::uint32_t presence_first = edit.reserve(packing.presences, presences ? n : 0);
            if (presences)
                for (auto x : *presences)
                    packing.presences.push_back(handle_index(x.id()));
            const std::uint32_t record = edit.reserve(packing.records, 1);
            packing.records.push_back({variable_first, value_first, presence_first,
                                       static_cast<std::uint32_t>(loads.size()), static_cast<std::uint32_t>(n), offset,
                                       presences ? ModelDetail::PackingKind::OptionalBinPackingLoad
                                                 : ModelDetail::PackingKind::BinPackingLoad,
                                       static_cast<unsigned char>(ipl)});
            (void)edit.append_operation(ModelDetail::OperationKind::Packing, record);
            edit.commit();
        }

        ModelBinPackingConflicts
        record_multidimensional(Model& model, int dimensions, std::span<const IntRef> loads,
                                std::span<const IntRef> bins, const IntArgs& sizes, const IntArgs& capacities,
                                IntPropLevel ipl) {
            const char* where = "binpacking(Model,multidimensional)";
            auto& s = construction_store(Access::store(model), where);
            if (dimensions <= 0)
                throw ModelInvalidArgument(std::string(where) + ": dimensions must be positive");
            const auto d = static_cast<std::size_t>(dimensions);
            if (capacities.size() != dimensions || loads.size() % d ||
                bins.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()) / d ||
                sizes.size() != static_cast<int>(bins.size() * d))
                throw Int::ArgumentSizeMismatch(where);
            if (loads.size() > std::numeric_limits<int>::max() || bins.size() > std::numeric_limits<int>::max() ||
                loads.size() > UINT32_MAX - bins.size() || bins.size() * d + d > UINT32_MAX)
                throw ModelLimitExceeded(std::string(where) + ": too many entries");
            validate_propagation_level(ipl, where);
            Region region;
            std::uint64_t* load_ids = region.alloc<std::uint64_t>(static_cast<unsigned long>(loads.size()));
            for (std::size_t i = 0; i < loads.size(); i++) {
                validate_int(s, loads[i].id(), where);
                load_ids[i] = loads[i].id();
            }
            std::sort(load_ids, load_ids + loads.size());
            for (auto x : bins) {
                validate_int(s, x.id(), where);
                if (std::binary_search(load_ids, load_ids + loads.size(), x.id()))
                    throw Int::ArgumentSame(where);
            }
            for (int x : sizes)
                Int::Limits::nonnegative(x, where);
            for (int x : capacities)
                Int::Limits::nonnegative(x, where);
            ModelDetail::StoreEdit edit(s, where);
            auto& packing = edit.family(s.scheduling).packing;
            const std::uint32_t variable_first = edit.reserve(packing.variables, loads.size() + bins.size());
            for (auto x : loads)
                packing.variables.push_back(handle_index(x.id()));
            for (auto x : bins)
                packing.variables.push_back(handle_index(x.id()));
            const std::uint32_t value_first = edit.reserve(packing.values, bins.size() * d + d);
            for (int x : sizes)
                packing.values.push_back(x);
            for (int x : capacities)
                packing.values.push_back(x);
            const std::uint32_t record = edit.reserve(packing.records, 1);
            packing.records.push_back({variable_first, value_first, 0, static_cast<std::uint32_t>(loads.size()),
                                       static_cast<std::uint32_t>(bins.size()), dimensions,
                                       ModelDetail::PackingKind::Multidimensional, static_cast<unsigned char>(ipl)});
            (void)edit.append_operation(ModelDetail::OperationKind::Packing, record);
            edit.commit();
            return Access::make<ModelBinPackingConflicts>(s.origin, record);
        }

        void
        record_assign(Model& model, ModelBinPackingConflicts conflicts, const IntAssign& values) {
            const char* where = "assign(Model,binpacking)";
            auto& s = construction_store(Access::store(model), where);
            const auto selection = values.select();
            if (selection != IntAssign::SEL_MIN && selection != IntAssign::SEL_MED && selection != IntAssign::SEL_MAX)
                throw ModelInvalidArgument(std::string(where) + ": unsupported assignment selector");
            bool accepted =
                Access::origin(conflicts) == s.origin && Access::record(conflicts) >= s.packing_origin_first;
            for (const auto& range : s.ancestry)
                accepted |= range.origin == Access::origin(conflicts) &&
                            Access::record(conflicts) >= range.packing_first &&
                            Access::record(conflicts) < range.packing_end;
            if (!accepted || !s.scheduling || Access::record(conflicts) >= s.scheduling->packing.records.size() ||
                s.scheduling->packing.records[Access::record(conflicts)].kind !=
                    ModelDetail::PackingKind::Multidimensional)
                throw ModelInvalidHandle(std::string(where) + ": invalid or unrelated conflicts");
            auto& assignments = s.scheduling->packing.assignments;
            ModelDetail::StoreEdit edit(s, where);
            const std::uint32_t record = edit.reserve(assignments, 1);
            assignments.push_back({Access::record(conflicts), static_cast<unsigned char>(selection), {0, 0, 0}});
            (void)edit.append_operation(ModelDetail::OperationKind::PackingAssign, record);
            edit.commit();
        }

        void
        record_array_update(Model& model, ModelDetail::ArrayUpdateKind kind, std::span<const IntRef> input,
                            std::span<const IntRef> positions, std::span<const IntRef> values,
                            std::span<const IntRef> output, int offset, IntPropLevel ipl) {
            const char* where = kind == ModelDetail::ArrayUpdateKind::Write    ? "write(Model)"
                                : kind == ModelDetail::ArrayUpdateKind::Writes ? "writes(Model)"
                                                                               : "writes_seq(Model)";
            auto& s = construction_store(Access::store(model), where);
            if (input.size() != output.size() || positions.size() != values.size())
                throw Int::ArgumentSizeMismatch(where);
            if (kind == ModelDetail::ArrayUpdateKind::Write && positions.size() != 1U)
                throw Int::ArgumentSizeMismatch(where);
            const std::size_t n = input.size(), m = positions.size();
            if (n > UINT32_MAX / 2U || m > UINT32_MAX / 2U || 2U * n > UINT32_MAX - 2U * m)
                throw ModelLimitExceeded(std::string(where) + ": too many entries");
            validate_propagation_level(ipl, where);
            if (m && n) {
                Int::Limits::check(static_cast<long long>(offset) + static_cast<long long>(n) - 1LL, where);
            }
            for (auto x : input)
                validate_int(s, x.id(), where);
            for (auto x : positions)
                validate_int(s, x.id(), where);
            for (auto x : values)
                validate_int(s, x.id(), where);
            for (auto x : output)
                validate_int(s, x.id(), where);
            ModelDetail::StoreEdit edit(s, where);
            auto& updates = edit.family(s.globals).array_updates;
            const std::uint32_t first = edit.reserve(updates.variables, 2U * n + 2U * m);
            for (const auto* variables : {&input, &positions, &values, &output})
                for (auto x : *variables)
                    updates.variables.push_back(handle_index(x.id()));
            const std::uint32_t record = edit.reserve(updates.records, 1);
            updates.records.push_back({first,
                                       static_cast<std::uint32_t>(n),
                                       static_cast<std::uint32_t>(m),
                                       offset,
                                       kind,
                                       static_cast<unsigned char>(ipl),
                                       {0, 0}});
            (void)edit.append_operation(ModelDetail::OperationKind::ArrayUpdate, record);
            edit.commit();
        }

        /// Record rectangles; \a ends, which requires variable sizes, gives
        /// explicit end variables.
        void
        record_rectangle_packing(Model& model, std::span<const IntRef> x, std::optional<std::span<const IntRef>> w,
                                 const IntArgs* fw, std::span<const IntRef> y, std::optional<std::span<const IntRef>> h,
                                 const IntArgs* fh, std::optional<std::span<const BoolRef>> present, bool nonstrict,
                                 IntPropLevel ipl, const RectangleEnds* ends = nullptr) {
            const char* where = nonstrict ? "diffn_nonstrict(Model)"
                                : ends    ? "nooverlap(Model,ends)"
                                          : "nooverlap(Model)";
            auto& s = construction_store(Access::store(model), where);
            const std::size_t n = x.size();
            const bool fixed = fw != nullptr;
            assert(!(fixed && ends));
            // Variable sizes are given exactly when fixed sizes are not.
            const std::span<const IntRef> wv = w.value_or(std::span<const IntRef>{});
            const std::span<const IntRef> hv = h.value_or(std::span<const IntRef>{});
            if (y.size() != n || (fixed ? static_cast<std::size_t>(fw->size()) : wv.size()) != n ||
                (fixed ? static_cast<std::size_t>(fh->size()) : hv.size()) != n || (present && present->size() != n) ||
                (ends && (ends->x.size() != n || ends->y.size() != n)))
                throw Int::ArgumentSizeMismatch(where);
            if (n > UINT32_MAX / (ends ? 6U : 4U))
                throw ModelLimitExceeded(std::string(where) + ": too many rectangles for operand storage");
            validate_propagation_level(ipl, where);
            for (std::size_t i = 0; i < n; i++) {
                validate_int(s, x[i].id(), where);
                validate_int(s, y[i].id(), where);
                if (fixed) {
                    Int::Limits::nonnegative((*fw)[static_cast<int>(i)], where);
                    Int::Limits::nonnegative((*fh)[static_cast<int>(i)], where);
                } else {
                    validate_int(s, wv[i].id(), where);
                    validate_int(s, hv[i].id(), where);
                }
                if (ends) {
                    validate_int(s, ends->x[i].id(), where);
                    validate_int(s, ends->y[i].id(), where);
                }
                if (present)
                    validate_bool(s, (*present)[i].id(), where);
            }
            ModelDetail::StoreEdit edit(s, where);
            auto& packing = edit.family(s.scheduling).packing;
            const std::uint32_t variable_first = edit.reserve(packing.variables, (fixed ? 2U : ends ? 6U : 4U) * n);
            for (auto v : x)
                packing.variables.push_back(handle_index(v.id()));
            for (auto v : y)
                packing.variables.push_back(handle_index(v.id()));
            const std::uint32_t value_first = edit.reserve(packing.values, fixed ? 2U * n : 0U);
            if (fixed) {
                for (int v : *fw)
                    packing.values.push_back(v);
                for (int v : *fh)
                    packing.values.push_back(v);
            } else {
                for (auto v : wv)
                    packing.variables.push_back(handle_index(v.id()));
                for (auto v : hv)
                    packing.variables.push_back(handle_index(v.id()));
            }
            if (ends) {
                for (auto v : ends->x)
                    packing.variables.push_back(handle_index(v.id()));
                for (auto v : ends->y)
                    packing.variables.push_back(handle_index(v.id()));
            }
            const std::uint32_t presence_first = edit.reserve(packing.presences, present ? n : 0);
            if (present)
                for (auto v : *present)
                    packing.presences.push_back(handle_index(v.id()));
            const std::uint32_t record = edit.reserve(packing.records, 1);
            packing.records.push_back(
                {variable_first, value_first, presence_first, static_cast<std::uint32_t>(n), 0, 0,
                 nonstrict ? ModelDetail::PackingKind::RectangleNonstrict : ModelDetail::PackingKind::RectangleStrict,
                 static_cast<unsigned char>(ipl),
                 static_cast<unsigned char>((fixed ? ModelDetail::PackingFlag::fixed_sizes : 0) |
                                            (present ? ModelDetail::PackingFlag::optional : 0) |
                                            (ends ? ModelDetail::PackingFlag::explicit_ends : 0))});
            (void)edit.append_operation(ModelDetail::OperationKind::Packing, record);
            edit.commit();
        }

        /**
         * Throw unless the sum of \a coefficients times \a counts minus \a total
         * stays within the integer limits, when every count and total can be
         * nonnegative.
         */
        void
        check_knapsack_activity(const ModelDetail::Store& s, std::span<const IntRef> counts,
                                const IntArgs& coefficients, const ModelDetail::IntDomain& total, const char* where) {
            if (total.max < 0)
                return;
            for (IntRef x : counts)
                if (s.int_domains[handle_index(x.id())].max < 0)
                    return;
            long long lo = -static_cast<long long>(total.max), hi = -static_cast<long long>(std::max(0, total.min));
            for (std::size_t i = 0; i < counts.size(); i++) {
                const auto& d = s.int_domains[handle_index(counts[i].id())];
                const long long a = static_cast<long long>(coefficients[static_cast<int>(i)]) * std::max(0, d.min);
                const long long b = static_cast<long long>(coefficients[static_cast<int>(i)]) * d.max;
                if ((lo > 0 && a > std::numeric_limits<long long>::max() - lo) ||
                    (hi > 0 && b > std::numeric_limits<long long>::max() - hi))
                    throw Int::OutOfLimits(where);
                lo += a;
                hi += b;
            }
            if (lo < Int::Limits::min || hi > Int::Limits::max)
                throw Int::OutOfLimits(where);
        }

        void
        record_knapsack(Model& model, const IntArgs& weights, const IntArgs& profits, std::span<const IntRef> counts,
                        IntRef total_weight, IntRef total_profit, IntPropLevel ipl) {
            const char* where = "knapsack(Model)";
            auto& s = construction_store(Access::store(model), where);
            const std::size_t n = counts.size();
            if (std::cmp_not_equal(n, weights.size()) || std::cmp_not_equal(n, profits.size()))
                throw Int::ArgumentSizeMismatch(where);
            if (n > UINT32_MAX / 2U)
                throw ModelLimitExceeded(std::string(where) + ": too many items for operand storage");
            validate_propagation_level(ipl, where);
            validate_int(s, total_weight.id(), where);
            validate_int(s, total_profit.id(), where);
            for (std::size_t i = 0; i < n; i++) {
                validate_int(s, counts[i].id(), where);
                Int::Limits::nonnegative(weights[static_cast<int>(i)], where);
                Int::Limits::nonnegative(profits[static_cast<int>(i)], where);
            }
            check_knapsack_activity(s, counts, weights, s.int_domains[handle_index(total_weight.id())], where);
            check_knapsack_activity(s, counts, profits, s.int_domains[handle_index(total_profit.id())], where);
            ModelDetail::StoreEdit edit(s, where);
            auto& packing = edit.family(s.scheduling).packing;
            // The counts are followed by the total weight and the total profit.
            const std::uint32_t variable_first = edit.reserve(packing.variables, n + 2U);
            for (auto x : counts)
                packing.variables.push_back(handle_index(x.id()));
            packing.variables.push_back(handle_index(total_weight.id()));
            packing.variables.push_back(handle_index(total_profit.id()));
            const std::uint32_t value_first = edit.reserve(packing.values, 2U * n);
            for (int x : weights)
                packing.values.push_back(x);
            for (int x : profits)
                packing.values.push_back(x);
            const std::uint32_t record = edit.reserve(packing.records, 1);
            packing.records.push_back({variable_first, value_first, 0, static_cast<std::uint32_t>(n), 0, 0,
                                       ModelDetail::PackingKind::Knapsack, static_cast<unsigned char>(ipl)});
            (void)edit.append_operation(ModelDetail::OperationKind::Packing, record);
            edit.commit();
        }
    } // namespace

    using ModelDetail::BoolIdentity;
    using ModelDetail::IntIdentity;

    void
    bin_packing(Model& m, const Model::IntExprArgs& l, int o, const Model::IntExprArgs& b, const IntArgs& w,
                IntPropLevel p) {
        const char* where = "binpacking(Model)";
        record_bin_packing(m, view(IntIdentity::extract(l, where)), view(IntIdentity::extract(b, where)), w,
                           std::nullopt, o, p);
    }
    void
    bin_packing(Model& m, const Model::IntExprArgs& l, int o, const Model::IntExprArgs& b, const IntArgs& w,
                const Model::BoolExprArgs& q, IntPropLevel p) {
        const char* where = "binpacking(Model,optional)";
        const auto presences = BoolIdentity::extract(q, where);
        record_bin_packing(m, view(IntIdentity::extract(l, where)), view(IntIdentity::extract(b, where)), w,
                           view(presences), o, p);
    }
    ModelBinPackingConflicts
    bin_packing(Model& m, int d, const Model::IntExprArgs& l, const Model::IntExprArgs& b, const IntArgs& s,
                const IntArgs& c, IntPropLevel p) {
        const char* where = "binpacking(Model,multidimensional)";
        return record_multidimensional(m, d, view(IntIdentity::extract(l, where)), view(IntIdentity::extract(b, where)),
                                       s, c, p);
    }
    void
    assign(Model& m, ModelBinPackingConflicts conflicts, const IntAssign& values) {
        record_assign(m, conflicts, values);
    }
    void
    knapsack(Model& m, const IntArgs& w, const IntArgs& p, const Model::IntExprArgs& x, const Model::IntExpr& tw,
             const Model::IntExpr& tp, IntPropLevel ipl) {
        const char* where = "knapsack(Model)";
        record_knapsack(m, w, p, view(IntIdentity::extract(x, where)), IntIdentity::extract(tw, where),
                        IntIdentity::extract(tp, where), ipl);
    }
    void
    write(Model& m, int offset, const Model::IntExprArgs& a, const Model::IntExpr& i, const Model::IntExpr& v,
          const Model::IntExprArgs& o, IntPropLevel p) {
        const char* where = "write(Model)";
        record_array_update(m, ModelDetail::ArrayUpdateKind::Write, view(IntIdentity::extract(a, where)),
                            view(ModelDetail::Pool<IntRef>{IntIdentity::extract(i, where)}),
                            view(ModelDetail::Pool<IntRef>{IntIdentity::extract(v, where)}),
                            view(IntIdentity::extract(o, where)), offset, p);
    }
    void
    writes(Model& m, int offset, const Model::IntExprArgs& a, const Model::IntExprArgs& i, const Model::IntExprArgs& v,
           const Model::IntExprArgs& o, IntPropLevel p) {
        const char* where = "writes(Model)";
        record_array_update(m, ModelDetail::ArrayUpdateKind::Writes, view(IntIdentity::extract(a, where)),
                            view(IntIdentity::extract(i, where)), view(IntIdentity::extract(v, where)),
                            view(IntIdentity::extract(o, where)), offset, p);
    }
    void
    writes_seq(Model& m, int offset, const Model::IntExprArgs& a, const Model::IntExprArgs& i,
               const Model::IntExprArgs& v, const Model::IntExprArgs& o, IntPropLevel p) {
        const char* where = "writes_seq(Model)";
        record_array_update(m, ModelDetail::ArrayUpdateKind::WritesSeq, view(IntIdentity::extract(a, where)),
                            view(IntIdentity::extract(i, where)), view(IntIdentity::extract(v, where)),
                            view(IntIdentity::extract(o, where)), offset, p);
    }

    namespace {
        /// Record rectangles with fixed (\a w, \a h) or variable (\a vw, \a vh)
        /// sizes and optional presences \a q.
        void
        record_rectangles(Model& m, const Model::IntExprArgs& x, const Model::IntExprArgs* vw, const IntArgs* w,
                          const Model::IntExprArgs& y, const Model::IntExprArgs* vh, const IntArgs* h,
                          const Model::BoolExprArgs* q, bool nonstrict, IntPropLevel p) {
            const char* where = nonstrict ? "diffn_nonstrict(Model)" : "nooverlap(Model)";
            const auto widths = vw ? IntIdentity::extract(*vw, where) : ModelDetail::Pool<IntRef>();
            const auto heights = vh ? IntIdentity::extract(*vh, where) : ModelDetail::Pool<IntRef>();
            const auto presences = q ? BoolIdentity::extract(*q, where) : ModelDetail::Pool<BoolRef>();
            record_rectangle_packing(m, view(IntIdentity::extract(x, where)), optional_view(vw != nullptr, widths), w,
                                     view(IntIdentity::extract(y, where)), optional_view(vh != nullptr, heights), h,
                                     optional_view(q != nullptr, presences), nonstrict, p);
        }
    } // namespace

    void
    no_overlap(Model& m, const Model::IntExprArgs& x, const IntArgs& w, const Model::IntExprArgs& y, const IntArgs& h,
               IntPropLevel p) {
        record_rectangles(m, x, nullptr, &w, y, nullptr, &h, nullptr, false, p);
    }
    void
    no_overlap(Model& m, const Model::IntExprArgs& x, const IntArgs& w, const Model::IntExprArgs& y, const IntArgs& h,
               const Model::BoolExprArgs& q, IntPropLevel p) {
        record_rectangles(m, x, nullptr, &w, y, nullptr, &h, &q, false, p);
    }
    void
    no_overlap(Model& m, const Model::IntExprArgs& x, const Model::IntExprArgs& w, const Model::IntExprArgs& y,
               const Model::IntExprArgs& h, IntPropLevel p) {
        record_rectangles(m, x, &w, nullptr, y, &h, nullptr, nullptr, false, p);
    }
    void
    no_overlap(Model& m, const Model::IntExprArgs& x, const Model::IntExprArgs& w, const Model::IntExprArgs& y,
               const Model::IntExprArgs& h, const Model::BoolExprArgs& q, IntPropLevel p) {
        record_rectangles(m, x, &w, nullptr, y, &h, nullptr, &q, false, p);
    }
    void
    no_overlap(Model& m, const Model::IntExprArgs& x, const Model::IntExprArgs& w, const Model::IntExprArgs& xe,
               const Model::IntExprArgs& y, const Model::IntExprArgs& h, const Model::IntExprArgs& ye,
               const Model::BoolExprArgs& present, IntPropLevel p) {
        const char* where = "nooverlap(Model,ends)";
        const auto x_ends = IntIdentity::extract(xe, where);
        const auto y_ends = IntIdentity::extract(ye, where);
        const RectangleEnds ends{view(x_ends), view(y_ends)};
        const auto widths = IntIdentity::extract(w, where);
        const auto heights = IntIdentity::extract(h, where);
        const auto presences = BoolIdentity::extract(present, where);
        record_rectangle_packing(m, view(IntIdentity::extract(x, where)), view(widths), nullptr,
                                 view(IntIdentity::extract(y, where)), view(heights), nullptr, view(presences), false,
                                 p, &ends);
    }
    void
    diffn_nonstrict(Model& m, const Model::IntExprArgs& x, const IntArgs& w, const Model::IntExprArgs& y,
                    const IntArgs& h, IntPropLevel p) {
        record_rectangles(m, x, nullptr, &w, y, nullptr, &h, nullptr, true, p);
    }
    void
    diffn_nonstrict(Model& m, const Model::IntExprArgs& x, const IntArgs& w, const Model::IntExprArgs& y,
                    const IntArgs& h, const Model::BoolExprArgs& q, IntPropLevel p) {
        record_rectangles(m, x, nullptr, &w, y, nullptr, &h, &q, true, p);
    }
    void
    diffn_nonstrict(Model& m, const Model::IntExprArgs& x, const Model::IntExprArgs& w, const Model::IntExprArgs& y,
                    const Model::IntExprArgs& h, IntPropLevel p) {
        record_rectangles(m, x, &w, nullptr, y, &h, nullptr, nullptr, true, p);
    }
    void
    diffn_nonstrict(Model& m, const Model::IntExprArgs& x, const Model::IntExprArgs& w, const Model::IntExprArgs& y,
                    const Model::IntExprArgs& h, const Model::BoolExprArgs& q, IntPropLevel p) {
        record_rectangles(m, x, &w, nullptr, y, &h, nullptr, &q, true, p);
    }

} // namespace Gecode

// STATISTICS: model-any
