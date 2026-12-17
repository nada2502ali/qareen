#!/usr/bin/env python3
"""Q302: a figure with no source draws as --, a figure from the board profile is marked ~, a measured one is neither -
and a page's rows are one shape, with the value in the value column.

This was the tail of sweep.sh, inline, until the sheet conversion changed the faces the rows are drawn in. The shape
test compared the two boxes' TOP EDGES with a 2 px tolerance, so a value drawn on its label's own line in a larger face
read as "stacked": on the monitor page the label's box is y53-61 and its value's y58-64, five pixels lower because the
face is taller, and the check then failed the row for putting the value in the value column where the sheet puts it. One
face change turned one rule into 150 findings on five boards.

The question this file answers now: are the value and its label on one line or on two? A person answers that from the
overlap, not from the top edge - two boxes that overlap by at least half the shorter one's height are on one line, and
two that do not are stacked. The value's x is then held to the rule for the shape it is actually in: a stacked value
starts where its label starts, an inline one sits in the value column and must not start inside the label.

Usage: check_q302.py <board>     one board's three monitor frames, as the sweep renders them
       check_q302.py --selftest  the shape test against a taller face and against a second line
"""
import json
import sys

LABELS = ["SoC temperature", "Internal RAM", "Storage used"]
# Q306: a page's rows are one shape, and the value is in the value column. Before this, each row decided for itself, so
# on a 170 px panel "SoC temperature" put its value underneath while "RAM free" kept it beside - and the check above
# passed, because it only asked what the value said, not where it sat.
ALL_ROWS = ["SoC temperature", "Internal RAM", "RAM free", "PSRAM free", "Storage used", "Uptime", "Radio",
            "Events dropped"]


def one_line(label, value):
    """True when the two boxes overlap vertically by at least half the shorter one's height.

    The face decides the top edge; the overlap is what a person sees. Measured: the monitor page's label box y53-61
    and its value y58-64 overlap by 3 px of the value's 6 - one line. A value under its label shares no band with it.
    """
    lo = max(label["y1"], value["y1"])
    hi = min(label["y2"], value["y2"])
    shorter = min(label["y2"] - label["y1"], value["y2"] - value["y1"])
    if shorter <= 0:
        return False
    return (hi - lo) * 2 >= shorter


def selftest():
    taller_face = ({"y1": 53, "y2": 61}, {"y1": 58, "y2": 64})     # the case that caught it
    second_line = ({"y1": 40, "y2": 48}, {"y1": 52, "y2": 58})     # a value under its label
    if not one_line(*taller_face):
        print("FAIL q302 selftest: a value on its label's line in a taller face reads as stacked")
        return 1
    if one_line(*second_line):
        print("FAIL q302 selftest: a value on the next line reads as one line")
        return 1
    print("q302 selftest: a taller face reads as one line, a second line reads as stacked")
    return 0


def main(argv):
    if len(argv) != 2:
        print("usage: check_q302.py <board> | --selftest")
        return 2
    if argv[1] == "--selftest":
        return selftest()
    b = argv[1]
    bad = []
    for state, want in (("u", "dash"), ("d", "tilde"), ("m", "plain")):
        d = json.load(open("/tmp/hb-q302/%s-%s/app-monitor.layout" % (state, b)))
        ts = [t.get("t") or "" for t in (d.get("texts") or [])]
        for lab in LABELS:
            if lab not in ts:
                bad.append("%s: %s: the page has no %r row" % (state, b, lab))
                continue
            i = ts.index(lab)
            val = ts[i + 1] if i + 1 < len(ts) else ""
            if want == "dash" and val != "--":
                bad.append("%s: %s: with no source the row draws %r, not --" % (state, b, val))
            if want == "tilde" and not val.startswith("~"):
                bad.append("%s: %s: a declared value draws %r with no ~" % (state, b, val))
            if want == "plain" and (val.startswith("~") or val == "--" or not any(c.isdigit() for c in val)):
                bad.append("%s: %s: a measured value draws %r" % (state, b, val))
    for state in ("u", "d", "m"):
        d = json.load(open("/tmp/hb-q302/%s-%s/app-monitor.layout" % (state, b)))
        ts = [t for t in (d.get("texts") or []) if t.get("t")]
        texts = [t["t"] for t in ts]
        shapes = set()
        for lab in ALL_ROWS:
            if lab not in texts:
                continue
            i = texts.index(lab)
            if i + 1 >= len(ts):
                continue
            L, V = ts[i], ts[i + 1]
            if one_line(L, V):
                shapes.add("inline")
                if V["x1"] <= L["x2"]:
                    bad.append("%s: %s: %r and %r share a line but the value starts inside the label"
                               % (state, b, lab, V["t"]))
            else:
                shapes.add("stacked")
                if abs(V["x1"] - L["x1"]) > 2:
                    bad.append("%s: %s: %r is stacked but its value starts at x%d, the label at x%d"
                               % (state, b, lab, V["x1"], L["x1"]))
        if len(shapes) > 1:
            bad.append("%s: %s: one page, two row shapes %s - every row on a page is one shape (Q306)"
                       % (state, b, sorted(shapes)))
    for x in bad[:6]:
        print("FAIL %s: Q302 closed %s" % (b, x))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
