#!/usr/bin/env python3
"""A format written into a fixed buffer in screen_boot.c fits its buffer at its widest.

The defect: a per-step status line was written into a 16-byte buffer whose widest form is 18 bytes, so a slow boot
step truncated the line the boot screen shows. It was found by the device build's format-truncation warning, not by
reading.

What it reads: components/qareen/src/ui/screen_boot.c, no build. For every `snprintf(NAME, SIZE, "FORMAT", ...)`
whose NAME is a `char NAME[N]` declared in the file:
  - SIZE is `sizeof(NAME)`, `sizeof NAME` or a number, and it is resolved to N (a SIZE larger than N is a failure
    by itself);
  - the widest output of FORMAT is computed when every conversion is numeric (%u %d %lu %ld %x %zu, with an
    optional width): fixed text plus the widest decimal of the conversion's type;
  - the widest output plus the terminator must not exceed N.
A format with a %s has no bound this check can compute, so it is counted and named as not measured, never as a pass.
An empty set fails: no measured site means the parse lost its subject.

Usage: check_status_buffer.py [root]    root defaults to QAREEN_ROOT or two directories above this file.
"""
import os
import re
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("QAREEN_ROOT") or os.path.dirname(
    os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "components/qareen/src/ui/screen_boot.c")

# widest decimal text of each conversion, sign included
WIDTH = {"u": 10, "d": 11, "i": 11, "x": 8, "X": 8, "lu": 20, "ld": 20, "llu": 20, "lld": 20, "zu": 20}
CONV = re.compile(r"%(-?\d*)(ll|l|z)?([udixXsc%])")


def widest(fmt):
    """(bytes, measured): the widest output, and False when a conversion has no computable bound."""
    n, last, ok = 0, 0, True
    for m in CONV.finditer(fmt):
        n += len(fmt[last:m.start()])
        last = m.end()
        width, mod, conv = m.group(1), m.group(2) or "", m.group(3)
        if conv == "%":
            n += 1
        elif conv == "c":
            n += 1
        elif conv == "s":
            ok = False
        else:
            w = WIDTH.get(mod + conv, 11)
            n += max(w, int(width.lstrip("-")) if width.lstrip("-").isdigit() else 0)
    n += len(fmt[last:])
    return n, ok


def main():
    try:
        text = open(SRC, encoding="utf-8", errors="replace").read()
    except OSError as e:
        print("check_status_buffer: NOT RUN - cannot read %s (%s)" % (SRC, e.strerror))
        return 2
    bufs = {m.group(1): int(m.group(2)) for m in re.finditer(r"\bchar\s+(\w+)\s*\[\s*(\d+)\s*\]", text)}
    site = re.compile(r'snprintf\s*\(\s*(\w+)\s*,\s*([^,]+?)\s*,\s*"((?:[^"\\]|\\.)*)"')
    measured, unmeasured, bad = 0, [], 0
    for m in site.finditer(text):
        name, size, fmt = m.group(1), m.group(2).strip(), m.group(3)
        line = text.count("\n", 0, m.start()) + 1
        if name not in bufs:
            continue
        cap = bufs[name]
        sm = re.fullmatch(r"sizeof\s*\(?\s*(\w+)\s*\)?", size)
        passed = cap if sm and sm.group(1) == name else (int(size) if size.isdigit() else None)
        if passed is None:
            unmeasured.append("screen_boot.c:%d %s (size %r)" % (line, name, size))
            continue
        if passed > cap:
            print("  FAIL screen_boot.c:%d: %s is told it holds %d and is declared %d" % (line, name, passed, cap))
            bad += 1
        w, ok = widest(fmt)
        if not ok:
            unmeasured.append("screen_boot.c:%d %s (%%s has no bound)" % (line, name))
            continue
        measured += 1
        if w + 1 > cap:
            print("  FAIL screen_boot.c:%d: %r writes up to %d bytes into %s[%d]" % (line, fmt, w + 1, name, cap))
            bad += 1
    if not measured:
        print("check_status_buffer: no snprintf into a declared buffer could be measured - the parse lost its subject")
        return 1
    for u in unmeasured:
        print("  not measured: " + u)
    print("check_status_buffer: %d format(s) measured at their widest, %d not measured, %d failed"
          % (measured, len(unmeasured), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
