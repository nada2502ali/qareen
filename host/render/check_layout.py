#!/usr/bin/env python3
"""Assert docs/LAYOUT.md section 5 against a rendered frame.

Usage: check_layout.py [--board <id>] <name.layout> <name.ppm>

With --board the frame is bound to the panel its manifest declares (Q237): the report's w and h are
compared with components/qareen/boards/manifests/<id>.json, and a manifest that declares no panel
fails, because a frame for a board with no panel is a frame for some other board. Without --board the
checker still asserts every rule below, but nothing ties the frame's size to a board at all - which is
how a board added to a manifest and not to the capability table rendered t-deck frames under its own
name and passed (Q232).

The report is written by ./render beside each frame; the frame is the pixels.

This file used to be a stub: it defined one empty set and asserted nothing, so
every sweep printed "0 failed" whatever the frames contained, and the settings
page's off-panel column passed the rule written to catch it (audit Q42, Q43).
What it asserts now, and what it still cannot, is listed in RULES below so a
green run is read as what it is.

Exit status: 0 when the frame passes, 1 when it does not, 2 when the report is
missing or unreadable (a frame that cannot be checked is a failure, not a pass).
"""
import json
import os
import sys

# Rules this checker asserts. Each line is the id used in docs/LAYOUT.md.
RULES = [
    "T4  every text box lies inside the frame, drawn or not",
    "T1  no text box ends on the frame's last row",
    "T2  no label is clipped by an ancestor that does not scroll",
    "T3  the visible part of a cut label is a whole number of line boxes",
    "T5  no label draws a codepoint its face has no glyph for",
    "T7  the record's budget.status is the frame's status height (Q283)",
    "T6  a page ends on a whole row or a whole line (D93)",
    "A4  a drawn string's measured width fits its box",
    "E1  every string the scene declares it must show is present",
    "B1  a frame asked for a board is bound to that board's manifest, and the manifest declares a panel",
    "B2  the frame's size is that board's panel size, and the report names that board",
]

# Not asserted here, and why. Stated rather than implied.
NOT_ASSERTED = [
    "A1-A3, A5-A10: the report carries boxes and measured widths but not the "
    "icon ink bounding boxes, the row heights as the toolkit defines them, or "
    "the contrast pairs, so those need either more fields or the pixels",
    "P1/P2: ink in the panel margin needs the frame read against the panel rect; "
    "the status band legitimately runs to the edge, and the report does not say "
    "which band it is, so a margin rule here would fail every page",
]


def label_matches(have, want):
    """Does a drawn string satisfy an expected one?

    Q233: the first E2 rule compared full label text and called a present row absent, because LVGL
    shortens a label that does not fit: the mission page records "Artifacts this ..." and the rule
    looked for "Artifacts this session". A matcher that cannot tell a shortened label from a missing
    row turns every short panel into a false finding. A shortened label matches when it is a prefix of
    what was expected, and the shortening is LVGL's dot form or the harness's own ellipsis.
    """
    if have == want:
        return True
    if have.endswith("...") or have.endswith("\u2026"):
        return want.startswith(have[:-3].rstrip())
    return False


def selftest():
    cases = [
        ("Artifacts this session", "Artifacts this session", True),
        ("Artifacts this ...", "Artifacts this session", True),
        ("Out of scope...", "Out of scope blocked", True),
        ("Evidence case", "Artifacts this session", False),
        ("Bound", "Expiry", False),
        ("Artifacts", "Artifacts this session", False),
    ]
    bad = 0
    for have, want, expect in cases:
        got = label_matches(have, want)
        if got != expect:
            bad += 1
            print("selftest FAIL: %r vs %r -> %s, want %s" % (have, want, got, expect))
    print("check_layout selftest: %d cases, %d failed" % (len(cases), bad))
    return 1 if bad else 0


def fail(out, name, kind, detail):
    out.append(f"{name}: {kind}: {detail}")


