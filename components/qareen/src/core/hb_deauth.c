/* A1 DEAUTH WATCH: the window and the state. See hb_deauth.h for the rules this file keeps. */
#include "hb_deauth.h"
#include <stdio.h>
#include <string.h>

static void bucket_roll(hb_deauth_t *w, uint32_t sec)
{
    const unsigned i = (unsigned)(sec % HB_DEAUTH_WINDOW_S);
    if (w->epoch[i] == sec + 1u) return;   /* the same second again: keep counting into it */
    w->epoch[i] = sec + 1u;                /* epoch is stored +1 so that 0 means "never written" */
    w->deauth[i] = w->disassoc[i] = w->prot[i] = w->bcast[i] = w->target[i] = 0;
}

/* Sum of one counter over the `span` seconds ending at `sec_end` inclusive. A bucket whose epoch has fallen out of the
 * span contributes nothing, which is how the window forgets without a clearing pass. */
static uint32_t sum_span(const hb_deauth_t *w, const uint16_t *b, uint32_t sec_end, uint32_t span)
{
    uint32_t total = 0;
    for (uint32_t k = 0; k < span; k++) {
        const uint32_t sec = sec_end - k;
        const unsigned i = (unsigned)(sec % HB_DEAUTH_WINDOW_S);
        if (w->epoch[i] == sec + 1u) total += b[i];
    }
    return total;
}

static uint32_t window_total(const hb_deauth_t *w, uint32_t now_ms)
{
    const uint32_t sec = now_ms / 1000u;
    return sum_span(w, w->deauth, sec, HB_DEAUTH_WINDOW_S) + sum_span(w, w->disassoc, sec, HB_DEAUTH_WINDOW_S);
}

static bool is_broadcast(const uint8_t a[6])
{
    for (int i = 0; i < 6; i++) if (a[i] != 0xFF) return false;
    return true;
}

static void tx_note(hb_deauth_t *w, const uint8_t addr[6])
{
    for (unsigned i = 0; i < HB_DEAUTH_TX_MAX; i++) {
        if (w->tx[i].n && memcmp(w->tx[i].addr, addr, 6) == 0) { w->tx[i].n++; return; }
    }
    for (unsigned i = 0; i < HB_DEAUTH_TX_MAX; i++) {
        if (w->tx[i].n == 0) { memcpy(w->tx[i].addr, addr, 6); w->tx[i].n = 1; return; }
    }
    /* Stated, not truncated silently: the page says "more than 8" and the count says how many it could not keep. */
    w->tx_dropped++;
}

static void reason_note(hb_deauth_t *w, uint8_t code)
{
    for (unsigned i = 0; i < HB_DEAUTH_REASON_MAX; i++) {
        if (w->reason_n[i] && w->reason[i] == code) { w->reason_n[i]++; return; }
    }
    for (unsigned i = 0; i < HB_DEAUTH_REASON_MAX; i++) {
        if (w->reason_n[i] == 0) { w->reason[i] = code; w->reason_n[i] = 1; return; }
    }
    /* The list is the four most useful codes, not every code: a code past it is dropped rather than displacing one
     * that is already counted. */
}

void hb_deauth_init(hb_deauth_t *w, uint16_t chan, uint32_t now_ms)
{
    if (!w) return;
    memset(w, 0, sizeof *w);
    w->chan = chan;
    w->start_ms = now_ms;
}

void hb_deauth_lease(hb_deauth_t *w, uint32_t now_ms)
{
    if (!w) return;
    w->lease = true;
    w->refused = false;
    w->holder[0] = 0;
    w->start_ms = now_ms;
}

void hb_deauth_refuse(hb_deauth_t *w, const char *holder)
{
    if (!w) return;
    w->lease = false;
    w->refused = true;
    if (holder && holder[0]) {
        size_t n = strlen(holder);
        if (n >= sizeof w->holder) n = sizeof w->holder - 1;
        memcpy(w->holder, holder, n);
        w->holder[n] = 0;
    } else {
        w->holder[0] = 0;
    }
}

