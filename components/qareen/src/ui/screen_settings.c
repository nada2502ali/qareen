#include "hb_screens.h"
#include "hb_toolkit.h"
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
#include "hb_build.h"   /* the commit this image was compiled from: the version line reads it */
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
/* Q834: the refusal sentence, kept here so the pinned strip and the six-second expiry read one string. The gate's
 * decision name is already a sentence beginning "refused:", so it is not given a second one on the way out. */
static char s_refuse[128];
/* Q834: the short form, for a panel where the long sentence would take a third of the glass. */
static char s_refuse_short[96];
/* Q834: when the sentence stops being news - six seconds, or the next tap that works. */
static uint32_t s_refuse_until;
static void run_gated(const char *source, hb_effect_body_fn body)
{
    hb_gate_decision_t d = HB_GATE_ALLOW;
    const hb_result_t r = hb_effect_run_gated(HB_EFFECT_CONSOLE_WRITE, 0, HB_AUTH_NONE, source, body, NULL, &d);
    if (d != HB_GATE_ALLOW) {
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
/* The harness presses one of the two switches through the callback the page wires, so a frame of the refusal comes
 * from the page's own path rather than from a variable set behind it. */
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

/* ---- Q715: the page on the sheet's template ---------------------------------------------------------------
 *
 * The sheet draws this page with the shared head, a list of rows and the shared footer. The page that was here drew the
 * old application box: its own title, cards, and a footer made of buttons. The rows are now the sheet's rows - the name,
 * the line under it and the value against the right edge - and the chrome is the template's, so this page cannot drift
 * from the other pages the sheet draws.
 *
 * What the page says is the tree's, not the drawing's. The drawing lists six preferences; five of them (country, buzzer,
 * brightness, sleep) have nothing behind them in this firmware - there is no country source, no band table, no buzzer, no
 * brightness level and no idle timer - so the page does not print a row for a control that does not exist. The two the
 * tree does have, the console PIN and the log ring, are here. The rest of the page is what the device actually holds:
 * the permission mask, the management surface, and the system facts.
 *
 * Q707: the page's rows leave the input ring when the page is hidden. They used to be added at build and never taken out,
 * so the ring on the launcher held nine objects nobody could see and a press could land on one of them. The build adds a
 * row to the ring only while the page is up (s_in_group), and page_show() calls the pair below on every transition.
 */
static lv_obj_t *s_focus[24];
static int s_focus_n;
static bool s_in_group;

static void remember(lv_obj_t *row)
{
    if (s_focus_n < (int)(sizeof s_focus / sizeof s_focus[0])) s_focus[s_focus_n++] = row;
    lv_group_t *g = hb_ui_group();
    if (g && s_in_group) lv_group_add_obj(g, row);
}

void hb_settings_group_enter(void)
{
    if (s_in_group) return;
    s_in_group = true;
    lv_group_t *g = hb_ui_group();
    if (!g) return;
    for (int i = 0; i < s_focus_n; i++)
        if (s_focus[i] && lv_obj_is_valid(s_focus[i])) lv_group_add_obj(g, s_focus[i]);
}

void hb_settings_group_leave(void)
{
    if (!s_in_group) return;
    s_in_group = false;
    lv_group_t *g = hb_ui_group();
    if (!g) return;
    for (int i = 0; i < s_focus_n; i++)
        if (s_focus[i] && lv_obj_is_valid(s_focus[i])) lv_group_remove_obj(s_focus[i]);
}

static void perm_switch_cb(lv_event_t *e)
{
    uint32_t bit = (uint32_t)(uintptr_t)lv_event_get_user_data(e);
    if (hb_perm_check(bit)) hb_perm_revoke(bit);
    else hb_perm_grant(bit);
    hb_log_write(HB_LOG_INFO, "settings", "permission 0x%x now %s", (unsigned)bit,
                 hb_perm_check(bit) ? "granted" : "revoked");
}

void hb_screen_settings_build(lv_obj_t *parent)
{
    const hb_sys_state_t *st = hb_sys_state();
    char b[48];
    s_focus_n = 0;

    hb_sheet_page_t pg;
    /* D146: the notice is built before the page so the page can give it a row, and the row is the band's own height
     * rather than a constant that has to keep agreeing with it. A page with nothing to say reserves nothing. */
    {
        const bool has_notice0 = s_refuse[0] != 0;
        hb_ui_settings_notice(has_notice0 ? s_refuse : NULL, (s_refuse_short[0] ? s_refuse_short : NULL));
        hb_sheet_page_reserve(hb_ui_settings_notice_height());
    }
    hb_sheet_page_begin(&pg, parent, "QAREEN > SYSTEM > SETTINGS", "SETTINGS", NULL);
    lv_obj_t *body = pg.body;
    /* Q834: the refusal is the pinned strip above the scroller, so it is on the glass wherever the page has been
     * scrolled to, and it does not push the page down. */

    /* The two preferences the tree can back. The console PIN is the lock the whole device already uses; the log ring is
     * a fixed 160 entries, which is the fact the row prints. */
    {
        /* Q314: the row carries the door. It read "no PIN" with nothing to tap once, and the SET PIN screen existed,
         * was drawn and was swept while no person could reach it. The value is the tree's own words for the lock's
         * state, and the press is a SET that opens the pad. */
        const bool pinset = hb_lock_is_set();
        lv_obj_t *r = hb_sheet_row(body, "CONSOLE PIN", "4 digits, on device", pinset ? "PIN set" : "SET",
                                   pinset ? HB_C_OK : HB_C_CYAN, !pinset);
        if (!pinset) {
            lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
            lv_obj_add_event_cb(r, lock_set_cb, LV_EVENT_CLICKED, NULL);
            remember(r);
        }
    }
    {
        /* Q314: the storage row names what happened, not just yes/no, and this one names the ring's own size from the
         * macro rather than a typed number. */
        snprintf(b, sizeof b, "The log ring, %d entries", HB_LOG_RING);
        hb_sheet_row(body, "HOW MUCH IS KEPT", b, NULL, HB_C_TXT2, false);
    }
    {
        lv_obj_t *r = hb_sheet_row(body, "CAPABILITIES", "What this device claims, row by row", "OPEN", HB_C_BLUE, true);
        lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(r, caps_open_cb, LV_EVENT_CLICKED, NULL);
        remember(r);
    }

    hb_sheet_section(body, "PERMISSIONS");
    {
        /* Q423: one mask for the whole device. A person granting GPIO should not have to find this out from the gate's
         * source, so the page says it where the bits are. */
        lv_obj_t *w = hb_label(body, "One mask for the whole device: a grant here applies to every application that "
                                     "asks for it.", HB_C_WARN, hb_font_for_cell(5));
        lv_label_set_long_mode(w, LV_LABEL_LONG_WRAP);
        lv_obj_set_width(w, lv_pct(100));
        lv_obj_set_style_pad_left(w, 2, 0);
        lv_obj_set_style_pad_bottom(w, 2, 0);
    }
    static const uint32_t BITS[] = {
        /* N1: HB_PERM_NET_CONFIG is the bit the Wi-Fi join and the access point ask for, and it was in neither
         * this list nor any console command - so the gate's own sentence, "grant it in Settings > Permissions",
         * pointed at a page with no such row and the two features were unreachable for the life of the device. */
        HB_PERM_NET_READ, HB_PERM_NET_CONFIG, HB_PERM_STORAGE_W, HB_PERM_HW_GPIO, HB_PERM_HW_NFC, HB_PERM_RF_TX,
        HB_PERM_SYS_ADMIN,
    };
    for (size_t i = 0; i < sizeof BITS / sizeof BITS[0]; i++) {
        lv_obj_t *r = hb_sheet_row_switch(body, hb_perm_name(BITS[i]), NULL, hb_perm_check(BITS[i]),
                                          perm_switch_cb, (void *)(uintptr_t)BITS[i]);
        remember(r);
    }

    hb_sheet_section(body, "MANAGEMENT");
    {
        lv_obj_t *r = hb_sheet_row_switch(body, "Access point", "Off by default", hb_netmgr_ap_running(), ap_toggle, NULL);
        remember(r);
    }
    {
        lv_obj_t *r = hb_sheet_row_switch(body, "File transfer", "Off by default", hb_netmgr_xfer_enabled(), xfer_toggle, NULL);
        remember(r);
    }
    if (hb_netmgr_ap_running()) {
        hb_sheet_row(body, "SSID", NULL, hb_netmgr_ap_ssid(), HB_C_TXT, false);
        hb_sheet_row(body, "Pass", NULL, hb_netmgr_ap_pass(), HB_C_TXT, false);
        hb_sheet_row(body, "Token", NULL, token_row_text(), HB_C_TXT, false);
        lv_obj_t *r = hb_sheet_row(body, "Management token", "Per device, permanent", s_token_shown ? "HIDE" : "REVEAL",
                                   HB_C_WARN, true);
        lv_obj_add_flag(r, LV_OBJ_FLAG_CLICKABLE);
        lv_obj_add_event_cb(r, token_reveal_cb, LV_EVENT_CLICKED, NULL);
        remember(r);
    } else {
        hb_sheet_row(body, "State", NULL, "off: nothing listens", HB_C_TXT2, false);
    }

    hb_sheet_section(body, "SYSTEM");
    hb_sheet_row(body, "Board", NULL, st->board, HB_C_TXT, false);
    hb_sheet_row(body, "Control", NULL, input_model_name((hb_input_kind_t)st->input_kind), HB_C_TXT, false);
    hb_sheet_row(body, "Gestures", NULL, input_gestures((hb_input_kind_t)st->input_kind), HB_C_TXT2, false);
    hb_sheet_row(body, "Pointer", NULL, "none: no touch panel", HB_C_TXT2, false);
    /* Q268: the row asks the same function the strip asks, so two surfaces cannot give one frame two answers. */
    hb_sheet_row(body, "Clock", NULL, hb_sys_time_str(), st->clock_set ? HB_C_TXT : HB_C_DISABLED, false);
    hb_sheet_row(body, "Time source", NULL, st->clock_src, st->clock_set ? HB_C_TXT2 : HB_C_WARN, false);
    snprintf(b, sizeof b, "%lu KB", (unsigned long)st->heap_low_kb);
    hb_sheet_row(body, "Heap low", NULL, b, st->heap_low_kb < 40 ? HB_C_WARN : HB_C_TXT2, false);
    if (st->psram_total_kb) snprintf(b, sizeof b, "%lu KB", (unsigned long)st->psram_total_kb);
    else snprintf(b, sizeof b, "absent");
    hb_sheet_row(body, "PSRAM", NULL, b, st->psram_total_kb ? HB_C_TXT2 : HB_C_WARN, false);
    hb_sheet_row(body, "Firmware", NULL, HB_FW_VERSION, HB_C_TXT2, false);
    hb_sheet_row(body, "Profile", NULL, st->profile, HB_C_TXT, false);
    hb_sheet_row(body, "Device", NULL, st->device_id, HB_C_TXT, false);
    snprintf(b, sizeof b, "%u s", (unsigned)st->uptime_s);
    hb_sheet_row(body, "Uptime", NULL, b, HB_C_TXT, false);
    {
        const hb_storage_state_t ss = hb_hal_storage_state();
        const bool ok = ss == HB_STORAGE_MOUNTED;
        hb_sheet_row(body, "Storage", NULL, hb_storage_state_name(ss),
                     ok ? HB_C_OK : (ss == HB_STORAGE_DAMAGED ? HB_C_DANGER : HB_C_WARN), false);
    }
    snprintf(b, sizeof b, "%lu of %lu", (unsigned long)hb_event_dropped(), (unsigned long)hb_event_published());
    hb_sheet_row(body, "Events dropped", NULL, b, hb_event_dropped() ? HB_C_WARN : HB_C_TXT, false);
    {
        uint32_t forged = hb_hal_capture_forgeries();
        const char *ff = getenv("HB_SETTINGS_FORGED");
        if (ff != NULL) forged = (uint32_t)strtoul(ff, NULL, 10);
        if (forged == 0) {
            hb_sheet_row(body, "Capture check", NULL, "no frame refused as forged", HB_C_TXT, false);
        } else {
            snprintf(b, sizeof b, "%lu refused as forged", (unsigned long)forged);
            hb_sheet_row(body, "Capture check", NULL, b, HB_C_WARN, false);
        }
    }

    /* The build number's page is this one, and the sentence that says what the build is sits at the foot of it. */
    {
        /* The version line is the build's, not a number typed into the screen. It read
         * "Qareen 1.0.0" while the flasher page had just written 0.6.1, so the first screen a
         * new owner opened contradicted the page they flashed from - the same defect as a
         * manifest naming a commit nobody can fetch. HB_BUILD_COMMIT is what this binary was
         * compiled from, which is the one version fact the image carries. */
        char vers[160];
        /* The release when the build knows it, the commit when it does not, and the word for a
         * build nobody tagged. A device showing a bare hash is honest and unhelpful; a device
         * showing "1.0.0" because someone typed it is the defect this line was. */
        char build_ver[80];
#ifdef HB_HOST_BUILD
        /* A frame's baseline cannot hold a string that changes with every commit, and this sentence contains the
         * commit. So the harness may substitute one for the render - HB_FAKE_VERSION, in the same family as
         * HB_FAKE_APS - and the frame record says the string was substituted, so the frame proves the sentence is
         * drawn whole and says nothing about which version shipped. The device has no such variable. */
        const char *fake_ver = getenv("HB_FAKE_VERSION");
#else
        const char *fake_ver = NULL;
#endif
        if (fake_ver != NULL && fake_ver[0])
            snprintf(build_ver, sizeof build_ver, "%s", fake_ver);
        else if (HB_BUILD_VERSION[0])
            /* The build's own stamp already names the tag and the commit it was cut from, so it is shown as it is
             * rather than printing a second hash beside it. */
            snprintf(build_ver, sizeof build_ver, "%s%s", HB_BUILD_VERSION, HB_BUILD_DIRTY ? "-dirty" : "");
        else
            snprintf(build_ver, sizeof build_ver, "local build (%.7s%s)", HB_BUILD_COMMIT,
                     HB_BUILD_DIRTY ? "-dirty" : "");
        snprintf(vers, sizeof vers,
                 "Qareen %s - ESP32-S3 build - palette and layout per specification sections 12-13",
                 build_ver);
        lv_obj_t *ver = hb_label(body, vers, HB_C_TXT2, hb_font_for_cell(7));
        lv_obj_set_width(ver, lv_pct(100));
        lv_label_set_long_mode(ver, LV_LABEL_LONG_WRAP);
        lv_obj_set_style_pad_left(ver, 2, 0);
        lv_obj_set_style_pad_top(ver, 4, 0);
    }

    const char *acts[3] = { hb_sheet_back_word(), "PRESS SET", hb_sheet_turn_word() };
    const uint32_t cols[3] = { HB_C_TXT2, HB_C_BLUE, HB_C_TXT2 };
    hb_sheet_page_foot(&pg, acts, cols, 3);
    /* Q834: the notice gets its own band, reserved whether or not it says anything - an empty band when there is
     * nothing to say - so a refusal never lands on the page the person is reading and the body never jumps by a row
     * when one appears. The band is taken out of the body after the foot has measured it, because the foot's own
     * height comes from the children the body holds. */
    {
        /* The band is the height the long sentence needs where the panel has the room for it, and one line where it
         * does not: a band sized for a 320 px panel would be a third of a 135 px one. */
        /* D144: no reserved band. A band that exists whether or not it has anything to say is a tax every page pays
         * for a feature most pages are not using - on the 135 px panel it was 26 px of a 121 px page, thirteen times the
         * body it left behind. The band is taken out of the body only when there is a notice, and on a panel under
         * 200 px tall it is one line rather than 26 px. */
        const bool has_notice = s_refuse[0] != 0;
        /* D145: the band is the face the notice draws plus its padding, measured from that face, not a constant chosen
         * on a panel-size rule. The constant left the sentence clipped by the band on the 135 px panel - an orange strip
         * with a word in it that reads as a designed banner rather than as a defect. */
        /* D146: the body gives up the band's own height, read from the band after it is built - not a sum that has to
         * keep agreeing with the padding and the face the band draws with. */
        /* D146: the row was taken by the page, so there is nothing to take out of the body here - the body already
         * starts where the band's row ends and its height is still whole rows. The band is placed in its row. */
        hb_ui_settings_notice_at(body, has_notice ? s_refuse : NULL, (s_refuse_short[0] ? s_refuse_short : NULL),
                                 hb_ui_settings_notice_height());
    }
}
