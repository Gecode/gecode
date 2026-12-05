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

#include <atomic>
#include <utility>

namespace Gecode {

    /**
     * \defgroup TaskBranchLastConflict Last-conflict variable selection
     *
     * Branchers posted with a last-conflict variable selection (such as
     * INT_VAR_LAST_CONFLICT) first select a view whose alternative failed
     * recently and otherwise use the wrapped view selections.
     *
     * \ingroup TaskActor
     */
    //@{
    /**
     * \brief Conflict set of a brancher with last-conflict selection
     *
     * Holds up to \a k view positions whose alternatives failed most recently,
     * most recent first. Copies share the set across a brancher, its clones in
     * all threads, and its choices.
     *
     * Insertions take a lock; reads do not and may see a concurrent insertion
     * partly done.
     */
    class ConflictSet : public SharedHandle {
    protected:
        /// The shared positions
        class GECODE_VTABLE_EXPORT Storage : public SharedHandle::Object {
        public:
            /// Mutex to serialize insertions
            Support::Mutex m;
            /// Maximal number of positions
            int k;
            /// Positions, most recent first, followed by -1 for each empty entry
            std::atomic<int>* pos;
            /// Initialize as empty for at most \a k positions
            Storage(int k);
            /// Delete positions
            GECODE_KERNEL_EXPORT ~Storage() override;
        };
        /// Return the shared positions
        Storage& object() const;

    public:
        /// Initialize as empty for at most \a k positions
        GECODE_KERNEL_EXPORT explicit ConflictSet(int k);
        /// Return maximal number of positions
        int size() const;
        /// Return the \a i-th most recent position, or -1 if there is none
        int operator[](int i) const;
        /// Make \a p the most recent position
        GECODE_KERNEL_EXPORT void add(int p) const noexcept;
    };

    /// %Choice that adds its position to a conflict set when an alternative fails
    template <class Val>
    class GECODE_VTABLE_EXPORT LastConflictChoice : public PosValChoice<Val> {
    private:
        /// The conflict set
        ConflictSet cs;

    public:
        /// Initialize for brancher \a b, conflict set \a cs, position \a p, and value \a n
        LastConflictChoice(const Brancher& b, const ConflictSet& cs, const Pos& p, const Val& n);
        /// Add the position to the conflict set
        void alternative_failed(unsigned int a) const noexcept override;
    };

    /**
     * \brief %Brancher by view and value selection with last-conflict selection
     *
     * Selects the most recent unassigned view in the conflict set that passes
     * the filter, or falls back to the view selections. Branches on the
     * selected view as ViewValBrancher does.
     */
    template <class View, int n, class Val, class Filter, class Print>
    class LastConflictBrancher : public ViewValBrancher<View, n, Val, 2, Filter, Print> {
    protected:
        using ViewBrancher<View, Filter, n>::x;
        using ViewBrancher<View, Filter, n>::start;
        using ViewBrancher<View, Filter, n>::f;
        using ViewValBrancher<View, n, Val, 2, Filter, Print>::vsc;
        /// The corresponding variable
        using Var = View::VarType;
        /// Shared conflict set
        ConflictSet cs;
        /// Return position of the most recent selectable view in the conflict set, or -1
        int conflict(const Space& home) const;
        /// Constructor for cloning \a b
        LastConflictBrancher(Space& home, LastConflictBrancher& b);
        /// Constructor for creation
        LastConflictBrancher(Home home, ViewArray<View>& x, ViewSel<View>* vs[n], ValSelCommitBase<View, Val>* vsc,
                             const ConflictSet& cs, BranchFilter<Var> bf, VarValPrint<Var, Val> vvp);

    public:
        /// Return choice
        const Choice* choice(Space& home) override;
        /// Return choice
        const Choice* choice(const Space& home, Archive& e) override;
        /// Perform cloning
        Actor* copy(Space& home) override;
        /// Delete brancher and return its size
        size_t dispose(Space& home) override;
        /// Post brancher with a new conflict set for at most \a k views
        static void post(Home home, ViewArray<View>& x, ViewSel<View>* vs[n], ValSelCommitBase<View, Val>* vsc, int k,
                         BranchFilter<Var> bf, VarValPrint<Var, Val> vvp);
    };

    /**
     * \brief Post binary view-value brancher
     *
     * Uses last-conflict selection over at most \a k views if \a k > 0, and
     * otherwise posts a ViewValBrancher.
     */
    template <class View, int n, class Val>
    void post_binary_brancher(Home home, ViewArray<View>& x, ViewSel<View>* vs[n], ValSelCommitBase<View, Val>* vsc,
                              int k, BranchFilter<typename View::VarType> bf,
                              VarValPrint<typename View::VarType, Val> vvp);

    /// Throw UnsupportedLastConflict at \a l if a selection after the first in \a vars uses last-conflict
    template <class VarBranch>
    void check_last_conflict_tie_break(const TieBreak<VarBranch>& vars, const char* l);
    //@}

    /*
     * Conflict set
     *
     */
    forceinline
    ConflictSet::Storage::Storage(int k0)
        : k(k0), pos(heap.alloc<std::atomic<int>>(k0)) {
        for (int i = 0; i < k; i++)
            pos[i].store(-1, std::memory_order_relaxed);
    }
    forceinline ConflictSet::Storage&
    ConflictSet::object() const {
        return static_cast<Storage&>(*SharedHandle::object());
    }
    forceinline int
    ConflictSet::size() const {
        return object().k;
    }
    forceinline int
    ConflictSet::operator[](int i) const {
        assert((i >= 0) && (i < size()));
        return object().pos[i].load(std::memory_order_relaxed);
    }

