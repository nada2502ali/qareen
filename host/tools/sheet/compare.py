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
import re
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


COMMITS = set()


HAS_FIELDS = False


def page_strings(render, board, scene):
    """The page's drawn strings and its own named numbers, from one frame record."""
    path = os.path.join(render, board, scene + ".layout")
    if not os.path.exists(path):
        return None
    with open(path, encoding="utf-8") as f:
        d = json.load(f)
    # The renderer writes every tree's frames to one directory, so a directory can hold two trees' records and a
    # reading taken across them looks like a number. Every record carries the commit it was drawn at; if the records
    # a comparison touches disagree, the comparison is refused rather than reported.
    if d.get("commit"):
        COMMITS.add(d["commit"])
    # The record's texts are in the order the objects were made, not the order they sit on the panel: the NFC page
    # builds its rows before its big word and draws the word above them. Sorting by the placed box is what makes the
    # order reading a statement about the page rather than about the builder's call order.
    drawn = [t for t in d.get("texts", []) if t.get("t")]
    drawn.sort(key=lambda t: (t.get("y1", 0), t.get("x1", 0)))
    global HAS_FIELDS
    if "fields" in d:
        HAS_FIELDS = True
    return [t["t"] for t in drawn], dict(d.get("fields") or {})


# The status strip is not scored at all: the clock, the battery and the SIM/scope chip. It is drawn from the build's own
# state rather than from the sheet's composition - the simulator says SIMULATED where a device says NO SCOPE, an unsynced
# clock says --:-- where the sheet drew a time, and the battery is whatever the stub reports. Nothing else is excluded:
# a page's own honesty chip (UNPROVEN) stays scored, because the sheet not having it is a real difference. The exclusion is named in every table rather than kept as an expected-difference
# list, because a named exclusion is a statement about the instrument and an entry in an expected list is a statement about
# the page - and the two get confused the first time somebody wants a red to go away.
CHROME = re.compile(r"^(--:--|\d{1,2}:\d{2}|\d{1,3}%|SIM|SIMULATED|NO SCOPE|SCOPE)$")


def is_chrome(s):
    return bool(CHROME.match(s.strip()))


def score_counts(sheet_counts, fields):
    """The sheet's numbers against the page's own named fields.

    A number is never matched against a glyph. Three outcomes and no fourth: the page has the field and the values
    agree; the page has the field and they disagree, which is reported as the sheet's mock state and not scored until
    the sheet marks which of its numbers are mock states; or the page has no field of that name, which is a missing
    field and makes the screen red - a page that stops recording its count goes quiet otherwise, and a quiet page reads
    as a passing one.
    """
    missing, mock = [], []
    for path, val in sorted(sheet_counts.items()):
        leaf = path.split(".")[-1].split("[")[0]
        if leaf not in fields:
            missing.append("%s=%d" % (leaf, val))
        elif int(fields[leaf]) != int(val):
            mock.append("%s=%d (page %d)" % (leaf, val, int(fields[leaf])))
    return missing, mock


def compare(sheet_strings, drawn):
    """The three readings, as lists of strings rather than counts.

    Multiset, not set: a control the sheet draws twice and the page draws once is a difference, and a set comparison
    hides exactly that. It is the one question the strings can answer about the sheet drawing something twice.
    """
    from collections import Counter
    sheet_c = Counter(sheet_strings)
    page_c = Counter(drawn)
    missing = []
    for s, n in sheet_c.items():
        if is_chrome(s):
            continue
        for _ in range(max(0, n - page_c.get(s, 0))):
            missing.append(s)
    extra = []
    for s, n in page_c.items():
        if is_chrome(s):
            continue
        for _ in range(max(0, n - sheet_c.get(s, 0))):
            extra.append(s)
    chrome = [s for s in sheet_c if is_chrome(s) and sheet_c[s] > page_c.get(s, 0)] + \
             [s for s in page_c if is_chrome(s) and page_c[s] > sheet_c.get(s, 0)]
    # Order, with the status strip left out of both sides: the strip sits above the head on the page and nowhere in the
    # sheet's composition, so including it reports a moved pair on every screen.
    sheet_seq = [s for s in sheet_strings if not is_chrome(s) and s in page_c]
    page_seq = [s for s in drawn if not is_chrome(s) and s in sheet_c]
    moved = None
    for i in range(min(len(sheet_seq), len(page_seq))):
        if sheet_seq[i] != page_seq[i]:
            moved = (sheet_seq[i], page_seq[i])
            break
    return missing, extra, moved, chrome


