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

#include "test/flatzinc.hh"

namespace Test::FlatZinc { namespace {
    /// Helper class to create and register tests
    class Create {
    public:
        /// Perform creation and registration
        Create() {
            // Task 2 fits only after task 1; when absent it is unconstrained.
            (void)new FlatZincTest("cumulative_end::optional",
                                   R"FZN(
var 0..1: s2 :: output_var;
var 1..2: e2 :: output_var;
var bool: p :: output_var;
constraint gecode_schedule_cumulative_end([0, s2], [1, 1], [1, e2], [1, 1], [true, p], [true, true], 0, 2, 0, 1);
solve satisfy;
)FZN",
                                   R"OUT(e2 = 1;
p = false;
s2 = 0;
----------
e2 = 1;
p = false;
s2 = 1;
----------
e2 = 2;
p = false;
s2 = 0;
----------
e2 = 2;
p = false;
s2 = 1;
----------
e2 = 2;
p = true;
s2 = 1;
----------
==========
)OUT",
                                   true, {"-a"});
            // A present non-member keeps its interval equation but adds no load.
            (void)new FlatZincTest("cumulative_end::membership",
                                   R"FZN(
var 0..1: s2 :: output_var;
var 1..2: e2 :: output_var;
var bool: m :: output_var;
constraint gecode_schedule_cumulative_end([0, s2], [1, 1], [1, e2], [1, 1], [true, true], [true, m], 0, 2, 0, 1);
solve satisfy;
)FZN",
                                   R"OUT(e2 = 1;
m = false;
s2 = 0;
----------
e2 = 2;
m = false;
s2 = 1;
----------
e2 = 2;
m = true;
s2 = 1;
----------
==========
)OUT",
                                   true, {"-a"});
            // Stock never drops below zero: production starts no later than consumption.
            (void)new FlatZincTest("cumulative_end::stock",
                                   R"FZN(
var 0..2: sc :: output_var;
var 0..2: sp :: output_var;
var 1..3: dc;
var 1..3: dp;
constraint gecode_schedule_cumulative_end([sc, sp], [dc, dp], [3, 3], [-1, 1], [true, true], [true, true], 0, 3, 0, 1);
solve satisfy;
)FZN",
                                   R"OUT(sc = 0;
sp = 0;
----------
sc = 1;
sp = 0;
----------
sc = 2;
sp = 0;
----------
sc = 1;
sp = 1;
----------
sc = 2;
sp = 1;
----------
sc = 2;
sp = 2;
----------
==========
)OUT",
                                   true, {"-a"});
            // The lower bound also holds while idle, so the tasks must tile the horizon.
            (void)new FlatZincTest("cumulative_end::idle",
                                   R"FZN(
var 0..2: s1 :: output_var;
var 0..2: s2 :: output_var;
var 1..2: d2 :: output_var;
var 1..3: e1;
var 1..3: e2;
constraint gecode_schedule_cumulative_end([s1, s2], [1, d2], [e1, e2], [1, 1], [true, true], [true, true], 0, 3, 1, 1);
solve satisfy;
)FZN",
                                   R"OUT(d2 = 2;
s1 = 2;
s2 = 0;
----------
d2 = 2;
s1 = 0;
s2 = 1;
----------
==========
)OUT",
                                   true, {"-a"});
        }
    };

    Create c;
}} // namespace Test::FlatZinc

// STATISTICS: test-flatzinc
