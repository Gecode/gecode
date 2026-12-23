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

#include <gecode/minimodel.hh>
#include "test/int.hh"

/// %Tests for order constraint
namespace Test::Int::Order {

    /**
     * \defgroup TaskTestIntOrder Order constraint
     * \ingroup TaskTestInt
     */
    //@{
    /// %Test order for integer variables
    class Int : public Test {
    protected:
        /// Processing times
        int p0, p1;

    public:
        /// Create and register test
        Int(int _p0, int _p1) : Test("Order::" + str(_p0) + "::" + str(_p1), 3, 0, 6), p0(_p0), p1(_p1) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int s0 = x[0], s1 = x[1], b = x[2];
            if (b > 1)
                return false;
            return ((s0 + p0 <= s1) && (b == 0)) || ((s1 + p1 <= s0) && (b == 1));
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            order(home, x[0], p0, x[1], p1, channel(home, x[2]));
        }
    };
    /// %Test order where both tasks have the same start time
    class SameStart : public Test {
    protected:
        /// Processing times
        int p0, p1;

    public:
        /// Create and register test
        SameStart(int _p0, int _p1)
            : Test("Order::SameStart::" + str(_p0) + "::" + str(_p1), 2, 0, 2), p0(_p0), p1(_p1) {}
        /// %Test whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            return ((x[1] == 0) && (p0 <= 0)) || ((x[1] == 1) && (p1 <= 0));
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            order(home, x[0], p0, x[0], p1, channel(home, x[1]));
        }
    };
    /// Help class to create and register tests
    class Create {
    public:
        /// Perform creation and registration
        Create() {
            for (int i = 1; i <= 4; i++)
                for (int j = 1; j <= 4; j++)
                    (void)new Int(i, j);
            for (int i = 0; i <= 1; i++)
                for (int j = 0; j <= 1; j++)
                    (void)new SameStart(i, j);
        }
    };

    Create c;
    //@}

} // namespace Test::Int::Order
// STATISTICS: test-int
