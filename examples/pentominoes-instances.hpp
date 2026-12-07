/*
 *  Main authors:
 *     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
 *
 *  Contributing authors:
 *     Guido Tack <tack@gecode.dev>
 *
 *  Copyright:
 *     Mikael Zayenz Lagerkvist, 2006
 *     Guido Tack, 2006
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

// NOLINTBEGIN(misc-definitions-in-headers): included by one example
/** \name Puzzle specifications
 *
 * \relates Pentominoes
 */
//@{
/// Small specification
static const TileSpec puzzle0[] = {
    // Width and height of board
    {4, 4, true, ""},
    {2, 3, 1,
     "XX"
     "X "
     "X "},
    {2, 1, 1, "XX"},
    {3, 3, 1,
     " XX"
     "  X"
     "XXX"},
    {1, 1, 1, "X"},
    {3, 1, 1, "XXX"}};
/// Standard specification
static const TileSpec puzzle1[] = {
    // Width and height of board
    {8, 8, true, ""},
    {3, 3, 1,
     "XXX"
     "XXX"
     "XX "},
    {5, 3, 1,
     "  XXX"
     "  X  "
     "XXX  "},
    {3, 4, 1,
     "XXX"
     "XXX"
     "  X"
     "  X"},
    {3, 4, 1,
     "XXX"
     "  X"
     "  X"
     "  X"},
    {2, 5, 1,
     " X"
     " X"
     " X"
     "XX"
     "XX"},
    {4, 2, 1,
     "XX  "
     "XXXX"},
    {3, 3, 1,
     "XXX"
     "  X"
     "  X"},
    {2, 3, 1,
     "XX"
     "X "
     "X "},
    {2, 4, 1,
     "XX"
     "XX"
     "XX"
     "XX"},
    {3, 2, 1,
     "XX "
     "XXX"}};

// Perfect square number 2 from examples/perfect-square.cc
static const TileSpec square2[] = {
    // Width and height of board
    {10, 10, true, ""},
    {6, 6, 1,
     "XXXXXX"
     "XXXXXX"
     "XXXXXX"
     "XXXXXX"
     "XXXXXX"
     "XXXXXX"},
    {4, 4, 3,
     "XXXX"
     "XXXX"
     "XXXX"
     "XXXX"},
    {2, 2, 4,
     "XX"
     "XX"}};

// Perfect square number 3 from examples/perfect-square.cc
static const TileSpec square3[] = {
    // Width and height of board
    {20, 20, true, ""},
    {9, 9, 1,
     "XXXXXXXXX"
     "XXXXXXXXX"
     "XXXXXXXXX"
     "XXXXXXXXX"
     "XXXXXXXXX"
     "XXXXXXXXX"
     "XXXXXXXXX"
     "XXXXXXXXX"
     "XXXXXXXXX"},
    {8, 8, 2,
     "XXXXXXXX"
     "XXXXXXXX"
     "XXXXXXXX"
     "XXXXXXXX"
     "XXXXXXXX"
     "XXXXXXXX"
     "XXXXXXXX"
     "XXXXXXXX"},
    {7, 7, 1,
     "XXXXXXX"
     "XXXXXXX"
     "XXXXXXX"
     "XXXXXXX"
     "XXXXXXX"
     "XXXXXXX"
     "XXXXXXX"},
    {5, 5, 1,
     "XXXXX"
     "XXXXX"
     "XXXXX"
     "XXXXX"
     "XXXXX"},
    {4, 4, 5,
     "XXXX"
     "XXXX"
     "XXXX"
     "XXXX"},
    {3, 3, 3,
     "XXX"
     "XXX"
     "XXX"},
    {2, 2, 2,
     "XX"
     "XX"},
    {1, 1, 2, "X"}};

static const TileSpec pentomino6x10[] = {
    // Width and height of board
    {10, 6, true, ""},
    {2, 4, 1,
     "X "
     "X "
     "X "
     "XX"},
    {3, 3, 1,
     "XX "
     " XX"
     " X "},
    {3, 3, 1,
     "XXX"
     " X "
     " X "},
    {3, 3, 1,
     "  X"
     " XX"
     "XX "},
    {2, 4, 1,
     " X"
     "XX"
     " X"
     " X"},
    {5, 1, 1, "XXXXX"},
    {3, 3, 1,
     "X  "
     "XXX"
     "  X"},
    {4, 2, 1,
     " XXX"
     "XX  "},
    {2, 3, 1,
     "XX"
     "XX"
     " X"},
    {3, 2, 1,
     "X X"
     "XXX"},
    {3, 3, 1,
     " X "
     "XXX"
     " X "},
    {3, 3, 1,
     "  X"
     "  X"
     "XXX"}};

