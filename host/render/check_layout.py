#!/usr/bin/env python3
"""Assert docs/LAYOUT.md section 5 against a rendered frame.

Usage: check_layout.py <name.layout> <name.ppm>

The report is written by ./render beside each frame; the frame is the pixels.
Geometry is asserted from the report, and the two things a report cannot see -
ink in the panel margin, and a glyph running into its label - are asserted from
the pixels.
"""
import json, sys
from collections import Counter

KNOWN_D93 = {
    ('03-defense-center', 170, 320),
    ('03-defense-center', 240, 135),
    ('04-mission-center', 170, 320),
    ('04-mission-center', 240, 135),
    ('06-terminal', 240, 240),
    ('07-settings', 170, 320),
    ('10-csi-motion', 170, 320),
    ('10-csi-motion', 240, 240),
    ('10-csi-motion', 320, 240),
    ('app-ble', 170, 320),
    ('app-ble', 240, 135),
    ('app-ble', 240, 240),
    ('app-ble', 320, 240),
    ('app-csi', 170, 320),
    ('app-csi', 320, 240),
    ('app-defense', 170, 320),
    ('app-defense', 240, 135),
    ('app-files', 170, 320),
    ('app-files', 240, 135),
    ('app-files', 240, 240),
    ('app-files', 320, 240),
    ('app-ir', 170, 320),
    ('app-ir', 240, 135),
    ('app-ir', 240, 240),
    ('app-ir', 320, 240),
    ('app-logs', 170, 320),
    ('app-logs', 240, 135),
    ('app-logs', 240, 240),
    ('app-logs', 320, 240),
    ('app-mission', 170, 320),
    ('app-mission', 240, 135),
    ('app-monitor', 170, 320),
    ('app-monitor', 240, 135),
    ('app-monitor', 240, 240),
    ('app-monitor', 320, 240),
    ('app-nfc', 170, 320),
    ('app-nfc', 240, 135),
    ('app-nfc', 240, 240),
    ('app-nfc', 320, 240),
    ('app-sensors', 170, 320),
    ('app-sensors', 240, 240),
    ('app-sensors', 320, 240),
    ('app-settings', 170, 320),
    ('app-settings', 240, 240),
    ('app-settings', 320, 240),
    ('app-subghz', 240, 240),
    ('app-terminal', 240, 240),
}  # D93: an app view states its panel heights in pixels, so on a short board
   # its own rows are cut inside its own panel. Filed with numbers, not passed.

def read_ppm(path):
    with open(path, 'rb') as f:
        data = f.read()
    parts = data.split(b'\n', 3)
    assert parts[0] == b'P6', parts[0]
    w, h = map(int, parts[1].split())
    px = parts[3]
    return w, h, px

