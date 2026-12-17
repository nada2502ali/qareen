#!/usr/bin/env python3
"""Q618: a navigation event that reaches a page and is swallowed must be named, not silent.

The class, in the owner's words: every input path, for every event, either acts, hands off, or refuses visibly. Nothing
gets swallowed. An event that arrives and does nothing is indistinguishable, on the glass, from a page that has nothing
to do, and the difference matters to the person holding the device.

What this checks, and the boundary of it, stated rather than implied: the navigation events only. NEXT and a detent are
the two events that move a person inside a page, so on every board that declares an input, pressing NEXT or turning one
detent has to move the body, step the focus, or turn the page - and a line that reads delivered=n/n with nothing moved,
nothing stepped and no page turn is an event the firmware took and threw away. ENTER and BACK are page-level actions
whose silence can be legitimate (a page with no action, a page that is the root), so they are measured and reported but
not failed here; a character on a page with no field is the same. Say what the check cannot see rather than let a green
verdict imply it saw everything.

The board set is the tree's own, from the manifests: a board added tomorrow is inside this check the day its manifest
lands. The exception file is host/tests/input_paths_debt.txt, and each line names scene@board, the event, the row that
will fix it and why it is silent today.

Usage: check_input_paths.py [root]
"""
import json
import os
import subprocess
import sys

