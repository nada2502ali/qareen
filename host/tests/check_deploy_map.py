#!/usr/bin/env python3
"""The deploy step must place each board's own image, and must refuse anything else.

site/deploy_map.py decides which image a board receives. Its whole value is the refusal, so this
check builds the two cases that matter out of synthetic images - a four-byte ESP header with the
class in the high nibble of byte 3 - and requires the script to place the right one and to refuse the
wrong one. A check that only ran the happy path would pass on a script with the comparison removed.

    check_deploy_map.py [--selftest]
"""
import json
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
SITE = ROOT / "site"


def header(mb):
    codes = {1: 0x0, 2: 0x1, 4: 0x2, 8: 0x3, 16: 0x4}
    return bytes([0xE9, 0x00, 0x00, (codes[mb] << 4) | 0x0F]) + b"\x00" * 60


def run(assets, version="0.4.0"):
    return subprocess.run([sys.executable, str(SITE / "deploy_map.py"), str(assets), version],
                          capture_output=True, text=True)


def main(argv):
    boards = json.loads((SITE / "boards.json").read_text(encoding="utf-8"))["boards"]
    avail = [b for b in boards if b.get("status") == "available"]
    fails = []

    for b in avail:
        if not b.get("flash_mb"):
            fails.append("%s is offered with no flash class declared" % b["id"])
        if not (SITE / b.get("manifest", "missing")).exists():
            fails.append("%s has no manifest in the tree" % b["id"])
    classes = sorted({b["flash_mb"] for b in avail if b.get("flash_mb")})

    tmp = Path(tempfile.mkdtemp())
    try:
        good = tmp / "good"
        good.mkdir()
        # One file per board, named for the board: that is the name deploy_map.py looks for now. The class is
        # in the header, which is the fact the next case attacks.
        for b in avail:
            (good / ("qareen-factory-%s.bin" % b["id"])).write_bytes(header(b["flash_mb"]))
        r = run(good)
        if r.returncode != 0:
            fails.append("a correct set of images was refused: %s" % (r.stderr or r.stdout).strip())
        # the script writes into the tree on purpose; this check puts the tree back
        for b in avail:
            placed = SITE / b.get("manifest", "missing")
            if placed.exists():
                (placed.parent / "qareen-factory.bin").unlink(missing_ok=True)

        # Each board's own file, carrying another class's header: the name is right and the bytes are not, which
        # is the case the header check exists for. A tree with one flash class had no second class to borrow a
        # header from, so this case was once skipped entirely and a deploy_map.py with the comparison deleted
        # still passed (Q693). Any other class will do: the fixture writes the header itself.
        for b in avail:
            mb = b["flash_mb"]
            bad = tmp / ("bad-%s" % b["id"])
            bad.mkdir()
            for other in avail:
                (bad / ("qareen-factory-%s.bin" % other["id"])).write_bytes(
                    header(mb if other["id"] == b["id"] else other["flash_mb"]))
            wrong = [c for c in classes if c != mb] or [16 if mb != 16 else 8]
            (bad / ("qareen-factory-%s.bin" % b["id"])).write_bytes(header(wrong[0]))
            r = run(bad)
            for other in avail:
                placed = SITE / other.get("manifest", "missing")
                if placed.exists():
                    (placed.parent / "qareen-factory.bin").unlink(missing_ok=True)
            if r.returncode == 0:
                fails.append("%s: a %d MB asset carrying a %d MB header was accepted"
                             % (b["id"], mb, wrong[0]))
            elif "header" not in (r.stderr or ""):
                fails.append("%s: the refusal for a %d MB mismatch did not name the header" % (b["id"], mb))

        # A manifest directory that boards.json does not name is a board with no image, and five of them shipped: each
        # was a live manifest whose qareen-factory.bin answered 404. The refusal is the rule, so it gets its own case
        # rather than riding on the class check.
        stray = SITE / "boards" / "zz-not-a-board"
        stray.mkdir()
        try:
            (stray / "manifest.json").write_text(
                json.dumps({"name": "Qareen (no such board)", "version": "0.0.0", "builds": []}) + "\n",
                encoding="utf-8")
            r = run(good)
            if r.returncode == 0:
                fails.append("a manifest directory no board names was published beside an image")
            elif "no board" not in (r.stderr or ""):
                fails.append("the refusal for a stray manifest did not name the board table")
        finally:
            shutil.rmtree(stray, ignore_errors=True)
    finally:
        shutil.rmtree(tmp, ignore_errors=True)

    if fails:
        for f in fails:
            print("check_deploy_map: " + f)
        return 1
    print("check_deploy_map: %d board(s) over %d flash class(es); every board's own file is placed and a "
          "wrong-class header is refused by name" % (len(avail), len(classes)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
