#!/usr/bin/env python3
"""Q623 closed: the render harness made one scratch volume per run and never removed it.

Every run created /tmp/hb-render-card-<pid> and left it. Sixty-three thousand runs later /tmp held 63474 subdirectories,
the filesystem refused another with EMLINK ("Too many links"), and suites that have nothing to do with the harness failed
with "preparing /tmp/hb-auth-record-card failed" and "no temp root" - an environmental failure that reads exactly like a
code failure. This check runs the render once and asserts the run leaves nothing behind, so the fix cannot regress quietly.
"""
import glob
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RENDER_DIR = os.path.join(HERE, "..", "render")
PATTERN = "/tmp/hb-render-card-*"


def leftovers():
    return sorted(glob.glob(PATTERN))


def main():
    for p in leftovers():
        print("check_scratch: %s is still there before this run - the harness is not cleaning up" % p)
        return 1
    env = dict(os.environ, HB_BOARD="cardputer", HB_FAKE_APS="1")
    r = subprocess.run(["./render", "04-mission-state"], cwd=RENDER_DIR, env=env,
                       stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    if r.returncode != 0:
        print("check_scratch: the render exited %d, so nothing can be said about its scratch volume" % r.returncode)
        return 1
    left = leftovers()
    if left:
        print("check_scratch: %d scratch volume(s) survived the run, e.g. %s - a run that leaves its volume behind fills "
              "/tmp until mkdir fails for everything else" % (len(left), left[0]))
        return 1
    print("check_scratch: a render run leaves no scratch volume behind")
    return 0


sys.exit(main())
