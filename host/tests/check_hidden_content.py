#!/usr/bin/env python3
"""Q597: a sentence that is not on the glass is not a sentence.

The frame record already carries the pixels a page hid below its own fold, because the harness measures what it drew.
This reads that number for every frame and refuses a page that hides content without saying so in one place a person
can read.

"hidden" is the body's own overflow: content below the fold, reachable by scrolling the body. It is not lost, and a
list is right to do it. A page whose whole job is to say one thing is not. The mission page hides 348 px on the
170x320 boards and 251 px on the 320x240 one, and the sentences that explain the device are in it - a person opening
the page sees the badge and the first four rows, and has to know to scroll before the page tells them anything.

Two ways a frame may hide content, and only two:

  * the page is a list, and scrolling is what it is for - named in EXCEPTIONS with the reason;
  * the page hides it today and a row owns the fix - named in hidden_debt.txt as `scene@board | row | px | why`, where
    px is the most that page may hide on that board. Hiding more than the line allows fails, so the number cannot rot
    while the page gets worse; hiding less passes, because the row is still open and the fix is still owed. The list
    only shrinks: a line whose page no longer hides anything on that board is itself a failure.

Every board is checked, not just the last one rendered: the sweep clears the frame directory per board and runs this
inside that loop. A run outside the sweep reads whatever board is on disk and says so in its count.
"""
import json
import os
import sys

# Q610: without QAREEN_ROOT this reads "." and finds no manifests and no scroll_pages.txt, so every scrolling scene is
# reported as unnamed - a red produced by how the tool was invoked rather than by the tree. It refused to run that way
# once, by hand, and the false red was nearly believed. A checker that cannot find its own root says so and stops.
ROOT = os.environ.get("QAREEN_ROOT")
if not ROOT:
    print("check_hidden_content: QAREEN_ROOT is not set. Without it the manifests and host/tests/scroll_pages.txt are "
          "not found, and every scrolling page is reported as unnamed - a false red, not a finding. Run it as the gate "
          "does: QAREEN_ROOT=../.. python3 ../tests/check_hidden_content.py from host/render.")
    sys.exit(2)
if not os.path.isdir(os.path.join(ROOT, "components", "qareen", "boards", "manifests")):
    print("check_hidden_content: QAREEN_ROOT=%s has no components/qareen/boards/manifests - the root is wrong, so the "
          "board set would be empty and every frame would be checked against nothing. Refusing to run." % ROOT)
    sys.exit(2)
FRAMES = os.environ.get("HB_FRAMES", "/tmp/hb-render")
DEBT = os.path.join(ROOT, "host", "tests", "hidden_debt.txt")


def declared_input():
    """{board id: input kind} straight from the manifests, because that is what the firmware believes."""
    import json as _json
    out = {}
    d = os.path.join(ROOT, "components", "qareen", "boards", "manifests")
    try:
        names = os.listdir(d)
    except OSError:
        return out
    for n in names:
        if not n.endswith(".json"):
            continue
        try:
            with open(os.path.join(d, n)) as f:
                fields = _json.load(f)
        except (OSError, ValueError):
            continue
        bid = str(fields.get("id", "")).strip('"')
        out[bid] = str(fields.get("input", "")).strip('"')
    return out

# Pages whose content continues by scrolling on purpose, with the reason it is the page's job.
EXCEPTIONS = {
    "files": "a file list: the page is the list, and the record carries the scroll offset it was drawn at",
    "logs": "the log viewer: the page is the log, and a viewer that fitted its content would not be a viewer",
    "monitor": "a live trace: the newest samples are what a person reads, and older ones leave the top",
    "csi": "a spectrum sweep: the trace is longer than the panel by design",
    "terminal": "a terminal: the scrollback is the page",
}


def debt():
    """{scene@board: [scene, board, row, ceiling, why]} - a malformed line is a failure, not a silent skip."""
    out, bad = {}, []
    if not os.path.exists(DEBT):
        return out, bad
    for ln in open(DEBT, encoding="utf-8"):
        ln = ln.strip()
        if not ln or ln.startswith("#"):
            continue
        parts = [p.strip() for p in ln.split("|")]
        if len(parts) < 4 or "@" not in parts[0]:
            bad.append(ln)
            continue
        scene, board = parts[0].split("@", 1)
        out["%s@%s" % (scene, board)] = [scene, board, parts[2], parts[3]]
    return out, bad


def scroll_pages():
    """Q599: the pages that hide content by scrolling on purpose, one line per scene. A fact in the record, not a list
    of names a reader has to trust: the frame says body-scroll, and this says which pages may."""
    out = set()
    path = os.path.join(ROOT, "host", "tests", "scroll_pages.txt")
    if not os.path.exists(path):
        return out
    for ln in open(path, encoding="utf-8"):
        ln = ln.strip()
        if ln and not ln.startswith("#"):
            out.add(ln.split("|")[0].strip())
    return out


MIXED = []


