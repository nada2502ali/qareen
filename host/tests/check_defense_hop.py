#!/usr/bin/env python3
"""A14: a hop the radio refused must not move the page's channel.

The defect: hop_channel() set s_channel = next on the failure path as well, so after a refused channel set
the page named a channel the radio had not taken - and every row, severity and record drawn afterwards was
drawn about the wrong one. The app's model of the radio drifted from the radio.

The instrument is the render harness: `render hop <next> <ok>` runs the app's own hop decision with an
answer and prints the channel it holds afterwards, so both answers are asserted rather than the source.
It fails on an empty read, and the two answers must differ - if they do not, the check is not measuring
anything.
"""
import subprocess
import sys
from pathlib import Path

RENDER = Path(__file__).resolve().parent.parent / "render" / "render"


def hop(next_ch, ok):
    argv = [str(RENDER), "hop", str(next_ch), "1" if ok else "0"]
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
    if "channel" not in got or "hop_errors" not in got:
        print("check_defense_hop: %s printed %r, not a channel and a count" % (" ".join(argv), out.stdout[:200]))
        return None
    return int(got["channel"]), int(got["hop_errors"])


def main():
    fails = 0

    def check(what, ok, detail=""):
        nonlocal fails
        if not ok:
            fails += 1
            print("  FAIL %s%s" % (what, (": " + detail) if detail else ""))

    refused = hop(9, False)
    taken = hop(9, True)
    if refused is None or taken is None:
        print("check_defense_hop: no answer was read - that is a failure, not a pass")
        return 1

    check("a refused hop leaves the channel where it was", refused[0] == 1, "channel %d" % refused[0])
    check("and it is counted", refused[1] == 1, "%d errors" % refused[1])
    check("a hop the radio took moves the channel", taken[0] == 9, "channel %d" % taken[0])
    check("and is not counted as an error", taken[1] == 0, "%d errors" % taken[1])
    check("the two answers are two outcomes", refused[0] != taken[0])

    print("check_defense_hop: 2 answers read, %d failed" % fails)
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
