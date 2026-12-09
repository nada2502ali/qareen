#!/usr/bin/env python3
"""Q284 closed: the body's shortfall is in the frame record, and a page that is short says so on the glass.

Usage: check_short.py <board> <dir>

The number was computed in hb_app_body_for and read by nothing: a page could hold fewer rows than the record's
three and no one - not the glass, not the record, not the harness - could tell. It has two readers now, and
this holds them together:

 - every frame carries "short", because a field a checker may skip is a field that lies for free;
 - a frame whose shortfall is not zero has a note that names it, so the page is saying what it lost.

A missing field fails. A negative shortfall fails, because it is not a fact any layout can produce.

Item 8 changed the second rule: the shortfall no longer draws the note. A body that holds fewer rows than the
record's three scrolls (Q397), so the rows past it are reachable and nothing is lost, and the note said
"BODY 22PX" on sixteen cardputer frames for a design fact. The number stays in the record as the panel's own
capacity fact, and the note is left to the three losses a person cannot reach. So this check now holds the field
to the record and says what the numbers are; it no longer asks the glass to repeat them.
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
    files = sorted(glob.glob(os.path.join(d, "*.layout")))
    if not files:
        print("check_short: %s: no frames in %s" % (board, d))
        return 1
    bad = []
    short = 0
    worst = 0
    for p in files:
        with open(p) as f:
            d0 = json.load(f)
        if "short" not in d0:
            bad.append("%s: no short field" % os.path.basename(p))
            continue
        v = d0["short"]
        if v < 0:
            bad.append("%s: short is %d, which no layout can produce" % (os.path.basename(p), v))
            continue
        if v:
            short += 1
            worst = max(worst, v)
    if bad:
        for b in bad[:8]:
            print("  " + b)
        print("check_short: %s: %d of %d frames fail" % (board, len(bad), len(files)))
        return 1
    print("check_short: %s: %d frames, %d short of the record's three rows%s (a capacity fact, not a note)" %
          (board, len(files), short, (" (worst %d px)" % worst) if short else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
