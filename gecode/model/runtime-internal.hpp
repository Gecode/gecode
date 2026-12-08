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
#ifndef GECODE_MODEL_RUNTIME_INTERNAL_HPP
#define GECODE_MODEL_RUNTIME_INTERNAL_HPP

#include <algorithm>
#include <gecode/model/model-internal.hpp>

#include <limits>
#include <memory>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>

/*
 * Variable resolution shared by the ModelSpace sources: the space
 * lifecycle and readback, output rendering and lowering.
 */

namespace Gecode::ModelDetail {

    /// Return the position of compiled variable \a lowered among the
    /// variables of a space, given its retained \a positions or null when
    /// the space keeps every compiled variable of the family.
    inline std::uint32_t
    retained_index(const Pool<std::uint32_t>* positions, std::uint32_t lowered) noexcept {
        if (positions == nullptr)
            return lowered;
        return lowered < positions->size() ? (*positions)[lowered] : RetentionMap::unretained;
    }

    /// Return the lowered index of authored \a index of family \a F, or the
    /// maximum value when \a handles does not map it.
    template <class F>
    std::uint32_t
    lowered_index(const HandleMap& handles, std::uint32_t index) noexcept {
        constexpr std::size_t family = family_index(F::type);
        static_assert(family < family_count, "not an enabled variable family");
        return handles.local ? handles.local->lowered(family, index) : index;
    }

    /// Return the variables of family \a F that \a space holds.
    template <class F>
    F::VarArray&
    family_variables(ModelSpace& space) noexcept {
        return std::get<family_index<F>()>(Access::variables(space));
    }

    /// Return the variables of family \a F that \a space holds.
    template <class F>
    const F::VarArray&
    family_variables(const ModelSpace& space) noexcept {
        return std::get<family_index<F>()>(Access::variables(space));
    }

    /**
     * Return the retained positions of \a map in \a space, or null while
     * \a space still holds every compiled variable or when \a map keeps them
     * all.
     *
     * Taking \a map as a reference parameter lets the compiler load its size
     * before testing \a space, which keeps dependency resolution branch-light.
     */
    inline const Pool<std::uint32_t>*
    retained_positions(const ModelSpace& space, const RetentionMap& map) noexcept {
        return Access::retained_only(space) && !map.positions.empty() ? &map.positions : nullptr;
    }

    /// Return the retained positions of family \a F in \a space, as above.
    template <class F>
    const Pool<std::uint32_t>*
    retained_positions(const ModelSpace& space) noexcept {
        return retained_positions(space, Access::runtime(space)->retention[family_index<F>()]);
    }

    /// Return the position of the enabled family whose handle type is
    /// \a Ref in a list.
    template <class Ref, class... F>
    consteval std::size_t
    ref_family_position(FamilyList<F...>) noexcept {
        constexpr bool matches[] = {std::is_same_v<Ref, typename F::Ref>...};
        std::size_t position = 0;
        while (position < sizeof...(F) && !matches[position])
            position++;
        return position;
    }

    /// The families of a list as a tuple type (unevaluated).
    template <class... F>
    std::tuple<F...> family_tuple(FamilyList<F...>);

    /// The description of the enabled family whose handle type is \a Ref.
    template <class Ref>
    using VariableFamily =
        std::tuple_element_t<ref_family_position<Ref>(Families{}), decltype(family_tuple(Families{}))>;

    /// Return the qualified name of \a function of the context \a view.
    inline std::string
    qualified_function(const ModelDependencyView& view, const char* function) {
        return std::string(Access::owner(view)) + "::" + function;
    }

    /**
     * Return the variable of declared local \a index in the space of \a view.
     *
     * Root lowering runs before ModelSpace::finish_retention, while the
     * space still holds every compiled variable, so resolution reaches
     * auxiliaries too. Later views only reach retained variables.
     */
    template <class Ref>
    VariableFamily<Ref>::Var
    dependency_var(const ModelDependencyView& view, const char* function, std::uint32_t index) {
        using Family = VariableFamily<Ref>;
        const ModelSpace& space = *Access::space(view);
        const auto& handles = Access::runtime(space)->handles;
        const auto& variables = family_variables<Family>(space);
        const std::uint32_t local =
            handles ? lowered_index<Family>(*handles, index) : std::numeric_limits<std::uint32_t>::max();
        const std::uint32_t retained = retained_index(retained_positions<Family>(space), local);
        if (retained >= static_cast<std::uint32_t>(variables.size()))
            throw ModelInvalidHandle(qualified_function(view, function) + ": invalid " + Family::noun + " dependency");
        return variables[static_cast<int>(retained)];
    }

