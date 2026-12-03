/*
 *  Main author:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2008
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

namespace Gecode {

    forceinline
    // NOLINTNEXTLINE(modernize-use-equals-default)
    IntMinimizeSpace::IntMinimizeSpace(IntMinimizeSpace& s)
        : Space(s) {}

    forceinline
    // NOLINTNEXTLINE(modernize-use-equals-default)
    IntMaximizeSpace::IntMaximizeSpace(IntMaximizeSpace& s)
        : Space(s) {}

    forceinline
    // NOLINTNEXTLINE(modernize-use-equals-default)
    IntLexMinimizeSpace::IntLexMinimizeSpace(IntLexMinimizeSpace& s)
        : Space(s) {}

    forceinline
    IntLexMaximizeSpace::IntLexMaximizeSpace(IntLexMaximizeSpace& s)
        : Space(s) {}

#ifdef GECODE_HAS_FLOAT_VARS

    forceinline
    FloatMinimizeSpace::FloatMinimizeSpace(FloatNum s, FloatNum rs)
        : step(s), rel_step(rs) {
        if (!(std::isfinite(s) && (s >= 0.0)) || !((rs >= 0.0) && (rs < 1.0)))
            throw MiniModel::ArgumentOutOfRange("FloatMinimizeSpace::FloatMinimizeSpace");
    }

    forceinline
    // NOLINTNEXTLINE(modernize-use-equals-default)
    FloatMinimizeSpace::FloatMinimizeSpace(FloatMinimizeSpace& s)
        : Space(s), step(s.step), rel_step(s.rel_step) {}

    forceinline
    FloatMaximizeSpace::FloatMaximizeSpace(FloatNum s, FloatNum rs)
        : step(s), rel_step(rs) {
        if (!(std::isfinite(s) && (s >= 0.0)) || !((rs >= 0.0) && (rs < 1.0)))
            throw MiniModel::ArgumentOutOfRange("FloatMaximizeSpace::FloatMaximizeSpace");
    }

    forceinline
    FloatMaximizeSpace::FloatMaximizeSpace(FloatMaximizeSpace& s)
        : Space(s), step(s.step), rel_step(s.rel_step) {}

#endif

} // namespace Gecode

// STATISTICS: minimodel-search
