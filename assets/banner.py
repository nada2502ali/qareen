#!/usr/bin/env python3
"""Draw the Qareen banner around the ghost, the firmware's own mark.

The mark is not redrawn, cropped, recoloured or simplified here. It is the PNG
delivered as the identity (assets/mark.png, 1200x1320), placed whole: the whole
canvas is resampled once with a high-quality filter to the height the frame
allows, then positioned so the artwork's own bounding box lands where the
layout wants it. The mark's ground is #0A0C09, which is the banner's ground, so
it sits on the page with no seam and no colour edit.

Integer scaling is not possible for this artwork: at 1x it is 1115 px of
artwork tall, taller than every frame it goes in, so the one resample is a
reduction.

Colours are the sheet's three and nothing else: ground 0A0C09, ink EDF2E8,
accent B6FF2E. The accent is used once per image, on one element only.

Type is DejaVu Sans Mono, the closest available stand-in for the monospace the
sheet's device screens are drawn in.

    python3 assets/banner.py assets/banner.png
    python3 assets/banner.py assets/social-preview.png --size 1280x640 --variant a
    python3 assets/banner.py /tmp/c-1280x640.png --size 1280x640 --variant c
"""

import argparse
import os

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))

GROUND = (0x0A, 0x0C, 0x09)
INK = (0xED, 0xF2, 0xE8)
DIM = (0x6F, 0x7A, 0x68)
ACCENT = (0xB6, 0xFF, 0x2E)

MONO_BOLD = "/usr/share/fonts/truetype/dejavu/DejaVuSansMono-Bold.ttf"

WORD = "QAREEN"
LINE = "PORTABLE SECURITY PLATFORM"


def artwork_box(mark):
    """The mark's own bounding box inside its canvas, so the layout is measured
    from the artwork and not from the canvas margin."""
    rgb = mark.convert("RGB")
    w, h = rgb.size
    px = rgb.load()
    ground = px[0, 0]
    xs, ys = [], []
    for y in range(h):
        for x in range(w):
            c = px[x, y]
            if max(abs(c[0] - ground[0]), abs(c[1] - ground[1]), abs(c[2] - ground[2])) > 12:
                xs.append(x)
                ys.append(y)
    return (min(xs), min(ys), max(xs) + 1, max(ys) + 1)


def spaced(d, xy, text, fnt, fill, tracking):
    x, y = xy
    for ch in text:
        d.text((x, y), ch, font=fnt, fill=fill)
        x += d.textlength(ch, font=fnt) + tracking
    return x - tracking


def spaced_width(d, text, fnt, tracking):
    return sum(d.textlength(c, font=fnt) for c in text) + tracking * (len(text) - 1)


def place(img, mark, box, target_h, cx, top):
    """Resample the mark's whole canvas once so its artwork is target_h tall,
    then paste it so the artwork's box is centred on cx with its top at `top`.
    Returns the artwork's drawn size."""
    aw, ah = box[2] - box[0], box[3] - box[1]
    s = target_h / ah
    cw, ch = round(mark.width * s), round(mark.height * s)
    scaled = mark.convert("RGB").resize((cw, ch), Image.LANCZOS)
    bx0, by0 = box[0] * s, box[1] * s
    bw, bh = aw * s, ah * s
    img.paste(scaled, (round(cx - bx0 - bw / 2), round(top - by0)))
    return bw, bh


def variant_a(img, d, w, h, mark, box):
    """The device head: ghost in the head position, the word tracked wide beside
    it, one hairline under the row and one monospace line below it."""
    gh = round(h * 0.53)
    left = round(w * 0.094)
    gtop = round(h * 0.14)
    gw, gh = place(img, mark, box, gh, left + gh * 0.645 / 2, gtop)
    size = round(h * 0.172)
    fnt = ImageFont.truetype(MONO_BOLD, size)
    trk = round(size * 0.50)
    ww = spaced_width(d, WORD, fnt, trk)
    wy = round(gtop + gh * 0.20)
    wx = round(left + gw + w * 0.075)
    if wx + ww > w - round(w * 0.06):
        raise SystemExit("variant a: the word runs past the frame")
    spaced(d, (wx, wy), WORD, fnt, INK, trk)
    rule_y = round(gtop + gh + h * 0.085)
    d.line([(left, rule_y), (w - left, rule_y)], fill=ACCENT, width=max(2, round(h * 0.004)))
    lfnt = ImageFont.truetype(MONO_BOLD, max(12, round(h * 0.047)))
    ltrk = round(lfnt.size * 0.26)
    spaced(d, (left, rule_y + round(h * 0.05)), LINE, lfnt, DIM, ltrk)


def variant_b(img, d, w, h, mark, box):
    """The lockup: the artwork above, the word beneath, ink only."""
    gh = round(h * 0.60)
    gtop = round(h * 0.07)
    place(img, mark, box, gh, round(w * 0.5), gtop)
    size = round(h * 0.135)
    fnt = ImageFont.truetype(MONO_BOLD, size)
    trk = round(size * 0.50)
    ww = spaced_width(d, WORD, fnt, trk)
    top = round(gtop + gh + h * 0.05)
    if top + size > h - round(h * 0.03):
        raise SystemExit("variant b: the stack does not fit the frame")
    spaced(d, (round(w / 2 - ww / 2), top), WORD, fnt, INK, trk)


def variant_c(img, d, w, h, mark, box):
    """The mark, as large as the frame allows, with the name as a caption in the
    one accent."""
    gh = round(h * 0.74)
    gtop = round(h * 0.055)
    place(img, mark, box, gh, round(w * 0.5), gtop)
    size = round(h * 0.075)
    fnt = ImageFont.truetype(MONO_BOLD, size)
    trk = round(size * 0.60)
    ww = spaced_width(d, WORD, fnt, trk)
    top = round(gtop + gh + h * 0.06)
    if top + size > h - round(h * 0.03):
        raise SystemExit("variant c: the caption does not fit the frame")
    spaced(d, (round(w / 2 - ww / 2), top), WORD, fnt, ACCENT, trk)


VARIANTS = {"a": variant_a, "b": variant_b, "c": variant_c}


def main(argv):
    ap = argparse.ArgumentParser()
    ap.add_argument("out")
    ap.add_argument("--variant", default="a", choices=sorted(VARIANTS))
    ap.add_argument("--size", default="1600x400")
    ap.add_argument("--mark", default=os.path.join(HERE, "mark.png"))
    args = ap.parse_args(argv[1:])

    w, h = (int(v) for v in args.size.lower().split("x"))
    mark = Image.open(args.mark).convert("RGB")
    box = artwork_box(mark)
    img = Image.new("RGB", (w, h), GROUND)
    VARIANTS[args.variant](img, ImageDraw.Draw(img), w, h, mark, box)
    img.save(args.out, "PNG", optimize=True)
    print("%s: %dx%d variant %s; mark artwork %dx%d px of its %dx%d canvas, "
          "resampled once, no recolour" %
          (args.out, w, h, args.variant, box[2] - box[0], box[3] - box[1],
           mark.width, mark.height))


if __name__ == "__main__":
    import sys
    main(sys.argv)
