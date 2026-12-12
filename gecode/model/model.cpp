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
#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/model-internal.hpp>
#include <gecode/model/records/element.hh>
#include <gecode/model/records/table.hh>
#include <gecode/model/records/arithmetic.hh>
#include <gecode/model/records/flow.hh>

#include <atomic>
#include <cmath>
#include <limits>
#include <memory>
#include <optional>
#include <type_traits>
#include <utility>

namespace Gecode {

    using ModelDetail::Access;
    using ModelDetail::handle_index;
    using ModelDetail::make_handle;

    namespace {
        const ModelOutputFormat&
        default_output_format() {
            static const ModelOutputFormat format;
            return format;
        }
    } // namespace

    ModelOutputSegment::ModelOutputSegment(std::uint32_t first, std::uint32_t stride, std::uint32_t rows,
                                           std::uint32_t columns, ModelOutputKind kind, const ModelOutputFormat& format)
        : first(first), stride(stride), rows(rows), columns(columns), kind(kind) {
        const ModelOutputFormat& defaults = default_output_format();
        if (format.separator != defaults.separator || format.row_separator != defaults.row_separator ||
            format.width != defaults.width || format.row_indent != defaults.row_indent ||
            format.boolalpha != defaults.boolalpha)
            _format = SharedData<ModelOutputFormat>(format);
    }

    const ModelOutputFormat&
    ModelOutputSegment::format() const {
        return _format ? _format() : default_output_format();
    }

    namespace ModelDetail {

        NormalizedIntExpr
        IntNormalizer::normalize(const Store& s, const Model::IntExpr& left, const Model::IntExpr* right,
                                 const char* where) {
            if (!Access::valid(left) || (right && !Access::valid(*right)))
                throw Int::ArgumentSizeMismatch(where);
            struct RawTerm {
                std::uint64_t id;
                std::int64_t coefficient;
                bool boolean;
                int sign;
            };
            Region region;
            RawTerm* terms = region.alloc<RawTerm>(Access::size(left) + (right ? Access::size(*right) : 0));
            std::size_t count = 0;
            auto collect = [&](const Model::IntExpr& expression, int sign) {
                for (std::size_t i = 0; i < Access::size(expression); ++i) {
                    const auto& term = Access::term(expression, i);
                    if (term.boolean)
                        construction_validate<BoolFamily>(s, term.id, where);
                    else
                        construction_validate<IntFamily>(s, term.id, where);
                    terms[count++] = {term.id, term.coefficient, term.boolean, sign};
                }
            };
            collect(left, 1);
            if (right)
                collect(*right, -1);
            NormalizedIntExpr result;
            WideSum constant(Access::constant(left));
            if (right)
                constant.subtract(Access::constant(*right));
            if (!constant.fits_int64())
                throw ModelLimitExceeded(std::string(where) + ": affine constant overflow");
            result.constant = constant.value();
            const auto less = [](const RawTerm& a, const RawTerm& b) {
                return a.boolean < b.boolean || (a.boolean == b.boolean && a.id < b.id);
            };
            if (!std::is_sorted(terms, terms + count, less))
                std::sort(terms, terms + count, less);
            result.terms.reserve(count);
            for (std::size_t i = 0; i < count;) {
                const std::uint64_t id = terms[i].id;
                const bool boolean = terms[i].boolean;
                WideSum coefficient;
                do {
                    if (terms[i].sign == 1)
                        coefficient.add(terms[i].coefficient);
                    else
                        coefficient.subtract(terms[i].coefficient);
                    ++i;
                } while (i < count && terms[i].id == id && terms[i].boolean == boolean);
                if (coefficient.high == 0 && coefficient.low == 0)
                    continue;
                if (!coefficient.within(Int::Limits::min, Int::Limits::max))
                    throw Int::OutOfLimits(where);
                result.terms.push_back({id, handle_index(id), static_cast<int>(coefficient.value()), boolean});
            }
            if (result.terms.size() > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(std::string(where) + ": too many affine terms");
            return result;
        }

        void
        append_bool_views(StoreEdit& edit, Store& s, NormalizedIntExpr& expression) {
            std::size_t count = 0;
            for (const auto& term : expression.terms)
                if (term.boolean)
                    ++count;
            if (count == 0)
                return;
            Pool<BoolIntRecord>& views = edit.family(s.core).bool_ints;
            std::uint32_t variable =
                edit.append_variables(s.int_domains, s.int_retained, count, IntDomain{0, 1}, false);
            std::uint32_t record = edit.reserve(views, count);
            (void)edit.reserve(s.operations, count);
            for (auto& term : expression.terms) {
                if (!term.boolean)
                    continue;
                views.push_back({term.variable, variable, static_cast<unsigned char>(BoolIntOpcode::Bool2Int), 0,
                                 static_cast<unsigned char>(IPL_DEF), 0});
                (void)edit.append_operation(OperationKind::Bool2Int, record++);
                term.variable = variable++;
            }
        }

    } // namespace ModelDetail

    namespace {
        struct PropagatorCallback final : ModelDetail::CustomCallback {
            const ModelPropagatorCallback callback;
            PropagatorCallback(std::string name, ModelPropagatorCallback callback0)
                : CustomCallback(std::move(name)), callback(std::move(callback0)) {}
            void
            post(ModelPropagatorContext& context) const override {
                callback(context);
            }
        };

        struct BrancherCallback final : ModelDetail::CustomCallback {
            const ModelBrancherCallback callback;
            BrancherCallback(std::string name, ModelBrancherCallback callback0)
                : CustomCallback(std::move(name)), callback(std::move(callback0)) {}
            void
            post(ModelBrancherContext& context) const override {
                callback(context);
            }
        };

        std::atomic<std::uint64_t> next_origin(1);

        std::int64_t
        checked_add(std::int64_t a, std::int64_t b) {
            if ((b > 0 && a > std::numeric_limits<std::int64_t>::max() - b) ||
                (b < 0 && a < std::numeric_limits<std::int64_t>::min() - b))
                throw ModelLimitExceeded("Model::IntExpr: integer overflow");
            return a + b;
        }

        std::int64_t
        checked_multiply(std::int64_t a, int b) {
            return ModelDetail::checked_multiply(a, b, "Model::IntExpr");
        }

        /// Reject a second objective declaration for the model of \a s.
        void
        reject_second_objective(const ModelDetail::Store& s, const char* location) {
            if (s.objective.declared())
                throw ModelInvalidArgument(std::string(location) + ": model already has an objective");
        }

        /// Return an objective of \a kind and \a sense that the model of
        /// \a s declares.
        ModelDetail::Objective
        new_objective(const ModelDetail::Store& s, ModelDetail::ObjectiveKind kind, Sense sense) {
            ModelDetail::Objective objective;
            objective.kind = kind;
            objective.sense = sense;
            objective.declaration = s.origin;
            return objective;
        }

#ifdef GECODE_HAS_FLOAT_VARS
        void
        validate_float(const ModelDetail::Store& s, std::uint64_t id, const char* where) {
            ModelDetail::construction_validate<ModelDetail::FloatFamily>(s, id, where);
        }
#endif
#ifdef GECODE_HAS_SET_VARS
        void
        validate_set(const ModelDetail::Store& s, std::uint64_t id, const char* where) {
            ModelDetail::construction_validate<ModelDetail::SetFamily>(s, id, where);
        }
#endif

        /// Retain the auxiliary variable \a id of family \a F and return its reference.
        template <class F>
        F::Ref
        keep_variable(std::unique_ptr<ModelDetail::Store>& store, std::uint64_t id) {
            ModelDetail::Store& s = ModelDetail::construction_store(store, "Model::keep");
            ModelDetail::construction_validate<F>(s, id, "Model::keep");
            ModelDetail::ValuePtr<ModelDetail::BitPool>& retained = F::retained(s);
            const std::uint32_t index = handle_index(id);
            if (retained && !(*retained)[index]) {
                ModelDetail::StoreEdit edit(s, "Model::keep");
                edit.commit();
                retained->set(index, true);
            }
            return Access::make<typename F::Ref>(id);
        }

        /**
         * Throw unless \a s retains the \a rows by \a columns variables of
         * family \a F from \a first with \a stride. A copy of the model may
         * have kept an auxiliary that \a s did not.
         */
        template <class F>
        void
        require_retained_cells(const ModelDetail::Store& s, std::uint32_t first, std::uint32_t stride,
                               std::uint32_t rows, std::uint32_t columns, const char* location) {
            const ModelDetail::ValuePtr<ModelDetail::BitPool>& retained = F::retained(s);
            if (!retained)
                return;
            for (std::uint32_t row = 0; row < rows; row++)
                for (std::uint32_t column = 0; column < columns; column++)
                    if (!(*retained)[first + row * stride + column])
                        throw ModelInvalidHandle(std::string(location) +
                                                 ": variable is an auxiliary; retain it with Model::keep");
        }

        void
        validate_int(const ModelDetail::Store& s, std::uint64_t id, const char* location) {
            ModelDetail::construction_validate<ModelDetail::IntFamily>(s, id, location);
        }

        void
        validate_bool(const ModelDetail::Store& s, std::uint64_t id, const char* location) {
            ModelDetail::construction_validate<ModelDetail::BoolFamily>(s, id, location);
        }

        /// Return the variable id of dependency \a expression. Compositions are
        /// rejected; a default handle keeps id zero for validation to report.
        std::uint64_t
        dependency_id(const Model::IntExpr& expression, const char* location) {
            return ModelDetail::IntIdentity::extract(expression, location).id();
        }
        std::uint64_t
        dependency_id(const Model::BoolExpr& expression, const char* location) {
            return ModelDetail::BoolIdentity::extract(expression, location).id();
        }
#ifdef GECODE_HAS_FLOAT_VARS
        std::uint64_t
        dependency_id(const Model::FloatExpr& expression, const char* location) {
            return ModelDetail::FloatIdentity::require(expression, location);
        }
#endif
#ifdef GECODE_HAS_SET_VARS
        std::uint64_t
        dependency_id(const Model::SetExpr& expression, const char* location) {
            return ModelDetail::SetIdentity::extract(expression, location).id();
        }
#endif

        /// Throw unless every entry of \a dependencies is a variable of \a s.
        void
        validate_dependencies(const ModelDetail::Store& s, const ModelDependencies& dependencies,
                              const char* location) {
            for (const Model::IntExpr& expression : dependencies.integers)
                validate_int(s, dependency_id(expression, location), location);
            for (const Model::BoolExpr& expression : dependencies.booleans)
                validate_bool(s, dependency_id(expression, location), location);
#ifdef GECODE_HAS_FLOAT_VARS
            for (const Model::FloatExpr& expression : dependencies.floats)
                validate_float(s, dependency_id(expression, location), location);
#endif
#ifdef GECODE_HAS_SET_VARS
            for (const Model::SetExpr& expression : dependencies.sets)
                validate_set(s, dependency_id(expression, location), location);
#endif
        }

        /// Throw unless \a s retains every entry of \a dependencies, which
        /// excludes auxiliaries that were not kept.
        void
        require_retained(const ModelDetail::Store& s, const ModelDependencies& dependencies, const char* location) {
            auto require = [location](const auto& retained, const auto& expressions, const char* family) {
                if (!retained)
                    return;
                for (const auto& expression : expressions)
                    if (!(*retained)[handle_index(dependency_id(expression, location))])
                        throw ModelInvalidHandle(std::string(location) + ": " + family +
                                                 " dependency is an auxiliary; retain it with Model::keep");
            };
            require(s.int_retained, dependencies.integers, "integer");
            require(s.bool_retained, dependencies.booleans, "Boolean");
#ifdef GECODE_HAS_FLOAT_VARS
            require(s.float_retained, dependencies.floats, "float");
#endif
#ifdef GECODE_HAS_SET_VARS
            require(s.set_retained, dependencies.sets, "set");
#endif
        }

        /// Return the number of entries of a dependency family.
        template <class Args>
        std::size_t
        dependency_count(const Args& expressions) noexcept {
            return static_cast<std::size_t>(expressions.size());
        }

        /**
         * Append, within \a edit, the local indexes of validated \a expressions
         * to \a indexes and return the position of the first.
         */
        template <class Args>
        std::uint32_t
        append_dependencies(ModelDetail::StoreEdit& edit, ModelDetail::Pool<std::uint32_t>& indexes,
                            const Args& expressions, const char* location) {
            const std::uint32_t first = edit.reserve(indexes, dependency_count(expressions));
            for (const auto& expression : expressions)
                indexes.push_back(handle_index(dependency_id(expression, location)));
            return first;
        }

        /// Return the local indexes of validated \a expressions.
        template <class Args>
        ModelDetail::Pool<std::uint32_t>
        dependency_indexes(const Args& expressions, const char* location) {
            ModelDetail::Pool<std::uint32_t> indexes;
            indexes.reserve(dependency_count(expressions));
            for (const auto& expression : expressions)
                indexes.push_back(handle_index(dependency_id(expression, location)));
            return indexes;
        }

    } // namespace

    void
    ModelDetail::record_custom(Store& s, const ModelDependencies& dependencies,
                               std::shared_ptr<const CustomCallback> callback, OperationKind kind,
                               const char* location) {
        validate_dependencies(s, dependencies, location);
        ModelDetail::StoreEdit edit(s, location);
        ModelDetail::CustomStore& custom = edit.family(s.custom);
        const std::uint32_t int_first =
            append_dependencies(edit, custom.int_dependencies, dependencies.integers, location);
        const std::uint32_t bool_first =
            append_dependencies(edit, custom.bool_dependencies, dependencies.booleans, location);
#ifdef GECODE_HAS_FLOAT_VARS
        const std::uint32_t float_first =
            append_dependencies(edit, custom.float_dependencies, dependencies.floats, location);
#endif
#ifdef GECODE_HAS_SET_VARS
        const std::uint32_t set_first = append_dependencies(edit, custom.set_dependencies, dependencies.sets, location);
#endif
        (void)edit.reserve(custom.callbacks, 1);
        custom.callbacks.push_back(std::move(callback));
        const std::uint32_t record = edit.reserve(custom.records, 1);
        custom.records.push_back({int_first, bool_first,
                                  static_cast<std::uint32_t>(dependency_count(dependencies.integers)),
                                  static_cast<std::uint32_t>(dependency_count(dependencies.booleans))
#ifdef GECODE_HAS_FLOAT_VARS
                                      ,
                                  float_first, static_cast<std::uint32_t>(dependency_count(dependencies.floats))
#endif
#ifdef GECODE_HAS_SET_VARS
                                                   ,
                                  set_first, static_cast<std::uint32_t>(dependency_count(dependencies.sets))
#endif
        });
        (void)edit.append_operation(kind, record);
        edit.commit();
    }

