#!/usr/bin/env python3
"""Q534: every checker in host/tests is run by a gate, or is named with the row that will wire it.

The audit ran all 57 checkers one at a time and seven were red, and none of the seven was in the tests gate - so a
push could be green over checkers that were failing. A checker nobody runs is not a weaker check, it is no check,
and nothing in the tree noticed which was which.

Two directions, the same shape as the callers ratchet: a checker that is in neither the gate list nor the baseline
fails (a new unwatched checker), and a baseline entry that has since been wired fails until it is pruned (the
baseline may only shrink). Every baseline line carries a reason, because a bare name is a checker that silently does
not run.

Usage: check_gate_coverage.py [root]
"""
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
BASE = os.path.join(HERE, "gate-coverage-baseline.txt")


def gate_names(root):
    mk = os.path.join(root, "host/render/Makefile")
    text = open(mk, encoding="utf-8").read()
    block = text.split("GATES :=", 1)[1].split("\n\n", 1)[0]
    # A gate can name other checkers as arguments: negative-controls runs its plants through --only, and that list
    # names all 41. A checker merely mentioned in another gate's arguments is not wired - it does not run in the
    # fast set - and counting it would retire its baseline line while nothing runs it, which is a green number that
    # is not true. Only the command each gate actually runs counts.
    names = set()
    for entry in block.splitlines():
        names |= set(re.findall(r"check_([a-z_]+)\.py", entry.split("--only", 1)[0]))
        # A gate whose command is a script (`bash repaint_proof.sh`) names no checker in the block, and the
        # checkers that script runs were therefore counted as unwatched while they ran on every gate pass -
        # the same shape as a gate that prints green without running anything. Read the script it names.
        for script in re.findall(r"\bbash ([a-z0-9_]+\.sh)", entry):
            path = os.path.join(root, "host/render", script)
            if os.path.exists(path):
                names |= set(re.findall(r"check_([a-z_]+)\.py", open(path, encoding="utf-8").read()))
    return names


def baseline():
    rows = {}
    if not os.path.exists(BASE):
        return rows
    for line in open(BASE, encoding="utf-8"):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        name, sep, why = line.partition("  ")
        name = name.strip()
        if name.startswith("check_") and name.endswith(".py"):
            name = name[len("check_"):-3]
        if not sep or not why.strip():
            rows[name] = ""      # a bare name is an error, reported below
        else:
            rows[name] = why.strip()
    return rows


def main():
    root = sys.argv[1] if len(sys.argv) > 1 else os.path.abspath(os.path.join(HERE, "..", ".."))
    files = sorted(f[len("check_"):-3] for f in os.listdir(HERE)
                   if re.match(r"check_[a-z_]+\.py$", f))
    if not files:
        print("check_gate_coverage: no checkers found - the parse is wrong, not the tree")
        return 1
    wired = gate_names(root)
    if not wired:
        print("check_gate_coverage: the GATES block yielded no checker - the block moved or the parse is wrong")
        return 1
    base = baseline()
    problems = []
    unwatched = [f for f in files if f not in wired and f not in base]
    for f in unwatched:
        problems.append("check_%s.py runs in no gate and is not in the baseline" % f)
    stale = [n for n in base if n in wired]
    for n in stale:
        problems.append("check_%s.py is in the gate now - prune its baseline line" % n)
    bare = [n for n, why in base.items() if not why]
    for n in bare:
        problems.append("check_%s.py is in the baseline with no reason" % n)
    if problems:
        print("check_gate_coverage: the gate list and the tree disagree:")
        for p in problems:
            print("  " + p)
        return 1
    print("check_gate_coverage: %d checker(s), %d in the gate, %d in the baseline with a reason, 0 unwatched"
          % (len(files), len(wired & set(files)), len(base)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
