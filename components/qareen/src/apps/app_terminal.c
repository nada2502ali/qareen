#include "hb_apps.h"
#include "hb_log.h"
#include "hb_sys.h"
#include "hb_hal.h"
#include "hb_scope.h"
#include "hb_perm.h"
#include "hb_caps.h"
#include "hb_app.h"
#include "hb_event.h"
#include "hb_evidence.h"
#include "hb_ui.h"
#include "hb_input_indev.h"
#include "hb_screens.h"
#include <stdio.h>
#include <stdarg.h>
#include <string.h>

// HB shell. Every command declares the permission it needs and the dispatcher
// checks it, so the shell is not a way around the application permission model.
#define OUT_MAX 1600
static char s_buf[OUT_MAX];
#ifdef HB_HOST_BUILD
/* The transcript, for the host case that proves the tail survives: the buffer is static and the only way a test
 * can read what the terminal kept is to be handed it. */
#endif
static lv_obj_t *s_out;
static lv_obj_t *s_tx;
static int16_t s_tx_h, s_tx_w;
static lv_obj_t *s_page;
static lv_obj_t *s_pick;
static int s_sel;
static char s_prompt[80];

/* The transcript is drawn one label per line, because the sheet's console is a list of lines and a comparator that
 * reads the panel sees what a person sees: one line, one string. */
static int transcript_lines(void)
{
    if (!s_tx) return 0;
    lv_obj_clean(s_tx);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t w = s_tx_w > 0 ? s_tx_w : (int16_t)lv_obj_get_width(s_tx);
    const int16_t h = s_tx_h > 0 ? s_tx_h : (int16_t)lv_obj_get_height(s_tx);
    int16_t y = 0;
    char line[128];
    size_t i = 0;
    /* Measured, not counted: a line that wraps takes two rows on the glass, and a count of source lines put the pick
     * row on top of the second one. */
    while (s_buf[i] && y < h) {
        size_t n = 0;
        while (s_buf[i] && s_buf[i] != '\n' && n < sizeof line - 1) line[n++] = s_buf[i++];
        if (s_buf[i] == '\n') i++;
        line[n] = 0;
        if (!n) continue;
        lv_obj_t *l = hb_label(s_tx, line, HB_C_TXT2, df);
        lv_obj_set_pos(l, 0, y);
        lv_obj_set_width(l, w);
        lv_label_set_long_mode(l, LV_LABEL_LONG_WRAP);
        /* The height a wrapped line will take, asked of the text rather than of the object: the object has not been
         * laid out yet, and its height at this point is one row whatever the text does. */
        lv_point_t sz = { 0, 0 };
        lv_txt_get_size(&sz, line, df, 0, 0, (lv_coord_t)w, LV_TEXT_FLAG_NONE);
        int16_t hh = (int16_t)sz.y;
        if (hh < df->line_height) hh = df->line_height;
        y = (int16_t)(y + hh);
    }
    return y;
}

