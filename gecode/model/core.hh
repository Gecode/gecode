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
#ifndef GECODE_MODEL_CORE_HH
#define GECODE_MODEL_CORE_HH

#include <gecode/int.hh>
#ifdef GECODE_HAS_FLOAT_VARS
#include <gecode/float.hh>
#endif
#ifdef GECODE_HAS_SET_VARS
#include <gecode/set.hh>
#endif
#include <gecode/search.hh>

#include <cassert>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <limits>
#include <memory>
#include <new>
#include <iosfwd>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <type_traits>
#include <utility>
#include <vector>

#if !defined(GECODE_STATIC_LIBS) && (defined(__CYGWIN__) || defined(__MINGW32__) || defined(_MSC_VER))
#ifdef GECODE_BUILD_MODEL
#define GECODE_MODEL_EXPORT __declspec(dllexport)
#else
#define GECODE_MODEL_EXPORT __declspec(dllimport)
#endif
#else
#ifdef GECODE_GCC_HAS_CLASS_VISIBILITY
#define GECODE_MODEL_EXPORT __attribute__((visibility("default")))
#else
#define GECODE_MODEL_EXPORT
#endif
#endif

#include <gecode/model/exception.hpp>

namespace Gecode {

    namespace ModelDetail {
        /// The one internal access point to private Model state (access.hpp).
        struct Access;
        struct ConfiguredBranchPlan;
        struct Store;
        struct CompiledStore;
        struct RuntimeDescriptor;
        struct ObjectiveState;
        struct PassSettings;
        struct PassState;
        struct HandleMap;
        struct BoolExpressionNode;
        struct IntExpressionStorage;
#ifdef GECODE_HAS_SET_VARS
        struct SetExpressionNode;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        struct FloatExpressionStorage;
#endif
    } // namespace ModelDetail

    class CompiledModel;
    /**
     * \brief Opaque reference to one multidimensional packing conflict
     * selection
     *
     * Returned by bin_packing() and passed to assign().
     * \ingroup TaskModelModelBranch
     */
    class ModelBinPackingConflicts {
        friend struct ModelDetail::Access;
        std::uint32_t _origin, _record;
        ModelBinPackingConflicts(std::uint32_t origin, std::uint32_t record) noexcept
            : _origin(origin), _record(record) {}

    public:
        /// Construct an invalid reference
        ModelBinPackingConflicts() noexcept : _origin(0), _record(0) {}
        /// Test whether the reference names a conflict selection
        bool
        valid() const noexcept {
            return _origin != 0;
        }
    };
    /// Built-in compilation levels.
    /// \ingroup TaskModelModelCompile
    enum class ModelCompileLevel : unsigned char { Direct = 0, Basic = 1, Advanced = 2, Full = 3 };
    /**
     * \brief Options for compilation
     *
     * A level converts to the options it presets.
     * \ingroup TaskModelModelCompile
     */
    struct ModelCompileOptions {
        /// Options with the passes of \a level0
        ModelCompileOptions(ModelCompileLevel level0 = ModelCompileLevel::Basic) : level(level0) {}
        /// The preset level
        ModelCompileLevel level;
        /// Named built-in or registered local passes added to the preset.
        std::vector<std::string> enable_passes;
        /// Named built-in or registered local passes removed from the preset.
        std::vector<std::string> disable_passes;

    private:
        friend struct ModelDetail::Access;
        /// Registered local passes and built-in pass settings (see passes.hh),
        /// shared immutably between copies and absent on the ordinary path.
        std::shared_ptr<const ModelDetail::PassSettings> _passes;
    };

    /**
     * \brief Return the validated compile stages in execution order
     *
     * Selected stages may do no work when their record family is absent.
     * compile() returns the artifact after the last stage; native posting
     * occurs in root(). Model-dependent checks for disabled legalizations
     * occur during compile().
     * \ingroup TaskModelModelCompile
     */
    GECODE_MODEL_EXPORT std::vector<std::string> model_compile_pipeline(const ModelCompileOptions&);

    class ModelPassContext;
    class ModelPassOperation;
    template <class>
    class ModelPassRecords;
    class ModelSpace;
    class ModelPropagatorContext;
    class ModelBrancherContext;
    struct ModelOutputFormat;
    class ModelOutputContext;
    /**
     * \brief Output callback of output_callback()
     *
     * Runs on the caller's thread during CompiledModel::render() and
     * ModelSpace::render(). See output_callback() for concurrency, exception,
     * and lifetime rules.
     * \ingroup TaskModelModelOutput
     */
    using ModelOutputCallback = std::function<void(ModelOutputContext&)>;
    struct ModelDependencies;
    class ModelObjectiveReadContext;
    class ModelObjectivePruneContext;
    /**
     * \brief Pruning callback of custom_objective()
     *
     * Called from ModelSpace::constrain() with the candidate space to tighten
     * and the incumbent solution, possibly concurrently on search threads.
     * See custom_objective() for exception and lifetime rules.
     * \ingroup TaskModelModelRuntime
     */
    using ModelObjectivePruneCallback =
        std::function<void(ModelObjectivePruneContext&, const ModelObjectiveReadContext&)>;
    /**
     * \brief Comparison callback of custom_objective()
     *
     * Called from ModelSpace::compare() with the candidate and incumbent
     * spaces, possibly concurrently on search threads. See custom_objective()
     * for exception and lifetime rules.
     * \ingroup TaskModelModelRuntime
     */
    using ModelObjectiveCompareCallback =
        std::function<SpaceComparison(const ModelObjectiveReadContext&, const ModelObjectiveReadContext&)>;

    /// Compact aggregate report for one compilation.
    /// \ingroup TaskModelModelCompile
    struct ModelCompileReport {
        /// Integer variables in the recorded model
        std::uint32_t input_int_vars = 0;
        /// Boolean variables in the recorded model
        std::uint32_t input_bool_vars = 0;
        /// Operations in the recorded model
        std::uint32_t input_operations = 0;
        /// Integer variables after compilation
        std::uint32_t lowered_int_vars = 0;
        /// Boolean variables after compilation
        std::uint32_t lowered_bool_vars = 0;
        /// Operations after compilation
        std::uint32_t lowered_operations = 0;
        /// Variables merged into another variable
        std::uint32_t aliases = 0;
        /// Variables removed because no operation uses them
        std::uint32_t dead_variables = 0;
        /// Operations removed as duplicates of another operation
        std::uint32_t common_operations = 0;
    };

    /// The bounds of an integer variable.
    /// \ingroup TaskModelModelCompile
    struct ModelIntDomain {
        /// \name Bounds
        //@{
        /// Smallest and largest value
        int min, max;
        //@}
    };

    /// The bounds of a Boolean variable.
    /// \ingroup TaskModelModelCompile
    struct ModelBoolDomain {
        /// \name Bounds
        //@{
        /// Smallest and largest value, 0 or 1
        unsigned char min, max;
        //@}
    };

#ifdef GECODE_HAS_FLOAT_VARS
    /// The bounds of a float variable.
    /// \ingroup TaskModelModelCompile
    struct ModelFloatDomain {
        /// \name Bounds
        //@{
        /// Lower and upper bound
        FloatNum min, max;
        //@}
    };
#endif

    /// Variable families.
    /// \ingroup TaskModelModelCompile
    enum class ModelVariableType : unsigned char { Integer, Boolean, Set, Float };

    /**
     * The local index of a variable of the family of \a Var in a compiled
     * model, as compilation passes read it.
     * \ingroup TaskModelModelPasses
     */
    template <class Var>
    class ModelIndex {
        std::uint32_t _value = 0;

    public:
        /// Construct index 0
        constexpr ModelIndex() noexcept = default;
        /// Construct index \a value
        constexpr explicit ModelIndex(std::uint32_t value) noexcept : _value(value) {}
        /// Return the index
        constexpr std::uint32_t
        value() const noexcept {
            return _value;
        }
        /// Compare by index
        constexpr auto operator<=>(const ModelIndex&) const noexcept = default;
    };
    /// The local index of an integer variable.
    /// \ingroup TaskModelModelPasses
    using ModelIntIndex = ModelIndex<IntVar>;
    /// The local index of a Boolean variable.
    /// \ingroup TaskModelModelPasses
    using ModelBoolIndex = ModelIndex<BoolVar>;
    static_assert(sizeof(ModelIntIndex) == 4 && std::is_trivially_copyable_v<ModelIntIndex>);
#ifdef GECODE_HAS_SET_VARS
    /// The local index of a set variable.
    /// \ingroup TaskModelModelPasses
    using ModelSetIndex = ModelIndex<SetVar>;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    /// The local index of a float variable.
    /// \ingroup TaskModelModelPasses
    using ModelFloatIndex = ModelIndex<FloatVar>;
#endif

    /**
     * The local index of a variable of any family, for operands whose
     * family depends on the record kind.
     * \ingroup TaskModelModelPasses
     */
    class ModelVariableIndex {
        ModelVariableType _type = ModelVariableType::Integer;
        std::uint32_t _value = 0;
        /// Return the index of family \a type, or throw ModelInvalidArgument.
        std::uint32_t
        index(ModelVariableType type) const {
            if (type != _type)
                throw ModelInvalidArgument("ModelVariableIndex: variable of another family");
            return _value;
        }

    public:
        /// Construct integer index 0
        constexpr ModelVariableIndex() noexcept = default;
        /// Construct index \a value of family \a type
        constexpr ModelVariableIndex(ModelVariableType type, std::uint32_t value) noexcept
            : _type(type), _value(value) {}
        /// Return the family
        constexpr ModelVariableType
        type() const noexcept {
            return _type;
        }
        /// Return the integer index; throws ModelInvalidArgument for another family
        ModelIntIndex
        int_index() const {
            return ModelIntIndex(index(ModelVariableType::Integer));
        }
        /// Return the Boolean index; throws ModelInvalidArgument for another family
        ModelBoolIndex
        bool_index() const {
            return ModelBoolIndex(index(ModelVariableType::Boolean));
        }
#ifdef GECODE_HAS_SET_VARS
        /// Return the set index; throws ModelInvalidArgument for another family
        ModelSetIndex
        set_index() const {
            return ModelSetIndex(index(ModelVariableType::Set));
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        /// Return the float index; throws ModelInvalidArgument for another family
        ModelFloatIndex
        float_index() const {
            return ModelFloatIndex(index(ModelVariableType::Float));
        }
#endif
        /// Compare by family and index
        constexpr auto operator<=>(const ModelVariableIndex&) const noexcept = default;
    };

    /**
     * An operand that is a variable \a Index or a constant \a Constant.
     * \ingroup TaskModelModelPasses
     */
    template <class Index, class Constant>
    class ModelOperand {
        Index _variable{};
        Constant _constant{};
        bool _is_constant;

    public:
        /// Construct the variable operand \a variable
        constexpr explicit ModelOperand(Index variable) noexcept : _variable(variable), _is_constant(false) {}
        /// Construct the constant operand \a constant
        constexpr explicit ModelOperand(Constant constant) noexcept : _constant(constant), _is_constant(true) {}
        /// Test whether the operand is a constant
        constexpr bool
        is_constant() const noexcept {
            return _is_constant;
        }
        /// Return the constant; throws ModelInvalidArgument for a variable
        Constant
        constant() const {
            if (!_is_constant)
                throw ModelInvalidArgument("ModelOperand: the operand is a variable");
            return _constant;
        }
        /// Return the variable; throws ModelInvalidArgument for a constant
        Index
        variable() const {
            if (_is_constant)
                throw ModelInvalidArgument("ModelOperand: the operand is a constant");
            return _variable;
        }
        /// Compare kind and value
        constexpr bool operator==(const ModelOperand&) const noexcept = default;
    };
    /// An integer variable or an integer constant.
    /// \ingroup TaskModelModelPasses
    using ModelIntOperand = ModelOperand<ModelIntIndex, int>;
    /// A Boolean variable or a Boolean constant.
    /// \ingroup TaskModelModelPasses
    using ModelBoolOperand = ModelOperand<ModelBoolIndex, bool>;

