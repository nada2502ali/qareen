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
  (expected defaults to the short HEAD of the repo this script lives in, and then HEAD^ is accepted
   too - see Q436 below)

Q436: a frame is rendered before the commit it is evidence for, because the commit does not exist
while the pixels are being drawn. With the stamp checked against HEAD alone, the honest construction
(render, then commit, changing nothing else) failed its own check, and the tempting repair was to
stamp the frame with a commit it was not rendered from. So the default accepts the stamp when it
equals HEAD or HEAD^ and refuses anything else: HEAD^ is the parent the render was made on top of, and
a stamp copied from another tree is still refused because it is neither. An expected commit passed on
the command line is exact - the caller named the commit under test.
"""
import json
from collections import Counter
import re
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]

def main() -> int:
    if len(sys.argv) < 2:
        print("usage: check_frames.py <dir> [expected-commit]")
        return 2
    d = Path(sys.argv[1])
    explicit = len(sys.argv) > 2
    if explicit:
        want = sys.argv[2]
        accept = [want]
    else:
        accept = []
        for rev in ("HEAD", "HEAD^"):
            r = subprocess.run(["git", "-C", str(ROOT), "rev-parse", "--short", rev],
                               capture_output=True, text=True)
            if r.returncode == 0:
                accept.append(r.stdout.strip())
        want = accept[0]
    layouts = sorted(d.glob("*.layout"))
    # A sweep writes one directory per board under the render root. Before this, the gate that wires this
    # checker had to name each board, which is the kind of list that goes stale when a board is added; a
    # root that holds board directories is read as the set of them (19 Dec).
    boards = []
    if not layouts and d.is_dir():
        boards = sorted(sub for sub in d.iterdir() if sub.is_dir() and any(sub.glob("*.layout")))
        layouts = [p for sub in boards for p in sorted(sub.glob("*.layout"))]
    if not layouts:
        print(f"check_frames: no layout records in {d}")
        return 1
    if boards:
        print("check_frames: %d board director%s under %s" % (len(boards), "y" if len(boards) == 1 else "ies", d))
    # Item 46: the directory says which tree it is evidence about and when it was written.
    import framedir
    for sub in (boards or [d]):
        framedir.describe_set(str(sub))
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
        elif not any(a == got or a.startswith(got) or got.startswith(a) for a in accept):
            bad.append(f"{p.name}: rendered from {got}, offered for {' or '.join(accept)}")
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
    # D13: a sweep that died halfway used to pass, because this counted the frames it found and said "N frames, all
    # rendered from X" over whatever subset was there. The expected set is the one the tree commits: frames.sha256 names
    # every frame a full sweep draws, and the sweep records what it drew in .checked-frames beside the boards. The two
    # counts must agree - fewer is a sweep that stopped, and a frame on disk that the sweep did not record is a frame
    # nothing says was drawn.
    manifest = ROOT / "host/render/frames.sha256"
    listed = None
    for cand in (d / ".checked-frames", d.parent / ".checked-frames"):
        if cand.exists():
            listed = cand
            break
    if not manifest.exists():
        bad.append("frames.sha256 is missing, so the expected set is unknown")
    elif listed is None:
        bad.append(f"no .checked-frames beside {d} - nothing records what drew these frames, so a partial sweep "
                   f"cannot be told from a full one")
    else:
        # D33: two counts, compared to each other. One scene missing and another drawn twice passed, and a basename
        # recorded for one board was accepted for any board - the number was the whole comparison. The two sets are
        # compared now, as (board, scene) pairs, because the two files name a frame differently on purpose: the
        # manifest names the published frame (evidence/frames/<board>__<scene>__<state>__<boot>.ppm) and the sweep
        # records what it drew in its own output layout (<board>[-<state>]/<scene>.ppm). Comparing the raw strings
        # would report 520 missing and 520 extra on a perfect sweep, which is how a check gets switched off.
        want_lines = [l for l in manifest.read_text(encoding="utf-8").splitlines() if l.strip()]
        got_lines = [l for l in listed.read_text(encoding="utf-8").splitlines() if l.strip()]
        want_n, got_n = len(want_lines), len(got_lines)
        # The two files name a frame differently on purpose, so the comparison is on the (board, scene) name both can
        # produce - the D33 property is that a frame's NAME is compared, so one scene missing and another drawn twice
        # is caught, and a basename recorded for one board is not accepted for another:
        #   manifest  evidence/frames/<board>__<scene>__<state>__<boot>.ppm
        #             evidence/frames/<board>__<kind>__<scene>__<state>__<boot>.ppm   (a probe)
        #   recorded  <board>/<scene>.ppm        <board>-<state>/<scene>.ppm
        #             probes/<board>/<kind>/<state>/<scene>.ppm
        # Comparing the raw strings reported 520 missing and 520 extra on a perfect sweep, which is how a check gets
        # switched off; comparing only the counts is the defect this closes.
        STATES = ("verified", "absent", "unprovisioned", "provisioned-fixture")

        def manifest_key(line):
            tail = line.split("evidence/frames/", 1)[-1]
            parts = tail[:-4].split("__") if tail.endswith(".ppm") else tail.split("__")
            if len(parts) == 4:                       # <board>__<scene>__<state>__<boot>
                return (parts[0], parts[1])
            if len(parts) == 5:                       # <board>__<kind>__<scene>__<state>__<boot>
                return (parts[0], parts[1] + "/" + parts[2])
            if len(parts) == 6:                       # a probe with a sub-directory, or with its state in the middle
                if parts[2] in STATES:
                    return (parts[0], parts[1] + "/" + parts[3])
                return (parts[0], parts[1] + "/" + parts[2] + "/" + parts[3])
            return ("?", tail)

        def recorded_key(line):
            name = line.split()[-1] if len(line.split()) > 1 else line
            bits = name[:-4].split("/") if name.endswith(".ppm") else name.split("/")
            if len(bits) >= 4 and bits[0] == "probes":
                # The sweep's record names a probe by kind and scene; the state it ran in is either the path
                # component before the scene or not in the path at all. Probes are compared by name, and the plain
                # frames below carry the state, so a probe's two runs are held by their two manifest names.
                if len(bits) > 4 and bits[3] in STATES:
                    return (bits[1], bits[2] + "/" + bits[-1])
                return (bits[1], bits[2] + ("/" + bits[3] if len(bits) > 4 else "") + "/" + bits[-1])
            if len(bits) == 2:
                board = bits[0]
                for suffix in STATES:
                    if board.endswith("-" + suffix):
                        board = board[:-len(suffix) - 1]
                        break
                return (board, bits[1])
            return ("?", name)

        # Names, counted. A set of names cannot tell one run of a scene from two - a scene is drawn once per device
        # state, so (board, scene) appears as many times as the manifest names it - and a set of names with the state
        # taken from the recorded path is wrong, because the sweep's output directory does not follow the device state
        # (07-settings-refused is drawn unprovisioned and written under <board>/; the frame's own layout record says so).
        # So the multiset is compared: a name missing, a name drawn twice, and a name under the wrong board are all
        # differences here, which is the property D33 asks for without inventing a state the record does not carry.
        want_set = Counter(manifest_key(l) for l in want_lines)
        got_set = Counter(recorded_key(l) for l in got_lines)
        if got_set != want_set:
            missing = sorted((want_set - got_set).elements())
            extra = sorted((got_set - want_set).elements())
            bad.append(f"the sweep recorded {got_n} frame(s) and frames.sha256 names {want_n}: "
                       f"{len(missing)} missing ({', '.join('%s %s' % x for x in missing[:3])}"
                       f"{'...' if len(missing) > 3 else ''}), "
                       f"{len(extra)} the manifest does not name ({', '.join('%s %s' % x for x in extra[:3])}"
                       f"{'...' if len(extra) > 3 else ''})")
        # D33's remaining half: the record was compared against the manifest and never against the disk, so "3
        # recorded, 2 written" passed and the passing line read "3 recorded of 3 the manifest names". A record that
        # names a frame nobody wrote is a claim about a picture that does not exist - the same defect as a frame on
        # disk nothing recorded, in the other direction - so every recorded name is looked for as a file.
        on_disk = 0
        for line in got_lines:
            name = line.split()[-1] if len(line.split()) > 1 else line
            if not name.endswith(".ppm"):
                continue
            if (d.parent / name).is_file() or (d / name).is_file():
                on_disk += 1
            else:
                bad.append(f"{name}: the sweep recorded this frame and no file is there")
        recorded = {l.strip() for l in listed.read_text(encoding="utf-8").splitlines() if l.strip()}
        for sub in (boards or [d]):
            for ppm in sorted(sub.glob("*.ppm")):
                rel = ppm.relative_to(d.parent).as_posix() if boards else f"{d.name}/{ppm.name}"
                if rel not in recorded and ppm.name not in recorded:
                    bad.append(f"{rel}: a frame on disk that the sweep did not record")
    if bad:
        for b in bad:
            print(f"check_frames: {b}")
        return 1
    print(f"check_frames: {len(layouts)} frames, all rendered from {want}, {got_n if listed is not None else 0} "
          f"recorded, {on_disk if listed is not None else 0} of them on disk, of {want_n if manifest.exists() else 0} "
          f"the manifest names")
    return 0

if __name__ == "__main__":
    sys.exit(main())
