#!/usr/bin/env python3
"""Compare exactly the frames counted by the sweep, including special cases."""
import hashlib
import json
from collections import Counter
from pathlib import Path
import re
import shutil
import sys
from tempfile import TemporaryDirectory


def run(root, inventory, expected, update=False, manifest_path=None):
    entries = inventory.read_text(encoding="utf-8").splitlines()
    counts = Counter(entries)
    if len(entries) != expected or len(counts) != expected:
        duplicates = sorted(p for p, n in counts.items() if n > 1)
        raise ValueError(f"expected {expected} distinct frames, got {len(entries)} entries, "
                         f"{len(counts)} distinct; duplicates: {duplicates}")

    # The baseline lives in the tree, not in the run's output directory: a
    # baseline under /tmp is a statement about whichever copy ran last.
    manifest = Path(manifest_path) if manifest_path else root / "frames.sha256"
    baseline = {}
    had_baseline = manifest.exists()
    if had_baseline:
        for line in manifest.read_text(encoding="utf-8").splitlines():
            digest, name = line.split("  ", 1)
            baseline[name] = digest

    current = {}
    states = Counter()
    sources = {}
    old_names = {}
    for name in sorted(entries):
        rel = Path(name)
        if rel.is_absolute() or ".." in rel.parts or rel.suffix != ".ppm":
            raise ValueError(f"invalid frame path: {name!r}")
        ppm = root / rel
        with ppm.with_suffix(".layout").open(encoding="utf-8") as f:
            record = json.load(f)
        device = record.get("device_state")
        boot = record.get("boot_state")
        if device not in {"provisioned-fixture", "unprovisioned", "key-lost", "store-corrupt", "no-card"}:
            raise ValueError(f"{name}: missing or invalid device state: {device!r}")
        if boot not in {"verified", "absent", "refused", "unverifiable", "unchecked"}:
            raise ValueError(f"{name}: missing or invalid boot verdict: {boot!r}")
        states[device] += 1
        recovery = record.get("recovery_fixture")
        note = f", recovery fixture={recovery}" if recovery is not None else ""
        board = record.get("board")
        # Probe variants and recovery overrides are separate scenes, even when they
        # start with the same app. Do not let the exported basenames collide.
        if len(rel.parts) < 2 or not isinstance(board, str):
            raise ValueError(f"{name}: missing board or scene")
        variant = rel.parts[2:-1] if rel.parts[0] == "probes" else ()
        fields = (board, *variant, rel.stem, device, boot)
        if not all(re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9-]*", field) for field in fields):
            raise ValueError(f"{name}: invalid board, scene or state for filename")
        exported = "evidence/frames/" + "__".join(fields) + ".ppm"
        if exported in current:
            raise ValueError(f"{name}: evidence name also used by {sources[exported]}")
        print(f"frame: {exported} [{device}; boot={boot}{note}]")
        current[exported] = hashlib.sha256(ppm.read_bytes()).hexdigest()
        sources[exported] = ppm
        old_names[name] = exported

    # On the first run after adopting state-bearing names, compare each old
    # input path against its renamed evidence file rather than counting renames
    # as changes to the image. On later runs a different state is a different frame.
    baseline = {old_names.get(name, name): digest for name, digest in baseline.items()}
    evidence = root / "evidence"
    evidence.mkdir(exist_ok=True)
    with TemporaryDirectory(prefix=".frames-", dir=evidence) as staging:
        staged = Path(staging) / "frames"
        staged.mkdir()
        for exported, ppm in sources.items():
            file = staged / Path(exported).name
            shutil.copyfile(ppm, file)
            shutil.copyfile(ppm.with_suffix(".layout"), file.with_suffix(".layout"))
        dest = evidence / "frames"
        if dest.exists():
            dest.rename(Path(staging) / "previous")
        staged.rename(dest)

    print("sweep: frame states: " + ", ".join(f"{n} {state}" for state, n in sorted(states.items()))
          + f" ({len(current)} of {expected} frames, 0 unstated)")
    common = baseline.keys() & current.keys()
    moved = [name for name in sorted(common) if baseline[name] != current[name]]
    added = sorted(current.keys() - baseline.keys())
    removed = sorted(baseline.keys() - current.keys())
    print(f"sweep: manifest: {len(moved)} of {len(common)} matched frames differ, "
          f"{len(added)} added, {len(removed)} removed, {len(current)} recorded")
    for name in moved:
        print(f"sweep: frame changed: {name}")
    for name in added:
        print(f"sweep: frame added: {name}")
    for name in removed:
        print(f"sweep: frame removed: {name}")

    # Q: the baseline is not written by the run that measures it. It used to be,
    # so "0 failed" never meant no frame changed - the changed frame was printed
    # and then its new hash was written over the old one in the same pass, and the
    # next run reported zero. A frame that changed is a change somebody has to
    # accept, so this run reports it and refuses. It has no flag that writes: the
    # one thing that moves the baseline is host/render/frames_accept.py, which
    # prints every frame it accepted with the digest it had and the digest it now
    # has, and which CI never runs. A check that writes is not a check.
    changed = bool(moved or added or removed)
    if not had_baseline:
        # Adopting a baseline for the first time is not a change against one: a
        # fresh clone has nothing to compare with, and refusing here would make
        # the first sweep of every checkout fail.
        tmp = manifest.with_suffix(".new")
        tmp.write_text("".join(f"{digest}  {name}\n" for name, digest in current.items()), encoding="utf-8")
        tmp.replace(manifest)
        print(f"sweep: manifest: recorded {len(current)} frames; there was no baseline to compare with")
        return 0
    if update:
        tmp = manifest.with_suffix(".new")
        tmp.write_text("".join(f"{digest}  {name}\n" for name, digest in current.items()), encoding="utf-8")
        tmp.replace(manifest)
        print(f"sweep: manifest: baseline updated to {len(current)} frames because the accept target ran"
              + (f"; {len(moved)} changed, {len(added)} added, {len(removed)} removed" if changed else ""))
        return 0
    if changed:
        print("sweep: manifest: FAIL - the baseline was not updated. A frame that changed is a change to "
              "review; run `make frames-accept` to accept it, and say why in the commit.")
        return 1
    print("sweep: manifest: every recorded frame is byte-identical to the baseline")
    return 0


if __name__ == "__main__":
    # No --update here: this script compares and exits, and frames_accept.py is the only thing that writes the
    # baseline. A flag on the comparing script is one keystroke from a sweep that rewrites its own answer.
    args = sys.argv[1:]
    # A path that begins with a dash is a flag somebody meant, and this script has none. It used to take the fourth
    # argument as the manifest path whatever it was, so `--update` was accepted as a filename: the run found no
    # baseline at a file called --update, wrote a whole manifest into it and exited 0. That is how
    # check_frame_manifest's control - "the comparing script writes nothing even when handed --update" - passed
    # while the script was writing, and why host/render/--update existed.
    for a in args:
        if a.startswith("-"):
            sys.exit(f"FAIL: sweep manifest: '{a}' is a flag, and this script has none. The comparing form takes "
                     f"<root> <inventory> <count> [manifest]; the only thing that writes the baseline is "
                     f"host/render/frames_accept.py")
    try:
        sys.exit(run(Path(args[0]), Path(args[1]), int(args[2]),
                     manifest_path=args[3] if len(args) > 3 else None))
    except (OSError, ValueError, IndexError) as e:
        sys.exit(f"FAIL: sweep manifest: {e}")