    /*
     * Choice adding its position to a conflict set
     *
     */
    template <class Val>
    forceinline
    LastConflictChoice<Val>::LastConflictChoice(const Brancher& b, const ConflictSet& cs0, const Pos& p, const Val& n)
        : PosValChoice<Val>(b, 2, p, n), cs(cs0) {}

    template <class Val>
    void
    LastConflictChoice<Val>::alternative_failed(unsigned int) const noexcept {
        cs.add(this->pos().pos);
    }

    /*
     * Brancher with last-conflict selection
     *
     */
    template <class View, int n, class Val, class Filter, class Print>
    forceinline
    LastConflictBrancher<View, n, Val, Filter, Print>::LastConflictBrancher(
        Home home, ViewArray<View>& x, ViewSel<View>* vs[n], ValSelCommitBase<View, Val>* vsc, const ConflictSet& cs0,
        BranchFilter<Var> bf, VarValPrint<Var, Val> vvp)
        : ViewValBrancher<View, n, Val, 2, Filter, Print>(home, x, vs, vsc, std::move(bf), std::move(vvp)), cs(cs0) {
        home.notice(*this, AP_DISPOSE, true);
    }

    template <class View, int n, class Val, class Filter, class Print>
    forceinline void
    LastConflictBrancher<View, n, Val, Filter, Print>::post(Home home, ViewArray<View>& x, ViewSel<View>* vs[n],
                                                            ValSelCommitBase<View, Val>* vsc, int k,
                                                            BranchFilter<Var> bf, VarValPrint<Var, Val> vvp) {
        ConflictSet cs(k);
        (void)new (home)
            LastConflictBrancher<View, n, Val, Filter, Print>(home, x, vs, vsc, cs, std::move(bf), std::move(vvp));
    }

    template <class View, int n, class Val, class Filter, class Print>
    forceinline
    LastConflictBrancher<View, n, Val, Filter, Print>::LastConflictBrancher(Space& home, LastConflictBrancher& b)
        : ViewValBrancher<View, n, Val, 2, Filter, Print>(home, b), cs(b.cs) {}

    template <class View, int n, class Val, class Filter, class Print>
    Actor*
    LastConflictBrancher<View, n, Val, Filter, Print>::copy(Space& home) {
        return new (home) LastConflictBrancher<View, n, Val, Filter, Print>(home, *this);
    }

    template <class View, int n, class Val, class Filter, class Print>
    forceinline int
    LastConflictBrancher<View, n, Val, Filter, Print>::conflict(const Space& home) const {
        for (int i = 0; i < cs.size(); i++) {
            const int j = cs[i];
            if (j < 0)
                break;
            // Views before start are assigned or rejected by the filter
            if ((j >= start) && !x[j].assigned() && f(home, x[j], j))
                return j;
        }
        return -1;
    }

    template <class View, int n, class Val, class Filter, class Print>
    const Choice*
    LastConflictBrancher<View, n, Val, Filter, Print>::choice(Space& home) {
        const int j = conflict(home);
        const Pos p = (j >= 0) ? Pos(j) : ViewBrancher<View, Filter, n>::pos(home);
        return new LastConflictChoice<Val>(*this, cs, p, vsc->val(home, x[p.pos], p.pos));
    }

    template <class View, int n, class Val, class Filter, class Print>
    const Choice*
    LastConflictBrancher<View, n, Val, Filter, Print>::choice(const Space&, Archive& e) {
        int p;
        e >> p;
        Val v;
        e >> v;
        return new LastConflictChoice<Val>(*this, cs, p, v);
    }

    template <class View, int n, class Val, class Filter, class Print>
    size_t
    LastConflictBrancher<View, n, Val, Filter, Print>::dispose(Space& home) {
        home.ignore(*this, AP_DISPOSE, true);
        cs.~ConflictSet();
        (void)ViewValBrancher<View, n, Val, 2, Filter, Print>::dispose(home);
        return sizeof(LastConflictBrancher<View, n, Val, Filter, Print>);
    }

    template <class View, int n, class Val>
    forceinline void
    post_binary_brancher(Home home, ViewArray<View>& x, ViewSel<View>* vs[n], ValSelCommitBase<View, Val>* vsc, int k,
                         BranchFilter<typename View::VarType> bf, VarValPrint<typename View::VarType, Val> vvp) {
        if (k == 0) {
            post_view_value_brancher<View, n, Val, 2>(home, x, vs, vsc, std::move(bf), std::move(vvp));
        } else if (bf) {
            if (vvp)
                LastConflictBrancher<View, n, Val, BrancherFilter<View>, BrancherPrint<View, Val>>::post(
                    home, x, vs, vsc, k, std::move(bf), std::move(vvp));
            else
                LastConflictBrancher<View, n, Val, BrancherFilter<View>, BrancherNoPrint<View, Val>>::post(
                    home, x, vs, vsc, k, std::move(bf), std::move(vvp));
        } else {
            if (vvp)
                LastConflictBrancher<View, n, Val, BrancherNoFilter<View>, BrancherPrint<View, Val>>::post(
                    home, x, vs, vsc, k, std::move(bf), std::move(vvp));
            else
                LastConflictBrancher<View, n, Val, BrancherNoFilter<View>, BrancherNoPrint<View, Val>>::post(
                    home, x, vs, vsc, k, std::move(bf), std::move(vvp));
        }
    }

    template <class VarBranch>
    forceinline void
    check_last_conflict_tie_break(const TieBreak<VarBranch>& vars, const char* l) {
        if ((vars.b.last_conflict() > 0) || (vars.c.last_conflict() > 0) || (vars.d.last_conflict() > 0))
            throw UnsupportedLastConflict(l);
    }

} // namespace Gecode

// STATISTICS: kernel-branch
