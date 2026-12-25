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
#include <gecode/model.hh>
#include <gecode/model/compile-internal.hpp>

#include <string>

namespace Gecode::ModelDetail {

    namespace {

        /// Throw unless the \a count terms from \a first in \a payload, of
        /// operation \a operation, have nonzero coefficients and ascending
        /// variables.
        template <class Terms>
        void
        validate_normalized_terms(const Terms& payload, std::uint32_t first, std::uint32_t count,
                                  const std::string& key, std::size_t operation) {
            if (first > payload.size() || count > payload.size() - first)
                throw ModelInvalidState("Model::compile: pass '" + key + "': invalid linear span at operation " +
                                        std::to_string(operation));
            for (std::uint32_t i = 0; i < count; ++i)
                if (payload[first + i].coefficient == 0 ||
                    (i && payload[first + i - 1].variable >= payload[first + i].variable))
                    throw ModelInvalidState("Model::compile: pass '" + key +
                                            "': normalization postcondition failed at operation " +
                                            std::to_string(operation));
        }

    } // namespace

    void
    validate_normalized(const Store& s, const std::string& key) {
        for (std::size_t i = 0; i < s.operations.size(); ++i) {
            const auto& operation = s.operations[i];
            if (operation.kind == OperationKind::Linear || operation.kind == OperationKind::Reified) {
                const auto index = operation.kind == OperationKind::Linear
                                       ? operation.index
                                       : s.core->reifications[operation.index].linear;
                const auto& row = s.linears[index];
                validate_normalized_terms(s.linear_terms, row.first, row.count, key, i);
            } else if (operation.kind == OperationKind::BoolLinear) {
                const auto& row = s.core->bool_linears[operation.index];
                validate_normalized_terms(s.core->bool_linear_terms, row.first, row.count, key, i);
            }
        }
    }

} // namespace Gecode::ModelDetail

// STATISTICS: model-any
