/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2014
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
            (void)new FlatZincTest("output_test", "var int: x :: output_var;\n\
array [1..3] of var 1..9: a :: output_array([1..3]);\n\
\n\
constraint int_lt(a[2], a[1]);\n\
constraint int_lt(a[3], a[2]);\n\
constraint int_lin_eq([1, 2, 3, -1], [a[1], a[2], a[3], x], 0);\n\
\n\
solve minimize x;\n\
",
                                   "a = array1d(1..3, [3, 2, 1]);\n\
x = 10;\n\
----------\n\
==========\n\
");
            // Floats print as the shortest literals that read back exactly
            (void)new FlatZincTest("output_float_literals",
                                   "var 1.0e-10..1.0e-10: x :: output_var;\n"
                                   "var 1.0e20..1.0e20: y :: output_var;\n"
                                   "var 0.30000000000000004..0.30000000000000004: z :: output_var;\n"
                                   "array [1..2] of var float: a :: output_array([1..2]) = "
                                   "[1.0e-10, 0.30000000000000004];\n"
                                   "solve satisfy;\n",
                                   "a = array1d(1..2, [1.0e-10, 0.30000000000000004]);\n"
                                   "x = 1.0e-10;\n"
                                   "y = 1.0e+20;\n"
                                   "z = 0.30000000000000004;\n"
                                   "----------\n");
            // Infinities print as MiniZinc's infinity
            (void)new FlatZincTest("output_float_infinity",
                                   "array [1..2] of var float: a :: output_array([1..2]) = [1.0e999, -1.0e999];\n"
                                   "solve satisfy;\n",
                                   "a = array1d(1..2, [infinity, -infinity]);\n----------\n");
            // Every negative solution count asks for one solution
            (void)new FlatZincTest("output_negative_solution_count",
                                   "var 0..1: x :: output_var;\n"
                                   "solve :: int_search([x], input_order, indomain_min, complete) satisfy;\n",
                                   "x = 0;\n----------\n", false, {"-n", "-2"});
        }
    };

    Create c;
}} // namespace Test::FlatZinc

// STATISTICS: test-flatzinc
