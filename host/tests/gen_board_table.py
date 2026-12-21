#!/usr/bin/env python3
"""docs/BOARD-TABLE.md, written from the manifests.

A hardware table that is generated from the manifest cannot disagree with the manifest. The docs that restate pins in
prose are where the drift lives - REPO.md carried the T-Embed CC1101's radio on the board's nRF24 pins for a month -
so the table is not prose any more, and the prose that remains is what the checker compares.

    python3 host/tests/gen_board_table.py --write    # regenerate the file
    python3 host/tests/gen_board_table.py --check     # fail if it is not what the manifests say
"""
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
MANIFESTS = ROOT / "components/qareen/boards/manifests"
OUT = ROOT / "docs/BOARD-TABLE.md"

PINS = [
    ("panel CS", "cs"), ("panel DC", "dc"), ("panel SCLK", "sclk"), ("panel MOSI", "mosi"),
    ("panel RST", "rst"), ("backlight", "bl"),
    ("SD CS", "sd_cs"), ("SD MOSI", "sd_mosi"), ("SD MISO", "sd_miso"), ("SD SCLK", "sd_sclk"),
    ("radio CS", "radio_cs"), ("radio GDO0", "radio_irq"), ("radio SW0", "radio_sw0"), ("radio SW1", "radio_sw1"),
    ("radio BUSY", "radio_busy"), ("radio RST", "radio_rst"), ("radio DIO1", "radio_dio1"),
    ("I2C SDA", "i2c_sda"), ("I2C SCL", "i2c_scl"),
    ("IR TX", "ir_tx"), ("IR RX", "ir_rx"),
    ("power enable", "pwr_en"), ("battery ADC", "batt_adc"), ("user key", "user_key"),
    ("encoder A", "in_a"), ("encoder B", "in_b"), ("encoder key", "in_key"),
]


def table():
    flash = {}
    path = ROOT / "site/boards.json"
    if path.exists():
        flash = {b["id"]: b.get("flash_mb") for b in json.loads(path.read_text(encoding="utf-8"))["boards"]}
    out = []
    for p in sorted(MANIFESTS.glob("*.json")):
        d = json.loads(p.read_text(encoding="utf-8"))
        out.append((d, flash.get(d["id"])))
    return out


def render():
    lines = [
        "# Board table",
        "",
        "Generated from `components/qareen/boards/manifests/*.json` by `host/tests/gen_board_table.py`.",
        "Do not edit: run the generator. The manifests are what the build obeys, and this file is the same facts",
        "written for a person, so a pin here and a pin there cannot disagree.",
        "",
        "A pin of `-1` is a line the board does not carry; a row that is absent is a field the manifest does not",
        "have. Those are different facts and the difference matters to someone holding a meter.",
        "",
    ]
    for d, flash_mb in table():
        lines.append(f"## {d.get('name') or d['id']} (`{d['id']}`)")
        lines.append("")
        bus = (d.get("panel_bus") or "").replace("HB_PANEL_", "").replace("_SPI", "")
        lines.append(f"- panel: {bus or 'unknown'} {d.get('width')}x{d.get('height')}")
        lines.append(f"- flash: {flash_mb if flash_mb is not None else 'not in the catalogue'} MB")
        if "psram_mb" in d:
            lines.append(f"- PSRAM: {d['psram_mb']} MB")
        if "panel_controller" in d:
            lines.append(f"- panel controller: {d['panel_controller']}")
        lines.append(f"- input: {(d.get('input') or 'none').replace('HB_INPUT_', '')}")
        lines.append(f"- devices: {(d.get('devices') or '').replace('HB_DEV_', '')}")
        lines.append("")
        lines.append("| line | pin |")
        lines.append("| --- | --- |")
        for label, field in PINS:
            if field in d:
                lines.append(f"| {label} | {d[field]} |")
        if d.get("src"):
            lines.append("")
            lines.append("Where these facts come from:")
            for part in str(d["src"]).split(" | "):
                lines.append(f"- {part}")
        missing = [label for label, field in PINS if field not in d]
        if missing:
            lines.append("")
            lines.append("Not in this manifest: " + ", ".join(missing) + ".")
        lines.append("")
    return "\n".join(lines).rstrip("\n") + "\n"


def main(argv):
    body = render()
    if "--write" in argv:
        OUT.write_text(body, encoding="utf-8")
        print(f"gen_board_table: wrote {OUT.relative_to(ROOT)} from {len(table())} manifest(s)")
        return 0
    if not OUT.exists():
        print(f"gen_board_table: {OUT.relative_to(ROOT)} does not exist - run --write")
        return 1
    if OUT.read_text(encoding="utf-8") != body:
        print(f"gen_board_table: {OUT.relative_to(ROOT)} is not what the manifests say - run --write")
        return 1
    print(f"gen_board_table: {OUT.relative_to(ROOT)} matches {len(table())} manifest(s)")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
