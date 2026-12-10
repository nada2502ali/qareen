#!/usr/bin/env python3
"""Write MANIFEST.txt: the six files a ledger drop consists of, with their sha256.

The drop is one artefact. A copy that takes five of the six, or takes six from two different
regenerations, arrives as a contradiction in the tree - a row open and closed at once, a page that
disagrees with its ledger - and the contradiction surfaces at the far end, as a red gate on someone
else's commit. The manifest makes the set checkable at the source: check_register.py recomputes these
hashes and fails on a missing file or a file that has moved since the manifest was written.
"""
import hashlib
import os
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
# Each name is a path relative to this directory, so `sha256sum -c MANIFEST.txt` verifies the seal where it
# sits with the standard tool. REGISTER.md lives one level up; a bare name for it read as a missing file.
FILES = ["register-open.txt", "../REGISTER.md", "verdicts.txt", "closes.tsv", "folds.tsv", "ids-all.txt"]


def tree():
    """The tree this drop was measured at: the commit when the tree has one, else QAREEN_MEASURED_AT, else unknown."""
    """The commit the drop was sealed in, or unknown in a tree with no .git.

    The provenance of a drop belongs beside its hashes, not inside one of the sealed files: a stamp inside a
    sealed file changes with every commit, so the seal only verifies on the commit it was sealed on, and the
    next commit turns the gate red over one line that says nothing about the content.
    """
    env = os.environ.get("QAREEN_MEASURED_AT", "").strip()
    if env:
        return env
    try:
        out = subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=HERE,
                             capture_output=True, text=True)
    except OSError:
        return "unknown"
    sha = out.stdout.strip()
    return sha if out.returncode == 0 and re.fullmatch(r"[0-9a-f]{7,40}", sha) else "unknown"


def main():
    out = ["# measured at %s" % tree()]
    for name in FILES:
        p = (HERE / name).resolve()
        if not p.exists():
            print("gen_manifest: %s is missing" % p)
            return 1
        h = hashlib.sha256(p.read_bytes()).hexdigest()
        out.append("%s  %s" % (h, name))
    man = HERE / "MANIFEST.txt"
    body = "\n".join(out[1:]) + "\n"
    if man.exists():
        # Idempotent when the six files have not moved. The stamp names the commit these hashes were sealed at, so
        # rewriting it on every run moved it to whatever HEAD happened to be - and check_register.py regenerates the
        # register as part of its own check, so every check left MANIFEST.txt modified and the control runner then
        # refused the tree as DIRTY (Q687). The hashes are what is verified; the stamp only says where they were
        # sealed, and it is only rewritten when they change.
        kept = [l for l in man.read_text(encoding="utf-8").splitlines() if not l.startswith("#")]
        if "\n".join(kept) + "\n" == body:
            print("gen_manifest: %d files hashed, unchanged since %s" % (len(FILES), out[0][2:]))
            return 0
    man.write_text("\n".join(out) + "\n", encoding="utf-8")
    print("gen_manifest: %d files hashed, sealed at the commit above" % len(FILES))
    return 0


if __name__ == "__main__":
    sys.exit(main())
