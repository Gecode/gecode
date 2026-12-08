#!/usr/bin/env python3

#  Main author:
#     Mikael Zayenz Lagerkvist <lagerkvist@gecode.dev>
#
#  Copyright:
#     Mikael Zayenz Lagerkvist, 2026
#
#  This file is part of Gecode, the generic constraint
#  development environment.
#
#  Permission is hereby granted, free of charge, to any person obtaining
#  a copy of this software and associated documentation files (the
#  "Software"), to deal in the Software without restriction, including
#  without limitation the rights to use, copy, modify, merge, publish,
#  distribute, sublicense, and/or sell copies of the Software, and to
#  permit persons to whom the Software is furnished to do so, subject to
#  the following conditions:
#
#  The above copyright notice and this permission notice shall be
#  included in all copies or substantial portions of the Software.
#
#  THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
#  EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
#  MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
#  NONINFRINGEMENT. IN NO EVENT SHALL THE AUTHORS OR COPYRIGHT HOLDERS BE
#  LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION
#  OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
#  WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

"""Check the code blocks of the Model guide against compiled sources.

Each C++ block of a guide must follow a marker line naming the source file
that holds its code, relative to the repository root:

    <!-- snippet: examples/model/lifecycle.cpp -->

A marker may also precede a block of another language, such as the expected
output that a test compares. The marked block must appear in its source as
consecutive lines; indentation counts only relative to the block. A line
starting with "// ..." elides one or more source lines. Name only sources
that the build compiles: the examples and the test executable.
"""

from __future__ import annotations

import argparse
import re
import sys
import textwrap
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
GUIDES = [ROOT / "docs" / "model" / "README.md"]
MARKER = re.compile(r"^<!-- snippet: (\S+) -->$")
FENCE = re.compile(r"^```(\S*)$")
CHECKED_LANGUAGES = {"cpp", "c++"}


def dedent(lines: list[str]) -> list[str]:
    return textwrap.dedent("\n".join(lines)).split("\n")


def chunks(block: list[str]) -> list[list[str]]:
    """Split a block at its elision lines."""
    result: list[list[str]] = [[]]
    for line in block:
        if line.strip().startswith("// ..."):
            result.append([])
        else:
            result[-1].append(line)
    return [dedent(chunk) for chunk in result if chunk]


def match_end(source: list[str], chunk: list[str], start: int) -> int | None:
    """Return the line after the first match of chunk at or after start."""
    for begin in range(start, len(source) - len(chunk) + 1):
        if dedent(source[begin:begin + len(chunk)]) == chunk:
            return begin + len(chunk)
    return None


def describe_mismatch(source: list[str], chunk: list[str]) -> str:
    """Describe the first line of chunk that its best partial match lacks."""
    best, best_begin = 0, 0
    for begin in range(len(source)):
        matched = 0
        while (matched < len(chunk) and begin + matched < len(source) and
               source[begin + matched].strip() == chunk[matched].strip()):
            matched += 1
        if matched > best:
            best, best_begin = matched, begin
    if best == len(chunk):
        return "indentation differs"
    found = source[best_begin + best].strip() if best and best_begin + best < len(source) else "nothing"
    return f"no source has {chunk[best].strip()!r}; closest source line is {found!r}"


def check_block(guide: Path, line: int, path: str, block: list[str]) -> str | None:
    source_path = ROOT / path
    if not source_path.is_file():
        return f"{guide}:{line}: missing source {path}"
    source = source_path.read_text().split("\n")
    position = 0
    for chunk in chunks(block):
        end = match_end(source, chunk, position)
        if end is None:
            return f"{guide}:{line}: block does not match {path}: {describe_mismatch(source, chunk)}"
        position = end
    return None


def check_guide(guide: Path) -> list[str]:
    errors: list[str] = []
    lines = guide.read_text().split("\n")
    shown = guide.relative_to(ROOT) if guide.is_relative_to(ROOT) else guide
    index = 0
    while index < len(lines):
        fence = FENCE.match(lines[index])
        marker = MARKER.match(lines[index])
        if marker and not (index + 1 < len(lines) and FENCE.match(lines[index + 1])):
            errors.append(f"{shown}:{index + 1}: marker is not followed by a code block")
        if not fence:
            index += 1
            continue
        end = index + 1
        while end < len(lines) and lines[end] != "```":
            end += 1
        previous = MARKER.match(lines[index - 1]) if index > 0 else None
        if previous:
            error = check_block(shown, index + 1, previous.group(1), lines[index + 1:end])
            if error:
                errors.append(error)
        elif fence.group(1) in CHECKED_LANGUAGES:
            errors.append(f"{shown}:{index + 1}: C++ block has no snippet marker")
        index = end + 1
    return errors


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("guides", nargs="*", type=Path, default=GUIDES, help="guides to check (default: Model guide)")
    arguments = parser.parse_args()
    errors = [error for guide in arguments.guides for error in check_guide(guide.resolve())]
    for error in errors:
        print(error, file=sys.stderr)
    return 1 if errors else 0


if __name__ == "__main__":
    sys.exit(main())
