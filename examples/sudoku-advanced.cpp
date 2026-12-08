/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *     Guido Tack <tack@gecode.dev>
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2005
 *     Guido Tack, 2005
 *     Christian Schulte, 2005
 *
 *  This file is part of Gecode, the generic constraint
 *  development environment:
 *     http://www.gecode.dev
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
 *
 */

#include <gecode/model/driver.hh>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <optional>
#include <vector>

using namespace Gecode;

#include "sudoku-instances.hh"

namespace {
#ifdef GECODE_HAS_SET_VARS
    enum { MODEL_INT, MODEL_SET, MODEL_MIXED };
    enum { PROP_NONE, PROP_SAME };
#endif
    enum { BRANCH_NONE, BRANCH_SIZE, BRANCH_SIZE_DEGREE, BRANCH_SIZE_AFC, BRANCH_AFC };

#ifdef GECODE_HAS_SET_VARS
    /// Append the fields of \a slice to \a fields
    void
    append(std::vector<IntRef>& fields, const Model::IntRefMatrix& slice) {
        fields.insert(fields.end(), slice.begin(), slice.end());
    }

    /// The fields of column \a c outside box row \a j, for boxes of \a bw by \a bh fields
    std::vector<IntRef>
    column_outside_box(const Model::IntRefMatrix& m, int bw, int bh, int c, int j) {
        std::vector<IntRef> fields;
        for (int k = 0; k < bw; k++)
            if (k != j)
                append(fields, m.slice(c, c + 1, k * bh, (k + 1) * bh));
        return fields;
    }

    /// The fields of the box in box row \a j of column \a c outside column \a c
    std::vector<IntRef>
    box_outside_column(const Model::IntRefMatrix& m, int bw, int bh, int c, int j) {
        std::vector<IntRef> fields;
        const int first = (c / bw) * bw;
        for (int k = first; k < first + bw; k++)
            if (k != c)
                append(fields, m.slice(k, k + 1, j * bh, (j + 1) * bh));
        return fields;
    }

    /// The fields of row \a r outside box column \a j
    std::vector<IntRef>
    row_outside_box(const Model::IntRefMatrix& m, int bw, int bh, int r, int j) {
        std::vector<IntRef> fields;
        for (int k = 0; k < bh; k++)
            if (k != j)
                append(fields, m.slice(k * bw, (k + 1) * bw, r, r + 1));
        return fields;
    }

    /// The fields of the box in box column \a j of row \a r outside row \a r
    std::vector<IntRef>
    box_outside_row(const Model::IntRefMatrix& m, int bw, int bh, int r, int j) {
        std::vector<IntRef> fields;
        const int first = (r / bh) * bh;
        for (int k = first; k < first + bh; k++)
            if (k != r)
                append(fields, m.slice(j * bw, (j + 1) * bw, k, k + 1));
        return fields;
    }

    void
    same(Model& model, int nn, const std::vector<IntRef>& a, const std::vector<IntRef>& b) {
        auto all = model.set_aux(IntSet(0, static_cast<int>(a.size()) - 1), IntSet(0, static_cast<int>(a.size()) - 1),
                                 static_cast<unsigned int>(a.size()), static_cast<unsigned int>(a.size()));
        auto values = model.set_aux(IntSet::empty, IntSet(1, nn));
        range(model, a, all, values);
        range(model, b, all, values);
    }
#endif
} // namespace

/**
 * \file
 * \brief %Example: Solving %Sudoku puzzles using integer constraints,
 * set constraints, or both
 *
 * \ingroup Example
 */
