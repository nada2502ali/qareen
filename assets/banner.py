#!/usr/bin/env python3
"""Fit the delivered artwork into the two derived images.

The banner (assets/banner.png) is the owner's own artwork, delivered as a file.
Nothing here draws it, recolours it, or edits it: this script only fits that
image into GitHub's 1280x640 social preview, which is a 2:1 frame.

The artwork is 1600x533, which is 3:1, so it cannot fill a 2:1 frame without
either padding or cropping:

  pad   (default) the whole artwork, scaled once to the frame's width, with the
        artwork's own background colour above and below it. Nothing is cut.
  crop  the artwork scaled to the frame's height and cropped to 1280 wide. That
        fills the frame, and it cuts the ghost, which sits in the left quarter.

Pad is the default for that reason. Both are one high-quality resample of the
delivered file, with no other change.

    python3 assets/banner.py                            # assets/social-preview.png
    python3 assets/banner.py --out /tmp/preview.png
    python3 assets/banner.py --fit crop --out /tmp/crop.png
    python3 assets/banner.py --icon                     # site/assets/icon-180.png

The icon is the small mark, not a crop of the banner: site/assets/mark.png is
already the delivered identity reduced to 170x264 and cropped to the artwork,
so it is scaled once to the icon's height and centred on the sheet's ground.
The banner's glowing ghost does not read at 16 px; this one does.
"""

import argparse
import os

from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
BANNER = os.path.join(HERE, "banner.png")
PREVIEW = os.path.join(HERE, "social-preview.png")
MARK = os.path.join(HERE, "..", "site", "assets", "mark.png")
ICON = os.path.join(HERE, "..", "site", "assets", "icon-180.png")

SIZE = (1280, 640)


def ground_of(img):
    """The artwork's own background, sampled from its corners, so the padding
    is the picture's colour and not an invented one."""
    w, h = img.size
    pts = [(2, 2), (w - 3, 2), (2, h - 3), (w - 3, h - 3)]
    return tuple(sorted(img.getpixel(p)[i] for p in pts)[len(pts) // 2] for i in range(3))


def build_icon(out, size):
    """The small mark on a square, for the tab and the touch icon."""
    mark = Image.open(MARK).convert("RGB")
    w, h = mark.size
    art_h = round(size * 0.86)          # a margin, so the ghost does not touch the edge
    scale = art_h / h
    fitted = mark.resize((max(1, round(w * scale)), art_h), Image.LANCZOS)
    frame = Image.new("RGB", (size, size), (0x0A, 0x0C, 0x09))
    frame.paste(fitted, ((size - fitted.width) // 2, (size - art_h) // 2))
    frame.save(out, "PNG", optimize=True)
    print("%s: %dx%d from %dx%d mark, scaled once, on the sheet's ground" %
          (out, size, size, w, h))


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=None)
    ap.add_argument("--banner", default=BANNER)
    ap.add_argument("--fit", default="pad", choices=["pad", "crop"])
    ap.add_argument("--size", default="%dx%d" % SIZE)
    ap.add_argument("--icon", action="store_true")
    args = ap.parse_args(argv[1:])

    if args.icon:
        build_icon(args.out or ICON, 180)
        return
    if args.out is None:
        args.out = PREVIEW

    fw, fh = (int(v) for v in args.size.lower().split("x"))
    art = Image.open(args.banner).convert("RGB")
    aw, ah = art.size

    if args.fit == "pad":
        scale = min(fw / aw, fh / ah)
        nw, nh = round(aw * scale), round(ah * scale)
        fitted = art.resize((nw, nh), Image.LANCZOS)
        frame = Image.new("RGB", (fw, fh), ground_of(art))
        frame.paste(fitted, ((fw - nw) // 2, (fh - nh) // 2))
        note = "padded with the artwork's own ground %s, %d px above and below" % (
            "#%02X%02X%02X" % ground_of(art), (fh - nh) // 2)
    else:
        scale = max(fw / aw, fh / ah)
        nw, nh = round(aw * scale), round(ah * scale)
        scaled = art.resize((nw, nh), Image.LANCZOS)
        left = (nw - fw) // 2
        top = (nh - fh) // 2
        frame = scaled.crop((left, top, left + fw, top + fh))
        note = "cropped %d px of width, %d px from each side" % (nw - fw, left)

    frame.save(args.out, "PNG", optimize=True)
    print("%s: %dx%d from %dx%d artwork, %s" % (args.out, fw, fh, aw, ah, note))


if __name__ == "__main__":
    import sys
    main(sys.argv)
