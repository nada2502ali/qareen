#!/usr/bin/env python3
"""Qareen pixel icon set.

One grid, one stroke weight, no antialiasing. Every icon is drawn here with
integer primitives, so a stroke is exactly one pixel at 1x, and the C table
emitted to main/ui/hb_icons_px.h is the same data the contact sheet renders.
Nothing is scaled by fractional factors: an icon is blitted at 1x or 2x only.

  python3 tools/gen_icons.py            # writes the header and the contact sheet
"""
import math
import os

W24 = H24 = 24
W16 = H16 = 16


class Grid:
    def __init__(self, w, h):
        self.w, self.h = w, h
        self.px = [[0] * w for _ in range(h)]

    def set(self, x, y):
        if 0 <= x < self.w and 0 <= y < self.h:
            self.px[y][x] = 1

    def line(self, x0, y0, x1, y1):
        dx, dy = abs(x1 - x0), -abs(y1 - y0)
        sx = 1 if x0 < x1 else -1
        sy = 1 if y0 < y1 else -1
        err = dx + dy
        while True:
            self.set(x0, y0)
            if x0 == x1 and y0 == y1:
                return
            e2 = 2 * err
            if e2 >= dy:
                err += dy
                x0 += sx
            if e2 <= dx:
                err += dx
                y0 += sy

    def rect(self, x0, y0, x1, y1):
        self.line(x0, y0, x1, y0)
        self.line(x0, y1, x1, y1)
        self.line(x0, y0, x0, y1)
        self.line(x1, y0, x1, y1)

    def disc(self, cx, cy, r):
        for y in range(cy - r, cy + r + 1):
            for x in range(cx - r, cx + r + 1):
                if (x - cx) ** 2 + (y - cy) ** 2 <= r * r + r * 0.4:
                    self.set(x, y)

    def arc(self, cx, cy, r, a0, a1, step=0.5):
        a = a0
        while a <= a1:
            x = int(round(cx + r * math.cos(math.radians(a))))
            y = int(round(cy + r * math.sin(math.radians(a))))
            self.set(x, y)
            a += step

    def rows(self):
        out = []
        for y in range(self.h):
            v = 0
            for x in range(self.w):
                if self.px[y][x]:
                    v |= 1 << (self.w - 1 - x)
            out.append(v)
        return out


# ------------------------------------------------------------------ 24 x 24

def i_wifi(g):
    cx, cy = 12, 21
    for r in (4, 9, 14):
        g.arc(cx, cy, r, -138, -42)
    g.disc(cx, cy - 1, 1)


def i_ble(g):
    g.line(9, 4, 9, 19)
    g.line(9, 4, 16, 8)
    g.line(16, 8, 9, 12)
    g.line(9, 12, 16, 16)
    g.line(16, 16, 9, 19)


def i_rf(g):
    # antenna mast with a radiating fan: the Sub-GHz radio, not a phone
    g.line(12, 9, 12, 20)
    g.line(7, 20, 17, 20)
    g.line(12, 3, 7, 9)
    g.line(12, 3, 17, 9)
    g.line(7, 9, 17, 9)
    g.arc(12, 6, 8, -60, -20)
    g.arc(12, 6, 11, -55, -25)


def i_nfc(g):
    # contactless: a bar with three arcs opening away from it
    g.line(6, 5, 6, 19)
    for r in (4, 7, 10):
        g.arc(6, 12, r, -52, 52)


def i_ir(g):
    # a diode: filled triangle, cathode bar, three beams leaving it
    for x in range(4, 12):
        half = (x - 4) * 5 // 7
        for y in range(12 - half, 13 + half):
            g.set(x, y)
    g.line(12, 6, 12, 18)
    for y in (9, 12, 15):
        g.line(15, y, 21, y)


def i_gpio(g):
    g.rect(7, 7, 17, 17)
    for x in (10, 13, 16):
        g.line(x, 3, x, 6)
        g.line(x, 18, x, 21)
    for y in (10, 13, 16):
        g.line(3, y, 6, y)
        g.line(18, y, 21, y)


def i_terminal(g):
    g.rect(3, 4, 21, 20)
    g.line(6, 8, 10, 12)
    g.line(10, 12, 6, 16)
    g.line(12, 16, 18, 16)


def i_files(g):
    g.line(4, 7, 11, 7)
    g.line(4, 7, 4, 19)
    g.line(11, 7, 13, 10)
    g.line(4, 19, 20, 19)
    g.line(20, 19, 20, 10)
    g.line(13, 10, 20, 10)


def i_mission(g):
    # a target: two rings and a centre
    g.arc(12, 12, 9, 0, 359, 0.4)
    g.arc(12, 12, 4, 0, 359, 0.4)
    g.set(12, 12)


