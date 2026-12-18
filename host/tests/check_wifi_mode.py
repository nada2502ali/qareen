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
    # This used to force HB_ALLOW_DIRTY=1, which is the harness's freshness guard turned off: the
    # binary draws a frame from sources it predates and the gate reads it as today's page. A stale
    # binary built before the Wi-Fi footer changed failed this gate once with "a joined device does
    # not say 'STA: associated'", then passed unchanged once the next gate rebuilt it - a wrong
    # verdict, not a flaky one. The caller may still force it; the gate does not force it for them.
    env["HB_BOARD"] = env.get("HB_BOARD", "t-embed-cc1101")
    env["HB_GEOM"] = "1"
    if joined:
        env["HB_FAKE_JOINED"] = "1"
    else:
        env.pop("HB_FAKE_JOINED", None)
    out = subprocess.run([RENDER, "app", "wifi"], env=env, capture_output=True, text=True, timeout=120)
    return re.findall(r'label [^"]*"([^"]*)"', out.stdout + out.stderr), out.stdout + out.stderr


def main():
    if not os.path.exists(RENDER):
        sys.exit("check_wifi_mode: NOT RUN - %s is missing (build it first)" % RENDER)
    listening, listened_out = labels(False)
    joined, joined_out = labels(True)
    # The harness refusing to draw is the harness's sentence, not a page with the wrong words on it:
    # report it as itself so the reader is not sent to the Wi-Fi page for a stale binary.
    refused = [o.strip().splitlines()[-1] for o in (listened_out, joined_out)
               if "older than a source it compiles" in o]
    if refused:
        print("check_wifi_mode: the harness refused to draw it - %s" % refused[0])
        print("  rebuild it (make -s render) or accept the staleness with HB_ALLOW_DIRTY=1")
        return 1
    if not listening or not joined:
        problems.append("the harness returned no labels for one of the two states")
    # The page's own words, not the box's. This gate used to hold "RX ONLY", "nothing sent" and "STA: associated"
    # against the page - three strings it stopped saying when the mode became a row whose value is "passive scan" /
    # "joined (transmits)" and the band carried the sentence. A copy gate pinned to a retired surface is the same
    # failure as a frame expectation pinned to it: it reports the page as wrong for having been replaced.
    for want in ("Passive scan. Nothing is transmitted.", "passive scan"):
        if want not in listening:
            problems.append("a device that has only listened does not say '%s'" % want)
    for bad in ("Joined: this device transmits.", "joined (transmits)"):
        if bad in listening:
            problems.append("a device that has not joined says '%s'" % bad)
    if "Mode" not in listening:
        problems.append("the mode is not a row on the page")
    if "joined (transmits)" not in joined:
        problems.append("a joined device does not show its mode as 'joined (transmits)'")
    if "Joined: this device transmits." not in joined:
        problems.append("a joined device does not say 'Joined: this device transmits.'")
    for bad in ("Passive scan. Nothing is transmitted.", "passive scan"):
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
