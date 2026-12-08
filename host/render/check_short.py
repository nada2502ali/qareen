#!/usr/bin/env python3
"""Q284: the body's shortfall is in the frame record, and a page that is short says so on the glass.

Usage: check_short.py <board> <dir>

The number was computed in hb_app_body_for and read by nothing: a page could hold fewer rows than the record's
three and no one - not the glass, not the record, not the harness - could tell. It has two readers now, and
this holds them together:

 - every frame carries "short", because a field a checker may skip is a field that lies for free;
 - a frame whose shortfall is not zero has a note that names it, so the page is saying what it lost.

A missing field fails. A shortfall with a note that does not name it fails. Zero shortfall is the pass, and the
summary says how many frames were zero and what the largest shortfall was.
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
        if v:
            short += 1
            worst = max(worst, v)
            if "BODY" not in (d0.get("note") or ""):
                bad.append("%s: %d px short and the note does not say so (%r)" % (os.path.basename(p), v, d0.get("note")))
    if bad:
        for b in bad[:8]:
            print("  " + b)
        print("check_short: %s: %d of %d frames fail" % (board, len(bad), len(files)))
        return 1
    print("check_short: %s: %d frames, %d short of three rows%s" %
          (board, len(files), short, (" (worst %d px)" % worst) if short else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
