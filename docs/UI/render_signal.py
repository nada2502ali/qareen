"""Render direction C and the boot intro across the size classes."""
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.join(HERE, "lib"))
sys.path.insert(0, HERE)

from hbfont import Canvas  # noqa: E402
from signal import Signal, Intro, PAPER  # noqa: E402

SIZES = [(240, 135), (320, 240), (170, 320), (480, 320), (800, 480), (1024, 600)]
OUT = os.path.join(HERE, "renders", "signal")

STORY = [("1-mark", dict(stage="mark")),
         ("2-board", dict(stage="board", done=1)),
         ("3-selftest", dict(stage="selftest", done=3)),
         ("4-ready", dict(stage="ready", done=6)),
         ("5-fail", dict(stage="fail", done=3, fail=3))]


def main():
    made = 0
    sig, intro = Signal(), Intro()
    for w, h in SIZES:
        for screen in ("launcher", "scan", "watchdog", "dialog"):
            c = Canvas(w, h, PAPER)
            getattr(sig, screen)(c, w, h)
            c.save(os.path.join(OUT, f"{screen}-{w}x{h}.png"), 1)
            c.save(os.path.join(OUT, f"{screen}-{w}x{h}@3x.png"), 3)
            made += 2
    for w, h in [(240, 135), (320, 240), (800, 480)]:
        for name, kw in STORY:
            c = Canvas(w, h, PAPER)
            intro.frame(c, w, h, **kw)
            c.save(os.path.join(OUT, f"intro-{name}-{w}x{h}.png"), 1)
            c.save(os.path.join(OUT, f"intro-{name}-{w}x{h}@3x.png"), 3)
            made += 2
    print(made, "files")


if __name__ == "__main__":
    main()