ROOT = os.path.abspath(sys.argv[1] if len(sys.argv) > 1 else os.environ.get("QAREEN_ROOT") or
                       os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
MANIFESTS = os.path.join(ROOT, "components", "qareen", "boards", "manifests")
RENDER = os.path.join(ROOT, "host", "render")
# Q828: no default - see check_app_scope.py. The drive log has to be the one this run's render wrote.
OUT = os.environ.get("HB_OUT_DIR", "")
DRIVE = os.path.join(OUT, "drive.txt") if OUT else ""
DEBT = os.path.join(ROOT, "host", "tests", "input_paths_debt.txt")
SCENE = "90-body-handoff"
N = 5
# The two events that move a person inside a page, then the two that are reported only.
#
# "next" is the board's own forward step, not a raw NEXT key: the probe translates the name to what the board carries
# (a detent on a rotary board, the NEXT key on a keypad one), and a raw '\t' handed to an encoder board is an event no
# person on it can produce - the reader takes it and the encoder path has no case for it, so the line read
# "delivered 5/5, nothing" on t-embed, t-embed-cc1101 and t-display-s3 for a key those boards do not have. Q622's
# register row says the same for the serial board: its arrows carry both vocabularies, and a tab is a character.
NAV = [("next", "next"), ("detent", ">")]
REPORTED = [("press", "\n"), ("back", "\b")]


def boards():
    out = []
    for n in sorted(os.listdir(MANIFESTS)):
        if not n.endswith(".json"):
            continue
        with open(os.path.join(MANIFESTS, n)) as f:
            m = json.load(f)
        if int(str(m.get("width", "0"))) <= 0 or int(str(m.get("height", "0"))) <= 0:
            continue
        out.append(str(m.get("id", n[:-5])))
    return out


def debt():
    known, bad = {}, []
    if not os.path.isfile(DEBT):
        return known, bad
    for ln in open(DEBT):
        ln = ln.strip()
        if not ln or ln.startswith("#"):
            continue
        parts = [p.strip() for p in ln.split("|")]
        if len(parts) != 4 or "@" not in parts[0]:
            bad.append(ln)
            continue
        known[(parts[0], parts[1])] = parts[2:]
    return known, bad


def dirty():
    try:
        r = subprocess.run(["git", "-C", ROOT, "status", "--porcelain"], capture_output=True, text=True)
        return bool(r.stdout.strip())
    except Exception:
        return True


def drive(board, event, key):
    """One render, one line. The line is what the probe wrote, so the frame this reads is the frame it made."""
    env = dict(os.environ)
    env.update({"HB_BOARD": board, "HB_FAKE_APS": "1", "HB_DRIVE": str(N), "HB_DRIVE_KEY": key})
    if dirty():
        # Rule 23: the render refuses a dirty tree, and a check that cannot run on the tree it is testing is not a
        # check. The verdict says so rather than passing quietly.
        env["HB_ALLOW_DIRTY"] = "1"
    if os.path.exists(DRIVE):
        os.remove(DRIVE)
    subprocess.run([os.path.join(RENDER, "render")], cwd=RENDER, env=env,
                   capture_output=True, text=True, timeout=120)
    if not os.path.isfile(DRIVE):
        return None
    for ln in open(DRIVE):
        if "scene=" + SCENE in ln:
            f = {}
            for part in ln.strip().split("|"):
                if "=" in part:
                    k, v = part.split("=", 1)
                    f[k] = v
            return f
    return None


def main():
    known, bad = debt()
    swallowed, silent, ok = [], [], 0
    lines = []
    for board in boards():
        for event, key in NAV + REPORTED:
            f = drive(board, event, key)
            if f is None:
                lines.append("%s %-6s no line" % (board, event))
                continue
            delivered, asked = (f.get("delivered", "0/0").split("/") + ["0"])[:2]
            moved = int(f.get("moved", "0") or 0)
            stepped = int(f.get("stepped", "0") or 0)
            page = f.get("page", "no")
            what = f.get("what", "?")
            acted = moved > 0 or stepped > 0 or page == "yes"
            name = ("%s@%s" % (SCENE, board), event)
            if int(delivered) < int(asked):
                # The probe's own silence: the input never reached the reader on this board.
                silent.append((board, event, delivered, asked))
                continue
            if acted:
                ok += 1
                lines.append("%s %-6s acted   %s moved=%d stepped=%d" % (board, event, f.get("input", "?"), moved, stepped))
                continue
            if what.startswith("nothing") and (moved or stepped):
                # The line contradicts itself: it says nothing happened and the sequence says it did.
                swallowed.append((board, event, "the line says nothing and the sequence says %d moves, %d steps" % (moved, stepped), name))
                continue
            if event in dict(NAV):
                swallowed.append((board, event, "delivered %s/%s, %s, moved=0 stepped=0" % (delivered, asked, what), name))
            else:
                lines.append("%s %-6s silent  %s %s (reported, not failed: a page-level action may legitimately do nothing)"
                             % (board, event, f.get("input", "?"), what))
    unnamed = [s for s in swallowed if s[3] not in known]
    named = [s for s in swallowed if s[3] in known]
    for b, e, why, nm in swallowed:
        tag = "named" if nm in known else "FAIL"
        print("  %s swallowed: %s %s - %s" % (tag, b, e, why))
    for b, e, d, a in silent:
        print("  not delivered: %s %s - the reader took %s of %s" % (b, e, d, a))
    for ln in bad:
        print("  bad debt line: %s" % ln)
    still = [s[3] for s in swallowed]
    stale = [k for k in known if k not in still]
    for k in stale:
        print("  stale debt line: %s %s - it no longer swallows; remove the line" % (k[0], k[1]))
    missing = sum(1 for ln in lines if ln.endswith("no line"))
    if missing == len(lines):
        # Every event came back with no line at all: the render wrote no drive log where this check looked, which is
        # a check that saw nothing, not a tree with no navigation. It reported "0 acted, 0 swallowed" for that
        # (CI at 9ffc415a).
        if not OUT:
            print("check_input_paths: NOT RUN - HB_OUT_DIR is not set, so there is no directory this run rendered "
                  "into to read (Q828)")
            return 1
        print("check_input_paths: NOT RUN - the render wrote no drive log at %s, so this check saw no navigation "
              "events at all" % DRIVE)
        return 1
    print("check_input_paths: %d navigation events acted, %d swallowed and named, %d swallowed without a reason%s"
          % (ok, len(named), len(unnamed), ", dirty:true" if dirty() else ""))
    if unnamed or bad or stale:
        sys.exit(1)


if __name__ == "__main__":
    main()
