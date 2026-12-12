#!/usr/bin/env python3
"""Hold the status strip to the frame's pixels, not to the object tree."""
import sys

from pathlib import Path

STRIP_H = 13
BAR_BG = (5, 6, 5)
SCREEN_BG = (8, 11, 9)
BADGE_FILL = (0x12, 0x17, 0x14)   # HB_C_SURF2: the caption's box, a surface rather than the accent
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
    # The renderer writes a raw P6 header with three newline-terminated lines.
    magic, dimensions, depth, pixels = Path(path).read_bytes().split(b"\n", 3)
    w, h = map(int, dimensions.split())
    if magic != b"P6" or depth != b"255" or len(pixels) != 3 * w * h or h < STRIP_H:
        raise ValueError(f"invalid renderer PPM: {path}")

    def pixel(x, y):
        offset = 3 * (y * w + x)
        return tuple(pixels[offset:offset + 3])
    fails = []
    band = [(x, y) for y in range(STRIP_H) for x in range(w)]
    bar = sum(1 for x, y in band if near(pixel(x, y), BAR_BG, 1))
    screen = sum(1 for x, y in band if near(pixel(x, y), SCREEN_BG, 1))
    if bar < w * STRIP_H * 0.55:
        fails.append("the strip's own band is %d of %d pixels - the top %d rows are not the strip"
                     % (bar, w * STRIP_H, STRIP_H))
    if screen > w * STRIP_H * 0.15:
        fails.append("the panel's background shows through %d pixels of the strip's band" % screen)
    dot = any(near(pixel(x, y), ACCENT, 40) or near(pixel(x, y), (38, 48, 41), 8)
              for x in range(3, 10) for y in range(2, 10))
    if not dot:
        fails.append("no scope dot at the strip's left end (x 3-10, y 2-10)")
    # The badge used to be a solid accent block, and this counted its fill. UI-COPY-01 made it a caption rather than the
    # loudest thing on the glass - the words stay, the block went - so the fill is no longer what "the badge is drawn"
    # means. Its word is: the caption is set in the strip's dim text, and a badge whose word is missing is not drawn
    # whatever its box is doing. Counted in the right half, where the strip puts it.
    accent = sum(1 for x in range(w // 2, w) for y in range(STRIP_H) if near(pixel(x, y), BADGE_FILL, 3))
    if accent < 40:
        fails.append("the badge's box is %d pixels in the right half - the caption is not drawn" % accent)
    shell = any(near(pixel(x, y), SHELL, 3) for x in range(w - 40, w) for y in range(STRIP_H))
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
