#include "hb_screens.h"
#include "hb_caps.h"
#include "hb_toolkit.h"
#include "hb_theme.h"
#include "hb_app.h"
#include "hb_sys.h"
#include "hb_widgets.h"
#include "hb_scope.h"
#include "hb_ui.h"
#include "hb_board_profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The launcher, drawn to the approved sheet: docs/DESIGN/sheet/02-launcher-page-1-of-4.png
 * through 05, one frame per page.
 *
 * What the sheet fixes, and what this file therefore does not decide: four cards a page in
 * two columns, a section line above the grid naming the apps on it, a count line under the
 * grid naming the page and the total, and a footer of three cells that say what the three
 * gestures do on this page rather than what the gestures are. The card is an icon, the app's
 * name and the app's own line under it, and the selected card is filled in the accent.
 *
 * What the sheet cannot fix, and this file has to: its type is 4.2 to 8 px and the tree's
 * smallest face is Montserrat 10, so every line here is one step up and the app's line is
 * three lines rather than the sheet's two. The card keeps the sheet's proportions; the words
 * are the registry's, not a second set written for the screen.
 *
 * One thing this launcher does NOT do any more: the pillar rail. It drew five icons that
 * took no callback, were not in the encoder's cycle, and led nowhere (the "side bar is
 * unreachable" complaint). The sheet's launcher has no rail and neither does this one. */

#define LC_COLS      2
#define LC_ROWS      2
#define LC_PER_PAGE  (LC_COLS * LC_ROWS)
#define LC_MARGIN    5
#define LC_GAP       4
#define LC_HEAD_H    32
#define LC_SECT_H    14
#define LC_COUNT_H   12
#define LC_ICON_PX   28
#define LC_CARD_PAD  6
#define LC_DESC_LINES 3

static uint16_t s_page;
static uint16_t s_pages = 1;
static uint16_t s_tiles;      /* cards this build drew, the count the checker compares */
static uint16_t s_total;      /* every app the menu has, across every page */
static uint16_t s_per_page;   /* apps a page holds */
static char s_more_key[8];
static lv_obj_t *s_first_tile;

typedef struct {
    lv_obj_t *card;
    lv_obj_t *icon;
    lv_obj_t *name;
    lv_obj_t *desc;
    const char *id;
    const char *icon_key;
    uint16_t card_w;
    uint16_t card_h;
} lc_t;

static lc_t s_cards[LC_PER_PAGE];
static uint8_t s_ncards;

/* ------------------------------------------------------------------ one card */

/* The card's own paint. Called on creation and again whenever the selection moves: the icon
 * is an object whose colour is fixed when it is made, so it is remade rather than tinted. */
