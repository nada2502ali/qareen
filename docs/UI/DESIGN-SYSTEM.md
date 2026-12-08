# Qareen design system — SIGNAL

Direction C, SIGNAL, is the chosen language. This document is the system as it
is implemented in `signal.py`: one code path, six panels, every number derived
from the text cell and the panel size. There is no mockup layer. Every frame in
`renders/signal/` is drawn by that file at real panel pixels, 1 bpp, and a
device screenshot should diff against a render pixel for pixel.

Two rules sit above everything else:

1. **Reflow, never scale.** A bigger panel gets more columns, more rows, a
   wider rail and a detail panel. Type only steps up at class boundaries, and
   only to the next size in the ramp. Nothing is ever stretched,
   resampled or interpolated.
2. **Measure the content, then place it.** Every cell, rail and panel is sized
   from the measured height or width of what goes inside it. A grid that
   divides the available space by a row count and hopes is how the previous
   iteration produced cells with text spilling into the next row.

## 1. The grid

The layout is built from the text cell, not from padding. That single decision
keeps it from looking like a web page.

| token | S (240x135, 170x320) | M (320x240) | L (480x320, 800x480) | XL (1024x600+) |
|---|---|---|---|---|
| margin | 4 | 4 | 6 | 8 |
| rule | 1 px | 1 px | 1 px | 1 px |
| status band | micro + 2 = 10 | 10 | 14 | 14 |
| hint band | 10 | 10 | 14 | 14 |
| rail | 12 (icons only) | 20 (icons only) | measured, 100 | measured, 136 |
| icon | 8x8 at 1x | 8x8 at 1x | 8x8 at 2x | 8x8 at 2x |
| launcher cell | 111x27 | 98x43 | 149x89 | 161x113 |
| cell pad | 3 | 4 | 3 | 6 |
| content gap | 4 | 4 | 4 | 6 |

The rail is not a constant. At L and XL it is sized from the widest pillar
label in the body face (`rail = icon + gap + max_label + margin`), because a
fixed 88 px rail overflowed `SECURITY` into the grid. Below L the rail is icons
only, and the pillar name lives in the header.

Rows and columns are computed, in this order:

```
cols   = clamp(1, 5, grid_avail // cell_min_w)
rows   = min(rows_needed, (bottom - top) // cell_min_h)     # never more than fits
cell_h = (bottom - top) // rows                             # fill the height
block  = 2*pad + icon + gap + label + (sub_line)            # measured
offset = (cell_h - block) // 2                              # centre the block
```

`rows_needed` above what the height allows means the screen paginates, and the
page counter appears in the hint band (`1/2`). At 240x135 the launcher is two
columns by four rows, eight apps, two pages. At 170x320 it is two columns by
eight rows, all fifteen apps, one page. Nothing is clipped to make it fit.

## 2. Type

One family, fixed roles. What the tree links is Montserrat, the faces LVGL ships,
chosen in `hb_theme.c`: the four roles are `hb_fonts()->f_xs` 12, `f_sm`/`f_md` 14,
`f_lg` 16, `f_xl` 24 and `f_xxl` 28, and `hb_font_for_cell()` maps a row height to
one of 10, 12, 14, 16, 24 or 28. The Spleen faces in `fonts/` are reference
material only, BSD-2-Clause by Frederic Cambus: they are 1-bit bitmap faces drawn
for terminals and the conversion described below was never brought into the tree.
`host/tests/check_fonts.py` holds this paragraph to `hb_theme.c` and to
`sdkconfig`, so a document that names a family the theme does not link fails the
build.

| role | S / M | L | XL | used for |
|---|---|---|---|---|
| micro | 5x8 (8/5) | 6x12 (12/6) | 6x12 (12/6) | labels, meta, tags, key hints |
| body | 6x12 (12/6) | 8x16 (16/8) | 12x24 (24/12) | content lines, cell labels from L up |
| title | 8x16 (16/8) | 12x24 (24/12) | 16x32 (32/16) | screen titles, the selected app name |
| readout | 12x24 (24/12) | 16x32 (32/16) | 32x64 (64/32) | measurements, and nothing else |

Rules:

- No other sizes, and no intermediate sizes. If it does not fit, the words
  change or the panel drops a field. At S the status line shows `78%`; at M
  `SCOPE NONE  78%`; at L and up `0.4.0  SCOPE NONE  78%`. Same widget, three
  amounts of truth for three widths.
