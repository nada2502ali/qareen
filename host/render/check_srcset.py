#!/usr/bin/env python3
"""Fail when the host build compiles a different source set than the device build.

The warn gate is only worth what it can see. hb_sys.c was missing from SRC_HB, so
its format-truncation never compiled on the host and the gate passed while the
device build carried the risk. A hand-maintained list will be wrong again, so this
check derives the device set from components/qareen/CMakeLists.txt and compares it
with what the host build actually compiles.

A device source that cannot compile on the host is listed in host-excluded.txt with
the reason. A new source is neither compiled nor excluded: this check fails until
someone decides which it is.
"""
import re, subprocess, sys, pathlib

ROOT = pathlib.Path(__file__).resolve().parents[2]
CMAKE = ROOT / "components/qareen/CMakeLists.txt"
EXCL = pathlib.Path(__file__).resolve().parent / "host-excluded.txt"

def device_set():
    text = CMAKE.read_text()
    m = re.search(r"SRCS(.*?)INCLUDE_DIRS", text, re.S)
    if not m:
        sys.exit("check_srcset: no SRCS block in CMakeLists.txt")
    return {s for s in re.findall(r'"([^"]+\.c)"', m.group(1))}

def host_set():
    out = subprocess.run(["make", "-s", "print-src"], cwd=ROOT / "host/render",
                         capture_output=True, text=True, check=True).stdout
    pre = "../../components/qareen/"
    return {l.strip()[len(pre):] for l in out.split() if l.strip().startswith(pre)}

def excluded():
    if not EXCL.exists():
        return {}
    rows = {}
    for line in EXCL.read_text().splitlines():
        line = line.strip()
        if not line or line.startswith("#"):
            continue
        path, _, why = line.partition("  ")
        path, why = path.strip(), why.strip()
        # A path with no reason is not a decision, it is a hole with a filename.
        # The check used to accept it and then report "N excluded with a reason",
        # which counted lines rather than reasons (Q84).
        if not why:
            sys.exit(f"check_srcset: {path} is excluded with no reason; say what covers it")
        rows[path] = why
    return rows

dev, host, exc = device_set(), host_set(), excluded()

# A row that names a source the host build now compiles is a hole claimed that is not there: it
# says something other than the compiler covers this file, and a reader counting exclusions reads
# it as coverage. Q285: hb_lock.c's row said "needs ESP-IDF (esp_* headers or NVS)" while hb_sys.c
# needed the same header and solved it with a five-line host guard, so the row outlived its reason
# and kept the file out of every host gate.
stale = sorted(set(exc) & host)
if stale:
    print("check_srcset: these sources are excluded and compiled - the exclusion is stale")
    for p in stale:
        print(f"  {p}  ({exc[p]})")
    sys.exit(1)
missing = sorted(dev - host - set(exc))
extra = sorted(host - dev)
if missing or extra:
    print("check_srcset: the host build and the device build disagree")
    for p in missing:
        print(f"  device only, not compiled and not excluded: {p}")
    for p in extra:
        print(f"  host only, not in the device build: {p}")
    sys.exit(1)
# The list is printed with its reasons on every run, not only counted: an exclusion is a hole in the
# build gate, and a hole that grows quietly is what this line exists to stop. The rule below is a speed
# bump, not a proof - no regex reads intent - but it forces each sentence to name the binary the module
# is not part of, so a reader judges the reason rather than the count.
for path in sorted(exc):
    if "not in the host build" not in exc[path]:
        sys.exit(f"check_srcset: {path} is excluded without naming the binary it is not part of; "
                 f"say 'not in the host build' and why")
print(f"srclist: {len(host)} sources compile on the host, {len(dev)} in the device build, "
      f"{len(exc)} excluded from the host build:")
for path in sorted(exc):
    print(f"  {path}  ({exc[path]})")
