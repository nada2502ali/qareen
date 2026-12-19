#!/usr/bin/env python3
"""Q629 (closed): the Wi-Fi lab states its mode once, on every board.

The identity strip had two slots that meant different things: the scope chip said what the page may touch, the
state label said what it is doing now. The Wi-Fi lab filled both with its mode, so a wide row drew "RX ONLY"
twice and a narrow row drew it once, from a different slot.

The scope slot was the box's own, and the box is gone (audit item 22): no page on the sheet carries a scope chip,
so the half of this check that read the slot's word retired with it, and the frame record's "scope" field is empty
on every page. What survives is the half that still has a subject - the mode drawn exactly once - and it is still
read from the frame record, not from pixels.
"""
import json
import os
import re
import subprocess
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
RENDER = os.path.join(ROOT, "host/render/render")
MANIFESTS = os.path.join(ROOT, "components/qareen/boards/manifests")
# Q828: no default. "/tmp/hb-render" is a directory some earlier run wrote, and a check that reads it reports on that
# run while looking like a check of this one. The gate names the directory it rendered into; a person running the
# checker by hand sets HB_OUT_DIR to the same one.
OUT = os.environ.get("HB_OUT_DIR", "")


def mode_words():
    """The words the Wi-Fi page draws for its mode, read from the page rather than copied here.

    Q629 was one meaning per slot; the slot is now the sheet's Mode row, whose word is mode_option()'s. A literal
    in this file would be a second owner of the page's words, and the retired "RX ONLY" is exactly how that goes
    wrong: it was the box's chip and no page on the sheet draws it.
    """
    src = open(os.path.join(ROOT, "components/qareen/src/apps/app_wifi.c"), encoding="utf-8").read()
    m = re.search(r"static const char \*mode_option\(void\)\s*\{([^\n]*)\}", src)
    if not m:
        return set()
    return set(re.findall(r'"([^"]+)"', m.group(1)))


def boards():
    if not os.path.isdir(MANIFESTS):
        return []
    return sorted(f[:-5] for f in os.listdir(MANIFESTS) if f.endswith(".json"))


def apps():
    env = dict(os.environ, HB_BOARD=boards()[0] if boards() else "t-deck", HB_ALLOW_DIRTY="1")
    out = subprocess.run([RENDER, "apps"], env=env, capture_output=True, text=True, timeout=120)
    return [a for a in out.stdout.split() if a]


def main():
    if not os.path.exists(RENDER):
        sys.exit("check_app_scope: NOT RUN - %s is missing (build it first)" % RENDER)
    if not OUT:
        sys.exit("check_app_scope: NOT RUN - HB_OUT_DIR is not set, so there is no directory this run rendered into "
                 "to read (Q828)")
    if not os.path.isdir(OUT):
        print("NOT RUN: check_app_scope: the frame directory %s does not exist - the sweep that writes it did not run "
              "for this tree" % OUT)
        sys.exit(2)
    # Item 46: the directory says which tree it is evidence about and when it was written.
    import framedir
    framedir.describe_set(OUT)
    words = mode_words()
    if not words:
        sys.exit("check_app_scope: NOT RUN - no mode word could be read from app_wifi.c")
    problems = []
    seen = 0
    for b in boards():
        for app in apps():
            env = dict(os.environ, HB_BOARD=b, HB_ALLOW_DIRTY="1", HB_FAKE_APS="1")
            subprocess.run([RENDER, "app", app], env=env, capture_output=True, text=True, timeout=180)
            path = os.path.join(OUT, "app-%s.layout" % app)
            # A page the render was asked for and wrote no record of is a failure, not a page to skip: skipping it is
            # how this check came to report "no frame carried a scope word" as if nothing were wrong with the tree,
            # and now that the scope word is gone from every frame the same skip would report nothing at all.
            if not os.path.exists(path):
                problems.append("%s %s: the render wrote no layout record at %s" % (b, app, path))
                continue
            d = json.load(open(path, encoding="utf-8"))
            seen += 1
            texts = [t.get("t") or "" for t in d.get("texts", [])]
            if app == "wifi":
                n = sum(1 for t in texts if t in words)
                if n != 1:
                    problems.append("%s %s: the mode is drawn %d times, want exactly 1 - %r" % (b, app, n, texts))
    if seen == 0:
        print("check_app_scope: NOT RUN - %s holds no layout record for any app, so this check saw "
              "nothing" % OUT)
        return 1
    if problems:
        print("check_app_scope: %d violation(s) over %d page(s)" % (len(problems), seen))
        for p in problems:
            print("  " + p)
        return 1
    print("check_app_scope: %d page(s) over %d board(s); the Wi-Fi lab states its mode once on every one"
          % (seen, len(boards())))
    return 0


if __name__ == "__main__":
    sys.exit(main())
