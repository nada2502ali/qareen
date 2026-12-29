#!/usr/bin/env python3
"""Every gate line the Makefile declares is a gate the parser reads, and the two counts are equal.

The defect this exists for: a gate line was written with a quoted argument inside it (HB_OUT_DIR=\\"$DIR\\"), split_gates'
pattern did not accept it, and the set went from 152 gates to 115 without a word. The run then printed "113 of 115 in the
set" as if 115 were the set, and thirty-five gates were simply not measured. A set that is short is a set that says green
about gates it never ran.

Two sides, because either alone is a lie:
  - the Makefile's own gate lines, counted by the loosest rule that can only mean a gate (two spaces, a name, an equals);
  - the gates split_gates reads, which is what the set is cut from.
They must be equal, and any line the loose rule counts and the parser does not read is named with its number and its
first eighty characters, so the next person sees the line and not a count.

Usage: check_gate_count.py [root]     root defaults to QAREEN_ROOT or two directories above this file.
"""
import os
import re
import sys

# QAREEN_ROOT, when the set passes it, is the repository root; without it the root is three directories above this
# file (host/tests/check_gate_count.py), which is the same place. Two levels up is host/, and that mistake is why the
# first version of this check read host/host/render/Makefile.
ROOT = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("QAREEN_ROOT") or os.path.dirname(
    os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
MAKEFILE = os.path.join(ROOT, "host", "render", "Makefile")
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import split_gates  # noqa: E402  the one owner of how the set is cut


def loose(text):
    """Every line inside the GATES block that can only be a gate: two spaces, a name, an equals."""
    lines = text.splitlines()
    try:
        i = next(k for k, l in enumerate(lines) if l.startswith("GATES :=")) + 1
    except StopIteration:
        return None, []
    out = []
    for n, l in enumerate(lines[i:], start=i + 1):
        if re.match(r"\s{2}[A-Za-z0-9_-]+=", l):
            out.append((n, l))
        elif out and l.strip() == "":
            continue
        elif out and not l.startswith((" ", "\t")):
            break
    return i, out


def check(text):
    """(declared, parsed, unreadable) for one Makefile's text.

    declared: every line the loose rule counts inside the block, wherever it sits;
    parsed:   what split_gates reads, which walks from the block's first line and STOPS at the first line that is
              neither a gate nor blank - that stop is how a comment written inside the block took the set from 152 to
              115 without a word;
    unreadable: the loose lines after that stop, which are gates the set never ran.
    """
    lines = text.splitlines()
    try:
        i = next(k for k, l in enumerate(lines) if l.startswith("GATES :=")) + 1
    except StopIteration:
        return None
    pat = re.compile(r'\s{2}([A-Za-z0-9_-]+)="(.*)"\s*(?:\\\s*)?$')
    declared, parsed, unreadable, stopped = 0, 0, [], False
    for n, l in enumerate(lines[i:], start=i + 1):
        is_gate = bool(re.match(r"\s{2}[A-Za-z0-9_-]+=", l))
        if is_gate:
            declared += 1
            if not stopped and pat.match(l):
                parsed += 1
            else:
                unreadable.append((n, l))
        elif l.strip() == "":
            continue
        elif is_gate or l.startswith((" ", "\t")):
            # A line inside the block that is not a gate: the parser stops here, and every gate after it is unread.
            if not stopped:
                unreadable.append((n, l))
            stopped = True
        else:
            break
    return declared, parsed, unreadable


def main() -> int:
    try:
        text = open(MAKEFILE, encoding="utf-8").read()
    except OSError as e:
        print("check_gate_count: cannot read %s (%s)" % (MAKEFILE, e))
        return 1
    declared, parsed, unreadable = check(text)
    if declared is None:
        print("check_gate_count: no GATES block in %s - an empty set is not a pass" % MAKEFILE)
        return 1
    # The parser is the other side of the count, and it can refuse the block outright. A check that dies with the other
    # tool's message is not a check: its refusal becomes this check's own failing line, in this check's own words.
    try:
        real = len(split_gates.gates())
    except SystemExit as e:
        print("FAIL check_gate_count: split_gates refused the block and said: %s" % (e.code if e.code is not None else ""))
        return 1
    bad = []
    for n, l in unreadable:
        bad.append("line %d looks like a gate and the parser does not read it: %s" % (n, l.strip()[:80]))
    if parsed != declared:
        bad.append("the Makefile declares %d gate line(s) and the parser reads %d" % (declared, parsed))
    if real != parsed:
        bad.append("split_gates reads %d gate(s) from the file and the block's own lines are %d" % (real, parsed))

    # Two planted cases, run every time, because the failure this check exists for was not the one I first guessed.
    # The real one: a comment line written inside the block. split_gates walks from the block's first line and stops at
    # the first line that is not a gate, so a comment there takes every gate after it out of the set - which is exactly
    # what happened when the set read 115 instead of 152.
    planted_comment = ('GATES :=\n'
                       '  a="python3 a.py" \\\n'
                       '  # a note written inside the block\n'
                       '  b="python3 b.py" \\\n'
                       '  c="python3 c.py"\n')
    pc = check(planted_comment)
    # Three unreadable lines: the comment that stopped the parse and the two gates it hid.
    if not (pc and pc[0] == 3 and pc[1] == 1 and len(pc[2]) == 3):
        bad.append("the selftest did not see the planted comment inside the block (declared %s, parsed %s)"
                   % (pc[0] if pc else None, pc[1] if pc else None))

    # The control: a quoted argument inside a gate line parses fine, so a check that failed it would fail a line that
    # works. It is here so the difference between the two is written down and measured.
    planted_quoted = ('GATES :=\n'
                      '  good="python3 ok.py" \\\n'
                      '  quoted="python3 x.py --dir=\\"$D\\"" \\\n'
                      '  last="python3 last.py"\n')
    pq = check(planted_quoted)
    if not (pq and pq[0] == 3 and pq[1] == 3 and not pq[2]):
        bad.append("the selftest failed a quoted argument inside a gate line, which the parser reads (declared %s, "
                   "parsed %s)" % (pq[0] if pq else None, pq[1] if pq else None))

    if bad:
        for line in bad:
            print("FAIL check_gate_count: %s" % line)
        print("check_gate_count: %d gate line(s) declared, %d read, %d in the set" % (declared, parsed, real))
        return 1
    print("check_gate_count: %d gate line(s) declared, %d read by the parser, %d in the set, all equal; the "
          "planted comment inside the block is named and a quoted argument is read" % (declared, parsed, real))
    return 0


if __name__ == "__main__":
    sys.exit(main())
