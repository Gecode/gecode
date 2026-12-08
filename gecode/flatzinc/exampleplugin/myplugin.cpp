/*
 *  Main authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Guido Tack, 2010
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

#include <QObject>

#include "myplugin.hh"

namespace {
    // This callback executes during search, after plugin posting has returned.
    int
    maximum(const Gecode::Space&, Gecode::IntVar variable, int) {
        return variable.max();
    }

    void
    validate(Gecode::FlatZinc::AST::Node* node) {
        using namespace Gecode::FlatZinc;
        if (!node)
            throw AST::TypeError("myplugin expects an array of variables");
        if (auto* array = dynamic_cast<AST::Array*>(node)) {
            for (AST::Node* child : array->a)
                validate(child);
        } else if (!node->is_int_var() && !node->is_bool_var() && !node->is_set_var() && !node->is_float_var()) {
            throw AST::TypeError("myplugin expects an array of variables");
        }
    }
} // namespace

void
MyPlugin::branch(Gecode::FlatZinc::BranchContext& context, Gecode::FlatZinc::AST::Call* call) {
    using namespace Gecode;
    validate(call->args->get_array());
    Gecode::branch(context.home, context.ints, INT_VAR_NONE(), INT_VAL(maximum));
    Gecode::branch(context.home, context.bools, BOOL_VAR_NONE(), BOOL_VAL_MAX());
#ifdef GECODE_HAS_SET_VARS
    Gecode::branch(context.home, context.sets, SET_VAR_NONE(), SET_VAL_MAX_INC());
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    Gecode::branch(context.home, context.floats, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MAX());
#endif
}
