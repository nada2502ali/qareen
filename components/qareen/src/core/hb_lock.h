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
/* The try count, the lockout round and the seconds still to wait are in NVS (Q315), written on
 * every failure and read at init, so a power cycle repeats the penalty instead of erasing it.
 * What they cost is the PIN search; they do not stop a reader with the flash in hand. */

void hb_lock_init(void);
bool hb_lock_is_set(void);
/* Q735: the PIN store could not be read, which is not the same state as no PIN set - it denies, and the pages that
 * ask say which state they are in. */
bool hb_lock_store_unreadable(void);
/* Q386 closed: the RAM flag above is what the running device believes; this is what the store holds. A
 * read-back proof asks the second question, because the first one is answered by the write that is being
 * proved. */
bool hb_lock_store_is_set(void);
/* Refuses with HB_ERR_STATE when a PIN is already set (Q309 closed): changing one is
 * clear-then-set, so the old PIN is proved before a new one is written. Without that
 * refusal, `lock set` at the console replaced a forgotten PIN with no check at all. */
hb_result_t hb_lock_set(const char *pin);
hb_result_t hb_lock_clear(void);
bool hb_lock_verify(const char *pin);

/* Presence: a PIN was verified on this device inside the window. A presence-proved effect re-derives this
 * instead of taking a caller's word for it - the label a caller names is what it believes it can offer, and the
 * gate is the thing that checks the belief (method rule 9, Q586 closed). */
#define HB_LOCK_PRESENCE_WINDOW_MS 120000u
void hb_lock_presence_note(void);
bool hb_lock_presence_proved(uint32_t window_ms);
/* Presence ends on the event that ends it. A device that locked is a fact, not an inference that presence
 * probably ended, and a timestamp that survives the lock reports something that stopped being true. */
void hb_lock_presence_clear(void);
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

/* The lockout decided in one place: given the round that just ran out and the
 * time now, how long the next wait is, when it ends, and which round that wait
 * starts. Pure, so a host suite can walk the schedule instead of waiting for it.
 * Q285 closed: the schedule's arithmetic was held by a test and the thing the device
 * actually calls was not, so a caller could pass the wrong round - or the try
 * counter that is cleared on the next line - and every check would still pass. */
typedef struct {
    uint32_t wait_s;
    uint64_t until_ms;
    uint8_t round_next;
} hb_lock_lockout_t;

static inline hb_lock_lockout_t hb_lock_lockout(uint8_t round, uint64_t now_ms)
{
    hb_lock_lockout_t d;
    d.wait_s = hb_lock_backoff_s(round);
    d.until_ms = now_ms + (uint64_t)d.wait_s * 1000u;
    d.round_next = round < 255u ? (uint8_t)(round + 1u) : round;
    return d;
}

#ifdef HB_HOST_BUILD
/* Host suites only: the end of the current wait. Setting it to now ends the wait, so a
 * suite can walk the schedule without sitting through it. Not in the device build. */
extern uint64_t s_wait_until_ms;
#endif

const char *hb_lock_claim(void);        // the sentence the UI must show

// Pure and testable: no storage, no clock.
void hb_lock_hash(const char *pin, const uint8_t salt[16], uint8_t out[32]);
