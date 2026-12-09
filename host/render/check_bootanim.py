"""The arrival, checked twice.

The harness draws the beats through hb_px_blit_bytes on a real LVGL framebuffer and
dumps one frame per beat. This script builds the same beats from the header in Python
and compares the two pixel for pixel. Two implementations of one beat table: a beat
that draws the wrong rows still looks like a ghost, so the frames are compared to the
table rather than to a picture that looks about right.

Also asserts the still: the hold beat's ink and accent must equal the header's own
HB_BOOTPIC_*_INK and _ACCENT, read from the header rather than typed here, so a change to
the artwork moves both together and only a wrong draw path can disagree.
"""
import os
import re
import subprocess
import sys
import tempfile

import numpy as np
from PIL import Image

HERE = os.path.dirname(os.path.abspath(__file__))
HEADER = os.path.join(HERE, '..', '..', 'components', 'qareen', 'src', 'ui', 'hb_bootpic_px.h')
PAPER = (8, 11, 9)
INK = (230, 240, 228)
ACCENT = (176, 252, 58)
BAYER = np.array([[0, 8, 2, 10], [12, 4, 14, 6], [3, 11, 1, 9], [15, 7, 13, 5]], np.float32) / 16.0
PANELS = {'td': (320, 240), 'cp': (240, 135)}
def expected_hold(tag):
    """The hold beat's counts, from the header itself: one place for the artwork's numbers.

    Typed here, they were a second place to be wrong: the artwork moves, the pair does not, and the gate then
    measures a draw path against a number nobody re-read. Read from the header, a change to the artwork moves
    both together and only a wrong draw path can disagree."""
    src = open(HEADER).read()
    up = tag.upper()
    return (int(re.search(rf'#define HB_BOOTPIC_{up}_INK (\d+)', src).group(1)),
            int(re.search(rf'#define HB_BOOTPIC_{up}_ACCENT (\d+)', src).group(1)))

# a closed finding: the beats below prove the animation matches the header's description; this proves the header is the
# bitmap that was approved. The constant is the sha256 of hb_bootpic_px.h as it was signed off, taken from the
# same file the reference frames were rendered from. Change the artwork and this fails until someone re-pins
# it together with a frame they have looked at - which is the difference between a header that is consistent
# with itself and a picture that is pinned to an approval.
BOOTPIC_SHA256 = '57137c6482bdb99d7a7345d76a62b9f929bb1b5080a97600bbec1eb762862ea0'


def pinned():
    """The header's own bytes against the constant, before any beat is compared to it."""
    import hashlib
    try:
        data = open(HEADER, 'rb').read()
    except OSError as e:
        print(f'bootanim: cannot read {HEADER} ({e.strerror}) - a pin that cannot read its file is a failure')
        return 1
    got = hashlib.sha256(data).hexdigest()
    if got != BOOTPIC_SHA256:
        print(f'bootanim: the boot picture header is not the pinned bitmap - {got}, pinned {BOOTPIC_SHA256}, '
              f'{len(data)} bytes. Re-pin only with a frame someone has looked at')
        return 1
    print(f'bootanim: the boot picture header is the pinned bitmap ({len(data)} bytes, sha256 {got[:16]}...)')
    return 0


def load(path):
    src = open(path).read()

    def define(name):
        return int(re.search(rf'#define {name} (\d+)', src).group(1))

    def bits(name, w):
        m = re.search(r'static const uint8_t ' + name + r'\[(\d+)\]\[(\d+)\] = \{(.*?)\};', src, re.S)
        h, rb = int(m.group(1)), int(m.group(2))
        vals = [int(v, 16) for v in re.findall(r'0x([0-9A-Fa-f]{2})u?', m.group(3))]
        assert len(vals) == h * rb, (name, len(vals), h * rb)
        return np.unpackbits(np.array(vals, np.uint8).reshape(h, rb), axis=1).astype(bool)[:, :w]

    i = src.index('hb_anim_beats')
    beats = [(int(a), int(b), int(c)) for a, b, c in
             re.findall(r'\{\s*(\d+),\s*(\d+),\s*(\d+)\s*\}', src[i:src.index('};', i)])]
    return define, bits, beats