    /**
     * Read-only view of borrowed variable indexes, yielding \a Index by
     * value. A view of ModelVariableIndex carries the family of its indexes.
     * \ingroup TaskModelModelPasses
     */
    template <class Index>
    class ModelIndexes {
        static constexpr bool tagged = std::same_as<Index, ModelVariableIndex>;
        std::span<const std::uint32_t> _values;
        ModelVariableType _type = ModelVariableType::Integer;
        /// Return the index \a value of family \a type.
        static constexpr Index
        make(ModelVariableType type, std::uint32_t value) noexcept {
            if constexpr (tagged)
                return Index(type, value);
            else
                return Index(value);
        }

    public:
        /// Forward iterator over the indexes of a view.
        class const_iterator {
            const std::uint32_t* _value = nullptr;
            ModelVariableType _type = ModelVariableType::Integer;

        public:
            /// Iterator concept
            using iterator_concept = std::forward_iterator_tag;
            /// Iterator category: elements are returned by value
            using iterator_category = std::input_iterator_tag;
            /// Value type
            using value_type = Index;
            /// Difference type
            using difference_type = std::ptrdiff_t;
            /// Reference type: elements are returned by value
            using reference = Index;
            /// No pointer type: elements are returned by value
            using pointer = void;
            /// Construct a singular iterator
            constexpr const_iterator() noexcept = default;
            /// Construct an iterator; use begin() and end() instead
            constexpr const_iterator(const std::uint32_t* value, ModelVariableType type) noexcept
                : _value(value), _type(type) {}
            /// Return the index at the current position
            constexpr Index
            operator*() const noexcept {
                return make(_type, *_value);
            }
            /// Move to the next index
            constexpr const_iterator&
            operator++() noexcept {
                ++_value;
                return *this;
            }
            /// Move to the next index and return the previous position
            constexpr const_iterator
            operator++(int) noexcept {
                const_iterator old = *this;
                ++_value;
                return old;
            }
            /// Test whether two iterators are at the same position
            constexpr bool operator==(const const_iterator&) const noexcept = default;
        };
        /// Construct an empty view
        constexpr ModelIndexes() noexcept = default;
        /// Construct a view of the indexes \a values
        constexpr explicit ModelIndexes(std::span<const std::uint32_t> values) noexcept
            requires(!tagged)
            : _values(values) {}
        /// Construct a view of the indexes \a values of family \a type
        constexpr ModelIndexes(ModelVariableType type, std::span<const std::uint32_t> values) noexcept
            requires tagged
            : _values(values), _type(type) {}
        /// Return the family of the indexes
        constexpr ModelVariableType
        type() const noexcept
            requires tagged
        {
            return _type;
        }
        /// Return the number of indexes
        constexpr std::size_t
        size() const noexcept {
            return _values.size();
        }
        /// Test whether there are no indexes
        constexpr bool
        empty() const noexcept {
            return _values.empty();
        }
        /// Return the index at \a i; throws ModelOutOfRange unless i < size()
        Index
        operator[](std::size_t i) const {
            if (i >= _values.size())
                throw ModelOutOfRange("ModelIndexes: index out of range");
            return make(_type, _values[i]);
        }
        /// Return an iterator to the first index
        constexpr const_iterator
        begin() const noexcept {
            return {_values.data(), _type};
        }
        /// Return an iterator past the last index
        constexpr const_iterator
        end() const noexcept {
            return {_values.data() + _values.size(), _type};
        }
    };
    /// A view of integer variable indexes.
    /// \ingroup TaskModelModelPasses
    using ModelIntIndexes = ModelIndexes<ModelIntIndex>;
    /// A view of Boolean variable indexes.
    /// \ingroup TaskModelModelPasses
    using ModelBoolIndexes = ModelIndexes<ModelBoolIndex>;
    static_assert(std::forward_iterator<ModelIntIndexes::const_iterator>);
#ifdef GECODE_HAS_SET_VARS
    /// A view of set variable indexes.
    /// \ingroup TaskModelModelPasses
    using ModelSetIndexes = ModelIndexes<ModelSetIndex>;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    /// A view of float variable indexes.
    /// \ingroup TaskModelModelPasses
    using ModelFloatIndexes = ModelIndexes<ModelFloatIndex>;
#endif

    /**
     * The index of a record of the family whose accessor is \a Record, as
     * ModelPassRecord::index gives it.
     * \ingroup TaskModelModelPasses
     */
    template <class Record>
    class ModelRecordIndex {
        std::size_t _value;

    public:
        /// Construct record index \a value
        constexpr explicit ModelRecordIndex(std::size_t value) noexcept : _value(value) {}
        /// Return the index
        constexpr std::size_t
        value() const noexcept {
            return _value;
        }
        /// Compare by index
        constexpr auto operator<=>(const ModelRecordIndex&) const noexcept = default;
    };

    /**
     * Read-only non-owning sequence of record accessors over canonical
     * compiled data.
     *
     * Elements are \a Record accessors returned by value. Each accessor refers
     * to the store's record, so inspection copies nothing, while the record
     * layout stays private to the library: the view steps through the records
     * by a stride that the library supplies. The view and its accessors borrow
     * from the pass callback that produced them and stay valid until it
     * returns.
     */
    template <class Record>
    class ModelRecordView {
        friend struct ModelDetail::Access;
        const unsigned char* _first;
        std::size_t _size;
        std::size_t _stride;
        ModelRecordView(const void* first, std::size_t size, std::size_t stride) noexcept
            : _first(static_cast<const unsigned char*>(first)), _size(size), _stride(stride) {}
        /// Return the accessor of the record at \a address.
        static Record
        record(const unsigned char* address) noexcept {
            return Record(address);
        }

    public:
        /// Input iterator over the accessors of a view.
        class const_iterator {
            const unsigned char* _address = nullptr;
            std::size_t _stride = 0;

        public:
            /// Iterator category
            using iterator_category = std::input_iterator_tag;
            /// Value type
            using value_type = Record;
            /// Difference type
            using difference_type = std::ptrdiff_t;
            /// Reference type: elements are returned by value
            using reference = Record;
            /// No pointer type: elements are returned by value
            using pointer = void;
            /// Construct a singular iterator
            const_iterator() = default;
            /// Construct an iterator; use begin() and end() instead
            const_iterator(const unsigned char* address, std::size_t stride) noexcept
                : _address(address), _stride(stride) {}
            /// Return the element at the current position
            Record
            operator*() const noexcept {
                return record(_address);
            }
            /// Move to the next element
            const_iterator&
            operator++() noexcept {
                _address += _stride;
                return *this;
            }
            /// Move to the next element and return the previous position
            const_iterator
            operator++(int) noexcept {
                const_iterator old = *this;
                ++*this;
                return old;
            }
            /// Test whether two iterators are at the same position
            bool
            operator==(const const_iterator& other) const noexcept {
                return _address == other._address;
            }
        };
        /// Construct an empty range
        ModelRecordView() noexcept : _first(nullptr), _size(0), _stride(0) {}
        /// Return the number of elements
        std::size_t
        size() const noexcept {
            return _size;
        }
        /// Test whether there are no elements
        bool
        empty() const noexcept {
            return _size == 0;
        }
        /**
         * Return the element at position \a i.
         *
         * Throws ModelOutOfRange if \a i is not below size().
         */
        Record
        operator[](std::size_t i) const {
            if (i >= _size)
                throw ModelOutOfRange("ModelRecordView: index out of range");
            return record(_first + i * _stride);
        }
        /// Return an iterator to the first element
        const_iterator
        begin() const noexcept {
            return {_first, _stride};
        }
        /// Return an iterator past the last element
        const_iterator
        end() const noexcept {
            return {_size ? _first + _size * _stride : _first, _stride};
        }
    };

    namespace ModelDetail {
        /// Expression type that an array of \a Handle converts to, if any.
        template <class Handle>
        struct HandleExpression {};

        /// Proxy that a handle iterator's operator->() returns.
        template <class Handle>
        class HandleProxy {
            Handle _value;

        public:
            /// Wrap \a value
            HandleProxy(Handle value) noexcept : _value(value) {}
            /// Access the wrapped handle
            const Handle*
            operator->() const noexcept {
                return &_value;
            }
        };

        /**
         * \brief Consecutive model handles of type \a Handle
         *
         * A lightweight value naming handles issued together, for example by
         * Model::int_vars(). Model::IntRefArray, Model::BoolAuxArray and the
         * other array names are aliases of this template.
         * \ingroup TaskModelModelCore
         */
        template <class Handle>
        class GECODE_MODEL_EXPORT HandleArray {
            friend struct Access;
            std::uint32_t _origin, _first, _size;
            HandleArray(std::uint32_t origin, std::uint32_t first, std::uint32_t size) noexcept
                : _origin(origin), _first(first), _size(size) {}
            /// Return the handle at local index \a index of model \a origin
            static Handle make(std::uint32_t origin, std::uint32_t index) noexcept;

        public:
            /// Iterator over the elements, in order
            class const_iterator {
                std::uint32_t _origin, _index;

            public:
                /// Difference type
                using difference_type = std::ptrdiff_t;
                /// Value type
                using value_type = Handle;
                /// Proxy that operator->() returns
                using pointer = HandleProxy<Handle>;
                /// Reference type: elements are returned by value
                using reference = Handle;
                /// Iterator category
                using iterator_category = std::input_iterator_tag;
                /// Iterator concept
                using iterator_concept = std::forward_iterator_tag;
                /// Construct an iterator; use begin() and end() instead
                const_iterator(std::uint32_t origin = 0, std::uint32_t index = 0) noexcept
                    : _origin(origin), _index(index) {}
                /// Return the element at the current position
                Handle
                operator*() const noexcept {
                    return make(_origin, _index);
                }
                /// Return a proxy for the element at the current position
                pointer
                operator->() const noexcept {
                    return {**this};
                }
                /// Move to the next element
                const_iterator&
                operator++() noexcept {
                    ++_index;
                    return *this;
                }
                /// Move to the next element and return the previous position
                const_iterator
                operator++(int) noexcept {
                    const_iterator previous(*this);
                    ++*this;
                    return previous;
                }
                /// Test whether two iterators are at the same position
                bool
                operator==(const const_iterator& i) const noexcept {
                    return _origin == i._origin && _index == i._index;
                }
            };
            /// Construct an empty array
            HandleArray() noexcept : _origin(0), _first(0), _size(0) {}
            /// Return the number of elements
            std::size_t
            size() const noexcept {
                return _size;
            }
            /// Test whether there are no elements
            bool
            empty() const noexcept {
                return _size == 0;
            }
            /// Return the element at \a i; throws ModelOutOfRange unless i < size()
            Handle operator[](std::size_t i) const;
            /// Return an iterator to the first element
            const_iterator
            begin() const noexcept {
                return {_origin, _first};
            }
            /// Return an iterator past the last element
            const_iterator
            end() const noexcept {
                return {_origin, _first + _size};
            }
            /// Return owned results of project(handle, size_t index), in order
            template <class Project>
            auto
            // NOLINTNEXTLINE(cppcoreguidelines-missing-std-forward): called once per element, never moved from
            map_indexed(Project&& project) const {
                std::vector<std::decay_t<std::invoke_result_t<Project&, Handle, std::size_t>>> result;
                result.reserve(_size);
                for (std::uint32_t i = 0; i < _size; i++)
                    result.emplace_back(std::invoke(project, make(_origin, _first + i), std::size_t{i}));
                return result;
            }
            /// Return the elements as expressions
            template <class Expr>
                requires std::same_as<Expr, typename HandleExpression<Handle>::type>
            operator std::vector<Expr>() const {
                return std::vector<Expr>(begin(), end());
            }
        };

