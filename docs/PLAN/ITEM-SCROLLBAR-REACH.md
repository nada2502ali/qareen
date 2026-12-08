# The scrollbar: what has to be true before it is drawn

**State:** plan, not started. Read pass done at `08da0c0`; no code, no frames inspected yet.

## What was read

- `hb_ui.c:603` sets the page workspace to `LV_SCROLLBAR_MODE_AUTO` in the fit path; `hb_ui.c:1560`
  sets the page box to the same mode, with a 4 px bar in `HB_C_TXT2` at 70% opacity, radius 0.
- `screen_caps.c:45` and `screen_settings.c:151` set their containers to `LV_SCROLLBAR_MODE_ACTIVE`.
- `screen_lock.c:183` and `hb_appbox.c:336` use AUTO.
- LVGL's own rule, `lv_obj_scroll.c:480`: AUTO draws the vertical bar when `st > 0 || sb > 0`, that is,
  when there is something to scroll to. ACTIVE draws it only while an input device is scrolling
  (`lv_obj_scroll.c:481`).

## The load-bearing fact

AUTO is already "draw when overflowing, hide when the page fits". So the page surface does not need a
new mode, and the item cannot be "make AUTO behave". Two consequences follow, and they are the item:

1. **ACTIVE hides a real bar.** A page that overflows draws nothing until the person drags it, so the
   one signal that says "there is more" is absent at exactly the moment it is needed. Two screens do
   this. That is the defect the queue item is about, and it is a two-line change per screen, not a widget.
2. **AUTO is only as good as the measurement it is read from.** The bar appears if the content box
   overflows at layout time. If a panel's content is added after `lv_obj_update_layout()` and the box is
   not re-measured, the bar is absent on a page that overflows - the same defect with a different cause.

## What has to be true, per panel

- **Ownership.** The container that scrolls owns the bar. On a page that is the box at `hb_ui.c:1560`;
  inside an app's options panel it is the options container. A bar on the outer page for a scroll that
  happens in an inner panel points at the wrong thing.
- **A page that fits draws nothing.** This is AUTO's own rule and it must not be traded for a constant
  ON to make the bar "always visible". A bar under a page with nothing below it is a lie the eye learns
  to ignore, and the refused-application screen is the case that already proved it.
- **A 170 px panel with two items.** No overflow, so no bar, and nothing else changes: the bar must cost
  zero width when it is not drawn. It must not reserve a gutter, or the 170 px panel pays 4 px for
  nothing on every page.
- **Palette.** 4 px, `HB_C_TXT2`, 70% opacity, square. That is the shipped look on three surfaces; the
  plan keeps it and does not introduce a second one.
- **Which check fails when it is wrong.** `check_layout.py` sees geometry, not paint, so it cannot see a
  bar. The frame check is the one that has to answer this: a rendered page that overflows must have the
  bar's pixels in the right column, and a page that fits must have none. If no existing check can ask
  that, the item needs one small one that can - and it must fail on the pre-fix tree first.

## Open questions for the decision

1. Is the item the two ACTIVE screens, or the measurement in (2), or both? They are separate defects
   with one symptom, and fixing one does not prove the other.
2. Does the harness have a scene where a page overflows by a few pixels and one where it does not? If
   not, that scene is part of the item, because the check cannot fail without it.
