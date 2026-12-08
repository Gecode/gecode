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

#include <gecode/flatzinc/branch.hh>

namespace Test::FlatZinc { namespace {
    /// Verify that the combined variable selections keep their decay.
    class IntBoolDecay : public Base {
    private:
        static bool
        keeps_decay(const Gecode::FlatZinc::IntBoolVarBranch& b) {
            return b.decay() == 0.5;
        }

    public:
        IntBoolDecay() : Base("FlatZinc::Branching::IntBoolDecay") {}

        bool
        run() override {
            using namespace Gecode::FlatZinc;
            return keeps_decay(int_bool_var_afc_max(0.5)) && keeps_decay(int_bool_var_afc_size_max(0.5)) &&
                   keeps_decay(int_bool_var_action_max(0.5)) && keeps_decay(int_bool_var_action_size_max(0.5));
        }
    };

    IntBoolDecay int_bool_decay;
}} // namespace Test::FlatZinc

// STATISTICS: test-flatzinc