static void hb_deauth_frame(hb_deauth_t *w, const hb_frame_t *f, uint32_t now_ms)
{
    if (!w || !f) return;
    const uint32_t sec = now_ms / 1000u;
    bucket_roll(w, sec);
    const unsigned i = (unsigned)(sec % HB_DEAUTH_WINDOW_S);
    /* A switch rather than an early return: a beacon or a probe reaching this callback is not this window's frame, and
     * the place that says so is the default below, in one line, instead of an exit a reader has to reconstruct. */
    switch (f->type) {
    case HB_FR_DEAUTH:
        w->deauth[i]++;
        if (is_broadcast(f->dst)) w->bcast[i]++;
        else w->target[i]++;
        if (f->protected_frame) w->prot[i]++;
        break;
    case HB_FR_DISASSOC:
        /* Counted as a disassociation: the reason field of subtype 10 is a different code space from subtype 12's, and
         * adding them into one number is how a page reports a reason nobody sent. */
        w->disassoc[i]++;
        break;
    default:
        /* Beacons and probes are other rules' business; this window counts only the two that disconnect a client. */
        return;
    }
    reason_note(w, f->reason);
    tx_note(w, f->src);
    w->last_frame_ms = now_ms;
}

/* A management frame this window counts, or false: the caller's frame is the reason a frame is not counted, so the
 * reasons are named here rather than folded into one refusal. */
static bool frame_from_raw(const uint8_t *f, size_t len, uint16_t chan, uint32_t now_ms, hb_frame_t *out)
{
    if (len < 24) return false;                       /* shorter than a management header */
    const uint16_t fc = (uint16_t)(f[0] | (f[1] << 8));
    if (((fc >> 2) & 3) != 0) return false;           /* not a management frame */
    const uint8_t sub = (uint8_t)((fc >> 4) & 0xF);
    if (sub != 12 && sub != 10) return false;         /* not a deauthentication or a disassociation */
    if (len < 26) return false;                       /* no reason code: not a whole frame */
    memset(out, 0, sizeof *out);
    out->type = sub == 12 ? HB_FR_DEAUTH : HB_FR_DISASSOC;
    out->reason = f[24];
    memcpy(out->dst, f + 4, 6);                       /* address 1, the receiver */
    memcpy(out->src, f + 10, 6);                      /* address 2, the transmitter */
    memcpy(out->bssid, f + 16, 6);                    /* address 3 */
    out->protected_frame = (fc & 0x4000u) != 0;       /* the Protected Frame bit */
    out->chan = chan;
    out->ts_ms = now_ms;
    return true;
}

void hb_deauth_frame_raw(hb_deauth_t *w, const uint8_t *f, size_t len, uint32_t now_ms)
{
    if (!w || !f) return;
    hb_frame_t fr;
    if (!frame_from_raw(f, len, w->chan, now_ms, &fr)) return;
    hb_deauth_frame(w, &fr, now_ms);
}

void hb_deauth_tick(hb_deauth_t *w, uint32_t now_ms)
{
    if (!w) return;
    /* The window forgets by epoch, so the tick's only job is the two lists that have no per-second home: when the
     * window holds no frame at all, the reasons and transmitters it held are no longer in any window. */
    if (window_total(w, now_ms) == 0) {
        memset(w->tx, 0, sizeof w->tx);
        memset(w->reason, 0, sizeof w->reason);
        memset(w->reason_n, 0, sizeof w->reason_n);
        w->tx_dropped = 0;
    }
}

hb_deauth_state_t hb_deauth_state(const hb_deauth_t *w, uint32_t now_ms)
{
    if (!w) return HB_DEAUTH_REFUSED;
    if (!w->lease || w->refused) return HB_DEAUTH_REFUSED;
    /* Zero frames is not quiet: until the window has run there is nothing to report either way, and after it has run
     * with nothing in it the state is UNMEASURED, with its duration, for as long as that holds. */
    if (window_total(w, now_ms) == 0 && now_ms - w->start_ms >= HB_DEAUTH_WINDOW_S * 1000u) return HB_DEAUTH_UNMEASURED;
    return HB_DEAUTH_LISTENING;
}

