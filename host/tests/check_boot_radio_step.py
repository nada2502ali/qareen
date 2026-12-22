#!/usr/bin/env python3
"""A18: holding the radio is not having one.

The defect: the boot self-test's radio step passed on (radio_present || hb_hal_radio_owner()), so an app that
had taken the radio satisfied a boot probe - the probe reported a part present because a page was open. A
self-test that a running app can satisfy is not testing the board.

The instrument is the render harness: `render bootradio <hold> <holder>` runs the boot self-test's own
probe_step(3) - the step, not the verdict below it - and prints 1 for OK and 0 for anything else. The "no radio"
state comes from the harness's HB_NO_RADIO, which makes the HAL answer the way a board without the parts does
while the board profile still claims them; the holder is a real one, taken through the arbiter.

N8: this used to call radio_step_verdict() with two booleans, so a regression in the step's own wiring - which
state it reads, whether it asks the arbiter at all - passed the check that names the boot step. The step is now
compiled on the host behind HB_BOOT_STEP_REAL, so the code under the check is the code the device runs, and the
frames keep their SKIP because the flag is unset when they are drawn.

Four answers are asserted: a radio passes with and without a holder, and no radio fails with and without one -
the last of those is the defect, because a holder used to be accepted as evidence of a part.
"""
import os
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
# N8: the crypto binary and the image fixture, because the holder is taken through the arbiter and a gated effect on a
# board that cannot check its own image is refused before the arbiter is reached (Q732).
RENDER = HERE.parent / "render" / "render-crypto"
# The board whose profile claims a radio: probe_step(3) SKIPs a board that never claimed one, which is a different fact
# from a claimed part that does not answer.
BOARD = "t-embed-cc1101"


def provision(board):
    root = os.path.join(tempfile.mkdtemp(prefix="hb-bootradio-"), "store-" + board)
    plan = subprocess.run([sys.executable, str(HERE.parent / "tools" / "manifest_fixture.py"),
                           "--root", root, "--target", board], capture_output=True, text=True)
    env = {"HB_STORAGE_ROOT": root, "HB_IMAGE_BIN": os.path.join(root, "fixture-image.bin"),
           "HB_BOARD": board, "HB_BOOT_STEP_REAL": "1", "HB_ALLOW_DIRTY": "1"}
    for ln in plan.stdout.splitlines():
        if ln.startswith(("HB_FIXTURE_TRUST_PEM=", "HB_FIXTURE_TRUST_FP=", "HB_FIXTURE_TRUST_ID=")):
            k, v = ln.split("=", 1)
            env[k] = v
    if plan.returncode != 0 or "HB_FIXTURE_TRUST_PEM" not in env:
        return None
    return env


def verdict(hold, holder, base):
    argv = [str(RENDER), "bootradio", str(hold), holder]
    env = dict(os.environ)
    env.update(base)
    try:
        out = subprocess.run(argv, capture_output=True, text=True, timeout=120, env=env)
    except OSError as e:
        print("check_boot_radio_step: cannot run %s: %s" % (" ".join(argv), e))
        return None
    if out.returncode != 0:
        print("check_boot_radio_step: %s exited %d: %s" % (" ".join(argv), out.returncode,
                                                           (out.stderr or out.stdout).strip()[:200]))
        return None
    for line in out.stdout.splitlines():
        if line.startswith("ok="):
            return line.split("=", 1)[1].strip() == "1"
    print("check_boot_radio_step: %s printed %r, not a verdict" % (" ".join(argv), out.stdout[:200]))
    return None


def main():
    fails = 0

    def check(what, ok, detail=""):
        nonlocal fails
        if not ok:
            fails += 1
            print("  FAIL %s%s" % (what, (": " + detail) if detail else ""))

    base = provision(BOARD)
    if base is None:
        print("check_boot_radio_step: the image fixture produced nothing - without it the holder cannot take the "
              "radio, and the case this check exists for would be a state it never reached")
        return 1
    no_radio = dict(base)
    no_radio["HB_NO_RADIO"] = "1"

    held = verdict(1, "defense", no_radio)
    absent = verdict(0, "defense", no_radio)
    present = verdict(0, "defense", base)
    present_held = verdict(1, "defense", base)
    if None in (held, absent, present, present_held):
        print("check_boot_radio_step: no verdict was read - that is a failure, not a pass")
        return 1

    check("no radio but a holder does not pass the probe", held is False)
    check("no radio and no holder does not pass", absent is False)
    check("a radio passes", present is True)
    check("and a holder does not stop it passing", present_held is True)

    print("check_boot_radio_step: 4 answers read, %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
