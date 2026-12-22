#!/usr/bin/env python3
"""A10: a scan that is over does not leave the page saying SCANNING.

The defect: scan_cb set the module's busy flag before the task started, and only the worker's success path and the
failed-start branch cleared it. stop() - which runs when the app is left - cleared neither s_busy nor s_stopping, and
hb_app relaunches an app without resetting its statics, so a scan in flight when the page was left (or a worker that
died before its exit path) left the page saying SCANNING with nothing running, and the Scan row answered "scan already
running" for the rest of the boot.

The instrument is the app's own lifecycle through the render harness: `render wifiwedge` opens Wi-Fi, sets the flag a
running scan sets, leaves the app the way back does, opens it again, and prints the state word the page would draw.
Nothing in the probe sets the word; it reads the app's own answer after its own start and stop.
"""
import os
import pathlib
import subprocess
import sys

RENDER = pathlib.Path(__file__).resolve().parent.parent / "render" / "render"


def main():
    argv = [str(RENDER), "wifiwedge"]
    env = dict(os.environ)
    # The probe reads the app's own answer; the commit stamp on the binary is not what it is testing.
    env["HB_ALLOW_DIRTY"] = "1"
    r = subprocess.run(argv, capture_output=True, text=True, timeout=120, env=env)
    if r.returncode != 0:
        print("check_wifi_wedge: %s exited %d: %s" % (" ".join(argv), r.returncode,
                                                      (r.stderr or r.stdout).strip()[:300]))
        return 1
    state = None
    for line in r.stdout.splitlines():
        if line.startswith("state="):
            state = line.split("=", 1)[1].strip()
    if state is None:
        print("check_wifi_wedge: %s printed no state: %r" % (" ".join(argv), r.stdout[:300]))
        return 1
    if state != "IDLE":
        print("  FAIL a page whose scan ended and which was left and re-entered still says %r" % state)
        print("check_wifi_wedge: 1 property read, 1 failed")
        return 1
    print("check_wifi_wedge: 1 property read, 0 failed")
    return 0


if __name__ == "__main__":
    sys.exit(main())