const char *hb_deauth_state_name(hb_deauth_state_t s)
{
    switch (s) {
    case HB_DEAUTH_LISTENING: return "LISTENING";
    case HB_DEAUTH_REFUSED: return "REFUSED";
    case HB_DEAUTH_UNMEASURED: return "UNMEASURED";
    }
    return "UNMEASURED"; /* a state this build does not know is not drawn as a good one */
}

hb_sev_t hb_deauth_held(const hb_deauth_t *w, uint32_t now_ms)
{
    if (!w) return HB_SEV_NONE;
    const uint32_t sec = now_ms / 1000u;
    uint32_t best = 0;
    /* Every short window that ends inside the long window: the highest rate the last 20 s supported, which is what a
     * page drawn mid-flood and a page drawn just after it must disagree about. */
    for (uint32_t end = sec - (sec > HB_DEAUTH_WINDOW_S ? HB_DEAUTH_WINDOW_S - 1u : sec); end <= sec; end++) {
        const uint32_t r = sum_span(w, w->deauth, end, HB_DEAUTH_SHORT_S) +
                           sum_span(w, w->disassoc, end, HB_DEAUTH_SHORT_S);
        if (r > best) best = r;
    }
    if (best >= HB_DEAUTH_ALERT_RATE) return HB_SEV_ALERT;
    if (best >= HB_DEAUTH_WATCH_RATE) return HB_SEV_WATCH;
    return HB_SEV_NONE;
}

uint32_t hb_deauth_count(const hb_deauth_t *w, uint32_t now_ms)
{
    return w ? window_total(w, now_ms) : 0;
}

uint32_t hb_deauth_count_deauth(const hb_deauth_t *w, uint32_t now_ms)
{
    return w ? sum_span(w, w->deauth, now_ms / 1000u, HB_DEAUTH_WINDOW_S) : 0;
}

uint32_t hb_deauth_count_prot(const hb_deauth_t *w, uint32_t now_ms)
{
    return w ? sum_span(w, w->prot, now_ms / 1000u, HB_DEAUTH_WINDOW_S) : 0;
}

uint32_t hb_deauth_count_bcast(const hb_deauth_t *w, uint32_t now_ms)
{
    return w ? sum_span(w, w->bcast, now_ms / 1000u, HB_DEAUTH_WINDOW_S) : 0;
}

uint32_t hb_deauth_count_target(const hb_deauth_t *w, uint32_t now_ms)
{
    return w ? sum_span(w, w->target, now_ms / 1000u, HB_DEAUTH_WINDOW_S) : 0;
}

bool hb_deauth_reason_top(const hb_deauth_t *w, uint32_t now_ms, uint8_t *code, uint32_t *n)
{
    if (!w) return false;
    if (window_total(w, now_ms) == 0) return false;   /* the list is not in any window any more */
    unsigned best = 0;
    for (unsigned i = 1; i < HB_DEAUTH_REASON_MAX; i++) if (w->reason_n[i] > w->reason_n[best]) best = i;
    if (!w->reason_n[best]) return false;
    if (code) *code = w->reason[best];
    if (n) *n = w->reason_n[best];
    return true;
}

uint32_t hb_deauth_tx_dropped(const hb_deauth_t *w)
{
    return w ? w->tx_dropped : 0;
}

int hb_deauth_sentence(const hb_deauth_t *w, uint32_t now_ms, char *out, size_t cap)
{
    if (!w || !out || cap == 0) return 0;
    int n = 0;
    switch (hb_deauth_state(w, now_ms)) {
    case HB_DEAUTH_LISTENING:
        n = snprintf(out, cap, "listening on channel %u, 2.4 GHz only", (unsigned)w->chan);
        break;
    case HB_DEAUTH_REFUSED:
        if (w->holder[0]) n = snprintf(out, cap, "radio refused, held by %s", w->holder);
        else n = snprintf(out, cap, "radio refused, nothing is being listened to");
        break;
    case HB_DEAUTH_UNMEASURED: {
        const uint32_t dur = (now_ms - w->start_ms) / 1000u;
        n = snprintf(out, cap, "no frame in %u s on channel %u, not the same as quiet",
                     (unsigned)dur, (unsigned)w->chan);
        break;
    }
    }
    if (n < 0 || (size_t)n >= cap) return 0;   /* a shortened sentence is a different claim */
    return n;
}
