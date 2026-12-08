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
 * Branching tests: selector parity with native branchers, branch
 * functions, assignment, symmetry and declared branch objects.
 */

#include <gecode/model.hh>
#include <gecode/model/records/element.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/model/driver.hh>
#include <gecode/minimodel.hh>
#include <gecode/driver.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <cmath>
#include <iomanip>
#include <atomic>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::branch_signal;
    using ModelSupport::BranchSignal;
    using ModelSupport::check;
    using ModelSupport::Inspector;
    using ModelSupport::same_signal;
    using ModelSupport::solution_count;

    class BranchArgumentShapes : public Test::Base {
        /// Return the first solution of a depth-first search of \a model.
        static std::unique_ptr<ModelSpace>
        first_solution(const Gecode::Model& model) {
            const std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Direct).root();
            DFS<ModelSpace> search(root.get());
            return std::unique_ptr<ModelSpace>(search.next());
        }
        /// Whether \a post throws ModelInvalidArgument and leaves \a model
        /// unchanged.
        template <class Post>
        static bool
        rejects_compound(Gecode::Model& model, Post post) {
            const auto revision = Inspector::revision(model);
            const auto count = model.operation_count();
            try {
                post();
            } catch (const ModelInvalidArgument&) {
                return Inspector::revision(model) == revision && model.operation_count() == count;
            }
            return false;
        }
        /// Whether integer branching over references and auxiliaries assigns
        /// each in the selected value order.
        static bool
        branches_integers() {
            Gecode::Model model;
            IntRef reference = model.int_var(0, 3);
            IntAux auxiliary = model.int_aux(0, 3);
            auto helpers = model.int_auxs(2, 0, 3);
            auto shown = model.int_vars(3, 0, 3);
            rel(model, shown[0] == auxiliary);
            rel(model, shown[1] == helpers[0]);
            rel(model, shown[2] == helpers[1]);
            branch(model, Gecode::Model::IntExprArgs{reference, auxiliary}, INT_VAR_NONE(), INT_VAL_MAX());
            branch(model, helpers, INT_VAR_NONE(), INT_VAL_MAX());
            const auto solution = first_solution(model);
            return solution && solution->values({reference}) == std::vector<int>({3}) &&
                   solution->values(shown) == std::vector<int>({3, 3, 3});
        }
        /// Whether a tie-break over a matrix row branches on that row only.
        static bool
        branches_tie_break_row() {
            Gecode::Model model;
            auto grid = model.matrix(model.int_vars(4, 0, 2), 2, 2);
            branch(model, grid.row(1), tiebreak(INT_VAR_SIZE_MIN(), INT_VAR_DEGREE_MAX()), INT_VAL_MAX());
            const auto compiled = model.compile(ModelCompileLevel::Direct);
            const auto groups = compiled.variable_groups();
            const auto solution = first_solution(model);
            return groups.size() == 1U && groups[0].variables.size() == 2U && solution &&
                   solution->values(grid.row(1)) == std::vector<int>({2, 2});
        }
        /// Whether Boolean branching over a matrix column and auxiliaries
        /// assigns each in the selected value order.
        static bool
        branches_booleans() {
            Gecode::Model model;
            auto board = model.matrix(model.bool_vars(4), 2, 2);
            auto helpers = model.bool_auxs(2);
            auto shown = model.bool_vars(2);
            rel(model, shown[0] == helpers[0]);
            rel(model, shown[1] == helpers[1]);
            branch(model, board.column(0), BOOL_VAR_NONE(), BOOL_VAL_MAX());
            branch(model, helpers, BOOL_VAR_NONE(), BOOL_VAL_MAX());
            branch(model, board.column(1), BOOL_VAR_NONE(), BOOL_VAL_MIN());
            const auto solution = first_solution(model);
            return solution && solution->values(board) == std::vector<unsigned char>({1, 0, 1, 0}) &&
                   solution->values(shown) == std::vector<unsigned char>({1, 1});
        }
