#!/usr/bin/env python3
"""Every device the boot must answer for has a probe that can answer for it, and the radio probe asks the claim first.

HB_DEV_PROBE_MASK in hb_board_profile.h is the list of claims the boot is allowed to FAIL a board for: the mask says
"this board said it has an SX1262, and the boot must find out". A bit in that mask with no probe behind it is a board
that can never confirm itself, and that is not a theoretical shape: the T-Deck claims an SX1262, nothing in the tree
probed an SX1262, so every T-Deck boot fell to the safe profile and drew nothing. The mask and the probes were two
lists, and only one of them was checked.

This check reads the mask out of the header and requires hb_hal_board.c to carry a `found |= HB_DEV_<bit>` for each
member, so a bit added to the mask without a probe fails here rather than on a board.

The second half is item 6 of the audit: a manifest carries one radio_cs, and the T-Deck's is the SX1262's chip select.
The CC1101 probe reads a VERSION register at that pin and accepts a plausible byte, so on the T-Deck it measured a
different chip. The probe must consult the board's claim (hb_radio_is_cc1101) before reading there, and this check
requires that the VERSION read sits inside a branch that asks it.

    python3 check_probe_mask.py [--selftest]
"""
import os
import re
import subprocess
import sys
import tempfile
from pathlib import Path

ROOT = Path(os.environ.get("QAREEN_ROOT") or Path(__file__).resolve().parents[2])
HEADER = ROOT / "components/qareen/boards/hb_board_profile.h"
PROBE = ROOT / "components/qareen/interfaces/hb_hal_board.c"

MASK = re.compile(r"#define\s+HB_DEV_PROBE_MASK\s*\(([^)]*)\)")


def mask_bits(header=None):
    header = Path(header or HEADER)
    try:
        text = header.read_text(encoding="utf-8")
    except OSError as e:
        sys.exit("check_probe_mask: cannot read %s (%s)" % (header, e.strerror))
    m = MASK.search(text)
    if not m:
        sys.exit("check_probe_mask: %s has no HB_DEV_PROBE_MASK - a check over an empty mask would pass by "
                 "finding nothing" % header)
    bits = re.findall(r"HB_DEV_[A-Z0-9_]+", m.group(1))
    if not bits:
        sys.exit("check_probe_mask: HB_DEV_PROBE_MASK names no HB_DEV_* bit: %r" % m.group(1))
    return bits


def problems(probe=None):
    probe = Path(probe or PROBE)
    try:
        text = probe.read_text(encoding="utf-8")
    except OSError as e:
        return ["%s cannot be read (%s) - the boot's probe set is not in the tree" % (probe, e.strerror)]
    out = []
    for bit in mask_bits():
        if not re.search(r"found\s*\|=\s*%s\b" % re.escape(bit), text):
            out.append("%s: HB_DEV_PROBE_MASK names %s and nothing in this file sets it, so a board that claims it "
                       "can never confirm itself: the boot falls to the safe profile, which has no panel driver, and "
                       "the device draws a screen nobody can see" % (probe, bit))
    # The CC1101 VERSION read must be inside a branch that asks the board's claim first.
    lines = text.splitlines()
    read_at = next((i for i, l in enumerate(lines) if "cc1101_read_reg(0x31)" in l), None)
    if read_at is None:
        out.append("%s: no cc1101_read_reg(0x31) - the CC1101 probe this check exists for is gone, which is not the "
                   "same as it being guarded" % probe)
    else:
        window = "\n".join(lines[max(0, read_at - 12):read_at])
        if "hb_radio_is_cc1101(" not in window:
            out.append("%s:%d: the CC1101 VERSION read is not inside a branch that asks hb_radio_is_cc1101(), so on a "
                       "board whose radio_cs belongs to an SX1262 it measures a different chip and calls the answer a "
                       "CC1101" % (probe, read_at + 1))
    return out


def selftest():
    probe = PROBE.read_text(encoding="utf-8")
    fails = 0

    def case(name, text, want):
        nonlocal fails
        with tempfile.TemporaryDirectory() as tmp:
            f = Path(tmp) / "hb_hal_board.c"
            f.write_text(text, encoding="utf-8")
            got = problems(probe=f)
        if not got:
            print("  FAIL selftest %s: the plant passed" % name)
            fails += 1
        elif not any(want in p for p in got):
            print("  FAIL selftest %s: refused, but not for the planted reason" % name)
            for p in got:
                print("    " + p[:200])
            fails += 1

    case("a masked device with no probe",
         re.sub(r"[^\n]*found\s*\|=\s*HB_DEV_SX1262[^\n]*\n", "", probe),
         "HB_DEV_SX1262")
    case("a radio probe that does not ask the claim",
         probe.replace("if (hb_radio_is_cc1101(bp->devices)) {", "if (true) {"),
         "hb_radio_is_cc1101")
    if fails:
        print("check_probe_mask: selftest FAILED - %d plant(s) not refused as named" % fails)
        return 1
    print("check_probe_mask: selftest - 2 plants, each refused by name")
    return 0


def main(argv):
    if "--selftest" in argv:
        return selftest()
    bits = mask_bits()
    got = problems()
    if got:
        print("check_probe_mask: %d violation(s)" % len(got))
        for p in got:
            print("  " + p)
        return 1
    print("check_probe_mask: %d masked device(s) - %s - every one has a probe that can set it, and the CC1101 read "
          "asks the board's claim before it reads a register at the radio's chip select"
          % (len(bits), ", ".join(bits)))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
