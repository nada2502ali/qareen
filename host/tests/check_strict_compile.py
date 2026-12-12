#!/usr/bin/env python3
"""Compile every host suite with the warnings the CI compiler turns into errors.

Q801 and Q803 were the same defect one day apart: a suite called a function that no header in scope
declared. gcc 11 warns about that; the compiler on the CI runner makes it an error, so the suite built
on the development box and the host job was red. Nothing local compiled the suites with those flags.

The flags live in host/tests/strict_flags.txt and this checker is the only reader. The CI host job runs
the gate set and the gate set runs this, so the two cannot drift apart without one file changing.

Coverage is printed on every run, in both directions, because a check that covers a third of its subject
and says nothing is the kind of green this project does not trust:
  - suites not swept are counted and listed: the ones that need a vendored lvgl or mbedtls archive;
  - flags this compiler does not know are named, so a class it cannot check is a stated gap and not a
    silent pass.

Exit 0 when every swept suite compiles, 1 when one does not, 2 when it cannot run at all.
"""
import os
import pathlib
import re
import subprocess
import sys

ROOT = pathlib.Path(os.environ.get("QAREEN_ROOT") or pathlib.Path(__file__).resolve().parents[2]).resolve()
TESTS = ROOT / "host/tests"
RENDER = ROOT / "host/render"
GEN = ROOT / "build/esp-idf/qareen/gen"
MBED_SRC = ROOT / "host/vendor/mbedtls"
MBED_BUILD = pathlib.Path("/tmp/hb-mbed-%s" % MBED_SRC.name)
MBED_LIB = MBED_BUILD / "library/libmbedcrypto.a"

INCS = [
    GEN,
    RENDER / "../port/include",
    ROOT / "components/qareen",
    ROOT / "components/qareen/src/core",
    ROOT / "components/qareen/src/ui",
    ROOT / "components/qareen/src/net",
    ROOT / "components/qareen/interfaces",
    ROOT / "components/qareen/boards",
]


def flags():
    """The strict flags, and the ones this compiler does not know."""
    text = (TESTS / "strict_flags.txt").read_text(encoding="utf-8")
    want = [l.strip() for l in text.splitlines() if l.strip() and not l.startswith("#")]
    known, unknown = [], []
    probe = pathlib.Path("/tmp/hb-strict-probe.c")
    probe.write_text("int main(void) { return 0; }\n", encoding="utf-8")
    for f in want:
        r = subprocess.run(["cc", f, "-c", str(probe), "-o", "/dev/null"], capture_output=True, text=True)
        (known if r.returncode == 0 else unknown).append(f)
    return known, unknown


def field(path, key):
    m = re.search(r"^// %s: (.*)$" % key, path.read_text(encoding="utf-8"), re.M)
    return m.group(1).strip() if m else ""


def main():
    if not (GEN / "hb_build.h").exists():
        print("check_strict_compile: NOT RUN - %s is absent, so the suites cannot be compiled the way the "
              "build compiles them" % (GEN / "hb_build.h"))
        return 2
    known, unknown = flags()
    if not known:
        print("check_strict_compile: no strict flag could be applied by this compiler, so nothing was checked")
        return 1
    suites = sorted(TESTS.glob("test_*.c"))
    if not suites:
        print("check_strict_compile: no suite found under %s" % TESTS)
        return 1
    swept, skipped, failed = [], [], []
    for t in suites:
        libs = field(t, "libs").split()
        # "mbedcrypto" is a vendored archive this sweep can link; "lvgl" is not swept here, and neither is a
        # suite that declares the crypto build, because both need a tree this check does not build.
        if "lvgl" in libs or "crypto" in libs:
            skipped.append("%s (%s)" % (t.name, " ".join(libs)))
            continue
        deps = field(t, "deps")
        if deps.startswith("(none"):
            deps = ""
        extra = []
        if "mbedcrypto" in libs:
            if not (MBED_SRC / "include/mbedtls/sha256.h").exists() or not MBED_LIB.exists():
                skipped.append("%s (mbedcrypto archive not built)" % t.name)
                continue
            extra = ["-I%s" % (MBED_BUILD / "include"), "-I%s" % (MBED_SRC / "include"), str(MBED_LIB)]
        # The archive goes after the sources: an archive listed before them leaves every symbol undefined,
        # and thirty-five suites "failing" that way would be this check lying about the tree rather than the
        # tree failing the check.
        link = [x for x in extra if x.endswith(".a")]
        incs = [x for x in extra if not x.endswith(".a")]
        cmd = (["cc", "-O1", "-g", "-Wall", "-Wextra", "-DHB_HOST_BUILD"]
               + (field(t, "defines").split() if field(t, "defines") else [])
               + ["-I%s" % i for i in INCS] + incs + known
               + ["-o", "/tmp/hb-strict-%s" % t.stem, str(t)]
               + [str((TESTS / d).resolve()) if not d.startswith("/") else d for d in deps.split()]
               + link)
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode == 0:
            swept.append(t.name)
        else:
            failed.append(t.name)
            for line in (r.stderr or r.stdout).splitlines()[:5]:
                print("check_strict_compile: %s" % line)
    print("check_strict_compile: %d suite(s) swept with %d flag(s) from strict_flags.txt, %d not swept "
          "(they need a vendored lvgl or mbedtls archive), %d failed"
          % (len(swept) + len(failed), len(known), len(skipped), len(failed)))
    if unknown:
        print("check_strict_compile: this compiler does not know %s, so that class is not checked here and "
              "the CI compiler is the only place it is enforced" % ", ".join(unknown))
    if skipped:
        print("check_strict_compile: not swept: %s" % ", ".join(skipped))
    if failed:
        print("check_strict_compile: does not compile under the CI compiler's rules: %s" % ", ".join(failed))
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
