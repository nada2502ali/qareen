#!/usr/bin/env python3
"""The fuel gauge's decode refuses what is not a charge.

A board's I2C read cannot run in this tree, but the arithmetic that decides whether the bytes are a charge at all can,
and that is the half that stops a stub from closing the row. ./render gauge prints a verdict for each planted pair;
this check holds those verdicts, and it fails if a value outside the window is accepted.
"""
import pathlib
import subprocess
import sys

RENDER = pathlib.Path(__file__).resolve().parents[1] / "render"

WANT = {
    "real-78": (1, 0),
    "real-100": (1, 0),
    "soc-101": (0, 0),
    "soc-255": (0, 0),
    "volt-4100": (0, 1),
    "volt-3200": (0, 1),
    "volt-9000": (0, 0),
    "keyboard-0": (1, 0),
}


def main():
    out = subprocess.run(["./render", "gauge"], capture_output=True, text=True, cwd=RENDER)
    if out.returncode:
        print("check_gauge: ./render gauge exited %d: %s" % (out.returncode, out.stderr.strip()[:200]))
        return 1
    bad = 0
    seen = 0
    for line in out.stdout.splitlines():
        name = line.split()[0]
        if name not in WANT:
            continue
        f = dict(kv.split("=") for kv in line.split()[1:])
        seen += 1
        got = (int(f["soc_ok"]), int(f["mv_ok"]))
        if got != WANT[name]:
            print("check_gauge: %s: soc_ok/mv_ok %s, expected %s" % (name, got, WANT[name]))
            bad += 1
    if seen != len(WANT):
        print("check_gauge: %d of %d cases came back" % (seen, len(WANT)))
        return 1
    if bad:
        print("check_gauge: %d of %d case(s) judged wrong" % (bad, seen))
        return 1
    print("check_gauge: %d planted pair(s), every one judged as it must be (0..100 %%, 2500..4400 mV)" % seen)
    return 0


if __name__ == "__main__":
    sys.exit(main())