        /**
         * \brief Checked row-major view over model handles of type \a Handle
         *
         * Rows are \a stride handles apart, so rows, columns and slices are
         * views of the same handles. Model::IntRefMatrix, Model::BoolAuxMatrix
         * and the other matrix names are aliases of this template.
         * \ingroup TaskModelModelCore
         */
        template <class Handle>
        class GECODE_MODEL_EXPORT HandleMatrix {
            friend struct Access;
            std::uint32_t _origin, _first, _stride, _columns, _rows;
            HandleMatrix(std::uint32_t origin, std::uint32_t first, std::uint32_t stride, std::uint32_t columns,
                         std::uint32_t rows) noexcept
                : _origin(origin), _first(first), _stride(stride), _columns(columns), _rows(rows) {}
            /// Return the handle at local index \a index of model \a origin
            static Handle make(std::uint32_t origin, std::uint32_t index) noexcept;
            /// Return the element at row-major position \a index, unchecked
            Handle
            at(std::uint32_t index) const noexcept {
                return make(_origin, _first + (index / _columns) * _stride + index % _columns);
            }

        public:
            /// Iterator over the elements in row-major order
            class const_iterator {
                HandleMatrix _matrix;
                std::uint32_t _index;

            public:
                /// Difference type
                using difference_type = std::ptrdiff_t;
                /// Value type
                using value_type = Handle;
                /// Proxy that operator->() returns
                using pointer = HandleProxy<Handle>;
                /// Reference type: elements are returned by value
                using reference = Handle;
                /// Iterator category
                using iterator_category = std::input_iterator_tag;
                /// Iterator concept
                using iterator_concept = std::forward_iterator_tag;
                /// Construct an iterator; use begin() and end() instead
                const_iterator(const HandleMatrix* matrix = nullptr, std::uint32_t index = 0) noexcept
                    : _matrix(matrix ? *matrix : HandleMatrix()), _index(index) {}
                /// Return the element at the current position
                Handle
                operator*() const noexcept {
                    return _matrix.at(_index);
                }
                /// Return a proxy for the element at the current position
                pointer
                operator->() const noexcept {
                    return {**this};
                }
                /// Move to the next element
                const_iterator&
                operator++() noexcept {
                    ++_index;
                    return *this;
                }
                /// Move to the next element and return the previous position
                const_iterator
                operator++(int) noexcept {
                    const_iterator previous(*this);
                    ++*this;
                    return previous;
                }
                /// Test whether two iterators are at the same position
                bool
                operator==(const const_iterator& i) const noexcept {
                    const HandleMatrix& a = _matrix;
                    const HandleMatrix& b = i._matrix;
                    return a._origin == b._origin && a._first == b._first && a._stride == b._stride &&
                           a._columns == b._columns && a._rows == b._rows && _index == i._index;
                }
            };
            /// Construct an empty matrix
            HandleMatrix() noexcept : _origin(0), _first(0), _stride(0), _columns(0), _rows(0) {}
            /// Return the number of columns
            std::size_t
            columns() const noexcept {
                return _columns;
            }
            /// Return the number of rows
            std::size_t
            rows() const noexcept {
                return _rows;
            }
            /// Return the number of elements
            std::size_t
            size() const noexcept {
                return static_cast<std::size_t>(_columns) * _rows;
            }
            /// Test whether there are no elements
            bool
            empty() const noexcept {
                return size() == 0;
            }
            /**
             * \brief Element access
             *
             * The accessors throw ModelOutOfRange for a position outside the
             * matrix. slice() takes half-open column and row ranges.
             */
            //@{
            /// Return the element at \a column and \a row
            Handle operator()(std::size_t column, std::size_t row) const;
            /// Return the element at row-major position \a index
            Handle operator[](std::size_t index) const;
            /// Return row \a row as a one-row matrix
            HandleMatrix row(std::size_t row) const;
            /// Return column \a column as a one-column matrix
            HandleMatrix column(std::size_t column) const;
            /// Return the columns [column_begin, column_end) of the rows [row_begin, row_end)
            HandleMatrix slice(std::size_t column_begin, std::size_t column_end, std::size_t row_begin,
                               std::size_t row_end) const;
            //@}
            /// Return an iterator to the first element
            const_iterator
            begin() const noexcept {
                return {this, 0};
            }
            /// Return an iterator past the last element
            const_iterator
            end() const noexcept {
                return {this, static_cast<std::uint32_t>(size())};
            }
        };
    } // namespace ModelDetail

    /**
     * \brief A symbolic model recorded independently of a Space
     *
     * Ref handles name retained variables, whose values solutions can read.
     * Aux handles name auxiliary variables that compilation may remove
     * unless keep() retains them.
     * \ingroup TaskModelModelCore
     */
    class GECODE_MODEL_EXPORT Model {
        friend struct ModelDetail::Access;

    public:
        class Reify;
        class IntRef;
        class IntAux;
        class BoolRef;
        class BoolAux;
        /// Consecutive integer references
        using IntRefArray = ModelDetail::HandleArray<IntRef>;
        /// Consecutive auxiliary integer handles
        using IntAuxArray = ModelDetail::HandleArray<IntAux>;
        /// Row-major view over integer references
        using IntRefMatrix = ModelDetail::HandleMatrix<IntRef>;
        /// Row-major view over auxiliary integer handles
        using IntAuxMatrix = ModelDetail::HandleMatrix<IntAux>;
        /// Consecutive Boolean references
        using BoolRefArray = ModelDetail::HandleArray<BoolRef>;
        /// Consecutive auxiliary Boolean handles
        using BoolAuxArray = ModelDetail::HandleArray<BoolAux>;
        /// Row-major view over Boolean references
        using BoolRefMatrix = ModelDetail::HandleMatrix<BoolRef>;
        /// Row-major view over auxiliary Boolean handles
        using BoolAuxMatrix = ModelDetail::HandleMatrix<BoolAux>;
#ifdef GECODE_HAS_FLOAT_VARS
        class FloatRef;
        class FloatAux;
        /// Consecutive float references
        using FloatRefArray = ModelDetail::HandleArray<FloatRef>;
        /// Consecutive auxiliary float handles
        using FloatAuxArray = ModelDetail::HandleArray<FloatAux>;
        /// Row-major view over float references
        using FloatRefMatrix = ModelDetail::HandleMatrix<FloatRef>;
        /// Row-major view over auxiliary float handles
        using FloatAuxMatrix = ModelDetail::HandleMatrix<FloatAux>;
        class FloatExpr;
        /// Float handle with solution readback.
        class FloatRef {
            friend struct ModelDetail::Access;
            std::uint64_t _id;
            explicit FloatRef(std::uint64_t id) noexcept : _id(id) {}

        public:
            /// Construct an invalid handle
            FloatRef() noexcept : _id(0) {}
            /// Test whether the handle refers to a variable
            bool
            valid() const noexcept {
                return _id != 0;
            }
            /// Return the identity of the variable, or 0 if invalid
            std::uint64_t
            id() const noexcept {
                return _id;
            }
        };
        /** Float handle without solution readback until explicitly kept. */
        class FloatAux {
            friend struct ModelDetail::Access;
            std::uint64_t _id;
            explicit FloatAux(std::uint64_t id) noexcept : _id(id) {}

        public:
            /// Construct an invalid handle
            FloatAux() noexcept : _id(0) {}
            /// Test whether the handle refers to a variable
            bool
            valid() const noexcept {
                return _id != 0;
            }
            /// Return the identity of the variable, or 0 if invalid
            std::uint64_t
            id() const noexcept {
                return _id;
            }
        };
        /** Copyable float expression with a two-term affine fast path. */
        class [[nodiscard]] FloatExpr {
            friend struct ModelDetail::Access;
            /// One term of an inline expression
            struct Term {
                /// The variable identity, 0 for an unused slot
                std::uint64_t id = 0;
                /// The coefficient
                FloatVal coefficient;
            };
            Term _terms[2];
            std::shared_ptr<ModelDetail::FloatExpressionStorage> _spill;
            FloatVal _constant;
            std::uint32_t _size;
            bool _valid;
            GECODE_MODEL_EXPORT explicit FloatExpr(std::uint64_t) noexcept;
            GECODE_MODEL_EXPORT const Term& term(std::size_t) const noexcept;
            GECODE_MODEL_EXPORT void append(const Term&);
            GECODE_MODEL_EXPORT void detach();
            GECODE_MODEL_EXPORT bool compound() const noexcept;

        public:
            /// Construct the constant zero
            GECODE_MODEL_EXPORT FloatExpr() noexcept;
            /// The variable \a value
            GECODE_MODEL_EXPORT FloatExpr(FloatRef value) noexcept;
            /// The variable \a value
            GECODE_MODEL_EXPORT FloatExpr(FloatAux value) noexcept;
            /// The constant \a value
            GECODE_MODEL_EXPORT FloatExpr(const FloatVal& value) noexcept;
            /// Return the identity of a single variable, or 0 otherwise
            GECODE_MODEL_EXPORT std::uint64_t id() const noexcept;
        };
        /// A pending float relation, posted by rel() or reified as a BoolExpr.
        class [[nodiscard]] FloatRelation {
            friend struct ModelDetail::Access;
            FloatExpr _left, _right;
            FloatRelType _relation;

        public:
            /// The relation \a left \a relation \a right
            FloatRelation(FloatExpr left, FloatRelType relation, FloatExpr right)
                : _left(std::move(left)), _right(std::move(right)), _relation(relation) {}
        };
#endif
#ifdef GECODE_HAS_SET_VARS
        class SetRef;
        class SetAux;
        /// Consecutive set references
        using SetRefArray = ModelDetail::HandleArray<SetRef>;
        /// Consecutive auxiliary set handles
        using SetAuxArray = ModelDetail::HandleArray<SetAux>;
        /// Row-major view over set references
        using SetRefMatrix = ModelDetail::HandleMatrix<SetRef>;
        /// Row-major view over auxiliary set handles
        using SetAuxMatrix = ModelDetail::HandleMatrix<SetAux>;
        class SetExpr;
        class SetRelation;
        class SetComparison;
#endif
        class IntExpr;
        class BoolExpr;
        class IntRelation;
        class IntExprArgs;
        class BoolExprArgs;
        class IntRefArgs;
        class BoolRefArgs;
#ifdef GECODE_HAS_SET_VARS
        class SetExprArgs;
        class SetRefArgs;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        class FloatExprArgs;
        class FloatRefArgs;
#endif

        /** Origin-aware symbolic integer handle. */
        class IntRef {
            friend struct ModelDetail::Access;

        private:
            std::uint64_t _id;
            explicit IntRef(std::uint64_t id) noexcept : _id(id) {}

        public:
            /// Construct an invalid handle
            IntRef() noexcept : _id(0) {}
            /// Test whether the handle refers to a variable
            bool
            valid() const noexcept {
                return _id != 0;
            }
            /// Return the identity of the variable, or 0 if invalid
            std::uint64_t
            id() const noexcept {
                return _id;
            }
        };

        /** Integer handle without solution readback until explicitly kept. */
        class IntAux {
            friend struct ModelDetail::Access;
            std::uint64_t _id;
            explicit IntAux(std::uint64_t id) noexcept : _id(id) {}

        public:
            /// Construct an invalid handle
            IntAux() noexcept : _id(0) {}
            /// Test whether the handle refers to a variable
            bool
            valid() const noexcept {
                return _id != 0;
            }
            /// Return the identity of the variable, or 0 if invalid
            std::uint64_t
            id() const noexcept {
                return _id;
            }
        };

        /**
         * \brief Handle of an open integer list
         *
         * Created by open_int_list(). Each root builds a native
         * OpenIntVarList for it, returned by ModelSpace::var().
         */
        class OpenIntRefList {
            friend struct ModelDetail::Access;
            std::uint32_t _origin, _record;
            IntRef _length;
            OpenIntRefList(std::uint32_t origin, std::uint32_t record, IntRef length) noexcept
                : _origin(origin), _record(record), _length(length) {}

