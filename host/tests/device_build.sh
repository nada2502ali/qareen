#!/bin/bash
# The device build, as docs/GATES.md documents it: the ESP-IDF environment, `idf.py -B build build`,
# exit 0 and no line containing "error:". That gate was documented and never run, which is why 31
# device-only sources had never been through a compiler; a documented gate with no result reads as
# coverage that does not exist, so when the environment is missing this one says NOT RUN and FAILS.
# A gate with no result is counted as a failure, not as a pass.
set -u
root=${QAREEN_ROOT:-../..}
idf=${QAREEN_IDF_PATH:-$HOME/esp-idf}
root=$(cd "$root" 2>/dev/null && pwd) || { echo "device-build: NOT RUN - no project at QAREEN_ROOT"; exit 1; }
if [ ! -f "$root/CMakeLists.txt" ]; then
    echo "device-build: NOT RUN - $root has no CMakeLists.txt, so it is not the project root;" \
         "this gate would pass by building nothing"
    exit 1
fi
if [ ! -f "$idf/export.sh" ]; then
    echo "device-build: NOT RUN - no ESP-IDF environment at $idf (set QAREEN_IDF_PATH);" \
         "a documented gate with no result is a failure, not a pass"
    exit 1
fi
# Which build this is, said in the output: the incremental run and the from-clean run are different claims, and a
# report that says "device build ok" without saying which one is how a tree that cannot configure passed all day.
if [ -d "$root/build" ]; then was_configured=1; else was_configured=0; fi
log=$(mktemp)
( cd "$root" && . "$idf/export.sh" >/dev/null 2>&1 && python3 "$root/host/tests/gen_build.py" --out "$root/build/esp-idf/qareen/gen" && HB_GEN_INCLUDE="$root/build/esp-idf/qareen/gen" idf.py -B build build ) > "$log" 2>&1
rc=$?
errs=$(grep -c "error:" "$log" 2>/dev/null || true)
if [ "$rc" -ne 0 ] || [ "$errs" != "0" ]; then
    echo "device-build: FAILED - idf.py build exit $rc, $errs line(s) containing error:"
    grep -n "error:" "$log" | head -10
    echo "device-build: the full log is at $log"
    exit 1
fi
bin="$root/build/qareen.bin"
size=$(wc -c < "$bin" 2>/dev/null || echo 0)
if [ "$was_configured" = 1 ]; then kind=incremental; else kind="from clean - no build directory when it started"; fi
echo "device-build: ok ($kind) - idf.py build exit 0, 0 error lines, build/qareen.bin $size bytes"
rm -f "$log"
