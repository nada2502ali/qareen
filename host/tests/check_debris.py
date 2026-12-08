#!/usr/bin/env python3
"""No patch debris is tracked (Q505): no *.orig, *.rej, *.bak and no *~ anywhere in the tree.

A backup file left behind by a patch or an editor looks exactly like a source file: the same name plus a
suffix, the same content, one hunk different. Nothing builds it and nothing compares it to the file it backs
up, so it sits in every archive as a second copy of something the tree already has, and the next person who
greps for a behaviour gets two answers with nothing to say which one ships. d1d3758 committed two of them with
one `git add -A`: a 3,232-byte components/qareen/CMakeLists.txt.orig and a 91,004-byte
host/render/main_render.c.orig.

The list comes from git when the tree has a git directory, so a file that is on disk and ignored - an editor's
swap file, a build artefact - is not a failure. An archive has no .git, so it walks the tree instead and says
which of the two it did. Either way a scan that examined no file is a failure and not a pass: 0 of 0 is what a
wrong root looks like, and this check exists because the debris arrived through a command that assumed the
tree was clean.
"""
import fnmatch
import os
import subprocess
import sys
from pathlib import Path

ROOT = Path(os.environ.get("QAREEN_ROOT") or Path(__file__).resolve().parents[2]).resolve()
PATTERNS = ("*.orig", "*.rej", "*.bak", "*~")
SKIP = {".git", "obj", "build", "node_modules", "vendor", "__pycache__"}


def tracked():
    """(files, how): every file the tree carries, from git when there is a git tree, else a walk."""
    if (ROOT / ".git").exists():
        try:
            r = subprocess.run(["git", "-C", str(ROOT), "ls-files", "-z"], capture_output=True, text=True)
            if r.returncode == 0:
                return [p for p in r.stdout.split("\0") if p], "git ls-files"
            print("check_debris: git ls-files exited %d in %s, so the tree was walked instead"
                  % (r.returncode, ROOT))
        except OSError as e:
            print("check_debris: git could not be run (%s), so the tree was walked instead" % e)
    files = []
    for dirpath, dirnames, names in os.walk(ROOT):
        dirnames[:] = [d for d in dirnames if d not in SKIP]
        for n in names:
            files.append(os.path.relpath(os.path.join(dirpath, n), ROOT))
    return files, "a walk of the tree (no .git here)"


def main():
    files, how = tracked()
    if not files:
        print("check_debris: %s found no file at all under %s - a scan of nothing is not a pass" % (how, ROOT))
        return 1
    hits = sorted(f for f in files if any(fnmatch.fnmatch(os.path.basename(f), p) for p in PATTERNS))
    for h in hits:
        print("  tracked patch debris: %s" % h)
    print("check_debris: %d file(s) from %s, %d patch backup(s) tracked" % (len(files), how, len(hits)))
    return 1 if hits else 0


if __name__ == "__main__":
    sys.exit(main())
