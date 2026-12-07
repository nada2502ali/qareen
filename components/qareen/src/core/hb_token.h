#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"
#include "hb_gate.h"
#include "hb_time.h"

// A signed scope token: the thing that makes the gate a loosener instead of a
// restriction.
//
// The operator does not confirm a scope on the device by pressing a button,
// because a button is a boolean the UI owns and a boolean the UI owns is a
// boolean an attacker owns. The operator is handed a token, signed off the
// device by the same key set that signs manifests, and the device verifies it
// itself: who authorised this, for which target, for which effects, between
// which two instants. The token is the only thing that can put the scope into
// the confirmed state, and every action it unlocks is written into the evidence
// chain with its id.
//
// Wire format, all little endian, fixed width, no padding, no JSON:
//
//   0    4   magic "QRT1"
//   4    1   version, 1
//   5    1   flags, 0 today; an unknown bit refuses the token
//   6    2   body length, must be HB_TOKEN_BODY_LEN
//   8   8   token id
//   16  24   operator, UTF-8, NUL padded
//   40  24   scope name, UTF-8, NUL padded
//   64  20   scope CIDR, ASCII, NUL padded
//   84  16   case id, ASCII, NUL padded
//   100  4   effects, bit per hb_effect_t
//   104  8   not before, unix seconds
//   112  8   not after, unix seconds
//   120  4   max session seconds, 0 means no cap
//   124  4   key id, names the public key that must verify this
//   128  2   signature length
//   130  ..  signature, DER ECDSA P-256 over SHA-256 of bytes [0,128)
//
// The signature covers the header as well as the body, so the version and the
// flags cannot be changed without the key. A parser that reads a length field
// before it has checked the signature only ever reads, never acts: everything
// this file returns is a status, and the caller installs nothing until it gets
// HB_TOKEN_OK.

// Flags. A token is issued for one of two clocks, and the device never converts
// one into the other: a wall-window token is refused wherever the window cannot
// be evaluated, and only a token issued as monotonic-only runs without a clock.
#define HB_TOKEN_FLAG_MONOTONIC_ONLY 0x01u

#define HB_TOKEN_MAGIC      "QRT1"
#define HB_TOKEN_VERSION    1
#define HB_TOKEN_BODY_LEN   120
#define HB_TOKEN_HDR_LEN    128
#define HB_TOKEN_MAX_SIG    80
#define HB_TOKEN_MAX_LEN    (HB_TOKEN_HDR_LEN + 2 + HB_TOKEN_MAX_SIG)

typedef enum {
    HB_TOKEN_OK = 0,
    HB_TOKEN_ERR_FORMAT,  // not a token, or a field the format does not allow
    HB_TOKEN_ERR_KEY,     // key id the device does not hold
    HB_TOKEN_ERR_SIG,     // signature does not verify over these bytes
    HB_TOKEN_ERR_CLOCK,   // no disciplined clock, so an expiry cannot be checked
    HB_TOKEN_ERR_NOT_YET, // before its not-before instant
    HB_TOKEN_ERR_EXPIRED, // after its not-after instant
    HB_TOKEN_ERR_SCOPE,   // a scope this product will not accept (a /0)
    HB_TOKEN_ERR_EFFECT,  // a valid token that does not cover this effect
    HB_TOKEN_ERR_TARGET,  // covered effect, target outside the named scope
} hb_token_status_t;

typedef struct {
    uint8_t  id[8];
    char     operator_name[25];
    char     scope_name[25];
    char     cidr[21];
    char     case_id[17];
    uint32_t effects;      // bit (1u << hb_effect_t)
    int64_t  not_before;
    int64_t  not_after;
    uint32_t max_session_s;
    uint32_t key_id;
    bool     monotonic_only;   // issued as a session cap with no wall window
    uint32_t net_be;
    uint32_t mask_be;
} hb_token_t;

// Signature verification, supplied by the device (ECDSA P-256 over SHA-256 of
// msg) or by a test. Kept as a function pointer so the parse and the policy are
// testable on a host without a crypto stack, and so the device has exactly one
// place where a signature is checked. Its own three-valued answer, so this header
// does not have to know the crypto layer's error codes.
typedef enum {
    HB_TOKEN_SIG_OK = 0,
    HB_TOKEN_SIG_BAD,          // a signature that does not verify over these bytes
    HB_TOKEN_SIG_KEY_UNKNOWN,  // a key id this device does not hold
} hb_token_sig_t;

typedef hb_token_sig_t (*hb_token_verify_fn)(const uint8_t *msg, size_t len,
                                             const uint8_t *sig, size_t siglen,
                                             uint32_t key_id);

const char *hb_token_status_name(hb_token_status_t s);

// How the token's expiry is bounded, in words a screen can show: "wall window"
// or "session cap". Two modes, two names, never the same one for both.
const char *hb_token_mode_name(bool monotonic_only);

// Parse and verify. Reads the fields, checks the format, calls the verifier, and
// only then checks the clock window and the scope. out may be NULL when the
// caller only wants the verdict.
hb_token_status_t hb_token_verify(const uint8_t *blob, size_t len,
                                  hb_token_verify_fn vf,
                                  int64_t now_unix, hb_clock_t clock,
                                  hb_token_t *out);

// Does this token, already verified, cover this effect on this target right now?
hb_token_status_t hb_token_covers(const hb_token_t *t, hb_effect_t e,
                                  uint32_t target_ip_be, int64_t now_unix,
                                  hb_clock_t clock);

// Dotted-quad CIDR to network and mask in network byte order. A /0 parses and is
// refused by the caller that knows a /0 is never an authorisation.
hb_result_t hb_token_parse_cidr(const char *cidr, uint32_t *net_be, uint32_t *mask_be);

// Hex of the token id, for a log line or a screen. 17 bytes.
void hb_token_id_hex(const hb_token_t *t, char out[17]);
