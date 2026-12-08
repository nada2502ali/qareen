# Ghost mark and boot animation: construction

Drawn 8 Dec 2026 by script (Python, nearest-neighbour), not by the firmware render harness.
Palette is the tree's: paper #080B09, ink #E6F0E4, accent #B0FC3A (`hb_theme.h:9,17,21`).
Every pixel below is a whole cell; nothing is resampled or anti-aliased.

## The mark

One silhouette: a dome head, straight sides, a hem of three scallops. Eyes are square-cornered
blocks (cursor cells), a small square mouth, no outline, no shading. Eyes and mouth are holes in
the body, so one ink works on dark and light. In colour the eyes are filled accent.

Grids: 16, 24, 32 (the same three the tree's `hb_logo()` already picks). Above 48 px the 32 grid
is used at 2x, so the boot ghost on 320x240 is 64 px tall. Bit (w-1-x) of row y is pixel x.

| grid | body | eyes (x,y,w,h) | mouth | hem |
|---|---|---|---|---|
| 16 | dome r 6.2 at (8,7.5), rect cols 2-13 rows 7-11 | (4,4,2,4) (10,4,2,4) | none | 3 bumps of 4 cols, depth 2 |
| 24 | dome r 9 at (12,10), rect cols 3-20 rows 10-19 | (6,7,2,5) (15,7,2,5) | (11,14,2,2) | 3 bumps of 6 cols, depth 2 |
| 32 | dome r 12 at (16,13), rect cols 4-27 rows 13-25 | (9,10,3,5) (20,10,3,5) | (15,18,2,3) | 3 bumps of 8 cols, depth 4 |

Hem profile per column, repeated per bump: 32 grid `[0,2,3,4,4,3,2,0]` rows below row 25;
24 grid `[0,1,2,2,1,0]` below row 19; 16 grid `[0,2,2,0]` below row 12.

The exact tables are `hb_ghost_px.h` (attached): three `uint32_t[N]` row tables, verified by
decoding them back and comparing with the drawn masks (all three identical). Target file:
`components/qareen/src/ui/hb_ghost_px.h`, used by `hb_logo()` in `hb_widgets.c:185` in place of
`hb_logo_px.h`. The draw callback paints bits as `fill`, and paints the eye and mouth rects in
`edge` (accent) on top of the hole. One ink: pass `edge` equal to the background.

## The animation

12 frames, 910 ms, panel 320x240, ghost centred at 2x cell (64 px). Same code on 240x135.

| # | ms | what | density /16 | y offset (cells) | eye rows | mouth | flicker |
|---|---|---|---|---|---|---|---|
| 1 | 60 | dark | 0 | 0 | 0 | 0 | 0 |
| 2 | 70 | arrives, low | 4 | +10 | 0 | 0 | 0 |
| 3 | 70 | arrives | 9 | +5 | 0 | 0 | 0 |
| 4 | 70 | solid, at rest | 16 | 0 | 0 | 0 | 0 |
| 5 | 60 | eyes: one line | 16 | 0 | 1 | 0 | 0 |
| 6 | 60 | eyes: three rows | 16 | 0 | 3 | 0 | 0 |
| 7 | 90 | eyes full, mouth | 16 | 0 | 5 | 1 | 0 |
| 8 | 200 | hold | 16 | 0 | 5 | 1 | 0 |
| 9 | 50 | flicker | 16 | 0 | 5 | 1 | 1 |
| 10 | 60 | back | 16 | 0 | 5 | 1 | 0 |
| 11 | 60 | leaves | 10 | -6 | 5 | 1 | 0 |
| 12 | 60 | leaves | 3 | -13 | 5 | 1 | 0 |

Density is an ordered dither on the cell grid: a cell is drawn when `bayer4[y&3][x&3] < density`.
Bayer matrix: `{0,8,2,10},{12,4,14,6},{3,11,1,9},{15,7,13,5}`. It gives 1-bit-style dissolve with
no alpha and no blending. Flicker is a 2-cell shift right with every third cell row dropped (a
scan tear). After frame 12 the launcher is shown.

## Cost

Flash, from the tables (computed, not linked):
- row tables: (16+24+32) rows x 4 B = 288 B
- three `hb_ghost_t` records: about 20 B each, about 60 B
- animation table, 12 x {u16 ms, u8 density, i8 dy, u8 eye_rows, u8 flags} = 72 B; Bayer 16 B
- about 440 B of data. The code to run it is not written, so I give no figure for it.
It replaces the two-layer MONOLITH tables (`hb_logo_px.h`, 2713 bytes of source).

RAM: no frame buffer and no stored frames. Each frame is a redraw of the ghost object's area from
the tables, plus one timer. The area pushed per frame is at most 64 x 90 cells-moved px at 16 bit,
about 11.5 KB through LVGL's existing draw buffer; derived, not measured. At 320x240 a full-screen
redraw is 150 KB, so only the object's area should be invalidated.

## Things the builder and the owner need to know

1. The animation carries no state. The decided motion rule said motion only where it carries
   state (cursor, spine). The owner has overridden that for the ghost; it is his call and I did not
   argue it. It means the rule in `qareen-identity-and-boot.md` section 3.6 is now wrong.
2. As briefed ("then it leaves and the launcher takes its place") the animation replaces the self-test
   and ready frames on the clean path, so nothing on the glass shows the probes any more. The fail
   frame still needs to exist: on a fault the animation must be skipped and the fail frame shown
   at once. Decision for main: does the clean boot keep a one-line status after the ghost, or not?
3. 910 ms is the animation alone. The probes still run, and a slow one would extend the boot.
4. Not verified: none of this is drawn by the firmware. The dither cost per frame on an ESP32-S3 is
   unmeasured. The distinction from Snapchat's ghost rests on construction (square-cornered block
   eyes, a square mouth, a stepped three-scallop hem, filled with no outline). The dome-and-sheet
   silhouette itself is the common ghost shape, and I cannot promise nobody will see the likeness.
