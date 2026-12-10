// The T-Deck keyboard protocol below (I2C 0x55, a one-byte read where 0 means no key,
// 0x01/0x02 for backlight levels) was read from LilyGo's T-Deck example
// examples/Keyboard_T_Deck_Master/Keyboard_T_Deck_Master.ino, Xinyuan-LilyGO/T-Deck,
// MIT, 2023-05-30. The code here is ours; the protocol is theirs.
#include "hb_hal.h"
#include "hb_board_profile.h"
#include "hb_hal_input_serial.h"
#include "../src/core/hb_log.h"
#include "driver/gpio.h"
#include "driver/i2c.h"
#include "esp_rom_sys.h"
#include "hb_board_pins.h"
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

// --- the Cardputer keyboard -------------------------------------------------
// A 74HC138 decoder selects one of eight lines; the seven lines the decoder drives
// are read back, and a pressed key shorts the selected line to its own. 8 x 7 = the
// 56 keys the board has. The layout below is data, not code: which key sits at
// which (row, column). Source: M5Cardputer's Keyboard.h value map and X/Y chart
// (MIT, read 2026-12-07); the wiring it describes is the one the board's own pin
// map documents, and the manifest carries the pins.
//
// The chart is why a column is not simply j: outputs 0-3 read the even columns of
// rows 0-3 and outputs 4-7 the odd columns, so x comes from a table and y from
// (i > 3 ? i - 4 : i). Getting that wrong transposes the keyboard, which is a
// defect a person sees as "the wrong letter appeared", not as a broken key.
typedef struct { char first, second; } hb_kb_key_t;

#define KB_OUT_N 8
#define KB_IN_N  7

static const uint8_t KB_X_EVEN[KB_IN_N] = { 0, 2, 4, 6, 8, 10, 12 };
static const uint8_t KB_X_ODD[KB_IN_N]  = { 1, 3, 5, 7, 9, 11, 13 };

// Sentinels for the keys that are not characters.
#define KB_BACKSPACE '\b'
#define KB_ENTER     '\n'
#define KB_TAB       '\t'
#define KB_SHIFT     '\x01'
#define KB_OTHER     '\x02'   // ctrl, opt, alt, fn: held, not typed
#define KB_SHIFT_CELL 29       // row 2, column 1: where the map above puts shift

static const hb_kb_key_t KB_MAP[4][14] = {
    { {'`','~'}, {'1','!'}, {'2','@'}, {'3','#'}, {'4','$'}, {'5','%'}, {'6','^'},
      {'7','&'}, {'8','*'}, {'9','('}, {'0',')'}, {'-','_'}, {'=','+'}, {KB_BACKSPACE,KB_BACKSPACE} },
    { {KB_TAB,KB_TAB}, {'q','Q'}, {'w','W'}, {'e','E'}, {'r','R'}, {'t','T'}, {'y','Y'},
      {'u','U'}, {'i','I'}, {'o','O'}, {'p','P'}, {'[','{'}, {']','}'}, {'\\','|'} },
    { {KB_OTHER,KB_OTHER}, {KB_SHIFT,KB_SHIFT}, {'a','A'}, {'s','S'}, {'d','D'}, {'f','F'}, {'g','G'},
      {'h','H'}, {'j','J'}, {'k','K'}, {'l','L'}, {';',':'}, {'\'','"'}, {KB_ENTER,KB_ENTER} },
    { {KB_OTHER,KB_OTHER}, {KB_OTHER,KB_OTHER}, {KB_OTHER,KB_OTHER}, {'z','Z'}, {'x','X'}, {'c','C'}, {'v','V'},
      {'b','B'}, {'n','N'}, {'m','M'}, {',','<'}, {'.','>'}, {'/','?'}, {' ',' '} },
};

static bool s_kb_ready;
static bool s_kb_i2c;           // the T-Deck's keyboard MCU, a client of the shared bus
static uint8_t s_kb_addr;
static int s_kb_sel[3];
static int s_kb_in[KB_IN_N];
static int s_kb_last = -1;       // last cell seen down, -1 for none
static bool s_kb_shift;

static bool s_ready, s_present;
static bool s_serial;   /* the manifest declared the serial surface, so the three functions route to the reader */
static int s_a = -1, s_b = -1, s_key = -1;
static int s_user_key = -1;
static bool s_uk_raw, s_uk_stable;
static uint8_t s_uk_count;
static uint8_t s_prev_ab;
static int8_t s_accum;
static bool s_key_stable, s_key_raw;
static uint8_t s_key_count;

static int read_pin(int pin)
{
    return pin >= 0 ? gpio_get_level((gpio_num_t)pin) : 0;
}

