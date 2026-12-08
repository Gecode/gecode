#!/usr/bin/env -S uv run --script
# /// script
# requires-python = ">=3.11"
# ///

"""Generate HTML for the most recent release section in changelog.in."""

import re
import sys
from collections import defaultdict


def main() -> int:
    first = True
    version = ""
    info = ""
    date = ""

    modclear = {
        "kernel": "Kernel",
        "search": "Search engines",
        "int": "Finite domain integers",
        "set": "Finite integer sets",
        "float": "Floats",
        "cpltset": "Finite integer sets with complete representation",
        "minimodel": "Minimal modeling support",
        "graph": "Graph constraints",
        "scheduling": "Scheduling constraints",
        "instance": "Instance reader",
        "model": "Symbolic models",
        "driver": "Script commandline driver",
        "iter": "Range and value iterators",
        "support": "Support algorithms and datastructures",
        "example": "Example scripts",
        "test": "Systematic tests",
        "gist": "Gist",
        "flatzinc": "Gecode/FlatZinc",
        "other": "General",
    }

    whatclear = {
        "bug": "Bug fixes",
        "performance": "Performance improvements",
        "documentation": "Documentation fixes",
        "new": "Additions",
        "removed": "Removals",
        "change": "Other changes",
    }

    rankclear = {"minor": "minor", "major": "major"}

    modorder = [
        "kernel",
        "search",
        "int",
        "set",
        "float",
        "cpltset",
        "scheduling",
        "graph",
        "minimodel",
        "instance",
        "model",
        "driver",
        "iter",
        "support",
        "example",
        "test",
        "gist",
        "flatzinc",
        "other",
    ]

    whatorder = ["new", "removed", "change", "bug", "performance", "documentation"]
    text = defaultdict(str)

    def flush_current_release() -> None:
        for experimental in (False, True):
            if experimental and any(text[(True, mod, what)] for mod in modorder for what in whatorder):
                sys.stdout.write("<h3>Experimental changes</h3>\n")
            sys.stdout.write("<ul>\n")
            for mod in modorder:
                if any(text[(experimental, mod, what)] for what in whatorder):
                    sys.stdout.write(f"<li>{modclear[mod]}\n<ul>\n")
                    for what in whatorder:
                        k = (experimental, mod, what)
                        if text[k]:
                            sys.stdout.write(f"<li>{whatclear[what]}\n<ul>" + text[k] + "</ul></li>\n")
                    sys.stdout.write("</ul></li>\n")
            sys.stdout.write("</ul>\n")
            if not any(text[(True, mod, what)] for mod in modorder for what in whatorder):
                break

    lines = sys.stdin.readlines()
    idx = 0
    current = None
    entry_number = 0

    while True:
        if current is None:
            if idx >= len(lines):
                break
            current = lines[idx]
            idx += 1
        l = current
        current = None

        if re.match(r"^\#", l):
            continue
        l = l.replace("%Gecode", "Gecode")

        if re.match(r"^\[RELEASE\]", l):
            if not first:
                flush_current_release()
                return 0

            first = False
            version = ""
            info = ""
            date = ""
            while idx < len(lines):
                l = lines[idx]
                idx += 1
                l = l.replace("%Gecode", "Gecode")
                if re.search(r"\[DESCRIPTION\]", l):
                    break
                m = re.search(r"Version:[\t ]*(.*)$", l)
                if m:
                    version = m.group(1)
                m = re.search(r"Date:[\t ]*(.*)$", l)
                if m:
                    date = m.group(1)
            while idx < len(lines):
                l = lines[idx]
                idx += 1
                l = l.replace("%Gecode", "Gecode")
                if re.search(r"\[ENTRY\]", l) or re.search(r"\[RELEASE\]", l):
                    current = l
                    break
                info = info + " " + l
            continue

        if re.match(r"^\[ENTRY\]", l):
            entry_number += 1
            experimental = False
            desc = ""
            bug = ""
            rank = ""
            what = ""
            mod = ""
            thanks = ""
            more = False

            while idx < len(lines):
                l = lines[idx]
                idx += 1
                l = l.replace("%Gecode", "Gecode")
                if re.search(r"\[DESCRIPTION\]", l):
                    break
                m = re.fullmatch(r"Experimental:[\t ]*(.*)\n?", l)
                if m:
                    value = m.group(1).rstrip("\n")
                    if value not in {"true", "false"}:
                        print("gencurrentchangelog: invalid Experimental value " + repr(value), file=sys.stderr)
                        return 1
                    experimental = value == "true"
                m = re.search(r"Module:[\t ]*(.*)$", l)
                if m:
                    mod = m.group(1)
                m = re.search(r"What:[\t ]*(.*)$", l)
                if m:
                    what = m.group(1)
                m = re.search(r"Rank:[\t ]*(.*)$", l)
                if m:
                    rank = m.group(1)
                m = re.search(r"Bug:[\t ]*(.*)$", l)
                if m:
                    bug = m.group(1)
                m = re.search(r"Thanks:[\t ]*(.*)$", l)
                if m:
                    thanks = m.group(1)

            while idx < len(lines):
                l = lines[idx]
                idx += 1
                l = l.replace("%Gecode", "Gecode")
                if re.search(r"\[ENTRY\]", l) or re.search(r"\[RELEASE\]", l):
                    current = l
                    break
                if re.search(r"\[MORE\]", l):
                    more = True
                elif not more:
                    if desc == "":
                        desc = l
                    else:
                        desc = desc + "      " + l

            if desc.endswith("\n"):
                desc = desc[:-1]
            if mod not in modclear or mod not in modorder:
                print(
                    f"gencurrentchangelog: entry {entry_number}: "
                    f"unknown module {mod!r}",
                    file=sys.stderr,
                )
                return 1
            if what not in whatclear or what not in whatorder:
                print(
                    f"gencurrentchangelog: entry {entry_number}: "
                    f"unknown change type {what!r}",
                    file=sys.stderr,
                )
                return 1
            if rank not in rankclear:
                print(
                    f"gencurrentchangelog: entry {entry_number}: "
                    f"unknown rank {rank!r}",
                    file=sys.stderr,
                )
                return 1

            rb = rankclear[rank]
            if bug != "":
                rb = rb + f", bugzilla entry {bug}"
            if thanks != "":
                rb = rb + f", thanks to {thanks}"
            k = (experimental, mod, what)
            text[k] = text[k] + f"    <li> {desc}({rb})</li>\n"
            continue

    if not first:
        flush_current_release()
        return 0

    sys.stdout.write(
        """Initial release (2005-12-06)

 No changes, of course.

"""
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
