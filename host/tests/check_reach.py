#!/usr/bin/env python3
"""A value that is built and never read is the defect this tree keeps producing.

Every symbol listed here was closed as a dead function or a dead accessor. The check fails if any of them stops
being called from outside its own file, which is how a row like Q397 comes back: the caveat still exists, still
compiles, and nothing draws it. Add a symbol here when a row closes by wiring it up.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SRC = ROOT / "components/qareen/src"

MUST_BE_CALLED = {
    "hb_rule_false_positives": "core/hb_detect.c",
    "hb_app_refusal": "core/hb_app.c",
    "hb_app_refuse": "core/hb_app.c",
    "hb_boot_fault": "core/hb_bootfault.c",
    "hb_boot_fault_headline_get": "core/hb_bootfault.c",
}

def main() -> int:
    # Q439: an empty set is a failure. This gate audits a hand-written list, and a list that lost its
    # entries would print "0 values ... have a caller" and exit 0.
    if not MUST_BE_CALLED:
        print("check_reach: the list of values to audit is empty - this gate would pass by finding nothing")
        return 1
    bad = []
    files = list(SRC.rglob("*.c"))
    for sym, owner in MUST_BE_CALLED.items():
        callers = []
        for p in files:
            rel = p.relative_to(SRC).as_posix()
            if rel == owner:
                continue
            if re.search(rf"\b{sym}\s*\(", p.read_text(errors="ignore")):
                callers.append(rel)
        if not callers:
            bad.append(f"{sym} ({owner}) has no caller outside its own file")
    if bad:
        for b in bad:
            print(f"check_reach: {b}")
        return 1
    print(f"check_reach: {len(MUST_BE_CALLED)} values that were once built and never read have a caller")
    return 0

if __name__ == "__main__":
    sys.exit(main())
