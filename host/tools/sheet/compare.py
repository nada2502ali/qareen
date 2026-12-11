#!/usr/bin/env python3
"""Compare a screen the sheet describes against the page the firmware draws.

Two machine-readable records, joined on their strings:

  the sheet   docs/DESIGN/sheet/src/screens.ts, read through extract.mts (the UI branch, never main)
  the page    the render record's texts[] for the scene that draws that screen

What it reports, per screen and per board: the strings the sheet has and the page does not, the strings the page
draws that the sheet does not have, and the first pair whose order differs - an element that moved. It does not
decide which side is right; a difference is the reading, and the page is fixed to the sheet or the sheet is
brought back as a disagreement.

Nothing is compared for a screen with no scene: those are counted separately, because "no page" and "wrong page"
are different problems.

    python3 host/tools/sheet/compare.py --spec /tmp/sheet/spec.json --render /tmp/hb-render --board t-embed
"""
import argparse
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))


def load(path, what):
    try:
        with open(path, encoding="utf-8") as f:
            return json.load(f)
    except OSError:
        sys.exit("compare: cannot read the %s at %s" % (what, path))


def page_strings(render, board, scene):
    path = os.path.join(render, board, scene + ".layout")
    if not os.path.exists(path):
        return None
    with open(path, encoding="utf-8") as f:
        d = json.load(f)
    return [t.get("t", "") for t in d.get("texts", []) if t.get("t")]


def compare(sheet_strings, drawn):
    """The three readings, as lists of strings rather than counts."""
    drawn_set = set(drawn)
    sheet_set = set(sheet_strings)
    missing = [s for s in sheet_strings if s not in drawn_set]
    extra = [s for s in drawn if s not in sheet_set]
    # Order: the sheet's own order is the order it lists them; the page's is the order it drew them. A pair whose
    # relative order differs is an element that moved, and naming the pair is more use than a distance.
    moved = None
    common_sheet = [s for s in sheet_strings if s in drawn_set]
    common_page = [s for s in drawn if s in sheet_set]
    for i in range(min(len(common_sheet), len(common_page))):
        if common_sheet[i] != common_page[i]:
            moved = (common_sheet[i], common_page[i])
            break
    return missing, extra, moved


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--spec", required=True, help="the sheet's screens, from extract.mts")
    ap.add_argument("--render", default="/tmp/hb-render", help="the directory the sweep wrote its records to")
    ap.add_argument("--board", action="append", help="board to compare (repeatable); default the sheet's own family")
    ap.add_argument("--mapping", default=os.path.join(HERE, "mapping.json"))
    ap.add_argument("--json", action="store_true")
    args = ap.parse_args()

    spec = {s["n"]: s for s in load(args.spec, "sheet spec")}
    mapping = load(args.mapping, "mapping")
    boards = args.board or ["t-embed", "t-display-s3"]

    rows = []
    for m in mapping:
        n = m["n"]
        s = spec.get(n)
        if s is None:
            sys.exit("compare: the mapping names screen %s, which the sheet does not have" % n)
        sheet_strings = [x["text"] for x in s["strings"]]
        row = {"n": n, "name": s["name"], "scene": m["scene"], "boards": {}}
        for board in boards:
            if not m["scene"]:
                row["boards"][board] = {"state": "no page"}
                continue
            if m.get("skip_scoring"):
                # The owner's rule: a screen whose own state has no frame is a gap in the instrument, not a verdict on
                # the page. It is named in the table and it is not scored.
                row["boards"][board] = {"state": "scene missing"}
                continue
            drawn = page_strings(args.render, board, m["scene"])
            if drawn is None:
                row["boards"][board] = {"state": "no frame"}
                continue
            missing, extra, moved = compare(sheet_strings, drawn)
            row["boards"][board] = {
                "state": "match" if not (missing or extra or moved) else "differ",
                "missing": missing, "extra": extra, "moved": moved,
            }
        rows.append(row)

    if args.json:
        print(json.dumps(rows, indent=1))
        return

    same = [r for r in rows if all(b["state"] == "match" for b in r["boards"].values())]
    differ = [r for r in rows if any(b["state"] == "differ" for b in r["boards"].values())]
    nopage = [r for r in rows if all(b["state"] in ("no page", "no frame") for b in r["boards"].values())]
    gap = [r for r in rows if any(b["state"] == "scene missing" for b in r["boards"].values())]
    print("screens: %d   match %d   differ %d   no page %d   scene missing %d   (boards: %s)"
          % (len(rows), len(same), len(differ), len(nopage), len(gap), ", ".join(boards)))
    for r in differ:
        for board, b in r["boards"].items():
            if b["state"] != "differ":
                continue
            print("  %2d %-34s %-12s %d missing, %d extra%s"
                  % (r["n"], r["name"][:34], board, len(b["missing"]), len(b["extra"]),
                     ", moved %r -> %r" % b["moved"] if b["moved"] else ""))
            for s in b["missing"][:3]:
                print("        sheet has, page does not: %r" % s)
            for s in b["extra"][:3]:
                print("        page draws, sheet does not: %r" % s)
    for r in nopage:
        print("  %2d %-34s no page (%s)" % (r["n"], r["name"][:34], r["scene"] or "no scene"))


if __name__ == "__main__":
    main()
