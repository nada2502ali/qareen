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


def run(root, inventory, expected):
    entries = inventory.read_text(encoding="utf-8").splitlines()
    counts = Counter(entries)
    if len(entries) != expected or len(counts) != expected:
        duplicates = sorted(p for p, n in counts.items() if n > 1)
        raise ValueError(f"expected {expected} distinct frames, got {len(entries)} entries, "
                         f"{len(counts)} distinct; duplicates: {duplicates}")

    manifest = root / "frames.sha256"
    baseline = {}
    if manifest.exists():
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
    print(f"sweep: manifest: {len(moved)} of {len(common)} matched frames differ, "
          f"{len(current.keys() - baseline.keys())} added, "
          f"{len(baseline.keys() - current.keys())} removed, {len(current)} recorded")
    for name in moved:
        print(f"sweep: frame changed: {name}")
    tmp = manifest.with_suffix(".new")
    tmp.write_text("".join(f"{digest}  {name}\n" for name, digest in current.items()), encoding="utf-8")
    tmp.replace(manifest)


if __name__ == "__main__":
    try:
        run(Path(sys.argv[1]), Path(sys.argv[2]), int(sys.argv[3]))
    except (OSError, ValueError) as e:
        sys.exit(f"FAIL: sweep manifest: {e}")
