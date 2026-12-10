# Toolkit decision

**Recommendation: LVGL 9.2 for structure, LovyanGFX for pixels, and none of
LVGL's widgets.** LVGL owns the object tree, layout, focus groups, dirty
rectangles and touch/keyboard routing. LovyanGFX owns the panel. Every visible
pixel is drawn by our own widget kit against the design system, so the library
never gets to have an opinion about how anything looks.

## The three candidates, judged on the five things that matter

| | stock LVGL 9 widgets | immediate mode (LovyanGFX / TFT_eSPI) + own widgets | **LVGL + LovyanGFX + own widgets** |
|---|---|---|---|
| flash | largest: core plus theme plus its own fonts, low hundreds of KB | smallest, tens of KB | same core as stock LVGL, minus the default theme and Montserrat |
| RAM | 2 partial buffers, 3.2 KB each at 240x135, 7.7 KB at 320x240 | a full framebuffer if you want flicker-free: 64.8 KB at 240x135, 153.6 KB at 320x240, from PSRAM | same as stock LVGL |
| frame cost at 320x240 | only dirty rectangles go out | whole screen unless you hand-write dirty regions | only dirty rectangles go out |
| fighting the defaults | constant: every widget carries radius, padding, shadow, focus ring, animation | none, you are the default | none, because no widget class is used |
| new board | panel init + flush callback + input map | panel init + your own input map | panel config in LovyanGFX (about 20 lines) + one flush callback |

The numbers that decide it are the SPI ones. A full frame is `w * h * 2` bytes:
64.8 KB at 240x135, 108.8 KB at 170x320, 153.6 KB at 320x240. On the 40-80 MHz
panel SPI these boards run, that is 13 to 6.5 ms at 240x135 and 31 to 15 ms at
320x240, spent before the CPU draws anything. A single dirty list row
(240 x 12 x 2 = 5.8 KB) costs 1.2 ms at 40 MHz.

Immediate mode pays the full-frame cost on every scroll, every focus move and
every blinking cursor unless you hand-write partial redraw, which is the code
Bruce and Marauder both ended up writing screen by screen. At 240x135 that is
survivable. At 320x240 it is a 30 fps ceiling on a UI that should feel instant,
and it is the reason to keep a retained-mode library.

## Why LovyanGFX under LVGL rather than LVGL's own drivers

The panels we need are ST7789 at 170x320 (T-Embed), 240x135 (Cardputer,
T-Display S3) and 320x240 (T-Deck), plus the board power, backlight and
keyboard/trackball pins around them. LovyanGFX already carries those panel
initialisations, the SPI timing, and the bus arbitration for boards that share
the bus with an SD card. The vendor examples confirm both routes exist (the
T-Embed example is a bare LVGL port; the Cardputer demo is M5GFX, which is a
LovyanGFX fork), so the choice is about who maintains the panel init. LovyanGFX
does. LVGL then needs exactly one function from us: `flush_cb` calling
`lcd.pushImage`.

## What has to be thrown away if LVGL stays

The current build looks like default LVGL because it *is* default LVGL with a
different palette. Nothing short of removing the defaults fixes that.

1. `lv_theme_default` and every style it applies. Replace with a theme whose
   init sets radius 0, border width 1, shadow width 0, outline width 0, pad 0,
   margin 0, animation time 0 on every class we use, and sets the default font
   to the 1bpp body face.
2. Montserrat, in all sizes. Delete the font files, not just the references.
3. `lv_btn`, `lv_list`, `lv_msgbox`, `lv_tabview`, `lv_chart`, `lv_switch`,
   `lv_slider`, `lv_dropdown` as visible objects. Each one is a look, and every
   one of those looks is a phone look. The widget kit replaces them.
4. Animations: `lv_anim` only for a cursor blink. No fades, no slides, no
   easing.
5. Rounded corners, gradients, opacity, shadows, outlines, scrolling momentum
   and scrollbars as LVGL draws them. Scroll position is shown by our own 1 px
   dot column, drawn by us.
6. The 800x480 design target. It is the easy case and it hid every real
   constraint for a week. Six panels in four size classes replace it, and
   240x135 is the one to design against.

