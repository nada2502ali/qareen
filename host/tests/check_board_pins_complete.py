#!/usr/bin/env python3
"""Every device a manifest declares has a pin field, and every pin field belongs to a device it declares.

Mechanical, and that is the point: it needs no vendor source and no schematic, so it holds on a board nobody has opened and
on a board whose numbers are wrong. It would have caught the T-Embed's SD card being described by the microphone clock's pin
only in the sense that a field was present; what it catches is the other half - a devices bit with no pin field at all, and a
pin field with no device behind it, which is a manifest describing hardware it does not declare or declaring hardware it
cannot address.

It does NOT check that a pin number is right. Nothing static can: that is the vendor's map and, ultimately, the board.
"""
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
MANIFESTS = ROOT / "components/qareen/boards/manifests"

# Which pin fields belong to which devices bit. The display and the input are not devices bits; they are the panel and the
# reader, and their pins are checked by the board build.
DEVICE_PINS = {
    "HB_DEV_CC1101": ["radio_cs", "radio_irq"],
    "HB_DEV_SX1262": ["radio_cs", "radio_busy", "radio_rst", "radio_dio1"],
    "HB_DEV_PN532": ["i2c_sda", "i2c_scl"],
    "HB_DEV_IR": ["ir_tx", "ir_rx"],
    "HB_DEV_SD": ["sd_cs", "sd_mosi", "sd_miso", "sd_sclk"],
    "HB_DEV_BATTERY": ["batt_adc"],
    "HB_DEV_FUEL_GAUGE": ["i2c_sda", "i2c_scl"],
    "HB_DEV_KEYBOARD": ["kb_sel", "kb_in", "kb_int", "kb_sel_n", "kb_in_n"],
    "HB_DEV_TRACKBALL": ["in_a", "in_b", "in_key"],
    "HB_DEV_ENCODER": ["in_a", "in_b", "in_key"],
}

# Pin fields a manifest may carry that are not a declared device's: the panel, the reader, the power switch.
# The panel's own pins, the power switch, the radio's band switch, the bus lines a manifest may carry for a device it does
# not declare (an I2C bus is shared and a manifest that carries its pins is describing the bus, not claiming a device), and
# the documentation fields that are not pins at all.
NON_DEVICE = {"cs", "dc", "sclk", "mosi", "rst", "bl", "user_key", "pwr_en", "radio_sw0", "radio_sw1",
              "swap_xy", "mirror_x", "mirror_y", "invert", "no_reset", "i2c_sda", "i2c_scl", "kb_i2c_addr",
              "data", "rd", "wr", "keys_doc"}


def main():
    bad = 0
    files = sorted(MANIFESTS.glob("*.json"))
    if not files:
        print("check_board_pins_complete: no manifests under %s" % MANIFESTS)
        return 1
    for f in files:
        m = json.loads(f.read_text(encoding="utf-8"))
        devices = [d.strip() for d in str(m.get("devices", "")).split("|") if d.strip()]
        keys = set(m.keys())
        for dev in devices:
            if dev in ("HB_DEV_NONE", "0"):
                continue
            want = DEVICE_PINS.get(dev)
            if want is None:
                print("check_board_pins_complete: %s declares %s, which this check has no pin fields for - add it to "
                      "DEVICE_PINS rather than letting it pass unseen" % (f.name, dev))
                bad += 1
                continue
            if not any(k in keys and str(m[k]).strip() not in ("", "-1") for k in want):
                print("check_board_pins_complete: %s declares %s and carries none of its pins (%s)"
                      % (f.name, dev, ", ".join(want)))
                bad += 1
        owned = set()
        for dev in devices:
            owned.update(DEVICE_PINS.get(dev, []))
        for k in keys:
            if k in NON_DEVICE or k in ("id", "name", "doc", "panel_bus", "width", "height", "input", "devices"):
                continue
            if k not in owned:
                print("check_board_pins_complete: %s carries pin field %r, which belongs to no device it declares (%s)"
                      % (f.name, k, ", ".join(devices)))
                bad += 1
    if bad:
        return 1
    print("check_board_pins_complete: %d manifest(s); every declared device has a pin and every pin has a device. This "
          "check does not know whether a pin number is correct - only the vendor map and the board can say that."
          % len(files))
    return 0


if __name__ == "__main__":
    sys.exit(main())
