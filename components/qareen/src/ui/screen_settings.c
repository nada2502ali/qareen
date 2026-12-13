#include "hb_screens.h"
#include "hb_versions.h"
#include "hb_theme.h"
#include "hb_widgets.h"
#include "hb_sys.h"
#include "hb_perm.h"
#include "hb_config.h"
#include "hb_event.h"
#include "hb_log.h"
#include <stdlib.h>
#include "hb_ui.h"
#include "hb_hal.h"
#include "hb_lock.h"
#include "hb_netmgr.h"
#include "hb_effect.h"
#include "hb_web.h"
#include "hb_apps.h"
#include <stdio.h>

/* The control surface a board actually has, read from the profile the firmware booted with rather than from the
 * board's name. Every board in this build is no-touch: no manifest declares a panel, hb_hal.h has no pointer call,
 * and hb_board_pins.h names no touch pin. So a control that can only be clicked has no path to it (Q638), and this
 * page says which model the person is holding instead of drawing a control they cannot reach. The sentence is
 * checked against the manifests by check_input_model.py, so the day a board carries a panel the check fails here
 * and the page has to change with it. */
static const char *input_model_name(hb_input_kind_t k)
{
    switch (k) {
    case HB_INPUT_ENCODER:         return "encoder";
    case HB_INPUT_TRACKBALL:       return "trackball";
    case HB_INPUT_KEYBOARD_I2C:    return "keyboard (i2c)";
    case HB_INPUT_KEYBOARD_MATRIX: return "keyboard (matrix)";
    case HB_INPUT_SERIAL:          return "serial console";
    default:                       return "none";
    }
}

static const char *input_gestures(hb_input_kind_t k)
{
    switch (k) {
    case HB_INPUT_ENCODER:         return "turn, press, hold";
    case HB_INPUT_TRACKBALL:       return "roll, press, hold";
    case HB_INPUT_KEYBOARD_I2C:
    case HB_INPUT_KEYBOARD_MATRIX: return "keys, hold to go back";
    case HB_INPUT_SERIAL:          return "typed lines";
    default:                       return "no control surface";
    }
}


static void caps_open_cb(lv_event_t *e)
{
    (void)e;
    hb_ui_show_caps();
}

static void perm_toggle(lv_event_t *e)
{
    uint32_t bit = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    if (hb_perm_check(bit)) hb_perm_revoke(bit);
    else hb_perm_grant(bit);
    hb_log_write(HB_LOG_INFO, "settings", "permission 0x%x now %s", (unsigned)bit,
                 hb_perm_check(bit) ? "granted" : "revoked");
}

/* Q457: the label and the value chip were drawn on top of each other on every 170x320 board, and the
 * reason is arithmetic, not styling. The row is 102 px wide there. hb_button pads 14 px a side, so the chip
 * took about 50 of them, the label was given its own content width and ran on under the chip: "Radio
 * transmit" measures 106 px in f_sm and 91 in f_xs, and the row had 52 px to offer it. Every rule in the
 * sweep passed, because each box was inside the frame and each string was whole - nothing compared two
 * boxes on one page until T11 did.
 *
 * So the row is a reserved value column and a label that is laid out in what is left: the chip keeps a
 * compact width (the same words, 6 px of pad instead of 14), the label is the row's flexible item in the
 * micro face and wraps rather than elides. Wrapping keeps the whole name on the glass; shortening it to
 * "Radio trans..." would be a row label that no longer says which permission it is, and E5 fails a
 * shortened row label for exactly that reason. The row's height follows its content so a two-line name is
 * not clipped, which is the other half of the same defect. */