        public:
            /// Construct an invalid handle
            OpenIntRefList() noexcept : _origin(0), _record(0) {}
            /// Test whether the handle refers to a list
            bool
            valid() const noexcept {
                return _origin != 0;
            }
            /// Return the length variable of the list
            IntRef
            length() const noexcept {
                return _length;
            }
        };

        /**
         * \brief Handle of an open Boolean list
         *
         * Created by open_bool_list(). Each root builds a native
         * OpenBoolVarList for it, returned by ModelSpace::var().
         */
        class OpenBoolRefList {
            friend struct ModelDetail::Access;
            std::uint32_t _origin, _record;
            IntRef _length;
            OpenBoolRefList(std::uint32_t origin, std::uint32_t record, IntRef length) noexcept
                : _origin(origin), _record(record), _length(length) {}

        public:
            /// Construct an invalid handle
            OpenBoolRefList() noexcept : _origin(0), _record(0) {}
            /// Test whether the handle refers to a list
            bool
            valid() const noexcept {
                return _origin != 0;
            }
            /// Return the length variable of the list
            IntRef
            length() const noexcept {
                return _length;
            }
        };

        /** Origin-aware symbolic Boolean handle. */
        class BoolRef {
            friend struct ModelDetail::Access;

        private:
            std::uint64_t _id;
            explicit BoolRef(std::uint64_t id) noexcept : _id(id) {}

        public:
            /// Construct an invalid handle
            BoolRef() noexcept : _id(0) {}
            /// Test whether the handle refers to a variable
            bool
            valid() const noexcept {
                return _id != 0;
            }
            /// Return the identity of the variable, or 0 if invalid
            std::uint64_t
            id() const noexcept {
                return _id;
            }
        };

        /** Boolean handle without solution readback until explicitly kept. */
        class BoolAux {
            friend struct ModelDetail::Access;
            std::uint64_t _id;
            explicit BoolAux(std::uint64_t id) noexcept : _id(id) {}

        public:
            /// Construct an invalid handle
            BoolAux() noexcept : _id(0) {}
            /// Test whether the handle refers to a variable
            bool
            valid() const noexcept {
                return _id != 0;
            }
            /// Return the identity of the variable, or 0 if invalid
            std::uint64_t
            id() const noexcept {
                return _id;
            }
        };

#ifdef GECODE_HAS_SET_VARS
        /// Set handle with solution readback.
        class SetRef {
            friend struct ModelDetail::Access;
            std::uint64_t _id;
            explicit SetRef(std::uint64_t id) noexcept : _id(id) {}

        public:
            /// Construct an invalid handle
            SetRef() noexcept : _id(0) {}
            /// Test whether the handle refers to a variable
            bool
            valid() const noexcept {
                return _id != 0;
            }
            /// Return the identity of the variable, or 0 if invalid
            std::uint64_t
            id() const noexcept {
                return _id;
            }
        };
        /** Set handle without solution readback until explicitly kept. */
        class SetAux {
            friend struct ModelDetail::Access;
            std::uint64_t _id;
            explicit SetAux(std::uint64_t id) noexcept : _id(id) {}

        public:
            /// Construct an invalid handle
            SetAux() noexcept : _id(0) {}
            /// Test whether the handle refers to a variable
            bool
            valid() const noexcept {
                return _id != 0;
            }
            /// Return the identity of the variable, or 0 if invalid
            std::uint64_t
            id() const noexcept {
                return _id;
            }
        };
        /** Copyable set identity or immutable set expression. */
        class [[nodiscard]] SetExpr {
            friend struct ModelDetail::Access;
            std::uint64_t _id;
            std::shared_ptr<const ModelDetail::SetExpressionNode> _node;
            GECODE_MODEL_EXPORT explicit SetExpr(std::shared_ptr<const ModelDetail::SetExpressionNode>);

        public:
            /// Construct an invalid expression
            SetExpr() noexcept : _id(0) {}
            /// The variable \a x
            SetExpr(SetRef x) noexcept : _id(x.id()) {}
            /// The variable \a x
            SetExpr(SetAux x) noexcept : _id(x.id()) {}
            /// The constant set
            GECODE_MODEL_EXPORT SetExpr(const IntSet&);
            /// Return the identity of a single variable, or 0 otherwise
            std::uint64_t
            id() const noexcept {
                return _id;
            }
        };
        /// A pending set relation, posted by rel() or reified as a BoolExpr.
        class [[nodiscard]] SetRelation {
            friend struct ModelDetail::Access;
            SetExpr _left, _right;
            SetRelType _relation;

        public:
            /// The relation \a left \a relation \a right
            SetRelation(SetExpr left, SetRelType relation, SetExpr right)
                : _left(std::move(left)), _right(std::move(right)), _relation(relation) {}
        };
        /// The result of a set comparison operator, usable as either form.
        class [[nodiscard]] SetComparison {
            friend struct ModelDetail::Access;
            SetRelation _relation;
            SetExpr _right;

        public:
            /// The comparison \a left \a relation \a right
            SetComparison(SetExpr left, SetRelType relation, SetExpr right)
                : _relation(std::move(left), relation, right), _right(std::move(right)) {}
            /// Return the comparison as a relation
            operator SetRelation() const {
                return _relation;
            }
            /// Return the comparison as a reifiable Boolean expression
            GECODE_MODEL_EXPORT operator BoolExpr() const;
        };
#endif

        /** Copyable Boolean identity or immutable compound expression. */
        class [[nodiscard]] BoolExpr {
            friend struct ModelDetail::Access;
            std::uint64_t _id;
            std::shared_ptr<const ModelDetail::BoolExpressionNode> _node;
            GECODE_MODEL_EXPORT explicit BoolExpr(std::shared_ptr<const ModelDetail::BoolExpressionNode>);

        public:
            /// Construct an invalid expression
            BoolExpr() noexcept : _id(0) {}
            /// The variable \a x
            BoolExpr(BoolRef x) noexcept : _id(x.id()) {}
            /// The variable \a x
            BoolExpr(BoolAux x) noexcept : _id(x.id()) {}
            /// The truth value of an integer relation
            GECODE_MODEL_EXPORT BoolExpr(const IntRelation&);
#ifdef GECODE_HAS_FLOAT_VARS
            /// The truth value of a float relation
            GECODE_MODEL_EXPORT BoolExpr(const FloatRelation&);
#endif
#ifdef GECODE_HAS_SET_VARS
            /// The truth value of a set relation
            GECODE_MODEL_EXPORT BoolExpr(const SetRelation&);
#endif
            /// Return the identity of a single variable, or 0 otherwise
            std::uint64_t
            id() const noexcept {
                return _id;
            }
        };

        /** Copyable integer expression with a two-term affine fast path. */
        class [[nodiscard]] IntExpr {
            friend struct ModelDetail::Access;

        public:
            /// Number of terms stored without heap allocation
            static constexpr unsigned int inline_terms = 2;

        private:
            /// One term of an inline expression
            struct Term {
                /// The variable identity, 0 for an unused slot
                std::uint64_t id = 0;
                /// The coefficient
                std::int64_t coefficient = 0;
                /// Whether the variable is Boolean
                bool boolean = false;
            };
            Term _terms[inline_terms];
            std::shared_ptr<ModelDetail::IntExpressionStorage> _spill;
            std::int64_t _constant;
            std::uint32_t _size;
            std::uint32_t _valid : 1;
            /**
             * The largest product of path multipliers and leaf value (at
             * least 1) over the leaves, saturated at Int::Limits::max + 1.
             * MiniModel's fill rejects the expression exactly when this
             * exceeds the limit. It shares a word with _valid.
             */
            std::uint32_t _magnitude : 31;
            GECODE_MODEL_EXPORT const Term& term(std::size_t i) const noexcept;
            GECODE_MODEL_EXPORT void append(const Term& value);
            GECODE_MODEL_EXPORT void detach();
            GECODE_MODEL_EXPORT bool compound() const noexcept;
            /// Return the magnitude of the constant \a n.
            static constexpr std::uint32_t
            constant_magnitude(int n) noexcept {
                if (n == 0)
                    return 1;
                if (n == std::numeric_limits<int>::min())
                    return static_cast<std::uint32_t>(std::numeric_limits<int>::max());
                return static_cast<std::uint32_t>(n < 0 ? -n : n);
            }

        public:
            /// The constant \a n
            IntExpr(int n = 0) noexcept : _constant(n), _size(0), _valid(true), _magnitude(constant_magnitude(n)) {}
            /// The variable \a x
            IntExpr(IntRef x) noexcept : _constant(0), _size(1), _valid(true), _magnitude(1) {
                _terms[0] = {x.id(), 1, false};
            }
            /// The variable \a x
            IntExpr(IntAux x) noexcept : _constant(0), _size(1), _valid(true), _magnitude(1) {
                _terms[0] = {x.id(), 1, false};
            }
            /// Return the constant sum of \a values
            GECODE_MODEL_EXPORT static IntExpr sum(const IntArgs& values);
        };

        /** A pending affine relation consumed by rel(Model&, ...). */
        class [[nodiscard]] IntRelation {
            friend struct ModelDetail::Access;
            IntExpr _left, _right;
            IntRelType _relation;
            bool _scalar;
            IntRelation(IntExpr left, IntRelType relation, IntExpr right)
                : _left(std::move(left)), _right(std::move(right)), _relation(relation), _scalar(false) {}
            IntRelation(IntRef left, IntRelType relation, IntRef right)
                : _left(left), _right(right), _relation(relation), _scalar(left.id() != right.id()) {}
        };

        /**
         * \brief Optional integer: an IntRef/IntAux value that only counts when
         * the BoolRef/BoolAux presence is true
         *
         * Operations accept identities only; materialize a compound value or
         * presence with expr(model, expression) first.
         */
        struct OptionalIntExpr {
            /// The value
            IntExpr value;
            /// Whether the value is present
            BoolExpr present;
        };
        /// Optional Boolean: a BoolRef/BoolAux value with a Boolean presence
        struct OptionalBoolExpr {
            /// The value
            BoolExpr value;
            /// Whether the value is present
            BoolExpr present;
        };
        class OptionalIntExprArgs;
        class OptionalBoolExprArgs;
#ifdef GECODE_HAS_SET_VARS
        /// Optional set: a SetRef/SetAux value with a Boolean presence
        struct OptionalSetExpr {
            /// The value
            SetExpr value;
            /// Whether the value is present
            BoolExpr present;
        };
        class OptionalSetExprArgs;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        /// Optional float: a FloatRef/FloatAux value with a Boolean presence
        struct OptionalFloatExpr {
            /// The value
            FloatExpr value;
            /// Whether the value is present
            BoolExpr present;
        };
        /// Optional float constant that only counts when \a present is true
        struct OptionalFloatVal {
            /// The value
            FloatVal value;
            /// Whether the value is present
            bool present;
        };
        class OptionalFloatExprArgs;
        class OptionalFloatValArgs;
#endif

    private:
        std::unique_ptr<ModelDetail::Store> _store;
        /// Adopt \a store, keeping its identity; used by internal builders.
        explicit Model(std::unique_ptr<ModelDetail::Store> store) noexcept;
        IntRefArray int_vars_impl(std::size_t, int, int, bool, const char*);
        IntRefArray int_vars_impl(std::size_t, const IntSet&, bool, const char*);
        BoolRefArray bool_vars_impl(std::size_t, int, int, bool, const char*);
#ifdef GECODE_HAS_FLOAT_VARS
        FloatRefArray float_vars_impl(std::size_t, FloatNum, FloatNum, bool, const char*);
#endif
#ifdef GECODE_HAS_SET_VARS
        SetRefArray set_vars_impl(std::size_t, const IntSet&, const IntSet&, unsigned int, unsigned int, bool,
                                  const char*);
#endif
    public:
        /**
         * \brief Create an empty model
         *
         * Throws ModelLimitExceeded if the model identities are exhausted.
         */
        Model();
        /**
         * \brief Copy \a model
         *
         * Throws ModelInvalidState if \a model was consumed.
         */
        Model(const Model& model);
        /// Assign a copy of \a model
        Model& operator=(const Model& model);
        /// Move \a model, leaving it consumed
        Model(Model&& model) noexcept;
        /// Move \a model, leaving it consumed unless it is this model
        Model& operator=(Model&& model) noexcept;
        /// Destructor
        ~Model();

