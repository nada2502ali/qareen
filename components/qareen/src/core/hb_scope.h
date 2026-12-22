#pragma once
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"
#include "hb_token.h"

// The live scope. It is not a form the operator filled in: it is the content of
// a signed token the device verified, plus the monotonic clock that bounds the
// session. There is deliberately no function here that turns confirmation on by
// itself. The only door is hb_scope_install_token(), and it verifies first.
typedef struct {
    char id[HB_ID_LEN];
    char name[32];
    char cidr[20];
    uint32_t net_be;      // network address, network byte order
    uint32_t mask_be;
    uint64_t started_ms;
    uint64_t expires_ms;
    bool active;
    // From the token. Empty when no token has been installed.
    bool token_installed;
    char token_id[17];
    char operator_name[25];
    char case_id[17];
    uint32_t token_effects;   // bit per hb_effect_t
    uint32_t max_session_s;   // 0 means the token sets no session cap
    bool monotonic_only;      // the token was issued as a session cap, no wall window
    int64_t  token_not_after;
    uint64_t token_install_ms;
    // The verified token itself, kept whole. The gate used to rebuild a partial
    // token out of the fields above and judge that instead, which silently
    // dropped monotonic_only, not_before and max_session_s and turned a valid
    // session-cap token into one that expired at the epoch (Q06).
    hb_token_t token;
} hb_scope_t;

void hb_scope_init(void);
// A scope request: what the operator is asking to be authorised for. It is a
// draft, it authorises nothing, and it exists so the request can be written down
// and sent to whoever signs tokens.
/* Q550 closed: the origin is what asked for the scope - "console", "mission-screen", "token-file". The record carries it,
 * because a trail that says a scope opened and not what opened it answers half the question. */
hb_result_t hb_scope_begin(const char *origin, const char *name, const char *cidr, uint32_t minutes);
// The only path to a confirmed scope: a token, verified on this device. Returns
// HB_ERR_ARG on refusal and leaves s_last_refusal naming why.
hb_result_t hb_scope_install_token(const uint8_t *blob, size_t len);
// The operator's path: a token file handed over off the device, copied to the
// card. Same verification, no shortcut for being a file.
hb_result_t hb_scope_install_token_file(const char *path);
void hb_scope_end(void);
bool hb_scope_active(void);
bool hb_scope_confirmed(void);          // active, token installed, and the token still valid now
bool hb_scope_token_valid(void);        // the token half alone, re-checked on every call
uint32_t hb_scope_token_effects(void);  // 0 when no token is installed
const char *hb_scope_last_refusal(void); // why the last install failed, or ""
/* Append hex digits to a token being received over a line the sender cannot make
 * binary. Refuses an odd count, a character that is not a hex digit, and anything
 * that would overrun the cap, and leaves *len untouched when it refuses, so a
 * half-received token is never installed as if it were whole. */
bool hb_scope_hex_append(const char *hex, uint8_t *buf, size_t *len, size_t cap);
// "wall window", "session cap", or "none". The two modes are named differently
// everywhere they are shown, because they are not the same promise.
const char *hb_scope_mode_str(void);
/* Q213 closed: the two lines an operator needs about their own authority - what kind of bound it is, and
 * when it ends. The terminal prints this instead of the mode string under the label "expiry". */
size_t hb_scope_bound_line(char *out, size_t n);
/* Q213 closed: the same expiry as one value, for a screen that has one row for it. */
size_t hb_scope_expiry_value(char *out, size_t n);
// Is this address inside the scope the token names? Four bytes, not an integer:
// the scope holds the wire order of the token's CIDR, and a caller passing a
// host-order literal compares two differently ordered numbers. The signature now
// makes the order impossible to get wrong (Q07).
bool hb_scope_allows(const uint8_t ip[4]);
// A12: the same question without recording an attempt. hb_scope_allows is the evaluation - it counts a refusal,
// because a refusal is something that happened to a target. A page that draws the scope's answer for three
// candidates is not evaluating them, and asking the counting question from a draw made the audit count redraws.
// Two functions, so the caller says which one it is doing.
bool hb_scope_contains(const uint8_t ip[4]);
uint32_t hb_scope_denied(void);         // out-of-scope attempts, shown in the audit log
const hb_scope_t *hb_scope_current(void);
hb_result_t hb_scope_parse_cidr(const char *cidr, uint32_t *net_be, uint32_t *mask_be);
