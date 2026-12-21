/* Cross-check the station's chain against the firmware's own implementation.
 *
 * This compiles components/qareen/src/core/hb_chain.c from a firmware checkout,
 * read-only, and feeds it the same records the Python side hashes. hb_chain.c needs
 * exactly one thing from outside: hb_sha256(). It is provided here by the system's
 * OpenSSL, declared by hand because only the runtime library is installed.
 *
 * Input file format: repeated [u32 little-endian length][bytes]. Output: the head as hex.
 *
 * Build (see tests/run_tests.py):
 *   gcc -I <fw>/components/qareen/src/core chain_xcheck.c \
 *       <fw>/components/qareen/src/core/hb_chain.c /usr/lib/x86_64-linux-gnu/libcrypto.so.3
 */
#include <stdio.h>
#include <stdlib.h>
#include "hb_chain.h"

extern unsigned char *SHA256(const unsigned char *d, size_t n, unsigned char *md);

hb_result_t hb_sha256(const void *data, size_t len, uint8_t out[HB_SHA256_LEN])
{
    SHA256((const unsigned char *)data, len, out);
    return HB_OK;
}

int main(int argc, char **argv)
{
    if (argc < 2) { fprintf(stderr, "usage: %s <records-file>\n", argv[0]); return 2; }
    FILE *f = fopen(argv[1], "rb");
    if (!f) { perror(argv[1]); return 2; }
    hb_chain_t c;
    hb_chain_init(&c);
    unsigned char lb[4];
    while (fread(lb, 1, 4, f) == 4) {
        const unsigned len = (unsigned)lb[0] | ((unsigned)lb[1] << 8) |
                             ((unsigned)lb[2] << 16) | ((unsigned)lb[3] << 24);
        unsigned char *buf = (unsigned char *)malloc(len ? len : 1);
        if (!buf) return 3;
        if (len && fread(buf, 1, len, f) != len) { free(buf); fclose(f); return 3; }
        const hb_result_t r = hb_chain_append(&c, buf, len);
        free(buf);
        if (r != HB_OK) { fclose(f); fprintf(stderr, "append refused %d\n", (int)r); return 4; }
    }
    fclose(f);
    for (int i = 0; i < 32; i++) printf("%02x", c.head[i]);
    printf("\n");
    return 0;
}