What stays from LVGL: the object tree, one focus group per screen (encoder,
keyboard and trackball all map to one group API), event routing, the display and
its flush callback, and `lv_image_dsc_t` for icons. What does not stay:
`lv_obj_set_flex_flow` (geometry comes from `hb_geo()`), `lv_canvas` (charts are
1 px rects drawn from data), and every widget class.

## The widget kit this implies

Twelve functions, all of them straight ports of the reference renderer in
this folder. The first two are the reason the rest work at six panel sizes.

The launcher is no longer one of them. It used to be four of them - `hb_header()`,
`hb_rail()`, `hb_tile()` and `hb_footer()` - and those four are gone, deleted with the
launcher they were written for rather than left in the file with no caller. The launcher
is now drawn to the approved sheet (docs/DESIGN/sheet/) at that sheet's own numbers:
`screen_home.c` builds the status band, the head, the grid and the footer itself, a card is
`hb_card()` plus `hb_sheet_glyph()` for the icon, and the type is the sheet's 7 px and 5 px
faces. What a person sees on a card, and how the four cards sit, is in the sheet and in
`screen_home.c`, not in this kit. The rest of the UI - the app pages, settings, the
capability list - is still built from the kit below, and that is the part still waiting to
be redrawn to the same sheet.

```
hb_geo()        panel -> size class, four faces, margin, rail, cell metrics
hb_measure()    measured block height for a cell or row, and the row count the
                height actually allows
hb_row()        list row, height from the body cell, inverse when selected
hb_detail()     side panel at L and up, running y, clipped at the bottom rule
hb_readout()    label, number, sub-label cell
hb_progress()   1 px track with a solid fill, label and percentage
hb_scroll()     2 px track plus a dim thumb, only when the list overflows
hb_bars()       one bar per sample, bar width from the panel, peak in accent
hb_waterfall()  one bar per sample of history, peak in accent
hb_dialog()     bottom sheet below L, framed box at L and up, two buttons
hb_intro()      boot stages, the 2 px step spine, the fail row, the skip key
hb_toast()      one line at the bottom, no box
```

Each one is 20 to 60 lines of LVGL draw-event code. `signal.py` in this folder
is the reference implementation for all of them, at all four size classes: same
metrics, same arithmetic, so a device screenshot can be diffed against a
render.

The tokens the kit reads are in `firmware/hb_theme.h`, generated by
`tools/gen_c.py` from the same numbers `signal.py` draws with: `hb_faces` (four
faces per size class), `hb_geo_class`, `hb_boot_steps`, `hb_pal_signal`, and the
`HB_INTRO_*` ceilings. `INTEGRATION.md` maps each function to the LVGL 9.2 call
it retires, and lists the parts that are unproven.

## Size classes, and what the kit has to expose

The kit is written once and the panel is a parameter. `hb_geo(w, h)` picks the
class from the short side and returns every number a screen needs:

| class | short side | panels | type step | rail | detail panel |
|---|---|---|---|---|---|
| S | <= 180 | 240x135, 170x320 | 5x8 base | 12 px icons | none |
| M | <= 260 | 320x240 | 5x8 base | 20 px icons | none |
| L | <= 520 | 480x320, 800x480 | 6x12 base | measured, 100 px | 240 px |
| XL | > 520 | 1024x600 and up | 6x12 base | measured, 136 px | 388 px |

Two consequences for the firmware that are easy to get wrong:

- **Layout is computed at runtime from the panel, not compiled per board.**
  The same build runs on a 240x135 Cardputer and a 1024x600 panel, because the
  cell metrics come from `hb_measure()` and the font faces, not from `#ifdef`.
  Only the panel init and the input map are board-specific.
- **Pagination is a feature, not a failure.** When the row count the height
  allows is smaller than the row count the data needs, the screen pages and
  says so (`1/2`). The alternative, squeezing rows until text collides, is what
  the previous iteration did.

## Cost of the decision

- One more dependency than immediate mode (LVGL 9.2, plus LovyanGFX).
- About 3 to 4 KB of internal RAM for draw buffers at 240x135.
- A rule that has to be enforced in review: no stock widget, ever. A single
  `lv_msgbox_create` reintroduces the look we just removed.
