/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2012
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

namespace Gecode {

    /**
     * \defgroup TaskBranchViewVal Generic brancher based on view and value selection
     *
     * Implements view-based brancher for an array of views and value.
     * \ingroup TaskActor
     */

    //@{
    /// %Choice storing position and value
    template <class Val>
    class GECODE_VTABLE_EXPORT PosValChoice : public PosChoice {
    private:
        /// Value to assign to
        const Val _val;

    public:
        /// Initialize choice for brancher \a b, number of alternatives \a a, position \a p, and value \a n
        PosValChoice(const Brancher& b, unsigned int a, const Pos& p, const Val& n);
        const Val& val() const;
        /// Archive into \a e
        void archive(Archive& e) const override;
    };

    /// View-value no-good literal
    template <class View, class Val, PropCond pc>
    class ViewValNGL : public NGL {
    protected:
        /// The stored view
        View x;
        /// The stored value
        Val n;

    public:
        /// Initialize for propagator \a p with view \a x and value \a n
        ViewValNGL(Space& home, View x, Val n);
        /// Constructor for cloning \a ngl
        ViewValNGL(Space& home, ViewValNGL& ngl);
        /// Create subscription for no-good literal
        void subscribe(Space& home, Propagator& p) override;
        /// Cancel subscription for no-good literal
        void cancel(Space& home, Propagator& p) override;
        /// Schedule propagator \a p
        void reschedule(Space& home, Propagator& p) override;
        /// Dispose
        size_t dispose(Space& home) override;
    };

    /**
     * \brief Generic brancher by view and value selection
     *
     * Implements view-based branching for an array of views (of type
     * \a View) and value (of type \a Val).
     *
     */
    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    class ViewValBrancher : public ViewBrancher<View, Filter, n> {
    protected:
        using ViewBrancher<View, Filter, n>::vs;
        using ViewBrancher<View, Filter, n>::x;
        using ViewBrancher<View, Filter, n>::f;
        /// The corresponding variable
        using Var = View::VarType;
        /// Value selection and commit object
        ValSelCommitBase<View, Val>* vsc;
        /// Print function
        Print p;
        /// Constructor for cloning \a b
        ViewValBrancher(Space& home, ViewValBrancher& b);
        /// Constructor for creation
        ViewValBrancher(Home home, ViewArray<View>& x, ViewSel<View>* vs[n], ValSelCommitBase<View, Val>* vsc,
                        BranchFilter<Var> bf, VarValPrint<Var, Val> vvp);

    public:
        /// Return choice
        const Choice* choice(Space& home) override;
        /// Return choice
        const Choice* choice(const Space& home, Archive& e) override;
        /// Perform commit for choice \a c and alternative \a b
        ExecStatus commit(Space& home, const Choice& c, unsigned int b) override;
        /// Split the state of every view and value selector for \a b
        void random_split(unsigned int b) override;
        /// Create no-good literal for choice \a c and alternative \a b
        NGL* ngl(Space& home, const Choice& c, unsigned int b) const override;
        /**
         * \brief Print branch for choice \a c and alternative \a b
         *
         * Prints an explanation of the alternative \a b of choice \a c
         * on the stream \a o.
         *
         */
        void print(const Space& home, const Choice& c, unsigned int b, std::ostream& o) const override;
        /// Perform cloning
        Actor* copy(Space& home) override;
        /// Delete brancher and return its size
        size_t dispose(Space& home) override;
        /// Brancher post function
        static void post(Home home, ViewArray<View>& x, ViewSel<View>* vs[n], ValSelCommitBase<View, Val>* vsc,
                         BranchFilter<Var> bf, VarValPrint<Var, Val> vvp);
    };

    /// Post view value brancher
    template <class View, int n, class Val, unsigned int a>
    void post_view_value_brancher(Home home, ViewArray<View>& x, ViewSel<View>* vs[n], ValSelCommitBase<View, Val>* vsc,
                                  BranchFilter<typename View::VarType> bf,
                                  VarValPrint<typename View::VarType, Val> vvp);

    /**
     * \brief Selectors created for a brancher that is not yet posted
     *
     * Disposes the view selectors and the value selection-commit object it
     * holds unless release() is called. Call release() right after posting
     * the brancher that takes them, so an exception while creating them or
     * posting the brancher does not leak them. A brancher constructor that
     * throws must not have registered for disposal.
     */
    template <class View, int n, class Val>
    class BranchSelectors {
    private:
        /// The space the selectors are allocated in
        Space& home;

