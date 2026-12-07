#pragma once
#include "hb_types.h"
#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

// Device lock. What it is: a PIN that stops someone holding the device from
// using the UI. What it is not: storage encryption. The flash can still be read
// with the right tools, and the screen says so rather than implying otherwise.
//
// The PIN is never stored. A random 16-byte salt and SHA-256(salt || pin) go into
// the config, and verification compares digests in constant time.
#define HB_LOCK_PIN_MIN 4
#define HB_LOCK_PIN_MAX 8
#define HB_LOCK_MAX_TRIES 5

void hb_lock_init(void);
bool hb_lock_is_set(void);
hb_result_t hb_lock_set(const char *pin);
hb_result_t hb_lock_clear(void);
bool hb_lock_verify(const char *pin);
uint8_t hb_lock_tries_left(void);
uint32_t hb_lock_wait_s(void);          // seconds still to wait, 0 when clear
/* The lockout schedule, in one place and pure so a host test can hold it: 30 s,
 * then doubling per exhausted round, capped at fifteen minutes. Q18: the counter
 * was cleared on the same line that used it, so every wait was 30 s and the
 * doubling, the five shifts and the cap were unreachable. */
static inline uint32_t hb_lock_backoff_s(unsigned round)
{
    const unsigned shift = round > 5u ? 5u : round;
    const uint32_t w = 30u << shift;
    return w > 900u ? 900u : w;
}

const char *hb_lock_claim(void);        // the sentence the UI must show

// Pure and testable: no storage, no clock.
void hb_lock_hash(const char *pin, const uint8_t salt[16], uint8_t out[32]);
