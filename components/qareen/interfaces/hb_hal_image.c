#include "hb_hal_image.h"
#include "hb_imagewin.h"
#include "esp_partition.h"
#include "esp_log.h"

/* The running image, on the device: the app partition this firmware booted from, read in chunks and hashed.
 *
 * Q553/Q732: this is the producer the boot check has never had. It costs one full read of the app partition plus one
 * SHA-256 pass at boot - the number has to be measured on a board, which is why the design runs it once and caches the
 * verdict rather than hashing on every question. A read that fails answers false, and the caller passes NULL: an image
 * nobody could read is UNVERIFIABLE, never a pass.
 *
 * A3: the window is the manifest's image size, not the partition's. A partition is larger than the image it holds, so
 * hashing pt->size hashed the image plus whatever the partition carries behind it, and the manifest's own image_size
 * was never compared with anything. The loop and the boundary live in hb_imagewin.c, which the host build compiles,
 * because a boundary nothing can drive is a boundary nobody has checked; the boot card asks
 * hb_hal_image_capacity() first, so a manifest naming more bytes than the partition holds is REFUSED rather than
 * reported as unreadable. */
static bool part_read(void *ctx, uint32_t off, uint8_t *buf, size_t n)
{
    return esp_partition_read((const esp_partition_t *)ctx, off, buf, n) == ESP_OK;
}

uint32_t hb_hal_image_capacity(void)
{
    const esp_partition_t *pt = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, NULL);
    return pt ? (uint32_t)pt->size : 0;
}

bool hb_hal_image_digest(uint32_t image_size, uint8_t out[32])
{
    if (!out) return false;
    const esp_partition_t *pt = esp_partition_find_first(ESP_PARTITION_TYPE_APP, ESP_PARTITION_SUBTYPE_ANY, NULL);
    if (!pt) { ESP_LOGW("img", "no app partition to measure"); return false; }
    const hb_imagewin_result_t r = hb_imagewin_digest(part_read, (void *)pt, image_size, (uint32_t)pt->size, out);
    if (r != HB_IMAGEWIN_OK) {
        ESP_LOGW("img", "the image window could not be hashed: %s",
                 r == HB_IMAGEWIN_TOO_LARGE ? "the manifest names more bytes than the partition holds"
                                            : "a read of the partition failed");
        return false;
    }
    return true;
}
