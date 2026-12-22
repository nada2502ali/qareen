#!/usr/bin/env python3
"""A14: a hop the radio refused must not move the page's channel.

The defect: hop_channel() set s_channel = next on the failure path as well, so after a refused channel set
the page named a channel the radio had not taken - and every row, severity and record drawn afterwards was
drawn about the wrong one. The app's model of the radio drifted from the radio.

The instrument is the render harness: `render hop <start> <refuse>` runs the app's own hop_channel() - the line
that asks the radio and acts on what it said - with the capture held by this app or by another one, and prints
the channel the page held before, the channel the region would move to, and the channel it holds afterwards.
N8: this used to drive hop_result(), the helper one level below the caller, so a regression in hop_channel's
own wiring passed the check that names the hop. It fails on an empty read, and the two answers must differ -
if they do not, the check is not measuring anything.
"""
import subprocess
import sys
from pathlib import Path

RENDER = Path(__file__).resolve().parent.parent / "render" / "render"


def hop(start_ch, refuse):
    argv = [str(RENDER), "hop", str(start_ch), "1" if refuse else "0"]
    try:
        out = subprocess.run(argv, capture_output=True, text=True, timeout=60)
    except OSError as e:
        print("check_defense_hop: cannot run %s: %s" % (" ".join(argv), e))
        return None
    if out.returncode != 0:
        print("check_defense_hop: %s exited %d: %s" % (" ".join(argv), out.returncode,
                                                       (out.stderr or out.stdout).strip()[:200]))
        return None
    got = {}
    for line in out.stdout.splitlines():
        if "=" in line:
            k, v = line.split("=", 1)
            got[k] = v
    for k in ("start", "next", "channel", "hop_errors"):
        if k not in got:
            print("check_defense_hop: %s printed %r, not a start, a target, a channel and a count"
                  % (" ".join(argv), out.stdout[:200]))
            return None
    return int(got["start"]), int(got["next"]), int(got["channel"]), int(got["hop_errors"])


def main():
    fails = 0

    def check(what, ok, detail=""):
        nonlocal fails
        if not ok:
            fails += 1
            print("  FAIL %s%s" % (what, (": " + detail) if detail else ""))

    refused = hop(1, True)
    taken = hop(1, False)
    if refused is None or taken is None:
        print("check_defense_hop: no answer was read - that is a failure, not a pass")
        return 1

    check("a refused hop leaves the channel where it was", refused[2] == refused[0],
          "channel %d, was %d" % (refused[2], refused[0]))
    check("and it is counted", refused[3] == 1, "%d errors" % refused[3])
    check("a hop the radio took moves the channel to the region's next one", taken[2] == taken[1],
          "channel %d, next %d" % (taken[2], taken[1]))
    check("and is not counted as an error", taken[3] == 0, "%d errors" % taken[3])
    check("the target is not the start, so the two answers can differ", taken[1] != taken[0],
          "next %d, start %d" % (taken[1], taken[0]))
    check("the two answers are two outcomes", refused[2] != taken[2])

    print("check_defense_hop: 2 answers read, %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
