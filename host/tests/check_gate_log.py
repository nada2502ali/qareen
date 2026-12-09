#!/usr/bin/env python3
"""A log line in the gate names only the cause its branch has established.

The defect: the code that reports why a decision changed was an exhaustive `else` after two tested causes, and it
logged one of them. A reader of the log was told the token's case did not match when nothing had tested that. A
branch that has not established a cause must say it does not know.

What it reads: components/qareen/src/core/hb_gate.c, no build. In the chain that tests `recorded == <CODE>`:
  - each tested branch's log must name that code's own cause, and no other code's cause;
  - the bare `else` that ends the chain must say "not identified" and must name none of the tested causes;
  - the `default:` of the record switch (the same shape) must say "not identified" and name no tested cause.
Causes are the table below; the code is the source of truth for what each is tested against.

An empty set fails: no chain found, or a chain with no bare else, means the parse lost its subject.

Usage: check_gate_log.py [root]    root defaults to QAREEN_ROOT or two directories above this file.
"""
import os
import re
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("QAREEN_ROOT") or os.path.dirname(
    os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "components/qareen/src/core/hb_gate.c")

# the code a branch tests -> the sentence fragment that names its cause
CAUSES = {
    "HB_GATE_REFUSED_UNRECORDED": "could not be written",
    "HB_GATE_REFUSED_SCOPE": "case does not match",
}
UNKNOWN = "not identified"


def strings(block):
    return " ".join(re.findall(r'"((?:[^"\\]|\\.)*)"', block))


def main():
    try:
        text = open(SRC, encoding="utf-8", errors="replace").read()
    except OSError as e:
        print("check_gate_log: NOT RUN - cannot read %s (%s)" % (SRC, e.strerror))
        return 2
    lines = text.splitlines()
    bad, checked = 0, 0

    # the chain: if (recorded == X) LOG; else if (recorded == Y) LOG; else LOG;
    chain = re.compile(r"(?:else\s+)?if\s*\(\s*recorded\s*==\s*(\w+)\s*\)\s*(HB_LOG\w\([^;]*;)", re.S)
    found = {}
    for m in chain.finditer(text):
        code, log = m.group(1), strings(m.group(2))
        found[code] = log
        line = text.count("\n", 0, m.start()) + 1
        want = CAUSES.get(code)
        if want is None:
            print("  FAIL hb_gate.c:%d tests %s and the checker has no cause for it - add it to CAUSES" % (line, code))
            bad += 1
            continue
        checked += 1
        if want not in log:
            print("  FAIL hb_gate.c:%d: the branch for %s logs %r and does not name its cause (%r)" % (line, code, log, want))
            bad += 1
        for other, frag in CAUSES.items():
            if other != code and frag in log:
                print("  FAIL hb_gate.c:%d: the branch for %s names the cause of %s" % (line, code, other))
                bad += 1
    if not found:
        print("check_gate_log: no `recorded == CODE` chain found in %s - nothing was measured" % SRC)
        return 1

    # the bare else that ends the chain
    last = max(m.end() for m in chain.finditer(text))
    tail = re.match(r"\s*else\s*(?:/\*.*?\*/\s*)?(HB_LOG\w\([^;]*;)", text[last:], re.S)
    if not tail:
        print("check_gate_log: the chain has no bare else with a log after it - nothing to hold")
        return 1
    log = strings(tail.group(1))
    line = text.count("\n", 0, last) + 1
    checked += 1
    if UNKNOWN not in log:
        print("  FAIL hb_gate.c:%d: the bare else says %r and does not say the cause is not identified" % (line, log))
        bad += 1
    for code, frag in CAUSES.items():
        if frag in log:
            print("  FAIL hb_gate.c:%d: the bare else logs a cause it has not established (%s: %r)" % (line, code, frag))
            bad += 1

    # the switch default of the same shape
    d = re.search(r"default:\s*(HB_LOG\w\([^;]*;)", text, re.S)
    if d:
        log = strings(d.group(1))
        line = text.count("\n", 0, d.start()) + 1
        checked += 1
        if UNKNOWN not in log:
            print("  FAIL hb_gate.c:%d: the switch default says %r and does not say the state is not identified" % (line, log))
            bad += 1
        for code, frag in CAUSES.items():
            if frag in log:
                print("  FAIL hb_gate.c:%d: the switch default logs a cause it has not established" % line)
                bad += 1
    print("check_gate_log: %d log site(s) checked, %d failed" % (checked, bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