- Uppercase for labels, tags and meta. Sentence case for prose, which is only
  ever dialog body.
- Letter spacing 0, except micro capitals below L, which get +1 px so a row of
  capitals does not clot.
- Numbers are fixed-cell and never proportional, so a column of RSSI values
  lines up.
- Converted at `--bpp 1`. Antialiasing is a blur on a 1.8 inch panel and costs
  four times the flash per glyph.

## 3. Colour

Six tokens, three of them load-bearing. One palette, no alpha anywhere.

| token | RGB | job |
|---|---|---|
| paper | 8, 11, 9 | the background, one value, never a gradient |
| ink | 230, 240, 228 | primary text and the inverse fill |
| dim | 92, 108, 96 | secondary text, inactive rules, disabled state |
| hair | 38, 48, 41 | hairlines that must not compete with ink |
| accent | 176, 252, 58 | the active thing, and only the active thing |
| alert | 255, 110, 64 | a live threat or a blocked action, and nothing else |

- One accent object per region. On the launcher that is the selected cell: a
  2 px accent bar at the leading edge plus a hair fill. In a dialog it is the
  primary button. If two things glow, the screen is broken.
- **The second-accent risk is the known failure mode of this direction.** The
  lime is doing a lot of work, and the obvious next move is a second hue for
  "defence" or for "warning". Don't. Alert is not a second accent: it is a
  status colour, it only ever appears on a live event row, a FAIL row, or a
  gated action, and it is never used to distinguish one pillar from another.
  If a screen needs a third colour to be legible, the screen has too much on
  it.
- Alert is never the only signal. A gated transmit shows the word `ARMED` or
  the dialog `TRANSMIT GATED`, because colour alone fails for roughly 8% of men
  with a red-green deficiency.
- Dim is a colour, not an opacity.
- Dimming what is behind a dialog is a scanline knockout (`Canvas.dim`): every
  second pixel row is set to paper. A two-tone panel has no third tone to dim
  with.

## 4. Icons

8x8, one stroke weight, whole pixels, no curves beyond what the grid allows.
Shipped as MSB-first row bytes in `firmware/hb_icons.h`, generated from
`lib/icons.py` so the art has one source.

- Drawn at 1x below L and 2x from L up. Never 1.5x, never rotated, never
  coloured per part.
- An icon never appears without its label below 320 px of width.
- Icons are semantic, not branded: a radio is a tower, a key is a key, a shield
  is a shield. Two similar tools are separated by the label, not by a logo.
- At 8x8 an icon carries one idea. `radio` is a mast with a base, not a mast
  with waves on both sides: at that size the waves read as noise, which is why
  it was redrawn.

## 5. States

| state | how it looks | why |
|---|---|---|
| selected | hair fill across the cell, 2 px accent bar at the leading edge, label in accent | one fill plus one bar, no box |
| focused control | accent fill, paper text | one focus style for the whole system |
| disabled | dim ink, no fill | absence of contrast, not a grey |
| running | `....` in accent, right-aligned in the value column | shows the step is in flight, promises nothing about when |
| failed | full-row inverse in alert, paper text, the word `FAIL` | never colour alone |
| armed / gated | the word `ARMED`, or the dialog `TRANSMIT GATED` | the word is the signal |
| pending value | `--` in dim | a spinner is a promise of progress we cannot keep |

Selection is a fill or a rule, never a box drawn around a row.

## 6. Components

Measured, not approximate. Every value is what the code uses at that class.

| component | S / M | L | XL |
|---|---|---|---|
| status line | micro left, battery + micro right, 1 px rule under | same, full build string | same |
| pillar rail | 12/20 px icons, accent bar on the active one | 100 px: icon 2x + name + accent bar | 136 px |
| launcher cell | icon, tag right, label under, `SCOPE:` sub-line from M | icon 2x, label in body, sub-line, all centred in the cell | same, XL body |
| detail panel | absent | 240 px: title, pillar, rule, spec lines, LAST, rule, RECENT list | 388 px, sized from the longest spec line |
| list row | 12 + 3 px (S), + 4 (M) | body + 4 | body + 4 |
| readout | micro label, 24 px number, micro sub | 32 px number | 64 px number |
| spark | 16-20 px, one bar per sample | 40-120 px | 64-160 px |
| scroll indicator | 2 px track at the right edge, dim thumb, only when the list overflows | same | same |
| key hints | `ENTER OPEN  ESC BACK` with the key in accent, drops items that do not fit | plus `TAB PILLAR` | same |
| dialog | bottom sheet, full width, 2 px accent rule on top | centred box, 1 px dim frame, 2 px accent rule | same |
| progress | 1 px track doubling as the divider above the list, accent fill, percentage right | same | same |
| bars / waterfall | one bar per sample, width from the panel, peak in accent | same | same |

