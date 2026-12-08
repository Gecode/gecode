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
#include <gecode/model.hh>
#include <gecode/model/records/distance.hh>
#include <gecode/model/passes.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <climits>
#include <functional>
#include <memory>
#include <utility>
#include <vector>

namespace Test::Model {

    using namespace Gecode;
    using ModelSupport::Compiled;
    using ModelSupport::Inspector;

    namespace {

        using Tuple = std::vector<int>;
        using Tuples = std::vector<Tuple>;
        using Bounds = std::vector<std::pair<int, int>>;
        using Refs = std::vector<IntRef>;
        using ModelPost = std::function<void(Gecode::Model&, const Refs&)>;
        using Predicate = std::function<bool(const Tuple&)>;

        constexpr ModelCompileLevel levels[] = {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                ModelCompileLevel::Advanced, ModelCompileLevel::Full};

        /// The row-major distances between four sites.
        const IntArgs site_matrix({0, 1, 3, 2, 1, 0, 2, 4, 3, 2, 0, 1, 2, 4, 1, 0});

        /// Twice the distance between sites on a line.
        int
        doubled_gap(int a, int b) {
            return a < b ? 2 * (b - a) : 2 * (a - b);
        }

        std::pair<unsigned int, unsigned int>
        actors(const Space& space) {
            unsigned int propagators = 0, branchers = 0;
            for (Propagators p(space, PropagatorGroup::all); p(); ++p)
                ++propagators;
            for (Branchers b(space, BrancherGroup::all); b(); ++b)
                ++branchers;
            return {propagators, branchers};
        }

        /// Return the expressions of \a x at \a positions.
        Gecode::Model::IntExprArgs
        at(const Refs& x, const std::vector<int>& positions) {
            Gecode::Model::IntExprArgs a;
            for (int i : positions)
                a << x[static_cast<std::size_t>(i)];
            return a;
        }

        /// Return the tuples within \a bounds satisfying \a holds, sorted.
        Tuples
        expected(const Bounds& bounds, const Predicate& holds) {
            Tuples tuples;
            Tuple t;
            for (const auto& bound : bounds)
                t.push_back(bound.first);
            while (true) {
                if (holds(t))
                    tuples.push_back(t);
                int i = static_cast<int>(bounds.size()) - 1;
                while (i >= 0 && t[i] == bounds[i].second) {
                    t[i] = bounds[i].first;
                    i--;
                }
                if (i < 0)
                    return tuples;
                t[i]++;
            }
        }

        /// Whether the values of \a t at \a positions are pairwise \a p apart.
        bool
        separated(const Tuple& t, const std::vector<int>& positions, int p) {
            if (p < 0)
                return false;
            for (std::size_t i = 0; i < positions.size(); i++)
                for (std::size_t j = i + 1; j < positions.size(); j++)
                    if (std::abs(t[positions[i]] - t[positions[j]]) < p)
                        return false;
            return true;
        }

        Tuples
        model_solutions(const CompiledModel& compiled, const Refs& x) {
            auto root = compiled.root();
            DFS<ModelSpace> search(root.get());
            Tuples tuples;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                Tuple tuple;
                for (IntRef variable : x)
                    tuple.push_back(solution->var(variable).val());
                tuples.push_back(tuple);
            }
            std::ranges::sort(tuples);
            return tuples;
        }

        /// Return a model over \a bounds, posted by \a post and branching.
        Refs
        prepare(Gecode::Model& m, const Bounds& bounds, const ModelPost& post) {
            Refs x;
            for (const auto& bound : bounds)
                x.push_back(m.int_var(bound.first, bound.second));
            post(m, x);
            branch(m, x, INT_VAR_NONE(), INT_VAL_MIN());
            return x;
        }

        /// Whether the Model posting has the solutions \a holds at every level.
        bool
        matches_predicate(const char* name, const Bounds& bounds, const Predicate& holds, const ModelPost& post,
                          ModelCompileOptions options = ModelCompileOptions()) {
            Gecode::Model m;
            const Refs x = prepare(m, bounds, post);
            const Tuples tuples = expected(bounds, holds);
            for (ModelCompileLevel level : levels) {
                options.level = level;
                if (model_solutions(m.compile(options), x) != tuples) {
                    olog << name << ": wrong solutions at level " << static_cast<int>(level) << '\n';
                    return false;
                }
            }
            return true;
        }

