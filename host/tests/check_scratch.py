#!/usr/bin/env python3
"""Q623 closed: the render harness made one scratch volume per run and never removed it.

Every run created /tmp/hb-render-card-<pid> and left it. Sixty-three thousand runs later /tmp held 63474 subdirectories,
the filesystem refused another with EMLINK ("Too many links"), and suites that have nothing to do with the harness failed
with "preparing /tmp/hb-auth-record-card failed" and "no temp root" - an environmental failure that reads exactly like a
code failure. This check runs the render once and asserts the run leaves nothing behind, so the fix cannot regress quietly.
"""
import glob
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
RENDER_DIR = os.path.join(HERE, "..", "render")
PATTERN = "/tmp/hb-render-card-*"


def leftovers():
    return sorted(glob.glob(PATTERN))


def owner_alive(path):
    """The pid in the directory name, and whether that process still exists."""
    try:
        pid = int(os.path.basename(path).rsplit("-", 1)[1])
    except (IndexError, ValueError):
        return False
    try:
        os.kill(pid, 0)
    except ProcessLookupError:
        return False
    except PermissionError:
        return True
    return True


def main():
    # A volume left by a process that is gone is the previous run's debris, not a finding about the harness: a
    # killed run cannot clean up after itself, and the next run used to read that as this one's failure - which
    # is a false red from the instrument, and it was read as a finding about the tree once already. The debris
    # from dead processes is cleared and said out loud; a volume whose process is alive is still a failure,
    # because that is two renders at once or a harness that never cleans up at all.
    stale = [p for p in leftovers() if not owner_alive(p)]
    if stale:
        for p in stale:
            shutil.rmtree(p, ignore_errors=True)
        print("check_scratch: cleared %d leftover volume(s) from processes that are gone - a killed run leaves its "
              "scratch behind, and that is debris rather than a finding about the harness" % len(stale))
    for p in leftovers():
        print("check_scratch: %s is still there and its process is alive - two renders at once, or a harness that "
              "does not clean up even when it finishes" % p)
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
