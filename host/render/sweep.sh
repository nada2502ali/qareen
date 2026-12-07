#!/bin/sh
# Every scene and every app, on every panel we claim, through the same rules.
# A sweep that is a loop in someone's shell history is a sweep that gets shortened
# when the afternoon is short; this one is a target, so the whole surface is
# checked or the run fails.
BOARDS="t-deck t-watch-s3 t-embed cardputer"
APPS="ble csi defense files gpio ir logs mission monitor nfc recon sensors settings subghz terminal wifi"
fail=0; n=0
for b in $BOARDS; do
  rm -f /tmp/hb-render/*.layout /tmp/hb-render/*.ppm
  HB_BOARD=$b HB_FAKE_APS=1 ./render >/dev/null 2>&1
  for f in /tmp/hb-render/*.layout; do
    [ -e "$f" ] || continue
    n=$((n+1))
    if ! python3 check_layout.py "$f" "${f%.layout}.ppm" > /tmp/chk.out 2>&1; then
      fail=$((fail+1)); echo "FAIL $b $(basename "$f")"; sed -n '2,4p' /tmp/chk.out
    fi
  done
  for a in $APPS; do
    HB_BOARD=$b HB_FAKE_APS=1 ./render app "$a" >/dev/null 2>&1
    n=$((n+1))
    if ! python3 check_layout.py /tmp/hb-render/app-$a.layout /tmp/hb-render/app-$a.ppm > /tmp/chk.out 2>&1; then
      fail=$((fail+1)); echo "FAIL $b app-$a"; sed -n '2,4p' /tmp/chk.out
    fi
  done
done
echo "sweep: $n frames, $fail failed"
[ $fail -eq 0 ]
