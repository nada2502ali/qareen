// deps: ../../components/qareen/src/core/hb_pn532.c
// The PN532 conversation, driven by bytes rather than by a reader: every case below is an answer
// the chip can give, including the ones that used to be reported as one another (Q576).
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "hb_pn532.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* --- a chip made of bytes ------------------------------------------------- */
typedef struct {
    uint8_t rx[64];      /* what the reader answers, in order */
    size_t  rx_n;
    size_t  pos;
    bool    fail_write;
} chip_t;

static int chip_write(void *ctx, const uint8_t *b, size_t n)
{
    chip_t *c = ctx;
    (void)b; (void)n;
    c->pos = 0;
    return c->fail_write ? -1 : 0;
}

static int chip_read(void *ctx, uint8_t *b, size_t n, size_t *got, int timeout_ms)
{
    chip_t *c = ctx;
    (void)timeout_ms;
    *got = 0;
    if (c->pos >= c->rx_n) return 0;             /* the window closed with nothing */
    /* One frame per read, which is the transport contract the device side implements: the status
     * byte in front of a frame says how long the frame is, so a read that returned the ack and the
     * answer glued together would be testing a reader that does not exist. */
    size_t avail = c->rx_n - c->pos;
    const uint8_t *p = c->rx + c->pos;
    size_t want = avail;
    if (avail >= 6 && p[0] == 0x00 && p[1] == 0x00 && p[2] == 0xFF) {
        if (p[3] == 0) want = 6;                 /* the acknowledgement */
        else if (avail >= 5) want = (size_t)p[3] + 7;
    }
    if (want > avail) want = avail;
    size_t take = want < n ? want : n;
    memcpy(b, c->rx + c->pos, take);
    c->pos += take;
    *got = take;
    return 0;
}

static void chip_ack(chip_t *c)
{
    static const uint8_t ACK[6] = { 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00 };
    memcpy(c->rx + c->rx_n, ACK, 6);
    c->rx_n += 6;
}

/* Append one answer frame: D5 4B NbTg [Tg SENS(2) SEL idlen uid] */
static void chip_answer(chip_t *c, uint8_t nbtg, const uint8_t *uid, size_t len)
{
    uint8_t body[8 + HB_PN532_UID_MAX];
    size_t bn = 0;
    body[bn++] = 0xD5; body[bn++] = 0x4B; body[bn++] = nbtg;
    if (nbtg) {
        body[bn++] = 0x01; body[bn++] = 0x00; body[bn++] = 0x04; body[bn++] = 0x08;
        body[bn++] = (uint8_t)len;
        memcpy(body + bn, uid, len); bn += len;
    }
    c->rx_n += hb_pn532_frame(c->rx + c->rx_n, sizeof(c->rx) - c->rx_n, body, bn);
}

static void chip_reset(chip_t *c) { memset(c, 0, sizeof *c); }

static hb_pn532_outcome_t poll(chip_t *c, uint8_t *uid, size_t *len)
{
    hb_pn532_bus_t bus = { chip_write, chip_read, c };
    return hb_pn532_read_uid(&bus, uid, HB_PN532_UID_MAX, len, 100);
}

