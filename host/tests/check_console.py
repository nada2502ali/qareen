#!/usr/bin/env python3
"""Q311: the console's command set was typed by hand in three places and the dispatch knew better.

The dispatch in hb_console.c's run() is the source of truth: a command that is not there is not a
command. Two other places name the set - the help() text beside the dispatch, and the Console row of
docs/FEATURE-INVENTORY.md - and both were hand-copied, which is how the row came to list ten of the
fourteen commands while the console answered fourteen.

--write regenerates the inventory row from the dispatch. Without it the check fails when any of the
three disagrees, so the next command added to the dispatch cannot land without the row and the help
text moving with it.
"""
import re
import sys
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
CONSOLE = ROOT / "components/qareen/src/core/hb_console.c"
INVENTORY = ROOT / "docs/FEATURE-INVENTORY.md"


def dispatch_commands():
    """Every command the run() loop compares the typed line against."""
    src = CONSOLE.read_text()
    return sorted(set(re.findall(r'!strcmp\(line, "([a-z]+)"\)', src)))


def help_commands(known):
    """Every known command the help text has a line for: the first word of a printf that starts two
     spaces in, kept only when it is a command. A prose line's first word is not in the dispatch, so
    it cannot make the sets agree by accident."""
    src = CONSOLE.read_text()
    firsts = re.findall(r'printf\("  ([a-z]+)', src)
    return sorted({f for f in firsts if f in known})


def inventory_row(text):
    for line in text.splitlines():
        if line.startswith("| Console |"):
            return line
    return None


def main():
    write = "--write" in sys.argv
    cmds = dispatch_commands()
    if not cmds:
        print("check_console: the dispatch yielded no commands - the parse is wrong, not the console")
        return 1
    helped = help_commands(cmds)
    missing_help = [c for c in cmds if c not in helped]
    text = INVENTORY.read_text()
    row = inventory_row(text)
    want = "| Console | `src/core/hb_console.c` : `hb_console_start()` | `%s` |" % " ".join(cmds)
    if row is None:
        print("check_console: docs/FEATURE-INVENTORY.md has no Console row")
        return 1
    if write and row != want:
        INVENTORY.write_text(text.replace(row, want, 1))
        row = want
    bad = 0
    if missing_help:
        print("check_console: the dispatch has commands the help text does not list: %s"
              % " ".join(missing_help))
        bad += 1
    if row != want:
        print("check_console: the inventory row does not match the dispatch")
        print("  row:  %s" % row)
        print("  want: %s" % want)
        bad += 1
    if not bad:
        print("check_console: %u commands in the dispatch, all in help() and in the inventory row"
              % len(cmds))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
