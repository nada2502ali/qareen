#!/usr/bin/env python3
"""UI-COPY-01: no RECORDED user-facing text matches one of the shapes below.

Its honest claim is narrow and it is the shapes, not the intent: a source identifier that is not one of these shapes is
not caught, and three times in one day a frame held a shape nobody had thought of (a constant-case name, a capability
row id, a register id in a title). Read the frames when the number matters. No user-facing text carries a source identifier or a placeholder.

WHAT THIS CHECKS, AND WHAT IT CANNOT. It reads the frame records the renderer writes, and a frame record holds what the
renderer recorded. That is not the same as everything on the glass: earlier tonight a drawn note was missing from the
layout, and a frame drew a different page than its name said. So the honest claim is "no RECORDED user-facing text carries
a source identifier or a placeholder", and the record is asked to show that the note it drew is in the text list, so a
record that sees fewer strings than it drew fails here instead of passing quietly.

WHAT IS NOT IN THE BLOCKLIST. Words a person reads on a device: Wi-Fi, FAT, SD, BLE, GPS, SSID, AP, MAC, and the palette
names. A checker that flags those gets suppressed by whoever is editing, and a suppressed checker is worse than none. The
blocklist is source identifiers (hb_ prefixed names, call shapes, file names with extensions outside a file list, Q numbers) and placeholder
forms (NONE where a value belongs, UNPROV, TODO, FIXME, XXX, a bare %s, angle-bracket stand-ins).

The debt file host/tests/ui-copy-debt.txt lists what is there today, one line per (frame, text), each with the item it
belongs to. The file only shrinks: a line that no longer matches is a failure, and so is a text that is not on it.
"""
import glob
import json
import os
import re
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
DEBT = os.path.join(HERE, "ui-copy-debt.txt")
# A control renders into a directory of its own and points the checker at it. Hard-coded, the green side and the red
# side read the same shared directory - whatever the last render of any tree left there - which is the shape the
# frames mechanism exists to remove.
# Q828: no default. A check that reads frames must be told which run's frames it is reading, because the fallback
# "/tmp/hb-render" is a directory somebody else's render wrote and a green from it is a green for another run.
OUT_DIR = os.environ.get("HB_OUT_DIR", "")
RECORDS = os.path.join(OUT_DIR, "*.layout")
# A control renders each board into its own subdirectory, so one board's frames cannot overwrite another's; the sweep
# writes them flat. Both shapes are read, because a checker that only understood one would report the other's frames as
# missing.
RECORDS_BOARD = os.path.join(OUT_DIR, "*", "*.layout")

