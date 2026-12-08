#include "hb_bootanim.h"
#include "hb_widgets.h"
#include <string.h>

/* The identity is the horned form; the plain artwork is the fallback behind the same
 * flag the header uses for it, so the two cannot disagree about which one is drawn. */
#if defined(HB_BOOTPIC_FALLBACK_PLAIN)
#define TD_SHAPE ((const uint8_t *)hb_bootpic_td_plain_shape)
#define TD_ACCENT ((const uint8_t *)hb_bootpic_td_plain_accent)
#define CP_SHAPE ((const uint8_t *)hb_bootpic_cp_plain_shape)
#define CP_ACCENT ((const uint8_t *)hb_bootpic_cp_plain_accent)
#else
#define TD_SHAPE ((const uint8_t *)hb_bootpic_td_shape)
#define TD_ACCENT ((const uint8_t *)hb_bootpic_td_accent)
#define CP_SHAPE ((const uint8_t *)hb_bootpic_cp_shape)
#define CP_ACCENT ((const uint8_t *)hb_bootpic_cp_accent)
#endif

const hb_bootpic_t hb_bootpic_td = {
    .shape = TD_SHAPE, .accent = TD_ACCENT,
    .w = HB_BOOTPIC_TD_W, .h = HB_BOOTPIC_TD_H, .row_bytes = HB_BOOTPIC_TD_ROW_BYTES,
    .x = HB_BOOTPIC_TD_X, .y = HB_BOOTPIC_TD_Y, .eye_ymid = HB_BOOTPIC_TD_EYE_YMID,
};

const hb_bootpic_t hb_bootpic_cp = {
    .shape = CP_SHAPE, .accent = CP_ACCENT,
    .w = HB_BOOTPIC_CP_W, .h = HB_BOOTPIC_CP_H, .row_bytes = HB_BOOTPIC_CP_ROW_BYTES,
    .x = HB_BOOTPIC_CP_X, .y = HB_BOOTPIC_CP_Y, .eye_ymid = HB_BOOTPIC_CP_EYE_YMID,
};

/* The two beats that change the shape of a row - the emerge dither and the slice -
 * pack only the rows that change, into this band. The emerge band is h/13 and the
 * slice band is h/24 (at least 8 px), so 32 rows of 32 bytes covers every panel the
 * picture is fitted to with room to spare. Nothing else here allocates. */
#define BAND_ROWS 32
#define BAND_BYTES 32
static uint8_t s_band[BAND_ROWS * BAND_BYTES];

typedef struct {
    const hb_bootpic_t *pic;
    uint32_t ink, accent;
    int beat;
    lv_timer_t *timer;      /* the walk, NULL when it is not running */
} anim_ctx_t;

static void (*s_done)(void);

/* The 4x4 ordered dither the delivery sheet used, so the emerge line is the one
 * that was approved rather than a second interpretation of it. */
static const uint8_t s_bayer[4][4] = {
    { 0,  8,  2, 10},
    {12,  4, 14,  6},
    { 3, 11,  1,  9},
    {15,  7, 13,  5},
};

#define BIT(row, x) (((row)[(x) >> 3] >> (7 - ((x) & 7))) & 1u)
#define SET(row, x) ((row)[(x) >> 3] |= (uint8_t)(1u << (7 - ((x) & 7))))

/* One block of rows at its true place in the picture, drawn from wherever the rows
 * already are - flash for the beats that only move the pointer, s_band for the two
 * that do not. */
static void blit(lv_layer_t *layer, const lv_area_t *box, const hb_bootpic_t *p,
                 const uint8_t *rows, int y, int n, uint32_t color)
{
    if (n <= 0) return;
    lv_area_t b = *box;
    b.y1 = box->y1 + y;
    b.y2 = b.y1 + n - 1;
    hb_px_blit_bytes(layer, &b, rows, p->w, n, color);
}