def selftest():
    """Two tiny records, one planted difference each way, and the three readings asserted on them.

    An instrument that cannot fail is not an instrument, and this one's whole job is to name a difference. So the
    gate that runs it does not need the UI branch and the real sheet: it plants a string in a spec and a string in
    a page and requires the join to name both. It was written after the first version of the page-side plant
    changed a string that did not exist and the comparator, correctly, reported nothing.
    """
    import tempfile
    fail = 0
    sheet = ["ALPHA", "BRAVO", "CHARLIE"]
    page = ["ALPHA", "BRAVO", "CHARLIE"]

    missing, extra, moved, _chrome = compare(sheet, page)
    if missing or extra or moved:
        print("selftest: an identical pair was reported as different: %r %r %r" % (missing, extra, moved))
        fail = 1

    planted_sheet = ["ALPHA", "BRAVO", "CHARLIE-Z"]
    missing, extra, moved, _chrome = compare(planted_sheet, page)
    if "CHARLIE-Z" not in missing or "CHARLIE" not in extra:
        print("selftest: a string planted in the sheet was not named in both directions: %r %r" % (missing, extra))
        fail = 1

    planted_page = ["ALPHA", "BRAVO", "CHARLIE-Q"]
    missing, extra, moved, _chrome = compare(sheet, planted_page)
    if "CHARLIE" not in missing or "CHARLIE-Q" not in extra:
        print("selftest: a string planted in the page was not named in both directions: %r %r" % (missing, extra))
        fail = 1

    reordered = ["BRAVO", "ALPHA", "CHARLIE"]
    missing, extra, moved, _chrome = compare(sheet, reordered)
    if moved is None:
        print("selftest: a moved pair was not named")
        fail = 1

    if fail:
        print("compare selftest: FAILED")
        return 1
    print("compare selftest: 4 cases, both directions named, a moved pair named, an identical pair clean")
    return 0


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--spec", help="the sheet's screens, from extract.mts (not needed with --selftest)")
    ap.add_argument("--render", default="/tmp/hb-render", help="the directory the sweep wrote its records to")
    ap.add_argument("--board", action="append", help="board to compare (repeatable); default the sheet's own family")
    ap.add_argument("--mapping", default=os.path.join(HERE, "mapping.json"))
    ap.add_argument("--json", action="store_true")
    ap.add_argument("--selftest", action="store_true",
                    help="prove the join still names a planted difference in both directions, and exit non-zero if not")
    args = ap.parse_args()

    if args.selftest:
        sys.exit(selftest())
    if not args.spec:
        ap.error("--spec is required unless --selftest is given")

    spec = {s["n"]: s for s in load(args.spec, "sheet spec")}
    mapping = load(args.mapping, "mapping")
    boards = args.board or ["t-embed", "t-display-s3"]

    rows = []
    counts_unscored = []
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
            page = page_strings(args.render, board, m["scene"])
            if page is None:
                row["boards"][board] = {"state": "no frame"}
                continue
            drawn, fields = page
            missing, extra, moved, chrome = compare(sheet_strings, drawn)
            # A tree that carries no page-field block cannot answer any count, and reporting every count as a missing
            # field would turn "this instrument cannot see" into "the page does not have it" - a full column of red that
            # means nothing, produced by the tool rather than by the tree. The counts are refused, in words, instead.
            if s.get("counts") and not fields and not HAS_FIELDS:
                missing_fields, mock = [], []
                counts_unscored.append("no page-field block in this tree's records")
            else:
                missing_fields, mock = score_counts(s.get("counts", {}), fields)
            row["boards"][board] = {
                "state": "match" if not (missing or extra or moved or missing_fields) else "differ",
                "missing": missing, "extra": extra, "moved": moved, "chrome": chrome,
                "missing_fields": missing_fields, "mock": mock,
            }
        rows.append(row)

    if args.json:
        print(json.dumps(rows, indent=1))
        return

    if len(COMMITS) > 1:
        sys.exit("compare: the render records come from %d different commits (%s) - that directory holds more than one "
                 "tree, and a comparison across them is not a reading. Sweep one tree and point --render at its own "
                 "directory." % (len(COMMITS), ", ".join(sorted(c[:8] for c in COMMITS))))
    same = [r for r in rows if all(b["state"] == "match" for b in r["boards"].values())]
    differ = [r for r in rows if any(b["state"] == "differ" for b in r["boards"].values())]
    nopage = [r for r in rows if all(b["state"] in ("no page", "no frame") for b in r["boards"].values())]
    gap = [r for r in rows if any(b["state"] == "scene missing" for b in r["boards"].values())]
    print("screens: %d   match %d   differ %d   no page %d   scene missing %d   (boards: %s, records at %s)"
          % (len(rows), len(same), len(differ), len(nopage), len(gap), ", ".join(boards),
             ", ".join(sorted(c[:8] for c in COMMITS)) or "no commit stamped"))
    print("placement: order only (the sheet carries no coordinates, so a row that moves without changing order is not reported)")
    excluded = sorted({s for r in rows for b in r["boards"].values() for s in b.get("chrome", [])})
    print("not scored: status strip%s" % (" (%s)" % ", ".join(repr(s) for s in excluded) if excluded else ""))
    # A number the sheet draws is a fact, and it is scored against the page's own named field - never against a glyph.
    # Where the two disagree the sheet's value is a state it draws rather than a boot condition, and it is named here
    # instead of passing quietly: an exclusion the table prints is a statement about the instrument, a silent pass is a
    # lie about the page.
    mock = sorted({"%s=%s" % (m.split("=")[0], m.split("=")[1].split()[0])
                   for r in rows for b in r["boards"].values() for m in b.get("mock", [])})
    print("not scored: sheet mock state%s" % (" (%s)" % ", ".join(mock) if mock else ""))
    nofield = [(r["n"], board, f) for r in rows for board, b in r["boards"].items() for f in b.get("missing_fields", [])]
    if counts_unscored:
        print("counts: NOT SCORED - %s. The sheet carries counts this tree cannot answer, and every one of them would "
              "read as a missing field; the tree, not the page, is what is missing here." % counts_unscored[0])
    print("counts: %d scored field to field, %d with no page field%s"
          % (sum(len(b.get("mock", [])) + len(b.get("missing_fields", [])) for r in rows for b in r["boards"].values()) - len(nofield),
             len(nofield), (" (%s)" % ", ".join("%d %s %s" % x for x in nofield[:6])) if nofield else ""))
    for r in differ:
        for board, b in r["boards"].items():
            if b["state"] != "differ":
                continue
            if b.get("missing_fields"):
                for f in b["missing_fields"]:
                    print("        count with no page field: %s" % f)
            print("  %2d %-34s %-12s %d missing, %d extra, %d chrome%s"
                  % (r["n"], r["name"][:34], board, len(b["missing"]), len(b["extra"]), len(b.get("chrome", [])),
                     ", moved %r -> %r" % b["moved"] if b["moved"] else ""))
            for s in b["missing"][:3]:
                print("        sheet has, page does not: %r" % s)
            for s in b["extra"][:3]:
                print("        page draws, sheet does not: %r" % s)
    for r in nopage:
        print("  %2d %-34s no page (%s)" % (r["n"], r["name"][:34], r["scene"] or "no scene"))


if __name__ == "__main__":
    main()
