/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2012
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

#include <vector>

using namespace Gecode;

enum {
    SEARCH_DFS = 0,
    SEARCH_BAB = 1,
    SYMMETRY_NONE = 0,
    SYMMETRY_MATRIX = 1,
    SYMMETRY_VALUES = 2,
    MODEL_CORNERS = 1,
    MODEL_ROWS = 2,
    MODEL_COLUMNS = 4,
    NOT_ALL_EQUAL_NQ = 5,
    NOT_ALL_EQUAL_NAIVE = 6,
    NOT_ALL_EQUAL_REIFIED = 7,
    NOT_ALL_EQUAL_NVALUES = 8,
    NOT_ALL_EQUAL_COUNT = 9,
    NOT_ALL_EQUAL_DFA = 10,
    SAME_OR_0_REIFIED = 11,
    SAME_OR_0_DFA = 12,
    SAME_OR_0_TUPLE_SET = 13,
    DISTINCT_EXCEPT_0_REIFIED = 14,
    DISTINCT_EXCEPT_0_DFA = 15,
    DISTINCT_EXCEPT_0_COUNT = 16,
    NO_MONOCHROME_DECOMPOSITION = 17,
    NO_MONOCHROME_DFA = 18
};

class ColoredMatrixOptions : public ModelOptions {
    Driver::UnsignedIntOption _height, _width, _size, _colors;
    Driver::StringOption _not_all_equal, _same_or_0, _distinct_except_0;
    Driver::StringOption _no_monochrome_rectangle;

public:
    explicit ColoredMatrixOptions(const char* n)
        : ModelOptions(n), _height("height", "Height of matrix", 8), _width("width", "Width of matrix", 8),
          _size("size", "If different from 0, used as both width and height", 0),
          _colors("colors", "Maximum number of colors", 4),
          _not_all_equal("not-all-equal", "How to implement the not all equals constraint (used in corners model)",
                         NOT_ALL_EQUAL_NQ),
          _same_or_0(
              "same-or-0",
              "How to implement the same or 0 constraint (used in the decomposed no monochrome rectangle constraint)",
              SAME_OR_0_DFA),
          _distinct_except_0("distinct-except-0",
                             "How to implement the distinct except 0 constraint (used in the decomposed no monochrome "
                             "rectangle constraint)",
                             DISTINCT_EXCEPT_0_DFA),
          _no_monochrome_rectangle("no-monochrome-rectangle",
                                   "How to implement no monochrome rectangle (used in the rows model)",
                                   NO_MONOCHROME_DFA) {
        add(_height);
        add(_width);
        add(_size);
        add(_colors);
        add(_not_all_equal);
        add(_same_or_0);
        add(_distinct_except_0);
        add(_no_monochrome_rectangle);
        _search.add(SEARCH_DFS, "dfs", "Find a solution.");
        _search.add(SEARCH_BAB, "bab", "Find an optimal solution.");
        _search.value(SEARCH_DFS);
        _symmetry.add(SYMMETRY_NONE, "none", "Don't use symmetry breaking.");
        _symmetry.add(SYMMETRY_MATRIX, "matrix", "Order matrix rows and columns");
        _symmetry.add(SYMMETRY_VALUES, "values", "Order values");
        _symmetry.add(SYMMETRY_MATRIX | SYMMETRY_VALUES, "both", "Order both rows/columns and values");
        _symmetry.value(SYMMETRY_MATRIX);
        _model.add(MODEL_CORNERS, "corner", "Use direct corners model with not-all-equal constraints.");
        _model.add(MODEL_ROWS, "rows", "Use model on pairs of rows (same_or_0 and distinct_except_0 constraints).");
        _model.add(MODEL_ROWS | MODEL_CORNERS, "both", "Use both rows and corners model");
        _model.add(MODEL_COLUMNS, "columns",
                   "Use model on pairs of columns (same_or_0 and distinct_except_0 constraints).");
        _model.add(MODEL_ROWS | MODEL_COLUMNS, "matrix", "Use both rows and columns model");
        _model.value(MODEL_CORNERS);
        _not_all_equal.add(NOT_ALL_EQUAL_NQ, "nq", "Use nq constraint.");
        _not_all_equal.add(NOT_ALL_EQUAL_NAIVE, "naive", "Use naive reified decomposition.");
        _not_all_equal.add(NOT_ALL_EQUAL_REIFIED, "reified", "Use reified decomposition.");
        _not_all_equal.add(NOT_ALL_EQUAL_NVALUES, "nvalues", "Use nvalues.");
        _not_all_equal.add(NOT_ALL_EQUAL_COUNT, "count", "Use count.");
        _not_all_equal.add(NOT_ALL_EQUAL_DFA, "dfa", "Use dfa.");
        _same_or_0.add(SAME_OR_0_REIFIED, "reified", "Use reified decomposition.");
        _same_or_0.add(SAME_OR_0_TUPLE_SET, "tuple-set", "Use tuple set representation.");
        _same_or_0.add(SAME_OR_0_DFA, "dfa", "Use dfa representation.");
        _distinct_except_0.add(DISTINCT_EXCEPT_0_REIFIED, "reified", "Use reified decomposition.");
        _distinct_except_0.add(DISTINCT_EXCEPT_0_DFA, "dfa", "Use dfa decomposition.");
        _distinct_except_0.add(DISTINCT_EXCEPT_0_COUNT, "count", "Use global cardinality.");
        _no_monochrome_rectangle.add(NO_MONOCHROME_DECOMPOSITION, "decompositions",
                                     "Use decompositions into same_or_0 and distinct_except_0.");
        _no_monochrome_rectangle.add(NO_MONOCHROME_DFA, "dfa", "Use DFA as direct implementation.");
    }
    int
    height() const {
        return _size.value() == 0U ? static_cast<int>(_height.value()) : static_cast<int>(_size.value());
    }
    int
    width() const {
        return _size.value() == 0U ? static_cast<int>(_width.value()) : static_cast<int>(_size.value());
    }
    int
    colors() const {
        return static_cast<int>(_colors.value());
    }
    int
    not_all_equal() const {
        return _not_all_equal.value();
    }
    int
    same_or_0() const {
        return _same_or_0.value();
    }
    int
    distinct_except_0() const {
        return _distinct_except_0.value();
    }
    int
    no_monochrome_rectangle() const {
        return _no_monochrome_rectangle.value();
    }
};

