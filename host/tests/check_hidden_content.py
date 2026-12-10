#!/usr/bin/env python3
"""Q597: a sentence that is not on the glass is not a sentence.

The frame record already carries the pixels a page hid below its own fold, because the harness measures what it drew.
This reads that number for every frame and refuses a page that hides content without saying so in one place a person
can read.

Two ways a frame may hide content, and only two:

  * the page is a list, and scrolling is what it is for - named in EXCEPTIONS with the reason;
  * the page hides it today and a row owns the fix - named in hidden_debt.txt with the row number, and the file can
    only shrink. A debt file that can grow is a place to put anything.

Everything else fails. The number matters: the mission page hid 251 px on a 240 px display, most of a screen of
content that no person has ever seen, and the sentences that explain the device were in it.
"""
import json
import os
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
FRAMES = os.environ.get("HB_FRAMES", "/tmp/hb-render")
DEBT = os.path.join(ROOT, "host", "tests", "hidden_debt.txt")

# Pages whose content continues by scrolling on purpose, with the reason it is the page's job.
MANIFEST = set()

EXCEPTIONS = {
    "files": "a file list: the page is the list, and the record carries the scroll offset it was drawn at",
    "logs": "the log viewer: the page is the log, and a viewer that fitted its content would not be a viewer",
    "monitor": "a live trace: the newest samples are what a person reads, and older ones leave the top",
    "csi": "a spectrum sweep: the trace is longer than the panel by design",
    "terminal": "a terminal: the scrollback is the page",
}


def debt():
    out = {}
    if not os.path.exists(DEBT):
        return out
    for ln in open(DEBT, encoding="utf-8"):
        ln = ln.strip()
        if not ln or ln.startswith("#"):
            continue
        parts = [p.strip() for p in ln.split("|")]
        if len(parts) >= 2:
            out[parts[0]] = parts
    return out


def manifest():
    path = os.path.join(FRAMES, "frames.txt")
    if not os.path.exists(path):
        return set()
    return {ln.strip() for ln in open(path, encoding="utf-8") if ln.strip()}


def main():
    if not os.path.isdir(FRAMES):
        sys.exit("check_hidden_content: NOT RUN - %s is missing (render the frames first)" % FRAMES)
    known = debt()
    global MANIFEST
    MANIFEST = manifest()
    problems, seen = [], set()
    frames = 0
    for name in sorted(os.listdir(FRAMES)):
        if not name.endswith(".layout"):
            continue
        path = os.path.join(FRAMES, name)
        try:
            d = json.load(open(path, encoding="utf-8"))
        except (ValueError, OSError):
            problems.append("%s: unreadable record" % name)
            continue
        frames += 1
        scene = name[:-len(".layout")]
        if MANIFEST and scene not in MANIFEST:
            continue    # a frame from a scene the harness no longer has; the directory is not cleared between runs
        hidden = d.get("hidden", 0)
        page = d.get("page", "")
        if hidden <= 0:
            continue
        if page in EXCEPTIONS:
            continue
        if scene in known:
            seen.add(scene)
            continue
        problems.append("%s: hides %d px of its own content on a %dx%d display (page '%s') and no row owns it"
                        % (scene, hidden, d.get("w", 0), d.get("h", 0), page))
    for scene in known:
        if scene not in seen:
            problems.append("%s: in hidden_debt.txt and no longer hiding content - remove the line, the file only shrinks"
                            % scene)
    if problems:
        for p in problems:
            print("  FAIL " + p)
        print("hidden content: %d frame(s), %d hiding without a reason" % (frames, len(problems)))
        return 1
    print("hidden content: %d frame(s); every page that hides content is a list that scrolls or a row that owns it (%d "
          "in the debt file)" % (frames, len(known)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
