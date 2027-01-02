#pragma once
/* A9: advertising floods in the three payload classes that make phones and laptops offer to pair, classified and counted
 * in core so a host test can feed a flood without a radio.
 *
 * The discriminator is not one packet. A pair of earbuds advertises Fast Pair and is not an attack; sixty addresses
 * advertising it inside twenty seconds is. So this file holds two things and answers two questions:
 *   the classifier - which of the three classes, if any, this advertisement belongs to, from the fields hb_ble_adv.h
 *                    already parses;
 *   the window     - how many advertisements and how many distinct addresses of each class have been seen, and for how
 *                    long, which is the measurement the page's sentence is made of.
 *
 * The three classes and the octets that identify them are the published ones: Apple's Continuity payloads carry the
 * company identifier 0x004C and a type octet - 0x0F Nearby Action, 0x07 Proximity Pairing; Google's Fast Pair is
 * service data for the 16-bit UUID 0xFE2C; Microsoft's Swift Pair carries the company identifier 0x0006. A class this
 * build does not name is not counted here, and the page says so rather than implying the airspace is clean.
 *
 * An advertisement is attacker-controlled, and every field read here comes from hb_ble_adv_parse(), which bounds every
 * one of them against the bytes actually received. Nothing in this file reads the advertisement itself. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "hb_ble_adv.h"

#define HB_SPAM_CLASSES 3
/* Distinct addresses remembered per class. The count is not capped by this: an address past the ring is still counted
 * in the advertisement total and in the distinct-address total, which is the number a flood is measured by. A page that
 * said "24" because its table held 24 rows would understate the flood, and that is the defect this ring exists to
 * avoid. */
#define HB_SPAM_ADDRS 64

typedef enum {
    HB_SPAM_NONE = 0,
    HB_SPAM_APPLE_CONTINUITY,
    HB_SPAM_FAST_PAIR,
    HB_SPAM_SWIFT_PAIR
} hb_spam_class_t;

/* Which class this advertisement belongs to, or HB_SPAM_NONE. Only the identifying field decides: a bare Apple company
 * identifier is not Continuity (an iPhone advertises Apple's identifier with other type octets), and a service UUID on
 * its own is not Fast Pair unless it is 0xFE2C. */

/* The words for a class, for the page and for the record. An unknown class returns NULL. */
const char *hb_spam_class_name(hb_spam_class_t c);

typedef struct {
    uint32_t window_ms;        /* how long the window has been open */
    uint16_t advertisements;   /* every advertisement of this class seen in it */
    uint16_t addresses;        /* every distinct address seen, past the ring that remembers them */
    uint16_t repeats;          /* advertisements from an address already counted: a rate, not a new sender */
    /* True once more distinct addresses have arrived than the ring remembers. From then on a sender that fell out of
     * the ring is counted again as new, so `addresses` is a floor and the page says "at least" rather than printing a
     * number the ring cannot vouch for. The first version printed it as a count: a flood from 61 senders read as 144
     * addresses, which the frame caught before a reader did. */
    bool capped;
} hb_spam_class_window_t;

typedef struct {
    uint32_t opened_ms;
    uint32_t last_ms;
    hb_spam_class_window_t per[HB_SPAM_CLASSES];
    uint8_t addr_ring[HB_SPAM_CLASSES][HB_SPAM_ADDRS][6];
    uint8_t addr_n[HB_SPAM_CLASSES];
} hb_spam_window_t;

/* Open a window at time `now_ms`. Clears everything. */
void hb_spam_open(hb_spam_window_t *w, uint32_t now_ms);

/* Feed one advertisement, received at `now_ms` from `addr`. Returns the class it was counted under, or HB_SPAM_NONE.
 * The window's span is `now_ms - opened_ms`, so a page can print the rate over the time it actually listened. */
hb_spam_class_t hb_spam_feed(hb_spam_window_t *w, const hb_ble_adv_t *adv, const uint8_t addr[6], uint32_t now_ms);

/* The counts for a class, or a zeroed window when the class is not one of the three. */
hb_spam_class_window_t hb_spam_counts(const hb_spam_window_t *w, hb_spam_class_t c);
