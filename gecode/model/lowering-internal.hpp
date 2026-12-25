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
#ifndef GECODE_MODEL_LOWERING_INTERNAL_HPP
#define GECODE_MODEL_LOWERING_INTERNAL_HPP

#include <gecode/model/model-internal.hpp>
#include <gecode/model/runtime-internal.hpp>

#include <algorithm>
#include <cassert>
#include <cstdint>
#include <iterator>
#include <memory>
#include <variant>

/*
 * Lowering posts the compiled operations of a store into a ModelSpace.
 * ModelSpace::lower_store (lower.cpp) dispatches each operation to the
 * lower_* function of its kind; the functions are grouped by component
 * in the lower-*.cpp sources.
 */

namespace Gecode::ModelDetail {

    /// Return the set of the \a count ranges that \a bounds stores from
    /// \a first as consecutive minimum and maximum pairs.
    inline IntSet
    range_set(const Pool<int>& bounds, std::size_t first, int count) {
        assert(count >= 0 && first + 2 * static_cast<std::size_t>(count) <= bounds.size());
        return IntSet(reinterpret_cast<const int (*)[2]>(bounds.data() + first), count);
    }

    /**
     * The native objects of the branching object declarations of one root,
     * by record index. An entry that no declaration created keeps origin
     * zero, which no handle carries.
     */
    struct BranchObjects {
        struct Entry {
            std::uint32_t origin = 0;
            std::variant<IntAFC, BoolAFC, IntAction, BoolAction, IntCHB, BoolCHB> object;
        };
        Pool<Entry> entries;
    };

    /// The state of one ModelSpace::lower_store call.
    struct Lowering {
        ModelSpace& home;
        const CompiledStore& store;
        /// The compiled variables of \a home
        const IntVarArray& ints;
        const BoolVarArray& bools;
#ifdef GECODE_HAS_FLOAT_VARS
        const FloatVarArray& floats;
#endif
#ifdef GECODE_HAS_SET_VARS
        const SetVarArray& sets;
#endif
        /// The FlatZinc-seeded generator shared by random branchings, or null.
        const Rnd* random;
        /// Conflict bins by packing record; lower_packing writes, lower_packing_assign reads
        Pool<IntSet> packing_conflicts;
        /// The declared objects that the root keeps
        std::shared_ptr<BranchObjects> branch_objects;
        /// Propagators killed after the first root propagation
        PropagatorGroup root_only;
        /// Whether root_only has propagators
        bool has_root_only = false;
        Lowering(ModelSpace& home0, const CompiledStore& store0, const Rnd* random0)
            : home(home0), store(store0), ints(family_variables<IntFamily>(home0)),
              bools(family_variables<BoolFamily>(home0)),
#ifdef GECODE_HAS_FLOAT_VARS
              floats(family_variables<FloatFamily>(home0)),
#endif
#ifdef GECODE_HAS_SET_VARS
              sets(family_variables<SetFamily>(home0)),
#endif
              random(random0) {
        }
        /// Return integer variable \a x
        const IntVar&
        var(ModelIntIndex x) const noexcept {
            return ints[static_cast<int>(x.value())];
        }
        /// Return Boolean variable \a x
        const BoolVar&
        var(ModelBoolIndex x) const noexcept {
            return bools[static_cast<int>(x.value())];
        }
        /// Return \a home posting into root_only.
        Home
        root_only_home() {
            has_root_only = true;
            return root_only(home);
        }
    };

    /**
     * \name Lowering of one operation kind
     *
     * Each function posts the record at \a index of its kind.
     */
    //@{
    void lower_linear(Lowering& lowering, std::uint32_t index);
    void lower_reified(Lowering& lowering, std::uint32_t index);
    void lower_int_arithmetic(Lowering& lowering, std::uint32_t index);
    void lower_int_ite(Lowering& lowering, std::uint32_t index);
    void lower_int_factor(Lowering& lowering, std::uint32_t index);
    void lower_channel(Lowering& lowering, std::uint32_t index);
    void lower_array_channel(Lowering& lowering, std::uint32_t index);
    void lower_distinct(Lowering& lowering, std::uint32_t index);
    void lower_int_global(Lowering& lowering, std::uint32_t index);
    void lower_count_global(Lowering& lowering, std::uint32_t index);
    void lower_order(Lowering& lowering, std::uint32_t index);
    void lower_extrema(Lowering& lowering, std::uint32_t index);
    void lower_distance(Lowering& lowering, std::uint32_t index);

    void lower_bool_linear(Lowering& lowering, std::uint32_t index);
    void lower_bool_relation(Lowering& lowering, std::uint32_t index);
    void lower_bool_connective(Lowering& lowering, std::uint32_t index);
    void lower_bool_aggregate(Lowering& lowering, std::uint32_t index);
    void lower_clause(Lowering& lowering, std::uint32_t index);

