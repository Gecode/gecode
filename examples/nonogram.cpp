/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2005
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

#include <gecode/driver.hh>
#include <gecode/int.hh>
#include <gecode/minimodel.hh>

#include <string>

using namespace Gecode;

namespace {

    /// List of specifications
    extern const int* specs[];
    /// Number of specifications
    extern const unsigned int n_examples;

    /**
     * \brief Reader spec for nonogram files
     *
     * The \c .non format exported by webpbn.com: keyword lines such as
     * <tt>width 20</tt> and <tt>height 15</tt>, then \c rows and
     * \c columns, each followed by one line of comma-separated clues per row
     * or column, where \c 0 stands for an empty line. Other keywords
     * (\c title, \c by, \c copyright, \c goal, ...) are ignored. See
     * Instance::Spec for the spec language.
     *
     * \relates Nonogram
     */
    const char* instance_spec = R"(format nonogram

separators ","
sections skip other {
  "width {width:1..}"
  "height {height:1..}"
  "rows" { repeat height { list row: 0.. until eol } }
  "columns" { repeat width { list col: 0.. until eol } }
}

check height <= 1000000 / width "the board must have at most a million fields"
check size(row) == height && size(col) == width "the numbers of rows and columns differ from the board size"
check count(row) <= 1 || min(row) > 0 "a 0 must be the only clue of its row"
check count(col) <= 1 || min(col) > 0 "a 0 must be the only clue of its column"
check sum(row) + count(row) - 1 <= width "the clues of a row do not fit into the width of the board"
check sum(col) + count(col) - 1 <= height "the clues of a column do not fit into the height of the board"
)";

    /**
     * \brief Return the specification for the instance in \a opt
     *
     * A number selects a built-in specification, anything else is a file
     * that is converted into the same layout and stored in \a file. Returns
     * null if there is no such instance. Throws Instance::Error if the file
     * cannot be read.
     */
    const int*
    specification(const InstanceOptions& opt, IntSharedArray& file) {
        unsigned int i;
        if (opt.builtin(i))
            return (i < n_examples) ? specs[i] : nullptr;
        if (!opt.is_file())
            return nullptr;
        // The spec has checked the data, so clues are at most a million
        Instance::Data d = opt.data();
        int w = static_cast<int>(d.integer("width")), h = static_cast<int>(d.integer("height"));
        // Width and height, then columns and rows: number of clues and clues
        IntArgs s;
        s << w << h;
        for (int k = 0; k < w + h; k++) {
            bool column = (k < w);
            IntArgs line = column ? d.ints("col", {k}) : d.ints("row", {k - w});
            IntArgs clues;
            for (int c : line)
                if (c > 0)
                    clues << c;
            s << clues.size();
            s << clues;
        }
        file = IntSharedArray(s);
        return &file[0];
    }

} // namespace

/**
 * \brief %Example: %Nonogram
 *
 * This example solves nonograms. A nonogram is composed of a matrix of
 * markers. For each row/column there is a specification on how many groups
 * of markers (separated by one or more unmarked spots) and their length.
 * The objective is to find a valid assignment, which incidentally may also
 * produce a pretty picture.
 *
 * See problem 12 at http://www.csplib.org/.
 *
 * The instance is either the number of a built-in specification or a
 * file in the \c .non format exported by webpbn.com.
 *
 * Note that "Modeling and Programming with Gecode" uses this example
 * as a case study.
 *
 * \ingroup Example
 *
 */
class Nonogram : public Script {
protected:
    /// Specification read from a file
    IntSharedArray file;
    /// Specification to be used
    const int* spec;
    /// Fields of board
    BoolVarArray b;

    /// Return width of board
    int
    width() const {
        return spec[0];
    }
    /// Return height of board
    int
    height() const {
        return spec[1];
    }

