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

#include <gecode/kernel.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"

#include <memory>
#include <vector>

/// Tests for non-failing propagator execution, see Gecode::non_failing
namespace Test::Kernel::NonFailing { namespace {

    using namespace Gecode;

    /// Sequence of actor tags
    using Tags = std::vector<int>;

    /// Events recorded by the actors of one test, shared by all clones
    class Log {
    public:
        /// Tags of actor executions, in order
        Tags ran;
        /// Tags of actor disposals, in order
        Tags disposed;
        /// Number of failure notifications to advisors
        int failure_advice = 0;
        /// Number of updates seen by counting advisors
        int advice = 0;
        /// Whether nested posting in an advisor restored the trace context
        bool context_restored = false;
    };

    /// What a probe does when it runs
    enum class Action {
        Fix,             ///< Report a fixpoint and stay
        Assign,          ///< Assign 1 and become subsumed
        Wait,            ///< Stay until the view is assigned, then become subsumed
        Fail,            ///< Assign 1, then fail by a direct update
        Rewrite,         ///< Rewrite to a failing replacement with the negated tag
        FailThenRewrite, ///< Fail the space, then rewrite
    };

    /// When a probe first runs
    enum class Wake { Now, OnChange };

    /// Propagator on a 0/1 view that logs its executions and disposal
    class Probe : public Propagator {
    protected:
        Int::IntView x;
        Log* log;
        int tag;
        Action action;

        Probe(Home home, Int::IntView x0, Log& log0, int tag0, Action action0, Wake wake)
            : Propagator(home), x(x0), log(&log0), tag(tag0), action(action0) {
            x.subscribe(home, *this, Int::PC_INT_BND, wake == Wake::Now);
        }
        Probe(Space& home, Probe& p) : Propagator(home, p), log(p.log), tag(p.tag), action(p.action) {
            x.update(home, p.x);
        }
        /// Post a failing replacement, then report failure
        static ExecStatus
        replace(Home home, Int::IntView x, Log& log, int tag) {
            (void)new (home) Probe(home, x, log, tag, Action::Fail, Wake::Now);
            return ES_FAILED;
        }

    public:
        static Probe*
        post(Home home, IntVar x, Log& log, int tag, Action action, Wake wake = Wake::Now) {
            return new (home) Probe(home, Int::IntView(x), log, tag, action, wake);
        }
        Actor*
        copy(Space& home) override {
            return new (home) Probe(home, *this);
        }
        PropCost
        cost(const Space&, const ModEventDelta&) const override {
            return PropCost::unary(PropCost::LO);
        }
        void
        reschedule(Space& home) override {
            x.reschedule(home, *this, Int::PC_INT_BND);
        }
        ExecStatus
        propagate(Space& home, const ModEventDelta&) override {
            log->ran.push_back(tag);
            switch (action) {
            case Action::Fix:
                return ES_FIX;
            case Action::Assign:
                GECODE_ME_CHECK(x.eq(home, 1));
                return home.ES_SUBSUMED(*this);
            case Action::Wait:
                return x.assigned() ? home.ES_SUBSUMED(*this) : ES_FIX;
            case Action::FailThenRewrite:
                home.fail();
                [[fallthrough]];
            case Action::Rewrite:
                GECODE_REWRITE(*this, replace(home(*this), x, *log, -tag));
            case Action::Fail:
                break;
            }
            GECODE_ME_CHECK(x.eq(home, 1));
            GECODE_ME_CHECK(x.eq(home, 0));
            return ES_FAILED;
        }
        size_t
        dispose(Space& home) override {
            log->disposed.push_back(tag);
            x.cancel(home, *this, Int::PC_INT_BND);
            (void)Propagator::dispose(home);
            return sizeof(*this);
        }
    };

    /// Advisor of an advisor probe
    class ProbeAdvisor : public Advisor {
    public:
        ProbeAdvisor(Space& home, Propagator& p, Council<ProbeAdvisor>& c) : Advisor(home, p, c) {}
        ProbeAdvisor(Space& home, ProbeAdvisor& a) : Advisor(home, a) {}
    };

