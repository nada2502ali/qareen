#!/usr/bin/env python3
"""Q423 closed: the permissions surfaces say the mask is device-wide.

hb_perm holds one mask for the whole device and hb_gate_eval reads it for every effect, so a grant to one
application is a grant to all of them. The screen listed the bits as if each belonged to the app that asked for it.
Until the mask carries an owner, the screens have to say what it is; this reads the frame and requires the words on
both surfaces a person meets: the permissions card and the Settings page that shows the mask.
"""
import os
import re
import subprocess
import sys

ROOT = os.environ.get("QAREEN_ROOT", ".")
RENDER = os.path.join(ROOT, "host/render/render")
SCOPE = "One mask for the whole device"
APPLIES = "every app"
problems = []


def main():
    if not os.path.exists(RENDER):
        sys.exit("check_perm_scope: NOT RUN - %s is missing (build it first)" % RENDER)
    env = dict(os.environ)
    env["HB_ALLOW_DIRTY"] = "1"
    env["HB_BOARD"] = env.get("HB_BOARD", "t-embed-cc1101")
    env["HB_GEOM"] = "1"
    out = subprocess.run([RENDER, "app", "settings"], env=env, capture_output=True, text=True, timeout=120)
    text = out.stdout + out.stderr
    labels = re.findall(r'label [^"]*"([^"]*)"', text)
    if not labels:
        problems.append("the harness returned no labels for the settings page")
    if not any(SCOPE in l for l in labels):
        problems.append("the permissions card does not say the mask is device-wide")
    if not any(l.strip() == APPLIES for l in labels):
        problems.append("the Settings page does not say the grant applies to every app")
    if problems:
        print("check_perm_scope: %d violation(s)" % len(problems))
        for p in problems:
            print("  " + p)
        return 1
    print("check_perm_scope: %d labels read; both surfaces say the mask is device-wide" % len(labels))
    return 0


if __name__ == "__main__":
    sys.exit(main())
