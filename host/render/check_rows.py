#!/usr/bin/env python3
"""Item 8: the panel's capacity is in the record, and a body that drew no row says so.

Usage: check_rows.py <board> <dir>

The tree judged every page against three rows on every panel: `floor_px = 3 * rh` in
hb_app_body_for, with the shortfall as the only thing that said a 135 px panel holds two. The
record now carries both the capacity the body's own height divides into and the count the fit
reached, so the numbers a reader would otherwise re-derive by hand are on the frame.

The first version of this checker compared the two directly and called drawn > max a defect.
It fired on t-deck's app-logs, five rows into a nominal four, and that is not a defect: the fit
counts pixels of the rows it is actually given, and a page of short rows fits more of them than
the nominal row height divides into. A pixel count against a nominal count is not a comparison
of like with like, and a check built on it would have taught the next reader to widen the
capacity until the red went away.

So what is asserted here is what the record can honestly support: both numbers are present, a
panel with capacity drew at least one row (a body that drew none was cut), and a paragraph body
says it is one. The comparison against the design's three rows stays where it is - in `short`
and in the note the page draws - until the pages' grammar is the panel's own, because removing
the note before the grammar exists would say nothing was lost while a row still was.
"""
import glob
import json
import os
import sys


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    board, d = sys.argv[1], sys.argv[2]
    return main_dir(d, board)


def main_dir(d, board=""):
    files = sorted(glob.glob(os.path.join(d, "*.layout")))
    if not files:
        print("check_rows: %s: no frames in %s" % (board, d))
        return 1
    bad = []
    bodies = 0
    nob = 0
    for p in files:
        name = os.path.basename(p)
        with open(p) as f:
            d0 = json.load(f)
        rows = d0.get("rows")
        if not isinstance(rows, dict):
            bad.append("%s: no rows field" % name)
            continue
        if "max" not in rows or "drawn" not in rows or "total" not in rows or "paragraph" not in rows:
            bad.append("%s: rows field is incomplete (%s)" % (name, sorted(rows)))
            continue
        mx, dr, tot, par = rows["max"], rows["drawn"], rows["total"], rows["paragraph"]
        if tot >= 0 and dr > tot:
            bad.append("%s: drew %d rows of the %d it built" % (name, dr, tot))
            continue
        if mx < 0 or dr < 0:
            nob += 1          # no body in this frame: the launcher and the boot scenes draw none
            continue
        bodies += 1
        if par:
            if dr != 1:
                bad.append("%s: a paragraph body says it drew %d items" % (name, dr))
            continue
        if mx < 1:
            bad.append("%s: a row body on a panel whose capacity is %d" % (name, mx))
            continue
        if dr < 1:
            bad.append("%s: a row body with capacity %d drew no row" % (name, mx))
    for b in bad:
        print("check_rows: " + b)
    if bad:
        print("check_rows: %s: %d frame(s) have no usable row record" % (board, len(bad)))
        return 1
    print("check_rows: %s: %d frames, %d with a body, %d without (no row cut, every record present)"
          % (board, len(files), bodies, nob))
    return 0


def selftest():
    """The checker's own negatives, so a gate that runs it is not trusting it.

    Three records it must judge: one with no rows field, one whose body drew no row on a panel with
    capacity, and one that is fine. A checker with no negative is a checker that could be returning 0
    for any reason, which is the lesson Q357 left on the stub side and this is the same rule here.
    """
    import tempfile
    cases = [
        ("no-field", {"budget": {"status": 1}}, 1),
        ("drew-none", {"rows": {"max": 2, "drawn": 0, "total": 3, "paragraph": False}}, 1),
        ("good", {"rows": {"max": 2, "drawn": 2, "total": 2, "paragraph": False}}, 0),
        ("scrolls", {"rows": {"max": 2, "drawn": 2, "total": 5, "paragraph": False}}, 0),
        ("more-drawn-than-built", {"rows": {"max": 2, "drawn": 3, "total": 2, "paragraph": False}}, 1),
        ("paragraph", {"rows": {"max": 2, "drawn": 1, "total": 1, "paragraph": True}}, 0),
        ("no-body", {"rows": {"max": -1, "drawn": -1, "total": -1, "paragraph": False}}, 0),
    ]
    bad = 0
    for name, rec, want in cases:
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, name + ".layout"), "w") as f:
                json.dump(rec, f)
            got = main_dir(d)
        if got != want:
            print("check_rows selftest: %s expected %d, got %d" % (name, want, got))
            bad += 1
    if bad:
        print("check_rows selftest: %d of %d case(s) wrong" % (bad, len(cases)))
        return 1
    print("check_rows selftest: %d of %d cases judged as they must be" % (len(cases), len(cases)))
    return 0


if __name__ == "__main__":
    if len(sys.argv) == 2 and sys.argv[1] == "--selftest":
        sys.exit(selftest())
    sys.exit(main())
