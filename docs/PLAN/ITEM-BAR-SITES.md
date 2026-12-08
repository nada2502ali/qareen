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

## The app body: styled, and still invisible

The fourth site is the app body (`hb_apps_ui.c`), and it is the one that mattered. Every app page builds its body
with `LV_SCROLLBAR_MODE_AUTO` and no `LV_PART_SCROLLBAR` style, so on a 135 px panel a page with 90 to 466 px
below its fold scrolled with nothing on the glass saying so: eleven frames across five panels, found by the check
and by nothing else in the sweep.

Styling it was not enough. Four frames still drew no bar, and the reason is in LVGL's own draw order:
`lv_obj_scroll.c:450` computes the bar's area inside the container's coordinates, the container paints it in its
own pass, and its children are clipped only to the container's *content* area - which is the whole box when the
box has no padding. A full-width row therefore paints over the strip the bar was drawn in. The settings page's
rows are narrower, which is why its bar has always been visible and this one was not.

Measured, one render per step:

- **Padding at birth, 6 px**: the bar appears. 18 frames refused on the three 160 px boards, every one a row
  label that no longer fitted.
- **Padding at birth, 4 px**: 12 frames refused, same boards.
- **Padding only when the fit finds an overflow**: 53 frames wrong. The fit measures with the full width and the
  rows re-wrap against the narrower one afterwards, so its arithmetic describes a layout that no longer exists.
- **Padding at birth, 2 px, with a 2 px bar**: 275 frames, 0 failed.

So the bar is two pixels and its column is reserved where the body is born, not on the page that happens to
overflow: a new page cannot be born with a hidden bar. Four is a wider bar than these panels can pay for; two is
still a solid run of colour rather than a hairline.

## The check, recalibrated and wired

The check could not see the fix at first, and each miss was a real defect in the instrument:

- It looked for four solid columns. The shipped bar is two, so the width is now one constant.
- It attributed a bar to the *innermost* box containing it. A row is as wide as the body and shorter, so it
  claimed the body's bar and was then skipped as a chip - the body was reported as drawing nothing while its bar
  sat in the picture. The owner is now the box whose own arithmetic produces this thumb's height, which is the
  rule LVGL uses (`lv_obj_scroll.c:533`), with the floor LVGL clamps a short thumb to.
- A 31 px body with 170 px under it draws an 8 px thumb, not a proportional one; the floor is measured, not
  assumed.

Red first, then quiet: against the tree before this change the recalibrated check reports 4 of 39 frames on the
240x135 panel, 8 of 39 on 320x240 and 10 of 40 on each of the three 160 px boards. With the change it reports 0
wrong on all five, and names the frames it could not measure - a bar no label's container claims, which is the
terminal's output pane and the refusal pages. Named, not passed: an unmeasured frame is a frame this check could
not read.

It runs at the end of each board's pass in `sweep.sh`, while that board's frames are still on disk. A container
with more than two rows below its box must draw a bar, a container that fits must not, and the board's pass fails
if either is false.

## The rule for the bar's width

A bar is as wide as the panel's rows can pay for, and the payment is measured. Reserving 6 px cost row labels on
the three 160 px boards, 4 px cost them too, and 2 px cost none. So the app pages draw a 2 px bar and the settings
page, the capability list and the workspace keep their 4: their rows are narrower and can pay for it. One rule with
two answers is honest; one number forced everywhere would either lose labels on the small panels or shrink a bar
that had room.

The width is not to be bought by shortening a label or dropping a font size. That trades a visible feature for an
invisible one.
