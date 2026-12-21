#!/usr/bin/env python3
"""Do the docs say what the manifests say about hardware?

REPO.md carried the T-Embed CC1101's radio on CS 44 and GDO0 43 for a month after the manifest moved to 12 and 3.
Those two numbers are the board's nRF24 chip select and chip enable. A doc that disagrees with the manifest is worse
than a doc that says nothing: the manifest is what the build obeys, and a person wiring a board reads the doc.

So this reads the manifests - the source of truth - and checks every pin, bus and flash claim the docs restate. It
reports how many it checked and how many were wrong, not only the wrong ones: a checker that says "0 wrong" after
looking at three claims is the defect this file exists to prevent.

    python3 host/tests/check_doc_pins.py            # every doc in scope
    python3 host/tests/check_doc_pins.py --list     # the claims it read, with their verdicts
"""
import json
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
FLASH = {}
MANIFESTS = ROOT / "components/qareen/boards/manifests"

# Which manifest field a claim in a sentence is about. The qualifier decides: "CC1101 CS" is the radio's chip
# select, "SD CS" the card's, and a bare "CS" beside a display is the panel's.
QUALIFIED = [
    (re.compile(r"\b(CC1101|LORA|SX1262|RADIO|NRF24)\s+CS\b", re.I), "radio_cs"),
    (re.compile(r"\bGDO0\b", re.I), "radio_irq"),
    (re.compile(r"\bGDO2\b", re.I), "radio_irq"),
    (re.compile(r"\bSW0\b", re.I), "radio_sw0"),
    (re.compile(r"\bSW1\b", re.I), "radio_sw1"),
    (re.compile(r"\bSD\s+CS\b", re.I), "sd_cs"),
    (re.compile(r"\bSD\s+MOSI\b", re.I), "sd_mosi"),
    (re.compile(r"\bSD\s+MISO\b", re.I), "sd_miso"),
    (re.compile(r"\bSD\s+SCLK\b", re.I), "sd_sclk"),
    (re.compile(r"\bDC\b", re.I), "dc"),
    (re.compile(r"\bBL\b", re.I), "bl"),
    (re.compile(r"\bSCLK\b", re.I), "sclk"),
    (re.compile(r"\bMOSI\b", re.I), "mosi"),
    (re.compile(r"\bSDA\b", re.I), "i2c_sda"),
    (re.compile(r"\bSCL\b", re.I), "i2c_scl"),
    (re.compile(r"\bRST\b", re.I), "rst"),
    (re.compile(r"\bBUSY\b", re.I), "radio_busy"),
    (re.compile(r"\bDIO1\b", re.I), "radio_dio1"),
    (re.compile(r"\bCS\b", re.I), "cs"),
]

# Docs that restate hardware. A doc added here is a doc that can rot in a way this check can see.
DOCS = ["docs/REPO.md", "docs/BUILD.md", "docs/BOARD-PINS.md", "docs/BOARD-PROFILES.md",
        "docs/BOARD-IMAGES.md", "docs/FLASHING.md", "docs/HARDWARE.md"]


def flash_sizes():
    """The flash size per board, from the catalogue the release job checks image headers against."""
    path = ROOT / "site/boards.json"
    if not path.exists():
        return {}
    return {b["id"]: b.get("flash_mb") for b in json.loads(path.read_text(encoding="utf-8"))["boards"]}


def boards():
    out = {}
    for p in sorted(MANIFESTS.glob("*.json")):
        d = json.loads(p.read_text(encoding="utf-8"))
        out[d["id"]] = d
    return out


def names_for(bid, d):
    """The words a doc uses for this board: its id, its vendor name, and the model line."""
    keys = {bid, bid.replace("-", " ")}
    name = (d.get("name") or "").lower()
    if name:
        keys.add(name)
        # "LilyGo T-Embed CC1101" also answers to "T-Embed CC1101"
        keys.add(re.sub(r"^lilygo\s+", "", name))
    return keys


def board_of(line, table):
    hits = []
    low = line.lower()
    for bid, d in table.items():
        for k in names_for(bid, d):
            if k and k in low:
                hits.append(bid)
                break
    # "t-embed" is a prefix of "t-embed-cc1101": drop the shorter when both matched on the same line.
    if len(hits) > 1:
        hits = [h for h in hits if not any(h != o and h in o for o in hits)] or hits
    return hits[0] if len(hits) == 1 else None


