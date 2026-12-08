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

int64_t esp_timer_get_time(void) { int64_t v; return v; }
hb_clock_t hb_time_clock(void) { hb_clock_t c; return c; }
int64_t hb_time_unix(void) { int64_t v; return v; }
const char *hb_time_source_str(void) { return "stub"; }
void hb_log_write(hb_log_level_t l, const char *t, const char *f, ...) { (void)l; (void)t; (void)f; }
hb_result_t hb_event_publish_simple(hb_ev_type_t t, uint32_t a, uint32_t b) { (void)t; (void)a; (void)b; return HB_OK; }
const char *hb_token_status_name(hb_token_status_t s) { (void)s; return "s"; }
const char *hb_token_mode_name(bool m) { (void)m; return "m"; }
hb_token_status_t hb_token_verify(const uint8_t *b, size_t n, hb_token_verify_fn vf, int64_t now, hb_clock_t clk, hb_token_t *out) { (void)b;(void)n;(void)vf;(void)now;(void)clk;(void)out; return g_verify; }
hb_token_status_t hb_token_covers(const hb_token_t *t, hb_effect_t e, uint32_t ip, int64_t now, hb_clock_t clk) { (void)t;(void)e;(void)ip;(void)now;(void)clk; return g_covers; }
hb_result_t hb_token_parse_cidr(const char *c, uint32_t *n, uint32_t *m) { (void)c; *n = 0; *m = 0xffffffffu; return HB_OK; }
void hb_token_id_hex(const hb_token_t *t, char out[17]) { (void)t; memset(out, 'a', 16); out[16] = 0; }
hb_result_t hb_crypto_verify_msg(const void *m, size_t ml, const uint8_t *s, size_t sl, uint32_t k) { (void)m;(void)ml;(void)s;(void)sl;(void)k; hb_result_t r; return r; }
hb_boot_state_t hb_boot_trust_state(char *why, size_t n) { (void)why; (void)n; return g_boot; }
uint32_t hb_perm_granted(void) { return g_perms; }