def i_settings(g):
    # three sliders, one knob each: settings, not a gear at this grid
    for y, kx in ((7, 9), (12, 16), (17, 7)):
        g.line(4, y, 20, y)
        g.rect(kx - 2, y - 2, kx + 2, y + 2)


def i_sensors(g):
    # a gauge: half ring, needle, baseline
    g.arc(12, 16, 9, 180, 360, 0.4)
    g.line(12, 16, 17, 10)
    g.line(7, 19, 17, 19)


def i_monitor(g):
    # a waveform in a frame: live signal, not a screen with a cursor
    g.rect(3, 5, 21, 19)
    g.line(6, 12, 9, 12)
    g.line(9, 12, 11, 8)
    g.line(11, 8, 14, 16)
    g.line(14, 16, 16, 12)
    g.line(16, 12, 18, 12)


def i_logs(g):
    for y in (6, 11, 16):
        g.line(8, y, 20, y)
    for y in (6, 11, 16):
        g.line(4, y, 5, y)


def i_defense(g):
    g.line(12, 3, 20, 6)
    g.line(20, 6, 20, 12)
    g.line(20, 12, 12, 21)
    g.line(12, 21, 4, 12)
    g.line(4, 12, 4, 6)
    g.line(4, 6, 12, 3)
    g.line(9, 12, 11, 15)
    g.line(11, 15, 16, 9)


def i_chip(g):
    g.rect(6, 6, 18, 18)
    g.rect(9, 9, 15, 15)
    for x in (9, 12, 15):
        g.line(x, 2, x, 5)
        g.line(x, 19, x, 22)
    for y in (9, 12, 15):
        g.line(2, y, 5, y)
        g.line(19, y, 22, y)


def i_back(g):
    g.line(15, 5, 8, 12)
    g.line(8, 12, 15, 19)


def i_home(g):
    g.line(12, 3, 21, 11)
    g.line(12, 3, 3, 11)
    g.line(6, 9, 6, 20)
    g.line(18, 9, 18, 20)
    g.line(6, 20, 18, 20)
    g.rect(10, 14, 14, 20)


def i_battery(g):
    g.rect(3, 7, 18, 17)
    g.rect(19, 10, 21, 14)
    for x in (7, 11):
        g.line(x, 10, x, 14)


def i_clock(g):
    g.arc(12, 12, 9, 0, 359, 0.4)
    g.line(12, 12, 12, 6)
    g.line(12, 12, 17, 14)


def i_grid(g):
    g.rect(4, 4, 10, 10)
    g.rect(14, 4, 20, 10)
    g.rect(4, 14, 10, 20)
    g.rect(14, 14, 20, 20)


# ------------------------------------------------------------------ 16 x 16
# The nav row is drawn again on the smaller grid rather than scaled: at 16 px
# the 24 px version loses its detail, and a scaled icon is what went wrong
# before.

def n_terminal(g):
    g.rect(1, 2, 14, 13)
    g.line(3, 5, 6, 8)
    g.line(6, 8, 3, 11)
    g.line(8, 11, 12, 11)


def n_files(g):
    g.line(2, 4, 7, 4)
    g.line(2, 4, 2, 12)
    g.line(7, 4, 9, 6)
    g.line(2, 12, 13, 12)
    g.line(13, 12, 13, 6)
    g.line(9, 6, 13, 6)


def n_mission(g):
    g.arc(8, 8, 6, 0, 359, 0.4)
    g.arc(8, 8, 3, 0, 359, 0.4)
    g.set(8, 8)


def n_settings(g):
    for y, kx in ((4, 6), (8, 10), (12, 5)):
        g.line(2, y, 13, y)
        g.rect(kx - 1, y - 1, kx + 1, y + 1)


ICONS_24 = [
    ("wifi", i_wifi), ("ble", i_ble), ("rf", i_rf), ("nfc", i_nfc),
    ("ir", i_ir), ("gpio", i_gpio), ("terminal", i_terminal),
    ("files", i_files), ("mission", i_mission), ("settings", i_settings),
    ("sensors", i_sensors), ("monitor", i_monitor), ("logs", i_logs),
    ("defense", i_defense), ("chip", i_chip), ("back", i_back),
    ("home", i_home), ("battery", i_battery), ("clock", i_clock),
    ("grid", i_grid),
]

ICONS_16 = [
    ("terminal", n_terminal), ("files", n_files), ("mission", n_mission),
    ("settings", n_settings),
]


def build(defs, w, h):
    out = []
    for name, fn in defs:
        g = Grid(w, h)
        fn(g)
        out.append((name, w, h, g.rows()))
    return out


