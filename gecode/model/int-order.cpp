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
#include <algorithm>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/posting-internal.hpp>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    void
    order(Model& m, Model::IntExpr s0, int p0, Model::IntExpr s1, int p1, Model::BoolExpr b, IntPropLevel p) {
        const auto first = ModelDetail::IntIdentity::require(std::move(s0), "order(Model)");
        const auto second = ModelDetail::IntIdentity::require(std::move(s1), "order(Model)");
        const auto decision = ModelDetail::BoolIdentity::require(std::move(b), "order(Model)");
        const IntRef tasks[] = {first, second};
        record_order(m, std::span<const IntRef>(tasks, 2), {}, std::span<const BoolRef>(&decision, 1),
                     ModelDetail::OrderOpcode::TaskOrder, ModelDetail::OrderKind::Integer, p0, p, "order(Model)", p1);
    }

    void
    rel(Model& m, const Model::IntExprArgs& x, IntRelType relation, IntPropLevel p) {
        const char* where = "rel(Model,int-array)";
        const auto variables = ModelDetail::IntIdentity::require(x, where);
        ModelDetail::Store& s = construction_store(Access::store(m), where);
        for (IntRef v : variables)
            validate_int(s, v.id(), where);
        // Native rel accepts every non-NQ code on an empty or singleton array.
        if (variables.size() < 2 && relation != IRT_NQ)
            return;
        using ModelDetail::IntGlobalKind;
        using ModelDetail::OrderOpcode;
        switch (relation) {
        case IRT_EQ:
        case IRT_NQ:
            record_int_global(Access::store(m),
                              relation == IRT_EQ ? IntGlobalKind::AllEqual : IntGlobalKind::NotAllEqual,
                              ModelDetail::view(variables), {}, {}, IntRef(), p, where);
            break;
        case IRT_LT:
        case IRT_LQ:
        case IRT_GR:
        case IRT_GQ:
            record_order(m, ModelDetail::view(variables), {}, {},
                         relation == IRT_LT   ? OrderOpcode::StrictIncreasing
                         : relation == IRT_LQ ? OrderOpcode::Increasing
                         : relation == IRT_GR ? OrderOpcode::StrictDecreasing
                                              : OrderOpcode::Decreasing,
                         ModelDetail::OrderKind::Integer, 0, p, where);
            break;
        default:
            throw Int::UnknownRelation(where);
        }
    }

    void
    rel(Model& m, const Model::IntExprArgs& x, IntRelType relation, const Model::IntExprArgs& y, IntPropLevel p) {
        const char* where = "rel(Model,int-arrays)";
        const auto first = ModelDetail::IntIdentity::require(x, where);
        const auto second = ModelDetail::IntIdentity::require(y, where);
        using ModelDetail::OrderOpcode;
        switch (relation) {
        case IRT_EQ:
        case IRT_NQ:
        case IRT_LT:
        case IRT_LQ:
            record_order(m, ModelDetail::view(first), ModelDetail::view(second), {},
                         relation == IRT_EQ   ? OrderOpcode::LexEqual
                         : relation == IRT_NQ ? OrderOpcode::LexNotEqual
                         : relation == IRT_LT ? OrderOpcode::LexLess
                                              : OrderOpcode::LexLessEqual,
                         ModelDetail::OrderKind::Integer, 0, p, where);
            break;
        case IRT_GR:
        case IRT_GQ:
            record_order(m, ModelDetail::view(second), ModelDetail::view(first), {},
                         relation == IRT_GR ? OrderOpcode::LexLess : OrderOpcode::LexLessEqual,
                         ModelDetail::OrderKind::Integer, 0, p, where);
            break;
        default:
            throw Int::UnknownRelation(where);
        }
    }

    void
    rel(Model& m, const Model::BoolExprArgs& x, IntRelType relation, IntPropLevel p) {
        const char* where = "rel(Model,bool-array)";
        const auto variables = ModelDetail::BoolIdentity::require(x, where);
        using ModelDetail::OrderOpcode;
        switch (relation) {
        case IRT_LQ:
        case IRT_GQ:
            record_order(m, ModelDetail::view(variables), {}, {},
                         relation == IRT_LQ ? OrderOpcode::Increasing : OrderOpcode::Decreasing,
                         ModelDetail::OrderKind::Boolean, 0, p, where);
            break;
        default:
            throw Int::UnknownRelation(where);
        }
    }

    void
    rel(Model& m, const Model::BoolExprArgs& x, IntRelType relation, const Model::BoolExprArgs& y, IntPropLevel p) {
        const char* where = "rel(Model,bool-arrays)";
        const auto first = ModelDetail::BoolIdentity::require(x, where);
        const auto second = ModelDetail::BoolIdentity::require(y, where);
        using ModelDetail::OrderOpcode;
        const OrderOpcode lex =
            relation == IRT_LT || relation == IRT_GR ? OrderOpcode::LexLess : OrderOpcode::LexLessEqual;
        switch (relation) {
        case IRT_LT:
        case IRT_LQ:
            record_order(m, ModelDetail::view(first), ModelDetail::view(second), {}, lex,
                         ModelDetail::OrderKind::Boolean, 0, p, where);
            break;
        case IRT_GR:
        case IRT_GQ:
            record_order(m, ModelDetail::view(second), ModelDetail::view(first), {}, lex,
                         ModelDetail::OrderKind::Boolean, 0, p, where);
            break;
        case IRT_NQ:
            record_order(m, ModelDetail::view(first), ModelDetail::view(second), {}, OrderOpcode::LexNotEqual,
                         ModelDetail::OrderKind::Boolean, 0, p, where);
            break;
        default:
            throw Int::UnknownRelation(where);
        }
    }

    namespace {
        /// The monotone order opcode for \a relation, IRT_LQ or IRT_GQ.
        ModelDetail::OrderOpcode
        monotone_order(IntRelType relation, const char* where) {
            switch (relation) {
            case IRT_LQ:
                return ModelDetail::OrderOpcode::Increasing;
            case IRT_GQ:
                return ModelDetail::OrderOpcode::Decreasing;
            default:
                throw Int::UnknownRelation(where);
            }
        }
    } // namespace

    void
    rel(Model& m, const Model::OptionalIntExprArgs& x, IntRelType relation, IntPropLevel p) {
        const char* where = "rel(Model,optional-int-array)";
        const ModelDetail::OrderOpcode opcode = monotone_order(relation, where);
        const auto split = ModelDetail::parallel_presence(x, where);
        record_order(m, ModelDetail::view(split.values), {}, ModelDetail::view(split.presences), opcode,
                     ModelDetail::OrderKind::Integer, 0, p, where);
    }
    void
    rel(Model& m, const Model::OptionalBoolExprArgs& x, IntRelType relation, IntPropLevel p) {
        const char* where = "rel(Model,optional-bool-array)";
        const ModelDetail::OrderOpcode opcode = monotone_order(relation, where);
        const auto split = ModelDetail::parallel_presence(x, where);
        record_order(m, ModelDetail::view(split.values), {}, ModelDetail::view(split.presences), opcode,
                     ModelDetail::OrderKind::Boolean, 0, p, where);
    }

    void
    sorted(Model& m, const Model::IntExprArgs& variables, const Model::IntExprArgs& sorted_variables, IntPropLevel p) {
        const char* where = "sorted(Model,int)";
        const auto x = ModelDetail::IntIdentity::extract(variables, where);
        const auto y = ModelDetail::IntIdentity::extract(sorted_variables, where);
        check_order_width(x, y, where);
        record_order(m, ModelDetail::view(x), ModelDetail::view(y), {}, ModelDetail::OrderOpcode::Sort,
                     ModelDetail::OrderKind::Integer, 0, p, where);
    }

    void
    sorted(Model& m, const Model::IntExprArgs& variables, const Model::IntExprArgs& sorted_variables,
           const Model::IntExprArgs& permutation_variables, IntPropLevel p) {
        const char* where = "sorted(Model,int,permutation)";
        const auto x = ModelDetail::IntIdentity::extract(variables, where);
        const auto y = ModelDetail::IntIdentity::extract(sorted_variables, where);
        const auto z = ModelDetail::IntIdentity::extract(permutation_variables, where);
        check_order_width(x, y, where);
        check_order_width(x, z, where);
        ModelDetail::Store& s = construction_store(Access::store(m), where);
        validate_propagation_level(p, where);
        for (const auto* block : {&x, &y, &z})
            for (auto v : *block)
                validate_int(s, v.id(), where);
        ModelDetail::StoreEdit edit(s, where);
        auto& orders = edit.family(s.globals).orders;
        const std::uint32_t first = edit.reserve(orders.integers, 3 * x.size());
        for (const auto* block : {&x, &y, &z})
            for (auto v : *block)
                orders.integers.push_back(handle_index(v.id()));
        const auto count = static_cast<std::uint32_t>(x.size());
        const std::uint32_t record = edit.reserve(orders.records, 1);
        orders.records.push_back({first, count, first + count, count, first + 2 * count, count, 0, 0, 0,
                                  ModelDetail::OrderOpcode::Sort, ModelDetail::OrderKind::Integer, 0,
                                  static_cast<unsigned char>(p)});
        (void)edit.append_operation(ModelDetail::OperationKind::Order, record);
        edit.commit();
    }

    namespace {
        void
        record_symmetry(Model& m, std::span<const IntRef> x, std::span<const unsigned int> permutations,
                        unsigned int rows, unsigned int width, bool square, IntPropLevel p, const char* where) {
            ModelDetail::Store& s = construction_store(Access::store(m), where);
            validate_propagation_level(p, where);
            if (x.size() > UINT32_MAX || permutations.size() > UINT32_MAX)
                throw ModelLimitExceeded(std::string(where) + ": array too large");
            for (const auto& v : x)
                validate_int(s, v.id(), where);
            ModelDetail::StoreEdit edit(s, where);
            auto& symmetries = edit.family(s.globals).symmetries;
            const std::uint32_t variable_first = edit.reserve(symmetries.variables, x.size());
            for (const auto& v : x)
                symmetries.variables.push_back(static_cast<std::uint32_t>(v.id()));
            const std::uint32_t permutation_first = edit.reserve(symmetries.permutations, permutations.size());
            symmetries.permutations.append(permutations.begin(), permutations.end());
            const std::uint32_t record = edit.reserve(symmetries.records, 1);
            symmetries.records.push_back({variable_first, static_cast<std::uint32_t>(x.size()), permutation_first, rows,
                                          width, static_cast<unsigned char>(square), static_cast<unsigned char>(p)});
            (void)edit.append_operation(ModelDetail::OperationKind::Symmetry, record);
            edit.commit();
        }
    } // namespace

    void
    var_perm_sym(Model& m, const Model::IntExprArgs& variables, const IntArgs& permutations, unsigned int rows,
                 IntPropLevel p) {
        const char* where = "var_perm_sym(Model)";
        const auto x = ModelDetail::IntIdentity::extract(variables, where);
        if (rows == 0)
            throw ModelInvalidArgument(std::string(where) + ": zero rows");
        const std::size_t width = x.size();
        if (width > static_cast<std::size_t>(INT_MAX) || rows > static_cast<unsigned int>(INT_MAX) ||
            width && rows > std::numeric_limits<std::size_t>::max() / width ||
            static_cast<std::size_t>(rows) * width != static_cast<std::size_t>(permutations.size()))
            throw Int::ArgumentSizeMismatch(where);
        Region region;
        unsigned char* seen = region.alloc<unsigned char>(static_cast<unsigned long>(width));
        unsigned int* positions = region.alloc<unsigned int>(static_cast<unsigned long>(permutations.size()));
        for (unsigned int r = 0; r < rows; r++) {
            std::fill(seen, seen + width, 0);
            for (std::size_t i = 0; i < width; i++) {
                const std::size_t entry = static_cast<std::size_t>(r) * width + i;
                const int v = permutations[static_cast<int>(entry)];
                if (v < 0 || std::cmp_greater_equal(v, width) || seen[v])
                    throw ModelInvalidArgument(std::string(where) + ": invalid permutation");
                seen[v] = 1;
                positions[entry] = static_cast<unsigned int>(v);
            }
        }
        {
            ModelDetail::Store& s = construction_store(Access::store(m), where);
            for (const auto& v : x)
                validate_int(s, v.id(), where);
        }
        if (width == 0 || rows == 1)
            return;
        record_symmetry(m, ModelDetail::view(x),
                        std::span<const unsigned int>(positions, static_cast<std::size_t>(permutations.size())), rows,
                        static_cast<unsigned int>(width), false, p, where);
    }

    void
    var_sqr_sym(Model& m, const Model::IntExprArgs& variables, unsigned int dimension, IntPropLevel p) {
        const char* where = "var_sqr_sym(Model)";
        const auto x = ModelDetail::IntIdentity::extract(variables, where);
        const std::size_t d = dimension;
        if (d > static_cast<std::size_t>(INT_MAX) || (d && d > std::numeric_limits<std::size_t>::max() / d) ||
            d * d != x.size())
            throw Int::ArgumentSizeMismatch(where);
        {
            ModelDetail::Store& s = construction_store(Access::store(m), where);
            for (const auto& v : x)
                validate_int(s, v.id(), where);
        }
        if (d < 2)
            return;
        record_symmetry(m, ModelDetail::view(x), {}, 1, dimension, true, p, where);
    }

    void
    arg_sort(Model& m, int offset, const Model::IntExprArgs& value_variables,
             const Model::IntExprArgs& permutation_variables, IntPropLevel p) {
        const auto values = ModelDetail::IntIdentity::extract(value_variables, "arg_sort(Model,int)");
        const auto permutation = ModelDetail::IntIdentity::extract(permutation_variables, "arg_sort(Model,int)");
        check_order_width(values, permutation, "arg_sort(Model,int)");
        if (offset == std::numeric_limits<int>::min() ||
            (!values.empty() && offset > std::numeric_limits<int>::max() - static_cast<int>(values.size() - 1)))
            throw ModelLimitExceeded("arg_sort(Model,int): offset overflow");
        record_order(m, ModelDetail::view(values), ModelDetail::view(permutation), {},
                     ModelDetail::OrderOpcode::ArgSort, ModelDetail::OrderKind::Integer, offset, p,
                     "arg_sort(Model,int)");
    }

    void
    sort_by(Model& m, const Model::IntExprArgs& value_variables, const Model::IntExprArgs& key_variables,
            const Model::IntExprArgs& result_variables, IntPropLevel p) {
        const auto values = ModelDetail::IntIdentity::extract(value_variables, "sort_by(Model,int)");
        const auto keys = ModelDetail::IntIdentity::extract(key_variables, "sort_by(Model,int)");
        const auto result = ModelDetail::IntIdentity::extract(result_variables, "sort_by(Model,int)");
        check_order_width(values, keys, "sort_by(Model,int)");
        check_order_width(values, result, "sort_by(Model,int)");
        ModelDetail::Store& s = construction_store(Access::store(m), "sort_by(Model,int)");
        validate_propagation_level(p, "sort_by(Model,int)");
        for (auto v : values)
            validate_int(s, v.id(), "sort_by(Model,int)");
        for (auto v : keys)
            validate_int(s, v.id(), "sort_by(Model,int)");
        for (auto v : result)
            validate_int(s, v.id(), "sort_by(Model,int)");
        ModelDetail::StoreEdit edit(s, "sort_by(Model,int)");
        auto& orders = edit.family(s.globals).orders;
        const std::uint32_t first = edit.reserve(orders.integers, keys.size() + values.size() + result.size());
        for (auto v : keys)
            orders.integers.push_back(handle_index(v.id()));
        for (auto v : values)
            orders.integers.push_back(handle_index(v.id()));
        for (auto v : result)
            orders.integers.push_back(handle_index(v.id()));
        const auto second = static_cast<std::uint32_t>(first + keys.size());
        const auto third = static_cast<std::uint32_t>(second + values.size());
        const std::uint32_t record = edit.reserve(orders.records, 1);
        orders.records.push_back({first, static_cast<std::uint32_t>(keys.size()), second,
                                  static_cast<std::uint32_t>(values.size()), third,
                                  static_cast<std::uint32_t>(result.size()), 0, 0, 0, ModelDetail::OrderOpcode::SortBy,
                                  ModelDetail::OrderKind::Integer, 0, static_cast<unsigned char>(p)});
        (void)edit.append_operation(ModelDetail::OperationKind::Order, record);
        edit.commit();
    }

} // namespace Gecode

// STATISTICS: model-any
