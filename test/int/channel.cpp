/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2006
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

#include "test/int.hh"

#include <gecode/minimodel.hh>

/// %Tests for channel constraints
namespace Test::Int::Channel {

    /**
     * \defgroup TaskTestIntChannel Channel constraints
     * \ingroup TaskTestInt
     */
    //@{
    /// Simple test for channel (testing all variables)
    class ChannelFull : public Test {
    private:
        int xoff; //< Offset for the x variables
        int yoff; //< Offset for the y variables
    public:
        /// Construct and register test
        ChannelFull(int xoff0, int yoff0, Gecode::IntPropLevel ipl)
            : Test(TestTags::sweep(), "Channel::Full::" + str(xoff0) + "::" + str(yoff0) + "::" + str(ipl), 8, 0, 3,
                   false, ipl),
              xoff(xoff0), yoff(yoff0) {
            consistency_test_level = CTL_NONE;
        }
        /// Check whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            for (int i = 0; i < 4; i++)
                if (x[4 + x[i]] != i)
                    return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            IntVarArgs xa(4);
            IntVarArgs ya(4);
            for (int i = 4; i--;) {
                if (xoff != 0) {
                    IntVar xo(home, xoff, 3 + xoff);
                    Gecode::rel(home, x[i] == xo - xoff);
                    xa[i] = xo;
                } else {
                    xa[i] = x[i];
                }
                if (yoff != 0) {
                    IntVar yo(home, yoff, 3 + yoff);
                    Gecode::rel(home, x[4 + i] == yo - yoff);
                    ya[i] = yo;
                } else {
                    ya[i] = x[4 + i];
                }
            }
            channel(home, xa, xoff, ya, yoff, ipl);
        }
    };

    /// Simple test for channel (testing single set of variables)
    class ChannelHalf : public Test {
    public:
        /// Construct and register test
        ChannelHalf(Gecode::IntPropLevel ipl)
            : Test(TestTags::sweep(), "Channel::Half::" + str(ipl), 6, 0, 5, false, ipl) {
            consistency_test_level = CTL_NONE;
        }
        /// Check whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            for (int i = 0; i < 6; i++)
                for (int j = i + 1; j < 6; j++)
                    if (x[i] == x[j])
                        return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            Gecode::IntVarArgs y(home, 6, dom);
            for (int i = 0; i < 6; i++)
                for (int j = 0; j < 6; j++) {
                    Gecode::BoolVar b(home, 0, 1);
                    rel(home, x[i], Gecode::IRT_EQ, j, b);
                    rel(home, y[j], Gecode::IRT_EQ, i, b);
                }
            channel(home, x, y, ipl);
        }
    };

    /// %Test channel with shared variables
    class ChannelShared : public Test {
    private:
        /// Whether the first three variables are rotated in the second array
        bool rotated;
        /// Return which variable is at position \a i of the second array
        int
        shared(int i) const {
            return (rotated && (i < 3)) ? (i + 2) % 3 : i;
        }

    public:
        /// Construct and register test
        ChannelShared(bool rotated0, Gecode::IntPropLevel ipl)
            : Test(TestTags::sweep(), "Channel::Shared::" + std::string(rotated0 ? "Rotated::" : "") + str(ipl), 6, 0,
                   5, false, ipl),
              rotated(rotated0) {
            consistency_test_level = CTL_NONE;
        }
        /// Check whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            for (int i = 0; i < 6; i++)
                if (x[shared(x[i])] != i)
                    return false;
            return true;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            IntVarArgs y(6);
            for (int i = 0; i < 6; i++)
                y[i] = x[shared(i)];
            channel(home, x, y, ipl);
        }
    };

    /// %Test domain propagation for channel with shared variables
    class ChannelSharedDomain : public Base {
    private:
        /// Space with variables shared between both arrays
        class ChannelSpace : public Gecode::Space {
        public:
            /// The variables
            Gecode::IntVarArray x;
            /// Initialize with \a n variables
            ChannelSpace(int n) : x(*this, n, 0, n - 1) {}
            /// Constructor for cloning \a s
            ChannelSpace(ChannelSpace& s) : Gecode::Space(s) {
                x.update(*this, s.x);
            }
            /// Copy during cloning
            Gecode::Space*
            copy() override {
                return new ChannelSpace(*this);
            }
        };

    public:
        /// Construct and register test
        ChannelSharedDomain() : Base("Int::Channel::Shared::Domain") {}
        /// Perform actual tests
        bool
        run() override {
            using namespace Gecode;
            // Pruning a domain with many values must keep the values not yet read
            ChannelSpace s(200);
            dom(s, s.x[4], IntSet({0, 2, 6, 8, 199}));
            IntVarArgs sy(s.x);
            sy[2] = s.x[4];
            sy[4] = s.x[8];
            sy[8] = s.x[2];
            channel(s, s.x, sy, IPL_DOM);
            if ((s.status() == SS_FAILED) || !s.x[2].in(4) || !s.x[4].in(8) || !s.x[8].in(2))
                return false;
            // Pruning through another occurrence of a variable must be propagated
            ChannelSpace t(4);
            dom(t, t.x[0], 0, 1);
            dom(t, t.x[1], 0, 2);
            dom(t, t.x[3], 1, 2);
            IntVarArgs ty(t.x);
            ty[1] = IntVar(t, 0, 3);
            channel(t, t.x, ty, IPL_DOM);
            return (t.status() != SS_FAILED) && (t.x[1].max() == 1);
        }
    };

    /// %Test channel between integer and Boolean variable
    class ChannelLinkSingle : public Test {
    public:
        /// Construct and register test
        ChannelLinkSingle() : Test(TestTags::sweep(), "Channel::Bool::Single", 2, -1, 2) {
            consistency_test_level = CTL_NONE;
        }
        /// Check whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            return ((x[0] == 0) || (x[0] == 1)) && (x[0] == x[1]);
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            Gecode::BoolVar b(home, 0, 1);
            channel(home, x[0], b);
            channel(home, x[1], b);
        }
    };

    /// %Test channel between integer variable and array of Boolean variables
    class ChannelLinkMulti : public Test {
    private:
        int o;

    public:
        /// Construct and register test
        ChannelLinkMulti(TestTags tags, const std::string& s, int min, int max, int o0)
            : Test(tags, "Channel::Bool::Multi::" + s, 7, min, max), o(o0) {}
        /// Check whether \a x is solution
        bool
        solution(const Assignment& x) const override {
            int n = x.size() - 1;
            for (int i = n; i--;)
                if ((x[i] != 0) && (x[i] != 1))
                    return false;
            int k = x[n] - o;
            if ((k < 0) || (k >= n))
                return false;
            for (int i = 0; i < k; i++)
                if (x[i] != 0)
                    return false;
            for (int i = k + 1; i < n; i++)
                if (x[i] != 0)
                    return false;
            return x[k] == 1;
        }
        /// Post constraint on \a x
        void
        post(Gecode::Space& home, Gecode::IntVarArray& x) override {
            using namespace Gecode;
            int n = x.size() - 1;
            Gecode::BoolVarArgs b(n);
            for (int i = n; i--;)
                b[i] = channel(home, x[i]);
            channel(home, b, x[n], o);
        }
    };

    ChannelFull cfd(0, 0, Gecode::IPL_DOM);
    ChannelFull cfv(0, 0, Gecode::IPL_VAL);

    ChannelFull cfd11(1, 1, Gecode::IPL_DOM);
    ChannelFull cfv11(1, 1, Gecode::IPL_VAL);

    ChannelFull cfd35(3, 5, Gecode::IPL_DOM);
    ChannelFull cfv35(3, 5, Gecode::IPL_VAL);

    ChannelHalf chd(Gecode::IPL_DOM);
    ChannelHalf chv(Gecode::IPL_VAL);

    ChannelShared csd(false, Gecode::IPL_DOM);
    ChannelShared csv(false, Gecode::IPL_VAL);
    ChannelShared csrd(true, Gecode::IPL_DOM);
    ChannelShared csrv(true, Gecode::IPL_VAL);
    ChannelSharedDomain csdom;

    ChannelLinkSingle cls;

    ChannelLinkMulti clma(TestTags::standard(), "A", 0, 5, 0);
    ChannelLinkMulti clmb(TestTags::sweep(), "B", 1, 6, 1);
    ChannelLinkMulti clmc(TestTags::sweep(), "C", -1, 4, -1);
    //@}

} // namespace Test::Int::Channel
// STATISTICS: test-int
