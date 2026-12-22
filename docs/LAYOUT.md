# Layout spec: four panels, one grammar

Status: specification, written before implementation. Every number below is either
cited (a source URL) or derived by arithmetic shown in place. Where a number is a
choice rather than a measurement it says so.

This file exists because the first T-Embed frame was rejected and it deserved to be.
Section 1 records what that frame actually did, measured from its pixels, so the
spec answers a real defect list and not a vague impression.

## 1. What the rejected frame did

Frame: `q-tembed-3x.png`, 170x320 portrait, the narrow-board path in
`screen_home.c` plus the narrow tile path in `hb_toolkit.c`. Read at 3x, defect by
defect, in the order they appear on the panel:

| # | Defect | What the pixels show |
|---|---|---|
| D1 | header clipped at both ends | the device id starts left of x=0 ("QA-0A1B3C" loses its first glyph), the battery figure is cut at the right edge ("78%" draws as "7B%") |
| D2 | pillar rail outside the panel | the rail glyphs sit in x 0..15, half of each one clipped by the left edge, and they overlap the tile column instead of sitting beside it |
| D3 | label collides with the icon | in every tile the glyph's bottom rows are overwritten by the label's first row; the icon is drawn taller than the box the label starts below |
| D4 | tile card runs off the right edge | the tile border's right side is at x=169, i.e. at the panel edge with no margin, and is cut |
| D5 | last tile cut by the footer | the fourth tile's lower half is behind the scope strip and the hint row |
| D6 | a number with no marker | the footer reads "1S MORE": a shortened count with nothing saying it was shortened |
| D7 | claim state still absent on one tile | "Sensors" showed NO CLAIM in this frame; the register rows that fix that landed after it |

None of these is a taste problem. Each is a box that is bigger than the space it was
given, or a string that was cut without being measured. That is why the fix is a
spec plus assertions rather than another pass by eye.

## 2. The panels, measured

Diagonal pixel count is `sqrt(w^2+h^2)`; density is that over the diagonal in inches.

| Board id | Panel | Pixels | Native orientation | Diagonal px | Density (ppi) | Physical (mm) |
|---|---|---|---|---|---|---|
| `t-deck` | 2.8" ST7789 IPS | 320x240 | landscape | 400.0 | 142.9 | 56.9 x 42.7 |
| `t-watch-s3` | 1.54" ST7789V IPS | 240x240 | square | 339.4 | 220.4 | 27.7 x 27.7 |
| `t-embed` | 1.9" ST7789V IPS | 320x170 | landscape, used portrait 170x320 | 362.3 | 190.7 | 42.6 x 22.6 |
| `core-s3` | none declared | 320x240 | landscape | 400.0 | 142.9 | assumed = `t-deck` |

