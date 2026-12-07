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

// Strings are copied, never borrowed: a caller may format a value on its own
// stack, and a borrowed pointer there dangles as soon as the caller returns.
// That is exactly how the first version of this screen lost every stat value.
typedef struct {
    char label[32];
    char value[28];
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
    if (c->label[0]) {
        ld.text = c->label;
        lv_area_t a = { (lv_coord_t)(box.x1 + 4), box.y1,
                        (lv_coord_t)(box.x2 - 4), (lv_coord_t)(box.y1 + h - 1) };
        lv_draw_label(layer, &ld, &a);
    }
    if (c->value[0]) {
        ld.color = lv_color_hex(c->fg2);
        ld.font = c->vf;
        ld.text = c->value;
        // Right-aligned by measured width, not by a fixed 200 px window: the
        // value must not run under the label on a narrow panel.
        int vw = c->vf ? (int)lv_text_get_width(c->value, (uint32_t)strlen(c->value), c->vf, 0) : 0;
        if (vw > (box.x2 - box.x1) / 2) vw = (box.x2 - box.x1) / 2;
        lv_area_t a = { (lv_coord_t)(box.x2 - 4 - vw), box.y1,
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
    snprintf(c->label, sizeof c->label, "%s", label ? label : "");
    snprintf(c->value, sizeof c->value, "%s", value ? value : "");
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
    snprintf(c->value, sizeof c->value, "%s", value ? value : "");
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
    char id[20], scope[44];
    uint8_t battery;
    hb_stat_src_t battery_src;
    bool storage_ok;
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
    if (c->id[0]) {
        ld.text = c->id;
        ld.color = lv_color_hex(HB_C_TXT);
        lv_area_t a = { (lv_coord_t)(box.x1 + 4), box.y1, (lv_coord_t)(box.x1 + w / 2), box.y2 };
        lv_draw_label(layer, &ld, &a);
    }
    if (w >= 300 && c->scope[0]) {
        ld.text = c->scope;
        ld.color = lv_color_hex(HB_C_TXT2);
        lv_area_t a = { (lv_coord_t)(box.x1 + w / 2), box.y1, (lv_coord_t)(box.x2 - 80), box.y2 };
        lv_draw_label(layer, &ld, &a);
    }
    // The battery figure goes through hb_stat_fmt, so an unsourced value draws
    // as -- and a declared one as ~78%. A low battery only turns alert when the
    // number was measured: colouring a guess is the same lie as printing it.
    char raw[8], bstr[16];
    snprintf(raw, sizeof raw, "%u%%", (unsigned)c->battery);
    hb_stat_fmt(c->battery_src, raw, bstr, sizeof bstr);
    int bw = (int)lv_text_get_width(bstr, (uint32_t)strlen(bstr), c->f, 0);
    int bx = box.x2 - 4 - bw;
    uint32_t bcol = HB_C_TXT2;
    if (c->battery_src == HB_SRC_MEASURED) bcol = c->battery > 30 ? HB_C_OK : HB_C_WARN;
    ld.text = bstr;
    ld.color = lv_color_hex(bcol);
    lv_area_t a2 = { (lv_coord_t)bx, box.y1, (lv_coord_t)(box.x2 - 4), box.y2 };
    lv_draw_label(layer, &ld, &a2);
    if (c->storage_ok) {
        ld.text = "FAT";
        ld.color = lv_color_hex(HB_C_TXT2);
        lv_area_t a3 = { (lv_coord_t)(bx - 34), box.y1, (lv_coord_t)(bx - 6), box.y2 };
        lv_draw_label(layer, &ld, &a3);
    }
}

lv_obj_t *hb_header(lv_obj_t *parent, const hb_geo_out_t *g, const char *id,
                    const char *scope, uint8_t battery, hb_stat_src_t battery_src,
                    bool storage_ok)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, g->w, g->status_h);
    lv_obj_set_pos(o, 0, 0);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    header_ctx_t *c = (header_ctx_t *)lv_malloc(sizeof *c);
    if (!c) { lv_obj_delete(o); return NULL; }
    snprintf(c->id, sizeof c->id, "%s", id ? id : "");
    snprintf(c->scope, sizeof c->scope, "%s", scope ? scope : "");
    c->battery = battery;
    c->battery_src = battery_src;
    c->storage_ok = storage_ok;
    c->f = hb_font_for_cell(g->face->micro.cell_h);
    lv_obj_add_event_cb(o, header_draw_cb, LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(o, hb_ctx_free_cb, LV_EVENT_DELETE, c);
    return o;
}

// ---------------------------------------------------------------- footer
// Hint band: the key in accent, the action in dim. Items that do not fit are
// dropped, never clipped mid-word.

typedef struct { char keys[4][10], acts[4][24]; uint8_t n; const lv_font_t *f; } footer_ctx_t;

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
    for (uint8_t i = 0; i < n; i++) {
        snprintf(c->keys[i], sizeof c->keys[i], "%s", keys[i] ? keys[i] : "");
        snprintf(c->acts[i], sizeof c->acts[i], "%s", acts[i] ? acts[i] : "");
    }
    lv_obj_add_event_cb(o, footer_draw_cb, LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(o, hb_ctx_free_cb, LV_EVENT_DELETE, c);
    return o;
}

// ---------------------------------------------------------------- tile
// One launcher cell, drawn from the claim register. The sub-line is the state
// of a claim, not a caption somebody typed into a screen: a tile whose claim is
// REFUSED cannot be opened, and hb_tile refuses the click flag itself so a
// caller cannot opt out of that.

typedef struct {
    char label[28];
    char sub[28];
    const hb_px_icon_t *icon;
    uint8_t icon_scale;
    bool selected, locked, has_claim;
    hb_cap_state_t state;
    const lv_font_t *lf, *sf;
    uint16_t pad, gap, icon_px, label_h;
} tile_ctx_t;

// Cut on a space where one is available: a cell shows fewer words rather than
// half a word, the same rule the header and footer follow.
static void fit_text(char *dst, size_t dst_n, const char *src, int max_px, uint8_t advance)
{
    if (!dst || dst_n == 0) return;
    dst[0] = 0;
    if (!src || !advance) return;
    int fit = max_px / advance;
    if (fit < 1) return;
    size_t len = strlen(src);
    if ((int)len <= fit) { snprintf(dst, dst_n, "%s", src); return; }
    if (fit <= 2) return;
    size_t cut = (size_t)(fit - 2);
    while (cut > 0 && src[cut] != ' ') cut--;
    if (cut == 0) cut = (size_t)(fit - 2);
    snprintf(dst, dst_n, "%.*s..", (int)cut, src);
}

static void tile_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    tile_ctx_t *c = (tile_ctx_t *)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!c || !layer) return;
    lv_area_t box;
    lv_obj_get_coords(obj, &box);

    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = 0;
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = lv_color_hex(HB_C_LINE);
    lv_area_t right = { box.x2, box.y1, box.x2, box.y2 };
    lv_draw_rect(layer, &d, &right);
    lv_area_t bottom = { box.x1, box.y2, box.x2, box.y2 };
    lv_draw_rect(layer, &d, &bottom);
    // Focus comes from LVGL's group machinery, so the tile draws the state
    // rather than tracking its own cursor. A refused tile is never in the group.
    bool focused = c->selected || lv_obj_has_state(obj, LV_STATE_FOCUSED);
    if (focused) {
        d.bg_color = lv_color_hex(HB_C_CYAN);
        lv_area_t edge = { box.x1, box.y1, (lv_coord_t)(box.x1 + 1), box.y2 };
        lv_draw_rect(layer, &d, &edge);
    }

    if (c->icon) {
        lv_area_t ib;
        ib.x1 = (lv_coord_t)(box.x1 + c->pad);
        ib.y1 = (lv_coord_t)(box.y1 + c->pad);
        ib.x2 = (lv_coord_t)(ib.x1 + c->icon->w * c->icon_scale - 1);
        ib.y2 = (lv_coord_t)(ib.y1 + c->icon->h * c->icon_scale - 1);
        hb_px_blit(layer, &ib, c->icon->rows, c->icon->w, c->icon->h, c->icon_scale,
                   c->locked ? HB_C_DISABLED : HB_C_CYAN);
    }

    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.text_local = 1;
    int ty = box.y1 + c->pad + c->icon_px + c->gap;
    if (c->label[0]) {
        ld.text = c->label;
        ld.font = c->lf;
        ld.color = lv_color_hex(c->locked ? HB_C_DISABLED : (focused ? HB_C_CYAN : HB_C_TXT));
        lv_area_t a = { (lv_coord_t)(box.x1 + c->pad), (lv_coord_t)ty,
                        (lv_coord_t)(box.x2 - c->pad), (lv_coord_t)(ty + c->label_h) };
        lv_draw_label(layer, &ld, &a);
    }
    if (c->sub[0]) {
        uint32_t col = HB_C_TXT2;
        if (c->has_claim && c->state != HB_CAP_PROVEN) col = HB_C_WARN;
        ld.text = c->sub;
        ld.font = c->sf;
        ld.color = lv_color_hex(col);
        lv_area_t a = { (lv_coord_t)(box.x1 + c->pad),
                        (lv_coord_t)(ty + c->label_h + 1),
                        (lv_coord_t)(box.x2 - c->pad), box.y2 };
        lv_draw_label(layer, &ld, &a);
    }
}

