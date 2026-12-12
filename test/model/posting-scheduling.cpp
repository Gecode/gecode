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
 * Scheduling and packing posting tests.
 */

#include <gecode/model.hh>
#include <gecode/model/records/element.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <iomanip>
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
    using ModelSupport::Inspector;
    using ModelSupport::legalizes_independently_of_cse;
    using ModelSupport::solution_count;

    class UnaryScheduling : public Test::Base {
        static bool
        satisfiable(Gecode::Model& model, ModelCompileLevel level) {
            return model.compile(level).root()->status() != SS_FAILED;
        }

    public:
        UnaryScheduling() : Test::Base("Model::Posting::Scheduling::Unary") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto s = m.int_var(0, 0);
                unary(m, {s, s}, IntArgs({0, 0}));
                if (!satisfiable(m, ModelCompileLevel::Full))
                    return false;
            }
            {
                Gecode::Model m;
                auto edge = m.int_var(Int::Limits::max, Int::Limits::max);
                unary(m, {edge}, IntArgs({0}));
                if (!satisfiable(m, ModelCompileLevel::Direct))
                    return false;
                Gecode::Model bad;
                auto x = bad.int_var(Int::Limits::max, Int::Limits::max);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto revision = Inspector::revision(bad);
                try {
                    unary(bad, {x}, IntArgs({1}));
                    return false;
                } catch (const Int::OutOfLimits&) {
                    // Expected
                }
                try {
                    unary(bad, {x}, IntArgs({-1}));
                    return false;
                } catch (const Int::OutOfLimits&) {
                    // Expected
                }
                try {
                    unary(bad, {x}, IntArgs());
                    return false;
                } catch (const Int::ArgumentSizeMismatch&) {
                    // Expected
                }
                if (Inspector::revision(bad) != revision || bad.operation_count() != 0)
                    return false;
            }
            {
                Gecode::Model source;
                (void)source.int_aux(0, 1);
                auto s = source.int_vars(2, 0, 2);
                auto yes = source.bool_var(1, 1);
                unary(source, {s[0], s[1]}, IntArgs({1, 1}), {yes, yes});
                unary(source, {s[0], s[1]}, IntArgs({1, 1}), {yes, yes});
                Gecode::Model copy(source);
                auto compiled = copy.compile(ModelCompileLevel::Advanced);
                if (compiled.report().common_operations != 1 || compiled.operation_count() != 1 ||
                    compiled.int_var_count() != 2 || compiled.root()->status() == SS_FAILED)
                    return false;
            }
            {
                const int n = 4096;
                Gecode::Model m;
                auto s = m.int_vars(n, 0, n - 1);
                IntArgs durations(n);
                for (int i = 0; i < n; i++) {
                    rel(m, s[i] == i);
                    durations[i] = 1;
                }
                unary(m, std::vector<IntRef>(s.begin(), s.end()), durations);
                if (!satisfiable(m, ModelCompileLevel::Direct))
                    return false;
            }
            return true;
        }
    } unary_scheduling;

    class NativeMachineCumulatives : public Space {
    public:
        IntVar machine;
        NativeMachineCumulatives() : machine(*this, 0, 2) {
            element(*this, IntArgs({1, 1}), machine, 1);
            IntVar start(*this, 0, 0), one(*this, 1, 1);
            Gecode::cumulatives(*this, IntVarArgs({machine}), IntVarArgs({start}), IntVarArgs({one}), IntVarArgs({one}),
                                IntVarArgs({one}), IntArgs({1, 1}), true);
            branch(*this, machine, INT_VAL_MIN());
        }
        NativeMachineCumulatives(NativeMachineCumulatives& other) : Space(other) {
            machine.update(*this, other.machine);
        }
        Space*
        copy() override {
            return new NativeMachineCumulatives(*this);
        }
    };

    class NativeFixedCumulatives : public Space {
    public:
        NativeFixedCumulatives(int separation, bool upper) {
            IntVarArgs starts(2), ends(2);
            for (int i = 0; i < 2; i++) {
                const int start = i * separation;
                starts[i] = IntVar(*this, start, start);
                ends[i] = IntVar(*this, start + 2, start + 2);
            }
            Gecode::cumulatives(*this, IntArgs({0, 0}), starts, IntArgs({2, 2}), ends, IntArgs({2, 2}), IntArgs({3}),
                                upper);
        }
        /// Constructor for cloning \a other
        // NOLINTNEXTLINE(modernize-use-equals-default)
        NativeFixedCumulatives(NativeFixedCumulatives& other) : Space(other) {}
        Space*
        copy() override {
            return new NativeFixedCumulatives(*this);
        }
    };

    /// cumulatives machine bounds, validation order and common operations
    class CumulativeMachines : public Test::Base {
    public:
        CumulativeMachines() : Test::Base("Model::Posting::Scheduling::Cumulative::Machines") {}
        bool
        run() override {
            NativeMachineCumulatives native;
            DFS<NativeMachineCumulatives> native_search(&native);
            std::multiset<int> expected;
            while (std::unique_ptr<NativeMachineCumulatives> solution{native_search.next()})
                expected.insert(solution->machine.val());
            if (expected != std::multiset<int>({0, 1})) {
                olog << "native machine solutions mismatch\n";
                return false;
            }
            {
                Gecode::Model bounded;
                auto m = bounded.int_var(0, 1), s = bounded.int_var(0, 0), d = bounded.int_var(1, 1);
                auto aliases = bounded.int_vars(2, 0, 1);
                rel(bounded, aliases[0] == aliases[1]);
                cumulatives(bounded, {m}, {s}, {d}, {d}, IntArgs({1, 1}), true);
                auto compiled = bounded.compile(ModelCompileLevel::Basic);
                if (compiled.report().aliases != 1 || compiled.root()->status() == SS_FAILED) {
                    olog << "bounded machine alias reduction: " << compiled.report().aliases << '\n';
                    return false;
                }
            }
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model model;
                (void)model.int_aux(0, 1);
                auto machine = model.int_var(0, 2), start = model.int_var(0, 0), one = model.int_var(1, 1);
                element(model, IntArgs({1, 1}), machine, one);
                cumulatives(model, {machine}, {start}, {one}, {one}, IntArgs({1, 1}), true);
                cumulatives(model, {machine}, {start}, {one}, {one}, IntArgs({1, 1}), true);
                branch(model, {machine}, INT_VAR_NONE(), INT_VAL_MIN());
                auto compiled = model.compile(level);
                if (compiled.int_var_count() != (level == ModelCompileLevel::Direct ? 4U : 3U)) {
                    olog << "machine variable count: level=" << static_cast<int>(level)
                         << " count=" << compiled.int_var_count() << '\n';
                    return false;
                }
                auto root = compiled.root();
                DFS<ModelSpace> search(root.get());
                std::multiset<int> actual;
                while (std::unique_ptr<ModelSpace> solution{search.next()})
                    actual.insert(solution->var(machine).val());
                if (actual != expected) {
                    olog << "modeled machine solutions mismatch\n";
                    return false;
                }
                if (level == ModelCompileLevel::Basic) {
                    auto optimized = model.compile(ModelCompileLevel::Advanced);
                    if (optimized.report().common_operations != 1 || optimized.int_var_count() != 3 ||
                        optimized.root()->status() == SS_FAILED)
                        return false;
                }

                // A later equality cannot repair an earlier invalid machine check,
                // even through another variable used by a preceding equality.
                for (bool indirect : {false, true})
                    for (bool before : {false, true}) {
                        Gecode::Model ordered;
                        auto m = ordered.int_var(0, 2), bridge = ordered.int_var(0, 2), narrow = ordered.int_var(0, 1),
                             s = ordered.int_var(0, 0), d = ordered.int_var(1, 1);
                        if (before)
                            rel(ordered, (indirect ? bridge : m) == narrow);
                        if (indirect)
                            rel(ordered, m == bridge);
                        cumulatives(ordered, {m}, {s}, {d}, {d}, IntArgs({1, 1}), true);
                        if (!before)
                            rel(ordered, (indirect ? bridge : m) == narrow);
                        auto plan = ordered.compile(level);
                        try {
                            auto ordered_root = plan.root();
                            if (!before || ordered_root->status() == SS_FAILED) {
                                olog << "machine validation order: level=" << static_cast<int>(level)
                                     << " indirect=" << indirect << " before=" << before << '\n';
                                return false;
                            }
                        } catch (const ModelInvalidArgument&) {
                            if (before) {
                                olog << "earlier machine narrowing rejected: level=" << static_cast<int>(level)
                                     << " indirect=" << indirect << '\n';
                                return false;
                            }
                        }
                    }
                for (const auto bounds : {std::pair<int, int>{0, 1}, {-1, 1}, {0, 2}, {-1, -1}, {2, 2}})
                    for (bool failed : {false, true}) {
                        Gecode::Model invalid;
                        auto m = invalid.int_var(bounds.first, bounds.second), s = invalid.int_var(0, 0),
                             d = invalid.int_var(1, 1);
                        if (failed)
                            rel(invalid, d == 0);
                        cumulatives(invalid, {m}, {s}, {d}, {d}, IntArgs({1, 1}), true);
                        auto plan = invalid.compile(level);
                        const bool valid = bounds.first >= 0 && bounds.second < 2;
                        try {
                            auto invalid_root = plan.root();
                            if (!valid || (invalid_root->status() == SS_FAILED) != failed)
                                return false;
                        } catch (const ModelInvalidArgument&) {
                            if (valid)
                                return false;
                        }
                    }
            }
            return true;
        }
    } cumulative_machines;

    /// cumulatives with fixed tasks agrees with native posting
    class CumulativeFixedCapacities : public Test::Base {
    public:
        CumulativeFixedCapacities() : Test::Base("Model::Posting::Scheduling::Cumulative::FixedCapacities") {}
        bool
        run() override {
            for (int separation : {0, 2})
                for (bool upper : {true, false}) {
                    NativeFixedCumulatives native(separation, upper);
                    Gecode::Model model;
                    auto starts = model.int_vars(2, 0, separation);
                    rel(model, starts[0] == 0);
                    rel(model, starts[1] == separation);
                    cumulatives(model, IntArgs({0, 0}), starts, IntArgs({2, 2}), IntArgs({2, 2}), IntArgs({3}), upper);
                    if ((native.status() == SS_FAILED) !=
                        (model.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED))
                        return false;
                    if (model.int_var_count() != 2)
                        return false;
                }
            return true;
        }
    } cumulative_fixed_capacities;

    /// Rejected cumulatives postings leave the model unchanged
    class CumulativeRejection : public Test::Base {
    public:
        CumulativeRejection() : Test::Base("Model::Posting::Scheduling::Cumulative::Rejection") {}
        bool
        run() override {
            {
                Gecode::Model model;
                auto start = model.int_var(0, 0);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto revision = Inspector::revision(model);
                try {
                    cumulatives(model, IntArgs({1}), {start}, IntArgs({1}), IntArgs({1}), IntArgs({1}), true);
                    return false;
                } catch (const ModelOutOfRange&) {
                    // Expected
                }
                if (Inspector::revision(model) != revision || model.int_var_count() != 1)
                    return false;
            }
            {
                Gecode::Model model;
                auto start = model.int_aux(0, 0);
                cumulatives(model, IntArgs({0}), std::vector<Gecode::Model::IntExpr>{start}, IntArgs({1}), IntArgs({1}),
                            IntArgs({1}), true);
                const auto revision = Inspector::revision(model);
                try {
                    cumulatives(model, IntArgs({0}), std::vector<Gecode::Model::IntExpr>{start + 1}, IntArgs({1}),
                                IntArgs({1}), IntArgs({1}), true);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                if (Inspector::revision(model) != revision || model.int_var_count() != 1)
                    return false;
            }
            return true;
        }
    } cumulative_rejection;

    /// cumulative and cumulatives at empty, optional, failing, copied and large inputs
    class CumulativeBoundaries : public Test::Base {
    public:
        CumulativeBoundaries() : Test::Base("Model::Posting::Scheduling::Cumulative::Boundaries") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto c = m.int_var(-3, -1);
                const std::vector<IntRef> empty;
                cumulative(m, c, empty, empty, empty);
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto s = m.int_vars(2, 1, 1), d = m.int_vars(2, 2, 2), u = m.int_vars(2, 3, 3),
                     machine = m.int_vars(2, 0, 0);
                auto q = m.bool_vars(2);
                rel(m, q[0], IRT_EQ, 0);
                rel(m, q[1], IRT_EQ, 1);
                cumulatives(m, {machine[0], machine[1]}, {s[0], s[1]}, {d[0], d[1]}, {u[0], u[1]}, IntArgs({3}), true,
                            {q[0], q[1]});
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto s = m.int_vars(2, 0, 2), d = m.int_vars(2, 1, 1), u = m.int_vars(2, -2, -1),
                     machine = m.int_vars(2, 0, 1);
                cumulatives(m, std::vector<IntRef>{machine[0], machine[1]}, std::vector<IntRef>{s[0], s[1]},
                            std::vector<IntRef>{d[0], d[1]}, std::vector<IntRef>{u[0], u[1]}, IntArgs({-3, -3}), false,
                            IPL_BASIC);
                if (m.compile(ModelCompileLevel::Advanced).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model source;
                (void)source.int_aux(0, 1);
                auto s = source.int_vars(2, 0, 2), d = source.int_vars(2, 1, 1), u = source.int_vars(2, 1, 1);
                auto c = source.int_var(2, 2);
                cumulative(source, c, {s[0], s[1]}, {d[0], d[1]}, {u[0], u[1]});
                cumulative(source, c, {s[0], s[1]}, {d[0], d[1]}, {u[0], u[1]});
                Gecode::Model copy(source);
                auto compiled = copy.compile(ModelCompileLevel::Advanced);
                if (compiled.report().common_operations != 1 || compiled.operation_count() != 1 ||
                    compiled.root()->status() == SS_FAILED)
                    return false;
            }
            {
                const int n = 512;
                Gecode::Model m;
                auto s = m.int_vars(n, 0, n), d = m.int_vars(n, 1, 1), u = m.int_vars(n, 1, 1),
                     machine = m.int_vars(n, 0, 0);
                auto q = m.bool_vars(n, 1, 1);
                std::vector<IntRef> sv(s.begin(), s.end()), dv(d.begin(), d.end()), uv(u.begin(), u.end()),
                    mv(machine.begin(), machine.end());
                std::vector<BoolRef> qv(q.begin(), q.end());
                cumulatives(m, mv, sv, dv, uv, IntArgs({n}), true, qv);
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } cumulative_boundaries;

    /// The explicit-end constraint posted by an ExplicitEndScheduling run.
    enum class ExplicitEndShape { Unary, OptionalUnary, Cumulative, OptionalCumulative, Cumulatives, Rectangles };

    /// Whether \a shape takes presences.
    bool
    takes_presences(ExplicitEndShape shape) {
        return shape == ExplicitEndShape::OptionalUnary || shape == ExplicitEndShape::OptionalCumulative ||
               shape == ExplicitEndShape::Rectangles;
    }

    /// The variable domains of an explicit-end run: two tasks or rectangles
    /// sharing one start, with ends that are not tied to start+duration.
    struct ExplicitEndDomains {
        int duration_min, end_max;
    };

    ExplicitEndDomains
    explicit_end_domains(ExplicitEndShape shape) {
        // Cumulatives requires nonnegative durations; the others prune them.
        return {shape == ExplicitEndShape::Cumulatives ? 0 : -1, 2};
    }

    /// The same constraint posted directly to Gecode.
    class NativeExplicitEnds : public Space {
    public:
        IntVarArray integers;
        BoolVarArray presences;
        explicit NativeExplicitEnds(ExplicitEndShape shape) {
            const auto domains = explicit_end_domains(shape);
            IntVarArgs all;
            BoolVarArgs present;
            IntVar start(*this, 0, 1);
            IntVarArgs starts({start, start});
            IntVarArgs durations(*this, 2, domains.duration_min, 1);
            IntVarArgs ends(*this, 2, 0, domains.end_max);
            all << start << durations << ends;
            if (takes_presences(shape))
                present = BoolVarArgs(*this, 2, 0, 1);
            if (shape == ExplicitEndShape::Rectangles) {
                IntVarArgs widths(*this, 2, 0, 1), y(*this, 2, 0, 0);
                IntVarArgs heights(*this, 2, 1, 1), y_ends(*this, 2, 1, 1);
                all << widths;
                no_overlap(*this, starts, widths, ends, y, heights, y_ends, present);
            } else if (shape == ExplicitEndShape::Cumulatives) {
                IntVarArgs machines(*this, 2, 0, 1), resources(*this, 2, -1, 1);
                all << machines << resources;
                cumulatives(*this, machines, starts, durations, ends, resources, IntArgs({1, 0}), true);
            } else {
                unshare(*this, starts);
                if (shape == ExplicitEndShape::Unary) {
                    unary(*this, starts, durations, ends);
                } else if (shape == ExplicitEndShape::OptionalUnary) {
                    unary(*this, starts, durations, ends, present);
                } else {
                    IntVar capacity(*this, 1, 2);
                    all << capacity;
                    if (shape == ExplicitEndShape::Cumulative)
                        cumulative(*this, capacity, starts, durations, ends, IntArgs({1, 2}));
                    else
                        cumulative(*this, capacity, starts, durations, ends, IntArgs({1, 2}), present);
                }
            }
            integers = IntVarArray(*this, all);
            presences = BoolVarArray(*this, present);
            branch(*this, integers, INT_VAR_NONE(), INT_VAL_MIN());
            if (presences.size() > 0)
                branch(*this, presences, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        }
        NativeExplicitEnds(NativeExplicitEnds& other) : Space(other) {
            integers.update(*this, other.integers);
            presences.update(*this, other.presences);
        }
        Space*
        copy() override {
            return new NativeExplicitEnds(*this);
        }
    };

    /// The number of solutions of the native explicit-end \a shape.
    unsigned int
    native_explicit_end_solutions(ExplicitEndShape shape) {
        NativeExplicitEnds root(shape);
        if (root.status() == SS_FAILED)
            return 0;
        DFS<NativeExplicitEnds> search(&root);
        unsigned int count = 0;
        while (std::unique_ptr<NativeExplicitEnds> solution{search.next()})
            ++count;
        return count;
    }

    /// The number of solutions of the Model explicit-end \a shape, compiled
    /// at \a level.
    unsigned int
    model_explicit_end_solutions(ExplicitEndShape shape, ModelCompileLevel level) {
        const auto domains = explicit_end_domains(shape);
        Gecode::Model m;
        const IntRef start = m.int_var(0, 1);
        const auto duration_array = m.int_vars(2, domains.duration_min, 1);
        const auto end_array = m.int_vars(2, 0, domains.end_max);
        const std::vector<IntRef> starts{start, start};
        const std::vector<IntRef> durations{duration_array[0], duration_array[1]};
        const std::vector<IntRef> ends{end_array[0], end_array[1]};
        std::vector<IntRef> integers{start, durations[0], durations[1], ends[0], ends[1]};
        std::vector<BoolRef> presences;
        if (takes_presences(shape)) {
            const auto presence_array = m.bool_vars(2);
            presences = {presence_array[0], presence_array[1]};
        }
        if (shape == ExplicitEndShape::Rectangles) {
            const auto width_array = m.int_vars(2, 0, 1), y_array = m.int_vars(2, 0, 0);
            const auto height_array = m.int_vars(2, 1, 1), y_end_array = m.int_vars(2, 1, 1);
            const std::vector<IntRef> widths{width_array[0], width_array[1]};
            integers.insert(integers.end(), widths.begin(), widths.end());
            no_overlap(m, starts, widths, ends, {y_array[0], y_array[1]}, {height_array[0], height_array[1]},
                       {y_end_array[0], y_end_array[1]}, presences);
        } else if (shape == ExplicitEndShape::Cumulatives) {
            const auto machine_array = m.int_vars(2, 0, 1);
            const auto resource_array = m.int_vars(2, -1, 1);
            const std::vector<IntRef> machines{machine_array[0], machine_array[1]};
            const std::vector<IntRef> resources{resource_array[0], resource_array[1]};
            integers.insert(integers.end(), machines.begin(), machines.end());
            integers.insert(integers.end(), resources.begin(), resources.end());
            cumulatives(m, machines, starts, durations, ends, resources, IntArgs({1, 0}), true);
        } else if (shape == ExplicitEndShape::Unary) {
            unary(m, starts, durations, ends);
        } else if (shape == ExplicitEndShape::OptionalUnary) {
            unary(m, starts, durations, ends, presences);
        } else {
            const IntRef capacity = m.int_var(1, 2);
            integers.push_back(capacity);
            if (shape == ExplicitEndShape::Cumulative)
                cumulative(m, capacity, starts, durations, ends, IntArgs({1, 2}));
            else
                cumulative(m, capacity, starts, durations, ends, IntArgs({1, 2}), presences);
        }
        branch(m, integers, INT_VAR_NONE(), INT_VAL_MIN());
        if (!presences.empty())
            branch(m, presences, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        return solution_count(m.compile(level));
    }

    class ExplicitEndScheduling : public Test::Base {
    public:
        ExplicitEndScheduling() : Test::Base("Model::Posting::Scheduling::ExplicitEnd") {}
        bool
        run() override {
            for (auto shape :
                 {ExplicitEndShape::Unary, ExplicitEndShape::OptionalUnary, ExplicitEndShape::Cumulative,
                  ExplicitEndShape::OptionalCumulative, ExplicitEndShape::Cumulatives, ExplicitEndShape::Rectangles}) {
                const unsigned int expected = native_explicit_end_solutions(shape);
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                                   ModelCompileLevel::Full}) {
                    const unsigned int actual = model_explicit_end_solutions(shape, level);
                    if (actual != expected) {
                        olog << "explicit-end shape " << static_cast<int>(shape) << " level " << static_cast<int>(level)
                             << ": " << actual << " solutions, native " << expected << '\n';
                        return false;
                    }
                }
            }
            // Lowering checks the domains that the preceding operations leave,
            // so neither an earlier constraint's repair nor a later alias's is
            // lost or anticipated.
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full})
                for (int order = 0; order < 3; order++) {
                    // 0: earlier repair, 1: later alias, 2: later alias of valid domains
                    Gecode::Model m;
                    const IntRef duration = m.int_var(order == 2 ? 0 : -1, 1);
                    const IntRef other = m.int_var(0, 1);
                    const IntRef zero = m.int_var(0, 0), one = m.int_var(1, 1);
                    if (order == 0)
                        rel(m, Gecode::Model::IntExpr(duration) >= 0);
                    cumulatives(m, {zero}, {zero}, {duration}, {one}, {one}, IntArgs({1}), true);
                    if (order > 0)
                        rel(m, Gecode::Model::IntExpr(duration) == other);
                    branch(m, {duration, other}, INT_VAR_NONE(), INT_VAL_MIN());
                    try {
                        // Lowering, and so its checks, runs when the root is created.
                        CompiledModel compiled = m.compile(level);
                        const unsigned int solutions = solution_count(compiled);
                        if (!check(order != 1, "a later alias does not repair the duration") ||
                            !check(order != 2 || level == ModelCompileLevel::Direct || compiled.report().aliases == 1,
                                   "valid domains keep their alias") ||
                            !check(solutions == (order == 0 ? 4U : 2U), "repaired durations keep their solutions"))
                            return false;
                    } catch (const Int::OutOfLimits&) {
                        if (!check(order == 1, "an earlier repair is seen at lowering"))
                            return false;
                    }
                }
            {
                // A start whose end is out of limits until a later alias.
                Gecode::Model m;
                const IntRef start = m.int_var(0, Int::Limits::max), zero = m.int_var(0, 0);
                const IntRef two = m.int_var(2, 2), capacity = m.int_var(1, 1);
                cumulative(m, capacity, {start}, {two}, {two}, IntArgs({1}));
                rel(m, Gecode::Model::IntExpr(start) == zero);
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Full})
                    try {
                        (void)m.compile(level).root();
                        return check(false, "a later alias does not repair the start");
                    } catch (const Int::OutOfLimits&) {
                        // Expected
                    }
            }
            // A shared start and a zero-duration task keep their native meaning.
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Full}) {
                Gecode::Model shared;
                const IntRef start = shared.int_var(0, 1), end = shared.int_var(1, 2);
                const IntRef one = shared.int_var(1, 1);
                rel(shared, Gecode::Model::IntExpr(start) + 1 == end);
                unary(shared, {start, start}, {one, one}, {end, end});
                branch(shared, {start}, INT_VAR_NONE(), INT_VAL_MIN());
                if (!check(solution_count(shared.compile(level)) == 0, "shared start"))
                    return false;
                Gecode::Model empty;
                const auto fixed = empty.int_vars(4, 0, 2);
                rel(empty, Gecode::Model::IntExpr(fixed[0]) == 0);
                rel(empty, Gecode::Model::IntExpr(fixed[1]) == 1);
                rel(empty, Gecode::Model::IntExpr(fixed[2]) == 2);
                rel(empty, Gecode::Model::IntExpr(fixed[3]) == 0);
                const IntRef capacity = empty.int_var(1, 1);
                cumulative(empty, capacity, {fixed[0], fixed[1]}, {fixed[2], fixed[3]}, {fixed[2], fixed[1]},
                           IntArgs({1, 1}));
                if (!check(solution_count(empty.compile(level)) == 0, "zero duration"))
                    return false;
            }
            return true;
        }
    } explicit_end_scheduling;

    class CompactCumulativeStructure : public Test::Base {
        class Native : public Space {
        public:
            Native(int horizon, bool fixed_capacity) {
                IntVarArgs starts(2), durations(2), ends(2), demands(2);
                IntVar capacity(*this, 1, fixed_capacity ? 1 : 4);
                for (int i = 0; i < 2; i++) {
                    starts[i] = IntVar(*this, 0, horizon);
                    durations[i] = IntVar(*this, 1, 1);
                    demands[i] = IntVar(*this, 1, fixed_capacity ? 2 : 1);
                    ends[i] = IntVar(*this, 1, horizon + 1);
                    linear(*this, IntArgs({1, 1, -1}), IntVarArgs({starts[i], durations[i], ends[i]}), IRT_EQ, 0);
                }
                if (fixed_capacity)
                    cumulatives(*this, IntArgs({0, 0}), starts, durations, ends, demands, IntArgs({1}), true);
                else
                    cumulative(*this, capacity, starts, durations, ends, IntArgs({1, 1}));
            }
            /// Constructor for cloning \a other
            // NOLINTNEXTLINE(modernize-use-equals-default)
            Native(Native& other) : Space(other) {}
            Space*
            copy() override {
                return new Native(*this);
            }
        };

    public:
        CompactCumulativeStructure() : Test::Base("Model::Posting::Scheduling::CompactCumulativeStructure") {}
        bool
        run() override {
            bool correct = true;
            std::array<unsigned int, 3> first_actors{};
            for (int horizon : {4, 8, 16}) {
                for (int mode = 0; mode < 3; mode++) {
                    Gecode::Model model;
                    auto starts = model.int_vars(2, 0, horizon);
                    auto durations = model.int_vars(2, 1, 1);
                    auto demands = model.int_vars(2, 1, mode == 2 ? 1 : 2);
                    auto capacity = model.int_var(1, mode == 1 ? 1 : 4);
                    cumulative(model, capacity, {starts[0], starts[1]}, {durations[0], durations[1]},
                               {demands[0], demands[1]});
                    auto compiled = model.compile(ModelCompileLevel::Direct);
                    auto root = compiled.root();
                    const auto before = PropagatorGroup::all.size(*root);
                    const auto status = root->status();
                    const auto after = PropagatorGroup::all.size(*root);
                    olog << "compact cumulative: horizon=" << horizon << " mode=" << mode
                         << " integers=" << compiled.int_var_count() << " Booleans=" << compiled.bool_var_count()
                         << " operations=" << compiled.operation_count() << " actors=" << before << '/' << after
                         << '\n';
                    correct &= status != SS_FAILED;
                    if (horizon == 4)
                        first_actors[mode] = before;
                    correct &= before == first_actors[mode] && after == first_actors[mode];
                    if (mode != 0) {
                        Native native(horizon, mode == 1);
                        const auto native_before = PropagatorGroup::all.size(native);
                        correct &= native.status() != SS_FAILED;
                        correct &= before == native_before && after == PropagatorGroup::all.size(native);
                    }
                }
            }
            return correct;
        }
    } compact_cumulative_structure;

    class CompactCumulativeSolutions : public Test::Base {
        using Tuple = std::array<int, 7>; // two starts, durations, demands, capacity

        /// Add to \a result the solutions that extend \a tuple from \a index.
        static void
        enumerate(Tuple& tuple, int index, bool repeated, int demand_min, bool large, std::vector<Tuple>& result) {
            if (index == 7) {
                if (repeated && (tuple[0] != tuple[1] || tuple[4] != tuple[5]))
                    return;
                for (int time = 0; time < 2; time++) {
                    long long load = 0;
                    for (int task = 0; task < 2; task++)
                        if (tuple[task] <= time && time < tuple[task] + tuple[2 + task])
                            load += tuple[4 + task];
                    if (load > tuple[6])
                        return;
                }
                result.push_back(tuple);
                return;
            }
            const int lo = index < 2   ? 0
                           : index < 4 ? (large ? 1 : 0)
                           : index < 6 ? demand_min
                                       : (large ? demand_min : 0);
            const int hi = index < 4 ? 1 : index < 6 ? demand_min + (large ? 1 : 2) : (large ? demand_min + 1 : 3);
            for (int value = lo; value <= hi; value++) {
                tuple[index] = value;
                enumerate(tuple, index + 1, repeated, demand_min, large, result);
            }
        }

        static std::vector<Tuple>
        expected(bool repeated, int demand_min, bool large) {
            std::vector<Tuple> result;
            Tuple tuple{};
            enumerate(tuple, 0, repeated, demand_min, large, result);
            std::ranges::sort(result);
            return result;
        }

        /// Return a variable of \a model over \a lo..\a hi, kept if \a kept.
        static IntRef
        task_ref(Gecode::Model& model, bool kept, int lo, int hi) {
            return kept ? model.keep(model.int_aux(lo, hi)) : model.int_var(lo, hi);
        }

        bool
        check(bool kept, bool copied, bool repeated, int demand_min, bool large) {
            Gecode::Model model;
            const auto s0 = task_ref(model, kept, 0, 1), s1 = repeated ? s0 : task_ref(model, kept, 0, 1);
            const auto d0 = task_ref(model, kept, large ? 1 : 0, 1), d1 = task_ref(model, kept, large ? 1 : 0, 1);
            const auto u0 = task_ref(model, kept, demand_min, demand_min + (large ? 1 : 2));
            const auto u1 = repeated ? u0 : task_ref(model, kept, demand_min, demand_min + (large ? 1 : 2));
            const auto capacity = task_ref(model, kept, large ? demand_min : 0, large ? demand_min + 1 : 3);
            const std::vector<IntRef> refs{s0, s1, d0, d1, u0, u1, capacity};
            cumulative(model, capacity, {s0, s1}, {d0, d1}, {u0, u1});
            branch(model, refs, INT_VAR_NONE(), INT_VAL_MIN());
            Gecode::Model copy(model);
            const auto oracle = expected(repeated, demand_min, large);
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full}) {
                const auto compiled = (copied ? copy : model).compile(level);
                for (bool clone : {false, true}) {
                    auto root = compiled.root();
                    if (root->status() == SS_FAILED)
                        return false;
                    if (clone)
                        root.reset(root->clone());
                    DFS<ModelSpace> search(root.get());
                    std::vector<Tuple> actual;
                    while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                        Tuple tuple;
                        for (int i = 0; i < 7; i++) {
                            if (!solution->var(refs[i]).assigned())
                                return false;
                            tuple[i] = solution->var(refs[i]).val();
                        }
                        actual.push_back(tuple);
                    }
                    std::ranges::sort(actual);
                    if (actual != oracle) {
                        olog << "compact cumulative solution mismatch: kept=" << kept << " copied=" << copied
                             << " repeated=" << repeated << " large=" << large << " level=" << static_cast<int>(level)
                             << " actual=" << actual.size() << " expected=" << oracle.size() << '\n';
                        return false;
                    }
                }
            }
            return true;
        }

    public:
        CompactCumulativeSolutions() : Test::Base("Model::Posting::Scheduling::CompactCumulativeSolutions") {}
        bool
        run() override {
            for (bool kept : {false, true})
                for (bool copied : {false, true})
                    for (bool repeated : {false, true})
                        if (!check(kept, copied, repeated, 0, false))
                            return false;
            if (!check(false, true, false, Int::Limits::max / 2 + 1, true))
                return false;

            for (bool compact_first : {false, true}) {
                Gecode::Model model;
                const auto starts = model.int_vars(2, 0, 1), durations = model.int_vars(2, 1, 1);
                const auto demands = model.int_vars(2, 1, 2);
                const auto capacity = model.int_var(1, 3), fixed = model.int_var(1, 1);
                cumulative(model, compact_first ? capacity : fixed, {starts[0], starts[1]},
                           {durations[0], durations[1]}, {demands[0], demands[1]});
                const auto present = model.bool_var(1, 1);
                cumulative(model, 1, {starts[0]}, IntArgs({0}), IntArgs({2}), {present});
                cumulative(model, compact_first ? fixed : capacity, {starts[0], starts[1]},
                           {durations[0], durations[1]}, {demands[0], demands[1]});
                branch(model, {starts[0], starts[1], demands[0], demands[1], capacity}, INT_VAR_NONE(), INT_VAL_MIN());
                for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Full}) {
                    auto root = model.compile(level).root();
                    DFS<ModelSpace> search(root.get());
                    unsigned int count = 0;
                    while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                        if (solution->var(starts[0]).val() == solution->var(starts[1]).val() ||
                            solution->var(demands[0]).val() != 1 || solution->var(demands[1]).val() != 1 ||
                            !solution->var(present).val())
                            return false;
                        ++count;
                    }
                    if (count != 6)
                        return false;
                }
            }

            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full}) {
                Gecode::Model model;
                const auto starts = model.int_vars(2, 0, 1), durations = model.int_vars(2, 1, 1);
                const auto demands = model.int_vars(2, 1, 2);
                const auto capacity = model.int_var(1, 4);
                cumulative(model, capacity, {starts[0], starts[1]}, {durations[0], durations[1]},
                           {demands[0], demands[1]});
                rel(model, starts[0] == starts[1]);
                minimize(model, capacity);
                output(model, capacity);
                branch(model, {capacity, starts[0], starts[1], demands[0], demands[1]}, INT_VAR_NONE(), INT_VAL_MIN());
                const auto compiled = model.compile(level);
                auto root = compiled.root();
                BAB<ModelSpace> search(root.get());
                int best = -1;
                while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                    best = solution->var(capacity).val();
                    std::ostringstream printed;
                    compiled.render(printed, *solution);
                    if (printed.str() != std::to_string(best))
                        return false;
                }
                if (best != 2)
                    return false;
            }
            return true;
        }
    } compact_cumulative_solutions;

    class AlternativeSpanScheduling : public Test::Base {
    public:
        AlternativeSpanScheduling() : Test::Base("Model::Posting::Scheduling::AlternativeSpan") {}
        bool
        run() override {
            {
                Gecode::Model m;
                auto ms = m.int_var(-2, 2), md = m.int_var(0, 1);
                auto mp = m.bool_var(1, 1);
                const std::vector<Gecode::Model::OptionalIntExpr> empty;
                const std::vector<IntRef> durations;
                span(m, {ms, mp}, md, empty, durations);
                if (m.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                    return false;
            }
            {
                const std::vector<Gecode::Model::OptionalIntExpr> empty;
                const std::vector<IntRef> durations;
                Gecode::Model zero;
                auto zs = zero.int_var(9, 9), zd = zero.int_var(0, 0);
                auto zp = zero.bool_var(0, 0);
                span(zero, {zs, zp}, zd, empty, durations);
                if (zero.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
                Gecode::Model positive;
                auto ps = positive.int_var(-7, -7), pd = positive.int_var(1, 1);
                auto pp = positive.bool_var(0, 0);
                span(positive, {ps, pp}, pd, empty, durations);
                if (positive.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                    return false;
                Gecode::Model negative;
                auto ns = negative.int_var(6, 6), nd = negative.int_var(-1, -1);
                auto np = negative.bool_var(0, 0);
                alternative(negative, {ns, np}, nd, empty, durations);
                if (negative.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                    return false;
            }
            {
                const int n = 256;
                Gecode::Model m;
                auto ms = m.int_var(0, n), md = m.int_var(n, n);
                auto cs = m.int_vars(n, 0, n - 1), cd = m.int_vars(n, 1, 1);
                auto cp = m.bool_vars(n, 1, 1);
                auto mp = m.bool_var(1, 1);
                std::vector<Gecode::Model::OptionalIntExpr> children;
                std::vector<IntRef> durations;
                children.reserve(n);
                durations.reserve(n);
                for (int i = 0; i < n; i++) {
                    rel(m, cs[i] == i);
                    children.push_back({cs[i], cp[i]});
                    durations.push_back(cd[i]);
                }
                span(m, {ms, mp}, md, children, durations);
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model source;
                auto ms = source.int_var(0, 4), md = source.int_var(0, 4);
                auto cs = source.int_vars(2, 0, 4), cd = source.int_vars(2, 1, 2);
                auto mp = source.bool_var();
                auto cp = source.bool_vars(2);
                alternative(source, {ms, mp}, md, {{cs[0], cp[0]}, {cs[1], cp[1]}}, {cd[0], cd[1]});
                alternative(source, {ms, mp}, md, {{cs[0], cp[0]}, {cs[1], cp[1]}}, {cd[0], cd[1]});
                if (!legalizes_independently_of_cse(Gecode::Model(source)))
                    return false;
            }
            return true;
        }
    } alternative_span_scheduling;

    /// bin_packing with fixed, optional, copied, empty and large inputs
    class PackingBinPacking : public Test::Base {
    public:
        PackingBinPacking() : Test::Base("Model::Posting::Packing::Core::BinPacking") {}
        bool
        run() override {
            {
                Gecode::Model source;
                (void)source.int_aux(0, 1);
                auto load = source.int_var(3, 3), bin = source.int_var(-2, -2);
                auto intermediate = source.bool_aux();
                auto present = source.bool_var(1, 1), last = source.bool_var(1, 1);
                rel(source, present, BOT_IMP, intermediate, 1);
                rel(source, intermediate, BOT_IMP, last, 1);
                for (int copy = 0; copy < 2; copy++)
                    bin_packing(source, {load}, -2, {bin}, IntArgs({3}), {present});
                auto input = source.int_var(1, 1), position = source.int_var(0, 0);
                auto value = source.int_var(2, 2), result = source.int_var(2, 2);
                write(source, {input}, position, value, {result});
                if (!legalizes_independently_of_cse(Gecode::Model(source)))
                    return false;
                Gecode::Model copy(source);
                auto c = copy.compile(ModelCompileLevel::Advanced);
                auto root = c.root();
                if (root->status() == SS_FAILED || root->var(load).val() != 3 || root->var(bin).val() != -2 ||
                    root->var(present).val() != 1 || root->var(last).val() != 1 || root->var(result).val() != 2)
                    return false;
            }
            {
                Gecode::Model m;
                std::vector<IntRef> empty;
                bin_packing(m, empty, empty, IntArgs());
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
                Gecode::Model bad;
                auto item = bad.int_var(0, 0);
                bin_packing(bad, empty, {item}, IntArgs({1}));
                if (bad.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                    return false;
            }
            {
                const int n = 128, mcount = 8;
                Gecode::Model m;
                auto loads = m.int_vars(mcount, 0, 0), bins = m.int_vars(n, -1, mcount - 1);
                auto present = m.bool_vars(n, 0, 0);
                IntArgs weights = IntArgs::create(n, 1, 0);
                std::vector<IntRef> lv(loads.begin(), loads.end()), bv(bins.begin(), bins.end());
                std::vector<BoolRef> qv(present.begin(), present.end());
                bin_packing(m, lv, bv, weights, qv);
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } packing_bin_packing;

    /// no_overlap and diffn_nonstrict with strict, optional and fixed dimensions
    class PackingNoOverlap : public Test::Base {
    public:
        PackingNoOverlap() : Test::Base("Model::Posting::Packing::Core::NoOverlap") {}
        bool
        run() override {
            {
                Gecode::Model strict;
                auto x = strict.int_vars(2, 0, 1), y = strict.int_vars(2, 1, 1);
                rel(strict, x[0] == 1);
                rel(strict, x[1] == 0);
                no_overlap(strict, {x[0], x[1]}, IntArgs({0, 2}), {y[0], y[1]}, IntArgs({1, 1}));
                if (strict.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                    return false;
                Gecode::Model weak;
                auto wx = weak.int_vars(2, 0, 1), wy = weak.int_vars(2, 1, 1);
                rel(weak, wx[0] == 1);
                rel(weak, wx[1] == 0);
                diffn_nonstrict(weak, {wx[0], wx[1]}, IntArgs({0, 2}), {wy[0], wy[1]}, IntArgs({1, 1}));
                if (weak.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.int_vars(2, 0, 1), y = m.int_vars(2, 0, 0);
                auto w = m.int_vars(2, 2, 2), h = m.int_vars(2, 1, 1);
                auto q = m.bool_vars(2);
                rel(m, x[0] == 0);
                rel(m, x[1] == 1);
                rel(m, q[0], IRT_EQ, 1);
                rel(m, q[1], IRT_EQ, 0);
                no_overlap(m, std::vector<IntRef>{x[0], x[1]}, std::vector<IntRef>{w[0], w[1]},
                           std::vector<IntRef>{y[0], y[1]}, std::vector<IntRef>{h[0], h[1]},
                           std::vector<BoolRef>{q[0], q[1]}, IPL_ADVANCED);
                auto c = m.compile(ModelCompileLevel::Advanced);
                auto root = c.root();
                if (root->status() == SS_FAILED)
                    return false;
                std::unique_ptr<Space> clone(root->clone());
                if (clone->status() == SS_FAILED)
                    return false;
                Gecode::Model bad;
                auto bx = bad.int_vars(2, 0, 1), by = bad.int_vars(2, 0, 0);
                auto bw = bad.int_vars(2, 2, 2), bh = bad.int_vars(2, 1, 1);
                auto bq = bad.bool_vars(2, 1, 1);
                rel(bad, bx[0] == 0);
                rel(bad, bx[1] == 1);
                no_overlap(bad, std::vector<IntRef>{bx[0], bx[1]}, std::vector<IntRef>{bw[0], bw[1]},
                           std::vector<IntRef>{by[0], by[1]}, std::vector<IntRef>{bh[0], bh[1]},
                           std::vector<BoolRef>{bq[0], bq[1]});
                if (bad.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                    return false;
            }
            return true;
        }
    } packing_no_overlap;

    /// no_overlap at the integer limits, on rejected and empty input, under cse and at size
    class PackingNoOverlapBoundaries : public Test::Base {
    public:
        PackingNoOverlapBoundaries() : Test::Base("Model::Posting::Packing::Core::NoOverlapBoundaries") {}
        bool
        run() override {
            {
                for (unsigned int level = 0; level < 4; level++) {
                    Gecode::Model m;
                    auto x = m.int_var(Int::Limits::min, Int::Limits::max);
                    auto y = m.int_var(0, 0);
                    rel(m, x == 0);
                    no_overlap(m, {x}, IntArgs({1}), {y}, IntArgs({1}));
                    if (m.compile(static_cast<ModelCompileLevel>(level)).root()->status() == SS_FAILED)
                        return false;
                }
            }
            {
                for (unsigned int level = 0; level < 4; level++) {
                    Gecode::Model m;
                    auto x = m.int_var(Int::Limits::min, Int::Limits::max);
                    auto y = m.int_var(0, 0), w = m.int_var(0, Int::Limits::max), h = m.int_var(0, 1);
                    rel(m, x == Int::Limits::max - 1);
                    rel(m, w == 1);
                    rel(m, h == 1);
                    no_overlap(m, std::vector<IntRef>{x}, std::vector<IntRef>{w}, std::vector<IntRef>{y},
                               std::vector<IntRef>{h});
                    if (m.compile(static_cast<ModelCompileLevel>(level)).root()->status() == SS_FAILED)
                        return false;
                }
            }
            {
                Gecode::Model m;
                auto x = m.int_var(0, 0), y = m.int_var(0, 0);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto revision = Inspector::revision(m);
                try {
                    no_overlap(m, {x}, IntArgs({-1}), {y}, IntArgs({1}));
                    return false;
                } catch (const Int::OutOfLimits&) {
                    // Expected
                }
                if (Inspector::revision(m) != revision || m.operation_count() != 0)
                    return false;
                // The redundant cumulatives must not reject what no_overlap accepts.
                Gecode::Model wide;
                auto wx = wide.int_vars(2, 0, 2000000000), wy = wide.int_vars(2, 0, 2000000000);
                no_overlap(wide, {wx[0], wx[1]}, IntArgs({1, 1}), {wy[0], wy[1]}, IntArgs({1, 1}));
                if (wide.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
                Gecode::Model overflow;
                auto high = overflow.int_var(Int::Limits::max, Int::Limits::max), zero = overflow.int_var(0, 0);
                no_overlap(overflow, {high}, IntArgs({1}), {zero}, IntArgs({1}));
                try {
                    (void)overflow.compile(ModelCompileLevel::Direct).root();
                    return false;
                } catch (const Int::OutOfLimits&) {
                    // Expected
                }
            }
            {
                Gecode::Model m;
                auto x = m.int_var(0, 0), y = m.int_var(0, 0);
                auto w = m.int_var(-1, -1), h = m.int_var(1, 1);
                no_overlap(m, std::vector<IntRef>{x}, std::vector<IntRef>{w}, std::vector<IntRef>{y},
                           std::vector<IntRef>{h});
                if (m.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                auto x = m.int_vars(2, 0, 0), y = m.int_vars(2, 0, 0);
                auto w = m.int_vars(2, 0, 0), h = m.int_vars(2, 1, 1);
                diffn_nonstrict(m, std::vector<IntRef>{x[0], x[1]}, std::vector<IntRef>{w[0], w[1]},
                                std::vector<IntRef>{y[0], y[1]}, std::vector<IntRef>{h[0], h[1]});
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
            }
            {
                Gecode::Model m;
                std::vector<IntRef> empty;
                no_overlap(m, empty, IntArgs(), empty, IntArgs());
                if (m.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                    return false;
                Gecode::Model bad;
                auto x = bad.int_var(0, 1);
                const auto revision = Inspector::revision(bad);
                try {
                    no_overlap(bad, {x}, IntArgs(), {x}, IntArgs({1}));
                    return false;
                } catch (const Int::ArgumentSizeMismatch&) {
                    // Expected
                }
                if (Inspector::revision(bad) != revision || bad.operation_count() != 0)
                    return false;
            }
            {
                Gecode::Model source;
                (void)source.int_aux(0, 1);
                auto x = source.int_vars(2, 0, 2), y = source.int_vars(2, 0, 1);
                for (int copy = 0; copy < 2; copy++)
                    no_overlap(source, {x[0], x[1]}, IntArgs({1, 1}), {y[0], y[1]}, IntArgs({1, 1}));
                output(source, x[0]);
                if (!legalizes_independently_of_cse(Gecode::Model(source)))
                    return false;
            }
            {
                const int n = 256;
                Gecode::Model m;
                auto xa = m.int_vars(n, 0, n - 1), ya = m.int_vars(n, 0, 0);
                std::vector<IntRef> x(xa.begin(), xa.end()), y(ya.begin(), ya.end());
                IntArgs unit = IntArgs::create(n, 1, 0);
                for (int i = 0; i < n; i++)
                    rel(m, x[i] == i);
                no_overlap(m, x, unit, y, unit);
                auto c = m.compile(ModelCompileLevel::Direct);
                if (c.operation_count() != n + 1U || c.root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } packing_no_overlap_boundaries;

    class DeferredPacking : public Test::Base {
        enum { PREFAILED, CAPACITY, DIMENSION, CLIQUE };
        class NativeFailure : public Space {
        public:
            IntSet conflicts;
            explicit NativeFailure(int mode) {
                if (mode == PREFAILED)
                    fail();
                const int items = mode == CLIQUE ? 3 : 1;
                const int bins = mode == CLIQUE ? 2 : 1;
                IntVarArgs loads(bins), positions(items);
                for (int i = 0; i < bins; i++)
                    loads[i] = IntVar(*this, mode == CAPACITY ? 5 : 0,
                                      mode == CAPACITY    ? 5
                                      : mode == DIMENSION ? 0
                                                          : 3);
                for (int i = 0; i < items; i++)
                    positions[i] = IntVar(*this, mode == DIMENSION ? -1 : 0, mode == DIMENSION ? -1 : bins - 1);
                IntArgs sizes(items);
                for (int i = 0; i < items; i++)
                    sizes[i] = 2;
                conflicts = Gecode::bin_packing(*this, 1, loads, positions, sizes, IntArgs({3}));
            }
            NativeFailure(NativeFailure& other) : Space(other), conflicts(other.conflicts) {}
            Space*
            copy() override {
                return new NativeFailure(*this);
            }
        };

        static bool
        first_choice_assigns_bin(ModelSpace& root, IntRef bin, IntRef later) {
            if (root.status() != SS_BRANCH)
                return false;
            const Choice* choice = root.choice();
            std::unique_ptr<ModelSpace> child(root.clone());
            child->commit(*choice, 0);
            delete choice;
            return child->status() != SS_FAILED && child->var(bin).assigned() && !child->var(later).assigned();
        }

    public:
        DeferredPacking() : Test::Base("Model::Posting::Packing::Deferred") {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Advanced}) {
                Gecode::Model model;
                auto loads = model.int_vars(2, 0, 5);
                auto bins = model.int_vars(2, 0, 1);
                auto later = model.int_var(0, 1);
                auto before = std::make_shared<int>(-1);
                auto after = std::make_shared<int>(-1);
                post(model, "before-multidimensional-packing", {{loads[0]}},
                     ModelPropagatorCallback([before, load = loads[0]](ModelPropagatorContext& context) {
                         *before = context.var(load).max();
                     }));
                auto conflicts =
                    bin_packing(model, 1, {loads[0], loads[1]}, {bins[0], bins[1]}, IntArgs({2, 2}), IntArgs({3}));
                post(model, "after-multidimensional-packing", {{loads[0]}},
                     ModelPropagatorCallback([after, load = loads[0]](ModelPropagatorContext& context) {
                         *after = context.var(load).max();
                     }));
                assign(model, conflicts, INT_ASSIGN_MIN());
                branch(model, {later}, INT_VAR_NONE(), INT_VAL_MIN());
                variable_group(model, "bins", {std::vector<IntRef>(bins.begin(), bins.end())});
                variable_group(model, "later", {{later}});
                minimize(model, later);
                auto compiled = model.compile(level);
                auto root = compiled.root();
                auto repeated = compiled.root();
                if (*before != 5 || *after != 3)
                    return false;
                if (!first_choice_assigns_bin(*root, bins[0], later) ||
                    !first_choice_assigns_bin(*repeated, bins[0], later))
                    return false;
                auto source = compiled.root();
                if (source->status() != SS_BRANCH)
                    return false;
                std::unique_ptr<ModelSpace> clone(source->clone());
                if (!first_choice_assigns_bin(*clone, bins[0], later))
                    return false;
                std::vector<ModelVariableGroup> groups;
                for (const auto& group : compiled.variable_groups())
                    if (group.source == ModelVariableGroupSource::Explicit)
                        groups.push_back(group);
                std::ranges::reverse(groups);
                ModelBranchPlan plan(groups, INT_VAR_NONE(), INT_VAL_MIN(), BOOL_VAR_NONE(), BOOL_VAL_MIN());
                auto configured = compiled.root(plan);
                if (!first_choice_assigns_bin(*configured, bins[0], later))
                    return false;
                BAB<ModelSpace> search(compiled.root(plan).get());
                std::unique_ptr<ModelSpace> solution(search.next());
                if (!solution || solution->objective_value() != 0)
                    return false;
            }

            // Optional packing legalization renumbers the earlier packing record.
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Advanced}) {
                Gecode::Model model;
                auto old_load = model.int_var(1, 1), old_bin = model.int_var(0, 0);
                auto present = model.bool_var(1, 1);
                bin_packing(model, {old_load}, {old_bin}, IntArgs({1}), {present});
                auto loads = model.int_vars(2, 0, 3), bins = model.int_vars(2, 0, 1);
                auto later = model.int_var(0, 1);
                auto conflicts =
                    bin_packing(model, 1, {loads[0], loads[1]}, {bins[0], bins[1]}, IntArgs({2, 2}), IntArgs({3}));
                assign(model, conflicts, INT_ASSIGN_MIN());
                branch(model, {later}, INT_VAR_NONE(), INT_VAL_MIN());
                auto root = model.compile(level).root();
                if (!first_choice_assigns_bin(*root, bins[0], later))
                    return false;
            }

            Gecode::Model source;
            auto load = source.int_aux(0, 3);
            auto bin = source.int_var(0, 0);
            Gecode::Model early(source);
            auto conflicts = bin_packing(source, 1, {load}, {bin}, IntArgs({2}), IntArgs({3}));
            Gecode::Model direct(source), transitive(direct), unrelated;
            assign(source, conflicts, INT_ASSIGN_MIN());
            assign(direct, conflicts, INT_ASSIGN_MIN());
            assign(transitive, conflicts, INT_ASSIGN_MIN());
            for (auto* rejected : {&early, &unrelated}) {
                // Read after the expected exception, which the analyzer does not model
                // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
                const auto count = rejected->operation_count();
                const auto revision = Inspector::revision(*rejected);
                // NOLINTEND(clang-analyzer-deadcode.DeadStores)
                try {
                    assign(*rejected, conflicts, INT_ASSIGN_MIN());
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                if (rejected->operation_count() != count || Inspector::revision(*rejected) != revision)
                    return false;
            }
            try {
                assign(source, ModelBinPackingConflicts(), INT_ASSIGN_MIN());
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                bin_packing(source, 1, {load + 1}, {bin}, IntArgs({2}), IntArgs({3}));
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (transitive.compile(ModelCompileLevel::Advanced).root()->status() == SS_FAILED)
                return false;

            for (int mode = PREFAILED; mode <= CLIQUE; mode++) {
                NativeFailure native(mode);
                const bool expect_clique = mode == CLIQUE;
                if (native.status() != SS_FAILED || native.conflicts.size() != (expect_clique ? 3 : 0))
                    return false;
                Gecode::Model model;
                const int items = expect_clique ? 3 : 1, bins = expect_clique ? 2 : 1;
                auto loads = model.int_vars(bins, mode == CAPACITY ? 5 : 0,
                                            mode == CAPACITY    ? 5
                                            : mode == DIMENSION ? 0
                                                                : 3);
                auto positions = model.int_vars(items, mode == DIMENSION ? -1 : 0, mode == DIMENSION ? -1 : bins - 1);
                if (mode == PREFAILED)
                    rel(model, loads[0] == 4);
                IntArgs sizes(items);
                for (int i = 0; i < items; i++)
                    sizes[i] = 2;
                auto result = bin_packing(model, 1, std::vector<Gecode::Model::IntExpr>(loads.begin(), loads.end()),
                                          std::vector<Gecode::Model::IntExpr>(positions.begin(), positions.end()),
                                          sizes, IntArgs({3}));
                assign(model, result, INT_ASSIGN_MIN());
                auto reached = std::make_shared<bool>(false);
                post(model, "after-packing-assignment", {},
                     ModelPropagatorCallback([reached](ModelPropagatorContext&) { *reached = true; }));
                if (model.compile(ModelCompileLevel::Direct).root()->status() != SS_FAILED || !*reached)
                    return false;
            }
            return true;
        }
    } deferred_packing;

    /// Each native unary and cumulative shape, with braced lists, must
    /// resolve to exactly one overload with MiniModel and the driver
    /// included; ambiguity fails to compile.
    [[maybe_unused]] void
    scheduling_calls(Gecode::Model& model) {
        const auto x = model.int_vars(3, 0, 9);
        const IntRef c = model.int_var(0, 3);
        const BoolRef b = model.bool_var();
        unary(model, {x[0], x[1]}, {2, 1});
        unary(model, {x[0], x[1]}, {2, 1}, {b, b});
        unary(model, {TT_FIXED_START, TT_FIXED_END}, {x[0], x[1]}, {2, 1});
        unary(model, {TT_FIXED_START, TT_FIXED_END}, {x[0], x[1]}, {2, 1}, {b, b}, IPL_BASIC);
        unary(model, {x[0]}, {x[1]}, {x[2]});
        unary(model, {x[0]}, {x[1]}, {x[2]}, {b});
        cumulative(model, 2, {x[0], x[1]}, {2, 1}, {1, 1});
        cumulative(model, c, {x[0], x[1]}, {2, 1}, {1, 1}, IPL_ADVANCED);
        cumulative(model, 2, {x[0], x[1]}, {2, 1}, {1, 1}, {b, b});
        cumulative(model, c, {x[0], x[1]}, {2, 1}, {1, 1}, {b, b});
        cumulative(model, 2, {TT_FIXED_PROCESSING, TT_FIXED_END}, {x[0], x[1]}, {2, 1}, {1, 1});
        cumulative(model, c, {TT_FIXED_PROCESSING, TT_FIXED_END}, {x[0], x[1]}, {2, 1}, {1, 1}, {b, b});
        cumulative(model, 2, {x[0]}, {x[1]}, {x[2]}, {1});
        cumulative(model, c, {x[0]}, {x[1]}, {x[2]}, {1}, {b});
        cumulative(model, c, {x[0], x[1]}, {x[1], x[2]}, {x[2], x[0]});
    }

}} // namespace Test::Model

// STATISTICS: test-model
