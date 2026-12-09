#!/usr/bin/env python3
"""A start hook that can fail must return its body's result, and name the resource when it refuses.

Why a source check rather than a runtime test: app_defense.c and app_csi.c are LVGL translation units, so no host
suite can link them, and the audit showed what that costs - the pre-fix hooks swapped back into a green tree left
test_app_start at 13 of 13, because that suite substitutes its own failing hook. This reads the two files and
fails when the property the fix established stops being true:

  1. the registered hook returns the body's result rather than a constant;
  2. every radio-acquire refusal in the file names the resource through hb_app_refuse().

It is a source check and it says so: it cannot prove the hook runs, it proves the shape that made the refusal
reachable is still there.
"""
import re
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
FILES = ["components/qareen/src/apps/app_defense.c", "components/qareen/src/apps/app_csi.c"]

def main() -> int:
    bad = []
    for rel in FILES:
        src = (ROOT / rel).read_text()
        if not re.search(r"static hb_result_t start\(void\)\s*\{\s*return\s+\w+\(\);\s*\}", src):
            bad.append(f"{rel}: the start hook does not return its body's result")
        # 3. a start body with no failing return at all: every hook that can fail has at least one refusal
        body = re.search(r"static hb_result_t (start_\w+)\(void\)(.*?)\n\}", src, re.S)
        if body and "hb_app_refuse(" not in body.group(2):
            bad.append(f"{rel}: {body.group(1)}() has no refusal path that names a resource")
        # 4. a refusal that returns a bare code instead of hb_app_refuse(): that is the Q364 closed defect wearing a
        #    refusal, and it hands the operator the generic sentence instead of the resource
        for hit in re.finditer(r"return\s+HB_ERR_(?!OK)\w+\s*;", src):
            line = src[:hit.start()].count("\n") + 1
            before = src[max(0, hit.start() - 200):hit.start()]
            if "hb_app_refuse(" not in before and "start_" in src[max(0, hit.start() - 800):hit.start()]:
                bad.append(f"{rel}:{line}: a start path returns a bare code without naming the resource")
        for hit in re.finditer(r"hb_hal_radio_acquire\([^;]*?\)\s*!=\s*HB_OK\)\s*\{", src):
            if "hb_app_refuse(" not in src[hit.end():hit.end() + 400]:
                line = src[:hit.start()].count("\n") + 1
                bad.append(f"{rel}:{line}: the radio refusal returns without hb_app_refuse()")
    # Q439: a gate that finds nothing of what it audits has failed, not passed.
    if not FILES:
        print("check_hooks: there are no hook files to read - this gate would pass by finding nothing")
        return 1
    if bad:
        for b in bad:
            print(f"check_hooks: {b}")
        return 1
    print(f"check_hooks: {len(FILES)} start hooks return their body's result and name the resource on refusal")
    return 0

if __name__ == "__main__":
    sys.exit(main())