# Source identifiers and placeholder forms. Deliberately no product words.
PATTERNS = [
    (re.compile(r"\bhb_[a-z0-9_]+\b"), "a source identifier"),
    # the constant-case identifier: two or more all-capitals words joined by underscores. Product words a person
    # reads are single tokens with no underscore - FAT, SD, BLE, GPS, AP, SSID, MAC - so this cannot catch one.
    (re.compile(r"\b[A-Z][A-Z0-9]*(?:_[A-Z0-9]+)+\b"), "a source identifier"),
    (re.compile(r"\b[a-z][a-z0-9_]*\(\)"), "a call shape"),
    # A file name with a code extension, and a lower-case identifier with an underscore: the two shapes a source
    # path and a symbol take when neither carries the hb_ prefix. The extension list is closed on purpose - an open
    # one would flag "e.g." and a page is allowed to write that; .txt and .bin are left out because the Files
    # page lists the files on the card and a listing of data files is content, not a source path.
    (re.compile(r"\b[a-z][a-z0-9_]*\.(?:c|h|md|json|tsv|py|js|mts)\b"), "a source path"),  # SOURCE_PATH below
    (re.compile(r"\b[a-z][a-z0-9]*_[a-z0-9_]+\b"), "a symbol name"),
    (re.compile(r"\bQ\d{2,}\b"), "a register number"),
    # a capability row id (C17, C31): the register's own number, and the glass is not the register.
    (re.compile(r"\bC\d{2,3}\b"), "a register number"),
    (re.compile(r"\bOBS NONE\b|\bCF NONE\b|\bNONE\b(?!\s+/)"), "a placeholder where a value belongs"),
    (re.compile(r"\bUNPROV\b"), "a truncated word"),
    (re.compile(r"\bTODO\b|\bFIXME\b|\bXXX\b"), "a work marker"),
    (re.compile(r"%[sd]", ), "a format specifier"),
    (re.compile(r"<[a-z_ ]+>"), "an angle-bracket stand-in"),
]
# A file name with a source extension is a leak on a screen that is not a file list: a settings row reading
# screen_settings.c is the build showing through the glass. On the files app it is the content - a file manager that
# cannot print a file's name is broken - so the exemption is the screen, not the shape, and it is one screen (Q702).
# The rule stays live everywhere else, and the control plants screen_settings.c in a settings row, a name with no hb_
# prefix and no call shape, so nothing but this rule can be what fails it.
FILE_NAME = (re.compile(r"\b[\w-]+\.(?:c|h|py|md|json|txt|sh)\b"), "a file name")
# Q702 named one scene, and the scene it named was retired with the sheet: the Files pages are 22-files,
# 23-files-few, 24-files-nest, 25-files-utf8 and 26-files-nostorage, so the exemption stopped applying to the only
# pages it was written for and the gate read 113 file names as source paths on 445 frames at 1fa7fc8b. The list is
# the sheet's own scene names, written out rather than matched by substring: "files" in a name is not the claim, the
# page being a file list is, and a new page is a decision somebody makes here.
FILE_LIST_SCENES = ("app-files", "22-files", "23-files-few", "24-files-nest", "25-files-utf8", "26-files-nostorage",
                     "29-files-refresh")
# The same exemption, applied to the second pattern that describes the same thing. The files page drew
# "scope-token.json" - a file the card holds - and the source-path rule called it a source path, so the gate was red on
# a page whose whole job is to print file names (CI at a6f5f958, app-files on t-deck and cardputer). A name with a code
# extension on a file list is content; the hb_ prefix, the symbol shape, the register numbers and the rest stay live on
# that page, and every pattern stays live on every other page.
SOURCE_PATH_LABEL = "a source path"

# The harness captions itself, and a frame is allowed to say so.
ALLOW = {"SIM"}


def violations(records):
    out = []
    for path in sorted(records):
        with open(path) as f:
            d = json.load(f)
        board = d.get("board", "?")
        scene = os.path.basename(path)[:-len(".layout")]
        texts = [t.get("t", "") for t in d.get("texts", [])]
        # A word drawn in a badge or a cell is recorded as a rect, not as a text: the launcher's tile badges carry
        # "UNPROV" and never appeared in the text list, so this gate read zero while a truncated word was on the
        # launcher on every board. Every drawn string counts, wherever the record files it.
        # The record must not have drawn a note it does not list.
        if d.get("note") and not d.get("note_drawn"):
            out.append((scene, board, "<note drawn but not recorded>", "a drawn note missing from the record"))
        for r in d.get("rects", []) or []:
            rt = r.get("t") if isinstance(r, dict) else None
            if rt and rt not in texts:
                texts.append(rt)
        for t in texts:
            if not t or t in ALLOW:
                continue
            # A word twice in a row. The shape that got through: a cell whose template ended in PAGE was handed a
            # string that already ended in PAGE, and the frame read "TURN PAGE PAGE" while every literal still fitted
            # its surface - which is the limit of a fit check and the reason this one is about the words (Q827).
            words = t.split()
            for a, b in zip(words, words[1:]):
                if a.strip(".,:;!?").lower() == b.strip(".,:;!?").lower():
                    out.append((scene, board, t, "the same word twice in a row"))
                    break
            else:
                rules = [pr for pr in PATTERNS
                         if not (scene in FILE_LIST_SCENES and pr[1] == SOURCE_PATH_LABEL)]
                if scene not in FILE_LIST_SCENES:
                    rules = rules + [FILE_NAME]
                for rx, why in rules:
                    if rx.search(t):
                        out.append((scene, board, t, why))
                        break
    return out


