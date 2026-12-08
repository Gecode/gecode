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
#include <gecode/model/posting-internal.hpp>
#include <gecode/int/ldsb.hh>

#include <algorithm>
#include <utility>

namespace Gecode::ModelDetail {

    /**
     * A symmetry as a builder states it. Variable kinds list handle ids of
     * \a family; the domain kinds name one integer handle whose declared
     * domain posting reads. Posting resolves it against one branching.
     */
    struct SymmetrySpec {
        enum class Kind : unsigned char {
            Variables,
            VariableSequences,
            Values,
            ValueSequences,
            DomainValues,
            DomainReflection
        };
        Kind kind;
        ModelVariableType family;
        int sequence_size;
        /// Handle ids of the variable and domain kinds
        Pool<std::uint64_t> ids;
        /// Range bounds as pairs for Values, values for ValueSequences
        Pool<int> values;

        /// Return a handle to \a spec.
        static ModelSymmetryHandle
        handle(SymmetrySpec spec) {
            return ModelSymmetryHandle(std::make_shared<const SymmetrySpec>(std::move(spec)));
        }
        /// Return the spec of \a handle, or null for a null handle.
        static const SymmetrySpec*
        of(const ModelSymmetryHandle& handle) noexcept {
            return handle._spec.get();
        }
        /// Return whether the symmetry maps nothing, as Int::LDSB::is_empty.
        bool
        empty() const noexcept {
            return ids.empty() && values.empty();
        }
    };

} // namespace Gecode::ModelDetail

namespace Gecode {

    using ModelDetail::SymmetrySpec;
    using namespace ModelDetail::Posting;
    using ModelDetail::Pool;

    namespace {
        using SpecKind = SymmetrySpec::Kind;

        /// Return the spec of the native value symmetry \a native.
        SymmetrySpec
        native_value_spec(const SymmetryHandle& native, const char* where) {
            if (native.ref == nullptr)
                throw ModelInvalidArgument(std::string(where) + ": null native symmetry");
            SymmetrySpec spec{SpecKind::Values, ModelVariableType::Integer, 0, {}, {}};
            if (const auto* values = dynamic_cast<const Int::LDSB::ValueSymmetryObject*>(native.ref)) {
                spec.values.reserve(2 * static_cast<std::size_t>(values->values.ranges()));
                for (int i = 0; i < values->values.ranges(); i++) {
                    spec.values.push_back(values->values.min(i));
                    spec.values.push_back(values->values.max(i));
                }
                return spec;
            }
            if (const auto* sequences = dynamic_cast<const Int::LDSB::ValueSequenceSymmetryObject*>(native.ref)) {
                const int size = sequences->values.size();
                const int ss = sequences->seq_size;
                if (size > 0 && (ss <= 0 || size % ss != 0))
                    throw ModelInvalidArgument(std::string(where) + ": value sequence size does not divide the values");
                spec.kind = SpecKind::ValueSequences;
                spec.sequence_size = ss;
                spec.values = Pool<int>(sequences->values.begin(), sequences->values.end());
                return spec;
            }
            throw ModelInvalidArgument(std::string(where) +
                                       ": native variable symmetry; use the model-handle overload");
        }

        std::uint64_t
        identity(const Model::IntExpr& x, const char* where) {
            return ModelDetail::IntIdentity::extract(x, where).id();
        }
        std::uint64_t
        identity(const Model::BoolExpr& x, const char* where) {
            return ModelDetail::BoolIdentity::extract(x, where).id();
        }
#ifdef GECODE_HAS_SET_VARS
        std::uint64_t
        identity(const Model::SetExpr& x, const char* where) {
            return ModelDetail::SetIdentity::extract(x, where).id();
        }
#endif

        /**
         * Return the symmetry of \a kind over the handle ids \a ids of
         * \a family, with sequence size \a ss for sequences.
         */
        ModelSymmetryHandle
        variable_spec(SpecKind kind, ModelVariableType family, Pool<std::uint64_t> ids, int ss, const char* where) {
            if (kind == SpecKind::VariableSequences && !ids.empty() &&
                (ss <= 0 || ids.size() % static_cast<std::size_t>(ss) != 0))
                throw ModelInvalidArgument(std::string(where) + ": sequence size does not divide the variables");
            return SymmetrySpec::handle({kind, family, ss, std::move(ids), {}});
        }

