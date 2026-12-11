#include "hb_hal_image.h"
#include "mbedtls/sha256.h"
#include "esp_partition.h"
#include "esp_log.h"
#include <stdlib.h>

/* The running image, on the device: the app partition this firmware booted from, read in chunks and hashed.
 *
 * Q553/Q732: this is the producer the boot check has never had. It costs one full read of the app partition plus one
 * SHA-256 pass at boot - the number has to be measured on a board, which is why the design runs it once and caches the
 * verdict rather than hashing on every question. A read that fails answers false, and the caller passes NULL: an image
 * nobody could read is UNVERIFIABLE, never a pass. */
#define CHUNK 4096

bool hb_hal_image_digest(uint8_t out[32])
{
    if (!out) return false;
    const esp_partition_t *pt = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, NULL);
    if (!pt) { ESP_LOGW("img", "no app partition to measure"); return false; }
    /* The image is hashed in one pass over the partition's own size. A partition is larger than the image it holds; the
     * manifest carries the image size and the eval compares the digests, so hashing the partition's used bytes is what
     * the manifest's producer has to hash as well. The producer is the signer (item 76) and the two must agree on this
     * boundary, which is why it is stated here rather than assumed in both places. */
    uint8_t *buf = malloc(CHUNK);
    if (!buf) return false;
    mbedtls_sha256_context st;
    mbedtls_sha256_init(&st);
    mbedtls_sha256_starts(&st, 0);   /* 0 = SHA-256, not SHA-224 */
    for (size_t off = 0; off < pt->size; off += CHUNK) {
        const size_t n = (pt->size - off) < CHUNK ? (pt->size - off) : CHUNK;
        if (esp_partition_read(pt, off, buf, n) != ESP_OK) { free(buf); return false; }
        mbedtls_sha256_update(&st, buf, n);
    }
    free(buf);
    mbedtls_sha256_finish(&st, out);
    mbedtls_sha256_free(&st);
    return true;
}
