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
checks = 0


def check(cond, name):
    global checks
    checks += 1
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


ACCEPT = ROOT / "host/render/frames_accept.py"


def run(root, inventory, n, update=False):
    """The comparing form by default. `update` runs frames_accept.py, which is the only thing in the tree that writes
    the baseline - the comparing script has no flag that does."""
    if update:
        cmd = [sys.executable, str(ACCEPT), str(root), str(inventory), str(n), str(root / "frames.sha256")]
    else:
        cmd = [sys.executable, str(SCRIPT), str(root), str(inventory), str(n)]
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
        before = manifest(root)
        # The exported name for cardputer/launcher/a.ppm; the digest the baseline holds for it before the change.
        old_hash = [l.split("  ")[0] for l in before.splitlines()
                    if l.split("  ")[1].startswith("evidence/frames/cardputer__") and
                    l.split("  ")[1].endswith("__a__unprovisioned__absent.ppm")][0]
        data = bytearray(ppm.read_bytes())
        data[-1] = 99
        ppm.write_bytes(bytes(data))
        new_hash = hashlib.sha256(bytes(data)).hexdigest()

        r = run(root, inventory, 2)
        check(r.returncode != 0, "a changed frame fails the run")
        check("frame changed" in r.stdout, "the changed frame is named")
        check(manifest(root) == first, "the baseline was NOT overwritten by the run that measured it")
        check(new_hash not in manifest(root), "the new hash is not in the baseline")

        # The comparing script must have no way to write. A flag on it is one keystroke from a sweep that answers its
        # own question, which is the defect this whole check exists for.
        #
        # This control used to pass while the script was writing. The fourth argument is the manifest path, so
        # `--update` in that position was taken as a filename: the run found no baseline there, wrote a whole
        # manifest into a file called --update and exited 0, and the check saw the real baseline unchanged and
        # called it "writes nothing". It now asserts the refusal, and that nothing appeared at that name.
        stray = Path("--update")
        if stray.exists():
            stray.unlink()
        r = subprocess.run([sys.executable, str(SCRIPT), str(root), str(inventory), "2", "--update"],
                           capture_output=True, text=True, cwd=Path.cwd())
        check(r.returncode != 0, "the comparing script refuses a flag rather than taking it for a path")
        check("is a flag" in (r.stdout + r.stderr), "and says which argument it refused")
        check(manifest(root) == first, "and the baseline is unchanged by the attempt")
        check(not stray.exists(), "and no file appears at the name it was handed")

        r = run(root, inventory, 2, update=True)
        check(r.returncode == 0, "the accept target passes")
        check(new_hash in manifest(root), "the accept target is what moves the baseline")
        check("baseline updated" in r.stdout, "and says the baseline moved")
        check("frames-accept: changed" in r.stdout, "and prints each frame it accepted")
        check(old_hash[:16] in r.stdout and new_hash[:16] in r.stdout,
              "with the digest it had and the digest it now has on the line")

        r = run(root, inventory, 2)
        check(r.returncode == 0, "after --update the tree matches its baseline again")

    print(f"check_frame_manifest: {checks} checks, {len(failures)} failed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
