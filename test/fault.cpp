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

#include <gecode/minimodel.hh>
#include <gecode/int/branch.hh>
#include <gecode/search.hh>

#include "test/test.hh"

#include <memory>

namespace Test::Fault {

    using namespace Gecode;
    using Gecode::Support::FailPoint::Phase;

    Support::Mutex fault_mutex;

    class FaultScope {
    private:
        Support::Lock lock;

    public:
        FaultScope() : lock(fault_mutex) {
            Support::FailPoint::reset();
        }
        ~FaultScope() {
            Support::FailPoint::reset();
        }
    };

    class ThrowingPropagator : public Propagator {
    protected:
        ThrowingPropagator(Home home) : Propagator(home) {}
        ThrowingPropagator(Space& home, ThrowingPropagator& p) : Propagator(home, p) {
            Support::FailPoint::check(Phase::PropagatorCopy);
        }

    public:
        static void
        post(Home home) {
            (void)new (home) ThrowingPropagator(home);
        }
        Actor*
        copy(Space& home) override {
            return new (home) ThrowingPropagator(home, *this);
        }
        PropCost
        cost(const Space&, const ModEventDelta&) const override {
            return PropCost::unary(PropCost::LO);
        }
        void
        reschedule(Space&) override {}
        ExecStatus
        propagate(Space& home, const ModEventDelta&) override {
            return home.ES_SUBSUMED(*this);
        }
        size_t
        dispose(Space& home) override {
            (void)Propagator::dispose(home);
            return sizeof(*this);
        }
    };

    class AdvisorCopyPropagator;

    class ThrowingAdvisor : public Advisor {
    protected:
        int id;

    public:
        ThrowingAdvisor(Space& home, Propagator& p, Council<ThrowingAdvisor>& c, int id0)
            : Advisor(home, p, c), id(id0) {}
        ThrowingAdvisor(Space& home, ThrowingAdvisor& a) : Advisor(home, a), id(a.id) {
            Support::FailPoint::check(Phase::AdvisorCopy);
        }
        Propagator*
        owner() const {
            return &propagator();
        }
        void
        dispose(Space& home, Council<ThrowingAdvisor>& c) {
            Advisor::dispose(home, c);
        }
    };

    class AdvisorCopyPropagator : public Propagator {
    protected:
        Council<ThrowingAdvisor> c;
        AdvisorCopyPropagator(Home home) : Propagator(home), c(home) {
            (void)new (home) ThrowingAdvisor(home, *this, c, 0);
            (void)new (home) ThrowingAdvisor(home, *this, c, 1);
        }
        AdvisorCopyPropagator(Space& home, AdvisorCopyPropagator& p) : Propagator(home, p) {
            c.update(home, p.c);
        }

    public:
        static AdvisorCopyPropagator*
        post(Home home) {
            return new (home) AdvisorCopyPropagator(home);
        }
        bool
        advisors_point_to_self() const {
            Advisors<ThrowingAdvisor> as(c);
            int n = 0;
            while (as()) {
                if (as.advisor().owner() != this)
                    return false;
                ++n;
                ++as;
            }
            return n == 2;
        }
        Actor*
        copy(Space& home) override {
            return new (home) AdvisorCopyPropagator(home, *this);
        }
        PropCost
        cost(const Space&, const ModEventDelta&) const override {
            return PropCost::unary(PropCost::LO);
        }
        void
        reschedule(Space&) override {}
        ExecStatus
        propagate(Space&, const ModEventDelta&) override {
            return ES_FIX;
        }
        size_t
        dispose(Space& home) override {
            c.dispose(home);
            (void)Propagator::dispose(home);
            return sizeof(*this);
        }
    };

    class ThrowingChoice : public Choice {
    public:
        ThrowingChoice(const Brancher& b) : Choice(b, 1) {}
        void
        archive(Archive& e) const override {
            Choice::archive(e);
        }
    };

    class ThrowingBrancher : public Brancher {
    protected:
        bool done;
        ThrowingBrancher(Home home) : Brancher(home), done(false) {}
        ThrowingBrancher(Space& home, ThrowingBrancher& b) : Brancher(home, b), done(b.done) {
            Support::FailPoint::check(Phase::BrancherCopy);
        }

    public:
        static void
        post(Home home) {
            (void)new (home) ThrowingBrancher(home);
        }
        bool
        status(const Space&) const override {
            return !done;
        }
        const Choice*
        choice(Space&) override {
            return new ThrowingChoice(*this);
        }
        const Choice*
        choice(const Space&, Archive&) override {
            return new ThrowingChoice(*this);
        }
        ExecStatus
        commit(Space&, const Choice&, unsigned int) override {
            done = true;
            return ES_OK;
        }
        void
        print(const Space&, const Choice&, unsigned int, std::ostream&) const override {}
        Actor*
        copy(Space& home) override {
            return new (home) ThrowingBrancher(home, *this);
        }
        size_t
        dispose(Space&) override {
            return sizeof(*this);
        }
    };

    class CloneCopySpace : public Space {
    public:
        CloneCopySpace() {
            ThrowingPropagator::post(*this);
            ThrowingPropagator::post(*this);
            ThrowingBrancher::post(*this);
            ThrowingBrancher::post(*this);
        }
        // NOLINTNEXTLINE(modernize-use-equals-default)
        CloneCopySpace(CloneCopySpace& s) : Space(s) {}
        Space*
        copy() override {
            return new CloneCopySpace(*this);
        }
    };

