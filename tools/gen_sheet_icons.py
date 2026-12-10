#!/usr/bin/env python3
"""Rasterise the approved sheet's own icon set at the size the sheet draws it, as LVGL images.

The sheet draws its launcher icons at 42 px from glyphs it defines itself in
docs/DESIGN/sheet/src/icons.tsx, on a 24 unit grid with 1.7 unit round-capped strokes. The tree's
old launcher used the pixel glyph set in hb_icons_px.h at 28 px, which is a different drawing of
the same ideas: the sheet's are line art with open space inside, the tree's are chunky bitmaps.
Main's ruling is that the launcher matches the sheet, so this renders the sheet's own paths rather
than substituting a shape from anywhere else.

Nothing is redrawn by hand here: the path data is read out of icons.tsx, put in an SVG document at
42x42, rendered by the same engine the sheet itself is rendered by (headless Chrome), and packed as
an A4 (4 bpp alpha) image, which is what LVGL needs to tint one glyph in the ink colour of the card
under it. A4 rather than A1 because these are curves at a 3 px stroke: at 1 bpp the wifi arcs
staircase, and the sheet does not.

    python3 tools/gen_sheet_icons.py --out components/qareen/src/ui/hb_icons_sheet.c

Needs google-chrome (or chromium) and Pillow. The generated .c is committed; the build never runs
this.
"""
import argparse
import pathlib
import re
import shutil
import subprocess
import tempfile

from PIL import Image

# The launcher's sixteen tiles, by the tree's own icon key. The sheet names its glyphs differently
# from the registry ("bt" for BLE, "subghz" for the sub-GHz radio, "chip" for Pins, "gauge" for
# Sensors, "shield" for Defence, "motion" for Movement, "eye" for Monitor, "scan" for Missions,
# "check" for Asset Recon, "term" for Console, "folder" for Files), so the pairing is written down
# once here rather than inferred from a name.
PAIRS = [
    ("wifi", "wifi"), ("ble", "bt"), ("rf", "subghz"), ("nfc", "nfc"),
    ("ir", "ir"), ("gpio", "chip"), ("sensors", "gauge"), ("defense", "shield"),
    ("csi", "motion"), ("monitor", "eye"), ("mission", "scan"), ("recon", "check"),
    ("files", "folder"), ("logs", "logs"), ("terminal", "term"), ("settings", "settings"),
]

PX = 42
GRID = 24.0
STROKE = 1.7


def sheet_paths(src):
    """name -> the SVG elements the sheet draws that glyph with."""
    text = src.read_text()
    body = text.split("const paths: Record<string, React.ReactNode> = {")[1].split("\n};")[0]
    out, cur, buf = {}, None, []
    for line in body.splitlines():
        m = re.match(r"^    (\w+): (.*)$", line)
        if m:
            if cur:
                out[cur] = "\n".join(buf)
            cur, buf = m.group(1), [m.group(2)]
        elif cur is not None:
            buf.append(line)
    if cur:
        out[cur] = "\n".join(buf)
    cleaned = {}
    for name, b in out.items():
        b = re.sub(r"^<>\s*", "", b)
        b = re.sub(r"</>\s*,?\s*$", "", b)
        b = re.sub(r",\s*$", "", b)
        cleaned[name] = b.replace("currentColor", "#fff")
    return cleaned


