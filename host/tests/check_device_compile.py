#!/usr/bin/env python3
"""Every source the device build compiles but the host build does not, through a compiler.

The host render build compiles a subset of components/qareen: src/net is excluded, the HAL
implementations are replaced by stubs, hb_display.c is filtered out. Those files were never
compiled by anything in this tree, so a change to them was reviewed by eye and by static
checkers and never by a compiler - hb_web.c was in that state until Q426. A file that has
never been through a compiler is a defect class on its own, so this gate compiles every one of
them with the device's own compiler and the device build's own flags.

It needs two things that are not in the repository, and it FAILS when either is missing
rather than passing by finding nothing:

  * the ESP-IDF xtensa compiler. QAREEN_IDF_CC names it; otherwise the newest
    ~/.espressif/tools/xtensa-esp-elf/*/xtensa-esp-elf/bin/xtensa-esp32s3-elf-gcc is used.
  * host/tests/device-flags.txt: the flags from a tree where `idf.py build` has run
    (build/esp-idf/qareen/CMakeFiles/__idf_qareen.dir/flags.make plus build/toolchain/cflags).
    It is committed so the flag set is reviewable; the paths inside name one machine's IDF
    checkout and are regenerated on another.

Exit 1 on any diagnostic, on a compiler that is missing, on a flags file that is missing, and
on a scan that finds no device-only source at all.
"""
import glob
import os
import re
import subprocess
import sys
import tempfile

ROOT = os.environ.get("QAREEN_ROOT", ".")
HERE = os.path.dirname(os.path.abspath(__file__))
MAKE = os.path.join(ROOT, "host/render/Makefile")
FLAGS = os.path.join(HERE, "device-flags.txt")
QAREEN = os.path.join(ROOT, "components/qareen")


def read_flags():
    """device-flags.txt holds KEY = value, and a value may run over several lines."""
    vals, key, buf = {}, None, []
    for line in open(FLAGS, encoding="utf-8").read().splitlines():
        m = re.match(r"^([A-Z_]+) = (.*)$", line)
        if m:
            if key:
                vals[key] = " ".join(buf)
            key, buf = m.group(1), [m.group(2)]
        elif key is not None and line.strip() and not line.startswith("#"):
            buf.append(line.strip())
    if key:
        vals[key] = " ".join(buf)
    return vals


def host_sources():
    """The .c files the host render build compiles, read from its own Makefile."""
    text = open(MAKE, encoding="utf-8").read()
    m = re.search(r"^SRC_HB := (.*?)(?=^SRC_[A-Z]+ :=|\Z)", text, re.M | re.S)
    if not m:
        return None
    body = m.group(1)
    found = set()
    for p in re.findall(r"\.\./\.\./components/qareen/[^\s\\]+\.c", body):
        found.add(os.path.normpath(os.path.join(ROOT, "host/render", p)))
    for pat in re.findall(r"\.\./\.\./components/qareen/[^\s\\]*\*\.c", body):
        for f in glob.glob(os.path.normpath(os.path.join(ROOT, "host/render", pat))):
            found.add(os.path.normpath(f))
    for p in re.findall(r"\.\./\.\./components/qareen/src/ui/hb_display\.c", body):
        found.discard(os.path.normpath(os.path.join(ROOT, "host/render", p)))
    return found


def find_cc():
    if os.environ.get("QAREEN_IDF_CC"):
        return os.environ["QAREEN_IDF_CC"]
    hits = sorted(glob.glob(os.path.expanduser(
        "~/.espressif/tools/xtensa-esp-elf/*/xtensa-esp-elf/bin/xtensa-esp32s3-elf-gcc")))
    return hits[-1] if hits else None


def main():
    for path in (MAKE, FLAGS):
        if not os.path.exists(path):
            print("check_device_compile: %s is missing - this gate would pass by compiling nothing" % path)
            return 1
    cc = find_cc()
    if not cc or not os.path.exists(cc):
        print("check_device_compile: no ESP-IDF compiler (QAREEN_IDF_CC unset and none under "
              "~/.espressif) - the device-only sources cannot be compiled, so this gate fails")
        return 1
    host = host_sources()
    if host is None:
        print("check_device_compile: could not read SRC_HB from %s" % MAKE)
        return 1
    every = []
    for dirpath, _d, files in os.walk(QAREEN):
        for fn in sorted(files):
            if fn.endswith(".c"):
                every.append(os.path.normpath(os.path.join(dirpath, fn)))
    device_only = sorted(p for p in every if p not in host)
    if not device_only:
        print("check_device_compile: no device-only source found - the scan looked at %s" % QAREEN)
        return 1
    f = read_flags()
    # The flags file holds a shell's spelling, so \" inside a -D is a quote for the compiler and not a
    # character to pass through. This list is handed to the compiler without a shell, so the escapes go.
    base = [t.replace('\\"', '"') for t in
            " ".join([f.get("C_DEFINES", ""), f.get("C_INCLUDES", ""), f.get("C_FLAGS", ""),
                      f.get("C_TARGET_FLAGS", "")]).split()]
    failures = []
    with tempfile.TemporaryDirectory() as tmp:
        for src in device_only:
            cmd = [cc] + base + ["-fsyntax-only", os.path.abspath(src)]
            r = subprocess.run(cmd, cwd=tmp, capture_output=True, text=True)
            if r.returncode != 0:
                first = [l for l in (r.stderr or "").splitlines() if "error" in l.lower()][:2]
                failures.append("%s: %s" % (os.path.relpath(src, ROOT),
                                            " | ".join(first) if first else "compiler exited %d" % r.returncode))
    for x in failures:
        print("  FAIL " + x)
    print("check_device_compile: %d device-only source(s), %d compiled by the host build, %d failed"
          % (len(device_only), len(every) - len(device_only), len(failures)))
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