        /// Return the ids of the identities \a x.
        template <class Args>
        Pool<std::uint64_t>
        identities(const Args& x, const char* where) {
            Pool<std::uint64_t> ids;
            ids.reserve(static_cast<std::size_t>(x.size()));
            for (const auto& variable : x)
                ids.push_back(identity(variable, where));
            return ids;
        }

        /// Return the symmetry naming the domain of the identity \a x.
        ModelSymmetryHandle
        domain_spec(SpecKind kind, const Model::IntExpr& x, const char* where) {
            return SymmetrySpec::handle({kind, ModelVariableType::Integer, 0, {identity(x, where)}, {}});
        }

        /*
         * The matrix symmetries transcribe gecode/minimodel/ldsb.hpp element
         * for element, since the order fixes the LDSB search tree.
         */

        template <class Matrix>
        ModelSymmetryHandle
        rows_interchange_of(const Matrix& m, ModelVariableType family, const char* where) {
            Pool<std::uint64_t> ids;
            for (std::size_t r = 0; r < m.rows(); r++)
                for (std::size_t c = 0; c < m.columns(); c++)
                    ids.push_back(m(c, r).id());
            return variable_spec(SpecKind::VariableSequences, family, std::move(ids), static_cast<int>(m.columns()),
                                 where);
        }

        template <class Matrix>
        ModelSymmetryHandle
        columns_interchange_of(const Matrix& m, ModelVariableType family, const char* where) {
            Pool<std::uint64_t> ids;
            for (std::size_t c = 0; c < m.columns(); c++)
                for (std::size_t r = 0; r < m.rows(); r++)
                    ids.push_back(m(c, r).id());
            return variable_spec(SpecKind::VariableSequences, family, std::move(ids), static_cast<int>(m.rows()),
                                 where);
        }

        template <class Matrix>
        ModelSymmetryHandle
        rows_reflect_of(const Matrix& m, ModelVariableType family, const char* where) {
            const int nrows = static_cast<int>(m.rows());
            const int ncols = static_cast<int>(m.columns());
            const int length = (nrows / 2) * ncols;
            Pool<std::uint64_t> ids(2 * static_cast<std::size_t>(length));
            for (int i = 0; i < length; i++) {
                const int r1 = i / ncols;
                const int c1 = i % ncols;
                ids[i] = m(c1, r1).id();
                ids[length + i] = m(c1, nrows - r1 - 1).id();
            }
            return variable_spec(SpecKind::VariableSequences, family, std::move(ids), length, where);
        }

        template <class Matrix>
        ModelSymmetryHandle
        columns_reflect_of(const Matrix& m, ModelVariableType family, const char* where) {
            const int nrows = static_cast<int>(m.rows());
            const int ncols = static_cast<int>(m.columns());
            const int length = (ncols / 2) * nrows;
            Pool<std::uint64_t> ids(2 * static_cast<std::size_t>(length));
            for (int i = 0; i < length; i++) {
                // Native breaks i into coordinates by ncols here too.
                const int r1 = i / ncols;
                const int c1 = i % ncols;
                ids[i] = m(c1, r1).id();
                ids[length + i] = m(ncols - c1 - 1, r1).id();
            }
            return variable_spec(SpecKind::VariableSequences, family, std::move(ids), length, where);
        }

        template <class Matrix>
        ModelSymmetryHandle
        diagonal_reflect_of(const Matrix& m, ModelVariableType family, const char* where) {
            if (m.rows() != m.columns())
                throw Int::ArgumentSizeMismatch(where);
            const std::size_t n = m.rows();
            const std::size_t length = n == 0 ? 0 : n * (n - 1) / 2;
            Pool<std::uint64_t> ids(2 * length);
            std::size_t k = 0;
            for (std::size_t i = 0; i < n; i++)
                for (std::size_t j = i + 1; j < n; j++) {
                    ids[k] = m(j, i).id();
                    ids[length + k] = m(i, j).id();
                    k++;
                }
            return variable_spec(SpecKind::VariableSequences, family, std::move(ids), static_cast<int>(length), where);
        }

        /// A branch variable by local index and branch position.
        struct BranchSlot {
            std::uint32_t variable;
            std::uint32_t position;
        };

