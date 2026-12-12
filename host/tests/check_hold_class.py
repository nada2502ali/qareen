#!/usr/bin/env python3
"""Q724: a press ends when the object under it changes.

The defect this guards: with the ring on a launcher card that is not the first, a hold fires hb_ui_back(), the launcher's
focus move puts the ring on the first card while the press is still down, and the release opens that card - an app nobody
pressed. The probe reproduces it on the unfixed tree (it exited 1 with "DEFECT: 'wifi' opened from a press on a card that
was not the first") and this gate is what keeps it fixed.

The probe is the instrument; this file is only the gate line around it, so the regression has a name in the set rather
than a command in a document. It runs the encoder boards, where the hold gesture exists: on a keypad board that press is a
KEY press on the focused card and the card opening is the correct behaviour, which the probe reports as "NOT THIS CASE".
"""
import os
import subprocess
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
RENDER = os.path.join(ROOT, "host/render/render")
BOARDS = ("t-embed", "t-display-s3", "t-embed-cc1101")


def main():
    if not os.path.exists(RENDER):
        sys.exit("check_hold_class: NOT RUN - %s is missing (build it first)" % RENDER)
    failed = []
    for board in BOARDS:
        env = dict(os.environ, HB_BOARD=board, HB_PARK="1", HB_HOLD_PRESS_MS="900", HB_ALLOW_DIRTY="1")
        env.pop("HB_PARK_TRACE", None)
        out = subprocess.run([RENDER, "holdclass"], env=env, capture_output=True, text=True, timeout=300)
        after = ""
        for line in out.stdout.splitlines():
            if line.startswith("holdclass|after=") and "after='" in line:
                after = line.split("after='", 1)[1].split("'", 1)[0]
        if out.returncode != 0 or after:
            failed.append("%s: a press on a card that was not the first opened '%s'" % (board, after or "?"))
    if failed:
        print("check_hold_class: %d board(s) opened a page from a press that was not on that page" % len(failed))
        for f in failed:
            print("  " + f)
        return 1
    print("check_hold_class: %d encoder board(s); a press on a card that is not the first opens nothing" % len(BOARDS))
    return 0


if __name__ == "__main__":
    sys.exit(main())
