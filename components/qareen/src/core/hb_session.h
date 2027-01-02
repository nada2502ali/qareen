#pragma once
/* A12's sibling for the card: the browser's door into the transfer page.
 *
 * The management token is permanent and per-device, and it is out of the URL (hb_web.c reads it from a header, and two
 * gates hold that). A browser cannot set a header on a navigation, so the person with a phone and no terminal has no
 * door at all. This is the door: a one-time code shown on the device's own screen, exchanged for a session that lives in
 * RAM for this boot and no other.
 *
 * The rules, and each one is a case in the suite:
 *   - a code is single use and dies whether the exchange succeeded or failed, because a code that survives a wrong
 *     attempt is a code an attacker can guess against;
 *   - a code expires in two minutes, and an expired code is refused;
 *   - a session is a random value compared in fixed time, and an empty session never matches;
 *   - a session dies after thirty minutes of quiet, and a reboot clears every session - the honest cost of not
 *     persisting it, since a session written to the card would be a credential on a card anyone can take.
 *
 * Nothing here touches the radio, the card or the filesystem. It is arithmetic over two secrets and a clock, which is
 * why it can be proved on a host with a clock the test controls. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"

#define HB_SESSION_CODE_LEN 6
#define HB_SESSION_ID_LEN   32
#define HB_SESSION_MAX      4
#define HB_SESSION_CODE_MS  120000u        /* two minutes */
#define HB_SESSION_IDLE_MS  1800000u       /* thirty minutes */

/* Mint a code for the screen and return it. A second call replaces the first: the device shows one code at a time, and
 * two live codes would be two doors with one label. */
const char *hb_session_code_new(uint32_t now_ms);

/* The code the screen is showing, or NULL when none is live. A page that draws "no code" must be able to ask. */
const char *hb_session_code_shown(uint32_t now_ms);

/* Exchange a code for a session. The code is burned whether this succeeds or not. On success `out` holds the session id
 * (HB_SESSION_ID_LEN characters plus a NUL) and the caller sets it as the cookie. */
hb_result_t hb_session_exchange(const char *code, uint32_t now_ms, char *out, size_t out_cap);

/* True when `sid` is a live session; refreshes its idle clock. An empty or NULL session is never live. */
bool hb_session_ok(const char *sid, uint32_t now_ms);

/* Drop every session and code: what a reboot does, and what a test calls to prove the reboot case. */
void hb_session_clear(void);
