#!/usr/bin/env python3
"""A string whose own box runs past its container's visible bottom, in a container nothing can scroll, is a sentence
no one can finish reading.

check_string_fit cannot see this class: the string fits its label, and it is the container that clips it. The record
already carries both numbers for every string - y2, the bottom of the string's own box, and vy2, the visible bottom
of the box that clips it - and reach, which says whether that clipping box can be scrolled ('scroll'), is reachable
some other way ('key', 'parent'), or cannot move at all ('none').

The rule is one line: y2 > vy2 and reach == 'none' is a defect. A string below the fold of a scrolling body is fine
and is named as such, because TURN brings it into view.

Usage: check_clip.py <board> <dir with .layout/.ppm pairs>
"""
import glob
import json
import os
import sys


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    board, d = sys.argv[1], sys.argv[2]
    frames = sorted(glob.glob(os.path.join(d, "*.layout")))
    if not frames:
        print("check_clip: %s: no frames to read" % board)
        return 1
    bad, folded, checked = [], 0, 0
    for f in frames:
        lay = json.load(open(f))
        name = os.path.basename(f)[:-len(".layout")]
        for t in lay.get("texts", []):
            s = t.get("t", "")
            if not s.strip():
                continue
            checked += 1
            if t.get("y2", 0) <= t.get("vy2", 0):
                continue
            if t.get("reach") == "none":
                bad.append("%s: \"%s\" ends at y %d in a box whose visible bottom is %d and nothing can scroll it"
                           % (name, s[:40], t["y2"], t["vy2"]))
            else:
                folded += 1
    for b in bad:
        print("check_clip: " + b)
    if bad:
        print("check_clip: %s: %d string(s) run past their box in a container that cannot move, of %d read in %d frame(s)"
              % (board, len(bad), checked, len(frames)))
        return 1
    print("check_clip: %s: %d string(s) in %d frame(s), every one either inside its box or below the fold of a box "
          "that scrolls to it (%d below the fold)" % (board, checked, len(frames), folded))
    return 0


if __name__ == "__main__":
    sys.exit(main())