    /// How an advisor probe behaves
    enum class Kind {
        Dormant,  ///< Fail in the advisor unless disabled, then fail when run
        Self,     ///< Run at once and assign 1, which its own advisor rejects
        Terminal, ///< Run at once and fail by a direct update, advised on failure
        Observe,  ///< Post nested in the advisor and record the trace context
        Count,    ///< Count the updates its advisor sees
        Leave,    ///< Count the first update its advisor sees, then dispose the advisor
    };

    /// Propagator with one advisor on a 0/1 view, logged with tag 0
    class AdvisorProbe : public Propagator {
    protected:
        Int::IntView x;
        Council<ProbeAdvisor> council;
        Log* log;
        Kind kind;
        bool pending = false;

        AdvisorProbe(Home home, Int::IntView x0, Log& log0, Kind kind0)
            : Propagator(home), x(x0), council(home), log(&log0), kind(kind0) {
            x.subscribe(home, *new (home) ProbeAdvisor(home, *this, council), kind == Kind::Terminal);
        }
        AdvisorProbe(Space& home, AdvisorProbe& p) : Propagator(home, p), log(p.log), kind(p.kind), pending(p.pending) {
            x.update(home, p.x);
            council.update(home, p.council);
        }

    public:
        static void
        post(Home home, IntVar x, Log& log, Kind kind) {
            AdvisorProbe* p = new (home) AdvisorProbe(home, Int::IntView(x), log, kind);
            if ((kind == Kind::Self) || (kind == Kind::Terminal))
                Int::IntView::schedule(home, *p, Int::ME_INT_BND);
        }
        Actor*
        copy(Space& home) override {
            return new (home) AdvisorProbe(home, *this);
        }
        PropCost
        cost(const Space&, const ModEventDelta&) const override {
            return PropCost::unary(PropCost::LO);
        }
        void
        reschedule(Space& home) override {
            Int::IntView::schedule(home, *this, Int::ME_INT_BND);
        }
        ExecStatus
        advise(Space& home, Advisor& a, const Delta&) override {
            if (kind == Kind::Observe) {
                {
                    PostInfo outer(home);
                    {
                        PostInfo nested(home);
                    }
                    log->context_restored = (a(home).what() == ViewTraceInfo::POST);
                }
                log->context_restored = log->context_restored && (a(home).what() == ViewTraceInfo::PROPAGATOR);
                return ES_FIX;
            }
            if (kind == Kind::Count) {
                ++log->advice;
                return ES_FIX;
            }
            if (kind == Kind::Leave) {
                ++log->advice;
                return home.ES_FIX_DISPOSE(council, down_cast<ProbeAdvisor&>(a));
            }
            if (!disabled())
                return ES_FAILED;
            pending = true;
            return ES_FIX;
        }
        void
        advise(Space&, Advisor&) override {
            ++log->failure_advice;
        }
        ExecStatus
        propagate(Space& home, const ModEventDelta&) override {
            log->ran.push_back(0);
            if (pending)
                return ES_FAILED;
            if (kind == Kind::Self)
                GECODE_ME_CHECK(x.eq(home, 1));
            else if (kind == Kind::Terminal)
                GECODE_ME_CHECK(x.eq(home, 2));
            return ES_FIX;
        }
        size_t
        dispose(Space& home) override {
            log->disposed.push_back(0);
            for (Advisors<ProbeAdvisor> as(council); as(); ++as)
                x.cancel(home, as.advisor(), kind == Kind::Terminal);
            council.dispose(home);
            (void)Propagator::dispose(home);
            return sizeof(*this);
        }
    };

    /// Tracer recording whether a post was reported as failed
    class PostTracer : public Tracer {
    public:
        bool failed_post = false;
        void
        propagate(const Space&, const PropagateTraceInfo&) override {}
        void
        commit(const Space&, const CommitTraceInfo&) override {}
        void
        post(const Space&, const PostTraceInfo& pti) override {
            failed_post = failed_post || (pti.status() == PostTraceInfo::FAILED);
        }
    };

    /// Space with four 0/1 variables and two propagator groups
    class ProbeSpace : public Space {
    public:
        IntVarArray x;
        PropagatorGroup a, b;

