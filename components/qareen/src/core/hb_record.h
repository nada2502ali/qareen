#pragma once
/* D136: the sealed record. The record's own header is readable and versioned; the body inside it is the container
 * from D134. Two numbers have to be the same number - the digest in the record header and the digest in the
 * container header - and the writer refuses to emit a record where they disagree, so a reader never has to
 * arbitrate between them.
 *
 * The record header is not authenticated and does not need to be: it holds a magic, a version and a length, and
 * the only thing a change to any of them can produce is a refusal. Everything that decides whether the body is
 * genuine is inside the tag.
 */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"

#define HB_RECORD_MAGIC "QREC"
#define HB_RECORD_VERSION 1u
/* magic(4) version(1) pad(3) body_len(4) digest(32) */
#define HB_RECORD_HEADER_LEN 44u

typedef enum {
    HB_RECORD_OK = 0,
    HB_RECORD_ERR_MAGIC,    /* not a record this build knows */
    HB_RECORD_ERR_VERSION,  /* a record format this build does not read: refused by name, never guessed at */
    HB_RECORD_ERR_LENGTH,   /* the record's length, the container's length or the caller's buffer disagree */
    HB_RECORD_ERR_DIGEST,   /* the record header's digest and the body disagree: a writer bug, refused by name */
    HB_RECORD_ERR_SEAL,     /* the container refused; hb_record_seal_reason() says which of its reasons */
    HB_RECORD_ERR_PLAINTEXT,/* a record nothing sealed: the bytes open with { or [, so anything could have written them */
} hb_record_result_t;

const char *hb_record_result_name(hb_record_result_t r);

/* The container's own reason for the last failed seal or open, so a caller reports "the tag failed" rather than
 * "the record failed". */
const char *hb_record_seal_reason(void);

/* What the bytes are, decided from the bytes and from nothing else (D137). A reader that had to be told which code
 * path wrote a record would accept a plaintext file as evidence. */
typedef enum {
    HB_RECORD_KIND_SEALED = 0, /* starts with QREC; the version is the container's question, decided by the open */
    HB_RECORD_KIND_PLAINTEXT,  /* opens with { or [ : a body nothing sealed */
    HB_RECORD_KIND_UNKNOWN,    /* neither: not a record */
} hb_record_kind_t;

const char *hb_record_kind_name(hb_record_kind_t k);
hb_record_kind_t hb_record_kind(const uint8_t *bytes, size_t len);

/* The reader's one entry point: decide what the bytes are, then open a sealed record. A plaintext record is
 * HB_RECORD_ERR_PLAINTEXT, by name, and no body comes back. */
hb_record_result_t hb_record_accept(const uint8_t *bytes, size_t len, uint8_t *body, size_t body_cap,
                                    size_t *body_len, uint32_t *key_id_out);

/* A record of `body_len` bytes, and the body length a record of `record_len` bytes holds. */
size_t hb_record_size(size_t body_len);
size_t hb_record_body_size(size_t record_len);

/* Seal `len` body bytes into `out` (`out_cap` >= hb_record_size(len)). A failure leaves `out` unusable - its magic
 * is cleared - so a half-written record is never mistaken for a record. */
hb_record_result_t hb_record_seal(uint32_t key_id, const uint8_t *body, size_t len, uint8_t *out, size_t out_cap);

/* Open a record. The version is decided from the header before any crypto runs. On success `body` holds the bytes
 * and `*body_len` the length; the caller's buffer must be hb_record_body_size(record_len) bytes. */
hb_record_result_t hb_record_open(const uint8_t *record, size_t record_len, uint8_t *body, size_t body_cap,
                                  size_t *body_len, uint32_t *key_id_out);
