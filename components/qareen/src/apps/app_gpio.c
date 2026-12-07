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

static const int PINS[] = { 4, 5, 6, 7 };
#define PIN_COUNT ((int)(sizeof PINS / sizeof PINS[0]))
static int s_pin_i = 1;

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

static void pin_cb(lv_event_t *e)
{
    (void)e;
    s_pin_i = (s_pin_i + 1) % PIN_COUNT;
    s_pin = PINS[s_pin_i];
    char b[24];
    snprintf(b, sizeof(b), "GPIO %d", s_pin);
    hb_appbox_set_value(s_box, "Pin", b);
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
static hb_result_t body_drive(void *ctx, hb_effect_proof_t *p)
{
    (void)ctx;
    hb_hal_gpio_config(s_pin, true);
    hb_hal_gpio_write(s_pin, s_level);
    // A drive that returned success is not a pin that moved. Read it back and
    // report what the pin actually says: evidence as an observation rather than a
    // return code.
    int back = -1;
    const bool read_ok = hb_hal_gpio_read(s_pin, &back) == HB_OK;
    char obs[48];
    snprintf(obs, sizeof(obs), "pin=%d wrote=%d read=%d", s_pin, s_level ? 1 : 0, back);
    hb_effect_proof_set(p, read_ok && back == (s_level ? 1 : 0), "read-back", obs);
    return read_ok ? HB_OK : HB_ERR_NO_HW;
}

static void drive_cb(lv_event_t *e)
{
    (void)e;
    s_level = !s_level;
    hb_gate_decision_t d = HB_GATE_ALLOW;
    const hb_result_t r = hb_effect_run_gated(HB_EFFECT_GPIO_DRIVE, 0, "gpio", body_drive, NULL, &d);
    set_level_text();
    if (d != HB_GATE_ALLOW) {
        say(hb_gate_decision_name(d), HB_C_WARN);
        hb_appbox_set_state(s_box, "REFUSED", HB_C_WARN);
        return;
    }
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
    hb_hal_gpio_config(s_pin, false);
    hb_hal_gpio_read(s_pin, &lvl);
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

    const hb_opt_t opts[] = {
        { "Pin",       "GPIO 5",              HB_OPT_CHOICE,  pin_cb,  NULL },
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
    // Leaving the app must not leave a pin driven by a screen that is gone.
    hb_hal_gpio_config(s_pin, false);
    s_box = NULL;
}

static const hb_app_t APP = {
    .id = "gpio", .name = "GPIO", .summary = "Pin control and readback",
    .cat = HB_CAT_LAB, .perms = HB_PERM_HW_GPIO, .icon = "gpio",
    .stop = stop, .view = view,
};

void hb_app_gpio_register(void) { hb_app_register(&APP); }
