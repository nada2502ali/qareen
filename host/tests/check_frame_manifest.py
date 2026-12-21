#!/usr/bin/env python3
"""The frame baseline is not written by the run that measures it.

frame_manifest.py used to print a changed frame and then write the new hashes over
frames.sha256 in the same pass, so "310 frames, 0 failed" never meant no frame had
changed - the next run compared the tree against a baseline the previous run had
just overwritten with it. This drives the script over a corpus small enough to keep
in a temporary directory and asks the four questions that make the number mean
something:

  1. a first run records the corpus and passes
  2. a run with nothing changed passes and leaves the baseline byte-identical
  3. a run with one frame changed fails, and the baseline still holds the old hash
  4. --update is the one run that moves the baseline, and it says so
"""
import hashlib
import json
import os
import subprocess
import sys
from pathlib import Path
from tempfile import TemporaryDirectory

ROOT = Path(__file__).resolve().parents[2]
# Overridable so the same check can be pointed at the script this one replaces:
# a check that cannot be run against the old file cannot show what it catches.
SCRIPT = Path(os.environ.get("HB_FRAME_MANIFEST", ROOT / "host/render/frame_manifest.py"))

failures = []


def check(cond, name):
    if not cond:
        failures.append(name)
        print(f"FAIL {name}")


def frame(root, rel, board, device="unprovisioned", boot="absent"):
    ppm = root / rel
    ppm.parent.mkdir(parents=True, exist_ok=True)
    ppm.write_bytes(b"P6\n2 2\n255\n" + bytes([1, 2, 3] * 4))
    ppm.with_suffix(".layout").write_text(json.dumps({
        "board": board, "device_state": device, "boot_state": boot,
    }), encoding="utf-8")
    return rel


def run(root, inventory, n, update=False):
    cmd = [sys.executable, str(SCRIPT), str(root), str(inventory), str(n)]
    if update:
        cmd.append("--update")
    return subprocess.run(cmd, capture_output=True, text=True)


def manifest(root):
    return (root / "frames.sha256").read_text(encoding="utf-8")


def main():
    with TemporaryDirectory() as tmp:
        root = Path(tmp)
        names = [frame(root, "cardputer/launcher/a.ppm", "cardputer"),
                 frame(root, "cardputer/launcher/b.ppm", "cardputer")]
        inventory = root / "frames.txt"
        inventory.write_text("\n".join(names) + "\n", encoding="utf-8")

        r = run(root, inventory, 2)
        check(r.returncode == 0, f"a first run records the corpus (rc {r.returncode}: {r.stdout[-200:]})")
        first = manifest(root)
        check(len(first.splitlines()) == 2, "the baseline holds both frames")

        r = run(root, inventory, 2)
        check(r.returncode == 0, "a run with nothing changed passes")
        check(manifest(root) == first, "and leaves the baseline byte-identical")
        check("every recorded frame is byte-identical" in r.stdout, "and says so")

        ppm = root / names[0]
        data = bytearray(ppm.read_bytes())
        data[-1] = 99
        ppm.write_bytes(bytes(data))
        new_hash = hashlib.sha256(bytes(data)).hexdigest()

        r = run(root, inventory, 2)
        check(r.returncode != 0, "a changed frame fails the run")
        check("frame changed" in r.stdout, "the changed frame is named")
        check(manifest(root) == first, "the baseline was NOT overwritten by the run that measured it")
        check(new_hash not in manifest(root), "the new hash is not in the baseline")

        r = run(root, inventory, 2, update=True)
        check(r.returncode == 0, "--update passes")
        check(new_hash in manifest(root), "--update is what moves the baseline")
        check("baseline updated" in r.stdout, "and says the baseline moved")

        r = run(root, inventory, 2)
        check(r.returncode == 0, "after --update the tree matches its baseline again")

    print(f"check_frame_manifest: {12} checks, {len(failures)} failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
