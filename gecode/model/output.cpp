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
#include <gecode/model.hh>
#include <gecode/model/runtime-internal.hpp>

#include <iomanip>
#include <ostream>
#include <sstream>

namespace Gecode {

    using ModelDetail::Access;
    using ModelDetail::assigned_dependency;
    using ModelDetail::dependency;
    using ModelDetail::dependency_spans;
    using ModelDetail::family_variables;
    using ModelDetail::retained_index;
    using ModelDetail::retained_positions;
    using ModelDetail::VariableFamily;

    std::span<const ModelOutputSegment>
    CompiledModel::output_segments() const noexcept {
        return (_store && _store->output) ? std::span<const ModelOutputSegment>(_store->output->segments.data(),
                                                                                _store->output->segments.size())
                                          : std::span<const ModelOutputSegment>();
    }

    std::string_view
    CompiledModel::output_text(std::size_t segment_index) const {
        if (!_store || !_store->output || segment_index >= _store->output->segments.size())
            throw ModelOutOfRange("CompiledModel::output_text: segment index out of range");
        const ModelOutputSegment& segment = _store->output->segments[segment_index];
        if (segment.kind != ModelOutputKind::Text)
            throw ModelInvalidArgument("CompiledModel::output_text: not a text segment");
        assert(segment.first <= _store->output->text.size() &&
               segment.columns <= _store->output->text.size() - segment.first);
        const char* data = segment.columns ? _store->output->text.data() + segment.first : nullptr;
        return std::string_view(data, segment.columns);
    }

    std::span<const std::uint32_t>
    CompiledModel::output_callback_dependencies(std::size_t segment_index) const {
        if (!_store || !_store->output || segment_index >= _store->output->segments.size())
            throw ModelOutOfRange("CompiledModel::output_callback_dependencies: segment index out of range");
        const ModelOutputSegment& segment = _store->output->segments[segment_index];
        if (segment.kind != ModelOutputKind::Callback)
            throw ModelInvalidArgument("CompiledModel::output_callback_dependencies: not a callback segment");
        assert(segment.first < _store->output->callback_records.size());
        const auto& record = _store->output->callback_records[segment.first];
        const std::size_t first = record.int_first;
        const std::size_t count = static_cast<std::size_t>(record.int_count) + record.bool_count
#ifdef GECODE_HAS_FLOAT_VARS
                                  + record.float_count
#endif
#ifdef GECODE_HAS_SET_VARS
                                  + record.set_count
#endif
            ;
        assert(first <= _store->output->callback_dependencies.size() &&
               count <= _store->output->callback_dependencies.size() - first);
        const std::uint32_t* data = count ? _store->output->callback_dependencies.data() + first : nullptr;
        return std::span<const std::uint32_t>(data, count);
    }

    ModelOutputContext::ModelOutputContext(const ModelSpace& solution, std::ostream& stream0,
                                           const ModelDetail::DependencySpans& dependencies) noexcept
        : ModelDependencyView(solution, dependencies, "ModelOutputContext"), _stream(&stream0) {}

    std::ostream&
    ModelOutputContext::stream() const noexcept {
        return *_stream;
    }

    int
    ModelOutputContext::int_value(std::size_t position) const {
        return assigned_dependency<IntRef>(*this, "int_value", position).val();
    }

    bool
    ModelOutputContext::bool_value(std::size_t position) const {
        return assigned_dependency<BoolRef>(*this, "bool_value", position).val() != 0;
    }

#ifdef GECODE_HAS_FLOAT_VARS
    FloatVal
    ModelOutputContext::float_value(std::size_t position) const {
        return assigned_dependency<FloatRef>(*this, "float_value", position).val();
    }