int main(void)
{
    /* 1. the frame the command goes out in, byte for byte */
    {
        const uint8_t body[4] = { 0xD4, 0x4A, 0x01, 0x00 };
        uint8_t f[16];
        const size_t n = hb_pn532_frame(f, sizeof f, body, sizeof body);
        static const uint8_t WANT[11] = { 0x00, 0x00, 0xFF, 0x04, 0xFC, 0xD4, 0x4A, 0x01, 0x00, 0xE1, 0x00 };
        check("the InListPassiveTarget frame is the documented one", n == 11 && memcmp(f, WANT, 11) == 0);
        check("a buffer one byte short is refused", hb_pn532_frame(f, 10, body, sizeof body) == 0);
        check("an empty body is refused", hb_pn532_frame(f, sizeof f, body, 0) == 0);
    }

    /* 2. the four ways the bytes can be wrong, driven through the public read path rather than through the
     * decoder: each case is a chip that answers with a frame the codec has to refuse, and the call has to say
     * so. The decoder is static, so a case can only be written the way a reader would meet it. */
    {
        static const uint8_t UID[4] = { 0x04, 0xA2, 0xB3, 0xC4 };
        static const uint8_t BODY[8] = { 0xD5, 0x4B, 0x01, 0x01, 0x00, 0x04, 0x08, 0x04 };
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        chip_t c;

        /* the well formed answer, for the one case that must pass */
        chip_reset(&c); chip_ack(&c); chip_answer(&c, 1, UID, 4);
        check("a frame the codec wrote reads back through the reader", poll(&c, uid, &len) == HB_PN532_TAG
              && len == 4 && memcmp(uid, UID, 4) == 0);

        /* and the same answer with one byte wrong, four ways */
        const struct { const char *what; int at; uint8_t x; } cases[] = {
            { "a wrong DCS is not a frame", -2, 0xFF },
            { "a wrong preamble is not a frame", 2, 0xFE },
            { "a wrong LCS is not a frame", 4, 0x01 },
        };
        for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
            chip_reset(&c); chip_ack(&c);
            const size_t off = c.rx_n;
            const size_t fn = hb_pn532_frame(c.rx + c.rx_n, sizeof(c.rx) - c.rx_n, BODY, sizeof BODY);
            c.rx_n += fn;
            const int at = cases[i].at < 0 ? (int)off + (int)fn + cases[i].at : (int)off + cases[i].at;
            c.rx[at] ^= cases[i].x;
            check(cases[i].what, poll(&c, uid, &len) == HB_PN532_BAD_FRAME);
        }
        /* cut short: the length byte still promises a body the chip never sends */
        chip_reset(&c); chip_ack(&c);
        const size_t off = c.rx_n;
        const size_t fn = hb_pn532_frame(c.rx + c.rx_n, sizeof(c.rx) - c.rx_n, BODY, sizeof BODY);
        c.rx_n += fn - 1;
        (void)off;
        check("a frame cut short is not a frame", poll(&c, uid, &len) == HB_PN532_BAD_FRAME);
    }

    /* 3. a four byte tag */
    {
        chip_t c; chip_reset(&c);
        static const uint8_t UID[4] = { 0x04, 0xA2, 0xB3, 0xC4 };
        chip_ack(&c); chip_answer(&c, 1, UID, 4);
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        check("a tag answers with its uid", poll(&c, uid, &len) == HB_PN532_TAG && len == 4 && memcmp(uid, UID, 4) == 0);
        char hex[24];
        check("the uid prints as upper case hex", hb_pn532_uid_hex(uid, len, hex, sizeof hex) == 8 && strcmp(hex, "04A2B3C4") == 0);
        check("a buffer too small for the hex is refused", hb_pn532_uid_hex(uid, len, hex, 8) == 0);
    }

    /* 4. a seven byte tag, and the longest the standard allows */
    {
        chip_t c; chip_reset(&c);
        static const uint8_t UID[7] = { 0x04, 0x11, 0x22, 0x33, 0x44, 0x55, 0x66 };
        chip_ack(&c); chip_answer(&c, 1, UID, 7);
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        check("a seven byte uid is read whole", poll(&c, uid, &len) == HB_PN532_TAG && len == 7 && memcmp(uid, UID, 7) == 0);
    }

    /* 5. the answers that are not a tag, each its own fact */
    {
        chip_t c; chip_reset(&c);
        chip_ack(&c); chip_answer(&c, 0, NULL, 0);
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        check("an empty field says so rather than failing", poll(&c, uid, &len) == HB_PN532_NO_TAG);
    }
    {
        chip_t c; chip_reset(&c);            /* nothing at all comes back */
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        check("a reader that never acknowledges is its own outcome", poll(&c, uid, &len) == HB_PN532_ACK_TIMEOUT);
    }
    {
        chip_t c; chip_reset(&c);
        chip_ack(&c);                        /* acknowledged, then silence */
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        check("acknowledged and silent is not the same as silent", poll(&c, uid, &len) == HB_PN532_ANSWER_TIMEOUT);
    }
    {
        chip_t c; chip_reset(&c);
        chip_ack(&c);
        const uint8_t body[4] = { 0xD5, 0x4C, 0x00, 0x00 };   /* a different command's answer */
        c.rx_n += hb_pn532_frame(c.rx + c.rx_n, sizeof(c.rx) - c.rx_n, body, sizeof body);
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        check("an answer to another command is refused", poll(&c, uid, &len) == HB_PN532_BAD_ANSWER);
    }
    {
        chip_t c; chip_reset(&c);
        chip_ack(&c);
        /* D5 4B 01 01 00 04 08 0B - an eleven byte uid, longer than the standard's ten */
        const uint8_t body[9] = { 0xD5, 0x4B, 0x01, 0x01, 0x00, 0x04, 0x08, 0x0B, 0x01 };
        c.rx_n += hb_pn532_frame(c.rx + c.rx_n, sizeof(c.rx) - c.rx_n, body, sizeof body);
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        check("a uid longer than the standard allows is refused", poll(&c, uid, &len) == HB_PN532_BAD_ANSWER);
    }
    {
        chip_t c; chip_reset(&c);
        chip_ack(&c);
        /* declares four bytes of uid and carries two */
        const uint8_t body[10] = { 0xD5, 0x4B, 0x01, 0x01, 0x00, 0x04, 0x08, 0x04, 0xAA, 0xBB };
        c.rx_n += hb_pn532_frame(c.rx + c.rx_n, sizeof(c.rx) - c.rx_n, body, sizeof body);
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        check("an answer shorter than its own length byte is refused", poll(&c, uid, &len) == HB_PN532_BAD_ANSWER);
    }

    /* 6. the bus itself */
    {
        chip_t c; chip_reset(&c); c.fail_write = true;
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        check("a bus that refuses the write says so", poll(&c, uid, &len) == HB_PN532_IO);
        hb_pn532_bus_t none = { NULL, NULL, NULL };
        check("a bus with no transport is not polled", hb_pn532_read_uid(&none, uid, sizeof uid, &len, 10) == HB_PN532_IO);
    }

    /* 7. an answer that arrives without an acknowledgement in front of it is still an answer */
    {
        chip_t c; chip_reset(&c);
        static const uint8_t UID[4] = { 0x01, 0x02, 0x03, 0x04 };
        chip_answer(&c, 1, UID, 4);
        uint8_t uid[HB_PN532_UID_MAX]; size_t len = 0;
        check("an answer with no ack is read", poll(&c, uid, &len) == HB_PN532_TAG && len == 4);
    }

    printf("%d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