static void card_paint(lc_t *c, bool sel)
{
    if (!c || !c->card) return;
    const uint32_t bg = sel ? HB_C_BLUE : HB_C_BG2;
    const uint32_t ink = sel ? 0x0D1403 : HB_C_TXT;
    const uint32_t dim = sel ? 0x2B3A08 : HB_C_TXT2;
    lv_obj_set_style_bg_color(c->card, hb_hex(bg), 0);
    lv_obj_set_style_bg_opa(c->card, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(c->card, 6, 0);
    lv_obj_set_style_border_width(c->card, 1, 0);
    lv_obj_set_style_border_color(c->card, hb_hex(sel ? HB_C_BLUE : HB_C_LINE), 0);
    if (c->icon) { lv_obj_delete(c->icon); c->icon = NULL; }
    if (c->icon_key) {
        const hb_icon_t id = hb_icon_from_key(c->icon_key);
        if (id != HB_ICON_NONE) {
            c->icon = hb_icon(c->card, id, LC_ICON_PX, ink);
            if (c->icon) lv_obj_set_pos(c->icon, (lv_coord_t)((c->card_w - LC_ICON_PX) / 2), LC_CARD_PAD);
        }
    }
    if (c->name) {
        lv_obj_set_style_text_color(c->name, hb_hex(ink), 0);
        lv_obj_move_foreground(c->name);
    }
    if (c->desc) {
        lv_obj_set_style_text_color(c->desc, hb_hex(dim), 0);
        lv_obj_move_foreground(c->desc);
    }
}

static void card_focus_cb(lv_event_t *e)
{
    lc_t *c = (lc_t *)lv_event_get_user_data(e);
    card_paint(c, true);
}

static void card_blur_cb(lv_event_t *e)
{
    lc_t *c = (lc_t *)lv_event_get_user_data(e);
    card_paint(c, false);
}

static void card_click_cb(lv_event_t *e)
{
    const char *id = (const char *)lv_event_get_user_data(e);
    if (!id) return;
    hb_ui_open_app(id);
}

/* ------------------------------------------------------------------ the page */

static void strip_build(lv_obj_t *parent, const hb_geo_out_t *g, int16_t h, const char *scope, bool scope_on,
                        const hb_sys_state_t *st)
{
    lv_obj_t *bar = lv_obj_create(parent);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, g->w, h);
    lv_obj_set_pos(bar, 0, 0);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(bar, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(bar, hb_hex(HB_C_LINE), 0);

    const lv_font_t *mf = hb_font_for_cell(g->face->micro.cell_h);
    /* The dot is the scope's state, and it is never the only signal: the words beside it say
     * the same thing, because colour alone fails for a reader who cannot see the difference. */
    lv_obj_t *dot = lv_obj_create(bar);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, 4, 4);
    lv_obj_set_pos(dot, LC_MARGIN, (lv_coord_t)(h / 2 - 2));
    lv_obj_clear_flag(dot, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(dot, hb_hex(scope_on ? HB_C_BLUE : HB_C_LINE), 0);

    lv_obj_t *sl = hb_label(bar, scope, HB_C_TXT2, mf);
    lv_obj_set_pos(sl, LC_MARGIN + 8, (lv_coord_t)((h - mf->line_height) / 2));

    /* Right side: the battery, and only when the board can measure one AND something did.
     *
     * Two conditions, because they are two different facts and only one of them is the HAL's.
     * The board profile knows what the board has - t-embed-cc1101 declares batt_adc -1, which
     * is no charge circuit at all - and the HAL only knows what answered. A host build's HAL
     * answers with a literal and calls it MEASURED, which is how a frame came to draw 78% on a
     * board with no ADC. Asking the profile first means that figure cannot reach the glass on
     * any board, whatever a stub returns. */
    char bat[12];
    const hb_board_profile_t *bp = hb_profile_active();
    const bool has_batt = bp && bp->batt_adc >= 0;
    if (has_batt && st && st->battery_src == HB_SRC_MEASURED) snprintf(bat, sizeof bat, "%u%%", (unsigned)st->battery_pct);
    else snprintf(bat, sizeof bat, "--");
    lv_obj_t *bl = hb_label(bar, bat, HB_C_TXT2, mf);
    lv_obj_set_pos(bl, (lv_coord_t)(g->w - LC_MARGIN - hb_text_w(bat, mf)),
                   (lv_coord_t)((h - mf->line_height) / 2));
}

static void head_build(lv_obj_t *parent, const hb_geo_out_t *g, int16_t y, const char *crumb, const char *title,
                       const char *pos)
{
    const lv_font_t *mf = hb_font_for_cell(g->face->micro.cell_h);
    const lv_font_t *tf = hb_font_for_cell(g->face->title.cell_h);
    int16_t x = LC_MARGIN;
    lv_obj_t *mk = hb_logo(parent, 17, HB_C_TXT, HB_C_BLUE);
    if (mk) lv_obj_set_pos(mk, x, (lv_coord_t)(y + (LC_HEAD_H - 17) / 2));
    x = (int16_t)(x + 17 + 5);
    int16_t right = LC_MARGIN + (pos ? hb_text_w(pos, mf) + 6 : 0);
    int16_t w = (int16_t)(g->w - x - right);
    lv_obj_t *cl = hb_label(parent, crumb, HB_C_TXT2, mf);
    lv_obj_set_pos(cl, x, y + 2);
    lv_obj_set_size(cl, w, mf->line_height);
    lv_label_set_long_mode(cl, LV_LABEL_LONG_DOT);
    lv_obj_t *tl = hb_label(parent, title, HB_C_TXT, tf);
    lv_obj_set_pos(tl, x, (lv_coord_t)(y + 2 + mf->line_height));
    lv_obj_set_size(tl, w, tf->line_height);
    if (pos) {
        lv_obj_t *pl = hb_label(parent, pos, HB_C_BLUE, mf);
        lv_obj_set_pos(pl, (lv_coord_t)(g->w - LC_MARGIN - hb_text_w(pos, mf)), y + 2);
    }
}

/* Two lines a cell: the gesture on the first, what it does here on the second. One line could
 * not hold "PRESS OPEN" in a 56 px cell at the smallest face the tree has, and the fix is the
 * word count rather than a face the device cannot read at arm's length. */
static void footer_build(lv_obj_t *parent, const hb_geo_out_t *g, int16_t y, int16_t h,
                         const char *const *keys, const char *const *acts, const uint32_t *cols, uint8_t n)
{
    const lv_font_t *mf = hb_font_for_cell(g->face->micro.cell_h);
    lv_obj_t *bar = lv_obj_create(parent);
    lv_obj_remove_style_all(bar);
    lv_obj_set_size(bar, g->w, h);
    lv_obj_set_pos(bar, 0, y);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_clear_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_bg_color(bar, hb_hex(0x050605), 0);
    lv_obj_set_style_bg_opa(bar, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(bar, 1, 0);
    lv_obj_set_style_border_side(bar, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_border_color(bar, hb_hex(HB_C_LINE), 0);
    const int16_t cw = (int16_t)(g->w / (n ? n : 1));
    for (uint8_t i = 0; i < n; i++) {
        lv_obj_t *cell = lv_obj_create(bar);
        lv_obj_remove_style_all(cell);
        lv_obj_set_size(cell, cw, h);
        lv_obj_set_pos(cell, (lv_coord_t)(i * cw), 0);
        lv_obj_clear_flag(cell, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(cell, LV_OBJ_FLAG_CLICKABLE);
        if (i) {
            lv_obj_set_style_border_width(cell, 1, 0);
            lv_obj_set_style_border_side(cell, LV_BORDER_SIDE_LEFT, 0);
            lv_obj_set_style_border_color(cell, hb_hex(0x161A14), 0);
        }
        const int16_t y1 = (int16_t)((h - 2 * mf->line_height) / 2);
        lv_obj_t *k = hb_label(cell, keys[i], HB_C_TXT2, mf);
        lv_obj_set_pos(k, (lv_coord_t)((cw - hb_text_w(keys[i], mf)) / 2), y1);
        lv_obj_t *l = hb_label(cell, acts[i], cols[i], mf);
        lv_obj_set_pos(l, (lv_coord_t)((cw - hb_text_w(acts[i], mf)) / 2), (lv_coord_t)(y1 + mf->line_height));
    }
}

void hb_screen_home_build(lv_obj_t *parent)
{
    s_first_tile = NULL;
    s_ncards = 0;
    memset(s_cards, 0, sizeof s_cards);
#ifdef HB_HOST_BUILD
    /* The harness names the page it renders, so a checker can walk every page of every board.
     * A device has no such variable: it starts on page 0 and the turn is the only thing that
     * moves it. */
    {
        const char *pg = getenv("HB_HOME_PAGE");
        if (pg && pg[0]) s_page = (uint16_t)atoi(pg);
    }
#endif
    s_tiles = 0;
    const hb_sys_state_t *st = hb_sys_state();
    lv_display_t *disp = lv_display_get_default();
    int32_t W = disp ? lv_display_get_horizontal_resolution(disp) : lv_obj_get_width(parent);
    int32_t H = disp ? lv_display_get_vertical_resolution(disp) : lv_obj_get_height(parent);
    if (W <= 0 || H <= 0) return;
    hb_geo_out_t g;
    hb_geo((uint16_t)W, (uint16_t)H, &g);
    hb_lay_reset();

    lv_obj_set_size(parent, W, H);
    lv_obj_set_pos(parent, 0, 0);
    lv_obj_set_style_bg_color(parent, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    const int16_t status_h = (int16_t)g.status_h;
    const int16_t foot_h = (int16_t)g.hints_h;
    if (status_h + LC_HEAD_H + LC_SECT_H + 2 * (LC_CARD_PAD + LC_ICON_PX + 2 + 20 + LC_DESC_LINES * 12) + foot_h + LC_COUNT_H > H) {
        /* A panel too short for four cards draws what it can rather than overlapping them;
         * the sheet's launcher is the 170x320 class and that is where it is measured. */
    }

    /* --- the menu: which apps this board admits, in registry order */
    uint16_t avail = 0;
    for (size_t i = 0; i < hb_app_count(); i++) {
        const hb_app_t *a = hb_app_at(i);
        if (a && hb_caps_app_available(a->id)) avail++;
    }
    s_total = avail;
    s_per_page = LC_PER_PAGE;
    s_pages = avail ? (uint16_t)((avail + LC_PER_PAGE - 1) / LC_PER_PAGE) : 1;
    if (s_page >= s_pages) s_page = 0;
    const uint16_t first = (uint16_t)(s_page * LC_PER_PAGE);

    /* --- status strip */
    char scope[32];
    const hb_scope_t *sc = hb_scope_current();
    bool scope_on = false;
    if (hb_scope_confirmed() && sc) {
        snprintf(scope, sizeof scope, "%.20s", sc->cidr);
        scope_on = true;
    } else if (hb_scope_active()) {
        snprintf(scope, sizeof scope, "AWAITING CONFIRM");
        scope_on = true;
    } else {
        snprintf(scope, sizeof scope, "NO SCOPE");
    }
    strip_build(parent, &g, status_h, scope, scope_on, st);

    /* --- head: the mark, where you are, what this page is, and which page of how many */
    char pos[12];
    snprintf(pos, sizeof pos, "%u/%u", (unsigned)(s_page + 1), (unsigned)s_pages);
    head_build(parent, &g, status_h, "QAREEN > HOME", "APPS", pos);

    /* --- the section line names the range this page holds, cut from the list itself */
    {
        const lv_font_t *mf = hb_font_for_cell(g.face->micro.cell_h);
        char sect[24];
        uint16_t last = (uint16_t)(first + LC_PER_PAGE < avail ? first + LC_PER_PAGE : avail);
        if (avail) snprintf(sect, sizeof sect, "APPS %u-%u", (unsigned)(first + 1), (unsigned)last);
        else snprintf(sect, sizeof sect, "NO APPS ON THIS BOARD");
        lv_obj_t *l = hb_label(parent, sect, HB_C_BLUE, mf);
        lv_obj_set_pos(l, LC_MARGIN, (lv_coord_t)(status_h + LC_HEAD_H + 1));
    }

    const int16_t grid_top = (int16_t)(status_h + LC_HEAD_H + LC_SECT_H);
    const int16_t count_y = (int16_t)(H - foot_h - LC_COUNT_H);
    const int16_t card_w = (int16_t)((W - 2 * LC_MARGIN - LC_GAP) / LC_COLS);
    const int16_t card_h = (int16_t)((count_y - grid_top - LC_GAP) / LC_ROWS);

    const lv_font_t *nf = hb_font_for_cell(g.face->title.cell_h);
    /* The card's line is set in the smallest face the tree has (Montserrat 10), which is
     * also the size main ruled for it: the sheet draws 4.6 px, and 4.6 px on a 1.9 inch
     * panel is a third of a millimetre of cap height. 14 against 10 carries the hierarchy. */
    const lv_font_t *df = hb_font_for_cell(8);

    uint16_t idx = 0, drawn = 0;
    for (size_t i = 0; i < hb_app_count() && drawn < LC_PER_PAGE; i++) {
        const hb_app_t *a = hb_app_at(i);
        if (!a || !hb_caps_app_available(a->id)) continue;
        if (idx++ < first) continue;

        lv_obj_t *c = lv_obj_create(parent);
        lv_obj_remove_style_all(c);
        lv_obj_set_size(c, card_w, card_h);
        lv_obj_set_pos(c, (lv_coord_t)(LC_MARGIN + (drawn % LC_COLS) * (card_w + LC_GAP)),
                       (lv_coord_t)(grid_top + (drawn / LC_COLS) * (card_h + LC_GAP)));
        lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_pad_all(c, 0, 0);

        lc_t *cc = &s_cards[s_ncards];
        memset(cc, 0, sizeof *cc);
        cc->card = c;
        cc->id = a->id;
        cc->icon_key = a->icon;
        cc->card_w = (uint16_t)card_w;
        cc->card_h = (uint16_t)card_h;

        /* The name steps down a face before it is cut: "Asset Recon" is eleven characters
         * and does not fit a 78 px card at the title face. */
        const lv_font_t *use = nf;
        if (hb_text_w(a->name, use) > (uint32_t)(card_w - 2 * LC_CARD_PAD)) {
            use = hb_font_for_cell(12);
            if (hb_text_w(a->name, use) > (uint32_t)(card_w - 2 * LC_CARD_PAD)) use = hb_font_for_cell(10);
        }
        const int16_t name_y = (int16_t)(LC_CARD_PAD + LC_ICON_PX + 2);
        cc->name = hb_label(c, a->name, HB_C_TXT, use);
        lv_obj_set_pos(cc->name, LC_CARD_PAD, name_y);
        lv_obj_set_size(cc->name, card_w - 2 * LC_CARD_PAD, use->line_height);
        lv_label_set_long_mode(cc->name, LV_LABEL_LONG_DOT);

        const int16_t desc_y = (int16_t)(name_y + use->line_height);
        cc->desc = hb_label(c, a->summary ? a->summary : "", HB_C_TXT2, df);
        lv_obj_set_pos(cc->desc, LC_CARD_PAD, desc_y);
        lv_obj_set_size(cc->desc, card_w - 2 * LC_CARD_PAD, LC_DESC_LINES * df->line_height);
        lv_label_set_long_mode(cc->desc, LV_LABEL_LONG_WRAP);

        lv_obj_add_event_cb(c, card_click_cb, LV_EVENT_CLICKED, (void *)a->id);
        lv_obj_add_event_cb(c, card_focus_cb, LV_EVENT_FOCUSED, cc);
        lv_obj_add_event_cb(c, card_blur_cb, LV_EVENT_DEFOCUSED, cc);
        card_paint(cc, false);

        s_ncards++;
        drawn++;
        s_tiles++;
        lv_group_t *grp = hb_ui_group();
        if (grp) {
            lv_group_add_obj(grp, c);
            if (!s_first_tile) s_first_tile = c;
        }
    }

    /* --- the count line: the page and the total, and the end of the grid named on the page
     * that is the end, so the ring is not something a person has to discover by turning past
     * it and watching nothing happen. */
    {
        char line[40];
        if (s_page + 1 == s_pages && s_pages > 1)
            snprintf(line, sizeof line, "PAGE %u OF %u - %u APPS - END OF GRID",
                     (unsigned)(s_page + 1), (unsigned)s_pages, (unsigned)avail);
        else
            snprintf(line, sizeof line, "PAGE %u OF %u - %u APPS",
                     (unsigned)(s_page + 1), (unsigned)s_pages, (unsigned)avail);
        lv_obj_t *l = hb_label(parent, line, HB_C_TXT2, df);
        lv_obj_set_pos(l, LC_MARGIN, count_y);
    }

    /* --- footer: what the three gestures do on THIS page, not what they are called. The
     * launcher has nowhere to go back to, so the first cell says so in a dim word rather than
     * offering a back the page would refuse. */
    {
        static char turn[20];
        snprintf(turn, sizeof turn, "PAGE %u", (unsigned)((s_page + 1) % s_pages + 1));
        const char *keys[3] = { "HOLD", "PRESS", "TURN" };
        const char *acts[3] = { "NO BACK", "OPEN", turn };
        const uint32_t cols[3] = { HB_C_DISABLED, HB_C_BLUE, HB_C_TXT2 };
        footer_build(parent, &g, (int16_t)(H - foot_h), foot_h, keys, acts, cols, 3);
        snprintf(s_more_key, sizeof s_more_key, "%s", s_pages > 1 ? "TURN" : "");
    }
}

/* Q574: the page the turn reaches. The indev calls this when the ring is on the page's edge
 * object and there is nothing left to scroll (Q613's handoff), so the launcher's pages are
 * reached the same way an app page's are, with no second gesture and no MORE cell to focus. */
int hb_screen_home_turn(int dir)
{
    if (s_pages < 2) return 0;
    if (dir > 0) s_page = (uint16_t)((s_page + 1) % s_pages);
    else s_page = (uint16_t)((s_page + s_pages - 1) % s_pages);
    hb_ui_rebuild_home();
    if (s_first_tile) {
        lv_group_t *grp = hb_ui_group();
        if (grp) lv_group_focus_obj(s_first_tile);
    }
    return 1;
}

lv_obj_t *hb_screen_home_first(void) { return s_first_tile; }
uint16_t hb_screen_home_pages(void) { return s_pages; }
uint16_t hb_screen_home_page(void) { return s_page; }
uint16_t hb_screen_home_tiles(void) { return s_tiles; }
uint16_t hb_screen_home_total(void) { return s_total; }
uint16_t hb_screen_home_per_page(void) { return s_per_page; }
const char *hb_screen_home_more_key(void) { return s_more_key; }