    class DisposeSpace : public Space {
    public:
        IntVarArray x;
        DisposeSpace() : x(*this, 3, 0, 2) {
            branch(*this, x, INT_VAR_ACTION_SIZE_MAX(), INT_VAL_MIN());
        }
        DisposeSpace(DisposeSpace& s) : Space(s) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new DisposeSpace(*this);
        }
    };

    class NoticeDisposeActor : public Actor {
    public:
        static int disposed;

        NoticeDisposeActor(Home home) : Actor() {
            home.notice(*this, AP_DISPOSE);
        }
        static void
        post(Home home) {
            (void)new (home) NoticeDisposeActor(home);
        }
        Actor*
        copy(Space& home) override {
            return new (home) NoticeDisposeActor(home);
        }
        size_t
        dispose(Space& home) override {
            home.ignore(*this, AP_DISPOSE);
            disposed++;
            return sizeof(*this);
        }
    };

    int NoticeDisposeActor::disposed = 0;

    class NoticeDisposeSpace : public Space {
    public:
        NoticeDisposeSpace(int registered = 0, bool fail_next = false) {
            for (int i = 0; i < registered; i++)
                NoticeDisposeActor::post(*this);
            if (fail_next) {
                Support::FailPoint::fail_after(Phase::SpaceDisposeNoticeArray, 0);
                NoticeDisposeActor::post(*this);
            } else if (registered == 0) {
                NoticeDisposeActor::post(*this);
            }
        }
        // NOLINTNEXTLINE(modernize-use-equals-default)
        NoticeDisposeSpace(NoticeDisposeSpace& s) : Space(s) {}
        Space*
        copy() override {
            return new NoticeDisposeSpace(*this);
        }
    };

    class MiniModelSpace : public Space {
    public:
        MiniModelSpace() = default;
        // NOLINTNEXTLINE(modernize-use-equals-default)
        MiniModelSpace(MiniModelSpace& s) : Space(s) {}
        Space*
        copy() override {
            return new MiniModelSpace(*this);
        }
    };

    class DerivedCopySpace : public Space {
    public:
        IntVarArray x;
        DerivedCopySpace() : x(*this, 2, 0, 1) {
            ThrowingPropagator::post(*this);
            ThrowingBrancher::post(*this);
        }
        DerivedCopySpace(DerivedCopySpace& s) : Space(s) {
            Support::FailPoint::check(Phase::DerivedSpaceCopy);
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new DerivedCopySpace(*this);
        }
    };

    class DerivedUpdateSpace : public Space {
    public:
        IntVarArray x;
        DerivedUpdateSpace() : x(*this, 2, 0, 1) {
            rel(*this, x[0] != x[1]);
            branch(*this, x, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
        }
        DerivedUpdateSpace(DerivedUpdateSpace& s) : Space(s) {
            x.update(*this, s.x);
            Support::FailPoint::check(Phase::DerivedSpaceCopy);
        }
        Space*
        copy() override {
            return new DerivedUpdateSpace(*this);
        }
    };

    class FaultLocalObject : public LocalObject {
    public:
        int value;
        FaultLocalObject(Home home, int v) : LocalObject(home), value(v) {}
        FaultLocalObject(Space& home, FaultLocalObject& o) : LocalObject(home, o), value(o.value) {
            Support::FailPoint::check(Phase::LocalObjectCopy);
        }
        Actor*
        copy(Space& home) override {
            return new (home) FaultLocalObject(home, *this);
        }
        size_t
        dispose(Space&) override {
            return sizeof(*this);
        }
    };

    class FaultLocalHandle : public LocalHandle {
    public:
        FaultLocalHandle() = default;
        FaultLocalHandle(FaultLocalObject* o) : LocalHandle(o) {}
        void
        update(Space& home, FaultLocalHandle& h) {
            LocalHandle::update(home, h);
        }
        int
        value() const {
            return static_cast<FaultLocalObject*>(object())->value;
        }
    };

    class LocalCopySpace : public Space {
    public:
        FaultLocalHandle h;
        LocalCopySpace() : h(new (*this) FaultLocalObject(*this, 42)) {}
        LocalCopySpace(LocalCopySpace& s) : Space(s) {
            h.update(*this, s.h);
        }
        Space*
        copy() override {
            return new LocalCopySpace(*this);
        }
    };

    class AdvisorCopySpace : public Space {
    public:
        AdvisorCopyPropagator* p;
        AdvisorCopySpace() : p(AdvisorCopyPropagator::post(*this)) {}
        AdvisorCopySpace(AdvisorCopySpace& s) : Space(s), p(nullptr) {}
        Space*
        copy() override {
            return new AdvisorCopySpace(*this);
        }
        bool
        advisors_point_to_source() const {
            return (p != nullptr) && p->advisors_point_to_self();
        }
    };

    class BranchPostSpace : public Space {
    public:
        IntVarArray x;
        BranchPostSpace() : x(*this, 4, 0, 3) {
            rel(*this, x[0] != x[1]);
        }
        BranchPostSpace(BranchPostSpace& s) : Space(s) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new BranchPostSpace(*this);
        }
        void
        post_action_branch() {
            branch(*this, x, INT_VAR_ACTION_SIZE_MAX(), INT_VAL_MIN());
        }
        void
        post_chb_branch() {
            branch(*this, x, INT_VAR_CHB_SIZE_MAX(), INT_VAL_MIN());
        }
        void
        post_last_conflict_branch() {
            branch(*this, x, INT_VAR_LAST_CONFLICT(2, INT_VAR_SIZE_MIN()), INT_VAL_MIN());
        }
        void
        post_plain_branch() {
            branch(*this, x, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
        }
    };

    /// Branches deeper than the initial capacity of the search path stack.
    class DeepBranchSpace : public Space {
    public:
        BoolVarArray x;
        DeepBranchSpace() : x(*this, 100, 0, 1) {
            branch(*this, x, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        }
        DeepBranchSpace(DeepBranchSpace& s) : Space(s) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new DeepBranchSpace(*this);
        }
    };

    static bool
    clone_after_failed_copy(Phase p, unsigned long long n) {
        FaultScope scope;
        CloneCopySpace s;
        if (s.status() == SS_FAILED)
            return false;
        Support::FailPoint::reset();
        Support::FailPoint::fail_after(p, n);
        try {
            Space* c = s.clone();
            delete c;
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
        Space* c = s.clone();
        delete c;
        const Choice* ch = s.choice();
        bool ok = ch != nullptr;
        if (ch != nullptr) {
            s.commit(*ch, 0);
            delete ch;
        }
        return ok && (s.status() != SS_FAILED);
    }

    static bool
    expect_memory_exhausted(Phase p, unsigned long long n) {
        FaultScope scope;
        DerivedCopySpace s;
        if (s.status() == SS_FAILED)
            return false;
        Support::FailPoint::reset();
        Support::FailPoint::fail_after(p, n);
        try {
            Space* c = s.clone();
            delete c;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
            Space* c = s.clone();
            delete c;
            const Choice* ch = s.choice();
            bool ok = ch != nullptr;
            if (ch != nullptr) {
                s.commit(*ch, 0);
                delete ch;
            }
            return ok && (s.status() != SS_FAILED);
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
        Support::FailPoint::reset();
        return false;
    }

    static bool
    clone_after_failed_local_object_copy() {
        FaultScope scope;
        LocalCopySpace s;
        Support::FailPoint::reset();
        Support::FailPoint::fail_after(Phase::LocalObjectCopy, 0);
        try {
            Space* c = s.clone();
            delete c;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
            if (s.h.value() != 42)
                return false;
            LocalCopySpace* c = s.clone();
            bool ok = (c != nullptr) && (c->h.value() == 42);
            delete c;
            return ok;
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
        Support::FailPoint::reset();
        return false;
    }

    class IntVarPairSpace : public Space {
    public:
        IntVar x;
        explicit IntVarPairSpace(const IntSet& d) : x(*this, d) {}
        IntVarPairSpace(IntVarPairSpace& s) : Space(s) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new IntVarPairSpace(*this);
        }
    };

    static bool
    int_var_pair_buffer_failures_are_recoverable() {
        FaultScope scope;
        const int ranges[][2] = {{0, 2}, {200, 240}};
        IntVarPairSpace source(IntSet(ranges, 2));
        if ((source.status() == SS_FAILED) || !source.x.in(1))
            return false;

        Support::FailPoint::fail_after(Phase::IntVarPairBuffer, 0);
        try {
            Space* failed = source.clone();
            delete failed;
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
        if (!source.x.in(1))
            return false;

        IntVarPairSpace* clone = source.clone();
        Int::IntView clone_view(clone->x);
        // Split the clone's ranges until a split must grow the array
        Support::FailPoint::fail_after(Phase::IntVarPairBuffer, 0);
        int v = 201;
        unsigned int size = 0U;
        try {
            for (; v < 240; v += 2) {
                size = clone->x.size();
                (void)clone_view.nq(*clone, v);
            }
            Support::FailPoint::reset();
            delete clone;
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
        } catch (...) {
            Support::FailPoint::reset();
            delete clone;
            return false;
        }
        if (!clone->x.in(v) || clone->x.size() != size) {
            delete clone;
            return false;
        }
        (void)clone_view.nq(*clone, v);
        const bool ok = (clone->status() != SS_FAILED) && !clone->x.in(v) && source.x.in(v);
        delete clone;
        return ok;
    }

    static bool
    int_var_dependent_tell_failure_keeps_domain() {
        FaultScope scope;
        const int ranges[][2] = {{0, 300}, {400, 1000}};
        IntVarPairSpace s(IntSet(ranges, 2));
        Int::IntView x(s.x);
        // The result has more ranges than the domain's array can hold
        Iter::Ranges::Array::Range keep[] = {{0, 10}, {20, 30}, {40, 50}, {600, 700}};
        Iter::Ranges::Array failing(keep, 4);
        Support::FailPoint::fail_after(Phase::IntVarPairBuffer, 0);
        try {
            (void)x.inter_r(s, failing, true);
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
        IntVarRanges r(s.x);
        if ((s.x.size() != 902) || (r.min() != 0) || (r.max() != 300))
            return false;
        ++r;
        if ((r.min() != 400) || (r.max() != 1000))
            return false;
        Iter::Ranges::Array retry(keep, 4);
        return (x.inter_r(s, retry, true) == Int::ME_INT_BND) && (s.x.size() == 134) && (s.status() != SS_FAILED);
    }

    static bool
    clone_after_failed_advisor_copy() {
        FaultScope scope;
        AdvisorCopySpace s;
        if (!s.advisors_point_to_source())
            return false;
        Support::FailPoint::reset();
        Support::FailPoint::fail_after(Phase::AdvisorCopy, 1);
        try {
            Space* c = s.clone();
            delete c;
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
            if (!s.advisors_point_to_source())
                return false;
            AdvisorCopySpace* c = s.clone();
            bool ok = (c != nullptr);
            delete c;
            return ok && s.advisors_point_to_source();
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
    }

    static bool
    clone_after_failed_disposal_array() {
        FaultScope scope;
        DisposeSpace s;
        if (s.status() == SS_FAILED)
            return false;
        Support::FailPoint::reset();
        Support::FailPoint::fail_after(Phase::SpaceDisposalArray, 0);
        try {
            Space* c = s.clone();
            delete c;
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
        Space* c = s.clone();
        delete c;
        DFS<DisposeSpace> e(&s);
        Space* sol = e.next();
        bool ok = (sol != nullptr);
        delete sol;
        return ok;
    }

    static bool
    derived_update_space_is_usable(DerivedUpdateSpace& s) {
        Space* c = s.clone();
        delete c;
        DFS<DerivedUpdateSpace> e(&s);
        Space* sol = e.next();
        bool ok = (sol != nullptr);
        delete sol;
        return ok;
    }

    static bool
    clone_after_failed_derived_update() {
        FaultScope scope;
        DerivedUpdateSpace s;
        if (s.status() == SS_FAILED)
            return false;
        Support::FailPoint::reset();
        Support::FailPoint::fail_after(Phase::DerivedSpaceCopy, 0);
        try {
            Space* c = s.clone();
            delete c;
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
        return derived_update_space_is_usable(s);
    }

    static bool
    heap_allocation_failpoint_throws() {
        FaultScope scope;
        Support::FailPoint::reset();
        Support::FailPoint::fail_after(Phase::Heap, 0);
        try {
            int* x = heap.alloc<int>(1);
            heap.free<int>(x, 1);
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
            return true;
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
    }

    static bool
    heap_reallocation_failpoint_throws() {
        FaultScope scope;
        int* x = heap.alloc<int>(1);
        Support::FailPoint::reset();
        Support::FailPoint::fail_after(Phase::Heap, 0);
        try {
            int* y = heap.realloc<int>(x, 1, 2);
            Support::FailPoint::reset();
            heap.free<int>(y, 2);
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
            heap.free<int>(x, 1);
            return true;
        } catch (...) {
            Support::FailPoint::reset();
            heap.free<int>(x, 1);
            return false;
        }
    }

    static bool
    space_memory_is_unique_after_heap_failure() {
        FaultScope scope;
        MiniModelSpace s;
        Support::FailPoint::fail_after(Phase::Heap, 0);
        try {
            (void)s.ralloc(Kernel::MemoryConfig::hcsz_max);
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
        }
        // Free list elements must not overlap a block allocated after the failure.
        // Allocate as many as fit in the first chunk, which has twice the minimal size
        constexpr size_t element = 2 * sizeof(void*);
        const char* block = static_cast<char*>(s.ralloc(2 * element));
        for (size_t i = 0; i < 2 * Kernel::MemoryConfig::hcsz_min / element; i++) {
            const char* e = static_cast<char*>(s.fl_alloc<element>());
            if ((e >= block) && (e < block + (2 * element)))
                return false;
        }
        return true;
    }

    static bool
    clone_heap_failures_recover_source() {
        FaultScope scope;
        DerivedUpdateSpace s;
        if (s.status() == SS_FAILED)
            return false;
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 32; budget++) {
            Support::FailPoint::reset();
            Support::FailPoint::fail_after(Phase::Heap, budget);
            try {
                Space* c = s.clone();
                unsigned long long checks = Support::FailPoint::count();
                Support::FailPoint::reset();
                delete c;
                return saw_failure && (checks > 0) && derived_update_space_is_usable(s);
            } catch (const MemoryExhausted&) {
                Support::FailPoint::reset();
                saw_failure = true;
                if (!derived_update_space_is_usable(s))
                    return false;
            } catch (...) {
                Support::FailPoint::reset();
                return false;
            }
        }
        return false;
    }

    /// Brancher whose heap allocations fail while posting
    enum class HeapBrancher { Action, Chb, LastConflict };

    static bool
    branch_post_heap_failures_are_recoverable(HeapBrancher b) {
        FaultScope scope;
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 32; budget++) {
            BranchPostSpace s;
            if (s.status() == SS_FAILED)
                return false;
            Support::FailPoint::reset();
            Support::FailPoint::fail_after(Phase::Heap, budget);
            try {
                switch (b) {
                case HeapBrancher::Action:
                    s.post_action_branch();
                    break;
                case HeapBrancher::Chb:
                    s.post_chb_branch();
                    break;
                case HeapBrancher::LastConflict:
                    s.post_last_conflict_branch();
                    break;
                }
                unsigned long long checks = Support::FailPoint::count();
                Support::FailPoint::reset();
                DFS<BranchPostSpace> e(&s);
                Space* sol = e.next();
                bool ok = (sol != nullptr);
                delete sol;
                return saw_failure && (checks > 0) && ok;
            } catch (const MemoryExhausted&) {
                Support::FailPoint::reset();
                saw_failure = true;
                s.post_plain_branch();
                DFS<BranchPostSpace> e(&s);
                Space* sol = e.next();
                bool ok = (sol != nullptr);
                delete sol;
                if (!ok)
                    return false;
            } catch (...) {
                Support::FailPoint::reset();
                return false;
            }
        }
        return false;
    }

    /// Cutoff counting its deletions
    class CountingCutoff : public Search::CutoffConstant {
    public:
        unsigned int& deleted;
        explicit CountingCutoff(unsigned int& d) : Search::CutoffConstant(1000), deleted(d) {}
        ~CountingCutoff() override {
            deleted++;
        }
        CountingCutoff(const CountingCutoff&) = delete;
        CountingCutoff& operator=(const CountingCutoff&) = delete;
    };

    /// An RBS builder deletes its cutoff exactly once, also when building the engine fails
    static bool
    rbs_build_heap_failures_delete_cutoff() {
        FaultScope scope;
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 64; budget++) {
            unsigned int deleted = 0U;
            bool built = false;
            {
                Search::Options o;
                o.threads = 1;
                o.cutoff = new CountingCutoff(deleted);
                std::unique_ptr<Search::Builder> b(rbs<DeepBranchSpace, DFS>(o));
                DeepBranchSpace root;
                Support::FailPoint::fail_after(Phase::Heap, budget);
                try {
                    std::unique_ptr<Search::Engine> e((*b)(&root));
                    Support::FailPoint::reset();
                    built = true;
                } catch (const MemoryExhausted&) {
                    Support::FailPoint::reset();
                    saw_failure = true;
                } catch (...) {
                    Support::FailPoint::reset();
                    return false;
                }
            }
            if (deleted != 1U)
                return false;
            if (built)
                return saw_failure;
        }
        return false;
    }

    static bool
    deep_search_heap_failures_release_path() {
        FaultScope scope;
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 4096; budget++) {
            DeepBranchSpace s;
            Support::FailPoint::reset();
            Support::FailPoint::fail_after(Phase::Heap, budget);
            try {
                DFS<DeepBranchSpace> e(&s);
                std::unique_ptr<DeepBranchSpace> sol(e.next());
                Support::FailPoint::reset();
                return saw_failure && (sol != nullptr);
            } catch (const MemoryExhausted&) {
                Support::FailPoint::reset();
                saw_failure = true;
            } catch (...) {
                Support::FailPoint::reset();
                return false;
            }
        }
        return false;
    }

    /// Minimize x, trying the largest value first
    class MinimizeSpace : public IntMinimizeSpace {
    public:
        IntVar x;
        MinimizeSpace() : x(*this, 0, 3) {
            branch(*this, x, INT_VAL_MAX());
        }
        MinimizeSpace(MinimizeSpace& s) : IntMinimizeSpace(s) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new MinimizeSpace(*this);
        }
        IntVar
        cost() const override {
            return x;
        }
    };

    /// Engine keeping an incumbent
    enum class Incumbent : unsigned char { BAB, RBS };

    /// Return a sequential builder for an engine of kind \a kind
    static std::unique_ptr<Search::Builder>
    incumbent_builder(Incumbent kind) {
        Search::Options o;
        o.threads = 1;
        if (kind == Incumbent::BAB)
            return std::unique_ptr<Search::Builder>(bab<MinimizeSpace>(o));
        o.cutoff = Search::Cutoff::constant(1000);
        return std::unique_ptr<Search::Builder>(rbs<MinimizeSpace, BAB>(o));
    }

    /// A failed clone of a new incumbent keeps the old one in an engine of kind \a kind
    static bool
    constrain_heap_failures_keep_incumbent(Incumbent kind) {
        FaultScope scope;
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 64; budget++) {
            MinimizeSpace root;
            std::unique_ptr<Search::Builder> b(incumbent_builder(kind));
            std::unique_ptr<Search::Engine> e((*b)(&root));
            std::unique_ptr<MinimizeSpace> first(static_cast<MinimizeSpace*>(e->next()));
            if ((first == nullptr) || (first->x.val() != 3))
                return false;
            MinimizeSpace better;
            rel(better, better.x, IRT_EQ, 1);
            if (better.status() != SS_SOLVED)
                return false;
            Support::FailPoint::fail_after(Phase::Heap, budget);
            try {
                e->constrain(better);
                Support::FailPoint::reset();
                std::unique_ptr<MinimizeSpace> s(static_cast<MinimizeSpace*>(e->next()));
                return saw_failure && (s != nullptr) && (s->x.val() == 0);
            } catch (const MemoryExhausted&) {
                Support::FailPoint::reset();
                saw_failure = true;
                std::unique_ptr<MinimizeSpace> s(static_cast<MinimizeSpace*>(e->next()));
                if ((s == nullptr) || (s->x.val() >= 3))
                    return false;
            } catch (...) {
                Support::FailPoint::reset();
                return false;
            }
        }
        return false;
    }

    static void
    build_dfa() {
        DFA::Transition t[] = {{0, 0, 1}, {0, 1, 0}, {1, 0, 0}, {1, 1, 1}, {-1, 0, 0}};
        int f[] = {0, -1};
        DFA d(0, t, f);
    }

    static void
    build_tuple_set() {
        TupleSet t(2);
        t.add(IntArgs({0, 1})).add(IntArgs({1, 0})).finalize();
    }

    /// Check that every heap failure while running \a build throws MemoryExhausted.
    static bool
    construction_heap_failures_are_recoverable(void (*build)()) {
        FaultScope scope;
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 64; budget++) {
            Support::FailPoint::reset();
            Support::FailPoint::fail_after(Phase::Heap, budget);
            try {
                build();
                Support::FailPoint::reset();
                return saw_failure;
            } catch (const MemoryExhausted&) {
                Support::FailPoint::reset();
                saw_failure = true;
            } catch (...) {
                Support::FailPoint::reset();
                return false;
            }
        }
        return false;
    }

    static bool
    int_set_heap_failures_release_object() {
        FaultScope scope;
        int ranges[3][2] = {{0, 0}, {2, 2}, {4, 4}};
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 8; budget++) {
            IntSet::fault_reset_allocations();
            Support::FailPoint::reset();
            Support::FailPoint::fail_after(Phase::Heap, budget);
            try {
                unsigned long long checks;
                {
                    IntSet s(ranges, 3);
                    checks = Support::FailPoint::count();
                }
                Support::FailPoint::reset();
                return saw_failure && (checks > 0) && (IntSet::fault_live_allocations() == 0);
            } catch (const MemoryExhausted&) {
                Support::FailPoint::reset();
                saw_failure = true;
                if (IntSet::fault_live_allocations() != 0)
                    return false;
            } catch (...) {
                Support::FailPoint::reset();
                return false;
            }
        }
        return false;
    }

    static bool
    minimodel_heap_failures_release_nodes() {
        FaultScope scope;
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 32; budget++) {
            LinIntExpr::fault_reset_allocations();
            Support::FailPoint::reset();
            try {
                MiniModelSpace home;
                IntVarArgs x(home, 4, 0, 3);
                Support::FailPoint::fail_after(Phase::Heap, budget);
                {
                    LinIntExpr e = min(x);
                    (void)e;
                }
                unsigned long long checks = Support::FailPoint::count();
                Support::FailPoint::reset();
                return saw_failure && (checks > 0) && (LinIntExpr::fault_live_allocations() == 0);
            } catch (const MemoryExhausted&) {
                Support::FailPoint::reset();
                saw_failure = true;
                if (LinIntExpr::fault_live_allocations() != 0)
                    return false;
            } catch (...) {
                Support::FailPoint::reset();
                return false;
            }
        }
        return false;
    }

    static bool
    linear_sum_constructor_heap_failures_release_nodes(int kind) {
        FaultScope scope;
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 8; budget++) {
            LinIntExpr::fault_reset_allocations();
            Support::FailPoint::reset();
            try {
                MiniModelSpace home;
                IntVarArgs x(home, 4, 0, 3);
                BoolVarArgs b(home, 4, 0, 1);
                IntArgs a({1, 2, 3, 4});
                Support::FailPoint::fail_after(Phase::Heap, budget);
                switch (kind) {
                case 0: {
                    LinIntExpr e(x);
                    (void)e;
                } break;
                case 1: {
                    LinIntExpr e(a, x);
                    (void)e;
                } break;
                case 2: {
                    LinIntExpr e(b);
                    (void)e;
                } break;
                case 3: {
                    LinIntExpr e(a, b);
                    (void)e;
                } break;
                default:
                    return false;
                }
                unsigned long long checks = Support::FailPoint::count();
                Support::FailPoint::reset();
                return saw_failure && (checks > 0) && (LinIntExpr::fault_live_allocations() == 0);
            } catch (const MemoryExhausted&) {
                Support::FailPoint::reset();
                saw_failure = true;
                if (LinIntExpr::fault_live_allocations() != 0)
                    return false;
            } catch (...) {
                Support::FailPoint::reset();
                return false;
            }
        }
        return false;
    }

    static bool
    minimodel_linear_sum_heap_failures_release_nodes() {
        for (int kind = 0; kind < 4; kind++)
            if (!linear_sum_constructor_heap_failures_release_nodes(kind))
                return false;
        return true;
    }

