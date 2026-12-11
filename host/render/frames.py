#!/usr/bin/env python3
"""PPM -> native PNG and 4x integer nearest-neighbour PNG, then prove the pixels are the same ones."""
import sys
from PIL import Image

src, native, big = sys.argv[1], sys.argv[2], sys.argv[3]
a = Image.open(src)
a.load()
assert a.mode == "RGB", a.mode
a.save(native, format="PNG", optimize=False, compress_level=9)
n = Image.open(native)
n.load()
same = list(a.getdata()) == list(n.getdata())
print("native", n.mode, n.size, "info", n.info, "pixels identical", same)
up = a.resize((a.width * 4, a.height * 4), Image.NEAREST)
up.save(big, format="PNG", optimize=False, compress_level=9)
b = Image.open(big)
b.load()
# every 4x4 block must be one colour, and the top-left of each block the source pixel
ok = True
sp = a.load()
bp = b.load()
for y in range(a.height):
    for x in range(a.width):
        c = sp[x, y]
        for dy in range(4):
            for dx in range(4):
                if bp[x * 4 + dx, y * 4 + dy] != c:
                    ok = False
print("4x", b.mode, b.size, "every 4x4 block is its source pixel", ok)
print("palette check: BG #080B09 %s, strip #050605 %s, BG2 #0C0F0D %s, accent #B0FC3A %s" % tuple(
    "#%02X%02X%02X" % c in [("#%02X%02X%02X" % p) for p in set(a.getdata())]
    for c in [(8, 11, 9), (5, 6, 5), (12, 15, 13), (176, 252, 58)]))
