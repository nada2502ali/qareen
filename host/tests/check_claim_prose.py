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

D3/D4: a row or a note that names a source file and the call it draws something from is a
citation, and a citation is checked against the file it names. C02 said screen_home.c draws
the scope word from hb_scope_active(), and screen_home.c calls no scope function at all - the
status strip in hb_widgets.c does. C31's note said app_recon.c asks hb_gate_check() at
launch, and app_recon.c contains no gate call - the launch path in hb_app.c asks it. Both
sentences read as facts about the code, and nothing in the tree read them as claims, which
is why they survived every sweep.
"""
import os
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

C_FILE = re.compile(r"\b([A-Za-z0-9_]+\.c)\b")
# A file named as the subject of what it does, and the call it is said to do it with. The window stops at a full stop
# or a semicolon, so a sentence about one file is not read against the next one, and it does not match a call that
# names its home in brackets ("hb_hal_nfc_poll() ... (hb_pn532.c)") - there the file is where the function lives, not
# what the sentence says calls it.
C_SUBJECT = re.compile(r"\b([A-Za-z0-9_]+\.c)\b[^.;]{0,80}?"
                       r"\b(draws|asks|calls|checks|reads|writes|prints|sets|shows|runs)\b[^.;]{0,60}?"
                       r"\b(hb_[a-z0-9_]+)\s*\(")
# D6: a citation that carries a line number is a promise about that line. C20 sent a reader to hb_console.c:215 for the
# console's verify command; :215 is inside a reboot comment and the command is at :479-481. The line is checked against
# the call the sentence was about - the nearest hb_ function named before the citation in the same block - within a
# window around the cited range, so a number that points at a comment is caught and a number that points at the call is
# not required to be the call's first line.
C_LINE = re.compile(r"\b([A-Za-z0-9_]+\.c):(\d+)(?:-(\d+))?\b")
WINDOW = 25
SKIP_DIRS = {".git", "vendor", "lvgl", "build", "node_modules", "managed_components", "__pycache__",
             "graphify-out"}


def strip_comments(text):
    text = re.sub(r"/\*.*?\*/", "", text, flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


def sources():
    """Every .c file in the tree by basename, so a citation resolves without the prose carrying a path."""
    index = {}
    for dirpath, dirnames, filenames in os.walk(ROOT):
        dirnames[:] = [d for d in dirnames if d not in SKIP_DIRS]
        for name in filenames:
            if name.endswith(".c"):
                index.setdefault(name, []).append(Path(dirpath) / name)
    return index


def blocks(text):
    """The file as blocks: one per claim row, one per comment.

    A citation is checked inside its own block, so a comment's sentence is not read against the
    row below it and a row's sentence is not read against the next row's.
    """
    out = []
    for m in re.finditer(r'X\("C\d+"', text):
        i, depth = m.end(), 1
        while i < len(text) and depth and i - m.start() < 4000:
            if text[i] == "(":
                depth += 1
            elif text[i] == ")":
                depth -= 1
            i += 1
        label = re.match(r'X\("(C\d+)"', text[m.start():]).group(1)
        out.append((label, text[m.start():i]))
    for m in re.finditer(r"/\*.*?\*/", text, flags=re.S):
        out.append(("the note above the row it belongs to", m.group(0)))
    return out


def main() -> int:
    raw = CLAIMS.read_text(encoding="utf-8")
    src = strip_comments(raw)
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
    index = sources()
    cited = 0
    for label, block in blocks(raw):
        for f, verb, fn in C_SUBJECT.findall(block):
            cited += 1
            paths = index.get(f)
            if not paths:
                bad.append(f"{label}: says {f} {verb} {fn}(), and the tree has no {f}")
                continue
            texts = [p.read_text(encoding="utf-8", errors="replace") for p in paths]
            if not any(fn + "(" in t for t in texts):
                bad.append(f"{label}: says {f} {verb} {fn}(), and {f} does not mention {fn}")
        for m in C_LINE.finditer(block):
            f, first, last = m.group(1), int(m.group(2)), int(m.group(3) or m.group(2))
            cited += 1
            paths = index.get(f)
            if not paths:
                bad.append(f"{label}: cites {f}:{first}, and the tree has no {f}")
                continue
            before = [x for x in re.finditer(r"\b(hb_[a-z0-9_]+)\s*\(", block[:m.start()])]
            if not before:
                continue
            fn = before[-1].group(1)
            lo, hi = max(1, first - WINDOW), last + WINDOW
            hit = False
            for p in paths:
                lines = p.read_text(encoding="utf-8", errors="replace").splitlines()
                if first > len(lines):
                    bad.append(f"{label}: cites {f}:{first}, and {f} has {len(lines)} lines")
                    hit = True
                    break
                if any(fn + "(" in l for l in lines[lo - 1:hi]):
                    hit = True
                    break
            if not hit:
                bad.append(f"{label}: cites {f}:{first} for {fn}(), and {fn} is not within {WINDOW} lines of it")
    if bad:
        print("check_claim_prose: a claim row says something the tree does not say:")
        for b in bad:
            print(f"  {b}")
        return 1
    print(f"check_claim_prose: {rows} claim rows, none names a board, a pin, a radio part or a flash size; "
          f"{cited} file+call citations resolve in the file they name")
    return 0


if __name__ == "__main__":
    sys.exit(main())
