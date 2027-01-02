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
/* The capture refusal codes are in hb_types.h with every other code (Q202 closed). */
#define HB_CAP_FILE_MAX     (20 + HB_CAP_NAME_MAX + HB_CAP_PAYLOAD_MAX + 32)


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
// test could call (Q124 closed's neighbour).
/* A8: is there room for this write, and was the volume measurable at all.
 *
 * The defect this exists for: the web upload's evidence-reserve guard was written as
 * `if (hb_hal_storage_usage(...) == HB_OK && total > used) { ...refuse if short... }`, so a volume the HAL could not
 * measure skipped the guard entirely - the one failure the reserve exists to prevent, reached by the failure of the
 * measurement rather than by a full card.
 *
 * N3's second half, and a sentence that was not true: this used to end "the decision belongs in one place so the two
 * cannot drift again", and hb_log.c keeps its own copy of the condition - it needs a sticky flag and its own
 * hysteresis (block below 512 KB, clear above 576 KB) that this function has no parameter for, and linking hb_store.c
 * into every suite that logs is a cost the log does not pay. So the exception is named here rather than denied: two
 * copies, and what they must agree on is the rule, not the thresholds - unmeasured is not room, full is not room,
 * short is not room, and hb_log answers all three the same way this function does.
 *
 * The two production callers answer HB_ROOM_UNMEASURED differently, and both are right: hb_web.c's upload refuses
 * (someone else's file must not take the reserve), while hb_evidence.c's record writer proceeds (the record of what
 * the device did matters more than the reserve, and refusing it would lose the record instead of protecting it). What
 * is not allowed is for either to treat "I could not measure it" as "there is room".
 *
 * N3: this comment used to promise the evidence writer's half while no evidence writer called it - hb_evidence.c had
 * its own copy of the A8 condition, so the sentence described a caller that did not exist and the reserve in the one
 * writer that must not fail was still skippable. It calls this now. The other half of N3 is HB_ROOM_FULL: total <= used
 * was answered UNMEASURED, so a card that was measured and full was reported to a client as one nobody could measure -
 * two facts, one word. Unmeasured means only that the HAL would not answer. */
typedef enum {
    HB_ROOM_OK = 0,          /* measured, and there is room */
    HB_ROOM_UNMEASURED = 1,  /* the volume could not be measured: not a volume with room */
    HB_ROOM_SHORT = 2,       /* measured, and free space is below what this write needs */
    HB_ROOM_FULL = 3         /* measured, and nothing is free: the card is full */
} hb_room_t;

hb_room_t hb_store_room(hb_result_t usage, uint32_t used_kb, uint32_t total_kb, uint32_t need_kb,
                        uint32_t *free_kb);

/* Was this failed write the card filling? A write fails for many reasons and only one of them is space, so the caller
 * that has to say which must not guess from the return alone: an operator told "the card is full" when the write failed
 * for another reason goes and deletes files that were never the problem. Two facts answer it - the errno the failing
 * step set (ENOSPC is the filesystem saying so) and the room the volume reported at the moment it failed (measured full
 * or measured short is the same answer from the other side). Either one is enough; neither is required, because a FAT
 * layer that reports a short write without setting errno is still a card that filled. */
bool hb_store_out_of_space(int step_errno, hb_room_t room);
bool hb_store_name_ok(const char *name);

// fsync the directory that holds `path`, so a rename that put it there survives a power
// cut. Best effort by design: FAT on this part may refuse, and a refused fsync is logged
// rather than turned into a failure the caller cannot act on. Declared here because it
// lived only in the .c, so the two live rename paths could not call it without an implicit
// declaration (Q122).
bool hb_store_sync_dir(const char *path);
