// PN532 reader protocol, no hardware dependencies.
//
// The reader is a PN532 on I2C at 0x24. Until now the tree only ever probed that address: the
// board added an "nfc" module and hb_hal_nfc_poll() answered HB_ERR_NOT_IMPL without a byte
// crossing the bus (Q576, claim C14). This file is the conversation the probe never had, kept
// free of esp-idf so it can be driven by a suite and by the render harness.
//
// The transport is supplied by the caller: the device build hands it i2c_master_* calls, the
// harness hands it a scripted chip, and a suite hands it bytes. Nothing here knows which.
#pragma once
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

/* The standard allows a 4, 7 or 10 byte UID; the largest is what a buffer must hold. */
#define HB_PN532_UID_MAX 10

/* What a poll found. Every value is a different fact, because the page has to say which one
 * happened: "no tag in the field" and "the reader did not answer" are not the same sentence and
 * the operator does something different about each (Q576 is this project's own record of
 * collapsing them). */
typedef enum {
    HB_PN532_TAG = 0,      /* a tag answered; the uid is in the buffer */
    HB_PN532_NO_TAG,       /* the reader answered and nothing is in the field */
    HB_PN532_ACK_TIMEOUT,  /* the command went out and the reader never acknowledged it */
    HB_PN532_ANSWER_TIMEOUT, /* acknowledged, then no answer frame inside the window */
    HB_PN532_BAD_FRAME,    /* the bytes on the wire are not a PN532 frame */
    HB_PN532_BAD_ANSWER,   /* a frame, but not the answer to InListPassiveTarget */
    HB_PN532_IO,           /* the bus refused the transfer */
} hb_pn532_outcome_t;

const char *hb_pn532_outcome_name(hb_pn532_outcome_t o);

/* The transport. write() sends one complete frame. read() waits up to timeout_ms for the reader
 * to have a frame ready and copies it into buf, setting *got to the byte count; *got == 0 means
 * the window closed with nothing to read, which is a fact about the reader rather than an error.
 * Both return 0 on success and non-zero when the bus itself failed. */
typedef struct hb_pn532_bus {
    int (*write)(void *ctx, const uint8_t *buf, size_t n);
    int (*read)(void *ctx, uint8_t *buf, size_t n, size_t *got, int timeout_ms);
    void *ctx;
} hb_pn532_bus_t;

/* Wrap body (TFI first) into a PN532 frame: 00 00 FF LEN LCS body DCS 00.
 * Returns the number of bytes written, or 0 when the buffer is too small or the body is empty or
 * longer than the one length byte can describe. */
size_t hb_pn532_frame(uint8_t *out, size_t n, const uint8_t *body, size_t body_n);

/* Read a frame back. On HB_PN532_TAG-like success the body (TFI first) is pointed at inside buf,
 * so the caller must keep buf alive. ack is set when the bytes are the reader's six byte ACK,
 * which carries no body. */
hb_pn532_outcome_t hb_pn532_unframe(const uint8_t *buf, size_t n,
                                    const uint8_t **body, size_t *body_n, bool *ack);

/* Send InListPassiveTarget for one ISO14443A tag and read its UID.
 * uid/uid_n is the caller's buffer; uid_len receives the length actually read. */
hb_pn532_outcome_t hb_pn532_read_uid(const hb_pn532_bus_t *bus,
                                     uint8_t *uid, size_t uid_n, size_t *uid_len,
                                     int timeout_ms);

/* The UID as the page shows it: upper case hex, no separators. Returns the number of characters
 * written, or 0 when the buffer cannot hold two characters per byte plus a terminator. */
size_t hb_pn532_uid_hex(const uint8_t *uid, size_t uid_len, char *out, size_t n);