        /// \name Integer variables
        //@{
        /**
         * \brief Create integer variables with domain \a min to \a max
         *
         * int_var() and int_aux() create one variable; int_vars() and
         * int_auxs() create \a n consecutive variables.
         *
         * Throws Int::OutOfLimits if \a min or \a max exceeds the integer
         * limits, and Int::VariableEmptyDomain if \a min > \a max.
         */
        [[nodiscard]] IntRef int_var(int min, int max);
        [[nodiscard]] IntRefArray int_vars(std::size_t n, int min, int max);
        [[nodiscard]] IntAux int_aux(int min, int max);
        [[nodiscard]] IntAuxArray int_auxs(std::size_t n, int min, int max);
        //@}
        /// \name Integer variables with a set domain
        //@{
        /**
         * \brief Create integer variables whose domain is exactly \a domain
         *
         * Throws Int::OutOfLimits if \a domain exceeds the integer limits,
         * and Int::VariableEmptyDomain if \a domain is empty.
         */
        [[nodiscard]] IntRef int_var(const IntSet& domain);
        [[nodiscard]] IntRefArray int_vars(std::size_t n, const IntSet& domain);
        [[nodiscard]] IntAux int_aux(const IntSet& domain);
        [[nodiscard]] IntAuxArray int_auxs(std::size_t n, const IntSet& domain);
        //@}
        /// \name Open integer lists
        //@{
        /**
         * \brief Create an open integer list with domain \a d for every
         * position and maximal length \a max
         *
         * The length variable has domain 0 to \a max. Throws Int::OutOfLimits
         * if \a max exceeds the integer limits, and Int::VariableEmptyDomain
         * if \a max is negative.
         */
        [[nodiscard]] OpenIntRefList open_int_list(const IntSet& d, int max = Int::Limits::max);
        /**
         * \brief Create an open integer list with domain \a d, transition
         * \a t and maximal length \a max
         *
         * See OpenVarList::Transition for the contract of \a t. Throws as
         * the form without a transition, and ModelInvalidArgument if \a t is
         * empty.
         */
        [[nodiscard]] OpenIntRefList open_int_list(const IntSet& d, OpenIntVarList::Transition t,
                                                   int max = Int::Limits::max);
        /// Create an open integer list with full domains and maximal length \a max
        [[nodiscard]] OpenIntRefList open_int_list(int max = Int::Limits::max);
        /**
         * \brief Create an open integer list whose position \a i has domain
         * \a d(i), with maximal length \a max
         *
         * See OpenIntVarList::Domain for the contract of \a d.
         */
        [[nodiscard]] OpenIntRefList open_int_list(OpenIntVarList::Domain d, int max = Int::Limits::max);
        /// Create an open integer list with domain function \a d, transition
        /// \a t and maximal length \a max
        [[nodiscard]] OpenIntRefList open_int_list(OpenIntVarList::Domain d, OpenIntVarList::Transition t,
                                                   int max = Int::Limits::max);
        /**
         * \brief Create an open integer list whose variables \a f creates,
         * with maximal length \a max
         *
         * See OpenVarList::Factory for the contract of \a f.
         */
        [[nodiscard]] OpenIntRefList open_int_list(OpenIntVarList::Factory f, int max = Int::Limits::max);
        /// Create an open integer list with factory \a f, transition \a t
        /// and maximal length \a max
        [[nodiscard]] OpenIntRefList open_int_list(OpenIntVarList::Factory f, OpenIntVarList::Transition t,
                                                   int max = Int::Limits::max);
        //@}
        /// \name Open Boolean lists
        //@{
        /// Create an open Boolean list with maximal length \a max
        [[nodiscard]] OpenBoolRefList open_bool_list(int max = Int::Limits::max);
        /// Create an open Boolean list with transition \a t and maximal
        /// length \a max
        [[nodiscard]] OpenBoolRefList open_bool_list(OpenBoolVarList::Transition t, int max = Int::Limits::max);
        /// Create an open Boolean list whose variables \a f creates, with
        /// maximal length \a max
        [[nodiscard]] OpenBoolRefList open_bool_list(OpenBoolVarList::Factory f, int max = Int::Limits::max);
        /// Create an open Boolean list with factory \a f, transition \a t
        /// and maximal length \a max
        [[nodiscard]] OpenBoolRefList open_bool_list(OpenBoolVarList::Factory f, OpenBoolVarList::Transition t,
                                                     int max = Int::Limits::max);
        //@}
        /// \name Boolean variables
        //@{
        /**
         * \brief Create Boolean variables with domain \a min to \a max
         *
         * Throws Int::NotZeroOne if \a min < 0 or \a max > 1, and
         * Int::VariableEmptyDomain if \a min > \a max.
         */
        [[nodiscard]] BoolRef bool_var(int min = 0, int max = 1);
        [[nodiscard]] BoolRefArray bool_vars(std::size_t n, int min = 0, int max = 1);
        [[nodiscard]] BoolAux bool_aux(int min = 0, int max = 1);
        [[nodiscard]] BoolAuxArray bool_auxs(std::size_t n, int min = 0, int max = 1);
        //@}
#ifdef GECODE_HAS_FLOAT_VARS
        /// \name Float variables
        //@{
        /**
         * \brief Create float variables with domain \a min to \a max
         *
         * Throws Float::OutOfLimits if \a min or \a max exceeds the float
         * limits, and Float::VariableEmptyDomain if \a min > \a max.
         */
        [[nodiscard]] FloatRef float_var(FloatNum min, FloatNum max);
        [[nodiscard]] FloatRefArray float_vars(std::size_t n, FloatNum min, FloatNum max);
        [[nodiscard]] FloatAux float_aux(FloatNum min, FloatNum max);
        [[nodiscard]] FloatAuxArray float_auxs(std::size_t n, FloatNum min, FloatNum max);
        //@}
#endif
#ifdef GECODE_HAS_SET_VARS
        /// \name Set variables
        //@{
        /**
         * \brief Create set variables with greatest lower bound \a glb, least
         * upper bound \a lub and cardinality \a cmin to \a cmax
         *
         * The overloads taking two integers use the empty lower bound and
         * the upper bound from the first to the second integer.
         */
        [[nodiscard]] SetRef set_var(const IntSet& glb, const IntSet& lub, unsigned int cmin = 0,
                                     unsigned int cmax = Set::Limits::card);
        [[nodiscard]] SetRef set_var(int, int, unsigned int = 0, unsigned int = Set::Limits::card);
        [[nodiscard]] SetRefArray set_vars(std::size_t, const IntSet&, const IntSet&, unsigned int = 0,
                                           unsigned int = Set::Limits::card);
        [[nodiscard]] SetAux set_aux(const IntSet&, const IntSet&, unsigned int = 0, unsigned int = Set::Limits::card);
        [[nodiscard]] SetAux set_aux(int, int, unsigned int = 0, unsigned int = Set::Limits::card);
        [[nodiscard]] SetAuxArray set_auxs(std::size_t, const IntSet&, const IntSet&, unsigned int = 0,
                                           unsigned int = Set::Limits::card);
        //@}
#endif
        /// \name Retaining auxiliary variables
        //@{
        /// Retain the auxiliary variable and return its Ref handle
        IntRef keep(IntAux);
        BoolRef keep(BoolAux);
#ifdef GECODE_HAS_FLOAT_VARS
        FloatRef keep(FloatAux);
#endif
#ifdef GECODE_HAS_SET_VARS
        SetRef keep(SetAux);
#endif
        //@}
        /// \name Matrix views
        //@{
        /**
         * \brief Return the row-major view of the array with \a columns and
         * \a rows
         *
         * Throws ModelInvalidArgument if \a columns times \a rows differs
         * from the array size.
         */
        [[nodiscard]] IntRefMatrix matrix(IntRefArray, std::size_t columns, std::size_t rows) const;
        [[nodiscard]] IntAuxMatrix matrix(IntAuxArray, std::size_t columns, std::size_t rows) const;
        [[nodiscard]] BoolRefMatrix matrix(BoolRefArray, std::size_t columns, std::size_t rows) const;
        [[nodiscard]] BoolAuxMatrix matrix(BoolAuxArray, std::size_t columns, std::size_t rows) const;
#ifdef GECODE_HAS_FLOAT_VARS
        [[nodiscard]] FloatRefMatrix matrix(FloatRefArray, std::size_t columns, std::size_t rows) const;
        [[nodiscard]] FloatAuxMatrix matrix(FloatAuxArray, std::size_t columns, std::size_t rows) const;
#endif
#ifdef GECODE_HAS_SET_VARS
        [[nodiscard]] SetRefMatrix matrix(SetRefArray, std::size_t columns, std::size_t rows) const;
        [[nodiscard]] SetAuxMatrix matrix(SetAuxArray, std::size_t columns, std::size_t rows) const;
#endif
        //@}

        /// \name Model size
        //@{
        /// Return the number of variables or operations, or 0 if consumed
        std::size_t int_var_count() const noexcept;
        std::size_t bool_var_count() const noexcept;
#ifdef GECODE_HAS_FLOAT_VARS
        std::size_t float_var_count() const noexcept;
#endif
#ifdef GECODE_HAS_SET_VARS
        std::size_t set_var_count() const noexcept;
#endif
        std::size_t operation_count() const noexcept;
        //@}

        /**
         * \brief Compile a copy, preserving this model
         *
         * \note Safe to call concurrently on the same Model while no thread
         * modifies it, provided any local passes registered in \a options are
         * safe to run concurrently.
         */
        [[nodiscard]] CompiledModel compile(const ModelCompileOptions& options = {}) const&;
        /**
         * \brief Compile this model, consuming it
         *
         * Invalid \a options leave the model intact; a later compilation
         * failure may leave it consumed.
         */
        [[nodiscard]] CompiledModel compile(const ModelCompileOptions& options = {}) &&;
    };

    namespace ModelDetail {
#ifdef GECODE_HAS_FLOAT_VARS
        template <>
        struct HandleExpression<Model::FloatRef> {
            using type = Model::FloatExpr;
        };
        template <>
        struct HandleExpression<Model::FloatAux> {
            using type = Model::FloatExpr;
        };
#endif
#ifdef GECODE_HAS_SET_VARS
        template <>
        struct HandleExpression<Model::SetRef> {
            using type = Model::SetExpr;
        };
        template <>
        struct HandleExpression<Model::SetAux> {
            using type = Model::SetExpr;
        };
#endif
        extern template class HandleArray<Model::IntRef>;
        extern template class HandleArray<Model::IntAux>;
        extern template class HandleMatrix<Model::IntRef>;
        extern template class HandleMatrix<Model::IntAux>;
        extern template class HandleArray<Model::BoolRef>;
        extern template class HandleArray<Model::BoolAux>;
        extern template class HandleMatrix<Model::BoolRef>;
        extern template class HandleMatrix<Model::BoolAux>;
#ifdef GECODE_HAS_FLOAT_VARS
        extern template class HandleArray<Model::FloatRef>;
        extern template class HandleArray<Model::FloatAux>;
        extern template class HandleMatrix<Model::FloatRef>;
        extern template class HandleMatrix<Model::FloatAux>;
#endif
#ifdef GECODE_HAS_SET_VARS
        extern template class HandleArray<Model::SetRef>;
        extern template class HandleArray<Model::SetAux>;
        extern template class HandleMatrix<Model::SetRef>;
        extern template class HandleMatrix<Model::SetAux>;
#endif
    } // namespace ModelDetail

