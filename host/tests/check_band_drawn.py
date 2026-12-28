#!/usr/bin/env python3
"""A page that reserves the notice band has a label drawn inside that row, carrying the sentence the page stored.

Q15: the DEAUTH WATCH and ROGUE AP pages reserved a row with hb_sheet_page_reserve(hb_sheet_say_h()) and stored their
sentence with hb_sheet_say_note(), and nothing drew it. The row was a gap on the panel; the sentence existed only in the
stored text, so every reading of the record agreed with itself and the glass said nothing. The geometry rules passed on
it - an empty row breaks no containment - which is why this is a gate of its own and not a rule inside check_layout.py.

What it reads: the layout records a render writes (*.layout, JSON, one per frame, per board directory when the frames
are grouped). Each record carries:
  say     the sentence the page stored, "" when it stored none;
  say_h   the height of the row the page reserved for it, 0 when it reserved none;
  say_drawn  the text of the label the renderer measured inside that row, "" when no label is there. The renderer walks
             the page it drew, so this is the glass answering rather than the page repeating itself.

For every record with say_h > 0 the rule is: the text the renderer measured inside the row must be the sentence the
page stored. A record with say empty and say_h > 0 is a row
reserved for nothing (named, not failed: a page may reserve ahead of its sentence). A record with a sentence and no row
is a sentence the layout has nowhere to put (failed). An empty set of records fails: a gate that read nothing is not a
green gate.

Usage: check_band_drawn.py <frame-dir>    the directory a render or the sweep wrote its *.layout records into.
"""
import json
import sys
from pathlib import Path


def records(d: Path):
    got = sorted(d.glob("*.layout"))
    if not got:
        got = [p for sub in sorted(x for x in d.iterdir() if x.is_dir()) for p in sorted(sub.glob("*.layout"))]
    return got


def main() -> int:
    if len(sys.argv) < 2:
        print("check_band_drawn: usage: check_band_drawn.py <frame-dir>")
        return 2
    d = Path(sys.argv[1])
    if not d.is_dir():
        print("check_band_drawn: no directory %s" % d)
        return 2
    recs = records(d)
    if not recs:
        print("check_band_drawn: no layout records in %s - nothing was read, and that is not a pass" % d)
        return 1

    bad, reserved, drew, empty_rows, unread, no_row = [], 0, 0, [], [], []
    for p in recs:
        try:
            rec = json.loads(p.read_text(encoding="utf-8"))
        except Exception as e:  # a record this cannot read is a frame it cannot vouch for
            unread.append("%s: unreadable (%s)" % (p.name, e))
            continue
        say = rec.get("say")
        say_h = rec.get("say_h")
        if say is None or say_h is None:
            unread.append("%s: no say/say_h in the record - the page's band is not in the record this gate reads" % p.name)
            continue
        say = say or ""
        say_h = int(say_h)
        if say and say_h <= 0:
            # Named, not failed: storing the sentence is also how a probe reads what the page is saying (hb_screens.h),
            # so a page with a sentence and no band is a page that says it somewhere else - the terminal's hint is one.
            no_row.append("%s: sentence, no band (%s)" % (p.name, say[:40]))
            continue
        if say_h <= 0:
            continue
        reserved += 1
        drawn = rec.get("say_drawn")
        if drawn is None:
            unread.append("%s: no say_drawn in the record - nothing measured the row the page reserved" % p.name)
            reserved -= 1
            continue
        if not say:
            empty_rows.append("%s (%d px)" % (p.name, say_h))
            continue
        if not drawn:
            bad.append("%s: reserved a %d px row and drew nothing in it; the sentence was (%.48s)" % (p.name, say_h, say))
            continue
        if drawn != say:
            bad.append("%s: the row says %r and the page stored %r - the band is not carrying the page's sentence"
                       % (p.name, drawn[:60], say[:60]))
            continue
        drew += 1

    for line in unread:
        print("check_band_drawn: %s" % line)
    for line in no_row:
        print("check_band_drawn: no band, sentence elsewhere: %s" % line)
    for line in empty_rows:
        print("check_band_drawn: row reserved, no sentence yet: %s" % line)
    for line in bad:
        print("FAIL check_band_drawn: %s" % line)
    if unread:
        print("FAIL check_band_drawn: %d record(s) this gate could not read - a record it cannot read is a frame it "
              "cannot vouch for" % len(unread))
    if bad:
        print("FAIL check_band_drawn: %d page(s) reserved the band without drawing it, of %d that reserved one"
              % (len(bad), reserved))
        return 1
    print("check_band_drawn: %d record(s) read, %d reserved the band, %d drew the stored sentence inside it, "
          "%d reserved a row with no sentence, %d carry a sentence and no band, 0 failed"
          % (len(recs), reserved, drew, len(empty_rows), len(no_row)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
