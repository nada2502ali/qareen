#!/usr/bin/env python3
"""Every Q-number cited in this tree has a ledger row, and the register page is generated.

The question this answers is the one that found the two ledgers: a number can be cited in a
source comment or a docs line and have no row anywhere, so a reader who looks it up finds
nothing while the code says the finding is tracked. That is worse than no citation, because
it reads as tracking.

Three things are checked, and each one has a failing direction:

1. A Q-number cited anywhere in the tree that has no row in the ledger and is not in
   docs/AUDIT/untracked-baseline.txt fails, naming the file and line. The baseline holds the
   numbers cited before the ledger covered them; they are not backfilled, and every new
   citation needs a row in the same commit that adds it.
2. A baseline number that now HAS a row fails, so the baseline only shrinks. A grandfather
   list that nobody prunes becomes the new place where numbers go to be forgotten.
3. docs/REGISTER.md must equal what docs/AUDIT/gen_register.py produces, so a hand edit is a
   defect rather than a second source of truth.

A tree with no citations at all fails too: 0 of 0 is not a pass.
"""
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
AUDIT = ROOT / "docs/AUDIT"
PAGE = ROOT / "docs/REGISTER.md"
SKIP_DIRS = {".git", "build", "obj", "node_modules", "vendor", "AUDIT"}
SKIP_FILES = {PAGE}
Q = re.compile(r"\bQ(\d{1,3})\b")


def ledger():
    open_ids, closed_ids = set(), set()
    for l in (AUDIT / "register-open.txt").read_text(encoding="utf-8").splitlines():
        m = re.match(r"^Q(\d+) \|", l)
        if m:
            open_ids.add(int(m.group(1)))
    for l in (AUDIT / "closes.tsv").read_text(encoding="utf-8").splitlines():
        if l and not l.startswith("#") and l.split("\t")[0].isdigit():
            closed_ids.add(int(l.split("\t")[0]))
    base = {int(x) for x in (AUDIT / "untracked-baseline.txt").read_text(encoding="utf-8").split()
            if x.isdigit()}
    folded = set()
    fp = AUDIT / "folds.tsv"
    if fp.exists():
        for l in fp.read_text(encoding="utf-8").splitlines():
            if l and not l.startswith("#") and l.split("\t")[0].isdigit():
                folded.add(int(l.split("\t")[0]))
    return open_ids, closed_ids, base, folded


def citations():
    out = []
    for p in ROOT.rglob("*"):
        if not p.is_file() or p.suffix not in {".c", ".h", ".py", ".md", ".json", ".txt", ".sh"}:
            continue
        if p in SKIP_FILES or SKIP_DIRS & set(p.relative_to(ROOT).parts):
            continue
        try:
            text = p.read_text(encoding="utf-8", errors="ignore")
        except OSError:
            continue
        for i, line in enumerate(text.splitlines(), 1):
            for m in Q.finditer(line):
                out.append((int(m.group(1)), p.relative_to(ROOT), i))
    return out


def main():
    open_ids, closed_ids, base, folded = ledger()
    cites = citations()
    if not cites:
        sys.exit("check_register: no Q-number is cited anywhere in the tree - the scan or the "
                 "tree changed, and 0 of 0 is not a pass")
    known = open_ids | closed_ids | folded | base
    new = sorted({(n, f, l) for n, f, l in cites if n not in known})
    stale = sorted(base & (open_ids | closed_ids | folded))
    bad = 0
    for n, f, l in new[:10]:
        print("check_register: Q%d is cited at %s:%d and has no ledger row" % (n, f, l))
    if new:
        bad = 1
        print("check_register: %d citation(s) of numbers with no row; add a row in the same commit "
              "that adds the citation" % len(new))
    verdict_ids = set()
    for l in (AUDIT / "verdicts.txt").read_text(encoding="utf-8").splitlines():
        m = re.match(r"^Q(\d+) \|", l)
        if m:
            verdict_ids.add(int(m.group(1)))
    if verdict_ids != open_ids:
        bad = 1
        print("check_register: the verdict file and the open register do not cover the same rows - "
              "verdict only: %s; open only: %s"
              % (", ".join("Q%d" % n for n in sorted(verdict_ids - open_ids)[:8]) or "none",
                 ", ".join("Q%d" % n for n in sorted(open_ids - verdict_ids)[:8]) or "none"))
    contradictory = sorted(folded & (open_ids | closed_ids))
    if contradictory:
        bad = 1
        print("check_register: %s are folded into another row and also carry a row of their own; "
              "a fold and a row are two answers to one question"
              % ", ".join("Q%d" % n for n in contradictory))
    if stale:
        bad = 1
        print("check_register: %s now have ledger rows and must leave untracked-baseline.txt"
              % ", ".join("Q%d" % n for n in stale))
    before_open = (AUDIT / "register-open.txt").read_text(encoding="utf-8")
    before = (AUDIT / "verdicts.txt").read_text(encoding="utf-8")
    gv = subprocess.run([sys.executable, str(AUDIT / "gen_verdicts.py")], capture_output=True, text=True)
    if gv.returncode != 0:
        print("check_register: gen_verdicts.py failed: %s" % (gv.stderr or gv.stdout).strip())
        return 1
    after = (AUDIT / "verdicts.txt").read_text(encoding="utf-8")
    # Q451: the header names the tree it was counted at, and that tree is the commit the file was written in, so at
    # any later HEAD - and in a tree extracted from an archive, where gen_verdicts prints "unknown" - the stamp
    # differs while every count agrees. The stamp is a pointer, not a count, so it is normalised before the compare
    # and the committed line is put back afterwards: a gate that goes red on its own commit stamp teaches the next
    # reader to regenerate the file and commit the churn. A count that disagrees still fails, which is the point.
    def stamp_free(text):
        return re.sub(r"at tree \S+", "at tree <commit>", text)
    if stamp_free(before) != stamp_free(after):
        bad = 1
        print("check_register: the verdicts header disagreed with its rows and was regenerated; "
              "a hand-typed tally in a checkable file is a count nothing can fail on")
    else:
        (AUDIT / "verdicts.txt").write_text(before, encoding="utf-8")
    gen = subprocess.run([sys.executable, str(AUDIT / "gen_register.py")], capture_output=True, text=True)
    if gen.returncode != 0:
        print("check_register: gen_register.py failed: %s" % (gen.stderr or gen.stdout).strip())
        return 1
    # The same rule as the verdicts header: the line names the tree it was counted at, which is the commit the
    # file was written in, so at any later HEAD the stamp moves while the count agrees. Normalise the pointer,
    # restore the committed line when only it moved, and fail on a count that disagrees.
    after_open = (AUDIT / "register-open.txt").read_text(encoding="utf-8")
    def open_header(text):
        line = next((l for l in text.splitlines() if l.startswith("measured at ")), "")
        return re.sub(r"at \S+:", "at <commit>:", line)
    if open_header(before_open) != open_header(after_open):
        bad = 1
        print("check_register: the open register's own header disagreed with its rows and was rewritten; "
              "a hand-typed count in the ledger is a count nothing can fail on")
    else:
        (AUDIT / "register-open.txt").write_text(before_open, encoding="utf-8")
    if "is current" not in gen.stdout:
        bad = 1
        print("check_register: docs/REGISTER.md did not match the ledger and was regenerated; "
              "a hand edit to a generated page is a defect")
    print("check_register: %d distinct numbers cited, %d open, %d closed, %d folded, %d untracked"
          % (len({n for n, _, _ in cites}), len(open_ids), len(closed_ids), len(folded), len(base)))
    return bad


if __name__ == "__main__":
    sys.exit(main())
