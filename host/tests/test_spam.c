// deps: ../../components/qareen/src/core/hb_spam.c ../../components/qareen/src/core/hb_ble_adv.c
// A9: the flood classifier and the window it counts in. Every case is a set of advertisements built at the offsets
// hb_ble_adv.h documents, because the question is what the counts say and not what a radio does: a normal room of
// earbuds stays quiet, a flood of distinct addresses is counted past the ring that remembers them, one address repeating
// is a rate and not a sender, and an Apple advertisement of another type is not Continuity.
#include <stdio.h>
#include <string.h>
#include "hb_spam.h"

static int failures, checks;

static void ok(const char *what, bool cond)
{
    checks++;
    if (!cond) {
        failures++;
        printf("FAIL %s\n", what);
    }
}

static void eqi(const char *what, long got, long want)
{
    checks++;
    if (got != want) {
        failures++;
        printf("FAIL %s: got %ld, want %ld\n", what, got, want);
    }
}

/* An advertisement carrying Apple's company identifier and a type octet, in the manufacturer-data element. */
static size_t apple_adv(uint8_t *b, uint8_t type)
{
    size_t at = 0;
    b[at++] = 5;                     /* length */
    b[at++] = 0xFF;                  /* manufacturer data */
    b[at++] = 0x4C;                  /* 0x004C, little endian */
    b[at++] = 0x00;
    b[at++] = type;
    b[at++] = 0x10;
    return at;
}

/* An advertisement carrying a service-data element for a 16-bit UUID. */
static size_t service_adv(uint8_t *b, uint16_t uuid)
{
    size_t at = 0;
    b[at++] = 5;
    b[at++] = 0x16;                  /* service data, 16-bit */
    b[at++] = (uint8_t)(uuid & 0xFF);
    b[at++] = (uint8_t)(uuid >> 8);
    b[at++] = 0x01;
    b[at++] = 0x02;
    return at;
}

/* Microsoft's company identifier, the Swift Pair advertiser. */
static size_t microsoft_adv(uint8_t *b)
{
    size_t at = 0;
    b[at++] = 5;
    b[at++] = 0xFF;
    b[at++] = 0x06;
    b[at++] = 0x00;
    b[at++] = 0x03;
    b[at++] = 0x01;
    return at;
}

static void mac(uint8_t out[6], unsigned n)
{
    memset(out, 0, 6);
    out[0] = 0x02;
    out[5] = (uint8_t)n;
}

