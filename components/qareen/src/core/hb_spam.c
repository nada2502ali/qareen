#include "hb_spam.h"

#include <string.h>

#define APPLE_COMPANY_ID 0x004C
#define MICROSOFT_COMPANY_ID 0x0006
#define FAST_PAIR_UUID 0xFE2C

/* Apple's type octet: 0x0F is Nearby Action, 0x07 is Proximity Pairing. These are the two that make a device offer to
 * pair; the other types - Find My's 0x12, Handoff's 0x0C - are Continuity too and are not a pairing flood, so they are
 * not counted here. */
#define APPLE_NEARBY_ACTION 0x0F
#define APPLE_PROXIMITY_PAIRING 0x07

static hb_spam_class_t classify(const hb_ble_adv_t *adv)
{
    if (!adv) return HB_SPAM_NONE;
    if (adv->has_company && adv->company_id == MICROSOFT_COMPANY_ID) return HB_SPAM_SWIFT_PAIR;
    if (adv->has_company && adv->company_id == APPLE_COMPANY_ID &&
        (adv->apple_type == APPLE_NEARBY_ACTION || adv->apple_type == APPLE_PROXIMITY_PAIRING))
        return HB_SPAM_APPLE_CONTINUITY;
    for (uint8_t i = 0; i < adv->n_services && i < HB_BLE_ADV_SERVICES; i++)
        if (adv->services[i] == FAST_PAIR_UUID) return HB_SPAM_FAST_PAIR;
    return HB_SPAM_NONE;
}

const char *hb_spam_class_name(hb_spam_class_t c)
{
    switch (c) {
    case HB_SPAM_APPLE_CONTINUITY: return "Apple Continuity";
    case HB_SPAM_FAST_PAIR: return "Fast Pair";
    case HB_SPAM_SWIFT_PAIR: return "Swift Pair";
    default: return NULL;
    }
}

static size_t class_index(hb_spam_class_t c)
{
    switch (c) {
    case HB_SPAM_APPLE_CONTINUITY: return 0;
    case HB_SPAM_FAST_PAIR: return 1;
    case HB_SPAM_SWIFT_PAIR: return 2;
    default: return HB_SPAM_CLASSES;
    }
}

void hb_spam_open(hb_spam_window_t *w, uint32_t now_ms)
{
    if (!w) return;
    memset(w, 0, sizeof *w);
    w->opened_ms = now_ms;
    w->last_ms = now_ms;
}

/* Has this class seen this address? The ring is small on purpose - a flood is measured by the total, not by the ring -
 * so an address that fell out of the ring counts as new when it speaks again. That errs towards over-counting a sender
 * in a very long flood, and the page prints the total it counted rather than a rate per sender, which is the number the
 * threshold is about. */
static bool seen(hb_spam_window_t *w, size_t ci, const uint8_t addr[6])
{
    for (uint8_t i = 0; i < w->addr_n[ci] && i < HB_SPAM_ADDRS; i++)
        if (memcmp(w->addr_ring[ci][i], addr, 6) == 0) return true;
    return false;
}

hb_spam_class_t hb_spam_feed(hb_spam_window_t *w, const hb_ble_adv_t *adv, const uint8_t addr[6], uint32_t now_ms)
{
    if (!w || !adv || !addr) return HB_SPAM_NONE;
    const hb_spam_class_t c = classify(adv);
    const size_t ci = class_index(c);
    if (ci >= HB_SPAM_CLASSES) return HB_SPAM_NONE;

    w->last_ms = now_ms;
    w->per[ci].window_ms = now_ms - w->opened_ms;
    w->per[ci].advertisements++;
    if (seen(w, ci, addr)) {
        w->per[ci].repeats++;
        return c;
    }
    w->per[ci].addresses++;
    if (w->addr_n[ci] < HB_SPAM_ADDRS) {
        memcpy(w->addr_ring[ci][w->addr_n[ci]], addr, 6);
        w->addr_n[ci]++;
    } else {
        w->per[ci].capped = true;   /* the ring cannot tell a new sender from one it forgot */
    }
    return c;
}

hb_spam_class_window_t hb_spam_counts(const hb_spam_window_t *w, hb_spam_class_t c)
{
    hb_spam_class_window_t zero;
    memset(&zero, 0, sizeof zero);
    if (!w) return zero;
    const size_t ci = class_index(c);
    if (ci >= HB_SPAM_CLASSES) return zero;
    hb_spam_class_window_t out = w->per[ci];
    out.window_ms = (w->last_ms > w->opened_ms) ? (w->last_ms - w->opened_ms) : 0;
    return out;
}
