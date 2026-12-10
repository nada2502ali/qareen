// PN532 reader protocol. See hb_pn532.h for why this file exists and what the transport is.
#include "hb_pn532.h"
#include <string.h>

#define PN532_HOST_TO_READER 0xD4u
#define PN532_READER_TO_HOST 0xD5u
#define PN532_CMD_IN_LIST_PASSIVE 0x4Au
/* The reader answers a command with the command byte plus one, so the response to
 * InListPassiveTarget is 0x4B. Comparing the answer against the command byte instead was a bug
 * this suite found on its first run: every real answer was refused as "answered something else". */
#define PN532_RSP_IN_LIST_PASSIVE 0x4Bu
#define PN532_BRTY_106K_TYPE_A   0x00u

const char *hb_pn532_outcome_name(hb_pn532_outcome_t o)
{
    switch (o) {
    case HB_PN532_TAG:            return "tag read";
    case HB_PN532_NO_TAG:         return "no tag in the field";
    case HB_PN532_ACK_TIMEOUT:    return "the reader did not acknowledge";
    case HB_PN532_ANSWER_TIMEOUT: return "the reader acknowledged and did not answer";
    case HB_PN532_BAD_FRAME:      return "the bytes on the bus are not a frame";
    case HB_PN532_BAD_ANSWER:     return "the reader answered something else";
    case HB_PN532_IO:             return "the bus refused the transfer";
    }
    return "unknown";
}

size_t hb_pn532_frame(uint8_t *out, size_t n, const uint8_t *body, size_t body_n)
{
    if (!out || !body || body_n == 0 || body_n > 255) return 0;
    const size_t total = 3 + 1 + 1 + body_n + 1 + 1;
    if (n < total) return 0;
    out[0] = 0x00;
    out[1] = 0x00;
    out[2] = 0xFF;
    out[3] = (uint8_t)body_n;
    out[4] = (uint8_t)(~body_n + 1);       /* LCS: LEN + LCS == 0 */
    uint8_t sum = 0;
    for (size_t i = 0; i < body_n; i++) {
        out[5 + i] = body[i];
        sum = (uint8_t)(sum + body[i]);
    }
    out[5 + body_n] = (uint8_t)(~sum + 1); /* DCS: the body sums to zero with it */
    out[6 + body_n] = 0x00;                /* postamble */
    return total;
}

/* Read a frame back. On HB_PN532_TAG-like success the body (TFI first) is pointed at inside buf, so the
 * caller must keep buf alive; ack is set when the bytes are the reader's six byte ACK, which carries no
 * body. Static because the only caller that ships is hb_pn532_read_uid below, and a public decoder with
 * no caller outside its own file is the shape the caller gate refuses: the frame cases are exercised
 * through the public read path in host/tests/test_pn532.c, which is where they belong. */
static hb_pn532_outcome_t hb_pn532_unframe(const uint8_t *buf, size_t n,
                                           const uint8_t **body, size_t *body_n, bool *ack)
{
    if (body) *body = NULL;
    if (body_n) *body_n = 0;
    if (ack) *ack = false;
    if (!buf || n < 6) return HB_PN532_BAD_FRAME;

    /* The reader's acknowledgement is its own six byte shape and carries no body. Recognised
     * before the general parse because it would otherwise read as a zero length frame whose DCS
     * lands outside the buffer. */
    static const uint8_t ACK[6] = { 0x00, 0x00, 0xFF, 0x00, 0xFF, 0x00 };
    if (n == 6 && memcmp(buf, ACK, 6) == 0) {
        if (ack) *ack = true;
        return HB_PN532_TAG;   /* parsed; the caller decides what an ACK means in context */
    }

    if (buf[0] != 0x00 || buf[1] != 0x00 || buf[2] != 0xFF) return HB_PN532_BAD_FRAME;
    const size_t len = buf[3];
    if (((unsigned)(buf[3] + buf[4]) & 0xFFu) != 0) return HB_PN532_BAD_FRAME;   /* LEN + LCS == 0, in one byte */
    if (len == 0) return HB_PN532_BAD_FRAME;
    const size_t total = 3 + 1 + 1 + len + 1 + 1;
    if (n < total) return HB_PN532_BAD_FRAME;
    uint8_t sum = 0;
    for (size_t i = 0; i < len; i++) sum = (uint8_t)(sum + buf[5 + i]);
    if ((uint8_t)(sum + buf[5 + len]) != 0) return HB_PN532_BAD_FRAME;  /* DCS */
    if (buf[6 + len] != 0x00) return HB_PN532_BAD_FRAME;               /* postamble */
    if (body) *body = buf + 5;
    if (body_n) *body_n = len;
    return HB_PN532_TAG;
}

