/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2019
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
#include <gecode/int.hh>

#include "test/test.hh"

namespace Test::Groups {

    /// Test space
    class GroupSpace : public Gecode::Space {
    protected:
        /// Integer variables
        Gecode::IntVarArray x;

    public:
        /// Propagator groups
        Gecode::PropagatorGroup a, b;
        /// Constructor for creation
        GroupSpace(int n) : x(*this, 10, -10, 10) {
            using namespace Gecode;
            switch (n) {
            case 2:
                distinct((*this)(b), x, IPL_DOM);
                // fall through
            case 1:
                rel((*this)(a), x[0], Gecode::IRT_LT, x[1]);
                break;
            default:
                break;
            }
        }
        /// Constructor for cloning \a s
        GroupSpace(GroupSpace& s) : Space(s), a(s.a), b(s.b) {
            x.update(*this, s.x);
        }
        /// Copy during cloning
        Space*
        copy() override {
            return new GroupSpace(*this);
        }
    };

    /// %Test for killing propagators
    class Kill : public Test::Base {
    protected:
        /// Number of propagators
        int n;
        /// Whether to compute fixpoint first
        bool fix;
        /// Whether to kill all propagators
        bool all;

    public:
        /// Initialize test
        Kill(int n0, bool fix0, bool all0)
            : Test::Base("PropagatorGroup::Kill::" + str(n0) + "::" + str(fix0) + "::" + str(all0)), n(n0), fix(fix0),
              all(all0) {}
        /// Perform actual tests
        bool
        run() override {
            using namespace Gecode;
            GroupSpace* s = new GroupSpace(n);
            if (fix)
                (void)s->status();
            if (all) {
                PropagatorGroup::all.kill(*s);
            } else {
                s->a.kill(*s);
                s->b.kill(*s);
            }
            (void)s->status();
            unsigned int p = PropagatorGroup::all.size(*s);
            delete s;
            return p == 0U;
        }
    };

    class KillTraced : public Test::Base {
    public:
        KillTraced() : Test::Base("PropagatorGroup::Kill::Traced") {}
        bool
        run() override {
            using namespace Gecode;
            std::ostringstream log;
            StdTracer tracer(log);
            GroupSpace s(0);
            IntSharedArray values({2, 5, 7});
            for (int i = 0; i < 6; ++i)
                element(s(s.a), values, IntVar(s, 0, 2), IntVar(s, 0, 7), IPL_DOM);
            trace(s(s.b), TE_POST, tracer);
            if (s.status() == SS_FAILED)
                return false;
            // Looking up the recorder moves it ahead of the element propagators.
            s.a.kill(s);
            log.str("");
            rel(s, IntVar(s, 0, 1), IRT_EQ, 1);
            if (log.str().empty())
                return false;
            s.b.kill(s);
            log.str("");
            rel(s, IntVar(s, 0, 1), IRT_EQ, 1);
            return log.str().empty();
        }
    } kill_traced;

    /// %Test for comparing propagator and brancher groups
    class Compare : public Test::Base {
    public:
        /// Initialize test
        Compare() : Test::Base("Group::Compare") {}
        /// Perform actual tests
        bool
        run() override {
            using namespace Gecode;
            PropagatorGroup p, q;
            PropagatorGroup p_copy(p);
            BrancherGroup b, c;
            BrancherGroup b_copy(b);
            return compares_equal(p, p_copy) && compares_unequal(p, q) &&
                   compares_unequal(PropagatorGroup::all, PropagatorGroup::def) && compares_equal(b, b_copy) &&
                   compares_unequal(b, c) && compares_unequal(BrancherGroup::all, BrancherGroup::def);
        }
    };

    Compare compare;

    /// Help class to create and register tests
    class Create {
    public:
        /// Perform creation and registration
        Create() {
            for (int n = 0; n <= 2; n++) {
                (void)new Kill(n, true, false);
                (void)new Kill(n, false, false);
                (void)new Kill(n, true, true);
                (void)new Kill(n, false, true);
            }
        }
    };

    Create c;

} // namespace Test::Groups

// STATISTICS: test-core
