#pragma once
/* The checkpoint format, version 1: what a provisioning station signs and this device reads and writes.
 *
 * Defined here rather than taken from the station, and documented in docs/PLAN/ITEM-5B-FORMAT.md with the reason for
 * every width. The version field is what makes that a decision instead of a guess: a station writing a different
 * layout is a different version, and this reader refuses a version it does not know by name rather than parsing it.
 *
 * Layout, all little-endian:
 *
 *   0  magic             4   "QRCK"
 *   4  version           1   1
 *   5  key id            4   the id of the key the station signed with
 *   9  algorithm         1   1 = RSA-3072 with SHA-256
 *  10  signature length  2   384 for algorithm 1
 *  12  head             32   SHA-256 of the chain head
 *  44  signature         n   the station's signature over bytes 0..43 and nothing else
 *
 * The signature covers bytes 0 through 43 inclusive: magic, version, key id, algorithm, signature length and head,
 * in that order. The signature field is not covered, which is what lets the region be defined without it. A
 * signature over the wrong range still verifies, which is the failure nobody sees, so the truncation sweep in
 * host/tests/test_ckpt_format.c is what proves the range.
 */
#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

#define HB_CKPT_MAGIC_LEN 4
#define HB_CKPT_VERSION_LEN 1
#define HB_CKPT_KEY_ID_LEN 4
#define HB_CKPT_ALG_LEN 1
#define HB_CKPT_SIGLEN_LEN 2
#define HB_CKPT_HEAD_LEN 32

#define HB_CKPT_VERSION 1

/* The one algorithm this build has. The fuse decision leaves no way to test a second, so the field exists to say
 * "not the one we have" without the reader assuming it: an unknown id is a refusal with the id in the sentence. */
#define HB_CKPT_ALG_RSA3072_SHA256 1
#define HB_CKPT_ALG1_SIG_LEN 384

/* Where each field starts, derived from the widths above rather than written twice. */
#define HB_CKPT_OFF_MAGIC 0
#define HB_CKPT_OFF_VERSION (HB_CKPT_OFF_MAGIC + HB_CKPT_MAGIC_LEN)
#define HB_CKPT_OFF_KEY_ID (HB_CKPT_OFF_VERSION + HB_CKPT_VERSION_LEN)
#define HB_CKPT_OFF_ALG (HB_CKPT_OFF_KEY_ID + HB_CKPT_KEY_ID_LEN)
#define HB_CKPT_OFF_SIGLEN (HB_CKPT_OFF_ALG + HB_CKPT_ALG_LEN)
#define HB_CKPT_OFF_HEAD (HB_CKPT_OFF_SIGLEN + HB_CKPT_SIGLEN_LEN)
#define HB_CKPT_OFF_SIG (HB_CKPT_OFF_HEAD + HB_CKPT_HEAD_LEN)

/* The bytes the signature covers: everything before the signature. */
#define HB_CKPT_SIGNED_LEN HB_CKPT_OFF_SIG
#define HB_CKPT_ALG1_TOTAL (HB_CKPT_OFF_SIG + HB_CKPT_ALG1_SIG_LEN)

/* What a file on the card turned out to be. */
typedef enum {
    HB_CKPT_OK = 0,          /* version 1, well formed, fields where they belong */
    HB_CKPT_OLD_SHAPE,       /* not ours: a 4-byte key id then the signature, the shape written before this */
    HB_CKPT_ABSENT,          /* nothing to read; the caller proves absence by the path, never by this */
    HB_CKPT_TRUNCATED,       /* shorter than the fields it declares */
    HB_CKPT_TOO_LONG,        /* longer than the fields it declares */
    HB_CKPT_BAD_VERSION,     /* magic reads QRCK, version is not one this build has */
    HB_CKPT_BAD_ALGORITHM,   /* an algorithm id this build does not have */
    HB_CKPT_BAD_LENGTH,      /* a signature length the algorithm does not imply */
} hb_ckpt_verdict_t;

typedef struct {
    uint32_t key_id;
    uint8_t algorithm;
    uint16_t sig_len;
    /* Both point into the buffer handed to hb_ckpt_parse(), not into a copy: the parse copies nothing, so the
     * lifetime of an hb_ckpt_t is the lifetime of that buffer and not one byte longer. Both current callers use it
     * inside the buffer's life (hb_evidence.c: the checkpoint write and the head verify), and a third caller that
     * kept one past its buffer would read whatever is on that stack next. */
    const uint8_t *head;     /* 32 bytes inside the caller's buffer */
    const uint8_t *sig;      /* sig_len bytes inside the caller's buffer */
    size_t total;
} hb_ckpt_t;

/* Reads a blob and says what it is. Never reads past len, never writes past out. why, when given, receives one
 * sentence naming what was read - the same rule the console's refusals follow, because the person holding the card
 * is the person who has to know which shape they have. */
hb_ckpt_verdict_t hb_ckpt_parse(const uint8_t *blob, size_t len, hb_ckpt_t *out, char *why, size_t wn);

/* The verdict as a short machine key, for a record or a test. Never NULL. */
const char *hb_ckpt_verdict_name(hb_ckpt_verdict_t v);