        ProbeSpace() : x(*this, 4, 0, 1) {}
        ProbeSpace(ProbeSpace& s) : Space(s), a(s.a), b(s.b) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new ProbeSpace(*this);
        }
        /// Whether variable \a i is assigned to \a v
        bool
        assigned(int i, int v) const {
            return x[i].assigned() && (x[i].val() == v);
        }
    };

    /// Test checking one contract of non-failing execution
    class Contract : public Test::Base {
    protected:
        bool (*check)();

    public:
        Contract(const char* name, bool (*check0)())
            : Test::Base(std::string("Kernel::NonFailing::") + name), check(check0) {}
        bool
        run() override {
            return check();
        }
    };

    /// Execution path of Space::status
    enum class Path { Plain, Traced, Disabled };

    /// Whether a marked probe retires on a direct failing update on \a path
    bool
    retires_on(Path path) {
        Log log;
        PostTracer tracer;
        ProbeSpace s;
        if (path == Path::Traced)
            trace(s, TraceFilter::all, TE_PROPAGATE, tracer);
        if (path == Path::Disabled) {
            Probe::post(s(s.a), s.x[3], log, 2, Action::Fix, Wake::OnChange);
            s.a.disable(s);
        }
        Probe::post(non_failing(s), s.x[0], log, 1, Action::Fail);
        return (s.status() == SS_SOLVED) && s.assigned(0, 1) && (log.disposed == Tags{1});
    }

    /// Whether a marked probe posted before cloning retires in the clone
    bool
    retires_in_clone() {
        Log log;
        ProbeSpace s;
        Probe::post(non_failing(s), s.x[0], log, 1, Action::Fail, Wake::OnChange);
        if (s.status() != SS_SOLVED)
            return false;
        std::unique_ptr<ProbeSpace> c(s.clone());
        rel(*c, c->x[0], IRT_EQ, 0);
        return (c->status() == SS_SOLVED) && c->assigned(0, 0) && (log.disposed == Tags{1});
    }

    /// A direct failing update retires a marked propagator and keeps its pruning
    bool
    retains_pruning() {
        Log log;
        ProbeSpace s;
        Probe::post(s, s.x[0], log, 1, Action::Fail);
        return (s.status() == SS_FAILED) && retires_on(Path::Plain) && retires_on(Path::Traced) &&
               retires_on(Path::Disabled) && retires_in_clone();
    }

    /// Failed non-failing posts keep the domains of every variable family
    bool
    failed_post_keeps_domains() {
        ProbeSpace hard;
        rel(hard, hard.x[0], IRT_GR, 1);
        if (hard.status() != SS_FAILED)
            return false;
        ProbeSpace s;
        Home home = non_failing(s);
        BoolVar b(s, 0, 0);
        // After each failed post, a later post still changes a fresh variable
        BoolVar after(s, 0, 1);
        rel(home, s.x[0], IRT_GR, 1);
        rel(home, s.x[1], IRT_EQ, 1);
        rel(home, b, IRT_EQ, 1);
        rel(home, s.x[2], IRT_EQ, 1);
#ifdef GECODE_HAS_SET_VARS
        SetVar v(s, IntSet::empty, IntSet::empty);
        dom(home, v, SRT_SUP, 1);
#endif
        rel(home, s.x[3], IRT_EQ, 1);
#ifdef GECODE_HAS_FLOAT_VARS
        FloatVar f(s, 0.0, 0.0);
        rel(home, f, FRT_EQ, 1.0);
#endif
        rel(home, after, IRT_EQ, 1);
        return (s.status() != SS_FAILED) && (s.x[0].size() == 2U) && b.zero() && s.assigned(1, 1) && s.assigned(2, 1) &&
               s.assigned(3, 1) && after.one()
#ifdef GECODE_HAS_SET_VARS
               && (v.lub_size() == 0U)
#endif
#ifdef GECODE_HAS_FLOAT_VARS
               && f.assigned() && (f.min() == 0.0)
#endif
            ;
    }

    /// Ordinary propagators woken by a retiring propagator still fail the space
    bool
    indirect_propagator_failure() {
        Log log;
        ProbeSpace s;
        Probe::post(non_failing(s), s.x[0], log, 1, Action::Fail);
        Probe::post(s, s.x[0], log, 2, Action::Fail, Wake::OnChange);
        return (s.status() == SS_FAILED) && (log.ran == Tags{1, 2});
    }

