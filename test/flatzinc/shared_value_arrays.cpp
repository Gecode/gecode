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
    /*
     * The parser shares one AST node among all references to an array
     * parameter. These tests reference each kind of value array from
     * several constraints and from constraint annotations, so that a node
     * released too early or twice is caught (by the sanitizers in
     * particular), and check that every constraint still sees the values.
     */

    /// Helper class to create and register tests
    class Create {
    public:
        /// Perform creation and registration
        Create() {
            // One tuple array used by two tables, an element constraint, an
            // array access, and an annotation of each table.
            (void)new FlatZincTest("shared_value_arrays_int",
                                   "array [1..6] of int: t = [1, 2, 2, 3, 3, 1];\n"
                                   "var 1..3: x :: output_var;\n"
                                   "var 1..3: y :: output_var;\n"
                                   "var 1..3: z :: output_var;\n"
                                   "var 1..6: i;\n"
                                   "var 1..3: v :: output_var;\n"
                                   "constraint gecode_table_int([x, y], t) :: note(t);\n"
                                   "constraint gecode_table_int([y, z], t) :: note(t);\n"
                                   "constraint array_int_element(i, t, v);\n"
                                   "constraint int_eq(i, 4);\n"
                                   "constraint int_eq(x, t[1]);\n"
                                   "solve satisfy;\n",
                                   "v = 3;\nx = 1;\ny = 2;\nz = 3;\n----------\n", true);
            (void)new FlatZincTest("shared_value_arrays_bool",
                                   "array [1..3] of bool: b = [false, true, false];\n"
                                   "var 1..3: i :: output_var;\n"
                                   "var 1..3: j :: output_var;\n"
                                   "constraint array_bool_element(i, b, true) :: note(b);\n"
                                   "constraint array_bool_element(j, b, true) :: note(b);\n"
                                   "solve satisfy;\n",
                                   "i = 2;\nj = 2;\n----------\n", true);
#ifdef GECODE_HAS_SET_VARS
            (void)new FlatZincTest("shared_value_arrays_set",
                                   "array [1..2] of set of int: s = [{1, 2}, {3}];\n"
                                   "var 1..2: i :: output_var;\n"
                                   "var set of 1..3: x :: output_var;\n"
                                   "var set of 1..3: y :: output_var;\n"
                                   "constraint array_set_element(i, s, x) :: note(s);\n"
                                   "constraint array_set_element(2, s, y) :: note(s);\n"
                                   "constraint int_eq(i, 1);\n"
                                   "solve satisfy;\n",
                                   "i = 1;\nx = 1..2;\ny = 3..3;\n----------\n", true);
#endif
        }
    };

    Create c;
}} // namespace Test::FlatZinc

// STATISTICS: test-flatzinc