#ifdef GECODE_HAS_SET_VARS
        /// Whether set branching over auxiliaries assigns them.
        static bool
        branches_sets() {
            Gecode::Model model;
            SetAux helper = model.set_aux(IntSet::empty, IntSet(1, 2));
            SetRef shown = model.set_var(IntSet::empty, IntSet(1, 2));
            rel(model, shown == helper);
            branch(model, std::vector<SetAux>{helper}, SET_VAR_NONE(), SET_VAL_MIN_INC());
            const auto solution = first_solution(model);
            if (!solution)
                return false;
            const std::vector<IntSet> values = solution->values({shown});
            return values.size() == 1U && values[0].size() == 2U && values[0].min() == 1 && values[0].max() == 2;
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        /// Whether float branching over auxiliaries narrows them.
        static bool
        branches_floats() {
            Gecode::Model model;
            auto helpers = model.float_auxs(1, 0.0, 1.0);
            FloatRef shown = model.float_var(0.0, 1.0);
            rel(model, shown == helpers[0]);
            branch(model, helpers, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MAX());
            const auto solution = first_solution(model);
            return solution && solution->values({shown})[0].min() > 0.5;
        }
#endif
        /// Whether every family rejects a compound entry without recording.
        static bool
        rejects_compound_entries() {
            Gecode::Model model;
            IntRef x = model.int_var(0, 3);
            IntAux helper = model.int_aux(0, 3);
            BoolRef b = model.bool_var();
            BoolAux flag = model.bool_aux();
            if (!rejects_compound(model, [&] { branch(model, {x, helper + 1}, INT_VAR_NONE(), INT_VAL_MIN()); }) ||
                !rejects_compound(model,
                                  [&] {
                                      branch(model, {x + helper}, tiebreak(INT_VAR_SIZE_MIN(), INT_VAR_DEGREE_MAX()),
                                             INT_VAL_MIN());
                                  }) ||
                !rejects_compound(model, [&] { assign(model, {helper, 2 * x}, INT_VAR_NONE(), INT_ASSIGN_MIN()); }) ||
                !rejects_compound(model, [&] { branch(model, x + 1, INT_VAL_MIN()); }) ||
                !rejects_compound(model, [&] { branch(model, {b, b && flag}, BOOL_VAR_NONE(), BOOL_VAL_MIN()); }) ||
                !rejects_compound(model, [&] { assign(model, {b, b || flag}, BOOL_VAR_NONE(), BOOL_ASSIGN_MIN()); }) ||
                !rejects_compound(model, [&] { branch(model, !b, BOOL_VAL_MIN()); }) ||
                !rejects_compound(model, [&] { assign(model, b && flag, BOOL_ASSIGN_MIN()); }))
                return false;
#ifdef GECODE_HAS_SET_VARS
            SetRef s = model.set_var(IntSet::empty, IntSet(1, 2));
            SetAux t = model.set_aux(IntSet::empty, IntSet(1, 2));
            if (!rejects_compound(model, [&] { branch(model, {s, s | t}, SET_VAR_NONE(), SET_VAL_MIN_INC()); }) ||
                !rejects_compound(model, [&] { assign(model, {s, s & t}, SET_VAR_NONE(), SET_ASSIGN_MIN_INC()); }) ||
                !rejects_compound(model, [&] { branch(model, s | t, SET_VAL_MIN_INC()); }) ||
                !rejects_compound(model, [&] { assign(model, s & t, SET_ASSIGN_MIN_INC()); }))
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            FloatRef f = model.float_var(0.0, 1.0);
            FloatAux g = model.float_aux(0.0, 1.0);
            return rejects_compound(model,
                                    [&] { branch(model, {f, g + f}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN()); }) &&
                   rejects_compound(model, [&] { assign(model, {f, g * f}, FLOAT_VAR_NONE(), FLOAT_ASSIGN_MIN()); }) &&
                   rejects_compound(model, [&] { branch(model, g + f, FLOAT_VAL_SPLIT_MIN()); }) &&
                   rejects_compound(model, [&] { assign(model, g * f, FLOAT_ASSIGN_MIN()); });
#else
            return true;
#endif
        }
        /// Whether empty integer and Boolean collections record a branching
        /// or assignment and empty set and float collections record none.
        static bool
        records_empty_collections() {
            Gecode::Model model;
            const auto count = model.operation_count();
            branch(model, Gecode::Model::IntExprArgs(), INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, Gecode::Model::BoolExprArgs(), BOOL_VAR_NONE(), BOOL_VAL_MIN());
            assign(model, Gecode::Model::BoolExprArgs(), BOOL_VAR_NONE(), BOOL_ASSIGN_MIN());
            if (model.operation_count() != count + 3)
                return false;
#ifdef GECODE_HAS_SET_VARS
            branch(model, Gecode::Model::SetExprArgs(), SET_VAR_NONE(), SET_VAL_MIN_INC());
            assign(model, Gecode::Model::SetExprArgs(), SET_VAR_NONE(), SET_ASSIGN_MIN_INC());
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            branch(model, Gecode::Model::FloatExprArgs(), FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
            assign(model, Gecode::Model::FloatExprArgs(), FLOAT_VAR_NONE(), FLOAT_ASSIGN_MIN());
#endif
            return model.operation_count() == count + 3;
        }

    public:
        BranchArgumentShapes() : Test::Base("Model::Runtime::Branching::ArgumentShapes") {}
        bool
        run() override {
            return check(branches_integers(), "integer branch shapes") &&
                   check(branches_tie_break_row(), "integer tie-break over a row") &&
                   check(branches_booleans(), "Boolean branch shapes") &&
#ifdef GECODE_HAS_SET_VARS
                   check(branches_sets(), "set branch over auxiliaries") &&
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                   check(branches_floats(), "float branch over auxiliaries") &&
#endif
                   check(rejects_compound_entries(), "compound branch entries") &&
                   check(records_empty_collections(), "empty branch collections");
        }
    } branch_argument_shapes;

    class DirectStatelessIntBranch : public Space {
    public:
        IntVarArray variables;
        IntVarArray auxiliaries;
        DirectStatelessIntBranch(IntVarBranch variable_selection, const IntValBranch& value_selection)
            : variables(*this, 6), auxiliaries(*this, 12, 0, 100) {
            variables[0] = IntVar(*this, 0, 100);
            variables[1] = IntVar(*this, 10, 11);
            variables[2] = IntVar(*this, 20, 100);
            variables[3] = IntVar(*this, 30, 32);
            variables[4] = IntVar(*this, 40, 100);
            variables[5] = IntVar(*this, 50, 100);
            for (int value = 41; value < 50; value++)
                rel(*this, variables[4], IRT_NQ, value);
            for (int value = 91; value < 100; value++)
                rel(*this, variables[5], IRT_NQ, value);
            for (int i = 0; i < 10; i++)
                rel(*this, variables[2], IRT_NQ, auxiliaries[i]);
            for (int i = 10; i < 12; i++)
                rel(*this, variables[3], IRT_NQ, auxiliaries[i]);
            branch(*this, variables, std::move(variable_selection), value_selection);
        }
        DirectStatelessIntBranch(DirectStatelessIntBranch& s) : Space(s) {
            variables.update(*this, s.variables);
            auxiliaries.update(*this, s.auxiliaries);
        }
        Space*
        copy() override {
            return new DirectStatelessIntBranch(*this);
        }
    };

    std::vector<IntRef>
    stateless_int_model(Gecode::Model& model) {
        std::vector<IntRef> variables = {model.int_var(0, 100), model.int_var(10, 11),  model.int_var(20, 100),
                                         model.int_var(30, 32), model.int_var(40, 100), model.int_var(50, 100)};
        std::vector<IntRef> auxiliaries;
        auxiliaries.reserve(12);
        for (int i = 0; i < 12; i++)
            auxiliaries.push_back(model.int_var(0, 100));
        for (int value = 41; value < 50; value++)
            rel(model, variables[4] != value);
        for (int value = 91; value < 100; value++)
            rel(model, variables[5] != value);
        for (int i = 0; i < 10; i++)
            rel(model, variables[2] != auxiliaries[i]);
        for (int i = 10; i < 12; i++)
            rel(model, variables[3] != auxiliaries[i]);
        return variables;
    }

    class DirectSharedRandomBranch : public Space {
    public:
        IntVarArray variables;
        explicit DirectSharedRandomBranch(unsigned int seed) : variables(*this, 6, 0, 1) {
            Rnd random(seed);
            IntVarArgs first(3), second(3);
            for (int i = 0; i < 3; i++) {
                first[i] = variables[i];
                second[i] = variables[i + 3];
            }
            branch(*this, first, INT_VAR_RND(random), INT_VAL_MIN());
            branch(*this, second, INT_VAR_RND(random), INT_VAL_MIN());
        }
        DirectSharedRandomBranch(DirectSharedRandomBranch& s) : Space(s) {
            variables.update(*this, s.variables);
        }
        Space*
        copy() override {
            return new DirectSharedRandomBranch(*this);
        }
    };

    class RandomBranchSelectors : public Test::Base {
        static BranchSignal
        commit_first(Space& space) {
            if (space.status() != SS_BRANCH)
                return {-1, 0, {}};
            const Choice* choice = space.choice();
            const auto& selected = static_cast<const PosValChoice<int>&>(*choice);
            std::ostringstream alternative;
            space.print(*choice, 0, alternative);
            const BranchSignal signal{selected.pos().pos, selected.val(), alternative.str()};
            space.commit(*choice, 0);
            delete choice;
            return signal;
        }

        /// Model lowering of random selectors matches native posting, also for
        /// clones. A copy of an Rnd no longer shares its stream.
        static bool
        preserves_shared_streams() {
            for (unsigned int seed : {1U, 17U, 31U}) {
                Gecode::Model model;
                auto variables = model.int_vars(6, 0, 1);
                Rnd random(seed);
                branch(model, {variables[0], variables[1], variables[2]}, INT_VAR_RND(random), INT_VAL_MIN());
                branch(model, {variables[3], variables[4], variables[5]}, INT_VAR_RND(random), INT_VAL_MIN());
                seed_flatzinc_random(model, random);
                Gecode::Model copied = model;
                const auto compiled = model.compile(ModelCompileLevel::Direct);
                const auto repeated = model.compile(ModelCompileLevel::Full);
                const auto copy_compiled = copied.compile(ModelCompileLevel::Full);
                auto first = compiled.root();
                auto second = repeated.root();
                auto copy_root = copy_compiled.root();
                DirectSharedRandomBranch direct(seed), independent(seed), copy_direct(seed);
                for (int i = 0; i < 6; i++) {
                    const auto expected = commit_first(direct);
                    if (!same_signal(expected, commit_first(*first)))
                        return false;
                    // Advancing one root must not consume the other's stream.
                    if (i % 2 == 0 && !same_signal(commit_first(independent), commit_first(*second)))
                        return false;
                    if (!same_signal(commit_first(copy_direct), commit_first(*copy_root)))
                        return false;
                }
                for (int i = 0; i < 3; i++)
                    if (!same_signal(commit_first(independent), commit_first(*second)))
                        return false;
                if (first->status() != SS_SOLVED || second->status() != SS_SOLVED || copy_root->status() != SS_SOLVED)
                    return false;

                DirectSharedRandomBranch parent(seed);
                auto model_parent = compiled.root();
                if (parent.status() != SS_BRANCH || model_parent->status() != SS_BRANCH)
                    return false;
                std::unique_ptr<DirectSharedRandomBranch> direct_clone(parent.clone());
                std::unique_ptr<ModelSpace> model_clone(model_parent->clone());
                for (int i = 0; i < 8; i++) {
                    const auto parent_signal = branch_signal(parent);
                    const auto clone_signal = branch_signal(*direct_clone);
                    if (!same_signal(parent_signal, branch_signal(*model_parent)) ||
                        !same_signal(clone_signal, branch_signal(*model_clone)))
                        return false;
                }

                Search::Options options;
                options.clone = false;
                DFS<DirectSharedRandomBranch> direct_search(new DirectSharedRandomBranch(seed), options);
                DFS<ModelSpace> model_search(compiled.root().release(), options);
                unsigned int count = 0;
                while (std::unique_ptr<DirectSharedRandomBranch> solution{direct_search.next()}) {
                    std::unique_ptr<ModelSpace> modeled(model_search.next());
                    if (!modeled)
                        return false;
                    for (int i = 0; i < 6; i++)
                        if (solution->variables[i].val() != modeled->var(variables[i]).val())
                            return false;
                    count++;
                }
                std::unique_ptr<ModelSpace> extra(model_search.next());
                if (extra || count != 64 || direct_search.end_reason() == Search::EndReason::Limit ||
                    model_search.end_reason() == Search::EndReason::Limit)
                    return false;
            }
            return true;
        }

        static bool
        rejects_unseeded_random() {
            Gecode::Model model;
            auto variable = model.int_var(0, 1);
            branch(model, "unseeded-random", {{variable}},
                   ModelBrancherCallback([](ModelBrancherContext& context) { (void)flatzinc_random(context); }));
            try {
                (void)model.compile(ModelCompileLevel::Direct).root();
            } catch (const ModelInvalidState& error) {
                return std::string(error.what()) ==
                       "flatzinc_random(Model): model was not seeded with seed_flatzinc_random";
            }
            return false;
        }

    public:
        RandomBranchSelectors() : Test::Base("Model::Runtime::Branching::RandomSelectors") {}
        bool
        run() override {
            Rnd advanced(41);
            (void)advanced(100);
            Rnd shared = advanced;
            const Rnd captured = shared;
            Gecode::Model captured_model;
            std::vector<IntRef> captured_variables = stateless_int_model(captured_model);
            branch(captured_model, captured_variables, INT_VAR_RND(shared), INT_VAL_MIN());
            // The model keeps the state at recording, not later draws.
            (void)shared(100);
            DirectStatelessIntBranch captured_direct(INT_VAR_RND(captured), INT_VAL_MIN());
            std::unique_ptr<ModelSpace> captured_root = captured_model.compile(ModelCompileLevel::Full).root();
            return same_signal(branch_signal(captured_direct), branch_signal(*captured_root)) &&
                   preserves_shared_streams() && rejects_unseeded_random();
        }
    } random_branch_selectors;

    /**
     * Branchings that Model accepts search as native posting does: the same
     * solutions in the same order and the same node and fail counts. A split
     * case posts the selectors twice, over two halves of the variables, so
     * the two branchings share each generator.
     */
    template <class VarBranch, class ValBranch, class Var>
    struct SelectorCase {
        TieBreak<VarBranch> variables;
        ValBranch values;
        bool split = false;
        BranchTraits<Var>::Filter filter = nullptr;
        VarValPrint<Var, typename BranchTraits<Var>::ValType> print = nullptr;
    };

    /// Post \a c as one branching over \a x, or as two over its halves.
    template <class Home, class Variables, class Case>
    void
    post_selector_case(Home& home, const Variables& first, const Variables& second, const Variables& all,
                       const Case& c) {
        if (!c.split) {
            branch(home, all, c.variables, c.values, c.filter, c.print);
            return;
        }
        branch(home, first, c.variables, c.values, c.filter, c.print);
        branch(home, second, c.variables, c.values, c.filter, c.print);
    }

    template <class Ref>
    std::vector<Ref>
    first_half(const std::vector<Ref>& x) {
        return {x.begin(), x.begin() + static_cast<std::ptrdiff_t>(x.size() / 2)};
    }

    template <class Ref>
    std::vector<Ref>
    second_half(const std::vector<Ref>& x) {
        return {x.begin() + static_cast<std::ptrdiff_t>(x.size() / 2), x.end()};
    }

    struct IntSelectorFamily {
        /// An integer case posts \a assignment instead of \a values when set,
        /// and with \a scalar on the first variable before the branching.
        struct Case : SelectorCase<IntVarBranch, IntValBranch, IntVar> {
            std::optional<IntAssign> assignment;
            bool scalar = false;
        };
        class Native : public Space {
        public:
            IntVarArray x;
            Native() : x(*this, 4) {
                x[0] = IntVar(*this, 0, 4);
                x[1] = IntVar(*this, 1, 3);
                x[2] = IntVar(*this, 0, 2);
                x[3] = IntVar(*this, 2, 5);
                distinct(*this, x);
                linear(*this, IntArgs({1, 1, -1}), IntVarArgs({x[0], x[1], x[3]}), IRT_NQ, 0);
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static std::vector<IntRef>
        build(Gecode::Model& model) {
            std::vector<IntRef> x = {model.int_var(0, 4), model.int_var(1, 3), model.int_var(0, 2),
                                     model.int_var(2, 5)};
            distinct(model, x);
            linear(model, IntArgs({1, 1, -1}), {x[0], x[1], x[3]}, IRT_NQ, 0);
            return x;
        }
        static void
        post(Native& home, const Case& c) {
            if (c.scalar && c.assignment) {
                assign(home, home.x[0], *c.assignment, c.print);
                branch(home, home.x, c.variables, c.values);
            } else if (c.assignment) {
                assign(home, home.x, c.variables, *c.assignment, c.filter, c.print);
            } else {
                post_selector_case(home, home.x.slice(0, 1, 2), home.x.slice(2, 1, 2), IntVarArgs(home.x), c);
            }
        }
        static void
        post(Gecode::Model& model, const std::vector<IntRef>& x, const Case& c) {
            if (c.scalar && c.assignment) {
                assign(model, x[0], *c.assignment, c.print);
                branch(model, x, c.variables, c.values);
            } else if (c.assignment) {
                assign(model, x, c.variables, *c.assignment, c.filter, c.print);
            } else {
                post_selector_case(model, first_half(x), second_half(x), x, c);
            }
        }
        static std::string
        text(const Native& s) {
            std::ostringstream out;
            for (IntVar v : s.x)
                out << v << ' ';
            return out.str();
        }
        static std::string
        text(const ModelSpace& s, const std::vector<IntRef>& x) {
            std::ostringstream out;
            for (IntRef v : x)
                out << s.var(v) << ' ';
            return out.str();
        }
    };

    struct BoolSelectorFamily {
        using Case = SelectorCase<BoolVarBranch, BoolValBranch, BoolVar>;
        class Native : public Space {
        public:
            BoolVarArray x;
            Native() : x(*this, 6, 0, 1) {
                clause(*this, BOT_OR, BoolVarArgs({x[0], x[1]}), BoolVarArgs(), 1);
                clause(*this, BOT_OR, BoolVarArgs({x[1], x[2], x[3]}), BoolVarArgs({x[4]}), 1);
                linear(*this, x, IRT_LQ, 3);
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static std::vector<BoolRef>
        build(Gecode::Model& model) {
            std::vector<BoolRef> x;
            x.reserve(6);
            for (int i = 0; i < 6; i++)
                x.push_back(model.bool_var());
            clause(model, BOT_OR, {x[0], x[1]}, {}, 1);
            clause(model, BOT_OR, {x[1], x[2], x[3]}, {x[4]}, 1);
            linear(model, x, IRT_LQ, 3);
            return x;
        }
        static void
        post(Native& home, const Case& c) {
            post_selector_case(home, home.x.slice(0, 1, 3), home.x.slice(3, 1, 3), BoolVarArgs(home.x), c);
        }
        static void
        post(Gecode::Model& model, const std::vector<BoolRef>& x, const Case& c) {
            post_selector_case(model, first_half(x), second_half(x), x, c);
        }
        static std::string
        text(const Native& s) {
            std::ostringstream out;
            for (BoolVar v : s.x)
                out << v;
            return out.str();
        }
        static std::string
        text(const ModelSpace& s, const std::vector<BoolRef>& x) {
            std::ostringstream out;
            for (BoolRef v : x)
                out << s.var(v);
            return out.str();
        }
    };
#ifdef GECODE_HAS_SET_VARS

    struct SetSelectorFamily {
        using Case = SelectorCase<SetVarBranch, SetValBranch, SetVar>;
        class Native : public Space {
        public:
            SetVarArray x;
            Native() : x(*this, 4) {
                x[0] = SetVar(*this, IntSet::empty, IntSet(0, 3), 1, 2);
                x[1] = SetVar(*this, IntSet::empty, IntSet(0, 4), 0, 3);
                x[2] = SetVar(*this, IntSet::empty, IntSet(1, 3), 1, 3);
                x[3] = SetVar(*this, IntSet(2, 2), IntSet(0, 2), 1, 2);
                rel(*this, x[0], SRT_DISJOINT, x[1]);
                rel(*this, x[1], SRT_DISJOINT, x[2]);
                rel(*this, x[2], SRT_SUP, x[3]);
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static std::vector<SetRef>
        build(Gecode::Model& model) {
            std::vector<SetRef> x = {
                model.set_var(IntSet::empty, IntSet(0, 3), 1, 2), model.set_var(IntSet::empty, IntSet(0, 4), 0, 3),
                model.set_var(IntSet::empty, IntSet(1, 3), 1, 3), model.set_var(IntSet(2, 2), IntSet(0, 2), 1, 2)};
            rel(model, x[0], SRT_DISJOINT, x[1]);
            rel(model, x[1], SRT_DISJOINT, x[2]);
            rel(model, x[2], SRT_SUP, x[3]);
            return x;
        }
        static void
        post(Native& home, const Case& c) {
            post_selector_case(home, home.x.slice(0, 1, 2), home.x.slice(2, 1, 2), SetVarArgs(home.x), c);
        }
        static void
        post(Gecode::Model& model, const std::vector<SetRef>& x, const Case& c) {
            post_selector_case(model, first_half(x), second_half(x), x, c);
        }
        static std::string
        text(const Native& s) {
            std::ostringstream out;
            for (SetVar v : s.x)
                out << v << ' ';
            return out.str();
        }
        static std::string
        text(const ModelSpace& s, const std::vector<SetRef>& x) {
            std::ostringstream out;
            for (SetRef v : x)
                out << s.var(v) << ' ';
            return out.str();
        }
    };
#endif
#ifdef GECODE_HAS_FLOAT_VARS

    struct FloatSelectorFamily {
        using Case = SelectorCase<FloatVarBranch, FloatValBranch, FloatVar>;
        /// Return the float \a steps representable values above 1.
        static double
        above_one(int steps) {
            double value = 1.0;
            for (int i = 0; i < steps; i++)
                value = std::nextafter(value, 2.0);
            return value;
        }
        class Native : public Space {
        public:
            FloatVarArray x;
            Native() : x(*this, 4) {
                x[0] = FloatVar(*this, 1.0, above_one(12));
                x[1] = FloatVar(*this, 1.0, above_one(4));
                x[2] = FloatVar(*this, 1.0, above_one(8));
                x[3] = FloatVar(*this, 1.0, above_one(6));
                rel(*this, x[0], FRT_GQ, x[1]);
                rel(*this, x[2], FRT_LQ, x[0]);
                rel(*this, x[3], FRT_GQ, x[1]);
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static std::vector<FloatRef>
        build(Gecode::Model& model) {
            std::vector<FloatRef> x = {model.float_var(1.0, above_one(12)), model.float_var(1.0, above_one(4)),
                                       model.float_var(1.0, above_one(8)), model.float_var(1.0, above_one(6))};
            rel(model, x[0], FRT_GQ, x[1]);
            rel(model, x[2], FRT_LQ, x[0]);
            rel(model, x[3], FRT_GQ, x[1]);
            return x;
        }
        static void
        post(Native& home, const Case& c) {
            post_selector_case(home, home.x.slice(0, 1, 2), home.x.slice(2, 1, 2), FloatVarArgs(home.x), c);
        }
        static void
        post(Gecode::Model& model, const std::vector<FloatRef>& x, const Case& c) {
            post_selector_case(model, first_half(x), second_half(x), x, c);
        }
        static void
        write(std::ostream& out, const FloatVar& x) {
            out << std::hexfloat << x.min() << ',' << x.max() << ' ';
        }
        static std::string
        text(const Native& s) {
            std::ostringstream out;
            for (FloatVar v : s.x)
                write(out, v);
            return out.str();
        }
        static std::string
        text(const ModelSpace& s, const std::vector<FloatRef>& x) {
            std::ostringstream out;
            for (FloatRef v : x)
                write(out, s.var(v));
            return out.str();
        }
    };
#endif

    /**
     * Whether the Model branching of \a c searches as its native posting does,
     * over at most a fixed number of solutions. Only O0 keeps the constraints
     * as posted; higher levels may reformulate them, for example as a table.
     */
    template <class Family>
    bool
    same_selector_search(const typename Family::Case& c) {
        auto native = std::make_unique<typename Family::Native>();
        Family::post(*native, c);
        Gecode::Model model;
        const auto x = Family::build(model);
        Family::post(model, x, c);
        CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
        DFS<typename Family::Native> native_search(native.get());
        DFS<ModelSpace> model_search(compiled.root().get());
        for (int i = 0; i < 64; i++) {
            std::unique_ptr<typename Family::Native> expected(native_search.next());
            std::unique_ptr<ModelSpace> actual(model_search.next());
            if (!expected || !actual) {
                if (expected || actual)
                    return false;
                break;
            }
            if (Family::text(*expected) != Family::text(*actual, x))
                return false;
        }
        const Search::Statistics expected = native_search.statistics();
        const Search::Statistics actual = model_search.statistics();
        return expected.node == actual.node && expected.fail == actual.fail;
    }

    /// Whether every case of \a cases searches as native posting does.
    template <class Family, std::size_t n>
    bool
    same_selector_searches(const typename Family::Case (&cases)[n], const char* family) {
        for (std::size_t i = 0; i < n; i++)
            if (!same_selector_search<Family>(cases[i])) {
                std::cerr << family << " selector case " << i << " differs from native posting\n";
                return false;
            }
        return true;
    }

    /// Whether posting runs \a post and throws ModelInvalidArgument naming \a expected.
    template <class Post>
    bool
    rejects_selector(Post post, const char* expected) {
        try {
            post();
        } catch (const ModelInvalidArgument& error) {
            return std::string(error.what()).contains(expected);
        }
        return false;
    }

    class NativeSelectorParity : public Test::Base {
        static bool
        int_selectors() {
            using Case = IntSelectorFamily::Case;
            const Rnd r(7);
            const Case cases[] = {
                {{INT_VAR_NONE(), INT_VAL_MIN()}},
                {{INT_VAR_RND(r), INT_VAL_MIN()}},
                {{INT_VAR_DEGREE_MIN(), INT_VAL_MIN()}},
                {{INT_VAR_DEGREE_MAX(), INT_VAL_MIN()}},
                {{INT_VAR_AFC_MIN(0.9), INT_VAL_MIN()}},
                {{INT_VAR_AFC_MAX(0.8), INT_VAL_MIN()}},
                {{INT_VAR_ACTION_MIN(0.9), INT_VAL_MIN()}},
                {{INT_VAR_ACTION_MAX(0.8), INT_VAL_MIN()}},
                {{INT_VAR_CHB_MIN(), INT_VAL_MIN()}},
                {{INT_VAR_CHB_MAX(), INT_VAL_MIN()}},
                {{INT_VAR_MIN_MIN(), INT_VAL_MIN()}},
                {{INT_VAR_MIN_MAX(), INT_VAL_MIN()}},
                {{INT_VAR_MAX_MIN(), INT_VAL_MIN()}},
                {{INT_VAR_MAX_MAX(), INT_VAL_MIN()}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_MIN()}},
                {{INT_VAR_SIZE_MAX(), INT_VAL_MIN()}},
                {{INT_VAR_DEGREE_SIZE_MIN(), INT_VAL_MIN()}},
                {{INT_VAR_DEGREE_SIZE_MAX(), INT_VAL_MIN()}},
                {{INT_VAR_AFC_SIZE_MIN(0.9), INT_VAL_MIN()}},
                {{INT_VAR_AFC_SIZE_MAX(0.8), INT_VAL_MIN()}},
                {{INT_VAR_ACTION_SIZE_MIN(0.9), INT_VAL_MIN()}},
                {{INT_VAR_ACTION_SIZE_MAX(0.8), INT_VAL_MIN()}},
                {{INT_VAR_CHB_SIZE_MIN(), INT_VAL_MIN()}},
                {{INT_VAR_CHB_SIZE_MAX(), INT_VAL_MIN()}},
                {{INT_VAR_REGRET_MIN_MIN(), INT_VAL_MIN()}},
                {{INT_VAR_REGRET_MIN_MAX(), INT_VAL_MIN()}},
                {{INT_VAR_REGRET_MAX_MIN(), INT_VAL_MIN()}},
                {{INT_VAR_REGRET_MAX_MAX(), INT_VAL_MIN()}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_MED()}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_MAX()}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_RND(r)}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_SPLIT_MIN()}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_SPLIT_MAX()}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_RANGE_MIN()}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_RANGE_MAX()}},
                {{INT_VAR_SIZE_MIN(), INT_VALUES_MIN()}},
                {{INT_VAR_SIZE_MIN(), INT_VALUES_MAX()}},
                {{tiebreak(INT_VAR_DEGREE_MAX(), INT_VAR_CHB_MIN(), INT_VAR_MIN_MIN()), INT_VAL_MAX()}},
                {{tiebreak(INT_VAR_AFC_MAX(0.9), INT_VAR_ACTION_MIN(0.8), INT_VAR_SIZE_MAX(), INT_VAR_RND(r)),
                  INT_VAL_RND(r)}},
                {{tiebreak(INT_VAR_SIZE_MIN(), INT_VAR_NONE(), INT_VAR_DEGREE_MAX()), INT_VALUES_MIN()}},
                {{INT_VAR_RND(r), INT_VAL_RND(r), true}},
                {{tiebreak(INT_VAR_SIZE_MAX(), INT_VAR_AFC_MIN(0.7), INT_VAR_MAX_MAX()), INT_VAL_MIN()},
                 INT_ASSIGN_MED()},
                {{INT_VAR_ACTION_MAX(0.9), INT_VAL_MIN()}, INT_ASSIGN_RND(r)},
            };
            return same_selector_searches<IntSelectorFamily>(cases, "integer");
        }

        static bool
        bool_selectors() {
            using Case = BoolSelectorFamily::Case;
            const Rnd r(11);
            const Case cases[] = {
                {BOOL_VAR_NONE(), BOOL_VAL_MIN()},
                {BOOL_VAR_RND(r), BOOL_VAL_MIN()},
                {BOOL_VAR_DEGREE_MIN(), BOOL_VAL_MIN()},
                {BOOL_VAR_DEGREE_MAX(), BOOL_VAL_MIN()},
                {BOOL_VAR_AFC_MIN(0.9), BOOL_VAL_MIN()},
                {BOOL_VAR_AFC_MAX(0.8), BOOL_VAL_MIN()},
                {BOOL_VAR_ACTION_MIN(0.9), BOOL_VAL_MIN()},
                {BOOL_VAR_ACTION_MAX(0.8), BOOL_VAL_MIN()},
                {BOOL_VAR_CHB_MIN(), BOOL_VAL_MIN()},
                {BOOL_VAR_CHB_MAX(), BOOL_VAL_MIN()},
                {BOOL_VAR_DEGREE_MAX(), BOOL_VAL_MAX()},
                {BOOL_VAR_DEGREE_MAX(), BOOL_VAL_RND(r)},
                {tiebreak(BOOL_VAR_DEGREE_MAX(), BOOL_VAR_CHB_MAX(), BOOL_VAR_AFC_MIN(0.9)), BOOL_VAL_MAX()},
                {tiebreak(BOOL_VAR_ACTION_MAX(0.8), BOOL_VAR_DEGREE_MIN(), BOOL_VAR_AFC_MAX(0.7), BOOL_VAR_RND(r)),
                 BOOL_VAL_RND(r)},
                {BOOL_VAR_RND(r), BOOL_VAL_RND(r), true},
            };
            return same_selector_searches<BoolSelectorFamily>(cases, "Boolean");
        }

#ifdef GECODE_HAS_SET_VARS
        static bool
        set_selectors() {
            using Case = SetSelectorFamily::Case;
            const Rnd r(13);
            const Case cases[] = {
                {SET_VAR_NONE(), SET_VAL_MIN_INC()},
                {SET_VAR_RND(r), SET_VAL_MIN_INC()},
                {SET_VAR_DEGREE_MIN(), SET_VAL_MIN_INC()},
                {SET_VAR_DEGREE_MAX(), SET_VAL_MIN_INC()},
                {SET_VAR_AFC_MIN(0.9), SET_VAL_MIN_INC()},
                {SET_VAR_AFC_MAX(0.8), SET_VAL_MIN_INC()},
                {SET_VAR_ACTION_MIN(0.9), SET_VAL_MIN_INC()},
                {SET_VAR_ACTION_MAX(0.8), SET_VAL_MIN_INC()},
                {SET_VAR_CHB_MIN(), SET_VAL_MIN_INC()},
                {SET_VAR_CHB_MAX(), SET_VAL_MIN_INC()},
                {SET_VAR_MIN_MIN(), SET_VAL_MIN_INC()},
                {SET_VAR_MIN_MAX(), SET_VAL_MIN_INC()},
                {SET_VAR_MAX_MIN(), SET_VAL_MIN_INC()},
                {SET_VAR_MAX_MAX(), SET_VAL_MIN_INC()},
                {SET_VAR_SIZE_MIN(), SET_VAL_MIN_INC()},
                {SET_VAR_SIZE_MAX(), SET_VAL_MIN_INC()},
                {SET_VAR_DEGREE_SIZE_MIN(), SET_VAL_MIN_INC()},
                {SET_VAR_DEGREE_SIZE_MAX(), SET_VAL_MIN_INC()},
                {SET_VAR_AFC_SIZE_MIN(0.9), SET_VAL_MIN_INC()},
                {SET_VAR_AFC_SIZE_MAX(0.8), SET_VAL_MIN_INC()},
                {SET_VAR_ACTION_SIZE_MIN(0.9), SET_VAL_MIN_INC()},
                {SET_VAR_ACTION_SIZE_MAX(0.8), SET_VAL_MIN_INC()},
                {SET_VAR_CHB_SIZE_MIN(), SET_VAL_MIN_INC()},
                {SET_VAR_CHB_SIZE_MAX(), SET_VAL_MIN_INC()},
                {SET_VAR_SIZE_MIN(), SET_VAL_MIN_EXC()},
                {SET_VAR_SIZE_MIN(), SET_VAL_MED_INC()},
                {SET_VAR_SIZE_MIN(), SET_VAL_MED_EXC()},
                {SET_VAR_SIZE_MIN(), SET_VAL_MAX_INC()},
                {SET_VAR_SIZE_MIN(), SET_VAL_MAX_EXC()},
                {SET_VAR_SIZE_MIN(), SET_VAL_RND_INC(r)},
                {SET_VAR_SIZE_MIN(), SET_VAL_RND_EXC(r)},
                {tiebreak(SET_VAR_DEGREE_MAX(), SET_VAR_CHB_SIZE_MIN(), SET_VAR_MIN_MAX()), SET_VAL_MAX_EXC()},
                {tiebreak(SET_VAR_AFC_SIZE_MAX(0.9), SET_VAR_ACTION_MIN(0.8), SET_VAR_SIZE_MAX(), SET_VAR_RND(r)),
                 SET_VAL_RND_INC(r)},
                {SET_VAR_RND(r), SET_VAL_RND_EXC(r), true},
            };
            return same_selector_searches<SetSelectorFamily>(cases, "set");
        }

#endif
#ifdef GECODE_HAS_FLOAT_VARS
        static bool
        float_selectors() {
            using Case = FloatSelectorFamily::Case;
            const Rnd r(17);
            const Case cases[] = {
                {FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_RND(r), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_DEGREE_MIN(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_DEGREE_MAX(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_AFC_MIN(0.9), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_AFC_MAX(0.8), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_ACTION_MIN(0.9), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_ACTION_MAX(0.8), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_CHB_MIN(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_CHB_MAX(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_MIN_MIN(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_MIN_MAX(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_MAX_MIN(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_MAX_MAX(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_SIZE_MIN(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_SIZE_MAX(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_DEGREE_SIZE_MIN(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_DEGREE_SIZE_MAX(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_AFC_SIZE_MIN(0.9), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_AFC_SIZE_MAX(0.8), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_ACTION_SIZE_MIN(0.9), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_ACTION_SIZE_MAX(0.8), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_CHB_SIZE_MIN(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_CHB_SIZE_MAX(), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_SIZE_MIN(), FLOAT_VAL_SPLIT_MAX()},
                {FLOAT_VAR_SIZE_MIN(), FLOAT_VAL_SPLIT_RND(r)},
                {tiebreak(FLOAT_VAR_DEGREE_MAX(), FLOAT_VAR_CHB_MIN(), FLOAT_VAR_MAX_MIN()), FLOAT_VAL_SPLIT_MAX()},
                {tiebreak(FLOAT_VAR_ACTION_SIZE_MAX(0.9), FLOAT_VAR_AFC_MIN(0.8), FLOAT_VAR_SIZE_MAX(),
                          FLOAT_VAR_RND(r)),
                 FLOAT_VAL_SPLIT_RND(r)},
                {FLOAT_VAR_RND(r), FLOAT_VAL_SPLIT_RND(r), true},
            };
            return same_selector_searches<FloatSelectorFamily>(cases, "float");
        }

#endif

        /// Selectors with a prebuilt object stay unsupported.
        static bool
        rejects_unsupported() {
            Gecode::Model model;
            const IntRef i = model.int_var(0, 1);
            IntSelectorFamily::Native space;
            const IntAFC afc(space, space.x, 0.9);
            const auto revision = Inspector::revision(model);
            return rejects_selector([&] { branch(model, {i}, INT_VAR_AFC_MAX(afc), INT_VAL_MIN()); },
                                    "prebuilt integer selector state") &&
                   Inspector::revision(model) == revision && model.operation_count() == 0;
        }

    public:
        NativeSelectorParity() : Test::Base("Model::Runtime::Branching::NativeSelectorParity") {}
        bool
        run() override {
            if (!int_selectors() || !bool_selectors() || !rejects_unsupported())
                return false;
#ifdef GECODE_HAS_SET_VARS
            if (!set_selectors())
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            if (!float_selectors())
                return false;
#endif
            return true;
        }
    } native_selector_parity;

    /// Return the archived bytes of \a choice.
    std::vector<unsigned int>
    archive_bytes(const Choice& choice) {
        Archive archive;
        choice.archive(archive);
        std::vector<unsigned int> bytes;
        bytes.reserve(static_cast<std::size_t>(archive.size()));
        for (int i = 0; i < archive.size(); i++)
            bytes.push_back(archive[i]);
        return bytes;
    }

    /// Return how \a home prints alternative \a a of \a choice.
    std::string
    alternative_text(const Space& home, const Choice& choice, unsigned int a) {
        std::ostringstream out;
        home.print(choice, a, out);
        return out.str();
    }

    /**
     * Whether the search trees below \a native and \a model agree node by
     * node: status, domains, alternatives, archived choices and printed
     * alternatives.
     */
    template <class Family, class Native, class Handles>
    bool
    same_tree(Native& native, ModelSpace& model, const Handles& x) {
        const SpaceStatus status = native.status();
        if (model.status() != status)
            return false;
        if (status == SS_FAILED)
            return true;
        if (Family::text(native) != Family::text(model, x))
            return false;
        if (status == SS_SOLVED)
            return true;
        const std::unique_ptr<const Choice> expected(native.choice());
        const std::unique_ptr<const Choice> actual(model.choice());
        if (expected->alternatives() != actual->alternatives() || archive_bytes(*expected) != archive_bytes(*actual))
            return false;
        for (unsigned int a = 0; a < expected->alternatives(); a++) {
            if (alternative_text(native, *expected, a) != alternative_text(model, *actual, a))
                return false;
            std::unique_ptr<Native> native_child(native.clone());
            std::unique_ptr<ModelSpace> model_child(model.clone());
            native_child->commit(*expected, a);
            model_child->commit(*actual, a);
            if (!same_tree<Family>(*native_child, *model_child, x))
                return false;
        }
        return true;
    }

    /// Whether \a c compiled at \a level has the tree of its native posting.
    template <class Family>
    bool
    same_function_tree(const typename Family::Case& c, ModelCompileLevel level = ModelCompileLevel::Direct) {
        typename Family::Native native;
        Family::post(native, c);
        Gecode::Model model;
        const auto x = Family::build(model);
        Family::post(model, x, c);
        const std::unique_ptr<ModelSpace> root = model.compile(level).root();
        return same_tree<Family>(native, *root, x);
    }

    /// Whether every case of \a cases has the tree of its native posting.
    template <class Family, std::size_t n>
    bool
    same_function_trees(const typename Family::Case (&cases)[n], const char* family) {
        for (std::size_t i = 0; i < n; i++)
            if (!same_function_tree<Family>(cases[i])) {
                olog << family << " function case " << i << " differs from native posting\n";
                return false;
            }
        return true;
    }

    /// Return the domains of the native variables \a x.
    template <class Array>
    std::string
    native_text(const Array& x) {
        std::ostringstream out;
        for (int i = 0; i < x.size(); i++)
            out << x[i] << ' ';
        return out.str();
    }

    /// Return the domains of the Model variables \a x in \a s.
    template <class Handles>
    std::string
    model_text(const ModelSpace& s, const Handles& x) {
        std::ostringstream out;
        for (const auto& v : x)
            out << s.var(v) << ' ';
        return out.str();
    }

    /// Accept the selections within the upper half of the merits.
    double
    half_limit(const Space&, double w, double b) {
        return (w + b) / 2;
    }

    double
    int_merit(const Space&, IntVar x, int i) {
        return x.size() * 4 + i;
    }

    int
    int_value(const Space&, IntVar x, int i) {
        return i % 2 == 0 ? x.min() : x.max();
    }

    int
    int_split_value(const Space&, IntVar x, int) {
        return (x.min() + x.max()) / 2;
    }

    void
    int_split_commit(Space& home, unsigned int a, IntVar x, int, int n) {
        rel(home, x, a == 0 ? IRT_LQ : IRT_GR, n);
    }

    void
    int_equal_commit(Space& home, unsigned int, IntVar x, int, int n) {
        rel(home, x, IRT_EQ, n);
    }

    bool
    int_filter(const Space&, IntVar, int i) {
        return i != 1;
    }

    void
    int_print(const Space&, const Brancher&, unsigned int a, IntVar, int i, const int& n, std::ostream& out) {
        out << 'x' << i << (a == 0 ? " = " : " != ") << n;
    }

    double
    bool_merit(const Space&, BoolVar, int i) {
        return i % 3;
    }

    int
    bool_value(const Space&, BoolVar, int i) {
        return i % 2;
    }

    void
    bool_commit(Space& home, unsigned int a, BoolVar x, int, int n) {
        rel(home, x, a == 0 ? IRT_EQ : IRT_NQ, n);
    }

    bool
    bool_filter(const Space&, BoolVar, int i) {
        return i != 1;
    }

    void
    bool_print(const Space&, const Brancher&, unsigned int a, BoolVar, int i, const int& n, std::ostream& out) {
        out << 'b' << i << (a == 0 ? " = " : " != ") << n;
    }
#ifdef GECODE_HAS_SET_VARS

    double
    set_merit(const Space&, SetVar x, int i) {
        return x.unknown_size() * 4 + i;
    }

    int
    set_value(const Space&, SetVar x, int) {
        return SetVarUnknownValues(x).val();
    }

    void
    set_commit(Space& home, unsigned int a, SetVar x, int, int n) {
        dom(home, x, a == 0 ? SRT_SUP : SRT_DISJOINT, n);
    }

    bool
    set_filter(const Space&, SetVar, int i) {
        return i != 1;
    }

    void
    set_print(const Space&, const Brancher&, unsigned int a, SetVar, int i, const int& n, std::ostream& out) {
        out << 's' << i << (a == 0 ? " has " : " lacks ") << n;
    }
#endif
#ifdef GECODE_HAS_FLOAT_VARS

    double
    float_merit(const Space&, FloatVar x, int) {
        return x.size();
    }

    FloatNumBranch
    float_value(const Space&, FloatVar x, int i) {
        return {x.med(), i % 2 == 0};
    }

    void
    float_commit(Space& home, unsigned int a, FloatVar x, int, FloatNumBranch nl) {
        rel(home, x, (a == 0) == nl.l ? FRT_LQ : FRT_GQ, nl.n);
    }

    bool
    float_filter(const Space&, FloatVar, int i) {
        return i != 1;
    }

    void
    float_print(const Space&, const Brancher&, unsigned int a, FloatVar, int i, const FloatNumBranch& n,
                std::ostream& out) {
        out << 'f' << i << (a == 0 ? " first " : " second ") << std::hexfloat << n.n;
    }
#endif

    /// Integers and Booleans that a branch plan replaces as a whole.
    struct PlanFamily {
        class Native : public Space {
        public:
            IntVarArray x;
            BoolVarArray b;
            Native() : x(*this, 3, 0, 3), b(*this, 3, 0, 1) {
                distinct(*this, x);
                clause(*this, BOT_OR, BoolVarArgs({b[0], b[1]}), BoolVarArgs({b[2]}), 1);
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
                b.update(*this, s.b);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        struct Handles {
            Gecode::Model::IntRefArray x;
            Gecode::Model::BoolRefArray b;
        };
        static Handles
        build(Gecode::Model& model) {
            Handles h{model.int_vars(3, 0, 3), model.bool_vars(3)};
            distinct(model, h.x);
            clause(model, BOT_OR, {h.b[0], h.b[1]}, {h.b[2]}, 1);
            return h;
        }
        static std::string
        text(const Native& s) {
            return native_text(s.x) + native_text(s.b);
        }
        static std::string
        text(const ModelSpace& s, const Handles& h) {
            return model_text(s, h.x) + model_text(s, h.b);
        }
    };

    /// Integers whose first one equals an auxiliary integer that indexes
    /// the others. Aliasing the equality moves the elements to the first.
    struct AliasFamily {
        class Native : public Space {
        public:
            IntVarArray x;
            IntVar y;
            Native() : x(*this, 3, 0, 3), y(*this, 0, 3) {
                rel(*this, x[0], IRT_EQ, y);
                element(*this, IntArgs({1, 3, 0, 2}), y, x[1]);
                element(*this, IntArgs({2, 0, 3, 1}), y, x[2]);
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
                y.update(*this, s.y);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static Gecode::Model::IntRefArray
        build(Gecode::Model& model) {
            const auto x = model.int_vars(3, 0, 3);
            const IntAux y = model.int_aux(0, 3);
            rel(model, x[0] == y);
            element(model, IntArgs({1, 3, 0, 2}), y, x[1]);
            element(model, IntArgs({2, 0, 3, 1}), y, x[2]);
            return x;
        }
        static std::string
        text(const Native& s) {
            return native_text(s.x);
        }
        static std::string
        text(const ModelSpace& s, const Gecode::Model::IntRefArray& x) {
            return model_text(s, x);
        }
    };

    double
    degree_merit(const Space&, IntVar x, int) {
        return x.degree();
    }

    /// Two integers whose shifted sum is an auxiliary integer.
    struct ProjectionFamily {
        class Native : public Space {
        public:
            IntVarArray x;
            IntVar z;
            Native() : x(*this, 2, 0, 1), z(*this, 5, 7) {
                linear(*this, IntArgs({1, 1, -1}), IntVarArgs({x[0], x[1], z}), IRT_EQ, -5);
                rel(*this, z, IRT_NQ, 6);
                branch(*this, IntVarArgs({z, x[0], x[1]}), INT_VAR_NONE(), INT_VAL_MIN(), nullptr, int_print);
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
                z.update(*this, s.z);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static Gecode::Model::IntRefArray
        build(Gecode::Model& model) {
            const auto x = model.int_vars(2, 0, 1);
            const IntAux z = model.int_aux(5, 7);
            linear(model, IntArgs({1, 1, -1}), {x[0], x[1], z}, IRT_EQ, -5);
            rel(model, z != 6);
            branch(model, {z, x[0], x[1]}, INT_VAR_NONE(), INT_VAL_MIN(), nullptr, int_print);
            return x;
        }
        static std::string
        text(const Native& s) {
            return native_text(s.x);
        }
        static std::string
        text(const ModelSpace& s, const Gecode::Model::IntRefArray& x) {
            return model_text(s, x);
        }
    };

    /**
     * Branchings with merit, value, commit, filter and print functions search
     * as their native posting does, at every node of the full tree.
     */
    class BranchFunctionParity : public Test::Base {
        static bool
        int_functions() {
            using Case = IntSelectorFamily::Case;
            const Case cases[] = {
                {{INT_VAR_MERIT_MAX(int_merit), INT_VAL_MIN()}},
                {{INT_VAR_MERIT_MIN(int_merit, half_limit), INT_VAL_MIN()}},
                {{tiebreak(INT_VAR_SIZE_MIN(half_limit), INT_VAR_AFC_MAX(0.9, half_limit),
                           INT_VAR_MERIT_MAX(int_merit)),
                  INT_VAL_MAX()}},
                {{INT_VAR_NONE(), INT_VAL(int_value)}},
                {{INT_VAR_NONE(), INT_VAL(int_split_value, int_split_commit)}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_MIN(), false, int_filter}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_MIN(), false, nullptr, int_print}},
                {{INT_VAR_MERIT_MIN(int_merit), INT_VAL(int_split_value, int_split_commit), true, int_filter,
                  int_print}},
                {{INT_VAR_MERIT_MIN(int_merit), INT_VAL_MIN(), false, int_filter, int_print},
                 INT_ASSIGN(int_value, int_equal_commit)},
                {{INT_VAR_NONE(), INT_VAL_MIN(), false, nullptr, int_print}, INT_ASSIGN_MAX(), true},
            };
            return same_function_trees<IntSelectorFamily>(cases, "integer");
        }

        static bool
        bool_functions() {
            using Case = BoolSelectorFamily::Case;
            const Case cases[] = {
                {BOOL_VAR_MERIT_MAX(bool_merit), BOOL_VAL_MIN()},
                {BOOL_VAR_MERIT_MIN(bool_merit, half_limit), BOOL_VAL_MIN()},
                {tiebreak(BOOL_VAR_DEGREE_MAX(half_limit), BOOL_VAR_AFC_MAX(0.9, half_limit)), BOOL_VAL_MAX()},
                {BOOL_VAR_NONE(), BOOL_VAL(bool_value)},
                {BOOL_VAR_NONE(), BOOL_VAL(bool_value, bool_commit)},
                {BOOL_VAR_DEGREE_MAX(), BOOL_VAL_MIN(), false, bool_filter},
                {BOOL_VAR_DEGREE_MAX(), BOOL_VAL_MIN(), false, nullptr, bool_print},
                {tiebreak(BOOL_VAR_AFC_MAX(0.9), BOOL_VAR_MERIT_MAX(bool_merit)), BOOL_VAL(bool_value, bool_commit),
                 true, bool_filter, bool_print},
            };
            return same_function_trees<BoolSelectorFamily>(cases, "Boolean");
        }

#ifdef GECODE_HAS_SET_VARS
        static bool
        set_functions() {
            using Case = SetSelectorFamily::Case;
            const Case cases[] = {
                {SET_VAR_MERIT_MIN(set_merit), SET_VAL_MIN_INC()},
                {SET_VAR_MERIT_MAX(set_merit, half_limit), SET_VAL_MIN_INC()},
                {tiebreak(SET_VAR_SIZE_MIN(half_limit), SET_VAR_ACTION_MAX(0.9, half_limit)), SET_VAL_MIN_INC()},
                {SET_VAR_NONE(), SET_VAL(set_value)},
                {SET_VAR_NONE(), SET_VAL(set_value, set_commit)},
                {SET_VAR_SIZE_MIN(), SET_VAL_MIN_INC(), false, set_filter},
                {SET_VAR_SIZE_MIN(), SET_VAL_MIN_INC(), false, nullptr, set_print},
                {SET_VAR_MERIT_MAX(set_merit), SET_VAL(set_value, set_commit), true, set_filter, set_print},
            };
            return same_function_trees<SetSelectorFamily>(cases, "set");
        }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
        static bool
        float_functions() {
            using Case = FloatSelectorFamily::Case;
            const Case cases[] = {
                {FLOAT_VAR_MERIT_MAX(float_merit), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_MERIT_MIN(float_merit, half_limit), FLOAT_VAL_SPLIT_MIN()},
                {tiebreak(FLOAT_VAR_SIZE_MIN(half_limit), FLOAT_VAR_AFC_MAX(0.9, half_limit)), FLOAT_VAL_SPLIT_MAX()},
                {FLOAT_VAR_NONE(), FLOAT_VAL(float_value)},
                {FLOAT_VAR_NONE(), FLOAT_VAL(float_value, float_commit)},
                {FLOAT_VAR_SIZE_MIN(), FLOAT_VAL_SPLIT_MIN(), false, float_filter},
                {FLOAT_VAR_SIZE_MIN(), FLOAT_VAL_SPLIT_MIN(), false, nullptr, float_print},
                {FLOAT_VAR_MERIT_MIN(float_merit), FLOAT_VAL(float_value, float_commit), true, float_filter,
                 float_print},
            };
            return same_function_trees<FloatSelectorFamily>(cases, "float");
        }
#endif

        /// Branch on the first three variables of \a home by the last one.
        static void
        post_copy_source(IntSelectorFamily::Native& home) {
            branch(home, IntVarArgs({home.x[0], home.x[1], home.x[2]}), INT_VAR_NONE(),
                   INT_VAL([](const Space& current, IntVar v, int) {
                       return down_cast<const IntSelectorFamily::Native&>(current).x[3].min() < 3 ? v.min() : v.max();
                   }),
                   nullptr, int_print);
        }

        /**
         * A copied model shares the functions of its source, and a branching
         * added to the copy leaves the source as it was.
         */
        static bool
        copies() {
            Gecode::Model source;
            const auto x = IntSelectorFamily::build(source);
            const IntRef last = x[3];
            branch(source, {x[0], x[1], x[2]}, INT_VAR_NONE(), INT_VAL([last](const Space& home, IntVar v, int) {
                       return down_cast<const ModelSpace&>(home).var(last).min() < 3 ? v.min() : v.max();
                   }),
                   nullptr, int_print);
            Gecode::Model copy = source;
            branch(copy, {x[3]}, INT_VAR_NONE(), INT_VAL(int_value), nullptr, int_print);

            IntSelectorFamily::Native source_native;
            post_copy_source(source_native);
            IntSelectorFamily::Native copy_native;
            post_copy_source(copy_native);
            branch(copy_native, IntVarArgs({copy_native.x[3]}), INT_VAR_NONE(), INT_VAL(int_value), nullptr, int_print);

            const std::unique_ptr<ModelSpace> copy_root = copy.compile(ModelCompileLevel::Direct).root();
            const std::unique_ptr<ModelSpace> source_root = source.compile(ModelCompileLevel::Direct).root();
            return same_tree<IntSelectorFamily>(copy_native, *copy_root, x) &&
                   same_tree<IntSelectorFamily>(source_native, *source_root, x);
        }

        /**
         * A branch plan replaces recorded function branchings without calling
         * their functions and posts its own functions as native posting does.
         */
        static bool
        plans() {
            const auto calls = std::make_shared<std::atomic<int>>(0);
            Gecode::Model model;
            const PlanFamily::Handles h = PlanFamily::build(model);
            branch(model, h.x,
                   INT_VAR_MERIT_MAX([calls](const Space&, IntVar, int) { return static_cast<double>(++*calls); }),
                   INT_VAL(
                       [calls](const Space&, IntVar v, int) {
                           ++*calls;
                           return v.min();
                       },
                       [calls](Space&, unsigned int, IntVar, int, int) { ++*calls; }),
                   nullptr,
                   [calls](const Space&, const Brancher&, unsigned int, IntVar, int, const int&, std::ostream&) {
                       ++*calls;
                   });
            branch(model, h.b, BOOL_VAR_NONE(),
                   BOOL_VAL(
                       [calls](const Space&, BoolVar, int) {
                           ++*calls;
                           return 0;
                       },
                       [calls](Space&, unsigned int, BoolVar, int, int) { ++*calls; }));
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            std::vector<ModelVariableGroup> groups;
            for (const ModelVariableGroup& group : compiled.variable_groups())
                if (group.source == ModelVariableGroupSource::Branch)
                    groups.push_back(group);
            if (groups.size() != 2)
                return false;
            const TieBreak<IntVarBranch> int_variables =
                tiebreak(INT_VAR_MERIT_MAX(int_merit), INT_VAR_SIZE_MIN(half_limit));
            const IntValBranch int_values = INT_VAL(int_split_value, int_split_commit);
            const BoolVarBranch bool_variables = BOOL_VAR_MERIT_MIN(bool_merit);
            const BoolValBranch bool_values = BOOL_VAL(bool_value, bool_commit);
            PlanFamily::Native native;
            branch(native, native.x, int_variables, int_values);
            branch(native, native.b, bool_variables, bool_values);
            const std::unique_ptr<ModelSpace> root =
                compiled.root(ModelBranchPlan(groups, int_variables, int_values, bool_variables, bool_values));
            if (!same_tree<PlanFamily>(native, *root, h))
                return false;
            try {
                (void)compiled.root(ModelBranchPlan(groups, INT_VAR_MERIT_MAX(nullptr), INT_VAL_MIN(), BOOL_VAR_NONE(),
                                                    BOOL_VAL_MIN()));
                return false;
            } catch (const ModelInvalidArgument& error) {
                if (!std::string(error.what()).contains("merit selector without a merit function"))
                    return false;
            }
            return *calls == 0;
        }

        /// Compilation keeps the variables of function branchings as posted.
        static bool
        barriers() {
            for (ModelCompileLevel level : {ModelCompileLevel::Basic, ModelCompileLevel::Full}) {
                AliasFamily::Native native;
                branch(native, native.x, INT_VAR_MERIT_MIN(degree_merit), INT_VAL_MIN());
                Gecode::Model model;
                const auto x = AliasFamily::build(model);
                branch(model, x, INT_VAR_MERIT_MIN(degree_merit), INT_VAL_MIN());
                const std::unique_ptr<ModelSpace> root = model.compile(level).root();
                if (!same_tree<AliasFamily>(native, *root, x)) {
                    olog << "aliasing changes a function branching at level " << static_cast<int>(level) << '\n';
                    return false;
                }
            }
            ProjectionFamily::Native native;
            Gecode::Model model;
            const auto x = ProjectionFamily::build(model);
            const CompiledModel compiled = model.compile(ModelCompileLevel::Full);
            if (!same_tree<ProjectionFamily>(native, *compiled.root(), x)) {
                olog << "auto-table changes a function branching\n";
                return false;
            }
            // A repeated variable keeps the positions of those after it.
            IntSelectorFamily::Native repeated_native;
            branch(repeated_native, IntVarArgs({repeated_native.x[0], repeated_native.x[0], repeated_native.x[1]}),
                   INT_VAR_NONE(), INT_VAL_MIN(), nullptr, int_print);
            Gecode::Model repeated;
            const auto r = IntSelectorFamily::build(repeated);
            branch(repeated, {r[0], r[0], r[1]}, INT_VAR_NONE(), INT_VAL_MIN(), nullptr, int_print);
            if (!same_tree<IntSelectorFamily>(repeated_native, *repeated.compile(ModelCompileLevel::Basic).root(), r)) {
                olog << "deduplication changes a function branching\n";
                return false;
            }
            return true;
        }

        /// Selectors that name a function must carry it.
        static bool
        rejects_missing() {
            Gecode::Model model;
            const IntRef i = model.int_var(0, 1);
            const BoolRef b = model.bool_var();
#ifdef GECODE_HAS_SET_VARS
            const SetRef s = model.set_var(IntSet::empty, IntSet(0, 1));
#endif
            const auto revision = Inspector::revision(model);
            bool rejected = rejects_selector([&] { branch(model, {i}, INT_VAR_MERIT_MAX(nullptr), INT_VAL_MIN()); },
                                             "integer merit selector without a merit function") &&
                            rejects_selector([&] { branch(model, {b}, BOOL_VAR_MERIT_MIN(nullptr), BOOL_VAL_MIN()); },
                                             "Boolean merit selector without a merit function") &&
                            rejects_selector([&] { branch(model, {i}, INT_VAR_NONE(), INT_VAL(nullptr)); },
                                             "integer value selector without a value function") &&
                            rejects_selector([&] { assign(model, {i}, INT_VAR_NONE(), INT_ASSIGN(nullptr)); },
                                             "value selector without a value function");
#ifdef GECODE_HAS_SET_VARS
            rejected = rejected && rejects_selector(
                                       [&] { branch(model, std::vector<SetRef>{s}, SET_VAR_NONE(), SET_VAL(nullptr)); },
                                       "set value selector without a value function");
#endif
            return rejected && Inspector::revision(model) == revision && model.operation_count() == 0;
        }

    public:
        BranchFunctionParity() : Test::Base("Model::Runtime::Branching::FunctionParity") {}
        bool
        run() override {
            if (!int_functions() || !bool_functions() || !copies() || !plans() || !barriers() || !rejects_missing())
                return false;
#ifdef GECODE_HAS_SET_VARS
            if (!set_functions())
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            if (!float_functions())
                return false;
#endif
            return true;
        }
    } branch_function_parity;

    /**
     * Whether \a post, run on the variables of \a Family, gives a Model
     * compiled at O0 and at O1 the tree of its native posting.
     */
    template <class Family, class Post>
    bool
    same_posting_tree(Post post) {
        for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
            typename Family::Native native;
            post(native, native.x);
            Gecode::Model model;
            const auto x = Family::build(model);
            post(model, x);
            if (!same_tree<Family>(native, *model.compile(level).root(), x))
                return false;
        }
        return true;
    }

    /**
     * Assignments and branchings over one variable search as their native
     * posting does, at every node of the full tree. A form over one variable
     * is followed by a branching over all, which completes the tree.
     */
    class BranchAssignForms : public Test::Base {
        static bool
        int_forms() {
            return check(same_posting_tree<IntSelectorFamily>([](auto& home, const auto& x) {
                             branch(home, x[1], INT_VAL_MAX(), int_print);
                             branch(home, x, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
                         }),
                         "integer branch over one variable") &&
                   check(same_posting_tree<IntSelectorFamily>([](auto& home, const auto& x) {
                             branch(home, x[0], INT_VAL(int_split_value, int_split_commit));
                             branch(home, x, INT_VAR_NONE(), INT_VAL_RND(Rnd(3)));
                         }),
                         "integer branch over one variable with functions");
        }

        static bool
        bool_forms() {
            return check(same_posting_tree<BoolSelectorFamily>(
                             [](auto& home, const auto& x) { assign(home, x, BOOL_VAR_NONE(), BOOL_ASSIGN_MAX()); }),
                         "Boolean assign") &&
                   check(same_posting_tree<BoolSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x, tiebreak(BOOL_VAR_DEGREE_MAX(), BOOL_VAR_AFC_MIN(0.9)), BOOL_ASSIGN_MIN());
                         }),
                         "Boolean assign with a tiebreak") &&
                   check(same_posting_tree<BoolSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x, BOOL_VAR_RND(Rnd(5)), BOOL_ASSIGN_RND(Rnd(7)));
                         }),
                         "Boolean assign with generators") &&
                   check(same_posting_tree<BoolSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x, BOOL_VAR_MERIT_MAX(bool_merit), BOOL_ASSIGN(bool_value, bool_commit),
                                    bool_filter, bool_print);
                         }),
                         "Boolean assign with functions") &&
                   check(same_posting_tree<BoolSelectorFamily>([](auto& home, const auto& x) {
                             branch(home, x[1], BOOL_VAL_MAX(), bool_print);
                             branch(home, x, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                         }),
                         "Boolean branch over one variable") &&
                   check(same_posting_tree<BoolSelectorFamily>([](auto& home, const auto& x) {
                             branch(home, x[0], BOOL_VAL(bool_value, bool_commit));
                             branch(home, x, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                         }),
                         "Boolean branch over one variable with functions") &&
                   check(same_posting_tree<BoolSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x[2], BOOL_ASSIGN_MAX(), bool_print);
                             branch(home, x, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                         }),
                         "Boolean assign of one variable") &&
                   check(same_posting_tree<BoolSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x[0], BOOL_ASSIGN(bool_value));
                             branch(home, x, BOOL_VAR_NONE(), BOOL_VAL_MAX());
                         }),
                         "Boolean assign of one variable with a value function");
        }

#ifdef GECODE_HAS_SET_VARS
        static bool
        set_forms() {
            return check(same_posting_tree<SetSelectorFamily>(
                             [](auto& home, const auto& x) { assign(home, x, SET_VAR_NONE(), SET_ASSIGN_MIN_INC()); }),
                         "set assign") &&
                   check(same_posting_tree<SetSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x, tiebreak(SET_VAR_SIZE_MIN(), SET_VAR_DEGREE_MAX()), SET_ASSIGN_MAX_EXC());
                         }),
                         "set assign with a tiebreak") &&
                   check(same_posting_tree<SetSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x, SET_VAR_RND(Rnd(5)), SET_ASSIGN_RND_INC(Rnd(7)));
                         }),
                         "set assign with generators") &&
                   check(same_posting_tree<SetSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x, SET_VAR_MERIT_MAX(set_merit), SET_ASSIGN(set_value, set_commit),
                                    set_filter, set_print);
                         }),
                         "set assign with functions") &&
                   check(same_posting_tree<SetSelectorFamily>([](auto& home, const auto& x) {
                             branch(home, x[1], SET_VAL_MED_EXC(), set_print);
                             branch(home, x, SET_VAR_NONE(), SET_VAL_MIN_INC());
                         }),
                         "set branch over one variable") &&
                   check(same_posting_tree<SetSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x[0], SET_ASSIGN_MAX_INC(), set_print);
                             branch(home, x, SET_VAR_NONE(), SET_VAL_MIN_EXC());
                         }),
                         "set assign of one variable") &&
                   check(same_posting_tree<SetSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x[2], SET_ASSIGN(set_value, set_commit));
                             branch(home, x, SET_VAR_NONE(), SET_VAL_MIN_INC());
                         }),
                         "set assign of one variable with functions");
        }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
        static bool
        float_forms() {
            return check(same_posting_tree<FloatSelectorFamily>(
                             [](auto& home, const auto& x) { assign(home, x, FLOAT_VAR_NONE(), FLOAT_ASSIGN_MIN()); }),
                         "float assign") &&
                   check(same_posting_tree<FloatSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x, tiebreak(FLOAT_VAR_SIZE_MAX(), FLOAT_VAR_DEGREE_MAX()),
                                    FLOAT_ASSIGN_MAX());
                         }),
                         "float assign with a tiebreak") &&
                   check(same_posting_tree<FloatSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x, FLOAT_VAR_RND(Rnd(5)), FLOAT_ASSIGN_RND(Rnd(7)));
                         }),
                         "float assign with generators") &&
                   check(same_posting_tree<FloatSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x, FLOAT_VAR_MERIT_MIN(float_merit), FLOAT_ASSIGN(float_value, float_commit),
                                    float_filter, float_print);
                         }),
                         "float assign with functions") &&
                   check(same_posting_tree<FloatSelectorFamily>([](auto& home, const auto& x) {
                             branch(home, x[1], FLOAT_VAL_SPLIT_MAX(), float_print);
                             branch(home, x, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
                         }),
                         "float branch over one variable") &&
                   check(same_posting_tree<FloatSelectorFamily>([](auto& home, const auto& x) {
                             assign(home, x[0], FLOAT_ASSIGN_MAX(), float_print);
                             branch(home, x, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
                         }),
                         "float assign of one variable") &&
                   check(same_posting_tree<FloatSelectorFamily>([](auto& home, const auto& x) {
                             branch(home, x[2], FLOAT_VAL(float_value, float_commit));
                             assign(home, x[3], FLOAT_ASSIGN(float_value, float_commit));
                             branch(home, x, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MAX());
                         }),
                         "float forms over one variable with functions");
        }
#endif

        /// Assignments reject a value selector without its function, and a
        /// branch plan rejects a Boolean assignment.
        static bool
        rejects_misuse() {
            Gecode::Model model;
            const BoolRef b = model.bool_var();
            bool rejected = rejects_selector([&] { assign(model, {b}, BOOL_VAR_NONE(), BOOL_ASSIGN(nullptr)); },
                                             "Boolean assignment value selector without a value function") &&
                            rejects_selector([&] { assign(model, b, BOOL_ASSIGN(nullptr)); },
                                             "Boolean assignment value selector without a value function");
#ifdef GECODE_HAS_SET_VARS
            const SetRef s = model.set_var(IntSet::empty, IntSet(0, 1));
            rejected = rejected && rejects_selector([&] { assign(model, s, SET_ASSIGN(nullptr)); },
                                                    "set assignment value selector without a value function");
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            const FloatRef f = model.float_var(0.0, 1.0);
            rejected = rejected && rejects_selector([&] { assign(model, f, FLOAT_ASSIGN(nullptr)); },
                                                    "float assignment value selector without a value function");
#endif
            if (!rejected || model.operation_count() != 0)
                return false;
            assign(model, {b}, BOOL_VAR_NONE(), BOOL_ASSIGN_MIN());
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            std::vector<ModelVariableGroup> groups;
            for (const ModelVariableGroup& group : compiled.variable_groups())
                if (group.source == ModelVariableGroupSource::Branch)
                    groups.push_back(group);
            try {
                (void)compiled.root(
                    ModelBranchPlan(groups, INT_VAR_NONE(), INT_VAL_MIN(), BOOL_VAR_NONE(), BOOL_VAL_MIN()));
            } catch (const ModelInvalidArgument& error) {
                return std::string(error.what()).contains("Boolean assignment is unsupported");
            }
            return false;
        }

    public:
        BranchAssignForms() : Test::Base("Model::Runtime::Branching::AssignForms") {}
        bool
        run() override {
            if (!int_forms() || !bool_forms() || !check(rejects_misuse(), "assignment misuse"))
                return false;
#ifdef GECODE_HAS_SET_VARS
            if (!set_forms())
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            if (!float_forms())
                return false;
#endif
            return true;
        }
    } branch_assign_forms;

    /// Integers in two rows of three, distinct along each row.
    struct SymmetryGridFamily {
        class Native : public Space {
        public:
            IntVarArray x;
            Native() : x(*this, 6, 0, 2) {
                distinct(*this, x.slice(0, 1, 3));
                distinct(*this, x.slice(3, 1, 3));
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static Gecode::Model::IntRefArray
        build(Gecode::Model& model) {
            const auto x = model.int_vars(6, 0, 2);
            distinct(model, {x[0], x[1], x[2]});
            distinct(model, {x[3], x[4], x[5]});
            return x;
        }
        static std::string
        text(const Native& s) {
            return native_text(s.x);
        }
        static std::string
        text(const ModelSpace& s, const Gecode::Model::IntRefArray& x) {
            return model_text(s, x);
        }
    };

    /// Booleans in a three by three grid, one per row and at most two per
    /// column.
    struct SymmetryBoolFamily {
        class Native : public Space {
        public:
            BoolVarArray b;
            Native() : b(*this, 9, 0, 1) {
                for (int i = 0; i < 3; i++) {
                    linear(*this, BoolVarArgs({b[3 * i], b[3 * i + 1], b[3 * i + 2]}), IRT_EQ, 1);
                    linear(*this, BoolVarArgs({b[i], b[i + 3], b[i + 6]}), IRT_LQ, 2);
                }
            }
            Native(Native& s) : Space(s) {
                b.update(*this, s.b);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static Gecode::Model::BoolRefArray
        build(Gecode::Model& model) {
            const auto b = model.bool_vars(9);
            for (std::size_t i = 0; i < 3; i++) {
                linear(model, {b[3 * i], b[3 * i + 1], b[3 * i + 2]}, IRT_EQ, 1);
                linear(model, {b[i], b[i + 3], b[i + 6]}, IRT_LQ, 2);
            }
            return b;
        }
        static std::string
        text(const Native& s) {
            return native_text(s.b);
        }
        static std::string
        text(const ModelSpace& s, const Gecode::Model::BoolRefArray& b) {
            return model_text(s, b);
        }
    };
#ifdef GECODE_HAS_SET_VARS

    /// Singleton sets over 0..2 in a two by two grid.
    struct SymmetrySetFamily {
        class Native : public Space {
        public:
            SetVarArray s;
            Native() : s(*this, 4, IntSet::empty, IntSet(0, 2), 1, 1) {}
            Native(Native& home) : Space(home) {
                s.update(*this, home.s);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static Gecode::Model::SetRefArray
        build(Gecode::Model& model) {
            return model.set_vars(4, IntSet::empty, IntSet(0, 2), 1, 1);
        }
        static std::string
        text(const Native& home) {
            return native_text(home.s);
        }
        static std::string
        text(const ModelSpace& home, const Gecode::Model::SetRefArray& s) {
            return model_text(home, s);
        }
    };
#endif

    /// Integers whose first two are equal.
    struct SymmetryEqualFamily {
        class Native : public Space {
        public:
            IntVarArray x;
            Native() : x(*this, 3, 0, 2) {
                rel(*this, x[0], IRT_EQ, x[1]);
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static Gecode::Model::IntRefArray
        build(Gecode::Model& model) {
            const auto x = model.int_vars(3, 0, 2);
            rel(model, x[0] == x[1]);
            return x;
        }
        static std::string
        text(const Native& s) {
            return native_text(s.x);
        }
        static std::string
        text(const ModelSpace& s, const Gecode::Model::IntRefArray& x) {
            return model_text(s, x);
        }
    };

    /// Two integers whose shifted sum is an auxiliary integer, without a
    /// branching of their own.
    struct SymmetryProjectionFamily {
        class Native : public Space {
        public:
            IntVarArray x;
            IntVar z;
            Native() : x(*this, 2, 0, 1), z(*this, 5, 7) {
                linear(*this, IntArgs({1, 1, -1}), IntVarArgs({x[0], x[1], z}), IRT_EQ, -5);
                rel(*this, z, IRT_NQ, 6);
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
                z.update(*this, s.z);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        struct Handles {
            Gecode::Model::IntRefArray x;
            IntAux z;
        };
        static Handles
        build(Gecode::Model& model) {
            Handles h{model.int_vars(2, 0, 1), model.int_aux(5, 7)};
            linear(model, IntArgs({1, 1, -1}), {h.x[0], h.x[1], h.z}, IRT_EQ, -5);
            rel(model, h.z != 6);
            return h;
        }
        static std::string
        text(const Native& s) {
            return native_text(s.x);
        }
        static std::string
        text(const ModelSpace& s, const Handles& h) {
            return model_text(s, h.x);
        }
    };

    /// Return the native collection of \a handles.
    Symmetries
    native_symmetries(std::initializer_list<SymmetryHandle> handles) {
        Symmetries symmetries;
        for (const SymmetryHandle& handle : handles)
            symmetries << handle;
        return symmetries;
    }

    /// Return the number of solutions below \a root.
    template <class Root>
    unsigned int
    tree_solution_count(Root* root) {
        DFS<Root> search(root);
        unsigned int count = 0;
        while (std::unique_ptr<Root> solution{search.next()})
            ++count;
        return count;
    }

    /**
     * Whether the branching that \a model_post records searches as the one
     * \a native_post posts at each of \a levels, with the same tree and
     * the same solutions.
     */
    template <class Family, class NativePost, class ModelPost>
    bool
    same_symmetry_tree(const char* name, NativePost native_post, ModelPost model_post,
                       std::initializer_list<ModelCompileLevel> levels = {ModelCompileLevel::Direct,
                                                                          ModelCompileLevel::Basic}) {
        for (ModelCompileLevel level : levels) {
            typename Family::Native native;
            native_post(native);
            Gecode::Model model;
            const auto h = Family::build(model);
            model_post(model, h);
            const CompiledModel compiled = model.compile(level);
            const unsigned int solutions = tree_solution_count(&native);
            if (solution_count(compiled) != solutions || !same_tree<Family>(native, *compiled.root(), h)) {
                olog << name << " differs from native symmetry breaking at level " << static_cast<int>(level) << '\n';
                return false;
            }
        }
        return true;
    }

    /// Whether \a post throws \a Exception and leaves \a model unchanged.
    template <class Exception, class Post>
    bool
    rejects_symmetry(const Gecode::Model& model, const char* name, Post post) {
        const auto revision = Inspector::revision(model);
        try {
            post();
        } catch (const Exception&) {
            if (Inspector::revision(model) == revision)
                return true;
            olog << name << " changes the model before it throws\n";
            return false;
        }
        olog << name << " is accepted\n";
        return false;
    }

    /**
     * Branchings with symmetry declarations search as their native LDSB
     * posting does, at every node of the full tree.
     */
    class BranchSymmetryParity : public Test::Base {
        using Grid = SymmetryGridFamily;

        static bool
        int_symmetries() {
            using M = Gecode::Model::IntRefArray;
            using N = Grid::Native;
            return same_symmetry_tree<Grid>(
                       "integer variables",
                       [](N& home) {
                           branch(
                               home, home.x, INT_VAR_NONE(), INT_VAL_MIN(),
                               native_symmetries({variable_symmetry(IntVarArgs({home.x[0], home.x[1], home.x[2]}))}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(), {variable_symmetry({x[0], x[1], x[2]})});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "integer variables by index",
                       [](N& home) {
                           branch(home, home.x, INT_VAR_SIZE_MIN(), INT_VAL_MAX(),
                                  native_symmetries({variable_symmetry(IntVarArgs(home.x), IntArgs({3, 4, 5}))}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_SIZE_MIN(), INT_VAL_MAX(),
                                  {variable_symmetry(x, IntArgs({3, 4, 5}))});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "integer value list",
                       [](N& home) {
                           branch(home, home.x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  native_symmetries({value_symmetry(IntArgs({0, 1, 2}))}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(), {value_symmetry(IntArgs({0, 1, 2}))});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "integer value set",
                       [](N& home) {
                           branch(home, home.x, INT_VAR_NONE(), INT_VAL(int_value),
                                  native_symmetries({value_symmetry(IntSet(0, 1))}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_NONE(), INT_VAL(int_value), {value_symmetry(IntSet(0, 1))});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "integer declared values",
                       [](N& home) {
                           branch(home, home.x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  native_symmetries({value_symmetry(home.x[0])}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(), {value_symmetry(x[0])});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "integer variable sequences",
                       [](N& home) {
                           branch(home, home.x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  native_symmetries({variable_sequence_symmetry(IntVarArgs(home.x), 3)}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(), {variable_sequence_symmetry(x, 3)});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "integer value sequences",
                       [](N& home) {
                           branch(home, home.x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  native_symmetries({value_sequence_symmetry(IntArgs({0, 1, 1, 0}), 2)}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  {value_sequence_symmetry(IntArgs({0, 1, 1, 0}), 2)});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "integer value reflection",
                       [](N& home) {
                           branch(home, home.x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  native_symmetries({values_reflect(0, 2)}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(), {values_reflect(0, 2)});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "integer declared reflection",
                       [](N& home) {
                           branch(home, home.x, INT_VAR_NONE(), INT_VAL_MAX(),
                                  native_symmetries({values_reflect(0, 2)}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MAX(), {values_reflect(x[0])});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "integer matrix",
                       [](N& home) {
                           const Matrix<IntVarArray> m(home.x, 3, 2);
                           branch(home, home.x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  native_symmetries({rows_interchange(m), columns_interchange(m)}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           const auto m = model.matrix(x, 3, 2);
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  {rows_interchange(m), columns_interchange(m)});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "integer matrix reflections",
                       [](N& home) {
                           const Matrix<IntVarArray> m(home.x, 3, 2);
                           branch(home, home.x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  native_symmetries({rows_reflect(m), columns_reflect(m)}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           const auto m = model.matrix(x, 3, 2);
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(), {rows_reflect(m), columns_reflect(m)});
                       }) &&
                   same_symmetry_tree<Grid>(
                       "no integer symmetries",
                       [](N& home) { branch(home, home.x, INT_VAR_NONE(), INT_VAL_MIN(), Symmetries()); },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(), ModelSymmetries());
                       }) &&
                   same_symmetry_tree<Grid>(
                       "mixed integer symmetries",
                       [](N& home) {
                           const Matrix<IntVarArray> m(home.x, 3, 2);
                           Symmetries s;
                           s << rows_interchange(m) << values_reflect(0, 2)
                             << variable_symmetry(IntVarArgs({home.x[0]}));
                           branch(home, home.x, INT_VAR_SIZE_MIN(), INT_VAL_MIN(), s);
                       },
                       [](Gecode::Model& model, const M& x) {
                           ModelSymmetries s;
                           s << rows_interchange(model.matrix(x, 3, 2)) << values_reflect(x[0])
                             << variable_symmetry({x[0]});
                           branch(model, x, INT_VAR_SIZE_MIN(), INT_VAL_MIN(), s);
                       });
        }

        static bool
        bool_symmetries() {
            using M = Gecode::Model::BoolRefArray;
            using N = SymmetryBoolFamily::Native;
            return same_symmetry_tree<SymmetryBoolFamily>(
                       "Boolean variables",
                       [](N& home) {
                           branch(
                               home, home.b, BOOL_VAR_NONE(), BOOL_VAL_MIN(),
                               native_symmetries({variable_symmetry(BoolVarArgs({home.b[0], home.b[1], home.b[2]}))}));
                       },
                       [](Gecode::Model& model, const M& b) {
                           branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MIN(), {variable_symmetry({b[0], b[1], b[2]})});
                       }) &&
                   same_symmetry_tree<SymmetryBoolFamily>(
                       "Boolean values",
                       [](N& home) {
                           branch(home, home.b, BOOL_VAR_NONE(), BOOL_VAL(bool_value),
                                  native_symmetries({value_symmetry(IntArgs({0, 1}))}));
                       },
                       [](Gecode::Model& model, const M& b) {
                           branch(model, b, BOOL_VAR_NONE(), BOOL_VAL(bool_value), {value_symmetry(IntArgs({0, 1}))});
                       }) &&
                   same_symmetry_tree<SymmetryBoolFamily>(
                       "Boolean variable sequences",
                       [](N& home) {
                           branch(home, home.b, BOOL_VAR_NONE(), BOOL_VAL_MAX(),
                                  native_symmetries({variable_sequence_symmetry(BoolVarArgs(home.b), 3)}));
                       },
                       [](Gecode::Model& model, const M& b) {
                           branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MAX(), {variable_sequence_symmetry(b, 3)});
                       }) &&
                   same_symmetry_tree<SymmetryBoolFamily>(
                       "Boolean matrix",
                       [](N& home) {
                           const Matrix<BoolVarArray> m(home.b, 3, 3);
                           branch(home, home.b, BOOL_VAR_NONE(), BOOL_VAL_MAX(),
                                  native_symmetries({rows_interchange(m), columns_interchange(m), rows_reflect(m),
                                                     columns_reflect(m), diagonal_reflect(m)}));
                       },
                       [](Gecode::Model& model, const M& b) {
                           const auto m = model.matrix(b, 3, 3);
                           branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MAX(),
                                  {rows_interchange(m), columns_interchange(m), rows_reflect(m), columns_reflect(m),
                                   diagonal_reflect(m)});
                       }) &&
                   same_symmetry_tree<SymmetryBoolFamily>(
                       "Boolean diagonal",
                       [](N& home) {
                           branch(home, home.b, BOOL_VAR_NONE(), BOOL_VAL_MAX(),
                                  native_symmetries({diagonal_reflect(Matrix<BoolVarArray>(home.b, 3, 3))}));
                       },
                       [](Gecode::Model& model, const M& b) {
                           branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MAX(), {diagonal_reflect(model.matrix(b, 3, 3))});
                       });
        }

#ifdef GECODE_HAS_SET_VARS
        static bool
        set_symmetries() {
            using M = Gecode::Model::SetRefArray;
            using N = SymmetrySetFamily::Native;
            return same_symmetry_tree<SymmetrySetFamily>(
                       "set variables",
                       [](N& home) {
                           branch(home, home.s, SET_VAR_NONE(), SET_VAL_MIN_INC(),
                                  native_symmetries({variable_symmetry(SetVarArgs(home.s))}));
                       },
                       [](Gecode::Model& model, const M& s) {
                           branch(model, s, SET_VAR_NONE(), SET_VAL_MIN_INC(), {variable_symmetry(s)});
                       }) &&
                   same_symmetry_tree<SymmetrySetFamily>(
                       "set values",
                       [](N& home) {
                           branch(home, home.s, SET_VAR_NONE(), SET_VAL_MIN_INC(),
                                  native_symmetries({value_symmetry(IntArgs({0, 1, 2})),
                                                     variable_sequence_symmetry(SetVarArgs(home.s), 2)}));
                       },
                       [](Gecode::Model& model, const M& s) {
                           branch(model, s, SET_VAR_NONE(), SET_VAL_MIN_INC(),
                                  {value_symmetry(IntArgs({0, 1, 2})), variable_sequence_symmetry(s, 2)});
                       }) &&
                   same_symmetry_tree<SymmetrySetFamily>(
                       "set matrix",
                       [](N& home) {
                           const Matrix<SetVarArray> m(home.s, 2, 2);
                           branch(home, home.s, SET_VAR_NONE(), SET_VAL_MAX_EXC(),
                                  native_symmetries({rows_interchange(m), columns_interchange(m), rows_reflect(m),
                                                     columns_reflect(m), diagonal_reflect(m)}));
                       },
                       [](Gecode::Model& model, const M& s) {
                           const auto m = model.matrix(s, 2, 2);
                           branch(model, s, SET_VAR_NONE(), SET_VAL_MAX_EXC(),
                                  {rows_interchange(m), columns_interchange(m), rows_reflect(m), columns_reflect(m),
                                   diagonal_reflect(m)});
                       });
        }
#endif

        /// Compilation keeps the variables that symmetries name as posted.
        static bool
        barriers() {
            using M = Gecode::Model::IntRefArray;
            using N = SymmetryEqualFamily::Native;
            using P = SymmetryProjectionFamily;
            const std::initializer_list<ModelCompileLevel> levels = {ModelCompileLevel::Basic, ModelCompileLevel::Full};
            return same_symmetry_tree<SymmetryEqualFamily>(
                       "aliased symmetry",
                       [](N& home) {
                           branch(home, home.x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  native_symmetries({variable_symmetry(IntVarArgs({home.x[0], home.x[2]}))}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  {variable_symmetry(Gecode::Model::IntExprArgs({x[0], x[2]}))});
                       },
                       levels) &&
                   same_symmetry_tree<SymmetryEqualFamily>(
                       "repeated symmetry variable",
                       [](N& home) {
                           branch(home, IntVarArgs({home.x[0], home.x[1], home.x[0], home.x[2]}), INT_VAR_NONE(),
                                  INT_VAL_MIN(),
                                  native_symmetries({variable_symmetry(IntVarArgs({home.x[0], home.x[2]}))}));
                       },
                       [](Gecode::Model& model, const M& x) {
                           branch(model, {x[0], x[1], x[0], x[2]}, INT_VAR_NONE(), INT_VAL_MIN(),
                                  {variable_symmetry(Gecode::Model::IntExprArgs({x[0], x[2]}))});
                       },
                       levels) &&
                   same_symmetry_tree<P>(
                       "projected symmetry",
                       [](P::Native& home) {
                           branch(home, IntVarArgs({home.z, home.x[0], home.x[1]}), INT_VAR_NONE(), INT_VAL_MIN(),
                                  native_symmetries({variable_symmetry(IntVarArgs({home.x[0], home.x[1]}))}));
                       },
                       [](Gecode::Model& model, const P::Handles& h) {
                           branch(model, {h.z, h.x[0], h.x[1]}, INT_VAR_NONE(), INT_VAL_MIN(),
                                  {variable_symmetry(Gecode::Model::IntExprArgs({h.x[0], h.x[1]}))});
                       },
                       levels);
        }

        /**
         * A copied model shares the symmetries of its source, and a branching
         * added to the copy leaves the source as it was.
         */
        static bool
        copies() {
            Gecode::Model source;
            const auto x = Grid::build(source);
            branch(source, {x[0], x[1], x[2]}, INT_VAR_NONE(), INT_VAL_MIN(),
                   {variable_symmetry(Gecode::Model::IntExprArgs({x[0], x[1]}))});
            Gecode::Model copy = source;
            branch(copy, {x[3], x[4], x[5]}, INT_VAR_NONE(), INT_VAL_MIN(), {values_reflect(x[3])});

            Grid::Native source_native;
            branch(source_native, IntVarArgs({source_native.x[0], source_native.x[1], source_native.x[2]}),
                   INT_VAR_NONE(), INT_VAL_MIN(),
                   native_symmetries({variable_symmetry(IntVarArgs({source_native.x[0], source_native.x[1]}))}));
            Grid::Native copy_native;
            branch(copy_native, IntVarArgs({copy_native.x[0], copy_native.x[1], copy_native.x[2]}), INT_VAR_NONE(),
                   INT_VAL_MIN(),
                   native_symmetries({variable_symmetry(IntVarArgs({copy_native.x[0], copy_native.x[1]}))}));
            branch(copy_native, IntVarArgs({copy_native.x[3], copy_native.x[4], copy_native.x[5]}), INT_VAR_NONE(),
                   INT_VAL_MIN(), native_symmetries({values_reflect(0, 2)}));

            return same_tree<Grid>(copy_native, *copy.compile(ModelCompileLevel::Direct).root(), x) &&
                   same_tree<Grid>(source_native, *source.compile(ModelCompileLevel::Direct).root(), x);
        }

        /// A branch plan replaces symmetric branchings and drops their symmetries.
        static bool
        plans() {
            Gecode::Model model;
            const auto x = Grid::build(model);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(),
                   {rows_interchange(model.matrix(x, 3, 2)), values_reflect(x[0])});
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            std::vector<ModelVariableGroup> groups;
            for (const ModelVariableGroup& group : compiled.variable_groups())
                if (group.source == ModelVariableGroupSource::Branch)
                    groups.push_back(group);
            if (groups.size() != 1)
                return false;
            Grid::Native native;
            branch(native, native.x, INT_VAR_NONE(), INT_VAL_MIN());
            const std::unique_ptr<ModelSpace> root =
                compiled.root(ModelBranchPlan(groups, INT_VAR_NONE(), INT_VAL_MIN(), BOOL_VAR_NONE(), BOOL_VAL_MIN()));
            return solution_count(compiled) < 36 && tree_solution_count(root.get()) == 36 &&
                   same_tree<Grid>(native, *root, x);
        }

        /// Posting rejects what native posting rejects and leaves the model unchanged.
        static bool
        rejects() {
            Gecode::Model model;
            const auto x = model.int_vars(3, 0, 2);
            const BoolRef b = model.bool_var();
            Gecode::Model other;
            const auto y = other.int_vars(3, 0, 2);
            const ModelSymmetryHandle all = variable_symmetry(x);
            const auto wide = model.int_vars(6, 0, 1);
            IntVarArgs no_variables;
            return rejects_symmetry<Int::LDSBBadValueSelection>(
                       model, "split values", [&] { branch(model, x, INT_VAR_NONE(), INT_VAL_SPLIT_MIN(), {all}); }) &&
                   rejects_symmetry<Int::LDSBBadValueSelection>(
                       model, "integer commit function",
                       [&] { branch(model, x, INT_VAR_NONE(), INT_VAL(int_split_value, int_split_commit), {all}); }) &&
                   rejects_symmetry<Int::LDSBBadValueSelection>(
                       model, "Boolean commit function",
                       [&] {
                           branch(model, {b}, BOOL_VAR_NONE(), BOOL_VAL(bool_value, bool_commit),
                                  {variable_symmetry(Gecode::Model::BoolExprArgs({b}))});
                       }) &&
                   rejects_symmetry<Int::LDSBUnbranchedVariable>(
                       model, "unbranched variable",
                       [&] {
                           branch(model, {x[0], x[1]}, INT_VAR_NONE(), INT_VAL_MIN(),
                                  {variable_symmetry(Gecode::Model::IntExprArgs({x[0], x[2]}))});
                       }) &&
                   rejects_symmetry<Int::LDSBUnbranchedVariable>(
                       model, "Boolean symmetry on integers",
                       [&] {
                           branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(),
                                  {variable_symmetry(Gecode::Model::BoolExprArgs({b}))});
                       }) &&
                   rejects_symmetry<ModelInvalidHandle>(
                       model, "foreign variable",
                       [&] { branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(), {variable_symmetry(y)}); }) &&
                   rejects_symmetry<ModelInvalidHandle>(
                       model, "foreign declared values",
                       [&] { branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(), {value_symmetry(y[0])}); }) &&
                   rejects_symmetry<ModelInvalidArgument>(
                       model, "default handle",
                       [&] { branch(model, x, INT_VAR_NONE(), INT_VAL_MIN(), {ModelSymmetryHandle()}); }) &&
                   rejects_symmetry<ModelInvalidArgument>(model, "uneven sequences",
                                                          [&] { (void)variable_sequence_symmetry(x, 2); }) &&
                   rejects_symmetry<ModelInvalidArgument>(
                       model, "native variable symmetry",
                       [&] { (void)ModelSymmetryHandle(variable_symmetry(no_variables)); }) &&
                   rejects_symmetry<ModelOutOfRange>(model, "index out of range",
                                                     [&] { (void)variable_symmetry(x, IntArgs({0, 3})); }) &&
                   rejects_symmetry<Int::ArgumentSizeMismatch>(
                       model, "diagonal of a non-square matrix",
                       [&] { (void)diagonal_reflect(model.matrix(wide, 3, 2)); }) &&
                   model.operation_count() == 0;
        }

    public:
        BranchSymmetryParity() : Test::Base("Model::Runtime::Branching::SymmetryParity") {}
        bool
        run() override {
            if (!int_symmetries() || !bool_symmetries() || !barriers() || !copies() || !plans() || !rejects())
                return false;
#ifdef GECODE_HAS_SET_VARS
            if (!set_symmetries())
                return false;
#endif
            return true;
        }
    } branch_symmetry_parity;

    /// Integers and Booleans with native AFC, action and CHB members.
    struct ObjectFamily {
        /// The variables and the action and CHB objects declared over them.
        struct Handles {
            std::vector<IntRef> x;
            std::vector<BoolRef> b;
            ModelIntAction int_action;
            ModelBoolAction bool_action;
            ModelIntCHB int_chb;
            ModelBoolCHB bool_chb;
        };
        class Native : public Space {
        public:
            IntVarArray x;
            BoolVarArray b;
            IntAFC int_afc;
            BoolAFC bool_afc;
            IntAction int_action;
            BoolAction bool_action;
            IntCHB int_chb;
            BoolCHB bool_chb;
            /// Whether the action and CHB objects are initialized.
            bool has_int_action = false, has_bool_action = false, has_int_chb = false, has_bool_chb = false;
            Native() : x(*this, 4), b(*this, 6, 0, 1) {
                x[0] = IntVar(*this, 0, 4);
                x[1] = IntVar(*this, 1, 3);
                x[2] = IntVar(*this, 0, 2);
                x[3] = IntVar(*this, 2, 5);
                distinct(*this, x);
                linear(*this, IntArgs({1, 1, -1}), IntVarArgs({x[0], x[1], x[3]}), IRT_NQ, 0);
                clause(*this, BOT_OR, BoolVarArgs({b[0], b[1]}), BoolVarArgs(), 1);
                clause(*this, BOT_OR, BoolVarArgs({b[1], b[2], b[3]}), BoolVarArgs({b[4]}), 1);
                linear(*this, b, IRT_LQ, 3);
            }
            Native(Native& s)
                : Space(s), int_afc(s.int_afc), bool_afc(s.bool_afc), int_action(s.int_action),
                  bool_action(s.bool_action), int_chb(s.int_chb), bool_chb(s.bool_chb),
                  has_int_action(s.has_int_action), has_bool_action(s.has_bool_action), has_int_chb(s.has_int_chb),
                  has_bool_chb(s.has_bool_chb) {
                x.update(*this, s.x);
                b.update(*this, s.b);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static Handles
        build(Gecode::Model& model) {
            Handles h{IntSelectorFamily::build(model), {}, {}, {}, {}, {}};
            for (int i = 0; i < 6; i++)
                h.b.push_back(model.bool_var());
            clause(model, BOT_OR, {h.b[0], h.b[1]}, {}, 1);
            clause(model, BOT_OR, {h.b[1], h.b[2], h.b[3]}, {h.b[4]}, 1);
            linear(model, h.b, IRT_LQ, 3);
            return h;
        }
        /// Write the values of \a object to \a out when \a present.
        template <class Object>
        static void
        values(std::ostream& out, bool present, const Object& object) {
            if (!present)
                return;
            out << std::setprecision(17) << '[';
            for (int i = 0; i < object.size(); i++)
                out << object[i] << ' ';
            out << ']';
        }
        static std::string
        text(const Native& s) {
            std::ostringstream out;
            values(out, s.has_int_action, s.int_action);
            values(out, s.has_bool_action, s.bool_action);
            values(out, s.has_int_chb, s.int_chb);
            values(out, s.has_bool_chb, s.bool_chb);
            return native_text(s.x) + native_text(s.b) + out.str();
        }
        static std::string
        text(const ModelSpace& s, const Handles& h) {
            std::ostringstream out;
            if (h.int_action.valid())
                values(out, true, s.object(h.int_action));
            if (h.bool_action.valid())
                values(out, true, s.object(h.bool_action));
            if (h.int_chb.valid())
                values(out, true, s.object(h.int_chb));
            if (h.bool_chb.valid())
                values(out, true, s.object(h.bool_chb));
            return model_text(s, h.x) + model_text(s, h.b) + out.str();
        }
    };

    bool
    skip_last(const Space&, IntVar, int i) {
        return i != 3;
    }

    bool
    even_position(const Space&, BoolVar, int i) {
        return i % 2 == 0;
    }

    /// The merit of Boolean \a i from objects over the Booleans and the
    /// integers, as job-shop combines them.
    template <class IntObject, class BoolObject>
    double
    combined_merit(const IntObject& ints, const BoolObject& bools, IntVar x, int i) {
        return bools[i] + ints[i % 4] / static_cast<double>(x.size());
    }

    double
    native_action_merit(const Space& home, BoolVar, int i) {
        const auto& s = down_cast<const ObjectFamily::Native&>(home);
        return combined_merit(s.int_action, s.bool_action, s.x[i % 4], i);
    }

    double
    native_chb_merit(const Space& home, BoolVar, int i) {
        const auto& s = down_cast<const ObjectFamily::Native&>(home);
        return combined_merit(s.int_chb, s.bool_chb, s.x[i % 4], i);
    }

    /// Return the merit that combines the declared objects \a ints and \a bools.
    template <class IntObject, class BoolObject>
    BoolBranchMerit
    declared_merit(ModelBranchObject<IntObject> ints, ModelBranchObject<BoolObject> bools,
                   const std::vector<IntRef>& x) {
        return [ints, bools, x](const Space& home, BoolVar, int i) {
            const auto& s = down_cast<const ModelSpace&>(home);
            return combined_merit(s.object(ints), s.object(bools), s.var(x[static_cast<std::size_t>(i % 4)]), i);
        };
    }

    /// Post branchings that name shared objects twice over each family.
    void
    post_shared_selectors(ObjectFamily::Native& home) {
        home.int_action.init(home, home.x, 0.9);
        home.bool_chb.init(home, home.b);
        home.has_int_action = home.has_bool_chb = true;
        branch(home, home.x, INT_VAR_ACTION_MAX(home.int_action, half_limit), INT_VAL_MIN(), skip_last);
        branch(home, home.b, BOOL_VAR_CHB_MAX(home.bool_chb), BOOL_VAL_MIN(), even_position);
        assign(home, home.x, INT_VAR_ACTION_SIZE_MIN(home.int_action), INT_ASSIGN_MAX());
        branch(home, home.b, BOOL_VAR_CHB_MIN(home.bool_chb), BOOL_VAL_MAX());
    }

    void
    post_shared_selectors(Gecode::Model& model, ObjectFamily::Handles& h) {
        const ModelIntAction ints = h.int_action = action(model, h.x, 0.9);
        const ModelBoolCHB bools = h.bool_chb = chb(model, h.b);
        branch(model, h.x, INT_VAR_ACTION_MAX(ints, half_limit), INT_VAL_MIN(), skip_last);
        branch(model, h.b, BOOL_VAR_CHB_MAX(bools), BOOL_VAL_MIN(), even_position);
        assign(model, h.x, INT_VAR_ACTION_SIZE_MIN(ints), INT_ASSIGN_MAX());
        branch(model, h.b, BOOL_VAR_CHB_MIN(bools), BOOL_VAL_MAX());
    }

    /// Post branchings that read declared AFC objects with a decay.
    void
    post_afc_selectors(ObjectFamily::Native& home) {
        home.int_afc.init(home, home.x, 0.8);
        home.bool_afc.init(home, home.b, 0.8);
        branch(home, home.b, BOOL_VAR_AFC_MAX(home.bool_afc), BOOL_VAL_MIN(), even_position);
        branch(home, home.x, INT_VAR_AFC_SIZE_MAX(home.int_afc), INT_VAL_SPLIT_MIN());
        branch(home, home.b, BOOL_VAR_AFC_MIN(home.bool_afc), BOOL_VAL_MAX());
    }

    void
    post_afc_selectors(Gecode::Model& model, ObjectFamily::Handles& h) {
        const ModelIntAFC ints = afc(model, h.x, 0.8);
        const ModelBoolAFC bools = afc(model, h.b, 0.8);
        branch(model, h.b, BOOL_VAR_AFC_MAX(bools), BOOL_VAL_MIN(), even_position);
        branch(model, h.x, INT_VAR_AFC_SIZE_MAX(ints), INT_VAL_SPLIT_MIN());
        branch(model, h.b, BOOL_VAR_AFC_MIN(bools), BOOL_VAL_MAX());
    }

    /// Post a Boolean branching whose merit combines two objects.
    void
    post_combined_merit(ObjectFamily::Native& home, bool chb_objects) {
        if (chb_objects) {
            home.int_chb.init(home, home.x);
            home.bool_chb.init(home, home.b);
            home.has_int_chb = home.has_bool_chb = true;
            branch(home, home.b, BOOL_VAR_MERIT_MAX(native_chb_merit), BOOL_VAL_MIN());
            branch(home, home.x, INT_VAR_CHB_MAX(home.int_chb), INT_VAL_MIN());
        } else {
            home.int_action.init(home, home.x, 0.9);
            home.bool_action.init(home, home.b, 0.9);
            home.has_int_action = home.has_bool_action = true;
            branch(home, home.b, BOOL_VAR_MERIT_MAX(native_action_merit), BOOL_VAL_MIN());
            branch(home, home.x, INT_VAR_ACTION_MAX(home.int_action), INT_VAL_MIN());
        }
    }

    void
    post_combined_merit(Gecode::Model& model, ObjectFamily::Handles& h, bool chb_objects) {
        if (chb_objects) {
            const ModelIntCHB ints = h.int_chb = chb(model, h.x);
            const ModelBoolCHB bools = h.bool_chb = chb(model, h.b);
            branch(model, h.b, BOOL_VAR_MERIT_MAX(declared_merit(ints, bools, h.x)), BOOL_VAL_MIN());
            branch(model, h.x, INT_VAR_CHB_MAX(ints), INT_VAL_MIN());
        } else {
            const ModelIntAction ints = h.int_action = action(model, h.x, 0.9);
            const ModelBoolAction bools = h.bool_action = action(model, h.b, 0.9);
            branch(model, h.b, BOOL_VAR_MERIT_MAX(declared_merit(ints, bools, h.x)), BOOL_VAL_MIN());
            branch(model, h.x, INT_VAR_ACTION_MAX(ints), INT_VAL_MIN());
        }
    }

    /// The integers of AliasFamily with a native action object.
    class AliasAction : public AliasFamily::Native {
    public:
        IntAction a;
        AliasAction() {
            a.init(*this, x, 0.9);
            branch(*this, x, INT_VAR_ACTION_SIZE_MAX(a), INT_VAL_MIN());
        }
        // NOLINTNEXTLINE(modernize-use-equals-default): cloning constructor
        AliasAction(AliasAction& s) : AliasFamily::Native(s), a(s.a) {}
        Space*
        copy() override {
            return new AliasAction(*this);
        }
    };

    /// Whether \a f throws \a Exception with a message containing \a expected.
    template <class Exception, class F>
    bool
    throws(F f, const char* expected) {
        try {
            f();
        } catch (const Exception& error) {
            if (std::string(error.what()).contains(expected))
                return true;
            olog << "unexpected message: " << error.what() << '\n';
            return false;
        }
        return false;
    }

    /**
     * Declared AFC, action and CHB objects search as the native objects that
     * a space creates once and copies on clone, when several branchings name
     * them and when a merit function combines them.
     */
    class DeclaredBranchObjects : public Test::Base {
        /// Whether the posting of \a post on both sides gives one tree at each level.
        template <class Post, class... Args>
        static bool
        same_trees(const char* name, Post post, Args... args) {
            for (ModelCompileLevel level :
                 {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Full}) {
                ObjectFamily::Native native;
                post(native, args...);
                Gecode::Model model;
                ObjectFamily::Handles h = ObjectFamily::build(model);
                post(model, h, args...);
                if (!same_tree<ObjectFamily>(native, *model.compile(level).root(), h)) {
                    olog << name << " differs from native posting at level " << static_cast<int>(level) << '\n';
                    return false;
                }
            }
            return true;
        }

        static bool
        selectors() {
            return same_trees("shared selectors", [](auto& home, auto&... h) { post_shared_selectors(home, h...); }) &&
                   same_trees("AFC selectors", [](auto& home, auto&... h) { post_afc_selectors(home, h...); });
        }

        static bool
        merits() {
            for (bool chb_objects : {false, true})
                if (!same_trees(
                        "combined merit", [](auto& home, auto&&... rest) { post_combined_merit(home, rest...); },
                        chb_objects))
                    return false;
            return true;
        }

        /// Each root creates its objects: a second root searches as a fresh
        /// native space after the first explored its tree.
        static bool
        roots() {
            Gecode::Model model;
            ObjectFamily::Handles h = ObjectFamily::build(model);
            post_combined_merit(model, h, false);
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            for (int i = 0; i < 2; i++) {
                ObjectFamily::Native native;
                post_combined_merit(native, false);
                if (!same_tree<ObjectFamily>(native, *compiled.root(), h)) {
                    olog << "root " << i << " differs from a fresh native space\n";
                    return false;
                }
            }
            return true;
        }

        /// Aliasing keeps the declared variables, so positions still match.
        static bool
        barriers() {
            for (ModelCompileLevel level : {ModelCompileLevel::Basic, ModelCompileLevel::Full}) {
                AliasAction native;
                Gecode::Model model;
                const auto x = AliasFamily::build(model);
                branch(model, x, INT_VAR_ACTION_SIZE_MAX(action(model, x, 0.9)), INT_VAL_MIN());
                if (!same_tree<AliasFamily>(native, *model.compile(level).root(), x)) {
                    olog << "aliasing changes a declared object at level " << static_cast<int>(level) << '\n';
                    return false;
                }
            }
            return true;
        }

        /// Invalid declarations and selectors with foreign or default handles
        /// are rejected at posting and change nothing.
        static bool
        rejects() {
            Gecode::Model model;
            const IntRef i = model.int_var(0, 3);
            const BoolRef b = model.bool_var();
            Gecode::Model other;
            const IntRef foreign = other.int_var(0, 3);
            const ModelIntAction foreign_action = action(other, {foreign});
            const auto revision = Inspector::revision(model);
            const bool declarations =
                throws<ModelInvalidArgument>([&] { (void)action(model, {i}, 1.5); }, "decay must lie in [0,1]") &&
                throws<ModelInvalidArgument>([&] { (void)afc(model, {b}, -0.5); }, "decay must lie in [0,1]") &&
                throws<ModelInvalidHandle>([&] { (void)chb(model, {foreign}); }, "belongs to another model") &&
                throws<ModelInvalidArgument>([&] { (void)chb(model, {i + 1}); }, "") &&
                Inspector::revision(model) == revision && model.operation_count() == 0;
            if (!declarations)
                return false;
            const ModelBoolCHB own = chb(model, {b});
            const IntRef fixed = model.int_var(2, 2);
            Gecode::Model copy = model;
            const ModelIntCHB copy_only = chb(copy, {i});
            const auto posted = Inspector::revision(model);
            const std::size_t operations = model.operation_count();
            const char* unrelated = "invalid or unrelated branching object declaration";
            const bool selectors =
                throws<ModelInvalidHandle>(
                    [&] { branch(model, {i}, INT_VAR_ACTION_MAX(foreign_action), INT_VAL_MIN()); }, unrelated) &&
                throws<ModelInvalidHandle>(
                    [&] { branch(model, {fixed}, INT_VAR_ACTION_SIZE_MIN(foreign_action), INT_VAL_MIN()); },
                    unrelated) &&
                throws<ModelInvalidHandle>(
                    [&] { assign(model, {fixed}, INT_VAR_AFC_MAX(ModelIntAFC()), INT_ASSIGN_MIN()); }, unrelated) &&
                throws<ModelInvalidHandle>(
                    [&] {
                        branch(model, {i}, tiebreak(INT_VAR_SIZE_MIN(), INT_VAR_CHB_MAX(copy_only)), INT_VAL_MIN());
                    },
                    unrelated) &&
                throws<ModelInvalidHandle>(
                    [&] { branch(model, {b}, BOOL_VAR_CHB_MIN(ModelBoolCHB()), BOOL_VAL_MIN()); }, unrelated) &&
                Inspector::revision(model) == posted && model.operation_count() == operations;
            if (!selectors)
                return false;
            // A copy accepts the declarations of its source.
            branch(copy, {b}, BOOL_VAR_CHB_MAX(own), BOOL_VAL_MIN());
            branch(model, {b}, BOOL_VAR_CHB_MAX(own), BOOL_VAL_MIN());
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            std::vector<ModelVariableGroup> groups;
            for (const ModelVariableGroup& group : compiled.variable_groups())
                if (group.source == ModelVariableGroupSource::Branch)
                    groups.push_back(group);
            (void)compiled.root(
                ModelBranchPlan(groups, INT_VAR_NONE(), INT_VAL_MIN(), BOOL_VAR_CHB_MAX(own), BOOL_VAL_MIN()));
            if (!throws<ModelInvalidHandle>(
                    [&] {
                        (void)compiled.root(ModelBranchPlan(groups, INT_VAR_NONE(), INT_VAL_MIN(),
                                                            BOOL_VAR_CHB_MAX(ModelBoolCHB()), BOOL_VAL_MIN()));
                    },
                    unrelated))
                return false;
            const std::unique_ptr<ModelSpace> root = compiled.root();
            (void)root->object(own);
            return throws<ModelInvalidHandle>([&] { (void)root->object(foreign_action); }, "unrelated declaration") &&
                   throws<ModelInvalidHandle>([&] { (void)root->object(ModelIntAFC()); }, "unrelated declaration");
        }

    public:
        DeclaredBranchObjects() : Test::Base("Model::Runtime::Branching::DeclaredObjects") {}
        bool
        run() override {
            return selectors() && merits() && roots() && barriers() && rejects();
        }
    } declared_branch_objects;

    /// A branch filter can read a declared object when root propagation
    /// runs during lowering, as it does for a fixed-task cumulative.
    class BranchObjectsDuringRootPropagation : public Test::Base {
    public:
        BranchObjectsDuringRootPropagation() : Test::Base("Model::Runtime::Branching::ObjectsDuringRootPropagation") {}
        bool
        run() override {
            Gecode::Model model;
            const IntRefArray starts = model.int_vars(2, 0, 3);
            const IntRef one = model.int_var(1, 1);
            const ModelIntAction activity = action(model, starts);
            cumulative(model, one, starts, {one, one}, {one, one});
            branch(model, starts, INT_VAR_NONE(), INT_VAL_MIN(), [activity](const Space& home, IntVar, int) {
                (void)down_cast<const ModelSpace&>(home).object(activity);
                return true;
            });
            const std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Direct).root();
            return check(root->status() == SS_BRANCH, "the root branches");
        }
    } branch_objects_during_root_propagation;

    /// A custom post callback can read an object declared before it.
    class BranchObjectsInPostCallback : public Test::Base {
    public:
        BranchObjectsInPostCallback() : Test::Base("Model::Runtime::Branching::ObjectsInPostCallback") {}
        bool
        run() override {
            Gecode::Model model;
            const IntRefArray x = model.int_vars(2, 0, 3);
            const ModelIntAction activity = action(model, x);
            post(model, "reads-action", {{x[0], x[1]}}, ModelPropagatorCallback([activity](ModelPropagatorContext& c) {
                     (void)down_cast<ModelSpace&>(c.home()).object(activity);
                 }));
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            const std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Direct).root();
            return check(root->status() == SS_BRANCH, "the root branches");
        }
    } branch_objects_in_post_callback;

    /// A space that holds the fixed variables that fill solution values.
    class ValueSpace : public Space {
    public:
        ValueSpace() = default;
        ValueSpace(ValueSpace& s) = default;
        Space*
        copy() override {
            return new ValueSpace(*this);
        }
    };

    /// Return integer solution values storing \a values.
    IntSolutionValues
    int_solution_values(std::initializer_list<int> values) {
        ValueSpace home;
        IntVarArgs x;
        for (int v : values)
            x << IntVar(home, v, v);
        IntSolutionValues sv(x.size());
        sv.update(x);
        return sv;
    }

    /// Return Boolean solution values storing \a values.
    IntSolutionValues
    bool_solution_values(std::initializer_list<int> values) {
        ValueSpace home;
        BoolVarArgs x;
        for (int v : values)
            x << BoolVar(home, v, v);
        IntSolutionValues sv(x.size());
        sv.update(x);
        return sv;
    }
#ifdef GECODE_HAS_SET_VARS

    /// Return set solution values storing \a values.
    SetSolutionValues
    set_solution_values(std::initializer_list<IntSet> values) {
        ValueSpace home;
        SetVarArgs x;
        for (const IntSet& v : values)
            x << SetVar(home, v, v);
        SetSolutionValues sv(x.size());
        sv.update(x);
        return sv;
    }
#endif
#ifdef GECODE_HAS_FLOAT_VARS

    /// Return float solution values storing \a values.
    FloatSolutionValues
    float_solution_values(std::initializer_list<double> values) {
        ValueSpace home;
        FloatVarArgs x;
        for (double v : values)
            x << FloatVar(home, v, v);
        FloatSolutionValues sv(x.size());
        sv.update(x);
        return sv;
    }
#endif

    /// Return the node count of DFS over the native posting of \a c.
    template <class Family>
    unsigned long int
    native_nodes(const typename Family::Case& c) {
        typename Family::Native native;
        Family::post(native, c);
        DFS<typename Family::Native> search(&native);
        while (std::unique_ptr<typename Family::Native> solution{search.next()}) {
        }
        return search.statistics().node;
    }

    /// Whether \a model prints a branching with a conflict set of two.
    bool
    prints_last_conflict(const Gecode::Model& model) {
        std::ostringstream text;
        print(text, model.compile(ModelCompileLevel::Direct));
        return text.str().contains(" lc=2");
    }

    /// Whether DFS finds the same solutions with the same node and fail
    /// counts below \a native and the root of \a compiled.
    template <class Family, class Handles>
    bool
    same_search(typename Family::Native& native, const CompiledModel& compiled, const Handles& x) {
        DFS<typename Family::Native> native_search(&native);
        DFS<ModelSpace> model_search(compiled.root().get());
        while (true) {
            std::unique_ptr<typename Family::Native> expected(native_search.next());
            std::unique_ptr<ModelSpace> actual(model_search.next());
            if (!expected || !actual) {
                if (expected || actual)
                    return false;
                break;
            }
            if (Family::text(*expected) != Family::text(*actual, x))
                return false;
        }
        return native_search.statistics().node == model_search.statistics().node &&
               native_search.statistics().fail == model_search.statistics().fail;
    }

    /// Six queens, whose search fails often enough for last-conflict
    /// selection to change the tree.
    struct QueensFamily {
        using Case = IntSelectorFamily::Case;
        static constexpr int n = 6;
        class Native : public Space {
        public:
            IntVarArray x;
            Native() : x(*this, n, 0, n - 1) {
                distinct(*this, x);
                for (int i = 0; i < n; i++)
                    for (int j = i + 1; j < n; j++) {
                        linear(*this, IntArgs({1, -1}), IntVarArgs({x[i], x[j]}), IRT_NQ, j - i);
                        linear(*this, IntArgs({1, -1}), IntVarArgs({x[i], x[j]}), IRT_NQ, i - j);
                    }
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        static std::vector<IntRef>
        build(Gecode::Model& model) {
            std::vector<IntRef> x;
            x.reserve(n);
            for (int i = 0; i < n; i++)
                x.push_back(model.int_var(0, n - 1));
            distinct(model, x);
            for (int i = 0; i < n; i++)
                for (int j = i + 1; j < n; j++) {
                    linear(model, IntArgs({1, -1}), {x[i], x[j]}, IRT_NQ, j - i);
                    linear(model, IntArgs({1, -1}), {x[i], x[j]}, IRT_NQ, i - j);
                }
            return x;
        }
        static void
        post(Native& home, const Case& c) {
            branch(home, home.x, c.variables, c.values);
        }
        static void
        post(Gecode::Model& model, const std::vector<IntRef>& x, const Case& c) {
            branch(model, x, c.variables, c.values);
        }
        static std::string
        text(const Native& s) {
            return native_text(s.x);
        }
        static std::string
        text(const ModelSpace& s, const std::vector<IntRef>& x) {
            return model_text(s, x);
        }
    };

    /// Two integers and an auxiliary integer that a solution-guided
    /// branching names first; full compilation would project it.
    struct SolutionProjectionFamily {
        class Native : public Space {
        public:
            IntVarArray x;
            IntVar z;
            Native() : x(*this, 2, 0, 1), z(*this, 5, 7) {
                linear(*this, IntArgs({1, 1, -1}), IntVarArgs({x[0], x[1], z}), IRT_EQ, -5);
                rel(*this, z, IRT_NQ, 6);
            }
            Native(Native& s) : Space(s) {
                x.update(*this, s.x);
                z.update(*this, s.z);
            }
            Space*
            copy() override {
                return new Native(*this);
            }
        };
        struct Handles {
            Gecode::Model::IntRefArray x;
            IntAux z;
        };
        static Handles
        build(Gecode::Model& model) {
            Handles h{model.int_vars(2, 0, 1), model.int_aux(5, 7)};
            linear(model, IntArgs({1, 1, -1}), {h.x[0], h.x[1], h.z}, IRT_EQ, -5);
            rel(model, h.z != 6);
            return h;
        }
        static std::string
        text(const Native& s) {
            return native_text(s.x);
        }
        static std::string
        text(const ModelSpace& s, const Handles& h) {
            return model_text(s, h.x);
        }
    };

    /// Three distinct integers whose sum is minimized.
    void
    post_solution_objective(Gecode::Model& model, const Gecode::Model::IntRefArray& x, const IntSolutionValues& sv) {
        distinct(model, x);
        branch(model, x, INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MAX()));
        minimize(model, x[0] + x[1] + x[2]);
    }

    /// The native posting of post_solution_objective, storing each restart
    /// solution in its handle.
    class NativeSolutionScript : public IntMinimizeSpace {
    public:
        IntVarArray x;
        IntVar c;
        IntSolutionValues sv;
        explicit NativeSolutionScript(const IntSolutionValues& sv0) : x(*this, 3, 0, 4), c(*this, 0, 12), sv(sv0) {
            distinct(*this, x);
            branch(*this, x, INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MAX()));
            linear(*this, x, IRT_EQ, c);
        }
        NativeSolutionScript(NativeSolutionScript& s) : IntMinimizeSpace(s), sv(s.sv) {
            x.update(*this, s.x);
            c.update(*this, s.c);
        }
        Space*
        copy() override {
            return new NativeSolutionScript(*this);
        }
        IntVar
        cost() const override {
            return c;
        }
        void
        hub(HubContext& hc) override {
            if (hc.engine() == MetaEngine::Restart && hc.event() == MetaEvent::Solution)
                sv.update(down_cast<const NativeSolutionScript&>(*hc.last()).x);
            IntMinimizeSpace::hub(hc);
        }
    };

    /// A Model script that stores each restart solution in its handle.
    class ModelSolutionScript : public ModelScript {
        IntSolutionValues sv;
        Gecode::Model::IntRefArray x;

    public:
        ModelSolutionScript(const Gecode::Options& options, const CompiledModel& model, IntSolutionValues sv0,
                            Gecode::Model::IntRefArray x0)
            : ModelScript(options, model), sv(std::move(sv0)), x(x0) {}
        ModelSolutionScript(ModelSolutionScript& s) = default;
        Space*
        copy() override {
            return new ModelSolutionScript(*this);
        }
        void
        hub(HubContext& hc) override {
            if (hc.engine() == MetaEngine::Restart && hc.event() == MetaEvent::Solution)
                sv.update(down_cast<const ModelSolutionScript&>(*hc.last()).var(x));
            ModelScript::hub(hc);
        }
        /// Return the values of the integers
        std::string
        text() const {
            return model_text(*this, x);
        }
    };

    /**
     * Last-conflict variable selection and solution-guided value selection
     * search as their native posting does, keep the positions of the
     * solution values through compilation, share the handle with the
     * caller, and are rejected where native posting rejects them.
     */
    class BranchLastConflictSolution : public Test::Base {
        static bool
        int_selectors() {
            using Case = IntSelectorFamily::Case;
            const Rnd r(7);
            const IntSolutionValues sv = int_solution_values({3, 0, 1});
            const Case plain = {{INT_VAR_SIZE_MIN(), INT_VAL_MIN()}};
            const Case lc = {{INT_VAR_LAST_CONFLICT(2, INT_VAR_SIZE_MIN()), INT_VAL_MIN()}};
            // The family must fail, or last-conflict selection changes nothing.
            if (native_nodes<QueensFamily>(plain) == native_nodes<QueensFamily>(lc)) {
                olog << "last-conflict selection does not change the queens tree\n";
                return false;
            }
            const Case queens[] = {
                lc,
                {{tiebreak(INT_VAR_LAST_CONFLICT(2, INT_VAR_DEGREE_MAX()), INT_VAR_SIZE_MIN()), INT_VAL_MIN()}},
                {{INT_VAR_LAST_CONFLICT(1, INT_VAR_RND(r)), INT_VAL_MAX()}},
                {{INT_VAR_LAST_CONFLICT(2, INT_VAR_SIZE_MAX()), INT_VAL_SPLIT_MIN()}},
            };
            if (!same_selector_searches<QueensFamily>(queens, "queens last-conflict"))
                return false;
            const Case cases[] = {
                lc,
                {{INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MIN())}},
                {{INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MED())}},
                {{INT_VAR_SIZE_MIN(), INT_VAL_SOLUTION(sv, INT_VAL_MAX())}},
                {{INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_RND(r))}},
                {{INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MIN()), true}},
                {{INT_VAR_LAST_CONFLICT(2, INT_VAR_SIZE_MIN()), INT_VAL_SOLUTION(sv, INT_VAL_MAX())}},
            };
            return same_selector_searches<IntSelectorFamily>(cases, "integer last-conflict or solution");
        }

        static bool
        bool_selectors() {
            using Case = BoolSelectorFamily::Case;
            const Rnd r(11);
            const IntSolutionValues sv = bool_solution_values({1, 0, 1, 1});
            const Case cases[] = {
                {BOOL_VAR_LAST_CONFLICT(2, BOOL_VAR_NONE()), BOOL_VAL_MIN()},
                {BOOL_VAR_LAST_CONFLICT(1, BOOL_VAR_DEGREE_MAX()), BOOL_VAL_MAX()},
                {BOOL_VAR_NONE(), BOOL_VAL_SOLUTION(sv, BOOL_VAL_MIN())},
                {BOOL_VAR_NONE(), BOOL_VAL_SOLUTION(sv, BOOL_VAL_RND(r))},
            };
            // The family does not fail, so the printed record shows the conflict set.
            Gecode::Model model;
            const auto x = BoolSelectorFamily::build(model);
            BoolSelectorFamily::post(model, x, cases[0]);
            return same_selector_searches<BoolSelectorFamily>(cases, "Boolean last-conflict or solution") &&
                   check(prints_last_conflict(model), "a Boolean branching keeps its conflict set");
        }

#ifdef GECODE_HAS_SET_VARS
        static bool
        set_selectors() {
            using Case = SetSelectorFamily::Case;
            const SetSolutionValues sv = set_solution_values({IntSet({1, 3}), IntSet::empty, IntSet({2})});
            const Case cases[] = {
                {SET_VAR_LAST_CONFLICT(2, SET_VAR_SIZE_MIN()), SET_VAL_MIN_INC()},
                {SET_VAR_NONE(), SET_VAL_SOLUTION(sv, SET_VAL_MIN_INC()), false, nullptr, set_print},
                {SET_VAR_NONE(), SET_VAL_SOLUTION(sv, SET_VAL_MAX_EXC()), false, nullptr, set_print},
            };
            Gecode::Model model;
            const auto x = SetSelectorFamily::build(model);
            SetSelectorFamily::post(model, x, cases[0]);
            return same_selector_searches<SetSelectorFamily>(cases, "set last-conflict or solution") &&
                   same_function_tree<SetSelectorFamily>(cases[1]) && same_function_tree<SetSelectorFamily>(cases[2]) &&
                   check(prints_last_conflict(model), "a set branching keeps its conflict set");
        }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
        static bool
        float_selectors() {
            using Case = FloatSelectorFamily::Case;
            const Rnd r(17);
            const FloatSolutionValues sv =
                float_solution_values({FloatSelectorFamily::above_one(10), FloatSelectorFamily::above_one(1),
                                       FloatSelectorFamily::above_one(7)});
            const Case cases[] = {
                {FLOAT_VAR_LAST_CONFLICT(2, FLOAT_VAR_SIZE_MIN()), FLOAT_VAL_SPLIT_MIN()},
                {FLOAT_VAR_NONE(), FLOAT_VAL_SOLUTION(sv, FLOAT_VAL_SPLIT_MIN())},
                {FLOAT_VAR_NONE(), FLOAT_VAL_SOLUTION(sv, FLOAT_VAL_SPLIT_RND(r))},
            };
            Gecode::Model model;
            const auto x = FloatSelectorFamily::build(model);
            FloatSelectorFamily::post(model, x, cases[0]);
            return same_selector_searches<FloatSelectorFamily>(cases, "float last-conflict or solution") &&
                   check(prints_last_conflict(model), "a float branching keeps its conflict set");
        }
#endif

        /// A declared merit object composes with last-conflict selection.
        static bool
        declared_merit() {
            IntSelectorFamily::Native native;
            branch(native, native.x, INT_VAR_LAST_CONFLICT(2, INT_VAR_AFC_MAX(1.0)), INT_VAL_MIN());
            Gecode::Model model;
            const auto x = IntSelectorFamily::build(model);
            branch(model, x, INT_VAR_LAST_CONFLICT(2, INT_VAR_AFC_MAX(afc(model, x))), INT_VAL_MIN());
            return check(same_search<IntSelectorFamily>(native, model.compile(ModelCompileLevel::Direct), x),
                         "declared AFC with last-conflict selection searches as natively");
        }

        /// Repeated, aliased and projected variables keep their solution
        /// positions.
        static bool
        positions() {
            const IntSolutionValues sv = int_solution_values({3, 1, 2, 0});
            IntSelectorFamily::Native repeated_native;
            branch(repeated_native,
                   IntVarArgs({repeated_native.x[0], repeated_native.x[0], repeated_native.x[1], repeated_native.x[2]}),
                   INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MIN()));
            Gecode::Model repeated;
            const auto r = IntSelectorFamily::build(repeated);
            branch(repeated, {r[0], r[0], r[1], r[2]}, INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MIN()));
            if (!same_tree<IntSelectorFamily>(repeated_native, *repeated.compile(ModelCompileLevel::Basic).root(), r)) {
                olog << "deduplication moves solution positions\n";
                return false;
            }
            const IntSolutionValues aliased = int_solution_values({2, 0, 3});
            for (ModelCompileLevel level : {ModelCompileLevel::Basic, ModelCompileLevel::Full}) {
                AliasFamily::Native native;
                branch(native, native.x, INT_VAR_SIZE_MAX(), INT_VAL_SOLUTION(aliased, INT_VAL_MAX()));
                Gecode::Model model;
                const auto x = AliasFamily::build(model);
                branch(model, x, INT_VAR_SIZE_MAX(), INT_VAL_SOLUTION(aliased, INT_VAL_MAX()));
                if (!same_tree<AliasFamily>(native, *model.compile(level).root(), x)) {
                    olog << "aliasing moves solution positions at level " << static_cast<int>(level) << '\n';
                    return false;
                }
            }
            const IntSolutionValues projected = int_solution_values({7, 1, 1});
            SolutionProjectionFamily::Native native;
            branch(native, IntVarArgs({native.z, native.x[0], native.x[1]}), INT_VAR_NONE(),
                   INT_VAL_SOLUTION(projected, INT_VAL_MIN()));
            Gecode::Model model;
            const SolutionProjectionFamily::Handles h = SolutionProjectionFamily::build(model);
            branch(model, {h.z, h.x[0], h.x[1]}, INT_VAR_NONE(), INT_VAL_SOLUTION(projected, INT_VAL_MIN()));
            return check(same_tree<SolutionProjectionFamily>(native, *model.compile(ModelCompileLevel::Full).root(), h),
                         "projection keeps solution positions");
        }

        /// A last-conflict branching without functions still drops repeats.
        static bool
        last_conflict_optimizes() {
            Gecode::Model model;
            const auto x = model.int_vars(2, 0, 3);
            distinct(model, x);
            branch(model, {x[0], x[0], x[1]}, INT_VAR_LAST_CONFLICT(2, INT_VAR_SIZE_MIN()), INT_VAL_MIN());
            std::ostringstream text;
            print(text, model.compile(ModelCompileLevel::Basic));
            const std::string printed = text.str();
            const std::size_t line = printed.find("branch-int");
            const std::size_t open = printed.find('[', line);
            const std::size_t close = printed.find(']', open);
            if (line == std::string::npos || open == std::string::npos || close == std::string::npos)
                return check(false, "the compiled model prints its branching");
            const std::string operands = printed.substr(open, close - open);
            return check(std::ranges::count(operands, 'i') == 2 && printed.find("lc=2", close) != std::string::npos,
                         "a last-conflict branching drops a repeated variable");
        }

        /// Every root of an artifact reads the handle that the caller updates.
        static bool
        shared_handle() {
            IntSolutionValues sv(4);
            Gecode::Model model;
            const auto x = IntSelectorFamily::build(model);
            branch(model, x, INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MIN()));
            const CompiledModel compiled = model.compile();
            const std::vector<int> first = solve(compiled).solution().values(x);
            std::optional<ModelSolution> last;
            for (const ModelSolution& solution : solutions(compiled))
                last = solution;
            if (!last || last->values(x) == first)
                return check(false, "the model has two solutions");
            sv.update(last->space().var(x));
            return check(solve(compiled).solution().values(x) == last->values(x),
                         "a later root follows the updated values");
        }

        /// A script storing each restart solution searches as natively.
        static bool
        restart_hub() {
            const IntSolutionValues native_values(3);
            NativeSolutionScript native(native_values);
            Search::Options native_options;
            native_options.cutoff = Search::Cutoff::constant(2);
            RBS<NativeSolutionScript, BAB> native_search(&native, native_options);
            const IntSolutionValues model_values(3);
            Gecode::Model model;
            const auto x = model.int_vars(3, 0, 4);
            post_solution_objective(model, x, model_values);
            Gecode::Options options("ModelLastConflictSolutionHub");
            ModelSolutionScript script(options, model.compile(ModelCompileLevel::Direct), model_values, x);
            Search::Options model_options;
            model_options.cutoff = Search::Cutoff::constant(2);
            RBS<ModelSolutionScript, BAB> model_search(&script, model_options);
            while (true) {
                std::unique_ptr<NativeSolutionScript> expected(native_search.next());
                std::unique_ptr<ModelSolutionScript> actual(model_search.next());
                if (!expected || !actual)
                    return check(!expected && !actual, "both restart searches end together");
                if (native_text(expected->x) != actual->text())
                    return check(false, "restart solutions follow the native sequence");
            }
        }

        /// Symmetry breaking accepts solution-guided selection, as natively.
        static bool
        symmetries() {
            const IntSolutionValues sv = int_solution_values({2, 0, 1, 1});
            using M = Gecode::Model::IntRefArray;
            using N = SymmetryGridFamily::Native;
            return same_symmetry_tree<SymmetryGridFamily>(
                "integer solution values",
                [&sv](N& home) {
                    branch(home, home.x, INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MIN()),
                           native_symmetries({variable_symmetry(IntVarArgs({home.x[0], home.x[1], home.x[2]}))}));
                },
                [&sv](Gecode::Model& model, const M& x) {
                    branch(model, x, INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MIN()),
                           {variable_symmetry({x[0], x[1], x[2]})});
                });
        }

        /// Posting rejects what native posting rejects, and changes nothing.
        static bool
        rejects() {
            Gecode::Model model;
            const auto i = model.int_vars(3, 0, 3);
            const auto b = model.bool_vars(3);
            const IntSolutionValues sv(3);
            const IntVarBranch lc = INT_VAR_LAST_CONFLICT(2, INT_VAR_SIZE_MIN());
            const BoolVarBranch blc = BOOL_VAR_LAST_CONFLICT(2, BOOL_VAR_DEGREE_MAX());
            using U = UnsupportedLastConflict;
            const bool posting =
                rejects_symmetry<U>(model, "integer tiebreak",
                                    [&] { branch(model, i, tiebreak(INT_VAR_DEGREE_MAX(), lc), INT_VAL_MIN()); }) &&
                rejects_symmetry<U>(model, "Boolean tiebreak",
                                    [&] { branch(model, b, tiebreak(BOOL_VAR_DEGREE_MAX(), blc), BOOL_VAL_MIN()); }) &&
                rejects_symmetry<U>(model, "all values", [&] { branch(model, i, lc, INT_VALUES_MIN()); }) &&
                rejects_symmetry<U>(model, "integer assignment", [&] { assign(model, i, lc, INT_ASSIGN_MIN()); }) &&
                rejects_symmetry<U>(model, "Boolean assignment", [&] { assign(model, b, blc, BOOL_ASSIGN_MIN()); }) &&
                rejects_symmetry<U>(model, "integer symmetries",
                                    [&] { branch(model, i, lc, INT_VAL_MIN(), {variable_symmetry(i)}); }) &&
                // Native checks last conflict before the LDSB value selection.
                rejects_symmetry<U>(model, "integer symmetries with a split",
                                    [&] { branch(model, i, lc, INT_VAL_SPLIT_MIN(), {variable_symmetry(i)}); }) &&
                rejects_symmetry<U>(model, "Boolean symmetries",
                                    [&] { branch(model, b, blc, BOOL_VAL_MIN(), {variable_symmetry(b)}); }) &&
                rejects_symmetry<U>(model, "empty integer assignment",
                                    [&] { assign(model, Gecode::Model::IntExprArgs(), lc, INT_ASSIGN_MIN()); }) &&
                rejects_symmetry<U>(model, "empty Boolean assignment",
                                    [&] { assign(model, Gecode::Model::BoolExprArgs(), blc, BOOL_ASSIGN_MIN()); });
            if (!posting)
                return false;
            branch(model, i, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            std::vector<ModelVariableGroup> groups;
            for (const ModelVariableGroup& group : compiled.variable_groups())
                if (group.source == ModelVariableGroupSource::Branch)
                    groups.push_back(group);
            // One conflict set per group is supported; tiebreaks and solution values are not.
            (void)compiled.root(ModelBranchPlan(groups, lc, INT_VAL_MIN(), blc, BOOL_VAL_MIN()));
            return throws<U>(
                       [&] {
                           (void)compiled.root(ModelBranchPlan(groups, tiebreak(INT_VAR_SIZE_MIN(), lc), INT_VAL_MIN(),
                                                               BOOL_VAR_NONE(), BOOL_VAL_MIN()));
                       },
                       "") &&
                   throws<ModelInvalidArgument>(
                       [&] {
                           (void)compiled.root(ModelBranchPlan(groups, INT_VAR_NONE(),
                                                               INT_VAL_SOLUTION(sv, INT_VAL_MIN()), BOOL_VAR_NONE(),
                                                               BOOL_VAL_MIN()));
                       },
                       "solution-guided value selection is unsupported");
        }

#ifdef GECODE_HAS_SET_VARS
        static bool
        set_rejects() {
            Gecode::Model model;
            const auto s = model.set_vars(2, IntSet::empty, IntSet(0, 2));
            const SetSolutionValues sv(2);
            const SetVarBranch lc = SET_VAR_LAST_CONFLICT(2, SET_VAR_SIZE_MIN());
            return rejects_symmetry<UnsupportedLastConflict>(
                       model, "set symmetries with last conflict",
                       [&] { branch(model, s, lc, SET_VAL_MIN_INC(), {variable_symmetry(s)}); }) &&
                   rejects_symmetry<Int::LDSBBadValueSelection>(model, "set symmetries with solution values",
                                                                [&] {
                                                                    branch(model, s, SET_VAR_NONE(),
                                                                           SET_VAL_SOLUTION(sv, SET_VAL_MIN_INC()),
                                                                           {variable_symmetry(s)});
                                                                }) &&
                   rejects_symmetry<UnsupportedLastConflict>(model, "set assignment",
                                                             [&] { assign(model, s, lc, SET_ASSIGN_MIN_INC()); }) &&
                   rejects_symmetry<UnsupportedLastConflict>(
                       model, "set tiebreak",
                       [&] { branch(model, s, tiebreak(SET_VAR_DEGREE_MAX(), lc), SET_VAL_MIN_INC()); }) &&
                   set_rejects_empty();
        }

        /// An empty branching is rejected as a nonempty one is.
        static bool
        set_rejects_empty() {
            Gecode::Model model;
            const Gecode::Model::SetExprArgs none;
            const SetSolutionValues sv(1);
            const SetVarBranch lc = SET_VAR_LAST_CONFLICT(2, SET_VAR_SIZE_MIN());
            return rejects_symmetry<UnsupportedLastConflict>(model, "empty set assignment",
                                                             [&] { assign(model, none, lc, SET_ASSIGN_MIN_INC()); }) &&
                   rejects_symmetry<UnsupportedLastConflict>(
                       model, "empty set tiebreak",
                       [&] { branch(model, none, tiebreak(SET_VAR_DEGREE_MAX(), lc), SET_VAL_MIN_INC()); }) &&
                   rejects_symmetry<Int::LDSBBadValueSelection>(
                       model, "empty set symmetries with solution values", [&] {
                           branch(model, none, SET_VAR_NONE(), SET_VAL_SOLUTION(sv, SET_VAL_MIN_INC()),
                                  ModelSymmetries());
                       });
        }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
        static bool
        float_rejects() {
            Gecode::Model model;
            const auto f = model.float_vars(2, 0.0, 1.0);
            const FloatVarBranch lc = FLOAT_VAR_LAST_CONFLICT(2, FLOAT_VAR_SIZE_MIN());
            return rejects_symmetry<UnsupportedLastConflict>(model, "float assignment",
                                                             [&] { assign(model, f, lc, FLOAT_ASSIGN_MIN()); }) &&
                   rejects_symmetry<UnsupportedLastConflict>(
                       model, "float tiebreak",
                       [&] { branch(model, f, tiebreak(FLOAT_VAR_DEGREE_MAX(), lc), FLOAT_VAL_SPLIT_MIN()); }) &&
                   rejects_symmetry<UnsupportedLastConflict>(
                       model, "empty float assignment",
                       [&] { assign(model, Gecode::Model::FloatExprArgs(), lc, FLOAT_ASSIGN_MIN()); }) &&
                   rejects_symmetry<UnsupportedLastConflict>(model, "empty float tiebreak", [&] {
                       branch(model, Gecode::Model::FloatExprArgs(), tiebreak(FLOAT_VAR_DEGREE_MAX(), lc),
                              FLOAT_VAL_SPLIT_MIN());
                   });
        }
#endif

    public:
        BranchLastConflictSolution() : Test::Base("Model::Runtime::Branching::LastConflictSolution") {}
        bool
        run() override {
            if (!int_selectors() || !bool_selectors() || !declared_merit() || !positions() ||
                !last_conflict_optimizes() || !shared_handle() || !restart_hub() || !symmetries() || !rejects())
                return false;
#ifdef GECODE_HAS_SET_VARS
            if (!set_selectors() || !set_rejects())
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            if (!float_selectors() || !float_rejects())
                return false;
#endif
            return true;
        }
    } branch_last_conflict_solution;

    /// Return a selector of \a Branch with the selection code \a code.
    template <class Branch>
    Branch
    unknown_selector(int code) {
        if constexpr (std::is_constructible_v<Branch, typename Branch::Select, BranchTbl>)
            return Branch(static_cast<Branch::Select>(code), BranchTbl());
        else
            return Branch(static_cast<Branch::Select>(code));
    }

    /// Selection codes that native posting does not know are rejected as
    /// natively, before any narrowing.
    class BranchUnknownSelectors : public Test::Base {
        /// Whether native posting of \a post throws \a Exception.
        template <class Exception, class Post>
        static bool
        native_throws(Post post) {
            IntSelectorFamily::Native home;
            try {
                post(home);
            } catch (const Exception&) {
                return true;
            }
            return false;
        }

    public:
        BranchUnknownSelectors() : Test::Base("Model::Runtime::Branching::UnknownSelectors") {}
        bool
        run() override {
            using Unknown = Int::UnknownBranching;
            const auto var = unknown_selector<IntVarBranch>(256);
            const auto val = unknown_selector<IntValBranch>(128);
            if (!check(native_throws<Unknown>([&](Space& home) {
                           branch(home, IntVarArgs(static_cast<IntSelectorFamily::Native&>(home).x), var,
                                  INT_VAL_MIN());
                       }) &&
                           native_throws<Unknown>([&](Space& home) {
                               branch(home, IntVarArgs(static_cast<IntSelectorFamily::Native&>(home).x), INT_VAR_NONE(),
                                      val);
                           }),
                       "native posting rejects the codes"))
                return false;
            Gecode::Model model;
            const auto i = model.int_vars(2, 0, 3);
            const auto b = model.bool_vars(2);
            bool rejected =
                rejects_symmetry<Unknown>(model, "integer variable", [&] { branch(model, i, var, INT_VAL_MIN()); }) &&
                rejects_symmetry<Unknown>(
                    model, "negative integer variable",
                    [&] { branch(model, i, unknown_selector<IntVarBranch>(-1), INT_VAL_MIN()); }) &&
                rejects_symmetry<Unknown>(
                    model, "integer tiebreak",
                    [&] { branch(model, i, tiebreak(INT_VAR_SIZE_MIN(), var), INT_VAL_MIN()); }) &&
                rejects_symmetry<Unknown>(model, "integer value", [&] { branch(model, i, INT_VAR_NONE(), val); }) &&
                rejects_symmetry<Unknown>(
                    model, "integer assignment",
                    [&] { assign(model, i, INT_VAR_NONE(), unknown_selector<IntAssign>(128)); }) &&
                rejects_symmetry<Unknown>(
                    model, "Boolean variable",
                    [&] { branch(model, b, unknown_selector<BoolVarBranch>(256), BOOL_VAL_MIN()); }) &&
                rejects_symmetry<Unknown>(
                    model, "Boolean value",
                    [&] { branch(model, b, BOOL_VAR_NONE(), unknown_selector<BoolValBranch>(128)); }) &&
                rejects_symmetry<Unknown>(model, "Boolean assignment", [&] {
                    assign(model, b, BOOL_VAR_NONE(), unknown_selector<BoolAssign>(128));
                });
#ifdef GECODE_HAS_SET_VARS
            const auto s = model.set_vars(2, IntSet::empty, IntSet(0, 2));
            const Gecode::Model::SetExprArgs no_sets;
            rejected = rejected &&
                       rejects_symmetry<Set::UnknownBranching>(
                           model, "set variable",
                           [&] { branch(model, s, unknown_selector<SetVarBranch>(256), SET_VAL_MIN_INC()); }) &&
                       rejects_symmetry<Set::UnknownBranching>(
                           model, "set value",
                           [&] { branch(model, no_sets, SET_VAR_NONE(), unknown_selector<SetValBranch>(128)); }) &&
                       rejects_symmetry<Set::UnknownBranching>(model, "set assignment", [&] {
                           assign(model, s, SET_VAR_NONE(), unknown_selector<SetAssign>(128));
                       });
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            const auto f = model.float_vars(2, 0.0, 1.0);
            const Gecode::Model::FloatExprArgs no_floats;
            rejected =
                rejected &&
                rejects_symmetry<Float::UnknownBranching>(
                    model, "float variable",
                    [&] { branch(model, no_floats, unknown_selector<FloatVarBranch>(256), FLOAT_VAL_SPLIT_MIN()); }) &&
                rejects_symmetry<Float::UnknownBranching>(
                    model, "float value",
                    [&] { branch(model, f, FLOAT_VAR_NONE(), unknown_selector<FloatValBranch>(128)); }) &&
                rejects_symmetry<Float::UnknownBranching>(model, "float assignment", [&] {
                    assign(model, f, FLOAT_VAR_NONE(), unknown_selector<FloatAssign>(128));
                });
#endif
            return rejected;
        }
    } branch_unknown_selectors;

}} // namespace Test::Model

// STATISTICS: test-model-runtime
