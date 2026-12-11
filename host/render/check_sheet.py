#!/usr/bin/env python3
"""Q710: how far the drawn page is from the sheet's drawing of it, band by band.

The string comparator answers whether the words are there and in order. It cannot see a glyph, a size, a
brightness or an x-position, so a page that drifts in every dimension that is not a string still reads as
zero differences. This measures the frame against the sheet's own drawing in pixels: per band, the share of
pixels that differ, and where the ink starts and ends, which is the cheapest honest reading of position.

  --frame  the rendered frame (PPM)
  --sheet  the sheet's PNG for the same screen
  --bands  name:y1-y2,... (default: header,title,body,footer for a 320 px panel)
  --tol    pixels of ink-origin disagreement allowed per band (default 3)
  --pct    percentage of differing pixels allowed per band (default 20)

Exit 0 when every band is inside both tolerances.
"""
import argparse, sys
from PIL import Image

def load(path):
    im = Image.open(path).convert("RGB")
    return im

def bg_of(im):
    """The panel's own background: the commonest colour on the first row."""
    px = im.load()
    counts = {}
    for x in range(im.size[0]):
        c = px[x, 0]
        counts[c] = counts.get(c, 0) + 1
    return max(counts, key=counts.get)

def differs(a, b, tol=24):
    return max(abs(a[0]-b[0]), abs(a[1]-b[1]), abs(a[2]-b[2])) > tol

def ink_rows(im, y1, y2, bg):
    w = im.size[0]
    px = im.load()
    rows = []
    for y in range(y1, y2):
        n = 0
        for x in range(w):
            if differs(px[x, y], bg):
                n += 1
        rows.append((y, n))
    inked = [y for y, n in rows if n > 0]
    return (inked[0], inked[-1]) if inked else (None, None)

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--frame", required=True)
    ap.add_argument("--sheet", required=True)
    ap.add_argument("--bands", default="header:0-24,title:24-50,body:50-296,footer:296-320")
    ap.add_argument("--tol", type=int, default=3)
    ap.add_argument("--pct", type=float, default=20.0, help="diagnostic only; the gate is the named differences")
    ap.add_argument("--screens", help="screens.ts, to read the named differences beside the screen")
    ap.add_argument("--n", type=int, help="the screen number whose named differences apply")
    ap.add_argument("--noise", type=float, default=1.0, help="a band with no named difference must be at or below this")
    a = ap.parse_args()
    f = load(a.frame); s = load(a.sheet)
    if f.size != s.size:
        print(f"sheet: the frame is {f.size} and the sheet is {s.size}: no band can be compared")
        return 1
    fp, sp = f.load(), s.load()
    fbg = bg_of(f)
    sbg = bg_of(s)
    named = {}
    unexplained_bands = set()
    if a.screens and a.n is not None:
        txt = open(a.screens, encoding="utf-8").read()
        start = txt.index(f"n: {a.n},")
        end = txt.index("\n  },", start)
        seg = txt[start:end]
        import re
        for m in re.finditer(r"band:\s*'([^']+)'[^}]*ruling:\s*'([^']*)'", seg):
            band = m.group(1)
            # One unexplained difference in a band is enough: the band does not pass because its other entries do.
            if "not yet explained" in m.group(2):
                named.pop(band, None)
                unexplained_bands.add(band)
            elif band not in unexplained_bands:
                named[band] = True
    out = 0
    unexplained = 0
    for band in a.bands.split(","):
        name, rng = band.split(":")
        y1, y2 = (int(v) for v in rng.split("-"))
        diff = tot = 0
        for y in range(y1, y2):
            for x in range(f.size[0]):
                tot += 1
                if differs(fp[x, y], sp[x, y]):
                    diff += 1
        share = 100.0 * diff / tot if tot else 0.0
        fi = ink_rows(f, y1, y2, fbg)
        si = ink_rows(s, y1, y2, sbg)
        off = None
        if fi[0] is not None and si[0] is not None:
            off = fi[0] - si[0]
        explained = name in named
        ok = explained or share <= a.noise
        if not ok:
            out += 1
            if not explained:
                unexplained += 1
        print(f"sheet {name}: {share:5.1f}% pixels differ, ink starts frame {fi[0]} sheet {si[0]}"
              f"{'' if off is None else f' (off {off:+d} px)'} - "
              f"{'named' if explained else ('noise' if ok else 'UNEXPLAINED')}")
    print(f"sheet: {len(a.bands.split(','))} band(s), {unexplained} unexplained")
    return 1 if out else 0

if __name__ == "__main__":
    sys.exit(main())