    namespace {

        void
        record_output_descriptor(ModelDetail::Store& s, ModelOutputKind kind, std::uint32_t first, std::uint32_t stride,
                                 std::uint32_t rows, std::uint32_t columns, const ModelOutputFormat& format,
                                 const char* location) {
            ModelOutputSegment segment(first, stride, rows, columns, kind, format);
            ModelDetail::StoreEdit edit(s, location);
            ModelDetail::OutputStore& output = edit.family(s.output);
            (void)edit.reserve(output.segments, 1);
            output.segments.push_back(std::move(segment));
            edit.commit();
        }

        /// Record the matrix \a variables as one \a kind array segment per
        /// row, with the row separator and indent of \a format as text
        /// between rows, so it renders as an integer grid does.
        template <class Matrix>
        void
        record_output_rows(ModelDetail::Store& s, const Matrix& variables, ModelOutputKind kind,
                           const ModelOutputFormat& format, const char* location) {
            const std::uint32_t rows = Access::rows(variables);
            const std::uint32_t columns = Access::columns(variables);
            const std::uint32_t gaps = rows == 0 ? 0 : rows - 1;
            std::string between = format.row_separator;
            between.append(format.row_indent, ' ');
            ModelDetail::StoreEdit edit(s, location);
            ModelDetail::OutputStore& output = edit.family(s.output);
            std::uint32_t text = edit.reserve(output.text, static_cast<std::size_t>(gaps) * between.size());
            (void)edit.reserve(output.segments, static_cast<std::size_t>(rows) + gaps);
            for (std::uint32_t row = 0; row < rows; row++) {
                if (row != 0) {
                    output.text.append(between.begin(), between.end());
                    output.segments.push_back({text, 1, 1, static_cast<std::uint32_t>(between.size()),
                                               ModelOutputKind::Text, ModelOutputFormat()});
                    text += static_cast<std::uint32_t>(between.size());
                }
                const std::uint32_t first =
                    columns == 0 ? 0 : Access::first(variables) + row * Access::stride(variables);
                output.segments.push_back({first, 1, 1, columns, kind, format});
            }
            edit.commit();
        }

        /// Return the handle of the last cell of the nonempty matrix \a variables.
        template <class Matrix>
        std::uint64_t
        last_cell(const Matrix& variables) noexcept {
            const std::uint32_t last = Access::first(variables) +
                                       (Access::rows(variables) - 1) * Access::stride(variables) +
                                       Access::columns(variables) - 1;
            return make_handle(Access::origin(variables), last);
        }

    } // namespace

    std::uint32_t
    ModelDetail::fresh_origin() {
        std::uint64_t origin = next_origin.load(std::memory_order_relaxed);
        // The last origin is reserved for compilation. Reaching it is permanent
        // exhaustion; the counter is never wrapped.
        while (origin < ModelDetail::compilation_origin) {
            if (next_origin.compare_exchange_weak(origin, origin + 1, std::memory_order_relaxed,
                                                  std::memory_order_relaxed))
                return static_cast<std::uint32_t>(origin);
        }
        throw ModelLimitExceeded("Model: model identity space exhausted");
    }

    namespace ModelDetail {

        Store&
        construction_store_slow(std::unique_ptr<Store>&, const char* location) {
            throw ModelInvalidState(std::string(location) + ": model was consumed");
        }

        const Store&
        construction_store_slow(const std::unique_ptr<Store>&, const char* location) {
            throw ModelInvalidState(std::string(location) + ": model was consumed");
        }

        void
        construction_index_exhausted(const char* location) {
            throw ModelLimitExceeded(std::string(location) + ": index exhausted");
        }

        void
        construction_validate_slow(const Store& store, ModelVariableType type, std::uint64_t id, const char* location) {
            if ((id != 0) && accepts(store, type, id))
                return;
            std::string noun;
            visit_family(type, [&noun]<class F>(std::type_identity<F>) { noun = F::noun; });
            if (id == 0)
                throw ModelInvalidHandle(std::string(location) + ": default-constructed " + noun + " handle");
            if (knows_origin(store.ancestry, id))
                throw ModelInvalidHandle(std::string(location) + ": " + noun +
                                         " handle was issued after this model was copied");
            throw ModelInvalidHandle(std::string(location) + ": " + noun + " handle belongs to another model");
        }

        namespace {
            /// Return the name of \a Handle in error messages.
            template <class Handle>
            constexpr const char*
            handle_name() noexcept {
                if constexpr (std::is_same_v<Handle, Model::IntRef>)
                    return "IntRef";
                else if constexpr (std::is_same_v<Handle, Model::IntAux>)
                    return "IntAux";
                else if constexpr (std::is_same_v<Handle, Model::BoolRef>)
                    return "BoolRef";
                else if constexpr (std::is_same_v<Handle, Model::BoolAux>)
                    return "BoolAux";
#ifdef GECODE_HAS_FLOAT_VARS
                else if constexpr (std::is_same_v<Handle, Model::FloatRef>)
                    return "FloatRef";
                else if constexpr (std::is_same_v<Handle, Model::FloatAux>)
                    return "FloatAux";
#endif
#ifdef GECODE_HAS_SET_VARS
                else if constexpr (std::is_same_v<Handle, Model::SetRef>)
                    return "SetRef";
                else if constexpr (std::is_same_v<Handle, Model::SetAux>)
                    return "SetAux";
#endif
            }

            /// Throw ModelOutOfRange from \a operation of an array or matrix of \a Handle.
            template <class Handle>
            [[noreturn]] void
            handle_out_of_range(const char* operation, const char* reason) {
                throw ModelOutOfRange(std::string("Model::") + handle_name<Handle>() + operation + ": " + reason);
            }
        } // namespace

        template <class Handle>
        Handle
        HandleArray<Handle>::make(std::uint32_t origin, std::uint32_t index) noexcept {
            return Access::make<Handle>(make_handle(origin, index));
        }

        template <class Handle>
        Handle
        HandleArray<Handle>::operator[](std::size_t i) const {
            if (i >= _size)
                handle_out_of_range<Handle>("Array", "index out of range");
            return make(_origin, _first + static_cast<std::uint32_t>(i));
        }

        template <class Handle>
        Handle
        HandleMatrix<Handle>::make(std::uint32_t origin, std::uint32_t index) noexcept {
            return Access::make<Handle>(make_handle(origin, index));
        }

        template <class Handle>
        Handle
        HandleMatrix<Handle>::operator()(std::size_t column, std::size_t row) const {
            if (column >= _columns || row >= _rows)
                handle_out_of_range<Handle>("Matrix", "index out of range");
            return make(_origin,
                        _first + static_cast<std::uint32_t>(row) * _stride + static_cast<std::uint32_t>(column));
        }

        template <class Handle>
        Handle
        HandleMatrix<Handle>::operator[](std::size_t index) const {
            if (index >= size())
                handle_out_of_range<Handle>("Matrix", "index out of range");
            return at(static_cast<std::uint32_t>(index));
        }

        template <class Handle>
        HandleMatrix<Handle>
        HandleMatrix<Handle>::row(std::size_t row) const {
            if (row >= _rows)
                handle_out_of_range<Handle>("Matrix::row", "index out of range");
            return slice(0, _columns, row, row + 1);
        }

        template <class Handle>
        HandleMatrix<Handle>
        HandleMatrix<Handle>::column(std::size_t column) const {
            if (column >= _columns)
                handle_out_of_range<Handle>("Matrix::column", "index out of range");
            return slice(column, column + 1, 0, _rows);
        }

        template <class Handle>
        HandleMatrix<Handle>
        HandleMatrix<Handle>::slice(std::size_t column_begin, std::size_t column_end, std::size_t row_begin,
                                    std::size_t row_end) const {
            if (column_begin > column_end || column_end > _columns || row_begin > row_end || row_end > _rows)
                handle_out_of_range<Handle>("Matrix::slice", "invalid bounds");
            return {_origin,
                    _first + static_cast<std::uint32_t>(row_begin) * _stride + static_cast<std::uint32_t>(column_begin),
                    _stride, static_cast<std::uint32_t>(column_end - column_begin),
                    static_cast<std::uint32_t>(row_end - row_begin)};
        }

        template class HandleArray<Model::IntRef>;
        template class HandleArray<Model::IntAux>;
        template class HandleArray<Model::BoolRef>;
        template class HandleArray<Model::BoolAux>;
        template class HandleMatrix<Model::IntRef>;
        template class HandleMatrix<Model::IntAux>;
        template class HandleMatrix<Model::BoolRef>;
        template class HandleMatrix<Model::BoolAux>;
#ifdef GECODE_HAS_FLOAT_VARS
        template class HandleArray<Model::FloatRef>;
        template class HandleArray<Model::FloatAux>;
        template class HandleMatrix<Model::FloatRef>;
        template class HandleMatrix<Model::FloatAux>;
#endif
#ifdef GECODE_HAS_SET_VARS
        template class HandleArray<Model::SetRef>;
        template class HandleArray<Model::SetAux>;
        template class HandleMatrix<Model::SetRef>;
        template class HandleMatrix<Model::SetAux>;
#endif

    } // namespace ModelDetail

#ifdef GECODE_HAS_FLOAT_VARS
    Model::FloatExpr::FloatExpr() noexcept : _constant(0.0), _size(0), _valid(true) {}
    Model::FloatExpr::FloatExpr(FloatRef value) noexcept : _constant(0.0), _size(1), _valid(true) {
        _terms[0] = {value.id(), FloatVal(1.0)};
    }
    Model::FloatExpr::FloatExpr(FloatAux value) noexcept : _constant(0.0), _size(1), _valid(true) {
        _terms[0] = {value.id(), FloatVal(1.0)};
    }
    Model::FloatExpr::FloatExpr(const FloatVal& value) noexcept : _constant(value), _size(0), _valid(true) {}
    Model::FloatExpr::FloatExpr(std::uint64_t id) noexcept : _constant(0.0), _size(1), _valid(true) {
        _terms[0] = {id, FloatVal(1.0)};
    }
    const Model::FloatExpr::Term&
    Model::FloatExpr::term(std::size_t i) const noexcept {
        return _spill ? _spill->terms[i] : _terms[i];
    }
    bool
    Model::FloatExpr::compound() const noexcept {
        return _spill && _spill->node;
    }
    std::uint64_t
    Model::FloatExpr::id() const noexcept {
        return !compound() && _size == 1 && _constant == FloatVal(0.0) && term(0).coefficient == FloatVal(1.0)
                   ? term(0).id
                   : 0;
    }
    void
    Model::FloatExpr::detach() {
        if (_spill && _spill.use_count() != 1)
            _spill = std::make_shared<ModelDetail::FloatExpressionStorage>(*_spill);
    }
    void
    Model::FloatExpr::append(const Term& value) {
        if (_size == std::numeric_limits<std::uint32_t>::max())
            throw ModelLimitExceeded("Model::FloatExpr: term count exhausted");
        if (!_spill && _size < 2) {
            _terms[_size++] = value;
            return;
        }
        if (!_spill) {
            _spill = std::make_shared<ModelDetail::FloatExpressionStorage>();
            _spill->terms.append(_terms, _terms + _size);
        } else {
            detach();
        }
        _spill->terms.push_back(value);
        ++_size;
    }

    Model::FloatExpr
    ModelDetail::FloatExpressionBuilder::make(FloatExpressionNode::Kind kind, Pool<Model::FloatExpr> inputs,
                                              int parameter, bool array) {
        Model::FloatExpr expression;
        Access::spill(expression) = std::make_shared<FloatExpressionStorage>();
        Access::spill(expression)->node =
            std::make_shared<const FloatExpressionNode>(kind, std::move(inputs), Pool<FloatVal>(), parameter, array);
        return expression;
    }
    Model::FloatExpr
    ModelDetail::FloatExpressionBuilder::sum(Pool<Model::FloatExpr> inputs, Pool<FloatVal> weights) {
        Model::FloatExpr expression;
        Access::spill(expression) = std::make_shared<FloatExpressionStorage>();
        Access::spill(expression)->node = std::make_shared<const FloatExpressionNode>(
            FloatExpressionNode::Kind::Sum, std::move(inputs), std::move(weights), 0, false);
        return expression;
    }
#endif

    const Model::IntExpr::Term&
    Model::IntExpr::term(std::size_t i) const noexcept {
        return _spill ? _spill->terms[i] : _terms[i];
    }

    bool
    Model::IntExpr::compound() const noexcept {
        return _spill && _spill->node;
    }

    void
    Model::IntExpr::detach() {
        if (_spill && _spill.use_count() != 1)
            _spill = std::make_shared<ModelDetail::IntExpressionStorage>(*_spill);
    }

    void
    Model::IntExpr::append(const Term& value) {
        if (_size == std::numeric_limits<std::uint32_t>::max())
            throw ModelLimitExceeded("Model::IntExpr: term count exhausted");
        _magnitude = std::max(_magnitude, ModelDetail::saturated_magnitude(value.coefficient));
        if (!_spill && _size < inline_terms) {
            _terms[_size++] = value;
            return;
        }
        if (!_spill) {
            _spill = std::make_shared<ModelDetail::IntExpressionStorage>();
            _spill->terms.append(_terms, _terms + _size);
        } else {
            detach();
        }
        _spill->terms.push_back(value);
        ++_size;
    }

    Model::IntExpr
    Model::IntExpr::sum(const IntArgs& values) {
        IntExpr result;
        for (int value : values)
            result._constant = checked_add(result._constant, value);
        result._magnitude = ModelDetail::saturated_magnitude(result._constant);
        return result;
    }

    Model::IntExpr
    as_int(Model::BoolExpr value) {
        const auto variable = ModelDetail::BoolIdentity::require(std::move(value), "as_int: operand");
        Model::IntExpr expression;
        Access::terms(expression)[0] = {variable.id(), 1, true};
        Access::size(expression) = 1;
        return expression;
    }

    namespace {
        /// Owners deferred by nested releases.
        using DeferredOwners = Support::DynamicArray<std::shared_ptr<const void>, Heap>;

        /// Nesting depth from which releases defer their owners.
        constexpr unsigned deferring_release_depth = 64;

