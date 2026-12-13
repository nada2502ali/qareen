#!/usr/bin/env python3
"""Q600: a board may not render a control that its declared input cannot operate.

The board set comes from the manifests, not from this file: every manifest with a panel is rendered, and every frame
that carries a back control on a board whose manifest declares HB_INPUT_NONE is a control nothing can press. The list of
surfaces is the tree's own, which is the difference between a check and a checklist - a board added tomorrow is inside
this check the day its manifest lands, with no line to remember.

The exception file is host/tests/operable_debt.txt and it only shrinks: each line names a scene@board, the row that will
make the control operable, and why it is inert today. host/tests/hidden_debt.txt is the sibling file for pages that hide
content nobody can reach; a reader who finds one must know the other exists, because an empty file here is not a clean
tree if that one is not empty. Both empty when Q606 lands, and the check stays.

What it cannot see, stated rather than implied: it reads the back control's presence in the frame record, not whether a
press would do anything. A board with an encoder that draws a control the encoder cannot reach passes here. That is a
different question and a different row.

Usage: check_operable.py [root]
"""
import glob
import json
import os
import subprocess
import sys

ROOT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.environ.get("QAREEN_ROOT") or
                       os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
MANIFESTS = os.path.join(ROOT, "components", "qareen", "boards", "manifests")
RENDER = os.path.join(ROOT, "host", "render")
# Q828: no default - see check_app_scope.py. The frames have to be the ones this run rendered.
FRAMES = os.environ.get("HB_OUT_DIR", "")
DEBT = os.path.join(ROOT, "host", "tests", "operable_debt.txt")


def boards():
    out = []
    for n in sorted(os.listdir(MANIFESTS)):
        if not n.endswith(".json"):
            continue
        with open(os.path.join(MANIFESTS, n)) as f:
            m = json.load(f)
        w = int(str(m.get("width", "0")))
        h = int(str(m.get("height", "0")))
        if w > 0 and h > 0:
            out.append((str(m.get("id", n[:-5])).strip('"'), str(m.get("input", "")).strip('"'), w, h))
    return out


def debt():
    known, bad = {}, []
    if not os.path.isfile(DEBT):
        return known, bad
    for ln in open(DEBT):
        ln = ln.strip()
        if not ln or ln.startswith("#"):
            continue
        parts = [p.strip() for p in ln.split("|")]
        if len(parts) != 3 or "@" not in parts[0]:
            bad.append(ln)
            continue
        known[parts[0]] = parts[1:]
    return known, bad


