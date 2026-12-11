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
 * Output tests: matrix views, output segments, callbacks, separators
 * and partial output.
 */

#include <gecode/model.hh>
#include <gecode/model/driver.hh>
#include <gecode/minimodel.hh>
#include <gecode/driver.hh>

#include "test/test.hh"
#include "test/model/support.hh"

#include <algorithm>
#include <iomanip>
#include <array>
#include <iterator>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace Test::Model { namespace {

    using namespace Gecode;
    using ModelSupport::check;

    // The example instances expect Gecode's names to be visible
#include <examples/sudoku-instances.hh>

    class MatrixViews : public Test::Base {
    public:
        MatrixViews() : Test::Base("Model::Runtime::Output::MatrixViews") {}
        bool
        run() override {
            Gecode::Model model;
            auto variables = model.int_vars(12, 0, 11);
            auto matrix = model.matrix(variables, 4, 3);
            if (matrix.columns() != 4 || matrix.rows() != 3 || matrix.size() != 12 ||
                matrix(2, 1).id() != variables[6].id() || matrix[9].id() != variables[9].id())
                return false;
            const auto row = matrix.row(1);
            const auto column = matrix.column(2);
            const auto slice = matrix.slice(1, 3, 1, 3);
            std::vector<std::uint64_t> row_ids, column_ids, slice_ids;
            for (IntRef variable : row)
                row_ids.push_back(variable.id());
            for (IntRef variable : column)
                column_ids.push_back(variable.id());
            for (IntRef variable : slice)
                slice_ids.push_back(variable.id());
            if (row_ids != std::vector<std::uint64_t>{variables[4].id(), variables[5].id(), variables[6].id(),
                                                      variables[7].id()} ||
                column_ids != std::vector<std::uint64_t>{variables[2].id(), variables[6].id(), variables[10].id()} ||
                slice_ids != std::vector<std::uint64_t>{variables[5].id(), variables[6].id(), variables[9].id(),
                                                        variables[10].id()})
                return false;
            try {
                (void)model.matrix(variables, 5, 2);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            try {
                (void)matrix(4, 0);
                return false;
            } catch (const ModelOutOfRange&) {
                // Expected
            }
            try {
                (void)matrix.row(3);
                return false;
            } catch (const ModelOutOfRange&) {
                // Expected
            }
            try {
                (void)matrix.slice(2, 1, 0, 1);
                return false;
            } catch (const ModelOutOfRange&) {
                // Expected
            }
            return true;
        }
    } matrix_views;

    class MatrixIteratorLifetime : public Test::Base {
    public:
        MatrixIteratorLifetime() : Test::Base("Model::Runtime::Output::MatrixIteratorLifetime") {}
        bool
        run() override {
            Gecode::Model model, other;
            const auto check = [](auto matrix, auto foreign, auto restrided) {
                const auto copy = matrix;
                if (matrix.begin() != copy.begin() || matrix.end() != copy.end() || matrix.begin() == foreign.begin() ||
                    matrix.row(0).begin() == matrix.row(1).begin() || matrix.begin() == matrix.row(0).begin() ||
                    matrix.slice(0, 2, 0, 2).begin() == restrided.slice(0, 2, 0, 2).begin() ||
                    matrix.slice(0, 2, 0, 2).begin() == matrix.slice(0, 3, 0, 2).begin())
                    return false;
                auto row = matrix.row(1).begin();
                auto column = matrix.column(2).begin();
                const auto row_end = matrix.row(1).end();
                const auto column_end = matrix.column(2).end();
                for (unsigned i = 0; i < 4; i++) {
                    if (row == row_end || (*row++).id() != matrix(i, 1).id())
                        return false;
                }
                for (unsigned i = 0; i < 3; i++) {
                    if (column == column_end || column->id() != matrix(2, i).id())
                        return false;
                    ++column;
                }
                auto slice = matrix.slice(1, 3, 1, 3).begin();
                const auto slice_end = matrix.slice(1, 3, 1, 3).end();
                for (unsigned index : {5, 6, 9, 10}) {
                    if (slice == slice_end || (*slice++).id() != matrix[index].id())
                        return false;
                }
                try {
                    (void)matrix.slice(2, 1, 0, 1);
                    return false;
                } catch (const ModelOutOfRange&) {
                    // Expected
                }
                using Iterator = decltype(row);
                return row == row_end && column == column_end && slice == slice_end && Iterator() == Iterator() &&
                       matrix.slice(1, 1, 0, 3).begin() == matrix.slice(1, 1, 0, 3).end() &&
                       matrix.slice(0, 4, 1, 1).begin() == matrix.slice(0, 4, 1, 1).end() &&
                       std::distance(matrix.begin(), copy.end()) == 12 &&
                       std::equal(matrix.begin(), copy.end(), copy.begin(),
                                  [](auto a, auto b) { return a.id() == b.id(); });
            };
            const auto integers = model.int_vars(12, 0, 11);
            const auto booleans = model.bool_vars(12);
#ifdef GECODE_HAS_SET_VARS
            const auto sets = model.set_vars(12, IntSet::empty, IntSet(0, 3));
            if (!check(model.matrix(sets, 4, 3), other.matrix(other.set_vars(12, IntSet::empty, IntSet(0, 3)), 4, 3),
                       model.matrix(sets, 3, 4)))
                return false;
            const auto set_auxiliaries = model.set_auxs(12, IntSet::empty, IntSet(0, 3));
            if (!check(model.matrix(set_auxiliaries, 4, 3),
                       other.matrix(other.set_auxs(12, IntSet::empty, IntSet(0, 3)), 4, 3),
                       model.matrix(set_auxiliaries, 3, 4)))
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            const auto reals = model.float_vars(12, 0.0, 1.0);
            if (!check(model.matrix(reals, 4, 3), other.matrix(other.float_vars(12, 0.0, 1.0), 4, 3),
                       model.matrix(reals, 3, 4)))
                return false;
            const auto real_auxiliaries = model.float_auxs(12, 0.0, 1.0);
            if (!check(model.matrix(real_auxiliaries, 4, 3), other.matrix(other.float_auxs(12, 0.0, 1.0), 4, 3),
                       model.matrix(real_auxiliaries, 3, 4)))
                return false;
#endif
            const auto integer_auxiliaries = model.int_auxs(12, 0, 11);
            const auto boolean_auxiliaries = model.bool_auxs(12);
            return check(model.matrix(integers, 4, 3), other.matrix(other.int_vars(12, 0, 11), 4, 3),
                         model.matrix(integers, 3, 4)) &&
                   check(model.matrix(booleans, 4, 3), other.matrix(other.bool_vars(12), 4, 3),
                         model.matrix(booleans, 3, 4)) &&
                   check(model.matrix(integer_auxiliaries, 4, 3), other.matrix(other.int_auxs(12, 0, 11), 4, 3),
                         model.matrix(integer_auxiliaries, 3, 4)) &&
                   check(model.matrix(boolean_auxiliaries, 4, 3), other.matrix(other.bool_auxs(12), 4, 3),
                         model.matrix(boolean_auxiliaries, 3, 4));
        }
    } matrix_iterator_lifetime;
#if defined(GECODE_HAS_SET_VARS) || defined(GECODE_HAS_FLOAT_VARS)

    class MatrixSelections : public Test::Base {
        /// Return the first solution of a depth-first search of \a model.
        static std::unique_ptr<ModelSpace>
        first_solution(const Gecode::Model& model) {
            const std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Direct).root();
            DFS<ModelSpace> search(root.get());
            return std::unique_ptr<ModelSpace>(search.next());
        }
        /// Whether \a model rejects viewing \a variables as a 3x2 matrix.
        template <class Array>
        static bool
        rejects_mismatched_shape(const Gecode::Model& model, Array variables) {
            try {
                (void)model.matrix(variables, 3, 2);
                return false;
            } catch (const ModelInvalidArgument&) {
                return true;
            }
        }
#ifdef GECODE_HAS_SET_VARS
        /// Whether set constraints posted on a row, a column and a slice
        /// solve to the values they force.
        static bool
        posts_set_selections() {
            Gecode::Model model;
            const auto sets = model.set_vars(4, IntSet::empty, IntSet(1, 4));
            const auto grid = model.matrix(sets, 2, 2);
            const SetRef full = model.set_var(IntSet(1, 4), IntSet(1, 4));
            rel(model, grid(0, 0) == IntSet(1, 2));
            rel(model, SOT_UNION, grid.row(0), full);
            disjoint(model, grid.row(0));
            rel(model, grid.column(1), SRT_EQ);
            rel(model, SOT_UNION, grid.slice(0, 2, 1, 2), full);
            disjoint(model, grid.slice(0, 2, 1, 2));
            branch(model, grid, SET_VAR_NONE(), SET_VAL_MIN_INC());
            if (!rejects_mismatched_shape(model, sets))
                return false;
            const auto solution = first_solution(model);
            if (!solution)
                return false;
            const std::vector<IntSet> values = solution->values(grid);
            const std::vector<IntSet> column = solution->values(grid.column(0));
            return values.size() == 4U && values[0].min() == 1 && values[0].max() == 2 && values[1].min() == 3 &&
                   values[1].max() == 4 && values[2].min() == 1 && values[2].max() == 2 && values[3].min() == 3 &&
                   values[3].max() == 4 && values[3].size() == 2U && column.size() == 2U && column[1].max() == 2;
        }
#endif
#ifdef GECODE_HAS_FLOAT_VARS
        /// Whether float constraints posted on a row, a column and a slice
        /// solve to the values they force.
        static bool
        posts_float_selections() {
            Gecode::Model model;
            const auto reals = model.float_vars(4, 0.0, 10.0);
            const auto grid = model.matrix(reals, 2, 2);
            rel(model, grid(0, 0) == 1.0);
            linear(model, FloatValArgs({1.0, 1.0}), grid.row(0), FRT_EQ, 4.0);
            rel(model, grid.column(1), FRT_LQ);
            rel(model, grid.column(1), FRT_GQ);
            linear(model, FloatValArgs({FloatVal(2.0)}), grid.slice(0, 1, 1, 2), FRT_EQ, 5.0);
            branch(model, grid, FLOAT_VAR_NONE(), FLOAT_VAL_SPLIT_MIN());
            if (!rejects_mismatched_shape(model, reals))
                return false;
            const auto solution = first_solution(model);
            return solution &&
                   solution->values(grid) ==
                       std::vector<FloatVal>({FloatVal(1.0), FloatVal(3.0), FloatVal(2.5), FloatVal(3.0)}) &&
                   solution->values(grid.row(1)) == std::vector<FloatVal>({FloatVal(2.5), FloatVal(3.0)});
        }
#endif

    public:
        MatrixSelections() : Test::Base("Model::Runtime::Output::MatrixSelections") {}
        bool
        run() override {
#ifdef GECODE_HAS_SET_VARS
            if (!check(posts_set_selections(), "set matrix selections"))
                return false;
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            if (!check(posts_float_selections(), "float matrix selections"))
                return false;
#endif
            return true;
        }
    } matrix_selections;