        /// The expression release in progress on this thread.
        struct ReleaseState {
            /// The nesting depth of releases, zero when none runs.
            unsigned depth = 0;
            /// The deferred owners, which the outermost release owns.
            std::optional<DeferredOwners>* deferred = nullptr;
            /// The number of deferred owners.
            int deferred_count = 0;
        };
        thread_local ReleaseState release_state;

        /// Defer \a owner to the outermost release, or return false when
        /// memory runs out.
        bool
        defer_owner(ReleaseState& state, std::shared_ptr<const void>& owner) noexcept {
            try {
                std::optional<DeferredOwners>& deferred = *state.deferred;
                if (!deferred)
                    deferred.emplace(heap);
                // Growth copies into new storage first, so failure keeps the list.
                (*deferred)[state.deferred_count] = std::move(owner);
                ++state.deferred_count;
                return true;
            } catch (...) {
                return false;
            }
        }
    } // namespace

    void
    ModelDetail::ExpressionRelease::release_owner(std::shared_ptr<const void> owner) noexcept {
        ReleaseState& state = release_state;
        if (state.depth > 0) {
            // Without memory to defer, recurse instead.
            if (state.depth >= deferring_release_depth && defer_owner(state, owner))
                return;
            ++state.depth;
            owner.reset();
            --state.depth;
            return;
        }
        std::optional<DeferredOwners> deferred;
        state.deferred = &deferred;
        state.depth = 1;
        owner.reset();
        // Releasing a deferred owner may defer more, so take the last first.
        // Deferring may also move the list, so look it up every time.
        while (state.deferred_count > 0 && deferred.has_value()) {
            std::shared_ptr<const void>* owners = *deferred;
            std::shared_ptr<const void> next = std::move(owners[--state.deferred_count]);
            next.reset();
        }
        state.depth = 0;
        state.deferred = nullptr;
    }

    ModelDetail::BoolNotNode::~BoolNotNode() {
        ExpressionRelease::release(operand);
    }
    ModelDetail::BoolBinaryNode::~BoolBinaryNode() {
        ExpressionRelease::release(left);
        ExpressionRelease::release(right);
    }
    ModelDetail::BoolElementNode::~BoolElementNode() {
        ExpressionRelease::release(choices);
        ExpressionRelease::release(index);
    }
    ModelDetail::BoolIntRelationNode::~BoolIntRelationNode() {
        ExpressionRelease::release(Access::left(relation));
        ExpressionRelease::release(Access::right(relation));
    }
    ModelDetail::BoolIntDomainNode::~BoolIntDomainNode() {
        ExpressionRelease::release(integer);
    }
#ifdef GECODE_HAS_FLOAT_VARS
    ModelDetail::BoolFloatRelationNode::~BoolFloatRelationNode() {
        ExpressionRelease::release(Access::left(relation));
        ExpressionRelease::release(Access::right(relation));
    }
    ModelDetail::BoolFloatDomainNode::~BoolFloatDomainNode() {
        ExpressionRelease::release(floating);
    }
    ModelDetail::BoolFloatRangeNode::~BoolFloatRangeNode() {
        ExpressionRelease::release(floating);
    }
#endif
#ifdef GECODE_HAS_SET_VARS
    ModelDetail::BoolSetRelationNode::~BoolSetRelationNode() {
        ExpressionRelease::release(Access::left(relation));
        ExpressionRelease::release(Access::right(relation));
    }
    ModelDetail::BoolSetDomainNode::~BoolSetDomainNode() {
        ExpressionRelease::release(set);
    }
    ModelDetail::BoolSetMixedNode::~BoolSetMixedNode() {
        ExpressionRelease::release(set);
        ExpressionRelease::release(integer);
    }
#endif
    ModelDetail::IntExpressionNode::~IntExpressionNode() {
        ExpressionRelease::release(inputs);
        ExpressionRelease::release(condition);
#ifdef GECODE_HAS_SET_VARS
        ExpressionRelease::release(set);
#endif
    }
#ifdef GECODE_HAS_SET_VARS
    ModelDetail::SetExpressionNode::~SetExpressionNode() {
        ExpressionRelease::release(left);
        ExpressionRelease::release(right);
        ExpressionRelease::release(integer);
    }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    ModelDetail::FloatExpressionNode::~FloatExpressionNode() {
        ExpressionRelease::release(inputs);
    }
#endif

    Model::BoolExpr::BoolExpr(std::shared_ptr<const ModelDetail::BoolExpressionNode> node)
        : _id(0), _node(std::move(node)) {}

