#include "hb_manifest.h"
#include "hb_crypto.h"
#include <string.h>

static void put_u32(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)(v);
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

static uint32_t get_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

size_t hb_manifest_encode(const hb_manifest_t *m, uint8_t *out, size_t max)
{
    if (!m || !out) return 0;
    size_t tlen = strnlen(m->hw_target, HB_MANIFEST_TARGET_MAX);
    if (tlen == 0 || tlen >= HB_MANIFEST_TARGET_MAX) return 0;
    size_t need = 4 + 4 * 6 + 1 + tlen + HB_MANIFEST_HASH_LEN;
    if (need > max) return 0;

    uint8_t *p = out;
    put_u32(p, HB_MANIFEST_MAGIC);          p += 4;
    put_u32(p, m->version);                 p += 4;
    put_u32(p, m->min_secure_version);      p += 4;
    put_u32(p, m->rollback_counter);        p += 4;
    put_u32(p, m->min_bootloader);          p += 4;
    put_u32(p, m->key_id);                  p += 4;
    put_u32(p, m->image_size);              p += 4;
    *p++ = (uint8_t)tlen;
    memcpy(p, m->hw_target, tlen);          p += tlen;
    memcpy(p, m->image_hash, HB_MANIFEST_HASH_LEN);
    p += HB_MANIFEST_HASH_LEN;
    return (size_t)(p - out);
}

hb_result_t hb_manifest_decode(const uint8_t *in, size_t len, hb_manifest_t *out)
{
    if (!in || !out) return HB_ERR_ARG;
    if (len < 4 + 4 * 6 + 1 + 1 + HB_MANIFEST_HASH_LEN) return HB_ERR_MANIFEST_FORMAT;
    if (get_u32(in) != HB_MANIFEST_MAGIC) return HB_ERR_MANIFEST_FORMAT;

    memset(out, 0, sizeof(*out));
    const uint8_t *p = in + 4;
    out->version             = get_u32(p); p += 4;
    out->min_secure_version  = get_u32(p); p += 4;
    out->rollback_counter    = get_u32(p); p += 4;
    out->min_bootloader      = get_u32(p); p += 4;
    out->key_id              = get_u32(p); p += 4;
    out->image_size          = get_u32(p); p += 4;

    size_t tlen = *p++;
    if (tlen == 0 || tlen >= HB_MANIFEST_TARGET_MAX) return HB_ERR_MANIFEST_FORMAT;
    if (len != (size_t)(p - in) + tlen + HB_MANIFEST_HASH_LEN) return HB_ERR_MANIFEST_FORMAT;
    for (size_t i = 0; i < tlen; i++) {
        uint8_t c = p[i];
        if (c < 0x21 || c > 0x7e) return HB_ERR_MANIFEST_FORMAT;
    }
    memcpy(out->hw_target, p, tlen);
    out->hw_target[tlen] = 0;
    p += tlen;
    memcpy(out->image_hash, p, HB_MANIFEST_HASH_LEN);
    return HB_OK;
}

hb_result_t hb_manifest_check_target(const hb_manifest_t *m, const char *running_profile)
{
    if (!m || !running_profile || !running_profile[0]) return HB_ERR_ARG;
    size_t a = strnlen(m->hw_target, HB_MANIFEST_TARGET_MAX);
    size_t b = strlen(running_profile);
    if (a != b) return HB_ERR_MANIFEST_TARGET;
    if (memcmp(m->hw_target, running_profile, a) != 0) return HB_ERR_MANIFEST_TARGET;
    return HB_OK;
}

hb_result_t hb_manifest_check_rollback(const hb_manifest_t *m, uint32_t running_version,
                                       uint32_t running_secure_version)
{
    if (!m) return HB_ERR_ARG;
    if (m->version <= running_version) return HB_ERR_MANIFEST_DOWNGRADE;
    if (running_secure_version < m->min_secure_version) return HB_ERR_MANIFEST_DOWNGRADE;
    return HB_OK;
}

hb_result_t hb_manifest_image_window(const hb_manifest_t *m, uint32_t partition_size, uint32_t *len)
{
    if (!m || !len) return HB_ERR_ARG;
    if (m->image_size == 0 || m->image_size > partition_size) return HB_ERR_IMAGE_HASH;
    *len = m->image_size;
    return HB_OK;
}

hb_result_t hb_manifest_check_image(const hb_manifest_t *m, const void *image, size_t len)
{
    if (!m || (!image && len)) return HB_ERR_ARG;
    if (len != m->image_size) return HB_ERR_IMAGE_HASH;
    uint8_t h[HB_SHA256_LEN];
    hb_result_t r = hb_sha256(image, len, h);
    if (r != HB_OK) return r;
    return memcmp(h, m->image_hash, HB_SHA256_LEN) == 0 ? HB_OK : HB_ERR_IMAGE_HASH;
}
