#!/usr/bin/env python3
"""Symbols that must not come back, each with the reason it went.

Q349 closed: a function that could destroy the record this product exists to keep was removed, and a removal
that nothing guards is a removal until the next person needs the function in a hurry. This check is
the reintroduction guard, and it is a rule rather than a note because it can go red: put the symbol
back in a copy of the tree and it fails naming it.

A row that closes as removed closes against this check, with the same proof value any other close
carries. The list grows only when something is removed on purpose, and every entry says why.
"""

import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

# (pattern, where it must not appear, why it went)
REMOVED = [
    (r"\bhb_config_erase\b", "components host",
     "Q349 closed: it called nvs_erase_all() on the whole config namespace - the PIN, the grants, the case id, the AP "
     "secrets and the per-case rollback counts - with no caller, no confirmation on the glass and no record "
     "written before it erased"),
    (r"\bnvs_erase_all\b", "components/qareen/src/core/hb_config.c",
     "Q349 closed: the namespace-wide erase is the destructive half of the function that was removed; a factory reset "
     "gets built with a confirmation and a record when something needs it"),
    (r"\btest_config_wipe\b", "host",
     "Q349 closed: the suite tested the removed erase path and went with it"),
]

SKIP_DIRS = {".git", "obj", "build", "graphify-out", "__pycache__"}
# This file names every removed symbol, so it is the one file the scan must not read.
SELF = Path(__file__).resolve()
# No empty suffix: the built binaries under host/render carry the old symbol in their strings, and a
# symbol in a stale binary is not a symbol in the tree - the next build replaces it.
TEXT_SUFFIXES = {".c", ".h", ".py", ".sh", ".mk", ".txt", ".md", ".json", ".tsv"}


def files_under(path):
    if path.is_file():
        yield path
        return
    for p in sorted(path.rglob("*")):
        if not p.is_file() or p.suffix not in TEXT_SUFFIXES:
            continue
        if any(part in SKIP_DIRS for part in p.parts) or p.resolve() == SELF:
            continue
        yield p


def main():
    if not REMOVED:
        print("check_removed: the REMOVED list is empty - an empty set is not a pass (Q439)")
        return 1
    bad, scanned = 0, 0
    for pattern, scope, why in REMOVED:
        rx = re.compile(pattern)
        hits = []
        for base in scope.split():
            for p in files_under(ROOT / base):
                try:
                    text = p.read_text(encoding="utf-8", errors="ignore")
                except OSError:
                    continue
                if p.suffix in (".c", ".h"):
                    scanned += 1
                for n, line in enumerate(text.splitlines(), 1):
                    if rx.search(line):
                        hits.append((p.relative_to(ROOT), n, line.strip()[:120]))
        for path, n, line in hits:
            print("check_removed: %s:%d %s - this symbol must not return: %s" % (path, n, pattern, why))
            bad += 1
    if bad:
        print("check_removed: %d site(s) carry a symbol that was removed on purpose" % bad)
        return 1
    if scanned == 0:
        print("check_removed: no C source under %s - an empty set is not a pass (Q499)" % ROOT)
        return 1
    print("check_removed: %d removed symbol(s) still gone (%s)"
          % (len(REMOVED), ", ".join(sorted({p for p, _, _ in REMOVED}))))
    return 0


if __name__ == "__main__":
    sys.exit(main())