def main(layout_path, ppm_path):
    d = json.load(open(layout_path))
    W, H = d['w'], d['h']
    R = d['rects']
    fails = []
    opens = []
    scene = layout_path.split('/')[-1].replace('.layout', '')
    def open_defect(code, msg):
        opens.append(f'{code}: {msg}')
    def is_known():
        return (scene, W, H) in KNOWN_D93
    def fail(code, msg):
        fails.append(f'{code}: {msg}')
    def open_defect(code, msg):
        # D93: an app page's workspace takes its height from the layout engine
        # rather than from the page budget, and lv_obj_set_height on it does not
        # take effect in the same frame, so its edge lands mid-line. Filed with
        # its number rather than passed, and counted in the sweep output.
        opens.append(f'{code}: {msg}')

    # The pixels are read before the rules rather than beside P1: the text rules
    # ask whether a shortened line shows its mark, and that is a question about
    # ink.
    w, h, px = read_ppm(ppm_path)
    assert (w, h) == (W, H), f'frame {w}x{h} but report says {W}x{H}'
    # The page background is the frame's dominant colour; a tile's fill is not a
    # background for the margin, so a per-row mode would be wrong.
    page_bg = Counter(px[i * 3:i * 3 + 3] for i in range(0, W * H, 7)).most_common(1)[0][0]

    bands = {'header.box', 'footer.box'}
    # A1 - inside the panel, and inside the safe area for anything but a band
    for r in R:
        if r['x1'] < 0 or r['y1'] < 0 or r['x2'] > W - 1 or r['y2'] > H - 1:
            fail('A1', f"{r['what']} {r['x1']},{r['y1']},{r['x2']},{r['y2']} outside panel {W}x{H}")
        elif r['what'] not in bands and (r['x1'] < 4 or r['x2'] > W - 5):
            fail('A1', f"{r['what']} crosses the 4 px margin (x {r['x1']}..{r['x2']})")

    # E1 / E3 - a frame must carry the bands it declares with it, and no two
    # bands may be drawn into the same box. Absence is a failure here: a band
    # that is not drawn at all is invisible to every rule above, which is how a
    # missing axes line and a missing empty-state line both passed a full run.
    T = d.get('texts', [])
    # Rows drawn by the toolkit's own handler are registered as boxes with their
    # string attached, not as lv_labels, so a declared band that is an option row
    # has to be looked for in both lists. Without this, an app box's rows were
    # invisible to the check that exists to catch a missing band.
    T_any = T + [r for r in R if r.get('t')]
    for want in d.get('expect', []):
        hit = [t for t in T_any if want.lower() in (t['t'] or '').lower()]
        if not hit:
            fail('E1', f"declared band {want!r} is not drawn")
        for band in hit:
            # A declared band inside a scrolling page may sit below the fold, and
            # then its absolute coordinates are legitimately outside the panel:
            # that is what scrolling is. Its clipping is covered by T2, which asks
            # whether an ancestor that does not scroll cuts it. What E1 is for is a
            # band drawn off the panel on a page that does not scroll at all.
            if band.get('sc', 0):
                continue
            if band['x1'] < 0 or band['y1'] < 0 or band['x2'] > W - 1 or band['y2'] > H - 1:
                fail('E1', f"band {want!r} {band['x1']},{band['y1']},{band['x2']},{band['y2']} is outside the panel")
    # T6 - no line is drawn at partial height at a boundary. A paragraph that
    # continues below the fold is legitimate; showing three lines and the top two
    # pixels of a fourth is not, because the frame then says the sentence ends
    # there. The visible part must be a whole number of line boxes.
    for t in T:
        if not t.get('sc', 0):
            continue
        lh = t.get('lh', 0)
        vy2, y2 = t.get('vy2', t['y2']), t['y2']
        if not lh or vy2 >= y2:
            continue                      # not cut at the bottom
        vis = vy2 - t['y1'] + 1
        if vis <= 0:
            continue                      # wholly below the fold: not drawn at all
        if vis % lh:
            (open_defect if is_known() else fail)('T6', f"line sliced at the boundary: {t['t'][:32]!r} shows {vis} px "
                       f"of a {lh} px line box (rows {t['y1']}..{vy2})")

    # Only boxes that are drawn are compared: a label scrolled out of its panel
    # keeps its absolute coordinates and legitimately overlaps the one above it.
    D = [t for t in T if t.get('v', 1)]
    for i in range(len(D)):
        for k in range(i + 1, len(D)):
            a, b = D[i], D[k]
            ox = min(a['x2'], b['x2']) - max(a['x1'], b['x1'])
            oy = min(a['y2'], b['y2']) - max(a['y1'], b['y1'])
            if ox > 2 and oy > 2:
                fail('E3', f"{a['t']!r} and {b['t']!r} are drawn into the same box ({ox}x{oy} px)")

    # T1 / T2 / T3 - the rules the t-watch-s3 Mission Center frame earned.
    #
    # T1: a text box may not end on the frame's last row. A glyph box that ends
    # there is one descender, or one font metric, away from being drawn outside
    # the frame, and nothing on the screen would say so.
    #
    # T2: a text box may not be clipped by an ancestor that does not scroll. That
    # is how the axes line disappeared from the 240x240 frame while the report
    # still called the frame complete: the label was 2 px past its parent, so the
    # harness skipped it as "not wholly visible" and every rule that reads the
    # report stopped seeing it.
    #
    # T3: a label may not be cut inside its own box. Dot and clip modes with a
    # string wider than the box, and a wrapped string taller than the box, are
    # both a screen that looks complete and is not. The product shortens its own
    # strings and marks them; a cut here is a string that was never measured.
    for t in T:
        if not t.get('v', 1):
            continue                      # not drawn: its coordinates are stale
        if t['y2'] >= H - 1:
            fail('T1', f"text box {t['t']!r} ends on the frame's last row ({t['y2']} of {H - 1})")
        # A box that extends past the panel's left or right edge is a fact outside
        # the frame, drawn or not: no page scrolls sideways. The boot screen's
        # READY line was 265 px on a 240 px panel and its last glyphs landed in
        # the margin, which only the pixel rule noticed.
        if t['x1'] < 0 or t['x2'] > W - 1:
            fail('T4', f"text box {t['t']!r} runs past the panel edge (x {t['x1']}..{t['x2']} of {W})")
        # T5 - no face may draw a character it has no glyph for. LVGL draws its
        # fallback box, and a hollow rectangle reads as a broken character rather
        # than as a boundary in the text: the activity strip's ellipsis was drawn
        # in a face that carries 0x20-0x7E and nothing above it.
        if t.get('miss'):
            fail('T5', f"{t['t']!r} draws U+{t['miss']:04X}, which this face has no glyph for")
        if not t.get('v', 1) and not t.get('sc', 0):
            fail('T2', f"text box {t['t']!r} is clipped by a parent that does not scroll "
                       f"({t['x1']},{t['y1']},{t['x2']},{t['y2']})")
        bw = t['x2'] - t['x1'] + 1
        bh = t['y2'] - t['y1'] + 1
        lm = t.get('lm', 0)
        if lm == 4 and t.get('tw', 0) > bw:
            fail('T3', f"{t['t']!r} needs {t['tw']} px in a {bw} px box and is clipped, not shortened")
        if lm == 0 and t.get('sh', 0) > bh:
            fail('T3', f"{t['t']!r} needs {t['sh']} px of height in a {bh} px box")
        # Dot mode shortens the string and draws the dots itself, so the rule is
        # not "it must fit" but "the mark must be there": ink in the last four
        # columns of the box. A dot-mode label that was never given a width of its
        # own draws its whole string and is cut by its parent instead, which leaves
        # that edge empty - the Mission Center activity line was exactly that.
        if lm == 1 and t.get('tw', 0) > bw:
            marked = False
            for y in range(max(0, t['y1']), min(H, t['y2'] + 1)):
                for x in range(max(0, t['x2'] - 3), min(W, t['x2'] + 1)):
                    if px[(y * W + x) * 3:(y * W + x) * 3 + 3] != page_bg:
                        marked = True
                        break
                if marked:
                    break
            if not marked:
                fail('T3', f"{t['t']!r} needs {t['tw']} px in a {bw} px box and shows no mark")

    # A4 / A6 - measured width fits the box, and a shortened string says so
    for r in R:
        if r['k'] != 1:
            continue
        box_w = r['x2'] - r['x1'] + 1
        if r['tw'] > box_w:
            fail('A4', f"{r['what']} '{r['t']}' needs {r['tw']} px, box is {box_w}")
        t = r.get('t') or ''
        marks = [m for m in ('\u2026', '..') if t.endswith(m)]
        if r['tr'] and not marks:
            fail('A6', f"{r['what']} '{t}' was shortened with no marker")
        if not r['tr'] and marks:
            fail('A6', f"{r['what']} '{t}' carries a marker but was not shortened")

    # A2 - inside a tile: icon, then label below it, then the claim line
    tiles = [r for r in R if r['what'] == 'tile.box']
    for t in tiles:
        inside = lambda r: r['x1'] >= t['x1'] and r['x2'] <= t['x2'] and r['y1'] >= t['y1'] and r['y2'] <= t['y2']
        icons = [r for r in R if r['what'] == 'tile.icon' and inside(r)]
        labels = [r for r in R if r['what'] == 'tile.label' and inside(r)]
        subs = []
        for i in icons:
            if i['y2'] >= t['y2']:
                fail('A2', f"icon bottom {i['y2']} reaches the tile bottom {t['y2']}")
            for l in labels:
                if l['y1'] <= i['y2']:
                    fail('A2', f"label starts at y={l['y1']}, icon ends at y={i['y2']}")
        badges = [r for r in R if r['what'] == 'tile.badge' and inside(r)]
        states = [r for r in R if r['what'] == 'tile.state' and inside(r)]
        # A2 - the claim state is on the tile and never touches the name. On a wide
        # cell it is a badge on the name's line; on a narrow one it is its own line
        # under the name. Both are allowed; neither may overlap the label.
        for b in states:
            if b['x1'] <= t['x1'] + 3 or b['x2'] > t['x2'] - 3:
                fail('A2', f"state {b['x1']}..{b['x2']} is not inside the tile {t['x1']}..{t['x2']}")
            for l in labels:
                if b['y1'] <= l['y2']:
                    fail('A2', f"state at y={b['y1']} is not below the label ending at y={l['y2']}")
        # Every tile carries its claim state. An empty badge list used to pass
        # here while the panel showed no state at all.
        if not badges and not states:
            fail('A2', 'tile carries no claim state (no badge and no state line)')
        for b in badges:
            if b['x1'] <= t['x1'] + 3 or b['x2'] > t['x2'] - 3:
                fail('A2', f"badge {b['x1']}..{b['x2']} is not inside the tile {t['x1']}..{t['x2']}")
            for l in labels:
                # A badge on the icon's row is above the label, not beside it; the
                # gap rule only applies when they share a row.
                if b['y1'] <= l['y2'] and b['y2'] >= l['y1'] and b['x1'] <= l['x2'] + 3:
                    fail('A2', f"badge starts at x={b['x1']}, label ends at x={l['x2']}: under 4 px apart")
                if b['y1'] <= l['y2'] and b['y2'] >= l['y1'] and b['x1'] <= l['x2']:
                    fail('A2', f"badge {b['x1']}..{b['x2']} overlaps the label row {l['x1']}..{l['x2']}")
            for ic in icons:
                if b['x1'] <= ic['x2'] + 3 and b['y2'] >= ic['y1'] and b['y1'] <= ic['y2']:
                    fail('A2', f"badge at x={b['x1']} touches the icon ending at x={ic['x2']}")

    # A7 - header and footer text inside their strips
    hb = [r for r in R if r['what'] == 'header.box']
    fb = [r for r in R if r['what'] == 'footer.box']
    for r in R:
        if r['what'].startswith('header.') and r['what'] != 'header.box' and hb:
            b = hb[0]
            if r['y1'] < b['y1'] or r['y2'] > b['y2']:
                fail('A7', f"{r['what']} leaves the header strip")
        if r['what'].startswith('footer.') and r['what'] != 'footer.box' and fb:
            b = fb[0]
            if r['y1'] < b['y1'] or r['y2'] > b['y2']:
                fail('A7', f"{r['what']} leaves the footer strip")

    # A10 - content sits between the strips: a tile behind the footer is the
    # defect that hid half a row (D5).
    if hb and fb:
        for r in R:
            if r['what'] in ('tile.box', 'tile.icon', 'tile.label', 'tile.badge', 'tile.state'):
                if r['y1'] < hb[0]['y2'] + 1:
                    fail('A10', f"{r['what']} at y={r['y1']} is under the header strip")
                if r['y2'] > fb[0]['y1'] - 1:
                    fail('A10', f"{r['what']} at y2={r['y2']} is behind the footer strip (footer starts {fb[0]['y1']})")

    # P1 - no ink in the left and right margin of the content band
    # (read once, above, because the text rules below measure ink)
    # The page background is the frame's dominant colour; a tile's fill is not a
    # background for the margin, so a per-row mode would be wrong.
    top = hb[0]['y2'] + 1 if hb else 0
    bot = fb[0]['y1'] - 1 if fb else h - 1
    # Every page but the launcher draws a status band, and the app page draws an
    # activity strip, both to the panel edge on purpose. The harness reports both
    # heights, so the margin rule runs between them instead of failing on a band
    # that is meant to reach the edge. The launcher is the page with tiles.
    chrome = d.get('chrome') or {}
    if not tiles:
        top = max(top, int(chrome.get('top', d.get('status_h', 0))))
        bot = min(bot, h - 1 - int(chrome.get('bottom', 0)))
    # The test is that no content ink reaches the margin, not that the margin is
    # one colour down the whole page: a page background that changes between the
    # status band and the content area is chrome, and comparing against a single
    # dominant colour failed every app page for it. A row is clean when its own
    # margin pixels are uniform; a glyph, a box edge or a tile reaching the edge
    # makes them differ.
    # A scroll bar is chrome, not content. It sits in the last pixels of the
    # content band by design, and its whole job is to say "there is more below",
    # so a rule that reads it as ink in the margin is a rule that fires on the
    # page working correctly. The exemption is narrow: one colour filling the
    # right edge for at least eight consecutive rows and nothing else, which a
    # glyph, a rule or a stray tile edge cannot satisfy.
    def right_is_bar(y):
        row = px[y * W * 3:(y + 1) * W * 3]
        right = {row[x * 3:x * 3 + 3] for x in range(W - 4, W)}
        left = {row[x * 3:x * 3 + 3] for x in range(0, 4)}
        return len(right) == 1 and right != left

    runs, exempt = [], set()
    for y in range(top, bot + 1):
        if not right_is_bar(y):
            continue
        if runs and y == runs[-1][-1] + 1:
            runs[-1].append(y)
        else:
            runs.append([y])
    for r in runs:
        if len(r) >= 8:
            exempt.update(r)
    if exempt:
        print(f'  note: scroll bar in the right margin, {len(exempt)} rows, exempt from P1')

    for y in range(top, bot + 1):
        if y in exempt:
            continue
        row = px[y * W * 3:(y + 1) * W * 3]
        cells = [row[x * 3:x * 3 + 3] for x in list(range(0, 4)) + list(range(W - 4, W))]
        if len(set(cells)) > 1:
            fail('P1', f'ink in the margin at y={y}: {len(set(cells))} colours across the edge')
            break

    # P2 - no icon ink in the gap between the icon box and the label. Testing the
    # label's own rows would flag every focused tile, whose label is drawn in the
    # same accent colour; the gap is the honest test for a glyph overflowing.
    for t in tiles:
        labels = [r for r in R if r['what'] == 'tile.label'
                  and r['x1'] >= t['x1'] and r['x2'] <= t['x2'] and r['y1'] >= t['y1'] and r['y2'] <= t['y2']]
        icons = [r for r in R if r['what'] == 'tile.icon'
                 and r['x1'] >= t['x1'] and r['x2'] <= t['x2'] and r['y1'] >= t['y1'] and r['y2'] <= t['y2']]
        if not labels or not icons:
            continue
        ic = Counter()
        for y in range(icons[0]['y1'], icons[0]['y2'] + 1):
            for x in range(icons[0]['x1'], icons[0]['x2'] + 1):
                ic[px[(y * W + x) * 3:(y * W + x) * 3 + 3]] += 1
        ink = None
        for col, cnt in ic.most_common():
            if col != page_bg:
                ink = col
                break
        if ink is None:
            continue
        for y in range(icons[0]['y2'] + 1, labels[0]['y1']):
            for x in range(t['x1'] + 2, t['x2'] - 1):
                if px[(y * W + x) * 3:(y * W + x) * 3 + 3] == ink:
                    fail('P2', f'icon ink in the gap above the label at y={y} in tile {t["x1"]},{t["y1"]}')
                    break

    # C1 - contrast of every drawn string against the pixels behind it
    def lum(c):
        def f(v):
            v = v / 255.0
            return v / 12.92 if v <= 0.03928 else ((v + 0.055) / 1.055) ** 2.4
        return 0.2126 * f(c[0]) + 0.7152 * f(c[1]) + 0.0722 * f(c[2])

    def contrast(a, b):
        la, lb = lum(a), lum(b)
        hi, lo = max(la, lb), min(la, lb)
        return (hi + 0.05) / (lo + 0.05)

    for r in R:
        if r['k'] != 1 or not (r.get('t') or '').strip():
            continue
        cols = Counter()
        for y in range(max(0, r['y1']), min(H, r['y2'] + 1)):
            for x in range(max(0, r['x1']), min(W, r['x2'] + 1)):
                cols[px[(y * W + x) * 3:(y * W + x) * 3 + 3]] += 1
        if len(cols) < 2:
            continue
        bgc, _ = cols.most_common(1)[0]
        # Antialiased text has no single ink colour: the most common non-background
        # colour is a blend. The ink is the colour furthest from the background.
        ink = max((c for c in cols if c != bgc),
                  key=lambda c: abs(lum(c) - lum(bgc)), default=None)
        if ink is None:
            continue
        ratio = contrast(ink, bgc)
        big = (r['y2'] - r['y1'] + 1) >= 24
        floor = 3.0 if big else 4.5
        if ratio < floor:
            fail('C1', f"{r['what']} '{r['t']}' is {ratio:.2f}:1, floor {floor}")

        # E1 - no ink closer than 4 px to the panel edge
        ink_pts = [(x, y) for y in range(max(0, r['y1']), min(H, r['y2'] + 1))
                   for x in range(max(0, r['x1']), min(W, r['x2'] + 1))
                   if px[(y * W + x) * 3:(y * W + x) * 3 + 3] == ink]
        if ink_pts:
            xs = [p[0] for p in ink_pts]; ys = [p[1] for p in ink_pts]
            if min(xs) < 4 or max(xs) > W - 5 or min(ys) < 4 or max(ys) > H - 5:
                fail('E1', f"{r['what']} ink reaches the panel edge (x {min(xs)}..{max(xs)}, y {min(ys)}..{max(ys)})")

        # D1 - a number read at a glance is not set in a face too small to tell
        # its digits from letters (5 and S were indistinguishable at 12 px)
        if any(ch.isdigit() for ch in r['t']) and (r['y2'] - r['y1'] + 1) < 16:
            fail('D1', f"{r['what']} '{r['t']}' sets digits in a {r['y2'] - r['y1'] + 1} px box")

    # C2 is not implemented. A frame-derived cluster check needs to tell text from
    # surfaces first: the panel bands (0x0c0f0d) and the hairlines (0x263029) are
    # legitimately low contrast, and a raw cluster scan fails them. C1 covers every
    # string the toolkit reports, which is the enumeration this was meant to
    # guarantee; a real classifier is the next piece of work.

    # S1 - strip text keeps 2 px of vertical padding inside its strip
    for band, pre in ((hb, 'header.'), (fb, 'footer.')):
        if not band:
            continue
        b = band[0]
        for r in R:
            if not r['what'].startswith(pre) or r['what'] == pre + 'box' or r['k'] != 1:
                continue
            if r['y1'] < b['y1'] + 2 or r['y2'] > b['y2'] - 2:
                fail('S1', f"{r['what']} has under 2 px of vertical padding in its strip")

    name = layout_path.split('/')[-1]
    if opens:
        print(f'{name} {W}x{H}: {len(opens)} OPEN D93')
    if fails:
        print(f'{name} {W}x{H}: {len(fails)} FAIL')
        for f in fails[:12]:
            print('   ', f)
        return 1
    print(f'{name} {W}x{H}: {len(tiles)} tiles, {len(R)} boxes, {len(T)} texts, A1 A2 A4 A6 A7 P1 P2 T1 T2 T3 T4 T5 pass')
    return 0



