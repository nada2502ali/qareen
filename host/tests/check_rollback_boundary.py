#!/usr/bin/env python3
"""Q212 closed: the rollback limit is stated in the code, in the gate notes and in the rollback note, and it stays true.

The row's claim is not that the device detects rollback. It is that the device detects a card-only rollback, that
it cannot detect a restore of the card and NVS together, and that the tree says so where a reader meets it. That
claim can be checked, and the three ways it goes wrong are all detectable:

1. The sentence beside the comparison in hb_evidence.c is removed or softened, so a reader of the code meets an
   unqualified "rollback is detected".
2. docs/GATES.md stops naming the boundary.
3. docs/ROLLBACK.md loses the limit sentence.
4. The hardware fact changes: an eFuse call appears in src, which would be the one-way anchor the note says does
   not exist. That is not a failure of the note - it is the row's premise changing, so this checker fails and
   says the row must be measured again rather than quietly passing on a stale claim.

Exit 1 on any of those, or if the scan finds nothing to check.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", "/tmp/b/a7")

REQUIRED = [
    ("components/qareen/src/core/hb_evidence.c",
     ["card-only-rollback detector"],
     "the sentence beside the count comparison"),
    ("docs/GATES.md",
     ["rollback detection has a boundary", "consistent-pair restore"],
     "the gate note"),
    ("docs/ROLLBACK.md",
     ["card-only-rollback detector and nothing more",
      "a **consistent-pair restore**",
      "this is a limit the device has, not a gap somebody forgot"],
     "the rollback note"),
]


def main():
    if not os.path.isdir(ROOT):
        print("check_rollback_boundary: no tree at %s" % ROOT)
        return 1
    if not REQUIRED:
        print("check_rollback_boundary: the REQUIRED list is empty - an empty set is not a pass (Q439)")
        return 1
    failures = []
    checked = 0
    for rel, needles, what in REQUIRED:
        p = os.path.join(ROOT, rel)
        if not os.path.exists(p):
            failures.append("%s is missing - %s cannot be read" % (rel, what))
            continue
        text = open(p, encoding="utf-8", errors="replace").read().lower()
        checked += 1
        for n in needles:
            if n.lower() not in text:
                failures.append("%s no longer says %r - %s has been removed or softened" % (rel, n, what))

    # The hardware fact the limit rests on: no one-way storage is used.
    efuse = []
    for dirpath, _dirs, files in os.walk(os.path.join(ROOT, "components/qareen/src")):
        for fn in files:
            if not fn.endswith((".c", ".h")):
                continue
            p = os.path.join(dirpath, fn)
            for i, line in enumerate(open(p, encoding="utf-8", errors="replace").read().splitlines(), 1):
                # An eFuse API call, not the word: a panel label that reads "eFuse / none" is a statement
                # that the part is unused, which is the note's claim, not a counterexample to it.
                # A write path, not any eFuse call. The claim this checks is that no one-way storage is used, and
                # a read of the HMAC key burns nothing - the bits are burned at provisioning, which is a separate
                # act and stays unbuilt. Matching every esp_efuse_* call made a legitimate read look like the
                # claim breaking, which would have taught the next reader to widen the regex rather than read it.
                if re.search(r"\besp_efuse_(write_key|write_keys|set_key_purpose|set_read_protect|set_write_protect)"
                             r"\s*\(", line):
                    efuse.append("%s:%d" % (os.path.relpath(p, ROOT), i))
    checked += 1
    if efuse:
        failures.append("an eFuse write path now exists (%s) - the note's limit is no longer the tree's limit, so Q212 closed "
                        "must be measured again before this can pass" % ", ".join(efuse[:4]))

    for f in failures:
        print("  FAIL " + f)
    print("check_rollback_boundary: %d claims checked, %d failed" % (checked, len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