    public:
        /// View selectors, null until created
        ViewSel<View>* vs[n] = {};
        /// Value selection-commit object, null until created
        ValSelCommitBase<View, Val>* vsc = nullptr;
        /// Initialize without selectors in \a home
        explicit BranchSelectors(Space& home);
        BranchSelectors(const BranchSelectors&) = delete;
        BranchSelectors& operator=(const BranchSelectors&) = delete;
        /// Leave the selectors to the brancher that has taken them
        void release();
        /// Dispose the selectors that have not been released
        ~BranchSelectors();
    };
    //@}

    /*
     * %Choice with position and value
     *
     */
    template <class Val>
    forceinline
    PosValChoice<Val>::PosValChoice(const Brancher& b, unsigned int a, const Pos& p, const Val& n)
        : PosChoice(b, a, p), _val(n) {}

    template <class Val>
    forceinline const Val&
    PosValChoice<Val>::val() const {
        return _val;
    }

    template <class Val>
    forceinline void
    PosValChoice<Val>::archive(Archive& e) const {
        PosChoice::archive(e);
        e << _val;
    }

    /*
     * View-value no-good literal
     *
     */
    template <class View, class Val, PropCond pc>
    forceinline
    ViewValNGL<View, Val, pc>::ViewValNGL(Space& home, View x0, Val n0)
        : NGL(home), x(x0), n(n0) {}

    template <class View, class Val, PropCond pc>
    forceinline
    ViewValNGL<View, Val, pc>::ViewValNGL(Space& home, ViewValNGL& ngl)
        : NGL(home, ngl), n(ngl.n) {
        x.update(home, ngl.x);
    }

    template <class View, class Val, PropCond pc>
    void
    ViewValNGL<View, Val, pc>::subscribe(Space& home, Propagator& p) {
        x.subscribe(home, p, pc);
    }

    template <class View, class Val, PropCond pc>
    void
    ViewValNGL<View, Val, pc>::cancel(Space& home, Propagator& p) {
        x.cancel(home, p, pc);
    }

    template <class View, class Val, PropCond pc>
    void
    ViewValNGL<View, Val, pc>::reschedule(Space& home, Propagator& p) {
        x.reschedule(home, p, pc);
    }

    template <class View, class Val, PropCond pc>
    size_t
    ViewValNGL<View, Val, pc>::dispose(Space& home) {
        (void)NGL::dispose(home);
        return sizeof(*this);
    }

    /*
     * Generic brancher based on variable/value selection
     *
     */
    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    forceinline
    ViewValBrancher<View, n, Val, a, Filter, Print>::ViewValBrancher(Home home, ViewArray<View>& x,
                                                                     ViewSel<View>* vs[n],
                                                                     ValSelCommitBase<View, Val>* vsc0,
                                                                     BranchFilter<Var> bf, VarValPrint<Var, Val> vvp)
        : ViewBrancher<View, Filter, n>(home, x, vs, std::move(bf)), vsc(vsc0), p(std::move(vvp)) {
        vsc->random_split(this->id());
        vsc->random_split(0U);
        // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.rand): a member random(), not the C library function
        this->random_state = this->random_state || vsc->random();
        if (vsc->notice() || f.notice() || p.notice())
            home.notice(*this, AP_DISPOSE, true);
    }

    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    forceinline void
    ViewValBrancher<View, n, Val, a, Filter, Print>::post(Home home, ViewArray<View>& x, ViewSel<View>* vs[n],
                                                          ValSelCommitBase<View, Val>* vsc, BranchFilter<Var> bf,
                                                          VarValPrint<Var, Val> vvp) {
        (void)new (home)
            ViewValBrancher<View, n, Val, a, Filter, Print>(home, x, vs, vsc, std::move(bf), std::move(vvp));
    }

    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    forceinline
    ViewValBrancher<View, n, Val, a, Filter, Print>::ViewValBrancher(Space& home, ViewValBrancher& b)
        : ViewBrancher<View, Filter, n>(home, b), vsc(nullptr), p(b.p) {
        try {
            vsc = b.vsc->copy(home);
        } catch (...) {
            // A failed clone cannot dispose a brancher that was never constructed.
            for (int i = 0; i < n; i++)
                vs[i]->dispose(home);
            throw;
        }
    }

    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    Actor*
    ViewValBrancher<View, n, Val, a, Filter, Print>::copy(Space& home) {
        return new (home) ViewValBrancher<View, n, Val, a, Filter, Print>(home, *this);
    }

    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    const Choice*
    ViewValBrancher<View, n, Val, a, Filter, Print>::choice(Space& home) {
        Pos p = ViewBrancher<View, Filter, n>::pos(home);
        View v = ViewBrancher<View, Filter, n>::view(p);
        return new PosValChoice<Val>(*this, a, p, vsc->val(home, v, p.pos));
    }

    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    const Choice*
    ViewValBrancher<View, n, Val, a, Filter, Print>::choice(const Space& home, Archive& e) {
        (void)home;
        int p;
        e >> p;
        Val v;
        e >> v;
        return new PosValChoice<Val>(*this, a, p, v);
    }

    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    ExecStatus
    ViewValBrancher<View, n, Val, a, Filter, Print>::commit(Space& home, const Choice& c, unsigned int b) {
        const PosValChoice<Val>& pvc = static_cast<const PosValChoice<Val>&>(c);
        if (this->random_state)
            random_split(b);
        return me_failed(vsc->commit(home, b, ViewBrancher<View, Filter, n>::view(pvc.pos()), pvc.pos().pos, pvc.val()))
                   ? ES_FAILED
                   : ES_OK;
    }

    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    void
    ViewValBrancher<View, n, Val, a, Filter, Print>::random_split(unsigned int b) {
        ViewBrancher<View, Filter, n>::random_split(b);
        vsc->random_split(b);
    }

    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    NGL*
    ViewValBrancher<View, n, Val, a, Filter, Print>::ngl(Space& home, const Choice& c, unsigned int b) const {
        const PosValChoice<Val>& pvc = static_cast<const PosValChoice<Val>&>(c);
        return vsc->ngl(home, b, ViewBrancher<View, Filter, n>::view(pvc.pos()), pvc.val());
    }

    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    void
    ViewValBrancher<View, n, Val, a, Filter, Print>::print(const Space& home, const Choice& c, unsigned int b,
                                                           std::ostream& o) const {
        const PosValChoice<Val>& pvc = static_cast<const PosValChoice<Val>&>(c);
        View xi = ViewBrancher<View, Filter, n>::view(pvc.pos());
        if (p)
            p(home, *this, b, xi, pvc.pos().pos, pvc.val(), o);
        else
            vsc->print(home, b, xi, pvc.pos().pos, pvc.val(), o);
    }

