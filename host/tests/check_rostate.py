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
        env = dict(os.environ, BOARD_ID=board, HB_OUT_DIR=out, HB_SIZE=f"{w}x{h}")
        if ro:
            env["HB_EVIDENCE_READONLY"] = "1"
        else:
            env.pop("HB_EVIDENCE_READONLY", None)
        if nocase:
            env["HB_EVIDENCE_NOCASE"] = "1"
        else:
            env.pop("HB_EVIDENCE_NOCASE", None)
        # Q769: this asked for a scene called "mission" and got the whole sweep, because the render ignored the name. The
        # scene that writes the mission-centre frame is 04-mission-center, and a named scene now renders alone - so the
        # name has to be the scene's, not the app's.
        r = subprocess.run([str(RENDER / "render"), "04-mission-center"], env=env, capture_output=True, text=True)
        if r.returncode != 0:
            # The harness writes its refusal to stderr, so a reader of stdout got "(3): " and nothing after
            # it - the check reported that the board was refused and not one word of why, which is the shape
            # this register keeps recording: an instrument paraphrasing its child instead of printing what
            # the child said. Both streams now, stderr first.
            said = (r.stderr.strip() or r.stdout.strip() or "it said nothing on either stream")
            return None, f"the harness refused to draw it ({r.returncode}): {said[-400:]}"
        files = glob.glob(out + "/*mission-center.layout")
        if not files:
            return None, "no mission-center layout was written"
        # Item 46: the directory says which tree it is evidence about and when it was written.
        import framedir
        framedir.describe(out)
        return json.load(open(files[0])), None


def main():
    boards = panels()
    if not boards:
        print("check_rostate: no board manifest declares a panel size - nothing to render")
        return 1
    bad, checked, refused = 0, 0, 0
    for board, w, h in boards:
        ro, err = frame(board, w, h, True)
        if err:
            print(f"check_rostate {board}: {err}")
            bad += 1
            refused += 1
            continue
        # The record's texts list carries the container objects as well as the runs since 7bacbcd1 (the containment
        # rule needs them), so indexing every entry read the first container as a run and raised KeyError - a crash
        # pretending to be a result. The assertion is unchanged: every run of the row is on the page and visible.
        runs = [t for t in ro["texts"] if t.get("t") == ROW]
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
        if [t for t in ok["texts"] if t.get("t") == ROW]:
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
        notes = [t for t in none["texts"] if (t.get("t") or "").startswith("No case has been opened")]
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
    # Q709: three outcomes, three sentences. A checker that asked nothing, a checker whose child refused to answer,
    # and a checker that read every board are different facts, and "no board was checked - an empty set is a failure"
    # reported the first when it was the second. Every "N boards checked" number in the project passes through this
    # shape, so the refusal is named as a refusal, with the child's own sentence above it.
    if not checked and refused == len(boards):
        print(f"check_rostate: every board was asked and every one refused to answer ({refused} of {len(boards)}) - "
              "this is a refusal, not an empty set: the frames above say what each board said")
        return 1
    if not checked:
        print(f"check_rostate: no board was drawn - asked {len(boards)}, refused {refused}, drawn 0")
        return 1
    print(f"check_rostate: {checked} of {len(boards)} boards drawn, {refused} refused")
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