        /// Throw unless \a id is a variable handle of \a family in \a s.
        void
        validate_variable(const ModelDetail::Store& s, ModelVariableType family, std::uint64_t id, const char* where) {
            switch (family) {
            case ModelVariableType::Integer:
                validate_int(s, id, where);
                break;
            case ModelVariableType::Boolean:
                validate_bool(s, id, where);
                break;
#ifdef GECODE_HAS_SET_VARS
            case ModelVariableType::Set:
                validate_set(s, id, where);
                break;
#endif
            default:
                GECODE_NEVER;
            }
        }

        /**
         * Resolves symmetries against one branching of \a family over the
         * \a count branch slots \a slots, sorted by variable.
         */
        class SymmetryResolver {
            const ModelDetail::Store& _store;
            ModelVariableType _family;
            const BranchSlot* _slots;
            std::uint32_t _count;
            const char* _where;
            ModelDetail::BranchSymmetries _result;

            /**
             * Return the branch position of the handle \a id of \a family.
             * A variable that occurs repeatedly takes its last position, as
             * native LDSB maps each variable to its last index.
             */
            int
            position(ModelVariableType family, std::uint64_t id) const {
                if (family != _family)
                    throw Int::LDSBUnbranchedVariable(_where);
                validate_variable(_store, family, id, _where);
                const std::uint32_t variable = ModelDetail::handle_index(id);
                const BranchSlot* found =
                    std::upper_bound(_slots, _slots + _count, variable,
                                     [](std::uint32_t v, const BranchSlot& slot) { return v < slot.variable; });
                if (found == _slots || (found - 1)->variable != variable)
                    throw Int::LDSBUnbranchedVariable(_where);
                return static_cast<int>((found - 1)->position);
            }

            /// Start a symmetry of \a kind with sequence size \a ss over the
            /// next \a count entries, which the caller appends.
            void
            start(ModelDetail::BranchSymmetryKind kind, int ss, std::size_t count) {
                _result.symmetries.push_back({static_cast<std::uint32_t>(_result.entries.size()),
                                              static_cast<std::uint32_t>(count), static_cast<std::uint32_t>(ss), kind});
            }

        public:
            SymmetryResolver(const ModelDetail::Store& s, ModelVariableType family, const BranchSlot* slots,
                             std::uint32_t count, const char* where)
                : _store(s), _family(family), _slots(slots), _count(count), _where(where) {}

            /// Resolve and append \a spec; an empty symmetry maps nothing and is dropped.
            void
            add(const SymmetrySpec& spec) {
                using ModelDetail::BranchSymmetryKind;
                if (spec.empty())
                    return;
                switch (spec.kind) {
                case SpecKind::Variables:
                case SpecKind::VariableSequences: {
                    const bool sequences = spec.kind == SpecKind::VariableSequences;
                    start(sequences ? BranchSymmetryKind::VariableSequences : BranchSymmetryKind::Variables,
                          sequences ? spec.sequence_size : 0, spec.ids.size());
                    for (std::uint64_t id : spec.ids)
                        _result.entries.push_back(position(spec.family, id));
                    break;
                }
                case SpecKind::Values:
                case SpecKind::ValueSequences: {
                    const bool sequences = spec.kind == SpecKind::ValueSequences;
                    start(sequences ? BranchSymmetryKind::ValueSequences : BranchSymmetryKind::Values,
                          spec.sequence_size, spec.values.size());
                    for (int value : spec.values)
                        _result.entries.push_back(value);
                    break;
                }
                case SpecKind::DomainValues:
                case SpecKind::DomainReflection: {
                    validate_int(_store, spec.ids[0], _where);
                    const ModelDetail::IntDomain& domain = _store.int_domains[ModelDetail::handle_index(spec.ids[0])];
                    const SymmetryHandle native = spec.kind == SpecKind::DomainValues
                                                      ? value_symmetry(IntSet(domain.min, domain.max))
                                                      : values_reflect(domain.min, domain.max);
                    add(native_value_spec(native, _where));
                    break;
                }
                }
            }

            /// Return the resolved symmetries.
            std::shared_ptr<const ModelDetail::BranchSymmetries>
            result() {
                return std::make_shared<const ModelDetail::BranchSymmetries>(std::move(_result));
            }
        };

        std::uint32_t
        local_index(const Model::IntExpr& x) noexcept {
            return ModelDetail::handle_index(ModelDetail::IntIdentity::first_term(x).id);
        }
        std::uint32_t
        local_index(const Model::BoolExpr& x) noexcept {
            return ModelDetail::handle_index(x.id());
        }
#ifdef GECODE_HAS_SET_VARS
        std::uint32_t
        local_index(const Model::SetExpr& x) noexcept {
            return ModelDetail::handle_index(x.id());
        }
#endif

