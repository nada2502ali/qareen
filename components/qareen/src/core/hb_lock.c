#include "hb_lock.h"
#include "hb_config.h"
#include "hb_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "mbedtls/sha256.h"
#include <string.h>

static bool s_set;
static bool s_store_unreadable;
static bool s_loaded;
static uint8_t s_tries;
static uint8_t s_rounds;      // lockout rounds since the last correct PIN
/* Q285 closed: the wait's end is a global only in a host build, so a suite can walk the schedule
 * (30 s, 60 s, 120 s) instead of sitting through it. The device build keeps it static and
 * nothing in the firmware can reach it. */
#ifdef HB_HOST_BUILD
uint64_t s_wait_until_ms;
#else
static uint64_t s_wait_until_ms;
#endif

void hb_lock_hash(const char *pin, const uint8_t salt[16], uint8_t out[32]){
    mbedtls_sha256_context c;
    mbedtls_sha256_init(&c);
    mbedtls_sha256_starts(&c, 0);
    mbedtls_sha256_update(&c, salt, 16);
    mbedtls_sha256_update(&c, (const uint8_t *)pin, strlen(pin));
    mbedtls_sha256_finish(&c, out);
    mbedtls_sha256_free(&c);
}

static void hex(const uint8_t *in, size_t n, char *out)
{
    static const char *d = "0123456789abcdef";
    for (size_t i = 0; i < n; i++) { out[2 * i] = d[in[i] >> 4]; out[2 * i + 1] = d[in[i] & 0xF]; }
    out[2 * n] = 0;
}

/* Q315: the salt and the hash lived in NVS and the counter that makes guessing expensive lived
 * in RAM, cleared by unplugging the device - four digits, ten thousand combinations, and the wait
 * between them gone with the power. The three values are written on every failure and read at
 * init, so a restart repeats the penalty instead of erasing it.
 *
 * The wait is kept as the seconds still to run and not as a deadline: the deadline is on
 * esp_timer, which starts again from zero at reset, so a persisted one would be a number in the
 * wrong time base - after a few hours of uptime it would read as already expired. Time spent
 * powered off does not count toward the wait, so a restart can only repeat it, never shorten it.
 * What clears the count is a correct PIN, or a flash erase from a workstation - the cost the
 * recovery document already puts on a forgotten PIN. */
static uint64_t lock_now_ms(void) { return (uint64_t)(esp_timer_get_time() / 1000); }

/* Q320 closed: all three results were discarded. A counter that did not reach the config is a counter that
 * comes back stale after a restart - the lockout would read as fewer tries left than it has, or as
 * none at all - and nothing said so. Each write is checked and the failure is named. */
static hb_result_t state_save(uint8_t tries, uint8_t rounds, uint32_t wait_s)
{
    hb_result_t r = HB_OK;
    if (hb_config_set_i32("lock_tries", (int32_t)tries) != HB_OK) {
        HB_LOGE("lock", "the try count was not persisted");
        r = HB_ERR;
    }
    if (hb_config_set_i32("lock_rounds", (int32_t)rounds) != HB_OK) {
        HB_LOGE("lock", "the round count was not persisted");
        r = HB_ERR;
    }
    if (hb_config_set_i32("lock_wait_s", (int32_t)wait_s) != HB_OK) {
        HB_LOGE("lock", "the wait was not persisted");
        r = HB_ERR;
    }
    return r;
}

static void state_load(void)
{
    s_tries = (uint8_t)hb_config_get_i32("lock_tries", 0);
    s_rounds = (uint8_t)hb_config_get_i32("lock_rounds", 0);
    const int32_t w = hb_config_get_i32("lock_wait_s", 0);
    s_wait_until_ms = w > 0 ? lock_now_ms() + (uint64_t)w * 1000u : 0;
}

