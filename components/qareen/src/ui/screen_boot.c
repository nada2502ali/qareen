#include "hb_screens.h"
#include "hb_bootfault.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_ui.h"
#include "hb_sys.h"
#include "hb_toolkit.h"
#include "hb_hal.h"
#include "hb_caps.h"
#include "hb_versions.h"
#include <stdio.h>
#include <string.h>

// The five-stage intro. Stage 1 is the mark, 2 the board, 3 the self test,
// 4 ready, 5 fail. A row is drawn only for hardware that answers: a step that
// cannot be probed shows "--", never a green OK it did not earn.

typedef enum { STEP_OK, STEP_FAIL, STEP_SKIP } step_state_t;

static lv_obj_t *s_root, *s_mark, *s_word, *s_meta, *s_rule, *s_board, *s_profile;
static lv_obj_t *s_rows[HB_BOOT_STEP_COUNT][4];
// How many step rows the last build actually drew: on a short panel the block is
// shorter than the step list, and the stage pass must not touch rows that were
// never created.
static int s_rows_drawn;
static lv_obj_t *s_footer[3];
static int s_stage;
static int s_forced = -1;

static uint8_t face_class(void)
{
    hb_geo_out_t g;
    hb_geo(lv_display_get_horizontal_resolution(NULL),
           lv_display_get_vertical_resolution(NULL), &g);
    return g.cls;
}

static const hb_faces_t *faces(void) { return &hb_faces[face_class()]; }

static step_state_t probe_step(int i, uint32_t *ms)
{
    const hb_sys_state_t *st = hb_sys_state();
    *ms = 0;
#ifdef HB_HOST_BUILD
    // The render harness has no panel, no card and no radio. It must not show
    // a green OK for hardware that is not there.
    (void)st;
    /* Q396: the harness has the panel it is drawing on and nothing else - no PSRAM, no card, no radio. It used
     * to answer OK for PSRAM as well, which put a green claim in every frame offered as proof. */
    if (i >= 1) return STEP_SKIP;
    *ms = 0;                      // no measurement exists off-device
    return STEP_OK;
#endif
    /* Q396: these durations were invented - 8 ms for the panel, 2 for PSRAM, 31 for the FAT volume, 64 for the
     * radio - and printed as if measured. A plausible number is worse than none: it survives review. Nothing is
     * reported as a duration until one is measured, and a step is OK only when a state the device reports proves
     * it. The file's own header said this from twelve lines away. */
    switch (i) {
    case 0: return STEP_OK;                                            // the panel we are drawing on
    case 1: return (st->psram_total_kb > 0) ? STEP_OK : STEP_FAIL;     // PSRAM the allocator can see
    case 2: return st->sd_ok ? STEP_OK : STEP_FAIL;                    // FAT volume, not SD
    case 3: return (st->radio_present || hb_hal_radio_owner()) ? STEP_OK : STEP_FAIL;
    case 4: *ms = 0;  return STEP_SKIP;                                // NFC not probed yet
    case 5: *ms = 0;  return STEP_SKIP;                                // device key not read yet
    default: return STEP_SKIP;
    }
}

