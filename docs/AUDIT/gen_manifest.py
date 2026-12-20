#!/usr/bin/env python3
"""Write MANIFEST.txt: the six files a ledger drop consists of, with their sha256.

The drop is one artefact. A copy that takes five of the six, or takes six from two different
regenerations, arrives as a contradiction in the tree - a row open and closed at once, a page that
disagrees with its ledger - and the contradiction surfaces at the far end, as a red gate on someone
else's commit. The manifest makes the set checkable at the source: check_register.py recomputes these
hashes and fails on a missing file or a file that has moved since the manifest was written.
"""
import hashlib
import pathlib
import sys

HERE = pathlib.Path(__file__).resolve().parent
# Each name is a path relative to this directory, so `sha256sum -c MANIFEST.txt` verifies the seal where it
# sits with the standard tool. REGISTER.md lives one level up; a bare name for it read as a missing file.
FILES = ["register-open.txt", "../REGISTER.md", "verdicts.txt", "closes.tsv", "folds.tsv", "ids-all.txt"]


# What the seal can say about where it was measured, and the most it can say: the six hashes describe the tree this
# file is committed in. A commit sha here was the one claim in the seal a reader could not check - it names the tree
# the writer had, not the tree the reader holds, so a stamp carried through a rebase or a patch names a commit that is
# in no clone: MANIFEST.txt said "measured at 6fa93fa1" on 2026-12-20 and no repository holds that commit. The tree a
# reader holds is the one this file arrives in, and `sha256sum -c MANIFEST.txt` is the check that holds it.
HEADER = ["# these hashes describe the tree this file is committed in: verify with "
          "`sha256sum -c MANIFEST.txt` in this directory",
          # The rows' anchors are commits, and a shallow fetch hides them: on 2026-12-20 a 382-commit shallow clone
          # read 71 of the 83 distinct anchors as missing, and the full history of 2,504 commits read one.
          "# A row's measured@ anchor is a commit in this repository, so a shallow or depth-limited fetch reads "
          "anchors as missing when they are not: on 2026-12-20 a 382-commit shallow clone read 71 of 83 missing, "
          "the full history of 2,504 commits read one."]


def main():
    out = list(HEADER)
    for name in FILES:
        p = (HERE / name).resolve()
        if not p.exists():
            print("gen_manifest: %s is missing" % p)
            return 1
        h = hashlib.sha256(p.read_bytes()).hexdigest()
        out.append("%s  %s" % (h, name))
    man = HERE / "MANIFEST.txt"
    text = "\n".join(out) + "\n"
    # Idempotent when nothing has moved: the whole file is compared, not only the hashes. Rewriting it on every run
    # left it modified after every check - check_register.py regenerates the register as part of its own check - and
    # the control runner then refused the tree as DIRTY (Q687). Nothing in this file changes with HEAD now, so a run
    # that changes nothing writes nothing.
    if man.exists() and man.read_text(encoding="utf-8") == text:
        print("gen_manifest: %d files hashed, unchanged" % len(FILES))
        return 0
    man.write_text(text, encoding="utf-8")
    print("gen_manifest: %d files hashed, sealed" % len(FILES))
    return 0


if __name__ == "__main__":
    sys.exit(main())
