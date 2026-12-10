#!/usr/bin/env python3
"""Print the measured contrast of every visible string in a frame, worst first (the same numbers check_text uses)."""
import json
import sys
from collections import Counter

sys.path.insert(0, "/downloads/qareen/host/render")
import check_text as C  # noqa: E402

layout = sys.argv[1]
lay = json.load(open(layout))
w, h, px = C.load_ppm(layout[:-len(".layout")] + ".ppm")
rows = []
for t in lay["texts"]:
    if not t.get("v"):
        continue
    s = t["t"]
    x1, y1 = max(t["x1"], 0), max(t["y1"], 0)
    x2, y2 = min(t["x2"], w - 1), min(t["y2"], h - 1)
    y2 = min(y2, y1 + t["lh"])
    cnt = Counter()
    for y in range(y1, y2 + 1):
        for x in range(x1, min(x2, x1 + t["tw"] + 1) + 1):
            o = 3 * (y * w + x)
            cnt[tuple(px[o:o + 3])] += 1
    if len(cnt) < 2:
        continue
    bg = cnt.most_common(1)[0][0]
    ink = max(cnt, key=lambda c: abs(C.lum(c) - C.lum(bg)))
    rows.append((C.ratio(ink, bg), s, t["lh"]))
rows.sort()
for r, s, lh in rows:
    print("%6.2f  lh %2d  %s" % (r, lh, s[:34]))
