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
#include <gecode/model/posting-internal.hpp>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    void
    ModelDetail::BoolIntRecorder::record(Model& model, ModelDetail::BoolIntOpcode opcode, std::uint64_t boolean,
                                         std::uint64_t integer, unsigned char operands, IntPropLevel ipl) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "channel(Model)");
        validate_propagation_level(ipl, "channel(Model)");
        const bool bool_literal = (operands & 1U) != 0;
        const bool int_literal = (operands & 2U) != 0;
        if (bool_literal) {
            if (boolean > 1)
                throw ModelInvalidArgument("channel(Model): invalid Boolean literal");
        } else {
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, boolean, "channel(Model)");
        }
        if (!int_literal)
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, integer, "channel(Model)");
        ModelDetail::StoreEdit edit(s, "channel(Model)");
        auto& records = edit.family(s.core).bool_ints;
        const std::uint32_t record = edit.reserve(records, 1);
        records.push_back(
            {.boolean = bool_literal ? static_cast<std::uint32_t>(boolean) : ModelDetail::handle_index(boolean),
             .integer = int_literal ? static_cast<std::uint32_t>(static_cast<std::int32_t>(integer))
                                    : ModelDetail::handle_index(integer),
             .opcode = opcode,
             .operands = operands,
             .ipl = ipl});
        const ModelDetail::OperationKind kind = opcode == ModelDetail::BoolIntOpcode::Bool2Int
                                                    ? ModelDetail::OperationKind::Bool2Int
                                                    : ModelDetail::OperationKind::Channel;
        (void)edit.append_operation(kind, record);
        edit.commit();
    }

    void
    channel(Model& model, Model::BoolExpr boolean, const Model::IntExpr& integer, IntPropLevel ipl) {
        const char* where = "channel(Model)";
        ModelDetail::BoolIntRecorder::record(model, ModelDetail::BoolIntOpcode::Channel,
                                             ModelDetail::BoolIdentity::require(std::move(boolean), where).id(),
                                             ModelDetail::IntIdentity::extract(integer, where).id(), 0, ipl);
    }

    void
    ModelDetail::ArrayChannelRecorder::record(Model& model, std::span<const IntRef> x, int xoff,
                                              std::span<const IntRef> y, int yoff, IntPropLevel ipl) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "channel(Model, arrays)");
        validate_propagation_level(ipl, "channel(Model, arrays)");
        if (x.size() != y.size())
            throw Int::ArgumentSizeMismatch("channel(Model, arrays)");
        if (x.size() > static_cast<std::size_t>(std::numeric_limits<int>::max() / 2))
            throw ModelLimitExceeded("channel(Model, arrays): too many variables");
        Int::Limits::check(xoff, "channel(Model, arrays)");
        Int::Limits::check(yoff, "channel(Model, arrays)");
        for (const auto& v : x)
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, v.id(), "channel(Model, arrays)");
        for (const auto& v : y)
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, v.id(), "channel(Model, arrays)");
        ModelDetail::StoreEdit edit(s, "channel(Model, arrays)");
        auto& core = edit.family(s.core);
        const std::uint32_t first = edit.reserve(core.int_arrays, 2 * x.size());
        append_indexes(core.int_arrays, x);
        append_indexes(core.int_arrays, y);
        const std::uint32_t record = edit.reserve(core.array_channels, 1);
        core.array_channels.push_back({first,
                                       static_cast<std::uint32_t>(first + x.size()),
                                       static_cast<std::uint32_t>(x.size()),
                                       xoff,
                                       yoff,
                                       ModelDetail::ArrayChannelOpcode::Integer,
                                       static_cast<unsigned char>(ipl),
                                       {0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::ArrayChannel, record);
        edit.commit();
    }

    void
    channel(Model& m, const Model::IntExprArgs& x, const Model::IntExprArgs& y, IntPropLevel p) {
        const char* where = "channel(Model, arrays)";
        ModelDetail::ArrayChannelRecorder::record(m, ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), 0,
                                                  ModelDetail::view(ModelDetail::IntIdentity::extract(y, where)), 0, p);
    }
    void
    channel(Model& m, const Model::IntExprArgs& x, int xo, const Model::IntExprArgs& y, int yo, IntPropLevel p) {
        const char* where = "channel(Model, arrays)";
        ModelDetail::ArrayChannelRecorder::record(m, ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), xo,
                                                  ModelDetail::view(ModelDetail::IntIdentity::extract(y, where)), yo,
                                                  p);
    }
    void
    channel(Model& m, const Model::BoolExprArgs& booleans, const Model::IntExpr& integer, int offset, IntPropLevel p) {
        const char* where = "channel(Model, Boolean array)";
        const auto x = ModelDetail::BoolIdentity::extract(booleans, where);
        const IntRef y = ModelDetail::IntIdentity::extract(integer, where);
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(m), "channel(Model, Boolean array)");
        validate_propagation_level(p, "channel(Model, Boolean array)");
        if (x.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
            throw ModelLimitExceeded("channel(Model, Boolean array): too many variables");
        Int::Limits::check(offset, "channel(Model, Boolean array)");
        // Native channel overflows unless every position plus offset is an integer.
        if (!x.empty())
            Int::Limits::check(static_cast<long long>(offset) + static_cast<long long>(x.size()) - 1,
                               "channel(Model, Boolean array)");
        for (const auto& v : x)
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, v.id(), "channel(Model, Boolean array)");
        ModelDetail::construction_validate<ModelDetail::IntFamily>(s, y.id(), "channel(Model, Boolean array)");
        ModelDetail::StoreEdit edit(s, "channel(Model, Boolean array)");
        auto& core = edit.family(s.core);
        const std::uint32_t first = edit.reserve(core.bool_arrays, x.size());
        append_indexes(core.bool_arrays, x);
        const std::uint32_t record = edit.reserve(core.array_channels, 1);
        core.array_channels.push_back({first,
                                       ModelDetail::handle_index(y.id()),
                                       static_cast<std::uint32_t>(x.size()),
                                       offset,
                                       0,
                                       ModelDetail::ArrayChannelOpcode::Boolean,
                                       static_cast<unsigned char>(p),
                                       {0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::ArrayChannel, record);
        edit.commit();
    }

} // namespace Gecode

// STATISTICS: model-any
