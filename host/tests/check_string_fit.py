#!/usr/bin/env python3
"""Q593 closed: a string a screen draws has to fit the surface that draws it, and the chip's compiler was the only thing
saying so.

The card press's refusal was 136 bytes written into a 128-byte note. The host suites could not have seen it - they
never draw that surface - and the device build caught it as a -Werror=format-truncation. That is a class, not an
accident: every user-visible string has a length the surface enforces, and a string that is too long is truncated
silently wherever the compiler is not watching.

This reads the source rather than the device. The surfaces are the fixed-size char arrays the pages write into, taken
from the tree itself, so the list cannot drift from the code; and every snprintf into one of them is measured against
its capacity. A literal with no conversions is measured exactly. A literal with conversions is measured at its floor -
the literal parts plus one character for each conversion - so a string that cannot fit even before its variables are
filled in is a failure, and one that might fit is left to the compiler on the device build.

What this cannot see: a buffer whose size is not a literal in the same file, a string assembled by strcat, or a
surface that clips rather than truncating. A clipping surface is not a fit problem, it is a design problem, and
clipping is only acceptable if the clipped text is never the thing that carries the meaning. It is a floor, and a floor that fails on the source is worth more than a
device build nobody runs.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
SRC = os.path.join(ROOT, "components", "qareen", "src")

# A fixed-size char array, wherever it is declared. `static char s_note[128];` and `char buf[96];` both count.
DECL = re.compile(r"\b(?:static\s+)?char\s+([A-Za-z_]\w*)\s*\[\s*(\d+)\s*\]")
# snprintf(NAME, sizeof NAME, "..."); the format is captured up to the first unescaped quote.
CALL = re.compile(r"snprintf\s*\(\s*([A-Za-z_]\w*)\s*,\s*sizeof\s*\1\s*,\s*((?:\s*\"(?:[^\"\\]|\\.)*\"\s*)+)")


def c_string_length(literal_text):
    """Length of a C literal (which may be several concatenated pieces) as the compiler sees it, plus the floor the
    conversions contribute. Returns (floor, exact) where exact is True when there are no conversions."""
    pieces = re.findall(r"\"((?:[^\"\\]|\\.)*)\"", literal_text)
    total = 0
    conversions = 0
    for p in pieces:
        i = 0
        while i < len(p):
            ch = p[i]
            if ch == "\\":
                # an escape: one character, whatever it is
                if p[i + 1:i + 2] in ("x",) and re.match(r"[0-9A-Fa-f]", p[i + 2:i + 3] or ""):
                    j = i + 2
                    while j < len(p) and p[j] in "0123456789abcdefABCDEF":
                        j += 1
                    i = j
                elif p[i + 1:i + 2].isdigit():
                    j = i + 1
                    while j < len(p) and p[j].isdigit():
                        j += 1
                    i = j
                else:
                    i += 2
                total += 1
                continue
            if ch == "%":
                if p[i + 1:i + 2] == "%":
                    i += 2
                    total += 1
                    continue
                # a conversion: skip flags, width, precision, length, then the conversion character
                m = re.match(r"%[-+ #0]*\d*(?:\.\d+)?(?:hh|h|ll|l|z|j|t)?[diouxXeEfgGaAcspn]", p[i:])
                if m:
                    conversions += 1
                    total += 1  # the floor: one character for the value
                    i += len(m.group(0))
                    continue
            total += 1
            i += 1
    return total, conversions == 0


def main():
    if not os.path.isdir(SRC):
        sys.exit("check_string_fit: NOT RUN - %s is missing" % SRC)
    problems = []
    surfaces = {}
    files = []
    for base, _dirs, names in os.walk(SRC):
        for n in sorted(names):
            if n.endswith(".c") or n.endswith(".h"):
                files.append(os.path.join(base, n))
    for path in files:
        text = open(path, encoding="utf-8", errors="replace").read()
        for m in DECL.finditer(text):
            name, size = m.group(1), int(m.group(2))
            # the same name may be declared in several files; keep the smallest capacity for that name in its file
            surfaces.setdefault((path, name), size)
    for path in files:
        text = open(path, encoding="utf-8", errors="replace").read()
        for m in CALL.finditer(text):
            name, literal = m.group(1), m.group(2)
            size = surfaces.get((path, name))
            if size is None:
                continue
            floor, exact = c_string_length(literal)
            need = floor + 1  # the terminator
            if need > size:
                line = text[:m.start()].count("\n") + 1
                problems.append("%s:%d: %s holds %d bytes and this string needs at least %d%s"
                                % (os.path.relpath(path, ROOT), line, name, size, need,
                                   "" if exact else " (floor: conversions counted as one character each)"))
    if problems:
        for p in problems:
            print("  FAIL " + p)
        print("string fit: %d string(s) do not fit the surface that draws them" % len(problems))
        return 1
    print("string fit: %d surface(s) read from the tree, every literal written into one fits it" % len(surfaces))
    return 0


if __name__ == "__main__":
    sys.exit(main())