static void add_perm(lv_obj_t *col, uint32_t bit)
{
    lv_obj_t *row = lv_obj_create(col);
    lv_obj_remove_style_all(row);
    lv_obj_set_size(row, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_style_min_height(row, 30, 0);
    lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_t *lab = hb_label(row, hb_perm_name(bit), HB_C_TXT, hb_fonts()->f_xs);
    lv_label_set_long_mode(lab, LV_LABEL_LONG_WRAP);
    lv_obj_set_flex_grow(lab, 1);
    lv_obj_set_style_pad_right(lab, 4, 0);
    bool on = hb_perm_check(bit);
    lv_obj_t *b = hb_button(row, on ? "ON" : "OFF", on ? HB_C_OK : HB_C_DISABLED, perm_toggle, (void *)(uintptr_t)bit);
    lv_obj_set_height(b, 24);
    lv_obj_set_style_pad_hor(b, 4, 0);
}


/* Both of these used to call the network manager directly from a button handler:
 * one tap brought up a WPA2 access point and the file server with no
 * authorisation, no record and no permission check, while the console refused the
 * same action without a token. They now run the same gated effect the console
 * runs, with the same body and the same read-back proof (Q09). */
/* Item 9b: this logged and refreshed, so the two switches on this page moved nothing and said nothing - the operator
 * tapped Access point, the chip stayed OFF, and the page did not say why. The page has no footer to put a line in, so
 * the refusal is a note under the switches; the next tap that works clears it, so it cannot outlive the state it
 * describes. The gate's decision name is already a sentence ("refused: no valid scope token"), so it is not given a
 * second "refused" on the way out. */
static char s_refuse[128];
/* Q834: the notice's short form, from the same source the footer takes its narrow form from - a refusal that ends in
 * dots looks like it said something. The wide boards carry the long sentence because they have the room. */
static char s_refuse_short[96];
/* Q834: when the sentence stops being news. The strip that shows it is pinned over the page, and it goes on its own
 * after six seconds or on the next tap that works - a notice that stays until something else happens is furniture. */
static uint32_t s_refuse_until;
static void run_gated(const char *source, hb_effect_body_fn body)
{
    hb_gate_decision_t d = HB_GATE_ALLOW;
    const hb_result_t r = hb_effect_run_gated(HB_EFFECT_CONSOLE_WRITE, 0, HB_AUTH_NONE, source, body, NULL, &d);
    if (d != HB_GATE_ALLOW) {
        /* The decision's own name is already a sentence beginning "refused:", so the log line carried it twice -
         * "ap-on refused: refused: the manifest disowns this image". One refusal, one word for it. */
        HB_LOGW("settings", "%s %s", source, hb_gate_decision_name(d));
        snprintf(s_refuse, sizeof s_refuse, "%s", hb_gate_decision_name(d));
        snprintf(s_refuse_short, sizeof s_refuse_short, "%s", hb_gate_decision_short(d));
        s_refuse_until = lv_tick_get() + 6000;
    } else if (r != HB_OK) {
        HB_LOGW("settings", "%s failed (%d)", source, (int)r);
        snprintf(s_refuse, sizeof s_refuse, "refused: %s", hb_result_name(r));
        snprintf(s_refuse_short, sizeof s_refuse_short, "refused: %s", hb_result_name(r));
        s_refuse_until = lv_tick_get() + 6000;
    } else {
        s_refuse[0] = 0;
        s_refuse_short[0] = 0;
        s_refuse_until = 0;
    }
    hb_ui_refresh_settings();
}

/* Q314: the door to the SET PIN screen. It is the only caller of hb_ui_show_lock(true) in the tree. */
static void lock_set_cb(lv_event_t *e)
{
    (void)e;
    hb_ui_show_lock(true);
}

static void ap_toggle(lv_event_t *e)
{
    (void)e;
    if (hb_netmgr_ap_running()) run_gated("settings:ap-off", hb_netmgr_effect_ap_off);
    else run_gated("settings:ap-on", hb_netmgr_effect_ap_on);
}

static void xfer_toggle(lv_event_t *e)
{
    (void)e;
    if (hb_netmgr_xfer_enabled()) run_gated("settings:xfer-off", hb_netmgr_effect_xfer_off);
    else run_gated("settings:xfer-on", hb_netmgr_effect_xfer_on);
}

#ifdef HB_HOST_BUILD
void hb_ui_settings_press(const char *what)
{
    if (!what) return;
    if (!strcmp(what, "ap")) ap_toggle(NULL);
    else if (!strcmp(what, "xfer")) xfer_toggle(NULL);
}
#endif

/* The token row: the management token is per-device and permanent, and this row drew it in full on a screen
 * anyone standing at the device can read. The console refuses to print the same value and says why
 * (hb_console.c:449-460): a credential that gets copied is a credential that is spent, and a screen is
 * easier to photograph than a serial line. The row draws a mask by default; the reveal is one
 * deliberate tap by the person holding the device, and it goes back to a mask when they leave. */
static bool s_token_shown;

static const char *token_row_text(void)
{
    /* the mask is the default; the token appears only after the tap */
    return s_token_shown ? hb_netmgr_token() : "masked - press Reveal";
}

const char *hb_settings_token_row_text(void) { return token_row_text(); }

/* Q834: the page's tick asks whether the sentence has stopped being news. One place decides, so the strip and the
 * string cannot disagree about whether there is a refusal to show. */
void hb_settings_notice_tick(void)
{
    if (!s_refuse[0] || s_refuse_until == 0) return;
    if ((int32_t)(lv_tick_get() - s_refuse_until) < 0) return;
    s_refuse[0] = 0;
    s_refuse_short[0] = 0;
    s_refuse_until = 0;
    hb_ui_refresh_settings();
}

void hb_settings_forget_reveal(void)
{
    /* The promise is that the reveal lasts one visit. It was a file static with one write and no reset, so
     * one tap drew the token on every later visit for the life of the process, before anyone touched
     * anything. The reset lives here and is called when the page is entered, not when it is rebuilt: a
     * refresh rebuilds the page after the tap, and a reset there would put the mask back under the finger
     * that just asked for the token.
     *
     * HB_SETTINGS_KEEP_REVEAL makes the reset do nothing, so the proof's second direction is shown on a real
     * run rather than argued: with the knob set, the return line reads the token and token_proof.sh fails. */
    if (getenv("HB_SETTINGS_KEEP_REVEAL")) return;
    if (!s_token_shown) return;   /* nothing is revealed, so there is nothing to redraw */
    s_token_shown = false;
    /* The mask is a string the page built, not a rule the label applies, so clearing the flag is not enough:
     * the page has to be rebuilt or the token stays on the glass with the flag saying it should not be. */
    hb_ui_refresh_settings();
}

static void token_reveal_cb(lv_event_t *e)
{
    (void)e;
    s_token_shown = !s_token_shown;
    hb_ui_refresh_settings();
}

void hb_screen_settings_build(lv_obj_t *parent)
{
    const hb_fonts_t *f = hb_fonts();
    const hb_sys_state_t *st = hb_sys_state();
    lv_obj_set_style_pad_all(parent, 14, 0);
    lv_obj_set_flex_flow(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(parent, 10, 0);
    lv_obj_set_scroll_dir(parent, LV_DIR_VER);
    lv_obj_set_scrollbar_mode(parent, LV_SCROLLBAR_MODE_AUTO);
    /* The bar the mode asks for, drawn to the size the other pages use. AUTO alone drew LVGL's default
     * bar: the width and colour were never set here, so a page 833 px taller than its panel had a bar
     * nobody could see. */
    lv_obj_set_style_width(parent, 4, LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_color(parent, hb_hex(HB_C_TXT2), LV_PART_SCROLLBAR);
    lv_obj_set_style_bg_opa(parent, LV_OPA_70, LV_PART_SCROLLBAR);
    lv_obj_set_style_radius(parent, 0, LV_PART_SCROLLBAR);

    hb_label(parent, "SETTINGS", HB_C_TXT, f->f_xl);
    /* Q834: the refusal goes at the top of the page, not under the switch that produced it. Under the switch it was in
     * the right place and on nobody's screen: the management card sits below the fold on both small panels (the note at
     * y 549 on a 320 px panel, y 499 on a 135 px one), so a person who tapped a switch and got nothing was told nothing.
     * Here it is the first thing under the title, and it is gone the next time a tap works. */
    /* Q834: the sentence is not a child of this page any more - it is the pinned strip above the scroller, so it is on
     * the glass wherever the page has been scrolled to, and it does not push the page down. */
    hb_ui_settings_notice(s_refuse[0] ? s_refuse : NULL, s_refuse_short[0] ? s_refuse_short : NULL);

    // The register is one tap from here, because the settings page is where an
    // operator looks for what the device will and will not do. It is a row, not a
    // row with a button in it: the label and the button were content-sized inside
    // a 240 px row and the two strings were drawn into the same box.
    {
        lv_obj_t *row = hb_app_row(parent, "CAPABILITIES", "OPEN >", HB_C_BLUE);
        lv_obj_add_flag(row, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(row, caps_open_cb, LV_EVENT_CLICKED, NULL);
    }

    lv_obj_t *cols = lv_obj_create(parent);
    lv_obj_remove_style_all(cols);
    lv_obj_set_size(cols, lv_pct(100), LV_SIZE_CONTENT);
    // The three cards stack instead of sitting in a row (Q42, D108). A row of
    // 245 px cards needs 735 px of width, so on every board narrower than that the
    // second and third columns sat off the panel with no way to reach them: the
    // page scrolls vertically and only vertically. Stacked, each card takes the
    // page width, the page grows downwards, and the reader scrolls like every
    // other page. The row also asked a 320 px board to fit two 245 px cards.
    lv_obj_set_flex_flow(cols, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(cols, 10, 0);
    lv_obj_clear_flag(cols, LV_OBJ_FLAG_SCROLLABLE);

    // permissions column
    lv_obj_t *p = hb_card(cols, lv_pct(100), 250, false);
    lv_obj_set_style_pad_all(p, 8, 0);
    /* The card's children stack in a column. They did not: the label, the sentence below and the rows each sat at
     * the card's top-left corner, and the rows were pushed down by a hard 22 px - so the sentence, three lines once
     * it wraps, was drawn through the heading above it and through the first row of the mask (Q-settings T11, four
     * boards). A column makes the gap a consequence of what is in it rather than a number that was right for one
     * panel. */
    lv_obj_set_flex_flow(p, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(p, 6, 0);
    lv_obj_clear_flag(p, LV_OBJ_FLAG_SCROLLABLE);
    hb_label(p, "PERMISSIONS", HB_C_TXT2, f->f_xs);
    /* Q423 closed: one mask for the whole device. The screen listed the bits as if a grant belonged to the application
     * that asked for it, and hb_perm holds a single mask that hb_gate_eval reads for every effect: a grant to one
     * app is a grant to all of them. Until the mask carries an owner, the screen says so where the bits are, and
     * the Settings page repeats it - a person granting GPIO should not have to find this out from the gate's
     * source. */
    lv_obj_t *wide = hb_label(p, "One mask for the whole device: a grant here applies to every application that asks for it.",
                              HB_C_WARN, f->f_xs);
    /* Wrapped to the card, not to its text: the sentence is 523 px on one line and this panel is 170. */
    lv_label_set_long_mode(wide, LV_LABEL_LONG_WRAP);
    lv_obj_set_width(wide, lv_pct(100));
    lv_obj_t *pcol = lv_obj_create(p);
    lv_obj_remove_style_all(pcol);
    lv_obj_set_size(pcol, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(pcol, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(pcol, LV_OBJ_FLAG_SCROLLABLE);
    add_perm(pcol, HB_PERM_NET_READ);
    add_perm(pcol, HB_PERM_STORAGE_W);
    add_perm(pcol, HB_PERM_HW_GPIO);
    add_perm(pcol, HB_PERM_HW_NFC);
    add_perm(pcol, HB_PERM_RF_TX);
    // The bit the console's administrative commands ask for. Without a row here it
    // could never be granted from any surface, so every console write was refused
    // for the life of the device, including the recovery path for a forgotten PIN.
    add_perm(pcol, HB_PERM_SYS_ADMIN);

    // management column: off by default, and the token is only readable on the
    // device itself.
    lv_obj_t *mg = hb_card(cols, lv_pct(100), 250, false);
    lv_obj_set_style_pad_all(mg, 12, 0);
    hb_label(mg, "MANAGEMENT", HB_C_TXT2, f->f_xs);
    lv_obj_t *mcol = lv_obj_create(mg);
    lv_obj_remove_style_all(mcol);
    lv_obj_set_size(mcol, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_align(mcol, LV_ALIGN_TOP_LEFT, 0, 22);
    lv_obj_set_flex_flow(mcol, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_style_pad_row(mcol, 6, 0);
    lv_obj_clear_flag(mcol, LV_OBJ_FLAG_SCROLLABLE);
    {
        lv_obj_t *row = lv_obj_create(mcol);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, lv_pct(100), 26);
        /* Q835: a 26 px row holding a label and a switch has nothing to scroll, and LVGL makes every object scrollable
         * by default: the row moved 12 px on every drive and never stopped, so an encoder turn on it scrolled the row
         * into blank space and kept going. The flag goes, rather than a bound being invented for content that does not
         * exist. */
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        hb_label(row, "Access point", HB_C_TXT, f->f_sm);
        hb_button(row, hb_netmgr_ap_running() ? "ON" : "OFF",
                  hb_netmgr_ap_running() ? HB_C_OK : HB_C_DISABLED, ap_toggle, NULL);
    }
    {
        lv_obj_t *row = lv_obj_create(mcol);
        lv_obj_remove_style_all(row);
        lv_obj_set_size(row, lv_pct(100), 26);
        /* Q835: a 26 px row holding a label and a switch has nothing to scroll, and LVGL makes every object scrollable
         * by default: the row moved 12 px on every drive and never stopped, so an encoder turn on it scrolled the row
         * into blank space and kept going. The flag goes, rather than a bound being invented for content that does not
         * exist. */
        lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        hb_label(row, "File transfer", HB_C_TXT, f->f_sm);
        hb_button(row, hb_netmgr_xfer_enabled() ? "ON" : "OFF",
                  hb_netmgr_xfer_enabled() ? HB_C_WARN : HB_C_DISABLED, xfer_toggle, NULL);
    }
    if (hb_netmgr_ap_running()) {
        hb_kv_row(mcol, "SSID", hb_netmgr_ap_ssid(), HB_C_TXT);
        hb_kv_row(mcol, "Pass", hb_netmgr_ap_pass(), HB_C_TXT);
        hb_kv_row(mcol, "Token", token_row_text(), HB_C_TXT);
        {
            lv_obj_t *row = lv_obj_create(mcol);
            lv_obj_remove_style_all(row);
            lv_obj_set_size(row, lv_pct(100), 26);
            lv_obj_clear_flag(row, LV_OBJ_FLAG_SCROLLABLE);   /* Q835: see the two switch rows above */
            lv_obj_set_flex_flow(row, LV_FLEX_FLOW_ROW);
            lv_obj_set_flex_align(row, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER,
                                  LV_FLEX_ALIGN_CENTER);
            hb_label(row, "Management token", HB_C_TXT2, f->f_xs);
            hb_button(row, s_token_shown ? "Hide" : "Reveal", HB_C_WARN, token_reveal_cb, NULL);
        }
    } else {
        hb_kv_row(mcol, "State", "off: nothing listens", HB_C_TXT2);
    }

    /* The system card was a fixed 250 px box with scrolling cleared and a column inside it sized to its
     * own content. The column kept growing as rows were added and the card kept clipping: the newest row
     * was drawn, was inside the column, and was cut in half by the card's bottom edge, with no scroll to
     * reach the rest. A box that clips its own content cannot be checked by counting rows, only by
     * looking at the glass, so the card now takes the height of what it holds. */
    lv_obj_t *s = hb_card(cols, lv_pct(100), LV_SIZE_CONTENT, false);
    lv_obj_set_style_pad_all(s, 12, 0);
    /* A content-sized card whose column is placed by an offset cannot size itself: the card asks the
     * column how tall it is, the column is asked to fit inside the card, and the layout resolves by
     * clamping the column to what is left of a card that has no height yet. The column then clipped its
     * own last row. The title and the rows are a flow now, so each box takes the height of the one it
     * holds and nothing has to be guessed. */
    lv_obj_set_flex_flow(s, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(s, LV_OBJ_FLAG_SCROLLABLE);
    hb_label(s, "SYSTEM", HB_C_TXT2, f->f_xs);
    lv_obj_t *scol = lv_obj_create(s);
    lv_obj_remove_style_all(scol);
    lv_obj_set_size(scol, lv_pct(100), LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(scol, LV_FLEX_FLOW_COLUMN);
    lv_obj_clear_flag(scol, LV_OBJ_FLAG_SCROLLABLE);
    char b[40];
    hb_kv_row(scol, "Board", st->board, HB_C_TXT);
    hb_kv_row(scol, "Control", input_model_name((hb_input_kind_t)st->input_kind), HB_C_TXT);
    hb_kv_row(scol, "Gestures", input_gestures((hb_input_kind_t)st->input_kind), HB_C_TXT2);
    hb_kv_row(scol, "Pointer", "none: no touch panel", HB_C_TXT2);
    /* Q268: the row asked the state whether there was a time and answered "--" when there was not, while the
     * strip asked hb_sys_time_str() and drew whatever the RTC held. Two surfaces, two answers, one frame. The
     * row now asks the same function, which is the one place that decides what a defensible time is. */
    hb_kv_row(scol, "Clock", hb_sys_time_str(),
              st->clock_set ? HB_C_TXT : HB_C_DISABLED);
    hb_kv_row(scol, "Time source", st->clock_src, st->clock_set ? HB_C_TXT2 : HB_C_WARN);
    snprintf(b, sizeof(b), "%lu KB", (unsigned long)st->heap_low_kb);
    hb_kv_row(scol, "Heap low", b, st->heap_low_kb < 40 ? HB_C_WARN : HB_C_TXT2);
    if (st->psram_total_kb)
        snprintf(b, sizeof(b), "%lu KB", (unsigned long)st->psram_total_kb);
    else
        snprintf(b, sizeof(b), "absent");
    hb_kv_row(scol, "PSRAM", b, st->psram_total_kb ? HB_C_TXT2 : HB_C_WARN);
    /* Q314: this row read "no PIN" with nothing to tap. The SET PIN screen existed, was drawn and
     * was swept, and no person could reach it - every PIN on every unit came from the console. The
     * row carries the door now: a SET button while there is no PIN, and the state when there is. */
    {
        lv_obj_t *lrow = lv_obj_create(scol);
        lv_obj_remove_style_all(lrow);
        lv_obj_set_size(lrow, lv_pct(100), 26);
        /* Q835: the fourth row of the same shape, found by the instrument after the first three were fixed - a 26 px
         * row holding a label and a button has nothing to scroll, and LVGL makes every object scrollable by default. */
        lv_obj_clear_flag(lrow, LV_OBJ_FLAG_SCROLLABLE);
        lv_obj_set_flex_flow(lrow, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(lrow, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        hb_label(lrow, "Device lock", HB_C_TXT2, f->f_sm);
        if (hb_lock_is_set()) hb_label(lrow, "PIN set", HB_C_OK, f->f_sm);
        else hb_button(lrow, "SET", HB_C_CYAN, lock_set_cb, NULL);
    }
    /* The build number belongs where a person looks for it, two presses from the launcher, on the page about
     * the device - and this card is the one place it costs no other information anything, because the card now
     * takes the height of what it holds. It is read from the macro: a typed version is a string that lies the
     * first time the firmware is bumped. */
    hb_kv_row(scol, "Firmware", HB_FW_VERSION, HB_C_TXT2);
    hb_kv_row(scol, "Profile", st->profile, HB_C_TXT);
    hb_kv_row(scol, "Device", st->device_id, HB_C_TXT);
    snprintf(b, sizeof(b), "%u s", (unsigned)st->uptime_s);
    hb_kv_row(scol, "Uptime", b, HB_C_TXT);
    // The storage row names what happened, not just yes/no: a volume that was
    // formatted as blank and one that was refused are different facts, and the
    // person needs the second one to know their evidence is not being written.
    {
        const hb_storage_state_t ss = hb_hal_storage_state();
        const bool ok = ss == HB_STORAGE_MOUNTED;
        hb_kv_row(scol, "Storage", hb_storage_state_name(ss),
                  ok ? HB_C_OK : (ss == HB_STORAGE_DAMAGED ? HB_C_DANGER : HB_C_WARN));
    }
    // Read the queue's own counters: a hardcoded zero here would be a stat with
    // no source, which is the defect this screen exists to avoid.
    snprintf(b, sizeof(b), "%lu of %lu", (unsigned long)hb_event_dropped(),
             (unsigned long)hb_event_published());
    hb_kv_row(scol, "Events dropped", b, hb_event_dropped() ? HB_C_WARN : HB_C_TXT);

    /* 11f: the capture path counts every frame it refused because it did not check out, and
     * hb_hal_capture_forgeries() was the only reader and nothing called it - so the tree counted
     * forgeries and told nobody, which looks like detection and is not. The row says what the
     * number counts rather than printing a bare integer: a frame refused as forged is a frame the
     * radio would not pass on, and the operator can see that nothing got through. */
    {
        uint32_t forged = hb_hal_capture_forgeries();
        /* Fixture: the harness cannot run a capture, so a frame of a nonzero count needs a hook. */
        const char *ff = getenv("HB_SETTINGS_FORGED");
        if (ff != NULL) forged = (uint32_t)strtoul(ff, NULL, 10);
        if (forged == 0) {
            hb_kv_row(scol, "Capture check", "no frame refused as forged", HB_C_TXT);
        } else {
            snprintf(b, sizeof(b), "%lu refused as forged", (unsigned long)forged);
            hb_kv_row(scol, "Capture check", b, HB_C_WARN);
        }
    }

    // A content-sized label grows to its text, not to its card: this string is
    // 478 px wide and the card is 291 px on a 320 px board, so it ran off the
    // panel and off the page. Wrapped inside the card it costs a second line and
    // stays readable at 170 px, which is the narrowest panel we ship (Q42).
    lv_obj_t *about = hb_card(parent, lv_pct(100), LV_SIZE_CONTENT, false);
    lv_obj_set_style_pad_all(about, 12, 0);
    lv_obj_t *ver = hb_label(about,
        "Qareen 1.0.0 - ESP32-S3 build - palette and layout per specification sections 12-13",
        HB_C_TXT2, f->f_xs);
    lv_obj_set_width(ver, lv_pct(100));
    lv_label_set_long_mode(ver, LV_LABEL_LONG_WRAP);
}
