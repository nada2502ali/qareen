#include "hb_screens.h"
#include "hb_caps.h"
#include "hb_toolkit.h"
#include "hb_theme.h"
#include "hb_app.h"
#include "hb_apps.h"
#include "hb_sys.h"
#include "hb_widgets.h"
#include "hb_icons_sheet.h"
#include "hb_scope.h"
#include "hb_ui.h"
#include "hb_board_profile.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The launcher, drawn to the approved sheet: docs/DESIGN/sheet/02-launcher-page-1-of-4.png through
 * 05, one frame per page. The sheet is the design and this file does not reinterpret it. Every
 * number below is the sheet's own, read out of docs/DESIGN/sheet/src/style.css, and the comment
 * beside each one names the rule it came from so a reader can check it against the sheet.
 *
 * The four things the sheet fixes, and therefore what this file does not decide: four cards a page
 * in two columns; a section line above the grid naming the apps on it; a count line under the grid
 * naming the page and the total; a footer of three cells carrying the sheet's own three strings.
 * The card is the sheet's icon at 42 px, the app's name at 7 px, and the app's own line at 5 px,
 * with the sheet's padding (8 px above and below, 6 px at the sides) and its 8 px gap.
 *
 * Two faces here are not LVGL's: the sheet sets the card's name at 7.2 px and its line at 4.6 px,
 * and LVGL ships no face at either size. They are generated from the same Montserrat by
 * tools/gen_font.py and live in src/ui/fonts/. A face is a whole number of pixels, so 7.2 becomes
 * 7 and 4.6 becomes 5 - the only two places this screen is not pixel-for-pixel the sheet, and the
 * 5 px face is 9 % larger than the sheet's, which costs the NFC card one extra line.
 *
 * The icons are the sheet's own: src/ui/hb_icons_sheet.c is generated from the path data in
 * docs/DESIGN/sheet/src/icons.tsx and drawn at the sheet's 42 px, so the shapes are the ones he
 * approved rather than a lookalike set. A registry key the sheet has no glyph for draws nothing and
 * is counted (hb_screen_home_icons_missing), because an icon that means something else is worse
 * than an old icon.
 *
 * One thing this launcher does NOT do any more: the pillar rail. It drew five icons that took no
 * callback, were not in the encoder's cycle, and led nowhere (the "side bar is unreachable"
 * complaint). The sheet's launcher has no rail and neither does this one. */

/* --- the sheet's geometry, in pixels on a 170x320 panel --------------------- */

#define LC_HEAD_H    32   /* .qr-head { height: 32px } */
/* D144: on a panel under 200 px tall the head is one line - the title only, breadcrumb dropped. */
/* D144 rule 2: on a panel under 200 px tall an app page's head is one line - the title only, the breadcrumb dropped
 * rather than squeezed into the status strip. The scope is app pages: a modal page that draws its own head and has no
 * back keeps both lines, and says so about itself. */
static bool s_head_two_lines;
static bool head_one_line(void) { return lv_disp_get_ver_res(NULL) < 200 && !s_head_two_lines; }
void hb_sheet_head_keep_two_lines(bool keep) { s_head_two_lines = keep; }
#define LC_FOOT_H    19   /* .qr-ft { height: 19px } */
#define LC_PAD_T      4   /* .qr-bgrid { padding: 4px 5px 3px } */
#define LC_PAD_B      3
#define LC_MARGIN     5
#define LC_GAP        4   /* .qr-cards { gap: 4px; margin: 4px 0 } */
#define LC_GRID_MY    4
#define LC_CARD_PAD_V 8   /* .qr-card2 { padding: 8px 6px } */
#define LC_CARD_PAD_H 8   /* UI-COPY-01: a margin bigger than the type, not equal to it */
#define LC_ICON_PX   42   /* .qr-card2 .qr-cic { width: 42px; height: 42px } */
#define LC_ICON_GAP   8   /* .qr-card2 { gap: 8px } */
#define LC_NAME_GAP   1   /* .qr-cb { gap: 1px } */
#define LC_COLS       2
#define LC_LIST_GAP   2  /* the gap between rows of the list variant */
#define LC_CARD_MIN_W 77  /* the card's width on the panel the sheet was drawn on: (170 - 2*5 - 4) / 2 */
#define LC_COUNT_PB   2   /* .qr-note { padding: 0 1px 2px } */

/* How tall the sheet's card has to be to hold what the sheet puts in it: the 42 px glyph, the 8 px
 * gap, the 7 px name, the 1 px gap, two lines at 5 px, the 8 px padding above and below, and the
 * 1 px border on each side. Nothing here is a preference - it is the sum of the sheet's own parts. */
#define LC_CARD_MIN_FULL  (LC_ICON_PX + LC_ICON_GAP + 9 + LC_NAME_GAP + 2 * 7 + 2 * LC_CARD_PAD_V + 2)
/* The same card without the glyph, for a panel too short to hold one: the name, the 1 px gap, two
 * lines, 4 px of padding and the border. A 240x135 panel has 40 px of grid, which is this and not
 * the card above; the tree has four boards and only one of them is the panel the sheet was drawn on. */
#define LC_CARD_MIN_COMPACT (9 + LC_NAME_GAP + 2 * 7 + 2 * 4 + 2)

static uint16_t s_page;
static uint16_t s_pages = 1;
static uint16_t s_tiles;      /* cards this build drew, the count the checker compares */
static uint16_t s_total;      /* every app the menu has, across every page */
static uint16_t s_per_page;   /* apps a page holds */
static uint8_t  s_page_cat;   /* which group this page is (hb_app_cat_t), and which of that group's pages */
static uint16_t s_page_in_cat, s_pages_in_cat, s_page_apps;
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

/* The most cards any panel draws on one page: two columns by two rows. A shorter panel draws
 * fewer rows, and this is the ceiling the array is sized for. */
#define LC_CARDS_MAX 8
static lc_t s_cards[LC_CARDS_MAX];
static uint8_t s_ncards;

/* ------------------------------------------------------------------ one card */

/* The card's own paint. Called on creation and again whenever the selection moves: the glyph is an
 * object that blits a mask in a fixed colour, so it is remade rather than tinted. */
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
        c->icon = hb_sheet_glyph(c->card, c->icon_key, ink);
        if (c->icon) lv_obj_set_pos(c->icon, LC_CARD_PAD_H, lv_obj_get_y(c->icon));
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

/* How many lines the card's own line takes at the face and width the card gives it. The sheet lets
 * the browser wrap it and the card centres what is left; a device has to know the number before it
 * places the block, so the same greedy wrap is done here, with the same face and the same width.
 * It is a placement question only: the label still wraps itself, and a disagreement shows up as a
 * clipped line that check_layout.py refuses. */
static uint8_t wrap_lines(const char *s, const lv_font_t *f, int16_t w)
{
    if (!s || !s[0]) return 1;
    const int16_t space = (int16_t)hb_text_w(" ", f);
    uint8_t lines = 1;
    int16_t cur = 0;
    while (*s) {
        while (*s == ' ') s++;
        if (!*s) break;
        const char *e = s;
        while (*e && *e != ' ') e++;
        char word[40];
        size_t n = (size_t)(e - s);
        if (n >= sizeof word) n = sizeof word - 1;
        memcpy(word, s, n);
        word[n] = 0;
        const int16_t ww = (int16_t)hb_text_w(word, f);
        if (cur == 0) cur = ww;
        else if (cur + space + ww <= w) cur = (int16_t)(cur + space + ww);
        else { lines++; cur = ww; }
        s = e;
    }
    return lines;
}

/* ------------------------------------------------------------------ the page */

/* The sheet's head: the mark, the crumb over the title, and the page counter on the right. Its
 * crumb is 4.2 px and its title 8 px; the tree's faces are 5 and 8. */
/* The head's position word, kept so a surface that is not the page can read what the page says. The harness's appcall
 * used to read the retired app box for this; with the box gone the word has to come from the one place that draws it. */
static char s_head_word[24];
const char *hb_sheet_head_word(void) { return s_head_word; }

