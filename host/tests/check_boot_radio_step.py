#!/usr/bin/env python3
"""A18: holding the radio is not having one.

The defect: the boot self-test's radio step passed on (radio_present || hb_hal_radio_owner()), so an app that
had taken the radio satisfied a boot probe - the probe reported a part present because a page was open. A
self-test that a running app can satisfy is not testing the board.

The instrument is the render harness: `render bootradio <present> <owner>` asks the verdict the device path
uses (the device path itself is not compiled on the host, so the verdict is exposed on its own) and prints 1
for OK and 0 for FAIL. Three answers are asserted, and the middle one is the defect: no radio with a holder
must fail, a radio must pass, and no radio with no holder must fail.
"""
import subprocess
import sys
from pathlib import Path

RENDER = Path(__file__).resolve().parent.parent / "render" / "render"


def verdict(present, owner):
    argv = [str(RENDER), "bootradio", str(present), str(owner)]
    try:
        out = subprocess.run(argv, capture_output=True, text=True, timeout=60)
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

    held = verdict(0, 1)
    present = verdict(1, 0)
    absent = verdict(0, 0)
    if held is None or present is None or absent is None:
        print("check_boot_radio_step: no verdict was read - that is a failure, not a pass")
        return 1

    check("no radio but a holder does not pass the probe", held is False)
    check("a radio passes", present is True)
    check("no radio and no holder does not pass", absent is False)

    print("check_boot_radio_step: 3 answers read, %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
