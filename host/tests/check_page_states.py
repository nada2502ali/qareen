#!/usr/bin/env python3
"""docs/GATE-LINE.md, the three states the harness could not reach: items 13, 14 and 16.

Each item is a page state, and a page state that no frame can show is a state nobody has looked at. The harness now
enters the three by the product's own path (a row pressed, a page left, a crash the manager recorded) and the sweep
renders them on every board; this reads the frames and holds each one to its sentence.

The failing case, measured on the tree before the fixes (a1bb7563^, same entries hand-added to that harness):

    state-13-ble-scan-stopping       before: SCANNING, SCANNING      after: STOPPING + "stopping: radio released when the scan ends"
    state-14-page-after-hidden-chrome before: chrome_hidden 1, back declared 'footer'   after: 0 and ''
    state-16-crash-restarted         before: FAILED                 after: IDLE
    state-16-crash-spent             before: FAILED                 after: FAILED   (the control: FAILED is still said)

A fourth check is the control's own: the spent row must still read FAILED, or the third fix would be "never say FAILED".
"""
import json
import os
import shutil
import subprocess
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
RENDER = os.path.join(ROOT, "host/render/render")
OUT = os.environ.get("HB_PAGE_STATES_OUT", "/tmp/hb-page-states")
BOARD = os.environ.get("HB_BOARD", "t-embed-cc1101")

SCENES = {
    "state-13-ble-scan-stopping": "ble-stopping",
    "state-14-page-after-hidden-chrome": "after-hidden-chrome",
    "state-16-crash-restarted": "crash-restarted",
    "state-16-crash-spent": "crash-spent",
}
problems = []


def frame(scene):
    """Render one state scene and read its frame record. The record is the frame's own account of what was drawn:
    the labels it carries and the state it was drawn in, not a second copy of the page's strings here."""
    env = dict(os.environ)
    env["HB_BOARD"] = BOARD
    env["HB_OUT_DIR"] = OUT
    out = subprocess.run([RENDER, scene], env=env, capture_output=True, text=True, timeout=180)
    path = os.path.join(OUT, scene + ".layout")
    if not os.path.exists(path):
        tail = (out.stdout + out.stderr).strip().splitlines()
        return None, tail[-1] if tail else "the harness wrote no frame and said nothing"
    with open(path, encoding="utf-8") as f:
        return json.load(f), ""


def words(d):
    return [t.get("t") for t in d.get("texts", []) if t.get("cls") == "label" and t.get("t")]


def main():
    if not os.path.exists(RENDER):
        sys.exit("check_page_states: NOT RUN - %s is missing (build it first)" % RENDER)
    # A gate that reads frames names its own directory and clears it before it renders (the rule in the Makefile):
    # a frame from another run under the same name is a reading about a tree nobody measured.
    shutil.rmtree(OUT, ignore_errors=True)
    os.makedirs(OUT, exist_ok=True)

    frames = {}
    for scene, state in SCENES.items():
        d, why = frame(scene)
        if d is None:
            problems.append("%s: no frame - %s" % (scene, why))
            continue
        frames[state] = d
        # Rule 30: a state scene has to be the page it names, or the frame is evidence about another page.
        if d.get("page") in (None, ""):
            problems.append("%s: the frame names no page" % scene)

    d = frames.get("ble-stopping")
    if d:
        w = words(d)
        if d.get("page") != "ble":
            problems.append("13: the frame is page '%s', not the BLE page" % d.get("page"))
        if "STOPPING" not in w:
            problems.append("13: the BLE page does not say STOPPING after the stop row was pressed (it says %s)"
                            % [x for x in w if x in ("SCANNING", "STOPPING", "NOT SCANNED", "IDLE")])
        if "stopping: radio released when the scan ends" not in w:
            problems.append("13: the band does not say the radio is released when the scan ends")
        if "SCANNING" in w:
            problems.append("13: the page still says SCANNING over a scan the operator stopped")

    d = frames.get("after-hidden-chrome")
    if d:
        if d.get("page") != "home":
            problems.append("14: the frame is page '%s', not the launcher the Wi-Fi page was left for" % d.get("page"))
        if d.get("chrome_hidden") != 0:
            problems.append("14: the launcher inherited the hidden chrome (chrome_hidden=%s)" % d.get("chrome_hidden"))
        declared = (d.get("back") or {}).get("declared", "")
        if declared:
            problems.append("14: the launcher carries a back declaration for a control that is not up ('%s')" % declared)

    d = frames.get("crash-restarted")
    if d:
        w = words(d)
        if "IDLE" not in w:
            problems.append("16: after one crash and the manager's restart the page does not say IDLE (it says %s)"
                            % [x for x in w if x in ("IDLE", "FAILED")])
        if "FAILED" in w:
            problems.append("16: the page says FAILED for the rest of the boot after one crash")

    d = frames.get("crash-spent")
    if d:
        w = words(d)
        if "FAILED" not in w:
            problems.append("16 control: both restarts spent and the page does not say FAILED - the fix removed the word "
                            "instead of following the manager's state")

    if problems:
        print("check_page_states: %d problem(s) on %s" % (len(problems), BOARD))
        for p in problems:
            print("  " + p)
        return 1
    print("check_page_states: 3 states and their control, %d frame(s) on %s" % (len(SCENES), BOARD))
    return 0


if __name__ == "__main__":
    sys.exit(main())
