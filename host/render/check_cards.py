#!/usr/bin/env python3
"""A launcher card is legible only if its glyph, its name and its line do not lie on one another and
all sit inside the card. Reads the boxes the renderer measured on the glass (lv coordinates of the
drawn objects), for every board's 01-launcher frame."""
import json
import sys


def hit(a, b):
    return not (a[2] < b[0] or b[2] < a[0] or a[3] < b[1] or b[3] < a[1])


def inside(a, c):
    return a[0] >= c[0] and a[1] >= c[1] and a[2] <= c[2] and a[3] <= c[3]


def check(path):
    lay = json.load(open(path))
    fails = []
    cards = lay.get("cards", [])
    if not cards:
        fails.append("the layout record lists no cards")
    for i, c in enumerate(cards):
        parts = [k for k in ("icon", "name", "line") if k in c]
        for a in range(len(parts)):
            if not inside(c[parts[a]], c["card"]):
                fails.append("card %d: the %s box %s leaves its card %s" % (i, parts[a], c[parts[a]], c["card"]))
            for b in range(a + 1, len(parts)):
                if hit(c[parts[a]], c[parts[b]]):
                    fails.append("card %d: the %s box %s lies on the %s box %s"
                                 % (i, parts[a], c[parts[a]], parts[b], c[parts[b]]))
    for f in fails:
        print("FAIL %s: %s" % (path.rsplit("/", 1)[-1], f))
    if not fails:
        print("ok %s: %d cards, no glyph over text" % (path.rsplit("/", 1)[-1], len(cards)))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(max(check(p) for p in sys.argv[1:]))