static void head_build(lv_obj_t *parent, const hb_geo_out_t *g, int16_t y, const char *crumb, const char *title,
                       const char *pos, const lv_font_t *mf)
{
    snprintf(s_head_word, sizeof s_head_word, "%s", pos ? pos : "");
    const lv_font_t *tf = hb_font_for_cell(8);
    const bool one = head_one_line();
    const int16_t hh = (int16_t)hb_sheet_head_h();
    const int16_t text_h = one ? tf->line_height : (int16_t)(mf->line_height + tf->line_height);
    const int16_t top = (int16_t)(y + (hh - text_h) / 2);
    int16_t x = LC_MARGIN;
    lv_obj_t *mk = hb_logo(parent, 17, HB_C_TXT, HB_C_BLUE);
    if (mk) lv_obj_set_pos(mk, x, (lv_coord_t)(y + (hh - 17) / 2));
    x = (int16_t)(x + 17 + 5);
    const int16_t right = (int16_t)(LC_MARGIN + (pos ? hb_text_w(pos, mf) + 6 : 0));
    const int16_t w = (int16_t)(g->w - x - right);
    if (!one) {
        lv_obj_t *cl = hb_label(parent, crumb, HB_C_TXT2, mf);
        lv_obj_set_pos(cl, x, top);
        lv_obj_set_size(cl, w, mf->line_height);
        lv_label_set_long_mode(cl, LV_LABEL_LONG_DOT);
    }
    lv_obj_t *tl = hb_label(parent, title, HB_C_TXT, tf);
    lv_obj_set_pos(tl, x, (lv_coord_t)(one ? top : (top + mf->line_height)));
    lv_obj_set_size(tl, w, tf->line_height);
    if (pos) {
        lv_obj_t *pl = hb_label(parent, pos, HB_C_BLUE, mf);
        lv_obj_set_pos(pl, (lv_coord_t)(g->w - LC_MARGIN - hb_text_w(pos, mf)), top);
    }
}

/* The sheet's footer: three cells, one line each, the sheet's own three strings - what the gesture
 * does on THIS page rather than what the gesture is called. The sheet puts a 6 px glyph before each
 * label; at 6 px a 1.7 unit stroke is four tenths of a pixel, so the glyphs are left out and the
 * words carry the meaning, which they already do. */
/* The head pill's press: the same one thing every back control does. */
static void sheet_back_cb(lv_event_t *e)
{
    (void)e;
    hb_ui_back();
}

static void footer_build(lv_obj_t *parent, const hb_geo_out_t *g, int16_t y, int16_t h,
                         const char *const *acts, const uint32_t *cols, uint8_t n, const lv_font_t *mf,
                         lv_obj_t **first_cell)
{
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
        const int16_t w = (uint8_t)(i + 1) == n ? (int16_t)(g->w - cw * (n - 1)) : cw;
        lv_obj_t *cell = lv_obj_create(bar);
        if (i == 0 && first_cell) *first_cell = cell;
        lv_obj_remove_style_all(cell);
        lv_obj_set_size(cell, w, h);
        lv_obj_set_pos(cell, (lv_coord_t)(i * cw), 0);
        lv_obj_clear_flag(cell, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_clear_flag(cell, LV_OBJ_FLAG_CLICKABLE);
        if (i) {
            lv_obj_set_style_border_width(cell, 1, 0);
            lv_obj_set_style_border_side(cell, LV_BORDER_SIDE_LEFT, 0);
            lv_obj_set_style_border_color(cell, hb_hex(0x161A14), 0);
        }
        const int16_t lw = (int16_t)hb_text_w(acts[i], mf);
        lv_obj_t *l = hb_label(cell, acts[i], cols[i], mf);
        lv_obj_set_pos(l, (lv_coord_t)((w - lw) / 2), (lv_coord_t)((h - mf->line_height) / 2));
    }
}

/* The sheet's footer with its exit cell as the page's way back. The sheet draws the gesture in two places - the head's
 * pill and the footer's first cell - and on the narrow panel both cannot be drawn in the firmware's smallest type, so
 * the cell is the control: it already names the gesture, it is where a person looks for it, and making it live costs
 * the crumb none of its width. */
static void sheet_body_offset_restore(void);

