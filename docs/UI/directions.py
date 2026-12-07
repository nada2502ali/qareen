"""Three design directions for Qareen, drawn from code at panel resolution.

Nothing here is a mockup: every frame is built from 1px primitives and 1-bit
Spleen glyphs on the exact pixel grid of the target panel, so the output is what
the device would light up. Run render.py to produce the PNGs.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib"))

from hbfont import Canvas, T5, T6, T8, T12  # noqa: E402
from icons import ICONS, APPS  # noqa: E402

DEVICE = "HB-0ATB2C"
BATT = "78"
SCOPE = "NONE"

# freq, modulation, address, hits, rssi
SCAN_ROWS = [
    ("433.92", "ASK", "#4A3F2C", 14, "-62"),
    ("433.92", "ASK", "#11B0E4", 3, "-71"),
    ("315.00", "OOK", "#7C2D91", 1, "-78"),
    ("868.35", "FSK", "#0AA1F2", 9, "-83"),
    ("433.42", "OOK", "#2E7D32", 1, "-88"),
    ("433.92", "ASK", "#6C1F45", 2, "-91"),
    ("390.00", "OOK", "#0F5E2A", 1, "-94"),
    ("433.92", "ASK", "#B71C1C", 5, "-96"),
    ("868.30", "FSK", "#1A237E", 1, "-99"),
]

# time, event, count, where
EVENTS = [
    ("22:14:03", "DEAUTH FLOOD", "142", "ch6 9c:41"),
    ("22:13:51", "ROGUE AP", "1", "FreeWifi_5G"),
    ("22:13:40", "BEACON ANOM", "6", "ch1"),
    ("22:12:58", "PMF DOWNGRADE", "2", "ch11"),
    ("22:12:31", "PROBE BURST", "88", "ch6"),
    ("22:11:07", "DEAUTH FLOOD", "17", "ch6 b2:0e"),
    ("22:10:44", "EVIL TWIN", "1", "ch6 9c:41"),
    ("22:09:12", "KARMA PROBE", "31", "ch1"),
]

# label, number, sub-label
READOUTS = [
    ("DEAUTH / 60s", "142", "peak 61/s ch6"),
    ("ROGUE AP", "1", "clone FreeWifi_5G"),
    ("BEACON ANOM", "6", "ch1 malformed"),
    ("PMF DOWNGRADE", "2", "ch11 RSN override"),
]

WATERFALL = [3, 6, 4, 9, 14, 11, 7, 12, 18, 22, 15, 9, 6, 11, 17, 24, 19, 13,
             8, 5, 10, 16, 12, 7, 4, 8, 13, 20, 26, 18, 11, 6, 9, 15, 10, 5]
SPARK = [2, 4, 3, 6, 9, 7, 5, 8, 12, 15, 11, 7, 4, 6, 10, 14, 18, 13, 9, 5,
         3, 7, 11, 16, 21, 17, 12, 8, 5, 9, 13, 10, 6, 4, 7, 12, 19, 23, 16,
         10, 6, 8, 14, 11, 7, 5, 9, 15, 20, 14, 9, 6, 4, 8, 12, 18, 13, 8, 5, 3]

SCOPE_BODY = ("Sub-GHz transmit needs an operator scope. This build is "
              "unprovisioned: no device key, no scope.")


# ---------------------------------------------------------------- helpers
def wrap(s, cols):
    out, line = [], ""
    for word in s.split():
        if not line:
            line = word
        elif len(line) + 1 + len(word) <= cols:
            line += " " + word
        else:
            out.append(line)
            line = word
    if line:
        out.append(line)
    return out


def dots(c, x1, x2, y, col, step=3):
    x = x1
    while x < x2:
        c.set(x, y, col)
        x += step


def rowtop(top, row_h, cell_h):
    return top + (row_h - cell_h) // 2


def bars(c, x, y, w, h, data, col, peak_col=None, gap=1):
    """Bar chart drawn from the data, never a scaled bitmap.

    One bar per sample, and the bar pitch grows with the panel: with 60 samples
    on an 800 px panel the old code drew a 1 px column per sample and then
    repeated the last sample across the rest of the width, which looked like a
    stray dotted floor. Bars are now as wide as the panel allows, and the
    sample count never exceeds the data it has."""
    n = min(max(1, w // (1 + gap)), len(data))
    slot = w / n
    bw = max(1, int(slot) - gap)
    top_val = max(data)
    for i in range(n):
        v = data[i * len(data) // n]
        bh = max(1, min(h, round(v * h / top_val)))
        col_i = peak_col if (peak_col and v == top_val) else col
        bx = x + int(i * slot)
        for yy in range(y + h - bh, y + h):
            for xx in range(bx, min(bx + bw, x + w)):
                c.set(xx, yy, col_i)


# ================================================================= A: CONSOLE
class Console:
    """Terminal lineage: one mono grid, no icons, inverse-video selection,
    full-bleed rules, key hints instead of buttons. Density is the feature."""

    PAPER = (9, 9, 10)
    INK = (224, 224, 214)
    DIM = (104, 104, 96)
    ACC = (236, 168, 20)
    ALERT = (255, 88, 64)

    M = 4

    def chrome(self, c, w, h, left, right, hints, note):
        c.text(self.M, 1, left, T5, self.DIM)
        c.text_right(w - self.M, 1, right, T5, self.INK)
        c.hline(0, 9, w, self.DIM)
        c.hline(0, h - 10, w, self.DIM)
        x = self.M
        for label, active in hints:
            wtxt = c.text_w(label, T5)
            if active:
                c.fill(x - 2, h - 9, wtxt + 4, 9, self.INK)
                c.text(x, h - 9, label, T5, self.PAPER)
            else:
                c.text(x, h - 9, label, T5, self.DIM)
            x += wtxt + 10
        c.text_right(w - self.M, h - 9, note, T5, self.DIM)

    def scroll(self, c, x, top, height, pos, total):
        for y in range(top, top + height, 2):
            c.set(x, y, self.DIM)
        bh = max(4, int(height * min(1.0, 1.0 / total)))
        c.fill(x, top + int((height - bh) * pos), 1, bh, self.INK)

    def launcher(self, c, w, h):
        top, bottom = 11, h - 11
        rows = max(1, (bottom - top) // 12)
        cols = 2 if 200 <= w < 300 else 1
        colw = (w - 2 * self.M) // cols
        sel = 2
        left = f"{DEVICE}  BUILD 0.4.0" if w >= 220 else DEVICE
        right = f"SCP {SCOPE}  BAT {BATT}%" if w >= 220 else f"BAT {BATT}%"
        self.chrome(c, w, h, left, right,
                    [("ENTER", True), ("BACK", False), ("MENU", False)],
                    f"{len(APPS)} APPS")
        for i, (icon, name, tag) in enumerate(APPS):
            col, row = i // rows, i % rows
            if col >= cols:
                break
            x = self.M + col * colw
            y = top + row * 12
            on = i == sel
            if on:
                c.fill(x, y, colw - 2, 12, self.INK)
                c.fill(x, y, 2, 12, self.ACC)
            ink = self.PAPER if on else self.INK
            dim = self.PAPER if on else self.DIM
            c.text(x + 6, y, f"{i + 1:02d}", T5, dim)
            c.text(x + 20, y, c.fit(name, T6, colw - 44), T6, ink)
            if cols == 1:
                dots(c, x + 20 + c.text_w(name, T6) + 4, x + colw - 40,
                     y + 8, dim, 2)
            c.text_right(x + colw - 8, y + 2, tag, T5, dim)
        if cols * rows < len(APPS):
            self.scroll(c, w - 3, top, bottom - top, 0.0, 2)
        used = top + min(rows, (len(APPS) + cols - 1) // cols) * 12
        if bottom - used >= 24:
            py = used + 6
            end = c.text(self.M, py, "hb:/>", T6, self.DIM)
            c.fill(end + 2, py + 2, 6, 9, self.ACC)

    def scan(self, c, w, h):
        top = 12
        self.chrome(c, w, h, "SUB-GHZ LAB  433.92", "RX -62 dBm",
                    [("SCAN", False), ("STOP", True), ("SAVE", False)],
                    f"{len(SCAN_ROWS)} CAPTURES")
        rows = (h - 11 - top - 16) // 12
        for i, (freq, mod, addr, count, rssi) in enumerate(SCAN_ROWS[:rows]):
            y = top + i * 12
            on = i == 2
            if on:
                c.fill(self.M, y, w - 2 * self.M, 12, self.INK)
                c.fill(self.M, y, 2, 12, self.ACC)
            ink = self.PAPER if on else self.INK
            dim = self.PAPER if on else self.DIM
            c.text(self.M + 6, y, freq, T6, ink)
            c.text(self.M + 52, y, mod, T6, dim)
            c.text(self.M + 76, y, addr, T6, ink)
            c.text_right(w - self.M - 30, y + 2, f"x{count}", T5, dim)
            c.text_right(w - self.M - 4, y, rssi, T6, ink)
        y = top + min(rows, len(SCAN_ROWS)) * 12 + 4
        c.hline(0, y, w, self.DIM)
        c.text(self.M, y + 3, "SWEEP 433.92", T5, self.DIM)
        tx, tw = self.M + 66, w - self.M - 34 - (self.M + 66)
        c.hline(tx, y + 7, tw, self.DIM)
        c.hline(tx, y + 7, tw * 62 // 100, self.ACC)
        c.text_right(w - self.M, y + 3, "62%", T5, self.INK)

    def watchdog(self, c, w, h):
        top = 12
        self.chrome(c, w, h, "WATCHDOG  ch6", "PASSIVE ONLY",
                    [("DETAIL", True), ("EVIDENCE", False), ("BACK", False)],
                    "EVID 0x1F2A")
        rows = (h - 11 - top - 16) // 12
        for i, (t, kind, n, where) in enumerate(EVENTS[:rows]):
            y = top + i * 12
            on = i == 0
            if on:
                c.fill(self.M, y, w - 2 * self.M, 12, self.INK)
                c.fill(self.M, y, 2, 12, self.ACC)
            ink = self.PAPER if on else self.INK
            dim = self.PAPER if on else self.DIM
            hot = self.PAPER if on else self.ALERT
            c.text(self.M + 6, y, t, T5, dim)
            c.text(self.M + 52, y, c.fit(kind, T6, 78), T6, hot)
            c.text(self.M + 134, y + 2, c.fit(where, T5, w - 174), T5, dim)
            c.text_right(w - self.M - 4, y, n, T6, ink)
        y = top + min(rows, len(EVENTS)) * 12 + 3
        c.hline(0, y, w, self.DIM)
        c.text(self.M, y + 3, "1 RADIO · NO COUNTERMEASURE ARMED", T5, self.DIM)

    def dialog(self, c, w, h):
        c.fill(0, 0, w, h, self.PAPER)
        c.fill(0, 0, w, 14, self.INK)
        c.text(self.M + 2, 1, "TRANSMIT GATED", T6, self.PAPER)
        c.text_right(w - self.M, 3, "SCOPE", T5, self.PAPER)
        y = 20
        for line in wrap(SCOPE_BODY, (w - 2 * self.M) // 6):
            c.text(self.M, y, line, T6, self.INK)
            y += 12
        y += 4
        c.text(self.M, y, "ID 0x1F2A · DECISION IS LOGGED", T5, self.DIM)
        y += 14
        c.hline(0, y, w, self.DIM)
        c.text(self.M, y + 4, "TX PROFILE  300-928 MHz  +10 dBm  DUTY 1%", T5, self.DIM)
        c.text(self.M, y + 14, "WITHOUT SCOPE  RX ONLY  LOGGING ON", T5, self.DIM)
        y = h - 34
        c.hline(0, y, w, self.DIM)
        c.text(self.M, y + 4, ">", T6, self.ACC)
        c.text(self.M + 12, y + 4, "GRANT SCOPE", T6, self.ACC)
        c.text(self.M + 12, y + 16, "STAY PASSIVE", T6, self.DIM)
        c.text_right(w - self.M, y + 16, "ESC", T5, self.DIM)


# ================================================================== B: PANEL
class Panel:
    """Flipper lineage in colour: black bands, hard 1px rules, 8x8 icons,
    dot leaders like a printed index, a bar of labelled buttons. Light paper
    rather than dark, so it reads as an instrument and not as a phone."""

    PAPER = (231, 228, 219)
    INK = (20, 20, 20)
    DIM = (126, 122, 112)
    SEP = (206, 202, 192)
    ACC = (184, 46, 34)
    ALERT = (120, 20, 14)
    OK = (18, 92, 58)

    M = 4

    def header(self, c, w, h, title, right, page=None):
        band = 15
        c.fill(0, 0, w, band, self.INK)
        c.icon(ICONS["shield"], self.M + 1, 4, self.PAPER)
        c.text(self.M + 12, 1, title, T6, self.PAPER)
        xb = w - self.M - 8
        c.icon(ICONS["battery"], xb, 4, self.PAPER)
        xp = xb - 3 - c.text_w(right, T6)
        c.text(xp, 1, right, T6, self.PAPER)
        if page:
            c.text_right(xp - 8, 3, page, T5, self.PAPER)
        return band

    def footer(self, c, w, h, cells):
        bar = 15
        y = h - bar
        c.hline(0, y, w, self.INK)
        cw = w // len(cells)
        for i, (icon, label, primary) in enumerate(cells):
            x = i * cw
            cw_i = cw if i < len(cells) - 1 else w - x
            if i:
                c.vline(x, y + 1, bar - 1, self.INK)
            if primary:
                c.fill(x + (1 if i else 0), y + 1, cw_i - (1 if i else 0),
                       bar - 1, self.INK)
                ink = self.PAPER
            else:
                ink = self.INK
            total = 8 + 3 + c.text_w(label, T5)
            cx = x + (cw_i - total) // 2
            c.icon(ICONS[icon], cx, y + 4, ink)
            c.text(cx + 11, y + 4, label, T5, ink)
        return bar

    def row(self, c, w, y, rh, icon, label, meta, on):
        if on:
            c.fill(0, y, w, rh, self.INK)
        ink = self.PAPER if on else self.INK
        dim = self.PAPER if on else self.DIM
        c.icon(ICONS[icon], self.M + 1, rowtop(y, rh, 8), ink)
        tx = self.M + 13
        lab = c.fit(label, T6, w - tx - 56)
        c.text(tx, rowtop(y, rh, 12), lab, T6, ink)
        if meta:
            mw = c.text_w(meta, T5)
            c.text_right(w - self.M, rowtop(y, rh, 8), meta, T5, dim)
            dots(c, tx + c.text_w(lab, T6) + 4, w - self.M - mw - 4,
                 rowtop(y, rh, 8) + 5, dim)

    def launcher(self, c, w, h):
        bar = 15
        rh = 19 if h <= 160 else 22
        per = max(3, (h - bar - 16) // rh)
        pages = (len(APPS) + per - 1) // per
        band = self.header(c, w, h, "QAREEN", f"{BATT}", f"1/{pages}")
        top, bottom = band + 1, h - bar
        rows = min(per, (bottom - top) // rh)
        sel = 2
        for i, (icon, name, tag) in enumerate(APPS[:rows]):
            self.row(c, w, top + i * rh, rh, icon, name, tag, i == sel)
        self.footer(c, w, h, [("chev_l", "BACK", False), ("chev_r", "OPEN", True),
                              ("sliders", "MENU", False)])

    def scan(self, c, w, h):
        band = self.header(c, w, h, "SUB-GHZ LAB", "433.92")
        bar = 15
        top = band + 1
        rh = 19 if h <= 160 else 22
        rows = min((h - bar - top - 12) // rh, len(SCAN_ROWS))
        for i, (freq, mod, addr, count, rssi) in enumerate(SCAN_ROWS[:rows]):
            y = top + i * rh
            on = i == 2
            if on:
                c.fill(0, y, w, rh, self.INK)
            ink = self.PAPER if on else self.INK
            dim = self.PAPER if on else self.DIM
            c.text(self.M, rowtop(y, rh, 12), freq, T6, ink)
            c.text(self.M + 48, rowtop(y, rh, 8), mod, T5, dim)
            c.text(self.M + 72, rowtop(y, rh, 8), addr, T5, dim)
            dots(c, self.M + 72 + c.text_w(addr, T5) + 4, w - self.M - 24,
                 rowtop(y, rh, 8) + 5, dim)
            c.text_right(w - self.M, rowtop(y, rh, 12), rssi, T6, ink)
        y = top + rows * rh + 1
        c.hline(0, y, w, self.INK)
        c.text(self.M, y + 4, "SWEEP 433.92", T5, self.DIM)
        tx, tw = self.M + 62, w - self.M - 30 - (self.M + 62)
        c.hline(tx, y + 7, tw, self.INK)
        c.fill(tx, y + 5, tw * 62 // 100, 3, self.INK)
        c.text_right(w - self.M, y + 4, "62%", T5, self.INK)
        self.footer(c, w, h, [("play", "SCAN", False), ("stop", "STOP", True),
                              ("files", "SAVE", False)])

    def watchdog(self, c, w, h):
        band = self.header(c, w, h, "WATCHDOG", "ch6")
        bar = 15
        top = band + 1
        bottom = h - bar
        strip = 28
        grid_h = bottom - top - strip
        cw = (w - 2 * self.M) // 2
        ch = grid_h // 2
        for i, (label, num, sub) in enumerate(READOUTS):
            cx = self.M + (i % 2) * cw
            cy = top + (i // 2) * ch
            c.text(cx + 4, cy + 2, label, T5, self.DIM)
            c.text(cx + 4, cy + 11, num, T8, self.INK)
            c.text(cx + 4 + c.text_w(num, T8) + 5, cy + 19,
                   c.fit(sub, T5, cw - 20 - c.text_w(num, T8)), T5, self.DIM)
        c.vline(self.M + cw, top + 2, grid_h - 4, self.SEP)
        c.hline(self.M, top + ch, w - 2 * self.M, self.SEP)
        c.hline(0, bottom - strip, w, self.INK)
        c.rect(self.M, bottom - strip + 3, w - 2 * self.M, strip - 5, self.INK)
        bars(c, self.M + 2, bottom - strip + 5, w - 2 * self.M - 4, strip - 9,
             SPARK, self.INK, self.ACC, gap=1)
        self.footer(c, w, h, [("chev_l", "BACK", False), ("log", "DETAIL", True),
                              ("evidence", "EVIDENCE", False)])

    def dialog(self, c, w, h):
        # No dimming: a two-tone panel has no third tone to dim with, so the
        # screen is cleared and the dialog is drawn as a framed form.
        c.fill(0, 0, w, h, self.PAPER)
        bw = w - 16
        lines = wrap(SCOPE_BODY, (bw - 10) // 6)
        bh = 21 + len(lines) * 12 + 4 + 8 + 8 + 1 + 4 + 13 + 5
        bx, by = (w - bw) // 2, (h - bh) // 2
        c.fill(bx, by, bw, bh, self.PAPER)
        c.rect(bx, by, bw, bh, self.INK)
        c.fill(bx + 1, by + 1, bw - 2, 14, self.INK)
        c.text(bx + 5, by + 2, "TRANSMIT GATED", T6, self.PAPER)
        c.text_right(bx + bw - 5, by + 4, "SCOPE", T5, self.PAPER)
        y = by + 21
        for line in lines:
            c.text(bx + 5, y, line, T6, self.INK)
            y += 12
        c.text(bx + 5, y + 4, "ID 0x1F2A · DECISION IS LOGGED", T5, self.DIM)
        by2 = by + bh - 19
        c.hline(bx + 1, by2 - 4, bw - 2, self.INK)
        b2 = "STAY PASSIVE"
        w2 = c.text_w(b2, T5) + 10
        x2 = bx + bw - 5 - w2
        c.rect(x2, by2, w2, 13, self.INK)
        c.text(x2 + 5, by2 + 3, b2, T5, self.INK)
        b1 = "GRANT"
        w1 = c.text_w(b1, T5) + 10
        x1 = x2 - 5 - w1
        c.fill(x1, by2, w1, 13, self.INK)
        c.text(x1 + 5, by2 + 3, b1, T5, self.PAPER)


# ================================================================= C: SIGNAL
class Signal:
    """Instrument lineage: a rail of pillars, hairline separators instead of
    boxes, one lime accent that only ever marks the active thing, big numerals
    for measurements, spaced uppercase micro-labels."""

    PAPER = (8, 11, 9)
    INK = (230, 240, 228)
    DIM = (92, 108, 96)
    HAIR = (38, 48, 41)
    ACC = (176, 252, 58)
    ALERT = (255, 110, 64)

    M = 4
    RAIL = 20

    def rail(self, c, w, h, active=0):
        c.vline(self.RAIL, 0, h, self.HAIR)
        for i, icon in enumerate(("radio", "shield", "key", "sliders")):
            y = 8 + i * 24 if i < 3 else h - 24
            on = i == active
            if on:
                c.fill(0, y - 1, 2, 10, self.ACC)
            c.icon(ICONS[icon], 6, y, self.ACC if on else self.DIM)

    def status(self, c, w, h, left, right):
        c.text(self.RAIL + 4, 2, left, T5, self.DIM)
        xb = w - self.M - 8
        c.icon(ICONS["battery"], xb, 2, self.DIM)
        c.text_right(xb - 3, 2, right, T5, self.INK)
        c.hline(self.RAIL + 1, 11, w - self.RAIL - 5, self.HAIR)

    def hints(self, c, w, h, items):
        y = h - 9
        c.hline(self.RAIL + 1, y - 2, w - self.RAIL - 5, self.HAIR)
        x = self.RAIL + 4
        for key, label in items:
            kx = c.text(x, y, key, T5, self.ACC)
            c.text(kx + 4, y, label, T5, self.DIM)
            x = kx + 4 + c.text_w(label, T5) + 8

    def launcher(self, c, w, h):
        self.rail(c, w, h, 0)
        self.status(c, w, h, DEVICE, f"{BATT}%")
        x0 = self.RAIL + 1
        top = 14
        bottom = h - 12
        cols = 3 if w >= 300 else (2 if w >= 200 else 1)
        rows = min((len(APPS) + cols - 1) // cols, (bottom - top) // 26)
        cw = (w - x0 - self.M) // cols
        ch = (bottom - top) // rows
        items = APPS[:rows * cols]
        sel = 1
        for i, (icon, name, tag) in enumerate(items):
            cx = x0 + (i % cols) * cw
            cy = top + (i // cols) * ch
            on = i == sel
            c.icon(ICONS[icon], cx + 5, cy + (ch // 2 - 8), self.ACC if on else self.INK)
            c.text(cx + 5, cy + ch - 14, c.fit(name, T5, cw - 12), T5,
                   self.ACC if on else self.INK, spacing=1)
            c.text_right(cx + cw - 6, cy + (ch // 2 - 8), tag, T5, self.DIM)
            if on:
                c.fill(cx + 4, cy + ch - 3, cw - 12, 2, self.ACC)
            if cols > 1 and i % cols == 0:
                c.vline(cx + cw - 1, cy + 2, ch - 4, self.HAIR)
            if i >= cols:
                c.hline(cx, cy, cw - (1 if cols > 1 and i % cols == 0 else 0),
                        self.HAIR)
        self.hints(c, w, h, [("ENTER", "OPEN"), ("ESC", "BACK")])
        if len(items) < len(APPS):
            c.text_right(w - self.M, h - 9, f"1/{(len(APPS) + len(items) - 1) // len(items)}",
                         T5, self.DIM)

    def scan(self, c, w, h):
        self.rail(c, w, h, 0)
        self.status(c, w, h, "SUB-GHZ", "433.92")
        x0 = self.RAIL + 5
        c.text(x0, 14, "RSSI", T5, self.DIM, spacing=1)
        c.text(x0, 23, "-62", T12, self.INK)
        c.text(x0 + c.text_w("-62", T12) + 3, 33, "dBm", T5, self.DIM)
        c.text(x0, 46, "SWEEP 433.92", T5, self.DIM)
        c.text_right(w - self.M, 46, "62%", T5, self.INK)
        c.hline(x0, 57, w - x0 - self.M, self.HAIR)
        c.hline(x0, 57, (w - x0 - self.M) * 62 // 100, self.ACC)
        ww = 56 if w < 300 else 96
        wx, wy, wh = w - self.M - ww, 14, 30
        c.rect(wx, wy, ww, wh, self.HAIR)
        for i in range(ww - 2):
            v = WATERFALL[i % len(WATERFALL)]
            bh = max(1, v * (wh - 2) // max(WATERFALL))
            for yy in range(wy + wh - 1 - bh, wy + wh - 1):
                c.set(wx + 1 + i, yy, self.ACC if v == max(WATERFALL) else self.DIM)
        top = 62
        rows = 4 if h <= 160 else 10
        for i, (freq, mod, addr, count, rssi) in enumerate(SCAN_ROWS[:rows]):
            y = top + i * 13
            on = i == 1
            if on:
                c.fill(self.RAIL + 1, y - 1, w - self.RAIL - 5, 12, self.HAIR)
                c.fill(self.RAIL + 1, y - 1, 2, 12, self.ACC)
            ink = self.ACC if on else self.INK
            c.text(x0, y, freq, T6, ink)
            c.text(x0 + 44, y + 2, mod, T5, self.DIM)
            c.text(x0 + 64, y + 2, addr, T5, self.DIM)
            c.text_right(w - self.M - 4, y, rssi, T6, ink)
        self.hints(c, w, h, [("SPACE", "STOP"), ("TAB", "SAVE")])

    def watchdog(self, c, w, h):
        self.rail(c, w, h, 1)
        self.status(c, w, h, "WATCHDOG", "ch6 2.4G")
        x0 = self.RAIL + 5
        cw = (w - x0 - self.M) // 2
        for i, (label, num, sub) in enumerate(READOUTS[:2]):
            cx = x0 + i * cw
            c.text(cx, 14, label, T5, self.DIM, spacing=1)
            c.text(cx, 23, num, T12, self.ACC if i == 0 else self.INK)
            c.text(cx, 49, c.fit(sub, T5, cw - 8), T5, self.DIM)
        c.vline(x0 + cw - 6, 14, 44, self.HAIR)
        top = 62
        c.hline(self.RAIL + 1, top, w - self.RAIL - 5, self.HAIR)
        bars(c, x0, top + 4, w - x0 - self.M, 20, SPARK, self.DIM, self.ACC, gap=1)
        c.text_right(w - self.M, top + 26, "60s", T5, self.DIM)
        rows = 2 if h <= 160 else 6
        for i, (t, kind, n, where) in enumerate(EVENTS[:rows]):
            y = top + 34 + i * 11
            c.text(x0, y, t, T5, self.DIM)
            c.text(x0 + 44, y, c.fit(kind, T5, w - x0 - 70), T5, self.INK)
            c.text_right(w - self.M, y, n, T5, self.ALERT if i == 0 else self.INK)
        self.hints(c, w, h, [("TAB", "DETAIL"), ("E", "EVIDENCE")])

    def dialog(self, c, w, h):
        self.launcher(c, w, h)
        c.dim(self.PAPER)
        lines = wrap(SCOPE_BODY, (w - self.RAIL - 8) // 6)
        ph = 21 + len(lines) * 12 + 8 + 14 + 10
        py = h - ph
        c.fill(0, py, w, ph, self.PAPER)
        c.fill(0, py, w, 2, self.ACC)
        c.text(self.RAIL + 4, py + 8, "TRANSMIT GATED", T5, self.ACC, spacing=1)
        c.text_right(w - self.M, py + 8, "ID 0x1F2A", T5, self.DIM)
        y = py + 21
        for line in lines:
            c.text(self.RAIL + 4, y, line, T6, self.INK)
            y += 12
        by = py + ph - 19
        b1 = "GRANT SCOPE"
        w1 = c.text_w(b1, T5) + 12
        x1 = w - self.M - w1
        c.fill(x1, by, w1, 14, self.ACC)
        c.text(x1 + 6, by + 3, b1, T5, self.PAPER)
        b2 = "STAY PASSIVE"
        w2 = c.text_w(b2, T5) + 12
        x2 = x1 - 6 - w2
        c.rect(x2, by, w2, 14, self.DIM)
        c.text(x2 + 6, by + 3, b2, T5, self.INK)
        c.text(self.RAIL + 4, by + 3, "LOGGED", T5, self.DIM)


DIRECTIONS = [
    ("console", Console(), "A  CONSOLE"),
    ("panel", Panel(), "B  PANEL"),
    ("signal", Signal(), "C  SIGNAL"),
]

SCREENS = ["launcher", "scan", "watchdog", "dialog"]
