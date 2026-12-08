/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2001
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment.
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
 */

#include <gecode/model/driver.hh>

using namespace Gecode;

/**
 * \file
 * \brief %Example: Solving 20 linear equations
 *
 * Standard benchmark for solving linear equations.
 *
 * \ingroup Example
 */
static Model
eq20_model(const ModelOptions& opt) {
    static const int equations[][8] = {{876370, -16105, 62397, -6704, 43340, 95100, -68610, 58301},
                                       {533909, 51637, 67761, 95951, 3834, -96722, 59190, 15280},
                                       {915683, 1671, -34121, 10763, 80609, 42532, 93520, -33488},
                                       {129768, 71202, -11119, 73017, -38875, -14413, -29234, 72370},
                                       {752447, 8874, -58412, 73947, 17147, 62335, 16005, 8632},
                                       {90614, 85268, 54180, -18810, -48219, 6013, 78169, -79785},
                                       {1198280, -45086, 51830, -4578, 96120, 21231, 97919, 65651},
                                       {18465, -64919, 80460, 90840, -59624, -75542, 25145, -47935},
                                       {1503588, -43277, 43525, 92298, 58630, 92590, -9372, -60227},
                                       {1244857, -16835, 47385, 97715, -12640, 69028, 76212, -81102},
                                       {1410723, -60301, 31227, 93951, 73889, 81526, -72702, 68026},
                                       {25334, 94016, -82071, 35961, 66597, -30705, -44404, -38304},
                                       {277271, -67456, 84750, -51553, 21239, 81675, -99395, -4254},
                                       {249912, -85698, 29958, 57308, 48789, -78219, 4657, 34539},
                                       {373854, 85176, -95332, -1268, 57898, 15883, 50547, 83287},
                                       {740061, -10343, 87758, -11782, 19346, 70072, -36991, 44529},
                                       {146074, 49149, 52871, -7132, 56728, -33576, -49530, -62089},
                                       {251591, -60113, 29475, 34421, -76870, 62646, 29278, -15212},
                                       {22167, 87059, -29101, -5513, -21219, 22128, 7276, 57308},
                                       {821228, -76706, 98205, 23445, 67921, 24111, -48614, -41906}};

    Model model;
    auto x = model.int_vars(7, 0, 10);
    for (std::size_t i = sizeof(equations) / sizeof(equations[0]); i-- > 0;)
        linear(model, IntArgs(7, &equations[i][1]), x, IRT_EQ, equations[i][0], opt.ipl());
    branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
    ModelOutputFormat format;
    format.separator = ", ";
    output_text(model, "\tx[] = {");
    output(model, x, format);
    output_text(model, "}\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ModelOptions opt("Eq20");
    opt.solutions(0);
    opt.iterations(1000);
    opt.parse_strict(argc, argv);

    Model model = eq20_model(opt);
    run_model(opt, std::move(model));
}

// STATISTICS: example-any
