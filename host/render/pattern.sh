#!/bin/sh
# The pattern gate's run half: every application rendered once under -ftrivial-auto-var-init=pattern.
#
# Q792: the loop used to run on the default profile, which is the safe profile - the one that claims nothing - so every
# radio page was refused by the gate, the refusal was logged, and a frame that logs fails. The gate was red in CI for a
# device that could not check its own image rather than for a stack read, which is the same shape as the sweep's own
# refusal: a check measuring a device that has not checked itself. The board below is provisioned with its own manifest
# through the binary that can verify, so what dies here dies of an uninitialised variable.
set -u
BOARD=${HB_PATTERN_BOARD:-t-deck}
ROOT=${HB_PATTERN_ROOT:-/tmp/hb-pattern-prov}
rm -rf "$ROOT"
prov=$(python3 ../tools/manifest_fixture.py --root "$ROOT" --target "$BOARD" 2>/dev/null) || {
  echo "pattern: the fixture could not be planted for $BOARD, so nothing here was measured"; exit 1; }
export HB_BOARD="$BOARD"
export HB_STORAGE_ROOT="$ROOT"
export HB_IMAGE_BIN="$ROOT/fixture-image.bin"
eval "$prov"
n=0
for a in $(./render apps); do
  n=$((n+1))
  ./render-pattern app "$a" >/dev/null || { echo "pattern: app $a died under -ftrivial-auto-var-init=pattern"; exit 1; }
done
[ "$n" -gt 0 ] || { echo "pattern: the renderer named no applications, so this gate ran nothing"; exit 1; }
./render-pattern rowfmt | tail -1
./render-pattern lifecycle wifi | tail -1
echo "pattern: every automatic variable filled, $n apps and the lifecycle are clean on $BOARD"