def roots():
    """Every directory in the frame set. The sweep writes one directory per board now, so the set is all of them.

    A flat directory holding frames of its own is a set of one: the gate line renders into one, and a hand render does
    too. A flat directory holding frames *and* per-board subdirectories is two populations in one read - the stale
    directory the guard below was written for - so the flat frames are the set and MIXED says why the rest was left
    out, rather than reading five boards as if they were one board's pages.
    """
    if not os.path.isdir(FRAMES):
        return [FRAMES]
    names = sorted(os.listdir(FRAMES))
    subs = [os.path.join(FRAMES, n) for n in names
            if os.path.isdir(os.path.join(FRAMES, n)) and os.path.exists(os.path.join(FRAMES, n, "frames.txt"))]
    flat = any(n.endswith(".layout") for n in names)
    if flat and subs:
        MIXED.append("the frame directory holds a flat render beside %d per-board director%s (%s) - reading only the "
                     "flat frames; a set is one population or the other" %
                     (len(subs), "y" if len(subs) == 1 else "ies", ", ".join(os.path.basename(s) for s in subs)))
    if flat or not subs:
        return [FRAMES]
    return subs


def manifest():
    """The scenes this harness still has. The directory is not cleared between runs, so a frame from a scene that no
    longer exists can be on disk and must not be read as a page in the tree. Across a set, the union."""
    scenes = set()
    for root in roots():
        path = os.path.join(root, "frames.txt")
        if os.path.exists(path):
            scenes |= {ln.strip() for ln in open(path, encoding="utf-8") if ln.strip()}
    return scenes


