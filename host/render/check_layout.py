#!/usr/bin/env python3
"""Assert docs/LAYOUT.md section 5 against a rendered frame.

Usage: check_layout.py [--board <id>] <name.layout> <name.ppm>

With --board the frame is bound to the panel its manifest declares (Q237 closed): the report's w and h are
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
from pathlib import Path

# Rules this checker asserts. Each line is the id used in docs/LAYOUT.md.
RULES = [
    "T4  every text box lies inside the frame, drawn or not",
    "T1  no text box ends on the frame's last row",
    "T2  no label is clipped by an ancestor that does not scroll",
    "T3  the visible part of a cut label is a whole number of line boxes",
    "T5  no label draws a codepoint its face has no glyph for",
    "T7  the record's budget.status is the frame's status height (Q283), and a painted row's box is on the frame",
    "T8  the page's own record of what it lost is on the glass (Q286 closed/Q290)",
    "T9  the record's fixture tag agrees with the glass (Q286 closed/Q295)",
    "T10 the fail frame's copy agrees with what the device does after it (Q451 closed)",
    "T11 no two drawn text boxes on one frame share pixels (Q457)",
    "T12 a frame whose storage is absent draws no FAT tag (Q455)",
    "T13 a cut label says how the page reaches the rest of it, and the baseline only shrinks (the cut-label row)",
    "C1  every object with a box lies inside its parent's box (Q851)",
    "C2  no two drawn objects that are not ancestor and child share pixels (Q851)",
    "C3  a declared role is a known role, used under the parent kind it names (Q851)",
    "A4  a drawn string's measured width fits its box",
    "E1  every string the scene declares it must show is present",
    "E3  a row the page expects in full was shortened by the toolkit (Q233)",
    "E4  the status band carries the whole verdict, not a shortened one",
    "E5  a row's label is the string on it that may not be cut",
    "E6  a string the frame's own state says it does not draw is not on the page (Q780)",
    "B1  a frame asked for a board is bound to that board's manifest, and the manifest declares a panel",
    "B2  the frame's size is that board's panel size, and the report names that board",
]

# T13 (the cut-label row): the baseline of cut labels that have no reach. Generated from the sweep at the commit that
# landed the rule and checked in; it can only shrink. A new overflowing page is red the day it is written,
# and an entry whose page has learned to reach its content must be deleted rather than left to rot.
BASELINE = Path(__file__).resolve().parent / "layout-baseline.txt"

# C1 (Q851): the containment rule's exceptions. One line each, "parent kind | child kind | why", and the why has
# to be a reason a person can read. A line is an OWNERSHIP fact - "a focus ring is drawn inside the row it marks" -
# and never a frame name: an exception keyed on a frame would excuse the same defect everywhere else it appears,
# which is how an exception list stops being a list of intended overlaps and becomes a list of places not to look.
# The cap is the owner's: past thirty entries the file is not describing ownership any more, it is describing a
# layout that overflows, and that is a finding rather than a convention.
EXCEPTIONS = Path(__file__).resolve().parent / "layout-exceptions.txt"
EXCEPTION_CAP = 30

# The three numbers every run reports, per frame: what the rule looked at, what it found, and how many findings an
# ownership fact already accounted for. A rule that reports a violation count with no denominator is the number-
# with-no-source this project keeps finding, so the object count travels with it.
STATS = {"objects": 0, "violations": 0, "exceptions": 0, "roles": {}}

# D147: the role vocabulary. A role says what an object IS - "strip-cell" is a cell of the status strip - and each one
# names the parent kind it is legal under, so a role cannot be attached to anything anywhere: an object wearing a role
# outside its parent is a finding of its own (C3). That is what keeps a role from becoming the escape hatch the class
# exception was. The exception file may key a line on a role with "@", as in "obj | @strip-cell | why", which reads as
# "an object with this role, under this kind of parent, is where it belongs".
ROLES = {
    "strip-cell": "obj",     # a cell of the status strip, drawn over the strip in one band
    # D150: the object that takes a page's input and paints nothing. It is legal only under a lock-card, and it
    # excuses a pair only when the record proves it paints nothing (paints_nothing below), so the role names a job
    # rather than opening a hole: an object that wears it and paints is a finding, and its pairs count again.
    "hit-area": "obj",
    "lock-card": "obj",      # the lock page's card: the box a hit-area may be declared inside
}


def paints_nothing(t):
    """The record's own conjunction, read so that anything missing counts as painting.

    Five facts, each a way an object can put ink on the glass, and the verdict the dumper wrote beside them. A
    record with no "pt" (a label, which draws its text) is not proved to paint nothing, so it is not skipped.

    One arm is read here and never exercised in this tree: shadow width. No object in the tree sets a shadow, so every
    record carries sw 0 and the arm has never been seen to fail; it stays because an object with a shadow paints, and
    a reader should not read its presence as proof that it was tested."""
    pt = t.get("pt")
    if not isinstance(pt, dict):
        return False
    return (pt.get("draw") == 0 and pt.get("opa") == 0 and pt.get("bw") == 0 and
            pt.get("sw") == 0 and pt.get("ow") == 0 and pt.get("paints") == 0)


def hit_area_under_lock_card(me, other, texts, parent_of):
    """True when `me` is a hit-area that paints nothing and its parent carries lock-card.

    The role is a claim about one object, so all three facts have to hold on the object itself: the role, the proof
    it paints nothing, and the card it belongs to. Any other object, under any other parent, is not excused."""
    t = texts[me]
    if (t.get("role") or "") != "hit-area":
        return False
    if not paints_nothing(t):
        return False
    p = parent_of.get(me, -1)
    if p < 0:
        return False
    return (texts[p].get("role") or "") == "lock-card"


def load_exceptions():
    """{(parent kind, child kind): reason}, refusing a line that is not an ownership fact."""
    out = {}
    try:
        lines = EXCEPTIONS.read_text(encoding="utf-8").splitlines()
    except OSError:
        return out
    for n, line in enumerate(lines, 1):
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        parts = [x.strip() for x in line.split("|")]
        if len(parts) != 3 or not all(parts) or len(parts[2]) < 12:
            raise SystemExit("check_layout: %s line %d is not 'parent kind | child kind | why': %r"
                             % (EXCEPTIONS.name, n, line))
        out[(parts[0], parts[1])] = parts[2]
    if len(out) > EXCEPTION_CAP:
        raise SystemExit("check_layout: %s has %d entries, past the cap of %d - the list is describing an overflow, "
                         "not an ownership fact" % (EXCEPTIONS.name, len(out), EXCEPTION_CAP))
    return out


def baseline_key(d, name, t):
    return "%s|%s|%s" % (d.get("board") or "", d.get("page") or name, (t.get("t") or "").strip()[:60])


def load_baseline():
    try:
        return {l.strip() for l in BASELINE.read_text(encoding="utf-8").splitlines()
                if l.strip() and not l.startswith("#")}
    except OSError:
        return set()


def write_baseline_keys(d, name, out_path):
    """The generator's half: every cut label in this frame, one key per line, appended."""
    with open(out_path, "a", encoding="utf-8") as f:
        for t in (d.get("texts") or []):
            if not t.get("v") and (t.get("t") or "").strip() and t.get("reach") == "none":
                f.write(baseline_key(d, name, t) + "\n")