    /// Return the dependency at \a position of its family's declaration.
    template <class Ref>
    VariableFamily<Ref>::Var
    dependency(const ModelDependencyView& view, const char* function, std::size_t position) {
        const std::span<const std::uint32_t> declared = VariableFamily<Ref>::declared(Access::dependencies(view));
        if (position >= declared.size())
            throw ModelOutOfRange(qualified_function(view, function) + ": dependency index out of range");
        return dependency_var<Ref>(view, function, declared[position]);
    }

    /// Return the declared dependencies of the family of \a Ref in order.
    template <class Ref>
    VariableFamily<Ref>::VarArgs
    declared_dependencies(const ModelDependencyView& view, const char* function) {
        using Args = VariableFamily<Ref>::VarArgs;
        const std::span<const std::uint32_t> declared = VariableFamily<Ref>::declared(Access::dependencies(view));
        Args variables(static_cast<int>(declared.size()));
        for (std::size_t i = 0; i < declared.size(); i++)
            variables[static_cast<int>(i)] = dependency_var<Ref>(view, function, declared[i]);
        return variables;
    }

    /**
     * Positions keyed by 32-bit keys, for by-handle resolution in one view.
     *
     * Open addressing keeps the load at most one half, and Fibonacci hashing
     * spreads strided keys. A key may map to several positions.
     */
    class PositionTable {
        struct Slot {
            std::uint32_t key;
            std::uint32_t position;
        };
        /// The position of a free slot, which no entry has.
        static constexpr std::uint32_t free_position = std::numeric_limits<std::uint32_t>::max();
        Pool<Slot> _slots;
        unsigned int _shift = 0;

        std::size_t
        home(std::uint32_t key) const noexcept {
            return static_cast<std::size_t>((key * 0x9e3779b97f4a7c15ULL) >> _shift);
        }

    public:
        PositionTable() = default;
        /// An empty table with room for \a n entries.
        explicit PositionTable(std::size_t n) {
            unsigned int bits = 1;
            while ((std::size_t{1} << bits) < 2 * n)
                bits++;
            _shift = 64 - bits;
            _slots = Pool<Slot>(std::size_t{1} << bits, Slot{0, free_position});
        }
        /// Whether the table has been built.
        bool
        built() const noexcept {
            return !_slots.empty();
        }
        /// Map \a key to \a position, within the room the table was built for.
        void
        insert(std::uint32_t key, std::uint32_t position) noexcept {
            std::size_t i = home(key);
            while (_slots[i].position != free_position)
                i = (i + 1) & (_slots.size() - 1);
            _slots[i] = {key, position};
        }
        /// Whether \a accept holds for a position that \a key maps to.
        template <class Accept>
        bool
        any(std::uint32_t key, Accept accept) const {
            for (std::size_t i = home(key); _slots[i].position != free_position; i = (i + 1) & (_slots.size() - 1))
                if (_slots[i].key == key && accept(_slots[i].position))
                    return true;
            return false;
        }
    };

    /// The tables of one view: declared indexes by family, and the origin
    /// ranges of its handle map by origin.
    struct DependencyLookup {
        FamilyArray<PositionTable> declared;
        PositionTable origins;
    };

    /// Sequences up to this size are scanned; larger ones are hashed once per
    /// view, so that resolving every declared handle stays linear.
    constexpr std::size_t scanned_size = 16;

    /// Return the tables of \a view, creating them empty on first use.
    inline DependencyLookup&
    lookup(const ModelDependencyView& view) {
        std::unique_ptr<DependencyLookup>& tables = Access::lookup(view);
        if (!tables)
            tables = std::make_unique<DependencyLookup>();
        return *tables;
    }

    /// Whether the family of \a Ref of \a view declares authored \a index.
    template <class Ref>
    bool
    is_declared(const ModelDependencyView& view, std::uint32_t index) {
        using Family = VariableFamily<Ref>;
        const std::span<const std::uint32_t> declared = Family::declared(Access::dependencies(view));
        if (declared.size() <= scanned_size)
            return std::ranges::find(declared, index) != declared.end();
        constexpr std::size_t family = family_index(Family::type);
        PositionTable& table = lookup(view).declared[family];
        if (!table.built()) {
            // A repeated index is inserted once, so that probing stays short.
            PositionTable built(declared.size());
            for (std::size_t i = 0; i < declared.size(); i++)
                if (!built.any(declared[i], [](std::uint32_t) { return true; }))
                    built.insert(declared[i], static_cast<std::uint32_t>(i));
            table = std::move(built);
        }
        return table.any(index, [](std::uint32_t) { return true; });
    }

    /// Whether one of the origin ranges \a origins issued handle \a id of
    /// the family of \a Ref, as issued() decides.
    template <class Ref>
    bool
    is_issued(const ModelDependencyView& view, const Pool<OriginRange>& origins, std::uint64_t id) {
        constexpr ModelVariableType type = VariableFamily<Ref>::type;
        if (origins.size() <= scanned_size)
            return issued(origins, type, id);
        PositionTable& table = lookup(view).origins;
        if (!table.built()) {
            PositionTable built(origins.size());
            for (std::size_t i = 0; i < origins.size(); i++)
                built.insert(origins[i].origin, static_cast<std::uint32_t>(i));
            table = std::move(built);
        }
        return table.any(handle_origin(id), [&origins, id](std::uint32_t position) {
            return family_span(origins[position], type).contains(handle_index(id));
        });
    }

