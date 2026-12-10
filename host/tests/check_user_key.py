#!/usr/bin/env python3
"""Q555 closed, then bound: the board's user button is declared and read, and nothing acts on it.

LilyGO's pin map for the T-Embed CC1101 (docs/pinmap_cn.md, V1.0 2026-06-23) puts an independent user button on
GPIO6, sourced to schematic page 2 and the factory test; Bruce's board header agrees (BK_BTN 6, wake pin 6). The
firmware declared nothing, so the button could not be read at all.

This checker held the declaration and the decision that came with it: the pin in the manifest and in the generated
table, and no source binding it to an action. The decision changed - the board's key has to be pressable before any
screen can be tested with it - so the rule changes with it, in the same commit and not before: the reader must read
the pin (active low, pull-up on), and nothing outside the reader may consume it, because what the key does is still
the sheet's decision and a consumer invented here would be a second owner of it.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
MAN = os.path.join(ROOT, "components/qareen/boards/manifests")
GEN = os.path.join(ROOT, "components/qareen/boards/hb_manifest_gen.c")
SRC = os.path.join(ROOT, "components/qareen/src")
WANT = {"t-embed-cc1101": 6}
problems = []


def main():
    for name in sorted(os.listdir(MAN)):
        if not name.endswith(".json"):
            continue
        board = name[:-5]
        text = open(os.path.join(MAN, name)).read()
        want = WANT.get(board, -1)
        m = re.search(r'"user_key":\s*"(-?\d+)"', text)
        if want == -1 and not m:
            continue
        if not m:
            problems.append("%s: no user_key declared, and this board's button is the one Q555 closed is about" % board)
            continue
        if int(m.group(1)) != want:
            problems.append("%s: user_key is %s, the board's button is on %d" % (board, m.group(1), want))
    gen = open(GEN).read()
    for board, pin in WANT.items():
        if not re.search(r'\.id = "%s".*?\.user_key = %d' % (board, pin), gen, re.S):
            problems.append("hb_manifest_gen.c does not carry .user_key = %d for %s" % (pin, board))
    if ".user_key = -1" not in gen:
        problems.append("hb_manifest_gen.c carries no board with user_key = -1: a board without the button must say so")
    # One reader, in the input HAL, and no consumer: the field may appear in the profile header,
    # the generated table and hb_hal_input.c, nowhere else. The reader is required - a pin that is
    # declared and read by nothing is a press nobody can make, which is what Q555 (closed) left open.
    READER = os.path.join("components", "qareen", "interfaces", "hb_hal_input.c")
    readers = []
    for dirpath, _, files in os.walk(SRC):
        for f in files:
            if not f.endswith(".c") and not f.endswith(".h"):
                continue
            p = os.path.join(dirpath, f)
            for i, ln in enumerate(open(p, errors="replace"), 1):
                if "user_key" in ln and "hb_manifest_gen" not in p:
                    readers.append((os.path.relpath(p, ROOT), i))
    outside = ["%s:%d" % (p, i) for p, i in readers if p != READER]
    if outside:
        problems.append("something outside the input reader acts on the user button, and what it does is the sheet's "
                        "decision, not a consumer invented here: %s" % ", ".join(outside))
    reader_src = open(os.path.join(ROOT, READER), encoding="utf-8").read()
    if "p->user_key" not in reader_src:
        problems.append("%s does not read p->user_key: the button is declared and read by nothing" % READER)
    if "!read_pin(s_user_key)" not in reader_src:
        problems.append("%s does not read the user key active low, which is how the board wires it" % READER)
    if not re.search(r's_user_key >= 0\) c\.pin_bit_mask', reader_src):
        problems.append("%s does not put the user key in the pin mask configured with the pull-up" % READER)
    doc = open(os.path.join(MAN, "t-embed-cc1101.json")).read()
    if "pinmap_cn" not in doc:
        problems.append("t-embed-cc1101.json does not name the pin map the button's pin comes from")
    if problems:
        print("check_user_key: %d violation(s)" % len(problems))
        for p in problems:
            print("  " + p)
        return 1
    print("check_user_key: %d board(s) with a declared button, read active low by %s, and no consumer of it"
          % (len(WANT), READER))
    return 0


if __name__ == "__main__":
    sys.exit(main())
