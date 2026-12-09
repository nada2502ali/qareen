#!/usr/bin/env python3
"""Q198 closed: no two result codes share a number.

A result code that collides with another is two different failures wearing one value: the surface picks a
sentence for the number and the operator is told the wrong thing about the wrong failure. The row was filed
on the third collision in the error space; the fix separated them, and this is the rule that keeps them apart.

It reads the HB_ERR_* enum in hb_types.h, takes every explicitly assigned value, and fails on any value
used twice, naming both codes. A parse that finds fewer than ten codes is a failure: it means the enum
changed shape and nothing was measured.

Exit 0 when every value is used once, 1 otherwise.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "components/qareen/src/core/hb_types.h")


def main():
    if not os.path.exists(SRC):
        print("check_result_codes: no %s (set QAREEN_ROOT)" % SRC)
        return 1
    text = open(SRC, encoding="utf-8", errors="replace").read()
    pairs = [(m.group(1), int(m.group(2)))
             for m in re.finditer(r"\b(HB_ERR_[A-Z0-9_]+)\s*=\s*(-?\d+)", text)]
    if len(pairs) < 10:
        print("check_result_codes: %d code(s) with an explicit value in hb_types.h - nothing was measured"
              % len(pairs))
        return 1
    by_value = {}
    for name, v in pairs:
        by_value.setdefault(v, []).append(name)
    dup = {v: names for v, names in by_value.items() if len(names) > 1}
    for v in sorted(dup):
        print("hb_types.h: %s share the value %d - two failures wearing one number, so the surface says one "
              "of them to an operator who hit the other" % (" and ".join(dup[v]), v))
    print("check_result_codes: %d code(s), %d distinct value(s), %d collision(s)"
          % (len(pairs), len(by_value), len(dup)))
    return 0 if not dup else 1


if __name__ == "__main__":
    sys.exit(main())