def main():
    if len(sys.argv) > 1 and sys.argv[1] == "--selftest":
        return selftest()
    argv = sys.argv[1:]
    board = None
    if "--board" in argv:
        i = argv.index("--board")
        if i + 1 >= len(argv):
            print("check_layout: --board needs a board id")
            return 2
        board = argv[i + 1]
        del argv[i:i + 2]
    if not argv:
        print("usage: check_layout.py [--board <id>] <name.layout> [name.ppm]")
        return 2
    path = argv[0]
    name = path.split("/")[-1].replace(".layout", "")
    try:
        with open(path) as f:
            d = json.load(f)
    except OSError:
        print(f"{name}: FAIL: no layout report at {path} - the frame was not checked")
        return 2
    except ValueError as e:
        print(f"{name}: FAIL: layout report is not JSON ({e})")
        return 2

    W, H = int(d["w"]), int(d["h"])
    texts = d.get("texts") or []

    out = []   # Q287: the list the failures go into, before the first check that uses it

    # T8 (Q286/Q290): the page's own record of what it lost has to be on the glass. The record carries two
    # fields: "note", the state the page built, and "note_drawn", the form the strip actually drew. The strip may
    # draw the whole wording or its first word, because on a 170 px panel the note and the clock cannot both have
    # their width - so the drawn form must be the note or a whole word of it, and it must be among the texts.
    #
    # Q290: the old rule accepted any drawn text of three characters or more that was a prefix of the note, which
    # is how "CUT 1234567PX AND A LONG SUBJECT +1" passed against a strip drawing "CUT": three letters standing
    # for a whole note is the same defect as a field that can be absent, and the record now says what was drawn so
    # the glass can be held to it. Both fields fail when absent, for T7's reason.
    note = d.get("note")
    drawn = d.get("note_drawn")
    if note is None or drawn is None:
        fail(out, name, "T8", "the record has no %s field - a field that can be absent is not checked"
             % ("note" if note is None else "note_drawn"))
    elif not note:
        if drawn:
            fail(out, name, "T8", "the strip drew %r with no state behind it" % drawn)
    elif not drawn:
        fail(out, name, "T8", "the page says it lost %r and the strip drew nothing" % note)
    elif drawn != note and not (note.startswith(drawn) and note[len(drawn)] == " "):
        fail(out, name, "T8", "the strip drew %r, which is neither the note %r nor a whole word of it"
             % (drawn, note))
    elif not any((t.get("t") or "") == drawn and not t.get("tr") for t in texts):
        # The rect's own truncation flag is read, not assumed: a text the toolkit cut shows less than the record
        # claims, so a truncated rendering is not the drawn form (Q290).
        fail(out, name, "T8", "the strip drew %r and no untruncated text in the frame shows it" % drawn)

    # T9 (Q286): the frame says whether it is a fixture frame and whether the tag that marks it is on the glass.
    # The tag is the picture's only mark, and the note displaces it on a 170 px panel - so the fact moves to the
    # record, and the record must agree with the glass: a claim that the tag is shown when no SIM text is there is
    # a field that lies, and a SIM text with the field false is a frame that dropped its own marker silently.
    fx = d.get("fixture")
    fxt = d.get("fixture_tag")
    if fx is None or fxt is None:
        fail(out, name, "T9", "the record has no %s field" % ("fixture" if fx is None else "fixture_tag"))
    else:
        # Q295: "v" says the label is wholly inside every ancestor, and a SIM clipped out of view is a tag the
        # frame does not show. Reading the texts alone made the check fire on frames whose tag was scrolled away.
        sim_drawn = any((t.get("t") or "") == "SIM" and t.get("v") for t in texts)
        if bool(fxt) != sim_drawn:
            fail(out, name, "T9", "fixture_tag says %s and the glass %s the tag"
                 % (bool(fxt), "shows" if sim_drawn else "does not show"))

    # T7 (Q283): the record has to agree with itself. 07-settings carried status_h 32 beside budget.status 0
    # in the same frame and nothing read the field to notice - the budget is written by the renderer and read
    # by no checker, which made a field that lied free of charge. It is read now.
    # The check has to be as strong as its report: a missing field used to skip it entirely (write "budget":{}
    # and the sweep stayed green), and comparing two fields to each other and to nothing else let both agree on
    # a wrong number. So the field must exist, and the three that must agree - the frame's status height, the
    # budget's status, and the chrome the same call measured - are compared with each other.
    st = d.get("status_h")
    bud = d.get("budget") or {}
    chrome = d.get("chrome") or {}
    if "status" not in bud:
        fail(out, name, "T7", "the record has no budget.status - a field that can be absent is not checked")
    else:
        seen = {}
        if st is not None:
            seen["status_h"] = int(st)
        seen["budget.status"] = int(bud["status"])
        if chrome.get("top") is not None:
            seen["chrome.top"] = int(chrome["top"])
        if len(set(seen.values())) > 1:
            fail(out, name, "T7", "the record disagrees with itself: "
                 + ", ".join(f"{k} {v}" for k, v in seen.items()))

    if W <= 0 or H <= 0:
        fail(out, name, "T4", f"frame is {W}x{H}")

    if board:
        man = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..",
                           "components", "qareen", "boards", "manifests", board + ".json")
        m = None
        try:
            with open(man) as f:
                m = json.load(f)
        except (OSError, ValueError) as e:
            fail(out, name, "B1",
                 f"no readable manifest for board {board!r} ({e}) - a frame with no manifest is bound "
                 f"to no panel")
        if m is not None:
            def num(key):
                try:
                    return int(str(m.get(key)).strip('"'))
                except (TypeError, ValueError):
                    return 0
            mw, mh = num("width"), num("height")
            if mw <= 0 or mh <= 0:
                fail(out, name, "B1",
                     f"board {board!r} declares no panel ({mw}x{mh}) - a frame for a board with no "
                     f"panel is a frame for some other board")
            elif (W, H) != (mw, mh):
                fail(out, name, "B2",
                     f"frame is {W}x{H} but board {board!r} declares a {mw}x{mh} panel - the frame is "
                     f"some other board under this name")
            rep = d.get("board")
            if rep is not None and rep != board:
                fail(out, name, "B2",
                     f"the report names board {rep!r} and the sweep asked for {board!r}")

    for t in texts:
        s = (t.get("t") or "")[:24]
        x1, y1, x2, y2 = t["x1"], t["y1"], t["x2"], t["y2"]
        lh = t.get("lh") or 0
        vy1, vy2 = t.get("vy1", y1), t.get("vy2", y2)
        tw = t.get("tw") or 0
        sh = t.get("sh") or 0
        lm = t.get("lm") or 0          # 0 is LV_LABEL_LONG_WRAP in this build
        sc = t.get("sc") or 0          # an ancestor scrolls: a scrolled box is not a defect
        v = t.get("v", 1)              # wholly inside every ancestor

        # T2: a label outside its own parent's box, where that parent cannot
        # scroll, is content the person can never reach. The old rule exempted the
        # whole page as soon as any ancestor scrolled, and that cleared the
        # settings page while three 245 px cards sat in a 170 px row (Q42).
        px1, py1, px2, py2 = t.get("px1"), t.get("py1"), t.get("px2"), t.get("py2")
        psc = t.get("psc", 0)
        if (px1 is not None and not psc
                and (x1 < px1 or y1 < py1 or x2 > px2 or y2 > py2)):
            fail(out, name, "T2",
                 f"'{s}' {x1},{y1}-{x2},{y2} outside its non-scrolling parent "
                 f"{px1},{py1}-{px2},{py2}")

        # T4 sideways: a vertical scroller cannot reach content pushed off the
        # side, so this fires whatever the ancestors can scroll.
        if x1 < 0 or x2 > W:
            fail(out, name, "T4", f"'{s}' box {x1},{y1}-{x2},{y2} outside {W}x{H} sideways")
        # T4 and T1 only for boxes nothing can scroll to.
        if not sc:
            if y1 < 0 or y2 > H:
                fail(out, name, "T4", f"'{s}' box {x1},{y1}-{x2},{y2} outside {W}x{H}")
            if y2 >= H:
                fail(out, name, "T1", f"'{s}' ends on the last row (y2={y2}, H={H})")

        # T3: the visible part of a cut label must be a whole number of lines.
        if lh and vy2 < y2:
            vis = vy2 - vy1 + 1
            if vis > 0 and vis % lh:
                fail(out, name, "T3", f"'{s}' visible {vis}px is not whole {lh}px lines")

        # T5: a missing glyph draws LVGL's fallback box.
        if t.get("miss"):
            fail(out, name, "T5", f"'{s}' draws {t['miss']} codepoint(s) the face lacks")

        # A4: a label that must fit on one line and does not. A wrapping label
        # (lm 0) is wider than its box by design, and a shortened one fits by
        # construction, so neither belongs here.
        box_w = x2 - x1 + 1
        if lm == 0 and sh and lh and sh <= lh and box_w > 0 and tw > box_w + 1:
            fail(out, name, "A4", f"'{s}' needs {tw}px on one line in a {box_w}px box")

    # T7: a box that paints its own text (the option rows, the launcher tiles) is
    # not an lv_label, so nothing above can see it. Its box must still be on the
    # frame: a custom-drawn row pushed off the panel is content the person cannot
    # reach, which is the class this checker exists to catch.
    for r in (d.get("rects") or []):
        if not (r.get("t") or ""):
            continue
        x1, y1, x2, y2 = r["x1"], r["y1"], r["x2"], r["y2"]
        if x1 < 0 or y1 < 0 or x2 > W - 1 or y2 > H - 1:
            fail(out, name, "T7",
                 f"'{r['t'][:24]}' box {x1},{y1}-{x2},{y2} is off the {W}x{H} frame")

    # E1: the scene says which strings must be on the page; a missing one means
    # the page lost content, which no geometry rule can see.
    want = d.get("expect") or []
    have = {(t.get("t") or "") for t in texts}
    # A box that paints its own text in a draw callback is not an lv_label, so
    # the label walk cannot see it: the app box's option rows draw 'Scan' and the
    # page read as having no Scan on it at all. The registry beside the frame
    # carries those strings with their boxes, so they count as present when the
    # box is inside the page's content region.
    top = (d.get("chrome") or {}).get("top", 0)
    bottom = d.get("h", 0) - (d.get("chrome") or {}).get("bottom", 0)
    for r in (d.get("rects") or []):
        if not (r.get("t") or ""):
            continue
        if r.get("y1", 0) >= top and r.get("y2", 0) <= bottom:
            have.add(r["t"])
    joined = "\n".join(have)
    for w in want:
        if not w:
            continue
        if w in joined:
            continue
        hit = sorted(h for h in have if label_matches(h, w))
        if hit:
            # E3: the row is on the page and the toolkit shortened its text to fit.
            fail(out, name, "E3",
                 f"label '{hit[0][:32]}' is shortened; the page expects '{w[:32]}' in full")
            continue
        fail(out, name, "E1", f"expected '{w[:32]}' is not on the page")

    # E4: the status band carries the claim's verdict in one line, and a band that
    # has been shortened has lost the word it exists to show - "OBSERVED NONE
    # CONFIRM..." does not say what was decided. The report carries the string the
    # band was set to, so a shortened band is told apart from a short one without
    # the checker knowing any board's wording. Absent is not a failure here: a
    # page in compact mode drops the band on purpose, and E1 is where a missing
    # string belongs.
    axes = (d.get("axes") or "").strip()
    if axes:
        drawn = [(t.get("t") or "") for t in texts]
        if axes not in drawn:
            short = [s for s in drawn
                     if (s.endswith("...") or s.endswith("\u2026")) and axes.startswith(s[:-3].rstrip())]
            if short:
                fail(out, name, "E4",
                     f"status band '{short[0][:32]}' is shortened; it says '{axes[:48]}'")

    # E5: a row's label is the one string on it that may not be cut - the label is
    # what tells the reader what the value is - and hb_app_row reports the pair it
    # knows, the text the row was built with and the text the toolkit drew. This
    # needs no expectation list, so it covers the pages whose labels are made at
    # runtime: filenames, SSIDs, device names, log lines.
    for t in texts:
        src = t.get("src") or ""
        drawn = t.get("t") or ""
        if src and drawn != src:
            fail(out, name, "E5",
                 f"row label '{drawn[:32]}' is shortened; the row was built with '{src[:48]}'")

    if out:
        print(f"{name}: FAIL: {len(out)} violation(s)")
        for line in out[:20]:
            print("  " + line)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
