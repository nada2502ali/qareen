#pragma once
/* A1 DEAUTH WATCH: the window and the state, and nothing that draws (docs/DESIGN/deauth-watch.md).
 *
 * Pure: it takes frames and a millisecond clock and answers three questions - what is the app's state, what severity
 * does the current window support, and what does the page say. No LVGL, no radio, no evidence write; the app feeds it
 * and draws from it, and the host suite drives it with synthetic frames.
 *
 * The rule this module exists to keep: zero frames is never drawn as safe. A window with no frames in it is
 * UNMEASURED with its duration, which is not the same sentence as quiet, and the page is not allowed to shorten it.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_detect.h"

/* The window the counts live in. 20 s is long enough that a burst spread over a slow sweep stays one burst, and short
 * enough that a page refreshed after a flood has ended reads the fall-back rather than the flood. */
#define HB_DEAUTH_WINDOW_S 20u
/* The short window the rate is taken over. Two seconds: the shortest span a person reads as one burst rather than as
 * two, and long enough that a single stray frame does not move the held severity. */
#define HB_DEAUTH_SHORT_S 2u
/* Frames in the short window that make the window worth a person's attention (WATCH), and the rate at which it stops
 * being an observation (ALERT). Five in two seconds is already a flood on a network nobody is reconnecting to; twenty
 * is a tool. Both are named here because a threshold that lives only in a comparison cannot be argued with. */
#define HB_DEAUTH_WATCH_RATE 5u
#define HB_DEAUTH_ALERT_RATE 20u
/* The transmitter list is bounded because the card is: past this many distinct transmitters the window states the
 * overflow rather than dropping it, so a burst from a rotating address set reads as "more than 8" and not as 8. */
#define HB_DEAUTH_TX_MAX 8u
#define HB_DEAUTH_REASON_MAX 4u

typedef enum {
    HB_DEAUTH_LISTENING = 0, /* the lease is held and the window has heard something, or has not run yet */
    HB_DEAUTH_REFUSED,       /* the lease is not held, or was refused: nothing is being listened to */
    HB_DEAUTH_UNMEASURED,    /* the lease is held and no frame arrived in the whole window */
} hb_deauth_state_t;

typedef struct {
    uint8_t addr[6];
    uint32_t n;
} hb_deauth_tx_t;

typedef struct {
    uint16_t chan;
    uint32_t start_ms;
    /* One bucket per second of the window. epoch[i] is the absolute second bucket i holds; a bucket whose epoch has
     * fallen out of the window is stale and counts for nothing, so the window needs no clearing pass. */
    uint32_t epoch[HB_DEAUTH_WINDOW_S];
    uint16_t deauth[HB_DEAUTH_WINDOW_S];
    uint16_t disassoc[HB_DEAUTH_WINDOW_S];
    uint16_t prot[HB_DEAUTH_WINDOW_S];
    uint16_t bcast[HB_DEAUTH_WINDOW_S];
    uint16_t target[HB_DEAUTH_WINDOW_S];
    hb_deauth_tx_t tx[HB_DEAUTH_TX_MAX];
    uint32_t tx_dropped;
    uint8_t reason[HB_DEAUTH_REASON_MAX];
    uint32_t reason_n[HB_DEAUTH_REASON_MAX];
    uint32_t last_frame_ms;
    bool lease;             /* the radio lease is held by this app */
    bool refused;           /* the lease or promiscuous mode was refused */
    char holder[24];        /* who holds it, when it is not this app */
} hb_deauth_t;

void hb_deauth_init(hb_deauth_t *w, uint16_t chan, uint32_t now_ms);
/* The lease was taken: the app may listen. Clears a refusal. */
void hb_deauth_lease(hb_deauth_t *w, uint32_t now_ms);
/* The lease could not be taken, or promiscuous mode was refused. holder names who has it, or why. */
void hb_deauth_refuse(hb_deauth_t *w, const char *holder);
/* Counts deauth and disassoc only; anything else is ignored, not counted as silence. Static: the device hands bytes,
 * so hb_deauth_frame_raw() below is the entry point, and a second public way in would be a second parser to keep. */
/* One frame straight from the callback, parsed here so the app carries no second parser: a management frame whose
 * subtype is 12 or 10 and which is long enough to hold a reason code, read with every index bounded by len. Anything
 * else is not this window's frame and changes nothing. */
void hb_deauth_frame_raw(hb_deauth_t *w, const uint8_t *f, size_t len, uint32_t now_ms);

/* Called by the app's once-a-second tick and before any read, so a stale window never reads as a live one. */
void hb_deauth_tick(hb_deauth_t *w, uint32_t now_ms);

hb_deauth_state_t hb_deauth_state(const hb_deauth_t *w, uint32_t now_ms);
const char *hb_deauth_state_name(hb_deauth_state_t s);
/* The highest severity any short window inside the 20 s window supported: it decays exactly when the burst leaves the
 * window, so a page refreshed mid-flood never reads quiet and a page refreshed after it does. */
hb_sev_t hb_deauth_held(const hb_deauth_t *w, uint32_t now_ms);
uint32_t hb_deauth_count(const hb_deauth_t *w, uint32_t now_ms);      /* deauth + disassoc in the window */
uint32_t hb_deauth_count_deauth(const hb_deauth_t *w, uint32_t now_ms);
uint32_t hb_deauth_count_prot(const hb_deauth_t *w, uint32_t now_ms);
uint32_t hb_deauth_count_bcast(const hb_deauth_t *w, uint32_t now_ms);
uint32_t hb_deauth_count_target(const hb_deauth_t *w, uint32_t now_ms);
/* The dominant reason code in the window, or false when the window holds none. */
bool hb_deauth_reason_top(const hb_deauth_t *w, uint32_t now_ms, uint8_t *code, uint32_t *n);
uint32_t hb_deauth_tx_dropped(const hb_deauth_t *w);
/* The state's sentence, exactly as the page draws it. Returns the length, or 0 when the buffer is too small. */
int hb_deauth_sentence(const hb_deauth_t *w, uint32_t now_ms, char *out, size_t cap);
