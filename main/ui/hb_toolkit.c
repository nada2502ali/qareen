#include "hb_toolkit.h"
#include "hb_widgets.h"
#include <string.h>
#include <stdio.h>

// Port of docs/UI/signal.py Geo. The rail is measured from the longest pillar
// label rather than being a constant, so a translation that makes a pillar name
// longer widens the rail instead of truncating it.

static const char *PILLARS[] = { "TERMINAL", "WI-FI", "FILES", "MISSION", "SETTINGS" };

void hb_geo(uint16_t w, uint16_t h, hb_geo_out_t *o)
{
    memset(o, 0, sizeof *o);
    o->w = w;
    o->h = h;
    // Class from the short side. Do not derive it by pointer arithmetic on
    // hb_geo_for(): hb_geo_class is a static array in a header, so every
    // translation unit holds its own copy and the pointers are not comparable.
    uint16_t short_side = w < h ? w : h;
    uint8_t idx = 0;
    for (size_t i = 0; i < HB_GEO_CLASS_COUNT; i++) {
        if (short_side <= hb_geo_class[i].short_max) { idx = (uint8_t)i; break; }
        idx = (uint8_t)i;
    }
    if (idx >= HB_FACE_COUNT) idx = HB_FACE_COUNT - 1;
    const hb_geo_t *geo = &hb_geo_class[idx];
    o->cls = idx;
    o->geo = geo;
    o->face = &hb_faces[idx];
    o->m = geo->margin;
    o->icon_px = geo->icon_px;
    o->icon_scale = (uint8_t)(geo->icon_px / HB_ICON_GRID);
    if (o->icon_scale < 1) o->icon_scale = 1;
    o->status_h = o->face->micro.cell_h + 2;
    o->hints_h = o->face->micro.cell_h + 2;
    o->top = o->status_h + 1;
    o->bottom = (uint16_t)(h - o->hints_h - 3);

    o->rail_labels = (geo->rail == 0);
    if (o->rail_labels) {
        o->rail_icon_x = o->m + 2;
        o->rail_label_x = o->rail_icon_x + o->icon_px + 6;
        uint16_t lw = 0;
        for (size_t i = 0; i < sizeof(PILLARS) / sizeof(PILLARS[0]); i++) {
            uint16_t n = (uint16_t)(strlen(PILLARS[i]) * o->face->body.advance);
            if (n > lw) lw = n;
        }
        o->rail = (uint16_t)(o->rail_label_x + lw + o->m);
    } else {
        o->rail = geo->rail;
        o->rail_icon_x = (uint16_t)(geo->margin == 4 ? 2 : 6);
        o->rail_label_x = 0;
    }
    o->x0 = o->rail + 1;
    o->avail = (uint16_t)(w - o->x0 - o->m);

    o->sub = (o->cls != 0);
    o->pad = geo->cell_pad;
    o->gap = geo->cell_gap;
    o->cell_min_w = geo->cell_min_w;
    uint16_t lh = o->rail_labels ? o->face->body.cell_h : o->face->micro.cell_h;
    o->cell_min_h = (uint16_t)(2 * o->pad + o->icon_px + o->gap + lh +
                               (o->sub ? o->face->micro.cell_h + 2 : 0));
    // The side panel only exists if the grid still fits beside it: the design
    // drops it rather than squeezing the launcher into fewer columns.
    o->detail = 0;
    if (geo->detail && o->avail > geo->detail + o->m) {
        uint16_t rest = (uint16_t)(o->avail - geo->detail - o->m);
        if (rest / o->cell_min_w >= 3) o->detail = geo->detail;
    }
    uint16_t grid = (uint16_t)(o->avail - (o->detail ? o->detail + o->m : 0));
    uint16_t cols = o->cell_min_w ? (uint16_t)(grid / o->cell_min_w) : 1;
    if (cols < 1) cols = 1;
    if (cols > 5) cols = 5;
    o->cols = cols;
    o->cell_w = (uint16_t)(grid / cols);
}

uint16_t hb_geo_rows(const hb_geo_out_t *g, uint16_t count)
{
    uint16_t need = (uint16_t)((count + g->cols - 1) / g->cols);
    uint16_t band = (uint16_t)(g->bottom > g->top ? g->bottom - g->top : 0);
    uint16_t max_rows = g->cell_min_h ? (uint16_t)(band / g->cell_min_h) : 1;
    if (max_rows < 1) max_rows = 1;
    return need < max_rows ? need : max_rows;
}

uint16_t hb_measure(const hb_geo_out_t *g) { return g->cell_min_h; }