static void beat_draw(lv_layer_t *layer, const lv_area_t *box, const anim_ctx_t *c)
{
    const hb_bootpic_t *p = c->pic;
    const hb_anim_beat_t b = hb_anim_beats[c->beat];
    const int stride = p->row_bytes;
    if (b.kind == 0) return;                                  /* dark: the panel, and nothing */

    if (b.kind == 1) {                                        /* emerge */
        const int front = ((int)b.val * p->h + 127) / 255;
        const int band = p->h / HB_ANIM_BAND_DIV ? p->h / HB_ANIM_BAND_DIV : 1;
        if (front < p->h)                                     /* the body below the front line */
            blit(layer, box, p, p->shape + (size_t)front * stride, front, p->h - front, c->ink);
        int y0 = front - band;                                /* and the dithered line above it */
        if (y0 < 0) y0 = 0;
        const int n = front - y0;
        if (n > 0 && n <= BAND_ROWS && stride <= BAND_BYTES) {
            memset(s_band, 0, (size_t)n * stride);
            for (int y = y0; y < front; y++) {
                const uint8_t *src = p->shape + (size_t)y * stride;
                uint8_t *dst = s_band + (size_t)(y - y0) * stride;
                const int d = front - y;                      /* 1 .. band */
                for (int x = 0; x < p->w; x++) {
                    if (!BIT(src, x)) continue;
                    /* bayer/16 < 1 - d/band, compared exactly: no division, no float */
                    if ((int)s_bayer[y & 3][x & 3] * band < 16 * (band - d)) SET(dst, x);
                }
            }
            blit(layer, box, p, s_band, y0, n, c->ink);
        }
        return;
    }

    if (b.kind == 8) {                                        /* slice */
        const int bh = (p->h / HB_ANIM_SLICE_DIV) > HB_ANIM_SLICE_MIN
                     ? (p->h / HB_ANIM_SLICE_DIV) : HB_ANIM_SLICE_MIN;
        const int yc = ((int)b.val * p->h + 127) / 255;
        int ya = yc - bh / 2;
        if (ya < 0) ya = 0;
        int yb = ya + bh;
        if (yb > p->h) yb = p->h;
        const int n = yb - ya;
        if (n <= 0 || n > BAND_ROWS || stride > BAND_BYTES) return;
        /* Both layers: every row outside the band is the picture, untouched, and the
         * rows inside it are the same rows moved HB_ANIM_SLICE_SHIFT px right. The
         * accent is drawn in full here - it is the eyes that slip, not only the body. */
        for (int pass = 0; pass < 2; pass++) {
            const uint8_t *src_rows = pass ? p->accent : p->shape;
            const uint32_t col = pass ? c->accent : c->ink;
            blit(layer, box, p, src_rows, 0, ya, col);
            if (yb < p->h)
                blit(layer, box, p, src_rows + (size_t)yb * stride, yb, p->h - yb, col);
            memset(s_band, 0, (size_t)n * stride);
            for (int y = ya; y < yb; y++) {
                const uint8_t *src = src_rows + (size_t)y * stride;
                uint8_t *dst = s_band + (size_t)(y - ya) * stride;
                for (int x = HB_ANIM_SLICE_SHIFT; x < p->w; x++)
                    if (BIT(src, x - HB_ANIM_SLICE_SHIFT)) SET(dst, x);
            }
            blit(layer, box, p, s_band, ya, n, col);
        }
        return;
    }

    /* body, eyes, hold, eyes off, exit: the picture, and on the exit it travels up */
    const int dy = (b.kind == 7) ? -(((int)b.val * p->h + 127) / 255) : 0;
    const int skip = -dy;                                     /* rows already above the panel */
    const int n = p->h - skip;
    if (n > 0) blit(layer, box, p, p->shape + (size_t)skip * stride, skip + dy, n, c->ink);

    int acc_n = n;
    if (b.kind == 2 || b.kind == 6) acc_n = 0;                /* the sockets leave before the body */
    if (b.kind == 3 && b.val < 255) {                         /* the eyes come up a row at a time */
        const int cut = p->eye_ymid + 1;
        if (cut < acc_n) acc_n = cut;
    }
    if (acc_n > 0) blit(layer, box, p, p->accent + (size_t)skip * stride, skip + dy, acc_n, c->accent);
}

static void anim_draw_cb(lv_event_t *e)
{
    anim_ctx_t *c = (anim_ctx_t *)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!c || !layer) return;
    lv_area_t box;
    lv_obj_get_coords(lv_event_get_target(e), &box);
    beat_draw(layer, &box, c);
}