    template <class View, int n, class Val, unsigned int a, class Filter, class Print>
    forceinline size_t
    ViewValBrancher<View, n, Val, a, Filter, Print>::dispose(Space& home) {
        if (vsc->notice() || f.notice() || p.notice())
            home.ignore(*this, AP_DISPOSE, true);
        p.dispose(home);
        vsc->dispose(home);
        (void)ViewBrancher<View, Filter, n>::dispose(home);
        return sizeof(ViewValBrancher<View, n, Val, a, Filter, Print>);
    }

    template <class View, int n, class Val, unsigned int a>
    forceinline void
    post_view_value_brancher(Home home, ViewArray<View>& x, ViewSel<View>* vs[n], ValSelCommitBase<View, Val>* vsc,
                             BranchFilter<typename View::VarType> bf, VarValPrint<typename View::VarType, Val> vvp) {
        if (bf) {
            if (vvp) {
                ViewValBrancher<View, n, Val, a, BrancherFilter<View>, BrancherPrint<View, Val>>::post(
                    home, x, vs, vsc, std::move(bf), std::move(vvp));
            } else {
                ViewValBrancher<View, n, Val, a, BrancherFilter<View>, BrancherNoPrint<View, Val>>::post(
                    home, x, vs, vsc, std::move(bf), std::move(vvp));
            }
        } else {
            if (vvp)
                ViewValBrancher<View, n, Val, a, BrancherNoFilter<View>, BrancherPrint<View, Val>>::post(
                    home, x, vs, vsc, std::move(bf), std::move(vvp));
            else
                ViewValBrancher<View, n, Val, a, BrancherNoFilter<View>, BrancherNoPrint<View, Val>>::post(
                    home, x, vs, vsc, std::move(bf), std::move(vvp));
        }
    }

    template <class View, int n, class Val>
    forceinline
    BranchSelectors<View, n, Val>::BranchSelectors(Space& home0)
        : home(home0) {}

    template <class View, int n, class Val>
    forceinline void
    BranchSelectors<View, n, Val>::release() {
        for (int i = 0; i < n; i++)
            vs[i] = nullptr;
        vsc = nullptr;
    }

    template <class View, int n, class Val>
    forceinline BranchSelectors<View, n, Val>::~BranchSelectors() {
        for (int i = 0; i < n; i++)
            if (vs[i] != nullptr)
                vs[i]->dispose(home);
        if (vsc != nullptr)
            vsc->dispose(home);
    }

} // namespace Gecode

// STATISTICS: kernel-branch
