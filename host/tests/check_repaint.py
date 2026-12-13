#!/usr/bin/env python3
"""The press reaches the page, and the page moves because of it.

The claim this check replaces was a number in a message: "a delivered press moves 49874 of 54400
pixels, so the panel repaints". It was wrong, and the way it was wrong is the reason this check has
two runs instead of one. On the same page, with a press that never reaches the input device (the
harness reports delivered=0/3), the frame still differs by 49784 pixels. A page whose clock ticks and
whose cursor blinks moves whether or not anything was pressed, so a pixel count cannot say which of
the two moved it. Attribution needs the control run, not a bigger number.

What is asserted, per board, from the two runs:

  delivered   the presses reached the input device (delivered=n/n). A press that was swallowed is a
              silence, not a page with nothing to do, and it must not pass as one.
  body        the page's own body changed under the press (drive.txt what= is not "silence"). This is
              the input-attributable half: the body hash is taken over the page's text, which the
              clock in the status strip is not part of.
  frame       the frame changed. Reported, and required, but on its own it proves nothing - hence the
              control below.
  control     the same run with the press swallowed must read delivered=0/n and what=silence. If it
              reads anything else the instrument cannot tell a press from time passing, and every
              "changed" above is unfounded. This is the clause that fails the check when the gesture
              never arrives.

--selftest runs the same assertions against the swallowed press and requires them to fail, so the
check cannot pass by never looking.

What this check does NOT prove, and the line matters: the harness draws through its own flush callback
(host/port/hb_host_display.c), not through components/qareen/src/ui/hb_display.c's flush_cb and the
panel push behind it. So the frame changing here is LVGL re-rendering the invalidated area into the
harness's framebuffer - invalidation and rendering, which is the half that was in doubt - and it is
not evidence about the firmware's own flush path. Disabling the harness flush is what proves the
frame clause bites: px_diff reads 0 of 54400 on every board.

No board, no claim: every number here comes from the host harness. A real panel has not been driven.
"""
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
RENDER = ROOT / "host" / "render"
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import framedir  # noqa: E402  item 46: the one place a frame directory comes from

# Item 46: the probe used to write into the run's directory and the wrapper's cleanup named /tmp/hb-render, so under
# the runner the delete removed nothing and the probe's drivehash frames were left where another gate reads screens -
# a wrong reading that looked clean. The probe now writes into a directory it creates and names under the one the run
# handed it, so nothing of the sweep's is in it and nothing of the probe's is left for a reader.
PROBE = pathlib.Path(framedir.handed("HB_OUT_DIR")) / "repaint"
DRIVE = PROBE / "drive.txt"

# The boards are named rather than discovered: a board with no input cannot repaint on a press, and
# its absence from this list is the statement that it is not being claimed. The list is one per input
# kind the tree has (encoder, keypad, touch) so the check covers the gesture paths that differ.
BOARDS = ["t-embed-cc1101", "t-embed", "t-deck", "cardputer", "t-display-s3"]
SCENE = "wifi"
PRESSES = 3


def run(board, swallowed, page=None):
    """One render run. Returns the drivehash line and the drive line as dicts."""
    if DRIVE.exists():
        DRIVE.unlink()
    PROBE.mkdir(parents=True, exist_ok=True)
    env = dict(os.environ)
    env.update({"HB_BOARD": board, "HB_FAKE_APS": "1", "HB_DRIVE": str(PRESSES), "HB_OUT_DIR": str(PROBE)})
    if swallowed:
        # An empty key: the probe builds its key string from this, gets NULs, and nothing is delivered.
        env["HB_DRIVE_KEY"] = ""
    else:
        env.pop("HB_DRIVE_KEY", None)
    out = subprocess.run(["./render", "drivehash", page or SCENE], cwd=RENDER, env=env,
                         capture_output=True, text=True, timeout=180)
    line = ""
    for l in out.stdout.splitlines():
        if l.startswith("drivehash|"):
            line = l
    fields = dict(p.split("=", 1) for p in line.split("|")[1:] if "=" in p) if line else {}
    drive = {}
    if DRIVE.exists():
        last = DRIVE.read_text(encoding="utf-8").strip().splitlines()
        if last:
            drive = dict(p.split("=", 1) for p in last[-1].split("|")[1:] if "=" in p)
    if not fields:
        fields["error"] = (out.stderr or out.stdout).strip().splitlines()[-1:] or ["no drivehash line"]
    return fields, drive