static void stage_apply(int stage)
{
    if (stage < 1) stage = 1;
    if (stage > 5) stage = 5;
    s_stage = stage;
    const hb_faces_t *f = faces();
    int mh = f->micro.cell_h;

    lv_obj_add_flag(s_mark, stage >= 1 ? LV_OBJ_FLAG_HIDDEN : LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_mark, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_word, stage == 1 ? LV_OBJ_FLAG_HIDDEN : LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_word, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_meta, stage >= 1 ? LV_OBJ_FLAG_HIDDEN : LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_meta, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_rule, stage >= 2 ? LV_OBJ_FLAG_HIDDEN : LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_rule, stage >= 2 ? LV_OBJ_FLAG_HIDDEN : LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_board, stage >= 2 ? LV_OBJ_FLAG_HIDDEN : LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_board, stage >= 2 ? LV_OBJ_FLAG_HIDDEN : LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(s_profile, stage >= 2 ? LV_OBJ_FLAG_HIDDEN : LV_OBJ_FLAG_HIDDEN);
    lv_obj_clear_flag(s_profile, stage >= 2 ? LV_OBJ_FLAG_HIDDEN : LV_OBJ_FLAG_HIDDEN);

    // self test rows: stage 3 walks them, 4 shows them all, 5 shows the halt
    int shown = 0;
    if (stage == 3) shown = 0;
    if (stage >= 4) shown = HB_BOOT_STEP_COUNT;
    for (int i = 0; i < s_rows_drawn; i++) {
        int visible = i < shown;
        if (stage == 5 && i > 2) visible = 0;    // nothing after the halt
        for (int c = 0; c < 4; c++) {
            if (!s_rows[i][c]) continue;
            if (visible) lv_obj_clear_flag(s_rows[i][c], LV_OBJ_FLAG_HIDDEN);
            else lv_obj_add_flag(s_rows[i][c], LV_OBJ_FLAG_HIDDEN);
        }
    }
    for (int i = 0; i < 3; i++) {
        if (!s_footer[i]) continue;
        int visible = (stage >= 4);
        if (stage == 5 && i == 0) visible = 0;
        if (visible) lv_obj_clear_flag(s_footer[i], LV_OBJ_FLAG_HIDDEN);
        else lv_obj_add_flag(s_footer[i], LV_OBJ_FLAG_HIDDEN);
    }
    (void)mh;
}

void hb_screen_boot_force_stage(int stage) { s_forced = stage; stage_apply(stage); }
int hb_screen_boot_stage(void) { return s_stage; }

static void tick_cb(lv_timer_t *t)
{
    if (s_forced >= 0) { lv_timer_del(t); return; }
    s_stage++;
    stage_apply(s_stage);
    /* Five stages, five ticks. The terminal condition was 4, so the last frame -
     * the one that carries the fail state - never appeared, and stage_apply()'s
     * stage-5 branch was dead code the design and the renders still showed (Q23). */
    if (s_stage >= 5) {
        hb_ui_after_boot();
        if (s_root) lv_obj_add_flag(s_root, LV_OBJ_FLAG_HIDDEN);
        lv_timer_del(t);
    }
}

void hb_screen_boot_build(lv_obj_t *parent)
{
    s_root = parent;
    const hb_faces_t *f = faces();
    const hb_fonts_t *fonts = hb_fonts();
    int m = 8, y = 8;
    if (lv_obj_get_width(parent) < 300) m = 4;

    lv_obj_set_style_bg_color(parent, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(parent, LV_OPA_COVER, 0);

    // stage 1: the mark, and the version line the design puts under it
    // the mark follows the class scale, not a fixed pixel count
    // The pair grows together: the wordmark steps with the mark (30 px at L,
    // 60 at XL) so it reads as the brand line, not a corner label.
    uint8_t cls = face_class();
    int mark_px = HB_INTRO_MARK_PX(cls);
    const hb_caps_t *cap = hb_caps_active();
    const char *bname = (cap && cap->board && cap->board[0]) ? cap->board : "unknown";
    const lv_font_t *wface = hb_font_for_cell(cls >= 3 ? 60 : cls == 2 ? 30 : cls == 1 ? 23 : 14);
    s_mark = hb_logo(parent, mark_px, HB_C_TXT, HB_C_CYAN);
    if (s_mark) lv_obj_align(s_mark, LV_ALIGN_TOP_LEFT, m, y);
    s_word = hb_label(parent, "QAREEN", HB_C_TXT, wface);
    lv_obj_align(s_word, LV_ALIGN_TOP_LEFT, m + mark_px + 10, y);
    // The version line named the T-Embed on every board: a Cardputer booted
    // claiming to be a T-Embed. It is built from the active profile and the
    // firmware's own version string, and it shortens rather than running off a
    // narrow panel into the margin.
    char meta[64];
    snprintf(meta, sizeof meta, "%s  %s", HB_FW_VERSION, bname);
    s_meta = hb_label(parent, meta, HB_C_TXT2, fonts->f_xs);
    lv_obj_set_width(s_meta, lv_display_get_horizontal_resolution(lv_obj_get_display(parent))
                             - (m + mark_px + 10) - 4);
    lv_label_set_long_mode(s_meta, LV_LABEL_LONG_DOT);
    lv_obj_align(s_meta, LV_ALIGN_TOP_LEFT, m + mark_px + 10,
                 y + (mark_px > 30 ? mark_px : 30) + 2);

    // stage 2: the hairline, then the board and profile lines
    s_rule = lv_obj_create(parent);
    lv_obj_remove_style_all(s_rule);
    lv_obj_set_size(s_rule, lv_pct(100) - 2 * m, HB_RULE);
    lv_obj_set_style_bg_color(s_rule, hb_hex(HB_C_LINE), 0);
    lv_obj_set_style_bg_opa(s_rule, LV_OPA_COVER, 0);
    // The block under the mark used to start at a fixed 74 px, which is right on
    // a 240 px panel and 24 px too low on a 135 px one, where it pushed the board
    // and profile lines into the footer. It starts where the version line ends,
    // with the designed gap kept where the panel has the room for it.
    lv_obj_update_layout(parent);
    const lv_coord_t dh0 = lv_display_get_vertical_resolution(lv_obj_get_display(parent));
    int top = (int)lv_obj_get_y(s_meta) + (int)lv_obj_get_height(s_meta) + (dh0 >= 200 ? 30 : 4);
    if (top < y + 40) top = y + 40;
    lv_obj_align(s_rule, LV_ALIGN_TOP_LEFT, m, top - 6);

    /* Q393: the panel size is the first thing to go on a narrow board - the full line read "BOARD t-embed
     * 170x3..." on a 170 px panel, the same defect as the note below it, one row up. */
    /* Measured, not guessed: 320 px holds the full board, profile and lost-items lines; 240 and 170 do not, and
     * each truncated at the last word ("PROFILE cardputer - no scope - n..."). */
    const bool narrow_panel = lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) < 280;
    char bline[96];
    if (narrow_panel) snprintf(bline, sizeof bline, "BOARD  %s", bname);
    else snprintf(bline, sizeof bline, "BOARD  %s  %ux%u", bname,
                  (unsigned)(cap ? cap->width : 0), (unsigned)(cap ? cap->height : 0));
    /* Shortened here, by measurement, with a mark: the dot mode this relied on
     * drew no dots on either narrow panel, so the line was cut at the last word
     * that fitted and the frame looked finished. */
    const int32_t lw = lv_display_get_horizontal_resolution(lv_obj_get_display(parent)) - 2 * m - 4;
    char bshort[128];
    hb_fit_line(bshort, sizeof bshort, bline, lw, fonts->f_xs);
    s_board = hb_label(parent, bshort, HB_C_TXT, fonts->f_xs);
    lv_obj_set_width(s_board, lw);
    lv_label_set_long_mode(s_board, LV_LABEL_LONG_DOT);
    lv_obj_align(s_board, LV_ALIGN_TOP_LEFT, m, top);
    char pline[96];
    if (narrow_panel) snprintf(pline, sizeof pline, "PROFILE %s", bname);
    else snprintf(pline, sizeof pline, "PROFILE %s  -  no scope  -  no device key", bname);
    char pshort[128];
    hb_fit_line(pshort, sizeof pshort, pline, lw, fonts->f_xs);
    s_profile = hb_label(parent, pshort, HB_C_TXT2, fonts->f_xs);
    lv_obj_set_width(s_profile, lw);
    lv_label_set_long_mode(s_profile, LV_LABEL_LONG_DOT);
    // Each line is placed from the box above it, measured, not from a font metric
    // guessed at build time: the small face is not the height of the cell it was
    // named after, and a 3 px guess put the profile line inside the board line.
    lv_obj_update_layout(parent);
    lv_obj_align(s_profile, LV_ALIGN_TOP_LEFT, m,
                 (int)lv_obj_get_y(s_board) + (int)lv_obj_get_height(s_board) + 2);
    lv_obj_update_layout(parent);

    // stage 3/4: the self test rows, one per step the firmware knows about
    int row_y = (int)lv_obj_get_y(s_profile) + (int)lv_obj_get_height(s_profile) + 6;
    int row_h = f->body.cell_h + 6;
    // The rows are pitched, not free: on a 240 px panel eight of them ran past
    // the footer and off the bottom, which also made the screen scroll and put a
    // scrollbar in the right margin. The pitch is now derived from the room the
    // footer leaves, and the name face follows the pitch, so the block fits the
    // panel it is drawn on instead of the panel it was designed on.
    // A boot screen is a fixed composition: it does not scroll, so an overflowing
    // block is a defect the reader cannot scroll away from, and the scrollbar it
    // used to raise also drew in the right margin.
    lv_obj_clear_flag(parent, LV_OBJ_FLAG_SCROLLABLE);
    const lv_coord_t dh = lv_display_get_vertical_resolution(lv_obj_get_display(parent));
    const int footer_top = (int)dh - 2 * (f->micro.cell_h + 2) - f->micro.cell_h - 4;
    int avail = footer_top - row_y;
    if (avail < 1) avail = 1;
    if (HB_BOOT_STEP_COUNT > 0 && row_h * HB_BOOT_STEP_COUNT > avail)
        row_h = avail / HB_BOOT_STEP_COUNT;
    const bool tight = row_h < f->body.cell_h + 6;
    const lv_font_t *name_f = tight ? fonts->f_xs : fonts->f_md;
    if (row_h < fonts->f_xs->line_height) row_h = fonts->f_xs->line_height;
    // Eight steps at the minimum pitch do not fit under the header block on a
    // 240 px panel. The rows that fit are drawn and the last slot says how many
    // did not: a step that is not shown is named, not dropped.
    int draw = HB_BOOT_STEP_COUNT;
    int more = 0;
    memset(s_rows, 0, sizeof s_rows);
    if (row_h > 0 && row_h * draw > avail) {
        draw = avail / row_h;
        more = HB_BOOT_STEP_COUNT - draw;
        if (draw < 1) {
            // No room for even one row: draw none. One row squeezed into the
            // footer is a row nobody can read, and it draws over the line that
            // says the device is ready.
            draw = 0;
            more = HB_BOOT_STEP_COUNT;
        } else if (more > 0) {
            if (draw > 1) draw -= 1;
            else { draw = 0; more = HB_BOOT_STEP_COUNT; }
        }
    }
    int unmeasured = 0;
    for (int i = 0; i < draw; i++) {
        uint32_t ms = 0;
        step_state_t st = probe_step(i, &ms);
        /* Q396: counted from the probe loop, never written as a literal - the row's whole point was that a
         * number nobody measured was printed as if it had been. */
        if (st == STEP_SKIP) unmeasured++;
        const char *name = hb_boot_steps[i].label;
        const char *detail = hb_boot_steps[i].bus;
        char status[16];
        if (st == STEP_OK && ms > 0) snprintf(status, sizeof(status), "OK  %u ms", (unsigned)ms);
        else if (st == STEP_OK) snprintf(status, sizeof(status), "OK");
        else if (st == STEP_FAIL) snprintf(status, sizeof(status), "FAIL");
        else snprintf(status, sizeof(status), "--");

        lv_obj_t *bg = NULL;
        if (st == STEP_FAIL) {
            bg = lv_obj_create(parent);
            lv_obj_remove_style_all(bg);
            lv_obj_set_size(bg, lv_pct(100) - 2 * m, row_h);
            lv_obj_set_style_bg_color(bg, hb_hex(HB_C_WARN), 0);
            lv_obj_set_style_bg_opa(bg, LV_OPA_COVER, 0);
            lv_obj_align(bg, LV_ALIGN_TOP_LEFT, m, row_y + i * row_h);
        }
        s_rows[i][0] = bg;
        uint32_t fg = (st == STEP_FAIL) ? HB_C_BG : HB_C_TXT;
        uint32_t dg = (st == STEP_FAIL) ? HB_C_BG : HB_C_TXT2;
        s_rows[i][1] = hb_label(parent, name, fg, name_f);
        lv_obj_align(s_rows[i][1], LV_ALIGN_TOP_LEFT, m + 2, row_y + i * row_h + 3);
        // The bus column is bounded and shortens, or it is not drawn: at a fixed
        // 150 px the string ran past the status column and off a 170 px panel,
        // drawing "ST7789 / SPI 40 MHz" into "OK" and into the right margin.
        const int dcol = m + (tight ? 96 : 150);
        const int dw = (int)lv_display_get_horizontal_resolution(lv_obj_get_display(parent))
                       - dcol - 48 - 4;
        char dshort[96];
        hb_fit_line(dshort, sizeof dshort, detail, dw >= 40 ? dw : 0, fonts->f_xs);
        s_rows[i][2] = (dw >= 40) ? hb_label(parent, dshort, dg, fonts->f_xs) : NULL;
        // The bus detail moves with the name face instead of sitting at a fixed
        // 150 px: in the small face the name ends sooner and the two would
        // otherwise leave a gap wide enough to read as two columns of nothing.
        if (s_rows[i][2]) {
            lv_obj_set_width(s_rows[i][2], dw);
            lv_label_set_long_mode(s_rows[i][2], LV_LABEL_LONG_DOT);
            lv_obj_align(s_rows[i][2], LV_ALIGN_TOP_LEFT, dcol, row_y + i * row_h + 4);
        }
        s_rows[i][3] = hb_label(parent, status, fg, fonts->f_xs);
        lv_obj_align(s_rows[i][3], LV_ALIGN_TOP_RIGHT, -m - 2, row_y + i * row_h + 4);
    }

    s_rows_drawn = draw;
    if (more > 0 && row_y + fonts->f_xs->line_height <= footer_top) {
        char note[64];
        /* Q396: this said "+1 more steps in Settings > Self test", which is both wrong grammar and a pointer to a
         * screen that does not exist - screen_settings.c has no self test. It says what is true: the steps did not
         * fit on this panel and are not shown. */
        snprintf(note, sizeof(note), "+%d more steps, not shown on this panel", more);
        hb_label(parent, note, HB_C_TXT2, fonts->f_xs);
        lv_obj_t *l = lv_obj_get_child(parent, lv_obj_get_child_count(parent) - 1);
        lv_obj_align(l, LV_ALIGN_TOP_LEFT, m, row_y + draw * row_h + 2);
    }

    /* Q396: a column of "--" must not read as a fault, and must not read as silence either. A dash is the honest
     * mark for a step this panel cannot measure; the count of them is the honest summary, derived above. */
    if (more == 0 && unmeasured > 0 && row_y + draw * row_h + 2 + fonts->f_xs->line_height <= footer_top) {
        char um[48];
        snprintf(um, sizeof um, "%d of %d steps unmeasured", unmeasured, draw);
        hb_label(parent, um, HB_C_TXT2, fonts->f_xs);
        lv_obj_t *l = lv_obj_get_child(parent, lv_obj_get_child_count(parent) - 1);
        lv_obj_align(l, LV_ALIGN_TOP_LEFT, m, row_y + draw * row_h + 2);
    }

    // stage 4/5 footer
    /* Q384: the boot's own warning takes this line. A device that booted with no settings store is not READY,
     * and this is the one screen an operator sees before anything else. */
    char ready[96];
    /* QAR-H13: the second footer line said "any key opens the launcher" and this page has no key handler - a
     * false claim about device behaviour on the page whose whole job is honest state. It says what actually
     * happens: the page advances itself and hides. Wiring a key path is its own row, because it cannot be
     * verified without a board and this project has none. */
    const char *second = narrow_panel ? "opens after the test" : "launcher opens when the self test ends";
    /* Narrow rows, measured: the full lines truncated at "READY scope none - u..." and "launcher opens when
     * th..." on a 170 px panel. Same rule as the board and profile rows - say less, but say all of it. */
    const char *ready_full = "READY  scope none  -  unsigned  -  radio idle";
    const char *ready_narrow = "READY  no scope";
    const char *fault = hb_boot_fault();
    if (fault[0]) {
        /* Q393: the headline, not the sentence. 756 px of text in a 158 px row left the operator reading "the
         * settings store did no" - the frame showed the half that does not carry the meaning. */
        const char *head = hb_boot_fault_headline_get();
        hb_fit_line(ready, sizeof ready, head[0] ? head : fault, lw, fonts->f_xs);
        s_footer[0] = hb_label(parent, ready, HB_C_WARN, fonts->f_xs);
        /* Q393: what was lost goes on the line under the headline, in words a person uses. */
        second = narrow_panel ? "PIN, grants, case, count" : "PIN, grants, case, count lost";
    } else {
        hb_fit_line(ready, sizeof ready, narrow_panel ? ready_narrow : ready_full, lw, fonts->f_xs);
        s_footer[0] = hb_label(parent, ready, HB_C_CYAN, fonts->f_xs);
    }
    lv_obj_align(s_footer[0], LV_ALIGN_BOTTOM_LEFT, m, -2 * (f->micro.cell_h + 2));
    char second_fit[96];
    hb_fit_line(second_fit, sizeof second_fit, second, lw, fonts->f_xs);
    s_footer[1] = hb_label(parent, second_fit, HB_C_TXT2, fonts->f_xs);
    lv_obj_align(s_footer[1], LV_ALIGN_BOTTOM_LEFT, m, -(f->micro.cell_h + 1));
    s_footer[2] = NULL;

    stage_apply(1);
    lv_timer_create(tick_cb, 220, NULL);
}