def emit_header(path24, path16):
    lines = [
        "/* Qareen pixel icons. GENERATED by tools/gen_icons.py - do not edit.",
        " * One grid, one stroke weight, 1 bpp, no antialiasing, no scaling except",
        " * 1x and 2x. Rows are packed MSB = leftmost pixel, width from the table. */",
        "#pragma once",
        "#include <stdint.h>",
        "",
        "typedef struct {",
        "    const char *name;",
        "    const uint32_t *rows;",
        "    uint8_t w, h;",
        "} hb_px_icon_t;",
        "",
    ]
    for tag, items in (("24", path24), ("16", path16)):
        for name, w, h, rows in items:
            lines.append(f"static const uint32_t hb_px_{name}_{tag}[{h}] = {{")
            for i in range(0, h, 4):
                chunk = ", ".join(f"0x{r:06X}u" for r in rows[i:i + 4])
                lines.append("    " + chunk + ",")
            lines.append("};")
            lines.append("")
    lines.append("static const hb_px_icon_t hb_px_icons_24[] = {")
    for name, w, h, rows in path24:
        lines.append(f'    {{ "{name}", hb_px_{name}_24, {w}, {h} }},')
    lines.append("};")
    lines.append("#define HB_PX_ICONS_24_COUNT (sizeof(hb_px_icons_24) / sizeof(hb_px_icons_24[0]))")
    lines.append("")
    lines.append("static const hb_px_icon_t hb_px_icons_16[] = {")
    for name, w, h, rows in path16:
        lines.append(f'    {{ "{name}", hb_px_{name}_16, {w}, {h} }},')
    lines.append("};")
    lines.append("#define HB_PX_ICONS_16_COUNT (sizeof(hb_px_icons_16) / sizeof(hb_px_icons_16[0]))")
    lines.append("")
    return "\n".join(lines)


