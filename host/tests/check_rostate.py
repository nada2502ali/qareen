#!/usr/bin/env python3
"""The case state's position depends on its value.

Condition 3 of the read-only decision: a person who reaches the case from another screen must not see it looking
healthy. A row in the identity block is below the fold on a 240 px panel, so the state has to be at the top of the
page when it is not healthy, on every board, and it must not be there at all when the case is healthy - otherwise the
row is decoration and a reader learns to skip it.

Two frames per board, one assertion each: with HB_EVIDENCE_READONLY=1 the row is on the page and every run of it is
visible; without it the row is absent. An empty board set fails, because a frame gate that renders nothing is the
joke it exists to prevent.
"""
import glob, json, os, pathlib, re, subprocess, sys, tempfile

HERE = pathlib.Path(__file__).resolve().parent
RENDER = HERE.parent / "render"
MANIFESTS = HERE.parents[1] / "components/qareen/boards/manifests"
ROW = "Case state"


def panels():
    out = []
    for m in sorted(MANIFESTS.glob("*.json")):
        txt = m.read_text()
        w = re.search(r'"width":\s*"(\d+)', txt)
        h = re.search(r'"height":\s*"(\d+)', txt)
        if w and h and int(w.group(1)) and int(h.group(1)):
            out.append((m.stem, int(w.group(1)), int(h.group(1))))
    return out


def frame(board, w, h, ro, nocase=False):
    with tempfile.TemporaryDirectory() as out:
        # HB_BOARD is what the render reads (hb_profile_by_id); BOARD_ID was the sweep's name for it and
        # the render never looked at it, so five boards were five sizes of one fallback profile.
        env = dict(os.environ, BOARD_ID=board, HB_BOARD=board, HB_OUT_DIR=out, HB_SIZE=f"{w}x{h}")
        if ro:
            env["HB_EVIDENCE_READONLY"] = "1"
        else:
            env.pop("HB_EVIDENCE_READONLY", None)
        if nocase:
            env["HB_EVIDENCE_NOCASE"] = "1"
        else:
            env.pop("HB_EVIDENCE_NOCASE", None)
        r = subprocess.run([str(RENDER / "render"), "mission"], env=env, capture_output=True, text=True)
        if r.returncode != 0:
            # The child's own sentence, verbatim, before anything of ours. This said only "the harness
            # refused to draw it (3)" while the binary had said it was older than a source it compiles -
            # a stale binary went unnoticed for a whole gate set because the checker summarised instead
            # of quoting. A checker that prints its guess where its child spoke is the same defect as a
            # frame that does not say which board it drew.
            said = [ln for ln in (r.stdout + r.stderr).splitlines() if ln.strip()]
            head = said[0] if said else "(the child printed nothing)"
            tail = said[-1] if len(said) > 1 else ""
            return None, (f"the harness exited {r.returncode}; it said: {head!r}"
                          + (f" ... {tail!r}" if tail else ""))
        files = glob.glob(out + "/*mission-center.layout")
        if not files:
            return None, "no mission-center layout was written"
        layout = json.load(open(files[0]))
        # The frame records the board it drew. Ask for cardputer and get a frame that says t-deck and the
        # board was never tested, however the count reads.
        drew = layout.get("board")
        if drew != board:
            return None, (f"asked for {board}, the frame records {drew!r} - this check did not draw the "
                          f"board it names")
        return layout, None


def main():
    boards = panels()
    if not boards:
        print("check_rostate: no board manifest declares a panel size - nothing to render")
        return 1
    bad, checked = 0, 0
    for board, w, h in boards:
        ro, err = frame(board, w, h, True)
        if err:
            print(f"check_rostate {board}: {err}")
            bad += 1
            continue
        runs = [t for t in ro["texts"] if t["t"] == ROW]
        if not runs:
            print(f"check_rostate {board}: an unhealthy case shows no {ROW} row at all")
            bad += 1
            continue
        hidden = [r for r in runs if not r.get("v")]
        if hidden:
            print(f"check_rostate {board}: {ROW} is on the page but below the fold at y {hidden[0]['y1']}..{hidden[0]['y2']}")
            bad += 1
            continue
        ok, err = frame(board, w, h, False)
        if err:
            print(f"check_rostate {board}: {err}")
            bad += 1
            continue
        if [t for t in ok["texts"] if t["t"] == ROW]:
            print(f"check_rostate {board}: a healthy case still carries a {ROW} row")
            bad += 1
            continue
        # The other state the case can be in, and the same rule: a device that has never been told which case this
        # is says so at the top of the page, above every identity row.
        none, err = frame(board, w, h, False, nocase=True)
        if err:
            print(f"check_rostate {board}: {err}")
            bad += 1
            continue
        notes = [t for t in none["texts"] if t["t"].startswith("No case has been opened")]
        if not notes:
            print(f"check_rostate {board}: a device with no case open says nothing about it")
            bad += 1
            continue
        if [t for t in notes if not t.get("v")]:
            print(f"check_rostate {board}: the no-case sentence is below the fold at y {notes[0]['y1']}")
            bad += 1
            continue
        checked += 1
        print(f"check_rostate {board}: read-only row at y {runs[0]['y1']}..{runs[0]['y2']} and the no-case sentence "
              f"at y {notes[0]['y1']}, both visible; neither when healthy")
    if not checked:
        print("check_rostate: no board was checked - an empty set is a failure")
        return 1
    print(f"check_rostate: {checked} of {len(boards)} boards")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
