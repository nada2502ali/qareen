#!/usr/bin/env python3
"""Item 45: a band may not be taller than the ink it draws, measured against the page's own rows.

Row 11v closed a header that reserved two rows for a line and drew one in them: on the 170x320 panel the axes row was
34 px holding 15 px of ink, and nothing failed - it was found by looking at the frame. The record already carries both
numbers for every text entry: the box (`y1`..`y2`) and the height its own content needs once wrapped (`sh`).

What the frames say about the threshold, measured at 5e4b75e6571d over 315 records and 5,221 entries: box minus ink is
-1 for 5,084 of them and 0 for 4. Green looks like a box one pixel shorter than the ink. The rest sit in two clusters
with nothing between them, and they are different things:

    +15  t-embed, wifi: 'NOTHING SEEN' box 96..127 (31 px) for 16 px of ink, where every other entry on the page is
         14-18 px. One row twice the height of its siblings: a band.
    +5   cardputer, home: 'WHAT IT NEEDS' box 98..119 (21 px) for 16 px of ink, and 'WHY' on the same page is also
         21 px for 16 px. The same padding on every instance of the same kind: not a band.

So the rule is a property of the page, not of a pixel count: an entry is red when its box is taller than its ink by more
than the padding a page uses, which is only decidable against that page's own rows. Two guards, both required:

  population   a page with fewer than MIN_POPULATION text entries has no median worth the name. Such a page is NOT RUN
               for this rule, counted and named in the output, never a pass and never a fail.
  naming       a red names the entry, its box and ink, the page's median box and how many rows that median is over, so
               the outlier is visible without re-deriving it.

Usage: check_bands.py [--selftest]. The frame directory is the one the run handed the check (framedir.handed), one
directory per board or flat.
"""
import glob
import json
import os
import statistics
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tests"))

# The padding a page may use: every green entry in the measurement was -1 or 0, and the padding cluster was +5. An entry
# is only a candidate above that, and only an outlier when it also clears the page's own median by OUTLIER px.
PADDING = 5
OUTLIER = 8
MIN_POPULATION = 8


def entries(rec):
    out = []
    for t in rec.get("texts", []):
        try:
            y1, y2, sh = int(t.get("y1", 0)), int(t.get("y2", 0)), int(t.get("sh", 0))
        except (TypeError, ValueError):
            continue
        if y2 <= y1 or sh <= 0:
            continue
        out.append({"t": (t.get("t") or "")[:32], "box": y2 - y1, "ink": sh})
    return out


def judge(rows):
    """(bad, not_run). A page with no population is NOT RUN for this rule, said out loud."""
    if len(rows) < MIN_POPULATION:
        return [], "population %d < %d, no median" % (len(rows), MIN_POPULATION)
    med = statistics.median(r["box"] for r in rows)
    bad = []
    for r in rows:
        if r["box"] - r["ink"] > PADDING and r["box"] > med + OUTLIER:
            bad.append("%r: box %d px for %d px of ink, %d px above this page's median box of %.0f over %d row(s)"
                       % (r["t"], r["box"], r["ink"], r["box"] - med, med, len(rows)))
    return bad, None


def frames(root):
    """(page label, record) for every layout record under a run directory, one per board or flat."""
    out = []
    for p in sorted(glob.glob(os.path.join(root, "**", "*.layout"), recursive=True)):
        try:
            d = json.load(open(p, encoding="utf-8"))
        except (OSError, ValueError):
            continue
        label = "%s %s" % (d.get("board", "?"), os.path.basename(p))
        out.append((label, d))
    return out


def selftest():
    """The two records the measurement found, as fixtures: the band must fire, the padding must not."""
    band = {"texts": [{"t": "Wi-Fi", "y1": 41, "y2": 58, "sh": 18}, {"t": "UNPROVEN", "y1": 72, "y2": 87, "sh": 16},
                      {"t": "NOTHING SEEN", "y1": 96, "y2": 127, "sh": 16}, {"t": "RX ONLY", "y1": 145, "y2": 159, "sh": 15},
                      {"t": "OPTIONS  1/11  +5", "y1": 168, "y2": 182, "sh": 15},
                      {"t": "nothing sent", "y1": 292, "y2": 306, "sh": 15},
                      {"t": "NO SCOPE", "y1": 3, "y2": 9, "sh": 7}, {"t": "SIMULATED", "y1": 3, "y2": 9, "sh": 7}]}
    pad = {"texts": [{"t": "ASSET RECON", "y1": 42, "y2": 59, "sh": 18}, {"t": "UNPROVEN", "y1": 42, "y2": 59, "sh": 18},
                     {"t": "nothing observed", "y1": 64, "y2": 95, "sh": 32},
                     {"t": "WHAT IT NEEDS", "y1": 98, "y2": 119, "sh": 16},
                     {"t": "a confirmed scope whose token", "y1": 122, "y2": 185, "sh": 64},
                     {"t": "WHY", "y1": 188, "y2": 209, "sh": 16},
                     {"t": "It checks its scope token", "y1": 212, "y2": 275, "sh": 64},
                     {"t": "SIMULATED", "y1": 3, "y2": 9, "sh": 7}]}
    small = {"texts": [{"t": "A", "y1": 0, "y2": 40, "sh": 10}, {"t": "B", "y1": 40, "y2": 50, "sh": 10}]}
    bad_band, _ = judge(entries(band))
    bad_pad, _ = judge(entries(pad))
    _, small_nr = judge(entries(small))
    fails = []
    if len(bad_band) != 1:
        fails.append("the 31 px row among 15 px siblings was not reported once (got %d)" % len(bad_band))
    if bad_pad:
        fails.append("the 21 px headings were reported as bands (%d)" % len(bad_pad))
    if not small_nr:
        fails.append("a two-entry page was judged instead of NOT RUN")
    if fails:
        for f in fails:
            print("check_bands selftest: FAIL - " + f)
        return 1
    print("check_bands selftest: 3 cases - the band reported, the padding not, the short page NOT RUN")
    return 0


def main():
    if "--selftest" in sys.argv[1:]:
        return selftest()
    import framedir
    root = framedir.handed("HB_OUT_DIR")
    recs = frames(root)
    if not recs:
        print("check_bands: %s holds no layout record - nothing was rendered for this run" % root)
        return 2
    bad, not_run, judged = [], [], 0
    for label, d in recs:
        b, nr = judge(entries(d))
        if nr:
            not_run.append("%s: %s" % (label, nr))
            continue
        judged += 1
        for line in b:
            bad.append("%s: %s" % (label, line))
    print("check_bands: %d record(s), %d judged against their own page, %d NOT RUN for too few rows"
          % (len(recs), judged, len(not_run)))
    for n in not_run:
        print("  NOT RUN " + n)
    if bad:
        for b in bad:
            print("  " + b)
        print("check_bands: %d band(s) taller than the ink they draw and than their page's rows" % len(bad))
        return 1
    print("check_bands: no band is taller than its page's rows")
    return 0


if __name__ == "__main__":
    sys.exit(main())
