#!/usr/bin/env python3
"""Check two host renders after the same passive Wi-Fi Scan press."""
import json
from pathlib import Path
import re
import sys


def read(path):
    return json.loads(Path(path).read_text(encoding="utf-8"))


def results(frame):
    rects = frame["rects"]
    for name, value in zip(rects, rects[1:]):
        if name["what"] == "row.label" and name["t"] == "Results" and value["what"] == "row.value":
            if 0 <= value["y1"] <= value["y2"] < frame["h"] and not value.get("tr"):
                return value["t"]
    return None


def drawn(frame):
    return [t["t"] for t in frame["texts"] if t.get("t") and t.get("v")]


def check(board, verified, absent):
    errors = []
    for frame, device, verdict in [(verified, "provisioned-fixture", "verified"),
                                    (absent, "unprovisioned", "absent")]:
        observed = frame.get("board"), frame.get("device_state"), frame.get("boot_state")
        if observed != (board, device, verdict):
            errors.append(f"expected {board}/{device}/{verdict}, saw {observed}")
    value = results(verified)
    if not re.fullmatch(r"6 found \d+[smh]", value or ""):
        errors.append(f"verified after Scan: wanted the six host fixture results with age, got {value!r}")
    value = results(absent)
    if value != "no scan yet":
        errors.append(f"absent after Scan: wanted 'no scan yet', got {value!r}")
    if not any("image not verified" in t or "could not check the image" in t for t in drawn(absent)):
        errors.append("absent after Scan: the boot refusal is not visible")
    if any(t.startswith("scanning for ") for t in drawn(verified)):
        errors.append("verified after Scan: the finished scan still says it is scanning")
    for error in errors:
        print(f"FAIL {board} Wi-Fi Scan pair: {error}")
    return int(bool(errors))


if __name__ == "__main__":
    board, allowed, denied = sys.argv[1:]
    try:
        sys.exit(check(board, read(allowed), read(denied)))
    except (OSError, ValueError, KeyError) as error:
        sys.exit(f"FAIL {board} Wi-Fi Scan pair: {error}")
