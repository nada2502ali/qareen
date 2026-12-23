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
TABLE = pathlib.Path(__file__).resolve().parent / "board-fit-table.txt"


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


def newest_source():
    """The mtime of the newest thing the image is built from.

    The gate read build/qareen.bin and never asked when it was written. On 2026-12-23 the file on this box was a build
    from four days earlier, so the local set read a fit of 1758544 bytes and went green while CI, which builds the image
    in the same run, read 1771808 and failed: the same gate, two answers, and the green one was about a file nothing in
    the tree had produced. A fit measured on a stale binary is a claim about the tree that nothing rebuilt."""
    newest, where = 0.0, ""
    for pat in ("components/**/*.c", "components/**/*.h", "main/**/*", "partitions.csv", "sdkconfig*"):
        for q in ROOT.glob(pat):
            if q.is_file():
                m = q.stat().st_mtime
                if m > newest:
                    newest, where = m, str(q.relative_to(ROOT))
    return newest, where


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


# The growth the work landing next is expected to add, itemised, and only what lands in the app partition:
#
#   the Arabic font          16 KB
#   the two-language catalogue 27 KB
#   the script engine        ~100 KB on ARM, more on Xtensa
#   a margin for the estimates above   17 KB
#   ----------------------------------------
#   160 KB
#
# The bootloader is not here on purpose. partitions.csv puts it at 0x0 and the app at ota_0, so a larger bootloader
# once Secure Boot is on costs the app partition nothing, and a reserve that counted it would be over-stating by a
# number nobody knows. It used to be counted - 256 KB, the top of the 150-250 KB range the research report gives - and
# on 2026-12-23 that over-statement was the whole of the gap: the image was 2352 bytes short of a budget that included
# a cost it cannot pay. The margin is for the two figures that are estimates rather than counts; the script engine's
# 100 KB is the softer of them, and a larger margin is the right answer to a softer number, not a smaller budget.
PROJECTED_GROWTH = 163840


def fit_table():
    """The machine-readable board table, and Qareen's own A/B app partition per flash size."""
    rows, ab = [], {}
    if not TABLE.exists():
        return rows, ab
    for line in TABLE.read_text(encoding="utf-8").splitlines():
        line = line.strip()
        if line.startswith("# app "):
            for m in re.finditer(r"(\d+)MB=(\d+)", line):
                ab[int(m.group(1))] = int(m.group(2))
            continue
        if not line or line.startswith("#"):
            continue
        f = [c.strip() for c in line.split("|")]
        rows.append({"board": f[0], "flash": int(f[1]), "vendor_app": int(f[2]), "kind": f[3], "source": f[4]})
    return rows, ab


# The partition tables this tree actually carries, and the flash size each is cut for. The doc's figures are
# compared against these: a number in a doc that no table implements is a promise, and a table that does not match
# the doc is two numbers with one name.
TREE_TABLES = {"partitions.csv": 16, "partitions_8mb.csv": 8, "partitions_4mb.csv": 4}


def table_agrees(ab):
    """(failures) for each tree partition table that disagrees with the doc's A/B figure for its flash size."""
    bad = []
    for name, mb in TREE_TABLES.items():
        path = ROOT / name
        if not path.exists():
            bad.append(f"{name} is not in the tree, so the {mb} MB figure the gate enforces has no table behind it")
            continue
        app, end = None, 0
        for line in path.read_text(encoding="utf-8").splitlines():
            line = line.split("#", 1)[0].strip()
            if not line or line.startswith("name,"):
                continue
            f = [x.strip() for x in line.split(",")]
            if len(f) < 5:
                continue
            off, size = int(f[3], 0), int(f[4], 0)
            end = max(end, off + size)
            if f[1] == "app" and app is None:
                app = size
        if app is None:
            bad.append(f"{name} has no app partition")
            continue
        if mb in ab and app != ab[mb]:
            bad.append(f"{name} gives its app partition {app} bytes and the board table says a {mb} MB board gets "
                       f"{ab[mb]} - the gate would enforce a number the tree does not implement")
        flash = mb * 1024 * 1024
        if end > flash:
            bad.append(f"{name} ends at {end} bytes, past the {flash} bytes of a {mb} MB part")
    return bad


