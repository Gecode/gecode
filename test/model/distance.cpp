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
    using ModelSupport::rejects;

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
                           [keep, other](ModelPassContext& context) {
                               context.alias_int(ModelIntIndex(keep), ModelIntIndex(other));
                           });
            return options;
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
            const IntDistance d(4, site_matrix);
            const Gecode::Model::IntExprArgs three{x[0], x[1], x[2]};
            const Gecode::Model::IntExprArgs many(Refs(65537, x[0]));
            if (rejects<ModelInvalidArgument>(m, [&] { inter_distance(m, three, x[0] + 1); }) &&
                rejects<ModelInvalidArgument>(m, [&] { inter_distance(m, {x[0] + 1, x[1]}, z); }) &&
                rejects<Int::OutOfLimits>(m, [&] { inter_distance(m, three, INT_MAX); }) &&
                rejects<Int::TooFewArguments>(m, [&] { minimum_distance(m, Gecode::Model::IntExprArgs(), z, d); }) &&
                rejects<Int::TooFewArguments>(m, [&] { minimum_distance(m, {x[0]}, z, d, IntArgs({0})); }) &&
                rejects<Int::IllegalOperation>(
                    m, [&] { minimum_distance(m, three, z, d, IPL_DEF, static_cast<MinDistancePropKind>(7)); }) &&
                rejects<Int::OutOfLimits>(m, [&] { minimum_distance(m, many, z, d); }) &&
                rejects<Int::ArgumentSizeMismatch>(m,
                                                   [&] { minimum_distance(m, three, z, d, IntArgs({0, 1, 1, 0})); }) &&
                rejects<Int::OutOfLimits>(
                    m, [&] { minimum_distance(m, three, z, d, IntArgs({0, -1, 0, -1, 0, 0, 0, 0, 0})); }) &&
                rejects<Int::IllegalOperation>(
                    m, [&] { minimum_distance(m, three, z, d, IntArgs({0, 1, 0, 2, 0, 0, 0, 0, 0})); }) &&
                rejects<Int::IllegalOperation>(
                    m, [&] { minimum_distance(m, three, z, d, IntArgs({0, 0, 0, 0, 1, 0, 0, 0, 0})); }) &&
                rejects<ModelInvalidArgument>(m, [&] { minimum_distance(m, three, z + 1, d); }) &&
                rejects<ModelInvalidArgument>(m, [&] { minimum_distance(m, three, Gecode::Model::IntExpr(2), d); }))
                return true;
            olog << "distance posting was not rejected\n";
            return false;
        }
    } distance_rejection;

    class DistanceInspection : public Test::Base {
    public:
        DistanceInspection() : Test::Base("Model::Posting::Distance::Inspection") {}
        /// A user pass reads the positions, requirements and metric of each record.
        bool
        run() override {
            Gecode::Model m;
            const auto x = m.int_vars(3, 0, 3);
            const IntRef z = m.int_var(0, 9);
            const IntArgs required({0, 1, 2, 1, 0, 0, 2, 0, 0});
            inter_distance(m, {x[0], x[1], x[2]}, 2);
            minimum_distance(m, {x[0], x[1], x[2]}, z, IntDistance(4, site_matrix), required);
            ModelCompileOptions options(ModelCompileLevel::Direct);
            std::vector<std::size_t> variables, requirements;
            int metric = 0;
            model_add_pass(options, "test/observe-distance", ModelPassPlacement::before("normalization"),
                           [&](ModelPassContext& context) {
                               for (const auto& entry : ModelDistance::records(context)) {
                                   variables.push_back(ModelDistance::variables(context, entry.index).size());
                                   requirements.push_back(ModelDistance::requirements(context, entry.index).size());
                                   if (entry.record.opcode() == ModelDistanceOpcode::MinimumDistance)
                                       metric = ModelDistance::distance(context, entry.index)(0, 2);
                               }
                           });
            (void)m.compile(options);
            return variables == std::vector<std::size_t>({3, 3}) && requirements == std::vector<std::size_t>({0, 9}) &&
                   metric == 3;
        }
    } distance_inspection;

} // namespace Test::Model

// STATISTICS: test-model
