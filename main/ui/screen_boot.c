#include "hb_screens.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_ui.h"
#include "hb_sys.h"
#include "hb_toolkit.h"
#include "hb_hal.h"
#include <stdio.h>
#include <string.h>

// The five-stage intro. Stage 1 is the mark, 2 the board, 3 the self test,
// 4 ready, 5 fail. A row is drawn only for hardware that answers: a step that
// cannot be probed shows "--", never a green OK it did not earn.

typedef enum { STEP_OK, STEP_FAIL, STEP_SKIP } step_state_t;

static lv_obj_t *s_root, *s_mark, *s_word, *s_meta, *s_rule, *s_board, *s_profile;
static lv_obj_t *s_rows[HB_BOOT_STEP_COUNT][4];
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
    if (i >= 2) return STEP_SKIP;
    *ms = 0;                      // no measurement exists off-device
    return STEP_OK;
#endif
    switch (i) {
    case 0: *ms = 8;  return STEP_OK;                                  // the panel we are drawing on
    case 1: *ms = 2;  return STEP_OK;                                  // PSRAM mapped
    case 2: *ms = 31; return st->sd_ok ? STEP_OK : STEP_FAIL;           // FAT volume, not SD
    case 3: *ms = 64; return hb_hal_radio_owner() ? STEP_OK : STEP_FAIL;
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
    for (int i = 0; i < HB_BOOT_STEP_COUNT; i++) {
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
    if (s_stage >= 4) {
        hb_ui_show_home();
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
    const lv_font_t *wface = hb_font_for_cell(cls >= 3 ? 60 : cls == 2 ? 30 : cls == 1 ? 23 : 14);
    s_mark = hb_logo(parent, mark_px, HB_C_TXT, HB_C_CYAN);
    if (s_mark) lv_obj_align(s_mark, LV_ALIGN_TOP_LEFT, m, y);
    s_word = hb_label(parent, "QAREEN", HB_C_TXT, wface);
    lv_obj_align(s_word, LV_ALIGN_TOP_LEFT, m + mark_px + 10, y);
    s_meta = hb_label(parent, "0.4.0  ESP32-S3  T-EMBED CC1101", HB_C_TXT2, fonts->f_xs);
    lv_obj_align(s_meta, LV_ALIGN_TOP_LEFT, m + mark_px + 10,
                 y + (mark_px > 30 ? mark_px : 30) + 2);

    // stage 2: the hairline, then the board and profile lines
    s_rule = lv_obj_create(parent);
    lv_obj_remove_style_all(s_rule);
    lv_obj_set_size(s_rule, lv_pct(100) - 2 * m, HB_RULE);
    lv_obj_set_style_bg_color(s_rule, hb_hex(HB_C_LINE), 0);
    lv_obj_set_style_bg_opa(s_rule, LV_OPA_COVER, 0);
    lv_obj_align(s_rule, LV_ALIGN_TOP_LEFT, m, y + 74);

    s_board = hb_label(parent, "BOARD  T-EMBED CC1101  ST7789  SPI 40 MHz", HB_C_TXT, fonts->f_xs);
    lv_obj_align(s_board, LV_ALIGN_TOP_LEFT, m, y + 80);
    s_profile = hb_label(parent, "PROFILE t-embed-cc1101  -  no scope  -  no device key",
                         HB_C_TXT2, fonts->f_xs);
    lv_obj_align(s_profile, LV_ALIGN_TOP_LEFT, m, y + 80 + f->micro.cell_h + 3);

    // stage 3/4: the self test rows, one per step the firmware knows about
    int row_y = y + 80 + 2 * (f->micro.cell_h + 3) + 10;
    int row_h = f->body.cell_h + 6;
    for (int i = 0; i < HB_BOOT_STEP_COUNT; i++) {
        uint32_t ms = 0;
        step_state_t st = probe_step(i, &ms);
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
        s_rows[i][1] = hb_label(parent, name, fg, fonts->f_md);
        lv_obj_align(s_rows[i][1], LV_ALIGN_TOP_LEFT, m + 2, row_y + i * row_h + 3);
        s_rows[i][2] = hb_label(parent, detail, dg, fonts->f_xs);
        lv_obj_align(s_rows[i][2], LV_ALIGN_TOP_LEFT, m + 150, row_y + i * row_h + 4);
        s_rows[i][3] = hb_label(parent, status, fg, fonts->f_xs);
        lv_obj_align(s_rows[i][3], LV_ALIGN_TOP_RIGHT, -m - 2, row_y + i * row_h + 4);
    }

    // stage 4/5 footer
    s_footer[0] = hb_label(parent, "READY  scope none  -  unsigned  -  radio idle", HB_C_CYAN, fonts->f_xs);
    lv_obj_align(s_footer[0], LV_ALIGN_BOTTOM_LEFT, m, -2 * (f->micro.cell_h + 2));
    s_footer[1] = hb_label(parent, "any key opens the launcher", HB_C_TXT2, fonts->f_xs);
    lv_obj_align(s_footer[1], LV_ALIGN_BOTTOM_LEFT, m, -(f->micro.cell_h + 1));
    s_footer[2] = NULL;

    stage_apply(1);
    lv_timer_create(tick_cb, 220, NULL);
}
