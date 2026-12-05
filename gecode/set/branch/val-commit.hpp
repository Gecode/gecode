/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Contributing authors:
 *     Gabor Szokoli <szokoli@gecode.dev>
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2012
 *     Gabor Szokoli, 2004
 *     Guido Tack, 2004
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

namespace Gecode::Set::Branch {

    forceinline
    ValCommitInc::ValCommitInc(Space& home, const ValBranch<Var>& vb)
        : ValCommit<SetView, int>(home, vb) {}
    forceinline
    ValCommitInc::ValCommitInc(Space& home, ValCommitInc& vc)
        : ValCommit<SetView, int>(home, vc) {}
    forceinline ModEvent
    ValCommitInc::commit(Space& home, unsigned int a, SetView x, int, int n) {
        return (a == 0) ? x.include(home, n) : x.exclude(home, n);
    }
    forceinline NGL*
    ValCommitInc::ngl(Space& home, unsigned int a, SetView x, int n) const {
        if (a == 0)
            return new (home) IncNGL(home, x, n);
        return nullptr;
    }
    forceinline void
    ValCommitInc::print(const Space&, unsigned int a, SetView, int i, int n, std::ostream& o) const {
        o << "var[" << i << "]." << ((a == 0) ? "include" : "exclude") << "(" << n << ")";
    }

    forceinline
    ValCommitExc::ValCommitExc(Space& home, const ValBranch<Var>& vb)
        : ValCommit<SetView, int>(home, vb) {}
    forceinline
    ValCommitExc::ValCommitExc(Space& home, ValCommitExc& vc)
        : ValCommit<SetView, int>(home, vc) {}
    forceinline ModEvent
    ValCommitExc::commit(Space& home, unsigned int a, SetView x, int, int n) {
        return (a == 0) ? x.exclude(home, n) : x.include(home, n);
    }
    forceinline NGL*
    ValCommitExc::ngl(Space& home, unsigned int a, SetView x, int n) const {
        if (a == 0)
            return new (home) ExcNGL(home, x, n);
        return nullptr;
    }
    forceinline void
    ValCommitExc::print(const Space&, unsigned int a, SetView, int i, int n, std::ostream& o) const {
        o << "var[" << i << "]." << ((a == 0) ? "exclude" : "include") << "(" << n << ")";
    }

    forceinline
    ValCommitSolution::ValCommitSolution(Space& home, const ValBranch<Var>& vb)
        : ValCommit<SetView, int>(home, vb) {}
    forceinline
    ValCommitSolution::ValCommitSolution(Space& home, ValCommitSolution& vc)
        : ValCommit<SetView, int>(home, vc) {}
    forceinline ModEvent
    ValCommitSolution::commit(Space& home, unsigned int a, SetView x, int, int n) {
        const int e = solution_element(n);
        return ((a == 0) == solution_includes_first(n)) ? x.include(home, e) : x.exclude(home, e);
    }
    forceinline NGL*
    ValCommitSolution::ngl(Space& home, unsigned int a, SetView x, int n) const {
        if (a != 0)
            return nullptr;
        const int e = solution_element(n);
        if (solution_includes_first(n))
            return new (home) IncNGL(home, x, e);
        return new (home) ExcNGL(home, x, e);
    }
    forceinline void
    ValCommitSolution::print(const Space&, unsigned int a, SetView, int i, int n, std::ostream& o) const {
        const bool include = ((a == 0) == solution_includes_first(n));
        o << "var[" << i << "]." << (include ? "include" : "exclude") << "(" << solution_element(n) << ")";
    }

} // namespace Gecode::Set::Branch

// STATISTICS: set-branch
