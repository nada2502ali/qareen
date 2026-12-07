"""Direction C, SIGNAL: the chosen direction, rebuilt as a size-class layout.

One code path, six panel sizes. The layout reflows (columns, rows, rail width,
detail panel, type step) and never scales: every size comes from the discrete
Spleen ramp, every rule is 1 px, every row height is derived from the body cell.

  S   240x135 (Cardputer, T-Display S3), 170x320 (T-Embed portrait)
  M   320x240 (T-Deck), 480x320
  L   800x480
  XL  1024x600 and up

Layout rules this file follows, and the firmware must follow:
  * a cell's content block is measured first, then centred in whatever height
    the grid gives it; a grid never stretches content past its block.
  * row count = min(rows needed, rows the height allows). Overflow paginates.
  * every panel that draws a list keeps a running y and stops at the bottom
    rule; nothing is drawn outside its box.
"""
import os
import sys

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "lib"))

from hbfont import Canvas, font, T5, T6, T8, T12, T16, T32  # noqa: E402
from icons import ICONS, APPS  # noqa: E402
from directions import wrap, bars  # noqa: E402  (shared, direction-independent helpers)

PAPER = (8, 11, 9)
INK = (230, 240, 228)
DIM = (92, 108, 96)
HAIR = (38, 48, 41)
ACC = (176, 252, 58)
ALERT = (255, 110, 64)

DEVICE = "HB-0ATB2C"
BUILD = "0.4.0"

PILLARS = ["OFF", "DEF", "SEC", "SYS"]
PILLAR_NAME = {"OFF": "OFFENCE", "DEF": "DEFENCE", "SEC": "SECURITY", "SYS": "SYSTEM"}
PILLAR_ICON = {"OFF": "radio", "DEF": "shield", "SEC": "key", "SYS": "sliders"}

# name: (scope requirement, one line about what it does, last activity)
APP_EXTRA = {
    "WI-FI LAB": ("SCOPE: FIELD", "RX monitor · deauth · PMF probe", "22:04 · 3 caps"),
    "BLE LAB": ("SCOPE: FIELD", "advert sniff · GATT walk", "21:58 · 11 dev"),
    "SUB-GHZ LAB": ("SCOPE: FIELD", "300-928 MHz · ASK/OOK/FSK", "22:14 · 9 caps"),
    "NFC LAB": ("SCOPE: NONE", "ISO14443A · MIFARE · dump", "20:31 · 2 tags"),
    "IR LAB": ("SCOPE: FIELD", "38 kHz capture · replay", "19:12 · 6 keys"),
    "BAD USB": ("SCOPE: OPERATOR", "HID payloads · SD queue", "never"),
    "PACKET LOG": ("SCOPE: NONE", "passive 802.11 frame log", "22:14 · 1.2k"),
    "WATCHDOG": ("SCOPE: NONE", "deauth · rogue AP · beacon", "running"),
    "SPECTRUM": ("SCOPE: NONE", "2.4 GHz energy sweep", "22:09 · ch1-13"),
    "EVIDENCE": ("SCOPE: NONE", "signed record · hash chain", "22:14 · 214"),
    "KEY VAULT": ("SCOPE: NONE", "per-device key · eFuse", "provisioned"),
    "MISSION": ("SCOPE: NONE", "task list · notes · timer", "3 open"),
    "FILES": ("SCOPE: NONE", "SD · captures · payloads", "412 MB free"),
    "TERMINAL": ("SCOPE: OPERATOR", "operator shell · logged", "22:01"),
    "SETTINGS": ("SCOPE: NONE", "board · radio · display", "changed 21:40"),
}

SCAN_ROWS = [
    ("433.92", "ASK", "#4A3F2C", 14, "-62", "24 bit · TE 0.9ms"),
    ("433.92", "ASK", "#11B0E4", 3, "-71", "24 bit · TE 0.9ms"),
    ("315.00", "OOK", "#7C2D91", 1, "-78", "12 bit · TE 0.4ms"),
    ("868.35", "FSK", "#0AA1F2", 9, "-83", "48 bit · dev 0x12"),
    ("433.42", "OOK", "#2E7D32", 1, "-88", "12 bit · TE 1.2ms"),
    ("433.92", "ASK", "#6C1F45", 2, "-91", "24 bit · TE 0.9ms"),
    ("390.00", "OOK", "#0F5E2A", 1, "-94", "12 bit · TE 0.4ms"),
    ("433.92", "ASK", "#B71C1C", 5, "-96", "24 bit · TE 0.9ms"),
    ("868.30", "FSK", "#1A237E", 1, "-99", "48 bit · dev 0x2B"),
]

