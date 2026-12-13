#!/usr/bin/env python3
"""Q629 (closed): the box's scope slot says scope, on every board.

The identity strip has two slots that mean different things: the scope chip says what the box
may touch, the state label says what it is doing now. The Wi-Fi lab filled both with its mode,
so a wide row drew "RX ONLY" twice and a narrow row drew it once, from a different slot. The
fix keeps one meaning per slot; this check is what keeps it that way.

It reads the frame record, not the pixels: every app page on every board, and the scope word
the box reports for its own slot. What that slot may say is read from the tree - the permission
names in hb_perm.c plus the one hand-written scope word the GPIO box uses - rather than copied
here, so a second vocabulary cannot grow in this file. It also states the other half of the rule
for the page that had the defect: the mode is drawn exactly once on every board.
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


def scope_vocabulary():
    """What the slot may say, read from the sources that produce it."""
    words = set()
    perm = os.path.join(ROOT, "components/qareen/src/core/hb_perm.c")
    src = open(perm, encoding="utf-8").read()
    for m in re.finditer(r'return\s+"([^"]+)"', src):
        words.add(m.group(1))
    # The hand-written scope words passed by apps. Read them off the call sites rather than
    # listing them here: a second list in a checker is a second owner of the same fact.
    apps = os.path.join(ROOT, "components/qareen/src/apps")
    for name in sorted(os.listdir(apps)):
        if not name.endswith(".c"):
            continue
        text = open(os.path.join(apps, name), encoding="utf-8").read()
        for m in re.finditer(r'hb_appbox_begin\([^,]+,\s*"([^"]+)"', text):
            words.add(m.group(1))
    return words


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
    vocab = scope_vocabulary()
    if not vocab:
        sys.exit("check_app_scope: NOT RUN - no scope vocabulary could be read from the tree")
    # Item 46: the directory says which tree it is evidence about and when it was written.
    import framedir
    framedir.describe_set(OUT)
    problems = []
    seen = 0
    for b in boards():
        for app in apps():
            env = dict(os.environ, HB_BOARD=b, HB_ALLOW_DIRTY="1", HB_FAKE_APS="1")
            subprocess.run([RENDER, "app", app], env=env, capture_output=True, text=True, timeout=180)
            path = os.path.join(OUT, "app-%s.layout" % app)
            # A page the render was asked for and wrote no record of is a failure, not a page to skip: skipping it is
            # how this check came to report "no frame carried a scope word" as if nothing were wrong with the tree.
            if not os.path.exists(path):
                problems.append("%s %s: the render wrote no layout record at %s" % (b, app, path))
                continue
            d = json.load(open(path, encoding="utf-8"))
            scope = (d.get("scope") or "").strip()
            if not scope:
                continue
            seen += 1
            if scope not in vocab:
                problems.append("%s %s: the scope slot says '%s', which is not a scope word the tree produces"
                                % (b, app, scope))
            texts = [t.get("t") or "" for t in d.get("texts", [])]
            if app == "wifi":
                n = sum(1 for t in texts if t == "RX ONLY")
                if n != 1:
                    problems.append("%s %s: the mode is drawn %d times, want exactly 1 - %r" % (b, app, n, texts))
    if seen == 0:
        print("check_app_scope: NOT RUN - %s holds no layout record carrying a scope word, so this check saw "
              "nothing" % OUT)
        return 1
    if problems:
        print("check_app_scope: %d violation(s) over %d scoped page(s)" % (len(problems), seen))
        for p in problems:
            print("  " + p)
        return 1
    print("check_app_scope: %d scoped page(s) over %d board(s); every scope word is one the tree produces, "
          "and the Wi-Fi lab states its mode once" % (seen, len(boards())))
    return 0


if __name__ == "__main__":
    sys.exit(main())
