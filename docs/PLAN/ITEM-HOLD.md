# HOLD: long press on the encoder key goes back

Status: plan only. No code written, no test written. This file exists so the next run starts from
grounded anchors rather than from the sheet's description.

## What it has to do

The parent's brief, unchanged:

- A long press on the encoder key goes back. The duration is chosen and stated here.
- Something on screen while the hold is in progress, so the operator can see the gesture registered
  and how much longer it needs. A gesture with no feedback is the same dead press in another costume.
- Reachable from everywhere the sheet says: including the console and the pages that have no footer.
- Two plants. With the hold handler removed, the test goes red. With the threshold set to zero, a
  short press must NOT go back - the second plant is the one that matters, because a back that fires
  on a tap throws the operator out of the screen they were on and looks like the gesture working.

## Anchors in the tree, read at b564f88

- `components/qareen/src/ui/hb_ui.h:28` - `void hb_ui_back(void);` exists. What a back *does* is
  already written; what is missing is a gesture that reaches it.
- `components/qareen/src/ui/hb_ui.h:66-71` - `hb_ui_back_controls()`, `hb_ui_back_object()`,
  `hb_ui_back_in_group()`, `hb_ui_back_where()`: the tree can already ask a screen whether it has a
  back control and which one. `hb_ui.c:113` builds it, `hb_ui.c:139-140` walks the active screen for
  it. A hold path should use this walk rather than a second notion of "where back is".
- `components/qareen/src/ui/hb_input_indev.c:119` - `lv_indev_set_long_press_time(s_encoder, 600)`
  is already set. The indev reports a long press at 600 ms today; nothing acts on it. Whether LVGL
  delivers `LV_EVENT_LONG_PRESSED` to the focused widget or to the screen is the first thing to check
  in the harness, not to assume.
- `components/qareen/src/ui/hb_input_indev.c:57-68` - the press is the encoder's own only where no
  keypad indev exists (`key_owned_elsewhere`). On keyboard boards the press belongs to the keypad, so
  the hold must be wired where that guard already sends the press, not in a second place.

## Proposed duration and feedback

- 800 ms. Above LVGL's 600 ms long-press mark, so the gesture is distinguishable from the long press
  the indev already reports, and short enough that it does not feel stuck.
- Why the 200 ms gap exists, so nobody sets this back to 600: the indev reports its long press at
  600 ms to whichever widget holds focus, and this gesture would claim the same press. Firing at the
  same instant makes the two race, and which one wins depends on delivery order rather than on a
  decision. The gap keeps the back gesture strictly later than the widget's own long press, so a
  widget that uses that event keeps it. No widget reads it today - nothing acts on the indev's long
  press at all - which is why the gap costs nothing now and is worth having before something does.
- Feedback: an arc that fills from the back control (or, on a page with no footer, at the bottom
  edge) over the same 800 ms, cancelled and cleared the moment the press is released early. The frame
  checkers read the harness, so this has to be a harness hook, not a device-only path.

## Open questions to settle before implementing

1. Where LVGL 9 delivers `LV_EVENT_LONG_PRESSED` for an encoder indev in this tree's config.
2. What the console page is, and whether it carries a back control at all (`hb_ui_back_controls()`
   against it answers this).
3. Whether the reader/claim screens suppress input while a claim is on screen, which would make the
   hold unreachable there for a reason unrelated to the gesture.

## The two plants, written down before the code

- Remove the hold handler: the long-press test must go red.
- Set the threshold to zero: the short-press test must go red. If it stays green, the test is not
  measuring what it claims and the row says UNPROVEN rather than done.