void hb_lock_init(void)
{
    char h[65];
    /* Q735: a store that will not read used to be the same state as a PIN never set, so a failure to read the lock
     * left the console unlocked and looked exactly like a device nobody had locked. Unreadable is its own state and
     * it denies: the device asks for a PIN it cannot check rather than opening. The verification refuses with the
     * reason, and the lock page and the console say which state they are in, because a device that cannot tell its
     * owner why it is asking is a device that looks broken. */
    /* A4: the read below cannot report the failure it is meant to catch. hb_config_get_str answers HB_OK for every
     * path when it is given a default - including the path where the store never came up - so "the store is
     * unreadable" was a branch that could not run, and a device whose NVS failed to open booted unlocked and looked
     * exactly like a device nobody had locked. The store's own readiness is the question, and it is asked directly. */
    s_store_unreadable = !hb_config_ready();
    const hb_result_t r = hb_config_get_str("lock_hash", h, sizeof(h), "");
    s_set = s_store_unreadable ? true : (r == HB_OK && h[0] != 0);
    state_load();
    s_loaded = true;
}

/* A reader that arrives before the boot sequence has no way of knowing whether a
 * PIN exists, and the old answer was "no", which unlocked the device: the hash
 * sat in NVS unused and the launcher opened without a prompt on every boot. */
static void ensure_loaded(void)
{
    if (!s_loaded) hb_lock_init();
}

bool hb_lock_is_set(void) { ensure_loaded(); return s_set; }

/* The state behind "is a PIN set", for a page or a console line that has to say which of the three it is. */
bool hb_lock_store_unreadable(void) { ensure_loaded(); return s_store_unreadable; }

/* Q386 closed: the console's lock read-back proofs read the RAM flag the PIN write had just assigned, so they
 * could only confirm themselves - a store that accepted the write and kept nothing left the record green and the
 * device without a PIN after the next boot. This answers the question the proof is supposed to ask, and it is
 * the store that answers it. */
bool hb_lock_store_is_set(void)
{
    char h[65];
    hb_config_get_str("lock_hash", h, sizeof h, "");
    return h[0] != 0;
}

hb_result_t hb_lock_set(const char *pin)
{
    if (!pin) return HB_ERR_ARG;
    size_t n = strlen(pin);
    if (n < HB_LOCK_PIN_MIN || n > HB_LOCK_PIN_MAX) return HB_ERR_ARG;
    for (size_t i = 0; i < n; i++)
        if (pin[i] < '0' || pin[i] > '9') return HB_ERR_ARG;

    /* Q309 closed: this function was the bypass the recovery document said did not exist.
     * It wrote a fresh salt and hash over whatever was there, with no PIN checked, so
     * a person holding the device could take it by typing `lock set 1234` at the
     * console. Changing a PIN is clear-then-set: hb_lock_clear's caller proves the old
     * PIN first (hb_console.c:145), and nothing reaches this write until it has. The
     * refusal is here, in the one function every caller passes, rather than in the
     * console's branch, so a second caller cannot reintroduce the bypass. */
    ensure_loaded();
    if (s_set) return HB_ERR_STATE;

    uint8_t salt[16], hash[32];
    char sh[33], hh[65];
    for (int i = 0; i < 16; i++) salt[i] = (uint8_t)esp_random();
    hb_lock_hash(pin, salt, hash);
    hex(salt, 16, sh);
    hex(hash, 32, hh);
    if (hb_config_set_str("lock_salt", sh) != HB_OK) return HB_ERR;
    if (hb_config_set_str("lock_hash", hh) != HB_OK) return HB_ERR;
    /* Q386 closed: an accepted call is not a stored value. Both are read back and compared to what was
     * handed over, because the proof the record carries cannot be the only place that looks - a caller that
     * reports "PIN set" on a store holding nothing is the defect this replaces. A store holding the salt and
     * not the hash is half a PIN, which refuses every PIN including the right one, so the salt is put back. */
    char back_salt[33], back_hash[65];
    hb_config_get_str("lock_salt", back_salt, sizeof back_salt, "");
    hb_config_get_str("lock_hash", back_hash, sizeof back_hash, "");
    if (strcmp(back_salt, sh) != 0 || strcmp(back_hash, hh) != 0) {
        if (hb_config_set_str("lock_salt", "") != HB_OK)
            HB_LOGE("lock", "and the salt could not be taken back out: the store may hold a salt with no hash");
        HB_LOGE("lock", "the PIN did not reach the store: it holds %s",
                back_hash[0] ? "a different hash" : "no hash");
        return HB_ERR;
    }
    s_set = true;
    /* The device is locked from this moment: whatever presence was proved before it ended here. */
    hb_lock_presence_clear();
    s_tries = 0;
    s_rounds = 0;
    s_wait_until_ms = 0;
    if (state_save(0, 0, 0) != HB_OK) {
        /* The PIN is set; what did not land is its counters. Said plainly, because the two are
         * different facts and a caller that reports "PIN set" while a counter is stale is the
         * defect this replaces. */
        HB_LOGE("lock", "PIN set, but the lockout counters could not be saved: after a restart the "
                "count may read as it was before this PIN");
        return HB_ERR;
    }
    HB_LOGI("lock", "PIN set (%u digits, salted SHA-256)", (unsigned)n);
    return HB_OK;
}

