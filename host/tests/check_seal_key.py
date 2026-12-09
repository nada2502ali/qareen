#!/usr/bin/env python3
"""D134: the sealing test key must be impossible to ship, not merely unused.

The container's key is the eFuse HMAC key, and the host suite needs a key it can use. That key is the
one thing in this tree that must never reach a device image, so this checker does not ask whether the
device happens to use it - it asks whether the device build can reach it at all:

  1. hb_seal.c defines the test key only inside #if defined(HB_SEAL_TEST_KEY) - every line that names
     s_test_key sits under that guard, so a device build without the define has no key bytes to leak;
  2. the unguarded path in key_for returns HB_SEAL_ERR_KEY - the device build refuses rather than
     falling back to something;
  3. no device build input defines HB_SEAL_TEST_KEY: the component's CMakeLists, any sdkconfig.defaults,
     and any source file the component compiles;
  4. hb_seal.c is in the device source set, so the file being guarded is the file that ships; and
  5. the host suite declares the define, so the guarded path is exercised somewhere - a guard around
     code no test reaches would prove nothing either.

Each fact is required. A missing fact is a failure, and a run that finds no key array at all is a
failure too, because then nothing was measured.

Exit 0 when all five hold, 1 otherwise.
"""
import os
import re
import sys

ROOT = os.environ.get("QAREEN_ROOT", os.path.dirname(os.path.abspath(__file__)))
SEAL = os.path.join(ROOT, "components/qareen/src/core/hb_seal.c")
CMAKE = os.path.join(ROOT, "components/qareen/CMakeLists.txt")
SUITE = os.path.join(ROOT, "host/tests/test_seal.c")
DEFINE = "HB_SEAL_TEST_KEY"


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
    for p in (SEAL, CMAKE, SUITE):
        if not os.path.exists(p):
            print("check_seal_key: no %s (set QAREEN_ROOT)" % p)
            return 1
    fails, facts = 0, 0

    # 1. Every mention of the key array sits under the guard.
    lines = open(SEAL, encoding="utf-8", errors="replace").read().splitlines()
    gmap = guard_map(lines)
    key_lines = [i for i, ln in enumerate(lines) if "s_test_key" in ln and not ln.strip().startswith("*")]
    if not key_lines:
        print("check_seal_key: hb_seal.c names no s_test_key - nothing was measured")
        return 1
    facts += 1
    for i in key_lines:
        if not any(DEFINE in g for g in gmap[i]):
            fails += 1
            print("hb_seal.c:%d: s_test_key is reachable outside #if defined(%s) - a device build would "
                  "compile the test key in" % (i + 1, DEFINE))

    # 2. The unguarded path refuses.
    text = "\n".join(lines)
    m = re.search(r"static hb_seal_result_t key_for\(.*?\n\}", text, re.S)
    if not m:
        fails += 1
        print("hb_seal.c: no key_for() - the key choice is not where this check looks")
    else:
        facts += 1
        body = m.group(0)
        after = body.split("#else", 1)
        if len(after) != 2:
            fails += 1
            print("hb_seal.c: key_for() has no #else branch - there is no device path to check")
        elif "HB_SEAL_ERR_KEY" not in after[1]:
            fails += 1
            print("hb_seal.c: key_for()'s device branch does not return HB_SEAL_ERR_KEY")
        elif "s_test_key" in after[1]:
            fails += 1
            print("hb_seal.c: key_for()'s device branch names s_test_key")

    # 3. No device build input defines the flag.
    inputs = []
    for root, dirs, files in os.walk(os.path.join(ROOT, "components/qareen")):
        for f in files:
            if f == "CMakeLists.txt" or f.endswith(".cmake") or f.endswith(".c") or f.endswith(".h"):
                inputs.append(os.path.join(root, f))
    for f in sorted(os.listdir(ROOT)):
        if f.startswith("sdkconfig.defaults"):
            inputs.append(os.path.join(ROOT, f))
    if not inputs:
        fails += 1
        print("check_seal_key: no device build inputs found under components/qareen")
    else:
        facts += 1
        for p in inputs:
            body = open(p, encoding="utf-8", errors="replace").read()
            for n, ln in enumerate(body.splitlines(), 1):
                if DEFINE in ln and os.path.abspath(p) != os.path.abspath(SEAL):
                    fails += 1
                    print("%s:%d: a device build input names %s" % (os.path.relpath(p, ROOT), n, DEFINE))

    # 4. The guarded file is the file that ships.
    cmake = open(CMAKE, encoding="utf-8", errors="replace").read()
    if "src/core/hb_seal.c" not in cmake:
        fails += 1
        print("CMakeLists.txt: hb_seal.c is not in the device source set - the guard protects a file that "
              "does not ship, and nothing was measured")
    else:
        facts += 1

    # 5. The guarded path is exercised by the host suite.
    suite = open(SUITE, encoding="utf-8", errors="replace").read()
    defs = [ln for ln in suite.splitlines() if ln.startswith("// defines:")]
    if not defs or DEFINE not in defs[0] or "-D" not in defs[0]:
        fails += 1
        print("test_seal.c: the suite does not declare -D%s, so the test key path is never built" % DEFINE)
    else:
        facts += 1

    if fails:
        print("check_seal_key: %d failure(s) - the test key is reachable from the device build" % fails)
        return 1
    print("check_seal_key: %d facts hold - the test key is compiled only under %s, the device path refuses, "
          "no device build input defines it, the guarded file ships, and the suite exercises it"
          % (facts, DEFINE))
    return 0


if __name__ == "__main__":
    sys.exit(main())