    Model::BoolExpr::BoolExpr(const IntRelation& relation)
        : BoolExpr(ModelDetail::BoolExpressionBuilder::relation(relation)) {}
#ifdef GECODE_HAS_FLOAT_VARS
    Model::BoolExpr::BoolExpr(const FloatRelation& relation)
        : BoolExpr(ModelDetail::BoolExpressionBuilder::float_relation(relation)) {}
#endif
#ifdef GECODE_HAS_SET_VARS
    Model::BoolExpr::BoolExpr(const SetRelation& relation)
        : BoolExpr(ModelDetail::BoolExpressionBuilder::set_relation(relation)) {}
#endif

    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::negation(Model::BoolExpr value) {
        return make<BoolNotNode>(std::move(value));
    }

    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::binary(BoolExpressionNode::Kind kind, Model::BoolExpr left,
                                               Model::BoolExpr right) {
        assert(BoolBinaryNode::holds(kind));
        return make<BoolBinaryNode>(kind, std::move(left), std::move(right));
    }

    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::relation(const Model::IntRelation& relation) {
        return make<BoolIntRelationNode>(relation);
    }

    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::domain(Model::IntExpr integer, const IntSet& domain) {
        return make<BoolIntDomainNode>(std::move(integer), domain);
    }

    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::element(Pool<Model::BoolExpr> choices, Model::IntExpr index) {
        return make<BoolElementNode>(std::move(choices), std::move(index));
    }

#ifdef GECODE_HAS_FLOAT_VARS
    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::float_relation(const Model::FloatRelation& relation) {
        return make<BoolFloatRelationNode>(relation);
    }
    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::float_domain(Model::FloatExpr floating, const FloatVal& value) {
        return make<BoolFloatDomainNode>(std::move(floating), value);
    }
    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::float_range(Model::FloatExpr floating, FloatNum min, FloatNum max) {
        return make<BoolFloatRangeNode>(std::move(floating), min, max);
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::set_relation(const Model::SetRelation& relation) {
        return make<BoolSetRelationNode>(relation);
    }
    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::set_domain(Model::SetExpr set, SetRelType relation, const IntSet& domain) {
        return make<BoolSetDomainNode>(std::move(set), relation, domain);
    }
    Model::BoolExpr
    ModelDetail::BoolExpressionBuilder::set_mixed(Model::SetExpr set, IntRelType relation, Model::IntExpr integer) {
        return make<BoolSetMixedNode>(std::move(set), relation, std::move(integer));
    }

    Model::BoolExpr
    dom(Model::SetExpr value, SetRelType relation, const IntSet& domain) {
        return ModelDetail::BoolExpressionBuilder::set_domain(std::move(value), relation, domain);
    }
#define GECODE_MODEL_MIXED(OP, FORWARD, REVERSE)                                                                       \
    Model::BoolExpr operator OP(Model::SetExpr set, Model::IntExpr integer) {                                          \
        return ModelDetail::BoolExpressionBuilder::set_mixed(std::move(set), FORWARD, std::move(integer));             \
    }                                                                                                                  \
    Model::BoolExpr operator OP(Model::IntExpr integer, Model::SetExpr set) {                                          \
        return ModelDetail::BoolExpressionBuilder::set_mixed(std::move(set), REVERSE, std::move(integer));             \
    }
    GECODE_MODEL_MIXED(==, IRT_EQ, IRT_EQ)
    GECODE_MODEL_MIXED(!=, IRT_NQ, IRT_NQ)
    GECODE_MODEL_MIXED(<, IRT_LT, IRT_GR)
    GECODE_MODEL_MIXED(<=, IRT_LQ, IRT_GQ)
    GECODE_MODEL_MIXED(>, IRT_GR, IRT_LT)
    GECODE_MODEL_MIXED(>=, IRT_GQ, IRT_LQ)
#undef GECODE_MODEL_MIXED
#endif

    Model::IntExpr
    ModelDetail::IntExpressionBuilder::make(IntExpressionNode::Kind kind, Pool<Model::IntExpr> inputs, Pool<int> values,
                                            int parameter, Model::BoolExpr condition) {
        Model::IntExpr expression;
        Access::spill(expression) = std::make_shared<IntExpressionStorage>();
        Access::spill(expression)->node = std::make_shared<const IntExpressionNode>(
            kind, std::move(inputs), std::move(values), Pool<int>(), std::move(condition), parameter);
        return expression;
    }

    Model::IntExpr
    ModelDetail::IntExpressionBuilder::sum(Pool<Model::IntExpr> inputs, Pool<int> weights) {
        // Like MiniModel's 0 * e, a zero weight drops a compound input.
        std::size_t kept = 0;
        for (std::size_t i = 0; i < inputs.size(); ++i) {
            if (weights[i] == 0 && Access::compound(inputs[i]))
                continue;
            if (kept != i) {
                inputs[kept] = std::move(inputs[i]);
                weights[kept] = weights[i];
            }
            ++kept;
        }
        if (kept == 0)
            return Model::IntExpr(0);
        inputs.truncate(kept);
        weights.truncate(kept);
        Model::IntExpr expression;
        std::uint32_t magnitude = 1;
        for (std::size_t i = 0; i < inputs.size(); ++i)
            magnitude = std::max(magnitude, scaled_magnitude(weights[i], Access::magnitude(inputs[i])));
        Access::set_magnitude(expression, magnitude);
        Access::spill(expression) = std::make_shared<IntExpressionStorage>();
        Access::spill(expression)->node = std::make_shared<const IntExpressionNode>(
            IntExpressionNode::Kind::Sum, std::move(inputs), Pool<int>(), std::move(weights), Model::BoolExpr(), 0);
        return expression;
    }

#ifdef GECODE_HAS_SET_VARS
    Model::SetExpr::SetExpr(std::shared_ptr<const ModelDetail::SetExpressionNode> node)
        : _id(0), _node(std::move(node)) {}

    Model::SetExpr::SetExpr(const IntSet& value) : SetExpr(ModelDetail::SetExpressionBuilder::constant(value)) {}

    Model::SetExpr
    ModelDetail::SetExpressionBuilder::constant(const IntSet& value) {
        return Access::make<Model::SetExpr>(std::make_shared<const SetExpressionNode>(
            SetExpressionNode::Kind::Constant, Model::SetExpr(), Model::SetExpr(), Model::IntExpr(), value));
    }
    Model::SetExpr
    ModelDetail::SetExpressionBuilder::singleton(Model::IntExpr value) {
        return Access::make<Model::SetExpr>(std::make_shared<const SetExpressionNode>(
            SetExpressionNode::Kind::Singleton, Model::SetExpr(), Model::SetExpr(), std::move(value), IntSet()));
    }
    Model::SetExpr
    ModelDetail::SetExpressionBuilder::unary(SetExpressionNode::Kind kind, Model::SetExpr value) {
        return Access::make<Model::SetExpr>(std::make_shared<const SetExpressionNode>(
            kind, std::move(value), Model::SetExpr(), Model::IntExpr(), IntSet()));
    }
    Model::SetExpr
    ModelDetail::SetExpressionBuilder::binary(SetExpressionNode::Kind kind, Model::SetExpr left, Model::SetExpr right) {
        return Access::make<Model::SetExpr>(std::make_shared<const SetExpressionNode>(
            kind, std::move(left), std::move(right), Model::IntExpr(), IntSet()));
    }

    Model::SetExpr
    singleton(Model::IntExpr value) {
        return ModelDetail::SetExpressionBuilder::singleton(std::move(value));
    }
    Model::SetExpr
    operator-(Model::SetExpr value) {
        return ModelDetail::SetExpressionBuilder::unary(ModelDetail::SetExpressionNode::Kind::Complement,
                                                        std::move(value));
    }
#define GECODE_MODEL_SET_BINARY(OP, KIND)                                                                              \
    Model::SetExpr operator OP(Model::SetExpr left, Model::SetExpr right) {                                            \
        return ModelDetail::SetExpressionBuilder::binary(ModelDetail::SetExpressionNode::Kind::KIND, std::move(left),  \
                                                         std::move(right));                                            \
    }
    GECODE_MODEL_SET_BINARY(&, Intersection)
    GECODE_MODEL_SET_BINARY(|, Union)
    GECODE_MODEL_SET_BINARY(+, DisjointUnion)
    GECODE_MODEL_SET_BINARY(-, Difference)
#undef GECODE_MODEL_SET_BINARY

    Model::SetExpr
    inter(const Model::SetExprArgs& values) {
        if (values.size() == 0)
            return Model::SetExpr(IntSet(Set::Limits::min, Set::Limits::max));
        Model::SetExpr result = values[0];
        for (int i = 1; i < values.size(); ++i)
            result = result & values[i];
        return result;
    }
    Model::SetExpr
    set_union(const Model::SetExprArgs& values) {
        if (values.size() == 0)
            return Model::SetExpr(IntSet::empty);
        Model::SetExpr result = values[0];
        for (int i = 1; i < values.size(); ++i)
            result = result | values[i];
        return result;
    }
    Model::SetExpr
    set_disjoint_union(const Model::SetExprArgs& values) {
        if (values.size() == 0)
            return Model::SetExpr(IntSet::empty);
        Model::SetExpr result = values[0];
        for (int i = 1; i < values.size(); ++i)
            result = result + values[i];
        return result;
    }

    Model::IntExpr
    ModelDetail::IntExpressionBuilder::set_result(IntExpressionNode::Kind kind, Model::SetExpr value) {
        Model::IntExpr expression;
        Access::spill(expression) = std::make_shared<IntExpressionStorage>();
        auto node = std::make_shared<IntExpressionNode>(kind, Pool<Model::IntExpr>(), Pool<int>(), Pool<int>(),
                                                        Model::BoolExpr(), 0);
        node->set = std::move(value);
        Access::spill(expression)->node = std::move(node);
        return expression;
    }
    Model::IntExpr
    cardinality(Model::SetExpr value) {
        return ModelDetail::IntExpressionBuilder::set_result(ModelDetail::IntExpressionNode::Kind::SetCardinality,
                                                             std::move(value));
    }
    Model::IntExpr
    min(Model::SetExpr value) {
        return ModelDetail::IntExpressionBuilder::set_result(ModelDetail::IntExpressionNode::Kind::SetMin,
                                                             std::move(value));
    }
    Model::IntExpr
    max(Model::SetExpr value) {
        return ModelDetail::IntExpressionBuilder::set_result(ModelDetail::IntExpressionNode::Kind::SetMax,
                                                             std::move(value));
    }

    Model::SetRelation
    operator==(Model::SetExpr left, Model::SetExpr right) {
        return {std::move(left), SRT_EQ, std::move(right)};
    }
    Model::SetRelation
    operator!=(Model::SetExpr left, Model::SetExpr right) {
        return {std::move(left), SRT_NQ, std::move(right)};
    }
    Model::SetRelation
    operator||(Model::SetExpr left, Model::SetExpr right) {
        return {std::move(left), SRT_DISJOINT, std::move(right)};
    }
    Model::SetComparison
    operator<=(Model::SetExpr left, Model::SetExpr right) {
        return {std::move(left), SRT_SUB, std::move(right)};
    }
    Model::SetComparison
    operator>=(Model::SetExpr left, Model::SetExpr right) {
        return {std::move(left), SRT_SUP, std::move(right)};
    }
    Model::SetComparison::
    operator Model::BoolExpr() const {
        return BoolExpr(_relation);
    }
    Model::BoolExpr
    operator<=(Model::SetComparison first, Model::SetExpr last) {
        return Model::BoolExpr(Access::relation(first)) && Model::BoolExpr(Access::right(first) <= std::move(last));
    }
    Model::BoolExpr
    operator>=(Model::SetComparison first, Model::SetExpr last) {
        return Model::BoolExpr(Access::relation(first)) && Model::BoolExpr(Access::right(first) >= std::move(last));
    }
#endif

    Model::BoolExpr
    operator!(Model::BoolExpr value) {
        return ModelDetail::BoolExpressionBuilder::negation(std::move(value));
    }

#define GECODE_MODEL_BOOL_OPERATOR(OP, KIND)                                                                           \
    Model::BoolExpr operator OP(Model::BoolExpr left, Model::BoolExpr right) {                                         \
        return ModelDetail::BoolExpressionBuilder::binary(ModelDetail::BoolExpressionNode::Kind::KIND,                 \
                                                          std::move(left), std::move(right));                          \
    }
    GECODE_MODEL_BOOL_OPERATOR(^, Xor)
    GECODE_MODEL_BOOL_OPERATOR(==, Equal)
    GECODE_MODEL_BOOL_OPERATOR(!=, NotEqual)
    GECODE_MODEL_BOOL_OPERATOR(>>, Imply)
    GECODE_MODEL_BOOL_OPERATOR(<<, ReverseImply)
#undef GECODE_MODEL_BOOL_OPERATOR

    Model::BoolExpr
    operator&&(Model::BoolExpr left, Model::BoolExpr right) {
        if (left.id() == 0 && !Access::node(left))
            return right;
        if (right.id() == 0 && !Access::node(right))
            return left;
        return ModelDetail::BoolExpressionBuilder::binary(ModelDetail::BoolExpressionNode::Kind::And, std::move(left),
                                                          std::move(right));
    }

    Model::BoolExpr
    operator||(Model::BoolExpr left, Model::BoolExpr right) {
        if (left.id() == 0 && !Access::node(left))
            return right;
        if (right.id() == 0 && !Access::node(right))
            return left;
        return ModelDetail::BoolExpressionBuilder::binary(ModelDetail::BoolExpressionNode::Kind::Or, std::move(left),
                                                          std::move(right));
    }

    Model::BoolExpr
    dom(Model::IntExpr integer, int value) {
        return ModelDetail::BoolExpressionBuilder::domain(std::move(integer), IntSet(value, value));
    }
    Model::BoolExpr
    dom(Model::IntExpr integer, int min, int max) {
        return ModelDetail::BoolExpressionBuilder::domain(std::move(integer), IntSet(min, max));
    }
    Model::BoolExpr
    dom(Model::IntExpr integer, const IntSet& values) {
        return ModelDetail::BoolExpressionBuilder::domain(std::move(integer), values);
    }

#ifdef GECODE_HAS_FLOAT_VARS
    Model::FloatExpr
    operator+(Model::FloatExpr a, Model::FloatExpr b) {
        if (Access::compound(a) || Access::compound(b))
            return ModelDetail::FloatExpressionBuilder::sum({std::move(a), std::move(b)},
                                                            {FloatVal(1.0), FloatVal(1.0)});
        Access::constant(a) = Access::constant(a) + Access::constant(b);
        Access::set_valid(a, Access::valid(a) && Access::valid(b));
        for (std::size_t i = 0; i < Access::size(b); ++i)
            Access::append(a, Access::term(b, i));
        return a;
    }
    Model::FloatExpr
    operator-(Model::FloatExpr x) {
        if (Access::compound(x))
            return ModelDetail::FloatExpressionBuilder::sum({std::move(x)}, {FloatVal(-1.0)});
        Access::constant(x) = -Access::constant(x);
        Access::detach(x);
        for (std::size_t i = 0; i < Access::size(x); ++i) {
            auto& term = Access::spill(x) ? Access::spill(x)->terms[i] : Access::terms(x)[i];
            term.coefficient = -term.coefficient;
        }
        return x;
    }
    Model::FloatExpr
    operator-(Model::FloatExpr a, Model::FloatExpr b) {
        return std::move(a) + (-std::move(b));
    }
    Model::FloatExpr
    operator*(const FloatVal& n, Model::FloatExpr x) {
        if (Access::compound(x))
            return ModelDetail::FloatExpressionBuilder::sum({std::move(x)}, {n});
        Access::constant(x) = n * Access::constant(x);
        Access::detach(x);
        for (std::size_t i = 0; i < Access::size(x); ++i) {
            auto& term = Access::spill(x) ? Access::spill(x)->terms[i] : Access::terms(x)[i];
            term.coefficient = n * term.coefficient;
        }
        return x;
    }
    Model::FloatExpr
    operator*(Model::FloatExpr x, const FloatVal& n) {
        return n * std::move(x);
    }
    Model::FloatExpr
    sum(const Model::FloatExprArgs& values) {
        for (const auto& value : values)
            if (Access::compound(value))
                return ModelDetail::FloatExpressionBuilder::sum(
                    ModelDetail::Pool<Model::FloatExpr>(values.begin(), values.end()),
                    ModelDetail::Pool<FloatVal>(static_cast<std::size_t>(values.size()), FloatVal(1.0)));
        Model::FloatExpr result;
        for (const auto& value : values)
            result = std::move(result) + value;
        return result;
    }
    Model::FloatExpr
    sum(const FloatValArgs& weights, const Model::FloatExprArgs& values) {
        Model::FloatExpr result;
        if (weights.size() != values.size()) {
            Access::set_valid(result, false);
            return result;
        }
        for (const auto& value : values)
            if (Access::compound(value))
                return ModelDetail::FloatExpressionBuilder::sum(
                    ModelDetail::Pool<Model::FloatExpr>(values.begin(), values.end()),
                    ModelDetail::Pool<FloatVal>(weights.begin(), weights.end()));
        for (int i = 0; i < weights.size(); ++i)
            result = std::move(result) + weights[i] * values[i];
        return result;
    }

    namespace {
        using FloatKind = ModelDetail::FloatExpressionNode::Kind;
        Model::FloatExpr
        float_node(FloatKind kind, ModelDetail::Pool<Model::FloatExpr> values, int parameter = 0, bool array = false) {
            return ModelDetail::FloatExpressionBuilder::make(kind, std::move(values), parameter, array);
        }
    } // namespace
    Model::FloatExpr
    operator*(Model::FloatExpr a, Model::FloatExpr b) {
        return float_node(FloatKind::Times, {std::move(a), std::move(b)});
    }
    Model::FloatExpr
    operator/(Model::FloatExpr a, Model::FloatExpr b) {
        return float_node(FloatKind::Div, {std::move(a), std::move(b)});
    }
    Model::FloatExpr
    abs(Model::FloatExpr x) {
        return float_node(FloatKind::Abs, {std::move(x)});
    }
    Model::FloatExpr
    min(Model::FloatExpr a, Model::FloatExpr b) {
        return float_node(FloatKind::Min, {std::move(a), std::move(b)});
    }
    Model::FloatExpr
    max(Model::FloatExpr a, Model::FloatExpr b) {
        return float_node(FloatKind::Max, {std::move(a), std::move(b)});
    }
    Model::FloatExpr
    min(const Model::FloatExprArgs& values) {
        return float_node(FloatKind::Min, ModelDetail::Pool<Model::FloatExpr>(values.begin(), values.end()), 0, true);
    }
    Model::FloatExpr
    max(const Model::FloatExprArgs& values) {
        return float_node(FloatKind::Max, ModelDetail::Pool<Model::FloatExpr>(values.begin(), values.end()), 0, true);
    }
    Model::FloatExpr
    sqr(Model::FloatExpr x) {
        return float_node(FloatKind::Sqr, {std::move(x)});
    }
    Model::FloatExpr
    sqrt(Model::FloatExpr x) {
        return float_node(FloatKind::Sqrt, {std::move(x)});
    }
    Model::FloatExpr
    pow(Model::FloatExpr x, int n) {
        return float_node(FloatKind::Pow, {std::move(x)}, n);
    }
    Model::FloatExpr
    nroot(Model::FloatExpr x, int n) {
        return float_node(FloatKind::NRoot, {std::move(x)}, n);
    }
#define GECODE_MODEL_FLOAT_RELATION_DEF(OP, REL)                                                                       \
    Model::FloatRelation operator OP(Model::FloatExpr a, Model::FloatExpr b) {                                         \
        return {std::move(a), REL, std::move(b)};                                                                      \
    }                                                                                                                  \
    Model::FloatRelation operator OP(Model::FloatExpr a, const FloatVal& b) {                                          \
        return {std::move(a), REL, Model::FloatExpr(b)};                                                               \
    }                                                                                                                  \
    Model::FloatRelation operator OP(const FloatVal& a, Model::FloatExpr b) {                                          \
        return {Model::FloatExpr(a), REL, std::move(b)};                                                               \
    }
    GECODE_MODEL_FLOAT_RELATION_DEF(==, FRT_EQ)
    GECODE_MODEL_FLOAT_RELATION_DEF(!=, FRT_NQ)
    GECODE_MODEL_FLOAT_RELATION_DEF(<, FRT_LT)
    GECODE_MODEL_FLOAT_RELATION_DEF(<=, FRT_LQ)
    GECODE_MODEL_FLOAT_RELATION_DEF(>, FRT_GR)
    GECODE_MODEL_FLOAT_RELATION_DEF(>=, FRT_GQ)
#undef GECODE_MODEL_FLOAT_RELATION_DEF
    Model::BoolExpr
    dom(Model::FloatExpr x, const FloatVal& value) {
        return ModelDetail::BoolExpressionBuilder::float_domain(std::move(x), value);
    }
    Model::BoolExpr
    dom(Model::FloatExpr x, FloatNum min, FloatNum max) {
        return ModelDetail::BoolExpressionBuilder::float_range(std::move(x), min, max);
    }
#ifdef GECODE_HAS_MPFR
#define GECODE_MODEL_FLOAT_UNARY(NAME, KIND)                                                                           \
    Model::FloatExpr NAME(Model::FloatExpr x) {                                                                        \
        return float_node(FloatKind::KIND, {std::move(x)});                                                            \
    }
    GECODE_MODEL_FLOAT_UNARY(exp, Exp)
    GECODE_MODEL_FLOAT_UNARY(log, Log)
    GECODE_MODEL_FLOAT_UNARY(asin, ASin)
    GECODE_MODEL_FLOAT_UNARY(sin, Sin)
    GECODE_MODEL_FLOAT_UNARY(acos, ACos)
    GECODE_MODEL_FLOAT_UNARY(cos, Cos)
    GECODE_MODEL_FLOAT_UNARY(atan, ATan)
    GECODE_MODEL_FLOAT_UNARY(tan, Tan)
#undef GECODE_MODEL_FLOAT_UNARY
#endif
#endif

    Model::IntExpr
    operator+(Model::IntExpr a, Model::IntExpr b) {
        if (Access::compound(a) || Access::compound(b))
            return ModelDetail::IntExpressionBuilder::sum({std::move(a), std::move(b)}, {1, 1});
        Access::constant(a) = checked_add(Access::constant(a), Access::constant(b));
        Access::set_valid(a, Access::valid(a) && Access::valid(b));
        Access::set_magnitude(a, std::max(Access::magnitude(a), Access::magnitude(b)));
        for (std::size_t i = 0; i < Access::size(b); i++)
            Access::append(a, Access::term(b, i));
        return a;
    }

    Model::IntExpr
    operator-(Model::IntExpr a, Model::IntExpr b) {
        return std::move(a) + (-std::move(b));
    }

    Model::IntExpr
    operator-(Model::IntExpr x) {
        if (Access::compound(x))
            return ModelDetail::IntExpressionBuilder::sum({std::move(x)}, {-1});
        Access::constant(x) = checked_multiply(Access::constant(x), -1);
        Access::detach(x);
        for (std::size_t i = 0; i < Access::size(x); i++) {
            Access::IntTerm& term = Access::spill(x) ? Access::spill(x)->terms[i] : Access::terms(x)[i];
            term.coefficient = checked_multiply(term.coefficient, -1);
        }
        return x;
    }

    Model::IntExpr
    operator*(int n, Model::IntExpr x) {
        if (Access::compound(x))
            return ModelDetail::IntExpressionBuilder::sum({std::move(x)}, {n});
        Access::constant(x) = checked_multiply(Access::constant(x), n);
        Access::set_magnitude(x, ModelDetail::scaled_magnitude(n, Access::magnitude(x)));
        Access::detach(x);
        for (std::size_t i = 0; i < Access::size(x); i++) {
            Access::IntTerm& term = Access::spill(x) ? Access::spill(x)->terms[i] : Access::terms(x)[i];
            term.coefficient = checked_multiply(term.coefficient, n);
        }
        return x;
    }

    Model::IntExpr
    sum(const Model::IntExprArgs& values) {
        for (const auto& value : values)
            if (Access::compound(value))
                return ModelDetail::IntExpressionBuilder::sum(
                    ModelDetail::Pool<Model::IntExpr>(values.begin(), values.end()),
                    ModelDetail::Pool<int>(static_cast<std::size_t>(values.size()), 1));
        Model::IntExpr result;
        for (const auto& value : values) {
            Access::constant(result) = checked_add(Access::constant(result), Access::constant(value));
            Access::set_valid(result, Access::valid(result) && Access::valid(value));
            Access::set_magnitude(result, std::max(Access::magnitude(result), Access::magnitude(value)));
            for (std::size_t i = 0; i < Access::size(value); ++i)
                Access::append(result, Access::term(value, i));
        }
        return result;
    }

    Model::IntExpr
    sum(const IntArgs& weights, const Model::IntExprArgs& values) {
        Model::IntExpr result;
        if (weights.size() != values.size()) {
            Access::set_valid(result, false);
            return result;
        }
        for (const auto& value : values)
            if (Access::compound(value)) {
                ModelDetail::Pool<int> copied;
                copied.reserve(values.size());
                for (int weight : weights)
                    copied.push_back(weight);
                return ModelDetail::IntExpressionBuilder::sum(
                    ModelDetail::Pool<Model::IntExpr>(values.begin(), values.end()), std::move(copied));
            }
        for (int i = 0; i < weights.size(); ++i) {
            const auto& value = values[i];
            Access::constant(result) =
                checked_add(Access::constant(result), checked_multiply(Access::constant(value), weights[i]));
            Access::set_valid(result, Access::valid(result) && Access::valid(value));
            Access::set_magnitude(result,
                                  std::max(Access::magnitude(result),
                                           ModelDetail::scaled_magnitude(weights[i], Access::magnitude(value))));
            for (std::size_t j = 0; j < Access::size(value); ++j) {
                auto term = Access::term(value, j);
                term.coefficient = checked_multiply(term.coefficient, weights[i]);
                Access::append(result, term);
            }
        }
        return result;
    }

    Model::IntExpr
    sum(const Model::BoolExprArgs& values) {
        Model::IntExpr result;
        for (const auto& value : values) {
            if (value.id() == 0)
                throw ModelInvalidHandle("sum(Model,bool): empty Boolean identity");
            Access::append(result, {value.id(), 1, true});
        }
        return result;
    }

    Model::IntExpr
    sum(const IntArgs& weights, const Model::BoolExprArgs& values) {
        Model::IntExpr result;
        if (weights.size() != values.size()) {
            Access::set_valid(result, false);
            return result;
        }
        for (int i = 0; i < weights.size(); ++i) {
            const auto& value = values[i];
            if (value.id() == 0)
                throw ModelInvalidHandle("sum(Model,bool): empty Boolean identity");
            Access::append(result, {value.id(), weights[i], true});
        }
        return result;
    }

    namespace {
        using IntKind = ModelDetail::IntExpressionNode::Kind;
        Model::IntExpr
        integer_binary(IntKind kind, Model::IntExpr left, Model::IntExpr right) {
            return ModelDetail::IntExpressionBuilder::make(kind, {std::move(left), std::move(right)});
        }
    } // namespace

    Model::IntExpr
    operator*(Model::IntExpr a, Model::IntExpr b) {
        return integer_binary(IntKind::Times, std::move(a), std::move(b));
    }
    Model::IntExpr
    operator/(Model::IntExpr a, Model::IntExpr b) {
        return integer_binary(IntKind::Div, std::move(a), std::move(b));
    }
    Model::IntExpr
    operator%(Model::IntExpr a, Model::IntExpr b) {
        return integer_binary(IntKind::Mod, std::move(a), std::move(b));
    }
    Model::IntExpr
    abs(Model::IntExpr x) {
        return ModelDetail::IntExpressionBuilder::make(IntKind::Abs, {std::move(x)});
    }
    Model::IntExpr
    min(Model::IntExpr a, Model::IntExpr b) {
        return integer_binary(IntKind::Min, std::move(a), std::move(b));
    }
    Model::IntExpr
    max(Model::IntExpr a, Model::IntExpr b) {
        return integer_binary(IntKind::Max, std::move(a), std::move(b));
    }
    Model::IntExpr
    min(const Model::IntExprArgs& values) {
        return ModelDetail::IntExpressionBuilder::make(
            IntKind::Min, ModelDetail::Pool<Model::IntExpr>(values.begin(), values.end()), {}, 1);
    }
    Model::IntExpr
    max(const Model::IntExprArgs& values) {
        return ModelDetail::IntExpressionBuilder::make(
            IntKind::Max, ModelDetail::Pool<Model::IntExpr>(values.begin(), values.end()), {}, 1);
    }
    Model::IntExpr
    sqr(Model::IntExpr x) {
        return ModelDetail::IntExpressionBuilder::make(IntKind::Sqr, {std::move(x)});
    }
    Model::IntExpr
    sqrt(Model::IntExpr x) {
        return ModelDetail::IntExpressionBuilder::make(IntKind::Sqrt, {std::move(x)});
    }
    Model::IntExpr
    pow(Model::IntExpr x, int n) {
        return ModelDetail::IntExpressionBuilder::make(IntKind::Pow, {std::move(x)}, {}, n);
    }
    Model::IntExpr
    nroot(Model::IntExpr x, int n) {
        return ModelDetail::IntExpressionBuilder::make(IntKind::NRoot, {std::move(x)}, {}, n);
    }
    Model::IntExpr
    element(const Model::IntExprArgs& values, Model::IntExpr index) {
        ModelDetail::Pool<Model::IntExpr> inputs(values.begin(), values.end());
        inputs.push_back(std::move(index));
        return ModelDetail::IntExpressionBuilder::make(IntKind::IntElement, std::move(inputs), {}, values.size());
    }
    Model::IntExpr
    element(const IntArgs& values, Model::IntExpr index) {
        ModelDetail::Pool<int> copied;
        copied.reserve(values.size());
        for (int value : values)
            copied.push_back(value);
        return ModelDetail::IntExpressionBuilder::make(IntKind::ConstantElement, {std::move(index)}, std::move(copied));
    }
    Model::BoolExpr
    element(const Model::BoolExprArgs& values, Model::IntExpr index) {
        return ModelDetail::BoolExpressionBuilder::element(
            ModelDetail::Pool<Model::BoolExpr>(values.begin(), values.end()), std::move(index));
    }
    Model::IntExpr
    ite(Model::BoolExpr condition, Model::IntExpr yes, Model::IntExpr no) {
        return ModelDetail::IntExpressionBuilder::make(IntKind::Ite, {std::move(yes), std::move(no)}, {}, 0,
                                                       std::move(condition));
    }

#define GECODE_MODEL_RELATION_OPERATOR(OP, REL)                                                                        \
    Model::IntRelation operator OP(const Model::IntExpr& a, const Model::IntExpr& b) {                                 \
        return Access::make<Model::IntRelation>(a, REL, b);                                                            \
    }
    GECODE_MODEL_RELATION_OPERATOR(==, IRT_EQ)
    GECODE_MODEL_RELATION_OPERATOR(!=, IRT_NQ)
    GECODE_MODEL_RELATION_OPERATOR(<=, IRT_LQ)
    GECODE_MODEL_RELATION_OPERATOR(<, IRT_LT)
    GECODE_MODEL_RELATION_OPERATOR(>=, IRT_GQ)
    GECODE_MODEL_RELATION_OPERATOR(>, IRT_GR)
#undef GECODE_MODEL_RELATION_OPERATOR

#define GECODE_MODEL_VARIABLE_RELATION_OPERATOR(OP, REL)                                                               \
    Model::IntRelation operator OP(IntRef a, IntRef b) {                                                               \
        return Access::make<Model::IntRelation>(a, REL, b);                                                            \
    }
    GECODE_MODEL_VARIABLE_RELATION_OPERATOR(==, IRT_EQ)
    GECODE_MODEL_VARIABLE_RELATION_OPERATOR(!=, IRT_NQ)
    GECODE_MODEL_VARIABLE_RELATION_OPERATOR(<=, IRT_LQ)
    GECODE_MODEL_VARIABLE_RELATION_OPERATOR(<, IRT_LT)
    GECODE_MODEL_VARIABLE_RELATION_OPERATOR(>=, IRT_GQ)
    GECODE_MODEL_VARIABLE_RELATION_OPERATOR(>, IRT_GR)
#undef GECODE_MODEL_VARIABLE_RELATION_OPERATOR

#define GECODE_MODEL_BOOL_NUMERIC_OPERATOR(OP)                                                                         \
    Model::IntRelation operator OP(Model::BoolExpr a, int b) {                                                         \
        return as_int(std::move(a)) OP Model::IntExpr(b);                                                              \
    }                                                                                                                  \
    Model::IntRelation operator OP(int a, Model::BoolExpr b) {                                                         \
        return Model::IntExpr(a) OP as_int(std::move(b));                                                              \
    }                                                                                                                  \
    Model::IntRelation operator OP(Model::BoolExpr a, const Model::IntExpr& b) {                                       \
        return as_int(std::move(a)) OP b;                                                                              \
    }                                                                                                                  \
    Model::IntRelation operator OP(const Model::IntExpr& a, Model::BoolExpr b) {                                       \
        return a OP as_int(std::move(b));                                                                              \
    }
    GECODE_MODEL_BOOL_NUMERIC_OPERATOR(==)
    GECODE_MODEL_BOOL_NUMERIC_OPERATOR(!=)
    GECODE_MODEL_BOOL_NUMERIC_OPERATOR(<)
    GECODE_MODEL_BOOL_NUMERIC_OPERATOR(<=)
    GECODE_MODEL_BOOL_NUMERIC_OPERATOR(>)
    GECODE_MODEL_BOOL_NUMERIC_OPERATOR(>=)
#undef GECODE_MODEL_BOOL_NUMERIC_OPERATOR

    Model::Model() : _store(new ModelDetail::Store(ModelDetail::fresh_origin())) {}

    Model::Model(std::unique_ptr<ModelDetail::Store> store) noexcept : _store(std::move(store)) {}

    Model::Model(const Model& model) : _store(nullptr) {
        const ModelDetail::Store& source = ModelDetail::construction_store(model._store, "Model::Model");
        std::unique_ptr<ModelDetail::Store> copy = std::make_unique<ModelDetail::Store>(source);
        ModelDetail::rebase_origin(*copy, ModelDetail::fresh_origin());
        _store = std::move(copy);
    }

    Model&
    Model::operator=(const Model& model) {
        if (this == &model)
            return *this;
        Model copy(model);
        _store = std::move(copy._store);
        return *this;
    }

    Model::Model(Model&&) noexcept = default;
    Model& Model::operator=(Model&&) noexcept = default;
    Model::~Model() = default;

    void
    restart_relax(Model& model, const Model::IntRefArgs& positions) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "restart_relax(Model)");
        if (positions.size() == 0)
            throw ModelInvalidArgument("restart_relax(Model): empty selection");
        if (s.restart_relaxation)
            throw ModelInvalidArgument("restart_relax(Model): selection already declared");
        for (IntRef position : positions) {
            validate_int(s, position.id(), "restart_relax(Model)");
            require_retained_cells<ModelDetail::IntFamily>(s, handle_index(position.id()), 1, 1, 1,
                                                           "restart_relax(Model)");
        }
        auto relaxation = std::make_shared<ModelDetail::Pool<std::uint32_t>>();
        relaxation->reserve(static_cast<std::size_t>(positions.size()));
        for (IntRef position : positions)
            relaxation->push_back(handle_index(position.id()));
        ModelDetail::StoreEdit edit(s, "restart_relax(Model)");
        edit.commit();
        s.restart_relaxation = std::move(relaxation);
    }

