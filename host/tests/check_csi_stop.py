#!/usr/bin/env python3
"""A15: a stop the interface refuses leaves the radio held and the page running.

The defect: stop_csi() dropped the answer from hb_hal_wifi_csi("csi", false) and gave the radio back anyway. A filter
that would not close kept running while the arbiter believed the radio was free and the page said STOPPED - the Q85
shape, in the stop path. The next app could then take a radio still reading frames.

The instrument is the app's own lifecycle through the render harness: `render csiwedge` opens the CSI page (which takes
the radio and the capture bit), makes the interface refuse the stop, and leaves the app the way back does. It prints
the app's own running flag and the arbiter's owner. The board is provisioned first, because a page that takes the radio
is only allowed on a device that checked its own image - the same fixture the sweep uses, through the same script.
"""
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
RENDER = HERE.parent / "render" / "render-crypto"   # the boot check is compiled in only with crypto, and a page that
                                                    # takes the radio is only allowed on a device that checked its image
FIXTURE = HERE.parent / "tools" / "manifest_fixture.py"


def provisioned_env(root, board):
    r = subprocess.run([sys.executable, str(FIXTURE), "--root", root, "--target", board],
                       capture_output=True, text=True, timeout=120)
    if r.returncode != 0:
        raise SystemExit("check_csi_stop: the board could not be provisioned: %s" %
                         (r.stderr or r.stdout).strip()[:300])
    env = dict(os.environ)
    for line in r.stdout.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            env[k.strip()] = v.strip()
    env["HB_STORAGE_ROOT"] = root
    env["HB_BOARD"] = board   # the manifest names a board and the check compares against the running one
    env["HB_IMAGE_BIN"] = os.path.join(root, "fixture-image.bin")
    env["HB_ALLOW_DIRTY"] = "1"
    return env


def main():
    root = tempfile.mkdtemp(prefix="hb-csi-")
    try:
        env = provisioned_env(root, "t-deck")
        argv = [str(RENDER), "csiwedge"]
        r = subprocess.run(argv, capture_output=True, text=True, timeout=300, env=env)
        if r.returncode != 0:
            print("check_csi_stop: %s exited %d: %s" % (" ".join(argv), r.returncode,
                                                        (r.stderr or r.stdout).strip()[:300]))
            return 1
        running = owner = None
        for line in r.stdout.splitlines():
            if line.startswith("running="):
                running = line.split("=", 1)[1].strip()
            if line.startswith("owner="):
                owner = line.split("=", 1)[1].strip()
        if running is None or owner is None:
            print("check_csi_stop: the probe printed no state: %r" % r.stdout[:300])
            return 1
        fails = 0
        if running != "1":
            fails += 1
            print("  FAIL the page says the capture stopped while the filter is still up")
        if owner != "csi":
            fails += 1
            print("  FAIL the radio was given back to the arbiter while the filter is still up (owner=%r)" % owner)
        print("check_csi_stop: 2 properties read, %d failed" % fails)
        return 1 if fails else 0
    finally:
        shutil.rmtree(root, ignore_errors=True)


if __name__ == "__main__":
    sys.exit(main())