def render(svg_body, out_png, chrome):
    svg = ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24" width="%d" height="%d" '
           'fill="none" stroke="#fff" stroke-width="%s" stroke-linecap="round" stroke-linejoin="round">'
           % (PX, PX, STROKE)) + svg_body + "</svg>"
    with tempfile.NamedTemporaryFile("w", suffix=".svg", delete=False) as f:
        f.write(svg)
        path = f.name
    subprocess.run([chrome, "--headless", "--disable-gpu", "--no-sandbox", "--hide-scrollbars",
                    "--force-device-scale-factor=1", "--window-size=%d,%d" % (PX, PX),
                    "--default-background-color=00000000", "--screenshot=" + out_png,
                    "file://" + path],
                   check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    pathlib.Path(path).unlink()
    im = Image.open(out_png).convert("RGBA")
    if im.size != (PX, PX):
        im = im.crop((0, 0, PX, PX))
    return im


def a8(im):
    """The alpha channel, one byte a pixel, row-major - the format LVGL's software renderer
    blends as a mask and recolours to the ink colour the caller asks for.

    One bit a pixel would be 4 KiB for the set instead of 28 KiB, but at a 3 px stroke a 1 bpp
    edge staircases on the wifi arcs, and the point of taking the sheet's own drawings is that
    they look like the sheet. A4 would be the middle at 14 KiB and this LVGL has no A4 image
    path at all, so the choice is between 4 KiB of jaggies and 28 KiB of the sheet."""
    alpha = im.split()[3].tobytes()
    return [alpha[y * PX:(y + 1) * PX] for y in range(PX)], PX


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--root", default=".")
    ap.add_argument("--out", required=True)
    ap.add_argument("--chrome", default=None)
    a = ap.parse_args()
    root = pathlib.Path(a.root)
    chrome = a.chrome or shutil.which("google-chrome") or shutil.which("chromium")
    if not chrome:
        raise SystemExit("gen_sheet_icons: no google-chrome or chromium on PATH")
    paths = sheet_paths(root / "docs/DESIGN/sheet/src/icons.tsx")

    missing = [s for _, s in PAIRS if s not in paths]
    if missing:
        raise SystemExit("gen_sheet_icons: the sheet has no glyph named %s" % ", ".join(missing))

    tmp = pathlib.Path(tempfile.mkdtemp())
    data, total = [], 0
    for key, name in PAIRS:
        im = render(paths[name], str(tmp / (name + ".png")), chrome)
        rows, stride = a8(im)
        data.append((key, name, rows, stride))
        total += sum(len(r) for r in rows)

    L = []
    w = L.append
    w("/* The sheet's launcher icons, %d px, A8 (one byte of alpha a pixel), tinted at draw time." % PX)
    w(" * GENERATED by tools/gen_sheet_icons.py from docs/DESIGN/sheet/src/icons.tsx - do not edit.")
    w(" * The path data is the sheet's own, rendered at the size the sheet draws it (%d px) on the same" % PX)
    w(" * engine the sheet is rendered on, and kept as alpha so one mask serves every ink colour. */")
    w('#include "hb_icons_sheet.h"')
    w('#include <string.h>')
    w("")
    for key, name, rows, stride in data:
        w("/* %s - the sheet's \"%s\" */" % (key, name))
        w("static const uint8_t s_%s_map[] = {" % key.replace("-", "_"))
        for r in rows:
            w("    " + ", ".join("0x%02x" % b for b in r) + ",")
        w("};")
        w("static const lv_image_dsc_t s_%s = {" % key.replace("-", "_"))
        w("    .header.magic = LV_IMAGE_HEADER_MAGIC,")
        w("    .header.cf = LV_COLOR_FORMAT_A8,")
        w("    .header.flags = 0,")
        w("    .header.w = %d," % PX)
        w("    .header.h = %d," % PX)
        w("    .header.stride = %d," % stride)
        w("    .data_size = sizeof s_%s_map," % key.replace("-", "_"))
        w("    .data = s_%s_map," % key.replace("-", "_"))
        w("};")
        w("")
    w("static const hb_sheet_icon_t s_icons[] = {")
    for key, name, rows, stride in data:
        w('    { "%s", "%s", &s_%s, %d, %d },' % (key, name, key.replace("-", "_"), PX, PX))
    w("};")
    w("")
    w("const hb_sheet_icon_t *hb_sheet_icon(const char *key)")
    w("{")
    w("    if (!key) return NULL;")
    w("    for (size_t i = 0; i < sizeof s_icons / sizeof s_icons[0]; i++)")
    w("        if (!strcmp(s_icons[i].key, key)) return &s_icons[i];")
    w("    return NULL;")
    w("}")
    w("")
    w("unsigned hb_sheet_icon_count(void) { return (unsigned)(sizeof s_icons / sizeof s_icons[0]); }")
    w("const char *hb_sheet_icon_key(unsigned i)")
    w("{")
    w("    return i < sizeof s_icons / sizeof s_icons[0] ? s_icons[i].key : NULL;")
    w("}")
    w("")
    pathlib.Path(a.out).write_text("\n".join(L) + "\n")
    print("gen_sheet_icons: %d icons, %d bytes of alpha (%d per icon)"
          % (len(data), total, total // len(data)))


if __name__ == "__main__":
    main()
