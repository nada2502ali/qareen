#!/usr/bin/env python3
"""Q303 closed/Q305: a count row says what it counts, and only the page's own list sits at the top.

Usage: check_more.py <board> <many.layout> <few.layout> <nest.layout>

The first version of this fix moved every count row to the top of the body. On a page with a subfolder the
nested row then outranked the page's own listing - "14 of 20 shown" over a folder of three entries - and on
defense's two lists the second row pushed the first one down. These checks are the case that was missed:
 - many: the page's own count row is the first row of the body and carries a subject;
 - few: a listing drawn in full says nothing;
 - nest: the subfolder's count row exists, names itself, and is not at the top of the page; the page's own
   listing, drawn in full, says nothing.
"""
import json
import sys


def load(path):
    with open(path) as f:
        return json.load(f)


def rows(d):
    return [t for t in (d.get("texts") or []) if t.get("t")]


def listrows(d):
    """The rows of the listing: a row that carries a value, and the count rows. Page furniture - the title, the
    claim tag, the axes band - is not a row, and treating it as one made the first version of this check fail on
    a page that was right."""
    out = []
    for t in rows(d):
        if t.get("o"):
            continue          # Q851: a container is page furniture, not a row
        txt = t["t"]
        if t.get("src") or txt.endswith("shown") or txt in ("This folder", "Subfolder"):
            out.append(t)
    return out


def main():
    if len(sys.argv) < 5:
        print("usage: check_more.py <board> <many.layout> <few.layout> <nest.layout>")
        return 2
    board, many, few, nest = sys.argv[1:5]
    bad = []

    d = load(many)
    body = listrows(d)
    if not any(t["t"] == "14 of 25 shown" for t in body):
        bad.append("no '14 of 25 shown' row on the flat listing")
    if not any(t["t"] == "This folder" for t in body):
        bad.append("the page's count row has no subject")
    elif min(body, key=lambda t: (t["y1"], t["x1"]))["t"] != "This folder":
        bad.append("the page's own count row is not the first row of the listing (%r is)"
                   % min(body, key=lambda t: (t["y1"], t["x1"]))["t"])

    body = listrows(load(few))
    if any("shown" in t["t"] for t in body):
        bad.append("a listing drawn in full counted itself")

    body = listrows(load(nest))
    sub = [t for t in body if t["t"] == "14 of 20 shown"]
    if not sub:
        bad.append("no '14 of 20 shown' for the subfolder")
    if not any(t["t"] == "Subfolder" for t in body):
        bad.append("the subfolder's count row has no subject")
    if any(t["t"] == "This folder" for t in body):
        bad.append("the page's own listing was drawn in full and still counted itself")
    if sub and body and sub[0]["y1"] <= min(t["y1"] for t in body):
        bad.append("the subfolder's count row is the first row of the page - it describes a list it is not under")

    for b in bad:
        print("FAIL %s: %s" % (board, b))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
