// libs: mbedcrypto
// deps: ../../components/qareen/src/core/hb_imagewin.c
// A3: the digest covers the window the manifest names, not the partition behind it. The device reads its app
// partition and the partition is larger than the image it holds, so hashing pt->size hashed the image plus whatever
// sits behind it - and no in-tree fixture could tell the two apart, because every fixture was exactly the image.
// This suite passes a reader over a buffer with padding behind the image, which is the shape a partition has.
#include <stdio.h>
#include <string.h>
#include "hb_imagewin.h"
#include "mbedtls/sha256.h"

static int s_pass, s_fail;
static void check(const char *what, bool ok)
{
    if (ok) s_pass++;
    else { s_fail++; printf("  FAIL %s\n", what); }
}

/* A partition: 5000 bytes of image, the rest of the partition behind it. The image is longer than one chunk so the
 * loop's last chunk is exercised, and the padding is what a digest of the partition would cover and this one must not. */
#define IMG 5000u
#define PART 8192u
#define PAD (PART - IMG)
static uint8_t s_part[PART];

static bool rd_ok(void *ctx, uint32_t off, uint8_t *buf, size_t n)
{
    const uint8_t *base = (const uint8_t *)ctx;
    if (off + n > PART) return false;
    memcpy(buf, base + off, n);
    return true;
}

static bool rd_fail_at_512(void *ctx, uint32_t off, uint8_t *buf, size_t n)
{
    if (off >= 512) return false;
    return rd_ok(ctx, off, buf, n);
}

static void sha(const uint8_t *p, size_t n, uint8_t out[32])
{
    mbedtls_sha256(p, n, out, 0);
}

int main(void)
{
    for (unsigned i = 0; i < IMG; i++) s_part[i] = (uint8_t)(i * 7u + 3u);
    for (unsigned i = IMG; i < PART; i++) s_part[i] = 0xA5u;   /* padding no digest may cover */

    uint8_t want[32], got[32], whole[32];
    sha(s_part, IMG, want);
    sha(s_part, PART, whole);

    check("the window is the image and the digest is of the image",
          hb_imagewin_digest(rd_ok, s_part, IMG, PART, got) == HB_IMAGEWIN_OK && memcmp(got, want, 32) == 0);
    check("and it is not the digest of the partition", memcmp(got, whole, 32) != 0);

    /* A window that ends exactly on the chunk boundary, and one that ends one byte past it: the loop's last chunk is
     * where an off-by-one in a hash lives. */
    uint8_t one[32], two[32];
    sha(s_part, 4096, one);
    check("a window of exactly one chunk is that chunk",
          hb_imagewin_digest(rd_ok, s_part, 4096, PART, got) == HB_IMAGEWIN_OK && memcmp(got, one, 32) == 0);
    sha(s_part, 4097, two);
    check("a window one byte past a chunk covers the extra byte",
          hb_imagewin_digest(rd_ok, s_part, 4097, PART, got) == HB_IMAGEWIN_OK && memcmp(got, two, 32) == 0);

    check("a window of zero is refused, not hashed as nothing",
          hb_imagewin_digest(rd_ok, s_part, 0, PART, got) == HB_IMAGEWIN_TOO_LARGE);
    check("a window larger than the partition is refused",
          hb_imagewin_digest(rd_ok, s_part, PART + 1, PART, got) == HB_IMAGEWIN_TOO_LARGE);
    check("a failed read is unreadable, not a digest of what came back",
          hb_imagewin_digest(rd_fail_at_512, s_part, IMG, PART, got) == HB_IMAGEWIN_UNREADABLE);

    printf("test_imagewin: %d passed, %d failed\n", s_pass, s_fail);
    return s_fail ? 1 : 0;
}