// ------------------------------------------------------------------ drawing
// A row is drawn, not a widget with states: background, one hairline under it,
// and the 2 px accent at the leading edge when it is the selected one.

typedef struct {
    const char *label;
    const char *value;
    const lv_font_t *lf, *vf;
    uint32_t fg, fg2;
    bool inverse;
} row_ctx_t;

static void row_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    row_ctx_t *c = (row_ctx_t *)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!c || !layer) return;
    lv_area_t box;
    lv_obj_get_coords(obj, &box);
    int h = box.y2 - box.y1 + 1;

    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = 0;
    if (c->inverse) {
        d.bg_opa = LV_OPA_COVER;
        d.bg_color = lv_color_hex(HB_C_TXT);
        lv_draw_rect(layer, &d, &box);
        lv_area_t edge = { box.x1, box.y1, (lv_coord_t)(box.x1 + 1), box.y2 };
        d.bg_color = lv_color_hex(HB_C_CYAN);
        lv_draw_rect(layer, &d, &edge);
    } else {
        lv_area_t rule = { box.x1, (lv_coord_t)(box.y2), box.x2, box.y2 };
        d.bg_opa = LV_OPA_COVER;
        d.bg_color = lv_color_hex(HB_C_LINE);
        lv_draw_rect(layer, &d, &rule);
    }

    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.color = lv_color_hex(c->fg);
    ld.font = c->lf;
    ld.text_local = 1;
    if (c->label) {
        ld.text = c->label;
        lv_area_t a = { (lv_coord_t)(box.x1 + 4), box.y1,
                        (lv_coord_t)(box.x2 - 4), (lv_coord_t)(box.y1 + h - 1) };
        lv_draw_label(layer, &ld, &a);
    }
    if (c->value) {
        ld.color = lv_color_hex(c->fg2);
        ld.font = c->vf;
        ld.text = c->value;
        int vw = (int)strlen(c->value) * (int)(c->vf ? 0 : 0);
        (void)vw;
        lv_area_t a = { (lv_coord_t)(box.x2 - 4 - 200), box.y1,
                        (lv_coord_t)(box.x2 - 4), (lv_coord_t)(box.y1 + h - 1) };
        lv_draw_label(layer, &ld, &a);
    }
}

lv_obj_t *hb_row(lv_obj_t *parent, const hb_geo_out_t *g, const char *label,
                 const char *value, bool inverse, int w)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, g->face->body.cell_h + 6);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    row_ctx_t *c = (row_ctx_t *)lv_malloc(sizeof *c);
    if (!c) { lv_obj_delete(o); return NULL; }
    c->label = label;
    c->value = value;
    c->lf = hb_font_for_cell(g->face->body.cell_h);
    c->vf = hb_font_for_cell(g->face->micro.cell_h);
    c->fg = inverse ? HB_C_BG : HB_C_TXT;
    c->fg2 = inverse ? HB_C_BG : HB_C_TXT2;
    c->inverse = inverse;
    lv_obj_add_event_cb(o, row_draw_cb, LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(o, hb_ctx_free_cb, LV_EVENT_DELETE, c);
    return o;
}

void hb_row_set_value(lv_obj_t *row, const char *value)
{
    if (!row) return;
    row_ctx_t *c = (row_ctx_t *)lv_obj_get_user_data(row);
    if (!c) return;
    c->value = value;
    lv_obj_invalidate(row);
}

void hb_row_set_inverse(lv_obj_t *row, bool inverse)
{
    if (!row) return;
    row_ctx_t *c = (row_ctx_t *)lv_obj_get_user_data(row);
    if (!c) return;
    c->inverse = inverse;
    c->fg = inverse ? HB_C_BG : HB_C_TXT;
    c->fg2 = inverse ? HB_C_BG : HB_C_TXT2;
    lv_obj_invalidate(row);
}

// ---------------------------------------------------------------- header
// Status band: the device on the left, the scope on the right, the battery in
// the far corner. Fields are dropped by width rather than truncated, so a small
// panel shows fewer facts instead of half a word.

typedef struct {
    const char *id, *scope;
    uint8_t battery;
    bool sd_ok;
    const lv_font_t *f;
} header_ctx_t;

