/* The browser's door: see hb_session.h. Secrets and a clock, nothing else. */
#include "hb_session.h"
#include <string.h>
#include <stdio.h>

/* The alphabet the access point's password uses: no characters a person reads wrong off a small screen. */
static const char ALPHABET[] = "abcdefghjkmnpqrstuvwxyz23456789";

typedef struct {
    char id[HB_SESSION_ID_LEN + 1];
    uint32_t last_ms;
    bool used;
} session_t;

static char s_code[HB_SESSION_CODE_LEN + 1];
static uint32_t s_code_at;
static bool s_code_live;
static session_t s_sessions[HB_SESSION_MAX];

/* The device's own randomness where there is a device, and a counter where there is not. The host build has no
 * esp_random, and a test that could not control the values could not ask the questions this file exists to answer. */
#ifdef HB_HOST_BUILD
static uint32_t s_host_rand = 0x9E3779B9u;
static uint32_t next_rand(void)
{
    s_host_rand = s_host_rand * 1664525u + 1013904223u;
    return s_host_rand;
}
#else
#include "esp_random.h"
static uint32_t next_rand(void) { return esp_random(); }
#endif

void hb_session_clear(void)
{
    memset(s_code, 0, sizeof s_code);
    s_code_at = 0;
    s_code_live = false;
    memset(s_sessions, 0, sizeof s_sessions);
}

const char *hb_session_code_new(uint32_t now_ms)
{
    const size_t n = sizeof ALPHABET - 1;
    for (size_t i = 0; i < HB_SESSION_CODE_LEN; i++) s_code[i] = ALPHABET[next_rand() % n];
    s_code[HB_SESSION_CODE_LEN] = 0;
    s_code_at = now_ms;
    s_code_live = true;
    return s_code;
}

const char *hb_session_code_shown(uint32_t now_ms)
{
    if (!s_code_live) return NULL;
    if ((uint32_t)(now_ms - s_code_at) >= HB_SESSION_CODE_MS) return NULL;
    return s_code;
}

/* Fixed-time compare, the same shape as token_ok: a length mismatch is a mismatch, and every byte is compared whatever
 * the earlier ones said. */
static bool same(const char *a, const char *b)
{
    if (!a || !b) return false;
    const size_t la = strlen(a), lb = strlen(b);
    unsigned diff = (unsigned)(la != lb);
    for (size_t i = 0; i < la && i < lb; i++) diff |= (unsigned)(a[i] ^ b[i]);
    return diff == 0 && la > 0;
}

hb_result_t hb_session_exchange(const char *code, uint32_t now_ms, char *out, size_t out_cap)
{
    if (!code || !out || out_cap <= HB_SESSION_ID_LEN) return HB_ERR_ARG;
    /* The code is burned first, whatever the answer will be: a code that survives a failed attempt is a code an
     * attacker can guess against, and the guess costs nothing if the door stays open. */
    const bool was_live = s_code_live && (uint32_t)(now_ms - s_code_at) < HB_SESSION_CODE_MS;
    char live[HB_SESSION_CODE_LEN + 1];
    memcpy(live, s_code, sizeof live);
    s_code_live = false;
    memset(s_code, 0, sizeof s_code);
    if (!was_live || !same(live, code)) return HB_ERR;

    /* The oldest session gives way when the table is full: four browsers is more than a device with one access point
     * should ever see, and refusing the fifth would be a door that locks its own operator out. */
    size_t slot = 0;
    for (size_t i = 0; i < HB_SESSION_MAX; i++) {
        if (!s_sessions[i].used) { slot = i; break; }
        if (i + 1 == HB_SESSION_MAX) slot = HB_SESSION_MAX - 1;
    }
    for (size_t i = 0; i < HB_SESSION_ID_LEN; i++) s_sessions[slot].id[i] = ALPHABET[next_rand() % (sizeof ALPHABET - 1)];
    s_sessions[slot].id[HB_SESSION_ID_LEN] = 0;
    s_sessions[slot].last_ms = now_ms;
    s_sessions[slot].used = true;
    snprintf(out, out_cap, "%s", s_sessions[slot].id);
    return HB_OK;
}

bool hb_session_ok(const char *sid, uint32_t now_ms)
{
    if (!sid || !sid[0]) return false;
    for (size_t i = 0; i < HB_SESSION_MAX; i++) {
        if (!s_sessions[i].used) continue;
        if ((uint32_t)(now_ms - s_sessions[i].last_ms) >= HB_SESSION_IDLE_MS) {
            memset(&s_sessions[i], 0, sizeof s_sessions[i]);   /* idle too long: gone, not merely refused */
            continue;
        }
        if (same(s_sessions[i].id, sid)) {
            s_sessions[i].last_ms = now_ms;
            return true;
        }
    }
    return false;
}