    /// An ordinary owner's advisor rejecting retained pruning fails the space
    bool
    indirect_advisor_failure() {
        Log log;
        ProbeSpace s;
        AdvisorProbe::post(s, s.x[0], log, Kind::Dormant);
        Probe::post(non_failing(s), s.x[0], log, 1, Action::Assign);
        return (s.status() == SS_FAILED) && (log.ran == Tags{1}) && log.disposed.empty();
    }

    /// Ordinary propagators woken during a failed posting still fail the space
    bool
    indirect_posting_failure() {
        Log log;
        ProbeSpace s;
        Probe::post(s, s.x[0], log, 1, Action::Fail, Wake::OnChange);
        {
            Home home = non_failing(s);
            PostInfo transaction(home);
            Probe::post(home, s.x[1], log, 2, Action::Assign);
            Int::IntView x(s.x[0]);
            if (me_failed(x.eq(home, 1)))
                return false;
            home.fail();
        }
        return !s.failed() && (log.disposed == Tags{2}) && (s.status() == SS_FAILED) && (log.ran == Tags{1});
    }

    /// Marked propagators run after ordinary ones, in FIFO order
    bool
    scheduling() {
        Log log;
        ProbeSpace s;
        Probe::post(non_failing(s), s.x[0], log, 1, Action::Assign);
        Probe::post(non_failing(s), s.x[1], log, 2, Action::Assign);
        Probe::post(s, s.x[0], log, 3, Action::Wait);
        return (s.status() == SS_SOLVED) && (log.ran == Tags{3, 1, 3, 2});
    }

    /// An advisor rejecting its owner's own update retires the owner; the assignment still reaches the others
    bool
    own_advisor_failure() {
        Log log;
        ProbeSpace s;
        // A new advisor is advised first, and the last one disposes itself
        AdvisorProbe::post(s, s.x[0], log, Kind::Leave);
        AdvisorProbe::post(s, s.x[0], log, Kind::Count);
        AdvisorProbe::post(non_failing(s), s.x[0], log, Kind::Self);
        if ((s.status() != SS_SOLVED) || !s.assigned(0, 1) || (log.ran != Tags{0}) || (log.disposed != Tags{0}) ||
            (log.advice != 2) || (s.x[0].degree() != 0U))
            return false;
        // The assigned variable keeps no subscription to clone
        std::unique_ptr<ProbeSpace> c(s.clone());
        return c->status() == SS_SOLVED;
    }

    /// A dormant owner sees itself disabled and fails on its next run
    bool
    dormant_advisor_failure() {
        Log log;
        PostTracer tracer;
        ProbeSpace s;
        trace(s, TraceFilter::all, TE_PROPAGATE, tracer);
        AdvisorProbe::post(non_failing(s), s.x[0], log, Kind::Dormant);
        Probe::post(non_failing(s), s.x[0], log, 1, Action::Assign);
        return (s.status() == SS_SOLVED) && s.assigned(0, 1) && (log.ran == Tags{1, 0}) && (log.disposed == Tags{1, 0});
    }

    /// A disabled owner keeps a rejected update until it is enabled
    bool
    disabled_advisor_failure() {
        Log log;
        ProbeSpace s;
        AdvisorProbe::post(non_failing(s(s.a)), s.x[0], log, Kind::Dormant);
        s.a.disable(s);
        Probe::post(non_failing(s), s.x[0], log, 1, Action::Assign);
        if ((s.status() != SS_SOLVED) || (log.ran != Tags{1}))
            return false;
        s.a.enable(s);
        return (s.status() == SS_SOLVED) && (log.ran == Tags{1, 0}) && (log.disposed == Tags{1, 0});
    }

