#!/usr/bin/env python3
"""Q830: a refusal page's sentence is the one its own code maps to.

Q827 was a page that told a person "something else is using it" when the real reason was a permission: the code the
page was handed and the sentence it drew were chosen in two different places, and the two disagreed on the glass while
each was defensible in code. This reads the frame records, which now carry both the code the refusal page explained and
the sentence that code maps to, and fails when the sentence on the glass is not that one.

WHAT IT CANNOT DO. It reads the record, not the pixels: a page that draws a sentence the record does not list is caught
by the copy gate's note rule and not here. And the resource case is allowed the composed form, because a resource
refusal names what is in use - "The radio, held by X, is in use. Close that application, then start this again." - which
is built from the holder's name rather than from the code alone.
"""
import glob
import json
import os
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.dirname(os.path.dirname(HERE))
# Q828: no default - see check_ui_copy.py. The directory has to be the one this run rendered into.
OUT = os.environ.get("HB_OUT_DIR", "")
RECORDS = sorted(glob.glob(os.path.join(OUT, "*.layout")) + glob.glob(os.path.join(OUT, "*", "*.layout")))
RESOURCE = -15   # HB_ERR_RESOURCE: the one code whose sentence carries a name from outside the table


def head():
    out = subprocess.run(["git", "-C", ROOT, "rev-parse", "--short", "HEAD"], capture_output=True, text=True)
    return out.stdout.strip() if out.returncode == 0 else ""


def main():
    if not OUT:
        print("check_refusal_reason: HB_OUT_DIR is not set - this check reads the frames one run wrote, and a default "
              "directory is another run's frames (Q828)")
        return 1
    if not RECORDS:
        print("NOT RUN: check_refusal_reason: no frame records under %s - the sweep that writes them did not run for "
              "this tree" % OUT)
        return 2
    # Item 46: which tree, and when. A directory that cannot say either is refused rather than read.
    import framedir
    framedir.describe_set(OUT)
    h = head()
    seen = dropped = 0
    bad = 0
    for path in RECORDS:
        try:
            d = json.load(open(path))
        except (OSError, ValueError):
            continue
        if h and not str(d.get("commit") or "").startswith(h):
            dropped += 1
            continue
        code = d.get("refusal_code")
        if not code:
            continue
        seen += 1
        want = d.get("refusal_expect") or ""
        texts = [t.get("t", "") for t in d.get("texts", [])] + \
                [r.get("t", "") for r in (d.get("rects") or []) if isinstance(r, dict)]
        if want in texts:
            continue
        if code == RESOURCE and any(" is in use." in t for t in texts):
            continue
        bad += 1
        scene = os.path.basename(path)[:-len(".layout")]
        print("check_refusal_reason: %s on %s explains code %d as %r - the sentence for that code is %r"
              % (scene, d.get("board", "?"), code, [t for t in texts if len(t) > 30][:1], want))
    print("check_refusal_reason: %d refusal frame(s) read, %d failing; %d record(s) from another tree dropped"
          % (seen, bad, dropped))
    if not seen:
        print("check_refusal_reason: no frame in %s carried a refusal code - nothing was measured" % OUT)
        return 1
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
