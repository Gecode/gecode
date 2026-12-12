/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2009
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

#include <algorithm>

namespace Gecode::Int::Unary {

    /**
     * \brief Compute in \a lct the not-last bounds for the tasks \a t
     *
     * The tasks \a t must be sorted by increasing latest completion time
     * and \a q iterates the mandatory tasks by increasing latest start
     * time. Tasks with equal latest completion or start times receive
     * bounds that do not depend on their order in \a t, so the bounds are a
     * function of the task domains alone.
     */
    template <class TaskView, class Iter>
    forceinline void
    not_last_bounds(Region& r, TaskViewArray<TaskView>& t, Iter& q, int* lct) {
        OmegaTree<TaskView> o(r, t);
        int* tied = r.alloc<int>(t.size());

        for (int i = 0; i < t.size(); i++)
            lct[i] = t[i].lct();

        // The inserted task with the largest latest start time
        int j = -1;
        for (int i = 0; i < t.size(); i++) {
            while (q() && (t[i].lct() > t[q.task()].lst())) {
                // Insert all tasks with the same latest start time at once
                int lst = t[q.task()].lst();
                bool precedes_inserted = (j >= 0) && (o.ect() > lst);
                int n = 0;
                while (q() && (t[q.task()].lst() == lst)) {
                    tied[n++] = q.task();
                    o.insert(q.task());
                    ++q;
                }
                for (int k = 0; k < n; k++)
                    if (precedes_inserted)
                        lct[tied[k]] = std::min(lct[tied[k]], t[j].lst());
                    else if ((n > 1) && (o.ect(tied[k]) > lst))
                        lct[tied[k]] = std::min(lct[tied[k]], lst);
                j = tied[n - 1];
            }
            if ((j >= 0) && (o.ect(i) > t[i].lst()))
                lct[i] = std::min(lct[i], t[j].lst());
        }
    }

    template <class ManTaskView>
    forceinline ExecStatus
    not_last(Space& home, TaskViewArray<ManTaskView>& t) {
        sort<ManTaskView, STO_LCT, true>(t);

        Region r;

        TaskViewIter<ManTaskView, STO_LST, true> q(r, t);
        int* lct = r.alloc<int>(t.size());
        not_last_bounds(r, t, q, lct);

        for (int i = 0; i < t.size(); i++)
            GECODE_ME_CHECK(t[i].lct(home, lct[i]));

        return ES_OK;
    }

    template <class ManTask>
    ExecStatus
    not_first_not_last(Space& home, TaskArray<ManTask>& t) {
        TaskViewArray<typename TaskTraits<ManTask>::TaskViewFwd> f(t);
        GECODE_ES_CHECK(not_last(home, f));
        TaskViewArray<typename TaskTraits<ManTask>::TaskViewBwd> b(t);
        return not_last(home, b);
    }

    template <class OptTaskView, class PL>
    forceinline ExecStatus
    not_last(Space& home, Propagator& p, TaskViewArray<OptTaskView>& t) {
        sort<OptTaskView, STO_LCT, true>(t);

        Region r;

        ManTaskViewIter<OptTaskView, STO_LST, true> q(r, t);
        int* lct = r.alloc<int>(t.size());
        not_last_bounds(r, t, q, lct);

        {
            int n = t.size();
            for (int i = n; i--;)
                if (t[i].mandatory()) {
                    GECODE_ME_CHECK(t[i].lct(home, lct[i]));
                } else if (lct[i] < t[i].ect()) {
                    GECODE_ME_CHECK(t[i].excluded(home));
                    t[i].cancel(home, p, PL::pc);
                    t[i] = t[--n];
                    // Shrink at once, so that a failing tell leaves each task listed once
                    t.size(n);
                }
        }

        return (t.size() < 2) ? home.ES_SUBSUMED(p) : ES_OK;
    }

    template <class OptTask, class PL>
    ExecStatus
    not_first_not_last(Space& home, Propagator& p, TaskArray<OptTask>& t) {
        TaskViewArray<typename TaskTraits<OptTask>::TaskViewFwd> f(t);
        GECODE_ES_CHECK((not_last<typename TaskTraits<OptTask>::TaskViewFwd, PL>(home, p, f)));
        TaskViewArray<typename TaskTraits<OptTask>::TaskViewBwd> b(t);
        return not_last<typename TaskTraits<OptTask>::TaskViewBwd, PL>(home, p, b);
    }

} // namespace Gecode::Int::Unary

// STATISTICS: int-prop
