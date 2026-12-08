#include "hb_lock.h"
#include "hb_config.h"
#include "hb_log.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "mbedtls/sha256.h"
#include <string.h>

static bool s_set;
static bool s_loaded;
static uint8_t s_tries;
static uint8_t s_rounds;      // lockout rounds since the last correct PIN
/* Q285: the wait's end is a global only in a host build, so a suite can walk the schedule
 * (30 s, 60 s, 120 s) instead of sitting through it. The device build keeps it static and
 * nothing in the firmware can reach it. */
#ifdef HB_HOST_BUILD
uint64_t s_wait_until_ms;
#else
static uint64_t s_wait_until_ms;
#endif

void hb_lock_hash(const char *pin, const uint8_t salt[16], uint8_t out[32])
{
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

void hb_lock_init(void)
{
    char h[65];
    hb_config_get_str("lock_hash", h, sizeof(h), "");
    s_set = h[0] != 0;
    s_tries = 0;
    s_wait_until_ms = 0;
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

hb_result_t hb_lock_set(const char *pin)
{
    if (!pin) return HB_ERR_ARG;
    size_t n = strlen(pin);
    if (n < HB_LOCK_PIN_MIN || n > HB_LOCK_PIN_MAX) return HB_ERR_ARG;
    for (size_t i = 0; i < n; i++)
        if (pin[i] < '0' || pin[i] > '9') return HB_ERR_ARG;

    /* Q309: this function was the bypass the recovery document said did not exist.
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
    s_set = true;
    s_tries = 0;
    HB_LOGI("lock", "PIN set (%u digits, salted SHA-256)", (unsigned)n);
    return HB_OK;
}

hb_result_t hb_lock_clear(void)
{
    hb_config_set_str("lock_salt", "");
    hb_config_set_str("lock_hash", "");
    s_set = false;
    s_tries = 0;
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
        s_tries = 0;
        s_rounds = 0;
        s_wait_until_ms = 0;
        return true;
    }

    s_tries++;
    if (s_tries >= HB_LOCK_MAX_TRIES) {
        // Backoff doubles per exhausted round, capped at fifteen minutes. The
        // counter lives in RAM, so a power cycle clears it: this slows a person
        // at the keypad, it does not stop someone with the flash in a reader.
        /* The round counter, not the try counter: s_tries is cleared below, so
         * deriving the shift from it made every wait 30 s and left the doubling,
         * the five shifts and the cap unreachable (Q18). s_rounds advances once
         * per lockout and is cleared by a correct PIN. */
        const hb_lock_lockout_t d = hb_lock_lockout(s_rounds, (uint64_t)(esp_timer_get_time() / 1000));
        s_wait_until_ms = d.until_ms;
        s_tries = 0;
        s_rounds = d.round_next;
        HB_LOGW("lock", "too many attempts, waiting %u s", (unsigned)d.wait_s);
    }
    return false;
}

const char *hb_lock_claim(void)
{
    return "PIN locks this screen, not the flash";
}
