#!/usr/bin/env python3
"""Move the frame baseline. This is the only thing in the tree that writes frames.sha256, and CI never runs it.

The comparing form, frame_manifest.py, reads the baseline and exits non-zero on any change; it has no flag that writes,
so a sweep cannot quietly become the truth. When a frame moves on purpose, run this, and it prints every frame it
accepted with the digest it had and the digest it now has - the trail a reviewer reads instead of taking the diff on
trust. Say why in the commit: an acceptance with no reason is the old behaviour with an extra step.

Usage: frames_accept.py ROOT INVENTORY COUNT MANIFEST
"""
import sys
from pathlib import Path

import frame_manifest


def main(argv):
    if len(argv) != 5:
        print("usage: frames_accept.py ROOT INVENTORY COUNT MANIFEST", file=sys.stderr)
        return 2
    root, inventory, count, manifest = Path(argv[1]), Path(argv[2]), int(argv[3]), Path(argv[4])
    old = {}
    if manifest.exists():
        for line in manifest.read_text(encoding="utf-8").splitlines():
            digest, name = line.split("  ", 1)
            old[name] = digest
    rc = frame_manifest.run(root, inventory, count, update=True, manifest_path=manifest)
    if rc != 0:
        return rc
    new = {}
    for line in manifest.read_text(encoding="utf-8").splitlines():
        digest, name = line.split("  ", 1)
        new[name] = digest
    moved = sorted(n for n in new if n in old and old[n] != new[n])
    added = sorted(n for n in new if n not in old)
    removed = sorted(n for n in old if n not in new)
    print("frames-accept: %d accepted (%d changed, %d added, %d removed)"
          % (len(moved) + len(added) + len(removed), len(moved), len(added), len(removed)))
    for n in moved:
        print("frames-accept: changed %s %s -> %s" % (n, old[n][:16], new[n][:16]))
    for n in added:
        print("frames-accept: added   %s %s" % (n, new[n][:16]))
    for n in removed:
        print("frames-accept: removed %s %s" % (n, old[n][:16]))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
