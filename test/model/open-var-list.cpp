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
 * Open integer variable lists: parity with native open lists for search,
 * transitions, branch functions and optimization, and the identity and
 * output of the lists in roots, clones and copied models.
 */

#include <gecode/model.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/semantic.hh"
#include "test/model/support.hh"

#include <memory>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;

    /// The values of each list of one solution, in list order
    using ListValues = std::vector<std::vector<int>>;

    /// The solutions of a search in order and its node and fail counts
    struct SearchTrace {
        std::vector<ListValues> solutions;
        unsigned long int nodes = 0;
        unsigned long int fails = 0;
    };

    /// Return the values of \a x, or {-1} unless \a x is complete
    std::vector<int>
    list_values(const OpenIntVarList& x) {
        if (!x.length().assigned() || x.known_length() != x.length().val())
            return {-1};
        std::vector<int> values;
        for (int i = 0; i < x.known_length(); i++) {
            if (!x[i].assigned())
                return {-1};
            values.push_back(x[i].val());
        }
        return values;
    }

    /// Return the trace of \a Engine over \a root, reading \a lists from
    /// each solution.
    template <template <class> class Engine, class Root, class Lists>
    SearchTrace
    trace_search(Root& root, Lists lists) {
        Engine<Root> search(&root);
        SearchTrace trace;
        while (std::unique_ptr<Root> solution{search.next()})
            trace.solutions.push_back(lists(*solution));
        trace.nodes = search.statistics().node;
        trace.fails = search.statistics().fail;
        return trace;
    }

    /// Whether \a a and \a b have the same solutions, nodes and fails
    bool
    same_trace(const SearchTrace& a, const SearchTrace& b) {
        return a.solutions == b.solutions && a.nodes == b.nodes && a.fails == b.fails;
    }

    /// The compile levels after Direct
    constexpr ModelCompileLevel optimizing_levels[] = {ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                                                       ModelCompileLevel::Full};

    /// The branching of the route problems
    enum class RouteBranch {
        Incremental, ///< Assign the current prefix before extending it
        Length       ///< Choose the route length first
    };

    /// The objective of the route problems
    enum class RouteGoal { Satisfy, Shortest, Longest };

    /// Return the routes from node 0 to node 4 of the open-route graph
    DFA
    route_paths() {
        return DFA(5,
                   {{5, 0, 0},
                    {0, 1, 1},
                    {0, 2, 2},
                    {0, 4, 4},
                    {1, 2, 2},
                    {1, 4, 4},
                    {2, 1, 1},
                    {2, 3, 3},
                    {3, 2, 2},
                    {3, 4, 4}},
                   {4});
    }

    /// Native open-route problem
    class NativeRoute : public Space {
    public:
        OpenIntVarList route;
        RouteGoal goal;
        NativeRoute(RouteBranch branching, RouteGoal goal0) : route(*this, IntSet(0, 4), 5), goal(goal0) {
            extensional(*this, route, route_paths());
            distinct(*this, route);
            if (branching == RouteBranch::Length)
                branch(*this, route.length(), INT_VAL_MIN());
            branch(*this, route, INT_VAR_NONE(), INT_VAL_MIN());
        }
        NativeRoute(NativeRoute& s) : Space(s), goal(s.goal) {
            route.update(*this, s.route);
        }
        Space*
        copy() override {
            return new NativeRoute(*this);
        }
        void
        constrain(const Space& best) override {
            const int length = static_cast<const NativeRoute&>(best).route.length().val();
            rel(*this, route.length(), goal == RouteGoal::Shortest ? IRT_LT : IRT_GR, length);
        }
    };

    /// Post the open-route problem in \a model and return its list
    OpenIntRefList
    post_route(Gecode::Model& model, RouteBranch branching, RouteGoal goal) {
        const OpenIntRefList route = model.open_int_list(IntSet(0, 4), 5);
        extensional(model, route, route_paths());
        distinct(model, route);
        if (branching == RouteBranch::Length)
            branch(model, route.length(), INT_VAL_MIN());
        branch(model, route, INT_VAR_NONE(), INT_VAL_MIN());
        if (goal == RouteGoal::Shortest)
            minimize(model, route.length());
        if (goal == RouteGoal::Longest)
            maximize(model, route.length());
        return route;
    }

    /// Return the trace of \a engine over a root of \a model at \a level
    template <template <class> class Engine>
    SearchTrace
    model_trace(const Gecode::Model& model, ModelCompileLevel level, std::vector<OpenIntRefList> lists) {
        const std::unique_ptr<ModelSpace> root = model.compile(level).root();
        return trace_search<Engine>(*root, [&lists](const ModelSpace& solution) {
            ListValues values;
            for (const OpenIntRefList& list : lists)
                values.push_back(list_values(solution.var(list)));
            return values;
        });
    }

    /**
     * Base of the open-list parity fixtures, which count as the semantic
     * registrations of the open-list posting functions.
     */
    class OpenListTest : public Semantic::Test {
    public:
        OpenListTest(const std::string& name, std::string signature)
            : Semantic::Test(
                  "OpenList::" + name, std::move(signature), Semantic::Shape{0, 0, 0, 0},
                  [](Gecode::Model&, const Semantic::ModelVariables&, const Semantic::Posting&) {},
                  Semantic::default_level()) {}

    protected:
        Semantic::Reference
        expected_solutions(const Semantic::Posting&) const override {
            return {};
        }
        /// Whether \a model traces like \a native at O0 and has its
        /// solutions at the optimizing levels, reporting under \a what.
        template <template <class> class Engine>
        static bool
        matches_native(const Gecode::Model& model, const std::vector<OpenIntRefList>& lists, const SearchTrace& native,
                       const std::string& what) {
            if (!check(!native.solutions.empty(), (what + ": native solutions").c_str()) ||
                !check(same_trace(model_trace<Engine>(model, ModelCompileLevel::Direct, lists), native),
                       (what + ": Direct trace").c_str()))
                return false;
            for (ModelCompileLevel level : optimizing_levels)
                if (!check(model_trace<Engine>(model, level, lists).solutions == native.solutions,
                           (what + ": solutions at level " + std::to_string(static_cast<int>(level))).c_str()))
                    return false;
            return true;
        }
    };

    /// Open-route parity for both branchings and for both objectives
    class RouteParity : public OpenListTest {
        static bool
        satisfies(RouteBranch branching, const std::string& what) {
            NativeRoute native(branching, RouteGoal::Satisfy);
            const SearchTrace expected = trace_search<DFS>(
                native, [](const NativeRoute& solution) { return ListValues{list_values(solution.route)}; });
            Gecode::Model model;
            const OpenIntRefList route = post_route(model, branching, RouteGoal::Satisfy);
            return matches_native<DFS>(model, {route}, expected, what);
        }
        static bool
        optimizes(RouteGoal goal, const std::string& what) {
            NativeRoute native(RouteBranch::Incremental, goal);
            const SearchTrace expected = trace_search<BAB>(
                native, [](const NativeRoute& solution) { return ListValues{list_values(solution.route)}; });
            Gecode::Model model;
            const OpenIntRefList route = post_route(model, RouteBranch::Incremental, goal);
            if (goal == RouteGoal::Shortest &&
                !check(expected.solutions.size() > 1U, (what + ": improving solutions").c_str()))
                return false;
            return matches_native<BAB>(model, {route}, expected, what);
        }

    public:
        RouteParity() : OpenListTest("Route", "extensional(Model&,OpenIntRefList,const DFA&,IntPropLevel)") {}
        bool
        run() override {
            return satisfies(RouteBranch::Incremental, "incremental branching") &&
                   satisfies(RouteBranch::Length, "length-first branching") &&
                   optimizes(RouteGoal::Shortest, "shortest route") && optimizes(RouteGoal::Longest, "longest route");
        }
    } route_parity;

    /// Return the value at position \a i of \a other if \a x allows it,
    /// else the maximum of \a x.
    int
    follow_value(const OpenIntVarList& other, IntVar x, int i) {
        if (i < other.known_length() && other[i].assigned() && x.in(other[i].val()))
            return other[i].val();
        return x.max();
    }

    /// Whether position \a i is even
    bool
    even_position(const Space&, IntVar, int i) {
        return i % 2 == 0;
    }

    /// Native problem with a filtered branching and a value function that
    /// reads another list
    class NativeFunctions : public Space {
    public:
        OpenIntVarList leader;
        OpenIntVarList follower;
        NativeFunctions() : leader(*this, IntSet(0, 2), 3), follower(*this, IntSet(0, 2), 3) {
            rel(*this, leader.length(), IRT_EQ, follower.length());
            distinct(*this, follower);
            branch(*this, leader, INT_VAR_NONE(), INT_VAL_MAX(), &even_position);
            branch(*this, leader, INT_VAR_NONE(), INT_VAL_MIN());
            branch(*this, follower, INT_VAR_NONE(), INT_VAL([](const Space& home, IntVar x, int i) {
                return follow_value(static_cast<const NativeFunctions&>(home).leader, x, i);
            }));
        }
        NativeFunctions(NativeFunctions& s) : Space(s) {
            leader.update(*this, s.leader);
            follower.update(*this, s.follower);
        }
        Space*
        copy() override {
            return new NativeFunctions(*this);
        }
    };

    /// Parity of a filtered branching and a value function that reads
    /// another list through ModelSpace::var
    class FunctionParity : public OpenListTest {
    public:
        FunctionParity() : OpenListTest("Functions", "distinct(Model&,OpenIntRefList,IntPropLevel)") {}
        bool
        run() override {
            NativeFunctions native;
            const SearchTrace expected = trace_search<DFS>(native, [](const NativeFunctions& solution) {
                return ListValues{list_values(solution.leader), list_values(solution.follower)};
            });
            Gecode::Model model;
            const OpenIntRefList leader = model.open_int_list(IntSet(0, 2), 3);
            const OpenIntRefList follower = model.open_int_list(IntSet(0, 2), 3);
            rel(model, leader.length() == follower.length());
            distinct(model, follower);
            branch(model, leader, INT_VAR_NONE(), INT_VAL_MAX(), &even_position);
            branch(model, leader, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, follower, INT_VAR_NONE(), INT_VAL([leader](const Space& home, IntVar x, int i) {
                       return follow_value(static_cast<const ModelSpace&>(home).var(leader), x, i);
                   }));
            return matches_native<DFS>(model, {leader, follower}, expected, "branch functions");
        }
    } function_parity;

    /// Materialize the two \a tiles positions of path position \a i of
    /// \a path and constrain their sum to it.
    void
    link_tiles(Space& home, OpenIntVarList tiles, OpenIntVarList path, int i) {
        tiles.materialize(home, 2 * (i + 1));
        if (home.failed())
            return;
        linear(home, IntVarArgs({tiles[2 * i], tiles[2 * i + 1]}), IRT_EQ, path[i]);
    }

    /// Native problem whose path transition materializes the tiles
    class NativeTransition : public Space {
    public:
        OpenIntVarList tiles;
        OpenIntVarList path;
        NativeTransition()
            : tiles(*this, IntSet(0, 3), 4), path(
                                                 *this, IntSet(0, 3),
                                                 [](Space& home, OpenIntVarList x, int i) {
                                                     link_tiles(home, static_cast<NativeTransition&>(home).tiles, x, i);
                                                 },
                                                 2) {
            rel(*this, tiles.length() == 2 * path.length());
            rel(*this, path.length(), IRT_GQ, 1);
            branch(*this, path, INT_VAR_NONE(), INT_VAL_MIN());
            branch(*this, tiles, INT_VAR_NONE(), INT_VAL_MIN());
        }
        NativeTransition(NativeTransition& s) : Space(s) {
            tiles.update(*this, s.tiles);
            path.update(*this, s.path);
        }
        Space*
        copy() override {
            return new NativeTransition(*this);
        }
    };

    /// Parity of a transition that materializes another list
    class TransitionParity : public Test::Base {
    public:
        TransitionParity() : Test::Base("Model::OpenList::Transition") {}
        bool
        run() override {
            NativeTransition native;
            const SearchTrace expected = trace_search<DFS>(native, [](const NativeTransition& solution) {
                return ListValues{list_values(solution.tiles), list_values(solution.path)};
            });
            Gecode::Model model;
            const OpenIntRefList tiles = model.open_int_list(IntSet(0, 3), 4);
            const OpenIntRefList path = model.open_int_list(
                IntSet(0, 3),
                [tiles](Space& home, OpenIntVarList x, int i) {
                    link_tiles(home, static_cast<ModelSpace&>(home).var(tiles), x, i);
                },
                2);
            rel(model, tiles.length() == 2 * path.length());
            rel(model, path.length() >= 1);
            branch(model, path, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, tiles, INT_VAR_NONE(), INT_VAL_MIN());
            if (!check(!expected.solutions.empty(), "native transition solutions") ||
                !check(same_trace(model_trace<DFS>(model, ModelCompileLevel::Direct, {tiles, path}), expected),
                       "Direct transition trace"))
                return false;
            for (ModelCompileLevel level : optimizing_levels)
                if (!check(model_trace<DFS>(model, level, {tiles, path}).solutions == expected.solutions,
                           ("transition solutions at level " + std::to_string(static_cast<int>(level))).c_str()))
                    return false;
            return true;
        }
    } transition_parity;

    /// Identity of lists in roots, clones and copied models, and their output
    class ListIdentity : public Test::Base {
        /// Whether two roots and a clone extend their lists independently
        static bool
        independent_spaces() {
            Gecode::Model model;
            const OpenIntRefList route = post_route(model, RouteBranch::Incremental, RouteGoal::Satisfy);
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            const std::unique_ptr<ModelSpace> first = compiled.root();
            const std::unique_ptr<ModelSpace> second = compiled.root();
            first->var(route).materialize(*first, 2);
            if (first->status() == SS_FAILED || first->var(route).known_length() != 2 ||
                second->var(route).known_length() != 0)
                return false;
            const std::unique_ptr<ModelSpace> clone(first->clone());
            clone->var(route).materialize(*clone, 3);
            return clone->var(route).known_length() == 3 && first->var(route).known_length() == 2 &&
                   first->var(route.length()).varimp() == first->var(route).length().varimp() &&
                   clone->var(route.length()).varimp() == clone->var(route).length().varimp();
        }
        /// Whether a copied model resolves the lists of its source and keeps
        /// its own lists from the source
        static bool
        copied_model() {
            Gecode::Model base;
            const OpenIntRefList inherited = base.open_int_list(IntSet(0, 4), 5);
            Gecode::Model copy(base);
            const OpenIntRefList own = copy.open_int_list(IntSet(0, 1), 1);
            extensional(copy, inherited, route_paths());
            distinct(copy, inherited);
            branch(copy, inherited, INT_VAR_NONE(), INT_VAL_MIN());
            branch(copy, own, INT_VAR_NONE(), INT_VAL_MIN());
            const SearchTrace trace = model_trace<DFS>(copy, ModelCompileLevel::Basic, {inherited, own});
            bool rejected = false;
            try {
                distinct(base, own);
            } catch (const ModelInvalidHandle&) {
                rejected = true;
            }
            return rejected && !trace.solutions.empty() &&
                   trace.solutions.front()[0] == std::vector<int>({0, 1, 2, 3, 4});
        }
        /// Whether roots reject lists of other models and default handles
        static bool
        rejects_unrelated_lists() {
            Gecode::Model model;
            (void)model.open_int_list(IntSet(0, 1), 2);
            Gecode::Model other;
            const OpenIntRefList foreign = other.open_int_list(IntSet(0, 1), 2);
            const std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Direct).root();
            int rejections = 0;
            for (const OpenIntRefList& list : {foreign, OpenIntRefList()})
                try {
                    (void)root->var(list);
                } catch (const ModelInvalidHandle&) {
                    rejections++;
                }
            return rejections == 2 && !OpenIntRefList().valid() && foreign.valid();
        }
        /// Whether a branch plan keeps the open-list branching
        static bool
        plan_keeps_branching() {
            Gecode::Model model;
            const OpenIntRefList route = post_route(model, RouteBranch::Incremental, RouteGoal::Satisfy);
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            const std::unique_ptr<ModelSpace> planned = compiled.root(ModelBranchPlan());
            const SearchTrace plan_trace = trace_search<DFS>(*planned, [&route](const ModelSpace& solution) {
                return ListValues{list_values(solution.var(route))};
            });
            return plan_trace.solutions == model_trace<DFS>(model, ModelCompileLevel::Direct, {route}).solutions;
        }
        /// Whether output renders partial and complete lists
        static bool
        renders() {
            Gecode::Model model;
            const OpenIntRefList route = post_route(model, RouteBranch::Incremental, RouteGoal::Satisfy);
            output(model, route, ModelOutputFormat{","});
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            const std::unique_ptr<ModelSpace> root = compiled.root();
            std::ostringstream empty;
            compiled.render(empty, *root);
            root->var(route).materialize(*root, 2);
            if (root->status() == SS_FAILED)
                return false;
            std::ostringstream partial, expected_partial;
            compiled.render(partial, *root);
            expected_partial << root->var(route)[0] << "," << root->var(route)[1];
            DFS<ModelSpace> search(root.get());
            const std::unique_ptr<ModelSpace> solution(search.next());
            std::ostringstream complete;
            if (solution)
                compiled.render(complete, *solution);
            return empty.str().empty() && partial.str() == expected_partial.str() && solution &&
                   complete.str() == "0,1,2,3,4";
        }

    public:
        ListIdentity() : Test::Base("Model::OpenList::Identity") {}
        bool
        run() override {
            return check(independent_spaces(), "independent roots and clones") &&
                   check(copied_model(), "copied model") && check(rejects_unrelated_lists(), "unrelated lists") &&
                   check(plan_keeps_branching(), "branch plan") && check(renders(), "rendering");
        }
    } list_identity;

    /// The ways of constructing the integer list of a posting fixture
    enum class IntListForm {
        Set,              ///< Domain 0..2
        Full,             ///< Full domains
        DomainFunction,   ///< Domain i..i+1 for position i
        DomainTransition, ///< Domain function and transition
        Factory,          ///< Factory with domain 0..i+1 for position i
        FactoryTransition ///< Factory and transition
    };

    /// Return the domain i..i+1 of position \a i
    IntSet
    position_domain(int i) {
        return IntSet(i, i + 1);
    }

    /// Return a variable with domain 0..i+1 for position \a i
    IntVar
    position_factory(Space& home, int i) {
        return IntVar(home, 0, i + 1);
    }

    /// Exclude the value 1 at position 1 of \a x
    void
    position_transition(Space& home, OpenVarList<IntVar> x, int i) {
        if (i == 1)
            rel(home, x[i], IRT_NQ, 1);
    }

    /// Return a native list of \a form with maximal length \a max
    OpenIntVarList
    native_list(Space& home, IntListForm form, int max) {
        switch (form) {
        case IntListForm::Set:
            return OpenIntVarList(home, IntSet(0, 2), max);
        case IntListForm::Full:
            return OpenIntVarList(home, max);
        case IntListForm::DomainFunction:
            return OpenIntVarList(home, OpenIntVarList::Domain(&position_domain), max);
        case IntListForm::DomainTransition:
            return OpenIntVarList(home, OpenIntVarList::Domain(&position_domain), &position_transition, max);
        case IntListForm::Factory:
            return OpenIntVarList(home, OpenIntVarList::Factory(&position_factory), max);
        case IntListForm::FactoryTransition:
            return OpenIntVarList(home, OpenIntVarList::Factory(&position_factory), &position_transition, max);
        }
        GECODE_NEVER;
        return {};
    }

    /// Return a Model list of \a form with maximal length \a max
    OpenIntRefList
    model_list(Gecode::Model& model, IntListForm form, int max) {
        switch (form) {
        case IntListForm::Set:
            return model.open_int_list(IntSet(0, 2), max);
        case IntListForm::Full:
            return model.open_int_list(max);
        case IntListForm::DomainFunction:
            return model.open_int_list(OpenIntVarList::Domain(&position_domain), max);
        case IntListForm::DomainTransition:
            return model.open_int_list(OpenIntVarList::Domain(&position_domain), &position_transition, max);
        case IntListForm::Factory:
            return model.open_int_list(OpenIntVarList::Factory(&position_factory), max);
        case IntListForm::FactoryTransition:
            return model.open_int_list(OpenIntVarList::Factory(&position_factory), &position_transition, max);
        }
        GECODE_NEVER;
        return {};
    }

    /// Native posting on list \a x and variable \a y
    using NativePosting = void (*)(Space& home, const OpenIntVarList& x, IntVar y);
    /// Model posting on list \a x and variable \a y
    using ModelPosting = void (*)(Gecode::Model& model, OpenIntRefList x, IntRef y);

    /// The list, the extra variable, and the posting of a parity fixture
    struct PostingProblem {
        IntListForm form;
        int max;
        int y_min;
        int y_max;
        NativePosting native;
        ModelPosting model;
    };

    /// Native problem that posts a posting on a list and a variable and
    /// branches with the default list branching
    class NativePostingSpace : public Space {
    public:
        OpenIntVarList x;
        IntVar y;
        explicit NativePostingSpace(const PostingProblem& problem)
            : x(native_list(*this, problem.form, problem.max)), y(*this, problem.y_min, problem.y_max) {
            problem.native(*this, x, y);
            branch(*this, x);
            branch(*this, y, INT_VAL_MIN());
        }
        NativePostingSpace(NativePostingSpace& s) : Space(s) {
            x.update(*this, s.x);
            y.update(*this, s.y);
        }
        Space*
        copy() override {
            return new NativePostingSpace(*this);
        }
    };

    /// Return the value of \a y, or -2 unless it is assigned
    int
    variable_value(IntVar y) {
        return y.assigned() ? y.val() : -2;
    }

    /// Parity of one open-list posting with its native counterpart
    class PostingParity : public OpenListTest {
        PostingProblem problem;
        /// Return the DFS trace of \a model at \a level
        static SearchTrace
        model_posting_trace(const Gecode::Model& model, ModelCompileLevel level, OpenIntRefList x, IntRef y) {
            const std::unique_ptr<ModelSpace> root = model.compile(level).root();
            return trace_search<DFS>(*root, [x, y](const ModelSpace& solution) {
                return ListValues{list_values(solution.var(x)), {variable_value(solution.var(y))}};
            });
        }

    public:
        PostingParity(const std::string& name, std::string signature, PostingProblem problem0)
            : OpenListTest(name, std::move(signature)), problem(problem0) {}
        bool
        run() override {
            NativePostingSpace native(problem);
            const SearchTrace expected = trace_search<DFS>(native, [](const NativePostingSpace& solution) {
                return ListValues{list_values(solution.x), {variable_value(solution.y)}};
            });
            Gecode::Model model;
            const OpenIntRefList x = model_list(model, problem.form, problem.max);
            const IntRef y = model.int_var(problem.y_min, problem.y_max);
            problem.model(model, x, y);
            branch(model, x);
            branch(model, y, INT_VAL_MIN());
            if (!check(!expected.solutions.empty(), "native solutions") ||
                !check(same_trace(model_posting_trace(model, ModelCompileLevel::Direct, x, y), expected),
                       "Direct trace"))
                return false;
            for (ModelCompileLevel level : optimizing_levels)
                if (!check(model_posting_trace(model, level, x, y).solutions == expected.solutions,
                           ("solutions at level " + std::to_string(static_cast<int>(level))).c_str()))
                    return false;
            return true;
        }
    };

    constexpr const char* rel_signature = "rel(Model&,OpenIntRefList,IntRelType,IntPropLevel)";
    constexpr const char* min_signature = "min(Model&,OpenIntRefList,const Model::IntExpr&,IntPropLevel)";
    constexpr const char* max_signature = "max(Model&,OpenIntRefList,const Model::IntExpr&,IntPropLevel)";
    constexpr const char* sliding_sum_signature = "sliding_sum(Model&,OpenIntRefList,int,int,int,IntPropLevel)";

    PostingParity rel_less("Rel::LT", rel_signature,
                           {IntListForm::Set, 3, 0, 0,
                            [](Space& home, const OpenIntVarList& x, IntVar) { rel(home, x, IRT_LT); },
                            [](Gecode::Model& model, OpenIntRefList x, IntRef) { rel(model, x, IRT_LT); }});
    PostingParity rel_different(
        "Rel::NQ", rel_signature,
        {IntListForm::Set, 3, 0, 0, [](Space& home, const OpenIntVarList& x, IntVar) { rel(home, x, IRT_NQ, IPL_DOM); },
         [](Gecode::Model& model, OpenIntRefList x, IntRef) { rel(model, x, IRT_NQ, IPL_DOM); }});
    PostingParity precede_pair("Precede::Pair", "precede(Model&,OpenIntRefList,int,int,IntPropLevel)",
                               {IntListForm::Set, 3, 0, 0,
                                [](Space& home, const OpenIntVarList& x, IntVar) { precede(home, x, 0, 1); },
                                [](Gecode::Model& model, OpenIntRefList x, IntRef) { precede(model, x, 0, 1); }});
    PostingParity
        precede_values("Precede::Values", "precede(Model&,OpenIntRefList,const IntArgs&,IntPropLevel)",
                       {IntListForm::Set, 3, 0, 0,
                        [](Space& home, const OpenIntVarList& x, IntVar) { precede(home, x, IntArgs({0, 1, 2})); },
                        [](Gecode::Model& model, OpenIntRefList x, IntRef) { precede(model, x, IntArgs({0, 1, 2})); }});
    PostingParity sequence_window(
        "Sequence", "sequence(Model&,OpenIntRefList,const IntSet&,int,int,int,IntPropLevel)",
        {IntListForm::Set, 4, 0, 0,
         [](Space& home, const OpenIntVarList& x, IntVar) { sequence(home, x, IntSet(1, 1), 2, 1, 1); },
         [](Gecode::Model& model, OpenIntRefList x, IntRef) { sequence(model, x, IntSet(1, 1), 2, 1, 1); }});
    PostingParity sliding_sum_window(
        "SlidingSum", sliding_sum_signature,
        {IntListForm::Set, 4, 0, 0, [](Space& home, const OpenIntVarList& x, IntVar) { sliding_sum(home, x, 2, 1, 2); },
         [](Gecode::Model& model, OpenIntRefList x, IntRef) { sliding_sum(model, x, 2, 1, 2); }});
    PostingParity min_result("Min", min_signature,
                             {IntListForm::Set, 3, -1, 3,
                              [](Space& home, const OpenIntVarList& x, IntVar y) { min(home, x, y); },
                              [](Gecode::Model& model, OpenIntRefList x, IntRef y) { min(model, x, y); }});
    PostingParity max_result("Max", max_signature,
                             {IntListForm::Set, 3, -1, 3,
                              [](Space& home, const OpenIntVarList& x, IntVar y) { max(home, x, y); },
                              [](Gecode::Model& model, OpenIntRefList x, IntRef y) { max(model, x, y); }});
    PostingParity full_domain("Form::Full", min_signature,
                              {IntListForm::Full, 2, 0, 1,
                               [](Space& home, const OpenIntVarList& x, IntVar y) {
                                   min(home, x, y);
                                   max(home, x, y);
                               },
                               [](Gecode::Model& model, OpenIntRefList x, IntRef y) {
                                   min(model, x, y);
                                   max(model, x, y);
                               }});
    PostingParity domain_function("Form::Domain", rel_signature,
                                  {IntListForm::DomainFunction, 3, 0, 0,
                                   [](Space& home, const OpenIntVarList& x, IntVar) { rel(home, x, IRT_LT); },
                                   [](Gecode::Model& model, OpenIntRefList x, IntRef) { rel(model, x, IRT_LT); }});
    PostingParity domain_transition("Form::DomainTransition", rel_signature,
                                    {IntListForm::DomainTransition, 3, 0, 0,
                                     [](Space& home, const OpenIntVarList& x, IntVar) { rel(home, x, IRT_LQ); },
                                     [](Gecode::Model& model, OpenIntRefList x, IntRef) { rel(model, x, IRT_LQ); }});
    PostingParity factory("Form::Factory", sliding_sum_signature,
                          {IntListForm::Factory, 3, 0, 0,
                           [](Space& home, const OpenIntVarList& x, IntVar) { sliding_sum(home, x, 2, 1, 2); },
                           [](Gecode::Model& model, OpenIntRefList x, IntRef) { sliding_sum(model, x, 2, 1, 2); }});
    PostingParity factory_transition("Form::FactoryTransition", max_signature,
                                     {IntListForm::FactoryTransition, 3, 0, 2,
                                      [](Space& home, const OpenIntVarList& x, IntVar y) { max(home, x, y); },
                                      [](Gecode::Model& model, OpenIntRefList x, IntRef y) { max(model, x, y); }});

    /// The ways of constructing and branching on the Boolean list of the
    /// Boolean fixture
    enum class BoolListForm {
        Plain,            ///< Domains 0..1 and the default branching
        Transition,       ///< Transition and a selected branching
        Factory,          ///< Factory and a filtered branching
        FactoryTransition ///< Factory, transition and the default branching
    };

    /// Return a Boolean variable for position \a i, 0 at position 0
    BoolVar
    bool_factory(Space& home, int i) {
        return BoolVar(home, 0, i == 0 ? 0 : 1);
    }

    /// Exclude 1 at position 2 of \a x
    void
    bool_transition(Space& home, OpenVarList<BoolVar> x, int i) {
        if (i == 2)
            rel(home, x[i], IRT_EQ, 0);
    }

    /// Whether position \a i is odd
    bool
    odd_bool_position(const Space&, BoolVar, int i) {
        return i % 2 == 1;
    }

    /// Return the Boolean strings without two consecutive ones that end
    /// with a one
    DFA
    isolated_ones() {
        return DFA(0, {{0, 0, 0}, {0, 1, 1}, {1, 0, 0}}, {1});
    }

    /// Native Boolean list problem of \a form
    OpenBoolVarList
    native_bool_list(Space& home, BoolListForm form) {
        switch (form) {
        case BoolListForm::Plain:
            return OpenBoolVarList(home, 4);
        case BoolListForm::Transition:
            return OpenBoolVarList(home, &bool_transition, 4);
        case BoolListForm::Factory:
            return OpenBoolVarList(home, OpenBoolVarList::Factory(&bool_factory), 4);
        case BoolListForm::FactoryTransition:
            return OpenBoolVarList(home, OpenBoolVarList::Factory(&bool_factory), &bool_transition, 4);
        }
        GECODE_NEVER;
        return {};
    }

    /// Model Boolean list of \a form
    OpenBoolRefList
    model_bool_list(Gecode::Model& model, BoolListForm form) {
        switch (form) {
        case BoolListForm::Plain:
            return model.open_bool_list(4);
        case BoolListForm::Transition:
            return model.open_bool_list(&bool_transition, 4);
        case BoolListForm::Factory:
            return model.open_bool_list(OpenBoolVarList::Factory(&bool_factory), 4);
        case BoolListForm::FactoryTransition:
            return model.open_bool_list(OpenBoolVarList::Factory(&bool_factory), &bool_transition, 4);
        }
        GECODE_NEVER;
        return {};
    }

    /// Return the values of \a x, or {-1} unless \a x is complete
    std::vector<int>
    bool_list_values(const OpenBoolVarList& x) {
        if (!x.length().assigned() || x.known_length() != x.length().val())
            return {-1};
        std::vector<int> values;
        for (int i = 0; i < x.known_length(); i++) {
            if (!x[i].assigned())
                return {-1};
            values.push_back(x[i].val());
        }
        return values;
    }

    /// Native Boolean list problem
    class NativeBoolSpace : public Space {
    public:
        OpenBoolVarList x;
        explicit NativeBoolSpace(BoolListForm form) : x(native_bool_list(*this, form)) {
            extensional(*this, x, isolated_ones());
            switch (form) {
            case BoolListForm::Plain:
            case BoolListForm::FactoryTransition:
                branch(*this, x);
                break;
            case BoolListForm::Transition:
                branch(*this, x, BOOL_VAR_NONE(), BOOL_VAL_MAX());
                break;
            case BoolListForm::Factory:
                branch(*this, x, BOOL_VAR_NONE(), BOOL_VAL_MAX(), &odd_bool_position);
                branch(*this, x);
                break;
            }
        }
        NativeBoolSpace(NativeBoolSpace& s) : Space(s) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new NativeBoolSpace(*this);
        }
    };

    /// Parity of Boolean lists, their extensional constraint and branchings
    class BoolParity : public OpenListTest {
        BoolListForm form;

    public:
        BoolParity(const std::string& name, BoolListForm form0)
            : OpenListTest("Bool::" + name, "extensional(Model&,OpenBoolRefList,const DFA&,IntPropLevel)"),
              form(form0) {}
        bool
        run() override {
            NativeBoolSpace native(form);
            const SearchTrace expected = trace_search<DFS>(
                native, [](const NativeBoolSpace& solution) { return ListValues{bool_list_values(solution.x)}; });
            Gecode::Model model;
            const OpenBoolRefList x = model_bool_list(model, form);
            extensional(model, x, isolated_ones());
            switch (form) {
            case BoolListForm::Plain:
            case BoolListForm::FactoryTransition:
                branch(model, x);
                break;
            case BoolListForm::Transition:
                branch(model, x, BOOL_VAR_NONE(), BOOL_VAL_MAX());
                break;
            case BoolListForm::Factory:
                branch(model, x, BOOL_VAR_NONE(), BOOL_VAL_MAX(), &odd_bool_position);
                branch(model, x);
                break;
            }
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                            ModelCompileLevel::Advanced, ModelCompileLevel::Full}) {
                const std::unique_ptr<ModelSpace> root = model.compile(level).root();
                const SearchTrace trace = trace_search<DFS>(
                    *root, [x](const ModelSpace& solution) { return ListValues{bool_list_values(solution.var(x))}; });
                const std::string what = "level " + std::to_string(static_cast<int>(level));
                if (!check(!expected.solutions.empty(), "native solutions") ||
                    !check(level == ModelCompileLevel::Direct ? same_trace(trace, expected)
                                                              : trace.solutions == expected.solutions,
                           what.c_str()))
                    return false;
            }
            return true;
        }
    };

    BoolParity bool_plain("Plain", BoolListForm::Plain);
    BoolParity bool_transition_parity("Transition", BoolListForm::Transition);
    BoolParity bool_factory_parity("Factory", BoolListForm::Factory);
    BoolParity bool_factory_transition("FactoryTransition", BoolListForm::FactoryTransition);

    /// Output and identity of Boolean lists
    class BoolListOutput : public Test::Base {
    public:
        BoolListOutput() : Test::Base("Model::OpenList::BoolOutput") {}
        bool
        run() override {
            Gecode::Model model;
            const OpenBoolRefList x = model.open_bool_list(3);
            extensional(model, x, isolated_ones());
            rel(model, x.length() == 3);
            branch(model, x);
            output(model, x, ModelOutputFormat{","});
            ModelOutputFormat digits{","};
            digits.boolalpha = false;
            output(model, x, digits);
            const CompiledModel compiled = model.compile(ModelCompileLevel::Basic);
            const std::unique_ptr<ModelSpace> root = compiled.root();
            DFS<ModelSpace> search(root.get());
            const std::unique_ptr<ModelSpace> solution(search.next());
            std::ostringstream text;
            if (solution)
                compiled.render(text, *solution);
            return check(solution != nullptr, "solution") &&
                   check(solution->var(x).length().varimp() == solution->var(x.length()).varimp(), "length") &&
                   check(text.str() == "false,false,true0,0,1", text.str().c_str());
        }
    } bool_list_output;

    /// Native open route whose branching follows stored solution values
    class NativeSolutionRoute : public Space {
    public:
        OpenIntVarList route;
        NativeSolutionRoute(const IntSolutionValues& sv) : route(*this, IntSet(0, 4), 5) {
            extensional(*this, route, route_paths());
            distinct(*this, route);
            branch(*this, route, INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MAX()));
        }
        NativeSolutionRoute(NativeSolutionRoute& s) : Space(s) {
            route.update(*this, s.route);
        }
        Space*
        copy() override {
            return new NativeSolutionRoute(*this);
        }
    };

    /// A space that holds the fixed variables that fill solution values
    class ValueSpace : public Space {
    public:
        ValueSpace() = default;
        ValueSpace(ValueSpace& s) = default;
        Space*
        copy() override {
            return new ValueSpace(*this);
        }
    };

    /// Whether \a post throws UnsupportedLastConflict and leaves \a model
    /// unchanged.
    template <class Post>
    bool
    rejects_last_conflict(const Gecode::Model& model, Post post) {
        const auto revision = ModelSupport::Inspector::revision(model);
        try {
            post();
        } catch (const UnsupportedLastConflict&) {
            return ModelSupport::Inspector::revision(model) == revision;
        }
        return false;
    }

    /// Solution values follow list positions, and open lists reject
    /// last-conflict selection, as natively.
    class SolutionValueParity : public Test::Base {
    public:
        SolutionValueParity() : Test::Base("Model::OpenList::SolutionValues") {}
        bool
        run() override {
            ValueSpace home;
            IntVarArgs stored({IntVar(home, 2, 2), IntVar(home, 3, 3), IntVar(home, 4, 4)});
            IntSolutionValues sv(stored.size());
            sv.update(stored);
            NativeSolutionRoute native(sv);
            const SearchTrace expected = trace_search<DFS>(
                native, [](const NativeSolutionRoute& solution) { return ListValues{list_values(solution.route)}; });
            Gecode::Model model;
            const OpenIntRefList route = model.open_int_list(IntSet(0, 4), 5);
            extensional(model, route, route_paths());
            distinct(model, route);
            branch(model, route, INT_VAR_NONE(), INT_VAL_SOLUTION(sv, INT_VAL_MAX()));
            const OpenBoolRefList b = model.open_bool_list(3);
            return check(!expected.solutions.empty(), "native solutions") &&
                   check(same_trace(model_trace<DFS>(model, ModelCompileLevel::Direct, {route}), expected),
                         "solution values follow list positions") &&
                   check(rejects_last_conflict(model,
                                               [&] {
                                                   branch(model, route, INT_VAR_LAST_CONFLICT(2, INT_VAR_SIZE_MIN()),
                                                          INT_VAL_MIN());
                                               }),
                         "an integer list rejects last-conflict selection") &&
                   check(rejects_last_conflict(
                             model,
                             [&] { branch(model, b, BOOL_VAR_LAST_CONFLICT(2, BOOL_VAR_NONE()), BOOL_VAL_MIN()); }),
                         "a Boolean list rejects last-conflict selection");
        }
    } solution_value_parity;

}} // namespace Test::Model

// STATISTICS: test-model-runtime
