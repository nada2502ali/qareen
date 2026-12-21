#!/usr/bin/env python3
"""A receive sweep takes its band from the region module, not from a literal.

The defense app hopped 13 channels on every domain, so on unknown-restrictive (the
fail-closed default) and on US - both of which allow 1 to 11 - two dwells of every
thirteen sat outside the band, and the channel row said "of 13" on a domain that
permits eleven. The band belongs to hb_region; this check refuses an app source that
moves the receiver without asking it, and refuses a channel count written into an
app.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
APPS = ROOT / "components/qareen/src/apps"

# A line that names a channel and the number 13 is a count written into the app:
# "s_channel % 13", "sweeping 13 channels", "of 13". None of them can be right on
# every domain, so none of them may appear.
COUNT = re.compile(r"\b(chan\w*|channel\w*)\b.*\b13\b|\b13\b.*\b(chan\w*|channel\w*)\b|\bof 13\b", re.I)

def main() -> int:
    bad = []
    for p in sorted(APPS.glob("*.c")):
        src = p.read_text(errors="ignore")
        if "hb_hal_wifi_set_channel" not in src:
            continue
        if "hb_region_next_channel" not in src:
            bad.append(f"{p.name}: moves the receiver without hb_region_next_channel")
        for n, line in enumerate(src.splitlines(), 1):
            if COUNT.search(line):
                bad.append(f"{p.name}:{n}: channel count written in the app: {line.strip()}")
    if bad:
        print("check_channel_bounds: the band a sweep may use belongs to hb_region:")
        for b in bad:
            print(f"  {b}")
        return 1
    print("check_channel_bounds: every app that moves the receiver takes its band from hb_region")
    return 0

if __name__ == "__main__":
    sys.exit(main())