    /// Returns next regular expression for line starting from spos
    DFA
    line(int& spos) {
        REG r0(0), r1(1);
        REG border = *r0;
        REG between = +r0;
        int hints = spec[spos++];
        REG r = border;
        if (hints > 0) {
            r += r1(spec[spos], spec[spos]);
            spos++;
            for (int i = hints - 1; i--; spos++)
                r += between + r1(spec[spos], spec[spos]);
        }
        return r + border;
    }

public:
    // Branching variants
    enum {
        BRANCH_NONE, ///< Branch on rows/columns in order
        BRANCH_AFC,  ///< Use AFC for branching
    };

    /// Construction of the model.
    Nonogram(const InstanceOptions& opt)
        : Script(opt), spec(specification(opt, file)), b(*this, width() * height(), 0, 1) {
        Matrix<BoolVarArray> m(b, width(), height());

        {
            int spos = 2;
            // Post constraints for columns
            for (int w = 0; w < width(); w++)
                extensional(*this, m.col(w), line(spos));
            // Post constraints for rows
            for (int h = 0; h < height(); h++)
                extensional(*this, m.row(h), line(spos));
        }

        switch (opt.branching()) {
        case BRANCH_NONE: {
            /*
             * The following branches either by columns or rows, depending on
             * whether there are more hints relative to the height or width
             * for columns or rows.
             *
             * This idea is due to Pascal Van Hentenryck and has been suggested
             * to us by Hakan Kjellerstrand.
             */

            // Number of hints for columns
            int cols = 0;
            // Number of hints for rows
            int rows = 0;
            int spos = 2;
            for (int w = 0; w < width(); w++) {
                int hint = spec[spos++];
                cols += hint;
                spos += hint;
            }
            for (int h = 0; h < height(); h++) {
                int hint = spec[spos++];
                rows += hint;
                spos += hint;
            }

            if (rows * width() > cols * height()) {
                for (int w = 0; w < width(); w++)
                    branch(*this, m.col(w), BOOL_VAR_NONE(), BOOL_VAL_MAX());
            } else {
                for (int h = 0; h < height(); h++)
                    branch(*this, m.row(h), BOOL_VAR_NONE(), BOOL_VAL_MAX());
            }
        } break;
        case BRANCH_AFC:
            /*
             * The following just uses the AFC for branching. This is
             * equivalent to SIZE/AFC in this case since the variables are
             * binary.
             */
            branch(*this, b, BOOL_VAR_AFC_MAX(opt.decay()), BOOL_VAL_MAX());
            break;
        }
    }

    /// Constructor for cloning \a s
    Nonogram(Nonogram& s) : Script(s), file(s.file), spec(s.spec) {
        b.update(*this, s.b);
    }

    /// Copy space during cloning
    Space*
    copy() override {
        return new Nonogram(*this);
    }

    /// Print solution
    void
    print(std::ostream& os) const override {
        Matrix<BoolVarArray> m(b, width(), height());
        for (int h = 0; h < height(); ++h) {
            os << '\t';
            for (int w = 0; w < width(); ++w)
                os << ((m(w, h).val() == 1) ? '#' : ' ');
            os << '\n';
        }
        os << '\n';
    }
};

/** \brief Main-function
 *  \relates Nonogram
 */
int
main(int argc, char* argv[]) {
    InstanceOptions opt("Nonogram", instance_spec);
    opt.instance("8");
    opt.branching(Nonogram::BRANCH_AFC);
    opt.branching(Nonogram::BRANCH_NONE, "none", "Branch on rows/columns in order");
    opt.branching(Nonogram::BRANCH_AFC, "afc", "Use AFC for branching");
    opt.parse(argc, argv);
    try {
        IntSharedArray file;
        if (specification(opt, file) == nullptr) {
            std::cerr << "Error: instance must be a number between 0 and " << n_examples - 1 << " or a file" << '\n';
            return 1;
        }
    } catch (const Instance::Error& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
    Script::run<Nonogram, DFS, InstanceOptions>(opt);
    return 0;
}

#include "examples/nonogram-instances.hpp"

// STATISTICS: example-any