static void header_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    header_ctx_t *c = (header_ctx_t *)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!c || !layer) return;
    lv_area_t box;
    lv_obj_get_coords(obj, &box);
    int w = box.x2 - box.x1 + 1;

    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = lv_color_hex(HB_C_BG2);
    d.radius = 0;
    lv_draw_rect(layer, &d, &box);
    lv_area_t rule = { box.x1, box.y2, box.x2, box.y2 };
    d.bg_color = lv_color_hex(HB_C_LINE);
    lv_draw_rect(layer, &d, &rule);

    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.font = c->f;
    ld.text_local = 1;
    if (c->id) {
        ld.text = c->id;
        ld.color = lv_color_hex(HB_C_TXT);
        lv_area_t a = { (lv_coord_t)(box.x1 + 4), box.y1, (lv_coord_t)(box.x1 + w / 2), box.y2 };
        lv_draw_label(layer, &ld, &a);
    }
    char right[24];
    if (w >= 300 && c->scope) {
        ld.text = c->scope;
        ld.color = lv_color_hex(HB_C_TXT2);
        lv_area_t a = { (lv_coord_t)(box.x1 + w / 2), box.y1, (lv_coord_t)(box.x2 - 60), box.y2 };
        lv_draw_label(layer, &ld, &a);
    }
    snprintf(right, sizeof(right), "%u%%%s", (unsigned)c->battery, c->sd_ok ? " SD" : "");
    ld.text = right;
    ld.color = lv_color_hex(c->battery > 30 ? HB_C_OK : HB_C_WARN);
    lv_area_t a2 = { (lv_coord_t)(box.x2 - 58), box.y1, (lv_coord_t)(box.x2 - 4), box.y2 };
    lv_draw_label(layer, &ld, &a2);
}

lv_obj_t *hb_header(lv_obj_t *parent, const hb_geo_out_t *g, const char *id,
                    const char *scope, uint8_t battery, bool sd_ok)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, g->w, g->status_h);
    lv_obj_set_pos(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    header_ctx_t *c = (header_ctx_t *)lv_malloc(sizeof *c);
    if (!c) { lv_obj_delete(o); return NULL; }
    c->id = id;
    c->scope = scope;
    c->battery = battery;
    c->sd_ok = sd_ok;
    c->f = hb_font_for_cell(g->face->micro.cell_h);
    lv_obj_add_event_cb(o, header_draw_cb, LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(o, hb_ctx_free_cb, LV_EVENT_DELETE, c);
    return o;
}

// ---------------------------------------------------------------- footer
// Hint band: the key in accent, the action in dim. Items that do not fit are
// dropped, never clipped mid-word.

typedef struct { const char *keys[4], *acts[4]; uint8_t n; const lv_font_t *f; } footer_ctx_t;

static void footer_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    footer_ctx_t *c = (footer_ctx_t *)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!c || !layer) return;
    lv_area_t box;
    lv_obj_get_coords(obj, &box);
    int w = box.x2 - box.x1 + 1;
    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.font = c->f;
    ld.text_local = 1;
    int x = box.x1 + 4;
    for (uint8_t i = 0; i < c->n; i++) {
        int kw = (int)strlen(c->keys[i]) * c->f->line_height / 2;
        int aw = (int)strlen(c->acts[i]) * c->f->line_height / 2;
        if (x + kw + aw + 12 > box.x2 - 4) break;
        ld.text = c->keys[i];
        ld.color = lv_color_hex(HB_C_CYAN);
        lv_area_t a = { (lv_coord_t)x, box.y1, (lv_coord_t)(x + kw + 2), box.y2 };
        lv_draw_label(layer, &ld, &a);
        x += kw + 4;
        ld.text = c->acts[i];
        ld.color = lv_color_hex(HB_C_TXT2);
        lv_area_t b = { (lv_coord_t)x, box.y1, (lv_coord_t)(x + aw + 2), box.y2 };
        lv_draw_label(layer, &ld, &b);
        x += aw + 12;
    }
    (void)w;
}

lv_obj_t *hb_footer(lv_obj_t *parent, const hb_geo_out_t *g, const char *const *keys,
                    const char *const *acts, uint8_t n)
{
    if (n > 4) n = 4;
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, g->w, g->hints_h);
    lv_obj_set_pos(o, 0, g->h - g->hints_h);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    footer_ctx_t *c = (footer_ctx_t *)lv_malloc(sizeof *c);
    if (!c) { lv_obj_delete(o); return NULL; }
    c->n = n;
    c->f = hb_font_for_cell(g->face->micro.cell_h);
    for (uint8_t i = 0; i < n; i++) { c->keys[i] = keys[i]; c->acts[i] = acts[i]; }
    lv_obj_add_event_cb(o, footer_draw_cb, LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(o, hb_ctx_free_cb, LV_EVENT_DELETE, c);
    return o;
}
