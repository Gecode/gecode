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

namespace Gecode {

    /// Object for storing solution values
    class GECODE_VTABLE_EXPORT IntSolutionValues::Storage : public SharedHandle::Object {
    public:
        /// Mutex to serialize updates
        Support::Mutex m;
        /// Number of positions
        int n;
        /// Whether values have been stored, set after the values are stored
        std::atomic<bool> filled;
        /// Stored values
        std::atomic<int>* v;
        /// Initialize for \a n positions with no stored values
        Storage(int n);
        /// Store the values of the assigned variables \a x
        template <class VarArgs>
        void update(const VarArgs& x, const char* l);
        /// Delete object
        GECODE_INT_EXPORT ~Storage() override;
    };

    forceinline IntSolutionValues::Storage&
    IntSolutionValues::object() const {
        return static_cast<IntSolutionValues::Storage&>(*SharedHandle::object());
    }

    forceinline IntSolutionValues::IntSolutionValues() = default;

    forceinline bool
    IntSolutionValues::empty() const {
        return !object().filled.load(std::memory_order_acquire);
    }
    forceinline int
    IntSolutionValues::size() const {
        return object().n;
    }
    forceinline int
    IntSolutionValues::operator[](int i) const {
        assert((i >= 0) && (i < object().n));
        return object().v[i].load(std::memory_order_relaxed);
    }

} // namespace Gecode

// STATISTICS: int-branch
