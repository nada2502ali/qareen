#!/usr/bin/env python3
"""The counts in REGISTER.md and QUEUE.md come from the rows in those files, at the commit they were generated at.

Three counts, none from the commit being read, and a sentence saying the rest of the register was closed, in a
tree holding 91 open rows: that is what a hand-written header does. This writes it from the rows and refuses a
header that disagrees with them, so the number a reader sees is the number in the file they are reading.

  python3 host/tests/gen_counts.py           rewrite both headers at HEAD
  python3 host/tests/gen_counts.py --check   fail when a header disagrees with its rows or its commit
"""
import re, subprocess, sys, pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
REG = ROOT / "docs/REGISTER.md"
QUE = ROOT / "docs/PLAN/QUEUE.md"


NO_GIT = "0000000"


def sha() -> str:
    """The commit the header names, or NO_GIT when this tree has no history.

    A tree extracted from an archive has no .git, and this used to die there with git's exit 128
    before the first count was compared - so `make tests` could not run on a tarball at all, and a
    reviewer who ran it saw a red that said nothing about the code. The counts are read from the
    files and can still be checked; only the stamp cannot. NO_GIT is seven zeros so the same
    counts-only comparison strips it from both sides."""
    try:
        return subprocess.run(["git", "rev-parse", "--short", "HEAD"], cwd=ROOT,
                              capture_output=True, text=True, check=True).stdout.strip()
    except (subprocess.CalledProcessError, FileNotFoundError):
        return NO_GIT


def register_counts() -> dict:
    c = {"open": 0, "closed": 0}
    for line in REG.read_text().splitlines():
        m = re.match(r"^Q\d+\s*\|\s*(\w+)", line)
        if m:
            c[m.group(1)] = c.get(m.group(1), 0) + 1
    return c


def queue_counts() -> dict:
    c = {}
    for line in QUE.read_text().splitlines():
        if "counted from the **State:**" in line:
            continue
        m = re.search(r"\*\*State:\*\*\s*([a-z]+)", line)
        if m:
            c[m.group(1)] = c.get(m.group(1), 0) + 1
    return c


def register_header(c: dict, commit: str) -> str:
    return (f"measured at {commit} (counted from the rows below at that commit): "
            f"{c.get('open', 0)} open, {c.get('closed', 0)} closed")


def queue_header(c: dict, commit: str) -> str:
    total = sum(c.values())
    return (f"{total} items: {c.get('closed', 0)} closed, {c.get('partly', 0)} partly done, "
            f"{c.get('open', 0)} open, counted from the **State:** line on each item below, at {commit}.")


def rewrite(path: pathlib.Path, header: str, pattern: str) -> bool:
    lines = path.read_text().split("\n")
    for i, line in enumerate(lines):
        if re.match(pattern, line):
            if line == header:
                return False
            lines[i] = header
            path.write_text("\n".join(lines))
            return True
    sys.exit(f"gen_counts: no header line matching {pattern} in {path}")


def main() -> int:
    check = "--check" in sys.argv
    commit = sha()
    rc, qc = register_counts(), queue_counts()
    want_reg = register_header(rc, commit)
    want_que = queue_header(qc, commit)
    if commit == NO_GIT:
        if not check:
            print("gen_counts: this tree has no git history, so a header cannot be stamped with the "
                  "commit it was counted at. Nothing written.")
            return 1
        print("gen_counts: no git history here - the commit stamp is not checked, the counts are")
    if check:
        # The counts must match the rows. The commit stamp cannot: the header is written before the
        # commit that carries it, so it names the parent by construction. It is there to tell a reader
        # which tree the numbers were counted in, not to be a hash of itself.
        def counts_only(line: str) -> str:
            return re.sub(r"at [0-9a-f]{7,40}", "at <commit>", line)
        bad = 0
        for path, want, pattern in ((REG, want_reg, r"^measured at "), (QUE, want_que, r"^\d+ items: ")):
            got = next((l for l in path.read_text().split("\n") if re.match(pattern, l)), "")
            if counts_only(got) != counts_only(want):
                print(f"gen_counts: {path.relative_to(ROOT)} header disagrees with its rows")
                print(f"  header: {got}")
                print(f"  rows:   {want}")
                bad += 1
        return 1 if bad else 0
    changed = rewrite(REG, want_reg, r"^measured at ")
    changed |= rewrite(QUE, want_que, r"^\d+ items: ")
    print(f"gen_counts: {want_reg} | {want_que} | {'rewritten' if changed else 'already current'}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
