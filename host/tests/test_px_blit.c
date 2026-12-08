// deps: (none)
/* The wide-row blit's two failure points, proved without a display.
 *
 * A 1-bit picture packed as bytes goes wrong in exactly two places: the boundary between the seventh and
 * eighth pixel of a byte, and the last byte of a row whose width is not a multiple of eight, where the
 * packer's padding sits in the same byte as real pixels. hb_px_bit() and hb_px_run() are pure functions of
 * those bytes, so every width that matters - one pixel, one byte, one byte plus one, a byte boundary, a row
 * wider than 32 px which is where hb_px_blit() stopped - is checked against the pattern the packer was told
 * to write. The padding bits are set to 1 deliberately: a blitter that reads them draws pixels that are not
 * in the picture, and that is the defect this suite exists for.
 */
#include <stdio.h>
#include <string.h>
#include <stdint.h>
#include "hb_pxrow.h"

#define MAXW 216
static int passed, failed;

static void ck(int cond, const char *what, int w, int x, int y)
{
    if (cond) { passed++; return; }
    failed++;
    printf("FAIL %s (w=%d x=%d y=%d)\n", what, w, x, y);
}

/* The pattern the packer is told to write: set when this holds. */
static int lit(int x, int y) { return ((x * 3 + y * 5) % 7) < 3; }

int main(void)
{
    static const int widths[] = { 1, 2, 7, 8, 9, 12, 15, 16, 21, 24, 31, 32, 33, 64, 210 };
    uint8_t rows[MAXW];
    for (size_t wi = 0; wi < sizeof widths / sizeof widths[0]; wi++) {
        const int w = widths[wi];
        const int stride = (w + 7) / 8;
        for (int y = 0; y < 4; y++) {
            /* Padding bits past w are 1 on purpose. */
            memset(rows, 0xFF, sizeof rows);
            for (int x = 0; x < stride * 8; x++) {
                const int set = (x < w) ? lit(x, y) : 1;
                if (set) rows[x >> 3] |= (uint8_t)(1u << (7 - (x & 7)));
                else rows[x >> 3] &= (uint8_t)~(1u << (7 - (x & 7)));
            }
            for (int x = 0; x < w; x++)
                ck(hb_px_bit(rows, w, x) == lit(x, y), "pixel matches the pattern", w, x, y);
            /* Past the last pixel, including the padding in the last byte. */
            ck(!hb_px_bit(rows, w, w), "past the last pixel is not a pixel", w, w, y);
            ck(!hb_px_bit(rows, w, -1), "before the first pixel is not a pixel", w, -1, y);
            /* Runs: every start position, compared with the predicate. */
            for (int x = 0; x < w; x++) {
                int want = 0;
                while (x + want < w && lit(x + want, y)) want++;
                ck(hb_px_run(rows, w, x) == want, "run length matches the pattern", w, x, y);
            }
        }
    }

    /* The two named cases, spelled out so a reader sees them without running the loop above. */
    {
        const uint8_t nine[2] = { 0xAA, 0xFF };   /* 1010 1010 1 then seven padding bits */
        ck(hb_px_bit(nine, 9, 0) && !hb_px_bit(nine, 9, 1), "first two pixels of 0xAA", 9, 0, 0);
        ck(hb_px_bit(nine, 9, 6), "the seventh pixel of 0xAA is set", 9, 6, 0);
        ck(!hb_px_bit(nine, 9, 7), "the eighth pixel of 0xAA is clear", 9, 7, 0);
        ck(hb_px_bit(nine, 9, 8), "the first pixel of the second byte is set", 9, 8, 0);
        ck(!hb_px_bit(nine, 9, 9), "the padding bit past a 9 px row is not a pixel", 9, 9, 0);
        ck(hb_px_run(nine, 9, 8) == 1, "the run at the last pixel of a 9 px row is 1", 9, 8, 0);
        const uint8_t all8[1] = { 0xFF };
        ck(hb_px_run(all8, 8, 0) == 8, "a full byte is a run of 8", 8, 0, 0);
        ck(hb_px_run(all8, 7, 0) == 7, "a 7 px row stops at 7 even though the byte is full", 7, 0, 0);
    }

    printf("test_px_blit: %d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