static void kb_init(const hb_board_profile_t *p)
{
    if (!p || p->kb_sel_n < 1 || p->kb_in_n < 1) return;
    uint64_t sel_mask = 0, in_mask = 0;
    for (int i = 0; i < 3; i++) {
        s_kb_sel[i] = i < p->kb_sel_n ? p->kb_sel[i] : -1;
        if (s_kb_sel[i] >= 0) sel_mask |= 1ULL << s_kb_sel[i];
    }
    for (int j = 0; j < KB_IN_N; j++) {
        s_kb_in[j] = j < p->kb_in_n ? p->kb_in[j] : -1;
        if (s_kb_in[j] >= 0) in_mask |= 1ULL << s_kb_in[j];
    }
    if (!sel_mask || !in_mask) return;
    gpio_config_t so = {
        .pin_bit_mask = sel_mask,
        .mode = GPIO_MODE_OUTPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&so);
    gpio_config_t si = {
        .pin_bit_mask = in_mask,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    gpio_config(&si);
    s_kb_ready = true;
    HB_LOGI("input", "keyboard matrix: %d select lines, %d read lines, 56 keys",
            (int)p->kb_sel_n, (int)p->kb_in_n);
}

/* One pass over the matrix, one bit per key, in row-major order (row * 14 + column).
 * The decoder needs a moment after the select lines change: reading in the same
 * instant as the select is a race the part does not promise, and a race here shows
 * up as a key that works when it feels like it. */
static uint64_t kb_scan(void)
{
    uint64_t down = 0;
    for (int i = 0; i < KB_OUT_N; i++) {
        for (int b = 0; b < 3; b++)
            if (s_kb_sel[b] >= 0) gpio_set_level((gpio_num_t)s_kb_sel[b], (i >> b) & 1);
        esp_rom_delay_us(20);
        for (int j = 0; j < KB_IN_N; j++) {
            if (s_kb_in[j] < 0) continue;
            if (gpio_get_level((gpio_num_t)s_kb_in[j]) == 0) {   // active low
                const int y = (i > 3) ? i - 4 : i;
                const int x = (i > 3) ? KB_X_ODD[j] : KB_X_EVEN[j];
                down |= 1ULL << (y * 14 + x);
            }
        }
    }
    return down;
}

/* Which key the person meant when more than one is down. A modifier is held, not
 * typed: while shift is down the letter under the other finger is the key. Taking
 * the lowest cell instead would swallow the letter and type it only after shift
 * came back up, which is the classic "my keyboard is one key behind" defect. */
static int kb_pick(uint64_t down)
{
    for (int cell = 0; cell < 56; cell++) {
        if (!((down >> cell) & 1ULL)) continue;
        const char c = KB_MAP[cell / 14][cell % 14].first;
        if (c == KB_SHIFT || c == KB_OTHER) continue;
        return cell;
    }
    return -1;
}

/* What the person did with the key that just went down, as the UI's vocabulary.
 * Tab moves forward and shift-tab back, because this keyboard has no arrow keys at
 * all: its 56 keys are digits, letters, punctuation, tab, enter, backspace and four
 * modifiers. D98 is amended for that. */
static void kb_emit(int cell, hb_input_state_t *out)
{
    const int y = cell / 14, x = cell % 14;
    const char c = s_kb_shift ? KB_MAP[y][x].second : KB_MAP[y][x].first;
    switch (c) {
    case KB_SHIFT: return;   // held, handled by the mask; a lone shift types nothing
    case KB_BACKSPACE: out->key = HB_KEY_BACK; return;
    case KB_ENTER: out->key = HB_KEY_PRESS; return;
    case KB_TAB: out->key = s_kb_shift ? HB_KEY_PREV : HB_KEY_NEXT; return;
    case KB_OTHER: return;
    default: out->key = HB_KEY_CHAR; out->ch = c; return;
    }
}

void hb_hal_input_init(void)
{
    if (s_ready) return;
    s_ready = true;
    /* A board whose manifest declares the serial surface reads bytes from its USB CDC port and has no key reader of its
     * own. Routed here rather than in the indev, so the UI keeps talking to one interface. */
    {
        const hb_board_profile_t *p0 = hb_profile_active();
        if (p0 && p0->input == HB_INPUT_SERIAL) {
            s_serial = true;
            hb_hal_input_serial_init();
            return;
        }
    }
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
        s_user_key = p->user_key;
        if (s_a >= 0) c.pin_bit_mask |= 1ULL << s_a;
        if (s_b >= 0) c.pin_bit_mask |= 1ULL << s_b;
        if (s_key >= 0) c.pin_bit_mask |= 1ULL << s_key;
        /* The user key is configured with the same pull-up and read the same way as the
         * encoder's own switch: active low, debounced. Declared in the manifest as the
         * vendor names it, and read whether or not anything acts on it. */
        if (s_user_key >= 0) c.pin_bit_mask |= 1ULL << s_user_key;
        if (c.pin_bit_mask) gpio_config(&c);
        s_prev_ab = (uint8_t)((read_pin(s_a) << 1) | read_pin(s_b));
        s_key_stable = s_key_raw = (s_key >= 0) ? !read_pin(s_key) : false;
        s_present = true;
        HB_LOGI("input", "%s on A=%d B=%d key=%d",
                p->input == HB_INPUT_ENCODER ? "encoder" : "trackball", s_a, s_b, s_key);
        // no return: the T-Deck carries a keyboard as well as its trackball
    }
    if (p->input == HB_INPUT_KEYBOARD_MATRIX) {
        kb_init(p);
        s_present = s_kb_ready;
        if (!s_kb_ready) HB_LOGW("input", "keyboard declared but the manifest has no lines for it");
        return;
    }
    // The T-Deck's keyboard is a separate MCU at I2C 0x55, on the bus the board
    // bring-up already installed; the keyboard is a client like the sensors are.
    if (p->kb_i2c_addr > 0) {
        s_kb_i2c = true;
        s_kb_addr = p->kb_i2c_addr;
        HB_LOGI("input", "keyboard MCU at i2c 0x%02x%s", (unsigned)s_kb_addr,
                p->kb_int >= 0 ? ", interrupt line declared" : "");
    }
    if (!s_present && !s_kb_i2c)
        HB_LOGW("input", "input kind %d has no driver in this build", (int)p->input);
}

