#include "hb_imagewin.h"
#include "mbedtls/sha256.h"
#include <stdlib.h>

#define HB_IMAGEWIN_CHUNK 4096

hb_imagewin_result_t hb_imagewin_digest(hb_image_read_fn rd, void *ctx, uint32_t image_size, uint32_t capacity,
                                        uint8_t out[32])
{
    if (!rd || !out) return HB_IMAGEWIN_UNREADABLE;
    if (image_size == 0 || image_size > capacity) return HB_IMAGEWIN_TOO_LARGE;
    uint8_t *buf = malloc(HB_IMAGEWIN_CHUNK);
    if (!buf) return HB_IMAGEWIN_UNREADABLE;
    mbedtls_sha256_context st;
    mbedtls_sha256_init(&st);
    mbedtls_sha256_starts(&st, 0);   /* 0 = SHA-256, not SHA-224 */
    for (uint32_t off = 0; off < image_size; off += HB_IMAGEWIN_CHUNK) {
        const uint32_t left = image_size - off;
        const size_t n = left < HB_IMAGEWIN_CHUNK ? (size_t)left : HB_IMAGEWIN_CHUNK;
        if (!rd(ctx, off, buf, n)) {
            free(buf);
            mbedtls_sha256_free(&st);
            return HB_IMAGEWIN_UNREADABLE;
        }
        mbedtls_sha256_update(&st, buf, n);
    }
    free(buf);
    mbedtls_sha256_finish(&st, out);
    mbedtls_sha256_free(&st);
    return HB_IMAGEWIN_OK;
}