        /// Return options whose user pass aliases integer \a other to \a keep.
        ModelCompileOptions
        aliasing(std::uint32_t keep, std::uint32_t other) {
            ModelCompileOptions options;
            model_add_pass(options, "test/alias-distance-terms", ModelPassPlacement::before("normalization"),
                           [keep, other](ModelPassContext& context) { context.alias_int(keep, other); });
            return options;
        }

        /**
         * Whether \a post throws \a Exception and leaves the operation count
         * and edit revision of \a model unchanged.
         */
        template <class Exception, class Post>
        bool
        rejects(const Gecode::Model& model, const char* name, Post post) {
            const std::size_t operations = model.operation_count();
            const std::uint64_t revision = Inspector::revision(model);
            try {
                post();
            } catch (const Exception&) {
                if (model.operation_count() == operations && Inspector::revision(model) == revision)
                    return true;
                olog << name << ": rejection changed the model\n";
                return false;
            }
            olog << name << ": not rejected\n";
            return false;
        }

    } // namespace

    class InterDistanceSharedVariables : public Test::Base {
    public:
        InterDistanceSharedVariables() : Test::Base("Model::Posting::Distance::InterDistanceShared") {}
        bool
        run() override {
            return repeat_fails_at_root() && repeat_forces_zero() && predicates_hold();
        }

    private:
        /// [x,x] with a constant separation of one fails at every root.
        static bool
        repeat_fails_at_root() {
            Gecode::Model m;
            const IntRef x = m.int_var(0, 4);
            inter_distance(m, {x, x}, 1);
            for (ModelCompileLevel level : levels)
                if (m.compile(level).root()->status() != SS_FAILED) {
                    olog << "repeat with constant separation did not fail\n";
                    return false;
                }
            return true;
        }
        /// [x,x,y] with a variable separation fixes it to zero at every root.
        static bool
        repeat_forces_zero() {
            Gecode::Model m;
            const IntRef x = m.int_var(0, 4), y = m.int_var(0, 4), p = m.int_var(-1, 3);
            inter_distance(m, {x, x, y}, p);
            for (ModelCompileLevel level : levels) {
                const auto root = m.compile(level).root();
                if (root->status() == SS_FAILED || !root->var(p).assigned() || root->var(p).val() != 0) {
                    olog << "repeat did not force the separation to zero\n";
                    return false;
                }
            }
            return true;
        }
        static bool
        predicates_hold() {
            const std::vector<int> three = {0, 1, 2};
            const Bounds four = {{0, 3}, {0, 3}, {0, 3}, {-1, 3}};
            return matches_predicate(
                       "separation in positions", {{0, 3}, {0, 3}, {0, 3}},
                       [&](const Tuple& t) { return separated(t, three, t[2]); },
                       [&](Gecode::Model& m, const Refs& x) { inter_distance(m, at(x, three), x[2]); }) &&
                   matches_predicate(
                       "separation repeated in positions", {{0, 3}, {0, 3}}, [](const Tuple& t) { return t[1] == 0; },
                       [](Gecode::Model& m, const Refs& x) { inter_distance(m, at(x, {0, 1, 1}), x[1]); }) &&
                   matches_predicate(
                       "negative constant", {{0, 3}, {0, 3}}, [](const Tuple&) { return false; },
                       [](Gecode::Model& m, const Refs& x) { inter_distance(m, at(x, {0, 1}), -1); }) &&
                   matches_predicate(
                       "negative constant on no positions", {{0, 3}}, [](const Tuple&) { return false; },
                       [](Gecode::Model& m, const Refs&) { inter_distance(m, Gecode::Model::IntExprArgs(), -2); }) &&
                   matches_predicate(
                       "empty constant", {{0, 3}}, [](const Tuple&) { return true; },
                       [](Gecode::Model& m, const Refs&) { inter_distance(m, Gecode::Model::IntExprArgs(), 3); }) &&
                   matches_predicate(
                       "equal positions with constant", {{0, 3}, {0, 3}, {0, 3}}, [](const Tuple&) { return false; },
                       [&](Gecode::Model& m, const Refs& x) {
                           inter_distance(m, at(x, three), 1);
                           rel(m, x[0] == x[1]);
                       }) &&
                   matches_predicate(
                       "equal positions with variable", four, [](const Tuple& t) { return t[0] == t[1] && t[3] == 0; },
                       [&](Gecode::Model& m, const Refs& x) {
                           inter_distance(m, at(x, three), x[3]);
                           rel(m, x[0] == x[1]);
                       }) &&
                   matches_predicate(
                       "separation equal to a position", four,
                       [&](const Tuple& t) { return t[3] == t[0] && separated(t, three, t[3]); },
                       [&](Gecode::Model& m, const Refs& x) {
                           inter_distance(m, at(x, three), x[3]);
                           rel(m, x[3] == x[0]);
                       }) &&
                   matches_predicate(
                       "user-aliased positions with constant", {{0, 3}, {0, 3}, {0, 3}},
                       [](const Tuple&) { return false; },
                       [&](Gecode::Model& m, const Refs& x) { inter_distance(m, at(x, three), 2); }, aliasing(0, 1)) &&
                   matches_predicate(
                       "user-aliased positions with variable", four,
                       [](const Tuple& t) { return t[0] == t[1] && t[3] == 0; },
                       [&](Gecode::Model& m, const Refs& x) { inter_distance(m, at(x, three), x[3]); },
                       aliasing(0, 1)) &&
                   matches_predicate(
                       "user-aliased separation", four,
                       [&](const Tuple& t) { return t[3] == t[0] && separated(t, three, t[3]); },
                       [&](Gecode::Model& m, const Refs& x) { inter_distance(m, at(x, three), x[3]); }, aliasing(0, 3));
        }
    } inter_distance_shared_variables;

    class MinimumDistanceOrganization : public Test::Base {
    public:
        MinimumDistanceOrganization() : Test::Base("Model::Posting::Distance::MinimumDistanceOrganization") {}
        /// The organizations post different actors, so posting keeps the kind.
        bool
        run() override {
            std::pair<unsigned int, unsigned int> counts[2];
            int i = 0;
            for (MinDistancePropKind kind : {MDP_SINGLE, MDP_DECOMPOSED}) {
                Gecode::Model m;
                const auto x = m.int_vars(3, 0, 3);
                const IntRef z = m.int_var(0, 4);
                minimum_distance(m, {x[0], x[1], x[2]}, z, IntDistance(4, site_matrix), IPL_DEF, kind);
                counts[i++] = actors(*m.compile(ModelCompileLevel::Direct).root());
            }
            return counts[0] != counts[1];
        }
    } minimum_distance_organization;

    class DistanceRejection : public Test::Base {
    public:
        DistanceRejection() : Test::Base("Model::Posting::Distance::Rejection") {}
        bool
        run() override {
            Gecode::Model m;
            const auto x = m.int_vars(3, 0, 3);
            const IntRef z = m.int_var(0, 5);
            inter_distance(m, {x[0], x[1]}, 1);
            Gecode::Model other;
            const IntRef foreign = other.int_var(0, 1);
            const IntDistance d(4, site_matrix);
            const Gecode::Model::IntExprArgs three{x[0], x[1], x[2]};
            const Gecode::Model::IntExprArgs many(Refs(65537, x[0]));
            return rejects<ModelInvalidArgument>(m, "compound separation",
                                                 [&] { inter_distance(m, three, x[0] + 1); }) &&
                   rejects<ModelInvalidArgument>(m, "compound position",
                                                 [&] { inter_distance(m, {x[0] + 1, x[1]}, z); }) &&
                   rejects<ModelInvalidArgument>(
                       m, "inter_distance level",
                       [&] { inter_distance(m, three, 1, static_cast<IntPropLevel>(1024)); }) &&
                   rejects<Int::OutOfLimits>(m, "separation out of limits",
                                             [&] { inter_distance(m, three, INT_MAX); }) &&
                   rejects<ModelInvalidHandle>(m, "foreign separation", [&] { inter_distance(m, three, foreign); }) &&
                   rejects<ModelInvalidHandle>(m, "foreign position", [&] { inter_distance(m, {x[0], foreign}, 1); }) &&
                   rejects<Int::TooFewArguments>(m, "no positions",
                                                 [&] { minimum_distance(m, Gecode::Model::IntExprArgs(), z, d); }) &&
                   rejects<Int::TooFewArguments>(m, "one position",
                                                 [&] { minimum_distance(m, {x[0]}, z, d, IntArgs({0})); }) &&
                   rejects<Int::IllegalOperation>(
                       m, "unknown organization",
                       [&] { minimum_distance(m, three, z, d, IPL_DEF, static_cast<MinDistancePropKind>(7)); }) &&
                   rejects<Int::OutOfLimits>(m, "too many pairs", [&] { minimum_distance(m, many, z, d); }) &&
                   rejects<Int::ArgumentSizeMismatch>(
                       m, "requirement size", [&] { minimum_distance(m, three, z, d, IntArgs({0, 1, 1, 0})); }) &&
                   rejects<Int::OutOfLimits>(
                       m, "negative requirement",
                       [&] { minimum_distance(m, three, z, d, IntArgs({0, -1, 0, -1, 0, 0, 0, 0, 0})); }) &&
                   rejects<Int::IllegalOperation>(
                       m, "asymmetric requirements",
                       [&] { minimum_distance(m, three, z, d, IntArgs({0, 1, 0, 2, 0, 0, 0, 0, 0})); }) &&
                   rejects<Int::IllegalOperation>(
                       m, "requirement diagonal",
                       [&] { minimum_distance(m, three, z, d, IntArgs({0, 0, 0, 0, 1, 0, 0, 0, 0})); }) &&
                   rejects<ModelInvalidArgument>(m, "compound result", [&] { minimum_distance(m, three, z + 1, d); }) &&
                   rejects<ModelInvalidArgument>(m, "constant result",
                                                 [&] { minimum_distance(m, three, Gecode::Model::IntExpr(2), d); }) &&
                   rejects<ModelInvalidArgument>(
                       m, "minimum_distance level",
                       [&] { minimum_distance(m, three, z, d, static_cast<IntPropLevel>(1024)); }) &&
                   rejects<ModelInvalidHandle>(m, "foreign result", [&] { minimum_distance(m, three, foreign, d); }) &&
                   rejects<ModelInvalidHandle>(m, "foreign site", [&] { minimum_distance(m, {x[0], foreign}, z, d); });
        }
    } distance_rejection;

    class DistanceInspection : public Test::Base {
    public:
        DistanceInspection() : Test::Base("Model::Posting::Distance::Inspection") {}
        bool
        run() override {
            const std::pair<const char*, bool (*)()> checks[] = {{"compiled records", compiled_records},
                                                                 {"optimized records", optimized_records},
                                                                 {"pass records", pass_records},
                                                                 {"empty model", empty_model}};
            for (const auto& check : checks)
                if (!check.second()) {
                    olog << check.first << " failed\n";
                    return false;
                }
            return true;
        }

    private:
        static IntArgs
        requirements() {
            return IntArgs({0, 1, 2, 1, 0, 0, 2, 0, 0});
        }
        /// Post five records over int variables 0-3, separation 4, result 5.
        static void
        post_shapes(Gecode::Model& m) {
            const auto x = m.int_vars(4, 0, 3);
            const IntRef p = m.int_var(0, 2), z = m.int_var(0, 9);
            inter_distance(m, {x[0], x[1], x[2]}, 2);
            inter_distance(m, {x[1], x[3]}, p, IPL_BASIC);
            inter_distance(m, {x[0]}, -2);
            minimum_distance(m, {x[0], x[1], x[2]}, z, IntDistance(4, site_matrix), requirements(), IPL_BASIC,
                             MDP_DECOMPOSED);
            minimum_distance(m, {x[2], x[3]}, z, IntDistance(4, doubled_gap));
        }
        /// Whether the metric and requirements that \a Family reads from
        /// \a model survive compilation.
        template <class Family, class Model>
        static bool
        payloads(const Model& model) {
            const auto r = Family::requirements(model, 3);
            const IntArgs expected = requirements();
            if (r.size() != 9)
                return false;
            for (int i = 0; i < 9; i++)
                if (r[static_cast<std::size_t>(i)] != expected[i])
                    return false;
            const IntDistance& matrix = Family::distance(model, 3);
            const IntDistance& callable = Family::distance(model, 4);
            if (matrix.size() != 4 || matrix(0, 2) != 3 || matrix(1, 3) != 4 || callable.size() != 4 ||
                callable(3, 1) != 4 || !Family::requirements(model, 4).empty())
                return false;
            try {
                (void)Family::distance(model, 0);
                return false;
            } catch (const ModelOutOfRange&) {
                // Expected
            }
            return true;
        }
        static bool
        compiled_records() {
            Gecode::Model m;
            post_shapes(m);
            const CompiledModel compiled = m.compile(ModelCompileLevel::Direct);
            const auto r = Compiled::Distance::records(compiled);
            if (r.size() != 5)
                return false;
            const auto v0 = Compiled::Distance::variables(compiled, 0);
            const auto v1 = Compiled::Distance::variables(compiled, 1);
            const auto v3 = Compiled::Distance::variables(compiled, 3);
            if (r[0].opcode() != ModelDistanceOpcode::InterDistance || !r[0].constant_separation() ||
                r[0].has_requirements() || r[0].operand() != 2 || r[0].ipl() != IPL_DEF || v0.size() != 3 ||
                v0[0] != 0 || v0[2] != 2)
                return false;
            if (r[1].opcode() != ModelDistanceOpcode::InterDistance || r[1].constant_separation() ||
                r[1].has_requirements() || r[1].operand() != 4 || r[1].ipl() != IPL_BASIC || v1.size() != 2 ||
                v1[0] != 1 || v1[1] != 3)
                return false;
            if (!r[2].constant_separation() || static_cast<int>(r[2].operand()) != -2 ||
                Compiled::Distance::variables(compiled, 2).size() != 1)
                return false;
            if (r[3].opcode() != ModelDistanceOpcode::MinimumDistance || r[3].constant_separation() ||
                !r[3].has_requirements() || r[3].operand() != 5 || r[3].ipl() != IPL_BASIC ||
                r[3].organization() != MDP_DECOMPOSED || v3.size() != 3 || v3[1] != 1)
                return false;
            if (r[4].opcode() != ModelDistanceOpcode::MinimumDistance || r[4].constant_separation() ||
                r[4].has_requirements() || r[4].operand() != 5 || r[4].organization() != MDP_SINGLE ||
                Compiled::Distance::variables(compiled, 4).size() != 2 ||
                &Compiled::Distance::distance(compiled, 4) == &Compiled::Distance::distance(compiled, 3))
                return false;
            return Compiled::Distance::requirements(compiled, 0).empty() && payloads<Compiled::Distance>(compiled);
        }
        static bool
        optimized_records() {
            Gecode::Model m;
            post_shapes(m);
            for (auto level : {ModelCompileLevel::Basic, ModelCompileLevel::Full}) {
                const CompiledModel compiled = m.compile(level);
                if (Compiled::Distance::records(compiled).size() != 5 || !payloads<Compiled::Distance>(compiled))
                    return false;
            }
            return true;
        }
        static bool
        pass_records() {
            Gecode::Model m;
            post_shapes(m);
            ModelCompileOptions options(ModelCompileLevel::Direct);
            std::size_t seen = 0, variable_total = 0, requirement_total = 0;
            bool consistent = false, rejected = false;
            model_add_pass(options, "test/observe-distance", ModelPassPlacement::before("normalization"),
                           [&](ModelPassContext& context) {
                               const auto records = ModelDistance::records(context);
                               seen = records.size();
                               for (const auto& entry : records) {
                                   variable_total += ModelDistance::variables(context, entry.index).size();
                                   requirement_total += ModelDistance::requirements(context, entry.index).size();
                               }
                               consistent = payloads<ModelDistance>(context);
                               try {
                                   (void)ModelDistance::variables(context, seen);
                               } catch (const std::exception&) {
                                   rejected = true;
                               }
                           });
            (void)m.compile(options);
            return seen == 5 && variable_total == 11 && requirement_total == 9 && consistent && rejected;
        }
        static bool
        empty_model() {
            const CompiledModel empty;
            if (!Compiled::Distance::records(empty).empty())
                return false;
            Gecode::Model m;
            (void)m.int_var(0, 1);
            const CompiledModel unused = m.compile(ModelCompileLevel::Direct);
            return Compiled::Distance::records(unused).empty();
        }
    } distance_inspection;

} // namespace Test::Model

// STATISTICS: test-model
