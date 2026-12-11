#!/bin/sh
# Q537: every app page's action bar, on every board we claim.
#
# hb_app_bar_check() measures a bar's buttons against the bar and records the overflow; the harness refuses a frame
# where it is not zero. That rule was worth nothing while it was called from one app: the check ran on the mission
# page and on no other, so a bar too wide for its panel shipped on four boards and no gate could see it. The sweep
# renders every app on every board and does catch it, but the sweep is not in the set a push runs, so the rule that
# exists to keep a page drawable was checked only when somebody remembered.
#
# This is that rule as a gate: every app in the renderer's own table, on every board with a panel size, through the
# same code path the sweep uses. A page the harness refuses is a failure here, and the count carries its denominator
# and its skips, because "0 refused" from a run that rendered nothing is the defect this file exists to end.
set -u
cd "$(dirname "$0")" || exit 1
BOARDS=$(cd ../../components/qareen/boards/manifests && ls *.json 2>/dev/null | sed 's/\.json$//' | sort | tr '\n' ' ')
[ -n "$(printf '%s' "$BOARDS" | tr -d ' ')" ] || { echo "bars: no board manifests found - an empty board list is not a pass"; exit 1; }
APPS=$(./render apps 2>/tmp/hb-bars-apps.err); rc=$?
if [ "$rc" -ne 0 ] || [ -z "$APPS" ]; then
    echo "bars: the renderer could not list its apps (exit $rc), so no page was measured"
    sed -n '1,3p' /tmp/hb-bars-apps.err
    exit 1
fi
prov_root=/tmp/hb-bars-provisioned
rm -rf "$prov_root"
out=/tmp/hb-bars-gate
rm -rf "$out"; mkdir -p "$out"
pages=0; refused=0; skipped=""; expected=0; prov_refused=0; prov_pages=0
for b in $BOARDS; do
    man=../../components/qareen/boards/manifests/$b.json
    # Q766: the manifest names the board it was signed for, so the fixture is planted per board - one root for all boards
    # refused four of them as "manifest names another device", which was the gate reading the fixture's board, not the page.
    prov_env=$(python3 ../tools/manifest_fixture.py --root "$prov_root-$b" --target "$b" 2>/dev/null) || {
        echo "bars: the fixture could not be planted for $b, so the provisioned state was never drawn"; exit 1; }
    ( eval "$prov_env" )
    if ! grep -qE '"width": *"[1-9]' "$man" 2>/dev/null || ! grep -qE '"height": *"[1-9]' "$man" 2>/dev/null; then
        echo "bars: skipped $b - its manifest declares no panel size, so it has no page to measure"
        skipped="$skipped $b"
        continue
    fi
    for a in $APPS; do
        pages=$((pages + 1))
        # Q762/Q763: two states, and each frame's record names the one it drew.
        # Unprovisioned: a page may refuse because the device could not check the image it booted, and that refusal is
        # the frame a device in that state really shows. Any other refusal is a failure.
        if ! err=$(HB_FRAME_STATE=unprovisioned HB_BOARD=$b HB_FAKE_APS=1 HB_OUT_DIR=$out/$b-$a ./render app "$a" 2>&1 >/dev/null); then
            last=$(printf '%s\n' "$err" | grep -v '^[[:space:]]*$' | tail -1)
            # Q777: the expected refusal is looked for in the whole of what the render said, not in one line of it. The
            # page logs its own line first and the gate logs the reason second, so a match on the first line read a
            # correct refusal as a defect - and a match on the last line missed it the moment the page's line moved.
            case "$err" in
                *"could not check the image it booted"*) expected=$((expected + 1)) ;;
                *) refused=$((refused + 1)); printf 'FAIL %s app %s (unprovisioned): %s\n' "$b" "$a" "$last" ;;
            esac
        fi
        # Provisioned: the same page with a manifest and a key the store holds, through the binary that can verify.
        if [ -x ./render-crypto ]; then
            prov_pages=$((prov_pages + 1))
            if ! perr=$(HB_FRAME_STATE=provisioned-fixture HB_STORAGE_ROOT=$prov_root-$b HB_IMAGE_BIN=$prov_root-$b/fixture-image.bin \
                        HB_FIXTURE_TRUST_PEM=$prov_root-$b/fixture-key.pub.pem HB_FIXTURE_TRUST_FP=$(printf '%s' "$prov_env" | sed -n 's/^HB_FIXTURE_TRUST_FP=//p') HB_FIXTURE_TRUST_ID=$(printf '%s' "$prov_env" | sed -n 's/^HB_FIXTURE_TRUST_ID=//p') \
                        HB_BOARD=$b HB_FAKE_APS=1 HB_OUT_DIR=$out/$b-$a-provisioned ./render-crypto app "$a" 2>&1 >/dev/null); then
                prov_refused=$((prov_refused + 1))
                printf 'FAIL %s app %s (provisioned): %s\n' "$b" "$a" "$(printf '%s\n' "$perr" | grep -v '^[[:space:]]*$' | tail -1)"
            fi
        fi
    done
done
if [ "$pages" -eq 0 ]; then
    echo "bars: 0 pages measured - an empty set is not a pass"
    exit 1
fi
ns=$(printf '%s' "$skipped" | wc -w)
if [ "$prov_pages" -eq 0 ]; then
    echo "bars: no provisioned pages measured - the crypto binary was not built, so the verified state was never drawn"
    exit 1
fi
if [ "$refused" -ne 0 ] || [ "$prov_refused" -ne 0 ]; then
    printf 'bars: %d of %d pages refused unprovisioned, %d refused provisioned (of %d), %d expected refusals in the unprovisioned state (device could not check its image), %d skipped:%s\n' "$refused" "$pages" "$prov_refused" "$prov_pages" "$expected" "$ns" "${skipped:- none}"
    exit 1
fi
printf 'bars: %d pages on %d boards, 0 refused, %d skipped:%s\n' "$pages" "$(printf '%s' "$BOARDS" | wc -w)" "$ns" "${skipped:- none}"
