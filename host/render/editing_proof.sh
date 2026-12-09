#!/bin/sh
# N8: an app that puts the shared input group in edit mode must hand it back when the user leaves.
# In an editing group an encoder changes the focused object's value instead of moving focus, so a group left
# editing is a dial that stops navigating after one visit. The proof opens each app that asks for edit mode,
# goes Home and reads the group's own flag. Direction two: with the reset disabled the flag must still read 1,
# or the check is not measuring the reset. Proxy, stated plainly: this reads the group flag LVGL's encoder path
# consults, it does not drive the encoder indev, and there is no board.
set -u
fail=0
for app in terminal; do
    out=$(./render editing "$app" 2>&1) || { echo "editing: render exited non-zero"; printf '%s\n' "$out" | sed 's/^/  /'; exit 1; }
    inside=$(printf '%s\n' "$out" | sed -n 's/^editing|inside=//p')
    home=$(printf '%s\n' "$out" | sed -n 's/^editing|home=//p')
    [ "$inside" = 1 ] || { echo "editing: $app never entered edit mode ($inside) - the visit did not exercise it"; fail=1; }
    [ "$home" = 0 ] || { echo "editing: $app left the group editing after Home ($home)"; fail=1; }
    keep=$(HB_UI_KEEP_EDITING=1 ./render editing "$app" 2>&1 | sed -n 's/^editing|home=//p')
    [ "$keep" = 1 ] || { echo "editing: with the reset off $app reads '$keep', so the check measures nothing"; fail=1; }
done
[ "$fail" = 0 ] && echo "editing: 1 app(s) checked, both directions"
exit $fail