namespace {
    /// Accepts (x,y,z) where z is the common color of x and y, or 0 if they differ
    DFA
    same_or_0_dfa(int colors) {
        const int ne = 2 * colors + 1, final = ne + 1;
        std::vector<DFA::Transition> t;
        for (int c = 1; c <= colors; c++)
            t.emplace_back(0, c, c);
        for (int s = 1; s <= colors; s++)
            for (int c = 1; c <= colors; c++)
                t.emplace_back(s, c, c == s ? colors + s : ne);
        for (int c = 1; c <= colors; c++)
            t.emplace_back(colors + c, c, final);
        t.emplace_back(ne, 0, final);
        t.emplace_back(-1, 0, -1);
        int finals[] = {final, -1};
        return DFA(0, t.data(), finals, true);
    }
    TupleSet
    same_or_0_tuple_set(int colors) {
        TupleSet ts(3);
        for (int i = 1; i <= colors; i++)
            for (int j = 1; j <= colors; j++)
                ts.add({i, j, i == j ? i : 0});
        ts.finalize(EPK_AUTO);
        return ts;
    }
    /// Accepts sequences that use each color at most once, and 0 freely
    ///
    /// The 2^n states for n colors are the sets of colors not used yet.
    DFA
    distinct_except_0_dfa(int colors) {
        const int states = 1 << colors;
        std::vector<DFA::Transition> t;
        for (int s = states; s--;) {
            t.emplace_back(s, 0, s);
            for (int c = 1; c <= colors; c++)
                if (s & (1 << (c - 1)))
                    t.emplace_back(s, c, s & ~(1 << (c - 1)));
        }
        t.emplace_back(-1, 0, -1);
        std::vector<int> finals;
        finals.reserve(states);
        for (int s = 0; s < states; s++)
            finals.push_back(s);
        finals.push_back(-1);
        return DFA(states - 1, t.data(), finals.data());
    }
    /// Accepts sequences of pairs where each monochromatic pair occurs at most once
    ///
    /// This combines same_or_0 and distinct_except_0. The base states are the
    /// sets of monochromatic pairs still available; from each of them, the first
    /// color of a pair leads to an intermediate state that remembers it.
    DFA
    no_monochrome_rectangle_dfa(int colors) {
        const int base = 1 << colors;
        std::vector<DFA::Transition> t;
        for (int s = base; s--;)
            for (int c = 1; c <= colors; c++) {
                const int remembered = s + c * base;
                t.emplace_back(s, c, remembered);
                for (int next = 1; next <= colors; next++) {
                    if (next != c)
                        t.emplace_back(remembered, next, s);
                    else if (s & (1 << (c - 1)))
                        t.emplace_back(remembered, c, s & ~(1 << (c - 1)));
                }
            }
        t.emplace_back(-1, 0, -1);
        std::vector<int> finals;
        finals.reserve(base);
        for (int s = 0; s < base; s++)
            finals.push_back(s);
        finals.push_back(-1);
        return DFA(base - 1, t.data(), finals.data());
    }
    /// Stays in the state of the first color until a different color is seen
    DFA
    not_all_equal_dfa(int colors) {
        const int final = colors + 1;
        std::vector<DFA::Transition> t;
        for (int c = 1; c <= colors; c++)
            t.emplace_back(0, c, c);
        for (int s = 1; s <= colors; s++)
            for (int c = 1; c <= colors; c++)
                t.emplace_back(s, c, s == c ? s : final);
        for (int c = 1; c <= colors; c++)
            t.emplace_back(final, c, final);
        t.emplace_back(-1, 0, -1);
        int finals[] = {final, -1};
        return DFA(0, t.data(), finals);
    }
} // namespace

