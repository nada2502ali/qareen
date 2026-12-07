"""Pixel-exact drawing surface for the Qareen design system.

No antialiasing anywhere: 1-bit BDF bitmap fonts, 1-bit icons, 1px rules.
Every primitive here maps to one call the on-device theme makes
(canvas_draw_hline, canvas_draw_str, ...). Nothing is scaled or smoothed.
"""
import os
from PIL import Image

FONT_DIR = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "fonts")


class BitmapFont:
    """A fixed-cell 1-bit font parsed straight out of a BDF file."""

    def __init__(self, path):
        self.path = path
        self.name = os.path.basename(path).replace(".bdf", "")
        self.glyphs = {}
        self.ascent = None
        self.descent = None
        self.fbb = None
        with open(path, "r", errors="replace") as fh:
            lines = fh.read().splitlines()
        i = 0
        while i < len(lines):
            ln = lines[i]
            if ln.startswith("FONTBOUNDINGBOX"):
                self.fbb = tuple(int(v) for v in ln.split()[1:5])
            elif ln.startswith("FONT_ASCENT"):
                self.ascent = int(ln.split()[1])
            elif ln.startswith("FONT_DESCENT"):
                self.descent = int(ln.split()[1])
            elif ln.startswith("STARTCHAR"):
                enc, bbx, dw, rows = None, None, None, []
                i += 1
                while i < len(lines) and not lines[i].startswith("ENDCHAR"):
                    l2 = lines[i]
                    if l2.startswith("ENCODING"):
                        enc = int(l2.split()[1])
                    elif l2.startswith("DWIDTH"):
                        dw = int(l2.split()[1])
                    elif l2.startswith("BBX"):
                        bbx = tuple(int(v) for v in l2.split()[1:5])
                    elif l2.startswith("BITMAP"):
                        i += 1
                        while i < len(lines) and not lines[i].startswith("ENDCHAR"):
                            rows.append(lines[i].strip())
                            i += 1
                        break
                    i += 1
                if enc is not None and enc >= 0 and bbx:
                    w, h, xo, yo = bbx
                    bits = []
                    for r in rows[:h]:
                        v = int(r, 16) if r else 0
                        # BDF pads each row on the right to a nibble boundary, so
                        # column 0 is the most significant bit of the padded row.
                        pad = 4 * len(r) if r else 4
                        bits.append(tuple((v >> (pad - 1 - c)) & 1 for c in range(w)))
                    while len(bits) < h:
                        bits.append(tuple(0 for _ in range(w)))
                    self.glyphs[enc] = (w, h, xo, yo, bits, dw or w)
            i += 1
        if self.ascent is None:
            self.ascent = self.fbb[1] + self.fbb[3]
        if self.descent is None:
            self.descent = -self.fbb[3]
        self.cell_h = self.ascent + self.descent
        # fixed-cell fonts: advance is the widest DWIDTH
        widths = {g[5] for g in self.glyphs.values()}
        self.advance = max(widths) if widths else self.fbb[0]

    def text_width(self, s, spacing=0):
        return len(s) * (self.advance + spacing) - (spacing if s else 0)

    def get(self, ch):
        return self.glyphs.get(ord(ch)) or self.glyphs.get(ord("?"))


_CACHE = {}


def font(name):
    if name not in _CACHE:
        _CACHE[name] = BitmapFont(os.path.join(FONT_DIR, name + ".bdf"))
    return _CACHE[name]


# The type scale of the design system. Spleen, BSD-2-Clause (see fonts/LICENSE).
T5 = "spleen-5x8"     # meta, labels, dot leaders
T6 = "spleen-6x12"    # body
T8 = "spleen-8x16"    # titles, list emphasis
T12 = "spleen-12x24"  # readouts
T16 = "spleen-16x32"  # readouts and titles on L panels
T32 = "spleen-32x64"  # the hero number on XL panels


