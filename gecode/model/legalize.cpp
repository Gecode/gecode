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
#include <gecode/model/legalize-internal.hpp>
#ifdef GECODE_HAS_FAULT_INJECTION
#include <gecode/support/failpoint.hpp>
#endif

namespace Gecode::ModelDetail {

    void
    compilation_check() {
#ifdef GECODE_HAS_FAULT_INJECTION
        Support::FailPoint::check(Support::FailPoint::Phase::ModelCompilation);
#endif
    }

    IntRelType
    complement(IntRelType relation) {
        switch (relation) {
        case IRT_EQ:
            return IRT_NQ;
        case IRT_NQ:
            return IRT_EQ;
        case IRT_LQ:
            return IRT_GR;
        case IRT_LT:
            return IRT_GQ;
        case IRT_GQ:
            return IRT_LT;
        case IRT_GR:
            return IRT_LQ;
        default:
            GECODE_NEVER;
            return IRT_EQ;
        }
    }

#ifdef GECODE_HAS_FLOAT_VARS
    FloatRelType
    swap(FloatRelType relation) {
        switch (relation) {
        case FRT_LQ:
            return FRT_GQ;
        case FRT_LT:
            return FRT_GR;
        case FRT_GQ:
            return FRT_LQ;
        case FRT_GR:
            return FRT_LT;
        default:
            return relation;
        }
    }

    FloatRelType
    complement(FloatRelType relation) {
        switch (relation) {
        case FRT_EQ:
            return FRT_NQ;
        case FRT_NQ:
            return FRT_EQ;
        case FRT_LQ:
            return FRT_GR;
        case FRT_LT:
            return FRT_GQ;
        case FRT_GQ:
            return FRT_LT;
        case FRT_GR:
            return FRT_LQ;
        default:
            GECODE_NEVER;
            return FRT_EQ;
        }
    }
#endif

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