    namespace ModelDetail {
        /// Return \a n as an argument-array size, rejecting sizes above INT_MAX.
        inline int
        arg_size(std::size_t n) {
            if (n > static_cast<std::size_t>(std::numeric_limits<int>::max()))
                throw ModelLimitExceeded("Model argument array: too many elements");
            return static_cast<int>(n);
        }
        /**
         * \brief Argument array whose elements are constructed from their sources
         *
         * ArgArrayBase keeps every slot below its capacity constructed and
         * destroys them all when it frees heap storage. Above the inline size,
         * construct() allocates raw storage of exactly the source size,
         * constructs each element once from its source and installs the storage
         * only when all elements exist. Within the inline size it assigns to the
         * elements that ArgArrayBase already constructed.
         */
        template <class T>
        class ExprArgArray : public ArgArray<T> {
        protected:
            /// Allocate empty array
            ExprArgArray() = default;
            /// Allocate array with \a n default elements
            explicit ExprArgArray(int n) : ArgArray<T>(n) {}
            /// Initialize from the values between iterators \a first and \a last
            template <class InputIterator>
            ExprArgArray(InputIterator first, InputIterator last) : ArgArray<T>(first, last) {}
            /// Initialize from \a x (copy elements)
            ExprArgArray(const ExprArgArray& x) : ArgArray<T>() {
                construct(x);
            }
            /// Assignment operator
            ExprArgArray& operator=(const ExprArgArray&) = default;
            /// Construct the elements of this empty array from \a source, in order
            template <class Collection>
            void construct(const Collection& source);
        };

        template <class T>
        template <class Collection>
        void
        ExprArgArray<T>::construct(const Collection& source) {
            assert(this->n == 0 && this->capacity == this->onstack_size);
            const int size = arg_size(static_cast<std::size_t>(source.size()));
            auto first = source.begin();
            if (size <= this->onstack_size) {
                for (int i = 0; i < size; i++, ++first)
                    this->a[i] = *first;
                this->n = size;
                return;
            }
            T* elements = static_cast<T*>(heap.ralloc(sizeof(T) * static_cast<std::size_t>(size)));
            int constructed = 0;
            try {
                for (; constructed < size; constructed++, ++first)
                    (void)new (elements + constructed) T(*first);
            } catch (...) {
                while (constructed > 0)
                    elements[--constructed].~T();
                heap.rfree(elements);
                throw;
            }
            this->a = elements;
            this->capacity = size;
            this->n = size;
        }
    } // namespace ModelDetail

    /// Traits of Model::IntExprArgs
    template <>
    class ArrayTraits<ArgArray<Model::IntExpr>> {
    public:
        /// Type of the array
        using StorageType = Model::IntExprArgs;
        /// Type of the elements
        using ValueType = Model::IntExpr;
        /// Type of argument arrays
        using ArgsType = Model::IntExprArgs;
    };

    /// Traits of Model::BoolExprArgs
    template <>
    class ArrayTraits<ArgArray<Model::BoolExpr>> {
    public:
        /// Type of the array
        using StorageType = Model::BoolExprArgs;
        /// Type of the elements
        using ValueType = Model::BoolExpr;
        /// Type of argument arrays
        using ArgsType = Model::BoolExprArgs;
    };

    /**
     * \brief Argument array of integer expressions
     *
     * Accepts vectors of IntRef, IntAux or IntExpr, braced lists, IntRefArray,
     * IntAuxArray, and an IntRefMatrix or IntAuxMatrix with its rows, columns
     * and slices.
     * A braced list needs at least one variable or expression entry, so a
     * braced list of numbers is an IntArgs. Each operation states which
     * entries it accepts, for example identities only or affine terms.
     * Appending with << takes an expression or any accepted collection, so
     * Model::IntExprArgs(x) << y << z concatenates the arrays x and y and
     * the variable z. The other expression argument arrays append alike.
     */
    class Model::IntExprArgs : public ModelDetail::ExprArgArray<Model::IntExpr> {
        /**
         * \brief Entry of a braced list of variables or expressions
         *
         * It does not convert from \c int, so a braced list of numbers selects
         * an \c IntArgs overload instead of an integer expression collection.
         */
        class ListEntry : public Model::IntExpr {
        public:
            /// The variable \a x
            ListEntry(Model::IntRef x) noexcept : Model::IntExpr(x) {}
            /// The variable \a x
            ListEntry(Model::IntAux x) noexcept : Model::IntExpr(x) {}
            /// The expression \a x
            ListEntry(Model::IntExpr x) : Model::IntExpr(std::move(x)) {}
        };

