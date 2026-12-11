/*
 *  Main author:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2026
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
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <limits>

using namespace Gecode;

namespace {

    using Board = std::array<int, 16>;

    /// Options for the initial scramble and bounded solution path.
    class PuzzleOptions : public ModelOptions {
        Driver::UnsignedIntOption _scramble;
        Driver::UnsignedIntOption _limit;

    public:
        static constexpr int MODEL_OPEN = 0;
        static constexpr int MODEL_FIXED = 1;
        static constexpr int BRANCH_MIN = 0;
        static constexpr int BRANCH_MANHATTAN = 1;
        static constexpr int SEARCH_BAB = 0;
        static constexpr int SEARCH_ASTAR = 1;
        static constexpr int SEARCH_CABS = 2;
        explicit PuzzleOptions(const char* name)
            : ModelOptions(name), _scramble("scramble", "number of random slides from the goal", 12),
              _limit("limit", "maximum number of solution moves", 12) {
            add(_scramble);
            add(_limit);
            model(MODEL_OPEN);
            model(MODEL_OPEN, "open", "construct states as the path grows");
            model(MODEL_FIXED, "fixed", "construct all bounded states initially");
            branching(BRANCH_MIN);
            branching(BRANCH_MIN, "min", "try the lowest blank position first");
            branching(BRANCH_MANHATTAN, "manhattan", "try the slide with least Manhattan distance first");
            search(SEARCH_BAB);
            search(SEARCH_BAB, "bab", "depth-first branch and bound");
#ifdef GECODE_HAS_EXPERIMENTAL
            search(SEARCH_ASTAR, "astar", "A* with Manhattan distance");
            search(SEARCH_CABS, "cabs", "complete anytime beam search");
#endif
            solutions(0);
            seed(1);
        }
        unsigned int
        scramble() const {
            return _scramble.value();
        }
        int
        limit() const {
            Int::Limits::check(16 * (static_cast<long long int>(_limit.value()) + 1), "FifteenPuzzle::limit");
            return static_cast<int>(_limit.value());
        }
    };

    Board
    goal() {
        return {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 0};
    }

    IntArgs
    neighbors(int blank) {
        IntArgs result;
        if (blank >= 4)
            result << blank - 4;
        if (blank % 4 != 0)
            result << blank - 1;
        if (blank % 4 != 3)
            result << blank + 1;
        if (blank < 12)
            result << blank + 4;
        return result;
    }

    Board
    initial_board(const PuzzleOptions& opt) {
        Board board = goal();
        Rnd random = opt.rnd();
        int blank = 15;
        int previous = -1;
        for (unsigned int i = 0; i < opt.scramble(); i++) {
            IntArgs choices;
            for (int neighbor : neighbors(blank))
                if (neighbor != previous)
                    choices << neighbor;
            int next = choices[random(static_cast<unsigned int>(choices.size()))];
            std::swap(board[blank], board[next]);
            previous = blank;
            blank = next;
        }
        return board;
    }

    int
    manhattan(const Board& board) {
        int distance = 0;
        for (int i = 0; i < 16; i++) {
            if (board[i] != 0) {
                const int target = board[i] - 1;
                distance += std::abs(i / 4 - target / 4) + std::abs(i % 4 - target % 4);
            }
        }
        return distance;
    }

    void
    print_board(std::ostream& os, const Board& board) {
        for (int i = 0; i < 16; i++) {
            os << std::setw(3) << board[i];
            if (i % 4 == 3)
                os << '\n';
        }
    }

    /// The pairs of adjacent positions, as (blank, next blank) tuples
    const TupleSet&
    adjacent_positions() {
        static const TupleSet table = [] {
            TupleSet adjacent(2);
            for (int i = 0; i < 16; i++) {
                for (int j : neighbors(i))
                    adjacent.add(IntArgs({i, j}));
            }
            adjacent.finalize();
            return adjacent;
        }();
        return table;
    }

    /// \name Native rules, posted by the open path's transition
    //@{
    void
    post_start(Home home, const IntVarArgs& tiles, IntVar blank, const Board& initial) {
        for (int i = 0; i < 16; i++)
            rel(home, tiles[i] == initial[i]);
        const int zero = static_cast<int>(std::ranges::find(initial, 0) - initial.begin());
        rel(home, blank == zero);
    }

    // Swap the blank with an adjacent tile and preserve every other position.
    void
    post_slide(Home home, const IntVarArgs& before, IntVar old_blank, const IntVarArgs& after, IntVar new_blank) {
        extensional(home, IntVarArgs({old_blank, new_blank}), adjacent_positions());
        rel(home, element(after, old_blank) == element(before, new_blank));
        rel(home, element(after, new_blank) == 0);
        for (int i = 0; i < 16; i++)
            rel(home, ((old_blank != i) && (new_blank != i)) >> (before[i] == after[i]));
    }

    // The last board must be solved; reaching the goal forbids a longer path.
    void
    post_goal(Home home, const IntVarArgs& tiles, IntVar length, int states) {
        const Board target = goal();
        BoolExpr matches(tiles[0] == target[0]);
        for (int i = 1; i < 16; i++)
            matches = matches && (tiles[i] == target[i]);
        BoolVar solved = expr(home, matches);
        rel(home, (length == states) >> solved);
        rel(home, solved >> (length <= states));
    }
    //@}

    /// \name The same rules for the fixed representation, posted on the model
    //@{
    void
    post_start(Model& model, const Model::IntExprArgs& tiles, IntRef blank, const Board& initial) {
        for (int i = 0; i < 16; i++)
            rel(model, tiles[i] == initial[i]);
        const int zero = static_cast<int>(std::ranges::find(initial, 0) - initial.begin());
        rel(model, blank == zero);
    }

    void
    post_slide(Model& model, const Model::IntExprArgs& before, IntRef old_blank, const Model::IntExprArgs& after,
               IntRef new_blank) {
        extensional(model, {old_blank, new_blank}, adjacent_positions());
        rel(model, element(after, old_blank) == element(before, new_blank));
        rel(model, element(after, new_blank) == 0);
        for (int i = 0; i < 16; i++)
            rel(model, ((old_blank != i) && (new_blank != i)) >> (before[i] == after[i]));
    }

    void
    post_goal(Model& model, const Model::IntExprArgs& tiles, IntRef length, int states) {
        const Board target = goal();
        Model::BoolExpr matches(tiles[0] == target[0]);
        for (int i = 1; i < 16; i++)
            matches = matches && (tiles[i] == target[i]);
        const BoolAux solved = expr(model, matches);
        rel(model, (length == states) >> solved);
        rel(model, solved >> (length <= states));
    }
    //@}

    /// The native tiles and blank positions of a puzzle in one space
    struct PuzzleVars {
        /// Sixteen tiles per board, for the constructed boards
        IntVarArgs tiles;
        /// The blank position of each constructed board
        IntVarArgs path;
        /// The number of boards on the solution path, including the start
        IntVar length;
    };

    /// The tiles of board \a i
    IntVarArgs
    board(const IntVarArgs& tiles, int i) {
        IntVarArgs result(16);
        for (int j = 0; j < 16; j++)
            result[j] = tiles[16 * i + j];
        return result;
    }

    /// The values of the assigned \a tiles of one board
    Board
    values(const IntVarArgs& tiles) {
        Board result;
        for (int i = 0; i < 16; i++)
            result[i] = tiles[i].val();
        return result;
    }

    /// The index of the last board of the assigned path prefix
    int
    depth(const PuzzleVars& puzzle) {
        int i = 0;
        while (i + 1 < puzzle.path.size() && puzzle.path[i + 1].assigned())
            i++;
        return i;
    }

    /// The best blank position for board \a i: the assigned preceding board
    /// changes only at the blank and the moved tile.
    int
    manhattan_value(const PuzzleVars& puzzle, IntVar next, int i) {
        const IntVarArgs before = board(puzzle.tiles, i - 1);
        const int blank = puzzle.path[i - 1].val();
        int best = next.min();
        int best_change = std::numeric_limits<int>::max();
        for (IntVarValues candidates(next); candidates(); ++candidates) {
            const int position = candidates.val();
            const int target = before[position].val() - 1;
            const int change = std::abs(blank / 4 - target / 4) + std::abs(blank % 4 - target % 4) -
                               std::abs(position / 4 - target / 4) - std::abs(position % 4 - target % 4);
            if (change < best_change) {
                best = position;
                best_change = change;
            }
        }
        return best;
    }

    /// A lower bound on the moves: the moves so far plus the Manhattan
    /// distance of the current board, or the length bound if larger
    int
    bound(const PuzzleVars& puzzle) {
        const int g = depth(puzzle);
        const int h = manhattan(values(board(puzzle.tiles, g)));
        return std::max(g + h, puzzle.length.min() - 1);
    }

    /// Print the moves and the blank positions of a solution
    void
    print_path(std::ostream& os, const IntVarArgs& path, int length) {
        os << "Moves: " << length - 1 << "\nBlank positions:";
        for (int i = 0; i < length; i++)
            os << ' ' << path[i].val();
        os << '\n';
    }

    /// The created positions of \a list
    IntVarArgs
    known_positions(const OpenIntVarList& list) {
        IntVarArgs result(list.known_length());
        for (int i = 0; i < list.known_length(); i++)
            result[i] = list[i];
        return result;
    }

    /// Open lists of the tiles and blank positions, built as the path grows
    struct OpenBoards {
        OpenIntRefList tiles;
        OpenIntRefList path;
        PuzzleVars
        vars(const Space& home) const {
            const ModelSpace& space = down_cast<const ModelSpace&>(home);
            const OpenIntVarList blanks = space.var(path);
            return {known_positions(space.var(tiles)), known_positions(blanks), blanks.length()};
        }
    };

    /// Construct board \a i of the open path \a path and post its rules
    void
    extend_path(Space& home, OpenIntRefList tile_handle, const Board& initial, OpenIntVarList path, int i) {
        OpenIntVarList tiles = down_cast<ModelSpace&>(home).var(tile_handle);
        tiles.materialize(home, 16 * (i + 1));
        if (home.failed())
            return;
        const IntVarArgs constructed = known_positions(tiles);
        if (i == 0)
            post_start(home, board(constructed, 0), path[0], initial);
        else
            post_slide(home, board(constructed, i - 1), path[i - 1], board(constructed, i), path[i]);
        post_goal(home, board(constructed, i), path.length(), i + 1);
    }

    /// Return the value branching that \a opt selects for \a boards
    template <class Boards>
    IntValBranch
    value_branch(const PuzzleOptions& opt, const Boards& boards) {
        if (opt.branching() != PuzzleOptions::BRANCH_MANHATTAN)
            return INT_VAL_MIN();
        return INT_VAL(
            [boards](const Space& home, IntVar next, int i) { return manhattan_value(boards.vars(home), next, i); });
    }

    /**
     * \file
     * \brief %Example: solve the 15-puzzle with an open list of states
     *
     * Start from a solvable board obtained by randomly sliding from the goal.
     * Each path variable records the blank position in one board. The tile list
     * holds sixteen variables per board. The transition on the path constructs
     * and constrains the next board when that position is created; the first
     * board is the start. Each new board uses the same slide and goal
     * constraints as the fixed representation. Propagation determines how much
     * of the path is constructed; the initial Manhattan distance bounds the
     * number of moves from below. With A* and CABS, the moves so far plus the
     * Manhattan distance of the current board is the bound.
     *
     * The goal closes the path. Length counts states including the start, so
     * branch and bound minimizes moves by minimizing the length.
     * The independent move limit bounds search and need not equal the scramble.
     * Defaults use twelve slides, seed one, and a twelve-move limit. Select
     * -model fixed to compare with an array representation; -scramble, -seed,
     * and -limit control the instance and search bound independently.
     * -branching min (default) tries blank positions in numerical order;
     * -branching manhattan tries the slide with the lowest resulting Manhattan
     * distance, breaking ties by the lowest position.
     *
     * \ingroup Example
     */
    Model
    open_puzzle_model(const PuzzleOptions& opt, const Board& initial, OpenBoards& boards) {
        const int states = opt.limit() + 1;
        Model model;
        const OpenIntRefList tiles = model.open_int_list(IntSet(0, 15), 16 * states);
        const OpenIntRefList path = model.open_int_list(
            IntSet(0, 15),
            [tiles, initial](Space& home, OpenIntVarList x, int i) { extend_path(home, tiles, initial, x, i); },
            states);
        boards = {tiles, path};
        rel(model, tiles.length() == 16 * path.length());
        rel(model, path.length() >= manhattan(initial) + 1);
        branch(model, path, INT_VAR_NONE(), value_branch(opt, boards));
        minimize(model, path.length());
        output_callback(model, "fifteen-puzzle", {path.length()}, [path](ModelOutputContext& context) {
            const OpenIntVarList blanks = context.var(path);
            print_path(context.stream(), known_positions(blanks), blanks.length().val());
        });
        return model;
    }

    /// Arrays of the tiles and blank positions of every bounded board
    struct FixedBoards {
        Model::IntRefArray tiles;
        Model::IntRefArray path;
        IntRef length;
        PuzzleVars
        vars(const Space& home) const {
            const ModelSpace& space = down_cast<const ModelSpace&>(home);
            return {space.var(tiles), space.var(path), space.var(length)};
        }
    };

    /// Whether search assigns board \a i: the next board of an unsolved prefix
    bool
    extends_prefix(const PuzzleVars& puzzle, int i) {
        const int d = depth(puzzle);
        return values(board(puzzle.tiles, d)) != goal() && i == d + 1;
    }

    /**
     * \brief Bounded representation using the same slide and goal rules
     *
     * All boards are constructed initially, including the unused suffix after
     * the goal. The branch filter considers only the next blank position and
     * stops when the assigned prefix reaches the goal.
     *
     * \ingroup Example
     */
    Model
    fixed_puzzle_model(const PuzzleOptions& opt, const Board& initial, FixedBoards& boards) {
        const int states = opt.limit() + 1;
        Model model;
        const Model::IntRefArray tiles = model.int_vars(16 * states, 0, 15);
        const Model::IntRefArray path = model.int_vars(states, 0, 15);
        const IntRef length = model.int_var(1, states);
        boards = {tiles, path, length};
        const auto rows = model.matrix(tiles, 16, states);
        post_start(model, rows.row(0), path[0], initial);
        post_goal(model, rows.row(0), length, 1);
        for (int i = 1; i < states; i++) {
            post_slide(model, rows.row(i - 1), path[i - 1], rows.row(i), path[i]);
            post_goal(model, rows.row(i), length, i + 1);
        }
        rel(model, length >= manhattan(initial) + 1);
        branch(model, path, INT_VAR_NONE(), value_branch(opt, boards),
               [boards](const Space& home, IntVar, int i) { return extends_prefix(boards.vars(home), i); });
        minimize(model, length);
        output_callback(model, "fifteen-puzzle", {Model::IntExprArgs(path) << length},
                        [path, length](ModelOutputContext& context) {
                            print_path(context.stream(), context.var(path), context.value(length));
                        });
        return model;
    }

    /// Run \a model with the search engine that \a opt selects
    template <class Boards>
    void
    run_search(PuzzleOptions& opt, Model model, [[maybe_unused]] const Boards& boards) {
        switch (opt.search()) {
        case PuzzleOptions::SEARCH_BAB:
            run_model(opt, std::move(model));
            break;
#ifdef GECODE_HAS_EXPERIMENTAL
        case PuzzleOptions::SEARCH_ASTAR:
        case PuzzleOptions::SEARCH_CABS: {
            Search::HeuristicGuidance guidance(
                Sense::Minimize, [&boards](const Space& home) -> std::int64_t { return bound(boards.vars(home)); });
            opt.guidance(&guidance);
            if (opt.search() == PuzzleOptions::SEARCH_ASTAR)
                ModelScript::run<ModelScript, AStar>(opt, std::move(model));
            else
                ModelScript::run<ModelScript, CABS>(opt, std::move(model));
            // The guidance lives only in this block
            opt.guidance(nullptr);
        } break;
#endif
        }
    }

} // namespace

int
main(int argc, char* argv[]) {
    PuzzleOptions opt("FifteenPuzzle");
    opt.parse_strict(argc, argv);
    const Board initial = initial_board(opt);
    if (opt.mode() == SM_SOLUTION) {
        std::cout << "Initial board (random state " << opt.rnd().state() << "):\n";
        print_board(std::cout, initial);
    }
    if (opt.model() == PuzzleOptions::MODEL_OPEN) {
        OpenBoards boards;
        run_search(opt, open_puzzle_model(opt, initial, boards), boards);
    } else {
        FixedBoards boards;
        run_search(opt, fixed_puzzle_model(opt, initial, boards), boards);
    }
    return 0;
}

// STATISTICS: example-any
