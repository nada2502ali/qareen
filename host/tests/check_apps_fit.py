#!/usr/bin/env python3
"""check_apps_fit - the pages the registry registers, against the table that holds them.

A9: the table was full at 24 and the twenty-fifth registration was refused with out of memory and
dropped. Nothing said so: the launcher drew the pages that fit, the scene list drew the scenes that
exist, and two scenes rendered a page that was not there. A capacity that is only discovered by
counting frames is a capacity nobody is watching.

This reads the two numbers where they are written rather than counting at run time, because the
failure is in the source: the registration list in apps_registry.c, and HB_MAX_APPS in hb_types.h.
A list longer than the table is a page that will not exist in the build, named here before it is
compiled.

Exit 0 when every registered page fits and the set says which page is next; 1 otherwise.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
REGISTRY = os.path.join(ROOT, "components/qareen/src/apps/apps_registry.c")
TYPES = os.path.join(ROOT, "components/qareen/src/core/hb_types.h")

REG = re.compile(r'^\s*note_refused\("([a-z0-9_]+)"', re.M)
CAP = re.compile(r'^#define\s+HB_MAX_APPS\s+(\d+)', re.M)


def main():
    for path in (REGISTRY, TYPES):
        if not os.path.exists(path):
            print("check_apps_fit: no %s (set QAREEN_ROOT)" % path)
            return 1
    ids = REG.findall(open(REGISTRY, encoding="utf-8").read())
    m = CAP.search(open(TYPES, encoding="utf-8").read())
    if not m:
        print("check_apps_fit: HB_MAX_APPS is not defined in %s, so there is no table to fit into" % TYPES)
        return 1
    cap = int(m.group(1))
    if not ids:
        print("check_apps_fit: no registration found in %s - an empty list is not a pass, it is a "
              "registry this check cannot vouch for" % REGISTRY)
        return 1
    if len(ids) > cap:
        over = ids[cap:]
        print("check_apps_fit: apps_registry.c registers %d pages and HB_MAX_APPS is %d - %s would not "
              "register, and a page that does not fit is a page that is not in the build"
              % (len(ids), cap, ", ".join("'%s'" % i for i in over)))
        return 1
    print("check_apps_fit: %d page(s) registered against a table of %d; %d slot(s) spare" % (len(ids), cap, cap - len(ids)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