static Model
sudoku_advanced(const InstanceOptions& opt, const SudokuInstance& si) {
    const int nn = si.nn, bw = si.bw, bh = si.bh;
    Model model;
    Model::IntRefArray x;
#ifdef GECODE_HAS_SET_VARS
    std::vector<SetRef> y;
#endif

    if (
#ifdef GECODE_HAS_SET_VARS
        opt.model() != MODEL_SET
#else
        true
#endif
    ) {
        x = model.int_vars(nn * nn, 1, nn);
        auto m = model.matrix(x, nn, nn);
        for (int i = 0; i < nn; i++) {
            distinct(model, m.row(i), opt.ipl());
            distinct(model, m.column(i), opt.ipl());
        }
        for (int i = 0; i < nn; i += bw)
            for (int j = 0; j < nn; j += bh)
                distinct(model, m.slice(i, i + bw, j, j + bh), opt.ipl());
        for (int i = 0; i < nn; i++)
            for (int j = 0; j < nn; j++)
                if (int value = si.givens[j * nn + i])
                    rel(model, m(i, j) == value);

#ifdef GECODE_HAS_SET_VARS
        if (opt.propagation() == PROP_SAME) {
            // The fields of a line outside a box take the values that the
            // fields of the box outside the line take
            for (int l = 0; l < nn; l++)
                for (int j = 0; j < std::max(bw, bh); j++) {
                    if (j < bw)
                        same(model, nn, column_outside_box(m, bw, bh, l, j), box_outside_column(m, bw, bh, l, j));
                    if (j < bh)
                        same(model, nn, row_outside_box(m, bw, bh, l, j), box_outside_row(m, bw, bh, l, j));
                }
        }
#endif
    }

#ifdef GECODE_HAS_SET_VARS
    if (opt.model() != MODEL_INT) {
        const IntSet full(1, nn * nn);
        for (int value = 1; value <= nn; value++) {
            std::vector<int> clues;
            for (int k = 0; k < nn * nn; k++)
                if (si.givens[k] == value)
                    clues.push_back(k + 1);
            y.push_back(model.set_var(IntSet::empty, full, nn, nn));
            // A constraint, so that too many clues fail rather than throw
            if (!clues.empty())
                rel(model, dom(y.back(), SRT_SUP, IntSet(clues.data(), static_cast<int>(clues.size()))));
        }
        rel(model, SOT_DISJOINT_UNION, y, model.set_aux(full, full));

        std::vector<IntSet> rows, columns, blocks;
        for (int i = 0; i < nn; i++) {
            rows.emplace_back(i * nn + 1, (i + 1) * nn);
            std::vector<int> column(nn);
            for (int j = 0; j < nn; j++)
                column[j] = j * nn + i + 1;
            columns.emplace_back(column.data(), nn);
        }
        // The box in box column c and box row r, in increasing field order
        for (int c = 0; c < bh; c++)
            for (int r = 0; r < bw; r++) {
                std::vector<int> block;
                for (int j = 0; j < bh; j++)
                    for (int i = 0; i < bw; i++)
                        block.push_back((r * bh + j) * nn + c * bw + i + 1);
                blocks.emplace_back(block.data(), nn);
            }
        for (SetRef value : y)
            for (int i = 0; i < nn; i++) {
                auto row = model.set_aux(IntSet::empty, full, 1, 1);
                auto row_literal = model.set_aux(rows[i], rows[i], nn, nn);
                rel(model, value, SOT_INTERSECTION, row_literal, SRT_EQ, row);
                auto column = model.set_aux(IntSet::empty, full, 1, 1);
                auto column_literal = model.set_aux(columns[i], columns[i], nn, nn);
                rel(model, value, SOT_INTERSECTION, column_literal, SRT_EQ, column);
                auto block = model.set_aux(IntSet::empty, full, 1, 1);
                auto block_literal = model.set_aux(blocks[i], blocks[i], nn, nn);
                rel(model, value, SOT_INTERSECTION, block_literal, SRT_EQ, block);
            }
    }

    if (opt.model() == MODEL_MIXED) {
        // Leading fixed entries shift both index ranges to start at one.
        std::vector<IntRef> xs{model.int_var(0, 0)};
        xs.insert(xs.end(), x.begin(), x.end());
        std::vector<SetRef> ys{model.set_var(IntSet(0, 0), IntSet(0, 0))};
        ys.insert(ys.end(), y.begin(), y.end());
        channel(model, xs, ys, opt.ipl());
        count(model, x, IntSetArgs(std::vector<IntSet>(nn, IntSet(nn, nn))), IntArgs::create(nn, 1), IPL_DOM);
    }

    if (!x.empty()) {
        if (opt.branching() == BRANCH_NONE)
            branch(model, x, INT_VAR_NONE(), INT_VAL_SPLIT_MIN());
        else if (opt.branching() == BRANCH_SIZE)
            branch(model, x, INT_VAR_SIZE_MIN(), INT_VAL_SPLIT_MIN());
        else if (opt.branching() == BRANCH_SIZE_DEGREE)
            branch(model, x, INT_VAR_DEGREE_SIZE_MAX(), INT_VAL_SPLIT_MIN());
        else if (opt.branching() == BRANCH_SIZE_AFC)
            branch(model, x, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_SPLIT_MIN());
        else
            branch(model, x, INT_VAR_AFC_MAX(opt.decay()), INT_VAL_SPLIT_MIN());
    }
    if (!y.empty()) {
        if (opt.branching() == BRANCH_NONE)
            branch(model, y, SET_VAR_NONE(), SET_VAL_MIN_INC());
        else if (opt.branching() == BRANCH_SIZE)
            branch(model, y, SET_VAR_SIZE_MIN(), SET_VAL_MIN_INC());
        else if (opt.branching() == BRANCH_SIZE_DEGREE)
            branch(model, y, SET_VAR_DEGREE_SIZE_MAX(), SET_VAL_MIN_INC());
        else if (opt.branching() == BRANCH_SIZE_AFC)
            branch(model, y, SET_VAR_AFC_SIZE_MAX(opt.decay()), SET_VAL_MIN_INC());
        else
            branch(model, y, SET_VAR_AFC_MAX(opt.decay()), SET_VAL_MIN_INC());
    }

    ModelDependencies dependencies;
    dependencies.integers = x;
    dependencies.sets = y;
    output_callback(model, "sudoku-advanced", dependencies, [x, y, nn](ModelOutputContext& context) {
        context.stream() << (x.empty() ? "\t" : "  ");
        for (int i = 0; i < nn * nn; i++) {
            // Zero marks a field whose value is not known yet
            int value = 0;
            if (!x.empty()) {
                const IntVar field = context.var(x[i]);
                if (field.assigned())
                    value = field.val();
            } else {
                for (int j = 0; j < nn; j++)
                    if (context.var(y[j]).contains(i + 1)) {
                        value = j + 1;
                        break;
                    }
            }
            if (value == 0)
                context.stream() << ".";
            else
                print_value(context.stream(), value);
            context.stream() << " ";
            if ((i + 1) % nn == 0)
                context.stream() << '\n' << (x.empty() ? "\t" : "  ");
        }
        context.stream() << '\n';
    });
#else
    if (opt.branching() == BRANCH_NONE)
        branch(model, x, INT_VAR_NONE(), INT_VAL_SPLIT_MIN());
    else if (opt.branching() == BRANCH_SIZE)
        branch(model, x, INT_VAR_SIZE_MIN(), INT_VAL_SPLIT_MIN());
    else if (opt.branching() == BRANCH_SIZE_DEGREE)
        branch(model, x, INT_VAR_DEGREE_SIZE_MAX(), INT_VAL_SPLIT_MIN());
    else if (opt.branching() == BRANCH_SIZE_AFC)
        branch(model, x, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_SPLIT_MIN());
    else
        branch(model, x, INT_VAR_AFC_MAX(opt.decay()), INT_VAL_SPLIT_MIN());
    output_callback(model, "sudoku-advanced", {x}, [x, nn](ModelOutputContext& context) {
        context.stream() << "  ";
        for (int i = 0; i < nn * nn; i++) {
            const IntVar field = context.var(x[i]);
            if (field.assigned())
                print_value(context.stream(), field.val());
            else
                context.stream() << ".";
            context.stream() << " ";
            if ((i + 1) % nn == 0)
                context.stream() << '\n' << "  ";
        }
        context.stream() << '\n';
    });
#endif
    return model;
}

