#include "hb_apps.h"
#include "hb_log.h"
#include "hb_sys.h"
#include "hb_hal.h"
#include "hb_scope.h"
#include "hb_perm.h"
#include "hb_app.h"
#include "hb_event.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

// HB shell. Every command declares the permission it needs and the dispatcher
// checks it, so the shell is not a way around the application permission model.
#define OUT_MAX 1600
static char s_buf[OUT_MAX];
static lv_obj_t *s_out;

static void out(const char *fmt, ...)
{
    size_t used = strlen(s_buf);
    if (used + 8 >= OUT_MAX) { s_buf[0] = 0; used = 0; }
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(s_buf + used, OUT_MAX - used - 1, fmt, ap);
    va_end(ap);
    if (s_out) lv_label_set_text(s_out, s_buf);
}

static void cmd_help(void)
{
    out("commands: help status apps hw radio scope logs\n");
}

static void cmd_status(void)
{
    const hb_sys_state_t *st = hb_sys_state();
    out("board   %s\nprofile %s\ndevice  %s\nuptime  %lus\nram     %d%% internal\n",
        st->board, st->profile, st->device_id, (unsigned long)st->uptime_s, st->ram_pct);
}

static void cmd_apps(void)
{
    for (size_t i = 0; i < hb_app_count(); i++) {
        const hb_app_t *a = hb_app_at(i);
        out("%-10s %-12s %s\n", a->id, hb_cat_name(a->cat),
            hb_app_state(a->id) == HB_APP_RUNNING ? "running" : "stopped");
    }
}

static void cmd_hw(void)
{
    hb_module_t m[8];
    size_t n = hb_hal_modules(m, 8);
    if (!n) { out("no modules detected\n"); return; }
    for (size_t i = 0; i < n; i++) out("%-8s %-20s %s\n", m[i].id, m[i].label, m[i].detail);
}

static void cmd_radio(void)
{
    static const char *M[3] = { "idle", "scan", "monitor" };
    out("mode  %s\nowner %s\n", M[hb_hal_radio_mode()],
        hb_hal_radio_owner()[0] ? hb_hal_radio_owner() : "-");
}

static void cmd_scope(void)
{
    const hb_scope_t *sc = hb_scope_current();
    if (!hb_scope_active()) { out("no active assessment\n"); return; }
    // The token id, not a yes: the id is what the evidence records carry, so it
    // is what an operator reading the terminal can match against a case file.
    out("%s  %s\nscope %s\ntoken %s\noperator %s\nexpiry %s\ndenied %lu\n", sc->id, sc->name,
        sc->cidr, sc->token_installed ? sc->token_id : "none",
        sc->token_installed ? sc->operator_name : "-", hb_scope_mode_str(),
        (unsigned long)hb_scope_denied());
}

static void cmd_logs(void)
{
    for (size_t i = 0; i < 6; i++) {
        hb_log_entry_t e;
        if (!hb_log_get(i, &e)) break;
        out("%s %s\n", e.tag, e.msg);
    }
}

typedef struct { const char *name; uint32_t perm; void (*fn)(void); } cmd_t;

static const cmd_t CMDS[] = {
    { "help",   0,                  cmd_help },
    { "status", 0,                  cmd_status },
    { "apps",   HB_PERM_STORAGE_R,  cmd_apps },
    { "hw",     HB_PERM_HW_GPIO,    cmd_hw },
    { "radio",  HB_PERM_NET_READ,   cmd_radio },
    { "scope",  HB_PERM_NET_READ,   cmd_scope },
    { "logs",   HB_PERM_STORAGE_R,  cmd_logs },
};
#define NCMDS (sizeof(CMDS) / sizeof(CMDS[0]))

static void run(const char *name)
{
    for (size_t i = 0; i < NCMDS; i++) {
        if (strcmp(CMDS[i].name, name) != 0) continue;
        if (CMDS[i].perm && !hb_perm_check(CMDS[i].perm)) {
            out("permission denied: %s needs 0x%x\n", name, (unsigned)CMDS[i].perm);
            hb_log_write(HB_LOG_WARN, "shell", "%s denied (perm 0x%x)", name, (unsigned)CMDS[i].perm);
            return;
        }
        hb_log_write(HB_LOG_INFO, "shell", "run %s", name);
        CMDS[i].fn();
        return;
    }
    out("unknown command: %s\n", name);
}

static void make_cb(lv_event_t *e)
{
    const char *name = (const char *)lv_event_get_user_data(e);
    run(name);
}

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region the page will get (D93), the app_ble shape: the
    // output takes what is left after the command bar and the body scrolls, so a
    // long session is readable instead of drawn over the panel's own edge. On a
    // board too short for three rows of commands the bar gives up two of them and
    // scrolls sideways, because the output is what the app is for.
    const int region = hb_app_region_h();
    const int rows = region >= 150 ? 3 : 1;
    const int bar_h = rows * (hb_fonts()->f_sm->line_height + 8) + 8;
    int out_h = region - bar_h - 20;
    if (out_h < 3 * hb_fonts()->f_xs->line_height)
        out_h = 3 * hb_fonts()->f_xs->line_height;
    lv_obj_t *p = hb_app_panel(parent, "HB SHELL", out_h);
    lv_obj_t *body = hb_app_body_h(p, out_h);
    s_out = lv_label_create(body);
    lv_label_set_text(s_out, "QAREEN shell\n> type a command below\n");
    hb_theme_label(s_out, HB_C_CYAN, hb_fonts()->f_xs);
    lv_obj_set_width(s_out, lv_pct(100));
    lv_label_set_long_mode(s_out, LV_LABEL_LONG_WRAP);
    s_buf[0] = 0;
    out("QAREEN shell\n> commands are permission checked\n");

    lv_obj_t *bar = hb_app_panel(parent, NULL, bar_h);
    lv_obj_set_flex_flow(bar, rows > 1 ? LV_FLEX_FLOW_ROW_WRAP : LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_column(bar, 6, 0);
    lv_obj_set_style_pad_row(bar, 6, 0);
    if (rows == 1) {
        lv_obj_set_scroll_dir(bar, LV_DIR_HOR);
        lv_obj_set_scrollbar_mode(bar, LV_SCROLLBAR_MODE_AUTO);
    }
    for (size_t i = 0; i < NCMDS; i++)
        hb_button(bar, CMDS[i].name, CMDS[i].perm ? HB_C_CYAN : HB_C_BLUE, make_cb, (void *)CMDS[i].name);
    return p;
}

static const hb_app_t APP = {
    .id = "terminal", .name = "Terminal", .summary = "HB shell with permission-checked commands",
    .cat = HB_CAT_SYSTEM, .perms = HB_PERM_SYS_ADMIN, .icon = "terminal", .view = view,
};

void hb_app_terminal_register(void) { hb_app_register(&APP); }
