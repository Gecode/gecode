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

#include <functional>
#include <utility>

namespace Gecode {

    /**
     * \brief Tie-break limit function
     *
     * Here the value \a w is the worst and \b is the best merit value
     * found. The function must return the merit value that is considered
     * the limit for breaking ties.
     *
     * \ingroup TaskModelBranch
     */
    using BranchTbl = std::function<double(const Space& home, double w, double b)>;

    /**
     * \brief Variable branching information
     * \ingroup TaskModelBranch
     */
    template <class Var>
    class VarBranch {
    public:
        /// Corresponding merit function
        using MeritFunction = BranchTraits<Var>::Merit;

    protected:
        /// Tie-breaking limit function
        BranchTbl _tbl;
        /// Random number generator
        Rnd _rnd;
        /// Decay information for AFC and action
        double _decay;
        /// AFC information
        AFC _afc;
        /// Action information
        Action _act;
        /// CHB information
        CHB _chb;
        /// Merit function
        MeritFunction _mf;
        /// Conflict-set size of last-conflict selection, or 0 if not used
        int _lc = 0;

    public:
        /// Initialize
        VarBranch();
        /// Initialize with tie-break limit function \a t
        VarBranch(BranchTbl t);
        /// Initialize with random number generator \a r
        VarBranch(const Rnd& r);
        /// Initialize with decay factor \a d and tie-break limit function \a t
        VarBranch(double d, BranchTbl t);
        /// Initialize with AFC \a a and tie-break limit function \a t
        VarBranch(const AFC& a, BranchTbl t);
        /// Initialize with action \a a and tie-break limit function \a t
        VarBranch(const Action& a, BranchTbl t);
        /// Initialize with CHB \a c and tie-break limit function \a t
        VarBranch(const CHB& c, BranchTbl t);
        /// Initialize with merit function \a f and tie-break limit function \a t
        VarBranch(MeritFunction f, BranchTbl t);
        /// Return tie-break limit function
        BranchTbl tbl() const;
        /// Return random number generator
        Rnd rnd() const;
        /// Return decay factor
        double decay() const;
        /// Return AFC
        AFC afc() const;
        /// Set AFC to \a a
        void afc(const AFC& a);
        /// Return action
        Action action() const;
        /// Set action to \a a
        void action(const Action& a);
        /// Return CHB
        CHB chb() const;
        /// Set CHB to \a chb
        void chb(const CHB& chb);
        /// Return merit function
        MeritFunction merit() const;
        /// Return conflict-set size of last-conflict selection, or 0 if not used
        int last_conflict() const;
        /// Use last-conflict selection with conflict-set size \a k
        void last_conflict(int k);
    };

    // Variable branching
    template <class Var>
    inline VarBranch<Var>::VarBranch() : _tbl(nullptr), _decay(1.0) {}

    template <class Var>
    inline VarBranch<Var>::VarBranch(BranchTbl t) : _tbl(std::move(t)), _decay(1.0) {}

    template <class Var>
    inline VarBranch<Var>::VarBranch(double d, BranchTbl t) : _tbl(std::move(t)), _decay(d) {}

    template <class Var>
    inline VarBranch<Var>::VarBranch(const AFC& a, BranchTbl t) : _tbl(std::move(t)), _decay(1.0), _afc(a) {
        if (!_afc)
            throw UninitializedAFC("VarBranch<Var>::VarBranch");
    }

    template <class Var>
    inline VarBranch<Var>::VarBranch(const Action& a, BranchTbl t) : _tbl(std::move(t)), _decay(1.0), _act(a) {
        if (!_act)
            throw UninitializedAction("VarBranch<Var>::VarBranch");
    }

    template <class Var>
    inline VarBranch<Var>::VarBranch(const CHB& c, BranchTbl t) : _tbl(std::move(t)), _decay(1.0), _chb(c) {
        if (!_chb)
            throw UninitializedCHB("VarBranch<Var>::VarBranch");
    }

    template <class Var>
    inline VarBranch<Var>::VarBranch(const Rnd& r) : _tbl(nullptr), _rnd(r), _decay(1.0) {}

    template <class Var>
    inline VarBranch<Var>::VarBranch(MeritFunction f, BranchTbl t)
        : _tbl(std::move(t)), _decay(1.0), _mf(std::move(f)) {}

    template <class Var>
    inline BranchTbl
    VarBranch<Var>::tbl() const {
        return _tbl;
    }

    template <class Var>
    inline Rnd
    VarBranch<Var>::rnd() const {
        return _rnd;
    }

    template <class Var>
    inline double
    VarBranch<Var>::decay() const {
        return _decay;
    }

    template <class Var>
    inline AFC
    VarBranch<Var>::afc() const {
        return _afc;
    }

    template <class Var>
    inline void
    VarBranch<Var>::afc(const AFC& a) {
        _afc = a;
    }

    template <class Var>
    inline Action
    VarBranch<Var>::action() const {
        return _act;
    }

    template <class Var>
    inline void
    VarBranch<Var>::action(const Action& a) {
        _act = a;
    }

    template <class Var>
    inline CHB
    VarBranch<Var>::chb() const {
        return _chb;
    }

    template <class Var>
    inline void
    VarBranch<Var>::chb(const CHB& chb) {
        _chb = chb;
    }

    template <class Var>
    inline VarBranch<Var>::MeritFunction
    VarBranch<Var>::merit() const {
        return _mf;
    }

    template <class Var>
    inline int
    VarBranch<Var>::last_conflict() const {
        return _lc;
    }

    template <class Var>
    inline void
    VarBranch<Var>::last_conflict(int k) {
        if (k < 1)
            throw IllegalConflictSetSize("VarBranch<Var>::last_conflict");
        _lc = k;
    }

} // namespace Gecode

// STATISTICS: kernel-branch
