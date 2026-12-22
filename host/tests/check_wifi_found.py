#!/usr/bin/env python3
"""A7: the page counts what the scan found, not the rows it drew.

The defect: refresh() kept the number of access points that survived the filter and the 24-row table and the page
printed that as "found" - in the options row and in the results header. A scan of 30 networks over a 24-row table said
24 found, which is the page reporting its own table as the world.

The instrument is the frame. The host fixture could only ever hold six access points, so the two numbers never
disagreed in a frame; HB_FAKE_APS_N asks it for more than the table holds, which is the state a scan in a city
reaches. The gate is handed the sweep's output directory (the runner renders it with HB_FAKE_APS_N=30) and reads the
results header on every board.

What it does not cover, said here rather than implied: the other half of A7 - the scan's time is set only by a scan
that finished, so a timed-out read does not re-date the table it left behind - needs a scan that fails, and the
fixture has no knob for one yet. The default sweep is the other direction for this half: a page that printed "OF"
unconditionally would move every default frame, and the frame baseline gate holds those.
"""
import glob
import json
import os
import sys


def main():
    out = sys.argv[1] if len(sys.argv) > 1 else os.environ.get("HB_FRAMES", "/tmp/hb-render")
    paths = sorted(glob.glob(os.path.join(out, "*", "35-wifi-networks.layout")))
    if not paths:
        print("check_wifi_found: no 35-wifi-networks frame under %s - the sweep did not run, which is not a pass" % out)
        return 1
    fails = 0
    for p in paths:
        board = os.path.basename(os.path.dirname(p))
        d = json.loads(open(p, encoding="utf-8").read())
        texts = [t.get("t", "") for t in d.get("texts", []) if isinstance(t, dict)]
        said = [t for t in texts if "OF 30" in t or "NETWORK" in t]
        if not any("24 OF 30" in t for t in texts):
            fails += 1
            print("  FAIL %s: the header does not say 24 of 30: %r" % (board, said[:3]))
        if any(t.strip() == "24 NETWORKS" or t.strip().endswith("- 24 NETWORKS") for t in texts):
            fails += 1
            print("  FAIL %s: the page calls its own 24 rows the number it found: %r" % (board, said[:3]))
    print("check_wifi_found: %d board(s) read, %d failed" % (len(paths), fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
