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
#include <algorithm>
#include <gecode/model.hh>
#include <gecode/model/records/table.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <climits>
#include <iterator>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <utility>
#include <vector>

namespace Test::Model {

    using namespace Gecode;
    using ModelSupport::check;
    using ModelSupport::Inspector;

    using PreserveOptionCompile = CompiledModel (Gecode::Model::*)(const ModelCompileOptions&) const&;
    using ConsumeOptionCompile = CompiledModel (Gecode::Model::*)(const ModelCompileOptions&) &&;
    static_assert(std::is_convertible_v<ModelCompileLevel, ModelCompileOptions>,
                  "a level must select its preset options");
    static_assert(std::is_same_v<decltype(std::declval<const Gecode::Model&>().compile()), CompiledModel>,
                  "missing preserving Basic compile");
    static_assert(
        std::is_same_v<decltype(std::declval<Gecode::Model>().compile(ModelCompileLevel::Advanced)), CompiledModel>,
        "missing consuming level compile");
    static_assert(
        std::is_same_v<decltype(static_cast<PreserveOptionCompile>(&Gecode::Model::compile)), PreserveOptionCompile>,
        "missing preserving option compile overload");
    static_assert(
        std::is_same_v<decltype(static_cast<ConsumeOptionCompile>(&Gecode::Model::compile)), ConsumeOptionCompile>,
        "missing consuming option compile overload");
    static_assert(std::is_convertible_v<IntRef, Gecode::Model::IntExpr>, "integer references must form expressions");
    static_assert(std::is_convertible_v<IntAux, Gecode::Model::IntExpr>, "integer auxiliaries must form expressions");
    static_assert(!std::is_convertible_v<IntAux, IntRef> && !std::is_convertible_v<Gecode::Model::IntExpr, IntRef>,
                  "only retained handles can be read from a solution");
    template <class T, class = void>
    struct HasIntegerReadback : std::false_type {};
    template <class T>
    struct HasIntegerReadback<T, std::void_t<decltype(std::declval<ModelSpace&>().var(std::declval<T>()))>>
        : std::true_type {};
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(!HasIntegerReadback<IntAux>::value && !HasIntegerReadback<Gecode::Model::IntExpr>::value,
                  "auxiliaries and expressions cannot be read from a solution");
    template <class T, class = void>
    struct HasIntegerOutput : std::false_type {};
    template <class T>
    struct HasIntegerOutput<T, std::void_t<decltype(output(std::declval<Gecode::Model&>(), std::declval<T>()))>>
        : std::true_type {};
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(!HasIntegerOutput<IntAux>::value && !HasIntegerOutput<Gecode::Model::IntExpr>::value,
                  "auxiliaries and expressions cannot be output declarations");
    [[maybe_unused]] static void
    aux_posting_api_calls(Gecode::Model& model, const TupleSet& tuples, const DFA& dfa, const IntArgs& durations,
                          const IntArgs& costs, Gecode::Model::Reify reification,
                          const ModelPropagatorCallback& propagator, ModelBrancherCallback brancher) {
        auto retained = model.int_vars(4, 0, 3);
        auto auxiliary = model.int_auxs(4, 0, 3);
        auto matrix = model.matrix(retained, 2, 2);
        auto presences = model.bool_auxs(4);
        std::vector<Gecode::Model::IntExpr> mixed{retained[0], auxiliary[0], retained[1], auxiliary[1]};
        std::vector<Gecode::Model::BoolExpr> optional{presences[0], presences[1], presences[2], presences[3]};
        extensional(model, auxiliary, tuples);
        extensional(model, mixed, tuples, reification);
        extensional(model, matrix.row(0), tuples);
        extensional(model, auxiliary, dfa);
        extensional(model, mixed, dfa);
        extensional(model, matrix.row(0), dfa);
        unary(model, auxiliary, durations);
        unary(model, mixed, durations, optional);
        unary(model, retained, durations, presences);
        unary(model, matrix.row(0), durations);
        circuit(model, auxiliary);
        circuit(model, costs, auxiliary, auxiliary[0]);
        circuit(model, costs, 1, mixed, auxiliary[0]);
        circuit(model, costs, auxiliary, std::vector<IntAux>{auxiliary[0], auxiliary[1]}, auxiliary[2]);
        circuit(model, costs, 1, mixed, std::vector<Gecode::Model::IntExpr>{retained[2], auxiliary[3]}, auxiliary[2]);
        circuit(model, costs, retained, auxiliary, auxiliary[2]);
        circuit(model, costs, 1, std::vector<IntRef>{retained[0], retained[1]}, matrix.row(0), auxiliary[2]);
        post(model, "int-bool", {{auxiliary[0]}, {presences[0]}}, propagator);
#ifdef GECODE_HAS_FLOAT_VARS
        auto floating = model.float_aux(0.0, 1.0);
        post(model, "int-bool-float", {{auxiliary[0]}, {presences[0]}, {floating}}, propagator);
#endif
#ifdef GECODE_HAS_SET_VARS
        auto set = model.set_aux(0, 1);
        ModelDependencies set_dependencies;
        set_dependencies.integers = {auxiliary[0]};
        set_dependencies.booleans = {presences[0]};
        set_dependencies.sets = {set};
        branch(model, "int-bool-set", set_dependencies, std::move(brancher));
#endif
#if defined(GECODE_HAS_FLOAT_VARS) && defined(GECODE_HAS_SET_VARS)
        post(model, "mixed-expressions",
             {{retained[0], auxiliary[0]},
              {model.bool_var(), presences[0]},
              {model.float_var(0.0, 1.0), floating},
              {model.set_var(0, 1), set}},
             propagator);
#endif
    }
    using IntExprArgs = Gecode::Model::IntExprArgs;
    using BoolExprArgs = Gecode::Model::BoolExprArgs;
    template <class From, class To>
    constexpr bool converts = std::is_convertible_v<From, To>;
    static_assert(converts<std::vector<IntRef>, IntExprArgs> && converts<std::vector<IntAux>, IntExprArgs> &&
                      converts<std::vector<Gecode::Model::IntExpr>, IntExprArgs> &&
                      converts<IntRefArray, IntExprArgs> && converts<IntAuxArray, IntExprArgs> &&
                      converts<IntRefMatrix, IntExprArgs> && converts<IntAuxMatrix, IntExprArgs>,
                  "every integer collection form must convert to IntExprArgs");
    static_assert(converts<std::vector<BoolRef>, BoolExprArgs> && converts<std::vector<BoolAux>, BoolExprArgs> &&
                      converts<std::vector<Gecode::Model::BoolExpr>, BoolExprArgs> &&
                      converts<std::initializer_list<Gecode::Model::BoolExpr>, BoolExprArgs> &&
                      converts<BoolRefArray, BoolExprArgs> && converts<BoolAuxArray, BoolExprArgs> &&
                      converts<BoolRefMatrix, BoolExprArgs> && converts<BoolAuxMatrix, BoolExprArgs>,
                  "every Boolean collection form must convert to BoolExprArgs");
    static_assert(!converts<IntRef, IntExprArgs> && !converts<IntArgs, IntExprArgs> &&
                      !converts<BoolRefArray, IntExprArgs> && !converts<IntRefArray, BoolExprArgs> &&
                      !converts<BoolRef, BoolExprArgs>,
                  "single handles, constants and other families must not "
                  "convert, or collection shapes become ambiguous");
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(std::is_same_v<decltype(std::declval<IntExprArgs&>().slice(0)), IntExprArgs> &&
                      std::is_same_v<decltype(std::declval<const IntExprArgs&>() + std::declval<const IntExprArgs&>()),
                                     IntExprArgs> &&
                      std::is_same_v<decltype(std::declval<BoolExprArgs&>().slice(0)), BoolExprArgs>,
                  "argument array operations must keep the Model array type");
#ifdef GECODE_HAS_SET_VARS
    static_assert(converts<std::vector<SetRef>, Gecode::Model::SetExprArgs> &&
                      converts<std::vector<SetAux>, Gecode::Model::SetExprArgs> &&
                      converts<std::vector<Gecode::Model::SetExpr>, Gecode::Model::SetExprArgs> &&
                      converts<SetRefArray, Gecode::Model::SetExprArgs> &&
                      converts<SetAuxArray, Gecode::Model::SetExprArgs> &&
                      converts<SetRefMatrix, Gecode::Model::SetExprArgs> &&
                      converts<SetAuxMatrix, Gecode::Model::SetExprArgs> &&
                      !converts<SetRef, Gecode::Model::SetExprArgs>,
                  "every set collection form must convert to SetExprArgs");
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    static_assert(converts<std::vector<FloatRef>, Gecode::Model::FloatExprArgs> &&
                      converts<std::vector<FloatAux>, Gecode::Model::FloatExprArgs> &&
                      converts<std::vector<Gecode::Model::FloatExpr>, Gecode::Model::FloatExprArgs> &&
                      converts<FloatRefArray, Gecode::Model::FloatExprArgs> &&
                      converts<FloatAuxArray, Gecode::Model::FloatExprArgs> &&
                      converts<FloatRefMatrix, Gecode::Model::FloatExprArgs> &&
                      converts<FloatAuxMatrix, Gecode::Model::FloatExprArgs> &&
                      !converts<FloatRef, Gecode::Model::FloatExprArgs>,
                  "every float collection form must convert to FloatExprArgs");
#endif
    using IntRefArgs = Gecode::Model::IntRefArgs;
    using BoolRefArgs = Gecode::Model::BoolRefArgs;
    static_assert(converts<std::vector<IntRef>, IntRefArgs> && converts<std::initializer_list<IntRef>, IntRefArgs> &&
                      converts<IntRefArray, IntRefArgs> && converts<IntRefMatrix, IntRefArgs>,
                  "every retained integer selection must convert to IntRefArgs");
    static_assert(!converts<IntAuxArray, IntRefArgs> && !converts<IntAuxMatrix, IntRefArgs> &&
                      !converts<std::vector<IntAux>, IntRefArgs> &&
                      !converts<std::vector<Gecode::Model::IntExpr>, IntRefArgs> &&
                      !converts<IntExprArgs, IntRefArgs> && !converts<std::initializer_list<IntAux>, IntRefArgs> &&
                      !converts<std::initializer_list<Gecode::Model::IntExpr>, IntRefArgs> &&
                      !converts<IntRef, IntRefArgs> && !converts<BoolRefArray, IntRefArgs> &&
                      !converts<int, IntRefArgs>,
                  "auxiliaries, expressions, single handles and other families "
                  "must not reach integer readback");
    static_assert(converts<std::vector<BoolRef>, BoolRefArgs> &&
                      converts<std::initializer_list<BoolRef>, BoolRefArgs> && converts<BoolRefArray, BoolRefArgs> &&
                      converts<BoolRefMatrix, BoolRefArgs>,
                  "every retained Boolean selection must convert to BoolRefArgs");
    static_assert(!converts<BoolAuxArray, BoolRefArgs> && !converts<BoolAuxMatrix, BoolRefArgs> &&
                      !converts<std::vector<BoolAux>, BoolRefArgs> &&
                      !converts<std::vector<Gecode::Model::BoolExpr>, BoolRefArgs> &&
                      !converts<BoolExprArgs, BoolRefArgs> && !converts<std::initializer_list<BoolAux>, BoolRefArgs> &&
                      !converts<std::initializer_list<Gecode::Model::BoolExpr>, BoolRefArgs> &&
                      !converts<BoolRef, BoolRefArgs> && !converts<IntRefArray, BoolRefArgs> &&
                      !converts<int, BoolRefArgs>,
                  "auxiliaries, expressions, single handles and other families "
                  "must not reach Boolean readback");
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(std::is_same_v<decltype(std::declval<IntRefArgs&>().slice(0)), IntRefArgs> &&
                      std::is_same_v<decltype(std::declval<const IntRefArgs&>() + std::declval<const IntRefArgs&>()),
                                     IntRefArgs> &&
                      std::is_same_v<decltype(std::declval<BoolRefArgs&>().slice(0)), BoolRefArgs>,
                  "reference array operations must keep the Model array type");
    template <class T, class = void>
    struct HasIntValues : std::false_type {};
    template <class T>
    struct HasIntValues<T, std::void_t<decltype(std::declval<const ModelSpace&>().values(std::declval<T>()))>>
        : std::true_type {};
    template <class T, class = void>
    struct HasBoolValues : std::false_type {};
    template <class T>
    struct HasBoolValues<T, std::void_t<decltype(std::declval<const ModelSpace&>().values(std::declval<T>()))>>
        : std::true_type {};
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(HasIntValues<std::vector<IntRef>>::value && HasIntValues<IntRefArray>::value &&
                      HasIntValues<IntRefMatrix>::value && HasIntValues<IntRefArgs>::value &&
                      !HasIntValues<IntAuxArray>::value && !HasIntValues<std::vector<IntAux>>::value &&
                      !HasIntValues<std::vector<Gecode::Model::IntExpr>>::value && !HasIntValues<IntExprArgs>::value &&
                      !HasIntValues<IntAux>::value,
                  "integer readback takes only retained references");
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(HasBoolValues<std::vector<BoolRef>>::value && HasBoolValues<BoolRefArray>::value &&
                      HasBoolValues<BoolRefMatrix>::value && HasBoolValues<BoolRefArgs>::value &&
                      !HasBoolValues<BoolAuxArray>::value && !HasBoolValues<std::vector<BoolAux>>::value &&
                      !HasBoolValues<std::vector<Gecode::Model::BoolExpr>>::value &&
                      !HasBoolValues<BoolExprArgs>::value && !HasBoolValues<BoolAux>::value,
                  "Boolean readback takes only retained references");
#ifdef GECODE_HAS_SET_VARS
    using SetRefArgs = Gecode::Model::SetRefArgs;
    static_assert(converts<std::vector<SetRef>, SetRefArgs> && converts<std::initializer_list<SetRef>, SetRefArgs> &&
                      converts<SetRefArray, SetRefArgs> && converts<SetRefMatrix, SetRefArgs> &&
                      !converts<SetAuxArray, SetRefArgs> && !converts<std::vector<SetAux>, SetRefArgs> &&
                      !converts<std::vector<Gecode::Model::SetExpr>, SetRefArgs> &&
                      !converts<Gecode::Model::SetExprArgs, SetRefArgs> && !converts<SetRef, SetRefArgs> &&
                      !converts<IntRefArray, SetRefArgs>,
                  "only retained set selections convert to SetRefArgs");
    template <class T, class = void>
    struct HasSetValues : std::false_type {};
    template <class T>
    struct HasSetValues<T, std::void_t<decltype(std::declval<const ModelSpace&>().values(std::declval<T>()))>>
        : std::true_type {};
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(HasSetValues<std::vector<SetRef>>::value && HasSetValues<SetRefArray>::value &&
                      HasSetValues<SetRefMatrix>::value && !HasSetValues<SetAuxArray>::value &&
                      !HasSetValues<std::vector<SetAux>>::value &&
                      !HasSetValues<std::vector<Gecode::Model::SetExpr>>::value && !HasSetValues<SetAux>::value,
                  "set readback takes only retained references");
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    using FloatRefArgs = Gecode::Model::FloatRefArgs;
    static_assert(converts<std::vector<FloatRef>, FloatRefArgs> &&
                      converts<std::initializer_list<FloatRef>, FloatRefArgs> &&
                      converts<FloatRefArray, FloatRefArgs> && converts<FloatRefMatrix, FloatRefArgs> &&
                      !converts<FloatAuxArray, FloatRefArgs> && !converts<std::vector<FloatAux>, FloatRefArgs> &&
                      !converts<std::vector<Gecode::Model::FloatExpr>, FloatRefArgs> &&
                      !converts<Gecode::Model::FloatExprArgs, FloatRefArgs> && !converts<FloatRef, FloatRefArgs> &&
                      !converts<IntRefArray, FloatRefArgs>,
                  "only retained float selections convert to FloatRefArgs");
    template <class T, class = void>
    struct HasFloatValues : std::false_type {};
    template <class T>
    struct HasFloatValues<T, std::void_t<decltype(std::declval<const ModelSpace&>().values(std::declval<T>()))>>
        : std::true_type {};
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(HasFloatValues<std::vector<FloatRef>>::value && HasFloatValues<FloatRefArray>::value &&
                      HasFloatValues<FloatRefMatrix>::value && !HasFloatValues<FloatAuxArray>::value &&
                      !HasFloatValues<std::vector<FloatAux>>::value &&
                      !HasFloatValues<std::vector<Gecode::Model::FloatExpr>>::value && !HasFloatValues<FloatAux>::value,
                  "float readback takes only retained references");
#endif
    /// Branch, assign and optimize over one integer collection form.
    template <class Variables>
    static void
    int_runtime_shapes(Gecode::Model& model, const Variables& variables) {
        branch(model, variables, INT_VAR_NONE(), INT_VAL_MIN());
        branch(model, variables, tiebreak(INT_VAR_SIZE_MIN(), INT_VAR_DEGREE_MAX()), INT_VAL_MAX());
        assign(model, variables, INT_VAR_NONE(), INT_ASSIGN_MIN());
        minimize(model, variables);
        maximize(model, variables);
    }
    /// Branch over one Boolean collection form.
    template <class Variables>
    static void
    bool_runtime_shapes(Gecode::Model& model, const Variables& variables) {
        branch(model, variables, BOOL_VAR_NONE(), BOOL_VAL_MIN());
    }
    /// Read one integer selection form.
    template <class Variables>
    static void
    int_readback_shapes(Gecode::Model& model, const ModelSpace& space, const Variables& variables) {
        (void)space.values(variables);
        restart_relax(model, variables);
    }
#ifdef GECODE_HAS_SET_VARS
    /// Post, branch on and read one set matrix selection through SetExprArgs
    /// and SetRefArgs.
    static void
    set_matrix_shapes(Gecode::Model& model, const ModelSpace& space, const SetRefMatrix& selection) {
        rel(model, selection, SRT_SUB);
        rel(model, SOT_UNION, selection, selection[0]);
        distinct(model, selection);
        (void)set_union(selection);
        branch(model, selection, SET_VAR_NONE(), SET_VAL_MIN_INC());
        (void)Gecode::Model::SetExprArgs(selection);
        (void)space.values(selection);
        (void)space.values(Gecode::Model::SetRefArgs(selection));
    }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
    /// Post, branch on and read one float matrix selection through
    /// FloatExprArgs and FloatRefArgs.
    static void
    float_matrix_shapes(Gecode::Model& model, const ModelSpace& space, const FloatRefMatrix& selection) {
        rel(model, selection, FRT_LQ);
        linear(model, FloatValArgs::create(static_cast<int>(selection.size()), 1.0, 0), selection, FRT_LQ, 1.0);
        (void)sum(selection);
        max(model, selection, selection[0]);
        branch(model, selection, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
        (void)Gecode::Model::FloatExprArgs(selection);
        (void)space.values(selection);
        (void)space.values(Gecode::Model::FloatRefArgs(selection));
    }
#endif
    /// Each call must resolve to exactly one shape; ambiguity fails to compile.
    [[maybe_unused]] static void
    runtime_argument_array_calls(Gecode::Model& model, const ModelSpace& space) {
        auto references = model.int_vars(4, 0, 3);
        auto auxiliaries = model.int_auxs(4, 0, 3);
        auto grid = model.matrix(references, 2, 2);
        IntRef x = references[0];
        IntRef y = references[1];
        IntAux aux = auxiliaries[0];
        int_runtime_shapes(model, references);
        int_runtime_shapes(model, auxiliaries);
        int_runtime_shapes(model, grid);
        int_runtime_shapes(model, grid.row(0));
        int_runtime_shapes(model, std::vector<IntRef>{x, y});
        int_runtime_shapes(model, std::vector<IntAux>{aux});
        int_runtime_shapes(model, std::vector<Gecode::Model::IntExpr>{x, aux});
        int_runtime_shapes(model, IntExprArgs{x, aux});
        branch(model, {x}, INT_VAR_NONE(), INT_VAL_MIN());
        branch(model, {x, y}, INT_VAR_NONE(), INT_VAL_MIN());
        branch(model, {x, aux}, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
        branch(model, {x, aux}, tiebreak(INT_VAR_SIZE_MIN(), INT_VAR_DEGREE_MAX()), INT_VAL_MIN());
        assign(model, {x, aux}, INT_VAR_NONE(), INT_ASSIGN_MAX());
        assign(model, x, INT_ASSIGN_MIN());
        assign(model, aux, INT_ASSIGN_MED());
        minimize(model, x);
        minimize(model, aux);
        maximize(model, x + y);
        minimize(model, 0);
        minimize(model, {x, y});
        maximize(model, {x + 1, aux});

        auto flags = model.bool_vars(4);
        auto helpers = model.bool_auxs(4);
        auto board = model.matrix(flags, 2, 2);
        BoolRef b = flags[0];
        BoolAux helper = helpers[0];
        bool_runtime_shapes(model, flags);
        bool_runtime_shapes(model, helpers);
        bool_runtime_shapes(model, board);
        bool_runtime_shapes(model, board.column(1));
        bool_runtime_shapes(model, std::vector<BoolRef>{b});
        bool_runtime_shapes(model, std::vector<BoolAux>{helper});
        bool_runtime_shapes(model, std::vector<Gecode::Model::BoolExpr>{b, helper});
        branch(model, {b}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
        branch(model, {b, helper}, BOOL_VAR_NONE(), BOOL_VAL_MAX());

        int_readback_shapes(model, space, references);
        int_readback_shapes(model, space, grid);
        int_readback_shapes(model, space, grid.slice(0, 1, 0, 2));
        int_readback_shapes(model, space, std::vector<IntRef>{x, y, x});
        (void)space.values({x});
        (void)space.values({y, x, y});
        restart_relax(model, {x, y});
        (void)space.values(flags);
        (void)space.values(board.row(1));
        (void)space.values(std::vector<BoolRef>{b});
        (void)space.values({b, b});
#ifdef GECODE_HAS_FLOAT_VARS
        auto reals = model.float_vars(2, 0.0, 1.0);
        auto real_helpers = model.float_auxs(2, 0.0, 1.0);
        FloatRef f = reals[0];
        FloatAux real_helper = real_helpers[0];
        branch(model, reals, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
        branch(model, real_helpers, FLOAT_VAR_SIZE_MIN(), FLOAT_VAL_SPLIT_MAX());
        branch(model, std::vector<FloatRef>{f}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
        branch(model, std::vector<FloatAux>{real_helper}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
        branch(model, {f}, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
        branch(model, {f, real_helper}, tiebreak(FLOAT_VAR_SIZE_MIN(), FLOAT_VAR_DEGREE_MAX()), FLOAT_VAL_SPLIT_MIN());
        minimize(model, f);
        maximize(model, real_helper);
        (void)space.values(reals);
        (void)space.values(std::vector<FloatRef>{f});
        (void)space.values({f, f});
        auto real_grid = model.matrix(model.float_vars(4, 0.0, 1.0), 2, 2);
        float_matrix_shapes(model, space, real_grid);
        float_matrix_shapes(model, space, real_grid.row(0));
        float_matrix_shapes(model, space, real_grid.column(1));
        float_matrix_shapes(model, space, real_grid.slice(0, 1, 0, 2));
#endif
#ifdef GECODE_HAS_SET_VARS
        auto sets = model.set_vars(2, IntSet::empty, IntSet(0, 3));
        auto set_helpers = model.set_auxs(2, IntSet::empty, IntSet(0, 3));
        SetRef s = sets[0];
        SetAux set_helper = set_helpers[0];
        branch(model, sets, SET_VAR_NONE(), SET_VAL_MIN_INC());
        branch(model, set_helpers, SET_VAR_NONE(), SET_VAL_MIN_INC());
        branch(model, std::vector<SetRef>{s}, SET_VAR_NONE(), SET_VAL_MIN_INC());
        branch(model, std::vector<SetAux>{set_helper}, SET_VAR_NONE(), SET_VAL_MIN_INC());
        branch(model, {s}, SET_VAR_NONE(), SET_VAL_MIN_INC());
        branch(model, {s, set_helper}, SET_VAR_SIZE_MIN(), SET_VAL_MAX_EXC());
        (void)space.values(sets);
        (void)space.values(std::vector<SetRef>{s});
        (void)space.values({s, s});
        auto set_grid = model.matrix(model.set_vars(4, IntSet::empty, IntSet(0, 3)), 2, 2);
        set_matrix_shapes(model, space, set_grid);
        set_matrix_shapes(model, space, set_grid.row(0));
        set_matrix_shapes(model, space, set_grid.column(1));
        set_matrix_shapes(model, space, set_grid.slice(0, 1, 0, 2));
#endif
    }

    namespace {
        /// Operands of the compile-time argument-shape checks. Each *_calls
        /// member checks one argument family. Every call must resolve to
        /// exactly one shape; ambiguity fails to compile.
        struct ArgumentShapes {
            Gecode::Model& model;
            Gecode::Model::Reify reification;
            IntRefArray references;
            IntAuxArray auxiliaries;
            IntRefMatrix grid;
            IntRef total;
            IntAux auxiliary_total;
            BoolRefArray flags;
            BoolAuxArray helpers;
            BoolRefMatrix board;
            BoolRef result;
            const DFA dfa;
            TupleSet tuples;
            const IntSetArgs cardinalities;
            const IntArgs cover;
            const IntArgs from, to, edge_weights;

            ArgumentShapes(Gecode::Model& model0, Gecode::Model::Reify reification0)
                : model(model0), reification(reification0), references(model.int_vars(4, 0, 3)),
                  auxiliaries(model.int_auxs(4, 0, 3)), grid(model.matrix(references, 2, 2)),
                  total(model.int_var(0, 12)), auxiliary_total(model.int_aux(0, 12)), flags(model.bool_vars(4)),
                  helpers(model.bool_auxs(4)), board(model.matrix(flags, 2, 2)), result(model.bool_var()),
                  dfa(0, {{0, 0, 0}, {0, 1, 0}}, {0}), tuples(2), cardinalities{IntSet(0, 2), IntSet(0, 2)},
                  cover({0, 1}), from({0, 1}), to({1, 0}), edge_weights({1, 2}) {
                tuples.add({0, 1}).finalize();
            }

            /// Post linear, distinct and relation constraints over integer \a terms.
            template <class Terms>
            void
            integer_shapes(const Terms& terms) {
                const IntArgs weights = IntArgs::create(static_cast<int>(terms.size()), 1, 0);
                linear(model, weights, terms, IRT_EQ, 3);
                linear(model, weights, terms, IRT_EQ, 3, reification, IPL_DOM);
                linear(model, weights, terms, IRT_EQ, total, IPL_DOM);
                linear(model, weights, terms, IRT_EQ, total, reification);
                linear(model, terms, IRT_EQ, 3, IPL_DOM);
                linear(model, terms, IRT_EQ, 3, reification);
                linear(model, terms, IRT_EQ, total);
                linear(model, terms, IRT_EQ, total, reification, IPL_DOM);
                distinct(model, terms);
                distinct(model, terms, IPL_DOM);
                rel(model, terms, IRT_LQ);
                rel(model, terms, IRT_LT, terms, IPL_DOM);
                rel(model, terms, IRT_EQ, grid.row(0));
                rel(model, terms, IRT_LQ, 2);
                rel(model, terms, IRT_EQ, IPL_DOM);
                rel(model, terms, IRT_GQ, total, IPL_DOM);
                rel(model, terms, IRT_NQ, auxiliaries[0]);
            }

            /// Post linear and Boolean relation constraints over Boolean \a terms.
            template <class Terms>
            void
            boolean_shapes(const Terms& terms) {
                const IntArgs weights = IntArgs::create(static_cast<int>(terms.size()), 1, 0);
                linear(model, weights, terms, IRT_EQ, 1);
                linear(model, weights, terms, IRT_EQ, 1, reification, IPL_DOM);
                linear(model, weights, terms, IRT_EQ, total, IPL_DOM);
                linear(model, weights, terms, IRT_EQ, total, reification);
                linear(model, terms, IRT_EQ, 1, IPL_DOM);
                linear(model, terms, IRT_EQ, 1, reification);
                linear(model, terms, IRT_EQ, total);
                linear(model, terms, IRT_EQ, total, reification, IPL_DOM);
                rel(model, BOT_AND, terms, result);
                rel(model, BOT_OR, terms, helpers[0], IPL_DOM);
                rel(model, BOT_XOR, terms, 1);
            }

            /// Post the global constraints over integer \a terms.
            template <class Terms>
            void
            global_shapes(const Terms& terms) {
                const IntArgs ones = IntArgs::create(static_cast<int>(terms.size()), 1, 0);
                (void)min(terms);
                (void)max(terms);
                (void)element(terms, references[0]);
                (void)sum(terms);
                (void)sum(ones, terms);
                sorted(model, terms, terms);
                arg_sort(model, terms, terms);
                arg_sort(model, 1, terms, terms, IPL_DOM);
                sort_by(model, terms, terms, terms, IPL_DOM);
                bin_packing(model, terms, terms, ones);
                bin_packing(model, terms, 1, terms, ones, IPL_DOM);
                bin_packing(model, terms, terms, ones, flags, IPL_DOM);
                (void)bin_packing(model, 1, terms, terms, ones, ones, IPL_DOM);
                knapsack(model, ones, ones, terms, total, auxiliary_total);
                knapsack(model, ones, ones, terms, references[0], total, IPL_DOM);
                write(model, terms, references[0], auxiliaries[0], terms);
                write(model, 1, terms, auxiliaries[0], total, terms, IPL_DOM);
                writes(model, terms, terms, terms, terms);
                writes_seq(model, 1, terms, terms, terms, terms, IPL_DOM);
                no_overlap(model, terms, ones, terms, ones);
                no_overlap(model, terms, ones, terms, ones, flags, IPL_DOM);
                no_overlap(model, terms, terms, terms, terms, IPL_DOM);
                no_overlap(model, terms, terms, terms, terms, helpers);
                diffn_nonstrict(model, terms, ones, terms, ones, IPL_DOM);
                diffn_nonstrict(model, terms, ones, terms, ones, helpers);
                diffn_nonstrict(model, terms, terms, terms, terms);
                diffn_nonstrict(model, terms, terms, terms, terms, board, IPL_DOM);
                unary(model, terms, ones);
                unary(model, terms, ones, IPL_DOM);
                unary(model, terms, ones, flags);
                unary(model, terms, ones, helpers, IPL_DOM);
                cumulative(model, total, terms, terms, terms);
                cumulative(model, auxiliary_total, terms, terms, terms, IPL_DOM);
                cumulative(model, 2, terms, ones, ones, flags);
                cumulative(model, 2, terms, ones, ones, helpers, IPL_DOM);
                cumulatives(model, terms, terms, terms, terms, ones, true);
                cumulatives(model, terms, terms, terms, terms, ones, false, IPL_DOM);
                cumulatives(model, terms, terms, terms, terms, ones, true, flags);
                cumulatives(model, terms, terms, terms, terms, ones, true, helpers, IPL_DOM);
                cumulatives(model, ones, terms, ones, ones, ones, true);
                cumulatives(model, ones, terms, ones, ones, ones, false, IPL_DOM);
                distinct(model, terms, IntSet({1}));
                distinct(model, terms, IntSet(), IPL_DOM);
                count(model, terms, references[0], IRT_EQ, total);
                count(model, terms, auxiliaries[0], IRT_LQ, 2, IPL_DOM);
                count(model, terms, 2, IRT_EQ, 3, IPL_DOM);
                count(model, terms, 2, IRT_GQ, auxiliary_total);
                count(model, terms, references[0], IRT_EQ, total, reification);
                count(model, terms, 2, IRT_EQ, 3, reification, IPL_DOM);
                count(model, terms, IntSet(0, 1), IRT_EQ, total);
                count(model, terms, IntSet(0, 1), IRT_EQ, 2, IPL_DOM);
                count(model, terms, IntSet(0, 1), IRT_LQ, auxiliary_total);
                count(model, terms, cardinalities);
                count(model, terms, cardinalities, IPL_DOM);
                count(model, terms, terms, cover);
                count(model, terms, terms, cover, IPL_DOM);
                count(model, terms, IntSetArgs({IntSet(0, 1), IntSet(1, 1)}), cover);
                count(model, terms, IntSetArgs({IntSet(0, 1), IntSet(1, 1)}), cover, IPL_DOM);
                sequence(model, terms, IntSet(0, 1), 1, 0, 1);
                sequence(model, terms, IntSet(0, 1), 1, 0, 1, IPL_DOM);
                precede(model, terms, 0, 1);
                precede(model, terms, cover, IPL_DOM);
                circuit(model, terms);
                circuit(model, 1, terms, IPL_DOM);
                subcircuit(model, terms);
                subcircuit(model, 1, terms);
                circuit(model, ones, terms, total);
                circuit(model, ones, 1, terms, auxiliary_total, IPL_DOM);
                circuit(model, ones, terms, terms, total, IPL_DOM);
                circuit(model, ones, 0, terms, terms, auxiliary_total);
                channel(model, terms, terms);
                channel(model, terms, terms, IPL_DOM);
                channel(model, terms, 0, terms, 1, IPL_DOM);
                extensional(model, terms, dfa);
                extensional(model, terms, dfa, IPL_DOM);
                cost_regular(model, terms, 1, 1, IntArgs({1}), 1, IntSet(1, 1), IntArgs({0}), total);
                cost_regular(model, terms, 1, 1, IntArgs({1}), 1, IntSet(1, 1), IntArgs({0}), auxiliary_total, IPL_DOM);
                extensional(model, terms, tuples);
                extensional(model, terms, tuples, IPL_DOM);
                extensional(model, terms, tuples, reification);
                extensional(model, terms, tuples, reification, IPL_DOM);
                member(model, terms, references[0]);
                member(model, terms, auxiliaries[0], IPL_DOM);
                member(model, terms, total, reification);
                member(model, terms, total, reification, IPL_DOM);
                element(model, terms, references[0], total);
                element(model, terms, references[0], 2, IPL_DOM);
                element(model, terms, auxiliaries[0], 0, total, IPL_DOM);
                element(model, terms, auxiliaries[0], 2, 3);
                element(model, terms, references[0], 0, 1, references[1], 0, 1, total);
                element(model, terms, auxiliaries[0], 0, 1, references[1], 0, 1, auxiliary_total, IPL_DOM);
                min(model, terms, total);
                max(model, terms, auxiliary_total, IPL_DOM);
                argmin(model, terms, 0, total);
                argmax(model, terms, 0, auxiliary_total, false, IPL_DOM);
                argval(model, terms, 0, references[0], total);
                argval(model, terms, 0, auxiliaries[0], total, IPL_DOM);
                network_flow(model, ones, ones, IntArgs({0}), terms);
                network_flow(model, ones, ones, IntArgs({0}), terms, IPL_DOM);
                network_flow_cost(model, ones, ones, IntArgs({0}), ones, terms, total);
                network_flow_cost(model, ones, ones, IntArgs({0}), ones, terms, auxiliary_total, IPL_DOM);
            }

            /// Post the global and graph constraints over Boolean \a terms.
            template <class Terms>
            void
            boolean_global_shapes(const Terms& terms) {
                const IntArgs ones = IntArgs::create(static_cast<int>(terms.size()), 1, 0);
                (void)element(terms, references[0]);
                (void)sum(terms);
                (void)sum(ones, terms);
                clause(model, BOT_OR, terms, terms, 1);
                clause(model, BOT_AND, terms, terms, 0, IPL_DOM);
                linear(model, terms, IRT_LQ, 1);
                linear(model, terms, IRT_LQ, 1, IPL_DOM);
                channel(model, terms, references[0]);
                channel(model, terms, auxiliaries[0], 1, IPL_DOM);
                sequence(model, terms, IntSet(1, 1), 1, 0, 1);
                sequence(model, terms, IntSet(1, 1), 1, 0, 1, IPL_DOM);
                extensional(model, terms, dfa);
                extensional(model, terms, dfa, IPL_DOM);
                extensional(model, terms, tuples);
                extensional(model, terms, tuples, reification, IPL_DOM);
                member(model, terms, flags[0]);
                member(model, terms, helpers[0], IPL_DOM);
                member(model, terms, result, reification);
                element(model, terms, references[0], result);
                element(model, terms, references[0], 1, IPL_DOM);
                element(model, terms, auxiliaries[0], 0, helpers[0], IPL_DOM);
                element(model, terms, references[0], 0, 1);
                element(model, terms, references[0], 0, 1, auxiliaries[1], 0, 1, result, IPL_DOM);
                min(model, terms, result);
                max(model, terms, helpers[0], IPL_DOM);
                argmin(model, terms, 0, total);
                argmax(model, terms, 0, auxiliary_total, false, IPL_DOM);
                argval(model, terms, 0, references[0], result);
                argval(model, terms, 0, auxiliaries[0], helpers[0], IPL_DOM);
                unary(model, references, IntArgs({1, 1, 1, 1}), terms);
                dreachable(model, from, to, references[0], terms, terms);
                reachable(model, from, to, 0, terms, terms, IPL_DOM);
                dtree(model, from, to, auxiliaries[0], terms, terms);
                tree(model, from, to, 1, terms, terms, IPL_DOM);
                d_weighted_spanning_tree(model, 2, from, to, edge_weights, references[0], terms, total);
                d_weighted_spanning_tree(model, 2, from, to, edge_weights, 0, terms, 5, IPL_DOM);
                weighted_spanning_tree(model, 2, from, to, edge_weights, terms, auxiliary_total);
                weighted_spanning_tree(model, 2, from, to, edge_weights, terms, 4, IPL_DOM);
                dpath(model, from, to, references[0], 1, terms, terms);
                graph_path(model, from, to, 0, auxiliaries[0], terms, terms, IPL_DOM);
                bounded_dpath(model, from, to, edge_weights, 0, references[0], terms, terms, total);
                bounded_path(model, from, to, edge_weights, auxiliaries[0], 1, terms, terms, 3, IPL_DOM);
                dsteiner(model, from, to, edge_weights, references[0], terms, terms, total);
                dsteiner(model, from, to, edge_weights, 0, terms, terms, 2, IPL_DOM);
                steiner(model, from, to, edge_weights, terms, terms, auxiliary_total);
                steiner(model, from, to, edge_weights, terms, terms, 2, IPL_DOM);
            }

            /// Integer collection forms, braced lists and scalar relations.
            void
            integer_calls() {
                integer_shapes(std::vector<IntRef>{references[0], references[1]});
                integer_shapes(std::vector<IntAux>{auxiliaries[0], auxiliaries[1]});
                integer_shapes(std::vector<Gecode::Model::IntExpr>{references[0], auxiliaries[0] + 1});
                integer_shapes(references);
                integer_shapes(auxiliaries);
                integer_shapes(grid);
                integer_shapes(grid.row(0));
                integer_shapes(grid.column(1));
                integer_shapes(grid.slice(0, 1, 0, 2));
                auto auxiliary_grid = model.matrix(auxiliaries, 2, 2);
                integer_shapes(auxiliary_grid);
                integer_shapes(auxiliary_grid.row(0));
                integer_shapes(auxiliary_grid.column(1));
                integer_shapes(auxiliary_grid.slice(0, 1, 0, 2));
                integer_shapes(IntExprArgs{references[0], auxiliaries[0]});
                rel(model, references[0], IRT_LQ, references[1]);
                rel(model, references[0], IRT_LQ, auxiliaries[0], reification, IPL_DOM);
                rel(model, auxiliaries[0], IRT_NQ, 2);
                rel(model, references[0], IRT_GQ, 0, reification);
                rel(model, Gecode::Model::IntExpr(references[0]), IRT_EQ, Gecode::Model::IntExpr(auxiliaries[1]));
                rel(model, references[0] + 1 <= references[1]);
                rel(model, {references[0], auxiliaries[0]}, IRT_LQ, 1);
                rel(model, {references[0], auxiliaries[0]}, IRT_LQ, total);
                linear(model, {1, 2}, {references[0], auxiliaries[0]}, IRT_EQ, 3);
                linear(model, {1, 2}, {references[0], 2 * auxiliaries[0]}, IRT_LQ, total, reification);
                linear(model, {references[0], references[1]}, IRT_EQ, 3);
                linear(model, {references[0], auxiliaries[0]}, IRT_GQ, total, reification);
                distinct(model, {references[0], auxiliaries[0] + 1});
                rel(model, {references[0], auxiliaries[0]}, IRT_EQ);
                rel(model, {references[0], references[1]}, IRT_LT, grid.row(1));
                rel(model, grid.column(0), IRT_LQ, {references[2], auxiliaries[2]});
            }

            /// Boolean collection forms, braced lists and scalar relations.
            void
            boolean_calls() {
                boolean_shapes(std::vector<BoolRef>{flags[0], flags[1]});
                boolean_shapes(std::vector<BoolAux>{helpers[0], helpers[1]});
                boolean_shapes(std::vector<Gecode::Model::BoolExpr>{flags[0], helpers[0]});
                boolean_shapes(flags);
                boolean_shapes(helpers);
                boolean_shapes(board);
                boolean_shapes(board.row(0));
                boolean_shapes(board.column(1));
                boolean_shapes(board.slice(0, 1, 0, 2));
                auto auxiliary_board = model.matrix(helpers, 2, 2);
                boolean_shapes(auxiliary_board);
                boolean_shapes(auxiliary_board.row(0));
                boolean_shapes(auxiliary_board.slice(0, 1, 0, 2));
                rel(model, flags[0], IRT_EQ, 1);
                rel(model, helpers[0], IRT_LQ, flags[1]);
                linear(model, {1, 2}, {flags[0], helpers[0]}, IRT_EQ, 1);
                linear(model, {flags[0], flags[1]}, IRT_LQ, total, reification);
                rel(model, BOT_AND, {flags[0], helpers[0]}, result);
                rel(model, BOT_OR, {flags[0], flags[1]}, 0);
            }

            /// Integer collection forms of the global constraints.
            void
            global_calls() {
                global_shapes(std::vector<IntRef>{references[0], references[1]});
                global_shapes(std::vector<IntAux>{auxiliaries[0], auxiliaries[1]});
                global_shapes(std::vector<Gecode::Model::IntExpr>{references[0], auxiliaries[0]});
                global_shapes(references);
                global_shapes(auxiliaries);
                global_shapes(grid);
                global_shapes(grid.row(0));
                global_shapes(grid.column(1));
                global_shapes(grid.slice(0, 1, 0, 2));
                global_shapes(IntExprArgs{references[0], auxiliaries[0]});
            }

            /// Boolean collection forms of the global and graph constraints.
            void
            boolean_global_calls() {
                boolean_global_shapes(std::vector<BoolRef>{flags[0], flags[1]});
                boolean_global_shapes(std::vector<BoolAux>{helpers[0], helpers[1]});
                boolean_global_shapes(std::vector<Gecode::Model::BoolExpr>{flags[0], helpers[0]});
                boolean_global_shapes(flags);
                boolean_global_shapes(helpers);
                boolean_global_shapes(board);
                boolean_global_shapes(board.row(0));
                boolean_global_shapes(board.column(1));
                boolean_global_shapes(board.slice(0, 1, 0, 2));
                boolean_global_shapes(BoolExprArgs{flags[0], helpers[0]});
            }

            /// Scalar identity positions take Ref, Aux and identity Expr operands.
            void
            scalar_identity_calls() {
                rel(model, flags[0], IRT_EQ, helpers[0]);
                rel(model, helpers[0], IRT_LQ, 1, IPL_DOM);
                rel(model, flags[0], IRT_EQ, flags[1], reification);
                rel(model, helpers[0], IRT_NQ, 0, reification, IPL_DOM);
                rel(model, flags[0], BOT_AND, helpers[0], result);
                rel(model, helpers[0], BOT_OR, flags[1], 1, IPL_DOM);
                channel(model, flags[0], references[0]);
                channel(model, helpers[0], auxiliaries[0], IPL_DOM);
                dom(model, references[0], IntSet(0, 1));
                dom(model, auxiliaries[0], IntSet(0, 1), reification, IPL_DOM);
                min(model, references[0], auxiliaries[0], total);
                max(model, references[0], references[1], auxiliary_total, IPL_DOM);
                element(model, cover, references[0], total);
                element(model, cover, auxiliaries[0], 1, auxiliary_total, IPL_DOM);
                element(model, cover, references[0], flags[0]);
                element(model, cover, references[0], 0, helpers[0], IPL_DOM);
                element(model, cover, references[0], 0, 2, references[1], 0, 1, total);
                element(model, cover, auxiliaries[0], 0, 1, references[1], 0, 2, helpers[0], IPL_DOM);
            }

            /// Braced lists of mixed identities select one collection shape.
            void
            braced_list_calls() {
                (void)sum({references[0], auxiliaries[0]});
                (void)sum({flags[0], helpers[0]});
                circuit(model, {references[0], auxiliaries[0]});
                element(model, {references[0], auxiliaries[0]}, references[1], total);
                count(model, {references[0], auxiliaries[0]}, 2, IRT_EQ, total);
                unary(model, {references[0], auxiliaries[0]}, IntArgs({1, 1}), {flags[0], helpers[0]});
                extensional(model, {references[0], auxiliaries[0]}, tuples);
                extensional(model, {flags[0], helpers[0]}, dfa);
                clause(model, BOT_OR, {flags[0], helpers[0]}, {flags[1]}, 1);
                linear(model, {flags[0], helpers[0]}, IRT_LQ, 1);
                min(model, {references[0], auxiliaries[0]}, total);
                min(model, {flags[0], helpers[0]}, result);
                dpath(model, from, to, 0, 1, {flags[0], helpers[0]}, {flags[1], helpers[1]});
                network_flow(model, from, to, IntArgs({0, 0}), {references[0], auxiliaries[0]});

                // A braced list of numbers is an IntArgs, also where a variable
                // collection overload shares the position.
                const std::vector<IntRef> xs{references[0], references[1]};
                const std::vector<IntRef> ys{references[2], references[3]};
                element(model, {1, 2, 3}, references[0], total);
                no_overlap(model, xs, {2, 3}, ys, {1, 1});
                diffn_nonstrict(model, xs, {2, 3}, ys, {1, 1});
                cumulatives(model, {0, 0}, {references[0], references[1]}, {1, 2}, {1, 1}, {2}, true);
                // Numbers can still be mixed with variables and expressions.
                (void)max({references[0], 0});
                linear(model, {references[0], auxiliaries[0] + 1, 2}, IRT_EQ, total);
            }
        };

        /// Check every argument family.
        [[maybe_unused]] void
        argument_array_calls(Gecode::Model& model, Gecode::Model::Reify reification) {
            ArgumentShapes shapes(model, reification);
            shapes.integer_calls();
            shapes.boolean_calls();
            shapes.global_calls();
            shapes.boolean_global_calls();
            shapes.scalar_identity_calls();
            shapes.braced_list_calls();
        }
    } // namespace
    static_assert(std::is_convertible_v<BoolRef, Gecode::Model::BoolExpr> &&
                      std::is_convertible_v<BoolAux, Gecode::Model::BoolExpr>,
                  "Boolean references and auxiliaries must form expressions");
    static_assert(!std::is_convertible_v<BoolAux, BoolRef> && !std::is_convertible_v<Gecode::Model::BoolExpr, BoolRef>,
                  "only retained Boolean handles can be read from a solution");
    using Boolean = Gecode::Model::BoolExpr;
    using Integer = Gecode::Model::IntExpr;
    using Relation = Gecode::Model::IntRelation;
    static_assert(
        std::is_convertible_v<Relation, Boolean> &&
            std::is_same_v<decltype(std::declval<Boolean>() == std::declval<Boolean>()), Boolean> &&
            std::is_same_v<decltype(std::declval<Boolean>() != std::declval<Boolean>()), Boolean> &&
            std::is_same_v<decltype(std::declval<BoolRef>() == std::declval<BoolAux>()), Boolean> &&
            // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
            std::is_same_v<decltype(std::declval<BoolAux>() != std::declval<BoolRef>()), Boolean> &&
            std::is_same_v<decltype(as_int(std::declval<Boolean>()) == as_int(std::declval<Boolean>())), Relation>,
        "Boolean equivalence must stay distinct from numeric relations");
#define GECODE_MODEL_BOOL_NUMERIC_CHECK(OP)                                                                            \
    static_assert(std::is_same_v<decltype(std::declval<Boolean>() OP 1), Relation> &&                                  \
                      std::is_same_v<decltype(1 OP std::declval<Boolean>()), Relation> &&                              \
                      std::is_same_v<decltype(std::declval<Boolean>() OP std::declval<Integer>()), Relation> &&        \
                      std::is_same_v<decltype(std::declval<Integer>() OP std::declval<Boolean>()), Relation>,          \
                  "Boolean numeric comparison overloads must return IntRelation")
    GECODE_MODEL_BOOL_NUMERIC_CHECK(==);
    GECODE_MODEL_BOOL_NUMERIC_CHECK(!=);
    GECODE_MODEL_BOOL_NUMERIC_CHECK(<);
    GECODE_MODEL_BOOL_NUMERIC_CHECK(<=);
    GECODE_MODEL_BOOL_NUMERIC_CHECK(>);
    GECODE_MODEL_BOOL_NUMERIC_CHECK(>=);
#undef GECODE_MODEL_BOOL_NUMERIC_CHECK
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(std::is_same_v<decltype(std::declval<BoolRef>() <= 1), Relation> &&
                      std::is_same_v<decltype(1 < std::declval<BoolAux>()), Relation> &&
                      std::is_same_v<decltype(std::declval<BoolAux>() >= std::declval<Integer>()), Relation> &&
                      std::is_same_v<decltype(std::declval<Integer>() != std::declval<BoolRef>()), Relation>,
                  "Boolean references and auxiliaries must use numeric comparisons");
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(!HasIntegerReadback<BoolAux>::value && !HasIntegerReadback<Gecode::Model::BoolExpr>::value &&
                      !HasIntegerOutput<BoolAux>::value && !HasIntegerOutput<Gecode::Model::BoolExpr>::value,
                  "Boolean auxiliaries and expressions cannot bypass readback");
#ifdef GECODE_HAS_FLOAT_VARS
    static_assert(std::is_convertible_v<FloatRef, Gecode::Model::FloatExpr> &&
                      std::is_convertible_v<FloatAux, Gecode::Model::FloatExpr> &&
                      !std::is_convertible_v<FloatAux, FloatRef> &&
                      !std::is_convertible_v<Gecode::Model::FloatExpr, FloatRef>,
                  "only retained float handles authorize readback");
    static_assert(std::is_convertible_v<Gecode::Model::FloatAuxArray, std::vector<Gecode::Model::FloatExpr>>,
                  "float arrays must convert to expressions");
    static_assert(
        std::is_same_v<decltype(std::declval<FloatRef>() + std::declval<FloatAux>()), Gecode::Model::FloatExpr> &&
            // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
            std::is_same_v<decltype(std::declval<FloatRef>() <= FloatVal(1.0)), Gecode::Model::FloatRelation> &&
            std::is_same_v<decltype(FloatVal(1.0) < std::declval<Gecode::Model::FloatExpr>()),
                           Gecode::Model::FloatRelation>,
        "float expressions and literal relations must compose");
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(!HasIntegerReadback<FloatAux>::value && !HasIntegerReadback<Gecode::Model::FloatExpr>::value &&
                      !HasIntegerOutput<FloatAux>::value && !HasIntegerOutput<Gecode::Model::FloatExpr>::value,
                  "float auxiliaries and expressions cannot bypass readback");
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(HasIntegerReadback<FloatRef>::value && HasIntegerOutput<FloatRef>::value,
                  "retained float references must remain readable and outputtable");
    [[maybe_unused]] static void
    float_api_call_compatibility(Gecode::Model& model, FloatRef reference, FloatAux auxiliary, IntAux index,
                                 BoolAux condition, const FloatValArgs& coefficients,
                                 ModelPropagatorCallback callback) {
        std::vector<FloatRef> references{reference};
        std::vector<Gecode::Model::FloatExpr> mixed{reference, auxiliary};
        linear(model, coefficients, references, FRT_EQ, FloatVal(0));
        linear(model, coefficients, mixed, FRT_EQ, FloatVal(0));
        element(model, mixed, index, 0, auxiliary);
        member(model, mixed, auxiliary);
        arg_sort(model, references, {index});
        std::vector<BoolRef> controls{model.bool_var()};
        ite(model, controls, {reference, auxiliary}, reference);
        ite(model, std::vector<Gecode::Model::BoolExpr>{condition}, mixed, auxiliary);
        branch(model, references, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
        ModelDependencies dependencies;
        dependencies.floats = references;
        post(model, "float-api", dependencies, std::move(callback));
    }
#endif
#ifdef GECODE_HAS_SET_VARS
    static_assert(std::is_convertible_v<SetRef, Gecode::Model::SetExpr> &&
                      std::is_convertible_v<SetAux, Gecode::Model::SetExpr> && !std::is_convertible_v<SetAux, SetRef> &&
                      !std::is_convertible_v<Gecode::Model::SetExpr, SetRef>,
                  "set auxiliaries may be posted but require keep for readback");
    static_assert(std::is_convertible_v<Gecode::Model::SetAuxArray, std::vector<Gecode::Model::SetExpr>>,
                  "set arrays must convert to expressions");
    // NOLINTNEXTLINE(misc-redundant-expression): the operands differ in template arguments only
    static_assert(!HasIntegerReadback<SetAux>::value && !HasIntegerReadback<Gecode::Model::SetExpr>::value &&
                      !HasIntegerOutput<SetAux>::value && !HasIntegerOutput<Gecode::Model::SetExpr>::value,
                  "set auxiliaries and expressions cannot bypass readback");
#endif
    class ForceValue : public UnaryPropagator<Int::IntView, Int::PC_INT_DOM> {
    protected:
        using UnaryPropagator<Int::IntView, Int::PC_INT_DOM>::x0;
        int value;
        ForceValue(Home home, Int::IntView x, int value0)
            : UnaryPropagator<Int::IntView, Int::PC_INT_DOM>(home, x), value(value0) {}
        ForceValue(Space& home, ForceValue& p)
            : UnaryPropagator<Int::IntView, Int::PC_INT_DOM>(home, p), value(p.value) {}

    public:
        static void
        post(Home home, IntVar x, int value) {
            Int::IntView view(x);
            (void)new (home) ForceValue(home, view, value);
        }
        Actor*
        copy(Space& home) override {
            return new (home) ForceValue(home, *this);
        }
        ExecStatus
        propagate(Space& home, const ModEventDelta&) override {
            if (me_failed(x0.eq(home, value)))
                return ES_FAILED;
            return home.ES_SUBSUMED(*this);
        }
    };

    class SelectMin : public Brancher {
    protected:
        Int::IntView x;
        class MinChoice : public Choice {
        public:
            int value;
            MinChoice(const Brancher& brancher, int value0) : Choice(brancher, 2), value(value0) {}
            void
            archive(Archive& archive) const override {
                Choice::archive(archive);
                archive << value;
            }
        };
        SelectMin(Home home, Int::IntView x0) : Brancher(home), x(x0) {}
        SelectMin(Space& home, SelectMin& brancher) : Brancher(home, brancher) {
            x.update(home, brancher.x);
        }

    public:
        static void
        post(Home home, IntVar x) {
            Int::IntView view(x);
            (void)new (home) SelectMin(home, view);
        }
        bool
        status(const Space&) const override {
            return !x.assigned();
        }
        Choice*
        choice(Space&) override {
            return new MinChoice(*this, x.min());
        }
        Choice*
        choice(const Space&, Archive& archive) override {
            int value;
            archive >> value;
            return new MinChoice(*this, value);
        }
        ExecStatus
        commit(Space& home, const Choice& choice0, unsigned int alternative) override {
            const MinChoice& choice = down_cast<const MinChoice&>(choice0);
            ModEvent event = alternative == 0 ? x.eq(home, choice.value) : x.nq(home, choice.value);
            return me_failed(event) ? ES_FAILED : ES_OK;
        }
        void
        print(const Space&, const Choice& choice0, unsigned int alternative, std::ostream& out) const override {
            const MinChoice& choice = down_cast<const MinChoice&>(choice0);
            out << "x " << (alternative == 0 ? "= " : "!= ") << choice.value;
        }
        Actor*
        copy(Space& home) override {
            return new (home) SelectMin(home, *this);
        }
        size_t
        dispose(Space&) override {
            return sizeof(*this);
        }
    };

    static void
    force_value(Gecode::Model& model, IntRef variable, int value, const std::shared_ptr<unsigned int>& posts,
                const std::shared_ptr<std::vector<int>>& order = nullptr) {
        post(model, "force-value", {{variable}},
             ModelPropagatorCallback([variable, value, posts, order](ModelPropagatorContext& context) {
                 ++*posts;
                 if (order)
                     order->push_back(1);
                 ForceValue::post(context.home(), context.int_var(0), value);
             }));
    }

    static void
    select_min(Gecode::Model& model, IntRef variable, const std::shared_ptr<unsigned int>& posts,
               const std::shared_ptr<std::vector<int>>& order = nullptr) {
        branch(model, "select-min", {{variable}},
               ModelBrancherCallback([variable, posts, order](ModelBrancherContext& context) {
                   ++*posts;
                   if (order)
                       order->push_back(2);
                   SelectMin::post(context.home(), context.int_var(0));
               }));
    }

    // Construction: building a model and its arrays, and rejecting invalid
    // postings without changing it.
    class Construction : public Test::Base {
    public:
        Construction() : Test::Base("Model::Lifecycle::Construction::Basic") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(4, -2, 7);
            auto b = model.bool_vars(3);
            if (x.size() != 4 || b.size() != 3 || std::distance(x.begin(), x.end()) != 4 || x[2].id() == x[1].id())
                return false;
            rel(model, x[0] + 2 * x[1] <= x[2] + 3);
            distinct(model, x);
            clause(model, BOT_OR, {b[0], b[1]}, {b[2]}, 1);
            branch(model, x, INT_VAR_SIZE_MIN(), INT_VAL_MIN());
            branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MAX());
            return model.int_var_count() == 4 && model.bool_var_count() == 3 && model.operation_count() == 5;
        }
    } construction;

    /// Whether the iterators and indexes of \a handles visit the same handles
    template <class Handles>
    static bool
    iterates(const Handles& handles) {
        static_assert(std::forward_iterator<typename Handles::const_iterator>);
        auto i = handles.begin();
        for (std::size_t k = 0; k < handles.size(); k++, i++)
            if (i == handles.end() || i->id() != handles[k].id() || (*i).id() != handles[k].id())
                return false;
        const std::vector<typename Handles::const_iterator::value_type> copied(handles.begin(), handles.end());
        if (i != handles.end() || copied.size() != handles.size() ||
            std::distance(handles.begin(), handles.end()) != static_cast<std::ptrdiff_t>(handles.size()))
            return false;
        try {
            (void)handles[handles.size()];
            return false;
        } catch (const ModelOutOfRange&) {
            return true;
        }
    }

    class ArrayIterators : public Test::Base {
    public:
        ArrayIterators() : Test::Base("Model::Lifecycle::Construction::ArrayIterators") {}
        bool
        run() override {
            Gecode::Model model;
            auto integers = model.int_vars(4, 0, 1);
            auto booleans = model.bool_auxs(3);
            if (!iterates(integers) || !iterates(booleans) || !iterates(model.matrix(integers, 2, 2)) ||
                !iterates(model.matrix(integers, 2, 2).column(1)) || !iterates(model.int_vars(0, 0, 1)) ||
                !iterates(Gecode::Model::BoolAuxMatrix()))
                return false;

#ifdef GECODE_HAS_SET_VARS
            Gecode::Model set_source;
            auto sets = set_source.set_vars(2, IntSet(1, 1), IntSet(1, 1), 1, 1);
            auto no_sets = set_source.set_vars(0, IntSet::empty, IntSet::empty);
            Gecode::Model set_copy(set_source);
            branch(set_copy, sets, SET_VAR_NONE(), SET_VAL_MIN_INC());
            branch(set_copy, no_sets, SET_VAR_NONE(), SET_VAL_MIN_INC());
            ModelOutputFormat set_format;
            set_format.separator = '|';
            output(set_copy, sets, set_format);
            output(set_copy, no_sets, set_format);
            if (set_source.set_var_count() != 2 || set_copy.set_var_count() != 2)
                return false;
            CompiledModel set_compiled = set_copy.compile(ModelCompileLevel::Basic);
            std::unique_ptr<ModelSpace> set_root = set_compiled.root();
            if (set_root->status() == SS_FAILED || set_compiled.set_var_count() != 2)
                return false;
            std::ostringstream set_output;
            set_compiled.render(set_output, *set_root);
            if (!set_output.str().contains('|'))
                return false;
            Gecode::Model empty_set_model;
            auto empty_sets = empty_set_model.set_vars(0, IntSet::empty, IntSet::empty);
            output(empty_set_model, empty_sets);
            CompiledModel empty_set_compiled = empty_set_model.compile(ModelCompileLevel::Basic);
            std::unique_ptr<ModelSpace> empty_set_root = empty_set_compiled.root();
            std::ostringstream empty_set_output;
            empty_set_compiled.render(empty_set_output, *empty_set_root);
            if (empty_set_root->status() == SS_FAILED || empty_set_compiled.set_var_count() != 0 ||
                !empty_set_output.str().empty())
                return false;
#endif

#ifdef GECODE_HAS_FLOAT_VARS
            Gecode::Model float_source;
            auto floats = float_source.float_vars(2, 1.0, 1.0);
            auto no_floats = float_source.float_vars(0, 0.0, 1.0);
            Gecode::Model float_copy(float_source);
            branch(float_copy, floats, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
            branch(float_copy, no_floats, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
            ModelOutputFormat float_format;
            float_format.separator = '|';
            output(float_copy, floats, float_format);
            output(float_copy, no_floats, float_format);
            CompiledModel float_compiled = float_copy.compile(ModelCompileLevel::Basic);
            std::unique_ptr<ModelSpace> float_root = float_compiled.root();
            if (float_root->status() == SS_FAILED || float_compiled.float_var_count() != 2)
                return false;
            std::ostringstream float_output;
            float_compiled.render(float_output, *float_root);
            if (!float_output.str().contains('|'))
                return false;
            Gecode::Model empty_float_model;
            auto empty_floats = empty_float_model.float_vars(0, 0.0, 1.0);
            output(empty_float_model, empty_floats);
            CompiledModel empty_float_compiled = empty_float_model.compile(ModelCompileLevel::Basic);
            std::unique_ptr<ModelSpace> empty_float_root = empty_float_compiled.root();
            std::ostringstream empty_float_output;
            empty_float_compiled.render(empty_float_output, *empty_float_root);
            if (empty_float_root->status() == SS_FAILED || empty_float_compiled.float_var_count() != 0 ||
                !empty_float_output.str().empty())
                // NOLINTNEXTLINE(readability-simplify-boolean-expr): the checks above depend on the configuration
                return false;
#endif
            return true;
        }
    } array_iterators;

    class FailureBoundaries : public Test::Base {
    public:
        FailureBoundaries() : Test::Base("Model::Lifecycle::Construction::FailureBoundaries") {}
        bool
        run() override {
            Gecode::Model left, right;
            IntRef x = left.int_var(0, 2);
            // Read after the expected exception, which the analyzer does not model
            // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
            BoolRef flag = left.bool_var();
            IntRef y = right.int_var(0, 2);
            const std::size_t operations = left.operation_count();
            // NOLINTEND(clang-analyzer-deadcode.DeadStores)
            try {
                linear(left, {x, IntRef()}, IRT_EQ, 1);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (left.operation_count() != operations)
                return false;
            try {
                linear(left, {flag, Gecode::Model::BoolExpr()}, IRT_EQ, 1);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (left.operation_count() != operations)
                return false;
            try {
                rel(left, BOT_AND, {flag, Gecode::Model::BoolExpr()}, flag);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (left.operation_count() != operations)
                return false;
            try {
                rel(left, BOT_AND, {flag}, Gecode::Model::BoolExpr());
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (left.operation_count() != operations)
                return false;
            try {
                rel(left, x == y);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (left.operation_count() != operations)
                return false;
            try {
                rel(left, x == IntRef());
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (left.operation_count() != operations)
                return false;
            try {
                rel(left, 2 * (INT_MAX * Gecode::Model::IntExpr(x)) == 0);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            if (left.operation_count() != operations)
                return false;
            try {
                // The left constant is INT64_MIN, so subtracting 1 overflows
                rel(left, -2 * (INT_MIN * Gecode::Model::IntExpr(INT_MIN)) == 1);
                return false;
            } catch (const ModelLimitExceeded&) {
                // Expected
            }
            if (left.operation_count() != operations)
                return false;
            Gecode::Model long_model;
            auto terms = long_model.int_vars(5, 1, 1);
            rel(long_model, terms[0] + terms[1] + terms[2] + terms[3] + terms[4] == 5);
            if (long_model.operation_count() != 1 ||
                long_model.compile(ModelCompileLevel::Direct).root()->status() == SS_FAILED)
                return false;
            try {
                (void)left.int_var(Int::Limits::min - 1, 0);
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            CompiledModel compiled = std::move(left).compile(ModelCompileLevel::Direct);
            try {
                // The test checks the moved-from state.
                // NOLINTNEXTLINE(bugprone-use-after-move)
                (void)left.int_var(0, 1);
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            std::unique_ptr<ModelSpace> root = compiled.root();
            try {
                (void)root->var(y);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            return compiled.int_var_count() == 1 && compiled.operation_count() == 0;
        }
    } failure_boundaries;

    /// A callback failure unrelated to every Gecode exception type.
    struct CallbackFailure {};

    class Exceptions : public Test::Base {
    public:
        Exceptions() : Test::Base("Model::Lifecycle::Construction::Exceptions") {}
        bool
        run() override {
            Gecode::Model model, foreign;
            IntRef x = model.int_var(0, 1);
            IntRef unrelated = foreign.int_var(0, 1);
            try {
                rel(model, x == unrelated);
                return false;
            } catch (const Gecode::Exception& error) {
                if (dynamic_cast<const ModelInvalidHandle*>(&error) == nullptr ||
                    std::string(error.what()) != "rel(Model): integer handle belongs to another model")
                    return false;
            }
            post(model, "throwing", {std::vector<IntRef>{x}},
                 // NOLINTNEXTLINE(hicpp-exception-baseclass): the test needs a type outside std::exception
                 ModelPropagatorCallback([](ModelPropagatorContext&) { throw CallbackFailure(); }));
            try {
                (void)model.compile().root();
                return false;
            } catch (const CallbackFailure&) {
                // Expected
            }
            return true;
        }
    } exceptions;

    /// Whether \a action throws \a Error with exactly \a message.
    template <class Error, class Action>
    static bool
    throws_message(Action action, const std::string& message) {
        try {
            action();
        } catch (const Error& error) {
            return error.what() == message;
        }
        return false;
    }

    /// Rejected handles name why they are unusable.
    class HandleDiagnostics : public Test::Base {
    public:
        HandleDiagnostics() : Test::Base("Model::Lifecycle::Construction::HandleDiagnostics") {}
        bool
        run() override {
            Gecode::Model model, foreign;
            const IntRef x = model.int_var(0, 1);
            const IntRef unrelated = foreign.int_var(0, 1);
            Gecode::Model copy(model);
            const IntRef after_copy = model.int_var(0, 1);
            const CompiledModel compiled = model.compile();
            const IntRef after_compile = model.int_var(0, 1);
            const std::unique_ptr<ModelSpace> root = compiled.root();
            return throws_message<ModelInvalidHandle>([&] { (void)model.keep(IntAux()); },
                                                      "Model::keep: default-constructed integer handle") &&
                   throws_message<ModelInvalidHandle>([&] { rel(copy, x, IRT_EQ, after_copy); },
                                                      "rel(Model): integer handle was issued after this model was "
                                                      "copied") &&
                   throws_message<ModelInvalidHandle>([&] { rel(model, x, IRT_EQ, unrelated); },
                                                      "rel(Model): integer handle belongs to another model") &&
                   throws_message<ModelInvalidHandle>([&] { (void)root->var(IntRef()); },
                                                      "ModelSpace::var: default-constructed integer handle") &&
                   throws_message<ModelInvalidHandle>([&] { (void)root->var(after_compile); },
                                                      "ModelSpace::var: integer handle was issued after the model "
                                                      "was compiled or copied") &&
                   throws_message<ModelInvalidHandle>([&] { (void)root->var(unrelated); },
                                                      "ModelSpace::var: integer handle is not from this model");
        }
    } handle_diagnostics;

    /// Custom actors and output callbacks reject an empty name.
    class EmptyNames : public Test::Base {
    public:
        EmptyNames() : Test::Base("Model::Lifecycle::Construction::EmptyNames") {}
        bool
        run() override {
            Gecode::Model model;
            const IntRef x = model.int_var(0, 1);
            return throws_message<ModelInvalidArgument>(
                       [&] { post(model, "", {x}, ModelPropagatorCallback([](ModelPropagatorContext&) {})); },
                       "post(Model,propagator): empty name") &&
                   throws_message<ModelInvalidArgument>(
                       [&] { branch(model, "", {x}, ModelBrancherCallback([](ModelBrancherContext&) {})); },
                       "branch(Model,brancher): empty name") &&
                   throws_message<ModelInvalidArgument>(
                       [&] { output_callback(model, "", {x}, ModelOutputCallback([](ModelOutputContext&) {})); },
                       "output_callback(Model): empty name") &&
                   model.operation_count() == 0;
        }
    } empty_names;

    /// A braced list of handles puts each in the field of its family.
    class DependencyHandles : public Test::Base {
    public:
        DependencyHandles() : Test::Base("Model::Lifecycle::Construction::DependencyHandles") {}
        bool
        run() override {
            Gecode::Model model;
            const IntRef x = model.int_var(0, 1);
            const IntAux y = model.int_aux(0, 1);
            const BoolRef b = model.bool_var();
            const ModelDependencies lone{x};
            const ModelDependencies mixed{x, b, y};
            variable_group(model, "pair", {x, y});
            const CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            const ModelVariableGroup pair = compiled.variable_group("pair");
            return lone.integers.size() == 1 && lone.booleans.size() == 0 && mixed.integers.size() == 2 &&
                   mixed.booleans.size() == 1 && mixed.booleans[0].id() == b.id() &&
                   pair.type == ModelVariableType::Integer && pair.variables.size() == 2;
        }
    } dependency_handles;

    // Artifact: compiled models are reusable, and compiling preserves or
    // consumes its source.
    class ReusableArtifact : public Test::Base {
    public:
        ReusableArtifact() : Test::Base("Model::Lifecycle::Artifact::Reusable") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(2, 0, 1);
            rel(model, x[0] != x[1]);
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel compiled = std::move(model).compile(ModelCompileLevel::Direct);
            const auto domains = compiled.int_domains();
            std::unique_ptr<ModelSpace> first = compiled.root();
            std::unique_ptr<ModelSpace> second = compiled.root();
            std::unique_ptr<ModelSpace> clone(first->clone());
            DFS<ModelSpace> search(first.get());
            std::unique_ptr<ModelSpace> solution(search.next());
            return solution && solution->var(x[0]).assigned() && solution->var(x[1]).assigned() &&
                   solution->var(x[0]).val() != solution->var(x[1]).val() && second->status() == SS_BRANCH &&
                   clone->status() == SS_BRANCH && compiled.operation_count() == 2 && domains.size() == 2 &&
                   domains.data() == compiled.int_domains().data() && domains[0].min == 0 && domains[0].max == 1;
        }
    } reusable_artifact;

    class CompileLifecycle : public Test::Base {
    public:
        CompileLifecycle() : Test::Base("Model::Lifecycle::Artifact::Compile", TestTags::check()) {}
        bool
        run() override {
            Gecode::Model preserved;
            IntRef x = preserved.int_var(0, 1);
            branch(preserved, {x}, INT_VAR_NONE(), INT_VAL_MIN());
            const std::uint32_t identity = Inspector::identity(preserved);
            const std::uint64_t revision = Inspector::revision(preserved);
            CompiledModel compiled = preserved.compile();
            if (Inspector::identity(preserved) != identity || Inspector::revision(preserved) != revision)
                return false;
            IntRef late = preserved.int_var(0, 1);
            std::unique_ptr<ModelSpace> first = compiled.root();
            std::unique_ptr<ModelSpace> second = compiled.root();
            std::unique_ptr<ModelSpace> clone(first->clone());
            if (first->var(x).min() != 0 || second->var(x).max() != 1 || clone->var(x).max() != 1)
                return false;
            try {
                (void)first->var(late);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }

            ModelCompileOptions invalid;
            invalid.level = static_cast<ModelCompileLevel>(255);
            try {
                (void)preserved.compile(invalid);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (Inspector::identity(preserved) != identity || Inspector::revision(preserved) != revision + 1)
                return false;

            (void)preserved.int_var(0, 1);

            Gecode::Model consumed;
            IntRef consumed_var = consumed.int_var(0, 1);
            branch(consumed, {consumed_var}, INT_VAR_NONE(), INT_VAL_MIN());
            ModelCompileOptions consume;
            CompiledModel consumed_artifact = std::move(consumed).compile(consume);
            // The test checks the moved-from state.
            // NOLINTNEXTLINE(bugprone-use-after-move)
            if (Inspector::identity(consumed) != 0 || consumed.int_var_count() != 0)
                return false;
            std::unique_ptr<ModelSpace> consumed_root = consumed_artifact.root();
            std::unique_ptr<ModelSpace> consumed_again = consumed_artifact.root();
            std::unique_ptr<ModelSpace> consumed_clone(consumed_root->clone());
            if (consumed_root->var(consumed_var).min() != 0 || consumed_again->var(consumed_var).max() != 1 ||
                consumed_clone->var(consumed_var).max() != 1)
                return false;

            // Options are validated before the rvalue source is consumed.
            Gecode::Model rejected;
            (void)rejected.int_var(0, 1);
            const std::uint32_t rejected_identity = Inspector::identity(rejected);
            try {
                (void)std::move(rejected).compile(invalid);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            ModelCompileOptions unknown;
            unknown.enable_passes = {"no-such-pass"};
            try {
                (void)std::move(rejected).compile(unknown);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            if (Inspector::identity(rejected) != rejected_identity || rejected.int_var_count() != 1)
                return false;
            (void)rejected.int_var(0, 1);

            Gecode::Model basic;
            IntRef basic_var = basic.int_var(0, 1);
            branch(basic, {basic_var}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel basic_artifact = std::move(basic).compile();
            // The test checks the moved-from state.
            // NOLINTNEXTLINE(bugprone-use-after-move)
            return !(Inspector::identity(basic) != 0 || basic_artifact.level() != ModelCompileLevel::Basic ||
                     basic_artifact.root()->var(basic_var).min() != 0);
        }
    } compile_lifecycle;

    // Copy: identity, revision and handle ancestry across copies.
    class IdentityRevision : public Test::Base {
    public:
        IdentityRevision() : Test::Base("Model::Lifecycle::Copy::IdentityRevision") {}
        bool
        run() override {
            Gecode::Model source;
            const std::uint32_t source_identity = Inspector::identity(source);
            if (source_identity == 0 || Inspector::revision(source) != 0)
                return false;
            IntRef x = source.int_var(0, 2);
            const std::uint64_t after_variable = Inspector::revision(source);
            rel(source, x >= 1);
            const std::uint64_t after_relation = Inspector::revision(source);
            if (Inspector::identity(source) != source_identity || after_variable != 1 || after_relation != 2)
                return false;

            Gecode::Model unrelated;
            IntRef y = unrelated.int_var(0, 2);
            try {
                rel(source, x == y);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (Inspector::identity(source) != source_identity || Inspector::revision(source) != after_relation)
                return false;

            Gecode::Model copy(source);
            return Inspector::identity(copy) != 0 && Inspector::identity(copy) != source_identity &&
                   Inspector::revision(copy) == Inspector::revision(source) &&
                   Inspector::identity(source) == source_identity;
        }
    } identity_revision;

    class FrozenCopyAncestry : public Test::Base {
    public:
        FrozenCopyAncestry() : Test::Base("Model::Lifecycle::Copy::FrozenAncestry") {}
        bool
        run() override {
            Gecode::Model ancestor;
            IntRef x = ancestor.int_var(0, 2);
            BoolRef bx = ancestor.bool_var();

            Gecode::Model child(ancestor);
            IntRef late = ancestor.int_var(0, 2);
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            BoolRef late_bool = ancestor.bool_var();
            IntRef y = child.int_var(0, 2);
            BoolRef by = child.bool_var();
            rel(child, x != y);
            clause(child, BOT_OR, {bx}, {by}, 1);
            try {
                rel(child, late == y);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                clause(child, BOT_OR, {late_bool}, {by}, 1);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }

            Gecode::Model grandchild(child);
            IntRef z = grandchild.int_var(0, 2);
            rel(grandchild, x + y == z);
            branch(grandchild, {x, y, z}, INT_VAR_NONE(), INT_VAL_MIN());

            Gecode::Model unrelated;
            IntRef other = unrelated.int_var(0, 2);
            try {
                rel(grandchild, z == other);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }

            CompiledModel compiled = grandchild.compile();
            std::unique_ptr<ModelSpace> root = compiled.root();
            return root->var(x).min() == 0 && root->var(y).min() == 0 && root->var(z).min() == 0 &&
                   root->var(bx).min() == 0 && root->var(by).min() == 0;
        }
    } frozen_copy_ancestry;

    class CopyAssignment : public Test::Base {
    public:
        CopyAssignment() : Test::Base("Model::Lifecycle::Copy::Assignment") {}
        bool
        run() override {
            Gecode::Model source;
            IntRef source_var = source.int_var(0, 1);
            Gecode::Model destination;
            IntRef old_var = destination.int_var(0, 1);
            const std::uint32_t old_identity = Inspector::identity(destination);

            destination = source;
            if (Inspector::identity(destination) == old_identity ||
                Inspector::identity(destination) == Inspector::identity(source) ||
                Inspector::revision(destination) != Inspector::revision(source))
                return false;
            IntRef local = destination.int_var(0, 1);
            rel(destination, source_var != local);
            try {
                rel(destination, old_var == local);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }

            auto posts = std::make_shared<unsigned int>(0);
            auto renders = std::make_shared<unsigned int>(0);
            post(destination, "self-assignment", {{local}},
                 ModelPropagatorCallback([posts](ModelPropagatorContext& context) {
                     ++*posts;
                     ForceValue::post(context.home(), context.int_var(0), 0);
                 }));
            minimize(destination, local);
            output_text(destination, "value=");
            output(destination, local);
            output_callback(destination, "self-assignment-output", {{local}}, [renders](ModelOutputContext& context) {
                ++*renders;
                context.stream() << ':' << context.int_value(0);
            });
            const std::uint32_t before_self_assignment = Inspector::identity(destination);
            const std::uint64_t before_revision = Inspector::revision(destination);
            const std::size_t before_ints = destination.int_var_count();
            const std::size_t before_operations = destination.operation_count();
            destination = destination;
            if (Inspector::identity(destination) != before_self_assignment ||
                Inspector::revision(destination) != before_revision || destination.int_var_count() != before_ints ||
                destination.operation_count() != before_operations)
                return false;
            CompiledModel compiled = destination.compile();
            if (!compiled.has_objective() || compiled.objective_sense() != Sense::Minimize ||
                compiled.output_segments().size() != 3)
                return false;
            std::unique_ptr<ModelSpace> root = compiled.root();
            if (root->status() != SS_SOLVED || *posts != 1 || root->var(source_var).val() != 1 ||
                root->var(local).val() != 0)
                return false;
            std::ostringstream rendered;
            compiled.render(rendered, *root);
            return *renders == 1 && rendered.str() == "value=0:0";
        }
    } copy_assignment;

    // Extensions: custom propagators and branchers and their callbacks.
    class CustomActors : public Test::Base {
    public:
        CustomActors() : Test::Base("Model::Lifecycle::Extensions::CustomActors") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(2, 0, 2);
            auto propagator_posts = std::make_shared<unsigned int>(0);
            auto brancher_posts = std::make_shared<unsigned int>(0);
            auto order = std::make_shared<std::vector<int>>();
            force_value(model, x[0], 1, propagator_posts, order);
            select_min(model, x[1], brancher_posts, order);

            CompiledModel compiled = model.compile();
            std::unique_ptr<ModelSpace> first = compiled.root();
            if (first->status() != SS_BRANCH)
                return false;
            std::unique_ptr<ModelSpace> clone(first->clone());
            if (*propagator_posts != 1 || *brancher_posts != 1 || *order != std::vector<int>({1, 2}))
                return false;
            std::unique_ptr<ModelSpace> second = compiled.root();
            if (*propagator_posts != 2 || *brancher_posts != 2 || *order != std::vector<int>({1, 2, 1, 2}))
                return false;

            DFS<ModelSpace> search(clone.get());
            unsigned int solutions = 0;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                if (!solution->var(x[0]).assigned() || solution->var(x[0]).val() != 1 ||
                    !solution->var(x[1]).assigned())
                    return false;
                ++solutions;
            }
            if (solutions != 3 || *propagator_posts != 2 || *brancher_posts != 2 || second->status() != SS_BRANCH)
                return false;

#ifdef GECODE_HAS_SET_VARS
            {
                Gecode::Model sets;
                SetRef value = sets.set_var(1, 2);
                auto posts = std::make_shared<unsigned int>(0);
                ModelDependencies dependencies;
                dependencies.sets = {value};
                post(sets, "set-propagator", dependencies,
                     ModelPropagatorCallback([value, posts](ModelPropagatorContext& context) {
                         ++*posts;
                         SetVar indexed = context.set_var(0);
                         (void)context.var(value);
                         dom(context.home(), indexed, SRT_EQ, IntSet(1, 1));
                     }));
                CompiledModel set_compiled = sets.compile();
                std::unique_ptr<ModelSpace> set_root = set_compiled.root();
                std::unique_ptr<ModelSpace> set_clone(set_root->clone());
                std::unique_ptr<ModelSpace> set_second = set_compiled.root();
                if (*posts != 2 || set_root->status() != SS_SOLVED || set_clone->status() != SS_SOLVED ||
                    set_second->status() != SS_SOLVED || !set_root->var(value).assigned() ||
                    !set_root->var(value).contains(1) || set_root->var(value).contains(2))
                    return false;
            }

            {
                Gecode::Model sets;
                SetRef value = sets.set_var(1, 2);
                auto posts = std::make_shared<unsigned int>(0);
                ModelDependencies dependencies;
                dependencies.sets = {value};
                branch(sets, "set-brancher", dependencies,
                       ModelBrancherCallback([value, posts](ModelBrancherContext& context) {
                           ++*posts;
                           (void)context.set_var(0);
                           branch(context.home(), context.var(value), SET_VAL_MIN_INC());
                       }));
                CompiledModel set_compiled = sets.compile();
                std::unique_ptr<ModelSpace> set_root = set_compiled.root();
                std::unique_ptr<ModelSpace> set_clone(set_root->clone());
                std::unique_ptr<ModelSpace> set_second = set_compiled.root();
                if (*posts != 2 || set_root->status() != SS_BRANCH || set_clone->status() != SS_BRANCH ||
                    set_second->status() != SS_BRANCH)
                    return false;
            }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
            {
                Gecode::Model floats;
                FloatRef value = floats.float_var(0.0, 2.0);
                auto posts = std::make_shared<unsigned int>(0);
                ModelDependencies dependencies;
                dependencies.floats = {value};
                branch(floats, "float-brancher", dependencies,
                       ModelBrancherCallback([value, posts](ModelBrancherContext& context) {
                           ++*posts;
                           (void)context.float_var(0);
                           branch(context.home(), context.var(value), FLOAT_VAL_SPLIT_MIN());
                       }));
                CompiledModel float_compiled = floats.compile();
                std::unique_ptr<ModelSpace> float_root = float_compiled.root();
                std::unique_ptr<ModelSpace> float_clone(float_root->clone());
                std::unique_ptr<ModelSpace> float_second = float_compiled.root();
                if (*posts != 2 || float_root->status() != SS_BRANCH || float_clone->status() != SS_BRANCH ||
                    float_second->status() != SS_BRANCH)
                    return false;
            }
#endif

#if defined(GECODE_HAS_FLOAT_VARS) && defined(GECODE_HAS_SET_VARS)
            {
                Gecode::Model mixed;
                FloatRef floating = mixed.float_var(0.0, 1.0);
                SetRef set = mixed.set_var(1, 2);
                auto propagations = std::make_shared<unsigned int>(0);
                post(mixed, "mixed-propagator", {{}, {}, {floating}, {set}},
                     ModelPropagatorCallback([floating, set, propagations](ModelPropagatorContext& context) {
                         ++*propagations;
                         rel(context.home(), context.float_var(0), FRT_EQ, FloatVal(0.5));
                         dom(context.home(), context.var(set), SRT_EQ, IntSet(2, 2));
                         (void)context.var(floating);
                         (void)context.set_var(0);
                     }));
                auto branches = std::make_shared<unsigned int>(0);
                branch(mixed, "mixed-brancher", {{}, {}, {floating}, {set}},
                       ModelBrancherCallback([floating, set, branches](ModelBrancherContext& context) {
                           ++*branches;
                           (void)context.float_var(0);
                           (void)context.set_var(0);
                           branch(context.home(), context.var(floating), FLOAT_VAL_SPLIT_MIN());
                           branch(context.home(), context.var(set), SET_VAL_MIN_INC());
                       }));
                CompiledModel mixed_compiled = mixed.compile();
                std::unique_ptr<ModelSpace> mixed_root = mixed_compiled.root();
                std::unique_ptr<ModelSpace> mixed_clone(mixed_root->clone());
                std::unique_ptr<ModelSpace> mixed_second = mixed_compiled.root();
                if (*propagations != 2 || *branches != 2 || mixed_root->status() != SS_SOLVED ||
                    mixed_clone->status() != SS_SOLVED || mixed_second->status() != SS_SOLVED)
                    return false;
            }
#endif
            return true;
        }
    } custom_actors;

    class CustomAncestry : public Test::Base {
    public:
        CustomAncestry() : Test::Base("Model::Lifecycle::Extensions::CustomAncestry") {}
        bool
        run() override {
            auto posts = std::make_shared<unsigned int>(0);
            Gecode::Model ancestor;
            IntRef x = ancestor.int_var(0, 2);
            Gecode::Model child(ancestor);
            force_value(child, x, 2, posts);

            IntRef late = ancestor.int_var(0, 2);
            try {
                force_value(child, late, 1, posts);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }

            IntRef y = child.int_var(0, 1);
            Gecode::Model grandchild(child);
            select_min(grandchild, y, posts);
            Gecode::Model unrelated;
            IntRef other = unrelated.int_var(0, 1);
            try {
                select_min(grandchild, other, posts);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }

            CompiledModel compiled = grandchild.compile();
            std::unique_ptr<ModelSpace> root = compiled.root();
            if (*posts != 2)
                return false;
            DFS<ModelSpace> search(root.get());
            unsigned int solutions = 0;
            while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                if (solution->var(x).val() != 2 || !solution->var(y).assigned())
                    return false;
                ++solutions;
            }
            if (solutions != 2)
                return false;

#ifdef GECODE_HAS_SET_VARS
            {
                Gecode::Model set_ancestor;
                SetRef set = set_ancestor.set_var(1, 2);
                Gecode::Model set_child(set_ancestor);
                auto set_posts = std::make_shared<unsigned int>(0);
                ModelDependencies dependencies;
                dependencies.sets = {set};
                post(set_child, "ancestral-set", dependencies,
                     ModelPropagatorCallback([set, set_posts](ModelPropagatorContext& context) {
                         ++*set_posts;
                         dom(context.home(), context.var(set), SRT_EQ, IntSet(1, 1));
                     }));
                Gecode::Model set_grandchild(set_child);
                std::unique_ptr<ModelSpace> set_root = set_grandchild.compile().root();
                if (*set_posts != 1 || set_root->status() != SS_SOLVED || !set_root->var(set).contains(1) ||
                    set_root->var(set).contains(2))
                    return false;
            }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
            {
                Gecode::Model float_ancestor;
                FloatRef floating = float_ancestor.float_var(0.0, 2.0);
                Gecode::Model float_child(float_ancestor);
                auto float_posts = std::make_shared<unsigned int>(0);
                ModelDependencies dependencies;
                dependencies.floats = {floating};
                branch(float_child, "ancestral-float-brancher", dependencies,
                       ModelBrancherCallback([floating, float_posts](ModelBrancherContext& context) {
                           ++*float_posts;
                           branch(context.home(), context.var(floating), FLOAT_VAL_SPLIT_MIN());
                       }));
                Gecode::Model float_grandchild(float_child);
                std::unique_ptr<ModelSpace> float_root = float_grandchild.compile().root();
                if (*float_posts != 1 || float_root->status() != SS_BRANCH)
                    return false;
            }
#endif
            return true;
        }
    } custom_ancestry;

    class CustomAccessAndDiagnostics : public Test::Base {
    public:
        CustomAccessAndDiagnostics() : Test::Base("Model::Lifecycle::Extensions::CustomAccessAndDiagnostics") {}
        bool
        run() override {
            Gecode::Model integers;
            auto x = integers.int_vars(2, 0, 1);
            post(integers, "undeclared-integer", {{x[0]}},
                 ModelPropagatorCallback([x](ModelPropagatorContext& context) { (void)context.var(x[1]); }));
            try {
                (void)integers.compile().root();
                return false;
            } catch (const ModelInvalidHandle& error) {
                if (std::string(error.what()) != "ModelPropagatorContext::var: integer handle was not declared")
                    return false;
            }

            Gecode::Model booleans;
            auto b = booleans.bool_vars(2);
            branch(booleans, "undeclared-boolean", {{}, {b[0]}},
                   ModelBrancherCallback([b](ModelBrancherContext& context) {
                       (void)context.bool_var(0);
                       (void)context.var(b[1]);
                   }));
            try {
                (void)booleans.compile().root();
                return false;
            } catch (const ModelInvalidHandle& error) {
                if (std::string(error.what()) != "ModelBrancherContext::var: Boolean handle was not declared")
                    return false;
            }

#ifdef GECODE_HAS_SET_VARS
            Gecode::Model sets;
            SetRef set0 = sets.set_var(1, 2), set1 = sets.set_var(1, 2);
            ModelDependencies set_dependencies;
            set_dependencies.sets = {set0};
            post(sets, "undeclared-set", set_dependencies,
                 ModelPropagatorCallback([set1](ModelPropagatorContext& context) {
                     (void)context.set_var(0);
                     (void)context.var(set1);
                 }));
            try {
                (void)sets.compile().root();
                return false;
            } catch (const ModelInvalidHandle& error) {
                if (std::string(error.what()) != "ModelPropagatorContext::var: set handle was not declared")
                    return false;
            }
#endif

#ifdef GECODE_HAS_FLOAT_VARS
            Gecode::Model floats;
            FloatRef float0 = floats.float_var(0.0, 1.0);
            FloatRef float1 = floats.float_var(0.0, 1.0);
            ModelDependencies float_dependencies;
            float_dependencies.floats = {float0};
            branch(floats, "undeclared-float-brancher", float_dependencies,
                   ModelBrancherCallback([float1](ModelBrancherContext& context) {
                       (void)context.float_var(0);
                       (void)context.var(float1);
                   }));
            try {
                (void)floats.compile().root();
                return false;
            } catch (const ModelInvalidHandle& error) {
                if (std::string(error.what()) != "ModelBrancherContext::var: float handle was not declared")
                    return false;
            }
#endif
            return true;
        }
    } custom_access_and_diagnostics;

    struct CopyWitness {
        IntRef variable;
        std::shared_ptr<unsigned int> copies;
        CopyWitness(IntRef variable0, std::shared_ptr<unsigned int> copies0)
            : variable(variable0), copies(std::move(copies0)) {}
        CopyWitness(const CopyWitness& witness) : variable(witness.variable), copies(witness.copies) {
            ++*copies;
        }
    };

    class SharedCustomCallbacks : public Test::Base {
    public:
        SharedCustomCallbacks() : Test::Base("Model::Lifecycle::Extensions::SharedCustomCallbacks") {}
        bool
        run() override {
            Gecode::Model source;
            IntRef x = source.int_var(0, 1);
            auto copies = std::make_shared<unsigned int>(0);
            auto posts = std::make_shared<unsigned int>(0);
            CopyWitness witness(x, copies);
            post(source, "shared-callback", {{x}},
                 ModelPropagatorCallback([witness, posts](ModelPropagatorContext& context) {
                     ++*posts;
                     ForceValue::post(context.home(), context.var(witness.variable), 1);
                 }));
            const unsigned int insertion_copies = *copies;
            Gecode::Model child(source);
            // The test copies on purpose.
            // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
            Gecode::Model grandchild(child);
            CompiledModel compiled = grandchild.compile();
            if (*copies != insertion_copies)
                return false;
            std::unique_ptr<ModelSpace> root = compiled.root();
            if (root->status() != SS_SOLVED)
                return false;
            std::unique_ptr<ModelSpace> clone(root->clone());
            return *copies == insertion_copies && *posts == 1 && root->status() == SS_SOLVED &&
                   clone->status() == SS_SOLVED && root->var(x).val() == 1 && clone->var(x).val() == 1;
        }
    } shared_custom_callbacks;

    // Retention: auxiliaries are posted by identity and read back only once
    // kept.
    class AuxPostingIdentities : public Test::Base {
    public:
        AuxPostingIdentities() : Test::Base("Model::Lifecycle::Retention::AuxPostingIdentities") {}
        bool
        run() override {
            // The callback's own handle error reaches the caller unchanged.
            auto rejects_callback = [](Gecode::Model& model, const char* message) {
                try {
                    (void)model.compile().root();
                } catch (const ModelInvalidHandle& error) {
                    return std::string(error.what()) == message;
                }
                return false;
            };
            TupleSet tuples(2);
            tuples.add(IntArgs({1, 0}));
            tuples.finalize();
            DFA dfa(0, {{0, 1, 1}, {1, 0, 2}}, {2});
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model model;
                auto successors = model.int_auxs(2, 0, 1);
                IntRef visible = model.int_var(1, 1);
                BoolAux enabled = model.bool_aux(1, 1);
                IntAux total = model.int_aux(5, 5);
                auto edges = model.int_auxs(2, 2, 3);
                rel(model, successors[0] == 1);
                rel(model, successors[1] == 0);
                rel(model, visible == successors[0]);
                std::vector<Gecode::Model::IntExpr> mixed{successors[0], successors[1]};
                extensional(model, mixed, tuples);
                extensional(model, mixed, tuples, eqv(enabled));
                extensional(model, mixed, dfa);
                unary(model, mixed, IntArgs({0, 0}));
                circuit(model, IntArgs({0, 2, 3, 0}), mixed, total);
                circuit(model, IntArgs({0, 2, 3, 0}), 0, mixed, std::vector<Gecode::Model::IntExpr>{edges[0], edges[1]},
                        total);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
                const auto revision = Inspector::revision(model);
                const auto operations = model.operation_count();
                // NOLINTEND(clang-analyzer-deadcode.DeadStores)
                try {
                    extensional(model, std::vector<Gecode::Model::IntExpr>{successors[0] + 1, successors[1]}, tuples);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    extensional(model, std::vector<Gecode::Model::IntExpr>{successors[0] + 1}, dfa);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    unary(model, std::vector<Gecode::Model::IntExpr>{successors[0] + 1}, IntArgs({0}));
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    circuit(model, IntArgs({0, 2, 3, 0}), mixed, total + 1);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    circuit(model, IntArgs({0, 2, 3, 0}),
                            std::vector<Gecode::Model::IntExpr>{successors[0] + 1, successors[1]}, total);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    circuit(model, IntArgs({0, 2, 3, 0}), 0, mixed,
                            std::vector<Gecode::Model::IntExpr>{edges[0] + 1, edges[1]}, total);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    post(model, "compound-dependency", {std::vector<Gecode::Model::IntExpr>{successors[0] + 1}},
                         ModelPropagatorCallback([](ModelPropagatorContext&) {}));
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                if (Inspector::revision(model) != revision || model.operation_count() != operations)
                    return false;
                CompiledModel compiled = model.compile(level);
                std::unique_ptr<ModelSpace> root = compiled.root();
                if (root->status() != SS_SOLVED)
                    return false;
                std::unique_ptr<ModelSpace> clone(root->clone());
                if (clone->status() != SS_SOLVED || root->var(visible).val() != 1 || clone->var(visible).val() != 1)
                    return false;
            }

            {
                Gecode::Model model;
                IntAux declared = model.int_aux(0, 1), omitted = model.int_aux(0, 1);
                post(model, "undeclared-int-aux", {std::vector<IntAux>{declared}},
                     ModelPropagatorCallback(
                         [omitted](ModelPropagatorContext& context) { (void)context.var(omitted); }));
                if (!rejects_callback(model, "ModelPropagatorContext::var: "
                                             "integer handle was not declared"))
                    return false;
            }
            {
                Gecode::Model model, foreign;
                BoolAux declared = model.bool_aux(), unrelated = foreign.bool_aux();
                branch(model, "unrelated-bool-aux", {{}, std::vector<BoolAux>{declared}},
                       ModelBrancherCallback(
                           [unrelated](ModelBrancherContext& context) { (void)context.var(unrelated); }));
                if (!rejects_callback(model, "ModelBrancherContext::var: "
                                             "Boolean handle was not declared"))
                    return false;
            }

#ifdef GECODE_HAS_FLOAT_VARS
            {
                Gecode::Model model;
                FloatAux declared = model.float_aux(0.0, 1.0);
                FloatAux omitted = model.float_aux(0.0, 1.0);
                ModelDependencies dependencies;
                dependencies.floats = std::vector<FloatAux>{declared};
                post(model, "undeclared-float-aux", dependencies,
                     ModelPropagatorCallback(
                         [omitted](ModelPropagatorContext& context) { (void)context.var(omitted); }));
                if (!rejects_callback(model, "ModelPropagatorContext::var: "
                                             "float handle was not declared"))
                    return false;
            }
#endif
#ifdef GECODE_HAS_SET_VARS
            {
                Gecode::Model model;
                SetAux declared = model.set_aux(0, 1), omitted = model.set_aux(0, 1);
                ModelDependencies dependencies;
                dependencies.sets = std::vector<SetAux>{declared};
                branch(model, "undeclared-set-aux", dependencies,
                       ModelBrancherCallback([omitted](ModelBrancherContext& context) { (void)context.var(omitted); }));
                if (!rejects_callback(model, "ModelBrancherContext::var: "
                                             "set handle was not declared"))
                    return false;
            }
#endif

#if defined(GECODE_HAS_FLOAT_VARS) && defined(GECODE_HAS_SET_VARS)
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model model;
                IntAux integer = model.int_aux(0, 1);
                BoolAux boolean = model.bool_aux(1, 1);
                FloatAux floating = model.float_aux(0.5, 0.5);
                SetAux set = model.set_aux(1, 1);
                IntRef visible = model.int_var(0, 1);
                rel(model, visible == integer);
                auto propagations = std::make_shared<unsigned int>(0);
                auto branches = std::make_shared<unsigned int>(0);
                post(model, "aux-propagator",
                     {{integer, integer}, {boolean, boolean}, {floating, floating}, {set, set}},
                     ModelPropagatorCallback([=](ModelPropagatorContext& context) {
                         ++*propagations;
                         (void)context.int_var(0);
                         (void)context.bool_var(0);
                         (void)context.float_var(0);
                         (void)context.set_var(0);
                         (void)context.var(integer);
                         (void)context.var(boolean);
                         (void)context.var(floating);
                         (void)context.var(set);
                     }));
                branch(model, "aux-brancher",
                       {{integer, integer}, {boolean, boolean}, {floating, floating}, {set, set}},
                       ModelBrancherCallback([=](ModelBrancherContext& context) {
                           ++*branches;
                           (void)context.var(boolean);
                           (void)context.var(floating);
                           (void)context.var(set);
                           branch(context.home(), context.var(integer), INT_VAL_MIN());
                       }));
                CompiledModel compiled = model.compile(level);
                std::unique_ptr<ModelSpace> root = compiled.root();
                if (root->status() != SS_BRANCH)
                    return false;
                std::unique_ptr<ModelSpace> clone(root->clone());
                std::unique_ptr<ModelSpace> again = compiled.root();
                if (*propagations != 2 || *branches != 2 || clone->status() != SS_BRANCH ||
                    again->status() != SS_BRANCH)
                    return false;
                DFS<ModelSpace> search(clone.get());
                std::vector<int> values;
                while (std::unique_ptr<ModelSpace> solution{search.next()})
                    values.push_back(solution->var(visible).val());
                if (values != std::vector<int>({0, 1}))
                    return false;
            }
#endif
            return true;
        }
    } aux_posting_identities;

    namespace {
        /// One retention contract, registered under its own name.
        class RetentionContract : public Test::Base {
            bool (*holds)();

        public:
            RetentionContract(const char* name, bool (*holds0)()) : Test::Base(name), holds(holds0) {}
            bool
            run() override {
                return holds();
            }
        };

        /// A kept integer auxiliary reads back at both levels and in clones,
        /// while keep rejects a foreign handle and a rejected branch rolls back.
        bool
        kept_integer_aux_reads_back() {
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model source;
                IntRef spare = source.int_var(0, 1);
                IntRef fixed = source.int_var(1, 1);
                IntAux assigned = source.int_aux(0, 2);
                IntAux promotable = source.int_aux(2, 2);
                auto pair = source.int_auxs(2, 0, 1);
                (void)source.int_aux(0, 1);
                rel(source, assigned == 1);
                rel(source, pair[0] == 0);
                rel(source, pair[1] == 1);
                distinct(source, pair);
                rel(source, {fixed, assigned}, IRT_EQ);
                dom(source, assigned, IntSet(1, 1));
                linear(source, IntArgs({1, 1}), std::vector<Gecode::Model::IntExpr>{fixed + 1, assigned + 2}, IRT_EQ,
                       5);
                BoolRef enabled = source.bool_var(1, 1);
                linear(source, IntArgs({1, 1}), std::vector<Gecode::Model::IntExpr>{fixed, assigned}, IRT_EQ, 2,
                       eqv(enabled));
                branch(source, pair, INT_VAR_NONE(), INT_VAL_MIN());
                branch(source, {spare}, INT_VAR_NONE(), INT_VAL_MIN());
                Gecode::Model child(source);
                const auto revision = Inspector::revision(child);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                IntRef kept = child.keep(promotable);
                if (Inspector::revision(child) == revision)
                    return false;
                Gecode::Model foreign;
                try {
                    (void)child.keep(foreign.int_aux(0, 1));
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                const auto before_rejection = Inspector::revision(child);
                try {
                    branch(child, std::vector<Gecode::Model::IntExpr>{spare + 1}, INT_VAR_NONE(), INT_VAL_MIN());
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                if (Inspector::revision(child) != before_rejection)
                    return false;
                CompiledModel compiled = child.compile(level);
                std::unique_ptr<ModelSpace> root = compiled.root();
                if (root->status() == SS_FAILED || root->var(kept).val() != 2 || root->var(fixed).val() != 1)
                    return false;
                std::unique_ptr<ModelSpace> clone(root->clone());
                if (clone->var(kept).val() != 2)
                    return false;
                bool rejected_aux_group = false;
                for (const ModelVariableGroup& group : compiled.variable_groups()) {
                    if (group.type != ModelVariableType::Integer || group.source != ModelVariableGroupSource::Branch)
                        continue;
                    try {
                        (void)root->int_values(group);
                    } catch (const ModelInvalidArgument&) {
                        rejected_aux_group = true;
                    } catch (const ModelInvalidState&) {
                        // Expected
                    }
                }
                if (!rejected_aux_group)
                    return false;
                DFS<ModelSpace> search(compiled.root().get());
                std::vector<int> values;
                while (std::unique_ptr<ModelSpace> solution{search.next()})
                    values.push_back(solution->var(spare).val());
                std::ranges::sort(values);
                if (values != std::vector<int>({0, 1}))
                    return false;
            }
            return true;
        }

        /// A custom propagator over an integer auxiliary posts once per root,
        /// and an output callback reads the retained value.
        bool
        integer_aux_callbacks() {
            Gecode::Model ancestor;
            IntRef read = ancestor.int_var(0, 1);
            IntAux auxiliary = ancestor.int_aux(0, 1);
            Gecode::Model callbacks(ancestor);
            rel(callbacks, read == auxiliary);
            auto posts = std::make_shared<unsigned int>(0);
            post(callbacks, "retention-aux", {{auxiliary}},
                 ModelPropagatorCallback([posts, auxiliary](ModelPropagatorContext& context) {
                     ++*posts;
                     ForceValue::post(context.home(), context.var(auxiliary), 1);
                 }));
            output_callback(callbacks, "retention-output", {{read}},
                            [](ModelOutputContext& context) { context.stream() << context.int_value(0); });
            CompiledModel compiled = callbacks.compile(ModelCompileLevel::Basic);
            std::unique_ptr<ModelSpace> root = compiled.root();
            if (root->status() != SS_SOLVED || root->var(read).val() != 1)
                return false;
            std::unique_ptr<ModelSpace> clone(root->clone());
            std::unique_ptr<ModelSpace> again = compiled.root();
            std::ostringstream rendered;
            compiled.render(rendered, *clone);
            return rendered.str() == "1" && again->status() == SS_SOLVED && *posts == 2;
        }

        /// An unkept auxiliary group and a tampered copy are rejected, and the
        /// group reads back once its auxiliary is kept.
        bool
        integer_aux_groups() {
            Gecode::Model alias;
            IntRef retained = alias.int_var(1, 1);
            IntAux aliased = alias.int_aux(1, 1);
            rel(alias, retained == aliased);
            variable_group(alias, "retained", {std::vector<IntRef>{retained}});
            branch(alias, std::vector<Gecode::Model::IntExpr>{aliased}, INT_VAR_NONE(), INT_VAL_MIN());
            CompiledModel unkept = alias.compile(ModelCompileLevel::Basic);
            std::unique_ptr<ModelSpace> unkept_root = unkept.root();
            const auto groups = unkept.variable_groups();
            const ModelVariableGroup* retained_group = nullptr;
            for (const ModelVariableGroup& group : groups)
                if (group.type == ModelVariableType::Integer && group.source == ModelVariableGroupSource::Explicit)
                    retained_group = &group;
            if (!retained_group || unkept_root->int_values(*retained_group) != std::vector<int>({1}))
                return false;
            bool rejected = false, rejected_tamper = false;
            for (const ModelVariableGroup& group : groups)
                if (group.type == ModelVariableType::Integer && group.source == ModelVariableGroupSource::Branch) {
                    try {
                        (void)unkept_root->int_values(group);
                    } catch (const ModelInvalidArgument&) {
                        rejected = true;
                    }
                    ModelVariableGroup tampered = group;
                    tampered.source = retained_group->source;
                    tampered.name = retained_group->name;
                    tampered.variables = retained_group->variables;
                    try {
                        (void)unkept_root->int_values(tampered);
                    } catch (const ModelInvalidArgument&) {
                        rejected_tamper = true;
                    }
                }
            if (!rejected || !rejected_tamper || unkept_root->var(retained).val() != 1)
                return false;
            Gecode::Model promoted(alias);
            IntRef promoted_ref = promoted.keep(aliased);
            CompiledModel kept = promoted.compile(ModelCompileLevel::Basic);
            std::unique_ptr<ModelSpace> kept_root = kept.root();
            if (kept_root->var(promoted_ref).val() != 1)
                return false;
            for (const ModelVariableGroup& group : kept.variable_groups())
                if (group.type == ModelVariableType::Integer && group.source == ModelVariableGroupSource::Branch &&
                    kept_root->int_values(group) != std::vector<int>({1}))
                    return false;
            return true;
        }

        RetentionContract integer_keep("Model::Lifecycle::Retention::Integer::Keep", kept_integer_aux_reads_back);
        RetentionContract integer_callbacks("Model::Lifecycle::Retention::Integer::Callbacks", integer_aux_callbacks);
        RetentionContract integer_groups("Model::Lifecycle::Retention::Integer::Groups", integer_aux_groups);

        /// A kept Boolean auxiliary reads back at both levels and in clones,
        /// while an unkept auxiliary group and a forged copy are rejected.
        bool
        kept_boolean_aux_reads_back() {
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model ancestor;
                BoolRef decision = ancestor.bool_var();
                BoolAux assigned = ancestor.bool_aux(1, 1);
                BoolAux promoted = ancestor.bool_aux(1, 1);
                auto pair = ancestor.bool_auxs(2, 0, 1);
                rel(ancestor, assigned, IRT_EQ, 1);
                rel(ancestor, pair[0], BOT_OR, pair[1], 1);
                clause(ancestor, BOT_OR, {pair[0]}, {pair[1]}, 1);
                linear(ancestor, pair, IRT_LQ, 1);
                linear(ancestor, IntArgs({1, 1}), pair, IRT_EQ, 1, eqv(assigned));
                branch(ancestor, {decision, pair[0], pair[1]}, BOOL_VAR_NONE(), BOOL_VAL_MIN());
                variable_group(ancestor, "aux", {{}, pair});
                Gecode::Model model(ancestor);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                BoolRef kept = model.keep(promoted);
                Gecode::Model foreign;
                try {
                    (void)model.keep(foreign.bool_aux());
                    return check(false, "keep rejects a foreign Boolean auxiliary");
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                auto compiled = model.compile(level);
                auto root = compiled.root();
                if (!check(root->status() != SS_FAILED && root->var(kept).val() == 1,
                           "a kept Boolean auxiliary reads back"))
                    return false;
                auto clone = std::unique_ptr<ModelSpace>(root->clone());
                if (!check(clone->var(kept).val() == 1, "a kept Boolean auxiliary reads back in a clone"))
                    return false;
                bool rejected = false, forged = false;
                for (const auto& group : compiled.variable_groups())
                    if (group.type == ModelVariableType::Boolean && group.name == "aux") {
                        try {
                            (void)root->bool_values(group);
                        } catch (const ModelInvalidArgument&) {
                            rejected = true;
                        }
                        auto changed = group;
                        changed.variables.clear();
                        try {
                            (void)root->bool_values(changed);
                        } catch (const ModelInvalidArgument&) {
                            forged = true;
                        }
                    }
                if (!check(rejected && forged, "an unkept Boolean auxiliary group and a forged copy are rejected"))
                    return false;
                DFS<ModelSpace> search(compiled.root().get());
                unsigned int solutions = 0;
                while (std::unique_ptr<ModelSpace> solution{search.next()}) {
                    if (!check(solution->var(decision).assigned(), "search assigns the Boolean decision"))
                        return false;
                    ++solutions;
                }
                if (!check(solutions == 2, "search finds both Boolean decisions"))
                    return false;
            }
            return true;
        }

        /// A reified relation over fixed Boolean auxiliaries fails exactly
        /// when its eqv, imp or rimp truth table is false.
        bool
        reified_boolean_aux_relation_follows_truth_table() {
            for (int left = 0; left <= 1; left++)
                for (int right = 0; right <= 1; right++)
                    for (int control = 0; control <= 1; control++)
                        for (int mode = 0; mode < 3; mode++) {
                            Gecode::Model model;
                            BoolAux a = model.bool_aux(left, left);
                            BoolAux b = model.bool_aux(right, right);
                            BoolAux q = model.bool_aux(control, control);
                            rel(model, a, IRT_LQ, b, mode == 0 ? eqv(q) : (mode == 1 ? imp(q) : rimp(q)));
                            const bool relation = left <= right;
                            const bool expected = mode == 0 ? relation == static_cast<bool>(control)
                                                            : (mode == 1 ? !control || relation : !relation || control);
                            if (!check((model.compile().root()->status() != SS_FAILED) == expected,
                                       "a reified Boolean auxiliary relation follows its truth table"))
                                return false;
                        }
            return true;
        }

        /// A clause over fixed Boolean auxiliaries fails exactly when it is false.
        bool
        boolean_aux_clause_follows_truth_table() {
            for (int positive = 0; positive <= 1; positive++)
                for (int negative = 0; negative <= 1; negative++) {
                    Gecode::Model model;
                    BoolAux a = model.bool_aux(positive, positive);
                    BoolAux b = model.bool_aux(negative, negative);
                    clause(model, BOT_OR, {a}, {b}, 1);
                    if (!check((model.compile().root()->status() != SS_FAILED) ==
                                   static_cast<bool>(positive || !negative),
                               "a Boolean auxiliary clause follows its truth table"))
                        return false;
                }
            return true;
        }

        /// Channel, extensional and element postings over a Boolean auxiliary
        /// keep the retained values readable.
        bool
        boolean_aux_postings_keep_values_readable() {
            Gecode::Model model;
            BoolRef readable = model.bool_var(1, 1);
            BoolAux hidden = model.bool_aux(1, 1);
            IntRef as_integer = model.int_var(1, 1);
            channel(model, hidden, as_integer);
            rel(model, hidden, IRT_EQ, readable);
            TupleSet tuples(2);
            tuples.add(IntArgs({1, 1}));
            tuples.finalize();
            extensional(model, std::vector<Gecode::Model::BoolExpr>{readable, hidden}, tuples);
            BoolAux element_result = model.bool_aux(1, 1);
            element(model, std::vector<Gecode::Model::BoolExpr>{hidden, readable}, model.int_var(0, 0), 0,
                    element_result);
            auto compiled = model.compile(ModelCompileLevel::Basic);
            auto root = compiled.root();
            return check(root->status() != SS_FAILED && root->var(readable).val() == 1 &&
                             root->var(as_integer).val() == 1,
                         "postings over a Boolean auxiliary keep the retained values readable");
        }

        /// A custom propagator declared over a Boolean auxiliary posts once.
        bool
        boolean_aux_callback_dependency_posts() {
            Gecode::Model model;
            BoolRef readable = model.bool_var(1, 1);
            BoolAux hidden = model.bool_aux();
            rel(model, hidden, IRT_EQ, readable);
            auto posts = std::make_shared<unsigned int>(0);
            post(model, "Boolean auxiliary dependency", {{}, {hidden}},
                 ModelPropagatorCallback([hidden, posts](ModelPropagatorContext& context) {
                     ++*posts;
                     rel(context.home(), context.var(hidden), IRT_EQ, 1);
                 }));
            auto compiled = model.compile();
            auto root = compiled.root();
            auto clone = std::unique_ptr<ModelSpace>(root->clone());
            return check(clone->status() != SS_FAILED && clone->var(readable).val() == 1 && *posts == 1,
                         "a custom propagator over a Boolean auxiliary posts once");
        }

        /// Boolean auxiliaries serve as optional presences, and an invalid
        /// presence is rejected without changing the model.
        bool
        boolean_aux_optional_presences() {
            Gecode::Model model;
            IntRef zero = model.int_var(0, 0), one = model.int_var(1, 1);
            BoolAux present = model.bool_aux(1, 1);
            BoolRef retained = model.bool_var(1, 1);
            rel(model, std::vector<Gecode::Model::OptionalIntExpr>{{zero, present}, {one, retained}}, IRT_LQ);
            BoolAux false_value = model.bool_aux(0, 0);
            BoolRef true_value = model.bool_var(1, 1);
            rel(model, std::vector<Gecode::Model::OptionalBoolExpr>{{false_value, retained}, {true_value, present}},
                IRT_LQ);
#ifdef GECODE_HAS_FLOAT_VARS
            FloatRef floating = model.float_var(2.0, 2.0);
            member(model, std::vector<Gecode::Model::OptionalFloatExpr>{{floating, present}}, floating);
#endif
#ifdef GECODE_HAS_SET_VARS
            SetRef set = model.set_var(IntSet(1, 1), IntSet(1, 1), 1, 1);
            member(model, std::vector<Gecode::Model::OptionalSetExpr>{{set, present}}, set);
#endif
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            const auto revision = Inspector::revision(model);
            try {
                rel(model, std::vector<Gecode::Model::OptionalIntExpr>{{zero, BoolAux()}}, IRT_LQ);
                return check(false, "an invalid optional presence is rejected");
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            return check(Inspector::revision(model) == revision && model.compile().root()->status() != SS_FAILED,
                         "a rejected optional presence leaves the model unchanged");
        }

        /// Keep rejects a Boolean auxiliary created after the copy, and the
        /// group of a promoted auxiliary reads back while a foreign group is
        /// rejected.
        bool
        promoted_boolean_aux_group_reads_back() {
            Gecode::Model source;
            Gecode::Model child(source);
            BoolAux late = source.bool_aux();
            try {
                (void)child.keep(late);
                return check(false, "keep rejects a Boolean auxiliary created after the copy");
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            Gecode::Model promoted;
            BoolAux auxiliary = promoted.bool_aux(1, 1);
            variable_group(promoted, "promoted", {{}, {auxiliary}});
            BoolRef readable = promoted.keep(auxiliary);
            const auto compiled = promoted.compile();
            const auto groups = compiled.variable_groups();
            if (!check(groups.size() == 1 &&
                           compiled.root()->bool_values(groups[0]) == std::vector<unsigned char>({1}) &&
                           compiled.root()->var(readable).val() == 1,
                       "the group of a promoted Boolean auxiliary reads back"))
                return false;
            Gecode::Model other;
            variable_group(other, "promoted", {{}, {other.bool_var(1, 1)}});
            const auto foreign = other.compile().variable_groups()[0];
            try {
                (void)compiled.root()->bool_values(foreign);
                return check(false, "Boolean readback rejects a foreign group");
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            return true;
        }

        /// An output callback reads a retained Boolean equal to an auxiliary.
        bool
        boolean_output_callback_reads_retained() {
            Gecode::Model model;
            BoolAux hidden = model.bool_aux(1, 1);
            BoolRef shown = model.bool_var(1, 1);
            rel(model, hidden, IRT_EQ, shown);
            output_callback(model, "Boolean retained callback", {{}, {shown}}, [shown](ModelOutputContext& context) {
                context.stream() << context.bool_value(0) << context.value(shown);
            });
            const auto compiled = model.compile(ModelCompileLevel::Basic);
            auto root = compiled.root();
            auto clone = std::unique_ptr<ModelSpace>(root->clone());
            std::ostringstream rendered;
            compiled.render(rendered, *clone);
            return check(rendered.str() == "11" &&
                             clone->values(std::vector<BoolRef>{shown}) == std::vector<unsigned char>({1}),
                         "an output callback reads a retained Boolean");
        }

        RetentionContract boolean_keep("Model::Lifecycle::Retention::Boolean::Keep", kept_boolean_aux_reads_back);
        RetentionContract boolean_reified_relation("Model::Lifecycle::Retention::Boolean::ReifiedRelation",
                                                   reified_boolean_aux_relation_follows_truth_table);
        RetentionContract boolean_clause("Model::Lifecycle::Retention::Boolean::Clause",
                                         boolean_aux_clause_follows_truth_table);
        RetentionContract boolean_postings("Model::Lifecycle::Retention::Boolean::Postings",
                                           boolean_aux_postings_keep_values_readable);
        RetentionContract boolean_callback_dependency("Model::Lifecycle::Retention::Boolean::CallbackDependency",
                                                      boolean_aux_callback_dependency_posts);
        RetentionContract boolean_optional_presence("Model::Lifecycle::Retention::Boolean::OptionalPresence",
                                                    boolean_aux_optional_presences);
        RetentionContract boolean_promoted_group("Model::Lifecycle::Retention::Boolean::PromotedGroup",
                                                 promoted_boolean_aux_group_reads_back);
        RetentionContract boolean_output_callback("Model::Lifecycle::Retention::Boolean::OutputCallback",
                                                  boolean_output_callback_reads_retained);
    } // namespace

    class AuxiliaryElement : public Test::Base {
    public:
        AuxiliaryElement() : Test::Base("Model::Lifecycle::Retention::AuxiliaryElement") {}
        bool
        run() override {
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model model;
                IntAux index = model.int_aux(5, 5);
                IntAux result = model.int_aux(11, 11);
                element(model, IntArgs({7, 11, 13}), index, -4, result);
                auto values = model.int_vars(2, 3, 3);
                IntAux selected = model.int_aux(3, 3);
                element(model, std::vector<IntRef>{values[0], values[1]}, index, -4, selected);
                BoolRef flag = model.bool_var(1, 1);
                element(model, IntArgs({0, 1, 0}), index, -4, flag);
                auto boolean_values = model.bool_vars(2, 1, 1);
                element(model, std::vector<BoolRef>{boolean_values[0], boolean_values[1]}, index, -4, flag);
                BoolAux closed = model.bool_aux(0, 0);
                IntAux closed_index = model.int_aux(4, 4);
                std::vector<Gecode::Model::BoolExpr> open_values{closed, boolean_values[0]};
                element(model, open_values, closed_index, -4, 0);
                element(model, open_values, index, -4, 1);
                IntAux column = model.int_aux(11, 11);
                IntAux row = model.int_aux(21, 21);
                IntAux matrix_result = model.int_aux(11, 11);
                element(model, IntArgs({2, 3, 5, 7, 11, 13}), column, -10, 3, row, -20, 2, matrix_result);
                auto matrix_values = model.int_vars(6, 11, 11);
                element(model, std::vector<IntRef>(matrix_values.begin(), matrix_values.end()), column, -10, 3, row,
                        -20, 2, matrix_result);
                BoolRef matrix_flag = model.bool_var(1, 1);
                element(model, IntArgs({0, 0, 0, 0, 1, 0}), column, -10, 3, row, -20, 2, matrix_flag);
                auto matrix_boolean_values = model.bool_vars(6, 1, 1);
                element(model, std::vector<BoolRef>(matrix_boolean_values.begin(), matrix_boolean_values.end()), column,
                        -10, 3, row, -20, 2, matrix_flag);
                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto revision = Inspector::revision(model);
                try {
                    element(model, IntArgs({7, 11, 13}), index + 1, -4, result);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    element(model, IntArgs({7, 11, 13}), index, -4, result + 1);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                for (int invalid : {-1, 2}) {
                    try {
                        element(model, open_values, index, -4, invalid);
                        return false;
                    } catch (const ModelInvalidArgument&) {
                        // Expected
                    }
                }
                try {
                    element(model, IntArgs({2, 3, 5, 7, 11, 13}), column + 1, -10, 3, row, -20, 2, matrix_result);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                if (Inspector::revision(model) != revision || model.compile(level).root()->status() == SS_FAILED)
                    return false;
            }
            return true;
        }
    } auxiliary_element;

    // Posting checks with file-local fixtures, named by posting family
    // (Model::Posting::Int::).
    static unsigned int
    relation_solutions(IntRelType relation) {
        Gecode::Model model;
        auto x = model.int_vars(2, 0, 2);
        switch (relation) {
        case IRT_EQ:
            rel(model, x[0] == x[1]);
            break;
        case IRT_NQ:
            rel(model, x[0] != x[1]);
            break;
        case IRT_LQ:
            rel(model, x[0] <= x[1]);
            break;
        case IRT_LT:
            rel(model, x[0] < x[1]);
            break;
        case IRT_GQ:
            rel(model, x[0] >= x[1]);
            break;
        case IRT_GR:
            rel(model, x[0] > x[1]);
            break;
        }
        branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
        CompiledModel compiled = std::move(model).compile(ModelCompileLevel::Direct);
        DFS<ModelSpace> search(compiled.root().get());
        unsigned int count = 0;
        while (std::unique_ptr<ModelSpace> solution{search.next()})
            ++count;
        return count;
    }

    /// Count solutions of a 2x2 grid whose first row sums to three.
    static unsigned int
    row_sum_solutions() {
        Gecode::Model model;
        auto x = model.int_vars(4, 0, 2);
        auto grid = model.matrix(x, 2, 2);
        linear(model, grid.row(0), IRT_EQ, 3);
        branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
        CompiledModel compiled = std::move(model).compile(ModelCompileLevel::Direct);
        DFS<ModelSpace> search(compiled.root().get());
        unsigned int count = 0;
        while (std::unique_ptr<ModelSpace> solution{search.next()}) {
            if (solution->var(x[0]).val() + solution->var(x[1]).val() != 3)
                return 0;
            ++count;
        }
        return count;
    }

    /// Count solutions of 2*v0 + 0*v1 + v0 == 3 with v0, v1 in 0..3, posting
    /// the repeated and zero-weighted terms over Aux or Ref handles.
    static unsigned int
    repeated_term_solutions(bool auxiliary) {
        Gecode::Model model;
        IntRef v0, v1;
        const IntArgs coefficients({2, 0, 1});
        if (auxiliary) {
            auto a = model.int_auxs(2, 0, 3);
            v0 = model.keep(a[0]);
            v1 = model.keep(a[1]);
            linear(model, coefficients, std::vector<IntAux>{a[0], a[1], a[0]}, IRT_EQ, 3);
        } else {
            v0 = model.int_var(0, 3);
            v1 = model.int_var(0, 3);
            linear(model, coefficients, std::vector<IntRef>{v0, v1, v0}, IRT_EQ, 3);
        }
        branch(model, {v0, v1}, INT_VAR_NONE(), INT_VAL_MIN());
        CompiledModel compiled = std::move(model).compile(ModelCompileLevel::Direct);
        DFS<ModelSpace> search(compiled.root().get());
        unsigned int count = 0;
        while (std::unique_ptr<ModelSpace> solution{search.next()}) {
            if (solution->var(v0).val() != 1)
                return 0;
            ++count;
        }
        return count;
    }

    class LinearRelations : public Test::Base {
    public:
        LinearRelations() : Test::Base("Model::Posting::Int::LinearRelations") {}
        bool
        run() override {
            return row_sum_solutions() == 2 * 3 * 3 && repeated_term_solutions(false) == 4 &&
                   repeated_term_solutions(true) == 4 && relation_solutions(IRT_EQ) == 3 &&
                   relation_solutions(IRT_NQ) == 6 && relation_solutions(IRT_LQ) == 6 &&
                   relation_solutions(IRT_LT) == 3 && relation_solutions(IRT_GQ) == 6 &&
                   relation_solutions(IRT_GR) == 3;
        }
    } linear_relations;

    class DirectAffine : public Space {
    public:
        IntVarArray x;
        DirectAffine(IntRelType relation) : x(*this, 3, 0, 3) {
            IntArgs coefficients({2, -3, 1});
            linear(*this, coefficients, x, relation, -1);
            branch(*this, x, INT_VAR_NONE(), INT_VAL_MIN());
        }
        DirectAffine(DirectAffine& s) : Space(s) {
            x.update(*this, s.x);
        }
        Space*
        copy() override {
            return new DirectAffine(*this);
        }
    };

    static unsigned int
    direct_affine_solutions(IntRelType relation) {
        DFS<DirectAffine> search(std::make_unique<DirectAffine>(relation).get());
        unsigned int count = 0;
        while (std::unique_ptr<DirectAffine> solution{search.next()})
            ++count;
        return count;
    }

    static unsigned int
    model_affine_solutions(IntRelType relation) {
        Gecode::Model model;
        auto x = model.int_vars(3, 0, 3);
        Gecode::Model::IntExpr expression = 2 * x[0] - 3 * x[1] + x[2] + 2;
        switch (relation) {
        case IRT_LQ:
            rel(model, expression <= 1);
            break;
        case IRT_GR:
            rel(model, expression > 1);
            break;
        default:
            return 0;
        }
        branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
        CompiledModel compiled = std::move(model).compile(ModelCompileLevel::Direct);
        DFS<ModelSpace> search(compiled.root().get());
        unsigned int count = 0;
        while (std::unique_ptr<ModelSpace> solution{search.next()})
            ++count;
        return count;
    }

    class GeneralAffineLowering : public Test::Base {
    public:
        GeneralAffineLowering() : Test::Base("Model::Posting::Int::GeneralAffineLowering") {}
        bool
        run() override {
            const unsigned int direct_lq = direct_affine_solutions(IRT_LQ);
            const unsigned int direct_gr = direct_affine_solutions(IRT_GR);
            return direct_lq > 0 && direct_gr > 0 && model_affine_solutions(IRT_LQ) == direct_lq &&
                   model_affine_solutions(IRT_GR) == direct_gr;
        }
    } general_affine_lowering;

    class DistinctValidation : public Test::Base {
    public:
        DistinctValidation() : Test::Base("Model::Posting::Int::DistinctValidation") {}
        bool
        run() override {
            Gecode::Model model;
            IntRef ordinary = model.int_var(0, 2);
            // Read after the expected exception, which the analyzer does not model
            // NOLINTBEGIN(clang-analyzer-deadcode.DeadStores)
            IntRef high = model.int_var(Int::Limits::max, Int::Limits::max);
            const std::size_t operations = model.operation_count();
            // NOLINTEND(clang-analyzer-deadcode.DeadStores)
            try {
                distinct(model, {ordinary, ordinary});
                return false;
            } catch (const Int::ArgumentSame&) {
                // Expected
            }
            if (model.operation_count() != operations)
                return false;
            try {
                distinct(model, {high + 1, ordinary});
                return false;
            } catch (const Int::OutOfLimits&) {
                // Expected
            }
            return model.operation_count() == operations;
        }
    } distinct_validation;

    class NativeVariableLinear : public Space {
    public:
        IntVarArray integers;
        BoolVarArray booleans;
        IntVar right;
        BoolVar control;
        NativeVariableLinear(bool boolean, int value)
            : integers(*this, 2, 1, 1), booleans(*this, 2, 1, 1), right(*this, value, value), control(*this, 1, 1) {
            if (boolean)
                linear(*this, IntArgs({1, 2}), booleans, IRT_EQ, right, Reify(control));
            else
                linear(*this, IntArgs({1, 2}), integers, IRT_EQ, right, Reify(control));
        }
        NativeVariableLinear(NativeVariableLinear& s) : Space(s) {
            integers.update(*this, s.integers);
            booleans.update(*this, s.booleans);
            right.update(*this, s.right);
            control.update(*this, s.control);
        }
        Space*
        copy() override {
            return new NativeVariableLinear(*this);
        }
    };

    class NativeCardinalities : public Space {
    public:
        IntVarArray values;
        NativeCardinalities(const IntSetArgs& cardinalities) : values(*this, 2, 0, 1) {
            rel(*this, values[0], IRT_EQ, 0);
            rel(*this, values[1], IRT_EQ, 1);
            count(*this, values, cardinalities);
        }
        NativeCardinalities(NativeCardinalities& s) : Space(s) {
            values.update(*this, s.values);
        }
        Space*
        copy() override {
            return new NativeCardinalities(*this);
        }
    };

    class NativeOverloads : public Test::Base {
    public:
        NativeOverloads() : Test::Base("Model::Posting::Int::NativeOverloads") {}
        bool
        run() override {
            for (bool boolean : {false, true})
                for (int value : {2, 3}) {
                    NativeVariableLinear native(boolean, value);
                    Gecode::Model symbolic;
                    IntRef right = symbolic.int_var(value, value);
                    BoolRef control = symbolic.bool_var(1, 1);
                    if (boolean) {
                        auto variables = symbolic.bool_auxs(2, 1, 1);
                        linear(symbolic, IntArgs({1, 2}), variables, IRT_EQ, right, eqv(control));
                    } else {
                        auto variables = symbolic.int_auxs(2, 1, 1);
                        linear(symbolic, IntArgs({1, 2}), variables, IRT_EQ, right, eqv(control));
                    }
                    auto root = symbolic.compile().root();
                    if ((native.status() == SS_FAILED) != (root->status() == SS_FAILED))
                        return false;
                }
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            for (ModelCompileLevel level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                Gecode::Model model;
                auto integers = model.int_auxs(2, 1, 1);
                IntRef sum = model.int_var(2, 2);
                BoolRef control = model.bool_var(1, 1);
                linear(model, IntArgs({1, 1}), integers, IRT_EQ, sum, eqv(control));
                linear(model, integers, IRT_EQ, sum);
                linear(model, IntArgs({1, 1}), std::vector<IntAux>{integers[0], integers[1]}, IRT_EQ, sum);
                linear(model, IntArgs({1, 1}), {integers[0], integers[1]}, IRT_EQ, sum);
                linear(model, IntArgs({1}), std::vector<IntRef>{sum}, IRT_EQ, sum);
                linear(model, IntArgs({1}), std::vector<Gecode::Model::IntExpr>{integers[0] + 1}, IRT_EQ, sum);

                auto booleans = model.bool_auxs(2, 1, 1);
                IntAux weighted = model.int_aux(3, 3);
                IntAux unweighted = model.int_aux(2, 2);
                linear(model, IntArgs({1, 2}), booleans, IRT_EQ, weighted, eqv(control));
                linear(model, booleans, IRT_EQ, unweighted, eqv(control));
                linear(model, std::vector<BoolAux>{booleans[0], booleans[1]}, IRT_EQ, unweighted);
                linear(model, {booleans[0], booleans[1]}, IRT_EQ, unweighted);

                auto values = model.int_auxs(3, 0, 1);
                rel(model, values[0] == 0);
                rel(model, values[1] == 0);
                rel(model, values[2] == 1);
                int allowed_zero[] = {0, 2};
                IntSetArgs cardinalities(2);
                cardinalities[0] = IntSet(allowed_zero, 2);
                cardinalities[1] = IntSet(1, 1);
                count(model, values, cardinalities);
                IntAux zeros = model.int_aux(2, 2);
                count(model, values, 0, IRT_EQ, zeros);
                IntAux selector = model.int_aux(1, 1);
                element(model, values, selector, 0);

                // Read after the expected exception, which the analyzer does not model
                // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
                const auto revision = Inspector::revision(model);
                try {
                    linear(model, integers, IRT_EQ, sum + 1);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    count(model, values, 0, IRT_EQ, zeros + 1);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    count(model, std::vector<Gecode::Model::IntExpr>{values[0] + 1}, cardinalities);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                try {
                    element(model, std::vector<Gecode::Model::IntExpr>{values[0] + 1}, selector, 0);
                    return false;
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                if (Inspector::revision(model) != revision || model.compile(level).root()->status() == SS_FAILED)
                    return false;

                Gecode::Model hole;
                auto one = hole.int_auxs(2, 0, 1);
                rel(hole, one[0] == 0);
                rel(hole, one[1] == 1);
                count(hole, one, cardinalities);
                NativeCardinalities native(cardinalities);
                if (native.status() != hole.compile(level).root()->status() || native.status() != SS_FAILED)
                    return false;
            }
            return true;
        }
    } native_overloads;

} // namespace Test::Model

// STATISTICS: test-model