/// Return the instance in \a opt, or nothing after reporting why there is none
static std::optional<SudokuInstance>
read_instance(const InstanceOptions& opt) {
    try {
        SudokuInstance si(opt);
        if (si.valid())
            return si;
        std::cerr << "Error: instance must be a number between 0 and " << n_examples - 1 << " or a file" << '\n';
    } catch (const Instance::Error& e) {
        std::cerr << e.what() << '\n';
    }
    return std::nullopt;
}

int
main(int argc, char* argv[]) {
    ModelDriverOptions<InstanceOptions> opt("Sudoku", instance_spec);
    opt.instance("0");
    opt.ipl(IPL_DOM);
    opt.solutions(1);
#ifdef GECODE_HAS_SET_VARS
    opt.model(MODEL_INT);
    opt.model(MODEL_INT, "int", "use integer constraints");
    opt.model(MODEL_SET, "set", "use set constraints");
    opt.model(MODEL_MIXED, "mixed", "use both integer and set constraints");
    opt.propagation(PROP_NONE);
    opt.propagation(PROP_NONE, "none", "no additional constraints");
    opt.propagation(PROP_SAME, "same", "additional \"same\" constraint for integer model");
#endif
    opt.branching(BRANCH_SIZE_AFC);
    opt.branching(BRANCH_NONE, "none", "none");
    opt.branching(BRANCH_SIZE, "size", "min size");
    opt.branching(BRANCH_SIZE_DEGREE, "sizedeg", "min size over degree");
    opt.branching(BRANCH_SIZE_AFC, "sizeafc", "min size over afc");
    opt.branching(BRANCH_AFC, "afc", "maximum afc");
    opt.parse(argc, argv);
    const std::optional<SudokuInstance> si = read_instance(opt);
    if (!si)
        return 1;

    run_model(opt, sudoku_advanced(opt, *si));
    return 0;
}

// STATISTICS: example-any
