#!/usr/bin/env python3
"""Item 10: the action bar's cells are in the frame record, in their order.

Usage: check_bar.py <board> <dir>

"Back is the last cell" is a claim about cells in an order, and until this field existed nothing in
the tree could read the bar at all: the record carried the bar's height and no word about what was in
it. The assertion about Back lands with the placement change (the study's item 2), because writing a
check first would leave a red check with no behaviour behind it - the reference doc's own words.

What this holds today is the instrument: every frame carries a `bar` array, and a page whose bar has
cells lists them. A frame with no `bar` field fails, the same way a frame with no `short` field does.
"""
import glob
import json
import os
import sys


def main_dir(d, board=""):
    files = sorted(glob.glob(os.path.join(d, "*.layout")))
    if not files:
        print("check_bar: %s: no frames in %s" % (board, d))
        return 1
    bad = []
    with_bar = 0
    cells = 0
    for p in files:
        name = os.path.basename(p)
        with open(p) as f:
            d0 = json.load(f)
        bar = d0.get("bar")
        if not isinstance(bar, list):
            bad.append("%s: no bar field" % name)
            continue
        for c in bar:
            if not isinstance(c, str):
                bad.append("%s: a bar cell that is not a label (%r)" % (name, c))
                break
            # Q528: a cell the record could not carry is not a cell. json_esc used to replace every byte outside
            # 0x20..0x7E with '?', so on the 170 px boards - where the bar is LV_SYMBOL glyphs - the record said four
            # identical "???" and this checker passed them, because it only asked that a cell be a string.
            if c and set(c) == set("?"):
                bad.append("%s: a bar cell the record could not carry (%r)" % (name, c))
                break
        if bar:
            with_bar += 1
            cells += len(bar)
    for b in bad:
        print("check_bar: " + b)
    if bad:
        print("check_bar: %s: %d frame(s) have no usable bar record" % (board, len(bad)))
        return 1
    print("check_bar: %s: %d frames, %d with an action bar, %d cells in all" %
          (board, len(files), with_bar, cells))
    return 0


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    return main_dir(sys.argv[2], sys.argv[1])


def selftest():
    import tempfile
    cases = [
        ("no-field", {"budget": {"actions": 0}}, 1),
        ("no-bar", {"bar": []}, 0),
        ("cells", {"bar": ["REFRESH", "STOP"]}, 0),
        ("not-a-list", {"bar": "REFRESH"}, 1),
        ("bad-cell", {"bar": ["REFRESH", 3]}, 1),
        ("unreadable-cell", {"bar": ["???"]}, 1),
    ]
    bad = 0
    for name, rec, want in cases:
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, name + ".layout"), "w") as f:
                json.dump(rec, f)
            got = main_dir(d)
        if got != want:
            print("check_bar selftest: %s expected %d, got %d" % (name, want, got))
            bad += 1
    if bad:
        print("check_bar selftest: %d of %d case(s) wrong" % (bad, len(cases)))
        return 1
    print("check_bar selftest: %d of %d cases judged as they must be" % (len(cases), len(cases)))
    return 0


if __name__ == "__main__":
    if len(sys.argv) == 2 and sys.argv[1] == "--selftest":
        sys.exit(selftest())
    sys.exit(main())