    Model::IntRefArray
    Model::int_vars_impl(std::size_t n, int min, int max, bool retained, const char* where) {
        ModelDetail::Store& s = ModelDetail::construction_store(_store, where);
        Int::Limits::check(min, where);
        Int::Limits::check(max, where);
        if (min > max)
            throw Int::VariableEmptyDomain(where);
        if (n == 0)
            return Access::make<IntRefArray>(s.origin, static_cast<std::uint32_t>(s.int_domains.size()), 0);
        ModelDetail::StoreEdit edit(s, where);
        const std::uint32_t first =
            edit.append_variables(s.int_domains, s.int_retained, n, ModelDetail::IntDomain{min, max}, retained);
        edit.commit();
        return Access::make<IntRefArray>(s.origin, first, static_cast<std::uint32_t>(n));
    }

    Model::IntRefArray
    Model::int_vars_impl(std::size_t n, const IntSet& domain, bool retained, const char* where) {
        ModelDetail::Store& s = ModelDetail::construction_store(_store, where);
        if (domain.size() == 0)
            throw Int::VariableEmptyDomain(where);
        if (domain.ranges() == 1 || n == 0)
            return int_vars_impl(n, domain.min(), domain.max(), retained, where);
        Int::Limits::check(domain.min(), where);
        Int::Limits::check(domain.max(), where);
        ModelDetail::StoreEdit edit(s, where);
        const std::uint32_t first = edit.append_variables(s.int_domains, s.int_retained, n,
                                                          ModelDetail::IntDomain{domain.min(), domain.max()}, retained);
        ModelDetail::TableRecorder::append_domains(edit, s, first, n, domain);
        edit.commit();
        return Access::make<IntRefArray>(s.origin, first, static_cast<std::uint32_t>(n));
    }

    Model::IntRef
    Model::int_var(const IntSet& domain) {
        return int_vars_impl(1, domain, true, "Model::int_var")[0];
    }

    Model::IntRefArray
    Model::int_vars(std::size_t n, const IntSet& domain) {
        return int_vars_impl(n, domain, true, "Model::int_vars");
    }

    Model::IntAux
    Model::int_aux(const IntSet& domain) {
        return int_auxs(1, domain)[0];
    }

    Model::IntAuxArray
    Model::int_auxs(std::size_t n, const IntSet& domain) {
        const IntRefArray variables = int_vars_impl(n, domain, false, "Model::int_auxs");
        return Access::make<IntAuxArray>(Access::origin(variables), Access::first(variables), Access::size(variables));
    }

    Model::IntRef
    Model::int_var(int min, int max) {
        return int_vars_impl(1, min, max, true, "Model::int_var")[0];
    }

    Model::IntRefArray
    Model::int_vars(std::size_t n, int min, int max) {
        return int_vars_impl(n, min, max, true, "Model::int_vars");
    }

    Model::IntAux
    Model::int_aux(int min, int max) {
        return int_auxs(1, min, max)[0];
    }

