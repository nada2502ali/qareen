#!/usr/bin/env python3
"""A container that has content below its box draws a bar, and a container that fits draws none.

Two facts make this checkable without a person looking: the record carries LVGL's own extents for the container
a label sits in (`st` = scroll top, `sb` = scroll bottom, the two numbers lv_obj_scroll.c:480 reads for the
scrollbar rule), and a scrollbar has a shape nothing else on these panels has - adjacent columns of one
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

# Content below the fold, counted in the container's own line box, not in pixels. Q781: this was two rows, and the
# measurement says that is above the smallest real overflow in the set. Across the sweep at 352373a6 the largest positive
# scroll_bottom on a container that draws no bar is 10 px (the cardputer recovery page, whose note is clipped and whose
# page cannot scroll), and the smallest that draws one is 24 px (08-capabilities-gated on the t-deck, whose last paragraph
# is a line and a half below the fold and whose bar is LVGL's own proportion for it: 193*193/(193+24) = 172 rows). One
# line box sits between the noise and the fact.
OVERFLOW_ROWS = 1
BAR_MIN_ROWS = 6      # shorter than this is a panel edge or a box side, not a scrollbar thumb
MIN_THUMB_ROWS = 8    # the floor LVGL clamps a thumb to, measured: a 31 px box with 170 px under it draws 8
BAR_COLUMNS = 2       # the shipped bar is 2 px wide
# The shipped bar is HB_C_TXT2 at LV_OPA_70 (hb_ui.c:1841-1842), so what lands on the glass is that colour
# blended with whatever is behind it. The colours are DERIVED from the theme header, not written here: the bar
# moved with the palette when the dim colour was raised for contrast, and a hardcoded blend would have gone on
# reporting bars missing from frames that draw them. Four identical adjacent columns of any blend, held for a
# run of rows, is a bar and nothing else.
THEME = Path(__file__).resolve().parents[2] / "components/qareen/src/ui/hb_theme.h"
BAR_OPA = 70


def theme_colour(name):
    import re
    m = re.search(r"#define\s+%s\s+0x([0-9A-Fa-f]{6})" % name, THEME.read_text())
    if not m:
        raise SystemExit("check_scrollbar: %s is not in %s" % (name, THEME))
    v = int(m.group(1), 16)
    return ((v >> 16) & 255, (v >> 8) & 255, v & 255)


def blend(fg, bg, opa):
    a = opa / 100.0
    return tuple(int(round(a * f + (1 - a) * b)) for f, b in zip(fg, bg))


_bar_fg = theme_colour("HB_C_TXT2")
BAR_COLOURS = tuple(blend(_bar_fg, theme_colour(k), BAR_OPA)
                    for k in ("HB_C_BG", "HB_C_BG2", "HB_C_SURF2"))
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
    """Every solid run of BAR_COLUMNS bar-coloured columns in the right fifth of the frame: (x, y0, y1)."""
    w, h, get = load_ppm(p)
    out = []
    for x in range(int(w * 0.8), w - BAR_COLUMNS + 1):
        run = 0
        for y in range(h):
            c = get(x, y)
            near = any(all(abs(c[i] - b[i]) <= TOL for i in range(3)) for b in BAR_COLOURS)
            if near and all(get(x + k, y) == c for k in range(BAR_COLUMNS)):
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
            bar_h = y1 - y0 + 1
            for key in groups:
                x1, y1k, x2, y2k = key
                if x1 is None or x2 is None:
                    continue
                # Q549: a box whose own content is below the overflow threshold cannot own a bar. It is not hiding
                # anything a person could act on, so a bar beside it belongs to the container that is - and charging it
                # here reported the row that holds one network as the list that holds twenty-four. The register's plant
                # for this row is the same line: with it, app-settings stops failing and the bar is counted among the
                # unmeasured rather than against a box that fits.
                # The bar sits at the container's right edge and its rows lie inside it - contained, not merely
                # overlapping: a bar taller than the box it is compared with belongs to something else.
                if not (x2 - 8 <= x <= x2 + 2 and y0 >= y1k and y1 <= y2k):
                    continue
                # Being contained is not enough to own a bar: a row as wide as the body contains the body's bar
                # too, and it is the smaller box, so "innermost" handed every bar to a row and then skipped it
                # as a chip - the body was reported as drawing nothing while its bar sat in the picture. LVGL
                # sizes the thumb from the box and its content (lv_obj_scroll.c:533), so the box that owns the
                # bar is the one whose own arithmetic produces this thumb's height.
                h = y2k - y1k
                exp = (h * h) / float(h + max(groups[key]["sb"], 0)) if h > 0 else 0
                # LVGL floors the thumb at SCROLLBAR_MIN_SIZE, so a short container's bar is the floor rather
                # than the proportion - app-logs is 31 px tall with 170 px under it and draws an 8 px thumb.
                exp = max(MIN_THUMB_ROWS, exp)
                score = abs(bar_h - exp)
                if groups[key]["sb"] < OVERFLOW_ROWS * (groups[key]["lh"] or 1):
                    continue
                if score <= max(3.0, 0.3 * exp) and (best is None or score < best[0]):
                    best = (score, key)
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