def render_board(board):
    for f in glob.glob(os.path.join(FRAMES, "*.layout")):
        os.remove(f)
    env = dict(os.environ, HB_BOARD=board, HB_FAKE_APS="1")
    subprocess.run(["./render"], cwd=RENDER, env=env, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    apps = subprocess.run(["./render", "apps"], cwd=RENDER, env=env, capture_output=True, text=True).stdout.split()
    for a in apps:
        subprocess.run(["./render", "app", a], cwd=RENDER, env=env, stdout=subprocess.DEVNULL,
                       stderr=subprocess.DEVNULL)
    return sorted(glob.glob(os.path.join(FRAMES, "*.layout")))


REACH_DEBT = os.path.join(ROOT, "host", "tests", "reach_debt.txt")


def reach_debt():
    """Q612/Q614: the pages that hide content with nothing reachable on them, and the row that will fix each.

    This file only shrinks. A page that starts hiding content with nothing reachable is a failure until a line names
    the row and the condition that closes it; a line whose page no longer hides content is a failure too, because a
    debt file that keeps its lines is a list of claims nobody checks. The count is in the verdict line so the number
    is visible while it counts down.
    """
    known, bad = {}, []
    if not os.path.isfile(REACH_DEBT):
        return known, bad
    for ln in open(REACH_DEBT):
        ln = ln.strip()
        if not ln or ln.startswith("#"):
            continue
        parts = [p.strip() for p in ln.split("|")]
        if len(parts) != 3 or "@" not in parts[0]:
            bad.append(ln)
            continue
        known[parts[0]] = parts[1:]
    return known, bad


def reach_problems(scene, bid, d):
    """Q612, the other direction of the same defect.

    A control drawn on a board whose input cannot press it is one direction; content below the fold on a page whose
    input cannot scroll it is the other. The frame record carries both: `hidden` and `hidden_surface` say the page
    hides content behind a scroll, and `group` counts the objects a key or an encoder turn can reach on the page that
    is up - group members whose whole ancestor chain is visible, since the group is global and holds hidden pages'
    rows. A page that hides content and holds nothing reachable is a page no input can move, whatever its manifest
    declares: the register list was one on every board until 3c73c13.
    """
    try:
        hidden = int(d.get("hidden") or 0)
        group = int(d.get("group") or 0)
    except (TypeError, ValueError):
        return ["%s@%s: the frame's hidden or group count is not a number, so reach cannot be read" % (scene, bid)]
    back = d.get("back") or {}
    # Q614: the chrome is the back control a press can actually land on, which is the one in the group. A back control
    # that is drawn but not in the group (the cardputer draws it in the status strip) is not one of the objects a press
    # reaches, and counting it asked the page for a second reachable object it never had - fourteen pages failed the
    # rule for that reason alone. The count stays in the record, because it is the answer to a different question.
    chrome = int(back.get("in_group", back.get("count", 0))) if isinstance(back, dict) else 0
    # The chrome is not content: a back control is always reachable, so a rule of "something is reachable" passes a page
    # whose own rows nothing can reach. The count has to beat the chrome before the page counts as reachable at all.
    if hidden > 0 and str(d.get("hidden_surface") or "") == "body-scroll" and group <= chrome:
        return ["%s@%s" % (scene, bid)]
    return []


def main():
    if not FRAMES:
        print("check_operable: NOT RUN - HB_OUT_DIR is not set, so there is no directory this run rendered into to "
              "read (Q828)")
        return 1
    # Item 46: which tree, and when. A directory this run was supposed to have and does not is UNRUN - the same word
    # the runner uses for a missing token - so a gate that needs the sweep's output declares the dependency instead of
    # reporting a red somebody has to recognise.
    import framedir
    framedir.describe_set(FRAMES)
    known, malformed = debt()
    rknown, rbad = reach_debt()
    malformed = malformed + ["reach_debt.txt line is not `scene@board | row | close condition`: " + ln for ln in rbad]
    reach_seen = set()
    problems = ["operable_debt.txt line is not `scene@board | row | why`: " + ln for ln in malformed]
    bs = boards()
    if not bs:
        print("check_operable: FAIL - no manifest declares a panel, so nothing was checked")
        return 1
    seen, inert_total, frames_total = set(), 0, 0
    for bid, inp, w, h in bs:
        files = render_board(bid)
        frames_total += len(files)
        if not files:
            problems.append("%s: the manifest declares a %dx%d panel and the render wrote no frames" % (bid, w, h))
            continue
        inert = 0
        for p in files:
            with open(p) as f:
                d = json.load(f)
            back = d.get("back") or {}
            scene = os.path.basename(p)[:-len(".layout")]
            # Q612: the reach direction is asked of every frame on a board with input, whether or not the page draws a
            # back control - the cardputer's pages draw none, and asking only the pages with chrome is how the first
            # version of this check missed them.
            if inp != "HB_INPUT_NONE":
                for key in reach_problems(scene, bid, d):
                    reach_seen.add(key)
                    if key not in rknown:
                        problems.append("%s: hides content behind a scroll and holds nothing a key, encoder or "
                                        "trackball can reach, and no row owns it" % key)
                continue
            if not isinstance(back, dict) or int(back.get("count", 0)) <= 0:
                continue
            inert += 1
            key = "%s@%s" % (scene, bid)
            if key in known:
                seen.add(key)
            else:
                problems.append("%s: draws a back control and the manifest declares %s - nothing on this board can "
                                "press it, and no row owns it" % (key, inp))
        inert_total += inert
        if inp == "HB_INPUT_NONE":
            print("check_operable: %-14s %2d frames, %2d controls with no input" % (bid, len(files), inert))
        else:
            print("check_operable: %-14s %2d frames, input %s" % (bid, len(files), inp.replace("HB_INPUT_", "")))
    for key in rknown:
        if key not in reach_seen:
            problems.append("%s: in reach_debt.txt and no longer hides unreachable content - remove the line, the file "
                            "only shrinks" % key)
    for key in known:
        if key not in seen:
            problems.append("%s: in operable_debt.txt and no longer an inert control - remove the line, the file only "
                            "shrinks" % key)
    if problems:
        for p in problems:
            print("  FAIL " + p)
        # Q614: two directions, two verdicts. The single line this used to print counted every problem under the
        # operability wording, so a reach failure - a page hiding content nothing can reach - was reported as a
        # control a board cannot operate. The plant that was meant to prove the reach direction red could not be
        # read as such: the line named the wrong question, and a verdict line is the last thing a gate says.
        reach_n = sum(1 for p in problems if "hides content behind a scroll" in p)
        other_n = len(problems) - reach_n
        print("check_operable: FAILED - %d page(s) hiding unreachable content, %d control(s) a board cannot operate"
              % (reach_n, other_n))
        return 1
    print("check_operable: %d boards rendered, %d frames, %d controls on a board with no input (%d in the debt file), "
          "%d page(s) hiding unreachable content (%d in reach_debt.txt)"
          % (len(bs), frames_total, inert_total, len(known), len(reach_seen), len(rknown)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