hb_result_t hb_lock_clear(void)
{
    /* Q385 closed: both writes were discarded and the RAM was cleared anyway, so a store that refused them left the PIN in
     * flash while the device said it was removed - the operator told the lock was gone and the next boot asking for
     * it. The old values are read first so a half-done clear can be put back: one write landing and the other not is
     * a store holding a salt that does not match its hash, which refuses every PIN including the right one. */
    ensure_loaded();
    char old_salt[33], old_hash[65];
    hb_config_get_str("lock_salt", old_salt, sizeof old_salt, "");
    hb_config_get_str("lock_hash", old_hash, sizeof old_hash, "");
    const hb_result_t a = hb_config_set_str("lock_salt", "");
    const hb_result_t b = hb_config_set_str("lock_hash", "");
    if (a != HB_OK || b != HB_OK) {
        /* Put back whichever half landed. A restore that fails too is named rather than swallowed: the store then
         * holds a salt and a hash from different PINs, and no PIN will open it. */
        const hb_result_t ra = (a == HB_OK) ? hb_config_set_str("lock_salt", old_salt) : HB_OK;
        const hb_result_t rb = (b == HB_OK) ? hb_config_set_str("lock_hash", old_hash) : HB_OK;
        HB_LOGE("lock", "PIN not cleared: the store refused a write (%d, %d); the PIN is still set",
                (int)a, (int)b);
        if (ra != HB_OK || rb != HB_OK)
            HB_LOGE("lock", "and the store could not be put back (%d, %d): it may hold a salt and a hash "
                    "from different PINs", (int)ra, (int)rb);
        return HB_ERR;
    }
    /* Q386 closed: the same accepted-is-not-stored gap on the way out. The store is read after the writes;
     * while it still holds a hash, the PIN is still on the device and the RAM flag is left alone rather than
     * reporting a lock that a restart would bring back. */
    if (hb_lock_store_is_set()) {
        HB_LOGE("lock", "PIN not cleared: the store took the write and still holds a hash");
        return HB_ERR;
    }
    s_set = false;
    hb_lock_presence_clear();
    s_tries = 0;
    s_rounds = 0;
    s_wait_until_ms = 0;
    if (state_save(0, 0, 0) != HB_OK)
        HB_LOGE("lock", "PIN cleared, but the counters could not be reset: a restart may show an "
                "older count");
    HB_LOGI("lock", "PIN cleared");
    return HB_OK;
}

static int unhex(const char *s, uint8_t *out, size_t n)
{
    for (size_t i = 0; i < n; i++) {
        int hi = -1, lo = -1;
        char a = s[2 * i], b = s[2 * i + 1];
        if (a >= '0' && a <= '9') hi = a - '0'; else if (a >= 'a' && a <= 'f') hi = a - 'a' + 10; else return -1;
        if (b >= '0' && b <= '9') lo = b - '0'; else if (b >= 'a' && b <= 'f') lo = b - 'a' + 10; else return -1;
        out[i] = (uint8_t)((hi << 4) | lo);
    }
    return 0;
}

uint8_t hb_lock_tries_left(void)
{
    return s_tries >= HB_LOCK_MAX_TRIES ? 0 : (uint8_t)(HB_LOCK_MAX_TRIES - s_tries);
}

uint32_t hb_lock_wait_s(void)
{
    uint64_t now = (uint64_t)(esp_timer_get_time() / 1000);
    if (now >= s_wait_until_ms) return 0;
    return (uint32_t)((s_wait_until_ms - now + 999) / 1000);
}

