# Qareen mark - three directions

Every direction is drawn on an integer grid with a single 1 px stroke: no
antialiasing, no greys, palette only (080B09 / E6F0E4 / 5C6C60 / B0FC3A).
Each one ships as a contact sheet at 16, 24, 32 and 64 px on the dark ground,
and as intro stage 1 at 1024x600 with the Spleen wordmark.

## 1. MONOLITH
The ghost kept, machined: a squared arch with a chamfered crown, a straight
hem and two lime slots where the eyes were. Nothing on it is expressive, so it
reads as a plate stamped on the panel.

## 2. Q SIGIL
No ghost: a chamfered seal broken at twelve o'clock, a lime core in the
counter, and the ring's own corner carried out as the Q's leg. A monogram
whose silhouette holds at 16 px.

## 3. BEZEL
Between the two: the ghost's face reduced to a dark plate with one lit top
edge. Its light is a single rule, so it reads as hardware, and its width sits
level with the wordmark.

## Files

    dir1-monolith-sheet.png    dir1-monolith-intro.png
    dir2-q-sigil-sheet.png     dir2-q-sigil-intro.png
    dir3-bezel-sheet.png       dir3-bezel-intro.png
    overview.png               all three at 10x (16 px) and 5x (32 px)
    qareen_logo_gen.py         the generator
    qareen_logo.h              what it emits, ready to include

## Regenerating

    python3 qareen_logo_gen.py emit   --out qareen_logo.h
    python3 qareen_logo_gen.py render --outdir . --font-dir .

`emit` is standard library only. `render` needs Pillow, and the three Spleen
BDFs next to the script (github.com/fcambus/spleen, BSD-2-Clause):
spleen-8x16.bdf for the labels, spleen-16x32.bdf for the version line,
spleen-32x64.bdf for the wordmark.

## Dropping it into the build

    #include "qareen_logo.h"

    const qareen_mark_t *m = qareen_mark_for_px(QAREEN_MARK, px);
    /* m->shape  -> QAREEN_RGB_INK
       m->accent -> QAREEN_RGB_ACCENT
       1bpp, MSB first, row major, stride (w + 7) / 8 */

`QAREEN_MARK` is one line in the header, or override it at build time:
`-DQAREEN_MARK=qareen_q_sigil` / `-DQAREEN_MARK=qareen_bezel`.

64 px is the 32 px master at 2x, so the intro at 64 px needs no separate art,
and 24 px is hand-drawn rather than scaled, because 24 is not a multiple of 16.

Verified: the header compiles clean at `-std=c11 -Wall -Wextra -Werror`, and
`qareen_mark_for_px()` returns the 24 px bitmap for a 24 px request.