hb_pn532_outcome_t hb_pn532_read_uid(const hb_pn532_bus_t *bus,
                                     uint8_t *uid, size_t uid_n, size_t *uid_len,
                                     int timeout_ms)
{
    if (uid_len) *uid_len = 0;
    if (!bus || !bus->write || !bus->read || !uid || uid_n == 0) return HB_PN532_IO;

    /* One tag, 106 kbps type A: the only target type this build reads. MaxTg 1 because a field
     * with two tags would otherwise return whichever the reader picked, and a UID shown as "the"
     * tag's when there are two is the kind of answer this project keeps having to withdraw. */
    const uint8_t body[4] = { PN532_HOST_TO_READER, PN532_CMD_IN_LIST_PASSIVE, 0x01, PN532_BRTY_106K_TYPE_A };
    uint8_t frame[16];
    const size_t fn = hb_pn532_frame(frame, sizeof(frame), body, sizeof(body));
    if (fn == 0) return HB_PN532_IO;
    if (bus->write(bus->ctx, frame, fn) != 0) return HB_PN532_IO;

    uint8_t rx[64];
    size_t got = 0;
    if (bus->read(bus->ctx, rx, sizeof(rx), &got, timeout_ms) != 0) return HB_PN532_IO;
    if (got == 0) return HB_PN532_ACK_TIMEOUT;

    const uint8_t *rb = NULL;
    size_t rbn = 0;
    bool ack = false;
    if (hb_pn532_unframe(rx, got, &rb, &rbn, &ack) != HB_PN532_TAG) return HB_PN532_BAD_FRAME;
    if (!ack) {
        /* Some transports hand back the answer in the same read. An answer without the ACK in
         * front of it is still an answer; it is the frame that matters. */
    } else {
        got = 0;
        if (bus->read(bus->ctx, rx, sizeof(rx), &got, timeout_ms) != 0) return HB_PN532_IO;
        if (got == 0) return HB_PN532_ANSWER_TIMEOUT;
        if (hb_pn532_unframe(rx, got, &rb, &rbn, &ack) != HB_PN532_TAG) return HB_PN532_BAD_FRAME;
        if (ack) return HB_PN532_BAD_ANSWER;
    }

    if (rbn < 3 || rb[0] != PN532_READER_TO_HOST || rb[1] != PN532_RSP_IN_LIST_PASSIVE)
        return HB_PN532_BAD_ANSWER;
    const size_t targets = rb[2];
    if (targets == 0) return HB_PN532_NO_TAG;
    /* Tg, SENS_RES(2), SEL_RES(1), NFCIDLength, NFCID */
    if (rbn < 8) return HB_PN532_BAD_ANSWER;
    const size_t idlen = rb[7];
    if (idlen == 0 || idlen > HB_PN532_UID_MAX) return HB_PN532_BAD_ANSWER;
    if (rbn < 8 + idlen) return HB_PN532_BAD_ANSWER;
    const size_t copy = idlen < uid_n ? idlen : uid_n;
    memcpy(uid, rb + 8, copy);
    if (uid_len) *uid_len = copy;
    return HB_PN532_TAG;
}

size_t hb_pn532_uid_hex(const uint8_t *uid, size_t uid_len, char *out, size_t n)
{
    static const char HEX[] = "0123456789ABCDEF";
    if (!uid || !out || uid_len == 0 || uid_len > HB_PN532_UID_MAX) return 0;
    if (n < uid_len * 2 + 1) return 0;
    for (size_t i = 0; i < uid_len; i++) {
        out[i * 2] = HEX[uid[i] >> 4];
        out[i * 2 + 1] = HEX[uid[i] & 0x0F];
    }
    out[uid_len * 2] = 0;
    return uid_len * 2;
}