    /// Return the constant array that lowering preparation built for
    /// record \a index of the payload table \a table.
    inline const IntSharedArray&
    prepared_array(const Lowering& lowering, Pool<std::uint32_t> LoweringPayloads::* table, std::uint32_t index) {
        const LoweringPayloads& payloads = *lowering.store.artifact.payloads;
        const std::uint32_t payload = LoweringPayloads::payload(payloads.*table, index);
        assert(payload < payloads.arrays.size());
        return payloads.arrays[payload];
    }

    void lower_element(Lowering& lowering, std::uint32_t index);
    void lower_element2d(Lowering& lowering, std::uint32_t index);
    void lower_table(Lowering& lowering, std::uint32_t index);
    void lower_extensional(Lowering& lowering, std::uint32_t index);
    void lower_cost_regular(Lowering& lowering, std::uint32_t index);

    void lower_cumulative_scheduling(Lowering& lowering, std::uint32_t index);
    void lower_unary_scheduling(Lowering& lowering, std::uint32_t index);
    void lower_packing(Lowering& lowering, std::uint32_t index);
    void lower_packing_assign(Lowering& lowering, std::uint32_t index);

#ifdef GECODE_HAS_FLOAT_VARS
    void lower_float_channel(Lowering& lowering, std::uint32_t index);
    void lower_float_relation(Lowering& lowering, std::uint32_t index);
    void lower_float_linear(Lowering& lowering, std::uint32_t index);
    void lower_float_arithmetic(Lowering& lowering, std::uint32_t index);
    void lower_float_array(Lowering& lowering, std::uint32_t index);
    void lower_float_order(Lowering& lowering, std::uint32_t index);
    void lower_float_branch(Lowering& lowering, std::uint32_t index);
#endif

#ifdef GECODE_HAS_SET_VARS
    void lower_set(Lowering& lowering, std::uint32_t index);
    void lower_set_array(Lowering& lowering, std::uint32_t index);
    void lower_set_channel(Lowering& lowering, std::uint32_t index);
    void lower_set_branch(Lowering& lowering, std::uint32_t index);
    /// Post the set ordering \a record, which lower_order dispatches.
    void lower_set_order(Lowering& lowering, const OrderRecord& record);
#endif
    //@}

    /**
     * \name Branching state shared by the branch lowerings
     */
    //@{
    /**
     * The selector states of one branch record, read in recording order.
     * The shared FlatZinc generator, when given, replaces every generator.
     */
    class BranchStateCursor {
    public:
        /// Read the states of \a states from index \a first on.
        BranchStateCursor(const BranchStateStore* states, std::uint32_t first, const Rnd* shared_random) noexcept
            : _states(states), _next(first), _shared_random(shared_random) {}
        /// Return the next state's decay.
        double
        decay() noexcept {
            return next().decay;
        }
        /// Return a copy of the next state's generator.
        Rnd
        generator() noexcept {
            const Rnd& random = next().random;
            return _shared_random ? *_shared_random : random;
        }

    private:
        const BranchSelectorState&
        next() noexcept {
            assert(_states && _next < _states->selectors.size());
            return _states->selectors[_next++];
        }
        const BranchStateStore* _states;
        std::uint32_t _next;
        const Rnd* _shared_random;
    };

    /**
     * Return the functions of branch record \a record of the family of
     * \a Var in \a s; a record without functions has empty ones.
     */
    template <class Var>
    const BranchFunctions<Var>&
    lowered_branch_functions(const CompiledStore& s, std::uint32_t record) {
        static const BranchFunctions<Var> none;
        const BranchFunctions<Var>* functions = branch_functions<Var>(s, record);
        return functions ? *functions : none;
    }

    /// Return the native symmetries of \a b over the lowered branch \a variables.
    template <class VarArgs>
    Symmetries
    native_symmetries(const BranchSymmetries& b, const VarArgs& variables) {
        Symmetries result;
        for (const BranchSymmetries::Symmetry& symmetry : b.symmetries) {
            const int count = static_cast<int>(symmetry.count);
            const int* entries = b.entries.data() + symmetry.first;
            const int ss = static_cast<int>(symmetry.sequence_size);
            switch (symmetry.kind) {
            case BranchSymmetryKind::Variables:
            case BranchSymmetryKind::VariableSequences: {
                VarArgs x(count);
                for (int i = 0; i < count; i++)
                    x[i] = variables[entries[i]];
                result << (symmetry.kind == BranchSymmetryKind::Variables ? variable_symmetry(x)
                                                                          : variable_sequence_symmetry(x, ss));
                break;
            }
            case BranchSymmetryKind::Values:
                result << value_symmetry(range_set(b.entries, symmetry.first, count / 2));
                break;
            case BranchSymmetryKind::ValueSequences:
                result << value_sequence_symmetry(IntArgs(count, entries), ss);
                break;
            }
        }
        return result;
    }

    /**
     * Decode the native variable selector \a selection of \a VarBranch with
     * merit function \a merit and tiebreak limit \a tbl. A random selector
     * takes no limit, as natively.
     */
    template <class VarBranch>
    VarBranch
    decode_var_selector(unsigned char selection, BranchStateCursor& states,
                        const typename VarBranch::MeritFunction& merit, const BranchTbl& tbl) {
        const auto select = static_cast<VarBranch::Select>(selection);
        switch (variable_selection_state(selection)) {
        case BranchStateKind::Seed:
            return VarBranch(states.generator());
        case BranchStateKind::Decay:
            return VarBranch(select, states.decay(), tbl);
        default:
            return is_merit_selection(selection) ? VarBranch(select, merit, tbl) : VarBranch(select, tbl);
        }
    }

