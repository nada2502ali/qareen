#pragma once
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"

// The capture store: one file format for anything this device captures, and the
// reader that refuses anything that is not one.
//
// Every capture feature writes here, which is why the format comes before the
// radios: a decoder with no file is a demo, and a library with no format is a
// browser over nothing. The bytes are documented in docs/FORMATS.md and the
// encoder and decoder are the contract - a file the decoder accepts that the
// encoder cannot produce is a bug, so decode() rejects trailing bytes, unknown
// versions, impossible lengths and a payload whose hash does not match.

#define HB_CAP_MAGIC        "QCAP"
#define HB_CAP_VERSION      1
#define HB_CAP_NAME_MAX     32
#define HB_CAP_PAYLOAD_MAX  4096
#define HB_CAP_FILE_MAX     (20 + HB_CAP_NAME_MAX + HB_CAP_PAYLOAD_MAX + 32)

#define HB_ERR_CAP_FORMAT   (-30)   // not a capture this encoder could have written
#define HB_ERR_CAP_HASH     (-31)   // the bytes do not hash to the hash they carry
#define HB_ERR_CAP_ROOM     (-32)   // buffer too small, or a field over its limit

typedef enum {
    HB_CAP_SUBGHZ   = 1,   // a sub-GHz frame, freq_hz + bit_count meaningful
    HB_CAP_IR       = 2,   // an infrared frame, protocol_id from our IR table
    HB_CAP_IBUTTON  = 3,   // a 1-Wire device id, payload is the ROM
    HB_CAP_NFC      = 4,   // an NFC block read, payload is the block bytes
} hb_cap_kind_t;

typedef struct {
    hb_cap_kind_t kind;
    char     name[HB_CAP_NAME_MAX + 1];   // 1..32 bytes, UTF-8, no terminator on disk
    uint32_t freq_hz;                     // 0 when the kind has no carrier
    uint16_t bit_count;
    uint16_t protocol_id;                 // 0 when the kind has no protocol table
    uint32_t payload_len;
    uint8_t  payload[HB_CAP_PAYLOAD_MAX];
} hb_capture_t;

// Canonical bytes. Returns the length written, or 0 when a field is out of range
// or the buffer is too small - the encoder never writes a partial file.
size_t hb_cap_encode(const hb_capture_t *c, uint8_t *out, size_t max);

// Strict decode, including the trailing hash. HB_ERR_CAP_FORMAT for anything the
// encoder cannot produce, HB_ERR_CAP_HASH for bytes that were altered after they
// were written.
hb_result_t hb_cap_decode(const uint8_t *in, size_t len, hb_capture_t *out);

// Atomic write: a temporary file in the same directory, fsync, then rename. A
// capture that was interrupted leaves no file rather than a short one.
hb_result_t hb_cap_write(const char *path, const hb_capture_t *c);
hb_result_t hb_cap_read(const char *path, hb_capture_t *out);

// The name a capture gets on disk, from its kind and name: "<root>/captures/<kind>/<name>.qcap".
// Returns false when the name would escape the directory.
bool hb_cap_path(char *out, size_t n, const char *root, const hb_cap_kind_t kind, const char *name);
const char *hb_cap_kind_dir(hb_cap_kind_t kind);

// Is this a plain file name - something that can only ever land inside the directory it
// is joined to? No separators, no "..", nothing outside [A-Za-z0-9._-], 1..64 bytes, and
// not "." or "..". It lived as a static in hb_web.c, so the only thing standing between a
// permanent bearer token and the evidence chain, the store or the manifest was code no
// test could call (Q124's neighbour).
bool hb_store_name_ok(const char *name);

// fsync the directory that holds `path`, so a rename that put it there survives a power
// cut. Best effort by design: FAT on this part may refuse, and a refused fsync is logged
// rather than turned into a failure the caller cannot act on. Declared here because it
// lived only in the .c, so the two live rename paths could not call it without an implicit
// declaration (Q122).
bool hb_store_sync_dir(const char *path);
