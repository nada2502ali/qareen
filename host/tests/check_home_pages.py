#!/usr/bin/env python3
"""Every admitted app is on a page of the launcher, on every board.

Q574: the launcher drew the tiles that fitted and stopped - four on a 240x135 panel, with the band
unable to scroll, the rail's press cleared, and a footer count that named the rest of the menu and
offered no way to reach it. Eleven admitted apps had no route. The fix pages the grid; this is the
checker that fails when it stops doing that, and it is the reason the fix is not a story.

Three things fail, and each is one of the ways the defect can come back:

1. the tiles drawn across every page are fewer than the menu holds, or more (a tile drawn twice);
2. pages * per_page < total, so some page has no room for a tile the menu has;
3. a footer count ("N MORE") with no key beside it, so the number describes something nobody can press.

The page a run draws is named by HB_HOME_PAGE, which exists only in the host build. A device starts
on page 0 and the MORE cell is the only thing that moves it.
"""
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(__file__).resolve().parents[2]
RENDER = ROOT / "host/render/render"
# safe-s3 is not here: the harness refuses it as an unknown board and the sweep skips it for the same reason.
BOARDS = ["cardputer", "t-deck", "t-embed", "t-embed-cc1101", "t-display-s3"]
LINE = re.compile(r"homepages page=(\d+) pages=(\d+) tiles=(\d+) total=(\d+) per_page=(\d+) more_key=(\S*)")


def run(board, page):
    env = dict(os.environ, HB_ALLOW_DIRTY="1", HB_BOARD=board, HB_HOME_PAGE=str(page))
    out = subprocess.run([str(RENDER), "homepages"], cwd=str(ROOT / "host/render"), env=env,
                         capture_output=True, text=True)
    m = LINE.search(out.stdout)
    if not m:
        raise SystemExit("check_home_pages: %s page %d printed no record: %s" %
                         (board, page, (out.stdout + out.stderr).strip()[-200:]))
    return {"page": int(m.group(1)), "pages": int(m.group(2)), "tiles": int(m.group(3)),
            "total": int(m.group(4)), "per_page": int(m.group(5)), "more_key": m.group(6)}


def problems(records):
    """The rules, over a board's pages. A record set that breaks any of them is what this returns."""
    bad = []
    first = records[0]
    drawn = sum(r["tiles"] for r in records)
    if drawn != first["total"]:
        bad.append("%d tile(s) drawn across %d page(s), the menu holds %d" % (drawn, len(records), first["total"]))
    if first["pages"] != len(records):
        bad.append("the launcher says %d page(s) and %d were rendered" % (first["pages"], len(records)))
    if first["pages"] * first["per_page"] < first["total"]:
        bad.append("%d page(s) x %d per page cannot hold %d" % (first["pages"], first["per_page"], first["total"]))
    for r in records:
        if r["total"] and r["tiles"] == 0:
            bad.append("page %d draws no tile while the menu holds %d" % (r["page"], r["total"]))
    if first["pages"] > 1 and not first["more_key"]:
        bad.append("the count carries no key: %d page(s) and nothing to press" % first["pages"])
    return bad


def main():
    if not RENDER.exists():
        print("check_home_pages: NOT RUN - no harness at %s (make -C host/render render)" % RENDER)
        return 1
    failures = 0
    checked = 0
    for board in BOARDS:
        first = run(board, 0)
        records = [first] + [run(board, p) for p in range(1, first["pages"])]
        bad = problems(records)
        checked += 1
        if bad:
            failures += 1
            print("check_home_pages: %s FAILED - %s" % (board, "; ".join(bad)))
        else:
            print("check_home_pages: %s ok - %d page(s), %d tiles, %d in the menu"
                  % (board, first["pages"], sum(r["tiles"] for r in records), first["total"]))
    if checked == 0:
        print("check_home_pages: FAILED - no board was rendered, and an empty set is not a pass")
        return 1
    print("check_home_pages: %d of %d boards ok" % (checked - failures, checked))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
