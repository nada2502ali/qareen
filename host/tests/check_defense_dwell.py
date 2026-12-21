#!/usr/bin/env python3
"""A13: the defence page's note about its sweep must describe the sweep.

The defect: the note said "one sweep is every channel the region allows, 400 ms each" and the poll timer
that hops the channel ran at 600 ms, so the sentence a person reads about the sweep was not the sweep -
a claim about a timing that nothing compared with the timing. The note is the approved copy and it is
what the product says, so the timer is what moves; both come from DEFENSE_HOP_MS now.

This reads the drawn sentence and the timer's constant out of the one file that owns both and compares
them. It is a source check on purpose: the number a person reads is a string literal, and the only thing
that can go wrong is the two disagreeing again.

An empty set is not a pass: a parse that finds no note or no timer fails.
"""
import re
import sys
from pathlib import Path

SRC = (Path(__file__).resolve().parent.parent.parent / "components" / "qareen" / "src" / "apps"
       / "app_defense.c")


def main():
    if not SRC.exists():
        print("check_defense_dwell: %s does not exist" % SRC)
        return 1
    text = SRC.read_text(encoding="utf-8")

    const = re.search(r"#define\s+DEFENSE_HOP_MS\s+(\d+)", text)
    note = re.search(r"region allows,\s*(\d+)\s*ms each", text)
    timer = re.search(r"lv_timer_create\(\s*poll_cb\s*,\s*([A-Za-z_0-9]+)\s*,", text)
    if not const:
        print("check_defense_dwell: DEFENSE_HOP_MS is gone - the note and the timer have no shared number")
        return 1
    if not note:
        print("check_defense_dwell: the note's dwell sentence is gone - nothing states the sweep's dwell")
        return 1
    if not timer:
        print("check_defense_dwell: the poll timer is gone - nothing hops the channel")
        return 1

    hop = int(const.group(1))
    said = int(note.group(1))
    used = timer.group(1)
    fails = 0

    def check(what, ok, detail=""):
        nonlocal fails
        if not ok:
            fails += 1
            print("  FAIL %s%s" % (what, (": " + detail) if detail else ""))

    check("the note says what the timer uses", said == hop, "note %d ms, DEFENSE_HOP_MS %d" % (said, hop))
    check("the timer uses the constant, not a literal", used == "DEFENSE_HOP_MS", used)
    print("check_defense_dwell: note %d ms, DEFENSE_HOP_MS %d, timer %s, %d failed"
          % (said, hop, used, fails))
    return 1 if fails else 0


if __name__ == "__main__":
    sys.exit(main())