    /// A retiring propagator's failed update sends no failure advice
    bool
    no_failure_advice() {
        Log hard_log;
        ProbeSpace hard;
        AdvisorProbe::post(hard, hard.x[0], hard_log, Kind::Terminal);
        if ((hard.status() != SS_FAILED) || (hard_log.failure_advice != 1))
            return false;
        // A failed tell in a non-failing post is not reported either
        Log post_log;
        ProbeSpace p;
        AdvisorProbe::post(p, p.x[0], post_log, Kind::Terminal);
        rel(non_failing(p), p.x[0], IRT_EQ, 2);
        if (p.failed() || (post_log.failure_advice != 0))
            return false;
        Log log;
        ProbeSpace s;
        AdvisorProbe::post(non_failing(s), s.x[0], log, Kind::Terminal);
        return (s.status() == SS_SOLVED) && (log.failure_advice == 0) && (log.disposed == Tags{0});
    }

    /// Whether a probe with \a action posted through \a home ends with \a expected
    bool
    rewrite(Home home, Log& log, Action action, SpaceStatus expected) {
        ProbeSpace& s = static_cast<ProbeSpace&>(static_cast<Space&>(home));
        Probe::post(home, s.x[0], log, 1, action);
        return s.status() == expected;
    }

    /// Rewriting stays disposal-safe and fails only when the space fails
    bool
    rewrites() {
        Log marked, ordinary, failing;
        ProbeSpace s, t, u;
        return rewrite(non_failing(s), marked, Action::Rewrite, SS_SOLVED) && (marked.disposed == Tags{1, -1}) &&
               rewrite(t, ordinary, Action::Rewrite, SS_FAILED) && (ordinary.disposed == Tags{1}) &&
               rewrite(non_failing(u), failing, Action::FailThenRewrite, SS_FAILED) && (failing.disposed == Tags{1});
    }

    /// A failed transaction kills its propagators, nested ones included, and nothing else
    bool
    failed_transaction() {
        Log log;
        ProbeSpace s;
        branch(s, s.x, INT_VAR_NONE(), INT_VAL_MIN());
        Probe::post(s, s.x[0], log, 1, Action::Assign);
        {
            Home home = non_failing(s);
            PostInfo outer(home);
            Probe::post(home, s.x[1], log, 2, Action::Assign);
            {
                PostInfo nested(home);
                Probe::post(home, s.x[2], log, 3, Action::Assign);
                home.fail();
            }
            if (!home.failed())
                return false;
        }
        return !s.failed() && (log.disposed.size() == 2U) && (s.status() == SS_BRANCH) && (log.ran == Tags{1});
    }

    /// Contradict the assignment of the first variable to 0
    void
    contradict_first(Space& home) {
        rel(non_failing(home), static_cast<ProbeSpace&>(home).x[0], IRT_EQ, 1);
    }

    /// Callback that posts during propagation or commit
    enum class Callback { Brancher, Wait };

    /// Whether posts are traced
    enum class Tracing { Off, On };

    /// Whether a failed non-failing post from \a callback is local and traced
    bool
    post_from(Callback callback, Tracing tracing) {
        PostTracer tracer;
        ProbeSpace s;
        if (tracing == Tracing::On)
            trace(s, TraceFilter::all, TE_PROPAGATE | TE_COMMIT | TE_POST, tracer);
        rel(s, s.x[0], IRT_EQ, 0);
        if (callback == Callback::Brancher) {
            branch(s, contradict_first);
            if (s.status() != SS_BRANCH)
                return false;
            const Choice* choice = s.choice();
            s.commit(*choice, 0);
            delete choice;
        } else {
            wait(s, s.x[1], contradict_first);
            rel(s, s.x[1], IRT_EQ, 0);
        }
        return (s.status() != SS_FAILED) && s.assigned(0, 0) && ((tracing == Tracing::Off) || tracer.failed_post);
    }

    /// Posting from a propagator or a commit starts a transaction of its own
    bool
    post_from_callback() {
        return post_from(Callback::Brancher, Tracing::Off) && post_from(Callback::Brancher, Tracing::On) &&
               post_from(Callback::Wait, Tracing::Off) && post_from(Callback::Wait, Tracing::On);
    }

    /// Nested posting restores the enclosing view trace information
    bool
    trace_context_restored() {
        Log log;
        PostTracer tracer;
        ProbeSpace s;
        trace(s, TraceFilter::all, TE_PROPAGATE, tracer);
        AdvisorProbe::post(s, s.x[0], log, Kind::Observe);
        Probe::post(s, s.x[0], log, 1, Action::Assign);
        return (s.status() != SS_FAILED) && log.context_restored;
    }

