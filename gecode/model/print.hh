/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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
#ifndef GECODE_MODEL_PRINT_HH
#define GECODE_MODEL_PRINT_HH

#include <gecode/model/runtime.hh>

#include <iosfwd>
#include <string>

namespace Gecode {

    /// \addtogroup TaskModelModelOutput
    /// @{

    /**
     * \name Printing models
     *
     * Write a model as text for people to read. The format is unstable: it
     * may change between any two versions, and it is not a serialization
     * format, so programs must not parse it.
     *
     * The text has a heading with the variable and operation counts, the
     * variables, one line per operation in stream order, the objective, the
     * output declarations and the restart relaxation. Variables print as a
     * family letter (i, b, f or s) and their local index. Consecutive
     * variables with the same domain fold into one line, which shows the
     * bounds of an integer domain; the holes of a domain posted with dom()
     * print as the integer-domain table operation that holds them. An
     * operation line shows the family name, its opcode or kind, and its
     * operands or a summary of its payload, and long lists, expression trees
     * and output text are truncated. Expression records, a pending objective
     * and custom propagators, branchers, objectives and output callbacks
     * print as declarations with their operands or dependencies; printing
     * never runs a callback and does not modify the model.
     *
     * print() and operator<< are stable API; the text they write is not.
     */
    ///@{
    /**
     * Write the variables, operations, objective and output of \a model to
     * \a out, with authored local indexes.
     * \exception ModelInvalidState if \a model was moved from or consumed.
     */
    GECODE_MODEL_EXPORT void print(std::ostream& out, const Model& model);
    /**
     * Write the compiled variables, operations, objective and output of
     * \a model to \a out, with compiled indexes, after a heading with its
     * compilation level and enabled passes.
     * \exception ModelInvalidState if \a model is empty.
     */
    GECODE_MODEL_EXPORT void print(std::ostream& out, const CompiledModel& model);
    /// Print \a model to \a out as print() does and return \a out.
    inline std::ostream&
    operator<<(std::ostream& out, const Model& model) {
        print(out, model);
        return out;
    }
    /// Print \a model to \a out as print() does and return \a out.
    inline std::ostream&
    operator<<(std::ostream& out, const CompiledModel& model) {
        print(out, model);
        return out;
    }
    ///@}

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