uint16_t hb_tile_height(const hb_geo_out_t *g, const char *icon)
{
    uint8_t scale = 1;
    const hb_px_icon_t *px = hb_px_icon(icon, g->icon_px, &scale);
    uint16_t ic = px ? (uint16_t)(px->h * scale) : g->icon_px;
    if (ic < g->icon_px) ic = g->icon_px;
    return (uint16_t)(2 * g->pad + ic + g->gap + g->face->body.cell_h + g->face->micro.cell_h + 3);
}

lv_obj_t *hb_tile(lv_obj_t *parent, const hb_geo_out_t *g, const hb_tile_cfg_t *cfg)
{
    if (!parent || !g || !cfg) return NULL;
    const hb_claim_t *cl = cfg->claim_id ? hb_claim_by_id(cfg->claim_id) : NULL;
    bool locked = cfg->locked || (cl && cl->state == HB_CAP_REFUSED);

    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, g->cell_w, hb_tile_height(g, cfg->icon));
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    if (!locked) lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);

    tile_ctx_t *c = (tile_ctx_t *)lv_malloc(sizeof *c);
    if (!c) { lv_obj_delete(o); return NULL; }
    memset(c, 0, sizeof *c);
    int max_w = (int)g->cell_w - 2 * (int)g->pad - 2;
    // The label steps down one face before it is cut: "CREDENTIAL CAPTURE" is
    // eighteen characters and the body face fits seventeen at this width, so it
    // is set in the micro face rather than shown as "CREDENTIAL..".
    c->lf = hb_font_for_cell(g->face->body.cell_h);
    c->label_h = g->face->body.cell_h;
    fit_text(c->label, sizeof c->label, cfg->label, max_w, g->face->body.advance);
    if (cfg->label && strlen(cfg->label) > strlen(c->label)) {
        char alt[28];
        fit_text(alt, sizeof alt, cfg->label, max_w, g->face->micro.advance);
        if (strlen(alt) > strlen(c->label)) {
            snprintf(c->label, sizeof c->label, "%s", alt);
            c->lf = hb_font_for_cell(g->face->micro.cell_h);
            c->label_h = g->face->micro.cell_h;
        }
    }
    const char *sub = cl ? hb_cap_state_name(cl->state) : cfg->sub;
    fit_text(c->sub, sizeof c->sub, sub, max_w, g->face->micro.advance);
    c->has_claim = cl != NULL;
    c->state = cl ? cl->state : HB_CAP_PROVEN;
    c->locked = locked;
    c->selected = cfg->selected;
    c->icon = hb_px_icon(cfg->icon, g->icon_px, &c->icon_scale);
    c->sf = hb_font_for_cell(g->face->micro.cell_h);
    c->pad = g->pad;
    c->gap = g->gap;
    c->icon_px = g->icon_px;
    // The context is reachable two ways on purpose: the draw callback gets it as
    // event data, and hb_tile_opens() asks the object itself. Without this the
    // launcher could draw every tile and open none of them.
    lv_obj_set_user_data(o, c);
    lv_obj_add_event_cb(o, tile_draw_cb, LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(o, hb_ctx_free_cb, LV_EVENT_DELETE, c);
    return o;
}

