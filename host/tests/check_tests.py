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
# Q203: "15 suites run, 2 excluded with a reason" read as fifteen of seventeen, and there is no
# seventeenth. The two files are not suites and are named for what they are, so the number
# cannot be mistaken for coverage.
# Q442: the one gate that cannot pass on an empty list. Its whole job is to prove every suite file is
# accounted for, so with no suites it would print "0 of 0 accounted for" and exit 0 - the exact case it
# exists to catch, now that the runner is inside make tests.
if not run:
    print("check_tests: no suites found - the runner was given an empty list, which is the case this "
          "gate exists to catch")
    sys.exit(1)
print(f"check_tests: {len(run)} suites to run, {len(run)} of {len(run)} accounted for")
parked = {r["file"]: r for r in runlist.red_exclusions()}
for n, why in sorted(exc.items()):
    if n in parked:
        print(f"  parked red: {n} - proves {parked[n]['row']} {parked[n]['label']}; {why}")
    else:
        print(f"  not a suite: {n} - {why}")
