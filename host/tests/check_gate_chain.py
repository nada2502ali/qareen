#!/usr/bin/env python3
"""D12: a gate does not chain a failed build into its checker with a semicolon.

The defect: several gates ran `make -s render >/dev/null 2>&1; python3 ../tests/check_x.py`, so the build's exit status
was discarded and the gate reported the checker's verdict alone. A tree that does not build could still be judged by a
checker reading whatever the last good build left behind - the one shape that can turn a broken build into a green
gate.

The fix was `&&` everywhere, and this is what keeps it: for every gate in the GATES table, a segment that runs a build
or a sweep must not be followed by `;` before the checker. It reads the table rather than a list of names, so a gate
added tomorrow is held to the same rule.
"""
import pathlib
import re
import sys

MAKEFILE = pathlib.Path(__file__).resolve().parent.parent / "render" / "Makefile"
BUILD = re.compile(r"(^|\s)(make\b|\$\(MAKE\)|\./sweep\.sh|\./render\b)")
CHECKER = re.compile(r"python3")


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
    for ln in block:
        m = re.match(r'\s*([a-z0-9-]+)="(.*)"\s*\\?$', ln)
        if not m:
            continue
        name, cmd = m.group(1), m.group(2)
        read += 1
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
    print("check_gate_chain: %d gate(s) read, %d failed" % (read, fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
