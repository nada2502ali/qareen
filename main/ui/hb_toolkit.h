#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"
#include "hb_theme.h"
#include "hb_icons_px.h"

/* Geometry for one panel. Every number a screen needs comes from here: no
 * screen hardcodes a pixel. Ported from docs/UI/signal.py (class Geo), which is
 * the reference renderer, so a device screenshot and a render can be diffed. */
typedef struct {
    uint16_t w, h;
    uint8_t cls;                 /* index into hb_geo_class and hb_faces */
    const hb_faces_t *face;
    const hb_geo_t *geo;
    uint8_t m;                   /* page margin */
    uint16_t rail;               /* pillar rail width */
    uint8_t rail_labels;         /* icons plus names from L up */
    uint16_t rail_icon_x, rail_label_x;
    uint8_t icon_px, icon_scale;
    uint16_t status_h, hints_h;  /* top and bottom bands */
    uint16_t top, bottom;        /* usable content band, inclusive-ish */
    uint16_t x0, avail;          /* content origin and width */
    uint8_t pad, gap, sub;
    uint16_t cell_min_w, cell_min_h;
    uint16_t detail;             /* side panel width, 0 = none */
    uint16_t cols, cell_w;
} hb_geo_out_t;

void hb_geo(uint16_t w, uint16_t h, hb_geo_out_t *out);

/* Rows the content band actually allows for `count` cells. */
uint16_t hb_geo_rows(const hb_geo_out_t *g, uint16_t count);

/* Measured block height for one launcher cell, before any drawing. */
uint16_t hb_measure(const hb_geo_out_t *g);

/* Draw primitives. Each is one lv_obj with a DRAW_MAIN handler: no widget
 * class is instantiated, which is the rule the design system sets.
 * hb_row is implemented; hb_tile, hb_header, hb_footer, hb_progress, hb_bars,
 * hb_waterfall, hb_scroll, hb_detail, hb_readout, hb_rail, hb_dialog, hb_intro
 * and hb_toast are still to be written. */
lv_obj_t *hb_row(lv_obj_t *parent, const hb_geo_out_t *g, const char *label,
                 const char *value, bool inverse, int w);
void hb_row_set_value(lv_obj_t *row, const char *value);
void hb_row_set_inverse(lv_obj_t *row, bool inverse);

lv_obj_t *hb_header(lv_obj_t *parent, const hb_geo_out_t *g, const char *id,
                    const char *scope, uint8_t battery, bool sd_ok);
lv_obj_t *hb_footer(lv_obj_t *parent, const hb_geo_out_t *g, const char *const *keys,
                    const char *const *acts, uint8_t n);
