#!/usr/bin/env python3
"""A terminal command that ran, and one that was refused, are records in the evidence chain.

Item 2 of the 2026-12-10 order. Before this, the dispatcher wrote two hb_log_write() lines and nothing else: the
log is a ring the next boot overwrites, so a command run on a device left no record a person could read later,
and a refusal - the interesting one - left none at all.

What is measured, and from where: the harness runs the terminal page and drives it the way a person does - it
presses the one chip the page draws and types a word no command answers - then prints the name and the body the
page handed the evidence writer. So this reads the page's own act, not a string in the source.

Stub, declared: hb_evidence_write in the render harness is a stub that keeps the last name and body. This proves
what the page hands over; it says nothing about the bytes on a card, which host/tests/test_evidence.c covers. A
rendered frame is not evidence about the storage layer.

Usage:
  check_terminal_record.py             the gate
  check_terminal_record.py --verbose   the probe's own lines
"""
import os
import pathlib
import re
import subprocess
import sys

HERE = pathlib.Path(__file__).resolve().parent
RENDER = HERE.parent / "render" / "render"


def probe():
    env = dict(os.environ)
    env.pop("HB_ALLOW_DIRTY", None)
    p = subprocess.run([str(RENDER), "shellprobe"], capture_output=True, text=True, cwd=str(RENDER.parent),
                       env=env, timeout=120)
    return p.returncode, p.stdout + p.stderr


def main():
    verbose = "--verbose" in sys.argv[1:]
    if not RENDER.exists():
        print("check_terminal_record: FAIL there is no render binary - run make render; a check that runs "
              "nothing is not a pass")
        return 1
    rc, out = probe()
    if verbose:
        print(out)
    fails = []
    if rc != 0:
        fails.append(f"the probe exited {rc} - it did not reach the terminal page")
    for what in ("input field", "command chip"):
        if not re.search(r"^shellprobe\|%s: found$" % what, out, re.M):
            fails.append(f"the probe could not find the {what} on the terminal page - the record cannot be "
                         f"measured from a page it could not drive")
    run = re.search(r"^shellprobe\|run body: (.*)$", out, re.M)
    ref = re.search(r"^shellprobe\|refused body: (.*)$", out, re.M)
    if not run:
        fails.append("no run record was printed - the chip's press reached no record")
    if not ref:
        fails.append("no refusal record was printed - an unknown command reached no record")
    if run and ref:
        rb, fb = run.group(1), ref.group(1)
        # The name the record is filed under, the act, and the three fields that keep two runs apart.
        for what, body, act in (("run", rb, "run help"), ("refusal", fb, "refused nope: unknown command")):
            if "terminal " + act not in body:
                fails.append(f"the {what} record reads {body!r}, which does not name 'terminal {act}'")
            for field in ("boot ", "uptime ", "n "):
                if field not in body:
                    fails.append(f"the {what} record carries no {field.strip()} field: two runs of the same "
                                 f"command would be the same bytes, and the writer files identical bytes once")
        if rb == fb:
            fails.append("the run record and the refusal record are the same bytes - one of them is not a record")
    names = set(re.findall(r"^shellprobe\|(?:run|refused) file='([^']*)'", out, re.M))
    if names and names != {"terminal"}:
        fails.append(f"the records were filed under {sorted(names)}, not under 'terminal'")
    if fails:
        for f in fails:
            print(f"check_terminal_record: FAIL {f}")
        return 1
    print("check_terminal_record: the terminal's run and its refusal both reach the evidence writer, filed "
          "under 'terminal', each carrying the boot, the uptime and a counter so two runs are two records")
    return 0


if __name__ == "__main__":
    sys.exit(main())