    Model::IntAuxArray
    Model::int_auxs(std::size_t n, int min, int max) {
        const IntRefArray variables = int_vars_impl(n, min, max, false, "Model::int_auxs");
        return Access::make<IntAuxArray>(Access::origin(variables), Access::first(variables), Access::size(variables));
    }

    Model::IntRef
    Model::keep(IntAux variable) {
        return keep_variable<ModelDetail::IntFamily>(_store, variable.id());
    }

    namespace {
        /// Return a \a Matrix view of the \a type variables of \a store in
        /// \a variables, with \a columns and \a rows.
        template <class Matrix, class Array>
        Matrix
        matrix_view(const std::unique_ptr<ModelDetail::Store>& store, ModelVariableType type, Array variables,
                    std::size_t columns, std::size_t rows) {
            const ModelDetail::Store& s = ModelDetail::construction_store(store, "Model::matrix");
            if (columns > std::numeric_limits<std::uint32_t>::max() ||
                rows > std::numeric_limits<std::uint32_t>::max() ||
                (columns != 0 && rows > variables.size() / columns) || columns * rows != variables.size())
                throw ModelInvalidArgument("Model::matrix: dimensions do not match array");
            if (Access::size(variables) != 0 &&
                !ModelDetail::accepts(s, type,
                                      ModelDetail::make_handle(Access::origin(variables), Access::first(variables))))
                throw ModelInvalidHandle("Model::matrix: invalid or unrelated array");
            return Access::make<Matrix>(Access::origin(variables), Access::first(variables),
                                        static_cast<std::uint32_t>(columns), static_cast<std::uint32_t>(columns),
                                        static_cast<std::uint32_t>(rows));
        }
    } // namespace

    Model::IntRefMatrix
    Model::matrix(IntRefArray variables, std::size_t columns, std::size_t rows) const {
        return matrix_view<IntRefMatrix>(_store, ModelVariableType::Integer, variables, columns, rows);
    }

    Model::IntAuxMatrix
    Model::matrix(IntAuxArray variables, std::size_t columns, std::size_t rows) const {
        return matrix_view<IntAuxMatrix>(_store, ModelVariableType::Integer, variables, columns, rows);
    }

    Model::BoolRefMatrix
    Model::matrix(BoolRefArray variables, std::size_t columns, std::size_t rows) const {
        return matrix_view<BoolRefMatrix>(_store, ModelVariableType::Boolean, variables, columns, rows);
    }

    Model::BoolAuxMatrix
    Model::matrix(BoolAuxArray variables, std::size_t columns, std::size_t rows) const {
        return matrix_view<BoolAuxMatrix>(_store, ModelVariableType::Boolean, variables, columns, rows);
    }

    Model::BoolRef
    Model::bool_var(int min, int max) {
        return bool_vars_impl(1, min, max, true, "Model::bool_var")[0];
    }

    Model::BoolRefArray
    Model::bool_vars(std::size_t n, int min, int max) {
        return bool_vars_impl(n, min, max, true, "Model::bool_vars");
    }

    Model::BoolAux
    Model::bool_aux(int min, int max) {
        return bool_auxs(1, min, max)[0];
    }

    Model::BoolAuxArray
    Model::bool_auxs(std::size_t n, int min, int max) {
        const BoolRefArray variables = bool_vars_impl(n, min, max, false, "Model::bool_auxs");
        return Access::make<BoolAuxArray>(Access::origin(variables), Access::first(variables), Access::size(variables));
    }

    Model::BoolRefArray
    Model::bool_vars_impl(std::size_t n, int min, int max, bool retained, const char* where) {
        ModelDetail::Store& s = ModelDetail::construction_store(_store, where);
        if (min < 0 || max > 1)
            throw Int::NotZeroOne(where);
        if (min > max)
            throw Int::VariableEmptyDomain(where);
        if (n == 0)
            return Access::make<BoolRefArray>(s.origin, static_cast<std::uint32_t>(s.bool_domains.size()), 0);
        ModelDetail::StoreEdit edit(s, where);
        const std::uint32_t first = edit.append_variables(
            s.bool_domains, s.bool_retained, n,
            ModelDetail::BoolDomain{static_cast<unsigned char>(min), static_cast<unsigned char>(max)}, retained);
        edit.commit();
        return Access::make<BoolRefArray>(s.origin, first, static_cast<std::uint32_t>(n));
    }

    Model::BoolRef
    Model::keep(BoolAux variable) {
        return keep_variable<ModelDetail::BoolFamily>(_store, variable.id());
    }

    namespace {
        /// Return the one family of the nonempty fields of \a variables, or
        /// Integer when every field is empty.
        ModelVariableType
        group_type(const ModelDependencies& variables, const char* location) {
            ModelVariableType type = ModelVariableType::Integer;
            unsigned int families = 0;
            auto select = [&](const auto& expressions, ModelVariableType family) {
                if (expressions.size() == 0)
                    return;
                type = family;
                ++families;
            };
            select(variables.integers, ModelVariableType::Integer);
            select(variables.booleans, ModelVariableType::Boolean);
#ifdef GECODE_HAS_FLOAT_VARS
            select(variables.floats, ModelVariableType::Float);
#endif
#ifdef GECODE_HAS_SET_VARS
            select(variables.sets, ModelVariableType::Set);
#endif
            if (families > 1)
                throw ModelInvalidArgument(std::string(location) + ": group mixes variable families");
            return type;
        }

        /// Return the variable indexes of validated \a expressions.
        template <class Args>
        ModelDetail::Pool<std::uint32_t>
        group_indexes(const Args& expressions, const char* location) {
            ModelDetail::Pool<std::uint32_t> indexes;
            indexes.reserve(dependency_count(expressions));
            for (const auto& expression : expressions)
                indexes.push_back(handle_index(dependency_id(expression, location)));
            return indexes;
        }
    } // namespace

    namespace {
        /// Throw ModelInvalidArgument for an empty declaration \a name.
        void
        require_name(const std::string& name, const char* location) {
            if (name.empty())
                throw ModelInvalidArgument(std::string(location) + ": empty name");
        }
    } // namespace

    void
    variable_group(Model& model, std::string name, const ModelDependencies& variables) {
        const char* location = "variable_group(Model)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
        require_name(name, location);
        const ModelVariableType type = group_type(variables, location);
        validate_dependencies(s, variables, location);
        ModelDetail::Pool<std::uint32_t> indexes;
        switch (type) {
        case ModelVariableType::Integer:
            indexes = group_indexes(variables.integers, location);
            break;
        case ModelVariableType::Boolean:
            indexes = group_indexes(variables.booleans, location);
            break;
#ifdef GECODE_HAS_FLOAT_VARS
        case ModelVariableType::Float:
            indexes = group_indexes(variables.floats, location);
            break;
#endif
#ifdef GECODE_HAS_SET_VARS
        case ModelVariableType::Set:
            indexes = group_indexes(variables.sets, location);
            break;
#endif
        default:
            GECODE_NEVER;
        }
        ModelDetail::StoreEdit edit(s, location);
        auto& groups = edit.family(s.variable_metadata).groups;
        (void)edit.reserve(groups, 1);
        groups.push_back({std::move(name), type, std::move(indexes), false});
        edit.commit();
    }

#ifdef GECODE_HAS_FLOAT_VARS
    Model::FloatRefMatrix
    Model::matrix(FloatRefArray variables, std::size_t columns, std::size_t rows) const {
        return matrix_view<FloatRefMatrix>(_store, ModelVariableType::Float, variables, columns, rows);
    }

    Model::FloatAuxMatrix
    Model::matrix(FloatAuxArray variables, std::size_t columns, std::size_t rows) const {
        return matrix_view<FloatAuxMatrix>(_store, ModelVariableType::Float, variables, columns, rows);
    }
    Model::FloatRef
    Model::float_var(FloatNum min, FloatNum max) {
        return float_vars_impl(1, min, max, true, "Model::float_var")[0];
    }
    Model::FloatRefArray
    Model::float_vars(std::size_t n, FloatNum min, FloatNum max) {
        return float_vars_impl(n, min, max, true, "Model::float_vars");
    }
    Model::FloatAux
    Model::float_aux(FloatNum min, FloatNum max) {
        return float_auxs(1, min, max)[0];
    }
    Model::FloatAuxArray
    Model::float_auxs(std::size_t n, FloatNum min, FloatNum max) {
        const FloatRefArray variables = float_vars_impl(n, min, max, false, "Model::float_auxs");
        return Access::make<FloatAuxArray>(Access::origin(variables), Access::first(variables),
                                           Access::size(variables));
    }
    Model::FloatRefArray
    Model::float_vars_impl(std::size_t n, FloatNum min, FloatNum max, bool retained, const char* where) {
        ModelDetail::Store& s = ModelDetail::construction_store(_store, where);
        Float::Limits::check(min, where);
        Float::Limits::check(max, where);
        if (min > max)
            throw Float::VariableEmptyDomain(where);
        if (!n)
            return Access::make<FloatRefArray>(s.origin,
                                               static_cast<std::uint32_t>(s.floats ? s.floats->domains.size() : 0), 0);
        ModelDetail::StoreEdit edit(s, where);
        const std::uint32_t first = edit.append_variables(edit.family(s.floats).domains, s.float_retained, n,
                                                          ModelDetail::FloatDomain{min, max}, retained);
        edit.commit();
        return Access::make<FloatRefArray>(s.origin, first, static_cast<std::uint32_t>(n));
    }

    Model::FloatRef
    Model::keep(FloatAux variable) {
        return keep_variable<ModelDetail::FloatFamily>(_store, variable.id());
    }

    namespace {
        /// Record the float variable \a x as the objective of \a model with BAB \a step
        void
        record_float_objective(Model& model, Model::FloatExpr x, FloatNum step, Sense sense, const char* location) {
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
            const std::uint64_t id = ModelDetail::FloatIdentity::require(std::move(x), location);
            validate_float(s, id, location);
            if (!std::isfinite(step) || step < 0.0)
                throw ModelInvalidArgument(std::string(location) +
                                           ": float optimization step must be finite and nonnegative");
            reject_second_objective(s, location);
            ModelDetail::Objective objective = new_objective(s, ModelDetail::ObjectiveKind::Float, sense);
            objective.float_variable = handle_index(id);
            objective.float_step = step;
            ModelDetail::StoreEdit edit(s, location);
            edit.commit();
            s.objective = std::move(objective);
        }
    } // namespace

