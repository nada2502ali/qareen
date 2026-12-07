#include "hb_hal.h"
#include "hb_board_profile.h"
#include "hb_log.h"
#include "driver/gpio.h"
#include <string.h>

// Encoder and switch. The only thing this file decides is what the person did;
// nothing here knows about screens. Polled at the indev rate (about 50 Hz), so
// the debounce counters are in polls, not milliseconds.
//
// Quadrature decoding uses the standard 16-entry table indexed by the previous
// and current A/B pair. A detent is four quarter-steps, which is what the
// mechanical encoders on these boards produce; a different part changes
// ENC_STEPS_PER_DETENT and nothing else.

#define ENC_STEPS_PER_DETENT 4
#define KEY_DEBOUNCE_POLLS   3

static const int8_t ENC_TABLE[16] = {
     0, -1,  1,  0,
     1,  0,  0, -1,
    -1,  0,  0,  1,
     0,  1, -1,  0,
};

static bool s_ready, s_present;
static int s_a = -1, s_b = -1, s_key = -1;
static uint8_t s_prev_ab;
static int8_t s_accum;
static bool s_key_stable, s_key_raw;
static uint8_t s_key_count;

static int read_pin(int pin)
{
    return pin >= 0 ? gpio_get_level((gpio_num_t)pin) : 0;
}

void hb_hal_input_init(void)
{
    if (s_ready) return;
    s_ready = true;
    const hb_board_profile_t *p = hb_profile_active();
    if (!p || p->input == HB_INPUT_NONE) {
        s_present = false;
        HB_LOGI("input", "no control surface on this profile");
        return;
    }
    if (p->input == HB_INPUT_ENCODER || p->input == HB_INPUT_TRACKBALL) {
        s_a = p->in_a;
        s_b = p->in_b;
        s_key = p->in_key;
        gpio_config_t c = {
            .pin_bit_mask = 0,
            .mode = GPIO_MODE_INPUT,
            .pull_up_en = GPIO_PULLUP_ENABLE,
            .pull_down_en = GPIO_PULLDOWN_DISABLE,
            .intr_type = GPIO_INTR_DISABLE,
        };
        if (s_a >= 0) c.pin_bit_mask |= 1ULL << s_a;
        if (s_b >= 0) c.pin_bit_mask |= 1ULL << s_b;
        if (s_key >= 0) c.pin_bit_mask |= 1ULL << s_key;
        if (c.pin_bit_mask) gpio_config(&c);
        s_prev_ab = (uint8_t)((read_pin(s_a) << 1) | read_pin(s_b));
        s_key_stable = s_key_raw = (s_key >= 0) ? !read_pin(s_key) : false;
        s_present = true;
        HB_LOGI("input", "%s on A=%d B=%d key=%d",
                p->input == HB_INPUT_ENCODER ? "encoder" : "trackball", s_a, s_b, s_key);
        return;
    }
    // A keyboard or a matrix keypad needs its own driver; until one exists the
    // board reports no input rather than a surface that never fires.
    s_present = false;
    HB_LOGW("input", "input kind %d has no driver in this build", (int)p->input);
}

bool hb_hal_input_present(void)
{
    if (!s_ready) hb_hal_input_init();
    return s_present;
}

void hb_hal_input_poll(hb_input_state_t *out)
{
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!s_ready) hb_hal_input_init();
    if (!s_present) return;

    uint8_t ab = (uint8_t)((read_pin(s_a) << 1) | read_pin(s_b));
    if (ab != s_prev_ab) {
        s_accum = (int8_t)(s_accum + ENC_TABLE[(s_prev_ab << 2) | ab]);
        s_prev_ab = ab;
        while (s_accum >= ENC_STEPS_PER_DETENT) { out->ticks++; s_accum -= ENC_STEPS_PER_DETENT; }
        while (s_accum <= -ENC_STEPS_PER_DETENT) { out->ticks--; s_accum += ENC_STEPS_PER_DETENT; }
    }

    if (s_key >= 0) {
        // Active low with the pull-up on: a pressed switch reads 0.
        bool raw = !read_pin(s_key);
        if (raw != s_key_raw) { s_key_raw = raw; s_key_count = 0; }
        else if (s_key_count < KEY_DEBOUNCE_POLLS) s_key_count++;
        if (s_key_count >= KEY_DEBOUNCE_POLLS && raw != s_key_stable) {
            s_key_stable = raw;
            if (raw) { out->pressed_edge = true; out->key = HB_KEY_PRESS; }
            else out->released_edge = true;
        }
        out->pressed = s_key_stable;
    }
}