const char *hb_tile_label(lv_obj_t *tile)
{
    if (!tile) return "";
    tile_ctx_t *c = (tile_ctx_t *)lv_obj_get_user_data(tile);
    return c ? c->label : "";
}

bool hb_tile_opens(lv_obj_t *tile)
{
    if (!tile) return false;
    tile_ctx_t *c = (tile_ctx_t *)lv_obj_get_user_data(tile);
    return c && !c->locked;
}

// ---------------------------------------------------------------- rail
// The pillar rail: a hairline down the right edge and one line per pillar. The
// active pillar is the only thing on the screen drawn in the accent.

#define HB_RAIL_MAX 8

typedef struct {
    const char *name[HB_RAIL_MAX];
    const hb_px_icon_t *icon[HB_RAIL_MAX];
    uint8_t scale[HB_RAIL_MAX];
    bool active[HB_RAIL_MAX];
    uint8_t n;
    const lv_font_t *f;
    uint16_t icon_x, label_x, item_h, w;
    bool labels;
} rail_ctx_t;

static void rail_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    rail_ctx_t *c = (rail_ctx_t *)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!c || !layer) return;
    lv_area_t box;
    lv_obj_get_coords(obj, &box);

    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = 0;
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = lv_color_hex(HB_C_LINE);
    lv_area_t rule = { (lv_coord_t)(box.x2), box.y1, (lv_coord_t)(box.x2), box.y2 };
    lv_draw_rect(layer, &d, &rule);

    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.text_local = 1;
    ld.font = c->f;
    for (uint8_t i = 0; i < c->n; i++) {
        int y = box.y1 + i * c->item_h;
        if (y > box.y2) break;
        if (c->active[i]) {
            d.bg_color = lv_color_hex(HB_C_CYAN);
            lv_area_t edge = { box.x1, (lv_coord_t)y, (lv_coord_t)(box.x1 + 1),
                               (lv_coord_t)(y + c->item_h - 1) };
            lv_draw_rect(layer, &d, &edge);
        }
        if (c->icon[i]) {
            lv_area_t ib;
            ib.x1 = (lv_coord_t)(box.x1 + c->icon_x);
            ib.y1 = (lv_coord_t)y;
            ib.x2 = (lv_coord_t)(ib.x1 + c->icon[i]->w * c->scale[i] - 1);
            ib.y2 = (lv_coord_t)(ib.y1 + c->icon[i]->h * c->scale[i] - 1);
            hb_px_blit(layer, &ib, c->icon[i]->rows, c->icon[i]->w, c->icon[i]->h,
                       c->scale[i], c->active[i] ? HB_C_CYAN : HB_C_TXT2);
        }
        if (c->labels && c->name[i]) {
            ld.text = c->name[i];
            ld.color = lv_color_hex(c->active[i] ? HB_C_CYAN : HB_C_TXT2);
            lv_area_t a = { (lv_coord_t)(box.x1 + c->label_x), (lv_coord_t)y,
                            (lv_coord_t)(box.x2 - 2), (lv_coord_t)(y + c->item_h) };
            lv_draw_label(layer, &ld, &a);
        }
    }
}

