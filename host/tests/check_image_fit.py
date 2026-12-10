#!/usr/bin/env python3
"""The image fits the board it is built for, or the build fails and says which board.

A device whose app image is larger than its app partition does not boot. It does not warn, it does
not fall back - it sits at the bootloader and the person holding it thinks it is bricked. And it is
the one failure that arrives silently with a feature that worked on the developer's board, because the
developer's board has the biggest flash.

So this measures, for every board the tree declares:

  app      build/qareen.bin against the app partition in the board's partition table (ota_0 today).
  layout   the end of the last partition against the board's declared flash size, because the Arabic
           font, the string catalogue and the secure-boot bootloader all grow the image and the
           bootloader is not in the app partition at all.

It fails with the board, the image size and the partition size in the same sentence, so the reader
does not have to go and look.

What it cannot measure, and says so rather than passing quietly: a manifest with no flash size. The
board table this project ships carries six boards; the 29-board list the fit question is really about
lives outside this tree, and a board with no declared flash size cannot be checked for the layout half
at all. Those boards are named in the output and in the baseline beside this file, each with the reason
its number is missing - and a board that appears in the manifests and in neither place fails, so a new
board cannot arrive unchecked.

Usage:
  check_image_fit.py                 the gate
  check_image_fit.py --numbers       the table, with every figure, for a report
"""
import json
import os
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
MANIFESTS = ROOT / "components" / "qareen" / "boards" / "manifests"
BASELINE = pathlib.Path(__file__).resolve().parent / "image-fit-baseline.txt"


def partitions():
    """The partition table as (name, type, subtype, offset, size, flags) rows, in file order."""
    rows = []
    path = ROOT / "partitions.csv"
    for line in path.read_text(encoding="utf-8").splitlines():
        line = line.split("#", 1)[0].strip()
        if not line or line.startswith("name,"):
            continue
        f = [x.strip() for x in line.split(",")]
        if len(f) < 5:
            continue
        rows.append({"name": f[0], "type": f[1], "subtype": f[2],
                     "offset": int(f[3], 0), "size": int(f[4], 0),
                     "flags": f[5] if len(f) > 5 else ""})
    return rows


def app_partition(rows):
    """The app partition an OTA image is written to. Two of them exist; they are the same size."""
    apps = [r for r in rows if r["type"] == "app"]
    return apps[0] if apps else None


def layout_end(rows):
    return max(r["offset"] + r["size"] for r in rows)


def boards():
    out = {}
    for p in sorted(MANIFESTS.glob("*.json")):
        try:
            d = json.loads(p.read_text(encoding="utf-8"))
        except json.JSONDecodeError:
            continue
        bid = str(d.get("id", p.stem)).strip('"')
        out[bid] = d
    return out


def image_bytes(name):
    p = ROOT / "build" / name
    return p.stat().st_size if p.exists() else None


def baseline():
    rows = {}
    if BASELINE.exists():
        for line in BASELINE.read_text(encoding="utf-8").splitlines():
            line = line.split("#", 1)[0].strip()
            if not line:
                continue
            parts = [x.strip() for x in line.split("|")]
            if len(parts) >= 2:
                rows[parts[0]] = parts[1]
    return rows


def main():
    numbers = "--numbers" in sys.argv[1:]
    rows = partitions()
    app = app_partition(rows)
    end = layout_end(rows)
    img = image_bytes("qareen.bin")
    boot = image_bytes("bootloader/bootloader.bin")
    base = baseline()
    fails = []

    if app is None:
        print("check_image_fit: FAIL partitions.csv has no app partition - nothing to measure against")
        return 1
    if img is None:
        print("check_image_fit: FAIL there is no build/qareen.bin to measure - run the device build first")
        return 1

    table = boards()
    if not table:
        print("check_image_fit: FAIL no board manifests - a check with no boards measures nothing")
        return 1

    for bid, d in sorted(table.items()):
        flash_mb = d.get("flash_mb")
        app_ok = img <= app["size"]
        line = (f"{bid:<18} image {img:>9} app {app['size']:>9} "
                f"{'ok' if app_ok else 'TOO BIG'}")
        if not app_ok:
            fails.append(f"{bid}: the image is {img} bytes and its app partition ({app['name']}) is "
                         f"{app['size']} - this board will not boot")
        if flash_mb:
            flash = int(flash_mb) * 1024 * 1024
            total = end
            fit = total <= flash
            line += f" | layout {total:>9} of flash {flash:>9} {'ok' if fit else 'TOO BIG'}"
            if not fit:
                fails.append(f"{bid}: the partition table ends at {total} bytes and the board declares "
                             f"{flash} bytes of flash - the last partition is off the end")
        elif bid in base:
            line += f" | layout unknown ({base[bid]})"
        else:
            fails.append(f"{bid}: the manifest declares no flash size and the baseline does not name "
                         f"it - a board whose flash is unknown cannot be checked for the layout half, "
                         f"and it must not pass by saying nothing")
        if numbers:
            print(line)

    for bid in base:
        if bid not in table:
            fails.append(f"{bid}: the baseline names a board that has no manifest - the baseline may "
                         f"only shrink")

    if not numbers:
        print(f"check_image_fit: {len(table)} board(s), image {img} bytes against app partition "
              f"{app['size']} ({app['name']}); layout ends at {end}"
              + (f", bootloader {boot}" if boot else ", no bootloader measured")
              + f"; {len(base)} board(s) with no declared flash size in the baseline")
    if fails:
        for f in fails:
            print(f"check_image_fit: FAIL {f}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
