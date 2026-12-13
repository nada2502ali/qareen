#!/usr/bin/env python3
"""The back-path audit: every application page, on every board, and whether a person holding the board can get back.

For each app frame the record carries the back control's count, its place, and whether it is in the group the dial
and the keys move through. A control that is drawn but outside the group is not a path: Q638 measured a chevron
that a press cannot land on. So the audit asks two questions per page, and they are separate facts:
  drawn   exactly one back control, visible on the glass (back.count == 1)
  reach   that control is in the group (back.in_group == 1)
A page that fails either is named with its numbers, not counted as passing. The pages that draw a back the group
cannot reach are listed as the named exception they are, with the board and the row that owns it.

Usage: check_back_path.py            (every board with a panel, every app the renderer knows)
"""
import glob
import json
import os
import pathlib
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "..", "tests"))
import framedir  # noqa: E402  item 46: the one place a frame directory comes from

# Item 46: this audit rendered into /tmp/hb-render - a directory some other run wrote - and deleted the app frames it
# found there first, which on a machine running two sets is another run's evidence deleted and this run's frames read
# without either saying which tree they came from. It now renders into a directory it creates and names under the one
# the run handed it, prints that directory's head and write time, and reads only what it wrote.
OUT = pathlib.Path(framedir.handed("HB_OUT_DIR")) / "backpath"
shutil.rmtree(OUT, ignore_errors=True)
OUT.mkdir(parents=True, exist_ok=True)


def boards():
    out = []
    for p in sorted(glob.glob(os.path.join(HERE, "../../components/qareen/boards/manifests/*.json"))):
        m = json.load(open(p))
        if int(m.get("width", 0)) > 0:
            out.append(m["id"])
    return out


def apps():
    return subprocess.run(["./render", "apps"], capture_output=True, text=True, check=True).stdout.split()


# The frames this audit reads are the ones it just rendered, in the directory it created above: a stale frame from
# another run is not evidence about a page, and neither is a frame whose directory cannot say which tree drew it.
rows, drawn_bad, reach_bad = [], [], []
for b in boards():
    for a in apps():
        env = dict(os.environ, HB_BOARD=b, HB_FAKE_APS="1", HB_ALLOW_DIRTY="1", HB_OUT_DIR=str(OUT))
        r = subprocess.run(["./render", "app", a], env=env, capture_output=True)
        if r.returncode:
            drawn_bad.append("%s %s: the renderer exited %d" % (b, a, r.returncode))
framedir.describe(str(OUT))
for b in boards():
    for a in apps():
        for p in sorted(glob.glob(os.path.join(str(OUT), "app-%s*.layout" % a))):
            if p.endswith(("-backfocus.layout", "-backpress.layout")):
                continue
            d = json.load(open(p))
            back = d.get("back") or {}
            name = os.path.basename(p)
            cnt, ing, where = back.get("count"), back.get("in_group"), back.get("where") or "none"
            rows.append((b, name, cnt, ing, where))
            if cnt != 1:
                drawn_bad.append("%s %s: %s back control(s) drawn" % (b, name, cnt if cnt is not None else "no"))
            elif ing != 1:
                reach_bad.append((b, name, where))

print("back-path audit: %d app frames on %d boards" % (len(rows), len(boards())))
places = {}
for b, name, cnt, ing, where in rows:
    places.setdefault(b, {}).setdefault(where, 0)
    places[b][where] += 1
for b in boards():
    print("  %-14s %s" % (b, ", ".join("%s %d" % (k, v) for k, v in sorted(places.get(b, {}).items()))))
if reach_bad:
    print("named exception: %d page(s) draw a back control the group cannot reach, so the dial cannot press it:"
          % len(reach_bad))
    seen = {}
    for b, name, where in reach_bad:
        seen.setdefault((b, where), []).append(name)
    for (b, where), names in sorted(seen.items()):
        print("  %s, %r: %d page(s), %s" % (b, where, len(names), ", ".join(names[:3]) + (" ..." if len(names) > 3 else "")))
    print("  the row that owns this is Q638: on a panel with no page header the shell's back is the strip chevron,"
          " which is an LV_EVENT_CLICKED control, and the board has no pointer. HOLD is the path on that board.")
if drawn_bad:
    print("back-path audit: %d page(s) without exactly one drawn back control:" % len(drawn_bad))
    for line in drawn_bad:
        print("  " + line)
    sys.exit(1)
print("back-path audit: every application page draws exactly one back control")
