/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment:
 *     http://www.gecode.dev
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
 *
 */

#include <gecode/flatzinc/model-route-internal.hh>
#include <gecode/int/idx-view.hh>
#ifdef GECODE_HAS_SET_VARS
#include <gecode/set/element.hh>
#endif
#include <memory>

#ifdef GECODE_HAS_FLOAT_VARS
namespace Gecode::Int {

    /// VarArg type for float views, so that IdxViewArray accepts them
    template <>
    class ViewToVarArg<Gecode::Float::FloatView> {
    public:
        using argtype = Gecode::FloatVarArgs;
    };

} // namespace Gecode::Int
#endif

namespace Gecode::FlatZinc {

    using namespace ModelRouteDetail;

    struct ModelRouteSpace::RestartState {
        std::size_t sol_int = 0, sol_bool = 0;
        std::vector<std::pair<int, int>> uniform_int;
        bool has_status = false;
        std::vector<int> last_int;
        std::vector<bool> last_bool;
#ifdef GECODE_HAS_SET_VARS
        std::size_t sol_set = 0;
        std::vector<IntSet> last_set;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        std::size_t sol_float = 0;
        std::vector<std::pair<FloatVal, FloatVal>> uniform_float;
        std::vector<FloatVal> last_float;
#endif
        bool complete = false;
    };

    namespace {

        template <class View>
        struct RestartValue;
        template <>
        struct RestartValue<Int::IntView> {
            using Type = int;
            static Type
            get(Int::IntView x) {
                return x.assigned() ? x.val() : x.min();
            }
        };
        template <>
        struct RestartValue<Int::BoolView> {
            using Type = bool;
            static Type
            get(Int::BoolView x) {
                return x.assigned() ? x.val() : x.min();
            }
        };
#ifdef GECODE_HAS_SET_VARS
        template <>
        struct RestartValue<Set::SetView> {
            using Type = IntSet;
            static Type
            get(Set::SetView x) {
                Set::GlbRanges<Set::SetView> ranges(x);
                return IntSet(ranges);
            }
        };
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        template <>
        struct RestartValue<Float::FloatView> {
            using Type = FloatVal;
            static Type
            get(Float::FloatView x) {
                return x.assigned() ? x.val() : x.min();
            }
        };
#endif

        template <class View>
        class ModelRestartLast : public Propagator {
            Int::IdxViewArray<View> x;
            std::shared_ptr<ModelRouteSpace::RestartState> state;
            using Value = RestartValue<View>::Type;
            std::vector<Value>& values();
            void
            record() {
                int n = x.size();
                for (int i = n; i--;)
                    if (x[i].view.assigned()) {
                        values()[x[i].idx] = RestartValue<View>::get(x[i].view);
                        x[i] = x[--n];
                    }
                x.size(n);
            }
            ModelRestartLast(Space& home, ModelRestartLast& other) : Propagator(home, other), state(other.state) {
                x.update(home, other.x);
            }
            template <class Args>
            ModelRestartLast(Space& home, const Args& args, std::shared_ptr<ModelRouteSpace::RestartState> state0)
                : Propagator(home), x(home, args), state(std::move(state0)) {
                home.notice(*this, AP_DISPOSE, false);
                values().resize(static_cast<std::size_t>(x.size()));
                for (int i = 0; i < x.size(); i++)
                    values()[x[i].idx] = RestartValue<View>::get(x[i].view);
                record();
                x.subscribe(home, *this, PC_GEN_ASSIGNED);
            }

