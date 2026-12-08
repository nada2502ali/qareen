/* THE APPROVED FALLBACK for the boot mark. He approved this silhouette and said keep it unless something
 * better is found, so it lives in the repository rather than in a message: do not drift it. The identity work
 * continues in parallel and may replace this file; it is a drop-in row table for that reason, so replacing it
 * is a file swap and not a refactor. Construction, grids and the frame table: docs/DESIGN/BOOT-GHOST.md. */
/* Qareen mark: GHOST. One silhouette per grid, eyes and mouth as rects. Bit (w-1-x) of row y is pixel x. */
#pragma once
#include <stdint.h>

typedef struct { uint8_t x, y, w, h; } hb_ghost_rect_t;
typedef struct { const uint32_t *rows; uint8_t n; hb_ghost_rect_t eye[2]; hb_ghost_rect_t mouth; } hb_ghost_t;

static const uint32_t hb_ghost_16_rows[16] = {
    0x000000u, 0x0003C0u, 0x000FF0u, 0x001FF8u,
    0x001FF8u, 0x003FFCu, 0x003FFCu, 0x003FFCu,
    0x003FFCu, 0x003FFCu, 0x003FFCu, 0x003FFCu,
    0x003FFCu, 0x001BD8u, 0x001998u, 0x000000u,
};
static const uint32_t hb_ghost_24_rows[24] = {
    0x000000u, 0x007E00u, 0x01FF80u, 0x03FFC0u,
    0x07FFE0u, 0x0FFFF0u, 0x0FFFF0u, 0x1FFFF8u,
    0x1FFFF8u, 0x1FFFF8u, 0x1FFFF8u, 0x1FFFF8u,
    0x1FFFF8u, 0x1FFFF8u, 0x1FFFF8u, 0x1FFFF8u,
    0x1FFFF8u, 0x1FFFF8u, 0x1FFFF8u, 0x1FFFF8u,
    0x1FFFF8u, 0x0F3CF0u, 0x061860u, 0x000000u,
};
static const uint32_t hb_ghost_32_rows[32] = {
    0x000000u, 0x07E000u, 0x3FFC00u, 0x7FFE00u,
    0xFFFF00u, 0x1FFFF80u, 0x3FFFFC0u, 0x7FFFFE0u,
    0x7FFFFE0u, 0x7FFFFE0u, 0xFFFFFF0u, 0xFFFFFF0u,
    0xFFFFFF0u, 0xFFFFFF0u, 0xFFFFFF0u, 0xFFFFFF0u,
    0xFFFFFF0u, 0xFFFFFF0u, 0xFFFFFF0u, 0xFFFFFF0u,
    0xFFFFFF0u, 0xFFFFFF0u, 0xFFFFFF0u, 0xFFFFFF0u,
    0xFFFFFF0u, 0xFFFFFF0u, 0xFFFFFF0u, 0x7E7E7E0u,
    0x7E7E7E0u, 0x3C3C3C0u, 0x1818180u, 0x000000u,
};
static const hb_ghost_t hb_ghosts[] = {
    { hb_ghost_16_rows, 16, { { 4,4,2,4 }, { 10,4,2,4 } }, { 0,0,0,0 } },
    { hb_ghost_24_rows, 24, { { 6,7,2,5 }, { 15,7,2,5 } }, { 11,14,2,2 } },
    { hb_ghost_32_rows, 32, { { 9,10,3,5 }, { 20,10,3,5 } }, { 15,18,2,3 } },
};