class Canvas:
    def __init__(self, w, h, bg=(0, 0, 0)):
        self.w, self.h = w, h
        self.bg = bg
        self.img = Image.new("RGB", (w, h), bg)
        self.p = self.img.load()

    # ---- primitives -------------------------------------------------
    def set(self, x, y, c):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.p[x, y] = c

    def fill(self, x, y, w, h, c):
        x0, y0 = max(0, x), max(0, y)
        x1, y1 = min(self.w, x + w), min(self.h, y + h)
        if x1 <= x0 or y1 <= y0:
            return
        for yy in range(y0, y1):
            for xx in range(x0, x1):
                self.p[xx, yy] = c

    def rect(self, x, y, w, h, c):
        self.hline(x, y, w, c)
        self.hline(x, y + h - 1, w, c)
        self.vline(x, y, h, c)
        self.vline(x + w - 1, y, h, c)

    def hline(self, x, y, w, c):
        for xx in range(x, x + w):
            self.set(xx, y, c)

    def vline(self, x, y, h, c):
        for yy in range(y, y + h):
            self.set(x, yy, c)

    def dashed_hline(self, x, y, w, c, on=1, off=1):
        for xx in range(x, x + w):
            if ((xx - x) % (on + off)) < on:
                self.set(xx, y, c)

    def dither(self, x, y, w, h, c):
        """50% checkerboard fill: a third tone without a third colour."""
        for yy in range(y, y + h):
            for xx in range(x, x + w):
                if (xx + yy) % 2 == 0:
                    self.set(xx, yy, c)

    def dim(self, paper):
        """Halve the apparent brightness of everything drawn so far by knocking
        out every second pixel. No alpha, no grey: the panel has two tones."""
        for yy in range(0, self.h, 2):
            for xx in range(self.w):
                self.p[xx, yy] = paper

    def invert(self, x, y, w, h, ink, paper):
        """Invert a rectangle: every ink pixel becomes paper and vice versa."""
        for yy in range(max(0, y), min(self.h, y + h)):
            for xx in range(max(0, x), min(self.w, x + w)):
                self.p[xx, yy] = paper if self.p[xx, yy] == ink else ink

    # ---- type -------------------------------------------------------
    def text(self, x, y_top, s, f, c, spacing=0, limit=None):
        """Draw s with its cell box starting at y_top. Returns the x after the run."""
        fnt = f if isinstance(f, BitmapFont) else font(f)
        asc = fnt.ascent
        cx = x
        for ch in s:
            if limit is not None and cx + fnt.advance > limit:
                break
            g = fnt.get(ch)
            gw, gh, xo, yo, bits, dw = g
            top = y_top + (asc - (gh + yo))
            for ry, row in enumerate(bits):
                py = top + ry
                if py < 0 or py >= self.h:
                    continue
                for rx, bit in enumerate(row):
                    if bit:
                        self.set(cx + xo + rx, py, c)
            cx += dw + spacing
        return cx

    def text_w(self, s, f, spacing=0):
        fnt = f if isinstance(f, BitmapFont) else font(f)
        return fnt.text_width(s, spacing)

    def text_right(self, x_right, y_top, s, f, c, spacing=0):
        self.text(x_right - self.text_w(s, f, spacing), y_top, s, f, c, spacing)

    def text_center(self, x_center, y_top, s, f, c, spacing=0):
        self.text(x_center - self.text_w(s, f, spacing) // 2, y_top, s, f, c, spacing)

    def fit(self, s, f, width, spacing=0):
        """Truncate with a trailing period to fit width (no ellipsis glyph in a 5px cell)."""
        fnt = f if isinstance(f, BitmapFont) else font(f)
        if fnt.text_width(s, spacing) <= width:
            return s
        while s and fnt.text_width(s, spacing) > width:
            s = s[:-1]
        return s

    # ---- icons ------------------------------------------------------
    def icon(self, art, x, y, c, scale=1):
        for ry, row in enumerate(art):
            for rx, ch in enumerate(row):
                if ch != ".":
                    if scale == 1:
                        self.set(x + rx, y + ry, c)
                    else:
                        self.fill(x + rx * scale, y + ry * scale, scale, scale, c)

    def icon16(self, art, x, y, c):
        self.icon(art, x, y, c, 2)

    # ---- output -----------------------------------------------------
    def save(self, path, scale=1, bg=None):
        out = self.img
        if scale != 1:
            out = self.img.resize((self.w * scale, self.h * scale), Image.NEAREST)
        os.makedirs(os.path.dirname(path), exist_ok=True)
        out.save(path)
        return path
