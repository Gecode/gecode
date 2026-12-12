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

/*
 * Global posting tests: graph, flow and extensional constraints and
 * array update.
 */

#include <gecode/model.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/records/automaton.hh>
#include <gecode/model/records/element.hh>
#include <gecode/model/records/table.hh>
#include <gecode/model/records/flow.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <array>
#include <iterator>
#include <memory>
#include <sstream>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::Compiled;
    using ModelSupport::Inspector;
    using ModelSupport::legalizes_independently_of_cse;
    using ModelSupport::solution_count;
    using ModelSupport::solutions;

    class Reachability : public Test::Base {
    public:
        Reachability() : Test::Base("Model::Posting::Graph::Reachability") {}
        bool
        run() override {
            {
                Gecode::Model m;
                (void)m.int_aux(-9, 9);
                (void)m.bool_aux();
                auto n = m.bool_vars(2, 1, 1), e = m.bool_vars(1, 1, 1);
                auto r = m.int_var(0, 0);
                reachable(m, IntArgs({1}), IntArgs({0}), r, {n[0], n[1]}, {e[0]});
                Gecode::Model copy(m);
                auto c = copy.compile();
                if (c.root()->status() == SS_FAILED || c.operation_count() == 1)
                    return false;
            }
            {
                Gecode::Model foreign;
                auto other = foreign.bool_var();
                Gecode::Model m;
                auto n = m.bool_var();
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto revision = Inspector::revision(m);
                try {
                    reachable(m, IntArgs({0}), IntArgs({0}), 0, {n}, {other});
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                if (Inspector::revision(m) != revision || m.operation_count() != 0)
                    return false;
                try {
                    reachable(m, IntArgs({1}), IntArgs({0}), 0, {n}, {n});
                    return false;
                } catch (const ModelOutOfRange&) {
                    // Expected
                }
                try {
                    reachable(m, IntArgs(), IntArgs(), 1, {n}, {});
                    return false;
                } catch (const ModelOutOfRange&) {
                    // Expected
                }
            }
            {
                Gecode::Model m;
                auto n = m.bool_var();
                const auto revision = Inspector::revision(m);
                try {
                    reachable(m, IntArgs(), IntArgs(), 0, {n}, {n});
                    return false;
                } catch (const Int::ArgumentSizeMismatch&) {
                    // Expected
                }
                if (Inspector::revision(m) != revision || m.operation_count() != 0)
                    return false;
            }
            {
                Gecode::Model m;
                auto n = m.bool_var();
                auto r = m.int_var(2, 3);
                dreachable(m, IntArgs(), IntArgs(), r, {n}, {});
                try {
                    (void)m.compile(ModelCompileLevel::Direct);
                    return false;
                } catch (const ModelInvalidArgument& e) {
                    if (std::string(e.what()) != "Model::compile: dreachable: variable root domain outside node range")
                        return false;
                }
            }
            for (bool directed : {false, true})
                for (bool star : {false, true})
                    for (int count : {8, 16}) {
                        Gecode::Model m;
                        auto nodes = m.bool_vars(count, 0, 1), edges = m.bool_vars(count, 0, 1);
                        IntArgs from(count), to(count);
                        for (int i = 0; i < count - 1; i++) {
                            from[i] = star ? 0 : i;
                            to[i] = i + 1;
                        }
                        from[count - 1] = 0;
                        to[count - 1] = 1;
                        auto ns = std::vector<BoolRef>(nodes.begin(), nodes.end()),
                             es = std::vector<BoolRef>(edges.begin(), edges.end());
                        if (directed)
                            dreachable(m, from, to, 0, ns, es);
                        else
                            reachable(m, from, to, 0, ns, es);
                        auto c = m.compile(ModelCompileLevel::Direct);
                        if (c.root()->status() == SS_FAILED)
                            return false;
                    }
            {
                Gecode::Model m;
                auto nodes = m.bool_vars(1, 1, 1), edges = m.bool_vars(1, 1, 1);
                reachable(m, IntArgs({0}), IntArgs({0}), 0, {nodes[0]}, {edges[0]});
                auto c = m.compile(ModelCompileLevel::Direct);
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } reachability;

    class Trees : public Test::Base {
    public:
        Trees() : Test::Base("Model::Posting::Graph::Trees") {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full}) {
                {
                    Gecode::Model m;
                    auto first = m.bool_var(), ordinary = m.bool_var(), second = m.bool_var();
                    auto observed = std::make_shared<std::array<bool, 2>>(std::array<bool, 2>{{false, false}});
                    tree(m, IntArgs(), IntArgs(), 0, {first}, {});
                    post(m, "after-first-tree", {{}, {first}},
                         ModelPropagatorCallback([observed](ModelPropagatorContext& context) {
                             context.home().status();
                             (*observed)[0] = context.bool_var(0).assigned() && context.bool_var(0).val() == 1;
                         }));
                    rel(m, ordinary, IRT_EQ, 1);
                    tree(m, IntArgs(), IntArgs(), 0, {second}, {});
                    post(m, "after-second-tree", {{}, {second}},
                         ModelPropagatorCallback([observed](ModelPropagatorContext& context) {
                             context.home().status();
                             (*observed)[1] = context.bool_var(0).assigned() && context.bool_var(0).val() == 1;
                         }));
                    if (m.compile(level).root()->status() == SS_FAILED || !(*observed)[0] || !(*observed)[1])
                        return false;
                }
            }
            {
                Gecode::Model m;
                auto e = m.bool_vars(2, 1, 1);
                auto c = m.int_var(-10, 10);
                weighted_spanning_tree(m, 3, IntArgs({0, 1}), IntArgs({1, 2}), IntArgs({-3, 0}), {e[0], e[1]}, c);
                auto x = m.compile();
                if (x.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto e = m.bool_vars(2, 1, 1);
                auto c = m.int_var(-10, 10);
                d_weighted_spanning_tree(m, 3, IntArgs({0, 1}), IntArgs({1, 2}), IntArgs({4, -3}), 0, {e[0], e[1]}, c);
                auto x = m.compile();
                auto r = x.root();
                if (r->status() == SS_FAILED || !r->var(c).assigned() || r->var(c).val() != 1)
                    return false;
            }
            {
                Gecode::Model m;
                auto e = m.bool_vars(1, 1, 1);
                weighted_spanning_tree(m, 2, IntArgs({0}), IntArgs({1}), IntArgs({0}), {e[0]}, 0);
                if (m.compile().root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto e = m.bool_vars(1, 1, 1);
                weighted_spanning_tree(m, 2, IntArgs({0}), IntArgs({1}), IntArgs({-3}), {e[0]}, -3);
                auto x = m.compile();
                if (x.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto n = m.bool_vars(1, 1, 1), e = m.bool_vars(1, 1, 1);
                tree(m, IntArgs({0}), IntArgs({0}), 0, {n[0]}, {e[0]});
                if (m.compile().root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto c = m.int_var(0, 0);
                weighted_spanning_tree(m, 1, IntArgs(), IntArgs(), IntArgs(), {}, c);
                if (m.compile().root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto c = m.int_var(0, 0);
                weighted_spanning_tree(m, 2, IntArgs(), IntArgs(), IntArgs(), {}, c);
                if (m.compile().root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model foreign;
                auto q = foreign.bool_var();
                Gecode::Model m;
                auto n = m.bool_var();
                try {
                    tree(m, IntArgs({0}), IntArgs({0}), 0, {n}, {q});
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
            }
            {
                Gecode::Model m;
                auto e = m.bool_vars(1, 1, 1);
                auto root = m.int_var(0, 1), cost = m.int_var(7, 7);
                d_weighted_spanning_tree(m, 2, IntArgs({0}), IntArgs({1}), IntArgs({7}), root, {e[0]}, cost);
                Gecode::Model copy(m);
                auto c = copy.compile();
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                (void)m.int_aux(-9, 9);
                (void)m.bool_aux();
                auto n = m.bool_vars(2, 1, 1), e = m.bool_vars(1, 1, 1);
                auto root = m.int_var(0, 1), cost = m.int_var(7, 7);
                d_weighted_spanning_tree(m, 2, IntArgs({0}), IntArgs({1}), IntArgs({7}), root, {e[0]}, cost);
                Gecode::Model copy(m);
                auto c = copy.compile();
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto n = m.bool_var();
                auto r = m.int_var(2, 3);
                dtree(m, IntArgs(), IntArgs(), r, {n}, {});
                try {
                    (void)m.compile(ModelCompileLevel::Direct);
                    return false;
                } catch (const ModelInvalidArgument& e) {
                    if (std::string(e.what()) != "Model::compile: dtree: variable root domain outside node range")
                        return false;
                }
            }
            {
                Gecode::Model m;
                auto e = m.bool_var();
                auto r = m.int_var(2, 3), c = m.int_var(0, 1);
                d_weighted_spanning_tree(m, 2, IntArgs({0}), IntArgs({1}), IntArgs({1}), r, {e}, c);
                try {
                    (void)m.compile(ModelCompileLevel::Direct);
                    return false;
                } catch (const ModelInvalidArgument& x) {
                    if (std::string(x.what()) !=
                        "Model::compile: d_weighted_spanning_tree: variable root domain outside node range")
                        return false;
                }
            }
            {
                Gecode::Model m;
                auto e = m.bool_vars(3);
                auto rev = Inspector::revision(m);
                try {
                    weighted_spanning_tree(m, 4, IntArgs({0, 1, 2}), IntArgs({1, 2, 3}),
                                           IntArgs({Int::Limits::max, Int::Limits::max, Int::Limits::max}),
                                           {e[0], e[1], e[2]}, 0);
                    return false;
                } catch (const ModelLimitExceeded&) {
                    // Expected
                }
                try {
                    weighted_spanning_tree(m, static_cast<unsigned>(Int::Limits::max) + 1U, IntArgs(), IntArgs(),
                                           IntArgs(), {}, 0);
                    return false;
                } catch (const ModelLimitExceeded&) {
                    // Expected
                }
                if (Inspector::revision(m) != rev || m.operation_count() != 0)
                    return false;
            }
            return true;
        }
    } trees;

    class PathsAndSteiner : public Test::Base {
    public:
        PathsAndSteiner() : Test::Base("Model::Posting::Graph::PathsAndSteiner") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto n = m.bool_vars(3, 1, 1), e = m.bool_vars(2, 1, 1);
                bounded_dpath(m, IntArgs({0, 1}), IntArgs({1, 2}), IntArgs({-3, 2}), 0, 2, {n[0], n[1], n[2]},
                              {e[0], e[1]}, -1);
                auto c = m.compile();
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto n = m.bool_vars(1, 1, 1), e = m.bool_vars(1, 1, 1);
                graph_path(m, IntArgs({0}), IntArgs({0}), 0, 0, {n[0]}, {e[0]});
                if (m.compile().root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto n = m.bool_vars(2, 1, 1), e = m.bool_vars(2, 1, 1);
                dpath(m, IntArgs({0, 0}), IntArgs({1, 1}), 0, 1, {n[0], n[1]}, {e[0], e[1]});
                if (m.compile().root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto n = m.bool_vars(3, 1, 1), e = m.bool_vars(2, 1, 1);
                auto c = m.int_var(-1, -1);
                bounded_path(m, IntArgs({0, 1}), IntArgs({1, 2}), IntArgs({-3, 2}), 2, 0, {n[0], n[1], n[2]},
                             {e[0], e[1]}, c);
                auto x = m.compile();
                auto r = x.root();
                if (r->status() == SS_FAILED || !r->var(c).assigned() || r->var(c).val() != -1)
                    return false;
            }
            {
                Gecode::Model m;
                auto n = m.bool_vars(3, 1, 1), e = m.bool_vars(2, 1, 1);
                auto c = m.int_var(-1, -1);
                dsteiner(m, IntArgs({0, 1}), IntArgs({1, 2}), IntArgs({-3, 2}), 0, {n[0], n[1], n[2]}, {e[0], e[1]}, c);
                if (m.compile().root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto n = m.bool_var(1, 1);
                steiner(m, IntArgs(), IntArgs(), IntArgs(), {n}, {}, 0);
                auto c = m.compile();
                if (c.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                (void)m.bool_aux();
                auto n = m.bool_vars(3, 1, 1), e = m.bool_vars(2, 1, 1);
                auto s = m.int_var(0, 0), z = m.int_var(2, 2), c = m.int_var(-1, -1);
                bounded_dpath(m, IntArgs({0, 1}), IntArgs({1, 2}), IntArgs({-3, 2}), s, z, {n[0], n[1], n[2]},
                              {e[0], e[1]}, c);
                Gecode::Model copy(m);
                auto x = copy.compile();
                if (x.root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model foreign;
                auto q = foreign.bool_var();
                Gecode::Model m;
                auto n = m.bool_var();
                try {
                    dpath(m, IntArgs({0}), IntArgs({0}), 0, 0, {n}, {q});
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
            }
            {
                Gecode::Model m;
                auto n = m.bool_vars(4), e = m.bool_vars(3);
                auto revision = Inspector::revision(m);
                try {
                    bounded_path(m, IntArgs({0, 1, 2}), IntArgs({1, 2, 3}),
                                 IntArgs({Int::Limits::max, Int::Limits::max, Int::Limits::max}), 0, 3,
                                 {n[0], n[1], n[2], n[3]}, {e[0], e[1], e[2]}, 0);
                    return false;
                } catch (const ModelLimitExceeded&) {
                    // Expected
                } catch (...) {
                    return false;
                }
                if (Inspector::revision(m) != revision || m.operation_count() != 0)
                    return false;
            }
            {
                Gecode::Model m;
                auto n = m.bool_var();
                auto s = m.int_var(2, 3);
                dpath(m, IntArgs(), IntArgs(), s, 0, {n}, {});
                try {
                    (void)m.compile(ModelCompileLevel::Direct);
                    return false;
                } catch (const ModelInvalidArgument& e) {
                    if (std::string(e.what()) != "Model::compile: dpath: variable source domain outside node range")
                        return false;
                }
            }
            return true;
        }
    } paths_and_steiner;

    class NetworkFlowRows : public Test::Base {
    public:
        NetworkFlowRows() : Test::Base("Model::Posting::Flow::NetworkFlowRows") {}
        bool
        run() override {
            {
                Gecode::Model model;
                auto f = model.int_vars(1, 0, 3);
                network_flow(model, IntArgs({1}), IntArgs({2}), IntArgs({2, -2}), f);
                branch(model, f, INT_VAR_NONE(), INT_VAL_MIN());
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 1)
                    return false;
            }
            {
                Gecode::Model model;
                auto f = model.int_vars(1, 0, 1);
                network_flow(model, IntArgs({1}), IntArgs({2}), IntArgs({2, -2}), f);
                if (solutions(model.compile(ModelCompileLevel::Direct).root().release()) != 0)
                    return false;
            }
            {
                Gecode::Model model;
                auto f = model.int_vars(2, 0, 2);
                auto cost = model.int_var(9, 9);
                network_flow_cost(model, IntArgs({1, 1}), IntArgs({2, 2}), IntArgs({3, -3}), IntArgs({2, 5}), f, cost);
                branch(model, f, INT_VAR_NONE(), INT_VAL_MIN());
                auto compiled = model.compile(ModelCompileLevel::Direct);
                if (solutions(compiled.root().release()) != 1)
                    return false;
            }
            {
                Gecode::Model model;
                auto f = model.int_vars(1, 0, 2);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto revision = Inspector::revision(model);
                try {
                    network_flow(model, IntArgs({1, 2}), IntArgs({2}), IntArgs({0, 0}), f);
                    return false;
                } catch (const Int::ArgumentSizeMismatch&) {
                    // Expected
                }
                try {
                    network_flow(model, IntArgs({0}), IntArgs({2}), IntArgs({0, 0}), f);
                    return false;
                } catch (const ModelOutOfRange&) {
                    // Expected
                }
                if (model.operation_count() != 0 || Inspector::revision(model) != revision)
                    return false;
            }
            {
                const int nodes = 4096, arcs = nodes - 1;
                Gecode::Model parent;
                auto f = parent.int_vars(arcs, 0, 1);
                Gecode::Model model(parent);
                IntArgs from(arcs), to(arcs), balance(nodes);
                for (int i = 0; i < arcs; i++) {
                    from[i] = i + 1;
                    to[i] = i + 2;
                }
                for (int i = 0; i < nodes; i++)
                    balance[i] = 0;
                network_flow(model, from, to, balance, f);
                if (model.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                Gecode::Model model;
                auto plain = model.int_vars(1, 1, 1);
                auto priced = model.int_vars(2, 1, 2);
                rel(model, priced[0] == 1);
                auto cost = model.int_var(12, 12);
                network_flow(model, IntArgs({1}), IntArgs({2}), IntArgs({1, -1}), plain);
                network_flow_cost(model, IntArgs({1, 1}), IntArgs({2, 2}), IntArgs({3, -3}), IntArgs({2, 5}), priced,
                                  cost);
                auto compiled = model.compile(level);
                const auto records = Compiled::Flow::records(compiled);
                if (records.size() != 2 || !Compiled::Flow::weights(compiled, 0).empty() ||
                    Compiled::Flow::weights(compiled, 1).size() != 2 || Compiled::Flow::weights(compiled, 1)[0] != 2 ||
                    Compiled::Flow::weights(compiled, 1)[1] != 5 || Compiled::Flow::from(compiled, 1)[0] != 1 ||
                    Compiled::Flow::to(compiled, 1)[1] != 2 || Compiled::Flow::balances(compiled, 1)[0] != 3 ||
                    compiled.root()->status() == SS_FAILED)
                    return false;
            }
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                Gecode::Model model;
                auto a = model.int_vars(2, 1, 2);
                rel(model, a[0] == 1);
                auto b = model.int_vars(1, 1, 1);
                auto c = model.int_vars(1, 2, 2);
                auto ac = model.int_var(8, 8), cc = model.int_var(22, 22);
                network_flow_cost(model, IntArgs({1, 1}), IntArgs({2, 2}), IntArgs({3, -3}), IntArgs({4, 2}), a, ac);
                network_flow(model, IntArgs({1}), IntArgs({2}), IntArgs({1, -1}), b);
                network_flow_cost(model, IntArgs({1}), IntArgs({2}), IntArgs({2, -2}), IntArgs({11}), c, cc);
                auto compiled = model.compile(level);
                if (Compiled::Flow::records(compiled).size() != 3 || Compiled::Flow::weights(compiled, 0).size() != 2 ||
                    Compiled::Flow::weights(compiled, 0)[0] != 4 || !Compiled::Flow::weights(compiled, 1).empty() ||
                    Compiled::Flow::weights(compiled, 2).size() != 1 || Compiled::Flow::weights(compiled, 2)[0] != 11 ||
                    compiled.root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } network_flow_rows;

    class ArrayUpdate : public Test::Base {
    public:
        ArrayUpdate() : Test::Base("Model::Posting::Arrays::Update") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto a = m.int_vars(3, 1, 3), o = m.int_vars(3, 1, 9);
                auto p = m.int_var(4, 4), v = m.int_var(9, 9);
                for (int i = 0; i < 3; i++)
                    rel(m, a[i] == i + 1);
                write(m, 3, {a[0], a[1], a[2]}, p, v, {o[0], o[1], o[2]}, IPL_ADVANCED);
                rel(m, o[0] == 1);
                rel(m, o[1] == 9);
                rel(m, o[2] == 3);
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto a = m.int_vars(2, 0, 0), o = m.int_vars(2, 0, 9);
                auto p = m.int_vars(2, 1, 1), v = m.int_vars(2, 4, 5);
                rel(m, v[0] == 4);
                rel(m, v[1] == 5);
                writes(m, 1, {a[0], a[1]}, {p[0], p[1]}, {v[0], v[1]}, {o[0], o[1]});
                if (m.compile(ModelCompileLevel::Basic).root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto a = m.int_vars(2, 0, 0), o = m.int_vars(2, 0, 9);
                auto p = m.int_vars(2, 1, 1), v = m.int_vars(2, 4, 5);
                rel(m, v[0] == 4);
                rel(m, v[1] == 5);
                rel(m, o[0] == 5);
                rel(m, o[1] == 0);
                writes_seq(m, 1, {a[0], a[1]}, {p[0], p[1]}, {v[0], v[1]}, {o[0], o[1]});
                if (m.compile(ModelCompileLevel::Advanced).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model source;
                auto a = source.int_var(1, 1), o = source.int_var(2, 2);
                auto p = source.int_var(1, 1), v = source.int_var(2, 2);
                write(source, 1, {a}, p, v, {o});
                write(source, 1, {a}, p, v, {o});
                if (!legalizes_independently_of_cse(Gecode::Model(source)))
                    return false;
            }
            {
                Gecode::Model m;
                auto a = m.int_var(3, 3), o = m.int_var(3, 3);
                auto p = m.int_var(99, 99), v = m.int_var(8, 8);
                write(m, 1, {a}, p, v, {o});
                writes_seq(m, 1, {a}, {p}, {v}, {o});
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto a = m.int_var(3, 3), o = m.int_var(3, 3);
                auto p = m.int_var(99, 99), v = m.int_var(8, 8);
                writes(m, 1, {a}, {p}, {v}, {o});
                if (m.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                std::vector<IntRef> empty;
                auto p = m.int_var(1, 1), v = m.int_var(8, 8);
                write(m, 1, empty, p, v, empty);
                writes_seq(m, 1, empty, {p}, {v}, empty);
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } array_update;

    class DirectAutomaton : public Space {
        IntVarArray variables;

    public:
        DirectAutomaton(int count, int minimum, int maximum, const DFA& dfa, IntPropLevel ipl)
            : variables(*this, count, minimum, maximum) {
            extensional(*this, variables, dfa, ipl);
            branch(*this, variables, INT_VAR_NONE(), INT_VAL_MIN());
        }
        DirectAutomaton(DirectAutomaton& space) : Space(space) {
            variables.update(*this, space.variables);
        }
        Space*
        copy() override {
            return new DirectAutomaton(*this);
        }
    };

    class DirectBoolAutomaton : public Space {
        BoolVarArray variables;

    public:
        explicit DirectBoolAutomaton(const DFA& dfa) : variables(*this, 3, 0, 1) {
            extensional(*this, variables, dfa);
            branch(*this, variables, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        }
        DirectBoolAutomaton(DirectBoolAutomaton& space) : Space(space) {
            variables.update(*this, space.variables);
        }
        Space*
        copy() override {
            return new DirectBoolAutomaton(*this);
        }
    };

    struct AutomatonResult {
        unsigned int solutions;
        Search::Statistics statistics;
    };

    template <class SpaceType>
    AutomatonResult
    automaton_result(SpaceType* root) {
        DFS<SpaceType> search(root);
        delete root;
        unsigned int count = 0;
        while (std::unique_ptr<SpaceType> solution{search.next()})
            ++count;
        return {count, search.statistics()};
    }

    /// Whether \a inspected lists the transitions of \a dfa in order.
    bool
    same_transitions(std::span<const DFA::Transition> inspected, const DFA& dfa) {
        std::size_t i = 0;
        for (DFA::Transitions t(dfa); t(); ++t, ++i)
            if (i >= inspected.size() || inspected[i].i_state != t.i_state() || inspected[i].symbol != t.symbol() ||
                inspected[i].o_state != t.o_state())
                return false;
        return i == inspected.size();
    }

    class AutomatonFamily : public Test::Base {
    public:
        AutomatonFamily() : Test::Base("Model::Posting::Extensional::AutomatonFamily") {}
        bool
        run() override {
            struct FamilyCase {
                int count, minimum, maximum;
                DFA dfa;
                IntPropLevel ipl;
            };
            const std::vector<FamilyCase> cases = {
                {4, 0, 1, DFA(0, {{0, 0, 0}, {0, 1, 1}, {1, 0, 0}}, {0, 1}), IPL_DOM},
                {3, 0, 2, DFA(0, {{0, 0, 0}, {0, 1, 1}, {1, 2, 0}}, {0}), IPL_VAL}};
            for (const FamilyCase& candidate : cases) {
                const AutomatonResult direct = automaton_result(new DirectAutomaton(
                    candidate.count, candidate.minimum, candidate.maximum, candidate.dfa, candidate.ipl));
                Gecode::Model source;
                auto variables =
                    source.int_vars(static_cast<std::size_t>(candidate.count), candidate.minimum, candidate.maximum);
                extensional(source, variables, candidate.dfa, candidate.ipl);
                branch(source, variables, INT_VAR_NONE(), INT_VAL_MIN());
                Gecode::Model copy(source);
                rel(source, variables[0] == candidate.minimum);
                if (copy.operation_count() != 2)
                    return false;
                for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                    CompiledModel compiled = copy.compile(level);
                    const AutomatonResult modeled = automaton_result(compiled.root().release());
                    if (modeled.solutions != direct.solutions || modeled.statistics.node != direct.statistics.node ||
                        modeled.statistics.fail != direct.statistics.fail)
                        return false;
                    const auto records = Compiled::Automaton::records(compiled);
                    if (records.size() != 1 ||
                        Compiled::Automaton::variables(compiled, 0).size() !=
                            static_cast<std::size_t>(candidate.count) ||
                        Compiled::Automaton::transitions(compiled, 0).size() !=
                            static_cast<std::size_t>(candidate.dfa.n_transitions()) ||
                        records[0].final_first() != candidate.dfa.final_fst() ||
                        records[0].final_end() != candidate.dfa.final_lst() || records[0].ipl() != candidate.ipl)
                        return false;
                    if (!same_transitions(Compiled::Automaton::transitions(compiled, 0), candidate.dfa))
                        return false;
                }
            }

            // The DFA goes out of scope before either compiled root is constructed.
            Gecode::Model booleans;
            auto refs = booleans.bool_vars(2);
            BoolAux auxiliary = booleans.bool_aux();
            std::vector<Gecode::Model::BoolExpr> mixed{refs[0], auxiliary, refs[1]};
            const DFA boolean_dfa(0, {{0, 0, 1}, {0, 1, 4}, {1, 1, 2}, {4, 0, 5}, {2, 0, 3}, {5, 1, 3}}, {3});
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            const AutomatonResult direct_bool = automaton_result(new DirectBoolAutomaton(boolean_dfa));
            {
                DFA temporary(0, {{0, 0, 1}, {0, 1, 4}, {1, 1, 2}, {4, 0, 5}, {2, 0, 3}, {5, 1, 3}}, {3});
                extensional(booleans, mixed, temporary);
            }
            branch(booleans, mixed, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            const auto before = booleans.operation_count();
            try {
                extensional(booleans, std::vector<Gecode::Model::BoolExpr>{refs[0], Gecode::Model::BoolExpr{}},
                            boolean_dfa);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (booleans.operation_count() != before)
                return false;
            Gecode::Model copied(booleans);
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                CompiledModel compiled = copied.compile(level);
                const auto records = Compiled::Automaton::records(compiled);
                if (records.size() != 1 || !records[0].boolean() ||
                    Compiled::Automaton::variables(compiled, 0).size() != 3)
                    return false;
                for (int root = 0; root < 2; root++) {
                    const AutomatonResult modeled = automaton_result(compiled.root().release());
                    if (modeled.solutions != direct_bool.solutions ||
                        modeled.statistics.node != direct_bool.statistics.node ||
                        modeled.statistics.fail != direct_bool.statistics.fail)
                        return false;
                }
            }

            Gecode::Model first, second;
            IntRef foreign = second.int_var(0, 1);
            try {
                extensional(first, {foreign}, cases.front().dfa);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            return first.operation_count() == 0;
        }
    } automaton_family;

    /// The extensional payloads of the ExtensionalPayloads test.
    struct ExtensionalInputs {
        TupleSet rows{3}, pairs{2}, flags{2};
        DFA dfa{0, {{0, 0, 0}, {0, 1, 1}, {1, 2, 0}, {1, 1, 1}}, {0}};
        /// The DFA of regular(y, 2, 2, {1, 2, 1, 0}, 1, {1, 2}).
        DFA regular_dfa{0, {{0, 1, 0}, {0, 2, 1}, {1, 1, 0}}, {0, 1}};

        ExtensionalInputs() {
            rows.add({2, 1, 0}).add({0, 1, 2}).add({1, 1, 1}).add({0, 0, 0}).add({0, 1, 2}).finalize();
            pairs.add({0, 0}).add({0, 2}).add({2, 0}).add({1, 1}).finalize();
            flags.add({0, 1}).add({1, 0}).finalize();
        }
    };

    /// The native twin of the ExtensionalPayloads model.
    class DirectExtensional : public Space {
        IntVarArray x, y;
        BoolVarArray b;

    public:
        explicit DirectExtensional(const ExtensionalInputs& in)
            : x(*this, 6, 0, 2), y(*this, 4, 1, 2), b(*this, 2, 0, 1) {
            extensional(*this, x.slice(0, 1, 3), in.rows);
            extensional(*this, x.slice(3, 1, 3), in.rows);
            extensional(*this, IntVarArgs({x[0], x[3]}), in.pairs);
            extensional(*this, b, in.flags);
            extensional(*this, x.slice(0, 1, 3), in.dfa);
            extensional(*this, x.slice(3, 1, 3), in.dfa);
            extensional(*this, y, in.regular_dfa);
            branch(*this, x, INT_VAR_NONE(), INT_VAL_MIN());
            branch(*this, y, INT_VAR_NONE(), INT_VAL_MIN());
            branch(*this, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        }
        DirectExtensional(DirectExtensional& space) : Space(space) {
            x.update(*this, space.x);
            y.update(*this, space.y);
            b.update(*this, space.b);
        }
        Space*
        copy() override {
            return new DirectExtensional(*this);
        }
    };

    /**
     * Compilation builds one tuple set per distinct table and one DFA per
     * distinct automaton. Every root posts those shared payloads, and the
     * public views still read the authored tuples and transitions. The
     * sharing has no public observable, so the payload store is inspected.
     */
    class ExtensionalPayloads : public Test::Base {
    public:
        ExtensionalPayloads() : Test::Base("Model::Posting::Extensional::Payloads") {}

        /// Return the rows of \a tuples, row by row.
        static std::vector<int>
        flat_rows(const TupleSet& tuples) {
            std::vector<int> values;
            for (int row = 0; row < tuples.tuples(); row++)
                values.insert(values.end(), tuples[row], tuples[row] + tuples.arity());
            return values;
        }

        /// Return the tuple set of \a arity holding the inspected \a rows.
        static TupleSet
        tuple_set(int arity, std::span<const int> rows) {
            TupleSet tuples(arity);
            IntArgs row(arity);
            for (std::size_t first = 0; first < rows.size(); first += static_cast<std::size_t>(arity)) {
                for (int column = 0; column < arity; column++)
                    row[column] = rows[first + static_cast<std::size_t>(column)];
                tuples.add(row);
            }
            tuples.finalize();
            return tuples;
        }

        /// Whether \a dfa has the final states and transitions of \a record.
        static bool
        has_transitions(const DFA& dfa, const ModelAutomatonRecord& record,
                        std::span<const DFA::Transition> transitions) {
            return dfa.final_fst() == record.final_first() && dfa.final_lst() == record.final_end() &&
                   same_transitions(transitions, dfa);
        }

        /// Check the tables of \a compiled against \a in through the views.
        static bool
        tables_match(const CompiledModel& compiled, const ExtensionalInputs& in) {
            const auto& payloads = *Inspector::store(compiled).artifact.payloads;
            std::multiset<std::vector<int>> authored = {flat_rows(in.rows), flat_rows(in.rows), flat_rows(in.pairs),
                                                        flat_rows(in.flags)};
            std::multiset<std::vector<int>> inspected;
            std::set<std::vector<int>> distinct;
            const auto records = Compiled::Table::records(compiled);
            for (std::size_t i = 0; i < records.size(); i++) {
                const auto rows = Compiled::Table::tuples(compiled, i);
                const int arity = static_cast<int>(Compiled::Table::variables(compiled, i).size());
                inspected.emplace(rows.begin(), rows.end());
                std::vector<int> key(rows.begin(), rows.end());
                key.push_back(arity);
                distinct.insert(key);
                const std::uint32_t payload = payloads.table_payload(i);
                if (!check(payload < payloads.tuple_sets.size() &&
                               payloads.tuple_sets[payload] == tuple_set(arity, rows),
                           "each table has a tuple set of its rows"))
                    return false;
            }
            return check(inspected == authored, "views read the authored table rows") &&
                   check(payloads.tuple_sets.size() == distinct.size(), "one tuple set per distinct table");
        }

        /// Check the automata of \a compiled against \a in through the views.
        static bool
        automata_match(const CompiledModel& compiled, const ExtensionalInputs& in) {
            const auto& payloads = *Inspector::store(compiled).artifact.payloads;
            const auto records = Compiled::Automaton::records(compiled);
            std::set<std::vector<int>> distinct;
            unsigned int posted_dfas = 0;
            for (std::size_t i = 0; i < records.size(); i++) {
                const auto transitions = Compiled::Automaton::transitions(compiled, i);
                std::vector<int> key = {records[i].final_first(), records[i].final_end()};
                for (const DFA::Transition& t : transitions)
                    key.insert(key.end(), {t.i_state, t.symbol, t.o_state});
                distinct.insert(key);
                posted_dfas += has_transitions(in.dfa, records[i], transitions) ? 1U : 0U;
                const std::uint32_t payload = payloads.automaton_payload(i);
                if (!check(payload < payloads.automata.size() &&
                               has_transitions(payloads.automata[payload], records[i], transitions),
                           "each automaton has a DFA of its transitions"))
                    return false;
            }
            return check(records.size() == 3 && posted_dfas == 2, "views read the posted DFA transitions") &&
                   check(payloads.automata.size() == distinct.size(), "one DFA per distinct automaton");
        }

        bool
        run() override {
            const ExtensionalInputs in;
            const unsigned int expected = automaton_result(new DirectExtensional(in)).solutions;
            if (!check(expected > 0, "the native twin has solutions"))
                return false;
            Gecode::Model model;
            const auto x = model.int_vars(6, 0, 2);
            const auto y = model.int_vars(4, 1, 2);
            const auto b = model.bool_vars(2);
            const std::vector<IntRef> first = {x[0], x[1], x[2]}, second = {x[3], x[4], x[5]};
            extensional(model, first, in.rows);
            extensional(model, second, in.rows);
            extensional(model, {x[0], x[3]}, in.pairs);
            extensional(model, b, in.flags);
            extensional(model, first, in.dfa);
            extensional(model, second, in.dfa);
            regular(model, y, 2, 2, IntArgs({1, 2, 1, 0}), 1, IntSet({1, 2}));
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, y, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                const CompiledModel compiled = model.compile(level);
                if (!check(Inspector::store(compiled).artifact.payloads != nullptr, "payloads are prepared") ||
                    !tables_match(compiled, in) || !automata_match(compiled, in))
                    return false;
                // Each root posts the prepared payloads; none rebuilds them.
                const auto first = solution_count(compiled);
                const auto second = solution_count(compiled);
                if (!check(first == expected && second == expected, "repeated roots find the native solutions"))
                    return false;
            }
            return true;
        }
    } extensional_payloads;

    /**
     * Lowering shares one array among the constant element payloads with
     * equal values, whatever their result type or dimension. The sharing has
     * no public observable, so the payload store is inspected.
     */
    class ElementPayloads : public Test::Base {
    public:
        ElementPayloads() : Test::Base("Model::Posting::Element::SharedPayloads") {}

        /// Whether the prepared array \a payload of \a payloads holds \a values.
        static bool
        holds(const ModelDetail::ExtensionalPayloads& payloads, std::uint32_t payload, std::span<const int> values) {
            if (payload >= payloads.element_arrays.size())
                return false;
            const IntSharedArray& array = payloads.element_arrays[payload];
            return std::equal(values.begin(), values.end(), &array[0], &array[0] + array.size());
        }

        bool
        run() override {
            Gecode::Model model;
            const auto s = model.int_vars(4, 0, 1);
            const auto x = model.int_vars(3, 0, 1);
            const auto b = model.bool_var();
            element(model, IntArgs({0, 1}), s[0], x[0]);
            element(model, IntArgs({0, 1}), s[1], b);
            element(model, IntArgs({1, 0}), s[2], x[1]);
            element(model, IntArgs({0, 1}), s[2], 0, 2, s[3], 0, 1, x[2]);
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            const auto& payloads = *Inspector::store(compiled).artifact.payloads;
            const auto records = Compiled::Element::records(compiled);
            if (!check(records.size() == 3 && Compiled::Element::records2d(compiled).size() == 1, "the elements stay"))
                return false;
            for (std::size_t i = 0; i < records.size(); i++)
                if (!check(holds(payloads, payloads.element_payload(i), Compiled::Element::constants(compiled, i)),
                           "each element has an array of its values"))
                    return false;
            return check(holds(payloads, payloads.element2d_payload(0), Compiled::Element::constants2d(compiled, 0)),
                         "the 2D element has an array of its values") &&
                   check(payloads.element_arrays.size() == 2, "one array per distinct payload");
        }
    } element_payloads;

    /**
     * Roots post each table with the representation its tuple set was
     * finalized with, as native posting does, so equal rows finalized
     * differently get separate tuple sets.
     */
    class ExtensionalRepresentation : public Test::Base {
    public:
        ExtensionalRepresentation() : Test::Base("Model::Posting::Extensional::Representation") {}

        /// Return the pairs of distinct values of 0..2, finalized with \a epk.
        static TupleSet
        distinct_pairs(ExtensionalPropKind epk) {
            TupleSet tuples(2);
            for (int a = 0; a < 3; a++)
                for (int b = 0; b < 3; b++)
                    if (a != b)
                        tuples.add(IntArgs({a, b}));
            tuples.finalize(epk);
            return tuples;
        }

        bool
        run() override {
            const std::multiset<ExtensionalPropKind> chosen = {EPK_DENSE, EPK_SPARSE, EPK_DENSE_COMPRESSED};
            Gecode::Model model;
            const auto x = model.int_vars(6, 0, 2);
            int first = 0;
            for (ExtensionalPropKind epk : chosen) {
                extensional(model, {x[first], x[first + 1]}, distinct_pairs(epk));
                first += 2;
            }
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                const CompiledModel compiled = model.compile(level);
                const auto& payloads = *Inspector::store(compiled).artifact.payloads;
                std::multiset<ExtensionalPropKind> posted;
                for (std::size_t i = 0; i < Compiled::Table::records(compiled).size(); i++) {
                    const std::uint32_t payload = payloads.table_payload(i);
                    if (payload != ModelDetail::ExtensionalPayloads::no_payload)
                        posted.insert(payloads.tuple_sets[payload].representation());
                }
                if (!check(posted == chosen, "each table keeps its representation") ||
                    !check(solution_count(compiled) == 6 * 6 * 6, "the tables keep their solutions"))
                    return false;
            }
            std::ostringstream text;
            print(text, model);
            return check(text.str().contains(" representation=sparse") &&
                             text.str().contains(" representation=compressed"),
                         "the printed tables name their representation");
        }
    } extensional_representation;

    /// Whether \a inspected has two targets for one state and symbol.
    bool
    nondeterministic(std::span<const DFA::Transition> inspected) {
        for (std::size_t i = 0; i < inspected.size(); i++)
            for (std::size_t j = i + 1; j < inspected.size(); j++)
                if (inspected[i].i_state == inspected[j].i_state && inspected[i].symbol == inspected[j].symbol)
                    return true;
        return false;
    }

    /**
     * Return options at \a level with a user pass after regular-to-dfa
     * that counts the transitions it sees in \a seen.
     */
    ModelCompileOptions
    observed_automata(ModelCompileLevel level, std::size_t& seen) {
        ModelCompileOptions options(level);
        model_add_pass(options, "test/observe-automata", ModelPassPlacement::after("regular-to-dfa"),
                       [&seen](ModelPassContext& context) {
                           seen = 0;
                           const auto records = ModelAutomaton::records(context);
                           for (const auto& entry : records)
                               seen += ModelAutomaton::transitions(context, entry.index).size();
                       });
        return options;
    }

    /// Whether \a modeled explores the tree of \a direct.
    bool
    same_search(const AutomatonResult& modeled, const AutomatonResult& direct) {
        return modeled.solutions == direct.solutions && modeled.statistics.node == direct.statistics.node &&
               modeled.statistics.fail == direct.statistics.fail;
    }

    /**
     * Whether \a model, with its one automaton record, searches as
     * \a direct does and keeps the transitions of \a dfa, at every level
     * and with a user pass.
     */
    bool
    matches_automaton(const Gecode::Model& model, const DFA& dfa, const AutomatonResult& direct) {
        for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                        ModelCompileLevel::Advanced, ModelCompileLevel::Full})
            for (bool user_pass : {false, true}) {
                std::size_t seen = 0;
                const CompiledModel compiled =
                    user_pass ? model.compile(observed_automata(level, seen)) : model.compile(level);
                if (Compiled::Automaton::records(compiled).size() != 1 ||
                    !same_transitions(Compiled::Automaton::transitions(compiled, 0), dfa) ||
                    (user_pass && std::cmp_not_equal(seen, dfa.n_transitions())) ||
                    !same_search(automaton_result(compiled.root().release()), direct)) {
                    olog << "automaton differs at level " << static_cast<int>(level)
                         << (user_pass ? " with a user pass\n" : "\n");
                    return false;
                }
            }
        return true;
    }

    /// NFAs from DFA::nfa and regular_nfa keep their nondeterminism.
    class NondeterministicAutomaton : public Test::Base {
    public:
        NondeterministicAutomaton() : Test::Base("Model::Posting::Extensional::NondeterministicAutomaton") {}
        bool
        run() override {
            return integer_nfa() && boolean_nfa() && regular_nfa_transitions() && sparse_states();
        }

    private:
        /// Words over 0..2 that end in 0 then 1, guessing where the end starts.
        static bool
        integer_nfa() {
            const DFA nfa = DFA::nfa(1, {{1, 0, 1}, {1, 1, 1}, {1, 2, 1}, {1, 0, 2}, {2, 1, 3}}, {3});
            for (IntPropLevel ipl : {IPL_DEF, IPL_DOM}) {
                const AutomatonResult direct = automaton_result(new DirectAutomaton(4, 0, 2, nfa, ipl));
                Gecode::Model model;
                const auto x = model.int_vars(4, 0, 2);
                extensional(model, x, nfa, ipl);
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                if (direct.solutions != 9 || !matches_automaton(model, nfa, direct) ||
                    !nondeterministic(Compiled::Automaton::transitions(model.compile(ModelCompileLevel::Direct), 0)))
                    return false;
            }
            return true;
        }
        /// Boolean words of length three that end in 1 then 0.
        static bool
        boolean_nfa() {
            const DFA nfa = DFA::nfa(1, {{1, 0, 1}, {1, 1, 1}, {1, 1, 2}, {2, 0, 3}}, {3});
            const AutomatonResult direct = automaton_result(new DirectBoolAutomaton(nfa));
            Gecode::Model model;
            const auto b = model.bool_vars(3);
            extensional(model, b, nfa);
            branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            return direct.solutions == 2 && matches_automaton(model, nfa, direct) &&
                   nondeterministic(Compiled::Automaton::transitions(model.compile(ModelCompileLevel::Direct), 0));
        }
        /// regular_nfa lowers its five transitions, not a determinized four.
        static bool
        regular_nfa_transitions() {
            const DFA nfa = DFA::nfa(1, {{1, 1, 1}, {1, 1, 2}, {1, 2, 1}, {2, 1, 2}, {2, 2, 1}}, {2});
            const AutomatonResult direct = automaton_result(new DirectAutomaton(3, 1, 2, nfa, IPL_DOM));
            Gecode::Model model;
            const auto x = model.int_vars(3, 1, 2);
            const std::vector<IntSet> cells = {IntSet({1, 2}), IntSet({1}), IntSet({2}), IntSet({1})};
            regular_nfa(model, std::vector<IntRef>(x.begin(), x.end()), 2, 2, cells, 1, IntSet({2}), IPL_DOM);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            return nfa.n_transitions() == 5 && direct.solutions == 4 && matches_automaton(model, nfa, direct);
        }
        /// Sparse state ids keep the native transitions, with and without
        /// nondeterminism.
        static bool
        sparse_states() {
            const DFA dfa(0, {{0, 0, 1000000}, {1000000, 1, 2000000}, {2000000, 0, 1000000}}, {2000000});
            const DFA nfa = DFA::nfa(0, {{0, 0, 0}, {0, 0, 1000000}, {0, 1, 0}, {1000000, 1, 2000000}}, {2000000});
            for (const DFA* automaton : {&dfa, &nfa}) {
                const AutomatonResult direct = automaton_result(new DirectAutomaton(4, 0, 1, *automaton, IPL_DEF));
                Gecode::Model model;
                const auto x = model.int_vars(4, 0, 1);
                extensional(model, x, *automaton);
                branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
                const unsigned int words = automaton == &dfa ? 1 : 4;
                if (direct.solutions != words || !matches_automaton(model, *automaton, direct))
                    return false;
            }
            return true;
        }
    } nondeterministic_automaton;

}} // namespace Test::Model

// STATISTICS: test-model
