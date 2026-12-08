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

"""Check the FlatZinc predicate table against the Gecode solver library.

Every predicate without a body in gecode/flatzinc/mznlib reaches fzn-gecode
as a FlatZinc call, so it needs a row of the predicate table (the prefixed and
exact rows in gecode/flatzinc/model-route*.cpp) whose arity range holds the
declared arity. In every feature profile, no two rows may claim one spelling;
a row's exact name may shadow another row's derived alias only where listed in
SHADOWED_ALIASES.
"""

from __future__ import annotations

import itertools
import pathlib
import re
import sys
from collections import defaultdict
from dataclasses import dataclass

ROOT = pathlib.Path(__file__).resolve().parents[1]
MZNLIB = ROOT / "gecode/flatzinc/mznlib"
ROUTE_SOURCES = sorted((ROOT / "gecode/flatzinc").glob("model-route*.cpp"))
FEATURE_MACROS = {
    "GECODE_HAS_SET_VARS": "set",
    "GECODE_HAS_FLOAT_VARS": "float",
    "GECODE_HAS_MPFR": "mpfr",
}
# The exact gecode_float_pow row wins over the gecode_ alias of float_pow.
SHADOWED_ALIASES = frozenset(("gecode_float_pow",))


@dataclass(frozen=True)
class PredicateRow:
    name: str
    prefixed: bool
    low: int
    high: int
    guard: frozenset[str]

    @property
    def aliases(self) -> tuple[str, ...]:
        return ("gecode_" + self.name, "fzn_" + self.name) if self.prefixed else ()

    def enabled(self, features: set[str]) -> bool:
        return all((g[1:] not in features) if g.startswith("!") else (g in features) for g in self.guard)


def predicate_rows() -> list[PredicateRow]:
    """Return the rows of the predicate table with their feature guards."""
    rows = []
    for path in ROUTE_SOURCES:
        guards: list[tuple[str, bool]] = []
        for line in path.read_text().splitlines():
            directive = re.match(r"\s*#\s*(ifdef|ifndef|else|endif)\s*(\w*)", line)
            if directive:
                op, macro = directive.groups()
                if op in ("ifdef", "ifndef"):
                    guards.append((macro, op == "ifdef"))
                elif op == "else":
                    guards[-1] = (guards[-1][0], not guards[-1][1])
                else:
                    guards.pop()
                continue
            match = re.match(r'\s*(prefixed|exact)\("([^"]+)",\s*\{(\d+),\s*(\d+)\}', line)
            if match:
                factory, name, low, high = match.groups()
                guard = frozenset(("" if positive else "!") + FEATURE_MACROS[macro]
                                  for macro, positive in guards if macro in FEATURE_MACROS)
                rows.append(PredicateRow(name, factory == "prefixed", int(low), int(high), guard))
    return rows


def mznlib_arities() -> dict[str, set[int]]:
    """Return the arities of each solver library predicate without a body."""
    arities: dict[str, set[int]] = defaultdict(set)
    for path in sorted(MZNLIB.rglob("*.mzn")):
        text = re.sub(r"%.*", "", path.read_text())
        for match in re.finditer(r"\bpredicate\s+([A-Za-z_]\w*)\s*\(", text):
            depth, arguments, segment = 1, 0, ""
            end = match.end()
            for end in range(match.end(), len(text)):
                char = text[end]
                if char in "([{":
                    depth += 1
                elif char in ")]}":
                    depth -= 1
                    if depth == 0:
                        break
                elif char == "," and depth == 1:
                    arguments += bool(segment.strip())
                    segment = ""
                    continue
                segment += char
            arguments += bool(segment.strip())
            if not re.match(r"\s*(::[^;=]*)?=", text[end + 1:]):
                arities[match.group(1)].add(arguments)
    return arities


def spelling_index(rows: list[PredicateRow], features: set[str]) -> tuple[dict[str, PredicateRow], list[str]]:
    """Return the rows by spelling in a feature profile, and the collisions."""
    errors = []
    exact: dict[str, PredicateRow] = {}
    aliases: dict[str, PredicateRow] = {}
    active = [row for row in rows if row.enabled(features)]
    for row in active:
        if row.name in exact:
            errors.append(f"duplicate row {row.name}")
        exact[row.name] = row
    for row in active:
        for alias in row.aliases:
            if alias in aliases:
                errors.append(f"alias {alias} of both {aliases[alias].name} and {row.name}")
            elif alias in exact and alias not in SHADOWED_ALIASES:
                errors.append(f"alias {alias} of {row.name} collides with a row")
            aliases[alias] = row
    profile = ",".join(sorted(features)) or "none"
    return aliases | exact, [f"profile {profile}: {error}" for error in errors]


def main() -> int:
    rows = predicate_rows()
    errors = []
    for size in range(len(FEATURE_MACROS) + 1):
        for features in itertools.combinations(FEATURE_MACROS.values(), size):
            errors += spelling_index(rows, set(features))[1]
    index, _ = spelling_index(rows, set(FEATURE_MACROS.values()))
    names = {row.name for row in rows}
    aliases = {alias for row in rows for alias in row.aliases}
    errors += [f"shadowed alias {alias} no longer collides" for alias in sorted(SHADOWED_ALIASES - (names & aliases))]
    declared = mznlib_arities()
    for name, arities in sorted(declared.items()):
        row = index.get(name)
        if row is None:
            errors.append(f"mznlib predicate {name} has no row")
            continue
        outside = sorted(arity for arity in arities if not row.low <= arity <= row.high)
        if outside:
            errors.append(f"mznlib predicate {name}: arity {outside} outside row {row.name} {row.low}..{row.high}")
    for error in dict.fromkeys(errors):
        print(f"flatzinc-predicate-check: {error}", file=sys.stderr)
    if errors:
        return 1
    print(f"flatzinc-predicate-check: {len(rows)} rows cover {len(declared)} mznlib predicates")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
