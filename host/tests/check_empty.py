#!/usr/bin/env python3
"""An empty file under components/qareen is a named error, not a mystery.

Why this exists: a working copy is not the archive. A zero-byte file that was never added to git can sit on disk
and change what a build sees while nothing in the repository shows it - and an empty header shadowing a real one
is the worst version of that, because `#include "x.h"` resolves to the including file's own directory first, so
the include silently becomes nothing and every macro in it disappears from that translation unit. It cost an hour
of two people disagreeing about the same tree, and the check that ends that argument is three lines long.

Third-party trees are excluded by path, not by accident: components/lvgl legitimately carries empty files (a demo
asset and a fragment README at the time of writing), and host/vendor is fetched. Excluding them by path means a
new empty file under our own component is always a finding, and the exclusions are a decision someone wrote down.

Usage: check_empty.py [root]
"""
import os
import sys

ROOT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
OURS = "components/qareen"
EXCLUDED_PREFIXES = (
    "components/lvgl",
    "host/vendor",
    "managed_components",
    "graphify-out",
    ".git",
)


def main():
    root = os.path.abspath(ROOT)
    ours = os.path.join(root, OURS)
    if not os.path.isdir(ours):
        print("check_empty: no %s under %s" % (OURS, root))
        return 1
    empty, seen = [], 0
    start = os.path.join(root, OURS)
    for dirpath, dirnames, filenames in os.walk(start):
        rel = os.path.relpath(dirpath, root).replace(os.sep, "/")
        # Prune by the path the directory would have, so an exclusion is a written decision and not a substring
        # match: the first version compared the bare name against the prefix list and pruned "components" itself.
        dirnames[:] = [d for d in dirnames
                       if not any((rel + "/" + d) == e or (rel + "/" + d).startswith(e + "/")
                                  for e in EXCLUDED_PREFIXES)]
        for name in filenames:
            p = os.path.join(dirpath, name)
            if not os.path.isfile(p) or os.path.islink(p):
                continue
            seen += 1
            if os.path.getsize(p) == 0:
                empty.append(os.path.relpath(p, root))
    if empty:
        for e in empty[:20]:
            print("  %s: 0 bytes" % e)
        print("check_empty: %d empty file(s) under %s - a file whose whole content is nothing" % (len(empty), OURS))
        return 1
    print("check_empty: %d files under %s, none empty" % (seen, OURS))
    return 0


if __name__ == "__main__":
    sys.exit(main())