int main(void)
{
    hb_ble_adv_t a;
    hb_spam_window_t w;
    uint8_t buf[32];
    uint8_t addr[6];

    /* The three classes, and the one that looks like Apple and is not. Each advertisement goes in through the window,
     * which is the only door the page has: the class a feed reports and the count it moves are the same fact read
     * twice, and a classifier tested on its own could be right while the window filed it under nothing. */
    mac(addr, 1);
    hb_spam_open(&w, 0);
    hb_ble_adv_parse(buf, apple_adv(buf, 0x0F), &a);
    eqi("Nearby Action is Apple Continuity", hb_spam_feed(&w, &a, addr, 100), HB_SPAM_APPLE_CONTINUITY);
    eqi("and it moved Apple's count", hb_spam_counts(&w, HB_SPAM_APPLE_CONTINUITY).advertisements, 1);
    hb_ble_adv_parse(buf, apple_adv(buf, 0x07), &a);
    eqi("Proximity Pairing is Apple Continuity", hb_spam_feed(&w, &a, addr, 200), HB_SPAM_APPLE_CONTINUITY);
    hb_ble_adv_parse(buf, apple_adv(buf, 0x12), &a);
    eqi("Find My is Apple's and is not a pairing flood", hb_spam_feed(&w, &a, addr, 300), HB_SPAM_NONE);
    hb_ble_adv_parse(buf, service_adv(buf, 0xFE2C), &a);
    eqi("service data 0xFE2C is Fast Pair", hb_spam_feed(&w, &a, addr, 400), HB_SPAM_FAST_PAIR);
    eqi("and Fast Pair's count is the one that moved", hb_spam_counts(&w, HB_SPAM_FAST_PAIR).advertisements, 1);
    hb_ble_adv_parse(buf, service_adv(buf, 0xFEED), &a);
    eqi("another service UUID is nothing", hb_spam_feed(&w, &a, addr, 500), HB_SPAM_NONE);
    hb_ble_adv_parse(buf, microsoft_adv(buf), &a);
    eqi("Microsoft's company identifier is Swift Pair", hb_spam_feed(&w, &a, addr, 600), HB_SPAM_SWIFT_PAIR);
    ok("the class has a word", hb_spam_class_name(HB_SPAM_FAST_PAIR) != NULL);
    ok("and an unknown class has none", hb_spam_class_name((hb_spam_class_t)9) == NULL);

    /* A normal room: one pair of earbuds advertising Fast Pair twice in twenty seconds. Two advertisements, one
     * address - the page must be able to say that and leave it quiet. */
    hb_spam_open(&w, 1000);
    hb_ble_adv_parse(buf, service_adv(buf, 0xFE2C), &a);
    mac(addr, 1);
    hb_spam_feed(&w, &a, addr, 2000);
    hb_spam_feed(&w, &a, addr, 4000);
    hb_spam_class_window_t fp = hb_spam_counts(&w, HB_SPAM_FAST_PAIR);
    eqi("a normal room is two advertisements", fp.advertisements, 2);
    eqi("from one address", fp.addresses, 1);
    eqi("and the repeat is counted as a rate, not a sender", fp.repeats, 1);
    eqi("over the window it listened to", fp.window_ms, 3000);

    /* A flood: sixty distinct addresses of one class inside twenty seconds. The ring remembers 32, and the count has to
     * say sixty - a page that printed the ring's size would understate the flood, which is the defect this case is
     * here for. */
    hb_spam_open(&w, 0);
    for (unsigned i = 0; i < 60; i++) {
        mac(addr, i + 1);
        hb_spam_feed(&w, &a, addr, 1000 + i * 100);
    }
    fp = hb_spam_counts(&w, HB_SPAM_FAST_PAIR);
    eqi("a flood counts every advertisement", fp.advertisements, 60);
    eqi("and every distinct address, past the ring", fp.addresses, 60);
    eqi("with no repeats in it", fp.repeats, 0);

    /* The ring cannot vouch for more senders than it remembers, and the page has to know that: a hundred addresses fed
     * three times each fills the 64-entry ring, and from then on a sender it forgot is counted again. The count is then
     * a floor, and this case is why the page prints "at least" instead of a number. */
    hb_spam_window_t w2;   /* its own window: the Swift Pair case below reads the 60-advertisement one */
    hb_spam_open(&w2, 0);
    for (unsigned round = 0; round < 3; round++)
        for (unsigned i = 0; i < 100; i++) {
            mac(addr, (uint8_t)(i + 1));
            hb_spam_feed(&w2, &a, addr, 1000 + round * 100 + i);
        }
    fp = hb_spam_counts(&w2, HB_SPAM_FAST_PAIR);
    eqi("every advertisement of the flood is counted", fp.advertisements, 300);
    ok("and the count of addresses is marked as a floor once the ring is full", fp.capped);
    ok("with more addresses counted than the ring holds", fp.addresses > HB_SPAM_ADDRS);

    /* The classes do not share a window: a Swift Pair flood leaves Fast Pair's count alone. */
    uint8_t buf2[32];
    hb_ble_adv_t ms;
    hb_ble_adv_parse(buf2, microsoft_adv(buf2), &ms);
    mac(addr, 200);
    hb_spam_feed(&w, &ms, addr, 8000);
    eqi("Swift Pair is counted on its own", hb_spam_counts(&w, HB_SPAM_SWIFT_PAIR).advertisements, 1);
    eqi("and Fast Pair's count is untouched", hb_spam_counts(&w, HB_SPAM_FAST_PAIR).advertisements, 60);
    eqi("Apple's class saw none of it", hb_spam_counts(&w, HB_SPAM_APPLE_CONTINUITY).advertisements, 0);
    ok("an advertisement of no class is counted nowhere", hb_spam_feed(&w, &a, addr, 9000) == HB_SPAM_FAST_PAIR);

    printf("test_spam: %d checks, %d failed\n", checks, failures);
    return failures ? 1 : 0;
}
