#!/usr/bin/env bash
# Boot the built Qareen ESP32-S3 image in Espressif's QEMU (machine esp32s3).
#
# Needs: ESP-IDF 5.5.6 exported (for esptool), qemu-system-xtensa from
# `idf_tools.py install qemu-xtensa`, and a completed `idf.py build`.
# On a host whose qemu build is missing libslirp.so.0, put a copy on
# LD_LIBRARY_PATH; that is a host packaging gap, not a firmware one.
#
# Usage: ./run-qemu.sh [seconds]
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/.." && pwd)
BUILD=${BUILD:-$ROOT/build}
OUT=${OUT:-$HERE/out}
RUN_FOR=${1:-${RUN_FOR:-20}}
# qemu-xtensa installed by idf_tools is not on PATH by default; find it.
if [ -z "${QEMU_BIN:-}" ]; then
  if command -v qemu-system-xtensa >/dev/null 2>&1; then
    QEMU_BIN=$(command -v qemu-system-xtensa)
  else
    QEMU_BIN=$(ls -d "$HOME"/.espressif/tools/qemu-xtensa/*/qemu/bin/qemu-system-xtensa 2>/dev/null | head -1)
  fi
fi
if [ -z "${QEMU_BIN:-}" ] || [ ! -x "$QEMU_BIN" ]; then
  echo "qemu-system-xtensa not found: run \`python \$IDF_PATH/tools/idf_tools.py install qemu-xtensa\` or set QEMU_BIN" >&2
  exit 2
fi
FLASH_MB=${FLASH_MB:-16}

mkdir -p "$OUT"
IMG="$BUILD/qareen-flash-${FLASH_MB}mb.bin"

# Offsets come from build/flasher_args.json, never from prose.
python3 - "$BUILD" "$IMG" "$FLASH_MB" <<'PY'
import json, os, subprocess, sys
build, img, flash_mb = sys.argv[1], sys.argv[2], sys.argv[3]
args = json.load(open(os.path.join(build, "flasher_args.json")))
fs = args["flash_settings"]
cmd = [sys.executable, "-m", "esptool", "--chip", "esp32s3", "merge_bin",
       "-o", img, "--flash_mode", fs["flash_mode"],
       "--flash_freq", fs["flash_freq"], "--flash_size", fs["flash_size"]]
for off, name in sorted(args["flash_files"].items(), key=lambda kv: int(kv[0], 16)):
    cmd += [off, os.path.join(build, name)]
subprocess.run(cmd, check=True)
with open(img, "r+b") as f:          # pad to the full flash size
    f.truncate(int(flash_mb) * 1024 * 1024)
print("flash image:", img)
PY

LOG="$OUT/qemu-$(date +%Y%m%d-%H%M%S).log"
set +e
timeout "$RUN_FOR" "$QEMU_BIN" -nographic -machine esp32s3 \
    -drive "file=$IMG,if=mtd,format=raw" >"$LOG" 2>&1
rc=$?
set -e
echo "qemu rc=$rc (124 = still running when the timer expired, which is the healthy case)"
echo "log: $LOG"
grep -E 'PSRAM|Failed|abort|board .* profile|applications|disp:|qareen starting' "$LOG" | head -20 || true
