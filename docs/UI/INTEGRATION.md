# Integration note: which LVGL calls the kit retires

The screens are rebuilt on SIGNAL. This page says, for each job the old screens
gave to LVGL, what replaces it. The second half lists what has not been proven.
Read both halves before you trust the package.

**The rule.** No widget class is instantiated. Every region is an `lv_obj` with
one `LV_EVENT_DRAW_MAIN` handler that draws pixels from the tokens. What you
keep from LVGL: `lv_display` and its flush callback, `lv_indev` and one
`lv_group` per screen, the `lv_font_*` objects converted with `lv_font_conv`,
and `lv_image_dsc_t` for icons. Everything else in the table goes.

| the LVGL 9.2 call that does this job today | replace with | why |
|---|---|---|
| `lv_theme_default_init()` + `lv_style_set_radius/border_width/shadow_width/bg_opa` | a custom theme that sets them all to 0, once (section 11.1) | no stock look can leak in |
| `lv_obj_create` + `lv_obj_set_size` + `lv_obj_align` + `lv_obj_set_flex_flow` | `hb_geo(w, h)`, then explicit x, y, w, h from the returned metrics | one geometry source for six panels, no layout pass |
| `lv_obj_update_layout()` / `lv_obj_get_self_height()` to find a block height | `hb_measure()` | the block height is computed from the face metrics before anything is drawn |
| `lv_obj_set_style_bg_color` / `text_color` / `border_color` per object | the palette struct, read in the draw handler | six tokens, one accent, no per-object colour |
| `lv_label_create` + `lv_obj_set_style_text_font` + `text_opa` | `lv_label_create` with the face row from `hb_faces[cls]`; dim is a colour | type is a row in a table, never a size |
| `lv_btn_create` / `lv_list_add_btn` / `lv_table_add_cell_ctrl` | `hb_card()` and `hb_sheet_glyph()` for launcher cards, `hb_row()` for lists | a row is drawn, not a widget with states |
| `LV_STATE_PRESSED` / `LV_STATE_CHECKED` + `lv_obj_add_style` | the `inverse` flag in `hb_row()` and the selected card's fill in `screen_home.c`: fill ink, text paper, 2 px accent at the leading edge | selection is one picture, no style stack |
| `lv_bar_create` + `lv_bar_set_value` | `hb_progress()` | 1 px track, real percentage, no rounded cap |
| `lv_chart_create(LV_CHART_TYPE_BAR)` + series + `lv_chart_set_range` | `hb_bars()`, `hb_waterfall()` | one bar per sample, width from the panel, peak in accent |
| `lv_tileview_create` / `lv_obj_set_scroll_dir` / `lv_obj_scroll_by` | `hb_scroll()` | a 2 px track and a dim thumb, drawn only when the list overflows |
| `lv_msgbox_create()` or a centred modal `lv_obj` + `lv_anim` fade | `hb_dialog()` | bottom sheet below L, framed box at L and up, scanline knockout behind, no fade |
| `lv_timer_create()` for refresh and blink, `lv_anim_start()` for fades | nothing: redraw when data changes. The intro's 1 Hz cursor is the only timed element | no frame is spent on a picture that did not change |
| `lv_obj_add_event_cb(LV_EVENT_KEY / CLICKED)` per screen | one `lv_group` per screen; the launcher's own footer band renders the hints from the same group | navigation written once for encoder, keyboard and trackball |
| `lv_img_create` + `lv_img_set_src` on a scaled PNG | the bytes in `hb_icons.h` as a 1 bpp `lv_image_dsc_t`, at 1x or 2x | 8x8 icons, no scaler, no asset pipeline |
| `lv_obj_set_style_bg_grad_color` / `bg_grad_dir` / any alpha value | nothing | two-tone panel; dim is a colour, not an opacity |

Each `hb_*` row is specified in `TOOLKIT.md` (signature, geometry, what it may
not do). The tokens it reads are in `firmware/hb_theme.h`: `hb_faces`,
`hb_geo_class`, `hb_boot_steps`, `hb_pal_signal`, `HB_INTRO_*`.

**On the left column.** I have not read the current firmware source. Those rows
name the LVGL 9.2 call that owns each job, not lines I found in your tree. If
your build does one of these jobs a different way, the `hb_*` function still
owns the job.

## What is unproven

Not a disclaimer to skim. Each line is something that could be wrong.

1. **The headers have never been compiled inside an LVGL build.**
   `hb_theme.h` and `hb_icons.h` compile standalone and link (`gcc -std=c11
   -Wall -Wextra -Wpedantic -Werror`, exit 0), but they have never seen
   `lv_conf.h`, `lv_font_t` or `lv_image_dsc_t`. *Closes with:* one translation
   unit that includes them from a real LVGL 9.2 tree.
2. **There is no `hb_*.c`.** `TOOLKIT.md` gives signatures and layout rules. No
   implementation exists in this package. *Closes with:* writing the sixteen
   functions. That is firmware work, not design work.
3. **No `hb_*` function has ever drawn a pixel on a panel.** Every frame in
   `renders/` came from the Python harness. It proves layout, type and spacing.
   It does not prove the panel's colour, gamma or contrast, which were picked
   by eye on an sRGB surface.
4. **Every timing is arithmetic, not measured.** 64.8 KB per frame at 240x135,
   153.6 KB at 320x240, 13-6.5 ms and 31-15 ms at 40-80 MHz SPI, 5.8 KB dirty
   row about 1.2 ms. No scope, no logic analyser. *Closes with:* one full-flush
   and one dirty-row measurement on the real board.
5. **The boot step budgets are plausible, not measured.** 8 / 2 / 31 / 64 / 12 /
   4 ms, 121 ms typical, 400 ms per-step timeout. They are ceilings for this
   hardware class. If a step is slower the intro shows the real time and the
   spine stalls; nothing is faked. *Closes with:* a cold boot with the timings
   printed.
6. **The fonts were not converted here.** The `lv_font_conv` command lines are
   documented in section 11; no font `.c` was generated (no toolchain). The
   `cell_h` and `advance` values in `hb_faces` come from the BDF files, not from
   an LVGL font object.
7. **Icon blitting is unproven.** `hb_icons.h` is one byte per row, MSB first,
   8x8. Nobody has drawn one through `lv_image_dsc_t`, and the 2x case assumes
   nearest-neighbour with no smoothing.
8. **Input is described, not built.** One focus group per screen with encoder,
   keyboard and trackball mapped into it. No dead-key or wrap behaviour was
   verified on hardware.
9. **The slow-panel path has never run.** Above 25 ms per flush the intro drops
   to one redraw per stage and the mark dwell doubles to 800 ms. That branch is
   code-to-be-written and unexercised.
10. **The dialog dim costs double.** The scanline knockout writes every second
    pixel row twice. That cost is not in the timing table.

None of this makes the design system wrong. It makes it a specification that
has been rendered, not a driver that has been run.
