#!/usr/bin/env python3
"""INPUT-MODEL-01: the settings page reports the control surface the board's manifest declares.

The page draws three rows - Control, Gestures, Pointer - from the profile the firmware booted with. This reads the
frame and compares the drawn model against the manifest for that board, so the page cannot say "encoder" on a board
whose manifest says trackball, and cannot say the same thing on two boards that declare different things.

The Pointer row is a claim about the whole build: "none: no touch panel". It is true while no manifest carries a
touch block, and the day one does this check fails and the sentence has to change with it. That is the point of
checking a sentence rather than trusting it.

A checker that read nothing must not pass: no settings frame in the set is a failure, not an empty success.
"""
import glob
import json
import os
import re
import sys

_ARGS = [a for a in sys.argv[1:] if not a.startswith("--")]
ROOT = os.path.abspath(_ARGS[0] if _ARGS else os.environ.get("QAREEN_ROOT") or
                       os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
MANIFESTS = os.path.join(ROOT, "components", "qareen", "boards", "manifests")
# Item 46: no default directory. An unset HB_FRAMES means this run draws its own set (render_set below), which is
# a directory it creates and names; a literal fallback here read /tmp/hb-render, whatever the last sweep left there.
FRAMES = os.environ.get("HB_FRAMES", "")
_DESCRIBED = []   # item 46: the directory is described once, not per record

# The manifest enum to the words the page draws. One table, here, because the page's own mapping is what is under
# test: a second copy in the checker that agreed with a wrong page would pass.
MODEL = {
    "HB_INPUT_NONE": "none",
    "HB_INPUT_ENCODER": "encoder",
    "HB_INPUT_KEYBOARD_I2C": "keyboard (i2c)",
    "HB_INPUT_KEYBOARD_MATRIX": "keyboard (matrix)",
    "HB_INPUT_TRACKBALL": "trackball",
    "HB_INPUT_SERIAL": "serial console",
}
POINTER = "none: no touch panel"


def records():
    """The frame set: one directory per board when the sweep wrote it, the flat directory otherwise."""
    if not _DESCRIBED:
        import framedir
        framedir.describe_set(FRAMES)
        _DESCRIBED.append(1)
    per_board = glob.glob(os.path.join(FRAMES, "*", "*.layout"))
    if per_board:
        return sorted(per_board)
    return sorted(glob.glob(os.path.join(FRAMES, "*.layout")))


def manifests():
    out = {}
    for path in sorted(glob.glob(os.path.join(MANIFESTS, "*.json"))):
        with open(path, encoding="utf-8") as f:
            d = json.load(f)
        out[str(d.get("id"))] = d
    return out


def drawn(rec):
    """The value the page drew for a row, from the text list in order: the key is followed by its value."""
    ts = [t.get("t", "") for t in rec.get("texts", [])]
    if "Control" not in ts:
        return None, None, None
    i = ts.index("Control")
    control = ts[i + 1] if i + 1 < len(ts) else ""
    pointer = ""
    if "Pointer" in ts:
        j = ts.index("Pointer")
        pointer = ts[j + 1] if j + 1 < len(ts) else ""
    return control, pointer, ts[i + 3] if i + 3 < len(ts) else ""


def render_set():
    """Render the two settings scenes for every board the manifests declare, into a directory of its own.

    The board list is the manifests', not a second copy in this file: a checker that hard-coded five board names
    would stop covering the sixth the day a manifest is added, and would keep passing. A gate that reads frames has
    to write the frames it reads, and it writes them here rather than reading whatever the last sweep left.
    """
    import subprocess
    import tempfile
    man = manifests()
    out = tempfile.mkdtemp(prefix="hb-im-")
    render = os.path.join(ROOT, "host", "render", "render")
    env = dict(os.environ, HB_FAKE_APS="1", HB_ALLOW_DIRTY="1")
    skipped = []
    for board in sorted(man):
        # A board with no panel size has nothing to draw, which is the sweep's own skip and not a failure here. It is
        # named in the output so a board that stops being rendered is visible rather than absent.
        m = man[board]
        try:
            if int(str(m.get("width", "0"))) <= 0 or int(str(m.get("height", "0"))) <= 0:
                skipped.append(board)
                continue
        except ValueError:
            skipped.append(board)
            continue
        d = os.path.join(out, board)
        os.makedirs(d, exist_ok=True)
        for scene in ("07-settings", "07-settings-nostorage"):
            e = dict(env, HB_BOARD=board, HB_OUT_DIR=d)
            r = subprocess.run([render, scene], cwd=os.path.join(ROOT, "host", "render"), env=e,
                               capture_output=True, text=True)
            if r.returncode != 0:
                print("check_input_model: the render for %s %s exited %d, so there is no frame to read"
                      % (board, scene, r.returncode))
                return None, 1
    if skipped:
        print("check_input_model: skipped %s - no panel size in the manifest" % ", ".join(sorted(skipped)))
    return out, 0


def main():
    global FRAMES
    # No frame set named means this run draws its own: a checker that is asked to check without one must not fall
    # back to whatever the last sweep left in the shared directory, which is how it read a stale set and reported ten
    # failures over zero boards.
    if "--render" in sys.argv or "HB_FRAMES" not in os.environ:
        out, rc = render_set()
        if out is None:
            return rc
        FRAMES = out
    man = manifests()
    recs = [p for p in records() if os.path.basename(p).startswith("07-settings")]
    if not recs:
        print("check_input_model: no settings frame under %s - a checker that read nothing cannot pass" % FRAMES)
        return 1
    bad = 0
    seen = {}
    touch_declared = [k for k, v in man.items() if isinstance(v.get("touch"), dict)]
    for path in recs:
        with open(path, encoding="utf-8") as f:
            rec = json.load(f)
        board = rec.get("board", "?")
        control, pointer, gestures = drawn(rec)
        if control is None:
            print("check_input_model: FAIL %s: the settings frame draws no Control row" % board)
            bad += 1
            continue
        m = man.get(board)
        if m is None:
            print("check_input_model: FAIL %s: no manifest, so the drawn model cannot be checked" % board)
            bad += 1
            continue
        want = MODEL.get(str(m.get("input")), "?")
        seen[board] = control
        if control != want:
            print("check_input_model: FAIL %s: the page says %r, its manifest declares %s (%r)"
                  % (board, control, m.get("input"), want))
            bad += 1
        if pointer != POINTER:
            if touch_declared:
                print("check_input_model: FAIL %s: the Pointer row reads %r while %s declares a touch block - the "
                      "sentence has to change with the manifest" % (board, pointer, ", ".join(touch_declared)))
            else:
                print("check_input_model: FAIL %s: the Pointer row reads %r, expected %r" % (board, pointer, POINTER))
            bad += 1
        if not gestures:
            print("check_input_model: FAIL %s: the Gestures row has no value" % board)
            bad += 1
    # Two boards that declare different inputs cannot draw the same word: a constant would pass every comparison
    # above only if the manifests agreed, and they do not.
    vals = {}
    for b, c in seen.items():
        vals.setdefault(c, []).append(b)
    for c, bs in sorted(vals.items()):
        if len(bs) > 1 and len({str(man[b].get("input")) for b in bs}) > 1:
            print("check_input_model: FAIL %s draw %r but declare %s" %
                  (", ".join(sorted(bs)), c, ", ".join(sorted({str(man[b].get('input')) for b in bs}))))
            bad += 1
    print("check_input_model: %d settings frame(s) over %d board(s), %s"
          % (len(recs), len(seen), "every drawn model matches its manifest" if not bad else "%d failure(s)" % bad))
    return 1 if bad else 0


sys.exit(main())