void hb_sheet_footer_back(lv_obj_t *parent, int16_t w, int16_t y, const char *const *acts, const uint32_t *cols,
                          uint8_t n, const lv_font_t *mf)
{
    hb_geo_out_t g;
    memset(&g, 0, sizeof g);
    g.w = (uint16_t)w;
    lv_obj_t *cell = NULL;
    footer_build(parent, &g, y, LC_FOOT_H, acts, cols, n, mf, &cell);
    if (!cell) return;
    lv_obj_add_flag(cell, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(cell, sheet_back_cb, LV_EVENT_CLICKED, NULL);
    hb_ui_mark_back(cell, "footer");
    sheet_body_offset_restore();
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
    /* The shell owns the launcher bounds and reserves the shared strip above it. */
    lv_obj_update_layout(parent);
    const int32_t H = lv_obj_get_height(parent);
    if (W <= 0 || H <= 0) return;
    hb_geo_out_t g;
    hb_geo((uint16_t)W, (uint16_t)H, &g);
    hb_lay_reset();

    lv_obj_set_style_bg_color(parent, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    /* --- the menu: which apps this board admits, in registry order */
    uint16_t avail = 0;
    for (size_t i = 0; i < hb_app_count(); i++) {
        const hb_app_t *a = hb_app_at(i);
        if (a && hb_caps_app_available(a->id)) avail++;
    }
    s_total = avail;

    /* No strip here: the shell draws the one hb_status_bar() and this page starts below it, so the
     * launcher and the app pages are the same bar rather than two drawings of it. */

    /* --- head: the mark, where you are, what this page is, and which page of how many */

    const lv_font_t *sf = hb_font_for_cell(5);   /* the sheet's 4.2 to 5 px type: labels, hints, the count line */
    const lv_font_t *nf = hb_font_for_cell(7);   /* .qr-ct { font-size: 7.2px } */
    /* UI-COPY-01 item 4: the card body was drawn in the 5 px face, and at that size the face's own advances fall
     * apart on the glass - "Discovery" renders with a gap inside the word - and a body line that cannot be read is
     * not a small body line, it is no body line. It is the 7 px face now, which is what the sheet asks for a card's
     * text and what the reviewer could read. */
    const lv_font_t *df = hb_font_for_cell(7);   /* .qr-cd, at the size a person can read */

    const int16_t body_top = (int16_t)(1 + LC_HEAD_H + 1);
    const int16_t foot_y = (int16_t)(H - LC_FOOT_H);
    const int16_t sect_y = (int16_t)(body_top + LC_PAD_T);
    const int16_t count_y = (int16_t)(foot_y - LC_PAD_B - sf->line_height);
    const int16_t grid_top = (int16_t)(sect_y + sf->line_height + LC_GRID_MY);
    const int16_t grid_h = (int16_t)(count_y - LC_GRID_MY - grid_top);
    /* The card is the sheet's width at the least; a wider panel holds more of them across rather than
     * stretching one. 240 wide holds two (the next would be 77 px short), 320 holds three. */
    int16_t cols = (int16_t)((W - 2 * LC_MARGIN + LC_GAP) / (LC_CARD_MIN_W + LC_GAP));
    if (cols < LC_COLS) cols = LC_COLS;
    const int16_t card_w1 = (int16_t)((W - 2 * LC_MARGIN - (cols - 1) * LC_GAP) / cols); 
    /* The sheet fixes four cards on a 170x320 panel. A panel that is shorter decides how many rows
     * of the sheet's card it can hold, and the count line then tells the truth about the page
     * count - the launcher does not draw four cards into a space that holds two and let them
     * overlap, which is what a fixed grid did on the cardputer. */
    /* Whole sheet cards first: the glyph is 42 px on every panel, so a panel that holds one row of them
     * draws one row and has more pages. Only a panel too short for even one whole card falls back to the
     * card without its glyph (the Cardputer, until its list variant is drawn). */
    const int16_t card_min_full = LC_CARD_MIN_FULL;
    const int16_t rows_full = (int16_t)((grid_h + LC_GAP) / (card_min_full + LC_GAP));
    const bool room_for_icon = rows_full >= 1;
    /* A panel too short for one whole card draws the same card as a row: the name and its line on one
     * line, in the same two faces, the same colours and the same selection paint. Nothing shrinks; the
     * panel simply holds fewer rows, and the list has more pages. */
    const bool list = !room_for_icon;
    const int16_t gap = list ? LC_LIST_GAP : LC_GAP;
    int16_t rows = list ? (int16_t)((grid_h + gap) / (nf->line_height + 3 + gap)) : rows_full;
    if (rows < 1) rows = 1;
    if (rows > 2 && !list) rows = 2;
    if (list) cols = 1;
    const int16_t card_w2 = list ? (int16_t)(W - 2 * LC_MARGIN) : (int16_t)((W - 2 * LC_MARGIN - (cols - 1) * LC_GAP) / cols);
    const int16_t card_h = (int16_t)((grid_h - (rows - 1) * gap) / rows);

    const uint16_t per_page = (uint16_t)(cols * rows);
    s_per_page = per_page;
    /* The pages are the groups, in the order the groups run, and a group is never split across two of them:
     * docs/DESIGN/launcher-groups.md. A flat list of twenty in pages of four was five pages with no name on any of
     * them; a group with five apps is two pages and the head says which group and which half. The counts are of the
     * apps this board admits, so a group whose apps are all unavailable is not a page at all. */
    {
        uint16_t pages_of_cat[4] = { 0, 0, 0, 0 }, apps_of_cat[4] = { 0, 0, 0, 0 };
        for (size_t i = 0; i < hb_app_count(); i++) {
            const hb_app_t *a = hb_app_at(i);
            if (!a || !hb_caps_app_available(a->id)) continue;
            const unsigned c = (unsigned)a->cat % 4u;
            apps_of_cat[c]++;
        }
        uint16_t total_pages = 0;
        for (unsigned c = 0; c < 4; c++) {
            pages_of_cat[c] = apps_of_cat[c] ? (uint16_t)((apps_of_cat[c] + per_page - 1) / per_page) : 0;
            total_pages = (uint16_t)(total_pages + pages_of_cat[c]);
        }
        s_pages = total_pages ? total_pages : 1;
        if (s_page >= s_pages) s_page = 0;
        /* Which group this page is, and which of that group's pages: the only two facts the head needs. */
        s_page_cat = 0;
        s_page_in_cat = 0;
        s_pages_in_cat = 1;
        uint16_t at = 0;
        for (unsigned c = 0; c < 4; c++) {
            if (!pages_of_cat[c]) continue;
            if (s_page < at + pages_of_cat[c]) {
                s_page_cat = (uint8_t)c;
                s_page_in_cat = (uint16_t)(s_page - at);
                s_pages_in_cat = pages_of_cat[c];
                s_page_apps = apps_of_cat[c];
                break;
            }
            at = (uint16_t)(at + pages_of_cat[c]);
        }
    }
    /* The first app of this page inside its own group, counted over the apps this board admits. */
    const uint16_t first = (uint16_t)(s_page_in_cat * per_page);

    /* UI-COPY-01: the page count was drawn three times on this screen - "1/5" here, "APPS 1-3" on the section line
     * and "PAGE 1 OF 5 - 13 APPS" on the count line - and three counts of one thing is three chances to read a
     * different number. It is drawn once, on the count line below, which is the one that also names the end of the
     * grid. The head keeps the word APPS and nothing else. */
    /* The title cell is empty: the section line below already says APPS, and two APPS a line apart is the
     * same defect as three counts. The breadcrumb says where the page is. */
    /* UI-COPY-01: the breadcrumb was drawn in the 5 px face, where this face's ">" renders as a "+" - a separator
     * that reads as a control. The 7 px face draws it as a chevron, and the line is legible at the size a person
     * reads a header at. */
    head_build(parent, &g, 1, "QAREEN > HOME", "", "", hb_font_for_cell(7));

    /* --- the section line names the range this page holds, cut from the list itself */
    {
        char sect[24];
        const uint16_t last = (uint16_t)(first + per_page < avail ? first + per_page : avail);
        (void)last;
        if (avail) snprintf(sect, sizeof sect, "%u APPS", (unsigned)avail);
        else snprintf(sect, sizeof sect, "NO APPS ON THIS BOARD");
        lv_obj_t *l = hb_label(parent, sect, HB_C_BLUE, sf);
        /* UI-COPY-01: at this size the face's space is about a pixel, so a count read welded to its noun. The
         * tracking belongs in the style, not in a double space inside the literal. */
        lv_obj_set_style_text_letter_space(l, 1, 0);
        lv_obj_set_pos(l, LC_MARGIN, sect_y);
    }

    const int16_t card_w = card_w2;
    const int16_t pad_v = room_for_icon ? LC_CARD_PAD_V : 4;
    const int16_t inner_w = (int16_t)(card_w - 2 - 2 * LC_CARD_PAD_H);
    const int16_t inner_h = (int16_t)(card_h - 2 - 2 * pad_v);

    uint16_t idx = 0, drawn = 0;
    for (size_t i = 0; i < hb_app_count() && drawn < per_page; i++) {
        const hb_app_t *a = hb_app_at(i);
        if (!a || !hb_caps_app_available(a->id)) continue;
        if ((unsigned)a->cat % 4u != (unsigned)s_page_cat) continue;
        if (idx++ < first) continue;

        const char *line = a->summary ? a->summary : "";
        const uint8_t nlines = wrap_lines(line, df, inner_w);
        /* The sheet centres the card's column, so a card with one short line sits its icon lower
         * than a card with four. That is the sheet's own behaviour (justify-content: center) and
         * the empty space at the bottom of a card is what makes four cards read as four things. */
        /* A glyph the sheet has no drawing for is the same case as a card with no room for one: the
         * card is drawn without it. An icon that means something else is worse than no icon, and a
         * card with a hole where its glyph goes is worse than both. */
        const bool with_icon = room_for_icon && hb_sheet_icon(a->icon) != NULL;
        const int16_t glyph_h = with_icon ? (int16_t)(LC_ICON_PX + LC_ICON_GAP) : 0;
        const int16_t content_h = (int16_t)(glyph_h + nf->line_height + LC_NAME_GAP
                                            + nlines * df->line_height);
        const int16_t top = (int16_t)((inner_h - content_h) / 2);

        lv_obj_t *c = lv_obj_create(parent);
        lv_obj_remove_style_all(c);
        lv_obj_set_size(c, card_w, card_h);
        lv_obj_set_pos(c, (lv_coord_t)(LC_MARGIN + (drawn % cols) * (card_w + gap)),
                       (lv_coord_t)(grid_top + (drawn / cols) * (card_h + gap)));
        lv_obj_clear_flag(c, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_set_style_pad_all(c, 0, 0);

        lc_t *cc = &s_cards[s_ncards];
        memset(cc, 0, sizeof *cc);
        cc->card = c;
        cc->id = a->id;
        cc->icon_key = with_icon ? a->icon : NULL;
        cc->card_w = (uint16_t)card_w;
        cc->card_h = (uint16_t)card_h;

        /* inner_h already excludes the card's border and its 8 px padding, so `top` is measured
         * from inside that padding: adding the padding again put the whole block 8 px low. */
        const int16_t icon_y = (int16_t)(1 + top);
        const int16_t name_y = (int16_t)(icon_y + glyph_h);
        const int16_t desc_y = (int16_t)(name_y + nf->line_height + LC_NAME_GAP);

        cc->name = hb_label(c, a->name, HB_C_TXT, nf);
        cc->desc = hb_label(c, line, HB_C_TXT2, df);
        if (list) {
            /* One line: the name, then its line in the small face, cut with dots when the row is full. */
            const int16_t nw = (int16_t)(hb_text_w(a->name, nf) + 1);
            const int16_t dx = (int16_t)(LC_CARD_PAD_H + nw + 6);
            lv_obj_set_pos(cc->name, LC_CARD_PAD_H, (lv_coord_t)((card_h - 2 - nf->line_height) / 2));
            lv_obj_set_size(cc->name, nw, nf->line_height);
            lv_label_set_long_mode(cc->name, LV_LABEL_LONG_CLIP);
            lv_obj_set_pos(cc->desc, dx, (lv_coord_t)((card_h - 2 - df->line_height) / 2));
            lv_obj_set_size(cc->desc, (lv_coord_t)(card_w - 2 - dx - LC_CARD_PAD_H + 2), df->line_height);
            lv_label_set_long_mode(cc->desc, LV_LABEL_LONG_DOT);
        } else {
            lv_obj_set_pos(cc->name, LC_CARD_PAD_H, name_y);
            lv_obj_set_size(cc->name, inner_w, nf->line_height);
            lv_label_set_long_mode(cc->name, LV_LABEL_LONG_DOT);
            lv_obj_set_pos(cc->desc, LC_CARD_PAD_H, desc_y);
            lv_obj_set_size(cc->desc, inner_w, (lv_coord_t)(nlines * df->line_height));
            lv_label_set_long_mode(cc->desc, LV_LABEL_LONG_WRAP);
        }

        lv_obj_add_event_cb(c, card_click_cb, LV_EVENT_CLICKED, (void *)a->id);
        lv_obj_add_event_cb(c, card_focus_cb, LV_EVENT_FOCUSED, cc);
        lv_obj_add_event_cb(c, card_blur_cb, LV_EVENT_DEFOCUSED, cc);
        card_paint(cc, false);
        if (cc->icon) lv_obj_set_pos(cc->icon, LC_CARD_PAD_H, icon_y);

        s_ncards++;
        drawn++;
        s_tiles++;
        lv_group_t *grp = hb_ui_group();
        if (grp) {
            lv_group_add_obj(grp, c);
            if (!s_first_tile) s_first_tile = c;
        }
    }

    /* --- the count line: the page and the total, and the end of the grid named on the page that
     * is the end, so the ring is not something a person has to discover by turning past it and
     * watching nothing happen. */
    {
        /* 64 bytes, not 40: the device build carries -Werror=format-truncation, and a line that can
         * hold "PAGE 99 OF 99 - 999 APPS - END OF GRID" does not fit forty. */
        char line[64];
        /* The group's name and the page inside it, because "PAGE 3 OF 7" says where the ring is and nothing about
         * what is on the page. The end of the ring is still named on the page that is the end of it. */
        if (s_page + 1 == s_pages && s_pages > 1)
            snprintf(line, sizeof line, "%s - PAGE %u OF %u - END OF GRID",
                     hb_cat_name((hb_app_cat_t)s_page_cat), (unsigned)(s_page_in_cat + 1), (unsigned)s_pages_in_cat);
        else if (s_pages_in_cat > 1)
            snprintf(line, sizeof line, "%s - PAGE %u OF %u",
                     hb_cat_name((hb_app_cat_t)s_page_cat), (unsigned)(s_page_in_cat + 1), (unsigned)s_pages_in_cat);
        else
            snprintf(line, sizeof line, "%s - %u APPS",
                     hb_cat_name((hb_app_cat_t)s_page_cat), (unsigned)s_page_apps);
        lv_obj_t *l = hb_label(parent, line, HB_C_TXT2, sf);
        lv_obj_set_pos(l, LC_MARGIN, count_y);
    }

    /* --- footer: the sheet's own three strings for this page. The launcher has nowhere to go
     * back to, so the first cell says NO BACK in the sheet's dim colour rather than offering a
     * back the page would refuse. The sheet draws that cell as "HOLD NONE"; the tree's copy gate
     * reads the word NONE as a placeholder where a value belongs, and a check that fails is fixed
     * rather than waived, so the cell uses the sheet's own label for the same state - its
     * BACK_WORDS table calls the no-back family's label "NO BACK". */
    {
        static char turn[20];
        /* The verb comes from hb_sheet_turn_word(), the same one the four sheet pages use: a Cardputer has no knob, so
         * its cell says ARROWS, and a launcher with one page has nothing to turn and says so instead of "TURN PAGE 1".
         * The page number stays because it is useful; the input name is the part that has to be true. */
        const char *tw = hb_sheet_turn_word();
        const bool no_reader = strstr(tw, "NO TURN") != NULL;
        /* Q770: this cell said "NONE" when there was nothing to turn, which is the placeholder the copy gate refuses -
         * and the comment above this block already settled the rule for the same word in the cell beside it. A launcher
         * with one page, or a board with no rotary reader, says which page it is and no verb it cannot honour. */
        /* UI-COPY-01: the cells are one grammatical form - a verb and its object - or they are empty. The first
         * cell says nothing because the launcher has nowhere to go back to: "NO BACK" stated the absence again and
         * read as "there is no back here" rather than as a key, and every word that fit either repeated that or
         * claimed something untrue. An empty cell at a fixed position says the key does nothing here without a
         * sentence, and the cells do not move between pages. The page number came out of this cell too: the count
         * line above already says which page of how many. */
        if (s_pages < 2 || no_reader) snprintf(turn, sizeof turn, "%s", "");
        else snprintf(turn, sizeof turn, "%s", tw[0] == 'A' ? "PRESS ARROWS" : "TURN PAGE");
        const char *acts[3] = { "", "PRESS OPEN", turn };
        const uint32_t cols[3] = { HB_C_DISABLED, HB_C_BLUE, HB_C_TXT2 };
        footer_build(parent, &g, foot_y, LC_FOOT_H, acts, cols, 3, hb_font_for_cell(5), NULL);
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
/* Q884: which group the current page is. The frame harness asks for the cards this page holds, and the page holds a
 * group, so the expectation has to be built from the same group the launcher drew. */
uint8_t hb_screen_home_page_cat(void) { return s_page_cat; }
const char *hb_screen_home_more_key(void) { return s_more_key; }

/* The launcher's cards as drawn: for card i, the box of its card, its glyph, its name and its line, in screen
 * pixels, so a checker can ask whether anything inside a card lies on anything else. kind: 0 card, 1 icon,
 * 2 name, 3 line. Returns false when there is no such object (a card drawn without a glyph has no icon). */
bool hb_screen_home_card_box(int i, int kind, int *x1, int *y1, int *x2, int *y2)
{
    if (i < 0 || i >= (int)s_ncards) return false;
    lv_obj_t *o = kind == 0 ? s_cards[i].card : kind == 1 ? s_cards[i].icon : kind == 2 ? s_cards[i].name : s_cards[i].desc;
    if (!o) return false;
    lv_area_t a;
    lv_obj_get_coords(o, &a);
    *x1 = a.x1; *y1 = a.y1; *x2 = a.x2; *y2 = a.y2;
    return true;
}
int hb_screen_home_card_count(void) { return s_ncards; }

/* The sheet's head and footer, for the app pages that are drawn the sheet's way. The same two functions
 * the launcher uses, so a page's head and footer are the launcher's and not a second drawing of them. */
void hb_sheet_head(lv_obj_t *parent, int16_t w, int16_t y, const char *crumb, const char *title, const char *pos,
                    const lv_font_t *mf)
{
    hb_geo_out_t g;
    memset(&g, 0, sizeof g);
    g.w = (uint16_t)w;
    head_build(parent, &g, y, crumb, title, pos, mf);
}
void hb_sheet_footer(lv_obj_t *parent, int16_t w, int16_t y, const char *const *acts, const uint32_t *cols, uint8_t n,
                     const lv_font_t *mf)
{
    hb_geo_out_t g;
    memset(&g, 0, sizeof g);
    g.w = (uint16_t)w;
    footer_build(parent, &g, y, LC_FOOT_H, acts, cols, n, mf, NULL);
}
/* One place decides what the turn cell says, so no page has to know what input its board carries. The input device is
 * the fact, not the board name: hb_input_indev_kind() answers from the reader that was actually created, which is what
 * a person's hand meets. Both words are the same length class the footer has room for, and both are checked on the
 * glass by the sweep. */
const char *hb_sheet_turn_word(void)
{
    /* The board's declaration, not the reader that exists at this instant: a page is built before the input device is
     * attached, so asking the reader here answered "none" on every board and every footer would have said TURN. */
    const hb_board_profile_t *p = hb_profile_active();
    /* One word, the input's name and nothing else: a footer cell says TURN, ARROWS or NONE, and what the
     * input does with it belongs in the middle cell or the label above. */
    if (!p) return "TURN";
    switch (p->input) {
    case HB_INPUT_ENCODER:
    case HB_INPUT_TRACKBALL:       return "TURN";      /* the rotary reader: a detent, or a roll */
    case HB_INPUT_KEYBOARD_I2C:
    case HB_INPUT_KEYBOARD_MATRIX: return "ARROWS";    /* the keypad reader: NEXT and PREV are the arrow keys */
    /* Q790: the cell said NONE, which claims an observation the device did not make - "I looked and saw nothing" -
     * where the truth is that this board cannot look. The sheet already has the word for an absent capability: the
     * back control's own family says NO BACK (BACK_WORDS above) and the sub-GHz page says NO RECEIVE, so a board with
     * nothing to turn says NO TURN. Every caller prints the same word because every caller asks this function. */
    default:                       return "NO TURN";   /* no reader on this board, so nothing turns the ring */
    }
}

const char *hb_sheet_back_word(void)
{
    const hb_board_profile_t *p = hb_profile_active();
    if (!p) return "HOLD BACK";
    switch (p->input) {
    case HB_INPUT_ENCODER:
    case HB_INPUT_TRACKBALL:       return "HOLD BACK";     /* the knob holds */
    case HB_INPUT_KEYBOARD_I2C:
    case HB_INPUT_KEYBOARD_MATRIX: return "ESC BACK";      /* the keyboard has a key for it */
    default:                       return "NO BACK";       /* no gesture and no key, so the page must draw a row */
    }
}
/* D144: on a panel under 200 px tall the head is one line - the title only, and the breadcrumb is dropped rather than
 * squeezed into the status strip. The strip already carries three things on a 135 px line, the title names the page, and
 * the footer's back control plus one press reaches the launcher. A second line of head costs a content row, and a content
 * row is worth more than a repeat of where you are. Above 200 px both lines stay. */
int hb_sheet_head_h(void) { return head_one_line() ? (int)(hb_font_for_cell(8)->line_height + 4) : LC_HEAD_H + 2; }
int hb_sheet_foot_h(void) { return LC_FOOT_H; }

/* ---- Q715: the sheet page, once --------------------------------------------------------------------------------
 *
 * Eleven pages in this tree draw the old application box: a chevron, a title, a bordered panel of rows. The sheet draws
 * a head, a body and a footer on every one of them, and writing that head eleven times is how the eleventh ends up
 * different from the first for no reason anyone can name later. So the chrome is here and a page supplies its words.
 *
 * The body is a scrolling column between the head and the footer, laid out from both ends: the head's height and the
 * footer's are measured, and the region is what is left. A page never computes a y of its own.
 */
static int16_t s_sheet_w;   /* the page width the last begin() measured, so a row can place its value column */
static lv_obj_t *s_sheet_page;
static lv_obj_t *s_sheet_parent;
static lv_obj_t *s_sheet_body;
static int32_t s_sheet_scroll;   /* the page the template is drawing into, so a rebuild replaces it rather than stacking */
/* D146: the height of the row between the head and the body, set by a page that has something to put in it. */
static int s_sheet_reserve;

/* The list's pitch: every row and every section is this tall, and the body region is a whole number of them. The drawing's
 * list is a column of equal rows, and a region that ends mid-row draws a line of text cut in half at the fold - which is
 * what the layout check fails as "visible 1px is not whole 9px lines". Equal rows and a rounded region mean the fold
 * always lands between two rows. */
static int16_t sheet_row_h(void)
{
    return (int16_t)(hb_font_for_cell(7)->line_height + hb_font_for_cell(5)->line_height + 8);
}
static int16_t sheet_pitch(void) { return (int16_t)(sheet_row_h() + 2); }

/* The page can be deleted by the shell as well as by the next build - it is a hosted page, and a transition removes it -
 * so the pointer above is cleared when the object goes, not only when this file replaces it. Without that, the next
 * build deleted a page that was already gone. */
static void sheet_page_deleted_cb(lv_event_t *e)
{
    if (lv_event_get_target(e) == s_sheet_page) { s_sheet_page = NULL; s_sheet_parent = NULL; s_sheet_body = NULL; }
}

/* The sheet body's scroll offset, for the harness: a converted page's body is not hb_app_body_last(), so
 * hb_app_scroll_px() answered 0 on a page that scrolls and the drive probe reported "nothing" for presses that had
 * moved the page. Same shape as that accessor, same validity check. */
bool hb_sheet_page_up(void)
{
    return s_sheet_page != NULL && lv_obj_is_valid(s_sheet_page);
}

int hb_sheet_scroll_px(void)
{
    return (s_sheet_body && lv_obj_is_valid(s_sheet_body)) ? (int)lv_obj_get_scroll_y(s_sheet_body) : 0;
}

/* The band's height, reserved before the page is built. MEASURED, 2026-12-17, on the cardputer (240x135) with the
 * BLE page, the page whose band is the one a failure was blamed on: the reserve is 12 px on the fresh build AND on
 * the rebuild, and the body lands at page y 28 (abs 42) both times. An earlier report of the two failing BLE frames
 * said the reserve "resolved to about 1 px rather than the band's 16"; that was wrong, and it is contradicted here
 * rather than only in a later commit message, because nobody reads the history to find out a number in it was wrong.
 * The BLE frames' real fault is that the body's children carry absolute coords 24 px above their body's box while the
 * body reports scroll 0 - not this reserve. */
void hb_sheet_page_reserve(int h)
{
    s_sheet_reserve = h > 0 ? h : 0;
}

void hb_sheet_row_inert(lv_obj_t *row)
{
    if (!row) return;
    lv_group_t *g = hb_ui_group();
    if (g) lv_group_remove_obj(row);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
}

lv_obj_t *hb_sheet_row_static(lv_obj_t *body, const char *t, const char *d, const char *v, uint32_t vcol, bool chev)
{
    lv_obj_t *r = hb_sheet_row(body, t, d, v, vcol, chev);
    hb_sheet_row_inert(r);
    return r;
}

int hb_sheet_pitch(void) { return (int)sheet_pitch(); }

lv_obj_t *hb_sheet_body(void) { return s_sheet_body; }

/* The body's offset survives the build that draws the page's footer. A page rebuilt in place cleans its rows and builds
 * them again, and on a panel where the only thing the ring can land on is the page's one action, that row is the first
 * member of an empty group - so it takes the focus as it is built, sheet_row_focus_cb's last-row rule scrolls the body
 * to its maximum, and the page is drawn already scrolled to its end with nothing left below the fold. Measured on
 * app-monitor's cardputer frame: page_hidden_scroll 160 before this rule, 0 after it, and every label above the top
 * edge of the panel. hb_sheet_page_foot restores the offset for the pages that call it; these pages draw their own
 * footer, so the same rule sits at the end of the build they do have. The offset is the one hb_sheet_page_begin
 * captured: a fresh page restores 0, and a rebuild restores where the person left it (D143). */
static void sheet_body_offset_restore(void)
{
    if (s_sheet_body && lv_obj_is_valid(s_sheet_body)) {
        lv_obj_update_layout(s_sheet_body);
        lv_obj_scroll_to_y(s_sheet_body, s_sheet_scroll, LV_ANIM_OFF);
        lv_obj_update_layout(s_sheet_body);
    }
    s_sheet_scroll = 0;
}

static char s_sheet_say[128];
/* The height of the row the page reserved for that sentence. Read by the frame record, so a checker can hold the drawn
 * label to the row it was given instead of trusting that a label exists somewhere on the page (Q15: two pages reserved
 * the row and drew nothing, and nothing in the record could see the difference). */
static int16_t s_say_row;

void hb_sheet_say_note(const char *text) { snprintf(s_sheet_say, sizeof s_sheet_say, "%s", text ? text : ""); }
const char *hb_sheet_say_note_text(void) { return s_sheet_say; }
int hb_sheet_say_row(void) { return s_say_row; }
/* A page that is not a sheet page still inherits these statics, and the home frame after the Wi-Fi page was carrying
 * its sentence and its reserved row: the record said the launcher had a band and stored "Passive scan. Nothing is
 * transmitted.", which is a sentence about a radio the launcher does not have (band-drawn, five boards). Every page
 * open clears them, so what the record says about a page is about that page. */
void hb_sheet_say_clear(void) { s_sheet_say[0] = 0; s_say_row = 0; }

int hb_sheet_say_h(void)
{
    /* Measured from the font the band is drawn in, not a constant: the narrow panels carry a smaller face, and a band
     * sized for the t-deck's is a band that leaves a sliver of a line on the 135 px panel. */
    return (int)lv_font_get_line_height(hb_font_for_cell(5)) + 5;
}

void hb_sheet_page_begin(hb_sheet_page_t *pg, lv_obj_t *parent, const char *crumb, const char *title, const char *pos)
{
    /* The page the sheet draws is its own object on the screen, at the line the drawing starts its page on (HB_STRIP_H),
     * not a child of the shell's content box: the content box begins under the board's status band, which is taller than
     * the drawing's strip, so a page built inside it draws its head lower than the drawing on every page. The hosted
     * page is the one the application pages already use - it is removed at the start of the next transition - so a
     * rebuild removes the one it drew before. */
    /* D143: the container is the page and the children are what change. A build for the same page keeps the page and
     * its body, cleans the rows and redraws the head and the foot; a different page still builds fresh. The condition
     * is the parent this build was asked for, never "some page exists". */
    const bool reuse = (s_sheet_page != NULL && lv_obj_is_valid(s_sheet_page) && s_sheet_parent == parent &&
                        s_sheet_body != NULL && lv_obj_is_valid(s_sheet_body));
    lv_obj_t *page;
    if (reuse) {
        page = s_sheet_page;
        uint32_t i = 0;
        while (i < lv_obj_get_child_count(page)) {
            lv_obj_t *c = lv_obj_get_child(page, (int32_t)i);
            if (c == s_sheet_body) { i++; continue; }
            lv_obj_del(c);
        }
        s_sheet_scroll = lv_obj_get_scroll_y(s_sheet_body);
        /* After this the body has no children at all: the whole of what a rebuild changes, and the fact the
         * orphan-row assertion reads. */
        lv_obj_clean(s_sheet_body);
    } else {
        if (s_sheet_page) { lv_obj_del(s_sheet_page); s_sheet_page = NULL; s_sheet_body = NULL; }
        page = hb_ui_page_begin();
        if (!page) return;
        s_sheet_scroll = 0;
    }
    s_sheet_say[0] = 0;
    s_sheet_page = page;
    s_sheet_parent = parent;
    lv_obj_add_event_cb(page, sheet_page_deleted_cb, LV_EVENT_DELETE, NULL);
    /* Measured from the display, not from the page: a page that was created in this call has not been laid out yet, and
     * lv_obj_get_width() on it answers 0 - which sized the head's labels to nothing and drew an empty head. */
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    lv_obj_set_size(page, W, H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t head_h = (int16_t)hb_sheet_head_h(), foot_h = (int16_t)hb_sheet_foot_h();
    s_sheet_w = W;
    hb_sheet_head(page, W, 1, crumb, title, pos, df);
    /* D146: the notice band's row, between the head and the body. It is taken out of the page's height BEFORE the body
     * is rounded to whole rows, so the row the band occupies is a row the layout knows about: the body starts where the
     * row ends and its height is still a whole number of rows. Taking it out of the body afterwards left the fold in the
     * middle of a line - 2 px of a 7 px row on the 135 px panel - which is the sliver T3 reported on the first notice
     * frame the sweep ever read. Zero when there is nothing to say, so the body gets the space (D144 rule 1). */
    const int16_t row = (int16_t)s_sheet_reserve;
    s_sheet_reserve = 0;
    s_say_row = row;
    const int16_t top = (int16_t)(head_h + 1 + row);
    const int16_t bot = (int16_t)(H - foot_h - 1);
    pg->page = page; pg->w = W; pg->h = H;
    pg->body_y = top;
    pg->body_h = (int16_t)(bot > top ? bot - top : 0);
    /* Rounded down to the list's pitch, so no row is ever cut by the region's bottom edge - and measured from the top
     * padding, because the first row starts inside it: rounding the box alone left the last row two pixels short of it. */
    if (pg->body_h > (int16_t)(2 + sheet_pitch())) {
        /* Every whole row the region can hold, and not one fewer. The `- 1` here gave up a row so a person could see
         * there was more below; a ring that reaches the end and a scrollbar that says so do that job now, and the row it
         * cost was a row a person could have been reading (D144). The remainder the rounding still throws away is
         * reported by ./render budget's residual field, so a panel where it exceeds a row says so. */
        const int16_t rows_fit = (int16_t)((pg->body_h - 2) / sheet_pitch());
        pg->body_h = (int16_t)(2 + (rows_fit > 0 ? rows_fit : 1) * sheet_pitch());
    }
    lv_obj_t *b = reuse ? s_sheet_body : lv_obj_create(page);
    if (!reuse) lv_obj_remove_style_all(b);
    lv_obj_set_pos(b, 0, top);
    lv_obj_set_size(b, W, pg->body_h);
    s_sheet_body = b;
    lv_obj_set_flex_flow(b, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(b, 2, 0);
    lv_obj_set_style_pad_left(b, 5, 0);
    lv_obj_set_style_pad_right(b, 5, 0);
    lv_obj_set_style_pad_top(b, 2, 0);
    /* The region scrolls: clearing LV_OBJ_FLAG_SCROLLABLE here is what left a page 330 px taller than its box with no
     * bar and no way to reach the rest of it. */
    lv_obj_add_flag(b, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(b, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(b, LV_SCROLLBAR_MODE_AUTO);
    /* The bar the mode asks for, drawn to the width the other pages use: AUTO alone draws LVGL's default bar, which
     * on this panel is a bar nobody can see. */
    lv_obj_set_style_width(b, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(b, hb_hex(HB_C_TXT2), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(b, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(b, 0, LV_PART_SCROLLBAR);
    pg->body = b;
}


void hb_sheet_page_foot(hb_sheet_page_t *pg, const char *const *acts, const uint32_t *cols, uint8_t n)
{
    if (!pg || !pg->page) return;
    /* T3: the body ends on its last whole child, measured from the children rather than rounded to a pitch. The settings
     * page's cards are three different heights - a section header, a switch row, a two-line row - so no single pitch can
     * land the edge on a card boundary there, and an edge that lands inside one shows six pixels of a nine-pixel line.
     * That was twelve frames on three boards: the fold cut the NFC reader row at 6 px of 9. A list of identical rows
     * rounds to the same place either way; this page only lands on a boundary by the sum. */
    if (pg->body) {
        /* The ordering is the rule: the body is measured first, and the whole-row rounding below is the last thing that
         * runs on it. A measurement after the rounding left a label at the fold cut to 2 px on three t-deck frames while
         * the body's own height read the same both ways - see docs/DESIGN/SCROLL-REGION.md. */
        hb_app_measure_overflow(pg->body);
        /* The offset the page was left at goes back on the body, the object that holds the rows and kept its identity
         * across the rebuild (D143). Restoring it on the page object restored a number on the object that no longer
         * held them. */
        if (s_sheet_scroll > 0) {
            lv_obj_update_layout(pg->body);
            lv_obj_scroll_to_y(pg->body, s_sheet_scroll, LV_ANIM_OFF);
            lv_obj_update_layout(pg->body);
        }
        s_sheet_scroll = 0;
        lv_obj_update_layout(pg->body);
        const int32_t limit = (int32_t)lv_obj_get_height(pg->body);
        const int32_t gap = (int32_t)lv_obj_get_style_pad_row(pg->body, 0);
        const int32_t pad = (int32_t)lv_obj_get_style_pad_top(pg->body, 0);
        const uint32_t kids = lv_obj_get_child_count(pg->body);
        int32_t sum = pad;
        for (uint32_t i = 0; i < kids; i++) {
            lv_obj_t *c = lv_obj_get_child(pg->body, i);
            if (!c || lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
            const int32_t add = (int32_t)lv_obj_get_height(c) + (sum > pad ? gap : 0);
            if (sum + add > limit) break;
            sum += add;
        }
        if (sum > pad && sum < limit) lv_obj_set_height(pg->body, (lv_coord_t)sum);
    }
    hb_sheet_footer_back(pg->page, pg->w, (int16_t)(pg->h - hb_sheet_foot_h()), acts, cols, n, hb_font_for_cell(7));
}

lv_obj_t *hb_sheet_section(lv_obj_t *body, const char *t)
{
    lv_obj_t *box = lv_obj_create(body);
    lv_obj_remove_style_all(box);
    lv_obj_set_size(box, lv_pct(100), sheet_row_h());
    lv_obj_clear_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *l = hb_label(box, t, HB_C_TXT2, hb_font_for_cell(5));
    lv_obj_set_pos(l, 2, (lv_coord_t)(sheet_row_h() - 2 - hb_font_for_cell(5)->line_height));
    return box;
}

/* The row's plate is page_row's fill, the same one the sheet's pages already use: the focused ink is inherited from
 * that fill, so a row without it draws dark text on a dark background. */
/* The drawing's list row is not a card: the name, the line under it and the value, with a hairline between rows. The
 * plate is transparent at rest and takes the accent when the ring is on it, and the row's ink flips with it - a focused
 * row whose labels stayed light would be light on light. */
/* Every label in a row takes the page's ink while the row is focused, because the focus fill is the accent and the
 * muted colours were chosen against the dark page. Called from the focus callback and once at build time: a row can be
 * focused before its labels exist (lv_group_add_obj focuses the group's first object at the top of hb_sheet_row). */
static void row_focus_ink(lv_obj_t *r, bool on)
{
    if (!r) return;
    const uint32_t n = lv_obj_get_child_count(r);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(r, (int32_t)i);
        if (!c || !lv_obj_check_type(c, &lv_label_class)) continue;
        if (on) {
            if (!lv_obj_get_user_data(c)) {
                const lv_color_t own = lv_obj_get_style_text_color(c, 0);
                lv_obj_set_user_data(c, (void *)(uintptr_t)lv_color_to_u32(own));
            }
            lv_obj_set_style_text_color(c, hb_hex(HB_C_BG), 0);
        } else if (lv_obj_get_user_data(c)) {
            lv_obj_set_style_text_color(c, lv_color_hex((uint32_t)(uintptr_t)lv_obj_get_user_data(c)), 0);
        }
    }
}

static void sheet_row_focus_cb(lv_event_t *e)
{
    const lv_event_code_t c = lv_event_get_code(e);
    if (c != LV_EVENT_FOCUSED && c != LV_EVENT_DEFOCUSED) return;
    lv_obj_t *r = lv_event_get_target(e);
    const bool on = (c == LV_EVENT_FOCUSED);
    /* The value's colour was chosen against the page's dark background, and the focus state fills the row with the
     * accent: a muted value on that fill is barely readable, and every converted row with a value has the problem the
     * moment it takes the focus. The row carries the value's own colour in the label's user data, so the focus state
     * swaps it for the ink the name uses and the defocus puts it back. */
    row_focus_ink(r, on);
    if (0) {
        lv_obj_t *v = hb_sheet_row_value(r);
        if (v) {
            const uint32_t own = (uint32_t)(uintptr_t)lv_obj_get_user_data(v);
            lv_obj_set_style_text_color(v, hb_hex(on ? HB_C_BG : own), 0);
        }
        /* The description too: it is the muted colour for the page's dark background, and the focus fill is the accent.
         * Every label in the row takes the ink while the row is focused, which is what makes the row one object on the
         * glass rather than a fill with text of three different contrasts on it. */
        const uint32_t n = lv_obj_get_child_count(r);
        for (uint32_t i = 0; i < n; i++) {
            lv_obj_t *c = lv_obj_get_child(r, (int32_t)i);
            if (!c || !lv_obj_check_type(c, &lv_label_class) || c == v) continue;
            if (on) {
                if (!lv_obj_get_user_data(c)) {
                    const lv_color_t own = lv_obj_get_style_text_color(c, 0);
                    lv_obj_set_user_data(c, (void *)(uintptr_t)lv_color_to_u32(own));
                }
                lv_obj_set_style_text_color(c, hb_hex(HB_C_BG), 0);
            } else if (lv_obj_get_user_data(c)) {
                lv_obj_set_style_text_color(c, lv_color_hex((uint32_t)(uintptr_t)lv_obj_get_user_data(c)), 0);
            }
        }
    }
    /* The trailing note is not a row and nothing in the ring can land on it, so the last focusable row takes the body to
     * its maximum: one rule, and the note at the foot becomes readable on a panel too short to show it (D143's floor).
     *
     * A person turning onto that row is the rule's subject, and a page focusing its own row is not. The BLE page rebuilds
     * itself on a poll and puts the ring back on its stop row afterwards; the Wi-Fi page's poll redraws its page and the
     * action row is the only member of an empty group as it is built, so it takes the focus by itself. Both are the page
     * talking to itself in the middle of a build, and both scrolled the body to its end before the frame was drawn - 26
     * frames at one point, every label above the top edge. The input device is the fact that separates them: a turn or a
     * press has one active while its event is dispatched, and a call from code has none. */
    if (on && lv_indev_get_act() != NULL) {
        lv_obj_t *body = lv_obj_get_parent(r);
        if (body) {
            bool later = false;
            lv_area_t ar;
            lv_obj_get_coords(r, &ar);
            const uint32_t n = lv_obj_get_child_count(body);
            for (uint32_t i = 0; i < n; i++) {
                lv_obj_t *c2 = lv_obj_get_child(body, (int32_t)i);
                if (!c2 || c2 == r || lv_obj_has_flag(c2, LV_OBJ_FLAG_HIDDEN)) continue;
                if (!lv_obj_has_flag(c2, LV_OBJ_FLAG_CLICKABLE)) continue;
                lv_area_t ac;
                lv_obj_get_coords(c2, &ac);
                if (ac.y1 > ar.y1) { later = true; break; }
            }
            if (!later) {
                lv_obj_update_layout(body);
                lv_obj_scroll_to_y(body, lv_obj_get_scroll_y(body) + lv_obj_get_scroll_bottom(body), LV_ANIM_OFF);
                lv_obj_update_layout(body);
            }
        }
    }
    const uint32_t n = lv_obj_get_child_count(r);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *ch = lv_obj_get_child(r, i);
        if (!lv_obj_check_type(ch, &lv_label_class)) continue;
        /* The children are built in a fixed order - name, detail, value, caret - so the ink each one returns to is
         * known here rather than stored. */
        uint32_t col = HB_C_TXT;
        if (i == 1) col = HB_C_TXT2;
        else if (i == 3) col = HB_C_BLUE;
        else if (i == 2) col = (uint32_t)(uintptr_t)lv_obj_get_user_data(ch);
        lv_obj_set_style_text_color(ch, hb_hex(on ? HB_C_BG : col), 0);
    }
}

static lv_obj_t *sheet_row_plate(lv_obj_t *body, int16_t h)
{
    lv_obj_t *r = lv_obj_create(body);
    lv_obj_remove_style_all(r);
    lv_obj_set_size(r, lv_pct(100), h);
    lv_obj_clear_flag(r, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_bg_opa(r, LV_OPA_TRANSP, 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(r, hb_hex(HB_C_LINE), 0);
    lv_obj_set_style_bg_color(r, hb_hex(HB_C_BLUE), LV_STATE_FOCUSED);
    lv_obj_set_style_bg_opa(r, LV_OPA_COVER, LV_STATE_FOCUSED);
    lv_obj_set_style_border_color(r, hb_hex(HB_C_BLUE), LV_STATE_FOCUSED);
    lv_obj_add_event_cb(r, sheet_row_focus_cb, LV_EVENT_FOCUSED, NULL);
    lv_obj_add_event_cb(r, sheet_row_focus_cb, LV_EVENT_DEFOCUSED, NULL);
    return r;
}

lv_obj_t *hb_sheet_row(lv_obj_t *body, const char *t, const char *d, const char *v, uint32_t vcol, bool chev)
{
    const lv_font_t *nf = hb_font_for_cell(7), *df = hb_font_for_cell(5);
    /* The row's height comes from the labels LVGL actually laid out, not from the fonts' line heights: a panel whose
     * face is taller than its nominal cell drew the line under the name clipped by the row, which is a sentence cut in
     * half rather than a row that is a few pixels short. */
    const int16_t h = sheet_row_h();
    lv_obj_t *r = sheet_row_plate(body, h);
    /* The row is a stop the ring can land on, and a row the body is not showing is scrolled into view when it takes
     * the focus: a list the ring cannot walk is not a list. */
    {
        lv_group_t *g = hb_ui_group();
        if (g) lv_group_add_obj(g, r);
        lv_obj_add_flag(r, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    }
    lv_obj_t *lab = hb_label(r, t, HB_C_TXT, nf);
    lv_obj_set_pos(lab, 5, 2);
    if (d) {
        lv_obj_t *dl = hb_label(r, d, HB_C_TXT2, df);
        /* The face's line height is not its ink's height: montserrat_5 is 7 px tall on a 2 px base line, and a label
         * boxed to the line height cut the bottom row off every glyph - measured on 12-recon-scope and again on
         * 07-settings, where the same two-line row is drawn. The box gets the line plus the face's own descent. */
        lv_obj_set_pos(dl, 5, (lv_coord_t)(2 + nf->line_height));
    }
    if (v) {
        const int16_t vw = (int16_t)hb_text_w(v, df);
        const int16_t x = (int16_t)(s_sheet_w - 10 - 5 - vw);
        lv_obj_t *vl = hb_label(r, v, vcol, df);
        lv_obj_set_user_data(vl, (void *)(uintptr_t)vcol);
        lv_obj_set_pos(vl, x, (lv_coord_t)((h - 2 - df->line_height) / 2));
        if (chev) {
            lv_obj_t *c = hb_label(r, ">", HB_C_BLUE, df);
            lv_obj_set_pos(c, (lv_coord_t)(x - 8), (lv_coord_t)((h - 2 - df->line_height) / 2));
        }
    }
    /* The row's height is what it contains, not the two line heights it was built from: a row is a container, and a
     * container smaller than its content clips - the rule the notice band and the workspace both had to learn. The
     * lowest edge of any child plus the row's own 2 px, and the row is never shorter than the one-line form it was
     * asked for, so a row with no description keeps its old height. */
    {
        lv_obj_update_layout(r);
        lv_coord_t bottom = 0;
        for (uint32_t i = 0; i < lv_obj_get_child_count(r); i++) {
            lv_obj_t *c = lv_obj_get_child(r, (int32_t)i);
            if (!c || lv_obj_has_flag(c, LV_OBJ_FLAG_HIDDEN)) continue;
            const lv_coord_t b = lv_obj_get_y(c) + lv_obj_get_height(c);
            if (b > bottom) bottom = b;
        }
        const lv_coord_t need = (lv_coord_t)(bottom + 2);
        if (need > h) lv_obj_set_height(r, need);
    }
    /* A row can already be focused when its labels are made: lv_group_add_obj runs at the top of this function and the
     * group focuses its first object there, so the focus callback ran with no value to colour. The state is applied once
     * the labels exist, which is the same rule the callback applies on every later focus. */
    if (lv_obj_has_state(r, LV_STATE_FOCUSED)) row_focus_ink(r, true);
    return r;
}

lv_obj_t *hb_sheet_row_value(lv_obj_t *row)
{
    if (!row) return NULL;
    const uint32_t n = lv_obj_get_child_count(row);
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(row, (int32_t)i);
        if (c && lv_obj_check_type(c, &lv_label_class) && lv_obj_get_user_data(c)) return c;
    }
    return NULL;
}

lv_obj_t *hb_sheet_row_switch(lv_obj_t *body, const char *t, const char *d, bool on, lv_event_cb_t cb, void *ud)
{
    const lv_font_t *nf = hb_font_for_cell(7), *df = hb_font_for_cell(5);
    const int16_t h = sheet_row_h();
    lv_obj_t *r = sheet_row_plate(body, h);
    /* The row is a stop the ring can land on, and a row the body is not showing is scrolled into view when it takes
     * the focus: a list the ring cannot walk is not a list. */
    {
        lv_group_t *g = hb_ui_group();
        if (g) lv_group_add_obj(g, r);
        lv_obj_add_flag(r, LV_OBJ_FLAG_SCROLL_ON_FOCUS);
    }
    lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
    if (cb) lv_obj_add_event_cb(r, cb, LV_EVENT_CLICKED, ud);
    lv_obj_t *lab = hb_label(r, t, HB_C_TXT, nf);
    lv_obj_set_pos(lab, 5, 2);
    if (d) {
        lv_obj_t *dl = hb_label(r, d, HB_C_TXT2, df);
        /* The face's line height is not its ink's height: montserrat_5 is 7 px tall on a 2 px base line, and a label
         * boxed to the line height cut the bottom row off every glyph - measured on 12-recon-scope and again on
         * 07-settings, where the same two-line row is drawn. The box gets the line plus the face's own descent. */
        lv_obj_set_pos(dl, 5, (lv_coord_t)(2 + nf->line_height));
    }
    /* The drawing's switch: a pill with the knob at the end it is on. A word would be a second way to say the same
     * thing and the sheet draws the switch, so the switch is what the row carries. */
    const int16_t pw = 22, ph = 10;
    lv_obj_t *pill = lv_obj_create(r);
    lv_obj_remove_style_all(pill);
    lv_obj_set_size(pill, pw, ph);
    lv_obj_set_pos(pill, (lv_coord_t)(s_sheet_w - 10 - 5 - pw), (lv_coord_t)((h - 2 - ph) / 2));
    lv_obj_clear_flag(pill, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(pill, (lv_coord_t)(ph / 2), 0);
    lv_obj_set_style_border_width(pill, 1, 0);
    lv_obj_set_style_border_color(pill, hb_hex(on ? HB_C_OK : HB_C_DISABLED), 0);
    lv_obj_set_style_bg_color(pill, hb_hex(on ? HB_C_OK : HB_C_BG2), 0);
    lv_obj_set_style_bg_opa(pill, LV_OPA_COVER, 0);
    /* The track's corners are round and the knob is its child now: without this the pill's corner clip cuts the
     * knob's own edge, which is a pixel the switch did not lose when the knob was the pill's neighbour. */
    lv_obj_add_flag(pill, LV_OBJ_FLAG_OVERFLOW_VISIBLE);
    /* The knob is the pill's own child, not its neighbour: it is drawn inside the track it travels along, and as a
     * sibling of it the record had the two boxes in the same pixels on every row - the knob is the only thing inside
     * the pill, so its offsets are the pill's own 2 px inset from the end the switch is on. Nothing about the row's
     * press changes: the row carries the click and neither the pill nor the knob is clickable or in the ring. */
    lv_obj_t *knob = lv_obj_create(pill);
    lv_obj_remove_style_all(knob);
    lv_obj_set_size(knob, (lv_coord_t)(ph - 4), (lv_coord_t)(ph - 4));
    /* The pill's border is one pixel and a child is placed inside it, so the knob's own offsets are the pill's
     * inset less that pixel: the same place on the glass the knob had when it was the pill's neighbour. */
    lv_obj_set_pos(knob, (lv_coord_t)((on ? pw - ph + 2 : 2) - 1), 1);
    lv_obj_clear_flag(knob, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_style_radius(knob, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(knob, hb_hex(on ? HB_C_BG : HB_C_TXT2), 0);
    lv_obj_set_style_bg_opa(knob, LV_OPA_COVER, 0);
    return r;
}
