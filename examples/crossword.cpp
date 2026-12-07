/*
 *  Main authors:
 *     Christian Schulte <schulte@gecode.dev>
 *
 *  Copyright:
 *     Christian Schulte, 2009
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

#include "examples/scowl.hpp"

using namespace Gecode;

// Grid data
namespace {
    // Grid data
    extern const int* grids[];
    // Number of grids
    extern const unsigned int n_grids;
} // namespace

/**
 * \brief %Example: %Crossword puzzle
 *
 *  Fill crossword grids with words, that is construct a crossword
 *  puzzle. For a recent paper on this classical problem, see:
 *  Crossword Puzzles as a Constraint Problem, Anbulagan and Adi Botea,
 *  CP 2008, pages 550-554, Springer Verlag.
 *
 *  Note that "Modeling and Programming with Gecode" uses this example
 *  as a case study.
 *
 * \ingroup Example
 */
class Crossword : public Script {
protected:
    /// Width of crossword grid
    const int w;
    /// Height of crossword grid
    const int h;
    /// Letters for grid
    IntVarArray letters;

public:
    /// Which model to use
    enum {
        MODEL_ELEMENT, ///< Use element constraints per letter
        MODEL_TUPLESET ///< Use one tuple-set per word
    };
    /// Branching to use for model
    enum {
        BRANCH_WORDS_AFC,          ///< Branch on the words
        BRANCH_LETTERS_AFC,        ///< Branch on the letters
        BRANCH_LETTERS_AFC_ALL,    ///< Branch on the letters (try all values)
        BRANCH_WORDS_ACTION,       ///< Branch on the words
        BRANCH_LETTERS_ACTION,     ///< Branch on the letters
        BRANCH_LETTERS_ACTION_ALL, ///< Branch on the letters (try all values)
        BRANCH_WORDS_CHB,          ///< Branch on the words
        BRANCH_LETTERS_CHB,        ///< Branch on the letters
        BRANCH_LETTERS_CHB_ALL     ///< Branch on the letters (try all values)
    };
    /// Actual model
    Crossword(const SizeOptions& opt)
        : Script(opt), w(grids[opt.size()][0]), h(grids[opt.size()][1]), letters(*this, w * h, 'a', 'z') {
        // Pointer into the grid specification (width and height already skipped)
        const int* g = &grids[opt.size()][2];

        // Matrix for letters
        Matrix<IntVarArray> ml(letters, w, h);

        // Set black fields to 0
        {
            IntVar z(*this, 0, 0);
            for (int n = *g++; n--;) {
                int x = *g++, y = *g++;
                ml(x, y) = z;
            }
        }

        // Array of all words
        IntVarArgs allwords;

        switch (opt.model()) {
        case MODEL_ELEMENT:
            // While words of length w_l to process
            while (int w_l = *g++) {
                // Number of words of that length in the dictionary
                int n_w = dict.words(w_l);
                // Number of words of that length in the puzzle
                int n = *g++;

                if (n > n_w) {
                    fail();
                } else {
                    // Array of all words of length w_l
                    IntVarArgs words(*this, n, 0, n_w - 1);
                    allwords << words;

                    // All words of same length must be different
                    distinct(*this, words, opt.ipl());

                    for (int d = 0; d < w_l; d++) {
                        // Array that maps words to a letter at a certain position (shared among all element constraints)
                        IntSharedArray w2l(n_w);
                        // Initialize word to letter map
                        for (int i = n_w; i--;)
                            w2l[i] = dict.word(w_l, i)[d];
                        // Link word to letter variable
                        for (int i = 0; i < n; i++) {
                            // Get (x,y) coordinate where word begins
                            int x = g[3 * i + 0], y = g[3 * i + 1];
                            // Whether word is horizontal
                            bool h = (g[3 * i + 2] == 0);
                            // Constrain the letters to the words' letters
                            element(*this, w2l, words[i], h ? ml(x + d, y) : ml(x, y + d));
                        }
                    }
                    // Skip word coordinates
                    g += 3 * n;
                }
            }
            break;
        case MODEL_TUPLESET:
            // While words of length w_l to process
            while (int w_l = *g++) {
                // Number of words of that length in the dictionary
                int n_w = dict.words(w_l);
                // Number of words of that length in the puzzle
                int n = *g++;

                if (n > n_w) {
                    fail();
                } else {
                    // Setup tuple-set
                    TupleSet ts(w_l + 1);
                    {
                        IntArgs w(w_l + 1);
                        for (int i = 0; i < n_w; i++) {
                            for (int d = 0; d < w_l; d++)
                                w[d] = dict.word(w_l, i)[d];
                            w[w_l] = i;
                            ts.add(w);
                        }
                    }
                    ts.finalize(EPK_AUTO);

                    // Array of all words of length w_l
                    IntVarArgs words(*this, n, 0, n_w - 1);
                    allwords << words;

                    // All words of same length must be different
                    distinct(*this, words, opt.ipl());

                    // Constraint all words in puzzle
                    for (int i = 0; i < n; i++) {
                        // Get (x,y) coordinate where word begins
                        int x = *g++, y = *g++;
                        // Whether word is horizontal
                        bool h = (*g++ == 0);
                        // Letters in word plus word number
                        IntVarArgs w(w_l + 1);
                        w[w_l] = words[i];
                        if (h)
                            for (int d = 0; d < w_l; d++)
                                w[d] = ml(x + d, y);
                        else
                            for (int d = 0; d < w_l; d++)
                                w[d] = ml(x, y + d);
                        // Constrain word
                        extensional(*this, w, ts);
                    }
                }
            }
            break;
        }
        switch (opt.branching()) {
        case BRANCH_WORDS_AFC:
            // Branch by assigning words
            branch(*this, allwords, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_SPLIT_MIN(), nullptr, &print_words);
            break;
        case BRANCH_LETTERS_AFC:
            // Branch by assigning letters
            branch(*this, letters, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VAL_MIN(), nullptr, &print_letters);
            break;
        case BRANCH_LETTERS_AFC_ALL:
            // Branch by assigning letters (try all letters)
            branch(*this, letters, INT_VAR_AFC_SIZE_MAX(opt.decay()), INT_VALUES_MIN(), nullptr, &print_letters);
            break;
        case BRANCH_WORDS_ACTION:
            // Branch by assigning words
            branch(*this, allwords, INT_VAR_ACTION_SIZE_MAX(opt.decay()), INT_VAL_SPLIT_MIN(), nullptr, &print_words);
            break;
        case BRANCH_LETTERS_ACTION:
            // Branch by assigning letters
            branch(*this, letters, INT_VAR_ACTION_SIZE_MAX(opt.decay()), INT_VAL_MIN(), nullptr, &print_letters);
            break;
        case BRANCH_LETTERS_ACTION_ALL:
            // Branch by assigning letters (try all letters)
            branch(*this, letters, INT_VAR_ACTION_SIZE_MAX(opt.decay()), INT_VALUES_MIN(), nullptr, &print_letters);
            break;
        case BRANCH_WORDS_CHB:
            // Branch by assigning words
            branch(*this, allwords, INT_VAR_CHB_SIZE_MAX(), INT_VAL_SPLIT_MIN(), nullptr, &print_words);
            break;
        case BRANCH_LETTERS_CHB:
            // Branch by assigning letters
            branch(*this, letters, INT_VAR_CHB_SIZE_MAX(), INT_VAL_MIN(), nullptr, &print_letters);
            break;
        case BRANCH_LETTERS_CHB_ALL:
            // Branch by assigning letters (try all letters)
            branch(*this, letters, INT_VAR_CHB_SIZE_MAX(), INT_VALUES_MIN(), nullptr, &print_letters);
            break;
        }
    }
    /// Print brancher information when branching on letters
    static void
    print_letters(const Space& home, const Brancher&, unsigned int a, IntVar, int i, const int& n, std::ostream& os) {
        const Crossword& c = down_cast<const Crossword&>(home);
        int x = i % c.w, y = i / c.w;
        os << "letters[" << x << "," << y << "] " << ((a == 0) ? "=" : "!=") << " " << static_cast<char>(n);
    }
    /// Print brancher information when branching on words
    static void
    print_words(const Space&, const Brancher&, unsigned int a, IntVar, int i, const int& n, std::ostream& os) {
        os << "allwords[" << i << "] " << ((a == 0) ? "<=" : ">") << " " << n;
    }
    /// Post no-goods, and do not perform a restart when a solution is found
    void
    hub(HubContext& hc) override {
        if (hc.engine() == MetaEngine::Restart) {
            hc.nogoods().post(*this);
            if (hc.event() == MetaEvent::Solution)
                hc.decision(MetaDecision::Continue);
        }
        // For portfolio search, keep the branchers
    }

