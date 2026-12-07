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
    def fail(code, msg):
        fails.append(f'{code}: {msg}')

    bands = {'header.box', 'footer.box'}
    # A1 - inside the panel, and inside the safe area for anything but a band
    for r in R:
        if r['x1'] < 0 or r['y1'] < 0 or r['x2'] > W - 1 or r['y2'] > H - 1:
            fail('A1', f"{r['what']} {r['x1']},{r['y1']},{r['x2']},{r['y2']} outside panel {W}x{H}")
        elif r['what'] not in bands and (r['x1'] < 4 or r['x2'] > W - 5):
            fail('A1', f"{r['what']} crosses the 4 px margin (x {r['x1']}..{r['x2']})")

    # A4 / A6 - measured width fits the box, and a shortened string says so
    for r in R:
        if r['k'] != 1:
            continue
        box_w = r['x2'] - r['x1'] + 1
        if r['tw'] > box_w:
            fail('A4', f"{r['what']} '{r['t']}' needs {r['tw']} px, box is {box_w}")
        t = r.get('t') or ''
        if r['tr'] and not t.endswith('..'):
            fail('A6', f"{r['what']} '{t}' was shortened with no marker")
        if not r['tr'] and t.endswith('..'):
            fail('A6', f"{r['what']} '{t}' carries a marker but was not shortened")

    # A2 - inside a tile: icon, then label below it, then the claim line
    tiles = [r for r in R if r['what'] == 'tile.box']
    for t in tiles:
        inside = lambda r: r['x1'] >= t['x1'] and r['x2'] <= t['x2'] and r['y1'] >= t['y1'] and r['y2'] <= t['y2']
        icons = [r for r in R if r['what'] == 'tile.icon' and inside(r)]
        labels = [r for r in R if r['what'] == 'tile.label' and inside(r)]
        subs = [r for r in R if r['what'] == 'tile.sub' and inside(r)]
        for i in icons:
            if i['y2'] >= t['y2']:
                fail('A2', f"icon bottom {i['y2']} reaches the tile bottom {t['y2']}")
            for l in labels:
                if l['y1'] <= i['y2']:
                    fail('A2', f"label starts at y={l['y1']}, icon ends at y={i['y2']}")
        for l in labels:
            for s in subs:
                if s['y1'] <= l['y2']:
                    fail('A2', f"claim line starts at y={s['y1']}, label ends at y={l['y2']}")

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
            if r['what'] in ('tile.box', 'tile.icon', 'tile.label', 'tile.sub'):
                if r['y1'] < hb[0]['y2'] + 1:
                    fail('A10', f"{r['what']} at y={r['y1']} is under the header strip")
                if r['y2'] > fb[0]['y1'] - 1:
                    fail('A10', f"{r['what']} at y2={r['y2']} is behind the footer strip (footer starts {fb[0]['y1']})")

    # P1 - no ink in the left and right margin of the content band
    w, h, px = read_ppm(ppm_path)
    assert (w, h) == (W, H), f'frame {w}x{h} but report says {W}x{H}'
    # The page background is the frame's dominant colour; a tile's fill is not a
    # background for the margin, so a per-row mode would be wrong.
    page_bg = Counter(px[i * 3:i * 3 + 3] for i in range(0, W * H, 7)).most_common(1)[0][0]
    top = hb[0]['y2'] + 1 if hb else 0
    bot = fb[0]['y1'] - 1 if fb else h - 1
    bg = page_bg
    for y in range(top, bot + 1):
        row = px[y * W * 3:(y + 1) * W * 3]
        for x in list(range(0, 4)) + list(range(W - 4, W)):
            if row[x * 3:x * 3 + 3] != bg:
                fail('P1', f'ink in the margin at x={x}, y={y}')
                break
        else:
            continue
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

    name = layout_path.split('/')[-1]
    if fails:
        print(f'{name} {W}x{H}: {len(fails)} FAIL')
        for f in fails[:12]:
            print('   ', f)
        return 1
    print(f'{name} {W}x{H}: {len(tiles)} tiles, {len(R)} boxes, A1 A2 A4 A6 A7 P1 P2 pass')
    return 0

if __name__ == '__main__':
    sys.exit(main(sys.argv[1], sys.argv[2]))