    public:
        /// Allocate empty array
        IntExprArgs() = default;
        /// Allocate array with \a n default (constant zero) elements
        explicit IntExprArgs(int n) : ModelDetail::ExprArgArray<Model::IntExpr>(n) {}
        /// Initialize from argument array \a x (copy elements)
        IntExprArgs(const ArgArray<Model::IntExpr>& x) {
            construct(x);
        }
        /// Initialize from expressions \a x
        IntExprArgs(const std::vector<Model::IntExpr>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x of variables or expressions
        IntExprArgs(std::initializer_list<ListEntry> x) {
            construct(x);
        }
        /// Initialize from braced list \a x that mixes numbers with variables
        /// or expressions
        template <class... Entries>
            requires(sizeof...(Entries) >= 2 && (std::is_convertible_v<const Entries&, Model::IntExpr> && ...) &&
                     !(std::is_arithmetic_v<Entries> && ...))
        IntExprArgs(const Entries&... x) {
            construct(std::initializer_list<Model::IntExpr>{Model::IntExpr(x)...});
        }
        /// Initialize from integer references \a x
        IntExprArgs(const std::vector<IntRef>& x) {
            construct(x);
        }
        /// Initialize from integer auxiliaries \a x
        IntExprArgs(const std::vector<IntAux>& x) {
            construct(x);
        }
        /// Initialize from reference array \a x
        IntExprArgs(IntRefArray x) {
            construct(x);
        }
        /// Initialize from auxiliary array \a x
        IntExprArgs(IntAuxArray x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        IntExprArgs(const IntRefMatrix& x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        IntExprArgs(const IntAuxMatrix& x) {
            construct(x);
        }
        /// Initialize from the values between iterators \a first and \a last
        template <class InputIterator>
            requires requires { typename std::iterator_traits<InputIterator>::iterator_category; }
        IntExprArgs(InputIterator first, InputIterator last) : ModelDetail::ExprArgArray<Model::IntExpr>(first, last) {}
        /// Append \a x
        IntExprArgs&
        operator<<(const Model::IntExpr& x) {
            ArgArray<Model::IntExpr>::operator<<(x);
            return *this;
        }
        /// Append the entries of \a x, which may be any accepted collection
        IntExprArgs&
        operator<<(const IntExprArgs& x) {
            ArgArray<Model::IntExpr>::operator<<(x);
            return *this;
        }
    };

    /**
     * \brief Argument array of Boolean expressions
     *
     * Accepts vectors of BoolRef, BoolAux or BoolExpr, braced lists,
     * BoolRefArray, BoolAuxArray, and a BoolRefMatrix or BoolAuxMatrix with
     * its rows, columns and slices. Each operation states which entries it
     * accepts.
     */
    class Model::BoolExprArgs : public ModelDetail::ExprArgArray<Model::BoolExpr> {
    public:
        /// Allocate empty array
        BoolExprArgs() = default;
        /// Allocate array with \a n default elements
        explicit BoolExprArgs(int n) : ModelDetail::ExprArgArray<Model::BoolExpr>(n) {}
        /// Initialize from argument array \a x (copy elements)
        BoolExprArgs(const ArgArray<Model::BoolExpr>& x) {
            construct(x);
        }
        /// Initialize from expressions \a x
        BoolExprArgs(const std::vector<Model::BoolExpr>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        BoolExprArgs(std::initializer_list<Model::BoolExpr> x) {
            construct(x);
        }
        /// Initialize from Boolean references \a x
        BoolExprArgs(const std::vector<BoolRef>& x) {
            construct(x);
        }
        /// Initialize from Boolean auxiliaries \a x
        BoolExprArgs(const std::vector<BoolAux>& x) {
            construct(x);
        }
        /// Initialize from reference array \a x
        BoolExprArgs(BoolRefArray x) {
            construct(x);
        }
        /// Initialize from auxiliary array \a x
        BoolExprArgs(BoolAuxArray x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        BoolExprArgs(const BoolRefMatrix& x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        BoolExprArgs(const BoolAuxMatrix& x) {
            construct(x);
        }
        /// Initialize from the values between iterators \a first and \a last
        template <class InputIterator>
            requires requires { typename std::iterator_traits<InputIterator>::iterator_category; }
        BoolExprArgs(InputIterator first, InputIterator last)
            : ModelDetail::ExprArgArray<Model::BoolExpr>(first, last) {}
        /// Append \a x
        BoolExprArgs&
        operator<<(const Model::BoolExpr& x) {
            ArgArray<Model::BoolExpr>::operator<<(x);
            return *this;
        }
        /// Append the entries of \a x, which may be any accepted collection
        BoolExprArgs&
        operator<<(const BoolExprArgs& x) {
            ArgArray<Model::BoolExpr>::operator<<(x);
            return *this;
        }
    };

#ifdef GECODE_HAS_SET_VARS
    /// Traits of Model::SetExprArgs
    template <>
    class ArrayTraits<ArgArray<Model::SetExpr>> {
    public:
        /// Type of the array
        using StorageType = Model::SetExprArgs;
        /// Type of the elements
        using ValueType = Model::SetExpr;
        /// Type of argument arrays
        using ArgsType = Model::SetExprArgs;
    };

    /**
     * \brief Argument array of set expressions
     *
     * Accepts vectors of SetRef, SetAux or SetExpr, braced lists, SetRefArray,
     * SetAuxArray, and a SetRefMatrix or SetAuxMatrix with its rows, columns
     * and slices. Each operation states which entries it accepts.
     */
    class Model::SetExprArgs : public ModelDetail::ExprArgArray<Model::SetExpr> {
    public:
        /// Allocate empty array
        SetExprArgs() = default;
        /// Allocate array with \a n default elements
        explicit SetExprArgs(int n) : ModelDetail::ExprArgArray<Model::SetExpr>(n) {}
        /// Initialize from argument array \a x (copy elements)
        SetExprArgs(const ArgArray<Model::SetExpr>& x) {
            construct(x);
        }
        /// Initialize from expressions \a x
        SetExprArgs(const std::vector<Model::SetExpr>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        SetExprArgs(std::initializer_list<Model::SetExpr> x) {
            construct(x);
        }
        /// Initialize from set references \a x
        SetExprArgs(const std::vector<SetRef>& x) {
            construct(x);
        }
        /// Initialize from set auxiliaries \a x
        SetExprArgs(const std::vector<SetAux>& x) {
            construct(x);
        }
        /// Initialize from reference array \a x
        SetExprArgs(SetRefArray x) {
            construct(x);
        }
        /// Initialize from auxiliary array \a x
        SetExprArgs(SetAuxArray x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        SetExprArgs(const SetRefMatrix& x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        SetExprArgs(const SetAuxMatrix& x) {
            construct(x);
        }
        /// Initialize from the values between iterators \a first and \a last
        template <class InputIterator>
            requires requires { typename std::iterator_traits<InputIterator>::iterator_category; }
        SetExprArgs(InputIterator first, InputIterator last) : ModelDetail::ExprArgArray<Model::SetExpr>(first, last) {}
        /// Append \a x
        SetExprArgs&
        operator<<(const Model::SetExpr& x) {
            ArgArray<Model::SetExpr>::operator<<(x);
            return *this;
        }
        /// Append the entries of \a x, which may be any accepted collection
        SetExprArgs&
        operator<<(const SetExprArgs& x) {
            ArgArray<Model::SetExpr>::operator<<(x);
            return *this;
        }
    };
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    /// Traits of Model::FloatExprArgs
    template <>
    class ArrayTraits<ArgArray<Model::FloatExpr>> {
    public:
        /// Type of the array
        using StorageType = Model::FloatExprArgs;
        /// Type of the elements
        using ValueType = Model::FloatExpr;
        /// Type of argument arrays
        using ArgsType = Model::FloatExprArgs;
    };

    /**
     * \brief Argument array of float expressions
     *
     * Accepts vectors of FloatRef, FloatAux or FloatExpr, braced lists,
     * FloatRefArray, FloatAuxArray, and a FloatRefMatrix or FloatAuxMatrix
     * with its rows, columns and slices. Each operation states which entries
     * it accepts.
     */
    class Model::FloatExprArgs : public ModelDetail::ExprArgArray<Model::FloatExpr> {
    public:
        /// Allocate empty array
        FloatExprArgs() = default;
        /// Allocate array with \a n default (constant zero) elements
        explicit FloatExprArgs(int n) : ModelDetail::ExprArgArray<Model::FloatExpr>(n) {}
        /// Initialize from argument array \a x (copy elements)
        FloatExprArgs(const ArgArray<Model::FloatExpr>& x) {
            construct(x);
        }
        /// Initialize from expressions \a x
        FloatExprArgs(const std::vector<Model::FloatExpr>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        FloatExprArgs(std::initializer_list<Model::FloatExpr> x) {
            construct(x);
        }
        /// Initialize from float references \a x
        FloatExprArgs(const std::vector<FloatRef>& x) {
            construct(x);
        }
        /// Initialize from float auxiliaries \a x
        FloatExprArgs(const std::vector<FloatAux>& x) {
            construct(x);
        }
        /// Initialize from reference array \a x
        FloatExprArgs(FloatRefArray x) {
            construct(x);
        }
        /// Initialize from auxiliary array \a x
        FloatExprArgs(FloatAuxArray x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        FloatExprArgs(const FloatRefMatrix& x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        FloatExprArgs(const FloatAuxMatrix& x) {
            construct(x);
        }
        /// Initialize from the values between iterators \a first and \a last
        template <class InputIterator>
            requires requires { typename std::iterator_traits<InputIterator>::iterator_category; }
        FloatExprArgs(InputIterator first, InputIterator last)
            : ModelDetail::ExprArgArray<Model::FloatExpr>(first, last) {}
        /// Append \a x
        FloatExprArgs&
        operator<<(const Model::FloatExpr& x) {
            ArgArray<Model::FloatExpr>::operator<<(x);
            return *this;
        }
        /// Append the entries of \a x, which may be any accepted collection
        FloatExprArgs&
        operator<<(const FloatExprArgs& x) {
            ArgArray<Model::FloatExpr>::operator<<(x);
            return *this;
        }
    };
#endif

    /// Traits of Model::IntRefArgs
    template <>
    class ArrayTraits<ArgArray<Model::IntRef>> {
    public:
        /// Type of the array
        using StorageType = Model::IntRefArgs;
        /// Type of the elements
        using ValueType = Model::IntRef;
        /// Type of argument arrays
        using ArgsType = Model::IntRefArgs;
    };

    /// Traits of Model::BoolRefArgs
    template <>
    class ArrayTraits<ArgArray<Model::BoolRef>> {
    public:
        /// Type of the array
        using StorageType = Model::BoolRefArgs;
        /// Type of the elements
        using ValueType = Model::BoolRef;
        /// Type of argument arrays
        using ArgsType = Model::BoolRefArgs;
    };

    /**
     * \brief Argument array of retained integer references
     *
     * An arbitrary ordered selection of IntRef handles that keeps order and
     * repeats; entries may come from the model's frozen ancestry. Accepts
     * vectors of IntRef, braced lists, IntRefArray, and an IntRefMatrix with
     * its rows, columns and slices. IntAux handles and expressions do not
     * convert, so only retained handles reach solution readback. An
     * IntRefArray already names a consecutive range of factory handles.
     */
    class Model::IntRefArgs : public ModelDetail::ExprArgArray<Model::IntRef> {
    public:
        /// Allocate empty array
        IntRefArgs() = default;
        /// Allocate array with \a n default (invalid) elements
        explicit IntRefArgs(int n) : ModelDetail::ExprArgArray<Model::IntRef>(n) {}
        /// Initialize from argument array \a x (copy elements)
        IntRefArgs(const ArgArray<Model::IntRef>& x) {
            construct(x);
        }
        /// Initialize from references \a x
        IntRefArgs(const std::vector<IntRef>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        IntRefArgs(std::initializer_list<IntRef> x) {
            construct(x);
        }
        /// Initialize from reference array \a x
        IntRefArgs(IntRefArray x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        IntRefArgs(const IntRefMatrix& x) {
            construct(x);
        }
        /// Append \a x
        IntRefArgs&
        operator<<(IntRef x) {
            ArgArray<Model::IntRef>::operator<<(x);
            return *this;
        }
        /// Append the entries of \a x, which may be any accepted collection
        IntRefArgs&
        operator<<(const IntRefArgs& x) {
            ArgArray<Model::IntRef>::operator<<(x);
            return *this;
        }
    };

    /**
     * \brief Argument array of retained Boolean references
     *
     * An arbitrary ordered selection of BoolRef handles that keeps order and
     * repeats, as Model::IntRefArgs does for integers. Accepts vectors of
     * BoolRef, braced lists, BoolRefArray, and a BoolRefMatrix with its rows,
     * columns and slices. BoolAux handles and expressions do not convert.
     */
    class Model::BoolRefArgs : public ModelDetail::ExprArgArray<Model::BoolRef> {
    public:
        /// Allocate empty array
        BoolRefArgs() = default;
        /// Allocate array with \a n default (invalid) elements
        explicit BoolRefArgs(int n) : ModelDetail::ExprArgArray<Model::BoolRef>(n) {}
        /// Initialize from argument array \a x (copy elements)
        BoolRefArgs(const ArgArray<Model::BoolRef>& x) {
            construct(x);
        }
        /// Initialize from references \a x
        BoolRefArgs(const std::vector<BoolRef>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        BoolRefArgs(std::initializer_list<BoolRef> x) {
            construct(x);
        }
        /// Initialize from reference array \a x
        BoolRefArgs(BoolRefArray x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        BoolRefArgs(const BoolRefMatrix& x) {
            construct(x);
        }
        /// Append \a x
        BoolRefArgs&
        operator<<(BoolRef x) {
            ArgArray<Model::BoolRef>::operator<<(x);
            return *this;
        }
        /// Append the entries of \a x, which may be any accepted collection
        BoolRefArgs&
        operator<<(const BoolRefArgs& x) {
            ArgArray<Model::BoolRef>::operator<<(x);
            return *this;
        }
    };

#ifdef GECODE_HAS_SET_VARS
    /// Traits of Model::SetRefArgs
    template <>
    class ArrayTraits<ArgArray<Model::SetRef>> {
    public:
        /// Type of the array
        using StorageType = Model::SetRefArgs;
        /// Type of the elements
        using ValueType = Model::SetRef;
        /// Type of argument arrays
        using ArgsType = Model::SetRefArgs;
    };

    /**
     * \brief Argument array of retained set references
     *
     * An arbitrary ordered selection of SetRef handles that keeps order and
     * repeats, as Model::IntRefArgs does for integers. Accepts vectors of
     * SetRef, braced lists, SetRefArray, and a SetRefMatrix with its rows,
     * columns and slices. SetAux handles and expressions do not convert.
     */
    class Model::SetRefArgs : public ModelDetail::ExprArgArray<Model::SetRef> {
    public:
        /// Allocate empty array
        SetRefArgs() = default;
        /// Allocate array with \a n default (invalid) elements
        explicit SetRefArgs(int n) : ModelDetail::ExprArgArray<Model::SetRef>(n) {}
        /// Initialize from argument array \a x (copy elements)
        SetRefArgs(const ArgArray<Model::SetRef>& x) {
            construct(x);
        }
        /// Initialize from references \a x
        SetRefArgs(const std::vector<SetRef>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        SetRefArgs(std::initializer_list<SetRef> x) {
            construct(x);
        }
        /// Initialize from reference array \a x
        SetRefArgs(SetRefArray x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        SetRefArgs(const SetRefMatrix& x) {
            construct(x);
        }
        /// Append \a x
        SetRefArgs&
        operator<<(SetRef x) {
            ArgArray<Model::SetRef>::operator<<(x);
            return *this;
        }
        /// Append the entries of \a x, which may be any accepted collection
        SetRefArgs&
        operator<<(const SetRefArgs& x) {
            ArgArray<Model::SetRef>::operator<<(x);
            return *this;
        }
    };
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    /// Traits of Model::FloatRefArgs
    template <>
    class ArrayTraits<ArgArray<Model::FloatRef>> {
    public:
        /// Type of the array
        using StorageType = Model::FloatRefArgs;
        /// Type of the elements
        using ValueType = Model::FloatRef;
        /// Type of argument arrays
        using ArgsType = Model::FloatRefArgs;
    };

    /**
     * \brief Argument array of retained float references
     *
     * An arbitrary ordered selection of FloatRef handles that keeps order and
     * repeats, as Model::IntRefArgs does for integers. Accepts vectors of
     * FloatRef, braced lists, FloatRefArray, and a FloatRefMatrix with its
     * rows, columns and slices. FloatAux handles and expressions do not
     * convert.
     */
    class Model::FloatRefArgs : public ModelDetail::ExprArgArray<Model::FloatRef> {
    public:
        /// Allocate empty array
        FloatRefArgs() = default;
        /// Allocate array with \a n default (invalid) elements
        explicit FloatRefArgs(int n) : ModelDetail::ExprArgArray<Model::FloatRef>(n) {}
        /// Initialize from argument array \a x (copy elements)
        FloatRefArgs(const ArgArray<Model::FloatRef>& x) {
            construct(x);
        }
        /// Initialize from references \a x
        FloatRefArgs(const std::vector<FloatRef>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        FloatRefArgs(std::initializer_list<FloatRef> x) {
            construct(x);
        }
        /// Initialize from reference array \a x
        FloatRefArgs(FloatRefArray x) {
            construct(x);
        }
        /// Initialize from matrix, row, column or slice \a x in row-major order
        FloatRefArgs(const FloatRefMatrix& x) {
            construct(x);
        }
        /// Append \a x
        FloatRefArgs&
        operator<<(FloatRef x) {
            ArgArray<Model::FloatRef>::operator<<(x);
            return *this;
        }
        /// Append the entries of \a x, which may be any accepted collection
        FloatRefArgs&
        operator<<(const FloatRefArgs& x) {
            ArgArray<Model::FloatRef>::operator<<(x);
            return *this;
        }
    };
#endif

    /// Traits of Model::OptionalIntExprArgs
    template <>
    class ArrayTraits<ArgArray<Model::OptionalIntExpr>> {
    public:
        /// Type of the array
        using StorageType = Model::OptionalIntExprArgs;
        /// Type of the elements
        using ValueType = Model::OptionalIntExpr;
        /// Type of argument arrays
        using ArgsType = Model::OptionalIntExprArgs;
    };
    /// Traits of Model::OptionalBoolExprArgs
    template <>
    class ArrayTraits<ArgArray<Model::OptionalBoolExpr>> {
    public:
        /// Type of the array
        using StorageType = Model::OptionalBoolExprArgs;
        /// Type of the elements
        using ValueType = Model::OptionalBoolExpr;
        /// Type of argument arrays
        using ArgsType = Model::OptionalBoolExprArgs;
    };
#ifdef GECODE_HAS_SET_VARS
    /// Traits of Model::OptionalSetExprArgs
    template <>
    class ArrayTraits<ArgArray<Model::OptionalSetExpr>> {
    public:
        /// Type of the array
        using StorageType = Model::OptionalSetExprArgs;
        /// Type of the elements
        using ValueType = Model::OptionalSetExpr;
        /// Type of argument arrays
        using ArgsType = Model::OptionalSetExprArgs;
    };
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    /// Traits of Model::OptionalFloatExprArgs
    template <>
    class ArrayTraits<ArgArray<Model::OptionalFloatExpr>> {
    public:
        /// Type of the array
        using StorageType = Model::OptionalFloatExprArgs;
        /// Type of the elements
        using ValueType = Model::OptionalFloatExpr;
        /// Type of argument arrays
        using ArgsType = Model::OptionalFloatExprArgs;
    };
    /// Traits of Model::OptionalFloatValArgs
    template <>
    class ArrayTraits<ArgArray<Model::OptionalFloatVal>> {
    public:
        /// Type of the array
        using StorageType = Model::OptionalFloatValArgs;
        /// Type of the elements
        using ValueType = Model::OptionalFloatVal;
        /// Type of argument arrays
        using ArgsType = Model::OptionalFloatValArgs;
    };
#endif

    /**
     * \brief Argument array of optional integers
     *
     * Accepts vectors of entries, braced lists of entries such as
     * {{x,p},{y,q}}, and iterator ranges.
     */
    class Model::OptionalIntExprArgs : public ModelDetail::ExprArgArray<Model::OptionalIntExpr> {
    public:
        /// Allocate empty array
        OptionalIntExprArgs() = default;
        /// Allocate array with \a n default elements
        explicit OptionalIntExprArgs(int n) : ModelDetail::ExprArgArray<Model::OptionalIntExpr>(n) {}
        /// Initialize from argument array \a x (copy elements)
        OptionalIntExprArgs(const ArgArray<Model::OptionalIntExpr>& x) {
            construct(x);
        }
        /// Initialize from entries \a x
        OptionalIntExprArgs(const std::vector<Model::OptionalIntExpr>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        OptionalIntExprArgs(std::initializer_list<Model::OptionalIntExpr> x) {
            construct(x);
        }
        /// Initialize from the entries between iterators \a first and \a last
        template <class InputIterator>
            requires requires { typename std::iterator_traits<InputIterator>::iterator_category; }
        OptionalIntExprArgs(InputIterator first, InputIterator last)
            : ModelDetail::ExprArgArray<Model::OptionalIntExpr>(first, last) {}
    };

    /**
     * \brief Argument array of optional Booleans
     *
     * Accepts vectors of entries, braced lists of entries such as
     * {{x,p},{y,q}}, and iterator ranges.
     */
    class Model::OptionalBoolExprArgs : public ModelDetail::ExprArgArray<Model::OptionalBoolExpr> {
    public:
        /// Allocate empty array
        OptionalBoolExprArgs() = default;
        /// Allocate array with \a n default elements
        explicit OptionalBoolExprArgs(int n) : ModelDetail::ExprArgArray<Model::OptionalBoolExpr>(n) {}
        /// Initialize from argument array \a x (copy elements)
        OptionalBoolExprArgs(const ArgArray<Model::OptionalBoolExpr>& x) {
            construct(x);
        }
        /// Initialize from entries \a x
        OptionalBoolExprArgs(const std::vector<Model::OptionalBoolExpr>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        OptionalBoolExprArgs(std::initializer_list<Model::OptionalBoolExpr> x) {
            construct(x);
        }
        /// Initialize from the entries between iterators \a first and \a last
        template <class InputIterator>
            requires requires { typename std::iterator_traits<InputIterator>::iterator_category; }
        OptionalBoolExprArgs(InputIterator first, InputIterator last)
            : ModelDetail::ExprArgArray<Model::OptionalBoolExpr>(first, last) {}
    };

#ifdef GECODE_HAS_SET_VARS
    /**
     * \brief Argument array of optional sets
     *
     * Accepts vectors of entries, braced lists of entries such as
     * {{x,p},{y,q}}, and iterator ranges.
     */
    class Model::OptionalSetExprArgs : public ModelDetail::ExprArgArray<Model::OptionalSetExpr> {
    public:
        /// Allocate empty array
        OptionalSetExprArgs() = default;
        /// Allocate array with \a n default elements
        explicit OptionalSetExprArgs(int n) : ModelDetail::ExprArgArray<Model::OptionalSetExpr>(n) {}
        /// Initialize from argument array \a x (copy elements)
        OptionalSetExprArgs(const ArgArray<Model::OptionalSetExpr>& x) {
            construct(x);
        }
        /// Initialize from entries \a x
        OptionalSetExprArgs(const std::vector<Model::OptionalSetExpr>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        OptionalSetExprArgs(std::initializer_list<Model::OptionalSetExpr> x) {
            construct(x);
        }
        /// Initialize from the entries between iterators \a first and \a last
        template <class InputIterator>
            requires requires { typename std::iterator_traits<InputIterator>::iterator_category; }
        OptionalSetExprArgs(InputIterator first, InputIterator last)
            : ModelDetail::ExprArgArray<Model::OptionalSetExpr>(first, last) {}
    };
#endif

#ifdef GECODE_HAS_FLOAT_VARS
    /**
     * \brief Argument array of optional floats
     *
     * Accepts vectors of entries, braced lists of entries such as
     * {{x,p},{y,q}}, and iterator ranges.
     */
    class Model::OptionalFloatExprArgs : public ModelDetail::ExprArgArray<Model::OptionalFloatExpr> {
    public:
        /// Allocate empty array
        OptionalFloatExprArgs() = default;
        /// Allocate array with \a n default elements
        explicit OptionalFloatExprArgs(int n) : ModelDetail::ExprArgArray<Model::OptionalFloatExpr>(n) {}
        /// Initialize from argument array \a x (copy elements)
        OptionalFloatExprArgs(const ArgArray<Model::OptionalFloatExpr>& x) {
            construct(x);
        }
        /// Initialize from entries \a x
        OptionalFloatExprArgs(const std::vector<Model::OptionalFloatExpr>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        OptionalFloatExprArgs(std::initializer_list<Model::OptionalFloatExpr> x) {
            construct(x);
        }
        /// Initialize from the entries between iterators \a first and \a last
        template <class InputIterator>
            requires requires { typename std::iterator_traits<InputIterator>::iterator_category; }
        OptionalFloatExprArgs(InputIterator first, InputIterator last)
            : ModelDetail::ExprArgArray<Model::OptionalFloatExpr>(first, last) {}
    };

    /**
     * \brief Argument array of optional float constants
     *
     * Accepts vectors of entries, braced lists of entries such as
     * {{x,p},{y,q}}, and iterator ranges.
     */
    class Model::OptionalFloatValArgs : public ModelDetail::ExprArgArray<Model::OptionalFloatVal> {
    public:
        /// Allocate empty array
        OptionalFloatValArgs() = default;
        /// Allocate array with \a n default elements
        explicit OptionalFloatValArgs(int n) : ModelDetail::ExprArgArray<Model::OptionalFloatVal>(n) {}
        /// Initialize from argument array \a x (copy elements)
        OptionalFloatValArgs(const ArgArray<Model::OptionalFloatVal>& x) {
            construct(x);
        }
        /// Initialize from entries \a x
        OptionalFloatValArgs(const std::vector<Model::OptionalFloatVal>& x) {
            construct(x);
        }
        /// Initialize from braced list \a x
        OptionalFloatValArgs(std::initializer_list<Model::OptionalFloatVal> x) {
            construct(x);
        }
        /// Initialize from the entries between iterators \a first and \a last
        template <class InputIterator>
            requires requires { typename std::iterator_traits<InputIterator>::iterator_category; }
        OptionalFloatValArgs(InputIterator first, InputIterator last)
            : ModelDetail::ExprArgArray<Model::OptionalFloatVal>(first, last) {}
    };
#endif

    /// \addtogroup TaskModelModelCore
    /// @{

    /// \name Namespace-scope names of the model handle types
    /// @{

    /// Model handle type, see Model
    using IntRef = Model::IntRef;
    using IntAux = Model::IntAux;
    using BoolRef = Model::BoolRef;
    using BoolAux = Model::BoolAux;
    using OpenIntRefList = Model::OpenIntRefList;
    using OpenBoolRefList = Model::OpenBoolRefList;
    using IntRefArray = Model::IntRefArray;
    using IntAuxArray = Model::IntAuxArray;
    using IntRefMatrix = Model::IntRefMatrix;
    using IntAuxMatrix = Model::IntAuxMatrix;
    using BoolRefArray = Model::BoolRefArray;
    using BoolRefMatrix = Model::BoolRefMatrix;
    using BoolAuxMatrix = Model::BoolAuxMatrix;
    using BoolAuxArray = Model::BoolAuxArray;

#ifdef GECODE_HAS_FLOAT_VARS
    using FloatRef = Model::FloatRef;
    using FloatRefArray = Model::FloatRefArray;
    using FloatAux = Model::FloatAux;
    using FloatAuxArray = Model::FloatAuxArray;
    using FloatRefMatrix = Model::FloatRefMatrix;
    using FloatAuxMatrix = Model::FloatAuxMatrix;
#endif
#ifdef GECODE_HAS_SET_VARS
    using SetRef = Model::SetRef;
    using SetRefArray = Model::SetRefArray;
    using SetAux = Model::SetAux;
    using SetAuxArray = Model::SetAuxArray;
    using SetRefMatrix = Model::SetRefMatrix;
    using SetAuxMatrix = Model::SetAuxMatrix;
#endif

    /// @}

    /**
     * \brief Reification control for a symbolic relation
     *
     * Every reified posting validates the control before it changes the model
     * and throws ModelInvalidHandle for a default or foreign BoolRef.
     */
    class Model::Reify {
        friend struct ModelDetail::Access;
        std::uint64_t _control;
        unsigned char _mode, _literal;
        unsigned char _padding[6];
        Reify(std::uint64_t control, ReifyMode mode, unsigned char literal) noexcept
            : _control(control), _mode(static_cast<unsigned char>(mode)), _literal(literal), _padding{} {}
    };

    /**
     * \name Reification controls
     *
     * eqv() makes the control equivalent to the relation, imp() makes it
     * imply the relation, and rimp() makes the relation imply it. The
     * factories do not post constraints; reified posting functions check
     * the control.
     */
    /// @{

    /// Reify by the Boolean variable \a b
    [[nodiscard]] GECODE_MODEL_EXPORT Model::Reify eqv(BoolRef b);
    /// Reify by the Boolean variable \a b
    [[nodiscard]] GECODE_MODEL_EXPORT Model::Reify imp(BoolRef b);
    /// Reify by the Boolean variable \a b
    [[nodiscard]] GECODE_MODEL_EXPORT Model::Reify rimp(BoolRef b);
    /**
     * \brief Reify by the Boolean variable that \a b names
     *
     * Materialize a compound control with expr(model, expression) first.
     * Throws ModelInvalidArgument if \a b is a compound expression and
     * ModelInvalidHandle if it is invalid.
     */
    [[nodiscard]] GECODE_MODEL_EXPORT Model::Reify eqv(Model::BoolExpr b);
    /// Reify by the Boolean variable that \a b names; throws as eqv()
    [[nodiscard]] GECODE_MODEL_EXPORT Model::Reify imp(Model::BoolExpr b);
    /// Reify by the Boolean variable that \a b names; throws as eqv()
    [[nodiscard]] GECODE_MODEL_EXPORT Model::Reify rimp(Model::BoolExpr b);
    /// Reify by the constant \a b
    [[nodiscard]] GECODE_MODEL_EXPORT Model::Reify eqv(bool b);
    /// Reify by the constant \a b
    [[nodiscard]] GECODE_MODEL_EXPORT Model::Reify imp(bool b);
    /// Reify by the constant \a b
    [[nodiscard]] GECODE_MODEL_EXPORT Model::Reify rimp(bool b);

    /// @}

    /// @}

} // namespace Gecode

#endif

// STATISTICS: model-any
