# Item 7, critical review of `ITEM-7-PLAN.md`

Written against the plan as it stands, before any code. Six flaws, one of which would have failed on the first run and
one of which is the same "two builds" mistake the plan was written to avoid.

## `obj/*.o` is not the LVGL archive

The plan says `ar rcs /tmp/hb-lvgl/libqareen_host.a obj/*.o`. That directory holds three different kinds of object:

- the LVGL objects, which the suite wants;
- `main_render.o`, which defines `main()` - a suite linking it gets two mains and does not link at all;
- `stubs.o`, `stubs_time.o`, and the qareen core objects the suite's own `deps:` line already compiles, which are
  duplicate definitions of symbols the suite already has.

**Amended:** the archive is built from the objects whose source is under `components/lvgl`, plus the display port object,
selected by path rather than by glob. The recipe names them with `$(filter ...)` over `$(OBJ)` and `$(SRC_LVGL)` so the
list is derived from the build's own variables and cannot drift from what was compiled.

## The display's buffer moves with the display

`main_render.c` owns a static draw buffer sized for the panel, and the flush callback writes into it. Moving `lv_init()`
and `lv_display_create()` out without the buffer and the flush callback gives a display with no pixels, which fails at the
first flush rather than at the call. The moved function owns all three, and the render binary keeps only the call.

## A suite must initialise the theme, or `hb_status_bar()` builds on nothing

`hb_status_bar()` and the widgets under it read `hb_fonts()`. If the theme is not initialised, the fonts are null and the
first label creation crashes - and the crash would look like a widget bug rather than a missing init. The suite calls the
same theme init the render binary calls, before any widget.

## Ticks are a real dependency, not a detail

LVGL timers advance on `lv_tick_inc`, which `rtos_host.c` drives for the render binary. A suite that only builds a
status bar and calls `lv_obj_update_layout()` needs no tick - but the boot animation, the marquee and anything with a
timer do, and a suite asserting on those would hang or read a stale state. The plan's first suite avoids timers on
purpose; the review records the dependency so the second one does not discover it as a hang.

## The failing direction needs the squeeze, and the squeeze is an environment read

`hb_strip_refit()` reaches the owner step only when the bar is narrower than a panel makes it, and the reserve comes from
`hb_hal_strip_reserve_px()`, which reads `HB_STRIP_SQUEEZE`. A suite must `setenv` before the refit and unset after, the
way the render's order check does; without it the suite builds a bar that fits, sheds nothing, and passes on both trees -
which is exactly the failure the row was written about. The suite's own comment must say so.

## Linking 311 objects per suite is fine for a few suites and wrong for all of them

The render binary is 4.6 MB and links in about a second; a suite that declares `libs: lvgl` pays both. That is
acceptable for the handful of suites that assert widget state and unacceptable as a default - so `libs: lvgl` is declared
per suite, never by the runner, and the runner's summary keeps printing how many suites linked it, so a slow run has a
number attached to its cause.

## What the plan gets right and keeps

The named refusal for an absent LVGL tree (Q515's rule), the single display initialiser, the archive built from the
render's own objects so there is one build of LVGL and not two, and the rule that a suite added here never deletes a
frame: the sweep keeps its 275, because appearance and state are different questions.

## The amended plan in one paragraph

Move the display setup - init, display, buffer, flush - into `host/port/hb_host_display.c` behind
`hb_host_display_init(w, h)` and have `main_render.c` call it. Add a `lvgl-archive` target that archives the LVGL objects
and the display port object only, derived with `$(filter)` from the build's own variables. Add `lvgl` to the runner's
`libs:` case with the LVGL include directories and the archive, refusing by name when the tree or the archive is absent.
Write `host/tests/test_widget_state.c` as the first customer: theme init, display init, status bar, squeeze, refit,
assert the owner mark hidden; red on `ec0fa91`'s first fix, green at head.