# Q305: the ids the code is allowed to emit, derived from RULES rather than typed again. This list used to be
# prose only: it declared eleven rules and the code emitted fifteen, so five ids were in no table at all - two of
# them written this week - and T6 sat in the table emitted by nothing. A rule that is not declared cannot be
# cited, and a declared rule that is not emitted is a promise the checker does not keep.
DECLARED = {line.split()[0] for line in RULES}

# T11 (Q457): the overlaps the design intends, each with a reason a person can read, keyed by
# (scene, text, text) with the scene matched as a prefix. Empty on the day the rule landed: the four
# pairs it found on 07-settings are a defect, not a convention. An entry whose reason is blank fails
# the selftest, because an exception nobody can read is silence with a comment over it.
INTENDED_OVERLAP = {
    # ("00-intro", "mark", "mark shadow"): "the ink twin is drawn behind the mark on purpose",
}

# Not asserted here, and why. Stated rather than implied.
NOT_ASSERTED = [
    "T6 (D93): a page ends on a whole row or a whole line. It was declared here and emitted by nothing - the"
    " rule needs the row heights the toolkit laid out, and the record carries boxes, not rows. Moved out of the"
    " table rather than left in it looking enforced.",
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


# The negatives whose planted defect is a true finding under a second rule as well, and which rule. Kept to the
# rules that are deliberately about the same shape at two scopes: T2 (a label outside a parent that cannot scroll)
# and T13 (a cut label nothing reaches) both plant a box outside its parent, which is what C1 is about.
ALLOWED_EXTRA = {"T2": {"C1"}, "T13": {"C1"}, "T11": {"C2"}}


def selftest():
    """The checker's own cases: the matcher, the table against the code, and one planted frame per rule.

    Q305: the table and the code were two lists kept by hand, and they disagreed - five emitted ids were in no
    table, T6 was in the table and emitted by nothing. Both directions are asserted here now: the ids the code
    emits are read out of this file's own source and compared with DECLARED, which is derived from RULES.

    The negatives are the half that keeps the rules alive: a layout with one planted defect, per id, which must
    fire that id and no other. A rule whose negative stops firing has stopped asserting, and a negative that
    fires everything proves nothing about the rule it was written for. The base record below is the control: it
    must produce no failures at all, or every negative is measured against a frame that was already broken.
    """
    bad = 0

    def case(ok, msg):
        nonlocal bad
        if not ok:
            bad += 1
            print("selftest FAIL: " + msg)

    # ---- the matcher (Q233)
    cases = [
        ("Artifacts this session", "Artifacts this session", True),
        ("Artifacts this ...", "Artifacts this session", True),
        ("Out of scope...", "Out of scope blocked", True),
        ("Evidence case", "Artifacts this session", False),
        ("Bound", "Expiry", False),
        ("Artifacts", "Artifacts this session", False),
    ]
    for have, want, expect in cases:
        got = label_matches(have, want)
        case(got == expect, "%r vs %r -> %s, want %s" % (have, want, got, expect))

    # ---- the table against the code
    import re
    src = open(os.path.abspath(__file__)).read()
    emitted = set(re.findall(r'fail\(out, name, "([A-Z][0-9]+)"', src))
    case(emitted == DECLARED,
         "the table and the code disagree: declared and never emitted %s, emitted and never declared %s"
         % (sorted(DECLARED - emitted), sorted(emitted - DECLARED)))

    # ---- one planted frame per rule
    def base():
        return {
            "board": "t-deck", "w": 320, "h": 240, "page": "selftest", "note": "", "note_drawn": "",
            "fixture": False, "fixture_tag": False, "scroll": 0, "status_h": 32, "storage": "mounted",
            "chrome": {"top": 32, "bottom": 0}, "n": 0, "rects": [], "budget": {"status": 32},
            "texts": [{"t": "OK", "tr": 0, "x1": 10, "y1": 40, "x2": 60, "y2": 55, "tw": 40, "lm": 1,
                       "sh": 16, "lh": 16, "v": 1, "sc": 1, "miss": 0, "px1": 0, "py1": 32, "px2": 319,
                       "py2": 200, "psc": 0, "vy1": 40, "vy2": 55}],
            "axes": "", "expect": [],
        }

    def one(text, **kw):
        d = base()
        d["texts"] = [dict(d["texts"][0], **kw)] if text is None else [dict(d["texts"][0], **text)]
        return d

    neg = {}

    d = base(); d["texts"][0]["y2"] = 240; d["texts"][0]["vy2"] = 240
    d["texts"][0]["sc"] = 0; d["texts"][0]["py2"] = 240
    neg["T1"] = d
    d = one(None, px1=0, py1=32, px2=100, py2=100, psc=0); d["texts"][0]["x2"] = 200
    neg["T2"] = d
    d = one(None, y1=40, y2=60, vy1=40, vy2=50, lh=16)
    neg["T3"] = d
    d = one(None, x1=10, x2=340, px2=340)
    neg["T4"] = d
    d = one(None, miss=2)
    neg["T5"] = d
    d = base(); d["budget"]["status"] = 0
    neg["T7"] = d
    d = base(); d["note"] = "CUT 12PX"
    neg["T8"] = d
    d = base(); d["fixture"] = True; d["fixture_tag"] = True
    neg["T9"] = d
    # Q451 closed: a fail frame whose copy promises a device that goes on, against a record that says it stops.
    d = base(); d["continues"] = False
    d["texts"].append({"t": "FAIL", "v": 1, "x1": 0, "y1": 0, "x2": 10, "y2": 10, "lh": 15, "vy1": 0, "vy2": 10,
                       "px1": 0, "py1": 0, "px2": 319, "py2": 239, "psc": 0, "pd": 0})
    d["texts"].append({"t": "launcher opens next", "v": 1, "x1": 0, "y1": 20, "x2": 10, "y2": 30, "lh": 15,
                       "vy1": 20, "vy2": 30, "px1": 0, "py1": 0, "px2": 319, "py2": 239, "psc": 0, "pd": 0})
    neg["T10"] = d
    # Q457: a frame that passes every other rule with one string drawn over another.
    d = base()
    d["texts"].append({"t": "ON", "tr": 0, "x1": 40, "y1": 44, "x2": 60, "y2": 54, "tw": 20, "lm": 1,
                       "sh": 16, "lh": 16, "v": 1, "sc": 1, "miss": 0, "px1": 0, "py1": 32, "px2": 319,
                       "py2": 200, "psc": 0, "vy1": 44, "vy2": 54})
    neg["T11"] = d
    # Q455: a frame that says its storage never mounted and draws the strip's FAT tag anyway.
    d = base(); d["storage"] = "absent"
    d["texts"].append({"t": "FAT", "tr": 0, "x1": 200, "y1": 8, "x2": 222, "y2": 22, "tw": 22, "lm": 1,
                       "sh": 16, "lh": 16, "v": 1, "sc": 1, "miss": 0, "px1": 0, "py1": 0, "px2": 319,
                       "py2": 32, "psc": 0, "vy1": 8, "vy2": 22})
    neg["T12"] = d
    # the cut-label row: a cut label with nothing on the page that reaches the rest, and no baseline entry to excuse it.
    d = base()
    d["texts"].append({"t": "a listing that does not fit", "tr": 0, "x1": 12, "y1": 100, "x2": 300,
                       "y2": 160, "tw": 260, "lm": 0, "sh": 60, "lh": 15, "v": 0, "sc": 1, "miss": 0,
                       "px1": 12, "py1": 100, "px2": 300, "py2": 129, "psc": 1, "vy1": 100, "vy2": 129,
                       "reach": "none"})
    neg["T13"] = d
    d = one(None, lm=0, sh=16, lh=16, tw=200, x2=60)
    neg["A4"] = d
    d = base(); d["expect"] = ["a string this page does not have"]
    neg["E1"] = d
    d = base(); d["expect"] = ["Artifacts this session"]; d["texts"][0]["t"] = "Artifacts this ..."
    neg["E3"] = d
    d = base(); d["axes"] = "OBSERVED NONE / CONFIRM NONE"
    d["texts"][0]["t"] = "OBSERVED NONE / CONFIRM..."
    neg["E4"] = d
    d = base(); d["texts"][0]["src"] = "handshake-lab.pcapng"; d["texts"][0]["t"] = "handshake-l..."
    neg["E5"] = d
    # Q780: a provisioned frame that says it draws the trusted key and carries the unprovisioned sentence too.
    d = base(); d["device_state"] = "provisioned-fixture"
    d["texts"][0]["t"] = "Trusted key 1, fingerprint starts 9f2c4e1a"
    d["expect"] = ["Trusted key 1, fingerprint starts 9f2c4e1a"]
    d["expect_absent"] = ["No key has been trusted on this device."]
    d["texts"].append({"t": "No key has been trusted on this device.", "tr": 0, "x1": 10, "y1": 60, "x2": 200,
                       "y2": 74, "tw": 190, "lm": 1, "sh": 14, "lh": 14, "v": 1, "sc": 1, "miss": 0,
                       "px1": 0, "py1": 32, "px2": 319, "py2": 200, "psc": 0, "vy1": 60, "vy2": 74})
    neg["E6"] = d
    # Q851: one object whose box leaves its parent, in a parent that cannot travel to it.
    d = base()
    d["texts"].append({"o": 1, "x1": 0, "y1": 100, "x2": 50, "y2": 220, "v": 1,
                       "px1": 0, "py1": 32, "px2": 319, "py2": 200, "psc": 0,
                       "st": 0, "sb": 0, "sl": 0, "sr": 0, "pd": 15, "pi": -1, "cls": "obj"})
    neg["C1"] = d
    # Q851: two objects that are neither ancestor nor child, drawn in the same pixels.
    d = base()
    d["texts"].append({"o": 1, "x1": 20, "y1": 60, "x2": 120, "y2": 90, "v": 1,
                       "px1": 0, "py1": 32, "px2": 319, "py2": 200, "psc": 0,
                       "st": 0, "sb": 0, "sl": 0, "sr": 0, "pd": 15, "pi": -1, "cls": "obj"})
    d["texts"].append({"o": 1, "x1": 80, "y1": 70, "x2": 180, "y2": 100, "v": 1,
                       "px1": 0, "py1": 32, "px2": 319, "py2": 200, "psc": 0,
                       "st": 0, "sb": 0, "sl": 0, "sr": 0, "pd": 15, "pi": -1, "cls": "obj"})
    neg["C2"] = d
    # D147: a role the vocabulary does not know.
    d = base()
    d["texts"].append({"o": 1, "x1": 20, "y1": 60, "x2": 40, "y2": 80, "v": 1,
                       "px1": 0, "py1": 32, "px2": 319, "py2": 200, "psc": 0,
                       "st": 0, "sb": 0, "sl": 0, "sr": 0, "pd": 15, "pi": -1, "cls": "obj",
                       "role": "a-role-nobody-declared"})
    neg["C3"] = d
    d = base()
    neg["B1"] = d       # checked against a board with no manifest, below
    d = base(); d["w"] = 100; d["h"] = 100
    neg["B2"] = d

    case(set(neg) == DECLARED,
         "the negatives do not cover the table: missing %s, extra %s"
         % (sorted(DECLARED - set(neg)), sorted(set(neg) - DECLARED)))

    case(all(isinstance(v, str) and len(v.strip()) > 8 for v in INTENDED_OVERLAP.values()),
         "an intended overlap has no reason a person can read: %s"
         % ([k for k, v in INTENDED_OVERLAP.items() if not (isinstance(v, str) and len(v.strip()) > 8)],))

    # D150: the same rectangle is a finding or not depending on three facts about the object, so each one is
    # planted on its own: a hit-area that paints nothing under a lock-card is the input surface, the same object
    # with a background is a second box, and the same object under a parent that is not the card belongs to nobody.
    def hit_frame(paints=False, card_role="lock-card"):
        d = base()
        d["texts"].append({"o": 1, "x1": 5, "y1": 58, "x2": 234, "y2": 120, "v": 1,
                           "px1": 0, "py1": 32, "px2": 319, "py2": 200, "psc": 0,
                           "st": 0, "sb": 0, "sl": 0, "sr": 0, "pd": 15, "pi": -1, "cls": "obj",
                           "role": card_role})
        card = len(d["texts"]) - 1
        d["texts"].append({"t": "PIN RULE", "tr": 0, "x1": 9, "y1": 63, "x2": 33, "y2": 69, "tw": 24,
                           "lm": 0, "sh": 7, "lh": 7, "v": 1, "sc": 1, "miss": 0, "px1": 5, "py1": 58,
                           "px2": 234, "py2": 120, "psc": 0, "vy1": 63, "vy2": 69, "st": 0, "sb": 0,
                           "sl": 0, "sr": 0, "pd": 15, "pi": card, "cls": "label", "role": "",
                           "reach": "none"})
        pt = {"draw": 0, "opa": 0, "bw": 0, "sw": 0, "ow": 0, "paints": 0, "why": ""}
        if paints:
            pt = {"draw": 0, "opa": 1, "bw": 0, "sw": 0, "ow": 0, "paints": 1, "why": "opa,"}
        d["texts"].append({"o": 1, "x1": 6, "y1": 60, "x2": 230, "y2": 118, "v": 1,
                           "px1": 5, "py1": 58, "px2": 234, "py2": 120, "psc": 0,
                           "st": 0, "sb": 0, "sl": 0, "sr": 0, "pd": 15, "pi": card, "cls": "obj",
                           "role": "hit-area", "pt": pt})
        return d

    def c2(d, name):
        return [l for l in check_frame(d, name, "t-deck") if ": C2:" in l]

    case(not c2(hit_frame(), "hitarea-ok"),
         "a hit-area that paints nothing under a lock-card counted as a C2 pair: %s" % (c2(hit_frame(), "x"),))
    case(c2(hit_frame(paints=True), "hitarea-paints"),
         "a hit-area that paints was excused")
    case(c2(hit_frame(card_role=""), "hitarea-nocard"),
         "a hit-area under a parent that is not the card was excused")

    control = check_frame(base(), "control", "t-deck")
    case(not control, "the control frame is not clean: %s" % (control[:3],))

    for want, d in sorted(neg.items()):
        board = "no-such-board" if want == "B1" else "t-deck"
        fired = [line.split(": ")[1] for line in check_frame(d, "neg-" + want, board)]
        case(want in fired, "the negative for %s fired %s" % (want, sorted(set(fired)) or "nothing"))
        # Two rules can be about the same rectangle: T2 is "a label outside a parent that cannot scroll" and C1 is
        # "any object outside a parent that cannot travel to it", so a planted label outside its parent is a true
        # finding under both. That is not a negative firing everything - it is the text rule and the object rule
        # agreeing about the one case where they overlap, and both are named rather than one being excused.
        extra = sorted(set(fired) - {want} - ALLOWED_EXTRA.get(want, set()))
        case(not extra, "the negative for %s also fired %s" % (want, extra))

    print("check_layout selftest: %d matcher cases, %d rules declared, %d emitted, %d negatives, %d failed"
          % (len(cases), len(DECLARED), len(emitted), len(neg), bad))
    return 1 if bad else 0


def fail(out, name, kind, detail):
    # Q305: an id that is not in the table cannot be cited in a report and cannot be looked up in
    # docs/LAYOUT.md, so emitting one is a failure of the checker, not a finding about the frame. It raises
    # instead of being appended: a frame that would otherwise pass must not go green on a rule nobody declared.
    if kind not in DECLARED:
        raise SystemExit(f"check_layout: rule id {kind!r} is emitted and not declared in RULES")
    out.append(f"{name}: {kind}: {detail}")


def check_frame(d, name, board):
    """Every rule below, over one parsed layout record. Returns the failures."""
    STATS["objects"] = STATS["violations"] = STATS["exceptions"] = 0
    STATS["roles"] = {}
    W, H = int(d["w"]), int(d["h"])
    texts = d.get("texts") or []

    out = []   # Q287: the list the failures go into, before the first check that uses it

    # T8 (Q286 closed/Q290): the page's own record of what it lost has to be on the glass. The record carries two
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

    # T9 (Q286 closed): the frame says whether it is a fixture frame and whether the tag that marks it is on the glass.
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
        # The tag's word is the sheet's: its status strip draws a badge reading SIMULATED, so a check that
        # looked for the older three-letter chip would report every fixture frame as untagged - and would
        # keep passing a frame that drew nothing at all. One word, so the check and the glass cannot drift.
        TAG_WORD = "SIMULATED"
        sim_drawn = any((t.get("t") or "") == TAG_WORD and t.get("v") for t in texts)
        if bool(fxt) != sim_drawn:
            fail(out, name, "T9", "fixture_tag says %s and the glass %s the tag"
                 % (bool(fxt), "shows" if sim_drawn else "does not show"))

    # T10 (Q451 closed): the fail frame's two sentences against what the device does after it. hb_screen_boot_continues()
    # is the one fact the tick reads and the record carries it, so the words on the glass are compared to the code
    # rather than to a memory of it: a device that goes on to the launcher has to say so on every panel - the bottom
    # line cannot be drawn at 240x135, which is why the consequence line says it too - and a device that halts must
    # not have a sentence promising a launcher it will not open.
    cont = d.get("continues")
    drawn_texts = [x.get("t") or "" for x in texts if x.get("v")]
    if cont is not None and any(x == "FAIL" for x in drawn_texts):
        says_on = any(("runs on" in x) or ("continues" in x) or (x == "launcher opens next") for x in drawn_texts)
        if cont and not says_on:
            fail(out, name, "T10", "the device continues after this frame and no sentence on the glass says so")
        if (not cont) and says_on:
            fail(out, name, "T10", "the device stops after this frame and a sentence on the glass says it goes on")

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
        # T1, T2, T3, T4, T5 and A4 are TEXT rules and they say so in their own names - "no text box", "no label",
        # "a drawn string". They were written when the record held labels and nothing else, and the container
        # objects Q851 put in it are not text: a footer cell that ends on the frame's last row is the panel edge,
        # not a cut line. C1 below is the rule that reads every object, so these keep their own subject.
        if t.get("o"):
            continue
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
        # Q781: a clip within one pixel of a whole line is whole. The line box carries more room than the glyphs do - the
        # app row's box is 18 px and the ink inside it 13 - so one pixel at the fold cannot cut a glyph, and the two
        # harness fixtures on the 240x135 panel drew a row 17 px tall for exactly that reason: their body's viewport is
        # one row plus the body's own padding. A half line is still red - the negative for this rule is 11 px of a 16 px
        # box, and the cardputer recovery page's 50 of 54 was red on the frame that lost its last line.
        if lh and vy2 < y2:
            vis = vy2 - vy1 + 1
            if vis > 0 and (vis % lh) and (lh - (vis % lh)) > 1:
                fail(out, name, "T3", f"'{s}' visible {vis}px is not whole {lh}px lines")

        # T5: a missing glyph draws LVGL's fallback box.
        if t.get("miss"):
            # The record carries the first missing codepoint's value, not a tally. This printed it as a count -
            # "draws 65207 codepoint(s) the face lacks" for a six-letter word - and 65207 is U+FEB7, an Arabic
            # presentation form. A codepoint printed as a count reads like a finding about sixty-five thousand
            # missing glyphs, which is the same defect as any other number that does not name what it counted.
            fail(out, name, "T5", f"'{s}' draws U+{int(t['miss']):04X}, a codepoint the face lacks")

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
    for w in want:
        if not w:
            continue
        # Q877: whole label, not a substring of one. "RAM free" was satisfied by "PSRAM free", so the check
        # certified a label that was not on the page - the same shape as a suite count that was a list length.
        # A shortened label still matches through label_matches, which is what E3 is for.
        if w in have:
            continue
        hit = sorted(h for h in have if label_matches(h, w))
        if hit:
            # E3: the row is on the page and the toolkit shortened its text to fit.
            fail(out, name, "E3",
                 f"label '{hit[0][:32]}' is shortened; the page expects '{w[:32]}' in full")
            continue
        fail(out, name, "E1", f"expected '{w[:32]}' is not on the page")

    # E6: the frame's state says which sentence it draws, and the sentence another state would draw must not be
    # there. Q780: the sweep asserted the unprovisioned sentence on a provisioned device and the row was correctly
    # absent - the expectation was wrong, not the page. A state's expectation now carries both halves, and this is
    # the half that reads the one it does not draw.
    for w in (d.get("expect_absent") or []):
        if not w:
            continue
        hit = sorted(h for h in have if h == w or label_matches(h, w))
        if hit:
            state = d.get("device_state") or "unstated"
            drawn = ((d.get("expect") or [""])[0] or "")[:32]
            fail(out, name, "E6",
                 f"in state '{state}' the page draws '{drawn}', so '{w[:32]}' must not be on it, and it is")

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

    # T11 (Q457): two drawn strings in the same pixels are two strings nobody can read, and every rule
    # above can pass while that happens - on 07-settings each box was inside the frame, each string was
    # whole, and the value chip sat on top of the label. The settings page carries 51 texts and an empty
    # rects array, so this reads texts and not rects: a rect check would have passed the broken page.
    # One pixel of tolerance, the same unit tr uses: a box that ends on the pixel the next one starts on
    # is adjacent, not overlapping. Both boxes must be wholly visible - a string clipped out of view is
    # not drawn, and T2/T3 own the clipping.
    boxes = [(t.get("t") or "", int(t["x1"]), int(t["y1"]), int(t["x2"]), int(t["y2"]))
             for t in texts if t.get("v") and (t.get("t") or "").strip()]
    for i in range(len(boxes)):
        a = boxes[i]
        for j in range(i + 1, len(boxes)):
            b = boxes[j]
            if not (a[1] < b[3] - 1 and b[1] < a[3] - 1 and a[2] < b[4] - 1 and b[2] < a[4] - 1):
                continue
            if any(name.startswith(k[0]) and {k[1], k[2]} == {a[0], b[0]} for k in INTENDED_OVERLAP):
                continue
            fail(out, name, "T11",
                 "'%s' x%d-%d y%d-%d and '%s' x%d-%d y%d-%d draw in the same pixels"
                 % (a[0][:24], a[1], a[3], a[2], a[4], b[0][:24], b[1], b[3], b[2], b[4]))

    # T12 (Q455): the strip's FAT tag is drawn from whether the volume is mounted, and until this rule the record
    # could not say which state the frame was a frame of - the harness answered "mounted" unconditionally, so no
    # frame in the sweep was ever a device whose storage never came up. The record now carries the fact and this
    # compares it to the glass. One direction only, and deliberately: a board whose strip has no room sheds the tag,
    # so "mounted and no tag" is a layout decision, not a lie. "Absent and a tag" is a page drawing storage that is
    # not there, which is the claim the whole session after a failed mount has to keep.
    stg = d.get("storage")
    if stg is None:
        fail(out, name, "T12", "the record has no storage field - a field that can be absent is not checked")
    elif stg == "absent":
        for t in texts:
            if (t.get("t") or "") == "FAT" and t.get("v"):
                fail(out, name, "T12", "the record says storage is absent and the strip draws the FAT tag at x%d-%d"
                     % (int(t["x1"]), int(t["x2"])))

    # T13 (the cut-label row): a label the toolkit cut - "v" false because it is not wholly inside every ancestor - is content
    # the page cannot show. The record carried the box, the parent's box and the part that survives the clip, and
    # nothing that said whether the page draws a way to reach the rest, so the sweep could not tell a body that
    # scrolls from a body that has quietly lost its last lines. Measured when this rule landed: every cut label on
    # every board sat under a scrollable ancestor (169 of 169 on the t-deck, 159 of 159 on the t-embed, 200 of 200
    # on the cardputer), so "an ancestor scrolls" was never the question. "reach" is: scroll or none.
    base = load_baseline()
    for t in texts:
        if t.get("v") or not (t.get("t") or "").strip():
            continue
        label = (t.get("t") or "").strip()[:24]
        k = baseline_key(d, name, t)
        reach = t.get("reach")
        if reach is None:
            fail(out, name, "T13",
                 "cut label '%s' carries no reach field - the record does not say whether the page can reach it" % label)
        elif reach not in ("scroll", "none"):
            fail(out, name, "T13",
                 "cut label '%s' carries reach %r, which is not a value this rule knows - an unknown value is an "
                 "error, not a pass" % (label, reach))
        elif reach == "none":
            if k not in base:
                fail(out, name, "T13",
                     "'%s' is cut at y%d-%d inside y%d-%d and nothing on the page reaches the rest"
                     % (label, int(t["y1"]), int(t["y2"]), int(t["py1"]), int(t["py2"])))
        else:
            if k in base:
                fail(out, name, "T13",
                     "'%s' now has reach '%s' and is still in the baseline - delete the entry" % (label, reach))

    # The direction that was missing (Q494). The file says it can only shrink, but nothing made it shrink: the loop
    # above reads only labels that are still cut, so an entry whose page now draws the label whole was never looked
    # at again, and the baseline could in practice only grow. Frame-local on purpose: the check fires only when
    # this frame draws the label whole, so a page name that several frames share is never asked to produce entries
    # it did not draw. An entry whose label has vanished from the tree altogether is still not caught here; what a
    # person watches for that is the count of entries the sweep prints, and the reason each entry is listed.
    prefix = "%s|%s|" % (d.get("board") or "", d.get("page") or name)
    whole = {(t.get("t") or "").strip()[:60] for t in texts if t.get("v") and (t.get("t") or "").strip()}
    for k in sorted(base):
        if k.startswith(prefix) and k[len(prefix):] in whole:
            fail(out, name, "T13",
                 "'%s' is in the baseline but this page now draws it whole - delete the entry"
                 % k[len(prefix):][:24])

    # C1 (Q851): containment, over every object the record carries and not only the labels.
    #
    # The rule the owner set: for every object with a box, the box lies inside its parent's box. Three outcomes.
    # Inside, fine. Outside where the parent can travel far enough to bring it back, fine - that is the scroll,
    # and the number it is measured against is the parent's own (lv_obj_get_scroll_*, read at the parent, not
    # reconstructed from the children's boxes). Outside otherwise, a violation, with the pixels it is out by.
    #
    # What makes this different from T2, which has said something like it since the first sweep: T2 reads labels
    # and stops at any ancestor that scrolls, and it asks a question about text being cut. This reads containers -
    # the panel, the band, the rule, the dot, the ring - which is the half of the class no text rule could see,
    # and it asks whether the box is inside its parent at all.
    DIR_LEFT, DIR_RIGHT, DIR_TOP, DIR_BOTTOM = 0x01, 0x02, 0x04, 0x08
    exc = load_exceptions()
    for t in texts:
        STATS["objects"] += 1
        x1, y1, x2, y2 = int(t["x1"]), int(t["y1"]), int(t["x2"]), int(t["y2"])
        px1, py1, px2, py2 = int(t["px1"]), int(t["py1"]), int(t["px2"]), int(t["py2"])
        if x1 >= px1 and y1 >= py1 and x2 <= px2 and y2 <= py2:
            continue
        pd = int(t.get("pd") or 0)
        reachable = True
        if x2 > px2 and not ((pd & DIR_RIGHT) and int(t.get("sr") or 0) >= x2 - px2):
            reachable = False
        if x1 < px1 and not ((pd & DIR_LEFT) and int(t.get("sl") or 0) >= px1 - x1):
            reachable = False
        if y2 > py2 and not ((pd & DIR_BOTTOM) and int(t.get("sb") or 0) >= y2 - py2):
            reachable = False
        if y1 < py1 and not ((pd & DIR_TOP) and int(t.get("st") or 0) >= py1 - y1):
            reachable = False
        if reachable:
            continue
        pi = t.get("pi")
        pk = "frame" if pi in (None, -1) else (texts[int(pi)].get("cls") or "?")
        ck = t.get("cls") or "?"
        role = t.get("role") or ""
        if (pk, ck) in exc or (pk, "@" + role) in exc:
            STATS["exceptions"] += 1
            continue
        STATS["violations"] += 1
        over = max(px1 - x1, py1 - y1, x2 - px2, y2 - py2)
        child = (t.get("t") or "").strip()[:28] or ck
        fail(out, name, "C1",
             "%s '%s' %d,%d-%d,%d leaves its parent (%s %d,%d-%d,%d) by %dpx and the parent cannot travel there"
             % (ck, child, x1, y1, x2, y2, pk, px1, py1, px2, py2, over))

    # C3 (Q851/D147): a role is a fact only if it is a known role used where it belongs.
    for t in texts:
        role = t.get("role") or ""
        if not role:
            continue
        STATS["roles"][role] = STATS["roles"].get(role, 0) + 1
        if role not in ROLES:
            STATS["violations"] += 1
            fail(out, name, "C3", "an object carries the role %r, which is not a role this checker knows" % role)
            continue
        pi = t.get("pi")
        pk = "frame" if pi in (None, -1) else (texts[int(pi)].get("cls") or "?")
        if pk != ROLES[role]:
            STATS["violations"] += 1
            fail(out, name, "C3", "the role %r is legal under a %s and this one is under a %s"
                 % (role, ROLES[role], pk))

    # C2 (Q851): the other half of the rectangle class - two objects drawn in the same pixels, generalised from T11's
    # text-against-text to any two drawn rectangles. A child inside its parent is containment, not overlap, so a pair is
    # skipped when either is an ancestor of the other; both boxes must be wholly visible, because a box clipped out of
    # view is not drawn and T2/T3/T13 own the clipping. The exception list is shared with C1 and a line may name a role
    # ("obj | @strip-cell | why"), which is what makes the list describe objects rather than the widget kit.
    parent_of = {}
    for i, t in enumerate(texts):
        pi = t.get("pi")
        parent_of[i] = int(pi) if pi is not None and int(pi) >= 0 else -1

    def arc_holds(arc, other):
        """True when the arc's declared inner region contains the other object's whole box."""
        inner = arc.get("inner")
        if not inner or (arc.get("cls") or "") != "arc":
            return False
        ix1, iy1, ix2, iy2 = (int(v) for v in inner)
        return (int(other["x1"]) >= ix1 and int(other["y1"]) >= iy1 and
                int(other["x2"]) <= ix2 and int(other["y2"]) <= iy2)

    def ancestor(a, b):
        p = parent_of.get(b, -1)
        seen = 0
        while p >= 0 and seen < 32:
            if p == a:
                return True
            p = parent_of.get(p, -1)
            seen += 1
        return False

    vis = [(i, t) for i, t in enumerate(texts) if t.get("v")]
    for x in range(len(vis)):
        i, a = vis[x]
        ax1, ay1, ax2, ay2 = int(a["x1"]), int(a["y1"]), int(a["x2"]), int(a["y2"])
        for y in range(x + 1, len(vis)):
            j, b = vis[y]
            bx1, by1, bx2, by2 = int(b["x1"]), int(b["y1"]), int(b["x2"]), int(b["y2"])
            if not (ax1 < bx2 - 1 and bx1 < ax2 - 1 and ay1 < by2 - 1 and by1 < ay2 - 1):
                continue
            if ancestor(i, j) or ancestor(j, i):
                continue
            # An arc declares the region its own stroke leaves free. What a page draws inside that region is the
            # widget's design - a gauge writes its value, its unit and its two ends there - so the pair is not two
            # boxes fighting for the same pixels. The region is read from the widget, not reconstructed from its
            # bounding box and not silenced with an exception.
            if arc_holds(a, b) or arc_holds(b, a):
                STATS["exceptions"] += 1
                continue
            ak, bk = (a.get("cls") or "?"), (b.get("cls") or "?")
            ar, br = (a.get("role") or ""), (b.get("role") or "")
            # D150: a hit-area that paints nothing, under the card it takes input for, is an input surface rather
            # than a second box drawn over the page. Nothing else is skipped, and the exception file is not used.
            if hit_area_under_lock_card(i, j, texts, parent_of) or hit_area_under_lock_card(j, i, texts, parent_of):
                STATS["exceptions"] += 1
                continue
            if (ak, bk) in exc or (bk, ak) in exc or \
               (bk, "@" + ar) in exc or (ak, "@" + br) in exc:
                STATS["exceptions"] += 1
                continue
            STATS["violations"] += 1
            an = (a.get("t") or "").strip()[:24] or (ar or ak)
            bn = (b.get("t") or "").strip()[:24] or (br or bk)
            fail(out, name, "C2",
                 "%s '%s' x%d-%d y%d-%d and %s '%s' x%d-%d y%d-%d draw in the same pixels"
                 % (ak, an, ax1, ax2, ay1, ay2, bk, bn, bx1, bx2, by1, by2))

    return out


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
    out_keys = os.environ.get("HB_BASELINE_OUT")
    try:
        with open(path) as f:
            d = json.load(f)
    except OSError:
        print(f"{name}: FAIL: no layout report at {path} - the frame was not checked")
        return 2
    except ValueError as e:
        print(f"{name}: FAIL: layout report is not JSON ({e})")
        return 2
    if out_keys:
        # The generator: the baseline is produced by the sweep at the commit that lands the rule, never by hand.
        write_baseline_keys(d, name, out_keys)
        return 0

    out = check_frame(d, name, board)
    # The three numbers, on every frame, pass or fail: what the containment rule looked at, what it found, and how
    # many findings an ownership fact accounted for. The sweep sums them into its own line, so a run that checked
    # no objects cannot read as a run that found nothing.
    # A frame whose settings line reads a version the firmware never produced proves the sentence is drawn whole and
    # nothing about which version shipped. Said here, beside the frame name, so nobody reads the frame as more.
    subst = d.get("version_substituted")
    if subst:
        print(f"{name}: note: the version line is a harness substitute (HB_FAKE_VERSION={subst}); this frame proves "
              f"the sentence is drawn whole and not cut, and says nothing about which version shipped")
    print("C: %d objects, %d violations, %d exceptions, %d with a role"
          % (STATS["objects"], STATS["violations"], STATS["exceptions"], sum(STATS["roles"].values())))
    if out:
        print(f"{name}: FAIL: {len(out)} violation(s)")
        for line in out[:20]:
            print("  " + line)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
