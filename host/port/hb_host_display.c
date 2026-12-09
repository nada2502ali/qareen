/* Item 7. See hb_host_display.h. */
#include "hb_host_display.h"
#include <stdlib.h>
#include <stdint.h>

static uint32_t *s_fb;
static int s_w;

uint32_t *hb_host_display_fb(void)
{
    return s_fb;
}

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px)
{
    for (int y = area->y1; y <= area->y2; y++) {
        uint32_t *row = &s_fb[(size_t)y * (size_t)s_w];
        uint32_t *src = (uint32_t *)(px + (uint32_t)(y - area->y1) * (area->x2 - area->x1 + 1) * 4);
        for (int x = area->x1; x <= area->x2; x++) row[x] = *src++;
    }
    lv_display_flush_ready(disp);
}

lv_display_t *hb_host_display_init(int w, int h)
{
    if (w <= 0 || h <= 0) return NULL;
    s_w = w;
    s_fb = calloc((size_t)w * (size_t)h, sizeof(uint32_t));
    if (!s_fb) return NULL;
    lv_init();
    lv_display_t *d = lv_display_create((lv_coord_t)w, (lv_coord_t)h);
    if (!d) return NULL;
    const size_t buf_bytes = (size_t)w * 40u * 4u;
    uint8_t *buf = malloc(buf_bytes);
    if (!buf) return NULL;
    lv_display_set_flush_cb(d, flush_cb);
    lv_display_set_buffers(d, buf, NULL, buf_bytes, LV_DISPLAY_RENDER_MODE_PARTIAL);
    return d;
}
