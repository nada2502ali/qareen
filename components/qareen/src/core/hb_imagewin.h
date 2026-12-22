#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* A3: the window of the running image that the manifest's digest covers.
 *
 * The defect this exists for: the device hashed its whole app partition (pt->size) while the manifest names an image
 * size, and nothing compared the two - so the digest was of a boundary nobody had stated, and the manifest's own
 * image_size was never checked against the partition it claims to describe. A partition is larger than the image it
 * holds, so those are different byte ranges and the digests could only agree by luck or by both sides happening to
 * hash the same padding.
 *
 * The loop lives here, in a file the host build compiles, so the boundary can be driven: the device passes a reader
 * over its partition, the host passes one over its fixture file, and a suite passes one over a buffer with padding
 * behind it - which is the shape a real partition has and the shape no in-tree fixture had. */

typedef bool (*hb_image_read_fn)(void *ctx, uint32_t off, uint8_t *buf, size_t n);

typedef enum {
    HB_IMAGEWIN_OK = 0,
    HB_IMAGEWIN_TOO_LARGE,   /* the manifest names more bytes than the partition holds */
    HB_IMAGEWIN_UNREADABLE    /* the window is a plausible size and the read failed */
} hb_imagewin_result_t;

/* Hashes exactly `image_size` bytes, starting at zero, through `rd`. `capacity` is what the partition can give.
 * A window of zero is TOO_LARGE: a manifest that names no image describes nothing, and hashing nothing would produce
 * the digest of the empty string, which is a value a manifest could name. */
hb_imagewin_result_t hb_imagewin_digest(hb_image_read_fn rd, void *ctx, uint32_t image_size, uint32_t capacity,
                                        uint8_t out[32]);
