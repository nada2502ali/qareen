#include "hb_ui.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_app.h"
#include "hb_log.h"
#include "hb_sys.h"
#include "hb_screens.h"
#include "hb_display.h"
#include "hb_lock.h"
#include "hb_claims.h"
#include "hb_config.h"
#include <string.h>
#include <stdio.h>

static lv_obj_t *s_root, *s_bar, *s_content, *s_home, *s_app, *s_settings, *s_dock, *s_lock;
static lv_group_t *s_group;
static lv_obj_t *s_app_title, *s_app_chip, *s_app_axes, *s_app_workspace, *s_app_actions, *s_app_activity;
static char s_cur_app[HB_ID_LEN];
static lv_timer_t *s_tick;

static void opa_anim_cb(void *var, int32_t v)
{
    lv_obj_set_style_opa((lv_obj_t *)var, (lv_opa_t)v, 0);
}

static void x_anim_cb(void *var, int32_t v)
{
    lv_obj_set_style_translate_x((lv_obj_t *)var, v, 0);
}

static void page_show(lv_obj_t *page)
{
    const int motion = (int)hb_config_get_i32("motion", 1);
    const uint32_t dur = motion ? 170 : 0;
    lv_obj_t *pages[3] = { s_home, s_app, s_settings };
    for (int i = 0; i < 3; i++) {
        if (!pages[i]) continue;
        if (pages[i] == page) {
            lv_obj_clear_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
            lv_obj_set_style_opa(pages[i], LV_OPA_TRANSP, 0);
            lv_obj_set_style_translate_x(pages[i], 18, 0);
            lv_anim_t a;
            lv_anim_init(&a);
            lv_anim_set_var(&a, pages[i]);
            lv_anim_set_time(&a, dur);
            lv_anim_set_exec_cb(&a, opa_anim_cb);
            lv_anim_set_values(&a, LV_OPA_TRANSP, LV_OPA_COVER);
            lv_anim_start(&a);
            lv_anim_t b;
            lv_anim_init(&b);
            lv_anim_set_var(&b, pages[i]);
            lv_anim_set_time(&b, dur);
            lv_anim_set_exec_cb(&b, x_anim_cb);
            lv_anim_set_values(&b, 18, 0);
            lv_anim_start(&b);
        } else {
            lv_obj_add_flag(pages[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
    // The launcher now draws its own header, pillar rail and footer through the
    // toolkit, so the shared status band, the content container and the dock are
    // hidden while it is up. App and settings pages keep the old chrome until
    // they are rebuilt the same way.
    bool home = (page == s_home);
    if (s_bar) {
        if (home) lv_obj_add_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_content) {
        if (home) lv_obj_add_flag(s_content, LV_OBJ_FLAG_HIDDEN);
        else lv_obj_clear_flag(s_content, LV_OBJ_FLAG_HIDDEN);
    }
    if (s_dock) lv_obj_add_flag(s_dock, LV_OBJ_FLAG_HIDDEN);
}

void hb_ui_show_home(void)
{
    hb_app_set_foreground(NULL);
    page_show(s_home);
    if (s_dock) hb_dock_set_active(s_dock, 0);
}

void hb_ui_show_settings(void)
{
    page_show(s_settings);
}

void hb_ui_back(void)
{
    if (s_cur_app[0]) {
        hb_app_stop(s_cur_app);
        s_cur_app[0] = 0;
    }
    hb_ui_show_home();
}

/* Panels inside an app workspace are written with heights chosen per screen.
   When the sum exceeds the workspace the panel would spill over the activity
   strip, so clamp the children to the space that actually exists. */
static void fit_workspace(lv_obj_t *w)
{
    if (!w) return;
    lv_obj_update_layout(w);
    int32_t avail = lv_obj_get_content_height(w);
    uint32_t n = lv_obj_get_child_count(w);
    if (n == 0 || avail <= 0) return;
    int32_t gap = (int32_t)lv_obj_get_style_pad_row(w, 0);
    int32_t total = gap * (int32_t)(n - 1);
    for (uint32_t i = 0; i < n; i++) total += lv_obj_get_height(lv_obj_get_child(w, i));
    if (total <= avail || total <= 0) return;

    int32_t budget = avail - gap * (int32_t)(n - 1);
    int32_t used = 0;
    for (uint32_t i = 0; i < n; i++) {
        lv_obj_t *c = lv_obj_get_child(w, i);
        int32_t h = lv_obj_get_height(c);
        int32_t nh = (int32_t)((int64_t)h * budget / total);
        if (nh < 36) nh = 36;
        if (used + nh > budget) nh = budget - used;
        if (nh < 1) nh = 1;
        lv_obj_set_height(c, nh);
        used += nh;
    }
    lv_obj_update_layout(w);
}

void hb_ui_open_app(const char *id)
{
    const hb_app_t *app = hb_app_find(id);
    if (!app) { HB_LOGW("ui", "unknown app %s", id ? id : "?"); return; }

    hb_result_t r = hb_app_launch(id);
    if (r != HB_OK) {
        lv_label_set_text_fmt(s_app_title, "%s", app->name);
        hb_chip_set_text(s_app_chip, r == HB_ERR_SCOPE ? "SCOPE REQUIRED"
                                : r == HB_ERR_PERM ? "PERMISSION REQUIRED" : "UNAVAILABLE");
        lv_obj_set_style_bg_color(s_app_chip, hb_hex(HB_C_WARN), 0);
        lv_obj_clear_flag(s_app_chip, LV_OBJ_FLAG_HIDDEN);
        lv_obj_clean(s_app_workspace);
        lv_obj_clean(s_app_activity);
        lv_obj_t *msg = hb_label(s_app_workspace, r == HB_ERR_SCOPE
                                 ? "This application only runs inside a confirmed assessment scope."
                                 : r == HB_ERR_PERM
                                 ? "Grant the permissions it declares, then start it again."
                                 : "It cannot start on this board.", HB_C_TXT2, hb_fonts()->f_sm);
        lv_obj_set_width(msg, lv_pct(90));
        lv_label_set_long_mode(msg, LV_LABEL_LONG_WRAP);
        fit_workspace(s_app_workspace);
        page_show(s_app);
        return;
    }

    snprintf(s_cur_app, sizeof(s_cur_app), "%s", id);
    hb_app_set_foreground(id);
    lv_label_set_text(s_app_title, app->name);
    // The chip carries the capability state, not the category. A reader takes a
    // badge for a verdict, and "LAB" beside a screen the register calls PROVEN is
    // two vocabularies in one place. An app with no claim says so rather than
    // showing a category that can be misread as a status.
    {
        const char *cid = hb_claim_for_app(app->id);
        const hb_claim_t *cl = cid ? hb_claim_by_id(cid) : NULL;
        const hb_cap_state_t st = hb_claim_state(cl);
        lv_obj_clear_flag(s_app_chip, LV_OBJ_FLAG_HIDDEN);
        if (cl) {
            // One derived word on the chip. It cannot read PROVEN unless the
            // register holds hardware evidence that was read back.
            // A narrow panel cannot hold "UNPROVEN" beside a name and a back
            // arrow: at 170 px the chip ran off the right edge. Same vocabulary,
            // the register's short form, chosen by width rather than by hope.
            hb_chip_set_text(s_app_chip, lv_display_get_horizontal_resolution(NULL) < 260
                                             ? hb_cap_state_short(st) : hb_cap_state_name(st));
            lv_obj_set_style_bg_color(s_app_chip, hb_hex(st == HB_CAP_PROVEN ? HB_C_OK
                                                        : st == HB_CAP_REFUSED ? HB_C_DANGER
                                                        : HB_C_WARN), 0);
        } else {
            hb_chip_set_text(s_app_chip, "NO CLAIM");
            lv_obj_set_style_bg_color(s_app_chip, hb_hex(HB_C_TXT2), 0);
        }
        if (s_app_axes) {
            char ax[128];
            if (!cl) snprintf(ax, sizeof ax, "NO CAPABILITY CLAIM");
            else if (cl->test_id && cl->hardware)
                snprintf(ax, sizeof ax, "EVIDENCE %s (%s)  CONFIRM %s  %s",
                         hb_evidence_name(cl->evidence), cl->test_id,
                         hb_confirm_name(cl->confirm), hb_decision_name(cl->decision));
            else if (lv_display_get_horizontal_resolution(NULL) < 260)
                // The long form is cut to "EVIDENCE NONE ..." at 170 px, which
                // drops the two axes that matter. Abbreviate rather than truncate.
                snprintf(ax, sizeof ax, "EV %s CF %s %s",
                         hb_evidence_name(cl->evidence), hb_confirm_name(cl->confirm),
                         hb_decision_name(cl->decision));
            else
                snprintf(ax, sizeof ax, "EVIDENCE %s  CONFIRM %s  %s",
                         hb_evidence_name(cl->evidence), hb_confirm_name(cl->confirm),
                         hb_decision_name(cl->decision));
            lv_label_set_text(s_app_axes, ax);
        }
    }
    lv_obj_clean(s_app_workspace);
    lv_obj_clean(s_app_activity);
    if (app->view) app->view(s_app_workspace);
    fit_workspace(s_app_workspace);
    hb_ui_activity_refresh();
    page_show(s_app);
}

void hb_ui_activity_refresh(void)
{
    if (!s_app_activity) return;
    lv_obj_clean(s_app_activity);
    hb_label(s_app_activity, "ACTIVITY", HB_C_TXT2, hb_fonts()->f_xs);
    for (size_t i = 0; i < 4; i++) {
        hb_log_entry_t e;
        if (!hb_log_get(i, &e)) break;
        char line[128];
        snprintf(line, sizeof(line), "%.10s  %.60s", e.tag, e.msg);
        lv_obj_t *l = hb_label(s_app_activity, line,
                               e.lvl == HB_LOG_ERROR ? HB_C_DANGER
                               : e.lvl == HB_LOG_WARN ? HB_C_WARN : HB_C_TXT2,
                               hb_fonts()->f_xs);
        lv_obj_set_width(l, lv_pct(100));
        lv_label_set_long_mode(l, LV_LABEL_LONG_DOT);
    }
}

static void tick_cb(lv_timer_t *t)
{
    (void)t;
    hb_sys_tick();
    hb_status_bar_refresh(s_bar);
    hb_app_tick(200);
    if (s_cur_app[0]) hb_ui_activity_refresh();
}

void hb_ui_init(void)
{
    hb_theme_init();
    s_root = lv_screen_active();
    lv_obj_clean(s_root);
    lv_obj_set_style_bg_color(s_root, hb_hex(HB_C_BG), 0);
    lv_obj_set_style_bg_opa(s_root, LV_OPA_COVER, 0);
    lv_obj_clear_flag(s_root, LV_OBJ_FLAG_SCROLLABLE);

    s_bar = hb_status_bar(s_root);
    lv_obj_align(s_bar, LV_ALIGN_TOP_MID, 0, 0);

    s_content = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_content);
    lv_obj_set_size(s_content, lv_pct(100), lv_pct(100) - 34 - 74);
    lv_obj_align(s_content, LV_ALIGN_TOP_MID, 0, 34);
    lv_obj_clear_flag(s_content, LV_OBJ_FLAG_SCROLLABLE);

    // The launcher owns the whole panel: it is a child of the screen, not of the
    // content container, because its header and footer are the bands the other
    // pages get from the shared chrome.
    // One focus group for the whole UI. Created before the launcher so its tiles
    // can join as they are built; the input device is attached at the end.
    s_group = lv_group_create();
    lv_group_set_wrap(s_group, true);

    s_home = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_home);
    lv_obj_set_size(s_home, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(s_home, 0, 0);
    hb_screen_home_build(s_home);

    s_app = lv_obj_create(s_content);
    lv_obj_remove_style_all(s_app);
    lv_obj_set_size(s_app, lv_pct(100), lv_pct(100));
    lv_obj_add_flag(s_app, LV_OBJ_FLAG_HIDDEN);
    lv_obj_set_flex_flow(s_app, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(s_app, 0, 0);
    lv_obj_set_style_pad_row(s_app, 0, 0);
    lv_obj_clear_flag(s_app, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *hdr = hb_ui_header(s_app, "APPLICATION", "SYSTEM", HB_C_TXT2);
    {
        lv_obj_t *row = lv_obj_get_child(hdr, 0);
        s_app_title = lv_obj_get_child(row, 1);
        s_app_chip = lv_obj_get_child(row, 2);
        s_app_axes = lv_obj_get_child(hdr, 1);
    }
    s_app_workspace = hb_ui_workspace(s_app);
    s_app_actions = hb_ui_action_bar(s_app);
    s_app_activity = hb_ui_activity(s_app);

    s_settings = lv_obj_create(s_content);
    lv_obj_remove_style_all(s_settings);
    lv_obj_set_size(s_settings, lv_pct(100), lv_pct(100));
    lv_obj_add_flag(s_settings, LV_OBJ_FLAG_HIDDEN);
    hb_screen_settings_build(s_settings);

    s_dock = hb_dock(s_root, 0);
    lv_obj_align(s_dock, LV_ALIGN_BOTTOM_MID, 0, 0);

    if (hb_lock_is_set()) hb_ui_show_lock(false);
    else page_show(s_home);
    hb_display_attach_group(s_group);
    // Start the cursor on the first tile that can open, so a board with an
    // encoder has something focused the moment the launcher appears.
    lv_obj_t *first = hb_screen_home_first();
    if (first) lv_group_focus_obj(first);
    s_tick = lv_timer_create(tick_cb, 500, NULL);
    (void)s_tick;
    hb_status_bar_refresh(s_bar);
}

void hb_ui_boot(void)
{
    lv_obj_t *boot = lv_obj_create(s_root);
    lv_obj_remove_style_all(boot);
    lv_obj_set_size(boot, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(boot, 0, 0);
    hb_screen_boot_build(boot);
}

void hb_ui_tick(void) { tick_cb(NULL); }

void hb_ui_refresh_settings(void)
{
    if (!s_settings) return;
    lv_obj_clean(s_settings);
    hb_screen_settings_build(s_settings);
}

void hb_ui_show_lock(bool set_mode)
{
    if (s_lock) { lv_obj_delete(s_lock); s_lock = NULL; }
    s_lock = lv_obj_create(s_root);
    lv_obj_remove_style_all(s_lock);
    lv_obj_set_size(s_lock, lv_pct(100), lv_pct(100));
    lv_obj_set_pos(s_lock, 0, 0);
    if (s_home) lv_obj_add_flag(s_home, LV_OBJ_FLAG_HIDDEN);
    if (s_dock) lv_obj_add_flag(s_dock, LV_OBJ_FLAG_HIDDEN);
    if (s_bar) lv_obj_add_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
    hb_screen_lock_build(s_lock, set_mode);
}

void hb_ui_unlock_done(void)
{
    if (s_lock) { lv_obj_delete(s_lock); s_lock = NULL; }
    if (s_bar) lv_obj_clear_flag(s_bar, LV_OBJ_FLAG_HIDDEN);
    page_show(s_home);
}

lv_obj_t *hb_ui_content(void) { return s_content; }
lv_group_t *hb_ui_group(void) { return s_group; }
const char *hb_ui_current_app(void) { return s_cur_app; }

// ------------------------------------------------------- shared app chrome
static void back_cb(lv_event_t *e) { (void)e; hb_ui_back(); }

lv_obj_t *hb_ui_header(lv_obj_t *parent, const char *title, const char *chip, uint32_t chip_color)
{
    // Two lines: the application and its one-word verdict on top, the claim's
    // two axes and decision underneath. A badge alone cannot say whether
    // "UNPROVEN" means the code is here and has never been run or that the
    // capability was never built, and that difference is the whole register.
    lv_obj_t *h = lv_obj_create(parent);
    lv_obj_remove_style_all(h);
    lv_obj_set_size(h, lv_pct(100), 60);
    lv_obj_set_flex_flow(h, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(h, 2, 0);
    lv_obj_clear_flag(h, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *row = lv_obj_create(h);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), 34);
    lv_obj_set_style_pad_hor(row, 14, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(row, 10, 0);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);

    lv_obj_t *back = hb_icon(row, HB_ICON_BACK, 24, HB_C_TXT2);
    lv_obj_add_flag(back, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(back, back_cb, LV_EVENT_CLICKED, NULL);

    lv_obj_t *t = hb_label(row, title, HB_C_TXT, hb_fonts()->f_lg);
    (void)t;
    lv_obj_t *c = hb_chip(row, chip, chip_color);
    lv_obj_add_flag(c, LV_OBJ_FLAG_HIDDEN);

    lv_obj_t *ax = hb_label(h, "", HB_C_TXT2, hb_fonts()->f_xs);
    lv_obj_set_width(ax, lv_pct(100));
    // 4 px of inset, not 14: the axes line is the one row on a 170 px panel that
    // has to carry three facts, and every pixel of margin costs a character.
    lv_obj_set_style_pad_hor(ax, 4, 0);
    lv_label_set_long_mode(ax, LV_LABEL_LONG_DOT);
    return h;
}

lv_obj_t *hb_ui_workspace(lv_obj_t *parent)
{
    lv_obj_t *w = lv_obj_create(parent);
    lv_obj_remove_style_all(w);
    lv_obj_set_width(w, lv_pct(100));
    lv_obj_set_flex_grow(w, 1);
    lv_obj_set_style_pad_all(w, 14, 0);
    lv_obj_set_style_pad_row(w, 10, 0);
    lv_obj_set_flex_flow(w, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_scroll_dir(w, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(w, LV_SCROLLBAR_MODE_ACTIVE);
    // A flex item does not shrink below its content unless it is allowed to.
    // Without this the workspace grew past the page on every app that has more
    // panels than the panel is tall, and pushed the action bar and the activity
    // strip off the bottom of the screen instead of scrolling inside its box.
    lv_obj_set_style_min_height(w, 0, 0);
    lv_obj_set_style_max_height(w, lv_pct(100), 0);
    return w;
}

lv_obj_t *hb_ui_action_bar(lv_obj_t *parent)
{
    lv_obj_t *a = lv_obj_create(parent);
    lv_obj_remove_style_all(a);
    lv_obj_set_size(a, lv_pct(100), 40);
    lv_obj_set_style_pad_hor(a, 14, 0);
    lv_obj_set_flex_flow(a, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(a, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(a, 8, 0);
    lv_obj_clear_flag(a, LV_OBJ_FLAG_SCROLLABLE);
    return a;
}

lv_obj_t *hb_ui_activity(lv_obj_t *parent)
{
    lv_obj_t *act = lv_obj_create(parent);
    lv_obj_remove_style_all(act);
    lv_obj_set_size(act, lv_pct(100), 66);
    lv_obj_set_style_bg_color(act, hb_hex(HB_C_BG2), 0);
    lv_obj_set_style_bg_opa(act, LV_OPA_COVER, 0);
    lv_obj_set_style_border_width(act, 1, 0);
    lv_obj_set_style_border_color(act, hb_hex(HB_C_LINE), 0);
    lv_obj_set_style_border_side(act, LV_BORDER_SIDE_TOP, 0);
    lv_obj_set_style_pad_all(act, 8, 0);
    lv_obj_set_style_pad_row(act, 2, 0);
    lv_obj_set_flex_flow(act, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(act, LV_OBJ_FLAG_SCROLLABLE);
    return act;
}