    void
    minimize(Model& m, Model::FloatExpr x, FloatNum step) {
        record_float_objective(m, std::move(x), step, Sense::Minimize, "minimize(Model,float)");
    }
    void
    maximize(Model& m, Model::FloatExpr x, FloatNum step) {
        record_float_objective(m, std::move(x), step, Sense::Maximize, "maximize(Model,float)");
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    Model::SetRefMatrix
    Model::matrix(SetRefArray variables, std::size_t columns, std::size_t rows) const {
        return matrix_view<SetRefMatrix>(_store, ModelVariableType::Set, variables, columns, rows);
    }

    Model::SetAuxMatrix
    Model::matrix(SetAuxArray variables, std::size_t columns, std::size_t rows) const {
        return matrix_view<SetAuxMatrix>(_store, ModelVariableType::Set, variables, columns, rows);
    }

    Model::SetRef
    Model::set_var(int min, int max, unsigned int cmin, unsigned int cmax) {
        return set_var(IntSet(), IntSet(min, max), cmin, cmax);
    }
    Model::SetRef
    Model::set_var(const IntSet& glb, const IntSet& lub, unsigned int cmin, unsigned int cmax) {
        return set_vars(1, glb, lub, cmin, cmax)[0];
    }
    Model::SetRefArray
    Model::set_vars(std::size_t n, const IntSet& glb, const IntSet& lub, unsigned int cmin, unsigned int cmax) {
        return set_vars_impl(n, glb, lub, cmin, cmax, true, "Model::set_vars");
    }
    Model::SetAux
    Model::set_aux(int min, int max, unsigned int cmin, unsigned int cmax) {
        return set_aux(IntSet(), IntSet(min, max), cmin, cmax);
    }
    Model::SetAux
    Model::set_aux(const IntSet& glb, const IntSet& lub, unsigned int cmin, unsigned int cmax) {
        return set_auxs(1, glb, lub, cmin, cmax)[0];
    }
    Model::SetAuxArray
    Model::set_auxs(std::size_t n, const IntSet& glb, const IntSet& lub, unsigned int cmin, unsigned int cmax) {
        const SetRefArray variables = set_vars_impl(n, glb, lub, cmin, cmax, false, "Model::set_auxs");
        return Access::make<SetAuxArray>(Access::origin(variables), Access::first(variables), Access::size(variables));
    }
    Model::SetRefArray
    Model::set_vars_impl(std::size_t n, const IntSet& glb, const IntSet& lub, unsigned int cmin, unsigned int cmax,
                         bool retained, const char* where) {
        ModelDetail::Store& s = ModelDetail::construction_store(_store, where);
        Set::Limits::check(glb, where);
        Set::Limits::check(lub, where);
        Set::Limits::check(cmax, where);
        if (cmin > cmax || cmax > Set::Limits::card || cmin > lub.size() || cmax < glb.size())
            throw Set::VariableEmptyDomain(where);
        cmin = std::max(cmin, glb.size());
        cmax = std::min(cmax, lub.size());
        IntSetRanges glbr(glb);
        IntSetRanges lubr(lub);
        if (!Iter::Ranges::subset(glbr, lubr))
            throw Set::VariableEmptyDomain(where);
        if (!n)
            return Access::make<SetRefArray>(s.origin, static_cast<std::uint32_t>(s.sets ? s.sets->domains.size() : 0),
                                             0);
        const std::size_t growth = ModelDetail::checked_set_bound_growth(s.sets ? s.sets->bounds.size() : 0,
                                                                         glb.ranges(), lub.ranges(), n, where);
        ModelDetail::Pool<int> bounds;
        bounds.reserve(growth / n);
        for (IntSetRanges r(glb); r(); ++r) {
            bounds.push_back(r.min());
            bounds.push_back(r.max());
        }
        for (IntSetRanges r(lub); r(); ++r) {
            bounds.push_back(r.min());
            bounds.push_back(r.max());
        }
        const std::uint32_t gr = static_cast<std::uint32_t>(glb.ranges());
        const std::uint32_t lr = static_cast<std::uint32_t>(lub.ranges());
        ModelDetail::StoreEdit edit(s, where);
        ModelDetail::SetModule& sets = edit.family(s.sets);
        const std::uint32_t first = edit.reserve(sets.domains, n);
        std::uint32_t bound = edit.reserve(sets.bounds, growth);
        ModelDetail::BitPool* flags = edit.reserve_retention(s.set_retained, first, n, retained);
        for (std::size_t i = 0; i < n; i++) {
            sets.bounds.append(bounds.begin(), bounds.end());
            sets.domains.push_back({bound, gr, lr, cmin, cmax});
            bound += static_cast<std::uint32_t>(bounds.size());
        }
        if (flags)
            flags->resize(first + n, retained);
        edit.commit();
        return Access::make<SetRefArray>(s.origin, first, static_cast<std::uint32_t>(n));
    }
    Model::SetRef
    Model::keep(SetAux variable) {
        return keep_variable<ModelDetail::SetFamily>(_store, variable.id());
    }
#endif

    std::size_t
    Model::int_var_count() const noexcept {
        return _store ? _store->int_domains.size() : 0;
    }
    std::size_t
    Model::bool_var_count() const noexcept {
        return _store ? _store->bool_domains.size() : 0;
    }
#ifdef GECODE_HAS_FLOAT_VARS
    std::size_t
    Model::float_var_count() const noexcept {
        return _store && _store->floats ? _store->floats->domains.size() : 0;
    }
#endif
#ifdef GECODE_HAS_SET_VARS
    std::size_t
    Model::set_var_count() const noexcept {
        return _store && _store->sets ? _store->sets->domains.size() : 0;
    }
#endif
    std::size_t
    Model::operation_count() const noexcept {
        return _store ? _store->operations.size() : 0;
    }

    namespace {

        void validate_objective(const ModelDetail::Store&, const Model::IntExpr&, const ModelDetail::NormalizedIntExpr&,
                                const char*);
        ModelDetail::Objective affine_objective(const ModelDetail::Store&, ModelDetail::ObjectiveKind, Sense,
                                                const ModelDetail::NormalizedIntExpr*, std::size_t);
        /// Record \a expressions as the pending objective of \a model of
        /// \a kind, to be lowered by expression legalization
        void
        record_pending_objective(ModelDetail::Store& s, ModelDetail::Pool<Model::IntExpr> expressions,
                                 ModelDetail::ObjectiveKind kind, Sense sense, const char* location) {
            ModelDetail::ExpressionNodeSet seen;
            for (const auto& expression : expressions)
                ModelDetail::IntExpressionRecorder::validate_materialized(s, expression, location, seen);
            ModelDetail::Objective objective = new_objective(s, ModelDetail::ObjectiveKind::Pending, sense);
            objective.expressions = std::make_shared<const ModelDetail::Pool<Model::IntExpr>>(std::move(expressions));
            objective.pending_kind = kind;
            ModelDetail::StoreEdit edit(s, location);
            edit.commit();
            s.objective = std::move(objective);
        }

        /// Record \a expression as the integer objective of \a model
        void
        record_objective(Model& model, Model::IntExpr expression, Sense sense, const char* location) {
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
            reject_second_objective(s, location);
            if (Access::compound(expression)) {
                record_pending_objective(s, ModelDetail::Pool<Model::IntExpr>(&expression, &expression + 1),
                                         ModelDetail::ObjectiveKind::Integer, sense, location);
                return;
            }

            ModelDetail::NormalizedIntExpr normalized =
                ModelDetail::IntNormalizer::normalize(s, expression, nullptr, location);
            validate_objective(s, expression, normalized, location);
            ModelDetail::StoreEdit edit(s, location);
            ModelDetail::append_bool_views(edit, s, normalized);
            ModelDetail::Objective objective =
                affine_objective(s, ModelDetail::ObjectiveKind::Integer, sense, &normalized, 1);
            edit.commit();
            s.objective = std::move(objective);
        }

        /**
         * Throw ModelLimitExceeded unless \a expression, normalized as
         * \a normalized, fits an objective of \a s: fewer than INT_MAX
         * terms, a constant within the Gecode integer limits, and a linear
         * that check_native_linear accepts. Like MiniModel, bounds beyond the
         * limits are clamped when the objective is materialized.
         */
        void
        validate_objective(const ModelDetail::Store& s, const Model::IntExpr& expression,
                           const ModelDetail::NormalizedIntExpr& normalized, const char* location) {
            if (normalized.terms.size() >= static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(std::string(location) + ": too many affine objective terms");
            if (normalized.constant < Int::Limits::min || normalized.constant > Int::Limits::max)
                throw ModelLimitExceeded(std::string(location) + ": objective constant outside Gecode integer limits");
            ModelDetail::check_native_linear(s, expression, nullptr, ModelDetail::LinearResult::Fresh, location);
        }

        /**
         * Return an objective of \a kind and \a sense that the model of \a s
         * declares, with one record for each of the \a n \a expressions, whose
         * Boolean terms refer to their views.
         */
        ModelDetail::Objective
        affine_objective(const ModelDetail::Store& s, ModelDetail::ObjectiveKind kind, Sense sense,
                         const ModelDetail::NormalizedIntExpr* expressions, std::size_t n) {
            ModelDetail::Pool<ModelDetail::ObjectiveRecord> records;
            records.reserve(n);
            for (std::size_t i = 0; i < n; ++i) {
                ModelDetail::ObjectiveRecord record = {};
                record.constant = expressions[i].constant;
                record.terms.reserve(expressions[i].terms.size());
                for (const auto& term : expressions[i].terms)
                    record.terms.push_back({term.variable, term.coefficient});
                records.push_back(std::move(record));
            }
            ModelDetail::Objective objective = new_objective(s, kind, sense);
            objective.records =
                std::make_shared<const ModelDetail::Pool<ModelDetail::ObjectiveRecord>>(std::move(records));
            return objective;
        }

        /// Record \a expressions as the lexicographic objective of \a model
        void
        record_lex_objective(Model& model, const Model::IntExprArgs& expressions, Sense sense, const char* location) {
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
            if (expressions.size() == 0)
                throw ModelInvalidArgument(std::string(location) + ": empty lexicographic objective");
            reject_second_objective(s, location);
            bool compound = false;
            for (const auto& expression : expressions)
                compound |= Access::compound(expression);
            if (compound) {
                record_pending_objective(s, ModelDetail::Pool<Model::IntExpr>(expressions.begin(), expressions.end()),
                                         ModelDetail::ObjectiveKind::Lexicographic, sense, location);
                return;
            }
            ModelDetail::Pool<ModelDetail::NormalizedIntExpr> normalized;
            normalized.reserve(static_cast<std::size_t>(expressions.size()));
            for (const Model::IntExpr& expression : expressions) {
                normalized.push_back(ModelDetail::IntNormalizer::normalize(s, expression, nullptr, location));
                validate_objective(s, expression, normalized.back(), location);
            }
            ModelDetail::StoreEdit edit(s, location);
            for (auto& expression : normalized)
                ModelDetail::append_bool_views(edit, s, expression);
            ModelDetail::Objective objective = affine_objective(s, ModelDetail::ObjectiveKind::Lexicographic, sense,
                                                                normalized.data(), normalized.size());
            edit.commit();
            s.objective = std::move(objective);
        }

    } // namespace

    void
    custom_objective(Model& model, const ModelDependencies& dependencies, ModelObjectivePruneCallback prune,
                     ModelObjectiveCompareCallback compare) {
        const char* location = "custom_objective(Model)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
        reject_second_objective(s, location);
        if (!prune || !compare)
            throw ModelInvalidArgument("custom_objective(Model): both callbacks are required");

        validate_dependencies(s, dependencies, location);
        auto custom = std::make_shared<const ModelDetail::CustomObjective>(
            dependency_indexes(dependencies.integers, location), dependency_indexes(dependencies.booleans, location),
#ifdef GECODE_HAS_FLOAT_VARS
            dependency_indexes(dependencies.floats, location),
#endif
#ifdef GECODE_HAS_SET_VARS
            dependency_indexes(dependencies.sets, location),
#endif
            std::move(prune), std::move(compare));
        // A custom objective has no direction; the default sense is unused.
        ModelDetail::Objective objective = new_objective(s, ModelDetail::ObjectiveKind::Custom, Sense::Minimize);
        ModelDetail::StoreEdit edit(s, location);
        edit.commit();
        if (s.int_retained)
            for (std::uint32_t index : custom->integers)
                s.int_retained->set(index, true);
        if (s.bool_retained)
            for (std::uint32_t index : custom->booleans)
                s.bool_retained->set(index, true);
#ifdef GECODE_HAS_FLOAT_VARS
        if (s.float_retained)
            for (std::uint32_t index : custom->floats)
                s.float_retained->set(index, true);
#endif
#ifdef GECODE_HAS_SET_VARS
        if (s.set_retained)
            for (std::uint32_t index : custom->sets)
                s.set_retained->set(index, true);
#endif
        objective.custom = std::move(custom);
        s.objective = std::move(objective);
    }

    void
    minimize(Model& model, Model::IntExpr expression) {
        record_objective(model, std::move(expression), Sense::Minimize, "minimize(Model)");
    }

    void
    maximize(Model& model, Model::IntExpr expression) {
        record_objective(model, std::move(expression), Sense::Maximize, "maximize(Model)");
    }

    void
    minimize(Model& model, const Model::IntExprArgs& expressions) {
        record_lex_objective(model, expressions, Sense::Minimize, "minimize(Model,lex)");
    }

    void
    maximize(Model& model, const Model::IntExprArgs& expressions) {
        record_lex_objective(model, expressions, Sense::Maximize, "maximize(Model,lex)");
    }

    void
    output_text(Model& model, std::string text) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "output_text(Model)");
        ModelDetail::StoreEdit edit(s, "output_text(Model)");
        ModelDetail::OutputStore& output = edit.family(s.output);
        const std::uint32_t first = edit.reserve(output.text, text.size());
        output.text.append(text.begin(), text.end());
        (void)edit.reserve(output.segments, 1);
        output.segments.push_back(
            {first, 1, 1, static_cast<std::uint32_t>(text.size()), ModelOutputKind::Text, ModelOutputFormat()});
        edit.commit();
    }

    void
    output(Model& model, IntRef variable, const ModelOutputFormat& format) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "output(Model, IntRef)");
        validate_int(s, variable.id(), "output(Model, IntRef)");
        require_retained_cells<ModelDetail::IntFamily>(s, handle_index(variable.id()), 1, 1, 1,
                                                       "output(Model, IntRef)");
        record_output_descriptor(s, ModelOutputKind::IntScalar, handle_index(variable.id()), 1, 1, 1, format,
                                 "output(Model, IntRef)");
    }

    void
    output(Model& model, BoolRef variable, const ModelOutputFormat& format) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "output(Model, BoolRef)");
        validate_bool(s, variable.id(), "output(Model, BoolRef)");
        require_retained_cells<ModelDetail::BoolFamily>(s, handle_index(variable.id()), 1, 1, 1,
                                                        "output(Model, BoolRef)");
        record_output_descriptor(s, ModelOutputKind::BoolScalar, handle_index(variable.id()), 1, 1, 1, format,
                                 "output(Model, BoolRef)");
    }
#ifdef GECODE_HAS_FLOAT_VARS
    void
    output(Model& model, FloatRef variable, const ModelOutputFormat& format) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "output(Model, FloatRef)");
        validate_float(s, variable.id(), "output(Model, FloatRef)");
        require_retained_cells<ModelDetail::FloatFamily>(s, handle_index(variable.id()), 1, 1, 1,
                                                         "output(Model, FloatRef)");
        record_output_descriptor(s, ModelOutputKind::FloatScalar, handle_index(variable.id()), 1, 1, 1, format,
                                 "output(Model, FloatRef)");
    }

    void
    output(Model& model, Model::FloatRefArray variables, const ModelOutputFormat& format) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "output(Model, FloatRefArray)");
        const std::uint32_t first = variables.empty() ? 0 : handle_index(variables[0].id());
        if (!variables.empty()) {
            validate_float(s, variables[0].id(), "output(Model, FloatRefArray)");
            validate_float(s, variables[variables.size() - 1].id(), "output(Model, FloatRefArray)");
        }
        require_retained_cells<ModelDetail::FloatFamily>(s, first, 1, 1, static_cast<std::uint32_t>(variables.size()),
                                                         "output(Model, FloatRefArray)");
        record_output_descriptor(s, ModelOutputKind::FloatArray, first, 1, 1,
                                 static_cast<std::uint32_t>(variables.size()), format, "output(Model, FloatRefArray)");
    }
#endif
#ifdef GECODE_HAS_SET_VARS
    void
    output(Model& model, SetRef variable, const ModelOutputFormat& format) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "output(Model, SetRef)");
        validate_set(s, variable.id(), "output(Model, SetRef)");
        require_retained_cells<ModelDetail::SetFamily>(s, handle_index(variable.id()), 1, 1, 1,
                                                       "output(Model, SetRef)");
        record_output_descriptor(s, ModelOutputKind::SetScalar, handle_index(variable.id()), 1, 1, 1, format,
                                 "output(Model, SetRef)");
    }

    void
    output(Model& model, Model::SetRefArray variables, const ModelOutputFormat& format) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "output(Model, SetRefArray)");
        const std::uint32_t first = variables.empty() ? 0 : handle_index(variables[0].id());
        if (!variables.empty()) {
            validate_set(s, variables[0].id(), "output(Model, SetRefArray)");
            validate_set(s, variables[variables.size() - 1].id(), "output(Model, SetRefArray)");
        }
        require_retained_cells<ModelDetail::SetFamily>(s, first, 1, 1, static_cast<std::uint32_t>(variables.size()),
                                                       "output(Model, SetRefArray)");
        record_output_descriptor(s, ModelOutputKind::SetArray, first, 1, 1,
                                 static_cast<std::uint32_t>(variables.size()), format, "output(Model, SetRefArray)");
    }