def reference(define, bits, beats, tag):
    T = tag.upper()
    W, H = define(f'HB_BOOTPIC_{T}_W'), define(f'HB_BOOTPIC_{T}_H')
    X, Y = define(f'HB_BOOTPIC_{T}_X'), define(f'HB_BOOTPIC_{T}_Y')
    PW, PH = define(f'HB_BOOTPIC_{T}_PANEL_W'), define(f'HB_BOOTPIC_{T}_PANEL_H')
    YM = define(f'HB_BOOTPIC_{T}_EYE_YMID')
    sh, ac = bits(f'hb_bootpic_{tag}_shape', W), bits(f'hb_bootpic_{tag}_accent', W)
    yy = np.arange(H)[:, None]
    bayer = BAYER[yy % 4, np.arange(W)[None, :] % 4]
    out = []
    for ms, kind, val in beats:
        body = np.zeros((PH, PW), bool)
        eyes = np.zeros((PH, PW), bool)

        def put(m, dy=0, target=None):
            t = body if target is None else target
            for y in range(H):
                ty = Y + dy + y
                if 0 <= ty < PH:
                    t[ty, X:X + W] |= m[y]

        if kind == 0:
            pass
        elif kind == 1:                                   # emerge, through the dither band
            front = int(round(val / 255 * H))
            band = max(1, H // 13)
            solid = yy >= front
            bm = (yy >= front - band) & (yy < front) & (bayer < 1.0 - (front - yy) / band)
            put(sh & (solid | bm))
        elif kind == 8:                                   # the slice
            bh = max(8, H // 24)
            yc = int(round(val / 255 * H))
            ya, yb = max(0, yc - bh // 2), min(H, max(0, yc - bh // 2) + bh)

            def slip(m):
                m2 = m.copy()
                for y in range(ya, yb):
                    row = np.zeros(W, bool)
                    row[2:] = m[y][:-2]
                    m2[y] = row
                return m2
            put(slip(sh))
            put(slip(ac), 0, eyes)
        else:                                             # body, eyes, hold, eyes off, exit
            dy = -int(round(val / 255 * H)) if kind == 7 else 0
            put(sh, dy)
            am = ac.copy()
            if kind in (2, 6):
                am[:] = False
            if kind == 3 and val < 255:
                am = am & (yy <= YM)
            put(am, dy, eyes)
        out.append((ms, kind, val, body, eyes))
    return out, PW, PH


def main():
    if pinned():
        return 1
    define, bits, beats = load(HEADER)
    bad = 0
    for tag, (pw, ph) in PANELS.items():
        with tempfile.TemporaryDirectory() as out:
            env = dict(os.environ, HB_OUT_DIR=out, HB_SIZE=f'{pw}x{ph}')
            r = subprocess.run([os.path.join(HERE, 'render'), 'bootanim', tag],
                               env=env, capture_output=True, text=True)
            if r.returncode != 0:
                print(f'bootanim {tag}: the harness refused to draw it ({r.returncode})')
                print(r.stdout[-800:])
                bad += 1
                continue
            frames, PW, PH = reference(define, bits, beats, tag)
            assert (PW, PH) == (pw, ph), (tag, PW, PH, pw, ph)
            for i, (ms, kind, val, body, eyes) in enumerate(frames):
                img = np.zeros((PH, PW, 3), np.uint8)
                img[:, :] = PAPER
                img[body] = INK
                img[eyes] = ACCENT
                path = os.path.join(out, f'bootanim-{tag}-{i:02d}.ppm')
                if not os.path.exists(path):
                    print(f'bootanim {tag} beat {i:02d}: no frame was dumped')
                    bad += 1
                    continue
                got = np.array(Image.open(path))
                diff = int((got != img).any(axis=2).sum())
                if diff:
                    print(f'bootanim {tag} beat {i:02d} kind {kind} val {val}: {diff} pixels differ '
                          f'from the header')
                    bad += 1
            hold = [i for i, f in enumerate(frames) if f[1] == 4]
            if not hold:
                print(f'bootanim {tag}: the table has no hold beat')
                bad += 1
            else:
                _, _, _, body, eyes = frames[hold[0]]
                want = expected_hold(tag)
                if (int(body.sum()), int(eyes.sum())) != want:
                    print(f'bootanim {tag}: the hold beat is {int(body.sum())} ink and '
                          f'{int(eyes.sum())} accent, the header says {want[0]} and {want[1]}')
                    bad += 1
            print(f'bootanim {tag}: {len(frames)} beats on {pw}x{ph}, '
                  f'{len(frames) - bad} clean')
    if bad:
        print(f'bootanim: {bad} failure(s)')
        return 1
    print('bootanim: both panels, every beat, the frame the header describes')
    return 0


if __name__ == '__main__':
    sys.exit(main())
