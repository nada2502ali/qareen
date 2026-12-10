#!/usr/bin/env python3
"""Hold the status strip to the frame's pixels, not to the object tree."""
import sys

from PIL import Image

STRIP_H = 13
BAR_BG = (5, 6, 5)
SCREEN_BG = (8, 11, 9)
ACCENT = (176, 252, 58)
SHELL = (89, 97, 79)


def near(p, q, tol=24):
    return all(abs(a - b) <= tol for a, b in zip(p, q))


# The pages that legitimately draw no strip, and why. This list lives here, outside the frame,
# because a frame that declared its own expectation could silence the check - and the record is
# written by the same code path that drew the frame. The launcher is NOT on this list and never may
# be: a launcher without a status bar is not a design choice, it is the bug this check exists for.
STRIPLESS = [
    ("00-intro", "the start-up page covers the whole panel; it is the one scene with no chrome"),
    ("recovery", "the recovery page covers the whole panel by design"),
    ("lock", "the lock overlay covers the whole panel while it is up"),
]


def draws_strip(name):
    for prefix, _why in STRIPLESS:
        if name.startswith(prefix):
            return False
    return True


def check(path):
    name = path.rsplit("/", 1)[-1]
    if not draws_strip(name):
        print("skip %s: %s" % (name, [w for p, w in STRIPLESS if name.startswith(p)][0]))
        return 0
    im = Image.open(path).convert("RGB")
    px = im.load()
    w, h = im.size
    fails = []
    band = [(x, y) for y in range(STRIP_H) for x in range(w)]
    bar = sum(1 for x, y in band if near(px[x, y], BAR_BG, 6))
    screen = sum(1 for x, y in band if near(px[x, y], SCREEN_BG, 3))
    if bar < w * 0.5:
        fails.append("the strip's own band is %d of %d pixels - the top %d rows are not the strip"
                     % (bar, w * STRIP_H, STRIP_H))
    if screen > w * 0.5:
        fails.append("the panel's background shows through %d pixels of the strip's band" % screen)
    dot = any(near(px[x, y], ACCENT, 40) or near(px[x, y], (58, 66, 56), 40)
              for x in range(3, 10) for y in range(2, 10))
    if not dot:
        fails.append("no scope dot at the strip's left end (x 3-10, y 2-10)")
    accent = sum(1 for x in range(w // 2, w) for y in range(STRIP_H) if near(px[x, y], ACCENT, 40))
    if accent < 40:
        fails.append("the badge's accent fill is %d pixels in the right half - the badge is not drawn" % accent)
    shell = any(near(px[x, y], SHELL, 30) for x in range(w - 40, w) for y in range(STRIP_H))
    if not shell:
        fails.append("no battery shell at the strip's right end")
    for f in fails:
        print("FAIL %s: %s" % (path.rsplit("/", 1)[-1], f))
    if not fails:
        print("ok %s: the strip is on the glass (band %d/%d, accent %d)"
              % (path.rsplit("/", 1)[-1], bar, w * STRIP_H, accent))
    return 1 if fails else 0


if __name__ == "__main__":
    rc = 0
    for p in sys.argv[1:]:
        rc |= check(p)
    sys.exit(rc)
