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

#include <atomic>

namespace Gecode {

    /// Object for storing solution values
    class GECODE_VTABLE_EXPORT FloatSolutionValues::Storage : public SharedHandle::Object {
    public:
        /// Mutex to serialize updates
        Support::Mutex m;
        /// Number of positions
        int n;
        /// Whether values have been stored, set after the values are stored
        std::atomic<bool> filled;
        /// Stored values
        std::atomic<FloatNum>* v;
        /// Initialize for \a n positions with no stored values
        Storage(int n);
        /// Delete object
        GECODE_FLOAT_EXPORT ~Storage() override;
    };

    forceinline FloatSolutionValues::Storage&
    FloatSolutionValues::object() const {
        return static_cast<FloatSolutionValues::Storage&>(*SharedHandle::object());
    }

    forceinline FloatSolutionValues::FloatSolutionValues() = default;

    forceinline bool
    FloatSolutionValues::empty() const {
        return !object().filled.load(std::memory_order_acquire);
    }
    forceinline int
    FloatSolutionValues::size() const {
        return object().n;
    }
    forceinline FloatNum
    FloatSolutionValues::operator[](int i) const {
        assert((i >= 0) && (i < object().n));
        return object().v[i].load(std::memory_order_relaxed);
    }

} // namespace Gecode

// STATISTICS: float-branch