def delivered(drive):
    m = re.match(r"^(\d+)/(\d+)$", drive.get("delivered", ""))
    if not m:
        # A drive log with no delivered field is not a measurement of zero deliveries, it is a run that recorded
        # nothing - and (-1, -1) below is what that looked like from here: "the press never reached the input device"
        # was printed for a board whose press had never been asked for (CI at 9ffc415a, t-embed-cc1101).
        sys.exit("check_repaint: NOT RUN - %s carries no delivered field, so no press was recorded and nothing below "
                 "is evidence about a repaint" % DRIVE)
    return int(m.group(1)), int(m.group(2))


def check_board(board, want_swallowed):
    """Returns a list of failures. An empty list is the only pass."""
    fails = []
    fields, drive = run(board, want_swallowed)
    if "error" in fields:
        return [f"{board}: the harness printed no drivehash line: {fields['error']}"]
    got, want = delivered(drive)
    what = drive.get("what", "")
    changed = fields.get("changed", "")
    px = fields.get("px_diff", "?")
    total = fields.get("px_total", "?")

    if want_swallowed:
        # The control: the press never arrives, so the instrument must say so, and the body must not
        # move. A "changed" frame here is time passing and is allowed - it is exactly why pixels are
        # not the assertion.
        if got != 0:
            fails.append(f"{board}: THE CONTROL HAS DRIFTED - the swallowed press reported "
                         f"delivered={got}/{want}, want 0. The probe cannot tell a press that never "
                         f"arrived from one that did, so it cannot attribute anything to input")
        if what != "silence":
            # Loud on purpose. A control that starts reading what=focus has drifted, and every
            # "changed" measured against it inherits the drift silently - so this is a failure of the
            # instrument, not of the page, and it says so.
            fails.append(f"{board}: THE CONTROL HAS DRIFTED - the swallowed press moved the page body "
                         f"(what={what}, want silence). The body hash is measuring something other than "
                         f"the press, so no 'changed' this check reports can be attributed to input")
        return fails

    if got != want or want <= 0:
        fails.append(f"{board}: delivered={got}/{want} - the press never reached the input device, "
                     f"so nothing below is evidence about the repaint")
        return fails
    if what == "silence" or not what:
        fails.append(f"{board}: the press was delivered but the page body did not move (what={what})")
    if changed != "yes":
        fails.append(f"{board}: the frame did not change under a delivered press "
                     f"(px_diff={px} of {total})")
    return fails


LOCK = "lock"
# The gesture a person makes to open the lock on a board whose only input is a knob: turn, press,
# turn, press. Detent is '>', press is '\n' in the harness's alphabet.
LOCK_SEQ = ">\n>\n>\n>\n>"


