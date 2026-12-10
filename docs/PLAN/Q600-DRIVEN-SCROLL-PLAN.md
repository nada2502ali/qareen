# The driven scroll/press proof: what it has to show, and the row it already found

Ordered by the owner on 2026-12-10 05:04, ahead of the register pager: the list scrolls by decision, and nothing in the
tree yet proves a person can scroll it. 1106 px on the cardputer and 936 on the 170 px boards are reachable by
assertion until a real input moves the offset. The same instrument empties `operable_debt.txt` and `hidden_debt.txt`.

## What it already found

`components/qareen/src/ui/screen_caps.c` has no `lv_group` call at all. The claim rows are `LV_OBJ_FLAG_CLICKABLE` with
a click handler, and neither they nor the page container is in the group, so on the register list:

* a keypad's NEXT and PREV go to the focused object, and there is none,
* an encoder turn has nothing to focus, so LVGL scrolls nothing into view,
* a trackball behaves like the encoder.

So the page hides 1106 px on the cardputer and nothing on that board can move it. That is Q607 in the other direction -
Q607 is a control drawn on a board whose declared input cannot press it; this is content named as scrolled on a board
whose input cannot scroll it - and it is registered as **Q612**.

## The fix the proof will drive

The standard LVGL path, not a new one: a row in the group. Focus moves, LVGL scrolls the focused row into view, and the
page's offset changes because of a press, not because a fitter put the content there. The app pages already work this
way (`hb_appbox.c`, `hb_ui.c` group handling), so the register's rows joining the group is the register catching up
with the rest of the tree rather than a second mechanism.

Order inside the work: the rows go into the group first, then the probe, so the probe's red direction is proved on the
tree before the fix (rule 15) and its green direction after.

## The probe

The harness already drives the real indevs in two modes, `typed` (HB_TYPE through the keypad reader) and `hold` (a
press held long enough for the back gesture). The probe is a third mode with the same shape:

* `scroll <scene>`: build the scene, settle, `hb_input_indev_init_for(hb_profile_by_id(HB_BOARD))`,
  `hb_input_indev_attach_group(hb_ui_group())`, then drive N presses of a key the board declares through the stub's
  reader, and print one line: `scroll|scene=...|board=...|key=next|before=<y>|after=<y>|focus=<label>|moved=yes|no`.
* The stub needs one knob: `HB_KEYS="next next next"`, consumed one per poll the way `HB_TYPE` is (`host/render/stubs.c:227`).
* The gate reads that printed line. It fails when `moved=no` on a board whose manifest declares input and a scene whose
  frame record says it scrolls, and it fails when a debt line names a scene the probe could move.

## Closing condition for both debt files

Not a manifest field, and not a person's word: each line in `operable_debt.txt` and `hidden_debt.txt` goes when the
probe's printed line for that scene@board shows the offset moving (or the page leaving) under a press on that board's
declared input. That is what the files' own headers already promise, and it is the only thing that can keep the
promise.
