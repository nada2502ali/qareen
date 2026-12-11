#!/usr/bin/env python3
"""Every character the sheet specifies has a glyph in the font the page draws it with.

The sheet asks for a separator the pages draw as something else: U+203A (the angle quote) where the page
has '>', and U+00B7 (the middle dot) in copy like "TURN A DIGIT - PRESS TO SET". Nothing caught it until a
frame was compared to the sheet and a box appeared where a character should be, because the fonts are
subsets: LVGL's built-in Montserrat files carry ASCII 0x20-0x7E plus a fixed list of sixty-two symbols,
and the tree's own generated faces carry ASCII only. A subset that silently drops a character the design
uses is the same defect as a count over the wrong population - the instrument not carrying what it says.

Two sides, both read from the tree:
  docs/DESIGN/sheet/src/screens.ts   the strings the sheet specifies
  the font sources                   the cmaps they actually carry (range_start/range_length plus the
                                     sparse unicode lists), in components/lvgl/src/font and the tree's
                                     own generated faces under components/qareen/src/ui/fonts

A character counts as drawable when some font in the tree carries it. The failure names the codepoint, the
character, and a sheet string that uses it: a glyph check that says "2 missing" is a number, and one that
says "U+203A in QAREEN > RADIO > SUB-GHZ" is a fix.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
SHEET = ROOT / "docs/DESIGN/sheet/src/screens.ts"
FONT_DIRS = (ROOT / "components/lvgl/src/font", ROOT / "components/qareen/src/ui/fonts")


NOTE = re.compile(r"""note:\s*(['"])(?:\\.|(?!\1).)*\1""", re.S)


def sheet_strings():
    """Every string literal the sheet draws, with the line it is on.

    The sheet carries two kinds of string: the ones a page draws - name, crumb, title, scope, the rows, the
    lines, the footer - and the note that explains the screen to a reader. Only the first kind has to be
    drawable, and a check that demanded a glyph for an em dash inside a note would be switched off by the
    first person who found it noisy, and then it would stop catching the middle dot. So the notes are taken
    out of the text before the literals are read, by key rather than by length: a drawn label is never a
    paragraph, but deciding that by length is a guess, and deciding it by the field it sits in is a fact.
    """
    text = SHEET.read_text(encoding="utf-8", errors="replace")
    text = NOTE.sub(lambda m: m.group(0).split(":")[0] + ": ''", text)
    out = []
    for m in re.finditer(r"""(['"])((?:\\.|(?!\1).)*)\1""", text):
        s = m.group(2)
        if not s:
            continue
        out.append((s, text[: m.start()].count("\n") + 1))
    return out


def font_codepoints(path):
    """The codepoints a generated LVGL font carries: its contiguous ranges plus its sparse lists.

    The sparse lists hold offsets from their cmap's range_start, not absolute codepoints - LVGL's built-ins start
    theirs at 176 and write 0xef51 for a symbol at U+EF71. Reading them as absolute would report every symbol as
    missing, and a check that reports what it has failed to parse is the instrument lying about the tree.
    """
    text = path.read_text(encoding="utf-8", errors="replace")
    cps = set()
    for start, length in re.findall(r"range_start = (\d+), \.range_length = (\d+)", text):
        start, length = int(start), int(length)
        if length <= 512:
            cps |= set(range(start, start + length))
    for m in re.finditer(r"range_start = (\d+), \.range_length = \d+, \.glyph_id_start = \d+,\s*\n\s*"
                         r"\.unicode_list = unicode_list_(\d+)", text):
        start, idx = int(m.group(1)), m.group(2)
        blk = re.search(r"unicode_list_%s\[\] = \{(.*?)\};" % idx, text, re.S)
        if not blk:
            continue
        for off in re.findall(r"0x([0-9a-fA-F]+)", blk.group(1)):
            cps.add(start + int(off, 16))
    return cps


def main():
    if not SHEET.exists():
        print("check_sheet_glyphs: FAIL no sheet at %s" % SHEET.relative_to(ROOT))
        return 1
    fonts = sorted(p for d in FONT_DIRS if d.is_dir() for p in d.glob("lv_font_*.c"))
    if not fonts:
        print("check_sheet_glyphs: FAIL no font sources found - a check that reads nothing is not a pass")
        return 1
    available = set()
    for f in fonts:
        available |= font_codepoints(f)

    missing = {}
    for s, line in sheet_strings():
        for ch in s:
            cp = ord(ch)
            if cp < 0x20:
                continue
            if cp not in available:
                missing.setdefault(cp, (ch, s, line))
    if missing:
        for cp in sorted(missing):
            ch, s, line = missing[cp]
            print("check_sheet_glyphs: FAIL U+%04X %s is in the sheet and in no font the tree carries - "
                  "screens.ts:%d %r" % (cp, ch, line, s))
        print("check_sheet_glyphs: %d character(s) the sheet asks for that the fonts cannot draw, over %d "
              "font source(s)" % (len(missing), len(fonts)))
        return 1
    print("check_sheet_glyphs: every character the sheet specifies has a glyph, over %d font source(s)"
          % len(fonts))
    return 0


if __name__ == "__main__":
    sys.exit(main())
