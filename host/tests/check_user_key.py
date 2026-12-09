#!/usr/bin/env python3
"""Q555 closed: the board's user button is declared, and nothing acts on it yet.

LilyGO's pin map for the T-Embed CC1101 (docs/pinmap_cn.md, V1.0 2026-06-23) puts an independent user button on
GPIO6, sourced to schematic page 2 and the factory test; Bruce's board header agrees (BK_BTN 6, wake pin 6). The
firmware declared nothing, so the button could not be read at all.

This checker holds the declaration and the decision that came with it: the pin is in the manifest and in the
generated table, and no source binds it to an action. A pin map describes the reference design - whether the button
is populated on a given unit is a question for the board in hand, and that is written down rather than assumed.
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
    # Nothing acts on it: the field may appear in the profile header and the generated table, nowhere else.
    readers = []
    for dirpath, _, files in os.walk(SRC):
        for f in files:
            if not f.endswith(".c") and not f.endswith(".h"):
                continue
            p = os.path.join(dirpath, f)
            for i, ln in enumerate(open(p, errors="replace"), 1):
                if "user_key" in ln and "hb_manifest_gen" not in p:
                    readers.append("%s:%d" % (os.path.relpath(p, ROOT), i))
    if readers:
        problems.append("something reads the user button, and Q555 closed binds no action to it yet: %s" % ", ".join(readers))
    doc = open(os.path.join(MAN, "t-embed-cc1101.json")).read()
    if "pinmap_cn" not in doc:
        problems.append("t-embed-cc1101.json does not name the pin map the button's pin comes from")
    if problems:
        print("check_user_key: %d violation(s)" % len(problems))
        for p in problems:
            print("  " + p)
        return 1
    print("check_user_key: %d board(s) with a declared button, %d without, and no reader bound to it"
          % (len(WANT), 0))
    return 0


if __name__ == "__main__":
    sys.exit(main())
