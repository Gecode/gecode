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
#include "test/model/semantic.hh"

#include "test/int.hh"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <exception>
#include <iterator>
#include <memory>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace Test::Model::Semantic {

    using namespace Gecode;

    namespace {

        /// The compile levels every registration is compared at
        const ModelCompileLevel compile_levels[] = {ModelCompileLevel::Direct, ModelCompileLevel::Basic,
                                                    ModelCompileLevel::Advanced, ModelCompileLevel::Full};

        std::string
        level_name(ModelCompileLevel level) {
            switch (level) {
            case ModelCompileLevel::Direct:
                return "O0";
            case ModelCompileLevel::Basic:
                return "O1";
            case ModelCompileLevel::Advanced:
                return "O2";
            case ModelCompileLevel::Full:
                return "O3";
            }
            return "O?";
        }

        std::string
        mode_name(ReifyMode mode) {
            switch (mode) {
            case RM_EQV:
                return "RM_EQV";
            case RM_IMP:
                return "RM_IMP";
            case RM_RIMP:
                return "RM_RIMP";
            }
            return "RM_?";
        }

        std::string
        ipl_name(IntPropLevel ipl) {
            switch (ipl) {
            case IPL_DEF:
                return "IPL_DEF";
            case IPL_VAL:
                return "IPL_VAL";
            case IPL_BND:
                return "IPL_BND";
            case IPL_DOM:
                return "IPL_DOM";
            case IPL_BASIC:
                return "IPL_BASIC";
            case IPL_ADVANCED:
                return "IPL_ADVANCED";
            default:
                return "IPL(" + std::to_string(static_cast<int>(ipl)) + ")";
            }
        }

        bool
        is_reified(const Shape& shape) {
            return shape.reification == Reification::Modes;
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

        std::string
        assignment_text(const Assignment& a, const Shape& shape) {
            std::string s = "ints=" + values_text(a.ints) + " bools=" + values_text(a.bools);
            if (!a.sets.empty()) {
                s += " sets=";
                for (const std::vector<int>& set : a.sets)
                    s += values_text(set);
            }
            if (!a.floats.empty()) {
                std::ostringstream boxes;
                boxes << (a.float_points ? " floats" : " float boxes from");
                for (double v : a.floats)
                    boxes << ' ' << v;
                s += boxes.str();
            }
            if (is_reified(shape))
                s += " control=" + std::to_string(a.control);
            return s;
        }

        /// The lists that describe one set domain in a probe result
        constexpr std::size_t set_domain_lists = 3;

        /**
         * Return the name of the \a i-th domain list of a probe result: ints,
         * Booleans, the control, then three lists per set
         */
        std::string
        variable_name(const Shape& shape, std::size_t i) {
            const std::size_t ints = static_cast<std::size_t>(shape.ints);
            const std::size_t bools = static_cast<std::size_t>(shape.bools);
            const std::size_t control = is_reified(shape) ? 1 : 0;
            if (i < ints)
                return "x" + std::to_string(i);
            if (i < ints + bools)
                return "b" + std::to_string(i - ints);
            if (i < ints + bools + control)
                return "control";
            const std::size_t set = (i - ints - bools - control) / set_domain_lists;
            const char* lists[set_domain_lists] = {" upper bound", " values outside the lower bound", " cardinality"};
            return "s" + std::to_string(set) + lists[(i - ints - bools - control) % set_domain_lists];
        }

        ModelVariables
        declare_variables(Gecode::Model& model, const Shape& shape) {
            ModelVariables variables;
            for (int i = 0; i < shape.ints; i++)
                variables.ints.push_back(model.int_var(shape.min, shape.max));
            for (int i = 0; i < shape.bools; i++)
                variables.bools.push_back(model.bool_var());
            if (is_reified(shape))
                variables.control = model.bool_var();
#ifdef GECODE_HAS_SET_VARS
            for (int i = 0; i < shape.sets.count; i++)
                variables.sets.push_back(model.set_var(IntSet::empty, IntSet(shape.sets.min, shape.sets.max)));
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            for (int i = 0; i < shape.floats.count; i++)
                variables.floats.push_back(model.float_var(shape.floats.min, shape.floats.max));
#endif
            return variables;
        }

        std::vector<std::uint32_t>
        first_indexes(std::size_t n) {
            std::vector<std::uint32_t> indexes(n);
            for (std::size_t i = 0; i < n; i++)
                indexes[i] = static_cast<std::uint32_t>(i);
            return indexes;
        }

        /// Return a plan that branches on every compiled variable
        ModelBranchPlan
        complete_plan(const CompiledModel& compiled) {
            std::vector<ModelVariableGroup> groups;
            if (compiled.int_var_count() > 0)
                groups.emplace_back("ints", ModelVariableType::Integer, ModelVariableGroupSource::Explicit,
                                    first_indexes(compiled.int_var_count()));
            if (compiled.bool_var_count() > 0)
                groups.emplace_back("bools", ModelVariableType::Boolean, ModelVariableGroupSource::Explicit,
                                    first_indexes(compiled.bool_var_count()));
            return ModelBranchPlan(std::move(groups), INT_VAR_NONE(), INT_VAL_MIN(), BOOL_VAR_NONE(), BOOL_VAL_MIN());
        }

        /// Return the shape variables of a Model root as Gecode variables
        NativeVariables
        root_variables(const ModelSpace& root, const ModelVariables& variables, const Shape& shape) {
            NativeVariables resolved;
            for (IntRef x : variables.ints)
                resolved.ints << root.var(x);
            for (BoolRef b : variables.bools)
                resolved.bools << root.var(b);
            if (is_reified(shape))
                resolved.control = root.var(variables.control);
#ifdef GECODE_HAS_SET_VARS
            for (SetRef x : variables.sets)
                resolved.sets << root.var(x);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            for (FloatRef x : variables.floats)
                resolved.floats << root.var(x);
#endif
            return resolved;
        }

        /**
         * Return the values of the assigned discrete shape variables; the
         * caller supplies the float boxes.
         */
        Assignment
        assigned_values(const NativeVariables& variables, const Shape& shape) {
            Assignment a;
            for (auto int_var : variables.ints)
                a.ints.push_back(int_var.val());
            for (auto bool_var : variables.bools)
                a.bools.push_back(bool_var.val());
            if (is_reified(shape))
                a.control = variables.control.val();
#ifdef GECODE_HAS_SET_VARS
            for (auto set_var : variables.sets) {
                std::vector<int> elements;
                for (SetVarGlbValues i(set_var); i(); ++i)
                    elements.push_back(i.val());
                a.sets.push_back(std::move(elements));
            }
#endif
            return a;
        }

        /// Return the next float above \a v
        double
        next_float(double v) {
            return std::nextafter(v, v + 1);
        }

        /// Return every tuple of float box starts, one tuple without floats
        std::vector<std::vector<double>>
        float_boxes(const FloatShape& floats) {
            std::vector<double> grid;
            for (int k = 0; floats.min + k * floats.step <= floats.max; k++)
                grid.push_back(floats.min + k * floats.step);
            std::vector<std::vector<double>> boxes{{}};
            for (int i = 0; i < floats.count; i++) {
                std::vector<std::vector<double>> longer;
                for (const std::vector<double>& box : boxes)
                    for (double v : grid) {
                        longer.push_back(box);
                        longer.back().push_back(v);
                    }
                boxes = std::move(longer);
            }
            return boxes;
        }

#ifdef GECODE_HAS_SET_VARS
        /// Branch on the shape sets of \a home, whose search enumerates them
        void
        branch_on_sets(Space& home, const NativeVariables& variables) {
            branch(home, variables.sets, SET_VAR_NONE(), SET_VAL_MIN_INC());
        }
#endif

        /// Restrict the shape floats of \a home to the boxes, or the \a points, starting at \a box
        void
        restrict_floats([[maybe_unused]] Space& home, [[maybe_unused]] const NativeVariables& variables,
                        [[maybe_unused]] const std::vector<double>& box, [[maybe_unused]] bool points) {
#ifdef GECODE_HAS_FLOAT_VARS
            for (std::size_t i = 0; i < box.size(); i++)
                dom(home, variables.floats[static_cast<int>(i)], box[i], points ? box[i] : next_float(box[i]));
#endif
        }

        void
        sort_distinct(std::vector<Assignment>& solutions) {
            std::ranges::sort(solutions, std::less<>{});
            solutions.erase(std::ranges::unique(solutions).begin(), solutions.end());
        }

        /**
         * Return the solutions of \a root projected onto the shape variables,
         * which \a variables_of reads from a space. Every float box gets its
         * own search; a projection repeats when auxiliaries take several
         * values.
         */
        template <class Root, class VariablesOf>
        std::vector<Assignment>
        box_solutions(Root& root, const VariablesOf& variables_of, const Shape& shape) {
            std::vector<Assignment> solutions;
            if (root.status() == SS_FAILED)
                return solutions;
            for (const std::vector<double>& box : float_boxes(shape.floats)) {
                std::unique_ptr<Root> start(root.clone());
                restrict_floats(*start, variables_of(*start), box, shape.floats.points);
                DFS<Root> search(start.get());
                while (std::unique_ptr<Root> solution{search.next()}) {
                    solutions.push_back(assigned_values(variables_of(*solution), shape));
                    solutions.back().floats = box;
                    solutions.back().float_points = shape.floats.points;
                }
            }
            sort_distinct(solutions);
            return solutions;
        }

        /**
         * Return the Model solutions projected onto the shape variables. The
         * plan branches on every integer and Boolean, the harness on the
         * shape sets; float auxiliaries are only propagated, as natively.
         */
        std::vector<Assignment>
        model_solutions(const CompiledModel& compiled, const ModelVariables& variables, const Shape& shape) {
            std::unique_ptr<ModelSpace> root = compiled.root(complete_plan(compiled));
#ifdef GECODE_HAS_SET_VARS
            branch_on_sets(*root, root_variables(*root, variables, shape));
#endif
            return box_solutions(
                *root, [&](const ModelSpace& space) { return root_variables(space, variables, shape); }, shape);
        }

        /// The native reference space: shape variables, control last
        class NativeSpace : public Space {
            IntVarArray _ints;
            BoolVarArray _bools;
#ifdef GECODE_HAS_SET_VARS
            SetVarArray _sets;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            FloatVarArray _floats;
#endif
            Shape _shape;

        public:
            NativeSpace(const Shape& shape, const NativePost& post, const Posting& posting)
                : _ints(*this, shape.ints, shape.min, shape.max),
                  _bools(*this, shape.bools + (is_reified(shape) ? 1 : 0), 0, 1),
#ifdef GECODE_HAS_SET_VARS
                  _sets(*this, shape.sets.count, IntSet::empty, shape.sets.min, shape.sets.max),
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                  _floats(*this, shape.floats.count, shape.floats.min, shape.floats.max),
#endif
                  _shape(shape) {
                post(*this, variables(), posting);
                branch(*this, _ints, INT_VAR_NONE(), INT_VAL_MIN());
                branch(*this, _bools, BOOL_VAR_NONE(), BOOL_VAL_MIN());
#ifdef GECODE_HAS_SET_VARS
                branch_on_sets(*this, variables());
#endif
            }
            NativeSpace(NativeSpace& source) : Space(source), _shape(source._shape) {
                _ints.update(*this, source._ints);
                _bools.update(*this, source._bools);
#ifdef GECODE_HAS_SET_VARS
                _sets.update(*this, source._sets);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                _floats.update(*this, source._floats);
#endif
            }
            Space*
            copy() override {
                return new NativeSpace(*this);
            }
            NativeVariables
            variables() const {
                NativeVariables v;
                v.ints = IntVarArgs(_ints);
                for (int i = 0; i < _shape.bools; i++)
                    v.bools << _bools[i];
                if (is_reified(_shape))
                    v.control = _bools[_shape.bools];
#ifdef GECODE_HAS_SET_VARS
                v.sets = SetVarArgs(_sets);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
                v.floats = FloatVarArgs(_floats);
#endif
                return v;
            }
        };

        std::vector<Assignment>
        native_solutions(const Shape& shape, const NativePost& post, const Posting& posting) {
            NativeSpace root(shape, post, posting);
            return box_solutions(root, [](const NativeSpace& space) { return space.variables(); }, shape);
        }

        /// Return every tuple of \a n values from \a domain
        std::vector<std::vector<int>>
        all_tuples(int n, const IntSet& domain, Support::RandomGenerator& rand) {
            // CpltAssignment cannot enumerate zero variables
            if (n == 0)
                return {std::vector<int>()};
            std::vector<std::vector<int>> tuples;
            for (Int::CpltAssignment a(n, domain); a.has_more(); a.next(rand)) {
                std::vector<int> tuple(static_cast<std::size_t>(n));
                for (int i = 0; i < n; i++)
                    tuple[static_cast<std::size_t>(i)] = a[i];
                tuples.push_back(std::move(tuple));
            }
            return tuples;
        }

        /// Return every tuple of \a n subsets of [\a min,\a max], each in increasing order
        std::vector<std::vector<std::vector<int>>>
        all_set_tuples(int n, int min, int max) {
            const int width = max - min + 1;
            std::vector<std::vector<int>> subsets;
            for (unsigned int bits = 0; bits < (1U << width); bits++) {
                std::vector<int> subset;
                for (int i = 0; i < width; i++)
                    if ((bits & (1U << i)) != 0)
                        subset.push_back(min + i);
                subsets.push_back(std::move(subset));
            }
            std::vector<std::vector<std::vector<int>>> tuples{{}};
            for (int i = 0; i < n; i++) {
                std::vector<std::vector<std::vector<int>>> longer;
                for (const std::vector<std::vector<int>>& tuple : tuples)
                    for (const std::vector<int>& subset : subsets) {
                        longer.push_back(tuple);
                        longer.back().push_back(subset);
                    }
                tuples = std::move(longer);
            }
            return tuples;
        }

        /// Return every assignment of the shape variables other than the control
        std::vector<Assignment>
        all_assignments(const Shape& shape, Support::RandomGenerator& rand) {
            const auto int_tuples = all_tuples(shape.ints, IntSet(shape.min, shape.max), rand);
            const auto bool_tuples = all_tuples(shape.bools, IntSet(0, 1), rand);
            const auto set_tuples = all_set_tuples(shape.sets.count, shape.sets.min, shape.sets.max);
            const auto boxes = float_boxes(shape.floats);
            std::vector<Assignment> assignments;
            for (const std::vector<int>& ints : int_tuples)
                for (const std::vector<int>& bools : bool_tuples)
                    for (const std::vector<std::vector<int>>& sets : set_tuples)
                        for (const std::vector<double>& box : boxes)
                            assignments.push_back({ints, bools, 0, sets, box, shape.floats.points});
            return assignments;
        }

        /// Whether \a control in \a mode agrees with whether the constraint \a holds
        bool
        reified_holds(ReifyMode mode, bool holds, bool control) {
            switch (mode) {
            case RM_EQV:
                return control == holds;
            case RM_IMP:
                return !control || holds;
            case RM_RIMP:
                return !holds || control;
            }
            throw std::logic_error("unknown reification mode");
        }

        /// Return the sorted \a solutions without the sorted \a undecided assignments
        std::vector<Assignment>
        decided(const std::vector<Assignment>& solutions, const std::vector<Assignment>& undecided) {
            std::vector<Assignment> kept;
            std::ranges::set_difference(solutions, undecided, std::back_inserter(kept), std::less<>{});
            return kept;
        }

        /// Describe the first difference between two sorted solution lists
        std::optional<std::string>
        solution_mismatch(const std::vector<Assignment>& actual, const std::vector<Assignment>& expected,
                          const Shape& shape) {
            std::vector<Assignment> extra, missing;
            std::ranges::set_difference(actual, expected, std::back_inserter(extra), std::less<>{});
            std::ranges::set_difference(expected, actual, std::back_inserter(missing), std::less<>{});
            if (extra.empty() && missing.empty())
                return std::nullopt;
            std::string problem = "assignment ";
            if (!extra.empty())
                problem += assignment_text(extra.front(), shape) + " is a Model solution but not a reference solution";
            else
                problem +=
                    assignment_text(missing.front(), shape) + " is a reference solution but not a Model solution";
            return problem + " (Model " + std::to_string(actual.size()) + ", reference " +
                   std::to_string(expected.size()) + " solutions)";
        }

        /// Whether a root survives a probe
        enum class RootStatus {
            Propagated, ///< The root reached a fixpoint
            Failed      ///< The root failed
        };

        /// The shape variable domains of a root after a probe
        struct RootDomains {
            RootStatus status;
            /**
             * Values of the ints, Booleans and control, then the domain lists
             * of each set; empty when failed
             */
            std::vector<std::vector<int>> values;
        };

        bool
        operator==(const RootDomains& a, const RootDomains& b) {
            return a.status == b.status && a.values == b.values;
        }

        /// How the Model domains must relate to the reference domains
        enum class Strength {
            Equal,   ///< The domains are equal
            NoWeaker ///< Every Model domain is a subset of the reference domain
        };

        std::vector<int>
        values_of(IntVar x) {
            std::vector<int> values;
            for (IntVarValues i(x); i(); ++i)
                values.push_back(i.val());
            return values;
        }

        std::vector<int>
        values_of(BoolVar b) {
            std::vector<int> values;
            for (int v = b.min(); v <= b.max(); v++)
                values.push_back(v);
            return values;
        }

#ifdef GECODE_HAS_SET_VARS
        /**
         * Append the domain lists of \a s over the shape universe to
         * \a values: the upper bound, the values outside the lower bound and
         * the cardinality range. Each list only shrinks as \a s is pruned.
         */
        void
        append_set_domain(SetVar s, const SetShape& shape, std::vector<std::vector<int>>& values) {
            std::vector<int> upper, outside_lower, cardinalities;
            for (SetVarLubValues i(s); i(); ++i)
                upper.push_back(i.val());
            for (int v = shape.min; v <= shape.max; v++)
                if (!s.contains(v))
                    outside_lower.push_back(v);
            for (unsigned int c = s.card_min(); c <= s.card_max(); c++)
                cardinalities.push_back(static_cast<int>(c));
            values.push_back(std::move(upper));
            values.push_back(std::move(outside_lower));
            values.push_back(std::move(cardinalities));
        }
#endif

        /// Apply \a probe to \a variables of \a home, propagate, and read the domains
        RootDomains
        probe_domains(Space& home, const NativeVariables& variables, const Probe& probe, const Shape& shape) {
            for (std::size_t i = 0; i < probe.ints.size(); i++)
                dom(home, variables.ints[static_cast<int>(i)], probe.ints[i]);
            for (std::size_t i = 0; i < probe.bools.size(); i++) {
                rel(home, variables.bools[static_cast<int>(i)], IRT_GQ, probe.bools[i].min());
                rel(home, variables.bools[static_cast<int>(i)], IRT_LQ, probe.bools[i].max());
            }
#ifdef GECODE_HAS_SET_VARS
            for (std::size_t i = 0; i < probe.sets.size(); i++) {
                dom(home, variables.sets[static_cast<int>(i)], SRT_SUP, probe.sets[i].glb);
                dom(home, variables.sets[static_cast<int>(i)], SRT_SUB, probe.sets[i].lub);
            }
#endif
            if (home.status() == SS_FAILED)
                return {RootStatus::Failed, {}};
            RootDomains domains{RootStatus::Propagated, {}};
            for (auto int_var : variables.ints)
                domains.values.push_back(values_of(int_var));
            for (auto bool_var : variables.bools)
                domains.values.push_back(values_of(bool_var));
            if (is_reified(shape))
                domains.values.push_back(values_of(variables.control));
#ifdef GECODE_HAS_SET_VARS
            for (auto set_var : variables.sets)
                append_set_domain(set_var, shape.sets, domains.values);
#endif
            return domains;
        }

        /**
         * Describe how the Model domains \a actual violate the reference
         * domains \a expected under \a strength. A failed Model root is no
         * weaker than any reference root.
         */
        std::optional<std::string>
        propagation_mismatch(const RootDomains& actual, const RootDomains& expected, Strength strength,
                             const Shape& shape) {
            const bool model_failed = actual.status == RootStatus::Failed;
            const bool reference_failed = expected.status == RootStatus::Failed;
            if (model_failed || reference_failed) {
                if (model_failed == reference_failed || (model_failed && strength == Strength::NoWeaker))
                    return std::nullopt;
                return std::string(model_failed ? "the Model root fails but the reference root does not"
                                                : "the reference root fails but the Model root does not");
            }
            for (std::size_t i = 0; i < actual.values.size(); i++) {
                const std::vector<int>& a = actual.values[i];
                const std::vector<int>& e = expected.values[i];
                const bool agrees = strength == Strength::Equal ? a == e : std::ranges::includes(e, a);
                if (!agrees)
                    return "variable " + variable_name(shape, i) + " has Model domain " + values_text(a) +
                           " but reference domain " + values_text(e);
            }
            return std::nullopt;
        }

    } // namespace

    bool
    operator<(const Assignment& a, const Assignment& b) {
        if (a.ints != b.ints)
            return a.ints < b.ints;
        if (a.bools != b.bools)
            return a.bools < b.bools;
        if (a.sets != b.sets)
            return a.sets < b.sets;
        if (a.floats != b.floats)
            return a.floats < b.floats;
        return a.control < b.control;
    }

    bool
    operator==(const Assignment& a, const Assignment& b) {
        return a.ints == b.ints && a.bools == b.bools && a.sets == b.sets && a.floats == b.floats &&
               a.control == b.control;
    }

#ifdef GECODE_HAS_FLOAT_VARS
    FloatVal
    Assignment::box(int i) const {
        const double v = floats[static_cast<std::size_t>(i)];
        return float_points ? FloatVal(v) : FloatVal(v, next_float(v));
    }
#endif

    Gecode::Model::Reify
    ModelVariables::reify(ReifyMode mode) const {
        switch (mode) {
        case RM_EQV:
            return eqv(control);
        case RM_IMP:
            return imp(control);
        case RM_RIMP:
            return rimp(control);
        }
        throw std::logic_error("unknown reification mode");
    }

    Gecode::Model::IntExprArgs
    ModelVariables::int_args(int first, int n) const {
        Gecode::Model::IntExprArgs args(n);
        for (int i = 0; i < n; i++)
            args[i] = ints[static_cast<std::size_t>(first) + i];
        return args;
    }

    Gecode::Model::BoolExprArgs
    ModelVariables::bool_args(int first, int n) const {
        Gecode::Model::BoolExprArgs args(n);
        for (int i = 0; i < n; i++)
            args[i] = bools[static_cast<std::size_t>(first) + i];
        return args;
    }

    Gecode::Model::OptionalIntExprArgs
    ModelVariables::optional_int_args(int first, int presence, int n) const {
        Gecode::Model::OptionalIntExprArgs args(n);
        for (int i = 0; i < n; i++)
            args[i] = {ints[static_cast<std::size_t>(first) + i], bools[static_cast<std::size_t>(presence) + i]};
        return args;
    }

    Gecode::Model::OptionalBoolExprArgs
    ModelVariables::optional_bool_args(int first, int presence, int n) const {
        Gecode::Model::OptionalBoolExprArgs args(n);
        for (int i = 0; i < n; i++)
            args[i] = {bools[static_cast<std::size_t>(first) + i], bools[static_cast<std::size_t>(presence) + i]};
        return args;
    }

#ifdef GECODE_HAS_SET_VARS
    Gecode::Model::SetExprArgs
    ModelVariables::set_args(int first, int n) const {
        Gecode::Model::SetExprArgs args(n);
        for (int i = 0; i < n; i++)
            args[i] = sets[static_cast<std::size_t>(first) + i];
        return args;
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    Gecode::Model::FloatExprArgs
    ModelVariables::float_args(int first, int n) const {
        Gecode::Model::FloatExprArgs args(n);
        for (int i = 0; i < n; i++)
            args[i] = floats[static_cast<std::size_t>(first) + i];
        return args;
    }
#endif

    Reify
    NativeVariables::reify(ReifyMode mode) const {
        return Reify(control, mode);
    }

    IntVarArgs
    NativeVariables::int_args(int first, int n) const {
        IntVarArgs args(n);
        for (int i = 0; i < n; i++)
            args[i] = ints[first + i];
        return args;
    }

    BoolVarArgs
    NativeVariables::bool_args(int first, int n) const {
        BoolVarArgs args(n);
        for (int i = 0; i < n; i++)
            args[i] = bools[first + i];
        return args;
    }

#ifdef GECODE_HAS_SET_VARS
    SetVarArgs
    NativeVariables::set_args(int first, int n) const {
        SetVarArgs args(n);
        for (int i = 0; i < n; i++)
            args[i] = sets[first + i];
        return args;
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    FloatVarArgs
    NativeVariables::float_args(int first, int n) const {
        FloatVarArgs args(n);
        for (int i = 0; i < n; i++)
            args[i] = floats[first + i];
        return args;
    }
#endif

    std::vector<IntPropLevel>
    all_levels() {
        return {IPL_DEF, IPL_VAL, IPL_BND, IPL_DOM};
    }

    std::vector<IntPropLevel>
    default_level() {
        return {IPL_DEF};
    }

    std::vector<IntRelType>
    all_relations() {
        return {IRT_EQ, IRT_NQ, IRT_LQ, IRT_LT, IRT_GQ, IRT_GR};
    }

    std::string
    relation_name(IntRelType irt) {
        switch (irt) {
        case IRT_EQ:
            return "EQ";
        case IRT_NQ:
            return "NQ";
        case IRT_LQ:
            return "LQ";
        case IRT_LT:
            return "LE";
        case IRT_GQ:
            return "GQ";
        case IRT_GR:
            return "GR";
        }
        throw std::logic_error("unknown integer relation");
    }

    std::string
    operation_name(BoolOpType op) {
        switch (op) {
        case BOT_AND:
            return "AND";
        case BOT_OR:
            return "OR";
        case BOT_IMP:
            return "IMP";
        case BOT_EQV:
            return "EQV";
        case BOT_XOR:
            return "XOR";
        }
        throw std::logic_error("unknown Boolean operation");
    }

    std::vector<int>
    slice(const std::vector<int>& values, int first, int n) {
        return std::vector<int>(values.begin() + first, values.begin() + first + n);
    }

    bool
    holds(int a, IntRelType irt, int b) {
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

    /*
     * Registrations
     *
     */

    Test::Test(const std::string& name, std::string signature, Shape shape, ModelPost post,
               std::vector<IntPropLevel> levels)
        : ::Test::Base("Model::Semantic::" + name), _signature(std::move(signature)), _shape(shape),
          _post(std::move(post)), _levels(std::move(levels)) {}

    const std::string&
    Test::signature() const {
        return _signature;
    }

    const Shape&
    Test::shape() const {
        return _shape;
    }

    std::vector<ReifyMode>
    Test::modes() const {
        // An unreified posting reads no mode; RM_EQV stands in for none
        if (!is_reified(_shape))
            return {RM_EQV};
        return {RM_EQV, RM_IMP, RM_RIMP};
    }

    bool
    Test::run() {
        bool ok = true;
        for (IntPropLevel ipl : _levels)
            for (ReifyMode mode : modes())
                if (!check_posting({ipl, mode}))
                    ok = false;
        return ok;
    }

    bool
    Test::check_posting(const Posting& posting) const {
        Gecode::Model model;
        const ModelVariables variables = declare_variables(model, _shape);
        try {
            _post(model, variables, posting);
        } catch (const std::exception& e) {
            return fail(describe(posting), std::string("the Model posting throws: ") + e.what());
        }
        Reference expected;
        try {
            expected = expected_solutions(posting);
        } catch (const std::exception& e) {
            return fail(describe(posting), std::string("the reference throws: ") + e.what());
        }
        bool ok = true;
        for (ModelCompileLevel level : compile_levels) {
            try {
                const CompiledModel compiled = model.compile(level);
                const std::vector<Assignment> actual =
                    decided(model_solutions(compiled, variables, _shape), expected.undecided);
                if (std::optional<std::string> mismatch = solution_mismatch(actual, expected.solutions, _shape))
                    ok = fail(describe(level, posting), *mismatch);
                if (!check_propagation(level, posting, compiled, variables))
                    ok = false;
            } catch (const std::exception& e) {
                ok = fail(describe(level, posting), std::string("compiling or solving throws: ") + e.what());
            }
        }
        return ok;
    }

    bool
    Test::check_propagation(ModelCompileLevel, const Posting&, const CompiledModel&, const ModelVariables&) const {
        return true;
    }

    std::string
    Test::describe(const Posting& posting) const {
        return "mode " + (is_reified(_shape) ? mode_name(posting.mode) : "none") + ", ipl " + ipl_name(posting.ipl);
    }

    std::string
    Test::describe(ModelCompileLevel level, const Posting& posting) const {
        return "level " + level_name(level) + ", " + describe(posting);
    }

    bool
    Test::fail(const std::string& configuration, const std::string& problem) const {
        // The log is shared; -log runs single-threaded, so only then write it
        if (opt.log)
            olog << name() << ": " << configuration << ": " << problem << '\n';
        return false;
    }

    NativeTest::NativeTest(const std::string& name, std::string signature, Shape shape, ModelPost post,
                           NativePost native, std::vector<IntPropLevel> levels, Propagation propagation)
        : Test(name, std::move(signature), shape, std::move(post), std::move(levels)), _native(std::move(native)),
          _propagation(std::move(propagation)) {}

    bool
    NativeTest::run() {
        const bool compared = Test::run();
        const bool valid = probes_are_valid();
        return compared && valid;
    }

    Reference
    NativeTest::expected_solutions(const Posting& posting) const {
        return {native_solutions(shape(), _native, posting), {}};
    }

    bool
    NativeTest::check_propagation(ModelCompileLevel level, const Posting& posting, const CompiledModel& compiled,
                                  const ModelVariables& variables) const {
        // Only O0 promises the native fixpoint; later levels may prune more
        const Strength strength = level == ModelCompileLevel::Direct ? Strength::Equal : Strength::NoWeaker;
        bool ok = true;
        for (std::size_t p = 0; p < _propagation.probes.size(); p++) {
            const Probe& probe = _propagation.probes[p];
            NativeSpace native(shape(), _native, posting);
            const RootDomains expected = probe_domains(native, native.variables(), probe, shape());
            std::unique_ptr<ModelSpace> root = compiled.root();
            const RootDomains actual = probe_domains(*root, root_variables(*root, variables, shape()), probe, shape());
            if (std::optional<std::string> mismatch = propagation_mismatch(actual, expected, strength, shape()))
                ok = fail(describe(level, posting) + ", probe " + std::to_string(p), *mismatch);
        }
        return ok;
    }

    bool
    NativeTest::probes_fit() const {
        bool ok = true;
        for (std::size_t p = 0; p < _propagation.probes.size(); p++) {
            const Probe& probe = _propagation.probes[p];
            if (probe.ints.size() > static_cast<std::size_t>(shape().ints) ||
                probe.bools.size() > static_cast<std::size_t>(shape().bools) ||
                probe.sets.size() > static_cast<std::size_t>(shape().sets.count))
                ok = fail("registration", "probe " + std::to_string(p) + " lists more variables than the shape");
        }
        return ok;
    }

    bool
    NativeTest::probes_separate(IntPropLevel a, IntPropLevel b) const {
        const ReifyMode mode = modes().front();
        for (const Probe& probe : _propagation.probes) {
            NativeSpace first(shape(), _native, {a, mode});
            NativeSpace second(shape(), _native, {b, mode});
            if (!(probe_domains(first, first.variables(), probe, shape()) ==
                  probe_domains(second, second.variables(), probe, shape())))
                return true;
        }
        return false;
    }

    bool
    NativeTest::probes_are_valid() const {
        if (!probes_fit())
            return false;
        bool ok = true;
        const std::vector<IntPropLevel>& levels = _propagation.distinguished;
        for (std::size_t i = 0; i < levels.size(); i++)
            for (std::size_t j = i + 1; j < levels.size(); j++)
                if (!probes_separate(levels[i], levels[j]))
                    ok = fail("registration", "the probes do not separate " + ipl_name(levels[i]) + " from " +
                                                  ipl_name(levels[j]) + " natively");
        return ok;
    }

    PredicateTest::PredicateTest(const std::string& name, std::string signature, Shape shape, ModelPost post,
                                 Predicate predicate, std::vector<IntPropLevel> levels)
        : Test(name, std::move(signature), shape, std::move(post), std::move(levels)),
          _predicate([predicate = std::move(predicate)](const Assignment& a) {
              return predicate(a) ? Truth::True : Truth::False;
          }) {}

#ifdef GECODE_HAS_FLOAT_VARS
    PredicateTest::PredicateTest(const std::string& name, std::string signature, Shape shape, ModelPost post,
                                 BoxPredicate predicate, std::vector<IntPropLevel> levels)
        : Test(name, std::move(signature), shape, std::move(post), std::move(levels)),
          _predicate([predicate = std::move(predicate)](const Assignment& a) {
              switch (predicate(a)) {
              case ::Test::Float::MT_FALSE:
                  return Truth::False;
              case ::Test::Float::MT_TRUE:
                  return Truth::True;
              case ::Test::Float::MT_MAYBE:
                  return Truth::Undecided;
              }
              throw std::logic_error("unknown float truth value");
          }) {}
#endif

    Reference
    PredicateTest::expected_solutions(const Posting& posting) const {
        const std::vector<int> controls = is_reified(shape()) ? std::vector<int>{0, 1} : std::vector<int>{0};
        Reference reference;
        for (Assignment& a : all_assignments(shape(), _rand)) {
            const Truth truth = _predicate(a);
            for (int control : controls) {
                a.control = control;
                const bool holds = truth == Truth::True;
                if (truth == Truth::Undecided)
                    reference.undecided.push_back(a);
                else if (is_reified(shape()) ? reified_holds(posting.mode, holds, control != 0) : holds)
                    reference.solutions.push_back(a);
            }
        }
        sort_distinct(reference.solutions);
        sort_distinct(reference.undecided);
        return reference;
    }

} // namespace Test::Model::Semantic

// STATISTICS: test-model
