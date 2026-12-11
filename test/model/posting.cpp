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

/*
 * Posting tests: argument shapes, collection relations, expression
 * arrays and posting errors.
 */

#include <gecode/model.hh>
#include <gecode/model/records/element.hh>
#include <gecode/model/flatzinc.hh>
#include <gecode/minimodel.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <iterator>
#include <memory>
#include <sstream>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::Inspector;

    class NativeCollectionRelation : public Space {
    public:
        IntVarArray variables;
        NativeCollectionRelation(IntRelType relation, const std::vector<int>& left, const std::vector<int>* right,
                                 IntPropLevel ipl)
            : variables(*this, 4, 0, 2) {
            dom(*this, variables[0], IntSet({0, 2}));
            dom(*this, variables[1], IntSet({0, 1}));
            IntVarArgs a(static_cast<int>(left.size()));
            for (std::size_t i = 0; i < left.size(); i++)
                a[i] = variables[left[i]];
            if (right) {
                IntVarArgs b(static_cast<int>(right->size()));
                for (std::size_t i = 0; i < right->size(); i++)
                    b[i] = variables[(*right)[i]];
                rel(*this, a, relation, b, ipl);
            } else {
                rel(*this, a, relation, ipl);
            }
            branch(*this, variables, INT_VAR_NONE(), INT_VAL_MIN());
        }
        NativeCollectionRelation(NativeCollectionRelation& other) : Space(other) {
            variables.update(*this, other.variables);
        }
        Space*
        copy() override {
            return new NativeCollectionRelation(*this);
        }
    };

    bool
    check_collection_relation(ModelCompileLevel level, IntRelType relation, const std::vector<int>& left,
                              const std::vector<int>* right = nullptr, IntPropLevel ipl = IPL_DEF) {
        NativeCollectionRelation native(relation, left, right, ipl);
        Gecode::Model model;
        const auto variables = model.int_vars(4, 0, 2);
        dom(model, {variables[0]}, IntSet({0, 2}));
        dom(model, {variables[1]}, IntSet({0, 1}));
        std::vector<Gecode::Model::IntExpr> a, b;
        for (int i : left)
            a.emplace_back(variables[i]);
        if (right) {
            for (int i : *right)
                b.emplace_back(variables[i]);
            rel(model, a, relation, b, ipl);
        } else {
            rel(model, a, relation, ipl);
        }
        branch(model, variables, INT_VAR_NONE(), INT_VAL_MIN());
        auto root = model.compile(level).root();
        const auto status = native.status();
        if (root->status() != status)
            return false;
        if (status == SS_FAILED)
            return true;
        for (int i = 0; i < 4; i++) {
            IntVarValues expected(native.variables[i]), actual(root->var(variables[i]));
            while (expected() && actual()) {
                if (expected.val() != actual.val())
                    return false;
                ++expected;
                ++actual;
            }
            if (expected() || actual())
                return false;
        }
        std::set<std::vector<int>> expected, actual;
        DFS<NativeCollectionRelation> native_search(&native);
        while (auto* raw = native_search.next()) {
            std::unique_ptr<NativeCollectionRelation> solution(raw);
            std::vector<int> values;
            values.reserve(4);
            for (int i = 0; i < 4; i++)
                values.push_back(solution->variables[i].val());
            expected.insert(std::move(values));
        }
        DFS<ModelSpace> model_search(root.get());
        while (auto* raw = model_search.next()) {
            std::unique_ptr<ModelSpace> solution(raw);
            actual.insert(solution->values(variables));
        }
        return expected == actual;
    }

    class CollectionRelations : public Test::Base {
    public:
        CollectionRelations() : Base("Model::Posting::Collections::Native") {}
        bool
        run() override {
            const std::vector<std::vector<int>> unary = {{0, 1, 2}, {0, 0, 2}, {}, {0}, {0, 0}};
            const std::vector<std::pair<std::vector<int>, std::vector<int>>> binary = {
                {{0, 1}, {2, 3}}, {{}, {}},         {{0}, {0, 1}}, {{0, 1}, {0}},
                {{0, 1}, {0, 1}}, {{0, 0}, {2, 2}}, {{}, {0, 1}},  {{0, 1}, {}}};
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic}) {
                for (auto relation : {IRT_EQ, IRT_NQ, IRT_LT, IRT_LQ, IRT_GR, IRT_GQ}) {
                    for (const auto& shape : unary)
                        if (!check_collection_relation(level, relation, shape))
                            return false;
                    for (const auto& shape : binary)
                        if (!check_collection_relation(level, relation, shape.first, &shape.second))
                            return false;
                }
                const std::vector<int> other = {2, 3};
                if (!check_collection_relation(level, IRT_EQ, {0, 1}, nullptr, IPL_BND) ||
                    !check_collection_relation(level, IRT_EQ, {0, 1}, &other, IPL_BND))
                    return false;
            }
            return true;
        }
    } collection_relations;

    class CollectionRelationValidation : public Test::Base {
    public:
        CollectionRelationValidation() : Base("Model::Posting::Collections::Validation") {}
        bool
        run() override {
            const auto unknown = static_cast<IntRelType>(99);
            const std::vector<int> empty;
            NativeCollectionRelation native_empty(unknown, empty, nullptr, IPL_DEF);
            NativeCollectionRelation native_single(unknown, {0}, nullptr, IPL_DEF);
            if (native_empty.status() == SS_FAILED || native_single.status() == SS_FAILED)
                return false;
            try {
                NativeCollectionRelation invalid(unknown, {0, 1}, nullptr, IPL_DEF);
                return false;
            } catch (const Int::UnknownRelation&) {
                // Expected
            }
            try {
                NativeCollectionRelation invalid(unknown, empty, &empty, IPL_DEF);
                return false;
            } catch (const Int::UnknownRelation&) {
                // Expected
            }

            Gecode::Model model, foreign;
            const auto x = model.int_vars(2, 0, 2);
            const auto other = foreign.int_var(0, 2);
            const auto revision = Inspector::revision(model);
            const auto count = model.operation_count();
            rel(model, Gecode::Model::IntExprArgs(), unknown);
            rel(model, {x[0]}, unknown);
            rel(model, {x[0]}, IRT_LT);
            try {
                rel(model, {x[0], x[1]}, unknown);
                return false;
            } catch (const Int::UnknownRelation&) {
                // Expected
            }
            const Gecode::Model::IntExprArgs no_terms;
            try {
                rel(model, no_terms, unknown, no_terms);
                return false;
            } catch (const Int::UnknownRelation&) {
                // Expected
            }
            try {
                rel(model, {x[0] + 1}, IRT_LT);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            try {
                rel(model, {Gecode::Model::IntExpr(1)}, IRT_EQ);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            try {
                rel(model, {other}, IRT_EQ);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                rel(model, {x[0]}, IRT_NQ, {other, x[1]});
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                rel(model, no_terms, IRT_LQ, other);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            try {
                rel(model, {IntRef()}, IRT_EQ);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            if (Inspector::revision(model) != revision || model.operation_count() != count)
                return false;
            Gecode::Model copied(model);
            const auto late = model.int_var(0, 2);
            try {
                rel(copied, {late}, IRT_EQ);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            return Inspector::revision(copied) == revision && copied.operation_count() == count;
        }
    } collection_relation_validation;

    class ReificationControlValidation : public Test::Base {
    public:
        ReificationControlValidation() : Base("Model::Posting::Arguments::ReificationControls") {}
        /// Return \a valid with its mode byte replaced by an unsupported mode.
        static Gecode::Model::Reify
        with_invalid_mode(Gecode::Model::Reify valid) {
            reinterpret_cast<unsigned char*>(&valid)[sizeof(std::uint64_t)] = 255;
            return valid;
        }
        /// Return \a valid with its literal byte replaced by an unknown literal.
        static Gecode::Model::Reify
        with_invalid_literal(Gecode::Model::Reify valid) {
            reinterpret_cast<unsigned char*>(&valid)[sizeof(std::uint64_t) + 1] = 3;
            return valid;
        }
        /**
         * Test whether every invalid control is rejected without a store change.
         * \a declare creates the operands in a model and returns the posting.
         */
        template <class Declare>
        static bool
        rejects_invalid_controls(Declare declare) {
            Gecode::Model model, foreign;
            const BoolRef control = model.bool_var(0, 1);
            const BoolRef other = foreign.bool_var(0, 1);
            const std::vector<Gecode::Model::Reify> invalid{eqv(BoolRef()),
                                                            imp(BoolRef()),
                                                            rimp(BoolRef()),
                                                            eqv(other),
                                                            with_invalid_mode(eqv(control)),
                                                            with_invalid_mode(eqv(true)),
                                                            with_invalid_literal(eqv(false))};
            auto post = declare(model);
            post(eqv(control));
            const auto revision = Inspector::revision(model);
            const auto count = model.operation_count();
            for (const Gecode::Model::Reify& q : invalid) {
                try {
                    post(q);
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                } catch (const ModelInvalidArgument&) {
                    // Expected
                }
                if (Inspector::revision(model) != revision || model.operation_count() != count)
                    return false;
            }
            return true;
        }
        /// Test whether literal controls keep the reified relation's meaning.
        template <class Declare>
        static bool
        keeps_literal_controls(Declare declare) {
            Gecode::Model satisfied, violated;
            declare(satisfied)(eqv(true));
            declare(violated)(eqv(false));
            return satisfied.compile().root()->status() != SS_FAILED &&
                   violated.compile().root()->status() == SS_FAILED;
        }
        bool
        run() override {
            // Each posted relation holds for every value of its operands.
            auto int_rel = [](Gecode::Model& m) {
                const IntRef x = m.int_var(1, 1), y = m.int_var(1, 1);
                return [&m, x, y](Gecode::Model::Reify q) { rel(m, x == y, q); };
            };
            auto int_compound = [](Gecode::Model& m) {
                const IntRef x = m.int_var(1, 1);
                return [&m, x](Gecode::Model::Reify q) { rel(m, x + 1 == 2, q); };
            };
            auto int_linear = [](Gecode::Model& m) {
                const std::vector<IntRef> x{m.int_var(2, 2)};
                return [&m, x](Gecode::Model::Reify q) { linear(m, IntArgs({1}), x, IRT_EQ, 2, q); };
            };
            auto int_count = [](Gecode::Model& m) {
                const std::vector<IntRef> x{m.int_var(1, 1)};
                const IntRef v = m.int_var(1, 1), n = m.int_var(1, 1);
                return [&m, x, v, n](Gecode::Model::Reify q) { count(m, x, v, IRT_EQ, n, q); };
            };
            auto int_dom = [](Gecode::Model& m) {
                const IntRef x = m.int_var(1, 2);
                return [&m, x](Gecode::Model::Reify q) { dom(m, x, IntSet(0, 3), q); };
            };
            auto bool_rel = [](Gecode::Model& m) {
                const BoolRef x = m.bool_var(1, 1);
                return [&m, x](Gecode::Model::Reify q) { rel(m, x, IRT_EQ, 1, q); };
            };
            auto bool_linear = [](Gecode::Model& m) {
                const std::vector<BoolRef> x{m.bool_var(1, 1)};
                return [&m, x](Gecode::Model::Reify q) { linear(m, IntArgs({1}), x, IRT_EQ, 1, q); };
            };
            auto bool_expression = [](Gecode::Model& m) {
                const BoolRef x = m.bool_var(1, 1), y = m.bool_var(0, 1);
                return [&m, x, y](Gecode::Model::Reify q) { rel(m, x || y, q); };
            };
            if (!rejects_invalid_controls(int_rel) || !rejects_invalid_controls(int_compound) ||
                !rejects_invalid_controls(int_linear) || !rejects_invalid_controls(int_count) ||
                !rejects_invalid_controls(int_dom) || !rejects_invalid_controls(bool_rel) ||
                !rejects_invalid_controls(bool_linear) || !rejects_invalid_controls(bool_expression) ||
                !keeps_literal_controls(int_rel) || !keeps_literal_controls(int_linear) ||
                !keeps_literal_controls(bool_linear))
                return false;
#ifdef GECODE_HAS_SET_VARS
            auto set_rel = [](Gecode::Model& m) {
                const SetRef a = m.set_var(IntSet(1, 1), IntSet(1, 1));
                return [&m, a](Gecode::Model::Reify q) { rel(m, a, SRT_EQ, a, q); };
            };
            if (!rejects_invalid_controls(set_rel) || !keeps_literal_controls(set_rel))
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            auto float_rel = [](Gecode::Model& m) {
                const FloatRef x = m.float_var(1, 1), y = m.float_var(1, 1);
                return [&m, x, y](Gecode::Model::Reify q) { rel(m, x, FRT_EQ, y, q); };
            };
            auto float_literal_rel = [](Gecode::Model& m) {
                const FloatRef x = m.float_var(1, 1);
                return [&m, x](Gecode::Model::Reify q) { rel(m, x, FRT_LQ, FloatVal(2), q); };
            };
            auto float_linear = [](Gecode::Model& m) {
                const std::vector<Gecode::Model::FloatExpr> x{m.float_var(1, 1)};
                return [&m, x](Gecode::Model::Reify q) {
                    linear(m, FloatValArgs(std::vector<FloatVal>{1}), x, FRT_EQ, FloatVal(1), q);
                };
            };
            auto float_expression = [](Gecode::Model& m) {
                const FloatRef x = m.float_var(1, 1);
                return
                    [&m, x](Gecode::Model::Reify q) { rel(m, Gecode::Model::FloatRelation(x + x, FRT_EQ, x + x), q); };
            };
            if (!rejects_invalid_controls(float_rel) || !rejects_invalid_controls(float_literal_rel) ||
                !rejects_invalid_controls(float_linear) || !rejects_invalid_controls(float_expression) ||
                !keeps_literal_controls(float_rel) || !keeps_literal_controls(float_literal_rel) ||
                !keeps_literal_controls(float_linear))
                // NOLINTNEXTLINE(readability-simplify-boolean-expr): the checks above depend on the configuration
                return false;
#endif
            return true;
        }
    } reification_control_validation;

    class PostingArgumentValidation : public Test::Base {
    public:
        PostingArgumentValidation() : Base("Model::Posting::Arguments::Shapes") {}
        /// A bit pattern outside IntPropLevel.
        static IntPropLevel
        invalid_level() {
            return static_cast<IntPropLevel>(std::to_underlying(IPL_FULL | IPL_DOM) + 1);
        }
        /// Test whether \a post throws \a Error and leaves \a model unchanged.
        template <class Error, class Post>
        static bool
        rejects(Gecode::Model& model, Post post) {
            const auto revision = Inspector::revision(model);
            const auto count = model.operation_count();
            try {
                post();
                return false;
            } catch (const Error&) {
                // Expected
            }
            return Inspector::revision(model) == revision && model.operation_count() == count;
        }
        /// Test whether every solution of \a model assigns \a x to \a expected.
        static bool
        solutions(Gecode::Model& model, IntRef x, const std::vector<int>& expected) {
            branch(model, std::vector<IntRef>{x}, INT_VAR_NONE(), INT_VAL_MIN());
            auto root = model.compile().root();
            DFS<ModelSpace> search(root.get());
            std::vector<int> actual;
            while (std::unique_ptr<ModelSpace> solution{search.next()})
                actual.push_back(solution->values({x})[0]);
            return actual == expected;
        }
        bool
        run() override {
            const IntPropLevel bad = invalid_level();
            const IntRelType bad_relation = static_cast<IntRelType>(std::to_underlying(IRT_GR) + 1);
            Gecode::Model model;
            const auto xs = model.int_vars(3, 0, 2);
            const auto bs = model.bool_vars(2, 0, 1);
            const std::vector<IntRef> x(xs.begin(), xs.end());
            const std::vector<IntRef> pair{x[0], x[1]};
            const std::vector<BoolRef> b(bs.begin(), bs.end());
            const IntRef i = model.int_var(0, 2), z = model.int_var(0, 2);
            // Integer posting.
            if (!rejects<ModelInvalidArgument>(model, [&] { distinct(model, x, bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { linear(model, IntArgs({1, 1}), pair, IRT_EQ, 1, bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { linear(model, IntArgs({1, 1}), pair, bad_relation, 1); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { count(model, x, 1, bad_relation, 1); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { count(model, x, 1, IRT_EQ, 1, bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { mult(model, x[0], x[1], x[2], bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { max(model, x, z, bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { nvalues(model, x, IRT_EQ, z, bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { circuit(model, 0, x, bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { distinct(model, x, IntSet({0}), bad); }) ||
                !rejects<Int::OutOfLimits>(model, [&] { distinct(model, x, IntSet(0, Int::Limits::max + 1)); }) ||
                !rejects<Int::OutOfLimits>(model,
                                           [&] { count(model, x, IntSet(0, Int::Limits::max + 1), IRT_EQ, 1); }) ||
                !rejects<ModelInvalidArgument>(model,
                                               [&] { channel(model, pair, std::vector<IntRef>{x[1], x[0]}, bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { element(model, IntArgs({0, 1, 2}), i, z, bad); }) ||
                !rejects<Int::OutOfLimits>(model, [&] { element(model, IntArgs({0, 1, 2}), i, INT_MIN, z); }) ||
                !rejects<Int::OutOfLimits>(model, [&] { element(model, x, i, -Int::Limits::max, z); }) ||
                !rejects<Int::OutOfLimits>(model,
                                           [&] { element(model, IntArgs({0, 1, 2, 3}), i, INT_MIN, 2, i, 0, 2, z); }) ||
                !rejects<Int::OutOfLimits>(
                    model, [&] { element(model, IntArgs({0, 1, 2, 3}), i, 0, 2, i, -Int::Limits::max, 2, z); }))
                return false;
            // An integer element picks entry selector + offset.
            Gecode::Model shifted;
            const IntRef si = shifted.int_var(-Int::Limits::max, -Int::Limits::max + 1), sz = shifted.int_var(0, 100);
            element(shifted, IntArgs({10, 20}), si, Int::Limits::max, sz);
            if (!solutions(shifted, sz, {10, 20}))
                return false;
            Gecode::Model shifted2d;
            const IntRef sc = shifted2d.int_var(-Int::Limits::max, -Int::Limits::max);
            const IntRef sr = shifted2d.int_var(Int::Limits::max - 1, Int::Limits::max),
                         cell = shifted2d.int_var(0, 100);
            element(shifted2d, IntArgs({10, 20, 30, 40}), sc, Int::Limits::max, 2, sr, -(Int::Limits::max - 1), 2,
                    cell);
            if (!solutions(shifted2d, cell, {10, 30}))
                return false;
            // Boolean posting.
            if (!rejects<ModelInvalidArgument>(model, [&] { rel(model, b[0], IRT_EQ, b[1], bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { rel(model, b[0], bad_relation, b[1]); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { rel(model, b[0], BOT_AND, b[1], b[0], bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { channel(model, b[0], z, bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { channel(model, b, z, 0, bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { linear(model, IntArgs({1, 1}), b, IRT_EQ, 1, bad); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { linear(model, IntArgs({1, 1}), b, bad_relation, 1); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { element(model, b, i, b[0], bad); }) ||
                !rejects<Int::OutOfLimits>(model, [&] { element(model, b, i, INT_MIN, b[0]); }))
                return false;
#ifdef GECODE_HAS_SET_VARS
            const SetRef s = model.set_var(IntSet::empty, IntSet(0, 2));
            const std::vector<SetRef> matrix{s, s, s, s};
            if (!rejects<Int::OutOfLimits>(model, [&] { element(model, std::vector<SetRef>{s, s}, i, INT_MIN, s); }) ||
                !rejects<Int::OutOfLimits>(model, [&] { element(model, IntSetArgs{IntSet(0, 0)}, i, INT_MIN, s); }) ||
                !rejects<Int::OutOfLimits>(model,
                                           [&] { element(model, matrix, i, Int::Limits::max, 2, i, 0, 2, s); }) ||
                !rejects<Int::OutOfLimits>(model, [&] { element(model, matrix, i, 0, 2, i, Int::Limits::max, 2, s); }))
                return false;
            // The column and row offsets are checked separately, as lowering
            // shifts each index by its own offset.
            Gecode::Model shifted_rows;
            const SetRef t = shifted_rows.set_var(IntSet::empty, IntSet(0, 2));
            const IntRef row = shifted_rows.int_var(1500000000, 1500000001), column = shifted_rows.int_var(0, 1);
            element(shifted_rows, std::vector<SetRef>{t, t, t, t}, column, 0, 2, row, 1500000000, 2, t);
            if (shifted_rows.operation_count() != 1 || shifted_rows.compile().root()->status() == SS_FAILED)
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            const FloatRef f = model.float_var(0, 1), g = model.float_var(0, 1);
            const FloatRelType bad_float = static_cast<FloatRelType>(std::to_underlying(FRT_GR) + 1);
            const std::vector<Gecode::Model::FloatExpr> fs{f, g};
            const FloatValArgs ones(std::vector<FloatVal>{1, 1});
            if (!rejects<ModelInvalidArgument>(model, [&] { rel(model, f, bad_float, g); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { rel(model, f, bad_float, FloatVal(1)); }) ||
                !rejects<ModelInvalidArgument>(model, [&] { linear(model, ones, fs, bad_float, FloatVal(1)); }) ||
                !rejects<ModelInvalidArgument>(model,
                                               [&] { linear(model, ones, fs, bad_float, FloatVal(1), eqv(b[0])); }) ||
                !rejects<ModelInvalidArgument>(
                    model, [&] { rel(model, Gecode::Model::FloatRelation(f + g, bad_float, f)); }) ||
                !rejects<Int::OutOfLimits>(
                    model, [&] { element(model, FloatValArgs(std::vector<FloatVal>{0, 1}), i, INT_MIN, f); }))
                return false;
#endif
            if (model.operation_count() != 0)
                return false;

            // Every IntPropLevel bit pattern is accepted, as natively.
            const IntPropLevel full = (IPL_DOM | IPL_FULL);
            Gecode::Model flags;
            const auto ys = flags.int_vars(3, 0, 2);
            const std::vector<IntRef> y(ys.begin(), ys.end());
            const std::vector<BoolRef> nodes{flags.bool_var(1, 1), flags.bool_var(1, 1)};
            const std::vector<BoolRef> edges{flags.bool_var(1, 1)};
            distinct(flags, y, full);
            linear(flags, IntArgs({1, 1}), std::vector<IntRef>{y[0], y[1]}, IRT_LQ, 4, (IPL_BND | IPL_BASIC));
            reachable(flags, IntArgs({0}), IntArgs({1}), 0, nodes, edges, full);
            if (flags.operation_count() != 3 || flags.compile().root()->status() == SS_FAILED)
                return false;

            // As in MiniZinc, a repeated variable takes an excepted value.
            Gecode::Model excepted;
            const IntRef e = excepted.int_var(0, 2);
            distinct(excepted, {e, e}, IntSet({0}));
            Gecode::Model excepted_pair;
            const IntRef p = excepted_pair.int_var(0, 2);
            distinct(excepted_pair, {p, p}, IntSet({0, 2}));
            Gecode::Model unexcepted;
            const IntRef u = unexcepted.int_var(0, 2), v = unexcepted.int_var(0, 2);
            distinct(unexcepted, {u, v, u}, IntSet());
            return solutions(excepted, e, {0}) && solutions(excepted_pair, p, {0, 2}) &&
                   unexcepted.compile().root()->status() == SS_FAILED;
        }
    } posting_argument_validation;

    class CollectionRelationAdapters : public Test::Base {
    public:
        CollectionRelationAdapters() : Base("Model::Posting::Collections::Adapters") {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced}) {
                Gecode::Model model;
                (void)model.int_aux(-9, 9);
                auto x = model.int_vars(4, 0, 2);
                auto helpers = model.int_auxs(2, 0, 2);
                const auto row = model.matrix(x, 2, 2).row(0);
                rel(model, row, IRT_LT);
                rel(model, row, IRT_LT);
                rel(model, helpers, IRT_EQ, row);
                rel(model, std::vector<IntRef>{x[0], x[1]}, IRT_LQ, helpers);
                rel(model, std::vector<IntAux>{helpers[0], helpers[1]}, IRT_GQ, row);
                rel(model, {x[0], helpers[0], x[1]}, IRT_NQ);
                rel(model, {x[0], helpers[0]}, IRT_EQ, {helpers[0], x[0]});
                rel(model, {x[0]}, IRT_NQ, row);
                rel(model, row, IRT_GR, Gecode::Model::IntExprArgs{helpers[0]});
                rel(model, x, IRT_LQ);
                rel(model, helpers[0] == x[0]);
                Gecode::Model copied(model);
                rel(copied, {x[0], helpers[1]}, IRT_LT);
                const auto compiled = copied.compile(level);
                auto root = compiled.root();
                if (root->status() == SS_FAILED || root->var(x[0]).max() != 1 || root->var(x[1]).min() != 1)
                    return false;
                if (level != ModelCompileLevel::Direct && compiled.int_var_count() != 5)
                    return false;
                if (level == ModelCompileLevel::Advanced &&
                    compiled.operation_count() >= copied.compile(ModelCompileLevel::Basic).operation_count())
                    return false;
            }
            return true;
        }
    } collection_relation_adapters;

    class ExpressionArgumentAppend : public Test::Base {
    public:
        ExpressionArgumentAppend() : Base("Model::Posting::Collections::Append") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(2, 0, 3);
            auto y = model.int_vars(2, 0, 3);
            IntAux z = model.int_aux(0, 3);
            auto b = model.bool_vars(2);
            BoolRef c = model.bool_var();
            Gecode::Model::IntExprArgs integers = Gecode::Model::IntExprArgs(x) << y << z << x[0] + 1;
            Gecode::Model::BoolExprArgs booleans = Gecode::Model::BoolExprArgs(b) << c << b;
            if (integers.size() != 6 || booleans.size() != 5)
                return false;
            // Order and identities: x then y then z
            rel(model, integers[0] == 0);
            rel(model, integers[1] == 1);
            rel(model, integers[2] == 2);
            rel(model, integers[3] == 3);
            rel(model, integers[4] == integers[5]);
            rel(model, booleans[2]);
            rel(model, !booleans[3]);
            CompiledModel compiled = model.compile(ModelCompileLevel::Direct);
            auto root = compiled.root();
            return root->status() != SS_FAILED && root->var(x[0]).val() == 0 && root->var(x[1]).val() == 1 &&
                   root->var(y[0]).val() == 2 && root->var(y[1]).val() == 3 && root->var(c).val() == 1 &&
                   root->var(b[0]).val() == 0;
        }
    } expression_argument_append;

    /// Collection forms wider than the inline buffer of an argument array.
    class WideExpressionArguments : public Test::Base {
    public:
        WideExpressionArguments() : Base("Model::Posting::Collections::WideForms") {}
        bool
        run() override {
            const int n = 20;
            Gecode::Model model;
            const IntRefArray x = model.int_vars(n, 0, n - 1);
            const BoolRefArray b = model.bool_vars(n);
            const std::vector<IntRef> int_refs(x.begin(), x.end());
            std::vector<Gecode::Model::IntExpr> int_exprs;
            for (IntRef variable : x)
                int_exprs.emplace_back(variable);
            const Gecode::Model::IntExprArgs from_array(x);
            const Gecode::Model::IntExprArgs integers[] = {
                Gecode::Model::IntExprArgs(int_refs), from_array, Gecode::Model::IntExprArgs(model.matrix(x, 5, 4)),
                Gecode::Model::IntExprArgs(int_exprs), Gecode::Model::IntExprArgs(from_array)};
            const Gecode::Model::IntExprArgs listed{x[0], x[1],  x[2],  x[3],  x[4],  x[5],  x[6],  x[7], x[8],
                                                    x[9], x[10], x[11], x[12], x[13], x[14], x[15], x[16]};
            const Gecode::Model::IntExprArgs mixed{x[0], x[1],  x[2],  x[3],  x[4],  x[5],  x[6],  x[7], x[8],
                                                   x[9], x[10], x[11], x[12], x[13], x[14], x[15], 0};
            const std::vector<BoolRef> bool_refs(b.begin(), b.end());
            const Gecode::Model::BoolExprArgs booleans[] = {Gecode::Model::BoolExprArgs(bool_refs),
                                                            Gecode::Model::BoolExprArgs(b)};
            if (listed.size() != 17 || mixed.size() != 17)
                return false;
            // Every form lists x in order, so all posts agree only then
            for (const auto& args : integers) {
                if (args.size() != n)
                    return false;
                for (int i = 0; i < n; i++)
                    rel(model, args[i] == i);
            }
            for (int i = 0; i < 17; i++)
                rel(model, listed[i] == i);
            for (int i = 0; i < 16; i++)
                rel(model, mixed[i] == i);
            rel(model, mixed[16] == 0);
            for (const auto& args : booleans) {
                if (args.size() != n)
                    return false;
                for (int i = 0; i < n; i++)
                    if (i % 2 == 0)
                        rel(model, args[i]);
                    else
                        rel(model, !args[i]);
            }
            const Gecode::Model::IntExprArgs int_auxs(model.int_auxs(n, 0, n - 1));
            const std::vector<IntAux> int_aux_list(n, model.int_aux(0, 1));
            const Gecode::Model::BoolExprArgs bool_auxs(model.bool_auxs(n));
            const std::vector<BoolAux> bool_aux_list(n, model.bool_aux());
            if (int_auxs.size() != n || bool_auxs.size() != n || Gecode::Model::IntExprArgs(int_aux_list).size() != n ||
                Gecode::Model::BoolExprArgs(bool_aux_list).size() != n)
                return false;
            linear(model, int_auxs, IRT_LQ, n * n);
            linear(model, int_aux_list, IRT_LQ, n);
            linear(model, bool_auxs, IRT_LQ, n);
            linear(model, bool_aux_list, IRT_LQ, n);
            auto root = model.compile(ModelCompileLevel::Direct).root();
            if (root->status() == SS_FAILED)
                return false;
            for (int i = 0; i < n; i++)
                if (root->var(x[i]).val() != i || root->var(b[i]).val() != (i + 1) % 2)
                    return false;
            return true;
        }
    } wide_expression_arguments;

    class IndexedArrayMap : public Test::Base {
    public:
        IndexedArrayMap() : Base("Model::Posting::Arrays::MapIndexed") {}
        bool
        run() override {
            Gecode::Model board;
            auto queens = board.int_vars(4, 0, 3);
            const auto indexed =
                queens.map_indexed([](IntRef row, std::size_t index) { return std::pair(row.id(), index); });
            for (std::size_t i = 0; i < queens.size(); i++)
                if (indexed[i] != std::pair(queens[i].id(), i))
                    return false;
            if (!Gecode::Model::BoolAuxArray().map_indexed([](BoolAux b, std::size_t) { return b; }).empty())
                return false;
            distinct(board, queens);
            distinct(board, queens.map_indexed([](IntRef row, int column) { return row + column; }));
            distinct(board, queens.map_indexed([](IntRef row, int column) { return row - column; }));
            branch(board, queens, INT_VAR_NONE(), INT_VAL_MIN());
            auto root = board.compile(ModelCompileLevel::Direct).root();
            DFS<ModelSpace> search(root.get());
            std::set<std::vector<int>> actual;
            while (std::unique_ptr<ModelSpace> solution{search.next()})
                actual.insert(solution->values(queens));
            return actual == std::set<std::vector<int>>{{1, 3, 0, 2}, {2, 0, 3, 1}};
        }
    } indexed_array_map;

    /// Lifetime events of CountedElement, reset by each run
    struct ElementCounts {
        int defaults, conversions, copies, live;
        /// Value whose conversion throws
        int failing_value;
    };

    ElementCounts element_counts;

    /**
     * Array element that counts how it is created. It owns heap memory, so
     * a leaked or doubly destroyed element shows under a sanitizer.
     */
    class CountedElement {
        std::unique_ptr<int> value;

    public:
        CountedElement() : value(new int(-1)) {
            ++element_counts.defaults;
            ++element_counts.live;
        }
        CountedElement(int x) {
            if (x == element_counts.failing_value)
                throw std::runtime_error("element conversion failed");
            value = std::make_unique<int>(x);
            ++element_counts.conversions;
            ++element_counts.live;
        }
        CountedElement(const CountedElement& x) : value(new int(*x.value)) {
            ++element_counts.copies;
            ++element_counts.live;
        }
        CountedElement&
        operator=(const CountedElement& x) {
            if (this != &x)
                *value = *x.value;
            return *this;
        }
        ~CountedElement() {
            --element_counts.live;
        }
        int
        get() const {
            return *value;
        }
    };

    class CountedArgs;

}} // namespace Test::Model

namespace Gecode {
    template <>
    class ArrayTraits<ArgArray<Test::Model::CountedElement>> {
    public:
        using StorageType = Test::Model::CountedArgs;
        using ValueType = Test::Model::CountedElement;
        using ArgsType = Test::Model::CountedArgs;
    };
} // namespace Gecode

namespace Test::Model { namespace {

    /// Argument array of counted elements constructed from integers
    class CountedArgs : public Gecode::ModelDetail::ExprArgArray<CountedElement> {
    public:
        explicit CountedArgs(const std::vector<int>& x) {
            construct(x);
        }
    };

    class InPlaceConstruction : public Test::Base {
        /// Whether \a args holds 0, 1, ..., \a n - 1
        static bool
        holds_sequence(const CountedArgs& args, int n) {
            if (args.size() != n)
                return false;
            for (int i = 0; i < n; i++)
                if (args[i].get() != i)
                    return false;
            return true;
        }
        static std::vector<int>
        sequence(int n) {
            std::vector<int> values(static_cast<std::size_t>(n));
            for (int i = 0; i < n; i++)
                values[static_cast<std::size_t>(i)] = i;
            return values;
        }

    public:
        InPlaceConstruction() : Base("Model::Posting::Arrays::InPlaceConstruction") {}
        bool
        run() override {
            const int inline_size = 16, wide = 40, narrow = 5;
            element_counts = {0, 0, 0, 0, -1};
            {
                // Only the inline buffer is default-constructed
                const CountedArgs args(sequence(wide));
                if (!holds_sequence(args, wide) || element_counts.conversions != wide ||
                    element_counts.defaults != inline_size || element_counts.copies != 0 ||
                    element_counts.live != wide + inline_size)
                    return false;
                // The test copies on purpose.
                // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
                const CountedArgs copied(args);
                if (!holds_sequence(copied, wide) || element_counts.copies != wide ||
                    element_counts.defaults != 2 * inline_size)
                    return false;
            }
            if (element_counts.live != 0)
                return false;
            element_counts = {0, 0, 0, 0, -1};
            {
                const CountedArgs args(sequence(narrow));
                if (!holds_sequence(args, narrow) || element_counts.defaults != inline_size ||
                    element_counts.live != inline_size)
                    return false;
            }
            if (element_counts.live != 0)
                return false;
            element_counts = {0, 0, 0, 0, 30};
            try {
                const CountedArgs args(sequence(wide));
                return false;
            } catch (const std::runtime_error&) {
                // Expected
            }
            return element_counts.conversions == 30 && element_counts.live == 0;
        }
    } in_place_construction;

    /// Posting errors use the Model or native family exception kinds and name
    /// the public operation the caller used.
    class PostingErrorKinds : public Test::Base {
        /// Whether the message of \a error starts with \a prefix.
        static bool
        starts_with(const Exception& error, const std::string& prefix) {
            return std::string(error.what()).starts_with(prefix);
        }

    public:
        PostingErrorKinds() : Test::Base("Model::Posting::Errors::PostingKinds") {}
        bool
        run() override {
            Gecode::Model m;
            auto x = m.int_vars(2, 0, 3);
            // Read after the expected exception, which the analyzer does not model
            // NOLINTNEXTLINE(clang-analyzer-deadcode.DeadStores)
            auto y = m.int_var(0, 3);
            try {
                mult(m, IntRef(), x[0], x[1]);
                return false;
            } catch (const ModelInvalidHandle& error) {
                if (!starts_with(error, "mult(Model): "))
                    return false;
            }
            try {
                channel(m, {x[0], x[1]}, {y});
                return false;
            } catch (const Int::ArgumentSizeMismatch&) {
                // Expected
            }
            try {
                gecode_global_cardinality(m, {x[0], x[1]}, IntArgs({1}), IntArgs({2}), IntArgs({1}));
                return false;
            } catch (const ModelInvalidArgument& error) {
                if (!starts_with(error, "gecode_global_cardinality(Model,bounds): "))
                    return false;
            }
            try {
                cumulatives(m, IntArgs({1}), {x[0]}, IntArgs({1}), IntArgs({1}), IntArgs({1}), true);
                return false;
            } catch (const ModelOutOfRange& error) {
                if (!starts_with(error, "cumulatives(Model): "))
                    return false;
            }
            try {
                weighted_spanning_tree(m, static_cast<unsigned>(Int::Limits::max) + 1U, IntArgs(), IntArgs(), IntArgs(),
                                       {}, 0);
                return false;
            } catch (const ModelLimitExceeded& error) {
                if (!starts_with(error, "weighted_spanning_tree(Model): "))
                    return false;
            }
#ifdef GECODE_HAS_SET_VARS
            auto s = m.set_var(IntSet::empty, IntSet(0, 3));
            try {
                weights(m, IntArgs({1, 2}), IntArgs({1}), s, y);
                return false;
            } catch (const Set::ArgumentSizeMismatch&) {
                // Expected
            }
            try {
                global_cardinality(m, {s}, IntArgs({2, 1}), {x[0], x[1]});
                return false;
            } catch (const ModelInvalidArgument& error) {
                if (!starts_with(error, "global_cardinality(Model,set): "))
                    return false;
            }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            auto f = m.float_var(0, 1);
            FloatValArgs coefficients(2);
            coefficients[0] = 1;
            coefficients[1] = 2;
            try {
                linear(m, coefficients, {f}, FRT_EQ, 0);
                return false;
            } catch (const Float::ArgumentSizeMismatch&) {
                // Expected
            }
#endif
            try {
                assign(m, std::vector<IntRef>{IntRef()}, INT_VAR_NONE(), INT_ASSIGN_MIN());
                return false;
            } catch (const ModelInvalidHandle& error) {
                if (!starts_with(error, "assign(Model,int): "))
                    return false;
            }
            try {
                assign(m, std::vector<IntRef>{x[0]}, INT_VAR_MERIT_MAX(nullptr), INT_ASSIGN_MIN());
                return false;
            } catch (const ModelInvalidArgument& error) {
                if (!starts_with(error, "assign(Model,int): "))
                    return false;
            }
            if (!empty_destination_branch())
                return false;
            return m.operation_count() == 0;
        }
        /// Whether branching on default or foreign handles in a model without
        /// float or set variables reports invalid handles.
        static bool
        empty_destination_branch() {
            Gecode::Model empty;
            Gecode::Model foreign;
#ifdef GECODE_HAS_FLOAT_VARS
            const FloatRef foreign_float = foreign.float_var(0, 1);
            for (const FloatRef variable : {FloatRef(), foreign_float})
                try {
                    branch(empty, std::vector<Gecode::Model::FloatExpr>{variable}, FLOAT_VAR_NONE(),
                           FLOAT_VAL_SPLIT_MIN());
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
#endif
#ifdef GECODE_HAS_SET_VARS
            const SetRef foreign_set = foreign.set_var(IntSet::empty, IntSet(0, 3));
            for (const SetRef variable : {SetRef(), foreign_set})
                try {
                    branch(empty, std::vector<SetRef>{variable}, SET_VAR_NONE(), SET_VAL_MIN_INC());
                    return false;
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
#endif
            (void)foreign;
            return empty.operation_count() == 0;
        }
    } posting_error_kinds;

    /// Collections and scalar operands that once took only Ref accept Aux.
    class AuxiliaryOperands : public Test::Base {
    public:
        AuxiliaryOperands() : Test::Base("Model::Posting::Arguments::AuxiliaryOperands") {}
        /**
         * Return the solutions after \a post constrains \a ints integer
         * variables in [\a min,\a max] and \a bools Boolean variables, passed
         * as references or, if \a auxiliary, as auxiliaries equal to them.
         */
        template <class Post>
        static unsigned int
        solutions(bool auxiliary, std::size_t ints, int min, int max, std::size_t bools, Post post) {
            Gecode::Model model;
            auto x = model.int_vars(ints, min, max);
            auto b = model.bool_vars(bools);
            if (auxiliary) {
                auto xa = model.int_auxs(ints, min, max);
                auto ba = model.bool_auxs(bools);
                for (std::size_t i = 0; i < ints; i++)
                    rel(model, x[i] == xa[i]);
                for (std::size_t i = 0; i < bools; i++)
                    rel(model, b[i] == ba[i]);
                post(model, xa, ba);
            } else {
                post(model, x, b);
            }
            branch(model, x, INT_VAR_NONE(), INT_VAL_MIN());
            if (bools)
                branch(model, b, BOOL_VAR_NONE(), BOOL_VAL_MIN());
            return Test::ModelSupport::solution_count(model.compile());
        }
        /// Test whether Ref and Aux operands give \a expected solutions.
        template <class Post>
        static bool
        agree(unsigned int expected, std::size_t ints, int min, int max, std::size_t bools, Post post) {
            return solutions(false, ints, min, max, bools, post) == expected &&
                   solutions(true, ints, min, max, bools, post) == expected;
        }
        /// Test whether \a post throws \a Error and leaves \a model unchanged.
        template <class Error, class Post>
        static bool
        rejects(Gecode::Model& model, Post post) {
            const auto revision = Inspector::revision(model);
            const auto count = model.operation_count();
            try {
                post();
                return false;
            } catch (const Error&) {
                // Expected
            }
            return Inspector::revision(model) == revision && model.operation_count() == count;
        }
        bool
        run() override {
            const IntArgs from({0, 1, 0}), to({1, 2, 2}), weights({1, 1, 3});
            if (!agree(6, 4, 0, 3, 0, [](Gecode::Model& m, const auto& x, const auto&) { circuit(m, x); }) ||
                // IntArgs also takes an iterator pair, so a braced pair is ambiguous.
                !agree(8, 4, 0, 1, 0,
                       [](Gecode::Model& m, const auto& x, const auto&) {
                           element(m, Gecode::Model::IntExprArgs{x[0], x[1]}, x[2], x[3]);
                       }) ||
                !agree(26, 4, 0, 2, 0,
                       [](Gecode::Model& m, const auto& x, const auto&) {
                           count(m, {x[0], x[1], x[2]}, 1, IRT_EQ, x[3]);
                       }) ||
                // A variable value with a constant result.
                !agree(12, 3, 0, 2, 0,
                       [](Gecode::Model& m, const auto& x, const auto&) { count(m, {x[0], x[1]}, x[2], IRT_EQ, 1); }) ||
                // A reified count with a constant value keeps that value.
                !agree(26, 4, 0, 2, 1,
                       [](Gecode::Model& m, const auto& x, const auto& b) {
                           rel(m, b[0], IRT_EQ, 1);
                           count(m, {x[0], x[1], x[2]}, 1, IRT_EQ, x[3], eqv(b[0]));
                       }) ||
                !agree(4, 1, 0, 2, 6,
                       [&](Gecode::Model& m, const auto& x, const auto& b) {
                           dpath(m, from, to, x[0], 2, {b[0], b[1], b[2]}, {b[3], b[4], b[5]});
                       }) ||
                !agree(2, 1, 0, 5, 6,
                       [&](Gecode::Model& m, const auto& x, const auto& b) {
                           bounded_path(m, from, to, weights, 0, 2, {b[0], b[1], b[2]}, {b[3], b[4], b[5]}, x[0]);
                       }) ||
                !agree(3, 2, 0, 2, 0,
                       [](Gecode::Model& m, const auto& x, const auto&) {
                           network_flow(m, IntArgs({1, 1}), IntArgs({2, 2}), IntArgs({2, -2}), x);
                       }) ||
                !agree(3, 3, 0, 6, 0, [](Gecode::Model& m, const auto& x, const auto&) {
                    network_flow_cost(m, IntArgs({1, 1}), IntArgs({2, 2}), IntArgs({2, -2}), IntArgs({1, 2}),
                                      {x[0], x[1]}, x[2]);
                }))
                return false;
            Gecode::Model model;
            auto x = model.int_vars(3, 0, 2);
            auto a = model.int_auxs(2, 0, 2);
            auto b = model.bool_vars(6);
            const std::vector<BoolRef> nodes{b[0], b[1], b[2]}, edges{b[3], b[4], b[5]};
            return rejects<ModelInvalidArgument>(model, [&] { circuit(model, {x[0] + 1, a[0]}); }) &&
                   rejects<ModelInvalidArgument>(model, [&] { element(model, {x[0], a[0] + 1}, x[1], x[2]); }) &&
                   rejects<ModelInvalidArgument>(model, [&] { count(model, {x[0], a[0]}, a[1] + 1, IRT_EQ, 1); }) &&
                   rejects<ModelInvalidArgument>(model, [&] { dpath(model, from, to, a[0] + 1, 2, nodes, edges); }) &&
                   rejects<ModelInvalidArgument>(
                       model, [&] { bounded_path(model, from, to, weights, 0, 2, nodes, edges, 2 * a[0]); }) &&
                   rejects<ModelInvalidArgument>(
                       model,
                       [&] { network_flow(model, IntArgs({1}), IntArgs({2}), IntArgs({1, -1}), {x[0] - a[0]}); }) &&
                   rejects<ModelOutOfRange>(model, [&] { dpath(model, from, to, -1, 2, nodes, edges); }) &&
                   rejects<ModelInvalidHandle>(model, [&] { circuit(model, {IntRef(), a[0]}); });
        }
    } auxiliary_operands;

}} // namespace Test::Model

// STATISTICS: test-model