def lock_runs(board):
    """The three runs the lock fix is judged by: control, detent, press.

    Control first: with nothing delivered the frame must not move, or a "changed" below means nothing.
    Then a detent alone, which is what the knob sends and what the lock used to swallow, then the press
    that submits. Before the fix the detent run read 0 of 54400 on t-embed-cc1101 - the board this is
    built for, whose only input is that knob.
    """
    fails = []
    control, _cdrive = run(board, swallowed=True, page=LOCK)
    # A run that never happened is not a page that did not move. This clause used to read px_diff straight
    # out of the record, so a harness that refused to render - the freshness guard, exit 3, "this binary is
    # older than a source it compiles" - printed "the control run moved None pixels", which reads as a lock
    # page defect. It cost a run to tell the two apart. The child's own sentence is the report.
    if "error" in control:
        fails.append(f"{board} lock: the harness printed no drivehash line: {control['error']}")
        return fails
    if control.get("px_diff") != "0":
        fails.append(f"{board} lock: the control run moved {control.get('px_diff')} pixels with no input "
                     f"delivered - the lock animates on its own, so no run below means anything")
        return fails
    detent, ddrive = run_seq(board, ">" * PRESSES, LOCK)
    if ddrive.get("input") != "encoder":
        # No knob on this board: the turn half of the lock is not a gesture it has. Its own control above
        # is the whole claim this check can make for it.
        return fails
    got, want = delivered(ddrive)
    if got != want or want <= 0:
        fails.append(f"{board} lock: the detent never reached the input device (delivered={got}/{want})")
        return fails
    # The state, not the pixels. 155 pixels could be a highlight; what a person needs is the digit the
    # cursor is on turning, and the pad reports its digits for exactly this assertion.
    if detent.get("pin_after", "") == detent.get("pin_before", ""):
        fails.append(f"{board} lock: three detents left the PIN at {detent.get('pin_after')} - the knob "
                     f"cannot turn a digit, and it is the only input this board has "
                     f"({detent.get('px_diff')} pixels moved)")
    pin, pdrive = run_seq(board, LOCK_SEQ, LOCK)
    pgot, pwant = delivered(pdrive)
    if pgot != pwant or pwant <= 0:
        fails.append(f"{board} lock: the turn-press sequence never reached the input device "
                     f"(delivered={pgot}/{pwant})")
    elif int(pin.get("cur_after", "0") or 0) <= int(pin.get("cur_before", "0") or 0):
        fails.append(f"{board} lock: a press did not move the cursor (cur {pin.get('cur_before')} -> "
                     f"{pin.get('cur_after')}) - the pad cannot be filled one digit at a time")
    return fails


def run_seq(board, seq, page):
    """One render run with an explicit key sequence (HB_DRIVE_SEQ)."""
    if DRIVE.exists():
        DRIVE.unlink()
    env = dict(os.environ)
    env.update({"HB_BOARD": board, "HB_FAKE_APS": "1", "HB_DRIVE": str(len(seq)),
                "HB_DRIVE_SEQ": seq})
    env.pop("HB_DRIVE_KEY", None)
    out = subprocess.run(["./render", "drivehash", page], cwd=RENDER, env=env,
                         capture_output=True, text=True, timeout=180)
    line = ""
    for l in out.stdout.splitlines():
        if l.startswith("drivehash|"):
            line = l
    fields = dict(p.split("=", 1) for p in line.split("|")[1:] if "=" in p) if line else {}
    drive = {}
    if DRIVE.exists():
        last = DRIVE.read_text(encoding="utf-8").strip().splitlines()
        if last:
            drive = dict(p.split("=", 1) for p in last[-1].split("|")[1:] if "=" in p)
    if not fields:
        fields["error"] = (out.stderr or out.stdout).strip().splitlines()[-1:] or ["no drivehash line"]
    return fields, drive


def main():
    selftest = "--selftest" in sys.argv[1:]
    boards = BOARDS[:1] if selftest else BOARDS
    fails = []
    for b in boards:
        # The real assertions first: a delivered press must move the body and the frame, and the
        # swallowed control must read silence.
        fails += check_board(b, want_swallowed=False)
        fails += check_board(b, want_swallowed=True)
        fails += lock_runs(b)
        if selftest:
            # And the clause the parent asked for: the same assertions must refuse a press that never
            # arrives. Run the swallowed press through the delivered clause and require a failure.
            _fields, drive = run(b, swallowed=True)
            got, want = delivered(drive)
            if got == want and want > 0:
                print(f"check_repaint: FAIL selftest {b}: a swallowed press satisfied the delivered "
                      f"clause ({got}/{want}) - the check would pass on a gesture that never arrived")
                fails.append(b)
            else:
                print(f"selftest: {b}: a swallowed press reads delivered={got}/{want} "
                      f"what={drive.get('what')} - the delivered clause refuses it")

    if fails:
        for f in fails:
            print(f"check_repaint: FAIL {f}")
        return 1
    if selftest:
        print("check_repaint: selftest ok - the press passes, the swallowed press is refused")
        return 0
    print(f"check_repaint: {len(BOARDS)} board(s): a delivered press moves the page body and the "
          f"frame, and the swallowed control reads silence on each")
    return 0


if __name__ == "__main__":
    sys.exit(main())
