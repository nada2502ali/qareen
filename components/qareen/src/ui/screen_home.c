#include "hb_screens.h"
#include "hb_caps.h"
#include "hb_toolkit.h"
#include "hb_theme.h"
#include "hb_app.h"
#include "hb_sys.h"
#include "hb_widgets.h"
#include "hb_scope.h"
#include "hb_claims.h"
#include "hb_ui.h"
#include "hb_board_profile.h"
#include <stdio.h>
#include <string.h>

// The launcher, built from the toolkit instead of a flex column of cards.
// Every cell is hb_tile, so the capability state under an app name comes from
// the claim register by id and cannot be typed into the screen. The refused
// capabilities are drawn as tiles too: a product that says what it will not do
// is easier to trust than one that only lists what it has.

static const char *PILLARS[] = { "TERMINAL", "WI-FI", "FILES", "MISSION", "SETTINGS" };
static const char *PILLAR_ICONS[] = { "terminal", "wifi", "files", "mission", "settings" };
#define PILLAR_COUNT 5

// Only refused claims that name a radio act get a tile. C21 (timestamp anchor)
// is an evidence claim and C25 (message spam) has no radio at all; both belong
// on their own screens, not in the app grid.
static lv_obj_t *s_first_tile;

static const char *REFUSED_TILES[] = { "C17", "C18", "C19", "C22", "C23", "C24" };
#define REFUSED_TILE_COUNT (sizeof(REFUSED_TILES) / sizeof(REFUSED_TILES[0]))

static void tile_clicked(lv_event_t *e)
{
    const char *id = (const char *)lv_event_get_user_data(e);
    if (!id) return;
    if (!hb_tile_opens(lv_event_get_target(e))) return;
    hb_ui_open_app(id);
}

/* D92 deleted the launcher's side panel, and with it the three helpers that built its rows:
 * stat_line, count_line and section_label. They were left defined and never called, which the target
 * compiler reported as three unused functions and nothing acted on. Dead code in a page is not
 * harmless: the next reader sees a stat row the page is supposed to have and goes looking for the bug
 * that stopped it drawing. Deleted rather than kept "in case": the width D92 recorded is what a
 * future panel would be built from, not these. */