Three components changed because the render showed them broken:

- **Cells** were dividing the height by the row count, which produced 27 px
  cells with 38 px of content at S and 90 px cells with a 40 px gap at 800x480.
  The content block is now measured first and centred.
- **The rail** was a fixed width and `SECURITY` overlapped the grid at L.
- **The detail panel** drew its RECENT list over the lines below it. It now
  keeps a running y and stops at the bottom rule.

## 7. Pillars and scope

Offence, defence and security are equal, so the UI never ranks them. The rail
is the pillar selector and the accent bar marks the active one. `SYSTEM` is
pinned to the bottom of the rail, away from the three, because settings are not
a fourth pillar.

The scope state (`NONE`, `FIELD`, `OPERATOR`) is always visible, in the status
line on the launcher and on every app header, because it changes what the app
may do. Each launcher cell repeats its own requirement as a sub-line
(`SCOPE: FIELD`), so the cost of opening something is visible before opening it.

## 8. Size classes

Four classes, one code path. The class is chosen from the short side of the
panel, and it decides the type step, the margin, the rail and whether a detail
panel exists. Everything else is computed.

| class | short side | panels | type | rail | launcher | detail |
|---|---|---|---|---|---|---|
| S | <= 180 | 240x135, 170x320 | 5x8 / 6x12 / 8x16 / 12x24 | 12 px icons | 240x135: 2x4 = 8, 2 pages; 170x320: 2x8 = 15, 1 page | none |
| M | <= 260 | 320x240 | same as S | 20 px icons | 3x5 = 15 | none |
| L | <= 520 | 480x320, 800x480 | 6x12 / 8x16 / 12x24 / 16x32 | 100 px, labelled | 480x320: 3x5 = 15; 800x480: 3x5 + 240 px detail | 240 px |
| XL | > 520 | 1024x600 and up | 6x12 / 12x24 / 16x32 / 32x64 | 136 px, labelled | 3x5 + 388 px detail | 388 px |

What changes with class, in order of importance:

1. **The type step.** One step up per class boundary, from the fixed ramp.
2. **Columns, then rows.** 2 to 3 columns at 240 to 320 wide; the row count
   follows the height the cell block allows.
3. **The rail.** Icons only below L; icon plus name from L, width measured.
4. **The detail panel.** Appears at L, when the grid can still hold three
   columns of cells beside it. This is the one place a larger panel gains a
   region rather than more rows, and it is what makes 800x480 look designed
   rather than stretched.
5. **Field count in the status line.** Three widths, three amounts of truth.
6. **The intro's wordmark and its second line.** The wordmark steps up to the
   readout face at M (8x16 at S, 24 px at M, 32 px at L, 64 px at XL). The
   board line and the `SELF TEST` label appear at M and are dropped at S, where
   the version line already names the board.

What never changes: the type ramp itself, 1 px rules, the 8x8 icon grid, one
accent per region, the 2 px accent bar for selection, the hint band at the
bottom. A 7 inch panel is the same instrument with more of it visible.

Measured results, from `Geo`:

```
240x135  S   m4 rail12  2 cols x 4 rows  cell 111x27   pages 2
320x240  M   m4 rail20  3 cols x 5 rows  cell  98x43   pages 1
170x320  S   m4 rail12  2 cols x 8 rows  cell  76x37   pages 1
480x320  L   m6 rail100 3 cols x 5 rows  cell 124x57   pages 1
800x480  L   m6 rail100 3 cols x 5 rows  cell 149x89   detail 240
1024x600 XL  m8 rail136 3 cols x 5 rows  cell 161x113  detail 388
```

## 9. The boot intro