def contact_sheet(path24, path16, out_png):
    """Every icon at 1x and 2x, on the dark ground and on the accent."""
    from PIL import Image, ImageDraw
    paper = (8, 11, 9)
    ink = (230, 240, 228)
    accent = (176, 252, 58)
    pad = 10
    cell = 24 * 2 + pad * 2
    cols = 6
    rows = (math.ceil(len(path24) / cols) * 2 + math.ceil(len(path16) / cols) * 2)
    W = cols * cell
    H = rows * (cell + 18) + 24
    im = Image.new("RGB", (W, H), paper)
    dr = ImageDraw.Draw(im)

    def blit(items, y0, scale, fg, bg, label):
        for idx, (name, w, h, rows_) in enumerate(items):
            cx = (idx % cols) * cell
            cy = y0 + (idx // cols) * (cell + 18)
            if bg != paper:
                for yy in range(cy, cy + cell):
                    for xx in range(cx, cx + cell):
                        im.putpixel((xx, yy), bg)
            ox = cx + (cell - w * scale) // 2
            oy = cy + (cell - h * scale) // 2
            for yy in range(h):
                for xx in range(w):
                    if rows_[yy] >> (w - 1 - xx) & 1:
                        for dy in range(scale):
                            for dx in range(scale):
                                im.putpixel((ox + xx * scale + dx, oy + yy * scale + dy), fg)
            dr.text((cx + 2, cy + cell - 2), name, fill=(140, 160, 145))
        return y0 + math.ceil(len(items) / cols) * (cell + 18)

    y = 0
    y = blit(path24, y, 1, ink, paper, "24 at 1x")
    y = blit(path24, y, 2, ink, paper, "24 at 2x")
    y = blit(path16, y, 1, ink, paper, "16 at 1x")
    y = blit(path16, y, 1, accent, paper, "16 at 1x accent")
    im.save(out_png)
    return out_png


if __name__ == "__main__":
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    p24 = build(ICONS_24, W24, H24)
    p16 = build(ICONS_16, W16, H16)
    header = emit_header(p24, p16)
    for target in ("main/ui/hb_icons_px.h", "docs/UI/firmware/hb_icons.h"):
        with open(os.path.join(root, target), "w") as f:
            f.write(header)
    sheet = contact_sheet(p24, p16, os.path.join(root, "docs/screens/signal/icons-contact-sheet.png"))
    print("wrote", len(p24), "icons at 24 and", len(p16), "at 16;", sheet)


# ------------------------------------------------------------------- logo
# The mark: a dark ghost with a hairline lime edge, lime eyes, lime scythe.
# Two layers per size, because the silhouette is paper-dark and the edge is
# accent: `fill` is the body, `edge` is the hairline, the eyes and the scythe.

def ghost(n):
    """Dark silhouette, hairline edge, lime eyes and scythe."""
    fill = Grid(n, n)
    edge = Grid(n, n)
    band = int(round(n * 0.70))
    r = max(3, int(round(band * 0.42)))
    cx = band // 2 + 1
    top = max(1, int(round(n * 0.14)))
    head_c = top + r
    bottom = n - 2
    for y in range(top, head_c + 1):
        dy = head_c - y
        half = int((r * r - dy * dy) ** 0.5) if dy < r else 0
        for x in range(cx - half, cx + half + 1):
            fill.set(x, y)
    for y in range(head_c, bottom + 1):
        for x in range(cx - r, cx + r + 1):
            fill.set(x, y)
    q = max(1, (2 * r) // 3)
    for y in range(bottom - max(1, n // 8) + 1, bottom + 1):
        for x in range(cx - r, cx + r + 1):
            if ((x - (cx - r)) // q) % 2 == 1:
                fill.px[y][x] = 0
    body = [row[:] for row in fill.px]
    for y in range(n):
        for x in range(n):
            if not body[y][x]:
                continue
            for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                nx, ny = x + dx, y + dy
                if nx < 0 or ny < 0 or nx >= n or ny >= n or not body[ny][nx]:
                    fill.px[y][x] = 0
                    edge.set(x, y)
                    break
    eye_w = max(1, n // 8)
    eye_h = max(2, n // 7)
    ey = head_c + max(1, r // (2 if n <= 16 else 3))
    for ex in (cx - r // 2 - eye_w // 2, cx + r // 2 - eye_w // 2 + 1):
        for y in range(ey, min(ey + eye_h, bottom)):
            for x in range(ex, ex + eye_w):
                edge.set(x, y)
                fill.px[y][x] = 0
    sx = band + max(1, n // 10)
    for y in range(max(1, n // 6), n - 1):
        edge.set(sx, y)
    br = max(2, n // 5)
    blade = Grid(n, n)
    blade.arc(sx, max(1, n // 6) + br, br, 110, 255, 0.4)
    # the blade lives above the ghost's head: nothing may cross the face
    for y in range(head_c - 1, n):
        for x in range(n):
            blade.px[y][x] = 0
    for y in range(n):
        for x in range(n):
            if blade.px[y][x]:
                edge.set(x, y)
    return fill, edge


def emit_logo():
    lines = ["/* Qareen mark. GENERATED by tools/gen_icons.py - do not edit.",
             " * Two layers: fill is the dark silhouette, edge is the hairline, the",
             " * eyes and the scythe. Rows packed MSB = leftmost pixel. */",
             "#pragma once", "#include <stdint.h>", "",
             "typedef struct { const uint32_t *fill, *edge; uint8_t w, h; } hb_logo_t;",
             ""]
    entries = []
    for n in (16, 24, 32):
        fill, edge = ghost(n)
        for tag, g in (("fill", fill), ("edge", edge)):
            lines.append(f"static const uint32_t hb_logo_{n}_{tag}[{n}] = {{")
            rows = g.rows()
            for i in range(0, n, 4):
                lines.append("    " + ", ".join(f"0x{r:06X}u" for r in rows[i:i + 4]) + ",")
            lines.append("};")
            lines.append("")
        entries.append(n)
    lines.append("static const hb_logo_t hb_logos[] = {")
    for n in entries:
        lines.append(f"    {{ hb_logo_{n}_fill, hb_logo_{n}_edge, {n}, {n} }},")
    lines.append("};")
    lines.append("#define HB_LOGO_COUNT (sizeof(hb_logos) / sizeof(hb_logos[0]))")
    lines.append("")
    return "\n".join(lines)


def logo_sheet(out_png):
    from PIL import Image, ImageDraw
    paper = (8, 11, 9)
    accent = (176, 252, 58)
    sizes = [16, 24, 32, 64]
    cell = 64 + 24
    im = Image.new("RGB", (cell * len(sizes), cell + 20), paper)
    dr = ImageDraw.Draw(im)
    for idx, n in enumerate(sizes):
        fill, edge = ghost(32 if n == 64 else n)
        scale = 2 if n == 64 else 1
        ox = idx * cell + (cell - n) // 2
        oy = 12
        for y in range(fill.h):
            for x in range(fill.w):
                if fill.px[y][x]:
                    for dy in range(scale):
                        for dx in range(scale):
                            im.putpixel((ox + x * scale + dx, oy + y * scale + dy), (18, 24, 20))
        for y in range(edge.h):
            for x in range(edge.w):
                if edge.px[y][x]:
                    for dy in range(scale):
                        for dx in range(scale):
                            im.putpixel((ox + x * scale + dx, oy + y * scale + dy), accent)
        dr.text((idx * cell + 4, cell), f"{n}px", fill=(140, 160, 145))
    im.save(out_png)
    return out_png