/**
 * \file
 * \brief %Example: Colored matrix example.
 *
 * An n by m matrix is to be filled with k colors. It is a valid colored matrix iff
 * the corners of each rectangle do not have the same color.
 *
 * An example 5 by 4 matrix with three colors:
 * \code
 *   1 1 1 1 1
 *   1 2 2 3 3
 *   1 2 3 2 3
 *   1 2 3 3 2
 * \endcode
 *
 * \ingroup Example
 */
static Model
colored_matrix_model(const ColoredMatrixOptions& opt) {

    Model model;
    const int height = opt.height(), width = opt.width(), colors = opt.colors();
    auto x = model.int_vars(height * width, 1, colors);
    auto m = model.matrix(x, width, height);
    auto max_color = model.int_var(1, colors);
    max(model, x, max_color);

    const bool has_corners = (opt.model() & MODEL_CORNERS) && height > 1 && width > 1;
    const bool has_rectangles =
        ((opt.model() & MODEL_ROWS) && height > 1) || ((opt.model() & MODEL_COLUMNS) && width > 1);
    const bool decomposes_rectangles = has_rectangles && opt.no_monochrome_rectangle() == NO_MONOCHROME_DECOMPOSITION;
    const TupleSet same_or_0_tuples =
        decomposes_rectangles && opt.same_or_0() == SAME_OR_0_TUPLE_SET ? same_or_0_tuple_set(colors) : TupleSet();
    const DFA same_or_0_automaton =
        decomposes_rectangles && opt.same_or_0() == SAME_OR_0_DFA ? same_or_0_dfa(colors) : DFA();
    const DFA distinct_except_0_automaton = decomposes_rectangles && opt.distinct_except_0() == DISTINCT_EXCEPT_0_DFA
                                                ? distinct_except_0_dfa(colors)
                                                : DFA();
    const DFA not_all_equal_automaton =
        has_corners && opt.not_all_equal() == NOT_ALL_EQUAL_DFA ? not_all_equal_dfa(colors) : DFA();
    const DFA no_rectangle_automaton = has_rectangles && opt.no_monochrome_rectangle() == NO_MONOCHROME_DFA
                                           ? no_monochrome_rectangle_dfa(colors)
                                           : DFA();

    auto same_or_0 = [&](IntRef a, IntRef b) -> IntAux {
        auto result = model.int_aux(0, colors);
        if (opt.same_or_0() == SAME_OR_0_REIFIED) {
            auto same = model.bool_aux();
            rel(model, a == b, eqv(same));
            rel(model, result == a, eqv(same));
            // Implied by the previous constraint, but improves efficiency
            rel(model, result != 0, eqv(same));
        } else if (opt.same_or_0() == SAME_OR_0_TUPLE_SET) {
            extensional(model, {a, b, result}, same_or_0_tuples);
        } else {
            extensional(model, {a, b, result}, same_or_0_automaton);
        }
        return result;
    };
    auto distinct_except_0 = [&](const std::vector<Model::IntExpr>& v) {
        if (opt.distinct_except_0() == DISTINCT_EXCEPT_0_REIFIED) {
            for (int i = static_cast<int>(v.size()); i--;)
                for (int j = i; j--;) {
                    auto zero = model.bool_aux(), different = model.bool_aux();
                    rel(model, v[i] == 0, eqv(zero));
                    rel(model, v[i] != v[j], eqv(different));
                    rel(model, BOT_OR, {zero, different}, 1);
                }
        } else if (opt.distinct_except_0() == DISTINCT_EXCEPT_0_DFA) {
            extensional(model, v, distinct_except_0_automaton);
        } else {
            IntSetArgs counts(colors + 1);
            for (int c = 0; c <= colors; c++)
                counts[c] = IntSet(0, c == 0 ? static_cast<int>(v.size()) : 1);
            count(model, v, counts, opt.ipl() == IPL_DEF ? IPL_BND : opt.ipl());
        }
    };
    auto not_all_equal = [&](const std::vector<IntRef>& v) {
        if (opt.not_all_equal() == NOT_ALL_EQUAL_NQ) {
            rel(model, v, IRT_NQ);
        } else if (opt.not_all_equal() == NOT_ALL_EQUAL_NAIVE) {
            // Bad decomposition since too many disjuncts are created
            std::vector<Model::BoolExpr> ds;
            for (int i = static_cast<int>(v.size()); i--;)
                for (int j = i; j--;) {
                    auto d = model.bool_aux();
                    rel(model, v[i] != v[j], eqv(d));
                    ds.emplace_back(d);
                }
            rel(model, BOT_OR, ds, 1);
        } else if (opt.not_all_equal() == NOT_ALL_EQUAL_REIFIED) {
            std::vector<Model::BoolExpr> eq;
            for (std::size_t i = 0; i + 1 < v.size(); i++) {
                auto e = model.bool_aux();
                rel(model, v[i] == v[i + 1], eqv(e));
                eq.emplace_back(e);
            }
            rel(model, BOT_AND, eq, 0);
        } else if (opt.not_all_equal() == NOT_ALL_EQUAL_NVALUES) {
            auto n = model.int_var(0, static_cast<int>(v.size()));
            nvalues(model, v, IRT_EQ, n);
            rel(model, n > 1);
        } else if (opt.not_all_equal() == NOT_ALL_EQUAL_COUNT) {
            IntArgs values(colors);
            for (int c = 0; c < colors; c++)
                values[c] = c + 1;
            const IntSetArgs occurrences(std::vector<IntSet>(colors, IntSet(0, static_cast<int>(v.size()) - 1)));
            count(model, v, occurrences, values, opt.ipl());
        } else {
            extensional(model, v, not_all_equal_automaton);
        }
    };
    auto no_rectangle = [&](Model::IntRefMatrix a, Model::IntRefMatrix b) {
        if (opt.no_monochrome_rectangle() == NO_MONOCHROME_DECOMPOSITION) {
            std::vector<Model::IntExpr> z;
            z.reserve(a.size());
            for (std::size_t i = 0; i < a.size(); i++)
                z.emplace_back(same_or_0(a[i], b[i]));
            distinct_except_0(z);
        } else {
            std::vector<IntRef> z;
            z.reserve(2 * a.size());
            for (std::size_t i = 0; i < a.size(); i++) {
                z.push_back(a[i]);
                z.push_back(b[i]);
            }
            extensional(model, z, no_rectangle_automaton);
        }
    };

    if (opt.model() & MODEL_CORNERS)
        for (int c1 = 0; c1 < width; c1++)
            for (int c2 = c1 + 1; c2 < width; c2++)
                for (int r1 = 0; r1 < height; r1++)
                    for (int r2 = r1 + 1; r2 < height; r2++)
                        not_all_equal({m(c1, r1), m(c1, r2), m(c2, r1), m(c2, r2)});
    if (opt.model() & MODEL_ROWS)
        for (int r1 = 0; r1 < height; r1++)
            for (int r2 = r1 + 1; r2 < height; r2++)
                no_rectangle(m.row(r1), m.row(r2));
    if (opt.model() & MODEL_COLUMNS)
        for (int c1 = 0; c1 < width; c1++)
            for (int c2 = c1 + 1; c2 < width; c2++)
                no_rectangle(m.column(c1), m.column(c2));
    if (opt.symmetry() & SYMMETRY_MATRIX) {
        for (int r = 0; r < height - 1; r++)
            rel(model, m.row(r), IRT_LT, m.row(r + 1));
        for (int c = 0; c < width - 1; c++)
            rel(model, m.column(c), IRT_LT, m.column(c + 1));
    }
    // Value precedence is compatible with the row and column ordering
    if (opt.symmetry() & SYMMETRY_VALUES)
        precede(model, x, IntArgs::create(colors, 1));
    branch(model, x, tiebreak(INT_VAR_MIN_MIN(), INT_VAR_SIZE_MIN()), INT_VAL_MIN());
    if (opt.search() == SEARCH_BAB)
        minimize(model, max_color);
    ModelOutputFormat rows;
    rows.row_separator = " \n\t";
    output_text(model, "\t");
    output(model, m, rows);
    output_text(model, " \n\n\tmax color: ");
    output(model, max_color);
    output_text(model, "\n\n");
    return model;
}

int
main(int argc, char* argv[]) {
    ColoredMatrixOptions opt("Colored matrix");
    opt.parse_strict(argc, argv);
    Model model = colored_matrix_model(opt);
    run_model(opt, std::move(model));
    return 0;
}

// STATISTICS: example-any