/* The presence window, in milliseconds since the last PIN that verified. */
static uint64_t s_presence_ms;
#ifdef HB_HOST_BUILD
static uint32_t s_presence_age_for_test;
#endif
void hb_lock_presence_note(void)
{
    s_presence_ms = (uint64_t)(esp_timer_get_time() / 1000);
#ifdef HB_HOST_BUILD
    /* A real verification ends whatever age the seam was holding, or the next case would be judged against a state the
     * tree is no longer in. */
    s_presence_age_for_test = 0;
#endif
}
void hb_lock_presence_clear(void)
{
    s_presence_ms = 0;
#ifdef HB_HOST_BUILD
    s_presence_age_for_test = 0;
#endif
}
#ifdef HB_HOST_BUILD
/* A host seam, named and commented: the window is the device's, and a suite cannot wait two minutes to watch it
 * lapse. It records the AGE rather than moving a timestamp into the past, because the old shape could not express an
 * age older than the process's own uptime: with the window at 120 s and a suite that has run for milliseconds, the
 * subtraction saturated at 1 ms and "lapsed two minutes ago" silently became "verified just now". The suite that asks
 * for a lapsed presence then passed or failed depending on the clock stub it was linked against, not on the tree
 * (test_gate_presence passed alone and failed inside the full set). */
void hb_lock_presence_age_for_test(uint32_t ms)
{
    s_presence_age_for_test = ms ? ms : 1;
}
#endif
bool hb_lock_presence_proved(uint32_t window_ms)
{
#ifdef HB_HOST_BUILD
    if (s_presence_age_for_test != 0) return s_presence_age_for_test <= window_ms;
#endif
    if (s_presence_ms == 0) return false;
    const uint64_t now = (uint64_t)(esp_timer_get_time() / 1000);
    return now >= s_presence_ms && now - s_presence_ms <= (uint64_t)window_ms;
}

bool hb_lock_verify(const char *pin)
{
    ensure_loaded();
    if (!s_set || !pin) return false;
    if (hb_lock_wait_s()) return false;

    char sh[33], hh[65];
    hb_config_get_str("lock_salt", sh, sizeof(sh), "");
    hb_config_get_str("lock_hash", hh, sizeof(hh), "");
    uint8_t salt[16], want[32], got[32];
    if (strlen(sh) != 32 || strlen(hh) != 64) return false;
    if (unhex(sh, salt, 16) || unhex(hh, want, 32)) return false;
    hb_lock_hash(pin, salt, got);

    uint8_t diff = 0;
    for (int i = 0; i < 32; i++) diff |= (uint8_t)(want[i] ^ got[i]);
    if (diff == 0) {
        hb_lock_presence_note();
        s_tries = 0;
        s_rounds = 0;
        s_wait_until_ms = 0;
        /* Q320 closed: state_save() names the key that failed; here the count is already correct in RAM
         * and there is nothing else the verify path can do about the flash. */
        (void)state_save(0, 0, 0);
        return true;
    }

    s_tries++;
    if (s_tries >= HB_LOCK_MAX_TRIES) {
        // Backoff doubles per exhausted round, capped at fifteen minutes. Q315: the count and
        // the wait are in NVS, so unplugging the device repeats the penalty instead of clearing
        // it. It still does not stop someone who reads the flash in a reader - what it costs
        // them is the PIN search, and that cost no longer resets with the power.
        /* The round counter, not the try counter: s_tries is cleared below, so
         * deriving the shift from it made every wait 30 s and left the doubling,
         * the five shifts and the cap unreachable (Q18). s_rounds advances once
         * per lockout and is cleared by a correct PIN. */
        const hb_lock_lockout_t d = hb_lock_lockout(s_rounds, lock_now_ms());
        s_wait_until_ms = d.until_ms;
        s_tries = 0;
        s_rounds = d.round_next;
        (void)state_save(s_tries, s_rounds, d.wait_s);
        HB_LOGW("lock", "too many attempts, waiting %u s", (unsigned)d.wait_s);
    } else {
        (void)state_save(s_tries, s_rounds, 0);
    }
    return false;
}

const char *hb_lock_claim(void)
{
    return "PIN locks this screen, not the flash";
}
