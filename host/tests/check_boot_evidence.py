#!/usr/bin/env python3
"""Q512 closed: the evidence module is started at boot, and a failure to start is surfaced.

The row was that nothing in the firmware called hb_evidence_init() or hb_evidence_case_begin(): the chain was never
loaded at boot, no case was ever opened, and the module was guarded only by a directory that a call nobody made would
have created. The call is there now (qareen.c), the console's `case begin` is the caller for the other one, and the
writer refuses by name when no case is open.

This holds the part a refactor could drop silently: the init runs, it runs after the settings store and the card are
up (it reads the case identity from one and the chain from the other), and its failure reaches the boot fault line
rather than the log alone. A device that cannot start its evidence store must say so on the glass.
"""
import os
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
SRC = os.path.join(ROOT, "components/qareen/src/qareen.c")
CONSOLE = os.path.join(ROOT, "components/qareen/src/core/hb_console.c")
problems = []


def main():
    text = open(SRC).read()
    lines = text.splitlines()
    at = None
    for i, ln in enumerate(lines):
        if "hb_evidence_init()" in ln and "=" in ln:
            at = i
            break
    if at is None:
        problems.append("qareen.c does not call hb_evidence_init(): the evidence store is never started at boot")
    else:
        window = "\n".join(lines[at:at + 10])
        if "hb_boot_fault_note(" not in window:
            problems.append("a failed hb_evidence_init() is not recorded on the boot fault line")
        if "hb_boot_fault_headline(" not in window:
            problems.append("a failed hb_evidence_init() does not reach the headline the operator reads")
        before = "\n".join(lines[:at])
        for must in ("hb_config_init(", "boot_sequence()"):
            if must not in before:
                problems.append("hb_evidence_init() runs before %s, which it reads" % must)
    console = open(CONSOLE).read()
    if "hb_evidence_case_begin(" not in console and "hb_evidence_case_new(" not in console:
        problems.append("nothing opens a case: hb_evidence_case_begin/new has no caller outside the module")
    if problems:
        print("check_boot_evidence: %d violation(s)" % len(problems))
        for p in problems:
            print("  " + p)
        return 1
    print("check_boot_evidence: init runs after the settings store and the card, its failure reaches the boot fault "
          "line, and a case is opened from the console")
    return 0


if __name__ == "__main__":
    sys.exit(main())
