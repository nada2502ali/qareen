# The two containers that could scroll with nothing to show for it

Two places set `LV_SCROLLBAR_MODE_AUTO` and never styled `LV_PART_SCROLLBAR`: `screen_lock.c:183` (the lock card)
and `hb_appbox.c:336` (the option list). The other three that scroll - the settings page, the capability list and
the workspace in `hb_ui.c` - set the mode and the four style lines together.

AUTO with no style draws whatever LVGL's default is. On this theme that is not something a person can see, so a
container that scrolls looks complete. That is the defect class the settings page had before its bar was drawn,
and the reason both sites were on the list.

## What the frame says, measured

The record carries the two numbers LVGL's own scrollbar rule reads (`lv_obj_scroll.c:480`): `st` is
`lv_obj_get_scroll_top` and `sb` is `lv_obj_get_scroll_bottom`. A bar appears when there is distance to scroll.

- **Lock card**, all five panels: `sb` is 0 or negative and `st` is 0 on every label. Nothing overflows, so no bar
  can appear on any board. The mode is inert today. The style is now set beside it anyway - four lines, the same
  ones the settings page uses - so the day a longer message overflows, the bar is the product's and not a default
  nobody chose.
- **Option list**, 240x135: `sb` is 1 on two labels. The list overflows by one pixel. That is enough for LVGL to
  consider it scrollable and not enough for a person to see, so styling it would draw a four-pixel sliver over a
  scroll that does not exist. **Not styled, and the note is in the code**: the fix is to take the pixel out of the
  layout, which means measuring the box on every panel, and that is not a four-line change.

## The rule this leaves

Styling a bar is the answer when the content can genuinely overflow. It is not the answer when the overflow is a
rounding pixel: there the layout is wrong and a bar drawn over it makes the frame say "there is more" when there
is one pixel more.
