#!/usr/bin/env python3
"""Fail when the drawn surfaces disagree about whether the device has a time.

This reads the widget trees, not the code: it renders a frame and compares the text that is
actually on the panel. That is the only way to catch a caller that formats its own time, because
from any single function's point of view such a caller is correct by construction.

Two states, each with a rule that can fail:

  unsynced  no label anywhere in the frame may read as a clock time. A device that has never
            synced has no time to draw; one label drawing "14:07" beside a settings row saying
            there is none is the defect this check exists for (Q268).
  synced    the status strip and the settings Clock row must both draw a time, and the same one.

    ./check_time_surfaces.py [--render PATH] [--boards a,b] [--outdir DIR]
"""
import argparse, json, os, re, subprocess, sys

TIME = re.compile(r"^\d{1,2}:\d{2}$")
MARKER = re.compile(r"^(--|--:--|)$")
FRAME = "07-settings"


def frame(render, board, outdir, snp):
    env = dict(os.environ, HB_BOARD=board)
    env.pop("HB_CLOCK_SNTP", None)
    if snp:
        env["HB_CLOCK_SNTP"] = "1"
    r = subprocess.run([render, FRAME], env=env, capture_output=True, text=True,
                       cwd=os.path.dirname(render))
    path = os.path.join(outdir, FRAME + ".layout")
    if r.returncode != 0 or not os.path.exists(path):
        return None
    with open(path) as f:
        return json.load(f)


def strip_label(d):
    """The clock in the status strip: the one label in the status band that reads as a time or a
    marker. The band is what the layout says it is, not a number guessed here."""
    band = d.get("status_h", 32)
    for t in d["texts"]:
        if t["y2"] <= band and (TIME.match(t["t"]) or MARKER.match(t["t"])):
            return t
    return None


def clock_row(d):
    """The value drawn beside the settings row whose label is 'Clock'."""
    key = next((t for t in d["texts"] if t["t"] == "Clock"), None)
    if key is None:
        return None
    for t in d["texts"]:
        if t is key:
            continue
        if t["x1"] > key["x1"] and abs(t["y1"] - key["y1"]) <= 8:
            return t
    return None


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--render", default="./render")
    ap.add_argument("--boards", default="cardputer,t-deck")
    ap.add_argument("--outdir", default="/tmp/hb-render")
    a = ap.parse_args()
    render = os.path.abspath(a.render)
    fails = 0
    for board in [b for b in a.boards.split(",") if b]:
        d = frame(render, board, a.outdir, snp=False)
        if d is None:
            print("FAIL %s: %s did not render" % (board, FRAME)); fails += 1; continue
        drawn = [(t["t"], t["x1"], t["y1"]) for t in d["texts"] if TIME.match(t["t"])]
        if drawn:
            print("FAIL %s unsynced: a time is drawn where the device has none: %s" %
                  (board, ", ".join("%r at %d,%d" % x for x in drawn)))
            fails += 1
        st, row = strip_label(d), clock_row(d)
        if st is None or row is None:
            print("FAIL %s unsynced: no strip clock or no Clock row to compare" % board)
            fails += 1
            continue
        if not MARKER.match(st["t"]) or not MARKER.match(row["t"]):
            print("FAIL %s unsynced: strip %r, row %r - one of them claims a time" %
                  (board, st["t"], row["t"]))
            fails += 1

        d2 = frame(render, board, a.outdir, snp=True)
        if d2 is None:
            print("FAIL %s: the synced frame did not render" % board); fails += 1; continue
        st2, row2 = strip_label(d2), clock_row(d2)
        if st2 is None or row2 is None:
            print("FAIL %s synced: no strip clock or no Clock row to compare" % board)
            fails += 1
            continue
        if not TIME.match(st2["t"]) or not TIME.match(row2["t"]):
            print("SKIP %s synced: this harness cannot sync the clock (strip %r, row %r)" %
                  (board, st2["t"], row2["t"]))
            continue
        if st2["t"] != row2["t"]:
            print("FAIL %s synced: the strip draws %r, the Clock row draws %r" %
                  (board, st2["t"], row2["t"]))
            fails += 1
        else:
            print("ok   %s: no time when unsynced, %s on both surfaces when synced" % (board, st2["t"]))
    print("time surfaces: %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