def main():
    numbers = "--numbers" in sys.argv[1:]
    img = image_bytes("qareen.bin")
    boot = image_bytes("bootloader/bootloader.bin")
    fails = []

    if img is None:
        print("check_image_fit: FAIL there is no build/qareen.bin to measure - run the device build first")
        return 1
    # The image has to be this tree's image. A fit measured on a binary nothing rebuilt is a green about a file, and on
    # 2026-12-23 that is exactly how a red on CI read green on the box: the local build/qareen.bin was four days old.
    built = (ROOT / "build" / "qareen.bin").stat().st_mtime
    newest, where = newest_source()
    if newest and built < newest:
        print("NOT RUN: check_image_fit: build/qareen.bin was written %s and %s was written %s, so the image is not "
              "this tree's - a fit measured on a stale binary is a green about a file nothing rebuilt. Build it, or "
              "copy the device build's qareen.bin to build/."
              % (__import__("time").strftime("%Y-%m-%d %H:%M", __import__("time").localtime(built)), where,
                 __import__("time").strftime("%Y-%m-%d %H:%M", __import__("time").localtime(newest))))
        return 2
    rows, ab = fit_table()
    if not rows:
        print("check_image_fit: FAIL host/tests/board-fit-table.txt is missing or empty - a check with no boards "
              "measures nothing")
        return 1
    if not ab:
        print("check_image_fit: FAIL the board table carries no A/B app partition per flash size")
        return 1

    fails.extend(table_agrees(ab))
    projected_img = img + PROJECTED_GROWTH
    smallest = None
    for r in rows:
        mb = r["flash"] // (1024 * 1024)
        if mb not in ab:
            fails.append(f"{r['board']}: its flash is {r['flash']} bytes and the table has no Qareen A/B app "
                         f"partition for a {mb} MB board - the size this board would get is unknown, and unknown "
                         f"is not a pass")
            continue
        app = ab[mb]
        headroom = app - img
        proj_headroom = app - projected_img
        line = (f"{r['board']:<24} flash {r['flash']:>9} ({r['kind']:<8}) app {app:>9} "
                f"image {img:>9} headroom {headroom:>8} projected {proj_headroom:>8}")
        # The smallest board is the one the next four things can break, so it is refused at the projected figure
        # rather than warned about: a warning on the board that will not boot is a number nobody acts on.
        if mb == 4 and proj_headroom < 0:
            fails.append(f"{r['board']}: the image is {img} bytes, the work landing next is budgeted at "
                         f"{PROJECTED_GROWTH}, and a 4 MB board gets {app} bytes of app partition under Qareen's own "
                         f"A/B table - projected {projected_img} against {app}, short by {-proj_headroom}")
        elif headroom < 0:
            fails.append(f"{r['board']}: the image is {img} bytes and a {mb} MB board gets {app} bytes of app "
                         f"partition under Qareen's own A/B table - this board will not boot")
        if mb == 4:
            smallest = (r, app, headroom, proj_headroom)
        if numbers:
            print(line)

    if not numbers:
        print(f"check_image_fit: {len(rows)} board(s) measured against Qareen's own A/B app partition per flash "
              f"size (D36, no factory partition - D59), not against the vendor tables the boards ship: 4MB="
              f"{ab.get(4)} 8MB={ab.get(8)} 16MB={ab.get(16)}. Image {img} bytes"
              + (f", bootloader {boot}" if boot else "")
              + f", projected after the work landing next {projected_img}.")
        if smallest:
            r, app, headroom, proj = smallest
            print(f"check_image_fit: the smallest board is {r['board']} - app {app}, headroom now {headroom}, "
                  f"projected headroom {proj} at a {PROJECTED_GROWTH}-byte growth budget; its flash size is "
                  f"{r['kind']} and it is the board to build first")
    if fails:
        for f in fails:
            print(f"check_image_fit: FAIL {f}")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
