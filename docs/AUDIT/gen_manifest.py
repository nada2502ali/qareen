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
FILES = ["register-open.txt", "REGISTER.md", "verdicts.txt", "closes.tsv", "folds.tsv", "ids-all.txt"]


def main():
    out = []
    for name in FILES:
        p = HERE.parent / name if name == "REGISTER.md" else HERE / name
        if not p.exists():
            print("gen_manifest: %s is missing" % p)
            return 1
        h = hashlib.sha256(p.read_bytes()).hexdigest()
        out.append("%s  %s" % (h, name))
    (HERE / "MANIFEST.txt").write_text("\n".join(out) + "\n", encoding="utf-8")
    print("gen_manifest: %d files hashed" % len(out))
    return 0


if __name__ == "__main__":
    sys.exit(main())