        public:
            Actor*
            copy(Space& home) override {
                return new (home) ModelRestartLast(home, *this);
            }
            void
            reschedule(Space& home) override {
                x.reschedule(home, *this, PC_GEN_ASSIGNED);
            }
            PropCost
            cost(const Space&, const ModEventDelta&) const override {
                return PropCost::record();
            }
            ExecStatus
            propagate(Space& home, const ModEventDelta&) override {
                record();
                return x.size() == 0 ? home.ES_SUBSUMED(*this) : ES_FIX;
            }
            size_t
            dispose(Space& home) override {
                home.ignore(*this, AP_DISPOSE, false);
                x.cancel(home, *this, PC_GEN_ASSIGNED);
                state.~shared_ptr<ModelRouteSpace::RestartState>();
                (void)Propagator::dispose(home);
                return sizeof(*this);
            }
            template <class Args>
            static void
            post(Space& home, const Args& args, std::shared_ptr<ModelRouteSpace::RestartState> state) {
                if (args.size())
                    (void)new (home) ModelRestartLast(home, args, std::move(state));
            }
        };
        template <>
        std::vector<int>&
        ModelRestartLast<Int::IntView>::values() {
            return state->last_int;
        }
        template <>
        std::vector<bool>&
        ModelRestartLast<Int::BoolView>::values() {
            return state->last_bool;
        }
#ifdef GECODE_HAS_SET_VARS
        template <>
        std::vector<IntSet>&
        ModelRestartLast<Set::SetView>::values() {
            return state->last_set;
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        template <>
        std::vector<FloatVal>&
        ModelRestartLast<Float::FloatView>::values() {
            return state->last_float;
        }
#endif

        class ModelRestartComplete : public UnaryPropagator<Int::BoolView, Int::PC_BOOL_VAL> {
            std::shared_ptr<ModelRouteSpace::RestartState> state;
            ModelRestartComplete(Space& home, ModelRestartComplete& other)
                : UnaryPropagator<Int::BoolView, Int::PC_BOOL_VAL>(home, other), state(other.state) {}
            ModelRestartComplete(Space& home, Int::BoolView x, std::shared_ptr<ModelRouteSpace::RestartState> state0)
                : UnaryPropagator<Int::BoolView, Int::PC_BOOL_VAL>(home, x), state(std::move(state0)) {
                home.notice(*this, AP_DISPOSE, false);
            }

        public:
            Actor*
            copy(Space& home) override {
                return new (home) ModelRestartComplete(home, *this);
            }
            PropCost
            cost(const Space&, const ModEventDelta&) const override {
                return PropCost::record();
            }
            ExecStatus
            propagate(Space& home, const ModEventDelta&) override {
                state->complete = x0.val();
                return home.ES_SUBSUMED(*this);
            }
            size_t
            dispose(Space& home) override {
                home.ignore(*this, AP_DISPOSE, false);
                state.~shared_ptr<ModelRouteSpace::RestartState>();
                (void)UnaryPropagator<Int::BoolView, Int::PC_BOOL_VAL>::dispose(home);
                return sizeof(*this);
            }
            static void
            post(Space& home, BoolVar x, std::shared_ptr<ModelRouteSpace::RestartState> state) {
                if (x.assigned())
                    state->complete = x.val();
                else
                    (void)new (home) ModelRestartComplete(home, x, std::move(state));
            }
        };

        void
        restart_equal(Space& home, IntVar x, int value) {
            rel(home, x, IRT_EQ, value);
        }
        void
        restart_equal(Space& home, BoolVar x, bool value) {
            rel(home, x, IRT_EQ, value);
        }
#ifdef GECODE_HAS_SET_VARS
        void
        restart_equal(Space& home, SetVar x, const IntSet& value) {
            dom(home, x, SRT_EQ, value);
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        void
        restart_equal(Space& home, FloatVar x, FloatVal value) {
            rel(home, x, FRT_EQ, value);
        }
#endif

        /// Fix the second half of the \a sol solution pairs at the front of
        /// \a vars to the values of the first half in \a last (or in \a vars
        /// without a last solution), then the last-value targets after them
        /// to \a values; returns the next position
        template <class View, class Array, class Value>
        int
        fix_restart(Space& home, const Array& vars, const Array* last, int sol, const std::vector<Value>& values) {
            for (int i = 0; i < sol; i++)
                restart_equal(home, vars[sol + i], RestartValue<View>::get(View(last ? (*last)[i] : vars[i])));
            int base = 2 * sol;
            for (const auto& value : values)
                restart_equal(home, vars[base++], value);
            return base;
        }

        /// Keep only the first \a n variables of \a vars
        template <class Array>
        void
        keep_first(Space& home, Array& vars, int n) {
            Array keep(home, n);
            for (int i = 0; i < n; i++)
                keep[i] = vars[i];
            vars = keep;
        }

    } // namespace

    template <class View, class Array, class Ref>
    int
    ModelRouteSpace::pack_restart(Array& packed, const std::vector<std::pair<Ref, Ref>>& sol,
                                  const std::vector<std::pair<Ref, Ref>>& last) {
        int base = 0;
        for (const auto& pair : sol)
            packed[base++] = var(pair.first);
        for (const auto& pair : sol)
            packed[base++] = var(pair.second);
        for (const auto& pair : last)
            packed[base++] = var(pair.second);
        typename Int::ViewToVarArg<View>::argtype last_vars(static_cast<int>(last.size()));
        for (std::size_t i = 0; i < last.size(); i++)
            last_vars[static_cast<int>(i)] = var(last[i].first);
        ModelRestartLast<View>::post(*this, last_vars, restart_state);
        return base;
    }

    ModelRouteSpace::ModelRouteSpace(const CompiledModel& model, int lns_percent0, const Rnd& random0,
                                     const std::vector<IntRef>& variables, const std::vector<int>& initial,
                                     const ModelRouteRestart& restart)
        : ModelDriverDetail::Space(model, ModelLowering::Deferred), lns_percent(lns_percent0), random(random0),
          lns_variables(*this, static_cast<int>(variables.size())), lns_initial(static_cast<int>(initial.size())),
          restart_state(new RestartState),
          restart_ints(*this, static_cast<int>(restart.sol_int.size() * 2 + restart.last_int.size() +
                                               restart.uniform_int.size() + restart.has_status)),
          restart_bools(*this, static_cast<int>(restart.sol_bool.size() * 2 + restart.last_bool.size()))
#ifdef GECODE_HAS_SET_VARS
          ,
          restart_sets(*this, static_cast<int>(restart.sol_set.size() * 2 + restart.last_set.size()))
#endif
#ifdef GECODE_HAS_FLOAT_VARS
          ,
          restart_floats(*this, static_cast<int>(restart.sol_float.size() * 2 + restart.last_float.size() +
                                                 restart.uniform_float.size()))
#endif
    {
        _black_box_context.init();
        lower(model);
        restart_state->sol_int = restart.sol_int.size();
        restart_state->sol_bool = restart.sol_bool.size();
        restart_state->has_status = restart.has_status;
        for (const auto& item : restart.uniform_int)
            restart_state->uniform_int.push_back(item.first);
#ifdef GECODE_HAS_SET_VARS
        restart_state->sol_set = restart.sol_set.size();
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        restart_state->sol_float = restart.sol_float.size();
        for (const auto& item : restart.uniform_float)
            restart_state->uniform_float.push_back(item.first);
#endif
        for (std::size_t i = 0; i < variables.size(); i++)
            lns_variables[static_cast<int>(i)] = var(variables[i]);
        for (std::size_t i = 0; i < initial.size(); i++)
            lns_initial[static_cast<int>(i)] = initial[i];
        int base = pack_restart<Int::IntView>(restart_ints, restart.sol_int, restart.last_int);
        for (const auto& item : restart.uniform_int)
            restart_ints[base++] = var(item.second);
        if (restart.has_status)
            restart_ints[base++] = var(restart.status);
        (void)pack_restart<Int::BoolView>(restart_bools, restart.sol_bool, restart.last_bool);
        if (restart.has_complete)
            ModelRestartComplete::post(*this, var(restart.complete), restart_state);
#ifdef GECODE_HAS_SET_VARS
        (void)pack_restart<Set::SetView>(restart_sets, restart.sol_set, restart.last_set);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        base = pack_restart<Float::FloatView>(restart_floats, restart.sol_float, restart.last_float);
        for (const auto& item : restart.uniform_float)
            restart_floats[base++] = var(item.second);
#endif
        finish_output_retention();
    }

    ModelRouteSpace::ModelRouteSpace(ModelRouteSpace& other)
        : ModelDriverDetail::Space(other), _black_box_context(other._black_box_context), lns_percent(other.lns_percent),
          random(other.random), lns_initial(other.lns_initial), restart_state(other.restart_state) {
        lns_variables.update(*this, other.lns_variables);
        restart_ints.update(*this, other.restart_ints);
        restart_bools.update(*this, other.restart_bools);
#ifdef GECODE_HAS_SET_VARS
        restart_sets.update(*this, other.restart_sets);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        restart_floats.update(*this, other.restart_floats);
#endif
    }

    Gecode::Space*
    ModelRouteSpace::copy() {
        return new ModelRouteSpace(*this);
    }

    void
    ModelRouteSpace::spoke(SpokeContext& sc) {
        // Each spoke draws from its own stream, derived from its episode or asset
        random = random.split(sc);
        if (sc.engine() != MetaEngine::Restart)
            return;
        // Exhausting the failed spoke of full coverage proves completeness
        if (restart_state->complete) {
            fail();
            return;
        }
        bool handled = false;
        const ModelRouteSpace* last = down_cast<const ModelRouteSpace*>(sc.last());
        if (restart_ints.size()) {
            const int n = static_cast<int>(restart_state->sol_int);
            int base = fix_restart<Int::IntView>(*this, restart_ints, last ? &last->restart_ints : nullptr, n,
                                                 restart_state->last_int);
            for (const auto& range : restart_state->uniform_int) {
                const unsigned long long width =
                    static_cast<unsigned long long>(static_cast<long long>(range.second) - range.first) + 1ULL;
                const int value =
                    static_cast<int>(static_cast<long long>(range.first) + static_cast<long long>(random(width)));
                rel(*this, restart_ints[base++], IRT_EQ, value);
            }
            if (restart_state->has_status) {
                int status = 2;
                if (sc.event() == MetaEvent::Start)
                    status = 1;
                else if (sc.event() == MetaEvent::Solution)
                    status = 4;
                else if (sc.event() == MetaEvent::Exhausted)
                    status = 3;
                rel(*this, restart_ints[base++], IRT_EQ, status);
            }
            keep_first(*this, restart_ints, n);
            handled = true;
        }
        if (restart_bools.size()) {
            const int n = static_cast<int>(restart_state->sol_bool);
            (void)fix_restart<Int::BoolView>(*this, restart_bools, last ? &last->restart_bools : nullptr, n,
                                             restart_state->last_bool);
            keep_first(*this, restart_bools, n);
            handled = true;
        }
#ifdef GECODE_HAS_SET_VARS
        if (restart_sets.size()) {
            const int n = static_cast<int>(restart_state->sol_set);
            (void)fix_restart<Set::SetView>(*this, restart_sets, last ? &last->restart_sets : nullptr, n,
                                            restart_state->last_set);
            keep_first(*this, restart_sets, n);
            handled = true;
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        if (restart_floats.size()) {
            const int n = static_cast<int>(restart_state->sol_float);
            int base = fix_restart<Float::FloatView>(*this, restart_floats, last ? &last->restart_floats : nullptr, n,
                                                     restart_state->last_float);
            for (const auto& range : restart_state->uniform_float) {
                const FloatVal value = (static_cast<FloatVal>(random(INT_MAX)) / static_cast<FloatVal>(INT_MAX - 1)) *
                                           (range.second - range.first) +
                                       range.first;
                rel(*this, restart_floats[base++], FRT_EQ, value);
            }
            keep_first(*this, restart_floats, n);
            handled = true;
        }
#endif
        // The on_restart constraints and LNS can restrict the spoke in any way
        if (handled) {
            sc.coverage(SpokeCoverage::Partial);
            return;
        }
        if ((sc.episode() == 0) || (lns_percent <= 0))
            return;
        if ((last == nullptr) && (lns_initial.size() == 0))
            return;
        // Descending order keeps the relaxed variables stable for a seed
        for (int i = lns_variables.size(); i--;)
            if (random(99U) <= static_cast<unsigned int>(lns_percent)) {
                // A variable the incumbent leaves unassigned stays relaxed
                if (last == nullptr)
                    rel(*this, lns_variables[i], IRT_EQ, lns_initial[i]);
                else if (last->lns_variables[i].assigned())
                    rel(*this, lns_variables[i], IRT_EQ, last->lns_variables[i].val());
            }
        sc.coverage(SpokeCoverage::Partial);
    }

    void
    ModelRouteSpace::print(std::ostream& out) const {
        render(out);
    }

    void
    ModelRouteSpace::compare(const Gecode::Space& other, std::ostream& out) const {
        out << "first:\n";
        render(out);
        out << "\nsecond:\n";
        down_cast<const ModelRouteSpace&>(other).render(out);
    }

    std::unique_ptr<ModelRouteSpace>
    ModelRoute::root() const {
        try {
            return std::make_unique<ModelRouteSpace>(compiled, lns_percent, restart_random, lns_variables, lns_initial,
                                                     restart);
        } catch (const Gecode::Exception& error) {
            throw FlatZinc::Error("Model FlatZinc instantiation", model_message(error.what()));
        }
    }

} // namespace Gecode::FlatZinc

// STATISTICS: flatzinc-any
