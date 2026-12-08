#!/usr/bin/env python3
"""Q311: the console's command set was typed by hand in three places and the dispatch knew better.

The dispatch in hb_console.c's run() is the source of truth: a command that is not there is not a
command. Two other places name the set - the help() text beside the dispatch, and the Console row of
docs/FEATURE-INVENTORY.md - and both were hand-copied, which is how the row came to list ten of the
fourteen commands while the console answered fourteen.

--write regenerates the inventory row from the dispatch. Without it the check fails when any of the
three disagrees, so the next command added to the dispatch cannot land without the row and the help
text moving with it.

Both directions, because one direction is half a check. Every dispatch command needs a help line and
every help line's command word must be a command the dispatch answers; the first version kept a help
line's word only when it was already in the dispatch, so a help line advertising a command nothing
answers passed silently. A help line that names no command at all (the multi-step note "change a PIN")
is listed in PROSE, so a new prose line fails the check until someone says which it is.

And the gated heading is a promise, not a heading: every command printed under "writes, gated by ...
and recorded" must reach console_write() or console_write_effect(). That assertion is the one that
would have caught `detect reset` clearing the detection tables with no gate and no record while the
help listed it as gated.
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


# Help lines that name no command: the multi-step note, not a claim about the dispatch.
PROSE = {"change"}


def help_body():
    """The help() function's own text. The file has other printfs that look like help lines."""
    src = CONSOLE.read_text()
    start = src.find("static void help(void)")
    if start < 0:
        return ""
    end = src.find("\nstatic ", start + 1)
    return src[start: end if end > 0 else len(src)]


def help_lines():
    """(text, is_heading) for each line help() prints, in order. A heading ends with a colon."""
    src = help_body()
    out = []
    for text in re.findall(r'printf\("  ([^"\\]*)\\n"', src):
        out.append((text, text.rstrip().endswith(":")))
    return out


def gated_section():
    """The commands printed under the heading that promises a gate and a record."""
    cmds, inside = [], False
    for text, is_heading in help_lines():
        if is_heading:
            inside = "gated by" in text
            continue
        if inside:
            words = text.split()
            word = words[0] if words else ""
            if word and word not in PROSE and not word.endswith(":"):
                # Subcommands are their own promise: `detect findings` under
                # a gated heading must not borrow `detect known`'s gate.
                cmds.append(" ".join(words[:2]) if word == "detect" and len(words) > 1 else word)
    return cmds


def dispatch_blocks(cmd):
    """Every body the dispatch has for one command word: a word can be answered in more than one
    place (reboot has a recovery branch and a normal one), and a command counts as reaching a gate
    when any of its bodies does."""
    src = CONSOLE.read_text()
    out, at = [], src.find('!strcmp(line, "%s")' % cmd)
    while at >= 0:
        nxt = src.find('!strcmp(line, "', at + 1)
        out.append(src[at: nxt if nxt > 0 else len(src)])
        at = src.find('!strcmp(line, "%s")' % cmd, at + 1)
    return out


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
    # The reverse direction: every help line's command word must be one the dispatch answers.
    unanswered = []
    for text, is_heading in help_lines():
        if is_heading:
            continue
        word = text.split()[0] if text.split() else ""
        # A first word ending in a colon is a label ("RECOVERY: ..."), not a command name.
        if word.endswith(":"):
            continue
        if word and word not in PROSE and word not in cmds:
            unanswered.append(word)
    if unanswered:
        print("check_console: the help text advertises commands the dispatch does not answer: %s"
              % " ".join(sorted(set(unanswered))))
        bad += 1
    # The gated heading must be true of every command under it.
    def reaches_gate(entry):
        parts = entry.split()
        blocks = dispatch_blocks(parts[0])
        if len(parts) > 1:
            blocks = [b for b in blocks if '"%s"' % parts[1] in b]
        return any("console_write" in b for b in blocks)
    ungated = [c for c in gated_section() if not reaches_gate(c)]
    if ungated:
        print("check_console: the help lists these under 'gated and recorded' but the dispatch never "
              "reaches console_write/console_write_effect: %s" % " ".join(ungated))
        bad += 1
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
