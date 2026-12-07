#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "lvgl.h"
#include "hb_theme.h"
#include "hb_icons_px.h"
#include "hb_claims.h"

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
    uint16_t row_h;   // the height a row actually gets once the band is divided
    uint8_t two_line; // set when a label on this board needs a second line
    uint16_t cols, cell_w;
    uint16_t scope_h;            /* bottom scope strip; 0 when the header carries it */
    uint8_t rail_in_strip;       /* pillars drawn in the strip rather than in a rail */
} hb_geo_out_t;

void hb_geo(uint16_t w, uint16_t h, hb_geo_out_t *out);

/* Raise the icon box so the largest glyph in the menu fits inside it with a
 * 2 px margin, and recompute everything that depends on it. Icons in this tree
 * are drawn on a coarser grid than the class box, and a glyph bigger than its
 * box is what pushed labels into icons (D3). Call before laying out a grid. */
void hb_geo_fit_icons(hb_geo_out_t *g, uint16_t glyph_px);

/* Rows the content band actually allows for `count` cells. */
uint16_t hb_geo_rows(const hb_geo_out_t *g, uint16_t count);

/* Measured block height for one launcher cell, before any drawing. */
uint16_t hb_measure(const hb_geo_out_t *g);

/* Measured width of a string in a face. Text is measured, never estimated from
 * a character count: the estimate is how "78%" was drawn as "7B%". */
uint16_t hb_text_w(const char *s, const lv_font_t *f);
bool hb_label_needs_two(const hb_geo_out_t *g, const char *label);

/* Layout report: every box, string and glyph this toolkit draws, so the render
 * harness can assert geometry instead of a person checking a picture
 * (docs/LAYOUT.md section 5). Reset at the start of a screen build. */
typedef enum { HB_LAY_BOX = 0, HB_LAY_STRING, HB_LAY_ICON } hb_lay_kind_t;

typedef struct {
    const char *what;
    int16_t x1, y1, x2, y2;
    int16_t text_w;              /* measured width of the string, 0 for a box */
    uint8_t kind;
    uint8_t truncated;
    char text[40];               /* the string drawn, copied: the caller's buffer dies */
} hb_lay_rect_t;

void hb_lay_reset(void);
void hb_lay_add(const char *what, const lv_area_t *a, int text_w, uint8_t kind, uint8_t trunc);
/* The string just recorded. Called straight after hb_lay_add for a string box. */
void hb_lay_text(const char *s);
const hb_lay_rect_t *hb_lay_all(uint16_t *n);

/* Draw primitives. Each is one lv_obj with a DRAW_MAIN handler: no widget
 * class is instantiated, which is the rule the design system sets.
 * Written: hb_row, hb_header, hb_footer, hb_tile, hb_rail.
 * Still to be written: hb_progress, hb_bars, hb_waterfall, hb_scroll,
 * hb_detail, hb_readout, hb_dialog, hb_intro, hb_toast. */
lv_obj_t *hb_row(lv_obj_t *parent, const hb_geo_out_t *g, const char *label,
                 const char *value, bool inverse, int w);
void hb_row_set_value(lv_obj_t *row, const char *value);
/* The value the row is drawing right now, for a test that asserts the screen and
 * not the variable behind it. Valid until that row is set again. */
const char *hb_row_get_value(lv_obj_t *row);
void hb_row_set_inverse(lv_obj_t *row, bool inverse);
/* Per-row colours, for a surface that uses colour to carry a control kind. The
 * defaults are the launcher's; a row that is dim, alert or accent says so here
 * rather than by drawing itself a second time. */
void hb_row_set_colors(lv_obj_t *row, uint32_t fg, uint32_t fg2);

/* One launcher cell. `claim_id` is an id from the claim register; the state of
 * that claim is drawn in the sub-line, and a REFUSED claim makes the tile
 * unopenable no matter what the caller asked for. `sub` is only used when the
 * tile has no claim. */
typedef struct {
    const char *label;
    const char *sub;
    const char *icon;      /* pixel icon key, NULL draws none */
    const char *claim_id;
    bool selected;
    bool locked;           /* unopenable for a reason outside the register */
} hb_tile_cfg_t;

lv_obj_t *hb_tile(lv_obj_t *parent, const hb_geo_out_t *g, const hb_tile_cfg_t *cfg);
bool hb_tile_opens(lv_obj_t *tile);
const char *hb_tile_label(lv_obj_t *tile);
/* Measured height of one tile: the class cell height, or taller when the icon
 * for this key is a 24 grid and the class asks for 16. The grid pitch comes
 * from this, so tiles cannot overlap the row below. */
uint16_t hb_tile_height(const hb_geo_out_t *g, const char *icon);

/* Pillar rail. Icons only below L; icons plus names from L. */
lv_obj_t *hb_rail(lv_obj_t *parent, const hb_geo_out_t *g, const char *const *names,
                  const char *const *icons, uint8_t n, uint8_t active);

/* Status band. The battery figure carries its provenance like any other stat,
 * and the storage tag is drawn only when a volume is actually mounted. The tag
 * says FAT, not SD: the mount is the internal flash partition and there is no
 * SD driver in the tree (B6). */
lv_obj_t *hb_header(lv_obj_t *parent, const hb_geo_out_t *g, const char *id,
                    const char *scope, uint8_t battery, hb_stat_src_t battery_src,
                    bool storage_ok);
lv_obj_t *hb_footer(lv_obj_t *parent, const hb_geo_out_t *g, const char *const *keys,
                    const char *const *acts, uint8_t n);

/* Bar column: one bar per slot, scaled to the largest value in the set, with the
 * selected slot in the accent. Values are copied, so the caller keeps its own
 * buffer and updates with hb_bars_set. */
lv_obj_t *hb_bars(lv_obj_t *parent, uint16_t w, uint16_t h);
void hb_bars_set(lv_obj_t *obj, const uint8_t *values, uint8_t n, int8_t sel);

/* Signal trace: a ring of RSSI samples drawn as a polyline. Real samples only;
 * the caller pushes one per scan poll. */
lv_obj_t *hb_spark(lv_obj_t *parent, uint16_t w, uint16_t h, int8_t lo, int8_t hi);
void hb_spark_push(lv_obj_t *obj, int8_t value);
void hb_spark_clear(lv_obj_t *obj);

// Shorten src until it fits max_px in font f, cutting on a space where there is one and
// marking the cut. Returns true when it had to shorten. One implementation, because a
// second truncation loop in a second file measured the full string on every pass and ran
// the text to nothing (Q45).
bool hb_text_fit(char *dst, size_t dst_n, const char *src, int max_px, const lv_font_t *f);
