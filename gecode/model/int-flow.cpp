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
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using namespace ModelDetail::Posting;

    void
    ModelDetail::FlowRecorder::record(Model& model, const IntArgs& from, const IntArgs& to, const IntArgs& balances,
                                      const IntArgs* weights, std::span<const IntRef> variables, const IntRef* cost,
                                      IntPropLevel ipl) {
        const char* where = weights ? "network_flow_cost(Model)" : "network_flow(Model)";
        ModelDetail::Store& s = construction_store(Access::store(model), where);
        const std::size_t arcs = variables.size(), nodes = balances.size();
        if (from.size() != static_cast<int>(arcs) || to.size() != static_cast<int>(arcs) ||
            (weights && weights->size() != static_cast<int>(arcs)))
            throw Int::ArgumentSizeMismatch(where);
        validate_propagation_level(ipl, where);
        if (arcs > std::numeric_limits<std::uint32_t>::max() || nodes > std::numeric_limits<std::uint32_t>::max())
            throw ModelLimitExceeded(std::string(where) + ": too many arguments");
        for (std::size_t i = 0; i < arcs; i++) {
            validate_int(s, variables[i].id(), where);
            if (from[static_cast<int>(i)] < 1 || std::cmp_greater(from[static_cast<int>(i)], nodes) ||
                to[static_cast<int>(i)] < 1 || std::cmp_greater(to[static_cast<int>(i)], nodes))
                throw ModelOutOfRange(std::string(where) + ": arc endpoint out of range");
            if (weights)
                Int::Limits::check((*weights)[static_cast<int>(i)], where);
        }
        for (int balance : balances)
            Int::Limits::check(balance, where);
        if (cost)
            validate_int(s, cost->id(), where);

        ModelDetail::StoreEdit edit(s, where);
        auto& flows = edit.family(s.graphs).flows;
        // Arc endpoints and variables run parallel.
        const std::uint32_t first = edit.reserve(flows.variables, arcs);
        (void)edit.reserve(flows.from, arcs);
        (void)edit.reserve(flows.to, arcs);
        const std::uint32_t weight_first =
            weights ? edit.reserve(flows.weights, arcs) : static_cast<std::uint32_t>(flows.weights.size());
        for (std::size_t i = 0; i < arcs; i++) {
            flows.from.push_back(from[static_cast<int>(i)]);
            flows.to.push_back(to[static_cast<int>(i)]);
            flows.variables.push_back(handle_index(variables[i].id()));
            if (weights)
                flows.weights.push_back((*weights)[static_cast<int>(i)]);
        }
        const std::uint32_t balance_first = edit.reserve(flows.balances, nodes);
        for (int value : balances)
            flows.balances.push_back(value);
        const std::uint32_t record = edit.reserve(flows.records, 1);
        flows.records.push_back({first,
                                 static_cast<std::uint32_t>(arcs),
                                 balance_first,
                                 static_cast<std::uint32_t>(nodes),
                                 weight_first,
                                 cost ? handle_index(cost->id()) : 0U,
                                 static_cast<unsigned char>(weights ? 1U : 0U),
                                 static_cast<unsigned char>(ipl),
                                 {0, 0}});
        (void)edit.append_operation(ModelDetail::OperationKind::NetworkFlow, record);
        edit.commit();
    }

    void
    network_flow(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs& b, const Model::IntExprArgs& x,
                 IntPropLevel p) {
        ModelDetail::FlowRecorder::record(
            m, f, t, b, nullptr, ModelDetail::view(ModelDetail::IntIdentity::extract(x, "network_flow(Model)")),
            nullptr, p);
    }
    void
    network_flow_cost(Model& m, const IntArgs& f, const IntArgs& t, const IntArgs& b, const IntArgs& w,
                      const Model::IntExprArgs& x, const Model::IntExpr& c, IntPropLevel p) {
        const char* where = "network_flow_cost(Model)";
        const IntRef cost = ModelDetail::IntIdentity::extract(c, where);
        ModelDetail::FlowRecorder::record(m, f, t, b, &w,
                                          ModelDetail::view(ModelDetail::IntIdentity::extract(x, where)), &cost, p);
    }

} // namespace Gecode

// STATISTICS: model-any
