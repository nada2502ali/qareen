#include "hb_apps.h"
#include "hb_log.h"
#include <stdio.h>

static lv_obj_t *s_body;

static void refresh(void)
{
    if (!s_body) return;
    lv_obj_clean(s_body);
    /* Q276: the status lines go first. They were appended after nine log rows, and on a 135 px panel the body
     * shows four: the two lines that say whether the card is being written and what it holds were the two nobody
     * could reach without scrolling. A status line below the fold is not a status line. */
    char b[64];
    /* a closed finding: "on" is the card's answer. The page used to read the setting and the space floor, so a log whose
     * file could not be opened said "persist: on" while every line went nowhere. */
    const char *state = hb_log_state_word();
    snprintf(b, sizeof(b), "persist: %s   dropped: %lu",
             state, (unsigned long)hb_log_dropped());
    hb_app_note(s_body, b, hb_log_open_failures() ? HB_C_WARN : HB_C_TXT2);
    if (hb_log_open_failures()) {
        snprintf(b, sizeof(b), "open failed: %lu time%s", (unsigned long)hb_log_open_failures(),
                 hb_log_open_failures() == 1 ? "" : "s");
        hb_app_note(s_body, b, HB_C_WARN);
    }
    char c[64];
    snprintf(c, sizeof(c), "volume: %lu B, %lu lines",
             (unsigned long)hb_log_file_bytes(), (unsigned long)hb_log_file_lines());
    hb_app_note(s_body, c, HB_C_TXT2);
    for (size_t i = 0; i < 9; i++) {
        hb_log_entry_t e;
        if (!hb_log_get(i, &e)) break;
        char right[80];
        snprintf(right, sizeof(right), "%.10s %.60s", e.tag, e.msg);
        uint32_t col = e.lvl == HB_LOG_ERROR ? HB_C_DANGER : e.lvl == HB_LOG_WARN ? HB_C_WARN : HB_C_TXT2;
        /* A log line is a paragraph: a tag and a message of up to 60 characters in a row's label slot was a
         * wrong widget rather than a wrong label, and no shortening can make a paragraph a row. */
        hb_app_note(s_body, right, col);
    }
}

static void toggle_cb(lv_event_t *e)
{
    (void)e;
    hb_log_set_persist(!hb_log_persist_enabled());
    refresh();
}

static void clear_cb(lv_event_t *e) { (void)e; hb_log_clear(); refresh(); }

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region (D93), the app_ble shape: the body takes what the
    // bar leaves and scrolls inside it.
    // The bar is built first so its height is measured, not assumed.
    /* Q537: two f_sm buttons were 38 px wider than the bar on a 170 px panel, and the wrap hid it. The micro
     * variant is the same shape one row tall, which is what the terminal and the mission bar already use where
     * the words have to fit a narrow panel. */
    lv_obj_t *bar = hb_app_bar(parent);
    hb_button_sm(bar, "PERSIST", HB_C_BLUE, toggle_cb, NULL);
    hb_button_sm(bar, "CLEAR", HB_C_TXT2, clear_cb, NULL);
    lv_obj_update_layout(bar);
    /* Q537: the bar's own rule, asked of every page that builds one. It ran on this page only while it was
     * called from one file, so a bar that did not fit shipped on every other page and no gate could see it. */
    hb_app_bar_check(bar);
    const int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    lv_obj_t *p = hb_app_panel(parent, "SYSTEM LOG", body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 1, 0);
    s_body = body;
    lv_obj_move_to_index(p, 0);
    refresh();
    hb_app_body_fit(body);
    return body;
}

static const hb_app_t APP = {
    .id = "logs", .name = "Logs", .summary = "Bounded system log with persistence",
    .cat = HB_CAT_HARDENING, .perms = HB_PERM_STORAGE_R, .icon = "logs", .view = view,
};

void hb_app_logs_register(void) { hb_app_register(&APP); }