static void anim_free_cb(lv_event_t *e)
{
    anim_ctx_t *c = (anim_ctx_t *)lv_event_get_user_data(e);
    if (!c) return;
    if (c->timer) lv_timer_del(c->timer);   /* the walk outlives the object otherwise */
    lv_free(c);
}

lv_obj_t *hb_bootanim(lv_obj_t *parent, const hb_bootpic_t *pic, uint32_t ink, uint32_t accent)
{
    if (!parent || !pic) return NULL;
    lv_obj_t *o = lv_obj_create(parent);
    if (!o) return NULL;
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, pic->w, pic->h);
    lv_obj_set_pos(o, pic->x, pic->y);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(o, LV_OBJ_FLAG_CLICKABLE);
    anim_ctx_t *c = (anim_ctx_t *)lv_malloc(sizeof *c);
    if (!c) {
        lv_obj_delete(o);
        return NULL;
    }
    c->pic = pic;
    c->ink = ink;
    c->accent = accent;
    c->beat = 0;
    c->timer = NULL;
    lv_obj_set_user_data(o, c);
    lv_obj_add_event_cb(o, anim_draw_cb, LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(o, anim_free_cb, LV_EVENT_DELETE, c);
    /* The box sits at its absolute position on the panel, whatever padding the
     * parent's style carries: the picture is fitted to the panel, so "at (55,0)"
     * has to mean the panel's 55,0 and not the parent's content corner. */
    lv_obj_update_layout(parent);
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    const int dx = (int)pic->x - (int)a.x1;
    const int dy = (int)pic->y - (int)a.y1;
    if (dx || dy) lv_obj_set_pos(o, lv_obj_get_x(o) + dx, lv_obj_get_y(o) + dy);
    return o;
}

uint16_t hb_bootanim_show(lv_obj_t *obj, int beat)
{
    if (!obj || beat < 0 || beat >= HB_ANIM_BEATS) return 0;
    anim_ctx_t *c = (anim_ctx_t *)lv_obj_get_user_data(obj);
    if (!c) return 0;
    c->beat = beat;
    lv_obj_invalidate(obj);
    return hb_anim_beats[beat].ms;
}

int hb_bootanim_beats(void) { return HB_ANIM_BEATS; }

int hb_bootanim_hold_beat(void)
{
    for (int i = 0; i < HB_ANIM_BEATS; i++)
        if (hb_anim_beats[i].kind == 4) return i;      /* 4: hold, the whole picture */
    return 0;
}

void hb_bootanim_colours(lv_obj_t *obj, uint32_t ink, uint32_t accent)
{
    if (!obj) return;
    anim_ctx_t *c = (anim_ctx_t *)lv_obj_get_user_data(obj);
    if (!c) return;
    c->ink = ink;
    c->accent = accent;
    lv_obj_invalidate(obj);
}

static void anim_tick(lv_timer_t *t)
{
    lv_obj_t *o = (lv_obj_t *)lv_timer_get_user_data(t);
    anim_ctx_t *c = (anim_ctx_t *)lv_obj_get_user_data(o);
    if (!c) {
        lv_timer_del(t);
        return;
    }
    const int next = c->beat + 1;
    if (next >= HB_ANIM_BEATS) {
        c->timer = NULL;
        lv_timer_del(t);
        if (s_done) s_done();
        return;
    }
    const uint16_t ms = hb_bootanim_show(o, next);
    if (ms) lv_timer_set_period(t, ms);
}

void hb_bootanim_start(lv_obj_t *obj, void (*done)(void))
{
    if (!obj) return;
    s_done = done;
    anim_ctx_t *c = (anim_ctx_t *)lv_obj_get_user_data(obj);
    if (!c) return;
    if (c->timer) { lv_timer_del(c->timer); c->timer = NULL; }
    const uint16_t ms = hb_anim_beats[0].ms;
    c->timer = lv_timer_create(anim_tick, ms ? ms : 1, obj);
    if (!c->timer && done) done();
}

void hb_bootanim_stop(lv_obj_t *obj)
{
    if (!obj) return;
    anim_ctx_t *c = (anim_ctx_t *)lv_obj_get_user_data(obj);
    if (!c || !c->timer) return;
    lv_timer_del(c->timer);
    c->timer = NULL;
}