    /// Constructor for cloning \a s
    Crossword(Crossword& s) : Script(s), w(s.w), h(s.h) {
        letters.update(*this, s.letters);
    }
    /// Copy during cloning
    Space*
    copy() override {
        return new Crossword(*this);
    }
    /// Print solution
    void
    print(std::ostream& os) const override {
        // Matrix for letters
        Matrix<IntVarArray> ml(letters, w, h);
        for (int i = 0; i < h; i++) {
            os << '\t';
            for (int j = 0; j < w; j++)
                if (ml(j, i).assigned())
                    if (ml(j, i).val() == 0)
                        os << '*';
                    else
                        os << static_cast<char>(ml(j, i).val());
                else
                    os << '?';
            os << '\n';
        }
        os << '\n' << '\n';
    }
};

/** \brief Main-function
 *  \relates Crossword
 */
int
main(int argc, char* argv[]) {
    FileSizeOptions opt("Crossword");
    opt.size(10);
    opt.ipl(IPL_VAL);
    opt.model(Crossword::MODEL_ELEMENT);
    opt.model(Crossword::MODEL_ELEMENT, "element");
    opt.model(Crossword::MODEL_TUPLESET, "tuple-set");
    opt.branching(Crossword::BRANCH_LETTERS_AFC);
    opt.branching(Crossword::BRANCH_WORDS_AFC, "words-afc");
    opt.branching(Crossword::BRANCH_LETTERS_AFC, "letters-afc");
    opt.branching(Crossword::BRANCH_LETTERS_AFC_ALL, "letters-afc-all");
    opt.branching(Crossword::BRANCH_WORDS_ACTION, "words-action");
    opt.branching(Crossword::BRANCH_LETTERS_ACTION, "letters-action");
    opt.branching(Crossword::BRANCH_LETTERS_ACTION_ALL, "letters-action-all");
    opt.branching(Crossword::BRANCH_WORDS_CHB, "words-chb");
    opt.branching(Crossword::BRANCH_LETTERS_CHB, "letters-chb");
    opt.branching(Crossword::BRANCH_LETTERS_CHB_ALL, "letters-chb-all");
    opt.parse(argc, argv);
    dict.init(opt.file());
    if (opt.size() >= n_grids) {
        std::cerr << "Error: size must be between 0 and " << n_grids - 1 << '\n';
        return 1;
    }
    Script::run<Crossword, DFS, SizeOptions>(opt);
    return 0;
}

#include "examples/crossword-instances.hpp"

// STATISTICS: example-any