static const TileSpec pentomino5x12[] = {
    // Width and height of board
    {12, 5, true, ""},
    {2, 4, 1,
     "X "
     "X "
     "X "
     "XX"},
    {3, 3, 1,
     "XX "
     " XX"
     " X "},
    {3, 3, 1,
     "XXX"
     " X "
     " X "},
    {3, 3, 1,
     "  X"
     " XX"
     "XX "},
    {2, 4, 1,
     " X"
     "XX"
     " X"
     " X"},
    {5, 1, 1, "XXXXX"},
    {3, 3, 1,
     "X  "
     "XXX"
     "  X"},
    {4, 2, 1,
     " XXX"
     "XX  "},
    {2, 3, 1,
     "XX"
     "XX"
     " X"},
    {3, 2, 1,
     "X X"
     "XXX"},
    {3, 3, 1,
     " X "
     "XXX"
     " X "},
    {3, 3, 1,
     "  X"
     "  X"
     "XXX"}};

static const TileSpec pentomino4x15[] = {
    // Width and height of board
    {15, 4, true, ""},
    {2, 4, 1,
     "X "
     "X "
     "X "
     "XX"},
    {3, 3, 1,
     "XX "
     " XX"
     " X "},
    {3, 3, 1,
     "XXX"
     " X "
     " X "},
    {3, 3, 1,
     "  X"
     " XX"
     "XX "},
    {2, 4, 1,
     " X"
     "XX"
     " X"
     " X"},
    {5, 1, 1, "XXXXX"},
    {3, 3, 1,
     "X  "
     "XXX"
     "  X"},
    {4, 2, 1,
     " XXX"
     "XX  "},
    {2, 3, 1,
     "XX"
     "XX"
     " X"},
    {3, 2, 1,
     "X X"
     "XXX"},
    {3, 3, 1,
     " X "
     "XXX"
     " X "},
    {3, 3, 1,
     "  X"
     "  X"
     "XXX"}};

static const TileSpec pentomino3x20[] = {
    // Width and height of board
    {20, 3, true, ""},
    {2, 4, 1,
     "X "
     "X "
     "X "
     "XX"},
    {3, 3, 1,
     "XX "
     " XX"
     " X "},
    {3, 3, 1,
     "XXX"
     " X "
     " X "},
    {3, 3, 1,
     "  X"
     " XX"
     "XX "},
    {2, 4, 1,
     " X"
     "XX"
     " X"
     " X"},
    {5, 1, 1, "XXXXX"},
    {3, 3, 1,
     "X  "
     "XXX"
     "  X"},
    {4, 2, 1,
     " XXX"
     "XX  "},
    {2, 3, 1,
     "XX"
     "XX"
     " X"},
    {3, 2, 1,
     "X X"
     "XXX"},
    {3, 3, 1,
     " X "
     "XXX"
     " X "},
    {3, 3, 1,
     "  X"
     "  X"
     "XXX"}};

/// List of specifications
const TileSpec* examples[] = {puzzle0,       puzzle1,       square2,       square3,
                              pentomino6x10, pentomino5x12, pentomino4x15, pentomino3x20};
const int examples_size[] = {sizeof(puzzle0) / sizeof(TileSpec),       sizeof(puzzle1) / sizeof(TileSpec),
                             sizeof(square2) / sizeof(TileSpec),       sizeof(square3) / sizeof(TileSpec),
                             sizeof(pentomino6x10) / sizeof(TileSpec), sizeof(pentomino5x12) / sizeof(TileSpec),
                             sizeof(pentomino4x15) / sizeof(TileSpec), sizeof(pentomino3x20) / sizeof(TileSpec)};

/// Number of specifications
const unsigned n_examples = sizeof(examples) / sizeof(TileSpec*);
//@}
// NOLINTEND(misc-definitions-in-headers)

// STATISTICS: example-any