def main():
    if not os.path.isdir(FRAMES):
        sys.exit("check_hidden_content: NOT RUN - %s is missing (render the frames first)" % FRAMES)
    INPUTS = declared_input()
    known, malformed = debt()
    scroll_named = scroll_pages()
    seen_scroll = set()
    scenes = manifest()
    problems = ["hidden_debt.txt line is not `scene@board | row | px | why`: " + ln for ln in malformed]
    seen, boards, frames = set(), set(), 0
    files = []
    for root in roots():
        for name in sorted(os.listdir(root)):
            if name.endswith(".layout"):
                files.append(os.path.join(root, name))
    # Q833: the head each frame set was drawn from, printed on every run. A directory from an older commit is not a
    # quieter version of this one's frames - it is evidence about another tree, and the reader has to be told.
    for root in roots():
        hp = os.path.join(root, "HEAD")
        # A directory with no HEAD file is evidence about no tree, and reading it anyway produced a false discrepancy on
        # 2026-12-13: fifty-six frames twelve hours old, read as this commit's, and every one of them "missing" a field
        # the renderer had been writing all along. A rule in a doc is read after the mistake; this is a refusal.
        if not os.path.exists(hp):
            sys.exit("check_hidden_content: NOT RUN - %s holds frames and no HEAD file, so it cannot say which tree they "
                     "were drawn from. A directory without a HEAD is evidence about no tree: render into it first, or "
                     "point HB_FRAMES at the directory a sweep wrote." % root)
        lines = open(hp, encoding="utf-8").read().strip().splitlines() or [""]
        head = lines[0].strip()
        # Q833's tail: the second line is the tree the frames were drawn in, and whether it was dirty. Three outcomes:
        # the same tree and clean is evidence; the same tree and dirty is allowed locally and refused in CI; a
        # different tree is evidence about another commit and is refused everywhere.
        tree, dirty = None, False
        for ln in lines[1:]:
            f = ln.split()
            if len(f) >= 2 and f[0] == "tree":
                tree = f[1]
                dirty = len(f) > 2 and f[2] == "dirty"
        if tree:
            try:
                import subprocess as _sp
                under = _sp.check_output(["git", "-C", ROOT, "rev-parse", "--short=12", "HEAD"], text=True).strip()
            except Exception:
                under = ""
            if under and tree != under:
                problems.append("%s: the frames were drawn in tree %s and this tree is %s - a frame is evidence about "
                                "one commit and no other" % (root, tree, under))
            elif dirty and os.environ.get("GITHUB_ACTIONS"):
                problems.append("%s: the frames were drawn in a dirty tree %s - a dirty frame is a local reading, not a "
                                "verdict, and this run is in CI" % (root, tree))
        print("check_hidden_content: frames in %s were drawn at %s" % (root, head))
    for path in files:
        name = os.path.basename(path)
        try:
            d = json.load(open(path, encoding="utf-8"))
        except (ValueError, OSError):
            problems.append("%s: unreadable record" % name)
            continue
        scene = name[:-len(".layout")]
        if scenes and scene not in scenes:
            continue    # a frame from a scene the harness no longer has
        frames += 1
        board = d.get("board", "")
        boards.add(board)
        hidden = d.get("hidden", 0)
        surface = d.get("hidden_surface")
        page = d.get("page", "")
        # Q833: the page-wide measurement, beside the body's own number and not instead of it. Two surfaces, and the
        # rule is two-part: overflow inside a region that scrolls is a fact to declare, proved by the drive the renderer
        # ran to reach the last label it clipped; overflow outside one is a defect and no declaration can cover it.
        plost = d.get("page_hidden_lost")
        pscroll = d.get("page_hidden_scroll")
        punproved = d.get("page_hidden_unproved")
        if plost is None or pscroll is None or punproved is None:
            problems.append("%s: the record carries no page-wide hidden measurement - a counter that reads only the app "
                            "body is blind to every page that is not an app page (Q833)" % scene)
        else:
            if plost > 0:
                problems.append("%s: %d px of the page's own content sits past the box with nothing that scrolls it "
                                "back, on a %dx%d display (page '%s')" % (scene, plost, d.get("w", 0), d.get("h", 0), page))
            if punproved > 0:
                problems.append("%s: %d label(s) were still cut after the region was driven to its last one - the drive "
                                "did not reach them, so they are lost (page '%s')" % (scene, punproved, page))
            if pscroll > 0:
                if scene not in scroll_named:
                    problems.append("%s: scrolls by %d px on %s and is not named in host/tests/scroll_pages.txt - a page "
                                    "that hides content behind a scroll has to be a fact in the record (page '%s')"
                                    % (scene, pscroll, board, page))
                else:
                    seen_scroll.add(scene)
        if surface is None:
            problems.append("%s: the record does not say which surface it measured - a count without a surface is a "
                            "number with no subject (Q599)" % scene)
            continue
        if hidden <= 0:
            continue
        if surface == "panel":
            problems.append("%s: %d px past the PANEL on a %dx%d display - a panel does not scroll, so this content "
                            "is gone, whatever row owns it (page '%s')"
                            % (scene, hidden, d.get("w", 0), d.get("h", 0), page))
            continue
        if surface == "body-scroll" and INPUTS.get(board) == "HB_INPUT_NONE":
            # Q600: a body that declares it scrolls, on a board whose manifest says it has no control surface, is
            # content nobody can reach. The surface is not the question here - the input is.
            key = "%s@%s" % (scene, board)
            if key in known:
                seen.add(key)
                try:
                    ceiling = int(known[key][2])
                except ValueError:
                    problems.append("%s: the pixel ceiling in hidden_debt.txt is not a number" % key)
                    continue
                if hidden > ceiling:
                    problems.append("%s: hides %d px and its row records a ceiling of %d" % (key, hidden, ceiling))
            else:
                problems.append("%s: scrolls by %d px on a board that declares no input, and no row owns it - the "
                                "content is unreachable until that board has a driver (Q600, Q606)" % (key, hidden))
            continue
        if surface == "body-scroll":
            if scene not in scroll_named:
                problems.append("%s: scrolls by %d px and is not named in host/tests/scroll_pages.txt - a scrolling "
                                "page has to be a fact in the record, not a silence (page '%s')"
                                % (scene, hidden, page))
            else:
                seen_scroll.add(scene)
            continue
        if surface != "body":
            problems.append("%s: hidden_surface is '%s', which is not one of panel, body or body-scroll" % (scene, surface))
            continue
        key = "%s@%s" % (scene, board)
        if key in known:
            seen.add(key)
            try:
                ceiling = int(known[key][2])
            except ValueError:
                problems.append("%s: the pixel ceiling in hidden_debt.txt is not a number" % key)
                continue
            if hidden > ceiling:
                problems.append("%s: hides %d px on a %dx%d display and its row records a ceiling of %d - the page "
                                "got worse than the line that owns it" % (key, hidden, d.get("w", 0), d.get("h", 0),
                                                                          ceiling))
            continue
        problems.append("%s: hides %d px of its own content on a %dx%d display (page '%s') and no row owns it"
                        % (key, hidden, d.get("w", 0), d.get("h", 0), page))
    for key in known:
        if known[key][1] in boards and key not in seen:
            problems.append("%s: in hidden_debt.txt and no longer hiding content on that board - remove the line, "
                            "the file only shrinks" % key)
    # A directory that holds two boards' frames was not written by one sweep, and a sweep writes one board at a time.
    # Reading it anyway would compare one board's frames against another board's ceilings - the failure this run hit,
    # where a manual render left one board's mission frames next to another board's, and the gate reported seven pages
    # hiding without a reason. Mixed frames are a stale directory, and a stale directory is not evidence.
    # A set of per-board directories is what the sweep writes now, and reading it is the point: each frame is compared
    # against its own board's ceilings, which the record carries. Only a single flat directory holding more than one
    # board is the stale-directory case this guard was written for.
    for m in MIXED:
        problems.insert(0, m)
    if len(boards) > 1 and len(roots()) == 1:
        problems.insert(0, "the frame directory holds %d boards (%s) - one sweep writes one board, so these frames are "
                           "leftovers; run the sweep or render one board" % (len(boards), ", ".join(sorted(boards))))
    if problems:
        for p in problems:
            print("  FAIL " + p)
        print("hidden content: %d frame(s) on %d board(s), %d hiding without a reason"
              % (frames, len(boards), len(problems)))
        return 1
    print("hidden content: %d frame(s) on %d board(s) (%s); every page that hides content is a list that scrolls or a "
          "row that owns it (%d in the debt file)" % (frames, len(boards), ", ".join(sorted(boards)) or "none",
                                                      len(known)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
