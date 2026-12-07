"""Render every direction at every target panel size.

Output: renders/<dir>/<screen>-<w>x<h>.png (1x, the real pixels) and
renders/<dir>/<screen>-<w>x<h>@3x.png (nearest-neighbour, for looking at).
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib"))
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))

from hbfont import Canvas  # noqa: E402
from directions import DIRECTIONS, SCREENS  # noqa: E402

SIZES = [(240, 135), (320, 240), (170, 320)]  # Cardputer / T-Deck / T-Embed portrait
OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)), "renders")


def main(only=None):
    made = []
    for key, d, _label in DIRECTIONS:
        if only and key not in only:
            continue
        for w, h in SIZES:
            screens = SCREENS if w >= 200 else ["launcher"]
            for screen in screens:
                c = Canvas(w, h, d.PAPER)
                getattr(d, screen)(c, w, h)
                base = os.path.join(OUT, key, f"{screen}-{w}x{h}")
                made.append(c.save(base + ".png", 1))
                made.append(c.save(base + "@3x.png", 3))
    print(f"{len(made)} files")
    for m in made:
        if "@3x" not in m:
            print(m)


if __name__ == "__main__":
    main(sys.argv[1:] or None)
