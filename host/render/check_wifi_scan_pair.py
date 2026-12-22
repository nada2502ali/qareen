#!/usr/bin/env python3
"""Check two host renders after the same passive Wi-Fi Scan press."""
import json
from pathlib import Path
import os
import re
import sys


def read(path):
    return json.loads(Path(path).read_text(encoding="utf-8"))


def results(frame):
    """The value beside the Results row, read from the frame's texts.

    This used to read frame["rects"] and look for a row.label followed by a row.value. The sheet does not
    register row rects - the list is empty on every frame it draws - so the pair check could not see the
    row at all and reported the value as None on a page that was drawing it ("6 found 0s"). The texts are
    what the page draws, whatever drew them, so the value is the text that starts to the right of the
    label's box and whose line overlaps it.
    """
    texts = [t for t in frame.get("texts") or [] if (t.get("t") or "").strip()]
    for label in texts:
        if label["t"] != "Results":
            continue
        for value in texts:
            if value is label or value["x1"] < label["x2"] - 1:
                continue
            if value["y2"] < label["y1"] or value["y1"] > label["y2"] + 4:
                continue
            if not 0 <= value["y1"] <= value["y2"] < frame["h"]:
                continue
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
    # N9: the count is the fixture's, not six. HB_FAKE_APS_N asks the host for a different number of access points, and
    # the page then says "N found" while it holds every one of them, or "S shown of N" when the table is full - the
    # second shape's arithmetic is check_wifi_found's subject (24 of 30), so this check holds the count and the age.
    found = int(os.environ.get("HB_FAKE_APS_N") or 6)
    value = results(verified)
    if not (re.fullmatch(r"%d found \d+[smh]" % found, value or "")
            or re.fullmatch(r"\d+ shown of %d \d+[smh]" % found, value or "")):
        errors.append(f"verified after Scan: wanted the {found} host fixture results with age, got {value!r}")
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