lv_obj_t *hb_rail(lv_obj_t *parent, const hb_geo_out_t *g, const char *const *names,
                  const char *const *icons, uint8_t n, uint8_t active)
{
    if (!parent || !g) return NULL;
    if (n > HB_RAIL_MAX) n = HB_RAIL_MAX;
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, g->rail, (uint16_t)(g->bottom - g->top));
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_CLICKABLE);

    rail_ctx_t *c = (rail_ctx_t *)lv_malloc(sizeof *c);
    if (!c) { lv_obj_delete(o); return NULL; }
    memset(c, 0, sizeof *c);
    c->n = n;
    c->f = hb_font_for_cell(g->face->body.cell_h);
    c->icon_x = g->rail_icon_x;
    c->label_x = g->rail_label_x;
    c->labels = g->rail_labels != 0;
    c->w = g->rail;
    uint16_t tallest = 0;
    for (uint8_t i = 0; i < n; i++) {
        c->name[i] = names ? names[i] : NULL;
        c->icon[i] = icons ? hb_px_icon(icons[i], g->icon_px, &c->scale[i]) : NULL;
        c->active[i] = (i == active);
        uint16_t ih = c->icon[i] ? (uint16_t)(c->icon[i]->h * c->scale[i]) : 0;
        if (ih > tallest) tallest = ih;
    }
    c->item_h = (uint16_t)(tallest + 10);
    lv_obj_add_event_cb(o, rail_draw_cb, LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(o, hb_ctx_free_cb, LV_EVENT_DELETE, c);
    return o;
}

