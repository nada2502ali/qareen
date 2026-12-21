#!/usr/bin/env python3
"""Write the CLAIMS.md summary line from the claim rows.

The line read "30 claims: 0 proven, 21 unproven, 0 unverified, 9 refused" and was typed by hand. A tally beside the
rows it counts is a derived number: if it is typed, it is a guess that only looks right until a row changes, and a
reader comparing it with the register's open count has no way to tell which number moved. This counts the rows and
writes the line; check_register.py refuses a file whose line it had to correct.
"""
import os
import re
import sys
from pathlib import Path

AUDIT = Path(__file__).resolve().parent
DOC = AUDIT.parent / "CLAIMS.md"
ROW = re.compile(r"^\|\s*C\d+\s*\|")
WORDS = [("PROVEN", "proven"), ("UNPROVEN", "unproven"), ("UNVERIFIED", "unverified"), ("REFUSED", "refused"),
         ("NOT PRESENT", "absent")]


def counts():
    tally = {w: 0 for _, w in WORDS}
    rows = 0
    for line in DOC.read_text(encoding="utf-8").splitlines():
        if not ROW.match(line):
            continue
        rows += 1
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        status = cells[2] if len(cells) > 2 else ""
        for word, name in WORDS:
            if status == word:
                tally[name] += 1
    return rows, tally


def main():
    rows, tally = counts()
    # The line the page carries is one total and four parts, and nothing made the parts add up to the total: one
    # status cell edited to a word this list does not hold left "30 claims: 0 proven, 21 unproven, 0 unverified, 9
    # refused" - four numbers whose sum is 30 by coincidence, on a page whose whole claim is that every number is
    # counted. A row whose status this script cannot name is a row it cannot count, so it refuses the file.
    unknown = []
    for line in DOC.read_text(encoding="utf-8").splitlines():
        if not ROW.match(line):
            continue
        cells = [c.strip() for c in line.strip().strip("|").split("|")]
        status = cells[2] if len(cells) > 2 else ""
        if status not in {w for w, _ in WORDS}:
            unknown.append(status or "(empty)")
    if unknown:
        sys.exit("gen_claims: %d row(s) carry a status this script cannot count (%s) - the four counts below would "
                 "then not add up to the row total" % (len(unknown), ", ".join(sorted(set(unknown)))))
    if sum(tally.values()) != rows:
        sys.exit("gen_claims: the four statuses count %d and the rows count %d - a summary line whose parts do not "
                 "add up to its total is a hand-typed tally" % (sum(tally.values()), rows))
    line = ("%d claims: %d proven, %d unproven, %d unverified, %d refused, %d absent."
            % (rows, tally["proven"], tally["unproven"], tally["unverified"], tally["refused"],
               tally["absent"]))
    text = DOC.read_text(encoding="utf-8")
    lines = text.splitlines()
    idx = None
    for i in range(len(lines) - 1, -1, -1):
        if re.match(r"^\d+ claims: ", lines[i]):
            idx = i
            break
    if idx is None:
        print("gen_claims: no summary line to write", file=sys.stderr)
        return 1
    if lines[idx] == line:
        d = os.environ.get("QAREEN_AUDIT_OUT")
        if d:
            (Path(d) / "CLAIMS.md").write_text("\n".join(lines) + ("\n" if text.endswith("\n") else ""),
                                               encoding="utf-8")
        print("gen_claims: is current - %s" % line)
        return 0
    lines[idx] = line
    d = os.environ.get("QAREEN_AUDIT_OUT")
    dest = (Path(d) / "CLAIMS.md") if d else DOC
    dest.write_text("\n".join(lines) + ("\n" if text.endswith("\n") else ""), encoding="utf-8")
    print("gen_claims: wrote %s" % line)
    return 0


if __name__ == "__main__":
    sys.exit(main())
