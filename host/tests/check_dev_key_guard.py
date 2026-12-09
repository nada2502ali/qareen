#!/usr/bin/env python3
"""Q89 closed: the shipped firmware carries no development key, and the device build refuses to compile
with one.

Two facts make that true, and both are structural:

  1. hb_keys.h defines the development PEMs only inside #ifdef HB_HOST_BUILD, so a device build
     never sees them; and
  2. hb_crypto.c carries an #error for the device build, inside #ifndef HB_HOST_BUILD, so a build
     that somehow defines a development key stops rather than shipping it.

This checker reads both files. Each fact is required; a missing fact is a failure, and a run that
finds no PEM define at all is a failure too, because then nothing was measured.

Exit 0 when both hold, 1 otherwise.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
KEYS = os.path.join(ROOT, "components/qareen/src/core/hb_keys.h")
CRYPTO = os.path.join(ROOT, "components/qareen/src/core/hb_crypto.c")


def guard_map(lines):
    """For each line, the stack of #if conditions open above it."""
    stack, out = [], []
    for ln in lines:
        s = ln.strip()
        if s.startswith("#if"):
            stack.append(s)
            out.append(list(stack))
        elif s.startswith("#endif"):
            out.append(list(stack))
            if stack:
                stack.pop()
        else:
            out.append(list(stack))
    return out


def main():
    for p in (KEYS, CRYPTO):
        if not os.path.exists(p):
            print("check_dev_key_guard: no %s (set QAREEN_ROOT)" % p)
            return 1
    fails = 0

    klines = open(KEYS, encoding="utf-8", errors="replace").read().splitlines()
    kmap = guard_map(klines)
    pems, outside = 0, 0
    for i, ln in enumerate(klines):
        if "_PEM \"" in ln and ln.strip().startswith("#define"):
            pems += 1
            if not any("HB_HOST_BUILD" in g for g in kmap[i]):
                outside += 1
            if not any("HB_HOST_BUILD" in g for g in kmap[i]):
                print("hb_keys.h:%d: a development PEM is defined outside #ifdef HB_HOST_BUILD - the "
                      "device build would compile it in" % (i + 1))
                fails += 1
    if pems == 0:
        print("hb_keys.h: no development PEM define found - nothing was measured")
        fails += 1
    else:
        print("hb_keys.h: %d development PEM define(s), %d outside #ifdef HB_HOST_BUILD" %
              (pems, outside))

    clines = open(CRYPTO, encoding="utf-8", errors="replace").read().splitlines()
    cmap = guard_map(clines)
    err = None
    for i, ln in enumerate(clines):
        if ln.strip().startswith("#error") and "development key" in ln:
            err = i
            break
    if err is None:
        print("hb_crypto.c: no #error for a development key in the device build - the guard that "
              "stops such a build is gone")
        fails += 1
    else:
        stack = cmap[err]
        if not any("ifndef HB_HOST_BUILD" in g for g in stack):
            print("hb_crypto.c:%d: the development-key #error is not inside #ifndef HB_HOST_BUILD - "
                  "the device build is not the build it guards" % (err + 1))
            fails += 1
        elif not any(re.match(r"#ifdef\s+HB_KEY_\w+_DEV_PEM", g) for g in stack):
            print("hb_crypto.c:%d: the #error is not keyed on a development PEM macro - a build that "
                  "defines one would not hit it" % (err + 1))
            fails += 1
        else:
            print("hb_crypto.c:%d: the development-key #error is inside #ifndef HB_HOST_BUILD and "
                  "keyed on the PEM macro" % (err + 1))
    print("check_dev_key_guard: %d failing" % fails)
    return 0 if fails == 0 else 1


if __name__ == "__main__":
    sys.exit(main())
