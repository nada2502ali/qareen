#!/usr/bin/env python3
"""The render build and the suite build see the same vendored include directories.

The row this holds: the render build and the suite build compile the same sources with different include sets,
so a source that includes mbedtls headers compiled in a suite and could not be built by the render target at all.
The two files that sat outside the render build for this reason were outside it for a build-flag reason, not a
code reason.

What it reads, all from host/render/Makefile and the source tree, with no build:
  1. the render build's include set: the -I tokens of HOST_INCS, which every render object is compiled with;
  2. the suite build's include set: the -I tokens the suite recipe adds beside TEST_INCS (the `extra=` of the
     suite loop);
  3. the sources under components/qareen/src that include a vendored header (mbedtls/...).
Two failures, each naming the line:
  - a vendored -I the suites use that HOST_INCS, the plain render build's set, lacks (the row's own defect:
    render 10 includes, suite 8, the mbedtls include missing);
  - a source that includes a vendored header, is in the plain render source list, and has no vendored -I in
    HOST_INCS to find it (it could not compile there).
An empty set fails: no suite include, no vendored include in the suite recipe, or no source that includes a
vendored header means the parse lost its subject, not that the build is fine.

Usage: check_build_flags.py [root]    root defaults to QAREEN_ROOT or two directories above this file.
"""
import os
import re
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("QAREEN_ROOT") or os.path.dirname(
    os.path.dirname(os.path.abspath(__file__)))
MK = os.path.join(ROOT, "host/render/Makefile")
VENDORED = re.compile(r"MBED_SRC|MBED_BUILD|mbedtls")
# The checked-in vendored tree. MBED_BUILD is a build output that exists only after the mbedtls build, so a plain render
# object cannot be asked to carry it; the source include dir is the one a header lookup needs.
SOURCE_TREE = re.compile(r"MBED_SRC")


def joined(lines):
    """The Makefile with backslash continuations folded, each logical line keeping its first line number."""
    out, cur, start = [], "", 0
    for i, l in enumerate(lines, 1):
        if not cur:
            start = i
        if l.rstrip().endswith("\\"):
            cur += l.rstrip()[:-1] + " "
        else:
            out.append((start, cur + l))
            cur = ""
    return out


def incs(text):
    return {t for t in re.findall(r"-I\S+", text)}


def main():
    try:
        lines = open(MK, encoding="utf-8", errors="replace").read().splitlines()
    except OSError as e:
        print("check_build_flags: NOT RUN - cannot read %s (%s)" % (MK, e.strerror))
        return 2
    logical = joined(lines)
    host_incs = crypto = src_hb = None
    suite_extra, suite_line = set(), 0
    for n, l in logical:
        if l.startswith("HOST_INCS :="):
            host_incs = (n, incs(l))
        elif l.startswith("CFLAGS_CRYPTO :="):
            crypto = (n, incs(l))
        elif l.startswith("SRC_HB :="):
            src_hb = l
        elif "extra=" in l and "-I" in l:
            suite_extra |= incs(l.split("extra=", 1)[1])
            suite_line = suite_line or n
    if not host_incs or not crypto:
        print("check_build_flags: no HOST_INCS or CFLAGS_CRYPTO in %s - nothing was measured" % MK)
        return 1
    suite_vendored = {t for t in suite_extra if SOURCE_TREE.search(t)}
    if not suite_vendored:
        print("check_build_flags: the suite recipe carries no vendored include - the parse lost its subject")
        return 1
    render_all = host_incs[1]
    bad = 0
    for t in sorted(suite_vendored):
        if t not in render_all:
            print("  FAIL the suites compile with %s (Makefile:%d) and the render build's include set lacks it "
                  "(HOST_INCS, Makefile:%d)" % (t, suite_line, host_incs[0]))
            bad += 1

    users = []
    for base, _d, files in os.walk(os.path.join(ROOT, "components/qareen/src")):
        for f in files:
            if f.endswith(".c"):
                p = os.path.join(base, f)
                if re.search(r'#\s*include\s*"mbedtls/', open(p, encoding="utf-8", errors="replace").read()):
                    users.append(f)
    if not users:
        print("check_build_flags: no source includes a vendored header - the scan found nothing to hold")
        return 1
    plain_has_vendored = any(VENDORED.search(t) for t in host_incs[1])
    in_plain = [u for u in users if src_hb and re.search(r"/%s\b" % re.escape(u), src_hb)]
    for u in in_plain:
        if not plain_has_vendored:
            print("  FAIL %s includes a vendored header and is in the plain render source list, and HOST_INCS "
                  "has no vendored include to find it" % u)
            bad += 1
    print("check_build_flags: %d vendored include(s) in the suite recipe, %d source(s) include a vendored header "
          "(%d in the plain render list), %d failed" % (len(suite_vendored), len(users), len(in_plain), bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
