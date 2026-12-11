// The harness's hash, in one place because two builds need it: the plain render binary, and any suite that
// links hb_hal_host.c - which carries the host half of the image digest and so needs a hash even when the
// suite never hashes anything. A second copy of this function is a second thing to drift, which is why it
// lives here rather than beside each user.
//
// It is NOT SHA-256. It is deterministic so a frame is stable, and a fingerprint drawn from it is a fixture
// rather than a digest of a key; the harness badge on the frame says so. The real hash is the device's, in
// hb_crypto.c, and the build that links it defines HB_HOST_CRYPTO and never compiles this file.
#include <stddef.h>
#include <stdint.h>
#include "hb_types.h"

#ifndef HB_HOST_CRYPTO
// hb_trust.c links into the plain harness so the first-use screen can be rendered, and it needs a
// hash for a fingerprint and the seam its verifiers read. Neither exists without a crypto stack.
// The hash is deterministic, so a frame is stable, and a fingerprint drawn from this stub is a
// fixture rather than a digest of a key: the harness badge on the frame says so.
hb_result_t hb_sha256(const void *data, size_t len, uint8_t out[32])
{
    const uint8_t *p = (const uint8_t *)data;
    uint32_t acc = 2166136261u;
    for (size_t i = 0; i < len; i++) { acc ^= p[i]; acc *= 16777619u; }
    for (int i = 0; i < 32; i++) { out[i] = (uint8_t)(acc >> ((i % 4) * 8)); acc = acc * 1664525u + 1013904223u; }
    return HB_OK;
}

void hb_crypto_set_key_source(const char *(*src)(uint32_t *key_id))
{
    (void)src;
}
#endif