// ---------------------------------------------------------------- bars
// A bar column for counts per channel. The floor is one pixel, so an empty
// channel reads as empty rather than as absent: a chart that hides zeroes makes
// a busy channel look average.

#define HB_BARS_MAX 16
typedef struct { uint8_t v[HB_BARS_MAX]; uint8_t n; int8_t sel; } bars_ctx_t;

static void bars_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    bars_ctx_t *c = (bars_ctx_t *)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    uint16_t w = (uint16_t)lv_area_get_width(&a);
    uint16_t h = (uint16_t)lv_area_get_height(&a);
    uint8_t n = c->n ? c->n : 1;
    uint16_t gap = 3;
    if ((uint16_t)((gap * (n - 1)) + n) >= w) gap = 1;
    uint16_t bw = (uint16_t)((w - gap * (n - 1)) / n);
    uint8_t mx = 1;
    for (uint8_t i = 0; i < c->n; i++) if (c->v[i] > mx) mx = c->v[i];

    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.radius = 0;
    for (uint8_t i = 0; i < c->n; i++) {
        uint16_t bh = (uint16_t)(((uint32_t)(h - 2) * c->v[i]) / mx);
        if (bh < 1) bh = 1;
        lv_area_t bar = { (lv_coord_t)(a.x1 + i * (bw + gap)), (lv_coord_t)(a.y2 - bh),
                          (lv_coord_t)(a.x1 + i * (bw + gap) + bw - 1), a.y2 };
        d.bg_color = lv_color_hex(i == c->sel ? HB_C_CYAN : HB_C_TXT2);
        lv_draw_rect(layer, &d, &bar);
    }
}

