#!/usr/bin/env python3
"""Print the suites `make tests` should run: every test_*.c that is not excluded.

One owner for the list. check_tests.py uses the same function, so the runner and
the gate cannot disagree about what a suite is.
"""
import pathlib, sys

HERE = pathlib.Path(__file__).resolve().parent
EXCL = HERE / "excluded.txt"

def excluded():
    rows = {}
    if EXCL.exists():
        for line in EXCL.read_text().splitlines():
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            name, sep, why = line.partition("  ")
            # A bare name is a suite that silently does not run.
            if not sep or not why.strip():
                raise SystemExit(
                    "excluded.txt: %r has no reason. Every exclusion must say why it "
                    "does not run; a bare name is a suite that silently never runs, and "
                    "the summary would still count it as excluded with a reason (Q107)."
                    % line)
            rows[name.strip()] = why.strip()
    return rows

def suites():
    exc = excluded()
    return sorted(p.name for p in HERE.glob("test_*.c") if p.name not in exc)

if __name__ == "__main__":
    if sys.argv[1:] == ["--files"]:
        for name in suites():
            print(HERE / name)
    else:
        print(len(suites()))
