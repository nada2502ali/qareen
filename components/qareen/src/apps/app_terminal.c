#include "hb_apps.h"
#include "hb_log.h"
#include "hb_sys.h"
#include "hb_hal.h"
#include "hb_scope.h"
#include "hb_perm.h"
#include "hb_caps.h"
#include "hb_app.h"
#include "hb_input_indev.h"
#include "hb_event.h"
#include "hb_evidence.h"
#include "hb_ui.h"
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
        /* Q303 closed: this list walked the registry and nothing else, so `apps` named an app the runtime could not
         * back - files on a board with no storage - while the launcher had already dropped it. Two surfaces, one
         * question, and the operator met "Storage is not mounted." one surface too late. The launcher's predicate is
         * the one that answers it, so this surface asks the same function and marks what the board cannot back
         * instead of listing it as if it could. Marked rather than hidden: an operator who typed `apps` is asking
         * what the device carries, and an app that is present and unavailable is a different answer from an app
         * that is not there. */
        /* Q303 closed: the mark goes in the word this column already prints, not after it. An entry that reads
         * "stopped" in the same column as the runnable ones reads as runnable to anyone scanning, and "unavailable"
         * sounds like a state that will pass - this board cannot back it, and that does not change on this device. */
        out("%-10s %-12s %s\n", a->id, hb_cat_name(a->cat),
            !hb_caps_app_available(a->id) ? "board cannot back it"
            : hb_app_state(a->id) == HB_APP_RUNNING ? "running" : "stopped");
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
    out("mode  %s\nowner %s\n", hb_radio_mode_name((hb_radio_mode_t)hb_hal_radio_mode()),
        hb_hal_radio_owner()[0] ? hb_hal_radio_owner() : "-");
}

static void cmd_scope(void)
{
    const hb_scope_t *sc = hb_scope_current();
    if (!hb_scope_active()) { out("no active assessment\n"); return; }
    // The token id, not a yes: the id is what the evidence records carry, so it
    // is what an operator reading the terminal can match against a case file.
    /* Q213 closed: this printed the mode string under the label "expiry", so the answer to "when does my
     * authority end" was "session cap" - a sentence with no time in it. The bound and the expiry are
     * two different facts and both are printed now. */
    char bound[224];
    hb_scope_bound_line(bound, sizeof bound);
    out("%s  %s\nscope %s\ntoken %s\noperator %s\n%sdenied %lu\n", sc->id, sc->name,
        sc->cidr, sc->token_installed ? sc->token_id : "none",
        sc->token_installed ? sc->operator_name : "-", bound,
        (unsigned long)hb_scope_denied());
}

