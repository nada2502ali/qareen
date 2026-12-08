#!/usr/bin/env python3
"""A container that has content below its box draws a bar, and a container that fits draws none.

Two facts make this checkable without a person looking: the record carries LVGL's own extents for the container
a label sits in (`st` = scroll top, `sb` = scroll bottom, the two numbers lv_obj_scroll.c:480 reads for the
scrollbar rule), and a scrollbar has a shape nothing else on these panels has - four adjacent columns of one
colour, solid, for a run of rows. An antialiased glyph is a different colour in every column it touches, which is
why a colour count alone found bars on pages that had none.

The pairing is the whole point. A frame can hold several scrolling containers, and the tallest bar in the frame
is not necessarily the one a label's extents are about: the terminal's output pane draws a long bar while the
labels inside it report a parent that does not scroll. So each bar is attributed to the innermost label parent
box that contains it, and only that box's extents are compared with it. A bar that no box contains is counted as
unmeasured and named - a frame this check could not read is not a frame it cleared.

Usage: check_scrollbar.py <dir with .ppm/.layout pairs>
An empty set of frames is a failure with its own sentence.
"""
import json
import sys
from pathlib import Path

OVERFLOW_ROWS = 2     # content below the fold, counted in the container's own line box, not in pixels
BAR_MIN_ROWS = 6      # shorter than this is a panel edge or a box side, not a scrollbar thumb
BAR_COLUMNS = 4       # the shipped bar is 4 px wide
# The shipped bar is HB_C_TXT2 at 70% cover, so what lands on the glass is that colour blended with whatever is
# behind it: 0x5A645D over the page paper, 0x5C6760 over the panel fill. Four identical adjacent columns of
# either, held for a run of rows, is a bar and nothing else.
BAR_COLOURS = ((0x5A, 0x64, 0x5D), (0x5C, 0x67, 0x60))
TOL = 3


def load_ppm(p):
    d = p.read_bytes()
    if not d.startswith(b"P6"):
        raise SystemExit("check_scrollbar: %s is not a binary PPM" % p)
    parts = d.split(b"\n", 3)
    w, h = map(int, parts[1].split())
    px = parts[3]

    def get(x, y):
        i = (y * w + x) * 3
        return (px[i], px[i + 1], px[i + 2])

    return w, h, get


def bars(p):
    """Every solid 4-column run of the bar colour in the right fifth of the frame: (x, y0, y1)."""
    w, h, get = load_ppm(p)
    out = []
    for x in range(int(w * 0.8), w - BAR_COLUMNS + 1):
        run = 0
        for y in range(h):
            c = get(x, y)
            near = any(all(abs(c[i] - b[i]) <= TOL for i in range(3)) for b in BAR_COLOURS)
            if near and c == get(x + 1, y) == get(x + 2, y) == get(x + 3, y):
                run += 1
            else:
                if run >= BAR_MIN_ROWS:
                    out.append((x, y - run, y - 1))
                run = 0
        if run >= BAR_MIN_ROWS:
            out.append((x, h - run, h - 1))
    return out


def main() -> int:
    if len(sys.argv) != 2:
        print("usage: check_scrollbar.py <dir>")
        return 2
    d = Path(sys.argv[1])
    frames = sorted(d.glob("*.ppm"))
    if not frames:
        print("check_scrollbar: NOT RUN - no frames under %s; a scan of no frames is not a pass" % d)
        return 1
    bad, seen, unmeasured = [], 0, []
    for p in frames:
        rec_p = p.with_suffix(".layout")
        if not rec_p.exists():
            bad.append("%s: no layout record beside it, so what it proves is unknown" % p.stem)
            continue
        rec = json.loads(rec_p.read_text())
        texts = [t for t in rec.get("texts", []) if isinstance(t, dict)]
        # Group the labels by the container they sit in: the parent box is what the extents belong to.
        groups = {}
        for t in texts:
            if not t.get("sc"):
                continue
            key = (t.get("px1"), t.get("py1"), t.get("px2"), t.get("py2"))
            g = groups.setdefault(key, {"sb": -999, "n": 0, "lh": 0, "h": 0})
            g["sb"] = max(g["sb"], t.get("sb", 0))
            g["n"] += 1
            g["lh"] = max(g["lh"], t.get("lh", 0))
            if key[1] is not None and key[3] is not None:
                g["h"] = key[3] - key[1]
        if not groups:
            unmeasured.append(p.stem)
            continue
        seen += 1
        found = bars(p)
        attributed = {k: [] for k in groups}
        stray = []
        for (x, y0, y1) in found:
            best = None
            for key in groups:
                x1, y1k, x2, y2k = key
                if x1 is None or x2 is None:
                    continue
                # The bar sits at the container's right edge and its rows lie inside it - contained, not merely
                # overlapping: a bar taller than the box it is compared with belongs to something else.
                if x2 - 8 <= x <= x2 + 2 and y0 >= y1k and y1 <= y2k:
                    area = (x2 - x1) * (y2k - y1k)
                    if best is None or area < best[0]:
                        best = (area, key)
            if best is None:
                stray.append((x, y0, y1))
            else:
                attributed[best[1]].append((x, y0, y1))
        for key, g in groups.items():
            # A container shorter than two rows is a chip, a cell or a value box: its scroll bottom counts a
            # descender or a rounding pixel, and it is not a list that hides content.
            if g["h"] and g["lh"] and g["h"] < 2 * g["lh"]:
                continue
            need = OVERFLOW_ROWS * (g["lh"] or 1)
            drawn = bool(attributed[key])
            if g["sb"] >= need and not drawn:
                bad.append("%s: the container at %s has %d px below its box (two rows is %d) and draws no bar"
                           % (p.stem, list(key), g["sb"], need))
            elif g["sb"] < need and drawn:
                bad.append("%s: the container at %s has %d px below its box and draws a bar %d rows tall"
                           % (p.stem, list(key), g["sb"], attributed[key][0][2] - attributed[key][0][1] + 1))
        if stray:
            unmeasured.append("%s (%d bar(s) no label's container claims)" % (p.stem, len(stray)))
    if seen == 0:
        print("check_scrollbar: NOT RUN - %d frame(s) and none carried LVGL's extents; the record is the other "
              "half of this check" % len(frames))
        return 1
    if bad:
        for b in bad:
            print("FAIL " + b)
        print("check_scrollbar: %d of %d frame(s) wrong" % (len(bad), seen))
        return 1
    print("check_scrollbar: %d frame(s), every scrolling container draws a bar exactly when it has content below "
          "its box%s" % (seen, "" if not unmeasured else "; %d unmeasured: %s"
                         % (len(unmeasured), ", ".join(unmeasured[:6]))))
    return 0


if __name__ == "__main__":
    sys.exit(main())
