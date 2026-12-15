#!/usr/bin/env python3
"""Compare exactly the frames counted by the sweep, including special cases."""
import hashlib
import json
from collections import Counter
from pathlib import Path
import sys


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
        print(f"frame: {name} [{device}; boot={boot}{note}]")
        current[name] = hashlib.sha256(ppm.read_bytes()).hexdigest()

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
