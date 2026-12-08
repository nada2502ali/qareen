#!/usr/bin/env python3
"""A frame is evidence for one commit, and it has to say which.

The defect this exists for: a frame rendered one edit before the commit it was offered as proof of, sent because
nothing on the frame or beside it said otherwise. The harness writes the commit it rendered from into the layout
record (HB_COMMIT), and this refuses a frame whose record does not name the commit under test.

Q397: a frame drawn at a scroll offset also has to carry the sentence that says what that offset
proves - the page can be at the offset and its rows are whole there, not that a drag moves it. A
record with a page_scroll and no scroll_proves is a frame that will be read as evidence of a gesture.

Usage:
  python3 host/tests/check_frames.py <dir-with-layouts> [expected-commit]
  (expected defaults to the short HEAD of the repo this script lives in)
"""
import json
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

def main() -> int:
    if len(sys.argv) < 2:
        print("usage: check_frames.py <dir> [expected-commit]")
        return 2
    d = Path(sys.argv[1])
    if len(sys.argv) > 2:
        want = sys.argv[2]
    else:
        want = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "--short", "HEAD"],
                              capture_output=True, text=True, check=True).stdout.strip()
    layouts = sorted(d.glob("*.layout"))
    if not layouts:
        print(f"check_frames: no layout records in {d}")
        return 1
    bad = []
    for p in layouts:
        try:
            rec = json.loads(p.read_text())
        except Exception as e:
            bad.append(f"{p.name}: unreadable layout record ({e})")
            continue
        got = rec.get("commit")
        if not got or got == "unknown":
            bad.append(f"{p.name}: no commit recorded - this frame is evidence for nothing")
        elif got != want and not want.startswith(got):
            bad.append(f"{p.name}: rendered from {got}, offered for {want}")
        # Freshness: a record can name the right commit while the pixels came from a binary built before
        # the last edit. built_at is when the binary was linked, newest_src the newest source it compiles.
        built_at, newest_src = rec.get("built_at"), rec.get("newest_src")
        if not built_at or not newest_src:
            bad.append(f"{p.name}: no build time recorded - the picture's freshness is unproven")
        elif int(built_at) < int(newest_src):
            bad.append(f"{p.name}: binary built before a source it compiles - the pixels are older than the record")
        if rec.get("page_scroll") and not rec.get("scroll_proves"):
            bad.append(f"{p.name}: drawn at offset {rec.get('page_scroll')} with no sentence saying "
                       f"an offset is not a drag")
    if bad:
        for b in bad:
            print(f"check_frames: {b}")
        return 1
    print(f"check_frames: {len(layouts)} frames, all rendered from {want}")
    return 0

if __name__ == "__main__":
    sys.exit(main())