void hb_screen_home_build(lv_obj_t *parent)
{
    /* Q525: the accessor names a tile of THIS build. It used to be assigned only when NULL, so after the launcher
     * was rebuilt - hb_ui.c cleans it on APP_CRASHED or PERM_DENIED and builds it again - it named an object the
     * clean had taken out of the tree, and the repair that focuses the first tile would have focused a dead one.
     * Cleared first, before the size guard, so a build that returns early cannot leave the old pointer behind. */
    s_first_tile = NULL;
    const hb_sys_state_t *st = hb_sys_state();
    lv_display_t *disp = lv_display_get_default();
    int32_t W = disp ? lv_display_get_horizontal_resolution(disp) : lv_obj_get_width(parent);
    int32_t H = disp ? lv_display_get_vertical_resolution(disp) : lv_obj_get_height(parent);
    if (W <= 0 || H <= 0) return;

    hb_geo_out_t g;
    hb_geo((uint16_t)W, (uint16_t)H, &g);
    // The layout report is per frame, so the harness can assert this build.
    hb_lay_reset();
    // Size the icon box to the largest glyph in the menu before anything is
    // placed: a 24 px glyph in a 16 px box is what put labels on top of icons.
    {
        uint16_t maxg = 0;
        for (size_t i = 0; i < hb_app_count(); i++) {
            const hb_app_t *a = hb_app_at(i);
            if (!a || !a->icon) continue;
            uint8_t sc = 1;
            const hb_px_icon_t *px = hb_px_icon(a->icon, g.icon_px, &sc);
            if (!px) continue;
            uint16_t wpx = (uint16_t)(px->w * sc), hpx = (uint16_t)(px->h * sc);
            if (wpx > maxg) maxg = wpx;
            if (hpx > maxg) maxg = hpx;
        }
        hb_geo_fit_icons(&g, maxg);
    }

    lv_obj_set_size(parent, W, H);
    lv_obj_set_pos(parent, 0, 0);
    lv_obj_set_style_bg_color(parent, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);

    // --- header: device, scope, battery
    char scope[40];
    const hb_scope_t *sc = hb_scope_current();
    if (hb_scope_confirmed() && sc) snprintf(scope, sizeof scope, "SCOPE %.20s", sc->cidr);
    else if (hb_scope_active()) snprintf(scope, sizeof scope, "SCOPE AWAITING CONFIRM");
    else snprintf(scope, sizeof scope, "NO SCOPE SET");   // claim C02, and it is true
    hb_header(parent, &g, st->device_id, scope, st->battery_pct, st->battery_src, st->sd_ok);

    // --- pillar rail
    lv_obj_t *rail = hb_rail(parent, &g, PILLARS, PILLAR_ICONS, PILLAR_COUNT, 0);
    if (rail) lv_obj_set_pos(rail, 0, g.top);

    // --- tile grid
    // A 170 px wide panel has no room for the scope line in the header, so the
    // strip above the hints carries it instead of losing it (D78).
    bool narrow = g.w < 240;
    // g.bottom already excludes the scope strip, so the band is just the space
    // between the strips. The pitch carries the gap: cells that abut look like
    // one tall cell and the eye loses the row boundary.
    uint16_t band = (uint16_t)(g.bottom > g.top ? g.bottom - g.top : 0);
    uint16_t pitch = (uint16_t)(hb_tile_height(&g, "wifi") + g.gap);
    for (size_t i = 0; i < hb_app_count(); i++) {
        const hb_app_t *a = hb_app_at(i);
        if (!a) continue;
        uint16_t h = hb_tile_height(&g, a->icon);
        if (h > pitch) pitch = h;
    }
    uint16_t rows = pitch ? (uint16_t)((band + g.gap) / pitch) : 1;
    if (rows < 1) rows = 1;
    // Spread the rows across the whole band instead of stacking them at the top
    // and leaving dead space above the strip.
    pitch = (uint16_t)(band / rows);
    // Tiles take the height the row actually gets, so the band is filled instead of
    // leaving dead space under the last row.
    g.row_h = (uint16_t)(pitch > g.gap ? pitch - g.gap : pitch);
    uint16_t capacity = (uint16_t)(rows * g.cols);
    // Absent hardware is absent from the menu, not greyed (D78).
    uint16_t avail = 0;
    for (size_t i = 0; i < hb_app_count(); i++) {
        const hb_app_t *a = hb_app_at(i);
        if (a && hb_caps_app_available(a->id)) avail++;
    }
    uint16_t total = (uint16_t)(avail + REFUSED_TILE_COUNT);
    uint16_t shown = total < capacity ? total : capacity;

    uint16_t col = 0, row = 0;
    for (size_t i = 0; i < hb_app_count() && col + row * g.cols < shown; i++) {
        const hb_app_t *a = hb_app_at(i);
        if (!a || !hb_caps_app_available(a->id)) continue;
        hb_tile_cfg_t cfg;
        memset(&cfg, 0, sizeof cfg);
        cfg.label = a->name;
        cfg.icon = a->icon;
        cfg.claim_id = hb_claim_for_app(a->id);
        lv_obj_t *t = hb_tile(parent, &g, &cfg);
        if (!t) continue;
        lv_obj_set_pos(t, (lv_coord_t)(g.x0 + col * (g.cell_w + g.gap)), (lv_coord_t)(g.top + row * pitch));
        lv_obj_add_event_cb(t, tile_clicked, LV_EVENT_CLICKED, (void *)a->id);
        // Only tiles that can open take focus: a refused act is skipped by the
        // encoder rather than offered and then declined.
        lv_group_t *grp = hb_ui_group();
        if (grp && hb_tile_opens(t)) {
            lv_group_add_obj(grp, t);
            if (!s_first_tile) s_first_tile = t;
        }
        if (++col >= g.cols) { col = 0; row++; }
    }
    for (size_t i = 0; i < REFUSED_TILE_COUNT && col + row * g.cols < shown; i++) {
        const hb_claim_t *cl = hb_claim_by_id(REFUSED_TILES[i]);
        if (!cl) continue;
        hb_tile_cfg_t cfg;
        memset(&cfg, 0, sizeof cfg);
        cfg.label = cl->text;
        cfg.claim_id = cl->id;
        lv_obj_t *t = hb_tile(parent, &g, &cfg);
        if (!t) continue;
        lv_obj_set_pos(t, (lv_coord_t)(g.x0 + col * (g.cell_w + g.gap)), (lv_coord_t)(g.top + row * pitch));
        if (++col >= g.cols) { col = 0; row++; }
    }

    if (narrow) {
        // The scope line gets its own strip under the content band rather than
        // fighting the header for room (docs/LAYOUT.md, drop order step 5).
        const lv_font_t *sf = hb_font_for_cell(g.face->micro.cell_h);
        char sbuf[40];
        /* This loop measured the whole scope string on every pass, so `cut` walked to 0
         * and the strip printed nothing at all on every narrow profile (Q45). It is the
         * toolkit's fitter now - the same one the header and footer use - so the cut is
         * measured against the shortened text and a space, not a byte, is where it lands. */
        hb_text_fit(sbuf, sizeof sbuf, scope, (int)g.avail, sf);
        lv_obj_t *sl = hb_label(parent, sbuf, HB_C_TXT2, sf);
        // Inside the strip with 2 px above and below: text touching its own
        // strip edge is clipped, which is what happened at 288..305 in a strip
        // ending at 305.
        lv_obj_set_pos(sl, (lv_coord_t)g.x0, (lv_coord_t)(g.bottom + 2));
        lv_obj_set_size(sl, g.avail, (lv_coord_t)(g.scope_h - 4));
    }

    // --- footer hints, worded for the control surface this board reports
    static const char *enc_keys[3] = { "TURN", "PRESS", "HOLD" };
    static const char *btn_keys[3] = { "A", "B", "X" };
    char more[16];
    const char *keys[3];
    const char *acts[3] = { "OPEN", "BACK", "SCOPE" };
    if (st->input_kind == HB_INPUT_ENCODER || st->input_kind == HB_INPUT_TRACKBALL) {
        for (int i = 0; i < 3; i++) keys[i] = enc_keys[i];
        acts[0] = "MOVE";
        acts[1] = "OPEN";
        acts[2] = "SCOPE";
    } else {
        for (int i = 0; i < 3; i++) keys[i] = btn_keys[i];
    }
    if (shown < total) {
        snprintf(more, sizeof more, "%u MORE", (unsigned)(total - shown));
        // On a narrow panel the footer keeps the first hint and the count, and
        // the count has no key of its own: it is not something you press.
        if (g.w < 240) { keys[1] = ""; acts[1] = more; }
        // The count is not something you press, so it carries no key on either
        // layout: "HOLD 11 MORE" read as an offer to press HOLD for more.
        else { keys[2] = ""; acts[2] = more; }
    }
    hb_footer(parent, &g, keys, acts, (uint8_t)(g.w < 240 && shown < total ? 2 : 3));
}

lv_obj_t *hb_screen_home_first(void)
{
    return s_first_tile;
}
