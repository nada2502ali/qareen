#!/usr/bin/env python3
"""Hold every string on a frame to a legibility floor, read from the frame itself.

Three rules, each with its reason:
  size      a string's face has a line height of at least MIN_LINE_H px. A 7 px line box (the 5 px face) is a
            five-pixel-tall x-height: on the panels this runs on it is the blur the operator complained about.
  contrast  the string's ink against its own background is at least MIN_CONTRAST:1 (WCAG's AA floor for small
            text), measured on the pixels inside the string's box, not from the palette the code asked for.
  cut       no string is ellipsised or cut by its box. A name the panel dots out is a name nobody can read.
Usage: check_text.py FRAME.layout [FRAME.layout ...]   (the .ppm beside each is read for contrast)"""
import json
import sys
from collections import Counter
from pathlib import Path

MIN_LINE_H = 9
MIN_CONTRAST = 4.5


def lin(c):
    c /= 255.0
    return c / 12.92 if c <= 0.03928 else ((c + 0.055) / 1.055) ** 2.4


def lum(p):
    return 0.2126 * lin(p[0]) + 0.7152 * lin(p[1]) + 0.0722 * lin(p[2])


def ratio(a, b):
    la, lb = lum(a), lum(b)
    if la < lb:
        la, lb = lb, la
    return (la + 0.05) / (lb + 0.05)


def load_ppm(path):
    magic, dim, depth, px = Path(path).read_bytes().split(b"\n", 3)
    w, h = map(int, dim.split())
    return w, h, px


def check(layout):
    lay = json.load(open(layout))
    name = layout.rsplit("/", 1)[-1]
    w, h, px = load_ppm(layout[:-len(".layout")] + ".ppm")
    fails = []
    for t in lay["texts"]:
        if not t.get("v"):
            continue
        s = t["t"]
        if t["lh"] < MIN_LINE_H:
            fails.append('"%s" is set in a face with a %d px line box (floor %d)' % (s[:28], t["lh"], MIN_LINE_H))
        if t["tr"]:
            fails.append('"%s" is cut by its box (%d px of text in %d)' % (s[:28], t["tw"], t["x2"] - t["x1"]))
        x1, y1 = max(t["x1"], 0), max(t["y1"], 0)
        x2, y2 = min(t["x2"], w - 1), min(t["y2"], h - 1)
        # only the lines the string occupies: the box can be taller than its text
        y2 = min(y2, y1 + t["lh"])
        cnt = Counter()
        for y in range(y1, y2 + 1):
            for x in range(x1, min(x2, x1 + t["tw"] + 1) + 1):
                o = 3 * (y * w + x)
                cnt[tuple(px[o:o + 3])] += 1
        if len(cnt) < 2:
            continue
        bg = cnt.most_common(1)[0][0]
        ink = max(cnt, key=lambda c: abs(lum(c) - lum(bg)))
        r = ratio(ink, bg)
        if r < MIN_CONTRAST:
            fails.append('"%s" has contrast %.1f:1 (%s on %s, floor %.1f)' % (s[:28], r, ink, bg, MIN_CONTRAST))
    return name, fails


if __name__ == "__main__":
    bad = 0
    for p in sys.argv[1:]:
        n, f = check(p)
        for line in f:
            print("FAIL %s: %s" % (n, line))
        bad += bool(f)
        if not f:
            print("ok %s: every string is legible" % n)
    sys.exit(1 if bad else 0)
