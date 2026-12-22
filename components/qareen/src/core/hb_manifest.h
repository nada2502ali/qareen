#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"

// Update manifest. One canonical encoding, no optional fields, no duplicate
// keys: the bytes are the contract. A parser that accepts anything the encoder
// cannot produce is a bug, so decode() rejects trailing bytes, unknown magic,
// short targets and impossible lengths.

#define HB_MANIFEST_MAGIC   0x314D4248u   /* "HBM1" */
#define HB_MANIFEST_TARGET_MAX 24
#define HB_MANIFEST_HASH_LEN   32
#define HB_MANIFEST_MAX_LEN    128

typedef struct {
    char     hw_target[HB_MANIFEST_TARGET_MAX];
    uint8_t  image_hash[HB_MANIFEST_HASH_LEN];
    uint32_t version;
    uint32_t min_secure_version;
    uint32_t rollback_counter;
    uint32_t min_bootloader;
    uint32_t key_id;
    uint32_t image_size;
} hb_manifest_t;

// Returns the encoded length, or 0 when the manifest cannot be encoded.
size_t hb_manifest_encode(const hb_manifest_t *m, uint8_t *out, size_t max);

// Strict decode. HB_ERR_MANIFEST_FORMAT on anything the encoder cannot produce.
hb_result_t hb_manifest_decode(const uint8_t *in, size_t len, hb_manifest_t *out);

// The manifest is only valid for the board it names.
hb_result_t hb_manifest_check_target(const hb_manifest_t *m, const char *running_profile);

// The image must be exactly what the manifest describes.
hb_result_t hb_manifest_check_image(const hb_manifest_t *m, const void *image, size_t len);

/* A3: how many bytes of the running image this manifest describes. HB_ERR_IMAGE_HASH when it describes none, or more
 * than the partition it would have to be read from - a manifest naming an image of 3 MB for a 1 MB partition does not
 * describe this device, and that is a refusal about the manifest rather than a failure to read anything. */
hb_result_t hb_manifest_image_window(const hb_manifest_t *m, uint32_t partition_size, uint32_t *len);

// Version floor and rollback counter against what this device already runs.
hb_result_t hb_manifest_check_rollback(const hb_manifest_t *m, uint32_t running_version,
                                       uint32_t running_secure_version);
