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
 * Trace declarations: the trace of a model root against native tracing,
 * printing, liveness and rejections.
 */

#include <gecode/model.hh>
#include <gecode/model/records/custom.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <memory>
#include <sstream>
#include <string>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::Inspector;

    /// All variable trace events.
    constexpr int variable_events = TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE;
    /// All general trace events.
    constexpr int general_events = TE_PROPAGATE | TE_COMMIT | TE_POST;

    /// A native space with one variable array of each family.
    class NativeSpace : public Space {
    public:
        IntVarArray x;
        BoolVarArray b;
#ifdef GECODE_HAS_FLOAT_VARS
        FloatVarArray f;
#endif
#ifdef GECODE_HAS_SET_VARS
        SetVarArray s;
#endif
        NativeSpace() = default;
        NativeSpace(NativeSpace& other) : Space(other) {
            x.update(*this, other.x);
            b.update(*this, other.b);
#ifdef GECODE_HAS_FLOAT_VARS
            f.update(*this, other.f);
#endif
#ifdef GECODE_HAS_SET_VARS
            s.update(*this, other.s);
#endif
        }
        Space*
        copy() override {
            return new NativeSpace(*this);
        }
    };

    /// Explore the whole search tree of \a root, which the search adopts.
    template <class Root>
    void
    explore(std::unique_ptr<Root> root) {
        Search::Options options;
        options.clone = false;
        DFS<Root> search(root.release(), options);
        while (std::unique_ptr<Space> solution{search.next()})
            ;
    }

    /// Return the trace of exploring the root of \a model at \a level.
    std::string
    model_trace(const Gecode::Model& model, ModelCompileLevel level, const std::ostringstream& out) {
        explore(model.compile(level).root());
        return out.str();
    }

    /// Whether \a model and \a native write the same nonempty trace.
    bool
    same_trace(const std::string& model, const std::string& native) {
        if (!native.empty() && model == native)
            return true;
        olog << "model trace:\n" << model << "native trace:\n" << native;
        return false;
    }

    /// Integer, Boolean and general traces against native tracing.
    class IntTraces : public Test::Base {
    public:
        IntTraces() : Test::Base("Model::Trace::Int") {}
        bool
        run() override {
            std::ostringstream native_out;
            StdIntTracer native_ints(native_out);
            StdBoolTracer native_bools(native_out);
            StdTracer native_general(native_out);
            auto native = std::make_unique<NativeSpace>();
            native->x = IntVarArray(*native, 3, 0, 2);
            native->b = BoolVarArray(*native, 2, 0, 1);
            trace(*native, native->x, variable_events, native_ints);
            trace(*native, native->b, variable_events, native_bools);
            trace(*native, general_events, native_general);
            distinct(*native, native->x);
            linear(*native, native->b, IRT_EQ, 1);
            branch(*native, native->x, INT_VAR_NONE(), INT_VAL_MIN());
            branch(*native, native->b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            explore(std::move(native));

            std::ostringstream model_out;
            StdIntTracer ints(model_out);
            StdBoolTracer bools(model_out);
            StdTracer general(model_out);
            Gecode::Model model;
            const auto x = model.int_vars(3, 0, 2);
            const auto b = model.bool_vars(2);
            trace(model, x, variable_events, ints);
            trace(model, b, variable_events, bools);
            trace(model, general_events, general);
            distinct(model, x);
            linear(model, b, IRT_EQ, 1);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            return same_trace(model_trace(model, ModelCompileLevel::Direct, model_out), native_out.str());
        }
    } int_traces;

#ifdef GECODE_HAS_FLOAT_VARS
    /// Float traces against native tracing.
    class FloatTraces : public Test::Base {
    public:
        FloatTraces() : Test::Base("Model::Trace::Float") {}
        bool
        run() override {
            std::ostringstream native_out;
            StdFloatTracer native_tracer(native_out);
            auto native = std::make_unique<NativeSpace>();
            native->f = FloatVarArray(*native, 2, 0, 1);
            trace(*native, native->f, variable_events, native_tracer);
            rel(*native, native->f[0], FRT_GQ, native->f[1]);
            rel(*native, native->f[0], FRT_LQ, 0.5);
            (void)native->status();

            std::ostringstream model_out;
            StdFloatTracer tracer(model_out);
            Gecode::Model model;
            const auto f = model.float_vars(2, 0, 1);
            trace(model, f, variable_events, tracer);
            rel(model, f[0], FRT_GQ, f[1]);
            rel(model, f[0], FRT_LQ, 0.5);
            (void)model.compile(ModelCompileLevel::Direct).root()->status();
            return same_trace(model_out.str(), native_out.str());
        }
    } float_traces;
#endif

#ifdef GECODE_HAS_SET_VARS
    /// Set traces against native tracing.
    class SetTraces : public Test::Base {
    public:
        SetTraces() : Test::Base("Model::Trace::Set") {}
        bool
        run() override {
            std::ostringstream native_out;
            StdSetTracer native_tracer(native_out);
            auto native = std::make_unique<NativeSpace>();
            native->s = SetVarArray(*native, 2, IntSet::empty, IntSet(1, 2));
            trace(*native, native->s, variable_events, native_tracer);
            rel(*native, native->s[0], SRT_SUB, native->s[1]);
            branch(*native, native->s, SET_VAR_NONE(), SET_VAL_MIN_INC());
            explore(std::move(native));

            std::ostringstream model_out;
            StdSetTracer tracer(model_out);
            Gecode::Model model;
            const auto s = model.set_vars(2, IntSet::empty, IntSet(1, 2));
            trace(model, s, variable_events, tracer);
            rel(model, s[0], SRT_SUB, s[1]);
            branch(model, s, SET_VAR_NONE(), SET_VAL_MIN_INC());
            return same_trace(model_trace(model, ModelCompileLevel::Direct, model_out), native_out.str());
        }
    } set_traces;
#endif

    /// Return the text that print() writes for \a model compiled at \a level.
    std::string
    printed(const Gecode::Model& model, ModelCompileLevel level) {
        std::ostringstream out;
        print(out, model.compile(level));
        return out.str();
    }

    /**
     * Traced auxiliaries stay live and apart: Basic neither removes nor
     * merges them, and every level keeps the declaration in place.
     */
    class TracedVariables : public Test::Base {
    public:
        TracedVariables() : Test::Base("Model::Trace::Variables") {}
        bool
        run() override {
            Gecode::Model model;
            const auto x = model.int_auxs(2, 0, 3);
            const IntAux unconstrained = model.int_aux(0, 3);
            rel(model, x[0] == x[1]);
            trace(model, {x[0], x[1], unconstrained}, TE_INIT);
            trace(model, TE_POST);
            for (ModelCompileLevel level :
                 {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Full}) {
                const std::string text = printed(model, level);
                if (!text.contains("trace.int [i0 i1 i2] events=1") || !text.contains("trace.general events=128")) {
                    olog << text;
                    return false;
                }
            }
            return true;
        }
    } traced_variables;

    /// Float and set traces print their kind and variables.
    class PrintedTraces : public Test::Base {
    public:
        PrintedTraces() : Test::Base("Model::Trace::Print") {}
        bool
        run() override {
            Gecode::Model model;
#ifdef GECODE_HAS_FLOAT_VARS
            trace(model, model.float_vars(2, 0, 1), TE_FIX);
#endif
#ifdef GECODE_HAS_SET_VARS
            trace(model, model.set_vars(1, IntSet::empty, IntSet(1, 2)), TE_DONE);
#endif
            const std::string text = printed(model, ModelCompileLevel::Direct);
            bool ok = true;
#ifdef GECODE_HAS_FLOAT_VARS
            ok &= text.contains("trace.float [f0 f1] events=4");
#endif
#ifdef GECODE_HAS_SET_VARS
            ok &= text.contains("trace.set [s0] events=16");
#endif
            if (!ok)
                olog << text;
            return ok;
        }
    } printed_traces;

    /// Whether \a post throws \a Exception and leaves \a model unchanged.
    template <class Exception, class Post>
    bool
    rejects(const Gecode::Model& model, const char* name, Post post) {
        const auto revision = Inspector::revision(model);
        const auto operations = model.operation_count();
        try {
            post();
        } catch (const Exception&) {
            if (Inspector::revision(model) == revision && model.operation_count() == operations)
                return true;
            olog << name << " changes the model before it throws\n";
            return false;
        }
        olog << name << " is accepted\n";
        return false;
    }

    /// Invalid declarations throw, and declarations that trace nothing
    /// record nothing.
    class TraceRejections : public Test::Base {
    public:
        TraceRejections() : Test::Base("Model::Trace::Rejections") {}
        bool
        run() override {
            Gecode::Model model;
            const IntRef x = model.int_var(0, 3);
            const BoolRef b = model.bool_var();
            Gecode::Model other;
            const IntRef foreign = other.int_var(0, 3);
            trace(model, TE_COMMIT);
            const bool rejected =
                rejects<ModelInvalidArgument>(model, "composition", [&] { trace(model, {x + 1}); }) &&
                rejects<ModelInvalidHandle>(model, "foreign variable", [&] { trace(model, {foreign}); });
            if (!rejected)
                return false;
            const auto revision = Inspector::revision(model);
            const auto operations = model.operation_count();
            trace(model, Gecode::Model::IntExprArgs{});
            trace(model, {b}, general_events);
            Gecode::Model untraced;
            trace(untraced, variable_events);
            trace(untraced, TE_PROPAGATE);
            return Inspector::revision(model) == revision && model.operation_count() == operations &&
                   untraced.operation_count() == 1;
        }
    } trace_rejections;

    /// A second general trace throws when a root posts it, as natively, but
    /// not in a root that failed before posting the first one.
    class TraceDuplicateGeneral : public Test::Base {
    public:
        TraceDuplicateGeneral() : Test::Base("Model::Trace::DuplicateGeneral") {}
        bool
        run() override {
            Gecode::Model traced;
            const IntRef x = traced.int_var(0, 3);
            rel(traced, x, IRT_GQ, 1);
            trace(traced, TE_COMMIT);
            trace(traced, TE_POST);
            bool thrown = false;
            try {
                (void)traced.compile(ModelCompileLevel::Direct).root();
            } catch (const MoreThanOneTracer&) {
                thrown = true;
            }
            if (!thrown) {
                olog << "second general trace did not throw at root creation\n";
                return false;
            }
            Gecode::Model failed;
            const IntRef y = failed.int_var(0, 3);
            rel(failed, y, IRT_LT, 0);
            trace(failed, TE_COMMIT);
            trace(failed, TE_POST);
            return failed.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED;
        }
    } trace_duplicate_general;

    /// A trace is a rewrite barrier: a constraint repeated after a TE_POST
    /// trace is posted again at every level, as natively.
    class TraceRewriteBarrier : public Test::Base {
    public:
        TraceRewriteBarrier() : Test::Base("Model::Trace::RewriteBarrier") {}
        bool
        run() override {
            std::ostringstream native_out;
            StdTracer native_tracer(native_out);
            auto native = std::make_unique<NativeSpace>();
            native->x = IntVarArray(*native, 3, 0, 2);
            distinct(*native, native->x);
            trace(*native, TE_POST, native_tracer);
            distinct(*native, native->x);
            explore(std::move(native));
            for (ModelCompileLevel level :
                 {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Full}) {
                Gecode::Model model;
                const auto x = model.int_vars(3, 0, 2);
                std::ostringstream model_out;
                StdTracer tracer(model_out);
                distinct(model, x);
                trace(model, TE_POST, tracer);
                distinct(model, x);
                if (!same_trace(model_trace(model, level, model_out), native_out.str()))
                    return false;
            }
            return true;
        }
    } trace_rewrite_barrier;

    /// Whether \a context reads a trace of two Boolean variables and a
    /// general trace, as TracePassView declares them.
    bool
    reads_traces(const ModelPassContext& context) {
        const auto traces = ModelCustom::trace_records(context);
        if (traces.size() != 2)
            return false;
        const ModelTraceRecord variables = traces[0].record;
        const ModelTraceRecord general = traces[1].record;
        std::size_t booleans = 0;
        context.for_each_operand(traces[0].operation, [&booleans](ModelVariableType type, std::uint32_t) {
            booleans += type == ModelVariableType::Boolean ? 1 : 0;
        });
        return !variables.general() && variables.size() == 2 && variables.events() == TE_INIT && booleans == 2 &&
               general.general() && general.size() == 0 && general.events() == TE_POST;
    }

    /// A pass reads trace declarations through ModelCustom.
    class TracePassView : public Test::Base {
    public:
        TracePassView() : Test::Base("Model::Trace::PassView") {}
        bool
        run() override {
            Gecode::Model model;
            const auto b = model.bool_vars(2);
            trace(model, b, TE_INIT);
            trace(model, TE_POST);
            bool seen = false;
            ModelCompileOptions options(ModelCompileLevel::Direct);
            model_add_pass(options, "test/trace-view", ModelPassPlacement::before("graph-legalization"),
                           [&seen](ModelPassContext& context) { seen = reads_traces(context); });
            (void)model.compile(options);
            return seen;
        }
    } trace_pass_view;

}} // namespace Test::Model

// STATISTICS: test-model
