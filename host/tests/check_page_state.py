#!/usr/bin/env python3
"""A page's own state after a person leaves it: three rows closed by measurement.

Q524 closed - after Back from an application the encoder's cycle must hold the launcher's tiles and nothing else, and
the focus must be on something a person can see. Q525 closed - the launcher's first tile must be an object the rebuilt
launcher still has. Q526 closed - the axes band's reported words must be empty for a page that draws no band.

The instrument is the render harness, which drives LVGL's own key path: `backfocus` opens an app, comes back the
way Back does, and reports what the group holds and what a press on the focus does; `homebuild` builds the
launcher twice the way hb_ui does on a rebuild and asks whether the accessor names a live child of the new one;
`axesstale` reads the accessor the layout record uses after pages that draw no axes row.

What it cannot see: whether the cursor is legible, whether a tile's label fits, or anything about a board it did
not run on. It asserts state, and the frames remain the instrument for appearance.
"""
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RENDER_DIR = os.path.join(HERE, "..", "render")
BOARDS = ("t-embed-cc1101", "t-deck")

fails = []


_FIXTURES = {}


def _provision(board):
    """Q771: a gated press on a device that cannot prove its image is refused - by design, Q732 - so a checker that drives
    a press on the plain harness is asking an unprovisioned device to allow a gated effect and reading the refusal as a
    defect. The press path runs in the crypto binary with a manifest and a key the store holds, per board, so the device
    the press is measured on is one that has checked itself."""
    if board in _FIXTURES:
        return _FIXTURES[board]
    root = "/tmp/hb-page-state-" + board
    subprocess.run(["rm", "-rf", root], check=False)
    plan = subprocess.run([sys.executable, os.path.join(HERE, "..", "tools", "manifest_fixture.py"),
                           "--root", root, "--target", board], capture_output=True, text=True)
    env = {}
    for ln in plan.stdout.splitlines():
        if "=" in ln:
            k, v = ln.split("=", 1)
            env[k.strip()] = v.strip()
    _FIXTURES[board] = env
    return env


def run(board, args):
    env = dict(os.environ)
    env["HB_BOARD"] = board
    env.setdefault("HB_ALLOW_DIRTY", "1")
    prov = _provision(board)
    env.update(prov)
    binary = "./render-crypto" if os.path.exists(os.path.join(RENDER_DIR, "render-crypto")) else "./render"
    p = subprocess.run([binary] + args, cwd=RENDER_DIR, env=env, capture_output=True, text=True, timeout=300)
    if p.returncode != 0:
        fails.append("%s: ./render %s exited %d: %s" % (board, " ".join(args), p.returncode, p.stderr.strip()[:200]))
        return None
    return p.stdout


def line(out, prefix):
    for ln in out.splitlines():
        if ln.startswith(prefix):
            return ln
    fails.append("no line starting %r" % prefix)
    return None


def check_backfocus(board):
    out = run(board, ["backfocus", "wifi"])
    if out is None:
        return
    focused = line(out, "focused after back:")
    if focused and "visible=yes" not in focused:
        fails.append("%s: after Back the focus is on an object a person cannot see: %s" % (board, focused.strip()))
    grp = line(out, "group after back:")
    if grp:
        # "group after back: N objects, M visible"
        try:
            words = grp.replace(",", " ").split()
            total, visible = int(words[3]), int(words[5])
        except (IndexError, ValueError):
            fails.append("%s: cannot read %r" % (board, grp.strip()))
        else:
            if total != visible:
                fails.append("%s: the cycle holds %d objects after Back and %d of them are visible: the page that "
                             "was left is still in it" % (board, total, visible))
            if total == 0:
                fails.append("%s: the cycle is empty after Back" % board)


def check_press(board):
    env = dict(os.environ)
    env["HB_BACKFOCUS_PRESS"] = "1"
    os.environ["HB_BACKFOCUS_PRESS"] = "1"
    try:
        out = run(board, ["backfocus", "wifi"])
    finally:
        os.environ.pop("HB_BACKFOCUS_PRESS", None)
    if out is None:
        return
    press = line(out, "page after press:")
    if press and "'wifi'" not in press:
        fails.append("%s: the first press after Back did not open the focused tile: %s" % (board, press.strip()))


def check_homebuild(board):
    out = run(board, ["homebuild"])
    if out is None:
        return
    ln = line(out, "after rebuild:")
    if ln and "in_the_new_launcher=1" not in ln:
        fails.append("%s: the first-tile accessor names an object the rebuilt launcher does not hold: %s"
                     % (board, ln.strip()))


def check_axes(board):
    out = run(board, ["axesstale"])
    if out is None:
        return
    for prefix in ("axes after the refused page:", "axes after the settings page:"):
        ln = line(out, prefix)
        if ln and ln.split(":", 1)[1].strip() != "''":
            fails.append("%s: a page with no axes band still reports %s" % (board, ln.split(":", 1)[1].strip()))


