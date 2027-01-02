#include "hb_apps.h"
#include "hb_log.h"
#include "hb_screens.h"
#include "hb_ui.h"
#include <stdio.h>
#include <string.h>

static lv_obj_t *s_page;
static lv_obj_t *s_parent;
static void toggle_cb(lv_event_t *e);
static void clear_cb(lv_event_t *e);

static void page_fill(void)
{
    const int16_t W = (int16_t)lv_display_get_horizontal_resolution(NULL);
    const int16_t H = (int16_t)(lv_display_get_vertical_resolution(NULL) - HB_STRIP_H);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    char b[64];

    /* A5: the head is the card's answer, not the switch's position. It read hb_log_persist_enabled(), so a device
     * whose card was full, whose file would not open, or whose volume could not be measured said PERSIST ON over a log
     * that was writing nothing - Q275 still on the glass after the module learned the difference. When the log is
     * writing, the head names the setting; when it is not, the head is the reason, because that is the thing a person
     * needs from the top of this page. The PERSIST row below keeps the setting, which is what the press changes. */
    char badge[20];
    {
        const char *st = hb_log_state_word();
        const bool setting = strcmp(st, "on") == 0 || strcmp(st, "off") == 0;
        size_t k = 0;
        if (setting) { memcpy(badge, "PERSIST ", 8); k = 8; }
        for (size_t i = 0; st[i] && k + 1 < sizeof badge; i++, k++) {
            const char ch = st[i];
            badge[k] = (ch >= 'a' && ch <= 'z') ? (char)(ch - 32) : ch;
        }
        badge[k] = 0;
    }

    hb_sheet_page_t pg;
    hb_sheet_page_begin(&pg, s_parent, "QAREEN > SYSTEM > LOG", "SYSTEM LOG", badge);
    s_page = pg.page;
    lv_obj_t *body = pg.body;

    /* Every number the page shows gets a row, and the two status lines go first: they were once appended after nine log
     * rows on a panel that shows four, so the two lines that say whether the card is being written were the two nobody
     * could reach. */
    /* The persist state is the head's chip and the action row's value, so it does not get a status row of its own: on a
     * panel that shows four rows, a third statement of one fact spends a slot the page needs. What the head cannot say
     * is why it is not persisting - the state word is the card's answer - so the open-failure row stays. */
    snprintf(b, sizeof(b), "%lu", (unsigned long)hb_log_dropped());
    hb_sheet_row_static(body, "DROPPED", "Lines the ring had no room for", b,
                 hb_log_dropped() ? HB_C_WARN : HB_C_TXT2, false);
    snprintf(b, sizeof(b), "%lu B, %lu lines", (unsigned long)hb_log_file_bytes(),
             (unsigned long)hb_log_file_lines());
    hb_sheet_row_static(body, "VOLUME", "What the file holds", b, HB_C_TXT2, false);
    if (hb_log_open_failures()) {
        snprintf(b, sizeof(b), "%lu time%s", (unsigned long)hb_log_open_failures(),
                 hb_log_open_failures() == 1 ? "" : "s");
        hb_sheet_row_static(body, "OPEN FAILED", "The file could not be opened", b, HB_C_WARN, false);
    }

    /* The two actions are rows, the sheet's shape for a press. */
    {
        lv_obj_t *t = hb_sheet_row(body, "PERSIST", "Turn the write path on or off",
                                   hb_log_persist_enabled() ? "ON - PRESS TO STOP" : "OFF - PRESS TO START",
                                   HB_C_BLUE, true);
        if (t) { lv_obj_add_flag(t, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(t, toggle_cb, LV_EVENT_CLICKED, NULL); }
    }
    {
        lv_obj_t *c = hb_sheet_row(body, "CLEAR", "Empty the ring", "PRESS", HB_C_TXT2, true);
        if (c) { lv_obj_add_flag(c, LV_OBJ_FLAG_CLICKABLE); lv_obj_add_event_cb(c, clear_cb, LV_EVENT_CLICKED, NULL); }
    }

    /* The entries themselves are paragraphs, not rows - a tag and a message of up to sixty characters is a paragraph,
     * and no shortening makes a paragraph a row. */
    for (size_t i = 0; i < 9; i++) {
        hb_log_entry_t e;
        if (!hb_log_get(i, &e)) break;
        char right[80];
        snprintf(right, sizeof(right), "%.10s %.60s", e.tag, e.msg);
        const uint32_t col = e.lvl == HB_LOG_ERROR ? HB_C_DANGER : e.lvl == HB_LOG_WARN ? HB_C_WARN : HB_C_TXT2;
        lv_obj_t *w = hb_label(body, right, col, hb_font_for_cell(5));
        lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(w, lv_pct(100));
        lv_obj_set_style_pad_left(w, 2, 0);
    }

    {
        const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
        const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
        hb_sheet_footer_back(pg.page, W, foot_y, acts, cols, 2, df);
    }
}

static void toggle_cb(lv_event_t *e)
{
    (void)e;
    hb_log_set_persist(!hb_log_persist_enabled());
    page_fill();
}

static void clear_cb(lv_event_t *e) { (void)e; hb_log_clear(); page_fill(); }

static lv_obj_t *view(lv_obj_t *parent)
{
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    s_parent = parent;
    page_fill();
    return s_page;
}

static const hb_app_t APP = {
    .id = "logs", .name = "Logs", .summary = "Bounded system log with persistence",
    .cat = HB_CAT_SYSTEM, .perms = HB_PERM_STORAGE_R, .icon = "logs", .view = view,
};

hb_result_t hb_app_logs_register(void) { return hb_app_register(&APP); }