#endif

    class AuxMatrixSelections : public Test::Base {
    public:
        AuxMatrixSelections() : Test::Base("Model::Runtime::Output::AuxMatrixSelections") {}
        bool
        run() override {
            Gecode::Model model;
            const auto cells = model.int_auxs(4, 0, 3);
            const auto grid = model.matrix(cells, 2, 2);
            const auto flags = model.bool_auxs(4);
            const auto board = model.matrix(flags, 2, 2);
            rel(model, grid.row(0), IRT_EQ, 1);
            rel(model, grid.column(0), IRT_LQ, 2);
            linear(model, grid.slice(0, 2, 1, 2), IRT_EQ, 5);
            rel(model, BOT_AND, board.row(0), 1);
            linear(model, board.slice(0, 2, 1, 2), IRT_EQ, 0);
            try {
                (void)model.matrix(cells, 3, 2);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            std::vector<IntRef> integers;
            for (IntAux x : cells)
                integers.push_back(model.keep(x));
            std::vector<BoolRef> booleans;
            for (BoolAux b : flags)
                booleans.push_back(model.keep(b));
            const std::unique_ptr<ModelSpace> root = model.compile(ModelCompileLevel::Direct).root();
            DFS<ModelSpace> search(root.get());
            const std::unique_ptr<ModelSpace> solution(search.next());
            return solution && solution->values(integers) == std::vector<int>({1, 1, 2, 3}) &&
                   solution->values(booleans) == std::vector<unsigned char>({1, 1, 0, 0});
        }
    } aux_matrix_selections;

    class OrderedOutput : public Test::Base {
    public:
        OrderedOutput() : Test::Base("Model::Runtime::Output::Ordered") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(4, 1, 4);
            for (int i = 0; i < 4; i++)
                rel(model, x[i] == i + 1);
            auto b = model.bool_vars(2);
            clause(model, BOT_OR, {b[0]}, {}, 1);
            clause(model, BOT_OR, {}, {b[1]}, 1);
            output_text(model, "scalar=");
            output(model, x[2]);
            output_text(model, " array=");
            ModelOutputFormat comma;
            comma.separator = ',';
            comma.width = 2;
            output(model, x, comma);
            output_text(model, " bools=");
            output(model, b, comma);
            output_text(model, " grid:\n ");
            ModelOutputFormat grid;
            grid.separator = '|';
            grid.row_indent = 1;
            output(model, model.matrix(x, 2, 2), grid);
            output_callback(model, "suffix", {{x[3], x[0]}, {b[1]}}, [](ModelOutputContext& context) {
                try {
                    (void)context.int_value(2);
                    return;
                } catch (const ModelOutOfRange&) {
                    // Expected
                }
                try {
                    (void)context.bool_value(1);
                    return;
                } catch (const ModelOutOfRange&) {
                    // Expected
                }
                context.stream() << " !" << context.int_value(0) << '/' << context.int_value(1) << '/'
                                 << (context.bool_value(0) ? "true" : "false");
            });

            CompiledModel compiled = model.compile();
            const auto segments = compiled.output_segments();
            if (segments.size() != 9 || segments.data() != compiled.output_segments().data() ||
                segments[0].kind != ModelOutputKind::Text || segments[1].kind != ModelOutputKind::IntScalar ||
                segments[7].kind != ModelOutputKind::IntGrid || segments[8].kind != ModelOutputKind::Callback)
                return false;
            const auto text = compiled.output_text(0);
            if (std::string(text.begin(), text.end()) != "scalar=" ||
                segments[7].first != static_cast<std::uint32_t>(x[0].id()) || segments[7].stride != 2 ||
                segments[7].rows != 2 || segments[7].columns != 2 || segments[7].size() != 4)
                return false;
            const auto output_lines = ModelSupport::printed_section(compiled, "output");
            if (!check(
                    std::ranges::any_of(
                        output_lines, [](const std::string& line) { return line.starts_with("callback \"suffix\""); }),
                    "the output section names the suffix callback"))
                return false;
            const auto dependencies = compiled.output_callback_dependencies(8);
            // Dependencies are authored local indexes, the low bits of the ids.
            if (dependencies.size() != 3 || dependencies[0] != static_cast<std::uint32_t>(x[3].id()) ||
                dependencies[1] != static_cast<std::uint32_t>(x[0].id()) ||
                dependencies[2] != static_cast<std::uint32_t>(b[1].id()) ||
                dependencies.data() != compiled.output_callback_dependencies(8).data())
                return false;
            try {
                (void)compiled.output_text(1);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            try {
                (void)compiled.output_text(segments.size());
                return false;
            } catch (const ModelOutOfRange&) {
                // Expected
            }
            try {
                (void)compiled.output_callback_dependencies(0);
                return false;
            } catch (const ModelInvalidArgument&) {
                // Expected
            }
            try {
                (void)compiled.output_callback_dependencies(segments.size());
                return false;
            } catch (const ModelOutOfRange&) {
                // Expected
            }
            DFS<ModelSpace> search(compiled.root().get());
            std::unique_ptr<ModelSpace> solution(search.next());
            if (!solution)
                return false;
            std::ostringstream stream;
            compiled.render(stream, *solution);
            return stream.str() == "scalar=3 array= 1, 2, 3, 4 bools=true,false grid:\n 1|2\n 3|4 !4/1/false";
        }
    } ordered_output;

    class CallbackDependencyIndexes : public Test::Base {
    public:
        CallbackDependencyIndexes() : Test::Base("Model::Runtime::Output::CallbackDependencyIndexes") {}
        bool
        run() override {
            Gecode::Model model;
            (void)model.int_aux(0, 9);
            IntRef x = model.int_var(0, 9);
            rel(model, x == 7);
            output(model, x);
            output_callback(model, "value", {{x}, {}},
                            [](ModelOutputContext& context) { context.stream() << " " << context.int_value(0); });
            CompiledModel compiled = model.compile();
            const auto segments = compiled.output_segments();
            if (compiled.int_var_count() != 1 || segments.size() != 2 || segments[0].first != 0)
                return false;
            // The dependency keeps the authored index although the dead
            // auxiliary variable before x is gone from the compiled model.
            const auto dependencies = compiled.output_callback_dependencies(1);
            if (dependencies.size() != 1 || dependencies[0] != static_cast<std::uint32_t>(x.id()) ||
                dependencies[0] == segments[0].first)
                return false;
            std::unique_ptr<ModelSpace> root(compiled.root());
            if (root->status() == SS_FAILED)
                return false;
            std::ostringstream stream;
            compiled.render(stream, *root);
            return stream.str() == "7 7";
        }
    } callback_dependency_indexes;

    class EmptyArray : public Test::Base {
    private:
        const bool boolean;

    public:
        EmptyArray(bool b)
            : Test::Base(b ? "Model::Runtime::Output::EmptyBooleanArray" : "Model::Runtime::Output::EmptyIntegerArray"),
              boolean(b) {}
        bool
        run() override {
            for (auto level : {ModelCompileLevel::Direct, ModelCompileLevel::Basic, ModelCompileLevel::Advanced,
                               ModelCompileLevel::Full}) {
                Gecode::Model model;
                ModelOutputFormat format;
                format.separator = "<->";
                output_text(model, "[");
                if (boolean)
                    output(model, model.bool_vars(0), format);
                else
                    output(model, model.int_vars(0, 0, 0), format);
                output_text(model, "]");
                auto compiled = model.compile(level);
                auto root = compiled.root();
                if (compiled.int_var_count() != 0 || compiled.bool_var_count() != 0 || root->status() != SS_SOLVED)
                    return false;
                std::ostringstream stream;
                compiled.render(stream, *root);
                if (stream.str() != "[]")
                    return false;
            }
            return true;
        }
    } empty_integer_array(false), empty_boolean_array(true);

    class StringSeparatorBoundaries : public Test::Base {
    public:
        StringSeparatorBoundaries() : Test::Base("Model::Runtime::Output::StringSeparatorBoundaries") {}
        bool
        run() override {
            Gecode::Model model;
            auto values = model.int_vars(4, 1, 4);
            for (int i = 0; i < 4; i++)
                rel(model, values[i] == i + 1);
            auto empty = model.int_vars(0, 0, 0);
            auto singleton = model.int_vars(1, 7, 7);
            ModelOutputFormat format;
            format.separator = "<->";
            format.row_separator = " / ";
            output_text(model, "[");
            output(model, empty, format);
            output(model, model.matrix(empty, 0, 0), format);
            output_text(model, "]");
            output(model, singleton, format);
            output_text(model, "/");
            output(model, singleton[0], format);
            output_text(model, "/");
            format.separator = "";
            output(model, values, format);
            output_text(model, "/");
            format.row_separator = "";
            format.width = 2;
            format.row_indent = 2;
            output(model, model.matrix(values, 2, 2), format);
            output_text(model, "/");
            auto booleans = model.bool_vars(2, 1, 1);
            format.separator = " :: ";
            format.width = 0;
            format.boolalpha = false;
            output(model, model.bool_vars(0), format);
            output(model, booleans, format);
            auto compiled = model.compile();
            auto root = compiled.root();
            if (root->status() != SS_SOLVED)
                return false;
            std::ostringstream stream;
            stream << std::boolalpha << std::scientific;
            const auto flags = stream.flags();
            compiled.render(stream, *root);
            return stream.flags() == flags && stream.str() == "[]7/7/1234/ 1 2   3 4/1 :: 1";
        }
    } string_separator_boundaries;

    class FamilyMatrixOutput : public Test::Base {
    public:
        FamilyMatrixOutput() : Test::Base("Model::Runtime::Output::FamilyMatrices") {}
        bool
        run() override {
            Gecode::Model model;
            ModelOutputFormat format;
            format.separator = ",";
            format.row_separator = ";";
            format.row_indent = 1;
            format.boolalpha = false;
            auto flags = model.bool_vars(6);
            for (int i = 0; i < 6; i++)
                rel(model, flags[i], IRT_EQ, i % 2);
            output(model, model.matrix(flags, 3, 2).slice(1, 3, 0, 2), format);
#ifdef GECODE_HAS_SET_VARS
            auto sets = model.set_vars(4, IntSet::empty, IntSet(0, 3));
            for (int i = 0; i < 4; i++)
                rel(model, sets[i] == IntSet(i, i));
            output_text(model, "|");
            output(model, model.matrix(sets, 2, 2).column(1), format);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            auto reals = model.float_vars(4, 0.0, 4.0);
            for (int i = 0; i < 4; i++)
                rel(model, reals[i] == i + 0.5);
            output_text(model, "|");
            output(model, model.matrix(reals, 2, 2), format);
#endif
            auto compiled = model.compile();
            auto root = compiled.root();
            if (root->status() != SS_SOLVED)
                return false;
            std::ostringstream expected, rendered;
            expected << "1,0; 0,1";
#ifdef GECODE_HAS_SET_VARS
            expected << '|' << root->var(sets[1]) << "; " << root->var(sets[3]);
#endif
#ifdef GECODE_HAS_FLOAT_VARS
            expected << '|' << root->var(reals[0]).val() << ',' << root->var(reals[1]).val() << "; "
                     << root->var(reals[2]).val() << ',' << root->var(reals[3]).val();
#endif
            compiled.render(rendered, *root);
            return check(rendered.str() == expected.str(), "family matrix output");
        }
    } family_matrix_output;

    class OwnedStringSeparators : public Test::Base {
    public:
        OwnedStringSeparators() : Test::Base("Model::Runtime::Output::OwnedStringSeparators") {}
        bool
        run() override {
            CompiledModel original, preserved, consumed;
            ModelOutputSegment copied_segment;
            {
                Gecode::Model source;
                (void)source.int_aux(0, 1);
                auto values = source.int_vars(4, 1, 1);
                {
                    ModelOutputFormat format;
                    format.separator = std::string(40, '-');
                    format.row_separator = std::string(40, '=') + "\n";
                    format.width = 3;
                    format.row_indent = 2;
                    output(source, source.matrix(values, 2, 2), format);
                }
                Gecode::Model copy(source);
                output_text(copy, "!");
                ModelOutputFormat joined;
                joined.separator = "";
                output(copy, values, joined);
                original = source.compile();
                preserved = copy.compile();
                consumed = std::move(copy).compile();
            }
            const std::string separator(40, '-');
            const std::string row_separator = std::string(40, '=') + "\n";
            const std::string grid = "  1" + separator + "  1" + row_separator + "    1" + separator + "  1";
            for (const auto* compiled : {&original, &preserved, &consumed}) {
                const auto segments = compiled->output_segments();
                if (segments.size() != (compiled == &original ? 1U : 3U) || compiled->int_var_count() != 4 ||
                    segments[0].first != 0 || segments[0].format().separator != separator ||
                    segments[0].format().row_separator != row_separator || segments[0].format().width != 3 ||
                    segments[0].format().row_indent != 2 || segments.data() != compiled->output_segments().data())
                    return false;
                std::ostringstream stream;
                compiled->render(stream, *compiled->root());
                if (stream.str() != grid + (compiled == &original ? "" : "!1111"))
                    return false;
            }
            copied_segment = consumed.output_segments()[0];
            original = preserved = consumed = CompiledModel();
            return copied_segment.format().separator == separator &&
                   copied_segment.format().row_separator == row_separator && copied_segment.format().width == 3 &&
                   copied_segment.format().row_indent == 2;
        }
    } owned_string_separators;

    class PartialOutput : public Test::Base {
    public:
        PartialOutput() : Test::Base("Model::Runtime::Output::Partial") {}
        bool
        run() override {
            Gecode::Model model;
            auto x = model.int_vars(4, 0, 3);
            auto b = model.bool_vars(2);
            rel(model, x[0] == 2);
            rel(model, x[1] <= 1);
            rel(model, x[2] == 3);
            rel(model, x[3] >= 1);
            clause(model, BOT_OR, {b[0]}, {}, 1);
            output_text(model, "scalar=");
            ModelOutputFormat scalar;
            scalar.width = 8;
            output(model, x[1], scalar);
            output_text(model, " array=");
            ModelOutputFormat array;
            array.separator = ", ";
            output(model, x, array);
            output_text(model, " bool=");
            output(model, b[1]);
            output_text(model, " bools=");
            array.separator = " || ";
            output(model, b, array);
            output_text(model, " grid=");
            ModelOutputFormat grid;
            grid.separator = " | ";
            grid.row_separator = " / ";
            output(model, model.matrix(x, 2, 2), grid);
            output_callback(model, "partial", {{x[1]}, {b[1]}}, [x, b](ModelOutputContext& context) {
                try {
                    (void)context.var(x[0]);
                    throw std::logic_error("undeclared integer was accessible");
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                try {
                    (void)context.var(b[0]);
                    throw std::logic_error("undeclared Boolean was accessible");
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                if (!context.var(x[1]).assigned()) {
                    try {
                        (void)context.value(x[1]);
                        throw std::logic_error("unassigned integer value was accessible");
                    } catch (const ModelInvalidState&) {
                        // Expected
                    }
                    try {
                        (void)context.bool_value(0);
                        throw std::logic_error("unassigned Boolean value was accessible");
                    } catch (const ModelInvalidState&) {
                        // Expected
                    }
                }
                context.stream() << " callback=" << context.var(x[1]) << '/' << context.var(b[1]);
            });
            CompiledModel compiled = model.compile();
            auto root = compiled.root();
            if (root->status() == SS_FAILED || root->var(x[1]).assigned() || root->var(b[1]).assigned())
                return false;
            std::ostringstream partial;
            compiled.render(partial, *root);
            if (partial.str() != "scalar=  [0..1] array=2, [0..1], 3, [1..3] bool=[0..1] "
                                 "bools=true || [0..1] grid=2 | [0..1] / 3 | [1..3] "
                                 "callback=[0..1]/[0..1]")
                return false;
            try {
                (void)root->values({x[1]});
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            try {
                (void)root->values({b[1]});
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }

            Gecode::Options options("ModelPartialOutput");
            ModelScript first(options, compiled);
            ModelScript second(options, compiled);
            if (first.status() == SS_FAILED)
                return false;
            rel(second, second.var(x[1]), IRT_EQ, 1);
            rel(second, second.var(x[3]), IRT_EQ, 2);
            rel(second, second.var(b[1]), IRT_EQ, 1);
            if (second.status() != SS_SOLVED)
                return false;
            std::ostringstream first_print, second_print, compared;
            first.print(first_print);
            second.print(second_print);
            first.compare(second, compared);
            return first_print.str() == partial.str() &&
                   second_print.str() == "scalar=       1 array=2, 1, 3, 2 bool=true "
                                         "bools=true || true grid=2 | 1 / 3 | 2 callback=1/1" &&
                   compared.str() == "first:\n" + first_print.str() + "\nsecond:\n" + second_print.str();
        }
    } partial_output;
#ifdef GECODE_HAS_FLOAT_VARS

    class PartialFloatOutput : public Test::Base {
    public:
        PartialFloatOutput() : Test::Base("Model::Runtime::Output::PartialFloat") {}
        bool
        run() override {
            Gecode::Model model;
            FloatRef fixed = model.float_var(1.5, 1.5);
            auto values = model.float_vars(2, 1.0, 2.0);
            rel(model, values[0], FRT_EQ, 1.25);
            output(model, fixed);
            output_text(model, "/");
            ModelOutputFormat format;
            format.separator = " <> ";
            output(model, values, format);
            ModelDependencies dependencies;
            dependencies.floats = {values[1]};
            output_callback(model, "float-domain", dependencies, [fixed, values](ModelOutputContext& context) {
                try {
                    (void)context.var(fixed);
                    throw std::logic_error("undeclared float was accessible");
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                try {
                    (void)context.float_value(0);
                    throw std::logic_error("unassigned float value was accessible");
                } catch (const ModelInvalidState&) {
                    // Expected
                }
                if (context.float_med(0) != context.var(values[1]).med())
                    throw std::logic_error("float median differs from domain");
                context.stream() << '/' << context.var(values[1]);
            });
            auto compiled = model.compile();
            auto root = compiled.root();
            if (root->status() == SS_FAILED || !root->var(values[0]).assigned() || root->var(values[1]).assigned())
                return false;
            std::ostringstream expected, rendered;
            expected << root->var(fixed).val() << '/' << root->var(values[0]).val() << " <> " << root->var(values[1])
                     << '/' << root->var(values[1]);
            compiled.render(rendered, *root);
            if (rendered.str() != expected.str())
                return false;
            try {
                (void)root->values({values[1]});
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            return true;
        }
    } partial_float_output;

    /// Float output keeps the precision of the render stream
    class FloatOutputPrecision : public Test::Base {
    public:
        FloatOutputPrecision() : Test::Base("Model::Runtime::Output::FloatPrecision") {}
        bool
        run() override {
            Gecode::Model model;
            FloatRef x = model.float_var(1.0 / 3.0, 1.0 / 3.0);
            output(model, x);
            auto compiled = model.compile();
            auto root = compiled.root();
            if (root->status() == SS_FAILED)
                return false;
            std::ostringstream expected, rendered;
            expected << std::setprecision(17) << root->var(x).val();
            rendered << std::setprecision(17);
            compiled.render(rendered, *root);
            return rendered.str() == expected.str();
        }
    } float_output_precision;
#endif
#ifdef GECODE_HAS_SET_VARS

    class PartialSetOutput : public Test::Base {
    public:
        PartialSetOutput() : Test::Base("Model::Runtime::Output::PartialSet") {}
        bool
        run() override {
            Gecode::Model model;
            SetRef fixed = model.set_var(IntSet(1, 1), IntSet(1, 1), 1, 1);
            auto values = model.set_vars(2, IntSet::empty, IntSet(1, 2), 0, 2);
            rel(model, values[0], SRT_EQ, fixed);
            output(model, fixed);
            output_text(model, "/");
            ModelOutputFormat format;
            format.separator = " <> ";
            output(model, values, format);
            ModelDependencies dependencies;
            dependencies.sets = {values[1]};
            output_callback(model, "set-domain", dependencies, [fixed, values](ModelOutputContext& context) {
                try {
                    (void)context.var(fixed);
                    throw std::logic_error("undeclared set was accessible");
                } catch (const ModelInvalidHandle&) {
                    // Expected
                }
                try {
                    (void)context.set_value(0);
                    throw std::logic_error("unassigned set value was accessible");
                } catch (const ModelInvalidState&) {
                    // Expected
                }
                context.stream() << '/' << context.var(values[1]);
            });
            auto compiled = model.compile();
            auto root = compiled.root();
            if (root->status() == SS_FAILED || !root->var(values[0]).assigned() || root->var(values[1]).assigned())
                return false;
            std::ostringstream expected, rendered;
            expected << root->var(fixed) << '/' << root->var(values[0]) << " <> " << root->var(values[1]) << '/'
                     << root->var(values[1]);
            compiled.render(rendered, *root);
            if (rendered.str() != expected.str())
                return false;
            try {
                (void)root->values({values[1]});
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            return true;
        }
    } partial_set_output;
#endif

    class LargeTypedArray : public Test::Base {
    public:
        LargeTypedArray() : Test::Base("Model::Runtime::Output::LargeTypedArray") {}
        bool
        run() override {
            constexpr std::size_t count = 65536;
            Gecode::Model model;
            auto values = model.int_vars(count, 1, 1);
            ModelOutputFormat format;
            format.separator = ',';
            output(model, values, format);
            CompiledModel compiled = std::move(model).compile();
            const auto segments = compiled.output_segments();
            if (segments.size() != 1 || segments[0].columns != count || segments[0].size() != count)
                return false;
            std::ostringstream stream;
            compiled.render(stream, *compiled.root());
            const std::string rendered = stream.str();
            return std::count(rendered.begin(), rendered.end(), ',') == count - 1;
        }
    } large_typed_array;

    class OutputAncestryAndFailures : public Test::Base {
    public:
        OutputAncestryAndFailures() : Test::Base("Model::Runtime::Output::AncestryAndFailures") {}
        bool
        run() override {
            Gecode::Model ancestor;
            IntRef x = ancestor.int_var(7, 7);
            output_text(ancestor, "x=");
            output(ancestor, x);
            Gecode::Model child(ancestor);
            output_callback(child, "ancestral", {{x}},
                            [x](ModelOutputContext& context) { context.stream() << '/' << context.value(x); });
            IntRef late = ancestor.int_var(8, 8);
            try {
                output(child, late);
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            Gecode::Model unrelated;
            IntRef other = unrelated.int_var(1, 1);
            try {
                output_callback(child, "unrelated", {{other}}, [](ModelOutputContext&) {});
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            IntAux hidden = child.int_aux(1, 1);
            try {
                output_callback(child, "auxiliary", {{hidden}}, [](ModelOutputContext&) {});
                return false;
            } catch (const ModelInvalidHandle&) {
                // Expected
            }
            CompiledModel compiled = child.compile();
            std::unique_ptr<ModelSpace> solution = compiled.root();
            std::ostringstream stream;
            compiled.render(stream, *solution);
            if (stream.str() != "x=7/7")
                return false;

            Gecode::Model unassigned;
            IntRef u = unassigned.int_var(0, 1);
            output(unassigned, u);
            CompiledModel pending = unassigned.compile();
            auto partial = pending.root();
            std::ostringstream rendered;
            pending.render(rendered, *partial);
            std::ostringstream native;
            native << partial->var(u);
            if (rendered.str() != native.str())
                return false;
            try {
                (void)partial->values({u});
                return false;
            } catch (const ModelInvalidState&) {
                // Expected
            }
            return true;
        }
    } output_ancestry_and_failures;

    class DirectSudoku : public Space {
    public:
        IntVarArray cells;
        DirectSudoku() : cells(*this, 81, 1, 9) {
            Gecode::Matrix<IntVarArray> grid(cells, 9, 9);
            for (int i = 0; i < 9; i++) {
                distinct(*this, grid.row(i), IPL_DOM);
                distinct(*this, grid.col(i), IPL_DOM);
            }
            for (int row = 0; row < 9; row += 3)
                for (int column = 0; column < 9; column += 3)
                    distinct(*this, grid.slice(column, column + 3, row, row + 3), IPL_DOM);
            for (int row = 0; row < 9; row++)
                for (int column = 0; column < 9; column++)
                    if (int clue = sudoku_field(examples[10], 9, column, row))
                        rel(*this, grid(column, row), IRT_EQ, clue);
            branch(*this, cells, INT_VAR_AFC_SIZE_MAX(0.95), INT_VAL_MIN());
        }
        DirectSudoku(DirectSudoku& s) : Space(s) {
            cells.update(*this, s.cells);
        }
        Space*
        copy() override {
            return new DirectSudoku(*this);
        }
    };

    class SudokuAgreement : public Test::Base {
    public:
        SudokuAgreement() : Test::Base("Model::Runtime::Output::SudokuAgreement") {}
        bool
        run() override {
            auto rejects = [](const IntVarBranch& variable_selector, const IntValBranch& value_selector,
                              const char* expected) {
                Gecode::Model model;
                IntRef variable = model.int_var(0, 1);
                try {
                    branch(model, {variable}, variable_selector, value_selector);
                } catch (const ModelInvalidArgument& error) {
                    return std::string(error.what()).contains(expected);
                }
                return false;
            };
            if (!rejects(INT_VAR_MERIT_MIN(nullptr), INT_VAL_MIN(), "integer merit selector without a merit function"))
                return false;

            const auto direct_root = std::make_unique<DirectSudoku>();
            const SpaceStatus direct_root_status = direct_root->status();
            DFS<DirectSudoku> direct_search(direct_root.get());
            std::unique_ptr<DirectSudoku> direct(direct_search.next());
            if (!direct)
                return false;
            const Search::Statistics direct_stats = direct_search.statistics();

            Gecode::Model model;
            auto cells = model.int_vars(81, 1, 9);
            auto grid = model.matrix(cells, 9, 9);
            for (int i = 0; i < 9; i++) {
                distinct(model, grid.row(i), IPL_DOM);
                distinct(model, grid.column(i), IPL_DOM);
            }
            for (int row = 0; row < 9; row += 3)
                for (int column = 0; column < 9; column += 3)
                    distinct(model, grid.slice(column, column + 3, row, row + 3), IPL_DOM);
            for (int row = 0; row < 9; row++)
                for (int column = 0; column < 9; column++)
                    if (int clue = sudoku_field(examples[10], 9, column, row))
                        rel(model, grid(column, row) == clue);
            branch(model, cells, INT_VAR_AFC_SIZE_MAX(0.95), INT_VAL_MIN());
            output_text(model, "  ");
            ModelOutputFormat format;
            format.separator = ' ';
            format.row_indent = 2;
            output(model, grid, format);
            output_text(model, "\n");
            Gecode::Model copied = model;
            CompiledModel compiled = copied.compile();
            std::unique_ptr<ModelSpace> root = compiled.root();
            if (root->status() != direct_root_status)
                return false;
            DFS<ModelSpace> model_search(root.get());
            std::unique_ptr<ModelSpace> solution(model_search.next());
            if (!solution)
                return false;
            for (int i = 0; i < 81; i++)
                if (solution->var(cells[i]).val() != direct->cells[i].val())
                    return false;
            const Search::Statistics model_stats = model_search.statistics();
            DFS<ModelSpace> repeated_search(compiled.root().get());
            if (!std::unique_ptr<ModelSpace>(repeated_search.next()))
                return false;
            const Search::Statistics repeated_stats = repeated_search.statistics();
            std::ostringstream rendered;
            compiled.render(rendered, *solution);
            const std::string text = rendered.str();
            return !text.empty() && std::count(text.begin(), text.end(), '\n') == 9 &&
                   model_stats.node == direct_stats.node && model_stats.fail == direct_stats.fail &&
                   repeated_stats.node == direct_stats.node && repeated_stats.fail == direct_stats.fail;
        }
    } sudoku_agreement;

}} // namespace Test::Model

// STATISTICS: test-model-runtime
