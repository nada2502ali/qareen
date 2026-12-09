#include "hb_apps.h"
#include "hb_hal.h"
#include "hb_effect.h"
#include "hb_appbox.h"
#include <stdio.h>

/* GPIO, built on the app box. This is the small-options case on purpose: five
 * rows, two of them actions, no content region. Everything a person can do to
 * the pin is visible at once on every board, and nothing is a menu away. */

static lv_obj_t *s_box;
static int s_pin = 5;
static int s_level;

/* Roles, not numbers (N1). The board answers which pin a role is, or -1 when it
 * has no such thing, so there is no int here to go stale against a board's
 * wiring: {4,5,6,7} were the keyboard matrix on one board and the panel's reset,
 * chip select and data/command lines on another. */
static const hb_pin_role_t ROLES[] = { HB_ROLE_GPIO_A, HB_ROLE_GPIO_B, HB_ROLE_GPIO_C, HB_ROLE_GPIO_D };
#define ROLE_COUNT ((int)(sizeof ROLES / sizeof ROLES[0]))
static int s_role_i = -1;   // the role we hold, -1 when we hold none
/* The box keeps the pointer it is given, not a copy, so the strings it draws must
 * outlive this frame: two stack buffers here were read back as "@@WU" once the
 * frame was gone, and then as a wild pointer. */
static char s_pinval[24];
static char s_held[16];
static char s_why[96];

static void say(const char *text, uint32_t color)
{
    hb_appbox_set_footer(s_box, text, color);
}

/* The same, with a short form for the narrow panel: a sentence has to end, and
 * the box measures which of the two fits rather than cutting one to "...". */
static void say2(const char *wide, const char *narrow, uint32_t color)
{
    hb_appbox_footer2(s_box, wide, narrow, color);
}

static void set_level_text(void)
{
    char b[16];
    snprintf(b, sizeof(b), "%d", s_level);
    hb_appbox_set_value(s_box, "Level", b);
}

/* Take the next claimable role, giving back the one we hold. A refused claim
 * names its holder rather than showing a pin the board is already using. */
static bool claim_next(void)
{
    for (int step = 1; step <= ROLE_COUNT; step++) {
        const int i = (s_role_i + step + ROLE_COUNT) % ROLE_COUNT;
        int pin = -1;
        const hb_result_t r = hb_hal_pin_claim_role(ROLES[i], "gpio", &pin);
        if (r == HB_OK) {
            if (s_role_i >= 0) hb_hal_pin_release_role(ROLES[s_role_i], "gpio");
            s_role_i = i;
            s_pin = pin;
            return true;
        }
    }
    return false;
}

static void pin_cb(lv_event_t *e)
{
    (void)e;
    if (!claim_next()) {
        const char *holders[2] = { NULL };
        const int n = hb_hal_pin_claimed_list(NULL, holders, 2);
        snprintf(s_why, sizeof s_why, "No free pin: %.24s holds the rest.",
                 (n > 0 && holders[0]) ? holders[0] : "the board");
        say2(s_why, "No free pin", HB_C_WARN);
        return;
    }
    snprintf(s_pinval, sizeof s_pinval, "GPIO %d", s_pin);
    hb_appbox_set_value(s_box, "Pin", s_pinval);
    // The level shown belongs to the pin that was read, so changing the pin
    // clears it rather than leaving the previous pin's value on screen under a
    // new pin's name.
    s_level = 0;
    set_level_text();
    say2("Pin changed. Nothing read yet.", "Pin changed; not read", HB_C_TXT2);
}

/* The drive, as an effect body: the pin moves inside the gate rather than after
 * it. This used to call hb_hal_gpio_write() and then hb_effect_record(), which
 * wrote a record describing an action nothing had authorised - the effects table
 * said the drive was gated and the code recorded it as if it had been (Q41). */
static int s_pending;   // the level this press would drive, not yet shown

static hb_result_t body_drive(void *ctx, hb_effect_proof_t *p)
{
    (void)ctx;
    hb_hal_gpio_config(s_pin, true);
    hb_hal_gpio_write(s_pin, s_pending);
    // A drive that returned success is not a pin that moved. Read it back and
    // report what the pin actually says: evidence as an observation rather than a
    // return code.
    int back = -1;
    const bool read_ok = hb_hal_gpio_read(s_pin, &back) == HB_OK;
    char obs[48];
    snprintf(obs, sizeof(obs), "pin=%d wrote=%d read=%d", s_pin, s_pending ? 1 : 0, back);
    hb_effect_proof_set(p, read_ok && back == (s_pending ? 1 : 0), "read-back", obs);
    return read_ok ? HB_OK : HB_ERR_NO_HW;
}

static void drive_cb(lv_event_t *e)
{
    (void)e;
    /* The level flips only if the gate allowed the drive. It used to flip first and
     * be written to the row before the refusal branch, so a refused drive showed
     * "Level 1" beside a REFUSED chip on a pin that was never driven (Q80). */
    s_pending = s_level ? 0 : 1;
    hb_gate_decision_t d = HB_GATE_ALLOW;
    const hb_result_t r = hb_effect_run_gated(HB_EFFECT_GPIO_DRIVE, 0, HB_AUTH_SCOPE_TOKEN, "gpio", body_drive, NULL, &d);
    if (d != HB_GATE_ALLOW) {
        say(hb_gate_decision_name(d), HB_C_WARN);
        hb_appbox_set_state(s_box, "REFUSED", HB_C_WARN);
        return;
    }
    /* The gate allowed it, so the intent is committed: s_level is what this press
     * meant, and the row shows it. When the read-back disagrees the footer is where
     * the evidence goes ("Driven, but the pin did not read back") - s_level is intent,
     * the footer carries what the pin actually said. Do not "fix" this by refusing to
     * update the row: the drive did happen, and a row that pretends otherwise hides it. */
    s_level = s_pending;
    set_level_text();
    char b[64];
    snprintf(b, sizeof(b), "GPIO %d driven %s", s_pin, s_level ? "high" : "low");
    say(r == HB_OK ? b : "Driven, but the pin did not read back",
        r == HB_OK ? HB_C_OK : HB_C_WARN);
    hb_appbox_set_state(s_box, "DRIVEN", HB_C_OK);
}

