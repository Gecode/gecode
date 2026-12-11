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
 * Runtime tests: roots, readback, inspection, search, objectives,
 * parallel search and completion.
 */

#include <gecode/model.hh>
#include <gecode/model/records/automaton.hh>
#include <gecode/model/driver.hh>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/records/distance.hh>
#include <gecode/model/records/element.hh>
#include <gecode/model/records/table.hh>
#include <gecode/model/records/flow.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/minimodel.hh>
#include <gecode/driver.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <cmath>
#include <future>
#include <iomanip>
#include <array>
#include <atomic>
#include <iterator>
#include <limits>
#include <memory>
#include <sstream>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::branch_signal;
    using ModelSupport::BranchSignal;
    using ModelSupport::check;
    using ModelSupport::Compiled;
    using ModelSupport::Inspector;
    using ModelSupport::same_signal;

    class NativeOrderAssign : public Test::Base {
    public:
        NativeOrderAssign() : Test::Base("Model::Runtime::Roots::NativeOrderAssign") {}
        bool
        run() override {
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model model;
                auto start = model.int_var(0, 0), later = model.int_var(3, 3);
                auto decision = model.bool_var();
                auto before = std::make_shared<bool>(false);
                auto after = std::make_shared<bool>(false);
                post(model, "before-order", {{}, {decision}},
                     ModelPropagatorCallback([before](ModelPropagatorContext& context) {
                         context.home().status();
                         *before = context.bool_var(0).assigned();
                     }));
                order(model, start, 2, later, 2, decision);
                post(model, "after-order", {{}, {decision}},
                     ModelPropagatorCallback([after](ModelPropagatorContext& context) {
                         context.home().status();
                         *after = context.bool_var(0).assigned() && context.bool_var(0).val() == 0;
                     }));
                auto helpers = model.int_auxs(2, 0, 1);
                auto auxiliary_decision = model.bool_aux();
                order(model, helpers[0], 1, helpers[1], 1, auxiliary_decision);
                assign(model, helpers, INT_VAR_MIN_MIN(), INT_ASSIGN_MIN());
                auto chosen = model.int_vars(2, 0, 1);
                auto final = model.int_var(0, 1);
                assign(model, chosen, INT_VAR_MIN_MIN(), INT_ASSIGN_MIN());
                assign(model, final, INT_ASSIGN_MIN());
                auto paired = model.int_var(0, 1);
                auto paired_helper = model.int_aux(0, 1);
                auto lone_helper = model.int_aux(0, 1);
                auto shown_helper = model.int_var(0, 1);
                auto shown_lone = model.int_var(0, 1);
                rel(model, shown_helper == paired_helper);
                rel(model, shown_lone == lone_helper);
                assign(model, {paired, paired_helper}, INT_VAR_NONE(), INT_ASSIGN_MAX());
                assign(model, lone_helper, INT_ASSIGN_MAX());
                // Read after the expected exception, which the analyzer does not model
                // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
                const auto count = model.operation_count();
                const auto revision = Inspector::revision(model);
                // NOLINTEND(clang-analyzer-deadcode.DeadStores)
                try {
                    order(model, start + 1, 2, later, 2, decision);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    order(model, start, -1, later, 2, decision);
                    return false;
                } catch (const Int::OutOfLimits&) {
                    // Expected
                }
                try {
                    assign(model, std::vector<Gecode::Model::IntExpr>{chosen[0] + 1}, INT_VAR_MIN_MIN(),
                           INT_ASSIGN_MIN());
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                if (model.operation_count() != count || Inspector::revision(model) != revision)
                    return false;
                Gecode::Model copied(model);
                auto compiled = copied.compile(level);
                auto root = compiled.root();
                if (root->status() != SS_BRANCH || !*after || *before || !root->var(decision).assigned() ||
                    root->var(decision).val() != 0)
                    return false;
                std::unique_ptr<ModelSpace> clone(root->clone());
                DFS<ModelSpace> search(root.get());
                std::unique_ptr<ModelSpace> solution(search.next());
                if (!solution || solution->status() != SS_SOLVED || !solution->var(chosen[0]).assigned() ||
                    !solution->var(chosen[1]).assigned() || !solution->var(final).assigned() ||
                    solution->var(chosen[0]).val() != 0 || solution->var(chosen[1]).val() != 0 ||
                    solution->var(final).val() != 0 ||
                    solution->values({paired, shown_helper, shown_lone}) != std::vector<int>({1, 1, 1}) ||
                    clone->status() != SS_BRANCH)
                    return false;
                const auto groups = compiled.variable_groups();
                if (groups.empty())
                    return false;
                try {
                    (void)solution->int_values(groups.front());
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
            }
            return true;
        }
    } native_order_assign;

    class ReadbackArgumentShapes : public Test::Base {
    public:
        ReadbackArgumentShapes() : Test::Base("Model::Runtime::Readback::ArgumentShapes") {}
        bool
        run() override {
            Gecode::Model model;
            auto values = model.int_vars(4, 0, 9);
            auto grid = model.matrix(values, 2, 2);
            auto flags = model.bool_vars(4);
            auto board = model.matrix(flags, 2, 2);
            for (int i = 0; i < 4; i++) {
                rel(model, values[static_cast<std::size_t>(i)] == i + 1);
                rel(model, flags[static_cast<std::size_t>(i)], IRT_EQ, i % 2);
            }
#ifdef GECODE_HAS_SET_VARS
            auto sets = model.set_vars(2, IntSet::empty, IntSet(1, 4));
            rel(model, sets[0] == IntSet(1, 1));
            rel(model, sets[1] == IntSet(2, 4));
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            auto reals = model.float_vars(2, 0.0, 4.0);
            rel(model, reals[0] == 1.0);
            rel(model, reals[1] == 3.0);
#endif
            restart_relax(model, values);
            const auto solution = model.compile(ModelCompileLevel::Direct).root();
            if (solution->status() != SS_SOLVED)
                return false;
            using Ints = std::vector<int>;
            using Bools = std::vector<unsigned char>;
            if (solution->values(values) != Ints({1, 2, 3, 4}) || solution->values(grid.row(1)) != Ints({3, 4}) ||
                solution->values(grid.column(0)) != Ints({1, 3}) ||
                solution->values(grid.slice(1, 2, 0, 2)) != Ints({2, 4}) ||
                solution->values({values[3], values[0], values[3]}) != Ints({4, 1, 4}) ||
                solution->values(flags) != Bools({0, 1, 0, 1}) || solution->values(board.row(0)) != Bools({0, 1}) ||
                solution->values(board.column(1)) != Bools({1, 1}) ||
                solution->values({flags[1], flags[0], flags[1]}) != Bools({1, 0, 1}))
                return false;
#ifdef GECODE_HAS_SET_VARS
            const std::vector<IntSet> set_array = solution->values(sets);
            const std::vector<IntSet> set_list = solution->values({sets[1], sets[0], sets[1]});
            if (set_array.size() != 2U || set_array[0].min() != 1 || set_array[1].size() != 3U ||
                set_list.size() != 3U || set_list[0].min() != 2 || set_list[1].max() != 1 || set_list[2].max() != 4)
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            const std::vector<FloatVal> real_array = solution->values(reals);
            const std::vector<FloatVal> real_list = solution->values({reals[1], reals[1], reals[0]});
            return real_array.size() == 2U && real_array[0] == FloatVal(1.0) && real_array[1] == FloatVal(3.0) &&
                   real_list.size() == 3U && real_list[0] == FloatVal(3.0) && real_list[1] == FloatVal(3.0) &&
                   real_list[2] == FloatVal(1.0);
#else
            return true;
#endif
        }
    } readback_argument_shapes;

    /// ModelSpace::var resolves arrays of retained handles in order.
    class RetainedVarArrays : public Test::Base {
    public:
        RetainedVarArrays() : Test::Base("Model::Runtime::Readback::RetainedVarArrays") {}
        /// Whether \a actual holds the variables of \a expected in \a space.
        template <class Args, class Ref>
        static bool
        resolves(const ModelSpace& space, const Args& actual, std::initializer_list<Ref> expected) {
            if (actual.size() != static_cast<int>(expected.size()))
                return false;
            int i = 0;
            for (Ref handle : expected)
                if (actual[i++].varimp() != space.var(handle).varimp())
                    return false;
            return true;
        }
        /// Whether \a action throws ModelInvalidHandle with \a message.
        template <class Action>
        static bool
        rejects(Action action, const std::string& message) {
            try {
                action();
            } catch (const ModelInvalidHandle& error) {
                return error.what() == message;
            }
            return false;
        }
        /**
         * Check the array forms of one family on \a x, its 2x2 matrix \a m,
         * the handle \a kept that only \a child retains, and \a foreign.
         */
        template <class Refs, class Matrix, class Ref>
        static bool
        family(const Gecode::Model& source, Gecode::Model& child, const Refs& x, const Matrix& m, Ref kept, Ref foreign,
               const std::string& noun) {
            const auto root = source.compile(ModelCompileLevel::Direct).root();
            const auto kept_root = child.compile(ModelCompileLevel::Direct).root();
            return resolves(*root, root->var(x), {x[0], x[1], x[2], x[3]}) &&
                   resolves(*root, root->var({x[3], x[0], x[3]}), {x[3], x[0], x[3]}) &&
                   resolves(*root, root->var(m.column(1)), {x[1], x[3]}) &&
                   resolves(*kept_root, kept_root->var({x[2], kept}), {x[2], kept}) &&
                   rejects([&] { (void)root->var({x[0], foreign}); },
                           "ModelSpace::var: " + noun + " handle is not from this model at selected position 1") &&
                   rejects([&] { (void)root->var({x[0], x[1], kept}); },
                           "ModelSpace::var: " + noun + " handle is not retained at selected position 2");
        }
        bool
        run() override {
            Gecode::Model source;
            Gecode::Model foreign;
            auto ints = source.int_vars(4, 0, 9);
            auto int_aux = source.int_aux(0, 9);
            auto bools = source.bool_vars(4);
            auto bool_aux = source.bool_aux();
            rel(source, int_aux == ints[0]);
            rel(source, bool_aux, IRT_EQ, bools[0]);
#ifdef GECODE_HAS_SET_VARS
            auto sets = source.set_vars(4, IntSet::empty, IntSet(1, 4));
            auto set_aux = source.set_aux(IntSet::empty, IntSet(1, 4));
            rel(source, set_aux, SRT_EQ, sets[0]);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            auto floats = source.float_vars(4, 0.0, 4.0);
            auto float_aux = source.float_aux(0.0, 4.0);
            rel(source, float_aux, FRT_EQ, floats[0]);
#endif
            Gecode::Model child(source);
            if (!family(source, child, ints, source.matrix(ints, 2, 2), child.keep(int_aux), foreign.int_var(0, 0),
                        "integer") ||
                !family(source, child, bools, source.matrix(bools, 2, 2), child.keep(bool_aux), foreign.bool_var(),
                        "Boolean"))
                return false;
#ifdef GECODE_HAS_SET_VARS
            if (!family(source, child, sets, source.matrix(sets, 2, 2), child.keep(set_aux),
                        foreign.set_var(IntSet::empty, IntSet(1, 1)), "set"))
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            if (!family(source, child, floats, source.matrix(floats, 2, 2), child.keep(float_aux),
                        foreign.float_var(0.0, 1.0), "float"))
                return false;
#endif
            return true;
        }
    } retained_var_arrays;
#ifdef GECODE_HAS_FLOAT_VARS

    class CompletionRoots : public Test::Base {
    public:
        CompletionRoots() : Base("Model::Runtime::Completion::ConcurrentRoots") {}
        bool
        run() override {
            Gecode::Model model;
            auto hidden = model.float_var(0.0, 1.0);
            flatzinc_completion_branch(model, {hidden}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
            auto compiled = model.compile(ModelCompileLevel::Direct);
            const auto solve = [&compiled, hidden](unsigned int slice) {
                Search::NodeStop stop(slice);
                Search::Options options;
                options.clone = false;
                options.stop = &stop;
                DFS<ModelSpace> engine(compiled.root().release(), options);
                unsigned int interruptions = 0;
                for (unsigned int i = 0; i < 64; i++) {
                    if (std::unique_ptr<ModelSpace> s{engine.next()})
                        return interruptions > 0 && !s->var(hidden).assigned() && engine.statistics().node > 2;
                    if (engine.end_reason() != Search::EndReason::Limit)
                        return false;
                    interruptions++;
                    // A stopped check restarts, so it needs a growing budget.
                    stop.limit(2 * stop.limit());
                }
                return false;
            };
            auto first = std::async(std::launch::async, solve, 3);
            auto second = std::async(std::launch::async, solve, 7);
            return first.get() && second.get();
        }
    } completion_roots;

    class CompletionPrune : public Test::Base {
    public:
        CompletionPrune() : Base("Model::Runtime::Completion::PrunePosting") {}
        bool
        run() override {
            Gecode::Model model;
            auto cost = model.int_var(0, 3), extra = model.int_var(0, 2);
            auto hidden = model.float_var(0.0, 1.0);
            branch(model, {cost}, INT_VAR_NONE(), INT_VAL_MAX());
            flatzinc_completion_branch(model, {hidden}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
            ModelDependencies dependencies;
            dependencies.integers = {cost, extra};
            custom_objective(
                model, dependencies,
                [](ModelObjectivePruneContext& candidate, const ModelObjectiveReadContext& incumbent) {
                    // Only pruning branches on the otherwise unbranched dependency.
                    Space& home = candidate.home();
                    rel(home, candidate.int_var(0), IRT_LT, incumbent.int_var(0).val());
                    branch(home, candidate.int_var(1), INT_VAL_MIN());
                },
                [](const ModelObjectiveReadContext& candidate, const ModelObjectiveReadContext& incumbent) {
                    const int left = candidate.int_var(0).val();
                    const int right = incumbent.int_var(0).val();
                    if (left < right)
                        return SpaceComparison::Better;
                    if (right < left)
                        return SpaceComparison::Worse;
                    return SpaceComparison::Equivalent;
                });
            auto compiled = model.compile(ModelCompileLevel::Direct);
            auto root = compiled.root();
            BAB<ModelSpace> search(root.get());
            std::vector<int> costs;
            while (std::unique_ptr<ModelSpace> s{search.next()}) {
                if (!costs.empty() && !s->var(extra).assigned())
                    return false;
                costs.push_back(s->var(cost).val());
            }
            return costs == std::vector<int>({3, 2, 1, 0});
        }
    } completion_prune;
#endif

    class DirectAffineOptimization : public Space {
        IntVarArray variables;
        IntVar objective;
        Sense sense;

    public:
        explicit DirectAffineOptimization(Sense sense0)
            : variables(*this, 2, 0, 6), objective(*this, 3, 21), sense(sense0) {
            linear(*this, IntArgs({2, 1, -1}), IntVarArgs({variables[0], variables[1], objective}), IRT_EQ, -3);
            linear(*this, variables, IRT_GQ, 5);
            branch(*this, variables, INT_VAR_NONE(), INT_VAL_MIN());
        }
        DirectAffineOptimization(DirectAffineOptimization& space) : Space(space), sense(space.sense) {
            variables.update(*this, space.variables);
            objective.update(*this, space.objective);
        }
        Space*
        copy() override {
            return new DirectAffineOptimization(*this);
        }
        void
        constrain(const Space& best0) override {
            const DirectAffineOptimization& best = down_cast<const DirectAffineOptimization&>(best0);
            rel(*this, objective, sense == Sense::Minimize ? IRT_LT : IRT_GR, best.objective.val());
        }
        SpaceComparison
        compare(const Space& other) const override {
            const int best = down_cast<const DirectAffineOptimization&>(other).objective.val();
            if (objective.val() == best)
                return SpaceComparison::Equivalent;
            const bool smaller = objective.val() < best;
            return smaller == (sense == Sense::Minimize) ? SpaceComparison::Better : SpaceComparison::Worse;
        }
        int
        value() const {
            return objective.val();
        }
    };

    struct OptimizationResult {
        int value;
        Search::Statistics statistics;
    };

    OptimizationResult
    solve_direct_objective(Sense sense) {
        DirectAffineOptimization* root = new DirectAffineOptimization(sense);
        BAB<DirectAffineOptimization> search(root);
        delete root;
        int value = 0;
        while (DirectAffineOptimization* solution = search.next()) {
            value = solution->value();
            delete solution;
        }
        return {value, search.statistics()};
    }

    OptimizationResult
    solve_model_objective(const CompiledModel& compiled) {
        std::unique_ptr<ModelSpace> root = compiled.root();
        BAB<ModelSpace> search(root.get());
        root.reset();
        int value = 0;
        while (ModelSpace* solution = search.next()) {
            value = solution->objective_value();
            delete solution;
        }
        return {value, search.statistics()};
    }

    Gecode::Model
    affine_optimization_model(Sense sense) {
        Gecode::Model model;
        Gecode::Model::IntRefArray variables = model.int_vars(2, 0, 6);
        rel(model, variables[0] + variables[1] >= 5);
        if (sense == Sense::Minimize)
            minimize(model, 2 * variables[0] + variables[1] + 3);
        else
            maximize(model, 2 * variables[0] + variables[1] + 3);
        branch(model, variables, INT_VAR_NONE(), INT_VAL_MIN());
        return model;
    }

    /// Compilation keeps the extrema and flow payloads.
    class PayloadInspection : public Test::Base {
    public:
        PayloadInspection() : Test::Base("Model::Runtime::Inspection::Payloads") {}
        bool
        run() override {
            Gecode::Model model;
            auto values = model.int_vars(2, 0, 1);
            auto presence = model.bool_var(1, 1);
            auto index = model.int_var(0, 1);
            argmin(model, std::vector<Gecode::Model::OptionalIntExpr>{{values[0], presence}, {values[1], presence}}, 0,
                   index);
            auto flow = model.int_vars(1, 0, 1);
            network_flow(model, IntArgs({1}), IntArgs({2}), IntArgs({1, -1}), flow);
            CompiledModel populated = model.compile();
            const auto extrema = Compiled::Extrema::records(populated);
            const auto flows = Compiled::Flow::records(populated);
            return !(extrema.size() != 1 || flows.size() != 1 ||
                     Compiled::Extrema::variables(populated, 0).size() != 2 ||
                     Compiled::Extrema::presences(populated, 0).size() != 2 ||
                     Compiled::Extrema::variables(populated, 0)[0] != 0 ||
                     Compiled::Extrema::variables(populated, 0)[1] != 1 ||
                     Compiled::Extrema::presences(populated, 0)[0] != 0 ||
                     Compiled::Extrema::presences(populated, 0)[1] != 0 ||
                     Compiled::Flow::from(populated, 0).size() != 1 || Compiled::Flow::from(populated, 0)[0] != 1 ||
                     Compiled::Flow::to(populated, 0)[0] != 2 || Compiled::Flow::variables(populated, 0)[0] != 3 ||
                     Compiled::Flow::balances(populated, 0)[0] != 1 || Compiled::Flow::balances(populated, 0)[1] != -1);
        }
    } payload_inspection;

    /// Record views refer to the store's records instead of copying them.
    /// The views are the public contract and the store is their only oracle.
    class RecordAccessors : public Test::Base {
        /// Post one operation of every inspected record family and one linear.
        static void
        post_families(Gecode::Model& m) {
            const auto x = m.int_vars(4, 0, 3);
            const auto w = m.int_vars(2, 1, 2);
            const auto y = m.int_vars(3, -20, 20);
            TupleSet tuples(2);
            tuples.add(IntArgs({0, 1})).add(IntArgs({1, 0})).finalize();
            extensional(m, {x[0], x[1]}, tuples);
            element(m, IntArgs({0, 1, 2}), x[0], x[1]);
            element(m, IntArgs({0, 1, 2, 3}), x[0], 0, 2, x[1], 0, 2, x[2]);
            mult(m, x[0], x[1], y[0]);
            gcd(m, x[0], x[1], x[2]);
            argmin(m, {x[0], x[1], x[2]}, 0, x[3]);
            DFA::Transition transitions[] = {{0, 1, 1}, {1, 2, 0}, {-1, 0, 0}};
            int finals[] = {1, -1};
            extensional(m, {w[0], w[1]}, DFA(0, transitions, finals));
            cost_regular(m, {w[0], w[1]}, 2, 2, IntArgs({1, 2, 2, 1}), 1, IntSet({2}), IntArgs({1, 3, 2, 4}), y[1]);
            network_flow(m, IntArgs({1}), IntArgs({2}), IntArgs({1, -1}), {x[3]});
            inter_distance(m, {x[0], x[1], x[2]}, 1);
            linear(m, IntArgs({1, 2}), std::vector<IntRef>{x[0], x[1]}, IRT_LQ, 5);
        }
        /**
         * Return the address of the record that context view element \a x
         * reads, or null unless its record index is \a index.
         */
        template <class Record>
        static const void*
        element_address(const ModelPassRecord<Record>& x, std::size_t index) {
            return x.index == index ? Inspector::record_address(x.record) : nullptr;
        }
        /**
         * Whether \a view holds one accessor per record of the non-empty pool
         * \a records, each reading that record by position and by iteration,
         * and rejects the position past its end.
         */
        template <class View, class Records>
        static bool
        refers_to(const View& view, const Records& records) {
            if (view.empty() || view.size() != records.size())
                return false;
            std::size_t i = 0;
            for (const auto& record : view) {
                if (element_address(record, i) != &records[i] || element_address(view[i], i) != &records[i])
                    return false;
                ++i;
            }
            if (i != view.size())
                return false;
            try {
                (void)view[view.size()];
                return false;
            } catch (const ModelOutOfRange&) {
                // Expected
            }
            return true;
        }
        /// Whether the views of \a context refer to the records of \a store.
        static bool
        views_refer_to(const ModelPassContext& context, const ModelDetail::Store& store) {
            return refers_to(ModelTable::records(context), store.lookups->tables) &&
                   refers_to(ModelElement::records(context), store.lookups->elements) &&
                   refers_to(ModelElement::records2d(context), store.lookups->elements2d) &&
                   refers_to(ModelIntArithmetic::records(context), store.core->int_arithmetic) &&
                   refers_to(ModelIntFactor::records(context), store.core->int_factors) &&
                   refers_to(ModelExtrema::records(context), store.globals->extrema.records) &&
                   refers_to(ModelAutomaton::records(context), store.automata->records) &&
                   refers_to(ModelAutomaton::cost_records(context), store.automata->cost_regular_records) &&
                   refers_to(ModelFlow::records(context), store.graphs->flows.records) &&
                   refers_to(ModelDistance::records(context), store.globals->distances.records);
        }
        /// Whether the terms of every linear of \a context are its store terms.
        static bool
        terms_refer_to_store(const ModelPassContext& context) {
            const auto& terms = Inspector::pass_store(context).linear_terms;
            const auto linears = ModelSupport::int_linears(context);
            if (linears.size() != 1 || linears[0].terms.size() != 2)
                return false;
            for (const auto& row : linears) {
                const auto* first =
                    static_cast<const ModelDetail::LinearTerm*>(Inspector::record_address(row.terms[0]));
                if (first < terms.data() || first + row.terms.size() > terms.data() + terms.size())
                    return false;
                std::size_t k = 0;
                for (const auto& term : row.terms)
                    if (Inspector::record_address(term) != first + k++)
                        return false;
            }
            return true;
        }
        /// Whether arithmetic operands past the arity are rejected.
        static bool
        rejects_operand_past_arity(const ModelIntArithmeticRecord& r) {
            const unsigned int arity = model_int_arithmetic_arity(r.opcode());
            try {
                (void)r.operand(arity);
                return false;
            } catch (const ModelOutOfRange&) {
                // Expected
            }
            try {
                (void)r.constant(arity);
                return false;
            } catch (const ModelOutOfRange&) {
                // Expected
            }
            return true;
        }

    public:
        RecordAccessors() : Test::Base("Model::Runtime::Inspection::RecordAccessors") {}
        bool
        run() override {
            Gecode::Model m;
            post_families(m);
            ModelCompileOptions options(ModelCompileLevel::Direct);
            bool context_views = false, context_terms = false;
            model_add_pass(options, "test/record-accessors", ModelPassPlacement::before("network-flow-legalization"),
                           [&](ModelPassContext& context) {
                               const auto& store = Inspector::pass_store(context);
                               context_views = views_refer_to(context, store);
                               context_terms = terms_refer_to_store(context);
                           });
            const CompiledModel compiled = m.compile(options);
            return check(context_views, "context views copy the records") &&
                   check(context_terms, "linear terms copy the store terms") &&
                   check(rejects_operand_past_arity(Compiled::IntArithmetic::records(compiled)[0]),
                         "operand past the arity accepted");
        }
    } record_accessors;

    class NativeAutoTableRetainedLocals : public Space {
    public:
        IntVarArray integers;
        BoolVarArray booleans;
        NativeAutoTableRetainedLocals() : integers(*this, 3), booleans(*this, 3, 0, 1) {
            integers[0] = IntVar(*this, 0, 1);
            integers[1] = IntVar(*this, 0, 1);
            integers[2] = IntVar(*this, 0, 2);
            linear(*this, IntArgs({1, 1, -1}), integers, IRT_EQ, 0);
            rel(*this, integers[2], IRT_EQ, 1);
            rel(*this, booleans[0], BOT_XOR, booleans[1], booleans[2]);
            rel(*this, booleans[2], IRT_EQ, 1);
            rel(*this, BOT_OR, BoolVarArgs({booleans[0], booleans[2]}), 1);
            branch(*this, integers, INT_VAR_NONE(), INT_VAL_MIN());
            branch(*this, booleans, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        }
        NativeAutoTableRetainedLocals(NativeAutoTableRetainedLocals& s) : Space(s) {
            integers.update(*this, s.integers);
            booleans.update(*this, s.booleans);
        }
        Space*
        copy() override {
            return new NativeAutoTableRetainedLocals(*this);
        }
    };

    class AutoTableRetainedLocals : public Test::Base {
        using Solution = std::array<int, 6>;

    public:
        AutoTableRetainedLocals() : Test::Base("Model::Runtime::Roots::AutoTableRetainedLocals") {}
        bool
        run() override {
            std::unique_ptr<NativeAutoTableRetainedLocals> native = std::make_unique<NativeAutoTableRetainedLocals>();
            DFS<NativeAutoTableRetainedLocals> native_search(native.get());
            std::vector<Solution> expected;
            while (std::unique_ptr<NativeAutoTableRetainedLocals> solution{native_search.next()}) {
                for (int i = 0; i < 3; i++)
                    if (!solution->integers[i].assigned() || !solution->booleans[i].assigned())
                        return false;
                expected.push_back({solution->integers[0].val(), solution->integers[1].val(),
                                    solution->integers[2].val(), solution->booleans[0].val(),
                                    solution->booleans[1].val(), solution->booleans[2].val()});
            }
            std::ranges::sort(expected);
            if (expected !=
                std::vector<Solution>{{0, 1, 1, 0, 1, 1}, {0, 1, 1, 1, 0, 1}, {1, 0, 1, 0, 1, 1}, {1, 0, 1, 1, 0, 1}})
                return false;

            bool correct = true;
            for (bool kept : {false, true}) {
                Gecode::Model model;
                auto x = model.int_vars(2, 0, 1);
                IntRef z = kept ? model.keep(model.int_aux(0, 2)) : model.int_var(0, 2);
                linear(model, IntArgs({1, 1, -1}), std::vector<IntRef>{x[0], x[1], z}, IRT_EQ, 0);
                rel(model, z == 1);
                auto bits = model.bool_vars(2);
                BoolRef parity = kept ? model.keep(model.bool_aux()) : model.bool_var();
                rel(model, bits[0], BOT_XOR, bits[1], parity);
                rel(model, parity, IRT_EQ, 1);
                // The implied clause closes a cycle, so the component still gets a table.
                rel(model, bits[0] || parity);
                output(model, x);
                output(model, bits);
                branch(model, {x[0], x[1], z}, INT_VAR_NONE(), INT_VAL_MIN());
                branch(model, {bits[0], bits[1], parity}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                auto solutions = [&](const CompiledModel& compiled) {
                    std::vector<Solution> result;
                    auto root = compiled.root();
                    DFS<ModelSpace> search(root.get());
                    while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                        if (!solution->var(z).assigned() || !solution->var(parity).assigned() ||
                            !solution->var(x[0]).assigned() || !solution->var(x[1]).assigned() ||
                            !solution->var(bits[0]).assigned() || !solution->var(bits[1]).assigned()) {
                            olog << "unassigned retained local: kept=" << kept
                                 << " integer=" << solution->var(z).assigned()
                                 << " Boolean=" << solution->var(parity).assigned() << '\n';
                            correct = false;
                            continue;
                        }
                        result.push_back({solution->var(x[0]).val(), solution->var(x[1]).val(), solution->var(z).val(),
                                          solution->var(bits[0]).val(), solution->var(bits[1]).val(),
                                          solution->var(parity).val()});
                    }
                    std::ranges::sort(result);
                    return result;
                };
                const auto direct = solutions(model.compile(ModelCompileLevel::Direct));
                if (direct != expected)
                    return false;
                for (bool copied : {false, true}) {
                    Gecode::Model copy = model;
                    const Gecode::Model& source = copied ? copy : model;
                    for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                                       ModelCompileLevel::Full}) {
                        const auto compiled = source.compile(level);
                        // The auto-table count is compile telemetry with no public report field.
                        if (level == ModelCompileLevel::Full && (Compiled::Table::records(compiled).size() != 2 ||
                                                                 ::diagnostics(compiled).auto_tables != 2))
                            return false;
                        for (int root = 0; root < 2; root++)
                            if (solutions(compiled) != direct) {
                                olog << "retained multiset mismatch: kept=" << kept << " copied=" << copied
                                     << " level=" << static_cast<int>(level) << " root=" << root << '\n';
                                correct = false;
                            }
                    }
                }
            }
            return correct;
        }
    } auto_table_retained_locals;

    class AutoTableRetainedGroups : public Test::Base {
    public:
        AutoTableRetainedGroups() : Test::Base("Model::Runtime::Roots::AutoTableRetainedGroups") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(2, 0, 1);
            auto z = model.int_var(0, 2);
            linear(model, IntArgs({1, 1, -1}), std::vector<IntRef>{x[0], x[1], z}, IRT_EQ, 0);
            rel(model, z == 1);
            auto bits = model.bool_vars(2);
            auto parity = model.bool_var();
            rel(model, bits[0], BOT_XOR, bits[1], parity);
            rel(model, parity, IRT_EQ, 1);
            output(model, x);
            output(model, bits);
            variable_group(model, "retained integer", {std::vector<IntRef>{z}});
            variable_group(model, "retained Boolean", {{}, std::vector<BoolRef>{parity}});
#ifdef GECODE_HAS_SET_VARS
            auto set = model.set_var(IntSet(1, 1), IntSet(1, 1));
            ModelDependencies set_group;
            set_group.sets = std::vector<SetRef>{set};
            variable_group(model, "retained set", set_group);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            auto floating = model.float_var(1.0, 1.0);
            ModelDependencies float_group;
            float_group.floats = std::vector<FloatRef>{floating};
            variable_group(model, "retained float", float_group);
#endif
            branch(model, {x[0], x[1], z}, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, {bits[0], bits[1], parity}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            for (bool enabled : {false, true}) {
                ModelCompileOptions options;
                options.level = ModelCompileLevel::Full;
                if (!enabled)
                    options.disable_passes = {"auto-table"};
                const auto compiled = model.compile(options);
                std::vector<ModelVariableGroup> branch_groups;
                for (const auto& group : compiled.variable_groups())
                    if (group.type == ModelVariableType::Integer || group.type == ModelVariableType::Boolean)
                        branch_groups.push_back(group);
                for (bool configured : {false, true}) {
                    auto root = configured ? compiled.root(ModelBranchPlan(branch_groups, INT_VAR_NONE(), INT_VAL_MAX(),
                                                                           BOOL_VAR_NONE(), BOOL_VAL_MAX()))
                                           : compiled.root();
                    if (root->status() == SS_FAILED || !root->var(z).assigned() || root->var(z).val() != 1 ||
                        !root->var(parity).assigned() || root->var(parity).val() != 1
#ifdef GECODE_HAS_SET_VARS
                        || !root->var(set).assigned()
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                        || !root->var(floating).assigned()
#endif
                    )
                        return false;
                    Search::Options search_options;
                    search_options.clone = false;
                    DFS<ModelSpace> search(root.release(), search_options);
                    std::set<std::array<int, 4>> solutions;
                    while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                        if (solution->var(z).val() != 1 || solution->var(parity).val() != 1)
                            return false;
                        solutions.insert({solution->var(x[0]).val(), solution->var(x[1]).val(),
                                          solution->var(bits[0]).val(), solution->var(bits[1]).val()});
                    }
                    const std::set<std::array<int, 4>> expected{{0, 1, 0, 1}, {0, 1, 1, 0}, {1, 0, 0, 1}, {1, 0, 1, 0}};
                    if (solutions != expected)
                        return false;
                }
            }
            return true;
        }
    } auto_table_retained_groups;

    using ConfiguredSolution = std::array<int, 4>;

    /// The explicitly declared variable groups of \a compiled
    std::vector<ModelVariableGroup>
    explicit_groups(const CompiledModel& compiled) {
        std::vector<ModelVariableGroup> result;
        for (const ModelVariableGroup& group : compiled.variable_groups())
            if (group.source == ModelVariableGroupSource::Explicit)
                result.push_back(group);
        return result;
    }

    ModelBranchPlan
    branch_plan(std::vector<ModelVariableGroup> groups, IntVarBranch integers = INT_VAR_NONE(),
                IntValBranch integer_values = INT_VAL_MIN(), BoolVarBranch booleans = BOOL_VAR_NONE(),
                BoolValBranch boolean_values = BOOL_VAL_MIN()) {
        return ModelBranchPlan(std::move(groups), std::move(integers), std::move(integer_values), std::move(booleans),
                               std::move(boolean_values));
    }

    std::set<ConfiguredSolution>
    configured_solutions(std::unique_ptr<ModelSpace> root, const Gecode::Model::IntRefArray& integers,
                         const Gecode::Model::BoolRefArray& booleans,
                         const Search::Options& options = Search::Options()) {
        // Without cloning the search adopts the root.
        DFS<ModelSpace> search(options.clone ? root.get() : root.release(), options);
        std::set<ConfiguredSolution> result;
        while (ModelSpace* solution = search.next()) {
            result.insert({solution->var(integers[0]).val(), solution->var(integers[1]).val(),
                           solution->var(booleans[0]).val(), solution->var(booleans[1]).val()});
            delete solution;
        }
        return result;
    }

    int
    best_objective(std::unique_ptr<ModelSpace> root) {
        BAB<ModelSpace> search(root.get());
        root.reset();
        int result = 0;
        while (ModelSpace* solution = search.next()) {
            result = solution->objective_value();
            delete solution;
        }
        return result;
    }

    /// A model with an integer and a Boolean variable group, both branched on,
    /// and its O0 compilation
    struct ConfiguredRootsModel {
        Gecode::Model model;
        Gecode::Model::IntRefArray integers;
        Gecode::Model::BoolRefArray booleans;
        CompiledModel compiled;
    };

    ConfiguredRootsModel
    configured_roots_model() {
        Gecode::Model model;
        auto integers = model.int_vars(2, 0, 2);
        auto booleans = model.bool_vars(2);
        rel(model, integers[0] != integers[1]);
        clause(model, BOT_OR, {booleans[0], booleans[1]}, {}, 1);
        variable_group(model, "integers", {std::vector<IntRef>(integers.begin(), integers.end())});
        variable_group(model, "booleans", {{}, std::vector<BoolRef>(booleans.begin(), booleans.end())});
        branch(model, integers, INT_VAR_NONE(), INT_VAL_MIN());
        branch(model, booleans, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
        return {std::move(model), integers, booleans, std::move(compiled)};
    }

    /// Whether the first commit on \a root assigns \a first and not \a second
    template <class First, class Second>
    bool
    commits_first_group(std::unique_ptr<ModelSpace> root, First first, Second second) {
        if (root->status() != SS_BRANCH)
            return false;
        const Choice* choice = root->choice();
        std::unique_ptr<ModelSpace> committed(root->clone());
        committed->commit(*choice, 0);
        delete choice;
        if (committed->status() == SS_FAILED)
            return false;
        return committed->var(first).assigned() && !committed->var(second).assigned();
    }

    /// Configured roots follow the group order and selectors of their plan
    class ConfiguredRootsOrder : public Test::Base {
    public:
        ConfiguredRootsOrder() : Test::Base("Model::Runtime::Roots::Configured::Order") {}
        bool
        run() override {
            auto [model, integers, booleans, compiled] = configured_roots_model();
            std::vector<ModelVariableGroup> groups = explicit_groups(compiled);
            if (groups.size() != 2)
                return false;
            const ModelBranchPlan forward =
                branch_plan(groups, INT_VAR_SIZE_MIN(), INT_VAL_MIN(), BOOL_VAR_DEGREE_MAX(), BOOL_VAL_MIN());
            std::ranges::reverse(groups);
            const ModelBranchPlan reverse =
                branch_plan(groups, INT_VAR_MAX_MIN(), INT_VAL_MAX(), BOOL_VAR_NONE(), BOOL_VAL_MAX());
            std::unique_ptr<ModelSpace> forward_root = compiled.root(forward);
            std::unique_ptr<ModelSpace> reverse_root = compiled.root(reverse);
            const BranchSignal forward_signal = branch_signal(*forward_root);
            const BranchSignal reverse_signal = branch_signal(*reverse_root);
            const std::set<ConfiguredSolution> forward_solutions =
                configured_solutions(compiled.root(forward), integers, booleans);
            const std::set<ConfiguredSolution> reverse_solutions =
                configured_solutions(compiled.root(reverse), integers, booleans);
            if (forward_signal.value == reverse_signal.value || forward_solutions.empty() ||
                forward_solutions != reverse_solutions)
                return false;

            const ModelBranchPlan ints_first =
                branch_plan(explicit_groups(compiled), INT_VAR_NONE(), INT_VAL_MIN(), BOOL_VAR_NONE(), BOOL_VAL_MIN());
            std::vector<ModelVariableGroup> reversed_groups = explicit_groups(compiled);
            std::ranges::reverse(reversed_groups);
            const ModelBranchPlan bools_first =
                branch_plan(reversed_groups, INT_VAR_NONE(), INT_VAL_MIN(), BOOL_VAR_NONE(), BOOL_VAL_MIN());
            if (!commits_first_group(compiled.root(ints_first), integers[0], booleans[0]) ||
                !commits_first_group(compiled.root(bools_first), booleans[0], integers[0]))
                return false;

            Gecode::Model objective_model = model;
            minimize(objective_model, 2 * integers[0] + integers[1]);
            CompiledModel objective = objective_model.compile(ModelCompileLevel::Direct);
            std::vector<ModelVariableGroup> objective_groups = explicit_groups(objective);
            const ModelBranchPlan objective_min =
                branch_plan(objective_groups, INT_VAR_SIZE_MIN(), INT_VAL_MIN(), BOOL_VAR_NONE(), BOOL_VAL_MIN());
            std::ranges::reverse(objective_groups);
            const ModelBranchPlan objective_max =
                branch_plan(objective_groups, INT_VAR_MAX_MIN(), INT_VAL_MAX(), BOOL_VAR_NONE(), BOOL_VAL_MAX());
            const int default_optimum = best_objective(objective.root());
            return check(best_objective(objective.root(objective_min)) == default_optimum &&
                             best_objective(objective.root(objective_max)) == default_optimum,
                         "objective branch plans reach the default optimum");
        }
    } configured_roots_order;

    /// Seeded configured roots branch alike, also on clones and under recomputation
    class ConfiguredRootsSeeds : public Test::Base {
    public:
        ConfiguredRootsSeeds() : Test::Base("Model::Runtime::Roots::Configured::Seeds") {}
        bool
        run() override {
            const auto [model, integers, booleans, compiled] = configured_roots_model();
            const ModelBranchPlan seeded = branch_plan(explicit_groups(compiled), INT_VAR_RND(Rnd(37)), INT_VAL_MIN(),
                                                       BOOL_VAR_RND(Rnd(41)), BOOL_VAL_MIN());
            std::unique_ptr<ModelSpace> seeded_first = compiled.root(seeded);
            std::unique_ptr<ModelSpace> seeded_second = compiled.root(seeded);
            std::unique_ptr<ModelSpace> seeded_clone(seeded_first->clone());
            if (!same_signal(branch_signal(*seeded_first), branch_signal(*seeded_second)) ||
                !same_signal(branch_signal(*seeded_second), branch_signal(*seeded_clone)))
                return false;
            std::vector<ModelVariableGroup> bool_first = explicit_groups(compiled);
            std::ranges::reverse(bool_first);
            const ModelBranchPlan seeded_bool =
                branch_plan(bool_first, INT_VAR_RND(Rnd(37)), INT_VAL_MIN(), BOOL_VAR_RND(Rnd(41)), BOOL_VAL_MIN());
            std::unique_ptr<ModelSpace> bool_seeded_first = compiled.root(seeded_bool);
            std::unique_ptr<ModelSpace> bool_seeded_second = compiled.root(seeded_bool);
            if (!same_signal(branch_signal(*bool_seeded_first), branch_signal(*bool_seeded_second)))
                return false;
            Search::Options recomputation;
            recomputation.clone = false;
            recomputation.threads = 1;
            recomputation.c_d = 64;
            recomputation.a_d = 64;
            std::unique_ptr<ModelSpace> clone_source = compiled.root(seeded);
            if (clone_source->status() != SS_BRANCH)
                return false;
            std::unique_ptr<ModelSpace> searched_clone(clone_source->clone());
            const std::set<ConfiguredSolution> recomputed_from_root =
                configured_solutions(compiled.root(seeded), integers, booleans, recomputation);
            const std::set<ConfiguredSolution> recomputed_from_clone =
                configured_solutions(std::move(searched_clone), integers, booleans, recomputation);
            if (recomputed_from_clone.empty() || recomputed_from_clone != recomputed_from_root)
                return false;
            const ModelBranchPlan tied(explicit_groups(compiled), tiebreak(INT_VAR_MAX_MIN(), INT_VAR_SIZE_MIN()),
                                       INT_VAL_MIN(), BOOL_VAR_NONE(), BOOL_VAL_MIN());
            return check(compiled.root(tied)->status() == SS_BRANCH, "a tie-breaking plan branches");
        }
    } configured_roots_seeds;

    /// Configured roots post callbacks once, and not on rejection
    class ConfiguredRootsCallbacks : public Test::Base {
    public:
        ConfiguredRootsCallbacks() : Test::Base("Model::Runtime::Roots::Configured::Callbacks") {}
        bool
        run() override {
            auto callback_posts = std::make_shared<unsigned int>(0);
            Gecode::Model partial_model;
            auto partial_variables = partial_model.int_vars(2, 0, 1);
            post(partial_model, "configured-root-propagator", {{partial_variables[0]}},
                 ModelPropagatorCallback([callback_posts](ModelPropagatorContext&) { ++*callback_posts; }));
            branch(partial_model, partial_variables, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel partial = partial_model.compile(ModelCompileLevel::Direct);
            ModelVariableGroup incomplete = partial.variable_groups().back();
            incomplete.variables.pop_back();
            try {
                (void)partial.root(branch_plan({incomplete}));
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (*callback_posts != 0 || partial.root()->status() == SS_FAILED || *callback_posts != 1)
                return false;

            auto configured_posts = std::make_shared<unsigned int>(0);
            Gecode::Model callback_model;
            IntRef searched = callback_model.int_var(0, 1);
            IntRef captured = callback_model.int_var(0, 1);
            IntRef uncovered = callback_model.int_var(0, 1);
            variable_group(callback_model, "searched", {{searched}});
            variable_group(callback_model, "uncovered", {{uncovered}});
            post(callback_model, "configured-root-valid", {{captured}},
                 ModelPropagatorCallback([captured, configured_posts](ModelPropagatorContext& context) {
                     ++*configured_posts;
                     rel(context.home(), context.var(captured), IRT_EQ, 1);
                 }));
            branch(callback_model, {searched}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel callback_compiled = callback_model.compile(ModelCompileLevel::Direct);
            std::vector<ModelVariableGroup> callback_groups = explicit_groups(callback_compiled);
            if (callback_groups.size() != 2)
                return false;
            callback_groups.resize(1);
            DFS<ModelSpace> callback_search(callback_compiled.root(branch_plan(callback_groups)).get());
            std::unique_ptr<ModelSpace> callback_solution(callback_search.next());
            if (!callback_solution || *configured_posts != 1 || !callback_solution->var(searched).assigned() ||
                !callback_solution->var(captured).assigned() || callback_solution->var(captured).val() != 1 ||
                callback_solution->var(uncovered).assigned())
                return false;

            auto brancher_posts = std::make_shared<unsigned int>(0);
            Gecode::Model custom_model;
            auto custom_variable = custom_model.int_var(0, 1);
            branch(custom_model, "configured-root-brancher", {{custom_variable}},
                   ModelBrancherCallback([brancher_posts](ModelBrancherContext&) { ++*brancher_posts; }));
            CompiledModel custom = custom_model.compile(ModelCompileLevel::Direct);
            try {
                (void)custom.root(branch_plan({}));
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            const bool posted_before = *brancher_posts != 0;
            return check(!posted_before && custom.root()->status() != SS_FAILED && *brancher_posts == 1,
                         "the default root posts the custom brancher once, after the rejected plan");
        }
    } configured_roots_callbacks;

    /// Generic lambdas post a propagator with post() and a brancher with branch()
    class GenericCallbacks : public Test::Base {
    public:
        GenericCallbacks() : Test::Base("Model::Runtime::Roots::GenericCallbacks") {}
        bool
        run() override {
            Gecode::Model model;
            IntRefArray x = model.int_vars(2, 0, 2);
            post(model, "less", {x},
                 [x](auto& context) { rel(context.home(), context.var(x[0]), IRT_LT, context.var(x[1])); });
            branch(model, "branch", {x},
                   [x](auto& context) { branch(context.home(), context.var(x), INT_VAR_NONE(), INT_VAL_MIN()); });
            std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Direct).root();
            DFS<ModelSpace> search(root.get());
            std::vector<std::pair<int, int>> found;
            while (std::unique_ptr<ModelSpace> solution{search.next()})
                found.emplace_back(solution->var(x[0]).val(), solution->var(x[1]).val());
            const std::vector<std::pair<int, int>> expected{{0, 1}, {0, 2}, {1, 2}};
            return check(found == expected, "the brancher enumerates the pairs the propagator allows");
        }
    } generic_callbacks;

    /// Configured roots reject invalid plans and leave the default root usable
    class ConfiguredRootsRejection : public Test::Base {
    public:
        ConfiguredRootsRejection() : Test::Base("Model::Runtime::Roots::Configured::Rejection") {}
        bool
        run() override {
            const CompiledModel compiled = configured_roots_model().compiled;
            ModelVariableGroup out_of_range = explicit_groups(compiled).front();
            out_of_range.variables.push_back(static_cast<std::uint32_t>(compiled.int_var_count()));
            try {
                (void)compiled.root(branch_plan({out_of_range}));
                return false;
            } catch (const ModelOutOfRange&) {
                // Expected
            }
            ModelVariableGroup unsupported = explicit_groups(compiled).front();
            unsupported.type = ModelVariableType::Float;
            try {
                (void)compiled.root(branch_plan({unsupported}));
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            try {
                (void)compiled.root(branch_plan(explicit_groups(compiled), INT_VAR_MERIT_MIN(nullptr)));
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (compiled.root()->status() == SS_FAILED)
                return false;

            try {
                static_cast<void>(CompiledModel().root(branch_plan({}))); // throws
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }

#ifdef GECODE_HAS_SET_VARS
            Gecode::Model set_model;
            SetRef set_variable = set_model.set_var(IntSet::empty, IntSet(0, 1));
            branch(set_model, std::vector<SetRef>{set_variable}, SET_VAR_NONE(), SET_VAL_MIN_INC());
            CompiledModel set_compiled = set_model.compile(ModelCompileLevel::Direct);
            try {
                (void)set_compiled.root(branch_plan({}));
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (set_compiled.root()->status() == SS_FAILED)
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            Gecode::Model float_model;
            FloatRef float_variable = float_model.float_var(0.0, 1.0);
            branch(float_model, std::vector<FloatRef>{float_variable}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
            CompiledModel float_compiled = float_model.compile(ModelCompileLevel::Direct);
            try {
                (void)float_compiled.root(branch_plan({}));
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (float_compiled.root()->status() == SS_FAILED)
                // NOLINTNEXTLINE(readability-simplify-boolean-expr): the checks above depend on the configuration
                return false;
#endif
            return true;
        }
    } configured_roots_rejection;

    /// A ModelSpace subclass that chooses when to lower its compiled model
    class LoweringSpace : public ModelSpace {
    public:
        LoweringSpace(const CompiledModel& compiled, ModelLowering lowering) : ModelSpace(compiled, lowering) {}
        // NOLINTNEXTLINE(modernize-use-equals-default): cloning constructor
        LoweringSpace(LoweringSpace& other) : ModelSpace(other) {}
        Gecode::Space*
        copy() override {
            return new LoweringSpace(*this);
        }
        /// Lower \a compiled with \a plan, then keep the retained variables
        void
        lower_retained(const CompiledModel& compiled, const ModelBranchPlan* plan) {
            lower(compiled, plan);
            finish_retention();
        }
    };

    /// Return a space of \a compiled lowered after construction with \a plan
    std::unique_ptr<ModelSpace>
    deferred_root(const CompiledModel& compiled, const ModelBranchPlan* plan) {
        auto root = std::make_unique<LoweringSpace>(compiled, ModelLowering::Deferred);
        root->lower_retained(compiled, plan);
        return root;
    }

    /// The node and failure counts of exhausting DFS from \a root
    std::pair<unsigned long int, unsigned long int>
    search_effort(std::unique_ptr<ModelSpace> root) {
        DFS<ModelSpace> search(root.get());
        root.reset();
        while (ModelSpace* solution = search.next())
            delete solution;
        const Search::Statistics statistics = search.statistics();
        return {statistics.node, statistics.fail};
    }

    /// A ModelScript that exposes the restart relaxation it selects
    class RelaxationView : public ModelScript {
    public:
        RelaxationView(const Gecode::Options& options, const CompiledModel& compiled)
            : ModelScript(options, compiled) {}
        using ModelSpace::restart_relaxation;
    };

    class RestartRelaxSelection : public Test::Base {
        /// Whether a restart spoke relaxing \a artifact, which selects only
        /// \a variable, leaves it unassigned and the episode complete.
        static bool
        remains_unfixed(const CompiledModel& artifact, IntRef variable) {
            Gecode::Options options("ModelRestartRelaxDuplicates");
            options.relax(0.000000001);
            options.seed(7);
            ModelScript incumbent(options, artifact);
            rel(incumbent, incumbent.var(variable), IRT_EQ, 1);
            if (incumbent.status() == SS_FAILED)
                return false;
            ModelScript current(options, artifact);
            const Search::Statistics episode;
            SpokeContext context = Search::MetaContextAccess::spoke(MetaEngine::Restart, MetaEvent::Limit, 1, 0, 1,
                                                                    &incumbent, episode, NoGoods::eng);
            current.spoke(context);
            return context.coverage() == SpokeCoverage::Full && current.status() != SS_FAILED &&
                   !current.var(variable).assigned();
        }

    public:
        RestartRelaxSelection() : Test::Base("Model::Runtime::RestartRelax") {}
        bool
        run() override {
            Gecode::Model first;
            auto first_vars = first.int_vars(2, 0, 4);
            branch(first, first_vars, INT_VAR_NONE(), INT_VAL_MAX());
            minimize(first, first_vars[0] + first_vars[1]);
            Gecode::Model second;
            auto second_vars = second.int_vars(2, 0, 4);
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            const auto initial_revision = Inspector::revision(first);
            try {
                restart_relax(first, {second_vars[0]});
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                restart_relax(first, {});
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (Inspector::revision(first) != initial_revision)
                return false;
            restart_relax(first, {first_vars[0], first_vars[1]});

            Gecode::Model copied(first);
            const CompiledModel compiled = copied.compile(ModelCompileLevel::Full);
            if (compiled.root()->var(first_vars[0]).size() != 5)
                return false;

            Gecode::Model selected_only;
            IntRef unused = selected_only.int_var(0, 1);
            restart_relax(selected_only, {unused});
            auto selected_compiled = selected_only.compile(ModelCompileLevel::Full);
            if (selected_compiled.root()->var(unused).size() != 2)
                return false;

            Gecode::Model repeated_selection;
            IntRef repeated_var = repeated_selection.int_var(0, 1);
            restart_relax(repeated_selection, {repeated_var, repeated_var});
            auto repeated_compiled = repeated_selection.compile(ModelCompileLevel::Direct);
            Gecode::Options relaxation_options("ModelDriverRestartRelaxSelection");
            if (!check(RelaxationView(relaxation_options, repeated_compiled).restart_relaxation().size() == 1,
                       "a repeated selection relaxes one variable") ||
                !remains_unfixed(repeated_compiled, repeated_var))
                return false;
            Gecode::Model aliased_selection;
            IntRef aliased = aliased_selection.int_var(0, 1);
            IntRef equivalent = aliased_selection.int_var(0, 1);
            rel(aliased_selection, aliased == equivalent);
            restart_relax(aliased_selection, {aliased, equivalent});
            auto aliased_compiled = aliased_selection.compile(ModelCompileLevel::Full);
            return aliased_compiled.report().aliases != 0 &&
                   check(RelaxationView(relaxation_options, aliased_compiled).restart_relaxation().size() == 1,
                         "an aliased selection relaxes one variable") &&
                   remains_unfixed(aliased_compiled, aliased);
        }
    } restart_relax_selection;

    /// A space that keeps only the variables that its output, its objective
    /// and restart relaxation read
    class OutputRetentionSpace : public ModelSpace {
    public:
        explicit OutputRetentionSpace(const CompiledModel& model) : ModelSpace(model, ModelLowering::Deferred) {
            lower(model);
            finish_output_retention();
        }
        // NOLINTNEXTLINE(modernize-use-equals-default): cloning constructor
        OutputRetentionSpace(OutputRetentionSpace& other) : ModelSpace(other) {}
        Gecode::Space*
        copy() override {
            return new OutputRetentionSpace(*this);
        }
        using ModelSpace::render;
        using ModelSpace::restart_relaxation;
    };

    class OutputRetention : public Test::Base {
    public:
        OutputRetention() : Test::Base("Model::Runtime::OutputRetention") {}
        bool
        run() override {
            Gecode::Model model;
            IntRef unread = model.int_var(0, 3);
            IntRef x = model.int_var(0, 3);
            IntRef kept = model.int_var(0, 3);
            IntRef merged = model.int_var(0, 3);
            IntRef shown = model.int_var(0, 3);
            IntRef relaxed = model.int_var(0, 3);
            const auto cells = model.int_vars(9, 0, 9);
            const auto flags = model.bool_vars(2, 1, 1);
            // Merging moves the variables declared after merged, and merging
            // cells[2] leaves the grid below without a stride.
            rel(model, kept == merged);
            rel(model, cells[2] == merged);
            for (int i : {0, 1, 3, 4, 6, 7})
                rel(model, cells[i] == i + 1);
            rel(model, unread == x + 1);
            rel(model, shown == unread + 1);
            branch(model, {x, unread, shown, relaxed}, INT_VAR_NONE(), INT_VAL_MIN());
            restart_relax(model, {relaxed});
            output_text(model, "x=");
            output(model, x);
            output_callback(model, "shown", {{shown}, {}},
                            [](ModelOutputContext& context) { context.stream() << " shown=" << context.int_value(0); });
            output_text(model, " grid=");
            output(model, model.matrix(cells, 3, 3).slice(0, 2, 0, 3));
            output_text(model, " flags=");
            output(model, flags);
            output(model, flags[1]);
            const CompiledModel compiled = model.compile(ModelCompileLevel::Basic);
            const auto segments = compiled.output_segments();
            if (!check(compiled.report().aliases != 0, "aliasing moves the later variables") ||
                !check(std::ranges::any_of(segments,
                                           [](const ModelOutputSegment& segment) {
                                               return segment.kind == ModelOutputKind::IntGrid && segment.stride == 0;
                                           }),
                       "the grid has explicit rows"))
                return false;

            const std::unique_ptr<ModelSpace> full_root = compiled.root();
            DFS<ModelSpace> full_search(full_root.get());
            const std::unique_ptr<ModelSpace> full(full_search.next());
            const auto narrowed_root = std::make_unique<OutputRetentionSpace>(compiled);
            DFS<OutputRetentionSpace> narrowed_search(narrowed_root.get());
            const std::unique_ptr<OutputRetentionSpace> narrowed(narrowed_search.next());
            if (!full || !narrowed)
                return check(false, "both spaces have a solution");
            const std::unique_ptr<OutputRetentionSpace> clone(narrowed->clone());
            std::ostringstream full_text, narrowed_text, clone_text;
            compiled.render(full_text, *full);
            narrowed->render(narrowed_text);
            clone->render(clone_text);
            if (!check(full_text.str() == "x=0 shown=2 grid=1 2\n4 5\n7 8 flags=true truetrue" &&
                           narrowed_text.str() == full_text.str() && clone_text.str() == full_text.str(),
                       "a narrowed solution and its clone render as a full one"))
                return false;
            const IntVarArgs relaxation = clone->restart_relaxation();
            if (!check(clone->var(x).val() == 0 && relaxation.size() == 1 &&
                           relaxation[0].varimp() == clone->var(relaxed).varimp(),
                       "output and relaxation variables stay readable"))
                return false;
            try {
                (void)clone->var(unread);
                return check(false, "a variable that nothing reads is dropped");
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                std::ostringstream rejected;
                compiled.render(rejected, *clone);
                return check(false, "the artifact rejects a narrowed space");
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            return true;
        }
    } output_retention;
    /// Subclass lowering matches the roots of the compiled model
    class SpaceLowering : public Test::Base {
    public:
        SpaceLowering() : Test::Base("Model::Runtime::Space::Lowering") {}
        bool
        run() override {
            const auto [model, integers, booleans, compiled] = configured_roots_model();
            std::vector<ModelVariableGroup> groups = explicit_groups(compiled);
            std::ranges::reverse(groups);
            const ModelBranchPlan plan = branch_plan(groups, INT_VAR_MAX_MIN(), INT_VAL_MAX());
            const std::set<ConfiguredSolution> solutions = configured_solutions(compiled.root(), integers, booleans);
            if (solutions.empty() ||
                configured_solutions(std::make_unique<LoweringSpace>(compiled, ModelLowering::Now), integers,
                                     booleans) != solutions ||
                configured_solutions(deferred_root(compiled, &plan), integers, booleans) != solutions ||
                search_effort(deferred_root(compiled, &plan)) != search_effort(compiled.root(plan)) ||
                search_effort(deferred_root(compiled, nullptr)) != search_effort(compiled.root()))
                return false;

            Gecode::Model other_model;
            const ModelIntAFC unrelated = afc(other_model, other_model.int_vars(2, 0, 2));
            const ModelBranchPlan unrelated_plan = branch_plan(explicit_groups(compiled), INT_VAR_AFC_MIN(unrelated));
            try {
                (void)deferred_root(compiled, &unrelated_plan);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                (void)LoweringSpace(CompiledModel(), ModelLowering::Deferred);
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            const CompiledModel other = configured_roots_model().compiled;
            LoweringSpace space(compiled, ModelLowering::Deferred);
            try {
                space.lower_retained(other, nullptr);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            return true;
        }
    } space_lowering;

    class OwnedValues : public Test::Base {
        static const ModelVariableGroup&
        group(const std::vector<ModelVariableGroup>& groups, const std::string& name, ModelVariableType type) {
            for (const ModelVariableGroup& candidate : groups)
                if (candidate.name == name && candidate.type == type)
                    return candidate;
            throw std::logic_error("missing test variable group");
        }

        template <class Extract>
        static bool
        rejects(Extract extract, const std::string& message) {
            try {
                extract();
            } catch (const std::exception& error) {
                return error.what() == message;
            }
            return false;
        }

    public:
        OwnedValues() : Test::Base("Model::Runtime::Readback::OwnedValues") {}
        bool
        run() override {
            std::vector<int> integers;
            std::vector<unsigned char> booleans;
#ifdef GECODE_HAS_SET_VARS
            std::vector<IntSet> sets;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            std::vector<FloatVal> floats;
#endif
            {
                Gecode::Model source;
                IntRef ancestral_int = source.int_var(7, 7);
                BoolRef ancestral_bool = source.bool_var(1, 1);
#ifdef GECODE_HAS_SET_VARS
                SetRef ancestral_set = source.set_var(IntSet({1, 3}), IntSet({1, 3}));
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                FloatRef ancestral_float = source.float_var(1.25, 1.25);
#endif
                Gecode::Model model(source);
                IntRef own_int = model.int_var(7, 7);
                IntRef ordered_int = model.int_var(9, 9);
                BoolRef own_bool = model.bool_var(1, 1);
                rel(model, own_int == ancestral_int);
                rel(model, own_bool, IRT_EQ, ancestral_bool);
                variable_group(model, "owned-integers", {{ordered_int, own_int, ancestral_int}});
                variable_group(model, "owned-booleans", {{}, {own_bool, ancestral_bool, own_bool}});
#ifdef GECODE_HAS_SET_VARS
                SetRef own_set = model.set_var(IntSet({1, 3}), IntSet({1, 3}));
                rel(model, own_set, SRT_EQ, ancestral_set);
                ModelDependencies set_group;
                set_group.sets = {own_set, ancestral_set, own_set};
                variable_group(model, "owned-sets", set_group);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                FloatRef own_float = model.float_var(1.25, 1.25);
                rel(model, own_float, FRT_EQ, ancestral_float);
                ModelDependencies float_group;
                float_group.floats = {own_float, ancestral_float, own_float};
                variable_group(model, "owned-floats", float_group);
#endif
                IntRef post_snapshot = source.int_var(7, 7);
                Gecode::Model foreign;
                IntRef foreign_int = foreign.int_var(7, 7);

                CompiledModel compiled = model.compile(ModelCompileLevel::Basic);
                std::unique_ptr<ModelSpace> solution = compiled.root();
                if (solution->status() == SS_FAILED)
                    return false;
                integers = solution->values({ordered_int, ancestral_int, own_int});
                booleans = solution->values({own_bool, ancestral_bool, own_bool});
                const std::vector<ModelVariableGroup> groups = compiled.variable_groups();
                if (solution->int_values(group(groups, "owned-integers", ModelVariableType::Integer)) !=
                        std::vector<int>({9, 7}) ||
                    solution->bool_values(group(groups, "owned-booleans", ModelVariableType::Boolean)) !=
                        std::vector<unsigned char>({1}))
                    return false;
#ifdef GECODE_HAS_SET_VARS
                sets = solution->values({own_set, ancestral_set, own_set});
                const std::vector<IntSet> grouped_sets =
                    solution->set_values(group(groups, "owned-sets", ModelVariableType::Set));
                if (grouped_sets.size() != 2 || grouped_sets[0] != IntSet({1, 3}) || grouped_sets[1] != grouped_sets[0])
                    return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                floats = solution->values({own_float, ancestral_float, own_float});
                if (solution->float_values(group(groups, "owned-floats", ModelVariableType::Float)) !=
                    std::vector<FloatVal>(2, FloatVal(1.25)))
                    return false;
#endif
                if (!rejects([&] { solution->values({own_int, foreign_int}); },
                             "ModelSpace::values: integer handle is not from this model at selected position 1") ||
                    !rejects([&] { solution->values({own_int, post_snapshot}); },
                             "ModelSpace::values: integer handle was issued after the model was compiled or copied at "
                             "selected position 1"))
                    return false;
                ModelVariableGroup wrong = group(groups, "owned-booleans", ModelVariableType::Boolean);
                if (!rejects([&] { solution->int_values(wrong); },
                             "ModelSpace::int_values: group is not an integer group"))
                    return false;
                ModelVariableGroup out_of_range{"invalid",
                                                ModelVariableType::Integer,
                                                ModelVariableGroupSource::Explicit,
                                                {static_cast<std::uint32_t>(compiled.int_var_count())}};
                if (!rejects([&] { solution->int_values(out_of_range); },
                             "ModelSpace::int_values: integer group variable at selected position 0 is out of range"))
                    return false;
            }
            if (integers != std::vector<int>({9, 7, 7}) || booleans != std::vector<unsigned char>({1, 1, 1}))
                return false;
#ifdef GECODE_HAS_SET_VARS
            if (sets.size() != 3 || sets[0] != IntSet({1, 3}) || sets[1] != sets[0] || sets[2] != sets[0])
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            if (floats != std::vector<FloatVal>(3, FloatVal(1.25)))
                return false;
#endif

            Gecode::Model partial;
            IntRef fixed_int = partial.int_var(2, 2);
            IntRef open_int = partial.int_var(0, 1);
            BoolRef fixed_bool = partial.bool_var(0, 0);
            BoolRef open_bool = partial.bool_var();
            variable_group(partial, "partial-integers", {{fixed_int, open_int}});
            variable_group(partial, "partial-booleans", {{}, {fixed_bool, open_bool}});
#ifdef GECODE_HAS_SET_VARS
            SetRef fixed_set = partial.set_var(IntSet(2, 2), IntSet(2, 2));
            SetRef open_set = partial.set_var(IntSet::empty, IntSet(1, 2));
            ModelDependencies set_group;
            set_group.sets = {fixed_set, open_set};
            variable_group(partial, "partial-sets", set_group);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            FloatRef fixed_float = partial.float_var(2.0, 2.0);
            FloatRef open_float = partial.float_var(0.0, 1.0);
            ModelDependencies float_group;
            float_group.floats = {fixed_float, open_float};
            variable_group(partial, "partial-floats", float_group);
#endif
            CompiledModel partial_compiled = partial.compile(ModelCompileLevel::Direct);
            std::unique_ptr<ModelSpace> partial_root = partial_compiled.root();
            const std::vector<ModelVariableGroup> partial_groups = partial_compiled.variable_groups();
            if (!rejects([&] { partial_root->values({fixed_int, open_int}); },
                         "ModelSpace::values: integer variable at selected position 1 is not assigned") ||
                !rejects(
                    [&] {
                        partial_root->bool_values(
                            group(partial_groups, "partial-booleans", ModelVariableType::Boolean));
                    },
                    "ModelSpace::bool_values: Boolean variable at selected position 1 is not assigned"))
                return false;
#ifdef GECODE_HAS_SET_VARS
            if (!rejects([&] { partial_root->values({fixed_set, open_set}); },
                         "ModelSpace::values: set variable at selected position 1 is not assigned"))
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            if (!rejects(
                    [&] {
                        partial_root->float_values(group(partial_groups, "partial-floats", ModelVariableType::Float));
                    },
                    "ModelSpace::float_values: float variable at selected position 1 is not assigned"))
                return false;
#endif
            return true;
        }
    } owned_values;

    class AffineObjective : public Test::Base {
    public:
        AffineObjective() : Test::Base("Model::Runtime::Objective::AffineBAB") {}
        bool
        run() override {
            for (Sense sense : {Sense::Minimize, Sense::Maximize}) {
                Gecode::Model preserved = affine_optimization_model(sense);
                const std::uint64_t revision = Inspector::revision(preserved);
                CompiledModel compiled = preserved.compile();
                if (Inspector::revision(preserved) != revision || !compiled.has_objective() ||
                    compiled.objective_sense() != sense)
                    return false;
                const OptimizationResult direct = solve_direct_objective(sense);
                const OptimizationResult first = solve_model_objective(compiled);
                const OptimizationResult second = solve_model_objective(compiled);
                const int expected = sense == Sense::Minimize ? 8 : 21;
                if (direct.value != expected || first.value != direct.value || second.value != direct.value ||
                    first.statistics.node != direct.statistics.node ||
                    first.statistics.fail != direct.statistics.fail ||
                    second.statistics.node != first.statistics.node || second.statistics.fail != first.statistics.fail)
                    return false;

                Gecode::Model consumed = affine_optimization_model(sense);
                CompiledModel consumed_artifact = std::move(consumed).compile();
                if (solve_model_objective(consumed_artifact).value != expected ||
                    solve_model_objective(consumed_artifact).value != expected)
                    return false;
            }
            return true;
        }
    } affine_objective;

    class ObjectiveConstrain : public Test::Base {
    public:
        ObjectiveConstrain() : Test::Base("Model::Runtime::Objective::ConstrainAndClone") {}
        bool
        run() override {
            for (Sense sense : {Sense::Minimize, Sense::Maximize}) {
                Gecode::Model model = affine_optimization_model(sense);
                CompiledModel compiled = std::move(model).compile();
                std::unique_ptr<ModelSpace> root = compiled.root();
                try {
                    (void)root->objective_value();
                    return false;
                } catch (const ModelInvalidState&) {
                    // Expected
                }
                try {
                    root->constrain(*compiled.root());
                    return false;
                } catch (const ModelInvalidState&) {
                    // Expected
                }

                BAB<ModelSpace> search(root.get());
                root.reset();
                std::unique_ptr<ModelSpace> incumbent(search.next());
                if (!incumbent)
                    return false;
                try {
                    (void)incumbent->var(IntRef());
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                std::unique_ptr<ModelSpace> clone(incumbent->clone());
                if (clone->objective_value() != incumbent->objective_value() ||
                    clone->compare(*incumbent) != SpaceComparison::Equivalent)
                    return false;
                try {
                    (void)incumbent->lex_objective_values();
                    return false;
                } catch (const ModelInvalidState&) {
                    // Expected
                }
                std::unique_ptr<ModelSpace> improved = compiled.root();
                improved->constrain(*incumbent);
                DFS<ModelSpace> dfs(improved.get());
                improved.reset();
                std::unique_ptr<ModelSpace> next(dfs.next());
                if (next && (next->compare(*incumbent) != SpaceComparison::Better ||
                             incumbent->compare(*next) != SpaceComparison::Worse))
                    return false;
            }

            for (Sense sense : {Sense::Minimize, Sense::Maximize}) {
                const int boundary = sense == Sense::Minimize ? Int::Limits::min : Int::Limits::max;
                Gecode::Model boundary_model;
                IntRef x = boundary_model.int_var(boundary, boundary);
                if (sense == Sense::Minimize)
                    minimize(boundary_model, x);
                else
                    maximize(boundary_model, x);
                CompiledModel compiled = std::move(boundary_model).compile();
                DFS<ModelSpace> incumbent_search(compiled.root().get());
                std::unique_ptr<ModelSpace> incumbent(incumbent_search.next());
                if (!incumbent || incumbent->objective_value() != boundary)
                    return false;
                std::unique_ptr<ModelSpace> improved = compiled.root();
                improved->constrain(*incumbent);
                DFS<ModelSpace> improved_search(improved.get());
                improved.reset();
                if (std::unique_ptr<ModelSpace>(improved_search.next()))
                    return false;
            }
            return true;
        }
    } objective_constrain;
#ifdef GECODE_HAS_FLOAT_VARS

    /// Float BAB must rank candidates exactly as its cut admits them
    class FloatObjectiveAgreement : public Test::Base {
        static Gecode::Model
        model(Sense sense, FloatRef& value) {
            Gecode::Model result;
            value = result.float_var(0.0, 4.0);
            if (sense == Sense::Minimize)
                minimize(result, value);
            else
                maximize(result, value);
            return result;
        }
        /// Whether \a candidate survives the cut posted against \a incumbent
        static bool
        admitted(const ModelSpace& candidate, const ModelSpace& incumbent) {
            std::unique_ptr<ModelSpace> cut(candidate.clone());
            cut->constrain(incumbent);
            return cut->status() != SS_FAILED;
        }
        /// Check agreement for candidates built by \a fixed, using \a step
        template <class Fixed>
        static bool
        agrees(Sense sense, double step, const Fixed& fixed) {
            const bool minimizing = sense == Sense::Minimize;
            const FloatNum above = std::nextafter(1.0, 2.0);
            // Incumbent: a tight interval between adjacent float values.
            const auto incumbent = fixed(1.0, above);
            // Same ranked bound, other endpoint: equivalent and not admitted.
            const auto tie = minimizing ? fixed(above, above) : fixed(1.0, 1.0);
            // Ranked bound improved by one ulp: better, admitted without a step.
            const auto ulp_better = minimizing ? fixed(1.0, 1.0) : fixed(above, above);
            if (tie->compare(*incumbent) != SpaceComparison::Equivalent || admitted(*tie, *incumbent) ||
                ulp_better->compare(*incumbent) != SpaceComparison::Better ||
                incumbent->compare(*ulp_better) != SpaceComparison::Worse ||
                admitted(*ulp_better, *incumbent) != (step == 0.0))
                return false;
            for (double probe : {0.0, 0.25, 0.75, 1.0, 1.25, 1.75, 2.0}) {
                const auto candidate = fixed(probe, probe);
                const SpaceComparison relation = candidate->compare(*incumbent);
                const double gain = minimizing ? above - probe : probe - 1.0;
                const bool expected_admission = minimizing ? probe < above - step : probe > 1.0 + step;
                if (admitted(*candidate, *incumbent) != expected_admission ||
                    (expected_admission && relation != SpaceComparison::Better) ||
                    (gain > 0.0) != (relation == SpaceComparison::Better))
                    return false;
            }
            return true;
        }

    public:
        FloatObjectiveAgreement() : Test::Base("Model::Runtime::Objective::FloatCompareAgreement") {}
        bool
        run() override {
            for (Sense sense : {Sense::Minimize, Sense::Maximize}) {
                FloatRef value;
                const CompiledModel compiled = model(sense, value).compile();
                if (!agrees(sense, 0.0, [&](FloatNum lo, FloatNum hi) {
                        std::unique_ptr<ModelSpace> space = compiled.root();
                        dom(*space, space->var(value), lo, hi);
                        return space;
                    }))
                    return false;

                Gecode::Options options("ModelFloatCompareAgreement");
                options.step(0.5);
                if (!agrees(sense, 0.5, [&](FloatNum lo, FloatNum hi) {
                        auto space = std::make_unique<ModelScript>(options, compiled);
                        dom(*space, space->var(value), lo, hi);
                        return space;
                    }))
                    return false;
            }
            return true;
        }
    } float_objective_agreement;

    /// The float cut excludes the incumbent and rounds toward it
    class FloatCutExcludesIncumbent : public Test::Base {
        /// A model optimizing a float in [0,1] with \a step
        static CompiledModel
        model(Sense sense, FloatNum step, FloatRef& value) {
            Gecode::Model result;
            value = result.float_var(0.0, 1.0);
            if (sense == Sense::Minimize)
                minimize(result, value, step);
            else
                maximize(result, value, step);
            return std::move(result).compile();
        }
        /// Whether a candidate in \a candidate survives the cut of an incumbent in \a incumbent
        static bool
        admits(Sense sense, FloatNum step, const FloatVal& incumbent, const FloatVal& candidate) {
            FloatRef value;
            const CompiledModel compiled = model(sense, step, value);
            std::unique_ptr<ModelSpace> best = compiled.root();
            dom(*best, best->var(value), incumbent.min(), incumbent.max());
            if (best->status() == SS_FAILED || !best->var(value).assigned())
                return false;
            std::unique_ptr<ModelSpace> s = compiled.root();
            dom(*s, s->var(value), candidate.min(), candidate.max());
            if (s->status() == SS_FAILED)
                return false;
            s->constrain(*best);
            return s->status() != SS_FAILED;
        }
        /// The bound of an unassigned objective cut by the incumbent 0.5
        static bool
        cut(Sense sense, FloatNum& bound) {
            FloatRef value;
            const CompiledModel compiled = model(sense, 0.0, value);
            std::unique_ptr<ModelSpace> best = compiled.root();
            rel(*best, best->var(value), FRT_EQ, 0.5);
            if (best->status() == SS_FAILED)
                return false;
            std::unique_ptr<ModelSpace> s = compiled.root();
            s->constrain(*best);
            if (s->status() == SS_FAILED || s->var(value).assigned())
                return false;
            bound = sense == Sense::Minimize ? s->var(value).max() : s->var(value).min();
            return true;
        }

    public:
        FloatCutExcludesIncumbent() : Test::Base("Model::Runtime::Objective::FloatCutExcludesIncumbent") {}
        bool
        run() override {
            FloatNum min_bound = 0.0;
            FloatNum max_bound = 0.0;
            if (!cut(Sense::Minimize, min_bound) || !cut(Sense::Maximize, max_bound) || min_bound >= 0.5 ||
                max_bound <= 0.5)
                return false;
            // An assigned objective one ulp wide that ranks equal to the
            // incumbent is no improvement.
            const FloatVal half_ulp(0.5, std::nextafter(0.5, 1.0));
            if (admits(Sense::Minimize, 0.0, half_ulp, half_ulp) || admits(Sense::Maximize, 0.0, half_ulp, half_ulp))
                return false;
            // Neither 1 - 0.1 nor 0.5 + 0.1 is a float. The float nearest to
            // each on the improving side improves by more than the step and is
            // admitted; its neighbour towards the incumbent is not.
            const FloatVal below = FloatVal(1.0) - 0.1;
            const FloatVal above = FloatVal(0.5) + 0.1;
            return below.min() < below.max() && above.min() < above.max() &&
                   admits(Sense::Minimize, 0.1, 1.0, below.min()) && !admits(Sense::Minimize, 0.1, 1.0, below.max()) &&
                   admits(Sense::Maximize, 0.1, 0.5, above.max()) && !admits(Sense::Maximize, 0.1, 0.5, above.min());
        }
    } float_cut_excludes_incumbent;

    /// A relative step scales the float cut with the incumbent objective
    class FloatRelStep : public Test::Base {
        /// A model optimizing a float in [-20,20] with \a step
        static CompiledModel
        model(Sense sense, FloatNum step, FloatRef& value) {
            Gecode::Model result;
            value = result.float_var(-20.0, 20.0);
            if (sense == Sense::Minimize)
                minimize(result, value, step);
            else
                maximize(result, value, step);
            return std::move(result).compile();
        }
        /// Whether \a candidate survives the cut of \a incumbent with the driver options \a options
        static bool
        admits(const CompiledModel& compiled, FloatRef value, const Gecode::Options& options, FloatNum incumbent,
               FloatNum candidate) {
            ModelScript best(options, compiled);
            rel(best, best.var(value), FRT_EQ, incumbent);
            ModelScript s(options, compiled);
            rel(s, s.var(value), FRT_EQ, candidate);
            if (best.status() == SS_FAILED || s.status() == SS_FAILED)
                return false;
            s.constrain(best);
            return s.status() != SS_FAILED;
        }
        /// Whether the options \a options are rejected for \a compiled
        static bool
        rejects(const CompiledModel& compiled, const Gecode::Options& options) {
            try {
                ModelScript s(options, compiled);
            } catch (const ModelInvalidArgument&) {
                return true;
            }
            return false;
        }

    public:
        FloatRelStep() : Test::Base("Model::Runtime::Objective::FloatRelStep") {}
        bool
        run() override {
            FloatRef min_value;
            FloatRef max_value;
            const CompiledModel minimizing = model(Sense::Minimize, 0.0, min_value);
            const CompiledModel maximizing = model(Sense::Maximize, 0.0, max_value);
            Gecode::Options options("ModelFloatRelStep");
            options.rel_step(0.1);
            // Improvements must exceed 0.1*|v| = 1 for the incumbent v = 10 or -10.
            if (admits(minimizing, min_value, options, 10.0, 9.0) ||
                !admits(minimizing, min_value, options, 10.0, 8.99) ||
                admits(maximizing, max_value, options, -10.0, -9.0) ||
                !admits(maximizing, max_value, options, -10.0, -8.99))
                return false;
            // The larger of the steps applies.
            options.step(2.0);
            if (admits(minimizing, min_value, options, 10.0, 8.5) ||
                !admits(minimizing, min_value, options, 10.0, 7.99))
                return false;
            // Without a relative step the cut stays exact.
            options.step(0.0);
            options.rel_step(0.0);
            if (!admits(minimizing, min_value, options, 10.0, 9.5))
                return false;
            for (double invalid : {-0.1, 1.0, std::numeric_limits<double>::quiet_NaN()}) {
                options.rel_step(invalid);
                if (!rejects(minimizing, options))
                    return false;
            }
            options.rel_step(0.0);
            for (double invalid : {-0.5, std::numeric_limits<double>::quiet_NaN()}) {
                options.step(invalid);
                if (!rejects(minimizing, options))
                    return false;
            }
            return true;
        }
    } float_rel_step;
#endif

    class LexObjective : public Test::Base {
        /// The collection form that declares a lexicographic objective.
        enum class LexShape { Vector, Braced, Array };
        /// Return the last BAB solution of minimizing x,y lexicographically
        /// subject to x+y=2, with the objective declared in \a shape.
        static std::vector<int>
        lex_optimum(LexShape shape) {
            Gecode::Model model;
            IntRefArray costs = model.int_vars(2, 0, 2);
            rel(model, costs[0] + costs[1] == 2);
            branch(model, costs, INT_VAR_NONE(), INT_VAL_MAX());
            switch (shape) {
            case LexShape::Vector:
                minimize(model, std::vector<Gecode::Model::IntExpr>{costs[0], costs[1]});
                break;
            case LexShape::Braced:
                minimize(model, {costs[0], costs[1]});
                break;
            case LexShape::Array:
                minimize(model, costs);
                break;
            }
            BAB<ModelSpace> search(model.compile().root().get());
            std::unique_ptr<ModelSpace> last;
            while (ModelSpace* solution = search.next())
                last.reset(solution);
            return last ? last->values(costs) : std::vector<int>();
        }

    public:
        LexObjective() : Test::Base("Model::Runtime::Objective::LexBAB") {}
        bool
        run() override {
            for (Sense sense : {Sense::Minimize, Sense::Maximize}) {
                Gecode::Model model;
                IntRef x = model.int_var(0, 2), y = model.int_var(0, 2);
                rel(model, x + y == 2);
                branch(model, {x, y}, INT_VAR_NONE(), sense == Sense::Minimize ? INT_VAL_MAX() : INT_VAL_MIN());
                // The first component ties on every solution; x decides the order.
                const std::vector<Gecode::Model::IntExpr> costs{x + y, x};
                if (sense == Sense::Minimize)
                    minimize(model, costs);
                else
                    maximize(model, costs);
                Gecode::Model copied = model;
                for (const Gecode::Model* source : {&model, &copied}) {
                    CompiledModel compiled = source->compile();
                    if (!compiled.has_objective() || compiled.objective_sense() != sense)
                        return false;
                    for (int repetition = 0; repetition < 2; repetition++) {
                        BAB<ModelSpace> search(compiled.root().get());
                        int count = 0;
                        std::unique_ptr<ModelSpace> last;
                        while (ModelSpace* solution = search.next()) {
                            last.reset(solution);
                            count++;
                        }
                        const int expected = sense == Sense::Minimize ? 0 : 2;
                        if (count != 3 || !last || last->var(x).val() != expected || last->var(y).val() != 2 - expected)
                            return false;
                        if (last->lex_objective_values() != std::vector<int>({2, expected}))
                            return false;
                        std::unique_ptr<ModelSpace> clone(last->clone());
                        if (clone->var(x).val() != expected || clone->compare(*last) != SpaceComparison::Equivalent ||
                            clone->lex_objective_values() != last->lex_objective_values())
                            return false;
                        try {
                            (void)clone->objective_value();
                            return false;
                        } catch (const ModelInvalidState&) {
                            // Expected
                        }
                    }
                }
            }
            Gecode::Model auxiliary_model;
            IntAux auxiliary = auxiliary_model.int_aux(7, 7);
            minimize(auxiliary_model, std::vector<Gecode::Model::IntExpr>{auxiliary, auxiliary + 1});
            CompiledModel retained = auxiliary_model.compile();
            if (retained.int_var_count() != 1)
                return false;
            BAB<ModelSpace> auxiliary_search(retained.root().get());
            if (!std::unique_ptr<ModelSpace>(auxiliary_search.next()))
                return false;
            for (LexShape shape : {LexShape::Vector, LexShape::Braced, LexShape::Array})
                if (lex_optimum(shape) != std::vector<int>({0, 2}))
                    return false;
            return true;
        }
    } lex_objective;

    class LexObjectiveFailures : public Test::Base {
    public:
        LexObjectiveFailures() : Test::Base("Model::Runtime::Objective::LexFailures") {}
        bool
        run() override {
            Gecode::Model model;
            // Read after the expected exception, which the analyzer does not model
            // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
            IntRef x = model.int_var(0, 1);
            IntRef large = model.int_var(Int::Limits::max - 1, Int::Limits::max);
            const auto revision = Inspector::revision(model);
            // NOLINTEND(clang-analyzer-deadcode.DeadStores)
            try {
                minimize(model, std::vector<Gecode::Model::IntExpr>{});
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (Inspector::revision(model) != revision)
                return false;
            Gecode::Model other;
            IntRef foreign = other.int_var(0, 1);
            try {
                minimize(model, std::vector<Gecode::Model::IntExpr>{x, foreign});
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (Inspector::revision(model) != revision || model.compile().has_objective())
                return false;
            try {
                minimize(model, std::vector<Gecode::Model::IntExpr>{x, large + Int::Limits::max + Int::Limits::max});
                return false;
            } catch (const ModelLimitExceeded&) {
                // Expected
            }
            if (Inspector::revision(model) != revision || model.compile().has_objective())
                return false;
            minimize(model, std::vector<Gecode::Model::IntExpr>{x, x});
            try {
                maximize(model, x);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
#ifdef GECODE_HAS_FLOAT_VARS
            FloatRef floating = model.float_var(0, 1);
            try {
                minimize(model, floating);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
#endif

            auto lex = model.compile();
            auto candidate = lex.root();
            try {
                candidate->constrain(*lex.root());
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            try {
                (void)candidate->lex_objective_values();
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            Gecode::Model short_model;
            IntRef short_x = short_model.int_var(0, 1);
            minimize(short_model, std::vector<Gecode::Model::IntExpr>{short_x});
            Gecode::Model scalar_model;
            IntRef scalar_x = scalar_model.int_var(0, 1);
            minimize(scalar_model, scalar_x);
            Gecode::Model reverse_model;
            IntRef reverse_x = reverse_model.int_var(0, 1);
            maximize(reverse_model, std::vector<Gecode::Model::IntExpr>{reverse_x, reverse_x});
            std::vector<std::unique_ptr<ModelSpace>> mismatches;
            mismatches.push_back(short_model.compile().root());
            mismatches.push_back(scalar_model.compile().root());
            mismatches.push_back(reverse_model.compile().root());
            for (const auto& mismatch : mismatches) {
                try {
                    candidate->constrain(*mismatch);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    (void)candidate->compare(*mismatch);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
            }
            Gecode::Model prefix_model;
            IntRef first = prefix_model.int_var(0, 1);
            IntRef later = prefix_model.int_var(0, 2);
            minimize(prefix_model, std::vector<Gecode::Model::IntExpr>{first, later});
            auto prefix = prefix_model.compile();
            auto smaller = prefix.root(), larger = prefix.root();
            rel(*smaller, smaller->var(first), IRT_EQ, 0);
            rel(*larger, larger->var(first), IRT_EQ, 1);
            return !(smaller->compare(*larger) != SpaceComparison::Better ||
                     larger->compare(*smaller) != SpaceComparison::Worse);
        }
    } lex_objective_failures;

    class ObjectiveFailures : public Test::Base {
    public:
        ObjectiveFailures() : Test::Base("Model::Runtime::Objective::Failures") {}
        bool
        run() override {
            Gecode::Model no_objective;
            try {
                (void)no_objective.compile().objective_sense();
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }

            Gecode::Model first;
            IntRef x = first.int_var(0, 2);
            minimize(first, x);
            const std::uint64_t revision = Inspector::revision(first);
            try {
                maximize(first, x);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (Inspector::revision(first) != revision)
                return false;

            Gecode::Model other;
            IntRef foreign = other.int_var(0, 1);
            Gecode::Model unrelated;
            try {
                minimize(unrelated, foreign);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }

            Gecode::Model invalid;
            try {
                minimize(invalid, IntRef());
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }

            Gecode::Model overflowing;
            IntRef large = overflowing.int_var(Int::Limits::max - 1, Int::Limits::max);
            try {
                minimize(overflowing, large + Int::Limits::max + Int::Limits::max);
                return false;
            } catch (const ModelLimitExceeded&) {
                // Expected
            }
            return !overflowing.compile().has_objective();
        }
    } objective_failures;

    class ObjectiveDeclarationCompatibility : public Test::Base {
    public:
        ObjectiveDeclarationCompatibility() : Test::Base("Model::Runtime::Objective::DeclarationCompatibility") {}
        bool
        run() override {
            for (auto sense : {Sense::Minimize, Sense::Maximize}) {
                for (int kind = 0; kind < 3; kind++) {
                    Gecode::Model model;
                    IntRef x = model.int_var(2, 2);
                    std::vector<Gecode::Model::IntExpr> expressions = {x};
                    if (kind != 0)
                        expressions = {sqr(x)};
                    if (kind == 2)
                        expressions.emplace_back(x);
                    if (kind == 2) {
                        if (sense == Sense::Minimize)
                            minimize(model, expressions);
                        else
                            maximize(model, expressions);
                    } else if (sense == Sense::Minimize) {
                        minimize(model, expressions.front());
                    } else {
                        maximize(model, expressions.front());
                    }
                    Gecode::Model copied = model;
                    Gecode::Model descendant = copied;
                    Gecode::Model unrelated;
                    IntRef y = unrelated.int_var(2, 2);
                    expressions = {y};
                    if (kind != 0)
                        expressions = {sqr(y)};
                    if (kind == 2)
                        expressions.emplace_back(y);
                    if (kind == 2) {
                        if (sense == Sense::Minimize)
                            minimize(unrelated, expressions);
                        else
                            maximize(unrelated, expressions);
                    } else if (sense == Sense::Minimize) {
                        minimize(unrelated, expressions.front());
                    } else {
                        maximize(unrelated, expressions.front());
                    }

                    auto original = model.compile().root();
                    if (original->status() != SS_SOLVED)
                        return false;
                    std::unique_ptr<ModelSpace> clone(original->clone());
                    if (clone->compare(*original) != SpaceComparison::Equivalent)
                        return false;
                    clone->constrain(*original);
                    if (clone->status() != SS_FAILED)
                        return false;
                    for (const auto* compatible_model : {&model, &copied, &descendant}) {
                        auto compatible = compatible_model->compile().root();
                        if (compatible->status() != SS_SOLVED ||
                            compatible->compare(*original) != SpaceComparison::Equivalent)
                            return false;
                        compatible->constrain(*original);
                        if (compatible->status() != SS_FAILED)
                            return false;
                    }
                    auto incompatible = unrelated.compile().root();
                    if (incompatible->status() != SS_SOLVED)
                        return false;
                    try {
                        (void)original->compare(*incompatible);
                        return false;
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                    try {
                        original->constrain(*incompatible);
                        return false;
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                }
            }
            return true;
        }
    } objective_declaration_compatibility;

    /**
     * Declaring an objective of any kind draws no origin. Models copied before
     * their declarations have distinct objectives, and a copy made after a
     * declaration shares it.
     */
    class ObjectiveDeclarationOrigin : public Test::Base {
        enum class Kind {
            Affine,
            Expression,
            Lexicographic,
            Custom,
#ifdef GECODE_HAS_FLOAT_VARS
            Float,
#endif
        };

        /// Declare an objective of \a kind over a new fixed variable of \a model.
        static void
        declare(Gecode::Model& model, Kind kind) {
            const IntRef x = model.int_var(1, 1);
            switch (kind) {
            case Kind::Affine:
                minimize(model, x);
                break;
            case Kind::Expression:
                minimize(model, sqr(x));
                break;
            case Kind::Lexicographic:
                maximize(model, std::vector<Gecode::Model::IntExpr>{x, sqr(x)});
                break;
            case Kind::Custom: {
                ModelDependencies dependencies;
                dependencies.integers = {x};
                custom_objective(
                    model, dependencies, [](ModelObjectivePruneContext&, const ModelObjectiveReadContext&) {},
                    [](const ModelObjectiveReadContext&, const ModelObjectiveReadContext&) {
                        return SpaceComparison::Equivalent;
                    });
                break;
            }
#ifdef GECODE_HAS_FLOAT_VARS
            case Kind::Float:
                minimize(model, model.float_var(1.0, 1.0));
                break;
#endif
            }
        }

        /// Return whether solved roots of \a a and \a b compare as one objective.
        static bool
        compatible(const Gecode::Model& a, const Gecode::Model& b) {
            const auto first = a.compile().root();
            const auto second = b.compile().root();
            if (first->status() != SS_SOLVED || second->status() != SS_SOLVED)
                throw std::logic_error("unsolved objective root");
            try {
                (void)first->compare(*second);
                return true;
            } catch (const ModelInvalidArgument&) {
                return false;
            }
        }

    public:
        ObjectiveDeclarationOrigin() : Test::Base("Model::Runtime::Objective::DeclarationOrigin") {}
        bool
        run() override {
            for (Kind kind : {Kind::Affine, Kind::Expression, Kind::Lexicographic, Kind::Custom
#ifdef GECODE_HAS_FLOAT_VARS
                              ,
                              Kind::Float
#endif
                 }) {
                if (!ModelSupport::draws_no_origin([]() { return Gecode::Model(); },
                                                   [kind](Gecode::Model& model) { declare(model, kind); }))
                    return false;
                Gecode::Model first;
                Gecode::Model second(first);
                declare(first, kind);
                declare(second, kind);
                const Gecode::Model copied(first);
                if (compatible(first, second) || !compatible(first, copied) || compatible(second, copied))
                    return false;
            }
            return true;
        }
    } objective_declaration_origin;

    class SatisfactionConstrain : public Test::Base {
        static Gecode::Model
        three_values() {
            Gecode::Model model;
            IntRef value = model.int_var(0, 2);
            branch(model, {value}, INT_VAR_NONE(), INT_VAL_MIN());
            return model;
        }

    public:
        SatisfactionConstrain() : Test::Base("Model::Runtime::Objective::SatisfactionConstrain") {}
        bool
        run() override {
            const CompiledModel compiled = three_values().compile();

            // Every solution triggers a restart, which constrains by the last one.
            Search::Options restarting;
            restarting.cutoff = Search::Cutoff::constant(100);
            RBS<ModelSpace, DFS> restart(compiled.root().get(), restarting);
            for (int i = 0; i < 3; i++) {
                std::unique_ptr<ModelSpace> solution(restart.next());
                if (!solution)
                    return false;
            }
            if (restart.statistics().restart < 2)
                return false;

            // Without incumbent bounds BAB enumerates every solution.
            BAB<ModelSpace> enumeration(compiled.root().get());
            int solutions = 0;
            while (std::unique_ptr<ModelSpace>{enumeration.next()})
                solutions++;
            if (solutions != 3)
                return false;

            auto satisfaction = compiled.root();
            auto other = three_values().compile().root();
            satisfaction->constrain(*other);
            if (satisfaction->status() != SS_BRANCH)
                return false;

            Gecode::Model optimization = three_values();
            minimize(optimization, optimization.int_var(0, 2));
            auto objective = optimization.compile().root();
            try {
                satisfaction->constrain(*objective);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            try {
                objective->constrain(*satisfaction);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            return true;
        }
    } satisfaction_constrain;

    class DependencyCollections : public Test::Base {
        template <class Var>
        static bool
        same(const Var& x, const Var& y) {
            return x.varimp() == y.varimp();
        }

        /**
         * Whether \a declared, the whole declaration of one family, resolves
         * as the captured \a refs followed by \a auxs, and whether the matrix
         * \a slice resolves as the declared variables from \a slice_first on.
         */
        template <class VarArgs, class ExprArgs>
        static bool
        resolves(const ModelDependencyView& context, const VarArgs& declared, const ExprArgs& refs,
                 const ExprArgs& auxs, const ExprArgs& slice, int slice_first) {
            const VarArgs from_refs = context.var(refs), from_auxs = context.var(auxs);
            const VarArgs from_slice = context.var(slice);
            if (declared.size() != refs.size() + auxs.size() || from_refs.size() != refs.size() ||
                from_auxs.size() != auxs.size() || from_slice.size() != refs.size() - slice_first)
                return false;
            for (int i = 0; i < refs.size(); i++)
                if (!same(declared[i], from_refs[i]) || !same(declared[i], context.var(refs[i])))
                    return false;
            for (int i = 0; i < auxs.size(); i++)
                if (!same(declared[refs.size() + i], from_auxs[i]))
                    return false;
            for (int i = 0; i < from_slice.size(); i++)
                if (!same(declared[slice_first + i], from_slice[i]))
                    return false;
            return true;
        }

        /// Whether \a context rejects the undeclared handle \a x.
        template <class Ref>
        static bool
        rejects(const ModelDependencyView& context, Ref x) {
            try {
                (void)context.var(x);
                return false;
            } catch (const ModelInvalidHandle&) {
                return true;
            }
        }

        /**
         * Check the collection accessors for Ref arrays of \a width variables
         * and two auxiliaries per family. A declaration of more than 16
         * variables takes the hashed lookup.
         */
        static bool
        check_collections(int width) {
            Gecode::Model model;
            const auto n = static_cast<std::size_t>(width);
            auto x = model.int_vars(n, 0, 5);
            auto x_auxs = model.int_auxs(2, 0, 5);
            const auto x_slice = model.matrix(x, n, 1).slice(1, n, 0, 1);
            IntRef x_undeclared = model.int_var(0, 5);
            Gecode::Model foreign;
            // Same local index as x[0], issued by another model
            IntRef x_foreign = foreign.int_var(0, 5);
            auto b = model.bool_vars(n);
            auto b_auxs = model.bool_auxs(2);
            const auto b_slice = model.matrix(b, n, 1).slice(1, n, 0, 1);
            BoolRef b_undeclared = model.bool_var();
            ModelDependencies dependencies{Gecode::Model::IntExprArgs(x) << x_auxs, Gecode::Model::BoolExprArgs(b)
                                                                                        << b_auxs};
#ifdef GECODE_HAS_FLOAT_VARS
            auto f = model.float_vars(n, 0, 1);
            auto f_auxs = model.float_auxs(2, 0, 1);
            const auto f_slice = model.matrix(f, n, 1).slice(1, n, 0, 1);
            FloatRef f_undeclared = model.float_var(0, 1);
            dependencies.floats = Gecode::Model::FloatExprArgs(f) << f_auxs;
#endif
#ifdef GECODE_HAS_SET_VARS
            auto s = model.set_vars(n, IntSet::empty, IntSet(0, 3));
            auto s_auxs = model.set_auxs(2, IntSet::empty, IntSet(0, 3));
            const auto s_slice = model.matrix(s, n, 1).slice(1, n, 0, 1);
            SetRef s_undeclared = model.set_var(IntSet::empty, IntSet(0, 3));
            dependencies.sets = Gecode::Model::SetExprArgs(s) << s_auxs;
#endif
            auto checked = std::make_shared<bool>(false);
            post(model, "collections", dependencies, ModelPropagatorCallback([=](ModelPropagatorContext& context) {
                     if (!resolves(context, context.int_vars(), Gecode::Model::IntExprArgs(x),
                                   Gecode::Model::IntExprArgs(x_auxs), Gecode::Model::IntExprArgs(x_slice), 1) ||
                         !resolves(context, context.bool_vars(), Gecode::Model::BoolExprArgs(b),
                                   Gecode::Model::BoolExprArgs(b_auxs), Gecode::Model::BoolExprArgs(b_slice), 1) ||
                         !rejects(context, x_undeclared) || !rejects(context, x_foreign) ||
                         !rejects(context, b_undeclared))
                         return;
#ifdef GECODE_HAS_FLOAT_VARS
                     if (!resolves(context, context.float_vars(), Gecode::Model::FloatExprArgs(f),
                                   Gecode::Model::FloatExprArgs(f_auxs), Gecode::Model::FloatExprArgs(f_slice), 1) ||
                         !rejects(context, f_undeclared))
                         return;
#endif
#ifdef GECODE_HAS_SET_VARS
                     if (!resolves(context, context.set_vars(), Gecode::Model::SetExprArgs(s),
                                   Gecode::Model::SetExprArgs(s_auxs), Gecode::Model::SetExprArgs(s_slice), 1) ||
                         !rejects(context, s_undeclared))
                         return;
#endif
                     IntVarArgs repeated = context.var(Gecode::Model::IntExprArgs({x[1], x[1]}));
                     if (repeated.size() != 2 || !same(repeated[0], repeated[1]))
                         return;
                     try {
                         (void)context.var(Gecode::Model::IntExprArgs({x[0], x_undeclared}));
                         return;
                     } catch (const ModelInvalidHandle&) {
                         // Expected
                     }
                     try {
                         (void)context.var(Gecode::Model::IntExprArgs({x[0] + 1}));
                         return;
                     } catch (const ModelInvalidArgument&) {
                         // Expected
                     }
                     *checked = true;
                 }));
            CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            return compiled.root()->status() != SS_FAILED && *checked;
        }

        /**
         * Check resolution of one declared variable per copy generation, for
         * \a generations generations. More than 16 generations take the hashed
         * origin lookup. A sibling copy and an unrelated model issue handles
         * whose local indexes coincide with declared ones.
         */
        static bool
        check_generations(int generations) {
            Gecode::Model model;
            Gecode::Model foreign;
            IntRef stranger = foreign.int_var(0, 5);
            IntRef sibling;
            std::vector<IntRef> x;
            for (int generation = 0; generation < generations; generation++) {
                if (generation == 1) {
                    Gecode::Model other(model);
                    sibling = other.int_var(0, 5);
                }
                x.push_back(model.int_var(0, 5));
                model = Gecode::Model(model);
            }
            auto checked = std::make_shared<bool>(false);
            post(model, "generations", {x}, ModelPropagatorCallback([=](ModelPropagatorContext& context) {
                     const IntVarArgs declared = context.int_vars();
                     const IntVarArgs collection = context.var(x);
                     if (declared.size() != generations || collection.size() != generations)
                         return;
                     for (int i = 0; i < generations; i++)
                         if (!same(declared[i], context.var(x[i])) || !same(declared[i], collection[i]))
                             return;
                     *checked = rejects(context, sibling) && rejects(context, stranger);
                 }));
            CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            return compiled.root()->status() != SS_FAILED && *checked;
        }

    public:
        DependencyCollections() : Base("Model::Runtime::Readback::DependencyCollections") {}
        bool
        run() override {
            return check_collections(3) && check_collections(40) && check_generations(3) && check_generations(40);
        }
    } dependency_collections;

    using CustomScore = std::pair<int, int>;

    CustomScore
    custom_score(const ModelObjectiveReadContext& context) {
        IntVar x = context.int_var(0), y = context.int_var(1);
        IntVar auxiliary = context.int_var(2);
        if (!x.assigned() || !y.assigned() || !auxiliary.assigned())
            throw std::invalid_argument("custom objective is not ready (x=" + std::to_string(x.assigned()) +
                                        ", y=" + std::to_string(y.assigned()) +
                                        ", auxiliary=" + std::to_string(auxiliary.assigned()) + ")");
        if (auxiliary.val() != 1)
            throw std::logic_error("custom objective lost its dependency");
        return {std::max(x.val(), y.val()), x.val() + y.val()};
    }

    Gecode::Model
    custom_objective_model(IntRef& x, IntRef& y, int comparison = 0) {
        Gecode::Model model;
        x = model.int_var(0, 6);
        y = model.int_var(0, 6);
        IntAux auxiliary = model.int_aux(1, 1);
        rel(model, x + y >= 7);
        branch(model, {x, y}, INT_VAR_NONE(), INT_VAL_MAX());
        ModelDependencies dependencies;
        dependencies.integers = {x, y, auxiliary};
        custom_objective(
            model, dependencies,
            [](ModelObjectivePruneContext& candidate, const ModelObjectiveReadContext& incumbent) {
                const CustomScore bound = custom_score(incumbent);
                Space& home = candidate.home();
                IntVar x = candidate.int_var(0), y = candidate.int_var(1);
                IntVar peak(home, 0, 6), total(home, 0, 12);
                max(home, x, y, peak);
                linear(home, IntVarArgs({x, y}), IRT_EQ, total);
                rel(home, IntVarArgs({peak, total}), IRT_LT, IntArgs({bound.first, bound.second}));
            },
            [comparison](const ModelObjectiveReadContext& candidate, const ModelObjectiveReadContext& incumbent) {
                if (comparison == 1)
                    return SpaceComparison::Incomparable;
                if (comparison == 2)
                    throw std::runtime_error("custom comparison failed");
                const CustomScore left = custom_score(candidate), right = custom_score(incumbent);
                if (left < right)
                    return SpaceComparison::Better;
                if (right < left)
                    return SpaceComparison::Worse;
                return SpaceComparison::Equivalent;
            });
        return model;
    }

    std::unique_ptr<ModelSpace>
    solved_custom_space(const CompiledModel& model, IntRef x, IntRef y, int xv, int yv) {
        auto space = model.root();
        rel(*space, space->var(x), IRT_EQ, xv);
        rel(*space, space->var(y), IRT_EQ, yv);
        if (space->status() != SS_SOLVED)
            throw std::logic_error("custom test solution is not solved");
        return space;
    }

    /// When the test keeps the objective's integer dependency explicitly.
    enum class KeepDependency { Before, After, Never };

    /// Check that branch groups whose members a custom objective retains
    /// read back in both the integer and the Boolean family.
    bool
    retains_custom_groups(ModelCompileLevel level, KeepDependency keep) {
        Gecode::Model model;
        IntAux auxiliary = model.int_aux(0, 1);
        IntAux unretained = model.int_aux(0, 1);
        BoolAux decision = model.bool_aux();
        branch(model, {auxiliary}, INT_VAR_NONE(), INT_VAL_MIN());
        branch(model, {auxiliary, unretained}, INT_VAR_NONE(), INT_VAL_MIN());
        branch(model, {unretained}, INT_VAR_NONE(), INT_VAL_MIN());
        branch(model, {decision}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        if (keep == KeepDependency::Before)
            (void)model.keep(auxiliary);
        ModelDependencies dependencies;
        dependencies.integers = {auxiliary};
        dependencies.booleans = {decision};
        custom_objective(
            model, dependencies, [](ModelObjectivePruneContext&, const ModelObjectiveReadContext&) {},
            [](const ModelObjectiveReadContext& left, const ModelObjectiveReadContext& right) {
                return left.int_var(0).val() == right.int_var(0).val() &&
                               left.bool_var(0).val() == right.bool_var(0).val()
                           ? SpaceComparison::Equivalent
                           : SpaceComparison::Incomparable;
            });
        if (keep == KeepDependency::After) {
            // The objective already retains the variable: keeping is a no-op.
            const auto revision = Inspector::revision(model);
            if (model.keep(auxiliary).id() != auxiliary.id() || Inspector::revision(model) != revision)
                return false;
        }
        const auto compiled = model.compile(level);
        const auto groups = compiled.variable_groups();
        const auto foreign = model.compile(level).variable_groups();
        if (groups.size() != 4 || foreign.size() != 4)
            return false;
        auto root = compiled.root();
        DFS<ModelSpace> search(root.get());
        std::vector<std::pair<int, int>> values;
        while (std::unique_ptr<ModelSpace> solution{search.next()}) {
            const auto integers = solution->int_values(groups[0]);
            const auto booleans = solution->bool_values(groups[3]);
            if (integers.size() != 1 || booleans.size() != 1 ||
                solution->compare(*solution) != SpaceComparison::Equivalent)
                return false;
            for (const auto& group : {groups[1], groups[2], foreign[0]}) {
                try {
                    (void)solution->int_values(group);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
            }
            try {
                (void)solution->bool_values(foreign[3]);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            values.emplace_back(integers[0], booleans[0]);
        }
        return values ==
               std::vector<std::pair<int, int>>({{0, 0}, {0, 1}, {0, 0}, {0, 1}, {1, 0}, {1, 1}, {1, 0}, {1, 1}});
    }

    /// A custom-objective prune callback that posts nothing
    void
    ignore_candidate(ModelObjectivePruneContext&, const ModelObjectiveReadContext&) {}

    /// A custom-objective comparison: equivalent when the first integer
    /// dependencies have the same minimum, otherwise incomparable
    SpaceComparison
    first_integer_minima_agree(const ModelObjectiveReadContext& left, const ModelObjectiveReadContext& right) {
        if (left.int_var(0).min() != right.int_var(0).min())
            return SpaceComparison::Incomparable;
        return SpaceComparison::Equivalent;
    }

    /// Branch groups that a custom objective retains read back
    class CustomObjectiveRetainedGroups : public Test::Base {
    public:
        CustomObjectiveRetainedGroups() : Test::Base("Model::Runtime::Objective::Custom::RetainedGroups") {}
        bool
        run() override {
            bool retention_ok = true;
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic})
                for (KeepDependency keep : {KeepDependency::Before, KeepDependency::After, KeepDependency::Never}) {
                    try {
                        if (!retains_custom_groups(level, keep))
                            return false;
                    } catch (const std::invalid_argument& error) {
                        olog << "objective group retention: level=" << static_cast<int>(level)
                             << " keep=" << static_cast<int>(keep) << ": " << error.what() << '\n';
                        retention_ok = false;
                    }
                }
            return retention_ok;
        }
    } custom_objective_retained_groups;

    /// Compiled custom objectives compare solutions and have no sense or value
    class CustomObjectiveCompare : public Test::Base {
    public:
        CustomObjectiveCompare() : Test::Base("Model::Runtime::Objective::Custom::Compare") {}
        bool
        run() override {
            IntRef x, y;
            CompiledModel compiled;
            {
                Gecode::Model model = custom_objective_model(x, y);
                // The test copies on purpose.
                // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
                Gecode::Model copy(model);
                compiled = copy.compile(ModelCompileLevel::Basic);
            }
            if (!compiled.has_objective())
                return false;
            try {
                (void)compiled.objective_sense();
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            auto open = compiled.root();
            try {
                (void)open->compare(*open);
                return false;
            } catch (const std::invalid_argument&) {
                // Expected
            }
            auto best = solved_custom_space(compiled, x, y, 3, 4);
            auto tie = solved_custom_space(compiled, x, y, 4, 3);
            auto worse = solved_custom_space(compiled, x, y, 2, 5);
            const int before = best->var(x).val();
            if (best->compare(*tie) != SpaceComparison::Equivalent ||
                best->compare(*worse) != SpaceComparison::Better || worse->compare(*best) != SpaceComparison::Worse ||
                best->var(x).val() != before || tie->var(y).val() != 3)
                return false;
            auto cloned = std::unique_ptr<ModelSpace>(best->clone());
            if (cloned->compare(*best) != SpaceComparison::Equivalent)
                return false;
            try {
                (void)best->objective_value();
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            return true;
        }
    } custom_objective_compare;

    /// Custom objectives under parallel, portfolio and engine-level search
    class CustomObjectiveParallelSearch : public Test::Base {
    public:
        CustomObjectiveParallelSearch() : Test::Base("Model::Runtime::Objective::Custom::ParallelSearch") {}
        bool
        run() override {
            IntRef x, y;
            const CompiledModel compiled = custom_objective_model(x, y).compile(ModelCompileLevel::Basic);
            auto open = compiled.root();
            auto best = solved_custom_space(compiled, x, y, 3, 4);
            Search::Options options;
            Search::FailStop stop(2);
            options.stop = &stop;
            options.threads = 4;
            BAB<ModelSpace> bounded(compiled.root().get(), options);
            std::unique_ptr<ModelSpace> last;
            for (;;) {
                if (ModelSpace* solution = bounded.next())
                    last.reset(solution);
                else if (bounded.end_reason() != Search::EndReason::Limit)
                    break;
                else
                    stop.limit(stop.limit() + 2);
            }
            if (!last || last->compare(*best) != SpaceComparison::Equivalent)
                return false;

            Search::Options asset;
            asset.threads = 1;
            asset.cutoff = Search::Cutoff::constant(100000);
            SEBs assets(2);
            assets[0] = bab<ModelSpace>(asset);
            assets[1] = rbs<ModelSpace, Gecode::BAB>(asset);
            Search::Options portfolio;
            portfolio.assets = 2;
            portfolio.threads = 2;
            PBS<ModelSpace, Gecode::BAB> mixed(compiled.root().get(), assets, portfolio);
            last.reset();
            while (ModelSpace* solution = mixed.next())
                last.reset(solution);
            if (!last || last->compare(*best) != SpaceComparison::Equivalent)
                return false;

            for (int mode : {1, 2}) {
                IntRef a, b;
                auto failing = custom_objective_model(a, b, mode).compile();
                auto incumbent = solved_custom_space(failing, a, b, 3, 4);
                auto incoming = solved_custom_space(failing, a, b, 2, 5);
                if (mode == 1) {
                    try {
                        (void)best->compare(*incumbent);
                        return false;
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                    try {
                        open->constrain(*incumbent);
                        return false;
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                }
                Search::Options parallel;
                parallel.threads = 2;
                Space* root = failing.root().release();
                std::unique_ptr<Search::Engine> engine(Search::make_bab_engine(root, parallel));
                delete root;
                engine->constrain(*incumbent);
                bool caught = false;
                try {
                    engine->constrain(*incoming);
                } catch (const Search::Incomparable&) {
                    caught = (mode == 1);
                } catch (const std::runtime_error&) {
                    caught = (mode == 2);
                }
                if (!caught)
                    return false;
            }
            return true;
        }
    } custom_objective_parallel_search;

    /// Custom objective dependencies: validation, ancestry, retention and every family
    class CustomObjectiveDependencies : public Test::Base {
    public:
        CustomObjectiveDependencies() : Test::Base("Model::Runtime::Objective::Custom::Dependencies") {}
        bool
        run() override {
            Gecode::Model source;
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            IntRef ancestor = source.int_var(0, 1);
            Gecode::Model child(source);
            IntRef later = source.int_var(2, 2);
            ModelDependencies dependencies;
            dependencies.integers = {later};
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            const std::uint64_t revision = Inspector::revision(child);
            try {
                custom_objective(child, dependencies, ModelObjectivePruneCallback(), first_integer_minima_agree);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (Inspector::revision(child) != revision)
                return false;
            try {
                custom_objective(child, dependencies, ignore_candidate, first_integer_minima_agree);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            dependencies.integers = {ancestor};
            custom_objective(child, dependencies, ignore_candidate, first_integer_minima_agree);
            auto ready = child.compile().root();
            auto peer = child.compile().root();
            if (ready->compare(*peer) != SpaceComparison::Equivalent || ready->var(ancestor).min() != 0 ||
                ready->var(ancestor).max() != 1 || peer->var(ancestor).min() != 0 || peer->var(ancestor).max() != 1)
                return false;
            try {
                custom_objective(child, dependencies, ignore_candidate, first_integer_minima_agree);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }

            CompiledModel retained_copy;
            IntRef copied_ref;
            {
                Gecode::Model source;
                IntAux auxiliary = source.int_aux(0, 1);
                branch(source, {auxiliary}, INT_VAR_NONE(), INT_VAL_MIN());
                Gecode::Model unretained_copy(source);
                ModelDependencies dependencies;
                dependencies.integers = {auxiliary};
                custom_objective(source, dependencies, ignore_candidate, first_integer_minima_agree);
                copied_ref = source.keep(auxiliary);
                Gecode::Model copy(source);
                retained_copy = copy.compile(ModelCompileLevel::Basic);
                const auto original = unretained_copy.compile(ModelCompileLevel::Basic);
                try {
                    (void)original.root()->int_values(original.variable_groups().front());
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
            }
            auto copied_root = retained_copy.root();
            rel(*copied_root, copied_root->var(copied_ref), IRT_EQ, 0);
            if (copied_root->status() != SS_SOLVED)
                return false;
            std::unique_ptr<ModelSpace> copied_clone(copied_root->clone());
            const auto copied_group = retained_copy.variable_groups().front();
            if (copied_clone->status() != SS_SOLVED || copied_root->int_values(copied_group) != std::vector<int>({0}) ||
                copied_clone->int_values(copied_group) != std::vector<int>({0}) ||
                copied_clone->var(copied_ref).val() != 0 ||
                copied_clone->compare(*copied_root) != SpaceComparison::Equivalent)
                return false;

            Gecode::Model typed;
            ModelDependencies typed_dependencies;
            typed_dependencies.booleans = {typed.bool_aux(1, 1)};
#ifdef GECODE_HAS_FLOAT_VARS
            typed_dependencies.floats = {typed.float_aux(2.0, 2.0)};
#endif
#ifdef GECODE_HAS_SET_VARS
            typed_dependencies.sets = {typed.set_aux(IntSet(1, 1), IntSet(1, 1), 1, 1)};
#endif
            custom_objective(typed, typed_dependencies, ignore_candidate,
                             [](const ModelObjectiveReadContext& left, const ModelObjectiveReadContext& right) {
                                 if (!left.bool_var(0).assigned() || !right.bool_var(0).assigned())
                                     throw std::invalid_argument("Boolean dependency unavailable");
#ifdef GECODE_HAS_FLOAT_VARS
                                 if (!left.float_var(0).assigned() || !right.float_var(0).assigned())
                                     throw std::invalid_argument("float dependency unavailable");
#endif
#ifdef GECODE_HAS_SET_VARS
                                 if (!left.set_var(0).assigned() || !right.set_var(0).assigned())
                                     throw std::invalid_argument("set dependency unavailable");
#endif
                                 return SpaceComparison::Equivalent;
                             });
            auto typed_space = typed.compile().root();
            return typed_space->compare(*typed_space) == SpaceComparison::Equivalent;
        }
    } custom_objective_dependencies;

    class DirectQueens : public Space {
    public:
        IntVarArray q;
        explicit DirectQueens(int n) : q(*this, n, 0, n - 1) {
            distinct(*this, IntArgs::create(n, 0, 1), q);
            distinct(*this, IntArgs::create(n, 0, -1), q);
            distinct(*this, q);
            branch(*this, q, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
        }
        DirectQueens(DirectQueens& s) : Space(s) {
            q.update(*this, s.q);
        }
        Space*
        copy() override {
            return new DirectQueens(*this);
        }
    };

    struct SearchResult {
        unsigned int solutions;
        unsigned long long nodes;
        unsigned long long fails;
    };

    SearchResult
    direct_queens(int n) {
        DFS<DirectQueens> search(std::make_unique<DirectQueens>(n).get());
        unsigned int solutions = 0;
        while (std::unique_ptr<DirectQueens> solution{search.next()})
            ++solutions;
        Search::Statistics statistics = search.statistics();
        return {solutions, statistics.node, statistics.fail};
    }

    /// Record n-queens with the constraints and branching of DirectQueens.
    Gecode::Model::IntRefArray
    post_queens(Gecode::Model& model, int n) {
        auto q = model.int_vars(static_cast<std::size_t>(n), 0, n - 1);
        std::vector<Gecode::Model::IntExpr> rising, falling;
        rising.reserve(n);
        falling.reserve(n);
        for (int i = 0; i < n; i++) {
            rising.emplace_back(q[i] + i);
            falling.emplace_back(q[i] - i);
        }
        distinct(model, rising);
        distinct(model, falling);
        distinct(model, q);
        branch(model, q, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
        return q;
    }

    SearchResult
    model_queens(int n) {
        Gecode::Model model;
        post_queens(model, n);
        CompiledModel compiled = std::move(model).compile(ModelCompileLevel::Direct);
        DFS<ModelSpace> search(compiled.root().get());
        unsigned int solutions = 0;
        while (std::unique_ptr<ModelSpace> solution{search.next()})
            ++solutions;
        Search::Statistics statistics = search.statistics();
        return {solutions, statistics.node, statistics.fail};
    }

    class QueensAgreement : public Test::Base {
    public:
        QueensAgreement() : Test::Base("Model::Runtime::Search::QueensAgreement") {}
        bool
        run() override {
            const SearchResult direct = direct_queens(8);
            const SearchResult model = model_queens(8);
            return direct.solutions == 92 && model.solutions == direct.solutions && model.nodes == direct.nodes &&
                   model.fails == direct.fails;
        }
    } queens_agreement;

    /// Return the sorted rows of q values over all solutions found by DFS.
    std::vector<std::vector<int>>
    queens_solutions(const CompiledModel& compiled, const Gecode::Model::IntRefArray& q, unsigned int threads) {
        Search::Options options;
        options.threads = threads;
        const std::unique_ptr<ModelSpace> root = compiled.root();
        DFS<ModelSpace> search(root.get(), options);
        std::vector<std::vector<int>> solutions;
        while (std::unique_ptr<ModelSpace> solution{search.next()}) {
            std::vector<int> row;
            for (IntRef queen : q)
                row.push_back(solution->var(queen).val());
            solutions.push_back(std::move(row));
        }
        std::ranges::sort(solutions);
        return solutions;
    }

    /// Parallel DFS on compiled roots finds exactly the sequential solutions.
    class ParallelDFS : public Test::Base {
    public:
        ParallelDFS() : Test::Base("Model::Runtime::Parallel::DFS") {}
        bool
        run() override {
            Gecode::Model model;
            const auto q = post_queens(model, 8);
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                const CompiledModel compiled = model.compile(level);
                const auto sequential = queens_solutions(compiled, q, 1);
                if (sequential.size() != 92)
                    return false;
                for (unsigned int threads : {4U, 8U})
                    if (queens_solutions(compiled, q, threads) != sequential) {
                        olog << "parallel DFS: level=" << static_cast<int>(level) << " threads=" << threads
                             << " differs from sequential\n";
                        return false;
                    }
            }
            return true;
        }
    } parallel_dfs;

    /// Distinct x and y in 0..4 with x+y>=5, ranked by (max(x,y),x+y).
    class ParallelRoots : public Test::Base {
        using Score = std::pair<int, int>;

        /// What one caller thread observes on its own roots.
        struct RootResult {
            unsigned int solutions;
            Score best;
            std::string rendered;
            bool
            operator==(const RootResult& other) const {
                return solutions == other.solutions && best == other.best && rendered == other.rendered;
            }
        };

        static Score
        score(const ModelDependencyView& context) {
            const IntVar x = context.int_var(0), y = context.int_var(1);
            if (!x.assigned() || !y.assigned())
                throw std::invalid_argument("parallel objective is not ready");
            return {std::max(x.val(), y.val()), x.val() + y.val()};
        }

        static void
        prune(ModelObjectivePruneContext& candidate, const ModelObjectiveReadContext& incumbent) {
            const Score bound = score(incumbent);
            Space& home = candidate.home();
            const IntVar x = candidate.int_var(0), y = candidate.int_var(1);
            IntVar peak(home, 0, 4), total(home, 0, 8);
            max(home, x, y, peak);
            linear(home, IntVarArgs({x, y}), IRT_EQ, total);
            rel(home, IntVarArgs({peak, total}), IRT_LT, IntArgs({bound.first, bound.second}));
        }

        static SpaceComparison
        compare(const ModelObjectiveReadContext& candidate, const ModelObjectiveReadContext& incumbent) {
            const Score left = score(candidate), right = score(incumbent);
            if (left < right)
                return SpaceComparison::Better;
            if (right < left)
                return SpaceComparison::Worse;
            return SpaceComparison::Equivalent;
        }

        /// Record the model; its propagator callback counts posts in \a posts.
        static Gecode::Model
        make(IntRef& x, IntRef& y, std::atomic<unsigned int>& posts) {
            Gecode::Model model;
            x = model.int_var(0, 4);
            y = model.int_var(0, 4);
            rel(model, x + y >= 5);
            branch(model, {x, y}, INT_VAR_NONE(), INT_VAL_MAX());
            ModelDependencies dependencies;
            dependencies.integers = {x, y};
            post(model, "distinct", dependencies, ModelPropagatorCallback([&posts](ModelPropagatorContext& context) {
                     posts.fetch_add(1, std::memory_order_relaxed);
                     rel(context.home(), context.int_var(0), IRT_NQ, context.int_var(1));
                 }));
            custom_objective(model, dependencies, prune, compare);
            output_callback(model, "score", dependencies, [](ModelOutputContext& context) {
                context.stream() << "max=" << std::max(context.int_value(0), context.int_value(1))
                                 << " sum=" << context.int_value(0) + context.int_value(1);
            });
            return model;
        }

        /// Count all solutions on one root and optimize on another, rendering
        /// the best solution through \a compiled.
        static RootResult
        solve(const CompiledModel& compiled, IntRef x, IntRef y) {
            RootResult result{0, {}, {}};
            const std::unique_ptr<ModelSpace> satisfaction = compiled.root();
            DFS<ModelSpace> all(satisfaction.get());
            while (std::unique_ptr<ModelSpace> solution{all.next()})
                ++result.solutions;
            Search::Options options;
            options.threads = 2;
            const std::unique_ptr<ModelSpace> optimization = compiled.root();
            BAB<ModelSpace> best(optimization.get(), options);
            std::unique_ptr<ModelSpace> last;
            while (ModelSpace* solution = best.next())
                last.reset(solution);
            if (!last)
                return result;
            result.best = {std::max(last->var(x).val(), last->var(y).val()), last->var(x).val() + last->var(y).val()};
            std::ostringstream rendered;
            compiled.render(rendered, *last);
            result.rendered = rendered.str();
            return result;
        }

    public:
        ParallelRoots() : Test::Base("Model::Runtime::Parallel::Roots") {}
        bool
        run() override {
            constexpr unsigned int callers = 4;
            std::atomic<unsigned int> posts(0);
            IntRef x, y;
            const CompiledModel compiled = make(x, y, posts).compile();
            std::vector<std::future<RootResult>> pending;
            pending.reserve(callers);
            for (unsigned int i = 0; i < callers; i++)
                pending.push_back(std::async(std::launch::async, solve, std::cref(compiled), x, y));
            // (2,3) and (3,2) tie at the optimum; render shows only the score.
            const RootResult expected{8, {3, 5}, "max=3 sum=5"};
            bool agree = true;
            for (std::future<RootResult>& result : pending)
                agree = (result.get() == expected) && agree;
            // Two roots per caller; clones never replay the propagator callback.
            return agree && posts.load() == 2 * callers;
        }
    } parallel_roots;

}} // namespace Test::Model

// STATISTICS: test-model-runtime
