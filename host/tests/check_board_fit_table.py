#!/usr/bin/env python3
"""The board table the image-fit gate reads and the doc it came from say the same thing.

The order of 2026-12-10: commit the 29-row board table as a doc beside the gate, keep every row's source and the
declared/inferred label, and let a machine-readable file carry the numbers the gate enforces - with the two checked
against each other, because a doc and a gate that drift apart are two numbers with one name.

The doc is QAREEN-BOARD-FIT-01.md, in Arabic, kept as it was written. This does not translate it and does not read
its prose: it reads the 29 rows of its table and the three figures of its A/B table, and requires the machine file to
agree row for row and figure for figure.

What it cannot check: whether a vendor table cited in a row is the one that board really ships. The doc says which
file it read; this compares the doc and the table, not the table and the world.

Usage:
  check_board_fit_table.py             the gate
  check_board_fit_table.py --selftest  proves it fails on a table that disagrees with the doc
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
DOC = ROOT / "docs" / "QAREEN-BOARD-FIT-01.md"
TABLE = pathlib.Path(__file__).resolve().parent / "board-fit-table.txt"


def doc_rows(text):
    out = []
    for line in text.splitlines():
        if not line.startswith("| `"):
            continue
        f = [c.strip() for c in line.strip().strip("|").split("|")]
        if len(f) < 7:
            continue
        out.append({"board": f[0].strip("`"), "flash": int(f[2].replace(",", "")),
                    "vendor_app": int(f[4].replace(",", "")),
                    "kind": "declared" if f[3].startswith("معلن") else "inferred",
                    "source": f[5].strip("`")})
    return out


def doc_ab(text):
    ab = {}
    for line in text.splitlines():
        m = re.match(r"\| (\d+) MB \| ([\d,]+) \|", line.strip())
        if m:
            ab[int(m.group(1))] = int(m.group(2).replace(",", ""))
    return ab


def table(text):
    rows, ab = [], {}
    for line in text.splitlines():
        line = line.strip()
        if line.startswith("# app "):
            for m in re.finditer(r"(\d+)MB=(\d+)", line):
                ab[int(m.group(1))] = int(m.group(2))
            continue
        if not line or line.startswith("#"):
            continue
        f = [c.strip() for c in line.split("|")]
        rows.append({"board": f[0], "flash": int(f[1]), "vendor_app": int(f[2]), "kind": f[3], "source": f[4]})
    return rows, ab


def compare(drows, dab, trows, tab):
    bad = []
    if not drows:
        bad.append("the doc's table parsed to no rows - nothing was compared")
    if len(drows) != len(trows):
        bad.append(f"the doc has {len(drows)} row(s) and the machine table has {len(trows)}")
    by = {r["board"]: r for r in trows}
    for r in drows:
        t = by.get(r["board"])
        if not t:
            bad.append(f"{r['board']}: in the doc, not in the machine table")
            continue
        for field, label in (("flash", "flash bytes"), ("vendor_app", "vendor app partition"),
                             ("kind", "declared/inferred"), ("source", "source table")):
            if r[field] != t[field]:
                bad.append(f"{r['board']}: the doc says {r[field]} for the {label}, the table says {t[field]}")
    for name in by:
        if name not in {r["board"] for r in drows}:
            bad.append(f"{name}: in the machine table, not in the doc")
    if dab != tab:
        bad.append(f"the A/B figures disagree: the doc says {dab}, the table says {tab}")
    if not dab:
        bad.append("the doc's A/B table parsed to no figures")
    return bad


def main():
    selftest = "--selftest" in sys.argv[1:]
    if not DOC.exists() or not TABLE.exists():
        print("check_board_fit_table: FAIL a source is missing - the doc at %s or the machine table at %s - and the "
              "gate's numbers have no source to be checked against (doc there: %s, table there: %s)"
              % (DOC, TABLE, DOC.exists(), TABLE.exists()))
        return 1
    text = DOC.read_text(encoding="utf-8")
    drows, dab = doc_rows(text), doc_ab(text)
    ttext = TABLE.read_text(encoding="utf-8")
    trows, tab = table(ttext)
    bad = compare(drows, dab, trows, tab)
    if selftest:
        # One row's flash changed, and one A/B figure changed: both must be seen.
        planted = ttext.replace(str(trows[0]["flash"]), str(trows[0]["flash"] + 1), 1)
        pbad = compare(drows, dab, *table(planted))
        if pbad:
            print("selftest: a row whose flash bytes disagree with the doc is refused")
        else:
            print("check_board_fit_table: FAIL selftest - a planted flash figure was not seen")
            bad.append("selftest row")
        planted2 = ttext.replace("# app 4MB=%d" % tab[4], "# app 4MB=%d" % (tab[4] + 1), 1)
        if compare(drows, dab, *table(planted2)):
            print("selftest: an A/B figure that disagrees with the doc is refused")
        else:
            print("check_board_fit_table: FAIL selftest - a planted A/B figure was not seen")
            bad.append("selftest ab")
    if bad:
        for b in bad:
            print(f"check_board_fit_table: FAIL {b}")
        return 1
    declared = sum(1 for r in drows if r["kind"] == "declared")
    print(f"check_board_fit_table: {len(drows)} row(s) in the doc and in the machine table, row for row: "
          f"{declared} declare a flash size and {len(drows) - declared} are inferred from the partition table they "
          f"ship; Qareen's A/B app partition is 4MB={dab[4]} 8MB={dab[8]} 16MB={dab[16]}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