static void read_cb(lv_event_t *e)
{
    (void)e;
    int lvl = 0;
    /* The return value used to be discarded and lvl was assigned whatever the HAL left
     * in it, so a read that failed was shown as a level: the fake HAL returns -1 for a
     * refused read, so the row read "GPIO 5 reads -1" - a number that is not a pin level -
     * with the state chip reading READ. (0 was only what appeared when the HAL left the
     * value untouched; the defect is the row printing a level for a read that did not
     * happen.) The Sensors app says "read failed" in red for the same case, and this is
     * the same fact (Q81). */
    if (s_pin < 0 || hb_hal_gpio_config(s_pin, false) != HB_OK) {
        say2("No pin to read: this board exposes none.", "No pin", HB_C_WARN);
        hb_appbox_set_state(s_box, "NO PIN", HB_C_WARN);
        return;
    }
    const hb_result_t rr = hb_hal_gpio_read(s_pin, &lvl);
    if (rr != HB_OK) {
        say2("Read failed: the pin did not answer.", "read failed", HB_C_DANGER);
        hb_appbox_set_state(s_box, "FAILED", HB_C_DANGER);
        return;
    }
    s_level = lvl;
    set_level_text();
    char b[64];
    snprintf(b, sizeof(b), "GPIO %d reads %d", s_pin, lvl);
    say(b, HB_C_TXT);
    hb_appbox_set_state(s_box, "READ", HB_C_TXT);
}

static lv_obj_t *view(lv_obj_t *parent)
{
    s_box = hb_appbox_begin(parent, "LOCAL", "gpio");

    /* A board with no claimable pin says so, and names what holds the pins it
     * does have: on a cyberdeck that is the difference between a dead feature and
     * a feature the reader can understand. */
    s_role_i = -1;
    s_pin = -1;
    if (!claim_next()) {
        int pins[8] = { 0 };
        const char *own[8] = { NULL };
        const int n = hb_hal_pin_claimed_list(pins, own, 8);
        snprintf(s_pinval, sizeof s_pinval, "none free");
        /* The holder's name is copied into this frame's own buffer: an option
         * holds a pointer, and a pointer into the pin table is one more thing the
         * box has to still be able to read when it draws. */
        snprintf(s_held, sizeof s_held, "%s", own[0] ? own[0] : "the board");
        /* The same six rows as the working page, with the pin named as absent.
         * A different shape here would be a second layout to keep correct, and the
         * box is built for one shape. */
        const hb_opt_t none[] = {
            { "Pin",       "none free", HB_OPT_READOUT, NULL, NULL },
            { "Held by",   s_held,      HB_OPT_READOUT, NULL, NULL },
            { "Direction", "locked", HB_OPT_READOUT, NULL, NULL },
            { "Pull",      "locked", HB_OPT_LOCKED,  NULL, NULL },
            { "Drive",     "locked", HB_OPT_LOCKED,  NULL, NULL },
            { "Read",      "locked", HB_OPT_LOCKED,  NULL, NULL },
        };
        hb_appbox_options(s_box, none, (uint8_t)(sizeof none / sizeof none[0]));
        hb_appbox_set_state(s_box, "NO PIN", HB_C_WARN);
        snprintf(s_why, sizeof s_why, "No free pin: %.24s and %d others belong to the board.",
                 own[0] ? own[0] : "the header", n > 1 ? n - 1 : 0);
        say2("No free pin on this board.", "No free pin", HB_C_WARN);
        return s_box;
    }
    snprintf(s_pinval, sizeof s_pinval, "GPIO %d", s_pin);

    const hb_opt_t opts[] = {
        { "Pin",       s_pinval,            HB_OPT_CHOICE,  pin_cb,  NULL },
        { "Direction", "action",           HB_OPT_READOUT, NULL,    NULL },
        { "Pull",      "locked",       HB_OPT_LOCKED,  NULL,    NULL },
        { "Level",     "0",                   HB_OPT_READOUT, NULL,    NULL },
        { "Drive",     "toggle",              HB_OPT_ACTION,  drive_cb, NULL },
        { "Read",      "sample",              HB_OPT_ACTION,  read_cb,  NULL },
    };
    hb_appbox_options(s_box, opts, (uint8_t)(sizeof opts / sizeof opts[0]));
    hb_appbox_set_state(s_box, "IDLE", HB_C_TXT2);
    say2("Idle: nothing driven, nothing read.", "Idle; nothing driven", HB_C_TXT2);
    return s_box;
}

static void stop(void)
{
    // Leaving the app must not leave a pin driven by a screen that is gone, and
    // must not keep a claim the next app cannot see the owner of.
    if (s_pin >= 0) hb_hal_gpio_config(s_pin, false);
    if (s_role_i >= 0) hb_hal_pin_release_role(ROLES[s_role_i], "gpio");
    s_role_i = -1;
    s_pin = -1;
    s_box = NULL;
}

static const hb_app_t APP = {
    .id = "gpio", .name = "GPIO", .summary = "Pin control and readback",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_GPIO, .icon = "gpio",
    .stop = stop, .view = view,
};

void hb_app_gpio_register(void) { hb_app_register(&APP); }