static void cmd_logs(void)
{
    size_t shown = 0;
    for (size_t i = 0; i < 6; i++) {
        hb_log_entry_t e;
        if (!hb_log_get(i, &e)) break;
        out("%s %s\n", e.tag, e.msg);
        shown++;
    }
    /* Q303 closed: six lines of a ring that holds up to 160, and the terminal said nothing about the rest. */
    char more[40];
    const char *m = hb_app_list_more_str(more, sizeof more, "logs", (int)shown, (int)hb_log_count());
    if (m[0]) out("%s\n", m);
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

/* A command that ran and a command that was refused are both records in the evidence chain, not lines in a
 * log ring that the next boot overwrites. The dispatcher writes the record, never the command: a command that
 * could write its own audit row is the first thing a hostile or buggy one would use to forge the record that
 * is meant to catch it, so check_terminal_cmds.py refuses any cmd_* that names the chain.
 *
 * The bytes carry the boot id and the uptime, because hb_evidence_write() treats identical bytes as the same
 * record and returns HB_ERR_ALREADY_RECORDED - a run counter alone would make the first "status" of every boot
 * the same record as the first "status" of the boot before, and the chain would hold one row where there were
 * two runs. */
static uint32_t s_rec_seq;

static void record(const char *name, bool ran, const char *why)
{
    const hb_sys_state_t *st = hb_sys_state();
    char rec[224];
    const int n = snprintf(rec, sizeof rec, "terminal %s %s%s%s (boot %08lx, uptime %lus, n %lu)\n",
                           ran ? "run" : "refused", name, why ? ": " : "", why ? why : "",
                           (unsigned long)hb_boot_id(), (unsigned long)(st ? st->uptime_s : 0),
                           (unsigned long)++s_rec_seq);
    if (n <= 0 || (size_t)n >= sizeof rec) {
        hb_log_write(HB_LOG_WARN, "shell", "%s %s: the record does not fit, not written", ran ? "run" : "refused", name);
        return;
    }
    const hb_result_t r = hb_evidence_write("terminal", rec, (size_t)n, "terminal", NULL, 0);
    /* The log line stays beside the chain record: the chain is the record of what happened, the log is what
     * the page can show without a card, and a write that was refused has to be visible where a person looks. */
    if (r != HB_OK && r != HB_ERR_ALREADY_RECORDED)
        hb_log_write(HB_LOG_WARN, "shell", "%s %s not in the chain (%d)", ran ? "run" : "refused", name, (int)r);
}

static void run(const char *name)
{
    for (size_t i = 0; i < NCMDS; i++) {
        if (strcmp(CMDS[i].name, name) != 0) continue;
        if (CMDS[i].perm && !hb_perm_check(CMDS[i].perm)) {
            out("permission denied: %s needs 0x%x\n", name, (unsigned)CMDS[i].perm);
            hb_log_write(HB_LOG_WARN, "shell", "%s denied (perm 0x%x)", name, (unsigned)CMDS[i].perm);
            record(name, false, "permission denied");
            return;
        }
        hb_log_write(HB_LOG_INFO, "shell", "run %s", name);
        record(name, true, NULL);
        CMDS[i].fn();
        return;
    }
    out("unknown command: %s\n", name);
    record(name, false, "unknown command");
}

/* Q537: the one chip the terminal's bar carries. It goes through the same dispatcher as a typed command, so it is
 * the help command - permission checked and logged like any other - rather than a second path to the same text. */
static void help_cb(lv_event_t *e) { (void)e; run("help"); }

/* Q460 closed: the page said "type a command below" and there was nothing to type in. Every command was a chip on the
 * bar, the reader had no field to hand a character to, and a keyboard board could not put one anywhere: a terminal
 * with no input line is a list of buttons wearing a shell's copy. The line is one row, in the micro face, focused
 * when the page opens, and Enter runs what it holds through the same dispatcher the chips use - so a typed command
 * is the same command, with the same permission check, as a pressed one. */
static lv_obj_t *s_in;

/* The harness drives the field a person types into, so the record the dispatcher writes is measured from the
 * page's own act rather than from a string in the source. */
lv_obj_t *hb_app_terminal_input(void) { return s_in; }

/* What the field holds, run through the same dispatcher the chips use. Empty text runs nothing. */
static bool run_field(lv_obj_t *ta)
{
    const char *txt = lv_textarea_get_text(ta);
    if (!txt || !txt[0]) return false;
    char name[32];
    snprintf(name, sizeof name, "%s", txt);
    /* A trailing space and its arguments are the command's business; the dispatcher matches the name. */
    for (char *c = name; *c; c++) if (*c == ' ') { *c = 0; break; }
    run(name);
    return true;
}

/* Q706: a press on the terminal did nothing, on every board, and the terminal is the page a person pokes at first.
 * The ring rests on the input line - it has to, because that is where a character goes - and the field is editable,
 * so LVGL's encoder path sends it PRESSED (lv_indev.c's LV_KEY_ENTER branch takes the editable case and presses) and a
 * textarea with no keyboard behind it answers a press with nothing. On a keypad board the key reaches the field and
 * the field sends READY on ENTER, but READY over an empty field cleared it and ran nothing: the same silence, reached
 * by the other path. Both now end in the rule Q704 gave the app body: a press that has nothing to run hands the ring
 * to the page's first action, and a press over a typed command runs it. */
static void press_field(lv_obj_t *ta)
{
    if (run_field(ta)) { lv_textarea_set_text(ta, ""); return; }
    /* An empty field runs the page's first action, which is the one chip on the bar: COMMANDS, whose own handler runs
     * the help command through the same permission-checked dispatcher. Done as the action's effect rather than by
     * handing the ring over, and that is a decision taken on evidence: the handoff was tried first and measured on the
     * four boards, and it put the ring on the chip while the toolkit's own release then clicked it in the same press on
     * a rotary board (one press, two effects), and on a keypad board the second press walked the ring past the chip and
     * out of the app - a frame read "app terminal: page 'wifi'" after two presses. Running the action keeps the ring on
     * the field, where a character goes, and still means a press is never silent. */
    run("help");
}

static void in_press_cb(lv_event_t *e) { press_field(lv_event_get_target(e)); }
static void in_ready_cb(lv_event_t *e) { press_field(lv_event_get_target(e)); }

static lv_obj_t *view(lv_obj_t *parent)
{
    // Heights from the region the page will get (D93), the same shape as the app views. The bar is built first and
    // measured, not assumed, and the output takes what the bar leaves and scrolls, because the output is the app.
    /* Q537: seven chips did not fit the bar on any panel this product claims - 113 px too wide on a 170 px panel and
     * 17 px on the 240 px one - and the bar's own rule never ran on this page, so the shipped page broke it on four
     * boards. The chips are a convenience and the input line is the app (Q460 closed), so the bar keeps the one chip that
     * names the rest: the help command lists all seven, and each command is typed in the field. */
    lv_obj_t *bar = hb_app_bar(parent);
    hb_button_sm(bar, "COMMANDS", HB_C_BLUE, help_cb, NULL);
    lv_obj_update_layout(bar);
    int body_h = hb_app_body_for((int)lv_obj_get_height(bar));
    /* A body that cannot hold the output row and the field together has no room for a bar as well: the field is the
     * app, and a bar that costs the field its row is the wrong trade. */
    if (body_h < 40) {
        lv_obj_del(bar);
        bar = NULL;
        body_h = hb_app_body_for(0);
    }
    /* Q537: measured only where the bar stays - a page that drops its bar has no bar to be too wide. */
    if (bar) hb_app_bar_check(bar);
    /* The field is the first row of the body and the output takes the rest: on the 240x135 panel the body is two
     * rows, and a field aligned to the bottom of the panel drew over the panel's own header - the frame read
     * "HB SHELL" with "hello" through it. In the body, the two rows cannot overlap whatever the panel does. */
    const int in_h = 22;
    /* The output lives in the panel and the field sits at the bottom of the page, under it: the body is fitted to
     * what the bar leaves, and a field created inside that body after the fit is a field below the fold, which is how
     * the first version drew nothing at all. A sibling of the panel is always on the page. */
    /* Q706 copy: the header said "SHELL - permission checked" on wide panels and the empty field said the same on narrow
     * ones, and neither was true yet - nothing had run, so no check had happened. A title that reports a check as if it
     * were a result is the same defect as a gauge drawing a trace over nothing (TURN TUNE, TUNED TO 433). The note is
     * gone from both; what a person reads about permissions is the line the dispatcher writes when it refuses a command
     * ("permission denied: <name> needs 0x..."), which is a statement about a check that did run. */
    /* Q706 copy: no panel title at all. It said "SHELL - permission checked" on wide panels and "SHELL" on narrow ones,
     * and the first was a check reported before it had run - the same shape as a gauge drawing a trace over nothing
     * (TURN TUNE, TUNED TO 433). Shortening it to "SHELL" made the title a cut label on the 240 px panels, where the
     * label's box starts two pixels above the panel's content box; that clip predates this change and is the panel
     * layout's, not the page's, so the page stops drawing a title it does not need. The app header above already says
     * "Terminal", and the permission claim now lives only in the line the dispatcher writes when it refuses a command. */
    const char *title = NULL;
    lv_obj_t *p = hb_app_panel(parent, title, body_h);
    lv_obj_t *body = hb_app_body_h(p, body_h);
    lv_obj_set_flex_flow(body, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(body, 2, 0);
    lv_obj_move_to_index(p, 0);
    /* Q715: the output is a region, not a label in the column. A label in a flex column takes its content's height, so
     * the box was 255 px (17 lines) inside a body that showed 68 of them, the cut fell mid-line, and whatever came after
     * it was pushed below the fold. The region takes the space the rest of the page leaves and scrolls inside it, so a
     * hundred lines of output cannot push anything out again. */
    lv_obj_t *outbox = lv_obj_create(body);
    lv_obj_remove_style_all(outbox);
    lv_obj_set_width(outbox, lv_pct(100));
    lv_obj_set_flex_grow(outbox, 1);
    lv_obj_set_flex_flow(outbox, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_all(outbox, 0, 0);
    lv_obj_add_flag(outbox, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_set_scroll_dir(outbox, LV_DIR_VER);
    lv_obj_set_style_bg_opa(outbox, LV_OPA_TRANSP, 0);
    s_out = lv_label_create(outbox);
    lv_obj_set_width(s_out, lv_pct(100));
    lv_label_set_long_mode(s_out, LV_LABEL_LONG_WRAP);
    hb_theme_label(s_out, HB_C_CYAN, hb_fonts()->f_xs);
    /* Q722: a page must not draw an affordance the device cannot fulfil. A rotary board delivers a character's press
     * as PRESSED on the field, so the field never filled and every character ran the help command instead - ten help
     * lines in one frame on t-embed-cc1101, t-embed and t-display-s3, and a field that read "" after typing "hello".
     * The question is the input layer's (hb_input_can_type), not the board's, so the day a serial, USB or BLE keyboard
     * backend answers yes this page draws the field again with no edit here. */
    if (hb_input_can_type()) {
        s_in = lv_textarea_create(body);
        lv_obj_set_size(s_in, lv_pct(100), in_h);
        lv_textarea_set_one_line(s_in, true);
        /* Q706 copy: the placeholder says what the field is for. It used to promise a check on narrow panels ("permission
         * checked") before anything had been typed, and on wide ones it already said this. One string on every width now. */
        lv_textarea_set_placeholder_text(s_in, "type a command");
        lv_textarea_set_max_length(s_in, 40);
        lv_obj_set_style_text_font(s_in, hb_fonts()->f_xs, 0);
        lv_obj_set_style_text_color(s_in, lv_color_hex(HB_C_TXT), 0);
        /* A textarea's own padding is what made the field 32 px tall on a body of 31: zero padding and a row's height
         * is a field that sits in the row the output leaves. */
        lv_obj_set_style_pad_all(s_in, 0, 0);
        lv_obj_set_style_bg_opa(s_in, LV_OPA_TRANSP, 0);
        lv_obj_set_style_border_side(s_in, LV_BORDER_SIDE_BOTTOM, 0);
        lv_obj_add_event_cb(s_in, in_ready_cb, LV_EVENT_READY, NULL);
        /* Q706: the rotary boards' press arrives as PRESSED, never as READY, so the same rule is installed for it. */
        lv_obj_add_event_cb(s_in, in_press_cb, LV_EVENT_PRESSED, NULL);
        lv_group_add_obj(hb_ui_group(), s_in);
    } else {
        /* What the board can do, in the row the field would have taken, and a press on it lists the commands: a
         * press that does nothing is what Q706 is about, and it stays answered on every board. */
        /* No row: a control that exists only to be pressed is a control that can end up below the fold, which is what
         * this page did. The page answers the press itself (APP.press), and this line says what the input is. It is a
         * label, so it can never be an unreachable control, and it costs the output one line instead of a row. */
        /* No row and no footer line. Measured: the body on the 170 px panels is 68 px, a footer that says what the input
         * is wraps to two lines there (30 px) and leaves 12 px of output - under one line, which is the chrome defect
         * named in Q715's row rather than something to round away. The bar's COMMANDS chip is already on the page and is
         * reachable, and the press is answered by APP.press, so nothing is lost by not spending the line. */
        s_in = NULL;
    }

    /* Q715: the region's height is derived from the box it lives in, in whole lines, before the fit measures the page.
     * Measured the other way round the fit saw a region flexed to its content (255 px of label in a 68 px body),
     * recorded the body as having drawn no row, and the number it wrote described a page that was never drawn. */
    {
        const int32_t lh = hb_fonts()->f_xs->line_height;
        const int32_t gap = (int32_t)lv_obj_get_style_pad_row(body, 0);
        const int32_t kids = s_in ? 2 : 1;
        lv_obj_update_layout(body);
        const int32_t inner = (int32_t)lv_obj_get_height(body)
                              - (int32_t)lv_obj_get_style_pad_top(body, 0)
                              - (int32_t)lv_obj_get_style_pad_bottom(body, 0);
        const int32_t room = inner - (s_in ? in_h : 0) - gap * kids;
        /* A region that cannot show one whole line of its own output is a panel with too much chrome above it, and the
         * frame says so instead of the arithmetic rounding it to nothing and the page drawing an empty box. */
        const int32_t whole = lh > 0 && room >= lh ? (room / lh) * lh : (room > 0 ? room : 0);
        lv_obj_set_flex_grow(outbox, 1);
        lv_obj_set_size(outbox, lv_pct(100), (lv_coord_t)whole);
        lv_obj_set_style_max_height(outbox, (lv_coord_t)whole, 0);
        lv_obj_update_layout(body);
    }

    s_buf[0] = 0;
    /* Q706: the opening line ends with a newline, because the next thing written to this buffer is whatever a press
     * runs: the first frame after a press read "QAREEN shellcommands:", the page's own line glued to the command's. */
    out("QAREEN shell\n");
    hb_app_body_fit(body);
    /* Focus last, after every other object that the panel and the bar add, and put the group in edit mode: a keypad
     * indev navigates a group by default and only hands characters to the focused object while the group is editing,
     * which is why a character could arrive and go nowhere. */
    if (s_in) {
        lv_group_focus_obj(s_in);
        lv_group_set_editing(hb_ui_group(), true);
    }
    return p;
}

/* Q715: what a press on this page does when it reached no control - the terminal's own answer, which is the command
 * list. It is the same dispatcher the field and the chip use, so the press is permission-checked and logged like any
 * other command. */
static bool terminal_press(void)
{
    if (s_in) return false;   /* a board with a field answers presses through the field */
    run("help");
    return true;
}

static const hb_app_t APP = {
    .press = terminal_press,
    .id = "terminal", .name = "Console", .summary = "HB shell with permission-checked commands",
    .cat = HB_CAT_SYSTEM, .perms = HB_PERM_SYS_ADMIN, .icon = "terminal", .view = view,
};

void hb_app_terminal_register(void) { hb_app_register(&APP); }
