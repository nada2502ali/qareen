/* One row of a 1-bit picture, asked pixel by pixel.
 *
 * hb_px_blit() takes one uint32_t per row and stops at 32 px wide, which is why the boot picture - 210 px
 * of shape on the t-deck - could exist as a header and could not be drawn. A wide picture needs byte rows:
 * (w + 7) / 8 bytes per row, most significant bit first, and the last byte padded with whatever the packer
 * left there.
 *
 * The pixel and the run are here, outside the drawing code, because this is where a 1-bit blitter goes
 * wrong: the boundary between the seventh and eighth pixel of a byte, and the last byte of a row whose width
 * is not a multiple of eight, where the padding bits must not become pixels. Both are pure functions of the
 * bytes, so a suite can prove them without a display.
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Pixel x of a row w wide. Bits past w in the last byte are padding and are never a pixel. */
static inline bool hb_px_bit(const uint8_t *row, int w, int x)
{
    if (!row || x < 0 || x >= w) return false;
    return ((row[x >> 3] >> (7 - (x & 7))) & 1u) != 0;
}

/* How many pixels from x are set and contiguous: the run the blit draws as one rectangle. */
static inline int hb_px_run(const uint8_t *row, int w, int x)
{
    int n = 0;
    while (x + n < w && hb_px_bit(row, w, x + n)) n++;
    return n;
}
