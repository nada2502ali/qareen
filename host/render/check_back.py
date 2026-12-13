#!/usr/bin/env python3
"""Item 10: one on-glass back control on every page, in the same place.

Usage: check_back.py <board> <dir>

The reference's pattern 6 is "one Back, always visible, always the same", and the tree's own framing
of it is clarity: one control, one place, no explanation needed. The record carries back:{count,where},
where count is the control visible through its ancestors in that frame - not a build-time count, which
described the init rather than the frame.

What this asserts: a frame the harness built inside an application ("shell":"app") has exactly one
back control, and every such frame on a board reports the same place. A frame of the launcher, the
boot scenes, the settings page or the capability list is counted and named rather than failed, because
a back control on the launcher has nothing to go back to. The kind comes from the harness that built
the frame, not from the page name: hb_ui_current_app() answers "home" for pages drawn inside an
application shell, so a checker reading the name would have skipped the refusal pages and the recon
page, which are application frames with a header.
"""
import glob
import json
import os
import sys


def main_dir(d, board=""):
    files = sorted(glob.glob(os.path.join(d, "*.layout")))
    if not files:
        print("check_back: %s: no frames in %s" % (board, d))
        return 1
    # Item 46: the directory says which tree it is evidence about and when it was written. Not in the selftest: its
    # cases are records written into a temporary directory that no renderer made, and the rule is about runs, not about
    # the checker's own fixtures.
    if not os.environ.get("HB_BACK_SELFTEST"):
        sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "tests"))
        import framedir
        framedir.describe(d)
    bad = []
    app = 0
    nonapp = 0
    places = {}
    for p in files:
        name = os.path.basename(p)
        with open(p) as f:
            d0 = json.load(f)
        back = d0.get("back")
        if not isinstance(back, dict) or "count" not in back or "where" not in back:
            bad.append("%s: no usable back field" % name)
            continue
        shell = d0.get("shell") or ""
        cnt = back["count"]
        if shell == "app":
            app += 1
            if cnt != 1:
                bad.append("%s: an application frame has %d back control(s)" % (name, cnt))
                continue
            declared = back.get("declared", "")
            if declared:
                # Amended: a page that draws the sheet's own page (BACK as its last row) declares where its one
                # back control is. The control must be exactly there. Zero, two, or a control somewhere the page
                # did not declare still fail, and a declared frame does not move the board's shell place.
                if back["where"] != declared:
                    bad.append("%s: the back control is at %r, the page declared %r" % (name, back["where"], declared))
                continue
            places[back["where"]] = places.get(back["where"], 0) + 1
        else:
            nonapp += 1
    if len(places) > 1:
        bad.append("the back control moves between places on one board: %s" % sorted(places))
    for b in bad:
        print("check_back: " + b)
    if bad:
        print("check_back: %s: %d frame(s) without one back control in one place" % (board, len(bad)))
        return 1
    place = list(places)[0] if places else "none"
    print("check_back: %s: %d app frames with one back control at %r, %d non-app frames"
          % (board, app, place, nonapp))
    return 0


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 2
    return main_dir(sys.argv[2], sys.argv[1])


def selftest():
    import tempfile
    cases = [
        ("no-field", {"shell": "app"}, 1),
        ("none-on-app", {"shell": "app", "back": {"count": 0, "where": ""}}, 1),
        ("two-on-app", {"shell": "app", "back": {"count": 2, "where": "header"}}, 1),
        ("good", {"shell": "app", "back": {"count": 1, "where": "header"}}, 0),
        ("declared-row-ok", {"shell": "app", "back": {"count": 1, "where": "row", "declared": "row"}}, 0),
        ("declared-row-two", {"shell": "app", "back": {"count": 2, "where": "row", "declared": "row"}}, 1),
        ("declared-row-none", {"shell": "app", "back": {"count": 0, "where": "", "declared": "row"}}, 1),
        ("declared-elsewhere", {"shell": "app", "back": {"count": 1, "where": "header", "declared": "row"}}, 1),
        ("launcher", {"shell": "launcher", "back": {"count": 0, "where": ""}}, 0),
        ("boot", {"shell": "boot", "back": {"count": 0, "where": ""}}, 0),
    ]
    bad = 0
    os.environ["HB_BACK_SELFTEST"] = "1"
    for name, rec, want in cases:
        with tempfile.TemporaryDirectory() as d:
            with open(os.path.join(d, name + ".layout"), "w") as f:
                json.dump(rec, f)
            got = main_dir(d)
        if got != want:
            print("check_back selftest: %s expected %d, got %d" % (name, want, got))
            bad += 1
    if bad:
        print("check_back selftest: %d of %d case(s) wrong" % (bad, len(cases)))
        return 1
    print("check_back selftest: %d of %d cases judged as they must be" % (len(cases), len(cases)))
    return 0


if __name__ == "__main__":
    if len(sys.argv) == 2 and sys.argv[1] == "--selftest":
        sys.exit(selftest())
    sys.exit(main())