def check_install(board):
    """Q482 closed, Q591 closed: the first press names the file it would install, the second is the confirmation.

    What this reads, and why it changed: it used to read the page's labels after each press, which cannot tell a
    refusal from a successful install from a page that navigated away - and it held the button handle it found
    before the loop, so the second press landed on an object the page had already thrown away. It now reads the
    outcome: whether the press reached the verifier (only the verifier writes hb_scope_last_refusal()) and how many
    times the gate refused. Both directions are measured, because a press that never reaches the gate looks like a
    pass on the allow case and like nothing at all on the refusal case.
    """
    import re
    pattern = re.compile(r"press (\d): button=(\w+) named=(\w+) verifier='([^']*)' gate_refused=(\d+) owner_said=(\w+)")

    def presses(extra):
        for k, v in extra.items():
            os.environ[k] = v
        try:
            out = run(board, ["installprobe"])
        finally:
            for k in extra:
                os.environ.pop(k, None)
        if out is None:
            return None
        if "token button: found" not in out:
            fails.append("%s: the mission page drew no TOKEN button with a card mounted" % board)
            return None
        found = {}
        for ln in out.splitlines():
            m = pattern.match(ln)
            if m:
                found[int(m.group(1))] = {"button": m.group(2), "named": m.group(3),
                                          "verifier": m.group(4), "gate_refused": int(m.group(5)),
                                          "owner_said": m.group(6)}
        if len(found) != 2:
            fails.append("%s: the probe reported %d press(es), not 2" % (board, len(found)))
            return None
        return found

    # The allow direction: a provisioned device with presence proved and the card write's capability granted.
    allow = presses({"HB_TRUST_SEED": "trusted", "HB_PRESENCE": "1"})
    if allow:
        if allow[1]["named"] != "yes":
            fails.append("%s: the first press did not name the file it installs: %r" % (board, allow[1]))
        if allow[2]["gate_refused"] != 0:
            fails.append("%s: with presence proved the gate refused the second press %d time(s): %r"
                         % (board, allow[2]["gate_refused"], allow[2]))
        if not allow[2]["verifier"]:
            fails.append("%s: with presence proved the second press never reached the verifier: %r"
                         % (board, allow[2]))

    # The refusal direction: the same device with no presence. The press must be refused by the gate, must not
    # reach the verifier, and the screen must say why in the device's own words.
    deny = presses({"HB_TRUST_SEED": "trusted"})
    if deny:
        if deny[2]["gate_refused"] < 1:
            fails.append("%s: with no presence the gate refused the second press 0 times, so the press never "
                         "reached it: %r" % (board, deny[2]))
        if deny[2]["verifier"]:
            fails.append("%s: with no presence the press still reached the verifier: %r" % (board, deny[2]))
        if deny[2]["owner_said"] != "yes":
            fails.append("%s: the refusal was not drawn in words a person can read: %r" % (board, deny[2]))


# Q776: which indev reports the press is a fact the probe prints, not a table this checker keeps. The table said the
# rotary board's encoder owns the press, and the probe - which types a script, so the harness registers a keypad indev on
# every board - reported the keypad every time: the expectation held its own copy of a fact the instrument already
# reports, which is the class Q789 is open for. The guard asks the probe.


def check_press(board, _unused=None):
    """Q554 closed: the switch's press must reach the focused widget on every board, and reach it once."""
    # The press itself comes from the HAL's own poll surface: one switch press, the fields poll_surface sets.
    os.environ["HB_TYPE"] = "\n"
    try:
        out = run(board, ["presspath", "back"])
    finally:
        os.environ.pop("HB_TYPE", None)
    if out is None:
        return
    line_ = line(out, "presspath|clicks=")
    if not line_:
        return
    fields = dict(part.split("=", 1) for part in line_.split("|", 1)[1].split() if "=" in part)
    if fields.get("opens") != "1":
        fails.append("%s: one press opened the app %s time(s) - the press is swallowed or fires twice"
                     % (board, fields.get("opens")))
    if fields.get("page") != "'wifi'":
        fails.append("%s: the press did not open the focused tile: %s" % (board, line_.strip()))
    # The counter has to agree with the open. A probe that reports one press opening the page while counting no
    # event on the tile is measuring nothing: it reported clicks=0 beside opens=1 once because the indev was
    # registered before the settle, so the press was delivered before the counter was attached.
    if fields.get("clicks") != "1":
        fails.append("%s: one press delivered %s CLICKED to the focused tile - the counter is attached to the "
                     "wrong moment or the wrong object" % (board, fields.get("clicks")))
    before = line(out, "presspath|page before the press=")
    if before and not before.endswith("''"):
        fails.append("%s: the page was already open before the press, so the open it reports is not the press's: %s"
                     % (board, before.strip()))
    census = line(out, "presspath|events on the tile:")
    if census and "clicked=1" not in census:
        fails.append("%s: the tile's event census does not show the CLICKED the open came from: %s"
                     % (board, census.strip()))
    got = fields.get("encoder_reported_press")
    ind = line(out, "presspath|indev=")
    owns = bool(ind and ind.split("=", 1)[1].strip() == "encoder")
    want = "yes" if owns else "no"
    if got != want:
        fails.append("%s: the encoder indev reported a press: %s, expected %s - the guard must ask whether a keypad "
                     "indev exists on this board" % (board, got, want))
    back = line(out, "presspath|page after press on back=")
    if back and not back.endswith("''"):
        fails.append("%s: a press on the back control did not leave the application page: %s" % (board, back.strip()))


def main():
    for board in BOARDS:
        check_backfocus(board)
        check_homebuild(board)
        check_axes(board)
        check_install(board)
    for board in BOARDS:
        check_press(board)
    if fails:
        for f in fails:
            print("  FAIL " + f)
        print("page state: %d failure(s)" % len(fails))
        return 1
    print("page state: ok - %d boards, focus, cycle, first tile, axes band, the install press and the switch press" % len(BOARDS))
    return 0


if __name__ == "__main__":
    sys.exit(main())