    FloatNum
    ModelOutputContext::float_med(std::size_t position) const {
        return dependency<FloatRef>(*this, "float_med", position).med();
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    IntSet
    ModelOutputContext::set_value(std::size_t position) const {
        return VariableFamily<SetRef>::value(assigned_dependency<SetRef>(*this, "set_value", position));
    }
#endif

    int
    ModelOutputContext::value(IntRef x) const {
        return assigned_dependency<IntRef>(*this, "value", x).val();
    }

    bool
    ModelOutputContext::value(BoolRef x) const {
        return assigned_dependency<BoolRef>(*this, "value", x).val() != 0;
    }

#ifdef GECODE_HAS_FLOAT_VARS
    FloatVal
    ModelOutputContext::value(FloatRef x) const {
        return assigned_dependency<FloatRef>(*this, "value", x).val();
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    IntSet
    ModelOutputContext::value(SetRef x) const {
        return VariableFamily<SetRef>::value(assigned_dependency<SetRef>(*this, "value", x));
    }
#endif

    namespace {
        /// Write \a x, or its value once assigned, with the width of \a format.
        void
        write_open_position(std::ostream& stream, IntVar x, const ModelOutputFormat& format) {
            if (format.width)
                stream << std::setw(format.width);
            if (x.assigned())
                stream << x.val();
            else
                stream << x;
        }
        /// Write \a x, or its value once assigned, as \a format says.
        void
        write_open_position(std::ostream& stream, BoolVar x, const ModelOutputFormat& format) {
            if (format.width)
                stream << std::setw(format.width);
            if (!x.assigned())
                stream << x;
            else if (format.boolalpha)
                stream << (x.val() ? "true" : "false");
            else
                stream << x.val();
        }
        /// Write the created positions of \a list with \a format.
        template <class List>
        void
        write_open_list(std::ostream& stream, const List& list, const ModelOutputFormat& format) {
            for (int i = 0; i < list.known_length(); i++) {
                if (i != 0)
                    stream << format.separator;
                write_open_position(stream, list[i], format);
            }
        }

        /// Return the variable of family \a F at compiled \a index in
        /// \a solution, which retains it.
        template <class F>
        F::Var
        output_variable(const ModelSpace& solution, std::uint32_t index) {
            const auto& variables = family_variables<F>(solution);
            index = retained_index(retained_positions<F>(solution), index);
            assert(std::cmp_less(index, variables.size()));
            return variables[static_cast<int>(index)];
        }

        /// Return the compiled indexes of row \a row of the explicit grid
        /// \a segment of \a output, or null when \a segment is strided.
        const std::uint32_t*
        explicit_grid_row(const ModelDetail::OutputStore& output, const ModelOutputSegment& segment,
                          std::uint32_t row) noexcept {
            if (segment.kind != ModelOutputKind::IntGrid ||
                segment.stride != ModelDetail::OutputStore::explicit_grid_stride || segment.size() == 0)
                return nullptr;
            assert(output.grid_indexes && segment.first <= output.grid_indexes->rows.size() &&
                   row < output.grid_indexes->rows.size() - segment.first);
            const std::uint32_t first = output.grid_indexes->rows[segment.first + row];
            assert(first <= output.grid_indexes->cells.size() &&
                   segment.columns <= output.grid_indexes->cells.size() - first);
            return output.grid_indexes->cells.data() + first;
        }

        /// Return the compiled index of cell \a row, \a column of the array
        /// or grid \a segment whose explicit row is \a explicit_row.
        std::uint32_t
        cell_index(const ModelOutputSegment& segment, const std::uint32_t* explicit_row, std::uint32_t row,
                   std::uint32_t column) noexcept {
            return explicit_row ? explicit_row[column] : segment.first + row * segment.stride + column;
        }

        /// Render \a output from the current, possibly partial state of
        /// \a solution. Output declarations retain their variables, so every
        /// output index resolves to a variable of \a solution.
        void
        render_output(std::ostream& stream, const ModelDetail::OutputStore& output, const ModelSpace& solution) {
            auto write_int = [&](std::uint32_t index, unsigned char width) {
                IntVar value = output_variable<ModelDetail::IntFamily>(solution, index);
                if (width)
                    stream << std::setw(width);
                if (value.assigned())
                    stream << value.val();
                else
                    stream << value;
            };
            auto write_bool = [&](std::uint32_t index, const ModelOutputFormat& format) {
                BoolVar value = output_variable<ModelDetail::BoolFamily>(solution, index);
                if (format.width)
                    stream << std::setw(format.width);
                if (!value.assigned())
                    stream << value;
                else if (format.boolalpha)
                    stream << (value.val() ? "true" : "false");
                else
                    stream << value.val();
            };
#ifdef GECODE_HAS_FLOAT_VARS
            auto write_float = [&](std::uint32_t index, unsigned char width) {
                FloatVar variable = output_variable<ModelDetail::FloatFamily>(solution, index);
                std::ostringstream value;
                // Keep the caller's precision and flags; the width applies below.
                value.copyfmt(stream);
                value.width(0);
                if (variable.assigned())
                    value << variable.val();
                else
                    value << variable;
                if (width)
                    stream << std::setw(width);
                stream << value.str();
            };
#endif
#ifdef GECODE_HAS_SET_VARS
            auto write_set = [&](std::uint32_t index) {
                stream << output_variable<ModelDetail::SetFamily>(solution, index);
            };
#endif
            for (const ModelOutputSegment& segment : output.segments) {
                const ModelOutputFormat& format = segment.format();
                switch (segment.kind) {
                case ModelOutputKind::Text:
                    if (segment.columns)
                        stream.write(output.text.data() + segment.first, segment.columns);
                    break;
                case ModelOutputKind::IntScalar:
                    write_int(segment.first, format.width);
                    break;
                case ModelOutputKind::BoolScalar:
                    write_bool(segment.first, format);
                    break;
#ifdef GECODE_HAS_FLOAT_VARS
                case ModelOutputKind::FloatScalar:
                    write_float(segment.first, format.width);
                    break;
#endif
#ifdef GECODE_HAS_SET_VARS
                case ModelOutputKind::SetScalar:
                    write_set(segment.first);
                    break;
#else
                // Set output needs set variables.
                case ModelOutputKind::SetScalar:
                    GECODE_NEVER;
                    break;
#endif
                case ModelOutputKind::IntArray:
                case ModelOutputKind::BoolArray:
#ifdef GECODE_HAS_FLOAT_VARS
                case ModelOutputKind::FloatArray:
#endif
                case ModelOutputKind::SetArray:
                case ModelOutputKind::IntGrid: {
                    for (std::uint32_t row = 0; row < segment.rows; row++) {
                        if (row != 0) {
                            if (segment.kind == ModelOutputKind::IntGrid) {
                                stream << format.row_separator;
                                for (unsigned int j = 0; j < format.row_indent; j++)
                                    stream.put(' ');
                            }
                        }
                        const std::uint32_t* explicit_row = explicit_grid_row(output, segment, row);
                        for (std::uint32_t column = 0; column < segment.columns; column++) {
                            if (column != 0)
                                stream << format.separator;
                            const std::uint32_t index = cell_index(segment, explicit_row, row, column);
                            if (segment.kind == ModelOutputKind::BoolArray)
                                write_bool(index, format);
#ifdef GECODE_HAS_FLOAT_VARS
                            else if (segment.kind == ModelOutputKind::FloatArray)
                                write_float(index, format.width);
#endif
#ifdef GECODE_HAS_SET_VARS
                            else if (segment.kind == ModelOutputKind::SetArray)
                                write_set(index);
#else
                            else if (segment.kind == ModelOutputKind::SetArray)
                                GECODE_NEVER;
#endif
                            else
                                write_int(index, format.width);
                        }
                    }
                    break;
                }
                case ModelOutputKind::OpenIntList:
                    write_open_list(stream, Access::open_int_lists(solution)[segment.first], format);
                    break;
                case ModelOutputKind::OpenBoolList:
                    write_open_list(stream, Access::open_bool_lists(solution)[segment.first], format);
                    break;
                case ModelOutputKind::Callback: {
                    const auto& record = output.callback_records[segment.first];
                    const auto& callback = *output.callbacks[segment.first];
                    const auto& ids = output.callback_dependencies;
                    ModelOutputContext context = Access::make<ModelOutputContext>(solution, stream,
                                                                                  dependency_spans(record, ids, ids
#ifdef GECODE_HAS_FLOAT_VARS
                                                                                                   ,
                                                                                                   ids
#endif
#ifdef GECODE_HAS_SET_VARS
                                                                                                   ,
                                                                                                   ids
#endif
                                                                                                   ));
                    callback.callback(context);
                    break;
                }
                }
            }
        }

        /// Mark compiled \a index of family \a F in \a read.
        template <class F>
        void
        mark_read(ModelDetail::FamilyArray<ModelDetail::BitPool>& read, std::uint32_t index) noexcept {
            ModelDetail::BitPool& family = read[ModelDetail::family_index<F>()];
            assert(index < family.size());
            family.set(index, true);
        }

        /// Mark in \a read the cells of the array or grid \a segment of
        /// \a output, whose variables have family \a F.
        template <class F>
        void
        mark_cell_reads(const ModelDetail::OutputStore& output, const ModelOutputSegment& segment,
                        ModelDetail::FamilyArray<ModelDetail::BitPool>& read) noexcept {
            for (std::uint32_t row = 0; row < segment.rows; row++) {
                const std::uint32_t* explicit_row = explicit_grid_row(output, segment, row);
                for (std::uint32_t column = 0; column < segment.columns; column++)
                    mark_read<F>(read, cell_index(segment, explicit_row, row, column));
            }
        }
    } // namespace

    void
    ModelDetail::mark_output_reads(const OutputStore& output, const HandleMap* handles, FamilyArray<BitPool>& read) {
        for (const ModelOutputSegment& segment : output.segments) {
            switch (segment.kind) {
            case ModelOutputKind::Text:
            // Open lists hold their own variables.
            case ModelOutputKind::OpenIntList:
            case ModelOutputKind::OpenBoolList:
                break;
            case ModelOutputKind::IntScalar:
                mark_read<IntFamily>(read, segment.first);
                break;
            case ModelOutputKind::BoolScalar:
                mark_read<BoolFamily>(read, segment.first);
                break;
#ifdef GECODE_HAS_FLOAT_VARS
            case ModelOutputKind::FloatScalar:
                mark_read<FloatFamily>(read, segment.first);
                break;
            case ModelOutputKind::FloatArray:
                mark_cell_reads<FloatFamily>(output, segment, read);
                break;
#endif
#ifdef GECODE_HAS_SET_VARS
            case ModelOutputKind::SetScalar:
                mark_read<SetFamily>(read, segment.first);
                break;
            case ModelOutputKind::SetArray:
                mark_cell_reads<SetFamily>(output, segment, read);
                break;
#else
            // Set output needs set variables.
            case ModelOutputKind::SetScalar:
            case ModelOutputKind::SetArray:
                GECODE_NEVER;
                break;
#endif
            case ModelOutputKind::IntArray:
            case ModelOutputKind::IntGrid:
                mark_cell_reads<IntFamily>(output, segment, read);
                break;
            case ModelOutputKind::BoolArray:
                mark_cell_reads<BoolFamily>(output, segment, read);
                break;
            case ModelOutputKind::Callback: {
                // Without a handle map no callback dependency resolves.
                if (handles == nullptr)
                    break;
                const OutputCallbackRecord& record = output.callback_records[segment.first];
                const Pool<std::uint32_t>& ids = output.callback_dependencies;
                mark_dependency_reads(*handles,
                                      dependency_spans(record, ids, ids
#ifdef GECODE_HAS_FLOAT_VARS
                                                       ,
                                                       ids
#endif
#ifdef GECODE_HAS_SET_VARS
                                                       ,
                                                       ids
#endif
                                                       ),
                                      read);
                break;
            }
            }
        }
    }

    void
    CompiledModel::render(std::ostream& stream, const ModelSpace& solution) const {
        if (!_store)
            throw ModelInvalidState("CompiledModel::render: empty artifact");
        if (_runtime != Access::runtime(solution))
            throw ModelInvalidHandle("CompiledModel::render: unrelated solution");
        if (_runtime->output)
            render_output(stream, *_runtime->output, solution);
    }

    void
    ModelSpace::render(std::ostream& stream) const {
        if (_runtime->output)
            render_output(stream, *_runtime->output, *this);
    }

} // namespace Gecode

// STATISTICS: model-any
