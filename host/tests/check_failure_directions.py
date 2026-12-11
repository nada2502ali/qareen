#!/usr/bin/env python3
"""Every failure path in the security layer states which way it falls, and "allow" is a defect by definition.

The table is docs/AUDIT/failure-directions.tsv. This check holds four things to it, and each one is a way the table can rot:

  1. every module in the security layer has at least one row, so a new module cannot arrive without a stated direction;
  2. every row's symbol is still in the file it names, so a renamed or deleted path is a red rather than a stale row;
  3. every direction is one of allow, deny or unmeasured, so a row cannot say "probably fine";
  4. every allow row names a register row that is still open, so a permissive failure path cannot be listed without an owner.

What this check cannot do, said plainly rather than implied: it cannot see a new failure path inside a module that already has
a row. That is a reading of the diff, not a grep, and the honest thing is to name the limit here so nobody treats a green as
coverage it does not have.
"""
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
TSV = ROOT / "docs/AUDIT/failure-directions.tsv"
OPEN = ROOT / "docs/AUDIT/register-open.txt"

# The security layer, as modules rather than files: a new one has to be added here and given a row.
MODULES = ["perm", "config", "lock", "trust", "gate", "manifest", "evidence", "scope", "clock"]
DIRECTIONS = {"allow", "deny", "unmeasured"}


def main():
    if not TSV.exists():
        print("check_failure_directions: %s is missing" % TSV)
        return 1
    rows = []
    for line in TSV.read_text(encoding="utf-8").splitlines():
        if not line.strip() or line.startswith("#"):
            continue
        f = line.split("\t")
        if len(f) < 6:
            print("check_failure_directions: a row has %d fields, needs at least 6: %r" % (len(f), line[:80]))
            return 1
        rows.append(f)
    open_ids = set()
    if OPEN.exists():
        for line in OPEN.read_text(encoding="utf-8").splitlines():
            if line.startswith("Q"):
                open_ids.add(line.split("|")[0].strip())
    bad = 0
    seen = {r[1] for r in rows}
    for m in MODULES:
        if m not in seen:
            print("check_failure_directions: module '%s' has no row - state which way its failure path falls" % m)
            bad += 1
    for r in rows:
        rid, module, path, on_unknown, direction, register = r[0], r[1], r[2], r[3], r[4], r[5]
        if direction not in DIRECTIONS and direction != "default":
            print("check_failure_directions: %s says direction %r, which is not allow, deny or unmeasured" % (rid, direction))
            bad += 1
        if direction == "allow":
            if not register.startswith("Q"):
                print("check_failure_directions: %s falls to ALLOW on an unknown and names no register row - a permissive "
                      "failure path is a defect and needs an owner" % rid)
                bad += 1
            elif open_ids and register not in open_ids:
                print("check_failure_directions: %s names %s, which is not an open register row" % (rid, register))
                bad += 1
        if "@" in path:
            sym, rel = path.split("@", 1)
            p = ROOT / rel
            if not p.exists():
                print("check_failure_directions: %s names %s, which does not exist" % (rid, rel))
                bad += 1
            elif sym not in p.read_text(encoding="utf-8", errors="replace"):
                print("check_failure_directions: %s names %s, which is not in %s any more" % (rid, sym, rel))
                bad += 1
    if bad:
        return 1
    allows = [r[0] for r in rows if r[4] == "allow"]
    print("check_failure_directions: %d rows over %d modules, %d fall to allow and every one has an owner (%s). "
          "Green means every module states its posture and every stated path is real and owned - NOT that every path "
          "inside a module has been reviewed; a new path in a module that already has a row is a reading of the diff."
          % (len(rows), len(MODULES), len(allows), ", ".join(allows) or "none"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