        /// Resolve \a symmetries against a branching of \a family over the validated identities \a variables.
        template <class Args>
        std::shared_ptr<const ModelDetail::BranchSymmetries>
        resolve(const ModelDetail::Store& s, ModelVariableType family, const Args& variables,
                const ModelSymmetries& symmetries, const char* where) {
            Region region;
            const auto count = static_cast<std::uint32_t>(variables.size());
            BranchSlot* slots = region.alloc<BranchSlot>(count);
            for (std::uint32_t i = 0; i < count; i++)
                slots[i] = {local_index(variables[static_cast<int>(i)]), i};
            std::stable_sort(slots, slots + count,
                             [](const BranchSlot& a, const BranchSlot& b) { return a.variable < b.variable; });
            SymmetryResolver resolver(s, family, slots, count, where);
            for (const ModelSymmetryHandle& handle : symmetries) {
                const SymmetrySpec* spec = SymmetrySpec::of(handle);
                if (spec == nullptr)
                    throw ModelInvalidArgument(std::string(where) + ": null symmetry");
                resolver.add(*spec);
            }
            return resolver.result();
        }
    } // namespace

    namespace ModelDetail::Posting {
        std::shared_ptr<const BranchSymmetries>
        resolve_branch_symmetries(const Store& s, const Model::IntExprArgs& variables,
                                  const ModelSymmetries& symmetries, const char* where) {
            return resolve(s, ModelVariableType::Integer, variables, symmetries, where);
        }
        std::shared_ptr<const BranchSymmetries>
        resolve_branch_symmetries(const Store& s, const Model::BoolExprArgs& variables,
                                  const ModelSymmetries& symmetries, const char* where) {
            return resolve(s, ModelVariableType::Boolean, variables, symmetries, where);
        }
#ifdef GECODE_HAS_SET_VARS
        std::shared_ptr<const BranchSymmetries>
        resolve_branch_symmetries(const Store& s, const Model::SetExprArgs& variables,
                                  const ModelSymmetries& symmetries, const char* where) {
            return resolve(s, ModelVariableType::Set, variables, symmetries, where);
        }
#endif
    } // namespace ModelDetail::Posting

    ModelSymmetryHandle::ModelSymmetryHandle(std::shared_ptr<const ModelDetail::SymmetrySpec> spec) noexcept
        : _spec(std::move(spec)) {}

    ModelSymmetryHandle::ModelSymmetryHandle(const SymmetryHandle& native)
        : _spec(std::make_shared<const SymmetrySpec>(native_value_spec(native, "ModelSymmetryHandle"))) {}

    ModelSymmetryHandle
    variable_symmetry(const Model::IntExprArgs& x) {
        const char* where = "variable_symmetry(Model,int)";
        return variable_spec(SpecKind::Variables, ModelVariableType::Integer, identities(x, where), 0, where);
    }

    ModelSymmetryHandle
    variable_symmetry(const Model::BoolExprArgs& x) {
        const char* where = "variable_symmetry(Model,bool)";
        return variable_spec(SpecKind::Variables, ModelVariableType::Boolean, identities(x, where), 0, where);
    }

    ModelSymmetryHandle
    variable_symmetry(const Model::IntExprArgs& x, const IntArgs& indices) {
        Model::IntExprArgs selected(indices.size());
        for (int i = 0; i < indices.size(); i++) {
            if (indices[i] < 0 || indices[i] >= x.size())
                throw ModelOutOfRange("variable_symmetry(Model,int): index out of range");
            selected[i] = x[indices[i]];
        }
        return variable_symmetry(selected);
    }

    ModelSymmetryHandle
    variable_sequence_symmetry(const Model::IntExprArgs& x, int ss) {
        const char* where = "variable_sequence_symmetry(Model,int)";
        return variable_spec(SpecKind::VariableSequences, ModelVariableType::Integer, identities(x, where), ss, where);
    }

    ModelSymmetryHandle
    variable_sequence_symmetry(const Model::BoolExprArgs& x, int ss) {
        const char* where = "variable_sequence_symmetry(Model,bool)";
        return variable_spec(SpecKind::VariableSequences, ModelVariableType::Boolean, identities(x, where), ss, where);
    }

