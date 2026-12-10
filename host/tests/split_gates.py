#!/usr/bin/env python3
"""Print one half of the gate set, cut from GATES in host/render/Makefile.

The gate sets were two files in /tmp, cut when GATES held 50 lines and never regenerated. By the time
this was written GATES held 106, so the "50 of 50" that had been reported all day was a count of the
lines that ran and not of the set: six gates had not run in any set. A copy of a list is a second
owner of it, and the number beside a copy stops being the number beside the original.

The rule, written down rather than wherever the last list happened to end: the gates in the order the
Makefile declares them, split after ceil(N/2) lines, so half a is the first ceil(N/2) and half b is the
rest. Each half prints its own bounds - which lines of how many, and the first and last gate it holds -
so a missing tail is visible in the output of the run rather than only in a count somebody remembers.

    python3 split_gates.py --half a            # the lines, for a runner to read
    python3 split_gates.py --half a --bounds   # one line saying what this half is
"""
import math
import pathlib
import re
import sys

MAKEFILE = pathlib.Path(__file__).resolve().parents[1] / "render" / "Makefile"


def gates():
    lines = MAKEFILE.read_text(encoding="utf-8").splitlines()
    try:
        i = next(k for k, l in enumerate(lines) if l.startswith("GATES :=")) + 1
    except StopIteration:
        sys.exit("split_gates: no GATES in %s - an empty set is not a pass" % MAKEFILE)
    out = []
    for l in lines[i:]:
        # The last line of the block has no continuation, so a pattern that demands one reads 106 of the 107
        # lines and says nothing about the line it dropped: that is how ui-copy came to hold a gate line that no
        # set ever ran. A gate-shaped line is a gate; the block ends at the first line that is not one, and a line
        # that starts like a gate but does not parse stops the read rather than shortening the set.
        m = re.match(r'\s{2}([A-Za-z0-9_-]+)="(.*)"\s*(?:\\\s*)?$', l)
        if not m:
            if re.match(r'\s{2}[A-Za-z0-9_-]+=', l):
                sys.exit("split_gates: GATES line %d looks like a gate and did not parse: %r - a set cut short "
                         "is a set reported as done" % (i + out.__len__() + 1, l[:80]))
            break
        # $(MAKE) is expanded by make when the target runs; a runner reads these lines with sh, so the
        # expansion is done here the same way rather than left as a literal the shell cannot execute.
        out.append((m.group(1), m.group(2).replace('$(MAKE)', 'make')))
    if not out:
        sys.exit("split_gates: GATES parsed to nothing - the block's shape changed and this read none")
    return out


def main():
    args = sys.argv[1:]
    half = "a"
    if "--half" in args:
        half = args[args.index("--half") + 1]
    if half not in ("a", "b"):
        sys.exit("split_gates: --half takes a or b")
    g = gates()
    cut = math.ceil(len(g) / 2)
    part = g[:cut] if half == "a" else g[cut:]
    lo = 1 if half == "a" else cut + 1
    hi = cut if half == "a" else len(g)
    if not part:
        sys.exit("split_gates: half %s is empty - a half with no gates would run nothing and report done" % half)
    if "--bounds" in args:
        print("gates: half %s, lines %d-%d of %d, from '%s' to '%s'"
              % (half, lo, hi, len(g), part[0][0], part[-1][0]))
        return
    for name, cmd in part:
        print('%s="%s"' % (name, cmd))


if __name__ == "__main__":
    main()
