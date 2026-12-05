/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Contributing authors:
 *     Gabor Szokoli <szokoli@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2004
 *     Christian Schulte, 2004
 *     Gabor Szokoli, 2004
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

#ifndef GECODE_SET_BRANCH_HH
#define GECODE_SET_BRANCH_HH

#include <gecode/set.hh>

/**
 * \namespace Gecode::Set::Branch
 * \brief %Set branchings
 */

namespace Gecode::Set::Branch {

    /**
     * \defgroup FuncSetViewSel Merit-based set view selection for branchers
     *
     * Contains merit-based view selection strategies on set
     * views that can be used together with the generic view/value
     * brancher classes.
     *
     * All merit-based set view selection classes require
     * \code #include <gecode/set/branch.hh> \endcode
     * \ingroup Other
     */

    /**
     * \brief Merit class for minimum of set views
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetViewSel
     */
    class MeritMin : public MeritBase<SetView, int> {
    public:
        /// Constructor for initialization
        MeritMin(Space& home, const VarBranch<Var>& vb);
        /// Constructor for cloning
        MeritMin(Space& home, MeritMin& m);
        /// Return minimum as merit for view \a x at position \a i
        int operator()(const Space& home, SetView x, int i);
    };

    /**
     * \brief Merit class for maximum of set view
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetViewSel
     */
    class MeritMax : public MeritBase<SetView, int> {
    public:
        /// Constructor for initialization
        MeritMax(Space& home, const VarBranch<Var>& vb);
        /// Constructor for cloning
        MeritMax(Space& home, MeritMax& m);
        /// Return maximum as merit for view \a x at position \a i
        int operator()(const Space& home, SetView x, int i);
    };

    /**
     * \brief Merit class for size of set view
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetViewSel
     */
    class MeritSize : public MeritBase<SetView, unsigned int> {
    public:
        /// Constructor for initialization
        MeritSize(Space& home, const VarBranch<Var>& vb);
        /// Constructor for cloning
        MeritSize(Space& home, MeritSize& m);
        /// Return size as merit for view \a x at position \a i
        unsigned int operator()(const Space& home, SetView x, int i);
    };

    /**
     * \brief Merit class for degree over size
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetViewSel
     */
    class MeritDegreeSize : public MeritBase<SetView, double> {
    public:
        /// Constructor for initialization
        MeritDegreeSize(Space& home, const VarBranch<Var>& vb);
        /// Constructor for cloning
        MeritDegreeSize(Space& home, MeritDegreeSize& m);
        /// Return degree over size as merit for view \a x at position \a i
        double operator()(const Space& home, SetView x, int i);
    };

    /**
     * \brief Merit class for AFC over size
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetViewSel
     */
    class MeritAFCSize : public MeritBase<SetView, double> {
    protected:
        /// AFC information
        AFC afc;

    public:
        /// Constructor for initialization
        MeritAFCSize(Space& home, const VarBranch<Var>& vb);
        /// Constructor for cloning
        MeritAFCSize(Space& home, MeritAFCSize& m);
        /// Return AFC over size as merit for view \a x at position \a i
        double operator()(const Space& home, SetView x, int i);
        /// Whether dispose must always be called (that is, notice is needed)
        bool notice() const;
        /// Dispose view selection
        void dispose(Space& home);
    };

    /**
     * \brief Merit class for action over size
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetViewSel
     */
    class MeritActionSize : public MeritBase<SetView, double> {
    protected:
        /// Action information
        Action action;

    public:
        /// Constructor for initialization
        MeritActionSize(Space& home, const VarBranch<Var>& vb);
        /// Constructor for cloning
        MeritActionSize(Space& home, MeritActionSize& m);
        /// Return action over size as merit for view \a x at position \a i
        double operator()(const Space& home, SetView x, int i);
        /// Whether dispose must always be called (that is, notice is needed)
        bool notice() const;
        /// Dispose view selection
        void dispose(Space& home);
    };

    /**
     * \brief Merit class for CHB Q-score over size
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetViewSel
     */
    class MeritCHBSize : public MeritBase<SetView, double> {
    protected:
        /// CHB information
        CHB chb;

    public:
        /// Constructor for initialization
        MeritCHBSize(Space& home, const VarBranch<Var>& vb);
        /// Constructor for cloning
        MeritCHBSize(Space& home, MeritCHBSize& m);
        /// Return CHB Q-score over size as merit for view \a x at position \a i
        double operator()(const Space& home, SetView x, int i);
        /// Whether dispose must always be called (that is, notice is needed)
        bool notice() const;
        /// Dispose view selection
        void dispose(Space& home);
    };

} // namespace Gecode::Set::Branch

#include <gecode/set/branch/merit.hpp>

namespace Gecode::Set::Branch {