Sources: LilyGO wiki for T-Embed (1.9" ST7789V, 320x170, 24-step encoder, 7 RGB)
<https://wiki.lilygo.cc/products/t-embed-series/t-embed/>; LilyGO wiki for T-Deck
(2.8" ST7789, 320x240, trackball, keyboard)
<https://wiki.lilygo.cc/products/t-deck-series/t-deck/>; LilyGO wiki for T-Watch S3
<https://wiki.lilygo.cc/products/t-watch-series/t-watch-s3/> with 240x240 at 220 ppi
from a maintained board config <https://github.com/velijv/LILYGO-T-Watch-S3-ESPHome>.
`core-s3` is the safe default board in `hb_caps.c` and declares no panel of its own,
so it inherits the T-Deck geometry. That is a choice, marked as one.

Input, and this decides what "target" means per board:

| Board | Touch | Encoder | Keyboard | So the target rule is |
|---|---|---|---|---|
| `t-deck` | yes (GT911 on some units) | no | yes | 44 px minimum touch target, focus row for the trackball |
| `t-watch-s3` | yes | no | no | 44 px minimum touch target |
| `t-embed` | **no** | yes, 24 detents + push | no | no tap target exists; the *focus row* is the target and is 44 px tall |
| `core-s3` | no | no | no | serial only; same geometry as `t-deck` |

## 3. Type: the smallest size that is legible at the distance the board is held

The rule, and it is our engineering rule, not a quoted standard: a capital letter
must subtend at least 12 arcmin at the distance the board is actually read from. At
distance `d`, that cap height is `d * tan(12') = d * 0.00349`. Montserrat's cap
height is about 0.70 of its em, and LVGL's built-in faces are 14, 16, 18, 20, 22, 24
px, so the minimum face is the first one whose cap clears the bar.

| Board | Reading distance (choice) | Cap needed (mm) | Em needed (mm) | Em needed (px) | Smallest face | Body face used |
|---|---|---|---|---|---|---|
| `t-deck` | 450 mm, held or on a desk | 1.57 | 2.24 | 12.6 | `montserrat_14` | 16 |
| `t-watch-s3` | 300 mm, on a wrist | 1.05 | 1.50 | 13.0 | `montserrat_14` | 16 |
| `t-embed` | 450 mm, held at arm's length | 1.57 | 2.24 | 16.8 | `montserrat_18` | 18 |
| `core-s3` | 450 mm | 1.57 | 2.24 | 12.6 | `montserrat_14` | 16 |

Consequence worth stating plainly: **the T-Embed cannot carry the same text as the
T-Deck at the same size.** Its density is 1.34x the T-Deck's, so a face that is
comfortable on the T-Deck is 1.34x smaller on the panel in physical terms. That is
the real reason the first attempt was unreadable, before any box was misplaced.

Three roles per board, and nothing else:

| Role | `t-deck` | `t-watch-s3` | `t-embed` | Used for |
|---|---|---|---|---|
| `micro` | 14 | 14 | 14 | claim state under a tile, footer hints, unit suffixes |
| `body` | 16 | 16 | 18 | tile label, list rows, scope line, body text |
| `head` | 20 | 18 | 20 | screen title, device id, section headers |

`micro` at 14 on the T-Embed is below the 18 px bar from the table above. That is
deliberate and it is bounded: `micro` is used only for the claim state, which is a
single word in a fixed vocabulary that the user learns once, and for the footer
hints, which are repeated on every screen. Both are redundant with something larger
on the same screen (the header chip carries the same claim state at `body` size). If
a future string in `micro` is not redundant, it is a defect, not a size question.

## 4. The layout grammar

These hold on every board. Numbers in px unless marked.

**Safe area.** 4 px inside the panel edge on all four sides, because the T-Embed's
front glass has a rounded mask and the T-Deck's bezel clips the outermost row. No
element may have any part outside the panel rect minus this margin (assertion A1).

**Vertical stack.** Header strip, then the content area, then (on narrow boards) the
scope strip, then the footer hint row. Strips have fixed heights so the content area
is predictable:

| Strip | Height |
|---|---|
| header | 26 |
| scope strip (narrow boards only, width < 240) | 20 |
| footer hints | 22 |

**Grid.** Column count is chosen so that a cell is at least 72 px wide and 84 px
tall; the count is the largest that satisfies that, capped at 4. Cell gap 6, cell pad
6. This single rule replaces the ad-hoc "drop a column under 90 px" that produced
D4: the column count is now derived from the panel, not patched when it looks wrong.

Measured from the frames after the implementation, at 1x:

| Board | Columns | Cell | Rows visible | Icon box |
|---|---|---|---|---|
| `t-deck` | 3 | 90 x 64 | 3 | 24 |
| `t-watch-s3` | 2 | 97 x 64 | 3 | 24 |
| `t-embed` | 1 | 129 x 62 | 4 | 24 |

The column counts are lower than the first draft of this table predicted, and the
rule is why: a cell is only worth having if a label fits in it at the size the
panel's density demands, and 78 px cells on the T-Watch produced truncated labels
where 97 px cells do not. The icon box is 24 px on all three because that is the
largest glyph in the menu plus the 2 px margin, set by `hb_geo()` from the glyphs the menu
actually registers rather than assumed from the class. (It used to be a separate pass,
`hb_geo_fit_icons()`; that function had no caller left once the launcher stopped sizing its own
cells and is deleted.)

**Inside a cell**, top to bottom, and this is the part that broke:

1. icon box: the largest glyph in the menu plus 4 px, flush at the cell's top pad
   (set by `hb_geo()`, measured at 24 px on the three boards today). The glyph
   is drawn centred in that box, so its ink can never touch the box edge. The
   first attempt used the class's nominal icon size and the glyphs were 50 percent
   larger than their boxes, which is what put labels on top of icons.
2. label box: starts at `icon_box_bottom + 4`, height = the face's line height.
3. claim box: starts at `label_box_bottom`, height = the `micro` line height.

The label's y is computed from the icon box's bottom edge, never from a hard-coded
offset, and the icon's ink is measured against its box (A2, A3). D3 happened because
the label was placed at a fixed y while the glyph was drawn to its natural height.

**Truncation.** Every string that is drawn into a box is measured first with
`lv_txt_get_size`. If it does not fit, it is cut at the last word boundary that fits
and the string ends with `..` as the marker. A string that was shortened always carries
the marker; a string that was not shortened never carries one. The harness fails a
label whose measured width exceeds its box, and fails a shortened string with no
marker (A4, A6). D6 was a count shortened to fit with the marker lost.

**Targets.** Where the board has touch, every interactive row is at least 44 px tall
and the touchable area is the whole cell, not the icon (A5). Where the board has an
encoder only, the focused row is drawn with a full-width bar at least 44 px tall so
the eye can find it at arm's length; the encoder's focus group is ordered by grid
position so a detent moves one cell, not one pixel.

**Drop order** as the panel narrows, first to go first. This is the whole of "what
the small screen gives up", and each step is a board-level decision recorded here so
it is not re-litigated per screen:

1. the stats column (below 480 px wide)
2. (removed) the side panel, deleted outright under D92: it needed 100 px of
   width to be readable and the widest board leaves 64 px once three columns have
   their room, so it was never a board-level choice but a panel that could not be
3. the pillar rail's labels, leaving icons (below 320)
4. the fourth and third grid columns (below 240 and below 160 respectively)
5. the scope line, which moves from the header to its own strip rather than being dropped (below 240)
6. the footer's third hint, which becomes a count of what is below the fold (below 240)

Never dropped, at any width: the claim state under a tile, the header's device id
and battery figure, the scope state, and at least one hint that names the input.

## 5. Assertions the render harness must enforce

The harness renders each board at 1x and dumps every element's box and every
string's measured width. The checker fails the build on:

| Id | Assertion |
|---|---|
| A1 | every element box lies inside the panel rect inset by the safe area |
| A2 | within a cell, `label_box.top >= icon_box.bottom + gap`; no two text boxes intersect |
| A3 | every icon's ink bbox lies inside its icon box (measured from pixels, not declared) |
| A4 | every drawn string's measured width <= its box width |
| A5 | every interactive row is >= 44 px tall |
| A6 | a shortened string ends with the truncation marker; an unshortened one does not |
| A7 | header and footer text boxes lie inside their strips |
| A8 | contrast between text and its background >= 4.5:1 for `body` and `head` |
| A10 | content boxes lie between the header and footer strips (nothing behind a strip) |
| P1 | no ink in the 4 px margin, measured from the frame's pixels |
| P2 | no icon ink in the gap between the icon box and the label, measured from pixels |
| T1 | no drawn text box ends on the frame's last row |
| T2 | no text box is clipped by an ancestor that does not scroll |
| T3 | no label is cut inside its own box: clip mode with a string wider than the box, a wrapped string taller than the box, or a dot-mode label whose cut edge carries no ink |
| T4 | no text box extends past the panel's left or right edge, drawn or not |
| T5 | no label draws a codepoint the face it is set in has no glyph for |

A1 to A10 read the layout report the toolkit writes beside each frame; P1 and P2
read the pixels, because those two defects are invisible to a report: a glyph
drawn outside its box, and a mark drawn at the panel edge.

Run them with `make -C host/render sweep`, which renders
every scene and every application on every board whose manifest declares a panel size - 185 frames
across five panels - through the same rules, and says out loud which manifest it skipped and why. The sweep is a target rather than a loop in someone's shell history,
because a sweep that has to be remembered gets shortened on a short afternoon.

T5 exists because a face is not obliged to carry every codepoint a label is given. The
faces in use are LVGL's Montserrat, chosen in `hb_theme.c`; an earlier set of Spleen
subsets (reference material, never linked) carried no U+2026, so LVGL drew its fallback box - a hollow rectangle that
reads as a broken character rather than as a boundary in the text. The mark is chosen
per face by asking the face, and any label that would draw a missing codepoint fails
the frame. `host/tests/check_fonts.py` fails when a document here names a family the
theme does not link.

T1 to T4 were added after the t-watch-s3 Mission Center frame earned them: an
activity line whose glyph box ended on the frame's last row, and the same line cut
at the last word that fitted with no mark. Both were invisible to every rule above
because the harness only reported labels wholly inside their parents, so a label
2 px past its parent disappeared from the report and the frame still read as
complete. The report now carries every label with its own measured width, its long
mode, the height its wrapped text needs, and whether an ancestor scrolls.

`make sweep` also runs `make warn`, which compiles each of our own sources at
`-O2` with `-Wformat-truncation=2 -Werror=format-truncation`. The optimisation
level is part of the gate, not a preference: GCC's value-range analysis runs in
the optimiser, so the same flags at `-O1` never fire and `-fsyntax-only` skips the
pass entirely. Do not simplify it to a syntax check. A gate that cannot go red is
the same defect as a checker that cannot see the frame, and this one was added
because a 64-byte line holding four counts passed every host gate and failed the
device build, which carries the same warning behind a `-Werror` the host build had
been hiding with `-w`.

A3 is the one that would have caught D3 and D2 without a human looking: the glyph was
taller than its box, and the rail was outside the panel.

## 6. Open items

- T-Embed pin profile still needs LilyGO's own pin document; pins are not typed from
  memory, and this spec does not change that.
- The rounded corner mask radius on the T-Embed is assumed, not measured, because no
  board is on the bench. The 4 px safe area covers the assumption; when a board
  exists this number gets measured and this line gets deleted.

## 5b. Declared bands: absence is a failure

A margin rule sees ink crossing an edge. It cannot see a fact that was never
drawn, and two of the defects this document was written to prevent were exactly
that: the axes line on a narrow panel and the empty-state line on a short one
both left the screen while every geometric assertion passed.

Every frame therefore declares the bands it must carry. The declaration sits
beside the frame in the harness (`expect_for()` in `host/render/main_render.c`),
so it is reviewed with the layout that has to satisfy it, and it is checked on
every board the frame is rendered at:

- **E1** a declared band is not drawn at all.
- **E2** a declared band is drawn but clipped, by its container or by the panel.
- **E3** two strings are drawn into the same box, by measured label geometry.

The report carries every visible label with its absolute box. A label inside a
hidden object, or one that its container clips, is not a band: it is not
compared with the others, so the check cannot invent an overlap that is not on
the screen. A page whose bands are not declared yet is a page whose layout is
not verified; add them when you touch it.

## 7. The capability pages

Two shapes, both generated from the claim register, both a scrolling column with
8 px of page padding and a 4 px scrollbar.

**The list.** A title row (`CAPABILITIES` in the large face, the row count in the
small face on the right), a count line (`%d absent, %d refused, %d gated, %d stub,
%d built`, counted from the register), then five sections in this order: NOT
PRESENT, REFUSED, GATED, STUB, BUILT. REFUSED is drawn only when a row sits under
it; the other four headings are drawn whether or not they hold a row, because an
empty heading is honest and a missing one makes a reader fill it in themselves.

A row is the id and the name in the extra-small face, with the derived state
beside it or under it. Which of the two is measured, not chosen per board: the
widest label and the widest state are measured in the face the row draws in, and
if they do not fit on one line the state takes the second line. On the 240 px
panels they do not fit - `C30  ASSESSMENT PLANNER` is 176 px and `REFUSED` is 60 -
so the name is never cut to make room for the word. On the 320 px panel they fit
and the row is one line.

**The detail.** One line carrying the id, the name and the derived word, then the
axes in the register's own words (`evidence: NONE confirmation: NONE decision:
REFUSED`), then WHAT IT NEEDS and WHY, each a wrapped paragraph in the small face.

The four-row axes block was tried first and did not survive the 208 px page: four
26 px rows are 104 px of a 208 px page, and the reason the page was opened was
below the fold. One wrapped line costs 28 px and says the same thing.

Both pages are reached from the verdict chip on an app page, which opens that
app's claim, and from the CAPABILITIES row at the top of Settings, which opens the
list. The launcher's register summary panel is not an entry point, and it no
longer exists: it drew only when the board profile declared a side panel, no
profile in this tree did, and the panel needed 100 px of width that no board could
spare (D92).