    /// Groups keep their identity; the mark survives moves, cloning, and AFC unsharing
    bool
    groups() {
        Log log;
        ProbeSpace s;
        Probe* p = Probe::post(non_failing(s(s.a)), s.x[0], log, 1, Action::Fail, Wake::OnChange);
        Probe* q = Probe::post(non_failing(s)(s.b), s.x[1], log, 2, Action::Fail, Wake::OnChange);
        if ((p->group() != s.a) || (q->group() != s.b))
            return false;
        s.b.move(s, *p);
        if ((p->group() != s.b) || (s.a.size(s) != 0U) || (s.status() != SS_SOLVED))
            return false;
        ProbeSpace* c = s.clone();
        // The second call reallocates the information of the disabled actors
        s.afc_unshare();
        c->b.disable(*c);
        c->afc_unshare();
        bool ok = c->b.size(*c) == 2U;
        c->b.enable(*c);
        ok = ok && (c->status() == SS_SOLVED) && (log.disposed.size() == 2U) && c->assigned(0, 1) && c->assigned(1, 1);
        delete c;
        // A group taken from a marked propagator does not carry the mark
        Probe::post(s(q->group()), s.x[2], log, 3, Action::Fail);
        return ok && (s.status() == SS_FAILED);
    }

    /// View tracer recording whether its first view was free at a fixpoint
    class FixTracer : public IntTracer {
    public:
        int fixpoints = 0;
        bool free_at_fixpoint = false;
        void
        init(const Space&, const IntTraceRecorder&) override {}
        void
        prune(const Space&, const IntTraceRecorder&, const ViewTraceInfo&, int, IntTraceDelta&) override {}
        void
        fix(const Space&, const IntTraceRecorder& t) override {
            ++fixpoints;
            free_at_fixpoint = free_at_fixpoint || !t[0].assigned();
        }
        void
        fail(const Space&, const IntTraceRecorder&) override {}
        void
        done(const Space&, const IntTraceRecorder&) override {}
    };

    /// Recorders run after non-failing propagators, so they see the fixpoint
    bool
    recorders_last() {
        Log log;
        FixTracer tracer;
        ProbeSpace s;
        trace(s, IntVarArgs({s.x[0]}), TE_FIX, tracer);
        Probe::post(non_failing(s), s.x[0], log, 1, Action::Assign);
        return (s.status() != SS_FAILED) && (tracer.fixpoints == 1) && !tracer.free_at_fixpoint;
    }

    /// A group taken from a marked home does not carry the mark
    bool
    group_from_home() {
        Log log;
        ProbeSpace s;
        PropagatorGroup g = non_failing(s(s.a)).propagator_group();
        Probe::post(g(s), s.x[0], log, 1, Action::Fail);
        return (g == s.a) && (s.status() == SS_FAILED);
    }

    Contract retains_pruning_test("RetainsPruning", retains_pruning);
    Contract failed_post_test("FailedPostKeepsDomains", failed_post_keeps_domains);
    Contract indirect_propagator_test("Indirect::Propagator", indirect_propagator_failure);
    Contract indirect_advisor_test("Indirect::Advisor", indirect_advisor_failure);
    Contract indirect_posting_test("Indirect::Posting", indirect_posting_failure);
    Contract scheduling_test("Scheduling", scheduling);
    Contract own_advisor_test("Advisor::Own", own_advisor_failure);
    Contract dormant_advisor_test("Advisor::Dormant", dormant_advisor_failure);
    Contract disabled_advisor_test("Advisor::Disabled", disabled_advisor_failure);
    Contract no_failure_advice_test("Advisor::NoFailureAdvice", no_failure_advice);
    Contract rewrite_test("Rewrite", rewrites);
    Contract failed_transaction_test("FailedTransaction", failed_transaction);
    Contract post_from_callback_test("PostFromCallback", post_from_callback);
    Contract trace_context_test("TraceContextRestored", trace_context_restored);
    Contract groups_test("Groups", groups);
    Contract group_from_home_test("GroupFromHome", group_from_home);
    Contract recorders_last_test("RecordersLast", recorders_last);

}} // namespace Test::Kernel::NonFailing

// STATISTICS: test-core
