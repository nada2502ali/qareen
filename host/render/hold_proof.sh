#!/bin/bash
# HOLD: the gesture, on a sustained press, in the four cases that matter.
#
# The press has to be sustained for any of this to mean anything, so the harness's input grows a mode for it
# (HB_HOLD_PRESS_MS): the typing path presses for one poll and lets go, which cannot express a hold at all.
#
# Two of these are controls on the probe itself, not on the gesture. A hash that says "unchanged" can be a probe that
# rendered nothing, so the same sustained press on an unlocked app page must report a changed frame - that is the
# positive control. And the lock case can pass because the gesture never fires, so the gesture's own refusal is
# asserted separately from hb_ui_back()'s (backlocked), which is the defect Q581 closed.
set -u
cd "$(dirname "$0")"
fail=0

field() { sed -n "s/.*$2=\('*\)\([^'|]*\)\('*\).*/\2/p" <<<"$1"; }

# 1. A short press does not go back. A back that fires on a tap is worse than no back at all.
out=$(HB_BOARD=t-embed HB_HOLD_PRESS_MS=200 ./render hold 2>&1)
after=$(field "$out" after)
[ "$after" = "logs" ] || { echo "hold: a 200 ms press left the page at '$after', not 'logs' - a tap must not go back"; fail=1; }

# 2. A hold goes back, and the frame changed: the positive control for every hash assertion below.
out=$(HB_BOARD=t-embed HB_HOLD_PRESS_MS=900 ./render hold 2>&1)
after=$(field "$out" after)
frame=$(field "$out" frame)
[ "$after" = "" ] || { echo "hold: a 900 ms hold left the page at '$after' - the gesture did not go back"; fail=1; }
[ "$frame" = "changed" ] || { echo "hold: a 900 ms hold reported frame=$frame - the probe drew nothing, so no hash below means anything"; fail=1; }

# 3. The gesture refuses while the lock is set: the lock screen is exactly as it was.
out=$(HB_BOARD=t-embed HB_HOLD_PRESS_MS=900 HB_HOLD_LOCKED=1 ./render hold 2>&1)
frame=$(field "$out" frame)
[ "$frame" = "unchanged" ] || { echo "hold: a hold on the lock screen changed the frame - the gesture fired while locked"; fail=1; }

# 4. Q581 closed and Q668 closed: hb_ui_back() itself must not leave the lock, whatever calls it, and must
# leave a running app. The probe reports both cases on its own lines, so the frame is read from the case it is
# about: `field` takes the last match, and the last line here is the app case, whose frame is supposed to change -
# read that way this check passed on a lock that was left and failed on a lock that held.
out=$(HB_BOARD=t-embed ./render backlocked 2>&1)
lock_frame=$(printf '%s\n' "$out" | sed -n 's/.*case=lock.*frame=\([a-z]*\).*/\1/p')
app_frame=$(printf '%s\n' "$out" | sed -n 's/.*case=app.*frame=\([a-z]*\).*/\1/p')
app_after=$(printf '%s\n' "$out" | sed -n "s/.*case=app.*after='\([^']*\)'.*/\1/p")
[ "$lock_frame" = "unchanged" ] || { echo "backlocked: hb_ui_back() while locked reported frame='$lock_frame' - it left the lock without the PIN"; fail=1; }
[ "$app_frame" = "changed" ] || { echo "backlocked: hb_ui_back() in a running app reported frame='$app_frame' - the probe drew nothing, so the lock case above proves nothing"; fail=1; }
[ "$app_after" = "" ] || { echo "backlocked: hb_ui_back() in a running app left it at '$app_after', not the launcher"; fail=1; }

[ "$fail" = 0 ] && echo "hold: 4 cases, short press holds, hold goes back, the lock holds both ways"
exit $fail