    /// Decode the first \a count variable selections of \a selections with
    /// their functions in \a functions.
    template <class VarBranch, class Var>
    TieBreak<VarBranch>
    decode_var_branch(const unsigned char (&selections)[max_tiebreak_selectors], unsigned int count,
                      BranchStateCursor& states, const BranchFunctions<Var>& functions) {
        TieBreak<VarBranch> branches;
        VarBranch* slots[] = {&branches.a, &branches.b, &branches.c, &branches.d};
        static_assert(std::size(slots) == max_tiebreak_selectors);
        assert(count <= max_tiebreak_selectors);
        for (unsigned int i = 0; i < count; i++)
            *slots[i] = decode_var_selector<VarBranch>(selections[i], states, functions.merits[i], functions.tbls[i]);
        if (functions.last_conflict > 0)
            branches.a.last_conflict(functions.last_conflict);
        return branches;
    }

    /**
     * Decode the value selector \a select of \a ValBranch, which keeps
     * \a state, with the value and commit functions and the solution
     * values of \a functions.
     */
    template <class ValBranch, class Var>
    ValBranch
    decode_value_selector(typename ValBranch::Select select, BranchStateKind state, BranchStateCursor& states,
                          const BranchFunctions<Var>& functions) {
        if constexpr (requires(const ValBranch& v) { v.solution_values(); }) {
            if (is_solution_selection(select)) {
                assert(functions.solution_values);
                return ValBranch(functions.solution_values,
                                 decode_value_selector<ValBranch>(solution_fallback(select), state, states, functions));
            }
        }
        if (select == ValBranch::SEL_VAL_COMMIT)
            return ValBranch(functions.value, functions.commit);
        return state == BranchStateKind::Seed ? ValBranch(states.generator()) : ValBranch(select);
    }

    /// Decode the integer assignment \a selection, which keeps no generator.
    IntAssign decode_int_assign(unsigned char selection);
    //@}

    /// Return the relation that holds after swapping the operands of
    /// \a relation.
    inline IntRelType
    inverse_relation(IntRelType relation) {
        switch (relation) {
        case IRT_EQ:
            return IRT_EQ;
        case IRT_NQ:
            return IRT_NQ;
        case IRT_LQ:
            return IRT_GQ;
        case IRT_LT:
            return IRT_GR;
        case IRT_GQ:
            return IRT_LQ;
        case IRT_GR:
            return IRT_LT;
        default:
            GECODE_NEVER;
            return relation;
        }
    }

    /// Return the relation that holds exactly when \a relation does not.
    inline IntRelType
    complement_relation(IntRelType relation) {
        switch (relation) {
        case IRT_EQ:
            return IRT_NQ;
        case IRT_NQ:
            return IRT_EQ;
        case IRT_LQ:
            return IRT_GR;
        case IRT_LT:
            return IRT_GQ;
        case IRT_GQ:
            return IRT_LT;
        case IRT_GR:
            return IRT_LQ;
        default:
            GECODE_NEVER;
            return relation;
        }
    }

#if defined(GECODE_HAS_SET_VARS) || defined(GECODE_HAS_FLOAT_VARS)
    /// Whether a lexicographic order admits equal sequences.
    enum class LexOrder { Strict, NonStrict };

    /**
     * Post \a x before \a y in lexicographic order with relations \a less
     * and \a equal: some prefix of equal entries precedes a smaller entry,
     * or a non-strict prefix covers the shorter sequence.
     */
    template <class VarArgs, class RelType>
    void
    post_lex(Space& home, const VarArgs& x, const VarArgs& y, LexOrder order, RelType less, RelType equal,
             IntPropLevel ipl) {
        const int n = std::min(x.size(), y.size());
        const bool accept = x.size() < y.size() || (x.size() == y.size() && order == LexOrder::NonStrict);
        if (n == 0 && !accept) {
            home.fail();
            return;
        }
        BoolVar prefix(home, 1, 1);
        BoolVarArgs terms(n + (accept ? 1 : 0));
        for (int i = 0; i < n; i++) {
            BoolVar is_less(home, 0, 1), is_equal(home, 0, 1), next(home, 0, 1);
            terms[i] = BoolVar(home, 0, 1);
            rel(home, x[i], less, y[i], Reify(is_less, RM_EQV));
            rel(home, prefix, BOT_AND, is_less, terms[i]);
            rel(home, x[i], equal, y[i], Reify(is_equal, RM_EQV));
            rel(home, prefix, BOT_AND, is_equal, next);
            prefix = next;
        }
        if (accept)
            terms[n] = prefix;
        rel(home, BOT_OR, terms, 1, ipl);
    }
#endif

} // namespace Gecode::ModelDetail

#endif

// STATISTICS: model-any