def claims_in(line):
    """(field, value) pairs this line claims, in the order they appear.

    The most specific pattern wins the text it matched: "CC1101 CS 12" is the radio's chip select, not the panel's,
    and reading it as both would report a correct line as wrong. A line that says what a number used to be is
    history, not a claim, so it is skipped - the correction in REPO.md quotes 44 and 43 on purpose.
    """
    if re.search(r"\b(was|were|until|corrected|wrong|used to)\b", line, re.I):
        return []
    taken = []
    out = []
    # "RST" beside a radio model is the radio's reset line, and no manifest carries one: it is wired on the T-Deck
    # and the field does not exist, so the claim is counted as unsettled rather than compared to the panel's rst.
    if re.search(r"\b(SX1262|CC1101|LORA|RADIO)\b", line, re.I):
        for m in re.finditer(r"\bRST\b", line, re.I):
            n = re.match(r"\s+(\d{1,3})\b", line[m.end():m.end() + 8])
            if n:
                taken.append((m.start(), m.end() + n.end()))
                out.append(("radio_rst", int(n.group(1)), m.group(0)))
    for rx, field in QUALIFIED:
        for m in rx.finditer(line):
            if any(a <= m.start() < b for a, b in taken):
                continue
            tail = line[m.end():m.end() + 8]
            n = re.match(r"\s+(\d{1,3})\b", tail)
            if n:
                taken.append((m.start(), n.end() + m.end()))
                out.append((field, int(n.group(1)), m.group(0)))
    return out


def main(argv):
    table = boards()
    FLASH.update(flash_sizes())
    show = "--list" in argv
    checked = wrong = unsettled = 0
    current = None
    for rel in DOCS:
        path = ROOT / rel
        if not path.exists():
            continue
        for lineno, line in enumerate(path.read_text(encoding="utf-8").splitlines(), 1):
            b = board_of(line, table)
            if b:
                current = b
            elif not line.strip() or line.lstrip().startswith(("#", "- ")):
                # A new bullet or heading that names no board ends the previous board's paragraph.
                if line.lstrip().startswith(("#", "- ")):
                    current = None
            if current is None:
                continue
            # Flash size is a hardware claim the docs restate too, and the site catalogue carries the number the
            # release job checks the image header against.
            # Only a line that says "flash" is claiming a flash size: "sdkconfig.4mb" and "the evidence volume is
            # 1.9 MB" both carry an MB and neither is a hardware claim, and a checker that reads them as one reports
            # correct docs as wrong.
            for m in (re.finditer(r"\b(\d{1,2})\s?MB\b", line) if re.search(r"\bflash\b", line, re.I) else ()):
                checked += 1
                want = FLASH.get(current)
                if want is None:
                    unsettled += 1
                    print(f"unsettled {rel}:{lineno}: {current} {m.group(0)} - no flash size in the site catalogue")
                elif int(m.group(1)) != int(want):
                    wrong += 1
                    print(f"WRONG {rel}:{lineno}: {current} {m.group(0)} - the catalogue says {want} MB")
            for field, value, text in claims_in(line):
                # A pin the manifest does not carry cannot be settled here: the SX1262's reset line is wired on the
                # T-Deck and the manifest has no field for it. Counted, and named, rather than called wrong.
                if table[current].get(field) is None:
                    unsettled += 1
                    print(f"unsettled {rel}:{lineno}: {current} {text} {value} - the manifest has no {field} field")
                    continue
                checked += 1
                have = table[current].get(field)
                ok = have is not None and int(have) == value
                if not ok:
                    wrong += 1
                    print(f"WRONG {rel}:{lineno}: {current} {text} {value} - the manifest says {field} = {have}")
                elif show:
                    print(f"ok    {rel}:{lineno}: {current} {text} {value}")
    print(f"doc-pins: {checked} claim(s) checked against {len(table)} manifest(s), {wrong} wrong, "
          f"{unsettled} unsettled")
    return 1 if wrong else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
