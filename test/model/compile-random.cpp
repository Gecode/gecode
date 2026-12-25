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

/*
 * Random models compiled at every level: the optimization passes keep
 * the solutions of the direct compile. The generator mixes the patterns the
 * passes look for (disequality cliques, implication chains over auxiliaries,
 * shared element payloads, repeated constraints, equalities, cumulative rows
 * over shared tasks) with arithmetic, reification and propagation levels.
 */

#include <gecode/model.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <cstdint>
#include <initializer_list>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::solution_set;
    using Rng = Support::RandomGenerator;

    /// The kinds of constraint a random model posts
    enum class Kind {
        Clique,            ///< Pairwise disequalities, some with an offset
        Disequality,       ///< a != b
        OffsetDisequality, ///< a - b != c
        Linear,            ///< A linear relation with small coefficients
        ReifiedLinear,     ///< a + b relation c, reified by a Boolean
        Element,           ///< result = shared[index]
        Clause,            ///< A clause over the Booleans
        Implication,       ///< a -> b
        ImplicationChain,  ///< A chain of implications
        Equality,          ///< a == b
        BoolEquality,      ///< Two equal Booleans
        Sum,               ///< a + b == c
        Cumulative,        ///< A cumulative row over the shared tasks
        Distinct,          ///< distinct over three integers
        ReifiedRelation,   ///< a relation b, reified by a Boolean
        Maximum,           ///< max(a, b) == c
        Absolute,          ///< abs(a) == b
        Product            ///< a * b == c
    };
    constexpr int kind_count = static_cast<int>(Kind::Product) + 1;
    /// The draw that repeats an earlier constraint, which CSE merges
    constexpr int duplicate_draw = kind_count;

    /// One random constraint over pool positions
    struct Constraint {
        Kind kind;
        /// Integer pool positions
        std::vector<int> ints;
        /// Boolean pool positions
        std::vector<int> bools;
        /// Constants: coefficients, offsets, demands or element values
        std::vector<int> constants;
        IntRelType relation = IRT_EQ;
        ReifyMode mode = RM_EQV;
        IntPropLevel ipl = IPL_DEF;
    };

    /**
     * The variables of a random model. The pools hold the shown variables
     * followed by auxiliaries that no solution reads, so the passes that
     * only touch auxiliaries get work.
     */
    struct Pool {
        std::vector<IntRef> shown_ints;
        std::vector<BoolRef> shown_bools;
        std::vector<Gecode::Model::IntExpr> ints;
        std::vector<Gecode::Model::BoolExpr> bools;
        /// The positions and durations of the tasks of every cumulative row
        std::vector<int> tasks, durations;
    };

    /// A random model with the description of its constraints
    struct RandomModel {
        Gecode::Model model;
        Pool pool;
        std::vector<Constraint> constraints;
    };

    /// Return \a count distinct positions below \a n in random order
    std::vector<int>
    sample(Rng& rng, int n, int count) {
        std::vector<int> positions(static_cast<std::size_t>(n));
        for (int i = 0; i < n; i++)
            positions[static_cast<std::size_t>(i)] = i;
        for (int i = 0; i < count; i++)
            std::swap(positions[static_cast<std::size_t>(i)], positions[static_cast<std::size_t>(i) + rng(n - i)]);
        positions.resize(static_cast<std::size_t>(count));
        return positions;
    }

    /// Return a random value in [\a min, \a max]
    int
    between(Rng& rng, int min, int max) {
        return min + rng(max - min + 1);
    }

    /// Return a random entry of \a values
    template <class Value>
    Value
    pick(Rng& rng, std::initializer_list<Value> values) {
        return values.begin()[rng(static_cast<int>(values.size()))];
    }

    IntPropLevel
    random_ipl(Rng& rng) {
        return pick(rng, {IPL_DEF, IPL_VAL, IPL_BND, IPL_DOM});
    }

    /// Return the expressions of \a positions in \a pool
    Gecode::Model::IntExprArgs
    int_args(const Pool& pool, const std::vector<int>& positions) {
        Gecode::Model::IntExprArgs args;
        for (int i : positions)
            args << pool.ints[static_cast<std::size_t>(i)];
        return args;
    }

    Gecode::Model::BoolExprArgs
    bool_args(const Pool& pool, const std::vector<int>& positions) {
        Gecode::Model::BoolExprArgs args;
        for (int i : positions)
            args << pool.bools[static_cast<std::size_t>(i)];
        return args;
    }

    /// Return the Model relation \a a \a irt \a b
    Gecode::Model::IntRelation
    relation(const Gecode::Model::IntExpr& a, IntRelType irt, const Gecode::Model::IntExpr& b) {
        switch (irt) {
        case IRT_EQ:
            return a == b;
        case IRT_NQ:
            return a != b;
        case IRT_LQ:
            return a <= b;
        case IRT_LT:
            return a < b;
        case IRT_GQ:
            return a >= b;
        case IRT_GR:
            return a > b;
        }
        throw std::logic_error("unknown integer relation");
    }

    /// Return the control \a b in \a mode
    Gecode::Model::Reify
    reify(const Gecode::Model::BoolExpr& b, ReifyMode mode) {
        switch (mode) {
        case RM_EQV:
            return eqv(b);
        case RM_IMP:
            return imp(b);
        case RM_RIMP:
            return rimp(b);
        }
        throw std::logic_error("unknown reification mode");
    }

    /// Post \a c on the variables of \a pool in \a model
    void
    post(Gecode::Model& model, const Pool& pool, const Constraint& c) {
        const Gecode::Model::IntExprArgs x = int_args(pool, c.ints);
        const Gecode::Model::BoolExprArgs b = bool_args(pool, c.bools);
        switch (c.kind) {
        case Kind::Clique:
            // constants[k] is the offset of the k-th pair, or 0 for a plain disequality
            for (int i = 0, k = 0; i < x.size(); i++)
                for (int j = i + 1; j < x.size(); j++, k++)
                    if (c.constants[static_cast<std::size_t>(k)] == 0)
                        rel(model, x[i] != x[j], c.ipl);
                    else
                        rel(model, x[i] - x[j] != c.constants[static_cast<std::size_t>(k)], c.ipl);
            return;
        case Kind::Disequality:
            rel(model, x[0] != x[1], c.ipl);
            return;
        case Kind::OffsetDisequality:
            rel(model, x[0] - x[1] != c.constants[0], c.ipl);
            return;
        case Kind::Linear:
            linear(model, IntArgs(c.constants.begin(), c.constants.end() - 1), x, c.relation, c.constants.back(),
                   c.ipl);
            return;
        case Kind::ReifiedLinear:
            linear(model, IntArgs{1, 1}, x, c.relation, c.constants[0], reify(b[0], c.mode), c.ipl);
            return;
        case Kind::Element:
            element(model, IntArgs(c.constants.begin(), c.constants.end()), x[0], 0, x[1], c.ipl);
            return;
        case Kind::Clause: {
            const std::size_t positives = static_cast<std::size_t>(c.constants[0]);
            const std::vector<int> positive(c.bools.begin(), c.bools.begin() + positives);
            const std::vector<int> negative(c.bools.begin() + positives, c.bools.end());
            clause(model, BOT_OR, bool_args(pool, positive), bool_args(pool, negative), 1, c.ipl);
            return;
        }
        case Kind::Implication:
            rel(model, b[0], BOT_IMP, b[1], 1, c.ipl);
            return;
        case Kind::ImplicationChain:
            for (int i = 0; i + 1 < b.size(); i++)
                rel(model, b[i], BOT_IMP, b[i + 1], 1, c.ipl);
            return;
        case Kind::Equality:
            rel(model, x[0] == x[1], c.ipl);
            return;
        case Kind::BoolEquality:
            rel(model, b[0], IRT_EQ, b[1], c.ipl);
            return;
        case Kind::Sum:
            rel(model, x[0] + x[1] == x[2], c.ipl);
            return;
        case Kind::Cumulative:
            // constants are the capacity followed by one demand per task
            cumulative(model, c.constants[0], x, IntArgs(pool.durations.begin(), pool.durations.end()),
                       IntArgs(c.constants.begin() + 1, c.constants.end()), c.ipl);
            return;
        case Kind::Distinct:
            distinct(model, x, c.ipl);
            return;
        case Kind::ReifiedRelation:
            rel(model, relation(x[0], c.relation, x[1]), reify(b[0], c.mode), c.ipl);
            return;
        case Kind::Maximum:
            rel(model, max(x[0], x[1]) == x[2], c.ipl);
            return;
        case Kind::Absolute:
            rel(model, abs(x[0]) == x[1], c.ipl);
            return;
        case Kind::Product:
            rel(model, x[0] * x[1] == x[2], c.ipl);
            return;
        }
    }

    /**
     * Draw one constraint of kind \a kind over \a pool, whose tasks and
     * element values \a shared_values are fixed per model. Returns false when
     * the draw leaves nothing to post.
     */
    bool
    draw(Rng& rng, Kind kind, const Pool& pool, const std::vector<int>& shared_values, Constraint& c) {
        const int ints = static_cast<int>(pool.ints.size());
        const int bools = static_cast<int>(pool.bools.size());
        c.kind = kind;
        c.ipl = random_ipl(rng);
        switch (kind) {
        case Kind::Clique:
            c.ints = sample(rng, ints, between(rng, 3, std::min(4, ints)));
            for (std::size_t k = 0; k < c.ints.size() * (c.ints.size() - 1) / 2; k++)
                c.constants.push_back(rng(2) == 0 ? 0 : pick(rng, {0, 1, -1}));
            return true;
        case Kind::Disequality:
        case Kind::Equality:
            c.ints = sample(rng, ints, 2);
            return true;
        case Kind::OffsetDisequality:
            c.ints = sample(rng, ints, 2);
            c.constants = {pick(rng, {-1, 1, 2})};
            return true;
        case Kind::Linear:
            c.ints = sample(rng, ints, between(rng, 2, 3));
            for (std::size_t i = 0; i < c.ints.size(); i++)
                c.constants.push_back(pick(rng, {-2, -1, 1, 2, 3}));
            c.constants.push_back(between(rng, -2, 4));
            c.relation = pick(rng, {IRT_EQ, IRT_LQ, IRT_NQ});
            return true;
        case Kind::ReifiedLinear:
            c.ints = sample(rng, ints, 2);
            c.bools = sample(rng, bools, 1);
            c.constants = {between(rng, 0, 4)};
            c.relation = pick(rng, {IRT_EQ, IRT_LQ, IRT_NQ});
            c.mode = pick(rng, {RM_EQV, RM_IMP, RM_RIMP});
            return true;
        case Kind::Element:
            c.ints = sample(rng, ints, 2);
            c.constants = shared_values;
            return true;
        case Kind::Clause: {
            const auto chosen = sample(rng, bools, between(rng, 1, std::min(3, bools)));
            c.bools = chosen;
            c.constants = {rng(static_cast<int>(chosen.size()) + 1)};
            return true;
        }
        case Kind::Implication:
            c.bools = sample(rng, bools, 2);
            return true;
        case Kind::ImplicationChain:
            c.bools = sample(rng, bools, between(rng, 2, std::min(4, bools)));
            return true;
        case Kind::BoolEquality:
            c.bools = sample(rng, bools, 2);
            return true;
        case Kind::Sum:
        case Kind::Maximum:
        case Kind::Product:
            c.ints = sample(rng, ints, 3);
            return true;
        case Kind::Absolute:
            c.ints = sample(rng, ints, 2);
            return true;
        case Kind::Cumulative:
            c.ints = pool.tasks;
            c.constants = {between(rng, 2, 4)};
            for (std::size_t i = 0; i < pool.tasks.size(); i++)
                c.constants.push_back(between(rng, 1, 3));
            return true;
        case Kind::Distinct:
            c.ints = sample(rng, ints, 3);
            return true;
        case Kind::ReifiedRelation:
            c.ints = sample(rng, ints, 2);
            c.bools = sample(rng, bools, 1);
            c.relation = pick(rng, {IRT_LQ, IRT_EQ, IRT_NQ, IRT_LT});
            c.mode = pick(rng, {RM_EQV, RM_IMP, RM_RIMP});
            return true;
        }
        return false;
    }

    /**
     * Return a random model with 3 to 5 shown integers over a domain of three
     * or four values, 2 or 3 shown Booleans, one auxiliary of each, and 3 to
     * 9 constraints.
     */
    RandomModel
    random_model(Rng& rng) {
        RandomModel r;
        Gecode::Model& model = r.model;
        Pool& pool = r.pool;
        const auto [lower, upper] = pick(rng, {std::pair{0, 2}, std::pair{-1, 1}, std::pair{0, 3}});
        const int shown_ints = between(rng, 3, 5);
        const int shown_bools = between(rng, 2, 3);
        for (int i = 0; i < shown_ints; i++) {
            pool.shown_ints.push_back(model.int_var(lower, upper));
            pool.ints.emplace_back(pool.shown_ints.back());
        }
        pool.ints.emplace_back(model.int_aux(lower, upper));
        for (int i = 0; i < shown_bools; i++) {
            pool.shown_bools.push_back(model.bool_var());
            pool.bools.emplace_back(pool.shown_bools.back());
        }
        pool.bools.emplace_back(model.bool_aux());
        pool.tasks = sample(rng, static_cast<int>(pool.ints.size()), 3);
        for (std::size_t i = 0; i < pool.tasks.size(); i++)
            pool.durations.push_back(between(rng, 1, 2));
        std::vector<int> shared_values;
        for (int i = between(rng, 2, 4); i > 0; i--)
            shared_values.push_back(between(rng, lower, upper));
        for (int n = between(rng, 3, 9); n > 0; n--) {
            const int choice = rng(kind_count + 1);
            if (choice == duplicate_draw) {
                if (!r.constraints.empty())
                    r.constraints.push_back(
                        r.constraints[static_cast<std::size_t>(rng(static_cast<int>(r.constraints.size())))]);
                continue;
            }
            Constraint c;
            if (draw(rng, static_cast<Kind>(choice), pool, shared_values, c))
                r.constraints.push_back(std::move(c));
        }
        for (const Constraint& c : r.constraints)
            post(model, pool, c);
        return r;
    }

    const char*
    kind_name(Kind kind) {
        switch (kind) {
        case Kind::Clique:
            return "clique";
        case Kind::Disequality:
            return "disequality";
        case Kind::OffsetDisequality:
            return "offset-disequality";
        case Kind::Linear:
            return "linear";
        case Kind::ReifiedLinear:
            return "reified-linear";
        case Kind::Element:
            return "element";
        case Kind::Clause:
            return "clause";
        case Kind::Implication:
            return "implication";
        case Kind::ImplicationChain:
            return "implication-chain";
        case Kind::Equality:
            return "equality";
        case Kind::BoolEquality:
            return "bool-equality";
        case Kind::Sum:
            return "sum";
        case Kind::Cumulative:
            return "cumulative";
        case Kind::Distinct:
            return "distinct";
        case Kind::ReifiedRelation:
            return "reified-relation";
        case Kind::Maximum:
            return "maximum";
        case Kind::Absolute:
            return "absolute";
        case Kind::Product:
            return "product";
        }
        return "?";
    }

    std::string
    values_text(const std::vector<int>& values) {
        std::ostringstream s;
        s << '[';
        for (std::size_t i = 0; i < values.size(); i++)
            s << (i == 0 ? "" : ",") << values[i];
        s << ']';
        return s.str();
    }

    /// Describe the constraints of \a r, one per line, for a failure report
    std::string
    describe(const RandomModel& r) {
        std::ostringstream s;
        s << "  " << r.pool.shown_ints.size() << " shown integers and " << r.pool.shown_bools.size()
          << " shown Booleans, each pool ends with an auxiliary; task durations " << values_text(r.pool.durations)
          << '\n';
        for (const Constraint& c : r.constraints)
            s << "  " << kind_name(c.kind) << " ints=" << values_text(c.ints) << " bools=" << values_text(c.bools)
              << " constants=" << values_text(c.constants) << " relation=" << static_cast<int>(c.relation)
              << " mode=" << static_cast<int>(c.mode) << " ipl=" << static_cast<int>(c.ipl) << '\n';
        return s.str();
    }

    /// A compile that must keep the solutions of the direct compile
    struct Configuration {
        const char* name;
        ModelCompileOptions options;
    };

    /// Return O1, O2, O3, and O3 without auto-table, which hides the passes it replaces
    std::vector<Configuration>
    configurations() {
        ModelCompileOptions without_auto_table(ModelCompileLevel::Full);
        without_auto_table.disable_passes = {"auto-table"};
        return {{"O1", ModelCompileLevel::Basic},
                {"O2", ModelCompileLevel::Advanced},
                {"O3", ModelCompileLevel::Full},
                {"O3 without auto-table", without_auto_table}};
    }

    /**
     * \a count random models drawn from the test's generator keep their
     * solutions on the shown variables at every level. Each iteration draws
     * new models, and a failure reports the -replay state; with -log it
     * also names the model and the configuration and lists the constraints.
     */
    class RandomModels : public Test::Base {
        int _count;

    public:
        RandomModels(int batch, int count)
            : Test::Base("Model::Compile::Random::Batch" + std::to_string(batch)), _count(count) {}
        bool
        run() override {
            Rng& rng = _rand;
            const auto compared = configurations();
            for (int n = 0; n < _count; n++) {
                const RandomModel r = random_model(rng);
                const auto expected =
                    solution_set(r.model.compile(ModelCompileLevel::Direct), r.pool.shown_ints, r.pool.shown_bools);
                for (const Configuration& configuration : compared) {
                    const auto actual =
                        solution_set(r.model.compile(configuration.options), r.pool.shown_ints, r.pool.shown_bools);
                    if (actual == expected)
                        continue;
                    if (opt.log)
                        olog << "Random model " << n << " has " << actual.size() << " solutions at "
                             << configuration.name << " but " << expected.size() << " at O0:\n"
                             << describe(r);
                    return false;
                }
            }
            return true;
        }
    };

    RandomModels random_models_1(1, 40);
    RandomModels random_models_2(2, 40);
    RandomModels random_models_3(3, 40);
    RandomModels random_models_4(4, 40);

}} // namespace Test::Model

// STATISTICS: test-model-compile
