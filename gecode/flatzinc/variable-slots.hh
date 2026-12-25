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

#ifndef GECODE_FLATZINC_VARIABLE_SLOTS_HH
#define GECODE_FLATZINC_VARIABLE_SLOTS_HH

#include <cstddef>
#include <unordered_map>
#include <utility>
#include <vector>

namespace Gecode::FlatZinc {

    /// The variable families of FlatZinc declarations
    enum class VariableFamily { Int, Bool, Set, Float };

    /**
     * \brief Compact slots for the FlatZinc declarations that parsed
     *   expressions reference
     *
     * Output items and gecode_search plugin calls refer to declarations by
     * their AST index. Both record each referenced declaration once, in the
     * order of its first reference, and address it by its position in that
     * order: its slot.
     */
    class VariableSlots {
    public:
        /// Slots for \a ints integer, \a bools Boolean, \a sets set and
        /// \a floats float declarations
        VariableSlots(std::size_t ints, std::size_t bools, std::size_t sets, std::size_t floats)
            : counts{ints, bools, sets, floats} {}
        /**
         * \brief The slot of the declaration \a source of \a family
         *
         * The first reference to a declaration gives it the next free slot.
         * Returns -1 when \a source is no declaration index of \a family.
         */
        int
        slot(VariableFamily family, int source) {
            const std::size_t f = static_cast<std::size_t>(family);
            if ((source < 0) || (std::cmp_greater_equal(source, counts[f])))
                return -1;
            const auto inserted = slot_of[f].emplace(source, static_cast<int>(referenced[f].size()));
            if (inserted.second)
                referenced[f].push_back(source);
            return inserted.first->second;
        }
        /// The referenced declarations of \a family, in slot order
        const std::vector<int>&
        sources(VariableFamily family) const {
            return referenced[static_cast<std::size_t>(family)];
        }

    private:
        /// The number of declarations of each family
        std::size_t counts[4];
        /// The slot of each referenced declaration; storage grows with the
        /// referenced declarations, not with \a counts
        std::unordered_map<int, int> slot_of[4];
        /// The referenced declarations of each family, in slot order
        std::vector<int> referenced[4];
    };

} // namespace Gecode::FlatZinc

#endif

// STATISTICS: flatzinc-any