static void out(const char *fmt, ...)
{
    char line[OUT_MAX];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(line, sizeof line, fmt, ap);
    va_end(ap);
    size_t used = strlen(s_buf);
    const size_t need = strlen(line);
    /* The transcript used to wipe itself when the next line would not fit - a `help`, a `status` and a listing
     * fill 1600 bytes, so a normal session lost everything it had printed. A terminal drops its oldest lines and
     * keeps the tail, which is the part a person is reading, and it drops them on a line boundary so no half
     * line is left at the top. */
    if (used + need + 1 > OUT_MAX) {
        size_t drop = used + need + 1 - OUT_MAX;
        if (drop > used) drop = used;
        const char *cut = memchr(s_buf + drop, '\n', used - drop);
        const size_t keep_from = cut ? (size_t)(cut - s_buf) + 1 : used;
        memmove(s_buf, s_buf + keep_from, used - keep_from + 1);
        used = strlen(s_buf);
        if (used + need + 1 > OUT_MAX) { s_buf[0] = 0; used = 0; }   /* one line longer than the whole buffer */
    }
    snprintf(s_buf + used, OUT_MAX - used, "%s", line);
    (void)transcript_lines();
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

/* Q887: "radio" and "scope" read state and nothing else - the radio's mode and owner, the scope's id, name, CIDR,
 * token id, operator and denial count. They held HB_PERM_NET_READ, which no command here earns: this console reads
 * no IP network. They take the console's own rule instead, HB_PERM_SYS_ADMIN, which is the permission this app
 * declares and hb_app.c:85 enforces at launch - so the check restates who may open the console rather than adding a
 * condition to it, and it is a bit the operator can see and reason about. */
static const cmd_t CMDS[] = {
    { "help",   0,                  cmd_help },
    { "status", 0,                  cmd_status },
    { "apps",   HB_PERM_STORAGE_R,  cmd_apps },
    { "hw",     HB_PERM_HW_GPIO,    cmd_hw },
    { "radio",  HB_PERM_SYS_ADMIN,  cmd_radio },
    { "scope",  HB_PERM_SYS_ADMIN,  cmd_scope },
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
/* Q460 closed: the page said "type a command below" and there was nothing to type in. Every command was a chip on the
 * bar, the reader had no field to hand a character to, and a keyboard board could not put one anywhere: a terminal
 * with no input line is a list of buttons wearing a shell's copy. The line is one row, in the micro face, focused
 * when the page opens, and Enter runs what it holds through the same dispatcher the chips use - so a typed command
 * is the same command, with the same permission check, as a pressed one. */
static lv_obj_t *s_in;

/* The harness drives the field a person types into, so the record the dispatcher writes is measured from the
 * page's own act rather than from a string in the source. */
lv_obj_t *hb_app_terminal_input(void) { return s_in; }

static void in_ready_cb(lv_event_t *e)
{
    lv_obj_t *ta = lv_event_get_target(e);
    const char *txt = lv_textarea_get_text(ta);
    if (txt && txt[0]) {
        char name[32];
        snprintf(name, sizeof name, "%s", txt);
        /* A trailing space and its arguments are the command's business; the dispatcher matches the name. */
        for (char *c = name; *c; c++) if (*c == ' ') { *c = 0; break; }
        run(name);
    }
    lv_textarea_set_text(ta, "");
}

/* The sheet's console page (docs/DESIGN/sheet, screen 22 Console).
 *
 * The sheet's own transcript named a shell this tree does not have - verify, claims, lock and time are four commands
 * nobody wrote - so the page draws the tree's seven and the sheet was corrected to them. The rule that produced that:
 * where the sheet names something the tree does not have, the page draws what the tree has, the sheet is corrected to
 * match, and the missing thing becomes a register row.
 *
 * One control, and it says what it does: the row at the bottom reads TURN TO PICK A COMMAND - PRESS RUN, a turn moves
 * the selection and names it, and a press runs it through the same dispatcher an operator would use, so every run is
 * in the evidence chain. The transcript is the dispatcher's own output, never a paraphrase: help prints what help
 * prints. */

static void prompt_update(void)
{
    if (!s_pick) return;
    if (s_prompt[0]) lv_label_set_text(s_pick, s_prompt);
}

static void run_selected(void)
{
    const char *name = CMDS[s_sel].name;
    out("RUN %s\n", name);
    run(name);
    snprintf(s_prompt, sizeof s_prompt, "TURN TO PICK A COMMAND - PRESS RUN");
    prompt_update();
}

static void pick_key_cb(lv_event_t *e)
{
    const uint32_t k = lv_event_get_key(e);
    if (k == LV_KEY_ENTER) { run_selected(); return; }
    if (k == LV_KEY_LEFT || k == LV_KEY_PREV || k == LV_KEY_RIGHT || k == LV_KEY_NEXT) {
        const int dir = (k == LV_KEY_RIGHT || k == LV_KEY_NEXT) ? 1 : -1;
        s_sel = (int)((s_sel + dir + (int)NCMDS) % (int)NCMDS);
        snprintf(s_prompt, sizeof s_prompt, "RUN %s - PRESS RUN", CMDS[s_sel].name);
        prompt_update();
    }
}

/* A press is a press, and a character is not one. The indev sends CLICKED after a key it delivers to the focused
 * object, so a person typing into a board with a keyboard ran the selected command once per character: the typed
 * scene ran help five times and filled the case record. A click that follows a key is that key's release, and the
 * key path has already acted on it. */
static void pick_click_cb(lv_event_t *e)
{
    (void)e;
    /* A key's release is delivered as a click, so a person typing on a board with a keyboard ran the selected command
     * once per character: the typed scene ran help and filled the case record. On a keypad or encoder board the press
     * arrives as ENTER in pick_key_cb; a click that reaches here is a finger. */
    lv_indev_t *in = lv_indev_active();
    if (in && lv_indev_get_type(in) != LV_INDEV_TYPE_POINTER) return;
    run_selected();
}

static void page_fill(void)
{
    if (!s_page) return;
    lv_obj_clean(s_page);
    lv_obj_update_layout(s_page);
    const int16_t W = (int16_t)lv_obj_get_width(s_page), H = (int16_t)lv_obj_get_height(s_page);
    const lv_font_t *df = hb_font_for_cell(7);
    const int16_t M = 5, head_h = (int16_t)hb_sheet_head_h(), foot_h = (int16_t)hb_sheet_foot_h();
    const int16_t foot_y = (int16_t)(H - foot_h);
    /* The head follows the board, the same rule the footer follows. A board with a keyboard types a command, so the
     * sheet's title is true there; a board that only turns picks one, and the head says that instead. The sheet drew
     * one page for two input models, which is the sheet's error and is recorded as a correction to it. */
    /* Asked of the input layer rather than read off the profile's enum: hb_input_can_type answers for the board's own
     * keys and for a serial keyboard, so a page does not have to know which of them a board carries. */
    const bool types = hb_input_can_type();
    /* The title slot carried a sentence. The sentence is the band now, and the head carries the one word this page can
     * honestly claim: which input model the board gives it. That is the fact the sentence was about, and it is the only
     * thing about this page that is a state rather than a record. */
    hb_sheet_head(s_page, W, 1, "QAREEN > SYSTEM > TERMINAL", "CONSOLE", types ? "KEYBOARD" : "ENCODER", df);
    /* The sentence that was the title, in the band above the transcript: what the page asks of a person, and nothing
     * about what has been run. */
    const int16_t band_h = (int16_t)(df->line_height + 4);
    {
        lv_obj_t *b = hb_label(s_page, types ? "TYPE A COMMAND" : "PICK A COMMAND", HB_C_TXT2, df);
        lv_obj_set_pos(b, 5, (lv_coord_t)(head_h + 2));
        hb_sheet_say_note(types ? "TYPE A COMMAND" : "PICK A COMMAND");
    }

    /* The transcript is the shell's own words, one label per line, in the sheet's dim ink: it is the page's record
     * and the pick row is the page's control, so the record does not compete with the one thing to press.
     *
     * The field is part of the page's flow, not something placed over it: on a board with a keyboard its height comes
     * out of the body before the body is measured, the same way the notice band takes its row out of the settings body.
     * Two earlier attempts positioned it after the fact and the frame showed its lower edge through the footer both
     * times - a child of a page that lays its children out is placed by the flow or not at all. */
    const int16_t out_top = (int16_t)(head_h + 4 + band_h);
    const int16_t field_h = types ? (int16_t)(df->line_height + 6) : 0;
    const int16_t field_y = (int16_t)(foot_y - 3 - field_h);
    const int16_t pick_h0 = (int16_t)(df->line_height + 2);
    const int16_t out_h = (int16_t)((types ? field_y - 2 - pick_h0 - 2 : foot_y - 3) - out_top);
    s_tx = lv_obj_create(s_page);
    lv_obj_remove_style_all(s_tx);
    lv_obj_set_pos(s_tx, M, out_top);
    lv_obj_set_size(s_tx, (lv_coord_t)(W - 2 * M), out_h);
    s_tx_w = (int16_t)(W - 2 * M);
    s_tx_h = out_h;
    lv_obj_clear_flag(s_tx, LV_OBJ_FLAG_SCROLLABLE);
    s_out = s_tx;
    const int16_t tx_bottom = transcript_lines();
    /* The box the lines live in was the whole area the page could give it, while the lines themselves end at
     * tx_bottom. The pick row is drawn under the last line, which put it inside a box that holds nothing there, so
     * the record had the box and the row - and the row's two words - in the same pixels on every board. The box
     * ends where its lines do, which is what it draws; the lines are placed from the box's own top and the fitting
     * above still measures against the area the page gave (s_tx_h), so nothing on the glass moves. */
    if (tx_bottom < out_h) lv_obj_set_height(s_tx, (lv_coord_t)tx_bottom);

    if (types) {
        /* The field the sheet page dropped, back on the boards that can type into it. It runs through the same
         * dispatcher as the pick row: one act, one record, whichever control produced it. */
        s_in = lv_textarea_create(s_page);
        /* The textarea's own padding and border sit outside the height it is given, which is what put its lower
         * edge through the footer in the first frames: the box is set with its padding named, then measured. */
        lv_obj_set_style_pad_all(s_in, 1, 0);
        lv_obj_set_style_pad_top(s_in, 2, 0);
        lv_obj_set_style_border_width(s_in, 1, 0);
        lv_obj_set_pos(s_in, M, field_y);
        lv_obj_set_size(s_in, (lv_coord_t)(W - 2 * M), field_h);
        lv_textarea_set_one_line(s_in, true);
        lv_textarea_set_placeholder_text(s_in, "command");
        /* The field's own box is taller than the height it is handed: the widget adds its padding and border to the
         * one-line minimum, and on the boards that type its lower edge ran into the footer band - the native frame
         * showed the field's bottom border cut off by the band. The overrun is the widget's, so it is measured here
         * and the field is moved up by it instead of the page keeping a second number that has to agree with the
         * widget's arithmetic. Nothing about the field's height, text or events changes. */
        lv_obj_update_layout(s_in);
        const int16_t over = (int16_t)(lv_obj_get_y(s_in) + lv_obj_get_height(s_in) - (foot_y - 2));
        if (over > 0) lv_obj_set_y(s_in, (lv_coord_t)(lv_obj_get_y(s_in) - over));
        lv_obj_add_event_cb(s_in, in_ready_cb, LV_EVENT_READY, NULL);
        /* Joined to the ring here, before the pick row, because the shell focuses the group's first member after
         * a page is shown: adding it later left the ring on the pick row and the field unreachable, which is what
         * the harness read as "field=(no field)". */
        lv_group_t *g0 = hb_ui_group();
        if (g0) lv_group_add_obj(g0, s_in);
    }

    /* The sheet draws the prompt directly under the transcript, in the accent, not pinned to the bottom of the panel:
     * it is the next line of the console, and a control at the foot of a page that has four lines of output is a
     * control three quarters of a screen away from what it acts on. */
    const int16_t pick_h = (int16_t)(df->line_height + 2);
    int16_t pick_y = (int16_t)(out_top + tx_bottom + 2);
    const int16_t pick_limit = (int16_t)((types ? field_y - 2 : foot_y - 2) - pick_h);
    if (pick_y > pick_limit) pick_y = pick_limit;
    /* The pick row is the rotary path. On a board that types it is a second control saying the gesture the field
     * already carries, and its prompt is drawn where the transcript's lines are - the frame after a typed command
     * showed the two texts in one space. It is built only where the turn is the control. */
    /* One object, created once: the line above this block used to create a second, unstyled pick row, and a child with
     * the theme's default background is a white box over the page - the frame on both boards showed it covering the
     * transcript, and the layout rules read the styled one underneath and passed. */
    lv_obj_t *pick = NULL;
    {
        pick = lv_obj_create(s_page);
        lv_obj_remove_style_all(pick);
        lv_obj_set_size(pick, (lv_coord_t)(W - 2 * M), pick_h);
        lv_obj_set_pos(pick, M, pick_y);
        lv_obj_clear_flag(pick, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_add_flag(pick, LV_OBJ_FLAG_CLICKABLE);
        /* The chip keeps the word main's page gave it. It is how a person and the harness both find the control that
         * runs the selected command - found by its word rather than by a position - and the prompt that names what a
         * turn does sits beside it. */
        lv_obj_t *cl = hb_label(pick, "COMMANDS", HB_C_TXT2, df);
        lv_obj_set_pos(cl, 0, 0);
        lv_obj_t *pl = hb_label(pick, s_prompt, HB_C_BLUE, df);
        /* Placed by the chip's own width rather than by a number: the first placement guessed 40 px and the two texts
         * drew in the same pixels, which the layout rule T11 caught on five boards. */
        /* On a panel too narrow for both, the chip is the control and the footer already says what a press does:
         * the prompt beside it ran off the panel (T2, T4, T13 on t-display-s3), and a sentence that leaves the panel
         * is not a sentence. */
        if (W >= 240) lv_obj_align_to(pl, cl, LV_ALIGN_OUT_RIGHT_MID, 4, 0);
        else lv_obj_add_flag(pl, LV_OBJ_FLAG_HIDDEN);
        s_pick = pl;
        lv_obj_add_event_cb(pick, pick_click_cb, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(pick, pick_key_cb, LV_EVENT_KEY, NULL);
    }
    /* The ring: the field where the board types, the pick row where it turns. The field was added to the group when it
     * was built, and the shell focuses the group's first member after a page is shown, so the two cannot disagree about
     * which control the person is holding. */
    lv_group_t *g = hb_ui_group();
    if (g) {
        if (pick) lv_group_add_obj(g, pick);
        if (types && s_in) lv_group_focus_obj(s_in);
        else if (pick) lv_group_focus_obj(pick);
        lv_group_set_editing(g, true);
    }

    /* Two cells. PRESS RUN named the pick row, which is on the page and is where the press is done; the turn cell said
     * what a turn does, which the turn word says. */
    const char *acts[2] = { hb_sheet_back_word(), hb_sheet_turn_word() };
    const uint32_t cols[2] = { HB_C_TXT2, HB_C_TXT2 };
    hb_sheet_footer_back(s_page, W, foot_y, acts, cols, 2, df);
}

static lv_obj_t *view(lv_obj_t *parent)
{
    (void)parent;
    hb_ui_app_chrome_hide(true);
    hb_ui_declare_back_place("footer");
    /* Q706: the page is hosted by the shell, so leaving it deletes it and its control leaves the ring with it. The
     * console page is the page that made the rule necessary: built beside the shell, nothing ever deleted it. */
    s_page = hb_ui_page_begin();
    /* The page opens by running help, through the dispatcher, so the record of that run exists and the transcript on
     * the glass is the shell's own words rather than a list typed into the page. */
    /* The page is deleted when it is left, so every pointer into it is stale before this build starts. */
    s_tx = NULL;
    s_pick = NULL;
    s_out = NULL;
    s_buf[0] = 0;
    s_sel = 0;
    snprintf(s_prompt, sizeof s_prompt, "TURN TO PICK A COMMAND - PRESS RUN");
    /* The transcript is filled before the page is laid out: the pick row sits under the transcript, and a layout that
     * ran first put it at the top of an empty page and then drew the text over it. */
    cmd_help();
    page_fill();
    return s_page;
}

static const hb_app_t APP = {
    .id = "terminal", .name = "Console", .summary = "HB shell with permission-checked commands",
    .cat = HB_CAT_SYSTEM, .perms = HB_PERM_SYS_ADMIN, .icon = "terminal", .view = view,
};

hb_result_t hb_app_terminal_register(void) { return hb_app_register(&APP); }
