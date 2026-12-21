#!/usr/bin/env python3
"""A claim row's prose names no board, pin, radio part or flash size.

needs and why are drawn verbatim on the device's own Capabilities page. Which board
carries which part is the manifest's to say, and the row that draws a board reads the
generated profile table; a board fact written into this prose is a second owner of the
manifest, and a second owner drifts. The C15 row said "cardputer and t-embed-cc1101 both
declare HB_DEV_IR" when only one did, and a Cardputer told its owner it had an IR part it
does not have.

This is the mechanical half of the rule written above the table: the prose may describe
what the app does and what it cannot do, and it may not describe hardware.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
CLAIMS = ROOT / "components/qareen/src/core/hb_claims.h"

BOARD = re.compile(r"\b(cardputer|t-embed|t-deck|t-display|safe-s3)\b", re.I)
PART = re.compile(r"\b(cc1101|pn532|sx1262|st7789\w*|bq27220|nrf24\w*|esp32-?s3|esp32)\b", re.I)
PIN = re.compile(r"\bGPIO\s?\d+\b|\bpin\s+\d+\b", re.I)
FLASH = re.compile(r"\b(4|8|16|32)\s?MB\b")

RULES = (("board", BOARD), ("radio part", PART), ("pin", PIN), ("flash size", FLASH))


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def main() -> int:
    src = strip_comments(CLAIMS.read_text(encoding="utf-8"))
    parts = re.split(r'X\("(C\d+)"', src)
    bad = []
    rows = 0
    for i in range(1, len(parts) - 1, 2):
        cid, chunk = parts[i], parts[i + 1]
        rows += 1
        for kind, pat in RULES:
            m = pat.search(chunk)
            if m:
                bad.append(f"{cid}: the prose names a {kind}: {m.group(0)!r}")
    if bad:
        print("check_claim_prose: a claim row describes hardware, which the manifest owns:")
        for b in bad:
            print(f"  {b}")
        return 1
    print(f"check_claim_prose: {rows} claim rows, none names a board, a pin, a radio part or a flash size")
    return 0


if __name__ == "__main__":
    sys.exit(main())
