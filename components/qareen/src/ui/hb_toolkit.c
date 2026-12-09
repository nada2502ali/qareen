#include "hb_toolkit.h"
#include "hb_utf8.h"
#include "hb_widgets.h"
#include <string.h>
#include <stdio.h>

// Port of docs/UI/signal.py Geo. The rail is measured from the longest pillar
// label rather than being a constant, so a translation that makes a pillar name
// longer widens the rail instead of truncating it.

static const char *PILLARS[] = { "TERMINAL", "WI-FI", "FILES", "MISSION", "SETTINGS" };

// ------------------------------------------------------------------ measuring
// Every string in this file is measured with the face that draws it.

uint16_t hb_text_w(const char *s, const lv_font_t *f)
{
    if (!s || !*s || !f) return 0;
    lv_point_t sz = { 0, 0 };
    lv_text_get_size(&sz, s, f, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    return (uint16_t)(sz.x > 0 ? sz.x : 0);
}

// ------------------------------------------------------------------- report
#define HB_LAY_MAX 320
static hb_lay_rect_t s_lay[HB_LAY_MAX];
static uint16_t s_lay_n;

void hb_lay_reset(void) { s_lay_n = 0; }

void hb_lay_add(const char *what, const lv_area_t *a, int text_w, uint8_t kind, uint8_t trunc)
{
    if (!a || s_lay_n >= HB_LAY_MAX) return;
    // A widget is redrawn when it is invalidated, so the same box arrives more
    // than once. Recording it once keeps the report a description of the frame
    // rather than a log of the draw calls.
    for (uint16_t i = 0; i < s_lay_n; i++) {
        const hb_lay_rect_t *o = &s_lay[i];
        if (o->what == what && o->x1 == (int16_t)a->x1 && o->y1 == (int16_t)a->y1 &&
            o->x2 == (int16_t)a->x2 && o->y2 == (int16_t)a->y2) return;
    }
    hb_lay_rect_t *r = &s_lay[s_lay_n++];
    r->what = what;
    r->x1 = (int16_t)a->x1;
    r->y1 = (int16_t)a->y1;
    r->x2 = (int16_t)a->x2;
    r->y2 = (int16_t)a->y2;
    r->text_w = (int16_t)text_w;
    r->kind = kind;
    r->truncated = trunc;
    r->text[0] = 0;
}

const hb_lay_rect_t *hb_lay_all(uint16_t *n) { if (n) *n = s_lay_n; return s_lay; }

void hb_lay_text(const char *s)
{
    if (!s_lay_n) return;
    // Copied by hand: the compiler refuses snprintf of a 64 byte buffer into a
    // 40 byte one, and it is right to.
    char *d = s_lay[s_lay_n - 1].text;
    size_t i = 0;
    for (; s && s[i] && i + 1 < sizeof s_lay[s_lay_n - 1].text; i++) d[i] = s[i];
    d[i] = 0;
}

// One ellipsis glyph when the face has it, two dots when it does not. The marker
// is part of the promise, so the checker asserts the marker that was actually
// used rather than "something at the end".
static const char *ellipsis_for(const lv_font_t *f)
{
    lv_font_glyph_dsc_t d;
    if (f && lv_font_get_glyph_dsc(f, &d, 0x2026, 0)) return "\xE2\x80\xA6";
    return "..";
}

void hb_geo(uint16_t w, uint16_t h, hb_geo_out_t *o)
{
    memset(o, 0, sizeof *o);
    o->w = w;
    o->h = h;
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
    // docs/LAYOUT.md section 4: 4 px inside the panel edge, because the T-Embed's
    // front glass has a rounded mask and a bezel clips the outermost row.
    o->m = geo->margin < 4 ? 4 : geo->margin;
    o->icon_px = geo->icon_px;
    o->icon_scale = (uint8_t)(geo->icon_px / HB_ICON_GRID);
    if (o->icon_scale < 1) o->icon_scale = 1;
    // Fixed strip heights, so the content band is predictable rather than
    // whatever is left after the strips drew themselves.
    // Strips are sized from the body face, not the micro one: the header carries
    // a device id and a battery figure, and a number read at a glance cannot be
    // set in a face where 5 and S are the same shape.
    // Strip heights come from the face's real line height, not from cell_h: a
    // box shorter than the text it holds is how text ends up outside its strip.
    // One step up from the body face for the strips: at 16 px the pixel face
    // renders 5 and S, 0 and O, 8 and B as the same shape, which the glyph probe
    // in check_layout.py catches. At 20 px they are distinct.
    const lv_font_t *body_f = hb_font_num(o->face->body.cell_h);
    const lv_font_t *micro_f = hb_font_for_cell(o->face->micro.cell_h);
    // docs/LAYOUT.md fixes these strips at 26 and 22; the face's line height is a
    // floor under that, never a replacement for it.
    o->status_h = (uint16_t)(body_f->line_height + 8 < 26 ? 26 : body_f->line_height + 8);
    o->hints_h = (uint16_t)(body_f->line_height + 8 < 22 ? 22 : body_f->line_height + 8);
    bool narrow = (w < 240);
    o->scope_h = narrow ? (uint16_t)(body_f->line_height + 6 < 20 ? 20 : body_f->line_height + 6) : 0;
    o->top = (uint16_t)(o->status_h + 2);
    o->bottom = (uint16_t)(h - o->hints_h - 2 - o->scope_h);

    o->rail_labels = (geo->rail == 0) && !narrow;
    if (o->rail_labels) {
        o->rail_icon_x = (uint16_t)(o->m + 2);
        o->rail_label_x = (uint16_t)(o->rail_icon_x + o->icon_px + 6);
        uint16_t lw = 0;
        for (size_t i = 0; i < sizeof(PILLARS) / sizeof(PILLARS[0]); i++) {
            uint16_t n2 = hb_text_w(PILLARS[i], hb_font_for_cell(o->face->body.cell_h));
            if (n2 > lw) lw = n2;
        }
        o->rail = (uint16_t)(o->rail_label_x + lw + o->m);
    } else {
        // Icons only, and exactly as wide as an icon plus the two margins it
        // sits between. The first T-Embed attempt inherited the wide rail's
        // width and drew its glyphs off the left edge (D2).
        o->rail = (uint16_t)(o->icon_px + 2 * o->m);
        o->rail_icon_x = o->m;
        o->rail_label_x = 0;
    }
    // 4 px between the rail and the content: the active marker sits on the
    // rail's inner edge and 1 px of gap read as a strike-through on the label.
    o->x0 = (uint16_t)(o->rail + 4);
    o->avail = (uint16_t)(w - o->x0 - o->m);

    o->sub = (o->cls != 0) || narrow;
    o->pad = geo->cell_pad;
    o->gap = geo->cell_gap < 4 ? 4 : geo->cell_gap;
    o->cell_min_w = geo->cell_min_w;
    // The claim state shares the label's line as a badge, so the cell is one
    // text line shorter and a small panel gets a fourth row back.
    o->cell_min_h = (uint16_t)(2 * o->pad + o->icon_px + o->gap + body_f->line_height + 2);
    (void)micro_f;
    // No side panel (D92): it needed 100 px of width to be readable and the
    // widest board leaves 64 px once three 72 px columns have their room.
    uint16_t grid = o->avail;
    // Columns: the largest count whose cell is still 72 px wide, capped at four.
    // One column below 240 px, because two 78 px cells cannot hold a label at the
    // size this panel's density demands (docs/LAYOUT.md section 4).
    uint16_t cols = 1;
    if (!narrow) {
        cols = (uint16_t)((grid + o->gap) / (72 + o->gap));
        if (cols < 1) cols = 1;
        if (cols > 4) cols = 4;
    }
    o->cols = cols;
    o->cell_w = (uint16_t)((grid - (cols - 1) * o->gap) / cols);
    // A cell too narrow for a badge beside the name carries the claim state on its
    // own line under the name, and the cell has to be tall enough to hold it.
    if (o->cell_w < 120) o->cell_min_h = (uint16_t)(o->cell_min_h + hb_font_for_cell(10)->line_height);
}

void hb_geo_fit_icons(hb_geo_out_t *g, uint16_t glyph_px)
{
    if (!g || !glyph_px) return;
    uint16_t want = (uint16_t)(glyph_px + 4);
    if (want <= g->icon_px) return;
    g->icon_px = want;
    g->icon_scale = (uint8_t)(g->icon_px / HB_ICON_GRID);
    if (g->icon_scale < 1) g->icon_scale = 1;
    if (g->rail_labels) {
        g->rail_icon_x = (uint16_t)(g->m + 2);
        g->rail_label_x = (uint16_t)(g->rail_icon_x + g->icon_px + 6);
        uint16_t lw = 0;
        for (size_t i = 0; i < sizeof(PILLARS) / sizeof(PILLARS[0]); i++) {
            uint16_t n2 = hb_text_w(PILLARS[i], hb_font_for_cell(g->face->body.cell_h));
            if (n2 > lw) lw = n2;
        }
        g->rail = (uint16_t)(g->rail_label_x + lw + g->m);
    } else {
        g->rail = (uint16_t)(g->icon_px + 2 * g->m);
        g->rail_icon_x = g->m;
    }
    g->x0 = (uint16_t)(g->rail + 4);
    g->avail = (uint16_t)(g->w - g->x0 - g->m);
    g->cell_min_h = (uint16_t)(2 * g->pad + g->icon_px + g->gap +
                               hb_font_for_cell(g->face->body.cell_h)->line_height + 2);
    uint16_t grid = g->avail;
    uint16_t cols = 1;
    if (g->w >= 240) {
        cols = (uint16_t)((grid + g->gap) / (72 + g->gap));
        if (cols < 1) cols = 1;
        if (cols > 4) cols = 4;
    }
    g->cols = cols;
    g->cell_w = (uint16_t)((grid - (cols - 1) * g->gap) / cols);
    if (g->cell_w < 120) g->cell_min_h = (uint16_t)(g->cell_min_h + hb_font_for_cell(10)->line_height);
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
        // The value's measured width is reserved before the label is drawn: two
        // strings in one box is a defect whichever of them is on top, and the
        // label used to run under the value on any row whose name was long.
        int reserve = 0;
        if (c->value[0]) {
            int vw = c->vf ? (int)lv_text_get_width(c->value, (uint32_t)strlen(c->value), c->vf, 0) : 0;
            if (vw > (box.x2 - box.x1) / 2) vw = (box.x2 - box.x1) / 2;
            reserve = vw + 8;
        }
        lv_area_t a = { (lv_coord_t)(box.x1 + 4), box.y1,
                        (lv_coord_t)(box.x2 - 4 - reserve), (lv_coord_t)(box.y1 + h - 1) };
        // Rows are drawn by this handler, not by an lv_label, so they never
        // reached the layout report and a frame checker could not see that an
        // option row was missing. Registering here puts every row in the same
        // report as the rest of the page.
        hb_lay_add("row.label", &a, c->lf ? (int)lv_text_get_width(c->label, (uint32_t)strlen(c->label), c->lf, 0) : 0,
                   HB_LAY_STRING, (int)lv_text_get_width(c->label, (uint32_t)strlen(c->label), c->lf, 0) > (a.x2 - a.x1) ? 1 : 0);   /* Q562: the flag is the label's, whether or not the row has a value */
        hb_lay_text(c->label);
        lv_draw_label(layer, &ld, &a);
    }
    if (c->value[0]) {
        ld.color = lv_color_hex(c->fg2);
        ld.font = c->vf;
        ld.text = c->value;
        // Right-aligned by measured width, not by a fixed 200 px window: the
        // value must not run under the label on a narrow panel.
        const int half = (box.x2 - box.x1) / 2;
        int vw = c->vf ? (int)lv_text_get_width(c->value, (uint32_t)strlen(c->value), c->vf, 0) : 0;
        /* A value wider than half the row is shortened with the face's own marker
         * and drawn from the shortened string, and the report says so. It used to
         * clamp the width, draw the full string into the clamped area and pass
         * trunc=0, so the row showed a value cut mid-glyph and the frame checker
         * was told nothing had been shortened (Q55). The app rows already dot
         * their value; a toolkit row now says the same thing the same way. */
        char vbuf[48];
        bool vcut = false;
        if (c->vf && vw > half) {
            vcut = hb_text_fit(vbuf, sizeof vbuf, c->value, half, c->vf);
            if (vcut) {
                ld.text = vbuf;
                vw = (int)hb_text_w(vbuf, c->vf);
            }
        }
        lv_area_t a = { (lv_coord_t)(box.x2 - 4 - vw), box.y1,
                        (lv_coord_t)(box.x2 - 4), (lv_coord_t)(box.y1 + h - 1) };
        hb_lay_add("row.value", &a, vw, HB_LAY_STRING, vcut ? 1 : 0);
        hb_lay_text(ld.text);
        lv_draw_label(layer, &ld, &a);
    }
}

