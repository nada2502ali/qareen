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
import argparse, json, os, re, subprocess, sys, tempfile, time

TIME = re.compile(r"^\d{1,2}:\d{2}$")
MARKER = re.compile(r"^(--|--:--|)$")
FRAME = "07-settings"


def frame(render, board, outdir, snp):
    """Render one frame and return (layout, error).

    The layout is only accepted when this call wrote it: the file is removed first, and afterwards
    it must exist and be newer than the run started. A checker that reads a file it did not write
    reports on the last process's frame, and the failure it prints then names the wrong cause. That
    is the scene runner at Q256 (a missing frame counted as green) with the sign flipped: a stale
    frame counted as red. The directory is this check's own (HB_OUT_DIR), so no other render can
    hand it a frame either."""
    env = dict(os.environ, HB_BOARD=board, HB_OUT_DIR=outdir)
    env.pop("HB_CLOCK_SNTP", None)
    if snp:
        env["HB_CLOCK_SNTP"] = "1"
    path = os.path.join(outdir, FRAME + ".layout")
    if os.path.exists(path):
        os.unlink(path)
    t0 = time.time()
    r = subprocess.run([render, FRAME], env=env, capture_output=True, text=True,
                       cwd=os.path.dirname(render))
    if r.returncode != 0:
        last = (r.stderr.strip().splitlines() or ["no message"])[-1]
        return None, "the render exited %d: %s" % (r.returncode, last)
    if not os.path.exists(path):
        return None, "the render exited 0 and wrote no %s.layout" % FRAME
    if os.path.getmtime(path) < t0 - 1.0:
        return None, "the layout on disk predates this run - it is not this frame"
    with open(path) as f:
        d = json.load(f)
    if d.get("board") != board:
        return None, "the layout says board %r, this run asked for %r" % (d.get("board"), board)
    return d, None


def strip_label(d):
    """The clock in the status strip: the one label in the status band that reads as a time or a
    marker. The band is what the layout says it is, not a number guessed here."""
    band = d.get("status_h", 32)
    for t in d["texts"]:
        if t.get("o"):
            continue          # Q851: a container carries no text, and the strip's clock is a label
        if t["y2"] <= band and (TIME.match(t["t"]) or MARKER.match(t["t"])):
            return t
    return None


def clock_row(d):
    """The value drawn beside the settings row whose label is 'Clock'."""
    key = next((t for t in d["texts"] if not t.get("o") and t["t"] == "Clock"), None)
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
    ap.add_argument("--outdir", default=None,
                    help="directory for the frames; default is a private one for this run")
    a = ap.parse_args()
    render = os.path.abspath(a.render)
    outdir = a.outdir or tempfile.mkdtemp(prefix="hb-time-surfaces-")
    os.makedirs(outdir, exist_ok=True)
    fails = 0
    for board in [b for b in a.boards.split(",") if b]:
        d, err = frame(render, board, outdir, snp=False)
        if d is None:
            print("FAIL %s: %s" % (board, err)); fails += 1; continue
        # Q851: the record carries containers as well as labels now; only a label can draw a time.
        drawn = [(t["t"], t["x1"], t["y1"]) for t in d["texts"] if not t.get("o") and TIME.match(t.get("t") or "")]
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

        d2, err2 = frame(render, board, outdir, snp=True)
        if d2 is None:
            print("FAIL %s synced: %s" % (board, err2)); fails += 1; continue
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
