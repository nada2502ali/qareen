#!/usr/bin/env python3
"""Hold every string on a frame to a legibility floor, read from the frame itself.

Three rules, each with its reason:
  size      a string's face has a line height of at least MIN_LINE_H px. A 7 px line box (the 5 px face) is a
            five-pixel-tall x-height: on the panels this runs on it is the blur the operator complained about.
  contrast  the string's ink against its own background is at least MIN_CONTRAST:1 (WCAG's AA floor for small
            text), measured on the pixels inside the string's box, not from the palette the code asked for.
  cut       no string is ellipsised or cut by its box. A name the panel dots out is a name nobody can read.

Named exceptions, stated on every run and never silent:
  size      the approved layout holds only in the sheet's 4.2 to 4.6 px type (the 5 px face, a 7 px line box).
            Enlarging it changes the layout the operator approved, so the strings below the floor are RECORDED per
            board with their count and face, and the check keeps failing for any string that is below the floor
            in a face that is NOT the recorded one (a 4 px line box, say), and for any growth in the count.
  contrast  a string with no letter or digit in it ("--", "--:--": the no-value placeholders) is drawn in strokes
            one pixel thick that the face lands across two pixel rows, so its ink reaches about a third of the
            colour. It is recorded with the measured ratio, not judged.
Usage: check_text.py [--board ID] FRAME.layout [FRAME.layout ...]   (the .ppm beside each is read for contrast)"""
import json
import sys
from collections import Counter
from pathlib import Path

MIN_LINE_H = 9
MIN_CONTRAST = 4.5
# Recorded: board -> (face line box that is below the floor, most strings allowed in it). Counted per frame.
# The numbers are what the frames hold today; the list can only shrink.
SIZE_EXCEPTION_LINE_H = 7
SIZE_EXCEPTION_MAX = {"t-embed-cc1101": 15, "t-embed": 15, "t-display-s3": 15, "t-deck": 14, "cardputer": 14}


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


def check(layout, board=None):
    lay = json.load(open(layout))
    name = layout.rsplit("/", 1)[-1]
    w, h, px = load_ppm(layout[:-len(".layout")] + ".ppm")
    fails = []
    notes = []
    below = []
    for t in lay["texts"]:
        # Q851: the record now carries containers as well as labels, and a container has no text to set in a face.
        # This check is about the strings on the glass, so it reads the entries that have one.
        if t.get("o"):
            continue
        if not t.get("v"):
            continue
        s = t["t"]
        if t["lh"] < MIN_LINE_H:
            if board in SIZE_EXCEPTION_MAX and t["lh"] == SIZE_EXCEPTION_LINE_H:
                below.append(s[:28])
            else:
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
        if r < MIN_CONTRAST and not any(ch.isalnum() for ch in s):
            notes.append('named exception: placeholder "%s" reaches %.1f:1 (stroke one pixel thick)' % (s, r))
        elif r < MIN_CONTRAST:
            fails.append('"%s" has contrast %.1f:1 (%s on %s, floor %.1f)' % (s[:28], r, ink, bg, MIN_CONTRAST))
    if below:
        notes.append("named exception: %d string(s) in the %d px line box (floor %d), recorded for %s"
                     % (len(below), SIZE_EXCEPTION_LINE_H, MIN_LINE_H, board))
        if len(below) > SIZE_EXCEPTION_MAX[board]:
            fails.append("%d strings below the size floor, the record allows %d" % (len(below), SIZE_EXCEPTION_MAX[board]))
    return name, fails, notes


if __name__ == "__main__":
    bad = 0
    args = sys.argv[1:]
    board = None
    if args[:1] == ["--board"]:
        board, args = args[1], args[2:]
    for p in args:
        n, f, notes = check(p, board)
        for line in notes:
            print("note %s: %s" % (n, line))
        for line in f:
            print("FAIL %s: %s" % (n, line))
        bad += bool(f)
        if not f:
            print("ok %s: every string is legible" % n)
    sys.exit(1 if bad else 0)