lv_obj_t *hb_row(lv_obj_t *parent, const hb_geo_out_t *g, const char *label,
                 const char *value, bool inverse, int w)
{
    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    /* A row is the cell plus its padding, and never less than the font's line
     * box plus two: sized to the cell alone it clipped the glyph tops and
     * bottoms, and sized to the line box plus six it wasted four pixels of a
     * 135 px panel per row. The floor is the line box; the density is the cell. */
    {
        int32_t rh = (int32_t)g->face->body.cell_h + 6;
        const int32_t lh = (int32_t)hb_font_for_cell(g->face->body.cell_h)->line_height + 2;
        if (rh < lh) rh = lh;
        lv_obj_set_size(o, w, (lv_coord_t)rh);
    }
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
    // The context is the row's user data as well as its event data, because
    // hb_row_set_value and hb_row_set_inverse look it up that way. They were
    // written to read user data and the row never set it, so both setters were
    // silent no-ops: a live value updated nothing and no one could tell from
    // the code, which is why the app box is the first caller that noticed.
    lv_obj_set_user_data(o, c);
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

/* What the row actually says. Reading the row back is how a test asserts what the
 * screen shows rather than what the code intended to show: the two came apart in
 * app_gpio, where a refused drive still printed "Level 1" (Q80). The pointer is the
 * row's own buffer, valid until the next set on that row. */
const char *hb_row_get_value(lv_obj_t *row)
{
    if (!row) return "";
    row_ctx_t *c = (row_ctx_t *)lv_obj_get_user_data(row);
    return c ? c->value : "";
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

void hb_row_set_colors(lv_obj_t *row, uint32_t fg, uint32_t fg2)
{
    if (!row) return;
    row_ctx_t *c = (row_ctx_t *)lv_obj_get_user_data(row);
    if (!c) return;
    c->fg = fg;
    c->fg2 = fg2;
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
    int pad = 4;

    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = lv_color_hex(HB_C_BG2);
    d.radius = 0;
    lv_draw_rect(layer, &d, &box);
    lv_area_t rule = { box.x1, box.y2, box.x2, box.y2 };
    d.bg_color = lv_color_hex(HB_C_LINE);
    lv_draw_rect(layer, &d, &rule);
    hb_lay_add("header.box", &box, 0, HB_LAY_BOX, 0);

    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.font = c->f;
    ld.text_local = 1;

    // Right side first, measured: the battery figure and the storage tag set the
    // right edge and the id gets what is left. That order is what stops the two
    // meeting in the middle and clipping each other (D1).
    char raw[8], bstr[16];
    snprintf(raw, sizeof raw, "%u%%", (unsigned)c->battery);
    hb_stat_fmt(c->battery_src, raw, bstr, sizeof bstr);
    int bw = (int)hb_text_w(bstr, c->f);
    int bx = box.x2 - pad - bw;
    uint32_t bcol = HB_C_TXT2;
    if (c->battery_src == HB_SRC_MEASURED) bcol = c->battery > 30 ? HB_C_OK : HB_C_WARN;
    ld.text = bstr;
    ld.color = lv_color_hex(bcol);
    // 2 px of vertical padding inside the strip: text ink one pixel from the
    // panel edge is outside the safe area even when the box is inside it.
    lv_area_t a2 = { (lv_coord_t)bx, (lv_coord_t)(box.y1 + 3), (lv_coord_t)(bx + bw), (lv_coord_t)(box.y2 - 3) };
    lv_draw_label(layer, &ld, &a2);
    hb_lay_add("header.battery", &a2, bw, HB_LAY_STRING, 0);
    hb_lay_text(bstr);

    int right_limit = bx;
    int fat_w = (int)hb_text_w("FAT", c->f);
    if (c->storage_ok && (bx - pad - fat_w) > (box.x1 + w / 2)) {
        ld.text = "FAT";
        ld.color = lv_color_hex(HB_C_TXT2);
        lv_area_t a3 = { (lv_coord_t)(bx - pad - fat_w), (lv_coord_t)(box.y1 + 3),
                         (lv_coord_t)(bx - pad), (lv_coord_t)(box.y2 - 3) };
        lv_draw_label(layer, &ld, &a3);
        hb_lay_add("header.fat", &a3, fat_w, HB_LAY_STRING, 0);
        right_limit = bx - pad - fat_w - 4;
    }

    int id_max = right_limit - pad - (box.x1 + pad);
    if (id_max < 8) id_max = 8;
    char idbuf[24];
    bool idt = hb_text_fit(idbuf, sizeof idbuf, c->id, id_max, c->f);
    int iw = (int)hb_text_w(idbuf, c->f);
    if (idbuf[0]) {
        ld.text = idbuf;
        ld.color = lv_color_hex(HB_C_TXT);
        lv_area_t a = { (lv_coord_t)(box.x1 + pad), (lv_coord_t)(box.y1 + 3),
                        (lv_coord_t)(box.x1 + pad + iw), (lv_coord_t)(box.y2 - 3) };
        lv_draw_label(layer, &ld, &a);
        hb_lay_add("header.id", &a, iw, HB_LAY_STRING, (uint8_t)idt);
        hb_lay_text(idbuf);
    }

    // The scope line shares the header only when there is room; on a narrow board
    // it lives in its own strip (docs/LAYOUT.md, drop order).
    int scope_x = box.x1 + pad + iw + 10;
    int scope_max = right_limit - scope_x;
    if (w >= 300 && c->scope[0] && scope_max > 24) {
        char sbuf[40];
        bool st = hb_text_fit(sbuf, sizeof sbuf, c->scope, scope_max, c->f);
        int sw = (int)hb_text_w(sbuf, c->f);
        ld.text = sbuf;
        ld.color = lv_color_hex(HB_C_TXT2);
        lv_area_t a = { (lv_coord_t)scope_x, (lv_coord_t)(box.y1 + 3),
                        (lv_coord_t)(scope_x + sw), (lv_coord_t)(box.y2 - 3) };
        lv_draw_label(layer, &ld, &a);
        hb_lay_add("header.scope", &a, sw, HB_LAY_STRING, (uint8_t)st);
        hb_lay_text(sbuf);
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
    c->f = hb_font_num(g->face->body.cell_h);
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
    int pad = 4, gapx = 12;
    hb_lay_add("footer.box", &box, 0, HB_LAY_BOX, 0);

    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.font = c->f;
    ld.text_local = 1;

    int kw[4] = { 0 }, aw[4] = { 0 }, itemw[4] = { 0 }, total = 0;
    for (uint8_t i = 0; i < c->n; i++) {
        kw[i] = (int)hb_text_w(c->keys[i], c->f);
        aw[i] = (int)hb_text_w(c->acts[i], c->f);
        itemw[i] = kw[i] + (c->keys[i][0] ? 4 : 0) + aw[i] + gapx;
        total += itemw[i];
    }
    // Measured, so "tight" means what it says. When it is tight the first item
    // stays and the last is right-aligned: the last carries the count of what is
    // below the fold, and that count is never the thing that gets cut (D6).
    bool tight = (total + 2 * pad) > w;
    if (tight && c->n >= 2) {
        int x = box.x1 + pad;
        if (c->keys[0][0]) {
            ld.text = c->keys[0];
            ld.color = lv_color_hex(HB_C_CYAN);
            lv_area_t a = { (lv_coord_t)x, (lv_coord_t)(box.y1 + 3), (lv_coord_t)(x + kw[0]), (lv_coord_t)(box.y2 - 3) };
            lv_draw_label(layer, &ld, &a);
            hb_lay_add("footer.key0", &a, kw[0], HB_LAY_STRING, 0);
            hb_lay_text(c->keys[0]);
            x += kw[0] + 4;
        }
        ld.text = c->acts[0];
        ld.color = lv_color_hex(HB_C_TXT2);
        lv_area_t b = { (lv_coord_t)x, (lv_coord_t)(box.y1 + 3), (lv_coord_t)(x + aw[0]), (lv_coord_t)(box.y2 - 3) };
        lv_draw_label(layer, &ld, &b);
        hb_lay_add("footer.act0", &b, aw[0], HB_LAY_STRING, 0);
        hb_lay_text(c->acts[0]);

        uint8_t l = (uint8_t)(c->n - 1);
        char last[32];
        int lw;
        if (c->keys[l][0]) { snprintf(last, sizeof last, "%s %s", c->keys[l], c->acts[l]); lw = kw[l] + 4 + aw[l]; }
        else { snprintf(last, sizeof last, "%s", c->acts[l]); lw = aw[l]; }
        int lx = box.x2 - pad - lw;
        ld.text = last;
        ld.color = lv_color_hex(HB_C_CYAN);
        lv_area_t al = { (lv_coord_t)lx, (lv_coord_t)(box.y1 + 3), (lv_coord_t)(lx + lw), (lv_coord_t)(box.y2 - 3) };
        lv_draw_label(layer, &ld, &al);
        hb_lay_add("footer.last", &al, lw, HB_LAY_STRING, 0);
        hb_lay_text(last);
        return;
    }
    int x = box.x1 + pad;
    for (uint8_t i = 0; i < c->n; i++) {
        if (x + itemw[i] > box.x2 - pad) break;
        if (c->keys[i][0]) {
            ld.text = c->keys[i];
            ld.color = lv_color_hex(HB_C_CYAN);
            lv_area_t a = { (lv_coord_t)x, (lv_coord_t)(box.y1 + 3), (lv_coord_t)(x + kw[i]), (lv_coord_t)(box.y2 - 3) };
            lv_draw_label(layer, &ld, &a);
            hb_lay_add(i == 0 ? "footer.key0" : (i == 1 ? "footer.key1" : "footer.key2"), &a, kw[i], HB_LAY_STRING, 0);
            hb_lay_text(c->keys[i]);
            x += kw[i] + 4;
        }
        ld.text = c->acts[i];
        ld.color = lv_color_hex(HB_C_TXT2);
        lv_area_t b = { (lv_coord_t)x, (lv_coord_t)(box.y1 + 3), (lv_coord_t)(x + aw[i]), (lv_coord_t)(box.y2 - 3) };
        lv_draw_label(layer, &ld, &b);
        hb_lay_add(i == 0 ? "footer.act0" : (i == 1 ? "footer.act1" : "footer.act2"), &b, aw[i], HB_LAY_STRING, 0);
        hb_lay_text(c->acts[i]);
        x += aw[i] + gapx;
    }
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
    uint16_t label_w, sub_w, badge_w;
    uint8_t badge_top;   // 1: badge on the icon's row, 0: on the name's row
    uint8_t label_trunc, sub_trunc;
} tile_ctx_t;

// Cut on a space where one is available: a cell shows fewer words rather than
// half a word, the same rule the header and footer follow.
// Cut on a space where one is available, and measure the result with the face
// rather than guessing. Returns true when the string had to be shortened, so the
// caller records it and the harness can insist the marker is present (A6).
bool hb_text_fit(char *dst, size_t dst_n, const char *src, int max_px, const lv_font_t *f)
{
    if (!dst || dst_n < 5) return false;
    dst[0] = 0;
    if (!src || !*src || !f) return false;
    // Precision-bounded copies: the compiler cannot prove dst_n is large enough
    // for a plain %s, and -Werror=format-truncation is right not to let it pass.
    int dn = (int)(dst_n > 1 ? dst_n - 1 : 0);
    if ((int)hb_text_w(src, f) <= max_px) { snprintf(dst, dst_n, "%.*s", dn, src); return false; }
    char buf[64];
    size_t len = strlen(src);
    for (size_t cut = len ? len - 1 : 0; cut > 0; cut--) {
        size_t c = cut;
        while (c > 0 && src[c] != ' ') c--;
        if (c == 0) c = cut;
        /* The space preference decides where to look; the byte count decides what is safe to keep. A cut that
         * lands inside a character leaves a fragment the face draws as a box, and every page that fits text
         * through here inherits it. */
        c = hb_utf8_prefix(src, c);
        if (c + 5 > sizeof buf) continue;
        snprintf(buf, sizeof buf, "%.*s%s", (int)c, src, ellipsis_for(f));
        if ((int)hb_text_w(buf, f) <= max_px) { snprintf(dst, dst_n, "%.*s", dn, buf); return true; }
    }
    return true;
}

static void tile_draw_cb(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target(e);
    tile_ctx_t *c = (tile_ctx_t *)lv_event_get_user_data(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    if (!c || !layer) return;
    lv_area_t box;
    lv_obj_get_coords(obj, &box);
    hb_lay_add("tile.box", &box, 0, HB_LAY_BOX, 0);

    lv_draw_rect_dsc_t d;
    lv_draw_rect_dsc_init(&d);
    d.radius = 0;
    d.bg_opa = LV_OPA_COVER;
    d.bg_color = lv_color_hex(HB_C_LINE);
    lv_area_t right = { box.x2, box.y1, box.x2, box.y2 };
    lv_draw_rect(layer, &d, &right);
    lv_area_t bottom = { box.x1, box.y2, box.x2, box.y2 };
    lv_draw_rect(layer, &d, &bottom);
    bool focused = c->selected || lv_obj_has_state(obj, LV_STATE_FOCUSED);
    if (focused) {
        d.bg_color = lv_color_hex(HB_C_CYAN);
        lv_area_t edge = { box.x1, box.y1, (lv_coord_t)(box.x1 + 1), box.y2 };
        lv_draw_rect(layer, &d, &edge);
    }

    // Icon box: the class icon size, square, at the cell's top pad. The glyph is
    // centred inside it, and the label's y is computed from the box's bottom edge
    // rather than from the glyph's height, so a taller glyph can never run into
    // the label (D3).
    int ib_px = c->icon_px;
    lv_area_t ib = { (lv_coord_t)(box.x1 + c->pad), (lv_coord_t)(box.y1 + c->pad),
                     (lv_coord_t)(box.x1 + c->pad + ib_px - 1), (lv_coord_t)(box.y1 + c->pad + ib_px - 1) };
    if (c->icon) {
        int gw = c->icon->w * c->icon_scale;
        int gh = c->icon->h * c->icon_scale;
        int gx = ib.x1 + (ib_px - gw) / 2;
        int gy = ib.y1 + (ib_px - gh) / 2;
        lv_area_t ga = { (lv_coord_t)gx, (lv_coord_t)gy, (lv_coord_t)(gx + gw - 1), (lv_coord_t)(gy + gh - 1) };
        hb_px_blit(layer, &ga, c->icon->rows, c->icon->w, c->icon->h, c->icon_scale,
                   c->locked ? HB_C_DISABLED : HB_C_CYAN);
        hb_lay_add("tile.icon", &ga, 0, HB_LAY_ICON, 0);
    }

    lv_draw_label_dsc_t ld;
    lv_draw_label_dsc_init(&ld);
    ld.text_local = 1;
    int ty = ib.y2 + 1 + c->gap;
    if (c->label[0]) {
        ld.text = c->label;
        ld.font = c->lf;
        ld.color = lv_color_hex(c->locked ? HB_C_DISABLED : (focused ? HB_C_CYAN : HB_C_TXT));
        lv_area_t a = { (lv_coord_t)(box.x1 + c->pad), (lv_coord_t)ty,
                        (lv_coord_t)(box.x2 - c->pad - (c->badge_top ? 0 : c->badge_w + 4)),
                        (lv_coord_t)(ty + c->label_h - 1) };
        lv_draw_label(layer, &ld, &a);
        hb_lay_add("tile.label", &a, c->label_w, HB_LAY_STRING, c->label_trunc);
        hb_lay_text(c->label);
    }
    if (c->sub[0]) {
        uint32_t col = HB_C_TXT2;
        if (c->has_claim && c->state != HB_CAP_PROVEN) col = HB_C_WARN;
        ld.text = c->sub;
        ld.font = c->sf;
        ld.color = lv_color_hex(col);
        int bh = c->sf->line_height < c->label_h ? c->sf->line_height : c->label_h;
        lv_area_t a;
        const char *kind;
        if (c->badge_w) {
            int by = ty + (c->label_h - bh) / 2;
            a = (lv_area_t){ (lv_coord_t)(box.x2 - c->pad - c->badge_w), (lv_coord_t)by,
                             (lv_coord_t)(box.x2 - c->pad), (lv_coord_t)(by + bh - 1) };
            kind = "tile.badge";
        } else {
            int by = ty + c->label_h;
            // 4 px per side, not the 3 px the cell pad gives: at 3 the state
            // word sits exactly on the margin line the frame checker draws, and
            // one pixel of ink either way decided the assertion. The rule is
            // right, so the layout moves rather than the rule.
            a = (lv_area_t){ (lv_coord_t)(box.x1 + c->pad + 1), (lv_coord_t)by,
                             (lv_coord_t)(box.x2 - c->pad - 1), (lv_coord_t)(by + bh - 1) };
            kind = "tile.state";
        }
        lv_draw_label(layer, &ld, &a);
        hb_lay_add(kind, &a, c->sub_w, HB_LAY_STRING, c->sub_trunc);
        hb_lay_text(c->sub);
    }
}

uint16_t hb_tile_height(const hb_geo_out_t *g, const char *icon)
{
    // One height for every cell: the icon box is a fixed square, so the grid has
    // a single pitch and rows cannot be ragged.
    (void)icon;
    // The height the band actually hands this row, so the last row is not followed
    // by a strip of unused background.
    return g->row_h ? g->row_h : g->cell_min_h;
}

lv_obj_t *hb_tile(lv_obj_t *parent, const hb_geo_out_t *g, const hb_tile_cfg_t *cfg)
{
    if (!parent || !g || !cfg) return NULL;
    const hb_claim_t *cl = cfg->claim_id ? hb_claim_by_id(cfg->claim_id) : NULL;
    bool locked = cfg->locked || (cl && hb_claim_state(cl) == HB_CAP_REFUSED);

    lv_obj_t *o = lv_obj_create(parent);
    lv_obj_remove_style_all(o);
    lv_obj_set_size(o, g->cell_w, hb_tile_height(g, cfg->icon));
    lv_obj_clear_flag(o, LV_OBJ_FLAG_SCROLLABLE);
    if (!locked) lv_obj_add_flag(o, LV_OBJ_FLAG_CLICKABLE);

    tile_ctx_t *c = (tile_ctx_t *)lv_malloc(sizeof *c);
    if (!c) { lv_obj_delete(o); return NULL; }
    memset(c, 0, sizeof *c);
    // Q565: the face the badge is measured in is the face it is drawn in, chosen here, once, before any of the
    // measurements below. It used to be measured in a fixed 10 px face and then drawn in the micro face
    // (assigned again further down), which is the same object on every shipped board and a different one on class L -
    // a badge sized for one font and set in another. The badge still sits one size under the micro face's own line
    // height, so it fits beside a name in a 90 px cell.
    c->sf = hb_font_for_cell(g->face->micro.cell_h);
    // The badge gets the full state word when it fits in 55 percent of the cell,
    // and the register's short form when it does not. Either way it is the
    // register's vocabulary, not a word this screen invented.
    const hb_cap_state_t st = hb_claim_state(cl);
    const char *state_long = cl ? hb_cap_state_name(st) : (cfg->sub ? cfg->sub : "NO CLAIM");
    const char *state_txt = state_long;
    if (cl && (int)hb_text_w(state_long, c->sf) > (int)(g->cell_w * 55 / 100)) state_txt = hb_cap_state_short(st);
    c->badge_w = (uint16_t)(hb_text_w(state_txt, c->sf) + 2);
    // Where the badge goes depends on the cell. A wide cell (T-Embed, 170 px) has
    // room for the name and the state word on one line, which is what buys the
    // fourth row. A 90 px cell does not: "UNPROV" takes half of it and the name is
    // left with two letters, so there the badge sits on the icon's row, where the
    // icon leaves about 50 px free, and the name keeps the full width below it.
    c->badge_top = 0;
    if (g->cell_w < 120) c->badge_w = 0;
    // The label gets what the badge leaves, minus a 4 px gap: a badge that
    // touches the name reads as part of it.
    // 6 px of slack against the 4 px gap the draw box leaves: the fit is measured
    // against a budget, the box is inclusive, and 1 px of rounding is enough to
    // put a glyph outside it.
    int max_w = (int)g->cell_w - 2 * (int)g->pad
                - (c->badge_top ? 0 : (int)c->badge_w + 6);
    if (max_w < 24) max_w = 24;
    // The label steps down one face before it is cut: "CREDENTIAL CAPTURE" is
    // eighteen characters and the body face fits seventeen at this width, so it
    // is set in the micro face rather than shown as "CREDENTIAL..".
    c->lf = hb_font_for_cell(g->face->body.cell_h);
    c->label_h = c->lf->line_height;
    c->label_trunc = (uint8_t)hb_text_fit(c->label, sizeof c->label, cfg->label, max_w, c->lf);
    // Step down through the smaller faces before cutting. A name with a space in it
    // is not shortened while a face exists that can hold it whole: "Sub-GHz Lab" is
    // 95 px at the body face, 83 at the micro face, and 71 at the small face, which
    // is the one that fits an 81 px cell.
    static const uint8_t k_step[] = { 10, 8 };   // Montserrat 12, then 10
    for (size_t k = 0; k < sizeof k_step / sizeof k_step[0]; k++) {
        // Test the marker, not the length: a truncated "Senso.." is the same length
        // as the word it came from, so a length test stops the step-down early.
        if (!cfg->label || !c->label_trunc) break;
        const lv_font_t *sf = hb_font_for_cell(k_step[k]);
        if (sf == c->lf) continue;
        char alt[28];
        bool at = hb_text_fit(alt, sizeof alt, cfg->label, max_w, sf);
        if (!alt[0]) continue;
        if (!at || strlen(alt) > strlen(c->label)) {
            snprintf(c->label, sizeof c->label, "%s", alt);
            c->lf = sf;
            c->label_h = c->lf->line_height;
            c->label_trunc = (uint8_t)at;
            if (!at) break;
        }
    }
    c->label_w = hb_text_w(c->label, c->lf);
    // Without a badge the state has the whole cell width on its own line. Fitting
    // it to a zero-width badge is what silently emptied it on the 90 px panels.
    int sub_max = c->badge_w ? (int)c->badge_w - 2 : (int)g->cell_w - 2 * (int)g->pad;
    c->sub_trunc = (uint8_t)hb_text_fit(c->sub, sizeof c->sub, state_txt, sub_max, c->sf);
    c->sub_w = hb_text_w(c->sub, c->sf);
    c->has_claim = cl != NULL;
    // A tile with no claim is not a proven one: the derived state for a missing
    // claim is UNPROVEN, and has_claim keeps the badge colour neutral.
    c->state = hb_claim_state(cl);
    c->locked = locked;
    c->selected = cfg->selected;
    c->icon = hb_px_icon(cfg->icon, g->icon_px, &c->icon_scale);
    /* Q565: c->sf is already the micro face - set once, above, before the badge was measured. Re-assigning it here was
     * the second copy of the same decision, and the two disagreed on class L. */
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
            // The active marker sits on the rail's inner edge, not at x=0: a
            // mark at the panel edge is ink in the safe margin (P1).
            d.bg_color = lv_color_hex(HB_C_CYAN);
            lv_area_t edge = { (lv_coord_t)(box.x2 - 3), (lv_coord_t)y, (lv_coord_t)(box.x2 - 2),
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
    /* Q563: int, not int8_t. A span of 128 or more wrapped negative and became 1, which drew every value at the
     * floor - a flat line where the trace had a range. */
    int span = (int)(c->hi - c->lo);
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
