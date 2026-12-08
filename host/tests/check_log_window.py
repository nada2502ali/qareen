#!/usr/bin/env python3
"""Q472: the log says what it keeps, and the page claims nothing more.

The log is the convenience stream, not the record: hb_evidence.c syncs (fsync at :273 and :416) and hb_log.c
has no sync call at all, so a power cut can lose the lines written since the last flush. The device may say
that; it may not print "persist: on", which no reading of the writer backs.

Two halves, both mechanical:

  1. hb_log.c carries a loss-window sentence in its own words - a comment line naming a power cut and what it
     can lose - and the same sentence appears in a document under docs/, so the code and the docs cannot drift
     apart without this check failing; and
  2. the Logs page carries no persistence claim: app_logs.c contains no "persist:" string.

Red at a7e2313 on both counts, which is the defect. Green when the sentence is in both places and the page
says what the log holds instead of claiming it persists.

Exit 0 when both halves hold, 1 otherwise.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
LOG = os.path.join(ROOT, "components/qareen/src/core/hb_log.c")
PAGE = os.path.join(ROOT, "components/qareen/src/apps/app_logs.c")
DOCS = os.path.join(ROOT, "docs")

WINDOW_WORDS = re.compile(r"power cut|power-cut|power loss|lose the lines|lost on a power|survive a power", re.I)


def main():
    for p in (LOG, PAGE):
        if not os.path.exists(p):
            print("check_log_window: no %s (set QAREEN_ROOT)" % p)
            return 1
    fails = 0

    # half 1: the sentence, in the code and in a document
    lines = open(LOG, encoding="utf-8", errors="replace").read().splitlines()
    window = [l.strip() for l in lines if WINDOW_WORDS.search(l)]
    if not window:
        print("hb_log.c: no loss-window sentence - nothing in the log states what a power cut can lose, so the "
              "page's persistence claim is the only statement the device makes")
        fails += 1
    else:
        sentence = window[0]
        core = re.sub(r"^/\*+|^//+|^\*+|\*+/$", "", sentence).strip()
        core = re.sub(r"\s+", " ", core)
        if len(core) < 30:
            print("hb_log.c: the loss-window sentence is too thin to state a window: %r" % core)
            fails += 1
        else:
            found = []
            for dirpath, _dirs, files in os.walk(DOCS):
                for fn in files:
                    if not fn.endswith(".md"):
                        continue
                    t = open(os.path.join(dirpath, fn), encoding="utf-8", errors="replace").read()
                    if core in re.sub(r"\s+", " ", t):
                        found.append(os.path.relpath(os.path.join(dirpath, fn), ROOT))
            if not found:
                print("hb_log.c: the loss-window sentence is not in any document under docs/ - the code and the "
                      "docs can drift apart, and the operator reads the docs")
                fails += 1
            else:
                print("hb_log.c: the loss-window sentence is in the code and in %s" % ", ".join(found))

    # half 2: the page
    page = open(PAGE, encoding="utf-8", errors="replace").read()
    claim = re.compile(r'"[^"\\n]*persist:', re.I)
    bad = []
    for i, l in enumerate(page.splitlines(), 1):
        st = l.strip()
        if st.startswith("*") or st.startswith("/*") or st.startswith("//"):
            continue
        if claim.search(l):
            bad.append((i, st[:90]))
    if bad:
        for i, txt in bad:
            print("app_logs.c:%d: the page still claims persistence - %s" % (i, txt))
        fails += 1
    else:
        print("app_logs.c: ok - the page carries no persistence claim")

    print("check_log_window: %d failing" % fails)
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