lv_obj_t *hb_bars(lv_obj_t *parent, uint16_t w, uint16_t h)
{
    if (!parent) return NULL;
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    bars_ctx_t *c = (bars_ctx_t *)lv_malloc(sizeof *c);
    if (!c) { lv_obj_delete(o); return NULL; }
    memset(c, 0, sizeof *c);
    c->sel = -1;
    lv_obj_set_user_data(o, c);
    lv_obj_add_event_cb(o, bars_draw_cb, LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(o, hb_ctx_free_cb, LV_EVENT_DELETE, c);
    return o;
}

void hb_bars_set(lv_obj_t *obj, const uint8_t *values, uint8_t n, int8_t sel)
{
    if (!obj || !values) return;
    bars_ctx_t *c = (bars_ctx_t *)lv_obj_get_user_data(obj);
    if (!c) return;
    if (n > HB_BARS_MAX) n = HB_BARS_MAX;
    memcpy(c->v, values, n);
    c->n = n;
    c->sel = sel;
    lv_obj_invalidate(obj);
}

// ---------------------------------------------------------------- spark
// A signal trace. The vertical scale is fixed by the caller (-100 to -30 dBm for
// Wi-Fi), so the shape of the line means the same thing on every screen and a
// flat line at the top is a strong signal, not a full buffer.

#define HB_SPARK_MAX 48
typedef struct { int8_t v[HB_SPARK_MAX]; uint8_t n, head; int8_t lo, hi; } spark_ctx_t;

static void spark_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    spark_ctx_t *c = (spark_ctx_t *)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    if (c->n < 2) return;
    uint16_t w = (uint16_t)lv_area_get_width(&a);
    uint16_t h = (uint16_t)lv_area_get_height(&a);
    lv_draw_line_dsc_t ld;
    lv_draw_line_dsc_init(&ld);
    ld.color = lv_color_hex(HB_C_CYAN);
    // Two pixels: a one-pixel trace on this panel reads as a rule, and a chart
    // nobody can read is the same defect as a number nobody can trust.
    ld.width = 2;
    int8_t span = (int8_t)(c->hi - c->lo);
    if (span <= 0) span = 1;
    lv_point_precise_t prev = { 0, 0 };
    for (uint8_t i = 0; i < c->n; i++) {
        uint8_t idx = (uint8_t)((c->head + HB_SPARK_MAX - c->n + i) % HB_SPARK_MAX);
        int8_t val = c->v[idx];
        if (val < c->lo) val = c->lo;
        if (val > c->hi) val = c->hi;
        lv_point_precise_t p;
        p.x = a.x1 + (lv_coord_t)((uint32_t)i * (w - 1) / (c->n - 1));
        p.y = a.y2 - (lv_coord_t)((uint32_t)(val - c->lo) * (h - 1) / span);
        if (i) { ld.p1 = prev; ld.p2 = p; lv_draw_line(layer, &ld); }
        prev = p;
    }
}

lv_obj_t *hb_spark(lv_obj_t *parent, uint16_t w, uint16_t h, int8_t lo, int8_t hi)
{
    if (!parent) return NULL;
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, w, h);
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    spark_ctx_t *c = (spark_ctx_t *)lv_malloc(sizeof *c);
    if (!c) { lv_obj_delete(o); return NULL; }
    memset(c, 0, sizeof *c);
    c->lo = lo;
    c->hi = hi;
    lv_obj_set_user_data(o, c);
    lv_obj_add_event_cb(o, spark_draw_cb, LV_EVENT_DRAW_MAIN, c);
    lv_obj_add_event_cb(o, hb_ctx_free_cb, LV_EVENT_DELETE, c);
    return o;
}

void hb_spark_push(lv_obj_t *obj, int8_t value)
{
    if (!obj) return;
    spark_ctx_t *c = (spark_ctx_t *)lv_obj_get_user_data(obj);
    if (!c) return;
    c->v[c->head] = value;
    c->head = (uint8_t)((c->head + 1) % HB_SPARK_MAX);
    if (c->n < HB_SPARK_MAX) c->n++;
    lv_obj_invalidate(obj);
}

void hb_spark_clear(lv_obj_t *obj)
{
    if (!obj) return;
    spark_ctx_t *c = (spark_ctx_t *)lv_obj_get_user_data(obj);
    if (!c) return;
    c->n = 0;
    c->head = 0;
    lv_obj_invalidate(obj);
}