    /// Return view selectors for set views
    GECODE_SET_EXPORT
    ViewSel<SetView>* view_selection(Space& home, const SetVarBranch& svb);

} // namespace Gecode::Set::Branch

namespace Gecode::Set::Branch {

    /**
     * \defgroup FuncSetValSel Set value selection for brancher
     *
     * Contains a description of value selection strategies on set
     * views that can be used together with the generic view/value
     * branchers.
     *
     * All value selection classes require
     * \code #include <gecode/set/branch.hh> \endcode
     * \ingroup Other
     */

    /**
     * \brief Value selection class for minimum of view
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetValSel
     */
    class ValSelMin : public ValSel<SetView, int> {
    public:
        /// Constructor for initialization
        ValSelMin(Space& home, const ValBranch<Var>& vb);
        /// Constructor for cloning
        ValSelMin(Space& home, ValSelMin& vs);
        /// Return value of view \a x at position \a i
        int val(const Space& home, SetView x, int i);
    };

    /**
     * \brief Value selection class for maximum of view
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetValSel
     */
    class ValSelMax : public ValSel<SetView, int> {
    public:
        /// Constructor for initialization
        ValSelMax(Space& home, const ValBranch<Var>& vb);
        /// Constructor for cloning
        ValSelMax(Space& home, ValSelMax& vs);
        /// Return value of view \a x at position \a i
        int val(const Space& home, SetView x, int i);
    };

    /**
     * \brief Value selection class for median of view
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetValSel
     */
    class ValSelMed : public ValSel<SetView, int> {
    public:
        /// Constructor for initialization
        ValSelMed(Space& home, const ValBranch<Var>& vb);
        /// Constructor for cloning
        ValSelMed(Space& home, ValSelMed& vs);
        /// Return value of view \a x at position \a i
        int val(const Space& home, SetView x, int i);
    };

    /**
     * \brief Value selection class for random value of view
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetValSel
     */
    class ValSelRnd : public ValSel<SetView, int> {
    protected:
        /// The used random number generator
        Rnd r;

    public:
        void
        random_split(unsigned int a) {
            r = r.split(a);
        }
        bool
        random() const {
            return true;
        }
        /// Constructor for initialization
        ValSelRnd(Space& home, const ValBranch<Var>& vb);
        /// Constructor for cloning
        ValSelRnd(Space& home, ValSelRnd& vs);
        /// Return value of view \a x at position \a i
        int val(const Space& home, SetView x, int i);
        /// Whether dispose must always be called (that is, notice is needed)
        bool notice() const;
        /// Delete value selection
        void dispose(Space& home);
    };

    /**
     * \name Values of solution-guided value selection
     *
     * A value holds an element and whether to include or exclude it first.
     */
    //@{
    /// Return value for including element \a n first
    int solution_include(int n);
    /// Return value for excluding element \a n first
    int solution_exclude(int n);
    /// Return the element of value \a v
    int solution_element(int v);
    /// Whether value \a v includes its element first
    bool solution_includes_first(int v);
    //@}

    /// Whether \a vals is a solution-guided value selection
    bool solution_guided(const SetValBranch& vals);

    /// Which alternative to try first for an element selected by the fallback
    enum class Fallback { Include, Exclude };

    /**
     * \brief Value selection class following the stored solution set of a view
     *
     * Returns a value as encoded by solution_include() or solution_exclude().
     * Uses \a FallbackSel and \a first when no set is stored.
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetValSel
     */
    template <class FallbackSel, Fallback first>
    class ValSelSolution : public ValSel<SetView, int> {
    protected:
        /// The stored solution sets
        SetSolutionValues sv;
        /// The fallback value selection
        FallbackSel fb;

    public:
        /// Split the random state of the fallback by \a a
        void
        random_split(unsigned int a) {
            fb.random_split(a);
        }
        /// Whether the fallback has random state
        bool
        random() const {
            // NOLINTNEXTLINE(clang-analyzer-security.insecureAPI.rand): a member random(), not the C library function
            return fb.random();
        }
        /// Constructor for initialization
        ValSelSolution(Space& home, const ValBranch<Var>& vb);
        /// Constructor for cloning
        ValSelSolution(Space& home, ValSelSolution& vs);
        /// Return value of view \a x at position \a i
        int val(const Space& home, SetView x, int i);
        /// Whether dispose must always be called (that is, notice is needed)
        bool notice() const;
        /// Delete value selection
        void dispose(Space& home);
    };

} // namespace Gecode::Set::Branch

#include <gecode/set/branch/val-sel.hpp>

namespace Gecode::Set::Branch {