bool hb_hal_input_present(void)
{
    if (!s_ready) hb_hal_input_init();
    if (s_serial) return hb_hal_input_serial_present();
    return s_present;
}

/* The T-Deck's keyboard MCU: read one byte. Zero means no key since the last read;
 * anything else is the character, with backspace, enter and tab sent as themselves.
 * The read happens every poll rather than behind the interrupt line, because the
 * vendor's own master example reads unconditionally and no source we can cite
 * states the line's polarity: one byte at 50 Hz is a fraction of the bus, and a
 * wrong guess about polarity is a keyboard that never types. D100 records it. */
static void kb_i2c_read(hb_input_state_t *out)
{
    uint8_t b = 0;
    if (i2c_master_read_from_device(HB_I2C_PORT, s_kb_addr, &b, 1, pdMS_TO_TICKS(20)) != ESP_OK)
        return;
    if (b == 0) return;
    switch (b) {
    case '\b': out->key = HB_KEY_BACK; break;
    case '\r': case '\n': out->key = HB_KEY_PRESS; break;
    case '\t': out->key = HB_KEY_NEXT; break;
    case 0x1b: out->key = HB_KEY_BACK; break;   // the module's ESC
    default: out->key = HB_KEY_CHAR; out->ch = (char)b; break;
    }
    out->pressed_edge = true;
    out->pressed = true;
}

static void poll_surface(hb_input_state_t *out)
{
    uint8_t ab = (uint8_t)((read_pin(s_a) << 1) | read_pin(s_b));
    if (ab != s_prev_ab) {
        s_accum = (int8_t)(s_accum + ENC_TABLE[(s_prev_ab << 2) | ab]);
        s_prev_ab = ab;
        while (s_accum >= ENC_STEPS_PER_DETENT) { out->ticks++; s_accum -= ENC_STEPS_PER_DETENT; }
        while (s_accum <= -ENC_STEPS_PER_DETENT) { out->ticks--; s_accum += ENC_STEPS_PER_DETENT; }
    }

    if (s_user_key >= 0) {
        bool raw = !read_pin(s_user_key);
        if (raw != s_uk_raw) { s_uk_raw = raw; s_uk_count = 0; }
        else if (s_uk_count < KEY_DEBOUNCE_POLLS) s_uk_count++;
        if (s_uk_count >= KEY_DEBOUNCE_POLLS && raw != s_uk_stable) {
            s_uk_stable = raw;
            if (raw) out->user_key_edge = true;
        }
        out->user_key = s_uk_stable;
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

bool hb_hal_user_key_down(void)
{
    if (s_user_key < 0) return false;
    return s_uk_stable;
}

void hb_hal_input_poll(hb_input_state_t *out)
{
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!s_ready) hb_hal_input_init();
    if (s_serial) { hb_hal_input_serial_poll(out); return; }

    if (s_kb_ready) {
        const uint64_t down = kb_scan();
        s_kb_shift = (bool)((down >> KB_SHIFT_CELL) & 1ULL);   // shift is down, not latched
        const int cell = kb_pick(down);
        if (cell != s_kb_last) {
            s_kb_last = cell;
            if (cell >= 0) {
                out->pressed_edge = true;
                out->pressed = true;
                out->shift = s_kb_shift;
                kb_emit(cell, out);
            } else {
                out->released_edge = true;
            }
        }
        return;
    }

    if (s_present) poll_surface(out);
    if (s_kb_i2c) kb_i2c_read(out);   // a typed key wins over a surface event in the same poll
}