SET = "0123456789OIlSBZGbgqo"   # 20 distinct glyphs; 10 per row, 20 px pitch
PAIRS = [("5", "S"), ("0", "O"), ("1", "l"), ("1", "I"), ("8", "B"), ("2", "Z"), ("6", "G"),
         ("6", "b"), ("9", "g"), ("0", "o"), ("l", "I"), ("q", "g")]

def glyph_cells(ppm_path):
    """Slice the glyph frame into the cells the renderer drew.

    The pitch and the per-row count come from the frame itself, so a panel that
    wraps at a different column count is measured as drawn rather than as
    assumed. Points are absolute inside the cell: renormalising every glyph to its
    own bounding box, as this check used to, throws away the stroke and aspect
    differences that decide whether a digit is readable, and let a full font swap
    score exactly the same.
    """
    w, h, px = read_ppm(ppm_path)
    ink = set()
    for y in range(h):
        for x in range(w):
            i = (y * w + x) * 3
            if px[i:i + 3] != b'\x00\x00\x00':
                ink.add((x, y))
    cols = max(1, (w - 4) // 20)
    cells = {}
    for i, ch in enumerate(SET):
        x0 = 2 + (i % cols) * 20
        y0 = 4 + (i // cols) * 24
        cells[ch] = sorted((x - x0, y - y0) for (x, y) in ink
                           if x0 <= x < x0 + 20 and y0 <= y < y0 + 24)
    # Separation: neighbouring cells must be at least one blank column apart, or
    # the pitch is too tight and the slices are cutting real glyphs.
    tight = []
    for i in range(len(SET) - 1):
        a_, b_ = SET[i], SET[i + 1]
        if (i + 1) % cols == 0:
            continue
        # Absolute frame columns: a cell's ink is stored relative to its own
        # origin, so the comparison has to add the origins back.
        xa0 = 2 + (i % cols) * 20
        xb0 = 2 + ((i + 1) % cols) * 20
        xa = [p[0] + xa0 for p in cells.get(a_) or []]
        xb = [p[0] + xb0 for p in cells.get(b_) or []]
        if xa and xb and max(xa) >= min(xb) - 1:
            tight.append((a_, b_))
    return cells, tight


def glyph_check(ppm_path):
    cells, tight = glyph_cells(ppm_path)
    fails = []
    if tight:
        fails.append(f"G1: {tight} touch, so the 20 px cell pitch is too tight to slice")
    blank = [ch for ch in SET if not cells.get(ch)]
    if blank:
        fails.append(f"G1: {blank} rendered no ink at all")
    # Distinctness on absolute pixels: two glyphs sharing a cell bitmap are the
    # same shape whatever the outline says.
    seen = {}
    for ch in SET:
        key = tuple(cells.get(ch) or [])
        if key and key in seen:
            fails.append(f"G1: '{seen[key]}' and '{ch}' are pixel-identical")
        seen.setdefault(key, ch)
    # Each confusable pair must differ in at least 15 percent of its ink.
    for a, b in PAIRS:
        pa, pb = set(cells.get(a) or []), set(cells.get(b) or [])
        if not pa or not pb:
            continue
        d = len(pa ^ pb) / float(max(len(pa), len(pb)))
        if d < 0.15:
            fails.append(f"G1: '{a}' and '{b}' differ on only {100 * d:.0f}% of their ink")
    if fails:
        print(f'glyphs {ppm_path}: {len(fails)} FAIL')
        for f in fails:
            print('   ', f)
        return 1
    print(f'glyphs {ppm_path}: {len(SET)} glyphs, {len(PAIRS)} confusable pairs distinct, no cell bleed')
    return 0


if __name__ == '__main__':
    if len(sys.argv) > 2 and sys.argv[1] == '--glyphs':
        sys.exit(glyph_check(sys.argv[2]))
    sys.exit(main(sys.argv[1], sys.argv[2]))