Every firmware in this class opens with something: Bruce draws its logo and a
version, Marauder prints a boot log, Flipper animates a dolphin. SIGNAL gets an
intro that is a real self test, not a decoration, because the same 300 ms is
available and a device that tells you which subsystem failed is worth more than
a logo.

**Purpose.** Identify the device, prove the panel and storage are alive, and
report the state of the radio, the NFC front end and the device key before the
first app opens. The intro is the only place the operator learns that this
build is unprovisioned.

**Stages**, in `Intro.frame`:

| # | stage | what it shows | ends when | budget |
|---|---|---|---|---|
| 1 | mark | wordmark, version, panel size, 1 Hz cursor, device id in hair | 400 ms and at least 2 full frames | 400-600 ms |
| 2 | board | board, panel, bus and profile line | the board profile read returns | 250-400 ms |
| 3 | self test | six rows: DISPLAY, PSRAM, STORAGE, RADIO CC1101, NFC PN532, DEVICE KEY. Each row is drawn when its step returns, with its measured time. The running row shows `....` | the last step returns | 121 ms typical (8+2+31+64+12+4), 400 ms timeout per step |
| 4 | ready | `READY`, scope and key state, `any key` | a key, or 1200 ms | 1200 ms max |
| 5 | fail | the failed row inverse in alert, then what to do about it | the operator holds BOOT | indefinite, never auto-dismissed |

Total on a healthy board: about 1.0 to 2.0 s, and any key at any stage goes
straight to the launcher in the same frame.

**The wordmark.** Stage 1 sets `QAREEN` in the readout face at M and up
(24 px at 320x240, 32 px at 480x320 and 800x480, 64 px at 1024x600) and in the
8x16 title face only at S. This is the one place a measurement face is allowed
to be a title. At 240x135 a 24 px wordmark would eat a sixth of the panel; from
320 wide up the larger mark is what makes the splash land, and a 16 px mark on a
240 tall panel was the weakest frame in the system before this rule. The rest of
the frame is unchanged: version, panel size, a 1 Hz cursor, the device id in
hair at the bottom-right corner.

**The spine.** A 2 px accent bar down the left edge, filled in proportion to
completed steps. It is the only progress indicator in the system and it is
tied one-to-one to real returns. On the fail frame it stops at the failed step,
which is the honest picture: three of six.

**Self-test failure.** The failed row inverts to alert with the word `FAIL`,
the rows after it are left blank in dim rather than marked `SKIPPED`, and the
footer says what happened and what to do: `RADIO CC1101 did not answer on SPI`,
`hold BOOT to continue without radio`. The intro halts. It does not retry, does
not fall through to the launcher, and does not pretend the rest passed.

**Slow panel.** If one full-frame flush measures above 25 ms at boot (the panel
is clocked low, or the bus is shared with an SD card), the intro drops to one
redraw per stage instead of one per step, and the mark dwell doubles to 800 ms.
It never adds animation to cover the wait.

**What the intro must never do:**

- No progress bar or percentage that is not tied to a step that actually
  returned.
- No spinner, no fade, no slide, no logo animation, no sound.
- No step row drawn before its hardware answers.
- No `SKIPPED` on a step that never ran. Blank is the truth.
- No fake `OK` for a subsystem that was not probed.
- No auto-dismiss of a failure, and no key that does nothing.
- No intro on wake from sleep, on app launch, or on a soft reset that keeps
  power. Once per cold boot.
- No stage that delays the operator: any key skips to the launcher, and the
  skip is honoured in the same frame.
- No version splash longer than 600 ms.

**Frame budget at the small end.** The fail frame is the worst case at 240x135:
six rows at 9 px pitch plus two footer lines plus the header block. It is laid
out from the bottom up (footer first, then the rows get what is left), which is
why the failure message is never clipped. At 240x135 the intro carries no board
line and no section label: the version line already names the board, and six
rows are worth more than two headings.

## 10. Motion and refresh

None, with two exceptions: the 1 Hz square cursor on the mark frame, and a
selection that moves in a single frame with no easing.

A tool that does not move reads as hardware. And motion costs bus time: a full
frame is `w * h * 2` bytes, 64.8 KB at 240x135 and 153.6 KB at 320x240, which
is 13 to 6.5 ms at 240x135 and 31 to 15 ms at 320x240 on the 40 to 80 MHz panel
SPI these boards run. A dirty row is 5.8 KB, about 1.2 ms at 40 MHz.

