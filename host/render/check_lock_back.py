#!/usr/bin/env python3
"""Q668 closed: back is blocked by the lock PAGE, not by a stored PIN.

The guard in hb_ui_back asked hb_lock_is_set(), which answers "a PIN exists in NVS" - true on every
page once a person sets one - so back returned early inside a running app too, and the HOLD gesture
with it. A user who set a PIN could not leave an application.

Two cases, and the lock one alone cannot see the defect: the old guard refuses there as well, and
correctly. The app case is the one that fails, and it is asserted with the frame and the page name
so a probe that renders nothing cannot pass it.
"""
import subprocess
import sys

BOARD = "t-embed"
fail = 0


def run():
    out = subprocess.run(["./render", "backlocked"], capture_output=True, text=True,
                         env={"HB_BOARD": BOARD, "HB_ALLOW_DIRTY": "1", "PATH": "/usr/bin:/bin"})
    return out.stdout + out.stderr


def field(line, name):
    for part in line.split("|"):
        k, _, v = part.partition("=")
        if k.strip() == name:
            return v.strip().strip("'")
    return None


lines = [l for l in run().splitlines() if l.startswith("backlocked|")]
lock = next((l for l in lines if field(l, "case") == "lock"), "")
app = next((l for l in lines if field(l, "case") == "app"), "")

if not lock or not app:
    print("check_lock_back: FAILED - the harness printed %d backlocked line(s), so nothing was judged"
          % len(lines))
    sys.exit(1)

if field(lock, "up") != "yes":
    print("check_lock_back: FAILED - on the lock page hb_ui_lock_is_up() answered '%s'" % field(lock, "up"))
    fail = 1
if field(lock, "frame") != "unchanged":
    print("check_lock_back: FAILED - back on the lock page changed the frame; the lock was left without the PIN")
    fail = 1
if field(app, "pin") != "set":
    print("check_lock_back: FAILED - the app case ran with no PIN set, so it proves nothing")
    fail = 1
if field(app, "after") != "":
    print("check_lock_back: FAILED - with a PIN set and an app running, back left the page at '%s' "
          "instead of the launcher: the guard is asking whether a PIN exists, not whether the lock is up"
          % field(app, "after"))
    fail = 1
if field(app, "frame") != "changed":
    print("check_lock_back: FAILED - the app case reported an unchanged frame, so the probe rendered nothing")
    fail = 1

print("check_lock_back: %s - lock page blocks back (frame unchanged), app page with a PIN set returns "
      "to the launcher ('%s' -> '')" % ("ok" if not fail else "FAILED", field(app, "before")))
sys.exit(1 if fail else 0)
