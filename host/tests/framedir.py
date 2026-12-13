#!/usr/bin/env python3
"""Item 46: a frame directory says which tree it came from and when it was written, or it is not read.

Four times in one night something existed and was not looked for where it lives: a sweep that drove one binary and
guarded another, a hand run that read a directory three hours old and reported another commit's frames as this one's,
and two frame readers that built their own directories and said nothing about either. The renderer writes a HEAD beside
frames.txt holding the commit its binary was built from and the tree the frames were drawn in; the time is NOT stamped
by the renderer, because its process clock is the harness's fake one and answered 1970 for a frame drawn this morning.
The file system's write time is the clock the harness does not own, so that is the time this module reports.

    import framedir
    head, when = framedir.describe(root)      # prints "frames in <root> were drawn at <head>, written <when>"

A directory with frames and no HEAD is refused: it cannot say which tree it is evidence about. A directory with a HEAD
and no frames is refused too, because there is no time to read. Both exits are NOT RUN sentences, not silent passes.
"""
import glob
import os
import sys
import time


def _not_run(msg):
    """A directory this run was supposed to have and does not: UNRUN, the same word and mechanism as a missing token.
    Exit 2 with NOT RUN in the words is what the runner reads as 'a capability this machine does not have'."""
    print("NOT RUN: " + msg)
    sys.exit(2)


def _refuse(msg):
    """A directory that exists and cannot say what it is: a defect in the run, so a failure and not a skip."""
    print(msg)
    sys.exit(1)


def handed(var="HB_OUT_DIR"):
    """The directory this run handed the check, or NOT RUN when it handed none.

    A reader has no default. A literal fallback names a directory some other run wrote, and a green read from it is a
    green for that run - the same defect this module exists to end, arriving through the check instead of the renderer.
    The runner sets HB_OUT_DIR per tree (host/tools/gates/run.py:run_out_dir); a person runs the gate command, which
    hands the reader the same variable.
    """
    d = os.environ.get(var)
    if not d:
        _not_run("%s is not set, so this check has not been handed the directory this run drew its frames in. A "
                 "directory named inside the check is another run's; run it the way the gate does, or set %s to the "
                 "directory a sweep wrote for this tree." % (var, var))
    return d


def describe(root):
    if not os.path.isdir(root):
        _not_run("%s does not exist - the run that writes it did not run for this tree" % root)
    hp = os.path.join(root, "HEAD")
    if not os.path.exists(hp):
        frames = glob.glob(os.path.join(root, "*.layout"))
        if not frames:
            _not_run("%s holds no frames - the run that writes it did not run for this tree" % root)
        _refuse("%s holds %d frame(s) and no HEAD file, so it cannot say which tree they were drawn from. A directory "
                "without a HEAD is evidence about no tree: render into it again, or point the reader at the directory a "
                "sweep wrote." % (root, len(frames)))
    lines = open(hp, encoding="utf-8").read().strip().splitlines() or [""]
    head = lines[0].strip()
    stamps = []
    for f in glob.glob(os.path.join(root, "*.layout")):
        try:
            stamps.append(os.path.getmtime(f))
        except OSError:
            pass
    if not stamps:
        _refuse("%s holds a HEAD and no frames, so there is no write time to read" % root)
    when = time.strftime("%Y-%m-%dT%H:%M:%S", time.localtime(max(stamps)))
    print("frames in %s were drawn at %s, written %s" % (root, head, when))
    return head, when


def describe_set(root):
    """A run's directory, flat or one per board: describe whichever it is, and return the heads it found."""
    subs = sorted(p for p in glob.glob(os.path.join(root, "*"))
                  if os.path.isdir(p) and os.path.exists(os.path.join(p, "HEAD")))
    if subs:
        return [describe(p) for p in subs]
    return [describe(root)]
