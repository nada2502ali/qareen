#!/usr/bin/env python3
"""Fail when a host test source is neither run by `make tests` nor excluded.

A hand-written list of suites is the same defect as a hand-written list of sources:
it silently stops covering what it was written for. `make tests` loops over every
test_*.c, and this check accounts for the rest of the files in the directory.
"""
import pathlib, sys

HERE = pathlib.Path(__file__).resolve().parent
EXCL = HERE / "excluded.txt"

def excluded():
    # One implementation of "excluded with a reason", not a second copy of it: this
    # file used to carry the same three lines as runlist.py, both of them accepting a
    # bare name and both printing a count that claimed a reason (Q107).
    return runlist.excluded()

import runlist
run = set(runlist.suites())
allc = {p.name for p in HERE.glob("*.c")}
exc = excluded()
unaccounted = sorted(allc - run - set(exc))
if unaccounted:
    print("check_tests: these sources neither run in `make tests` nor are excluded:")
    for n in unaccounted:
        print(f"  {n}")
    sys.exit(1)
print(f"testsets: {len(run)} suites run, {len(exc)} excluded with a reason")
