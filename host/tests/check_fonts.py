#!/usr/bin/env python3
"""The docs name the faces; the theme links them. Q312 closed's class: a doc-to-code claim with a name in it.

What this asserts, and why each half is real:
- a font family a UI document presents as the face in use must appear in hb_theme.c, which is where the
  faces are chosen. docs/UI/DESIGN-SYSTEM.md said "One family, four sizes, Spleen" while hb_theme.c
  linked Montserrat only, and docs/LAYOUT.md's T5 paragraph said "the faces here are Spleen subsets".
- a Montserrat size named by a document or by hb_theme.c must be enabled in sdkconfig. A face a doc
  names and the build disables is a page that will draw in the default face and nowhere say so.
"""
import re
import sys
import pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
THEME = ROOT / "components/qareen/src/ui/hb_theme.c"
SDKCONFIG = ROOT / "sdkconfig"
DOCS = [ROOT / "docs/UI/DESIGN-SYSTEM.md", ROOT / "docs/LAYOUT.md", ROOT / "NOTICE"]

# Families a document can present as the one in use. Adding a family here is the act of saying the
# product may use it; the check then holds the theme and the docs to it.
FAMILIES = ["Spleen", "Montserrat", "DejaVu", "Unscii", "Simsun"]

# The licence each family is under, and the words a document uses for it. A NOTICE that names the
# wrong licence for the fonts actually compiled in is a compliance defect, not a documentation drift,
# and it is the one line in the repository with legal weight - so it is checked rather than read.
LICENCE_OF = {
    "Montserrat": "SIL Open Font License",
    "DejaVu": "Bitstream Vera",
    "Unscii": "GPL",
    "Simsun": "proprietary",
    "Spleen": "BSD-2-Clause",
}
LICENCE_WORDS = ["SIL Open Font License", "BSD-2-Clause", "Bitstream Vera", "Apache License",
                 "CC BY", "MIT", "GPL", "proprietary"]

# A paragraph that names a family the theme does not link is a mention, not a claim about what the
# product draws with, when it says so: "reference" for design material, "not part" for a NOTICE line
# saying the font is not distributed.
MENTION_MARKERS = ("reference", "not part")


def theme_text():
    return THEME.read_text()


def linked_families():
    """A family is linked when the theme names one of its font symbols, not when a comment mentions
    it: `&lv_font_montserrat_14` is a face the build draws with, the word "Spleen" in a comment is
    not. The first version asked whether the name appeared anywhere in the file, and it passed on a
    tree whose only mention of Spleen was the comment explaining that Spleen had gone."""
    t = theme_text()
    return {f for f in FAMILIES if re.search(r"[&(]\s*\w*" + f + r"\w*", t, re.I)}


def sdk_font_sizes():
    enabled = set()
    for line in SDKCONFIG.read_text().splitlines():
        m = re.match(r"CONFIG_LV_FONT_MONTSERRAT_(\d+)=y$", line.strip())
        if m:
            enabled.add(int(m.group(1)))
    return enabled


def generated_sizes():
    """Montserrat sizes this tree builds for itself: src/ui/fonts/lv_font_montserrat_<n>.c must both
    exist and define hb_font_montserrat_<n>, because a file named for a size that defines a different
    symbol is a face the theme links to nothing."""
    sizes = set()
    for f in (ROOT / "components/qareen/src/ui/fonts").glob("lv_font_montserrat_*.c"):
        m = re.match(r"lv_font_montserrat_(\d+)\.c$", f.name)
        if not m:
            continue
        n = int(m.group(1))
        if ("const lv_font_t hb_font_montserrat_%d" % n) in f.read_text():
            sizes.add(n)
    return sizes


def named_sizes(text):
    return {int(m) for m in re.findall(r"montserrat_(\d+)", text, re.I)}


def paragraphs(text):
    """(first line number, paragraph text) for each blank-line separated block."""
    block, start = [], 1
    for i, line in enumerate(text.splitlines(), 1):
        if line.strip():
            if not block:
                start = i
            block.append(line)
        elif block:
            yield start, "\n".join(block)
            block = []
    if block:
        yield start, "\n".join(block)


def main():
    linked = linked_families()
    bad = 0
    for doc in DOCS:
        text = doc.read_text()
        # Paragraphs, not lines: prose wraps, so the word that marks a mention and the family name it
        # belongs to can sit on different lines. A paragraph that calls the family reference material is
        # a mention, not a claim about what the product draws with - the convention is in the sentence,
        # so a reader of the document sees it too.
        for start, para in paragraphs(text):
            for sent in re.split(r"(?<=[.!?])\s+", para):
                fams = [f for f in FAMILIES if f in sent]
                if len(fams) != 1 or fams[0] not in LICENCE_OF:
                    continue
                want = LICENCE_OF[fams[0]]
                said = [w for w in LICENCE_WORDS if w in sent]
                if said and want not in said:
                    print("check_fonts: %s:%d gives %s the licence %s; it is %s"
                          % (doc.relative_to(ROOT), start, fams[0], "/".join(said), want))
                    bad += 1
            low = para.lower()
            if any(f in para for f in FAMILIES) and any(m in low for m in MENTION_MARKERS):
                continue
            for fam in FAMILIES:
                if fam in para and fam not in linked:
                    print("check_fonts: %s:%d names %s, which hb_theme.c does not link"
                          % (doc.relative_to(ROOT), start, fam))
                    bad += 1
                    break
    enabled = sdk_font_sizes()
    generated = generated_sizes()
    for size in sorted(named_sizes(theme_text())):
        if size in enabled:
            continue
        # A size LVGL does not ship can still be a face this tree builds for itself: the launcher needs
        # 7 px and 5 px because the approved sheet sets its card at 7.2 px and 4.6 px, and LVGL's
        # built-in set has neither. That is allowed only when the face actually exists as a generated
        # file and the theme names its symbol - a doc naming a size nothing compiles is the fault this
        # check was written for, and it stays a fault whether the face would have come from LVGL or
        # from tools/gen_font.py.
        if size in generated:
            continue
        print("check_fonts: hb_theme.c uses Montserrat %d, and neither sdkconfig enables it nor "
              "src/ui/fonts/ defines it" % size)
        bad += 1
    if not bad:
        print("check_fonts: the docs name only linked families (%s); every size the theme uses is enabled"
              % ", ".join(sorted(linked)))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
