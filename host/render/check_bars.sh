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
out=/tmp/hb-bars-gate
rm -rf "$out"; mkdir -p "$out"
pages=0; refused=0; skipped=""
for b in $BOARDS; do
    man=../../components/qareen/boards/manifests/$b.json
    if ! grep -qE '"width": *"[1-9]' "$man" 2>/dev/null || ! grep -qE '"height": *"[1-9]' "$man" 2>/dev/null; then
        echo "bars: skipped $b - its manifest declares no panel size, so it has no page to measure"
        skipped="$skipped $b"
        continue
    fi
    for a in $APPS; do
        pages=$((pages + 1))
        if ! err=$(HB_BOARD=$b HB_FAKE_APS=1 HB_OUT_DIR=$out/$b-$a ./render app "$a" 2>&1 >/dev/null); then
            refused=$((refused + 1))
            printf 'FAIL %s app %s: %s\n' "$b" "$a" "$(printf '%s\n' "$err" | grep -v '^[[:space:]]*$' | tail -1)"
        fi
    done
done
if [ "$pages" -eq 0 ]; then
    echo "bars: 0 pages measured - an empty set is not a pass"
    exit 1
fi
ns=$(printf '%s' "$skipped" | wc -w)
if [ "$refused" -ne 0 ]; then
    printf 'bars: %d of %d pages refused, %d skipped:%s\n' "$refused" "$pages" "$ns" "${skipped:- none}"
    exit 1
fi
printf 'bars: %d pages on %d boards, 0 refused, %d skipped:%s\n' "$pages" "$(printf '%s' "$BOARDS" | wc -w)" "$ns" "${skipped:- none}"