Every screen must be redrawable from data in one pass. That is also the test
for whether a screen belongs in this system: if it cannot be drawn from a
struct of values, the design is hiding state in a widget.

## 11. Implementing it on LVGL

1. `lv_theme_default` is not initialised. A custom theme sets, on every class:
   `radius 0`, `border_width 1`, `shadow_width 0`, `outline_width 0`,
   `pad_all 0`, `margin_all 0`, `anim_duration 0`, `bg_opa COVER`,
   `text_opa COVER`, and the default font to the 1 bpp body face.
2. `hb_geo(w, h)` returns the class, the four faces, the margin, the rail and
   the derived cell metrics. Every screen asks it; no screen hardcodes a
   number. This is the function that makes six panels one product.
3. Fonts, converted and measured (this line was wrong before it was tried):
   `lv_font_conv` does not read BDF. It needs an OpenType file, so the BDFs in
   `fonts/` are reference only. Convert from the Spleen 2.1.0 outlines:

   `lv_font_conv --bpp 1 --size 12 --format lvgl --font spleen-6x12.otf
   --range "0x20-0x7E,0xB7" --lv-font-name hb_font_6x12 --no-compress
   -o hb_font_6x12.c`

   Measured from the converted objects (lv_font_conv 1.5.3, bpp 1): cell
   heights 10 / 12 / 14 / 23 / 30 / 60 and advances 5 / 6 / 8 / 12 / 16 / 32
   for the 5x8 / 6x12 / 8x16 / 12x24 / 16x32 / 32x64 grid. `hb_faces` carries
   these numbers. Spleen (reference material, never linked) publishes no 5x8 outline in any release, so the micro
   face is the 8x16 outline rasterised at 10 px: a known deviation from the 5x8
   design, accepted until it is seen on a panel. No fallbacks.
4. Icons: one byte per row from `hb_icons.h`, blitted as 1 bpp `lv_image_dsc_t`
   at 1x or 2x. Cache the descriptors in a table.
5. Widgets: the sixteen `hb_*` functions in `TOOLKIT.md`, each an `lv_obj` with
   a `LV_EVENT_DRAW_MAIN` handler. No widget class is instantiated.
6. Input: one focus group per screen. Encoder, keyboard and trackball all map
   into it, so navigation is written once.
7. Acceptance: the harness in this folder renders the same screen from the same
   numbers. A diff between a device screenshot and a render is a firmware bug,
   not a design change.
8. `INTEGRATION.md` maps every `hb_*` function to the LVGL 9.2 call it retires,
   and lists what is unproven. Read its second half before you trust the first.

## 12. Do and don't

Do: measure content before placing it, align to the pixel grid, use one accent,
invert for selection, separate with 1 px rules, label with micro capitals, draw
charts from data, paginate when the height runs out, leave space empty when the
content is short.

Don't: round a corner, add a shadow, fade anything, add a second accent, colour
an icon per part, scale or interpolate type, stretch a cell to fill, draw a box
around a list row, put a spinner where a value belongs, let a stock widget into
the build, or ship an intro that lies about a step.

## 13. Files

```
SURVEY.md              what each firmware in the class actually does, from source
TOOLKIT.md             the toolkit decision and the two rejected alternatives
INTEGRATION.md         hb_* to LVGL 9.2 call map, and what is unproven
DESIGN-SYSTEM.md       this document
signal.py              SIGNAL: size classes, four screens, the boot intro
render_signal.py       renders every screen at six panels and the intro storyboard
directions.py          A CONSOLE and B PANEL, kept as the rejected alternatives
render.py              renders A and B at three panels
lib/hbfont.py          BDF parser and the 1 px drawing surface
lib/icons.py           the 8x8 icon set, single source of truth
tools/gen_c.py         generates firmware/hb_icons.h and firmware/hb_theme.h
firmware/              generated C headers: icons as bytes, tokens as RGB565
fonts/                 Spleen BDFs and their licence (reference only, not linked)
renders/signal/        every SIGNAL frame at 1x (real pixels) and 3x
```

Re-render with `python3 render_signal.py` (78 files), or A and B with
`python3 render.py`.
