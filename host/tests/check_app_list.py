#!/usr/bin/env python3
"""Q303 closed: every surface that lists the apps asks the same question about them.

The launcher applied hb_caps_app_available() and the terminal's `apps` command did not, so the two answered
"which apps are on this device" differently - the terminal named `files` on a board whose launcher had already
dropped it, and the operator met "Storage is not mounted." one surface too late.

The rule is one line and it is checked mechanically: a surface - a file under src/ui or src/apps, the two places a
person reads a list - that enumerates the app registry (hb_app_count() or hb_app_at()) must also call
hb_caps_app_available(). The registry itself (hb_app.c defines the count and the lookup) and the component entry
(qareen.c launches one app at boot, it does not present a list) are not surfaces and are out of scope by that scope
rather than by a list of names. The harness is out of scope for the same reason: main_render.c dumps the registry
for the record.

Exit 0 when every enumerating file asks, 1 otherwise. A run that finds no enumerating file fails: nothing measured
is not a pass.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
SRC = os.path.join(ROOT, "components/qareen/src")
ENUM = re.compile(r"\bhb_app_(count|at)\s*\(")
ASK = re.compile(r"\bhb_caps_app_available\s*\(")


def main():
    if not os.path.isdir(SRC):
        print("check_app_list: no %s (set QAREEN_ROOT)" % SRC)
        return 1
    enumerating, missing = [], []
    roots = [os.path.join(SRC, "ui"), os.path.join(SRC, "apps")]
    for root in roots:
        for base, _dirs, files in os.walk(root):
            for f in files:
                if not f.endswith(".c"):
                    continue
                p = os.path.join(base, f)
                text = open(p, encoding="utf-8", errors="replace").read()
                if not ENUM.search(text):
                    continue
                enumerating.append(os.path.relpath(p, ROOT))
                if not ASK.search(text):
                    missing.append(os.path.relpath(p, ROOT))
    if not enumerating:
        print("check_app_list: no file under src/ui or src/apps enumerates the app registry - nothing was measured")
        return 1
    if missing:
        print("check_app_list: %d of %d enumerating file(s) list apps without asking whether the board can back them:"
              % (len(missing), len(enumerating)))
        for p in missing:
            print("  " + p)
        return 1
    print("check_app_list: %d enumerating file(s), every one asks hb_caps_app_available() - %s"
          % (len(enumerating), ", ".join(sorted(enumerating))))
    return 0


if __name__ == "__main__":
    sys.exit(main())