#ifdef GECODE_HAS_FLOAT_VARS
    static bool
    minimodel_float_heap_failures_are_recoverable() {
        FaultScope scope;
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 32; budget++) {
            Support::FailPoint::reset();
            try {
                MiniModelSpace home;
                FloatVarArgs x(home, 4, 0.0, 3.0);
                Support::FailPoint::fail_after(Phase::Heap, budget);
                {
                    LinFloatExpr e = min(x);
                    (void)e;
                }
                unsigned long long checks = Support::FailPoint::count();
                Support::FailPoint::reset();
                return saw_failure && (checks > 0);
            } catch (const MemoryExhausted&) {
                Support::FailPoint::reset();
                saw_failure = true;
            } catch (...) {
                Support::FailPoint::reset();
                return false;
            }
        }
        return false;
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    static bool
    minimodel_set_heap_failures_are_recoverable() {
        FaultScope scope;
        bool saw_failure = false;
        for (unsigned long long budget = 0; budget < 32; budget++) {
            Support::FailPoint::reset();
            try {
                MiniModelSpace home;
                SetVarArgs x(home, 4, IntSet::empty, 1, 1);
                Support::FailPoint::fail_after(Phase::Heap, budget);
                {
                    SetExpr e = set_union(x);
                    (void)e;
                }
                unsigned long long checks = Support::FailPoint::count();
                Support::FailPoint::reset();
                return saw_failure && (checks > 0);
            } catch (const MemoryExhausted&) {
                Support::FailPoint::reset();
                saw_failure = true;
            } catch (...) {
                Support::FailPoint::reset();
                return false;
            }
        }
        return false;
    }