EVENTS = [
    ("22:14:03", "DEAUTH FLOOD", "142", "ch6 9c:41", "61/s peak · 3 sources"),
    ("22:13:51", "ROGUE AP", "1", "FreeWifi_5G", "clone of a known SSID"),
    ("22:13:40", "BEACON ANOM", "6", "ch1", "12 malformed IEs"),
    ("22:12:58", "PMF DOWNGRADE", "2", "ch11", "RSN override seen"),
    ("22:12:31", "PROBE BURST", "88", "ch6", "wildcard probe sweep"),
    ("22:11:07", "DEAUTH FLOOD", "17", "ch6 b2:0e", "8/s peak · 1 source"),
    ("22:10:44", "EVIL TWIN", "1", "ch6 9c:41", "same BSSID, new radio"),
    ("22:09:12", "KARMA PROBE", "31", "ch1", "probe responses, no SSID"),
]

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


class Geo:
    """Every number the layout needs, derived from the panel and the type ramp.

    Nothing here is a magic constant for one panel: rail width comes from the
    measured width of the longest pillar label, cell height from the measured
    content block, and row count from what the height actually allows.
    """

    def __init__(self, w, h):
        self.w, self.h = w, h
        short = min(w, h)
        if short <= 180:
            self.cls = "S"
            self.micro, self.body, self.title, self.readout = T5, T6, T8, T12
        elif short <= 260:
            self.cls = "M"
            self.micro, self.body, self.title, self.readout = T5, T6, T8, T12
        elif short <= 520:
            self.cls = "L"
            self.micro, self.body, self.title, self.readout = T6, T8, T12, T16
        else:
            self.cls = "XL"
            self.micro, self.body, self.title, self.readout = T6, T12, T16, T32
        self.m = {"S": 4, "M": 4, "L": 6, "XL": 8}[self.cls]
        self.iconscale = 1 if self.cls in ("S", "M") else 2
        self.icon_px = 8 * self.iconscale
        self.mh = font(self.micro).cell_h
        self.bh = font(self.body).cell_h
        self.th = font(self.title).cell_h
        self.rh = font(self.readout).cell_h
        self.status_h = self.mh + 2
        self.hints_h = self.mh + 2
        self.top = self.status_h + 1
        self.bottom = h - self.hints_h - 3

        # rail: icons only below L, icon + name from L up, width from the text
        self.rail_labels = self.cls in ("L", "XL")
        if self.rail_labels:
            self.rail_icon_x = self.m + 2
            self.rail_label_x = self.rail_icon_x + self.icon_px + 6
            lw = max(font(self.body).text_width(n) for n in PILLAR_NAME.values())
            self.rail = self.rail_label_x + lw + self.m
        else:
            self.rail = 12 if self.cls == "S" else 20
            self.rail_icon_x = 2 if self.cls == "S" else 6
            self.rail_label_x = 0

        self.x0 = self.rail + 1
        self.avail = w - self.x0 - self.m

        # cell metrics: label font is micro below L, body from L up
        self.lf = self.body if self.rail_labels else self.micro
        self.lh = font(self.lf).cell_h
        self.sub = self.cls != "S"
        self.pad = {"S": 3, "M": 4, "L": 3, "XL": 6}[self.cls]
        self.gap = 4 if self.cls in ("S", "M", "L") else 6
        self.cell_min_h = (2 * self.pad + self.icon_px + self.gap + self.lh +
                           (self.mh + 2 if self.sub else 0))

        self.cell_min = {"S": 76, "M": 96, "L": 120, "XL": 160}[self.cls]
        self.detail = 0
        if self.cls in ("L", "XL"):
            # the panel is sized from the widest line it has to show, so no
            # line is ever truncated: a clipped spec line is a lie about a part
            dfont = self.body if self.cls == "XL" else self.micro
            need = max(font(self.title).text_width(a[1]) for a in APPS)
            for scope, line, last in APP_EXTRA.values():
                need = max(need, font(dfont).text_width(scope),
                           font(dfont).text_width(line),
                           font(dfont).text_width(last) + 60)
            want = max(need + 2 * self.m, 240)
            for dw in (want, 240, 200):
                if self.avail - dw - self.m >= 3 * self.cell_min:
                    self.detail = dw
                    break
        grid_avail = self.avail - (self.detail + self.m if self.detail else 0)
        self.cols = max(1, min(5, grid_avail // self.cell_min))
        self.cell_w = grid_avail // self.cols

        # rows: what we need, capped by what the height allows
        need = (len(APPS) + self.cols - 1) // self.cols
        max_rows = max(1, (self.bottom - self.top) // self.cell_min_h)
        self.rows = min(need, max_rows)
        self.cell_h = (self.bottom - self.top) // self.rows

    def page_size(self):
        return self.cols * self.rows

    def pages(self):
        return (len(APPS) + self.page_size() - 1) // self.page_size()


class Signal:
    def __init__(self, sel_app=2):
        self.sel = sel_app

    # ---- shared chrome -------------------------------------------------
    def base(self, c, w, h):
        c.fill(0, 0, w, h, PAPER)

    def status_text(self, cls, batt="78%"):
        return {"S": batt,
                "M": f"SCOPE NONE  {batt}",
                "L": f"{BUILD}  SCOPE NONE  {batt}",
                "XL": f"{BUILD}  SCOPE NONE  {batt}"}[cls]

    def rail(self, c, g, active="OFF"):
        c.vline(g.rail, 0, g.h, HAIR)
        if g.rail_labels:
            item_h = g.bh + (10 if g.cls == "L" else 14)
            y = g.status_h + 4
            for p in PILLARS:
                on = p == active
                if on:
                    c.fill(0, y - 2, 3, item_h - 2, ACC)
                c.icon(ICONS[PILLAR_ICON[p]], g.rail_icon_x, y + 1, ACC if on else DIM,
                       scale=g.iconscale)
                c.text(g.rail_label_x, y + 2, PILLAR_NAME[p], g.body, ACC if on else DIM)
                y += item_h
            yb = g.h - g.hints_h - item_h
            c.icon(ICONS["sliders"], g.rail_icon_x, yb + 1, DIM, scale=g.iconscale)
            c.text(g.rail_label_x, yb + 2, "SYSTEM", g.body, DIM)
        else:
            pitch = 22 if g.cls == "S" else 26
            for i, p in enumerate(PILLARS):
                y = g.status_h + 4 + i * pitch
                on = p == active
                if on:
                    c.fill(0, y - 1, 2, g.icon_px + 2, ACC)
                c.icon(ICONS[PILLAR_ICON[p]], g.rail_icon_x, y, ACC if on else DIM)
            c.icon(ICONS["sliders"], g.rail_icon_x, g.h - g.hints_h - pitch, DIM)

    def status(self, c, g, left, right):
        c.text(g.x0 + 3, 2, left, g.micro, DIM)
        xb = g.w - g.m - g.icon_px
        c.icon(ICONS["battery"], xb, 1 + (g.status_h - g.icon_px) // 2, DIM, scale=g.iconscale)
        c.text_right(xb - 4, 2, right, g.micro, INK)
        c.hline(g.x0, g.status_h, g.w - g.x0 - g.m + 1, HAIR)

    def vscroll(self, c, g, top, height, first, visible, total):
        """A 2 px position bar at the panel edge, drawn only when the list
        does not all fit. It says "there is more" without stealing a row."""
        if visible >= total or height < 8:
            return
        x = g.w - 2
        c.vline(x, top, height, HAIR)
        h = max(6, height * visible // total)
        y = top + (height - h) * first // max(1, total - visible)
        c.fill(x, y, 2, h, DIM)

    def hints(self, c, g, items, note=None):
        y = g.h - g.hints_h + 1
        c.hline(g.x0, y - 2, g.w - g.x0 - g.m + 1, HAIR)
        limit = g.w - g.m
        if note:
            limit -= c.text_w(note, g.micro) + 10
        x = g.x0 + 3
        for key, label in items:
            kw = c.text_w(key, g.micro)
            lw = c.text_w(label, g.micro)
            if x + kw + 4 + lw > limit:
                break
            kx = c.text(x, y, key, g.micro, ACC)
            c.text(kx + 4, y, label, g.micro, DIM)
            x = kx + 4 + lw + 10
        if note:
            c.text_right(g.w - g.m, y, note, g.micro, DIM)

    # ---- launcher ------------------------------------------------------
    def launcher(self, c, w, h):
        g = Geo(w, h)
        self.base(c, w, h)
        self.rail(c, g, "OFF")
        self.status(c, g, DEVICE, self.status_text(g.cls))
        ps = g.page_size()
        page = self.sel // ps
        start = page * ps
        block = (2 * g.pad + g.icon_px + g.gap + g.lh +
                 (g.mh + 2 if g.sub else 0))
        for k, (icon, name, tag) in enumerate(APPS[start:start + ps]):
            i = start + k
            cx = g.x0 + (k % g.cols) * g.cell_w
            cy = g.top + (k // g.cols) * g.cell_h
            on = i == self.sel
            if on:
                c.fill(cx, cy, g.cell_w - 1, g.cell_h, HAIR)
                c.fill(cx, cy, 2, g.cell_h, ACC)
            off = max(0, (g.cell_h - block) // 2)
            iy = cy + off + g.pad
            c.icon(ICONS[icon], cx + g.pad + 2, iy, ACC if on else INK, scale=g.iconscale)
            c.text_right(cx + g.cell_w - g.pad - 2, iy + (g.icon_px - g.mh) // 2,
                         tag, g.micro, DIM)
            ly = iy + g.icon_px + g.gap
            c.text(cx + g.pad + 2, ly,
                   c.fit(name, g.lf, g.cell_w - 2 * g.pad - 4), g.lf,
                   ACC if on else INK, spacing=0 if g.rail_labels else 1)
            if g.sub:
                sub = APP_EXTRA.get(name, ("", "", ""))[0]
                if sub:
                    c.text(cx + g.pad + 2, ly + g.lh + 2,
                           c.fit(sub, g.micro, g.cell_w - 2 * g.pad - 4), g.micro, DIM)
        # hairlines between cells, drawn after the fills so they stay crisp
        grid_w = g.cell_w * g.cols
        for r in range(1, g.rows):
            y = g.top + r * g.cell_h
            if y < g.bottom:
                c.hline(g.x0, y, grid_w, HAIR)
        for col in range(1, g.cols):
            x = g.x0 + col * g.cell_w - 1
            for r in range(g.rows):
                y = g.top + r * g.cell_h
                c.vline(x, y + 1, min(g.cell_h - 2, g.bottom - y - 1), HAIR)
        if g.detail:
            self.app_detail(c, g, APPS[self.sel])
        note = f"{page + 1}/{g.pages()}" if g.pages() > 1 else None
        hints = [("ENTER", "OPEN"), ("ESC", "BACK"), ("TAB", "PILLAR")]
        self.hints(c, g, hints, note)

    def app_detail(self, c, g, app):
        icon, name, tag = app
        x = g.w - g.m - g.detail
        lim = g.bottom
        c.vline(x - g.m, g.top, lim - g.top, HAIR)
        f = g.body if g.cls == "XL" else g.micro
        fh = font(f).cell_h
        y = g.top + g.pad
        c.text(x, y, c.fit(name, g.title, g.detail - g.m), g.title, INK)
        y += g.th + 3
        c.text(x, y, PILLAR_NAME[tag], g.micro, DIM, spacing=1)
        y += g.mh + 5
        c.hline(x, y, g.detail - g.m, HAIR)
        y += 5
        scope, line, last = APP_EXTRA.get(name, ("", "", ""))
        for row in (scope, line):
            if y + fh > lim:
                return
            c.text(x, y, c.fit(row, f, g.detail - g.m), f, INK)
            y += fh + 3
        y += 3
        if y + fh <= lim:
            c.text(x, y, "LAST", g.micro, DIM, spacing=1)
            c.text(x + c.text_w("LAST", g.micro, 1) + 10, y,
                   c.fit(last, f, g.detail - g.m - 50), f, INK)
            y += max(fh, g.mh) + 7
        if y + g.mh + 3 <= lim:
            c.hline(x, y, g.detail - g.m, HAIR)
            y += 5
            c.text(x, y, "RECENT", g.micro, DIM, spacing=1)
            y += g.mh + 3
            for freq, mod, _addr, _count, rssi, _n in SCAN_ROWS:
                if y + fh > lim:
                    break
                c.text(x, y, freq, f, INK)
                c.text(x + c.text_w(freq, f) + 8, y, mod, f, DIM)
                c.text_right(x + g.detail - g.m, y, rssi, f, DIM)
                y += fh + 2

    # ---- scan ----------------------------------------------------------
    def scan(self, c, w, h):
        g = Geo(w, h)
        self.base(c, w, h)
        self.rail(c, g, "OFF")
        self.status(c, g, "SUB-GHZ", "433.92  SCOPE NONE")
        x0 = g.x0 + 3
        c.text(x0, g.top, "RSSI", g.micro, DIM, spacing=1)
        ny = g.top + g.mh + 1
        c.text(x0, ny, "-62", g.readout, INK)
        c.text(x0 + c.text_w("-62", g.readout) + 4, ny + g.rh - g.mh - 1, "dBm", g.micro, DIM)
        # waterfall, sized to the class, never scaled from a bitmap
        ww = {"S": 56, "M": 80, "L": 140, "XL": 220}[g.cls]
        wh = {"S": 30, "M": 44, "L": 64, "XL": 96}[g.cls]
        wx, wy = g.w - g.m - ww, g.top
        c.rect(wx, wy, ww, wh, HAIR)
        peak = max(WATERFALL)
        for i in range(ww - 2):
            v = WATERFALL[i % len(WATERFALL)]
            bh = max(1, v * (wh - 2) // peak)
            for yy in range(wy + wh - 1 - bh, wy + wh - 1):
                c.set(wx + 1 + i, yy, ACC if v == peak else DIM)
        py = max(ny + g.rh + 4, wy + wh + 4)
        c.text(x0, py, "SWEEP 433.92", g.micro, DIM)
        c.text_right(g.w - g.m, py, "62%", g.micro, INK)
        ty = py + g.mh + 3
        c.hline(x0, ty, g.w - x0 - g.m, HAIR)
        c.hline(x0, ty, (g.w - x0 - g.m) * 62 // 100, ACC)
        # list
        top = ty + 4
        row_h = g.bh + (3 if g.cls == "S" else 4)
        if g.detail:
            self.scan_detail(c, g, top)
        list_w = g.avail - (g.detail + g.m if g.detail else 0)
        nrows = min(len(SCAN_ROWS), max(0, (g.bottom - top) // row_h))
        for i, (freq, mod, addr, count, rssi, note) in enumerate(SCAN_ROWS[:nrows]):
            y = top + i * row_h
            on = i == 1
            if on:
                c.fill(g.x0, y - 1, list_w, row_h, HAIR)
                c.fill(g.x0, y - 1, 2, row_h, ACC)
            ink = ACC if on else INK
            c.text(x0, y, freq, g.body, ink)
            fx = x0 + c.text_w("433.92", g.body) + 6
            c.text(fx, y + (g.bh - g.mh) // 2, mod, g.micro, DIM)
            ax = fx + c.text_w("ASK", g.micro) + 6
            c.text(ax, y + (g.bh - g.mh) // 2, addr, g.micro, DIM)
            c.text_right(g.x0 + list_w - 4, y, rssi, g.body, ink)
        self.vscroll(c, g, top, g.bottom - top, 0, nrows, len(SCAN_ROWS))
        self.hints(c, g, [("SPACE", "STOP"), ("TAB", "SAVE"), ("ENTER", "DETAIL")],
                   f"{len(SCAN_ROWS)} CAPTURES")

    def scan_detail(self, c, g, top):
        x = g.w - g.m - g.detail
        lim = g.bottom
        c.vline(x - g.m, top - 4, lim - top + 4, HAIR)
        f = g.body if g.cls == "XL" else g.micro
        fh = font(f).cell_h
        freq, mod, addr, count, rssi, note = SCAN_ROWS[1]
        y = top
        c.text(x, y, "CAPTURE", g.micro, DIM, spacing=1)
        y += g.mh + 2
        c.text(x, y, freq, g.title, INK)
        y += g.th + 3
        c.text(x, y, f"{mod} · {addr}", f, INK)
        y += fh + 3
        c.text(x, y, f"RSSI {rssi} dBm · {count} hits", f, DIM)
        y += fh + 6
        c.hline(x, y, g.detail - g.m, HAIR)
        y += 5
        for line in (note, "first seen 22:13:51", "last seen 22:14:03", "payload 24 bit"):
            if y + fh > lim:
                return
            c.text(x, y, c.fit(line, f, g.detail - g.m), f, INK)
            y += fh + 3
        y += 4
        if y + g.mh + 8 > lim:
            return
        c.hline(x, y, g.detail - g.m, HAIR)
        y += 5
        c.text(x, y, "BITS", g.micro, DIM, spacing=1)
        y += g.mh + 3
        bits = "1010 0011 1100 0101 0110 1001"
        for i, ch in enumerate(bits):
            if ch == " ":
                continue
            bx = x + i * 5
            if bx + 4 > x + g.detail - g.m:
                break
            c.fill(bx, y, 4, 4, ACC if ch == "1" else HAIR)

    # ---- watchdog ------------------------------------------------------
    def watchdog(self, c, w, h):
        g = Geo(w, h)
        self.base(c, w, h)
        self.rail(c, g, "DEF")
        self.status(c, g, "WATCHDOG", "ch6 2.4G  PASSIVE")
        x0 = g.x0 + 3
        # as many readouts as fit the widest sub-label: a clipped "clone
        # FreeWifi_5G" reads as a bug, three clean columns do not
        sub_w = max(c.text_w(s, g.micro) for _l, _n, s in READOUTS)
        avail_w = g.w - x0 - g.m
        n = 2
        if g.cls in ("L", "XL"):
            for cand in (4, 3):
                if avail_w // cand - 6 >= sub_w:
                    n = cand
                    break
        cw = avail_w // n
        for i, (label, num, sub) in enumerate(READOUTS[:n]):
            cx = x0 + i * cw
            c.text(cx, g.top, label, g.micro, DIM, spacing=1)
            c.text(cx, g.top + g.mh + 1, num, g.readout, ACC if i == 0 else INK)
            sy = g.top + g.mh + 1 + g.rh + 1
            c.text(cx, sy, c.fit(sub, g.micro, cw - 6), g.micro, DIM)
            if i:
                c.vline(cx - g.m, g.top, g.mh + g.rh + g.mh + 6, HAIR)
        y = g.top + g.mh + 1 + g.rh + g.mh + 8
        c.hline(g.x0, y, g.w - g.x0 - g.m, HAIR)

        # split the rest of the panel between the spark and the event list, so
        # a tall panel shows more history instead of more empty paper
        hdr = g.cls in ("L", "XL")
        base_row = g.bh + (4 if hdr else 2)
        foot = g.mh + 6 if g.cls != "S" else 2
        nev = len(EVENTS)
        bars_top = y + 4
        pre = 6 + (0 if g.cls == "S" else g.mh + 5) + (g.mh + 3 if hdr else 0)
        sh_min = {"S": 16, "M": 24, "L": 40, "XL": 64}[g.cls]
        sh_max = {"S": 20, "M": 36, "L": 120, "XL": 160}[g.cls]
        space = g.bottom - bars_top
        sh = max(sh_min, min(sh_max, space - pre - nev * base_row))
        list_top = bars_top + sh + pre
        row_h = max(base_row, min(g.bh + 8, (g.bottom - list_top) // nev))
        bars(c, x0, bars_top, g.w - x0 - g.m, sh, SPARK, DIM, ACC, gap=1)
        y = bars_top + sh + 6
        if g.cls != "S":
            # the S panel has no room for the axis label; its first readout
            # already says "/ 60s"
            c.text_right(g.w - g.m, y, "60s", g.micro, DIM)
            y += g.mh + 5
        else:
            y += 2

        tw = c.text_w("22:14:03", g.micro)
        ex = x0 + tw + 10
        cnt_w = c.text_w("142", g.micro if hdr else g.body) + 8
        cxr = g.w - g.m
        if hdr:
            nx = ex + int((cxr - ex) * 0.42)
            ew = nx - ex - 12
            nw = cxr - cnt_w - nx - 12
        else:
            nx, nw = 0, 0
            ew = cxr - cnt_w - ex - 6
        if hdr:
            c.text(x0, y, "TIME", g.micro, DIM, spacing=1)
            c.text(ex, y, "EVENT", g.micro, DIM, spacing=1)
            c.text(nx, y, "NOTE", g.micro, DIM, spacing=1)
            c.text_right(cxr, y, "COUNT", g.micro, DIM, spacing=1)
            y += g.mh + 3
            c.hline(g.x0, y - 2, g.w - g.x0 - g.m, HAIR)
        nrows = min(nev, max(0, (g.bottom - y) // row_h))
        for i, (t, kind, cnt, where, note) in enumerate(EVENTS[:nrows]):
            c.text(x0, y, t, g.micro, DIM)
            c.text(ex, y, c.fit(kind, g.micro, ew), g.micro, ALERT if i == 0 else INK)
            if hdr:
                c.text(nx, y, c.fit(note, g.micro, nw), g.micro, DIM)
            c.text_right(cxr, y, cnt, g.micro if hdr else g.body, INK if i else ALERT)
            y += row_h
        self.vscroll(c, g, y - nrows * row_h, nrows * row_h, 0, nrows, nev)
        self.hints(c, g, [("TAB", "DETAIL"), ("E", "EVIDENCE"), ("SPACE", "FREEZE")],
                   "EVID 0x1F2A")

    # ---- dialog --------------------------------------------------------
    def dialog(self, c, w, h):
        g = Geo(w, h)
        self.launcher(c, w, h)
        c.dim(PAPER)
        sheet = g.cls in ("S", "M")
        bw = w if sheet else min(w - 2 * g.m, 640)
        bx = 0 if sheet else (w - bw) // 2
        tx = bx + (g.x0 + 3 if sheet else g.m)
        # the wrap is measured against the box, never against the screen, so a
        # line can never run past the panel it lives in
        cols = max(12, (bx + bw - g.m - tx) // font(g.body).advance)
        lines = wrap(SCOPE_BODY, cols)
        b1, b2 = "GRANT SCOPE", "STAY PASSIVE"
        w1 = c.text_w(b1, g.micro) + 12
        w2 = c.text_w(b2, g.micro) + 12
        note = "DECISION IS LOGGED"
        nw = c.text_w(note, g.micro)
        ph = (g.mh + 2) + g.bh + len(lines) * (g.bh + 2) + g.mh + 8 + g.bh + g.m + 2
        py = h - ph if sheet else (h - ph) // 2
        c.fill(bx, py, bw, ph, PAPER)
        if not sheet:
            c.rect(bx, py, bw, ph, DIM)
        c.fill(bx, py, bw, 2, ACC)
        y = py + 6
        c.text(tx, y, "TRANSMIT GATED", g.micro, ACC, spacing=1)
        c.text_right(bx + bw - g.m, y, "ID 0x1F2A", g.micro, DIM)
        y += g.mh + 6
        for line in lines:
            c.text(tx, y, line, g.body, INK)
            y += g.bh + 2
        by = py + ph - g.bh - g.m
        x1 = bx + bw - g.m - w1
        x2 = x1 - 6 - w2
        c.fill(x1, by, w1, g.bh, ACC)
        c.text(x1 + 6, by + (g.bh - g.mh) // 2, b1, g.micro, PAPER)
        c.rect(x2, by, w2, g.bh, DIM)
        c.text(x2 + 6, by + (g.bh - g.mh) // 2, b2, g.micro, INK)
        ny = by + (g.bh - g.mh) // 2
        if tx + nw + 8 < x2:
            c.text(tx, ny, note, g.micro, DIM)
        else:
            c.text(tx, by - g.mh - 4, note, g.micro, DIM)


# =================================================================== intro
# label, measured time, what the step actually talks to
BOOT_STEPS = [
    ("DISPLAY", "8 ms", "ST7789 · SPI 40 MHz"),
    ("PSRAM", "2 ms", "4 MB · octal"),
    ("STORAGE", "31 ms", "microSD · 412 MB free"),
    ("RADIO CC1101", "64 ms", "SPI2 · 300-928 MHz"),
    ("NFC PN532", "12 ms", "I2C · ISO14443A"),
    ("DEVICE KEY", "4 ms", "eFuse · none"),
]


class Intro:
    """The boot sequence. Every line is a real step and the spine only advances
    when a step returns. Nothing here is on a timer except the minimum dwell
    that keeps the mark from flashing for a single frame."""

    def frame(self, c, w, h, stage, done=0, fail=None, skipped=False):
        g = Geo(w, h)
        c.fill(0, 0, w, h, PAPER)
        total = len(BOOT_STEPS)
        if fail is not None:
            prog = fail / total
        elif stage == "ready":
            prog = 1.0
        else:
            prog = done / total
        c.fill(0, 0, 2, max(2, int((h - 2) * prog)), ACC)

        x = max(10, w // 18)
        # the wordmark is the one place the readout face is allowed to be a
        # title: on 320 px and up it is what makes the splash land. At 240x135
        # a 24 px wordmark eats a sixth of the panel, so S keeps the 8x16.
        tf = g.title if g.cls == "S" else g.readout
        th = font(tf).cell_h
        stepf = g.body if g.cls in ("L", "XL") else g.micro
        sh = font(stepf).cell_h
        pitch = sh + (6 if g.cls in ("L", "XL") else 1)
        bottom_m = max(8, g.m)
        # at 240x135 there is no room for a board line or a section label:
        # the version line already carries the board, and six step rows are
        # worth more than two headings
        wide = g.cls != "S"

        y = bottom_m
        c.text(x, y, "QAREEN", tf, INK)
        y += th + 2
        ver = (f"{BUILD}  ESP32-S3  T-EMBED CC1101  {w}x{h}" if g.cls in ("L", "XL")
               else f"{BUILD}  ESP32-S3  T-EMBED  {w}x{h}")
        ver = c.fit(ver, g.micro, w - 2 * x)
        c.text(x, y, ver, g.micro, DIM)
        if stage == "mark":
            # the cursor is the only motion in the whole system
            c.fill(x + c.text_w(ver, g.micro) + 4, y + 1, 5, g.mh - 2, ACC)
            c.text_right(w - x, h - bottom_m - g.mh, f"{DEVICE}  {BUILD}", g.micro, HAIR)
            return
        y += g.mh + 5
        c.hline(x, y, w - 2 * x, HAIR)
        y += 7

        if wide and stage in ("board", "selftest", "ready", "fail"):
            board = f"BOARD  T-EMBED CC1101  ST7789 {w}x{h}  SPI 40 MHz"
            c.text(x, y, c.fit(board, g.micro, w - 2 * x), g.micro, INK)
            y += g.mh + 6
        if stage == "board":
            prof = ("PROFILE  t-embed-cc1101  ·  no scope  ·  no device key" if wide
                    else "t-embed-cc1101  ·  no scope")
            c.text(x, y, c.fit(prof, g.micro, w - 2 * x), g.micro, DIM)
            return

        # the footer is budgeted from the bottom edge, so nothing is clipped
        if stage == "fail":
            flines = 2 if not wide else 3
        elif stage == "ready":
            flines = 1 if g.cls == "S" else 2
        else:
            flines = 1
        fy = h - bottom_m - flines * (g.mh + 2)

        if stage in ("selftest", "ready", "fail"):
            avail = fy - 4 - y
            lab = g.mh + 4 if wide else 0
            n = min(total, max(1, (avail - lab) // pitch))
            if wide:
                # a six-row log would strand at the top edge of a taller panel,
                # so the label travels with the block and the pair is centred
                block = lab + n * pitch
                y += max(0, (avail - block) // 2)
            if wide:
                c.text(x, y, "SELF TEST", g.micro, DIM, spacing=1)
                y += g.mh + 4
            start = 0
            if fail is not None and fail >= n:
                start = fail - n + 1
            for k in range(n):
                i = start + k
                if i >= total:
                    break
                label, ms, note = BOOT_STEPS[i]
                row_y = y + k * pitch
                if i == fail:
                    c.fill(x - 3, row_y, w - 2 * x + 6, sh, ALERT)
                    c.text(x, row_y, label, stepf, PAPER)
                    c.text_right(w - x, row_y, "FAIL", stepf, PAPER)
                    continue
                if i < done:
                    res, col = f"OK  {ms}", INK
                elif i == done and fail is None and stage == "selftest":
                    res, col = "....", ACC
                elif stage == "ready":
                    res, col = f"OK  {ms}", INK
                else:
                    res, col = "", DIM
                c.text(x, row_y, label, stepf,
                       INK if (i < done or stage == "ready") else DIM)
                if wide:
                    nx = x + int((w - 2 * x) * 0.40)
                    rw = c.text_w("OK  64 ms", stepf) + 16
                    c.text(nx, row_y, c.fit(note, g.micro, w - x - nx - rw),
                           g.micro, HAIR if i >= done and stage != "ready" else DIM)
                if res:
                    c.text_right(w - x, row_y, res, stepf, col)

        if stage == "selftest":
            c.text_right(w - x, fy, "any key to skip", g.micro, DIM)
        elif stage == "ready":
            c.text(x, fy, "READY", g.micro, ACC, spacing=1)
            sub = ("scope none · unsigned" if not wide
                   else "scope none · unsigned · radio idle")
            c.text(x + c.text_w("READY", g.micro, 1) + 12, fy, sub, g.micro, DIM)
            if flines > 1:
                c.text(x, fy + g.mh + 2, "any key opens the launcher", g.micro, DIM)
            else:
                c.text_right(w - x, fy, "any key", g.micro, DIM)
        elif stage == "fail":
            c.text(x, fy, "RADIO CC1101 did not answer on SPI", g.micro, ALERT)
            c.text(x, fy + g.mh + 2, "hold BOOT to continue without radio", g.micro, INK)
            if flines > 2:
                c.text(x, fy + 2 * (g.mh + 2),
                       "boot halted · nothing else was checked", g.micro, DIM)