#endif

    void
    output(Model& model, Model::IntRefArray variables, const ModelOutputFormat& format) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "output(Model, IntRefArray)");
        const std::uint32_t first = variables.empty() ? 0 : handle_index(variables[0].id());
        if (!variables.empty()) {
            validate_int(s, variables[0].id(), "output(Model, IntRefArray)");
            validate_int(s, variables[variables.size() - 1].id(), "output(Model, IntRefArray)");
        }
        require_retained_cells<ModelDetail::IntFamily>(s, first, 1, 1, static_cast<std::uint32_t>(variables.size()),
                                                       "output(Model, IntRefArray)");
        record_output_descriptor(s, ModelOutputKind::IntArray, first, 1, 1,
                                 static_cast<std::uint32_t>(variables.size()), format, "output(Model, IntRefArray)");
    }

    void
    output(Model& model, Model::BoolRefArray variables, const ModelOutputFormat& format) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "output(Model, BoolRefArray)");
        const std::uint32_t first = variables.empty() ? 0 : handle_index(variables[0].id());
        if (!variables.empty()) {
            validate_bool(s, variables[0].id(), "output(Model, BoolRefArray)");
            validate_bool(s, variables[variables.size() - 1].id(), "output(Model, BoolRefArray)");
        }
        require_retained_cells<ModelDetail::BoolFamily>(s, first, 1, 1, static_cast<std::uint32_t>(variables.size()),
                                                        "output(Model, BoolRefArray)");
        record_output_descriptor(s, ModelOutputKind::BoolArray, first, 1, 1,
                                 static_cast<std::uint32_t>(variables.size()), format, "output(Model, BoolRefArray)");
    }

    void
    output(Model& model, Model::IntRefMatrix variables, const ModelOutputFormat& format) {
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), "output(Model, IntRefMatrix)");
        if (!variables.empty()) {
            validate_int(s, make_handle(Access::origin(variables), Access::first(variables)),
                         "output(Model, IntRefMatrix)");
            validate_int(s, last_cell(variables), "output(Model, IntRefMatrix)");
        }
        require_retained_cells<ModelDetail::IntFamily>(s, Access::first(variables), Access::stride(variables),
                                                       Access::rows(variables), Access::columns(variables),
                                                       "output(Model, IntRefMatrix)");
        record_output_descriptor(s, ModelOutputKind::IntGrid, Access::first(variables), Access::stride(variables),
                                 Access::rows(variables), Access::columns(variables), format,
                                 "output(Model, IntRefMatrix)");
    }

    void
    output(Model& model, Model::BoolRefMatrix variables, const ModelOutputFormat& format) {
        const char* location = "output(Model, BoolRefMatrix)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
        if (!variables.empty()) {
            validate_bool(s, make_handle(Access::origin(variables), Access::first(variables)), location);
            validate_bool(s, last_cell(variables), location);
        }
        require_retained_cells<ModelDetail::BoolFamily>(s, Access::first(variables), Access::stride(variables),
                                                        Access::rows(variables), Access::columns(variables), location);
        record_output_rows(s, variables, ModelOutputKind::BoolArray, format, location);
    }

#ifdef GECODE_HAS_SET_VARS
    void
    output(Model& model, Model::SetRefMatrix variables, const ModelOutputFormat& format) {
        const char* location = "output(Model, SetRefMatrix)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
        if (!variables.empty()) {
            validate_set(s, make_handle(Access::origin(variables), Access::first(variables)), location);
            validate_set(s, last_cell(variables), location);
        }
        require_retained_cells<ModelDetail::SetFamily>(s, Access::first(variables), Access::stride(variables),
                                                       Access::rows(variables), Access::columns(variables), location);
        record_output_rows(s, variables, ModelOutputKind::SetArray, format, location);
    }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    void
    output(Model& model, Model::FloatRefMatrix variables, const ModelOutputFormat& format) {
        const char* location = "output(Model, FloatRefMatrix)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
        if (!variables.empty()) {
            validate_float(s, make_handle(Access::origin(variables), Access::first(variables)), location);
            validate_float(s, last_cell(variables), location);
        }
        require_retained_cells<ModelDetail::FloatFamily>(s, Access::first(variables), Access::stride(variables),
                                                         Access::rows(variables), Access::columns(variables), location);
        record_output_rows(s, variables, ModelOutputKind::FloatArray, format, location);
    }
#endif

    void
    output_callback(Model& model, std::string name, const ModelDependencies& dependencies,
                    ModelOutputCallback callback) {
        const char* location = "output_callback(Model)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
        require_name(name, location);
        if (!callback)
            throw ModelInvalidArgument("output_callback(Model): empty callback");
        validate_dependencies(s, dependencies, location);
        require_retained(s, dependencies, location);
        std::shared_ptr<const ModelDetail::OutputCallback> owned(
            new ModelDetail::OutputCallback(std::move(name), std::move(callback)));
        ModelDetail::StoreEdit edit(s, location);
        ModelDetail::OutputStore& output = edit.family(s.output);
        auto& indexes = output.callback_dependencies;
        const std::uint32_t int_first = append_dependencies(edit, indexes, dependencies.integers, location);
        const std::uint32_t bool_first = append_dependencies(edit, indexes, dependencies.booleans, location);
#ifdef GECODE_HAS_FLOAT_VARS
        const std::uint32_t float_first = append_dependencies(edit, indexes, dependencies.floats, location);
#endif
#ifdef GECODE_HAS_SET_VARS
        const std::uint32_t set_first = append_dependencies(edit, indexes, dependencies.sets, location);
#endif
        (void)edit.reserve(output.callbacks, 1);
        output.callbacks.push_back(std::move(owned));
        const std::uint32_t record = edit.reserve(output.callback_records, 1);
        output.callback_records.push_back(
            {int_first, bool_first, static_cast<std::uint32_t>(dependency_count(dependencies.integers)),
             static_cast<std::uint32_t>(dependency_count(dependencies.booleans))
#ifdef GECODE_HAS_FLOAT_VARS
                 ,
             float_first, static_cast<std::uint32_t>(dependency_count(dependencies.floats))
#endif
#ifdef GECODE_HAS_SET_VARS
                              ,
             set_first, static_cast<std::uint32_t>(dependency_count(dependencies.sets))
#endif
            });
        (void)edit.reserve(output.segments, 1);
        output.segments.push_back({record, 0, 0, 0, ModelOutputKind::Callback, ModelOutputFormat()});
        edit.commit();
    }

    void
    post(Model& model, std::string name, const ModelDependencies& dependencies, ModelPropagatorCallback callback) {
        const char* location = "post(Model,propagator)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
        require_name(name, location);
        if (!callback)
            throw ModelInvalidArgument("post(Model,propagator): empty callback");
        std::shared_ptr<const ModelDetail::CustomCallback> stored =
            std::make_shared<PropagatorCallback>(std::move(name), std::move(callback));
        record_custom(s, dependencies, std::move(stored), ModelDetail::OperationKind::CustomPropagator, location);
    }

    void
    branch(Model& model, std::string name, const ModelDependencies& dependencies, ModelBrancherCallback callback) {
        const char* location = "branch(Model,brancher)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
        require_name(name, location);
        if (!callback)
            throw ModelInvalidArgument("branch(Model,brancher): empty callback");
        std::shared_ptr<const ModelDetail::CustomCallback> stored =
            std::make_shared<BrancherCallback>(std::move(name), std::move(callback));
        record_custom(s, dependencies, std::move(stored), ModelDetail::OperationKind::CustomBrancher, location);
    }

    namespace {

        /// Record a branching object declaration of \a kind over \a variables.
        template <class Handle>
        Handle
        record_branch_object(Model& model, const ModelDependencies& dependencies, ModelDetail::BranchObjectKind kind,
                             double decay, const char* location) {
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
            if (!(decay >= 0.0 && decay <= 1.0))
                throw ModelInvalidArgument(std::string(location) + ": decay must lie in [0,1]");
            validate_dependencies(s, dependencies, location);
            const bool booleans = ModelDetail::is_bool_branch_object(kind);
            const std::size_t count =
                booleans ? dependency_count(dependencies.booleans) : dependency_count(dependencies.integers);
            if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(std::string(location) + ": too many variables");
            ModelDetail::StoreEdit edit(s, location);
            ModelDetail::CustomStore& custom = edit.family(s.custom);
            const std::uint32_t first =
                booleans ? append_dependencies(edit, custom.bool_dependencies, dependencies.booleans, location)
                         : append_dependencies(edit, custom.int_dependencies, dependencies.integers, location);
            const std::uint32_t record = edit.reserve(custom.branch_objects, 1);
            custom.branch_objects.push_back({s.origin, first, static_cast<std::uint32_t>(count), kind, decay});
            (void)edit.append_operation(ModelDetail::OperationKind::BranchObject, record);
            edit.commit();
            return Access::make<Handle>(s.origin, record);
        }

    } // namespace

    ModelIntAFC
    afc(Model& model, const Model::IntExprArgs& variables, double decay) {
        return record_branch_object<ModelIntAFC>(model, {variables}, ModelDetail::BranchObjectKind::IntAFC, decay,
                                                 "afc(Model)");
    }

    ModelBoolAFC
    afc(Model& model, const Model::BoolExprArgs& variables, double decay) {
        return record_branch_object<ModelBoolAFC>(model, {{}, variables}, ModelDetail::BranchObjectKind::BoolAFC, decay,
                                                  "afc(Model)");
    }

    ModelIntAction
    action(Model& model, const Model::IntExprArgs& variables, double decay) {
        return record_branch_object<ModelIntAction>(model, {variables}, ModelDetail::BranchObjectKind::IntAction, decay,
                                                    "action(Model)");
    }

    ModelBoolAction
    action(Model& model, const Model::BoolExprArgs& variables, double decay) {
        return record_branch_object<ModelBoolAction>(model, {{}, variables}, ModelDetail::BranchObjectKind::BoolAction,
                                                     decay, "action(Model)");
    }

    ModelIntCHB
    chb(Model& model, const Model::IntExprArgs& variables) {
        return record_branch_object<ModelIntCHB>(model, {variables}, ModelDetail::BranchObjectKind::IntCHB, 1.0,
                                                 "chb(Model)");
    }

    ModelBoolCHB
    chb(Model& model, const Model::BoolExprArgs& variables) {
        return record_branch_object<ModelBoolCHB>(model, {{}, variables}, ModelDetail::BranchObjectKind::BoolCHB, 1.0,
                                                  "chb(Model)");
    }

    namespace {

        /// The events that a native variable trace recorder handles.
        constexpr int variable_trace_events = TE_INIT | TE_PRUNE | TE_FIX | TE_FAIL | TE_DONE;
        /// The events that the native general trace recorder handles.
        constexpr int general_trace_events = TE_PROPAGATE | TE_COMMIT | TE_POST;

        /// Return the number of variables in \a dependencies.
        std::size_t
        dependency_total(const ModelDependencies& dependencies) noexcept {
            std::size_t total = dependency_count(dependencies.integers) + dependency_count(dependencies.booleans);
#ifdef GECODE_HAS_FLOAT_VARS
            total += dependency_count(dependencies.floats);
#endif
#ifdef GECODE_HAS_SET_VARS
            total += dependency_count(dependencies.sets);
#endif
            return total;
        }

        /**
         * Append, within \a edit, the variables of a \a kind trace in
         * \a variables to their dependency pool and return the position of
         * the first.
         */
        std::uint32_t
        append_traced(ModelDetail::StoreEdit& edit, ModelDetail::CustomStore& custom,
                      const ModelDependencies& variables, ModelDetail::TraceKind kind, const char* location) {
            using ModelDetail::TraceKind;
            switch (kind) {
            case TraceKind::Integer:
                return append_dependencies(edit, custom.int_dependencies, variables.integers, location);
            case TraceKind::Boolean:
                return append_dependencies(edit, custom.bool_dependencies, variables.booleans, location);
#ifdef GECODE_HAS_FLOAT_VARS
            case TraceKind::Float:
                return append_dependencies(edit, custom.float_dependencies, variables.floats, location);
#endif
#ifdef GECODE_HAS_SET_VARS
            case TraceKind::Set:
                return append_dependencies(edit, custom.set_dependencies, variables.sets, location);
#endif
            case TraceKind::General:
                break;
            }
            return 0;
        }

        /// Record \a trace, whose variables \a edit has appended, and commit.
        void
        commit_trace(ModelDetail::StoreEdit& edit, ModelDetail::CustomStore& custom,
                     const ModelDetail::TraceRecord& trace) {
            const std::uint32_t record = edit.reserve(custom.traces, 1);
            custom.traces.push_back(trace);
            (void)edit.append_operation(ModelDetail::OperationKind::Trace, record);
            edit.commit();
        }

        /**
         * Record a trace of \a events over \a variables, all of the family of
         * \a kind, reported to \a tracer. Like native posting, record nothing
         * without variables or variable events.
         */
        void
        record_variable_trace(Model& model, const ModelDependencies& variables, ModelDetail::TraceKind kind, int events,
                              TracerBase& tracer) {
            const char* location = "trace(Model)";
            ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
            validate_dependencies(s, variables, location);
            const std::size_t count = dependency_total(variables);
            if (count == 0 || (events & variable_trace_events) == 0)
                return;
            if (count > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded(std::string(location) + ": too many variables");
            ModelDetail::StoreEdit edit(s, location);
            ModelDetail::CustomStore& custom = edit.family(s.custom);
            const std::uint32_t first = append_traced(edit, custom, variables, kind, location);
            commit_trace(edit, custom, {&tracer, first, static_cast<std::uint32_t>(count), events, kind});
        }

    } // namespace

    void
    trace(Model& model, const Model::IntExprArgs& x, int te, IntTracer& t) {
        record_variable_trace(model, {x}, ModelDetail::TraceKind::Integer, te, t);
    }

    void
    trace(Model& model, const Model::BoolExprArgs& x, int te, BoolTracer& t) {
        record_variable_trace(model, {{}, x}, ModelDetail::TraceKind::Boolean, te, t);
    }

#ifdef GECODE_HAS_FLOAT_VARS
    void
    trace(Model& model, const Model::FloatExprArgs& x, int te, FloatTracer& t) {
        ModelDependencies variables;
        variables.floats = x;
        record_variable_trace(model, variables, ModelDetail::TraceKind::Float, te, t);
    }
#endif

#ifdef GECODE_HAS_SET_VARS
    void
    trace(Model& model, const Model::SetExprArgs& x, int te, SetTracer& t) {
        ModelDependencies variables;
        variables.sets = x;
        record_variable_trace(model, variables, ModelDetail::TraceKind::Set, te, t);
    }
#endif

    void
    trace(Model& model, int te, Tracer& t) {
        const char* location = "trace(Model)";
        ModelDetail::Store& s = ModelDetail::construction_store(Access::store(model), location);
        if ((te & general_trace_events) == 0)
            return;
        ModelDetail::StoreEdit edit(s, location);
        commit_trace(edit, edit.family(s.custom), {&t, 0, 0, te, ModelDetail::TraceKind::General});
    }

} // namespace Gecode

// STATISTICS: model-any
