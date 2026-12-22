#!/usr/bin/env python3
"""D12: a gate does not chain a failed build into its checker with a semicolon.

The defect: several gates ran `make -s render >/dev/null 2>&1; python3 ../tests/check_x.py`, so the build's exit status
was discarded and the gate reported the checker's verdict alone. A tree that does not build could still be judged by a
checker reading whatever the last good build left behind - the one shape that can turn a broken build into a green
gate.

The fix was `&&` everywhere, and this is what keeps it: for every gate in the GATES table, a segment that runs a build
or a sweep must not be followed by `;` before the checker. It reads the table rather than a list of names, so a gate
added tomorrow is held to the same rule.

N8: it also printed "%d gate(s) read" and compared that number to nothing. A line the read's own regex skipped was a
gate this check did not look at while the line above it still said the table had been read - the uncovered gate and
the covered ones sharing one sentence. The count is asserted against the number split_gates.py owns, which is the
count the runners cut the set with, and a gate either reader misses is named.
"""
import pathlib
import re
import sys

sys.path.insert(0, str(pathlib.Path(__file__).resolve().parent))
import split_gates  # the owner of the gate count, so this check reads it rather than a second copy of it

MAKEFILE = pathlib.Path(__file__).resolve().parent.parent / "render" / "Makefile"
# D35: the vocabulary was make, $(MAKE), ./sweep.sh and ./render for a build and python3 for a checker, so a gate that
# ran `idf.py build >/dev/null; python3 check_x.py` passed the rule it was written for. The set is wider than the table
# uses today on purpose: a rule that only knows the words currently in the table stops holding the first time someone
# writes the next one. What it still cannot see is a build wrapped in a script whose name says nothing - that is what the
# sentence in the gate document is for, and it is why this is a vocabulary and not a proof.
BUILD = re.compile(r"(^|\s)(make\b|\$\(MAKE\)|\./sweep\.sh|\./render\b|\./render-crypto\b|idf\.py\b|cmake\b|"
                   r"ninja\b|gcc\b|clang\b|cc\b|npm\b|node\b)")
CHECKER = re.compile(r"python3|\bpython\b|\bbash\b|\bsh\s|node\b|\./check_[a-z_]+")


def gates_block(text):
    """The GATES := ... table, from its first line to the line that does not end in a backslash."""
    lines = text.splitlines()
    start = None
    for i, ln in enumerate(lines):
        if ln.startswith("GATES :="):
            start = i
            break
    if start is None:
        return None
    out = []
    for ln in lines[start:]:
        out.append(ln)
        if not ln.rstrip().endswith("\\"):
            break
    return out


def main():
    text = MAKEFILE.read_text(encoding="utf-8")
    block = gates_block(text)
    if block is None:
        print("check_gate_chain: the GATES table is not in %s - nothing was read, which is not a pass" % MAKEFILE)
        return 1
    fails = 0
    read = 0
    seen = []
    for ln in block:
        # N8: the name pattern had no underscore, so guard_order, readback_proof, rollback_boundary and
        # state_sentences were never read by this check - four gates it reported as covered by not looking at them.
        m = re.match(r'\s*([a-z0-9_-]+)="(.*)"\s*\\?$', ln)
        if not m:
            continue
        name, cmd = m.group(1), m.group(2)
        read += 1
        seen.append(name)
        # Split keeping the separators, then look for "build ; checker".
        parts = re.split(r"(&&|\|\||;)", cmd)
        for i, part in enumerate(parts):
            if part != ";":
                continue
            before = "".join(parts[:i])
            after = "".join(parts[i + 1:])
            last_seg = before.split("&&")[-1]
            if BUILD.search(last_seg) and CHECKER.search(after.split("&&")[0]):
                fails += 1
                print("  FAIL gate %s chains a build into its checker with ';' - a failed build is discarded and the "
                      "checker's verdict stands alone" % name)
    declared = [n for n, _ in split_gates.gates()]
    if read != len(declared):
        fails += 1
        missed = [n for n in declared if n not in seen]
        extra = [n for n in seen if n not in declared]
        print("  FAIL this read saw %d gate(s) and the table holds %d - a gate nobody read is a gate nobody held "
              "to the rule%s%s" % (read, len(declared),
                                   (": missed " + ", ".join(missed)) if missed else "",
                                   (": not in the table " + ", ".join(extra)) if extra else ""))
    print("check_gate_chain: %d gate(s) read of %d in the table, %d failed" % (read, len(declared), fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