    /// Return the dependency \a variable, rejecting an undeclared handle.
    template <class Ref>
    VariableFamily<Ref>::Var
    dependency(const ModelDependencyView& view, const char* function, Ref variable) {
        using Family = VariableFamily<Ref>;
        const auto& handles = Access::runtime(*Access::space(view))->handles;
        const std::uint32_t index = handle_index(variable.id());
        if ((handles && !is_issued<Ref>(view, handles->origins, variable.id())) || !is_declared<Ref>(view, index))
            throw ModelInvalidHandle(qualified_function(view, function) + ": " + Family::noun +
                                     " handle was not declared");
        return dependency_var<Ref>(view, function, index);
    }

    /// Return the dependency \a selected by position or handle, rejecting an
    /// unassigned variable.
    template <class Ref, class Selector>
    VariableFamily<Ref>::Var
    assigned_dependency(const ModelDependencyView& view, const char* function, Selector selected) {
        const typename VariableFamily<Ref>::Var variable = dependency<Ref>(view, function, selected);
        if (!variable.assigned())
            throw ModelInvalidState(qualified_function(view, function) + ": " + VariableFamily<Ref>::noun +
                                    " variable is not assigned");
        return variable;
    }

    /// Return the view of \a count local indexes of \a indexes from \a first.
    inline std::span<const std::uint32_t>
    dependency_span(const Pool<std::uint32_t>& indexes, std::uint32_t first, std::uint32_t count) noexcept {
        return {count == 0 ? nullptr : indexes.data() + first, count};
    }

    /**
     * Return the declared dependencies of \a record.
     *
     * Each family's span addresses its index pool; output callbacks pass
     * their one shared pool for every family.
     */
    template <class Record>
    DependencySpans
    dependency_spans(const Record& record, const Pool<std::uint32_t>& integers, const Pool<std::uint32_t>& booleans
#ifdef GECODE_HAS_FLOAT_VARS
                     ,
                     const Pool<std::uint32_t>& floats
#endif
#ifdef GECODE_HAS_SET_VARS
                     ,
                     const Pool<std::uint32_t>& sets
#endif
                     ) noexcept {
        return {dependency_span(integers, record.int_first, record.int_count),
                dependency_span(booleans, record.bool_first, record.bool_count)
#ifdef GECODE_HAS_FLOAT_VARS
                    ,
                dependency_span(floats, record.float_first, record.float_count)
#endif
#ifdef GECODE_HAS_SET_VARS
                    ,
                dependency_span(sets, record.set_first, record.set_count)
#endif
        };
    }

    /// Mark in \a read the compiled variables of the authored \a dependencies
    /// that \a handles resolves, one flag pool per family.
    inline void
    mark_dependency_reads(const HandleMap& handles, const DependencySpans& dependencies, FamilyArray<BitPool>& read) {
        for_each_family([&handles, &dependencies, &read]<class F>(std::type_identity<F>) {
            BitPool& family = read[family_index<F>()];
            for (std::uint32_t index : F::declared(dependencies)) {
                const std::uint32_t local = lowered_index<F>(handles, index);
                if (local < family.size())
                    family.set(local, true);
            }
        });
    }

    /// Mark in \a read the compiled variables that rendering \a output reads,
    /// resolving callback dependencies through \a handles, which may be null.
    void mark_output_reads(const OutputStore& output, const HandleMap* handles, FamilyArray<BitPool>& read);

    /// Throw ModelInvalidState for \a function if \a space leaves its
    /// integer, lexicographic or float objective unassigned.
    void require_assigned_objective(const ModelSpace& space, const char* function);

    /**
     * \name Completion groups
     *
     * Add a group of variables that \a home does not branch on but that
     * ModelSpace::check_solution completes with the given selections, after the
     * groups added before it.
     */
    //@{
    void add_completion(ModelSpace& home, const IntVarArgs& ints, const BoolVarArgs& bools,
                        const TieBreak<IntVarBranch>& int_variables, const IntValBranch& int_values,
                        const BoolVarBranch& bool_variables, const BoolValBranch& bool_values);
#ifdef GECODE_HAS_SET_VARS
    void add_completion(ModelSpace& home, const SetVarArgs& sets, const TieBreak<SetVarBranch>& variables,
                        const SetValBranch& values);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    void add_completion(ModelSpace& home, const FloatVarArgs& floats, const TieBreak<FloatVarBranch>& variables,
                        const FloatValBranch& values);
#endif
    //@}

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