#endif

    static bool
    dispose_notice_initial_failure_does_not_dispose_actor() {
        FaultScope scope;
        NoticeDisposeActor::disposed = 0;
        Support::FailPoint::reset();
        Support::FailPoint::fail_after(Phase::SpaceDisposeNoticeArray, 0);
        try {
            NoticeDisposeSpace s;
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
            return NoticeDisposeActor::disposed == 0;
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
    }

    static bool
    dispose_notice_resize_failure_does_not_dispose_unregistered_actor() {
        FaultScope scope;
        NoticeDisposeActor::disposed = 0;
        Support::FailPoint::reset();
        try {
            NoticeDisposeSpace s(4, true);
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
            return NoticeDisposeActor::disposed == 4;
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
    }

    static bool
    minimodel_failure_releases_default_nodes() {
        FaultScope scope;
        LinIntExpr::fault_reset_allocations();
        Support::FailPoint::reset();
        try {
            MiniModelSpace home;
            IntVarArgs x(home, 2, 0, 1);
            Support::FailPoint::fail_after(Phase::MiniModel, 1);
            LinIntExpr e = min(x);
            (void)e;
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
            return LinIntExpr::fault_live_allocations() == 0;
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
    }

#ifdef GECODE_HAS_THREADS
    /// Space with two solutions whose portfolio hub keeps its branchers
    class PortfolioSpace : public Space {
    public:
        static int live;
        IntVar x;
        PortfolioSpace() : x(*this, 0, 1) {
            branch(*this, x, INT_VAL_MIN());
            live++;
        }
        PortfolioSpace(PortfolioSpace& s) : Space(s) {
            x.update(*this, s.x);
            live++;
        }
        ~PortfolioSpace() override {
            live--;
        }
        Space*
        copy() override {
            return new PortfolioSpace(*this);
        }
        void
        hub(HubContext&) override {}
    };

    int PortfolioSpace::live = 0;

    /// A parallel DFS that cannot start all its workers stops the started ones
    static bool
    parallel_dfs_launch_failure() {
        FaultScope scope;
        PortfolioSpace root;
        Search::Options o;
        o.threads = 2;
        // Start the thread that holds the wait mutex of parallel engines
        delete dfs(&root, o);
        // The first worker starts, the second does not
        Support::FailPoint::fail_after(Phase::ThreadLaunch, 1);
        try {
            DFS<PortfolioSpace> e(&root, o);
            return false;
        } catch (const MemoryExhausted&) {
            // Expected
        }
        // The started worker has terminated and deleted its copy of the root
        return PortfolioSpace::live == 1;
    }

    class ParallelDFSLaunchFailure : public Base {
    public:
        ParallelDFSLaunchFailure() : Base("Fault::Search::ParallelDFSLaunchFailure") {}
        bool
        run() override {
            return parallel_dfs_launch_failure();
        }
    };

    ParallelDFSLaunchFailure parallel_dfs_launch_failure_test;

    /// A parallel portfolio reports an asset it cannot start and stays usable
    static bool
    portfolio_launch_failure() {
        FaultScope scope;
        PortfolioSpace root;
        Search::Options o;
        o.assets = 3;
        o.threads = 3;
        PBS<PortfolioSpace, DFS> pbs(&root, o);
        // The first asset starts, the second does not
        Support::FailPoint::fail_after(Phase::ThreadLaunch, 1);
        try {
            delete pbs.next();
            return false;
        } catch (const MemoryExhausted&) {
            // Expected
        }
        Support::FailPoint::reset();
        // The portfolio reports the failure again, its destructor then waits
        // only for the asset that started
        try {
            delete pbs.next();
            return false;
        } catch (const MemoryExhausted&) {
            // Expected
        }
        return true;
    }

    class PortfolioLaunchFailure : public Base {
    public:
        PortfolioLaunchFailure() : Base("Fault::Search::PortfolioLaunchFailure") {}
        bool
        run() override {
            return portfolio_launch_failure();
        }
    };

    PortfolioLaunchFailure portfolio_launch_failure_test;
#endif

    class FaultBoolMisc : public BoolExpr::Misc {
    public:
        static int disposed;

        FaultBoolMisc() = default;
        ~FaultBoolMisc() override {
            disposed++;
        }
        void
        post(Home, BoolVar, bool, const IntPropLevels&) override {}
    };

    int FaultBoolMisc::disposed = 0;

    static bool
    minimodel_heap_failure_releases_bool_misc() {
        FaultScope scope;
        FaultBoolMisc::disposed = 0;
        FaultBoolMisc* m = new FaultBoolMisc;
        Support::FailPoint::reset();
        Support::FailPoint::fail_after(Phase::Heap, 0);
        try {
            BoolExpr b(m);
            (void)b;
            Support::FailPoint::reset();
            return false;
        } catch (const MemoryExhausted&) {
            Support::FailPoint::reset();
            return FaultBoolMisc::disposed == 1;
        } catch (...) {
            Support::FailPoint::reset();
            return false;
        }
    }

    class MiniModelDefaultNodes : public Base {
    public:
        MiniModelDefaultNodes() : Base("Fault::MiniModel::DefaultNodes") {}
        bool
        run() override {
            return minimodel_failure_releases_default_nodes();
        }
    };

    class DisposeNoticeArray : public Base {
    public:
        DisposeNoticeArray() : Base("Fault::Dispose::NoticeArray") {}
        bool
        run() override {
            return dispose_notice_initial_failure_does_not_dispose_actor();
        }
    };

    class DisposeNoticeArrayResize : public Base {
    public:
        DisposeNoticeArrayResize() : Base("Fault::Dispose::NoticeArrayResize") {}
        bool
        run() override {
            return dispose_notice_resize_failure_does_not_dispose_unregistered_actor();
        }
    };

    class CloneDisposalArray : public Base {
    public:
        CloneDisposalArray() : Base("Fault::Clone::DisposalArray") {}
        bool
        run() override {
            return clone_after_failed_disposal_array();
        }
    };

    class CloneDerivedSpaceUpdate : public Base {
    public:
        CloneDerivedSpaceUpdate() : Base("Fault::Clone::DerivedSpaceUpdate") {}
        bool
        run() override {
            return clone_after_failed_derived_update();
        }
    };

    class HeapAllocation : public Base {
    public:
        HeapAllocation() : Base("Fault::Heap::Allocation") {}
        bool
        run() override {
            return heap_allocation_failpoint_throws();
        }
    };

    class HeapReallocation : public Base {
    public:
        HeapReallocation() : Base("Fault::Heap::Reallocation") {}
        bool
        run() override {
            return heap_reallocation_failpoint_throws();
        }
    };

    class SpaceMemoryHeapFailure : public Base {
    public:
        SpaceMemoryHeapFailure() : Base("Fault::Space::MemoryHeapFailure") {}
        bool
        run() override {
            return space_memory_is_unique_after_heap_failure();
        }
    };

    class CloneHeapFailures : public Base {
    public:
        CloneHeapFailures() : Base("Fault::Clone::HeapFailures") {}
        bool
        run() override {
            return clone_heap_failures_recover_source();
        }
    };

    class BranchActionHeapFailures : public Base {
    public:
        BranchActionHeapFailures() : Base("Fault::Branch::ActionHeapFailures") {}
        bool
        run() override {
            return branch_post_heap_failures_are_recoverable(HeapBrancher::Action);
        }
    };

    class BranchChbHeapFailures : public Base {
    public:
        BranchChbHeapFailures() : Base("Fault::Branch::ChbHeapFailures") {}
        bool
        run() override {
            return branch_post_heap_failures_are_recoverable(HeapBrancher::Chb);
        }
    };

    class BranchLastConflictHeapFailures : public Base {
    public:
        BranchLastConflictHeapFailures() : Base("Fault::Branch::LastConflictHeapFailures") {}
        bool
        run() override {
            return branch_post_heap_failures_are_recoverable(HeapBrancher::LastConflict);
        }
    };

    class BABConstrainHeapFailures : public Base {
    public:
        BABConstrainHeapFailures() : Base("Fault::Search::BABConstrainHeapFailures") {}
        bool
        run() override {
            return constrain_heap_failures_keep_incumbent(Incumbent::BAB);
        }
    };

    class RBSConstrainHeapFailures : public Base {
    public:
        RBSConstrainHeapFailures() : Base("Fault::Search::RBSConstrainHeapFailures") {}
        bool
        run() override {
            return constrain_heap_failures_keep_incumbent(Incumbent::RBS);
        }
    };

    class DeepSearchHeapFailures : public Base {
    public:
        DeepSearchHeapFailures() : Base("Fault::Search::DeepHeapFailures") {}
        bool
        run() override {
            return deep_search_heap_failures_release_path();
        }
    };

    class RBSBuildHeapFailures : public Base {
    public:
        RBSBuildHeapFailures() : Base("Fault::Search::RBSBuildHeapFailures") {}
        bool
        run() override {
            return rbs_build_heap_failures_delete_cutoff();
        }
    };

    class DfaHeapFailures : public Base {
    public:
        DfaHeapFailures() : Base("Fault::DFA::HeapFailures") {}
        bool
        run() override {
            return construction_heap_failures_are_recoverable(build_dfa);
        }
    };

    class TupleSetHeapFailures : public Base {
    public:
        TupleSetHeapFailures() : Base("Fault::TupleSet::HeapFailures") {}
        bool
        run() override {
            return construction_heap_failures_are_recoverable(build_tuple_set);
        }
    };

    class IntSetHeapFailures : public Base {
    public:
        IntSetHeapFailures() : Base("Fault::IntSet::HeapFailures") {}
        bool
        run() override {
            return int_set_heap_failures_release_object();
        }
    };

    class IntVarPairBuffer : public Base {
    public:
        IntVarPairBuffer() : Base("Fault::IntVar::PairBuffer") {}
        bool
        run() override {
            return int_var_pair_buffer_failures_are_recoverable() && int_var_dependent_tell_failure_keeps_domain();
        }
    };

    class MiniModelHeapFailures : public Base {
    public:
        MiniModelHeapFailures() : Base("Fault::MiniModel::HeapFailures") {}
        bool
        run() override {
            return minimodel_heap_failures_release_nodes();
        }
    };

    class MiniModelLinearSumHeapFailures : public Base {
    public:
        MiniModelLinearSumHeapFailures() : Base("Fault::MiniModel::LinearSumHeapFailures") {}
        bool
        run() override {
            return minimodel_linear_sum_heap_failures_release_nodes();
        }
    };

    class MiniModelBoolMiscHeapFailure : public Base {
    public:
        MiniModelBoolMiscHeapFailure() : Base("Fault::MiniModel::BoolMiscHeapFailure") {}
        bool
        run() override {
            return minimodel_heap_failure_releases_bool_misc();
        }
    };

#ifdef GECODE_HAS_FLOAT_VARS
    class MiniModelFloatHeapFailures : public Base {
    public:
        MiniModelFloatHeapFailures() : Base("Fault::MiniModel::FloatHeapFailures") {}
        bool
        run() override {
            return minimodel_float_heap_failures_are_recoverable();
        }
    };
#endif

#ifdef GECODE_HAS_SET_VARS
    class MiniModelSetHeapFailures : public Base {
    public:
        MiniModelSetHeapFailures() : Base("Fault::MiniModel::SetHeapFailures") {}
        bool
        run() override {
            return minimodel_set_heap_failures_are_recoverable();
        }
    };
#endif

    class ClonePropagatorCopy : public Base {
    public:
        ClonePropagatorCopy() : Base("Fault::Clone::PropagatorCopy") {}
        bool
        run() override {
            return clone_after_failed_copy(Phase::PropagatorCopy, 0) &&
                   clone_after_failed_copy(Phase::PropagatorCopy, 1);
        }
    };

    class CloneBrancherCopy : public Base {
    public:
        CloneBrancherCopy() : Base("Fault::Clone::BrancherCopy") {}
        bool
        run() override {
            return clone_after_failed_copy(Phase::BrancherCopy, 0) && clone_after_failed_copy(Phase::BrancherCopy, 1);
        }
    };

    class CloneAdvisorCopy : public Base {
    public:
        CloneAdvisorCopy() : Base("Fault::Clone::AdvisorCopy") {}
        bool
        run() override {
            return clone_after_failed_advisor_copy();
        }
    };

    class CloneDerivedSpaceCopy : public Base {
    public:
        CloneDerivedSpaceCopy() : Base("Fault::Clone::DerivedSpaceCopy") {}
        bool
        run() override {
            return expect_memory_exhausted(Phase::DerivedSpaceCopy, 0);
        }
    };

    class CloneLocalObjectCopy : public Base {
    public:
        CloneLocalObjectCopy() : Base("Fault::Clone::LocalObjectCopy") {}
        bool
        run() override {
            return clone_after_failed_local_object_copy();
        }
    };

    // Count inline engine instances across selector cloning and failed clones.
    class LiveRandom : public Support::SplitMix {
    public:
        static int live;
        /// Number of copies before one throws, or negative to never throw
        static int copies_before_failure;
        explicit LiveRandom(uint64_t seed = 1) : SplitMix(seed) {
            ++live;
        }
        LiveRandom(const LiveRandom& r) : SplitMix(r) {
            if (copies_before_failure == 0) {
                copies_before_failure = -1;
                throw MemoryExhausted();
            }
            if (copies_before_failure > 0)
                --copies_before_failure;
            ++live;
        }
        explicit LiveRandom(const SplitMix& r) : SplitMix(r) {
            ++live;
        }
        ~LiveRandom() {
            --live;
        }
        LiveRandom
        split(uint32_t a) const {
            return LiveRandom(SplitMix::split(a));
        }
    };
    int LiveRandom::live = 0;
    int LiveRandom::copies_before_failure = -1;

    class RandomSpace : public Space {
    public:
        using Random = RndGenerator<LiveRandom>;
        IntVarArray x;
        Random r;
        RandomSpace() : x(*this, 3, 0, 2), r(7) {
            IntVarArgs vars(x);
            ViewArray<Int::IntView> views(*this, vars);
            ViewSel<Int::IntView>* selectors[] = {new (*this) ViewSelRnd<Int::IntView, Random>(*this, r),
                                                  new (*this) ViewSelRnd<Int::IntView, Random>(*this, r)};
            using Values =
                ValSelCommit<Int::Branch::ValSelRnd<Int::IntView, Random>, Int::Branch::ValCommitEq<Int::IntView>>;
            auto* values = new (*this) Values(*this, INT_VAL_MIN(), r);
            post_view_value_brancher<Int::IntView, 2, int, 2>(*this, views, selectors, values, nullptr, nullptr);
            ThrowingBrancher::post(*this);
        }
        RandomSpace(RandomSpace& s) : Space(s), r(s.r) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new RandomSpace(*this);
        }
    };

    class RandomCloneFailures : public Base {
    public:
        RandomCloneFailures() : Base("Fault::Random::CloneFailures") {}
        bool
        run() override {
            FaultScope scope;
            {
                RandomSpace root;
                if (root.status() != SS_BRANCH)
                    return false;
                const auto state = root.r.state();
                const int live = LiveRandom::live;
                bool succeeded = false;
                for (unsigned int n = 0; n < 128 && !succeeded; ++n) {
                    Support::FailPoint::fail_after(Phase::Heap, n);
                    try {
                        std::unique_ptr<Space> copy(root.clone());
                        succeeded = true;
                    } catch (const MemoryExhausted&) {
                        // Expected
                    }
                    Support::FailPoint::reset();
                    if (LiveRandom::live != live || root.r.state() != state)
                        return false;
                }
                if (!succeeded)
                    return false;
                // Fail after a random brancher and its inline engines have been copied.
                Support::FailPoint::fail_after(Phase::BrancherCopy, 0);
                try {
                    std::unique_ptr<Space> copy(root.clone());
                    return false;
                } catch (const MemoryExhausted&) {
                    // Expected
                }
                Support::FailPoint::reset();
                if (LiveRandom::live != live || root.r.state() != state)
                    return false;
                // Fail inside each selector copy of the random brancher.
                for (int n = 0; n < 3; ++n) {
                    LiveRandom::copies_before_failure = n;
                    try {
                        std::unique_ptr<Space> copy(root.clone());
                        return false;
                    } catch (const MemoryExhausted&) {
                        // Expected
                    }
                    LiveRandom::copies_before_failure = -1;
                    if (LiveRandom::live != live || root.r.state() != state)
                        return false;
                }
                std::unique_ptr<Space> copy(root.clone());
            }
            return LiveRandom::live == 0;
        }
    } random_clone_failures;

    BABConstrainHeapFailures bab_constrain_heap_failures;
    RBSConstrainHeapFailures rbs_constrain_heap_failures;
    BranchActionHeapFailures branch_action_heap_failures;
    BranchChbHeapFailures branch_chb_heap_failures;
    BranchLastConflictHeapFailures branch_last_conflict_heap_failures;
    CloneDisposalArray clone_disposal_array;
    CloneDerivedSpaceUpdate clone_derived_space_update;
    CloneHeapFailures clone_heap_failures;
    DeepSearchHeapFailures deep_search_heap_failures;
    RBSBuildHeapFailures rbs_build_heap_failures;
    DfaHeapFailures dfa_heap_failures;
    DisposeNoticeArray dispose_notice_array;
    DisposeNoticeArrayResize dispose_notice_array_resize;
    HeapAllocation heap_allocation;
    HeapReallocation heap_reallocation;
    SpaceMemoryHeapFailure space_memory_heap_failure;
    IntSetHeapFailures int_set_heap_failures;
    IntVarPairBuffer int_var_pair_buffer;
    TupleSetHeapFailures tuple_set_heap_failures;
    MiniModelDefaultNodes minimodel_default_nodes;
    MiniModelBoolMiscHeapFailure minimodel_bool_misc_heap_failure;
    MiniModelHeapFailures minimodel_heap_failures;
#ifdef GECODE_HAS_FLOAT_VARS
    MiniModelFloatHeapFailures minimodel_float_heap_failures;
#endif
#ifdef GECODE_HAS_SET_VARS
    MiniModelSetHeapFailures minimodel_set_heap_failures;
#endif
    ClonePropagatorCopy clone_propagator_copy;
    CloneBrancherCopy clone_brancher_copy;
    CloneAdvisorCopy clone_advisor_copy;
    CloneDerivedSpaceCopy clone_derived_space_copy;
    CloneLocalObjectCopy clone_local_object_copy;
    MiniModelLinearSumHeapFailures minimodel_linear_sum_heap_failures;

} // namespace Test::Fault

// STATISTICS: test-fault
