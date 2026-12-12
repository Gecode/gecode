/* -*- mode: C++; c-basic-offset: 2; indent-tabs-mode: nil -*- */
/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2005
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

namespace Test { namespace Int {

   /// %Tests for basic setup
   namespace Basic {

     /**
      * \defgroup TaskTestIntBasic Basic setup
      * \ingroup TaskTestInt
      */
     //@{

     /// %Test whether testing infrastructure for integer variables works
     class Basic : public Test {
     public:
       /// Initialize test
       Basic(int n)
         : Test("Basic::A",3,-n,n,true) {}
       /// Initialize test
       Basic(Gecode::IntArgs& i)
         : Test("Basic::B",3,Gecode::IntSet(i),true) {}
       /// Check whether \a x is a solution
       virtual bool solution(const Assignment&) const {
         return true;
       }
       /// Post constraint on \a x
       virtual void post(Gecode::Space&, Gecode::IntVarArray&) {
       }
       /// Post reified constraint on \a x for \a r
       virtual void post(Gecode::Space& home, Gecode::IntVarArray&,
                         Gecode::Reify r) {
         if (r.mode() != Gecode::RM_IMP)
           Gecode::rel(home, r.var(), Gecode::IRT_EQ, 1);
       }
     };

     Gecode::IntArgs i({1,2,3,4});
     Basic b1(3);
     Basic b2(i);

     /// %Test comparing cached integer views
     class CachedViewCompare : public ::Test::Base {
     private:
       /// Space for the variables behind the views
       class Fixture : public Gecode::Space {
       public:
         Fixture(void) {}
         Fixture(Fixture& fixture) : Gecode::Space(fixture) {}
         virtual Gecode::Space* copy(void) {
           return new Fixture(*this);
         }
       };
     public:
       /// Create and register test
       CachedViewCompare(void)
         : ::Test::Base("Int::Basic::View::Compare::Cached") {}
       /// Perform test
       virtual bool run(void) {
         using namespace Gecode;
         using namespace Gecode::Int;
         Fixture home;
         IntView x(IntVar(home,0,3));
         IntView y(IntVar(home,0,3));
         CachedView<IntView> cx(x);
         return (cx == CachedView<IntView>(x)) &&
           !(cx != CachedView<IntView>(x)) &&
           !(cx == CachedView<IntView>(y)) &&
           (cx != CachedView<IntView>(y));
       }
     };

     CachedViewCompare cached_view_compare;
     //@}

   }
}}

// STATISTICS: test-int