    /// No-good literal for inclusion
    class IncNGL : public ViewValNGL<SetView, int, PC_SET_ANY> {
    public:
        /// Constructor for creation
        IncNGL(Space& home, SetView x, int n);
        /// Constructor for cloning \a ngl
        IncNGL(Space& home, IncNGL& ngl);
        /// Test the status of the no-good literal
        GECODE_SET_EXPORT
        NGL::Status status(const Space& home) const override;
        /// Propagate the negation of the no-good literal
        GECODE_SET_EXPORT
        ExecStatus prune(Space& home) override;
        /// Create copy
        GECODE_SET_EXPORT
        NGL* copy(Space& home) override;
    };

    /// No-good literal for exclusion
    class ExcNGL : public ViewValNGL<SetView, int, PC_SET_ANY> {
    public:
        /// Constructor for creation
        ExcNGL(Space& home, SetView x, int n);
        /// Constructor for cloning \a ngl
        ExcNGL(Space& home, ExcNGL& ngl);
        /// Test the status of the no-good literal
        GECODE_SET_EXPORT
        NGL::Status status(const Space& home) const override;
        /// Propagate the negation of the no-good literal
        GECODE_SET_EXPORT
        ExecStatus prune(Space& home) override;
        /// Create copy
        GECODE_SET_EXPORT
        NGL* copy(Space& home) override;
    };

} // namespace Gecode::Set::Branch

#include <gecode/set/branch/ngl.hpp>

namespace Gecode::Set::Branch {

    /**
     * \defgroup FuncSetValCommit Set value commit classes
     *
     * Contains the value commit classes for set
     * views that can be used together with the generic view/value
     * branchers.
     *
     * All value commit classes require
     * \code #include <gecode/set/branch.hh> \endcode
     * \ingroup Other
     */

    /**
     * \brief Value commit class for inclusion
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetValCommit
     */
    class ValCommitInc : public ValCommit<SetView, int> {
    public:
        /// Constructor for initialization
        ValCommitInc(Space& home, const ValBranch<Var>& vb);
        /// Constructor for cloning
        ValCommitInc(Space& home, ValCommitInc& vc);
        /// Commit view \a x at position \a i to value \a n for alternative \a a
        ModEvent commit(Space& home, unsigned int a, SetView x, int i, int n);
        /// Create no-good literal for alternative \a a
        NGL* ngl(Space& home, unsigned int a, View x, int n) const;
        /// Print on \a o the alternative \a with view \a x at position \a i and value \a n
        void print(const Space& home, unsigned int a, SetView x, int i, int n, std::ostream& o) const;
    };

    /**
     * \brief Value commit class for exclusion
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetValCommit
     */
    class ValCommitExc : public ValCommit<SetView, int> {
    public:
        /// Constructor for initialization
        ValCommitExc(Space& home, const ValBranch<Var>& vb);
        /// Constructor for cloning
        ValCommitExc(Space& home, ValCommitExc& vc);
        /// Commit view \a x at position \a i to value \a n for alternative \a a
        ModEvent commit(Space& home, unsigned int a, SetView x, int i, int n);
        /// Create no-good literal for alternative \a a
        NGL* ngl(Space& home, unsigned int a, View x, int n) const;
        /// Print on \a o the alternative \a with view \a x at position \a i and value \a n
        void print(const Space& home, unsigned int a, SetView x, int i, int n, std::ostream& o) const;
    };

    /**
     * \brief Value commit class for solution-guided value selection
     *
     * Includes or excludes the element of the value first, as the value says.
     *
     * Requires \code #include <gecode/set/branch.hh> \endcode
     * \ingroup FuncSetValCommit
     */
    class ValCommitSolution : public ValCommit<SetView, int> {
    public:
        /// Constructor for initialization
        ValCommitSolution(Space& home, const ValBranch<Var>& vb);
        /// Constructor for cloning
        ValCommitSolution(Space& home, ValCommitSolution& vc);
        /// Commit view \a x at position \a i to value \a n for alternative \a a
        ModEvent commit(Space& home, unsigned int a, SetView x, int i, int n);
        /// Create no-good literal for alternative \a a
        NGL* ngl(Space& home, unsigned int a, View x, int n) const;
        /// Print on \a o the alternative \a with view \a x at position \a i and value \a n
        void print(const Space& home, unsigned int a, SetView x, int i, int n, std::ostream& o) const;
    };

} // namespace Gecode::Set::Branch

#include <gecode/set/branch/val-commit.hpp>

namespace Gecode::Set::Branch {

    /// Return value and commit for set views
    GECODE_SET_EXPORT
    ValSelCommitBase<SetView, int>* value_selection_commit(Space& home, const SetValBranch& svb);

    /// Return value and commit for set views
    GECODE_SET_EXPORT
    ValSelCommitBase<SetView, int>* value_selection_commit(Space& home, const SetAssign& ia);

} // namespace Gecode::Set::Branch

#endif

// STATISTICS: set-branch
