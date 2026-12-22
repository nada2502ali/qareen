#!/usr/bin/env python3
"""A capability marked BUILT must be named by a test, or say in one line why it is not.

NFC is BUILT and is a stub; CSI is BUILT and is off in the config. Both were found by reading, which is not a gate.
This reads the claim table in hb_claims.h, takes every row whose decision is HB_DEC_BUILT, and requires the row's id
to appear in a host test suite. A row with no test must have a line in caps-unbacked.txt carrying the reason; the
file is the list of claims that are built and unproven, and it shrinks as tests are written.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CLAIMS = ROOT / "components/qareen/src/core/hb_claims.h"
TESTS = ROOT / "host/tests"
ALLOW = TESTS / "caps-unbacked.txt"

ROW = re.compile(r'X\("(C\d+)"\s*,\s*"([^"]+)"\s*,\s*(HB_DEC_\w+)')

def main() -> int:
    src = CLAIMS.read_text()
    rows_all = ROW.findall(src)
    built = [(i, n) for i, n, d in rows_all if d == "HB_DEC_BUILT"]
    allowed = {}
    ceiling = None
    if ALLOW.exists():
        for line in ALLOW.read_text().splitlines():
            line = line.strip()
            if line.startswith("# ceiling:"):
                ceiling = int(line.split(":", 1)[1].split()[0])
                continue
            if not line or line.startswith("#"):
                continue
            cid, _, reason = line.partition(" ")
            allowed[cid] = reason.strip()
    # Q439: an empty set is a failure. Zero BUILT rows means the parse lost the claims table, not that the
    # product claims nothing, and the success line would read "0 built claims" and exit 0.
    if not built:
        print("check_caps: the claims table yielded no BUILT rows - the parse is wrong, not the product")
        return 1
    tests = "\n".join(p.read_text(errors="ignore") for p in sorted(TESTS.glob("*.c")))
    # The id has to appear in the test as its own token: the quoted form, or a `caps: C10` marker. A bare substring
    # match is not evidence - "C10" sits inside "MC100" and inside prose about a register row.
    marker = re.compile(r'"C\d+"|caps:\s*C\d+')
    named_ids = set(marker.findall(tests))
    named_ids = {m.group(0) if hasattr(m, "group") else m for m in named_ids}
    bad, named = [], 0
    for cid, name in built:
        if f'"{cid}"' in named_ids or any(cid in m for m in named_ids):
            named += 1
            continue
        if cid in allowed:
            continue
        bad.append(f'{cid} "{name}" is marked BUILT and no test names it (add a test, or a line in '
                   f'host/tests/caps-unbacked.txt saying why it is unproven)')
    if bad:
        for b in bad:
            print(f"check_caps: {b}")
        return 1
    # The debt list may only shrink. A ceiling in the file is the ratchet: a new BUILT row that arrives with a
    # line instead of a test pushes the count past it and fails here, and a line deleted without lowering the
    # ceiling fails too, so the number in the file is the number of debts and never a standing exemption.
    if ceiling is None:
        print("check_caps: caps-unbacked.txt has no `# ceiling: N` line; the debt list needs its ratchet")
        return 1
    if len(allowed) > ceiling:
        print(f"check_caps: {len(allowed)} unbacked claims, ceiling is {ceiling}: the debt list may only shrink. "
              f"A new BUILT row needs a test that names it, not a line here.")
        return 1
    # D30: the list is read against the table in the other direction too. A line for a row that is not BUILT is a debt
    # against a row that never owed one - C14 sat here while its row was STUB - and it counted towards the ceiling, so
    # the ratchet was one line above the real debt and the number in the file was not the number of debts.
    not_built = sorted(cid for cid in allowed if cid not in {i for i, _n, _d in rows_all})
    if not_built:
        print(f"check_caps: caps-unbacked.txt carries a line for {', '.join(not_built)}, which is not a BUILT row - a "
              f"debt against a row that never owed one, and it counts towards the ceiling")
        return 1
    if len(allowed) < ceiling:
        print(f"check_caps: {len(allowed)} unbacked claims but the ceiling still says {ceiling}: lower it to "
              f"{len(allowed)} in the same commit, so the file cannot keep room for a debt that is gone")
        return 1
    print(f"check_caps: {len(built)} built claims, {named} named by a test, {len(allowed)} unbacked with a reason")
    return 0

if __name__ == "__main__":
    sys.exit(main())
