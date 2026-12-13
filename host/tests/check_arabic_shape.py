#!/usr/bin/env python3
"""Arabic is drawn shaped, and Latin is not disturbed by that.

The row's condition, in the owner's words: the rendered text must not equal the raw codepoint sequence, and a Latin string
must be unaffected. Those are two claims and they fail independently - a face that carries the presentation forms but
never joins them leaves the second true and the first false, and a shaping pass that mangles Latin does the opposite. A
check that tested them together would let one cover the other, so each is its own assertion here, and the output names
which one failed.

What it reads: the layout record of the Wi-Fi results frame, drawn by the binary that can verify the image it booted
(render-crypto, provisioned from host/tools/manifest_fixture.py - the same fixture the applayer case uses). The record
carries the text each label holds after LVGL processed it, so "shaped" is read from the record rather than from a picture.

    python3 host/tests/check_arabic_shape.py
    python3 host/tests/check_arabic_shape.py --record /tmp/x/app-wifi-results.layout   (skip the render)
"""
import argparse
import json
import os
import pathlib
import subprocess
import sys
import tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parents[1]
RENDER_DIR = ROOT / "host" / "render"
FIXTURE = ROOT / "host" / "tools" / "manifest_fixture.py"
BOARD = "t-deck"

# The string the harness's own scan list hands to the label, and the Latin string on the same frame that must come out
# byte for byte. Both are read from the record; the first is what the shaping has to change, the second what it must not.
ARABIC_IN = "شبكة"
LATIN_IN = "lab-net"   # the fixture's Latin network name, drawn on the same list

# The presentation-form blocks: a shaped Arabic letter is one of these, an unjoined one is in U+0600..U+06FF.
def shaped(s):
    return [c for c in s if 0xFB50 <= ord(c) <= 0xFEFF]


def provision(root):
    out = subprocess.run([sys.executable, str(FIXTURE), "--root", str(root), "--target", BOARD],
                         capture_output=True, text=True)
    env = {}
    for ln in out.stdout.splitlines():
        if "=" in ln:
            k, v = ln.split("=", 1)
            env[k.strip()] = v.strip()
    return env, out


def render(out_dir):
    root = pathlib.Path(tempfile.mkdtemp(prefix="hb-ar-fixture-"))
    env, plan = provision(root)
    if not env:
        print("FAIL the image fixture produced nothing: %s%s" % (plan.stdout[-300:], plan.stderr[-300:]))
        return None
    e = dict(os.environ)
    e.update(env)
    e["HB_OUT_DIR"] = str(out_dir)
    e["HB_BOARD"] = BOARD
    e["HB_FAKE_APS"] = "1"
    e["HB_ALLOW_DIRTY"] = "1"
    binary = RENDER_DIR / "render-crypto"
    if not binary.exists():
        print("FAIL %s is not built - the frame has to come from the binary that can verify the image it booted" % binary)
        return None
    r = subprocess.run([str(binary), "app", "wifi"], env=e, capture_output=True, text=True)
    rec = pathlib.Path(out_dir) / "app-wifi-results.layout"
    if r.returncode == 0 and rec.exists():
        # Item 46: the directory says which tree it is evidence about and when it was written.
        import framedir
        framedir.describe(str(out_dir))
    if r.returncode != 0 or not rec.exists():
        said = (r.stderr.strip() or r.stdout.strip() or "it said nothing on either stream")
        print("FAIL the wifi results frame was not drawn (exit %d): %s" % (r.returncode, said[-500:]))
        return None
    return rec


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--record", help="read a frame record instead of rendering one")
    a = ap.parse_args()
    checks = 0
    failures = 0

    def ok(cond, sentence):
        nonlocal checks, failures
        checks += 1
        if not cond:
            failures += 1
            print("FAIL " + sentence)

    if a.record:
        rec = pathlib.Path(a.record)
    else:
        out = pathlib.Path(tempfile.mkdtemp(prefix="hb-ar-frames-"))
        rec = render(out)
        if rec is None:
            print("arabic-shape: 0 checks, 1 failed (the frame could not be drawn, so nothing was checked)")
            return 1

    d = json.load(open(rec))
    texts = [t.get("t", "") for t in d.get("texts", [])]

    arabic = [t for t in texts if any(0x0600 <= ord(c) <= 0x06FF or 0xFB50 <= ord(c) <= 0xFEFF for c in t)]
    ok(bool(arabic), "no Arabic text is on the frame at all, so there is nothing to check - the fixture's Arabic network "
                     "name is not reaching a label (%d texts read)" % len(texts))
    if arabic:
        t = arabic[0]
        # 1. Shaped, not unjoined. Independent of the Latin assertion below.
        ok(t != ARABIC_IN, "the label holds the raw codepoint sequence %r: the string was stored but never shaped" % t)
        ok(bool(shaped(t)), "the label holds %r, which carries no presentation form (U+FB50..U+FEFF): the letters are "
                            "unjoined" % t)
        ok(all(0x0600 <= ord(c) <= 0x06FF or 0xFB50 <= ord(c) <= 0xFEFF for c in t),
           "the shaped text %r carries codepoints outside the Arabic blocks, so something else was substituted" % t)
        # 2. Latin unaffected. Its own assertion, so it fails alone if a future edit breaks it.
        ok(LATIN_IN in texts, "the Latin string %r is not on the frame any more (%d texts read: %r)"
           % (LATIN_IN, len(texts), texts[:8]))
        latin = [x for x in texts if x == LATIN_IN]
        ok(bool(latin), "the Latin string %r came out changed - shaping must not touch it" % LATIN_IN)
        # 3. Nothing on the frame is drawn with a fallback box.
        miss = [(x.get("t"), x.get("miss")) for x in d.get("texts", []) if x.get("miss")]
        ok(not miss, "labels draw codepoints the face lacks (U+%s), which LVGL renders as a fallback box"
           % ", U+".join("%04X" % m[1] for m in miss[:4]))

    print("arabic-shape: %d checks, %d failed" % (checks, failures))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
