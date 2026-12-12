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
#ifndef GECODE_MODEL_INSPECTION_INTERNAL_HPP
#define GECODE_MODEL_INSPECTION_INTERNAL_HPP

#include <gecode/model/passes-internal.hpp>
#include <gecode/model/record-families.hpp>

#include <cassert>

namespace Gecode::ModelDetail {

    /**
     * \name Helpers of the family inspectors
     *
     * The accessor classes of the family headers hold a pointer to their
     * store record; these helpers build their views and read their records.
     */
    //@{
    /// Return the active entry operations of \a view in \a context.
    template <class Record>
    ModelPassRecords<Record>
    pass_records(const ModelPassContext& context, PassView view) {
        return Access::make<ModelPassRecords<Record>>(context, static_cast<unsigned char>(view),
                                                      pass_view_size(context, view));
    }

    /// Return the store record that accessor storage \a record refers to.
    template <class Stored>
    const Stored&
    stored(const void* record) noexcept {
        return *static_cast<const Stored*>(record);
    }

    /// Return the view of \a count entries of \a values from \a first.
    /// Recorders and rebuilds keep payload ranges in bounds.
    template <class T>
    std::span<const T>
    inspector_payload(const Pool<T>& values, std::size_t first, std::size_t count) noexcept {
        assert(first <= values.size() && count <= values.size() - first);
        return {count ? values.data() + first : nullptr, count};
    }

    /// Return the accessor view of \a count records of \a records from
    /// \a first.
    template <class Record, class Stored>
    ModelRecordView<Record>
    inspector_records(const Pool<Stored>& records, std::size_t first, std::size_t count) {
        assert(first <= records.size() && count <= records.size() - first);
        return Access::make<ModelRecordView<Record>>(static_cast<const void*>(count ? records.data() + first : nullptr),
                                                     count, sizeof(Stored));
    }

    /// Return the store of \a context after checking that an entry
    /// operation of \a view uses \a record.
    inline const Store&
    entry_store(const ModelPassContext& context, PassView view, std::size_t record) {
        require_entry_record(context, view, record);
        return pass_store(context);
    }

    /// Return the reification of a record that is \a reified by \a control in
    /// \a mode, or by the literal \a literal when it is 1 (false) or 2 (true).
    inline ModelReification
    make_reification(bool reified, std::uint32_t control, unsigned int mode, unsigned int literal) noexcept {
        ModelReification r;
        if (!reified)
            return r;
        r.mode = static_cast<ReifyMode>(mode);
        if (literal != 0)
            r.literal = literal == 2;
        else
            r.control = control;
        return r;
    }

    /// Return an empty variable view.
    inline std::span<const std::uint32_t>
    no_variables() noexcept {
        return {};
    }
    //@}

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
