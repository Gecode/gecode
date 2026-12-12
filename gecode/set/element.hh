/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2004
 *     Christian Schulte, 2004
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

#ifndef GECODE_SET_SELECT_HH
#define GECODE_SET_SELECT_HH

#include <gecode/set.hh>

#include <gecode/int/idx-view.hh>
#include <gecode/int/element.hh>
#include <gecode/set/rel.hh>
#include <gecode/set/rel-op.hh>

namespace Gecode::Int {

    /// VarArg type for %Set views
    template <>
    class ViewToVarArg<Gecode::Set::SetView> {
    public:
        using argtype = Gecode::SetVarArgs;
    };

    /// VarArg type for singleton views
    template <>
    class ViewToVarArg<Gecode::Set::SingletonView> {
    public:
        using argtype = Gecode::IntVarArgs;
    };

} // namespace Gecode::Int

namespace Gecode::Set::Element {

    /**
     * \namespace Gecode::Set::Element
     * \brief %Set element propagators
     */

    /**
     * \brief Fail while compacting \a iv, keeping its subscribed entries
     *
     * The entries [0, \a j) are kept and [\a j, \a i) are dropped or cancelled,
     * while [\a i, \a n) are not yet processed. A failed propagator can be
     * disposed in a space that continues, so its array must list each
     * subscribed view exactly once.
     */
    template <class View>
    ExecStatus failed_compacting(Int::IdxViewArray<View>& iv, int j, int i, int n);

    /**
     * \brief %Propagator for element with intersection
     *
     * Requires \code #include <gecode/set/element.hh> \endcode
     * \ingroup FuncSetProp
     */
    template <class View, class View0, class View1>
    class ElementIntersection : public Propagator {
    public:
        using IdxViewArray = Gecode::Int::IdxViewArray<View>;

    protected:
        IntSet universe;
        IdxViewArray iv;
        View0 x0;
        View1 x1;

        /// Constructor for cloning \a p
        ElementIntersection(Space& home, ElementIntersection& p);
        /// Constructor for posting
        ElementIntersection(Home home, IdxViewArray&, View0, View1, const IntSet& universe);

    public:
        /// Copy propagator during cloning
        Actor* copy(Space& home) override;
        /// Cost function
        PropCost cost(const Space& home, const ModEventDelta& med) const override;
        /// Schedule function
        void reschedule(Space& home) override;
        /// Delete propagator and return its size
        size_t dispose(Space& home) override;
        /// Perform propagation
        ExecStatus propagate(Space& home, const ModEventDelta& med) override;
        /** Post propagator for \f$ z=\bigcap\langle x_0,\dots,x_{n-1}\rangle[y] \f$ using \a u as universe
         *
         * If \a x0 is empty, \a x1 will be constrained to be the given universe
         * \a u (as an empty intersection is the universe).
         */
        static ExecStatus post(Home home, IdxViewArray& x, View0 x0, View1 x1, const IntSet& u);
    };

    /**
     * \brief %Propagator for element with union
     *
     * Requires \code #include <gecode/set/element.hh> \endcode
     * \ingroup FuncSetProp
     */
    template <class View, class View0, class View1>
    class ElementUnion : public Propagator {
    public:
        using IdxViewArray = Gecode::Int::IdxViewArray<View>;

    protected:
        IdxViewArray iv;
        View0 x0;
        View1 x1;

        /// Constructor for cloning \a p
        ElementUnion(Space& home, ElementUnion& p);
        /// Constructor for posting
        ElementUnion(Home home, IdxViewArray&, View0, View1);

    public:
        /// Copy propagator during cloning
        Actor* copy(Space& home) override;
        /// Cost function
        PropCost cost(const Space& home, const ModEventDelta& med) const override;
        /// Schedule function
        void reschedule(Space& home) override;
        /// Delete propagator and return its size
        size_t dispose(Space& home) override;
        /// Perform propagation
        ExecStatus propagate(Space& home, const ModEventDelta& med) override;
        /** Post propagator for \f$ z=\bigcup\langle x_0,\dots,x_{n-1}\rangle[y] \f$
         *
         * If \a x0 is empty, \a x1 will be constrained to be empty
         * (as an empty union is the empty set).
         */
        static ExecStatus post(Home home, IdxViewArray& x, View0 x0, View1 x1);
    };

    /**
     * \brief %Propagator for element with union of constant sets
     *
     * Requires \code #include <gecode/set/element.hh> \endcode
     * \ingroup FuncSetProp
     */
    template <class SView, class RView>
    class ElementUnionConst : public Propagator {
    protected:
        SView x0;
        IntSet* iv;
        int n_iv;
        RView x1;

        /// Constructor for cloning \a p
        ElementUnionConst(Space& home, ElementUnionConst& p);
        /// Constructor for posting
        ElementUnionConst(Home home, SView, const IntSetArgs&, RView);

    public:
        /// Copy propagator during cloning
        Actor* copy(Space& home) override;
        /// Cost function
        PropCost cost(const Space& home, const ModEventDelta& med) const override;
        /// Schedule function
        void reschedule(Space& home) override;
        /// Delete propagator and return its size
        size_t dispose(Space& home) override;
        /// Perform propagation
        ExecStatus propagate(Space& home, const ModEventDelta& med) override;
        /** Post propagator for \f$ z=\bigcup\langle s_0,\dots,s_{n-1}\rangle[y] \f$
         *
         * If \a x1 is empty, \a x0 will be constrained to be empty
         * (as an empty union is the empty set).
         */
        static ExecStatus post(Home home, SView x0, const IntSetArgs& x, RView x1);
    };

    /**
     * \brief %Propagator for element with disjointness
     *
     * Requires \code #include <gecode/set/element.hh> \endcode
     * \ingroup FuncSetProp
     */
    template <class SView, class RView>
    class ElementDisjoint : public Propagator {
    public:
        using IdxViewArray = Gecode::Int::IdxViewArray<SView>;

    protected:
        IdxViewArray iv;
        RView x1;

        /// Constructor for cloning \a p
        ElementDisjoint(Space& home, ElementDisjoint& p);
        /// Constructor for posting
        ElementDisjoint(Home home, IdxViewArray&, RView);

    public:
        /// Copy propagator during cloning
        Actor* copy(Space& home) override;
        /// Cost function
        PropCost cost(const Space& home, const ModEventDelta& med) const override;
        /// Schedule function
        void reschedule(Space& home) override;
        /// Delete propagator and return its size
        size_t dispose(Space& home) override;
        /// Perform propagation
        ExecStatus propagate(Space& home, const ModEventDelta& med) override;
        /// Post propagator for \f$ \parallel\langle x_0,\dots,x_{n-1}\rangle[y] \f$
        static ExecStatus post(Home home, IdxViewArray& x, RView x1);
    };

    template <class View>
    ExecStatus
    failed_compacting(Int::IdxViewArray<View>& iv, int j, int i, int n) {
        while (i < n)
            iv[j++] = iv[i++];
        iv.size(j);
        return ES_FAILED;
    }

} // namespace Gecode::Set::Element

#include <gecode/set/element/inter.hpp>
#include <gecode/set/element/union.hpp>
#include <gecode/set/element/unionConst.hpp>
#include <gecode/set/element/disjoint.hpp>

#endif

// STATISTICS: set-prop
