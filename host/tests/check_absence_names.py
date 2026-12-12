#!/usr/bin/env python3
"""A check that reports a thing absent shows what it looked at.

check_device_compile printed "build/compile_commands.json is absent" for two CI runs and every local set while a
ten-megabyte file sat in the tree: the paths it built were relative and the entries it compared them with were
absolute, so nothing matched and the gate reported the one thing it had not tested (Q812). Absence is the one claim
indistinguishable from a real absence, so it is the one claim that has to carry its own evidence - the exact path or
pattern, and whether it existed.

This gate reads the checkers and fails a message that names an absence without naming what was looked at. It states
its own coverage on every run, in both directions, because a green here must not be read as more than it is:
  - it is line-based and statement-shaped: it joins the lines of one print() or sys.exit() call and reads the text,
    so a message assembled from a variable at runtime is invisible to it;
  - it reads the Python checkers only. The shell checkers are counted and named as not covered.
"""
import os
import pathlib
import re
import sys

ROOT = pathlib.Path(os.environ.get("QAREEN_ROOT") or pathlib.Path(__file__).resolve().parents[2]).resolve()
DIRS = [ROOT / "host/tests", ROOT / "host/render"]
# The claim, not the word: "%d character(s) missing" is a count and "a field that can be absent" is a comment inside a
# message. What this looks for is a sentence that says a named thing is not there.
ABSENT = re.compile(r"(\b(is|are|was|were)\s+(missing|absent)\b|\bnot found\b|\bno such\b|\bcould not find\b|"
                    r"\bcannot find\b|\b(does|do) not exist\b)", re.I)
# Anything that names a place: an absolute path, a format placeholder, a file variable, a quoted identifier, a join.
PLACE = re.compile(r"(/[A-Za-z0-9_.\-]+|%[sdrx]|%\(|\{[a-z_]+\}|os\.path\.|pathlib|\b(SRC|DOC|TABLE|PATH|FLAGS|MAKE|HERE|ROOT|PAGE|MANIFEST|LEDGER|FILE|WEB|SOURCES)\b)")
OPENER = re.compile(r"(print\(|sys\.exit\(|fail\(|echo )")


def statement(lines, i):
    """The print/sys.exit call starting at line i, with its continuation lines, up to eight."""
    text = ""
    depth = 0
    for j in range(i, min(i + 8, len(lines))):
        text += lines[j] + " "
        depth += lines[j].count("(") - lines[j].count(")")
        if depth <= 0 and j > i:
            break
        if depth <= 0 and j == i:
            break
    return text


def main():
    py_files, offenders, unreadable = [], [], []
    for d in DIRS:
        if not d.is_dir():
            unreadable.append(str(d))
            continue
        py_files.extend(sorted(d.glob("check_*.py")))
    if not py_files:
        print("check_absence_names: no checker found under %s - 0 of 0 is not a pass"
              % ", ".join(str(d) for d in DIRS))
        return 1
    for p in py_files:
        try:
            lines = p.read_text(encoding="utf-8").splitlines()
        except (OSError, UnicodeDecodeError) as e:
            unreadable.append("%s (%s)" % (p, e))
            continue
        if p.name == "check_absence_names.py":
            continue  # its own message describes the rule, and it is not a claim about the tree
        for i, line in enumerate(lines):
            if line.lstrip().startswith("#") or not OPENER.search(line):
                continue
            text = statement(lines, i)
            if not ABSENT.search(text):
                continue
            if PLACE.search(text):
                continue
            offenders.append("%s:%d: %s" % (p.relative_to(ROOT), i + 1, " ".join(text.split())[:150]))
    sh = []
    for d in DIRS:
        if d.is_dir():
            sh.extend(sorted(d.glob("check_*.sh")))
            sh.extend(sorted(d.glob("*.sh")))
    print("check_absence_names: %d checker(s) read, %d unreadable, %d message(s) naming an absence without naming "
          "what was looked at" % (len(py_files), len(unreadable), len(offenders)))
    if unreadable:
        print("check_absence_names: unreadable: %s" % ", ".join(unreadable))
    print("check_absence_names: coverage - line-based and statement-shaped, so a message assembled from a variable at "
          "runtime is not seen; %d shell script(s) under the same directories are not covered at all"
          % len(set(sh)))
    for o in offenders:
        print("check_absence_names: %s" % o)
    if offenders:
        print("check_absence_names: a message that says a thing is absent must print the path or pattern it tested, "
              "or say that it could not name one")
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
