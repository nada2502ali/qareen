#!/usr/bin/env python3
"""Q422 closed: the Wi-Fi page says what the radio is doing, in both states.

The page said "RX ONLY" and "Passive: listen only" over a Join option that associates and transmits. A sentence the
device cannot support, next to the control that falsifies it, is worse than no sentence: it is the page telling the
operator they transmitted nothing. Q629 (closed): the short footer form restated the chip in other words and dropped the
fact the long sentence carried, so the listening state is pinned on the fact ("nothing sent") and not on the restatement.

This reads the frame twice, through the harness's own fixtures: once as a device that has only listened, once as a
device that has joined (HB_FAKE_JOINED=1, which says nothing about whether a join succeeds on a board - it is the
state the page must be honest about). Each state must carry its own words and must not carry the other's.
"""
import os
import re
import subprocess
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
RENDER = os.path.join(ROOT, "host/render/render")
problems = []


def labels(joined):
    env = dict(os.environ)
    env["HB_ALLOW_DIRTY"] = "1"
    env["HB_BOARD"] = env.get("HB_BOARD", "t-embed-cc1101")
    env["HB_GEOM"] = "1"
    if joined:
        env["HB_FAKE_JOINED"] = "1"
    else:
        env.pop("HB_FAKE_JOINED", None)
    out = subprocess.run([RENDER, "app", "wifi"], env=env, capture_output=True, text=True, timeout=120)
    return re.findall(r'label [^"]*"([^"]*)"', out.stdout + out.stderr)


def main():
    if not os.path.exists(RENDER):
        sys.exit("check_wifi_mode: NOT RUN - %s is missing (build it first)" % RENDER)
    listening = labels(False)
    joined = labels(True)
    if not listening or not joined:
        problems.append("the harness returned no labels for one of the two states")
    for want in ("RX ONLY", "nothing sent"):
        if want not in listening:
            problems.append("a device that has only listened does not say '%s'" % want)
    for bad in ("STA: associated", "Joined: this device transmits."):
        if bad in listening:
            problems.append("a device that has not joined says '%s'" % bad)
    if "STA" not in joined:
        problems.append("a joined device does not show STA as its mode")
    if "STA: associated" not in joined:
        problems.append("a joined device does not say 'STA: associated'")
    for bad in ("RX ONLY", "nothing sent", "Passive scan. Nothing is transmitted."):
        if bad in joined:
            problems.append("a joined device still says '%s' - it transmits" % bad)
    if problems:
        print("check_wifi_mode: %d violation(s)" % len(problems))
        for p in problems:
            print("  " + p)
        return 1
    print("check_wifi_mode: %d and %d labels read; each state carries its own words and neither carries the other's"
          % (len(listening), len(joined)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