    ModelSymmetryHandle
    // NOLINTNEXTLINE(performance-unnecessary-value-param): the Model API takes expressions by value
    value_symmetry(Model::IntExpr x) {
        return domain_spec(SpecKind::DomainValues, x, "value_symmetry(Model)");
    }

    ModelSymmetryHandle
    // NOLINTNEXTLINE(performance-unnecessary-value-param): the Model API takes expressions by value
    values_reflect(Model::IntExpr x) {
        return domain_spec(SpecKind::DomainReflection, x, "values_reflect(Model)");
    }

    ModelSymmetryHandle
    rows_interchange(const Model::IntRefMatrix& m) {
        return rows_interchange_of(m, ModelVariableType::Integer, "rows_interchange(Model)");
    }
    ModelSymmetryHandle
    rows_interchange(const Model::BoolRefMatrix& m) {
        return rows_interchange_of(m, ModelVariableType::Boolean, "rows_interchange(Model)");
    }
    ModelSymmetryHandle
    columns_interchange(const Model::IntRefMatrix& m) {
        return columns_interchange_of(m, ModelVariableType::Integer, "columns_interchange(Model)");
    }
    ModelSymmetryHandle
    columns_interchange(const Model::BoolRefMatrix& m) {
        return columns_interchange_of(m, ModelVariableType::Boolean, "columns_interchange(Model)");
    }
    ModelSymmetryHandle
    rows_reflect(const Model::IntRefMatrix& m) {
        return rows_reflect_of(m, ModelVariableType::Integer, "rows_reflect(Model)");
    }
    ModelSymmetryHandle
    rows_reflect(const Model::BoolRefMatrix& m) {
        return rows_reflect_of(m, ModelVariableType::Boolean, "rows_reflect(Model)");
    }
    ModelSymmetryHandle
    columns_reflect(const Model::IntRefMatrix& m) {
        return columns_reflect_of(m, ModelVariableType::Integer, "columns_reflect(Model)");
    }
    ModelSymmetryHandle
    columns_reflect(const Model::BoolRefMatrix& m) {
        return columns_reflect_of(m, ModelVariableType::Boolean, "columns_reflect(Model)");
    }
    ModelSymmetryHandle
    diagonal_reflect(const Model::IntRefMatrix& m) {
        return diagonal_reflect_of(m, ModelVariableType::Integer, "diagonal_reflect(Model)");
    }
    ModelSymmetryHandle
    diagonal_reflect(const Model::BoolRefMatrix& m) {
        return diagonal_reflect_of(m, ModelVariableType::Boolean, "diagonal_reflect(Model)");
    }

#ifdef GECODE_HAS_SET_VARS
    ModelSymmetryHandle
    variable_symmetry(const Model::SetExprArgs& x) {
        const char* where = "variable_symmetry(Model,set)";
        return variable_spec(SpecKind::Variables, ModelVariableType::Set, identities(x, where), 0, where);
    }

    ModelSymmetryHandle
    variable_sequence_symmetry(const Model::SetExprArgs& x, int ss) {
        const char* where = "variable_sequence_symmetry(Model,set)";
        return variable_spec(SpecKind::VariableSequences, ModelVariableType::Set, identities(x, where), ss, where);
    }

    ModelSymmetryHandle
    rows_interchange(const Model::SetRefMatrix& m) {
        return rows_interchange_of(m, ModelVariableType::Set, "rows_interchange(Model)");
    }
    ModelSymmetryHandle
    columns_interchange(const Model::SetRefMatrix& m) {
        return columns_interchange_of(m, ModelVariableType::Set, "columns_interchange(Model)");
    }
    ModelSymmetryHandle
    rows_reflect(const Model::SetRefMatrix& m) {
        return rows_reflect_of(m, ModelVariableType::Set, "rows_reflect(Model)");
    }
    ModelSymmetryHandle
    columns_reflect(const Model::SetRefMatrix& m) {
        return columns_reflect_of(m, ModelVariableType::Set, "columns_reflect(Model)");
    }
    ModelSymmetryHandle
    diagonal_reflect(const Model::SetRefMatrix& m) {
        return diagonal_reflect_of(m, ModelVariableType::Set, "diagonal_reflect(Model)");
    }
#endif

} // namespace Gecode

// STATISTICS: model-any
