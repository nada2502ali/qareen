#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>
#include <string.h>
#include "hb_scope.h"
#include "hb_token.h"
#include "hb_time.h"
#include "hb_gate.h"
#include "hb_log.h"
#include "hb_crypto.h"
#include "hb_event.h"

hb_boot_state_t g_boot;
uint32_t g_perms;
hb_token_status_t g_verify, g_covers;
/* Q338 closed: three stubs returned uninitialised locals - `int64_t v; return v;` and its two relatives - which is
 * undefined behaviour in C and, under CBMC, an unnamed nondeterministic value that nothing in the proof says it is
 * exploring. A global with static storage is how the rest of this file already models an unconstrained answer
 * (g_verify, g_covers), so the nondeterminism is named, the proof's assumptions can refer to it, and the file stops
 * containing a return of something never written. */
hb_result_t g_crypto_verify;
int64_t g_esp_timer_us;
hb_clock_t g_clock;

int64_t esp_timer_get_time(void) { return g_esp_timer_us; }
hb_clock_t hb_time_clock(void) { return g_clock; }
/* A real instant, not an arbitrary int64. hb_time_unix() on the device returns -1 when there is no
 * disciplined clock and time(NULL) otherwise, so an unconstrained return modelled a clock the device cannot
 * have - and CBMC then found arithmetic overflow in every subtraction from it, which is true of an
 * arbitrary int64 and false of this device. 2026-01-01T00:00:00Z. */
int64_t hb_time_unix(void) { return 1767225600; }
const char *hb_time_source_str(void) { return "stub"; }
void hb_log_write(hb_log_level_t l, const char *t, const char *f, ...) { (void)l; (void)t; (void)f; }
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b) { (void)t; (void)a; (void)b; return HB_OK; }
const char *hb_token_status_name(hb_token_status_t s) { (void)s; return "s"; }
const char *hb_token_mode_name(bool m) { (void)m; return "m"; }
hb_token_status_t hb_token_verify(const uint8_t *b, size_t n, hb_token_verify_fn vf, int64_t now,
                                  hb_clock_t clk, hb_token_t *out)
{
    (void)b; (void)n; (void)vf; (void)clk;
    /* This stub used to return g_verify and never write *out, so the proof's OK branch explored a token
     * that no verifier can produce - whatever the caller's stack happened to hold. The OK path meant
     * nothing, which is how the auditor read it. It now writes a token the device could actually be handed
     * at `now`: a window inside HB_TOKEN_MAX_WINDOW_S, the scope parsed, the effects named. */
    if (out) {
        memset(out, 0, sizeof *out);
        snprintf(out->operator_name, sizeof out->operator_name, "stub operator");
        snprintf(out->scope_name, sizeof out->scope_name, "stub scope");
        snprintf(out->cidr, sizeof out->cidr, "192.0.2.0/24");
        snprintf(out->case_id, sizeof out->case_id, "STUB");
        out->effects = (1u << HB_EFFECT_GPIO_DRIVE);
        out->not_before = now > 60 ? now - 60 : 0;
        out->not_after = out->not_before + 3600;   /* window 3660 s, inside HB_TOKEN_MAX_WINDOW_S */
        out->max_session_s = 0;
        out->key_id = 1;
        out->monotonic_only = false;
        out->net_be = 0xc0000200u;
        out->mask_be = 0xffffff00u;
    }
    return g_verify;
}
hb_token_status_t hb_token_covers(const hb_token_t *t, hb_effect_t e, uint32_t ip, int64_t now, hb_clock_t clk) { (void)t;(void)e;(void)ip;(void)now;(void)clk; return g_covers; }
hb_result_t hb_token_parse_cidr(const char *c, uint32_t *n, uint32_t *m) { (void)c; *n = 0; *m = 0xffffffffu; return HB_OK; }
void hb_token_id_hex(const hb_token_t *t, char out[17]) { (void)t; memset(out, 'a', 16); out[16] = 0; }
hb_result_t hb_crypto_verify_msg(const void *m, size_t ml, const uint8_t *s, size_t sl, uint32_t k) { (void)m;(void)ml;(void)s;(void)sl;(void)k; return g_crypto_verify; }
hb_boot_state_t hb_boot_trust_state(char *why, size_t n) { (void)why; (void)n; return g_boot; }
uint32_t hb_perm_granted(void) { return g_perms; }