def main():
    if not OUT_DIR:
        print("check_ui_copy: HB_OUT_DIR is not set - this check reads the frames one run wrote, and a default directory "
              "is another run's frames (Q828)")
        return 1
    write = "--write" in sys.argv
    # One population, named. Globbing both shapes at once read the per-board set AND whatever flat render a previous
    # run had left in the shared directory: 275 records over five boards plus 48 stale ones read as 323, a count no
    # sweep wrote and no board can be asked about. The set is the flat directory when it holds frames of its own (a
    # hand render, a gate line), and the per-board directories when it does not (the sweep).
    flat = glob.glob(RECORDS)
    per_board = glob.glob(RECORDS_BOARD)
    # The per-board set wins when it exists: that is what a sweep writes, and it is the set a board can be asked
    # about. A flat render beside it is a hand render or a gate line of its own, not the sweep's population.
    if per_board:
        records, shape = per_board, "one directory per board"
    else:
        records, shape = flat, "flat directory"
    if not records:
        print("NOT RUN: check_ui_copy: no frame records under %s - the sweep that writes them did not run for this "
              "tree" % RECORDS)
        return 2
    # Item 46: the directory says which tree it is evidence about and when it was written, or it is not read.
    import framedir
    framedir.describe_set(OUT_DIR)
    # Q828: a frame is evidence for the tree it was drawn from and no other. This gate read 310 records from the shared
    # directory, five of them drawn before a copy fix in the same working session, and reported the tree as carrying
    # what an earlier render had left. Records from another commit are dropped by name and counted out loud, and a run
    # that has none of its own says so instead of measuring someone else's frames.
    head = subprocess.run(["git", "-C", str(HERE), "rev-parse", "--short", "HEAD"],
                          capture_output=True, text=True).stdout.strip()
    mine, other = [], {}
    for path in records:
        try:
            c = json.load(open(path)).get("commit") or "unknown"
        except (OSError, ValueError):
            c = "unreadable"
        if head and c.startswith(head):
            mine.append(path)
        else:
            other[c] = other.get(c, 0) + 1
    if other:
        print("check_ui_copy: %d record(s) dropped - drawn from a commit this tree is not (%s)"
              % (sum(other.values()), ", ".join("%s x%d" % (k, v) for k, v in sorted(other.items()))))
    if not mine:
        print("check_ui_copy: no frame record was drawn from %s - render this tree before asking it about its copy"
              % (head or "this tree"))
        return 1
    records = mine
    found = violations(records)
    key = lambda v: "%s@%s | %s" % (v[0], v[1], v[2])
    have = {key(v): v for v in found}
    if write:
        with open(DEBT, "w") as f:
            f.write("# UI-COPY-01: user-facing text that carries a source identifier or a placeholder, one line per\n")
            f.write("# (frame, text). The file only shrinks: a line that no longer matches is a failure.\n")
            for k in sorted(have):
                f.write("%s | %s\n" % (k, have[k][3]))
        print("check_ui_copy: wrote %d line(s) to the debt file" % len(have))
        return 0
    debt = set()
    if os.path.exists(DEBT):
        for line in open(DEBT):
            line = line.strip()
            if not line or line.startswith("#"):
                continue
            debt.add(line.rsplit(" | ", 1)[0])   # the text itself may contain " | "
    bad = 0
    for k in sorted(have):
        if k not in debt:
            bad += 1
            print("check_ui_copy: FAIL %s - %s" % (k, have[k][3]))
    for k in sorted(debt - set(have)):
        bad += 1
        print("check_ui_copy: FAIL %s is in the debt file and no longer present - remove the line, the file only shrinks" % k)
    print("check_ui_copy: %d frame(s) read (%s), %d text(s) carrying a source identifier or a placeholder "
          "(%d in the debt file)" % (len(records), shape, len(have), len(debt)))
    return 1 if bad else 0


sys.exit(main())
