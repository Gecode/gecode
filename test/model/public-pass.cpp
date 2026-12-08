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
 * User passes written against the installed Model headers only. The
 * include guard check at the end of the file keeps the private headers
 * out, so these tests show what an application pass can do.
 */

#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/records/automaton.hh>
#include <gecode/model/records/boolean.hh>
#include <gecode/model/records/branching.hh>
#include <gecode/model/records/channel.hh>
#include <gecode/model/records/custom.hh>
#include <gecode/model/records/distance.hh>
#include <gecode/model/records/element.hh>
#include <gecode/model/records/expression.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/records/float.hh>
#include <gecode/model/records/flow.hh>
#include <gecode/model/records/global.hh>
#include <gecode/model/records/graph.hh>
#include <gecode/model/records/linear.hh>
#include <gecode/model/records/packing.hh>
#include <gecode/model/passes.hh>
#include <gecode/model/records/scheduling.hh>
#include <gecode/model/records/set.hh>
#include <gecode/model/records/table.hh>
#include <gecode/search.hh>

#include "test/test.hh"

#include <cstdint>
#include <cstdlib>
#include <functional>
#include <limits>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace Test::Model {

    using namespace Gecode;

    namespace {

        /// Return \a holds, logging \a description to olog when it does not hold.
        bool
        expect(bool holds, const char* description) {
            if (!holds)
                olog << "Model check failed: " << description << '\n';
            return holds;
        }

        /// The number of entry operations that each public view yields, by
        /// view name.
        using ViewCounts = std::map<std::string, std::size_t>;

        /// Return the number of operations of every public view of \a context.
        ViewCounts
        view_counts(const ModelPassContext& context) {
            ViewCounts counts{{"linear", ModelIntLinear::records(context).size()},
                              {"distinct", ModelDistinct::records(context).size()},
                              {"table", ModelTable::records(context).size()},
                              {"element", ModelElement::records(context).size()},
                              {"element2d", ModelElement::records2d(context).size()},
                              {"arithmetic", ModelIntArithmetic::records(context).size()},
                              {"factor", ModelIntFactor::records(context).size()},
                              {"extrema", ModelExtrema::records(context).size()},
                              {"distance", ModelDistance::records(context).size()},
                              {"automaton", ModelAutomaton::records(context).size()},
                              {"cost", ModelAutomaton::cost_records(context).size()},
                              {"flow", ModelFlow::records(context).size()},
                              {"reified-linear", ModelReifiedLinear::records(context).size()},
                              {"bool-linear", ModelBoolLinear::records(context).size()},
                              {"bool-relation", ModelBoolRelation::records(context).size()},
                              {"bool-connective", ModelBoolConnective::records(context).size()},
                              {"bool-aggregate", ModelBoolAggregate::records(context).size()},
                              {"clause", ModelClause::records(context).size()},
                              {"raw-clause", ModelClause::raw_records(context).size()},
                              {"channel", ModelChannel::records(context).size()},
                              {"array-channel", ModelArrayChannel::records(context).size()},
                              {"ite", ModelIte::records(context).size()},
                              {"int-global", ModelIntGlobal::records(context).size()},
                              {"count-global", ModelCountGlobal::records(context).size()},
                              {"order", ModelOrder::records(context).size()},
                              {"symmetry", ModelSymmetry::records(context).size()},
                              {"array-update", ModelArrayUpdate::records(context).size()},
                              {"int-expression", ModelIntExpression::records(context).size()},
                              {"bool-expression", ModelBoolExpression::records(context).size()},
                              {"regular", ModelRegular::records(context).size()},
                              {"regular-nfa", ModelRegularNfa::records(context).size()},
                              {"reachability", ModelReachability::records(context).size()},
                              {"tree", ModelTree::records(context).size()},
                              {"weighted-tree", ModelWeightedTree::records(context).size()},
                              {"graph-path", ModelGraphPath::records(context).size()},
                              {"steiner", ModelSteiner::records(context).size()},
                              {"unary", ModelUnary::records(context).size()},
                              {"cumulative", ModelCumulative::records(context).size()},
                              {"span", ModelSpan::records(context).size()},
                              {"packing", ModelPacking::records(context).size()},
                              {"packing-assign", ModelPackingAssign::records(context).size()},
                              {"int-branch", ModelIntBranch::records(context).size()},
                              {"bool-branch", ModelBoolBranch::records(context).size()},
                              {"custom-propagator", ModelCustom::records(context).size()},
                              {"custom-brancher", ModelCustom::brancher_records(context).size()},
                              {"branch-object", ModelCustom::branch_object_records(context).size()},
                              {"trace", ModelCustom::trace_records(context).size()},
                              {"open-int-list", ModelOpenIntList::records(context).size()}};
#ifdef GECODE_HAS_SET_VARS
            counts.insert({{"set-branch", ModelSetBranch::records(context).size()},
                           {"set", ModelSetConstraint::records(context).size()},
                           {"set-global", ModelSetGlobal::records(context).size()},
                           {"set-array", ModelSetArray::records(context).size()},
                           {"set-channel", ModelSetChannel::records(context).size()},
                           {"set-expression", ModelSetExpression::records(context).size()}});
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            counts.insert({{"float-branch", ModelFloatBranch::records(context).size()},
                           {"float-relation", ModelFloatRelation::records(context).size()},
                           {"float-linear", ModelFloatLinear::records(context).size()},
                           {"float-arithmetic", ModelFloatArithmetic::records(context).size()},
                           {"float-array", ModelFloatArray::records(context).size()},
                           {"float-order", ModelFloatOrder::records(context).size()},
                           {"float-piecewise", ModelFloatPiecewise::records(context).size()},
                           {"float-conditional", ModelFloatConditional::records(context).size()},
                           {"float-neural", ModelFloatNeural::records(context).size()},
                           {"float-channel", ModelFloatChannel::records(context).size()},
                           {"float-expression", ModelFloatExpression::records(context).size()}});
#endif
            return counts;
        }

        /// Return whether \a linear is x != y, storing x and y.
        bool
        disequality(const ModelPassContext& context, const ModelPassRecord<ModelIntLinearRecord>& linear,
                    std::uint32_t& x, std::uint32_t& y) {
            const auto terms = ModelIntLinear::terms(context, linear.index);
            if (linear.record.relation() != IRT_NQ || linear.record.right() != 0 || terms.size() != 2 ||
                terms[0].coefficient() != -terms[1].coefficient() || std::abs(terms[0].coefficient()) != 1)
                return false;
            x = terms[0].variable();
            y = terms[1].variable();
            return true;
        }

        /// Replace a triangle of disequalities by one distinct.
        void
        merge_triangle(ModelPassContext& context) {
            std::vector<ModelPassOperation> edges;
            std::vector<std::uint32_t> vertices;
            for (const auto& row : ModelIntLinear::records(context)) {
                std::uint32_t x, y;
                if (disequality(context, row, x, y)) {
                    edges.push_back(row.operation);
                    vertices.insert(vertices.end(), {x, y});
                }
            }
            std::ranges::sort(vertices);
            vertices.erase(std::ranges::unique(vertices).begin(), vertices.end());
            if (edges.size() != 3 || vertices.size() != 3)
                return;
            std::vector<Gecode::Model::IntExpr> terms;
            terms.reserve(vertices.size());
            for (std::uint32_t vertex : vertices)
                terms.push_back(context.int_expr(vertex));
            context.replace(edges[0], [terms](Gecode::Model& builder) { distinct(builder, terms); });
            context.erase(edges[1]);
            context.erase(edges[2]);
        }

        /// Return the solutions of \a model over \a cells.
        std::vector<std::vector<int>>
        explore(const CompiledModel& model, const std::vector<IntRef>& cells) {
            std::vector<std::vector<int>> solutions;
            const std::unique_ptr<ModelSpace> root = model.root();
            DFS<ModelSpace> search(root.get());
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                std::vector<int> values;
                values.reserve(cells.size());
                for (IntRef cell : cells)
                    values.push_back(solution->var(cell).val());
                solutions.push_back(std::move(values));
            }
            return solutions;
        }

    } // namespace

    /// A public pass merges a triangle of disequalities into a distinct.
    class PublicDistinct : public Test::Base {
    public:
        PublicDistinct() : Test::Base("Model::Pass::PublicDistinct") {}
        bool
        run() override {
            Gecode::Model model;
            const auto x = model.int_vars(4, 0, 2);
            const std::vector<IntRef> cells(x.begin(), x.end());
            rel(model, cells[0] != cells[1]);
            rel(model, cells[1] != cells[2]);
            rel(model, cells[0] != cells[2]);
            rel(model, cells[3] < cells[2]);
            branch(model, cells, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(options, "test/merge-triangle", ModelPassPlacement::before("graph-legalization"),
                           merge_triangle);
            std::size_t distincts = 0;
            model_add_pass(
                options, "test/count-distincts", ModelPassPlacement::after("graph-legalization"),
                [&distincts](ModelPassContext& context) { distincts = ModelDistinct::records(context).size(); });
            const auto before = explore(model.compile(ModelCompileLevel::Direct), cells);
            const auto after = explore(model.compile(options), cells);
            return expect(distincts == 1, "no distinct") && expect(before.size() == 6, "wrong solution count") &&
                   expect(before == after, "solutions differ");
        }
    } public_distinct;

    /// An open global cardinality with bounds needs count legalization.
    class OpenBoundsAfterLegalization : public Test::Base {
    public:
        OpenBoundsAfterLegalization() : Test::Base("Model::Pass::OpenBoundsAfterLegalization") {}
        bool
        run() override {
            Gecode::Model emitted;
            const auto x = emitted.int_vars(2, 0, 2);
            distinct(emitted, {x[0], x[1]});
            ModelCompileOptions late(ModelCompileLevel::Direct);
            model_add_pass(late, "test/open-gcc", ModelPassPlacement::after("count-global-legalization"),
                           [](ModelPassContext& context) {
                               for (const auto& row : ModelDistinct::records(context)) {
                                   const auto a = context.int_expr(0), b = context.int_expr(1);
                                   context.replace(row.operation, [a, b](Gecode::Model& builder) {
                                       gecode_global_cardinality(builder, {a, b}, IntArgs({0}), IntArgs({0}),
                                                                 IntArgs({1}));
                                   });
                               }
                           });
            bool rejected = false;
            try {
                (void)emitted.compile(late);
            } catch (const ModelInvalidState&) {
                rejected = true;
            }
            if (!expect(rejected, "a late open bounds cardinality is accepted"))
                return false;
            Gecode::Model direct;
            const auto y = direct.int_vars(2, 0, 2);
            const std::vector<IntRef> cells(y.begin(), y.end());
            gecode_global_cardinality(direct, {y[0], y[1]}, IntArgs({0}), IntArgs({0}), IntArgs({1}));
            branch(direct, cells, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions after(ModelCompileLevel::Direct);
            model_add_pass(after, "test/no-op", ModelPassPlacement::after("count-global-legalization"),
                           [](ModelPassContext&) {});
            return expect(explore(direct.compile(after), cells).size() == 8, "wrong solution count");
        }
    } open_bounds_after_legalization;

    /// Integer globals without values report none, though their auxiliary
    /// span starts at their presences.
    class IntGlobalValuesWithoutData : public Test::Base {
    public:
        IntGlobalValuesWithoutData() : Test::Base("Model::Pass::IntGlobalValuesWithoutData") {}
        bool
        run() override {
            Gecode::Model model;
            const auto x = model.int_vars(4, 0, 3);
            const auto b = model.bool_vars(4);
            std::vector<Gecode::Model::OptionalIntExpr> optional;
            optional.reserve(4);
            for (int i = 0; i < 4; i++)
                optional.push_back({x[i], b[i]});
            distinct(model, Gecode::Model::OptionalIntExprArgs(optional));
            nvalues(model, x, IRT_EQ, model.int_var(0, 4));
            rel(model, x, IRT_EQ);
            rel(model, x, IRT_NQ);
            ModelCompileOptions options(ModelCompileLevel::Direct);
            std::size_t records = 0, values = 0;
            model_add_pass(options, "test/values", ModelPassPlacement::before("graph-legalization"),
                           [&](ModelPassContext& context) {
                               for (const auto& row : ModelIntGlobal::records(context)) {
                                   records++;
                                   values += ModelIntGlobal::values(context, row.index).size();
                               }
                           });
            (void)model.compile(options);
            return expect(records == 4, "wrong record count") && expect(values == 0, "values reported");
        }
    } int_global_values_without_data;

    namespace {

        /// One variable operand of an operation.
        using Operand = std::pair<ModelVariableType, std::uint32_t>;
        /// The view name and sorted operands of one operation.
        using OperandRow = std::pair<std::string, std::vector<Operand>>;

        using IntExprs = Gecode::Model::IntExprArgs;
        using BoolExprs = Gecode::Model::BoolExprArgs;

        /// The integer variables of a family fixture with their local indexes.
        struct Ints {
            Gecode::Model::IntRefArray refs;
            std::uint32_t first;
        };

        /// The Boolean variables of a family fixture with their local indexes.
        struct Bools {
            Gecode::Model::BoolRefArray refs;
            std::uint32_t first;
        };

        Operand
        integer(const Ints& x, std::uint32_t i) {
            return {ModelVariableType::Integer, x.first + i};
        }

        Operand
        boolean(const Bools& x, std::uint32_t i) {
            return {ModelVariableType::Boolean, x.first + i};
        }

#ifdef GECODE_HAS_SET_VARS
        /// The set variables of a family fixture with their local indexes.
        struct Sets {
            Gecode::Model::SetRefArray refs;
            std::uint32_t first;
        };

        Operand
        set_variable(const Sets& x, std::uint32_t i) {
            return {ModelVariableType::Set, x.first + i};
        }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
        /// The float variables of a family fixture with their local indexes.
        struct Floats {
            Gecode::Model::FloatRefArray refs;
            std::uint32_t first;
        };

        Operand
        float_variable(const Floats& x, std::uint32_t i) {
            return {ModelVariableType::Float, x.first + i};
        }

        using FloatExprs = Gecode::Model::FloatExprArgs;
#endif

        /// Post one operation of every family with a public view.
        class FamilyModel {
        public:
            Gecode::Model model;
            std::vector<OperandRow> expected;
            /// The number of posted operations by view name.
            ViewCounts posted;
            /// The number of posted operations that survive erasing every
            /// editable one.
            std::size_t survivors = 0;

        private:
            std::uint32_t _ints = 0, _bools = 0;
            Ints
            ints(std::size_t n, int min, int max) {
                Ints result{model.int_vars(n, min, max), _ints};
                _ints += static_cast<std::uint32_t>(n);
                return result;
            }
            Bools
            bools(std::size_t n) {
                Bools result{model.bool_vars(n), _bools};
                _bools += static_cast<std::uint32_t>(n);
                return result;
            }
#ifdef GECODE_HAS_SET_VARS
            std::uint32_t _sets = 0;
            Sets
            sets(std::size_t n, int max) {
                Sets result{model.set_vars(n, IntSet::empty, IntSet(0, max)), _sets};
                _sets += static_cast<std::uint32_t>(n);
                return result;
            }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            std::uint32_t _floats = 0;
            Floats
            floats(std::size_t n, FloatNum min, FloatNum max) {
                Floats result{model.float_vars(n, min, max), _floats};
                _floats += static_cast<std::uint32_t>(n);
                return result;
            }
#endif
            void
            expect_row(const std::string& view, std::vector<Operand> operands) {
                std::ranges::sort(operands);
                expected.emplace_back(view, std::move(operands));
                ++posted[view];
            }
            /// Expect the first \a n integers of \a x as the operands of \a view.
            void
            expect_ints(const std::string& view, const Ints& x, std::size_t n) {
                std::vector<Operand> operands;
                operands.reserve(n);
                for (std::uint32_t i = 0; i < n; i++)
                    operands.emplace_back(ModelVariableType::Integer, x.first + i);
                expect_row(view, std::move(operands));
            }
            /// Expect the first \a n Booleans of \a x as the operands of \a view.
            void
            expect_bools(const std::string& view, const Bools& x, std::size_t n) {
                std::vector<Operand> operands;
                operands.reserve(n);
                for (std::uint32_t i = 0; i < n; i++)
                    operands.push_back(boolean(x, i));
                expect_row(view, std::move(operands));
            }
            /// Post one operation of each remaining integer and Boolean family.
            void
            post_boolean_families() {
                const Ints reified = ints(2, 0, 3);
                const Bools reified_control = bools(1);
                linear(model, IntArgs({1, 1}), IntExprs{reified.refs[0], reified.refs[1]}, IRT_LQ, 3,
                       eqv(reified_control.refs[0]));
                expect_row("reified-linear", {boolean(reified_control, 0), integer(reified, 0), integer(reified, 1)});
                const Bools terms = bools(2);
                linear(model, IntArgs({1, 2}), BoolExprs{terms.refs[0], terms.refs[1]}, IRT_LQ, 2);
                expect_bools("bool-linear", terms, 2);
                const Bools relation = bools(2);
                rel(model, relation.refs[0], IRT_LQ, relation.refs[1]);
                expect_bools("bool-relation", relation, 2);
                const Bools connective = bools(3);
                rel(model, connective.refs[0], BOT_AND, connective.refs[1], connective.refs[2]);
                expect_bools("bool-connective", connective, 3);
                const Bools aggregate = bools(3);
                rel(model, BOT_OR, BoolExprs{aggregate.refs[0], aggregate.refs[1]}, aggregate.refs[2]);
                expect_bools("bool-aggregate", aggregate, 3);
                const Bools clause_terms = bools(3);
                clause(model, BOT_OR, BoolExprs{clause_terms.refs[0], clause_terms.refs[1]},
                       BoolExprs{clause_terms.refs[2]}, 1);
                expect_bools("clause", clause_terms, 3);
                const Bools raw = bools(2);
                flatzinc_bool_clause(model,
                                     FlatZincBoolArgs({FlatZincBool(raw.refs[0]), FlatZincBool::constant(false)}),
                                     FlatZincBoolArgs({FlatZincBool(raw.refs[1])}));
                expect_bools("raw-clause", raw, 2);
            }
            /// Post one operation of each remaining integer family except the
            /// expressions.
            void
            post_integer_families() {
                const Bools bool2int_b = bools(1);
                const Ints bool2int_x = ints(1, 0, 1);
                flatzinc_bool2int(model, bool2int_b.refs[0], bool2int_x.refs[0]);
                expect_row("channel", {boolean(bool2int_b, 0), integer(bool2int_x, 0)});
                const Bools channel_b = bools(1);
                const Ints channel_x = ints(1, 0, 1);
                channel(model, channel_b.refs[0], channel_x.refs[0]);
                expect_row("channel", {boolean(channel_b, 0), integer(channel_x, 0)});
                const Ints inverse = ints(4, 0, 1);
                channel(model, IntExprs{inverse.refs[0], inverse.refs[1]}, IntExprs{inverse.refs[2], inverse.refs[3]});
                expect_ints("array-channel", inverse, 4);
                const Bools condition = bools(1);
                const Ints branches = ints(3, 0, 3);
                ite(model, condition.refs[0], branches.refs[0], branches.refs[1], branches.refs[2]);
                expect_row("ite",
                           {boolean(condition, 0), integer(branches, 0), integer(branches, 1), integer(branches, 2)});
                const Ints values = ints(4, 0, 3);
                nvalues(model, IntExprs{values.refs[0], values.refs[1], values.refs[2]}, IRT_EQ, values.refs[3]);
                expect_ints("int-global", values, 4);
                const Ints counted = ints(3, 0, 3);
                count(model, IntExprs{counted.refs[0], counted.refs[1]}, Gecode::Model::IntExpr(1), IRT_EQ,
                      counted.refs[2]);
                expect_ints("count-global", counted, 3);
                const Ints order = ints(4, 0, 3);
                sorted(model, IntExprs{order.refs[0], order.refs[1]}, IntExprs{order.refs[2], order.refs[3]});
                expect_ints("order", order, 4);
                const Ints square = ints(4, 0, 3);
                var_sqr_sym(model, IntExprs{square.refs[0], square.refs[1], square.refs[2], square.refs[3]}, 2);
                expect_ints("symmetry", square, 4);
                const Ints update = ints(6, 0, 1);
                write(model, IntExprs{update.refs[0], update.refs[1]}, update.refs[2], update.refs[3],
                      IntExprs{update.refs[4], update.refs[5]});
                expect_ints("array-update", update, 6);
            }
            /// Expect the first \a n Booleans of \a x and the operands \a others
            /// as the operands of \a view.
            void
            expect_with_bools(const std::string& view, const Bools& x, std::size_t n, std::vector<Operand> others) {
                for (std::uint32_t i = 0; i < n; i++)
                    others.push_back(boolean(x, i));
                expect_row(view, std::move(others));
            }
            /// Post one regular operation of each form and one operation of
            /// each graph family, over the graph 0->1.
            void
            post_regular_and_graph_families() {
                const Ints dfa = ints(2, 1, 2);
                regular(model, IntExprs{dfa.refs[0], dfa.refs[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet({2}));
                expect_ints("regular", dfa, 2);
                const Ints nfa = ints(2, 1, 2);
                regular_nfa(model, IntExprs{nfa.refs[0], nfa.refs[1]}, 2, 2,
                            IntSetArgs{IntSet({1, 2}), IntSet({2}), IntSet({1}), IntSet({2})}, 1, IntSet({2}));
                expect_ints("regular-nfa", nfa, 2);
                const IntArgs from({0}), to({1}), weights({3});
                const Bools reach = bools(3);
                const Ints reach_root = ints(1, 0, 1);
                reachable(model, from, to, reach_root.refs[0], BoolExprs{reach.refs[0], reach.refs[1]},
                          BoolExprs{reach.refs[2]});
                expect_with_bools("reachability", reach, 3, {integer(reach_root, 0)});
                const Bools tree_selectors = bools(3);
                const Ints tree_root = ints(1, 0, 1);
                dtree(model, from, to, tree_root.refs[0], BoolExprs{tree_selectors.refs[0], tree_selectors.refs[1]},
                      BoolExprs{tree_selectors.refs[2]});
                expect_with_bools("tree", tree_selectors, 3, {integer(tree_root, 0)});
                const Bools spanning = bools(1);
                const Ints spanning_cost = ints(1, 0, 9);
                weighted_spanning_tree(model, 2, from, to, weights, BoolExprs{spanning.refs[0]}, spanning_cost.refs[0]);
                expect_with_bools("weighted-tree", spanning, 1, {integer(spanning_cost, 0)});
                const Bools path = bools(3);
                const Ints path_ends = ints(3, 0, 1);
                bounded_dpath(model, from, to, weights, path_ends.refs[0], path_ends.refs[1],
                              BoolExprs{path.refs[0], path.refs[1]}, BoolExprs{path.refs[2]}, path_ends.refs[2]);
                expect_with_bools("graph-path", path, 3,
                                  {integer(path_ends, 0), integer(path_ends, 1), integer(path_ends, 2)});
                const Bools steiner_selectors = bools(3);
                const Ints steiner_cost = ints(1, 0, 9);
                steiner(model, from, to, weights, BoolExprs{steiner_selectors.refs[0], steiner_selectors.refs[1]},
                        BoolExprs{steiner_selectors.refs[2]}, steiner_cost.refs[0]);
                expect_with_bools("steiner", steiner_selectors, 3, {integer(steiner_cost, 0)});
            }
            /// Post one operation of each scheduling family and of packing.
            void
            post_scheduling_families() {
                const Ints unary_starts = ints(2, 0, 5);
                const Bools unary_present = bools(2);
                unary(model, IntExprs{unary_starts.refs[0], unary_starts.refs[1]}, IntArgs({1, 2}),
                      BoolExprs{unary_present.refs[0], unary_present.refs[1]});
                expect_with_bools("unary", unary_present, 2, {integer(unary_starts, 0), integer(unary_starts, 1)});
                // The starts, durations and resources of two tasks, then the
                // capacity.
                const Ints tasks = ints(7, 0, 3);
                const auto& t = tasks.refs;
                cumulative(model, t[6], IntExprs{t[0], t[1]}, IntExprs{t[2], t[3]}, IntExprs{t[4], t[5]});
                expect_ints("cumulative", tasks, 7);
                // The master start and duration, then the child starts and
                // durations.
                const Ints span_tasks = ints(6, 0, 3);
                const Bools span_present = bools(3);
                const auto& x = span_tasks.refs;
                const auto& p = span_present.refs;
                span(model, {x[0], p[0]}, x[1], {{x[2], p[1]}, {x[3], p[2]}}, IntExprs{x[4], x[5]});
                std::vector<Operand> span_operands;
                span_operands.reserve(6);
                for (std::uint32_t i = 0; i < 6; i++)
                    span_operands.push_back(integer(span_tasks, i));
                expect_with_bools("span", span_present, 3, std::move(span_operands));
                const Ints loads = ints(2, 0, 3);
                const Ints bins = ints(2, 0, 1);
                bin_packing(model, IntExprs{loads.refs[0], loads.refs[1]}, IntExprs{bins.refs[0], bins.refs[1]},
                            IntArgs({1, 2}));
                expect_row("packing", {integer(loads, 0), integer(loads, 1), integer(bins, 0), integer(bins, 1)});
            }
            /// Post one operation of each family that a pass cannot edit, and the
            /// multidimensional packing that the packing assignment needs.
            void
            post_uneditable_families() {
                const Ints loads = ints(2, 0, 4);
                const Ints items = ints(2, 0, 1);
                const auto conflicts =
                    bin_packing(model, 1, IntExprs{loads.refs[0], loads.refs[1]},
                                IntExprs{items.refs[0], items.refs[1]}, IntArgs({2, 2}), IntArgs({3}));
                expect_row("packing", {integer(loads, 0), integer(loads, 1), integer(items, 0), integer(items, 1)});
                assign(model, conflicts, INT_ASSIGN_MIN());
                ++posted["packing-assign"];
                const Ints branched = ints(2, 0, 3);
                branch(model, IntExprs{branched.refs[0], branched.refs[1]}, INT_VAR_NONE(), INT_VAL_MIN());
                expect_ints("int-branch", branched, 2);
                const Bools assigned = bools(2);
                assign(model, BoolExprs{assigned.refs[0], assigned.refs[1]}, BOOL_VAR_NONE(), BOOL_ASSIGN_MIN());
                expect_bools("bool-branch", assigned, 2);
                const Ints chosen = ints(2, 0, 3);
                branch(model, "brancher", ModelDependencies{IntExprs{chosen.refs[0], chosen.refs[1]}},
                       ModelBrancherCallback([](ModelBrancherContext&) {}));
                expect_ints("custom-brancher", chosen, 2);
                const Bools weighted = bools(2);
                (void)afc(model, BoolExprs{weighted.refs[0], weighted.refs[1]}, 0.5);
                expect_bools("branch-object", weighted, 2);
                const Bools traced = bools(2);
                trace(model, BoolExprs{traced.refs[0], traced.refs[1]}, TE_INIT);
                expect_bools("trace", traced, 2);
                distinct(model, model.open_int_list(IntSet(0, 2), 3));
                // The list adds its length variable.
                ++_ints;
                ++posted["open-int-list"];
                survivors += 8;
                const Ints watched = ints(1, 0, 3);
                const Bools watched_bool = bools(1);
                ModelDependencies dependencies{IntExprs{watched.refs[0]}, BoolExprs{watched_bool.refs[0]}};
                std::vector<Operand> watched_operands{integer(watched, 0), boolean(watched_bool, 0)};
#ifdef GECODE_HAS_SET_VARS
                const Sets set = sets(1, 2);
                branch(model, Gecode::Model::SetExprArgs{set.refs[0]}, SET_VAR_NONE(), SET_VAL_MIN_INC());
                expect_row("set-branch", {set_variable(set, 0)});
                dependencies.sets = Gecode::Model::SetExprArgs{set.refs[0]};
                watched_operands.push_back(set_variable(set, 0));
                ++survivors;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                const Floats value = floats(1, 0, 1);
                branch(model, FloatExprs{value.refs[0]}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
                expect_row("float-branch", {float_variable(value, 0)});
                dependencies.floats = FloatExprs{value.refs[0]};
                watched_operands.push_back(float_variable(value, 0));
                ++survivors;
#endif
                post(model, "propagator", dependencies, ModelPropagatorCallback([](ModelPropagatorContext&) {}));
                expect_row("custom-propagator", std::move(watched_operands));
                ++survivors;
            }
            /// Post one expression of each kind, whose operands are opaque.
            void
            post_expressions() {
                const Ints product = ints(3, 0, 3);
                rel(model, product.refs[0] * product.refs[1] == product.refs[2]);
                ++posted["int-expression"];
                const Bools formula = bools(3);
                rel(model, formula.refs[0] && (formula.refs[1] || formula.refs[2]));
                ++posted["bool-expression"];
#ifdef GECODE_HAS_SET_VARS
                const Sets united = sets(3, 2);
                rel(model, united.refs[0] == (united.refs[1] | united.refs[2]));
                ++posted["set-expression"];
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                const Floats summed = floats(3, 0, 2);
                rel(model, summed.refs[0] + summed.refs[1] == summed.refs[2]);
                ++posted["float-expression"];
#endif
            }
#ifdef GECODE_HAS_SET_VARS
            /// Post one operation of each set family except the expressions.
            void
            post_set_families() {
                const Sets related = sets(2, 2);
                const Bools related_control = bools(1);
                rel(model, related.refs[0], SRT_SUB, related.refs[1], eqv(related_control.refs[0]));
                expect_row("set", {boolean(related_control, 0), set_variable(related, 0), set_variable(related, 1)});
                const Sets weighed = sets(1, 2);
                const Ints weight = ints(1, 0, 6);
                weights(model, IntArgs({0, 1, 2}), IntArgs({1, 2, 3}), weighed.refs[0], weight.refs[0]);
                expect_row("set", {set_variable(weighed, 0), integer(weight, 0)});
                const Sets covered = sets(2, 2);
                const Ints counts = ints(2, 0, 2);
                global_cardinality(model, Gecode::Model::SetExprArgs{covered.refs[0], covered.refs[1]}, IntArgs({0, 1}),
                                   IntExprs{counts.refs[0], counts.refs[1]});
                expect_row("set-global", {set_variable(covered, 0), set_variable(covered, 1), integer(counts, 0),
                                          integer(counts, 1)});
                const Sets entries = sets(3, 2);
                const Ints index = ints(1, 0, 1);
                element(model, Gecode::Model::SetExprArgs{entries.refs[0], entries.refs[1]}, index.refs[0], 0,
                        entries.refs[2]);
                expect_row("set-array", {set_variable(entries, 0), set_variable(entries, 1), set_variable(entries, 2),
                                         integer(index, 0)});
                const Ints channeled = ints(2, 0, 1);
                const Sets channel_sets = sets(2, 1);
                channel(model, IntExprs{channeled.refs[0], channeled.refs[1]},
                        Gecode::Model::SetExprArgs{channel_sets.refs[0], channel_sets.refs[1]});
                expect_row("set-channel", {integer(channeled, 0), integer(channeled, 1), set_variable(channel_sets, 0),
                                           set_variable(channel_sets, 1)});
            }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            /// Post one operation of each float family except the expressions.
            void
            post_float_families() {
                const Floats related = floats(2, 0, 2);
                const Bools related_control = bools(1);
                rel(model, related.refs[0], FRT_LQ, related.refs[1], eqv(related_control.refs[0]));
                expect_row("float-relation",
                           {boolean(related_control, 0), float_variable(related, 0), float_variable(related, 1)});
                const Floats terms = floats(2, 0, 2);
                linear(model, FloatValArgs({1, 2}), FloatExprs{terms.refs[0], terms.refs[1]}, FRT_LQ, 3);
                expect_row("float-linear", {float_variable(terms, 0), float_variable(terms, 1)});
                const Floats product = floats(3, 0, 4);
                mult(model, product.refs[0], product.refs[1], product.refs[2]);
                expect_row("float-arithmetic",
                           {float_variable(product, 0), float_variable(product, 1), float_variable(product, 2)});
                const Floats entries = floats(3, 0, 2);
                const Ints selector = ints(1, 0, 1);
                element(model, FloatExprs{entries.refs[0], entries.refs[1]}, selector.refs[0], 0, entries.refs[2]);
                expect_row("float-array", {float_variable(entries, 0), float_variable(entries, 1),
                                           float_variable(entries, 2), integer(selector, 0)});
                const Floats ordered = floats(2, 0, 2);
                const Ints position = ints(1, 0, 1);
                argmin(model, FloatExprs{ordered.refs[0], ordered.refs[1]}, 0, position.refs[0]);
                expect_row("float-order",
                           {float_variable(ordered, 0), float_variable(ordered, 1), integer(position, 0)});
                const Floats function = floats(2, 0, 2);
                piecewise_linear(model, function.refs[0], function.refs[1], FloatValArgs({0, 2}), FloatValArgs({0, 2}));
                expect_row("float-piecewise", {float_variable(function, 0), float_variable(function, 1)});
                const Bools conditions = bools(2);
                const Floats branches = floats(3, 0, 2);
                ite(model, BoolExprs{conditions.refs[0], conditions.refs[1]},
                    FloatExprs{branches.refs[0], branches.refs[1]}, branches.refs[2]);
                expect_with_bools(
                    "float-conditional", conditions, 2,
                    {float_variable(branches, 0), float_variable(branches, 1), float_variable(branches, 2)});
                const Floats network = floats(2, 0, 1);
                neural_net(model, FloatExprs{network.refs[0]}, IntArgs({0}), FloatExprs{network.refs[1]}, IntArgs({1}),
                           FloatValArgs({0, 0}), FloatValArgs{FloatVal(1)}, IntArgs({0}), IntArgs({0, 0}));
                expect_row("float-neural", {float_variable(network, 0), float_variable(network, 1)});
                const Ints channeled = ints(1, 0, 2);
                const Floats channel_float = floats(1, 0, 2);
                channel(model, channeled.refs[0], channel_float.refs[0]);
                expect_row("float-channel", {integer(channeled, 0), float_variable(channel_float, 0)});
            }
#endif

        public:
            FamilyModel() {
                const Ints a = ints(2, 0, 3);
                linear(model, IntArgs({1, 2}), std::vector<IntRef>{a.refs[0], a.refs[1]}, IRT_LQ, 5);
                expect_ints("linear", a, 2);
                const Ints b = ints(3, 0, 3);
                distinct(model, std::vector<Gecode::Model::IntExpr>{b.refs[0], b.refs[1] + 1, b.refs[2]});
                expect_ints("distinct", b, 3);
                const Ints c = ints(2, 0, 3);
                element(model, IntArgs({0, 1, 2}), c.refs[0], c.refs[1]);
                expect_ints("element", c, 2);
                const Ints d = ints(3, 0, 3);
                element(model, IntArgs({0, 1, 2, 3}), d.refs[0], 0, 2, d.refs[1], 0, 2, d.refs[2]);
                expect_ints("element2d", d, 3);
                const Ints e = ints(2, 0, 3);
                TupleSet tuples(2);
                tuples.add(IntArgs({0, 1})).add(IntArgs({1, 0})).finalize();
                extensional(model, {e.refs[0], e.refs[1]}, tuples);
                expect_ints("table", e, 2);
                const Ints f = ints(2, 0, 3);
                const Ints f_result = ints(1, -20, 20);
                mult(model, f.refs[0], f.refs[1], f_result.refs[0]);
                expect_row("arithmetic", {{ModelVariableType::Integer, f.first},
                                          {ModelVariableType::Integer, f.first + 1},
                                          {ModelVariableType::Integer, f_result.first}});
                const Ints g = ints(3, 0, 3);
                gcd(model, g.refs[0], g.refs[1], g.refs[2]);
                expect_ints("factor", g, 3);
                const Ints h = ints(4, 0, 3);
                argmin(model, {h.refs[0], h.refs[1], h.refs[2]}, 0, h.refs[3]);
                expect_ints("extrema", h, 4);
                const Ints w = ints(2, 1, 2);
                DFA::Transition transitions[] = {{0, 1, 1}, {1, 2, 0}, {-1, 0, 0}};
                int finals[] = {1, -1};
                extensional(model, {w.refs[0], w.refs[1]}, DFA(0, transitions, finals));
                expect_ints("automaton", w, 2);
                const Ints v = ints(2, 1, 2);
                const Ints cost = ints(1, -20, 20);
                cost_regular(model, {v.refs[0], v.refs[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet({2}),
                             IntArgs({1, 3, 2, 4}), cost.refs[0]);
                // The record stores the cost variable twice, after the sequence
                // and as the total, so it is reported twice.
                expect_row("cost", {{ModelVariableType::Integer, v.first},
                                    {ModelVariableType::Integer, v.first + 1},
                                    {ModelVariableType::Integer, cost.first},
                                    {ModelVariableType::Integer, cost.first}});
                const Ints k = ints(1, 0, 3);
                network_flow(model, IntArgs({1}), IntArgs({2}), IntArgs({1, -1}), {k.refs[0]});
                expect_ints("flow", k, 1);
                const Ints l = ints(3, 0, 3);
                inter_distance(model, {l.refs[0], l.refs[1], l.refs[2]}, 1);
                expect_ints("distance", l, 3);
                const Ints n = ints(1, 0, 9);
                const BoolRef control = model.bool_var();
                const std::uint32_t control_index = _bools++;
                dom(model, n.refs[0], IntSet({1, 3}), eqv(control));
                expect_row("table",
                           {{ModelVariableType::Integer, n.first}, {ModelVariableType::Boolean, control_index}});
                post_boolean_families();
                post_integer_families();
                post_expressions();
                post_regular_and_graph_families();
                post_scheduling_families();
#ifdef GECODE_HAS_SET_VARS
                post_set_families();
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                post_float_families();
#endif
                post_uneditable_families();
                std::ranges::sort(expected);
            }
        };

        /// Return the sorted operands of \a operation in \a context.
        std::vector<Operand>
        operands(const ModelPassContext& context, ModelPassOperation operation) {
            std::vector<Operand> result;
            context.for_each_operand(operation, [&result](ModelVariableType type, std::uint32_t index) {
                result.emplace_back(type, index);
            });
            std::ranges::sort(result);
            return result;
        }

        template <class Records>
        void
        add_rows(const ModelPassContext& context, const std::string& view, const Records& records,
                 std::vector<OperandRow>& rows) {
            for (const auto& entry : records)
                rows.emplace_back(view, operands(context, entry.operation));
        }

        /// Return the operand rows of every operation that a public view yields.
        std::vector<OperandRow>
        operand_rows(const ModelPassContext& context) {
            std::vector<OperandRow> rows;
            for (const auto& linear : ModelIntLinear::records(context))
                rows.emplace_back("linear", operands(context, linear.operation));
            add_rows(context, "distinct", ModelDistinct::records(context), rows);
            add_rows(context, "element", ModelElement::records(context), rows);
            add_rows(context, "element2d", ModelElement::records2d(context), rows);
            add_rows(context, "table", ModelTable::records(context), rows);
            add_rows(context, "arithmetic", ModelIntArithmetic::records(context), rows);
            add_rows(context, "factor", ModelIntFactor::records(context), rows);
            add_rows(context, "extrema", ModelExtrema::records(context), rows);
            add_rows(context, "automaton", ModelAutomaton::records(context), rows);
            add_rows(context, "cost", ModelAutomaton::cost_records(context), rows);
            add_rows(context, "flow", ModelFlow::records(context), rows);
            add_rows(context, "distance", ModelDistance::records(context), rows);
            add_rows(context, "reified-linear", ModelReifiedLinear::records(context), rows);
            add_rows(context, "bool-linear", ModelBoolLinear::records(context), rows);
            add_rows(context, "bool-relation", ModelBoolRelation::records(context), rows);
            add_rows(context, "bool-connective", ModelBoolConnective::records(context), rows);
            add_rows(context, "bool-aggregate", ModelBoolAggregate::records(context), rows);
            add_rows(context, "clause", ModelClause::records(context), rows);
            add_rows(context, "raw-clause", ModelClause::raw_records(context), rows);
            add_rows(context, "channel", ModelChannel::records(context), rows);
            add_rows(context, "array-channel", ModelArrayChannel::records(context), rows);
            add_rows(context, "ite", ModelIte::records(context), rows);
            add_rows(context, "int-global", ModelIntGlobal::records(context), rows);
            add_rows(context, "count-global", ModelCountGlobal::records(context), rows);
            add_rows(context, "order", ModelOrder::records(context), rows);
            add_rows(context, "symmetry", ModelSymmetry::records(context), rows);
            add_rows(context, "array-update", ModelArrayUpdate::records(context), rows);
            add_rows(context, "regular", ModelRegular::records(context), rows);
            add_rows(context, "regular-nfa", ModelRegularNfa::records(context), rows);
            add_rows(context, "reachability", ModelReachability::records(context), rows);
            add_rows(context, "tree", ModelTree::records(context), rows);
            add_rows(context, "weighted-tree", ModelWeightedTree::records(context), rows);
            add_rows(context, "graph-path", ModelGraphPath::records(context), rows);
            add_rows(context, "steiner", ModelSteiner::records(context), rows);
            add_rows(context, "unary", ModelUnary::records(context), rows);
            add_rows(context, "cumulative", ModelCumulative::records(context), rows);
            add_rows(context, "span", ModelSpan::records(context), rows);
            add_rows(context, "packing", ModelPacking::records(context), rows);
            add_rows(context, "int-branch", ModelIntBranch::records(context), rows);
            add_rows(context, "bool-branch", ModelBoolBranch::records(context), rows);
#ifdef GECODE_HAS_SET_VARS
            add_rows(context, "set-branch", ModelSetBranch::records(context), rows);
            add_rows(context, "set", ModelSetConstraint::records(context), rows);
            add_rows(context, "set-global", ModelSetGlobal::records(context), rows);
            add_rows(context, "set-array", ModelSetArray::records(context), rows);
            add_rows(context, "set-channel", ModelSetChannel::records(context), rows);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            add_rows(context, "float-branch", ModelFloatBranch::records(context), rows);
            add_rows(context, "float-relation", ModelFloatRelation::records(context), rows);
            add_rows(context, "float-linear", ModelFloatLinear::records(context), rows);
            add_rows(context, "float-arithmetic", ModelFloatArithmetic::records(context), rows);
            add_rows(context, "float-array", ModelFloatArray::records(context), rows);
            add_rows(context, "float-order", ModelFloatOrder::records(context), rows);
            add_rows(context, "float-piecewise", ModelFloatPiecewise::records(context), rows);
            add_rows(context, "float-conditional", ModelFloatConditional::records(context), rows);
            add_rows(context, "float-neural", ModelFloatNeural::records(context), rows);
            add_rows(context, "float-channel", ModelFloatChannel::records(context), rows);
#endif
            add_rows(context, "custom-propagator", ModelCustom::records(context), rows);
            add_rows(context, "custom-brancher", ModelCustom::brancher_records(context), rows);
            add_rows(context, "branch-object", ModelCustom::branch_object_records(context), rows);
            add_rows(context, "trace", ModelCustom::trace_records(context), rows);
            std::ranges::sort(rows);
            return rows;
        }

        /// Return whether the distinct terms read back as \a b0, b1+1, b2.
        bool
        distinct_terms_read_back(const ModelPassContext& context, std::uint32_t b0) {
            const auto records = ModelDistinct::records(context);
            if (records.size() != 1 || records[0].record.ipl() != IPL_DEF)
                return false;
            const auto terms = ModelDistinct::terms(context, records[0].index);
            return terms.size() == 3 && terms[0].variable() == b0 && terms[0].offset() == 0 &&
                   terms[1].variable() == b0 + 1 && terms[1].offset() == 1 && terms[2].variable() == b0 + 2 &&
                   terms[2].offset() == 0;
        }

        /// Return whether the packing record \a index of \a context is
        /// multidimensional.
        bool
        multidimensional_packing(const ModelPassContext& context, std::size_t index) {
            for (const auto& entry : ModelPacking::records(context))
                if (entry.index == index)
                    return entry.record.kind() == ModelPackingKind::Multidimensional;
            return false;
        }

        /// Return whether the uneditable records of FamilyModel read back as
        /// posted.
        bool
        uneditable_read_back(const ModelPassContext& context) {
            const auto ints = ModelIntBranch::records(context);
            const auto bools = ModelBoolBranch::records(context);
            const auto assignments = ModelPackingAssign::records(context);
            const auto propagators = ModelCustom::records(context);
            const auto branchers = ModelCustom::brancher_records(context);
            const auto objects = ModelCustom::branch_object_records(context);
            const auto lists = ModelOpenIntList::records(context);
            if (ints.size() != 1 || bools.size() != 1 || assignments.size() != 1 || propagators.size() != 1 ||
                branchers.size() != 1 || objects.size() != 1 || lists.size() != 1 || lists[0].record.list() != 0 ||
                lists[0].record.use() != ModelOpenIntListUse::Distinct)
                return false;
            const ModelCustomRecord propagator = propagators[0].record;
            const ModelBranchObjectRecord object = objects[0].record;
            bool same = ints[0].record.size() == 2 && !ints[0].record.assignment() && bools[0].record.size() == 2 &&
                        bools[0].record.assignment() && assignments[0].record.selection() == IntAssign::SEL_MIN &&
                        multidimensional_packing(context, assignments[0].record.producer()) &&
                        propagator.int_count() == 1 && propagator.bool_count() == 1 &&
                        branchers[0].record.int_count() == 2 && branchers[0].record.bool_count() == 0 &&
                        object.boolean() && object.size() == 2 && object.decay() == 0.5;
#ifdef GECODE_HAS_SET_VARS
            const auto sets = ModelSetBranch::records(context);
            same = same && propagator.set_count() == 1 && sets.size() == 1 && sets[0].record.size() == 1 &&
                   !sets[0].record.assignment();
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            const auto floats = ModelFloatBranch::records(context);
            same = same && propagator.float_count() == 1 && floats.size() == 1 && floats[0].record.size() == 1 &&
                   !floats[0].record.assignment();
#endif
            return same;
        }

        /// Return whether \a call throws ModelInvalidArgument.
        template <class Call>
        bool
        rejects(Call call) {
            try {
                call();
            } catch (const ModelInvalidArgument&) {
                return true;
            }
            return false;
        }

        /// Return whether \a records is not empty and the operand walk rejects
        /// each of its operations.
        template <class Records>
        bool
        opaque(const ModelPassContext& context, const Records& records) {
            bool rejected = !records.empty();
            for (const auto& entry : records)
                rejected = rejected && rejects([&context, &entry] {
                               context.for_each_operand(entry.operation, [](ModelVariableType, std::uint32_t) {});
                           });
            return rejected;
        }

    } // namespace

    /// Each viewed operation reports the operands that were posted.
    class OperandWalk : public Test::Base {
    public:
        OperandWalk() : Test::Base("Model::Pass::OperandWalk") {}
        bool
        run() override {
            FamilyModel family;
            std::vector<OperandRow> rows;
            bool read_back = false, uneditable = false, foreign = false, stale = false, expressions = false,
                 assignments = false;
            ModelPassOperation earlier;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(options, "test/first-walk", ModelPassPlacement::before("graph-legalization"),
                           [&](ModelPassContext& context) {
                               rows = operand_rows(context);
                               read_back = distinct_terms_read_back(context, 2);
                               uneditable = uneditable_read_back(context);
                               expressions = opaque(context, ModelIntExpression::records(context)) &&
                                             opaque(context, ModelBoolExpression::records(context));
#ifdef GECODE_HAS_SET_VARS
                               expressions = expressions && opaque(context, ModelSetExpression::records(context));
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                               expressions = expressions && opaque(context, ModelFloatExpression::records(context));
#endif
                               assignments = opaque(context, ModelPackingAssign::records(context));
                               foreign = rejects([&context] {
                                   context.for_each_operand(ModelPassOperation(),
                                                            [](ModelVariableType, std::uint32_t) {});
                               });
                               earlier = ModelIntLinear::records(context)[0].operation;
                           });
            model_add_pass(options, "test/second-walk", ModelPassPlacement::after("graph-legalization"),
                           [&](ModelPassContext& context) {
                               stale = rejects([&context, &earlier] {
                                   context.for_each_operand(earlier, [](ModelVariableType, std::uint32_t) {});
                               });
                           });
            (void)family.model.compile(options);
            return expect(rows == family.expected, "operands differ from the posted") &&
                   expect(read_back, "distinct terms differ from the posted") &&
                   expect(uneditable, "uneditable records differ from the posted") &&
                   expect(expressions, "expression operands walked") &&
                   expect(assignments, "packing assignment operands walked") &&
                   expect(foreign, "default token accepted") &&
                   expect(stale, "token of an earlier invocation accepted");
        }
    } operand_walk;

    namespace {

        /// Return whether \a set holds exactly the ranges \a ranges.
        bool
        same_ranges(const IntSet& set, const std::vector<std::pair<int, int>>& ranges) {
            if (set.ranges() != static_cast<int>(ranges.size()))
                return false;
            for (int i = 0; i < set.ranges(); i++)
                if (set.min(i) != ranges[static_cast<std::size_t>(i)].first ||
                    set.max(i) != ranges[static_cast<std::size_t>(i)].second)
                    return false;
            return true;
        }

    } // namespace

    /// int_domain reads the holes of unconditional domain records only.
    class HoleyDomain : public Test::Base {
    public:
        HoleyDomain() : Test::Base("Model::Pass::HoleyDomain") {}
        bool
        run() override {
            Gecode::Model m;
            const auto x = m.int_vars(7, 0, 9);
            const BoolRef b = m.bool_var();
            dom(m, x[0], IntSet({1, 3, 5}));
            dom(m, x[1], IntSet({1, 3, 5}));
            dom(m, x[1], IntSet(IntArgs({3, 4, 5, 6})));
            dom(m, x[2], IntSet({1, 3, 5}), eqv(b));
            dom(m, x[3], IntSet({1, 3, 5}), eqv(true));
            dom(m, x[4], IntSet({1, 3, 5}), rimp(true));
            dom(m, x[6], IntSet({1, 3, 5}), imp(true));
            rel(m, x[0] + x[1] + x[2] + x[3] + x[4] + x[5] + x[6] >= 0);
            std::vector<IntSet> seen;
            bool out_of_range = false;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(options, "test/holey-domain", ModelPassPlacement::before("graph-legalization"),
                           [&](ModelPassContext& context) {
                               for (std::uint32_t i = 0; i < 7; i++)
                                   seen.push_back(context.int_domain(i));
                               try {
                                   (void)context.int_domain(8);
                               } catch (const ModelOutOfRange&) {
                                   out_of_range = true;
                               }
                           });
            (void)m.compile(options);
            if (!expect(seen.size() == 7, "pass did not run"))
                return false;
            const std::pair<int, int> one(1, 1), three(3, 3), five(5, 5);
            return expect(same_ranges(seen[0], {one, three, five}), "dom holes lost") &&
                   expect(same_ranges(seen[1], {three, five}), "doms not intersected") &&
                   expect(seen[2].min() <= 0 && seen[2].max() >= 9 && seen[2].ranges() == 1,
                          "reified dom read as unconditional") &&
                   expect(same_ranges(seen[3], {one, three, five}), "dom reified by true lost") &&
                   expect(seen[4].ranges() == 1 && seen[4].min() == 0 && seen[4].max() == 9,
                          "dom implied by true read as unconditional") &&
                   expect(same_ranges(seen[5], {{0, 9}}), "plain bounds differ") &&
                   expect(same_ranges(seen[6], {one, three, five}), "dom implying true lost") &&
                   expect(out_of_range, "index past the integers accepted");
        }
    } holey_domain;

#ifdef GECODE_HAS_FLOAT_VARS
    /// float_domains reads the declared bounds of each float.
    class FloatDomains : public Test::Base {
    public:
        FloatDomains() : Test::Base("Model::Pass::FloatDomains") {}
        bool
        run() override {
            Gecode::Model m;
            const FloatRef f = m.float_var(-1.5, 2), g = m.float_var(0, 1);
            rel(m, f <= g);
            std::vector<ModelFloatDomain> seen;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(options, "test/float-domains", ModelPassPlacement::before("graph-legalization"),
                           [&](ModelPassContext& context) {
                               const auto domains = context.float_domains();
                               seen.assign(domains.begin(), domains.end());
                           });
            (void)m.compile(options);
            return expect(seen.size() == 2 && seen[0].min == -1.5 && seen[0].max == 2 && seen[1].min == 0 &&
                              seen[1].max == 1,
                          "float bounds differ from the declared");
        }
    } float_domains;
#endif

#ifdef GECODE_HAS_SET_VARS
    /**
     * set_domain reads the declared bounds and cardinality of each set, and
     * a set domain record does not restrict them.
     */
    class SetDomain : public Test::Base {
    public:
        SetDomain() : Test::Base("Model::Pass::SetDomain") {}
        bool
        run() override {
            Gecode::Model m;
            const SetRef a = m.set_var(IntSet({1, 3}), IntSet(IntArgs({0, 1, 2, 3, 6, 7})), 2, 5);
            const SetRef b = m.set_var(IntSet::empty, IntSet(0, 4));
            rel(m, dom(b, SRT_SUB, IntSet({1, 2})));
            cardinality(m, a, m.int_var(0, 9));
            std::vector<ModelSetDomain> seen;
            std::size_t count = 0;
            IntSet restricted;
            bool out_of_range = false;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(options, "test/set-domain", ModelPassPlacement::after("expression-legalization"),
                           [&](ModelPassContext& context) {
                               count = context.set_var_count();
                               for (std::uint32_t i = 0; i < count; i++)
                                   seen.push_back(context.set_domain(i));
                               for (const auto& entry : ModelSetConstraint::records(context))
                                   if (entry.record.opcode() == ModelSetOpcode::Domain)
                                       restricted = ModelSetConstraint::domain(context, entry.index);
                               try {
                                   (void)context.set_domain(static_cast<std::uint32_t>(count));
                               } catch (const ModelOutOfRange&) {
                                   out_of_range = true;
                               }
                           });
            (void)m.compile(options);
            if (!expect(count == 2 && seen.size() == 2, "set count differs from the declared"))
                return false;
            return expect(same_ranges(seen[0].glb, {{1, 1}, {3, 3}}), "lower bound differs from the declared") &&
                   expect(same_ranges(seen[0].lub, {{0, 3}, {6, 7}}), "upper bound differs from the declared") &&
                   expect(seen[0].card_min == 2 && seen[0].card_max == 5, "cardinality differs from the declared") &&
                   expect(seen[1].glb.size() == 0 && same_ranges(seen[1].lub, {{0, 4}}),
                          "set domain record restricted the declared bounds") &&
                   expect(seen[1].card_min == 0 && seen[1].card_max == 5, "cardinality not clamped to the bounds") &&
                   expect(same_ranges(restricted, {{1, 2}}), "set domain record differs from the posted") &&
                   expect(out_of_range, "index past the sets accepted");
        }
    } set_domain;
#endif

    /// Ranges yield active operations by position, not by record index.
    class ActiveRecords : public Test::Base {
    public:
        ActiveRecords() : Test::Base("Model::Pass::ActiveRecords") {}
        bool
        run() override {
            Gecode::Model m;
            const auto x = m.int_vars(2, 1, 2);
            const auto y = m.int_vars(2, 1, 2);
            // regular-to-dfa appends the converted regular after the DFA record,
            // while the regular comes first in the stream.
            regular(m, {x[0], x[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet({2}));
            DFA::Transition transitions[] = {{0, 1, 1}, {1, 2, 0}, {-1, 0, 0}};
            int finals[] = {1, -1};
            extensional(m, {y[0], y[1]}, DFA(0, transitions, finals));
            std::vector<std::size_t> indexes;
            std::vector<std::vector<Operand>> rows;
            bool past_end = false, unused_index = false;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(options, "test/after-regular", ModelPassPlacement::after("regular-to-dfa"),
                           [&](ModelPassContext& context) {
                               const auto records = ModelAutomaton::records(context);
                               for (const auto& entry : records) {
                                   indexes.push_back(entry.index);
                                   rows.push_back(operands(context, entry.operation));
                               }
                               try {
                                   (void)records[records.size()];
                               } catch (const ModelOutOfRange&) {
                                   past_end = true;
                               }
                               unused_index = rejects([&context] { (void)ModelAutomaton::variables(context, 2); });
                           });
            (void)m.compile(options);
            const std::vector<std::vector<Operand>> posted{
                {{ModelVariableType::Integer, 0}, {ModelVariableType::Integer, 1}},
                {{ModelVariableType::Integer, 2}, {ModelVariableType::Integer, 3}}};
            return expect(indexes == std::vector<std::size_t>({1, 0}), "records not in stream order") &&
                   expect(rows == posted, "operations differ from their records") &&
                   expect(past_end, "position past the range accepted") &&
                   expect(unused_index, "record without an operation accepted");
        }
    } active_records;

    namespace {

        /// Return the sum of \a counts.
        std::size_t
        total(const ViewCounts& counts) {
            std::size_t sum = 0;
            for (const auto& [view, count] : counts)
                sum += count;
            return sum;
        }

        template <class Records>
        void
        erase_all(ModelPassContext& context, const Records& records) {
            for (const auto& entry : records)
                context.erase(entry.operation);
        }

        /// Erase every packing operation except the producers of the packing
        /// assignments, which must precede their surviving assignments.
        void
        erase_packings(ModelPassContext& context) {
            std::vector<std::size_t> producers;
            for (const auto& entry : ModelPackingAssign::records(context))
                producers.push_back(entry.record.producer());
            for (const auto& entry : ModelPacking::records(context))
                if (std::ranges::find(producers, entry.index) == producers.end())
                    context.erase(entry.operation);
        }

        void
        erase_editable(ModelPassContext& context) {
            for (const auto& linear : ModelIntLinear::records(context))
                context.erase(linear.operation);
            erase_all(context, ModelDistinct::records(context));
            erase_all(context, ModelElement::records(context));
            erase_all(context, ModelElement::records2d(context));
            erase_all(context, ModelTable::records(context));
            erase_all(context, ModelIntArithmetic::records(context));
            erase_all(context, ModelIntFactor::records(context));
            erase_all(context, ModelExtrema::records(context));
            erase_all(context, ModelAutomaton::records(context));
            erase_all(context, ModelAutomaton::cost_records(context));
            erase_all(context, ModelFlow::records(context));
            erase_all(context, ModelDistance::records(context));
            erase_all(context, ModelReifiedLinear::records(context));
            erase_all(context, ModelBoolLinear::records(context));
            erase_all(context, ModelBoolRelation::records(context));
            erase_all(context, ModelBoolConnective::records(context));
            erase_all(context, ModelBoolAggregate::records(context));
            erase_all(context, ModelClause::records(context));
            erase_all(context, ModelClause::raw_records(context));
            erase_all(context, ModelChannel::records(context));
            erase_all(context, ModelArrayChannel::records(context));
            erase_all(context, ModelIte::records(context));
            erase_all(context, ModelIntGlobal::records(context));
            erase_all(context, ModelCountGlobal::records(context));
            erase_all(context, ModelOrder::records(context));
            erase_all(context, ModelSymmetry::records(context));
            erase_all(context, ModelArrayUpdate::records(context));
            erase_all(context, ModelIntExpression::records(context));
            erase_all(context, ModelBoolExpression::records(context));
            erase_all(context, ModelRegular::records(context));
            erase_all(context, ModelRegularNfa::records(context));
            erase_all(context, ModelReachability::records(context));
            erase_all(context, ModelTree::records(context));
            erase_all(context, ModelWeightedTree::records(context));
            erase_all(context, ModelGraphPath::records(context));
            erase_all(context, ModelSteiner::records(context));
            erase_all(context, ModelUnary::records(context));
            erase_all(context, ModelCumulative::records(context));
            erase_all(context, ModelSpan::records(context));
            erase_packings(context);
#ifdef GECODE_HAS_SET_VARS
            erase_all(context, ModelSetConstraint::records(context));
            erase_all(context, ModelSetGlobal::records(context));
            erase_all(context, ModelSetArray::records(context));
            erase_all(context, ModelSetChannel::records(context));
            erase_all(context, ModelSetExpression::records(context));
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            erase_all(context, ModelFloatRelation::records(context));
            erase_all(context, ModelFloatLinear::records(context));
            erase_all(context, ModelFloatArithmetic::records(context));
            erase_all(context, ModelFloatArray::records(context));
            erase_all(context, ModelFloatOrder::records(context));
            erase_all(context, ModelFloatPiecewise::records(context));
            erase_all(context, ModelFloatConditional::records(context));
            erase_all(context, ModelFloatNeural::records(context));
            erase_all(context, ModelFloatChannel::records(context));
            erase_all(context, ModelFloatExpression::records(context));
#endif
        }

        /// Return whether \a call throws ModelInvalidArgument with a message
        /// that ends in \a message.
        template <class Call>
        bool
        rejects_with(const std::string& message, Call call) {
            try {
                call();
            } catch (const ModelInvalidArgument& e) {
                return std::string(e.what()).ends_with(message);
            }
            return false;
        }

        /// Return whether \a records is not empty and erase and replace reject
        /// each of its tokens with the diagnostic naming \a name operations.
        template <class Records>
        bool
        rejects_edits(ModelPassContext& context, const Records& records, const std::string& name) {
            const std::string message = name + " operations cannot be edited";
            bool rejected = !records.empty();
            for (const auto& entry : records)
                rejected = rejected && rejects_with(message, [&context, &entry] { context.erase(entry.operation); }) &&
                           rejects_with(message, [&context, &entry] {
                               context.replace(entry.operation, [](Gecode::Model&) {});
                           });
            return rejected;
        }

        /// Return whether erase and replace reject every token of the views
        /// whose operations cannot be edited.
        bool
        rejects_uneditable(ModelPassContext& context) {
            bool rejected = rejects_edits(context, ModelIntBranch::records(context), "integer branching") &&
                            rejects_edits(context, ModelBoolBranch::records(context), "Boolean branching") &&
                            rejects_edits(context, ModelPackingAssign::records(context), "packing assignment") &&
                            rejects_edits(context, ModelCustom::records(context), "custom propagator") &&
                            rejects_edits(context, ModelCustom::brancher_records(context), "custom brancher") &&
                            rejects_edits(context, ModelCustom::branch_object_records(context), "branching object") &&
                            rejects_edits(context, ModelCustom::trace_records(context), "trace") &&
                            rejects_edits(context, ModelOpenIntList::records(context), "open integer list");
#ifdef GECODE_HAS_SET_VARS
            rejected = rejected && rejects_edits(context, ModelSetBranch::records(context), "set branching");
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            rejected = rejected && rejects_edits(context, ModelFloatBranch::records(context), "float branching");
#endif
            return rejected;
        }

    } // namespace

    /**
     * The public views together yield every operation, each once, and only
     * active operations: counted by view, they match the operations that
     * FamilyModel posted of each family, and they sum to operation_count().
     * Erase and replace reject the branchings, custom actors, branching
     * objects, traces, packing assignments and open-list operations; after
     * erasing every other operation, except the packing of the assignment, a
     * later pass sees only those.
     */
    class ViewCoverage : public Test::Base {
    public:
        ViewCoverage() : Test::Base("Model::Pass::ViewCoverage") {}
        bool
        run() override {
            FamilyModel family;
            ViewCounts counts;
            std::size_t viewed_after = 0;
            bool uneditable = false;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(options, "test/view-coverage", ModelPassPlacement::before("graph-legalization"),
                           [&](ModelPassContext& context) {
                               counts = view_counts(context);
                               uneditable = rejects_uneditable(context);
                               erase_editable(context);
                           });
            model_add_pass(options, "test/after-erase", ModelPassPlacement::after("graph-legalization"),
                           [&](ModelPassContext& context) { viewed_after = total(view_counts(context)); });
            const CompiledModel compiled = family.model.compile(options);
            return expect(std::ranges::all_of(counts, [](const auto& entry) { return entry.second > 0; }),
                          "a view yielded nothing") &&
                   expect(counts == family.posted, "view counts differ from the posted operations by family") &&
                   expect(total(counts) == family.model.operation_count(), "views do not cover the operations") &&
                   expect(uneditable, "an uneditable operation accepted an edit or lacked its diagnostic") &&
                   expect(viewed_after == family.survivors, "views yield erased operations or lost survivors") &&
                   expect(compiled.operation_count() == family.survivors, "erased operations survived");
        }
    } view_coverage;

    namespace {

        /// Return the operand rows of the custom propagators and branching
        /// objects in \a context.
        std::vector<OperandRow>
        dependency_rows(const ModelPassContext& context) {
            std::vector<OperandRow> rows;
            add_rows(context, "branch-object", ModelCustom::branch_object_records(context), rows);
            add_rows(context, "custom-propagator", ModelCustom::records(context), rows);
            return rows;
        }

    } // namespace

    /**
     * for_each_operand reports declared dependencies as pass-local indexes:
     * after an earlier pass removes a lower auxiliary, the reported index
     * shifts down, and int_expr of it names the declared variable x rather
     * than y, which then holds the stale index.
     */
    class DependencyTranslation : public Test::Base {
    public:
        DependencyTranslation() : Test::Base("Model::Pass::DependencyTranslation") {}
        bool
        run() override {
            Gecode::Model model;
            (void)model.int_aux(0, 1);
            const IntRef x = model.int_var(0, 3);
            const IntRef y = model.int_var(0, 3);
            linear(model, IntArgs({1}), IntExprs{x}, IRT_GQ, 0);
            post(model, "watch", ModelDependencies{IntExprs{x}},
                 ModelPropagatorCallback([](ModelPropagatorContext&) {}));
            (void)afc(model, IntExprs{x});
            std::vector<OperandRow> before, after;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(options, "test/remove-aux", ModelPassPlacement::before("graph-legalization"),
                           [&](ModelPassContext& context) {
                               before = dependency_rows(context);
                               context.remove_int_aux(0);
                           });
            model_add_pass(options, "test/read-dependency", ModelPassPlacement::after("graph-legalization"),
                           [&](ModelPassContext& context) {
                               after = dependency_rows(context);
                               if (after.empty() || after[0].second.size() != 1)
                                   throw std::logic_error("branching object dependency missing");
                               const Gecode::Model::IntExpr dependency = context.int_expr(after[0].second[0].second);
                               context.replace(ModelIntLinear::records(context)[0].operation,
                                               [dependency](Gecode::Model& staging) {
                                                   linear(staging, IntArgs({1}), IntExprs{dependency}, IRT_EQ, 2);
                                               });
                           });
            const std::unique_ptr<ModelSpace> root = model.compile(options).root();
            const std::vector<Operand> declared{{ModelVariableType::Integer, 1}};
            const std::vector<Operand> shifted{{ModelVariableType::Integer, 0}};
            return expect(before ==
                              std::vector<OperandRow>{{"branch-object", declared}, {"custom-propagator", declared}},
                          "dependencies differ from the declared") &&
                   expect(after == std::vector<OperandRow>{{"branch-object", shifted}, {"custom-propagator", shifted}},
                          "dependencies did not follow the removal") &&
                   expect(root->status() != SS_FAILED && root->var(x).assigned() && root->var(x).val() == 2 &&
                              !root->var(y).assigned(),
                          "the reported index does not name the declared variable");
        }
    } dependency_translation;

    namespace {

        /// A model whose solutions list the values of its variables.
        struct ReplaceModel {
            Gecode::Model model;
            std::vector<IntRef> ints;
            std::vector<BoolRef> bools;
#ifdef GECODE_HAS_SET_VARS
            /// Sets over 0..3, listed in the solutions as bit masks.
            std::vector<SetRef> sets;
#endif
            ReplaceModel(std::size_t int_count, int min, int max, std::size_t bool_count, std::size_t set_count = 0) {
                const auto x = model.int_vars(int_count, min, max);
                const auto b = model.bool_vars(bool_count);
                ints.assign(x.begin(), x.end());
                bools.assign(b.begin(), b.end());
#ifdef GECODE_HAS_SET_VARS
                const auto s = model.set_vars(set_count, IntSet::empty, IntSet(0, 3));
                sets.assign(s.begin(), s.end());
#else
                (void)set_count;
#endif
            }
        };

        using Solutions = std::vector<std::vector<int>>;

        Solutions
        solutions(const CompiledModel& compiled, const ReplaceModel& replace) {
            Solutions result;
            const std::unique_ptr<ModelSpace> root = compiled.root();
            DFS<ModelSpace> search(root.get());
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                std::vector<int> values;
                values.reserve(replace.ints.size());
                for (IntRef x : replace.ints)
                    values.push_back(solution->var(x).val());
                for (BoolRef b : replace.bools)
                    values.push_back(solution->var(b).val());
#ifdef GECODE_HAS_SET_VARS
                for (SetRef s : replace.sets) {
                    int mask = 0;
                    for (SetVarGlbValues v(solution->var(s)); v(); ++v)
                        mask |= 1 << v.val();
                    values.push_back(mask);
                }
#endif
                result.push_back(std::move(values));
            }
            return result;
        }

        /// A rewrite that returns the number of operations it replaced.
        using Rewrite = std::function<std::size_t(ModelPassContext&)>;

        /**
         * Return whether the passes of \a rewrites, run in order, replace
         * \a expected operations of \a replace without changing its solutions,
         * logging \a family otherwise.
         */
        bool
        same_after_replace(ReplaceModel& replace, const char* family, std::size_t expected,
                           const std::vector<Rewrite>& rewrites) {
            if (!replace.ints.empty())
                branch(replace.model, replace.ints, INT_VAR_NONE(), INT_VAL_MIN());
            if (!replace.bools.empty())
                branch(replace.model, replace.bools, BOOL_VAR_NONE(), BOOL_VAL_MIN());
#ifdef GECODE_HAS_SET_VARS
            if (!replace.sets.empty())
                branch(replace.model, Gecode::Model::SetExprArgs(replace.sets.begin(), replace.sets.end()),
                       SET_VAR_NONE(), SET_VAL_MIN_INC());
#endif
            const Solutions before = solutions(replace.model.compile(ModelCompileLevel::Direct), replace);
            std::size_t replaced = 0;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            for (std::size_t i = 0; i < rewrites.size(); i++)
                model_add_pass(
                    options, "test/replace-" + std::to_string(i), ModelPassPlacement::before("graph-legalization"),
                    [&replaced, &rewrites, i](ModelPassContext& context) { replaced += rewrites[i](context); });
            const Solutions after = solutions(replace.model.compile(options), replace);
            if (replaced != expected || before.empty() || before != after) {
                olog << "Model check failed: replacing " << family << " changed the model\n";
                return false;
            }
            return true;
        }

        std::vector<Gecode::Model::IntExpr>
        int_exprs(const ModelPassContext& context, std::span<const std::uint32_t> variables) {
            std::vector<Gecode::Model::IntExpr> result;
            for (std::uint32_t x : variables)
                result.push_back(context.int_expr(x));
            return result;
        }

        std::vector<Gecode::Model::BoolExpr>
        bool_exprs(const ModelPassContext& context, std::span<const std::uint32_t> variables) {
            std::vector<Gecode::Model::BoolExpr> result;
            for (std::uint32_t x : variables)
                result.push_back(context.bool_expr(x));
            return result;
        }

        /// Return the reification that \a r reads back, by a variable or a literal.
        Gecode::Model::Reify
        reification(const ModelPassContext& context, const ModelReification& r) {
            if (r.literal)
                return r.mode == RM_IMP ? imp(*r.literal) : r.mode == RM_RIMP ? rimp(*r.literal) : eqv(*r.literal);
            if (!r.control)
                throw std::logic_error("record is not reified");
            const Gecode::Model::BoolExpr control = context.bool_expr(*r.control);
            return r.mode == RM_IMP ? imp(control) : r.mode == RM_RIMP ? rimp(control) : eqv(control);
        }

        Gecode::Model::IntRelation
        relation_of(const Gecode::Model::IntExpr& left, IntRelType relation, const Gecode::Model::IntExpr& right) {
            switch (relation) {
            case IRT_NQ:
                return left != right;
            case IRT_LQ:
                return left <= right;
            case IRT_LT:
                return left < right;
            case IRT_GQ:
                return left >= right;
            case IRT_GR:
                return left > right;
            default:
                return left == right;
            }
        }

        /// Replace each reified linear by the linear its view reads back.
        std::size_t
        replace_reified_linears(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelReifiedLinear::records(context)) {
                const ModelIntLinearRecord linear = ModelReifiedLinear::linear(context, entry.index);
                std::vector<int> coefficients;
                std::vector<Gecode::Model::IntExpr> terms;
                for (const auto& term : ModelReifiedLinear::terms(context, entry.index)) {
                    coefficients.push_back(term.coefficient());
                    terms.push_back(context.int_expr(term.variable()));
                }
                const Gecode::Model::Reify control = reification(context, entry.record.reification());
                const IntRelType relation = linear.relation();
                const int right = linear.right();
                const IntPropLevel ipl = linear.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    Gecode::linear(builder, IntArgs(coefficients), IntExprs(terms), relation, right, control, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each clause by the clause its view reads back.
        std::size_t
        replace_clauses(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelClause::records(context)) {
                const BoolExprs positives(bool_exprs(context, ModelClause::positives(context, entry.index)));
                const BoolExprs negatives(bool_exprs(context, ModelClause::negatives(context, entry.index)));
                const BoolOpType operation = entry.record.operation();
                const int value = entry.record.value();
                const IntPropLevel ipl = entry.record.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    clause(builder, operation, positives, negatives, value, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each integer array channel by the channel its view reads back.
        std::size_t
        replace_array_channels(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelArrayChannel::records(context)) {
                if (entry.record.opcode() != ModelArrayChannelOpcode::Integer)
                    continue;
                const IntExprs first(int_exprs(context, ModelArrayChannel::first(context, entry.index)));
                const IntExprs second(int_exprs(context, ModelArrayChannel::second(context, entry.index)));
                const int first_offset = entry.record.first_offset();
                const int second_offset = entry.record.second_offset();
                const IntPropLevel ipl = entry.record.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    channel(builder, first, first_offset, second, second_offset, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /**
         * Replace the expression relation x0*x1 r x2+1 of the expression
         * model, whose relation r the view reads, by the same relation over
         * x0, x1 and x2. The records do not expose their expressions.
         */
        std::size_t
        replace_int_expressions(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelIntExpression::records(context)) {
                if (entry.record.use() != ModelIntExpressionUse::Relation)
                    continue;
                const Gecode::Model::IntExpr x0 = context.int_expr(0);
                const Gecode::Model::IntExpr x1 = context.int_expr(1);
                const Gecode::Model::IntExpr x2 = context.int_expr(2);
                const IntRelType relation = entry.record.relation();
                context.replace(entry.operation,
                                [=](Gecode::Model& builder) { rel(builder, relation_of(x0 * x1, relation, x2 + 1)); });
                ++replaced;
            }
            return replaced;
        }

        /// Replace the posted Boolean expression b0 or (b1 and not b2) of the
        /// expression model by the same expression.
        std::size_t
        replace_bool_expressions(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelBoolExpression::records(context)) {
                if (entry.record.use() != ModelBoolExpressionUse::Post)
                    continue;
                const Gecode::Model::BoolExpr b0 = context.bool_expr(0);
                const Gecode::Model::BoolExpr b1 = context.bool_expr(1);
                const Gecode::Model::BoolExpr b2 = context.bool_expr(2);
                context.replace(entry.operation, [=](Gecode::Model& builder) { rel(builder, b0 || (b1 && !b2)); });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each count of a constant by the count its view reads back.
        std::size_t
        replace_counts(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelCountGlobal::records(context)) {
                const auto& r = entry.record;
                if (r.kind() != ModelCountGlobalKind::Count || r.reification().reified() || r.optional() ||
                    !r.constant_value() || r.constant_result())
                    continue;
                const IntExprs x(int_exprs(context, ModelCountGlobal::variables(context, entry.index)));
                const int value = static_cast<int>(r.value());
                const Gecode::Model::IntExpr result = context.int_expr(r.result());
                const IntRelType relation = r.relation();
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    count(builder, x, Gecode::Model::IntExpr(value), relation, result, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each integer ite by the ite its view reads back.
        std::size_t
        replace_ites(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelIte::records(context)) {
                const auto& r = entry.record;
                if (r.boolean())
                    continue;
                const Gecode::Model::BoolExpr condition = context.bool_expr(r.condition());
                const Gecode::Model::IntExpr yes = context.int_expr(r.yes());
                const Gecode::Model::IntExpr no = context.int_expr(r.no());
                const Gecode::Model::IntExpr result = context.int_expr(r.result());
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation,
                                [=](Gecode::Model& builder) { ite(builder, condition, yes, no, result, ipl); });
                ++replaced;
            }
            return replaced;
        }

        /// Return the integers of \a variables from \a first, \a count of them.
        IntExprs
        int_block(const ModelPassContext& context, std::span<const std::uint32_t> variables, std::size_t first,
                  std::size_t count) {
            std::vector<Gecode::Model::IntExpr> result;
            result.reserve(count);
            for (std::size_t i = 0; i < count; i++)
                result.push_back(context.int_expr(variables[first + i]));
            return IntExprs(result);
        }

        /// Return \a values as an integer argument array.
        IntArgs
        int_args(std::span<const int> values) {
            return IntArgs(std::vector<int>(values.begin(), values.end()));
        }

        /// Return \a values as an integer set.
        IntSet
        int_set(std::span<const int> values) {
            const std::vector<int> elements(values.begin(), values.end());
            return IntSet(elements.data(), static_cast<int>(elements.size()));
        }

        /// Return the operand \a value of a view: a constant when \a constant
        /// holds, else the integer variable it indexes.
        Gecode::Model::IntExpr
        int_operand(const ModelPassContext& context, std::uint32_t value, bool constant) {
            return constant ? Gecode::Model::IntExpr(static_cast<int>(value)) : context.int_expr(value);
        }

        /// Replace each regular over the symbols from 1 by the regular its view
        /// reads back.
        std::size_t
        replace_regulars(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelRegular::records(context)) {
                const auto& r = entry.record;
                if (r.symbol_min() != 1)
                    continue;
                const IntExprs x(int_exprs(context, ModelRegular::variables(context, entry.index)));
                const IntArgs transitions = int_args(ModelRegular::transitions(context, entry.index));
                const IntSet finals = int_set(ModelRegular::finals(context, entry.index));
                const int states = r.states(), symbols = r.symbols(), initial = r.initial();
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    regular(builder, x, states, symbols, transitions, initial, finals, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each regular_nfa by the regular_nfa its view reads back.
        std::size_t
        replace_regular_nfas(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelRegularNfa::records(context)) {
                const auto& r = entry.record;
                const IntExprs x(int_exprs(context, ModelRegularNfa::variables(context, entry.index)));
                const std::span<const int> cells = ModelRegularNfa::transitions(context, entry.index);
                std::vector<IntSet> transitions;
                for (std::size_t i = 0; i < cells.size(); i += static_cast<std::size_t>(cells[i]) + 1) {
                    const std::size_t count = static_cast<std::size_t>(cells[i]);
                    transitions.push_back(int_set(std::span<const int>(cells.data() + i + 1, count)));
                }
                const IntSet finals = int_set(ModelRegularNfa::finals(context, entry.index));
                const int states = r.states(), symbol_min = r.symbol_min(), initial = r.initial();
                const int symbol_max = symbol_min + r.symbols() - 1;
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    regular_nfa(builder, x, states, symbol_min, symbol_max, transitions, initial, finals, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// The edges of a graph view as posting arguments.
        struct GraphEdges {
            std::vector<int> from, to, weights;
            std::vector<Gecode::Model::BoolExpr> selectors;
        };

        GraphEdges
        graph_edges(const ModelPassContext& context, const ModelRecordView<ModelGraphEdge>& edges) {
            GraphEdges result;
            for (const auto& edge : edges) {
                result.from.push_back(static_cast<int>(edge.from()));
                result.to.push_back(static_cast<int>(edge.to()));
                result.selectors.push_back(context.bool_expr(edge.selector()));
            }
            return result;
        }

        GraphEdges
        graph_edges(const ModelPassContext& context, const ModelRecordView<ModelWeightedGraphEdge>& edges) {
            GraphEdges result;
            for (const auto& edge : edges) {
                result.from.push_back(static_cast<int>(edge.from()));
                result.to.push_back(static_cast<int>(edge.to()));
                result.weights.push_back(edge.weight());
                result.selectors.push_back(context.bool_expr(edge.selector()));
            }
            return result;
        }

        /// A posting function of reachable, tree and their directed forms.
        using RootedPost = void (*)(Gecode::Model&, const IntArgs&, const IntArgs&, const Gecode::Model::IntExpr&,
                                    const BoolExprs&, const BoolExprs&, IntPropLevel);

        /// Replace each record of \a View with a zero offset by the
        /// operation, \a directed or \a undirected, that its view reads back.
        template <class View>
        std::size_t
        replace_rooted(ModelPassContext& context, RootedPost directed, RootedPost undirected) {
            std::size_t replaced = 0;
            for (const auto& entry : View::records(context)) {
                const auto& r = entry.record;
                if (r.offset() != 0 || r.root_kind() == ModelGraphTerminalKind::Free)
                    continue;
                const GraphEdges edges = graph_edges(context, View::edges(context, entry.index));
                const BoolExprs nodes(bool_exprs(context, View::nodes(context, entry.index)));
                const Gecode::Model::IntExpr root =
                    int_operand(context, r.root(), r.root_kind() == ModelGraphTerminalKind::Literal);
                const RootedPost post = r.directed() ? directed : undirected;
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    post(builder, IntArgs(edges.from), IntArgs(edges.to), root, nodes, BoolExprs(edges.selectors), ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        std::size_t
        replace_reachabilities(ModelPassContext& context) {
            return replace_rooted<ModelReachability>(context, dreachable, reachable);
        }

        std::size_t
        replace_trees(ModelPassContext& context) {
            return replace_rooted<ModelTree>(context, dtree, tree);
        }

        /// Replace each weighted spanning tree with a zero offset by the one
        /// its view reads back.
        std::size_t
        replace_weighted_trees(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelWeightedTree::records(context)) {
                const auto& r = entry.record;
                if (r.offset() != 0)
                    continue;
                const GraphEdges edges = graph_edges(context, ModelWeightedTree::edges(context, entry.index));
                const unsigned nodes = r.node_count();
                const bool directed = r.directed();
                const Gecode::Model::IntExpr root = int_operand(context, r.root(), r.constant_root());
                const Gecode::Model::IntExpr cost = int_operand(context, r.cost(), r.constant_cost());
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    if (directed)
                        d_weighted_spanning_tree(builder, nodes, IntArgs(edges.from), IntArgs(edges.to),
                                                 IntArgs(edges.weights), root, BoolExprs(edges.selectors), cost, ipl);
                    else
                        weighted_spanning_tree(builder, nodes, IntArgs(edges.from), IntArgs(edges.to),
                                               IntArgs(edges.weights), BoolExprs(edges.selectors), cost, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each graph path with a zero offset by the one its view
        /// reads back.
        std::size_t
        replace_graph_paths(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelGraphPath::records(context)) {
                const auto& r = entry.record;
                if (r.offset() != 0)
                    continue;
                const bool weighted = r.weighted(), directed = r.directed();
                const GraphEdges edges =
                    weighted ? graph_edges(context, ModelGraphPath::weighted_edges(context, entry.index))
                             : graph_edges(context, ModelGraphPath::edges(context, entry.index));
                const BoolExprs nodes(bool_exprs(context, ModelGraphPath::nodes(context, entry.index)));
                const Gecode::Model::IntExpr source = int_operand(context, r.source(), r.constant_source());
                const Gecode::Model::IntExpr sink = int_operand(context, r.sink(), r.constant_sink());
                const Gecode::Model::IntExpr cost = int_operand(context, r.cost(), r.constant_cost());
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    const IntArgs from(edges.from), to(edges.to), weights(edges.weights);
                    const BoolExprs selectors(edges.selectors);
                    if (weighted && directed)
                        bounded_dpath(builder, from, to, weights, source, sink, nodes, selectors, cost, ipl);
                    else if (weighted)
                        bounded_path(builder, from, to, weights, source, sink, nodes, selectors, cost, ipl);
                    else if (directed)
                        dpath(builder, from, to, source, sink, nodes, selectors, ipl);
                    else
                        graph_path(builder, from, to, source, sink, nodes, selectors, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each Steiner tree with a zero offset by the one its view
        /// reads back.
        std::size_t
        replace_steiners(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelSteiner::records(context)) {
                const auto& r = entry.record;
                if (r.offset() != 0)
                    continue;
                const GraphEdges edges = graph_edges(context, ModelSteiner::edges(context, entry.index));
                const BoolExprs nodes(bool_exprs(context, ModelSteiner::nodes(context, entry.index)));
                const bool directed = r.directed();
                const Gecode::Model::IntExpr root = int_operand(context, r.root(), r.constant_root());
                const Gecode::Model::IntExpr cost = int_operand(context, r.cost(), r.constant_cost());
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    const IntArgs from(edges.from), to(edges.to), weights(edges.weights);
                    const BoolExprs selectors(edges.selectors);
                    if (directed)
                        dsteiner(builder, from, to, weights, root, nodes, selectors, cost, ipl);
                    else
                        steiner(builder, from, to, weights, nodes, selectors, cost, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each unary resource by the one its view reads back.
        std::size_t
        replace_unaries(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelUnary::records(context)) {
                const auto& r = entry.record;
                const IntExprs starts(int_exprs(context, ModelUnary::starts(context, entry.index)));
                const IntArgs durations = int_args(ModelUnary::durations(context, entry.index));
                const bool optional = r.optional();
                const BoolExprs present(bool_exprs(context, ModelUnary::presences(context, entry.index)));
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    if (optional)
                        unary(builder, starts, durations, present, ipl);
                    else
                        unary(builder, starts, durations, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each cumulative resource with variable durations and
        /// resources by the one its view reads back.
        std::size_t
        replace_cumulatives(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelCumulative::records(context)) {
                const auto& r = entry.record;
                if (r.kind() != ModelCumulativeKind::Cumulative || r.explicit_ends() || r.task_types())
                    continue;
                const std::span<const std::uint32_t> variables = ModelCumulative::variables(context, entry.index);
                const std::size_t n = r.size();
                const IntExprs starts = int_block(context, variables, 0, n);
                const IntExprs durations = int_block(context, variables, n, n);
                const IntExprs resources = int_block(context, variables, 2 * n, n);
                const Gecode::Model::IntExpr capacity = int_operand(context, r.capacity(), r.constant_capacity());
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    cumulative(builder, capacity, starts, durations, resources, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each span and alternative by the one its view reads back.
        std::size_t
        replace_spans(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelSpan::records(context)) {
                const auto& r = entry.record;
                const std::span<const std::uint32_t> x = ModelSpan::variables(context, entry.index);
                const std::span<const std::uint32_t> p = ModelSpan::presences(context, entry.index);
                const std::size_t n = r.size();
                const Gecode::Model::OptionalIntExpr master{context.int_expr(x[0]), context.bool_expr(p[0])};
                const Gecode::Model::IntExpr duration = context.int_expr(x[1]);
                std::vector<Gecode::Model::OptionalIntExpr> children;
                children.reserve(n);
                for (std::size_t i = 0; i < n; i++)
                    children.push_back({context.int_expr(x[2 + i]), context.bool_expr(p[1 + i])});
                const IntExprs durations = int_block(context, x, 2 + n, n);
                const bool alternative_kind = r.kind() == ModelSpanKind::Alternative;
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    if (alternative_kind)
                        alternative(builder, master, duration, children, durations, ipl);
                    else
                        span(builder, master, duration, children, durations, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each bin packing by the one its view reads back.
        std::size_t
        replace_bin_packings(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelPacking::records(context)) {
                const auto& r = entry.record;
                if (r.kind() != ModelPackingKind::BinPackingLoad)
                    continue;
                const std::span<const std::uint32_t> variables = ModelPacking::variables(context, entry.index);
                const IntExprs loads = int_block(context, variables, 0, r.first_count());
                const IntExprs bins = int_block(context, variables, r.first_count(), r.second_count());
                const IntArgs weights = int_args(ModelPacking::values(context, entry.index));
                const int offset = r.offset();
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    bin_packing(builder, loads, offset, bins, weights, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

#ifdef GECODE_HAS_SET_VARS
        using SetExprs = Gecode::Model::SetExprArgs;

        SetExprs
        set_exprs(const ModelPassContext& context, std::span<const std::uint32_t> variables) {
            std::vector<Gecode::Model::SetExpr> result;
            for (std::uint32_t x : variables)
                result.push_back(context.set_expr(x));
            return SetExprs(result);
        }

        /// Replace each set relation reified by a variable and each weights
        /// record by the one its view reads back.
        std::size_t
        replace_set_constraints(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelSetConstraint::records(context)) {
                const auto& r = entry.record;
                if (r.opcode() == ModelSetOpcode::Relation && r.reification().reified()) {
                    const Gecode::Model::SetExpr left = context.set_expr(r.left());
                    const Gecode::Model::SetExpr right = context.set_expr(r.right());
                    const SetRelType relation = r.set_relation();
                    const Gecode::Model::Reify control = reification(context, r.reification());
                    context.replace(entry.operation,
                                    [=](Gecode::Model& builder) { rel(builder, left, relation, right, control); });
                } else if (r.opcode() == ModelSetOpcode::Weights) {
                    const IntArgs values = int_args(ModelSetConstraint::values(context, entry.index));
                    const IntArgs weighted = int_args(ModelSetConstraint::weights(context, entry.index));
                    const Gecode::Model::SetExpr set = context.set_expr(r.left());
                    const Gecode::Model::IntExpr total = context.int_expr(r.right());
                    context.replace(entry.operation,
                                    [=](Gecode::Model& builder) { weights(builder, values, weighted, set, total); });
                } else {
                    continue;
                }
                ++replaced;
            }
            return replaced;
        }

        /// Replace each global cardinality with count variables by the one
        /// its view reads back.
        std::size_t
        replace_set_globals(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelSetGlobal::records(context)) {
                const auto& r = entry.record;
                if (r.kind() != ModelSetGlobalKind::Gcc)
                    continue;
                const SetExprs x = set_exprs(context, ModelSetGlobal::sets(context, entry.index));
                const IntArgs cover = int_args(ModelSetGlobal::values(context, entry.index));
                const IntExprs counts(int_exprs(context, ModelSetGlobal::integers(context, entry.index)));
                const bool closed = r.closed();
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    global_cardinality(builder, x, cover, counts, closed, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each one-dimensional element and each selection over
        /// constant sets by the one its view reads back.
        std::size_t
        replace_set_arrays(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelSetArray::records(context)) {
                const auto& r = entry.record;
                const ModelSetArrayKind kind = r.kind();
                if (r.matrix() || (kind != ModelSetArrayKind::ElementVar && kind != ModelSetArrayKind::ElementConst &&
                                   kind != ModelSetArrayKind::SelectConst))
                    continue;
                const SetExprs x = set_exprs(context, ModelSetArray::sets(context, entry.index));
                std::vector<IntSet> literals;
                literals.reserve(r.literal_count());
                for (std::size_t k = 0; k < r.literal_count(); k++)
                    literals.push_back(ModelSetArray::literal(context, entry.index, k));
                const Gecode::Model::SetExpr result = context.set_expr(r.result());
                const int offset = r.offset();
                const SetOpType operation = r.operation();
                const IntSet universe = ModelSetArray::universe(context, entry.index);
                if (kind == ModelSetArrayKind::SelectConst) {
                    const Gecode::Model::SetExpr selector = context.set_expr(r.selector());
                    context.replace(entry.operation, [=](Gecode::Model& builder) {
                        element(builder, operation, literals, selector, result, universe);
                    });
                } else {
                    const Gecode::Model::IntExpr selector = context.int_expr(r.selector());
                    const bool constant = kind == ModelSetArrayKind::ElementConst;
                    context.replace(entry.operation, [=](Gecode::Model& builder) {
                        if (constant)
                            element(builder, literals, selector, offset, result);
                        else
                            element(builder, x, selector, offset, result);
                    });
                }
                ++replaced;
            }
            return replaced;
        }

        /// Replace each channel between integers and sets by the one its
        /// view reads back.
        std::size_t
        replace_set_channels(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelSetChannel::records(context)) {
                const auto& r = entry.record;
                if (r.kind() != ModelSetChannelKind::IntSet || r.first_offset() != 0 || r.second_offset() != 0)
                    continue;
                const IntExprs first(int_exprs(context, ModelSetChannel::first(context, entry.index)));
                const SetExprs second = set_exprs(context, ModelSetChannel::second(context, entry.index));
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) { channel(builder, first, second, ipl); });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each roots channel by the native or MiniZinc roots its view
        /// reads back.
        std::size_t
        replace_roots(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelSetChannel::records(context)) {
                const auto& r = entry.record;
                if (r.kind() != ModelSetChannelKind::Roots)
                    continue;
                const IntExprs x(int_exprs(context, ModelSetChannel::first(context, entry.index)));
                const Gecode::Model::SetExpr s = context.set_expr(r.selector());
                const Gecode::Model::SetExpr t = context.set_expr(r.result());
                const int offset = r.first_offset();
                const ModelRootsSizing sizing = r.roots_sizing();
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    if (sizing == ModelRootsSizing::Exact)
                        gecode_roots(builder, x, offset, s, t, ipl);
                    else
                        roots(builder, x, s, t);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace the posted set expression s0 = s1 | s2 of the set
        /// expression model by the same expression.
        std::size_t
        replace_set_expressions(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelSetExpression::records(context)) {
                if (entry.record.use() != ModelSetExpressionUse::Relation || entry.record.relation() != SRT_EQ)
                    continue;
                const Gecode::Model::SetExpr s0 = context.set_expr(0);
                const Gecode::Model::SetExpr s1 = context.set_expr(1);
                const Gecode::Model::SetExpr s2 = context.set_expr(2);
                context.replace(entry.operation, [=](Gecode::Model& builder) { rel(builder, s0 == (s1 | s2)); });
                ++replaced;
            }
            return replaced;
        }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
        /// Return a float channeled to each integer of \a replace, in order,
        /// so that branching on the integers fixes the floats.
        std::vector<FloatRef>
        channeled_floats(ReplaceModel& replace) {
            std::vector<FloatRef> result;
            for (IntRef x : replace.ints) {
                const FloatRef f = replace.model.float_var(-10, 10);
                channel(replace.model, x, f);
                result.push_back(f);
            }
            return result;
        }

        /// Return \a count floats of \a variables from \a first.
        FloatExprs
        float_block(const ModelPassContext& context, std::span<const std::uint32_t> variables, std::size_t first,
                    std::size_t count) {
            std::vector<Gecode::Model::FloatExpr> result;
            result.reserve(count);
            for (std::size_t i = 0; i < count; i++)
                result.push_back(context.float_expr(variables[first + i]));
            return FloatExprs(result);
        }

        /// Return \a count values of \a values from \a first.
        FloatValArgs
        float_vals(std::span<const FloatVal> values, std::size_t first, std::size_t count) {
            FloatValArgs result(static_cast<int>(count));
            for (std::size_t i = 0; i < count; i++)
                result[static_cast<int>(i)] = values[first + i];
            return result;
        }

        /// Replace each float relation reified by a variable by the one its
        /// view reads back.
        std::size_t
        replace_float_relations(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFloatRelation::records(context)) {
                const auto& r = entry.record;
                if (!r.reification().reified() || r.constant_right())
                    continue;
                const Gecode::Model::FloatExpr left = context.float_expr(r.left());
                const Gecode::Model::FloatExpr right = context.float_expr(r.right());
                const FloatRelType relation = r.relation();
                const Gecode::Model::Reify control = reification(context, r.reification());
                context.replace(entry.operation,
                                [=](Gecode::Model& builder) { rel(builder, left, relation, right, control); });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each float linear that is not reified by the one its view
        /// reads back.
        std::size_t
        replace_float_linears(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFloatLinear::records(context)) {
                const auto& r = entry.record;
                if (r.reification().reified())
                    continue;
                std::vector<FloatVal> coefficients;
                std::vector<Gecode::Model::FloatExpr> variables;
                for (const ModelFloatTerm& term : ModelFloatLinear::terms(context, entry.index)) {
                    coefficients.push_back(term.coefficient());
                    variables.push_back(context.float_expr(term.variable()));
                }
                const FloatValArgs a(coefficients);
                const FloatExprs x(variables);
                const FloatRelType relation = r.relation();
                const FloatVal constant = r.constant();
                context.replace(entry.operation,
                                [=](Gecode::Model& builder) { linear(builder, a, x, relation, constant); });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each float product by the one its view reads back.
        std::size_t
        replace_float_arithmetic(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFloatArithmetic::records(context)) {
                const auto& r = entry.record;
                if (r.opcode() != ModelFloatArithmeticOpcode::Times)
                    continue;
                const Gecode::Model::FloatExpr x = context.float_expr(r.x());
                const Gecode::Model::FloatExpr y = context.float_expr(r.y());
                const Gecode::Model::FloatExpr result = context.float_expr(r.result());
                context.replace(entry.operation, [=](Gecode::Model& builder) { mult(builder, x, y, result); });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each float element over constants or variables by the one
        /// its view reads back.
        std::size_t
        replace_float_arrays(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFloatArray::records(context)) {
                const auto& r = entry.record;
                const ModelFloatArrayOpcode opcode = r.opcode();
                if (opcode != ModelFloatArrayOpcode::ElementConstants &&
                    opcode != ModelFloatArrayOpcode::ElementVariables)
                    continue;
                const Gecode::Model::IntExpr selector = context.int_expr(r.selector());
                const int offset = r.offset();
                const Gecode::Model::FloatExpr result = context.float_expr(r.result());
                if (opcode == ModelFloatArrayOpcode::ElementConstants) {
                    const FloatValArgs values =
                        float_vals(ModelFloatArray::constants(context, entry.index), 0, r.size());
                    context.replace(entry.operation, [=](Gecode::Model& builder) {
                        element(builder, values, selector, offset, result);
                    });
                } else {
                    const FloatExprs x =
                        float_block(context, ModelFloatArray::variables(context, entry.index), 0, r.size());
                    context.replace(entry.operation,
                                    [=](Gecode::Model& builder) { element(builder, x, selector, offset, result); });
                }
                ++replaced;
            }
            return replaced;
        }

        /// Replace each argmin of non-optional floats by the one its view
        /// reads back.
        std::size_t
        replace_float_orders(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFloatOrder::records(context)) {
                const auto& r = entry.record;
                if (r.opcode() != ModelFloatOrderOpcode::ArgMinimum || r.optional() || r.weak())
                    continue;
                const FloatExprs x = float_block(context, ModelFloatOrder::first(context, entry.index), 0, r.size());
                const int offset = r.offset();
                const Gecode::Model::IntExpr result = context.int_expr(r.result());
                const bool tiebreak = r.tiebreak();
                context.replace(entry.operation,
                                [=](Gecode::Model& builder) { argmin(builder, x, offset, result, tiebreak); });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each continuous piecewise linear function by the one its
        /// view reads back.
        std::size_t
        replace_float_piecewise(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFloatPiecewise::records(context)) {
                const auto& r = entry.record;
                if (r.kind() != ModelFloatPiecewiseKind::Continuous)
                    continue;
                const std::span<const FloatVal> values = ModelFloatPiecewise::values(context, entry.index);
                const FloatValArgs xs = float_vals(values, 0, r.size());
                const FloatValArgs ys = float_vals(values, r.size(), r.size());
                const Gecode::Model::FloatExpr x = context.float_expr(r.x());
                const Gecode::Model::FloatExpr y = context.float_expr(r.y());
                context.replace(entry.operation,
                                [=](Gecode::Model& builder) { piecewise_linear(builder, x, y, xs, ys); });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each conditional over float variables by the one its view
        /// reads back.
        std::size_t
        replace_float_conditionals(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFloatConditional::records(context)) {
                const auto& r = entry.record;
                if (r.kind() != ModelFloatConditionalKind::Variable)
                    continue;
                const BoolExprs controls(bool_exprs(context, ModelFloatConditional::controls(context, entry.index)));
                const FloatExprs branches =
                    float_block(context, ModelFloatConditional::branches(context, entry.index), 0, r.size());
                const Gecode::Model::FloatExpr result = context.float_expr(r.result());
                context.replace(entry.operation,
                                [=](Gecode::Model& builder) { ite(builder, controls, branches, result); });
                ++replaced;
            }
            return replaced;
        }

        /// Return \a count identifiers of \a ids from \a first.
        IntArgs
        id_block(std::span<const int> ids, std::size_t first, std::size_t count) {
            return IntArgs(std::vector<int>(ids.begin() + first, ids.begin() + first + count));
        }

        /// Replace each neural network by the one its view reads back.
        std::size_t
        replace_float_neural(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFloatNeural::records(context)) {
                const auto& r = entry.record;
                const std::size_t inputs = r.input_count();
                const std::size_t outputs = r.output_count();
                const std::size_t nodes = r.node_count();
                const std::size_t edges = r.edge_count();
                const std::span<const std::uint32_t> variables = ModelFloatNeural::variables(context, entry.index);
                const std::span<const FloatVal> values = ModelFloatNeural::values(context, entry.index);
                const std::span<const int> ids = ModelFloatNeural::ids(context, entry.index);
                if (values.size() != nodes + edges)
                    throw std::logic_error("neural values are not the biases and weights");
                const FloatExprs x = float_block(context, variables, 0, inputs);
                const FloatExprs y = float_block(context, variables, inputs, outputs);
                const IntArgs input_ids = id_block(ids, 0, inputs);
                const IntArgs output_ids = id_block(ids, inputs, outputs);
                const IntArgs parents = id_block(ids, inputs + outputs, edges);
                const IntArgs first_edges = id_block(ids, inputs + outputs + edges, nodes);
                const FloatValArgs biases = float_vals(values, 0, nodes);
                const FloatValArgs weights = float_vals(values, nodes, edges);
                const ModelNeuronType activation = r.activation();
                const int node_offset = r.node_offset();
                const int edge_offset = r.edge_offset();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    neural_net(builder, x, input_ids, y, output_ids, biases, weights, parents, first_edges, activation,
                               node_offset, edge_offset);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each channel between an integer and a float by the one its
        /// view reads back.
        std::size_t
        replace_float_channels(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFloatChannel::records(context)) {
                const Gecode::Model::IntExpr x = context.int_expr(entry.record.integer());
                const Gecode::Model::FloatExpr f = context.float_expr(entry.record.floating());
                context.replace(entry.operation, [=](Gecode::Model& builder) { channel(builder, x, f); });
                ++replaced;
            }
            return replaced;
        }

        /// Replace the posted float expression f0 + f1 = f2 of the float
        /// expression model by the same expression.
        std::size_t
        replace_float_expressions(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFloatExpression::records(context)) {
                if (entry.record.use() != ModelFloatExpressionUse::Relation || entry.record.relation() != FRT_EQ)
                    continue;
                const Gecode::Model::FloatExpr f0 = context.float_expr(0);
                const Gecode::Model::FloatExpr f1 = context.float_expr(1);
                const Gecode::Model::FloatExpr f2 = context.float_expr(2);
                context.replace(entry.operation, [=](Gecode::Model& builder) { rel(builder, f0 + f1 == f2); });
                ++replaced;
            }
            return replaced;
        }
#endif

        /// Return \a variables as optional integers with \a presences.
        Gecode::Model::OptionalIntExprArgs
        optional_ints(const ModelPassContext& context, std::span<const std::uint32_t> variables,
                      std::span<const std::uint32_t> presences) {
            std::vector<Gecode::Model::OptionalIntExpr> result;
            result.reserve(variables.size());
            for (std::size_t i = 0; i < variables.size(); i++)
                result.push_back({context.int_expr(variables[i]), context.bool_expr(presences[i])});
            return Gecode::Model::OptionalIntExprArgs(result);
        }

        /// Replace each network flow by the one its view reads back.
        std::size_t
        replace_flows(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelFlow::records(context)) {
                const IntArgs from = int_args(ModelFlow::from(context, entry.index));
                const IntArgs to = int_args(ModelFlow::to(context, entry.index));
                const IntArgs balances = int_args(ModelFlow::balances(context, entry.index));
                const IntArgs weights = int_args(ModelFlow::weights(context, entry.index));
                const IntExprs flow(int_exprs(context, ModelFlow::variables(context, entry.index)));
                const bool weighted = entry.record.weighted();
                const Gecode::Model::IntExpr cost =
                    weighted ? context.int_expr(ModelFlow::cost(context, entry.index)) : Gecode::Model::IntExpr(0);
                const IntPropLevel ipl = entry.record.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    if (weighted)
                        network_flow_cost(builder, from, to, balances, weights, flow, cost, ipl);
                    else
                        network_flow(builder, from, to, balances, flow, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

        /// Replace each integer table by the one its view reads back.
        std::size_t
        replace_tables(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelTable::records(context)) {
                const auto& r = entry.record;
                if (r.kind() != ModelTableKind::IntegerTable)
                    continue;
                const auto variables = ModelTable::variables(context, entry.index);
                const auto values = ModelTable::tuples(context, entry.index);
                TupleSet tuples(static_cast<int>(variables.size()));
                for (std::size_t i = 0; i < values.size(); i += variables.size())
                    tuples.add(int_args(values.subspan(i, variables.size())));
                tuples.finalize();
                const IntPropLevel ipl = r.ipl();
                const ModelReification reify = r.reification();
                if (r.optional() && reify.control) {
                    const auto x = optional_ints(context, variables, ModelTable::presences(context, entry.index));
                    const Gecode::Model::BoolExpr guard = context.bool_expr(*reify.control);
                    context.replace(entry.operation,
                                    [=](Gecode::Model& builder) { extensional(builder, x, tuples, guard, ipl); });
                } else {
                    const IntExprs x(int_exprs(context, variables));
                    const Gecode::Model::Reify control = reification(context, reify);
                    context.replace(entry.operation,
                                    [=](Gecode::Model& builder) { extensional(builder, x, tuples, control, ipl); });
                }
                ++replaced;
            }
            return replaced;
        }

        /// Replace each two-dimensional element by the one its view reads back.
        std::size_t
        replace_elements2d(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelElement::records2d(context)) {
                const auto& r = entry.record;
                const Gecode::Model::IntExpr column = context.int_expr(r.column()), row = context.int_expr(r.row()),
                                             result = context.int_expr(r.result());
                const int column_offset = r.column_offset(), row_offset = r.row_offset();
                const unsigned int width = r.width(), height = r.height();
                const IntPropLevel ipl = r.ipl();
                if (r.payload_kind() == ModelElementPayloadKind::ConstantInt) {
                    const IntArgs values = int_args(ModelElement::constants2d(context, entry.index));
                    context.replace(entry.operation, [=](Gecode::Model& builder) {
                        element(builder, values, column, column_offset, width, row, row_offset, height, result, ipl);
                    });
                } else {
                    const IntExprs values(int_exprs(context, ModelElement::variables2d(context, entry.index)));
                    context.replace(entry.operation, [=](Gecode::Model& builder) {
                        element(builder, values, column, column_offset, width, row, row_offset, height, result, ipl);
                    });
                }
                ++replaced;
            }
            return replaced;
        }

        /// Replace each integer minimum and argmax by the one its view reads
        /// back.
        std::size_t
        replace_extrema(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelExtrema::records(context)) {
                const auto& r = entry.record;
                const auto variables = ModelExtrema::variables(context, entry.index);
                const IntPropLevel ipl = r.ipl();
                if (r.opcode() == ModelExtremaOpcode::Minimum && r.optional()) {
                    const auto x = optional_ints(context, variables, ModelExtrema::presences(context, entry.index));
                    const Gecode::Model::IntExpr y = context.int_expr(r.result());
                    context.replace(entry.operation, [=](Gecode::Model& builder) { min(builder, x, y, ipl); });
                } else if (r.opcode() == ModelExtremaOpcode::ArgMaximum && !r.optional()) {
                    const IntExprs x(int_exprs(context, variables));
                    const Gecode::Model::IntExpr y = context.int_expr(r.selector());
                    const int offset = r.offset();
                    const bool tiebreak = r.tiebreak();
                    context.replace(entry.operation,
                                    [=](Gecode::Model& builder) { argmax(builder, x, offset, y, tiebreak, ipl); });
                } else {
                    continue;
                }
                ++replaced;
            }
            return replaced;
        }

        /// Replace each strict lexicographic order and optional increasing
        /// order by the one its view reads back.
        std::size_t
        replace_orders(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelOrder::records(context)) {
                const auto& r = entry.record;
                const auto first = ModelOrder::first(context, entry.index);
                const IntPropLevel ipl = r.ipl();
                if (r.opcode() == ModelOrderOpcode::LexLess && r.kind() == ModelOrderKind::Integer) {
                    const IntExprs x(int_exprs(context, first));
                    const IntExprs y(int_exprs(context, ModelOrder::second(context, entry.index)));
                    context.replace(entry.operation, [=](Gecode::Model& builder) { rel(builder, x, IRT_LT, y, ipl); });
                } else if (r.opcode() == ModelOrderOpcode::Increasing && r.optional()) {
                    const auto x = optional_ints(context, first, ModelOrder::presences(context, entry.index));
                    context.replace(entry.operation, [=](Gecode::Model& builder) { rel(builder, x, IRT_LQ, ipl); });
                } else {
                    continue;
                }
                ++replaced;
            }
            return replaced;
        }

        /// Replace each static symmetry by the one its view reads back.
        std::size_t
        replace_symmetries(ModelPassContext& context) {
            std::size_t replaced = 0;
            for (const auto& entry : ModelSymmetry::records(context)) {
                const auto& r = entry.record;
                const IntExprs x(int_exprs(context, ModelSymmetry::variables(context, entry.index)));
                const auto stored = ModelSymmetry::permutations(context, entry.index);
                const IntArgs permutations(std::vector<int>(stored.begin(), stored.end()));
                const bool square = r.square();
                const auto rows = static_cast<unsigned int>(r.rows()), width = static_cast<unsigned int>(r.width());
                const IntPropLevel ipl = r.ipl();
                context.replace(entry.operation, [=](Gecode::Model& builder) {
                    if (square)
                        var_sqr_sym(builder, x, width, ipl);
                    else
                        var_perm_sym(builder, x, permutations, rows, ipl);
                });
                ++replaced;
            }
            return replaced;
        }

    } // namespace

    /**
     * A token of each opt-in header's view replaces its operation by the
     * operation that the view reads back, which keeps the solutions. The
     * expression records do not expose their expressions, so their
     * replacements restate the posted ones; they run in two passes, the
     * second after the first one's edits.
     */
    class ViewReplace : public Test::Base {
    public:
        ViewReplace() : Test::Base("Model::Pass::ViewReplace") {}
        bool
        run() override {
            ReplaceModel linear_model(2, 0, 2, 1);
            linear(linear_model.model, IntArgs({1, 2}), IntExprs{linear_model.ints[0], linear_model.ints[1]}, IRT_LQ, 3,
                   imp(linear_model.bools[0]));
            ReplaceModel clause_model(0, 0, 0, 3);
            clause(clause_model.model, BOT_OR, BoolExprs{clause_model.bools[0], clause_model.bools[1]},
                   BoolExprs{clause_model.bools[2]}, 1);
            ReplaceModel channel_model(8, 0, 2, 0);
            const auto& c = channel_model.ints;
            channel(channel_model.model, IntExprs{c[0], c[1]}, IntExprs{c[2], c[3]});
            // An offset channel is an Integer record with its offsets.
            channel(channel_model.model, IntExprs{c[4], c[5]}, 1, IntExprs{c[6], c[7]}, 1);
            ReplaceModel expression_model(3, 0, 3, 3);
            const auto& x = expression_model.ints;
            const auto& b = expression_model.bools;
            rel(expression_model.model, x[0] * x[1] <= x[2] + 1);
            rel(expression_model.model, b[0] || (b[1] && !b[2]));
            ReplaceModel count_model(3, 0, 2, 0);
            count(count_model.model, IntExprs{count_model.ints[0], count_model.ints[1]}, Gecode::Model::IntExpr(1),
                  IRT_LQ, count_model.ints[2]);
            ReplaceModel ite_model(3, 0, 2, 1);
            ite(ite_model.model, ite_model.bools[0], ite_model.ints[0], ite_model.ints[1], ite_model.ints[2]);
            return same_after_replace(linear_model, "a reified linear", 1, {replace_reified_linears}) &&
                   same_after_replace(clause_model, "a clause", 1, {replace_clauses}) &&
                   same_after_replace(channel_model, "the array channels", 2, {replace_array_channels}) &&
                   same_after_replace(expression_model, "the expressions", 2,
                                      {replace_int_expressions, replace_bool_expressions}) &&
                   same_after_replace(count_model, "a count", 1, {replace_counts}) &&
                   same_after_replace(ite_model, "an ite", 1, {replace_ites}) && structure_replaced() &&
                   globals_replaced() && sets_replaced() && floats_replaced();
        }

    private:
        /// Return whether a token of each set view replaces its operation by
        /// the one the view reads back.
        static bool
        sets_replaced() {
#ifdef GECODE_HAS_SET_VARS
            ReplaceModel constraint_model(1, 0, 6, 1, 3);
            const auto& cs = constraint_model.sets;
            rel(constraint_model.model, cs[0], SRT_SUB, cs[1], imp(constraint_model.bools[0]));
            weights(constraint_model.model, IntArgs({0, 1, 3}), IntArgs({1, 2, 4}), cs[2], constraint_model.ints[0]);
            ReplaceModel global_model(2, 0, 2, 0, 2);
            const auto& gs = global_model.sets;
            global_cardinality(global_model.model, SetExprs{gs[0], gs[1]}, IntArgs({0, 2}),
                               IntExprs{global_model.ints[0], global_model.ints[1]});
            ReplaceModel array_model(2, 0, 1, 0, 5);
            const auto& as = array_model.sets;
            element(array_model.model, SetExprs{as[0], as[1]}, array_model.ints[0], 0, as[2]);
            element(array_model.model, IntSetArgs{IntSet({0, 2}), IntSet(1, 3)}, array_model.ints[1], 0, as[3]);
            // An empty selection makes the intersection the universe.
            element(array_model.model, SOT_INTERSECTION, IntSetArgs{IntSet({0, 1}), IntSet({1, 3}), IntSet({1, 2})},
                    as[2], as[4], IntSet(0, 1));
            ReplaceModel channel_model(2, 0, 1, 0, 2);
            const auto& hs = channel_model.sets;
            channel(channel_model.model, IntExprs{channel_model.ints[0], channel_model.ints[1]},
                    SetExprs{hs[0], hs[1]});
            // The integer value 4 lies above the sets, so the native and the
            // MiniZinc roots differ, and the latter's positions start at 1.
            ReplaceModel native_roots_model(2, 0, 4, 0, 2);
            const auto& ns = native_roots_model.sets;
            roots(native_roots_model.model, IntExprs{native_roots_model.ints[0], native_roots_model.ints[1]}, ns[0],
                  ns[1]);
            ReplaceModel exact_roots_model(2, 0, 4, 0, 2);
            const auto& xs = exact_roots_model.sets;
            gecode_roots(exact_roots_model.model, IntExprs{exact_roots_model.ints[0], exact_roots_model.ints[1]}, 1,
                         xs[0], xs[1]);
            ReplaceModel expression_model(0, 0, 0, 0, 3);
            const auto& es = expression_model.sets;
            rel(expression_model.model, es[0] == (es[1] | es[2]));
            return same_after_replace(constraint_model, "set constraints", 2, {replace_set_constraints}) &&
                   same_after_replace(global_model, "a set global cardinality", 1, {replace_set_globals}) &&
                   same_after_replace(array_model, "set elements", 3, {replace_set_arrays}) &&
                   same_after_replace(channel_model, "a set channel", 1, {replace_set_channels}) &&
                   same_after_replace(native_roots_model, "a native roots", 1, {replace_roots}) &&
                   same_after_replace(exact_roots_model, "a MiniZinc roots", 1, {replace_roots}) &&
                   same_after_replace(expression_model, "a set expression", 1, {replace_set_expressions});
#else
            return true;
#endif
        }

        /**
         * Return whether a token of each float view replaces its operation by
         * the one the view reads back. Each integer has a float channeled to
         * it, so the integer solutions follow the floats.
         */
        static bool
        floats_replaced() {
#ifdef GECODE_HAS_FLOAT_VARS
            ReplaceModel relation_model(2, 0, 2, 1);
            const std::vector<FloatRef> rf = channeled_floats(relation_model);
            rel(relation_model.model, rf[0], FRT_LQ, rf[1], imp(relation_model.bools[0]));
            ReplaceModel linear_model(2, 0, 2, 0);
            const std::vector<FloatRef> lf = channeled_floats(linear_model);
            linear(linear_model.model, FloatValArgs({1, 2}), FloatExprs{lf[0], lf[1]}, FRT_LQ, 3);
            ReplaceModel product_model(3, 0, 2, 0);
            const std::vector<FloatRef> pf = channeled_floats(product_model);
            mult(product_model.model, pf[0], pf[1], pf[2]);
            ReplaceModel array_model(6, 0, 3, 0);
            const std::vector<FloatRef> af = channeled_floats(array_model);
            element(array_model.model, FloatValArgs({1, 3}), array_model.ints[0], 0, af[2]);
            element(array_model.model, FloatExprs{af[3], af[4]}, array_model.ints[1], 0, af[5]);
            ReplaceModel order_model(3, 0, 2, 0);
            const std::vector<FloatRef> of = channeled_floats(order_model);
            argmin(order_model.model, FloatExprs{of[0], of[1]}, 0, order_model.ints[2]);
            ReplaceModel piecewise_model(2, 0, 2, 0);
            const std::vector<FloatRef> wf = channeled_floats(piecewise_model);
            piecewise_linear(piecewise_model.model, wf[0], wf[1], FloatValArgs({0, 2}), FloatValArgs({2, 0}));
            ReplaceModel conditional_model(3, 0, 2, 2);
            const std::vector<FloatRef> cf = channeled_floats(conditional_model);
            ite(conditional_model.model, BoolExprs{conditional_model.bools[0], conditional_model.bools[1]},
                FloatExprs{cf[0], cf[1]}, cf[2]);
            ReplaceModel neural_model(2, 0, 3, 0);
            const std::vector<FloatRef> nf = channeled_floats(neural_model);
            neural_net(neural_model.model, FloatExprs{nf[0]}, IntArgs({0}), FloatExprs{nf[1]}, IntArgs({1}),
                       FloatValArgs({0, 1}), FloatValArgs{FloatVal(1)}, IntArgs({0}), IntArgs({0, 0}));
            ReplaceModel channel_model(2, 0, 2, 0);
            const std::vector<FloatRef> hf = channeled_floats(channel_model);
            rel(channel_model.model, hf[0], FRT_LQ, hf[1]);
            ReplaceModel expression_model(3, 0, 2, 0);
            const std::vector<FloatRef> ef = channeled_floats(expression_model);
            rel(expression_model.model, ef[0] + ef[1] == ef[2]);
            return same_after_replace(relation_model, "a reified float relation", 1, {replace_float_relations}) &&
                   same_after_replace(linear_model, "a float linear", 1, {replace_float_linears}) &&
                   same_after_replace(product_model, "a float product", 1, {replace_float_arithmetic}) &&
                   same_after_replace(array_model, "float elements", 2, {replace_float_arrays}) &&
                   same_after_replace(order_model, "a float argmin", 1, {replace_float_orders}) &&
                   same_after_replace(piecewise_model, "a piecewise linear", 1, {replace_float_piecewise}) &&
                   same_after_replace(conditional_model, "a float conditional", 1, {replace_float_conditionals}) &&
                   same_after_replace(neural_model, "a neural network", 1, {replace_float_neural}) &&
                   same_after_replace(channel_model, "float channels", 2, {replace_float_channels}) &&
                   same_after_replace(expression_model, "a float expression", 1, {replace_float_expressions});
#else
            return true;
#endif
        }

        /**
         * Return whether a token of each regular, graph, scheduling and
         * packing view replaces its operation by the one the view reads back.
         * The graphs are 0->1, 1->2 and 0->2, with node selectors b0..b2 and
         * edge selectors b3..b5 where they have both.
         */
        static bool
        structure_replaced() {
            const std::vector<IntSet> cells{IntSet({1, 2}), IntSet({2}), IntSet({1}), IntSet({2})};
            ReplaceModel dfa_model(3, 1, 2, 0);
            const auto& d = dfa_model.ints;
            regular(dfa_model.model, IntExprs{d[0], d[1], d[2]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet({2}));
            ReplaceModel nfa_model(3, 1, 2, 0);
            const auto& n = nfa_model.ints;
            regular_nfa(nfa_model.model, IntExprs{n[0], n[1], n[2]}, 2, 2, cells, 1, IntSet({2}));
            const IntArgs from({0, 1, 0}), to({1, 2, 2}), weights({2, 3, 4});
            ReplaceModel reach_model(1, 0, 2, 6);
            const auto& rb = reach_model.bools;
            dreachable(reach_model.model, from, to, reach_model.ints[0], BoolExprs{rb[0], rb[1], rb[2]},
                       BoolExprs{rb[3], rb[4], rb[5]});
            ReplaceModel tree_model(1, 0, 2, 6);
            const auto& tb = tree_model.bools;
            tree(tree_model.model, from, to, tree_model.ints[0], BoolExprs{tb[0], tb[1], tb[2]},
                 BoolExprs{tb[3], tb[4], tb[5]});
            ReplaceModel spanning_model(1, 0, 9, 3);
            const auto& sb = spanning_model.bools;
            weighted_spanning_tree(spanning_model.model, 3, from, to, weights, BoolExprs{sb[0], sb[1], sb[2]},
                                   spanning_model.ints[0]);
            ReplaceModel path_model(2, 0, 2, 6);
            const auto& pb = path_model.bools;
            graph_path(path_model.model, from, to, path_model.ints[0], path_model.ints[1],
                       BoolExprs{pb[0], pb[1], pb[2]}, BoolExprs{pb[3], pb[4], pb[5]});
            ReplaceModel steiner_model(1, 0, 9, 6);
            const auto& st = steiner_model.bools;
            dsteiner(steiner_model.model, from, to, weights, Gecode::Model::IntExpr(0), BoolExprs{st[0], st[1], st[2]},
                     BoolExprs{st[3], st[4], st[5]}, steiner_model.ints[0]);
            ReplaceModel unary_model(2, 0, 3, 2);
            const auto& u = unary_model.ints;
            const auto& ub = unary_model.bools;
            unary(unary_model.model, IntExprs{u[0], u[1]}, IntArgs({2, 2}), BoolExprs{ub[0], ub[1]});
            // The starts, durations and resources of two tasks, then the
            // capacity.
            ReplaceModel cumulative_model(7, 0, 2, 0);
            const auto& c = cumulative_model.ints;
            cumulative(cumulative_model.model, c[6], IntExprs{c[0], c[1]}, IntExprs{c[2], c[3]}, IntExprs{c[4], c[5]});
            // The master start and duration, then the child starts and
            // durations.
            ReplaceModel span_model(6, 0, 2, 3);
            const auto& x = span_model.ints;
            const auto& p = span_model.bools;
            span(span_model.model, {x[0], p[0]}, x[1], {{x[2], p[1]}, {x[3], p[2]}}, IntExprs{x[4], x[5]});
            // Three loads, then two bins.
            ReplaceModel packing_model(5, 0, 2, 0);
            const auto& k = packing_model.ints;
            bin_packing(packing_model.model, IntExprs{k[0], k[1], k[2]}, IntExprs{k[3], k[4]}, IntArgs({1, 2}));
            return same_after_replace(dfa_model, "a regular", 1, {replace_regulars}) &&
                   same_after_replace(nfa_model, "a regular_nfa", 1, {replace_regular_nfas}) &&
                   same_after_replace(reach_model, "a reachability", 1, {replace_reachabilities}) &&
                   same_after_replace(tree_model, "a tree", 1, {replace_trees}) &&
                   same_after_replace(spanning_model, "a weighted tree", 1, {replace_weighted_trees}) &&
                   same_after_replace(path_model, "a graph path", 1, {replace_graph_paths}) &&
                   same_after_replace(steiner_model, "a Steiner tree", 1, {replace_steiners}) &&
                   same_after_replace(unary_model, "a unary resource", 1, {replace_unaries}) &&
                   same_after_replace(cumulative_model, "a cumulative resource", 1, {replace_cumulatives}) &&
                   same_after_replace(span_model, "a span", 1, {replace_spans}) &&
                   same_after_replace(packing_model, "a bin packing", 1, {replace_bin_packings});
        }

        /// Return whether a token of each flow, table, two-dimensional
        /// element, extrema, order and symmetry view replaces its operation
        /// by the one the view reads back.
        static bool
        globals_replaced() {
            ReplaceModel flow_model(3, 0, 2, 0);
            const auto& f = flow_model.ints;
            // Node 1 sends one unit to node 3, directly or through node 2.
            network_flow(flow_model.model, IntArgs({1, 2, 1}), IntArgs({2, 3, 3}), IntArgs({1, 0, -1}),
                         IntExprs{f[0], f[1], f[2]});
            ReplaceModel cost_model(4, 0, 4, 0);
            const auto& c = cost_model.ints;
            network_flow_cost(cost_model.model, IntArgs({1, 2, 1}), IntArgs({2, 3, 3}), IntArgs({1, 0, -1}),
                              IntArgs({1, 1, 3}), IntExprs{c[0], c[1], c[2]}, c[3]);
            TupleSet tuples(2);
            tuples.add(IntArgs({0, 1})).add(IntArgs({1, 2})).add(IntArgs({2, 0})).finalize();
            ReplaceModel table_model(4, 0, 2, 4);
            const auto& t = table_model.ints;
            const auto& tb = table_model.bools;
            extensional(table_model.model, IntExprs{t[0], t[1]}, tuples, imp(tb[0]));
            extensional(table_model.model, {{t[2], tb[1]}, {t[3], tb[2]}}, tuples, tb[3]);
            ReplaceModel element_model(6, 0, 2, 0);
            const auto& e = element_model.ints;
            element(element_model.model, IntArgs({0, 1, 2, 2, 1, 0}), e[0], 0, 3, e[1], 1, 2, e[2]);
            element(element_model.model, IntExprs{e[0], e[1], e[2], e[2]}, e[3], 0, 2, e[4], 0, 2, e[5]);
            ReplaceModel extrema_model(6, 0, 2, 2);
            const auto& x = extrema_model.ints;
            const auto& xb = extrema_model.bools;
            min(extrema_model.model, {{x[0], xb[0]}, {x[1], xb[1]}}, x[2]);
            argmax(extrema_model.model, IntExprs{x[0], x[1], x[3]}, 1, x[4]);
            ReplaceModel order_model(6, 0, 2, 2);
            const auto& o = order_model.ints;
            const auto& ob = order_model.bools;
            rel(order_model.model, IntExprs{o[0], o[1]}, IRT_LT, IntExprs{o[2], o[3]});
            rel(order_model.model, {{o[4], ob[0]}, {o[5], ob[1]}}, IRT_LQ);
            ReplaceModel permutation_model(3, 0, 2, 0);
            const auto& p = permutation_model.ints;
            var_perm_sym(permutation_model.model, IntExprs{p[0], p[1], p[2]}, IntArgs({1, 0, 2, 0, 2, 1}), 2);
            ReplaceModel square_model(4, 0, 1, 0);
            const auto& s = square_model.ints;
            var_sqr_sym(square_model.model, IntExprs{s[0], s[1], s[2], s[3]}, 2);
            return same_after_replace(flow_model, "a network flow", 1, {replace_flows}) &&
                   same_after_replace(cost_model, "a network flow with cost", 1, {replace_flows}) &&
                   same_after_replace(table_model, "integer tables", 2, {replace_tables}) &&
                   same_after_replace(element_model, "two-dimensional elements", 2, {replace_elements2d}) &&
                   same_after_replace(extrema_model, "extrema", 2, {replace_extrema}) &&
                   same_after_replace(order_model, "orders", 2, {replace_orders}) &&
                   same_after_replace(permutation_model, "a permutation symmetry", 1, {replace_symmetries}) &&
                   same_after_replace(square_model, "a square symmetry", 1, {replace_symmetries});
        }

    } view_replace;

} // namespace Test::Model

#if defined(GECODE_MODEL_ACCESS_HPP) || defined(GECODE_MODEL_IDENTITY_HPP) ||                                          \
    defined(GECODE_MODEL_INSPECTION_INTERNAL_HPP) || defined(GECODE_MODEL_LOWERING_INTERNAL_HPP) ||                    \
    defined(GECODE_MODEL_INTERNAL_HPP) || defined(GECODE_MODEL_PASSES_INTERNAL_HPP) ||                                 \
    defined(GECODE_MODEL_POOL_HPP) || defined(GECODE_MODEL_POSTING_INTERNAL_HPP) ||                                    \
    defined(GECODE_MODEL_RECORD_FAMILIES_HPP) || defined(GECODE_MODEL_RUNTIME_INTERNAL_HPP) ||                         \
    defined(GECODE_MODEL_STORE_HPP) || defined(GECODE_MODEL_STORE_EDIT_HPP)
#error "test/model/public-pass.cpp must use only the installed Model headers"
#endif

// STATISTICS: test-model
