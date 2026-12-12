/*
 *  Main authors:
 *     The Gecode team
 *
 *  Copyright:
 *     The Gecode team, 2026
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
#ifndef GECODE_MODEL_RECORDS_EXPRESSION_HH
#define GECODE_MODEL_RECORDS_EXPRESSION_HH

#include <gecode/model.hh>
#include <gecode/model/passes.hh>

namespace Gecode {

    /// \addtogroup TaskModelModelIntRecords
    /// @{

    /**
     * How a ModelIntExpressionRecord uses its expressions: Materialize makes
     * result() equal to the left expression, Relation posts the left
     * expression relation() the right one, and Reify reifies that relation by
     * reification().
     */
    enum class ModelIntExpressionUse : unsigned char { Materialize, Relation, Reify };

    /**
     * Accessor of one integer expression record that expression legalization
     * has not yet decomposed.
     *
     * The accessor does not expose the Model::IntExpr operands. Their
     * variable handles name the variables of the store that holds the
     * record, and a replacement builder rejects them once an earlier pass's
     * edits have remapped that store.
     */
    class GECODE_MODEL_EXPORT ModelIntExpressionRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelIntExpressionRecord(const void* record) noexcept : _record(record) {}

    public:
        /// How the record uses its expressions.
        ModelIntExpressionUse use() const noexcept;
        /// The relation of Relation and Reify.
        IntRelType relation() const noexcept;
        /// The integer result of Materialize, zero otherwise.
        std::uint32_t result() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
    };

    /// Inspection of the integer expression records during a pass callback.
    class GECODE_MODEL_EXPORT ModelIntExpression {
    public:
        /// The integer expression records of the callback's entry operations.
        static ModelPassRecords<ModelIntExpressionRecord> records(const ModelPassContext&);
    };

    /**
     * How a ModelBoolExpressionRecord uses its expression: Post requires it
     * to hold, Materialize makes result() equal to it, and Reify reifies it
     * by reification().
     */
    enum class ModelBoolExpressionUse : unsigned char { Post, Materialize, Reify };

    /**
     * Accessor of one Boolean expression record that expression legalization
     * has not yet decomposed.
     *
     * The accessor does not expose the Model::BoolExpr operand, for the
     * reason given at ModelIntExpressionRecord.
     */
    class GECODE_MODEL_EXPORT ModelBoolExpressionRecord {
        friend struct ModelDetail::Access;
        template <class>
        friend class ModelPassRecords;
        const void* _record;
        explicit ModelBoolExpressionRecord(const void* record) noexcept : _record(record) {}

    public:
        /// How the record uses its expression.
        ModelBoolExpressionUse use() const noexcept;
        /// The Boolean result of Materialize, zero otherwise.
        std::uint32_t result() const noexcept;
        /// The reification.
        ModelReification reification() const noexcept;
    };

    /// Inspection of the Boolean expression records during a pass callback.
    class GECODE_MODEL_EXPORT ModelBoolExpression {
    public:
        /// The Boolean expression records of the callback's entry operations.
        static ModelPassRecords<ModelBoolExpressionRecord> records(const ModelPassContext&);
    };

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
